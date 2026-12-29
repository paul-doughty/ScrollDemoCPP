#include "audio.hpp"

#include "pt3_bridge.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

bool readFile(
    const std::filesystem::path& path,
    std::vector<std::uint8_t>& output) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }

    input.seekg(0, std::ios::end);
    const std::streamsize size = input.tellg();
    input.seekg(0, std::ios::beg);
    if (size <= 0) {
        return false;
    }

    output.resize(static_cast<std::size_t>(size));
    input.read(reinterpret_cast<char*>(output.data()), size);
    return input.good();
}

}  // namespace

AudioEngine::~AudioEngine() {
    if (context_ != nullptr) {
        pt3_destroy(context_);
        context_ = nullptr;
    }
    if (device_ != 0) {
        SDL_CloseAudioDevice(device_);
    }
}

bool AudioEngine::start(const std::filesystem::path& assetDirectory) {
    std::vector<std::uint8_t> moduleA;
    std::vector<std::uint8_t> moduleB;
    const auto music1 = assetDirectory / "Music1.pt3";
    const auto music2 = assetDirectory / "Music2.pt3";

    if (!readFile(music1, moduleA)) {
        std::cerr << "Audio disabled: unable to load " << music1 << '\n';
        return false;
    }
    if (!readFile(music2, moduleB)) {
        std::cerr << "Audio disabled: unable to load " << music2 << '\n';
        return false;
    }

    SDL_AudioSpec desired{};
    // Keep callback format fixed to signed 16-bit stereo; SDL may adjust
    // frequency/buffer size and we adapt to the obtained sample rate.
    desired.freq = 44100;
    desired.format = AUDIO_S16SYS;
    desired.channels = 2;
    desired.samples = 1024;
    desired.callback = &AudioEngine::callback;
    desired.userdata = this;

    SDL_AudioSpec obtained{};
    device_ = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained, 0);
    if (device_ == 0) {
        std::cerr << "Audio disabled: " << SDL_GetError() << '\n';
        return false;
    }

    sampleRate_ = obtained.freq;
    context_ = pt3_create(
        moduleA.data(),
        moduleA.size(),
        moduleB.data(),
        moduleB.size(),
        sampleRate_);
    if (context_ == nullptr) {
        std::cerr << "Audio disabled: PT3 player initialization failed\n";
        SDL_CloseAudioDevice(device_);
        device_ = 0;
        return false;
    }
    pt3_set_tone(context_, 0.60f, 0.92f);

    SDL_PauseAudioDevice(device_, 0);
    return true;
}

void AudioEngine::setMuted(bool muted) {
    muted_.store(muted, std::memory_order_relaxed);
}

bool AudioEngine::isMuted() const {
    return muted_.load(std::memory_order_relaxed);
}

void SDLCALL AudioEngine::callback(void* userdata, Uint8* stream, int length) {
    auto* self = static_cast<AudioEngine*>(userdata);
    SDL_memset(stream, 0, static_cast<size_t>(length));
    if (self->muted_.load(std::memory_order_relaxed) || self->context_ == nullptr) {
        return;
    }

    auto* out = reinterpret_cast<Sint16*>(stream);
    // `length` is bytes, output is interleaved stereo PCM16 frames.
    const int frameCount = length / static_cast<int>(sizeof(Sint16) * 2);
    if (!pt3_render(self->context_, out, frameCount)) {
        SDL_memset(stream, 0, static_cast<size_t>(length));
    }
}

