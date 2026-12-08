# Plan 3: richer lighting

This is branch `levels/plan-3`, built on Plan 2. It is client only, apart from one new column in EnvLevelLight.txt, which D2MOO's D2Common
ignores. The code is in `LightFx.cpp`/`LightFx.h`, and every changed place is marked `DYNENV:`.

The user chose all four features: lightning lights the world, a coloured light table, darker nights, and smoother light. The light
sources are defined in a new LightSources.txt.

## LightSources.txt

There is one row per light owner. Rows are keyed by `Type` and `Id`, because the client has no access to the D2 tables' row names. `Name`
is a label; the generator writes the names.

| Column | Meaning |
|---|---|
| `Name` | label |
| `Type` | `missile`, `object` or `monster` |
| `Id` | the owner's row in missiles.txt, objects.txt or monstats.txt |
| `Radius` | light radius in subtiles (at most 18); empty: the original's |
| `Red`, `Green`, `Blue` | light colour; empty: the original's (each) |
| `Intensity` | 0-255; empty: the original's (255) |
| `Flicker`, `FlickerRate` | random intensity loss up to `Flicker` percent, re-rolled every `FlickerRate` frames |
| `Pulse`, `PulsePeriod` | a sine intensity swing of `Pulse` percent over `PulsePeriod` frames |
| `RadiusPulse` | a sine radius swing in subtiles over `PulsePeriod`. Objects cannot use it, because their light is baked for one radius. |

The table is applied where the original creates these lights:

| Light | Where |
|---|---|
| object lights | `OBJECT_SetLight` |
| missile lights | `MISSILE_ClientSpawn` |
| a skill's cast light | `Skills.cpp`, by its client missile |
| monster lights | `Monster.cpp`, and `MonUnique.cpp` for monsters that are not champions |

Champions keep their random colour. Overlay and state lights are unchanged.

Flicker and pulse change the light's intensity every frame. A light that is animated is tracked in a fixed table of 512 entries; past
that, new lights are simply not animated.

The stock rows:

- **Fire objects flicker.** This covers about 55 torches, braziers, fires and candles across all acts. Bonfires and fire pits flicker
  more, candles less. Their colour is left as objects.txt sets it.
- **Fire spells** (firebolt, fireball, blaze, fire wall, inferno, meteor fire) get a warm colour and flicker; the fireball's radius also
  pulses.
- **Lightning spells** (charged bolt, lightning bolt, chain lightning, nova, lightning strike) get a pale blue colour and crackle.
- **Cold and holy spells** (frozen orb, glacial spike, frost nova, holy bolt, blessed hammer) get a tinted colour and pulse.

## Lightning lights the world

`LIGHTFX_AddFlash` makes a light at a world subtile. The light belongs to no unit and shrinks by one subtile a frame until it is gone, so
it lasts about half a second. It is made by `DLIGHTMAP_AddLight` and then detached from its unit, using the original's orphaned-light
path.

- The weather's flash (`ENV_UpdateLightningAndThunder`) lights the land around the player: radius 18, a pale blue-white.
- A server strike (packet 0x2E, Plan 2) lights the ground where it lands: radius 10.

## Darker nights

`EnvLevelLight.txt` gained a `NightScale` column: the percent of ambient light left outdoors at night.

- A row with neither `Level` nor `Act` is the default; the stock default is 65 %.
- A level row, then an act row, overrides it.
- Indoor levels (levels.txt `IsInside`) are not affected.

The night factor is 1 at night and a half at dusk and dawn, and it eases over about four seconds. `ENV_ModulateLight` applies it to the
ambient intensity, so every ambient fill darkens while light sources stay as bright as before.

## Smoother light

On Glide, OpenGL and Direct3D, after every light has been drawn into the 48x48 light grid, `LIGHTFX_SmoothGrid` blurs the grid with a
1-2-1 kernel in both directions. The colour is weighted by intensity, so a dark cell does not grey a lit neighbour. With DirectDraw or GDI
the grid is left as it is.

## Checks and unverified points

- `tools/envtest/run.sh` now also compares EnvLevelLight.txt and LightSources.txt with their compiled-in copies.
- A syntax check (clang with mingw-w64 headers) passes for every changed file. The only error is in original code: `fabs` in Env.cpp,
  which MSVC accepts.
- Nothing has been built with MSVC or run in game. Still to be tuned there: the flicker strength, how dark the night is, and whether the
  blur makes light bleed visibly through walls (it spreads light by at most one cell, 8 subtiles).
