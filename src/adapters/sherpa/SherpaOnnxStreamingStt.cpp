#include "SherpaOnnxStreamingStt.h"
#include <QDir>
#include <QFileInfo>
#include <QByteArray>
#include <algorithm>
#include <QStringList>

SherpaOnnxStreamingStt::SherpaOnnxStreamingStt(QObject *parent) : QObject(parent) {}

SherpaOnnxStreamingStt::~SherpaOnnxStreamingStt()
{
#ifdef DMT_WITH_SHERPA_ONNX
    if (stream_) SherpaOnnxDestroyOnlineStream(stream_);
    if (recognizer_) SherpaOnnxDestroyOnlineRecognizer(recognizer_);
#endif
}

bool SherpaOnnxStreamingStt::initialize(const QString &modelDirectory, int cpuThreads, QString *error)
{
#ifdef DMT_WITH_SHERPA_ONNX
    const QDir dir(modelDirectory);
    auto findModel = [&dir](const QString &plain, const QString &prefix) {
        const QString direct = dir.filePath(plain);
        if (QFileInfo::exists(direct)) return direct;
        QStringList candidates = dir.entryList({prefix + QStringLiteral("*.int8.onnx")}, QDir::Files, QDir::Name);
        if (candidates.isEmpty()) candidates = dir.entryList({prefix + QStringLiteral("*.onnx")}, QDir::Files, QDir::Name);
        if (candidates.isEmpty()) return QString();
        // Prefer int8 encoder/joiner for lower RAM/VRAM; decoder often ships fp32 only.
        return dir.filePath(candidates.first());
    };
    const QString encoder = findModel(QStringLiteral("encoder.onnx"), QStringLiteral("encoder"));
    const QString decoder = findModel(QStringLiteral("decoder.onnx"), QStringLiteral("decoder"));
    const QString joiner = findModel(QStringLiteral("joiner.onnx"), QStringLiteral("joiner"));
    const QString tokens = dir.filePath("tokens.txt");
    for (const QString &file : {encoder, decoder, joiner, tokens}) {
        if (!QFileInfo::exists(file)) {
            if (error) *error = QStringLiteral("Sherpa-ONNX 모델 파일이 없습니다: %1").arg(file);
            return false;
        }
    }

    SherpaOnnxOnlineRecognizerConfig config{};
    config.feat_config.sample_rate = 16000;
    config.feat_config.feature_dim = 80;
    const QByteArray enc = QFileInfo(encoder).absoluteFilePath().toLocal8Bit();
    const QByteArray dec = QFileInfo(decoder).absoluteFilePath().toLocal8Bit();
    const QByteArray joi = QFileInfo(joiner).absoluteFilePath().toLocal8Bit();
    const QByteArray tok = QFileInfo(tokens).absoluteFilePath().toLocal8Bit();
#ifdef DMT_STT_PROVIDER_CUDA
    QByteArray provider("cuda");
#else
    QByteArray provider("cpu");
#endif
    const QByteArray method("greedy_search");
    config.model_config.transducer.encoder = enc.constData();
    config.model_config.transducer.decoder = dec.constData();
    config.model_config.transducer.joiner = joi.constData();
    config.model_config.tokens = tok.constData();
    config.model_config.provider = provider.constData();
    config.model_config.num_threads = qBound(1, cpuThreads, 4);
    config.decoding_method = method.constData();
    config.enable_endpoint = 1;
    config.rule1_min_trailing_silence = 0.30f;
    config.rule2_min_trailing_silence = 0.50f;
    config.rule3_min_utterance_length = 20.0f;

    if (stream_) { SherpaOnnxDestroyOnlineStream(stream_); stream_ = nullptr; }
    if (recognizer_) { SherpaOnnxDestroyOnlineRecognizer(recognizer_); recognizer_ = nullptr; }
    recognizer_ = SherpaOnnxCreateOnlineRecognizer(&config);
    if (!recognizer_) {
#ifdef DMT_STT_PROVIDER_CUDA
#ifdef DMT_STT_ALLOW_CPU_FALLBACK
        // A CUDA-enabled SDK is required for GPU execution. If its CUDA/cuDNN
        // runtime is unavailable or GPU initialization fails, retry on CPU.
        provider = QByteArray("cpu");
        config.model_config.provider = provider.constData();
        recognizer_ = SherpaOnnxCreateOnlineRecognizer(&config);
        if (recognizer_) {
            activeProvider_ = QStringLiteral("CPU (CUDA 초기화 실패로 대체)");
        }
#endif
#endif
        if (!recognizer_) {
            if (error) *error = QStringLiteral("Sherpa-ONNX 인식기를 만들지 못했습니다. SDK, 모델 형식 및 CPU/CUDA 런타임 DLL을 확인하세요.");
            return false;
        }
    } else {
#ifdef DMT_STT_PROVIDER_CUDA
        activeProvider_ = QStringLiteral("NVIDIA CUDA GPU");
#else
        activeProvider_ = QStringLiteral("CPU");
#endif
    }
    stream_ = SherpaOnnxCreateOnlineStream(recognizer_);
    if (!stream_) {
        SherpaOnnxDestroyOnlineRecognizer(recognizer_); recognizer_ = nullptr;
        if (error) *error = QStringLiteral("Sherpa-ONNX 오디오 스트림을 만들지 못했습니다.");
        return false;
    }
    lastText_.clear();
    return true;
#else
    Q_UNUSED(modelDirectory); Q_UNUSED(cpuThreads);
    if (error) *error = QStringLiteral("Sherpa-ONNX 라이브러리가 빌드에 포함되지 않았습니다. SHERPA_ONNX_ROOT를 지정해 다시 빌드하세요.");
    return false;
#endif
}

void SherpaOnnxStreamingStt::acceptAudio(const float *samples, int count, int sampleRate)
{
#ifdef DMT_WITH_SHERPA_ONNX
    if (!recognizer_ || !stream_ || !samples || count <= 0 || sampleRate <= 0) return;
    // The model is configured for 16 kHz mono. Resample incoming capture audio
    // (commonly 44.1/48 kHz) before feeding Sherpa-ONNX.
    std::vector<float> resampled;
    const float *input = samples;
    int inputCount = count;
    if (sampleRate != 16000) {
        const size_t outputCount = static_cast<size_t>(static_cast<double>(count) * 16000.0 / sampleRate);
        if (outputCount == 0) return;
        resampled.resize(outputCount);
        const double ratio = static_cast<double>(sampleRate) / 16000.0;
        for (size_t i = 0; i < outputCount; ++i) {
            const double pos = static_cast<double>(i) * ratio;
            const size_t left = std::min(static_cast<size_t>(pos), static_cast<size_t>(count - 1));
            const size_t right = std::min(left + 1, static_cast<size_t>(count - 1));
            const float frac = static_cast<float>(pos - static_cast<double>(left));
            resampled[i] = samples[left] + (samples[right] - samples[left]) * frac;
        }
        input = resampled.data();
        inputCount = static_cast<int>(resampled.size());
    }
    SherpaOnnxOnlineStreamAcceptWaveform(stream_, 16000, input, inputCount);
    while (SherpaOnnxIsOnlineStreamReady(recognizer_, stream_))
        SherpaOnnxDecodeOnlineStream(recognizer_, stream_);
    const auto *result = SherpaOnnxGetOnlineStreamResult(recognizer_, stream_);
    if (result) {
        const QString text = QString::fromUtf8(result->text ? result->text : "").trimmed();
        if (!text.isEmpty() && text != lastText_) {
            lastText_ = text;
            emit partialTextChanged(text);
        }
        SherpaOnnxDestroyOnlineRecognizerResult(result);
    }
    if (SherpaOnnxOnlineStreamIsEndpoint(recognizer_, stream_)) {
        if (!lastText_.isEmpty()) emit endpointDetected(lastText_);
        SherpaOnnxOnlineStreamReset(recognizer_, stream_);
        lastText_.clear();
    }
#else
    Q_UNUSED(samples); Q_UNUSED(count); Q_UNUSED(sampleRate);
#endif
}

void SherpaOnnxStreamingStt::reset()
{
#ifdef DMT_WITH_SHERPA_ONNX
    if (recognizer_ && stream_) SherpaOnnxOnlineStreamReset(recognizer_, stream_);
#endif
    lastText_.clear();
}

bool SherpaOnnxStreamingStt::isAvailable() const
{
#ifdef DMT_WITH_SHERPA_ONNX
    return recognizer_ != nullptr && stream_ != nullptr;
#else
    return false;
#endif
}

QString SherpaOnnxStreamingStt::activeProvider() const
{
    return activeProvider_;
}
