#pragma once
// ============================================================================
// camera.hpp - the camera and visibility (M4).
//
// The original:
//   sub_1327f - the vertical scroll: BEFORE the player update; moves the
//               camera by a tile when the player is at the top/bottom view
//               border;
//   sub_127e7 (loc_12b13 / loc_12bd7) - the horizontal scroll after a step
//               left/right: screen_x stays around 0x0B..0x11, camera.x is
//               limited to 0..0xE6;
//   sub_13bde - the object in the frame (used by the M5 objects and the
//               player).
// ============================================================================

#include <cstdint>

#include "world/state.hpp"

namespace duke::game::camera {

// sub_1327f: the vertical following of the camera after the player (call it
// before the player update, as in sub_1f664).
void follow_vertical(world::WorldState& s);

// The horizontal scroll after the left-movement block (loc_12b13).
void scroll_after_left(world::WorldState& s);

// The horizontal scroll after the right-movement block (loc_12bd7).
void scroll_after_right(world::WorldState& s);

// sub_13bde: true if the point (world_x in X units, world_y in Y units) is
// visible in the frame. The original function returns al=1 for "outside the
// frame".
bool visible(const world::WorldState& s, uint16_t world_x, uint16_t world_y);

} // namespace duke::game::camera
