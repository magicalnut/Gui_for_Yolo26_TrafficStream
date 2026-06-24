"""修复 train.txt 和 val.txt 的编码问题（GBK→UTF-8）"""
import os
import sys

# 项目根目录（脚本在 scripts/ 中，父目录是根目录）
project_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
dataset_dir = os.path.join(project_root, 'data', 'dataset')
labels_dir = os.path.join(project_root, 'data', 'labels')

# UA-DETRAC 图片目录（必须和磁盘上完全一致）
img_dir = os.path.join(
    os.path.dirname(project_root),  # 深度学习/
    'UA-DETRAC(车辆检测数据集8250车辆)',
    'DETRAC-train-data',
    'Insight-MVT_Annotation_Train'
)

# 读取旧的 train.txt/val.txt 用二进制，提取序列名
def extract_sequences(filepath):
    """从旧文件提取序列名和对应的split"""
    seqs = set()
    if not os.path.exists(filepath):
        return seqs
    with open(filepath, 'rb') as f:
        for line in f:
            try:
                text = line.decode('utf-8', errors='replace')
            except:
                text = line.decode('gbk', errors='replace')
            for p in text.replace('\\', '/').split('/'):
                if p.startswith('MVI_'):
                    seqs.add(p)
                    break
    return seqs

train_seqs = extract_sequences(os.path.join(dataset_dir, 'train.txt'))
val_seqs = extract_sequences(os.path.join(dataset_dir, 'val.txt'))
all_seqs = sorted(train_seqs | val_seqs)

print(f"训练序列: {len(train_seqs)}, 验证序列: {len(val_seqs)}, 总计: {len(all_seqs)}")

# 按序列重新生成文件列表，用 UTF-8 写入
for split_name, seqs in [('train', train_seqs), ('val', val_seqs)]:
    paths = []
    for seq in sorted(seqs):
        seq_dir = os.path.join(img_dir, seq)
        if not os.path.exists(seq_dir):
            print(f"  [警告] 序列目录不存在: {seq_dir}")
            continue
        for fname in sorted(os.listdir(seq_dir)):
            if fname.endswith('.jpg'):
                full = os.path.join(seq_dir, fname).replace('\\', '/')
                paths.append(full)

    out_path = os.path.join(dataset_dir, f'{split_name}.txt')
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(paths))

    print(f"{split_name}.txt: {len(paths)} 张图片")

# 验证
with open(os.path.join(dataset_dir, 'train.txt'), 'r', encoding='utf-8') as f:
    first = f.readline().strip()
print(f"\n验证 train.txt 第一行:")
print(f"  {first[:80]}...")
print(f"  文件存在: {os.path.exists(first)}")
