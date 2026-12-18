#include "SherpaOnnxStreamingStt.h"
#include <QDir>
#include <QFileInfo>
#include <QByteArray>
#include <algorithm>
#include <QStringList>
#include <QCoreApplication>
#include <QDir>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

SherpaOnnxStreamingStt::SherpaOnnxStreamingStt(QObject *parent) : QObject(parent) {}

SherpaOnnxStreamingStt::~SherpaOnnxStreamingStt()
{
    if (stream_ && destroyStream_) destroyStream_(stream_);
    if (recognizer_ && destroyRecognizer_) destroyRecognizer_(recognizer_);
    stream_ = nullptr; recognizer_ = nullptr;
    if (sherpaLibrary_.isLoaded()) sherpaLibrary_.unload();
}

bool SherpaOnnxStreamingStt::initialize(const QString &modelDirectory, int cpuThreads, QString *error)
{
    if (!loadRuntime(error)) return false;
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

    if (stream_) { destroyStream_(stream_); stream_ = nullptr; }
    if (recognizer_) { destroyRecognizer_(recognizer_); recognizer_ = nullptr; }
    recognizer_ = createRecognizer_(&config);
    if (!recognizer_) {
#ifdef DMT_STT_PROVIDER_CUDA
#ifdef DMT_STT_ALLOW_CPU_FALLBACK
        // A CUDA-enabled SDK is required for GPU execution. If its CUDA/cuDNN
        // runtime is unavailable or GPU initialization fails, retry on CPU.
        provider = QByteArray("cpu");
        config.model_config.provider = provider.constData();
        recognizer_ = createRecognizer_(&config);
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
    stream_ = createStream_(recognizer_);
    if (!stream_) {
        destroyRecognizer_(recognizer_); recognizer_ = nullptr;
        if (error) *error = QStringLiteral("Sherpa-ONNX 오디오 스트림을 만들지 못했습니다.");
        return false;
    }
    lastText_.clear();
    return true;
}

bool SherpaOnnxStreamingStt::loadRuntime(QString *error)
{
    if (createRecognizer_ && destroyRecognizer_ && createStream_ && destroyStream_ && acceptWaveform_ && isReady_ && decode_ && getResult_ && destroyResult_ && isEndpoint_ && resetStream_) return true;
    const QString appData = qEnvironmentVariable("LOCALAPPDATA");
    const QString runtimeRoot = QDir(appData).filePath("DragonMaleTranslate/runtime/sherpa");
    QStringList candidates;
    candidates << QDir(runtimeRoot).filePath("bin/sherpa-onnx-c-api.dll")
               << QDir(runtimeRoot).filePath("sherpa-onnx-c-api.dll")
               << QDir(runtimeRoot).filePath("bin/sherpa-onnx.dll")
               << QDir(runtimeRoot).filePath("sherpa-onnx.dll");
    QString dll;
    for (const QString &candidate : candidates) if (QFileInfo::exists(candidate)) { dll = candidate; break; }
    if (dll.isEmpty()) { if (error) *error = QStringLiteral("Sherpa-ONNX 실행 파일이 없습니다. 프로그램의 첫 실행 설치를 완료한 뒤 다시 시작하세요."); return false; }
#ifdef Q_OS_WIN
    SetDllDirectoryW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(QFileInfo(dll).absolutePath()).utf16()));
#endif
    sherpaLibrary_.setFileName(dll);
    if (!sherpaLibrary_.load()) { if (error) *error = QStringLiteral("Sherpa-ONNX DLL 로드 실패: %1").arg(sherpaLibrary_.errorString()); return false; }
    createRecognizer_ = reinterpret_cast<CreateRecognizerFn>(sherpaLibrary_.resolve("SherpaOnnxCreateOnlineRecognizer"));
    destroyRecognizer_ = reinterpret_cast<DestroyRecognizerFn>(sherpaLibrary_.resolve("SherpaOnnxDestroyOnlineRecognizer"));
    createStream_ = reinterpret_cast<CreateStreamFn>(sherpaLibrary_.resolve("SherpaOnnxCreateOnlineStream"));
    destroyStream_ = reinterpret_cast<DestroyStreamFn>(sherpaLibrary_.resolve("SherpaOnnxDestroyOnlineStream"));
    acceptWaveform_ = reinterpret_cast<AcceptWaveformFn>(sherpaLibrary_.resolve("SherpaOnnxOnlineStreamAcceptWaveform"));
    isReady_ = reinterpret_cast<IsReadyFn>(sherpaLibrary_.resolve("SherpaOnnxIsOnlineStreamReady"));
    decode_ = reinterpret_cast<DecodeFn>(sherpaLibrary_.resolve("SherpaOnnxDecodeOnlineStream"));
    getResult_ = reinterpret_cast<GetResultFn>(sherpaLibrary_.resolve("SherpaOnnxGetOnlineStreamResult"));
    destroyResult_ = reinterpret_cast<DestroyResultFn>(sherpaLibrary_.resolve("SherpaOnnxDestroyOnlineRecognizerResult"));
    isEndpoint_ = reinterpret_cast<IsEndpointFn>(sherpaLibrary_.resolve("SherpaOnnxOnlineStreamIsEndpoint"));
    resetStream_ = reinterpret_cast<ResetFn>(sherpaLibrary_.resolve("SherpaOnnxOnlineStreamReset"));
    if (!createRecognizer_ || !destroyRecognizer_ || !createStream_ || !destroyStream_ || !acceptWaveform_ || !isReady_ || !decode_ || !getResult_ || !destroyResult_ || !isEndpoint_ || !resetStream_) {
        if (error) *error = QStringLiteral("Sherpa-ONNX DLL에 필요한 C API 함수가 없습니다.");
        sherpaLibrary_.unload(); return false;
    }
    return true;
}

void SherpaOnnxStreamingStt::acceptAudio(const float *samples, int count, int sampleRate)
{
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
    acceptWaveform_(stream_, 16000, input, inputCount);
    while (isReady_(recognizer_, stream_))
        decode_(recognizer_, stream_);
    const auto *result = getResult_(recognizer_, stream_);
    if (result) {
        const QString text = QString::fromUtf8(result->text ? result->text : "").trimmed();
        if (!text.isEmpty() && text != lastText_) {
            lastText_ = text;
            emit partialTextChanged(text);
        }
        destroyResult_(result);
    }
    if (isEndpoint_(recognizer_, stream_)) {
        if (!lastText_.isEmpty()) emit endpointDetected(lastText_);
        resetStream_(recognizer_, stream_);
        lastText_.clear();
    }
}

void SherpaOnnxStreamingStt::reset()
{
    if (recognizer_ && stream_ && resetStream_) resetStream_(recognizer_, stream_);
    lastText_.clear();
}

bool SherpaOnnxStreamingStt::isAvailable() const
{
    return recognizer_ != nullptr && stream_ != nullptr;
}

QString SherpaOnnxStreamingStt::activeProvider() const
{
    return activeProvider_;
}
