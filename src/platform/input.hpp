#pragma once
// ============================================================================
// input.hpp - input: SDL events -> sampled action state.
//
// M3: SDL events only update the array of pressed PC scan codes (analog of
// INT 09h/sub_11f64: ds:0xA0FA, key flags). Once per game frame,
// Input::sample() builds a world::InputState from the KEYS.DNx/default
// layout (loaders::Controls): left/right/up/down/fire/jump + ','/'.' (speed).
// M8: take_pending_make() - "one make per frame" for the menu (sub_10cee
// polls ds:0xA0FA in the sync() loop; in the remake the make is latched on
// KEY_DOWN and consumed once, even if the break arrived earlier).
// M13 (gamepad): the pad is a separate channel - gamepad() is the held state
// (OR-ed into the action flags in sample()), take_gamepad() gives the press
// edges of the eight buttons once (the analog of take_pending_make()).
// ============================================================================

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>

#include "loaders/config_loader.hpp"
#include "platform/gamepad.hpp"
#include "world/state.hpp"

namespace duke::platform {

// SDL scancode -> PC scancode set 1 (0 if the key is not mapped).
uint8_t pc_scancode_from_sdl(SDL_Scancode scancode);

class Input {
public:
    Input() = default;

    // Action layout (PC set 1 scan codes from KEYS.DNx or defaults).
    void set_controls(const loaders::Controls& controls);

    // Handle an SDL event (called from SdlApp for each event).
    void handle_event(const SDL_Event& e);

    // Sample the input state for a frame.
    world::InputState sample() const;

    uint8_t last_scancode() const { return last_scancode_; }
    bool quit_requested() const { return quit_; }

    // M8: take the last unprocessed make scan code (0 = none).
    // Analog of polling ds:0xA0FA in the menu sync() loop: the make is
    // latched on KEY_DOWN, break does not clear it until it is consumed.
    uint8_t take_pending_make();

    // Intro: whether a break occurred after the last make (bit 7, ds:0xA0FA
    // & 0x80 in the original; sub_20685 loc_20711/loc_2073b wait for the
    // key release after a palette fade). Not cleared by reading: a new make
    // overrides the wait, like overwriting ds:0xA0FA in the original.
    bool pending_break() const { return pending_break_; }

    // M13: the held state of the gamepad buttons and of the left stick
    // (the stick duplicates the D-pad directions).
    GamepadState gamepad() const;

    // M13: the gamepad press edges accumulated since the previous call
    // (the analog of take_pending_make() for the pad). The release of A also
    // sets pending_break() for the intro.
    GamepadState take_gamepad();

private:
    // M13: the left stick -> the dpad directions (a threshold, the press edge
    // is latched into pending_gamepad_ as a button press).
    void update_stick_directions();

    std::array<uint8_t, size_t(loaders::kControlActionCount)> scan_{};
    std::array<bool, 256> keys_{}; // PC set 1: true = key pressed (make)
    bool quit_ = false;
    uint8_t last_scancode_ = 0;
    uint8_t pending_make_ = 0; // M8: unprocessed make (0 = none)
    bool pending_break_ = false; // intro: break occurred after the last make
    GamepadState gamepad_{};        // M13: held state of the buttons
    GamepadState stick_{};          // M13: held state of the left stick
    GamepadState pending_gamepad_{}; // M13: press edges not yet consumed
    int16_t stick_x_ = 0;            // M13: the left stick X (-32768..32767)
    int16_t stick_y_ = 0;            // M13: the left stick Y (-32768..32767)
};

} // namespace duke::platform
