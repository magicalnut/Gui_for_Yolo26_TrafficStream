#include "controlpanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QGroupBox>
#include <QFont>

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

    m_folderBtn = new QPushButton(QStringLiteral("选择文件夹"));
    srcLayout->addWidget(m_folderBtn);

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

    m_stopBtn = new QPushButton(QStringLiteral("⏹ 停止"));
    playLayout->addWidget(m_stopBtn);

    // 帧跳转
    auto *seekRow = new QHBoxLayout();
    m_backBtn = new QPushButton(QStringLiteral("◀◀ 80帧"));
    m_forwardBtn = new QPushButton(QStringLiteral("80帧 ▶▶"));
    seekRow->addWidget(m_backBtn);
    seekRow->addWidget(m_forwardBtn);
    playLayout->addLayout(seekRow);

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
                          QStringLiteral("25"), QStringLiteral("30")});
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
    connect(m_folderBtn, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getExistingDirectory(this,
            QStringLiteral("选择图片文件夹"), QString());
        if (!path.isEmpty()) {
            m_imageFolder = path;
            emit folderSelected(path);
            QString shortPath = path.section('/', -1).section('\\', -1);
            m_folderBtn->setToolTip(path);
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

    connect(m_stopBtn, &QPushButton::clicked, this, [this]() {
        emit stopClicked();
    });

    connect(m_backBtn, &QPushButton::clicked, this, [this]() {
        emit seekRelative(-80);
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

void ControlPanel::updatePlayPauseButton()
{
    if (m_playing) {
        m_playPauseBtn->setText(QStringLiteral("⏸ 暂停"));
    } else {
        m_playPauseBtn->setText(QStringLiteral("▶ 开始"));
    }
}
