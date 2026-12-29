#pragma once
// ============================================================================
// projectiles.hpp — player shots and enemy projectiles (M6).
//
// Original:
//   * sub_12244 — spawn a player shot (table ds:0xCB6D, count ds:0xC295,
//     8 bytes/entry: [0]=state (dir+1: 1/5), [2]=X, [4]=Y, [6]=flag);
//   * sub_122a3 — update player shots (flight ±2 units/frame, breaking
//     tiles via sub_13fee, drawing sprites 0x3C0/0x500 + counter 0x646);
//   * sub_124C1 — reset the projectile table ds:0x52DD (count ds:0x051C = 3);
//   * sub_124FA — spawn a projectile (type, X, Y; sound 0x0B if on screen);
//   * sub_12566 — update projectiles (flight ±1 unit/frame, collisions with
//     the player via sub_13E83, tiles via sub_13FEE, drawing 0x1860/0x19A0 +
//     counter 0x648).
// ============================================================================

#include <cstdint>

namespace duke::world {
struct WorldState;
}

namespace duke::game::projectiles {

// sub_124C1 — clear the projectile table (level init / sub_1ed50).
void reset_projectile_table(world::WorldState& s);

// sub_12244 — player shot: x_world in X units, y_world in Y units,
// dir = 0 (left) or 4 (right).
void spawn_player_shot(world::WorldState& s, uint16_t x_world, uint16_t y_world,
                       uint8_t dir);

// sub_122a3 — update player shots (post-frame logic).
void update_player_shots(world::WorldState& s);

// sub_124FA — spawn an enemy projectile.
void spawn_projectile(world::WorldState& s, uint16_t type, uint16_t x_world,
                      uint16_t y_world);

// sub_12566 — update projectiles (post-frame logic).
void update_projectiles(world::WorldState& s);

} // namespace duke::game::projectiles
