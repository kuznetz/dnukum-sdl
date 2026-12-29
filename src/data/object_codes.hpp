#pragma once
// ============================================================================
// object_codes.hpp - the names of the level object codes (the range
// 0x3000..0x3059).
//
// Source of the names: docs/enemies.md (the table of the WORLDALx.DNy map
// codes per ModdingWiki). A map cell code from this range is not a tile but
// an object: sub_1cbf7 (init_level_objects) creates a record in a DGROUP
// table and registers a far handler, and replaces the cell itself with a
// neighbor one (map_left and so on). The codes outside the range are static
// tiles (divided by 0x20 - the offset in the A400 tile bank).
//
// The names are needed so that the objects can be identified by name, not
// by a magic number: the enum TileObjectCode - in the switch/tables, and
// object_code_name() - in the logs, dumps, and tests.
// ============================================================================

#include <cstdint>

namespace duke::data {

// The map object codes (docs/enemies.md). The values are the map cell codes
// themselves, so the object is easy to compare with the cell and to print
// the code in the debug.
enum class TileObjectCode : uint16_t {
    // --- Boxes (Box_*) ------------------------------------------------------
    Box_Empty                 = 0x3000,
    Box_JumpingBoots          = 0x3006,
    Box_GrapplingHook         = 0x3008,
    Box_RaygunUpgrade         = 0x300F,
    Box_Dynamite              = 0x3012,
    Box_Soda                  = 0x3015,
    Box_Turkey                = 0x3018,
    Box_Football              = 0x301D,
    Box_Joystick              = 0x301E,
    Box_FloppyDisk            = 0x301F,
    Box_Robohand              = 0x3020,
    Box_Balloon               = 0x3023,
    Box_NuclearMolecule       = 0x3029,
    Box_PurpleFlag            = 0x302D,
    Box_Radio                 = 0x302E,
    Box_AccessCard            = 0x3033,
    Box_LetterD               = 0x3037,
    Box_LetterU               = 0x3038,
    Box_LetterK               = 0x3039,
    Box_LetterE               = 0x303A,

    // --- Loose items (Item_*) ------------------------------------------
    Item_Football             = 0x3050,
    Item_Turkey               = 0x3051,
    Item_Soda                 = 0x3052,
    Item_FloppyDisk           = 0x3053,
    Item_Joystick             = 0x3054,
    Item_PurpleFlag           = 0x3055,
    Item_Radio                = 0x3056,

    // --- Keys, locks, doors (Key_* / Lock_* / Door_*) -----------------------
    Key_Red                   = 0x3044,
    Key_Green                 = 0x3045,
    Key_Blue                  = 0x3046,
    Key_Purple                = 0x3047,
    Lock_Red                  = 0x3048,
    Lock_Green                = 0x3049,
    Lock_Blue                 = 0x304A,
    Lock_Purple               = 0x304B,
    Door_Red                  = 0x304C,
    Door_Green                = 0x304D,
    Door_Blue                 = 0x304E,
    Door_Purple               = 0x304F,

    // --- Enemies and bosses (Enemy_* / Boss_*) ------------------------------------
    Enemy_FlyingTechbot       = 0x300B,
    Enemy_FootTechbot         = 0x300C,
    Enemy_TankTechbot         = 0x300D,
    Enemy_FireWheel           = 0x300E,
    Enemy_Robot               = 0x3010,
    Enemy_SnakeTechbot        = 0x3013,
    Enemy_WallcrawlerRight    = 0x3016,
    Enemy_WallcrawlerLeft     = 0x3017,
    Enemy_Helicopter          = 0x3022,
    Enemy_SecurityCamera      = 0x3024,
    Enemy_RedBallBouncing     = 0x3031,
    Enemy_KillerRabbitoid     = 0x303B,
    Enemy_FireMonster         = 0x303C,
    Boss_DrProtonEp3          = 0x3042,
    Boss_DrProtonEp1          = 0x3043,

    // --- Traps and hazards (Hazard_*) --------------------------------------
    Hazard_FlamethrowerRight  = 0x3009,
    Hazard_FlamethrowerLeft   = 0x300A,
    Hazard_ForceFieldHoriz    = 0x301A,
    Hazard_FanLeft            = 0x301B,
    Hazard_FanRight           = 0x301C,
    Hazard_ForceFieldVert     = 0x3021,
    Hazard_FallingAcmeSign    = 0x302A,
    Hazard_BlueReactor        = 0x302B,
    Hazard_PopupSpikes        = 0x302C,
    Hazard_RedBallStatic      = 0x3057,
    Hazard_SpikesUp           = 0x3058,
    Hazard_SpikesDown         = 0x3059,

    // --- Mechanics (Mech_*) --------------------------------------------------
    Mech_Elevator             = 0x3001,
    Mech_ConveyorLeftStart    = 0x3002,
    Mech_ConveyorLeftEnd      = 0x3003,
    Mech_ConveyorRightStart   = 0x3004,
    Mech_ConveyorRightEnd     = 0x3005,
    Mech_Rocket               = 0x3007,
    Mech_FragileBridge        = 0x3019,
    Mech_ExtendableBridge     = 0x3036,

    // --- Points and triggers (Point_* / Trigger_*) ------------------------------
    Point_LevelExit           = 0x3011,
    Point_TeleporterA         = 0x302F,
    Point_TeleporterB         = 0x3030,
    Point_PlayerStart         = 0x3032,
    Trigger_AccessCardSlot    = 0x3034,
    Trigger_RobohandSlot      = 0x3035,
    Trigger_InfoMonitor       = 0x3040,

    // --- Decorations (Decor_*) -------------------------------------------------
    Decor_WaterShimmer        = 0x3014,
    Decor_FakeBrownSpikes     = 0x3025,
    Decor_RockLeft            = 0x3026,
    Decor_RockRight           = 0x3027,
    Decor_RoundWindow         = 0x3028,
    Decor_WireMesh            = 0x303D,
    Decor_BackdropWindowLeft  = 0x303E,
    Decor_BackdropWindowRight = 0x303F,
    Decor_ProtonScreen        = 0x3041,
};

// The first/last object code in a map cell (the switch sub_1cbf7).
inline constexpr uint16_t kObjectCodeFirst = 0x3000;
inline constexpr uint16_t kObjectCodeLast  = 0x3059;

// The map cell code lies in the object range (not the static tiles).
inline constexpr bool is_object_code(uint16_t cell)
{
    return cell >= kObjectCodeFirst && cell <= kObjectCodeLast;
}

// The object code as a number (for the arithmetic of the original case
// blocks of sub_1cbf7).
inline constexpr uint16_t code(TileObjectCode c)
{
    return static_cast<uint16_t>(c);
}

// The map cell code as an enum (the value may be outside the object range -
// the caller must check is_object_code / the knownness of the name).
inline constexpr TileObjectCode to_object_code(uint16_t cell)
{
    return static_cast<TileObjectCode>(cell);
}

// The object name by the map cell code ("Box_Empty", "Enemy_Robot", ...).
// For the static tiles and the unknown codes - "Unknown".
inline constexpr const char* object_code_name(uint16_t cell)
{
    switch (static_cast<TileObjectCode>(cell)) {
    case TileObjectCode::Box_Empty:                 return "Box_Empty";
    case TileObjectCode::Box_JumpingBoots:          return "Box_JumpingBoots";
    case TileObjectCode::Box_GrapplingHook:         return "Box_GrapplingHook";
    case TileObjectCode::Box_RaygunUpgrade:         return "Box_RaygunUpgrade";
    case TileObjectCode::Box_Dynamite:              return "Box_Dynamite";
    case TileObjectCode::Box_Soda:                  return "Box_Soda";
    case TileObjectCode::Box_Turkey:                return "Box_Turkey";
    case TileObjectCode::Box_Football:              return "Box_Football";
    case TileObjectCode::Box_Joystick:              return "Box_Joystick";
    case TileObjectCode::Box_FloppyDisk:            return "Box_FloppyDisk";
    case TileObjectCode::Box_Robohand:              return "Box_Robohand";
    case TileObjectCode::Box_Balloon:               return "Box_Balloon";
    case TileObjectCode::Box_NuclearMolecule:       return "Box_NuclearMolecule";
    case TileObjectCode::Box_PurpleFlag:            return "Box_PurpleFlag";
    case TileObjectCode::Box_Radio:                 return "Box_Radio";
    case TileObjectCode::Box_AccessCard:            return "Box_AccessCard";
    case TileObjectCode::Box_LetterD:               return "Box_LetterD";
    case TileObjectCode::Box_LetterU:               return "Box_LetterU";
    case TileObjectCode::Box_LetterK:               return "Box_LetterK";
    case TileObjectCode::Box_LetterE:               return "Box_LetterE";

    case TileObjectCode::Item_Football:             return "Item_Football";
    case TileObjectCode::Item_Turkey:               return "Item_Turkey";
    case TileObjectCode::Item_Soda:                 return "Item_Soda";
    case TileObjectCode::Item_FloppyDisk:           return "Item_FloppyDisk";
    case TileObjectCode::Item_Joystick:             return "Item_Joystick";
    case TileObjectCode::Item_PurpleFlag:           return "Item_PurpleFlag";
    case TileObjectCode::Item_Radio:                return "Item_Radio";

    case TileObjectCode::Key_Red:                   return "Key_Red";
    case TileObjectCode::Key_Green:                 return "Key_Green";
    case TileObjectCode::Key_Blue:                  return "Key_Blue";
    case TileObjectCode::Key_Purple:                return "Key_Purple";
    case TileObjectCode::Lock_Red:                  return "Lock_Red";
    case TileObjectCode::Lock_Green:                return "Lock_Green";
    case TileObjectCode::Lock_Blue:                 return "Lock_Blue";
    case TileObjectCode::Lock_Purple:               return "Lock_Purple";
    case TileObjectCode::Door_Red:                  return "Door_Red";
    case TileObjectCode::Door_Green:                return "Door_Green";
    case TileObjectCode::Door_Blue:                 return "Door_Blue";
    case TileObjectCode::Door_Purple:               return "Door_Purple";

    case TileObjectCode::Enemy_FlyingTechbot:       return "Enemy_FlyingTechbot";
    case TileObjectCode::Enemy_FootTechbot:         return "Enemy_FootTechbot";
    case TileObjectCode::Enemy_TankTechbot:         return "Enemy_TankTechbot";
    case TileObjectCode::Enemy_FireWheel:           return "Enemy_FireWheel";
    case TileObjectCode::Enemy_Robot:               return "Enemy_Robot";
    case TileObjectCode::Enemy_SnakeTechbot:        return "Enemy_SnakeTechbot";
    case TileObjectCode::Enemy_WallcrawlerRight:    return "Enemy_WallcrawlerRight";
    case TileObjectCode::Enemy_WallcrawlerLeft:     return "Enemy_WallcrawlerLeft";
    case TileObjectCode::Enemy_Helicopter:          return "Enemy_Helicopter";
    case TileObjectCode::Enemy_SecurityCamera:      return "Enemy_SecurityCamera";
    case TileObjectCode::Enemy_RedBallBouncing:     return "Enemy_RedBallBouncing";
    case TileObjectCode::Enemy_KillerRabbitoid:     return "Enemy_KillerRabbitoid";
    case TileObjectCode::Enemy_FireMonster:         return "Enemy_FireMonster";
    case TileObjectCode::Boss_DrProtonEp3:          return "Boss_DrProtonEp3";
    case TileObjectCode::Boss_DrProtonEp1:          return "Boss_DrProtonEp1";

    case TileObjectCode::Hazard_FlamethrowerRight:  return "Hazard_FlamethrowerRight";
    case TileObjectCode::Hazard_FlamethrowerLeft:   return "Hazard_FlamethrowerLeft";
    case TileObjectCode::Hazard_ForceFieldHoriz:    return "Hazard_ForceFieldHoriz";
    case TileObjectCode::Hazard_FanLeft:            return "Hazard_FanLeft";
    case TileObjectCode::Hazard_FanRight:           return "Hazard_FanRight";
    case TileObjectCode::Hazard_ForceFieldVert:     return "Hazard_ForceFieldVert";
    case TileObjectCode::Hazard_FallingAcmeSign:    return "Hazard_FallingAcmeSign";
    case TileObjectCode::Hazard_BlueReactor:        return "Hazard_BlueReactor";
    case TileObjectCode::Hazard_PopupSpikes:        return "Hazard_PopupSpikes";
    case TileObjectCode::Hazard_RedBallStatic:      return "Hazard_RedBallStatic";
    case TileObjectCode::Hazard_SpikesUp:           return "Hazard_SpikesUp";
    case TileObjectCode::Hazard_SpikesDown:         return "Hazard_SpikesDown";

    case TileObjectCode::Mech_Elevator:             return "Mech_Elevator";
    case TileObjectCode::Mech_ConveyorLeftStart:    return "Mech_ConveyorLeftStart";
    case TileObjectCode::Mech_ConveyorLeftEnd:      return "Mech_ConveyorLeftEnd";
    case TileObjectCode::Mech_ConveyorRightStart:   return "Mech_ConveyorRightStart";
    case TileObjectCode::Mech_ConveyorRightEnd:     return "Mech_ConveyorRightEnd";
    case TileObjectCode::Mech_Rocket:               return "Mech_Rocket";
    case TileObjectCode::Mech_FragileBridge:        return "Mech_FragileBridge";
    case TileObjectCode::Mech_ExtendableBridge:     return "Mech_ExtendableBridge";

    case TileObjectCode::Point_LevelExit:           return "Point_LevelExit";
    case TileObjectCode::Point_TeleporterA:         return "Point_TeleporterA";
    case TileObjectCode::Point_TeleporterB:         return "Point_TeleporterB";
    case TileObjectCode::Point_PlayerStart:         return "Point_PlayerStart";
    case TileObjectCode::Trigger_AccessCardSlot:    return "Trigger_AccessCardSlot";
    case TileObjectCode::Trigger_RobohandSlot:      return "Trigger_RobohandSlot";
    case TileObjectCode::Trigger_InfoMonitor:       return "Trigger_InfoMonitor";

    case TileObjectCode::Decor_WaterShimmer:        return "Decor_WaterShimmer";
    case TileObjectCode::Decor_FakeBrownSpikes:     return "Decor_FakeBrownSpikes";
    case TileObjectCode::Decor_RockLeft:            return "Decor_RockLeft";
    case TileObjectCode::Decor_RockRight:           return "Decor_RockRight";
    case TileObjectCode::Decor_RoundWindow:         return "Decor_RoundWindow";
    case TileObjectCode::Decor_WireMesh:            return "Decor_WireMesh";
    case TileObjectCode::Decor_BackdropWindowLeft:  return "Decor_BackdropWindowLeft";
    case TileObjectCode::Decor_BackdropWindowRight: return "Decor_BackdropWindowRight";
    case TileObjectCode::Decor_ProtonScreen:        return "Decor_ProtonScreen";
    }
    return "Unknown";
}

} // namespace duke::data
