#pragma once

#include <QObject>
#include <QString>
#include <memory>
#include <vector>

#ifdef DMT_WITH_SHERPA_ONNX
#include <sherpa-onnx/c-api/c-api.h>
#endif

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
#ifdef DMT_WITH_SHERPA_ONNX
    const SherpaOnnxOnlineRecognizer *recognizer_ = nullptr;
    const SherpaOnnxOnlineStream *stream_ = nullptr;
#endif
    QString lastText_;
    QString activeProvider_;
};
