# Plan 1: data-driven weather and environment profiles

Branch `levels/plan-1`. Client only (D2Client.dll); no D2Common, D2Game or network change.

The original weather (`Env.cpp`) knew two things: rain wherever levels.txt `Rain` is set, and, in act 5 only, snow,
chosen by a `switch` over seven level ids. This plan replaces those rules with two tables and adds new kinds of weather,
fog, a weather-dependent light tint and a fade between levels. Per the agreed requirements it **replaces** the original
behaviour (no vanilla switch), and the fog is drawn only by the Glide, OpenGL and Direct3D renderers.

Every changed place in the source carries a `DYNENV:` comment.

## Tables

Both are tab-separated, in `data\global\excel` (MPQ or `-direct`). If a table is missing, the same text compiled into the
DLL (`EnvDefaults.inc`) is used. `tools/gen_env_tables.py` writes both the `.txt` files and `EnvDefaults.inc`. Change the rows
there, not in the outputs.

### Weather.txt: one row per kind of weather

| Column | Meaning |
|---|---|
| `Name` | the profile's name, referenced by LevelEnv.txt |
| `Style` | `none` (fog/tint only), `streak` (rain, sand), `flake` (the snow shapes), `mote` (ash, embers) |
| `CountMin`, `CountRange` | peak particles per shower: Min + roll(Range + 1), at most 1024 |
| `SpeedBase`, `SpeedDepth` | pixels per frame: Base + Depth × depth (0 far … 1 near) |
| `SizeBase`, `SizeDepth` | streak length / flake shape 0..7 / mote length, the same way |
| `Linger` | frames a landed particle stays |
| `Sway` | sideways sway amplitude (flake, mote) |
| `WindMin`, `WindRange` | wind angle, 512 steps per turn: 0 → right, 128 ↓, 256 ←, 384 ↑ |
| `WindStep`, `WindChangeMin`, `WindChangeRange` | how fast the wind turns; frames between wind changes |
| `DayR/G/B`, `DayRamp` (and `Twi…`, `Night…`) | first colour of the 12-entry particle ramp per period of day; Ramp is added across the ramp |
| `DayAlpha`, `TwiAlpha`, `NightAlpha` | particle alpha by period of day |
| `Splashes` | 1: rain splashes on the ground |
| `Sound` | looping sound (sounds.txt index), 0 none; 64 is the original rain loop |
| `LightningRate` | natural storms: about one storm start per that many frames at full strength; 0 never |
| `Phase0Min` … `Phase3Range` | durations of the clear / fade-in / full / fade-out cycle, frames |
| `FogR/G/B`, `FogAlpha`, `FogTop` | fog colour and alpha (0..255) at full strength; FogTop = alpha at the top of the screen in % of the bottom's |
| `TintR/G/B`, `TintIntensity`, `TintBlend` | multiply the ambient light (255 / 100 % = unchanged) at full strength; frames for the light to follow |

### LevelEnv.txt: which weather a level gets

| Column | Meaning |
|---|---|
| `Name` | free text (a row with an empty Name is skipped) |
| `Level` | Levels.txt id; empty for an act default |
| `Act` | 1..5 for an act default: used by any level with levels.txt `Rain` set and no row of its own |
| `Profile`, `AltProfile`, `Chance` | Profile with Chance %, else AltProfile (empty = clear). Re-rolled from the player's seed on entering the level and at the start of each shower |
| `Forced` | held at full strength, never clears (the original's summit) |
| `FadeIn` | frames of fade from black on entering the level |

### Stock rows

The original's weather is kept as profiles: `Rain`, `RainLong` (acts 3/5: 3× full-strength phase), `Snow`, `SnowTundra`,
`SnowSummit`, with the original's counts, winds, colours, alphas and phase lengths, and the act 5 rule "75 % snow, else rain".
New profiles and where they are used:

| Profile | Levels |
|---|---|
| `Storm` (heavy rain, natural lightning, darker blue light) | act 1 outdoors, 20 % of showers |
| `JungleRain` (rain, green haze) | act 3 default |
| `Fog` | Black Marsh (60 %, else rain), Burial Grounds, Great Marsh (50 %, else jungle rain) |
| `Sandstorm` | Rocky Waste, Dry Hills, Far Oasis (35 %), Lost City (50 %) |
| `Ash` | Outer Steppes, Plains of Despair, City of the Damned (70 %, else embers) |
| `Embers` (rising) | River of Flame, Chaos Sanctuary (forced) |
| `Blizzard` | Arreat Summit (forced), Frozen Tundra (30 %) |

## Engine changes (D2Client)

* `EnvTxt.cpp/.h`: a small reader for tab-separated tables, with columns looked up by name. It is reused by the later plans.
* `EnvProfile.cpp/.h`: loads the two tables; `ENVPROFILE_GetLevel` resolves a level's row (its own, else its act's default when levels.txt `Rain` is set).
* `Env.cpp`:
  * `ENV_ResetWeather` picks the profile from the level row and the Chance roll.
  * `ENV_SetRainState` draws counts from the profile.
  * `ENV_SpawnParticle`, `ENV_UpdateWeather` and `ENV_UpdateLightningAndThunder` move and draw the three styles.
  * `ENV_UpdateWeatherIntensity` handles wind and natural lightning.
  * The particle pool grows from 256 to 1024 slots.
  * New:
    * `ENV_UpdateAtmosphere`: the weather's strength from the phase machine, with the tint and fog easing toward it.
    * `ENV_DrawFog`: 8 horizontal alpha bands.
    * `ENV_DrawLevelFade`.
    * `ENV_ModulateLight`, `ENV_GetActLight`.
    * `ENV_GetWeatherSound`, `ENV_GetSplashIntensity`.
* Light tint is applied wherever the act or room light is read:
  * `dLightMap.cpp`: room colour, ambient grid, ambient cache.
  * `dFloor.cpp`: the three flat-ambient vertex fills.
  * `Game.cpp`: `D2GFX_SetAmbientColor`.
* `SoundEnv.cpp`: the weather loop is the profile's `Sound`.
* `dFloor.cpp`: splashes only for profiles with `Splashes`.
* `ViewEffects.cpp`: `ENV_DrawLevelFade` after the warp flash.

## Checks

* `tools/envtest/run.sh` builds the table code natively against stubs and checks that `data/` and the compiled-in defaults agree.
* All changed units pass a clang syntax check against the mingw-w64 headers. The one remaining diagnostic is `fabs` without
  `<cmath>`, which is also present in the unmodified original and is accepted by MSVC.
* **Not yet verified in game**. This needs a Windows MSVC build:
  * that `D2GFX_DrawBoxAlpha` takes its colour as `0x00RRGGBB` (`ENV_PackBoxColour` is the one place to change if the fog shows the wrong hue);
  * the look and tuning of the new profiles.
