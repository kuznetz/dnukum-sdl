#include "game/hooks.hpp"

#include "game/objects.hpp"
#include "game/projectiles.hpp"
#include "world/state.hpp"

namespace duke::game::hooks {

// The call points of the subsystems, moved to the M6/M7. The score and the
// HUD (M7) are stored in the WorldState (score/ds:0x68F8:0x68FA,
// hud_counter/ds:0x4ED4) and drawn every frame in the hud::draw_hud, so the
// event hooks only change the state.

void land_effect(world::WorldState& s, uint16_t world_x, uint16_t world_y)
{
    // sub_13340 - the spawn of the record in the player's event table
    // ds:0xC8EB (M5).
    objects::spawn_player_event(s, world_x, world_y);
}

void break_effect(world::WorldState& s, uint16_t world_x, uint16_t world_y)
{
    // sub_137d4 - the spawn of the effect C (ds:0xD1CF) (M5).
    objects::spawn_effect_c(s, world_x, world_y);
}

void spawn_bullet(world::WorldState& s, uint16_t world_x, uint16_t world_y, uint8_t dir)
{
    // sub_12244 - the shot of the player (the table ds:0xCB6D, the count
    // ds:0xC295).
    projectiles::spawn_player_shot(s, world_x, world_y, dir);
}

void add_score(world::WorldState& s, uint32_t amount)
{
    // sub_114f5: the 32-bit score ds:0x68F8 (lo) : ds:0x68FA (hi).
    // In the original the function immediately redraws the score field
    // (sub_23069); in the remake the score is drawn every frame from the
    // state (hud::draw_hud, M7).
    s.score = static_cast<uint32_t>(s.score + amount);
}

void hud_on_death(world::WorldState& s)
{
    // sub_1137e: in the original - the immediate redrawing of the
    // indicators ds:0x4ED4 (it is called after the increment sub_1143c
    // and the decrement in the sub_127e7).
    // In the remake the HUD is assembled anew every frame (hud::draw_hud,
    // M7), so the separate redrawing by the event is not required.
    //
    // But the side effect of the sub_1137e is preserved: at the end of the
    // function it does ds16[0x03A1] = 0 (the reset of the death animation
    // counter). Through this hook go all the calls of the sub_1137e (the
    // death, the picking up of the health sub_1143c, the start of the
    // session), so we reset the death_anim here.
    s.death_anim = 0;
}

} // namespace duke::game::hooks
