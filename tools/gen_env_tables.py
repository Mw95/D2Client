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
    "FogR", "FogG", "FogB", "FogAlpha", "FogTop", "TintR", "TintG", "TintB", "TintIntensity", "TintBlend", "*Comment",
]

VANILLA_PHASES = [7500, 7500, 250, 250, 3000, 3000, 125, 50]
LONG_PHASES = [7500, 7500, 250, 250, 9000, 3000, 125, 50]          # acts 3 and 5 triple the full-strength phase
NO_FOG = [0, 0, 0, 0, 100]
NO_TINT = [255, 255, 255, 100, 150]
RAIN_RAMPS = [98, 123, 98, -73, 45, 55, 45, -36, 25, 30, 25, -22]
WIND_RAIN = [92, 71, 2, 125, 375]

def row(name, style, count, speed, size, linger, sway, wind, ramps, alpha, splashes, sound, lightning, phases, fog, tint, comment):
    return [name, style, *count, *speed, *size, linger, sway, *wind, *ramps, *alpha, splashes, sound, lightning, *phases, *fog, *tint, comment]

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

def text(cols, rows):
    return "\r\n".join("\t".join(str(c) for c in r) for r in [cols] + rows) + "\r\n"

def c_literal(s):
    out = []
    for line in s.split("\r\n")[:-1]:
        out.append('    "' + line.replace("\\", "\\\\").replace('"', '\\"').replace("\t", "\\t") + '\\r\\n"')
    return "\n".join(out)

if __name__ == "__main__":
    weather, levels = text(WEATHER_COLS, WEATHER), text(LEVEL_COLS, LEVELS)
    for name, body in (("Weather.txt", weather), ("LevelEnv.txt", levels)):
        with open(os.path.join(ROOT, "data", "global", "excel", name), "w", newline="") as f:
            f.write(body)
    with open(os.path.join(ROOT, "EnvDefaults.inc"), "w", newline="\n") as f:
        f.write("//  EnvDefaults.inc -- generated by tools/gen_env_tables.py; do not edit. The stock Weather.txt and LevelEnv.txt, compiled in as\n")
        f.write("//  the fallback used when a table is not in the MPQs.\n\n")
        f.write("static const char gszEnvDefaultWeatherTxt[] =\n" + c_literal(weather) + ";\n\n")
        f.write("static const char gszEnvDefaultLevelEnvTxt[] =\n" + c_literal(levels) + ";\n")
