#include "game/projectiles.hpp"

#include <cstdint>

#include "game/camera.hpp"
#include "game/collision.hpp"
#include "game/objects.hpp"
#include "world/state.hpp"

namespace duke::game::projectiles {

using namespace duke::world;

namespace {

inline int16_t s16(uint16_t v) { return static_cast<int16_t>(v); }

EntityTable& T(WorldState& s, uint16_t base) { return s.tables.by_base(base); }
const EntityTable& T(const WorldState& s, uint16_t base)
{
    return s.tables.by_base(base);
}

inline bool outside(const WorldState& s, uint16_t x, uint16_t y)
{
    return !camera::visible(s, x, y);
}

// Drawing an object sprite at a given screen position (sub_10424):
// x is given in X units (8 px), y — in screen pixels.
void push_object_sprite(WorldState& s, uint16_t offset, int16_t x_units,
                        int16_t y_px)
{
    ObjectSpriteCmd cmd;
    cmd.bank = SpriteBank::Object;
    cmd.offset = offset;
    cmd.x = static_cast<int16_t>(x_units * 8);
    cmd.y = y_px;
    s.render.post_player.push_back(cmd);
}

// Screen coordinates of a shot/projectile (as in sub_122a3/sub_12566):
//   x = world_x - cam.x (X units);
//   y = ((world_y - cam.y) >> 3) + y_bias (px).
inline void push_projectile(WorldState& s, uint16_t offset, uint16_t wx,
                            uint16_t wy, int y_bias)
{
    const int16_t sx = s16(static_cast<uint16_t>(wx - s.camera.x));
    const int16_t sy = static_cast<int16_t>(
        ((s16(static_cast<uint16_t>(wy - s.camera.y)) >> 3) + y_bias));
    push_object_sprite(s, offset, sx, sy);
}

} // namespace

void reset_projectile_table(WorldState& s)
{
    // sub_124c1: entry[0] = 0, entry[6] = 0 for all slots ds:0x051C.
    EntityTable& t = T(s, 0x52DD);
    for (uint16_t i = 0; i < t.count(); ++i) {
        t.set_rec16(i, 0, 0);
        t.set_rec16(i, 6, 0);
    }
}

// ---------------------------------------------------------------------------
// sub_12244 — player shot
// ---------------------------------------------------------------------------
void spawn_player_shot(WorldState& s, uint16_t x_world, uint16_t y_world,
                       uint8_t dir)
{
    EntityTable& t = T(s, 0xCB6D);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        // sub_109b2(6) — shot sound (in the original, before writing the fields).
        s.sounds.push(0x06);
        t.set_rec16(i, 6, 1);
        t.set_rec16(i, 0, static_cast<uint16_t>(dir + 1));
        t.set_rec16(i, 2, x_world);
        t.set_rec16(i, 4, y_world);
        return;
    }
}

// ---------------------------------------------------------------------------
// sub_122a3 — update player shots
// ---------------------------------------------------------------------------
void update_player_shots(WorldState& s)
{
    s.spawn.g0646 = static_cast<uint16_t>(s.spawn.g0646 + 0xA0);
    if (s.spawn.g0646 == 0x140)
        s.spawn.g0646 = 0;

    EntityTable& t = T(s, 0xCB6D);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;

        if (state == 1) {
            // Flight to the left.
            t.set_rec16(i, 2, static_cast<uint16_t>(t.rec16(i, 2) - 2));
            s.tile_update_flag = 1;
            const uint16_t x = t.rec16(i, 2);
            const uint16_t y = t.rec16(i, 4);
            if (collision::hit_breakable(s, static_cast<uint16_t>(x + 1), y)) {
                t.set_rec16(i, 0, 0);
                objects::spawn_loose(s, static_cast<uint16_t>(x + 1),
                                     static_cast<uint16_t>(y + 0x40), 1);
                continue;
            }
            if (outside(s, x, y)) {
                t.set_rec16(i, 0, 0);
            } else if (t.rec16(i, 6) == 0) {
                push_projectile(s,
                                static_cast<uint16_t>(0x3C0 + s.spawn.g0646),
                                x, y, 0x13);
            }
            if (t.rec16(i, 6) != 0) {
                t.set_rec16(i, 6, 0);
                push_projectile(s, 0x1CC0, x, y, 0x13);
            }
            continue;
        }

        if (state == 5) {
            // Flight to the right.
            t.set_rec16(i, 2, static_cast<uint16_t>(t.rec16(i, 2) + 2));
            s.tile_update_flag = 1;
            uint16_t x = t.rec16(i, 2);
            const uint16_t y = t.rec16(i, 4);
            if (collision::hit_breakable(s, x, y)) {
                t.set_rec16(i, 0, 0);
                objects::spawn_loose(s, static_cast<uint16_t>(x - 1),
                                     static_cast<uint16_t>(y + 0x40), 1);
                continue;
            }
            if (outside(s, x, y)) {
                t.set_rec16(i, 0, 0);
            } else if (t.rec16(i, 6) == 0) {
                push_projectile(s,
                                static_cast<uint16_t>(0x500 + s.spawn.g0646),
                                x, y, 0x13);
            }
            if (t.rec16(i, 6) != 0) {
                t.set_rec16(i, 6, 0);
                push_projectile(s, 0x1D60, x, y, 0x13);
            }
        }
    }

    s.tile_update_flag = 0;
}

// ---------------------------------------------------------------------------
// sub_124fa — spawn an enemy projectile
// ---------------------------------------------------------------------------
void spawn_projectile(WorldState& s, uint16_t type, uint16_t x_world,
                      uint16_t y_world)
{
    EntityTable& t = T(s, 0x52DD);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, type);
        t.set_rec16(i, 2, x_world);
        t.set_rec16(i, 4, y_world);
        t.set_rec16(i, 6, 1);
        // sub_13bde: if the projectile is immediately off-screen — no sound.
        if (!outside(s, x_world, y_world))
            s.sounds.push(0x0B);
        return;
    }
}

// ---------------------------------------------------------------------------
// sub_12566 — update enemy projectiles
// ---------------------------------------------------------------------------
void update_projectiles(WorldState& s)
{
    s.spawn.g0648 = static_cast<uint16_t>(s.spawn.g0648 + 0xA0);
    if (s.spawn.g0648 == 0x140)
        s.spawn.g0648 = 0;

    PlayerState& p = s.player;
    EntityTable& t = T(s, 0x52DD);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;

        if (state == 1) {
            // Flight to the left.
            uint16_t x = t.rec16(i, 2);
            uint16_t y = t.rec16(i, 4);
            if (collision::object_hits_player(s, x, y)) {
                // loc_125cc..loc_126f3: the player takes a hit.
                if (!p.hit && !p.blink_timer && collision::can_move_left(
                        s, static_cast<uint16_t>(p.screen_x + s.camera.x),
                        p.screen_y)) {
                    p.screen_x = static_cast<uint16_t>(p.screen_x - 1);
                }
                t.set_rec16(i, 0, 0);
                p.hit = 1;
                continue;
            }

            x = static_cast<uint16_t>(x - 1);
            t.set_rec16(i, 2, x);
            if (collision::hit_breakable(s, x, y)) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (collision::hit_breakable(s, x, static_cast<uint16_t>(y + 0x40))) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (outside(s, x, y)) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (t.rec16(i, 6) == 0) {
                push_projectile(s, static_cast<uint16_t>(0x1860 + s.spawn.g0648),
                                x, y, 0x13);
            } else {
                t.set_rec16(i, 6, 0);
                push_projectile(s, 0x1E00, x, y, 0x13);
            }
            continue;
        }

        if (state == 2) {
            // Flight to the right.
            uint16_t x = t.rec16(i, 2);
            uint16_t y = t.rec16(i, 4);
            if (collision::object_hits_player(s, x, y)) {
                if (!p.hit && !p.blink_timer && collision::can_move_right(
                        s, static_cast<uint16_t>(p.screen_x + s.camera.x),
                        p.screen_y)) {
                    p.screen_x = static_cast<uint16_t>(p.screen_x + 1);
                }
                t.set_rec16(i, 0, 0);
                p.hit = 1;
                continue;
            }

            x = static_cast<uint16_t>(x + 1);
            t.set_rec16(i, 2, x);
            if (collision::hit_breakable(s, static_cast<uint16_t>(x + 1), y)) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (collision::hit_breakable(s, static_cast<uint16_t>(x + 1),
                                         static_cast<uint16_t>(y + 0x40))) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (outside(s, x, y)) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (t.rec16(i, 6) != 0) {
                t.set_rec16(i, 6, 0);
                push_projectile(s, 0x1EA0, x, y, 0x13);
            } else {
                push_projectile(s, static_cast<uint16_t>(0x19A0 + s.spawn.g0648),
                                x, y, 0x13);
            }
        }
    }
}

} // namespace duke::game::projectiles
