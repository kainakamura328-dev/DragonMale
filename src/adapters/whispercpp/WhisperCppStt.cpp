#include "WhisperCppStt.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <QStringList>

namespace {
void put16(QByteArray &b, quint16 v) { char x[2]; qToLittleEndian(v, reinterpret_cast<uchar*>(x)); b.append(x, 2); }
void put32(QByteArray &b, quint32 v) { char x[4]; qToLittleEndian(v, reinterpret_cast<uchar*>(x)); b.append(x, 4); }
}

WhisperCppStt::WhisperCppStt(QObject *parent) : QObject(parent) {}

bool WhisperCppStt::initialize(const QString &modelDirectory, int cpuThreads, QString *error)
{
    const QString appData = qEnvironmentVariable("LOCALAPPDATA");
    const QDir runtime(QDir(appData).filePath("DragonMaleTranslate/runtime/whisper"));
    executablePath_ = runtime.filePath("whisper-cli.exe");
    if (!QFileInfo::exists(executablePath_)) executablePath_ = runtime.filePath("whisper.exe");
    QDir langDir(modelDirectory);
    language_ = langDir.dirName();
    if (language_ != "ko" && language_ != "en" && language_ != "ja" && language_ != "zh" && language_ != "de" && language_ != "fr" && language_ != "es" && language_ != "nl") language_ = "auto";
    const QStringList modelCandidates = {
        langDir.filePath("ggml-large-v3-turbo-q5_0.bin"),
        langDir.filePath("../ggml-large-v3-turbo-q5_0.bin"),
        QDir(appData).filePath("DragonMaleTranslate/models/whisper/ggml-large-v3-turbo-q5_0.bin")
    };
    modelPath_.clear();
    for (const QString &p : modelCandidates) if (QFileInfo::exists(p)) { modelPath_ = QFileInfo(p).absoluteFilePath(); break; }
    if (!QFileInfo::exists(executablePath_) || modelPath_.isEmpty()) {
        if (error) *error = QStringLiteral("Whisper 실행 파일 또는 large-v3-turbo Q5_0 모델이 없습니다. 앱의 초기 다운로드를 다시 실행하세요.");
        return false;
    }
    cpuThreads_ = qBound(2, cpuThreads, 8);
    QProcess check;
    check.start(executablePath_, {"--help"});
    if (!check.waitForStarted(5000) || !check.waitForFinished(15000)) {
        if (error) *error = QStringLiteral("whisper-cli.exe 실행을 확인하지 못했습니다.");
        return false;
    }
    cancelRequested_.store(false);
    reset();
    return true;
}

bool WhisperCppStt::isAvailable() const { return !executablePath_.isEmpty() && QFileInfo::exists(executablePath_) && QFileInfo::exists(modelPath_); }
QString WhisperCppStt::activeProvider() const { return QStringLiteral("Whisper large-v3-turbo Q5_0 · CPU"); }

void WhisperCppStt::cancel() { cancelRequested_.store(true); }

void WhisperCppStt::reset()
{
    audio_.clear(); processedUntil_ = 0; silenceSamples_ = 0; lastText_.clear(); utteranceText_.clear(); busy_ = false;
}

bool WhisperCppStt::writeWaveFile(const QString &path, const QVector<float> &samples) const
{
    QByteArray pcm; pcm.reserve(samples.size() * 2);
    for (float f : samples) {
        const float v = std::clamp(f, -1.0f, 1.0f);
        const qint16 s = static_cast<qint16>(std::lrint(v * 32767.0f));
        put16(pcm, static_cast<quint16>(s));
    }
    QByteArray wav("RIFF", 4); put32(wav, 36u + static_cast<quint32>(pcm.size())); wav.append("WAVEfmt ", 8);
    put32(wav, 16); put16(wav, 1); put16(wav, 1); put32(wav, 16000); put32(wav, 32000); put16(wav, 2); put16(wav, 16);
    wav.append("data", 4); put32(wav, static_cast<quint32>(pcm.size())); wav.append(pcm);
    QFile file(path); return file.open(QIODevice::WriteOnly) && file.write(wav) == wav.size();
}

void WhisperCppStt::acceptAudio(const float *samples, int count, int sampleRate)
{
    if (!isAvailable() || !samples || count <= 0 || sampleRate <= 0 || busy_) return;
    // Convert to 16 kHz mono. Input is already mono; linear interpolation is sufficient here.
    if (sampleRate == 16000) {
        for (int i = 0; i < count; ++i) audio_.push_back(std::clamp(samples[i], -1.0f, 1.0f));
    } else {
        const int outCount = qMax(1, static_cast<int>(std::llround(static_cast<double>(count) * 16000.0 / sampleRate)));
        for (int i = 0; i < outCount; ++i) {
            const double pos = static_cast<double>(i) * sampleRate / 16000.0;
            const int a = qBound(0, static_cast<int>(pos), count - 1), b = qMin(a + 1, count - 1);
            const float frac = static_cast<float>(pos - a);
            audio_.push_back(samples[a] + (samples[b] - samples[a]) * frac);
        }
    }
    const int newlyAdded = static_cast<int>(audio_.size()) - processedUntil_;
    if (newlyAdded <= 0) return;
    double rms = 0.0;
    for (int i = qMax(0, static_cast<int>(audio_.size()) - newlyAdded); i < audio_.size(); ++i) rms += audio_[i] * audio_[i];
    rms = std::sqrt(rms / qMax(1, newlyAdded));
    if (rms < 0.008) silenceSamples_ += newlyAdded; else silenceSamples_ = 0;

    constexpr int windowSamples = 6 * 16000;
    constexpr int hopSamples = 3 * 16000;
    if (audio_.size() - processedUntil_ >= hopSamples && audio_.size() >= windowSamples) decodeWindow(false);
    if (silenceSamples_ >= 16000 && audio_.size() > processedUntil_ && audio_.size() >= 16000) {
        decodeWindow(true);
        if (!utteranceText_.trimmed().isEmpty()) emit endpointDetected(utteranceText_.trimmed());
        utteranceText_.clear(); lastText_.clear(); audio_.clear(); processedUntil_ = 0; silenceSamples_ = 0;
    }
    // Bound memory if a speaker never pauses.
    if (audio_.size() > 30 * 16000) {
        decodeWindow(true);
        const int keep = 3 * 16000;
        audio_ = audio_.mid(qMax(0, static_cast<int>(audio_.size()) - keep)); processedUntil_ = 0;
    }
}

bool WhisperCppStt::decodeWindow(bool finalWindow)
{
    if (busy_ || audio_.isEmpty()) return false;
    busy_ = true;
    const int end = static_cast<int>(audio_.size());
    const int start = qMax(0, end - (finalWindow ? 12 * 16000 : 6 * 16000));
    QVector<float> window = audio_.mid(start, end - start);
    QTemporaryDir temp;
    if (!temp.isValid()) { busy_ = false; emit engineError(QStringLiteral("Whisper 임시 오디오 파일을 만들 수 없습니다.")); return false; }
    const QString wav = temp.filePath("input.wav");
    if (!writeWaveFile(wav, window)) { busy_ = false; emit engineError(QStringLiteral("Whisper 입력 WAV 파일 생성 실패")); return false; }
    QProcess proc;
    proc.setProgram(executablePath_);
    proc.setArguments({"-m", modelPath_, "-f", wav, "-l", language_, "-t", QString::number(cpuThreads_), "-nt", "-np", "-ng"});
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    proc.start();
    if (!proc.waitForStarted(10000)) {
        busy_ = false; emit engineError(QStringLiteral("whisper-cli.exe를 시작하지 못했습니다.")); return false;
    }
    bool finished = false;
    while (!finished && !cancelRequested_.load()) finished = proc.waitForFinished(250);
    if (!finished) {
        proc.kill(); proc.waitForFinished(); busy_ = false;
        if (!cancelRequested_.load()) emit engineError(QStringLiteral("Whisper CPU 인식 시간이 초과되었습니다. 오디오 구간을 줄이거나 더 작은 모델이 필요합니다."));
        return false;
    }
    const QString output = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
    const QString diagnostics = QString::fromUtf8(proc.readAllStandardError()).trimmed();
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        busy_ = false; emit engineError(QStringLiteral("Whisper 인식 실패: ") + (diagnostics.isEmpty() ? output : diagnostics).left(500)); return false;
    }
    QString text = output;
    const QStringList lines = text.split(QRegularExpression("[\\r\\n]+"), Qt::SkipEmptyParts);
    if (!lines.isEmpty()) text = lines.join(QStringLiteral(" "));
    text.replace(QRegularExpression(QStringLiteral("^\\[[^\\]]+\\]\\s*")), QString());
    text = text.trimmed();
    if (!text.isEmpty() && text != lastText_) {
        lastText_ = text;
        utteranceText_ = text;
        emit partialTextChanged(text);
    }
    processedUntil_ = end;
    busy_ = false;
    return true;
}
