#include "game/spawn.hpp"

#include <algorithm>
#include <cstdint>

#include "game/objects.hpp"
#include "world/world.hpp"

namespace duke::game::spawn {

using namespace duke::world;

namespace {

inline uint16_t u16(int v) { return static_cast<uint16_t>(v); }

// Table stride/capacity are not needed: access goes by byte offsets of fields.
void put6(EntityTable& t, uint16_t state, uint16_t x, uint16_t y)
{
    const size_t i = t.spawn_record();
    t.set_rec16(i, 0, state);
    t.set_rec16(i, 2, x);
    t.set_rec16(i, 4, y);
}

} // namespace

bool spawn_level_objects(WorldState& s)
{
    constexpr int kCols = loaders::LevelMap::kCols;
    constexpr int kRows = loaders::LevelMap::kRows;

    s.level_start_found = false;

    auto cell = [&](int idx) -> uint16_t { return s.level.linear_at(idx); };
    auto set_cell = [&](int idx, uint16_t v) { s.level.linear_set(idx, v); };

    // Map cell replacement operations (as in the original: shifts -2/+2/-0x100/+0x100).
    auto map_left  = [&](int idx) { set_cell(idx, cell(idx - 1)); };
    auto map_right = [&](int idx) { set_cell(idx, cell(idx + 1)); };
    auto map_above = [&](int idx) { set_cell(idx, cell(idx - kCols)); };
    auto map_below = [&](int idx) { set_cell(idx, cell(idx + kCols)); };

    auto table = [&](uint16_t base) -> EntityTable& { return s.tables.by_base(base); };
    auto spawn6 = [&](uint16_t base, uint16_t state, uint16_t x, uint16_t y) {
        put6(table(base), state, x, y);
    };
    auto spawn8 = [&](uint16_t base, uint16_t state, uint16_t x, uint16_t y,
                      uint16_t param) -> EntityTable& {
        EntityTable& t = table(base);
        const size_t i = t.spawn_record();
        t.set_rec16(i, 0, state);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        t.set_rec16(i, 6, param);
        return t;
    };
    auto spawn12 = [&](uint16_t base, uint16_t state, uint16_t x, uint16_t y,
                       uint16_t f6, uint16_t f8, uint16_t f10) {
        EntityTable& t = table(base);
        const size_t i = t.spawn_record();
        t.set_rec16(i, 0, state);
        t.set_rec16(i, 2, x);
        t.set_rec16(i, 4, y);
        t.set_rec16(i, 6, f6);
        t.set_rec16(i, 8, f8);
        t.set_rec16(i, 10, f10);
    };

    // Search ahead along the row (original: a loop over bx += 2 until a match).
    auto find_ahead = [&](int idx, uint16_t marker) -> int {
        const int total = kCols * kRows;
        for (int k = 0; idx + k < total; ++k)
            if (cell(idx + k) == marker)
                return k;
        return 0;
    };

    for (int row = 0; row < kRows; ++row) {
        for (int col = 0; col < kCols; ++col) {
            const int idx = row * kCols + col;
            const uint16_t raw = cell(idx);
            if (!is_object_code(raw))
                continue;
            // Object names — TileObjectCode (docs/enemies.md, data/object_codes.hpp).
            const TileObjectCode code = to_object_code(raw);

            const uint16_t x = u16(col * 2 + 2);
            const uint16_t y = u16(row << 7);
            const uint16_t x10 = u16(col + 2); // Mech_Conveyor*: si+2

            switch (code) {
            // -----------------------------------------------------------------
            // Boxes/mechanisms/traps/enemies: 0x3000..0x3010
            // -----------------------------------------------------------------
            case TileObjectCode::Box_Empty:
                spawn6(0x669F, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_140df);
                map_left(idx);
                break;

            case TileObjectCode::Mech_Elevator: {
                EntityTable& t = table(0xA8DA);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, 1);
                t.set_rec16(i, 2, x);
                t.set_rec16(i, 4, y);
                // ds:0xD646[count] = the tile value from the row above.
                if (i < s.spawn.gd646.size())
                    s.spawn.gd646[i] = cell(idx - kCols);
                set_cell(idx, 0x1AE0);
                break;
            }

            case TileObjectCode::Mech_ConveyorLeftStart: {
                EntityTable& t = table(0xC299);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, 0);
                t.set_rec16(i, 2, x10);
                t.set_rec16(i, 4, y);
                const int k = find_ahead(idx, uint16_t(TileObjectCode::Mech_ConveyorLeftEnd));
                t.set_rec16(i, 6, u16(k * 2));
                t.set_rec16(i, 8, 0);
                objects::register_handler(s, duke::data::kFarH_14408);
                set_cell(idx, 0x1820);
                break;
            }

            case TileObjectCode::Mech_ConveyorRightStart: {
                EntityTable& t = table(0xC299);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, 0);
                t.set_rec16(i, 2, x10);
                t.set_rec16(i, 4, y);
                const int k = find_ahead(idx, uint16_t(TileObjectCode::Mech_ConveyorRightEnd));
                t.set_rec16(i, 6, u16(k * 2));
                t.set_rec16(i, 8, 1);
                objects::register_handler(s, duke::data::kFarH_14408);
                break;
            }

            case TileObjectCode::Box_JumpingBoots:
                s.spawn.g0528 = x;
                s.spawn.g052a = y;
                s.spawn.g052c = 0;
                objects::register_handler(s, duke::data::kFarH_1462c);
                map_left(idx);
                break;

            case TileObjectCode::Mech_Rocket:
                spawn6(0x6BB2, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_14776);
                s.spawn.g5006 = 1;
                map_above(idx);
                break;

            case TileObjectCode::Box_GrapplingHook:
                s.spawn.ga67b = x;
                s.spawn.ga67e = y;
                s.spawn.g052e = 0;
                objects::register_handler(s, duke::data::kFarH_14c28);
                map_left(idx);
                break;

            case TileObjectCode::Hazard_FlamethrowerRight:
                spawn6(0x772E, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_14d6a);
                map_right(idx);
                break;

            case TileObjectCode::Hazard_FlamethrowerLeft:
                spawn6(0x9B3A, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_14fa8);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_FlyingTechbot:
                spawn8(0x637F, 1, x, y, 0);
                objects::register_handler(s, duke::data::kFarH_151e4);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_FootTechbot: {
                const size_t i = spawn8(0xB6BC, 1, x, y, 0).count() - 1;
                if (i < s.spawn.g5081.size())
                    s.spawn.g5081[i] = 0; // ds:0x5081[count] = 0
                objects::register_handler(s, duke::data::kFarH_15901);
                map_left(idx);
                break;
            }

            case TileObjectCode::Enemy_TankTechbot: {
                spawn6(0xA0FF, 1, x, y);
                const size_t rec = table(0xA0FF).count() - 1;
                if (rec < s.spawn.gd57e.size())
                    s.spawn.gd57e[rec] = 0; // ds:0xD57E[count] = 0
                objects::register_handler(s, duke::data::kFarH_15e51);
                map_left(idx);
                break;
            }

            case TileObjectCode::Enemy_FireWheel: {
                spawn6(0xABEC, 1, x, y);
                const size_t rec = table(0xABEC).count() - 1;
                if (rec < s.spawn.g4eda.size())
                    s.spawn.g4eda[rec] = 0; // ds:0x4EDA[count] = 0
                objects::register_handler(s, duke::data::kFarH_1647b);
                map_left(idx);
                break;
            }

            case TileObjectCode::Box_RaygunUpgrade:
                spawn8(0xAB32, 1, x, y, 0);
                objects::register_handler(s, duke::data::kFarH_166df);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_Robot:
                spawn8(0xB0B4, 1, x, y, 0);
                objects::register_handler(s, duke::data::kFarH_1687c);
                map_left(idx);
                break;

            // -----------------------------------------------------------------
            // 0x3011..0x3020
            // -----------------------------------------------------------------
            case TileObjectCode::Point_LevelExit:
                s.timers.frame_delay = 0; // ds:0x4ED2
                s.spawn.gd570 = 1;
                s.spawn.gd4bd = x;
                s.spawn.gd4c1 = u16(y + 2);
                map_left(idx);
                break;

            case TileObjectCode::Box_Dynamite:
                spawn12(0x555D, 1, x, y, 0, 1, 1);
                objects::register_handler(s, duke::data::kFarH_16db5);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_SnakeTechbot: {
                s.spawn.g5310 = 0;
                s.spawn.gb636 = 1;
                s.spawn.gabd2 = 0;
                for (int i = 9; i > 0; --i) {
                    if (i < int(s.spawn.gabd4.size())) {
                        s.spawn.gabd4[size_t(i)] = u16(col * 2 + i * 2);
                        s.spawn.gb09c[size_t(i)] = u16((row << 7) + 2);
                        s.spawn.gd249[size_t(i)] = 1;
                    }
                }
                objects::register_handler(s, duke::data::kFarH_172b7);
                map_left(idx);
                break;
            }

            case TileObjectCode::Decor_WaterShimmer: {
                EntityTable& t = table(0x70DB);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, x);
                t.set_rec16(i, 2, y);
                break; // map_left via the common tail
            }

            case TileObjectCode::Box_Soda:
            case TileObjectCode::Item_Soda:
                spawn6(0x5A12, code == TileObjectCode::Item_Soda ? 2 : 1, x, y);
                objects::register_handler(s, duke::data::kFarH_174f2);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_WallcrawlerRight:
            case TileObjectCode::Enemy_WallcrawlerLeft:
                spawn6(0xD261,
                       code == TileObjectCode::Enemy_WallcrawlerRight ? 1 : 3,
                       x, y);
                objects::register_handler(s, duke::data::kFarH_177e1);
                if (code == TileObjectCode::Enemy_WallcrawlerRight)
                    map_right(idx);
                else
                    map_left(idx);
                break;

            case TileObjectCode::Box_Turkey:
            case TileObjectCode::Item_Turkey:
                spawn6(0xC01E, code == TileObjectCode::Item_Turkey ? 2 : 1, x, y);
                objects::register_handler(s, duke::data::kFarH_17ad3);
                map_left(idx);
                break;

            case TileObjectCode::Mech_FragileBridge: {
                s.spawn.gd4b9 = u16(col + 2);
                s.spawn.gd4bb = u16(row);
                s.spawn.gc281 = 1;
                s.spawn.gd155 = 0;
                s.spawn.gb62e = u16(col + 2);
                s.spawn.gb632 = y;
                int k = 0;
                // Original: step 2 cells while the next cell < 0x1800.
                while (idx + k + 1 < kCols * kRows && cell(idx + k + 1) < 0x1800) {
                    set_cell(idx + k, 0x21A0);
                    set_cell(idx + k + 1, 0x21C0);
                    k += 2;
                }
                s.spawn.gd136 = u16(k * 2);
                objects::register_handler(s, duke::data::kFarH_17d43);
                set_cell(idx, 0x21A0);
                break;
            }

            case TileObjectCode::Hazard_ForceFieldHoriz: {
                // sub_1cbf7 loc_1d7d7: rec[0]=x (si*2+2), rec[2]=y (di<<7),
                // rec[4]=1 (active).
                EntityTable& t = table(0xB3D6);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, x);
                t.set_rec16(i, 2, y);
                t.set_rec16(i, 4, 1);
                objects::register_handler(s, duke::data::kFarH_17e32);
                map_above(idx);
                break;
            }

            case TileObjectCode::Hazard_FanLeft:
            case TileObjectCode::Hazard_FanRight:
                // sub_1cbf7 loc_1d83a: table ds:0x798C (stride 8, count
                // ds:0x05C4); state 1 — left (0x301B), 2 — right (0x301C).
                spawn8(0x798C, code == TileObjectCode::Hazard_FanLeft ? 1 : 2,
                       x, y, 0);
                objects::register_handler(s, duke::data::kFarH_17fb7);
                if (code == TileObjectCode::Hazard_FanLeft)
                    map_left(idx);
                else
                    map_right(idx);
                break;

            case TileObjectCode::Box_Football:
            case TileObjectCode::Item_Football:
                spawn8(0x9D99, 1, x, y,
                       code == TileObjectCode::Item_Football ? 1 : 0);
                objects::register_handler(s, duke::data::kFarH_181bb);
                map_left(idx);
                break;

            case TileObjectCode::Box_Joystick:
            case TileObjectCode::Item_Joystick:
                spawn8(0xA357, 1, x, y,
                       code == TileObjectCode::Item_Joystick ? 1 : 0);
                objects::register_handler(s, duke::data::kFarH_18349);
                map_left(idx);
                break;

            case TileObjectCode::Box_FloppyDisk:
            case TileObjectCode::Item_FloppyDisk:
                spawn8(0x9818, 1, x, y,
                       code == TileObjectCode::Item_FloppyDisk ? 1 : 0);
                objects::register_handler(s, duke::data::kFarH_184d8);
                map_left(idx);
                break;

            case TileObjectCode::Box_Robohand:
                s.spawn.g0530 = x;
                s.spawn.g0532 = y;
                s.spawn.g0534 = 0;
                objects::register_handler(s, duke::data::kFarH_160ad);
                map_left(idx);
                break;

            // -----------------------------------------------------------------
            // 0x3021..0x3032
            // -----------------------------------------------------------------
            case TileObjectCode::Hazard_ForceFieldVert: {
                EntityTable& t = table(0x726B);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, x);
                t.set_rec16(i, 2, y);
                t.set_rec16(i, 4, 1); // the original writes +4 (overlapping the next slot)
                objects::register_handler(s, duke::data::kFarH_1866a);
                map_left(idx);
                break;
            }

            case TileObjectCode::Enemy_Helicopter:
                spawn12(0x5EC9, 1, x, y, 0, 4, 0);
                objects::register_handler(s, duke::data::kFarH_189d9);
                map_left(idx);
                break;

            case TileObjectCode::Box_Balloon:
                spawn6(0x7CAC, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_18e76);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_SecurityCamera:
                s.spawn.gd57c = 1;
                spawn6(0x68FC, 1, x, y);
                map_below(idx);
                break;

            case TileObjectCode::Decor_FakeBrownSpikes:
                spawn6(0x7F06, 0x7EE0, x, y);
                map_above(idx);
                break;

            case TileObjectCode::Decor_RockLeft:
            case TileObjectCode::Decor_RockRight: {
                // Original: t = code + 0xCFDA (0x3026 -> 1, 0x3027 -> 2).
                const uint16_t t = u16(raw + 0xCFDA);
                const uint16_t state = u16(0x7F80 + int(uint32_t(t) * 0xA0u));
                spawn6(0x7F06, state, x, y);
                if (code == TileObjectCode::Decor_RockLeft)
                    map_left(idx);
                else
                    map_right(idx);
                break;
            }

            case TileObjectCode::Decor_RoundWindow:
                spawn6(0x7F06, 0x80C0, x, y);
                set_cell(idx, 0);
                break;

            case TileObjectCode::Box_NuclearMolecule:
                spawn6(0x7063, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_1930e);
                map_left(idx);
                break;

            case TileObjectCode::Hazard_FallingAcmeSign:
                spawn6(0xC691, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_194cb);
                map_left(idx);
                break;

            case TileObjectCode::Hazard_BlueReactor:
                s.spawn.gc8e9 = 0;
                s.spawn.gc68d = x;
                s.spawn.gc68f = y;
                s.spawn.gd572 = 1;
                s.spawn.gd56e = 0x0A;
                objects::register_handler(s, duke::data::kFarH_19831);
                map_left(idx);
                break;

            case TileObjectCode::Hazard_PopupSpikes: {
                EntityTable& t = table(0x9688);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 0, x);
                t.set_rec16(i, 2, y);
                objects::register_handler(s, duke::data::kFarH_19a08);
                map_above(idx);
                break;
            }

            case TileObjectCode::Box_PurpleFlag:
            case TileObjectCode::Item_PurpleFlag:
                spawn6(0xC915, code == TileObjectCode::Item_PurpleFlag ? 2 : 1, x, y);
                objects::register_handler(s, duke::data::kFarH_1a0c7);
                map_left(idx);
                break;

            case TileObjectCode::Box_Radio:
            case TileObjectCode::Item_Radio:
                spawn6(0x6E0B, code == TileObjectCode::Item_Radio ? 2 : 1, x, y);
                objects::register_handler(s, duke::data::kFarH_1a2f6);
                map_left(idx);
                break;

            case TileObjectCode::Point_TeleporterA:
                s.spawn.gc684 = 1;
                s.spawn.gc279 = x;
                s.spawn.gc28b = y;
                s.spawn.gd139 = 0;
                s.spawn.gc686 = 0;
                objects::register_handler(s, duke::data::kFarH_1a9a2);
                map_left(idx);
                break;

            case TileObjectCode::Point_TeleporterB:
                s.spawn.gc688 = 1;
                s.spawn.gc27b = x;
                s.spawn.gc28d = y;
                s.spawn.gd13b = 0;
                s.spawn.gc68a = 0;
                objects::register_handler(s, duke::data::kFarH_1aa95);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_RedBallBouncing:
                spawn6(0xAE44, 0xFFFA, x, y);
                objects::register_handler(s, duke::data::kFarH_1ab88);
                map_left(idx);
                break;

            case TileObjectCode::Point_PlayerStart:
                s.camera.x = u16(std::max(0, col * 2 - 14));
                s.camera.y = u16(std::max(0, row * 0x80 - 0x180));
                s.player.screen_y = 0x40;
                s.level_start_found = true;
                map_left(idx);
                break;

            // -----------------------------------------------------------------
            // 0x3033..0x3043
            // -----------------------------------------------------------------
            case TileObjectCode::Box_AccessCard:
                s.spawn.gb3d4 = 0;
                s.spawn.g053c = 1;
                s.spawn.g0536 = x;
                s.spawn.g0538 = y;
                s.spawn.g053a = 0;
                objects::register_handler(s, duke::data::kFarH_161f7);
                map_left(idx);
                break;

            case TileObjectCode::Trigger_AccessCardSlot:
                s.spawn.g7f04 = 1;
                s.spawn.g9d96 = x;
                s.spawn.ga0b9 = y;
                map_left(idx);
                break;

            case TileObjectCode::Trigger_RobohandSlot:
                s.spawn.g5307 = 1;
                s.spawn.g52db = 0;
                s.spawn.g5149 = 0;
                s.spawn.gd13d = x;
                s.spawn.gd140 = y;
                map_left(idx);
                break;

            case TileObjectCode::Mech_ExtendableBridge:
                s.spawn.g5316 = 1;
                s.spawn.g5000 = 0;
                s.spawn.gd574 = x;
                s.spawn.gd577 = y;
                set_cell(idx, 0x2FE0);
                objects::register_handler(s, duke::data::kFarH_1b064);
                break;

            case TileObjectCode::Box_LetterD:
            case TileObjectCode::Box_LetterU:
            case TileObjectCode::Box_LetterK:
            case TileObjectCode::Box_LetterE: {
                s.spawn.g530c = 0;
                // 'D', 'U', 'K', 'E' — letter states in order of codes 0x3037..0x303A.
                static constexpr uint16_t kStates[4] = {0x44, 0x55, 0x4B, 0x45};
                const size_t li =
                    size_t(raw - uint16_t(TileObjectCode::Box_LetterD));
                const uint16_t st = kStates[li];
                spawn8(0xA0BF, st, x, y, 0);
                objects::register_handler(s, duke::data::kFarH_1b0cc);
                map_left(idx);
                break;
            }

            case TileObjectCode::Enemy_KillerRabbitoid:
                spawn8(0x73FB, 1, x, y, 0);
                objects::register_handler(s, duke::data::kFarH_1b432);
                map_left(idx);
                break;

            case TileObjectCode::Enemy_FireMonster:
                spawn6(0xA680, 1, x, y);
                objects::register_handler(s, duke::data::kFarH_1b904);
                map_left(idx);
                break;

            case TileObjectCode::Decor_WireMesh:
            case TileObjectCode::Decor_BackdropWindowLeft:
            case TileObjectCode::Decor_BackdropWindowRight: {
                // Original: t = code + 0xCFC3 (0x303D -> 0, 0x303E -> 1, 0x303F -> 2).
                const uint16_t t = u16(raw + 0xCFC3);
                const uint16_t st = u16(0x9D80 + int(uint32_t(t) * 0xA0u));
                spawn6(0x7F06, st, x, y);
                set_cell(idx, 0);
                break;
            }

            case TileObjectCode::Trigger_InfoMonitor:
                s.spawn.ga677 = 1;
                s.spawn.g9d92 = x;
                s.spawn.g9d94 = y;
                map_left(idx);
                break;

            case TileObjectCode::Decor_ProtonScreen:
                s.spawn.gc681 = 1;
                s.spawn.gd146 = 0;
                s.spawn.gc276 = x;
                s.spawn.gc289 = y;
                map_left(idx);
                break;

            case TileObjectCode::Boss_DrProtonEp3:
            case TileObjectCode::Boss_DrProtonEp1:
                s.spawn.gc283 = 1;
                s.spawn.gb630 = x;
                s.spawn.gb634 = y;
                s.spawn.gd56c = 1;
                s.spawn.gb9dc =
                    (code == TileObjectCode::Boss_DrProtonEp1) ? 1 : 0;
                s.spawn.gd142 = 0x0A;
                s.lift_flag = 0;
                map_left(idx);
                objects::register_handler(s, duke::data::kFarH_1bf05);
                break;

            // -----------------------------------------------------------------
            // 0x3044..0x3059
            // -----------------------------------------------------------------
            case TileObjectCode::Key_Red:
            case TileObjectCode::Key_Green:
            case TileObjectCode::Key_Blue:
            case TileObjectCode::Key_Purple: {
                // Original: t = code + 0xCFBD.
                const uint16_t t = u16(raw + 0xCFBD);
                const uint16_t st = u16(int(uint32_t(t) * 0xA0u));
                spawn6(0x6B58, st, x, y);
                objects::register_handler(s, duke::data::kFarH_1c63b);
                map_left(idx);
                break;
            }

            case TileObjectCode::Lock_Red:
            case TileObjectCode::Lock_Green:
            case TileObjectCode::Lock_Blue:
            case TileObjectCode::Lock_Purple: {
                // Original: t = code + 0xCFBA.
                const uint16_t t = u16(raw + 0xCFBA);
                const uint16_t st = u16(int(uint32_t(t) * 0xA0u));
                spawn8(0xD157, st, x, y, st);
                map_left(idx);
                break;
            }

            case TileObjectCode::Door_Red:
            case TileObjectCode::Door_Green:
            case TileObjectCode::Door_Blue:
            case TileObjectCode::Door_Purple: {
                // Original: t = code + 0xCFB5.
                const uint16_t t = u16(raw + 0xCFB5);
                const uint16_t st = u16(int(uint32_t(t) * 0xA0u));
                spawn8(0xB9DE, st, x, y, 0);
                set_cell(idx, 0x1820);
                objects::register_handler(s, duke::data::kFarH_1ca37);
                break;
            }

            case TileObjectCode::Hazard_RedBallStatic:
                spawn6(0x5C6C, 1, x, y);
                map_left(idx);
                objects::register_handler(s, duke::data::kFarH_1ac7a);
                break;

            case TileObjectCode::Hazard_SpikesUp:
            case TileObjectCode::Hazard_SpikesDown: {
                EntityTable& t = table(0xCC84);
                const size_t i = t.spawn_record();
                t.set_rec16(i, 2, x);
                t.set_rec16(i, 4, y);
                // In the original the handler is registered before writing state.
                objects::register_handler(s, duke::data::kFarH_1cb22);
                if (code == TileObjectCode::Hazard_SpikesUp) {
                    t.set_rec16(i, 0, 0x5C80);
                    map_above(idx);
                } else {
                    t.set_rec16(i, 0, 0x5D20);
                    map_below(idx);
                }
                break;
            }

            default:
                // Codes without tables/handlers: Mech_ConveyorLeftEnd (0x3003),
                // Mech_ConveyorRightEnd (0x3005) — only markers for
                // find_ahead() of conveyor starts.
                break;
            }

            // Tail replacement of a cell with its "left neighbor" for cases
            // where the original does goto loc_1ddc1 (map_left) but does not
            // enter the switch above via a separate branch (Decor_WaterShimmer).
            if (code == TileObjectCode::Decor_WaterShimmer)
                map_left(idx);
        }
    }

    return s.level_start_found;
}

} // namespace duke::game::spawn
