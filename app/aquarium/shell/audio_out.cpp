#include "audio_out.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>

namespace aquarium {

void MonoAudioOutput::callback(void *userdata, Uint8 *stream, int len) {
    if (len <= 0)
        return;
    auto *self = static_cast<MonoAudioOutput *>(userdata);
    auto *out = reinterpret_cast<float *>(stream);
    if (!self || self->channels_ <= 0 || self->ringCap_ == 0) {
        std::memset(stream, 0, size_t(len));
        return;
    }
    const size_t ch = size_t(self->channels_);
    const size_t frames = size_t(len) / (ch * sizeof(float));
    if (frames == 0) {
        std::memset(stream, 0, size_t(len));
        return;
    }

    const size_t r = self->readPos_.load(std::memory_order_relaxed);
    const size_t w = self->writePos_.load(std::memory_order_acquire);
    const size_t avail = w - r;
    const size_t got = std::min(frames, avail);

    for (size_t i = 0; i < got; ++i) {
        float s = self->ring_[(r + i) & self->ringMask_];
        if (self->fadeIn_ && i < 32)
            s *= float(i + 1) / 32.f;
        if (got < frames && i + 32 >= got) {
            size_t tail = got - 1 - i;
            s *= float(tail) / 32.f;
        }
        if (ch == 1) {
            out[i] = s;
        } else {
            for (size_t c = 0; c < ch; ++c)
                out[i * ch + c] = s;
        }
    }
    if (got > 0)
        self->fadeIn_ = false;
    if (got < frames) {
        self->fadeIn_ = true;
        std::memset(out + got * ch, 0, (frames - got) * ch * sizeof(float));
    }
    self->readPos_.store(r + got, std::memory_order_release);
}

void MonoAudioOutput::producerLoop() {
    tank::ScopedFlushDenormals flushDenormals;
    std::array<float, kChunkFrames * 2> stereoScratch{};
    while (!stopping_.load(std::memory_order_relaxed)) {
        const size_t w = writePos_.load(std::memory_order_relaxed);
        const size_t r = readPos_.load(std::memory_order_acquire);
        const size_t queued = w - r;
        const size_t freeSpace = ringCap_ - queued;
        if (queued < targetFrames_ && freeSpace >= kChunkFrames) {
            synth_->render(stereoScratch.data(), kChunkFrames);
            for (size_t i = 0; i < kChunkFrames; ++i) {
                float mono = 0.5f * (stereoScratch[i * 2] + stereoScratch[i * 2 + 1]);
                if (!std::isfinite(mono))
                    mono = 0.f;
                ring_[(w + i) & ringMask_] = mono;
            }
            writePos_.store(w + kChunkFrames, std::memory_order_release);
            continue;
        }
        std::unique_lock lock(stopMutex_);
        stopCv_.wait_for(lock, std::chrono::milliseconds(6),
                         [&] { return stopping_.load(std::memory_order_relaxed); });
    }
}

bool MonoAudioOutput::start(uint32_t seed, AquariumEngine &engine, std::string *errorOut) {
    stop();
    if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        if (errorOut)
            *errorOut = SDL_GetError();
        return false;
    }

    SDL_AudioSpec desired{}, obtained{};
    desired.freq = 48000;
    desired.format = AUDIO_F32SYS;
    desired.channels = 1; // Mono by default for single-speaker ThinkSmart View
    desired.samples = 2048;
    desired.callback = &MonoAudioOutput::callback;
    desired.userdata = this;

    deviceId_ = SDL_OpenAudioDevice(
        nullptr, 0, &desired, &obtained,
        SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_CHANNELS_CHANGE | SDL_AUDIO_ALLOW_SAMPLES_CHANGE);
    if (deviceId_ == 0) {
        if (errorOut)
            *errorOut = SDL_GetError();
        return false;
    }

    rateHz_ = obtained.freq > 0 ? obtained.freq : 48000;
    channels_ = obtained.channels > 0 ? obtained.channels : 1;
    const size_t deviceFrames = obtained.samples > 0 ? size_t(obtained.samples) : size_t(2048);
    const size_t target100ms = size_t(std::ceil(double(rateHz_) * 0.100));
    targetFrames_ = std::max(target100ms, deviceFrames * 2);

    ringCap_ = 64;
    while (ringCap_ < targetFrames_ + kChunkFrames * 2)
        ringCap_ <<= 1;
    ringMask_ = ringCap_ - 1;
    ring_.assign(ringCap_, 0.f);
    writePos_.store(0, std::memory_order_relaxed);
    readPos_.store(0, std::memory_order_relaxed);
    fadeIn_ = false;
    stopping_.store(false, std::memory_order_relaxed);

    synth_ = std::make_unique<tank::SoundscapeEngine>(float(rateHz_), seed);
    engine.syncAudio(*synth_);

    // Pre-fill ring buffer so playback begins smoothly without startup underrun.
    std::array<float, kChunkFrames * 2> stereoScratch{};
    while (writePos_.load(std::memory_order_relaxed) < targetFrames_) {
        synth_->render(stereoScratch.data(), kChunkFrames);
        size_t w = writePos_.load(std::memory_order_relaxed);
        for (size_t i = 0; i < kChunkFrames; ++i)
            ring_[(w + i) & ringMask_] = 0.5f * (stereoScratch[i * 2] + stereoScratch[i * 2 + 1]);
        writePos_.store(w + kChunkFrames, std::memory_order_release);
    }

    producer_ = std::thread(&MonoAudioOutput::producerLoop, this);
    SDL_PauseAudioDevice(deviceId_, 0);
    return true;
}

void MonoAudioOutput::sync(AquariumEngine &engine) {
    if (synth_)
        engine.syncAudio(*synth_);
}

void MonoAudioOutput::stop() {
    if (deviceId_ != 0) {
        SDL_CloseAudioDevice(deviceId_);
        deviceId_ = 0;
    }
    if (producer_.joinable()) {
        {
            std::lock_guard lock(stopMutex_);
            stopping_.store(true, std::memory_order_relaxed);
        }
        stopCv_.notify_one();
        producer_.join();
    }
    stopping_.store(false, std::memory_order_relaxed);
    ring_.clear();
    ringCap_ = 0;
    ringMask_ = 0;
    synth_.reset();
}

} // namespace aquarium
