// ============================================================================
// objects_far_m12.cpp — far-handlers for objects of the other levels (M12).
//
// Ported from decomp/duke/inc (the source of truth). In M6 only the level-1
// handlers were implemented; here are the remaining handlers registered in
// spawn.cpp (episodes 1–3, all 12 levels):
//   sub_1462c — Box_JumpingBoots (0x3006)
//   sub_14776 — Mech_Rocket (0x3007)
//   sub_14c28 — Box_GrapplingHook (0x3008)
//   sub_161f7 — Box_AccessCard (0x3033)
//   sub_1647b — Enemy_FireWheel (0x300E)          (+ draw sub_1633f)
//   sub_189d9 — Enemy_Helicopter (0x3022)         (+ draw sub_188ba/sub_1876f)
//   sub_1a008 — Hazard_PopupSpikes (0x302C)
//   sub_1a9a2 — Point_TeleporterA (0x302F)        (+ draw sub_1a525)
//   sub_1aa95 — Point_TeleporterB (0x3030)
//   sub_1ac7a — Hazard_RedBallStatic (0x3057)
//   sub_1b064 — Mech_ExtendableBridge (0x3036)
//   sub_1b432 — Enemy_KillerRabbitoid (0x303B)    (+ draw sub_1b38b)
//   sub_1b904 — Enemy_FireMonster (0x303C)        (+ draw sub_1b876)
//   sub_1bf05 — Boss_DrProtonEp1/Ep3 (0x3042/0x3043) (+ draw sub_1bc02)
// ============================================================================

#include "game/objects.hpp"

#include <cstdint>

#include "game/collision.hpp"
#include "game/objects_common.hpp"
#include "game/projectiles.hpp"
#include "world/world.hpp"

namespace duke::game::objects {

using namespace duke::world;
using namespace duke::game::objutil;

namespace {

// Boss vertical-delta table ds:0x0702 (12 words, taken from DGROUP).
inline constexpr int16_t kDrProtonYDelta[12] = {
    128, 92, 64, 32, 16, 8, -8, -16, -32, -64, -92, -128,
};

// ---------------------------------------------------------------------------
// Drawing helpers (analogues of sub_1633f, sub_188ba, sub_1876f, sub_1b38b,
// sub_1b876, sub_1a525, sub_1bc02)
// ---------------------------------------------------------------------------

// sub_1633f(frame, x, y): 32x32 Enemy_FireWheel sprite (Anim 0x1E00 + frame*0x280).
void draw_1633f(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x280 + 0x1E00);
    if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, si, x, y, 0);
    if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0),
                static_cast<uint16_t>(x + 2), y, 0);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x0140), x, y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x01E0),
                static_cast<uint16_t>(x + 2), y, 0x10);
    if (collision::object_hits_player(s, static_cast<uint16_t>(x + 1), y)
        || collision::object_hits_player(s, static_cast<uint16_t>(x + 1),
                                         static_cast<uint16_t>(y - 0x40)))
        s.player.hit = 1;
}

// sub_188ba(frame, x, y): 32x32 (+2) Enemy_Helicopter sprite (Anim 0x6E00).
void draw_188ba(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x280 + 0x6E00);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, si, x, y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0),
                static_cast<uint16_t>(x + 2), y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 4), y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x0140),
                static_cast<uint16_t>(x + 4), y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 6), y)) {
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x01E0),
                static_cast<uint16_t>(x + 6), y, 0x10);
        play_sound(s, 0x16);
    }
}

// sub_1876f(frame, x, y): bottom half of the helicopter (Anim 0x6680).
void draw_1876f(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x280 + 0x6680);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, si, x, y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0),
                static_cast<uint16_t>(x + 2), y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 4), y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x0140),
                static_cast<uint16_t>(x + 4), y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 6), y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x01E0),
                static_cast<uint16_t>(x + 6), y, 0x10);
    if (collision::object_hits_player(s, static_cast<uint16_t>(x + 2),
                                      static_cast<uint16_t>(y - 0x40))
        || collision::object_hits_player(s, static_cast<uint16_t>(x + 4),
                                         static_cast<uint16_t>(y - 0x40)))
        s.player.hit = 1;
}

// sub_1b38b(frame, x, y): KillerRabbitoid sprite (Anim 0x4740 / 0x8E80).
void draw_1b38b(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    uint16_t si = 0;
    if (s16(frame) <= 2)
        si = static_cast<uint16_t>(frame * 0x140 + 0x4740);
    else
        si = static_cast<uint16_t>(static_cast<uint16_t>(frame - 3) * 0x140 + 0x8E80);
    if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, si, x, y, 0);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0), x, y, 0x10);
}

// sub_1b876(frame, x, y): FireMonster sprite (Anim 0x9600).
void draw_1b876(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    const uint16_t si = static_cast<uint16_t>(frame * 0x140 + 0x9600);
    if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, si, x, y, 0);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, static_cast<uint16_t>(si + 0x00A0), x, y, 0x10);
}

// sub_1a525(phase, x, y): animated teleporter (Anim 0x8480..0x8DE0).
void draw_1a525(WorldState& s, uint16_t phase, uint16_t x, uint16_t y)
{
    s.spawn.g06fd = static_cast<uint16_t>(s.spawn.g06fd + 1);
    if (s.spawn.g06fd == 3)
        s.spawn.g06fd = 0;

    if (!outside(s, x, static_cast<uint16_t>(y - 0x100)))
        draw_at(s, SpriteBank::Anim, 0x8480, x, y, -0x10);
    if (!outside(s, static_cast<uint16_t>(x + 4), static_cast<uint16_t>(y - 0x100)))
        draw_at(s, SpriteBank::Anim, 0x85C0, static_cast<uint16_t>(x + 4), y, -0x10);
    if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, 0x8660, x, y, 0);
    if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, 0x8700, static_cast<uint16_t>(x + 2), y, 0);
    if (!outside(s, static_cast<uint16_t>(x + 4), static_cast<uint16_t>(y - 0x80)))
        draw_at(s, SpriteBank::Anim, 0x87A0, static_cast<uint16_t>(x + 4), y, 0);
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, 0x8840, x, y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_at(s, SpriteBank::Anim, 0x88E0, static_cast<uint16_t>(x + 2), y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 4), y))
        draw_at(s, SpriteBank::Anim, 0x8980, static_cast<uint16_t>(x + 4), y, 0x10);

    // Animation frames by ds:0x06FD (0..2).
    if (s.spawn.g06fd == 0) {
        if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0x8700, static_cast<uint16_t>(x + 2), y, 0);
        if (!outside(s, static_cast<uint16_t>(x + 4), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0x87A0, static_cast<uint16_t>(x + 4), y, 0);
    } else if (s.spawn.g06fd == 1) {
        if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0x8C00, static_cast<uint16_t>(x + 2), y, 0);
        if (!outside(s, static_cast<uint16_t>(x + 4), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0x8D40, static_cast<uint16_t>(x + 4), y, 0);
    } else {
        if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0x8CA0, static_cast<uint16_t>(x + 2), y, 0);
        if (!outside(s, static_cast<uint16_t>(x + 4), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0x8DE0, static_cast<uint16_t>(x + 4), y, 0);
    }

    // Extra frame by phase (0..2) above the teleporter.
    if (phase <= 2
        && !outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x100))) {
        static constexpr uint16_t kPhases[3] = {0x8520, 0x8A20, 0x8AC0};
        draw_at(s, SpriteBank::Anim, kPhases[phase],
                static_cast<uint16_t>(x + 2), y, -0x10);
    }
}

// sub_1bc02(frame, x, y): Dr. Proton boss sprite (Anim 0xA8C0..0xAFA0).
void draw_1bc02(WorldState& s, uint16_t frame, uint16_t x, uint16_t y)
{
    if (s16(frame) < 2) {
        if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0xA8C0, x, y, 0);
        if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0xA960, static_cast<uint16_t>(x + 2), y, 0);
    } else {
        if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0xAC80, x, y, 0);
        if (!outside(s, static_cast<uint16_t>(x + 2), static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Anim, 0xAD20, static_cast<uint16_t>(x + 2), y, 0);
    }
    static constexpr uint16_t kFrames[4][2] = {
        {0xAA00, 0xAAA0}, {0xAB40, 0xABE0},
        {0xADC0, 0xAE60}, {0xAF00, 0xAFA0},
    };
    const uint16_t f = frame & 3;
    if (!outside(s, x, y))
        draw_at(s, SpriteBank::Anim, kFrames[f][0], x, y, 0x10);
    if (!outside(s, static_cast<uint16_t>(x + 2), y))
        draw_at(s, SpriteBank::Anim, kFrames[f][1], static_cast<uint16_t>(x + 2), y, 0x10);
    if (collision::object_hits_player(s, x, y))
        s.player.hit = 1;
}

} // namespace

// ---------------------------------------------------------------------------
// sub_1462c — Box_JumpingBoots (single object ds:0x0528/0x052A/0x052C)
// ---------------------------------------------------------------------------
void update_1462c(WorldState& s)
{
    if (s.player.jump_row) // ds:0x798A != 0 — already taken
        return;
    const uint16_t x = s.spawn.g0528;
    uint16_t y = s.spawn.g052a;
    if (outside(s, x, y))
        return;

    if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
        y = static_cast<uint16_t>(y + 0x80);
        s.spawn.g052a = y;
    }

    if (collision::object_hits_player(s, x, y) && s.spawn.g052c) {
        s.player.jump_row = 1; // ds:0x798A
        spawn_effect_a(s, x, y, 0x03C0);
        add_score(s, 0x03E8);
        // sub_228da(0x640) — the icon on the HUD panel (hud::draw_hud draws
        // it from ds:0x798A every frame).
        play_sound(s, 0x0C);
        return;
    }

    if (!s.spawn.g052c && collision::player_shot_hits(s, x, y)) {
        spawn_multisprite(s, x, y);
        s.spawn.g052c = 1;
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            add_score(s, 0x01F4);
            spawn_effect_a(s, x, y, 0x0280);
        }
    }

    if (!s.spawn.g052c)
        draw_world(s, SpriteBank::Object, 0, x, y);
    else
        draw_world(s, SpriteBank::Object, 0x0640, x, y);
}

// ---------------------------------------------------------------------------
// sub_14c28 — Box_GrapplingHook (ds:0xA67B/0xA67E/0x052E, super-mode 0xA0F8)
// ---------------------------------------------------------------------------
void update_14c28(WorldState& s)
{
    if (s.player.power) // ds:0xA0F8 != 0 — already taken
        return;
    const uint16_t x = s.spawn.ga67b;
    uint16_t y = s.spawn.ga67e;
    if (outside(s, x, y))
        return;

    if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
        y = static_cast<uint16_t>(y + 0x80);
        s.spawn.ga67e = y;
    }

    if (collision::object_hits_player(s, x, y) && s.spawn.g052e) {
        s.player.power = 1; // ds:0xA0F8
        // sub_228da(0xB40) — the icon on the HUD panel (hud::draw_hud draws
        // it from ds:0xA0F8 every frame).
        spawn_effect_a(s, x, y, 0x03C0);
        add_score(s, 0x03E8);
        return;
    }

    if (!s.spawn.g052e && collision::player_shot_hits(s, x, y)) {
        spawn_multisprite(s, x, y);
        s.spawn.g052e = 1;
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            add_score(s, 0x01F4);
            spawn_effect_a(s, x, y, 0x0280);
        }
    }

    if (!s.spawn.g052e)
        draw_world(s, SpriteBank::Object, 0, x, y);
    else
        draw_world(s, SpriteBank::Object, 0x0B40, x, y);
}

// ---------------------------------------------------------------------------
// sub_161f7 — Box_AccessCard (ds:0x0536/0x0538/0x053A, flag 0xB3D4)
// ---------------------------------------------------------------------------
void update_161f7(WorldState& s)
{
    if (s.spawn.gb3d4 || !s.spawn.g053c)
        return;
    const uint16_t x = s.spawn.g0536;
    uint16_t y = s.spawn.g0538;
    if (outside(s, x, y))
        return;

    if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
        y = static_cast<uint16_t>(y + 0x80);
        s.spawn.g0538 = y;
    }

    if (collision::object_hits_player(s, x, y) && s.spawn.g053a) {
        s.spawn.gb3d4 = 1;
        spawn_effect_a(s, x, y, 0x03C0);
        add_score(s, 0x03E8);
        // sub_2287c — the access-card icon on the HUD panel (hud::draw_hud
        // draws it from ds:0xB3D4 while the card is in the inventory).
        play_sound(s, 0x0C);
        return;
    }

    if (!s.spawn.g053a && collision::player_shot_hits(s, x, y)) {
        spawn_multisprite(s, x, y);
        s.spawn.g053a = 1;
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            add_score(s, 0x01F4);
            spawn_effect_a(s, x, y, 0x0280);
        }
    }

    if (!s.spawn.g053a)
        draw_world(s, SpriteBank::Object, 0, x, y);
    else
        draw_world(s, SpriteBank::Object, 0x2800, x, y);
}

// ---------------------------------------------------------------------------
// sub_1b064 — Mech_ExtendableBridge (ds:0x5316/0x5000/0xD574/0xD577)
// ---------------------------------------------------------------------------
void update_1b064(WorldState& s)
{
    if (!s.spawn.g5316 || !s.spawn.g5000)
        return;

    spawn_loose(s, static_cast<uint16_t>(s.spawn.gd574 + 2), s.spawn.gd577, 3);

    // The original addresses the cell (gd574>>1, gd577>>7) without the -1 shift
    // (cf. map_index): index = row*128 + (x>>1).
    const int row = s16(s.spawn.gd577) >> 7;
    const int col = s16(s.spawn.gd574) >> 1;
    const int idx = row * loaders::LevelMap::kCols + col;
    if (s.level.linear_at(idx) == 0x2FE0) {
        s.spawn.g5316 = 0;
        s.spawn.g5000 = 0;
    } else {
        s.level.linear_set(idx, 0x2FE0);
    }
    s.spawn.gd574 = static_cast<uint16_t>(s.spawn.gd574 + 2);
}

// ---------------------------------------------------------------------------
// sub_1a008 — Hazard_PopupSpikes (table ds:0x9688, stride 4, count ds:0x05DA)
// ---------------------------------------------------------------------------
void update_1a008(WorldState& s)
{
    EntityTable& t = T(s, 0x9688);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        const uint16_t x = t.rec16(i, 0);
        const uint16_t y = t.rec16(i, 2);
        if (outside(s, x, y))
            continue;
        if (collision::object_hits_player(s, x, y)) {
            s.player.hit = 1;
            draw_world(s, SpriteBank::Object, 0x3C00, x, y);
        } else {
            draw_world(s, SpriteBank::Object, 0x3B60, x, y);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_1ac7a — Hazard_RedBallStatic (table ds:0x5C6C, stride 6, count 0x5004)
// ---------------------------------------------------------------------------
void update_1ac7a(WorldState& s)
{
    EntityTable& t = T(s, 0x5C6C);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        const uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (outside(s, x, y))
            continue;

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x40);
            t.set_rec16(i, 4, y);
        }

        if (collision::object_hits_player(s, x, y)) {
            t.set_rec16(i, 0, 0);
            s.player.hit = 1;
            spawn_loose(s, x, y, 2);
            play_sound(s, 0x21);
        }

        draw_world(s, SpriteBank::Anim, 0x8B60, x, y);
    }
}

// ---------------------------------------------------------------------------
// sub_1a9a2 — Point_TeleporterA (ds:0xC684/0xD139/0xC686/0xC279/0xC28B)
// ---------------------------------------------------------------------------
void update_1a9a2(WorldState& s)
{
    if (!s.spawn.gc684)
        return;

    if (s.spawn.gd139 == 1) {
        s.spawn.gd139 = 0;
        // Teleport to B (ds:0xC27B/0xC28D).
        s.camera.x = static_cast<uint16_t>(s.spawn.gc27b - s.player.screen_x + 2);
        s.camera.y = static_cast<uint16_t>(s.spawn.gc28d + 0xFD00);
        s.player.grounded = 1; // ds:0x0644
        s.keys.up = false;     // ds:0xC68C
        s.spawn.gc68a = 8;     // ds:0xC68A (timer B)
        s.spawn.gc686 = 0;     // ds:0xC686 (timer A)
    }

    if (s16(s.spawn.gd139) > 1)
        s.spawn.gd139 = static_cast<uint16_t>(s.spawn.gd139 - 1);

    if (s16(s.spawn.gc686) > 0) {
        const uint16_t phase = static_cast<uint16_t>(s.spawn.gc686 % 4);
        draw_1a525(s, phase, s.spawn.gc279, s.spawn.gc28b);
        s.spawn.gc686 = static_cast<uint16_t>(s.spawn.gc686 - 1);
    } else {
        const uint16_t phase = static_cast<uint16_t>(s.spawn.gd139 % 4);
        draw_1a525(s, phase, s.spawn.gc279, s.spawn.gc28b);
    }

    if (s.spawn.g68f7
        && collision::object_hits_player(s, static_cast<uint16_t>(s.spawn.gc279 + 2),
                                         s.spawn.gc28b)) {
        s.spawn.g68f7 = 0;
        // sub_22198 — «Secret Tip: Press the UP ARROW to activate the
        // TRANSPORTER» (M12).
        request_secret(s, data::SecretScreen::Transporter);
    }

    if (collision::object_hits_player(s, static_cast<uint16_t>(s.spawn.gc279 + 2),
                                      s.spawn.gc28b)
        && key_up(s) && s.spawn.gd139 == 0 && !key_left(s) && !key_right(s)
        && !key_jump(s)) {
        s.spawn.gd139 = 8;
        play_sound(s, 0x07);
    }
}

// ---------------------------------------------------------------------------
// sub_1aa95 — Point_TeleporterB (ds:0xC688/0xD13B/0xC68A/0xC27B/0xC28D)
// ---------------------------------------------------------------------------
void update_1aa95(WorldState& s)
{
    if (!s.spawn.gc688)
        return;

    if (s.spawn.gd13b == 1) {
        s.spawn.gd13b = 0;
        // Teleport to A (ds:0xC279/0xC28B).
        s.camera.x = static_cast<uint16_t>(s.spawn.gc279 - s.player.screen_x + 2);
        s.camera.y = static_cast<uint16_t>(s.spawn.gc28b + 0xFD00);
        s.player.grounded = 1;
        s.keys.up = false;
        s.spawn.gc686 = 8; // ds:0xC686 (timer A)
        s.spawn.gc68a = 0; // ds:0xC68A (timer B)
    }

    if (s16(s.spawn.gd13b) > 1)
        s.spawn.gd13b = static_cast<uint16_t>(s.spawn.gd13b - 1);

    if (s16(s.spawn.gc68a) > 0) {
        const uint16_t phase = static_cast<uint16_t>(s.spawn.gc68a % 4);
        draw_1a525(s, phase, s.spawn.gc27b, s.spawn.gc28d);
        s.spawn.gc68a = static_cast<uint16_t>(s.spawn.gc68a - 1);
    } else {
        const uint16_t phase = static_cast<uint16_t>(s.spawn.gd13b % 4);
        draw_1a525(s, phase, s.spawn.gc27b, s.spawn.gc28d);
    }

    if (s.spawn.g68f7
        && collision::object_hits_player(s, static_cast<uint16_t>(s.spawn.gc27b + 2),
                                         s.spawn.gc28d)) {
        s.spawn.g68f7 = 0;
        // sub_22198 — the same "Secret Tip" of the transporter (M12).
        request_secret(s, data::SecretScreen::Transporter);
    }

    if (collision::object_hits_player(s, static_cast<uint16_t>(s.spawn.gc27b + 2),
                                      s.spawn.gc28d)
        && key_up(s) && s.spawn.gd13b == 0 && !key_left(s) && !key_right(s)
        && !key_jump(s)) {
        s.spawn.gd13b = 8;
        play_sound(s, 0x07);
    }
}

// ---------------------------------------------------------------------------
// sub_1647b — Enemy_FireWheel (table ds:0xABEC, stride 6, count ds:0x05B2;
// hit attempts — ds:0x4EDA[si], counters 0x05AE/0x05B0)
// ---------------------------------------------------------------------------
void update_1647b(WorldState& s)
{
    s.spawn.g05ae = static_cast<uint16_t>(s.spawn.g05ae + 1);
    s.spawn.g05b0 = static_cast<uint16_t>(s.spawn.g05b0 + 1);
    if (s.spawn.g05b0 == 0x3C)
        s.spawn.g05b0 = 0;
    if (s16(s.spawn.g05b0) < 0x19 && s16(s.spawn.g05ae) >= 4)
        s.spawn.g05ae = 0;
    if (s16(s.spawn.g05b0) >= 0x19 && s16(s.spawn.g05ae) >= 8)
        s.spawn.g05ae = 4;

    EntityTable& t = T(s, 0xABEC);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (collision::player_shot_hits(s, x, y)
            || collision::player_shot_hits(s, static_cast<uint16_t>(x + 2), y)) {
            if (s16(s.spawn.g05b0) < 0x19 && i < s.spawn.g4eda.size())
                s.spawn.g4eda[i] = static_cast<uint16_t>(s.spawn.g4eda[i] + 1);
        }

        if (i < s.spawn.g4eda.size() && s.spawn.g4eda[i] == 2) {
            spawn_multisprite(s, static_cast<uint16_t>(x + 2), y);
            spawn_multisprite(s, x, y);
            spawn_effect_c(s, static_cast<uint16_t>(x + 2),
                           static_cast<uint16_t>(y - 0x80));
            spawn_loose(s, static_cast<uint16_t>(x + 1), y, 1);
            spawn_loose(s, static_cast<uint16_t>(x + 1),
                        static_cast<uint16_t>(y - 0x80), 1);
            spawn_loose(s, x, static_cast<uint16_t>(y - 0x80), 1);
            add_score(s, 0x1388);
            t.set_rec16(i, 0, 0);
            continue;
        }

        if (i < s.spawn.g4eda.size() && s.spawn.g4eda[i] == 1
            && s.timers.anim_phase == 0) {
            spawn_effect_c(s, static_cast<uint16_t>(x + 2),
                           static_cast<uint16_t>(y - 0x40));
        }

        if (!two_tiles_solid(s, static_cast<uint16_t>(x + 1),
                             static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x80);
            t.set_rec16(i, 4, y);
        } else {
            uint16_t state = t.rec16(i, 0);
            if (state == 1) {
                if (!collision::hit_breakable(s, x, static_cast<uint16_t>(y + 0x80))
                    || collision::hit_breakable(s, x, y)) {
                    state = 2;
                    t.set_rec16(i, 0, 2);
                    // loc_1663f -> loc_16660: the state-2 block runs immediately.
                } else if (s.timers.anim_phase == 0
                           || s.timers.anim_phase == 0x40) {
                    x = static_cast<uint16_t>(x - 1);
                    t.set_rec16(i, 2, x);
                }
            }
            if (state == 2) {
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x + 3),
                                              static_cast<uint16_t>(y + 0x80))
                    || collision::hit_breakable(s, static_cast<uint16_t>(x + 3), y)) {
                    t.set_rec16(i, 0, 1);
                } else if (s.timers.anim_phase == 0
                           || s.timers.anim_phase == 0x40) {
                    x = static_cast<uint16_t>(x + 1);
                    t.set_rec16(i, 2, x);
                }
            }
        }

        draw_1633f(s, s.spawn.g05ae, t.rec16(i, 2), t.rec16(i, 4));
    }
}

// ---------------------------------------------------------------------------
// sub_1b904 — Enemy_FireMonster (table ds:0xA680, stride 6, count ds:0x05FE)
// ---------------------------------------------------------------------------
void update_1b904(WorldState& s)
{
    if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
        s.spawn.g0700 = static_cast<uint16_t>(s.spawn.g0700 + 1);
        if (s.spawn.g0700 == 3)
            s.spawn.g0700 = 0;
    }

    EntityTable& t = T(s, 0xA680);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x40);
            t.set_rec16(i, 4, y);
        }

        if (collision::hit_breakable(s, static_cast<uint16_t>(x - 1), y)
            || !two_tiles_solid(s, static_cast<uint16_t>(x - 2),
                                static_cast<uint16_t>(y + 0x80))) {
            state = 2;
            t.set_rec16(i, 0, 2);
        }
        if (collision::hit_breakable(s, static_cast<uint16_t>(x + 2), y)
            || !two_tiles_solid(s, static_cast<uint16_t>(x + 2),
                                static_cast<uint16_t>(y + 0x80))) {
            state = 1;
            t.set_rec16(i, 0, 1);
        }

        if (state == 1) {
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                x = static_cast<uint16_t>(x - 1);
                t.set_rec16(i, 2, x);
            }
            draw_1b876(s, s.spawn.g0700, t.rec16(i, 2), t.rec16(i, 4));
        } else if (state == 2) {
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                x = static_cast<uint16_t>(x + 1);
                t.set_rec16(i, 2, x);
            }
            draw_1b876(s, static_cast<uint16_t>(s.spawn.g0700 + 3),
                       t.rec16(i, 2), t.rec16(i, 4));
        }

        collision::player_shot_hits(s, t.rec16(i, 2), t.rec16(i, 4));
        if (collision::object_hits_player(s, t.rec16(i, 2), t.rec16(i, 4)))
            s.player.hit = 1;
    }
}

// ---------------------------------------------------------------------------
// sub_189d9 — Enemy_Helicopter (table ds:0x5EC9, stride 12, count ds:0x05CE)
// ---------------------------------------------------------------------------
void update_189d9(WorldState& s)
{
    s.spawn.g06f1 = (s.spawn.g06f1 == 0) ? 1 : 0;

    EntityTable& t = T(s, 0x5EC9);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        if (t.rec16(i, 0) == 0)
            continue;
        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (!outside(s, x, y) && t.rec16(i, 6) == 0) {
            if (two_tiles_solid(s, static_cast<uint16_t>(x + 3),
                                static_cast<uint16_t>(y + 0x80)))
                t.set_rec16(i, 6, 0x18);
            else
                t.set_rec16(i, 6, 1);
        }

        uint16_t f6 = t.rec16(i, 6);
        if (f6 == 0)
            continue;

        if (s16(f6) > 2) {
            t.set_rec16(i, 6, static_cast<uint16_t>(f6 - 1));
            y = static_cast<uint16_t>(y - 0x10);
            t.set_rec16(i, 4, y);
        }

        f6 = t.rec16(i, 6);
        y = t.rec16(i, 4);
        if (s16(t.rec16(i, 10)) > 1 && s16(f6) <= 2) {
            y = static_cast<uint16_t>(y + 0x10);
            t.set_rec16(i, 4, y);
            const uint16_t f10 = static_cast<uint16_t>(t.rec16(i, 10) + 1);
            t.set_rec16(i, 10, f10);
            if (s16(f10) >= 0x18
                || two_tiles_solid(s, static_cast<uint16_t>(x + 3),
                                   static_cast<uint16_t>(y + 0x80))) {
                t.set_rec16(i, 6, 0x18);
                t.set_rec16(i, 10, 0);
            }
        }

        // Movement toward the player (left/right/center).
        const uint16_t px = player_world_x(s);
        if (s16(static_cast<uint16_t>(x + 3)) > s16(px)) {
            t.set_rec16(i, 0, 2);
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x - 2), y)) {
                    x = static_cast<uint16_t>(x - 1);
                    t.set_rec16(i, 2, x);
                }
            }
        } else if (s16(static_cast<uint16_t>(x + 3)) < s16(px)) {
            t.set_rec16(i, 0, 3);
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                if (!collision::hit_breakable(s, static_cast<uint16_t>(x + 8), y)) {
                    x = static_cast<uint16_t>(x + 1);
                    t.set_rec16(i, 2, x);
                }
            }
        } else {
            if (s16(t.rec16(i, 6)) < 3 && t.rec16(i, 10) == 0)
                t.set_rec16(i, 10, 2);
            t.set_rec16(i, 0, 1);
        }

        // Shot hits.
        const bool shot =
            collision::player_shot_hits(s, x, y) != 0
            || collision::player_shot_hits(s, static_cast<uint16_t>(x + 8), y) != 0
            || collision::player_shot_hits(s, static_cast<uint16_t>(x + 4),
                                           static_cast<uint16_t>(y - 0x80)) != 0;
        if (shot && t.rec16(i, 8) != 0)
            t.set_rec16(i, 8, static_cast<uint16_t>(t.rec16(i, 8) - 1));

        if (s16(t.rec16(i, 8)) < 4 && s.timers.anim_phase == 0)
            spawn_effect_c(s, static_cast<uint16_t>(x + 3),
                           static_cast<uint16_t>(y - 0x60));
        if (s16(t.rec16(i, 8)) < 3 && s.timers.anim_phase == 0x20)
            spawn_effect_c(s, x, static_cast<uint16_t>(y - 0x60));
        if (s16(t.rec16(i, 8)) < 2 && s.timers.anim_phase == 0x40)
            spawn_effect_c(s, static_cast<uint16_t>(x + 2),
                           static_cast<uint16_t>(y - 0x80));

        if (t.rec16(i, 8) == 0) {
            // Death of the helicopter.
            if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))
                && !two_tiles_solid(s, static_cast<uint16_t>(x + 8),
                                    static_cast<uint16_t>(y + 0x80))) {
                y = static_cast<uint16_t>(y + 0x20);
                t.set_rec16(i, 4, y);
            } else {
                spawn_multisprite(s, x, y);
                spawn_multisprite(s, static_cast<uint16_t>(x + 2),
                                  static_cast<uint16_t>(y - 0x40));
                spawn_multisprite(s, static_cast<uint16_t>(x + 4), y);
                spawn_multisprite(s, static_cast<uint16_t>(x + 6),
                                  static_cast<uint16_t>(y - 0x40));
                spawn_multisprite(s, static_cast<uint16_t>(x + 8), y);
                spawn_effect_b(s, static_cast<uint16_t>(x + 1),
                               static_cast<uint16_t>(y - 0x20));
                spawn_effect_b(s, static_cast<uint16_t>(x + 5),
                               static_cast<uint16_t>(y - 0x80));
                spawn_loose(s, static_cast<uint16_t>(x + 1),
                            static_cast<uint16_t>(y - 0x20), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 7),
                            static_cast<uint16_t>(y - 0x40), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 1),
                            static_cast<uint16_t>(y - 0x20), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 2),
                            static_cast<uint16_t>(y - 0x80), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 3),
                            static_cast<uint16_t>(y - 0x80), 1);
                spawn_loose(s, static_cast<uint16_t>(x + 5),
                            static_cast<uint16_t>(y - 0x20), 1);
                t.set_rec16(i, 0, 0);
                add_score(s, 0x1388);
                continue;
            }
        }

        const uint16_t state = t.rec16(i, 0);
        if (state == 1) {
            draw_188ba(s, static_cast<uint16_t>(s.spawn.g06f1 + 2), x,
                       static_cast<uint16_t>(y - 0x80));
            draw_1876f(s, 1, x, y);
        } else if (state == 2) {
            draw_188ba(s, s.spawn.g06f1, x, static_cast<uint16_t>(y - 0x80));
            draw_1876f(s, 0, x, y);
        } else if (state == 3) {
            draw_188ba(s, static_cast<uint16_t>(s.spawn.g06f1 + 4), x,
                       static_cast<uint16_t>(y - 0x80));
            draw_1876f(s, 2, x, y);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_1b432 — Enemy_KillerRabbitoid (table ds:0x73FB, stride 8, count 0x0600)
// ---------------------------------------------------------------------------
void update_1b432(WorldState& s)
{
    s.spawn.g5312 = 1;
    EntityTable& t = T(s, 0x73FB);
    const uint16_t n = t.count();
    static constexpr uint16_t kFireFrames[4] = {0, 6, 3, 7};
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        s.spawn.g5312 = 0;

        if (s16(state) > 2) {
            const uint16_t f6 = t.rec16(i, 6);
            if (f6 <= 3)
                draw_1b38b(s, kFireFrames[f6], t.rec16(i, 2), t.rec16(i, 4));
            t.set_rec16(i, 0, static_cast<uint16_t>(state + 1));
            uint16_t nf6 = static_cast<uint16_t>(f6 + 1);
            if (nf6 == 4)
                nf6 = 0;
            t.set_rec16(i, 6, nf6);
            if (t.rec16(i, 0) == 0x14) {
                const uint16_t x = t.rec16(i, 2);
                const uint16_t y = t.rec16(i, 4);
                t.set_rec16(i, 0, 0);
                spawn_effect_c(s, x, y);
                spawn_effect_c(s, x, static_cast<uint16_t>(y - 0x80));
                spawn_effect_c(s, static_cast<uint16_t>(x - 1),
                               static_cast<uint16_t>(y - 0x40));
                spawn_effect_c(s, static_cast<uint16_t>(x + 1),
                               static_cast<uint16_t>(y - 0x40));
                spawn_effect_c(s, static_cast<uint16_t>(x + 1),
                               static_cast<uint16_t>(y - 0xC0));
                spawn_effect_c(s, static_cast<uint16_t>(x - 1), y);
                add_score(s, 0x1388);
                spawn_effect_a(s, x, y, 0x0640);
            }
            continue;
        }

        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
            y = static_cast<uint16_t>(y + 0x40);
            t.set_rec16(i, 4, y);
        } else {
            bool did_left = false;
            if (collision::hit_breakable(s, static_cast<uint16_t>(x - 1), y)
                && state == 1) {
                state = 2;
                t.set_rec16(i, 0, 2);
                t.set_rec16(i, 6, 0);
                did_left = true;
            }
            if (!did_left
                && collision::hit_breakable(s, static_cast<uint16_t>(x + 2), y)
                && state == 2) {
                state = 1;
                t.set_rec16(i, 0, 1);
                t.set_rec16(i, 6, 0);
            }
        }

        x = t.rec16(i, 2);
        y = t.rec16(i, 4);
        if (t.rec16(i, 6) == 0) {
            if (state == 1)
                draw_1b38b(s, 6, x, y);
            else if (state == 2)
                draw_1b38b(s, 7, x, y);
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40)
                t.set_rec16(i, 6, 1);
            continue;
        }

        if (state == 1) {
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                x = static_cast<uint16_t>(x - 1);
                t.set_rec16(i, 2, x);
            }
            const uint16_t f6 = t.rec16(i, 6);
            const uint16_t frame = (s16(f6) < 3) ? f6 : static_cast<uint16_t>(5 - f6);
            draw_1b38b(s, frame, x, y);
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                if (two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                    uint16_t nf = static_cast<uint16_t>(t.rec16(i, 6) + 1);
                    if (nf == 6)
                        nf = 1;
                    t.set_rec16(i, 6, nf);
                }
            }
        } else if (state == 2) {
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                x = static_cast<uint16_t>(x + 1);
                t.set_rec16(i, 2, x);
            }
            const uint16_t f6 = t.rec16(i, 6);
            const uint16_t frame = (s16(f6) < 3)
                                       ? static_cast<uint16_t>(f6 + 2)
                                       : static_cast<uint16_t>(8 - f6);
            draw_1b38b(s, frame, x, y);
            if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                if (two_tiles_solid(s, x, static_cast<uint16_t>(y + 0x80))) {
                    uint16_t nf = static_cast<uint16_t>(t.rec16(i, 6) + 1);
                    if (nf == 6)
                        nf = 1;
                    t.set_rec16(i, 6, nf);
                }
            }
        }

        x = t.rec16(i, 2);
        y = t.rec16(i, 4);
        if (collision::player_shot_hits(s, x, y) != 0) {
            t.set_rec16(i, 0, 0);
            spawn_effect_c(s, x, y);
            spawn_effect_c(s, x, static_cast<uint16_t>(y - 0x80));
            spawn_effect_c(s, static_cast<uint16_t>(x - 1),
                           static_cast<uint16_t>(y - 0x40));
            spawn_effect_c(s, static_cast<uint16_t>(x + 1),
                           static_cast<uint16_t>(y - 0x40));
            spawn_effect_c(s, static_cast<uint16_t>(x + 1),
                           static_cast<uint16_t>(y - 0xC0));
            spawn_effect_c(s, static_cast<uint16_t>(x - 1), y);
            play_sound(s, 0x12);
            add_score(s, 0x00C8);
            continue;
        }
        if (collision::object_hits_player(s, x, y)) {
            s.player.hit = 1;
            play_sound(s, 0x23);
            t.set_rec16(i, 0, 3);
            t.set_rec16(i, 6, 0);
        }
    }
}

// ---------------------------------------------------------------------------
// sub_14776 — Mech_Rocket (table ds:0x6BB2, stride 6, count ds:0x053E)
// ---------------------------------------------------------------------------
void update_14776(WorldState& s)
{
    s.timers.render_flags2 = 1; // ds:0x4ED8

    EntityTable& t = T(s, 0x6BB2);
    const uint16_t n = t.count();
    for (uint16_t i = 0; i < n; ++i) {
        uint16_t state = t.rec16(i, 0);
        if (state == 0)
            continue;
        s.timers.render_flags2 = 0;

        uint16_t x = t.rec16(i, 2);
        uint16_t y = t.rec16(i, 4);

        if (collision::player_shot_hits(s, x, y) != 0 && state == 1) {
            t.set_rec16(i, 0, 2);
            state = 2;
            play_sound(s, 0x1E);
            add_score(s, 0x00C8);
        }

        if (s16(state) > 1 && s16(state) < 0x0A) {
            if (state == 9) {
                // Map cells: [raw+254] = [raw+510] (raw = lin+1), i.e.
                // linear[lin+128] = linear[lin+256].
                const int lin = map_index(x, y);
                const uint16_t v = s.level.linear_at(lin + 256);
                s.level.linear_set(lin + 128, v);
                spawn_multisprite(s, x, static_cast<uint16_t>(y + 0x80));
            }
            if (state == 3) {
                spawn_loose(s, x, static_cast<uint16_t>(y + 0x80), 3);
            }
            if (state & 1) {
                // Odd states: if (x, y+0x80) is visible, draw 0x0AA0.
                if (!outside(s, x, static_cast<uint16_t>(y + 0x80)))
                    draw_at(s, SpriteBank::Object, 0x0AA0, x, y, 0x20);
            }
            state = static_cast<uint16_t>(state + 1);
            t.set_rec16(i, 0, state);
        }

        state = t.rec16(i, 0);
        if (state == 0x0A) {
            y = static_cast<uint16_t>(y - 0x80);
            t.set_rec16(i, 4, y);
            if ((y & 0xFF) != 0) {
                if (!outside(s, x, static_cast<uint16_t>(y + 0x80)))
                    draw_at(s, SpriteBank::Object, 0x0A00, x, y, 0x20);
                if (!outside(s, x, static_cast<uint16_t>(y + 0x100)))
                    draw_at(s, SpriteBank::Object, 0x0AA0, x, y, 0x30);
            }
        }

        if (!outside(s, x, static_cast<uint16_t>(y - 0x180)))
            draw_at(s, SpriteBank::Object, 0x06E0, x, y, -0x20);
        if (!outside(s, x, static_cast<uint16_t>(y - 0xFE)))
            draw_at(s, SpriteBank::Object, 0x0780, x, y, -0x10);
        if (!outside(s, x, static_cast<uint16_t>(y - 0x80)))
            draw_at(s, SpriteBank::Object, 0x0780, x, y, 0);
        if (!outside(s, x, y))
            draw_at(s, SpriteBank::Object, 0x0820, x, y, 0x10);
        if (!outside(s, static_cast<uint16_t>(x - 2), y))
            draw_at(s, SpriteBank::Object, 0x08C0, static_cast<uint16_t>(x - 2), y, 0x10);
        if (!outside(s, static_cast<uint16_t>(x + 2), y))
            draw_at(s, SpriteBank::Object, 0x0960, static_cast<uint16_t>(x + 2), y, 0x10);

        // Support (explosion at ds:0x053E).
        if (!two_tiles_solid(s, x, static_cast<uint16_t>(y - 0x200)))
            continue;
        if (state != 0x0A)
            continue;

        // Explosion: 5 multi-sprites and clearing two map cells (2 rows).
        spawn_multisprite(s, static_cast<uint16_t>(x - 3),
                          static_cast<uint16_t>(y - 0x200));
        spawn_multisprite(s, static_cast<uint16_t>(x + 2),
                          static_cast<uint16_t>(y - 0x180));
        spawn_multisprite(s, static_cast<uint16_t>(x + 1),
                          static_cast<uint16_t>(y - 0x180));
        spawn_multisprite(s, static_cast<uint16_t>(x - 1),
                          static_cast<uint16_t>(y - 0x100));
        spawn_multisprite(s, x, static_cast<uint16_t>(y - 0x80));
        t.set_rec16(i, 0, 0);
        // Original (raw map address = lin+1):
        //   value = map[raw + 0xFC80/2]  (lin - 384)
        //   map[raw + 0xFBFE/2] = value  (lin - 512)
        const int lin = map_index(x, y);
        const uint16_t v = s.level.linear_at(lin - 384);
        s.level.linear_set(lin - 512, v);
    }
}

// ---------------------------------------------------------------------------
// sub_1bf05 — Boss_DrProtonEp1/Ep3 (0x3042/0x3043)
// ---------------------------------------------------------------------------
void update_1bf05(WorldState& s)
{
    // Final animation after the win (ds:0x554A).
    if (s.spawn.g554a) {
        s.spawn.g554a = static_cast<uint16_t>(s.spawn.g554a + 1);
        if (s.spawn.g554a == 0x0A)
            s.spawn.gc293 = 1; // episode completed
        return;
    }

    s.spawn.g0602 = (s.spawn.g0602 == 0) ? 1 : 0;
    if (!s.spawn.gc283)
        return;

    if (s.spawn.gd56c == 2)
        goto dying;
    if (s.spawn.gd56c == 0)
        goto finish;
    // gd56c == 1 — the boss fight.

    if (s.spawn.g0608)
        goto move_phase;

    // ---- attack / firing phase -------------------------------------------
    s.spawn.g0604 = static_cast<uint16_t>(s.spawn.g0604 + 1);
    if ((s16(s.spawn.g060c) >> 1) == s16(s.spawn.g0604)) {
        const uint16_t px = player_world_x(s);
        // Original (1097:b618..b630): (px-2) < gb630 (player on the left) ->
        // sub_124fa(1, x, y-0x20) — projectile to the left; otherwise
        // (loc_1bf8a, player on the right) -> sub_124fa(2, x+3, y-0x20) —
        // projectile to the right.
        if (s16(static_cast<uint16_t>(px - 2)) >= s16(s.spawn.gb630)) {
            projectiles::spawn_projectile(
                s, 2, static_cast<uint16_t>(s.spawn.gb630 + 3),
                static_cast<uint16_t>(s.spawn.gb634 - 0x20));
        } else {
            projectiles::spawn_projectile(
                s, 1, s.spawn.gb630, static_cast<uint16_t>(s.spawn.gb634 - 0x20));
        }
    }
    if (s16(s.spawn.g0604) > s16(s.spawn.g060c)) {
        s.spawn.g0604 = 0;
        s.spawn.g0606 = 0;
        s.spawn.g0608 = 1;
        const uint16_t px = player_world_x(s);
        s.spawn.g060a =
            (s16(static_cast<uint16_t>(px - 2)) < s16(s.spawn.gb630)) ? 1 : 0;
    }
    goto draw_boss;

move_phase:
    // ---- movement (12 steps by the ds:0x0702 table) --------------------------
    s.spawn.gb634 = static_cast<uint16_t>(
        s.spawn.gb634 + kDrProtonYDelta[s.spawn.g0606 % 12]);
    if (!s.spawn.g060a) {
        const uint16_t kx = static_cast<uint16_t>(s.spawn.gb630 + 3);
        const uint16_t ky = static_cast<uint16_t>(s.spawn.gb634 - 0x40);
        if (!collision::hit_breakable(s, kx, ky))
            s.spawn.gb630 = static_cast<uint16_t>(s.spawn.gb630 + 1);
    } else {
        const uint16_t kx = static_cast<uint16_t>(s.spawn.gb630 - 1);
        const uint16_t ky = static_cast<uint16_t>(s.spawn.gb634 - 0x40);
        if (!collision::hit_breakable(s, kx, ky))
            s.spawn.gb630 = static_cast<uint16_t>(s.spawn.gb630 - 1);
    }
    s.spawn.g0606 = static_cast<uint16_t>(s.spawn.g0606 + 1);
    if (s.spawn.g0606 == 0x0C) {
        s.spawn.g0608 = 0;
        s.spawn.g060c =
            static_cast<uint16_t>((s16(s.timers.anim_phase) >> 1) + 1);
        s.spawn.g0604 = 0;
    }

draw_boss: {
    const uint16_t px = player_world_x(s);
    const uint16_t frame =
        (s16(static_cast<uint16_t>(px - 2)) < s16(s.spawn.gb630))
            ? s.spawn.g0602
            : static_cast<uint16_t>(s.spawn.g0602 + 2);
    draw_1bc02(s, frame, s.spawn.gb630, s.spawn.gb634);
}
    // The player's shot hitting the boss's head.
    if (collision::player_shot_hits(s, static_cast<uint16_t>(s.spawn.gb630 + 1),
                                    static_cast<uint16_t>(s.spawn.gb634 - 0x40)) != 0) {
        spawn_loose(s, static_cast<uint16_t>(s.spawn.gb630 + 2),
                    static_cast<uint16_t>(s.spawn.gb634 - 0x5C), 3);
        s.spawn.gd142 = static_cast<uint16_t>(s.spawn.gd142 - 1);
    }
    // Smoke/explosions at low health.
    if (s.timers.anim_phase != 0 && s16(s.spawn.gd142) < 0x0A) {
        if (s16(s.spawn.gd142) < 0x0A)
            spawn_effect_c(s, static_cast<uint16_t>(s.spawn.gb630 + 2),
                           static_cast<uint16_t>(s.spawn.gb634 - 0x20));
        if (s16(s.spawn.gd142) < 6)
            spawn_effect_c(s, static_cast<uint16_t>(s.spawn.gb630 + 1),
                           static_cast<uint16_t>(s.spawn.gb634 - 0x40));
        if (s16(s.spawn.gd142) < 2)
            spawn_effect_c(s, static_cast<uint16_t>(s.spawn.gb630 + 3),
                           static_cast<uint16_t>(s.spawn.gb634 - 0x40));
    }
    if (s.spawn.gd142 == 1 && s.spawn.gb9dc) {
        s.spawn.gd56c = 0;
        return;
    }
    if (s.spawn.gd142 == 0)
        s.spawn.gd56c = 2;
    return;

finish:
    // ---- gd56c == 0: finale scene ---------------------------------------
    if (!outside(s, s.spawn.gb630, s.spawn.gb634) && !s.lift_flag) {
        s.lift_flag = 1;
        play_sound(s, 0x28);
        s.keys.left = false;
        s.keys.right = false;
        s.keys.up = false;
        s.keys.down = false;
        s.keys.fire = false;
        s.keys.jump = false;
    }
    if (s16(s.lift_flag) > 0x1E)
        s.spawn.gc293 = 1;
    if (s.lift_flag)
        s.lift_flag = static_cast<uint16_t>(s.lift_flag + 1);
    if (s.lift_flag && s16(s.spawn.gb634) > 0x100 && s16(s.camera.y) > 0x100) {
        s.spawn.gb634 = static_cast<uint16_t>(s.spawn.gb634 - 0x80);
        s.camera.y = static_cast<uint16_t>(s.camera.y - 0x80);
        s.shoot_lock = 1; // ds:0x060E
    }
    {
        const uint16_t px = player_world_x(s);
        const uint16_t frame =
            (s16(static_cast<uint16_t>(px - 2)) < s16(s.spawn.gb630))
                ? s.spawn.g0602
                : static_cast<uint16_t>(s.spawn.g0602 + 2);
        draw_1bc02(s, frame, s.spawn.gb630, s.spawn.gb634);
    }
    return;

dying:
    // ---- gd56c == 2: death of the boss ------------------------------------------
    s.spawn.gb634 = static_cast<uint16_t>(s.spawn.gb634 + 0x20);
    if (s.timers.anim_phase == 0)
        spawn_multisprite(s, static_cast<uint16_t>(s.spawn.gb630 + 2), s.spawn.gb634);
    if (s.timers.anim_phase == 0x20)
        spawn_loose(s, static_cast<uint16_t>(s.spawn.gb630 + 2), s.spawn.gb634, 1);
    if (s.timers.anim_phase == 0x40)
        spawn_multisprite(s, s.spawn.gb630, s.spawn.gb634);
    if (s.timers.anim_phase == 0x60)
        spawn_loose(s, static_cast<uint16_t>(s.spawn.gb630 + 2), s.spawn.gb634, 3);
    {
        const uint16_t px = player_world_x(s);
        const uint16_t frame =
            (s16(static_cast<uint16_t>(px - 2)) < s16(s.spawn.gb630)) ? 0 : 2;
        draw_1bc02(s, frame, s.spawn.gb630, s.spawn.gb634);
    }
    if (two_tiles_solid(s, static_cast<uint16_t>(s.spawn.gb630 + 1), s.spawn.gb634)) {
        play_sound(s, 0x29);
        s.spawn.g554a = 1;
    }
}

} // namespace duke::game::objects
