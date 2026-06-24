"""
测试脚本 - 用UA-DETRAC数据集的图片序列模拟视频流测试检测+跟踪+统计
"""

import cv2
import os
import sys
from pathlib import Path

from counter_engine import TrafficCounter


def test_on_image_sequence(seq_name='MVI_20011', max_frames=200, model_path='yolo26l.pt'):
    """
    用UA-DETRAC数据集的连续图片序列测试

    参数:
        seq_name: 视频序列名
        max_frames: 最多处理帧数
        model_path: YOLO模型路径
    """
    # 图片序列目录
    img_dir = os.path.join(
        os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
        '..',
        'UA-DETRAC(车辆检测数据集8250车辆)',
        'DETRAC-train-data',
        'Insight-MVT_Annotation_Train',
        seq_name
    )

    if not os.path.exists(img_dir):
        print(f"图片目录不存在: {img_dir}")
        return

    # 获取所有图片
    images = sorted([f for f in os.listdir(img_dir) if f.endswith('.jpg')])
    images = images[:min(max_frames, len(images))]
    print(f"找到 {len(images)} 张图片 in {seq_name}")

    # 初始化计数器
    counter = TrafficCounter(
        model_path=model_path,
        conf_thres=0.25,
        line_position=0.6,
        device='cpu'
    )

    # 读取第一帧获取尺寸
    first_frame = cv2.imread(os.path.join(img_dir, images[0]))
    if first_frame is None:
        print("无法读取第一帧")
        return

    height, width = first_frame.shape[:2]
    print(f"图片尺寸: {width}x{height}")

    # 逐帧处理
    for i, img_name in enumerate(images):
        frame = cv2.imread(os.path.join(img_dir, img_name))
        if frame is None:
            continue

        annotated, stats = counter.process_frame(frame)

        if i % 30 == 0:
            print(f"帧 {i+1}/{len(images)}: Total={stats['total_count']}, "
                  f"Up={stats['up_count']}, Down={stats['down_count']}, "
                  f"Car={stats['class_counts'].get(0,0)}, "
                  f"Bus={stats['class_counts'].get(1,0)}, "
                  f"Van={stats['class_counts'].get(2,0)}")

    print(f"\n测试完成! 处理 {len(images)} 帧")
    print(f"最终统计:")
    print(f"  总车流量: {stats['total_count']}")
    print(f"  上行: {stats['up_count']}, 下行: {stats['down_count']}")
    print(f"  Car: {stats['class_counts'].get(0, 0)}")
    print(f"  Bus: {stats['class_counts'].get(1, 0)}")
    print(f"  Van: {stats['class_counts'].get(2, 0)}")
    print(f"  活跃轨迹: {len(counter.tracks)}")

    return stats


if __name__ == '__main__':
    test_on_image_sequence('MVI_20011', max_frames=300)
