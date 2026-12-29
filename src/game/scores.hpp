#pragma once
// ============================================================================
// scores.hpp — M9: high score table, name entry, and Game Over/quit screens.
//
// Original correspondence:
//   sub_11298  process_high_score_entry — finding a place in the table (first
//              8 rows), shifting down (0x4FA2/0x5008, 10 rows), window
//              sub_2466c(5,2,7), sound, dialog sub_22cd7 and name entry;
//   sub_111e4  read_text_input          — character-by-character name entry
//              (A-Z, space, Backspace, Enter) + hint sub_23150;
//   sub_22620  draw_hud_menu_lines      — high score table (8 rows);
//   sub_2457a  Game Over                — "You have died..." + ENTER;
//   sub_245fe  game quit dialog         — "Are you sure you want to quit?".
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "loaders/highscores_loader.hpp"
#include "platform/gamepad.hpp"

namespace duke::renderer {
class Renderer;
}

namespace duke::game {

// sub_11298: row index (0..7) for a new score result.
// The result goes into row i if it is strictly greater than entry[i].score
// (original: dx > [68fa] or dx == [68fa] and ax < [68f8] -> continue).
// Returns -1 if the result does not qualify for the table.
int scores_qualify_index(const loaders::HighScores& hs, uint32_t score);

// sub_11298: inserting the result into row index (0..9) with a downward shift
// (name — up to 10 characters, 11-byte buffer ds:0x5008 + i*11).
void scores_insert(loaders::HighScores& hs, int index, uint32_t score,
                   std::string_view name);

// sub_111e4: name entry state.
struct NameEntry {
    int index = -1;        // table row (di from sub_11298)
    uint32_t score = 0;    // result (ds:0x68FA:0x68F8)
    std::string name;      // entered name (up to 10 characters)
    int prompt_step = 0;   // hint animation sub_23150
    bool pressed = false;  // ENTER pressed -> final hint frame
    bool pad = false;      // M13: the pad was used (the pending letter is drawn)
    int pad_letter = 0;    // M13: the pending letter 0..25 ('A'..'Z')
};

// sub_111e4: PC set 1 scan code -> name character ('A'..'Z', ' '), 0 = not a character.
char name_entry_char(uint8_t sc);

// sub_111e4: processing one make scan code. Returns true on ENTER
// (entry finished, name in st.name).
bool name_entry_key(NameEntry& st, uint8_t sc);

// M13: the gamepad in the name entry (an independent channel, the pad is not
// turned into scan codes): DPAD_UP/DPAD_DOWN cycle the pending letter A..Z,
// SELECT appends it to the name, B deletes the last character (as
// Backspace), A finishes the entry (as ENTER). Returns true when the entry
// is finished (name in st.name).
bool name_entry_pad(NameEntry& st, const platform::GamepadState& gp);

// --- drawing M9 screens (logical 320x200) ------------------------------

// sub_11298 + sub_22cd7 + sub_111e4: name entry window.
void draw_name_entry(renderer::Renderer& r, const NameEntry& st);

// sub_22620(7): high score table window (8 rows) + hint.
void draw_scores_table(renderer::Renderer& r, const loaders::HighScores& hs,
                       int prompt_step, bool prompt_pressed);

// sub_2457a: "You have died / Bringing you back..." window + hint.
void draw_game_over(renderer::Renderer& r, int prompt_step, bool prompt_pressed);

// sub_245fe(2): "Are you sure you want to quit?" window over the game frame.
void draw_quit_dialog(renderer::Renderer& r, int prompt_step, bool prompt_pressed);

} // namespace duke::game
