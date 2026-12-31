#include "game/player.hpp"

#include <cstdint>

#include "data/tables.hpp"
#include "game/camera.hpp"
#include "game/collision.hpp"
#include "game/hooks.hpp"
#include "game/objects.hpp"
#include "world/world.hpp"

namespace duke::game::player {

using namespace duke::world;

namespace {

inline int16_t s16(uint16_t v) { return static_cast<int16_t>(v); }

// sub_12165: drawing a player frame (4 quadrants 16x16) into render commands.
// y — screen Y in pixels, x — screen X in bytes (1 byte = 8 px).
void emit_player_frame(WorldState& s, uint16_t frame, uint16_t y, uint16_t x)
{
    // if ((short)ds:0x4ED2 < 4 && !ds:0x5002) — otherwise the sprite is not drawn.
    if (s16(s.timers.frame_delay) >= 4)
        return;
    if (s.lift_flag)
        return;

    if (s.player.blink_timer > 0)
        s.player.blink_timer--;

    auto push = [&](uint8_t quad, int px, int py) {
        if (s.render.player_sprite_count >= int(s.render.player_sprites.size()))
            return;
        PlayerSpriteCmd& cmd = s.render.player_sprites[size_t(s.render.player_sprite_count++)];
        cmd.frame = frame;
        cmd.quad = quad;
        cmd.x = static_cast<int16_t>(px);
        cmd.y = static_cast<int16_t>(py);
    };

    // Top half (quadrants 0 and 1) — when y >= 0x20, blinking by d4bf % 2.
    if (s16(y) >= 0x20) {
        if ((s.player.blink_timer & 1) == 0) {
            push(0, (int(x) - 1) * 8, int(y) - 0x10);
            push(1, (int(x) + 1) * 8, int(y) - 0x10);
        }
    }
    // Bottom half (quadrants 2 and 3) — when y >= 0x10, otherwise grounded = 1.
    if (s16(y) >= 0x10) {
        if ((s.player.blink_timer & 1) == 0) {
            push(2, (int(x) - 1) * 8, int(y));
            push(3, (int(x) + 1) * 8, int(y));
        }
    } else {
        s.player.grounded = 1;
    }
}

} // namespace

// ============================================================================
// sub_127e7 — update the player for one frame
// ============================================================================
void update(WorldState& s)
{
    PlayerState& p = s.player;
    const InputState& k = s.keys;

    uint16_t& X = p.screen_x; // ds:0x0099
    uint16_t& Y = p.screen_y; // ds:0x009B

    s.render.player_sprite_count = 0;

    auto x_world = [&]() -> uint16_t { return static_cast<uint16_t>(X + s.camera.x); };
    auto sound = [&](uint16_t id) { s.sounds.push(id); };
    auto align_y = [&]() { Y = static_cast<uint16_t>((s16(Y) >> 4) << 4); };
    auto land = [&]() {
        // sub_13340(world_x, world_y): world_y = ((Y-0x10)>>4)*0x80 + camera.y.
        const uint16_t wx = x_world();
        const uint16_t wy = static_cast<uint16_t>(
            ((s16(static_cast<uint16_t>(Y - 0x10)) >> 4) << 7) + int(s.camera.y));
        hooks::land_effect(s, wx, wy);
        sound(0x0E);
    };
    auto draw_frame = [&](uint16_t frame) { emit_player_frame(s, frame, Y, X); };

    // --- 1. Reset the hit flag when invincibility is active -----------------
    if (p.hit && p.blink_timer)
        p.hit = 0;

    // --- 2. Logic (skipped during the death animation: ds:0x03A1) --------
    // sub_127e7 loc_127fa: if (ds16[0x03A1] != 0) -> loc_12cce (object
    // subsystems, without player physics/input/drawing).
    if (!s.death_anim) {
        // sub_11dae: empty under the feet, but we are "on the ground" -> start falling.
        if (collision::air_below(s, x_world(), Y) && p.on_ground) {
            p.on_ground = 0;
            p.in_air = 1;
        }

        // Air physics runs only when on_ground == 0 && climbing == 0.
        if (!p.on_ground && !p.climbing) {
            // Effect timer (loc_12831).
            if (p.effect)
                p.effect_timer++;
            if (p.effect_timer == 0x0e) {
                p.effect_timer = 0;
                p.effect = 0;
            }
            if (!collision::up_free(s, x_world(), Y)) {
                if (p.effect) {
                    p.effect = 0;
                    p.effect_timer = 0;
                }
            }

            // Jump ascent by the height table (loc_1287e..loc_12889).
            if (!p.in_air && p.jump_frame < 9 && collision::up_free(s, x_world(), Y)) {
                const uint8_t h =
                    data::kJumpHeightTable[p.jump_row % 2][p.jump_frame % data::kJumpTableRowLen];
                Y = static_cast<uint16_t>(Y - h);
                p.jump_frame = static_cast<uint8_t>(p.jump_frame + 1);
                p.grounded = 0;
                if (!collision::air_below(s, x_world(), Y)) {
                    // Landing right during the ascent.
                    p.on_ground = 1;
                    p.grounded = 1;
                    align_y();
                    land();
                    p.effect = 0;
                    p.effect_timer = 0;
                }
            } else {
                // loc_1290a
                p.in_air = 1;
            }

            // loc_1290f: phase in the air.
            if (p.in_air) {
                if (collision::air_below(s, x_world(), Y)) {
                    // loc_12974: gravity +8.
                    Y = static_cast<uint16_t>(Y + 8);
                } else {
                    // loc_12919: landing A.
                    p.on_ground = 1;
                    p.grounded = 1;
                    p.in_air = 0;
                    p.effect = 0;
                    p.effect_timer = 0;
                    align_y();
                    land();
                }

                // loc_12979: landing check B.
                if (!collision::air_below(s, x_world(), Y)) {
                    align_y();
                    land();
                    p.effect = 0;
                    p.effect_timer = 0;
                    p.grounded = 1;
                }

                // loc_129c8: main gravity (when Y is already at the bottom of the screen).
                if (s16(Y) >= 0x84) {
                    Y = static_cast<uint16_t>(Y + 8);
                    p.grounded = 1;
                    if (!collision::air_below(s, x_world(), Y)) {
                        // Landing C.
                        p.on_ground = 1;
                        p.jump_frame = 0;
                        p.in_air = 0;
                        align_y();
                        land();
                    }
                }
            }
        }

        // --- 3. Controls (loc_12a27) --------------------------------------

        // UP (layout[0], 0xC68C): "grab" — climbing a special tile (sub_11cc2).
        if (k.up && p.climbing && !p.jump_timer) {
            Y = static_cast<uint16_t>(Y - 0x10);
            if (collision::up_free(s, x_world(), Y)) {
                Y = static_cast<uint16_t>(Y - 0x10);
                if (collision::up_free(s, x_world(), Y)) {
                    p.jump_timer = 3;
                    p.climbing = 0;
                }
                Y = static_cast<uint16_t>(Y + 0x10);
            } else {
                p.jump_timer = 0;
                p.climbing = 1;
            }
            Y = static_cast<uint16_t>(Y + 0x10);
        }

        // DOWN (layout[1], 0xD134): release the grab.
        if (k.down && p.climbing) {
            p.anim = 0;
            p.climbing = 0;
        }

        // LEFT (layout[2], 0xD13F): turn / step left.
        if (!(p.climbing && k.fire) && !k.right && k.left && !p.jump_timer) {
            if (p.dir == 0) {
                if (collision::can_move_left(s, x_world(), Y))
                    X = static_cast<uint16_t>(X - 1);
            }
            if (p.dir == 0) {
                // loc_12ae3: walking animation (frame 0..3), bump when blocked.
                if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                    if (!collision::air_below(s, x_world(), Y))
                        sound(0x16);
                    p.anim = (p.anim < 3) ? uint8_t(p.anim + 1) : uint8_t(0);
                }
            } else {
                // loc_12aca: turn left.
                p.dir = 0;
                p.anim = 0;
                p.effect = 0;
            }
        }

        // loc_12b13: horizontal scroll to the left.
        camera::scroll_after_left(s);

        // RIGHT (layout[3], 0xD4C0): turn / step right.
        if (!(p.climbing && k.fire) && !k.left && k.right && !p.jump_timer) {
            if (p.dir != 0) {
                if (collision::can_move_right(s, x_world(), Y))
                    X = static_cast<uint16_t>(X + 1);
            }
            if (p.dir != 0) {
                // loc_12ba7: walking animation.
                if (s.timers.anim_phase == 0 || s.timers.anim_phase == 0x40) {
                    if (!collision::air_below(s, x_world(), Y))
                        sound(0x16);
                    p.anim = (p.anim < 3) ? uint8_t(p.anim + 1) : uint8_t(0);
                }
            } else {
                // loc_12b8e: turn right.
                p.dir = 4;
                p.anim = 0;
                p.effect = 0;
            }
        }

        // loc_12bd7: horizontal scroll to the right.
        camera::scroll_after_right(s);

        // loc_12c19: "grab" -> forced into the air + tile check.
        if (p.climbing) {
            align_y();
            p.in_air = 1;
            p.on_ground = 0;
            collision::up_free(s, x_world(), Y);
        }

        // JUMP (layout[5], 0xD138): jump by the height table (sub_127e7 loc_12c3c).
        if (k.jump && p.on_ground && !p.jump_held && !p.climbing && !p.jump_timer) {
            p.on_ground = 0;
            p.jump_frame = 0;
            p.in_air = 0;
            // sub_127e7 loc_12c50..loc_12cac: the flip with the jump boots is
            // triggered by the movement direction held at the jump start
            // (the LEFT key → ds:0xa679 = 1, the RIGHT key → ds:0xa679 = 2),
            // only on the frame anim_phase (ds:0x0437) == 0 and only if a step
            // in that direction is possible (sub_11bb7 / sub_11c3e).
            if (p.jump_row) {
                if (s.timers.anim_phase == 0) {
                    if (k.left && collision::can_move_left(s, x_world(), Y))
                        p.effect = 1; // the left flip frames 0x0E..0x14
                    if (k.right && collision::can_move_right(s, x_world(), Y))
                        p.effect = 2; // the right flip frames 0x15..0x1B
                }
            }
            sound(0x0D);
        }

        // ds:0xA0F3 — jump debounce.
        if (k.jump && !p.climbing)
            p.jump_held = 1;
        else
            p.jump_held = 0;
    } // !death_anim (ds:0x03A1)

    // --- 4. sub_11e1f: background animation phase (0/0x20/0x40/0x60) ----------------
    s.timers.anim_phase = static_cast<uint16_t>(s.timers.anim_phase + 0x20);
    if (s.timers.anim_phase == 0x80)
        s.timers.anim_phase = 0;

    // M5: the object subsystems of sub_127e7 (sub_1aeaa, sub_1929b, sub_1912f,
    // etc.) are called here, before selecting and drawing the player sprite.
    objects::update_in_player_frame(s);

    // sub_127e7 loc_12cce/loc_12cee: while ds:0x03A1 != 0 — return before
    // drawing the sprite and the death block (the player is "dead", the
    // animation runs in sub_1f664 loc_200eb).
    if (s.death_anim)
        return;

    // --- 5. Player sprite and animation (loc_12d09 ..) -------------------------

    // loc_12d09: walking.
    if (p.climbing && !k.fire && !p.jump_timer && !p.hit) {
        if (p.dir != 0)
            draw_frame(static_cast<uint16_t>(0x20 + p.anim));
        else
            draw_frame(static_cast<uint16_t>(0x1c + p.anim));

        // loc_12d6a: footstep sound (exactly one of the left/right keys).
        const bool exactly_one = (k.left && !k.right) || (!k.left && k.right);
        if (exactly_one && (s.timers.anim_phase == 0x20 || s.timers.anim_phase == 0x60))
            sound(0x1B);
    }

    // loc_12d9c: movement + fire.
    if (p.climbing && k.fire && !p.jump_timer && !p.hit)
        draw_frame(p.dir != 0 ? 0x25 : 0x24);

    // loc_12de7: frame when firing in place.
    if (k.fire && !k.left && !k.right && !p.climbing && !p.jump_timer && !p.hit)
        p.anim = 3;

    // loc_12e16: idle frame.
    if (!p.effect && !k.left && !k.right && !k.fire && !p.climbing && !p.jump_timer && !p.hit)
        p.anim = (p.dir != 0) ? uint8_t(0x09) : uint8_t(0x0c);

    // loc_12e5a: idle/standing frame on the ground (dir + anim = 0x0C/0x0D).
    {
        bool draw_idle = false;
        if (p.in_air)
            draw_idle = !collision::air_below(s, x_world(), Y);
        else if (p.on_ground)
            draw_idle = true;
        else
            draw_idle = !collision::air_below(s, x_world(), Y);

        if (draw_idle && !p.effect && !p.climbing && !p.jump_timer && !p.hit)
            draw_frame(static_cast<uint16_t>(p.dir + p.anim));
    }

    // loc_12ea9: frame in the air, chosen by the facing (dir: 0 = left,
    // 4 = right) and by the phase: the ascent (in_air == 0) uses 8 (left) /
    // 9 (dir + 5 = right), the fall (in_air == 1) uses 10 (left) /
    // 11 (dir + 7 = right). The boots do not change these frames.
    if (!p.on_ground) {
        if (collision::air_below(s, x_world(), Y) && !p.effect && !p.climbing
            && !p.jump_timer && !p.hit) {
            if (!p.in_air)
                draw_frame(p.dir != 0 ? static_cast<uint16_t>(p.dir + 5)
                                      : static_cast<uint16_t>(p.dir + 8));
            else
                draw_frame(p.dir != 0 ? static_cast<uint16_t>(p.dir + 7)
                                      : static_cast<uint16_t>(p.dir + 0x0a));
        }
    }

    // loc_12f61: air-ascent timer (d576): Y -= 0x10 per frame.
    if (p.jump_timer && !p.hit) {
        p.jump_timer = static_cast<uint8_t>(p.jump_timer - 1);
        Y = static_cast<uint16_t>(Y - 0x10);
        const uint16_t frame = (p.dir != 0)
                                   ? static_cast<uint16_t>(0x2b - p.jump_timer)
                                   : static_cast<uint16_t>(0x28 - p.jump_timer);
        draw_frame(frame);
        if (!p.jump_timer)
            p.grounded = 1;
    }

    // loc_12fc1: the somersault (flip) frames of the jump boots — 7 frames,
    // 2 ticks each: the left flip 0x0E..0x14 (effect 1), the right flip
    // 0x15..0x1B (effect 2). The original draws them after the air frame, in
    // the same order as here (the later draw wins).
    if (p.effect && !p.climbing && !p.jump_timer && !p.hit) {
        if (p.effect == 1 && p.effect_timer <= 0x0d)
            draw_frame(static_cast<uint16_t>(0x0e + (p.effect_timer >> 1)));
        else if (p.effect == 2 && p.effect_timer <= 0x0d)
            draw_frame(static_cast<uint16_t>(0x15 + (p.effect_timer >> 1)));
    }

    // loc_13189: fire (spawn a shot sub_12244 — M6) and the movement frame.
    if (k.fire && !p.fire_held && !p.hit) {
        if (!s.shoot_lock) {
            const uint16_t wx = x_world();
            const uint16_t wy = static_cast<uint16_t>(
                ((s16(static_cast<uint16_t>(Y - 0x1d)) >> 4) << 7) + int(s.camera.y));
            hooks::spawn_bullet(s, wx, wy, p.dir);
        }
        if (p.climbing)
            p.anim = (p.dir != 0) ? uint8_t(5) : uint8_t(8);
    }

    // loc_131e4: fire debounce (ds:0x9D98).
    p.fire_held = k.fire ? 1 : 0;

    // loc_131f7: death (a hit when the invincibility timer has expired).
    if (p.hit && !p.blink_timer) {
        s.death_timer = 0;
        // loc_13201: if (ds16[0x03A1] != 0) — do not spend health (death is
        // running); otherwise 4ED4-- and sub_1137e (redraw the indicators).
        // Without this check a hit at 0 would have zeroed 4ED4 to 0xFFFF.
        if (!s.death_anim) {
            s.timers.hud_counter = static_cast<uint16_t>(s.timers.hud_counter - 1);
            hooks::hud_on_death(s);
        }
        sound(0x0F);
        p.hit = 0;
        p.blink_timer = 0x15;
        p.jump_frame = 0;
        p.on_ground = 0;
        p.climbing = 0;
        p.in_air = 1;
        p.effect = 0;
        p.effect_timer = 0;
        draw_frame(p.dir != 0 ? 0x2d : 0x2c);
    }
}

} // namespace duke::game::player
