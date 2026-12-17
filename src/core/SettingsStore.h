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
    QString inputLanguage = "자동 감지";
    QString outputLanguage = "한국어";
    QString sttModelPath = "models/ggml-base.bin";
};

class SettingsStore {
public:
    static AppSettings load();
    static void save(const AppSettings &settings);
};
