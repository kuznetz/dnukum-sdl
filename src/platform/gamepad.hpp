#pragma once
// ============================================================================
// gamepad.hpp - the eight gamepad inputs the remake uses (SDL3 Gamepad API).
//
// Only these are read: DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT, A (SOUTH),
// B (EAST), X (WEST), START, SELECT (BACK). Triggers, sticks, shoulders,
// Y/GUIDE are not used.
//
// The gamepad is a separate input channel: it is never turned into keyboard
// scan codes. The UI reads the press edges (Input::take_gamepad), the game
// reads the held state OR-ed into the action flags (Input::sample).
// ============================================================================

namespace duke::platform {

// The state of the eight gamepad buttons.
struct GamepadState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool a = false;
    bool b = false;
    bool x = false;
    bool start = false;
    bool select = false;

    // Any of the buttons (analog of "any key" on the keyboard).
    bool any() const
    {
        return up || down || left || right || a || b || x || start || select;
    }
};

} // namespace duke::platform
