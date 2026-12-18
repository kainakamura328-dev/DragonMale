#pragma once
#include <QString>

struct AppSettings {
    QString quality = "Natural";
    double speed = 1.0;
    QString voice = "Male";
    QString emotion = "Context";
    bool speakerAdaptation = true;
    bool autoSpeed = true;
    bool autoSend = false;
    bool capturePcAudio = true;
    QString inputLanguage = "한국어";
    QString outputLanguage = "English";
    QString cloudflareAccountId;
    QString cloudflareApiToken;
};

class SettingsStore {
public:
    static AppSettings load();
    static void save(const AppSettings &settings);
};
