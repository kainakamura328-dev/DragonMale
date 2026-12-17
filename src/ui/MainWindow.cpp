#include "MainWindow.h"
#include "core/AppController.h"
#include "core/SettingsStore.h"

#include <QComboBox>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>
#include <QStatusBar>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), controller_(new AppController(this))
{
    setWindowTitle("DragonMale Translate");
    resize(1080, 720);
    buildUi();
    loadSettings();
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(central);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel("<h1>DragonMale Translate</h1><span>실시간 양방향 AI 통역</span>");
    connectionStatus_ = new QLabel("● 로컬 프로그램 준비됨");
    connectionStatus_->setStyleSheet("color:#16834a;font-weight:600;");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(connectionStatus_);
    mainLayout->addLayout(header);

    auto *languageBox = new QGroupBox("언어 설정");
    auto *languageLayout = new QFormLayout(languageBox);
    inputLanguage_ = new QComboBox;
    inputLanguage_->addItems({"자동 감지", "한국어", "English", "日本語", "中文", "Deutsch", "Français", "Español"});
    outputLanguage_ = new QComboBox;
    outputLanguage_->addItems({"한국어", "English", "日本語", "中文", "Deutsch", "Français", "Español"});
    languageLayout->addRow("입력 언어", inputLanguage_);
    languageLayout->addRow("출력 언어", outputLanguage_);
    mainLayout->addWidget(languageBox);

    auto *columns = new QGridLayout;
    auto *sourceBox = new QGroupBox("원문");
    auto *sourceLayout = new QVBoxLayout(sourceBox);
    sourceText_ = new QTextEdit;
    sourceText_->setPlaceholderText("인식된 원문이 여기에 표시됩니다.");
    sourceText_->setReadOnly(true);
    sourceLayout->addWidget(sourceText_);

    auto *translatedBox = new QGroupBox("번역문");
    auto *translatedLayout = new QVBoxLayout(translatedBox);
    translatedText_ = new QTextEdit;
    translatedText_->setPlaceholderText("번역된 문장이 여기에 표시됩니다.");
    translatedText_->setReadOnly(true);
    translatedLayout->addWidget(translatedText_);
    columns->addWidget(sourceBox, 0, 0);
    columns->addWidget(translatedBox, 0, 1);
    mainLayout->addLayout(columns, 1);

    auto *settingsBox = new QGroupBox("음성 설정");
    auto *settingsLayout = new QGridLayout(settingsBox);
    quality_ = new QComboBox;
    quality_->addItems({"Natural", "Fast", "High Quality"});
    speed_ = new QDoubleSpinBox;
    speed_->setRange(0.5, 2.0);
    speed_->setSingleStep(0.05);
    speed_->setSuffix(" 배");
    voice_ = new QComboBox;
    voice_->addItems({"Male", "Female", "화자 특성 우선"});
    emotion_ = new QComboBox;
    emotion_->addItems({"Context", "Neutral", "Expressive"});
    speakerAdaptation_ = new QCheckBox("원 화자 특성 반영");
    autoSpeed_ = new QCheckBox("발화 속도 자동 조절");
    autoSend_ = new QCheckBox("번역 음성 자동 전송 허용");
    settingsLayout->addWidget(new QLabel("품질"), 0, 0);
    settingsLayout->addWidget(quality_, 0, 1);
    settingsLayout->addWidget(new QLabel("기준 속도"), 0, 2);
    settingsLayout->addWidget(speed_, 0, 3);
    settingsLayout->addWidget(new QLabel("기본 음성"), 1, 0);
    settingsLayout->addWidget(voice_, 1, 1);
    settingsLayout->addWidget(new QLabel("감정"), 1, 2);
    settingsLayout->addWidget(emotion_, 1, 3);
    settingsLayout->addWidget(speakerAdaptation_, 2, 0, 1, 2);
    settingsLayout->addWidget(autoSpeed_, 2, 2);
    settingsLayout->addWidget(autoSend_, 3, 0, 1, 3);
    mainLayout->addWidget(settingsBox);

    auto *controls = new QHBoxLayout;
    startButton_ = new QPushButton("번역 시작");
    stopButton_ = new QPushButton("중지");
    stopButton_->setEnabled(false);
    auto *saveButton = new QPushButton("설정 저장");
    latencyStatus_ = new QLabel("지연시간: 측정 전");
    controls->addWidget(startButton_);
    controls->addWidget(stopButton_);
    controls->addWidget(saveButton);
    controls->addStretch();
    controls->addWidget(latencyStatus_);
    mainLayout->addLayout(controls);

    setCentralWidget(central);
    statusBar()->showMessage("AI 서비스와 오디오 장치는 아직 연결되지 않았습니다.");

    connect(startButton_, &QPushButton::clicked, this, [this] {
        updateStatus("실행 준비 단계입니다. 실제 STT/TTS 제공자를 먼저 연결해야 합니다.");
        startButton_->setEnabled(false);
        stopButton_->setEnabled(true);
    });
    connect(stopButton_, &QPushButton::clicked, this, [this] {
        updateStatus("번역이 중지되었습니다.");
        startButton_->setEnabled(true);
        stopButton_->setEnabled(false);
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
    statusBar()->showMessage(message);
    connectionStatus_->setText("● " + message);
}
