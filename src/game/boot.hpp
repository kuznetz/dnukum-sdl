#pragma once
// ============================================================================
// boot.hpp - the Boot state (M0): the loading of the episode resources, the
// settings and the high scores.
//
// The correspondence to the original:
//   sub_1f5ad  load_level_resources  -> Boot::run (partly: the resource
//                                       files; the video/timer/INT 09h -
//                                       the M1/M3 platform)
//   sub_1f1ae  load_sound_resources  -> loaders::load_sound_bank (duke1/
//                                       duke1-b)
//   sub_1f20d  SPEED.DNx -> ds:0x4ED0 -> loaders::load_speed_if_exists
//   sub_229e4  KEYS.DNx  -> ds:0x02F4..0x02F9 ->
//                           loaders::load_controls_if_exists
//   sub_22d91  HIGHS.DNx -> the high scores -> loaders::load_highscores
//   sub_132ce/sub_11a6b (the loading of the sprite sets) ->
//                           loaders::load_sprite_set
// ============================================================================

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "loaders/config_loader.hpp"
#include "loaders/highscores_loader.hpp"
#include "loaders/resource_dir.hpp"

namespace duke::game {

// The launch configuration (the command-line arguments).
struct BootConfig {
    std::filesystem::path resource_dir = "original"; // the directory with
                                                     // *.dn1..*.dn3
    duke::loaders::Episode episode = duke::loaders::Episode::One;
    bool log = true;                                 // the Boot summary
                                                     // printing
};

// The prepared data after the Boot (passed to the Playing).
struct BootData {
    duke::loaders::EpisodeAssets assets;  // the sprites and the sound banks
                                          // of the episode
    duke::loaders::Controls controls{};   // the KEYS.dnx or the default
                                          // values
    uint16_t speed = 0;                   // the SPEED.dnx -> ds:0x4ED0 (0..8)
    duke::loaders::HighScores highscores; // the HIGHS.dnx or the default
                                          // values

    // The A400 tile bank (sub_11a6b): the same files, but the pixels outside
    // the mask are colored by the planes (SpriteMaskMode::IgnoreMask).
    std::vector<duke::loaders::SpriteSet> tile_back;  // back0..3
    std::vector<duke::loaders::SpriteSet> tile_solid; // solid0..3
    duke::loaders::SpriteSet tile_border;              // border

    bool controls_from_file = false;
    bool speed_from_file = false;
    bool highscores_from_file = false;
};

// The default layout (the PC scancode set 1), if the KEYS.DNx is absent:
// the arrows + Ctrl (fire) + Alt (jump).
duke::loaders::Controls default_controls();

class Boot {
public:
    // Runs the Boot state: loads the episode resources, the settings, the
    // high scores.
    // Throws loaders::FormatError / std::runtime_error with a clear message.
    static BootData run(const BootConfig& cfg);
};

} // namespace duke::game
