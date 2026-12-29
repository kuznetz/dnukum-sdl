#pragma once
// ============================================================================
// save.hpp — M10: save/load game state (saved?.dn1).
//
// Original:
//   sub_10ac1(slot_char)   writing state to the "saved<slot>.dn1" file
//                          (string ds:0x0722 "saved .dn1", slot character —
//                          position 5; format — a stream of Turbo-C
//                          strings/words);
//   sub_22a7d(slot_char)   reading the slot file (sub_1efc5 when ds:0x03A3);
//   sub_10a96 / sub_10cc1  slot number selection (scan codes 0x02..0x0a ->
//                          characters '1'..'9', note: '0x2f' = '0'-1);
//   sub_10ac1(0x54)        temporary slot 'T' ("savedT.dn1") — the "last
//                          main hallway": written at session start (sub_205f5)
//                          and when entering a hallway level
//                          (sub_1f664 loc_20084); Game Over / Restart Level
//                          are restored from it.
//
// In the remake: the file format is custom, versioned, with an
// episode/level tag; the save/restore logic repeats the original: it saves
// the player/camera/score/health/flags state (per sub_10ac1/sub_22a7d) +
// the level map and entity tables, so that the round-trip restores
// WorldState completely. Files are named the same: saved1..saved9, savedT
// with the episode suffix (.dn1/.dn2/.dn3).
// ============================================================================

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "loaders/resource_dir.hpp"
#include "loaders/sprite_loader.hpp"
#include "world/state.hpp"

namespace duke::game::save {

// sub_10ac1(0x54): temporary slot for the "last main hallway".
inline constexpr char kSlotTemp = 'T';

// Save file format version (in the header).
inline constexpr uint32_t kFormatVersion = 1;

// "saved .dn1" (ds:0x0722 / ds:0x37c9), slot character at position 5:
// slot_file_name('1', ".dn1") -> "saved1.dn1", ('T') -> "savedT.dn1".
std::string slot_file_name(char slot, std::string_view suffix);

// sub_10cc1/sub_10a96: digit scan code 1..9 (0x02..0x0a) -> slot character
// ('1'..'9', as scan + 0x2f in the original). false = not a digit.
bool slot_from_scancode(uint8_t sc, char& slot);

// Serializing WorldState into a buffer (versioned LE format):
//   "DKSV", version, episode, level_number, level_stage,
//   player/camera/timers/score/flags, SpawnGlobals, level map,
//   entity tables (base/stride/count/bytes).
std::vector<uint8_t> serialize(const world::WorldState& s, int episode);

// Parsing the buffer; checks magic/version/episode. out = the restored
// state (without demo buffers and frame queues).
bool deserialize(const std::vector<uint8_t>& data, int episode, world::WorldState& out);

// Write/read a slot in directory dir ("saved<slot><suffix>").
bool write_slot(const std::filesystem::path& dir, char slot, std::string_view suffix,
                const world::WorldState& s, int episode);
bool read_slot(const std::filesystem::path& dir, char slot, std::string_view suffix,
               int episode, world::WorldState& out);

// sub_1efc5 -> sub_22a7d: reading a slot and full state restoration
// (map/tables/player/score/flags) + loading the backdrops of the saved
// level (for the renderer tile bank). The MY_DEMO/USERDEMO demo buffers
// remain from the current session (sub_1e97d does not re-read them);
// record/playback modes are reset (sub_20685: ds:0x0098 = 0, ds:0xC683 = 0).
// When hint mode is off (ds:0x0B46 = 0) the 12 hint flags are cleared
// (sub_22a7d).
bool restore_slot(const loaders::ResourceDir& res, char slot, int episode,
                  world::WorldState& state,
                  std::array<loaders::SpriteSet, 2>& backdrops);

} // namespace duke::game::save
