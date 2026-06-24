# Gui_for_Yolo26_TrafficStream

基于 YOLO26 + ByteTrack 的车流量检测系统，C++ Qt 桌面 GUI + Python 推理引擎，QProcess + JSON Lines 协议通信。

## 功能特性

- **双模式支持**：图片文件夹（逐帧）和视频文件
- **YOLO26 检测**：car / bus / van 三类车辆识别
- **ByteTrack 多目标跟踪**：ID 持久、轨迹可视化
- **检测线计数**：自定义虚拟线，上下行分别统计
- **静止车辆过滤**：停车 2 帧后自动隐藏框
- **GPU 加速**：支持 CUDA
- **CSV 导出**：每帧统计数据一键导出
- **两步停止**：首次只卸载 Python，二次清空全部

## 项目结构

```
Gui_for_Yolo26_TrafficStream/
├── gui/                        # C++ Qt GUI 源码
│   ├── gui.pro                 # qmake 工程文件
│   ├── main.cpp                # 程序入口
│   ├── protocol.h/cpp          # JSON Lines 序列化/反序列化
│   ├── pythonmanager.h/cpp     # QProcess 管理 + 全帧存储
│   ├── mainwindow.h/cpp        # 主窗口：布局编排、信号连线
│   ├── frameview.h/cpp         # 画面显示：底图 + 检测叠加
│   ├── controlpanel.h/cpp      # 左侧面板：来源/参数/播放
│   └── statspanel.h/cpp        # 右侧面板：统计/目标列表
├── engine/                     # Python 推理引擎
│   ├── main.py                 # headless JSON Lines 入口
│   ├── counter_engine.py       # 核心引擎（YOLO + ByteTrack）
│   ├── run.py                  # 交互式调试入口（cv2.imshow）
│   ├── train.py                # 训练脚本
│   ├── test_tracking.py        # 跟踪测试
│   ├── convert_ua_detrac.py    # UA-DETRAC XML → YOLO 格式
│   ├── fix_encoding.py         # 编码修复
│   ├── fix_dataset.py          # 数据集结构修复
│   ├── data.yaml               # 数据集配置
│   ├── requirements.txt        # Python 依赖
│   └── weights/
│       └── best.pt             # 训练产出权重
├── app.tar.xz                  # 打包发布压缩包（windeployqt 输出）
└── data/                       # 数据集
```

## 环境与依赖

### Qt 侧

| 平台 | 要求 |
|------|------|
| Windows | Qt 5.15+, MSVC 2022, vcpkg OpenCV (x64-windows-static-md) |
| Linux | Qt 5.15+, libopencv-dev (pkg-config) |
| 通用 | C++23 (`/utf-8` on MSVC) |

### Python 侧

| 包 | 版本 | 用途 |
|---|---|---|
| torch | ≥2.0 | 深度学习推理 |
| ultralytics | ≥8.3 | YOLO26 + ByteTrack |
| opencv-python | ≥4.8 | 图片/视频 I/O |
| numpy | ≥1.24 | 数值计算 |

```bash
pip install -r engine/requirements.txt
```

## 编译

### Windows

```bash
# 安装 OpenCV（一次性）
vcpkg install opencv4:x64-windows-static-md --x-install-root=P:/vcpkg-static-md

# Qt Creator 打开 gui/gui.pro 构建
# 或命令行：
cd gui
qmake gui.pro
nmake release
```

### Linux

```bash
sudo apt install qt5-default libopencv-dev
cd gui && qmake && make -j$(nproc)
```

## 运行
需要使用windeployqt或linuxdeployqt进行打包，或是在Qt环境中运行
```bash
./gui
```

### 操作流程

1. **选择来源** — 点击「选择来源 ▼」，选 📁 图片文件夹 或 🎬 视频文件
2. **加载检测代码** — 选 `engine/main.py`
3. **加载虚拟环境** — 选 Python venv 目录（可选，不选则用系统 Python）
4. **调节参数** — 置信度阈值、检测线位置、GPU 开关
5. **▶ Run 检测** — 启动 Python 进程，开始检测
6. **播放控制** — ▶ 播放 / ⏸ 暂停 / ⏹ 停止 / ◀◀ 跳帧
7. **导出 CSV** — 保存统计数据

### 两种工作模式

| | 观图模式 | 检测模式 |
|---|---|---|
| Python 进程 | 未启动 | 已启动 |
| 画面 | 纯图片/视频 | 底图 + 检测框 + 轨迹 |
| 统计面板 | 不显示 | 实时统计 |
| CSV 导出 | 不可用 | 可用 |

### 视频播放

选择视频文件后，自动顺序解码全部帧并缓存为临时 JPEG，播放时从磁盘直接加载，无 seek 延迟。关闭或切换来源时自动清理临时文件。

## 通信协议

GUI 通过 **QProcess** 启动 Python，命令行参数传递配置，stdout 逐行返回 JSON。

### GUI → Python（CLI 参数）

```bash
# 图片文件夹模式
python engine/main.py --folder /path/to/images --threshold 0.50 --line 50 --device cpu

# 视频文件模式
python engine/main.py --source /path/to/video.mp4 --threshold 0.50 --line 50 --device cuda
```

| 参数 | 类型 | 默认 | 说明 |
|------|------|------|------|
| `--folder` | path | — | 图片文件夹 |
| `--source` | path | — | 视频文件 |
| `--threshold` | float | 0.5 | 置信度阈值 |
| `--line` | int | 50 | 检测线位置 (0–100) |
| `--model` | path | best.pt | YOLO 模型路径 |
| `--device` | cpu\|cuda | cpu | 推理设备 |

### Python → GUI（stdout JSON Lines）

每帧一行 JSON，`ensure_ascii=False`，`flush=True`：

```json
{
  "frame": 0,
  "vehicles": [
    {
      "trackId": 1,
      "class": "car",
      "conf": 0.92,
      "bbox": [0.1, 0.2, 0.05, 0.08],
      "trajectory": [[0.10, 0.20], [0.11, 0.22]]
    }
  ],
  "stats": {
    "total": 5,
    "up": 3,
    "down": 2,
    "byClass": {"car": 3, "bus": 1, "van": 1}
  },
  "line": 0.5
}
```

- `bbox`: 归一化 `[x, y, w, h]`，值域 `[0, 1]`
- `trajectory`: 归一化轨迹点序列
- `stats`: 累计值
- `line`: 检测线归一化位置

## 架构要点

- **全帧存储**：Python 全速推帧，GUI 消费者线程写入 `std::vector<FrameData>`。UI 按播放速率读取，暂停不停止 Python。
- **帧缓存到磁盘**：视频文件选择时顺序解码全部帧为 `%TEMP%/sj_frames_*` 临时 JPEG，播放时 O(1) 文件加载，避免逐帧 seek 卡顿。
- **停止两步清**：首次停止 → 卸载 Python + 清检测数据；再次停止 → 清空来源，回到初始状态。
- **归一化坐标**：Python 输出 `[0,1]` 归一化 bbox / 轨迹，FrameView 通过 `translate + scale` 映射到像素坐标，自适应窗口缩放。
- **静止车辆过滤**：连续 2 帧中心点位移 < 0.1% 则隐藏，移动后恢复。已移除车辆不清除跟踪状态，避免闪烁。
- **幽灵框清理**：仅输出 ByteTrack 当前帧检测到的车辆；已计数轨迹保留 30 帧，未计数 3 帧不出现则清理。

## 数据集

- **来源**：UA-DETRAC（车辆检测数据集，8250 车辆）
- **类别**：car (0), bus (1), van (2)
- **分辨率**：960×540
- **格式**：YOLO（归一化 `cx cy w h`）


