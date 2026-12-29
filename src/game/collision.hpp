#pragma once
// ============================================================================
// collision.hpp - the tile solidity and the player collisions (M4).
//
// The port of the original helpers:
//   sub_11dae - "the air below" (no support) - the fall/land condition;
//   sub_11bb7 - whether a step to the left is possible (the wall/ceiling by
//               the columns);
//   sub_11c3e - whether a step to the right is possible;
//   sub_11cc2 - whether the space above the head is free + the special tiles
//               (the side effects: ds:0x0439, ds:0x0644, anim, the sound
//               0x26/0x1B);
//   sub_13e83 / sub_13ec8 / sub_13f5e / sub_13fab / sub_13fee - the hits of
//               the objects/projectiles on the player, the breakable tiles
//               (used by the M5 objects and the M6 projectiles).
//
// The cell addressing is as in the original memory: the linear index
//   cam_y + (y >> 4) * 128 + col,
// where cam_y = ds:0x009F (in the 0x80/tile units = 128 cells per row).
// The read outside the map is 0 (the empty cell).
// ============================================================================

#include <cstdint>

#include "world/state.hpp"

namespace duke::game::collision {

// The map cell by the linear index (row*128 + col, as in the original).
uint16_t cell(const world::WorldState& s, int index);

// Whether the tile is solid (the original: the value > 0x17FF).
inline bool is_solid(uint16_t v) { return v > 0x17FF; }

// --- the player collisions (x_world = screen_x + camera.x, X units) --------

// sub_11dae: true if the AIR is below the player (no solid support).
// With jump_timer != 0 always false (in the original the d576 check at the
// beginning).
bool air_below(const world::WorldState& s, uint16_t x_world, uint16_t screen_y);

// sub_11bb7: true if the player can move to the left (no solid tiles).
bool can_move_left(const world::WorldState& s, uint16_t x_world, uint16_t screen_y);

// sub_11c3e: true if the player can move to the right.
bool can_move_right(const world::WorldState& s, uint16_t x_world, uint16_t screen_y);

// sub_11cc2: true if the space above the head has the ordinary free cells
// (< 0x1800). There are the side effects (as in the original): it resets/
// sets ds:0x0439, ds:0x0644, ds:0x043b and writes the sounds 0x26 / 0x1B
// into the state.sounds queue.
bool up_free(world::WorldState& s, uint16_t x_world, uint16_t screen_y);

// --- the objects/projectiles interaction with the player (M5/M6) -----------

// sub_13e83: the object (obj_x in X units, obj_y in Y units) in the player's
// hitbox (|dx| < 2, the vertical 0x10 < dy < 0x180).
bool object_hits_player(const world::WorldState& s, uint16_t obj_x, uint16_t obj_y);

// sub_13ec8: the projectile from the player's shot table (ds:0xCB6D, count
// ds:0xC295) hit the object (obj_x, obj_y): 1/2 - the hit type, 0 - no.
// The side effect as in the original: the hit shot is deactivated.
int player_shot_hits(world::WorldState& s, uint16_t obj_x, uint16_t obj_y);

// sub_13f5e: the player in the X range [a, b) and by the vertical.
bool player_in_x_range(const world::WorldState& s, uint16_t a, uint16_t b, uint16_t y);

// sub_13fab: the player exactly at the X point and in the vertical range.
bool player_at_x(const world::WorldState& s, uint16_t x, uint16_t y);

// sub_13fee: the breakable tile at the object's point (x, y); with
// ds:0x530F (!) and the tile 0x1800 it converts it to 0x17E0, spawns the
// effect and the sound 0x2A. Returns true if the cell has the solid tile
// (after the possible destruction).
bool hit_breakable(world::WorldState& s, uint16_t x, uint16_t y);

} // namespace duke::game::collision
