#include "MainWindow.h"
#include "core/AppController.h"
#include "core/SettingsStore.h"

#include <QCheckBox>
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
    : QMainWindow(parent), controller_(new AppController(this))
{
    setWindowTitle("DragonMale Translate");
    setMinimumSize(980, 680);
    resize(1320, 860);
    buildUi();
    loadSettings();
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
    auto *sideInfoValue = new QLabel("화면 미리보기"); sideInfoValue->setObjectName("pill");
    auto *sideInfoText = makeCaption("실제 AI 엔진은 아직 연결되지 않았습니다.");
    sideInfoText->setWordWrap(true);
    sideInfoLayout->addWidget(sideInfoTitle); sideInfoLayout->addWidget(sideInfoValue); sideInfoLayout->addWidget(sideInfoText);
    sideLayout->addWidget(sideInfo);
    auto *version = makeCaption("VERSION 0.2.0  •  WINDOWS 11");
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
    statusBar()->showMessage("화면 미리보기 모드 · 실제 STT / 번역 / TTS 엔진은 아직 연결되지 않았습니다.");

    connect(startButton_, &QPushButton::clicked, this, [this] {
        updateStatus("엔진 미연결 · 화면 미리보기 상태");
        statusBar()->showMessage("연결 점검 결과: STT, 번역, TTS 제공자를 아직 설정하지 않았습니다.", 7000);
    });
    connect(stopButton_, &QPushButton::clicked, this, [this] {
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
