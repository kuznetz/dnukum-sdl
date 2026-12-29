#pragma once
// ============================================================================
// objects.hpp - the dispatcher of the tables of the objects and the far
// handlers (M5).
//
// The original:
//   * sub_1cbb3 - the registration of the far handlers in the ds:0x514B
//     (the unique pairs offset:segment, the order of the registration = the
//     order of the traversal of the map in the sub_1cbf7);
//   * sub_1f664 - after the post-logic it calls all the registered far
//     handlers in the order of the registration (up to 25 on the level 1);
//   * the updater subsystems of the tables: sub_13403 (the effects A),
//     sub_13c15 (the multi-sprites), sub_138bc (the events of the player),
//     sub_13821 (the effects C), sub_13a39 (the effects B);
//   * sub_127e7 (the end) - the object subsystems before the sprite of the
//     player: sub_1929b (the static), sub_1912f (the horizontal) and others.
//
// In M5 the first handlers are implemented: the static/animated objects,
// the falling, the multi-sprites and the effects (the others - the stubs
// until M6).
// ============================================================================

#include <cstdint>

#include "world/state.hpp"

namespace duke::renderer {
class Renderer;
}

namespace duke::game::objects {

// sub_1cbb3: add the far handler (the offset in the code 1097), if it is
// not there yet.
void register_handler(world::WorldState& s, uint16_t offset);

// The number of the registered far handlers (ds:0x554D / the table 0x514B).
uint16_t handler_count(const world::WorldState& s);
uint16_t handler_at(const world::WorldState& s, uint16_t i);

// sub_127e7 (the end): the object subsystems, drawn before the player.
void update_in_player_frame(world::WorldState& s);

// sub_1f664: the post-logic (the effects/multi-sprites) + the call of the
// far handlers.
void update_post_logic(world::WorldState& s);

// The auxiliary subsystems (they are also called from the handlers/hooks
// M5/M6).
void update_effects_a(world::WorldState& s);     // sub_13403
void update_effects_c(world::WorldState& s);     // sub_13821
void update_player_events(world::WorldState& s); // sub_138bc
void update_effects_b(world::WorldState& s);     // sub_13a39
void update_multisprites(world::WorldState& s);  // sub_13c15
void update_static_objects(world::WorldState& s);// sub_1929b
void update_horizontal(world::WorldState& s);    // sub_1912f

// --- M6: the subsystems and the handlers (objects_m6.cpp /
// objects_far_m6.cpp) -----
// The names of the objects - the TileObjectCode (data/object_codes.hpp).
void update_1aeaa(world::WorldState& s); // the shooting enemy: Trigger_RobohandSlot (sub_127e7)
void update_16c02(world::WorldState& s); // the lift/exit: Point_LevelExit (sub_127e7)
void update_1bb6d(world::WorldState& s); // the secret: Trigger_InfoMonitor (sub_127e7)
void update_1c3a9(world::WorldState& s); // the indicator: Decor_ProtonScreen (sub_127e7)
void update_141f2(world::WorldState& s); // ds:0xA8DA: Mech_Elevator (sub_127e7)
void update_1ad57(world::WorldState& s); // the door: Trigger_AccessCardSlot (sub_127e7)
void update_1c749(world::WorldState& s); // ds:0xD157: Lock_* (sub_127e7)
void update_loose(world::WorldState& s);      // sub_13549 - the free objects ds:0xB63C
void update_tile_wobble(world::WorldState& s); // sub_1746d - Decor_WaterShimmer ds:0x70DB
// sub_1c50f (the icons of the sizes ds:0x554F..0x5552) is drawn every
// frame in the hud::draw_hud (game/hud.cpp, M7).

// The far handlers of the objects (the level 1; the others - as they are
// ported).
void update_140df(world::WorldState& s); // Box_Empty
void update_14d6a(world::WorldState& s); // Hazard_FlamethrowerRight
void update_14fa8(world::WorldState& s); // Hazard_FlamethrowerLeft
void update_151e4(world::WorldState& s); // Enemy_FlyingTechbot
void update_15901(world::WorldState& s); // Enemy_FootTechbot
void update_15e51(world::WorldState& s); // Enemy_TankTechbot
void update_160ad(world::WorldState& s); // Box_Robohand
void update_166df(world::WorldState& s); // Box_RaygunUpgrade
void update_16db5(world::WorldState& s); // Box_Dynamite
void update_172b7(world::WorldState& s); // Enemy_SnakeTechbot
void update_174f2(world::WorldState& s); // Box_Soda / Item_Soda
void update_177e1(world::WorldState& s); // Enemy_WallcrawlerRight/Left
void update_17ad3(world::WorldState& s); // Box_Turkey / Item_Turkey
void update_17d43(world::WorldState& s); // Mech_FragileBridge
void update_17e32(world::WorldState& s); // Hazard_ForceFieldHoriz
void update_17fb7(world::WorldState& s); // Hazard_FanLeft / FanRight
void update_181bb(world::WorldState& s); // Box_Football / Item_Football
void update_1866a(world::WorldState& s); // Hazard_ForceFieldVert
void update_1930e(world::WorldState& s); // Box_NuclearMolecule
void update_19831(world::WorldState& s); // Hazard_BlueReactor
void update_1ab88(world::WorldState& s); // Enemy_RedBallBouncing
void update_1b0cc(world::WorldState& s); // Box_LetterD/U/K/E
void update_1c63b(world::WorldState& s); // Key_Red/Green/Blue/Purple
void update_1ca37(world::WorldState& s); // Door_Red/Green/Blue/Purple
void update_1cb22(world::WorldState& s); // Hazard_SpikesUp / SpikesDown

// --- M12: the far handlers of the other levels (objects_far_m12.cpp) ------
void update_1462c(world::WorldState& s); // Box_JumpingBoots
void update_14776(world::WorldState& s); // Mech_Rocket
void update_14c28(world::WorldState& s); // Box_GrapplingHook
void update_161f7(world::WorldState& s); // Box_AccessCard
void update_1647b(world::WorldState& s); // Enemy_FireWheel
void update_189d9(world::WorldState& s); // Enemy_Helicopter
void update_1a008(world::WorldState& s); // Hazard_PopupSpikes
void update_1a9a2(world::WorldState& s); // Point_TeleporterA
void update_1aa95(world::WorldState& s); // Point_TeleporterB
void update_1ac7a(world::WorldState& s); // Hazard_RedBallStatic
void update_1b064(world::WorldState& s); // Mech_ExtendableBridge
void update_1b432(world::WorldState& s); // Enemy_KillerRabbitoid
void update_1b904(world::WorldState& s); // Enemy_FireMonster
void update_1bf05(world::WorldState& s); // Boss_DrProtonEp1 / Ep3

// The spawn helpers of the tables (sub_133b0/13340/134f6/137d4/13957/13abc).
void spawn_effect_a(world::WorldState& s, uint16_t x, uint16_t y, uint16_t extra);
void spawn_player_event(world::WorldState& s, uint16_t x, uint16_t y);
void spawn_loose(world::WorldState& s, uint16_t x, uint16_t y, uint16_t extra);
void spawn_effect_c(world::WorldState& s, uint16_t x, uint16_t y);
void spawn_effect_b(world::WorldState& s, uint16_t x, uint16_t y);
void spawn_multisprite(world::WorldState& s, uint16_t x, uint16_t y); // sub_13abc

// The check of the two tiles under/at the point of the object (sub_14084).
bool two_tiles_solid(const world::WorldState& s, uint16_t x, uint16_t y);

// The rendering of the queues of the commands of the objects
// (pre_player / post_player) separately: the order of the layers of the
// original - the background -> pre_player -> the player -> post_player ->
// the HUD.
void draw_pre_commands(renderer::Renderer& r, const world::WorldState& s);
void draw_post_commands(renderer::Renderer& r, const world::WorldState& s);
void draw_commands(renderer::Renderer& r, const world::WorldState& s);

// The utility for the tests/dumps: the serialized snapshot of the tables
// of the entities.
void dump_tables(const world::WorldState& s, const char* path);

} // namespace duke::game::objects
