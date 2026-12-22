"""Extra factory pattern banks (round 20): 3 per rhythm type and 3 for the
Slice Arranger. Every bank is complete (36 rhythm patterns, 64 slice
patterns), so it loads the same everywhere.

Rhythm values: Volume / Filter 0..1 per step (Filter: 1 = fully open);
Time: look-back in steps (0 = live; n = the audio from n steps ago, so a
run 0,1,2,3 repeats one step four times). Look-back stays within 8 quarter
notes (32 steps at 1/16), the engine's limit.
"""

import math

NUM_RHYTHM = 36


def gate(steps, off=0.0):
    """'1' on, '0' off, '2'-'9' level n/9, '-' half."""
    out = []
    for c in steps:
        if c == "1":
            out.append(1.0)
        elif c == "-":
            out.append(0.5)
        elif c in "23456789":
            out.append(int(c) / 9.0)
        else:
            out.append(off)
    return out


def euclid(k, n, rot=0):
    pattern = [1 if (i * k) % n < k else 0 for i in range(n)]
    pattern = [pattern[(i + rot) % n] for i in range(n)]
    return "".join("1" if p else "0" for p in pattern)


def hash01(i, seed):
    x = (i * 2654435761 ^ (seed * 40503 + 0x9E37)) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 0x2C1B3C6D) & 0xFFFFFFFF
    x ^= x >> 12
    return (x & 0xFFFF) / 65535.0


def rhythm_bank(patterns):
    if len(patterns) != NUM_RHYTHM:
        raise ValueError(f"rhythm bank needs {NUM_RHYTHM} patterns, has {len(patterns)}")
    out, seen = [], set()
    for name, values in patterns:
        key = tuple(round(float(v), 4) for v in values)
        if key in seen:
            raise ValueError(f"{name}: same as an earlier pattern")
        seen.add(key)
        if not 1 <= len(values) <= 64:
            raise ValueError(f"{name}: {len(values)} steps")
        out.append({"name": name[:23], "values": [round(float(v), 4) for v in values]})
    return {"patterns": out, "order": list(range(NUM_RHYTHM))}


# ---------------------------------------------------------------- volume

def techno_gates():
    p = []
    for k, rot in [(3, 0), (5, 0), (7, 0), (9, 0), (11, 0), (13, 0), (3, 2), (5, 3), (7, 1), (9, 2), (11, 3), (13, 1)]:
        p.append((f"Euclid {k}/16" + (f" r{rot}" if rot else ""), gate(euclid(k, 16, rot))))
    fixed = [
        ("Offbeat 8ths", "0011001100110011"), ("Offbeat 16ths", "0101010101010101"),
        ("Trance Chop", "1101101101101101"), ("Trance Chop 2", "1011011011011010"),
        ("3-3-2", "1001001010010010"), ("Gallop", "1011101110111011"),
        ("Pump Quarter", "0111011101110111"), ("Pump Soft", "3579357935793579"),
        ("Stab Bar", "1000000000000000"), ("Two Stabs", "1000000010000000"),
        ("Dotted Pulse", "1001001001001001"), ("Late Hits", "0001000100010011"),
        ("Machine 1", "1110111011101100"), ("Machine 2", "1101110111011000"),
        ("Fade In Gate", "2030405060708090"), ("Fade Out Gate", "9080706050403020"),
        ("Accent Ones", "1555155515551555"), ("Accent Offs", "5515551555155515"),
        ("Stop And Go", "1111000011110000"), ("Bar Tail", "1111111111110000"),
        ("Rest Beat 2", "1111000011111111"), ("Rest Beat 4", "1111111111110000"[:12] + "0101"),
        ("Ghost 16ths", "1333133313331333"), ("Silence Breath", "1111111111111100"),
    ]
    for name, steps in fixed:
        p.append((name, gate(steps)))
    return p


def trap_hats():
    # 32 steps (set Step Size to 1/32 for the classic feel).
    base8 = "10101010" * 4
    p = [("Straight 16ths", gate(base8)), ("Straight 32nds", gate("1" * 32))]
    rolls = [
        ("Roll Beat 4", "10101010" * 3 + "11111111"),
        ("Roll Beat 2", "10101010" + "11111111" + "10101010" * 2),
        ("Roll Both", "10101010" + "11111111" + "10101010" + "11111111"),
        ("Half Roll", "10101010" * 3 + "10101111"),
        ("Triplet Feel", "100100100100100100100100100100" + "10"),
        ("Triplet Roll", "100100100100100100100100" + "11111111"),
        ("Stutter Pickup", "10101010" * 3 + "00001111"),
        ("Gap Roll", "10101010" * 2 + "00000000" + "11111111"),
        ("Bounce", "10001010" * 4),
        ("Bounce Roll", "10001010" * 3 + "11111111"),
        ("Skip", "10100010" * 4),
        ("Skip Roll", "10100010" * 3 + "11110000"),
        ("Accent Ramp", "13579111" * 4),
        ("Accent Ramp Roll", "13579111" * 3 + "11111111"),
        ("Open Close", "11110000" * 4),
        ("Ratchet 3", "11100000" * 4),
        ("Ratchet 3 Roll", "11100000" * 3 + "11111111"),
        ("Ratchet Mix", "11101000" + "11100000" + "10101110" + "11111111"),
        ("Pocket", "10101000" * 4),
        ("Pocket Roll", "10101000" * 3 + "10111111"),
        ("Late Roll", "10101010" * 3 + "00111111"),
        ("Early Roll", "11111111" + "10101010" * 3),
        ("Every Other Beat", "10101010" + "00000000" + "10101010" + "00000000"),
        ("Dotted Hats", "100100100100100100100100100100" + "11"),
        ("Fast Pocket", "11011010" * 4),
        ("Swing Hats", "10001000" * 4),
        ("Swing Roll", "10001000" * 3 + "11111111"),
        ("Machine Gun", "11111111" * 3 + "10101010"),
        ("Breathe", "10101010" * 3 + "10000000"),
        ("Double Pickup", "10101010" + "10101111" + "10101010" + "10101111"),
        ("Glitch Hat", "10110101" + "10101010" + "11010110" + "10101111"),
        ("Hat Fade", "99887766" + "55443322" + "99887766" + "55443322"),
        ("Hat Swell", "22334455" + "66778899" + "22334455" + "66778899"),
        ("Quarter Rolls", "11111111" + "00000000" + "11111111" + "00000000"),
    ]
    for name, steps in rolls:
        if len(steps) != 32:
            raise ValueError(f"{name}: {len(steps)} steps")
        p.append((name, gate(steps)))
    return p


def halftime_gates():
    # 32 steps of 1/16 = 2 bars.
    p = []
    shapes = [
        ("Half Pulse", "1111111100000000" * 2),
        ("Half Chop", "1110111011101110" * 2),
        ("Snare On 3", "1111111111111111" + "0000000011111111"),
        ("Slow Stab", "1000000000000000" * 2),
        ("Slow Stab Late", "0000000010000000" * 2),
        ("Lazy 8ths", "1100110011001100" * 2),
        ("Drag", "1111111111111000" * 2),
        ("Heavy One", "1111111100000000" + "1000000000000000"),
        ("Long Breath", "1" * 24 + "0" * 8),
        ("Breath And Hit", "1" * 24 + "00001000"),
        ("Two Bar Fade", "".join(str(max(1, 9 - i // 4)) for i in range(32))),
        ("Two Bar Swell", "".join(str(min(9, 2 + i // 4)) for i in range(32))),
    ]
    for name, steps in shapes:
        if len(steps) != 32:
            raise ValueError(f"{name}: {len(steps)} steps")
        p.append((name, gate(steps)))
    for k, rot in [(3, 0), (5, 0), (7, 0), (5, 4), (7, 6), (9, 0)]:
        p.append((f"Half Euclid {k}/32" + (f" r{rot}" if rot else ""), gate(euclid(k, 32, rot))))
    for k in range(18):
        seed = 700 + k
        steps = "".join("1" if hash01(i, seed) > 0.35 + 0.02 * (k % 5) or i % 8 == 0 else "0" for i in range(32))
        p.append((f"Half Variation {k + 1}", gate(steps)))
    return p


# ---------------------------------------------------------------- filter

def techno_filters():
    p = []
    for name, n, f in [
        ("Saw Per Beat", 16, lambda i: (i % 4) / 3.0),
        ("Saw Down Beat", 16, lambda i: 1.0 - (i % 4) / 3.0),
        ("Saw Per 2 Beats", 16, lambda i: (i % 8) / 7.0),
        ("Saw Bar", 16, lambda i: i / 15.0),
        ("Saw Bar Down", 16, lambda i: 1.0 - i / 15.0),
        ("Square 8ths", 16, lambda i: 1.0 if i % 4 < 2 else 0.2),
        ("Square 16ths", 16, lambda i: 1.0 if i % 2 == 0 else 0.25),
        ("Offbeat Open", 16, lambda i: 1.0 if i % 4 == 2 else 0.3),
        ("Onbeat Open", 16, lambda i: 1.0 if i % 4 == 0 else 0.3),
        ("Steps Up", 16, lambda i: 0.2 + 0.8 * (i // 4) / 3.0),
        ("Steps Down", 16, lambda i: 1.0 - 0.8 * (i // 4) / 3.0),
        ("Triangle Bar", 16, lambda i: 1.0 - abs(i - 8) / 8.0),
        ("Acid Steps", 16, lambda i: [0.2, 0.6, 0.3, 0.9, 0.4, 0.7, 0.2, 1.0][i % 8]),
        ("Acid Steps 2", 16, lambda i: [0.9, 0.3, 0.5, 0.2, 0.8, 0.4, 1.0, 0.3][i % 8]),
        ("Dotted Open", 16, lambda i: 1.0 if i % 3 == 0 else 0.3),
        ("Closing Hits", 16, lambda i: 1.0 if i % 4 == 0 else max(0.1, 1.0 - (i % 4) * 0.3)),
        ("Opening Hits", 16, lambda i: 0.3 + 0.23 * (i % 4)),
        ("Half Open", 16, lambda i: 0.55),
    ]:
        p.append((name, [max(0.0, min(1.0, f(i))) for i in range(n)]))
    for k in range(18):
        seed = 300 + k
        n = 16 if k < 12 else 32
        p.append((f"Random Steps {k + 1}", [round(0.15 + 0.85 * hash01(i, seed), 3) for i in range(n)]))
    return p


def wobbles():
    p = []
    for period, label in [(4, "1/4"), (2, "1/8"), (8, "1/2"), (16, "1 Bar"), (3, "Dotted 1/8"), (6, "Dotted 1/4")]:
        n = 16 if 16 % period == 0 else period * 4
        p.append((f"Wobble {label}", [0.5 - 0.5 * math.cos(2 * math.pi * i / period) for i in range(n)]))
        p.append((f"Wobble {label} Low", [0.1 + 0.5 * (0.5 - 0.5 * math.cos(2 * math.pi * i / period)) for i in range(n)]))
    # Wobbles that change speed through the bar (dubstep style).
    seqs = [
        ("Wob 1/4 To 1/8", [4] * 8 + [2] * 8),
        ("Wob 1/8 To 1/16", [2] * 8 + [1] * 8),
        ("Wob Slow Fast", [8] * 8 + [2] * 8),
        ("Wob Fast Slow", [2] * 8 + [8] * 8),
        ("Wob Triplet Mix", [3] * 6 + [2] * 10),
        ("Wob Two Bars", [4] * 16 + [2] * 8 + [1] * 8),
    ]
    for name, periods in seqs:
        values, phase = [], 0.0
        for per in periods:
            values.append(0.5 - 0.5 * math.cos(2 * math.pi * phase))
            phase += 1.0 / per
        p.append((name, values))
    for k in range(18):
        seed = 900 + k
        per = [2, 3, 4, 6, 8][k % 5]
        depth = 0.6 + 0.4 * hash01(k, seed)
        p.append((f"Wobble Var {k + 1}", [1.0 - depth * (0.5 + 0.5 * math.cos(2 * math.pi * i / per + hash01(i // per, seed)))
                                         for i in range(32)]))
    return p


def filter_builds():
    p = []
    for bars, n in [(1, 16), (2, 32), (4, 64)]:
        p.append((f"Rise {bars} Bar" + ("s" if bars > 1 else ""), [i / (n - 1) for i in range(n)]))
        p.append((f"Rise Curve {bars}", [(i / (n - 1)) ** 2 for i in range(n)]))
        p.append((f"Rise Steps {bars}", [math.floor(i / (n / 8)) / 7.0 for i in range(n)]))
        p.append((f"Fall {bars} Bar" + ("s" if bars > 1 else ""), [1.0 - i / (n - 1) for i in range(n)]))
        p.append((f"Rise Chopped {bars}", [(i / (n - 1)) * (1.0 if i % 2 == 0 else 0.4) for i in range(n)]))
        p.append((f"Rise Gated {bars}", [(i / (n - 1)) if i % 4 != 3 else 0.0 for i in range(n)]))
    for k in range(18):
        n = [16, 32, 64][k % 3]
        seed = 500 + k
        p.append((f"Build Var {k + 1}", [min(1.0, (i / (n - 1)) * (0.7 + 0.3 * hash01(i, seed)) + 0.05) for i in range(n)]))
    return p


# ---------------------------------------------------------------- time

def repeat_runs(spec, n=16):
    """spec: list of (start, length, size): repeat a 'size'-step slice from 'start' for 'length' steps."""
    v = [0] * n
    for start, length, size in spec:
        for j in range(length):
            if start + j < n:
                v[start + j] = j - (j % size)  # plays step start + (j % size)
    return v


def breakbeat_repeats():
    p = []
    shapes = [
        ("Repeat Last Beat", [(12, 4, 1)]),
        ("Repeat Beat 2", [(4, 4, 1)]),
        ("Repeat 8th Beat 4", [(12, 4, 2)]),
        ("Repeat 8ths 2nd Half", [(8, 8, 2)]),
        ("Stutter 3 & 4", [(8, 8, 1)]),
        ("Hold 2nd Half", [(8, 8, 4)]),
        ("Beat 1 Twice", [(0, 8, 4)]),
        ("Roll To Bar", [(12, 2, 2), (14, 2, 1)]),
        ("Kick Roll", [(0, 4, 1)]),
        ("Snare Roll", [(4, 4, 1), (12, 4, 1)]),
        ("Triplet Fold", [(6, 6, 3)]),
        ("Repeat 1/8s", [(0, 16, 2)]),
        ("Repeat 1/16s", [(0, 16, 1)]),
        ("Half Bar Loop", [(0, 16, 8)]),
        ("Beat Loop", [(4, 12, 4)]),
        ("Last 16th Freeze", [(15, 1, 1)]),
        ("Skippy", [(2, 2, 1), (10, 2, 1)]),
        ("Pickup Roll", [(13, 3, 1)]),
    ]
    for name, spec in shapes:
        p.append((name, repeat_runs(spec)))
    seen, seed = {tuple(v) for _, v in p}, 1200
    while len(p) < 36:
        seed += 1
        runs = []
        for beat in range(4):
            if hash01(beat, seed) > 0.45:
                size = [1, 2][int(hash01(beat + 10, seed) * 1.99)]
                length = [2, 4][int(hash01(beat + 20, seed) * 1.99)]
                runs.append((beat * 4 + 4 - length, length, size))
        v = repeat_runs(runs)
        if sum(run[1] for run in runs) >= 4 and tuple(v) not in seen:
            seen.add(tuple(v))
            p.append((f"Break Var {len(p) - 17}", v))
    return p


def trap_rolls():
    # 32 steps (Step Size 1/32): rolls repeat one 1/32 or 1/16.
    p = []
    for name, spec in [
        ("Roll Beat 4", [(24, 8, 1)]), ("Roll Beat 2", [(8, 8, 1)]), ("Roll Beats 2 & 4", [(8, 8, 1), (24, 8, 1)]),
        ("16th Roll Beat 4", [(24, 8, 2)]), ("Half Beat Roll", [(28, 4, 1)]), ("Pickup Roll", [(26, 6, 1)]),
        ("Long Roll", [(16, 16, 1)]), ("Long 16th Roll", [(16, 16, 2)]), ("Ratchet Hits", [(0, 4, 1), (16, 4, 1)]),
        ("Triplet Roll", [(24, 6, 3)]), ("Stop Roll", [(30, 2, 1)]), ("1/8 Repeat Beat 4", [(24, 8, 4)]),
        ("Kick Ratchet", [(0, 3, 1)]), ("Snare Ratchet", [(8, 3, 1), (24, 3, 1)]), ("Double Hit", [(4, 2, 1), (20, 2, 1)]),
        ("Machine", [(0, 32, 2)]), ("Fast Machine", [(0, 32, 1)]), ("Dotted Rolls", [(6, 6, 2), (22, 6, 2)]),
    ]:
        p.append((name, repeat_runs(spec, 32)))
    seen, seed = {tuple(v) for _, v in p}, 1500
    while len(p) < 36:
        seed += 1
        runs = []
        for beat in range(4):
            if hash01(beat, seed) > 0.5:
                length = [2, 4, 8][int(hash01(beat + 20, seed) * 2.99)]
                runs.append((beat * 8 + 8 - length, length, 1 if hash01(beat + 30, seed) > 0.4 else 2))
        v = repeat_runs(runs, 32)
        if sum(run[1] for run in runs) >= 8 and tuple(v) not in seen:  # enough rolling to hear
            seen.add(tuple(v))
            p.append((f"Roll Var {len(p) - 17}", v))
    return p


def tape_echoes():
    p = []
    for name, f in [
        ("Echo 1 Beat", lambda i: 4 if i % 8 >= 4 else 0),
        ("Echo 1/8", lambda i: 2 if i % 4 >= 2 else 0),
        ("Echo Dotted", lambda i: 3 if i % 6 >= 3 else 0),
        ("Echo Half Bar", lambda i: 8 if i >= 8 else 0),
        ("Echo 2 Beats Late", lambda i: 8 if i % 16 >= 12 else 0),
        ("Slap 16th", lambda i: 1 if i % 2 == 1 else 0),
        ("Beat 1 Again", lambda i: 4 if 4 <= i < 8 else 0),
        ("Look Back 2", lambda i: 2),
        ("Look Back 4", lambda i: 4),
        ("Look Back 8", lambda i: 8),
        ("Late Bar End", lambda i: 6 if i >= 12 else 0),
        ("Every Third", lambda i: 3 if i % 3 == 2 else 0),
        ("Drift Back", lambda i: min(8, i // 2)),
        ("Drift Forward", lambda i: max(0, 8 - i // 2)),
        ("Echo Offbeat", lambda i: 2 if i % 4 == 2 else 0),
        ("Echo Last Two", lambda i: 4 if i >= 8 and i % 8 >= 4 else 0),
        ("Late Snare", lambda i: 4 if i in (8, 9, 10, 11) else 0),
        ("Smear", lambda i: i % 3),
    ]:
        p.append((name, [min(8, max(0, int(f(i)))) for i in range(16)]))
    seen, seed = {tuple(v) for _, v in p}, 1800
    while len(p) < 36:
        seed += 1
        v = [int(hash01(i // 2, seed) * 3) * 2 if hash01(i, seed + 1) > 0.4 else 0 for i in range(16)]
        if any(v) and tuple(v) not in seen:
            seen.add(tuple(v))
            p.append((f"Echo Var {len(p) - 17}", v))
    return p


# ---------------------------------------------------------------- slice

def slice_bank(builders):
    pats = []
    for type_index, builder in enumerate(builders):
        seen = set()  # unique within a type (the type changes how slices play)
        made = builder()
        if len(made) != 16:
            raise ValueError(f"slice type {type_index}: {len(made)} patterns")
        for name, source, fill_a, fill_b in made:
            if len(source) != 16 or any(not 0 <= s <= 15 for s in source):
                raise ValueError(f"{name}: bad source {source}")
            if (tuple(source), fill_a, fill_b) in seen:
                raise ValueError(f"{name}: same as an earlier pattern")
            seen.add((tuple(source), fill_a, fill_b))
            pats.append({"name": name[:23], "source": source, "fillA": fill_a, "fillB": fill_b})
    return {"patterns": pats}


def mask(cells):
    m = 0
    for c in cells:
        m |= 1 << c
    return m


def beats(order, inner=(0, 1, 2, 3)):
    return [b * 4 + inner[k] for b in order for k in range(4)]


def breakbeat_slices():
    def shuffle():
        orders = [(0, 1, 2, 3), (0, 1, 0, 3), (0, 0, 2, 3), (0, 1, 2, 2), (2, 1, 0, 3), (0, 3, 2, 1), (1, 1, 2, 3),
                  (0, 1, 3, 3), (0, 2, 0, 3), (3, 1, 2, 0), (0, 1, 1, 3), (2, 3, 0, 1), (0, 0, 0, 3), (1, 0, 3, 2),
                  (0, 3, 0, 3), (2, 2, 0, 1)]
        return [(f"Break Shuffle {i + 1}", beats(o), 0, 0) for i, o in enumerate(orders)]

    def reverse():
        # Beat orders x slice order inside the beat (backwards, partly backwards).
        orders = [(0, 1, 2, 3), (3, 2, 1, 0), (0, 1, 3, 2), (1, 0, 2, 3)]
        inners = [(3, 2, 1, 0), (0, 2, 1, 3), (1, 0, 3, 2), (3, 1, 2, 0)]
        return [(f"Break Reverse {i + 1}", beats(orders[i % 4], inners[i // 4]), 0, mask([15]) if i % 3 == 0 else 0)
                for i in range(16)]

    def repeat():
        out = []
        for i in range(16):
            src = list(range(16))
            start = [12, 8, 4, 14, 10, 6, 0, 2][i % 8]
            size = 1 if i < 8 else 2
            for j in range(start, 16):
                src[j] = start + ((j - start) % size)
            out.append((f"Break Repeat {i + 1}", src, mask(range(start, 16)) if i % 2 else 0, 0))
        return out

    def glitch():
        out = []
        for i in range(16):
            seed = 2100 + i
            src = [int(hash01(j, seed) * 15.99) if hash01(j, seed + 7) > 0.55 else j for j in range(16)]
            fa = mask([j for j in range(16) if hash01(j, seed + 3) > 0.8])
            fb = mask([j for j in range(16) if hash01(j, seed + 5) > 0.85]) & ~fa
            out.append((f"Break Glitch {i + 1}", src, fa, fb))
        return out

    return slice_bank([shuffle, reverse, repeat, glitch])


def halftime_slices():
    # Half-time feel: each half beat repeats, so the groove moves at half speed.
    inners = [(0, 0, 1, 1), (0, 1, 0, 1), (0, 0, 2, 2), (0, 1, 1, 2), (1, 1, 0, 0), (0, 0, 0, 1)]

    def variants(prefix, seed0, build):
        out, seen, seed = [], set(), seed0
        while len(out) < 16:
            seed += 1
            src, fa, fb = build(seed)
            if (tuple(src), fa, fb) not in seen:
                seen.add((tuple(src), fa, fb))
                out.append((f"{prefix} {len(out) + 1}", src, fa, fb))
        return out

    def shuffle():
        def build(seed):
            order = [[0, 2][int(hash01(b, seed) * 1.99)] if b % 2 == 0 else [0, 1, 2, 3][int(hash01(b, seed) * 3.99)]
                     for b in range(4)]
            inner = inners[int(hash01(9, seed) * 5.99)]
            return beats(order, inner), 0, 0
        return variants("Half Shuffle", 3100, build)

    def reverse():
        def build(seed):
            order = [[0, 2][int(hash01(b, seed) * 1.99)] for b in range(4)]
            inner = [tuple(reversed(i)) for i in inners][int(hash01(9, seed) * 5.99)]
            return beats(order, inner), 0, mask([15]) if hash01(3, seed) > 0.5 else 0
        return variants("Half Reverse", 3200, build)

    def repeat():
        def build(seed):
            size = [2, 4, 8][int(hash01(1, seed) * 2.99)]
            shift = int(hash01(2, seed) * 3.99) * 2
            src = [((j // size) * size + shift) % 16 for j in range(16)]
            return src, 0, mask([14, 15]) if hash01(4, seed) > 0.5 else 0
        return variants("Half Repeat", 3300, build)

    def glitch():
        def build(seed):
            src = [int(hash01(j // 2, seed) * 7.99) * 2 for j in range(16)]
            return src, mask([j for j in range(16) if hash01(j, seed + 1) > 0.85]), 0
        return variants("Half Glitch", 3400, build)

    return slice_bank([shuffle, reverse, repeat, glitch])


def glitch_slices():
    def make(prefix, seed0, density, fills):
        out = []
        for i in range(16):
            seed = seed0 + i
            src = [int(hash01(j, seed) * 15.99) if hash01(j, seed + 9) < density else j for j in range(16)]
            fa = mask([j for j in range(16) if hash01(j, seed + 2) > 1.0 - fills])
            fb = mask([j for j in range(16) if hash01(j, seed + 4) > 1.0 - fills * 0.6]) & ~fa
            out.append((f"{prefix} {i + 1}", src, fa, fb))
        return out

    return slice_bank([lambda: make("Glitch Mild", 2700, 0.3, 0.1), lambda: make("Glitch Mid", 2800, 0.5, 0.2),
                       lambda: make("Glitch Heavy", 2900, 0.8, 0.3), lambda: make("Glitch Fills", 3000, 0.4, 0.5)])


def all_banks():
    banks = {}

    def add(name, description, kind, type_, bank):
        banks[name] = {"kind": kind, "type": type_, "name": name, "description": description, "bank": bank}

    add("Techno Gates", "Euclidean and classic four-to-the-floor chops (16 steps).", "rhythm", 0, rhythm_bank(techno_gates()))
    add("Trap Hats", "32-step hat gates with rolls; set Step Size to 1/32.", "rhythm", 0, rhythm_bank(trap_hats()))
    add("Half-time Gates", "Two-bar gates for half-time grooves.", "rhythm", 0, rhythm_bank(halftime_gates()))
    add("Techno Filters", "Saws, squares and acid steps per beat and bar.", "rhythm", 1, rhythm_bank(techno_filters()))
    add("Wobbles", "Cosine wobbles at straight, dotted and changing speeds.", "rhythm", 1, rhythm_bank(wobbles()))
    add("Filter Builds", "Rises and falls over 1, 2 and 4 bars.", "rhythm", 1, rhythm_bank(filter_builds()))
    add("Breakbeat Repeats", "Beat and 16th repeats for breaks (16 steps).", "rhythm", 2, rhythm_bank(breakbeat_repeats()))
    add("Trap Rolls", "32nd-note rolls and ratchets; set Step Size to 1/32.", "rhythm", 2, rhythm_bank(trap_rolls()))
    add("Tape Echoes", "Look-backs that sound like rhythmic echoes.", "rhythm", 2, rhythm_bank(tape_echoes()))
    add("Breakbeat Slices", "Beat swaps, reversals, repeats and glitches for breaks.", "slice", 0, breakbeat_slices())
    add("Half-time Slices", "Slice patterns that halve the groove.", "slice", 0, halftime_slices())
    add("Glitch Slices", "Random slice orders with fills, mild to heavy.", "slice", 0, glitch_slices())
    return banks
