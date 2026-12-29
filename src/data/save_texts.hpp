#pragma once
// ============================================================================
// save_texts.hpp - the texts and the geometry of the M10 dialogs (pause,
// hints, sound, the help menu, the save/restore).
//
// Source: the strings in the data segment of DN1.EXE (ds:), the addresses
// are as in the original.
// Geometry:
//   sub_2466c  a window of the border tiles: x = page * 8, the top
//              top_row * 16, the height rows + 1 tile
//              (screens::draw_window);
//   sub_24096  a line: the column/row in the 8x8 character cells (the column
//              = si = page for most of the dialogs; in the game page = 2 ->
//              col 2, the window x 16, in the menu page = 7 -> col 7, the
//              window x 56);
//   sub_23150  the cursor hint: col/row in the 8x8 character cells, for the
//              dialogs of the page page the column = page + 0x18 (or
//              page + 0x14).
// The columns below are written for page = 2; when drawing in the menu
// (page = 7) page - 2 is added (screens::draw_window receives
// x = page * 8).
// ============================================================================

#include <cstddef>
#include <cstdint>

#include "data/menu_texts.hpp"

namespace duke::data {

// --- sub_21ad2(2): "Game PAUSED." (the P key, the scan code 0x19) ----------
inline constexpr int kPauseWindowTopRow = 3;
inline constexpr int kPauseWindowRows = 1;
inline constexpr MenuTextLine kPauseLines[] = {
    { 7, 2, "       Game PAUSED. "}, // ds:0x2FB0
};
inline constexpr int kPausePromptCol = 0x1a; // page + 0x18
inline constexpr int kPausePromptRow = 0x08;

// --- sub_219d0(2): "Hint toggle" (the H key, the scan code 0x23) -----------
inline constexpr int kHintWindowTopRow = 3;
inline constexpr int kHintWindowRows = 2;
inline constexpr MenuTextLine kHintTitleLine = { 7, 2, "       Hint toggle "}; // ds:0x2F71
inline constexpr MenuTextLine kHintOnLine    = { 9, 2, "     Hint mode is ON"}; // ds:0x2F85
inline constexpr MenuTextLine kHintOffLine   = { 9, 2, "     Hint mode is OFF"}; // ds:0x2F9A
inline constexpr int kHintPromptCol = 0x1a; // page + 0x18
inline constexpr int kHintPromptRow = 0x0a;

// --- sub_21938(2): "Sound toggle" (the S key, the scan code 0x1F) ----------
inline constexpr int kSoundWindowTopRow = 3;
inline constexpr int kSoundWindowRows = 2;
inline constexpr MenuTextLine kSoundTitleLine = { 7, 2, "       Sound toggle"}; // ds:0x2F32
inline constexpr MenuTextLine kSoundOnLine    = { 9, 2, "     The sound is ON"}; // ds:0x2F46
inline constexpr MenuTextLine kSoundOffLine   = { 9, 2, "     The sound is OFF"}; // ds:0x2F5B
inline constexpr int kSoundPromptCol = 0x1a; // page + 0x18
inline constexpr int kSoundPromptRow = 0x0a;

// --- sub_10cee(2): "DUKE HELP MENU" (the F1 key, the scan code 0x3B) -------
inline constexpr int kHelpWindowTopRow = 1;
inline constexpr int kHelpWindowRows = 5;
inline constexpr MenuTextLine kHelpMenuLines[] = {
    { 4, 2, "      DUKE HELP MENU"},  // ds:0x340F
    { 5, 2, "      --------------"},  // ds:0x3424
    { 7, 2, "      S)ave a game"},     // ds:0x3439
    { 8, 2, "      I)nstructions"},    // ds:0x344C
    { 9, 2, "      G)ame Setup"},      // ds:0x3460
    {10, 2, "      H)igh scores"},     // ds:0x3472
    {11, 2, "    F10) Restart Level"}, // ds:0x3485
};
inline constexpr int kHelpPromptCol = 0x1a; // page + 0x18
inline constexpr int kHelpPromptRow = 0x0c;

// --- sub_21b21(2): the choice of the save slot ------------------------------
inline constexpr int kSaveSlotWindowTopRow = 3;
inline constexpr int kSaveSlotWindowRows = 2;
inline constexpr MenuTextLine kSaveSlotLines[] = {
    { 7, 2, "      Save a game.      "}, // ds:0x2FC5
    { 8, 2, "    Which game number   "}, // ds:0x2FDE
    { 9, 2, "  do you want to save?  "}, // ds:0x2FF7
    {10, 2, "      Choose (1-9):     "}, // ds:0x3010
};
inline constexpr int kSaveSlotPromptCol = 0x16; // page + 0x14
inline constexpr int kSaveSlotPromptRow = 0x0a;

// --- sub_21b8d(7): the choice of the restore slot (on top of the menu) -----
inline constexpr int kRestoreSlotWindowTopRow = 3;
inline constexpr int kRestoreSlotWindowRows = 2;
inline constexpr MenuTextLine kRestoreSlotLines[] = {
    { 7, 2, "      Restore a game.   "}, // ds:0x3029
    { 8, 2, "    Which game number   "}, // ds:0x3042
    { 9, 2, "  do you want to load?  "}, // ds:0x305B
    {10, 2, "      Choose (1-9):     "}, // ds:0x3074
};
inline constexpr int kRestoreSlotPromptCol = 0x16; // page + 0x14
inline constexpr int kRestoreSlotPromptRow = 0x0a;

// --- sub_21619: "Your game is SAVED." ---------------------------------------
inline constexpr int kSaveOkWindowTopRow = 3;
inline constexpr int kSaveOkWindowRows = 1;
inline constexpr MenuTextLine kSaveOkLines[] = {
    { 7, 3, "   Your game is SAVED.  "}, // ds:0x2D0C
    { 8, 3, "      Press ENTER:      "}, // ds:0x2D25
};
inline constexpr int kSaveOkPromptCol = 0x1a;
inline constexpr int kSaveOkPromptRow = 0x08;

// --- sub_21677: "Incorrect number. / Your game was NOT saved." --------------
inline constexpr int kSaveFailWindowTopRow = 3;
inline constexpr int kSaveFailWindowRows = 2;
inline constexpr MenuTextLine kSaveFailLines[] = {
    { 7, 3, "   Incorrect number.    "}, // ds:0x2D3E
    { 8, 3, "Your game was NOT saved."}, // ds:0x2D57
    { 9, 3, "                        "}, // ds:0x2D70
    {10, 3, "      Press ENTER:      "}, // ds:0x2D89
};
inline constexpr int kSaveFailPromptCol = 0x1a;
inline constexpr int kSaveFailPromptRow = 0x0a;

// --- sub_22490(2): "You can only save a game in the main hallways." ---------
inline constexpr int kSaveNotAllowedWindowTopRow = 2;
inline constexpr int kSaveNotAllowedWindowRows = 2;
inline constexpr MenuTextLine kSaveNotAllowedLines[] = {
    { 6, 2, " You can only save a game"}, // ds:0x3564
    { 7, 2, "  in the main hallways."},    // ds:0x357E
};
inline constexpr int kSaveNotAllowedPromptCol = 0x1a; // page + 0x18
inline constexpr int kSaveNotAllowedPromptRow = 0x07;

// --- sub_21dc6: "RESTART the level(Y/N)?" (F10) -----------------------------
inline constexpr int kRestartWindowTopRow = 1;
inline constexpr int kRestartWindowRows = 1;
inline constexpr MenuTextLine kRestartLines[] = {
    { 3, 3, "Are you sure you want to"}, // ds:0x3123
    { 4, 3, "RESTART the level(Y/N)? "}, // ds:0x313C
};
inline constexpr int kRestartPromptCol = 0x1a;
inline constexpr int kRestartPromptRow = 0x04;

// --- sub_109fa: GAME SETUP (page 2 in the game / 7 in the menu) -------------
inline constexpr int kGameSetupWindowTopRow = 2;
inline constexpr int kGameSetupWindowRows = 4;
inline constexpr MenuTextLine kGameSetupLines[] = {
    { 6, 2, "        GAME SETUP"},  // ds:0x30BF
    { 8, 2, "      J)oystick mode"}, // ds:0x30D2
    { 9, 2, "      K)eyboard mode"}, // ds:0x30E7
    {10, 2, "      S)ound toggle"},  // ds:0x30FC
    {11, 2, "      H)int toggle"},   // ds:0x3110
};
inline constexpr int kGameSetupPromptCol = 0x1a; // page + 0x18
inline constexpr int kGameSetupPromptRow = 0x0c;

// --- sub_22a7d: "Game not found!!" (the window sub_2466c(1, 2, 7)) ---------
// sub_24096(ds:0x37D7, row 5, col 7): the line at row 5, the column = page
// (7, x = 56 - the left edge of the window, the leading 5 spaces center the
// text).
inline constexpr int kNotFoundWindowTopRow = 2;
inline constexpr int kNotFoundWindowRows = 1;
inline constexpr MenuTextLine kNotFoundLines[] = {
    { 5, 2, "     Game not found!!"}, // ds:0x37D7 (col = page: 2 + (7-2) = 7)
};

// --- M12: sub_227c1/sub_224db: the "Instructions" screen from the help menu
// (F1 -> I)
// The window sub_23638(page): x = page*8, top_row = 1, rows = 9. The title
// - sub_24096(row 3, col = page, ds:0x376C); the lines sub_224DB -
// rows 4..20, col = page+1; the hint sub_23150(col = 0x1A, row = 0x14).
inline constexpr int kInstructionsWindowTopRow = 1;
inline constexpr int kInstructionsWindowRows = 9;
inline constexpr MenuTextLine kInstructionsTitleLine = { 3, 2, "       Instructions "}; // ds:0x376C
inline constexpr int kInstructionsFirstRow = 4;
inline constexpr const char* kInstructionsLines[] = {
    "Important Keys:         ", // ds:0x3596
    "  CTRL - Jump           ", // ds:0x35AF
    "  ALT  - Fire           ", // ds:0x35C8
    "  Cursor Keys - Move Man", // ds:0x35E1
    "  Up Cursor - Action Key", // ds:0x35FA
    "                        ", // ds:0x3613
    "Change keys by choosing ", // ds:0x362C
    "option \"K\" in HELP MENU.", // ds:0x3645
    "                        ", // ds:0x365E
    "  \"S\" - Toggle Sound    ", // ds:0x3677
    "  \"H\" - Toggle Hint Mode", // ds:0x3690
    "  F10 - Restart Level   ", // ds:0x36A9
    "  ESC - Quit Game       ", // ds:0x36C2
    "  \"<\" - Decrease Speed  ", // ds:0x36DB
    "  \">\" - Increase Speed  ", // ds:0x36F4
    "                        ", // ds:0x370D
    "     Press any key.     ", // ds:0x3726
};
inline constexpr int kInstructionsPromptCol = 0x1A;
inline constexpr int kInstructionsPromptRow = 0x14;

// --- M12: sub_248e9/sub_24b83/sub_2222d: "KEYBOARD MODE" (Game Setup -> K) -
// The window sub_2466c(page, 3, 7): x = page*8, top_row = 3, rows = 7.
// The title row 7 col = page (ds:0x468C); the action labels rows 9..14,
// col = page+1 (ds:0x46A0..0x4704); the key names - col = page+0x11;
// the hint lines rows 15,16,20 col = page+1 (ds:0x4516/0x452B/0x4538);
// the cursor sub_23150(col = page+0x0E, row = 0x10).
inline constexpr int kKeyRemapWindowTopRow = 3;
inline constexpr int kKeyRemapWindowRows = 7;
inline constexpr MenuTextLine kKeyRemapHeaderLine = { 7, 2, "      KEYBOARD MODE"}; // ds:0x468C
// The columns are written for page = 2 (the game/the help menu); when
// drawing in the menu (page = 7) page - 2 is added.
inline constexpr MenuTextLine kKeyRemapLabels[] = {
    {  9, 3, "  1.  Up     :"}, // ds:0x46B9 (col = page+1)
    { 10, 3, "  2.  Down   :"}, // ds:0x46C8
    { 11, 3, "  3.  Left   :"}, // ds:0x46D7
    { 12, 3, "  4.  Right  :"}, // ds:0x46E6
    { 13, 3, "  5.  Fire   :"}, // ds:0x46F5
    { 14, 3, "  6.  Jump   :"}, // ds:0x4704
};
inline constexpr int kKeyRemapNameColBase = 0x13; // page(2) + 0x11
inline constexpr MenuTextLine kKeyRemapPromptLine1 = { 15, 3, "Modify which action?"}; // ds:0x4516
inline constexpr MenuTextLine kKeyRemapPromptLine2 = { 16, 3, "choose(1-6):"};        // ds:0x452B
inline constexpr MenuTextLine kKeyRemapPromptLine3 = { 20, 3, "  Press 'ESC' to exit."}; // ds:0x4538
inline constexpr int kKeyRemapPromptColBase = 0x10; // page(2) + 0x0E
inline constexpr int kKeyRemapPromptRow = 0x10;

// The lines of the new-key capture mode (rows 18/19, col = page+1):
// ds:0x454F/0x4567 (UP), 0x4582/0x459C (DOWN), 0x45B7/0x45D1 (LEFT),
// 0x45EC/0x4607 (RIGHT), 0x4622/0x463C (FIRE), 0x4657/0x4671 (JUMP).
inline constexpr const char* kKeyRemapActionLines[6][2] = {
    {"Modifying UP.          ", "  Hit new key:            "},
    {"Modifying DOWN.          ", "  Hit new key:            "},
    {"Modifying LEFT.          ", "  Hit new key:            "},
    {"Modifying RIGHT.         ", "  hit new key:            "},
    {"Modifying FIRE.          ", "  Hit new key:            "},
    {"Modifying JUMP.          ", "  Hit new key:            "},
};
inline constexpr int kKeyRemapActionLineRow0 = 18; // row 0x12
inline constexpr int kKeyRemapCapturePromptColBase = 0x12; // page(2) + 0x10
inline constexpr int kKeyRemapCapturePromptRow = 0x13;

// The table of the key names ds:0x00A1 (stride 7 bytes per the PC set 1 scan
// code).
// The values are as in the EXE data (the arrows are the control codes
// 0x16/0x18/0x19/0x1B, which FONT1 draws as the arrow glyphs).
inline constexpr const char* kKeyNames[] = {
    /*0x00*/ "NULL", /*0x01*/ "ESC",  /*0x02*/ "1",    /*0x03*/ "2",
    /*0x04*/ "3",    /*0x05*/ "4",    /*0x06*/ "5",    /*0x07*/ "6",
    /*0x08*/ "7",    /*0x09*/ "8",    /*0x0A*/ "9",    /*0x0B*/ "0",
    /*0x0C*/ "-",    /*0x0D*/ "=",    /*0x0E*/ "BKSP", /*0x0F*/ "TAB",
    /*0x10*/ "Q",    /*0x11*/ "W",    /*0x12*/ "E",    /*0x13*/ "R",
    /*0x14*/ "T",    /*0x15*/ "Y",    /*0x16*/ "U",    /*0x17*/ "I",
    /*0x18*/ "O",    /*0x19*/ "P",    /*0x1A*/ " ",    /*0x1B*/ " ",
    /*0x1C*/ "ENTR", /*0x1D*/ "CTRL", /*0x1E*/ "A",    /*0x1F*/ "S",
    /*0x20*/ "D",    /*0x21*/ "F",    /*0x22*/ "G",    /*0x23*/ "H",
    /*0x24*/ "J",    /*0x25*/ "K",    /*0x26*/ "L",    /*0x27*/ ";",
    /*0x28*/ "\"",   /*0x29*/ " ",    /*0x2A*/ "LSHFT",/*0x2B*/ " ",
    /*0x2C*/ "Z",    /*0x2D*/ "X",    /*0x2E*/ "C",    /*0x2F*/ "V",
    /*0x30*/ "B",    /*0x31*/ "N",    /*0x32*/ "M",    /*0x33*/ " ",
    /*0x34*/ " ",    /*0x35*/ "?",    /*0x36*/ "RSHFT",/*0x37*/ "PRTSC",
    /*0x38*/ "ALT",  /*0x39*/ "SPACE",/*0x3A*/ "CAPLK",/*0x3B*/ "F1",
    /*0x3C*/ "F2",   /*0x3D*/ "F3",   /*0x3E*/ "F4",   /*0x3F*/ "F5",
    /*0x40*/ "F6",   /*0x41*/ "F7",   /*0x42*/ "F8",   /*0x43*/ "F9",
    /*0x44*/ "F10",  /*0x45*/ "NUMLK",/*0x46*/ "SCRLK",/*0x47*/ "HOME",
    /*0x48*/ "\x18", /*0x49*/ "PGUP", /*0x4A*/ "-",    /*0x4B*/ "\x1B",
    /*0x4C*/ "5",    /*0x4D*/ "\x16", /*0x4E*/ "+",    /*0x4F*/ "END",
    /*0x50*/ "\x19", /*0x51*/ "PGDN", /*0x52*/ "INS",  /*0x53*/ "DEL",
};
inline constexpr size_t kKeyNameCount = std::size(kKeyNames);

} // namespace duke::data
