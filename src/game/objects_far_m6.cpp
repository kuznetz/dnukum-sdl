// ============================================================================
// objects_far_m6.cpp — far handlers of level 1 objects (M6).
//
// Ported from decomp/duke/inc (the source of truth); object names are
// TileObjectCode (docs/enemies.md, data/object_codes.hpp):
//   sub_140df  — ds:0x669F  — Box_Empty (0x3000)
//   sub_14d6a  — ds:0x772E  — Hazard_FlamethrowerRight (0x3009)
//   sub_14fa8  — ds:0x9B3A  — Hazard_FlamethrowerLeft (0x300A)
//   sub_15901  — ds:0xB6BC  — Enemy_FootTechbot (0x300C)
//   sub_15e51  — ds:0xA0FF  — Enemy_TankTechbot (0x300D)
//   sub_16db5  — ds:0x555D  — Box_Dynamite (0x3012)
//   sub_174f2  — ds:0x5A12  — Box_Soda / Item_Soda (0x3015/0x3052)
//   sub_177e1  — ds:0xD261  — Enemy_WallcrawlerRight / Left (0x3016/0x3017)
//   sub_17ad3  — ds:0xC01E  — Box_Turkey / Item_Turkey (0x3018/0x3051)
//   sub_17d43  — ds:0x3019  — Mech_FragileBridge (tile collapse)
//   sub_181bb  — ds:0x9D99  — Box_Football / Item_Football (0x301D/0x3050)
//   sub_1930e  — ds:0x7063  — Box_NuclearMolecule (0x3029)
//   sub_19831  — ds:0xB3D6  — Hazard_BlueReactor (0x302B)
//   sub_1ab88  — ds:0xAE44  — Enemy_RedBallBouncing (0x3031)
//   sub_1b0cc  — ds:0xA0BF  — Box_LetterD/U/K/E (0x3037..0x303A)
//   sub_1c63b  — ds:0x6B58  — Key_Red/Green/Blue/Purple (0x3044..0x3047)
//   sub_1ca37  — ds:0xB9DE  — Door_Red/Green/Blue/Purple (0x304C..0x304F)
//   sub_1cb22  — ds:0xCC84  — Hazard_SpikesUp / SpikesDown (0x3058/0x3059)
//
// Helpers: sub_156B2 (the common Box_Dynamite drawing per the ds:0x0650
// table) and sub_15D97 (the 2 halves of Enemy_TankTechbot). Secret screens
// (sub_21e14/21ea9/21f3e) — M12: the handler raises a
// objutil::request_secret request, the screen is driven by GameState::SecretDialog.
// ============================================================================

#include "game/objects.hpp"

#include <cstdint>

#include "data/sound_tables.hpp"
#include "game/collision.hpp"
#include "game/objects_common.hpp"
#include "game/projectiles.hpp"
#include "world/world.hpp"

namespace duke::game::objects {

using namespace duke::world;
using namespace duke::game::objutil;

namespace {

// ds:0x0698 — flat animation words of the big object 0x3012 (dx,dy pairs;
// the state grows by 2, so pairs are read).
inline constexpr int16_t kBigAnimWords[34] = {
    1,     0x100, 2,    0x80,  0,   0x40,  1,   0x20,  0,   0x10, 1,   8,
    0,     4,     1,    2,     0,   1,     1,   -1,    0,   -2,   1,   -4,
    0,     -8,    1,    -16,   0,   -32,   1,   -64,   0,   -128,
};

// sub_156b2: drawing of the big object 0x3012 per the ds:0x0650 table.
void draw_156b2(WorldState& s, uint16_t slot, uint16_t x, uint16_t y)
{
    const uint16_t w0 = (slot < 6) ? duke::data::kBigObjectSprites[slot][0] : 0xFFFF;
    const uint16_t w1 = (slot < 6) ? duke::data::kBigObjectSprites[slot][1] : 0xFFFF;
    const uint16_t w2 = (slot < 6) ? duke::data::kBigObjectSprites[slot][2] : 0xFFFF;
    const uint16_t w3 = (slot < 6) ? duke::data::kBigObjectSprites[slot][3] : 0xFFFF;
    const uint16_t w4 = (slot < 6) ? duke::data::kBigObjectSprites[slot][4] : 0xFFFF;
    const uint16_t w5 = (slot < 6) ? duke::data::kBigObjectSprites[slot][5] : 0xFFFF;

    const uint16_t ym100 = static_cast<uint16_t>(y - 0x100);
    const uint16_t ym80 = static_cast<uint16_t>(y - 0x80);

    if (s16(w0) > 0) {
        if (!outside(s, x, ym100))
            draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(w0 + 0x05A0),
                       x, ym100);
        if (!outside(s, static_cast<uint16_t>(x + 2), ym100))
            draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(w1 + 0x05A0),
                       static_cast<uint16_t>(x + 2), ym100);
    }
    if (!outside(s, x, ym80))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(w2 + 0x05A0), x, ym80);
    if (!outside(s, static_cast<uint16_t>(x + 2), ym80))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(w3 + 0x05A0),
                   static_cast<uint16_t>(x + 2), ym80);
    if (!outside(s, x, y))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(w4 + 0x05A0), x, y);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(w5 + 0x05A0),
                   static_cast<uint16_t>(x + 2), y);

    if (collision::object_hits_player(s, static_cast<uint16_t>(x + 2), y)
        || collision::object_hits_player(s, static_cast<uint16_t>(x + 1), ym80))
        s.player.hit = 1;
}

// sub_15d97: two-half Anim sprite (slot*0x140 + 0x1540).
void draw_15d97(WorldState& s, uint16_t slot, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(slot * 0x140 + 0x1540);
    if (!outside(s, x, y))
        draw_world(s, SpriteBank::Anim, si, x, y);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0),
                   static_cast<uint16_t>(x + 2), y);
    if (collision::object_hits_player(s, x, y)
        || collision::object_hits_player(s, static_cast<uint16_t>(x + 2), y))
        s.player.hit = 1;
}

} // namespace

// ---------------------------------------------------------------------------
// sub_140df — objects ds:0x669F (stride 6, count ds:0x43C)
// ---------------------------------------------------------------------------
void update_140df(WorldState& s)
{
    EntityTable& t = T(s, 0x669F);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (collision::player_shot_hits(s, x, y)) {
            t.set_rec16(i, 0, 0);
            spawn_multisprite(s, x, y);
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
            continue;
        }

        if (!outside(s, x, y))
            draw_world(s, SpriteBank::Object, 0, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_14d6a — horizontal objects ds:0x772E (stride 6, count ds:0x540)
// ---------------------------------------------------------------------------
void update_14d6a(WorldState& s)
{
    EntityTable& t = T(s, 0x772E);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        state = static_cast<uint16_t>(state + 1);
        t.set_rec16(i, 0, state);
        if (s16(state) < 0x0F)
            continue;

        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (state == 0x0F && !outside(s, x, y))
            play_sound(s, 0x2B);

        if (s16(state) < 0x19) {
            if ((state % 2) == 0)
                continue;
            if (outside(s, x, y))
                continue;
            draw_world(s, SpriteBank::Object, 0x0F00, x, y);
            continue;
        }

        if (s16(state) >= 0x2D) {
            if (s16(state) > 0x41)
                t.set_rec16(i, 0, 1);
            continue;
        }

        if (outside(s, x, y))
            continue;
        if (outside(s, static_cast<uint16_t>(x + 6), y))
            continue;

        const uint16_t off = static_cast<uint16_t>((state % 2) * 0x00A0);
        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(0x0FA0 + off), x, y);
        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(0x0FA0 + off),
                   static_cast<uint16_t>(x + 2), y);
        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(0x10E0 + off),
                   static_cast<uint16_t>(x + 4), y);

        if (collision::object_hits_player(s, x, y)
            || collision::object_hits_player(s, static_cast<uint16_t>(x + 2),
                                             static_cast<uint16_t>(y - 0x20))
            || collision::object_hits_player(s, static_cast<uint16_t>(x + 4), y))
            s.player.hit = 1;
    }
}

// ---------------------------------------------------------------------------
// sub_14fa8 — horizontal objects ds:0x9B3A (stride 6, count ds:0x542)
// ---------------------------------------------------------------------------
void update_14fa8(WorldState& s)
{
    EntityTable& t = T(s, 0x9B3A);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        state = static_cast<uint16_t>(state + 1);
        t.set_rec16(i, 0, state);
        if (s16(state) < 0x0F)
            continue;

        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (state == 0x0F && !outside(s, x, y))
            play_sound(s, 0x2B);

        if (s16(state) < 0x19) {
            if ((state % 2) == 0)
                continue;
            if (outside(s, x, y))
                continue;
            draw_world(s, SpriteBank::Object, 0x1220, x, y);
            continue;
        }

        if (s16(state) >= 0x2D) {
            if (s16(state) > 0x41)
                t.set_rec16(i, 0, 1);
            continue;
        }

        if (outside(s, x, y))
            continue;
        if (outside(s, static_cast<uint16_t>(x - 6), y))
            continue;

        const uint16_t off = static_cast<uint16_t>((state % 2) * 0x00A0);
        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(0x12C0 + off), x, y);
        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(0x12C0 + off),
                   static_cast<uint16_t>(x - 2), y);
        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(0x1400 + off),
                   static_cast<uint16_t>(x - 4), y);

        if (collision::object_hits_player(s, x, y)
            || collision::object_hits_player(s, static_cast<uint16_t>(x - 2), y)
            || collision::object_hits_player(s, static_cast<uint16_t>(x - 4), y))
            s.player.hit = 1;
    }
}

// ---------------------------------------------------------------------------
// sub_15901 — big objects ds:0xB6BC (stride 8, count ds:0x5AA)
// ---------------------------------------------------------------------------
void update_15901(WorldState& s)
{
    EntityTable& t = T(s, 0xB6BC);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        uint16_t flag = t.rec16(i, 6);

        // loc_1590d..loc_15943: the "object shown" flag is set when the object
        // IS IN FRAME (in the remake the condition was previously inverted).
        if (!outside(s, x, y) && flag == 0) {
            flag = 1;
            t.set_rec16(i, 6, 1);
        }
        uint16_t state = t.rec16(i, 0);
        if (state == 0 || flag == 0)
            continue;

        // Hit counter — ds:0x5081 (24609/2 = 0x5081, bx<<1 + 20609).
        uint16_t& hits = (i < s.spawn.g5081.size()) ? s.spawn.g5081[i]
                                                    : s.spawn.g5081[0];

        // loc_15959..loc_15d88: the hit block and the state machine. When
        // state >= 0x32 the original resets state to 1 and returns to
        // loc_15959 (loc_15d7d) — the repeat is handled by this loop.
        for (;;) {
            if (collision::player_shot_hits(s, static_cast<uint16_t>(x + 1),
                                            static_cast<uint16_t>(y - 0x80))
                || collision::player_shot_hits(s, static_cast<uint16_t>(x + 1), y)) {
                hits = static_cast<uint16_t>(hits + 1);
            }

            if (hits == 3) {
                // loc_1599d: explosion — 3 multisprites, 4 debris, effect B,
                // score 0x07D0, state 0.
                spawn_multisprite(s, static_cast<uint16_t>(x + 1),
                                  static_cast<uint16_t>(y - 0x100));
                spawn_multisprite(s, x, static_cast<uint16_t>(y - 0x80));
                spawn_multisprite(s, static_cast<uint16_t>(x + 2), y);
                spawn_loose(s, static_cast<uint16_t>(x + 1),
                            static_cast<uint16_t>(y - 0x80), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 2),
                            static_cast<uint16_t>(y - 0x40), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 2),
                            static_cast<uint16_t>(y - 0x80), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 1), y, 1);
                if (s.timers.anim_phase == 0)
                    spawn_effect_b(s, x, y);
                add_score(s, 0x07D0);
                t.set_rec16(i, 0, 0);
                break;
            }
            if (hits == 1 && s.timers.anim_phase == 0)
                spawn_effect_c(s, x, static_cast<uint16_t>(y - 0xC0));
            if (hits == 2 && s.timers.anim_phase == 0) {
                spawn_effect_c(s, static_cast<uint16_t>(x + 2),
                               static_cast<uint16_t>(y - 0xC0));
                spawn_effect_c(s, x, static_cast<uint16_t>(y - 0xC0));
            }

            if (s16(state) < 0x19) {
                // loc_15ad1..loc_15c0a: falling/support; the side is chosen
                // by comparing x with (player_x - 3).
                const uint16_t left_lim =
                    static_cast<uint16_t>(player_world_x(s) - 3);
                if (!two_tiles_solid(s, static_cast<uint16_t>(x + 1),
                                     static_cast<uint16_t>(y + 0x80))) {
                    // Free fall: sprite 2 (right) or 5 (left).
                    if (s16(x) > s16(left_lim))
                        draw_156b2(s, 2, x, y);
                    else
                        draw_156b2(s, 5, x, y);
                    y = static_cast<uint16_t>(y + 0x80);
                    t.set_rec16(i, 4, y);
                    break;
                }
                // Support under the object (loc_15b31): side → flag 1/2,
                // state++, Y alignment to the tile.
                if (s16(x) > s16(left_lim)) {
                    flag = 1;
                    t.set_rec16(i, 6, 1);
                    if (state != 0x0C)
                        draw_156b2(s, 0, x, y);
                } else {
                    if (state != 0x0C)
                        draw_156b2(s, 3, x, y);
                    flag = 2;
                    t.set_rec16(i, 6, 2);
                }
                state = static_cast<uint16_t>(state + 1);
                y = static_cast<uint16_t>((s16(y) >> 7) << 7);
                t.set_rec16(i, 0, state);
                t.set_rec16(i, 4, y);
                if (state != 0x0D)
                    break;
                // loc_15ba5: a shot in the direction of movement and frame 1/4.
                if (flag == 1) {
                    projectiles::spawn_projectile(s, 1, static_cast<uint16_t>(x - 1),
                                                  static_cast<uint16_t>(y - 0x50));
                    draw_156b2(s, 1, x, y);
                }
                if (flag == 2) {
                    projectiles::spawn_projectile(s, 2, static_cast<uint16_t>(x + 3),
                                                  static_cast<uint16_t>(y - 0x50));
                    draw_156b2(s, 4, x, y);
                }
                state = static_cast<uint16_t>(state + 1);
                t.set_rec16(i, 0, state);
                break;
            }

            if (s16(state) >= 0x32) {
                // loc_15d7d: reset to state 1 and repeat from loc_15959.
                state = 1;
                t.set_rec16(i, 0, 1);
                continue;
            }

            // loc_15c1f..loc_15d74: flight (state 0x19..0x31), dx/dy steps from
            // ds:0x0698 (state-0x19 and state-0x18).
            const int idx = int(s16(state)) - 0x19;
            const int16_t dx = (idx >= 0 && idx < 34) ? kBigAnimWords[idx] : 0;
            const int16_t dy = (idx + 1 >= 0 && idx + 1 < 34)
                                   ? kBigAnimWords[idx + 1] : 0;
            if (flag == 1) {
                // loc_15c29: landing on the tile above or movement to the left.
                if (two_tiles_solid(s, static_cast<uint16_t>(x + 1),
                                    static_cast<uint16_t>(y - 0x100))) {
                    y = static_cast<uint16_t>((s16(y) >> 7) << 7);
                    t.set_rec16(i, 4, y);
                    draw_156b2(s, 2, x, y);
                    t.set_rec16(i, 0, 1);
                    break;
                }
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x - 1), y))
                    x = static_cast<uint16_t>(x - dx);
                y = static_cast<uint16_t>(y - dy);
                t.set_rec16(i, 2, x);
                t.set_rec16(i, 4, y);
                draw_156b2(s, 2, x, y);
                t.set_rec16(i, 0, static_cast<uint16_t>(state + 2));
                break;
            }
            if (flag == 2) {
                // loc_15cd2: the same for the right direction (x+4, sprite 5).
                if (two_tiles_solid(s, static_cast<uint16_t>(x + 1),
                                    static_cast<uint16_t>(y - 0x100))) {
                    y = static_cast<uint16_t>((s16(y) >> 7) << 7);
                    t.set_rec16(i, 4, y);
                    draw_156b2(s, 5, x, y);
                    t.set_rec16(i, 0, 1);
                    break;
                }
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x + 4), y))
                    x = static_cast<uint16_t>(x + dx);
                y = static_cast<uint16_t>(y - dy);
                t.set_rec16(i, 2, x);
                t.set_rec16(i, 4, y);
                draw_156b2(s, 5, x, y);
                t.set_rec16(i, 0, static_cast<uint16_t>(state + 2));
                break;
            }
            // loc_15cc5 → loc_15d7d: flag not 1/2 — reset to state 1 and repeat.
            state = 1;
            t.set_rec16(i, 0, 1);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_15e51 — big objects ds:0xA0FF (stride 6, count ds:0x5AC)
// ---------------------------------------------------------------------------
void update_15e51(WorldState& s)
{
    // Frame/sprite-type counters (ds:0x06DE / ds:0x06DC).
    s.spawn.g06de = static_cast<uint16_t>(s.spawn.g06de + 1);
    if (s.spawn.g06de == 2) {
        s.spawn.g06de = 0;
        s.spawn.g06dc = static_cast<uint16_t>(s.spawn.g06dc + 1);
    }
    if (s.spawn.g06dc == 2)
        s.spawn.g06dc = 0;

    EntityTable& t = T(s, 0xA0FF);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        // Hit counter ds:0xD57E (bx<<1 + 54654).
        uint16_t& hits = (i < s.spawn.gd57e.size()) ? s.spawn.gd57e[i]
                                                    : s.spawn.gd57e[0];
        if (collision::player_shot_hits(s, x, y)
            || collision::player_shot_hits(s, static_cast<uint16_t>(x + 2), y)) {
            hits = static_cast<uint16_t>(hits + 1);
        }

        // loc_15ecd: destruction on the second hit.
        if (hits == 2) {
            spawn_multisprite(s, static_cast<uint16_t>(x + 2), y);
            spawn_multisprite(s, x, y);
            spawn_loose(s, static_cast<uint16_t>(x + 1), y, 1);
            add_score(s, 0x09C4);
            play_sound(s, 0x12);
            t.set_rec16(i, 0, 0);
            continue;
        }
        // loc_15f2c: effect on the first hit — at X+2.
        if (hits == 1 && s.timers.anim_phase == 0)
            spawn_effect_c(s, static_cast<uint16_t>(x + 2),
                           static_cast<uint16_t>(y - 0x40));

        // Gravity (loc_15f54): the support is checked at X without offset.
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x20);
            t.set_rec16(i, 4, y);
            draw_15d97(s, 0, x, y);
            continue;
        }

        // loc_15f88 (state 1): switch to 2 when t1(x,y) || !t2(x,y+0x80),
        // otherwise an x-- shift every other frame and drawing.
        if (t.rec16(i, 0) == 1) {
            if (collision::hit_breakable(s, x, y)
                || !collision::hit_breakable(s, x, static_cast<uint16_t>(y + 0x80))) {
                t.set_rec16(i, 0, 2);
                projectiles::spawn_projectile(s, 2, static_cast<uint16_t>(x + 4),
                                              static_cast<uint16_t>(y - 0x40));
            } else {
                uint16_t nx = x;
                if (s.spawn.g06de == 0)
                    nx = static_cast<uint16_t>(x - 1);
                t.set_rec16(i, 2, nx);
                draw_15d97(s, s.spawn.g06dc, nx, y);
            }
        }
        // loc_16001 (state 2): switch to 1 when t1(x+4,y) || !t2(x+4,y+0x80),
        // a shot to the left and frame x-1; otherwise an x++ shift every other frame.
        if (t.rec16(i, 0) == 2) {
            if (collision::hit_breakable(s, static_cast<uint16_t>(x + 4), y)
                || !collision::hit_breakable(s, static_cast<uint16_t>(x + 4),
                                             static_cast<uint16_t>(y + 0x80))) {
                t.set_rec16(i, 0, 1);
                projectiles::spawn_projectile(s, 1, static_cast<uint16_t>(x - 2),
                                              static_cast<uint16_t>(y - 0x40));
                draw_15d97(s, static_cast<uint16_t>(s.spawn.g06dc + 2),
                           static_cast<uint16_t>(x - 1), y);
            } else {
                uint16_t nx = x;
                if (s.spawn.g06de == 0)
                    nx = static_cast<uint16_t>(x + 1);
                t.set_rec16(i, 2, nx);
                draw_15d97(s, static_cast<uint16_t>(s.spawn.g06dc + 2), nx, y);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// sub_16db5 — rolling objects ds:0x555D (stride 12, count ds:0x5B8)
// ---------------------------------------------------------------------------
void update_16db5(WorldState& s)
{
    EntityTable& t = T(s, 0x555D);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;

        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        uint16_t flag = t.rec16(i, 6);

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (flag == 0 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite(s, x, y);
            flag = 1;
            t.set_rec16(i, 6, 1);
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
        }

        if (flag == 0) {
            if (!outside(s, x, y) && s16(state) < 0x0C)
                draw_world(s, SpriteBank::Object, 0, x, y);
            continue;
        }

        state = static_cast<uint16_t>(state + 1);
        t.set_rec16(i, 0, state);

        if (!outside(s, x, y) && s16(state) < 0x0C) {
            draw_world(s, SpriteBank::Anim, 0x4600, x, y);
            if (state % 2)
                draw_world(s, SpriteBank::Anim, 0x46A0, x, y);
        }

        if (s16(state) <= 0x0C)
            continue;

        if (state == 0x0E) {
            spawn_loose(s, x, y, 2);
            play_sound(s, 0x21);
            continue;
        }

        if (state == 0x11) {
            if (collision::hit_breakable(s, static_cast<uint16_t>(x - 2), y)) {
                t.set_rec16(i, 8, 0);
            } else if (collision::hit_breakable(
                           s, static_cast<uint16_t>(x - 2),
                           static_cast<uint16_t>(y + 0x80))) {
                spawn_loose(s, static_cast<uint16_t>(x - 2), y, 2);
            } else {
                t.set_rec16(i, 8, 0);
            }
            if (collision::hit_breakable(s, static_cast<uint16_t>(x + 2), y)) {
                t.set_rec16(i, 10, 0);
            } else if (collision::hit_breakable(
                           s, static_cast<uint16_t>(x + 2),
                           static_cast<uint16_t>(y + 0x80))) {
                spawn_loose(s, static_cast<uint16_t>(x + 2), y, 2);
            } else {
                t.set_rec16(i, 10, 0);
            }
        }

        if (state == 0x13) {
            if (t.rec16(i, 8)) {
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x - 4), y)
                    && collision::hit_breakable(
                        s, static_cast<uint16_t>(x - 4),
                        static_cast<uint16_t>(y + 0x80))) {
                    spawn_loose(s, static_cast<uint16_t>(x - 4), y, 2);
                } else {
                    t.set_rec16(i, 8, 0);
                }
            }
            if (t.rec16(i, 10)) {
                if (collision::hit_breakable(s, static_cast<uint16_t>(x + 4), y)) {
                    t.set_rec16(i, 10, 0);
                } else if (collision::hit_breakable(
                               s, static_cast<uint16_t>(x + 4),
                               static_cast<uint16_t>(y + 0x80))) {
                    spawn_loose(s, static_cast<uint16_t>(x + 4), y, 2);
                } else {
                    t.set_rec16(i, 10, 0);
                }
            }
        }

        if (state == 0x15) {
            if (t.rec16(i, 8)) {
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x - 6), y)
                    && collision::hit_breakable(
                        s, static_cast<uint16_t>(x - 6),
                        static_cast<uint16_t>(y + 0x80))) {
                    spawn_loose(s, static_cast<uint16_t>(x - 6), y, 2);
                } else {
                    t.set_rec16(i, 8, 0);
                }
            }
            if (t.rec16(i, 10)) {
                if (collision::hit_breakable(s, static_cast<uint16_t>(x + 6), y)) {
                    t.set_rec16(i, 10, 0);
                } else if (collision::hit_breakable(
                               s, static_cast<uint16_t>(x + 6),
                               static_cast<uint16_t>(y + 0x80))) {
                    spawn_loose(s, static_cast<uint16_t>(x + 6), y, 2);
                } else {
                    t.set_rec16(i, 10, 0);
                }
            }
        }

        if (state == 0x17) {
            if (t.rec16(i, 8)
                && !collision::hit_breakable(s, static_cast<uint16_t>(x - 8), y)
                && collision::hit_breakable(s, static_cast<uint16_t>(x - 8),
                                            static_cast<uint16_t>(y + 0x80))) {
                spawn_loose(s, static_cast<uint16_t>(x - 8), y, 2);
            }
            if (t.rec16(i, 10)
                && !collision::hit_breakable(s, static_cast<uint16_t>(x + 8), y)
                && collision::hit_breakable(s, static_cast<uint16_t>(x + 8),
                                            static_cast<uint16_t>(y + 0x80))) {
                spawn_loose(s, static_cast<uint16_t>(x + 8), y, 2);
            }
        }

        if (state == 0x18)
            t.set_rec16(i, 0, 0);
    }
}

// ---------------------------------------------------------------------------
// sub_172b7 — Enemy_SnakeTechbot (0x3013): a strip of 9 segments
// ds:0xABD4/0xB09C/0xD249, position ds:0xABD2, accumulators ds:0xABE6/0xB0AE
// ---------------------------------------------------------------------------
void update_172b7(WorldState& s)
{
    // loc_172b7: when gb636 == 0 (the chain is finished) — exit.
    if (s.spawn.gb636 == 0)
        return;

    // Phase 1 (loc_172c6): shift the arrays si=1..9 → si-1 and check activity.
    bool none_active = true;
    for (int si = 1; si < 10; ++si) {
        s.spawn.gabd4[size_t(si - 1)] = s.spawn.gabd4[size_t(si)];
        s.spawn.gb09c[size_t(si - 1)] = s.spawn.gb09c[size_t(si)];
        if (s.spawn.gd249[size_t(si)] != 0)
            none_active = false;
    }

    if (none_active) {
        // All segments inactive: finish (gb636 = 0, score, g5310 = 1).
        s.spawn.gb636 = 0;
        add_score(s, 0x2710);
        s.spawn.g5310 = 1;
        return;
    }

    // loc_1731d: position accumulators (auxiliary, not used for movement).
    const uint16_t idx = s.spawn.gabd2;
    s.spawn.g06e6 = static_cast<uint16_t>(s.spawn.g06e6 + duke::data::kSnakeXDelta[idx]);
    s.spawn.gb0ae = static_cast<uint16_t>(s.spawn.gb0ae + (duke::data::kSnakeYDelta[idx] << 6));

    // Loop over segments si=1..9.
    for (int si = 1; si < 10; ++si) {
        const uint16_t x = s.spawn.gabd4[size_t(si)];
        const uint16_t y = s.spawn.gb09c[size_t(si)];

        // loc_17343: drawing and player damage — only if the point is visible and
        // the segment is active (otherwise jump to loc_173c1).
        if (!outside(s, x, y) && s.spawn.gd249[size_t(si)] != 0) {
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x4B00 + s.spawn.g06e3), x, y);
            if (collision::object_hits_player(s, x, y))
                s.player.hit = 1;
        }

        // loc_173c1: animation — executed for each of the 9 segments.
        if (s.timers.anim_phase)
            s.spawn.g06e3 = static_cast<uint16_t>(s.spawn.g06e3 + 0xA0);
        if (s.spawn.g06e3 == 0x460)
            s.spawn.g06e3 = 0;

        // loc_173dc: player shot (sub_13ec8) at the point (x, y-0x80).
        if (s.spawn.gd249[size_t(si)] != 0
            && collision::player_shot_hits(s, x, static_cast<uint16_t>(y - 0x80))) {
            spawn_loose(s, x, y, 3);       // sub_134f6(3, x, y)
            add_score(s, 0x3E8);
            play_sound(s, 0x0A);
            spawn_multisprite(s, x, static_cast<uint16_t>(y - 0x80));
            s.spawn.gd249[size_t(si)] = 0;
        }
    }

    // Position counter: gabd2++, reset at 0x27.
    s.spawn.gabd2 = static_cast<uint16_t>(s.spawn.gabd2 + 1);
    if (s.spawn.gabd2 == 0x27)
        s.spawn.gabd2 = 0;
}

// ---------------------------------------------------------------------------
// sub_174f2 — objects ds:0x5A12 (stride 6, count ds:0x5BC)
// ---------------------------------------------------------------------------
void update_174f2(WorldState& s)
{
    if (s.timers.anim_phase == 0)
        s.spawn.g06e7 = static_cast<uint16_t>(s.spawn.g06e7 + 0xA0);
    if (s.spawn.g06e7 == 0x280)
        s.spawn.g06e7 = 0;

    EntityTable& t = T(s, 0x5A12);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (s16(state) >= 3 && outside(s, x, y)) {
            t.set_rec16(i, 0, 0);
            state = 0;
        }
        if (state == 0)
            continue;
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            if (s16(state) < 3) {
                y = static_cast<uint16_t>(y + 0x80);
                t.set_rec16(i, 4, y);
            }
        }

        if (s16(state) >= 3) {
            // Rising (flight after the shot): the original writes Y back into the record
            // (sub_174f2, loc_175bb: [bx+4] -= 0x40 when ds:0x0437 != 0).
            if (s.timers.anim_phase) {
                y = static_cast<uint16_t>(y - 0x40);
                t.set_rec16(i, 4, y);
            }
            if (two_tiles_solid(s, x, static_cast<uint16_t>(y - 0x40))) {
                spawn_loose(s, x, y, 1);
                t.set_rec16(i, 0, 0);
                continue;
            }
            if (collision::object_hits_player(s, x, y)) {
                t.set_rec16(i, 0, 0);
                add_score(s, 0x03E8);
                spawn_effect_a(s, x, y, 0x03C0);
                play_sound(s, 0x10);
                continue;
            }
        }

        if (collision::player_shot_hits(s, x, y)) {
            if (state == 1) {
                spawn_multisprite(s, x, y);
                t.set_rec16(i, 0, 2);
                if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                    add_score(s, 0x01F4);
                    spawn_effect_a(s, x, y, 0x0280);
                }
            } else if (state == 2) {
                t.set_rec16(i, 0, 3);
                play_sound(s, 0x02);
            }
        }

        state = t.rec16(i, 0);
        if (state == 2 && collision::object_hits_player(s, x, y)) {
            t.set_rec16(i, 0, 0);
            add_score(s, 0x00C8);
            spawn_effect_a(s, x, y, 0x0140);
            hud_inc(s);
            play_sound(s, 0x01);
            if (s.spawn.g5554) {
                // sub_21e14 — «Secret Tip: Drink soda…» (M12).
                request_secret(s, data::SecretScreen::Soda);
                s.spawn.g5554 = 0;
            }
            state = 0;
        }

        if (state == 1)
            draw_world(s, SpriteBank::Object, 0x3F20, x, y);
        if (state == 2)
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x5000 + s.spawn.g06e7), x, y);
        if (s16(state) >= 3)
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x5280 + s.spawn.g06e7), x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_160ad — Box_Robohand (0x3020), globals g0530/g0532/g0534/gcc82
// ---------------------------------------------------------------------------
void update_160ad(WorldState& s)
{
    if (s.spawn.gcc82)
        return;

    uint16_t x = s.spawn.g0530;
    uint16_t y = s.spawn.g0532;

    if (outside(s, x, y))
        return;

    if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
        y = static_cast<uint16_t>(y + 0x80);
        s.spawn.g0532 = y;
    }

    if (collision::object_hits_player(s, x, y) && s.spawn.g0534) {
        s.spawn.gcc82 = 1;
        spawn_effect_a(s, x, y, 0x03C0);
        add_score(s, 0x03E8);
        play_sound(s, 0x0C);
        // sub_228da(0x2760) — the icon on the HUD panel, not in the world:
        // hud::draw_hud() draws it from ds:0xCC82 every frame.
        return;
    }

    if (!s.spawn.g0534) {
        if (collision::player_shot_hits(s, x, y)) {
            spawn_multisprite(s, x, y);
            s.spawn.g0534 = 1;
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
        }
    }

    if (s.spawn.g0534 == 0)
        draw_world(s, SpriteBank::Object, 0, x, y);
    else
        draw_world(s, SpriteBank::Object, 0x2760, x, y);
}

// ---------------------------------------------------------------------------
// sub_177e1 — objects ds:0xD261 (stride 6, count ds:0x5BE)
// ---------------------------------------------------------------------------
void update_177e1(WorldState& s)
{
    s.spawn.g06e9 = static_cast<uint16_t>(s.spawn.g06e9 + 0xA0);
    s.spawn.g06eb = static_cast<uint16_t>(s.spawn.g06eb - 0xA0);
    if (s.spawn.g06eb == 0xFF60)
        s.spawn.g06eb = 0x01E0;
    if (s.spawn.g06e9 == 0x280)
        s.spawn.g06e9 = 0;

    EntityTable& t = T(s, 0xD261);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        // State changes (loc_17848..loc_17a47): the original switches
        // direction when `!t1 || t2`, where t1 — the tile on the wall side
        // (x-2 for 1/2, x+2 for 3/4), t2 — the tile under the object itself.
        if (state == 1) {
            y = static_cast<uint16_t>(y - 8);
            t.set_rec16(i, 4, y);
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x5500 + s.spawn.g06e9), x, y);
            if (!two_tiles_solid(s, static_cast<uint16_t>(x - 2), y)
                || two_tiles_solid(s, x, y))
                t.set_rec16(i, 0, 2);
            state = t.rec16(i, 0);
        } else if (state == 2) {
            y = static_cast<uint16_t>(y + 8);
            t.set_rec16(i, 4, y);
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x5500 + s.spawn.g06eb), x, y);
            if (!two_tiles_solid(s, static_cast<uint16_t>(x - 2),
                                 static_cast<uint16_t>(y + 0x80))
                || two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80)))
                t.set_rec16(i, 0, 1);
            state = t.rec16(i, 0);
        } else if (state == 3) {
            y = static_cast<uint16_t>(y - 8);
            t.set_rec16(i, 4, y);
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x5780 + s.spawn.g06e9), x, y);
            if (!two_tiles_solid(s, static_cast<uint16_t>(x + 2), y)
                || two_tiles_solid(s, x, y))
                t.set_rec16(i, 0, 4);
            state = t.rec16(i, 0);
        } else if (state == 4) {
            y = static_cast<uint16_t>(y + 8);
            t.set_rec16(i, 4, y);
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(0x5780 + s.spawn.g06eb), x, y);
            if (!two_tiles_solid(s, static_cast<uint16_t>(x + 2),
                                 static_cast<uint16_t>(y + 0x80))
                || two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80)))
                t.set_rec16(i, 0, 3);
            state = t.rec16(i, 0);
        }

        if (collision::player_shot_hits(s, x, y)) {
            spawn_loose(s, x, y, 1);
            spawn_effect_c(s, x, static_cast<uint16_t>(y - 0x40));
            add_score(s, 0x0064);
            play_sound(s, 0x12);
            t.set_rec16(i, 0, 0);
            state = 0;
        }
        if (state != 0 && collision::object_hits_player(s, x, y))
            s.player.hit = 1;
    }
}

// ---------------------------------------------------------------------------
// sub_17ad3 — objects ds:0xC01E (stride 6, count ds:0x5C0)
// ---------------------------------------------------------------------------
void update_17ad3(WorldState& s)
{
    EntityTable& t = T(s, 0xC01E);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (collision::object_hits_player(s, x, y)) {
            if (s16(state) > 1 && s.spawn.g637e) {
                s.spawn.g637e = 0;
                // sub_21ea9 — «Secret Tip: Eat turkey…» (M12).
                request_secret(s, data::SecretScreen::Turkey);
            }
            if (state == 2) {
                t.set_rec16(i, 0, 0);
                add_score(s, 0x0064);
                spawn_effect_a(s, x, y, 0);
                play_sound(s, 0x01);
                hud_inc(s);
                state = 0;
            } else if (state == 3) {
                t.set_rec16(i, 0, 0);
                add_score(s, 0x00C8);
                spawn_effect_a(s, x, y, 0x0140);
                play_sound(s, 0x01);
                hud_inc(s);
                hud_inc(s);
                state = 0;
            }
        }

        if (state != 3 && collision::player_shot_hits(s, x, y)) {
            if (state == 1) {
                spawn_multisprite(s, x, y);
                if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                    add_score(s, 0x01F4);
                    spawn_effect_a(s, x, y, 0x0280);
                }
                t.set_rec16(i, 0, 2);
                state = 2;
            } else if (state == 2) {
                t.set_rec16(i, 0, 3);
                state = 3;
            }
        }

        if (state == 1)
            draw_world(s, SpriteBank::Object, 0x3F20, x, y);
        else if (state == 2)
            draw_world(s, SpriteBank::Object, 0x1B80, x, y);
        else if (state == 3)
            draw_world(s, SpriteBank::Object, 0x1C20, x, y);

        if (s16(state) > 1 && s.spawn.g637e
            && collision::object_hits_player(s, x, y)) {
            s.spawn.g637e = 0;
            // sub_21ea9 — «Secret Tip: Eat turkey…» (M12).
            request_secret(s, data::SecretScreen::Turkey);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_17d43 — bridge ds:0x3019 (collapse of a tile row)
// ---------------------------------------------------------------------------
void update_17d43(WorldState& s)
{
    if (!s.spawn.gc281)
        return;

    const uint16_t col_a = static_cast<uint16_t>(s.spawn.gb62e - 2);
    const uint16_t col_b = static_cast<uint16_t>(s.spawn.gb62e + s.spawn.gd136);
    const uint16_t row_y = static_cast<uint16_t>(s.spawn.gb632 - 0x20);

    if (collision::player_in_x_range(s, col_a, col_b, row_y)) {
        if (s.spawn.gd155 == 2) {
            const int row = int(s16(s.spawn.gd4bb));
            const int col0 = int(s16(s.spawn.gd4b9)) - 2;
            const int steps = int(s16(s.spawn.gd136)) >> 1;
            for (int si = 0; si < steps; ++si) {
                const int col = col0 + si;
                const uint16_t v = s.level.linear_at((row - 1) * 128 + col);
                s.level.linear_set(row * 128 + col, v);
                const uint16_t wx = static_cast<uint16_t>(s.spawn.gb62e * 2 + si * 2);
                if (si % 2)
                    spawn_multisprite(s, wx, s.spawn.gb632);
                else
                    spawn_loose(s, wx, s.spawn.gb632, 1);
            }
            s.spawn.gc281 = 0;
            s.spawn.gd155 = 0;
        }
        s.spawn.gd155 = 1;
        return;
    }

    if (s.spawn.gd155 == 1)
        s.spawn.gd155 = 2;
}

// ---------------------------------------------------------------------------
// sub_17e32 — Hazard_ForceFieldHoriz (0x301A), table ds:0xB3D6.
// rec[0]=x, rec[2]=y, rec[4]=activity flag. Animation ds:0x06ed (4 frames):
// Object 0x1F40+ (normal field) / Object 0x21C0+ (player in the zone, ds:0x6379=1),
// sound 0x15 when ds:0x0437 == 0.
// ---------------------------------------------------------------------------
void update_17e32(WorldState& s)
{
    // ds:0x06ed — frame counter (+0xA0, reset at 0x280).
    s.spawn.g06ed = static_cast<uint16_t>(s.spawn.g06ed + 0xA0);
    if (s.spawn.g06ed == 0x280)
        s.spawn.g06ed = 0;

    EntityTable& t = T(s, 0xB3D6);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        // rec[4] == 0 — the record is inactive (extinguished by the reactor explosion).
        if (t.rec16(i, 4) == 0)
            continue;

        const uint16_t x = t.rec16(i, 0);
        const uint16_t y = t.rec16(i, 2);

        // sub_13bde: point off-screen — skip.
        if (outside(s, x, y))
            continue;

        // sub_13e83: player in the field zone → active sprite and damage.
        if (collision::object_hits_player(s, x, y)) {
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(0x21C0 + s.spawn.g06ed), x, y);
            s.player.hit = 1;
        } else {
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(0x1F40 + s.spawn.g06ed), x, y);
        }

        // sub_109b2(0x15): the field hum when ds:0x0437 == 0.
        if (s.timers.anim_phase == 0)
            play_sound(s, 0x15);
    }
}
// ---------------------------------------------------------------------------
// sub_17f29(frame, x, y) — drawing the fan (Anim 0x6180 + frame*0x140):
// two 16x16 halves: the upper at (x, y-0x80) without +0x10, the lower at (x, y) with +0x10.
// ---------------------------------------------------------------------------
void draw_17f29(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x140 + 0x6180);
    if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, si, x, y, 0);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0), x, y, 0x10);
}

// ---------------------------------------------------------------------------
// sub_17fb7 — Hazard_FanLeft / Hazard_FanRight (table ds:0x798C, stride 8,
// count ds:0x05C4). rec[0]=state (1 — left, 2 — right, 3..0x19 — destruction),
// rec[2]=x, rec[4]=y, rec[6]=animation frame 0..3.
// ---------------------------------------------------------------------------
void update_17fb7(WorldState& s)
{
    EntityTable& t = T(s, 0x798C);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);

        // loc_17fc3: the animation frame grows only in active states.
        if (state != 0) {
            if (s16(state) <= 3 || state == 5 || state == 9
                || state == 0x0F || state == 0x19) {
                t.set_rec16(i, 6, static_cast<uint16_t>(t.rec16(i, 6) + 1));
            }
        }
        // loc_18004: wrap 4.
        if (t.rec16(i, 6) == 4)
            t.set_rec16(i, 6, 0);

        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);

        // loc_18014: outside the frame (x, y) or (x, y-0x80) — skip.
        if (outside(s, x, y))
            continue;
        if (outside(s, x, static_cast<uint16_t>(y - 0x80)))
            continue;

        // loc_18041: player shot at (x, y) or (x, y-0x80) → destruction.
        if (collision::player_shot_hits(s, x, y) != 0
            || collision::player_shot_hits(s, x,
                                           static_cast<uint16_t>(y - 0x80)) != 0) {
            // loc_1806b: state 1/2 → +1000 score; state = 3; sound 0x12;
            // effect sub_137d4(x, y-0xC0).
            if (state == 1 || state == 2)
                add_score(s, 0x03E8);
            state = 3;
            t.set_rec16(i, 0, state);
            s.sounds.push(0x12);
            spawn_effect_c(s, x, static_cast<uint16_t>(y - 0xC0));
        }

        // loc_180a8: destruction animation state 3..0x19 → reset to 0 at 0x1A.
        if (s16(state) >= 3)
            state = static_cast<uint16_t>(state + 1);
        if (state == 0x1A)
            state = 0;
        t.set_rec16(i, 0, state);

        // loc_180c2: drawing sub_17f29(rec[6], x, y).
        draw_17f29(s, t.rec16(i, 6), x, y);

        // loc_180c2/18141: air stream — pushing the player.
        if (state == 1) {
            // Left fan: points (x-2..x-6, y-0x40) → step left.
            if (collision::object_hits_player(s, static_cast<uint16_t>(x - 2),
                                              static_cast<uint16_t>(y - 0x40))
                || collision::object_hits_player(s, static_cast<uint16_t>(x - 4),
                                                 static_cast<uint16_t>(y - 0x40))
                || collision::object_hits_player(s, static_cast<uint16_t>(x - 6),
                                                 static_cast<uint16_t>(y - 0x40))) {
                if (collision::can_move_left(s, player_world_x(s),
                                             s.player.screen_y))
                    s.player.screen_x =
                        static_cast<uint16_t>(s.player.screen_x - 1);
            }
        } else if (state == 2) {
            // Right fan: points (x+2..x+6, y-0x40) → step right.
            if (collision::object_hits_player(s, static_cast<uint16_t>(x + 2),
                                              static_cast<uint16_t>(y - 0x40))
                || collision::object_hits_player(s, static_cast<uint16_t>(x + 4),
                                                 static_cast<uint16_t>(y - 0x40))
                || collision::object_hits_player(s, static_cast<uint16_t>(x + 6),
                                                 static_cast<uint16_t>(y - 0x40))) {
                if (collision::can_move_right(s, player_world_x(s),
                                              s.player.screen_y))
                    s.player.screen_x =
                        static_cast<uint16_t>(s.player.screen_x + 1);
            }
        }
    }
}
// ---------------------------------------------------------------------------
// sub_181bb — objects ds:0x9D99 (stride 8, count ds:0x5C6)
// ---------------------------------------------------------------------------
void update_181bb(WorldState& s)
{
    EntityTable& t = T(s, 0x9D99);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (collision::object_hits_player(s, x, y) && t.rec16(i, 6) != 0) {
            t.set_rec16(i, 0, 0);
            spawn_effect_a(s, x, y, 0);
            add_score(s, 0x0064);
            play_sound(s, 0x10);
            continue;
        }

        if (t.rec16(i, 6) == 0 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite(s, x, y);
            t.set_rec16(i, 6, 1);
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
        }

        if (t.rec16(i, 6) == 0)
            draw_world(s, SpriteBank::Object, 0x3E80, x, y);
        else
            draw_world(s, SpriteBank::Object, 0x2440, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1930e — objects ds:0x7063 (stride 6, count ds:0x5D6)
// ---------------------------------------------------------------------------
void update_1930e(WorldState& s)
{
    s.spawn.g06f5 = static_cast<uint16_t>(s.spawn.g06f5 + 0xA0);
    if (s.spawn.g06f5 == 0x5A0)
        s.spawn.g06f5 = 0;

    EntityTable& t = T(s, 0x7063);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (state == 1 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite(s, x, y);
            t.set_rec16(i, 0, 2);
            state = 2;
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
        }

        if (state == 2 && collision::object_hits_player(s, x, y)) {
            t.set_rec16(i, 0, 0);
            s.timers.hud_counter = 9;
            add_score(s, 0x03E8);
            spawn_effect_a(s, x, y, 0x03C0);
            hud_refresh(s);
            play_sound(s, 0x04);
            if (s.spawn.g5ec8) {
                s.spawn.g5ec8 = 0;
                // sub_21f3e — «Secret Tip: The nuclear molecule…» (M12).
                request_secret(s, data::SecretScreen::NuclearMolecule);
            }
            continue;
        }

        if (state == 1) {
            draw_world(s, SpriteBank::Object, 0, x, y);
            continue;
        }
        // sub_1930e: ds:0xa0fb/0xa0fd — the Object bank (like state 1).
        if (!outside(s, x, y))
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(0x2E40 + s.spawn.g06f5), x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_19831 — "boss"/secret (tile 0x302B; flags ds:0xC8E9/0xD572/0xD56E)
// ---------------------------------------------------------------------------
namespace {

void boss_explosion(WorldState& s, uint16_t x, uint16_t y, int idx)
{
    switch (idx) {
    case 0: // 0x9307
        spawn_loose(s, static_cast<uint16_t>(x - 1), y, 1);
        break;
    case 6: // 0x931b
        spawn_loose(s, static_cast<uint16_t>(x - 2),
                    static_cast<uint16_t>(y - 0x80), 1);
        break;
    case 8: // 0x95ac -> 19f1c
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 1);
        break;
    case 11: // 0x9334
        spawn_loose(s, x, static_cast<uint16_t>(y + 0x80), 1);
        spawn_loose(s, static_cast<uint16_t>(x - 1),
                    static_cast<uint16_t>(y + 0x180), 1);
        spawn_loose(s, x, static_cast<uint16_t>(y - 0x180), 1);
        spawn_loose(s, static_cast<uint16_t>(x + 2), y, 3);
        spawn_loose(s, x, static_cast<uint16_t>(y + 0x80), 3); // loc_19ca4: X, not X+2
        break;
    case 13: // 0x9396
        spawn_loose(s, static_cast<uint16_t>(x + 2),
                    static_cast<uint16_t>(y - 0x80), 1);
        break;
    case 15: // 0x93ae
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 1);
        spawn_loose(s, static_cast<uint16_t>(x + 2), y, 1);
        spawn_loose(s, static_cast<uint16_t>(x - 3),
                    static_cast<uint16_t>(y - 0x100), 1);
        spawn_multisprite(s, static_cast<uint16_t>(x - 1), y);
        break;
    case 16: // 0x93fa -> 19d6a, then 19f1c
        spawn_multisprite(s, static_cast<uint16_t>(x + 3),
                          static_cast<uint16_t>(y - 0x100));
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 1);
        break;
    case 21: // 0x940f -> 19d7f, then 19f07, 19f1c
        spawn_effect_b(s, x, static_cast<uint16_t>(y + 0x40));
        spawn_effect_b(s, static_cast<uint16_t>(x - 1),
                       static_cast<uint16_t>(y - 0x40));
        spawn_loose(s, x, static_cast<uint16_t>(y + 0x80), 3);
        spawn_multisprite(s, static_cast<uint16_t>(x + 2), y);
        spawn_multisprite(s, static_cast<uint16_t>(x - 1),
                          static_cast<uint16_t>(y + 0x180));
        spawn_loose(s, static_cast<uint16_t>(x - 1),
                    static_cast<uint16_t>(y + 0x180), 1);
        spawn_loose(s, x, static_cast<uint16_t>(y - 0x180), 3);
        spawn_loose(s, static_cast<uint16_t>(x + 2),
                    static_cast<uint16_t>(y - 0x80), 3);
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 1);
        break;
    case 22: // 0x9489 -> 19df9, then 19f1c
        spawn_multisprite(s, static_cast<uint16_t>(x + 1),
                          static_cast<uint16_t>(y + 0x80));
        spawn_multisprite(s, static_cast<uint16_t>(x - 2),
                          static_cast<uint16_t>(y - 0x100));
        spawn_loose(s, static_cast<uint16_t>(x + 2), y, 1);
        spawn_loose(s, static_cast<uint16_t>(x - 3),
                    static_cast<uint16_t>(y - 0x100), 3);
        spawn_multisprite(s, static_cast<uint16_t>(x - 1), y);
        spawn_multisprite(s, static_cast<uint16_t>(x + 3),
                          static_cast<uint16_t>(y - 0x100));
        spawn_loose(s, static_cast<uint16_t>(x - 1), y, 1);
        spawn_loose(s, static_cast<uint16_t>(x - 2),
                    static_cast<uint16_t>(y - 0x80), 3);
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 1);
        break;
    case 27: // 0x951c -> 19e8c, then 19f07, 19f1c
        spawn_effect_b(s, static_cast<uint16_t>(x + 3),
                       static_cast<uint16_t>(y - 0x80));
        spawn_effect_b(s, static_cast<uint16_t>(x + 2),
                       static_cast<uint16_t>(y + 0x100));
        spawn_loose(s, x, static_cast<uint16_t>(y + 0x80), 1);
        spawn_multisprite(s, static_cast<uint16_t>(x + 2), y);
        spawn_multisprite(s, static_cast<uint16_t>(x - 1),
                          static_cast<uint16_t>(y + 0x180));
        spawn_loose(s, static_cast<uint16_t>(x - 1),
                    static_cast<uint16_t>(y + 0x180), 3);
        spawn_loose(s, x, static_cast<uint16_t>(y - 0x180), 1);
        spawn_loose(s, static_cast<uint16_t>(x + 2),
                    static_cast<uint16_t>(y - 0x80), 3);
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 1);
        break;
    case 29: // 0x95c3 -> 19f33
        spawn_effect_b(s, static_cast<uint16_t>(x - 2),
                       static_cast<uint16_t>(y - 0x180));
        spawn_multisprite(s, static_cast<uint16_t>(x + 1),
                          static_cast<uint16_t>(y + 0x80));
        spawn_multisprite(s, x, y);
        spawn_loose(s, static_cast<uint16_t>(x + 2), y, 3);
        spawn_loose(s, static_cast<uint16_t>(x - 3),
                    static_cast<uint16_t>(y - 0x100), 3);
        spawn_multisprite(s, static_cast<uint16_t>(x - 1), y);
        spawn_multisprite(s, static_cast<uint16_t>(x + 3),
                          static_cast<uint16_t>(y - 0x100));
        spawn_loose(s, static_cast<uint16_t>(x - 1), y, 1);
        spawn_loose(s, static_cast<uint16_t>(x - 2),
                    static_cast<uint16_t>(y - 0x80), 1);
        spawn_loose(s, static_cast<uint16_t>(x + 1),
                    static_cast<uint16_t>(y + 0x100), 3);
        spawn_effect_a(s, static_cast<uint16_t>(x - 1), y, 0x0780);
        spawn_effect_a(s, static_cast<uint16_t>(x + 1), y, 0x0780);
        break;
    default:
        break;
    }
}

} // namespace

void update_19831(WorldState& s)
{
    s.spawn.g06f7 = static_cast<uint16_t>(s.spawn.g06f7 + 0xA0);
    if (s.spawn.g06f7 == 0x320)
        s.spawn.g06f7 = 0;

    const uint16_t x = s.spawn.gc68d;
    const uint16_t y = s.spawn.gc68f;

    if (outside(s, x, y)) {
        if (s16(s.spawn.gd572) >= 2) {
            s.spawn.gd572 = 0;
            EntityTable& t = T(s, 0xB3D6);
            for (uint16_t i = 0; i < t.count(); ++i)
                t.set_rec16(i, 4, 0);
        }
        return;
    }

    // loc_1988c: pause, only if the reactor is already hit and the phase has not
    // started yet (ds:0xC8E9 != 0 && ds:0xD572 == 0).
    if (s.spawn.gc8e9 && !s.spawn.gd572)
        return;

    // loc_1989d..loc_19951: shot hits in the three reactor points — only
    // while it is intact (when gc8e9 != 0 the original jumps straight to loc_19b00).
    bool hurt = false;
    if (!s.spawn.gc8e9) {
        const uint16_t ys[3] = {y, static_cast<uint16_t>(y - 0x80),
                                static_cast<uint16_t>(y - 0x100)};
        for (int k = 0; k < 3; ++k) {
            if (!collision::player_shot_hits(s, x, ys[k]))
                continue;
            s.spawn.gd56e = static_cast<uint16_t>(s.spawn.gd56e - 1);
            spawn_multisprite(s, x, ys[k]);
            if (s.spawn.gd56e == 0)
                s.spawn.gc8e9 = 1;
            hurt = true;
            play_sound(s, 0x0A);
        }
    }

    if (s.spawn.gc8e9) {
        draw_world(s, SpriteBank::Object, 0x3840, x, y);
        if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
            draw_world(s, SpriteBank::Object, 0x3840, x,
                       static_cast<uint16_t>(y - 0x80));
        if (!outside(s, x, static_cast<uint16_t>(y - 0x100)))
            draw_world(s, SpriteBank::Object, 0x3840, x,
                       static_cast<uint16_t>(y - 0x100));

        s.spawn.gd572 = static_cast<uint16_t>(s.spawn.gd572 + 1);
        if (s.timers.anim_phase == 0)
            spawn_effect_c(s, static_cast<uint16_t>(x - 1), y);
        if (s.timers.anim_phase == 0x40)
            spawn_effect_c(s, static_cast<uint16_t>(x + 1), y);

        if (s.spawn.gd572 == 0x20) {
            s.spawn.gd572 = 0;
            EntityTable& t = T(s, 0xB3D6);
            for (uint16_t i = 0; i < t.count(); ++i)
                t.set_rec16(i, 4, 0);
            add_score(s, 0x4E20);
            play_sound(s, 0x11);
            return;
        }
        if (s.timers.anim_phase == 0)
            return;
        if (s16(s.spawn.gd572) < 2)
            return;
        const int idx = int(s16(s.spawn.gd572)) - 2;
        if (idx > 0x1D)
            return;
        boss_explosion(s, x, y, idx);
        return;
    }

    // Alive: "noise" every frame (low priority).
    play_sound(s, 0x24);

    if (!hurt) {
        const uint16_t off = static_cast<uint16_t>(0x3840 + s.spawn.g06f7);
        draw_world(s, SpriteBank::Object, off, x, y);
        if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
            draw_world(s, SpriteBank::Object, off, x,
                       static_cast<uint16_t>(y - 0x80));
        if (!outside(s, x, static_cast<uint16_t>(y - 0x100)))
            draw_world(s, SpriteBank::Object, off, x,
                       static_cast<uint16_t>(y - 0x100));
    } else {
        draw_world(s, SpriteBank::Anim, 0x9F60, x, y);
        if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
            draw_world(s, SpriteBank::Anim, 0x9F60, x,
                       static_cast<uint16_t>(y - 0x80));
        if (!outside(s, x, static_cast<uint16_t>(y - 0x100)))
            draw_world(s, SpriteBank::Anim, 0x9F60, x,
                       static_cast<uint16_t>(y - 0x100));
    }

    if (collision::object_hits_player(s, x, static_cast<uint16_t>(y - 0x40))) {
        if (s16(s.timers.hud_counter) > 0) {
            s.timers.hud_counter = 0;
            hud_refresh(s);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_1ab88 — rising objects ds:0xAE44 (stride 6, count ds:0x5E0)
// ---------------------------------------------------------------------------
void update_1ab88(WorldState& s)
{
    EntityTable& t = T(s, 0xAE44);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        uint16_t state = t.rec16(i, 0);
        // sub_1ab88: ds:[0x5E2 + (state+6)*2] — 14 words (state = 0xFFFA..0x07):
        // 128, 96, 64, 32, 8, 4, 1, -1, -4, -8, -32, -64, -96, -128.
        static constexpr int16_t kLiftSpeed[14] = {
            128, 96, 64, 32, 8, 4, 1, -1, -4, -8, -32, -64, -96, -128,
        };
        const uint16_t li = static_cast<uint16_t>(state + 6);
        const int16_t spd = (li < 14) ? kLiftSpeed[li] : int16_t(0);
        y = static_cast<uint16_t>(y - spd);
        t.set_rec16(i, 4, y);
        state = static_cast<uint16_t>(state + 1);
        t.set_rec16(i, 0, state);
        if (state == 8) {
            state = 0xFFFA;
            t.set_rec16(i, 0, state);
        }
        if (state == 0xFFFA)
            play_sound(s, 0x22);

        if (collision::object_hits_player(s, x, y))
            s.player.hit = 1;

        collision::player_shot_hits(s, x, y);
        if (outside(s, x, y))
            continue;
        draw_world(s, SpriteBank::Anim, 0x8B60, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1b0cc — "keys" ds:0xA0BF (stride 8, count ds:0x5309)
// ---------------------------------------------------------------------------
void update_1b0cc(WorldState& s)
{
    EntityTable& t = T(s, 0xA0BF);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        if (t.rec16(i, 6) == 0 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite(s, x, y);
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
            t.set_rec16(i, 6, 1);
        }

        if (t.rec16(i, 6) != 0 && collision::object_hits_player(s, x, y)) {
            if (state != 0x45) {
                if (s.spawn.gd57a < 3) {
                    uint16_t* letters[3] = {&s.spawn.gd149, &s.spawn.gd14b,
                                            &s.spawn.gd14d};
                    *letters[s.spawn.gd57a] = state;
                    s.spawn.gd57a = static_cast<uint16_t>(s.spawn.gd57a + 1);
                }
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
                play_sound(s, 0x10);
            } else {
                if (s.spawn.gd57a == 3 && s.spawn.gd149 == 0x44
                    && s.spawn.gd14b == 0x55 && s.spawn.gd14d == 0x4B) {
                    add_score(s, 0x2710);
                    spawn_effect_a(s, x, y, 0x0780);
                    play_sound(s, 0x25);
                    s.spawn.g530c = 1;
                } else {
                    add_score(s, 0x01F4);
                    spawn_effect_a(s, x, y, 0x0280);
                    play_sound(s, 0x10);
                }
            }
            t.set_rec16(i, 0, 0);
            // The original (loc_1b246 → loc_1b24e) does not exit the iteration: the
            // frame is still drawn, although the state has already been reset to 0.
        }

        // loc_1b24e: repeated visibility check before drawing.
        if (outside(s, x, y))
            continue;

        if (t.rec16(i, 6) == 0) {
            draw_world(s, SpriteBank::Object, 0, x, y);
            continue;
        }
        if (state == 0x44)
            draw_world(s, SpriteBank::Object, 0x49C0, x, y);
        else if (state == 0x55)
            draw_world(s, SpriteBank::Object, 0x4A60, x, y);
        else if (state == 0x4B)
            draw_world(s, SpriteBank::Object, 0x4B00, x, y);
        else if (state == 0x45)
            draw_world(s, SpriteBank::Object, 0x4BA0, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1c63b — indicators ds:0x6B58 (stride 6, count ds:0xD70E)
// ---------------------------------------------------------------------------
void update_1c63b(WorldState& s)
{
    EntityTable& t = T(s, 0x6B58);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (collision::object_hits_player(s, x, y)) {
            if (state == 0x00A0)
                s.spawn.g554f = 1;
            else if (state == 0x0140)
                s.spawn.g5550 = 1;
            else if (state == 0x01E0)
                s.spawn.g5551 = 1;
            else if (state == 0x0280)
                s.spawn.g5552 = 1;
            play_sound(s, 0x09);
            add_score(s, 0x03E8);
            spawn_effect_a(s, x, y, 0x03C0);
            // sub_1c50f (size icons) — hud::draw_hud (M7), every frame.
            t.set_rec16(i, 0, 0);
            continue;
        }

        draw_world(s, SpriteBank::Object, static_cast<uint16_t>(state + 0x4CE0),
                   x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1ca37 — objects ds:0xB9DE (stride 8, count ds:0x5319)
// ---------------------------------------------------------------------------
void update_1ca37(WorldState& s)
{
    EntityTable& t = T(s, 0xB9DE);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (t.rec16(i, 6) != 0) {
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                state = static_cast<uint16_t>(state + 0xA0);
                t.set_rec16(i, 0, state);
            }
            if (state == 0x05A0) {
                t.set_rec16(i, 0, 0);
                continue;
            }
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(state + 0x4F60), x, y);
            continue;
        }
        draw_world(s, SpriteBank::Object, 0x5000, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1cb22 — objects ds:0xCC84 (stride 6, count ds:0x531E)
// ---------------------------------------------------------------------------
void update_1cb22(WorldState& s)
{
    EntityTable& t = T(s, 0xCC84);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (collision::object_hits_player(s, x, y))
            s.player.hit = 1;

        draw_world(s, SpriteBank::Object, t.rec16(i, 0), x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_151e4 (kFarH_151e4) — Enemy_FlyingTechbot (0x300B), ds:0x637F, count ds:0x544
//
// Disassembled at 1097:6144 (0x16AB4) from the original engine binary.
// States: 0 (active/flight), 0xFE (death/fall), 0xFF (death/fall).
// Globals: ds:0x5A8 (frame counter, wrap 10), ds:0x5A6 (sprite offset,
// +0xA0, wrap 0x280). Speed tables ds:0x546/0x548 (0xFE) and
// ds:0x576/0x578 (0xFF) — extracted from the original binary (DGROUP: file_offset = ds_addr + 0x19700).
// ---------------------------------------------------------------------------
static constexpr int16_t kVelFeDx[11] = {0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 1};
static constexpr int16_t kVelFeDy[11] = {-64, -32, -16, -1, 0, 12, 24, 46, 128, 128, 256};
static constexpr int16_t kVelFfDx[11] = {0, -1, -1, 0, 0, -1, -1, 0, -1, -1, -1};
static constexpr int16_t kVelFfDy[11] = {-64, -32, -16, -1, 0, 12, 24, 46, 128, 128, 256};

void update_151e4(WorldState& s)
{
    // Global counters (loc_151e4..loc_15210).
    s.spawn.g5a8 = static_cast<uint16_t>(s.spawn.g5a8 + 1);
    if (s.spawn.g5a8 == 0x0A)
        s.spawn.g5a8 = 0;
    s.spawn.g5a6 = static_cast<uint16_t>(s.spawn.g5a6 + 0xA0);
    if (s.spawn.g5a6 == 0x280)
        s.spawn.g5a6 = 0;

    EntityTable& t = T(s, 0x637F);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;

        if (state == 0xFE || state == 0xFF) {
            // --- 0xFE/0xFF: death/fall (loc_15235..loc_153c2) ---
            uint16_t x = t.rec16(i, 2);
            uint16_t y = t.rec16(i, 4);
            uint16_t param = t.rec16(i, 6);

            // loc_15235/15327: support present → loc_1533e:
            //   sub_13abc(x, y); sub_134f6(1, x, y); state = 0.
            if (two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                spawn_multisprite(s, x, y);
                spawn_loose(s, x, y, 1);
                t.set_rec16(i, 0, 0);
                continue;
            }

            if (state == 0xFE) {
                // loc_1524f: (short)param > 0x14 → y += 0x80; otherwise the
                // pair table ds:0x546/0x548 (param steps +2).
                if (s16(param) <= 0x14) {
                    x = static_cast<uint16_t>(x + kVelFeDx[param / 2]);
                    y = static_cast<uint16_t>(y + kVelFeDy[param / 2]);
                    t.set_rec16(i, 2, x);
                    t.set_rec16(i, 4, y);
                    param = static_cast<uint16_t>(param + 2);
                    t.set_rec16(i, 6, param);
                } else {
                    y = static_cast<uint16_t>(y + 0x80);
                    t.set_rec16(i, 4, y);
                }
            } else {
                // loc_15362: (short)param >= 0x14 → y += 0x80; otherwise the
                // pair table ds:0x576/0x578.
                if (s16(param) < 0x14) {
                    x = static_cast<uint16_t>(x + kVelFfDx[param / 2]);
                    y = static_cast<uint16_t>(y + kVelFfDy[param / 2]);
                    t.set_rec16(i, 2, x);
                    t.set_rec16(i, 4, y);
                    param = static_cast<uint16_t>(param + 2);
                    t.set_rec16(i, 6, param);
                } else {
                    y = static_cast<uint16_t>(y + 0x80);
                    t.set_rec16(i, 4, y);
                }
            }

            // loc_15291/153a4: outside the frame → state = 0 (loc_153b7).
            if (outside(s, x, y)) {
                t.set_rec16(i, 0, 0);
                continue;
            }

            // loc_152a7 (0xFE) / loc_153c2 (0xFF): two Anim sprites;
            // the upper (0x3C0) with Y+0x10, the lower (0 / 0x320) without +0x10.
            draw_world(s, SpriteBank::Anim, 0x3C0, x, y);
            draw_at(s, SpriteBank::Anim, state == 0xFE ? 0x0000 : 0x0320,
                    x, y, 0);
            // loc_15304: sub_137d4(x, y-0x80).
            spawn_effect_c(s, x, static_cast<uint16_t>(y - 0x80));
            continue;
        }

        // --- state 1..: pursuit (loc_15426..loc_15635) ---
        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        // loc_15432/15445: sub_13bde(x, y), sub_13bde(x, y-0x80) → next.
        if (outside(s, x, y))
            continue;
        if (outside(s, x, static_cast<uint16_t>(y - 0x80)))
            continue;

        // loc_1545f: sub_13ec8(x, y-0x80) || sub_13e83(x, y-0x80) → loc_15490.
        if (collision::player_shot_hits(s, x, static_cast<uint16_t>(y - 0x80)) != 0
            || collision::object_hits_player(s, x, static_cast<uint16_t>(y - 0x80))) {
            // loc_15490: sub_13e83(x, y) → damage to the player.
            if (collision::object_hits_player(s, x, y))
                s.player.hit = 1;
            // loc_154ab: ds:0x437 ∈ {0, 0x20} → 0xFE, otherwise 0xFF.
            state = (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x20)
                        ? 0xFE : 0xFF;
            t.set_rec16(i, 0, state);
            // loc_154cb: sub_134f6(1, x, y); rec[6] = 0;
            //            sub_114f5(0xC8, 0); sub_109b2(0x12).
            spawn_loose(s, x, y, 1);
            t.set_rec16(i, 6, 0);
            add_score(s, 0x00C8);
            s.sounds.push(0x12);
            continue;
        }

        // loc_154fd: gravity — !solid(x, y+0x80) → y += 8.
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 8);
            t.set_rec16(i, 4, y);
        }
        // loc_1551f: solid(x, y+0x80) → y -= 8; if there is again no support and
        // ds:0x5A6 == 0 → sub_13340(x, y) (landing event).
        if (two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y - 8);
            t.set_rec16(i, 4, y);
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))
                && s.spawn.g5a6 == 0)
                spawn_player_event(s, x, y);
        }

        // loc_1556e..loc_15635: horizontal pursuit (g5a6 == 0).
        if (s.spawn.g5a6 == 0) {
            const uint16_t px = player_world_x(s);
            if (s16(x) > s16(px)) {
                // loc_15578: the bot is to the right of the player.
                if (s16(state) <= 1) {
                    // loc_15596: sub_13fee(x-1, y-5); when there is no wall —
                    // step left and (when ds:0x5A8 == 0) shot sub_124fa(1, ...).
                    if (!collision::hit_breakable(s, static_cast<uint16_t>(x - 1),
                                                  static_cast<uint16_t>(y - 5))) {
                        x = static_cast<uint16_t>(x - 1);
                        t.set_rec16(i, 2, x);
                        if (s.spawn.g5a8 == 0)
                            projectiles::spawn_projectile(
                                s, 1, static_cast<uint16_t>(x - 1),
                                static_cast<uint16_t>(y - 0x60));
                    }
                } else {
                    state = static_cast<uint16_t>(state - 1);
                    t.set_rec16(i, 0, state);
                }
            } else if (s16(x) < s16(px)) {
                // loc_155d6: the bot is to the left of the player.
                if (s16(state) >= 6) {
                    // loc_155f4: sub_13fee(x+2, y-5); when there is no wall —
                    // step right and (when ds:0x5A8 == 0) shot sub_124fa(2, ...).
                    if (!collision::hit_breakable(s, static_cast<uint16_t>(x + 2),
                                                  static_cast<uint16_t>(y - 5))) {
                        x = static_cast<uint16_t>(x + 1);
                        t.set_rec16(i, 2, x);
                        if (s.spawn.g5a8 == 0)
                            projectiles::spawn_projectile(
                                s, 2, static_cast<uint16_t>(x + 1),
                                static_cast<uint16_t>(y - 0x60));
                    }
                } else {
                    state = static_cast<uint16_t>(state + 1);
                    t.set_rec16(i, 0, state);
                }
            }
        }

        // loc_15635: drawing — Anim+g5a6+0x3C0 (Y+0x10), then
        // Anim + (state-1)*0xA0 (without +0x10, per the new rec[0]).
        draw_world(s, SpriteBank::Anim,
                   static_cast<uint16_t>(s.spawn.g5a6 + 0x3C0), x, y);
        state = t.rec16(i, 0);
        draw_at(s, SpriteBank::Anim,
                static_cast<uint16_t>((state - 1) * 0xA0), x, y, 0);
    }
}

// ---------------------------------------------------------------------------
// sub_166df — Box_RaygunUpgrade (0x300F), table ds:0xAB32 (stride 8, count ds:0x05B4).
// The player picks it up (rec[6]!=0): state=0, count 0xCB6D++ up to 4, sound 0x0C,
// score 0x03E8, effect_a 0x03C0. Shot (rec[6]==0): multisprite, rec[6]=1,
// if !two_tiles_solid → score 0x01F4, effect_a 0x0280.
// Drawing: rec[6]==0 → Object offset 0; rec[6]!=0 → Object offset 0x1AE0.
void update_166df(WorldState& s)
{
    EntityTable& t = T(s, 0xAB32);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        // Gravity: !two_tiles_solid(x, y+0x80) → y += 0x80, write-back.
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        }

        // Collision with the player (sub_13e83): if rec[6]!=0 → pickup.
        if (collision::object_hits_player(s, x, y)) {
            if (t.rec16(i, 6) != 0) {
                t.set_rec16(i, 0, 0);
                EntityTable& shots = T(s, 0xCB6D);
                if (shots.count() < 4)
                    shots.set_count(static_cast<uint16_t>(shots.count() + 1));
                play_sound(s, 0x0C);
                add_score(s, 0x03E8);
                spawn_effect_a(s, x, y, 0x03C0);
                continue;
            }
        }

        // Shot (sub_13ec8): only when rec[6]==0.
        if (t.rec16(i, 6) == 0 && collision::player_shot_hits(s, x, y)) {
            spawn_multisprite(s, x, y);
            t.set_rec16(i, 6, 1);
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                add_score(s, 0x01F4);
                spawn_effect_a(s, x, y, 0x0280);
            }
        }

        // Drawing: rec[6]==0 → Object offset 0; rec[6]!=0 → Object offset 0x1AE0.
        if (t.rec16(i, 6) == 0)
            draw_world(s, SpriteBank::Object, 0, x, y);
        else
            draw_world(s, SpriteBank::Object, 0x1AE0, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1866a — vertical force fields ds:0x726B (stride 4, count ds:0x05CC)
// Hazard_ForceFieldVert
// rec[0]=x, rec[2]=y, rec[4]=active. Frame counter ds:0x06ef (+0xA0, reset
// at 0x280). Player push at the edges (x+1 to the right on key_left, x-1 to the left on
// key_right), drawing Object + frame + 0x28A0, sound 0x15 when ds:0x0437==0.
// ---------------------------------------------------------------------------
void update_1866a(WorldState& s)
{
    // ds:0x06ef: animation frame counter.
    uint16_t frame = static_cast<uint16_t>(s.spawn.g06ef + 0xA0);
    s.spawn.g06ef = (frame != 0x280) ? frame : 0;

    EntityTable& t = T(s, 0x726B);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 4) == 0)
            continue;
        const uint16_t x = t.rec16(i, 0);
        const uint16_t y = t.rec16(i, 2);
        if (outside(s, x, y))
            continue;

        // Player shot (sub_13ec8): deactivation of the hit projectile.
        collision::player_shot_hits(s, x, y);

        // Right edge (x+1): pushing the player to the right (sub_13e83 + sub_11c3e).
        if (collision::object_hits_player(s, static_cast<uint16_t>(x + 1), y)
            && key_left(s)
            && collision::can_move_right(s, player_world_x(s),
                                         s.player.screen_y))
            s.player.screen_x = static_cast<uint16_t>(s.player.screen_x + 1);

        // Left edge (x-1): pushing the player to the left (sub_13e83 + sub_11bb7).
        if (collision::object_hits_player(s, static_cast<uint16_t>(x - 1), y)
            && key_right(s)
            && collision::can_move_left(s, player_world_x(s),
                                        s.player.screen_y))
            s.player.screen_x = static_cast<uint16_t>(s.player.screen_x - 1);

        // Drawing (sub_10424): Object + frame + 0x28A0.
        draw_world(s, SpriteBank::Object,
                   static_cast<uint16_t>(s.spawn.g06ef + 0x28A0), x, y);

        // Sound (sub_109b2): when ds:0x0437 == 0.
        if (s.timers.anim_phase == 0)
            play_sound(s, 0x15);
    }
}

} // namespace duke::game::objects
