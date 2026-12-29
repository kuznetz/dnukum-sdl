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
// In the remake: the file format is custom, versioned (v2, "DKSV"), with an
// episode/level/stage tag; the save/restore logic repeats the original: it
// saves the player/camera/score/health/flags state (per sub_10ac1/sub_22a7d)
// + the level map and entity tables, so that the round-trip restores
// WorldState completely. Files are named the same: saved1..saved9, savedT
// with the episode suffix (.dn1/.dn2/.dn3), the suffix is derived from the
// episode number stored in the save.
//
// v2 (docs/plans/ingame-saves.md):
//   - the episode is a first-class field: it is written to the header, it
//     selects the slot file suffix and it is returned by the reader (it is no
//     longer a filter compared with the session episode);
//   - SaveKind: the hallway snapshot (the original semantics) or a mid-level
//     snapshot (the remake feature: saving anywhere in a level);
//   - the header carries the size of the raw SpawnGlobals block and a CRC32
//     of the body.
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

// Save file format version (in the header): v2 — the episode and the snapshot
// kind in the header, the SpawnGlobals size and the body CRC32.
inline constexpr uint32_t kFormatVersion = 2;

// The kind of the snapshot (the v2 header):
//   Hallway - the original semantics: the session/last main hallway snapshot
//             (savedT.dn1, a manual save in a hallway);
//   MidLevel - a mid-level snapshot (a remake feature: the state in the middle
//             of a main level, with the map/tables as they are at that moment).
enum class SaveKind : uint8_t {
    Hallway = 0,
    MidLevel = 1,
};

// The parsed save file header (v2).
struct SaveHeader {
    uint32_t version = kFormatVersion;
    loaders::Episode episode = loaders::Episode::One; // 1..3 (DN1/DN2/DN3)
    int level = 0;                                    // 1..12
    int stage = 0;                                    // 0..0x14 (ds:0x02FA)
    SaveKind kind = SaveKind::Hallway;
};

// "saved .dn1" (ds:0x0722 / ds:0x37c9), slot character at position 5:
// slot_file_name('1', ".dn1") -> "saved1.dn1", ('T') -> "savedT.dn1".
std::string slot_file_name(char slot, std::string_view suffix);
// v2: the slot file name from the episode ("saved1.dn1" .. "savedT.dn3").
std::string slot_file_name(char slot, loaders::Episode ep);

// sub_10cc1/sub_10a96: digit scan code 1..9 (0x02..0x0a) -> slot character
// ('1'..'9', as scan + 0x2f in the original). false = not a digit.
bool slot_from_scancode(uint8_t sc, char& slot);

// Serializing WorldState into a buffer (versioned LE format, v2):
//   "DKSV", version, episode, kind, level, stage, SpawnGlobals size, body
//   size, CRC32 of the body; the body: player/camera/timers/score/flags,
//   SpawnGlobals, level map, entity tables (base/stride/count/bytes).
std::vector<uint8_t> serialize(const world::WorldState& s, loaders::Episode ep,
                               SaveKind kind = SaveKind::MidLevel);

// Parsing the buffer: checks magic/version/episode/level/stage/kind, the
// SpawnGlobals size and the CRC32. header = the file header (the episode is
// an output here), out = the restored state (without demo buffers and frame
// queues; sound_finished_seen is zeroed).
bool deserialize(const std::vector<uint8_t>& data, SaveHeader& header,
                 world::WorldState& out);

// Reading only the header (episode/level/stage/kind) without the state.
bool read_header(const std::filesystem::path& path, SaveHeader& header);

// Write/read a slot in directory dir ("saved<slot><suffix of ep>").
bool write_slot(const std::filesystem::path& dir, char slot, loaders::Episode ep,
                const world::WorldState& s, SaveKind kind = SaveKind::MidLevel);
bool read_slot(const std::filesystem::path& dir, char slot, loaders::Episode ep,
               SaveHeader& header, world::WorldState& out);

// sub_1efc5 -> sub_22a7d: reading a slot and full state restoration
// (map/tables/player/score/flags) + loading the backdrops of the saved
// level (for the renderer tile bank). The slot is looked up with the suffix
// of the episode of the resource directory (res.episode()); the episode
// stored in the file must match it (header.episode). The MY_DEMO/USERDEMO
// demo buffers remain from the current session (sub_1e97d does not re-read
// them); record/playback modes are reset (sub_20685: ds:0x0098 = 0,
// ds:0xC683 = 0). When hint mode is off (ds:0x0B46 = 0) the 12 hint flags
// are cleared (sub_22a7d).
bool restore_slot(const loaders::ResourceDir& res, char slot,
                  world::WorldState& state,
                  std::array<loaders::SpriteSet, 2>& backdrops,
                  SaveHeader& header);

} // namespace duke::game::save
