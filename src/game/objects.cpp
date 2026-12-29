#include "game/objects.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "data/tables.hpp"
#include "game/camera.hpp"
#include "game/collision.hpp"
#include "game/hooks.hpp"
#include "game/projectiles.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"
#include "world/world.hpp"

namespace duke::game::objects {

using namespace duke::world;

namespace {

inline int16_t s16(uint16_t v) { return static_cast<int16_t>(v); }

EntityTable& T(WorldState& s, uint16_t base) { return s.tables.by_base(base); }
const EntityTable& T(const WorldState& s, uint16_t base) { return s.tables.by_base(base); }

uint16_t count_of(const WorldState& s, uint16_t base) { return T(s, base).count(); }

// The screen coordinates from the world ones (as in sub_10424/sub_19xxx):
//   X: (world_x - camera.x) - in the units of 8 px (the VGA byte);
//   Y: ((world_y - camera.y) >> 3) + 0x10 - in the pixels.
inline int16_t screen_x_units(const WorldState& s, uint16_t wx)
{
    return s16(static_cast<uint16_t>(wx - s.camera.x));
}
inline int16_t screen_y_px(const WorldState& s, uint16_t wy)
{
    return static_cast<int16_t>((s16(static_cast<uint16_t>(wy - s.camera.y)) >> 3) + 0x10);
}

void push_sprite(WorldState& s, SpriteBank bank, uint16_t offset,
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

// The drawing of the sprite of the object 16x16 in the world coordinates
// (sub_10424).
void draw_world(WorldState& s, SpriteBank bank, uint16_t offset,
                uint16_t wx, uint16_t wy)
{
    push_sprite(s, bank, offset, screen_x_units(s, wx), screen_y_px(s, wy));
}

// ---------------------------------------------------------------------------
// sub_133b0 - the spawn of the effect A (the table ds:0xD4C3, 8 bytes)
// ---------------------------------------------------------------------------
void spawn_effect_a_impl(WorldState& s, uint16_t x, uint16_t y, uint16_t extra)
{
    EntityTable& t = T(s, 0xD4C3);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, 1);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        t.set_rec16(i, 6, extra);
        return;
    }
}

// sub_13340 - the event of the player (the table ds:0xC8EB, 6 bytes)
void spawn_player_event_impl(WorldState& s, uint16_t x, uint16_t y)
{
    EntityTable& t = T(s, 0xC8EB);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, 1);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        return;
    }
}

// sub_134f6 - the free object (the table ds:0xB63C, 8 bytes)
void spawn_loose_impl(WorldState& s, uint16_t x, uint16_t y, uint16_t extra)
{
    EntityTable& t = T(s, 0xB63C);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, 1);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        t.set_rec16(i, 6, extra);
        return;
    }
}

// sub_137d4 - the effect C (the table ds:0xD1CF, 6 bytes)
void spawn_effect_c_impl(WorldState& s, uint16_t x, uint16_t y)
{
    EntityTable& t = T(s, 0xD1CF);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, 1);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        return;
    }
}

// sub_13957 - the effect B (the table ds:0x551E, 6 bytes)
void spawn_effect_b_impl(WorldState& s, uint16_t x, uint16_t y)
{
    EntityTable& t = T(s, 0x551E);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, 1);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        return;
    }
}

// ---------------------------------------------------------------------------
// sub_13abc - the multi-sprite (the table ds:0x5320, 30 bytes)
// ---------------------------------------------------------------------------
void spawn_multisprite_impl(WorldState& s, uint16_t x, uint16_t y)
{
    s.spawn.g064c += 1;
    if (s16(s.spawn.g064c) > 3)
        s.spawn.g064c = 0;

    EntityTable& t = T(s, 0x5320);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) != 0)
            continue;
        t.set_rec16(i, 0, 1);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        t.set_rec16(i, 6, static_cast<uint16_t>(x + 1));
        t.set_rec16(i, 8, y);
        t.set_rec16(i, 10, x);
        t.set_rec16(i, 12, static_cast<uint16_t>(y + 8));
        t.set_rec16(i, 14, static_cast<uint16_t>(x + 1));
        t.set_rec16(i, 16, static_cast<uint16_t>(y + 8));

        static constexpr uint16_t kPhases[4][4] = {
            {0x00A0, 0x0140, 0x01E0, 0x0280},
            {0x0280, 0x00A0, 0x0140, 0x01E0},
            {0x0140, 0x0280, 0x01E0, 0x00A0},
            {0x01E0, 0x0280, 0x0140, 0x00A0},
        };
        const uint16_t phase = s.spawn.g064c <= 3 ? s.spawn.g064c : 0;
        for (int k = 0; k < 4; ++k)
            t.set_rec16(i, size_t(18 + k * 2), kPhases[phase][k]);

        s.sounds.push(0x0A);
        return;
    }
}

// ---------------------------------------------------------------------------
// sub_13bde: true - the point is OUTSIDE the frame (in the original al=1).
// camera::visible returns true inside the frame, so outside = !visible.
// ---------------------------------------------------------------------------
inline bool outside(const WorldState& s, uint16_t x, uint16_t y)
{
    return !camera::visible(s, x, y);
}

// sub_14084: whether the tile at (x, y) or in the neighboring cell (x&1)
// is solid.
bool two_tiles_solid_impl(const WorldState& s, uint16_t x, uint16_t y)
{
    const int col = s16(x) >> 1;
    const int row = s16(y) >> 7;
    const int idx = row * loaders::LevelMap::kCols + col - 1;
    const uint16_t a = collision::cell(s, idx);
    const uint16_t b = collision::cell(s, idx + ((x & 1) ? 1 : 0));
    return a > 0x17FF || b > 0x17FF;
}

// ---------------------------------------------------------------------------
// sub_1929b - the static objects from the table ds:0x7F06 (6 bytes, the
// count 0x05D4)
// ---------------------------------------------------------------------------
void update_static_objects_impl(WorldState& s)
{
    const EntityTable& t = T(s, 0x7F06);
    for (uint16_t i = 0; i < t.count(); ++i) {
        const uint16_t off = t.rec16(i, 0);
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;
        draw_world(s, SpriteBank::Anim, off, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1912f - the horizontal objects ds:0x68FC (6 bytes, the count 0x05D2)
// ---------------------------------------------------------------------------
void update_horizontal_impl(WorldState& s)
{
    // ds:0x4ED6: 1 - there are no active objects, 0 - there are (as the
    // sub_1912f).
    s.timers.render_flags = 1;
    EntityTable& t = T(s, 0x68FC);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        s.timers.render_flags = 0;
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        const uint16_t player_x = static_cast<uint16_t>(s.player.screen_x + s.camera.x);
        uint16_t off;
        if (s16(static_cast<uint16_t>(x - 2)) > s16(player_x))
            off = 0x7D00;
        else if (s16(static_cast<uint16_t>(x + 2)) >= s16(player_x))
            off = 0x7DA0;
        else
            off = 0x7E40;
        draw_world(s, SpriteBank::Anim, off, x, y);

        if (collision::player_shot_hits(s, x, y)) {
            spawn_effect_a_impl(s, x, y, 0);
            hooks::add_score(s, 0x0064); // sub_114f5(0x64, 0) — loc_19239
            spawn_loose_impl(s, x, y, 1);
            t.set_rec16(i, 0, 0);
            s.sounds.push(0x12);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_1687c - the animated objects ds:0xB0B4 (8 bytes, the count 0x05B6)
// (the far handler 0x5f0c)
// ---------------------------------------------------------------------------
void update_animated_1687c(WorldState& s)
{
    s.spawn.g06e0 += 0xA0;
    if (s.spawn.g06e0 == 0x1E0)
        s.spawn.g06e0 = 0;

    EntityTable& t = T(s, 0xB0B4);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (s16(state) < 3) {
            const int hit = collision::player_shot_hits(s, x, y);
            if (hit) {
                if (hit == 1)
                    x = static_cast<uint16_t>(x - 1);
                if (hit == 2)
                    x = static_cast<uint16_t>(x + 1);
                s.sounds.push(0x12);
                state = 3;
            }
        }

        if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80)))
            y = static_cast<uint16_t>(y + 0x80);

        // The turn (loc_16937 / loc_16997): t1 - hit_breakable from the
        // side of the movement, t2 - under the object. The change of the
        // direction at `t1 || !t2`, the shift of the x by the frame - only
        // at `!t1 && t2`.
        if (state == 1) {
            if (collision::hit_breakable(s, static_cast<uint16_t>(x - 1), y)
                || !collision::hit_breakable(s, static_cast<uint16_t>(x - 1),
                                             static_cast<uint16_t>(y + 0x80))) {
                state = 2;
            } else if (s.spawn.g06e0 == 0) {
                x = static_cast<uint16_t>(x - 1);
            }
        } else if (state == 2) {
            if (collision::hit_breakable(s, static_cast<uint16_t>(x + 2), y)
                || !collision::hit_breakable(s, static_cast<uint16_t>(x + 2),
                                             static_cast<uint16_t>(y + 0x80))) {
                state = 1;
            } else if (s.spawn.g06e0 == 0) {
                x = static_cast<uint16_t>(x + 1);
            }
        }

        t.set_rec16(i, 0, state);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);

        // The drawing (loc_169e2): the living robot (state 1/2) -
        // 0x3200 + the phase; state >= 3 - only the explosion
        // 0x33E0 + (state-3)*0xA0 and the state++.
        if (s16(state) < 3) {
            if (!outside(s, x, y))
                draw_world(s, SpriteBank::Anim,
                           static_cast<uint16_t>(0x3200 + s.spawn.g06e0), x, y);
        } else {
            if (!outside(s, x, y))
                draw_world(s, SpriteBank::Anim,
                           static_cast<uint16_t>(0x33E0 + (state - 3) * 0xA0), x, y);
            state = static_cast<uint16_t>(state + 1);
            if (state == 10) {
                state = 0;
                spawn_loose_impl(s, x, y, 1);
                hooks::add_score(s, 0x64);
            }
            t.set_rec16(i, 0, state);
        }

        if (collision::object_hits_player(s, x, y) && s16(state) > 0 && s16(state) < 3)
            s.player.hit = 1; // ds:0x6379
    }
}

// ---------------------------------------------------------------------------
// sub_1a0c7 (the table ds:0xC915, 0x302D/0x3055) and
// sub_1a2f6 (the table ds:0x6E0B, 0x302E/0x3056) - the falling objects.
// ---------------------------------------------------------------------------
void update_falling_impl(WorldState& s, uint16_t base, uint16_t& cycle,
                         uint16_t anim_base)
{
    cycle = static_cast<uint16_t>(cycle + 0xA0);
    if (cycle == 0x1E0)
        cycle = 0;

    EntityTable& t = T(s, base);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (state == 1 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite_impl(s, x, y);
            if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
                hooks::add_score(s, 0x01F4);
                spawn_effect_a_impl(s, x, y, 0x0280);
            }
            state = 2;
            t.set_rec16(i, 0, 2);
        }

        if (state == 2 && collision::object_hits_player(s, x, y)) {
            t.set_rec16(i, 0, 0);
            s.sounds.push(0x10);
            switch (s.timers.anim_phase) {
            case 0x00:
                hooks::add_score(s, 0x0064);
                spawn_effect_a_impl(s, x, y, 0);
                break;
            case 0x20:
                hooks::add_score(s, 0x01F4);
                spawn_effect_a_impl(s, x, y, 0x0280);
                break;
            case 0x40:
                hooks::add_score(s, 0x07D0);
                spawn_effect_a_impl(s, x, y, 0x0500);
                break;
            case 0x60:
                hooks::add_score(s, 0x1388);
                spawn_effect_a_impl(s, x, y, 0x0640);
                break;
            default:
                break;
            }
            continue;
        }

        if (state == 1)
            draw_world(s, SpriteBank::Object, 0x3E80, x, y);
        else
            draw_world(s, SpriteBank::Object, static_cast<uint16_t>(anim_base + cycle), x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_184d8 - the falling objects ds:0x9818 (8 bytes, the count 0x05CA)
// (the far handler 0x7b68; 0x301F/0x3053)
// ---------------------------------------------------------------------------
void update_falling_184d8(WorldState& s)
{
    EntityTable& t = T(s, 0x9818);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        uint16_t flag = t.rec16(i, 6);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (collision::object_hits_player(s, x, y) && flag != 0) {
            t.set_rec16(i, 0, 0);
            spawn_effect_a_impl(s, x, y, 0x0640);
            hooks::add_score(s, 0x1388);
            s.sounds.push(0x10);
            continue;
        }

        if (flag == 0 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite_impl(s, x, y);
            flag = 1;
            t.set_rec16(i, 6, 1);
            if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
                hooks::add_score(s, 0x01F4);
                spawn_effect_a_impl(s, x, y, 0x0280);
            }
        }

        if (flag == 0)
            draw_world(s, SpriteBank::Object, 0x3E80, x, y);
        else
            draw_world(s, SpriteBank::Object, 0x2580, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_18e76 - the objects with the bounce ds:0x7CAC (6 bytes, the count
// 0x05D0)
// (the far handler 0x8506; 0x3023)
// ---------------------------------------------------------------------------
void update_bouncing_18e76(WorldState& s)
{
    EntityTable& t = T(s, 0x7CAC);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (state == 1) {
            if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
                y = static_cast<uint16_t>(y + 0x40);
                t.set_rec16(i, 4, y);
            }
            if (outside(s, x, y))
                continue;

            draw_world(s, SpriteBank::Object, 0x3E80, x, y);

            if (collision::player_shot_hits(s, x, y)) {
                spawn_multisprite_impl(s, x, y);
                if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
                    hooks::add_score(s, 0x01F4);
                    spawn_effect_a_impl(s, x, y, 0x0280);
                }
                t.set_rec16(i, 0, 2);
            }
            continue;
        }

        // state >= 2: the bounce up.
        if (s.timers.anim_phase == 0)
            s.spawn.g06f3 = static_cast<uint16_t>(s.spawn.g06f3 + 0xA0);
        if (s.spawn.g06f3 == 0x1E0)
            s.spawn.g06f3 = 0;

        if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y - 0x80))) {
            y = static_cast<uint16_t>(y - 8);
            t.set_rec16(i, 4, y);
        }

        const uint16_t y_up = static_cast<uint16_t>(y - 0x80);
        const bool col = collision::player_shot_hits(s, x, y_up);
        const bool solid = two_tiles_solid_impl(s, x, y_up);
        if (col || solid) {
            if (!outside(s, x, y_up))
                draw_world(s, SpriteBank::Object, 0x2DA0, x, y_up);
            t.set_rec16(i, 0, 0);
            spawn_effect_c_impl(s, x, y_up);
            continue;
        }

        if (!outside(s, x, y_up))
            draw_world(s, SpriteBank::Object, 0x2B20, x, y_up);
        if (!outside(s, x, y))
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(0x2BC0 + s.spawn.g06f3), x, y);

        if (collision::object_hits_player(s, x, y)) {
            hooks::add_score(s, 0x2710);
            spawn_effect_a_impl(s, x, y_up, 0x0780);
            s.sounds.push(0x03);
            t.set_rec16(i, 0, 0);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_18349 - the objects ds:0xA357 (8 bytes, the count 0x05C8)
// (the far handler 0x79d9; 0x301E/0x3054)
// ---------------------------------------------------------------------------
void update_objects_18349(WorldState& s)
{
    EntityTable& t = T(s, 0xA357);
    for (uint16_t i = 0; i < t.count(); ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        uint16_t flag = t.rec16(i, 6);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (collision::object_hits_player(s, x, y) && flag != 0) {
            t.set_rec16(i, 0, 0);
            spawn_effect_a_impl(s, x, y, 0x0500);
            hooks::add_score(s, 0x07D0);
            s.sounds.push(0x10);
            continue;
        }

        if (flag == 0 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite_impl(s, x, y);
            flag = 1;
            t.set_rec16(i, 6, 1);
            if (!two_tiles_solid_impl(s, x, static_cast<uint16_t>(y + 0x80))) {
                hooks::add_score(s, 0x01F4);
                spawn_effect_a_impl(s, x, y, 0x0280);
            }
        }

        if (flag == 0)
            draw_world(s, SpriteBank::Object, 0x3E80, x, y);
        else
            draw_world(s, SpriteBank::Object, 0x24E0, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_194cb - the interactive objects ds:0xC691 (6 bytes, the count
// 0x05D8)
// (the far handler 0x8b5b; 0x302A)
// ---------------------------------------------------------------------------
void update_interactive_194cb(WorldState& s)
{
    s.spawn.g531c = 1;
    EntityTable& t = T(s, 0xC691);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        s.spawn.g531c = 0;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (outside(s, x, y)) {
            if (s16(state) > 0x0F) {
                t.set_rec16(i, 0, 0);
            }
            continue;
        }

        if (s16(state) > 1) {
            if (!two_tiles_solid_impl(s, static_cast<uint16_t>(x + 1),
                                      static_cast<uint16_t>(y + 0x80))) {
                state = static_cast<uint16_t>(state + 1);
                t.set_rec16(i, 0, state);
            } else {
                spawn_multisprite_impl(s, static_cast<uint16_t>(x + 1), y);
                spawn_effect_c_impl(s, static_cast<uint16_t>(x + 1), y);
                t.set_rec16(i, 0, 0);
                continue;
            }
        }

        if (s16(state) < 2) {
            const uint16_t dx = static_cast<uint16_t>(s.player.screen_x + s.camera.x);
            const bool in_x = !(s16(static_cast<uint16_t>(x - 1)) > s16(dx))
                           && !(s16(static_cast<uint16_t>(x + 3)) < s16(dx));
            const uint16_t player_world_y = static_cast<uint16_t>(
                ((s16(s.player.screen_y) >> 4) << 7) + int(s.camera.y));
            const int diff = int(s16(static_cast<uint16_t>(player_world_y - y)));
            if (in_x && diff > 0 && diff < 0x400) {
                state = 2;
                t.set_rec16(i, 0, 2);
            }
        }

        if (state == 0x10)
            s.sounds.push(0x20);

        if (s16(state) > 0x0F) {
            y = static_cast<uint16_t>(y + 0x60);
            t.set_rec16(i, 4, y);
            if (collision::object_hits_player(s, x, y))
                s.player.hit = 1;
            else if (collision::object_hits_player(s, static_cast<uint16_t>(x + 2), y))
                s.player.hit = 1;

            const uint16_t y_up = static_cast<uint16_t>(y - 0x40);
            const bool shot1 = collision::player_shot_hits(s, x, y_up);
            const bool shot2 = collision::player_shot_hits(s, static_cast<uint16_t>(x + 2), y_up);
            if (shot1 || shot2) {
                spawn_multisprite_impl(s, static_cast<uint16_t>(x + 1), y);
                spawn_effect_c_impl(s, static_cast<uint16_t>(x + 1), y);
                spawn_loose_impl(s, static_cast<uint16_t>(x + 1), y, 1);
                hooks::add_score(s, 0x01F4);
                spawn_effect_a_impl(s, static_cast<uint16_t>(x + 1), y, 0x0280);
                t.set_rec16(i, 0, 0);
                continue;
            }
        }

        // The drawing (the original: loc_196d9 and loc_19774) - common for
        // all the states, including the falling (state > 0x0f): the two
        // halves of the object.
        //   state == 1 or state >= 0x0f - without the offset;
        //   state <  0x0f                 - with the shift by state % 2 (the
        //                                   wobbling, as the idiv by 2 in
        //                                   the original).
        if (state == 1 || s16(state) >= 0x0F) {
            if (!outside(s, x, y))
                draw_world(s, SpriteBank::Object, 0x33E0, x, y);
            if (!outside(s, static_cast<uint16_t>(x + 2), y))
                draw_world(s, SpriteBank::Object, 0x3480,
                           static_cast<uint16_t>(x + 2), y);
        }
        if (s16(state) < 0x0F) {
            const int wobble = s16(state) % 2;
            if (!outside(s, x, y)) {
                const int16_t sy = static_cast<int16_t>(
                    ((s16(static_cast<uint16_t>(y - s.camera.y)) >> 3) + wobble + 0x10));
                push_sprite(s, SpriteBank::Object, 0x33E0,
                            screen_x_units(s, x), sy);
            }
            if (!outside(s, static_cast<uint16_t>(x + 2), y)) {
                const int16_t sy = static_cast<int16_t>(
                    ((s16(static_cast<uint16_t>(y - s.camera.y)) >> 3) + wobble + 0x10));
                push_sprite(s, SpriteBank::Object, 0x3480,
                            screen_x_units(s, static_cast<uint16_t>(x + 2)), sy);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// sub_13403 — effects A ds:0xD4C3 (8 bytes)
// ---------------------------------------------------------------------------
void update_effects_a_impl(WorldState& s)
{
    s.spawn.g064a = static_cast<uint16_t>(s.spawn.g064a + 0xA0);
    if (s16(s.spawn.g064a) > 0xA0)
        s.spawn.g064a = 0;

    EntityTable& t = T(s, 0xD4C3);
    for (uint16_t i = 0; i < t.count(); ++i) {
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        const uint16_t extra = t.rec16(i, 6);

        if (outside(s, x, y) && s16(extra) < 0x08C0) {
            t.set_rec16(i, 0, 0);
            continue;
        }
        if (t.rec16(i, 0) == 0)
            continue;

        y = static_cast<uint16_t>(y - 8);
        t.set_rec16(i, 4, y);
        if (!outside(s, x, y)) {
            // sub_13403: ds:0xA0EF — NUMBERS bank (numbers/effects A).
            const uint16_t off = static_cast<uint16_t>(extra + s.spawn.g064a);
            draw_world(s, SpriteBank::Numbers, off, x, y);
        }

        uint16_t cnt = static_cast<uint16_t>(t.rec16(i, 0) + 1);
        t.set_rec16(i, 0, cnt);
        if (s16(extra) >= 0x08C0 && cnt == 0x28)
            t.set_rec16(i, 0, 0);
        if (s16(extra) >= 0x08C0 && t.rec16(i, 0) == 0x2BC)
            t.set_rec16(i, 0, 0);
    }
}

// ---------------------------------------------------------------------------
// sub_13821 — effects C ds:0xD1CF (6 bytes)
// ---------------------------------------------------------------------------
void update_effects_c_impl(WorldState& s)
{
    EntityTable& t = T(s, 0xD1CF);
    for (uint16_t i = 0; i < t.count(); ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (!outside(s, x, y)) {
            const uint16_t off = static_cast<uint16_t>(
                0x14A0 + t.rec16(i, 0) * 0xA0);
            draw_world(s, SpriteBank::Object, off, x, y);
            const uint16_t n = static_cast<uint16_t>(t.rec16(i, 0) + 1);
            t.set_rec16(i, 0, n == 6 ? 0 : n);
        } else {
            t.set_rec16(i, 0, 0);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_138bc — player events ds:0xC8EB (6 bytes)
// ---------------------------------------------------------------------------
void update_player_events_impl(WorldState& s)
{
    EntityTable& t = T(s, 0xC8EB);
    for (uint16_t i = 0; i < t.count(); ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (!outside(s, x, y)) {
            const uint16_t off = static_cast<uint16_t>(
                0x0B40 + t.rec16(i, 0) * 0xA0);
            draw_world(s, SpriteBank::Object, off, x, y);
            const uint16_t n = static_cast<uint16_t>(t.rec16(i, 0) + 1);
            t.set_rec16(i, 0, n == 6 ? 0 : n);
        } else {
            t.set_rec16(i, 0, 0);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_139a4 — wide sprite (2 halves) from the ANIM bank (ds:0x637A)
// ---------------------------------------------------------------------------
void draw_wide_139a4(WorldState& s, uint16_t wx, uint16_t wy, uint16_t frame)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x140 + 0x5B40);
    if (!outside(s, wx, wy))
        draw_world(s, SpriteBank::Anim, si, wx, wy);
    if (!outside(s, static_cast<uint16_t>(wx + 2), wy))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0),
                   static_cast<uint16_t>(wx + 2), wy);
}

// ---------------------------------------------------------------------------
// sub_13a39 — effects B ds:0x551E (6 bytes)
// ---------------------------------------------------------------------------
void update_effects_b_impl(WorldState& s)
{
    EntityTable& t = T(s, 0x551E);
    for (uint16_t i = 0; i < t.count(); ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        uint16_t frame = static_cast<uint16_t>(t.rec16(i, 0) + 1);
        t.set_rec16(i, 0, frame);
        // ds:0x0412: Y delta per frame (word index = frame - 2).
        const int di = int(frame) - 2;
        if (di >= 0 && di < int(std::size(duke::data::kEffectBAnimDelta))) {
            const int16_t dy = duke::data::kEffectBAnimDelta[di];
            t.set_rec16(i, 4, static_cast<uint16_t>(t.rec16(i, 4) + dy));
        }
        if (s16(frame) < 0x10) {
            const uint16_t wx = t.rec16(i, 2);
            const uint16_t wy = t.rec16(i, 4);
            const uint16_t sub = static_cast<uint16_t>((frame - 2) / 3);
            draw_wide_139a4(s, wx, wy, sub);
        }
        if (frame == 0x12)
            t.set_rec16(i, 0, 0);
    }
}

// ---------------------------------------------------------------------------
// sub_13c15 — multi-sprites ds:0x5320 (30 bytes)
// ---------------------------------------------------------------------------
void update_multisprites_impl(WorldState& s)
{
    EntityTable& t = T(s, 0x5320);
    for (uint16_t i = 0; i < t.count(); ++i) {
        uint16_t frame = t.rec16(i, 0);
        if (frame == 0)
            continue;

        // ds:0x0440/0476/04AC/04E2: 4 pairs of tables (X and Y deltas of 4 sub-sprites),
        // frame — word[frame] for X and word[frame+1] for Y (sub_13c15).
        const int f = int(frame);
        if (f >= 0 && f + 1 < 27) {
            for (int k = 0; k < 4; ++k) {
                const int16_t dx = duke::data::kMultiAnim[k][f];
                const int16_t dy = duke::data::kMultiAnim[k][f + 1];
                t.set_rec16(i, size_t(2 + k * 4),
                            static_cast<uint16_t>(t.rec16(i, size_t(2 + k * 4)) + dx));
                t.set_rec16(i, size_t(4 + k * 4),
                            static_cast<uint16_t>(t.rec16(i, size_t(4 + k * 4)) + dy));
            }
        }

        for (int k = 0; k < 4; ++k) {
            const uint16_t rx = t.rec16(i, size_t(2 + k * 4));
            const uint16_t ry = t.rec16(i, size_t(4 + k * 4));
            if (outside(s, rx, ry))
                continue;
            if (outside(s, rx, static_cast<uint16_t>(ry + 0x80)))
                continue;
            const uint16_t off = t.rec16(i, size_t(18 + k * 2));
            draw_world(s, SpriteBank::Object, off, rx, ry);
        }

        frame = static_cast<uint16_t>(frame + 2);
        t.set_rec16(i, 0, frame == 0x17 ? 0 : frame);
    }
}


// ---------------------------------------------------------------------------
// sub_14408 (kFarH_14408) — conveyors ds:0xC299 (tile 0x3002/0x3004).
// Draws the belt with map tiles (frame ds:0x064e & 1 -> 0x1C00/0x1C20) and
// caps (4 frames, 0x1B80../0x1BE0..), then shifts the player left/right
// (rec[8]).
// Entry fields: rec[2]=x (col+2), rec[4]=y (row<<7), rec[6]=length (k*2),
// rec[8]=direction (0 — left, 1 — right).
// ---------------------------------------------------------------------------
void update_14408(WorldState& s)
{
    // ds:0x064e — frame counter 0..3 (loc_1440d..loc_14421).
    s.spawn.g064e = static_cast<uint16_t>(s.spawn.g064e + 1);
    if (s.spawn.g064e == 4)
        s.spawn.g064e = 0;

    EntityTable& t = T(s, 0xC299);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t x = t.rec16(i, 2);   // col + 2
        const uint16_t y = t.rec16(i, 4);   // row * 128
        const uint16_t len = t.rec16(i, 6); // k * 2
        const uint16_t dir = t.rec16(i, 8); // 0 = left, 1 = right

        // Index of the start map cell: row*128 + col.
        const int base = static_cast<int>(y) + static_cast<int>(x) - 2;

        // Belt (loc_14448): 0x1C00/0x1C20 per frame, a tile every 2 di steps.
        const uint16_t ribbon =
            static_cast<uint16_t>(0x1C00 + ((s.spawn.g064e & 1) << 5));
        for (uint16_t di = 0; di < len; ++di)
            s.level.linear_set(base + static_cast<int>(di >> 1), ribbon);

        // Caps: the start and end of the belt.
        const int end = base + static_cast<int>(len >> 1);
        if (dir == 1) {
            // loc_14484: right conveyor — 0x1B80 / 0x1C40 (+ frame<<5).
            s.level.linear_set(base,
                static_cast<uint16_t>(0x1B80 + (s.spawn.g064e << 5)));
            s.level.linear_set(end,
                static_cast<uint16_t>(0x1C40 + (s.spawn.g064e << 5)));
        } else {
            // loc_144f9: left conveyor — 0x1BE0 / 0x1CA0 (- frame<<5).
            s.level.linear_set(base,
                static_cast<uint16_t>(0x1BE0 - (s.spawn.g064e << 5)));
            s.level.linear_set(end,
                static_cast<uint16_t>(0x1CA0 - (s.spawn.g064e << 5)));
        }

        // Player collision with the belt (sub_13f5e): [x-2, x+len+2), y-0x20.
        const uint16_t ax = static_cast<uint16_t>(x - 2);
        const uint16_t bx = static_cast<uint16_t>(x + len + 2);
        if (collision::player_in_x_range(s, ax, bx,
                                         static_cast<uint16_t>(y - 0x20))) {
            if (dir == 0) {
                if (collision::can_move_left(
                        s, static_cast<uint16_t>(s.player.screen_x + s.camera.x),
                        s.player.screen_y))
                    s.player.screen_x =
                        static_cast<uint16_t>(s.player.screen_x - 1);
            }
            if (dir == 1) {
                if (collision::can_move_right(
                        s, static_cast<uint16_t>(s.player.screen_x + s.camera.x),
                        s.player.screen_y))
                    s.player.screen_x =
                        static_cast<uint16_t>(s.player.screen_x + 1);
            }
        }
        // Second zone (ds:0x0439): y+0x60, opposite direction.
        if (s.player.climbing
            && collision::player_in_x_range(s, ax, bx,
                                            static_cast<uint16_t>(y + 0x60))) {
            if (dir == 1) {
                if (collision::can_move_left(
                        s, static_cast<uint16_t>(s.player.screen_x + s.camera.x),
                        s.player.screen_y))
                    s.player.screen_x =
                        static_cast<uint16_t>(s.player.screen_x - 1);
            }
            if (dir == 0) {
                if (collision::can_move_right(
                        s, static_cast<uint16_t>(s.player.screen_x + s.camera.x),
                        s.player.screen_y))
                    s.player.screen_x =
                        static_cast<uint16_t>(s.player.screen_x + 1);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Far-handler dispatcher
// ---------------------------------------------------------------------------
void call_handler(WorldState& s, uint16_t offset)
{
    switch (offset) {
    // --- M5 ---
    case duke::data::kFarH_1687c: update_animated_1687c(s); break;
    case duke::data::kFarH_18349: update_objects_18349(s); break;
    case duke::data::kFarH_184d8: update_falling_184d8(s); break;
    case duke::data::kFarH_18e76: update_bouncing_18e76(s); break;
    case duke::data::kFarH_194cb: update_interactive_194cb(s); break;
    case duke::data::kFarH_1a0c7:
        update_falling_impl(s, 0xC915, s.spawn.g06f9, 0x3CA0);
        break;
    case duke::data::kFarH_1a2f6:
        update_falling_impl(s, 0x6E0B, s.spawn.g06fb, 0x3FC0);
        break;
    // --- M6 ---
    case duke::data::kFarH_140df: update_140df(s); break;
    case duke::data::kFarH_14408: update_14408(s); break;
    case duke::data::kFarH_14d6a: update_14d6a(s); break;
    case duke::data::kFarH_14fa8: update_14fa8(s); break;
    case duke::data::kFarH_151e4: update_151e4(s); break;
    case duke::data::kFarH_15901: update_15901(s); break;
    case duke::data::kFarH_15e51: update_15e51(s); break;
    case duke::data::kFarH_160ad: update_160ad(s); break;
    case duke::data::kFarH_166df: update_166df(s); break;
    case duke::data::kFarH_16db5: update_16db5(s); break;
    case duke::data::kFarH_172b7: update_172b7(s); break;
    case duke::data::kFarH_174f2: update_174f2(s); break;
    case duke::data::kFarH_177e1: update_177e1(s); break;
    case duke::data::kFarH_17ad3: update_17ad3(s); break;
    case duke::data::kFarH_17d43: update_17d43(s); break;
    case duke::data::kFarH_17e32: update_17e32(s); break;
    case duke::data::kFarH_17fb7: update_17fb7(s); break;
    case duke::data::kFarH_181bb: update_181bb(s); break;
    case duke::data::kFarH_1866a: update_1866a(s); break;
    case duke::data::kFarH_1930e: update_1930e(s); break;
    case duke::data::kFarH_19831: update_19831(s); break;
    case duke::data::kFarH_1ab88: update_1ab88(s); break;
    case duke::data::kFarH_1b0cc: update_1b0cc(s); break;
    case duke::data::kFarH_1c63b: update_1c63b(s); break;
    case duke::data::kFarH_1ca37: update_1ca37(s); break;
    case duke::data::kFarH_1cb22: update_1cb22(s); break;
    // --- M12: handlers for the other levels (episodes 1–3) ---------------------
    case duke::data::kFarH_1462c: update_1462c(s); break;
    case duke::data::kFarH_14776: update_14776(s); break;
    case duke::data::kFarH_14c28: update_14c28(s); break;
    case duke::data::kFarH_161f7: update_161f7(s); break;
    case duke::data::kFarH_1647b: update_1647b(s); break;
    case duke::data::kFarH_189d9: update_189d9(s); break;
    case duke::data::kFarH_19a08: update_1a008(s); break;
    case duke::data::kFarH_1a9a2: update_1a9a2(s); break;
    case duke::data::kFarH_1aa95: update_1aa95(s); break;
    case duke::data::kFarH_1ac7a: update_1ac7a(s); break;
    case duke::data::kFarH_1b064: update_1b064(s); break;
    case duke::data::kFarH_1b432: update_1b432(s); break;
    case duke::data::kFarH_1b904: update_1b904(s); break;
    case duke::data::kFarH_1bf05: update_1bf05(s); break;
    default:
        // Other far-handlers (outside decomp scope) — stub.
        break;
    }
}

} // namespace

// ============================================================================
// Public API
// ============================================================================

void register_handler(WorldState& s, uint16_t offset)
{
    EntityTable& t = T(s, 0x514B); // ds:0x514B, stride 4, count ds:0x554D
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i)
        if (t.rec16(i, 0) == offset)
            return;
    const size_t i = t.spawn_record();
    t.set_rec16(i, 0, offset);
    t.set_rec16(i, 2, 0x1097); // the original's code segment
}

uint16_t handler_count(const WorldState& s)
{
    return T(s, 0x514B).count();
}

uint16_t handler_at(const WorldState& s, uint16_t i)
{
    return T(s, 0x514B).rec16(i, 0);
}

bool two_tiles_solid(const WorldState& s, uint16_t x, uint16_t y)
{
    return two_tiles_solid_impl(s, x, y);
}

void spawn_effect_a(WorldState& s, uint16_t x, uint16_t y, uint16_t extra)
{
    spawn_effect_a_impl(s, x, y, extra);
}
void spawn_player_event(WorldState& s, uint16_t x, uint16_t y)
{
    spawn_player_event_impl(s, x, y);
}
void spawn_loose(WorldState& s, uint16_t x, uint16_t y, uint16_t extra)
{
    spawn_loose_impl(s, x, y, extra);
}
void spawn_effect_c(WorldState& s, uint16_t x, uint16_t y)
{
    spawn_effect_c_impl(s, x, y);
}
void spawn_effect_b(WorldState& s, uint16_t x, uint16_t y)
{
    spawn_effect_b_impl(s, x, y);
}
void spawn_multisprite(WorldState& s, uint16_t x, uint16_t y)
{
    spawn_multisprite_impl(s, x, y);
}

void update_static_objects(WorldState& s)
{
    s.render.phase_post = false;
    update_static_objects_impl(s);
}
void update_horizontal(WorldState& s)
{
    s.render.phase_post = false;
    update_horizontal_impl(s);
}
void update_effects_a(WorldState& s)
{
    s.render.phase_post = true;
    update_effects_a_impl(s);
}
void update_effects_c(WorldState& s)
{
    s.render.phase_post = true;
    update_effects_c_impl(s);
}
void update_player_events(WorldState& s)
{
    s.render.phase_post = true;
    update_player_events_impl(s);
}
void update_effects_b(WorldState& s)
{
    s.render.phase_post = true;
    update_effects_b_impl(s);
}
void update_multisprites(WorldState& s)
{
    s.render.phase_post = true;
    update_multisprites_impl(s);
}

void update_in_player_frame(WorldState& s)
{
    s.render.phase_post = false;

    // Order of sub_127e7 (lines 452-461):
    //   sub_11e1f (background — drawn separately by the renderer),
    //   sub_1aeaa (shooting enemy),
    //   sub_1929b (static),
    //   sub_1912f (horizontal),
    //   sub_16c02 (lift/exit), sub_1bb6d (secret), sub_1c3a9 (sprite),
    //   sub_141f2 (ascending objects), sub_1ad57 (device),
    //   sub_1c749 (table ds:0xD157).
    update_1aeaa(s);
    update_static_objects_impl(s);
    update_horizontal_impl(s);
    update_16c02(s);
    update_1bb6d(s);
    update_1c3a9(s);
    update_141f2(s);
    update_1ad57(s);
    update_1c749(s);
}

void update_post_logic(WorldState& s)
{
    s.render.phase_post = true;

    // sub_1f664 (lines 199-223): order of the subsystems.
    update_effects_a_impl(s);
    update_multisprites_impl(s);
    update_player_events_impl(s);
    update_effects_c_impl(s);
    projectiles::update_player_shots(s); // sub_122a3
    projectiles::update_projectiles(s);  // sub_12566
    update_effects_b_impl(s);

    const uint16_t n = handler_count(s);
    for (uint16_t i = 0; i < n; ++i)
        call_handler(s, handler_at(s, i));

    // sub_1f664: after the far-handlers (loc_1fa5d).
    update_loose(s);        // sub_13549
    update_tile_wobble(s);  // sub_1746d
}

namespace {

void replay_commands(renderer::Renderer& r, const std::vector<ObjectSpriteCmd>& cmds)
{
    // Original layout of the banks in memory:
    //   ds:0xA0EF (numbers) — block length 0x1f40: 50 sprites 16x16;
    //   ds:0xA0FB (object0..2) — each file 0x1f40 = 50 sprites;
    //   ds:0x637A (anim0..5) — each file 0x1e00 = 48 sprites (sub_1e97d
    //   loads anim* with a 0x1e00 step, not 50 sprites from the header);
    //   ds:0x5EC4 (man0..3) — each file 0x1e00 = 48 sprites.
    constexpr int kObjectSpritesPerFile = 0x1F40 / 0xA0; // 50
    constexpr int kAnimSpritesPerFile   = 0x1E00 / 0xA0; // 48

    for (const ObjectSpriteCmd& c : cmds) {
        const int idx = int(c.offset / 0xA0);
        renderer::AtlasId atlas;
        int sprite = 0;
        if (c.bank == SpriteBank::Anim) {
            const int set = std::clamp(idx / kAnimSpritesPerFile, 0, 5);
            atlas = static_cast<renderer::AtlasId>(
                int(renderer::AtlasId::Anim0) + set);
            sprite = idx % kAnimSpritesPerFile;
        } else if (c.bank == SpriteBank::Numbers) {
            atlas = renderer::AtlasId::Numbers;
            sprite = std::clamp(idx, 0, 49);
        } else {
            const int set = std::clamp(idx / kObjectSpritesPerFile, 0, 2);
            atlas = static_cast<renderer::AtlasId>(
                int(renderer::AtlasId::Object0) + set);
            sprite = idx % kObjectSpritesPerFile;
        }
        r.draw_sprite(renderer::SpriteRef{atlas, static_cast<uint16_t>(sprite)},
                      c.x, c.y);
    }
}

} // namespace

void draw_pre_commands(renderer::Renderer& r, const WorldState& s)
{
    // Shifted background tiles (M6, sub_1746D) — over the background, under the sprites.
    for (const TileOverlayCmd& t : s.render.tile_overlays)
        r.draw_tile(renderer::TileRef{t.code}, t.x, t.y);
    replay_commands(r, s.render.pre_player);
}

void draw_post_commands(renderer::Renderer& r, const WorldState& s)
{
    replay_commands(r, s.render.post_player);
}

void draw_commands(renderer::Renderer& r, const WorldState& s)
{
    replay_commands(r, s.render.pre_player);
    replay_commands(r, s.render.post_player);
}

void dump_tables(const WorldState& s, const char* path)
{
    std::ofstream out(path, std::ios::binary);
    if (!out)
        return;
    for (const EntityTable& t : s.tables.all()) {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "T %04x stride=%u count=%u counter=%04x\n",
                      unsigned(t.base()), unsigned(t.stride()), unsigned(t.count()),
                      unsigned(t.counter_addr()));
        out << buf;
        const size_t recs = size_t(t.count()) * size_t(t.stride());
        for (size_t i = 0; i < recs; i += 2) {
            const uint16_t v = t.get16(i);
            std::snprintf(buf, sizeof(buf), "%04x", unsigned(v));
            out << buf;
            out << ((i % t.stride()) + 2 == t.stride() ? '\n' : ' ');
            if (t.stride() == 2 || (i % t.stride()) + 2 >= t.stride())
                if (i + 2 < recs)
                    out << "";
        }
        out << "END\n";
    }
}

} // namespace duke::game::objects
