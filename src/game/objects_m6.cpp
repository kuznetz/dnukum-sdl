// ============================================================================
// objects_m6.cpp - the object subsystems, called from sub_127e7 (M6):
//
//   sub_1aeaa - the shooting enemy = Trigger_RobohandSlot (0x3035; the
//               flags ds:0x5307/0x5149/0x52DB);
//   sub_16c02 - the lift/exit from the level = Point_LevelExit (0x3011;
//               sub_16af3 - the 32x32 sprite from the 4 quadrants);
//   sub_1bb6d - the secret object = Trigger_InfoMonitor (0x3040; ds:0xA677);
//   sub_1c3a9 - the sprite/indicator object = Decor_ProtonScreen (0x3041;
//               ds:0xC681);
//   sub_141f2 - the ascending objects ds:0xA8DA = Mech_Elevator (0x3001;
//               the lifting of the player);
//   sub_1ad57 - the device/door = Trigger_AccessCardSlot (0x3034;
//               ds:0x7F04);
//   sub_1c749 - the table ds:0xD157 = Lock_Red/Green/Blue/Purple
//               (0x3048..0x304B; the collection of the sizes/tiles);
//   sub_13549 - the free objects ds:0xB63C (the debris/broken tiles);
//   sub_1746d - the wobbling of the tiles ds:0x70DB = Decor_WaterShimmer
//               (0x3014; sub_10315).
// The indicators of the collected "sizes" (sub_1c50f, ds:0x554F..0x5552)
// are drawn every frame in the hud::draw_hud (M7).
//
// The screens of the secrets (M12): "Secret Tip"
// (sub_2180a/21ea9/21e14/21fd3/2206a/22101/22362/223f9/21778) and the notes
// of the level (sub_1ba88) - the handler only sets the request
// objutil::request_secret, the screen itself is led by the GameState::
// SecretDialog (data/secret_texts.hpp). sub_24459 - not the screen, but the
// redrawing of the area of the object under the layer of the HUD (in the
// remake it is not required).
// ============================================================================

#include "game/objects.hpp"

#include "game/collision.hpp"
#include "game/objects_common.hpp"
#include "game/projectiles.hpp"
#include "world/world.hpp"

namespace duke::game::objects {

using namespace duke::world;
using namespace duke::game::objutil;

namespace {

// sub_16af3(frame, x, y) -> the 32x32 sprite of the Anim:
// base = frame*0x280 + 0x3C00.
void draw_16af3(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    draw_quad32(s, SpriteBank::Anim, static_cast<uint16_t>(frame * 0x280 + 0x3C00),
                x, y);
}

// sub_1c296(frame, x, y): the upper halves - the Anim 0xA140+frame*0x140,
// the lower - the fixed Anim 0xA000/0xA0A0; the fourth quadrant outside
// the frame resets ds:0xD146.
void draw_1c296(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x140 + 0xA140);
    if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
        draw_world(s, SpriteBank::Anim, si, x, static_cast<uint16_t>(y - 0x80));
    if (!outside(s, static_cast<uint16_t>(x + 2),
                 static_cast<uint16_t>(y - 0x80)))
        draw_world(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0),
                   static_cast<uint16_t>(x + 2),
                   static_cast<uint16_t>(y - 0x80));
    if (!outside(s, x, y))
        draw_world(s, SpriteBank::Anim, 0xA000, x, y);
    if (outside(s, static_cast<uint16_t>(x + 2), y)) {
        s.spawn.gd146 = 0;
        return;
    }
    draw_world(s, SpriteBank::Anim, 0xA0A0, static_cast<uint16_t>(x + 2), y);
}

} // namespace

// ---------------------------------------------------------------------------
// sub_1aeaa - the shooting enemy (the single object from the tile 0x3035)
// ---------------------------------------------------------------------------
void update_1aeaa(WorldState& s)
{
    if (!s.spawn.g5307)
        return;

    const uint16_t x = s.spawn.gd13d;
    const uint16_t y = s.spawn.gd140;

    // The left half (x-2, y) and the right (x+2, y).
    if (!outside(s, static_cast<uint16_t>(x - 2), y))
        draw_at(s, SpriteBank::Object, 0x4880,
                static_cast<uint16_t>(x - 2), y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_at(s, SpriteBank::Object, 0x4920,
                static_cast<uint16_t>(x + 2), y, 0x10);

    if (outside(s, x, y)) {
        s.spawn.g52db = 0;
        return;
    }

    if (collision::object_hits_player(s, x, y) && s.spawn.g555c) {
        s.spawn.g555c = 0;
        // sub_2206a — «Secret Tip: Press the UP ARROW here… ROBOHAND».
        request_secret(s, data::SecretScreen::Robohand);
    }

    if (collision::object_hits_player(s, x, y) && key_up(s)
        && !s.spawn.g5149) {
        if (s.spawn.gcc82) {
            s.spawn.g5149 = 1;
            s.spawn.g5000 = 1;
            play_sound(s, 0x05);
        } else {
            s.spawn.g52db = 1;
        }
    }

    // The drawing of the main sprite.
    if (!s.spawn.g5149 && s.timers.anim_phase == 0)
        draw_world(s, SpriteBank::Object, 0x4740, x, y);
    else
        draw_world(s, SpriteBank::Object, 0x47E0, x, y);

    if (!s.spawn.g52db)
        return;
    if (s.timers.anim_phase == 0)
        projectiles::spawn_projectile(s, 1, static_cast<uint16_t>(x + 2),
                                      static_cast<uint16_t>(y - 0x24));
    if (s.timers.anim_phase == 0x40)
        projectiles::spawn_projectile(s, 2, static_cast<uint16_t>(x - 2),
                                      static_cast<uint16_t>(y - 0x24));
}

// ---------------------------------------------------------------------------
// sub_16c02 - the lift/exit from the level (the flag ds:0xD570, the coords
// ds:0xD4BD/0xD4C1)
// ---------------------------------------------------------------------------
void update_16c02(WorldState& s)
{
    // ds:0x06E2 - the byte counter: the increment, at the value 1 -> the
    // reset to 0 (sub_16c02, the lines 4-7). At the start from 0 it stays 0
    // always.
    const uint8_t ph = static_cast<uint8_t>(s.spawn.g06e2 + 1);
    s.spawn.g06e2 = (ph == 1) ? uint8_t(0) : ph;

    if (!s.spawn.gd570)
        return;

    const uint16_t x = s.spawn.gd4bd;
    const uint16_t y = s.spawn.gd4c1;
    const uint16_t xp = static_cast<uint16_t>(x + 1);
    const uint16_t ym = static_cast<uint16_t>(y - 0x80);

    if (collision::object_hits_player(s, xp, y)
        || collision::object_hits_player(s, xp, ym)) {
        if (s.spawn.g555a) {
            // sub_21fd3 — «Secret Tip: Press the UP ARROW to open the DOOR».
            request_secret(s, data::SecretScreen::Door);
            s.spawn.g555a = 0;
        }
    }

    if (s.timers.frame_delay == 0 && key_up(s) && !key_left(s)
        && !key_right(s) && !key_jump(s)) {
        if (collision::object_hits_player(s, xp, y)
            || collision::object_hits_player(s, xp, ym)) {
            s.timers.frame_delay = 1;
            const int level_index = s.level.number - 1;
            if (level_index & 1)
                play_sound(s, 0x27);
            s.keys.up = false; // memoryASet(ds, 0xc68c, 0)
        }
    }

    if (s.timers.frame_delay == 0)
        draw_16af3(s, 0, x, y);

    if (s.timers.frame_delay == 0)
        return;

    if (s.spawn.g06e2 == 0)
        s.timers.frame_delay = static_cast<uint16_t>(s.timers.frame_delay + 1);

    if (s16(s.timers.frame_delay) < 5) {
        if (s.timers.frame_delay == 3) {
            const int level_index = s.level.number - 1;
            if ((level_index & 1) == 0)
                play_sound(s, 0x13);
        }
        draw_16af3(s, static_cast<uint16_t>(s.timers.frame_delay - 1), x, y);
        return;
    }

    const uint16_t idx = static_cast<uint16_t>(s.timers.frame_delay - 4);
    if (idx > 4)
        return;
    static constexpr uint16_t kFrames[5] = {3, 2, 1, 0, 0};
    draw_16af3(s, kFrames[idx], x, y);
    if (idx == 4)
        s.spawn.g0436 = 1;
}

// ---------------------------------------------------------------------------
// sub_1bb6d - the secret object (ds:0xA677, the coords ds:0x9D92/0x9D94)
// ---------------------------------------------------------------------------
void update_1bb6d(WorldState& s)
{
    if (!s.spawn.ga677)
        return;
    const uint16_t x = s.spawn.g9d92;
    const uint16_t y = s.spawn.g9d94;
    if (outside(s, x, y))
        return;

    if (s.spawn.g5c6b == 1 && collision::object_hits_player(s, x, y)) {
        s.spawn.g5c6b = 0;
        // sub_2180a — «Secret Tip: Press the UP ARROW to read the notes».
        request_secret(s, data::SecretScreen::NotesTip);
    }

    if (collision::object_hits_player(s, x, y) && key_up(s)) {
        play_sound(s, 0x1C);
        // sub_1ba88 - the screen of the notes of the level.
        request_secret(s, data::SecretScreen::NotesScreen);
    }

    draw_world(s, SpriteBank::Object, 0x4CE0, x, y);
}

// ---------------------------------------------------------------------------
// sub_1c3a9 - the sprite/indicator object (ds:0xC681, the coords
// ds:0xC276/0xC289)
// ---------------------------------------------------------------------------
void update_1c3a9(WorldState& s)
{
    if (!s.spawn.gc681)
        return;
    // In the original ds:0x02FA - the index of the level; for the level 0
    // (the first) it does not work.
    if (s.level.number <= 1)
        return;

    if (s.spawn.g071a + 1 == 3)
        s.spawn.g071a = 0;
    else
        s.spawn.g071a = static_cast<uint16_t>(s.spawn.g071a + 1);

    s.spawn.g071c = static_cast<uint16_t>(s.spawn.g071c + 1);
    if (s.spawn.g071e) {
        // sub_1ba88 - the screen of the notes of the level; then the
        // synchronous waiting for the release of the key: in the remake the
        // screen waits for the ENTER (SecretDialog), and the holding of the
        // key is extinguished by the reset of the input at the entering of
        // the dialog.
        s.spawn.g071e = 0;
        request_secret(s, data::SecretScreen::NotesScreen);
    }
    if (s.spawn.g071c == 0x7D)
        s.spawn.g071c = 0;

    const uint16_t x = s.spawn.gc276;
    const uint16_t y = s.spawn.gc289;

    if (!s.spawn.gd146 && !s.spawn.g5314) {
        if (collision::object_hits_player(s, static_cast<uint16_t>(x - 6), y)
            || collision::object_hits_player(s, static_cast<uint16_t>(x + 8), y)) {
            play_sound(s, 0x1D);
            s.spawn.gd146 = 1;
            s.spawn.g5314 = 1;
            s.spawn.g071e = 1;
        }
    }

    if (key_up(s)) {
        if (collision::object_hits_player(s, x, y)
            || collision::object_hits_player(s, static_cast<uint16_t>(x + 2), y)) {
            s.spawn.gd146 = 1;
            play_sound(s, 0x1D);
            s.spawn.g071e = 1;
            s.spawn.g5314 = 1;
        }
    }

    if (!s.spawn.gd146) {
        draw_1c296(s, s.spawn.g071a, x, y);
        return;
    }

    const uint16_t px = player_world_x(s);
    if (s16(px) < s16(static_cast<uint16_t>(x - 1)))
        draw_1c296(s, 3, x, y);
    else if (s16(px) > s16(static_cast<uint16_t>(x + 3)))
        draw_1c296(s, 5, x, y);
    else
        draw_1c296(s, 4, x, y);
}

// ---------------------------------------------------------------------------
// sub_141f2 - the ascending objects ds:0xA8DA (the tile 0x3001, the lifting
// of the player)
// ---------------------------------------------------------------------------
void update_141f2(WorldState& s)
{
    EntityTable& t = T(s, 0xA8DA);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (outside(s, x, y)) {
            // loc_143b4: the object outside the frame - only the descent/
            // the restoration of the tile.
            if (s16(state) > 1) {
                t.set_rec16(i, 0, static_cast<uint16_t>(state - 1));
                const uint16_t restored =
                    (i < s.spawn.gd646.size()) ? s.spawn.gd646[i] : uint16_t(0);
                s.level.linear_set(map_index(x, y), restored);
                y = static_cast<uint16_t>(y + 0x80);
                t.set_rec16(i, 4, y);
            }
            continue;
        }

        if (collision::player_at_x(s, x, static_cast<uint16_t>(y - 0x20))) {
            if (s.spawn.g555b) {
                // sub_218a1 — «Secret Tip: Press the UP ARROW to activate the
                // ELEVATORS».
                request_secret(s, data::SecretScreen::Elevators);
                s.spawn.g555b = 0;
            }
            if (!s.player.climbing && key_up(s)
                && collision::up_free(s, player_world_x(s), s.player.screen_y)
                && !key_down(s)) {
                t.set_rec16(i, 0, static_cast<uint16_t>(state + 1));
                y = static_cast<uint16_t>(y - 0x80);
                t.set_rec16(i, 4, y);
                s.level.linear_set(map_index(x, y), 0x1AE0);
                s.player.screen_y =
                    static_cast<uint16_t>(s.player.screen_y - 0x10);
                play_sound(s, 0x14);
                if (s16(s.player.screen_y) <= 0x40)
                    s.player.grounded = 1; // ds:0x0644
                s.player.climbing = 0;     // ds:0x0439
                draw_world(s, SpriteBank::Object, 0x0320, x, y);
            }
            draw_world(s, SpriteBank::Object, 0x0320, x, y);
            continue;
        }

        if (s16(state) <= 1) {
            if (state == 1)
                draw_world(s, SpriteBank::Object, 0x0320, x, y);
            continue;
        }

        // loc_14335: the descent down and the restoration of the tile. The
        // sprite is drawn without the standard offset +0x10 (the original:
        // the sar 3 without the += 0x10).
        t.set_rec16(i, 0, static_cast<uint16_t>(state - 1));
        const uint16_t restored =
            (i < s.spawn.gd646.size()) ? s.spawn.gd646[i] : uint16_t(0);
        s.level.linear_set(map_index(x, y), restored);
        y = static_cast<uint16_t>(y + 0x80);
        t.set_rec16(i, 4, y);
        draw_at(s, SpriteBank::Object, 0x0320, x, y, 0);
    }
}

// ---------------------------------------------------------------------------
// sub_1ad57 - the big device/door (ds:0x7F04, the coords
// ds:0x9D96 (X) / ds:0xA0B9 (Y), as the spawn sets them)
// ---------------------------------------------------------------------------
void update_1ad57(WorldState& s)
{
    if (s.spawn.g7f04 == 0xFFFF)
        return;

    // sub_13bde(x, y) / sub_13e83(y, x): 0x9D96 is the X coordinate and
    // 0xA0B9 is the Y coordinate (see loc_1e174 of sub_1cbf7).
    const uint16_t x = s.spawn.g9d96;
    const uint16_t y = s.spawn.ga0b9;
    if (outside(s, x, y))
        return;

    if (s.spawn.g7f04 == 0) {
        draw_world(s, SpriteBank::Object, 0x46A0, x, y);
        return;
    }

    s.spawn.g06fe = static_cast<uint16_t>(s.spawn.g06fe + 0xA0);
    if (s.spawn.g06fe == 0x500)
        s.spawn.g06fe = 0;

    draw_world(s, SpriteBank::Object,
               static_cast<uint16_t>(s.spawn.g06fe + 0x41A0), x, y);

    if (collision::object_hits_player(s, x, y) && s.spawn.g5553) {
        // sub_22101 — «Secret Tip: Find the ACCESS CARD and press the UP
        // ARROW here».
        request_secret(s, data::SecretScreen::AccessCard);
        s.spawn.g5553 = 0;
    }

    if (collision::object_hits_player(s, x, y) && s.spawn.gb3d4 && key_up(s)) {
        EntityTable& t = T(s, 0x726B);
        for (uint16_t i = 0; i < t.count(); ++i)
            t.set16(size_t(i) * 4 + 4, 0);
        s.spawn.g7f04 = 0;
        // sub_24459 - the erasing of the card icon on the HUD panel (in the
        // remake the panel is assembled every frame, so the icon disappears
        // together with ds:0xB3D4 below - see hud::draw_hud).
        play_sound(s, 0x1F);
        s.spawn.g053c = 0;
        s.spawn.gb3d4 = 0;
    }

    if (collision::object_hits_player(s, x, y) && !s.spawn.gb3d4 && key_up(s)
        && s.spawn.g7f04 != 0 && s.spawn.g5555) {
        // sub_22362 — «Secret Tip: Find the ACCESS CARD first and then insert
        // it in here».
        request_secret(s, data::SecretScreen::InsertCard);
    }
}

// ---------------------------------------------------------------------------
// sub_1c749 - the table of the objects ds:0xD157 (the stride 8, the count
// ds:0x5548)
// ---------------------------------------------------------------------------
void update_1c749(WorldState& s)
{
    if (s.timers.anim_phase == 0)
        s.spawn.g0720 = static_cast<uint16_t>(s.spawn.g0720 + 1);
    if (s.spawn.g0720 == 0x140)
        s.spawn.g0720 = 0;

    EntityTable& t = T(s, 0xD157);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (s.spawn.g5a11 && collision::object_hits_player(s, x, y)) {
            s.spawn.g5a11 = 0;
            // sub_21778 — «Secret Tip: Find the key that goes here…».
            request_secret(s, data::SecretScreen::KeyHere);
        }

        uint16_t state = t.rec16(i, 0);
        if (collision::object_hits_player(s, x, y) && key_up(s) && state != 0) {
            const bool match =
                (s.spawn.g554f && state == 0x0140)
                || (s.spawn.g5550 && state == 0x01E0)
                || (s.spawn.g5551 && state == 0x0280)
                || (s.spawn.g5552 && state == 0x0320);
            if (match) {
                EntityTable& t2 = T(s, 0xB9DE);
                const uint16_t n2 = t2.count();
                for (uint16_t k = 0; k < n2; ++k) {
                    if (t2.rec16(k, 0) != uint16_t(state - 0x00A0))
                        continue;
                    t2.set_rec16(k, 6, 1);
                    const uint16_t bx = t2.rec16(k, 2);
                    const uint16_t by = t2.rec16(k, 4);
                    const uint16_t v = s.level.linear_at(map_index(bx - 2, by));
                    s.level.linear_set(map_index(bx, by), v);
                }
                const uint16_t diff = static_cast<uint16_t>(state - 0x00A0);
                if (diff == 0x00A0)
                    s.spawn.g554f = 0;
                else if (diff == 0x0140)
                    s.spawn.g5550 = 0;
                else if (diff == 0x01E0)
                    s.spawn.g5551 = 0;
                else if (diff == 0x0280)
                    s.spawn.g5552 = 0;

                // sub_1c50f (the icons of the sizes) - hud::draw_hud (M7),
                // every frame.
                t.set_rec16(i, 0, 0);
                play_sound(s, 0x1F);
                add_score(s, 0x03E8);
                continue;
            }
            // loc_1c95f: the UP is pressed at the lock, but there is no the
            // suitable "size" -> sub_223f9 "Secret Tip: You need the
            // correct key..." (only at the pressing of the UP at the lock;
            // otherwise the hint would repeat every frame).
            if (s.spawn.g5c6a) {
                request_secret(s, data::SecretScreen::NeedKey);
            }
        }

        if (state == 0) {
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(0x5460 + t.rec16(i, 6)), x, y);
            continue;
        }
        if (s.spawn.g0720 & 1) {
            draw_world(s, SpriteBank::Object, 0x5500, x, y);
        } else {
            draw_world(s, SpriteBank::Object,
                       static_cast<uint16_t>(0x5460 + state), x, y);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_13549 - the free objects ds:0xB63C (the stride 8, the count ds:0x522)
// ---------------------------------------------------------------------------
void update_loose(WorldState& s)
{
    EntityTable& t = T(s, 0xB63C);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        const uint16_t y = t.rec16(i, 4);
        const uint16_t type = t.rec16(i, 6);

        if (outside(s, x, y)) {
            t.set_rec16(i, 0, 0);
            continue;
        }

        if (type == 3) {
            state = static_cast<uint16_t>(state + 1);
            t.set_rec16(i, 0, state);
            if (state == 2)
                draw_world(s, SpriteBank::Anim, 0x8160, x, y);
            if (state != 4)
                continue;
            if (!outside(s, static_cast<uint16_t>(x - 1),
                         static_cast<uint16_t>(y - 0x40)))
                draw_at(s, SpriteBank::Anim, 0x8200,
                        static_cast<uint16_t>(x - 1),
                        static_cast<uint16_t>(y - 0x40), 0x08);
            if (!outside(s, static_cast<uint16_t>(x + 1),
                         static_cast<uint16_t>(y - 0x40)))
                draw_at(s, SpriteBank::Anim, 0x82A0,
                        static_cast<uint16_t>(x + 1),
                        static_cast<uint16_t>(y - 0x40), 0x08);
            if (!outside(s, static_cast<uint16_t>(x - 1),
                         static_cast<uint16_t>(y + 0x40)))
                draw_at(s, SpriteBank::Anim, 0x8340,
                        static_cast<uint16_t>(x - 1),
                        static_cast<uint16_t>(y + 0x40), 0x18);
            if (!outside(s, static_cast<uint16_t>(x + 1),
                         static_cast<uint16_t>(y + 0x40)))
                draw_at(s, SpriteBank::Anim, 0x83E0,
                        static_cast<uint16_t>(x + 1),
                        static_cast<uint16_t>(y + 0x40), 0x18);
            t.set_rec16(i, 0, 0);
            continue;
        }

        if (type == 1) {
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(state * 0xA0 + 0x19A0), x, y);
        } else {
            if (collision::object_hits_player(s, x, y))
                s.player.hit = 1;
            draw_world(s, SpriteBank::Anim,
                       static_cast<uint16_t>(state * 0xA0 + 0x37A0), x, y);
        }
        state = static_cast<uint16_t>(state + 1);
        if (state == 7)
            state = 0;
        t.set_rec16(i, 0, state);
    }
}

// ---------------------------------------------------------------------------
// sub_1746d - the wobbling of the tiles ds:0x70DB (the stride 4, the count
// ds:0x5BA)
// ---------------------------------------------------------------------------
void update_tile_wobble(WorldState& s)
{
    s.spawn.g06e5 = static_cast<uint16_t>(s.spawn.g06e5 + 0x28);
    if (s16(s.spawn.g06e5) > 0x28)
        s.spawn.g06e5 = 0;

    const EntityTable& t = T(s, 0x70DB);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t x = t.rec16(i, 0);
        const uint16_t y = t.rec16(i, 2);
        if (outside(s, x, y))
            continue;
        // sub_10315: the VGA copy of the block 16x16 with the shift g06e5.
        // In the remake the background is drawn from the map, so over it
        // the tile of the cell is placed with the shift by the vertical.
        const uint16_t code = s.level.linear_at(map_index(x, y));
        if (code == 0 || code >= 0x0500)
            continue;
        TileOverlayCmd cmd;
        cmd.code = code;
        cmd.x = static_cast<int16_t>(sxu(s, x) * 8);
        cmd.y = static_cast<int16_t>(syp(s, y, 0x10)
                                     + static_cast<int>(s16(s.spawn.g06e5)));
        s.render.tile_overlays.push_back(cmd);
    }
}

} // namespace duke::game::objects
