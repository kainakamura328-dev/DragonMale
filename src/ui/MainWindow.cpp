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

QByteArray makePcmWav16k(const std::vector<float>& input, int sourceRate)
{
    if (input.empty() || sourceRate <= 0) return {};
    std::vector<float> mono16;
    if (sourceRate == 16000) {
        mono16 = input;
    } else {
        const double ratio = static_cast<double>(sourceRate) / 16000.0;
        const size_t count = static_cast<size_t>(input.size() / ratio);
        mono16.resize(count);
        for (size_t i = 0; i < count; ++i) {
            const double pos = static_cast<double>(i) * ratio;
            const size_t left = std::min(static_cast<size_t>(pos), input.size() - 1);
            const size_t right = std::min(left + 1, input.size() - 1);
            const float frac = static_cast<float>(pos - static_cast<double>(left));
            mono16[i] = input[left] + (input[right] - input[left]) * frac;
        }
    }
    const quint32 dataBytes = static_cast<quint32>(mono16.size() * 2);
    QByteArray wav;
    wav.reserve(static_cast<qsizetype>(44 + dataBytes));
    auto put16 = [&wav](quint16 v) { wav.append(static_cast<char>(v & 0xff)); wav.append(static_cast<char>((v >> 8) & 0xff)); };
    auto put32 = [&wav](quint32 v) {
        wav.append(static_cast<char>(v & 0xff)); wav.append(static_cast<char>((v >> 8) & 0xff));
        wav.append(static_cast<char>((v >> 16) & 0xff)); wav.append(static_cast<char>((v >> 24) & 0xff));
    };
    wav.append("RIFF", 4); put32(36 + dataBytes); wav.append("WAVE", 4);
    wav.append("fmt ", 4); put32(16); put16(1); put16(1); put32(16000);
    put32(32000); put16(2); put16(16); wav.append("data", 4); put32(dataBytes);
    for (float sample : mono16) {
        const float clipped = std::clamp(sample, -1.0f, 1.0f);
        const qint16 pcm = static_cast<qint16>(std::lrint(clipped * 32767.0f));
        put16(static_cast<quint16>(pcm));
    }
    return wav;
}

// Gentle speech cleanup: high-pass rumble removal plus a soft noise gate.
// A soft gate is used to avoid chopping quiet consonants and speech endings.
void suppressBackgroundNoise(std::vector<float>& samples, int sampleRate)
{
    if (samples.empty() || sampleRate <= 0) return;
    const float alpha = static_cast<float>(std::exp(-2.0 * 3.141592653589793 * 85.0 / sampleRate));
    float previousInput = 0.0f;
    float previousOutput = 0.0f;
    for (float& sample : samples) {
        const float input = sample;
        float filtered = alpha * (previousOutput + input - previousInput);
        previousInput = input;
        previousOutput = filtered;
        const float magnitude = std::abs(filtered);
        constexpr float floorLevel = 0.0025f;
        constexpr float fullLevel = 0.0090f;
        if (magnitude < fullLevel) {
            const float gain = std::clamp((magnitude - floorLevel) / (fullLevel - floorLevel), 0.0f, 1.0f);
            filtered *= gain;
        }
        sample = std::clamp(filtered, -1.0f, 1.0f);
    }
}

struct CloudflareSttResult { bool success = false; QString text; QString error; };

CloudflareSttResult cloudflareTranscribe(const std::vector<float>& samples, int sampleRate,
                                         const QString& accountId, const QString& apiToken,
                                         const QString& language)
{
    CloudflareSttResult result;
    const QByteArray wav = makePcmWav16k(samples, sampleRate);
    if (wav.isEmpty()) { result.error = QStringLiteral("오디오 데이터가 비어 있습니다."); return result; }
    const QString endpoint = QStringLiteral("https://api.cloudflare.com/client/v4/accounts/%1/ai/run/%2")
        .arg(accountId, QStringLiteral("@cf/openai/whisper-large-v3-turbo"));
    QJsonObject payload;
    payload.insert(QStringLiteral("audio"), QString::fromLatin1(wav.toBase64()));
    payload.insert(QStringLiteral("task"), QStringLiteral("transcribe"));
    payload.insert(QStringLiteral("vad_filter"), true);
    payload.insert(QStringLiteral("condition_on_previous_text"), false);
    if (!language.isEmpty() && language != QStringLiteral("auto"))
        payload.insert(QStringLiteral("language"), language);
    QNetworkAccessManager manager;
    QNetworkRequest request{QUrl(endpoint)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", QByteArray("Bearer ") + apiToken.toUtf8());
    QNetworkReply* reply = manager.post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer timeout; timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(22000);
    loop.exec();
    if (!timeout.isActive()) {
        reply->abort();
        result.error = QStringLiteral("온라인 음성인식 응답 시간 초과");
    } else {
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QJsonObject root = QJsonDocument::fromJson(body).object();
        const QJsonObject data = root.value(QStringLiteral("result")).toObject();
        if (http == 429) result.error = QStringLiteral("Cloudflare 무료 사용 한도 또는 요청 제한에 도달했습니다. 유료 전환은 하지 않습니다.");
        else if (reply->error() != QNetworkReply::NoError || !root.value(QStringLiteral("success")).toBool())
            result.error = QStringLiteral("Cloudflare 음성인식 오류 (HTTP %1): %2").arg(http).arg(root.value(QStringLiteral("errors")).toArray().first().toObject().value(QStringLiteral("message")).toString(reply->errorString()));
        else {
            result.text = data.value(QStringLiteral("text")).toString().trimmed();
            result.success = !result.text.isEmpty();
            if (!result.success) result.error = QStringLiteral("음성에서 인식된 문자가 없습니다.");
        }
    }
    reply->deleteLater();
    return result;
}

QPair<QString, QString> translateWithMyMemory(const QString& text, const QString& source, const QString& target)
{
    if (text.trimmed().isEmpty()) return {};
    if (source.isEmpty() || target.isEmpty()) return {QString(), QStringLiteral("번역 언어를 지정하세요.")};
    if (source == target) return {text, QString()};
    if (text.size() > 4500) return {QString(), QStringLiteral("무료 번역 요청 글자 수 제한을 초과했습니다.")};
    QNetworkAccessManager manager;
    QUrl url(QStringLiteral("https://api.mymemory.translated.net/get"));
    QUrlQuery query; query.addQueryItem("q", text); query.addQueryItem("langpair", source + "|" + target); url.setQuery(query);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "DragonMale-Translate/0.9.1");
    QNetworkReply* reply = manager.get(request);
    QEventLoop loop; QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer timeout; timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(16000); loop.exec();
    QString translated, error;
    if (!timeout.isActive()) { reply->abort(); error = QStringLiteral("무료 번역 서버 응답 시간 초과"); }
    else {
        const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        const int status = root.value(QStringLiteral("responseStatus")).toInt();
        if (http == 429 || status == 429) error = QStringLiteral("무료 번역 한도 도달. 유료 전환은 하지 않습니다.");
        else if (reply->error() != QNetworkReply::NoError) error = reply->errorString();
        else translated = root.value(QStringLiteral("responseData")).toObject().value(QStringLiteral("translatedText")).toString();
        if (translated.isEmpty() && error.isEmpty()) error = QStringLiteral("번역 결과가 없습니다.");
    }
    reply->deleteLater();
    return {translated, error};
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
    streamingTimer_->setInterval(500);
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
    auto *sideInfoText = makeCaption("Cloudflare 정밀 인식 경로를 유지합니다. Sherpa-ONNX 로컬 스트리밍 엔진은 별도 SDK/모델 설치 및 연결 검증이 필요합니다.");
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
    sttHeader->addWidget(makeCaption("온라인 음성인식 엔진"));
    sttHeader->addStretch();
    micLayout->addLayout(sttHeader);
    auto *modelRow = new QHBoxLayout;
    auto *cloudHeader = new QLabel("온라인 음성인식 연결 (Cloudflare Workers AI)");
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
    auto *sttHint = makeCaption("음성은 짧은 WAV 구간으로 Cloudflare Workers AI에 전송됩니다. 이 앱은 유료 제공자로 자동 전환하지 않습니다. Cloudflare 계정은 Free 사용 한도와 결제수단 미등록 상태를 직접 확인하세요. API Token은 Windows 사용자 설정에 저장됩니다.");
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
    sttStatus_ = makeCaption("대기 중 · 마이크와 PC 음성을 수집하고 음성 구간 감지 후 온라인 인식·번역을 진행합니다.");
    sttStatus_->setWordWrap(true);
    recordActionLayout->addWidget(sttStatus_);
    auto *privacyHint = makeCaption("개인정보 안내: 현재 활성화된 STT 경로는 음성 구간을 Cloudflare Workers AI로 전송합니다. 인식된 문장은 MyMemory 번역 서비스로 전송됩니다. PC 출력은 Windows 기본 재생 장치의 시스템 믹스이며 다른 앱 소리가 포함될 수 있습니다.");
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
    auto [voicePage, voiceLayout] = makePage("음성 및 화자", "마이크 입력과 온라인 음성인식 연결을 관리합니다.");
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
    statusBar()->showMessage("온라인 Cloudflare STT 및 MyMemory 문자 번역 준비 · 음성생성은 제외되어 있습니다.");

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
        QMessageBox::warning(this, "온라인 음성인식 연결 정보 필요",
            "음성 및 화자 화면에서 Cloudflare Account ID와 API Token을 입력하고 저장하세요.");
        return;
    }
    saveSettings();
    if ((transcriptionThread_ && transcriptionThread_->isRunning()) || (streamingTimer_ && streamingTimer_->isActive())) {
        statusBar()->showMessage("이전 녹음의 실시간 인식·번역이 끝날 때까지 기다려 주세요.", 5000);
        return;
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
    capturedMonoSamples_.clear();
    capturedPcSamples_.clear();
    sherpaReady_ = false;
    lastMicPartial_.clear();
    lastPcPartial_.clear();
    sherpaMic_ = std::make_unique<SherpaOnnxStreamingStt>();
    sherpaPc_ = std::make_unique<SherpaOnnxStreamingStt>();
    const QMap<QString, QString> sherpaLanguageDirs{{"한국어", "ko"}, {"English", "en"}, {"日本語", "ja"}, {"中文", "zh"}, {"Deutsch", "de"}, {"Français", "fr"}, {"Español", "es"}, {"Nederlands", "nl"}};
    const QString sherpaBaseDir = QCoreApplication::applicationDirPath() + QStringLiteral("/models/sherpa-onnx");
    const QString sherpaMicDir = sherpaBaseDir + QLatin1Char('/') + sherpaLanguageDirs.value(inputLanguage_->currentText(), QStringLiteral("ko"));
    const QString sherpaPcDir = sherpaBaseDir + QLatin1Char('/') + sherpaLanguageDirs.value(outputLanguage_->currentText(), QStringLiteral("en"));
    QString sherpaError;
    if (sherpaMic_->initialize(sherpaMicDir, 2, &sherpaError) &&
        sherpaPc_->initialize(sherpaPcDir, 2, &sherpaError)) {
        sherpaReady_ = true;
        connect(sherpaMic_.get(), &SherpaOnnxStreamingStt::partialTextChanged, this, [this](const QString &text) {
            if (text.isEmpty() || text == lastMicPartial_) return;
            lastMicPartial_ = text;
            sourceText_->setPlainText(QStringLiteral("[내 마이크 · 실시간 임시 자막]\n") + text + QStringLiteral("\n\n") + sourceText_->toPlainText());
        });
        connect(sherpaPc_.get(), &SherpaOnnxStreamingStt::partialTextChanged, this, [this](const QString &text) {
            if (text.isEmpty() || text == lastPcPartial_) return;
            lastPcPartial_ = text;
            sourceText_->setPlainText(QStringLiteral("[상대방 · 실시간 임시 자막]\n") + text + QStringLiteral("\n\n") + sourceText_->toPlainText());
        });
        connect(sherpaMic_.get(), &SherpaOnnxStreamingStt::engineError, this, [this](const QString &e) { sttStatus_->setText(QStringLiteral("Sherpa 마이크 오류: ") + e); });
        connect(sherpaPc_.get(), &SherpaOnnxStreamingStt::engineError, this, [this](const QString &e) { sttStatus_->setText(QStringLiteral("Sherpa PC 오디오 오류: ") + e); });
        const QString micProvider = sherpaMic_->activeProvider();
        const QString pcProvider = sherpaPc_->activeProvider();
        sttStatus_->setText(QStringLiteral("로컬 실시간 자막 준비 완료 · 마이크: %1 · PC: %2 · Cloudflare 정밀 인식/번역 대기")
            .arg(micProvider, pcProvider));
    } else {
        sherpaMic_.reset(); sherpaPc_.reset();
        sttStatus_->setText(QStringLiteral("Sherpa-ONNX 모델/런타임을 찾지 못했습니다. Cloudflare 음성인식/번역 경로로 계속합니다: ") + sherpaError);
    }
    micStreamOffset_ = 0;
    pcStreamOffset_ = 0;
    streamingCaptureActive_ = true;
    sourceText_->clear();
    translatedText_->clear();
    pendingAudioBytes_.clear();
    captureFormat_ = format;
    transcribeButton_->setEnabled(false);
    sttStatus_->setText("온라인 실시간 처리 중 · 음성 구간을 인식하고 의미 단위별 번역을 진행합니다.");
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
                    capturedPcSamples_.insert(capturedPcSamples_.end(), chunk.begin(), chunk.end());
                    if (sherpaReady_ && sherpaPc_ && !chunk.empty())
                        sherpaPc_->acceptAudio(chunk.data(), static_cast<int>(chunk.size()), 16000);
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
    statusBar()->showMessage("마이크와 PC 오디오 수집을 시작했습니다. 음성 구간이 감지되면 온라인 인식·번역합니다.", 7000);
}

void MainWindow::stopMicrophone()
{
    audioTimer_->stop();
    if (pcLoopback_) { pcLoopback_->stop(); pcLoopback_.reset(); }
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
    if (pcAudioStatus_) { pcAudioStatus_->setText("●  PC 오디오 대기"); pcAudioStatus_->setObjectName("mutedPill"); pcAudioStatus_->style()->unpolish(pcAudioStatus_); pcAudioStatus_->style()->polish(pcAudioStatus_); }
    micStatus_->setText("●  마이크 대기");
    micStatus_->setObjectName("mutedPill");
    micStatus_->style()->unpolish(micStatus_);
    micStatus_->style()->polish(micStatus_);
    audioDevice_->setEnabled(!QMediaDevices::audioInputs().isEmpty());
    if (pcLoopbackEnabled_) pcLoopbackEnabled_->setEnabled(true);
    micStartButton_->setEnabled(audioDevice_->isEnabled());
    micStopButton_->setEnabled(false);
    if (micDuration_)
        micDuration_->setText(QString("캡처 종료 · 총 %1 KB 수신").arg(capturedBytes_ / 1024));
    streamingCaptureActive_ = false;
    // Keep the 500 ms streaming timer alive so queued WASAPI audio callbacks
    // can append their final samples before the final-tail flush runs.
    transcribeButton_->setEnabled(false);
    if (!capturedMonoSamples_.empty() || !capturedPcSamples_.empty()) {
        const double micSeconds = static_cast<double>(capturedMonoSamples_.size()) / qMax(1, captureFormat_.sampleRate());
        const double pcSeconds = static_cast<double>(capturedPcSamples_.size()) / 16000.0;
        sttStatus_->setText(QString("수집 종료 · 마지막 구간 처리 중 · 마이크 %1초 / PC 출력 %2초").arg(micSeconds, 0, 'f', 1).arg(pcSeconds, 0, 'f', 1));
    }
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
    std::vector<float> sherpaChunk;
    sherpaChunk.reserve(static_cast<size_t>(frames));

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
        capturedMonoSamples_.push_back(mono);
        sherpaChunk.push_back(mono);
    }
    if (sherpaReady_ && sherpaMic_ && !sherpaChunk.empty())
        sherpaMic_->acceptAudio(sherpaChunk.data(), static_cast<int>(sherpaChunk.size()), captureFormat_.sampleRate());
}

void MainWindow::processStreamingChunks()
{
    if (!streamingTimer_ || (transcriptionThread_ && transcriptionThread_->isRunning()))
        return;

    const int micRate = captureFormat_.sampleRate() > 0 ? captureFormat_.sampleRate() : 16000;
    const bool flushTail = !streamingCaptureActive_;
    const QString accountId = cloudflareAccountIdEdit_->text().trimmed();
    const QString apiToken = cloudflareApiTokenEdit_->text().trimmed();
    if (accountId.isEmpty() || apiToken.isEmpty()) {
        streamingTimer_->stop();
        sttStatus_->setText("Cloudflare Account ID와 API Token을 입력해야 합니다.");
        return;
    }

    // Voice activity segmentation: wait for at least 1.0 s, then prefer a
    // 220 ms silence boundary; cap a segment at 3.0 s to bound latency.
    auto takeVoiceSegment = [flushTail](const std::vector<float>& source, size_t& offset,
                                        int sampleRate, std::vector<float>& out) {
        if (offset >= source.size() || sampleRate <= 0) return false;
        const size_t available = source.size() - offset;
        const size_t minSamples = static_cast<size_t>(sampleRate * 1.0);
        const size_t maxSamples = static_cast<size_t>(sampleRate * 3.0);
        const size_t silenceSamples = static_cast<size_t>(sampleRate * 0.22);
        if (available < minSamples && !flushTail) return false;
        if (available < static_cast<size_t>(sampleRate * 0.55)) {
            if (flushTail) offset = source.size();
            return false;
        }
        const size_t scanLimit = std::min(available, maxSamples);
        size_t boundary = scanLimit;
        if (available >= minSamples) {
            const size_t frame = std::max<size_t>(1, static_cast<size_t>(sampleRate * 0.02));
            size_t silentRun = 0;
            for (size_t pos = minSamples; pos + frame <= scanLimit; pos += frame) {
                long double energy = 0.0;
                for (size_t i = pos; i < pos + frame; ++i)
                    energy += static_cast<long double>(source[offset + i]) * source[offset + i];
                const double rms = std::sqrt(static_cast<double>(energy / frame));
                if (rms < 0.008) silentRun += frame;
                else silentRun = 0;
                if (silentRun >= silenceSamples) {
                    boundary = pos + frame;
                    break;
                }
            }
        }
        if (available < maxSamples && boundary == scanLimit && !flushTail)
            return false;
        const size_t count = std::min(available, boundary);
        if (count < static_cast<size_t>(sampleRate * 0.55)) return false;
        out.assign(source.begin() + static_cast<std::ptrdiff_t>(offset),
                   source.begin() + static_cast<std::ptrdiff_t>(offset + count));
        offset += count;
        return true;
    };

    std::vector<float> micSegment, pcSegment;
    const bool hasMic = takeVoiceSegment(capturedMonoSamples_, micStreamOffset_, micRate, micSegment);
    const bool hasPc = takeVoiceSegment(capturedPcSamples_, pcStreamOffset_, 16000, pcSegment);
    if (!hasMic && !hasPc) {
        if (flushTail && micStreamOffset_ >= capturedMonoSamples_.size() &&
            pcStreamOffset_ >= capturedPcSamples_.size()) {
            streamingTimer_->stop();
            sttStatus_->setText("음성인식과 번역 처리가 끝났습니다.");
            transcribeButton_->setEnabled(false);
        }
        return;
    }

    const QMap<QString, QString> languageCodes{{"한국어", "ko"}, {"English", "en"}, {"日本語", "ja"}, {"中文", "zh"}, {"Deutsch", "de"}, {"Français", "fr"}, {"Español", "es"}, {"Nederlands", "nl"}};
    // Microphone = user's language; PC loopback = conversation partner's language.
    // Each stream is explicitly transcribed in its configured source language,
    // then translated into the opposite configured language.
    const QString myLanguageCode = languageCodes.value(inputLanguage_->currentText());
    const QString partnerLanguageCode = languageCodes.value(outputLanguage_->currentText());
    const QString micLanguage = myLanguageCode;
    const QString pcLanguage = partnerLanguageCode;
    const QString micSource = myLanguageCode;
    const QString pcSource = partnerLanguageCode;
    const QString micTarget = partnerLanguageCode;
    const QString pcTarget = myLanguageCode;

    sttStatus_->setText("온라인 음성인식 중 · 음성 구간 분석 후 의미가 형성된 부분을 번역합니다...");
    transcriptionThread_ = QThread::create([this, micSegment = std::move(micSegment), pcSegment = std::move(pcSegment),
        hasMic, hasPc, accountId, apiToken, micLanguage, pcLanguage, micSource, pcSource, micTarget, pcTarget, micRate]() {
        struct Item { QString label; QString source; QString translated; QString error; };
        auto process = [accountId, apiToken](const QString& label, const std::vector<float>& audio, int rate,
                           const QString& sttLanguage, const QString& sourceLanguage, const QString& targetLanguage) -> Item {
            Item item; item.label = label;
            if (audio.empty()) return item;
            auto cleanedAudio = audio;
            suppressBackgroundNoise(cleanedAudio, rate);
            const auto stt = cloudflareTranscribe(cleanedAudio, rate, accountId, apiToken, sttLanguage);
            item.source = stt.text;
            if (!stt.success) { item.error = stt.error; return item; }
            if (targetLanguage.isEmpty()) {
                item.error = QStringLiteral("양방향 번역을 위해 입력 언어를 자동 감지가 아닌 실제 언어로 지정하세요.");
                return item;
            }
            // Split complete sentences first. If the ASR chunk has no sentence punctuation,
            // the VAD end-of-utterance acts as the current phrase boundary.
            const QRegularExpression sentenceBoundary(QStringLiteral("(?<=[.!?。？！])\\s+"));
            const QStringList units = stt.text.split(sentenceBoundary, Qt::SkipEmptyParts);
            QStringList translatedUnits;
            QStringList errors;
            for (const QString& unit : units) {
                const auto translated = translateWithMyMemory(unit.trimmed(), sourceLanguage, targetLanguage);
                if (!translated.first.isEmpty()) translatedUnits.push_back(translated.first);
                if (!translated.second.isEmpty()) errors.push_back(translated.second);
            }
            item.translated = translatedUnits.join(QStringLiteral(" "));
            item.error = errors.join(QStringLiteral("; "));
            return item;
        };
        std::future<Item> micFuture, pcFuture;
        if (hasMic) micFuture = std::async(std::launch::async, process, QStringLiteral("[내 마이크]"),
                                           std::move(micSegment), micRate, micLanguage, micSource, micTarget);
        if (hasPc) pcFuture = std::async(std::launch::async, process, QStringLiteral("[상대방 · PC 출력]"),
                                         std::move(pcSegment), 16000, pcLanguage, pcSource, pcTarget);
        QList<Item> items;
        if (hasMic) items.push_back(micFuture.get());
        if (hasPc) items.push_back(pcFuture.get());
        QMetaObject::invokeMethod(this, [this, items] {
            for (const auto& item : items) {
                if (!item.source.isEmpty()) {
                    sourceText_->append(item.label + "\n" + item.source);
                    if (!item.translated.isEmpty()) {
                        translatedText_->append(item.label + "\n" + item.translated);
                        appendHistoryEntry(item.label + " " + item.source, item.translated);
                    } else {
                        translatedText_->append(item.label + " 번역 실패/대기: " + item.error);
                    }
                } else if (!item.error.isEmpty()) {
                    sourceText_->append(item.label + " 인식 오류: " + item.error);
                }
            }
            // Release already processed samples so long conversations do not grow memory without bound.
            if (micStreamOffset_ > 0) {
                capturedMonoSamples_.erase(capturedMonoSamples_.begin(),
                    capturedMonoSamples_.begin() + static_cast<std::ptrdiff_t>(micStreamOffset_));
                micStreamOffset_ = 0;
            }
            if (pcStreamOffset_ > 0) {
                capturedPcSamples_.erase(capturedPcSamples_.begin(),
                    capturedPcSamples_.begin() + static_cast<std::ptrdiff_t>(pcStreamOffset_));
                pcStreamOffset_ = 0;
            }
            sttStatus_->setText(streamingCaptureActive_
                ? QStringLiteral("실시간 처리 중 · 다음 음성 구간을 수집하고 있습니다.")
                : QStringLiteral("수집 종료 · 남은 음성 구간을 처리하고 있습니다."));
            if (transcriptionThread_) { transcriptionThread_->wait(); delete transcriptionThread_; transcriptionThread_ = nullptr; }
        }, Qt::QueuedConnection);
    });
    transcriptionThread_->start();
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
