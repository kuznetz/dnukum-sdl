# Gamepad support

A feature that the original does not have: the game can be played with a gamepad
through the SDL3 Gamepad API. The gamepad **supplements** the keyboard, it never
replaces it.

## Inputs

Nine buttons are read:

- `DPAD_UP`, `DPAD_DOWN`, `DPAD_LEFT`, `DPAD_RIGHT`;
- `A` (SOUTH), `B` (EAST), `X` (WEST);
- `START`, `SELECT` (BACK).

The left stick duplicates the D-pad: its `LEFTX`/`LEFTY` axes (a threshold of
12000) produce the same four directions, and entering a direction from the
neutral position is latched as a D-pad press, so the stick works in the menus
too. Triggers, the right stick, shoulders and `Y`/`GUIDE` are not used.

## Architecture

The gamepad is a separate input channel and is **never** converted into keyboard
scan codes:

- `platform::GamepadState` (`platform/gamepad.hpp`) - the state of the eight
  buttons plus `any()`;
- `platform::Input::gamepad()` - the held state;
- `platform::Input::take_gamepad()` - the press edges accumulated since the
  previous call (the gamepad counterpart of `take_pending_make()`);
- `platform::Input::sample()` - ORs the dpad (and the left stick) into
  `left/right/up/down`, `A` into `jump` and `X` into `fire`, so the
  player/projectile code needs no changes (and the demo recording captures the
  pad automatically);
- `pending_break()` - the release of `A` satisfies the key-release wait of the
  intro and of the finale;
- `SdlApp` initializes `SDL_INIT_GAMEPAD`, opens the first connected pad and
  handles hot-plug (`SDL_EVENT_GAMEPAD_ADDED` / `SDL_EVENT_GAMEPAD_REMOVED`).
  Without a pad everything works as before.

The UI reads both channels in the same `update_*()`: the keyboard scan code
(`take_pending_make()`) and the pad edges (`take_gamepad()`). The keyboard hot
keys of the original menus keep working and do not depend on the pad cursor.

## Menu cursor

The original menus are hot-key lists without a cursor. For the gamepad a cursor
is added to three menus: the main menu, the Help Menu and the Game Setup window.

- Up / Down (`DPAD_UP` / `DPAD_DOWN`) move the cursor over the items, cyclically;
- `A` confirms the selected item (the same action as its hot key);
- `B` (or `START`) exits: the main menu opens the quit dialog, the Help Menu and
  Game Setup close.

The cursor sprite is the blinking pointer of the OBJECT1 bank, sprites #35..#39
(offset `0x3520 + n * 0xA0`), the same 16x16 sprite that the original uses as the
"press the key" hint (`sub_23150`): frames 35..38 are the blinking animation.
It is a bank sprite, not a font character. It is drawn to the left of the item
text, from the top of the 8 px text row (`y = row * 8`), via
`screens::draw_prompt_px()`.

## Screens with the pad

- Title: `A` opens the menu, `START`/`B` open the quit dialog.
- Main menu: cursor + `A`/`B` (see above).
- Credits / Story / Ordering: `A` advances a page.
- Quit dialogs (menu and in-game), Restart confirm: `A` confirms, `B` cancels.
- Intro and finale: `A` passes the "press key" prompts (the finale uses the
  action flags, so `A`/`B` work there through `sample()`).
- Playing: dpad (or the left stick) moves, `A` jumps, `X` fires, `SELECT` opens
  the Help Menu, `START` opens the quit dialog (as Esc/Q).
- Pause, Hint/Sound toggle, Save result, Save not allowed, Game not found,
  High Scores, Instructions, Secret screens: any button closes the screen,
  `A` confirms.
- Save/restore slot: the pad has no digits - `DPAD_UP`/`DPAD_DOWN` cycle the slot
  1..9 (the digit is drawn after "Choose (1-9):"), `A` confirms, `B` cancels.
- High score name entry: `DPAD_UP`/`DPAD_DOWN` cycle the pending letter A..Z (it
  is drawn right after the hint cursor), `SELECT` appends it to the name, `B`
  deletes the last character, `A` finishes the entry.
- Key remap: the pad has no keys to remap, `A`/`B` act as Esc (exit to Game
  Setup / cancel the capture), the other pad buttons are ignored.

## Notes

- The keyboard hot keys remain the fastest path and are unchanged.
- The pad edges are consumed in every screen, so a press during a palette fade
  or a dialog does not leak into the next screen.
