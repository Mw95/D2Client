#!/usr/bin/env python3
"""Writes the stock dynamic-environment tables (data/global/excel/Weather.txt, LevelEnv.txt) and EnvDefaults.inc, the same text compiled
into D2Client as the fallback used when a table is missing from the MPQs. Edit the rows here and re-run; do not edit the outputs by hand."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

WEATHER_COLS = [
    "Name", "Style", "CountMin", "CountRange", "SpeedBase", "SpeedDepth", "SizeBase", "SizeDepth", "Linger", "Sway",
    "WindMin", "WindRange", "WindStep", "WindChangeMin", "WindChangeRange",
    "DayR", "DayG", "DayB", "DayRamp", "TwiR", "TwiG", "TwiB", "TwiRamp", "NightR", "NightG", "NightB", "NightRamp",
    "DayAlpha", "TwiAlpha", "NightAlpha", "Splashes", "Sound", "LightningRate",
    "Phase0Min", "Phase0Range", "Phase1Min", "Phase1Range", "Phase2Min", "Phase2Range", "Phase3Min", "Phase3Range",
    "FogR", "FogG", "FogB", "FogAlpha", "FogTop", "TintR", "TintG", "TintB", "TintIntensity", "TintBlend",
    # Read by the server (D2MOO D2Game) only.
    "EffectState", "Stat1", "Value1", "Stat2", "Value2", "Stat3", "Value3", "Stat4", "Value4",
    "StrikeRate", "StrikeRadius", "StrikeSize", "StrikeMin", "StrikeMax", "StrikeElem", "StrikeMissile", "*Comment",
]

# Server-side gameplay, by profile. While the weather is above half strength each player in the level carries a stat list with these
# itemstatcost.txt stats, under states.txt EffectState (empty: state 111, unused by the original game). StrikeRate: strikes per minute at full
# strength, StrikeRadius subtiles from a random player, hitting everything within StrikeSize subtiles for StrikeMin-StrikeMax damage of
# StrikeElem (never lethal), shown on the clients as missiles.txt StrikeMissile (a row name or number).
MUD = [("velocitypercent", -5)]
GAMEPLAY = {
    "Rain": dict(stats=MUD),
    "RainLong": dict(stats=MUD),
    "Snow": dict(stats=[("velocitypercent", -10)]),
    "SnowTundra": dict(stats=[("velocitypercent", -10)]),
    "SnowSummit": dict(stats=[("velocitypercent", -10)]),
    "Storm": dict(stats=MUD, strike=[6, 20, 3, 15, 45, "ltng", 232]),
    "JungleRain": dict(stats=MUD + [("poisonresist", -10)]),
    "Blizzard": dict(stats=[("velocitypercent", -20), ("coldresist", -20)]),
    "Sandstorm": dict(stats=[("velocitypercent", -10), ("item_lightradius", -3)]),
    "Ash": dict(stats=[("fireresist", -10)]),
    "Embers": dict(stats=[("fireresist", -20)]),
    "Fog": dict(stats=[("item_lightradius", -4)]),
}

def gameplay(name):
    g = GAMEPLAY.get(name, {})
    stats = (g.get("stats", []) + [("", "")] * 4)[:4]
    return [""] + [c for st in stats for c in st] + (g.get("strike") or [""] * 7)

VANILLA_PHASES = [7500, 7500, 250, 250, 3000, 3000, 125, 50]
LONG_PHASES = [7500, 7500, 250, 250, 9000, 3000, 125, 50]          # acts 3 and 5 triple the full-strength phase
NO_FOG = [0, 0, 0, 0, 100]
NO_TINT = [255, 255, 255, 100, 150]
RAIN_RAMPS = [98, 123, 98, -73, 45, 55, 45, -36, 25, 30, 25, -22]
WIND_RAIN = [92, 71, 2, 125, 375]

def row(name, style, count, speed, size, linger, sway, wind, ramps, alpha, splashes, sound, lightning, phases, fog, tint, comment):
    return [name, style, *count, *speed, *size, linger, sway, *wind, *ramps, *alpha, splashes, sound, lightning, *phases, *fog, *tint,
            *gameplay(name), comment]

WEATHER = [
    # --- the original game's weather, as profiles -----------------------------------------------------------------------------------------
    row("Rain", "streak", [32, 224], [15, 15], [4, 8], 3, 0, WIND_RAIN, RAIN_RAMPS, [127, 255, 255], 1, 64, 0,
        VANILLA_PHASES, NO_FOG, NO_TINT, "the original rain (acts 1, 2, 4)"),
    row("RainLong", "streak", [32, 224], [15, 15], [4, 8], 3, 0, WIND_RAIN, RAIN_RAMPS, [127, 255, 255], 1, 64, 0,
        LONG_PHASES, NO_FOG, NO_TINT, "the original rain of acts 3 and 5: the full-strength phase lasts three times as long"),
    row("Snow", "flake", [32, 56], [8, 28], [0, 7], 1, 2, [42, 170, 1, 250, 875], [120, 120, 120, 73, 0, 0, 0, 0, 0, 0, 0, 0],
        [200, 160, 80], 0, 0, 0, LONG_PHASES, NO_FOG, NO_TINT, "the original snow around Harrogath"),
    row("SnowTundra", "flake", [32, 112], [8, 28], [1, 7], 1, 2, [170, 56, 1, 250, 875], [120, 120, 120, 73, 0, 0, 0, 0, 0, 0, 0, 0],
        [200, 160, 80], 0, 0, 0, LONG_PHASES, NO_FOG, NO_TINT, "the original snow of the Frozen Tundra"),
    row("SnowSummit", "flake", [256, 0], [8, 28], [1, 7], 1, 2, [28, 28, 1, 250, 875], [120, 120, 120, 73, 0, 0, 0, 0, 0, 0, 0, 0],
        [200, 160, 80], 0, 0, 0, LONG_PHASES, NO_FOG, NO_TINT, "the original forced snow of the summit and the temple entrance"),
    # --- new weather ---------------------------------------------------------------------------------------------------------------------
    row("Storm", "streak", [200, 120], [18, 16], [6, 10], 3, 0, [100, 50, 2, 100, 300], [90, 110, 120, -60, 45, 55, 60, -30, 25, 30, 35, -18],
        [140, 255, 255], 1, 64, 900, [9000, 9000, 300, 200, 2500, 2000, 300, 100], [70, 80, 100, 50, 130], [185, 195, 225, 80, 180],
        "heavy rain with lightning, darker and bluer light"),
    row("JungleRain", "streak", [32, 224], [15, 15], [4, 8], 3, 0, WIND_RAIN, RAIN_RAMPS, [127, 255, 255], 1, 64, 0,
        LONG_PHASES, [90, 120, 90, 45, 140], [230, 255, 230, 95, 200], "act 3 rain with a green haze"),
    row("Blizzard", "flake", [600, 300], [14, 30], [2, 6], 1, 3, [10, 40, 2, 150, 400], [150, 150, 160, 80, 0, 0, 0, 0, 0, 0, 0, 0],
        [220, 180, 110], 0, 0, 0, [6000, 4000, 300, 200, 6000, 4000, 300, 100], [215, 220, 235, 110, 140], [220, 225, 245, 85, 150],
        "dense wind-driven snow that cuts visibility"),
    row("Sandstorm", "streak", [250, 200], [20, 18], [2, 4], 1, 0, [4, 22, 1, 150, 400], [196, 160, 96, -40, 150, 115, 70, -30, 70, 55, 35, -20],
        [170, 170, 140], 0, 0, 0, [6000, 6000, 400, 200, 2500, 2000, 400, 100], [180, 140, 80, 80, 150], [255, 215, 160, 90, 200],
        "fast sideways sand, an orange haze"),
    row("Ash", "mote", [80, 120], [3, 4], [1, 1], 2, 2, [118, 20, 1, 300, 600], [150, 145, 140, -60, 110, 105, 100, -40, 70, 65, 65, -20],
        [200, 170, 120], 0, 0, 0, [3000, 3000, 300, 200, 6000, 4000, 300, 100], [90, 75, 70, 50, 120], [235, 215, 205, 90, 200],
        "slow grey ash drifting down"),
    row("Embers", "mote", [60, 80], [2, 4], [1, 2], 1, 3, [372, 24, 1, 200, 500], [255, 150, 50, -90, 255, 140, 45, -90, 255, 120, 40, -90],
        [255, 255, 255], 0, 0, 0, [1000, 1000, 200, 100, 8000, 4000, 200, 100], [120, 30, 10, 40, 150], [255, 205, 175, 100, 200],
        "glowing embers rising from the fire"),
    row("Fog", "none", [0, 0], [0, 0], [0, 0], 0, 0, [128, 0, 1, 500, 500], [0] * 12, [0, 0, 0], 0, 0, 0,
        [4000, 4000, 600, 300, 6000, 4000, 600, 300], [150, 160, 170, 110, 140], [210, 215, 230, 85, 250], "a fog bank with no particles"),
]

LEVEL_COLS = ["Name", "Level", "Act", "Profile", "AltProfile", "Chance", "Forced", "FadeIn"]

LEVELS = [
    # Act defaults: any level whose levels.txt Rain is set and that has no row of its own.
    ["act 1 default", "", 1, "Rain", "Storm", 80, 0, 0],
    ["act 2 default", "", 2, "Rain", "", 100, 0, 0],
    ["act 3 default", "", 3, "JungleRain", "", 100, 0, 0],
    ["act 4 default", "", 4, "Rain", "", 100, 0, 0],
    ["act 5 default", "", 5, "Snow", "", 100, 0, 0],
    # Act 1
    ["Black Marsh", 6, "", "Fog", "Rain", 60, 0, 0],
    ["Burial Grounds", 17, "", "Fog", "", 100, 0, 0],
    # Act 2: the desert
    ["Rocky Waste", 41, "", "Sandstorm", "", 35, 0, 0],
    ["Dry Hills", 42, "", "Sandstorm", "", 35, 0, 0],
    ["Far Oasis", 43, "", "Sandstorm", "", 35, 0, 0],
    ["Lost City", 44, "", "Sandstorm", "", 50, 0, 0],
    # Act 3
    ["Great Marsh", 77, "", "Fog", "JungleRain", 50, 0, 0],
    # Act 4
    ["Outer Steppes", 104, "", "Ash", "", 100, 0, 12],
    ["Plains of Despair", 105, "", "Ash", "", 100, 0, 0],
    ["City of the Damned", 106, "", "Ash", "Embers", 70, 0, 0],
    ["River of Flame", 107, "", "Embers", "", 100, 1, 12],
    ["Chaos Sanctuary", 108, "", "Embers", "", 100, 1, 0],
    # Act 5: the original rules (75 % snow, otherwise rain) and the new blizzard
    ["Harrogath", 109, "", "Snow", "RainLong", 75, 0, 0],
    ["Bloody Foothills", 110, "", "Snow", "RainLong", 75, 0, 0],
    ["Frigid Highlands", 111, "", "Snow", "RainLong", 75, 0, 0],
    ["Arreat Plateau", 112, "", "Snow", "RainLong", 75, 0, 0],
    ["Frozen Tundra", 117, "", "SnowTundra", "Blizzard", 70, 0, 0],
    ["Arreat Summit", 120, "", "Blizzard", "", 100, 1, 12],
    ["Nihlathak's Temple", 121, "", "SnowSummit", "", 100, 1, 0],
]

# --- day/night cycle (D2Common) ----------------------------------------------------------------------------------------------------------
# One set has six cycles (sunrise, morning, noon, afternoon, sunset, night). TicksBegin is in degrees of the 360-degree day; TickSpeed is the
# ticks added per environment update while that cycle is current (the original: 1, 2 at night; 10 at night in act 3; 16 always in act 4);
# MonDensity scales monster population in percent while that cycle is current (100 = unchanged). Sets are chosen by name: "act<N>eclipse" or
# "act<N>" when present, otherwise "eclipse" or "normal".
CYCLE_COLS = ["Set", "Cycle", "TicksBegin", "Period", "Red", "Green", "Blue", "TickSpeed", "MonDensity", "*Comment"]
CYCLE_NAMES = ["sunrise", "morning", "noon", "afternoon", "sunset", "night"]

def cycle_set(name, cycles, comment):
    return [[name, i, *c, comment if i == 0 else ""] for i, c in enumerate(cycles)]

CYCLES = (
    cycle_set("normal", [[320, "dawn", 125, 144, 243, 1, 100], [340, "dawn", 208, 184, 131, 1, 100], [0, "day", 255, 255, 255, 1, 100],
                         [160, "dusk", 255, 255, 255, 1, 100], [180, "dusk", 194, 152, 193, 1, 100], [200, "night", 125, 144, 243, 2, 125]],
              "the original cycle; nights spawn 25 % more monsters")
    + cycle_set("act3", [[320, "dawn", 125, 144, 243, 1, 100], [340, "dawn", 208, 184, 131, 1, 100], [0, "day", 255, 255, 255, 1, 100],
                         [160, "dusk", 255, 255, 255, 1, 100], [180, "dusk", 194, 152, 193, 1, 100], [200, "night", 125, 144, 243, 10, 125]],
                "the original act 3: nights pass five times as fast")
    + cycle_set("act4", [[340, "dawn", 243, 70, 243, 16, 100], [350, "dawn", 208, 184, 131, 16, 100], [0, "day", 255, 20, 20, 16, 100],
                         [180, "dusk", 255, 255, 30, 16, 100], [190, "dusk", 20, 152, 193, 16, 100], [200, "night", 125, 144, 243, 16, 100]],
                "the original act 4 colours, cycling sixteen times as fast")
    + cycle_set("eclipse", [[300, "dawn", 0, 30, 243, 1, 150], [0, "day", 0, 30, 244, 1, 150], [60, "dusk", 0, 30, 243, 1, 150],
                            [120, "night", 0, 30, 243, 1, 150], [180, "night", 0, 30, 244, 1, 150], [240, "night", 0, 30, 243, 1, 150]],
                "the Tainted Sun; monsters are 50 % denser while it lasts")
)

# Light per level or act (D2Common). Intensity > 0 fixes the light level instead of following the sun (Lerp 1 moves there one step per
# update); MaxIntensity caps the sun; Red/Green/Blue, when set, replace the cycle colour.
# NightScale (D2Client only): the ambient light outdoors at night, in percent; a row with neither Level nor Act is the default for every
# outdoor level. Indoor levels (levels.txt IsInside) keep their light.
LIGHT_COLS = ["Name", "Level", "Act", "Intensity", "MaxIntensity", "Lerp", "Red", "Green", "Blue", "NightScale", "*Comment"]
LIGHT = [
    ["outdoors default", "", "", "", "", "", "", "", "", 65, "nights are darker, so that torches and spells stand out"],
    ["act 4 default", "", 4, 16, "", 1, "", "", "", "", "the original act 4 darkness"],
    ["act 5 default", "", 5, "", 170, "", "", "", "", "", "the original act 5 cap on daylight"],
    ["The Pandemonium Fortress", 103, "", 128, "", 1, "", "", "", "", ""],
    ["Outer Steppes", 104, "", 64, "", 1, "", "", "", "", ""],
    ["Plains of Despair", 105, "", 56, "", 1, "", "", "", "", ""],
    ["City of the Damned", 106, "", 48, "", 1, "", "", "", "", ""],
    ["Arreat Summit", 120, "", 200, "", 0, 245, 240, 255, "", "the original bright summit"],
]

# --- light sources (D2Client) ----------------------------------------------------------------------------------------------------------
# One row per light owner: Type missile, object or monster, and its row number (missiles.txt, objects.txt, monstats.txt; Name is a label).
# Radius (subtiles, at most 18), Red/Green/Blue and Intensity replace the original's values when set. Flicker: random intensity loss up to
# that percent, re-rolled every FlickerRate frames. Pulse: a sine intensity swing of that percent over PulsePeriod frames. RadiusPulse: a
# sine radius swing in subtiles over PulsePeriod (not for objects, whose light is baked).
LIGHTSRC_COLS = ["Name", "Type", "Id", "Radius", "Red", "Green", "Blue", "Intensity", "Flicker", "FlickerRate", "Pulse", "PulsePeriod",
                 "RadiusPulse", "*Comment"]

def torch(name, oid, flicker=25, rate=3):
    return [name, "object", oid, "", "", "", "", "", flicker, rate, "", "", "", ""]

def spell(name, mid, rgb=("", "", ""), pulse="", period="", radius_pulse="", flicker="", rate="", comment=""):
    return [name, "missile", mid, "", *rgb, "", flicker, rate, pulse, period, radius_pulse, comment]

LIGHTSRC = [
    # Fire objects flicker; candles a little, bonfires a lot.
    torch("Brazier", 29), torch("Candles 1", 33, 12, 2), torch("Candles 2", 34, 12, 2), torch("Tiki torch", 37), torch("Wall torch", 38),
    torch("Rogue bonfire", 39, 35, 2), torch("Rogue torch 48", 48), torch("Rogue torch 49", 49), torch("Brazier 3", 101),
    torch("Floor brazier", 102), torch("Jungle torch", 117), torch("Small fire", 160, 35, 2), torch("Medium fire", 161, 35, 2),
    torch("Large fire", 162, 35, 2), torch("Flame", 273), torch("Act 2 cellar brazier", 283), torch("Act 2 brazier", 285),
    torch("Act 2 tall brazier", 286), torch("Act 2 small brazier", 287), torch("Wall torch left", 296), torch("Wall torch right", 297),
    torch("Sewer torch", 327), torch("Kurast torch", 328), torch("Hellfire 1", 345, 30, 2), torch("Hellfire 2", 346, 30, 2),
    torch("Hellfire 3", 347, 30, 2), torch("Hell brazier 358", 358), torch("Hell brazier 359", 359), torch("Kurast town torch", 370),
    torch("Act 4 hell brazier", 400), torch("Hell brazier 403", 403), torch("Fortress brazier 1", 408), torch("Fortress brazier 2", 409),
    torch("Pot of torch", 411), torch("Fire pit", 412, 35, 2), torch("Act 5 torch 1", 434), torch("Act 5 camp fire", 435, 35, 2),
    torch("Act 5 town torch", 436), torch("Act 5 torch 2", 437), torch("Ice cave torch 1", 480), torch("Ice cave torch 2", 481),
    torch("Tiki torch 2", 482), torch("Baal's lair torch 1", 489), torch("Baal's lair torch 2", 490), torch("Temple torch 514", 514),
    torch("Temple torch 515", 515), torch("Red Baal's lair torch 1", 536), torch("Red Baal's lair torch 2", 537),
    torch("Temple candles", 538, 12, 2), torch("Summit torch", 552), torch("Baal torch big", 560), torch("Fire place", 570, 35, 2),
    # Spells: fire flickers warm, lightning crackles, cold glows.
    spell("Firebolt", 58, ("255", "150", "60"), flicker=20, rate=2),
    spell("Fireball", 62, ("255", "140", "50"), flicker=25, rate=2, radius_pulse=1, period=6),
    spell("Blaze", 67, ("255", "120", "40"), flicker=30, rate=2),
    spell("Fire wall", 69, ("255", "120", "40"), flicker=30, rate=2),
    spell("Inferno 1", 60, ("255", "130", "40"), flicker=30, rate=1),
    spell("Inferno 2", 61, ("255", "130", "40"), flicker=30, rate=1),
    spell("Meteor fire", 240, ("255", "110", "30"), flicker=30, rate=2),
    spell("Charged bolt", 56, ("170", "190", "255"), flicker=50, rate=1),
    spell("Lightning bolt", 98, ("190", "210", "255"), flicker=40, rate=1),
    spell("Chain lightning", 93, ("190", "210", "255"), flicker=40, rate=1),
    spell("Nova", 90, ("170", "190", "255"), flicker=40, rate=1),
    spell("Lightning strike", 232, ("200", "215", "255"), flicker=40, rate=1),
    spell("Frozen orb", 260, ("150", "200", "255"), pulse=25, period=20),
    spell("Glacial spike", 96, ("150", "200", "255"), pulse=20, period=16),
    spell("Frost nova", 119, ("150", "200", "255"), pulse=20, period=12),
    spell("Holy bolt", 55, ("255", "245", "200"), pulse=20, period=16),
    spell("Blessed hammer", 92, ("200", "220", "255"), pulse=30, period=12),
]

# --- dynamic level generation (D2MOO D2Common, Plan 4) ------------------------------------------------------------------------------
# LevelShuffle.txt: the dungeons of one Group trade entrances per game. Outside is the level with the entrance (a warp), Inside the
# dungeon's first level. Only side areas: the quest path and its waypoints stay where they are. Rows whose warp is not found are left out.
SHUFFLE_COLS = ["Name", "Group", "Outside", "Inside", "*Comment"]
SHUFFLE = [
    ["Den of Evil", "act1", 2, 8, "Blood Moor"],
    ["Cave", "act1", 3, 9, "Cold Plains"],
    ["Hole", "act1", 6, 11, "Black Marsh"],
    ["Forgotten Tower", "act1", 6, 20, "Black Marsh"],
    ["Pit", "act1", 7, 12, "Tamoe Highland"],
    ["Stony Tomb", "act2", 41, 55, "Rocky Waste"],
    ["Ancient Tunnels", "act2", 44, 65, "Lost City"],
    ["Spider Cave", "act3", 76, 84, "Spider Forest"],
    ["Swampy Pit", "act3", 78, 86, "Flayer Jungle"],
    ["Ruined Temple", "act3", 80, 94, "Kurast Bazaar"],
    ["Disused Fane", "act3", 80, 95, "Kurast Bazaar"],
    ["Forgotten Reliquary", "act3", 81, 96, "Upper Kurast"],
    ["Forgotten Temple", "act3", 81, 97, "Upper Kurast"],
    ["Ruined Fane", "act3", 82, 98, "Kurast Causeway"],
    ["Disused Reliquary", "act3", 82, 99, "Kurast Causeway"],
    ["Drifter Cavern", "act5", 115, 116, "Glacial Trail"],
    ["Icy Cellar", "act5", 118, 119, "Ancients' Way"],
]

# LevelBiomes.txt: with Chance percent per game, the band along one Side (N, E, S, W or any) of a wilderness level, Depth percent of the
# level deep, uses the tile substitutions of level SubFrom (or SubType/SubTheme when set) instead of its own. The donor must use the same
# tiles (levels.txt LevelType) or its substitutions find nothing to replace.
BIOME_COLS = ["Name", "Level", "Side", "Depth", "Chance", "SubFrom", "SubType", "SubTheme", "*Comment"]
BIOMES = [
    ["Blood Moor woods", 2, "any", 30, 50, 5, "", "", "a strip of Dark Wood"],
    ["Cold Plains marsh", 3, "any", 30, 50, 6, "", "", "a strip of Black Marsh"],
    ["Stony Field highland", 4, "any", 30, 50, 7, "", "", "a strip of Tamoe Highland"],
    ["Dark Wood clearing", 5, "any", 25, 40, 3, "", "", "a strip of Cold Plains"],
    ["Black Marsh fields", 6, "any", 25, 40, 4, "", "", "a strip of Stony Field"],
    ["Rocky Waste dunes", 41, "any", 30, 50, 42, "", "", "a strip of Dry Hills"],
    ["Dry Hills oasis", 42, "any", 30, 40, 43, "", "", "a strip of Far Oasis"],
    ["Far Oasis ruins", 43, "any", 30, 40, 44, "", "", "a strip of Lost City"],
]

# MazeLayouts.txt: maze levels whose rooms grow over a cellular-automaton cave map. Fill: percent of cells alive at the start; Steps:
# smoothing passes; a dead cell comes alive with at least Birth live neighbours, a live one stays with at least Survive; Rooms: percent of
# the level's lvlmaze.txt room count. Used where the original grows a maze at random: act 1 caves, crypts, jail, catacombs and barracks,
# and the levels that use the common maze builder (tombs, lairs, act 3 dungeons and sewers, act 5 ice caves). The open area is kept
# within one and a half times the rooms wanted, so the walls shape the level.
MAZE_COLS = ["Name", "Level", "Style", "Fill", "Steps", "Birth", "Survive", "Rooms", "*Comment"]
MAZES = [
    ["Den of Evil", 8, "cave", 50, 2, 5, 4, 100, ""],
    ["Cave Level 1", 9, "cave", 50, 2, 5, 4, 100, ""],
    ["Cave Level 2", 13, "cave", 50, 2, 5, 4, 110, ""],
    ["Hole Level 1", 11, "cave", 45, 1, 5, 3, 100, "stringier"],
    ["Hole Level 2", 15, "cave", 45, 1, 5, 3, 110, "stringier"],
    ["Pit Level 1", 12, "cave", 55, 2, 5, 4, 100, "rounder"],
    ["Pit Level 2", 16, "cave", 55, 2, 5, 4, 110, "rounder"],
    ["Stony Tomb Level 1", 55, "cave", 50, 2, 5, 4, 100, "tomb corridors on a cave plan"],
    ["Stony Tomb Level 2", 59, "cave", 50, 2, 5, 4, 100, ""],
    ["Crystalline Passage", 113, "cave", 50, 2, 5, 4, 100, ""],
    ["Glacial Trail", 115, "cave", 45, 1, 5, 3, 100, ""],
]

# LevelVariance.txt: per game, a level's size (outdoor levels of acts 1, 2, 4 and 5) and monster density are scaled by a percent rolled
# between Min and Max, and Weather (a comma list of Weather.txt profiles; none: no weather) picks the profile used instead of the LevelEnv.txt row's Profile.
VARIANCE_COLS = ["Name", "Level", "SizeMin", "SizeMax", "DensityMin", "DensityMax", "Weather", "*Comment"]
VARIANCE = [
    ["Blood Moor", 2, 90, 110, 85, 120, "", ""],
    ["Cold Plains", 3, 90, 115, 85, 125, "Rain,Fog", ""],
    ["Stony Field", 4, 90, 115, 85, 125, "", ""],
    ["Dark Wood", 5, 90, 115, 90, 130, "Rain,Fog", ""],
    ["Black Marsh", 6, 90, 115, 90, 130, "Fog,Storm", ""],
    ["Tamoe Highland", 7, 90, 115, 90, 130, "", ""],
    ["Rocky Waste", 41, 90, 115, 85, 125, "Sandstorm,none", ""],
    ["Dry Hills", 42, 90, 115, 85, 125, "Sandstorm,none", ""],
    ["Far Oasis", 43, 90, 115, 85, 125, "", ""],
    ["Lost City", 44, 90, 110, 90, 130, "Sandstorm,none", ""],
    ["Bloody Foothills", 110, 100, 100, 85, 125, "Snow,Blizzard", "act 5 sizes are fixed by its linker"],
    ["Frigid Highlands", 111, 100, 100, 85, 125, "Snow,Blizzard", ""],
    ["Arreat Plateau", 112, 100, 100, 85, 125, "Snow,Blizzard", ""],
]

# --- the world changes during the game (D2MOO D2Game, Plan 5) ------------------------------------------------------------------------
# WalkIn.txt: warps in Level (any, or the lvlwarp.txt row Warp) take a player who walks into their selection box (grown by Margin
# subtiles), without a click. The player must walk out of the box again before the next one takes them, so arriving never bounces back.
WALKIN_COLS = ["Name", "Level", "Warp", "Margin", "*Comment"]
WALKIN = [
    ["Blood Moor", 2, "", 0, "Den of Evil mouth"], ["Cold Plains", 3, "", 0, "cave mouth"], ["Black Marsh", 6, "", 0, "Hole and tower"],
    ["Tamoe Highland", 7, "", 0, "Pit mouth"], ["Den of Evil", 8, "", 0, ""], ["Cave Level 1", 9, "", 0, ""], ["Hole Level 1", 11, "", 0, ""],
    ["Pit Level 1", 12, "", 0, ""], ["Cave Level 2", 13, "", 0, ""], ["Hole Level 2", 15, "", 0, ""], ["Pit Level 2", 16, "", 0, ""],
    ["Rocky Waste", 41, "", 0, "Stony Tomb"], ["Lost City", 44, "", 0, "Ancient Tunnels"], ["Stony Tomb Level 1", 55, "", 0, ""],
    ["Stony Tomb Level 2", 59, "", 0, ""], ["Ancient Tunnels", 65, "", 0, ""],
    ["Spider Forest", 76, "", 0, "Spider Cave and Spider Cavern"], ["Flayer Jungle", 78, "", 0, "Swampy Pit and Flayer Dungeon"],
    ["Spider Cave", 84, "", 0, ""], ["Swampy Pit Level 1", 86, "", 0, ""],
    ["Glacial Trail", 115, "", 0, ""], ["Drifter Cavern", 116, "", 0, ""], ["Ancients' Way", 118, "", 0, ""], ["Icy Cellar", 119, "", 0, ""],
]

# MapEdits.txt: a rectangle of SizeX x SizeY subtiles, centred OffsetX/OffsetY subtiles from the anchor, is blocked (collision bits Mask
# set) or opened (Mask cleared) while the trigger holds, with an optional Object (objects.txt row, mode ObjMode) as its visible part.
# Anchor: warp (a warp tile; AnchorId: its lvlwarp.txt row, empty: the first found), object (an object of class AnchorId) or level (the
# level's top-left corner). A blocked warp takes no one. Trigger: always; timer (every Period frames, with Chance percent, for Duration
# frames); weather (while the level's weather is at full strength); quest (once a player in the game has quest Quest's flag QuestFlag;
# 0 is "completed"). Message is shown to the players in the level when the edit begins. At most 64 rows. 25 frames are one second.
MAPEDIT_COLS = ["Name", "Level", "Anchor", "AnchorId", "OffsetX", "OffsetY", "SizeX", "SizeY", "Action", "Mask", "Object", "ObjMode",
                "Trigger", "Period", "Duration", "Chance", "Quest", "QuestFlag", "Message", "*Comment"]
MAPEDITS = [
    ["Cold Plains cave-in", 3, "warp", "", 0, 0, 6, 6, "block", 4101, "", "", "timer", 9000, 1800, 25, "", "",
     "The ground shakes. Rocks have buried the cave mouth.", "about once in 24 minutes, for 72 seconds"],
    ["Tamoe Highland cave-in", 7, "warp", "", 0, 0, 6, 6, "block", 4101, "", "", "timer", 9000, 1800, 25, "", "",
     "The ground shakes. Rocks have buried the pit.", ""],
    ["Black Marsh flood", 6, "warp", "", 0, 0, 6, 6, "block", 4101, "", "", "weather", "", "", "", "", "",
     "The rising water floods a passage.", "while the marsh's fog or storm is at full strength"],
]

def text(cols, rows):
    return "\r\n".join("\t".join(str(c) for c in r) for r in [cols] + rows) + "\r\n"

def c_literal(s):
    out = []
    for line in s.split("\r\n")[:-1]:
        out.append('    "' + line.replace("\\", "\\\\").replace('"', '\\"').replace("\t", "\\t") + '\\r\\n"')
    return "\n".join(out)

def write_inc(path, header, tables):
    with open(path, "w", newline="\n") as f:
        f.write(header)
        f.write("\n\n".join("static const char %s[] =\n%s;" % (var, c_literal(body)) for var, body in tables) + "\n")

if __name__ == "__main__":
    import argparse
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--d2moo", help="path of a D2MOO checkout: also write its copies of the tables and D2Common's EnvDefaults.inc")
    args = ap.parse_args()

    weather, levels = text(WEATHER_COLS, WEATHER), text(LEVEL_COLS, LEVELS)
    cycles, light = text(CYCLE_COLS, CYCLES), text(LIGHT_COLS, LIGHT)
    lightsrc = text(LIGHTSRC_COLS, LIGHTSRC)
    files = (("Weather.txt", weather), ("LevelEnv.txt", levels), ("EnvCycles.txt", cycles), ("EnvLevelLight.txt", light),
             ("LightSources.txt", lightsrc))
    shuffle, biomes = text(SHUFFLE_COLS, SHUFFLE), text(BIOME_COLS, BIOMES)
    mazes, variance = text(MAZE_COLS, MAZES), text(VARIANCE_COLS, VARIANCE)
    walkin, mapedits = text(WALKIN_COLS, WALKIN), text(MAPEDIT_COLS, MAPEDITS)
    d2moo_only = (("LevelShuffle.txt", shuffle), ("LevelBiomes.txt", biomes), ("MazeLayouts.txt", mazes), ("LevelVariance.txt", variance),
                  ("WalkIn.txt", walkin), ("MapEdits.txt", mapedits))
    roots = [ROOT] + ([args.d2moo] if args.d2moo else [])
    for root in roots:
        os.makedirs(os.path.join(root, "data", "global", "excel"), exist_ok=True)
        for name, body in files:
            if root != ROOT and name == "LightSources.txt":
                continue    # read by D2Client only
            with open(os.path.join(root, "data", "global", "excel", name), "w", newline="") as f:
                f.write(body)
        if root != ROOT:
            for name, body in d2moo_only:    # read by D2Common only
                with open(os.path.join(root, "data", "global", "excel", name), "w", newline="") as f:
                    f.write(body)
    write_inc(os.path.join(ROOT, "EnvDefaults.inc"),
              "//  EnvDefaults.inc -- generated by tools/gen_env_tables.py; do not edit. The stock Weather.txt, LevelEnv.txt, EnvLevelLight.txt and\n"
              "//  LightSources.txt, compiled in as the fallback used when a table is not in the MPQs.\n\n",
              [("gszEnvDefaultWeatherTxt", weather), ("gszEnvDefaultLevelEnvTxt", levels),
               ("gszEnvDefaultEnvLevelLightTxt", light), ("gszEnvDefaultLightSourcesTxt", lightsrc)])
    if args.d2moo:
        write_inc(os.path.join(args.d2moo, "source", "D2Common", "src", "DataTbls", "EnvDefaults.inc"),
                  "//  EnvDefaults.inc -- generated by D2Client's tools/gen_env_tables.py --d2moo; do not edit. The stock dynamic-environment\n"
                  "//  tables, compiled in as the fallback used when a table is not in the MPQs.\n\n",
                  [("gszEnvDefaultWeatherTxt", weather), ("gszEnvDefaultLevelEnvTxt", levels),
                   ("gszEnvDefaultEnvCyclesTxt", cycles), ("gszEnvDefaultEnvLevelLightTxt", light),
                   ("gszEnvDefaultLevelShuffleTxt", shuffle), ("gszEnvDefaultLevelBiomesTxt", biomes),
                   ("gszEnvDefaultMazeLayoutsTxt", mazes), ("gszEnvDefaultLevelVarianceTxt", variance),
                   ("gszEnvDefaultWalkInTxt", walkin), ("gszEnvDefaultMapEditsTxt", mapedits)])
