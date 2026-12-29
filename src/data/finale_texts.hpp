#pragma once
// ============================================================================
// finale_texts.hpp - the texts of the episode finale scene (sub_1f2b7).
//
// Source: the strings in the data segment of DN1.EXE (ds:), the addresses
// are as in the original.
// The original (decomp/duke/inc):
//   sub_24c14  window sub_2466c(2, 9, 0), 4 lines (col 1) - Dr. Proton;
//   sub_24c74  window sub_2466c(2, 9, 0x0a), 4 lines (col 0x0b) - Duke;
//   sub_24cd5  window sub_2466c(2, 9, 0), 3 lines (col 1) - Dr. Proton;
//   sub_24d24  window sub_2466c(2, 9, 0x0a), 4 lines (col 0x0b) - Duke;
//   sub_24d85  window sub_2466c(2, 9, 0x0a), 3 lines (col 0x0b) - "I won it all";
//   sub_24e0b  window sub_2466c(7, 2, 7), 13 lines (col 8) - "TO BE CONTINUED";
//   sub_22d53  window sub_2466c(1, 0, 7), line row 1 col 7 - "Press ...".
// The geometry matches the intro dialogs (see data/menu_texts.hpp).
// ============================================================================

#include <cstddef>
#include <cstdint>

#include "data/menu_texts.hpp"

namespace duke::data {

// --- dialogs on the background of badguy.dnx / duke.dnx --------------------
inline constexpr int kFinaleWindowTopRow = 9;
inline constexpr int kFinaleWindowRows = 2;
inline constexpr int kFinaleBadguyPage = 0;    // window x = 0
inline constexpr int kFinaleDukePage = 0x0a;   // window x = 80
inline constexpr int kFinalePromptRow = 0x16;  // y = 176
inline constexpr int kFinaleBadguyPromptCol = 0x18; // x = 192
inline constexpr int kFinaleDukePromptCol = 0x22;   // x = 272

// sub_24c14: the first line of Dr. Proton (4 lines, col 1, rows 0x13..0x16).
inline constexpr MenuTextLine kFinaleBadguyLines1[] = {
    {0x13, 1, "You may have defeated me"}, // ds:0x4713
    {0x14, 1, "on Earth, but on the    "}, // ds:0x472C
    {0x15, 1, "Moon I can make plans   "}, // ds:0x4745
    {0x16, 1, "for my ulimate attack!  "}, // ds:0x475E
};

// sub_24c74: the first answer of Duke (4 lines, col 0x0b, rows 0x13..0x16).
inline constexpr MenuTextLine kFinaleDukeLines1[] = {
    {0x13, 0x0b, "Proton, you coward!  You"}, // ds:0x4777
    {0x14, 0x0b, "can run but you can't   "}, // ds:0x4790
    {0x15, 0x0b, "hide!                   "}, // ds:0x47A9
    {0x16, 0x0b, "                        "}, // ds:0x47C2
};

// sub_24cd5: the second line of Dr. Proton (3 lines, col 1, rows 0x13..0x15).
inline constexpr MenuTextLine kFinaleBadguyLines2[] = {
    {0x13, 1, "Once my forces are     "}, // ds:0x47DB
    {0x14, 1, "together, I'll be back "}, // ds:0x47F3
    {0x15, 1, "to rule Earth.         "}, // ds:0x480B
};

// sub_24d24: the second answer of Duke (4 lines, col 0x0b, rows 0x13..0x16).
inline constexpr MenuTextLine kFinaleDukeLines2[] = {
    {0x13, 0x0b, "Not if I can stop you "}, // ds:0x4823
    {0x14, 0x0b, "first...              "}, // ds:0x483A
    {0x15, 0x0b, "                      "}, // ds:0x4851
    {0x16, 0x0b, "     Here I come!     "}, // ds:0x4868
};

// sub_24d85: the branch without the boss data (ds:0xB9DC == 0), 3 lines.
inline constexpr MenuTextLine kFinaleWonLines[] = {
    {0x13, 0x0b, "I won it all!!!!!!!"}, // ds:0x487F
    {0x14, 0x0b, "         "},          // ds:0x4893
    {0x15, 0x0b, ""},                   // ds:0x489D
};

// --- sub_24e0b: the "TO BE CONTINUED" screen --------------------------------
inline constexpr int kFinaleFinalPage = 7;       // window x = 56
inline constexpr int kFinaleFinalTopRow = 2;     // window y = 32
inline constexpr int kFinaleFinalRows = 7;       // up to y = 144
inline constexpr int kFinaleFinalCol = 8;        // si + 1
inline constexpr int kFinaleFinalPromptCol = 0x1f; // si + 0x18
inline constexpr int kFinaleFinalPromptRow = 0x12;

inline constexpr MenuTextLine kFinaleFinalLines[] = {
    { 5, 8, "     TO BE CONTINUED     "}, // ds:0x48D9
    { 6, 8, "------------------------"}, // ds:0x48F3
    { 8, 8, "In episode two, Duke     "}, // ds:0x490C
    { 9, 8, "rockets to the moon to   "}, // ds:0x4926
    {10, 8, "infiltrate Dr. Proton's  "}, // ds:0x4940
    {11, 8, "massive lunar fortress.  "}, // ds:0x495A
    {12, 8, "                         "}, // ds:0x4974
    {13, 8, "Continue your adventure  "}, // ds:0x498E
    {14, 8, "in \"Mission: Moonbase\",  "}, // ds:0x49A8
    {15, 8, "where you'll encounter:  "}, // ds:0x49C2
    {16, 8, "New levels, new puzzles,"}, // ds:0x49DC
    {17, 8, "new graphics, and more   "}, // ds:0x49F5
    {18, 8, "non-stop action.         "}, // ds:0x4A0F
};

// --- the final Ordering information screens (sub_20bd4 / sub_20d71) --------
// After "TO BE CONTINUED" the original shows the same ordering pages as the
// menu; the hint sub_23150(0x27, 0x18) is in the bottom-right corner.
inline constexpr int kFinaleOrderingPromptCol = 0x27;
inline constexpr int kFinaleOrderingPromptRow = 0x18;

// --- sub_22d53: the intermission wait-timer message -----------------------
inline constexpr int kFinaleIdlePage = 7;
inline constexpr int kFinaleIdleTopRow = 0;
inline constexpr int kFinaleIdleRows = 1;
inline constexpr int kFinaleIdleTextRow = 1;
inline constexpr int kFinaleIdleTextCol = 7;
inline constexpr const char* kFinaleIdleKeyText = "      Press any key.    "; // ds:0x38B9
inline constexpr const char* kFinaleIdleButtonText = "     Press a button..   "; // ds:0x38A0

} // namespace duke::data
