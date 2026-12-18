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
#include <algorithm>
#include <cstddef>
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
#include <QCoreApplication>
#include <QFileDialog>
#include <QLineEdit>
#include <QThread>
#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QProgressDialog>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <QEventLoop>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkReply>
#include <QMap>
#include <QPair>
#include <QCoreApplication>
#include <limits>
#include <QTableWidgetItem>
#include <QStringList>
#include <QAbstractItemView>
#include <utility>
#include <future>
#include <QRegularExpression>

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

QPair<QString, QString> translateWithCloudflareAi(const QString& text, const QString& source,
                                                       const QString& target, const QString& accountId,
                                                       const QString& apiToken)
{
    if (text.trimmed().isEmpty()) return {};
    if (accountId.isEmpty() || apiToken.isEmpty())
        return {QString(), QStringLiteral("Cloudflare Workers AI 연결 정보가 없습니다.")};
    if (source.isEmpty() || target.isEmpty() || source == target)
        return {source == target ? text : QString(), source.isEmpty() || target.isEmpty()
            ? QStringLiteral("번역 언어를 지정하세요.") : QString()};
    const QString endpoint = QStringLiteral("https://api.cloudflare.com/client/v4/accounts/%1/ai/run/%2")
        .arg(accountId, QStringLiteral("@cf/meta/m2m100-1.2b"));
    QJsonObject payload;
    payload.insert(QStringLiteral("text"), text);
    payload.insert(QStringLiteral("source_lang"), source);
    payload.insert(QStringLiteral("target_lang"), target);
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(endpoint)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", QByteArray("Bearer ") + apiToken.toUtf8());
    QNetworkReply *reply = manager.post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer timeout; timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(18000);
    loop.exec();
    QString translated, error;
    if (!timeout.isActive()) {
        reply->abort(); error = QStringLiteral("Cloudflare AI 번역 응답 시간 초과");
    } else {
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonObject result = root.value(QStringLiteral("result")).toObject();
        translated = result.value(QStringLiteral("translated_text")).toString();
        if (http == 429) error = QStringLiteral("Cloudflare AI 무료 사용량 또는 요청 제한에 도달했습니다. 유료 서비스로 전환하지 않습니다.");
        else if (reply->error() != QNetworkReply::NoError || !root.value(QStringLiteral("success")).toBool()) {
            const QJsonArray errors = root.value(QStringLiteral("errors")).toArray();
            const QString detail = errors.isEmpty()
                ? reply->errorString()
                : errors.at(0).toObject().value(QStringLiteral("message")).toString(reply->errorString());
            error = QStringLiteral("Cloudflare AI 번역 오류 (HTTP %1): %2").arg(http).arg(detail);
        }
        else if (translated.trimmed().isEmpty()) error = QStringLiteral("AI 번역 결과가 비어 있습니다.");
    }
    reply->deleteLater();
    return {translated.trimmed(), error};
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
    streamingTimer_ = new QTimer(this);
    streamingTimer_->setInterval(200);
    connect(streamingTimer_, &QTimer::timeout, this, &MainWindow::processStreamingChunks);
    connect(pcLoopbackEnabled_, &QCheckBox::toggled, this, [this] { saveSettings(); });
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
    if (whisperMic_) whisperMic_->cancel();
    if (whisperPc_) whisperPc_->cancel();
    for (QThread *thread : {whisperMicThread_, whisperPcThread_}) {
        if (thread) { thread->quit(); thread->wait(); delete thread; }
    }
    whisperMicThread_ = nullptr; whisperPcThread_ = nullptr;
    whisperMic_ = nullptr; whisperPc_ = nullptr; whisperReady_ = false;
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
    auto *sideInfoValue = new QLabel("온라인 STT + 문자 번역"); sideInfoValue->setObjectName("pill");
    auto *sideInfoText = makeCaption("마이크와 PC 음성을 Whisper로 각각 로컬 인식하고, 의미가 충분히 완성된 구간만 Cloudflare AI 번역으로 전송합니다.");
    sideInfoText->setWordWrap(true);
    sideInfoLayout->addWidget(sideInfoTitle); sideInfoLayout->addWidget(sideInfoValue); sideInfoLayout->addWidget(sideInfoText);
    sideLayout->addWidget(sideInfo);
    auto *version = makeCaption("VERSION 0.10.0  •  WINDOWS 11");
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
    auto *languageLabel = new QLabel("통역 언어 설정"); languageLabel->setObjectName("sectionTitle");
    inputLanguage_ = new QComboBox;
    inputLanguage_->addItems({"한국어", "English", "日本語", "中文", "Deutsch", "Français", "Español", "Nederlands"});
    outputLanguage_ = new QComboBox;
    outputLanguage_->addItems({"한국어", "English", "日本語", "中文", "Deutsch", "Français", "Español", "Nederlands"});
    inputLanguage_->setToolTip("내가 마이크로 말하는 언어입니다. 상대방 음성은 이 언어로 번역됩니다.");
    outputLanguage_->setToolTip("상대방이 PC 시스템 오디오로 말하는 언어입니다. 내 마이크 음성은 이 언어로 번역됩니다.");
    auto *arrow = new QLabel("→"); arrow->setStyleSheet("color:#4bd6c2;font-size:19pt;font-weight:800;padding:0 10px;");
    languageLayout->addWidget(languageLabel); languageLayout->addStretch();
    auto *myLanguageLabel = new QLabel("내 언어");
    auto *partnerLanguageLabel = new QLabel("상대방 언어");
    languageLayout->addWidget(myLanguageLabel);
    languageLayout->addWidget(inputLanguage_);
    languageLayout->addWidget(arrow);
    languageLayout->addWidget(partnerLanguageLabel);
    languageLayout->addWidget(outputLanguage_);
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
    pcLoopbackEnabled_ = new QCheckBox("PC에서 재생되는 상대방 음성도 동시에 수집");
    pcLoopbackEnabled_->setChecked(true);
    pcAudioStatus_ = new QLabel("●  PC 오디오 대기"); pcAudioStatus_->setObjectName("mutedPill");
    micControls->addWidget(makeCaption("입력 장치")); micControls->addWidget(audioDevice_, 1);
    micControls->addWidget(refreshMicButton);
    micLayout->addLayout(micControls);
    auto *pcAudioRow = new QHBoxLayout;
    pcAudioRow->addWidget(pcLoopbackEnabled_); pcAudioRow->addStretch(); pcAudioRow->addWidget(pcAudioStatus_);
    micLayout->addLayout(pcAudioRow);
    auto *meterRow = new QHBoxLayout;
    meterRow->addWidget(makeCaption("입력 레벨"));
    audioLevel_ = new QProgressBar; audioLevel_->setRange(0, 100); audioLevel_->setValue(0); audioLevel_->setTextVisible(false);
    micDuration_ = makeCaption("캡처 시간 00:00 · 0 KB 수신");
    meterRow->addWidget(audioLevel_, 1); meterRow->addWidget(micDuration_);
    micLayout->addLayout(meterRow);

    auto *sttHeader = new QHBoxLayout;
    sttHeader->addWidget(makeCaption("로컬 실시간 음성인식 엔진"));
    sttHeader->addStretch();
    micLayout->addLayout(sttHeader);
    auto *modelRow = new QHBoxLayout;
    auto *cloudHeader = new QLabel("온라인 AI 번역 연결 (Cloudflare Workers AI)");
    cloudHeader->setObjectName("sectionTitle");
    cloudflareAccountIdEdit_ = new QLineEdit;
    cloudflareAccountIdEdit_->setPlaceholderText("Cloudflare Account ID");
    cloudflareApiTokenEdit_ = new QLineEdit;
    cloudflareApiTokenEdit_->setPlaceholderText("Workers AI 권한이 있는 API Token");
    cloudflareApiTokenEdit_->setEchoMode(QLineEdit::Password);
    auto *showToken = new QCheckBox("토큰 표시");
    connect(showToken, &QCheckBox::toggled, cloudflareApiTokenEdit_, [this](bool show) {
        cloudflareApiTokenEdit_->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
    });
    modelRow->addWidget(cloudflareAccountIdEdit_, 1);
    micLayout->addWidget(cloudHeader);
    micLayout->addLayout(modelRow);
    auto *tokenRow = new QHBoxLayout;
    tokenRow->addWidget(cloudflareApiTokenEdit_, 1);
    tokenRow->addWidget(showToken);
    micLayout->addLayout(tokenRow);
    auto *sttHint = makeCaption("음성은 PC 내부의 Whisper에서 문자로 변환됩니다. 번역할 의미 단위의 문자만 Cloudflare Workers AI로 전송됩니다. 이 앱은 유료 제공자로 자동 전환하지 않습니다. Cloudflare 계정은 Free 사용 한도와 결제수단 미등록 상태를 직접 확인하세요. API Token은 Windows 사용자 설정에 저장됩니다.");
    sttHint->setWordWrap(true);
    micLayout->addWidget(sttHint);
    mainLayout->addWidget(micCard);

    // Recording and translation actions live on the dashboard beside the live transcript.
    auto *recordActionCard = makeCard(content);
    auto *recordActionLayout = new QVBoxLayout(recordActionCard);
    recordActionLayout->setContentsMargins(17, 13, 17, 13);
    auto *recordActionHeader = new QHBoxLayout;
    auto *recordActionTitle = new QLabel("마이크 + PC 오디오 동시 통역");
    recordActionTitle->setObjectName("sectionTitle");
    auto *recordActionHint = makeCaption("내 목소리와 PC에서 들리는 상대방 목소리를 별도 수집·인식·번역");
    recordActionHeader->addWidget(recordActionTitle);
    recordActionHeader->addSpacing(12);
    recordActionHeader->addWidget(recordActionHint);
    recordActionHeader->addStretch();
    recordActionLayout->addLayout(recordActionHeader);

    auto *recordActionButtons = new QHBoxLayout;
    micStartButton_ = new QPushButton("●  동시 수집 시작");
    micStartButton_->setObjectName("primary");
    micStopButton_ = new QPushButton("■  수집 중지");
    micStopButton_->setEnabled(false);
    transcribeButton_ = new QPushButton("녹음 후 남은 구간 처리");
    transcribeButton_->setObjectName("primary");
    transcribeButton_->setEnabled(false);
    transcribeButton_->setVisible(false); // Processing is automatic while recording.
    recordActionButtons->addWidget(micStartButton_);
    recordActionButtons->addWidget(micStopButton_);
    recordActionButtons->addStretch();
    recordActionButtons->addWidget(transcribeButton_);
    recordActionLayout->addLayout(recordActionButtons);
    sttStatus_ = makeCaption("대기 중 · 마이크와 PC 음성을 로컬에서 인식하고 의미가 완성된 구간만 온라인 AI로 번역합니다.");
    sttStatus_->setWordWrap(true);
    recordActionLayout->addWidget(sttStatus_);
    auto *privacyHint = makeCaption("개인정보 안내: 음성 원본은 로컬 Whisper에서 처리합니다. 의미가 완성된 인식 텍스트만 Cloudflare Workers AI 번역 모델로 전송됩니다. PC 출력은 Windows 기본 재생 장치의 시스템 믹스이며 다른 앱 소리가 포함될 수 있습니다.");
    privacyHint->setWordWrap(true);
    recordActionLayout->addWidget(privacyHint);
    mainLayout->addWidget(recordActionCard);

    connect(cloudflareAccountIdEdit_, &QLineEdit::editingFinished, this, &MainWindow::saveSettings);
    connect(cloudflareApiTokenEdit_, &QLineEdit::editingFinished, this, &MainWindow::saveSettings);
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
    sourceText_->setPlaceholderText("녹음 후 인식 및 온라인 번역을 실행하면 인식된 원문이 표시됩니다.");
    auto *translatedCard = makeTranscriptCard("번역 결과", "TRANSLATION", &translatedText_);
    translatedText_->setPlaceholderText("온라인 번역 결과가 여기에 표시됩니다.");
    transcriptRow->addWidget(sourceCard, 1); transcriptRow->addWidget(translatedCard, 1);
    mainLayout->addLayout(transcriptRow, 1);

    // Voice settings
    auto *settingsCard = makeCard(content);
    auto *settingsLayout = new QVBoxLayout(settingsCard);
    settingsLayout->setContentsMargins(18, 14, 18, 14);
    auto *settingsHeader = new QHBoxLayout;
    auto *settingsTitle = new QLabel("음성생성 설정 (이번 버전 비활성)"); settingsTitle->setObjectName("sectionTitle");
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
    quality_->setEnabled(false); speed_->setEnabled(false); voice_->setEnabled(false);
    emotion_->setEnabled(false); speakerAdaptation_->setEnabled(false);
    autoSpeed_->setEnabled(false); autoSend_->setEnabled(false);
    settingsHint->setText("이번 버전은 음성인식과 문자 번역만 제공합니다. TTS 및 음성 출력 설정은 비활성화되어 있습니다.");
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
    auto [voicePage, voiceLayout] = makePage("음성 및 화자", "마이크 입력, 로컬 음성인식과 온라인 AI 번역 연결을 관리합니다.");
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
        "Whisper large-v3-turbo Q5_0 로컬 CPU 음성인식 엔진을 사용합니다. 다국어 모델은 첫 실행 때 이 PC에 내려받습니다.",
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
        QMessageBox::information(this, "연결 상태", "마이크와 PC 시스템 음성은 Whisper large-v3-turbo 로컬 CPU STT로 인식합니다. 의미 단위 번역은 Cloudflare Workers AI를 사용합니다. TTS는 이번 단계에서 제외됩니다.");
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
    statusBar()->showMessage("로컬 Whisper CPU 음성인식 + Cloudflare AI 의미 단위 번역 준비 · 음성생성 제외");

    connect(startButton_, &QPushButton::clicked, this, [this] {
        updateStatus("마이크 입력과 AI 엔진은 별도 상태입니다.");
        statusBar()->showMessage("음성 및 화자 화면에서 Cloudflare 연결 정보를 입력한 뒤 동시 수집을 시작하세요. 음성생성은 이번 버전에서 제외됩니다.", 7000);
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
    if (cloudflareAccountIdEdit_->text().trimmed().isEmpty() || cloudflareApiTokenEdit_->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "온라인 AI 번역 연결 정보 필요",
            "음성 및 화자 화면에서 Cloudflare Account ID와 API Token을 입력하고 저장하세요. 음성인식은 로컬에서 수행됩니다.");
        return;
    }
    saveSettings();
    if (transcriptionThread_ && transcriptionThread_->isRunning()) {
        statusBar()->showMessage("이전 번역 요청이 마무리되는 중입니다. 잠시 후 다시 시작하세요.", 5000);
        return;
    }
    if (streamingTimer_ && streamingTimer_->isActive()) streamingTimer_->stop();
    // First-run AI assets are downloaded by the EXE on this PC, never by CI.
    const QString localRoot = QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("DragonMaleTranslate");
    const QDir runtimeDir(QDir(localRoot).filePath("runtime/whisper"));
    const bool runtimePresent = QFileInfo::exists(runtimeDir.filePath("whisper-cli.exe")) || QFileInfo::exists(runtimeDir.filePath("whisper.exe"));
    const QString whisperModel = QDir(localRoot).filePath("models/whisper/ggml-large-v3-turbo-q5_0.bin");
    if (!runtimePresent || !QFileInfo::exists(whisperModel) || QFileInfo(whisperModel).size() != 574041195LL) {
        const QString installer = QDir(QCoreApplication::applicationDirPath()).filePath("setup/install_runtime_on_pc.ps1");
        if (!QFileInfo::exists(installer)) {
            QMessageBox::critical(this, QStringLiteral("AI 구성요소 설치 파일 없음"), QStringLiteral("setup/install_runtime_on_pc.ps1 파일을 찾지 못했습니다. 배포 폴더의 setup 폴더를 확인하세요."));
            return;
        }
        QProgressDialog installDialog(QStringLiteral("이 PC에 Whisper CPU 실행 파일과 다국어 음성 모델(약 547 MiB)을 다운로드합니다. 처음 한 번만 진행합니다."), QStringLiteral("취소"), 0, 0, this);
        installDialog.setWindowTitle(QStringLiteral("DragonMale Translate 초기 설치"));
        installDialog.setWindowModality(Qt::WindowModal); installDialog.setMinimumDuration(0); installDialog.show();
        QProcess installerProcess; installerProcess.setProgram(QStringLiteral("powershell.exe"));
        installerProcess.setArguments({QStringLiteral("-NoProfile"),QStringLiteral("-ExecutionPolicy"),QStringLiteral("Bypass"),QStringLiteral("-File"),installer});
        installerProcess.setProcessChannelMode(QProcess::MergedChannels); installerProcess.start();
        while (installerProcess.state() != QProcess::NotRunning) {
            installerProcess.waitForReadyRead(150); const QString output = QString::fromLocal8Bit(installerProcess.readAll());
            if (!output.isEmpty()) installDialog.setLabelText(QStringLiteral("PC에 AI 구성요소 설치 중...\n") + output.right(700));
            QCoreApplication::processEvents();
            if (installDialog.wasCanceled()) { installerProcess.kill(); installerProcess.waitForFinished(); break; }
        }
        const QString installLog = QString::fromLocal8Bit(installerProcess.readAll());
        installDialog.close();
        if (installerProcess.exitStatus() != QProcess::NormalExit || installerProcess.exitCode() != 0) {
            QMessageBox::critical(this, QStringLiteral("AI 구성요소 설치 실패"), QStringLiteral("PC에서 다운로드 또는 설치가 실패했습니다. 네트워크를 확인하고 다시 시도하세요.\n\n%1").arg(installLog.right(2000)));
            return;
        }
    }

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
    whisperReady_ = false;
    lastMicPartial_.clear();
    lastPcPartial_.clear();
    auto stopWhisperWorkers = [this] {
        if (whisperMic_) whisperMic_->cancel();
        if (whisperPc_) whisperPc_->cancel();
        for (QThread *thread : {whisperMicThread_, whisperPcThread_}) {
            if (thread) { thread->quit(); thread->wait(); delete thread; }
        }
        whisperMicThread_ = nullptr; whisperPcThread_ = nullptr;
        whisperMic_ = nullptr; whisperPc_ = nullptr; whisperReady_ = false;
    };
    stopWhisperWorkers();
    whisperMic_ = new WhisperCppStt();
    whisperPc_ = new WhisperCppStt();
    whisperMicThread_ = new QThread(this);
    whisperPcThread_ = new QThread(this);
    whisperMic_->moveToThread(whisperMicThread_);
    whisperPc_->moveToThread(whisperPcThread_);
    connect(whisperMicThread_, &QThread::finished, whisperMic_, &QObject::deleteLater);
    connect(whisperPcThread_, &QThread::finished, whisperPc_, &QObject::deleteLater);
    whisperMicThread_->start(); whisperPcThread_->start();
    const QMap<QString, QString> whisperLanguageDirs{{"한국어", "ko"}, {"English", "en"}, {"日本語", "ja"}, {"中文", "zh"}, {"Deutsch", "de"}, {"Français", "fr"}, {"Español", "es"}, {"Nederlands", "nl"}};
    const QString whisperBaseDir = QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath("DragonMaleTranslate/models/whisper");
    const QString whisperMicDir = whisperBaseDir + QLatin1Char('/') + whisperLanguageDirs.value(inputLanguage_->currentText(), QStringLiteral("ko"));
    const QString whisperPcDir = whisperBaseDir + QLatin1Char('/') + whisperLanguageDirs.value(outputLanguage_->currentText(), QStringLiteral("en"));
    QString whisperError;
    bool micInitialized = false, pcInitialized = false;
    { QEventLoop initLoop; QMetaObject::invokeMethod(whisperMic_, [this, &initLoop, &micInitialized, &whisperError, whisperMicDir] { micInitialized = whisperMic_->initialize(whisperMicDir, 2, &whisperError); initLoop.quit(); }, Qt::QueuedConnection); initLoop.exec(); }
    if (micInitialized) {
        { QEventLoop initLoop; QMetaObject::invokeMethod(whisperPc_, [this, &initLoop, &pcInitialized, &whisperError, whisperPcDir] { pcInitialized = whisperPc_->initialize(whisperPcDir, 2, &whisperError); initLoop.quit(); }, Qt::QueuedConnection); initLoop.exec(); }
    }
    if (micInitialized && pcInitialized) {
        whisperReady_ = true;
        connect(whisperMic_, &WhisperCppStt::partialTextChanged, this, [this](const QString &text) {
            lastMicPartial_ = text; micPartialText_ = text;
            micSemanticChunker_.update(text, audioElapsed_.elapsed()); updateLiveCaptions();
        });
        connect(whisperPc_, &WhisperCppStt::partialTextChanged, this, [this](const QString &text) {
            lastPcPartial_ = text; pcPartialText_ = text;
            pcSemanticChunker_.update(text, audioElapsed_.elapsed()); updateLiveCaptions();
        });
        connect(whisperMic_, &WhisperCppStt::endpointDetected, this, [this](const QString &text) {
            micPartialText_ = text; micSemanticChunker_.update(text, audioElapsed_.elapsed()); micEndpointPending_ = true;
        });
        connect(whisperPc_, &WhisperCppStt::endpointDetected, this, [this](const QString &text) {
            pcPartialText_ = text; pcSemanticChunker_.update(text, audioElapsed_.elapsed()); pcEndpointPending_ = true;
        });
        connect(whisperMic_, &WhisperCppStt::engineError, this, [this](const QString &e) { sttStatus_->setText(QStringLiteral("Whisper 마이크 오류: ") + e); });
        connect(whisperPc_, &WhisperCppStt::engineError, this, [this](const QString &e) { sttStatus_->setText(QStringLiteral("Whisper PC 오디오 오류: ") + e); });
        QString micProvider, pcProvider;
        { QEventLoop initLoop; QMetaObject::invokeMethod(whisperMic_, [this, &initLoop, &micProvider] { micProvider = whisperMic_->activeProvider(); initLoop.quit(); }, Qt::QueuedConnection); initLoop.exec(); }
        { QEventLoop initLoop; QMetaObject::invokeMethod(whisperPc_, [this, &initLoop, &pcProvider] { pcProvider = whisperPc_->activeProvider(); initLoop.quit(); }, Qt::QueuedConnection); initLoop.exec(); }
        sttStatus_->setText(QStringLiteral("로컬 실시간 자막 준비 완료 · 마이크: %1 · PC: %2 · 의미 단위 AI 번역 대기")
            .arg(micProvider, pcProvider));
    } else {
        stopWhisperWorkers();
        audioSource_->stop(); delete audioSource_; audioSource_ = nullptr; audioInputDevice_ = nullptr;
        QMessageBox::critical(this, QStringLiteral("로컬 음성인식 엔진 준비 실패"),
            QStringLiteral("음성 원본은 클라우드로 보내지 않습니다. Whisper 실행 파일과 모델의 설치 상태를 확인하세요.\n\n%1").arg(whisperError));
        return;
    }
    micSemanticChunker_.reset(); pcSemanticChunker_.reset(); translationQueue_.clear();
    micPartialText_.clear(); pcPartialText_.clear(); micEndpointPending_ = false; pcEndpointPending_ = false;
    streamingCaptureActive_ = true;
    sourceText_->clear();
    translatedText_->clear();
    pendingAudioBytes_.clear();
    captureFormat_ = format;
    transcribeButton_->setEnabled(false);
    sttStatus_->setText("로컬 실시간 음성인식 중 · 의미가 완성된 구간만 온라인 AI 번역");
    audioElapsed_.start();
    audioLevel_->setValue(0);
    micStatus_->setText("●  마이크 입력 중");
    micStatus_->setObjectName("pill");
    micStatus_->style()->unpolish(micStatus_);
    micStatus_->style()->polish(micStatus_);
    micStartButton_->setEnabled(false);
    audioDevice_->setEnabled(false);
    if (pcLoopbackEnabled_) pcLoopbackEnabled_->setEnabled(false);
    micStopButton_->setEnabled(true);
    connect(audioInputDevice_, &QIODevice::readyRead, this, [this] {
        if (!audioInputDevice_) return;
        const QByteArray audioChunk = audioInputDevice_->readAll();
        capturedBytes_ += audioChunk.size();
        updateAudioLevel(audioChunk);
        appendCapturedAudio(audioChunk);
    });
    if (pcLoopbackEnabled_ && pcLoopbackEnabled_->isChecked()) {
        pcLoopback_ = std::make_unique<WasapiLoopbackCapture>();
        const bool loopbackStarted = pcLoopback_->start(
            [this](std::vector<float> chunk) {
                QMetaObject::invokeMethod(this, [this, chunk = std::move(chunk)]() mutable {
                    if (whisperReady_ && whisperPc_ && !chunk.empty()) {
                        const QVector<float> audio(chunk.begin(), chunk.end());
                        QMetaObject::invokeMethod(whisperPc_, [this, audio] {
                            if (whisperPc_) whisperPc_->acceptAudio(audio.constData(), audio.size(), 16000);
                        }, Qt::QueuedConnection);
                    }
                }, Qt::QueuedConnection);
            },
            [this](const std::string& error) {
                const QString message = QString::fromStdString(error);
                QMetaObject::invokeMethod(this, [this, message] {
                    if (pcAudioStatus_) pcAudioStatus_->setText("●  PC 오디오 오류");
                    statusBar()->showMessage("PC 시스템 오디오 캡처 오류: " + message, 9000);
                }, Qt::QueuedConnection);
            });
        if (loopbackStarted) {
            pcAudioStatus_->setText("●  PC 출력 수집 중");
            pcAudioStatus_->setObjectName("pill");
            pcAudioStatus_->style()->unpolish(pcAudioStatus_); pcAudioStatus_->style()->polish(pcAudioStatus_);
        } else {
            pcLoopback_.reset();
            pcAudioStatus_->setText("●  PC 오디오 시작 실패");
            statusBar()->showMessage("마이크는 녹음 중이지만 PC 출력 캡처를 시작하지 못했습니다.", 8000);
        }
    } else {
        pcAudioStatus_->setText("●  PC 오디오 사용 안 함");
    }
    connect(audioSource_, &QAudioSource::stateChanged, this, [this](QtAudio::State state) {
        if (!audioSource_) return;
        if (state == QtAudio::StoppedState && audioSource_->error() != QtAudio::NoError) {
            statusBar()->showMessage("마이크 입력이 중단되었습니다. Windows 마이크 권한과 장치 상태를 확인하세요.", 7000);
            stopMicrophone();
        }
    });
    audioTimer_->start();
    streamingTimer_->start();
    statusBar()->showMessage("마이크·PC 음성을 로컬에서 인식합니다. 의미가 완성된 구간만 온라인 AI로 번역합니다.", 7000);
}

void MainWindow::stopMicrophone()
{
    // Invalidate any in-flight translation result so it cannot repopulate a
    // screen that the user has just cleared or append data to a new session.
    ++sessionGeneration_;
    streamingCaptureActive_ = false;
    if (audioTimer_) audioTimer_->stop();
    if (streamingTimer_) streamingTimer_->stop();

    if (pcLoopback_) { pcLoopback_->stop(); pcLoopback_.reset(); }
    if (audioSource_) {
        audioSource_->stop();
        delete audioSource_;
        audioSource_ = nullptr;
    }
    audioInputDevice_ = nullptr;
    pendingAudioBytes_.clear();

    // Stop both recognizer worker threads now. A stop/reset action must not
    // leave the semantic timer waiting for an endpoint that will never arrive.
    if (whisperMic_) whisperMic_->cancel();
    if (whisperPc_) whisperPc_->cancel();
    for (QThread *thread : {whisperMicThread_, whisperPcThread_}) {
        if (thread) { thread->quit(); thread->wait(); delete thread; }
    }
    whisperMicThread_ = nullptr; whisperPcThread_ = nullptr;
    whisperMic_ = nullptr; whisperPc_ = nullptr; whisperReady_ = false;

    micSemanticChunker_.reset();
    pcSemanticChunker_.reset();
    translationQueue_.clear();
    micPartialText_.clear(); pcPartialText_.clear();
    lastMicPartial_.clear(); lastPcPartial_.clear();
    micEndpointPending_ = false; pcEndpointPending_ = false;

    if (audioLevel_) audioLevel_->setValue(0);
    if (pcAudioStatus_) {
        pcAudioStatus_->setText("●  PC 오디오 대기");
        pcAudioStatus_->setObjectName("mutedPill");
        pcAudioStatus_->style()->unpolish(pcAudioStatus_); pcAudioStatus_->style()->polish(pcAudioStatus_);
    }
    if (micStatus_) {
        micStatus_->setText("●  마이크 대기");
        micStatus_->setObjectName("mutedPill");
        micStatus_->style()->unpolish(micStatus_); micStatus_->style()->polish(micStatus_);
    }
    if (audioDevice_) audioDevice_->setEnabled(!QMediaDevices::audioInputs().isEmpty());
    if (pcLoopbackEnabled_) pcLoopbackEnabled_->setEnabled(true);
    if (micStartButton_) micStartButton_->setEnabled(audioDevice_ && audioDevice_->isEnabled());
    if (micStopButton_) micStopButton_->setEnabled(false);
    if (transcribeButton_) transcribeButton_->setEnabled(false);
    if (micDuration_) micDuration_->setText(QStringLiteral("캡처 중지 · %1 KB 수신").arg(capturedBytes_ / 1024));
    if (sttStatus_) sttStatus_->setText(transcriptionThread_ && transcriptionThread_->isRunning()
        ? QStringLiteral("캡처 중지 · 진행 중인 번역 응답을 폐기하고 있습니다.")
        : QStringLiteral("캡처와 로컬 인식 세션이 완전히 초기화되었습니다. 다시 시작할 수 있습니다."));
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
    std::vector<float> whisperChunk;
    whisperChunk.reserve(static_cast<size_t>(frames));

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
        const float mono = static_cast<float>(mixed / channels);
        whisperChunk.push_back(mono);
    }
    if (whisperReady_ && whisperMic_ && !whisperChunk.empty()) {
        const QVector<float> audio(whisperChunk.begin(), whisperChunk.end());
        const int rate = captureFormat_.sampleRate();
        QMetaObject::invokeMethod(whisperMic_, [this, audio, rate] {
            if (whisperMic_) whisperMic_->acceptAudio(audio.constData(), audio.size(), rate);
        }, Qt::QueuedConnection);
    }
}

void MainWindow::updateLiveCaptions()
{
    if (!sourceText_) return;
    sourceText_->setPlainText(QStringLiteral("[내 마이크 · 로컬 실시간 인식]\n%1\n\n[상대방 · PC 시스템 음성 · 로컬 실시간 인식]\n%2")
        .arg(micPartialText_.isEmpty() ? QStringLiteral("(대기 중)") : micPartialText_,
             pcPartialText_.isEmpty() ? QStringLiteral("(대기 중)") : pcPartialText_));
}

void MainWindow::processStreamingChunks()
{
    if (!streamingTimer_) return;
    const QString accountId = cloudflareAccountIdEdit_->text().trimmed();
    const QString apiToken = cloudflareApiTokenEdit_->text().trimmed();
    if (accountId.isEmpty() || apiToken.isEmpty()) {
        streamingTimer_->stop();
        sttStatus_->setText(QStringLiteral("온라인 AI 번역 연결 정보가 없습니다."));
        return;
    }
    if (!whisperReady_) {
        streamingTimer_->stop();
        sttStatus_->setText(QStringLiteral("로컬 Whisper가 준비되지 않았습니다."));
        return;
    }

    const qint64 now = audioElapsed_.elapsed();
    const bool flush = !streamingCaptureActive_;
    const QMap<QString, QString> cloudLanguageNames{{"한국어", "korean"}, {"English", "english"}, {"日本語", "japanese"}, {"中文", "chinese"}, {"Deutsch", "german"}, {"Français", "french"}, {"Español", "spanish"}, {"Nederlands", "dutch"}};
    const QString micSource = cloudLanguageNames.value(inputLanguage_->currentText(), QStringLiteral("korean"));
    const QString pcSource = cloudLanguageNames.value(outputLanguage_->currentText(), QStringLiteral("english"));
    const QString micTarget = pcSource;
    const QString pcTarget = micSource;

    const QString micChunk = micSemanticChunker_.takeReadyChunk(now, micEndpointPending_ || flush);
    const QString pcChunk = pcSemanticChunker_.takeReadyChunk(now, pcEndpointPending_ || flush);
    if (micEndpointPending_) { micEndpointPending_ = false; micPartialText_.clear(); }
    if (pcEndpointPending_) { pcEndpointPending_ = false; pcPartialText_.clear(); }
    if (!micChunk.isEmpty()) translationQueue_.enqueue({QStringLiteral("[내 마이크 → 상대방 언어]"), micChunk, micSource, micTarget});
    if (!pcChunk.isEmpty()) translationQueue_.enqueue({QStringLiteral("[상대방 PC 음성 → 내 언어]"), pcChunk, pcSource, pcTarget});

    if (transcriptionThread_ && transcriptionThread_->isRunning()) return;
    if (translationQueue_.isEmpty()) {
        if (flush) {
            streamingTimer_->stop();
            if (whisperMic_) whisperMic_->cancel();
            if (whisperPc_) whisperPc_->cancel();
            for (QThread *thread : {whisperMicThread_, whisperPcThread_}) {
                if (thread) { thread->quit(); thread->wait(); delete thread; }
            }
            whisperMicThread_ = nullptr; whisperPcThread_ = nullptr;
            whisperMic_ = nullptr; whisperPc_ = nullptr; whisperReady_ = false;
            sttStatus_->setText(QStringLiteral("로컬 음성인식 및 대기 중인 번역 처리가 끝났습니다."));
            transcribeButton_->setEnabled(false);
        } else {
            sttStatus_->setText(QStringLiteral("로컬 음성인식 중 · 의미가 완성되는 구간을 기다리는 중"));
        }
        return;
    }

    QList<PendingTranslation> batch;
    while (!translationQueue_.isEmpty() && batch.size() < 2)
        batch.push_back(translationQueue_.dequeue());
    const quint64 requestGeneration = sessionGeneration_;
    transcriptionThread_ = QThread::create([this, batch, accountId, apiToken, requestGeneration] {
        struct Result { QString label, source, translated, error; };
        QList<Result> results;
        for (const auto &job : batch) {
            const auto translated = translateWithCloudflareAi(job.text, job.sourceLanguage, job.targetLanguage, accountId, apiToken);
            results.push_back({job.label, job.text, translated.first, translated.second});
        }
        QMetaObject::invokeMethod(this, [this, results, requestGeneration] {
            if (transcriptionThread_) { transcriptionThread_->wait(); delete transcriptionThread_; transcriptionThread_ = nullptr; }
            if (requestGeneration != sessionGeneration_) {
                if (sttStatus_) sttStatus_->setText(QStringLiteral("이전 세션의 번역 응답을 폐기했습니다. 다시 시작할 수 있습니다."));
                if (micStartButton_) micStartButton_->setEnabled(audioDevice_ && audioDevice_->isEnabled());
                return;
            }
            for (const auto &item : results) {
                sourceText_->append(QStringLiteral("\n\n%1 확정: %2").arg(item.label, item.source));
                if (!item.translated.isEmpty()) {
                    translatedText_->append(item.label + QStringLiteral("\n") + item.translated);
                    appendHistoryEntry(item.label + QStringLiteral(" ") + item.source, item.translated);
                } else {
                    translatedText_->append(item.label + QStringLiteral(" 번역 실패: ") + item.error);
                }
            }
            if (!translationQueue_.isEmpty() || micEndpointPending_ || pcEndpointPending_ || !streamingCaptureActive_)
                QTimer::singleShot(0, this, &MainWindow::processStreamingChunks);
        }, Qt::QueuedConnection);
    });
    transcriptionThread_->start();
    sttStatus_->setText(QStringLiteral("의미 단위 %1개를 Cloudflare AI 번역 모델에 전송했습니다.").arg(batch.size()));
}

void MainWindow::transcribeCapturedAudio()
{
    // All processing is automatic while recording in v0.9.1.
    statusBar()->showMessage("실시간 처리 모드에서는 별도 일괄 변환이 필요하지 않습니다.", 3000);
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
    pcLoopbackEnabled_->setChecked(s.capturePcAudio);
    // Migrate old "자동 감지" preference to a concrete source language.
    const int myLanguageIndex = inputLanguage_->findText(s.inputLanguage);
    inputLanguage_->setCurrentIndex(myLanguageIndex >= 0 ? myLanguageIndex : inputLanguage_->findText("한국어"));
    const int partnerLanguageIndex = outputLanguage_->findText(s.outputLanguage);
    outputLanguage_->setCurrentIndex(partnerLanguageIndex >= 0 ? partnerLanguageIndex : outputLanguage_->findText("English"));
    cloudflareAccountIdEdit_->setText(s.cloudflareAccountId);
    cloudflareApiTokenEdit_->setText(s.cloudflareApiToken);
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
    s.capturePcAudio = pcLoopbackEnabled_->isChecked();
    s.inputLanguage = inputLanguage_->currentText();
    s.outputLanguage = outputLanguage_->currentText();
    s.cloudflareAccountId = cloudflareAccountIdEdit_->text().trimmed();
    s.cloudflareApiToken = cloudflareApiTokenEdit_->text();
    SettingsStore::save(s);
}

void MainWindow::updateStatus(const QString &message)
{
    connectionStatus_->setText(message);
    statusBar()->showMessage(message);
}
