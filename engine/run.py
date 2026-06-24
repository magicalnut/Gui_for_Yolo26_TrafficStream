"""
车流量检测系统 - 主程序入口
支持视频文件和摄像头输入
"""

import cv2
import os
import sys
from pathlib import Path

# 将项目根目录设为工作目录，确保能找到模型文件
project_root = Path(__file__).resolve().parent.parent
os.chdir(project_root)

from counter_engine import TrafficCounter


def process_video(video_path, model_path='yolo26l.pt', conf=0.25,
                  line_pos=0.5, output_path=None, display=True):
    """
    处理视频文件或摄像头

    参数:
        video_path: 视频路径 或 摄像头ID (如 '0')
        model_path: YOLO模型路径
        conf: 置信度阈值
        line_pos: 检测线位置 (0~1)
        output_path: 输出视频保存路径 (None=不保存)
        display: 是否显示实时画面
    """
    # 初始化计数器
    counter = TrafficCounter(
        model_path=model_path,
        conf_thres=conf,
        line_position=line_pos,
        device='cpu'
    )

    if video_path is None:
        print("错误: 未指定视频源。请使用 --source 参数指定视频路径或摄像头ID")
        print("例如: --source 0        (摄像头)")
        print("例如: --source video.mp4 (视频文件)")
        print("例如: --source video.mp4 --model runs/train/yolo26l_ua_detrac/weights/best.pt")
        return

    # 打开视频
    if video_path.isdigit():
        cap = cv2.VideoCapture(int(video_path))
        source_name = f'Camera {video_path}'
    else:
        cap = cv2.VideoCapture(video_path)
        source_name = os.path.basename(video_path)

    if not cap.isOpened():
        print(f"无法打开视频源: {video_path}")
        return

    # 获取视频信息
    fps = cap.get(cv2.CAP_PROP_FPS)
    width = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))
    height = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
    total_frames = int(cap.get(cv2.CAP_PROP_FRAME_COUNT))

    print(f"视频源: {source_name}")
    print(f"分辨率: {width}x{height}, FPS: {fps:.1f}, 总帧数: {total_frames}")

    # 视频输出
    writer = None
    if output_path:
        os.makedirs(os.path.dirname(output_path) if os.path.dirname(output_path) else '.', exist_ok=True)
        fourcc = cv2.VideoWriter_fourcc(*'mp4v')
        writer = cv2.VideoWriter(output_path, fourcc, fps, (width, height))

    frame_count = 0
    while True:
        ret, frame = cap.read()
        if not ret:
            break

        frame_count += 1

        # 处理帧
        annotated_frame, stats = counter.process_frame(frame)

        if writer:
            writer.write(annotated_frame)

        if display and annotated_frame is not None:
            cv2.imshow('Traffic Counter - 车流量检测系统', annotated_frame)

            # 按键控制
            key = cv2.waitKey(1) & 0xFF
            if key == ord('q') or key == 27:  # q 或 ESC 退出
                break
            elif key == ord('r'):  # r 重置统计
                counter.reset_stats()
                print("统计已重置")
            elif key == ord('+'):  # + 提高置信度
                counter.set_conf_threshold(counter.conf_thres + 0.05)
                print(f"置信度阈值: {counter.conf_thres:.2f}")
            elif key == ord('-'):  # - 降低置信度
                counter.set_conf_threshold(counter.conf_thres - 0.05)
                print(f"置信度阈值: {counter.conf_thres:.2f}")
            elif key == ord('['):  # [ 检测线上移
                counter.set_line_position(counter.line_position - 0.05)
                print(f"检测线位置: {counter.line_position:.2f}")
            elif key == ord(']'):  # ] 检测线下移
                counter.set_line_position(counter.line_position + 0.05)
                print(f"检测线位置: {counter.line_position:.2f}")

        # 每100帧打印一次进度
        if frame_count % 100 == 0:
            print(f"已处理 {frame_count}/{total_frames} 帧, 当前统计: {stats['total_count']}")

    # 清理
    cap.release()
    if writer:
        writer.release()
    if display:
        cv2.destroyAllWindows()

    print(f"\n处理完成! 共 {frame_count} 帧")
    print(f"最终统计:")
    print(f"  总车流量: {stats['total_count']}")
    print(f"  上行: {stats['up_count']}, 下行: {stats['down_count']}")
    print(f"  Car: {stats['class_counts'].get(0, 0)}")
    print(f"  Bus: {stats['class_counts'].get(1, 0)}")
    print(f"  Van: {stats['class_counts'].get(2, 0)}")

    return stats


def main():
    import argparse

    parser = argparse.ArgumentParser(description='车流量检测系统')
    parser.add_argument('--source', type=str, default=None,
                        help='视频路径或摄像头ID (如 0)')
    parser.add_argument('--model', type=str, default='yolo26l.pt',
                        help='YOLO模型路径')
    parser.add_argument('--conf', type=float, default=0.25,
                        help='置信度阈值')
    parser.add_argument('--line-pos', type=float, default=0.5,
                        help='检测线位置 (0~1)')
    parser.add_argument('--output', type=str, default=None,
                        help='输出视频保存路径')
    parser.add_argument('--no-display', action='store_true',
                        help='不显示实时画面')

    args = parser.parse_args()

    # 如果没有指定源，尝试打开默认的测试视频
    source = args.source

    # 处理
    process_video(
        video_path=source,
        model_path=args.model,
        conf=args.conf,
        line_pos=args.line_pos,
        output_path=args.output,
        display=not args.no_display
    )


if __name__ == '__main__':
    main()
