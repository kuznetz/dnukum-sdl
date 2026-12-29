#pragma once
// ============================================================================
// game.hpp — main loop and session state machine.
//
// Frame order repeats sub_1f664 (docs/remake-plan.md, 5.3, 6.1, 6.2):
//   * tick = 144.226 Hz, frame = every (speed + 9)-th tick (ds:0x4ED0 + 9);
//   * the game thread keeps the tick counter tick_acc (analog of ds:0x02FB),
//     waits for it to accumulate and resets it to 0 before the frame
//     (analog of loc_1f6b1);
//   * there is no 144.226 Hz tick loop in the game thread; the PC-speaker
//     thread (M6) is separate.
//
// M0: Boot loads resources, then transitions to Menu (M8) or Playing.
// M1: renderer::Renderer (palette, atlases, SDL_RenderTexture).
// M2: loading worldal1, view background (sub_11e1f) + HUD skeleton.
// M3: InputState (KEYS.DNx), pacing speed+9, speed change via ','/'.' keys.
// M7: dynamic HUD Playing (score/indicators/weapon/icons) — hud::draw_hud.
// M8: Menu (contour 2): frontend sub_20685/sub_10e0f — navigation and
//     transitions.
// M9: LevelTransition (ds:0x0436, ds:0x02FA, sub_1ed50/sub_1efc5), death
//     (ds:0xD4BF, animation ds:0x03A1), GameOver (sub_2457a), name entry
//     (sub_11298/sub_111e4) and the high score table (sub_22620/sub_22d91).
// M10: pause (sub_21ad2), hints (sub_219d0), sound (sub_21938), help menu
//     (sub_10cee), Game Setup (sub_109fa), save/load saved?.dn1
//     (sub_10ac1/sub_22a7d, game/save.{hpp,cpp}), restore after
//     Game Over / F10 from savedT.dn1 (ds:0x03A3, ds:0x554C).
// M11: demo modes (sub_1f664, sub_1e7e1/sub_1e859, sub_1e8c7/sub_1e922,
//     sub_2060c) and writing high scores HIGHS.DNx (sub_226fb) when exiting
//     via Quit; demo B (MY_DEMO) at stage 0x14 -> worldalc.dn1 (sub_1efc5);
//     demo interruption by key/zero lives (loc_204bf).
// M12: secret screens — "Secret Tip" (sub_21778..sub_223f9) and level notes
//     (sub_1ba88): SecretDialog state on handler request
//     (WorldState::secret_request), texts — data/secret_texts.hpp.
// ============================================================================

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "data/menu_texts.hpp"
#include "data/secret_texts.hpp"
#include "game/boot.hpp"
#include "game/finale.hpp"
#include "game/intro.hpp"
#include "game/menu.hpp"
#include "game/scores.hpp"
#include "platform/clock.hpp"
#include "platform/input.hpp"
#include "platform/sdl_app.hpp"
#include "world/state.hpp"

namespace duke::renderer {
class Renderer;
}
namespace duke::platform {
class Audio;
}

namespace duke::loaders {
class ResourceDir;
}

namespace duke::game {

enum class GameState {
    Boot,
    Menu,           // M8 (contour 2): frontend (sub_20685/sub_10e0f)
    Intro,          // sub_20685 loc_206d9: new game intro (badguy/duke)
    Playing,
    Finale,         // sub_1f2b7: episode finale scene (after ds:0xC293)
    ExitConfirm,    // M9: sub_245fe(2) — quit dialog over the game frame
    GameOver,       // M9: sub_2457a — "You have died..." + ENTER
    HighScoreEntry, // M9: sub_11298/sub_111e4 — name entry into the high score table
    HighScores,     // M9: sub_22620 — high score table

    // --- M10: pause, utility dialogs, save/load -----------------
    Paused,          // sub_21ad2: "Game PAUSED." (P, 0x19)
    HintToggle,      // sub_219d0: "Hint toggle" (H, 0x23)
    SoundToggle,     // sub_21938: "Sound toggle" (S, 0x1F)
    HelpMenu,        // sub_10cee: "DUKE HELP MENU" (F1, 0x3B)
    HelpHighScores,  // sub_22620 from the help menu (over the game frame)
    SaveSlot,        // sub_21b21: "Save a game. ... Choose (1-9):"
    SaveResult,      // sub_21619 (ok) / sub_21677 (fail)
    SaveNotAllowed,  // sub_22490: "You can only save a game in the main hallways."
    RestartConfirm,  // sub_21dc6: "RESTART the level(Y/N)?" (F10)
    GameSetup,       // sub_109fa: GAME SETUP (J/K/S/H)
    RestoreSlot,     // sub_10a96/sub_21b8d: restore slot selection
    SaveNotFound,    // sub_22a7d: "Game not found!!"

    // --- M12: instructions from the help menu and key remapping ---------------
    Instructions,    // sub_227c1/sub_224db: screen "Instructions" (F1 -> I)
    KeyRemap,        // sub_248e9: "KEYBOARD MODE" (Game Setup -> K)

    // --- M12: secret screens ------------------------------------------------
    SecretDialog,    // sub_21778..sub_223f9 "Secret Tip" / sub_1ba88 notes
};

class Game {
public:
    explicit Game(platform::SdlApp& app);
    ~Game();

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Boot state: loading EpisodeAssets/config/high scores, level 1,
    // atlases and tile bank; then transition to Menu (M8) or Playing.
    void boot(const BootConfig& cfg);

    // Main loop. max_frames = 0 — unlimited; otherwise exit after N frames.
    void run(uint64_t max_frames = 0);

    // Diagnostics/golden tests (M2/M3): save a frame and/or set the camera.
    void set_screenshot_path(std::string path) { screenshot_path_ = std::move(path); }
    void set_camera(uint16_t x, uint16_t y);

    // M8: start from the menu (default) or straight into the game (contour 1).
    void start_in_menu(bool in_menu) { start_in_menu_ = in_menu; }

    // Diagnostics (--level): auto-start level 1..12 (skip menu).
    // 0 — normal start at stage 0 (level 1).
    void set_start_level(int level) { start_level_ = level; }

    // Diagnostics/golden tests (M8/M9): open the specified screen without
    // key navigation. Menu: "title", "main", "credits", "story", "story2"..,
    // "ordering", "ordering2", "nodemo", "quit"; M9: "highscores",
    // "nameentry", "gameover", "quitdialog", "transition" (transition to level 2).
    // Empty string — normal start.
    void set_menu_screen(std::string name) { menu_screen_ = std::move(name); }

    GameState state() const { return phase_; }
    const BootData& data() const { return data_; }
    const world::WorldState& world() const { return world_; }
    uint64_t frames_rendered() const { return frame_; }

private:
    // Result of a game frame (sub_1f664).
    enum class UpdateResult {
        Frame,       // normal frame, continue the game
        DemoEnd,     // demo exhausted/interrupted -> menu (loc_205ea)
        GameOver,    // M9: ds:0x4ED4 == 0, animation ds:0x03A1 reached 0x1E
        SessionEnd,  // M9: session finished -> record/table/menu
        SecretDialog,// M12: a handler requested a secret screen (secret_request)
        Finale,      // M12: ds:0xC293 != 0 -> finale scene sub_1f2b7
    };

    // M9: level transition (sub_1f664 loc_1fcf5) when ds:0x0436 == 1.
    UpdateResult level_transition();
    // M9/M12: loading stage ds:0x02FA (level by the ds:0x03A4 table);
    // keep_progress — preserve the score (ds:0x68F8:0x68FA) and lives (ds:0x4ED4),
    // as sub_1ed50 does on transition.
    void enter_stage(int stage, bool keep_progress);
    // M9: session end (sub_1f664 loc_20590): record -> name entry -> table.
    void end_session();
    void begin_name_entry(int index, uint32_t score);
    void enter_game_over();
    void enter_exit_confirm();
    void enter_menu_main(); // M9: return to the main menu (Main)
    void reset_ui_prompt();

    UpdateResult update_frame(const world::InputState& keys);
    void draw_frame(); // M2: view background (sub_11e1f) + HUD skeleton
    void update_menu();  // M8: menu input handling (sub_10cee)
    void draw_menu();    // M8: menu drawing (sub_10e0f)
    // New game intro (sub_20685 loc_206d9): badguy.dnx/duke.dnx + lines
    // (sub_23cef/sub_244b7/sub_23e48/sub_24518); then enter_playing().
    void enter_intro();
    void update_intro();
    void draw_intro();
    // M12: episode finale scene (sub_1f2b7): END.DN1 splash, lines,
    // "TO BE CONTINUED", Ordering information; then end_session() (loc_20590).
    // force_tiles — --finale diagnostics: the ds:0xB9DC != 0 branch regardless
    // of the current level (a normal call gets the branch from WorldState).
    void enter_finale(bool force_tiles = false);
    void update_finale();
    void draw_finale();
    // M8: Menu -> Playing transition; M11/M12: stage — stage ds:0x02FA (demo B —
    // stage 0x14 -> worldalc by the ds:0x03A4/sub_1efc5 loc_1f150 table).
    void enter_playing(uint8_t stage = 0);
    void enter_menu();    // M8: Playing -> Menu transition
    void apply_menu_screen(); // M8/M9 diagnostics: --menu-screen

    // M9: handling/drawing the ExitConfirm/GameOver/HighScoreEntry/HighScores
    // screens.
    void update_exit_confirm();
    void draw_exit_confirm();
    void update_game_over();
    void draw_game_over_screen();
    void update_highscore_entry();
    void draw_name_entry_screen();
    void update_highscores();
    void draw_highscores_screen();

    // --- M10: pause, utility dialogs, save/load -----------------
    // Dialog background (game frame or menu screen) + window sub_2466c,
    // lines sub_24096 (columns in data/save_texts.hpp are set for page=2,
    // in the menu page=7) and hint cursor sub_23150.
    void draw_dialog_background();
    // prompt_pressed = true — the sub_23150 cursor in the final frame (the key
    // is already pressed), independent of prompt_pressed_.
    void draw_dialog(int page, int top_row, int rows,
                     const data::MenuTextLine* lines, size_t n,
                     int prompt_col, int prompt_row, bool prompt_pressed = false);

    void enter_pause();      void update_pause();      void draw_pause();
    void enter_hint_toggle(GameState return_state);
    void update_hint_toggle(); void draw_hint_toggle();
    void enter_sound_toggle(GameState return_state);
    void update_sound_toggle(); void draw_sound_toggle();
    void enter_help_menu();  void update_help_menu();  void draw_help_menu();
    void enter_help_highscores();
    void update_help_highscores(); void draw_help_highscores();
    void enter_save_slot();  void update_save_slot();  void draw_save_slot();
    // M13: the slot chosen by the pad (the digit after "Choose (1-9):").
    void draw_slot_choice();
    void enter_save_result(bool ok);
    void update_save_result(); void draw_save_result();
    void enter_save_not_allowed();
    void update_save_not_allowed(); void draw_save_not_allowed();
    void enter_restart_confirm();
    void update_restart_confirm(); void draw_restart_confirm();
    void enter_game_setup(GameState return_state);
    void update_game_setup(); void draw_game_setup();
    void enter_restore_slot();
    void update_restore_slot(); void draw_restore_slot();
    // over_restore_slot — the sub_22a7d window is drawn over the slot
    // selection window sub_21b8d (the original does not redraw the background).
    void enter_save_not_found(bool from_game_over, bool over_restore_slot = false);
    void update_save_not_found(); void draw_save_not_found();

    // --- M12: sub_227c1 (Instructions) and sub_248e9 (key remapping) ---
    void enter_instructions();
    void update_instructions(); void draw_instructions();
    void enter_key_remap();
    void update_key_remap(); void draw_key_remap();
    // Apply a new key to an action (0..5: up,down,left,right,fire,jump).
    void apply_remap_action(int action, uint8_t scancode);

    // --- M12: secret screens (data/secret_texts.hpp) ------------------------
    void enter_secret_dialog(data::SecretScreen id);
    void update_secret_dialog();
    void draw_secret_dialog();

    // The remake feature (docs/plans/ingame-saves.md): saving is allowed
    // anywhere in a level (the original allowed the main hallways only,
    // sub_22490); only the transient states are rejected: the death animation,
    // the level exit, the finale, the boss escape, the demo playback and the
    // demo B stage 0x14.
    bool can_save() const;
    // M10: temporary save savedT.dn1 (sub_10ac1(0x54)).
    void write_temp_save();
    // M11: sub_2060c — writing USERDEMO/MY_DEMO (sub_1e8c7/sub_1e922) and
    // HIGHS.DNx (sub_226fb) when exiting via Quit from the menu.
    void save_session_files();
    // M10: restore a slot (sub_22a7d); true — the state was restored
    // and phase_ = Playing.
    bool restore_slot(char slot);

    platform::SdlApp& app_;
    platform::Clock clock_;
    BootData data_;
    // M10: the episode tag in the save and the slot file suffix; the episode
    // stored in a save file is authoritative on restore (docs/plans/ingame-saves.md).
    loaders::Episode episode_ = loaders::Episode::One;
    std::unique_ptr<loaders::ResourceDir> res_;
    std::array<loaders::SpriteSet, 2> backdrops_{}; // dropA/dropB (IgnoreMask)
    world::WorldState world_;
    std::unique_ptr<renderer::Renderer> renderer_;
    std::unique_ptr<platform::Audio> audio_; // M6: PC-speaker (SDL3 audio)
    platform::Input input_;
    Menu menu_;                    // M8: menu state
    Intro intro_;                  // new game intro (sub_20685 loc_206d9)
    Finale finale_;                // M12: episode finale scene (sub_1f2b7)
    uint16_t speed_ = 0; // ds:0x4ED0 (changed by the ','/'.' keys)
    GameState phase_ = GameState::Boot;
    uint64_t frame_ = 0;
    uint64_t menu_frame_ = 0;   // M8: menu frames (for --frames/--screenshot)
    uint64_t ui_frame_ = 0;     // M9: M9 screen frames (for --frames/--screenshot)
    std::string screenshot_path_;
    bool screenshot_taken_ = false;
    bool start_in_menu_ = true; // M8: true = Menu after Boot, false = Playing (contour 1)
    int start_level_ = 0;       // diagnostics (--level): auto-start level 1..12
    std::string menu_screen_;   // M8/M9 diagnostics: screen (--menu-screen)
    bool log_ = false;          // Boot/transitions summary
    bool quit_ = false;         // quit request (M8: EXIT/Quit from the menu)

    // M9: hint sub_23150 on the GameOver/HighScores/ExitConfirm screens.
    int prompt_step_ = 0;
    bool prompt_pressed_ = false;
    NameEntry name_entry_;      // M9: name entry (sub_111e4)

    // M9: high score table. From the menu ('H') the window is drawn over the
    // menu frame (sub_22620 does not clear the screen), exit — via fade
    // out/in (loc_111cc); after session end the background is black
    // (sub_239f4), return — title (sub_20685).
    bool highscores_over_menu_ = false;
    bool highscores_exiting_ = false; // a fade out is in progress before returning to the menu
    int highscores_fade_ = 0;         // fade out step 0..16

    // M10: pause/save dialog state.
    GameState dialog_return_ = GameState::Playing; // return from GameSetup
    GameState toggle_return_ = GameState::Playing; // return from Hint/Sound toggle
    int dialog_page_ = 2;           // original si: 2 in game, 7 in the menu (x = page*8)
    bool dialog_over_menu_ = false; // dialog background — the menu screen, not the game frame
    bool save_result_ok_ = false;   // sub_21619 (true) / sub_21677 (false)
    // sub_22a7d from the slot selection window: the "Game not found!!" window
    // is drawn over the sub_21b8d window, not over a "clean" menu.
    bool save_not_found_over_restore_ = false;

    // M12: key remapping (sub_248e9): action selection 1..6 (ds:0x02F4..)
    // and new-key capture mode (sub_2304F).
    bool remap_capture_ = false;
    int remap_action_ = 0; // 0..5: up, down, left, right, fire, jump

    // M13: the gamepad cursor of the HelpMenu and GameSetup windows (the
    // item index) and the slot choice 1..9 of SaveSlot/RestoreSlot (the pad
    // has no digit keys).
    int help_item_ = 0;
    int setup_item_ = 0;
    int slot_choice_ = 1;

    // M12: opened secret screen (SecretDialog): hint or stage notes.
    data::SecretScreen secret_screen_ = data::SecretScreen::None;
};

} // namespace duke::game
