# In-game saves: differences from the original

The original (`sub_10ac1` / `sub_22a7d`) wrote a text stream of Turbo-C strings
and words into `saved<N>.dnX`: the player coordinates, the camera-related
coordinates, the flags, the hint flags, the score and the health. A level was
always restored from its spawn, so saving was allowed only in the main hallways
(odd stages); any other stage answered with the `sub_22490` message "You can
only save a game in the main hallways."

The remake keeps the file names, the slot selection (`1`..`9`, the digits
`0x02`..`0x0a`) and the temporary `savedT` slot, and differs in the following:

- **Saving anywhere in a level.** The `S)ave a game` item of the Help Menu is
  available on every stage; the `sub_22490` dialog is not shown in the game (it
  stays only as the `--menu-screen savelimit` diagnostic frame). Saving is
  refused in the transient states only: the death animation / Game Over, a level
  transition in progress, the episode finale, the boss escape scene, a demo
  playback and the demo B service stage `0x14`.
- **A complete snapshot instead of 16 values.** The save stores the player, the
  camera, the timers, the score and the flags (as the original), plus the raw
  `SpawnGlobals` block, the level map cells and the entity tables. A restore
  reproduces the exact moment: the destroyed tiles, the killed/moved objects and
  the handler timers are restored too, without re-running the spawn.
- **The inventory is a part of a save.** The original file stored none of the
  inventory flags. The remake stores the whole `SpawnGlobals` block and the
  entity tables, so the persistent upgrades (the super jump boots
  `ds:0x798A`, the grappling hook `ds:0xA0F8`, the robohand `ds:0xCC82`, the
  firepower `ds:0xC295` = the count of the table `ds:0xCB6D`) and the
  temporary quest items of the level (the access card `ds:0xB3D4`, tile
  `0x3033`, and the four keys `ds:0x554F..0x5552`, tiles `0x3044..0x3047`,
  with the states of the key/lock tables `0x6B58` / `0xD157` / `0xB9DE`)
  survive a save/restore.
- **The episode is a real field.** The header stores the episode number (1..3),
  the slot file suffix is derived from it (`saved1.dn2` for episode 2) and the
  reader returns the stored episode instead of filtering on the session episode.
- **A versioned, checked format.** `"DKSV"` magic, the version (2), the snapshot
  kind (hallway / mid-level), the size of the raw `SpawnGlobals` block and a
  CRC32 of the body: a truncated, corrupt, foreign or old-version file is
  rejected instead of being partially applied.
- **The backdrops of the stage pair are loaded on restore** (`sub_1ed50`
  `sub_11a6b`): for an odd stage (the common hallway) the pair of the previous
  even stage is used — the same backdrops the game keeps when it enters the
  hallway.

Restoring a save of another episode (a full episode switch with the assets and
atlases reload) is not done yet; it belongs to the episode selection in the
menu.
