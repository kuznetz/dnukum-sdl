#include "game/player.hpp"

#include "data/tables.hpp"
#include "renderer/renderer.hpp"
#include "renderer/types.hpp"

namespace duke::game::player {

// ============================================================================
// sub_12165 -> player frames into the renderer (man0..man3)
// ============================================================================
void draw(renderer::Renderer& renderer, const world::WorldState& s)
{
    using renderer::AtlasId;
    using renderer::SpriteRef;

    const int count = s.render.player_sprite_count;
    for (int i = 0; i < count; ++i) {
        const world::PlayerSpriteCmd& cmd = s.render.player_sprites[size_t(i)];
        const int set = int(cmd.frame) / data::kPlayerFramesPerMan;
        if (set < 0 || set >= data::kPlayerManSets)
            continue;
        const int in_set = (int(cmd.frame) % data::kPlayerFramesPerMan) * 4 + int(cmd.quad);
        const AtlasId atlas = static_cast<AtlasId>(int(AtlasId::Man0) + set);
        renderer.draw_sprite(SpriteRef{atlas, static_cast<uint16_t>(in_set)}, cmd.x, cmd.y);
    }
}

} // namespace duke::game::player
