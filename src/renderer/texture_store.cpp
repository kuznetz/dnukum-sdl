#include "renderer/texture_store.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>

#include "data/tables.hpp"

namespace duke::renderer {

namespace {

[[noreturn]] void fail(const std::string& what)
{
    const char* err = SDL_GetError();
    throw std::runtime_error(what + ": " + (err ? err : "unknown SDL error"));
}

constexpr const char* kAtlasNames[kAtlasCount] = {
    "border", "font1", "font2", "numbers",
    "object0", "object1", "object2",
    "man0", "man1", "man2", "man3",
    "back0", "back1", "back2", "back3",
    "solid0", "solid1", "solid2", "solid3",
    "anim0", "anim1", "anim2", "anim3", "anim4", "anim5",
    "tiles",
};

} // namespace

const char* atlas_id_name(AtlasId id)
{
    const size_t i = static_cast<size_t>(id);
    if (i >= kAtlasCount)
        return "?";
    return kAtlasNames[i];
}

void TextureStore::OwnedTexture::reset(SDL_Texture* p)
{
    if (ptr_)
        SDL_DestroyTexture(ptr_);
    ptr_ = p;
}

TextureStore::TextureStore(SDL_Renderer* renderer, const loaders::EpisodeAssets& assets,
                           const TileBankAssets& tile_bank)
    : renderer_(renderer)
{
    if (!renderer_)
        throw std::runtime_error("TextureStore: null SDL_Renderer");

    // --- individual sprite atlases ----------------------------------------
    load_atlas_(AtlasId::Border, Atlas::from_sprite_set(assets.border), "border");
    load_atlas_(AtlasId::Font1, Atlas::from_sprite_set(assets.font1), "font1");
    load_atlas_(AtlasId::Font2, Atlas::from_sprite_set(assets.font2), "font2");
    load_atlas_(AtlasId::Numbers, Atlas::from_sprite_set(assets.numbers), "numbers");

    auto load_series = [&](AtlasId first, const std::vector<loaders::SpriteSet>& series,
                           const char* prefix, size_t expected) {
        if (series.size() != expected)
            throw std::runtime_error(std::string("TextureStore: unexpected count of sets '")
                                     + prefix + "': " + std::to_string(series.size())
                                     + " (expected " + std::to_string(expected) + ")");
        for (size_t i = 0; i < series.size(); ++i) {
            const AtlasId id = static_cast<AtlasId>(static_cast<size_t>(first) + i);
            const std::string what = std::string(prefix) + std::to_string(i);
            load_atlas_(id, Atlas::from_sprite_set(series[i]), what.c_str());
        }
    };

    load_series(AtlasId::Object0, assets.object, "object", 3);
    load_series(AtlasId::Man0, assets.man, "man", 4);
    load_series(AtlasId::Back0, assets.back, "back", 4);
    load_series(AtlasId::Solid0, assets.solid, "solid", 4);
    load_series(AtlasId::Anim0, assets.anim, "anim", 6);

    // --- tile bank (A400): back/solid/border + two drop backgrounds ------
    build_tile_bank_(tile_bank);

    // --- full-screen frontend images (sub_23b96/sub_23a3d) ---------------
    load_screen_(ScreenImageId::Title, assets.screen_dn, "dn");
    load_screen_(ScreenImageId::Credits, assets.screen_credits, "credits");
    // --- new-game intro (sub_23cef/sub_23e48) -----------------------------
    load_screen_(ScreenImageId::BadGuy, assets.screen_badguy, "badguy");
    load_screen_(ScreenImageId::Duke, assets.screen_duke, "duke");
    // --- episode finale scene (sub_23fa1: END.DN1) ------------------------
    load_screen_(ScreenImageId::End, assets.screen_end, "end");
}

void TextureStore::load_screen_(ScreenImageId id, const loaders::ScreenImage& image,
                                const char* what)
{
    const size_t idx = static_cast<size_t>(id);
    if (idx >= kScreenImageCount)
        throw std::runtime_error("TextureStore: bad ScreenImageId");
    if (image.width <= 0 || image.height <= 0
        || image.pixels.size() != size_t(image.width) * size_t(image.height))
        throw std::runtime_error(std::string("TextureStore: screen image '") + what
                                 + "': bad pixel buffer");

    const std::string ctx = std::string("TextureStore: screen image '") + what + "'";
    const int w = image.width;
    const int h = image.height;

    // Indices 0..15 -> ARGB8888 per the palette (the image is opaque).
    std::vector<uint32_t> argb(image.pixels.size());
    for (size_t i = 0; i < image.pixels.size(); ++i) {
        const uint8_t c = image.pixels[i];
        argb[i] = (c < kColorCount) ? pack_argb8888(kPalette[c], 255) : 0u;
    }

    SDL_Texture* tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STATIC, w, h);
    if (!tex)
        fail(ctx + ": SDL_CreateTexture failed");
    screen_tex_[idx].reset(tex);

    if (!SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST))
        fail(ctx + ": SDL_SetTextureScaleMode failed");
    if (!SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE))
        fail(ctx + ": SDL_SetTextureBlendMode failed");
    if (!SDL_UpdateTexture(tex, nullptr, argb.data(), w * static_cast<int>(sizeof(uint32_t))))
        fail(ctx + ": SDL_UpdateTexture failed");

    SpriteInfo si;
    si.texture = tex;
    si.src = SDL_FRect{ 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h) };
    si.w = w;
    si.h = h;
    screen_info_[idx] = si;
    ++texture_count_;
}

const SpriteInfo& TextureStore::screen_image(ScreenImageId id) const
{
    const size_t idx = static_cast<size_t>(id);
    if (idx >= kScreenImageCount || !screen_info_[idx].texture)
        throw std::runtime_error("TextureStore::screen_image: bad ScreenImageId");
    return screen_info_[idx];
}

void TextureStore::build_tile_bank_(const TileBankAssets& src)
{
    std::vector<const loaders::SpriteSet*> sets;
    sets.reserve(kTileBlockCount);
    for (int i = 0; i < 4; ++i) {
        if (!src.back[static_cast<size_t>(i)])
            throw std::runtime_error("TextureStore: tile bank: missing back set");
        sets.push_back(src.back[static_cast<size_t>(i)]);
    }
    for (int i = 0; i < 4; ++i) {
        if (!src.solid[static_cast<size_t>(i)])
            throw std::runtime_error("TextureStore: tile bank: missing solid set");
        sets.push_back(src.solid[static_cast<size_t>(i)]);
    }
    if (!src.border)
        throw std::runtime_error("TextureStore: tile bank: missing border set");
    sets.push_back(src.border);
    if (!src.backdrop0 || !src.backdrop1)
        throw std::runtime_error("TextureStore: tile bank: missing backdrop set");
    sets.push_back(src.backdrop0);
    sets.push_back(src.backdrop1);

    const Atlas atlas = Atlas::from_sprite_sets(sets);
    for (int i = 0; i < kTileBlockCount; ++i) {
        tile_block_base_[static_cast<size_t>(i)] = atlas.set_base(static_cast<size_t>(i));
        tile_block_size_[static_cast<size_t>(i)] = atlas.set_count(static_cast<size_t>(i));
    }
    load_atlas_(AtlasId::Tiles, atlas, "tile bank");
}

void TextureStore::update_tile_bank(const TileBankAssets& tile_bank)
{
    // M9: the Tiles atlas is already loaded in the constructor - subtract its
    // statistics so build_tile_bank_ rebuilds the texture without double
    // counting.
    LoadedAtlas& tiles = atlases_[static_cast<size_t>(AtlasId::Tiles)];
    total_sprites_ -= tiles.sprites.size();
    if (texture_count_ > 0)
        --texture_count_;
    build_tile_bank_(tile_bank);
}

TextureStore::~TextureStore() = default;

void TextureStore::load_atlas_(AtlasId id, const Atlas& atlas, const char* what)
{
    const size_t idx = static_cast<size_t>(id);
    if (idx >= kAtlasCount)
        throw std::runtime_error("TextureStore: bad AtlasId");

    const std::string ctx = std::string("TextureStore: atlas '") + what + "'";
    if (atlas.width() <= 0 || atlas.height() <= 0)
        throw std::runtime_error(ctx + ": empty atlas");

    SDL_Texture* tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STATIC,
                                         atlas.width(), atlas.height());
    if (!tex)
        fail(ctx + ": SDL_CreateTexture failed");

    LoadedAtlas& dst = atlases_[idx];
    dst.texture.reset(tex);

    if (!SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST))
        fail(ctx + ": SDL_SetTextureScaleMode failed");
    if (!SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND))
        fail(ctx + ": SDL_SetTextureBlendMode failed");
    if (!SDL_UpdateTexture(tex, nullptr, atlas.pixels().data(),
                           atlas.width() * static_cast<int>(sizeof(uint32_t))))
        fail(ctx + ": SDL_UpdateTexture failed");

    dst.sprites.clear();
    dst.sprites.reserve(atlas.count());
    for (size_t i = 0; i < atlas.count(); ++i) {
        const AtlasRect& r = atlas.rect(i);
        SpriteInfo si;
        si.texture = tex;
        si.src = SDL_FRect{ static_cast<float>(r.x), static_cast<float>(r.y),
                            static_cast<float>(r.w), static_cast<float>(r.h) };
        si.w = r.w;
        si.h = r.h;
        dst.sprites.push_back(si);
        ++total_sprites_;
    }
    ++texture_count_;
}

const SpriteInfo& TextureStore::info(const SpriteRef& ref) const
{
    const size_t idx = static_cast<size_t>(ref.atlas);
    if (idx >= kAtlasCount)
        throw std::runtime_error("TextureStore::info: bad AtlasId");
    const auto& sprites = atlases_[idx].sprites;
    if (ref.index >= sprites.size()) {
        throw std::runtime_error(std::string("TextureStore::info: sprite ")
                                 + std::to_string(ref.index) + " out of range for atlas '"
                                 + kAtlasNames[idx] + "' (" + std::to_string(sprites.size())
                                 + " sprites)");
    }
    return sprites[ref.index];
}

const SpriteInfo& TextureStore::tile_info(const TileRef& ref) const
{
    using namespace duke::data;
    const uint16_t code = ref.code;

    int block = -1;
    size_t index = 0;

    // Main bank: back0..3, solid0..3, border (9 blocks of 0x600 bytes).
    if (code < kTileBankBackdrop0) {
        const int b = int(code / kTileSetStride);
        const uint16_t rel = uint16_t(code % kTileSetStride);
        if (b >= 0 && b < 9 && (rel % kTileStride) == 0) {
            const size_t idx = size_t(rel / kTileStride);
            if (idx < size_t(kTileSetTiles)) {
                block = b;
                index = idx;
            }
        }
    } else {
        // Background banks (dropA/dropB): 130 tiles, stride 0x20.
        auto try_backdrop = [&](uint16_t base, int blk) -> bool {
            if (code < base)
                return false;
            const uint32_t rel = uint32_t(code) - base;
            if (rel >= uint32_t(kBackdropTiles) * kTileStride)
                return false;
            if ((rel % kTileStride) != 0)
                return false;
            block = blk;
            index = size_t(rel / kTileStride);
            return true;
        };
        if (!try_backdrop(kTileBankBackdrop0, 9))
            try_backdrop(kTileBankBackdrop1, 10);
    }

    if (block < 0) {
        throw std::runtime_error("TextureStore::tile_info: invalid tile code 0x"
                                 + [&] { char b[8]; snprintf(b, sizeof(b), "%04x", code); return std::string(b); }());
    }
    const size_t base = tile_block_base_[static_cast<size_t>(block)];
    const size_t size = tile_block_size_[static_cast<size_t>(block)];
    if (index >= size) {
        throw std::runtime_error("TextureStore::tile_info: tile index "
                                 + std::to_string(index) + " out of range ("
                                 + std::to_string(size) + ") for code 0x"
                                 + [&] { char b[8]; snprintf(b, sizeof(b), "%04x", code); return std::string(b); }());
    }
    return atlases_[static_cast<size_t>(AtlasId::Tiles)].sprites.at(base + index);
}

int TextureStore::sprite_count(AtlasId id) const
{
    const size_t idx = static_cast<size_t>(id);
    if (idx >= kAtlasCount)
        return 0;
    return static_cast<int>(atlases_[idx].sprites.size());
}

} // namespace duke::renderer
