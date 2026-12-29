#include "game/boot.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#include "data/tables.hpp"
#include "loaders/file_io.hpp"

namespace duke::game {

using namespace duke::loaders;

Controls default_controls()
{
    Controls c;
    // PC scancode set 1. If the KEYS.DNx is absent, the original uses the
    // values from the EXE data (ds:0x02F4..ds:0x02F9, the order
    // up,down,left,right,fire,jump):
    //   0x48, 0x50, 0x4B, 0x4D, 0x38 (Alt = fire), 0x1D (Ctrl = jump).
    c.scan[static_cast<size_t>(ControlAction::Up)]    = 0x48; // the up arrow
    c.scan[static_cast<size_t>(ControlAction::Down)]  = 0x50; // the down arrow
    c.scan[static_cast<size_t>(ControlAction::Left)]  = 0x4B; // the left arrow
    c.scan[static_cast<size_t>(ControlAction::Right)] = 0x4D; // the right arrow
    c.scan[static_cast<size_t>(ControlAction::Fire)]  = 0x38; // Alt - fire
    c.scan[static_cast<size_t>(ControlAction::Jump)]  = 0x1D; // Ctrl - jump
    return c;
}

namespace {

void log_sprite_set(std::ostream& out, const char* name, const SpriteSet& set)
{
    out << "  " << name << ": count=" << set.count
        << " size=" << set.sprite_width() << "x" << set.height
        << (set.has_header ? "" : " (no header)") << "\n";
}

void log_sprite_series(std::ostream& out, const char* name, const std::vector<SpriteSet>& series)
{
    size_t sprites = 0;
    for (const auto& s : series) {
        sprites += static_cast<size_t>(std::max(0, s.count));
    }
    out << "  " << name << "0.." << name << (series.size() ? series.size() - 1 : 0)
        << ": files=" << series.size() << " sprites=" << sprites << "\n";
}

void log_sounds(std::ostream& out, const char* name, const SoundBank& bank)
{
    out << "  " << name << ": entries=" << bank.entries.size()
        << " pcm_bytes=" << bank.pcm.size() << "\n";
}

void log_controls(std::ostream& out, const Controls& c, bool from_file)
{
    out << "[boot] controls: " << (from_file ? "KEYS file" : "defaults (KEYS not found)")
        << " [left=" << static_cast<int>(c.at(ControlAction::Left))
        << " right=" << static_cast<int>(c.at(ControlAction::Right))
        << " up=" << static_cast<int>(c.at(ControlAction::Up))
        << " down=" << static_cast<int>(c.at(ControlAction::Down))
        << " fire=" << static_cast<int>(c.at(ControlAction::Fire))
        << " jump=" << static_cast<int>(c.at(ControlAction::Jump)) << "]\n";
}

void log_boot_summary(std::ostream& out, const BootConfig& cfg, const BootData& d)
{
    out << "[boot] episode " << static_cast<int>(cfg.episode)
        << " dir=" << cfg.resource_dir.string() << "\n";
    out << "[boot] assets:\n";
    log_sprite_set(out, "border", d.assets.border);
    log_sprite_set(out, "font1", d.assets.font1);
    log_sprite_set(out, "font2", d.assets.font2);
    log_sprite_set(out, "numbers", d.assets.numbers);
    log_sprite_series(out, "object", d.assets.object);
    log_sprite_series(out, "man", d.assets.man);
    log_sprite_series(out, "back", d.assets.back);
    log_sprite_series(out, "solid", d.assets.solid);
    log_sprite_series(out, "anim", d.assets.anim);
    log_sounds(out, "duke1", d.assets.sfx);
    log_sounds(out, "duke1-b", d.assets.sfx_b);

    log_controls(out, d.controls, d.controls_from_file);

    out << "[boot] speed: " << d.speed
        << (d.speed_from_file ? " (SPEED file)" : " (default)") << "\n";

    const auto& top = d.highscores.entries[0];
    out << "[boot] highscores: " << d.highscores.entries.size() << " entries"
        << (d.highscores_from_file ? " (HIGHS file)" : " (defaults)")
        << ", top: " << top.name << " " << top.score << "\n";
}

} // namespace

BootData Boot::run(const BootConfig& cfg)
{
    if (cfg.resource_dir.empty() || !std::filesystem::exists(cfg.resource_dir)) {
        throw FormatError("resource directory not found: " + cfg.resource_dir.string() +
                          " (use --res <dir>)");
    }

    BootData d;
    const ResourceDir res(cfg.resource_dir, cfg.episode);

    // The episode resources: the sprites (border, font*, numbers, object*,
    // man*, back*, solid*, anim*) and the sound banks (duke1, duke1-b).
    d.assets = load_episode_assets(res);

    // The A400 tile bank: back0..3, solid0..3, border without the mask
    // (sub_11a6b writes into A400 only the planes, the mask byte is
    // ignored).
    d.tile_back.reserve(4);
    for (int i = 0; i < 4; ++i) {
        d.tile_back.push_back(
            res.load_sprites("back" + std::to_string(i), SpriteMaskMode::IgnoreMask));
    }
    d.tile_solid.reserve(4);
    for (int i = 0; i < 4; ++i) {
        d.tile_solid.push_back(
            res.load_sprites("solid" + std::to_string(i), SpriteMaskMode::IgnoreMask));
    }
    d.tile_border = res.load_sprites("border", SpriteMaskMode::IgnoreMask);

    // The settings: the KEYS.DNx (6 scan codes) and the SPEED.DNx (0..8).
    if (const auto controls = res.load_controls()) {
        d.controls = *controls;
        d.controls_from_file = true;
    } else {
        d.controls = default_controls();
        d.controls_from_file = false;
    }

    if (const auto speed = res.load_speed()) {
        d.speed = std::min<uint16_t>(*speed, duke::data::kSpeedMax);
        d.speed_from_file = true;
    } else {
        d.speed = 0; // the original: the frame period = speed + 9 ticks
        d.speed_from_file = false;
    }

    // The high scores: the HIGHS.DNx, if absent - the default values from
    // the EXE.
    d.highscores_from_file =
        !find_file_opt(res.dir(), res.file_name("highs")).empty();
    d.highscores = res.load_highscores();

    if (cfg.log) {
        log_boot_summary(std::cout, cfg, d);
    }
    return d;
}

} // namespace duke::game
