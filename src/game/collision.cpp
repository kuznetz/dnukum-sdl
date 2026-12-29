#include "game/collision.hpp"

#include <cstdlib>

#include "data/tables.hpp"
#include "game/hooks.hpp"

namespace duke::game::collision {

using namespace duke::world;

namespace {

constexpr int kCols = loaders::LevelMap::kCols;

// The signed 16-bit value (as (short) in the original).
inline int16_t s16(uint16_t v) { return static_cast<int16_t>(v); }

// The cell index: cam_y (the 0x80/tile units = 128 cells per row) +
// row*128 + col.
inline int cell_index(const WorldState& s, int row, int col)
{
    return int(s.camera.y) + row * kCols + col;
}

// The parity bit for the "second row" in sub_11bb7/sub_11c3e: (y >> 3) & 1.
inline int row_extra(const uint16_t screen_y)
{
    return ((s16(screen_y) >> 3) & 1) ? kCols : 0;
}

} // namespace

uint16_t cell(const WorldState& s, int index)
{
    return s.level.linear_at(index);
}

// ---------------------------------------------------------------------------
// sub_11dae - "the air below the player"
// ---------------------------------------------------------------------------
bool air_below(const WorldState& s, uint16_t x_world, uint16_t screen_y)
{
    // sub_11dae: if (ds:0xD576) return 0;
    if (s.player.jump_timer != 0)
        return false;

    const int col = s16(static_cast<uint16_t>(x_world - 2)) >> 1;
    const int row = s16(screen_y) >> 4;
    const int idx = cell_index(s, row, col);
    const int idx2 = idx + ((x_world & 1) ? 1 : 0);

    if (is_solid(cell(s, idx)))
        return false;
    if (is_solid(cell(s, idx2)))
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// sub_11bb7 - whether a step to the left is possible
// ---------------------------------------------------------------------------
bool can_move_left(const WorldState& s, uint16_t x_world, uint16_t screen_y)
{
    const int col = s16(static_cast<uint16_t>(x_world - 3)) >> 1;
    const int row = s16(static_cast<uint16_t>(screen_y - 0x10)) >> 4;
    const int idx = cell_index(s, row, col);

    if (is_solid(cell(s, idx)))
        return false;
    if (is_solid(cell(s, idx - kCols)))
        return false;
    if (is_solid(cell(s, idx + row_extra(screen_y))))
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// sub_11c3e - whether a step to the right is possible
// ---------------------------------------------------------------------------
bool can_move_right(const WorldState& s, uint16_t x_world, uint16_t screen_y)
{
    const int col = s16(x_world) >> 1;
    const int row = s16(static_cast<uint16_t>(screen_y - 0x10)) >> 4;
    const int idx = cell_index(s, row, col);

    if (is_solid(cell(s, idx)))
        return false;
    if (is_solid(cell(s, idx - kCols)))
        return false;
    if (is_solid(cell(s, idx + row_extra(screen_y))))
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// sub_11cc2 - whether the space above/in front of the player is free (the
// row (y - 0x28)>>4)
// ---------------------------------------------------------------------------
bool up_free(WorldState& s, uint16_t x_world, uint16_t screen_y)
{
    PlayerState& p = s.player;

    const int col = s16(static_cast<uint16_t>(x_world - 2)) >> 1;
    const int row = s16(static_cast<uint16_t>(screen_y - 0x28)) >> 4;
    const int idx1 = cell_index(s, row, col);
    const int idx2 = idx1 + ((x_world & 1) ? 1 : 0);
    const uint16_t c1 = cell(s, idx1);
    const uint16_t c2 = cell(s, idx2);

    const bool special =
        c1 >= data::kTileSpecialHiMin || c2 >= data::kTileSpecialHiMin
        || (c1 >= data::kTileSpecialLoMin && c1 <= data::kTileSpecialLoMax)
        || (c2 >= data::kTileSpecialLoMin && c2 <= data::kTileSpecialLoMax);

    if (special) {
        // loc_11d47: the special tile (the ladder/door/exit).
        if (p.jump_timer)
            return false;
        if (p.in_air)
            return false;
        if (!p.climbing)
            p.anim = 0;
        if (!p.power) {
            s.sounds.push(0x26); // the dull knock
            return false;
        }
        p.climbing = 1;
        p.grounded = 1;
        s.sounds.push(0x1B);
        return false;
    }

    // loc_11d7c: the ordinary tiles.
    p.climbing = 0;
    if (is_solid(c1) || is_solid(c2)) {
        s.sounds.push(0x26);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// sub_13e83 - the hit of the object in the player's hitbox
// ---------------------------------------------------------------------------
bool object_hits_player(const WorldState& s, uint16_t obj_x, uint16_t obj_y)
{
    const PlayerState& p = s.player;
    // si = ((player_y>>4)<<7) + cam_y - obj_y + 2
    int16_t si = static_cast<int16_t>(
        (s16(p.screen_y) >> 4) * 0x80 + int(s.camera.y) - int(obj_y) + 2);
    // ax = |player_x + cam_x - obj_x|
    const int16_t ax = static_cast<int16_t>(
        std::abs(int(s16(static_cast<uint16_t>(p.screen_x + s.camera.x - obj_x)))));
    if (ax >= 2)
        return false;
    if (si <= 0x10)
        return false;
    if (si >= 0x180)
        return false;
    return true;
}

int player_shot_hits(WorldState& s, uint16_t obj_x, uint16_t obj_y)
{
    // sub_13ec8: the loop over the player's shot table ds:0xCB6D (count
    // ds:0xC295).
    //   |shot.x - obj_x| < 2,  -0x80 <= shot.y - obj_y < 0x80;
    //   state 1 (left)  -> state=0, return 1;
    //   state 5 (right) -> state=0, return 2;
    //   the other state -> state=0, continue the loop (return 0).
    EntityTable& t = s.tables.by_base(0xCB6D);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;

        const int16_t dx = static_cast<int16_t>(
            static_cast<uint16_t>(t.rec16(i, 2) - obj_x));
        const int16_t adx = static_cast<int16_t>(dx < 0 ? -dx : dx);
        if (adx >= 2)
            continue;

        const int16_t dy = static_cast<int16_t>(
            static_cast<uint16_t>(t.rec16(i, 4) - obj_y));
        if (dy >= 0x80)
            continue;
        if (dy < -0x80)
            continue;

        const uint16_t state = t.rec16(i, 0);
        t.set_rec16(i, 0, 0);
        if (state == 1)
            return 1;
        if (state == 5)
            return 2;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// sub_13f5e - the player in the X range [a, b) and by the vertical
// ---------------------------------------------------------------------------
bool player_in_x_range(const WorldState& s, uint16_t a, uint16_t b, uint16_t y)
{
    const PlayerState& p = s.player;
    int16_t si = static_cast<int16_t>(
        (s16(p.screen_y) >> 4) * 0x80 + int(s.camera.y) - int(y) + 2);

    int16_t ax = s16(static_cast<uint16_t>(p.screen_x + s.camera.x - a));
    if (ax <= s16(a))
        return false;
    ax = s16(static_cast<uint16_t>(p.screen_x + s.camera.x - a));
    if (ax >= s16(b))
        return false;
    if (si <= 0)
        return false;
    if (si >= 0x180)
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// sub_13fab - the player exactly at the X point and in the vertical range
// ---------------------------------------------------------------------------
bool player_at_x(const WorldState& s, uint16_t x, uint16_t y)
{
    const PlayerState& p = s.player;
    int16_t si = static_cast<int16_t>(
        (s16(p.screen_y) >> 4) * 0x80 + int(s.camera.y) - int(y) + 2);

    const uint16_t d = static_cast<uint16_t>(p.screen_x + s.camera.x - x);
    const int16_t ax = std::abs(s16(d)) == 0 ? 0 : 1;
    if (ax)
        return false;
    if (si <= 0)
        return false;
    if (si >= 0x180)
        return false;
    return true;
}

// ---------------------------------------------------------------------------
// sub_13fee - the breakable tile 0x1800 at the object's point
// ---------------------------------------------------------------------------
bool hit_breakable(WorldState& s, uint16_t x, uint16_t y)
{
    // bx (the byte offset in the map) = (x>>1)<<1 + (y>>7)*256 - 2;
    // in cells: row*128 + (x>>1) - 1.
    const int col = s16(x) >> 1;
    const int row = s16(y) >> 7;
    const int idx = row * kCols + col - 1;

    if (s.tile_update_flag) {
        if (cell(s, idx) == data::kTileBreakable) {
            s.level.linear_set(idx, data::kTileBroken);
            hooks::break_effect(s, x, y);
            s.sounds.push(0x2A);
            hooks::add_score(s, 10);
            return true;
        }
        if (cell(s, idx + kCols) == data::kTileBreakable) {
            s.level.linear_set(idx + kCols, data::kTileBroken);
            hooks::break_effect(s, x, static_cast<uint16_t>(y + 0x80));
            s.sounds.push(0x2A);
            hooks::add_score(s, 10);
            return true;
        }
    }
    return is_solid(cell(s, idx));
}

} // namespace duke::game::collision
