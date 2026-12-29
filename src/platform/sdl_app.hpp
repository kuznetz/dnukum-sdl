#pragma once
// ============================================================================
// sdl_app.hpp - SDL3 application: window, renderer, events.
//
// Platform skeleton:
//   * resizable window, initial size 1280x960 (4:3);
//   * SDL_Renderer (vsync disabled: the rate is set by Clock, see docs/remake-plan.md);
//   * events: quit and Esc terminate the application;
//   * waiting for events with a timeout (wait_events_or_timeout) for frame pacing.
// Frame composition and presentation are in renderer::Renderer (M1); the
// platform provides it with the window, output size, and SDL_Renderer.
//
// SDL_main.h is intentionally not included: a regular main() is used,
// SDL3-static.lib is linked without SDL3main.
// ============================================================================

#include <SDL3/SDL.h>

#include <functional>
#include <string>

namespace duke::platform {

class SdlApp {
public:
    // Creates the window and renderer. Throws std::runtime_error on SDL errors.
    SdlApp(const char* title, int width, int height);
    ~SdlApp();

    SdlApp(const SdlApp&) = delete;
    SdlApp& operator=(const SdlApp&) = delete;

    // Non-blocking: take all accumulated SDL events.
    void pump_events();

    // Wait for an event for at most timeout_ms; when one arrives, handle it
    // and take the remaining accumulated events.
    void wait_events_or_timeout(int timeout_ms);

    bool quit_requested() const { return quit_; }

    // Optional handler for all SDL events (used by platform::Input:
    // SdlApp is responsible for window/quit, Input for keys).
    using EventCallback = std::function<void(const SDL_Event&)>;
    void set_event_callback(EventCallback cb) { event_cb_ = std::move(cb); }

    // Native size of the render target (output pixels).
    int output_width() const { return out_w_; }
    int output_height() const { return out_h_; }

    SDL_Renderer* renderer() const { return renderer_; }

    // M0: simple clear/present; from M1 on the frame is composed by renderer::Renderer.
    void begin_frame();
    void present();

private:
    void dispatch_event(const SDL_Event& e);
    void update_output_size();

    // M13: the first connected gamepad (SDL3 Gamepad API) and hot-plug:
    // GAMEPAD_ADDED opens the pad, GAMEPAD_REMOVED closes it. Without a pad
    // everything works as before.
    void open_first_gamepad();
    void open_gamepad(SDL_JoystickID id);
    void close_gamepad(SDL_JoystickID id);

    SDL_Window*   window_   = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Gamepad*  gamepad_  = nullptr;
    bool          quit_     = false;
    EventCallback event_cb_;
    int           out_w_    = 0;
    int           out_h_    = 0;
};

} // namespace duke::platform
