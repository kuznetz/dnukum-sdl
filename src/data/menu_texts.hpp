#pragma once
// ============================================================================
// menu_texts.hpp - the texts of the original frontend (screen suffix 000).
//
// Source: the strings in the data segment of DN1.EXE (ds:0x168D..0x2E00),
// the position on the screen is the calls of sub_24096: row/column in the
// 8x8 character cells (x = col * 8, y = row * 8, the FONT1/FONT2 font,
// 40 characters per line).
//
// Correspondence to the functions of the original:
//   sub_2419e  the main menu (13 lines, column 7) -> kMainMenuLines
//   sub_20bd4  Ordering information, page 1        -> kOrderingPage1
//   sub_20d71  Ordering information, page 2        -> kOrderingPage2
//   sub_20f0c  Instructions/The Story, 5 pages     -> kStoryPages
//   sub_245fe  the "Are you sure you want to" dialog    -> kQuitConfirmLines
//   sub_216f9  "This option will be available..."   -> kNoUserDemoLines
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <iterator> // std::size

namespace duke::data {

struct MenuTextLine {
    uint8_t row;       // the screen row (y = row * 8)
    uint8_t col;       // the column (x = col * 8)
    const char* text;  // the line from ds: (exactly 40 characters or less)
};

struct MenuTextPage {
    const MenuTextLine* lines;
    size_t count;
};

// The main menu (sub_2419e; the call from sub_10e0f with column 7):
inline constexpr MenuTextLine kMainMenuLines[] = {
    { 6, 7, "      DUKE MAIN MENU"}, // ds:0x41C1
    { 7, 7, "      --------------"}, // ds:0x41D6
    { 9, 7, "   S)tart a new game"}, // ds:0x41EB
    {10, 7, "   R)estore an old game"}, // ds:0x4200
    {11, 7, "   I)nstructions"}, // ds:0x4218
    {12, 7, "   O)rdering information"}, // ds:0x4229
    {13, 7, "   G)ame setup"}, // ds:0x4242
    {14, 7, "   H)igh scores"}, // ds:0x4251
    {15, 7, "   P)reviews/Main Demo!"}, // ds:0x4261
    {16, 7, "   V)iew user demo"}, // ds:0x4279
    {17, 7, "   T)itle screen"}, // ds:0x428C
    {18, 7, "   C)redits"}, // ds:0x429D
    {19, 7, "   Q)uit to DOS"}, // ds:0x42A9
};

// The quit confirmation dialog (sub_245fe, column 8):
inline constexpr MenuTextLine kQuitConfirmLines[] = {
    {11, 8, "Are you sure you want to"}, // ds:0x44D7
    {12, 8, "         quit?          "}, // ds:0x44F0
};

// The message instead of USERDEMO (sub_216f9, column 8):
inline constexpr MenuTextLine kNoUserDemoLines[] = {
    { 7, 8, "This option will be     "}, // ds:0x2DA2
    { 8, 8, "available after you play"}, // ds:0x2DBB
    { 9, 8, "the first level.        "}, // ds:0x2DD4
    {10, 8, "      Press ENTER:      "}, // ds:0x2DED
};

// Ordering information, page 1 (sub_20bd4):
inline constexpr MenuTextLine kOrderingPage1[] = {
    { 0, 0, "          ORDERING INFORMATION          "}, // ds:0x168D
    { 2, 0, "      Duke Nukum consists of three      "}, // ds:0x16B6
    { 3, 0, "    unique and challenging episodes!    "}, // ds:0x16DF
    { 4, 0, "                                        "}, // ds:0x1708
    { 5, 0, " Episode ONE:    Shrapnel City          "}, // ds:0x1731
    { 6, 0, " Episode TWO:    Mission: Moonbase      "}, // ds:0x175A
    { 7, 0, " Episode THREE:  Trapped in the Future! "}, // ds:0x1783
    { 8, 0, "                                        "}, // ds:0x17AC
    { 9, 0, "  You can order each episode for $15.   "}, // ds:0x17D5
    {10, 0, "  Or for only $30, you'll receive all   "}, // ds:0x17FE
    {11, 0, "     three episodes, and also get:      "}, // ds:0x1827
    {12, 0, "                                        "}, // ds:0x1850
    {13, 0, " 1) The \"Secret Hints and Tips\" sheet!  "}, // ds:0x1879
    {14, 0, " 2) A \"Cheat Mode\" password that will   "}, // ds:0x18A2
    {15, 0, "    give you FULL FIREPOWER and ALL THE "}, // ds:0x18CB
    {16, 0, "    KEYS to each level!                 "}, // ds:0x18F4
    {17, 0, " 3) Several HOT new bonus games!        "}, // ds:0x191D
    {18, 0, "                                        "}, // ds:0x1946
    {19, 0, "   Each episode is set in an entirely   "}, // ds:0x196F
    {20, 0, " new location, with exciting challenges "}, // ds:0x1998
    {21, 0, " and of course, more adventure than any "}, // ds:0x19C1
    {22, 0, "       human can possibly handle!       "}, // ds:0x19EA
    {24, 0, "  Press any key for more information... "}, // ds:0x1A13
};

// Ordering information, page 2 (sub_20d71):
inline constexpr MenuTextLine kOrderingPage2[] = {
    { 0, 0, "          ORDERING INFORMATION          "}, // ds:0x1A3C
    { 2, 0, "  Order NOW by sending a check or money "}, // ds:0x1A65
    { 3, 0, "   order for $30 (add $3 shipping) to:  "}, // ds:0x1A8E
    { 4, 0, "                                        "}, // ds:0x1AB7
    { 5, 0, "            Apogee Software             "}, // ds:0x1AE0
    { 6, 0, "            P.O. Box 476389             "}, // ds:0x1B09
    { 7, 0, "         Garland, TX  75047  (USA)      "}, // ds:0x1B32
    { 8, 0, "                                        "}, // ds:0x1B5B
    { 9, 0, "  Order NOW toll free:  1-800-852-5659  "}, // ds:0x1B84
    {10, 0, "    (Visa and MasterCard accepted!)     "}, // ds:0x1BAD
    {11, 0, "                                        "}, // ds:0x1BD6
    {12, 0, "   Specify disk size:  5.25\" or 3.5\".   "}, // ds:0x1BFF
    {13, 0, "                                        "}, // ds:0x1C28
    {14, 0, "  Foreign orders: Please read the file  "}, // ds:0x1C51
    {15, 0, "    FOREIGN.DOC to place your order.    "}, // ds:0x1C7A
    {16, 0, "                                        "}, // ds:0x1CA3
    {17, 0, " Order today and continue your exciting "}, // ds:0x1CCC
    {18, 0, " adventures as Duke Nukum.  Once again, "}, // ds:0x1CF5
    {19, 0, "  for $33 (including shipping) you'll   "}, // ds:0x1D1E
    {20, 0, "  get all three updated episodes, the   "}, // ds:0x1D47
    {21, 0, "     cheat mode, and the hints and      "}, // ds:0x1D70
    {22, 0, "       tricks sheet.  Thank you!        "}, // ds:0x1D99
    {24, 0, "             Press any key.             "}, // ds:0x1DC2
};

// Instructions/The Story, page 1 (sub_20f0c):
inline constexpr MenuTextLine kStoryPage1[] = {
    { 0, 0, "                THE STORY               "}, // ds:0x1DEB
    { 2, 0, "The year is 1997.  Doctor Proton and his"}, // ds:0x1E14
    { 3, 0, " army of Techbots have taken control of "}, // ds:0x1E3D
    { 4, 0, "Earth's largest city.   Once a respected"}, // ds:0x1E66
    { 5, 0, "    genius and scientist, Dr. Proton    "}, // ds:0x1E8F
    { 6, 0, " (he changed his name from Blunderwitz  "}, // ds:0x1EB8
    { 7, 0, " early in his career) decided he could  "}, // ds:0x1EE1
    { 8, 0, "   rule Earth with a new world order.   "}, // ds:0x1F0A
    { 9, 0, "                                        "}, // ds:0x1F33
    {10, 0, "After a terrible radiation accident that"}, // ds:0x1F5C
    {11, 0, " altered his brain,  Dr. Proton took to "}, // ds:0x1F85
    {12, 0, "  the underworld and developed an army  "}, // ds:0x1FAE
    {13, 0, " of advanced robots -- called Techbots. "}, // ds:0x1FD7
    {14, 0, "  The Techbots are extremely dangerous, "}, // ds:0x2000
    {15, 0, " and guard Dr. Proton's secret hideout. "}, // ds:0x2029
    {16, 0, "    Every attempt by the military to    "}, // ds:0x2052
    {17, 0, " overcome Dr. Proton ended in disaster. "}, // ds:0x207B
    {18, 0, "   It seems Dr. Proton's plan to rule   "}, // ds:0x20A4
    {19, 0, "        Earth is well underway...       "}, // ds:0x20CD
    {24, 0, "             Press any key.             "}, // ds:0x20F6
};

// Instructions/The Story, page 2 (sub_20f0c):
inline constexpr MenuTextLine kStoryPage2[] = {
    { 0, 0, "                THE STORY               "}, // ds:0x211F
    { 2, 0, "   Self-proclaimed hero Duke Nukum is   "}, // ds:0x2148
    { 3, 0, "   Earth's final chance. Hired by the   "}, // ds:0x2171
    { 4, 0, "    CIA, Duke has orders to stop Dr.    "}, // ds:0x219A
    { 5, 0, "    Proton and rid the world of this    "}, // ds:0x21C3
    { 6, 0, "  latest madman.  Armed only with his   "}, // ds:0x21EC
    { 7, 0, "  pistol and his can-do attitude, Duke  "}, // ds:0x2215
    { 8, 0, "  is the one person who might stand a   "}, // ds:0x223E
    { 9, 0, "            chance of success.          "}, // ds:0x2267
};

// Instructions/The Story, page 3 (sub_20f0c):
inline constexpr MenuTextLine kStoryPage3[] = {
    { 0, 0, "           KEYBOARD CONTROLS            "}, // ds:0x2290
    { 1, 0, "                                        "}, // ds:0x22B9
    { 2, 0, " The following keys control Duke:       "}, // ds:0x22E2
    { 3, 0, "   LEFT ARROW  - Move Left              "}, // ds:0x230B
    { 4, 0, "   RIGHT ARROW - Move Right             "}, // ds:0x2334
    { 5, 0, "   CTRL        - Jump Upward            "}, // ds:0x235D
    { 6, 0, "   ALT         - Fire Nuclear Pistol    "}, // ds:0x2386
    { 7, 0, "                                        "}, // ds:0x23AF
    { 8, 0, " The UP ARROW is the ACTION KEY, which  "}, // ds:0x23D8
    { 9, 0, " will enable Duke to:                   "}, // ds:0x2401
    {10, 0, "                                        "}, // ds:0x242A
    {11, 0, "   1) Activate elevators, teleporters,  "}, // ds:0x2453
    {12, 0, "      and time machines.                "}, // ds:0x247C
    {13, 0, "   2) Read notes or monitors.           "}, // ds:0x24A5
    {14, 0, "   3) Open doors.                       "}, // ds:0x24CE
    {15, 0, "   4) Insert access cards, keys, and    "}, // ds:0x24F7
    {16, 0, "      other useful objects.             "}, // ds:0x2520
    {17, 0, "                                        "}, // ds:0x2549
    {18, 0, " Note: When Duke has the grappling      "}, // ds:0x2572
    {19, 0, " hooks the UP ARROW will swing him      "}, // ds:0x259B
    {20, 0, " above a ledge if there is room.        "}, // ds:0x25C4
    {21, 0, "                                        "}, // ds:0x25ED
    {22, 0, " Keyboard controls can be altered       "}, // ds:0x2616
    {23, 0, " within the \"Game Setup\" menu option.   "}, // ds:0x263F
    {24, 0, "             Press any key.             "}, // ds:0x2668
};

// Instructions/The Story, page 4 (sub_20f0c):
inline constexpr MenuTextLine kStoryPage4[] = {
    { 0, 0, "         IMPORTANT INFORMATION          "}, // ds:0x2691
    { 2, 0, "Duke Nukum needs food and soft drinks   "}, // ds:0x26BA
    { 3, 0, "to keep him healthy!  Grab all the food "}, // ds:0x26E3
    { 4, 0, "and drinks you can find (sometimes      "}, // ds:0x270C
    { 5, 0, "hidden in boxes).                       "}, // ds:0x2735
    { 7, 0, "Duke is armed with a CIA prototype      "}, // ds:0x275E
    { 8, 0, "Nuclear Pistol, which has proved to be  "}, // ds:0x2787
    { 9, 0, "extremely powerful in field tests. Let's"}, // ds:0x27B0
    {10, 0, "hope it works in an actual mission!     "}, // ds:0x27D9
    {12, 0, "Dr. Proton has built several nuclear    "}, // ds:0x2802
    {13, 0, "reactors to provide power for all of    "}, // ds:0x282B
    {14, 0, "his Techbots and traps.  Duke should    "}, // ds:0x2854
    {15, 0, "consider destroying these reactors a    "}, // ds:0x287D
    {16, 0, "high priority.                          "}, // ds:0x28A6
    {18, 0, "It's possible that Duke will find many  "}, // ds:0x28CF
    {19, 0, "useful objects.  For example, keys can  "}, // ds:0x28F8
    {20, 0, "open doors, boots can help Duke jump    "}, // ds:0x2921
    {21, 0, "higher, and extra pistols will increase "}, // ds:0x294A
    {22, 0, "Duke's firepower. "}, // ds:0x2973
    {24, 0, "             Press any key.             "}, // ds:0x2986
};

// Instructions/The Story, page 5 (sub_20f0c):
inline constexpr MenuTextLine kStoryPage5[] = {
    { 0, 0, "         IMPORTANT INFORMATION          "}, // ds:0x29AF
    { 2, 0, "Duke has unlimited chances (lives) to   "}, // ds:0x29D8
    { 3, 0, "complete his mission, but every time    "}, // ds:0x2A01
    { 4, 0, "Duke dies he will have to restart the   "}, // ds:0x2A2A
    { 5, 0, "current level from the beginning.  Duke "}, // ds:0x2A53
    { 6, 0, "should consume drinks and food to keep  "}, // ds:0x2A7C
    { 7, 0, "his health high.                        "}, // ds:0x2AA5
    { 9, 0, "Each level Duke completes will bring    "}, // ds:0x2ACE
    {10, 0, "him closer to finding Dr. Proton.  But  "}, // ds:0x2AF7
    {11, 0, "Dr. Proton will watch Duke's every move "}, // ds:0x2B20
    {12, 0, "with an advanced security system (notice"}, // ds:0x2B49
    {13, 0, "the video cameras that follow your every"}, // ds:0x2B72
    {14, 0, "move!).  Destroying every camera on a   "}, // ds:0x2B9B
    {15, 0, "level will earn you a secret bonus.     "}, // ds:0x2BC4
    {16, 0, "There are several other secret bonuses  "}, // ds:0x2BED
    {17, 0, "you might discover.                     "}, // ds:0x2C16
    {19, 0, "You can only save and restore Duke's    "}, // ds:0x2C3F
    {20, 0, "progress in the small hallways between  "}, // ds:0x2C68
    {21, 0, "levels.  Hint:  You should save after   "}, // ds:0x2C91
    {22, 0, "each level you complete.                "}, // ds:0x2CBA
    {24, 0, "             Press any key.             "}, // ds:0x2CE3
};

// The new-game intro (sub_20685 loc_206d9): two screens with the lines
// (sub_244b7 - Dr. Proton, sub_24518 - Duke). The window sub_2466c(rows=2,
// top_row=9, page=0 / 0x0a), the lines sub_24096 (rows 0x13..0x16; col 1 in
// sub_244b7, col 0x0b in sub_24518 - at the left edge of the window x=80),
// the hint sub_23150(row=0x16, col=0x18 / 0x22).
inline constexpr int kIntroWindowTopRow = 9;
inline constexpr int kIntroWindowRows = 2;
inline constexpr int kIntroBadguyPage = 0;         // window x = 0
inline constexpr int kIntroDukePage = 0x0a;        // window x = 80
inline constexpr int kIntroPromptRow = 0x16;       // y = 176
inline constexpr int kIntroBadguyPromptCol = 0x18; // x = 192
inline constexpr int kIntroDukePromptCol = 0x22;   // x = 272

// sub_244b7: the line of Dr. Proton (on top of the badguy.dnx screen).
inline constexpr MenuTextLine kIntroBadguyLines[] = {
    { 0x13, 1, "So you're the pitiful   "}, // ds:0x436E
    { 0x14, 1, "hero they sent to stop  "}, // ds:0x4387
    { 0x15, 1, "me.  I, Dr. Proton, will"}, // ds:0x43A0
    { 0x16, 1, "soon rule the world!    "}, // ds:0x43B9
};

// sub_24518: the answer of Duke (on top of the duke.dnx screen); the window
// at page=0x0a (x=80), the lines sub_24096 with column 0x0b (x=88) - inside
// the frame, not from the edge of the screen.
inline constexpr MenuTextLine kIntroDukeLines[] = {
    { 0x13, 0x0b, "You're wrong, Proton    "}, // ds:0x43D2
    { 0x14, 0x0b, "breath.  I'll be done   "}, // ds:0x43EB
    { 0x15, 0x0b, "with you and still have "}, // ds:0x4404
    { 0x16, 0x0b, "time to watch Oprah!    "}, // ds:0x441D
};

inline constexpr MenuTextPage kOrderingPages[] = {
    {kOrderingPage1, std::size(kOrderingPage1)},
    {kOrderingPage2, std::size(kOrderingPage2)},
};

inline constexpr MenuTextPage kStoryPages[] = {
    {kStoryPage1, std::size(kStoryPage1)},
    {kStoryPage2, std::size(kStoryPage2)},
    {kStoryPage3, std::size(kStoryPage3)},
    {kStoryPage4, std::size(kStoryPage4)},
    {kStoryPage5, std::size(kStoryPage5)},
};

inline constexpr size_t kStoryPageCount = std::size(kStoryPages);
inline constexpr size_t kOrderingPageCount = std::size(kOrderingPages);

} // namespace duke::data
