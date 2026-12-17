#include "MainWindow.h"
#include "core/AppController.h"
#include "core/SettingsStore.h"

#include <QCheckBox>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QIODevice>
#include <QMediaDevices>
#include <QProgressBar>
#include <QTimer>
#include <QElapsedTimer>
#include <QStyle>
#include <QByteArray>
#include <QtGlobal>
#include <cmath>
#include <cstring>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>

namespace {
QFrame *makeCard(QWidget *parent = nullptr)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName("card");
    frame->setFrameShape(QFrame::NoFrame);
    return frame;
}

QLabel *makeCaption(const QString &text, QWidget *parent = nullptr)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName("caption");
    return label;
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), controller_(new AppController(this)), audioTimer_(new QTimer(this)), mediaDevices_(new QMediaDevices(this))
{
    setWindowTitle("DragonMale Translate");
    setMinimumSize(1020, 760);
    resize(1320, 920);
    buildUi();
    loadSettings();
    audioTimer_->setInterval(250);
    connect(audioTimer_, &QTimer::timeout, this, [this] {
        if (audioSource_ && audioSource_->state() == QtAudio::ActiveState) {
            const qint64 seconds = audioElapsed_.elapsed() / 1000;
            micDuration_->setText(QString("캡처 시간 %1:%2 · %3 KB 수신")
                .arg(seconds / 60, 2, 10, QLatin1Char('0'))
                .arg(seconds % 60, 2, 10, QLatin1Char('0'))
                .arg(capturedBytes_ / 1024));
        }
    });
    connect(mediaDevices_, &QMediaDevices::audioInputsChanged, this, [this] { refreshAudioDevices(); });
} 

MainWindow::~MainWindow()
{
    stopMicrophone();
}

void MainWindow::buildUi()
{
    setStyleSheet(R"(
        QMainWindow, QWidget#root { background: #0b1220; color: #e8eef8; }
        QWidget { font-family: "Segoe UI", "Malgun Gothic"; font-size: 10pt; }
        QFrame#sidebar { background: #0e192b; border-right: 1px solid #1e2b40; }
        QFrame#card { background: #121f33; border: 1px solid #24344d; border-radius: 15px; }
        QLabel#brand { color: #f5f8ff; font-size: 17pt; font-weight: 800; }
        QLabel#brandAccent { color: #49d7c1; font-size: 17pt; font-weight: 800; }
        QLabel#pageTitle { color: #f4f7fc; font-size: 22pt; font-weight: 750; }
        QLabel#subTitle { color: #93a4bd; font-size: 9pt; }
        QLabel#sectionTitle { color: #f2f6ff; font-size: 12pt; font-weight: 700; }
        QLabel#caption { color: #8ea1bc; font-size: 8pt; }
        QLabel#metric { color: #f4f7ff; font-size: 17pt; font-weight: 750; }
        QLabel#pill { background: #123b3c; color: #68e2cb; border-radius: 9px; padding: 5px 10px; font-weight: 700; }
        QLabel#mutedPill { background: #263248; color: #b7c4d8; border-radius: 9px; padding: 5px 10px; }
        QPushButton { background: #1b2b42; color: #dce7f7; border: 1px solid #30445f; border-radius: 9px; padding: 9px 14px; font-weight: 650; }
        QPushButton:hover { background: #263b58; border-color: #4a678c; }
        QPushButton:disabled { color: #63738a; background: #172235; border-color: #263247; }
        QPushButton#primary { background: #20bda8; color: #061b20; border: 0; font-weight: 800; padding: 11px 18px; }
        QPushButton#primary:hover { background: #42d4bf; }
        QPushButton#nav { text-align: left; background: transparent; border: 0; color: #9aabc3; padding: 11px 13px; }
        QPushButton#nav:checked { background: #1b3449; color: #69e2d0; border-left: 3px solid #38cbb5; }
        QComboBox, QDoubleSpinBox { background: #0d192a; color: #e7eef9; border: 1px solid #30425d; border-radius: 8px; padding: 8px; min-height: 20px; }
        QComboBox QAbstractItemView { background: #142238; color: #e7eef9; selection-background-color: #1e796f; }
        QProgressBar { background:#0d192a; border:1px solid #30425d; border-radius:6px; min-height:14px; text-align:center; }
        QProgressBar::chunk { background:#20bda8; border-radius:5px; }
        QTextEdit { background: #0d192a; color: #e9f1fb; border: 1px solid #2a3c56; border-radius: 10px; padding: 12px; selection-background-color: #226e6b; }
        QCheckBox { color: #c4d0e1; spacing: 8px; }
        QCheckBox::indicator { width: 17px; height: 17px; }
        QCheckBox::indicator:unchecked { background: #0d192a; border: 1px solid #50627b; border-radius: 5px; }
        QCheckBox::indicator:checked { background: #20bda8; border: 1px solid #20bda8; border-radius: 5px; }
        QStatusBar { background: #0e192b; color: #91a4be; border-top: 1px solid #1e2b40; }
        QStatusBar::item { border: 0; }
    )");

    auto *root = new QWidget(this);
    root->setObjectName("root");
    auto *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Left navigation rail
    auto *sidebar = new QFrame(root);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(224);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(18, 24, 18, 20);
    sideLayout->setSpacing(9);

    auto *brandRow = new QHBoxLayout;
    auto *brandMark = new QLabel("龍");
    brandMark->setStyleSheet("background:#173d49;color:#61e0cd;border-radius:12px;font-size:19pt;font-weight:800;padding:7px 12px;");
    auto *brandText = new QVBoxLayout;
    auto *brand = new QLabel("DragonMale"); brand->setObjectName("brand");
    auto *brandAccent = new QLabel("TRANSLATE"); brandAccent->setObjectName("brandAccent");
    brandAccent->setStyleSheet("font-size:8pt; letter-spacing:2px;");
    brandText->addWidget(brand); brandText->addWidget(brandAccent);
    brandRow->addWidget(brandMark); brandRow->addLayout(brandText); brandRow->addStretch();
    sideLayout->addLayout(brandRow);
    sideLayout->addSpacing(30);
    sideLayout->addWidget(makeCaption("WORKSPACE"));

    auto addNav = [sideLayout](const QString &text, bool checked = false) {
        auto *button = new QPushButton(text);
        button->setObjectName("nav");
        button->setCheckable(true);
        button->setChecked(checked);
        button->setMinimumHeight(42);
        sideLayout->addWidget(button);
        return button;
    };
    addNav("◈   통역 대시보드", true);
    addNav("◉   음성 및 화자");
    addNav("▤   대화 기록");
    addNav("⌁   연결 관리");
    sideLayout->addSpacing(22);
    sideLayout->addWidget(makeCaption("PREFERENCES"));
    addNav("⚙   환경 설정");
    sideLayout->addStretch();

    auto *sideInfo = makeCard(sidebar);
    auto *sideInfoLayout = new QVBoxLayout(sideInfo);
    sideInfoLayout->setContentsMargins(13, 13, 13, 13);
    auto *sideInfoTitle = new QLabel("현재 실행 모드"); sideInfoTitle->setObjectName("sectionTitle");
    auto *sideInfoValue = new QLabel("마이크 테스트 가능"); sideInfoValue->setObjectName("pill");
    auto *sideInfoText = makeCaption("마이크 입력을 확인할 수 있습니다. STT·번역·TTS는 다음 개발 단계입니다.");
    sideInfoText->setWordWrap(true);
    sideInfoLayout->addWidget(sideInfoTitle); sideInfoLayout->addWidget(sideInfoValue); sideInfoLayout->addWidget(sideInfoText);
    sideLayout->addWidget(sideInfo);
    auto *version = makeCaption("VERSION 0.3.0  •  WINDOWS 11");
    sideLayout->addWidget(version);

    rootLayout->addWidget(sidebar);

    // Main content
    auto *content = new QWidget(root);
    auto *mainLayout = new QVBoxLayout(content);
    mainLayout->setContentsMargins(30, 25, 30, 20);
    mainLayout->setSpacing(17);

    auto *top = new QHBoxLayout;
    auto *heading = new QVBoxLayout;
    auto *pageTitle = new QLabel("통역 대시보드"); pageTitle->setObjectName("pageTitle");
    auto *subtitle = new QLabel("두 언어 사이의 대화를 자연스럽게 연결합니다."); subtitle->setObjectName("subTitle");
    heading->addWidget(pageTitle); heading->addWidget(subtitle);
    top->addLayout(heading); top->addStretch();
    connectionStatus_ = new QLabel("●  엔진 연결 대기"); connectionStatus_->setObjectName("mutedPill");
    top->addWidget(connectionStatus_, 0, Qt::AlignVCenter);
    mainLayout->addLayout(top);

    // Overview metrics
    auto *metrics = new QGridLayout;
    metrics->setHorizontalSpacing(12);
    const QString metricTitles[] = {"통역 상태", "음성 엔진", "평균 지연시간"};
    const QString metricValues[] = {"대기 중", "미연결", "-- ms"};
    const QString metricNotes[] = {"시작 전 상태", "STT · 번역 · TTS", "엔진 연결 후 측정"};
    for (int i = 0; i < 3; ++i) {
        auto *card = makeCard(content);
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(17, 14, 17, 14);
        auto *caption = makeCaption(metricTitles[i]);
        auto *value = new QLabel(metricValues[i]); value->setObjectName("metric");
        auto *note = makeCaption(metricNotes[i]);
        layout->addWidget(caption); layout->addWidget(value); layout->addWidget(note);
        metrics->addWidget(card, 0, i);
    }
    mainLayout->addLayout(metrics);

    // Language direction card
    auto *languageCard = makeCard(content);
    auto *languageLayout = new QHBoxLayout(languageCard);
    languageLayout->setContentsMargins(18, 13, 18, 13);
    auto *languageLabel = new QLabel("번역 방향"); languageLabel->setObjectName("sectionTitle");
    inputLanguage_ = new QComboBox;
    inputLanguage_->addItems({"자동 감지", "한국어", "English", "日本語", "中文", "Deutsch", "Français", "Español", "Nederlands"});
    outputLanguage_ = new QComboBox;
    outputLanguage_->addItems({"한국어", "English", "日本語", "中文", "Deutsch", "Français", "Español", "Nederlands"});
    auto *arrow = new QLabel("→"); arrow->setStyleSheet("color:#4bd6c2;font-size:19pt;font-weight:800;padding:0 10px;");
    languageLayout->addWidget(languageLabel); languageLayout->addStretch();
    languageLayout->addWidget(inputLanguage_); languageLayout->addWidget(arrow); languageLayout->addWidget(outputLanguage_);
    mainLayout->addWidget(languageCard);

    // Real microphone capture and input monitor
    auto *micCard = makeCard(content);
    auto *micLayout = new QVBoxLayout(micCard);
    micLayout->setContentsMargins(17, 12, 17, 12);
    auto *micHeader = new QHBoxLayout;
    auto *micTitle = new QLabel("마이크 입력 모니터"); micTitle->setObjectName("sectionTitle");
    micStatus_ = new QLabel("●  마이크 대기"); micStatus_->setObjectName("mutedPill");
    micHeader->addWidget(micTitle); micHeader->addStretch(); micHeader->addWidget(micStatus_);
    micLayout->addLayout(micHeader);
    auto *micControls = new QHBoxLayout;
    audioDevice_ = new QComboBox;
    audioDevice_->setMinimumWidth(280);
    audioDevice_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto *refreshMicButton = new QPushButton("장치 새로고침");
    micStartButton_ = new QPushButton("마이크 시작"); micStartButton_->setObjectName("primary");
    micStopButton_ = new QPushButton("중지"); micStopButton_->setEnabled(false);
    micControls->addWidget(makeCaption("입력 장치")); micControls->addWidget(audioDevice_, 1);
    micControls->addWidget(refreshMicButton); micControls->addWidget(micStartButton_); micControls->addWidget(micStopButton_);
    micLayout->addLayout(micControls);
    auto *meterRow = new QHBoxLayout;
    meterRow->addWidget(makeCaption("입력 레벨"));
    audioLevel_ = new QProgressBar; audioLevel_->setRange(0, 100); audioLevel_->setValue(0); audioLevel_->setTextVisible(false);
    micDuration_ = makeCaption("캡처 시간 00:00 · 0 KB 수신");
    meterRow->addWidget(audioLevel_, 1); meterRow->addWidget(micDuration_);
    micLayout->addLayout(meterRow);
    mainLayout->addWidget(micCard);
    refreshAudioDevices();
    connect(refreshMicButton, &QPushButton::clicked, this, &MainWindow::refreshAudioDevices);
    connect(micStartButton_, &QPushButton::clicked, this, &MainWindow::startMicrophone);
    connect(micStopButton_, &QPushButton::clicked, this, &MainWindow::stopMicrophone);

    // Transcript panes
    auto *transcriptRow = new QHBoxLayout;
    transcriptRow->setSpacing(12);
    auto makeTranscriptCard = [content](const QString &title, const QString &tag, QTextEdit **editor) {
        auto *card = makeCard(content);
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(16, 14, 16, 16);
        auto *header = new QHBoxLayout;
        auto *label = new QLabel(title); label->setObjectName("sectionTitle");
        auto *badge = new QLabel(tag); badge->setObjectName("mutedPill");
        header->addWidget(label); header->addStretch(); header->addWidget(badge);
        *editor = new QTextEdit;
        (*editor)->setMinimumHeight(190);
        (*editor)->setReadOnly(true);
        layout->addLayout(header); layout->addWidget(*editor);
        return card;
    };
    auto *sourceCard = makeTranscriptCard("원문", "SOURCE", &sourceText_);
    sourceText_->setPlaceholderText("상대방의 음성이 인식되면 원문이 이곳에 표시됩니다.\n\n현재는 화면 미리보기 모드입니다.");
    auto *translatedCard = makeTranscriptCard("번역 결과", "TRANSLATION", &translatedText_);
    translatedText_->setPlaceholderText("번역된 문장이 이곳에 표시됩니다.\n\n실제 번역 엔진을 연결하면 이 영역에서 결과를 확인할 수 있습니다.");
    transcriptRow->addWidget(sourceCard, 1); transcriptRow->addWidget(translatedCard, 1);
    mainLayout->addLayout(transcriptRow, 1);

    // Voice settings
    auto *settingsCard = makeCard(content);
    auto *settingsLayout = new QVBoxLayout(settingsCard);
    settingsLayout->setContentsMargins(18, 14, 18, 14);
    auto *settingsHeader = new QHBoxLayout;
    auto *settingsTitle = new QLabel("음성 출력 설정"); settingsTitle->setObjectName("sectionTitle");
    auto *settingsHint = makeCaption("원 화자의 말투와 리듬을 우선 반영합니다.");
    settingsHeader->addWidget(settingsTitle); settingsHeader->addSpacing(12); settingsHeader->addWidget(settingsHint); settingsHeader->addStretch();
    settingsLayout->addLayout(settingsHeader);

    auto *settingsGrid = new QGridLayout;
    settingsGrid->setHorizontalSpacing(14);
    settingsGrid->setVerticalSpacing(9);
    quality_ = new QComboBox; quality_->addItems({"Natural", "Fast", "High Quality"});
    speed_ = new QDoubleSpinBox; speed_->setRange(0.5, 2.0); speed_->setSingleStep(0.05); speed_->setValue(1.0); speed_->setSuffix(" 배");
    voice_ = new QComboBox; voice_->addItems({"Male", "Female", "화자 특성 우선"});
    emotion_ = new QComboBox; emotion_->addItems({"Context", "Neutral", "Expressive"});
    speakerAdaptation_ = new QCheckBox("원 화자 특성 반영");
    autoSpeed_ = new QCheckBox("발화 속도 자동 조절");
    autoSend_ = new QCheckBox("번역 음성 자동 전송 허용");
    settingsGrid->addWidget(makeCaption("음성 품질"), 0, 0); settingsGrid->addWidget(quality_, 1, 0);
    settingsGrid->addWidget(makeCaption("기준 속도"), 0, 1); settingsGrid->addWidget(speed_, 1, 1);
    settingsGrid->addWidget(makeCaption("기본 음성"), 0, 2); settingsGrid->addWidget(voice_, 1, 2);
    settingsGrid->addWidget(makeCaption("감정 표현"), 0, 3); settingsGrid->addWidget(emotion_, 1, 3);
    settingsGrid->addWidget(speakerAdaptation_, 2, 0, 1, 2);
    settingsGrid->addWidget(autoSpeed_, 2, 2);
    settingsGrid->addWidget(autoSend_, 2, 3);
    settingsLayout->addLayout(settingsGrid);
    mainLayout->addWidget(settingsCard);

    // Footer actions
    auto *actions = new QHBoxLayout;
    startButton_ = new QPushButton("연결 상태 점검"); startButton_->setObjectName("primary");
    stopButton_ = new QPushButton("화면 초기화");
    auto *sampleButton = new QPushButton("예시 대화 표시");
    auto *saveButton = new QPushButton("설정 저장");
    latencyStatus_ = new QLabel("실시간 지연: 측정 불가"); latencyStatus_->setObjectName("caption");
    actions->addWidget(startButton_); actions->addWidget(stopButton_); actions->addWidget(sampleButton); actions->addWidget(saveButton);
    actions->addStretch(); actions->addWidget(latencyStatus_);
    mainLayout->addLayout(actions);

    rootLayout->addWidget(content, 1);
    setCentralWidget(root);
    statusBar()->showMessage("마이크 캡처 테스트 가능 · STT / 번역 / TTS 엔진은 아직 연결되지 않았습니다.");

    connect(startButton_, &QPushButton::clicked, this, [this] {
        updateStatus("마이크 입력과 AI 엔진은 별도 상태입니다.");
        statusBar()->showMessage("마이크는 위 입력 모니터에서 테스트할 수 있습니다. STT, 번역, TTS는 아직 연결되지 않았습니다.", 7000);
    });
    connect(stopButton_, &QPushButton::clicked, this, [this] {
        stopMicrophone();
        sourceText_->clear();
        translatedText_->clear();
        updateStatus("●  엔진 연결 대기");
        statusBar()->showMessage("화면 내용을 초기화했습니다.", 3000);
    });
    connect(sampleButton, &QPushButton::clicked, this, [this] {
        sourceText_->setPlainText("안녕하세요. 오늘 회의 내용을 함께 확인하고 싶습니다.\n\n먼저 일정부터 이야기해 볼까요?");
        translatedText_->setPlainText("Hello. I'd like to review today's meeting topics together.\n\nShall we start with the schedule?");
        statusBar()->showMessage("예시 문장을 표시했습니다. 실제 통역 결과가 아닙니다.", 5000);
    });
    connect(saveButton, &QPushButton::clicked, this, [this] {
        saveSettings();
        statusBar()->showMessage("설정을 저장했습니다.", 3000);
    });
}

void MainWindow::refreshAudioDevices()
{
    const QByteArray previousId = audioDevice_->currentData().toByteArray();
    audioDevice_->clear();
    const auto devices = QMediaDevices::audioInputs();
    for (const auto &device : devices)
        audioDevice_->addItem(device.description(), device.id());

    if (devices.isEmpty()) {
        audioDevice_->addItem("사용 가능한 마이크가 없습니다", QByteArray{});
        audioDevice_->setEnabled(false);
        micStartButton_->setEnabled(false);
        micStatus_->setText("●  입력 장치 없음");
        return;
    }

    audioDevice_->setEnabled(true);
    micStartButton_->setEnabled(true);
    int selected = audioDevice_->findData(previousId);
    if (selected < 0) {
        const auto defaultDevice = QMediaDevices::defaultAudioInput();
        selected = audioDevice_->findData(defaultDevice.id());
    }
    audioDevice_->setCurrentIndex(qMax(0, selected));
    micStatus_->setText(QString("●  %1개 장치 검색됨").arg(devices.size()));
}

void MainWindow::startMicrophone()
{
    if (audioSource_) return;
    const QByteArray selectedId = audioDevice_->currentData().toByteArray();
    QAudioDevice device;
    bool found = false;
    for (const auto &candidate : QMediaDevices::audioInputs()) {
        if (candidate.id() == selectedId) {
            device = candidate;
            found = true;
            break;
        }
    }
    if (!found) {
        statusBar()->showMessage("마이크 장치를 찾을 수 없습니다. 장치 목록을 새로고침하세요.", 6000);
        return;
    }

    QAudioFormat format;
    format.setSampleRate(16000);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    if (!device.isFormatSupported(format))
        format = device.preferredFormat();
    audioSampleFormat_ = format.sampleFormat();

    audioSource_ = new QAudioSource(device, format, this);
    audioSource_->setVolume(1.0);
    audioInputDevice_ = audioSource_->start();
    if (!audioInputDevice_) {
        const QString error = QString("마이크 시작 실패 (오디오 오류 %1)").arg(static_cast<int>(audioSource_->error()));
        delete audioSource_;
        audioSource_ = nullptr;
        statusBar()->showMessage(error, 7000);
        micStatus_->setText("●  시작 실패");
        return;
    }

    capturedBytes_ = 0;
    audioElapsed_.start();
    audioLevel_->setValue(0);
    micStatus_->setText("●  마이크 입력 중");
    micStatus_->setObjectName("pill");
    micStatus_->style()->unpolish(micStatus_);
    micStatus_->style()->polish(micStatus_);
    micStartButton_->setEnabled(false);
    audioDevice_->setEnabled(false);
    micStopButton_->setEnabled(true);
    connect(audioInputDevice_, &QIODevice::readyRead, this, [this] {
        if (!audioInputDevice_) return;
        const QByteArray data = audioInputDevice_->readAll();
        capturedBytes_ += data.size();
        updateAudioLevel(data);
    });
    connect(audioSource_, &QAudioSource::stateChanged, this, [this](QtAudio::State state) {
        if (!audioSource_) return;
        if (state == QtAudio::StoppedState && audioSource_->error() != QtAudio::NoError) {
            statusBar()->showMessage("마이크 입력이 중단되었습니다. Windows 마이크 권한과 장치 상태를 확인하세요.", 7000);
            stopMicrophone();
        }
    });
    audioTimer_->start();
    statusBar()->showMessage("마이크 입력을 시작했습니다. 음성 데이터는 현재 화면의 레벨 측정에만 사용되며 저장하거나 전송하지 않습니다.", 7000);
}

void MainWindow::stopMicrophone()
{
    audioTimer_->stop();
    if (audioSource_) {
        audioSource_->stop();
        delete audioSource_;
        audioSource_ = nullptr;
    }
    audioInputDevice_ = nullptr;
    audioLevel_->setValue(0);
    micStatus_->setText("●  마이크 대기");
    micStatus_->setObjectName("mutedPill");
    micStatus_->style()->unpolish(micStatus_);
    micStatus_->style()->polish(micStatus_);
    audioDevice_->setEnabled(!QMediaDevices::audioInputs().isEmpty());
    micStartButton_->setEnabled(audioDevice_->isEnabled());
    micStopButton_->setEnabled(false);
    if (micDuration_)
        micDuration_->setText(QString("캡처 종료 · 총 %1 KB 수신").arg(capturedBytes_ / 1024));
}

void MainWindow::updateAudioLevel(const QByteArray &data)
{
    if (data.isEmpty()) return;

    const auto *bytes = reinterpret_cast<const unsigned char *>(data.constData());
    const qsizetype bytesPerSample = (audioSampleFormat_ == QAudioFormat::UInt8) ? 1 : 4;
    const qsizetype sampleWidth = (audioSampleFormat_ == QAudioFormat::Int16) ? 2 : bytesPerSample;
    const qsizetype samples = data.size() / sampleWidth;
    if (samples <= 0) return;

    long double sum = 0.0;
    for (qsizetype i = 0; i < samples; ++i) {
        long double normalized = 0.0;
        const auto *sampleBytes = bytes + i * sampleWidth;
        switch (audioSampleFormat_) {
        case QAudioFormat::UInt8: {
            normalized = (static_cast<int>(sampleBytes[0]) - 128) / 128.0L;
            break;
        }
        case QAudioFormat::Int16: {
            qint16 sample{};
            std::memcpy(&sample, sampleBytes, sizeof(sample));
            normalized = static_cast<long double>(sample) / 32768.0L;
            break;
        }
        case QAudioFormat::Int32: {
            qint32 sample{};
            std::memcpy(&sample, sampleBytes, sizeof(sample));
            normalized = static_cast<long double>(sample) / 2147483648.0L;
            break;
        }
        case QAudioFormat::Float: {
            float sample{};
            std::memcpy(&sample, sampleBytes, sizeof(sample));
            normalized = qBound(-1.0L, static_cast<long double>(sample), 1.0L);
            break;
        }
        default:
            return;
        }
        sum += normalized * normalized;
    }

    const double rms = std::sqrt(static_cast<double>(sum / samples));
    const int level = qBound(0, static_cast<int>(rms * 350.0), 100);
    audioLevel_->setValue(level);
}

void MainWindow::loadSettings()
{
    const auto s = SettingsStore::load();
    quality_->setCurrentText(s.quality);
    speed_->setValue(s.speed);
    voice_->setCurrentText(s.voice);
    emotion_->setCurrentText(s.emotion);
    speakerAdaptation_->setChecked(s.speakerAdaptation);
    autoSpeed_->setChecked(s.autoSpeed);
    autoSend_->setChecked(s.autoSend);
    inputLanguage_->setCurrentText(s.inputLanguage);
    outputLanguage_->setCurrentText(s.outputLanguage);
}

void MainWindow::saveSettings()
{
    AppSettings s;
    s.quality = quality_->currentText();
    s.speed = speed_->value();
    s.voice = voice_->currentText();
    s.emotion = emotion_->currentText();
    s.speakerAdaptation = speakerAdaptation_->isChecked();
    s.autoSpeed = autoSpeed_->isChecked();
    s.autoSend = autoSend_->isChecked();
    s.inputLanguage = inputLanguage_->currentText();
    s.outputLanguage = outputLanguage_->currentText();
    SettingsStore::save(s);
}

void MainWindow::updateStatus(const QString &message)
{
    connectionStatus_->setText(message);
    statusBar()->showMessage(message);
}
