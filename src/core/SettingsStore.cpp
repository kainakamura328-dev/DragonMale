#include "SettingsStore.h"
#include <QSettings>
#include <QByteArray>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#endif

namespace {
QString protectToken(const QString& token)
{
#ifdef _WIN32
    const QByteArray plain = token.toUtf8();
    DATA_BLOB input{static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.constData()))};
    DATA_BLOB output{};
    if (plain.isEmpty()) return {};
    if (!CryptProtectData(&input, L"DragonMale Translate API Token", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) return {};
    const QByteArray encrypted(reinterpret_cast<const char*>(output.pbData), static_cast<qsizetype>(output.cbData));
    LocalFree(output.pbData);
    return QString::fromLatin1(encrypted.toBase64());
#else
    return QString::fromLatin1(token.toUtf8().toBase64());
#endif
}
QString unprotectToken(const QString& encoded)
{
    const QByteArray encrypted = QByteArray::fromBase64(encoded.toLatin1());
    if (encrypted.isEmpty()) return {};
#ifdef _WIN32
    DATA_BLOB input{static_cast<DWORD>(encrypted.size()), reinterpret_cast<BYTE*>(const_cast<char*>(encrypted.constData()))};
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) return {};
    const QString token = QString::fromUtf8(reinterpret_cast<const char*>(output.pbData), static_cast<qsizetype>(output.cbData));
    LocalFree(output.pbData);
    return token;
#else
    return QString::fromUtf8(encrypted);
#endif
}
}


AppSettings SettingsStore::load()
{
    QSettings s("DragonMale", "DragonMale Translate");
    AppSettings v;
    v.quality = s.value("voice/quality", v.quality).toString();
    v.speed = s.value("voice/speed", v.speed).toDouble();
    v.voice = s.value("voice/voice", v.voice).toString();
    v.emotion = s.value("voice/emotion", v.emotion).toString();
    v.speakerAdaptation = s.value("voice/speakerAdaptation", v.speakerAdaptation).toBool();
    v.autoSpeed = s.value("voice/autoSpeed", v.autoSpeed).toBool();
    v.autoSend = s.value("privacy/autoSend", v.autoSend).toBool();
    v.capturePcAudio = s.value("audio/capturePcAudio", v.capturePcAudio).toBool();
    v.inputLanguage = s.value("language/input", v.inputLanguage).toString();
    v.outputLanguage = s.value("language/output", v.outputLanguage).toString();
    v.cloudflareAccountId = s.value("cloudflare/accountId", v.cloudflareAccountId).toString();
    v.cloudflareApiToken = unprotectToken(s.value("cloudflare/apiToken").toString());
    return v;
}

void SettingsStore::save(const AppSettings &v)
{
    QSettings s("DragonMale", "DragonMale Translate");
    s.setValue("voice/quality", v.quality);
    s.setValue("voice/speed", v.speed);
    s.setValue("voice/voice", v.voice);
    s.setValue("voice/emotion", v.emotion);
    s.setValue("voice/speakerAdaptation", v.speakerAdaptation);
    s.setValue("voice/autoSpeed", v.autoSpeed);
    s.setValue("privacy/autoSend", v.autoSend);
    s.setValue("audio/capturePcAudio", v.capturePcAudio);
    s.setValue("language/input", v.inputLanguage);
    s.setValue("language/output", v.outputLanguage);
    s.setValue("cloudflare/accountId", v.cloudflareAccountId);
    s.setValue("cloudflare/apiToken", protectToken(v.cloudflareApiToken));
    s.sync();
}
