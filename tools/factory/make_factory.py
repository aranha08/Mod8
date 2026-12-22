#!/usr/bin/env python3
"""Builds Mod8's factory content (round 20).

    mod8_plugin_tests --dump-layout /tmp/layout.json
    python3 tools/factory/make_factory.py /tmp/layout.json plugin/resources/factory

Writes global.json (100 presets), effect.json (125 presets) and banks.json
(12 pattern banks). Every parameter, choice and range is checked against the
layout; any mistake stops the script.
"""

import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import banks  # noqa: E402
import presets_effects  # noqa: E402
import presets_global  # noqa: E402
from factory_core import CATEGORIES, Factory, Layout  # noqa: E402


def write(path, obj):
    with open(path, "w") as f:
        json.dump(obj, f, indent=1, sort_keys=False)
        f.write("\n")


def main():
    layout = Layout(sys.argv[1])
    out_dir = sys.argv[2]
    all_banks = banks.all_banks()
    factory = Factory(layout, all_banks)
    presets_global.build(factory)
    presets_effects.build(factory)

    per_category = {c: sum(1 for p in factory.globals if p["category"] == c) for c in CATEGORIES}
    per_effect = {}
    for p in factory.effects:
        per_effect[p["effect"]] = per_effect.get(p["effect"], 0) + 1
    missing = [t for t in layout.effects if per_effect.get(t, 0) != 5]
    if len(factory.globals) != 100 or missing:
        raise SystemExit(f"{len(factory.globals)} global presets; effects without 5 presets: {missing}")

    os.makedirs(out_dir, exist_ok=True)
    write(os.path.join(out_dir, "global.json"), {"categories": CATEGORIES, "presets": factory.globals})
    write(os.path.join(out_dir, "effect.json"), {"presets": factory.effects})
    write(os.path.join(out_dir, "banks.json"), {"presets": list(all_banks.values())})
    print(f"{len(factory.globals)} global presets: {per_category}")
    print(f"{len(factory.effects)} effect presets, {len(all_banks)} banks")


if __name__ == "__main__":
    main()
