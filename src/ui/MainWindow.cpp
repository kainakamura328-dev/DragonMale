#include "MainWindow.h"
#include "core/AppController.h"
#include "core/SettingsStore.h"
#include "ai/WhisperTranscriber.h"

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
#include <QStackedWidget>
#include <QButtonGroup>
#include <QTableWidget>
#include <QHeaderView>
#include <QDateTime>
#include <QSettings>
#include <QMessageBox>
#include <QFileDialog>
#include <QLineEdit>
#include <QThread>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QCoreApplication>
#include <limits>
#include <QTableWidgetItem>
#include <QAbstractItemView>
#include <utility>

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
    if (transcriptionThread_) {
        transcriptionThread_->wait();
        delete transcriptionThread_;
        transcriptionThread_ = nullptr;
    }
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
    dashboardNav_ = addNav("◈   통역 대시보드", true);
    auto *voiceNav = addNav("◉   음성 및 화자");
    auto *historyNav = addNav("▤   대화 기록");
    auto *connectionsNav = addNav("⌁   연결 관리");
    sideLayout->addSpacing(22);
    sideLayout->addWidget(makeCaption("PREFERENCES"));
    auto *settingsNav = addNav("⚙   환경 설정");
    sideLayout->addStretch();

    auto *sideInfo = makeCard(sidebar);
    auto *sideInfoLayout = new QVBoxLayout(sideInfo);
    sideInfoLayout->setContentsMargins(13, 13, 13, 13);
    auto *sideInfoTitle = new QLabel("현재 실행 모드"); sideInfoTitle->setObjectName("sectionTitle");
    auto *sideInfoValue = new QLabel("로컬 STT 지원"); sideInfoValue->setObjectName("pill");
    auto *sideInfoText = makeCaption("마이크 입력과 로컬 음성인식을 지원합니다. 번역과 음성 출력은 후속 단계입니다.");
    sideInfoText->setWordWrap(true);
    sideInfoLayout->addWidget(sideInfoTitle); sideInfoLayout->addWidget(sideInfoValue); sideInfoLayout->addWidget(sideInfoText);
    sideLayout->addWidget(sideInfo);
    auto *version = makeCaption("VERSION 0.5.0  •  WINDOWS 11");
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

    auto *sttHeader = new QHBoxLayout;
    sttHeader->addWidget(makeCaption("로컬 음성인식 모델 (Whisper)"));
    sttHeader->addStretch();
    sttStatus_ = makeCaption("모델 파일을 지정한 뒤 녹음하고 문자 변환을 누르세요.");
    sttHeader->addWidget(sttStatus_);
    micLayout->addLayout(sttHeader);
    auto *modelRow = new QHBoxLayout;
    modelPathEdit_ = new QLineEdit(QDir(QCoreApplication::applicationDirPath()).filePath("models/ggml-base.bin"));
    modelPathEdit_->setPlaceholderText("models/ggml-base.bin 모델 파일 경로");
    auto *browseModelButton = new QPushButton("모델 찾기");
    auto *downloadModelButton = new QPushButton("모델 다운로드");
    transcribeButton_ = new QPushButton("녹음 음성 문자 변환");
    transcribeButton_->setObjectName("primary");
    transcribeButton_->setEnabled(false);
    modelRow->addWidget(modelPathEdit_, 1);
    modelRow->addWidget(downloadModelButton);
    modelRow->addWidget(browseModelButton);
    modelRow->addWidget(transcribeButton_);
    micLayout->addLayout(modelRow);
    auto *sttHint = makeCaption("음성인식은 PC 내부에서 실행되며 음성 파일을 외부로 보내지 않습니다. 변환은 녹음 중지가 끝난 뒤 실행됩니다.");
    sttHint->setWordWrap(true);
    micLayout->addWidget(sttHint);
    mainLayout->addWidget(micCard);
    connect(browseModelButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, "Whisper 모델 선택", QCoreApplication::applicationDirPath(), "Whisper 모델 (*.bin);;모든 파일 (*.*)");
        if (!path.isEmpty()) {
            modelPathEdit_->setText(path);
            saveSettings();
        }
    });
    connect(downloadModelButton, &QPushButton::clicked, this, [this] {
        modelPathEdit_->setText(QDir(QCoreApplication::applicationDirPath()).filePath("models/ggml-base.bin"));
        saveSettings();
        const QString scriptPath = QDir(QCoreApplication::applicationDirPath()).filePath("scripts/download_stt_model.ps1");
        if (!QFileInfo::exists(scriptPath)) {
            QMessageBox::warning(this, "다운로드 스크립트 없음", "프로그램 폴더의 scripts/download_stt_model.ps1 파일을 찾지 못했습니다.");
            return;
        }
        const bool started = QProcess::startDetached("powershell.exe", {"-NoProfile", "-ExecutionPolicy", "Bypass", "-File", scriptPath});
        if (started)
            sttStatus_->setText("모델 다운로드 창을 열었습니다. 다운로드가 끝날 때까지 기다리세요.");
        else
            QMessageBox::warning(this, "다운로드 실행 실패", "PowerShell을 실행하지 못했습니다. scripts/download_stt_model.ps1을 직접 실행하세요.");
    });
    connect(transcribeButton_, &QPushButton::clicked, this, &MainWindow::transcribeCapturedAudio);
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
    sourceText_->setPlaceholderText("마이크 녹음 후 문자 변환을 실행하면 인식된 원문이 표시됩니다.");
    auto *translatedCard = makeTranscriptCard("번역 결과", "TRANSLATION", &translatedText_);
    translatedText_->setPlaceholderText("음성인식(STT) 결과는 원문 칸에 표시됩니다. 다른 언어로 바꾸는 번역 엔진은 다음 개발 단계에서 연결합니다.");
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

    // Navigation pages: every sidebar item opens a real page.
    pageStack_ = new QStackedWidget(root);
    pageStack_->addWidget(content); // 0: dashboard

    auto makePage = [this](const QString &title, const QString &subtitle) {
        auto *page = new QWidget;
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(30, 25, 30, 20);
        layout->setSpacing(17);
        auto *heading = new QVBoxLayout;
        auto *titleLabel = new QLabel(title); titleLabel->setObjectName("pageTitle");
        auto *subtitleLabel = new QLabel(subtitle); subtitleLabel->setObjectName("subTitle");
        heading->addWidget(titleLabel); heading->addWidget(subtitleLabel);
        layout->addLayout(heading);
        return std::pair<QWidget *, QVBoxLayout *>{page, layout};
    };

    // 1: voice and speaker page. Keep the working microphone widgets intact.
    auto [voicePage, voiceLayout] = makePage("음성 및 화자", "마이크 입력과 음성 출력 특성을 관리합니다.");
    mainLayout->removeWidget(micCard);
    mainLayout->removeWidget(settingsCard);
    micCard->setParent(voicePage);
    settingsCard->setParent(voicePage);
    voiceLayout->addWidget(micCard);
    voiceLayout->addWidget(settingsCard);
    auto *speakerInfo = makeCard(voicePage);
    auto *speakerInfoLayout = new QVBoxLayout(speakerInfo);
    auto *speakerInfoTitle = new QLabel("화자 프로필 관리"); speakerInfoTitle->setObjectName("sectionTitle");
    auto *speakerInfoText = new QLabel("현재 버전은 화자 프로필 저장과 자동 화자 분리를 아직 제공하지 않습니다. 동의 기반 화자 프로필 기능은 STT/화자 분리 엔진 연결 단계에서 구현됩니다.");
    speakerInfoText->setWordWrap(true);
    speakerInfoLayout->addWidget(speakerInfoTitle);
    speakerInfoLayout->addWidget(speakerInfoText);
    voiceLayout->addWidget(speakerInfo);
    voiceLayout->addStretch();
    pageStack_->addWidget(voicePage); // 1

    // 2: locally persisted conversation history.
    auto [historyPage, historyLayout] = makePage("대화 기록", "예시 및 향후 실제 통역 세션을 이 PC에 보관합니다.");
    auto *historyCard = makeCard(historyPage);
    auto *historyCardLayout = new QVBoxLayout(historyCard);
    historyTable_ = new QTableWidget(0, 3, historyCard);
    historyTable_->setHorizontalHeaderLabels({"시간", "원문", "번역"});
    historyTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    historyTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    historyTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    historyTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    historyTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    historyTable_->setAlternatingRowColors(true);
    historyCardLayout->addWidget(historyTable_);
    auto *historyActions = new QHBoxLayout;
    auto *clearHistoryButton = new QPushButton("기록 전체 삭제");
    auto *historyNote = makeCaption("기록은 이 PC의 사용자 설정 저장소에 보관됩니다.");
    historyActions->addWidget(historyNote); historyActions->addStretch(); historyActions->addWidget(clearHistoryButton);
    historyCardLayout->addLayout(historyActions);
    historyLayout->addWidget(historyCard, 1);
    pageStack_->addWidget(historyPage); // 2

    auto appendHistory = [this](const QString &source, const QString &translation) {
        const QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
        const int row = historyTable_->rowCount();
        historyTable_->insertRow(row);
        historyTable_->setItem(row, 0, new QTableWidgetItem(timestamp));
        historyTable_->setItem(row, 1, new QTableWidgetItem(source));
        historyTable_->setItem(row, 2, new QTableWidgetItem(translation));
        QSettings store("DragonMale", "DragonMale Translate");
        const int count = store.beginReadArray("history");
        store.endArray();
        store.beginWriteArray("history", count + 1);
        store.setArrayIndex(count);
        store.setValue("time", timestamp);
        store.setValue("source", source);
        store.setValue("translation", translation);
        store.endArray();
        store.sync();
    };

    // Restore saved history.
    {
        QSettings store("DragonMale", "DragonMale Translate");
        const int count = store.beginReadArray("history");
        for (int i = 0; i < count; ++i) {
            store.setArrayIndex(i);
            const int row = historyTable_->rowCount();
            historyTable_->insertRow(row);
            historyTable_->setItem(row, 0, new QTableWidgetItem(store.value("time").toString()));
            historyTable_->setItem(row, 1, new QTableWidgetItem(store.value("source").toString()));
            historyTable_->setItem(row, 2, new QTableWidgetItem(store.value("translation").toString()));
        }
        store.endArray();
    }
    connect(clearHistoryButton, &QPushButton::clicked, this, [this] {
        const auto answer = QMessageBox::question(this, "기록 삭제", "저장된 대화 기록을 모두 삭제할까요?");
        if (answer != QMessageBox::Yes) return;
        historyTable_->setRowCount(0);
        QSettings store("DragonMale", "DragonMale Translate");
        store.remove("history");
        statusBar()->showMessage("대화 기록을 삭제했습니다.", 3000);
    });

    // 3: connection management page. No provider is presented as connected until implemented.
    auto [connectionsPage, connectionsLayout] = makePage("연결 관리", "각 엔진의 연결 상태와 통합 진행 상황을 확인합니다.");
    const QStringList providerNames = {"음성 인식(STT)", "번역 엔진", "음성 합성(TTS)", "Telegram"};
    const QStringList providerNotes = {
        "Whisper.cpp 로컬 음성인식 엔진이 통합되었습니다. 다국어 base 모델을 내려받으면 PC 내부에서 변환합니다.",
        "번역 공급자/API가 아직 설정되지 않았습니다.",
        "음성 합성 및 화자 특성 변환 엔진이 아직 연결되지 않았습니다.",
        "Telegram 사용자 계정 연동(TDLib)은 아직 구현되지 않았습니다."
    };
    for (int i = 0; i < providerNames.size(); ++i) {
        auto *providerCard = makeCard(connectionsPage);
        auto *providerLayout = new QVBoxLayout(providerCard);
        auto *row = new QHBoxLayout;
        auto *name = new QLabel(providerNames[i]); name->setObjectName("sectionTitle");
        auto *state = new QLabel(i == 0 ? "로컬 STT 엔진 통합됨" : "미연결"); state->setObjectName("mutedPill");
        row->addWidget(name); row->addStretch(); row->addWidget(state);
        auto *note = new QLabel(providerNotes[i]); note->setWordWrap(true);
        note->setStyleSheet("color:#93a4bd;");
        providerLayout->addLayout(row); providerLayout->addWidget(note);
        connectionsLayout->addWidget(providerCard);
    }
    auto *connectionRefresh = new QPushButton("연결 상태 다시 확인");
    connect(connectionRefresh, &QPushButton::clicked, this, [this] {
        QMessageBox::information(this, "연결 상태", "마이크 입력과 Whisper.cpp 로컬 STT 엔진이 통합되었습니다. STT 모델을 내려받아야 문자 변환을 실행할 수 있습니다. 목표 언어 번역, TTS, Telegram은 아직 연결되지 않았습니다.");
    });
    connectionsLayout->addWidget(connectionRefresh, 0, Qt::AlignLeft);
    connectionsLayout->addStretch();
    pageStack_->addWidget(connectionsPage); // 3

    // 4: preferences page; language direction controls are moved here.
    auto [preferencesPage, preferencesLayout] = makePage("환경 설정", "번역 방향과 프로그램의 기본 동작을 설정합니다.");
    mainLayout->removeWidget(languageCard);
    languageCard->setParent(preferencesPage);
    preferencesLayout->addWidget(languageCard);
    auto *privacyCard = makeCard(preferencesPage);
    auto *privacyLayout = new QVBoxLayout(privacyCard);
    auto *privacyTitle = new QLabel("개인정보 및 전송 정책"); privacyTitle->setObjectName("sectionTitle");
    auto *privacyText = new QLabel("자동 전송은 기본적으로 꺼져 있습니다. 실제 외부 서비스 전송 기능은 구현 후에도 별도 사용자 승인 정책을 적용합니다.");
    privacyText->setWordWrap(true);
    privacyLayout->addWidget(privacyTitle); privacyLayout->addWidget(privacyText);
    preferencesLayout->addWidget(privacyCard);
    auto *savePreferencesButton = new QPushButton("모든 설정 저장"); savePreferencesButton->setObjectName("primary");
    connect(savePreferencesButton, &QPushButton::clicked, this, [this] {
        saveSettings();
        statusBar()->showMessage("환경 설정을 저장했습니다.", 3000);
    });
    preferencesLayout->addWidget(savePreferencesButton, 0, Qt::AlignLeft);
    preferencesLayout->addStretch();
    pageStack_->addWidget(preferencesPage); // 4

    auto *navGroup = new QButtonGroup(this);
    navGroup->setExclusive(true);
    const QList<QPushButton *> navButtons = {dashboardNav_, voiceNav, historyNav, connectionsNav, settingsNav};
    for (int i = 0; i < navButtons.size(); ++i) {
        navGroup->addButton(navButtons[i], i);
        connect(navButtons[i], &QPushButton::clicked, this, [this, i] {
            pageStack_->setCurrentIndex(i);
            const QString names[] = {"통역 대시보드", "음성 및 화자", "대화 기록", "연결 관리", "환경 설정"};
            statusBar()->showMessage(names[i] + " 화면", 2500);
        });
    }

    rootLayout->addWidget(pageStack_, 1);
    setCentralWidget(root);
    statusBar()->showMessage("마이크 입력 및 로컬 Whisper STT 통합 · 번역 / TTS 엔진은 후속 연결 예정입니다.");

    connect(startButton_, &QPushButton::clicked, this, [this] {
        updateStatus("마이크 입력과 AI 엔진은 별도 상태입니다.");
        statusBar()->showMessage("음성 및 화자 화면에서 마이크 녹음 후 로컬 Whisper 문자 변환을 실행할 수 있습니다. 번역과 TTS는 아직 미연결입니다.", 7000);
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
        appendHistoryEntry("안녕하세요. 오늘 회의 내용을 함께 확인하고 싶습니다.\n\n먼저 일정부터 이야기해 볼까요?", "Hello. I'd like to review today's meeting topics together.\n\nShall we start with the schedule?");
        statusBar()->showMessage("예시 문장을 표시하고 대화 기록에 저장했습니다. 실제 통역 결과가 아닙니다.", 5000);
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
    capturedMonoSamples_.clear();
    pendingAudioBytes_.clear();
    captureFormat_ = format;
    transcribeButton_->setEnabled(false);
    sttStatus_->setText("녹음 중지 후 문자 변환을 실행할 수 있습니다.");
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
        const QByteArray audioChunk = audioInputDevice_->readAll();
        capturedBytes_ += audioChunk.size();
        updateAudioLevel(audioChunk);
        appendCapturedAudio(audioChunk);
    });
    connect(audioSource_, &QAudioSource::stateChanged, this, [this](QtAudio::State state) {
        if (!audioSource_) return;
        if (state == QtAudio::StoppedState && audioSource_->error() != QtAudio::NoError) {
            statusBar()->showMessage("마이크 입력이 중단되었습니다. Windows 마이크 권한과 장치 상태를 확인하세요.", 7000);
            stopMicrophone();
        }
    });
    audioTimer_->start();
    statusBar()->showMessage("마이크 입력을 시작했습니다. 녹음 데이터는 메모리에만 임시 보관되며, 문자 변환 후 폐기됩니다.", 7000);
}

void MainWindow::stopMicrophone()
{
    audioTimer_->stop();
    if (audioSource_) {
        audioSource_->stop();
        delete audioSource_;
        audioSource_ = nullptr;
    }
    if (!pendingAudioBytes_.isEmpty()) {
        // Incomplete trailing sample frame is intentionally discarded.
        pendingAudioBytes_.clear();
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
    transcribeButton_->setEnabled(!capturedMonoSamples_.empty());
    if (!capturedMonoSamples_.empty())
        sttStatus_->setText(QString("녹음 준비 완료 · %1초 · 문자 변환 가능").arg(static_cast<double>(capturedMonoSamples_.size()) / qMax(1, captureFormat_.sampleRate()), 0, 'f', 1));
}

void MainWindow::appendCapturedAudio(const QByteArray &data)
{
    if (data.isEmpty() || captureFormat_.bytesPerSample() <= 0 || captureFormat_.channelCount() <= 0)
        return;

    pendingAudioBytes_.append(data);
    const int bytesPerSample = captureFormat_.bytesPerSample();
    const int channels = captureFormat_.channelCount();
    const int frameBytes = bytesPerSample * channels;
    const int completeBytes = (pendingAudioBytes_.size() / frameBytes) * frameBytes;
    if (completeBytes <= 0) return;

    const QByteArray complete = pendingAudioBytes_.left(completeBytes);
    pendingAudioBytes_.remove(0, completeBytes);
    const auto *raw = reinterpret_cast<const unsigned char *>(complete.constData());
    const qsizetype frames = complete.size() / frameBytes;
    capturedMonoSamples_.reserve(capturedMonoSamples_.size() + static_cast<size_t>(frames));

    for (qsizetype frame = 0; frame < frames; ++frame) {
        double mixed = 0.0;
        for (int channel = 0; channel < channels; ++channel) {
            const unsigned char *sampleBytes = raw + frame * frameBytes + channel * bytesPerSample;
            double value = 0.0;
            switch (captureFormat_.sampleFormat()) {
            case QAudioFormat::UInt8:
                value = (static_cast<int>(sampleBytes[0]) - 128) / 128.0;
                break;
            case QAudioFormat::Int16: {
                qint16 sample{}; std::memcpy(&sample, sampleBytes, sizeof(sample));
                value = static_cast<double>(sample) / 32768.0;
                break;
            }
            case QAudioFormat::Int32: {
                qint32 sample{}; std::memcpy(&sample, sampleBytes, sizeof(sample));
                value = static_cast<double>(sample) / 2147483648.0;
                break;
            }
            case QAudioFormat::Float: {
                float sample{}; std::memcpy(&sample, sampleBytes, sizeof(sample));
                value = qBound(-1.0, static_cast<double>(sample), 1.0);
                break;
            }
            default:
                return;
            }
            mixed += value;
        }
        capturedMonoSamples_.push_back(static_cast<float>(mixed / channels));
    }
}

void MainWindow::transcribeCapturedAudio()
{
    if (transcriptionThread_ && transcriptionThread_->isRunning()) {
        statusBar()->showMessage("이미 음성 인식 작업이 진행 중입니다.", 3000);
        return;
    }
    const QString modelPath = modelPathEdit_->text().trimmed();
    if (!QFileInfo::exists(modelPath)) {
        QMessageBox::warning(this, "STT 모델이 필요합니다",
            "Whisper 모델 파일을 찾을 수 없습니다. scripts\\download_stt_model.ps1을 실행해 모델을 내려받거나 '모델 찾기'로 파일을 지정하세요.");
        return;
    }
    if (capturedMonoSamples_.empty()) {
        QMessageBox::information(this, "녹음 데이터 없음", "먼저 마이크를 시작하고 1초 이상 말한 다음 중지하세요.");
        return;
    }

    QString language = "auto";
    const QString selectedLanguage = inputLanguage_->currentText();
    if (selectedLanguage == "한국어") language = "ko";
    else if (selectedLanguage == "English") language = "en";
    else if (selectedLanguage == "日本語") language = "ja";
    else if (selectedLanguage == "中文") language = "zh";
    else if (selectedLanguage == "Deutsch") language = "de";
    else if (selectedLanguage == "Français") language = "fr";
    else if (selectedLanguage == "Español") language = "es";
    else if (selectedLanguage == "Nederlands") language = "nl";

    saveSettings();
    const std::vector<float> audioCopy = capturedMonoSamples_;
    const int sampleRate = captureFormat_.sampleRate();
    transcribeButton_->setEnabled(false);
    sttStatus_->setText("Whisper가 음성을 문자로 변환하고 있습니다...");
    statusBar()->showMessage("로컬 음성인식 중입니다. 녹음 길이에 따라 시간이 걸릴 수 있습니다.");

    transcriptionThread_ = QThread::create([this, audioCopy, sampleRate, modelPath, language] {
        const TranscriptionResult result = WhisperTranscriber::transcribe(modelPath, audioCopy, sampleRate, language);
        QMetaObject::invokeMethod(this, [this, result] {
            if (result.success) {
                sourceText_->setPlainText(result.text);
                pageStack_->setCurrentIndex(0);
                if (dashboardNav_) dashboardNav_->setChecked(true);
                translatedText_->setPlainText("번역 엔진 미연결\n\n위 원문을 다른 언어로 번역하는 기능은 다음 개발 단계에서 연결합니다.");
                appendHistoryEntry(result.text, "번역 엔진 미연결");
                sttStatus_->setText("음성인식 완료 · PC 내부에서 처리됨");
                statusBar()->showMessage("음성을 문자로 변환했습니다. 실제 번역은 아직 연결되지 않았습니다.", 6000);
            } else {
                sttStatus_->setText("음성인식 실패");
                QMessageBox::warning(this, "음성인식 실패", result.error);
                statusBar()->showMessage(result.error, 6000);
            }
            transcribeButton_->setEnabled(!audioSource_ && !capturedMonoSamples_.empty());
            if (transcriptionThread_) {
                transcriptionThread_->wait();
                delete transcriptionThread_;
                transcriptionThread_ = nullptr;
            }
        }, Qt::QueuedConnection);
    });
    transcriptionThread_->start();
}

void MainWindow::appendHistoryEntry(const QString &source, const QString &translation)
{
    const QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    const int row = historyTable_->rowCount();
    historyTable_->insertRow(row);
    historyTable_->setItem(row, 0, new QTableWidgetItem(timestamp));
    historyTable_->setItem(row, 1, new QTableWidgetItem(source));
    historyTable_->setItem(row, 2, new QTableWidgetItem(translation));

    QSettings store("DragonMale", "DragonMale Translate");
    const int count = store.beginReadArray("history");
    store.endArray();
    store.beginWriteArray("history", count + 1);
    store.setArrayIndex(count);
    store.setValue("time", timestamp);
    store.setValue("source", source);
    store.setValue("translation", translation);
    store.endArray();
    store.sync();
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
    if (!s.sttModelPath.isEmpty()) {
        const QFileInfo savedModel(s.sttModelPath);
        modelPathEdit_->setText(savedModel.isAbsolute() ? s.sttModelPath : QDir(QCoreApplication::applicationDirPath()).filePath(s.sttModelPath));
    }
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
    s.sttModelPath = modelPathEdit_->text().trimmed();
    SettingsStore::save(s);
}

void MainWindow::updateStatus(const QString &message)
{
    connectionStatus_->setText(message);
    statusBar()->showMessage(message);
}
