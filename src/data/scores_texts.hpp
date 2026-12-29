#pragma once
// ============================================================================
// scores_texts.hpp - the M9 texts: the high-score table, the name entry,
// Game Over (screen suffix 000).
//
// Source: the strings in the data segment of DN1.EXE, the ds: addresses are
// as in the original; the position on the screen is the calls of sub_24096
// (row/column in the 8x8 character cells, x = col * 8, y = row * 8, the
// FONT1+FONT2 font - FontId::Game).
//
// Correspondence to the functions of the original:
//   sub_22620  the high-score table (8 lines)            -> kHighScoresTitle/Dot
//   sub_22cd7  the name-entry dialog (sub_11298)        -> kHighScoreEntryLines
//   sub_2457a  the "You have died" screen (Game Over)     -> kGameOverLines
// ============================================================================

#include <cstdint>

#include "data/menu_texts.hpp"

namespace duke::data {

// sub_22620: the high-score table title (di=7 -> col 9, row 3).
inline constexpr const char* kHighScoresTitle = " --- HIGH  SCORES ---"; // ds:0x373F

// sub_22620: the "dot" separator after the place number (col 10).
inline constexpr const char* kHighScoresDot = "."; // ds:0x3755

// sub_22620: the geometry of the high-score table (di = 7, sub_23638(7) -
// a window of 9 tiles high from row 1, x = 56):
//   the title           : col = di + 2 = 9,  row = 3
//   the place (si+1)    : col = di + 2 = 9,  row = si*2 + 5
//   the dot             : col = di + 3 = 10, row = si*2 + 5
//   the score           : col = di + 6 = 13, row = si*2 + 5
//   the name            : col = di + 14 = 21, row = si*2 + 5
inline constexpr int kHighScoresWindowTopRow = 1;
inline constexpr int kHighScoresWindowRows = 9;
inline constexpr int kHighScoresTitleCol = 9;
inline constexpr int kHighScoresTitleRow = 3;
inline constexpr int kHighScoresFirstRow = 5;
inline constexpr int kHighScoresPlaceCol = 9;
inline constexpr int kHighScoresDotCol = 10;
inline constexpr int kHighScoresScoreCol = 13;
inline constexpr int kHighScoresNameCol = 21;
inline constexpr int kHighScoresRows = 8; // sub_11298/sub_22620: only 0..7

// sub_22cd7: the name-entry dialog (sub_11298: sub_2466c(5, 2, 7) - a window
// of 5 tiles high from row 2). The lines are col 8, row 5..13.
inline constexpr MenuTextLine kHighScoreEntryLines[] = {
    { 5, 8, "       High Score       "}, // ds:0x37F1
    { 6, 8, "------------------------"}, // ds:0x380A
    { 7, 8, "                        "}, // ds:0x3823
    { 8, 8, "Enter your name into the"}, // ds:0x383C
    { 9, 8, "Duke Nukum Hame of FAME."}, // ds:0x3855
    {11, 8, "       ----------       "}, // ds:0x386E
    {13, 8, " Press ENTER when done. "}, // ds:0x3887
};

// sub_111e4: the name entry - line 11 (row = bp+10 = 0x0b). The base
// bp+12 = 0x0e (14), but the character i is drawn AFTER the increment of si:
// col = bp+12 + (i+1), that is the first character lands in column 15 - on
// the field of dashes of line 11 (ds:0x386e: "       ----------       ",
// col 8 + 7 = 15). The cursor sub_23150 stands at the place of the next
// character: col = 15 + len (bp+12 + si + 1).
inline constexpr int kNameEntryRow = 11;
inline constexpr int kNameEntryCol = 15;
inline constexpr int kNameEntryPromptCol = 15;
inline constexpr int kNameMaxLen = 10; // the 11-byte buffer ds:0x5008 + i*11

// sub_2457a: the Game Over screen (sub_2466c(2, 1, 2) - a window from row 1,
// x = 16). The lines are col 3, row 3..6.
inline constexpr MenuTextLine kGameOverLines[] = {
    {3, 3, "     You have died."}, // ds:0x4436
    {4, 3, "Bringing you back to the"}, // ds:0x444A
    {5, 3, "   last main hallway."}, // ds:0x4463
    {6, 3, "      Press ENTER:"}, // ds:0x4479
};
inline constexpr int kGameOverWindowX = 16; // sub_2466c(..., page=2): 2*8
inline constexpr int kGameOverWindowTopRow = 1;
inline constexpr int kGameOverWindowRows = 2;
// sub_23150(0x1a, 6): col 26, row 6.
inline constexpr int kGameOverPromptCol = 0x1a;
inline constexpr int kGameOverPromptRow = 6;

// sub_245fe(2): the quit dialog (the window sub_2466c(1, 5, 2)).
inline constexpr int kGameQuitWindowX = 16; // page=2 -> 2*8
inline constexpr int kGameQuitWindowTopRow = 5;
inline constexpr int kGameQuitWindowRows = 1;
// The text: col = si + 1 = 3, row 11/12; the hint: col = si + 0x10 = 18, row 12.
inline constexpr MenuTextLine kGameQuitLines[] = {
    {11, 3, "Are you sure you want to"}, // ds:0x44D7
    {12, 3, "         quit?          "}, // ds:0x44F0
};
inline constexpr int kGameQuitPromptCol = 0x12; // si + 0x10 = 18
inline constexpr int kGameQuitPromptRow = 0x0c; // 12

// sub_22620 -> sub_23150(0x1f, 0x14): the high-score table hint.
inline constexpr int kHighScoresPromptCol = 0x1f;
inline constexpr int kHighScoresPromptRow = 0x14;

} // namespace duke::data
