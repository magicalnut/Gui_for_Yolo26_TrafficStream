#include "controlpanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QGroupBox>
#include <QFont>
#include <QMenu>

ControlPanel::ControlPanel(QWidget *parent) : QWidget(parent)
{
    setupUi();
    setCanStop(false);
}

void ControlPanel::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    // --- 输入源 ---
    auto *srcGroup = new QGroupBox(QStringLiteral("输入源"));
    auto *srcLayout = new QVBoxLayout(srcGroup);

    m_folderBtn = new QPushButton(QStringLiteral("选择来源  ▼"));
    srcLayout->addWidget(m_folderBtn);

    auto *sourceMenu = new QMenu(m_folderBtn);
    QAction *folderAction = sourceMenu->addAction(QStringLiteral("📁 图片文件夹"));
    QAction *videoAction = sourceMenu->addAction(QStringLiteral("🎬 视频文件"));
    m_folderBtn->setMenu(sourceMenu);

    m_scriptBtn = new QPushButton(QStringLiteral("加载检测代码"));
    srcLayout->addWidget(m_scriptBtn);

    m_scriptStatus = new QLabel(QStringLiteral("未加载"));
    m_scriptStatus->setStyleSheet(QStringLiteral("color: gray;"));
    m_scriptStatus->setAlignment(Qt::AlignCenter);
    srcLayout->addWidget(m_scriptStatus);

    m_venvBtn = new QPushButton(QStringLiteral("加载虚拟环境"));
    srcLayout->addWidget(m_venvBtn);

    m_venvStatus = new QLabel(QStringLiteral("系统 Python"));
    m_venvStatus->setStyleSheet(QStringLiteral("color: gray;"));
    m_venvStatus->setAlignment(Qt::AlignCenter);
    srcLayout->addWidget(m_venvStatus);

    layout->addWidget(srcGroup);

    // --- 参数 ---
    auto *paramGroup = new QGroupBox(QStringLiteral("检测参数"));
    auto *paramLayout = new QVBoxLayout(paramGroup);

    auto *threshRow = new QHBoxLayout();
    threshRow->addWidget(new QLabel(QStringLiteral("置信度:")));
    m_thresholdSlider = new QSlider(Qt::Horizontal);
    m_thresholdSlider->setRange(0, 100);
    m_thresholdSlider->setValue(50);
    m_thresholdLabel = new QLabel(QStringLiteral("0.50"));
    m_thresholdLabel->setFixedWidth(36);
    m_thresholdLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    threshRow->addWidget(m_thresholdSlider);
    threshRow->addWidget(m_thresholdLabel);
    paramLayout->addLayout(threshRow);

    connect(m_thresholdSlider, &QSlider::valueChanged, this, [this](int v) {
        m_thresholdLabel->setText(QString::number(v / 100.0, 'f', 2));
    });

    auto *lineRow = new QHBoxLayout();
    lineRow->addWidget(new QLabel(QStringLiteral("检测线:")));
    m_lineSlider = new QSlider(Qt::Horizontal);
    m_lineSlider->setRange(0, 100);
    m_lineSlider->setValue(50);
    m_lineLabel = new QLabel(QStringLiteral("50"));
    m_lineLabel->setFixedWidth(36);
    m_lineLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    lineRow->addWidget(m_lineSlider);
    lineRow->addWidget(m_lineLabel);
    paramLayout->addLayout(lineRow);

    connect(m_lineSlider, &QSlider::valueChanged, this, [this](int v) {
        m_lineLabel->setText(QString::number(v));
        emit linePositionChanged(v);
    });

    m_gpuCheck = new QCheckBox(QStringLiteral("GPU 加速 (CUDA)"));
    paramLayout->addWidget(m_gpuCheck);

    connect(m_gpuCheck, &QCheckBox::toggled, this, [this](bool checked) {
        emit gpuToggled(checked);
    });

    m_runBtn = new QPushButton(QStringLiteral("▶ Run 检测"));
    m_runBtn->setMinimumHeight(32);
    paramLayout->addWidget(m_runBtn);

    connect(m_runBtn, &QPushButton::clicked, this, [this]() {
        emit runClicked();
    });

    layout->addWidget(paramGroup);

    // --- 播放控制 ---
    auto *playGroup = new QGroupBox(QStringLiteral("播放控制"));
    auto *playLayout = new QVBoxLayout(playGroup);

    m_playPauseBtn = new QPushButton(QStringLiteral("▶ 开始"));
    m_playPauseBtn->setMinimumHeight(36);
    QFont btnFont = m_playPauseBtn->font();
    btnFont.setPointSize(12);
    m_playPauseBtn->setFont(btnFont);
    playLayout->addWidget(m_playPauseBtn);

    auto *playRow = new QHBoxLayout();
    m_stopBtn = new QPushButton(QStringLiteral("⏹ 停止"));
    playRow->addWidget(m_stopBtn);
    m_toggleViewBtn = new QPushButton(QStringLiteral("渲染帧"));
    m_toggleViewBtn->setCheckable(true);
    playRow->addWidget(m_toggleViewBtn);
    playLayout->addLayout(playRow);

    // 帧跳转（两行）
    auto *seekRow10 = new QHBoxLayout();
    m_back10Btn = new QPushButton(QStringLiteral("◀ 10帧"));
    m_forward10Btn = new QPushButton(QStringLiteral("10帧 ▶"));
    seekRow10->addWidget(m_back10Btn);
    seekRow10->addWidget(m_forward10Btn);
    playLayout->addLayout(seekRow10);

    auto *seekRow80 = new QHBoxLayout();
    m_backBtn = new QPushButton(QStringLiteral("◀◀ 80帧"));
    m_forwardBtn = new QPushButton(QStringLiteral("80帧 ▶▶"));
    seekRow80->addWidget(m_backBtn);
    seekRow80->addWidget(m_forwardBtn);
    playLayout->addLayout(seekRow80);

    // 帧信息
    m_frameInfoLabel = new QLabel(QStringLiteral("--"));
    m_frameInfoLabel->setAlignment(Qt::AlignCenter);
    playLayout->addWidget(m_frameInfoLabel);

    // 帧率
    auto *fpsRow = new QHBoxLayout();
    fpsRow->addWidget(new QLabel(QStringLiteral("帧率:")));
    m_fpsCombo = new QComboBox();
    m_fpsCombo->addItems({QStringLiteral("5"), QStringLiteral("10"),
                          QStringLiteral("15"), QStringLiteral("20"),
                          QStringLiteral("25"), QStringLiteral("30"),
                          QStringLiteral("40"), QStringLiteral("50"),
                          QStringLiteral("60"), QStringLiteral("90"),
                          QStringLiteral("120")});
    m_fpsCombo->setCurrentText(QStringLiteral("15"));
    fpsRow->addWidget(m_fpsCombo);
    fpsRow->addStretch();
    playLayout->addLayout(fpsRow);

    layout->addWidget(playGroup);

    // --- 导出 ---
    m_exportCsvBtn = new QPushButton(QStringLiteral("导出 CSV"));
    layout->addWidget(m_exportCsvBtn);

    layout->addStretch();

    // --- 信号连接 ---
    connect(folderAction, &QAction::triggered, this, [this]() {
        QString path = QFileDialog::getExistingDirectory(this,
            QStringLiteral("选择图片文件夹"), QString());
        if (!path.isEmpty()) {
            m_imageFolder = path;
            QString shortPath = path.section('/', -1).section('\\', -1);
            m_folderBtn->setText(shortPath);
            m_folderBtn->setToolTip(path);
            emit folderSelected(path);
        }
    });

    connect(videoAction, &QAction::triggered, this, [this]() {
        QString path = QFileDialog::getOpenFileName(this,
            QStringLiteral("选择视频文件"), QString(),
            QStringLiteral("视频文件 (*.mp4 *.avi *.mov *.mkv *.wmv *.flv)"));
        if (!path.isEmpty()) {
            QString shortPath = path.section('/', -1).section('\\', -1);
            m_folderBtn->setText(shortPath);
            m_folderBtn->setToolTip(path);
            emit videoSelected(path);
        }
    });

    connect(m_scriptBtn, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getOpenFileName(this,
            QStringLiteral("选择 Python 检测脚本"), QString(),
            QStringLiteral("Python 文件 (*.py)"));
        if (!path.isEmpty()) {
            m_hasScript = true;
            m_scriptStatus->setText(QStringLiteral("已加载: ") + path.section('/', -1).section('\\', -1));
            m_scriptStatus->setStyleSheet(QStringLiteral("color: green;"));
            emit scriptLoaded(path);
        }
    });

    connect(m_venvBtn, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getExistingDirectory(this,
            QStringLiteral("选择 Python 虚拟环境目录"), QString());
        if (!path.isEmpty()) {
            m_venvStatus->setText(QStringLiteral("venv: ") + path.section('/', -1).section('\\', -1));
            m_venvStatus->setStyleSheet(QStringLiteral("color: green;"));
            emit venvLoaded(path);
        }
    });

    connect(m_playPauseBtn, &QPushButton::clicked, this, [this]() {
        m_playing = !m_playing;
        updatePlayPauseButton();
        emit playPauseClicked();
    });

    connect(m_toggleViewBtn, &QPushButton::clicked, this, [this]() {
        emit toggleViewClicked();
    });

    connect(m_stopBtn, &QPushButton::clicked, this, [this]() {
        emit stopClicked();
    });

    connect(m_backBtn, &QPushButton::clicked, this, [this]() {
        emit seekRelative(-80);
    });

    connect(m_back10Btn, &QPushButton::clicked, this, [this]() {
        emit seekRelative(-10);
    });

    connect(m_forward10Btn, &QPushButton::clicked, this, [this]() {
        emit seekRelative(10);
    });

    connect(m_forwardBtn, &QPushButton::clicked, this, [this]() {
        emit seekRelative(80);
    });

    connect(m_fpsCombo, QOverload<const QString &>::of(&QComboBox::currentTextChanged),
            this, [this](const QString &text) {
        emit fpsChanged(text.toInt());
    });

    connect(m_exportCsvBtn, &QPushButton::clicked, this, [this]() {
        emit exportCsvClicked();
    });
}

bool ControlPanel::hasScript() const
{
    return m_hasScript;
}

QString ControlPanel::imageFolder() const
{
    return m_imageFolder;
}

float ControlPanel::threshold() const
{
    return m_thresholdSlider->value() / 100.0f;
}

int ControlPanel::linePosition() const
{
    return m_lineSlider->value();
}

int ControlPanel::fps() const
{
    return m_fpsCombo->currentText().toInt();
}

bool ControlPanel::useGpu() const
{
    return m_gpuCheck->isChecked();
}

void ControlPanel::setPlaying(bool playing)
{
    m_playing = playing;
    updatePlayPauseButton();
}

void ControlPanel::setCanStop(bool can)
{
    m_stopBtn->setEnabled(can);
}

void ControlPanel::setFrameInfo(int current, int total)
{
    m_frameInfoLabel->setText(QStringLiteral("帧: %1/%2").arg(current).arg(total));
}

void ControlPanel::setDetectionRunning(bool running)
{
    m_thresholdSlider->setEnabled(!running);
    m_lineSlider->setEnabled(!running);
    m_gpuCheck->setEnabled(!running);
    m_runBtn->setEnabled(!running);
}

void ControlPanel::setRenderingMode(bool rendering)
{
    m_toggleViewBtn->setChecked(rendering);
    updateToggleViewButton();
}

void ControlPanel::updatePlayPauseButton()
{
    if (m_playing) {
        m_playPauseBtn->setText(QStringLiteral("⏸ 暂停"));
    } else {
        m_playPauseBtn->setText(QStringLiteral("▶ 开始"));
    }
}

void ControlPanel::updateToggleViewButton()
{
    if (m_toggleViewBtn->isChecked()) {
        m_toggleViewBtn->setText(QStringLiteral("渲染帧"));
    } else {
        m_toggleViewBtn->setText(QStringLiteral("原帧"));
    }
}
