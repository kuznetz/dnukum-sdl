#pragma once
// ============================================================================
// screens.hpp — common elements of the original dialog screens (M8/M9).
//
// Repeating the primitives the original uses both in the frontend (M8) and in
// high scores/GameOver/quit dialog (M9):
//   sub_2466c  window frame from border tiles 0x3220..0x3320 (13 tiles wide,
//              height rows+1 tiles, x = page*8, y = top_row*16);
//   sub_24096  text line (column/row in 8x8 character cells, FONT1+FONT2);
//   sub_23150  blinking hint cursor: 16x16 OBJECT1 sprites #35..39
//              (offset 0x3520 + n*0xA0); frames 0..3 — animation, 4 — after
//              key press; coordinates — column/row (col*8, row*8).
// ============================================================================

#include <cstddef>
#include <cstdint>

#include "data/menu_texts.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"

namespace duke::game::screens {

// Window frame sub_2466c: 13 border tiles, top row top_row (y =
// top_row*16), bottom — top_row + rows; x = page * 8.
inline constexpr int kWindowCols = 13;
inline constexpr uint16_t kTileBody = 0x3220;
inline constexpr uint16_t kTileTopLeft = 0x3240;
inline constexpr uint16_t kTileTopRight = 0x3260;
inline constexpr uint16_t kTileBottomLeft = 0x3280;
inline constexpr uint16_t kTileBottomRight = 0x32A0;
inline constexpr uint16_t kTileLeftSide = 0x32C0;
inline constexpr uint16_t kTileRightSide = 0x32E0;
inline constexpr uint16_t kTileTop = 0x3300;
inline constexpr uint16_t kTileBottom = 0x3320;

// sub_23150: hint cursor (OBJECT1 #35..39, offset 0x3520 + n*0xA0).
inline constexpr uint16_t kPromptOffset = 0x3520;
inline constexpr int kPromptAnimFrames = 4;

inline void draw_window(renderer::Renderer& r, int x, int top_row, int rows)
{
    const int y0 = top_row * 16;
    const int x_last = x + (kWindowCols - 1) * 16;

    // Top frame.
    r.draw_tile(renderer::TileRef{kTileTopLeft}, x, y0);
    for (int c = 1; c < kWindowCols - 1; ++c)
        r.draw_tile(renderer::TileRef{kTileTop}, x + c * 16, y0);
    r.draw_tile(renderer::TileRef{kTileTopRight}, x_last, y0);

    // Sides and background of inner rows.
    for (int rr = 1; rr < rows; ++rr) {
        const int y = y0 + rr * 16;
        r.draw_tile(renderer::TileRef{kTileLeftSide}, x, y);
        for (int c = 1; c < kWindowCols - 1; ++c)
            r.draw_tile(renderer::TileRef{kTileBody}, x + c * 16, y);
        r.draw_tile(renderer::TileRef{kTileRightSide}, x_last, y);
    }

    // Bottom frame.
    const int yb = y0 + rows * 16;
    r.draw_tile(renderer::TileRef{kTileBottomLeft}, x, yb);
    for (int c = 1; c < kWindowCols - 1; ++c)
        r.draw_tile(renderer::TileRef{kTileBottom}, x + c * 16, yb);
    r.draw_tile(renderer::TileRef{kTileBottomRight}, x_last, yb);
}

// sub_24096: row/column in 8x8 character cells (x = col*8, y = row*8).
inline void draw_lines(renderer::Renderer& r, const data::MenuTextLine* lines, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        r.draw_text(renderer::FontId::Game, lines[i].text,
                    lines[i].col * 8, lines[i].row * 8);
}

// Hint frame sub_23150: 0..3 — animation, 4 — final (after press).
inline int prompt_frame(int step, bool pressed)
{
    if (pressed)
        return kPromptAnimFrames;
    return step % kPromptAnimFrames;
}

// sub_23150: the blinking cursor sprite at pixel coordinates. The menu cursor
// is drawn from the top of the item text row (y = row * 8): the 16x16 sprite
// then reads aligned with the 8 px text of the item.
inline void draw_prompt_px(renderer::Renderer& r, int step, bool pressed, int x, int y)
{
    const int frame = prompt_frame(step, pressed);
    if (frame < 0)
        return;
    const uint16_t offset = static_cast<uint16_t>(kPromptOffset + frame * 0xA0);
    r.draw_sprite(renderer::object_bank_sprite(offset), x, y);
}

// sub_23150: hint at position (col, row) in 8x8 character cells.
inline void draw_prompt(renderer::Renderer& r, int step, bool pressed, int col, int row)
{
    draw_prompt_px(r, step, pressed, col * 8, row * 8);
}

} // namespace duke::game::screens
