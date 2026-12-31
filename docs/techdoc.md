# DNukum remake (C++20 + SDL3)

A native SDL3 remake of the Duke Nukem 1992 engine: separate `platform`, `renderer`,
`game`, `world`, `data` layers, ready resource loaders, and a main loop that reproduces
the original `DN1.EXE` game logic without DOS emulation and without a runtime
dependency on an external DOS runtime.

## Structure

- `src/main.cpp` — entry point: argument parsing, `SdlApp`, `Game`, run.
- `src/platform/` — SDL3: window/renderer (`sdl_app`), 144.226 Hz tick clock and
  frame pacing (`clock`), events → PC scan codes and `InputState` (`input`),
  PC-speaker audio thread (`audio`, `speaker_synth`).
- `src/renderer/` — 16-color palette (`palette`), atlas assembly from
  `SpriteSet` (`atlas`), loading atlases into `SDL_Texture` (`texture_store`),
  drawing API and frame composition (`renderer`).
- `src/loaders/` — game file loaders: levels (`worldal1..c`), sprite sets,
  sound banks (`duke1`, `duke1-b`), full-screen images (`dn`, `credits`),
  `KEYS`, `SPEED`, `HIGHS`, demos, `ResourceDir` facade.
- `src/world/` — restored original memory model: DGROUP addresses, world
  geometry, `WorldState` and typed entity tables
  (`world.hpp`, `state.hpp`, `entities.hpp`).
- `src/data/` — tables and constants moved from the EXE: `tables.hpp`,
  `object_codes.hpp` (codes `0x3000..0x3059`), `sound_tables.hpp`,
  `menu_texts.hpp`, `scores_texts.hpp`, `save_texts.hpp` (M10 dialogs),
  `secret_texts.hpp` (M12 secret screens: "Secret Tip" and stage notes).
- `src/game/` — session state machine and logic: `game` (main loop),
  `boot`, `player`, `player_draw`, `collision`, `camera`, `projectiles`,
  `objects`/`objects_m6`/`objects_far_m6`/`objects_far_m12`, `spawn`, `level`,
  `hud`, `demo`, `menu`, `scores`, `save` (M10 save/load),
  `screens.hpp`, `sound`, `hooks`.
- `src/tests/m4_sim.cpp` — console checks without an SDL window (headless).
- `CMakeLists.txt` — targets `duke_remake` and `duke_remake_tests`.
- Build: CMake (Visual Studio 17 2022, x64).

## Build

Requirements: CMake 3.20+, VS 2022 x64, static SDL3
(`include/SDL3/SDL.h`, `lib/SDL3-static.lib`/`SDL3-staticd.lib`).
The SDL3 prefix is set with `-DSDL3_DIR` or the `SDL3_DIR` environment variable,
defaulting to `C:/Develop/CPPLIBS/build`.

```
remake-build.cmd           :: Release -> build\remake-release\duke_remake.exe
remake-build.cmd debug     :: Debug   -> build\remake-debug\duke_remake.exe
remake-build.cmd clean     :: remove both build directories
```

`duke_remake.exe` and `duke_remake_tests.exe` are built in the same build
directory.

## Running

Working directory — the repository root: resources are searched in `original`
by default. Arguments (`duke_remake --help`):

- `--res <dir>` — directory with episode resources (`*.dn1..*.dn3`), default
  `original`.
- `--episode <1|2|3>` — episode number (suffix `.dn1`/`.dn2`/`.dn3`),
  default `1`.
- `--level <N>` — auto-start level 1..12 (skip the menu; the stage `ds:0x02FA`
  is chosen by `stage_for_level()` in `src/game/level.cpp`).
  Used for object diagnostics.
- `--frames <N>` — exit after N rendered frames (0 = unlimited).
- `--quiet` — do not print the `Boot` summary.
- `--camera <x> <y>` — starting camera in original X/Y units (diagnostics).
- `--screenshot <file.bmp>` — save the frame to BMP (diagnostics/golden tests).
- `--play` — straight to `Playing` (level 1), skip the menu.
- `--menu-screen <name>` — open a screen directly, without key navigation:
  `title`, `main`, `credits`, `story`, `story2`..`story5`, `ordering`,
  `ordering2`, `nodemo`, `quit`, `highscores`, `nameentry`, `gameover`,
  `quitdialog`, `transition`; M10: `pause`, `hint`, `sound`, `help`,
  `helphighscores`, `saveslot`, `saveresult`, `savefail`, `savelimit`,
  `restart`, `gamesetup`, `restore`, `notfound`; M12: `instructions`,
  `keyremap`, `secrettip`, `secretnotes` (`secretnotes<N>` — stage N notes).

By default, after `Boot` the menu (`Main`) opens. The window is resizable,
initial size 1280×960 (×4 of the logical 320×200, 4:3); integer scaling,
nearest, with letterbox; logical coordinate system — `320×200`.

## Controls

- Arrows — movement (Up/Down/Left/Right).
- `Alt` — fire, `Ctrl` — jump (defaults; if `KEYS.DNx` is present, the layout
  is taken from the file).
- `,` / `.` — decrease/increase game speed (like `ds:0x0643`/`ds:0xD148`,
  range `0..8`).
- `P` — pause ("Game PAUSED.", `sub_21ad2`); `H` — hint toggle
  ("Hint toggle", `sub_219d0`); `S` — sound on/off ("Sound toggle",
  `sub_21938`); `F1` — help menu (`S`ave / `I`nstructions / `G`ame Setup /
  `H`igh scores / `F10` Restart Level, `sub_10cee`); `F10` — confirm
  Restart Level on main levels (`sub_21dc6`).
- `Esc` or `Q` (in game) — quit confirmation dialog (`sub_245fe`).
- In the menu — hotkeys: `S`tart (or Enter/Space), `R`estore (slot selection
  1–9, reads `saved?.dn1`), `I`nstructions, `O`rdering, `G`ame setup,
  `H`igh scores, `P`reviews, `V`iew user demo, `T`itle screen, `C`redits,
  `Q`uit to DOS.
- Saving — `F1` → `S` anywhere in a level (a remake feature, see
  `docs/features/ingame-saves.md`; the original allowed the main hallways
  only): slot selection 1–9 → `savedN.dnX` in the resources directory, the
  suffix is the episode stored in the save (`savedN.dn1`..`savedN.dn3`); the
  temporary `savedT` (the "last main hallway") is updated at session start and
  on entering a hallway level, and is used after Game Over / Restart Level.
  Saving is refused in the transient states (death animation, level
  transition, finale, boss escape, demo playback, the demo B stage `0x14`).
- Closing the window ends the application in any state.

## Resources

The `--res` directory must contain the episode files with the `.dn1`/`.dn2`/`.dn3`
suffix (names as in the EXE string table):

- graphics: `border`, `font1`, `font2`, `numbers`, `object0..2`, `man0..3`,
  `back0..3`, `solid0..3`, `anim0..5`, `drop0..13`, `dn`, `credits`, `duke`,
  `badguy`, `end`;
- levels: `worldal1`..`worldal9`, `worldala`, `worldalb`, `worldalc`;
- sound: `duke1`, `duke1-b`;
- optional: `keys`, `speed`, `highs`, `my_demo`, `userdemo` (when
  absent, default values/empty buffers are used).

The original episode files are not included in the repository.

## Tests and verification

`duke_remake_tests` (headless, no window):

- `--scenario <fall|left|right|jump|walkjump|fire> [--idle N] [--full]` —
  frame-by-frame player physics run (line format compatible with DGROUP
  dumps of the original for comparison).
- `--dump <file>` — dump of the entity tables and far-handlers after `spawn`,
  self-check against the original map.
- `--sound-check` — PC-speaker scheduler (note durations, meander).
- `--demo-check` — demo record/playback, buffer limits.
- `--menu-check` — menu state machine, palette fades, yes/no dialog.
- `--m9-check` — high scores/name entry, level transitions, death and Game Over.
- `--m10-check` — slot names and scan codes, save round-trip
  (`serialize`/`deserialize` + `restore_slot`: player/camera/score/map/
  tables/flags), reset of hint flags when hint mode is off; the v2 header
  (episode/kind/level/stage), CRC32/truncation/version rejection, and a
  mid-level snapshot (60 simulated frames, save, replay 60 frames after the
  restore — the persisted state must match the live run).
- `--m11-check` — demo format (`[uint16 limit][0x4268]`), record/playback,
  buffer limits, `HIGHS.DNx`.
- `--m12-check` — all 12 levels of episode 1 and drop-background pairs, the
  stage table `ds:0x03A4`, secret screens (`data/secret_texts.hpp`: 12 "Secret Tip"
  and stage notes `sub_1ba88`, request from handlers `secret_request`),
  Instructions/KeyRemap, `KEYS.DNx` (write/read, remap) and the full cycle
  without SDL: "menu → game start → session end (record, name, `HIGHS.DNx`) →
  menu → quit".
- `--res <dir>` and `--level <N>` — resources directory and level number.

Golden frames (comparison against VGA dumps of the recompiled port):

```
duke_remake.exe --res original --menu-screen main --frames 1 --screenshot main.bmp
duke_remake.exe --res original --menu-screen transition --frames 2 --screenshot trans.bmp
duke_remake.exe --res original --play --frames 120 --screenshot play.bmp
```

## Object logic (access card, robohand, force fields)

The map objects were re-checked against the original engine and the
discrepancies were fixed (headless checks: `--m12-check`).

- **Access card chain `0x3033` / `0x3034`.** `Box_AccessCard`
  (`update_161f7`, `game/objects_far_m12.cpp`): the box (`Object +0x0000`)
  opens with a shot (`sub_13EC8` → multi-sprite, `ds:0x053A = 1`, score
  `0x01F4` + effect `0x0280` when there is no floor below), the opened card
  is `Object +0x2800` (`object1` sprite 14); the pickup sets `ds:0xB3D4`,
  score `0x03E8`, effect `0x03C0` and sound `0x0C`.
  `Trigger_AccessCardSlot` (`update_1ad57`, `game/objects_m6.cpp`): the
  coordinates are `ds:0x9D96` — X and `ds:0xA0B9` — Y, as the spawn
  (`game/spawn.cpp`) sets them; X and Y were swapped, so the terminal never
  reacted to the player. The slot consumes the card (`UP` + `ds:0xB3D4`),
  zeroes the `+4` field of every `ds:0x726B` record (the vertical force
  fields `0x3021`), sets `ds:0x7F04 = 0`, `ds:0x053C = 0`, `ds:0xB3D4 = 0`
  and plays sound `0x1F`.
- **HUD inventory** (`hud.cpp`, `draw_inventory_icons`): the collected
  items are drawn on the panel every frame from the state flags (the
  original painted them into the VGA memory once: `sub_228DA` into the next
  slot `X = (0x1E + ds:0x9682)`, `sub_2287C` into the fixed slot
  `X = 0x24`, both at `Y = 0xA0`): `ds:0x798A` → `0x0640` (jumping boots),
  `ds:0xA0F8` → `0x0B40` (grappling hook), `ds:0xCC82` → `0x2760`
  (robohand), `ds:0xB3D4` → `0x2800` (access card, disappears when the slot
  consumes it; the empty icon `0x4C40` of `sub_24459` is not drawn).
  The four keys are the second row of icons (`draw_size_icons`, `sub_1C50F`,
  `Y = 0x90`): `ds:0x554F..0x5552` → `0x4D80`/`0x4E20`/`0x4EC0`/`0x4F60`
  (the empty slot is `0x4C40`); the weapon upgrade `0x300F` does not take an
  inventory slot — it raises the count of the shot table `ds:0xCB6D`
  (`ds:0xC295`, the firepower 1..4) drawn by `draw_weapon` (`sub_1144C`),
  and the health is its own 8-slot bar (`draw_health`, `sub_1137E`,
  `ds:0x4ED4`).
- **Persistent and temporary items.** The persistent upgrades of the episode
  — the super jump boots `0x3006` (`ds:0x798A`), the grappling hook `0x3008`
  (`ds:0xA0F8`), the robohand `0x3020` (`ds:0xCC82`) and the firepower
  (`ds:0xC295`) — stay with the player across the level transitions:
  `sub_1ED50` does not reset them, so `load_next_level` keeps them through
  `PersistentUpgrades` (`world/state.hpp`); the HUD panel shows them at the
  start of the next level because it is rebuilt from the flags every frame.
  The temporary quest items are cleared by the transition as in the
  original (`sub_1ED50`): the access card `0x3033` (`ds:0xB3D4`), the four
  keys `0x3044..0x3047` (`ds:0x554F..0x5552`, collected by `sub_1C63B`,
  consumed by the locks `0x3048..0x304B` in `sub_1C749`) and the states of
  the key/lock tables. Both groups are a part of an in-game save
  (`docs/upgrades/ingame-saves.md`).
- **Robohand `0x3020` / `0x3035` / `0x3036`.** `update_160ad` draws the
  picked robohand icon on the HUD panel instead of the world; the slot
  `update_1aeaa` (`ds:0x5307/0x5149/0x5000/0x52DB`) and the extendable
  bridge `update_1b064` (`ds:0x5316/0x5000/0xD574/0xD577`, cells `0x2FE0`)
  match the original.
- **Horizontal force field `0x301A`** (`update_17e32`,
  `game/objects_far_m6.cpp`): verified — table `ds:0xB3D6` (stride 6, count
  `ds:0x05C2`), 4-frame beam animation `Object +0x1F40`/`+0x21C0` with the
  counter `ds:0x06ED` (`+0xA0`, reset at `0x280`), damage flag `ds:0x6379`
  when the player is inside the field, hum sound `0x15` at
  `ds:0x0437 == 0`.

## Status

- Contour 1 (`Boot` + `Playing`), M0–M7 — done: rendering from atlases,
  `speed+9` tick 144.226 Hz pacing, player/physics/camera, spawn and all level
  far-handlers, weapons/projectiles, effects, HUD, PC-speaker sound.
- Contour 2, M8 (menu and frontend) — done (including `CONTINUE` and `Game Setup`
  from M10).
- Contour 2, M9 (level transitions, death, Game Over, high scores) — done
  (`savedT.dn1` restore after Game Over — M10); screens verified
  pixel-for-pixel against the decompilation reconstruction (`--m9-check`,
  `--menu-screen highscores|nameentry|gameover|quitdialog`).
- Contour 2, M10 (pause, hints/sound, help menu, save/load) —
  done: `game/save.{hpp,cpp}` ("DKSV" v2 format: episode/level/stage,
  snapshot kind, SpawnGlobals size, body CRC32), `saved1..saved9` and `savedT`
  (`saved?.dnX`), restore from the menu (`R`), after Game Over (ENTER) and
  F10 → Y, dialogs `Paused`/`HintToggle`/`SoundToggle`/`HelpMenu`/`GameSetup`/
  `RestoreSlot`/`SaveNotFound` (`--m10-check`); `J`/`K` in Game Setup
  (joystick/key remapping) — outside M10.
  Saving anywhere in a level (`Game::can_save()`), the episode in the save
  header and the slot suffix derived from it — `docs/features/ingame-saves.md`,
  `docs/upgrades/ingame-saves.md`.
- Contour 2, M11 (demo modes and high scores) — done: demo file format
  (`[uint16 limit][0x4268]`), `USERDEMO.DNx`/`MY_DEMO.DNx`, limits/cursor,
  demo B stage `0x14`, `HIGHS.DNx` (`sub_226fb`), `--m11-check`.
- Contour 2, M12 (full cycle, episode 1 parity) — done: 21 stages and 12
  levels with per-stage backgrounds, secret screens (`SecretDialog`:
  `sub_21778..sub_223f9`, notes `sub_1ba88`), `Instructions`/`KeyRemap` with
  `KEYS.DNx` writing, episode completion (`ds:0xC293`), `--m12-check`;
  secret frames verified pixel-for-pixel.
- Episodes 2–3 (M13) — planned.

## Code working rules

- The logic is deterministic: a frame is a function of `WorldState` and
  `InputState`, with no reading of real time and no dependence on the order
  of SDL events.
- `game` has no direct SDL calls and no "magic" `0xXXXX` addresses — only
  `WorldState` fields and constants from `world.hpp`/`data`.
- In `world.hpp`, fields and constants keep a comment with the DGROUP address
  and a confidence status (`[code]`/`[card]`/`[?]`).
- The renderer does not change game state and is called only in the draw phase.
- A missing resource format is solved by fixing the loader (`src/loaders`),
  not by a band-aid on top.
- Debugging uses debug-mcp (`internalConsole`, no `preLaunchTask`,
  Win32 exceptions `always`).
