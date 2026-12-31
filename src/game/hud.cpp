#include "game/hud.hpp"

#include <algorithm>
#include <cstdio>

#include "data/tables.hpp"
#include "world/state.hpp"
#include "world/world.hpp"

namespace duke::game {
namespace {

struct Blit {
    uint16_t src; // the offset of the tile in the A400 bank (border:
                  // 0x3000..0x35FF)
    uint16_t dst; // the offset of the destination in the VGA plane
                  // (row*40 + byte_x)
};

void apply_blit(renderer::Renderer& r, const Blit& b)
{
    const int y = int(b.dst) / int(world::kScreenRowBytes);
    const int bx = int(b.dst) % int(world::kScreenRowBytes);
    r.draw_tile(renderer::TileRef{b.src}, bx * 8, y);
}

// sub_23282: the constant blits after the loops.
constexpr Blit kBorderConst[] = {
    {0x3080, 0x0000},
    {0x31C0, 0x141C}, {0x31C0, 0x065C}, {0x31C0, 0x0C9C},
    {0x30A0, 0x001C}, {0x30C0, 0x1B9C}, {0x30E0, 0x1B80},
    {0x3340, 0x1B8B}, {0x3360, 0x1B8D}, {0x3380, 0x1B8F}, {0x33A0, 0x1B91},
};

// sub_23399: the blits before the loop of the right edge.
constexpr Blit kPanelPre[] = {
    {0x3080, 0x0000},
    {0x30A0, 0x001C}, {0x30C0, 0x1B9C}, {0x30E0, 0x1B80},
    {0x3100, 0x001E}, {0x3100, 0x0020}, {0x3100, 0x0022}, {0x3100, 0x0024},
    {0x3120, 0x0026}, {0x3160, 0x1BA6},
};

// sub_23399: the blits after the loop of the right edge.
constexpr Blit kPanelPost[] = {
    {0x3100, 0x141E}, {0x3100, 0x0C9E}, {0x3100, 0x1420}, {0x3100, 0x0CA0},
    {0x3100, 0x1422}, {0x3100, 0x0CA2}, {0x3100, 0x1424}, {0x3100, 0x0CA4},
    {0x31E0, 0x1426}, {0x31E0, 0x0CA6},
    {0x3100, 0x1B9E}, {0x3100, 0x1BA0}, {0x3100, 0x1BA2}, {0x3100, 0x1BA4},
    {0x3100, 0x065E}, {0x3480, 0x0660}, {0x34A0, 0x0662}, {0x3100, 0x0664},
    {0x34C0, 0x0020}, {0x34E0, 0x0022},
    {0x33C0, 0x141F}, {0x33E0, 0x1421}, {0x3400, 0x1423},
    {0x3420, 0x0C9F}, {0x3440, 0x0CA1}, {0x3460, 0x0CA3},
    {0x31E0, 0x0666},
};

// sub_10424: object_bank_sprite() - see the renderer/types.hpp.

// sub_23069: the number -> the decimal string (sub_265d0/sub_2651f) -> the
// glyphs (sub_1053c) of the font ds:0x6B54 (font1+font2; the glyph '0' =
// the sprite 26, the step 8 px).
// The right edge of the field - the byte x_end_byte, the row
// y = y_units * 8.
void draw_number(renderer::Renderer& r, int y_units, int x_end_byte,
                 uint32_t value)
{
    char buf[16];
    int len = 0;
    // The original at the zero score fills the 8-digit field "00000000"
    // (sub_23069(10'000'000) + sub_23069(0)) and then redraws the number
    // over the right part - equivalent to the leading zeros up to 8 digits.
    if (value < 100000000u)
        len = std::snprintf(buf, sizeof(buf), "%08u", value);
    else
        len = std::snprintf(buf, sizeof(buf), "%u", value);
    if (len <= 0)
        return;

    const int y = y_units * 8;
    for (int i = 0; i < len; ++i) {
        const int digit = int(buf[i] - '0');
        if (digit < 0 || digit > 9)
            continue;
        const int xb = x_end_byte - (len - 1) + i;
        r.draw_sprite(renderer::SpriteRef{renderer::AtlasId::Font1,
                                          static_cast<uint16_t>(26 + digit)},
                      xb * 8, y);
    }
}

// sub_114f5: the 32-bit score ds:0x68F8 (lo) : ds:0x68FA (hi) in the 8-digit
// field: y = 3*8 = 24, the right edge - the byte 0x25 (px 296..303).
void draw_score(renderer::Renderer& r, const world::WorldState& s)
{
    draw_number(r, 3, 0x25, s.score);
}

// sub_1137e: the 8 slots of the indicators (ds:0x4ED4): the frame -
// Object1 No.12 (0x26C0), the fill - Object1 No.11 (0x2620), while
// (ds:0x4ED4 - 1) > si.
// The coordinates: x = (0x1E + si) * 8 (240 + 8*si), y = 0x3C (60).
void draw_health(renderer::Renderer& r, const world::WorldState& s)
{
    const int16_t filled = static_cast<int16_t>(s.timers.hud_counter - 1);
    for (int si = 0; si < 8; ++si) {
        const int x = (0x1E + si) * 8;
        r.draw_sprite(renderer::object_bank_sprite(0x26C0), x, 0x3C);
        if (filled > si)
            r.draw_sprite(renderer::object_bank_sprite(0x2620), x, 0x3C);
    }
}

// sub_1144c: the weapon/ammo (the counter ds:0xC295 = the count of the
// table ds:0xCB6D): Object0 No.43 (0x1AE0) at (0x21*8, 0x60) and one
// Object0 No.8 (0x0500) per si: x = (0x1E + 2*si) * 8 (240 + 16*si),
// y = 0x6C (108).
void draw_weapon(renderer::Renderer& r, const world::WorldState& s)
{
    const uint16_t count = s.tables.by_base(0xCB6D).count(); // ds:0xC295
    for (uint16_t si = 0; si < count; ++si) {
        r.draw_sprite(renderer::object_bank_sprite(0x1AE0), 0x21 * 8, 0x60);
        r.draw_sprite(renderer::object_bank_sprite(0x0500),
                      (0x1E + 2 * int(si)) * 8, 0x6C);
    }
}

// sub_1c50f: the 4 icons of the collected "sizes" (ds:0x554F..0x5552) at
// y = 0x90: Object 0x4D80/0x4E20/0x4EC0/0x4F60 at the flag, otherwise
// 0x4C40 (the empty icon); x = (0x1E + 2*i) * 8 (240, 256, 272, 288).
void draw_size_icons(renderer::Renderer& r, const world::WorldState& s)
{
    const uint16_t flags[4] = {s.spawn.g554f, s.spawn.g5550,
                               s.spawn.g5551, s.spawn.g5552};
    const uint16_t on[4] = {0x4D80, 0x4E20, 0x4EC0, 0x4F60};
    for (int i = 0; i < 4; ++i) {
        const uint16_t off = flags[i] ? on[i] : uint16_t(0x4C40);
        r.draw_sprite(renderer::object_bank_sprite(off), (0x1E + 2 * i) * 8, 0x90);
    }
}

// sub_228da / sub_2287c (208e:1ffa / 208e:1f9c): the icons of the items in the
// inventory on the panel of the HUD, Y = ds:0x9B38 + 0xA0 (= 0xA0).
// In the original the icons are drawn into the VGA memory once, at the pickup:
//   sub_228da(seg, off) - into the next free slot (ds:0x9682 += 2):
//                         X = (0x1E + ds:0x9682), i.e. 240, 256, 272 px;
//   sub_2287c()         - the access card (Object 0x2800) into the fixed slot
//                         X = 0x24 (288 px); sub_24459() erases it (0x4C40).
// The remake assembles the panel every frame, so the icons are derived from
// the flags of the state; the set and the order are the same as at the
// refresh in sub_1efc5 / sub_1f664: super mode (ds:0x798A, 0x0640), the power
// (ds:0xA0F8, 0x0B40), the robohand (ds:0xCC82, 0x2760). The access card
// (ds:0xB3D4) is shown while the card is in the inventory and disappears when
// the card slot 0x3034 consumes it.
void draw_inventory_icons(renderer::Renderer& r, const world::WorldState& s)
{
    constexpr int kY = 0xA0; // ds:0x9B38 (0x0000) + 0xA0
    const uint16_t items[3] = {
        s.player.jump_row ? uint16_t(0x0640) : uint16_t(0), // Box_JumpingBoots
        s.player.power ? uint16_t(0x0B40) : uint16_t(0),    // Box_GrapplingHook
        s.spawn.gcc82 ? uint16_t(0x2760) : uint16_t(0),     // Box_Robohand
    };
    int slot = 0;
    for (int i = 0; i < 3; ++i) {
        if (items[i] == 0)
            continue;
        r.draw_sprite(renderer::object_bank_sprite(items[i]),
                      (0x1E + 2 * slot) * 8, kY);
        ++slot;
    }
    if (s.spawn.gb3d4) // sub_2287c: the access card in the inventory
        r.draw_sprite(renderer::object_bank_sprite(0x2800), 0x24 * 8, kY);
}

// sub_1f664 (loc_2008b): at ds:0x4ED4 < 2 the indicators at (256/272, 40)
// blink: on one page 0x3540/0x3560 (the color C), on the other -
// 0x3480/0x34A0 (the color 1, drawn by the panel). In the remake there is
// no page - we alternate by the frame.
void draw_health_blink(renderer::Renderer& r, const world::WorldState& s,
                       bool blink_phase)
{
    if (static_cast<int16_t>(s.timers.hud_counter) >= 2)
        return;
    if (!blink_phase)
        return;
    r.draw_tile(renderer::TileRef{0x3540}, 0x20 * 8, 0x28);
    r.draw_tile(renderer::TileRef{0x3560}, 0x22 * 8, 0x28);
}

} // namespace

void draw_hud_border(renderer::Renderer& renderer)
{
    // sub_23282: the left/right edges of the view (10 rows by 0x280).
    for (int i = 0; i < world::kViewTilesY; ++i) {
        const uint16_t si = uint16_t(0x0280 + i * 0x0280);
        apply_blit(renderer, Blit{0x3000, si});
        apply_blit(renderer, Blit{0x3020, uint16_t(si + 0x001C)});
    }

    // The top/bottom edges of the view: 13 columns from x=16 to x=208.
    for (int bx = 0x02; bx < 0x1C; bx += 2) {
        apply_blit(renderer, Blit{0x3040, uint16_t(bx)});
        apply_blit(renderer, Blit{0x3060, uint16_t(0x1B80 + bx)});
    }

    for (const Blit& b : kBorderConst)
        apply_blit(renderer, b);
}

void draw_hud_panel(renderer::Renderer& renderer)
{
    for (const Blit& b : kPanelPre)
        apply_blit(renderer, b);

    // The right edge: the border tile 0x3140 in each of the 10 rows
    // (x=304).
    for (int i = 0; i < world::kViewTilesY; ++i) {
        const uint16_t si = uint16_t(0x0280 + i * 0x0280);
        apply_blit(renderer, Blit{0x3140, uint16_t(si + 0x0026)});
    }

    for (const Blit& b : kPanelPost)
        apply_blit(renderer, b);
}

void draw_hud(renderer::Renderer& renderer, const world::WorldState& state,
              bool blink_phase)
{
    draw_score(renderer, state);                 // sub_114f5
    draw_health_blink(renderer, state, blink_phase); // sub_1f664 (loc_2008b)
    draw_health(renderer, state);                // sub_1137e
    draw_size_icons(renderer, state);            // sub_1c50f
    draw_inventory_icons(renderer, state);       // sub_228da / sub_2287c
    draw_weapon(renderer, state);                // sub_1144c
}

} // namespace duke::game
