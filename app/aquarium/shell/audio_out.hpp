#pragma once
#include "../core/aquarium_engine.hpp"
#include "../core/sim/audio.hpp"
#include <SDL.h>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace aquarium {

// Mono-friendly SDL2 ALSA audio output driven by a producer thread and lock-free ring.
// Requests mono 48 kHz float from SDL2 (matching ThinkSmart's single speaker and native
// ALSA rate), and gracefully duplicates mono to stereo if the ALSA sink requires 2 ch.
class MonoAudioOutput {
  public:
    MonoAudioOutput() = default;
    ~MonoAudioOutput() { stop(); }
    MonoAudioOutput(const MonoAudioOutput &) = delete;
    MonoAudioOutput &operator=(const MonoAudioOutput &) = delete;

    bool start(uint32_t seed, AquariumEngine &engine, std::string *errorOut = nullptr);
    void sync(AquariumEngine &engine);
    void stop();
    bool active() const { return deviceId_ != 0; }
    int sampleRate() const { return rateHz_; }
    int channels() const { return channels_; }

  private:
    static void callback(void *userdata, Uint8 *stream, int len);
    void producerLoop();

    static constexpr size_t kChunkFrames = 256;
    SDL_AudioDeviceID deviceId_ = 0;
    int rateHz_ = 48000;
    int channels_ = 1;
    size_t targetFrames_ = 4096;
    std::unique_ptr<tank::SoundscapeEngine> synth_;
    std::vector<float> ring_;
    size_t ringCap_ = 0;
    size_t ringMask_ = 0;
    alignas(64) std::atomic<size_t> writePos_{0};
    alignas(64) std::atomic<size_t> readPos_{0};
    std::atomic<bool> stopping_{false};
    std::mutex stopMutex_;
    std::condition_variable stopCv_;
    std::thread producer_;
    bool fadeIn_ = false;
};

} // namespace aquarium
