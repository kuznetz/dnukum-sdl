#pragma once
// ============================================================================
// hooks.hpp - the call points of the subsystems (M6 - the effects/
// projectiles, M7 - the score/HUD).
//
// The stubs for the effects/projectiles/score, which the original calls from
// the player physics (sub_127e7) and the collisions (sub_13fee):
//   land_effect  - sub_13340 (the landing effect, the table ds:0xC8EB) -
//                  M6;
//   break_effect - sub_137d4 (the tile destruction effect, ds:0xD1CF) -
//                  M6;
//   spawn_bullet - sub_12244 (the shot of the player, ds:0xCB6D) - M6;
//   add_score    - sub_114f5 (the score ds:0x68F8:0x68FA; the HUD -
//                  hud::draw_hud) - M7;
//   hud_on_death - sub_1137e (the indicators ds:0x4ED4; the HUD is drawn
//                  every frame) - M7.
// ============================================================================

#include <cstdint>

namespace duke::world {
struct WorldState;
}

namespace duke::game::hooks {

void land_effect(world::WorldState& s, uint16_t world_x, uint16_t world_y);
void break_effect(world::WorldState& s, uint16_t world_x, uint16_t world_y);
void spawn_bullet(world::WorldState& s, uint16_t world_x, uint16_t world_y, uint8_t dir);
void add_score(world::WorldState& s, uint32_t amount);
void hud_on_death(world::WorldState& s);

} // namespace duke::game::hooks
