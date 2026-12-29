#pragma once
// ============================================================================
// intro.hpp - the new-game intro after the "Start a new game" (sub_20685
// loc_206d9).
//
// The correspondence to the original (loc_206d9):
//   sub_20a89(0x14)  the fade to the black (the fade out of the menu)
//   sub_23cef        the screen badguy.dnx (the 4 planes of the EGA) ->
//                    ScreenImageId::BadGuy
//   sub_20916(0x14)  the fade from the black (the fade in)
//   loc_20711        the waiting for the RELEASE of the key
//                    (ds:0xA0FA & 0x80) - it extinguishes the key, by
//                    which the menu item was chosen
//   sub_244b7        the window sub_2466c(rows=2, top_row=9, page=0) at
//                    x=0, the 4 lines sub_24096 (col 1, rows 0x13..0x16) -
//                    the line of Dr. Proton, the hint sub_23150(0x16, 0x18)
//   sub_20a89(0x14)  the fade to the black
//   sub_23e48        the screen duke.dnx -> ScreenImageId::Duke
//   sub_20916(0x14)  the fade from the black
//   loc_2073b        the waiting for the release of the key
//   sub_24518        the window sub_2466c(2, 9, 0x0a) at x=80, the 4 lines
//                    (col 0x0b, x=88) - the answer of Duke, the hint
//                    sub_23150(0x16, 0x22)
//   sub_208e9(0x14)  the fade of all the 16 registers of the palette to the
//                    color 0x17
//   sub_109b2(0x1a)  the sound/music of the start of the game
//                    (Game::enter_playing)
//
// The remake repeats the same steps: the fades - by the palette mask
// (sub_20a89 / sub_20916, 16 steps, 4 per frame), the window and the hint -
// as in the other dialogs (screens::draw_window/draw_prompt), the final
// fade sub_208e9 - the filling of the frame by the color of the register 15
// (EGA 0x17).
// ============================================================================

#include <cstddef>
#include <cstdint>

#include "data/menu_texts.hpp"

namespace duke::renderer {
class Renderer;
}

namespace duke::game {

class Intro {
public:
    // The stage of the intro.
    enum class Stage : uint8_t {
        BadguyImage = 0, // sub_23cef: badguy.dnx, we wait for the release
                         // of the key
        BadguyDialog,    // sub_244b7: the window + the 4 lines + the hint
        DukeImage,       // sub_23e48: duke.dnx, we wait for the release of
                         // the key
        DukeDialog,      // sub_24518: the window + the lines + the hint
        Flash,           // sub_208e9: the fade of the palette to the color
                         // 0x17
        Done,            // the intro is finished - it is possible to start
                         // the game
    };

    // Start the intro: the fade out of the menu -> badguy.dnx -> the fade
    // in (sub_20a89 -> sub_23cef -> sub_20916).
    void reset();

    // true - the initial fade out of the screen of the MENU is going
    // (sub_20a89 before the sub_23cef): at this time the frame of the menu
    // is extinguished, not the picture of the intro; after the transition
    // (stage = BadguyImage, the fade in) it is reset.
    bool menu_fading_out() const { return menu_fading_; }

    // Diagnostics/golden tests: go directly to the stage without the fade.
    void debug_set_stage(Stage s);

    // The frame of the intro.
    //   sc       - the make scan code of the frame (0 - no input), the
    //              ds:0xA0FA of the original;
    //   released - whether there was the fixing of the release of the key
    //              after the last make (ds:0xA0FA & 0x80,
    //              Input::pending_break());
    //   pad_key  - a gamepad button was pressed in this frame (M13: an
    //              independent channel, the pad is not turned into scan codes).
    // Returns true when the intro is finished (the stage Done).
    bool update(uint8_t sc, bool released, bool pad_key = false);

    // Draw the current frame of the intro (the logical coordinates 320x200).
    void draw(renderer::Renderer& r) const;

    // The mask of the extinguished indexes of the palette
    // (sub_20a89 / sub_20916): the bit i = 1 - the color of the palette i
    // is black; 0 - without the fade.
    uint16_t palette_mask() const;

    // true - the fade is going (the input in the original at this time is
    // not read).
    bool fading() const { return switching_ || fade_ > 0; }

    Stage stage() const { return stage_; }

    // The hint sub_23150: the frame (0..3 - the animation, 4 - after the
    // pressing; -1 - there is no hint) and the position in the logical
    // pixels (-1 - none).
    int prompt_frame() const;
    int prompt_x() const;
    int prompt_y() const;

private:
    void reset_prompt();
    void draw_dialog(renderer::Renderer& r, int page,
                     const data::MenuTextLine* lines, size_t n,
                     int prompt_col) const;

    Stage stage_ = Stage::BadguyImage;
    Stage pending_ = Stage::BadguyImage; // the stage after the fade out
    bool switching_ = false;             // the fade out is going -> the
                                         // change of the stage
    bool menu_fading_ = false;           // the initial fade out of the
                                         // screen of the menu
    int fade_ = 0;                       // 0..16 (fade out) / 16..0 (fade in)
    int prompt_step_ = 0;                // the counter of the animation
                                         // sub_23150
    bool prompt_pressed_ = false;        // the key is pressed -> the frame 4
    int flash_ = 0;                      // sub_208e9: the step of the fade
                                         // 0..16
};

} // namespace duke::game
