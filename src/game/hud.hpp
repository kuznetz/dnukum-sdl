#pragma once
// ============================================================================
// hud.hpp - the HUD of the Playing: the border, the panel (M2) and the
// dynamic elements (M7).
//
// Repeats the blit sequences of the original from the A400 (the border
// tiles 0x3000..):
//   * draw_hud_border - sub_23282 (drawn every frame over the background);
//   * draw_hud_panel  - the additional static blits sub_23399
//                       (the right panel/corners; in the original they
//                       remain in the video memory);
//   * draw_hud        - the dynamic content of the Playing (M7):
//       - sub_114f5: the score (32 bits ds:0x68F8:0x68FA) - the 8-digit
//                    field by the glyphs of the font1 ('0'..'9') at y=24,
//                    the right edge x=0x25;
//       - sub_1137e: the indicators (8 slots, ds:0x4ED4) Object1 No.12/
//                    No.11;
//       - sub_1144c: the weapon/ammo (ds:0xC295) Object0 No.43/No.8;
//       - sub_1c50f: the icons of the "sizes" (ds:0x554F..0x5552) Object;
//       - the blinking of the indicators at ds:0x4ED4 < 2 (sub_1f664,
//         loc_2008b).
// ============================================================================

#include "renderer/renderer.hpp"

namespace duke::world {
struct WorldState;
}

namespace duke::game {

void draw_hud_border(renderer::Renderer& renderer);
void draw_hud_panel(renderer::Renderer& renderer);

// The dynamic elements of the HUD (M7). blink_phase - the phase of the
// blinking of the indicators at ds:0x4ED4 < 2: true - the frame with the
// tiles 0x3540/0x3560 (the color C), false - with the 0x3480/0x34A0 (the
// color 1), as the alternation of the pages in the original.
void draw_hud(renderer::Renderer& renderer, const world::WorldState& state,
              bool blink_phase);

} // namespace duke::game
