#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>

// Captures the Windows default render endpoint (system playback) using WASAPI loopback.
// Audio is converted to mono 16 kHz float samples before being delivered.
class WasapiLoopbackCapture final {
public:
    using AudioCallback = std::function<void(std::vector<float>)>;
    using ErrorCallback = std::function<void(const std::string&)>;

    WasapiLoopbackCapture() = default;
    ~WasapiLoopbackCapture();
    WasapiLoopbackCapture(const WasapiLoopbackCapture&) = delete;
    WasapiLoopbackCapture& operator=(const WasapiLoopbackCapture&) = delete;

    bool start(AudioCallback audioCallback, ErrorCallback errorCallback);
    void stop();
    bool isRunning() const noexcept { return running_.load(); }

private:
    void run(AudioCallback audioCallback, ErrorCallback errorCallback);
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> running_{false};
    std::thread worker_;
};
