#include "platform/sdl_app.hpp"

#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace duke::platform {

namespace {

[[noreturn]] void fail(const char* what)
{
    const char* err = SDL_GetError();
    throw std::runtime_error(std::string(what) + ": " + (err ? err : "unknown SDL error"));
}

#ifdef _WIN32
// Window icon (title bar, Alt+Tab) from the .exe resource (icon/icon.rc,
// IDI_ICON1). Unlike GetDIBits on hbmColor, reading RT_ICON directly
// preserves the alpha channel of 32-bit icons.
void set_window_icon(SDL_Window* window)
{
    const HMODULE hinst = GetModuleHandleA(nullptr);

    // Icon group: GRPICONDIR { reserved, type, count } and 14-byte entries.
    HRSRC hr_group = FindResourceA(hinst, "IDI_ICON1", RT_GROUP_ICON);
    if (!hr_group)
        return;
    HGLOBAL h_group = LoadResource(hinst, hr_group);
    if (!h_group)
        return;
    const BYTE* group = static_cast<const BYTE*>(LockResource(h_group));
    if (!group)
        return;

    const int count = static_cast<int>(group[4]) | (static_cast<int>(group[5]) << 8);
    WORD icon_id = 0;
    for (int i = 0; i < count; ++i) {
        // GRPICONDIRENTRY: bWidth, bHeight, bColorCount, bReserved, wPlanes,
        // wBitCount, dwBytesInRes, nID (upper 2 bytes at offset 12).
        const BYTE* e = group + 6 + i * 14;
        const int w = e[0] ? static_cast<int>(e[0]) : 256;
        if (w == 32) {
            icon_id = static_cast<WORD>(static_cast<int>(e[12]) | (static_cast<int>(e[13]) << 8));
            break;
        }
    }
    if (!icon_id)
        return;

    // RT_ICON contains a "raw" DIB: BITMAPINFOHEADER + XOR bitmap + AND mask.
    HRSRC hr_icon = FindResourceA(hinst, MAKEINTRESOURCEA(icon_id), RT_ICON);
    if (!hr_icon)
        return;
    HGLOBAL h_icon = LoadResource(hinst, hr_icon);
    if (!h_icon)
        return;
    const BYTE* dib = static_cast<const BYTE*>(LockResource(h_icon));
    if (!dib)
        return;

    const auto* bih = reinterpret_cast<const BITMAPINFOHEADER*>(dib);
    if (bih->biBitCount != 32 || bih->biWidth <= 0)
        return;

    // The height in the icon DIB is doubled: XOR bitmap + AND mask of the same height.
    const int w = bih->biWidth;
    const int h = std::abs(bih->biHeight) / 2;
    if (h <= 0)
        return;

    SDL_Surface* surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_BGRA32);
    if (!surface)
        return;

    const int xor_stride = w * 4;
    const BYTE* xor_bits = dib + bih->biSize;
    const bool top_down = bih->biHeight < 0;
    auto* dst = static_cast<BYTE*>(surface->pixels);
    for (int y = 0; y < h; ++y) {
        const int src_y = top_down ? y : (h - 1 - y);
        std::memcpy(dst + y * surface->pitch, xor_bits + src_y * xor_stride,
                    static_cast<size_t>(xor_stride));
    }

    SDL_SetWindowIcon(window, surface);
    SDL_DestroySurface(surface);
}
#endif

} // namespace

SdlApp::SdlApp(const char* title, int width, int height)
{
    // M13: SDL_INIT_GAMEPAD - the gamepad events of SDL3 (no pad is fine:
    // the game works with the keyboard only).
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        if (!SDL_Init(SDL_INIT_VIDEO))
            fail("SDL_Init(SDL_INIT_VIDEO) failed");
    }

    window_ = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
    if (!window_) {
        const std::string msg = std::string("SDL_CreateWindow failed: ") + SDL_GetError();
        SDL_Quit();
        throw std::runtime_error(msg);
    }

#ifdef _WIN32
    // Window icon from the .exe resource; if the resource is absent (e.g. the
    // test build), the window keeps the standard SDL icon.
    set_window_icon(window_);
#endif

    renderer_ = SDL_CreateRenderer(window_, nullptr);
    if (!renderer_) {
        const std::string msg = std::string("SDL_CreateRenderer failed: ") + SDL_GetError();
        SDL_DestroyWindow(window_);
        SDL_Quit();
        throw std::runtime_error(msg);
    }

    // The rate is set by Clock (144.226 Hz ticks, a frame every speed+9 ticks),
    // so vsync is off by default (see docs/remake-plan.md, 4.5).
    SDL_SetRenderVSync(renderer_, 0);

    update_output_size();
    open_first_gamepad();
}

SdlApp::~SdlApp()
{
    if (gamepad_) {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
    }
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_Quit();
}

void SdlApp::update_output_size()
{
    int w = 0;
    int h = 0;
    if (renderer_ && SDL_GetCurrentRenderOutputSize(renderer_, &w, &h)) {
        out_w_ = w;
        out_h_ = h;
    }
}

void SdlApp::open_first_gamepad()
{
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (!ids)
        return;
    for (int i = 0; i < count && !gamepad_; ++i)
        gamepad_ = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

void SdlApp::open_gamepad(SDL_JoystickID id)
{
    // Only one pad at a time (the first one wins).
    if (!gamepad_)
        gamepad_ = SDL_OpenGamepad(id);
}

void SdlApp::close_gamepad(SDL_JoystickID id)
{
    if (gamepad_ && SDL_GetGamepadID(gamepad_) == id) {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
    }
}

void SdlApp::dispatch_event(const SDL_Event& e)
{
    if (event_cb_)
        event_cb_(e);

    switch (e.type) {
    case SDL_EVENT_QUIT:
        quit_ = true;
        break;
    case SDL_EVENT_KEY_DOWN:
        // Application quit is F12 (Esc is left to the game menu/controls).
        if (e.key.scancode == SDL_SCANCODE_F12) {
            quit_ = true;
        }
        break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_RESIZED:
        update_output_size();
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        open_gamepad(e.gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        close_gamepad(e.gdevice.which);
        break;
    default:
        break;
    }
}

void SdlApp::pump_events()
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        dispatch_event(e);
    }
}

void SdlApp::wait_events_or_timeout(int timeout_ms)
{
    if (timeout_ms < 0) {
        timeout_ms = 0;
    }
    SDL_Event e;
    if (SDL_WaitEventTimeout(&e, timeout_ms)) {
        dispatch_event(e);
        pump_events();
    }
}

void SdlApp::begin_frame()
{
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
}

void SdlApp::present()
{
    SDL_RenderPresent(renderer_);
}

} // namespace duke::platform
