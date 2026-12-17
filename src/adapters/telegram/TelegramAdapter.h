#pragma once
#include <QString>
#include <QByteArray>

// Adapter contract only. TDLib authentication and message transport are not yet implemented.
class TelegramAdapter {
public:
    virtual ~TelegramAdapter() = default;
    virtual bool connectUserAccount() = 0;
    virtual bool sendNativeVoiceMessage(const QString &chatId,
                                        const QByteArray &encodedVoice) = 0;
};
