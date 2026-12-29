#pragma once
// ============================================================================
// finale.hpp - the finale scene of the episode (sub_1f2b7).
//
// Called from sub_1f664 loc_204da when ds:0xC293 != 0 (the episode is
// completed):
//   sub_114f5(0x0001, 0x86a0)  +100000 to the score (does
//                             Game::enter_finale);
//   sub_20a89/sub_20916        the palette fades (fade out/in);
//   sub_23fa1                  the splash END.DN1 (ScreenImageId::End);
//   three loops sub_10424/sub_1f29e - the animation of the OBJECT2 sprites
//                              over the splash (0x5820/0x58C0/
//                              0x5960..0x5BE0);
//   sub_23cef/sub_23e48        the screens badguy.dnx / duke.dnx;
//   sub_24c14/24c74/24cd5/24d24 - the lines of Dr. Proton and Duke (the
//                              window sub_2466c, the lines sub_24096, the
//                              hint sub_23150);
//   sub_24d85                  the branch ds:0xB9DC == 0 ("I won it all");
//   sub_24e0b                  "TO BE CONTINUED" + Ordering information
//                              1/2;
//   sub_248c1                  the waiting for the release of the 'O'
//                              before the Ordering.
//
// The branch ds:0xB9DC != 0 (the boss Dr. Proton of the episode 1 is
// defeated) - the full scene with the splash END.DN1; the branch
// ds:0xB9DC == 0 - the waiting of 500 ticks, the duke.dnx, "I won it all"
// and the same finale sub_24e0b.
//
// The remake repeats the sequence by the frames (as the Menu/Intro): the
// fades - by the palette mask (16 steps, 4 per frame), the splash
// animation - by one sprite per frame (in the original sub_1f29e waits 10
// ticks ~= 0.07 s, which is close to the period of the game frame), the
// hints sub_23150 - by the animation and the waiting for the make scan
// code (or the joystick button). The long timers of the splash waiting
// (the counter in the original grows in the busy loop and depends on the
// CPU speed) are replaced by the frame thresholds.
// ============================================================================

#include <cstdint>

namespace duke::renderer {
class Renderer;
}

namespace duke::game {

class Finale {
public:
    // The logical stage of the scene (the screens and the dialogs in the
    // order of the original).
    enum class Stage : uint8_t {
        InitialFadeOut, // sub_20a89(0x0a): the game frame fades out
        Splash,         // sub_23fa1 (END.DN1) + the animation + the waiting
                        // for the key
        Badguy1,        // sub_23cef: badguy.dnx, the waiting for the
                        // release
        BadguyDialog1,  // sub_24c14: the line of Dr. Proton + the hint
        Duke1,          // sub_23e48: duke.dnx, the waiting for the release
        DukeDialog1,    // sub_24c74: the answer of Duke + the hint
        Badguy2,        // sub_23cef: badguy.dnx, the waiting for the
                        // release
        BadguyDialog2,  // sub_24cd5: the second line of Dr. Proton + the
                        // hint
        Duke2,          // sub_23e48: duke.dnx, the waiting for the release
        DukeDialog2,    // sub_24d24: the second answer of Duke + the hint
        ToBeContinued,  // sub_24e0b: "TO BE CONTINUED", fade in, the hint
        WaitKeyNotO,    // sub_248c1: wait for the release of the 'O'
                        // (0x18), the clearing
        Ordering1,      // sub_20bd4: Ordering information, the page 1 +
                        // the hint
        Ordering2,      // sub_20d71: Ordering information, the page 2 +
                        // the hints
        NoTilesWait,    // sub_1f2b7 loc_1f558: 500 ticks on the game frame
        NoTilesDuke,    // sub_23e48: duke.dnx (the branch without the boss)
        NoTilesDialog,  // sub_24d85: "I won it all" + the hint
        Done,           // the scene is finished -> end_session()
    };

    // The substate inside the stage.
    enum class Phase : uint8_t {
        Fade,             // the fade in is going (fade_ == 0 - finished)
        SplashAnim,       // the loops sub_10424/sub_1f29e
        Idle,             // the waiting for the key on the splash
        WaitTicks,        // 500 ticks (the branch without the boss)
        WaitRelease,      // the waiting for the release of the key
                          // (ds:0xA0FA & 0x80)
        Prompt,           // sub_23150: the animation of the hint and the
                          // waiting for the make
        WaitKeyNotO,      // sub_248c1
        Ordering2Prompt1, // the first hint after the Ordering 2
        Ordering2Prompt2, // the second hint (the original calls sub_23150
                          // twice)
        Done,
    };

    // Start the scene. with_tiles - ds:0xB9DC != 0 (the branch with the
    // splash END.DN1), cancel - ds:0xCC81 != 0 (skip the waiting for the
    // release of the key).
    void start(bool with_tiles, bool cancel);

    // Diagnostics/golden tests: go directly to the stage without the fade.
    void debug_set_stage(Stage s);

    // The frame of the scene.
    //   sc       - the make scan code of the frame (0 - no input);
    //   released - whether there was the release of the key after the last
    //              make;
    //   last_sc  - the last scan code (for the sub_248c1: != 0x18);
    //   button   - the joystick button is pressed (fire/jump).
    // Returns true when the scene is finished (Stage::Done).
    bool update(uint8_t sc, bool released, uint8_t last_sc, bool button);

    // Draw the current frame of the scene (except the stages, where the
    // background is the game frame).
    void draw(renderer::Renderer& r) const;

    // The mask of the extinguished indexes of the palette
    // (sub_20a89/sub_20916).
    uint16_t palette_mask() const;

    // true - the fade is going (fade out/fade in).
    bool fading() const { return switching_ || fade_ > 0; }

    // true - the background is the last game frame (the initial fade out
    // and the waiting of 500 ticks of the branch without the boss): it is
    // drawn by Game::draw_frame().
    bool under_game() const
    {
        return stage_ == Stage::InitialFadeOut || stage_ == Stage::NoTilesWait;
    }

    bool done() const { return stage_ == Stage::Done; }
    Stage stage() const { return stage_; }
    Phase phase() const { return phase_; }

    // The hint sub_23150: the frame (0..3 - the animation, 4 - after the
    // pressing; -1 - none) and the position in the logical pixels
    // (-1 - none).
    int prompt_frame() const;
    int prompt_x() const;
    int prompt_y() const;

    // The taken request of the sound sub_109b2 (0x2c in the sub_24e0b),
    // -1 - none.
    int take_sound_request();

    // Diagnostics: the number of the drawn sprites of the splash (0..107)
    // and whether the dialog sub_22d53 is visible.
    int sprite_steps() const { return sprite_steps_; }
    bool idle_dialog_visible() const { return idle_dialog_; }

private:
    void begin_fade_out(Stage after);
    void enter_after_fade_out();
    void on_fade_in_complete();
    void begin_dialog(Stage dialog);
    void reset_prompt();
    bool check_prompt(uint8_t sc, bool button);
    bool prompt_visible() const;

    Stage stage_ = Stage::Done;
    Stage after_fade_ = Stage::Splash;
    Phase phase_ = Phase::Done;

    bool with_tiles_ = true;
    bool cancel_ = false;

    bool switching_ = false; // the fade out is going -> the change of the
                             // screen
    int fade_ = 0;           // 0..16 (fade out) / 16..0 (fade in)

    int prompt_step_ = 0;
    bool prompt_pressed_ = false;

    int sprite_steps_ = 0;   // 0..107 the sprites of the splash animation
    int idle_counter_ = 0;   // the frames of the waiting on the splash
    bool idle_dialog_ = false; // the sub_22d53 is shown

    int wait_frames_ = 0;    // the waiting of 500 ticks (the branch without
                             // the boss)

    int sound_request_ = -1;
};

} // namespace duke::game
