#pragma once
// ============================================================================
// sound.hpp — PC-speaker sound subsystem (M6).
//
// Original correspondence:
//   * sub_109B2 — play(id): sound priority from the ds:0x4FCE table; if not
//     lower than the current ds:0xD579 — start (ds:0x530B=1, ds:0x531B=id,
//     ds:0xA8D8=1); the priority is reset when the sound finishes;
//   * sub_22EDC — note advancement (144.226 Hz tick) is performed by the
//     platform::Audio thread (see platform/audio.hpp): sequences of PIT
//     divisors ds:0xCBB5 from data/sound_tables.hpp, 0 = pause, 0xFFFF = end.
//
// The priority state lives in SpawnGlobals (WorldState) — like the original
// DGROUP variables.
// ============================================================================

#include <cstdint>

namespace duke::world {
struct WorldState;
}
namespace duke::platform {
class Audio;
}

namespace duke::game::sound {

// Reset the sound subsystem (sub_22777: flags/priority; level).
void reset(world::WorldState& s);

// sub_109B2 — request a sound by id (priority check and start in the audio thread).
void play(world::WorldState& s, uint16_t id, platform::Audio& audio);

// Take the frame events from state.sounds and apply play() in order.
void drain_events(world::WorldState& s, platform::Audio& audio);

} // namespace duke::game::sound
