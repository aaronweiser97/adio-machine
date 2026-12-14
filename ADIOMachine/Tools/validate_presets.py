#!/usr/bin/env python3
"""Prüft, dass jede Parameter-ID in der Starter-Bibliothek im Plugin existiert und im Wertebereich liegt."""
import json, re, sys

root = sys.argv[1] if len(sys.argv) > 1 else "."
ids = open(f"{root}/Source/ParamIDs.h").read()
static = set(re.findall(r'"([a-zA-Z0-9_]+)"', ids))
osc = {k for k in static if k.startswith("oscA_") or k.startswith("oscB_")}
valid = set(static)
for n in range(1, 5):
    for s in ("attack", "decay", "sustain", "release"):
        valid.add(("env_" if n == 1 else f"env{n}_") + s)
    for s in ("rate", "shape", "retrig", "fade"):
        valid.add(f"lfo{n}_{s}")
    valid.add(f"macro{n}")
for n in range(1, 33):
    for s in ("src", "dst", "amt"):
        valid.add(f"mod{n}_{s}")
for n in range(1, 11):
    for s in ("type", "on", "mix", "p1", "p2", "p3", "p4"):
        valid.add(f"fx{n}_{s}")
valid |= {"master_gain", "env_attack", "env_decay", "env_sustain", "env_release"}

ranges = {"filter_cutoff": (20, 20000), "filter2_cutoff": (20, 20000), "filter_res": (0.5, 8), "filter2_res": (0.5, 8),
          "voice_glide": (0, 2), "arp_gate": (0.05, 1), "arp_octaves": (1, 4)}

src = open(f"{root}/Source/FactoryPresets.cpp").read()
blobs = re.findall(r'R"ADIOJSON\((.*?)\)ADIOJSON"', src, re.S)
bad = 0
names = set()
for b in blobs:
    d = json.loads(b)
    assert d["format_version"] == 1
    if d["name"] in names:
        print("Doppelter Name:", d["name"]); bad += 1
    names.add(d["name"])
    for k, v in d["params"].items():
        if k not in valid:
            print(d["name"], "unbekannte ID", k); bad += 1
        lo, hi = ranges.get(k, (None, None))
        if lo is not None and not (lo <= v <= hi):
            print(d["name"], k, v, "außerhalb", lo, hi); bad += 1
        if k.endswith(("_pos", "_level")) and not 0 <= v <= 1:
            print(d["name"], k, v, "außerhalb 0..1"); bad += 1
print(len(blobs), "Presets geprüft,", bad, "Fehler")
sys.exit(1 if bad else 0)
