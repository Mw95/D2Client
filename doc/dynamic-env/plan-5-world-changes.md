# Plan 5: the world changes during the game

Plan 5 has three parts: walk-in dungeons, map changes and timed events. The server side lives in the D2MOO branch `levels/plan-5`
(fork https://github.com/Mw95/D2MOO). That branch documents the tables in detail in `doc/DynamicEnvironment.md`, so this page covers the
client.

## What the player sees

- **Walk-in dungeons.** Walking into a cave mouth or onto stairs listed in `WalkIn.txt` takes the player through, without a click. The
  next level still loads as before.
- **Map edits.** `MapEdits.txt` rows block or open rectangles of the map when their trigger fires:
  - always;
  - on a timer, with a chance;
  - while the level's weather is at full strength;
  - once a quest flag is set.

  When an edit begins, the players in the level get a gold message. A blocked warp can't be used.
- **Stock events.**
  - Two cave-ins (Cold Plains cave, Tamoe Highland pit) about once every 24 minutes, each lasting 72 seconds.
  - A flood in the Black Marsh during storms.

Seamless act travel (a fade between acts with no load screen) was not part of the chosen scope and is not built.

## Client code

- `WorldFx.h` and `WorldFx.cpp` handle packet 0x2F (`SCMD_HandleSrv2F_MapEdit`, 14 bytes, registered in `SCmd.h`).
  - Each packet carries an edit id, its level, a rectangle in subtiles, a collision mask and an action: 0 undo, 1 block, 2 open.
  - The client keeps the edits of its current level. It applies them to the rooms it has loaded, which keeps its own pathing and
    movement prediction in step with the server.
  - Like the server, it records per subtile the bits it really changed, and undoing restores exactly those.
- `WORLDFX_Update` runs from `ENV_UpdateWeather` and re-applies edits as rooms load. `WORLDFX_Reset` runs when the act is freed in
  `Game.cpp`.
- The collision calls are D2Common ordinals #10129 (set mask) and #10125 (reset mask). The client's import libraries don't list them,
  so `WorldFx.cpp` looks them up with `GetProcAddress`. If the D2Common in use exports them under other ordinals, the client skips
  the edit, and the server still enforces it.

## Data

`tools/gen_env_tables.py` holds the stock rows of `WalkIn.txt` and `MapEdits.txt`. Only the server reads these tables, so the script
writes them to D2MOO and not to the client.

## Unverified

- Nothing has been built with MSVC or run in game.
- The units of lvlwarp.txt `SelectX/Y/DX/DY` were taken to be subtiles.
- The ordinals #10129 and #10125 come from D2MOO's D2Common .def file and were not checked against the 1.10 D2Common.dll.
- The stock edits place no object, so a cave-in shows only as a message and a blocked entrance.
