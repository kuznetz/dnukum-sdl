#include "game/game.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>

#include "data/save_texts.hpp"
#include "data/secret_texts.hpp"
#include "data/tables.hpp"
#include "game/camera.hpp"
#include "game/demo.hpp"
#include "game/hooks.hpp"
#include "game/hud.hpp"
#include "game/level.hpp"
#include "game/objects.hpp"
#include "game/player.hpp"
#include "game/save.hpp"
#include "game/screens.hpp"
#include "game/scores.hpp"
#include "game/sound.hpp"
#include "platform/audio.hpp"
#include "renderer/palette.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"

namespace duke::game {

using namespace duke::world;

namespace {

// Sources for tile bank A400 (back0..3, solid0..3, border, dropA/dropB).
renderer::TileBankAssets make_tile_bank(
    const BootData& d, const std::array<loaders::SpriteSet, 2>& backdrops)
{
    renderer::TileBankAssets tba;
    for (int i = 0; i < 4; ++i) {
        tba.back[static_cast<size_t>(i)] = &d.tile_back[static_cast<size_t>(i)];
        tba.solid[static_cast<size_t>(i)] = &d.tile_solid[static_cast<size_t>(i)];
    }
    tba.border = &d.tile_border;
    tba.backdrop0 = &backdrops[0];
    tba.backdrop1 = &backdrops[1];
    return tba;
}

// M9: player "scatter" frames on death (sub_1f664 loc_20114, switch on
// ds:0x03A1-1, table cs:0xF7AD — 12 elements): spawn multisprites
// (sub_13abc) around the player. y_plain = ((Y-0x10)>>4)<<7 + cam.y;
// y_wrap = 0x80 - ((Y-0x10)>>4)<<7 + cam.y (the "other side" variant).
void spawn_death_chunks(WorldState& s, uint16_t idx)
{
    const uint16_t px = static_cast<uint16_t>(s.player.screen_x + s.camera.x);
    const int16_t row = static_cast<int16_t>((int16_t(s.player.screen_y) - 0x10) >> 4);
    const uint16_t tile_off = static_cast<uint16_t>(static_cast<uint16_t>(row) << 7);
    const uint16_t y_plain = static_cast<uint16_t>(tile_off + s.camera.y);
    const uint16_t y_wrap = static_cast<uint16_t>(0x80 - tile_off + s.camera.y);
    const uint16_t y_plain_lo = static_cast<uint16_t>(y_plain + 0x80);

    const auto add = [&](int dx, uint16_t y) {
        objects::spawn_multisprite(s, static_cast<uint16_t>(int16_t(px) + dx), y);
    };

    switch (idx) {
    case 0:  add(0, y_plain); add(0, y_plain_lo); break;  // loc_20143 + loc_201fc
    case 1:  add(0, y_plain_lo); break;                   // loc_201fc
    case 2:  add(-2, y_wrap); add(2, y_wrap); break;      // loc_20165 + loc_2018c
    case 3:  add(2, y_wrap); break;                       // loc_2018c
    case 4:  add(-3, y_plain); add(3, y_plain); break;    // loc_201b5 + loc_201d7
    case 5:  add(3, y_plain); break;                      // loc_201d7
    case 6:  add(0, y_plain); break;                      // loc_20221
    case 7:  add(0, y_wrap); break;                       // loc_202d8
    case 8:  add(-2, y_wrap); add(3, y_wrap); break;      // loc_20243 + loc_2026a
    case 9:  add(3, y_wrap); break;                       // loc_2026a
    case 10: add(-3, y_plain); break;                     // loc_20293
    case 11: add(2, y_plain); add(0, y_wrap); break;      // loc_202b7 + loc_202d8
    default: break;
    }
}

// M13: the gamepad cursor of the HelpMenu window: the selectable items are
// kHelpMenuLines[2..6] (rows 7..11, col 2 + 6 leading spaces = the text starts
// in column 8). The 16 px cursor takes 2 columns -> column 6 (x = 48); the
// 16 px sprite is centered on the 8 px text row (y = row * 8 - 4).
constexpr int kHelpItemFirstLine = 2;
constexpr int kHelpItemCount = 5;
// M13: the gamepad cursor of the Game Setup window: kGameSetupLines[1..4]
// (rows 8..11); the text starts in column 8, the cursor - column 6.
constexpr int kSetupItemFirstLine = 1;
constexpr int kSetupItemCount = 4;
// The menu cursor column (before the page shift dialog_page_ - 2) and the
// vertical offset of the 16 px sprite on the 8 px text row: the sprite is
// drawn from the top of the text row (half a character lower than the first
// variant - that one was not aligned with the text).
constexpr int kMenuCursorCol = 6;
constexpr int kCursorYOffset = 0;
// M13: the slot choice of SaveSlot/RestoreSlot with the pad: the digit is
// drawn after the line "      Choose (1-9):" (col 2 + 6 spaces + 13 characters
// = column 27 of the page-2 layout, the row 10 of that line).
constexpr int kSlotChoiceCol = 27;
constexpr int kSlotChoiceRow = 10;

} // namespace

Game::Game(platform::SdlApp& app)
    : app_(app)
{
}

Game::~Game()
{
    app_.set_event_callback({});
}

void Game::boot(const BootConfig& cfg)
{
    phase_ = GameState::Boot;
    data_ = Boot::run(cfg);
    log_ = cfg.log;
    episode_ = cfg.episode; // M10: episode tag in save files

    res_ = std::make_unique<loaders::ResourceDir>(cfg.resource_dir, cfg.episode);

    // M2/M12: stage 0 — first level (worldal1) and backdrop sets (drop0/drop3).
    // Diagnostics (--level): auto-start level N (1..12) — stage from stage_for_level;
    // backdrop sets are always loaded (load_level reload_backdrops=true), including
    // for the hallway level worldal2 (odd stage 1).
    const int start_stage = (start_level_ > 0) ? stage_for_level(start_level_) : 0;
    bool level_ok = false;
    if (start_level_ > 0 && start_stage >= 0) {
        level_ok = load_level(*res_, start_level_, world_, backdrops_,
                              /*reload_demos=*/true, start_stage,
                              /*reload_backdrops=*/true);
    } else {
        level_ok = load_stage(*res_, 0, world_, backdrops_);
    }
    world_.level_stage = static_cast<uint8_t>(std::max(0, start_stage)); // ds:0x02FA (sub_1efc5)

    // M3: input per KEYS.DNx layout/default; SDL events -> platform::Input.
    input_.set_controls(data_.controls);
    app_.set_event_callback([this](const SDL_Event& e) { input_.handle_event(e); });

    // M2: tile bank A400 (back/solid/border unmasked + drop backdrops).
    renderer_ = std::make_unique<renderer::Renderer>(app_, data_.assets,
                                                     make_tile_bank(data_, backdrops_));

    // M6: PC-speaker (SDL3 audio) and sound subsystem state.
    audio_ = std::make_unique<platform::Audio>();
    sound::reset(world_);

    speed_ = data_.speed;
    clock_.reset();
    frame_ = 0;
    quit_ = false;

    // M8: after Boot — Menu (loop 2) or directly Playing (loop 1).
    // Diagnostics (--level): level auto-start — always directly Playing.
    const bool direct_play = !start_in_menu_ || start_level_ > 0;
    phase_ = direct_play ? GameState::Playing : GameState::Menu;
    if (direct_play)
        write_temp_save(); // M10: sub_205f5 -> sub_10ac1(0x54)
    menu_.reset();
    // ds:0x530E == 0: USERDEMO loaded -> "View user demo" menu item plays demo A.
    menu_.set_user_demo_available(world_.demo.user_demo_loaded);
    if (renderer_)
        renderer_->set_palette_mask(0);
    menu_frame_ = 0;
    ui_frame_ = 0;
    reset_ui_prompt();
    apply_menu_screen();

    if (log_) {
        if (!level_ok)
            std::cout << "[game] warning: player start tile 0x3032 not found in level "
                      << world_.level.number << "\n";
        std::cout << "[game] Boot complete -> "
                  << (direct_play ? "Playing" : "Menu (M8)")
                  << " (level " << world_.level.number
                  << ", stage " << int(world_.level_stage) << ", camera=("
                  << world_.camera.x << "," << world_.camera.y << "), "
                  << "frame period = " << (speed_ + duke::data::kBaseFrameTicks)
                  << " ticks @ " << duke::data::kTickHz << " Hz)\n";
    }
}

void Game::set_camera(uint16_t x, uint16_t y)
{
    world_.camera.x = std::min<uint16_t>(x, kCameraXMax);
    world_.camera.y = std::min<uint16_t>(y, kCameraYMax);
}

// M8/M9 diagnostics/golden tests: open a screen without key navigation.
void Game::apply_menu_screen()
{
    if (menu_screen_.empty())
        return;

    // --- M10: diagnostics for pause/save/load dialogs ----------------
    if (menu_screen_ == "pause") {
        enter_pause();
        return;
    }
    if (menu_screen_ == "hint") {
        enter_hint_toggle(GameState::Playing);
        return;
    }
    if (menu_screen_ == "sound") {
        enter_sound_toggle(GameState::Playing);
        return;
    }
    if (menu_screen_ == "help") {
        enter_help_menu();
        return;
    }
    if (menu_screen_ == "saveslot") {
        enter_save_slot();
        return;
    }
    if (menu_screen_ == "saveresult") {
        enter_save_result(true);
        return;
    }
    if (menu_screen_ == "savefail") {
        enter_save_result(false);
        return;
    }
    if (menu_screen_ == "savelimit") {
        enter_save_not_allowed();
        return;
    }
    if (menu_screen_ == "restart") {
        enter_restart_confirm();
        return;
    }
    if (menu_screen_ == "gamesetup") {
        enter_game_setup(GameState::Playing);
        return;
    }
    if (menu_screen_ == "restore") {
        menu_.debug_set_screen(Menu::Screen::Main);
        enter_restore_slot();
        return;
    }
    if (menu_screen_ == "notfound") {
        // As in the original: sub_22a7d window over the slot-select window sub_21b8d.
        menu_.debug_set_screen(Menu::Screen::Main);
        enter_save_not_found(/*from_game_over=*/false, /*over_restore_slot=*/true);
        return;
    }
    if (menu_screen_ == "helphighscores") {
        enter_help_highscores();
        return;
    }
    // M12: diagnostics for the instructions and key-remap screens.
    if (menu_screen_ == "instructions") {
        enter_instructions();
        return;
    }
    if (menu_screen_ == "keyremap") {
        enter_game_setup(GameState::Playing);
        enter_key_remap();
        return;
    }
    // M12: diagnostics for secret screens: "secrettip" — "Secret Tip"
    // (TRANSPORTER, sub_22198); "secretnotes[<stage>]" — stage notes
    // (sub_1ba88, default stage 1 — non-empty lines).
    if (menu_screen_ == "secrettip") {
        enter_secret_dialog(data::SecretScreen::Transporter);
        return;
    }
    if (menu_screen_.rfind("secretnotes", 0) == 0) {
        int stage = 1;
        if (menu_screen_.size() > 11)
            stage = std::atoi(menu_screen_.c_str() + 11);
        world_.level_stage = static_cast<uint8_t>(std::clamp(stage, 0, 20));
        enter_secret_dialog(data::SecretScreen::NotesScreen);
        return;
    }

    // New-game intro (sub_20685 loc_206d9): "intro" — badguy.dnx,
    // "introdialog" — badguy + sub_244b7 window, "introduke" — duke.dnx,
    // "introducedialog" — duke + sub_24518 window.
    if (menu_screen_ == "intro" || menu_screen_ == "introdialog"
        || menu_screen_ == "introduke" || menu_screen_ == "introducedialog") {
        enter_intro();
        if (menu_screen_ == "introdialog")
            intro_.debug_set_stage(Intro::Stage::BadguyDialog);
        else if (menu_screen_ == "introduke")
            intro_.debug_set_stage(Intro::Stage::DukeImage);
        else if (menu_screen_ == "introducedialog")
            intro_.debug_set_stage(Intro::Stage::DukeDialog);
        if (log_)
            std::cout << "[menu] debug screen: " << menu_screen_ << "\n";
        return;
    }

    // M12: diagnostics for the episode finale scene (sub_1f2b7): "finale" —
    // END.DN1 splash, "finaledialog" — badguy + sub_24c14, "finalecontinue"
    // — sub_24e0b, "finaleordering"/"finaleordering2" — ordering pages,
    // "finalenoboss" — sub_24d85 branch (ds:0xB9DC == 0).
    if (menu_screen_ == "finalestart") {
        // --finale: scene from the very beginning (fade out of the game frame,
        // END.DN1 splash, sprite animation) in the with-boss branch (ds:0xB9DC != 0).
        enter_finale(/*force_tiles=*/true);
        if (log_)
            std::cout << "[menu] debug screen: finalestart\n";
        return;
    }
    if (menu_screen_ == "finale" || menu_screen_ == "finaledialog"
        || menu_screen_ == "finalecontinue" || menu_screen_ == "finaleordering"
        || menu_screen_ == "finaleordering2" || menu_screen_ == "finalenoboss") {
        enter_finale(/*force_tiles=*/true);
        if (menu_screen_ == "finale")
            finale_.debug_set_stage(Finale::Stage::Splash);
        else if (menu_screen_ == "finaledialog")
            finale_.debug_set_stage(Finale::Stage::BadguyDialog1);
        else if (menu_screen_ == "finalecontinue")
            finale_.debug_set_stage(Finale::Stage::ToBeContinued);
        else if (menu_screen_ == "finaleordering")
            finale_.debug_set_stage(Finale::Stage::Ordering1);
        else if (menu_screen_ == "finaleordering2")
            finale_.debug_set_stage(Finale::Stage::Ordering2);
        else
            finale_.debug_set_stage(Finale::Stage::NoTilesDialog);
        if (log_)
            std::cout << "[menu] debug screen: " << menu_screen_ << "\n";
        return;
    }

    // M11: diagnostics for demo playback from the menu (V/P): "demoa" / "demob".
    // Uses the same transitions as the menu items; for screenshots/verification.
    if (menu_screen_ == "demoa" || menu_screen_ == "demob") {
        const bool main_demo = (menu_screen_ == "demob");
        const bool available =
            main_demo ? (world_.demo.files_loaded && !world_.demo.demo_b.frames.empty())
                      : (world_.demo.user_demo_loaded && !world_.demo.demo_a.frames.empty());
        if (!available) {
            if (log_)
                std::cout << "[menu] debug screen: " << menu_screen_
                          << " (demo not loaded)\n";
            return;
        }
        if (main_demo) {
            enter_playing(demo::kDemoBStage);
            demo::start_playback(world_.demo, 2);
        } else {
            enter_playing();
            demo::start_playback(world_.demo, 1);
        }
        if (log_)
            std::cout << "[menu] debug screen: " << menu_screen_ << " (playback)\n";
        return;
    }

    // M9: high-scores/GameOver/quit-dialog screens over the game.
    if (menu_screen_ == "highscores") {
        // Diagnostics: black background (as after session end, sub_239f4).
        highscores_over_menu_ = false;
        highscores_exiting_ = false;
        highscores_fade_ = 0;
        phase_ = GameState::HighScores;
        reset_ui_prompt();
        ui_frame_ = 0;
        if (log_)
            std::cout << "[menu] debug screen: highscores\n";
        return;
    }
    if (menu_screen_ == "nameentry") {
        int idx = scores_qualify_index(data_.highscores, world_.score);
        if (idx < 0)
            idx = 0;
        begin_name_entry(idx, world_.score);
        if (log_)
            std::cout << "[menu] debug screen: nameentry\n";
        return;
    }
    if (menu_screen_ == "gameover") {
        enter_game_over();
        if (log_)
            std::cout << "[menu] debug screen: gameover\n";
        return;
    }
    if (menu_screen_ == "transition") {
        // M9 diagnostics for level transition (sub_1f664 loc_1fd28): straight to level 2
        // with tile-bank rebuild (drop backdrops of the new pair).
        if (load_next_level(*res_, world_, backdrops_) && renderer_)
            renderer_->update_tile_bank(make_tile_bank(data_, backdrops_));
        phase_ = GameState::Playing;
        if (log_)
            std::cout << "[menu] debug screen: transition (level "
                      << world_.level.number << ")\n";
        return;
    }
    if (menu_screen_ == "quitdialog") {
        enter_exit_confirm();
        if (log_)
            std::cout << "[menu] debug screen: quitdialog\n";
        return;
    }

    using Screen = Menu::Screen;
    if (menu_screen_ == "title") {
        menu_.debug_set_screen(Screen::Title);
    } else if (menu_screen_ == "main") {
        menu_.debug_set_screen(Screen::Main);
    } else if (menu_screen_ == "credits") {
        menu_.debug_set_screen(Screen::Credits);
    } else if (menu_screen_.rfind("story", 0) == 0) {
        int page = 0;
        if (menu_screen_.size() > 5)
            page = std::max(0, std::atoi(menu_screen_.c_str() + 5) - 1);
        menu_.debug_set_screen(Screen::Story, page);
    } else if (menu_screen_ == "ordering") {
        menu_.debug_set_screen(Screen::Ordering1);
    } else if (menu_screen_ == "ordering2") {
        menu_.debug_set_screen(Screen::Ordering2);
    } else if (menu_screen_ == "nodemo") {
        menu_.debug_set_screen(Screen::NoUserDemo, 0, Screen::Main);
    } else if (menu_screen_ == "quit") {
        menu_.debug_set_screen(Screen::QuitConfirm, 0, Screen::Main);
    } else if (log_) {
        std::cout << "[menu] unknown --menu-screen: " << menu_screen_ << "\n";
        return;
    }
    if (log_)
        std::cout << "[menu] debug screen: " << menu_screen_ << "\n";
}

// ---------------------------------------------------------------------------
// M9: level transitions, death/GameOver, high scores
// ---------------------------------------------------------------------------

// sub_1f664 loc_1fcf5: ds:0x0436 == 1 — end of the current level.
Game::UpdateResult Game::level_transition()
{
    world_.spawn.g0436 = 0;

    // loc_1fcf5: stop demo recording (buffers A/B).
    if (world_.demo.record_mode == 1) {
        world_.demo.record_mode = 0;
        world_.demo.limit_a = world_.demo.cursor;
    } else if (world_.demo.record_mode == 2) {
        world_.demo.record_mode = 0;
        world_.demo.limit_b = world_.demo.cursor;
        return UpdateResult::DemoEnd; // loc_1fd1c -> loc_205ef
    }

    // M11: sub_1f664 loc_1fd1c: during demo playback, level end finishes the
    // demo (exit_flag -> loc_2051f -> loc_205ea) — return to menu without loading
    // the next level (a demo buffer always contains one level).
    if (world_.demo.play_mode != 0)
        return UpdateResult::DemoEnd;

    // Hint flags are preserved across level loading (sub_1ed50 does not touch them).
    const world::HintFlags hint_flags = world::get_hint_flags(world_);
    // loc_1fd28: ds:0x02FA++ -> start-coordinate selection and sub_1ed50.
    if (!load_next_level(*res_, world_, backdrops_))
        return UpdateResult::SessionEnd; // episode end -> high scores/menu
    world::set_hint_flags(world_, hint_flags);

    if (renderer_)
        renderer_->update_tile_bank(make_tile_bank(data_, backdrops_));
    sound::reset(world_);
    if (renderer_)
        renderer_->set_palette_mask(0);
    // M10: sub_1f664 loc_20084 — on entering a hallway level (odd
    // stage, dispatch to loc_1fd55) savedT.dn1 is written (sub_10ac1(0x54)).
    if (world_.level_stage % 2 == 1)
        write_temp_save();
    if (log_) {
        std::cout << "[game] level transition -> " << world_.level.number
                  << " (stage " << int(world_.level_stage)
                  << ", score=" << world_.score
                  << ", lives=" << world_.timers.hud_counter << ")\n";
    }

    return UpdateResult::Frame;
}

// M9/M12: sub_1ed50 (transition, keep_progress) / sub_1efc5 (session start):
// new stage ds:0x02FA, player/object state reset; score and lives are
// preserved across transitions (sub_1efc5 zeroes the score only at session start).
void Game::enter_stage(int stage, bool keep_progress)
{
    const uint32_t score = world_.score;
    const uint16_t lives = world_.timers.hud_counter;
    const world::HintFlags hint_flags = world::get_hint_flags(world_);
    // The persistent upgrades of the episode (the boots ds:0x798A, the hook
    // ds:0xA0F8, the robohand ds:0xCC82, the firepower ds:0xC295): a
    // transition keeps them, a session start resets them.
    const world::PersistentUpgrades upgrades =
        world::get_persistent_upgrades(world_);

    // M11: demo buffers are loaded once (sub_1e97d from sub_1f5ad); they are
    // not re-read at session start (otherwise in-memory recorded demos would be
    // lost). reload_demos = false.
    const bool started = load_stage(*res_, stage, world_, backdrops_,
                                    /*reload_demos=*/false);
    if (renderer_)
        renderer_->update_tile_bank(make_tile_bank(data_, backdrops_));

    if (keep_progress) {
        world_.score = score;
        world_.timers.hud_counter = lives;
        // Hint flags live for the whole session (sub_1ed50 does not reset them).
        world::set_hint_flags(world_, hint_flags);
        // The persistent upgrades live for the whole episode.
        world::set_persistent_upgrades(world_, upgrades);
    } else {
        world_.score = 0;          // ds:0x68F8:0x68FA (sub_1efc5)
        world_.timers.hud_counter = 9; // ds:0x4ED4 == 9 (sub_1efc5)
        // sub_20685: with hint mode on, 12 hint flags = 1.
        world::set_hint_mode(world_, world_.hint_mode != 0);
    }
    world_.level_stage = static_cast<uint8_t>(
        std::clamp(stage, 0, duke::data::kFinalStage));
    world_.death_anim = 0;  // ds:0x03A1
    world_.spawn.g0436 = 0; // ds:0x0436
    sound::reset(world_);
    if (renderer_)
        renderer_->set_palette_mask(0);
    if (log_) {
        std::cout << "[game] stage " << int(world_.level_stage) << " (level "
                  << world_.level.number << ", score=" << world_.score
                  << ", lives=" << world_.timers.hud_counter << ")"
                  << (started ? "" : " — start tile 0x3032 not found") << "\n";
    }
}

// sub_1f664 loc_20590: session end.
//   sub_11298 (high score/name entry) -> sub_22620 (table) -> sub_23150 -> menu.
void Game::end_session()
{
    // sub_1f664 loc_20568: stop demo recording (limit = cursor).
    if (world_.demo.record_mode == 1) {
        world_.demo.record_mode = 0;
        world_.demo.limit_a = world_.demo.cursor;
    } else if (world_.demo.record_mode == 2) {
        world_.demo.record_mode = 0;
        world_.demo.limit_b = world_.demo.cursor;
    }

    // Screen cleared (sub_239f4): both the table and name entry are drawn on a
    // black background (unlike 'H' from the menu).
    highscores_over_menu_ = false;
    highscores_exiting_ = false;
    highscores_fade_ = 0;

    const int idx = scores_qualify_index(data_.highscores, world_.score);
    if (idx >= 0) {
        begin_name_entry(idx, world_.score);
        return;
    }
    phase_ = GameState::HighScores;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] session end: score " << world_.score
                  << " not in high scores -> table\n";
}

void Game::begin_name_entry(int index, uint32_t score)
{
    name_entry_ = NameEntry{};
    name_entry_.index = index;
    name_entry_.score = score;
    phase_ = GameState::HighScoreEntry;
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] high score entry: row " << index << ", score " << score
                  << "\n";
}

void Game::enter_game_over()
{
    phase_ = GameState::GameOver;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Game Over (lives=0, stage=" << int(world_.level_stage)
                  << ", score=" << world_.score << ")\n";
}

void Game::enter_exit_confirm()
{
    phase_ = GameState::ExitConfirm;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] exit confirm (sub_245fe)\n";
}

// M9: sub_20685 -> sub_10e0f(7): main menu (window over the title).
// loc_111cc: return from the high-score table goes with a fade (sub_23b96 +
// sub_2466c/sub_2419e + sub_20916 fade in).
void Game::enter_menu_main()
{
    menu_.reset();
    menu_.set_user_demo_available(world_.demo.user_demo_loaded);
    menu_.set_main_screen(/*fade_in=*/true);
    menu_frame_ = 0;
    phase_ = GameState::Menu;
    if (renderer_)
        renderer_->set_palette_mask(0);
    if (log_)
        std::cout << "[game] -> Menu (main)\n";
}

void Game::reset_ui_prompt()
{
    prompt_step_ = 0;
    prompt_pressed_ = false;
    name_entry_.prompt_step = 0;
    name_entry_.pressed = false;
}

// ---------------------------------------------------------------------------
// Game frame
// ---------------------------------------------------------------------------

Game::UpdateResult Game::update_frame(const InputState& keys)
{
    world_.keys = keys;
    // sub_11f64: when ds:0x5002 != 0 (boss escape scene, sub_1bf05) the game
    // keys are not polled — input flags stay zero, so the player cannot
    // move/fire while the boss flies away and the camera moves up.
    if (world_.lift_flag) {
        world_.keys.left = world_.keys.right = world_.keys.up
            = world_.keys.down = world_.keys.fire = world_.keys.jump = false;
    }
    world_.sounds.clear();
    // M12: sub_1f664 resets ds:0xC293 (episode beaten) at the start of the frame;
    // the boss (sub_1bf05) sets it again, and frame end finishes the session.
    world_.spawn.gc293 = 0;
    // Clearing the previous frame's draw queues (background is drawn in draw_frame).
    world_.render.clear_commands();

    // Game speed: '.' shortens the frame period, ',' lengthens it (sub_1f664,
    // loc_1fc83/loc_1fca5: ds:0xD148/0x0643, range ds:0x4ED0 = 0..8).
    if (keys.fast && speed_ > duke::data::kSpeedMin)
        --speed_;
    if (keys.slow && speed_ < duke::data::kSpeedMax)
        ++speed_;

    // Original frame order (sub_1f664 + sub_127e7):
    //   1) vertical camera follow (sub_1327f) — before the player;
    //   2) demo (M8 part 2): read/write 6 bytes (sub_1f664 loc_1f6ea..);
    //      on playback end — return to menu;
    //   3) player update (sub_127e7): physics, input, object subsystems
    //      (M5: sub_1929b/sub_1912f), horizontal scroll, background phase,
    //      player sprite;
    //   4) post-logic (M5: effects/multisprites + far handlers).
    camera::follow_vertical(world_);
    if (demo::step(world_))
        return UpdateResult::DemoEnd; // demo exhausted (sub_1f664 -> loc_205ea)
    player::update(world_);
    objects::update_post_logic(world_);

    // M12: a handler requested a secret screen (sub_21778..sub_223f9 — "Secret
    // Tip", sub_1ba88 — stage notes). In the original the call blocks the frame
    // until ENTER; in the remake it is the SecretDialog state (transition in run()).
    if (world_.secret_requests.count > 0)
        return UpdateResult::SecretDialog;

    // M9: level transition (sub_1f664 loc_1fcf5): ds:0x0436 == 1.
    if (world_.spawn.g0436 == 1) {
        const UpdateResult r = level_transition();
        if (r != UpdateResult::Frame)
            return r;
    }

    // M11: sub_1f664 loc_204bf: demo playback is interrupted when
    // lives run out (ds:0x4ED4 == 0) — return to menu (loc_205ea).
    if (world_.demo.play_mode != 0 && world_.timers.hud_counter == 0)
        return UpdateResult::DemoEnd;

    // M12: sub_1f664 loc_204da: ds:0xC293 (episode beaten, boss sub_1bf05)
    // -> finale scene sub_1f2b7, then loc_20590 (high scores -> name entry ->
    // table -> menu).
    if (world_.spawn.gc293 != 0 && world_.demo.play_mode == 0)
        return UpdateResult::Finale;

    // M9: death of the last life — animation ds:0x03A1 (sub_1f664 loc_202fc):
    //   lives==0 && 03A1==0 -> 03A1=1; then ++ every frame (loc_200f5);
    //   frames 1..0x13 — sprite parts (sub_13abc), from 0x0F — sound 0x0A;
    //   at 0x1E -> Game Over (loc_20310).
    if (world_.timers.hud_counter == 0 && world_.demo.play_mode == 0) {
        if (world_.death_anim == 0)
            world_.death_anim = 1;
        else
            world_.death_anim = static_cast<uint16_t>(world_.death_anim + 1);

        if (world_.death_anim >= 0x0f)
            world_.sounds.push(0x0a); // loc_20108: sub_109b2(0x0a)

        const uint16_t idx = static_cast<uint16_t>(world_.death_anim - 1);
        if (idx <= 0x12)
            spawn_death_chunks(world_, idx);

        if (world_.death_anim >= 0x1e)
            return UpdateResult::GameOver;
    }

    ++frame_;
    return UpdateResult::Frame;
}

void Game::draw_frame()
{
    if (!renderer_)
        return;

    // Original layer order (sub_127e7/sub_1f664): view background (sub_11e1f) ->
    // object subsystems sub_127e7 (pre_player) -> player sprite (sub_12165) ->
    // post-logic and far handlers (post_player) -> HUD. In the original the right
    // panel (sub_23399) stays in video memory between frames; in the remake the
    // frame is rebuilt, so the panel is drawn every frame before the border
    // (sub_23282), with the dynamic HUD elements on top (M7: score sub_114f5,
    // indicators sub_1137e, weapon sub_1144c, size icons sub_1c50f).
    draw_background(*renderer_, world_);
    objects::draw_pre_commands(*renderer_, world_);
    player::draw(*renderer_, world_);
    objects::draw_post_commands(*renderer_, world_);
    draw_hud_panel(*renderer_);
    draw_hud_border(*renderer_);
    draw_hud(*renderer_, world_, (frame_ & 1) == 0);
}

// ---------------------------------------------------------------------------
// M8: menu
// ---------------------------------------------------------------------------

// M8: menu input handling (sub_10e0f). One scancode per frame (analog of the
// ds:0xA0FA poll); input is not read during a palette fade (sub_20a89/sub_20916).
void Game::update_menu()
{
    if (menu_.fading()) {
        input_.take_gamepad(); // M13: the pad input is ignored during the fade
        menu_.update(0);
        return;
    }

    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    const Menu::Result r = menu_.update(sc, gp);

    switch (r.kind) {
    case Menu::Result::Kind::None:
        break;
    case Menu::Result::Kind::Quit: // return 0 -> sub_2060c (quit)
        // M11: sub_2060c — write USERDEMO/MY_DEMO and HIGHS.DNx before quit.
        save_session_files();
        quit_ = true;
        break;
    case Menu::Result::Kind::StartGame:
        // return 1 (sub_20685 loc_206d9): first the new-game intro (badguy.dnx
        // -> duke.dnx with the dialogue lines), then the game from level 1 +
        // recording to buffer A (ds:0x0098 = 1 -> USERDEMO.DNx, ds:0x03A3 = 0).
        enter_intro();
        break;
    case Menu::Result::Kind::UserDemo: // return 2 ('V'iew user demo -> buffer A)
        // sub_20685 loc_207a3: without USERDEMO (ds:0x530E != 0) — return to
        // the title (in the menu the sub_216f9 message is already handled by Menu).
        if (world_.demo.user_demo_loaded && !world_.demo.demo_a.frames.empty()) {
            enter_playing();
            demo::start_playback(world_.demo, 1);
        } else {
            enter_menu(); // loc_20686
        }
        break;
    case Menu::Result::Kind::MainDemo: // return 5 ('P'reviews/Main Demo -> buffer B)
        // sub_20685 loc_2083e: without MY_DEMO (ds:0xC278 == 0) — return to the title.
        // M11: sub_1efc5 loc_1f150 — for demo B stage 0x14 -> worldalc.dn1 (level 12).
        if (world_.demo.files_loaded && !world_.demo.demo_b.frames.empty()) {
            enter_playing(demo::kDemoBStage);
            demo::start_playback(world_.demo, 2);
        } else {
            enter_menu(); // loc_20686
        }
        break;
    case Menu::Result::Kind::RestoreGame: // return 3 (sub_10a96, M10)
        enter_restore_slot();
        break;
    case Menu::Result::Kind::GameSetup: // 'G' -> sub_109fa (M10)
        enter_game_setup(GameState::Menu);
        break;
    case Menu::Result::Kind::HighScores: // 'H' -> sub_22620 (M9)
        // sub_10e0f: the table window is drawn over the menu frame without a fade.
        highscores_over_menu_ = true;
        highscores_exiting_ = false;
        highscores_fade_ = 0;
        phase_ = GameState::HighScores;
        reset_ui_prompt();
        ui_frame_ = 0;
        if (log_)
            std::cout << "[menu] High scores (sub_22620)\n";
        break;
    }
}

// M8: menu drawing (sub_10e0f): menu screen + palette fade
// (sub_20a89/sub_20916: mask of extinguished indices, M8 part 4).
void Game::draw_menu()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(menu_.palette_mask());
    renderer_->begin_frame();
    menu_.draw(*renderer_);
    renderer_->present();
}

// New-game intro (sub_20685 loc_206d9): after "Start a new game" the original
// extinguishes the screen (sub_20a89), shows badguy.dnx (sub_23cef) with
// Dr. Proton's line (sub_244b7), then duke.dnx (sub_23e48) with Duke's reply
// (sub_24518), fades the palette (sub_208e9) and starts the session.
void Game::enter_intro()
{
    intro_.reset();
    phase_ = GameState::Intro;
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Menu -> Intro (sub_20685 loc_206d9)\n";
}

void Game::update_intro()
{
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    const bool released = input_.pending_break();
    if (!intro_.update(sc, released, gp.any()))
        return;
    // sub_20685 return 1 -> sub_205f5 -> sub_1efc5: game from level 1 +
    // recording to buffer A (ds:0x0098 = 1 -> USERDEMO.DNx, ds:0x03A3 = 0).
    enter_playing();
    demo::start_recording(world_.demo, 1);
    if (log_)
        std::cout << "[game] Intro -> Playing (new game, sub_20685 return 1)\n";
}

void Game::draw_intro()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(intro_.palette_mask());
    renderer_->begin_frame();
    // sub_20a89 before sub_23cef: the menu frame (the screen from which
    // "Start a new game" was chosen) fades out, then badguy.dnx appears (sub_20916).
    if (intro_.menu_fading_out())
        menu_.draw(*renderer_);
    else
        intro_.draw(*renderer_);
    renderer_->present();
}

// M12: episode finale scene (sub_1f2b7). Called from sub_1f664
// loc_204da when ds:0xC293 != 0 instead of the direct jump to loc_20590.
void Game::enter_finale(bool force_tiles)
{
    // sub_114f5(0x0001, 0x86a0): +100000 to the score (at the start of sub_1f2b7).
    hooks::add_score(world_, 0x000186a0u);
    // ds:0xB9DC — Dr. Proton boss data (branch with the END.DN1 splash);
    // ds:0xCC81 — cancel flag (skip the key-release waits).
    const bool with_tiles = force_tiles || world_.spawn.gb9dc != 0;
    finale_.start(with_tiles, world_.spawn.gcc81 != 0);
    phase_ = GameState::Finale;
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] finale (sub_1f2b7): score +100000 -> "
                  << world_.score << (with_tiles ? " (tiles)" : " (no tiles)")
                  << "\n";
}

void Game::update_finale()
{
    const uint8_t sc = input_.take_pending_make();
    const bool released = input_.pending_break();
    const uint8_t last_sc = input_.last_scancode();
    const InputState keys = input_.sample();
    const bool button = keys.fire || keys.jump;
    if (finale_.update(sc, released, last_sc, button)) {
        // sub_1f664 loc_20590: high score/name entry/table -> menu.
        end_session();
        return;
    }
    const int snd = finale_.take_sound_request();
    if (snd >= 0 && audio_ && world_.sound_on)
        sound::play(world_, static_cast<uint16_t>(snd), *audio_);
}

void Game::draw_finale()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(finale_.palette_mask());
    renderer_->begin_frame();
    // The initial fade out (sub_20a89) and the 500-tick wait of the no-boss branch
    // run over the last game frame; afterwards the scene has its own rendering.
    if (finale_.under_game())
        draw_frame();
    else
        finale_.draw(*renderer_);
    renderer_->present();
}

// M8: Menu -> Playing: stage reload (fresh spawn) and start.
// M11/M12: stage — the ds:0x02FA stage: 0 for normal play, 0x14 for demo B
// (sub_1efc5 loc_1f150; table ds:0x03A4).
void Game::enter_playing(uint8_t stage)
{
    enter_stage(stage, /*keep_progress=*/false);
    world_.level_stage = stage; // ds:0x02FA: 0 for normal play, 0x14 for demo B
    world_.secret_requests.clear(); // M12: secret-screen requests from the previous session
    speed_ = data_.speed;
    clock_.reset();
    frame_ = 0;
    menu_frame_ = 0;
    ui_frame_ = 0;
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    screenshot_taken_ = false;
    phase_ = GameState::Playing;
    menu_.set_user_demo_available(world_.demo.user_demo_loaded);
    // M10: sub_205f5 -> sub_10ac1(0x54): start state in savedT.dn1
    // (Game Over / Restart Level restore point).
    write_temp_save();
    if (log_)
        std::cout << "[game] Menu -> Playing (level " << world_.level.number
                  << ", stage " << int(stage) << ")\n";
}

// M8: Playing -> Menu (loop 2: level exit/pause — M10).
void Game::enter_menu()
{
    menu_.reset();
    menu_.set_user_demo_available(world_.demo.user_demo_loaded);
    menu_frame_ = 0;
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    world_.secret_requests.clear(); // M12: secret screens do not survive the session
    phase_ = GameState::Menu;
    if (log_)
        std::cout << "[game] Playing -> Menu\n";
}

// ---------------------------------------------------------------------------
// M9: handling and drawing of screens (over the game frame / on a black background)
// ---------------------------------------------------------------------------

// sub_245fe(2): "Are you sure you want to quit?" dialog. 'Y' (0x15) — exit
// the session (sub_1f664 loc_20568), otherwise return to the game.
void Game::update_exit_confirm()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // 'Y' (or A on the pad) - exit; any other key / B - back to the game.
    if (sc == 0x15 || (sc == 0 && gp.a)) {
        end_session();
        return;
    }
    if (log_)
        std::cout << "[game] exit confirm: no -> continue\n";
    phase_ = GameState::Playing;
    reset_ui_prompt();
}

void Game::draw_exit_confirm()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(0);
    renderer_->begin_frame();
    draw_frame(); // background — the current game frame (sub_245fe draws the window on top)
    draw_quit_dialog(*renderer_, prompt_step_, prompt_pressed_);
    renderer_->present();
}

// sub_2457a (loc_2039e): «You have died / Bringing you back... / Press ENTER».
void Game::update_game_over()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // ENTER (sub_23150: waiting for 0x1c); on the pad - A.
    if (sc != 0x1c && !(sc == 0 && gp.a))
        return;
    // M10: loc_203f2 -> sub_1efc5 -> sub_22a7d(0x554C = 'T'): return to the
    // last main hallway from savedT.dn1; if the file is missing — "Game not
    // found!!" (sub_22a7d) and return to the menu (ds:0x5318 = 1).
    if (restore_slot(save::kSlotTemp))
        return;
    enter_save_not_found(/*from_game_over=*/true);
}

void Game::draw_game_over_screen()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(0);
    renderer_->begin_frame();
    draw_frame(); // background — the last game frame
    draw_game_over(*renderer_, prompt_step_, prompt_pressed_);
    renderer_->present();
}

// sub_11298 + sub_111e4: name entry into the high-score table.
void Game::update_highscore_entry()
{
    ++name_entry_.prompt_step;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    // M13: the keyboard (scan codes) and the pad (an independent channel).
    bool done = false;
    if (sc != 0)
        done = name_entry_key(name_entry_, sc);
    if (gp.any())
        done = name_entry_pad(name_entry_, gp);
    if (!done)
        return;

    scores_insert(data_.highscores, name_entry_.index, name_entry_.score,
                  name_entry_.name);
    if (log_) {
        std::cout << "[game] high score: row " << name_entry_.index << ", "
                  << name_entry_.score << " \"" << name_entry_.name << "\"\n";
    }
    phase_ = GameState::HighScores;
    reset_ui_prompt();
    ui_frame_ = 0;
}

void Game::draw_name_entry_screen()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(0);
    renderer_->begin_frame();
    draw_name_entry(*renderer_, name_entry_);
    renderer_->present();
}

// sub_22620(7) + sub_23150(0x1f, 0x14): high-score table, any key — to the menu.
void Game::update_highscores()
{
    // loc_111cc (exit from 'H' to the menu): sub_20a89 (fade out) -> sub_23b96
    // (title) -> sub_2466c/sub_2419e (window) -> sub_20916 (fade in).
    if (highscores_exiting_) {
        input_.take_gamepad();
        highscores_fade_ = std::min(16, highscores_fade_ + 4);
        if (highscores_fade_ >= 16) {
            highscores_exiting_ = false;
            enter_menu_main();
        }
        return;
    }

    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    if (highscores_over_menu_) {
        highscores_exiting_ = true;
        highscores_fade_ = 0;
        return;
    }
    // Session end (sub_1f664 loc_205ea -> sub_20685 loc_20686 -> sub_10e0f):
    // the screen is cleared (sub_239f4) and the title is shown with a fade in —
    // the menu opens after a key press (loc_10f78).
    enter_menu();
}

void Game::draw_highscores_screen()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(
        highscores_exiting_ ? renderer::fade_out_mask(highscores_fade_) : 0);
    renderer_->begin_frame();
    if (highscores_over_menu_)
        menu_.draw(*renderer_); // sub_22620 draws the window over the menu frame
    draw_scores_table(*renderer_, data_.highscores, prompt_step_, prompt_pressed_);
    renderer_->present();
}

// ---------------------------------------------------------------------------
// M10: pause, hints, sound, help menu, save/load
// ---------------------------------------------------------------------------

// Modal dialog background: the game frame (sub_245fe/sub_21ad2/... draw the
// window over the current screen) or the menu screen (sub_10a96/sub_22a7d/sub_109fa from the menu).
void Game::draw_dialog_background()
{
    if (!renderer_)
        return;
    renderer_->set_palette_mask(0);
    renderer_->begin_frame();
    if (dialog_over_menu_)
        menu_.draw(*renderer_);
    else
        draw_frame();
}

// sub_2466c window (rows, top_row, page) + sub_24096 lines + sub_23150 prompt.
// Columns in data/save_texts.hpp are written for page = 2; in the menu (page = 7)
// the column shifts by page - 2 (in the original column = si = page).
void Game::draw_dialog(int page, int top_row, int rows,
                       const data::MenuTextLine* lines, size_t n,
                       int prompt_col, int prompt_row, bool prompt_pressed)
{
    if (!renderer_)
        return;
    screens::draw_window(*renderer_, page * 8, top_row, rows);
    const int col_delta = page - 2;
    for (size_t i = 0; i < n; ++i) {
        renderer_->draw_text(renderer::FontId::Game, lines[i].text,
                             (int(lines[i].col) + col_delta) * 8,
                             int(lines[i].row) * 8);
    }
    if (prompt_col >= 0) {
        screens::draw_prompt(*renderer_, prompt_step_,
                             prompt_pressed_ || prompt_pressed,
                             prompt_col + col_delta, prompt_row);
    }
}

// sub_21ad2: "Game PAUSED." (P). Logic is not updated while paused.
void Game::enter_pause()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::Paused;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Game PAUSED (sub_21ad2)\n";
}

void Game::update_pause()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // sub_21ad2: the sub_23150 prompt returns on any key (in the original
    // there is then a wait for P release) — resume the game.
    phase_ = GameState::Playing;
    reset_ui_prompt();
}

void Game::draw_pause()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(2, data::kPauseWindowTopRow, data::kPauseWindowRows,
                data::kPauseLines, std::size(data::kPauseLines),
                data::kPausePromptCol, data::kPausePromptRow);
    renderer_->present();
}

// sub_219d0: "Hint toggle" (H). Toggles hint mode (ds:0x0B46) and the 12 hint
// flags (ds:0x5A11..0x5C6A) to 1/0.
void Game::enter_hint_toggle(GameState return_state)
{
    toggle_return_ = return_state;
    if (return_state == GameState::Playing) {
        dialog_over_menu_ = false;
        dialog_page_ = 2;
    }
    const bool on = world_.hint_mode == 0;
    world::set_hint_mode(world_, on);
    phase_ = GameState::HintToggle;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Hint mode " << (on ? "ON" : "OFF") << " (sub_219d0)\n";
}

void Game::update_hint_toggle()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    phase_ = toggle_return_;
    toggle_return_ = GameState::Playing;
    reset_ui_prompt();
}

void Game::draw_hint_toggle()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    screens::draw_window(*renderer_, dialog_page_ * 8,
                         data::kHintWindowTopRow, data::kHintWindowRows);
    const int delta = dialog_page_ - 2;
    const auto line = [&](const data::MenuTextLine& l) {
        renderer_->draw_text(renderer::FontId::Game, l.text,
                             (int(l.col) + delta) * 8, int(l.row) * 8);
    };
    line(data::kHintTitleLine);
    line(world_.hint_mode ? data::kHintOnLine : data::kHintOffLine);
    screens::draw_prompt(*renderer_, prompt_step_, prompt_pressed_,
                         data::kHintPromptCol + delta, data::kHintPromptRow);
    renderer_->present();
}

// sub_21938: "Sound toggle" (S). Toggles ds:0x0097 (PC-speaker on/off).
void Game::enter_sound_toggle(GameState return_state)
{
    toggle_return_ = return_state;
    if (return_state == GameState::Playing) {
        dialog_over_menu_ = false;
        dialog_page_ = 2;
    }
    world_.sound_on = world_.sound_on ? 0 : 1;
    phase_ = GameState::SoundToggle;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Sound " << (world_.sound_on ? "ON" : "OFF")
                  << " (sub_21938)\n";
}

void Game::update_sound_toggle()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    phase_ = toggle_return_;
    toggle_return_ = GameState::Playing;
    reset_ui_prompt();
}

void Game::draw_sound_toggle()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    screens::draw_window(*renderer_, dialog_page_ * 8,
                         data::kSoundWindowTopRow, data::kSoundWindowRows);
    const int delta = dialog_page_ - 2;
    const auto line = [&](const data::MenuTextLine& l) {
        renderer_->draw_text(renderer::FontId::Game, l.text,
                             (int(l.col) + delta) * 8, int(l.row) * 8);
    };
    line(data::kSoundTitleLine);
    line(world_.sound_on ? data::kSoundOnLine : data::kSoundOffLine);
    screens::draw_prompt(*renderer_, prompt_step_, prompt_pressed_,
                         data::kSoundPromptCol + delta, data::kSoundPromptRow);
    renderer_->present();
}

// sub_10cee: "DUKE HELP MENU" (F1): S)ave / I)nstructions / G)ame Setup /
// H)igh scores / F10) Restart Level; Esc/Space/Enter — close.
void Game::enter_help_menu()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::HelpMenu;
    help_item_ = 0; // M13: the gamepad cursor starts at the first item
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Help menu (sub_10cee)\n";
}

void Game::update_help_menu()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;

    // M13: the pad moves the cursor over the 5 items (cyclic); the keyboard
    // hot keys work as in the original and do not depend on the cursor.
    if (gp.up)
        help_item_ = (help_item_ + kHelpItemCount - 1) % kHelpItemCount;
    if (gp.down)
        help_item_ = (help_item_ + 1) % kHelpItemCount;

    int item = -1;
    switch (sc) {
    case 0x01: // Esc
    case 0x39: // Space
    case 0x1c: // Enter -> loc_10e04: close the help menu
        item = kHelpItemCount;
        break;
    case 0x1f: // S)ave a game -> sub_10cc1 (only in main hallways)
        item = 0;
        break;
    case 0x17: // I)nstructions -> sub_227c1 ("Instructions" screen, M12)
        item = 1;
        break;
    case 0x22: // G)ame Setup -> sub_109fa
        item = 2;
        break;
    case 0x23: // H)igh scores -> sub_22620 over the game frame
        item = 3;
        break;
    case 0x44: // F10) Restart Level -> ds:0x0094 -> sub_21dc6
        item = 4;
        break;
    default:
        break; // other keys — help-menu loop (sub_10cee loc_10d34)
    }
    if (item < 0 && gp.a)
        item = help_item_; // the selected item
    if (item < 0 && (gp.b || gp.start))
        item = kHelpItemCount; // close the help menu
    if (item < 0)
        return;

    switch (item) {
    case 0: // S)ave a game (sub_10cc1 -> sub_10ac1)
        prompt_pressed_ = true;
        // The original allowed saving in the main hallways only (sub_22490, an
        // odd stage). The remake saves anywhere in a level
        // (docs/plans/ingame-saves.md); only the transient states are rejected.
        if (can_save())
            enter_save_slot();
        else if (log_)
            std::cout << "[game] save: not allowed in the current state\n";
        break;
    case 1:
        prompt_pressed_ = true;
        enter_instructions();
        break;
    case 2:
        prompt_pressed_ = true;
        enter_game_setup(GameState::HelpMenu);
        break;
    case 3:
        prompt_pressed_ = true;
        enter_help_highscores();
        break;
    case 4:
        prompt_pressed_ = true;
        enter_restart_confirm();
        break;
    default: // loc_10e04: close the help menu
        prompt_pressed_ = true;
        phase_ = GameState::Playing;
        reset_ui_prompt();
        break;
    }
}

void Game::draw_help_menu()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(2, data::kHelpWindowTopRow, data::kHelpWindowRows,
                data::kHelpMenuLines, std::size(data::kHelpMenuLines),
                data::kHelpPromptCol, data::kHelpPromptRow);
    // M13: the gamepad cursor - the OBJECT1 16x16 blinking pointer
    // (sub_23150) to the left of the selected item.
    const int row = data::kHelpMenuLines[kHelpItemFirstLine + help_item_].row;
    screens::draw_prompt_px(*renderer_, prompt_step_, /*pressed=*/false,
                            kMenuCursorCol * 8, row * 8 + kCursorYOffset);
    renderer_->present();
}

void Game::enter_help_highscores()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::HelpHighScores;
    reset_ui_prompt();
    ui_frame_ = 0;
}

void Game::update_help_highscores()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    phase_ = GameState::Playing; // loc_10e04
    reset_ui_prompt();
}

void Game::draw_help_highscores()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_scores_table(*renderer_, data_.highscores, prompt_step_, prompt_pressed_);
    renderer_->present();
}

// sub_21b21(2): «Save a game. ... Choose (1-9):» (sub_10cc1 -> sub_10ac1).
void Game::enter_save_slot()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::SaveSlot;
    slot_choice_ = 1; // M13: the pad slot cursor
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Save a game: choose slot (sub_21b21)\n";
}

void Game::update_save_slot()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    // M13: the pad has no digits - DPAD_UP/DPAD_DOWN cycle the slot 1..9, A
    // confirms it, B cancels (as a non-digit key).
    if (gp.up)
        slot_choice_ = (slot_choice_ + 7) % 9 + 1;
    if (gp.down)
        slot_choice_ = slot_choice_ % 9 + 1;
    if (sc == 0 && !gp.a && !gp.b)
        return; // only the cursor moved

    prompt_pressed_ = true;
    char slot = 0;
    bool ok = false;
    if (sc != 0) {
        if (save::slot_from_scancode(sc, slot) && res_) {
            // sub_10cc1 -> sub_10ac1: write "saved<slot><suffix of the episode>".
            // The snapshot kind is MidLevel: the full in-level state (map,
            // tables, spawn globals) is written (docs/plans/ingame-saves.md).
            ok = save::write_slot(res_->dir(), slot, episode_, world_,
                                  save::SaveKind::MidLevel);
            if (log_) {
                std::cout << "[game] save '"
                          << save::slot_file_name(slot, episode_)
                          << "': " << (ok ? "ok" : "failed") << "\n";
            }
        } else if (log_) {
            std::cout << "[game] save: incorrect number (sc 0x" << std::hex
                      << int(sc) << std::dec << ")\n";
        }
    } else if (gp.a) {
        slot = static_cast<char>('0' + slot_choice_);
        if (res_) {
            ok = save::write_slot(res_->dir(), slot, episode_, world_,
                                  save::SaveKind::MidLevel);
            if (log_) {
                std::cout << "[game] save '"
                          << save::slot_file_name(slot, episode_)
                          << "': " << (ok ? "ok" : "failed") << "\n";
            }
        }
    } else if (log_) {
        std::cout << "[game] save: cancelled (B)\n";
    }
    enter_save_result(ok);
}

void Game::draw_save_slot()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(2, data::kSaveSlotWindowTopRow, data::kSaveSlotWindowRows,
                data::kSaveSlotLines, std::size(data::kSaveSlotLines),
                data::kSaveSlotPromptCol, data::kSaveSlotPromptRow);
    draw_slot_choice();
    renderer_->present();
}

// M13: the slot chosen by the pad (the digit after "Choose (1-9):").
void Game::draw_slot_choice()
{
    if (!renderer_)
        return;
    const int delta = dialog_page_ - 2;
    const char digit[2] = {static_cast<char>('0' + slot_choice_), '\0'};
    renderer_->draw_text(renderer::FontId::Game, digit,
                         (kSlotChoiceCol + delta) * 8, kSlotChoiceRow * 8);
}

// sub_21619 (success) / sub_21677 (error); waiting for ENTER.
void Game::enter_save_result(bool ok)
{
    save_result_ok_ = ok;
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::SaveResult;
    reset_ui_prompt();
    ui_frame_ = 0;
}

void Game::update_save_result()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // sub_21619/sub_21677: waiting for ENTER; on the pad - A.
    if (sc != 0x1c && !(sc == 0 && gp.a))
        return;
    // Success: sub_21619 -> loc_10e04 (help menu closed, return to the game).
    // Error: sub_21677 -> loc_10d05 (back to the help menu).
    phase_ = save_result_ok_ ? GameState::Playing : GameState::HelpMenu;
    reset_ui_prompt();
}

void Game::draw_save_result()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    if (save_result_ok_)
        draw_dialog(2, data::kSaveOkWindowTopRow, data::kSaveOkWindowRows,
                    data::kSaveOkLines, std::size(data::kSaveOkLines),
                    data::kSaveOkPromptCol, data::kSaveOkPromptRow);
    else
        draw_dialog(2, data::kSaveFailWindowTopRow, data::kSaveFailWindowRows,
                    data::kSaveFailLines, std::size(data::kSaveFailLines),
                    data::kSaveFailPromptCol, data::kSaveFailPromptRow);
    renderer_->present();
}

// sub_22490(2): «You can only save a game in the main hallways.»
void Game::enter_save_not_allowed()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::SaveNotAllowed;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] save: only in the main hallways (sub_22490)\n";
}

void Game::update_save_not_allowed()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    phase_ = GameState::HelpMenu; // sub_10cee loc_10d05
    reset_ui_prompt();
}

void Game::draw_save_not_allowed()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(2, data::kSaveNotAllowedWindowTopRow, data::kSaveNotAllowedWindowRows,
                data::kSaveNotAllowedLines, std::size(data::kSaveNotAllowedLines),
                data::kSaveNotAllowedPromptCol, data::kSaveNotAllowedPromptRow);
    renderer_->present();
}

// sub_21dc6: "RESTART the level(Y/N)?" (F10 / help menu). 'Y' -> loc_203f2
// (restore savedT.dn1), otherwise return to the game.
void Game::enter_restart_confirm()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::RestartConfirm;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Restart level confirm (sub_21dc6)\n";
}

void Game::update_restart_confirm()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // 'Y' (or A on the pad) -> loc_203f2: sub_1efc5 -> sub_22a7d(0x54)
    if (sc == 0x15 || (sc == 0 && gp.a)) {
        if (restore_slot(save::kSlotTemp))
            return;
        enter_save_not_found(/*from_game_over=*/true);
        return;
    }
    phase_ = GameState::Playing; // loc_20376: continue the game
    reset_ui_prompt();
}

void Game::draw_restart_confirm()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(2, data::kRestartWindowTopRow, data::kRestartWindowRows,
                data::kRestartLines, std::size(data::kRestartLines),
                data::kRestartPromptCol, data::kRestartPromptRow);
    renderer_->present();
}

// sub_109fa: GAME SETUP (from the help menu — page 2, from the main menu — page 7).
// S/H open the sound/hint toggle (return to GameSetup); J/K — joystick and
// key remap (sub_109df/sub_248e9) outside M10.
void Game::enter_game_setup(GameState return_state)
{
    dialog_return_ = return_state;
    dialog_over_menu_ = (return_state == GameState::Menu);
    dialog_page_ = dialog_over_menu_ ? 7 : 2;
    phase_ = GameState::GameSetup;
    setup_item_ = 0; // M13: the gamepad cursor starts at the first item
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] GAME SETUP (sub_109fa, page " << dialog_page_ << ")\n";
}

void Game::update_game_setup()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;

    // M13: the pad moves the cursor over the 4 items (cyclic); the keyboard
    // hot keys work as in the original and do not depend on the cursor.
    if (gp.up)
        setup_item_ = (setup_item_ + kSetupItemCount - 1) % kSetupItemCount;
    if (gp.down)
        setup_item_ = (setup_item_ + 1) % kSetupItemCount;

    int item = -1;
    switch (sc) {
    case 0x24: // J)oystick mode (sub_109df) — no joystick in the remake
        item = 0;
        break;
    case 0x25: // K)eyboard mode (sub_248e9) — key remap (M12)
        item = 1;
        break;
    case 0x1f: // S)ound toggle (sub_21938) — return to Game Setup
        item = 2;
        break;
    case 0x23: // H)int toggle (sub_219d0) — return to Game Setup
        item = 3;
        break;
    case 0x1c: // Enter
    case 0x01: // Esc
    case 0x39: // Space -> exit Game Setup
        item = kSetupItemCount;
        break;
    default:
        break;
    }
    if (item < 0 && gp.a)
        item = setup_item_; // the selected item
    if (item < 0 && (gp.b || gp.start))
        item = kSetupItemCount; // exit Game Setup
    if (item < 0)
        return;

    switch (item) {
    case 0:
        if (log_)
            std::cout << "[game] game setup: joystick mode (not supported)\n";
        break;
    case 1:
        prompt_pressed_ = true;
        enter_key_remap();
        break;
    case 2:
        enter_sound_toggle(GameState::GameSetup);
        break;
    case 3:
        enter_hint_toggle(GameState::GameSetup);
        break;
    default: // exit Game Setup
        prompt_pressed_ = true;
        phase_ = dialog_return_;
        dialog_return_ = GameState::Playing;
        if (phase_ == GameState::Menu) {
            dialog_over_menu_ = false;
            dialog_page_ = 2;
        }
        reset_ui_prompt();
        break;
    }
}

void Game::draw_game_setup()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(dialog_page_, data::kGameSetupWindowTopRow, data::kGameSetupWindowRows,
                data::kGameSetupLines, std::size(data::kGameSetupLines),
                data::kGameSetupPromptCol, data::kGameSetupPromptRow);
    // M13: the gamepad cursor - the OBJECT1 16x16 blinking pointer
    // (sub_23150) to the left of the selected item (the column shifts with
    // the page, as the text lines do).
    const int delta = dialog_page_ - 2;
    const int row = data::kGameSetupLines[kSetupItemFirstLine + setup_item_].row;
    screens::draw_prompt_px(*renderer_, prompt_step_, /*pressed=*/false,
                            (kMenuCursorCol + delta) * 8,
                            row * 8 + kCursorYOffset);
    renderer_->present();
}

// sub_10a96/sub_21b8d(7): restore-slot selection over the main menu.
void Game::enter_restore_slot()
{
    dialog_over_menu_ = true;
    dialog_page_ = 7;
    phase_ = GameState::RestoreSlot;
    slot_choice_ = 1; // M13: the pad slot cursor
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[menu] Restore an old game: choose slot (sub_10a96)\n";
}

void Game::update_restore_slot()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    // M13: the pad has no digits - DPAD_UP/DPAD_DOWN cycle the slot 1..9, A
    // loads it, B returns to the main menu (as a non-digit key).
    if (gp.up)
        slot_choice_ = (slot_choice_ + 7) % 9 + 1;
    if (gp.down)
        slot_choice_ = slot_choice_ % 9 + 1;
    if (sc == 0 && !gp.a && !gp.b)
        return; // only the cursor moved

    prompt_pressed_ = true;
    char slot = 0;
    if (sc != 0) {
        if (!save::slot_from_scancode(sc, slot)) {
            // sub_20685 loc_20822: not a digit 1..9 -> return to the main menu.
            dialog_over_menu_ = false;
            dialog_page_ = 2;
            phase_ = GameState::Menu;
            reset_ui_prompt();
            return;
        }
    } else if (gp.a) {
        slot = static_cast<char>('0' + slot_choice_);
    } else { // B - cancel: back to the main menu
        dialog_over_menu_ = false;
        dialog_page_ = 2;
        phase_ = GameState::Menu;
        reset_ui_prompt();
        return;
    }
    if (restore_slot(slot))
        return; // phase_ = Playing
    // sub_22a7d: file missing -> "Game not found!!" over the slot-select window.
    enter_save_not_found(/*from_game_over=*/false, /*over_restore_slot=*/true);
}

void Game::draw_restore_slot()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    draw_dialog(7, data::kRestoreSlotWindowTopRow, data::kRestoreSlotWindowRows,
                data::kRestoreSlotLines, std::size(data::kRestoreSlotLines),
                data::kRestoreSlotPromptCol, data::kRestoreSlotPromptRow);
    draw_slot_choice();
    renderer_->present();
}

// sub_22a7d: "Game not found!!" (window sub_2466c(1, 2, 7), ds:0x37D7); any
// key -> ds:0x5318 = 1 -> return to the menu.
void Game::enter_save_not_found(bool from_game_over, bool over_restore_slot)
{
    dialog_over_menu_ = !from_game_over;
    save_not_found_over_restore_ = over_restore_slot;
    phase_ = GameState::SaveNotFound;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Game not found!! (sub_22a7d)\n";
}

void Game::update_save_not_found()
{
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    enter_menu();
}

void Game::draw_save_not_found()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    // sub_22a7d draws the message over the current screen without redrawing the
    // background (sub_1efc5 draws nothing before the call): from the menu, under
    // the "Game not found!!" window the slot-select window sub_21b8d remains,
    // its cursor — in the final frame (the key is already pressed).
    if (save_not_found_over_restore_) {
        draw_dialog(7, data::kRestoreSlotWindowTopRow, data::kRestoreSlotWindowRows,
                    data::kRestoreSlotLines, std::size(data::kRestoreSlotLines),
                    data::kRestoreSlotPromptCol, data::kRestoreSlotPromptRow,
                    /*prompt_pressed=*/true);
    }
    // sub_2466c(1, 2, 7) — window at page = 7 (x = 56); sub_24096(row 5, col 7).
    draw_dialog(7, data::kNotFoundWindowTopRow, data::kNotFoundWindowRows,
                data::kNotFoundLines, std::size(data::kNotFoundLines),
                /*prompt_col=*/-1, /*prompt_row=*/0);
    renderer_->present();
}

// ---------------------------------------------------------------------------
// M12: "Instructions" screen (sub_227c1/sub_224db) and "KEYBOARD MODE" (sub_248e9)
// ---------------------------------------------------------------------------

namespace {

const char* key_name_for(uint8_t sc)
{
    return (sc < data::kKeyNameCount) ? data::kKeyNames[sc] : "";
}

constexpr loaders::ControlAction kRemapActions[6] = {
    loaders::ControlAction::Up,   loaders::ControlAction::Down,
    loaders::ControlAction::Left, loaders::ControlAction::Right,
    loaders::ControlAction::Fire, loaders::ControlAction::Jump,
};

} // namespace

// sub_227c1: the instructions screen from the help menu (F1 -> I).
void Game::enter_instructions()
{
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    phase_ = GameState::Instructions;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] Instructions (sub_227c1)\n";
}

void Game::update_instructions()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // sub_227c1 -> loc_10e04: help menu closed, return to the game.
    phase_ = GameState::Playing;
    reset_ui_prompt();
}

void Game::draw_instructions()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    // sub_23638(page): window border frame x = page*8, top_row = 1, rows = 9.
    screens::draw_window(*renderer_, dialog_page_ * 8,
                         data::kInstructionsWindowTopRow,
                         data::kInstructionsWindowRows);
    // sub_24096(row 3, col = page, ds:0x376C) — the title.
    renderer_->draw_text(renderer::FontId::Game, data::kInstructionsTitleLine.text,
                         dialog_page_ * 8,
                         int(data::kInstructionsTitleLine.row) * 8);
    // sub_224db: lines rows 4..20, col = page+1.
    const int col = dialog_page_ + 1;
    for (size_t i = 0; i < std::size(data::kInstructionsLines); ++i) {
        renderer_->draw_text(renderer::FontId::Game, data::kInstructionsLines[i],
                             col * 8,
                             (data::kInstructionsFirstRow + int(i)) * 8);
    }
    screens::draw_prompt(*renderer_, prompt_step_, prompt_pressed_,
                         data::kInstructionsPromptCol, data::kInstructionsPromptRow);
    renderer_->present();
}

// sub_248e9: «KEYBOARD MODE» (Game Setup -> K).
void Game::enter_key_remap()
{
    // dialog_page_ (2/7) and dialog_over_menu_ are inherited from GameSetup;
    // return — back to GameSetup (sub_109fa loc_10a91).
    phase_ = GameState::KeyRemap;
    remap_capture_ = false;
    remap_action_ = 0;
    reset_ui_prompt();
    ui_frame_ = 0;
    if (log_)
        std::cout << "[game] KEYBOARD MODE (sub_248e9, page " << dialog_page_ << ")\n";
}

void Game::apply_remap_action(int action, uint8_t scancode)
{
    if (action < 0 || action >= 6)
        return;
    data_.controls.scan[static_cast<size_t>(kRemapActions[action])] = scancode;
    input_.set_controls(data_.controls);
    if (log_) {
        std::cout << "[game] key remap: action " << action << " -> 0x"
                  << std::hex << int(scancode) << std::dec << "\n";
    }
}

void Game::update_key_remap()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    if (sc == 0) {
        // M13: the pad has no keys to remap - A/B act as ESC (exit to Game
        // Setup / cancel the capture), the other buttons are ignored.
        if (!gp.a && !gp.b)
            return;
        if (!remap_capture_) {
            phase_ = GameState::GameSetup;
            remap_capture_ = false;
            reset_ui_prompt();
            return;
        }
        remap_capture_ = false;
        reset_ui_prompt();
        return;
    }
    if (!remap_capture_) {
        // loc_24974: ESC (0x01) — exit back to Game Setup.
        if (sc == 0x01) {
            phase_ = GameState::GameSetup;
            remap_capture_ = false;
            reset_ui_prompt();
            return;
        }
        // loc_24983: keys 1..6 (scancodes 0x02..0x07) — action selection.
        if (sc >= 0x02 && sc <= 0x07) {
            remap_action_ = int(sc) - 0x02;
            remap_capture_ = true;
            reset_ui_prompt();
            return;
        }
        return; // other keys — loop again (loc_248f5)
    }
    // New-key capture mode (sub_2304f).
    if (sc == 0x01) { // ESC — cancel, back to action selection
        remap_capture_ = false;
        reset_ui_prompt();
        return;
    }
    apply_remap_action(remap_action_, sc);
    remap_capture_ = false;
    reset_ui_prompt();
}

void Game::draw_key_remap()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    // sub_2466c(page, 3, 7): x = page*8, top_row = 3, rows = 7.
    screens::draw_window(*renderer_, dialog_page_ * 8,
                         data::kKeyRemapWindowTopRow,
                         data::kKeyRemapWindowRows);
    const int delta = dialog_page_ - 2;
    const int col = dialog_page_ + 1;
    // sub_24b83: title row 7 col = page, labels row 9..14 col = page+1.
    renderer_->draw_text(renderer::FontId::Game, data::kKeyRemapHeaderLine.text,
                         dialog_page_ * 8,
                         int(data::kKeyRemapHeaderLine.row) * 8);
    for (const data::MenuTextLine& l : data::kKeyRemapLabels) {
        renderer_->draw_text(renderer::FontId::Game, l.text,
                             (int(l.col) + delta) * 8, int(l.row) * 8);
    }
    // sub_2222d: current action keys (ds:0x02F4..0x02F9), col = page+0x11.
    const int name_col = data::kKeyRemapNameColBase + delta;
    for (int i = 0; i < 6; ++i) {
        const uint8_t sc =
            data_.controls.scan[static_cast<size_t>(kRemapActions[i])];
        renderer_->draw_text(renderer::FontId::Game, key_name_for(sc),
                             name_col * 8, (9 + i) * 8);
    }
    if (!remap_capture_) {
        // sub_248e9: lines 15,16,20 col = page+1, prompt (page+0x0E, 0x10).
        const data::MenuTextLine lines[3] = {
            data::kKeyRemapPromptLine1, data::kKeyRemapPromptLine2,
            data::kKeyRemapPromptLine3};
        for (const data::MenuTextLine& l : lines) {
            renderer_->draw_text(renderer::FontId::Game, l.text,
                                 (int(l.col) + delta) * 8, int(l.row) * 8);
        }
        screens::draw_prompt(*renderer_, prompt_step_, prompt_pressed_,
                             data::kKeyRemapPromptColBase + delta,
                             data::kKeyRemapPromptRow);
    } else {
        // Key capture: lines 18/19 col = page+1, prompt (page+0x10, 0x13).
        const int action = std::clamp(remap_action_, 0, 5);
        renderer_->draw_text(renderer::FontId::Game,
                             data::kKeyRemapActionLines[action][0],
                             col * 8, data::kKeyRemapActionLineRow0 * 8);
        renderer_->draw_text(renderer::FontId::Game,
                             data::kKeyRemapActionLines[action][1],
                             col * 8, (data::kKeyRemapActionLineRow0 + 1) * 8);
        screens::draw_prompt(*renderer_, prompt_step_, prompt_pressed_,
                             data::kKeyRemapCapturePromptColBase + delta,
                             data::kKeyRemapCapturePromptRow);
    }
    renderer_->present();
}

// ---------------------------------------------------------------------------
// M12: secret screens — "Secret Tip" (sub_21778..sub_223f9) and level
// notes (sub_1ba88)
// ---------------------------------------------------------------------------

// Entering a secret screen. The original opens it directly in the object handler:
// sub_21778..sub_223f9 — sub_109b2(0x19) + window sub_2466c(2,3,2) + 4 lines
// sub_24096 (rows 7..10, col 3) + prompt sub_23150(0x1a,0x0a), waiting for
// ENTER (ds:0xA0FA == 0x1c); sub_1ba88 — window sub_2466c(2,1,3) + 4 lines of
// stage notes + "Press ENTER:" (ds:0x08AE) + prompt sub_23150(0x1a,0x08),
// without sound.
void Game::enter_secret_dialog(data::SecretScreen id)
{
    secret_screen_ = id;
    dialog_over_menu_ = false;
    dialog_page_ = data::kSecretWindowPage;
    phase_ = GameState::SecretDialog;
    reset_ui_prompt();
    ui_frame_ = 0;
    // Screen sound (sub_109b2(0x19)); sub_1ba88 has none. Frame events
    // accumulated before the request are played in the same order as in the original.
    if (audio_ && world_.sound_on && id != data::SecretScreen::NotesScreen) {
        world_.sounds.push(0x19);
        sound::drain_events(world_, *audio_);
    }
    if (log_) {
        std::cout << "[game] Secret screen id=" << int(id) << " (sub_"
                  << (id == data::SecretScreen::NotesScreen ? "1ba88)" : "22198+)")
                  << "\n";
    }
}

void Game::update_secret_dialog()
{
    ++prompt_step_;
    const uint8_t sc = input_.take_pending_make();
    const platform::GamepadState gp = input_.take_gamepad();
    if (sc == 0 && !gp.any())
        return;
    prompt_pressed_ = true;
    // waiting for ENTER (ds:0xA0FA != 0x1c — loop again); on the pad - A.
    if (sc != 0x1c && !(sc == 0 && gp.a))
        return;
    // Other keys, as in the original, do not close the screen.
    // The next request of the same frame (the original after returning from the screen
    // continues the handler walk) — we show it too.
    if (world_.secret_requests.count > 0) {
        const uint8_t id = world_.secret_requests.pop_front();
        enter_secret_dialog(static_cast<data::SecretScreen>(id));
        return;
    }
    phase_ = GameState::Playing;
    reset_ui_prompt();
}

void Game::draw_secret_dialog()
{
    if (!renderer_)
        return;
    draw_dialog_background();
    if (secret_screen_ == data::SecretScreen::NotesScreen) {
        // sub_1ba88: sub_2466c(2, 1, 3); stage-notes lines ds:0x02FA —
        // rows 3..6, col 3; "Press ENTER:" (ds:0x08AE) row 8; prompt
        // sub_23150(0x1a, 0x08).
        screens::draw_window(*renderer_, dialog_page_ * 8,
                             data::kNotesWindowTopRow, data::kNotesWindowRows);
        const char* const* lines =
            data::stage_notes(static_cast<int>(world_.level_stage));
        for (int i = 0; i < 4; ++i) {
            renderer_->draw_text(renderer::FontId::Game, lines[i],
                                 data::kNotesCol * 8,
                                 (data::kNotesFirstRow + i) * 8);
        }
        renderer_->draw_text(renderer::FontId::Game, data::kNotesEnterLine,
                             data::kNotesCol * 8, data::kNotesEnterRow * 8);
        screens::draw_prompt(*renderer_, prompt_step_, prompt_pressed_,
                             data::kNotesPromptCol, data::kNotesPromptRow);
    } else {
        const data::SecretTipDef* tip = data::find_secret_tip(secret_screen_);
        draw_dialog(dialog_page_, data::kSecretWindowTopRow,
                    data::kSecretWindowRows,
                    tip ? tip->lines : nullptr, tip ? tip->count : size_t(0),
                    data::kSecretPromptCol, data::kSecretPromptRow);
    }
    renderer_->present();
}

// The remake feature (docs/plans/ingame-saves.md): a save is allowed anywhere
// in a level, not only in the main hallways (the original: sub_22490, an odd
// stage). Only the transient states are rejected: there is nothing sensible to
// restore from a snapshot taken in the middle of them.
bool Game::can_save() const
{
    if (!world_.level.loaded)
        return false;
    if (world_.death_anim != 0 || world_.timers.hud_counter == 0)
        return false; // the death animation / Game Over (ds:0x03A1, ds:0x4ED4)
    if (world_.spawn.g0436 != 0)
        return false; // the level exit is in progress (ds:0x0436)
    if (world_.spawn.gc293 != 0)
        return false; // the episode finale (ds:0xC293)
    if (world_.lift_flag != 0)
        return false; // the boss escape scene (ds:0x5002, sub_1bf05)
    if (world_.demo.play_mode != 0)
        return false; // a demo playback (ds:0xC683)
    if (world_.level_stage > duke::data::kFinalStage)
        return false; // the demo B service stage 0x14 (sub_1efc5 loc_1f150)
    return true;
}

// M10: sub_10ac1(0x54) — temporary slot savedT.dn1 (sub_205f5 at session
// start and sub_1f664 loc_20084 when entering a hallway level).
void Game::write_temp_save()
{
    if (!res_)
        return;
    // The temporary slot is the "last main hallway" snapshot (the original
    // semantics), so it is written as SaveKind::Hallway.
    const bool ok = save::write_slot(res_->dir(), save::kSlotTemp, episode_,
                                     world_, save::SaveKind::Hallway);
    if (!ok && log_) {
        std::cout << "[game] warning: cannot write "
                  << save::slot_file_name(save::kSlotTemp, episode_) << "\n";
    }
}

// M11/M12: sub_2060c (quit via Quit from the menu / window close):
//   sub_1e8c7/sub_1e922 — write USERDEMO.DNx (buffer A, ds:0x040E) and
//   MY_DEMO.DNx (buffer B, ds:0x0410): uint16 limit + 0x4268-byte buffer;
//   sub_226fb — write HIGHS.DNx (10 entries "%lu" + "%s\n");
//   sub_2293f — write KEYS.DNx (6 layout scancodes, M12).
void Game::save_session_files()
{
    if (!res_)
        return;
    const bool demos_ok = demo::save_buffers(*res_, world_.demo);
    const bool highs_ok = res_->save_highscores(data_.highscores);
    // M12: sub_2293f — write KEYS.DNx (6 layout scancodes).
    const bool keys_ok = res_->save_controls(data_.controls);
    if (log_) {
        std::cout << "[game] quit: demos " << (demos_ok ? "saved" : "FAILED")
                  << ", highscores " << (highs_ok ? "saved" : "FAILED")
                  << ", keys " << (keys_ok ? "saved" : "FAILED") << "\n";
    }
}

// M10: sub_1efc5 -> sub_22a7d: restore state from a slot + resources
// of the saved level (backdrops for the tile bank).
// The slot is looked up with the suffix of the episode of the session; the
// episode stored in the file is the authoritative tag and is returned in the
// header (docs/plans/ingame-saves.md).
bool Game::restore_slot(char slot)
{
    if (!res_)
        return false;
    std::array<loaders::SpriteSet, 2> bd{};
    save::SaveHeader header;
    if (!save::restore_slot(*res_, slot, world_, bd, header))
        return false;

    backdrops_ = std::move(bd);
    if (renderer_) {
        renderer_->update_tile_bank(make_tile_bank(data_, backdrops_));
        renderer_->set_palette_mask(0);
    }
    sound::reset(world_);
    // sub_1f664 loc_203f2: ds:0x03A1 = 0, ds:0x0436 = 0; sub_20685: ds:0x0098 = 0.
    world_.death_anim = 0;
    world_.spawn.g0436 = 0;
    world_.demo.record_mode = 0;
    world_.demo.play_mode = 0;
    world_.secret_requests.clear(); // a transitional field, never restored from a save

    speed_ = data_.speed;
    clock_.reset();
    frame_ = 0;
    menu_frame_ = 0;
    ui_frame_ = 0;
    dialog_over_menu_ = false;
    dialog_page_ = 2;
    screenshot_taken_ = false;
    phase_ = GameState::Playing;
    menu_.set_user_demo_available(world_.demo.user_demo_loaded);

    if (log_) {
        std::cout << "[game] restore '"
                  << save::slot_file_name(slot, header.episode)
                  << "': episode " << int(header.episode)
                  << (header.kind == save::SaveKind::MidLevel ? " (mid-level)" : " (hallway)")
                  << ", level " << world_.level.number << " (stage "
                  << int(world_.level_stage) << ", score=" << world_.score
                  << ", health=" << world_.timers.hud_counter << ")\n";
    }
    return true;
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

void Game::run(uint64_t max_frames)
{
    uint64_t tick_acc = 0; // analog of ds:0x02FB
    const auto start = std::chrono::steady_clock::now();

    while (!app_.quit_requested() && !quit_) {
        app_.pump_events();
        if (app_.quit_requested()) {
            // M11: window close — like Quit from the menu (sub_2060c): save
            // the demo buffers and the high-score table.
            save_session_files();
            break;
        }
        if (quit_) {
            break; // Quit from the menu: files are already written in save_session_files()
        }

        // M6: 144.226 Hz ticks set the frame period; the PC-speaker (sub_22EDC)
        // schedules notes in the audio thread with sample precision.
        const uint64_t dt = clock_.consume_ticks();
        tick_acc += dt;

        const uint64_t need = static_cast<uint64_t>(speed_) + duke::data::kBaseFrameTicks;
        if (tick_acc < need) {
            // Analog of loc_1f6b1: wait for ticks, but do not spin the 144 Hz loop —
            // sleep until an SDL event or the frame is ready.
            app_.wait_events_or_timeout(platform::Clock::ms_until_ticks(tick_acc, need));
            continue;
        }
        tick_acc = 0; // like memoryASet16(ds, 0x02FB, 0)

        // Diagnostic screenshot: the last frame with --frames N, otherwise the first.
        const auto maybe_screenshot = [&](uint64_t ui_frames) {
            if (!screenshot_path_.empty() && !screenshot_taken_
                && (max_frames == 0 || ui_frames >= max_frames)) {
                renderer_->save_screenshot(screenshot_path_.c_str());
                screenshot_taken_ = true;
            }
        };

        if (phase_ == GameState::Menu && renderer_) {
            // M8: menu — its own frame (input + drawing), no game logic.
            // If the menu started the game (S/Enter/Space item or a demo), the
            // menu frame is not drawn in this frame: the next frame — Playing.
            update_menu();
            if (quit_)
                break;
            if (phase_ == GameState::Menu) {
                draw_menu();
                ++menu_frame_;
                maybe_screenshot(menu_frame_);
            }
        } else if (phase_ == GameState::Playing && renderer_) {
            // M3: input is sampled once per frame (KEYS.DNx -> InputState).
            const InputState keys = input_.sample();
            const UpdateResult r = update_frame(keys);
            if (r == UpdateResult::DemoEnd) {
                // M8 part 2 / M11: demo playback finished (buffer
                // exhausted, level end, lives 0 — loc_205ea -> sub_20685):
                // reset the modes (ds:0xC683 = 0, ds:0x0098 = 0) and return to the menu.
                world_.demo.play_mode = 0;
                world_.demo.record_mode = 0;
                input_.take_pending_make();
                input_.take_gamepad();
                enter_menu();
                continue;
            }
            if (r == UpdateResult::GameOver) {
                input_.take_pending_make();
                input_.take_gamepad();
                enter_game_over();
                continue;
            }
            if (r == UpdateResult::Finale) {
                // sub_1f664 loc_204da -> sub_1f2b7 (episode finale scene).
                input_.take_pending_make();
                input_.take_gamepad();
                enter_finale();
                continue;
            }
            if (r == UpdateResult::SessionEnd) {
                input_.take_pending_make();
                input_.take_gamepad();
                end_session();
                continue;
            }
            if (r == UpdateResult::SecretDialog) {
                // M12: secret screen on the request of an object handler; the key
                // pressed in this frame is swallowed (like the ds:0xA0FA reset).
                const uint8_t id = world_.secret_requests.pop_front();
                input_.take_pending_make();
                input_.take_gamepad();
                enter_secret_dialog(static_cast<data::SecretScreen>(id));
                continue;
            }

            // M10/M9: service keys of Playing (sub_1f664): P — pause
            // (sub_21ad2), H — hints (sub_219d0), S — sound (sub_21938),
            // F1 — help menu (sub_10cee), F10 — Restart Level (sub_21dc6,
            // even stages only), Esc/Q — quit (sub_245fe). In demo mode
            // S/F1/F10/quit are unavailable (as in the original).
            const uint8_t sc = input_.take_pending_make();
            const platform::GamepadState gp = input_.take_gamepad();
            const bool in_demo = world_.demo.play_mode != 0;
            if (sc != 0 || gp.any()) {
                if (sc == 0x19) { // P — pause
                    enter_pause();
                    continue;
                }
                if (sc == 0x23) { // H — hint toggle
                    enter_hint_toggle(GameState::Playing);
                    continue;
                }
                // M11: sub_1f664 loc_204bf: any other key during
                // demo playback interrupts the demo (loc_2051f -> loc_205ea).
                if (in_demo) {
                    world_.demo.play_mode = 0;
                    enter_menu();
                    continue;
                }
                if (sc == 0x1f) { // S — sound
                    enter_sound_toggle(GameState::Playing);
                    continue;
                }
                if (sc == 0x3b || gp.select) { // F1 / Select — help menu
                    enter_help_menu();
                    continue;
                }
                if (sc == 0x44) { // F10 — Restart Level
                    if (world_.level_stage % 2 == 0) {
                        enter_restart_confirm();
                        continue;
                    }
                }
                if (sc == 0x01 || sc == 0x10 || gp.start) { // Esc/Q/Start — quit
                    enter_exit_confirm();
                    continue;
                }
            }

            // M6: frame sound events -> sub_109B2 priorities
            // (M10: ds:0x0097 — sound off, the PC-speaker is silent).
            if (audio_ && world_.sound_on)
                sound::drain_events(world_, *audio_);

            renderer_->begin_frame();
            draw_frame();
            maybe_screenshot(frame_);
            renderer_->present();
        } else if (renderer_ && phase_ != GameState::Boot) {
            // M9: ExitConfirm / GameOver / HighScoreEntry / HighScores screens.
            // If handling changed the phase — the new screen's frame is drawn in
            // the next iteration.
            const GameState before = phase_;
            switch (phase_) {
            case GameState::ExitConfirm:
                update_exit_confirm();
                if (phase_ == before)
                    draw_exit_confirm();
                break;
            case GameState::GameOver:
                update_game_over();
                if (phase_ == before)
                    draw_game_over_screen();
                break;
            case GameState::HighScoreEntry:
                update_highscore_entry();
                if (phase_ == before)
                    draw_name_entry_screen();
                break;
            case GameState::HighScores:
                update_highscores();
                if (phase_ == before)
                    draw_highscores_screen();
                break;
            // --- new-game intro (sub_20685 loc_206d9) ----------------------
            case GameState::Intro:
                update_intro();
                if (phase_ == before)
                    draw_intro();
                break;
            // --- M12: episode finale scene (sub_1f2b7) --------------------
            case GameState::Finale:
                update_finale();
                if (phase_ == before)
                    draw_finale();
                break;
            // --- M10: pause, service dialogs, save/load ---------
            case GameState::Paused:
                update_pause();
                if (phase_ == before)
                    draw_pause();
                break;
            case GameState::HintToggle:
                update_hint_toggle();
                if (phase_ == before)
                    draw_hint_toggle();
                break;
            case GameState::SoundToggle:
                update_sound_toggle();
                if (phase_ == before)
                    draw_sound_toggle();
                break;
            case GameState::HelpMenu:
                update_help_menu();
                if (phase_ == before)
                    draw_help_menu();
                break;
            case GameState::HelpHighScores:
                update_help_highscores();
                if (phase_ == before)
                    draw_help_highscores();
                break;
            case GameState::SaveSlot:
                update_save_slot();
                if (phase_ == before)
                    draw_save_slot();
                break;
            case GameState::SaveResult:
                update_save_result();
                if (phase_ == before)
                    draw_save_result();
                break;
            case GameState::SaveNotAllowed:
                update_save_not_allowed();
                if (phase_ == before)
                    draw_save_not_allowed();
                break;
            case GameState::RestartConfirm:
                update_restart_confirm();
                if (phase_ == before)
                    draw_restart_confirm();
                break;
            case GameState::GameSetup:
                update_game_setup();
                if (phase_ == before)
                    draw_game_setup();
                break;
            case GameState::RestoreSlot:
                update_restore_slot();
                if (phase_ == before)
                    draw_restore_slot();
                break;
            case GameState::SaveNotFound:
                update_save_not_found();
                if (phase_ == before)
                    draw_save_not_found();
                break;
            // --- M12: help-menu instructions and key remap ---------
            case GameState::Instructions:
                update_instructions();
                if (phase_ == before)
                    draw_instructions();
                break;
            case GameState::KeyRemap:
                update_key_remap();
                if (phase_ == before)
                    draw_key_remap();
                break;
            // --- M12: secret screens ---------------------------------------
            case GameState::SecretDialog:
                update_secret_dialog();
                if (phase_ == before)
                    draw_secret_dialog();
                break;
            default:
                break;
            }
            if (phase_ == before) {
                ++ui_frame_;
                maybe_screenshot(ui_frame_);
            }
        }

        if (max_frames != 0
            && (frame_ >= max_frames || menu_frame_ >= max_frames
                || ui_frame_ >= max_frames)) {
            break;
        }
    }

    const double elapsed_s =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    if (frame_ > 0) {
        std::cout << "[game] frames=" << frame_ << " elapsed=" << elapsed_s
                  << "s avg_fps=" << (static_cast<double>(frame_) / elapsed_s)
                  << " speed=" << speed_ << "\n";
    } else {
        std::cout << "[game] exited before first frame (elapsed=" << elapsed_s << "s)\n";
    }
}

} // namespace duke::game
