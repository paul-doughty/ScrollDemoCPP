#pragma once

#include <SDL.h>

#include <atomic>
#include <cstdint>
#include <filesystem>

struct Pt3Context;

/**
 * SDL audio front-end that streams two PT3 modules mixed together.
 */
class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    /**
     * Loads PT3 files from assets and starts SDL audio playback.
     * @return true when audio was initialized and callback is active.
     */
    bool start(const std::filesystem::path& assetDirectory);

    /**
     * Mutes or unmutes callback output without stopping playback state.
     */
    void setMuted(bool muted);

    /**
     * @return current software mute state.
     */
    bool isMuted() const;

private:
    /**
     * SDL callback that fills interleaved stereo PCM16 frames.
     */
    static void SDLCALL callback(void* userdata, Uint8* stream, int length);

    SDL_AudioDeviceID device_ = 0;
    std::atomic<bool> muted_{false};
    Pt3Context* context_ = nullptr;
    int sampleRate_ = 44100;
};

