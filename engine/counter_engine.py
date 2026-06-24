"""
TrafficCounter - 车流量检测与统计核心引擎

集成了YOLO26检测、多目标跟踪、车流量统计功能
"""

import cv2
import numpy as np
from ultralytics import YOLO
from collections import defaultdict, deque
from pathlib import Path
import os


class VehicleInfo:
    """单辆车的轨迹与统计信息"""
    def __init__(self, track_id, cls_id, cls_name):
        self.track_id = track_id
        self.cls_id = cls_id          # 类别ID (0=car, 1=bus, 2=van)
        self.cls_name = cls_name      # 类别名
        self.positions = deque()      # 轨迹位置序列 [(cx, cy), ...]
        self.class_votes = []         # 类别投票序列
        self.max_area = 0             # 最大目标面积
        self.frame_count = 0          # 出现的总帧数
        self.counted = False          # 是否已被计数
        self.direction = None         # 行驶方向: 'up' 或 'down'
        self.last_conf = 0.0          # 最近一次检测置信度
        self.last_seen_frame = 0      # 最后出现帧号（用于清理过期轨迹）
        self.last_w = 0.0             # 最近一次检测框宽度（像素）
        self.last_h = 0.0             # 最近一次检测框高度（像素）


class TrafficCounter:
    """车流量检测与统计引擎"""

    # 类别名称
    CLASS_NAMES = {0: 'car', 1: 'bus', 2: 'van'}

    def __init__(self, model_path='yolo26l.pt', conf_thres=0.25, iou_thres=0.45,
                 line_position=0.5, min_trajectory=5, device='cpu'):
        """
        参数:
            model_path: YOLO模型路径
            conf_thres: 检测置信度阈值
            iou_thres: NMS的IoU阈值
            line_position: 虚拟检测线位置 (0~1，相对于画面高度)
            min_trajectory: 最少轨迹帧数过滤
            device: 推理设备
        """
        self.conf_thres = conf_thres
        self.iou_thres = iou_thres
        self.line_position = line_position
        self.min_trajectory = min_trajectory
        self.device = device

        # 加载模型
        model_path = self._resolve_model_path(model_path)
        self.model = YOLO(model_path)

        # 存储所有活跃车辆轨迹
        self.tracks = {}  # {track_id: VehicleInfo}

        # 统计数据
        self.stats = {
            'total_count': 0,
            'up_count': 0,
            'down_count': 0,
            'class_counts': {0: 0, 1: 0, 2: 0},  # car, bus, van
        }

        # 已计数的track ID集合
        self.counted_ids = set()

        # 画面尺寸
        self.frame_width = None
        self.frame_height = None

    def _resolve_model_path(self, model_path):
        """解析模型路径"""
        if os.path.exists(model_path):
            return model_path
        # 在 engine 目录下找
        engine_dir = os.path.dirname(os.path.abspath(__file__))
        alt_path = os.path.join(engine_dir, model_path)
        if os.path.exists(alt_path):
            return alt_path
        # 在 engine/weights 目录下找
        alt_path = os.path.join(engine_dir, 'weights', model_path)
        if os.path.exists(alt_path):
            return alt_path
        # 让 ultralytics 处理（下载）
        return model_path

    def _get_line_y(self):
        """获取检测线的Y坐标（像素）"""
        if self.frame_height is None:
            return 0
        return int(self.frame_height * self.line_position)

    def process_frame(self, frame):
        """
        处理单帧图像

        参数:
            frame: 输入帧 (H, W, 3) BGR格式

        返回:
            annotated_frame: 可视化后的帧
            stats: 当前统计信息
        """
        if frame is None:
            return None, self.stats

        # 记录画面尺寸
        if self.frame_width is None:
            self.frame_height, self.frame_width = frame.shape[:2]

        # YOLO26 检测 + 跟踪
        results = self.model.track(
            frame,
            persist=True,
            conf=self.conf_thres,
            iou=self.iou_thres,
            device=self.device,
            verbose=False,
            tracker='bytetrack.yaml'
        )

        annotated_frame = frame.copy()

        if results and results[0].boxes is not None:
            boxes = results[0].boxes

            if boxes.id is not None:
                track_ids = boxes.id.cpu().numpy().astype(int)
                cls_ids = boxes.cls.cpu().numpy().astype(int)
                confs = boxes.conf.cpu().numpy()
                xywh = boxes.xywh.cpu().numpy()  # [x_center, y_center, width, height]

                # 更新轨迹
                for i in range(len(track_ids)):
                    tid = int(track_ids[i])
                    cid = int(cls_ids[i])
                    conf = float(confs[i])
                    cx, cy, w, h = xywh[i]

                    # 类别名
                    cls_name = self.CLASS_NAMES.get(cid, f'class_{cid}')

                    # 创建或更新轨迹
                    if tid not in self.tracks:
                        self.tracks[tid] = VehicleInfo(tid, cid, cls_name)

                    vehicle = self.tracks[tid]
                    vehicle.positions.append((float(cx), float(cy)))
                    vehicle.class_votes.append(cid)
                    vehicle.frame_count += 1

                    # 更新最大面积
                    area = w * h
                    if area > vehicle.max_area:
                        vehicle.max_area = area

                    # 类别投票更新（用最多出现的类别）
                    from collections import Counter
                    if len(vehicle.class_votes) > 0:
                        most_common = Counter(vehicle.class_votes).most_common(1)[0][0]
                        vehicle.cls_id = most_common
                        vehicle.cls_name = self.CLASS_NAMES.get(most_common, f'class_{most_common}')

                # 更新统计 - 检测线穿越判断
                line_y = self._get_line_y()
                for tid, vehicle in list(self.tracks.items()):
                    if vehicle.counted:
                        continue
                    if len(vehicle.positions) < 2:
                        continue
                    if vehicle.frame_count < self.min_trajectory:
                        continue

                    # 检查穿越检测线
                    # xywh 已经是像素坐标，直接与 line_y 比较
                    prev_y = vehicle.positions[-2][1]
                    curr_y = vehicle.positions[-1][1]

                    if prev_y < line_y <= curr_y:
                        # 从上往下穿过 -> 下行
                        vehicle.direction = 'down'
                        vehicle.counted = True
                        self.counted_ids.add(tid)
                        self.stats['total_count'] += 1
                        self.stats['down_count'] += 1
                        self.stats['class_counts'][vehicle.cls_id] = \
                            self.stats['class_counts'].get(vehicle.cls_id, 0) + 1

                    elif prev_y > line_y >= curr_y:
                        # 从下往上穿过 -> 上行
                        vehicle.direction = 'up'
                        vehicle.counted = True
                        self.counted_ids.add(tid)
                        self.stats['total_count'] += 1
                        self.stats['up_count'] += 1
                        self.stats['class_counts'][vehicle.cls_id] = \
                            self.stats['class_counts'].get(vehicle.cls_id, 0) + 1

            # 绘制可视化信息
            annotated_frame = self._draw_annotations(annotated_frame, boxes)

        # 绘制检测线
        annotated_frame = self._draw_detection_line(annotated_frame)

        # 绘制统计信息
        annotated_frame = self._draw_stats(annotated_frame)

        return annotated_frame, self.stats

    def process_frame_raw(self, frame, frame_index):
        """
        处理单帧图像，返回原始检测数据（不做 OpenCV 绘制）

        参数:
            frame: 输入帧 (H, W, 3) BGR
            frame_index: 当前帧序号

        返回:
            {
                'vehicles': [
                    {'trackId': int, 'class': str, 'conf': float,
                     'bbox': [cx,cy,w,h], 'trajectory': [(x,y),...]}
                ],
                'stats': {...}
            }
        """
        if frame is None:
            return {'vehicles': [], 'stats': self.stats}

        if self.frame_width is None:
            self.frame_height, self.frame_width = frame.shape[:2]

        # YOLO26 检测 + 跟踪
        results = self.model.track(
            frame,
            persist=True,
            conf=self.conf_thres,
            iou=self.iou_thres,
            device=self.device,
            verbose=False,
            tracker='bytetrack.yaml'
        )

        if results and results[0].boxes is not None:
            boxes = results[0].boxes

            if boxes.id is not None:
                track_ids = boxes.id.cpu().numpy().astype(int)
                cls_ids = boxes.cls.cpu().numpy().astype(int)
                confs = boxes.conf.cpu().numpy()
                xywh = boxes.xywh.cpu().numpy()

                for i in range(len(track_ids)):
                    tid = int(track_ids[i])
                    cid = int(cls_ids[i])
                    conf = float(confs[i])
                    cx, cy, w, h = xywh[i]

                    cls_name = self.CLASS_NAMES.get(cid, f'class_{cid}')

                    if tid not in self.tracks:
                        self.tracks[tid] = VehicleInfo(tid, cid, cls_name)

                    vehicle = self.tracks[tid]
                    vehicle.positions.append((float(cx), float(cy)))
                    vehicle.class_votes.append(cid)
                    vehicle.frame_count += 1
                    vehicle.last_conf = conf
                    vehicle.last_seen_frame = frame_index
                    vehicle.last_w = float(w)
                    vehicle.last_h = float(h)

                    area = w * h
                    if area > vehicle.max_area:
                        vehicle.max_area = area

                    from collections import Counter
                    if len(vehicle.class_votes) > 0:
                        most_common = Counter(vehicle.class_votes).most_common(1)[0][0]
                        vehicle.cls_id = most_common
                        vehicle.cls_name = self.CLASS_NAMES.get(most_common, f'class_{most_common}')

                # 检测线穿越判断
                line_y = self._get_line_y()
                for tid, vehicle in list(self.tracks.items()):
                    if vehicle.counted:
                        continue
                    if len(vehicle.positions) < 2:
                        continue
                    if vehicle.frame_count < self.min_trajectory:
                        continue

                    prev_y = vehicle.positions[-2][1]
                    curr_y = vehicle.positions[-1][1]

                    if prev_y < line_y <= curr_y:
                        vehicle.direction = 'down'
                        vehicle.counted = True
                        self.counted_ids.add(tid)
                        self.stats['total_count'] += 1
                        self.stats['down_count'] += 1
                        self.stats['class_counts'][vehicle.cls_id] = \
                            self.stats['class_counts'].get(vehicle.cls_id, 0) + 1

                    elif prev_y > line_y >= curr_y:
                        vehicle.direction = 'up'
                        vehicle.counted = True
                        self.counted_ids.add(tid)
                        self.stats['total_count'] += 1
                        self.stats['up_count'] += 1
                        self.stats['class_counts'][vehicle.cls_id] = \
                            self.stats['class_counts'].get(vehicle.cls_id, 0) + 1

        # 构建返回数据 — 只输出当前活跃或最近计数的车辆
        vehicles = []
        for tid, vehicle in self.tracks.items():
            frames_since = frame_index - vehicle.last_seen_frame
            if vehicle.counted:
                # 已计数：保留 30 帧用于确认
                if frames_since > 30:
                    continue
            else:
                # 未计数：只输出本帧 ByteTrack 检测到的车辆
                # 不在当前帧的说明已离开画面，不输出（避免幽灵框）
                if frames_since > 0:
                    continue
            vehicles.append({
                'trackId': tid,
                'class': vehicle.cls_name,
                'conf': vehicle.last_conf,
                'bbox': [float(vehicle.positions[-1][0]),
                         float(vehicle.positions[-1][1]),
                         vehicle.last_w,
                         vehicle.last_h],
                'trajectory': [(float(p[0]), float(p[1])) for p in vehicle.positions]
            })

        # 清理过期轨迹
        for tid, vehicle in list(self.tracks.items()):
            frames_since = frame_index - vehicle.last_seen_frame
            if vehicle.counted:
                if frames_since > 30:
                    del self.tracks[tid]
            else:
                # 未计数 + 3 帧未出现 → 车辆已离开，清理
                if frames_since > 3:
                    del self.tracks[tid]

        return {'vehicles': vehicles, 'stats': self.stats}

    def _draw_annotations(self, frame, boxes):
        """在帧上绘制检测框、ID、类别、轨迹线"""
        if boxes is None or boxes.id is None:
            return frame

        track_ids = boxes.id.cpu().numpy().astype(int)
        cls_ids = boxes.cls.cpu().numpy().astype(int)
        confs = boxes.conf.cpu().numpy()
        xyxy = boxes.xyxy.cpu().numpy()

        for i in range(len(track_ids)):
            tid = int(track_ids[i])
            cid = int(cls_ids[i])
            conf = float(confs[i])
            x1, y1, x2, y2 = xyxy[i].astype(int)

            # 颜色根据类别
            color = self._get_class_color(cid)

            # 绘制边界框
            cv2.rectangle(frame, (x1, y1), (x2, y2), color, 2)

            # 绘制标签背景
            cls_name = self.CLASS_NAMES.get(cid, f'c{cid}')
            label = f'ID:{tid} {cls_name} {conf:.2f}'
            (label_w, label_h), baseline = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, 0.5, 2)
            cv2.rectangle(frame, (x1, y1 - label_h - 5), (x1 + label_w, y1), color, -1)
            cv2.putText(frame, label, (x1, y1 - 5), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 2)

            # 绘制轨迹线
            if tid in self.tracks:
                vehicle = self.tracks[tid]
                points = []
                for pos in vehicle.positions:
                    points.append((int(pos[0]), int(pos[1])))

                if len(points) > 1:
                    for j in range(1, len(points)):
                        alpha = j / len(points)
                        trail_color = (int(color[0] * alpha), int(color[1] * alpha), int(color[2] * alpha))
                        cv2.line(frame, points[j - 1], points[j], trail_color, 2)

        return frame

    def _draw_detection_line(self, frame):
        """绘制虚拟检测线"""
        line_y = self._get_line_y()
        color = (0, 255, 255)  # 黄色
        cv2.line(frame, (0, line_y), (self.frame_width, line_y), color, 2)

        # 标注方向文字
        cv2.putText(frame, '--- Detection Line ---', (10, line_y - 10),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.6, color, 2)
        cv2.putText(frame, 'UP', (self.frame_width - 80, line_y - 20),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 2)
        cv2.putText(frame, 'DOWN', (self.frame_width - 80, line_y + 30),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 0, 255), 2)

        return frame

    def _draw_stats(self, frame):
        """绘制统计信息面板"""
        overlay = frame.copy()
        panel_x, panel_y = 10, 10
        panel_w, panel_h = 220, 170

        # 半透明背景
        cv2.rectangle(overlay, (panel_x, panel_y),
                      (panel_x + panel_w, panel_y + panel_h), (0, 0, 0), -1)
        cv2.addWeighted(overlay, 0.6, frame, 0.4, 0, frame)

        # 统计文本
        texts = [
            f"Total: {self.stats['total_count']}",
            f"Up: {self.stats['up_count']}   Down: {self.stats['down_count']}",
            f"Car: {self.stats['class_counts'].get(0, 0)}",
            f"Bus: {self.stats['class_counts'].get(1, 0)}",
            f"Van: {self.stats['class_counts'].get(2, 0)}",
            f"Active Tracks: {len(self.tracks)}",
            f"Conf: {self.conf_thres:.2f}",
        ]

        for i, text in enumerate(texts):
            cv2.putText(frame, text, (panel_x + 10, panel_y + 25 + i * 20),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1)

        return frame

    def _get_class_color(self, cls_id):
        """根据类别ID返回颜色"""
        colors = {
            0: (0, 255, 0),    # car -> 绿色
            1: (255, 0, 0),    # bus -> 蓝色
            2: (0, 255, 255),  # van -> 黄色
        }
        return colors.get(cls_id, (255, 255, 255))

    def reset_stats(self):
        """重置统计数据"""
        self.stats = {
            'total_count': 0,
            'up_count': 0,
            'down_count': 0,
            'class_counts': {0: 0, 1: 0, 2: 0},
        }
        self.counted_ids.clear()
        self.tracks.clear()

    def set_conf_threshold(self, conf):
        """设置置信度阈值"""
        self.conf_thres = max(0.01, min(0.99, conf))

    def set_line_position(self, pos):
        """设置检测线位置 (0~1)"""
        self.line_position = max(0.05, min(0.95, pos))

    def get_stats_dict(self):
        """获取统计字典（用于导出CSV等）"""
        return {
            **self.stats,
            'active_tracks': len(self.tracks),
            'conf_threshold': self.conf_thres,
            'line_position': self.line_position,
        }

    def export_csv(self, filepath):
        """导出统计数据到CSV"""
        import csv
        stats = self.get_stats_dict()
        with open(filepath, 'w', newline='', encoding='utf-8') as f:
            writer = csv.writer(f)
            writer.writerow(['metric', 'value'])
            for key, value in stats.items():
                if isinstance(value, dict):
                    for k, v in value.items():
                        writer.writerow([f'{key}_{k}', v])
                else:
                    writer.writerow([key, value])
        print(f"统计已导出: {filepath}")
