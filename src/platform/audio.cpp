#include "platform/audio.hpp"

#include <algorithm>
#include <vector>

#include "data/sound_tables.hpp"

namespace duke::platform {

Audio::Audio()
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return;

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;
    spec.freq = kSpeakerRate;

    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                        nullptr, nullptr);
    if (!stream_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return;
    }
    SDL_SetAudioStreamGetCallback(stream_, &Audio::pull_cb, this);
    SDL_ResumeAudioStreamDevice(stream_);
}

Audio::~Audio()
{
    if (stream_) {
        SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

void Audio::start_sound(uint16_t id)
{
    if (!stream_)
        return;
    requested_id_.store(id, std::memory_order_relaxed);
    requested_gen_.fetch_add(1, std::memory_order_release);
}

void Audio::stop_sound()
{
    // id outside the table -> the first word is treated as 0xFFFF (end).
    start_sound(0xFFFF);
}

void SDLCALL Audio::pull_cb(void* userdata, SDL_AudioStream* stream,
                            int additional_amount, int total_amount)
{
    (void)total_amount;
    if (userdata)
        static_cast<Audio*>(userdata)->fill(stream, additional_amount);
}

void Audio::fill(SDL_AudioStream* stream, int bytes)
{
    if (bytes <= 0)
        return;
    const int frames = bytes / int(sizeof(int16_t));
    if (frames <= 0)
        return;

    std::vector<int16_t> buf(static_cast<size_t>(frames));

    // Render in blocks of 32 samples (~0.7 ms): between blocks we check for a
    // new-sound request so a sound change does not wait for a whole device buffer.
    int done = 0;
    while (done < frames) {
        const uint32_t gen = requested_gen_.load(std::memory_order_acquire);
        if (gen != seen_gen_) {
            seen_gen_ = gen;
            const uint16_t id = requested_id_.load(std::memory_order_relaxed);
            if (id >= uint16_t(duke::data::kSoundCount))
                synth_.stop();
            else
                synth_.start(id);
        }

        const int n = std::min(32, frames - done);
        synth_.render(&buf[static_cast<size_t>(done)], n);
        done += n;
    }

    finished_count_.store(synth_.finished_count(), std::memory_order_release);
    SDL_PutAudioStreamData(stream, buf.data(), int(buf.size() * sizeof(int16_t)));
}

} // namespace duke::platform
