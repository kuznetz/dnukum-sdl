#pragma once
// ============================================================================
// spawn.hpp — level object spawn by map (M5).
//
// Port of sub_1cbf7 (init_level_objects, analyzed/logic/sub_1cbf7.md):
// row-by-row traversal of the 128x90 map, switch on codes 0x3000..0x3059:
//   * slot selection in the corresponding DGROUP table (data::kEntityTables);
//   * filling entry fields (state/x/y/param) by original offsets;
//   * side globals (coordinates of single objects, etc.);
//   * far-handler registration (sub_1cbb3 / ds:0x514B) in traversal order;
//   * map cell modification (as in the original: copy of a neighboring cell,
//     a tile constant, or nullptr).
//
// Important: the traversal is in-place on the map, so cell modifications
// affect subsequent iterations exactly as in the original.
// ============================================================================

#include "world/state.hpp"

namespace duke::game::spawn {

// Executes sub_1cbf7. Returns true if the start cell 0x3032 is found
// (then the camera/player are set from it).
bool spawn_level_objects(world::WorldState& s);

} // namespace duke::game::spawn
