#include "SettingsStore.h"
#include <QSettings>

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
    v.sttModelPath = s.value("stt/modelPath", v.sttModelPath).toString();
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
    s.setValue("stt/modelPath", v.sttModelPath);
    s.sync();
}
