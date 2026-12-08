# Plan 4: dynamic level generation

This is branch `levels/plan-4`, built on Plan 3. The work is in D2MOO (D2Common's level generator and D2Game). Its commits are in
branch `levels/plan-4` of the fork https://github.com/Mw95/D2MOO, and the full description is in that branch's `doc/DynamicEnvironment.md`. D2Client itself does not change: the client builds its maps with
the same D2Common and the same game seed as the server, so it gets the same levels. It must use D2MOO's D2Common, because a client with
the original D2Common would build different maps from the server.

The user chose:

- side-area shuffle (side areas only);
- multi-biome levels;
- a new generator;
- random level properties.

It is always on, with the data tables deciding everything.

| Table | What it does |
|---|---|
| `LevelShuffle.txt` | Per game, the side dungeons of an act trade entrances; both ends of each warp are rewritten. Stock groups: act 1 Den of Evil, Cave, Hole, Forgotten Tower, Pit; act 2 Stony Tomb, Ancient Tunnels; act 3 Spider Cave, Swampy Pit, the six Kurast temples; act 5 Drifter Cavern, Icy Cellar. Main-path quest levels and waypoints stay. |
| `MazeLayouts.txt` | Maze levels grow over a cellular-automaton cave map instead of a random walk, reusing the maze room presets. Stock: the act 1 caves, Hole and Pit, Stony Tomb, Crystalline Passage, Glacial Trail. |
| `LevelBiomes.txt` | A band along one side of a wilderness level uses a neighbouring level's tile substitutions. Stock: pairs of acts 1 and 2. |
| `LevelVariance.txt` | Per game, a level's size and monster density are rolled between Min and Max, and its weather profile is picked from a list. |

All four are written by `tools/gen_env_tables.py --d2moo`, which keeps them in D2MOO's `data/global/excel/` and its compiled-in
`EnvDefaults.inc`. They are not copied here because only D2Common and D2Game read them.

## The new generator

The user asked for a new generator type. It was built as a new layout algorithm for maze levels, not as a new levels.txt DrlgType. A new
type would need its own room, tile and population code everywhere the engine switches on the type. The cave layout uses the maze's
existing room presets, so it needs no new tiles, and special rooms (entrances, bosses, chests) are placed exactly as before.

D2MOO's `tools/dynlevels/run.sh` is its determinism test. It builds 8000 maps and checks:

- the same seed gives the same map;
- each map is connected and has a closed border;
- maps are distinct and of the wanted size;
- a fixed checksum, matched by gcc and clang.

## Unverified

- Nothing has been built with MSVC or run in game.
- The shuffle has only been reasoned through: every place that reads warps uses the per-act table it rewrites.
- Level sizes outside the original's were not tried in every act's linker. Act 3's jungles keep their sizes.
- The stock biome pairs are guesses at good-looking combinations.
