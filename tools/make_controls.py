"""Kerosene's body_parts.h and the presets of its bodyshape.cpp -> core/controls.h. Reads text only."""
import re, sys
src = sys.argv[1]
parts = open(src + "/body_parts.h", encoding="utf-8").read()
shape = open(src + "/bodyshape.cpp", encoding="utf-8").read()
GROUPS = {"G_CHEST": 0, "G_BELLY": 1, "G_HIPS": 2, "G_LEGS": 3, "G_ARMS": 4, "G_BACK": 5}
c = re.findall(r'\{"(\w+)", "([\w ]+)", (G_\w+), (0x[0-9A-F]+u), (0x[0-9A-F]+u|0), (\d)\}', parts)
assert len(c) == 36
keys = [x[0] for x in c]
out = '''/* Made by tools/make_controls.py from Kerosene (MIT, ACDevkit and the Kerosene contributors): the game's body controls,
 * which Kerosene has from the Modmee Character Editor (GPL-3.0), built on the research of KLVS and Z-ROX, with names from
 * SixNG by holdmysocks; Kerosene's body presets, without their body size, and more in their form. */
#ifndef CONTROLS_H
#define CONTROLS_H
#include <stdint.h>
#define CONTROL_COUNT %d
#define PRESET_COUNT %d
/* less: 0 when the control has one input only. */
typedef struct { const char *key, *name; int group; uint32_t more, less; } Control;
/* who: 0 Lucia, 1 Jason. */
typedef struct { int who; const char *name, *about; int16_t slider[CONTROL_COUNT]; } Preset;
static const char *const GROUPS[] = {"Chest", "Belly and waist", "Hips and butt", "Legs", "Arms and shoulders", "Back and neck"};
static const Control CONTROLS[CONTROL_COUNT] = {
'''
for k, n, g, m, l, kind in c:
    out += f'    {{"{k}", "{n}", {GROUPS[g]}, {m}, {l}}},\n'
out += "};\nstatic const Preset PRESETS[PRESET_COUNT] = {\n"
body = shape[shape.index("const BodyPreset kBodyPresets[]"):]
body = body[:body.index("\n};")]
ps = re.findall(r'\{"([\w ]+)", "([^"]+)", (-?\d+)\.f, (-?\d+)\.f, \d+\.f,\s*\{(.*?)\}\}[,\s]', body + "\n", re.S)
assert len(ps) == 12, len(ps)
RENAME = {"Latina Curves": "Curvy"}
ABOUT = {"Bodybuilder": "Big, defined muscle everywhere, very low fat.", "Strongman": "Huge and powerful: lots of muscle under some fat.", "Runway Model": "Very slim."}
# Which of Kerosene's each of the two gets.
LUCIA = ["Latina Curves", "Hourglass", "Full Bust", "Pear", "Fitness Model", "Athletic", "Slim", "Runway Model"]
JASON = ["Bodybuilder", "Strongman", "Athletic", "Slim", "Dad Bod", "Heavyset"]
# Lucia's more: Kerosene found that five controls all widen the hips, that a bigger bust sits lower, and that high
# roundness looks implanted, so these stay near its values.
MORE = [
    ("Bombshell", "The fullest curves: a large bust, wide hips, a round butt and a small waist.", 5, 5,
     dict(breast_size=70, breast_height=-40, breast_round=15, chest_fat=10, hip_width=40, hip_fat=10, butt_size=30, butt_fat=15, butt_muscle=20, thigh_fat=15, belly_fat=-40, love_handles=-40, belly_muscle=10)),
    ("Slim Curves", "A slender frame with a fuller bust and a round butt.", -30, 0,
     dict(breast_size=40, breast_height=-20, breast_round=10, hip_width=20, hip_fat=0, butt_size=25, butt_fat=10, butt_muscle=15, thigh_fat=-5, belly_fat=-50, love_handles=-45)),
    ("Gym Curves", "Strong legs and a lifted, round butt, with flat abs and a fuller bust.", -20, 25,
     dict(breast_size=30, breast_height=-15, breast_round=10, hip_width=25, hip_fat=0, butt_size=30, butt_fat=10, butt_muscle=45, thigh_fat=0, thigh_muscle=45, belly_fat=-50, belly_muscle=40, love_handles=-40)),
    ("Round Butt", "A big, round, lifted butt and full thighs; the rest stays close to her own.", 0, 0,
     dict(hip_width=25, hip_fat=10, butt_size=45, butt_fat=25, butt_muscle=40, thigh_fat=15, thigh_muscle=15, belly_fat=-20, love_handles=-20)),
    ("Pin-up", "A classic soft figure: full bust, small waist, rounded hips.", 10, -10,
     dict(breast_size=55, breast_height=-30, breast_round=15, chest_fat=10, hip_width=30, butt_size=15, butt_fat=15, thigh_fat=15, belly_fat=-30, love_handles=-30, neck_fat=0)),
    ("Soft Curves", "Fuller all over, with a soft waist.", 25, 0,
     dict(breast_size=45, breast_height=-35, breast_round=5, hip_width=25, butt_size=20, butt_fat=25, thigh_fat=30, belly_fat=10, love_handles=5, neck_fat=5)),
]
# Jason's more: muscle on the upper body with a lean waist, in the range of Kerosene's Athletic to Strongman.
MACHO = [
    ("Action Hero", "Broad shoulders, a big chest and arms, and hard abs.", -35, 55,
     dict(chest_muscle=80, shoulder_muscle=85, back_muscle=75, upper_arm_muscle=75, biceps=80, triceps=75, forearm_muscle=60, neck_muscle=45, belly_muscle=70, belly_fat=-60, love_handles=-55, breast_size=-20)),
    ("V-Taper", "Very wide shoulders and back over a narrow waist.", -40, 40,
     dict(chest_muscle=65, shoulder_muscle=110, back_muscle=110, upper_arm_muscle=60, neck_muscle=40, belly_muscle=50, belly_fat=-75, love_handles=-75, hip_width=-20, breast_size=-20)),
    ("Ripped", "Lean and hard: almost no fat, every muscle shows.", -65, 45,
     dict(chest_muscle=60, shoulder_muscle=65, belly_muscle=90, belly_fat=-85, love_handles=-80, forearm_muscle=60, neck_muscle=30, breast_size=-30)),
    ("Heavyweight Boxer", "Thick neck, heavy shoulders and arms, and a solid middle.", 0, 55,
     dict(chest_muscle=75, shoulder_muscle=95, back_muscle=80, upper_arm_muscle=80, forearm_muscle=80, neck_muscle=85, belly_muscle=40, belly_fat=-15, love_handles=-15, breast_size=-15)),
    ("Linebacker", "Big all over: thick legs, a wide back and a strong neck.", 15, 75,
     dict(chest_muscle=85, shoulder_muscle=100, back_muscle=100, neck_muscle=90, thigh_muscle=100, calf_muscle=75, belly_fat=10, love_handles=5, belly_muscle=40, breast_size=-15)),
    ("Beach Body", "Toned chest and arms with a flat stomach, not too big.", -35, 30,
     dict(chest_muscle=50, shoulder_muscle=55, biceps=55, belly_muscle=60, belly_fat=-55, love_handles=-50, breast_size=-15)),
]
byname = {p[0]: p for p in ps}
assert set(LUCIA) | set(JASON) == set(byname)
def text(v):
    return "".join(f'{{"{a}", {b}.f}},' for a, b in v.items()).rstrip(",")[:-1]
both = [(0, n, a, f, m, text(v)) for n, a, f, m, v in MORE]
both = [(0, *byname[n]) for n in LUCIA[:1]] + both + [(0, *byname[n]) for n in LUCIA[1:]] + [(1, n, a, f, m, text(v)) for n, a, f, m, v in MACHO] + [(1, *byname[n]) for n in JASON]
for who, n, about, fat, mus, vals in both:
    assert who or not set(re.findall(r'"(\w+)"', vals)) - set(keys)
    v = {a: int(b) for a, b in re.findall(r'\{"(\w+)", (-?\d+)\.f\}?', vals + "}")}
    assert set(v) <= set(keys) and len(v) == vals.count('"') // 2
    row = []
    for k, _, _, _, less, kind in c:
        x = v.get(k, int(fat) if kind == "1" else int(mus) if kind == "2" else 0)
        row.append(max(-100 if less != "0" else -50, min(150, x)))
    out += f'    {{{who}, "{RENAME.get(n, n)}", "{ABOUT.get(n, about)}",\n     {{{", ".join(map(str, row))}}}}},\n'
out += "};\n#endif\n"
open(sys.argv[2], "w").write(out % (36, len(both)))
