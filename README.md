# Gui_for_Yolo26_TrafficStream

C++ Qt 桌面 GUI + Python YOLO 推理引擎的车流量检测系统，QProcess + JSON Lines 协议通信。

## 项目结构

```
Gui_for_Yolo26_TrafficStream/
├── gui/                    # C++ Qt GUI 源码
│   ├── gui.pro             # qmake 工程文件 (Qt 5.15+)
│   ├── main.cpp            # 程序入口
│   ├── protocol.h/cpp      # 通信协议：结构体定义 + JSON 序列化/反序列化
│   ├── pythonmanager.h/cpp # QProcess 生命周期管理 + 全帧存储 (std::vector)
│   ├── mainwindow.h/cpp    # 主窗口：布局编排、信号连线、CSV 导出
│   ├── frameview.h/cpp     # 画面显示：QImage 底图 + 检测框/标签/检测线叠加
│   ├── controlpanel.h/cpp  # 左侧控制面板：文件夹/脚本/venv 加载、参数调节、播放控制
│   └── statspanel.h/cpp    # 右侧统计面板：车流量实时显示
├── engine/                 # Python 推理引擎（待实现）
│   └── main.py             # 入口：逐帧检测 + 跟踪 + 统计，stdout 输出 JSON Lines
├── models/                 # YOLO 权重文件
└── data/                   # 数据集 + 抽帧图片
```

## 环境与依赖

### Qt 侧

- Qt 5.15+ (Core, Gui, Widgets)
- qmake 或 Qt Creator
- C++17 或更高

### Python 侧（待实现）

- Python 3.10+
- PyTorch + Ultralytics YOLO
- OpenCV (图片读写)
- 推荐使用虚拟环境

## 编译与运行

### 1. 编译 Qt GUI

```bash
cd gui
qmake gui.pro
make          # Linux/macOS
nmake         # Windows MSVC
# 或在 Qt Creator 中打开 gui.pro 直接构建
```

### 2. 运行

```bash
./gui
```

启动后操作流程：

1. 「选择文件夹」— 选择包含抽帧图片的目录
2. 「加载检测代码」— 选择 Python 检测脚本（可选，不选则纯图片播放）
3. 「加载虚拟环境」— 选择 Python venv 目录（可选，不选则用系统 Python）
4. 调节置信度阈值和检测线位置
5. 点击「▶ 开始」— 开始播放（有检测代码时自动启动 Python 进程）
6. 点击「导出 CSV」— 将所有帧的统计数据导出为 CSV 文件

## 两种工作模式

| | 观图模式 | 检测模式 |
|---|---|---|
| Python 进程 | 未启动 | 已启动 |
| 画面 | 纯图片播放 | 图片 + 检测框叠加 |
| 统计面板 | 不显示 | 实时统计 |
| 触发条件 | 未加载检测代码 | 加载检测代码后首次开始 |

## 通信协议

GUI 与 Python 引擎通过 **JSON Lines**（每行一个完整 JSON）通信。

### Qt → Python (stdin) — 启动命令

```json
{"cmd": "start", "folder": "/path/to/images", "threshold": 0.5, "line": 300}
```

仅启动时发送一次，无运行时控制命令。

### Python → Qt (stdout) — 检测结果

```json
{
  "frame": 42,
  "vehicles": [
    {"trackId": 1, "class": "car", "conf": 0.92, "bbox": [0.1, 0.2, 0.05, 0.08]}
  ],
  "stats": {
    "total": 42, "up": 25, "down": 17,
    "byClass": {"car": 20, "bus": 8, "truck": 10, "motorcycle": 4}
  }
}
```

- `frame`: 帧序号，从 0 开始
- `bbox`: 归一化坐标 `[x, y, width, height]`，值域 `[0, 1]`
- `stats`: 累计统计数据

### Python 引擎调用约定

```bash
python engine/main.py --folder /path/to/images --threshold 0.5 --line 300
```

引擎从命令行参数读取配置，逐张处理图片，每帧结果以 JSON 行写入 stdout 后立即 flush。

## 架构设计要点

- **全帧存储**：Python 全速推帧，消费者线程将全部帧数据写入 `std::vector<FrameData>`，UI 线程按播放速率从中读取。暂停时 Python 不停止，恢复后可直接跳转到最新帧。
- **停止两步清**：首次点击停止仅清除 Python 进程和检测数据，回到观图模式；再次点击停止清除图片文件夹，回到初始状态。
- **检测线实时预览**：调节检测线滑块时，FrameView 立即绘制预览线，无需启动检测。
- **BBox 归一化坐标**：Python 侧输出归一化坐标 `[0,1]`，FrameView 在 `paintEvent` 中通过 `translate + scale` 变换到像素坐标，自适应窗口缩放。
