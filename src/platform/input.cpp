#include "platform/input.hpp"

namespace duke::platform {

uint8_t pc_scancode_from_sdl(SDL_Scancode sc)
{
    switch (sc) {
    // Control / special keys
    case SDL_SCANCODE_ESCAPE:   return 0x01;
    case SDL_SCANCODE_1:        return 0x02;
    case SDL_SCANCODE_2:        return 0x03;
    case SDL_SCANCODE_3:        return 0x04;
    case SDL_SCANCODE_4:        return 0x05;
    case SDL_SCANCODE_5:        return 0x06;
    case SDL_SCANCODE_6:        return 0x07;
    case SDL_SCANCODE_7:        return 0x08;
    case SDL_SCANCODE_8:        return 0x09;
    case SDL_SCANCODE_9:        return 0x0A;
    case SDL_SCANCODE_0:        return 0x0B;
    case SDL_SCANCODE_MINUS:    return 0x0C;
    case SDL_SCANCODE_EQUALS:   return 0x0D;
    case SDL_SCANCODE_BACKSPACE:return 0x0E;
    case SDL_SCANCODE_TAB:      return 0x0F;
    case SDL_SCANCODE_Q:        return 0x10;
    case SDL_SCANCODE_W:        return 0x11;
    case SDL_SCANCODE_E:        return 0x12;
    case SDL_SCANCODE_R:        return 0x13;
    case SDL_SCANCODE_T:        return 0x14;
    case SDL_SCANCODE_Y:        return 0x15;
    case SDL_SCANCODE_U:        return 0x16;
    case SDL_SCANCODE_I:        return 0x17;
    case SDL_SCANCODE_O:        return 0x18;
    case SDL_SCANCODE_P:        return 0x19;
    case SDL_SCANCODE_LEFTBRACKET:  return 0x1A;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1B;
    case SDL_SCANCODE_RETURN:   return 0x1C;
    case SDL_SCANCODE_KP_ENTER: return 0x1C;
    case SDL_SCANCODE_LCTRL:    return 0x1D;
    case SDL_SCANCODE_RCTRL:    return 0x1D;
    case SDL_SCANCODE_A:        return 0x1E;
    case SDL_SCANCODE_S:        return 0x1F;
    case SDL_SCANCODE_D:        return 0x20;
    case SDL_SCANCODE_F:        return 0x21;
    case SDL_SCANCODE_G:        return 0x22;
    case SDL_SCANCODE_H:        return 0x23;
    case SDL_SCANCODE_J:        return 0x24;
    case SDL_SCANCODE_K:        return 0x25;
    case SDL_SCANCODE_L:        return 0x26;
    case SDL_SCANCODE_SEMICOLON:return 0x27;
    case SDL_SCANCODE_APOSTROPHE: return 0x28;
    case SDL_SCANCODE_GRAVE:    return 0x29;
    case SDL_SCANCODE_LSHIFT:   return 0x2A;
    case SDL_SCANCODE_BACKSLASH:return 0x2B;
    case SDL_SCANCODE_Z:        return 0x2C;
    case SDL_SCANCODE_X:        return 0x2D;
    case SDL_SCANCODE_C:        return 0x2E;
    case SDL_SCANCODE_V:        return 0x2F;
    case SDL_SCANCODE_B:        return 0x30;
    case SDL_SCANCODE_N:        return 0x31;
    case SDL_SCANCODE_M:        return 0x32;
    case SDL_SCANCODE_COMMA:    return 0x33;
    case SDL_SCANCODE_PERIOD:   return 0x34;
    case SDL_SCANCODE_SLASH:    return 0x35;
    case SDL_SCANCODE_KP_DIVIDE:return 0x35;
    case SDL_SCANCODE_RSHIFT:   return 0x36;
    case SDL_SCANCODE_KP_MULTIPLY: return 0x37;
    case SDL_SCANCODE_LALT:     return 0x38;
    case SDL_SCANCODE_RALT:     return 0x38;
    case SDL_SCANCODE_SPACE:    return 0x39;
    case SDL_SCANCODE_CAPSLOCK: return 0x3A;
    case SDL_SCANCODE_F1:       return 0x3B;
    case SDL_SCANCODE_F2:       return 0x3C;
    case SDL_SCANCODE_F3:       return 0x3D;
    case SDL_SCANCODE_F4:       return 0x3E;
    case SDL_SCANCODE_F5:       return 0x3F;
    case SDL_SCANCODE_F6:       return 0x40;
    case SDL_SCANCODE_F7:       return 0x41;
    case SDL_SCANCODE_F8:       return 0x42;
    case SDL_SCANCODE_F9:       return 0x43;
    case SDL_SCANCODE_F10:      return 0x44;
    case SDL_SCANCODE_NUMLOCKCLEAR: return 0x45;
    case SDL_SCANCODE_SCROLLLOCK: return 0x46;
    case SDL_SCANCODE_HOME:     return 0x47;
    case SDL_SCANCODE_UP:       return 0x48;
    case SDL_SCANCODE_PAGEUP:   return 0x49;
    case SDL_SCANCODE_KP_MINUS: return 0x4A;
    case SDL_SCANCODE_LEFT:     return 0x4B;
    case SDL_SCANCODE_KP_5:     return 0x4C;
    case SDL_SCANCODE_RIGHT:    return 0x4D;
    case SDL_SCANCODE_KP_PLUS:  return 0x4E;
    case SDL_SCANCODE_END:      return 0x4F;
    case SDL_SCANCODE_DOWN:     return 0x50;
    case SDL_SCANCODE_PAGEDOWN: return 0x51;
    case SDL_SCANCODE_INSERT:   return 0x52;
    case SDL_SCANCODE_DELETE:   return 0x53;
    case SDL_SCANCODE_KP_PERIOD:return 0x53;
    case SDL_SCANCODE_F11:      return 0x57;
    case SDL_SCANCODE_F12:      return 0x58;
    default:                    return 0;
    }
}

void Input::set_controls(const loaders::Controls& controls)
{
    for (size_t i = 0; i < scan_.size(); ++i)
        scan_[i] = controls.scan[i];
}

void Input::handle_event(const SDL_Event& e)
{
    switch (e.type) {
    case SDL_EVENT_QUIT:
        quit_ = true;
        break;

    case SDL_EVENT_KEY_DOWN: {
        if (e.key.repeat)
            break;
        const uint8_t sc = pc_scancode_from_sdl(e.key.scancode);
        if (sc != 0) {
            keys_[sc] = true;
            last_scancode_ = sc;
            // M8: latch the make for the menu (break does not clear it until consumed).
            pending_make_ = sc;
            // Intro: a new make overrides the release-wait (ds:0xA0FA).
            pending_break_ = false;
        }
        break;
    }

    case SDL_EVENT_KEY_UP: {
        const uint8_t sc = pc_scancode_from_sdl(e.key.scancode);
        if (sc != 0) {
            keys_[sc] = false;
            last_scancode_ = static_cast<uint8_t>(sc | 0x80);
            pending_break_ = true;
        }
        break;
    }

    case SDL_EVENT_WINDOW_FOCUS_LOST:
        // Window focus lost: release all keys (otherwise they would "stick").
        keys_.fill(false);
        break;

    default:
        break;
    }
}

world::InputState Input::sample() const
{
    world::InputState s;
    const auto pressed = [this](size_t i) {
        const uint8_t sc = scan_[i];
        return sc != 0 && keys_[sc];
    };
    s.left  = pressed(size_t(loaders::ControlAction::Left));
    s.right = pressed(size_t(loaders::ControlAction::Right));
    s.up    = pressed(size_t(loaders::ControlAction::Up));
    s.down  = pressed(size_t(loaders::ControlAction::Down));
    s.fire  = pressed(size_t(loaders::ControlAction::Fire));
    s.jump  = pressed(size_t(loaders::ControlAction::Jump));

    s.slow = keys_[0x33]; // ',' - slow down (ds:0x0643)
    s.fast = keys_[0x34]; // '.' - speed up (ds:0xD148)
    s.pause = keys_[0x19]; // 'P' (reserved, M9)
    s.quit = quit_;
    s.last_scancode = last_scancode_;
    return s;
}

uint8_t Input::take_pending_make()
{
    const uint8_t sc = pending_make_;
    pending_make_ = 0;
    return sc;
}


} // namespace duke::platform
