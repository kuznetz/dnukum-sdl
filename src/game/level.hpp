#pragma once
// ============================================================================
// level.hpp - the loading of the level and the drawing of the background
// (M2).
//
// M2: the worldal1 and the background sets (drop*.dn1) are loaded, the
// camera/player are set by the cell 0x3032 (sub_1cbf7); the background is
// drawn by the camera by the analog of sub_11e1f (14x10 tiles from the A400
// bank, the animation ds:0x0437, the background drop0/drop3).
// ============================================================================

#include <array>
#include <string>

#include "loaders/resource_dir.hpp"
#include "renderer/renderer.hpp"
#include "world/state.hpp"

namespace duke::game {

// Loads the map of the level number (1..12) and the two background sets
// (drop*) in the IgnoreMask mode; fills state.level/camera/player. Returns
// false if the map has no start cell 0x3032 (the camera stays in (0,0)).
// reload_demos - reread the USERDEMO/MY_DEMO (sub_1e97d ->
// sub_1e7e1/sub_1e859); at the transition of the level the demo buffers are
// not reloaded (sub_1ed50 does not touch them).
// M12: stage - the stage ds:0x02FA for the choice of the pair of the
// backgrounds (sub_1ed50 indexes the table ds:0x0B47 exactly by the stage);
// -1 - take the number-1 (the direct loading).
// reload_backdrops=false - do not reread the backgrounds (the odd
// stage-hallway).
bool load_level(const loaders::ResourceDir& res, int number,
                world::WorldState& state,
                std::array<loaders::SpriteSet, 2>& backdrops,
                bool reload_demos = true, int stage = -1,
                bool reload_backdrops = true);

// M10/M12: the background sets of the pair of the stages
// (drop[stage&~1], drop[stage|1], IgnoreMask) - they are used at the
// restoration of the save (sub_1efc5/sub_22a7d), when the spawn of the
// level is not performed anew.
bool load_level_backdrops(const loaders::ResourceDir& res, int stage,
                          std::array<loaders::SpriteSet, 2>& backdrops);

// M11: the table ds:0x03A4 - the number of the stage (ds:0x02FA) -> the
// number of the level 1..12 (worldal1..worldalc). 0..20: 1,2,3,2,4,2,5,2,
// 6,2,7,2,8,2,9,2,10,2,11,2,12 (the odd stages - the common hallway
// worldal2). The stage 0x14 (the demo B) -> 12.
// Outside 0..20 - 0 (there is no level).
int level_number_for_stage(int stage);

// Diagnostics (--level, the auto start of the level): the inverse mapping of
// the number of the level 1..12 -> the stage ds:0x02FA: 1 -> 0, 2 (the
// common hallway worldal2) -> 1, 3..12 -> 2*(level-2) (the even stages
// 2..20). Outside 1..12 - -1.
int stage_for_level(int level);

// M12: the loading of the stage (ds:0x02FA): the level =
// level_number_for_stage(stage), the backgrounds - only on the even stage
// (sub_1ed50: the odd hallway does not load them).
bool load_stage(const loaders::ResourceDir& res, int stage,
                world::WorldState& state,
                std::array<loaders::SpriteSet, 2>& backdrops,
                bool reload_demos = true);

// M9/M12: the transition to the next stage (sub_1f664 loc_1fd28 ->
// sub_1ed50): stage++ (ds:0x02FA), the loading of the level by the table
// ds:0x03A4, the saving of the score (ds:0x68F8:0x68FA) and the lives
// (ds:0x4ED4). Returns false if the stage is already the last
// (kFinalStage = 0x14, the world worldalc is completed).
bool load_next_level(const loaders::ResourceDir& res,
                     world::WorldState& state,
                     std::array<loaders::SpriteSet, 2>& backdrops);

// The drawing of the background of the view by the current camera (the
// analog of sub_11e1f).
void draw_background(renderer::Renderer& renderer, const world::WorldState& state);

} // namespace duke::game
