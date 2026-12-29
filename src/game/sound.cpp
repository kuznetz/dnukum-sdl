#include "game/sound.hpp"

#include "data/sound_tables.hpp"
#include "platform/audio.hpp"
#include "world/state.hpp"

namespace duke::game::sound {

namespace {

// Sound priority: ds:0x4FCE[id].
uint8_t priority_of(uint16_t id)
{
    return (id < duke::data::kSoundCount)
               ? duke::data::kSoundPriority[id]
               : uint8_t(0);
}

// Sound-finish synchronization: the audio thread reports by a counter that
// the sequence reached 0xFFFF — in the original this resets ds:0xD579.
void sync_finished(world::WorldState& s, platform::Audio& audio)
{
    const uint32_t fin = audio.finished_count();
    if (fin != s.spawn.sound_finished_seen) {
        s.spawn.sound_finished_seen = fin;
        s.spawn.gd579 = 0;
        s.spawn.ga8d8 = 0;
    }
}

} // namespace

void reset(world::WorldState& s)
{
    s.spawn.gd579 = 0;
    s.spawn.g530b = 0;
    s.spawn.g531b = 0;
    s.spawn.ga8d8 = 0;
    s.spawn.g0f2a = 0;
    s.spawn.sound_finished_seen = 0;
    s.sounds.clear();
}

void play(world::WorldState& s, uint16_t id, platform::Audio& audio)
{
    sync_finished(s, audio);

    // al = ds:[id + 0x4FCE]; if (al < ds:0xD579) return;
    const uint8_t prio = priority_of(id);
    if (prio < s.spawn.gd579)
        return;

    s.spawn.gd579 = prio;
    s.spawn.g530b = 1;
    s.spawn.g531b = id;
    s.spawn.ga8d8 = 1;
    s.spawn.g0f2a = 0;

    // The audio thread advances the notes itself with sample precision (sub_22EDC).
    audio.start_sound(id);
}

void drain_events(world::WorldState& s, platform::Audio& audio)
{
    sync_finished(s, audio);
    for (int i = 0; i < s.sounds.count; ++i)
        play(s, s.sounds.ids[static_cast<size_t>(i)], audio);
    s.sounds.clear();
}

} // namespace duke::game::sound
