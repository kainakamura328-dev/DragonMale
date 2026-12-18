#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QVector>
#include <vector>
#include <atomic>

// whisper.cpp CLI adapter. Each audio source owns an independent rolling-window recognizer.
class WhisperCppStt final : public QObject {
    Q_OBJECT
public:
    explicit WhisperCppStt(QObject *parent = nullptr);
    ~WhisperCppStt() override = default;
    bool initialize(const QString &modelDirectory, int cpuThreads, QString *error = nullptr);
    void acceptAudio(const float *samples, int count, int sampleRate);
    void reset();
    void cancel();
    bool isAvailable() const;
    QString activeProvider() const;
signals:
    void partialTextChanged(const QString &text);
    void endpointDetected(const QString &finalText);
    void engineError(const QString &message);
private:
    bool decodeWindow(bool finalWindow);
    bool writeWaveFile(const QString &path, const QVector<float> &samples) const;
    QString executablePath_;
    QString modelPath_;
    QString language_ = QStringLiteral("ko");
    int cpuThreads_ = 4;
    QVector<float> audio_;
    int processedUntil_ = 0;
    int silenceSamples_ = 0;
    QString lastText_;
    QString utteranceText_;
    bool busy_ = false;
    std::atomic_bool cancelRequested_{false};
};
