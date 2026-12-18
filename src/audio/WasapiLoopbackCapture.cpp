#include "WasapiLoopbackCapture.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <utility>

using Microsoft::WRL::ComPtr;

namespace {

float decodeSample(const BYTE* p, const WAVEFORMATEX* format)
{
    const bool isFloat = format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
        (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
         IsEqualGUID(reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format)->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT));
    if (isFloat && format->wBitsPerSample == 32) {
        float value = 0.0f; std::memcpy(&value, p, sizeof(value));
        return std::clamp(value, -1.0f, 1.0f);
    }
    if (format->wBitsPerSample == 16) {
        int16_t value = 0; std::memcpy(&value, p, sizeof(value));
        return static_cast<float>(value) / 32768.0f;
    }
    if (format->wBitsPerSample == 24) {
        int32_t value = (static_cast<int32_t>(p[2]) << 16) | (static_cast<int32_t>(p[1]) << 8) | p[0];
        if (value & 0x800000) value |= ~0xFFFFFF;
        return static_cast<float>(value) / 8388608.0f;
    }
    if (format->wBitsPerSample == 32) {
        int32_t value = 0; std::memcpy(&value, p, sizeof(value));
        return static_cast<float>(static_cast<double>(value) / 2147483648.0);
    }
    return 0.0f;
}

std::vector<float> toMono16k(const BYTE* data, UINT frames, const WAVEFORMATEX* format)
{
    std::vector<float> mono;
    if (!data || !format || format->nChannels == 0 || format->nSamplesPerSec == 0) return mono;
    const unsigned bytesPerSample = format->wBitsPerSample / 8;
    if (bytesPerSample == 0) return mono;
    mono.reserve(frames);
    const unsigned frameBytes = format->nBlockAlign;
    for (UINT frame = 0; frame < frames; ++frame) {
        double sum = 0.0;
        for (WORD channel = 0; channel < format->nChannels; ++channel)
            sum += decodeSample(data + static_cast<size_t>(frame) * frameBytes + channel * bytesPerSample, format);
        mono.push_back(static_cast<float>(sum / format->nChannels));
    }
    if (format->nSamplesPerSec == 16000) return mono;
    const double ratio = static_cast<double>(format->nSamplesPerSec) / 16000.0;
    const size_t outCount = static_cast<size_t>(static_cast<double>(mono.size()) / ratio);
    std::vector<float> output; output.reserve(outCount + 1);
    for (size_t i = 0; i < outCount; ++i) {
        const double pos = static_cast<double>(i) * ratio;
        const size_t left = std::min(static_cast<size_t>(pos), mono.size() - 1);
        const size_t right = std::min(left + 1, mono.size() - 1);
        const float frac = static_cast<float>(pos - static_cast<double>(left));
        output.push_back(mono[left] + (mono[right] - mono[left]) * frac);
    }
    return output;
}

std::string hrError(HRESULT hr, const char* action)
{
    char buffer[32]{}; std::snprintf(buffer, sizeof(buffer), "0x%08X", static_cast<unsigned>(hr));
    return std::string(action) + " (HRESULT " + buffer + ")";
}
}
#endif

WasapiLoopbackCapture::~WasapiLoopbackCapture() { stop(); }

bool WasapiLoopbackCapture::start(AudioCallback audioCallback, ErrorCallback errorCallback)
{
#ifdef _WIN32
    if (running_.load() || worker_.joinable()) return false;
    stopRequested_.store(false);
    worker_ = std::thread(&WasapiLoopbackCapture::run, this, std::move(audioCallback), std::move(errorCallback));
    return true;
#else
    (void)audioCallback; (void)errorCallback;
    return false;
#endif
}

void WasapiLoopbackCapture::stop()
{
    stopRequested_.store(true);
    if (worker_.joinable()) worker_.join();
    running_.store(false);
}

void WasapiLoopbackCapture::run(AudioCallback audioCallback, ErrorCallback errorCallback)
{
#ifdef _WIN32
    auto report = [&](const std::string& message) { if (errorCallback) errorCallback(message); };
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool uninitialize = SUCCEEDED(init);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) { report(hrError(init, "COM 초기화 실패")); return; }

    ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (FAILED(hr)) { report(hrError(hr, "오디오 장치 관리자 생성 실패")); if (uninitialize) CoUninitialize(); return; }
    ComPtr<IMMDevice> device;
    hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    if (FAILED(hr)) { report(hrError(hr, "기본 출력 장치를 찾지 못했습니다")); if (uninitialize) CoUninitialize(); return; }
    ComPtr<IAudioClient> client;
    hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf()));
    if (FAILED(hr)) { report(hrError(hr, "WASAPI 오디오 클라이언트 생성 실패")); if (uninitialize) CoUninitialize(); return; }
    WAVEFORMATEX* mixFormat = nullptr;
    hr = client->GetMixFormat(&mixFormat);
    if (FAILED(hr) || !mixFormat) { report(hrError(hr, "출력 오디오 형식 확인 실패")); if (uninitialize) CoUninitialize(); return; }
    constexpr REFERENCE_TIME bufferDuration = 1000000; // 100 ms
    hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, bufferDuration, 0, mixFormat, nullptr);
    if (FAILED(hr)) { CoTaskMemFree(mixFormat); report(hrError(hr, "시스템 오디오 Loopback 초기화 실패")); if (uninitialize) CoUninitialize(); return; }
    ComPtr<IAudioCaptureClient> capture;
    hr = client->GetService(IID_PPV_ARGS(&capture));
    if (FAILED(hr)) { CoTaskMemFree(mixFormat); report(hrError(hr, "Loopback 캡처 서비스 연결 실패")); if (uninitialize) CoUninitialize(); return; }
    hr = client->Start();
    if (FAILED(hr)) { CoTaskMemFree(mixFormat); report(hrError(hr, "시스템 오디오 캡처 시작 실패")); if (uninitialize) CoUninitialize(); return; }
    running_.store(true);
    while (!stopRequested_.load()) {
        UINT32 packetFrames = 0;
        hr = capture->GetNextPacketSize(&packetFrames);
        if (FAILED(hr)) { report(hrError(hr, "시스템 오디오 패킷 읽기 실패")); break; }
        while (packetFrames > 0 && !stopRequested_.load()) {
            BYTE* buffer = nullptr; UINT32 frames = 0; DWORD flags = 0;
            hr = capture->GetBuffer(&buffer, &frames, &flags, nullptr, nullptr);
            if (FAILED(hr)) { report(hrError(hr, "시스템 오디오 버퍼 읽기 실패")); packetFrames = 0; break; }
            if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0) {
                const size_t silenceCount = static_cast<size_t>(frames) * 16000 / mixFormat->nSamplesPerSec;
                if (silenceCount > 0 && audioCallback) audioCallback(std::vector<float>(silenceCount, 0.0f));
            } else if (buffer && frames > 0) {
                auto samples = toMono16k(buffer, frames, mixFormat);
                if (!samples.empty() && audioCallback) audioCallback(std::move(samples));
            }
            capture->ReleaseBuffer(frames);
            hr = capture->GetNextPacketSize(&packetFrames);
            if (FAILED(hr)) { report(hrError(hr, "시스템 오디오 패킷 상태 확인 실패")); packetFrames = 0; break; }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    client->Stop();
    running_.store(false);
    CoTaskMemFree(mixFormat);
    if (uninitialize) CoUninitialize();
#else
    (void)audioCallback; (void)errorCallback;
#endif
}
