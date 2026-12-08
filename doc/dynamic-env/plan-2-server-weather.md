# Plan 2: server-authoritative weather, gameplay effects and a data-driven day/night cycle

This is branch `levels/plan-2` in both D2Client and D2MOO. It builds on Plan 1 (`levels/plan-1`), and every change is marked `DYNENV:`.

The server side is in D2MOO; see its `doc/DynamicEnvironment.md`. This session could not push to D2MOO, so the D2MOO branch is in this
repository as a git bundle, `d2moo/levels-plan-2.bundle`; `d2moo/README.md` says how to fetch it.

## What each side does

| Part | Where | What |
|---|---|---|
| 2a | D2MOO D2Common | `EnvCycles.txt`: day/night cycle sets per act, with tick speed and night monster density. `EnvLevelLight.txt`: light per level or act. These replace the hardcoded normal, act 4 and eclipse tables, the act 4 light targets, the act 5 cap and the Rocky Summit override. |
| 2b | D2MOO D2Game, D2Net | The server runs each level's weather from Weather.txt/LevelEnv.txt. It applies the gameplay effects (slower movement, lower resistances, smaller light radius, lightning strikes) and sends packets 0x2D (weather state) and 0x2E (strike). |
| 2c | D2Client | Receives 0x2D and 0x2E. With a D2MOO server it shows the server's weather instead of rolling its own; with an original server it behaves as in Plan 1. |

## Tables

`tools/gen_env_tables.py` writes all four tables. With `--d2moo <D2MOO checkout>`, it also writes D2MOO's copies and the defaults compiled
into D2Common, so client and server read the same rows.

- **Weather.txt** gained server-only columns: `EffectState`, `Stat1-4`/`Value1-4`, `StrikeRate`, `StrikeRadius`, `StrikeSize`,
  `StrikeMin`, `StrikeMax`, `StrikeElem` and `StrikeMissile`. The client ignores them.
- **EnvCycles.txt** and **EnvLevelLight.txt** are read by D2Common only.

Column meanings and the stock values are in D2MOO's `doc/DynamicEnvironment.md`.

## Client changes (2c)

- **SCmd.h**: `gSCmdTable` entries 0x2D (32 bytes) and 0x2E (10 bytes) point at `SCMD_HandleSrv2D_Weather` and
  `SCMD_HandleSrv2E_WeatherStrike`. In the original these slots were empty.
- **Env.h**: the packet layouts and the received state. `gbEnvServerWeather` is set by the first 0x2D of a game and cleared by `ENV_Init`.
- **Env.cpp**:
  - `SCMD_HandleSrv2D_Weather` stores the level, profile (by name), state and frames. When the packet is for the level the client is
    showing, it applies them at once; otherwise `ENV_ResetWeather` applies them on the level change that is still to come.
  - In server mode, `ENV_ResetWeather` takes the server's profile instead of rolling `Chance`. `ENV_SetRainState(1)` no longer re-rolls the
    profile.
  - In server mode, a phase that runs out holds at its end until the server moves it on, instead of advancing locally.
  - `ENV_ApplyServerWeather` enters the server's state through `ENV_SetRainState`. When it skips straight into state 2 or 3 it first draws
    a peak particle count, and it takes the frames left and total from the packet.
  - `SCMD_HandleSrv2E_WeatherStrike` flashes the screen with thunder (`ENV_TriggerLightningFlash`). It spawns the strike's missile as a
    visual only, owned by the local player, as `QUESTSFX_SpawnAmbientMissiles` does; the damage was dealt by the server.
- **EnvProfile**: `ENVPROFILE_FindByName` is now public.

The local wind, particle counts and the profile's own `LightningRate` (ambient flashes without damage) still run on the client.

## Requirements and unverified points

Nothing has been built with MSVC or run in game.

- **D2Net.dll must be D2MOO's, on both client and server.** The original D2Net.dll's size table has 0 for 0x2D and 0x2E. The client splits
  and checks every server packet with it (`D2NET_SERVER_GetServerPacketSize`), so with the original DLL the packet stream breaks.
- For the day/night colours and speeds of 2a to match the server, the client must use D2MOO's D2Common. With the original D2Common.dll,
  the client keeps the vanilla cycle.
- Missile 232 (lightning strike) must make sense as a client-only visual from the player as owner. Untested.
- The weather stat list uses state 111 by default. The server sends its stats like any other state's (packet 0xA8); whether the client
  then predicts the slower movement without rubber-banding has not been tested.
