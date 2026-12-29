#pragma once
// ============================================================================
// secret_texts.hpp - the secret screens (M12): "Secret Tip" and the level
// notes.
//
// Source: the strings in the data segment of DN1.EXE (ds:), the addresses
// are as in the original.
// The original:
//   sub_21778 / sub_2180a / sub_218a1 / sub_21e14 / sub_21ea9 / sub_21f3e /
//   sub_21fd3 / sub_2206a / sub_22101 / sub_22198 / sub_22362 / sub_223f9 -
//   "Secret Tip": the secret hint, called from the object handlers;
//   sub_1ba88 - the level notes (4 lines from the far-pointer table
//   ds:0x0BA1 by the stage number ds:0x02FA).
//
// The geometry (as in the M10 dialogs, see data/save_texts.hpp):
//   sub_2466c(2, 3, 2)  window: x = page*8 = 16, top_row 3, rows 2;
//   sub_24096           lines 7..10, column 3 (x = 3*8);
//   sub_23150(0x1a,0x0a) hint: col 0x1a, row 0x0a.
//   sub_1ba88: sub_2466c(2, 1, 3) - top_row 1, rows 3; the 4 note lines
//   in rows 3..6, "Press ENTER:" (ds:0x08AE) in row 8, column 3;
//   the hint sub_23150(0x1a, 0x08).
// All "Secret Tip" start with the sound sub_109b2(0x19) and wait for
// ENTER (0x1c); sub_1ba88 does not start the sound and also waits for
// ENTER.
// ============================================================================

#include <cstddef>
#include <cstdint>

#include "data/menu_texts.hpp"

namespace duke::data {

// The secret screen identifier (the value is in
// WorldState::secret_requests).
enum class SecretScreen : uint8_t {
    None = 0,
    KeyHere,          // sub_21778 — «Secret Tip: Find the key that goes here…»
    NotesTip,         // sub_2180a — «Secret Tip: Press the UP ARROW to read…»
    Elevators,        // sub_218a1 — «Secret Tip: Press the UP ARROW to activate…»
    Soda,             // sub_21e14 — «Secret Tip: Drink soda…»
    Turkey,           // sub_21ea9 — «Secret Tip: Eat turkey…»
    NuclearMolecule,  // sub_21f3e — «Secret Tip: The nuclear molecule…»
    Door,             // sub_21fd3 — «Secret Tip: Press the UP ARROW to open…»
    Robohand,         // sub_2206a — «Secret Tip: Press the UP ARROW here…»
    AccessCard,       // sub_22101 — «Secret Tip: Find the ACCESS CARD…»
    Transporter,      // sub_22198 — «Secret Tip: Press the UP ARROW to activate the TRANSPORTER»
    InsertCard,       // sub_22362 — «Secret Tip: Find the ACCESS CARD first…»
    NeedKey,          // sub_223f9 — «Secret Tip: You need the correct key…»
    NotesScreen,      // sub_1ba88 - the level notes (the table ds:0x0BA1)
};

// --- geometry ----------------------------------------------------------------

inline constexpr int kSecretWindowPage = 2; // x = page * 8
inline constexpr int kSecretWindowTopRow = 3;
inline constexpr int kSecretWindowRows = 2;
inline constexpr int kSecretPromptCol = 0x1a;
inline constexpr int kSecretPromptRow = 0x0a;

inline constexpr int kNotesWindowTopRow = 1;
inline constexpr int kNotesWindowRows = 3;
inline constexpr int kNotesFirstRow = 3;   // rows 3..6
inline constexpr int kNotesCol = 3;
inline constexpr int kNotesEnterRow = 8;   // ds:0x08AE
inline constexpr const char* kNotesEnterLine = "      Press ENTER:      "; // ds:0x08AE
inline constexpr int kNotesPromptCol = 0x1a;
inline constexpr int kNotesPromptRow = 0x08;

// --- sub_21778: «Find the key that goes here» --------------------------------
inline constexpr MenuTextLine kSecretKeyHereLines[] = {
    { 7, 3, "Secret Tip: Find the key"}, // ds:0x2E06
    { 8, 3, "that goes here and press"}, // ds:0x2E1F
    { 9, 3, "the UP ARROW.           "}, // ds:0x2E38
    {10, 3, "      Press ENTER:      "}, // ds:0x2E51
};

// --- sub_2180a: «Press the UP ARROW to read the notes» -----------------------
// The original draws an empty line (ds:0x2E9C) also in row 8 - the spaces
// are transparent (the font is drawn by the mask), so line 2 stays visible.
inline constexpr MenuTextLine kSecretNotesTipLines[] = {
    { 7, 3, "Secret Tip: Press the UP"}, // ds:0x2E6A
    { 8, 3, "ARROW to read the notes."}, // ds:0x2E83
    { 8, 3, "                        "}, // ds:0x2E9C
    {10, 3, "      Press ENTER:      "}, // ds:0x2EB5
};

// --- sub_218a1: «Press the UP ARROW to activate the ELEVATORS» ---------------
inline constexpr MenuTextLine kSecretElevatorsLines[] = {
    { 7, 3, "Secret Tip: Press the UP"}, // ds:0x2ECE
    { 8, 3, "ARROW to activate the   "}, // ds:0x2EE7
    { 9, 3, "ELEVATORS.              "}, // ds:0x2F00
    {10, 3, "      Press ENTER:      "}, // ds:0x2F19
};

// --- sub_21e14: «Drink soda to increase your health» ------------------------
inline constexpr MenuTextLine kSecretSodaLines[] = {
    { 7, 3, "Secret Tip: Drink soda  "}, // ds:0x3155
    { 8, 3, "to increase your health!"}, // ds:0x316E
    { 8, 3, "                        "}, // ds:0x3187
    {10, 3, "      Press ENTER:      "}, // ds:0x31A0
};

// --- sub_21ea9: «Eat turkey to increase your health» ------------------------
inline constexpr MenuTextLine kSecretTurkeyLines[] = {
    { 7, 3, "Secret Tip: Eat turkey  "}, // ds:0x31B9
    { 8, 3, "to increase your health!"}, // ds:0x31D2
    { 8, 3, "                        "}, // ds:0x31EB
    {10, 3, "      Press ENTER:      "}, // ds:0x3204
};

// --- sub_21f3e: «The nuclear molecule increases your health» -----------------
inline constexpr MenuTextLine kSecretMoleculeLines[] = {
    { 7, 3, "Secret Tip: The nuclear "}, // ds:0x321D
    { 8, 3, "molecule increases your "}, // ds:0x3236
    { 9, 3, "health to maximum!      "}, // ds:0x324F
    {10, 3, "      Press ENTER:      "}, // ds:0x3268
};

// --- sub_21fd3: «Press the UP ARROW to open the DOOR» ------------------------
inline constexpr MenuTextLine kSecretDoorLines[] = {
    { 7, 3, "Secret Tip: Press the UP"}, // ds:0x3281
    { 8, 3, "ARROW to open the DOOR."}, // ds:0x329A
    { 9, 3, "                        "}, // ds:0x32B2
    {10, 3, "      Press ENTER:      "}, // ds:0x32CB
};

// --- sub_2206a: «Press the UP ARROW here after you found the ROBOHAND» -------
inline constexpr MenuTextLine kSecretRobohandLines[] = {
    { 7, 3, "Secret Tip: Press the UP"}, // ds:0x32E4
    { 8, 3, "ARROW here after you   "}, // ds:0x32FD
    { 9, 3, "have found the ROBOHAND."}, // ds:0x3315
    {10, 3, "      Press ENTER:      "}, // ds:0x332E
};

// --- sub_22101: «Find the ACCESS CARD and press the UP ARROW here» -----------
inline constexpr MenuTextLine kSecretAccessCardLines[] = {
    { 7, 3, "Secret Tip: Find the    "}, // ds:0x3347
    { 8, 3, "ACCESS CARD and press   "}, // ds:0x3360
    { 9, 3, "the UP ARROW here.      "}, // ds:0x3379
    {10, 3, "      Press ENTER:      "}, // ds:0x3392
};

// --- sub_22198: «Press the UP ARROW to activate the TRANSPORTER» ------------
inline constexpr MenuTextLine kSecretTransporterLines[] = {
    { 7, 3, "Secret Tip: Press the UP"}, // ds:0x33AB
    { 8, 3, "ARROW to activate the   "}, // ds:0x33C4
    { 9, 3, "TRANSPORTER.            "}, // ds:0x33DD
    {10, 3, "      Press ENTER:      "}, // ds:0x33F6
};

// --- sub_22362: «Find the ACCESS CARD first and then insert it in here» ------
inline constexpr MenuTextLine kSecretInsertCardLines[] = {
    { 7, 3, "Secret Tip: Find the    "}, // ds:0x349C
    { 8, 3, "ACCESS CARD first and   "}, // ds:0x34B5
    { 9, 3, "then insert it in here. "}, // ds:0x34CE
    {10, 3, "      Press ENTER:      "}, // ds:0x34E7
};

// --- sub_223f9: «You need the correct key before you can use this lock» ------
inline constexpr MenuTextLine kSecretNeedKeyLines[] = {
    { 7, 3, "Secret Tip: You need the"}, // ds:0x3500
    { 8, 3, "correct key before      "}, // ds:0x3519
    { 9, 3, "you can use this lock.  "}, // ds:0x3532
    {10, 3, "      Press ENTER:      "}, // ds:0x354B
};

// The "Secret Tip" table: id -> the lines.
struct SecretTipDef {
    SecretScreen id;
    const MenuTextLine* lines;
    size_t count;
};

inline constexpr SecretTipDef kSecretTips[] = {
    {SecretScreen::KeyHere, kSecretKeyHereLines, std::size(kSecretKeyHereLines)},
    {SecretScreen::NotesTip, kSecretNotesTipLines, std::size(kSecretNotesTipLines)},
    {SecretScreen::Elevators, kSecretElevatorsLines, std::size(kSecretElevatorsLines)},
    {SecretScreen::Soda, kSecretSodaLines, std::size(kSecretSodaLines)},
    {SecretScreen::Turkey, kSecretTurkeyLines, std::size(kSecretTurkeyLines)},
    {SecretScreen::NuclearMolecule, kSecretMoleculeLines, std::size(kSecretMoleculeLines)},
    {SecretScreen::Door, kSecretDoorLines, std::size(kSecretDoorLines)},
    {SecretScreen::Robohand, kSecretRobohandLines, std::size(kSecretRobohandLines)},
    {SecretScreen::AccessCard, kSecretAccessCardLines, std::size(kSecretAccessCardLines)},
    {SecretScreen::Transporter, kSecretTransporterLines, std::size(kSecretTransporterLines)},
    {SecretScreen::InsertCard, kSecretInsertCardLines, std::size(kSecretInsertCardLines)},
    {SecretScreen::NeedKey, kSecretNeedKeyLines, std::size(kSecretNeedKeyLines)},
};

// Find the "Secret Tip" lines by the identifier (nullptr - not a
// "Secret Tip").
inline const SecretTipDef* find_secret_tip(SecretScreen id)
{
    for (const SecretTipDef& d : kSecretTips) {
        if (d.id == id)
            return &d;
    }
    return nullptr;
}

// --- sub_1ba88: the level notes (the far-pointer table ds:0x0BA1) -----------
// The index is the stage number ds:0x02FA: 4 far-pointers per stage
// (offset ds:0x0BA1, segment ds:0x0BA3); the table has 19 entries (stages
// 0..18). The stages outside the table (0x13/0x14 - auxiliary) give empty
// lines.
inline constexpr int kStageNotesCount = 19;
inline constexpr const char* kStageNotes[kStageNotesCount][4] = {
    { "", "", "", "" }, // stage 0 (level 1): 17e3:100a
    { "You are entering the", "next level.  Now is a", "good time to SAVE your",
      "game.               " }, // stage 1 (17e3:1012)
    { "Surprise Duke, I'll be  ", "tracking your every move", "with my security camera ",
      "system!                 " }, // stage 2 (17e3:1069)
    { "On the next level you'll", "need to find a special", "access card that looks",
      "like a computer board." }, // stage 3 (17e3:10cd)
    { "", "", "", "" }, // stage 4 (17e3:112b)
    { "If you find the boots on", "the next level you'll be", "able to jump higher!",
      "SAVE your game now.   " }, // stage 5 (17e3:112f)
    { "I see you're still      ", "trying Duke. Never mind,", "my robot drones will    ",
      "soon be the end of you! " }, // stage 6 (17e3:118d)
    { "The next level is very", "tough--but there's also", "a secret shortcut!",
      "Don't forget to SAVE." }, // stage 7 (17e3:11f1)
    { "Hmmm...  I see you've   ", "survived my Maze of     ", "Madness.  I might have  ",
      "underestimated you.     " }, // stage 8 (17e3:1249)
    { "You are doing quite well", "so far...let's see if   ", "you can keep it up. Also",
      "remember to SAVE.       " }, // stage 9 (17e3:12ad)
    { "Duke, in spite of your  ", "persistance, my plan to ", "rule Earth will not be  ",
      "stopped.  Ah, ha, ha!   " }, // stage 10 (17e3:1311)
    { "Find the GRAPPLING HOOKS", "to beat the next level. ", "Use them to grab on to  ",
      "special grated ceilings." }, // stage 11 (17e3:1375)
    { "Why bother Duke?  Not   ", "even Commander Keen     ", "could survive the perils",
      "of my Mercury Mines!    " }, // stage 12 (17e3:13d9)
    { "There are several secret", "bonuses you can earn on", "each level!  Register to",
      "get the complete list." }, // stage 13 (17e3:143d)
    { "I hate heroes! Your luck", "is about to run out.    ", "Perhaps now would be a  ",
      "good time to flee, Duke!" }, // stage 14 (17e3:149e)
    { "Secret Bonus Hint:      ", "Collect the letters     ", "D, U, K, E in order to  ",
      "earn bonus number five. " }, // stage 15 (17e3:1502)
    { "Duke, join me now and   ", "live, or continue this  ", "foolishness and I'll    ",
      "squash you myself!      " }, // stage 16 (17e3:1566)
    { "You are about to enter", "the secret Bubble City", "fortress of Dr. Proton.",
      "There's no turning back!" }, // stage 17 (17e3:15ca)
    { "I'm coming down to crush", "you, Duke.  It's just   ", "you and me now.         ",
      "                        " }, // stage 18 (17e3:1629)
};

// The note lines for the stage (outside the table - empty).
inline const char* const* stage_notes(int stage)
{
    static constexpr const char* kEmpty[4] = {"", "", "", ""};
    if (stage < 0 || stage >= kStageNotesCount)
        return kEmpty;
    return kStageNotes[stage];
}

} // namespace duke::data
