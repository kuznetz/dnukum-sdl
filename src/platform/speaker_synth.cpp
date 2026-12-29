#include "platform/speaker_synth.hpp"

#include <cmath>

#include "data/sound_tables.hpp"

namespace duke::platform {

namespace {

inline constexpr double kSamplesPerTick = double(kSpeakerRate) / kSpeakerTickHz;

// Next word of the sound sequence (0xFFFF = end).
uint16_t note_at(uint16_t id, uint32_t index)
{
    if (id >= uint16_t(duke::data::kSoundCount))
        return 0xFFFF;
    const uint16_t len = duke::data::kSoundSeqLength[id];
    if (index >= len)
        return 0xFFFF;
    return duke::data::kSoundNotes[duke::data::kSoundSeqOffset[id] + index];
}

} // namespace

void SpeakerSynth::start(uint16_t id)
{
    id_ = id;
    active_ = true;
    index_ = 0;
    div_ = 0;
    samples_to_tick_ = 0.0;
    phase_ = 0.0;
    level_ = false;
}

void SpeakerSynth::stop()
{
    active_ = false;
    div_ = 0;
}

void SpeakerSynth::next_tick()
{
    if (!active_) {
        div_ = 0;
        return;
    }
    const uint16_t w = note_at(id_, index_);
    if (w == 0xFFFF) {
        active_ = false;
        div_ = 0;
        ++finished_count_;
        return;
    }
    div_ = w;
    ++index_;
    samples_to_tick_ += kSamplesPerTick;
}

void SpeakerSynth::render(int16_t* out, int frames)
{
    for (int i = 0; i < frames; ++i) {
        if (samples_to_tick_ <= 0.0)
            next_tick();
        samples_to_tick_ -= 1.0;

        if (div_ == 0 || !active_) {
            out[i] = 0;
            continue;
        }
        const double freq = double(kSpeakerPitHz) / double(div_);
        phase_ += freq / double(kSpeakerRate);
        if (phase_ >= 1.0) {
            phase_ -= std::floor(phase_);
            level_ = !level_;
        }
        out[i] = level_ ? 8000 : -8000;
    }
}

} // namespace duke::platform
