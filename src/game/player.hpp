#pragma once
// ============================================================================
// player.hpp — player: movement, jump, physics, animation (M4).
//
// Port of sub_127e7 (update_player) and sub_12165 (player sprite draw):
//   * update() — one player frame: falling/gravity, walking with collisions
//     (sub_11dae/11bb7/11c3e/11cc2), jump by the height table ds:0x0613,
//     effect/armor, death, horizontal camera scroll, background phase 0x0437
//     (sub_11e1f) and sprite frame selection;
//   * update() fills s.render.player_sprites (draw commands) and the
//     sound queue s.sounds;
//   * draw() — draws the quadrant commands (man0..man3) via
//     renderer::Renderer.
// Object/projectile updates (sub_1aeaa and others) — M5/M6, called between
// the player logic and sprite selection (the point in update() is marked).
// ============================================================================

#include "world/state.hpp"

namespace duke::renderer {
class Renderer;
}

namespace duke::game::player {

// sub_127e7: update the player for one frame (including background phase and sprite selection).
void update(world::WorldState& s);

// sub_12165: draw the selected player frames (commands in s.render).
void draw(renderer::Renderer& renderer, const world::WorldState& s);

} // namespace duke::game::player
