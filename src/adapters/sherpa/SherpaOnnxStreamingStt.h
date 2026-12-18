#pragma once

#include <QObject>
#include <QString>
#include <memory>
#include <QLibrary>
#include "SherpaCapiMinimal.h"
#include <vector>


// One instance per audio source/language. Feed mono float PCM continuously.
// The recognizer and stream are local; no audio is sent to a cloud service.
class SherpaOnnxStreamingStt final : public QObject {
    Q_OBJECT
public:
    explicit SherpaOnnxStreamingStt(QObject *parent = nullptr);
    ~SherpaOnnxStreamingStt() override;

    bool initialize(const QString &modelDirectory, int cpuThreads, QString *error = nullptr);
    void acceptAudio(const float *samples, int count, int sampleRate);
    void reset();
    bool isAvailable() const;
    QString activeProvider() const;

signals:
    void partialTextChanged(const QString &text);
    void endpointDetected(const QString &finalText);
    void engineError(const QString &message);

private:
    using CreateRecognizerFn = const SherpaOnnxOnlineRecognizer *(*)(const SherpaOnnxOnlineRecognizerConfig *);
    using DestroyRecognizerFn = void (*)(const SherpaOnnxOnlineRecognizer *);
    using CreateStreamFn = const SherpaOnnxOnlineStream *(*)(const SherpaOnnxOnlineRecognizer *);
    using DestroyStreamFn = void (*)(const SherpaOnnxOnlineStream *);
    using AcceptWaveformFn = void (*)(const SherpaOnnxOnlineStream *, int32_t, const float *, int32_t);
    using IsReadyFn = int32_t (*)(const SherpaOnnxOnlineRecognizer *, const SherpaOnnxOnlineStream *);
    using DecodeFn = void (*)(const SherpaOnnxOnlineRecognizer *, const SherpaOnnxOnlineStream *);
    using GetResultFn = const SherpaOnnxOnlineRecognizerResult *(*)(const SherpaOnnxOnlineRecognizer *, const SherpaOnnxOnlineStream *);
    using DestroyResultFn = void (*)(const SherpaOnnxOnlineRecognizerResult *);
    using IsEndpointFn = int32_t (*)(const SherpaOnnxOnlineRecognizer *, const SherpaOnnxOnlineStream *);
    using ResetFn = void (*)(const SherpaOnnxOnlineRecognizer *, const SherpaOnnxOnlineStream *);
    QLibrary sherpaLibrary_;
    const SherpaOnnxOnlineRecognizer *recognizer_ = nullptr;
    const SherpaOnnxOnlineStream *stream_ = nullptr;
    CreateRecognizerFn createRecognizer_ = nullptr; DestroyRecognizerFn destroyRecognizer_ = nullptr;
    CreateStreamFn createStream_ = nullptr; DestroyStreamFn destroyStream_ = nullptr;
    AcceptWaveformFn acceptWaveform_ = nullptr; IsReadyFn isReady_ = nullptr; DecodeFn decode_ = nullptr;
    GetResultFn getResult_ = nullptr; DestroyResultFn destroyResult_ = nullptr;
    IsEndpointFn isEndpoint_ = nullptr; ResetFn resetStream_ = nullptr;
    bool loadRuntime(QString *error);
    QString lastText_;
    QString activeProvider_;
};
