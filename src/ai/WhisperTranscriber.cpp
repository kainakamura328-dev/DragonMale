#include "WhisperTranscriber.h"

#include <whisper.h>
#include <QFileInfo>
#include <QThread>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>

namespace {
struct WhisperModelCache {
    std::mutex mutex;
    whisper_context *context = nullptr;
    QByteArray path;
    ~WhisperModelCache() { if (context) whisper_free(context); }
};
WhisperModelCache& modelCache() { static WhisperModelCache cache; return cache; }
}

TranscriptionResult WhisperTranscriber::transcribe(const QString &modelPath,
                                                    const std::vector<float> &monoSamples,
                                                    int sourceSampleRate,
                                                    const QString &language)
{
    TranscriptionResult result;
    if (!QFileInfo::exists(modelPath)) {
        result.error = QStringLiteral("STT 모델 파일을 찾을 수 없습니다: %1").arg(modelPath);
        return result;
    }
    if (monoSamples.empty() || sourceSampleRate <= 0) {
        result.error = QStringLiteral("변환할 마이크 음성이 없습니다.");
        return result;
    }

    std::vector<float> samples;
    if (sourceSampleRate == WHISPER_SAMPLE_RATE) {
        samples = monoSamples;
    } else {
        const double ratio = static_cast<double>(sourceSampleRate) / WHISPER_SAMPLE_RATE;
        const size_t outputCount = static_cast<size_t>(std::floor(monoSamples.size() / ratio));
        samples.resize(outputCount);
        for (size_t i = 0; i < outputCount; ++i) {
            const double sourcePosition = static_cast<double>(i) * ratio;
            const size_t left = std::min(static_cast<size_t>(sourcePosition), monoSamples.size() - 1);
            const size_t right = std::min(left + 1, monoSamples.size() - 1);
            const float fraction = static_cast<float>(sourcePosition - static_cast<double>(left));
            samples[i] = monoSamples[left] + (monoSamples[right] - monoSamples[left]) * fraction;
        }
    }

    if (samples.size() < static_cast<size_t>(WHISPER_SAMPLE_RATE)) {
        result.error = QStringLiteral("음성이 너무 짧습니다. 1초 이상 말한 뒤 다시 시도하세요.");
        return result;
    }
    if (samples.size() > static_cast<size_t>(std::numeric_limits<int>::max())) {
        result.error = QStringLiteral("녹음 길이가 너무 깁니다. 짧게 나누어 변환하세요.");
        return result;
    }

    // Keep one CPU Whisper context alive between streaming chunks. Re-loading the
    // model for every 4-second segment would add substantial latency and memory churn.
    auto& cache = modelCache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    const QByteArray modelPathUtf8 = QFileInfo(modelPath).absoluteFilePath().toUtf8();
    if (!cache.context || cache.path != modelPathUtf8) {
        if (cache.context) { whisper_free(cache.context); cache.context = nullptr; }
        whisper_context_params contextParams = whisper_context_default_params();
        contextParams.use_gpu = false; // CPU-only: this PC has no discrete GPU.
        cache.context = whisper_init_from_file_with_params(modelPathUtf8.constData(), contextParams);
        cache.path = modelPathUtf8;
    }
    whisper_context *context = cache.context;
    if (!context) {
        result.error = QStringLiteral("Whisper 모델을 불러오지 못했습니다. 모델 파일이 완전히 다운로드되었는지 확인하세요.");
        return result;
    }

    whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    params.n_threads = std::max(1, std::min(4, QThread::idealThreadCount() - 1));
    params.translate = false; // Preserve the spoken language; this is transcription, not translation.
    params.no_context = true;
    params.no_timestamps = true;
    params.print_progress = false;
    params.print_realtime = false;
    params.print_timestamps = false;
    const QByteArray languageUtf8 = language.toUtf8();
    params.language = language.isEmpty() ? "auto" : languageUtf8.constData();

    const int status = whisper_full(context, params, samples.data(), static_cast<int>(samples.size()));
    if (status != 0) {
        result.error = QStringLiteral("음성 인식 처리에 실패했습니다. 다시 시도하세요.");
        return result;
    }

    QStringList segments;
    const int count = whisper_full_n_segments(context);
    for (int i = 0; i < count; ++i) {
        const char *segment = whisper_full_get_segment_text(context, i);
        if (segment)
            segments.push_back(QString::fromUtf8(segment).trimmed());
    }
    result.text = segments.join(QStringLiteral(" ")).trimmed();
    const int detectedId = whisper_full_lang_id(context);
    if (detectedId >= 0) {
        const char *detectedCode = whisper_lang_str(detectedId);
        if (detectedCode) result.detectedLanguage = QString::fromLatin1(detectedCode);
    }
    result.success = !result.text.isEmpty();
    if (!result.success)
        result.error = QStringLiteral("음성에서 인식할 수 있는 문장을 찾지 못했습니다.");

    return result;
}
