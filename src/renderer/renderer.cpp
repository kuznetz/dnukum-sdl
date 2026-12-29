#include "renderer/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

#include "platform/sdl_app.hpp"

namespace duke::renderer {

Renderer::Renderer(platform::SdlApp& app, const loaders::EpisodeAssets& assets,
                   const TileBankAssets& tile_bank)
    : app_(app), sdl_(app.renderer()), store_(app.renderer(), assets, tile_bank)
{
    if (!sdl_)
        throw std::runtime_error("Renderer: null SDL_Renderer");
    update_transform();

    std::cout << "[render] atlases=" << store_.texture_count()
              << " sprites=" << store_.total_sprites()
              << " palette=" << kColorCount
              << " logical=" << kLogicalWidth << "x" << kLogicalHeight
              << " output=" << app_.output_width() << "x" << app_.output_height()
              << " scale=" << scale_ << " origin=(" << origin_x_ << "," << origin_y_ << ")\n";
}

Renderer::~Renderer()
{
    if (fade_target_)
        SDL_DestroyTexture(fade_target_);
}

void Renderer::update_transform()
{
    const int ow = app_.output_width();
    const int oh = app_.output_height();
    if (ow <= 0 || oh <= 0) {
        scale_ = 1.0f;
        origin_x_ = 0;
        origin_y_ = 0;
        return;
    }

    float s = std::min(float(ow) / float(kLogicalWidth),
                       float(oh) / float(kLogicalHeight));
    if (integer_scale_ && s >= 1.0f)
        s = std::floor(s);
    if (s <= 0.0f)
        s = 1.0f;

    scale_ = s;
    origin_x_ = static_cast<int>(std::floor((float(ow) - float(kLogicalWidth) * s) * 0.5f));
    origin_y_ = static_cast<int>(std::floor((float(oh) - float(kLogicalHeight) * s) * 0.5f));
}

SDL_FRect Renderer::to_dest(float x, float y, float w, float h) const
{
    return SDL_FRect{
        float(origin_x_) + x * scale_,
        float(origin_y_) + y * scale_,
        w * scale_,
        h * scale_,
    };
}

void Renderer::draw_info(const SpriteInfo& info, const SDL_FRect& src,
                         float x, float y, float w, float h)
{
    const SDL_FRect dst = to_dest(x, y, w, h);
    SDL_RenderTexture(sdl_, info.texture, &src, &dst);
}

void Renderer::begin_frame()
{
    update_transform();
    rendering_to_target_ = false;

    // Palette fade (sub_20a89/sub_20916): while the mask is non-zero, the
    // frame is composed into a 320x200 target in logical coordinates
    // (scale=1), and present() extinguishes the indices and outputs it
    // with scaling.
    if (palette_mask_ != 0) {
        if (!fade_target_) {
            fade_target_ = SDL_CreateTexture(sdl_, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_TARGET,
                                             kLogicalWidth, kLogicalHeight);
            if (fade_target_) {
                SDL_SetTextureScaleMode(fade_target_, SDL_SCALEMODE_NEAREST);
                SDL_SetTextureBlendMode(fade_target_, SDL_BLENDMODE_NONE);
            } else {
                std::cerr << "[render] palette fade target: SDL_CreateTexture failed: "
                          << SDL_GetError() << "\n";
            }
        }
        if (fade_target_ && SDL_SetRenderTarget(sdl_, fade_target_)) {
            rendering_to_target_ = true;
            scale_ = 1.0f;
            origin_x_ = 0;
            origin_y_ = 0;
        }
    }

    SDL_SetRenderDrawColor(sdl_, 0, 0, 0, 255);
    SDL_RenderClear(sdl_);
}

void Renderer::draw_sprite(const SpriteRef& ref, int x, int y)
{
    const SpriteInfo& info = store_.info(ref);
    draw_info(info, info.src, float(x), float(y), float(info.w), float(info.h));
}

void Renderer::draw_sprite_region(const SpriteRef& ref, const SrcRect& src, int x, int y)
{
    const SpriteInfo& info = store_.info(ref);

    // Clip src to the sprite bounds so we do not catch a neighbor in the atlas.
    const int x0 = std::clamp(src.x, 0, info.w);
    const int y0 = std::clamp(src.y, 0, info.h);
    const int x1 = std::clamp(src.x + src.w, 0, info.w);
    const int y1 = std::clamp(src.y + src.h, 0, info.h);
    if (x1 <= x0 || y1 <= y0)
        return;

    const SDL_FRect s{
        info.src.x + float(x0),
        info.src.y + float(y0),
        float(x1 - x0),
        float(y1 - y0),
    };
    draw_info(info, s, float(x + x0), float(y + y0),
              float(x1 - x0), float(y1 - y0));
}

void Renderer::draw_tile(const TileRef& ref, int x, int y)
{
    const SpriteInfo& info = store_.tile_info(ref);
    draw_info(info, info.src, float(x), float(y), float(info.w), float(info.h));
}

void Renderer::update_tile_bank(const TileBankAssets& tile_bank)
{
    store_.update_tile_bank(tile_bank);
}

void Renderer::draw_tile_region(const TileRef& ref, const SrcRect& src, int x, int y)
{
    const SpriteInfo& info = store_.tile_info(ref);

    // Clip src to the tile bounds so we do not catch a neighbor in the atlas.
    const int x0 = std::clamp(src.x, 0, info.w);
    const int y0 = std::clamp(src.y, 0, info.h);
    const int x1 = std::clamp(src.x + src.w, 0, info.w);
    const int y1 = std::clamp(src.y + src.h, 0, info.h);
    if (x1 <= x0 || y1 <= y0)
        return;

    const SDL_FRect s{
        info.src.x + float(x0),
        info.src.y + float(y0),
        float(x1 - x0),
        float(y1 - y0),
    };
    draw_info(info, s, float(x), float(y), float(x1 - x0), float(y1 - y0));
}

void Renderer::draw_image(ScreenImageId id, int x, int y)
{
    const SpriteInfo& info = store_.screen_image(id);
    draw_info(info, info.src, float(x), float(y), float(info.w), float(info.h));
}

void Renderer::draw_text(FontId font, std::string_view text, int x, int y, uint8_t color)
{
    (void)color; // the glyphs are already colored by the atlas palette
    if (font != FontId::Game)
        return;

    const int start_x = x;
    int cx = x;
    int cy = y;
    SpriteRef glyph;
    for (const char ch : text) {
        if (ch == '\n') {
            cx = start_x;
            cy += 8;
            continue;
        }
        if (game_font_glyph(ch, glyph))
            draw_sprite(glyph, cx, cy);
        cx += 8; // glyph width is 8 px (including the space)
    }
}

void Renderer::fill_rect(const ScreenRect& r, Rgb color, uint8_t alpha)
{
    if (r.w <= 0 || r.h <= 0)
        return;
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(sdl_, color.r, color.g, color.b, alpha);
    const SDL_FRect dst = to_dest(float(r.x), float(r.y), float(r.w), float(r.h));
    SDL_RenderFillRect(sdl_, &dst);
}

void Renderer::set_palette_mask(uint16_t mask)
{
    palette_mask_ = mask;
}

void Renderer::set_integer_scale(bool on)
{
    integer_scale_ = on;
    update_transform();
}

bool Renderer::save_screenshot(const char* path) const
{
    if (!path || !*path)
        return false;
    SDL_Surface* surf = SDL_RenderReadPixels(sdl_, nullptr);
    if (!surf) {
        std::cerr << "[render] SDL_RenderReadPixels failed: " << SDL_GetError() << "\n";
        return false;
    }
    const bool ok = SDL_SaveBMP(surf, path);
    if (!ok)
        std::cerr << "[render] SDL_SaveBMP('" << path << "') failed: " << SDL_GetError() << "\n";
    else
        std::cout << "[render] screenshot: " << path << " ("
                  << surf->w << "x" << surf->h << ")\n";
    SDL_DestroySurface(surf);
    return ok;
}

void Renderer::present()
{
    if (rendering_to_target_ && fade_target_) {
        // Read the 320x200 frame, extinguish the colors from the palette
        // mask, write it back to the texture, and present it on screen
        // with the current scale.
        SDL_Surface* surf = SDL_RenderReadPixels(sdl_, nullptr);
        SDL_Surface* argb = nullptr;
        if (surf) {
            argb = (surf->format == SDL_PIXELFORMAT_ARGB8888)
                       ? surf
                       : SDL_ConvertSurface(surf, SDL_PIXELFORMAT_ARGB8888);
        }
        if (argb) {
            for (int y = 0; y < argb->h; ++y) {
                auto* row = reinterpret_cast<uint32_t*>(
                    static_cast<uint8_t*>(argb->pixels)
                    + size_t(y) * size_t(argb->pitch));
                for (int x = 0; x < argb->w; ++x)
                    row[x] = apply_palette_mask(row[x], palette_mask_);
            }
        }

        SDL_SetRenderTarget(sdl_, nullptr);
        rendering_to_target_ = false;
        if (argb)
            SDL_UpdateTexture(fade_target_, nullptr, argb->pixels, argb->pitch);
        if (argb && argb != surf)
            SDL_DestroySurface(argb);
        if (surf)
            SDL_DestroySurface(surf);

        update_transform();
        SDL_SetRenderDrawColor(sdl_, 0, 0, 0, 255);
        SDL_RenderClear(sdl_);
        const SDL_FRect dst = to_dest(0.0f, 0.0f,
                                      float(kLogicalWidth), float(kLogicalHeight));
        SDL_RenderTexture(sdl_, fade_target_, nullptr, &dst);
        SDL_RenderPresent(sdl_);
        return;
    }

    if (palette_mask_ != 0) {
        // Fallback path if the render-target is unavailable: uniform
        // dimming by the fraction of extinguished indices.
        int faded = 0;
        for (int i = 0; i < kColorCount; ++i)
            faded += (palette_mask_ >> i) & 1u;
        if (faded > 0) {
            const uint8_t a = static_cast<uint8_t>((faded * 255 + 8) / kColorCount);
            SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(sdl_, 0, 0, 0, a);
            const SDL_FRect full = to_dest(0.0f, 0.0f,
                                           float(kLogicalWidth), float(kLogicalHeight));
            SDL_RenderFillRect(sdl_, &full);
        }
    }
    SDL_RenderPresent(sdl_);
}

} // namespace duke::renderer
