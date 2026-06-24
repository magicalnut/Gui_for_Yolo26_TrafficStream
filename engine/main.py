"""
车流量检测系统 - headless JSON Lines 入口
供 C++ Qt GUI 通过 QProcess 调用，逐帧检测图片文件夹并 stdout 输出 JSON
"""

import argparse
import sys
import os
import json
import glob
import re
import cv2
from counter_engine import TrafficCounter


def scan_folder(folder):
    """扫描图片文件夹，返回排序后的路径列表"""
    exts = ('*.jpg', '*.jpeg', '*.png', '*.bmp')
    files = []
    for ext in exts:
        files.extend(glob.glob(os.path.join(folder, ext)))
        files.extend(glob.glob(os.path.join(folder, ext.upper())))
    files = sorted(set(files))
    return files


def translate(result, img_w, img_h, frame_index, line_pos):
    """
    翻译层：像素坐标 → 归一化坐标，stats 键名转换
    """
    vehicles = []
    for v in result['vehicles']:
        cx, cy, w, h = v['bbox']
        vehicles.append({
            'trackId': v['trackId'],
            'class': v['class'],
            'conf': round(v['conf'], 4),
            'bbox': [(cx - w/2) / img_w, (cy - h/2) / img_h, w / img_w, h / img_h],
            'trajectory': [
                [px / img_w, py / img_h] for px, py in v['trajectory']
            ]
        })

    s = result['stats']
    stats = {
        'total': s['total_count'],
        'up': s['up_count'],
        'down': s['down_count'],
        'byClass': {
            'car': s['class_counts'].get(0, 0),
            'bus': s['class_counts'].get(1, 0),
            'van': s['class_counts'].get(2, 0),
        }
    }

    return {'frame': frame_index, 'vehicles': vehicles, 'stats': stats,
            'line': line_pos}


def main():
    parser = argparse.ArgumentParser(description='车流量检测 - headless JSON Lines')
    parser.add_argument('--folder', type=str, default=None,
                        help='图片文件夹路径')
    parser.add_argument('--source', type=str, default=None,
                        help='视频文件路径')
    parser.add_argument('--threshold', type=float, default=0.5,
                        help='置信度阈值 (0~1)')
    parser.add_argument('--line', type=int, default=50,
                        help='检测线位置 (0~100)')
    parser.add_argument('--model', type=str, default='best.pt',
                        help='YOLO 模型路径')
    parser.add_argument('--device', type=str, default='cpu',
                        choices=['cpu', 'cuda'],
                        help='推理设备 (cpu/cuda)')
    args = parser.parse_args()

    if not args.folder and not args.source:
        print(json.dumps({'error': '必须指定 --folder 或 --source'}), flush=True)
        sys.exit(1)

    # 初始化引擎
    counter = TrafficCounter(
        model_path=args.model,
        conf_thres=args.threshold,
        line_position=args.line / 100.0,
        device=args.device
    )

    line_pos = args.line / 100.0

    if args.source:
        # 视频模式
        if not os.path.isfile(args.source):
            print(json.dumps({'error': f'视频文件不存在: {args.source}'}), flush=True)
            sys.exit(1)

        cap = cv2.VideoCapture(args.source)
        if not cap.isOpened():
            print(json.dumps({'error': f'无法打开视频: {args.source}'}), flush=True)
            sys.exit(1)

        frame_index = 0
        while True:
            ret, frame = cap.read()
            if not ret:
                break

            result = counter.process_frame_raw(frame, frame_index)

            img_h, img_w = frame.shape[:2]
            output = translate(result, img_w, img_h, frame_index, line_pos)

            print(json.dumps(output, ensure_ascii=False), flush=True)
            frame_index += 1

        cap.release()

    else:
        # 图片文件夹模式
        if not os.path.isdir(args.folder):
            print(json.dumps({'error': f'文件夹不存在: {args.folder}'}), flush=True)
            sys.exit(1)

        image_files = scan_folder(args.folder)
        if not image_files:
            print(json.dumps({'error': f'文件夹内无图片: {args.folder}'}), flush=True)
            sys.exit(1)

        for frame_index, path in enumerate(image_files):
            frame = cv2.imread(path)
            if frame is None:
                continue

            result = counter.process_frame_raw(frame, frame_index)

            img_h, img_w = frame.shape[:2]
            output = translate(result, img_w, img_h, frame_index, line_pos)

            print(json.dumps(output, ensure_ascii=False), flush=True)


if __name__ == '__main__':
    main()
