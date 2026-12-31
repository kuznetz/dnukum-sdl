#include "game/level.hpp"

#include <algorithm>

#include "data/tables.hpp"
#include "game/demo.hpp"
#include "game/objects.hpp"
#include "game/sound.hpp"
#include "game/spawn.hpp"
#include "world/world.hpp"

namespace duke::game {

using namespace duke::world;

namespace {

// sub_124c1: the reset of the projectile table ds:0x52DD (entry[0] and
// entry[6]).
void reset_projectile_table(WorldState& s)
{
    EntityTable& t = s.tables.by_base(0x52DD);
    for (uint16_t i = 0; i < t.count(); ++i) {
        t.set_rec16(i, 0, 0);
        t.set_rec16(i, 6, 0);
    }
}

// sub_1338d: the clearing of the effect A table ds:0xD4C3 (entry[0] = 0).
void clear_effect_a_table(WorldState& s)
{
    EntityTable& t = s.tables.by_base(0xD4C3);
    for (uint16_t i = 0; i < t.count(); ++i)
        t.set_rec16(i, 0, 0);
}

// The reset of the state of the level by sub_1ed50 + sub_1efc5 (the part
// related to the game state/tables; the rendering of the HUD/indicators -
// M7).
void init_level_state(WorldState& s)
{
    // --- sub_1ed50: the reset of the projectile table --------------------
    reset_projectile_table(s);

    // --- sub_1efc5: the initial values of the player/camera/phases --------
    s.player = PlayerState{};
    s.player.screen_x = 0x10; // ds:0x0099
    s.player.screen_y = 0x30; // ds:0x009B
    s.player.dir = 4;         // ds:0x043A
    s.player.anim = 0;
    s.player.climbing = 0;    // ds:0x0439
    s.player.on_ground = 1;   // ds:0x0610
    s.player.in_air = 0;      // ds:0x0611
    s.player.jump_frame = 0;  // ds:0x0612
    s.player.jump_timer = 0;  // ds:0xD576
    s.player.hit = 0;         // ds:0x6379
    s.player.blink_timer = 0x15; // ds:0xD4BF
    s.player.effect = 0;      // ds:0xA679
    s.player.effect_timer = 0; // ds:0xD144
    s.player.grounded = 1;    // ds:0x0644 (sub_1ed50 at the end)

    s.camera.x = 0; // ds:0x009D
    s.camera.y = 0; // ds:0x009F

    s.timers.anim_phase = 0;  // ds:0x0437
    s.timers.frame_delay = 0; // ds:0x4ED2
    s.timers.hud_counter = 9; // ds:0x4ED4

    s.lift_flag = 0;  // ds:0x5002
    s.death_timer = 0; // ds:0xD247
    s.death_anim = 0;  // ds:0x03A1 (the death animation)
    s.tile_update_flag = 0; // ds:0x530F
    s.shoot_lock = 0; // ds:0x060E

    s.spawn = SpawnGlobals{};
    sound::reset(s); // sub_22777: the reset of the state of the PC-speaker
    // The values, which sub_1ed50/sub_1efc5 set before the spawn.
    s.spawn.g7f04 = 0xFFFF;
    s.spawn.gc8e9 = 1;
    s.spawn.gd56e = 0x0A;
    // sub_1ed50: ds:0x060C = 0x000A (the threshold of the attack phase of
    // the boss sub_1bf05; the other globals of it ds:0x0602..0x060A are
    // reset to 0).
    s.spawn.g060c = 0x0A;
    s.spawn.gd570 = 0;
    s.spawn.gd572 = 0;
    s.spawn.gd139 = 0;
    s.spawn.gd13b = 0;
    s.spawn.gc684 = 0;
    s.spawn.gc688 = 0;
    s.spawn.gc281 = 0;
    s.spawn.g5310 = 0;
    s.spawn.g530c = 0;
    s.spawn.g5316 = 0;
    s.spawn.g5307 = 0;
    s.spawn.g5149 = 0;
    s.spawn.g52db = 0;
    s.spawn.g5000 = 0;
    s.spawn.g5006 = 0;
    s.spawn.gb3d4 = 0;
    s.spawn.g053c = 0;
    s.spawn.ga677 = 0;
    s.spawn.gc681 = 0;
    s.spawn.gc283 = 0;
    s.spawn.gd57c = 0;
    s.spawn.g531c = 0;
    s.spawn.g064c = 0;
    s.spawn.g06e0 = 0;
    s.spawn.g06f3 = 0;
    s.spawn.g06f5 = 0;
    s.spawn.g06f7 = 0;
    s.spawn.g06f9 = 0;
    s.spawn.g06fb = 0;
    s.spawn.g06fe = 0;
    s.spawn.g064a = 0;
    s.spawn.g0646 = 0;
    s.spawn.g0648 = 0;

    s.sounds.clear();
    s.render.player_sprite_count = 0;
    s.render.clear_commands();
    s.level_start_found = false;

    // --- sub_1ed50: the reset of the counters of the tables of the level --
    for (const duke::data::EntityTableDesc& d : duke::data::kEntityTables) {
        if (EntityTable* t = s.tables.find(d.base))
            t->set_count(0);
    }
    // The table of the far handlers ds:0x514B.
    s.tables.by_base(0x514B).set_count(0);

    // The auxiliary tables: the capacities (as sub_1ed50).
    s.tables.by_base(0x5320).set_count(duke::data::kMultiSpriteTableCap); // ds:0x043E = 0x0C
    s.tables.by_base(0x52DD).set_count(duke::data::kProjectileTableCap);  // ds:0x051C = 3
    s.tables.by_base(0xC8EB).set_count(duke::data::kPlayerEventTableCap); // ds:0x051E = 7
    s.tables.by_base(0xD1CF).set_count(duke::data::kEffectCTableCap);     // ds:0x0520 = 0x12
    s.tables.by_base(0xB63C).set_count(duke::data::kLooseTableCap);       // ds:0x0522 = 8
    s.tables.by_base(0xCB6D).set_count(1);                                // ds:0xC295 = 1 (sub_1efc5)
    s.tables.by_base(0xD4C3).set_count(duke::data::kEffectATableCap);     // ds:0x0518
    s.tables.by_base(0x551E).set_count(duke::data::kEffectBTableCap);     // ds:0x051A

    // sub_124c1 is called at the beginning of sub_1ed50 (before the
    // zeroing of the counters).
    reset_projectile_table(s);

    // For the level 1 (level_index = 0, even) - the clearing of the effects
    // A (sub_1338d).
    clear_effect_a_table(s);
}

} // namespace

int level_number_for_stage(int stage)
{
    // The table ds:0x03A4 (21 entries): the far-pointers to the names
    // worldalN.dn1.
    // The odd stages (except the last) - the common hallway worldal2.dn1.
    static constexpr int kStageToLevel[21] = {
        1, 2, 3, 2, 4, 2, 5, 2, 6, 2, 7, 2, 8, 2, 9, 2, 10, 2, 11, 2, 12,
    };
    constexpr int kStages = int(sizeof(kStageToLevel) / sizeof(kStageToLevel[0]));
    if (stage < 0 || stage >= kStages)
        return 0;
    return kStageToLevel[stage];
}

int stage_for_level(int level)
{
    // The inverse of level_number_for_stage for --level (the auto start of
    // the level):
    //   the level 1 -> the stage 0 (worldal1);
    //   the level 2 -> the stage 1 (the common hallway worldal2, the odd
    //   stages);
    //   the levels 3..12 -> the even stages 2..20 (worldal3..worldalc).
    if (level < 1 || level > duke::data::kLevelCount)
        return -1;
    if (level == 1)
        return 0;
    if (level == 2)
        return 1;
    return (level - 2) * 2;
}

bool load_level_backdrops(const loaders::ResourceDir& res, int stage,
                          std::array<loaders::SpriteSet, 2>& backdrops)
{
    // The background sets: the table ds:0x0B47 is indexed by the stage
    // ds:0x02FA; sub_1ed50 loads the pair (stage & ~1, +1) only on the even
    // stage.
    const int clamped = std::clamp(stage, 0, duke::data::kStageCount - 1);
    const int pair = clamped & ~1;
    const int pairs = duke::data::kLevelBackdropPairs;
    if (pair < 0 || pair + 1 >= pairs * 2)
        return false;
    backdrops[0] = res.load_sprites(duke::data::kLevelBackdrops[pair],
                                    loaders::SpriteMaskMode::IgnoreMask);
    backdrops[1] = res.load_sprites(duke::data::kLevelBackdrops[pair + 1],
                                    loaders::SpriteMaskMode::IgnoreMask);
    return true;
}

bool load_level(const loaders::ResourceDir& res, int number,
                world::WorldState& state,
                std::array<loaders::SpriteSet, 2>& backdrops,
                bool reload_demos, int stage, bool reload_backdrops)
{
    // The map of the level (128x90 cells, 2 bytes per cell).
    state.level.cells = res.load_level(number);
    state.level.number = number;
    state.level.loaded = true;

    if (reload_backdrops) {
        const int bd_stage = (stage >= 0) ? stage : (number - 1);
        if (!load_level_backdrops(res, bd_stage, backdrops))
            throw loaders::FormatError("level " + std::to_string(number)
                                       + ": no backdrop pair in kLevelBackdrops");
    }

    // The demo buffers MY_DEMO/USERDEMO (sub_1e97d: sub_1e7e1/sub_1e859).
    if (reload_demos)
        demo::load_buffers(res, state.demo);

    // sub_1efc5 -> sub_1ed50 -> sub_1cbf7 (spawn): the reset of the state,
    // then the spawn of the objects by the map (in-place, with the
    // modification of the cells of the map).
    init_level_state(state);
    if (stage >= 0)
        state.level_stage = static_cast<uint8_t>(stage);
    const bool started = spawn::spawn_level_objects(state);

    // The final flags of sub_1ed50.
    state.player.grounded = 1; // ds:0x0644
    state.player.effect = 0;   // ds:0xA679
    state.player.effect_timer = 0; // ds:0xD144

    if (!started) {
        state.camera.x = 0;
        state.camera.y = 0;
        state.player.screen_x = 0x10;
        state.player.screen_y = 0x30;
        return false;
    }
    return true;
}

bool load_stage(const loaders::ResourceDir& res, int stage,
                world::WorldState& state,
                std::array<loaders::SpriteSet, 2>& backdrops,
                bool reload_demos)
{
    const int number = level_number_for_stage(stage);
    if (number == 0)
        return false;
    // sub_1ed50: the backgrounds are reread only on the even stage (the
    // main level); the odd stage - the common hallway worldal2, the
    // backgrounds remain.
    const bool reload_backdrops = (stage % 2 == 0);
    load_level(res, number, state, backdrops, reload_demos, stage,
               reload_backdrops);
    // The absence of the start cell 0x3032 does not cancel the loading of
    // the stage (sub_1ed50 does not check the result of sub_1cbf7).
    return true;
}

bool load_next_level(const loaders::ResourceDir& res,
                     world::WorldState& state,
                     std::array<loaders::SpriteSet, 2>& backdrops)
{
    const int next_stage = int(state.level_stage) + 1;
    if (next_stage > duke::data::kFinalStage)
        return false; // the end of the episode (the stage 0x14 - the last,
                      // the world worldalc)

    const uint32_t score = state.score;              // ds:0x68F8:0x68FA
    const uint16_t lives = state.timers.hud_counter; // ds:0x4ED4
    // The persistent upgrades of the episode (the super jump boots, the
    // grappling hook, the robohand and the firepower) stay with the player:
    // sub_1ed50 does not reset ds:0x798A/0xA0F8/0xCC82/0xC295, only the
    // temporary quest items (the access card ds:0xB3D4 and the four keys
    // ds:0x554F..0x5552) are cleared on entering a level.
    const world::PersistentUpgrades upgrades =
        world::get_persistent_upgrades(state);
    // The demo buffers at the transition are not reloaded (sub_1ed50 does
    // not touch them): the playback continues through the boundary of the
    // level, the recording is stopped in the Game::level_transition
    // (ds:0x0098 -> the limit = the cursor).
    if (!load_stage(res, next_stage, state, backdrops, /*reload_demos=*/false))
        return false;
    state.score = score;
    state.timers.hud_counter = lives;
    world::set_persistent_upgrades(state, upgrades);
    state.level_stage = static_cast<uint8_t>(next_stage);
    state.death_anim = 0;   // ds:0x03A1
    state.spawn.g0436 = 0;  // ds:0x0436
    return true;
}

void draw_background(renderer::Renderer& renderer, const WorldState& state)
{
    if (!state.level.loaded)
        return;

    const uint16_t cam_x = state.camera.x;
    const uint16_t cam_y = state.camera.y;
    const uint16_t anim = state.timers.anim_phase;

    // The initial cell of the map: (cam_x & ~1)/2, cam_y/0x80 (sub_11e1f).
    const int start_col = int((cam_x & 0xFFFEu) >> 1);
    const int start_row = int(cam_y / kYUnitsPerTile);

    // The cell of the map; the codes of the objects 0x3000..0x3059 in M2
    // are considered empty (the spawn of the objects - M5; otherwise the
    // code is not divisible by 0x20 and does not fall into the bank).
    const auto cell = [&](int col, int row) -> uint16_t {
        uint16_t v = state.level.at(col, row);
        if (v >= kObjCodeBase && v <= kObjCodeLast)
            v = 0;
        return v;
    };

    // blit_vline_16(the dest byte offset in the VGA plane, the src offset
    // in the A400 bank): dest = row*40 + byte_x; 1 byte of the plane = 8
    // pixels.
    const auto blit = [&](uint16_t code, int dest_byte) {
        const int y = dest_byte / int(kScreenRowBytes);
        const int bx = dest_byte % int(kScreenRowBytes);
        renderer.draw_tile(renderer::TileRef{code}, bx * 8, y);
    };

    // The protection of the backdrop bank (130 tiles): at the odd camera on
    // the last row the original can read the byte beyond the bank
    // (0x5040/0x9140).
    constexpr uint16_t kBackdropSpan =
        uint16_t(duke::data::kBackdropTiles) * duke::data::kTileStride;
    const auto blit_backdrop = [&](uint16_t code, int dest_byte) {
        if (code >= duke::data::kTileBankBackdrop0
            && code < duke::data::kTileBankBackdrop1) {
            if (code >= uint16_t(duke::data::kTileBankBackdrop0 + kBackdropSpan))
                code = duke::data::kTileBankBackdrop0;
        } else if (code >= duke::data::kTileBankBackdrop1) {
            if (code >= uint16_t(duke::data::kTileBankBackdrop1 + kBackdropSpan))
                code = duke::data::kTileBankBackdrop1;
        }
        blit(code, dest_byte);
    };

    int si = 0x0282 - int(cam_x & 1u);
    uint16_t src_off = duke::data::kTileBankBackdrop0;
    bool done = false;

    for (int row = 0; row < kViewTilesY && !done; ++row) {
        for (int col = 0; col < kViewTilesX; ++col) {
            const int map_col = start_col + col;
            const int map_row = start_row + row;
            const uint16_t tile = cell(map_col, map_row);

            if (cam_x & 1u) {
                const uint16_t next = cell(map_col + 1, map_row);
                if (tile == 0 || next == 0)
                    blit_backdrop(src_off, si + 1);
                else if (tile == 0x20 || next == 0x20)
                    blit_backdrop(static_cast<uint16_t>(src_off + duke::data::kTileBackdropAltDelta), si + 1);
            } else {
                if (tile == 0)
                    blit_backdrop(src_off, si);
                else if (tile == 0x20)
                    blit_backdrop(static_cast<uint16_t>(src_off + duke::data::kTileBackdropAltDelta), si);
            }

            if (tile > 0x20 && tile < 0x05E0)
                blit(static_cast<uint16_t>(tile + anim), si);
            else if (tile >= 0x05E0)
                blit(tile, si);

            si += 2;
            if (col == kViewTilesX - 1) {
                si += 0x0264; // the transition to the next row of the tiles
                              // (0x280 - 14*2)
            } else {
                src_off = static_cast<uint16_t>(src_off + duke::data::kTileStride);
            }
            if (si >= 0x191C) {
                done = true;
                break;
            }
        }
    }
}

} // namespace duke::game
