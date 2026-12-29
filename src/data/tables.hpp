#pragma once
// ============================================================================
// tables.hpp - the tables and constants moved from world.hpp and the EXE.
//
// M0: the tables that were previously inline in world.hpp were moved here:
//   - kAuxTables    - the auxiliary tables of the game logic (base/stride/counter);
//   - kEntityTables - the level-object spawn table (sub_1cbf7).
// As well as the PIT timing constants (sub_22777/sub_22edc), common to
// platform/clock, game/game, and the future PC-speaker thread.
//
// All addresses are offsets inside the DGROUP (ds:XXXX) of the original.
// world.hpp includes this file and re-exports the names in
// namespace duke::world.
// ============================================================================

#include <cstdint>

#include "data/object_codes.hpp"

namespace duke::data {

// ----------------------------------------------------------------------------
// PIT timing
// ----------------------------------------------------------------------------

inline constexpr uint32_t kPitInputHz = 1193182; // the PIT input frequency, Hz
inline constexpr uint16_t kPitDivisor = 0x2051;  // 8273 - the divisor from sub_22777
inline constexpr double   kTickHz = double(kPitInputHz) / double(kPitDivisor); // ~ 144.226 Hz
inline constexpr uint16_t kBaseFrameTicks = 9;   // the minimum frame period (speed = 0)
inline constexpr uint16_t kSpeedMin = 0;         // SPEED.DNx: the range 0..8
inline constexpr uint16_t kSpeedMax = 8;

// ----------------------------------------------------------------------------
// The A400 tile bank (sub_11a6b/sub_11e1f)
//
// The original loads back0..3, solid0..3 and border into the video memory
// A400 (page 1) as a 4-plane bank of 16x16 tiles (32 bytes per plane):
//   back0..3  -> 0x0000, 0x0600, 0x0c00, 0x1200
//   solid0..3 -> 0x1800, 0x1e00, 0x2400, 0x2a00
//   border    -> 0x3000
// The stride of one set is 0x600 bytes/plane (48 tiles), the tile stride is
// 0x20.
// The tile code in the map is a direct offset in this bank (a multiple of
// 0x20).
// The two background banks (drop*.dn1) are loaded by sub_1ed50:
//   backdrop0 -> A400:0x4000, backdrop1 -> A400:0x8100 (for tile 0x20:
//   +0x4100).
// ----------------------------------------------------------------------------
inline constexpr uint16_t kTileSetStride    = 0x0600; // bytes/plane per set
inline constexpr uint16_t kTileStride       = 0x0020; // bytes/plane per 16x16 tile
inline constexpr int      kTileSetTiles     = 48;     // tiles per set (0x600/0x20)
inline constexpr int      kBackdropTiles    = 130;    // sprites in DROP*.DNx
inline constexpr uint16_t kTileBankBackBase = 0x0000; // back0..3
inline constexpr uint16_t kTileBankSolidBase= 0x1800; // solid0..3
inline constexpr uint16_t kTileBankBorder    = 0x3000; // border (48 tiles)
inline constexpr uint16_t kTileBankBackdrop0 = 0x4000; // dropA (background for tile == 0)
inline constexpr uint16_t kTileBankBackdrop1 = 0x8100; // dropB (background for tile == 0x20)
inline constexpr uint16_t kTileBackdropAltDelta = 0x4100; // 0x4000 + 0x4100 = 0x8100

// The map cell setting the start camera/player (sub_1cbf7, case 0x3032).
inline constexpr uint16_t kPlayerStartTile = 0x3032;

// M9: the number of levels of the episode (worldal1..worldalc - "1".."9",
// "A".."C").
inline constexpr int kLevelCount = 12;
// M12: the table ds:0x03A4 - 21 stages (ds:0x02FA = 0..20): the odd stages
// (except 20) are the common hallway worldal2 (see
// level_number_for_stage).
inline constexpr int kStageCount = 21;
inline constexpr int kFinalStage = 20;

// The table of the level background sets (ds:0x0B47, pairs of far pointers
// to the "drop*.dn1" names). sub_1ed50 for an even level_index (ds:0x02FA)
// loads the elements [level] and [level+1] into backdrop0/backdrop1.
inline constexpr const char* kLevelBackdrops[] = {
    "drop0", "drop3",   // level_index 0,1
    "drop0", "drop3",   // 2,3
    "drop7", "drop3",   // 4,5
    "drop3", "drop5",   // 6,7
    "drop7", "drop7",   // 8,9
    "drop2", "drop2",   // 10,11
    "drop1", "drop2",   // 12,13
    "drop3", "drop3",   // 14,15
    "drop5", "drop2",   // 16,17
    "drop0", "drop11",  // 18,19
    "drop13","drop9",   // 20,21
};
inline constexpr int kLevelBackdropPairs = 11;

// ----------------------------------------------------------------------------
// The auxiliary tables of the game logic (base / stride / counter)
// ----------------------------------------------------------------------------

struct AuxTable {
    uint16_t base;      // the table base in DGROUP
    uint8_t  stride;    // the record size, bytes
    uint16_t countAddr; // the address of the word counter of the records
};

inline constexpr AuxTable kAuxTables[] = {
    //             base    stride  counter   (ds addresses; production / update)
    {0xD4C3,  8, 0x0518}, // effects A      - sub_133B0 (spawn), sub_13403 (update)
    {0x551E,  6, 0x051A}, // effects B      - sub_13957 (spawn), sub_13A39 (update)
    {0x52DD,  8, 0x051C}, // projectiles    - sub_124C1/124FA (spawn), sub_12566 (update)
    {0xC8EB,  6, 0x051E}, // player events  - sub_13340 (spawn), sub_138BC (update)
    {0xD1CF,  6, 0x0520}, // effects C      - sub_137D4 (spawn), sub_13821 (update)
    {0xB63C,  8, 0x0522}, // loose objects  - sub_134F6 (spawn), sub_13549 (update)
    {0xCB6D,  8, 0xC295}, // player shots   - sub_12244 (spawn), sub_122A3 (update)
    {0x5320, 30, 0x043E}, // multi-sprite   - sub_13ABC (spawn), sub_13C15 (update)
    {0x514B,  4, 0x554D}, // far handlers (FarHandler), ds:0x514B / ds:0x554D
};

// ----------------------------------------------------------------------------
// The level-object spawn table (sub_1cbf7, a switch by the cell code
// 0x3000..0x3059)
//   Each record: {the map cell code ds:0x7729:0x772B, the table base
//   ds:BASE, the record stride, the counter address ds:COUNT}.
//   Obtained by analyzing the 90-element jump table cs:~0xC2D4 and the
//   case blocks.
//   The codes not present in the list (0x3003, 0x3005, 0x3006, 0x3008,
//   0x3011, 0x3013, 0x3019, 0x3020, 0x302B, 0x302F, 0x3030, 0x3032..0x303A,
//   0x3040..0x3043) do not create tables: 0x3032 is the player start
//   (ds:0x009D/ds:0x009F/ds:0x009B), the rest are flags/triggers.
// ----------------------------------------------------------------------------

struct EntityTableDesc {
    uint16_t tile;      // the map cell code (TileObjectCode, 0x3000..0x3059)
    uint16_t base;      // the table base in DGROUP (ds:BASE)
    uint8_t  stride;    // the record size, bytes
    uint16_t countAddr; // the address of the word counter (ds:COUNT)
};

// The object names - data::object_code_name(tile) (data/object_codes.hpp).
inline constexpr EntityTableDesc kEntityTables[] = {
    {code(TileObjectCode::Box_LetterD),           0xA0BF,  8, 0x5309}, // Box_LetterD -> ds:0xA0BF, count ds:0x5309
    {code(TileObjectCode::Box_LetterU),           0xA0BF,  8, 0x5309}, // Box_LetterU -> ds:0xA0BF, count ds:0x5309
    {code(TileObjectCode::Box_LetterK),           0xA0BF,  8, 0x5309}, // Box_LetterK -> ds:0xA0BF, count ds:0x5309
    {code(TileObjectCode::Box_LetterE),           0xA0BF,  8, 0x5309}, // Box_LetterE -> ds:0xA0BF, count ds:0x5309
    {code(TileObjectCode::Item_Soda),             0x5A12,  6, 0x05BC}, // Item_Soda -> ds:0x5A12, count ds:0x05BC
    {code(TileObjectCode::Box_Empty),             0x669F,  6, 0x043C}, // Box_Empty -> ds:0x669F, count ds:0x043C
    {code(TileObjectCode::Mech_Elevator),         0xA8DA,  6, 0x0524}, // Mech_Elevator -> ds:0xA8DA, count ds:0x0524
    {code(TileObjectCode::Mech_ConveyorLeftStart), 0xC299, 10, 0x0526}, // Mech_ConveyorLeftStart -> ds:0xC299, count ds:0x0526
    {code(TileObjectCode::Mech_ConveyorRightStart), 0xC299, 10, 0x0526}, // Mech_ConveyorRightStart -> ds:0xC299, count ds:0x0526
    {code(TileObjectCode::Mech_Rocket),           0x6BB2,  6, 0x053E}, // Mech_Rocket -> ds:0x6BB2, count ds:0x053E
    {code(TileObjectCode::Hazard_FlamethrowerRight), 0x772E, 6, 0x0540}, // Hazard_FlamethrowerRight -> ds:0x772E, count ds:0x0540
    {code(TileObjectCode::Hazard_FlamethrowerLeft), 0x9B3A, 6, 0x0542}, // Hazard_FlamethrowerLeft -> ds:0x9B3A, count ds:0x0542
    {code(TileObjectCode::Enemy_FlyingTechbot),   0x637F,  8, 0x0544}, // Enemy_FlyingTechbot -> ds:0x637F, count ds:0x0544
    {code(TileObjectCode::Enemy_FootTechbot),     0xB6BC,  8, 0x05AA}, // Enemy_FootTechbot -> ds:0xB6BC, count ds:0x05AA
    {code(TileObjectCode::Enemy_TankTechbot),     0xA0FF,  6, 0x05AC}, // Enemy_TankTechbot -> ds:0xA0FF, count ds:0x05AC
    {code(TileObjectCode::Enemy_FireWheel),       0xABEC,  6, 0x05B2}, // Enemy_FireWheel -> ds:0xABEC, count ds:0x05B2
    {code(TileObjectCode::Box_RaygunUpgrade),     0xAB32,  8, 0x05B4}, // Box_RaygunUpgrade -> ds:0xAB32, count ds:0x05B4
    {code(TileObjectCode::Enemy_Robot),           0xB0B4,  8, 0x05B6}, // Enemy_Robot -> ds:0xB0B4, count ds:0x05B6
    {code(TileObjectCode::Box_Dynamite),          0x555D, 12, 0x05B8}, // Box_Dynamite -> ds:0x555D, count ds:0x05B8
    {code(TileObjectCode::Decor_WaterShimmer),    0x70DB,  4, 0x05BA}, // Decor_WaterShimmer -> ds:0x70DB, count ds:0x05BA
    {code(TileObjectCode::Box_Soda),              0x5A12,  6, 0x05BC}, // Box_Soda -> ds:0x5A12, count ds:0x05BC
    {code(TileObjectCode::Enemy_WallcrawlerRight), 0xD261, 6, 0x05BE}, // Enemy_WallcrawlerRight -> ds:0xD261, count ds:0x05BE
    {code(TileObjectCode::Enemy_WallcrawlerLeft), 0xD261,  6, 0x05BE}, // Enemy_WallcrawlerLeft -> ds:0xD261, count ds:0x05BE
    {code(TileObjectCode::Box_Turkey),            0xC01E,  6, 0x05C0}, // Box_Turkey -> ds:0xC01E, count ds:0x05C0
    {code(TileObjectCode::Hazard_ForceFieldHoriz), 0xB3D6, 6, 0x05C2}, // Hazard_ForceFieldHoriz -> ds:0xB3D6, count ds:0x05C2
    {code(TileObjectCode::Hazard_FanLeft),        0x798C,  8, 0x05C4}, // Hazard_FanLeft -> ds:0x798C, count ds:0x05C4
    {code(TileObjectCode::Hazard_FanRight),       0x798C,  8, 0x05C4}, // Hazard_FanRight -> ds:0x798C, count ds:0x05C4
    {code(TileObjectCode::Box_Football),          0x9D99,  8, 0x05C6}, // Box_Football -> ds:0x9D99, count ds:0x05C6
    {code(TileObjectCode::Box_Joystick),          0xA357,  8, 0x05C8}, // Box_Joystick -> ds:0xA357, count ds:0x05C8
    {code(TileObjectCode::Box_FloppyDisk),        0x9818,  8, 0x05CA}, // Box_FloppyDisk -> ds:0x9818, count ds:0x05CA
    {code(TileObjectCode::Hazard_ForceFieldVert), 0x726B,  4, 0x05CC}, // Hazard_ForceFieldVert -> ds:0x726B, count ds:0x05CC
    {code(TileObjectCode::Enemy_Helicopter),      0x5EC9, 12, 0x05CE}, // Enemy_Helicopter -> ds:0x5EC9, count ds:0x05CE
    {code(TileObjectCode::Box_Balloon),           0x7CAC,  6, 0x05D0}, // Box_Balloon -> ds:0x7CAC, count ds:0x05D0
    {code(TileObjectCode::Enemy_SecurityCamera),  0x68FC,  6, 0x05D2}, // Enemy_SecurityCamera -> ds:0x68FC, count ds:0x05D2
    {code(TileObjectCode::Decor_FakeBrownSpikes), 0x7F06,  6, 0x05D4}, // Decor_FakeBrownSpikes -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Decor_RockLeft),        0x7F06,  6, 0x05D4}, // Decor_RockLeft -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Decor_RockRight),       0x7F06,  6, 0x05D4}, // Decor_RockRight -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Decor_RoundWindow),     0x7F06,  6, 0x05D4}, // Decor_RoundWindow -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Box_NuclearMolecule),   0x7063,  6, 0x05D6}, // Box_NuclearMolecule -> ds:0x7063, count ds:0x05D6
    {code(TileObjectCode::Hazard_FallingAcmeSign), 0xC691, 6, 0x05D8}, // Hazard_FallingAcmeSign -> ds:0xC691, count ds:0x05D8
    {code(TileObjectCode::Hazard_PopupSpikes),    0x9688,  4, 0x05DA}, // Hazard_PopupSpikes -> ds:0x9688, count ds:0x05DA
    {code(TileObjectCode::Box_PurpleFlag),        0xC915,  6, 0x05DC}, // Box_PurpleFlag -> ds:0xC915, count ds:0x05DC
    {code(TileObjectCode::Box_Radio),             0x6E0B,  6, 0x05DE}, // Box_Radio -> ds:0x6E0B, count ds:0x05DE
    {code(TileObjectCode::Enemy_RedBallBouncing), 0xAE44,  6, 0x05E0}, // Enemy_RedBallBouncing -> ds:0xAE44, count ds:0x05E0
    {code(TileObjectCode::Enemy_KillerRabbitoid), 0x73FB,  8, 0x0600}, // Enemy_KillerRabbitoid -> ds:0x73FB, count ds:0x0600
    {code(TileObjectCode::Enemy_FireMonster),     0xA680,  6, 0x05FE}, // Enemy_FireMonster -> ds:0xA680, count ds:0x05FE
    {code(TileObjectCode::Decor_WireMesh),        0x7F06,  6, 0x05D4}, // Decor_WireMesh -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Decor_BackdropWindowLeft), 0x7F06, 6, 0x05D4}, // Decor_BackdropWindowLeft -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Decor_BackdropWindowRight), 0x7F06, 6, 0x05D4}, // Decor_BackdropWindowRight -> ds:0x7F06, count ds:0x05D4
    {code(TileObjectCode::Key_Red),               0x6B58,  6, 0xD70E}, // Key_Red -> ds:0x6B58, count ds:0xD70E
    {code(TileObjectCode::Key_Green),             0x6B58,  6, 0xD70E}, // Key_Green -> ds:0x6B58, count ds:0xD70E
    {code(TileObjectCode::Key_Blue),              0x6B58,  6, 0xD70E}, // Key_Blue -> ds:0x6B58, count ds:0xD70E
    {code(TileObjectCode::Key_Purple),            0x6B58,  6, 0xD70E}, // Key_Purple -> ds:0x6B58, count ds:0xD70E
    {code(TileObjectCode::Lock_Red),              0xD157,  8, 0x5548}, // Lock_Red -> ds:0xD157, count ds:0x5548
    {code(TileObjectCode::Lock_Green),            0xD157,  8, 0x5548}, // Lock_Green -> ds:0xD157, count ds:0x5548
    {code(TileObjectCode::Lock_Blue),             0xD157,  8, 0x5548}, // Lock_Blue -> ds:0xD157, count ds:0x5548
    {code(TileObjectCode::Lock_Purple),           0xD157,  8, 0x5548}, // Lock_Purple -> ds:0xD157, count ds:0x5548
    {code(TileObjectCode::Door_Red),              0xB9DE,  8, 0x5319}, // Door_Red -> ds:0xB9DE, count ds:0x5319
    {code(TileObjectCode::Door_Green),            0xB9DE,  8, 0x5319}, // Door_Green -> ds:0xB9DE, count ds:0x5319
    {code(TileObjectCode::Door_Blue),             0xB9DE,  8, 0x5319}, // Door_Blue -> ds:0xB9DE, count ds:0x5319
    {code(TileObjectCode::Door_Purple),           0xB9DE,  8, 0x5319}, // Door_Purple -> ds:0xB9DE, count ds:0x5319
    {code(TileObjectCode::Item_Football),         0x9D99,  8, 0x05C6}, // Item_Football -> ds:0x9D99, count ds:0x05C6
    {code(TileObjectCode::Item_Turkey),           0xC01E,  6, 0x05C0}, // Item_Turkey -> ds:0xC01E, count ds:0x05C0
    {code(TileObjectCode::Item_Soda),             0x5A12,  6, 0x05BC}, // Item_Soda -> ds:0x5A12, count ds:0x05BC
    {code(TileObjectCode::Item_FloppyDisk),       0x9818,  8, 0x05CA}, // Item_FloppyDisk -> ds:0x9818, count ds:0x05CA
    {code(TileObjectCode::Item_Joystick),         0xA357,  8, 0x05C8}, // Item_Joystick -> ds:0xA357, count ds:0x05C8
    {code(TileObjectCode::Item_PurpleFlag),       0xC915,  6, 0x05DC}, // Item_PurpleFlag -> ds:0xC915, count ds:0x05DC
    {code(TileObjectCode::Item_Radio),            0x6E0B,  6, 0x05DE}, // Item_Radio -> ds:0x6E0B, count ds:0x05DE
    {code(TileObjectCode::Hazard_RedBallStatic),  0x5C6C,  6, 0x5004}, // Hazard_RedBallStatic -> ds:0x5C6C, count ds:0x5004
    {code(TileObjectCode::Hazard_SpikesUp),       0xCC84,  6, 0x531E}, // Hazard_SpikesUp -> ds:0xCC84, count ds:0x531E
    {code(TileObjectCode::Hazard_SpikesDown),     0xCC84,  6, 0x531E}, // Hazard_SpikesDown -> ds:0xCC84, count ds:0x531E
};

// ----------------------------------------------------------------------------
// The capacities of the auxiliary tables (M5)
//   The original looks for a free slot with a loop i < ds[COUNT]; for the
//   level tables COUNT is the number of spawned records (it grows in
//   sub_1cbf7), for the auxiliary ones - the constant array capacity.
// ----------------------------------------------------------------------------

inline constexpr uint16_t kEffectATableCap      = 0x0013; // ds:0x0518 (the initial DGROUP word)
inline constexpr uint16_t kEffectBTableCap      = 0x0004; // ds:0x051A (the initial DGROUP word)
inline constexpr uint16_t kProjectileTableCap   = 0x0003; // ds:0x051C (sub_124c1/124fa/12566)
inline constexpr uint16_t kPlayerEventTableCap  = 0x0007; // ds:0x051E (sub_13340/138bc)
inline constexpr uint16_t kEffectCTableCap      = 0x0012; // ds:0x0520 (sub_137d4/13821)
inline constexpr uint16_t kLooseTableCap        = 0x0008; // ds:0x0522 (sub_134f6/13549)
inline constexpr uint16_t kPlayerShotTableCap   = 0x0004; // ds:0xC295 (sub_12244/122a3) [?]
inline constexpr uint16_t kMultiSpriteTableCap  = 0x000C; // ds:0x043E (sub_13abc/13c15)
inline constexpr uint16_t kFarHandlerTableCap   = 0x0040; // ds:0x554D (sub_1cbb3; on level 1 - 25)

// ----------------------------------------------------------------------------
// The animation tables of the effects/multi-sprites (captured from the
// DGROUP image of the EXE, the file offset of the DGROUP image = 0x19700;
// the values are int16 words).
// ----------------------------------------------------------------------------

// ds:0x0412 - the Y deltas for the effects B (sub_13a39: the index =
// (entry[0]-2)*2 bytes, i.e. the word index = entry[0] - 2).
inline constexpr int16_t kEffectBAnimDelta[16] = {
    -64, -32, -16, -8, 0, 8, 16, 16, 32, 32, 32, 64, 64, 128, 128, 128,
};

// ds:0x0440/0x0476/0x04AC/0x04E2 - 4 pairs of tables (the X and Y deltas of
// the four sub-sprites of the multi-sprite, sub_13c15): for the frame
// frame word[frame] is read for X and word[frame+1] for Y (the pair tables
// overlap by a word).
inline constexpr int16_t kMultiAnim[4][27] = {
    { 0, 0, -71, 0, -59, 0, -45, 0, -33, -1, -25, 0, -10, 0, -1, 0,
      13, 0, 16, -1, 19, 0, 31, 0, 54, 0, 66 },
    { 0, 0, -50, 1, -47, 0, -33, 1, -23, 0, -10, 1, 8, 0, 21, 0,
      33, 0, 46, 1, 19, 0, 29, 0, 38, 0, 50 },
    { 0, 0, 1, -1, 8, -1, 17, -1, 29, -1, 32, -1, 45, -1, 51, -1,
      65, -1, 79, -1, 79, -1, 99, -1, 99, 0, 99 },
    { 0, 0, 1, 1, 3, 1, 7, 1, 9, 1, 12, 1, 15, 1, 21, 1,
      25, 1, 29, 1, 36, 1, 40, 1, 40, 0, 40 },
};

// ----------------------------------------------------------------------------
// The far handlers of the objects (ds:0x514B) - offsets in the code segment
// 1097. Mapped to the remake function game::objects::call_handler (M5/M6).
// ----------------------------------------------------------------------------

inline constexpr uint16_t kFarH_140df = 0x376f; // sub_140df
inline constexpr uint16_t kFarH_14408 = 0x3a98; // sub_14408 (0x3002/0x3004)
inline constexpr uint16_t kFarH_1462c = 0x3cbc; // sub_1462c (0x3006)
inline constexpr uint16_t kFarH_14776 = 0x3e06; // sub_14776 (0x3007)
inline constexpr uint16_t kFarH_14c28 = 0x42b8; // sub_14c28 (0x3008)
inline constexpr uint16_t kFarH_14d6a = 0x43fa; // sub_14d6a (0x3009)
inline constexpr uint16_t kFarH_14fa8 = 0x4638; // sub_14fa8 (0x300A)
inline constexpr uint16_t kFarH_151e4 = 0x4874; // sub_151e4 (0x300B)
inline constexpr uint16_t kFarH_15901 = 0x4f91; // sub_15901 (0x300C)
inline constexpr uint16_t kFarH_15e51 = 0x54e1; // sub_15e51 (0x300D)
inline constexpr uint16_t kFarH_160ad = 0x573d; // sub_160ad (0x3020)
inline constexpr uint16_t kFarH_161f7 = 0x5887; // sub_161f7 (0x3033)
inline constexpr uint16_t kFarH_1647b = 0x5b0b; // sub_1647b (0x300E)
inline constexpr uint16_t kFarH_166df = 0x5d6f; // sub_166df (0x300F)
inline constexpr uint16_t kFarH_1687c = 0x5f0c; // sub_1687c (0x3010) - animated
inline constexpr uint16_t kFarH_16db5 = 0x6445; // sub_16db5 (0x3012)
inline constexpr uint16_t kFarH_172b7 = 0x6947; // sub_172b7 (0x3013)
inline constexpr uint16_t kFarH_174f2 = 0x6b82; // sub_174f2 (0x3015/0x3052)
inline constexpr uint16_t kFarH_177e1 = 0x6e71; // sub_177e1 (0x3016/0x3017)
inline constexpr uint16_t kFarH_17ad3 = 0x7163; // sub_17ad3 (0x3018/0x3051)
inline constexpr uint16_t kFarH_17d43 = 0x73d3; // sub_17d43 (0x3019)
inline constexpr uint16_t kFarH_17e32 = 0x74c2; // sub_17e32 (0x301A)
inline constexpr uint16_t kFarH_17fb7 = 0x7647; // sub_17fb7 (0x301B/0x301C)
inline constexpr uint16_t kFarH_181bb = 0x784b; // sub_181bb (0x301D/0x3050)
inline constexpr uint16_t kFarH_18349 = 0x79d9; // sub_18349 (0x301E/0x3054)
inline constexpr uint16_t kFarH_184d8 = 0x7b68; // sub_184d8 (0x301F/0x3053) - falling
inline constexpr uint16_t kFarH_1866a = 0x7cfa; // sub_1866a (0x3021)
inline constexpr uint16_t kFarH_189d9 = 0x8069; // sub_189d9 (0x3022)
inline constexpr uint16_t kFarH_18e76 = 0x8506; // sub_18e76 (0x3023) - falling/bounce
inline constexpr uint16_t kFarH_1930e = 0x899e; // sub_1930e (0x3029)
inline constexpr uint16_t kFarH_194cb = 0x8b5b; // sub_194cb (0x302A)
inline constexpr uint16_t kFarH_19831 = 0x8ec1; // sub_19831 (0x302B)
inline constexpr uint16_t kFarH_19a08 = 0x9698; // sub_19a08 (0x302C)
inline constexpr uint16_t kFarH_1a0c7 = 0x9757; // sub_1a0c7 (0x302D/0x3055) - falling
inline constexpr uint16_t kFarH_1a2f6 = 0x9986; // sub_1a2f6 (0x302E/0x3056) - falling
inline constexpr uint16_t kFarH_1a9a2 = 0xa032; // sub_1a9a2 (0x302F)
inline constexpr uint16_t kFarH_1aa95 = 0xa125; // sub_1aa95 (0x3030)
inline constexpr uint16_t kFarH_1ab88 = 0xa218; // sub_1ab88 (0x3031)
inline constexpr uint16_t kFarH_1ac7a = 0xa30a; // sub_1ac7a (0x3057)
inline constexpr uint16_t kFarH_1b064 = 0xa6f4; // sub_1b064 (0x3036)
inline constexpr uint16_t kFarH_1b0cc = 0xa75c; // sub_1b0cc (0x3037..0x303A)
inline constexpr uint16_t kFarH_1b432 = 0xaac2; // sub_1b432 (0x303B)
inline constexpr uint16_t kFarH_1b904 = 0xaf94; // sub_1b904 (0x303C)
inline constexpr uint16_t kFarH_1bf05 = 0xb595; // sub_1bf05 (0x3042/0x3043)
inline constexpr uint16_t kFarH_1c63b = 0xbccb; // sub_1c63b (0x3044..0x3047)
inline constexpr uint16_t kFarH_1ca37 = 0xc0c7; // sub_1ca37 (0x304C..0x304F)
inline constexpr uint16_t kFarH_1cb22 = 0xc1b2; // sub_1cb22 (0x3058/0x3059)

// ----------------------------------------------------------------------------
// The player physics (M4, sub_127e7)
// ----------------------------------------------------------------------------

// The jump-height table ds:0x0613: 12 bytes per row, the row is ds:0x798A
// (0 = normal, 1 = GOD mode). Captured from the DGROUP dump of the original.
// sub_127e7: Y -= table[jump_row * 12 + jump_frame]; (a rise upward by h px).
inline constexpr uint8_t kJumpHeightTable[2][12] = {
    {13, 11, 9, 7, 5, 3, 0, 0, 0, 0, 0, 0},   // ds:0x0613
    {15, 13, 11, 9, 7, 5, 3, 1, 0, 0, 0, 0},  // ds:0x061F (GOD)
};
inline constexpr int kJumpTableRowLen = 12;

// The player frames: man0..man3 - 12 frames of 32x32 each (48 sprites of
// 16x16 = 0x1E00 bytes per file); the frame f -> the set f/12, the sprite in
// the set (f%12)*4 + quadrant.
inline constexpr int kPlayerFramesPerMan = 12;
inline constexpr int kPlayerManSets = 4;

// The thresholds of the map cells for the collisions (sub_11dae /
// sub_11c3e / sub_11bb7 / sub_11cc2).
inline constexpr uint16_t kTileSolidMin      = 0x1800; // > 0x17FF - a solid tile
inline constexpr uint16_t kTileBreakable     = 0x1800; // sub_13fee: breaks into 0x17E0
inline constexpr uint16_t kTileBroken        = 0x17E0; // sub_13fee: the destruction result
inline constexpr uint16_t kTileSpecialLoMin  = 0x1B80; // sub_11cc2: the special tile 0x1B80..0x1CA0
inline constexpr uint16_t kTileSpecialLoMax  = 0x1CA0;
inline constexpr uint16_t kTileSpecialHiMin  = 0x2EE0; // sub_11cc2: the special tile >= 0x2EE0

// ----------------------------------------------------------------------------
// Enemy_SnakeTechbot (0x3013): the offset tables ds:0x02FD / ds:0x034D
// ----------------------------------------------------------------------------
inline constexpr int16_t kSnakeXDelta[42] = {
    0, -1, -1, -2, -2, -2, -1, -1, 0, 1, 1, 2, 2, 2, 1, 1,
    1, 1, 1, 1, 1, 2, 1, 1, 0, -1, -1, -2, -2, -2, -1, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
inline constexpr int16_t kSnakeYDelta[42] = {
    1, 1, 1, 1, 0, -1, -1, -1, -2, -1, -1, -1, 0, 1, 1, 1,
    1, 1, 1, 1, 1, 0, -1, -1, -2, -1, -1, -1, 0, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

} // namespace duke::data
