"""Building blocks for the Mod8 factory presets (round 20).

Every value is checked against the real parameter layout, dumped by the
plugin test binary:  mod8_plugin_tests --dump-layout layout.json

Presets are written "sparse": only what differs from the defaults. The plugin
resets everything else to its default when it loads them.
"""

import json
import math

# Short names for the 25 effects.
ALIASES = {
    "stutterq": "mod8.stutter.q",
    "stutterr": "mod8.stutter.r",
    "looper": "mod8.looper",
    "tapestop": "mod8.tapestop",
    "gran": "mod8.granulizer",
    "tlooper": "mod8.transientlooper",
    "slice": "mod8.slicearranger",
    "filter": "mod8.filter",
    "comb": "mod8.comb",
    "vowel": "mod8.vowel",
    "fpattern": "mod8.filterpattern",
    "spectral": "mod8.spectral",
    "tonal": "mod8.tonaldelay",
    "ring": "mod8.ringmod",
    "pdelay": "mod8.delay.pattern",
    "dub": "mod8.delay.dub",
    "rdelay": "mod8.delay.reverse",
    "dist": "mod8.distortion",
    "flanger": "mod8.flanger",
    "phaser": "mod8.phaser",
    "chorus": "mod8.chorus",
    "reverb": "mod8.reverb",
    "rvol": "mod8.rhythm.volume",
    "rfilt": "mod8.rhythm.filter",
    "rtime": "mod8.rhythm.time",
}

# Stutter / looper rates (EffectUtils.h kRates): parameter value = index / 20.
STUTTER_RATES = ["1 bar", "1/2.", "1/2", "1/4.", "1/2T", "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16",
                 "1/32.", "1/16T", "1/32", "1/64.", "1/32T", "1/64", "1/128.", "1/64T", "1/128"]

LFO_RATES = ["8 bars", "4 bars", "2 bars", "1 bar", "1/2.", "1/2", "1/2T", "1/4.", "1/4", "1/4T", "1/8.", "1/8",
             "1/8T", "1/16.", "1/16", "1/16T", "1/32"]
LFO_WAVES = ["Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H", "Smooth Random", "Custom"]
LFO_TRIGGERS = ["Free", "Song", "Retrigger"]
CURVES = ["Linear", "Exponential", "Logarithmic", "S-curve", "Steps", "Delayed start", "Early finish"]
TARGETS = {"param": 0, "knob": 1, "morph": 2, "lfoRate": 3, "lfoAmount": 4}
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]

CATEGORIES = ["Build-ups", "Drops & breaks", "Transitions", "Glitch & stutter", "Rhythmic gates", "Tape & vinyl",
              "Space & ambience", "Drive & lo-fi", "Experimental"]


def rate(name):
    """Stutter Q / Stutter R rate value for a note length."""
    return STUTTER_RATES.index(name) / 20.0


class Layout:
    def __init__(self, path):
        d = json.load(open(path))
        self.effects = {e["typeId"]: e for e in d["effects"]}
        self.globals = {g["id"]: g for g in d["globals"]}
        self.note_values = d["noteValues"]
        self.num_slots = d["numSlots"]

    def effect(self, fx):
        type_id = ALIASES.get(fx, fx)
        if type_id not in self.effects:
            raise ValueError(f"unknown effect {fx}")
        return self.effects[type_id]

    def param(self, fx, pid):
        for p in self.effect(fx)["params"]:
            if p["id"] == pid:
                return p
        raise ValueError(f"{fx}: no parameter '{pid}'")

    def param_index(self, fx, pid):
        for i, p in enumerate(self.effect(fx)["params"]):
            if p["id"] == pid:
                return i
        raise ValueError(f"{fx}: no parameter '{pid}'")

    def value(self, fx, pid, v):
        """A real parameter value: choice names become their number; ranges are checked."""
        p = self.param(fx, pid)
        if isinstance(v, str):
            if "choices" not in p or v not in p["choices"]:
                raise ValueError(f"{fx}.{pid}: '{v}' is not one of {p.get('choices')}")
            return p["min"] + p["choices"].index(v)
        if isinstance(v, bool):
            v = 1.0 if v else 0.0
        if not (p["min"] - 1e-6 <= v <= p["max"] + 1e-6):
            raise ValueError(f"{fx}.{pid}: {v} outside {p['min']}..{p['max']}")
        if p["steps"] > 1:
            step = (p["max"] - p["min"]) / (p["steps"] - 1)
            if abs((v - p["min"]) / step - round((v - p["min"]) / step)) > 1e-4:
                raise ValueError(f"{fx}.{pid}: {v} is not on a step")
        return float(v)

    def global_value(self, gid, v):
        g = self.globals.get(gid)
        if g is None:
            raise ValueError(f"no global parameter '{gid}'")
        if not (g["min"] - 1e-6 <= v <= g["max"] + 1e-6):
            raise ValueError(f"{gid}: {v} outside {g['min']}..{g['max']}")
        return float(v)

    def note_index(self, name):
        if name is None:
            return 0
        if name not in self.note_values:
            raise ValueError(f"note value '{name}' not in {self.note_values}")
        return self.note_values.index(name)

    def macros(self, fx, overrides):
        """Full macro list for an effect: defaults, then overrides {pid: amount | (amount, curve, shape)}."""
        out = []
        params = self.effect(fx)["params"]
        ids = [p["id"] for p in params]
        for pid in overrides:
            if pid not in ids:
                raise ValueError(f"{fx}: macro for unknown parameter '{pid}'")
        for p in params:
            amount, curve, shape = p["macro"], "Linear", 0.5
            if p["id"] in overrides:
                o = overrides[p["id"]]
                if isinstance(o, tuple):
                    amount, curve = o[0], o[1]
                    shape = o[2] if len(o) > 2 else 0.5
                else:
                    amount = o
            if not -1.0 <= amount <= 1.0:
                raise ValueError(f"{fx}.{p['id']}: macro amount {amount}")
            out.append({"amount": amount, "curve": {"type": CURVES.index(curve), "shape": shape, "points": []}})
        return out


class Slot:
    """One slot of a global preset."""

    def __init__(self, fx, macro=None, sync=None, thr=None, tail=None, mix=None, bank=None, **params):
        self.fx = fx
        self.macro = macro or {}
        self.sync = sync
        self.thr = thr
        self.tail = tail
        self.mix = mix
        self.bank = bank  # name of a factory bank (rhythm / slice effects)
        self.params = params


S = Slot


class Lfo:
    def __init__(self, wave="Sine", rate="1/4", hz=None, amount=1.0, phase=0.0, trigger="Song", slot=1,
                 one_shot=False, smooth=0.0, points=None):
        self.wave, self.rate, self.hz, self.amount = wave, rate, hz, amount
        self.phase, self.trigger, self.slot, self.one_shot, self.smooth = phase, trigger, slot, one_shot, smooth
        self.points = points or []


class Mod:
    """A modulation matrix entry: source 'lfo1'..'lfo8' or 'env'."""

    def __init__(self, source, slot, param=None, depth=0.3, uni=False, target=None):
        self.source, self.slot, self.param, self.depth, self.uni = source, slot, param, depth, uni
        self.target = target or ("param" if param else "knob")


def source_index(name):
    if name == "env":
        return 8
    if name.startswith("lfo") and 1 <= int(name[3:]) <= 8:
        return int(name[3:]) - 1
    raise ValueError(f"unknown modulation source {name}")


class Factory:
    def __init__(self, layout, banks):
        self.L = layout
        self.banks = banks  # name -> bank preset dict (kind, type, bank)
        self.globals = []
        self.effects = []
        self.names = set()

    # ------------------------------------------------------------ global presets
    def preset(self, category, name, description, slots, scenes, routing=None, lfos=None, mods=None, glide=True,
               jump=None, glob=None, buffer=None, key=None, agc=None):
        L = self.L
        if category not in CATEGORIES:
            raise ValueError(f"{name}: unknown category {category}")
        if (category, name) in self.names:
            raise ValueError(f"duplicate preset {name}")
        self.names.add((category, name))
        if not 4 <= len(scenes) <= 8:
            raise ValueError(f"{name}: {len(scenes)} Morph scenes (4-8 wanted)")

        params = {}
        state_slots = []
        for s in range(1, L.num_slots + 1):
            sv = {"effect": ""}
            spec = slots.get(s)
            if spec is not None:
                eff = L.effect(spec.fx)
                type_id = eff["typeId"]
                sv["effect"] = type_id
                for pid, v in spec.params.items():
                    params[f"s{s}_{eff['hostPrefix']}_{pid}"] = L.value(type_id, pid, v)
                sv["macros"] = {type_id: L.macros(type_id, spec.macro)}
                if spec.sync:
                    sv["keySync"] = L.note_index(spec.sync)
                if spec.thr is not None:
                    sv["threshold"] = spec.thr
                if spec.tail:
                    sv["tail"] = {"cut": 0, "ring": 1}[spec.tail]
                if spec.mix is not None:
                    params[f"s{s}_mix"] = L.global_value(f"s{s}_mix", spec.mix)
                if spec.bank:
                    bank = self.banks[spec.bank]
                    if bank["kind"] == "slice":
                        if type_id != "mod8.slicearranger":
                            raise ValueError(f"{name}: slice bank on {type_id}")
                        sv["sliceBank"] = bank["bank"]
                    else:
                        want = ["mod8.rhythm.volume", "mod8.rhythm.filter", "mod8.rhythm.time"][bank["type"]]
                        if type_id != want:
                            raise ValueError(f"{name}: bank {spec.bank} does not fit {type_id}")
                        sv[["rhythmVolume", "rhythmFilter", "rhythmTime"][bank["type"]]] = bank["bank"]
            state_slots.append(sv)

        # Routing: list of steps, each a list of slot numbers (1-based); the
        # slots not named follow in series.
        order, parallel = [], [False] * L.num_slots
        for step in (routing or []):
            for i, s in enumerate(step):
                if s in order:
                    raise ValueError(f"{name}: slot {s} twice in the routing")
                order.append(s)
                parallel[s - 1] = i > 0
        for s in range(1, L.num_slots + 1):
            if s not in order:
                order.append(s)
        parallel[order[0] - 1] = False

        # Morph scenes: (name, {slot: knob}).
        snapshots, stored, names = [], [], []
        for i in range(16):
            if i < len(scenes):
                scene_name, knobs = scenes[i]
                for s, v in knobs.items():
                    if s not in slots:
                        raise ValueError(f"{name}: scene {scene_name} turns empty slot {s}")
                    if not 0.0 <= v <= 1.0:
                        raise ValueError(f"{name}: knob {v}")
                snapshots.append([float(knobs.get(s, 0.0)) for s in range(1, L.num_slots + 1)])
                stored.append(True)
                names.append(scene_name)
            else:
                snapshots.append([0.0] * L.num_slots)
                stored.append(False)
                names.append("")
        if any(scenes[0][1].values()):
            raise ValueError(f"{name}: the first scene should be dry (all knobs 0)")

        lfo_list = [{} for _ in range(8)]
        for n, lfo in (lfos or {}).items():
            if lfo.wave not in LFO_WAVES or lfo.trigger not in LFO_TRIGGERS:
                raise ValueError(f"{name}: LFO {n}")
            sync = lfo.hz is None
            lfo_list[n - 1] = {"wave": LFO_WAVES.index(lfo.wave), "sync": sync, "phase": lfo.phase,
                               "trigger": LFO_TRIGGERS.index(lfo.trigger), "retriggerSlot": lfo.slot - 1,
                               "oneShot": lfo.one_shot, "smooth": lfo.smooth, "points": lfo.points}
            if sync:
                params[f"lfo{n}_rateSync"] = float(LFO_RATES.index(lfo.rate))
            else:
                params[f"lfo{n}_rateHz"] = L.global_value(f"lfo{n}_rateHz", lfo.hz)
            params[f"lfo{n}_amount"] = L.global_value(f"lfo{n}_amount", lfo.amount)

        matrix = []
        for m in (mods or []):
            src = source_index(m.source)
            if src < 8 and (lfos is None or src + 1 not in lfos):
                raise ValueError(f"{name}: {m.source} is used but not set up")
            if not -1.0 <= m.depth <= 1.0:
                raise ValueError(f"{name}: depth {m.depth}")
            target = TARGETS[m.target]
            pidx = 0
            if m.target == "param":
                if m.slot not in slots:
                    raise ValueError(f"{name}: modulation of empty slot {m.slot}")
                pidx = L.param_index(slots[m.slot].fx, m.param)
            slot_index = 0 if m.target == "morph" else m.slot - 1  # slot, or LFO for the LFO targets
            matrix.append([src, target, slot_index, pidx, m.depth, m.uni])

        for gid, v in (glob or {}).items():
            params[gid] = L.global_value(gid, v)

        state = {
            "slots": state_slots,
            "morph": {"snapshots": snapshots, "stored": stored, "names": names, "glide": glide,
                      "jumpSync": L.note_index(jump)},
            "routing": {"order": [s - 1 for s in order], "parallel": parallel},
            "modulation": {"lfos": lfo_list, "matrix": matrix},
            "settings": {},
        }
        if buffer:
            state["settings"]["bufferBars"] = buffer
        if key:
            state["settings"]["keyRoot"] = NOTE_NAMES.index(key[0])
            state["settings"]["keyScale"] = key[1]
        if agc is not None:
            state["settings"]["agcEnabled"] = agc
        self.globals.append({"format": "mod8-global", "version": 1, "sparse": True, "author": "AATM Factory",
                             "category": category, "name": name, "description": description,
                             "params": params, "state": state})

    # ------------------------------------------------------------ effect presets
    def effect_preset(self, fx, name, description, macro=None, bank=None, **params):
        L = self.L
        eff = L.effect(fx)
        type_id = eff["typeId"]
        if (type_id, name) in self.names:
            raise ValueError(f"duplicate effect preset {type_id}/{name}")
        self.names.add((type_id, name))
        preset = {"format": "mod8-effect", "version": 1, "sparse": True, "author": "AATM Factory",
                  "effect": type_id, "name": name, "description": description,
                  "params": {pid: L.value(type_id, pid, v) for pid, v in params.items()},
                  "macros": L.macros(type_id, macro or {})}
        if bank:
            preset["bank"] = self.banks[bank]["bank"]
        self.effects.append(preset)
