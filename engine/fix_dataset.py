"""
修复数据集结构：创建 data/images/ 目录，让 Ultralytics 能找到标签

Ultralytics 的标签查找规则：
  图片: {base}/images/MVI_X/img.jpg
  标签: {base}/labels/MVI_X/img.txt
"""

import os
import shutil
from pathlib import Path

project_root = Path(__file__).resolve().parent.parent
data_dir = project_root / 'data'
images_dir = data_dir / 'images'
labels_dir = data_dir / 'labels'
dataset_dir = data_dir / 'dataset'

# UA-DETRAC 原始图片目录
img_source = Path(r'C:\Users\28332\Desktop\深度学习\UA-DETRAC(车辆检测数据集8250车辆)\DETRAC-train-data\Insight-MVT_Annotation_Train')

print(f"图片源: {img_source}")
print(f"目标: {images_dir}")

# 创建 images 目录（按序列组织，和 labels 结构一致）
os.makedirs(images_dir, exist_ok=True)

count = 0
for seq_dir in sorted(img_source.iterdir()):
    if not seq_dir.is_dir() or not seq_dir.name.startswith('MVI_'):
        continue
    target_seq = images_dir / seq_dir.name
    os.makedirs(target_seq, exist_ok=True)

    for img_file in sorted(seq_dir.iterdir()):
        if not img_file.name.endswith('.jpg'):
            continue
        target = target_seq / img_file.name
        # 用硬链接（不占额外空间），不行则复制
        try:
            os.link(str(img_file), str(target))
        except:
            shutil.copy2(str(img_file), str(target))
        count += 1

    if count % 10000 == 0:
        print(f"  已处理 {count} 张图片...")

print(f"\n图片链接完成: {count} 张")

# 重新生成 train.txt / val.txt（相对路径）
# 从 labels 目录获取序列列表
train_seqs = set()
val_seqs = set()

old_train = dataset_dir / 'train.txt'
old_val = dataset_dir / 'val.txt'

def read_seqs(filepath):
    seqs = set()
    if filepath.exists():
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            for line in f:
                p = line.strip()
                parts = p.replace('\\', '/').split('/')
                for part in parts:
                    if part.startswith('MVI_'):
                        seqs.add(part)
                        break
    return seqs

train_seqs = read_seqs(old_train)
val_seqs = read_seqs(old_val)

print(f"训练序列: {len(train_seqs)}, 验证序列: {len(val_seqs)}")

# 生成相对路径的 train.txt / val.txt
for split_name, seqs in [('train', train_seqs), ('val', val_seqs)]:
    paths = []
    for seq in sorted(seqs):
        seq_img_dir = images_dir / seq
        if not seq_img_dir.exists():
            continue
        for fname in sorted(os.listdir(str(seq_img_dir))):
            if fname.endswith('.jpg'):
                # 用相对路径: images/MVI_XXXXX/img.jpg
                paths.append(f'images/{seq}/{fname}')

    out_path = dataset_dir / f'{split_name}.txt'
    with open(str(out_path), 'w', encoding='utf-8') as f:
        f.write('\n'.join(paths))
    print(f"{split_name}.txt: {len(paths)} 张图片 (相对路径)")

# 更新 data.yaml
yaml_path = project_root / 'data.yaml'
yaml_content = f"""# UA-DETRAC Vehicle Detection Dataset
path: {data_dir.as_posix()}
train: dataset/train.txt
val: dataset/val.txt
nc: 3
names: ['car', 'bus', 'van']
"""
with open(str(yaml_path), 'w', encoding='utf-8') as f:
    f.write(yaml_content)

print(f"\ndata.yaml 已更新: {yaml_path}")
print("修复完成！现在 Ultralytics 可以找到标签了。")
