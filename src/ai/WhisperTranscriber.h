#pragma once

#include <QString>
#include <vector>

struct TranscriptionResult {
    bool success = false;
    QString text;
    QString error;
};

class WhisperTranscriber final {
public:
    static TranscriptionResult transcribe(const QString &modelPath,
                                          const std::vector<float> &monoSamples,
                                          int sourceSampleRate,
                                          const QString &language);
};
