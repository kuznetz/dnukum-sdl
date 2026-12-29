#include "game/scores.hpp"

#include <algorithm>
#include <iterator>
#include <string>

#include "data/menu_texts.hpp"
#include "data/scores_texts.hpp"
#include "game/screens.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"

namespace duke::game {

namespace {

// PC set 1 scan codes that sub_111e4 accepts as name characters.
constexpr uint8_t kScBackspace = 0x0E;
constexpr uint8_t kScEnter = 0x1C;
constexpr uint8_t kScSpace = 0x39;

} // namespace

char name_entry_char(uint8_t sc)
{
    // sub_111e4: three scan code ranges (0x10..0x19, 0x1E..0x26, 0x2C..0x32)
    // + space 0x39; the ds:0x00A1 table (7 bytes per scan code) gives the
    // character in uppercase.
    if (sc >= 0x10 && sc <= 0x19) {
        static constexpr char kRow[] = "QWERTYUIOP";
        return kRow[sc - 0x10];
    }
    if (sc >= 0x1E && sc <= 0x26) {
        static constexpr char kRow[] = "ASDFGHJKL";
        return kRow[sc - 0x1E];
    }
    if (sc >= 0x2C && sc <= 0x32) {
        static constexpr char kRow[] = "ZXCVBNM";
        return kRow[sc - 0x2C];
    }
    if (sc == kScSpace)
        return ' ';
    return 0;
}

bool name_entry_key(NameEntry& st, uint8_t sc)
{
    if (sc == 0)
        return false;
    st.prompt_step = 0;
    if (sc == kScEnter) {
        st.pressed = true;
        return true;
    }
    if (sc == kScBackspace) {
        if (!st.name.empty())
            st.name.pop_back();
        return false;
    }
    const char ch = name_entry_char(sc);
    // Original: entry of up to 10 characters (si < 0x0a; 11-byte buffer with NUL).
    if (ch != 0 && st.name.size() < size_t(data::kNameMaxLen))
        st.name.push_back(ch);
    return false;
}

bool name_entry_pad(NameEntry& st, const platform::GamepadState& gp)
{
    if (!gp.any())
        return false;
    st.pad = true;
    st.prompt_step = 0;
    if (gp.a) { // A — the entry is finished (as ENTER)
        st.pressed = true;
        return true;
    }
    if (gp.b) { // B — delete the last character (as Backspace)
        if (!st.name.empty())
            st.name.pop_back();
        return false;
    }
    if (gp.up) // DPAD_UP/DPAD_DOWN — the pending letter A..Z (cyclic)
        st.pad_letter = (st.pad_letter + 25) % 26;
    if (gp.down)
        st.pad_letter = (st.pad_letter + 1) % 26;
    if (gp.select && st.name.size() < size_t(data::kNameMaxLen)) {
        // SELECT — append the pending letter to the name.
        st.name.push_back(static_cast<char>('A' + st.pad_letter));
    }
    return false;
}

int scores_qualify_index(const loaders::HighScores& hs, uint32_t score)
{
    // sub_11298: di = 0..7; the entry does not qualify if entry_score > score
    // (or equal and the low word of the table >= the result) — continue.
    const int n = std::min(data::kHighScoresRows, loaders::kHighScoreCount);
    for (int di = 0; di < n; ++di) {
        if (score > hs.entries[static_cast<size_t>(di)].score)
            return di;
    }
    return -1;
}

void scores_insert(loaders::HighScores& hs, int index, uint32_t score,
                   std::string_view name)
{
    if (index < 0 || index >= loaders::kHighScoreCount)
        return;
    // sub_11298: shift down (si = 10..di+1: entry[si] = entry[si-1]).
    // In the remake the table has 10 rows (0..9), shift to the last.
    for (int si = loaders::kHighScoreCount - 1; si > index; --si) {
        hs.entries[static_cast<size_t>(si)] = hs.entries[static_cast<size_t>(si - 1)];
    }
    loaders::HighScoreEntry& e = hs.entries[static_cast<size_t>(index)];
    e.score = score;
    e.name.assign(name.substr(0, std::min(name.size(), size_t(data::kNameMaxLen))));
}

void draw_name_entry(renderer::Renderer& r, const NameEntry& st)
{
    // sub_11298: sub_2466c(5, 2, 7) — a window 5 tiles high starting at row 2,
    // x = page 7 -> 56.
    screens::draw_window(r, 56, 2, 5);
    screens::draw_lines(r, data::kHighScoreEntryLines,
                        std::size(data::kHighScoreEntryLines));
    // sub_111e4: entered characters — from column 14, row 11.
    if (!st.name.empty()) {
        r.draw_text(renderer::FontId::Game, st.name,
                    data::kNameEntryCol * 8, data::kNameEntryRow * 8);
    }
    // Hint sub_23150(col = 15 + len, row = 11).
    const int col = data::kNameEntryPromptCol + static_cast<int>(st.name.size());
    screens::draw_prompt(r, st.prompt_step, st.pressed, col, data::kNameEntryRow);
    // M13: the pending letter of the pad — right after the hint cursor.
    if (st.pad && !st.pressed && st.name.size() < size_t(data::kNameMaxLen)) {
        const char pending[2] = {static_cast<char>('A' + st.pad_letter), '\0'};
        r.draw_text(renderer::FontId::Game, pending, (col + 1) * 8,
                    data::kNameEntryRow * 8);
    }
}

void draw_scores_table(renderer::Renderer& r, const loaders::HighScores& hs,
                       int prompt_step, bool prompt_pressed)
{
    // sub_22620(7): sub_23638(7) — a window 9 tiles high starting at row 1 (x=56).
    screens::draw_window(r, 56, data::kHighScoresWindowTopRow, data::kHighScoresWindowRows);
    r.draw_text(renderer::FontId::Game, data::kHighScoresTitle,
                data::kHighScoresTitleCol * 8, data::kHighScoresTitleRow * 8);

    const int rows = std::min(data::kHighScoresRows, loaders::kHighScoreCount);
    for (int si = 0; si < rows; ++si) {
        const int row = data::kHighScoresFirstRow + si * 2;
        const int y = row * 8;
        // sub_265f0(10, ..., si+1) + sub_24096 — place number.
        const std::string place = std::to_string(si + 1);
        r.draw_text(renderer::FontId::Game, place, data::kHighScoresPlaceCol * 8, y);
        r.draw_text(renderer::FontId::Game, data::kHighScoresDot,
                    data::kHighScoresDotCol * 8, y);
        // sub_265f0(10, ...) — score.
        const auto& e = hs.entries[static_cast<size_t>(si)];
        const std::string score = std::to_string(e.score);
        r.draw_text(renderer::FontId::Game, score, data::kHighScoresScoreCol * 8, y);
        // sub_24096(ds:0x5008 + si*11) — name.
        r.draw_text(renderer::FontId::Game, e.name, data::kHighScoresNameCol * 8, y);
    }
    screens::draw_prompt(r, prompt_step, prompt_pressed,
                         data::kHighScoresPromptCol, data::kHighScoresPromptRow);
}

void draw_game_over(renderer::Renderer& r, int prompt_step, bool prompt_pressed)
{
    // sub_1f664 loc_2039e: sub_2466c(2, 1, 2) + sub_2457a.
    screens::draw_window(r, data::kGameOverWindowX, data::kGameOverWindowTopRow,
                         data::kGameOverWindowRows);
    screens::draw_lines(r, data::kGameOverLines, std::size(data::kGameOverLines));
    screens::draw_prompt(r, prompt_step, prompt_pressed,
                         data::kGameOverPromptCol, data::kGameOverPromptRow);
}

void draw_quit_dialog(renderer::Renderer& r, int prompt_step, bool prompt_pressed)
{
    // sub_245fe(2): sub_2466c(1, 5, 2) + 2 lines + hint.
    screens::draw_window(r, data::kGameQuitWindowX, data::kGameQuitWindowTopRow,
                         data::kGameQuitWindowRows);
    screens::draw_lines(r, data::kGameQuitLines, std::size(data::kGameQuitLines));
    screens::draw_prompt(r, prompt_step, prompt_pressed,
                         data::kGameQuitPromptCol, data::kGameQuitPromptRow);
}

} // namespace duke::game
