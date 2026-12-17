#pragma once
#include <QByteArray>
#include <QObject>

class AudioEngine : public QObject {
    Q_OBJECT
public:
    explicit AudioEngine(QObject *parent = nullptr) : QObject(parent) {}
    virtual bool startCapture() = 0;
    virtual void stopCapture() = 0;
    virtual bool playAudio(const QByteArray &encodedAudio) = 0;

signals:
    void audioChunkReady(const QByteArray &chunk);
    void audioError(const QString &message);
};
