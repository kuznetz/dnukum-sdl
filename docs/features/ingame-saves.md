# In-game saves

The remake keeps its own save format (`"DKSV"`, version 2) implemented in
`src/game/save.hpp` / `src/game/save.cpp`. The file names follow the original:
`saved1` .. `saved9` and the temporary `savedT`, each with the episode suffix
`.dn1` / `.dn2` / `.dn3`, stored in the resources directory.

Two features go beyond the original:

- a save can be made **anywhere in a level**, not only in the main hallways;
- the save **carries the episode number**, and the number is used on load (the
  slot file suffix and the header tag are derived from it).

## Format (v2)

The header is little-endian:

- `DKSV` — 4 bytes;
- `version` (`uint32`) = 2;
- `episode` (`uint32`, 1..3) — the episode number (DN1/DN2/DN3);
- `kind` (`uint8`) — the snapshot kind: `0` = hallway snapshot, `1` = mid-level
  snapshot;
- `level` (`uint16`, 1..12), `stage` (`uint8`, 0..0x14);
- `spawn_size` (`uint16`) = `sizeof(world::SpawnGlobals)` — the raw
  `SpawnGlobals` block layout guard;
- `body_size` (`uint32`), `crc32` (`uint32`) of the body.

The body stores the complete persisted part of `WorldState`:

- the player (`PlayerState`: position, direction/animation, jumping, effects,
  power/jump row, timers);
- the camera, the frame timers (`hud_counter`, `anim_phase`, `frame_delay`,
  `render_flags`, `render_flags2`) and the score;
- the level flags (`death_anim`, `lift_flag`, `death_timer`,
  `tile_update_flag`, `shoot_lock`, `far_handlers_dirty`, `level_start_found`,
  `hint_mode`, `sound_on`);
- the raw `SpawnGlobals` block (hint flags, object flags, handler timers);
- the level map cells (as they are at the moment of the save, i.e. with the
  destroyed tiles);
- the entity tables (`base`, `stride`, `count` and the raw records).

Not stored (session or transient): input, the render command queue and the
palette mask, the sound event queue, the secret-screen request queue, the demo
state (buffers, record/play modes, cursor) and the game speed. The internal
sound-completion counter `SpawnGlobals::sound_finished_seen` is zeroed on both
serialize and deserialize.

## Saving anywhere in a level

`Game::can_save()` allows the save when the state is stable:

- the level map is loaded;
- `death_anim == 0` and `hud_counter != 0` (not dying, not in the Game Over
  animation);
- `spawn.g0436 == 0` (no level transition in progress);
- `spawn.gc293 == 0` (no episode finale);
- `lift_flag == 0` (no boss escape scene);
- `demo.play_mode == 0` (no demo playback);
- the stage is not the demo B service stage `0x14`.

In the other states the `S)ave a game` item of the Help Menu does nothing (a log
line is printed); the `sub_22490` dialog is kept only as a diagnostic screen
(`--menu-screen savelimit`).

The temporary slot `savedT` keeps its original meaning: the "last main hallway"
snapshot (written at the session start and when entering a hallway stage, used
after Game Over and F10 -> Restart Level). It is written with
`SaveKind::Hallway`; manual slots use `SaveKind::MidLevel`.

## Episode in the save

- `save::write_slot()` / `save::read_slot()` take a `loaders::Episode`; the slot
  file name is `saved<slot><episode suffix>`.
- `save::deserialize()` returns the header: the episode is an **output**, not a
  filter compared with the session episode (`restore_slot()` additionally checks
  that the episode in the header matches the file suffix it was read from).
- `save::read_header()` reads only the header (episode, level, stage, kind)
  without the state.
- Loading a save of another episode (switching the whole episode, i.e. reloading
  the episode assets and the renderer atlases) is a separate step tied to the
  episode selection in the menu; until then the restore works within the
  current episode and a foreign episode tag is rejected.

## Restore

`save::restore_slot()` reads the slot, loads the backdrop pair of the stage
(`load_level_backdrops(res, stage)`, so a mid-level save of an even stage and a
hallway save of an odd stage both get the same backdrops the game had), keeps
the session demo buffers, resets the demo record/play modes, clears the input,
the sound queue, the render state and the secret-screen requests, and applies
the hint-mode rule of the original (with `hint_mode == 0` the 12 hint flags are
cleared).

`Game::restore_slot()` then updates the tile bank, resets the palette mask and
the sound subsystem, and returns to `Playing`.

## Verification

`duke_remake_tests --m10-check` covers the format header, the episode tag, the
CRC32/truncation/version rejection, the slot file names, the round-trip of the
full state and a mid-level snapshot: 60 frames are simulated, saved, the live
state continues for 60 more frames, the snapshot is restored and the same 60
frames are replayed — the persisted part of the state must match both the
snapshot and the live run.
