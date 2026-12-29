#pragma once
// ============================================================================
// objects_common.hpp - the common helpers of the handlers of the objects
// (M6).
//
// The auxiliary functions for the ports of sub_XXXXX:
//   * the access to the tables of the entities by the base of the DGROUP
//     (ds:BASE);
//   * the screen coordinates (sub_10424: sx = x - cam.x, sy = ((y - cam.y)>>3)
//     + the offset, usually 0x10);
//   * the drawing of the sprites through the commands of the RenderState
//     (pre/post_player);
//   * the 32x32 sprite from the 4 quadrants 16x16 (sub_16AF3);
//   * the addressing of the cell of the map (row*128 + col - 1);
//   * the HUD/score through the hooks (M7).
// ============================================================================

#include <cstdint>

#include "data/secret_texts.hpp"
#include "game/camera.hpp"
#include "game/collision.hpp"
#include "game/hooks.hpp"
#include "world/state.hpp"

namespace duke::game::objutil {

using namespace duke::world;

inline int16_t s16(uint16_t v) { return static_cast<int16_t>(v); }

inline EntityTable& T(WorldState& s, uint16_t base) { return s.tables.by_base(base); }
inline const EntityTable& T(const WorldState& s, uint16_t base)
{
    return s.tables.by_base(base);
}

// sub_13bde: true if the point is outside the frame (al=1).
inline bool outside(const WorldState& s, uint16_t x, uint16_t y)
{
    return !camera::visible(s, x, y);
}

// The screen coordinates: the X in the units of 8 px, the Y in the pixels.
inline int16_t sxu(const WorldState& s, uint16_t wx)
{
    return s16(static_cast<uint16_t>(wx - s.camera.x));
}
inline int16_t syp(const WorldState& s, uint16_t wy, int bias = 0x10)
{
    return static_cast<int16_t>(
        (s16(static_cast<uint16_t>(wy - s.camera.y)) >> 3) + bias);
}

// The command of the drawing of the sprite (sub_10424) in the current phase
// of the frame.
inline void draw_cmd(WorldState& s, SpriteBank bank, uint16_t offset,
                     int16_t x_units, int16_t y_px)
{
    ObjectSpriteCmd cmd;
    cmd.bank = bank;
    cmd.offset = offset;
    cmd.x = static_cast<int16_t>(x_units * 8);
    cmd.y = y_px;
    if (s.render.phase_post)
        s.render.post_player.push_back(cmd);
    else
        s.render.pre_player.push_back(cmd);
}

// sub_10424: the sprite 16x16 in the world coordinates (the standard +0x10
// by the Y).
inline void draw_world(WorldState& s, SpriteBank bank, uint16_t offset,
                       uint16_t wx, uint16_t wy)
{
    draw_cmd(s, bank, offset, sxu(s, wx), syp(s, wy, 0x10));
}

// sub_10424 with the explicit offset of the Y (for example, +0x08/+0x18 in
// the sub_13549).
inline void draw_at(WorldState& s, SpriteBank bank, uint16_t offset,
                    uint16_t wx, uint16_t wy, int y_bias)
{
    draw_cmd(s, bank, offset, sxu(s, wx), syp(s, wy, y_bias));
}

// sub_16AF3: the sprite 32x32 (the 4 quadrants 16x16): base+0/+0xA0 over
// (y-0x80), base+0x140/+0x1E0 at (y); the coordinates x and x+2.
inline void draw_quad32(WorldState& s, SpriteBank bank, uint16_t base,
                        uint16_t wx, uint16_t wy)
{
    if (!outside(s, wx, static_cast<uint16_t>(wy - 0x80)))
        draw_world(s, bank, base, wx, static_cast<uint16_t>(wy - 0x80));
    if (!outside(s, static_cast<uint16_t>(wx + 2), static_cast<uint16_t>(wy - 0x80)))
        draw_world(s, bank, static_cast<uint16_t>(base + 0x00A0),
                   static_cast<uint16_t>(wx + 2), static_cast<uint16_t>(wy - 0x80));
    if (!outside(s, wx, wy))
        draw_world(s, bank, static_cast<uint16_t>(base + 0x0140), wx, wy);
    if (!outside(s, static_cast<uint16_t>(wx + 2), wy))
        draw_world(s, bank, static_cast<uint16_t>(base + 0x01E0),
                   static_cast<uint16_t>(wx + 2), wy);
}

// The index of the cell of the map by the formula of the original
// (sub_13fee/141f2):
//   row = y >> 7, col = x >> 1, the index = row*128 + col - 1.
inline int map_index(uint16_t x, uint16_t y)
{
    return (s16(y) >> 7) * loaders::LevelMap::kCols + (s16(x) >> 1) - 1;
}

// The player: the screen/world coordinates.
inline uint16_t player_world_x(const WorldState& s)
{
    return static_cast<uint16_t>(s.player.screen_x + s.camera.x);
}
inline uint16_t player_world_y(const WorldState& s)
{
    return static_cast<uint16_t>(
        ((s16(s.player.screen_y) >> 4) << 7) + int(s.camera.y));
}

// sub_109b2 - the queue of the sound.
inline void play_sound(WorldState& s, uint16_t id) { s.sounds.push(id); }

// M12: the request of the screen of the secret (sub_21778..sub_223f9 -
// "Secret Tip", sub_1ba88 - the notes of the level). The original calls the
// screen directly from the handler and waits for the ENTER; in the remake
// the handler puts the request into the queue, the Game shows it in the
// state of the SecretDialog (the requests of one frame - in the order, as
// in the original, where every call blocks the frame until the ENTER).
inline void request_secret(WorldState& s, data::SecretScreen id)
{
    s.secret_requests.push(static_cast<uint8_t>(id));
}

// sub_114f5 - the 32-bit score (lo/hi) + the HUD (M7).
inline void add_score(WorldState& s, uint32_t amount) { hooks::add_score(s, amount); }

// sub_1137e - the update of the indicators of the HUD (M7). In the remake
// the HUD is assembled every frame from the state (hud::draw_hud), the hook
// is left for the parity of the calls.
inline void hud_refresh(WorldState& s) { hooks::hud_on_death(s); }

// sub_1143c - hud_counter++ (up to 9) and the redrawing of the indicators.
inline void hud_inc(WorldState& s)
{
    if (s16(s.timers.hud_counter) < 9)
        s.timers.hud_counter = static_cast<uint16_t>(s.timers.hud_counter + 1);
    hud_refresh(s);
}

// The input: the flags of the original ds:0xC68C (up), 0xD134 (down),
// 0xD13F (left), 0xD4C0 (right), 0xD135 (fire), 0xD138 (jump).
inline bool key_up(const WorldState& s) { return s.keys.up; }
inline bool key_down(const WorldState& s) { return s.keys.down; }
inline bool key_left(const WorldState& s) { return s.keys.left; }
inline bool key_right(const WorldState& s) { return s.keys.right; }
inline bool key_fire(const WorldState& s) { return s.keys.fire; }
inline bool key_jump(const WorldState& s) { return s.keys.jump; }

} // namespace duke::game::objutil
