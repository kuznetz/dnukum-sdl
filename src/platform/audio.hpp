#pragma once
// ============================================================================
// audio.hpp - PC-speaker (M6): SDL3 stream + note scheduler SpeakerSynth.
//
// The game thread only starts a sound (start_sound) and learns about its
// completion (finished_count). Notes (tick 144.226 Hz) and the square wave are
// generated right in the audio-callback with sample accuracy, so the sound rate
// does not depend on the frame pacing. If the audio device is unavailable, the
// class works as a no-op.
// ============================================================================

#include <atomic>
#include <cstdint>

#include <SDL3/SDL.h>

#include "platform/speaker_synth.hpp"

namespace duke::platform {

class Audio {
public:
    Audio();
    ~Audio();

    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // Start a sound by id (thread-safe): the note is reset to 0, playback
    // begins with the nearest 32-sample block (<= ~0.7 ms).
    void start_sound(uint16_t id);

    // Stop the current sound (silence; e.g. reset on level load).
    void stop_sound();

    // How many sounds have finished (counter for resetting priority sub_109B2).
    uint32_t finished_count() const
    {
        return finished_count_.load(std::memory_order_acquire);
    }

    bool available() const { return stream_ != nullptr; }

private:
    static void SDLCALL pull_cb(void* userdata, SDL_AudioStream* stream,
                                int additional_amount, int total_amount);
    void fill(SDL_AudioStream* stream, int bytes);

    SDL_AudioStream* stream_ = nullptr;

    // Game thread -> audio: request of a new sound.
    std::atomic<uint32_t> requested_gen_{0};
    std::atomic<uint16_t> requested_id_{0};
    // Audio -> game: sound completion (0xFFFF in the sequence).
    std::atomic<uint32_t> finished_count_{0};

    // State owned only by the audio-callback:
    uint32_t seen_gen_ = 0;
    SpeakerSynth synth_;
};

} // namespace duke::platform
