"""
UA-DETRAC → YOLO 格式转换脚本（优化版，不复制图片）

输入：
  - XML标注文件: DETRAC-Train-Annotations-XML/*.xml
  - 图片文件: DETRAC-train-data/Insight-MVT_Annotation_Train/MVI_XXXXX/img*.jpg
输出：
  - YOLO标签: data/labels/ 目录下
  - data.yaml: 指向原始图片路径
  - 数据集划分: data/dataset/train.txt, val.txt

类别: car=0, bus=1, van=2
"""

import xml.etree.ElementTree as ET
import glob
import os
import random
from collections import Counter

# ========== 配置 ==========
RAW_DIR = r'../UA-DETRAC(车辆检测数据集8250车辆)'
XML_DIR = os.path.join(RAW_DIR, 'DETRAC-Train-Annotations-XML', 'DETRAC-Train-Annotations-XML')
IMG_DIR = os.path.join(RAW_DIR, 'DETRAC-train-data', 'Insight-MVT_Annotation_Train')

OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(__file__)), 'data')
LABELS_DIR = os.path.join(OUT_DIR, 'labels')
DATASET_DIR = os.path.join(OUT_DIR, 'dataset')

TRAIN_RATIO = 0.8
RANDOM_SEED = 42

CLASS_MAP = {'car': 0, 'bus': 1, 'van': 2}
CLASS_NAMES = ['car', 'bus', 'van']
IMG_WIDTH, IMG_HEIGHT = 960, 540


def process_sequence(xml_path):
    """解析单个XML，返回 {img_rel_path: [(class_id, cx, cy, w, nh)]}"""
    labels = {}
    root = ET.parse(xml_path).getroot()
    seq_name = root.get('name')

    for frame in root.findall('frame'):
        frame_num = int(frame.get('num'))
        img_rel = f"{seq_name}/img{frame_num:05d}.jpg"

        targets = []
        for target in frame.findall('.//target'):
            attr = target.find('attribute')
            box = target.find('box')
            if attr is None or box is None:
                continue
            vtype = attr.get('vehicle_type')
            if vtype not in CLASS_MAP:
                continue

            left = float(box.get('left'))
            top = float(box.get('top'))
            w = float(box.get('width'))
            h = float(box.get('height'))

            cx = (left + w / 2) / IMG_WIDTH
            cy = (top + h / 2) / IMG_HEIGHT
            nw = w / IMG_WIDTH
            nh = h / IMG_HEIGHT

            targets.append((CLASS_MAP[vtype],
                            max(0.0, min(1.0, cx)),
                            max(0.0, min(1.0, cy)),
                            max(0.0, min(1.0, nw)),
                            max(0.0, min(1.0, nh))))

        if targets:
            labels[img_rel] = targets

    return labels, seq_name


def main():
    xml_files = sorted(glob.glob(os.path.join(XML_DIR, '*.xml')))
    print(f"找到 {len(xml_files)} 个XML标注文件")

    # 第一阶段：解析所有XML
    all_labels = {}
    seq_frames = Counter()  # seq_name -> frame count

    for xml_path in xml_files:
        labels, seq_name = process_sequence(xml_path)
        all_labels.update(labels)
        seq_frames[seq_name] = len(labels)

    print(f"解析完毕: {len(all_labels)} 张含标注的图片")

    # 第二阶段：写出标签文件（不复制图片）
    os.makedirs(LABELS_DIR, exist_ok=True)
    seq_images = {}  # seq_name -> [img_rel_path, ...]

    for img_rel, targets in all_labels.items():
        seq_name = img_rel.split('/')[0]
        img_name = img_rel.split('/')[1]

        label_dir = os.path.join(LABELS_DIR, seq_name)
        os.makedirs(label_dir, exist_ok=True)

        label_path = os.path.join(label_dir, img_name.replace('.jpg', '.txt'))
        with open(label_path, 'w') as f:
            for cid, cx, cy, nw, nh in targets:
                f.write(f"{cid} {cx:.6f} {cy:.6f} {nw:.6f} {nh:.6f}\n")

        if seq_name not in seq_images:
            seq_images[seq_name] = []
        seq_images[seq_name].append(img_rel)

    print(f"标签文件已写入: {LABELS_DIR}")

    # 第三阶段：按序列划分 train/val
    random.seed(RANDOM_SEED)
    sequences = sorted(seq_images.keys())
    random.shuffle(sequences)

    total_imgs = sum(len(v) for v in seq_images.values())
    target_train = int(total_imgs * TRAIN_RATIO)

    train_seqs = []
    train_count = 0
    for seq in sequences:
        if train_count < target_train:
            train_seqs.append(seq)
            train_count += len(seq_images[seq])

    val_seqs = [s for s in sequences if s not in train_seqs]
    val_count = total_imgs - train_count

    print(f"\n数据集划分:")
    print(f"  训练集: {len(train_seqs)} 序列, {train_count} 图片")
    print(f"  验证集: {len(val_seqs)} 序列, {val_count} 图片")

    # 写入文件列表
    os.makedirs(DATASET_DIR, exist_ok=True)
    for split_name, seqs in [('train', train_seqs), ('val', val_seqs)]:
        paths = []
        for seq in seqs:
            for img_rel in seq_images[seq]:
                abs_path = os.path.abspath(os.path.join(IMG_DIR, img_rel))
                # 检查文件是否存在
                if os.path.exists(abs_path):
                    paths.append(abs_path.replace('\\', '/'))
        out_path = os.path.join(DATASET_DIR, f'{split_name}.txt')
        with open(out_path, 'w') as f:
            f.write('\n'.join(paths))
        print(f"  {split_name}.txt: {len(paths)} 张图片")

    # 第四阶段：生成 data.yaml
    labels_abs = os.path.abspath(LABELS_DIR).replace('\\', '/')
    yaml_path = os.path.join(os.path.dirname(OUT_DIR), 'data.yaml')
    with open(yaml_path, 'w') as f:
        f.write(f"# UA-DETRAC 车辆检测数据集\n")
        f.write(f"path: {labels_abs}/..\n")  # 数据集根目录（data/）
        f.write(f"train: dataset/train.txt\n")  # 相对于path
        f.write(f"val: dataset/val.txt\n")
        f.write(f"nc: {len(CLASS_NAMES)}\n")
        f.write(f"names: {CLASS_NAMES}\n")
    print(f"\ndata.yaml: {yaml_path}")

    # 第五阶段：打印统计
    class_counts = Counter()
    for targets in all_labels.values():
        for cid, _, _, _, _ in targets:
            class_counts[cid] += 1

    print(f"\n{'='*50}")
    print(f"数据转换完成!")
    print(f"{'='*50}")
    print(f"  标注图片数: {len(all_labels)}")
    print(f"  总标注框数: {sum(class_counts.values())}")
    print(f"  各类别:")
    for cid in sorted(class_counts.keys()):
        print(f"    {cid} ({CLASS_NAMES[cid]}): {class_counts[cid]}")
    print(f"{'='*50}")


if __name__ == '__main__':
    main()
