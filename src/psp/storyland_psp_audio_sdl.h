#pragma once

#include "storyland_psp_audio.h"

#include <SDL.h>
#include <cstdint>
#include <cstring>
#include <string>

// SDL owns the callback thread. close() joins it before the guest mixer may be
// destroyed. The application must keep the mixer alive while the device is open.
class StorylandPspAudioSdl {
public:
    StorylandPspAudioSdl() = default;
    StorylandPspAudioSdl(const StorylandPspAudioSdl&) = delete;
    StorylandPspAudioSdl& operator=(const StorylandPspAudioSdl&) = delete;
    ~StorylandPspAudioSdl() { close(); }

    bool open(StorylandPspAudio& mixer, std::string& error, bool startPaused = false) {
        if (device_) {
            if (mixer_ != &mixer) { error = "PSP audio device belongs to another mixer."; return false; }
            error.clear(); return true;
        }
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            error = std::string("Unable to initialize SDL audio: ") + SDL_GetError(); return false;
        }
        initialized_ = true;
        SDL_AudioSpec desired{};
        desired.freq = static_cast<int>(StorylandPspAudio::SampleRate);
        desired.format = AUDIO_S16SYS;
        desired.channels = 2;
        desired.samples = 512;
        desired.callback = callback;
        desired.userdata = this;
        SDL_AudioSpec obtained{};
        mixer_ = &mixer;
        device_ = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained, 0);
        if (!device_) {
            error = std::string("Unable to open SDL audio output: ") + SDL_GetError();
            mixer_ = nullptr;
            SDL_QuitSubSystem(SDL_INIT_AUDIO); initialized_ = false;
            return false;
        }
        if (obtained.freq != desired.freq || obtained.format != desired.format || obtained.channels != 2) {
            error = "SDL audio output did not provide the requested PSP PCM format.";
            SDL_CloseAudioDevice(device_); device_ = 0; mixer_ = nullptr;
            SDL_QuitSubSystem(SDL_INIT_AUDIO); initialized_ = false;
            return false;
        }
        mixer_->setHostReady(true);
        SDL_PauseAudioDevice(device_, startPaused ? 1 : 0);
        error.clear();
        return true;
    }

    void pause(bool paused) {
        if (device_) SDL_PauseAudioDevice(device_, paused ? 1 : 0);
    }

    void close() {
        if (device_) {
            SDL_PauseAudioDevice(device_, 1);
            SDL_CloseAudioDevice(device_);
            device_ = 0;
        }
        if (mixer_) mixer_->setHostReady(false);
        mixer_ = nullptr;
        if (initialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
        initialized_ = false;
    }

    bool isOpen() const { return device_ != 0; }

private:
    static void SDLCALL callback(void* userdata, Uint8* stream, int bytes) {
        auto* self = static_cast<StorylandPspAudioSdl*>(userdata);
        if (!stream || bytes <= 0) return;
        std::memset(stream, 0, static_cast<std::size_t>(bytes));
        if (!self || !self->mixer_) return;
        const auto frames = static_cast<std::size_t>(bytes) / (2u * sizeof(std::int16_t));
        self->mixer_->mix(reinterpret_cast<std::int16_t*>(stream), frames);
    }

    SDL_AudioDeviceID device_ = 0;
    bool initialized_ = false;
    StorylandPspAudio* mixer_ = nullptr;
};
