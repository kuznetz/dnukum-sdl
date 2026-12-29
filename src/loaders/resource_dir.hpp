#pragma once
// ============================================================================
// resource_dir.hpp - the loader facade: the episode resource directory.
//
// The episode determines the file suffix (as in the original):
//   Episode 1 -> ".dn1" (DN1.EXE), 2 -> ".dn2", 3 -> ".dn3".
// The base names are as in the EXE string table (ds:0x0735..ds:0x0B3B):
//   worldal1..worldalc, border, font1, font2, numbers, object0..2,
//   man0..3, back0..3, solid0..3, anim0..5, drop0..13, duke, badguy,
//   credits, dn, end, duke1, duke1-b, keys, speed, highs, my_demo, userdemo.
// ============================================================================

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config_loader.hpp"
#include "demo_loader.hpp"
#include "file_io.hpp"
#include "highscores_loader.hpp"
#include "level_loader.hpp"
#include "screen_image.hpp"
#include "sound_loader.hpp"
#include "sprite_loader.hpp"

namespace duke::loaders {

enum class Episode : int { One = 1, Two = 2, Three = 3 };

// The episode file suffix: ".dn1" / ".dn2" / ".dn3".
const char* episode_suffix(Episode ep);

class ResourceDir {
public:
    ResourceDir(std::filesystem::path dir, Episode ep)
        : dir_(std::move(dir)), episode_(ep), suffix_(episode_suffix(ep)) {}

    const std::filesystem::path& dir() const { return dir_; }
    Episode episode() const { return episode_; }
    const std::string& suffix() const { return suffix_; }

    // Full file name with the episode suffix: "border" -> "border.dn1".
    std::string file_name(std::string_view base) const;

    // Path to the file; throws FormatError if the file is absent.
    std::filesystem::path path_of(std::string_view base) const;

    // --- episode resources ---
    // mask = ApplyMask - regular sprites (transparent pixels outside the mask);
    // mask = IgnoreMask - the tile bank (color from the planes, as in A400).
    SpriteSet load_sprites(std::string_view base,
                           SpriteMaskMode mask = SpriteMaskMode::ApplyMask) const;
    LevelMap  load_level(int number) const;                // 1..12 -> worldal1..worldalc
    SoundBank load_sounds(std::string_view base) const;    // duke1, duke1-b
    Demo      load_demo(std::string_view base) const;      // my_demo, userdemo
    // A full-screen 320x200 image (dn, credits, duke, badguy, end).
    ScreenImage load_screen(std::string_view base) const;

    // --- config/high scores (may be absent) ---
    HighScores               load_highscores() const;      // highs, otherwise the default values
    bool                     save_highscores(const HighScores& hs) const; // sub_226fb
    std::optional<Controls>  load_controls() const;        // keys
    bool                     save_controls(const Controls& c) const; // sub_2293f
    std::optional<uint16_t>  load_speed() const;           // speed

    // sub_1e8c7 / sub_1e922: writing the demo file (my_demo, userdemo).
    bool save_demo(std::string_view base, const Demo& demo, uint16_t limit) const;

private:
    std::filesystem::path dir_;
    Episode episode_;
    std::string suffix_;
};

// The full set of required episode resources (as loaded by sub_1e97d/sub_1f5ad).
struct EpisodeAssets {
    SpriteSet border;
    SpriteSet font1;
    SpriteSet font2;
    SpriteSet numbers;
    std::vector<SpriteSet> object; // object0..2 (animations/sprites, 3 files)
    std::vector<SpriteSet> man;    // man0..3
    std::vector<SpriteSet> back;   // back0..3
    std::vector<SpriteSet> solid;  // solid0..3
    std::vector<SpriteSet> anim;   // anim0..5
    SoundBank sfx;                 // duke1.dnx
    SoundBank sfx_b;               // duke1-b.dnx
    ScreenImage screen_dn;         // dn.dnx - the title screen (sub_23b32/sub_23b96)
    ScreenImage screen_credits;    // credits.dnx - credits (sub_23990/sub_23a3d)
    ScreenImage screen_badguy;     // badguy.dnx - intro (sub_23c8b/sub_23cef)
    ScreenImage screen_duke;       // duke.dnx - intro (sub_23de4/sub_23e48)
    ScreenImage screen_end;        // end.dnx - the finale scene (sub_23f3d/sub_23fa1)
};

EpisodeAssets load_episode_assets(const ResourceDir& res);

} // namespace duke::loaders
