"""
YOLO26 模型训练脚本
基于 UA-DETRAC 数据集进行迁移学习
"""

import os
import sys
from pathlib import Path

# 将项目根目录加入路径，确保能找到 yolo26l.pt 和 data.yaml
project_root = Path(__file__).resolve().parent.parent
os.chdir(project_root)
sys.path.insert(0, str(project_root))

from ultralytics import YOLO
import torch

def main():
    # 检查设备
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    print(f"使用设备: {device}")
    print(f"工作目录: {os.getcwd()}")

    # 检查权重文件是否存在
    weight_path = project_root / 'yolo26n.pt'
    if not weight_path.exists():
        print(f"错误: 未找到 {weight_path}")
        print("请将 yolo26l.pt 放在项目根目录后重试")
        return

    # 加载预训练模型
    model = YOLO(str(weight_path))
    print(f"模型加载完成: {weight_path}")

    # 检查 data.yaml
    yaml_path = project_root / 'data.yaml'
    if not yaml_path.exists():
        print(f"错误: 未找到 {yaml_path}")
        return

    # 开始训练
    results = model.train(
        data=str(yaml_path),
        epochs=50,              # 训练轮数，可根据需要调整
        imgsz=640,              # 输入图片尺寸
        batch=16,               # batch size (GPU可用时调大)
        device=device,          # 自动选择设备
        patience=20,            # early stopping
        lr0=0.001,              # 初始学习率
        lrf=0.01,               # 最终学习率比例
        warmup_epochs=3,        # 预热轮数
        optimizer='AdamW',      # 优化器
        cos_lr=True,            # 余弦学习率调度
        augment=True,           # 启用训练数据增强
        amp=True,               # AMP混合精度训练（遇NaN或mAP=0时设为False）
        seed=42,                # 随机种子
        workers=4,              # 数据加载线程数
        project='runs/train',   # 输出目录
        name='yolo26l_ua_detrac',  # 实验名称
        exist_ok=True,          # 允许覆盖
        verbose=True,           # 详细日志
    )

    print("训练完成!")
    print(f"最佳模型保存在: {results.save_dir}/weights/best.pt")

    # 评估
    metrics = model.val(data='data.yaml')
    print(f"\n评估结果:")
    print(f"  mAP@0.5:     {metrics.box.map50:.4f}")
    print(f"  mAP@0.5:0.95: {metrics.box.map:.4f}")
    print(f"  Precision:   {metrics.box.mp:.4f}")
    print(f"  Recall:      {metrics.box.mr:.4f}")

    # 导出 ONNX
    model.export(format='onnx', imgsz=640)
    print("模型已导出为 ONNX 格式")


if __name__ == '__main__':
    main()
