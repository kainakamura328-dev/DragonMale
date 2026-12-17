#pragma once
#include <QString>
#include <QByteArray>
#include <QVector>

struct AiResult {
    bool success = false;
    QString text;
    QString error;
    double confidence = 0.0;
};

class IAiProvider {
public:
    virtual ~IAiProvider() = default;
    virtual QString providerName() const = 0;
    virtual bool isFreeTier() const = 0;
    virtual AiResult transcribe(const QByteArray &audio) = 0;
    virtual AiResult translate(const QString &text,
                               const QString &sourceLanguage,
                               const QString &targetLanguage) = 0;
    virtual QByteArray synthesize(const QString &text,
                                  const QString &voiceProfileId,
                                  double referenceSpeed) = 0;
};

// Implementations must never silently switch to a paid endpoint.
