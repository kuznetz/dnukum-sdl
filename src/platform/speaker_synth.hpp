#pragma once
// ============================================================================
// speaker_synth.hpp - PC-speaker: note scheduler + square wave synthesis (M6).
//
// SDL-independent part: corresponds to sub_22EDC (the 144.226 Hz tick reads
// the PIT divisor from the sequence at ds:0xCBB5) and square wave generation.
// Used by platform::Audio (callback) and headless tests.
//
// Timing: for each 144.226 Hz tick - KAudioRate / kNoteTickHz samples
// (~305.78 at 44100 Hz). Word 0 = silence for one tick, 0xFFFF = end of sound.
// ============================================================================

#include <cstdint>

namespace duke::platform {

inline constexpr uint32_t kSpeakerPitHz = 1193182;
inline constexpr double kSpeakerTickHz = 1193182.0 / 8273.0; // ~ 144.226 Hz
inline constexpr int kSpeakerRate = 44100;

class SpeakerSynth {
public:
    // Start a sound by id: note index = 0, active.
    void start(uint16_t id);

    // Stop the sound (silence).
    void stop();

    // Generate frames of S16 mono samples (44.1 kHz) into out.
    void render(int16_t* out, int frames);

    bool active() const { return active_; }
    uint32_t index() const { return index_; }
    uint16_t divisor() const { return div_; }

    // Counter of finished sequences (reached 0xFFFF).
    uint32_t finished_count() const { return finished_count_; }

private:
    uint16_t id_ = 0;
    bool active_ = false;
    uint32_t index_ = 0;
    uint16_t div_ = 0; // current PIT divisor (0 = silence)
    double samples_to_tick_ = 0.0;
    double phase_ = 0.0;
    bool level_ = false;
    uint32_t finished_count_ = 0;

    void next_tick();
};

} // namespace duke::platform
