"""Factory global presets (round 20): 100 whole-Mod8 setups in 9 categories.

Every preset loads silent (all knobs at 0) and stores 4-8 named Morph scenes;
the first scene is dry, so the Morph fader performs the preset from left to
right. Slot numbers in scenes and modulation are 1-based.
"""

from factory_core import Lfo, Mod, S
from factory_core import rate as R

def pat(index):
    """Knob value that selects pattern `index` (0-based) of a full 36-pattern order:
    the effect picks floor(value * 36), so aim at the middle of that range."""
    return round((index + 0.5) / 36.0, 4)


PUMP = pat(18)  # "Pump Quarter" in Techno Gates


def build(f):
    P = f.preset

    # ================================================================ Build-ups
    c = "Build-ups"
    P(c, "Quarter Stutter Build", "1/4 repeats climbing to 1/32 while a high-pass opens and the hall grows.",
      {1: S("stutterq", rateSlow=R("1/4"), rateFast=R("1/32")),
       2: S("filter", type="HP 24", cutoff=20.0, reso=0.25, macro={"cutoff": 0.8}),
       3: S("reverb", mode="Hall", decay=3.0, mix=0.35)},
      [("Dry", {}), ("Bar 1", {1: 0.2}), ("Bar 2", {1: 0.45, 2: 0.3}), ("Bar 3", {1: 0.7, 2: 0.55, 3: 0.3}),
       ("Peak", {1: 1.0, 2: 0.8, 3: 0.6}), ("Release", {3: 0.8})])
    P(c, "Filter Riser 4 Bars", "A four-bar filter build with a plate, then 1/8 repeats on top.",
      {1: S("fpattern", pattern="Build Up", length="4 bars", speedMode="Once", reso=0.4),
       2: S("stutterr", rate=R("1/8")),
       3: S("reverb", mode="Plate", decay=2.5, mix=0.3)},
      [("Dry", {}), ("Filter", {1: 0.5}), ("Filter + Space", {1: 0.7, 3: 0.4}), ("Repeats", {1: 0.9, 2: 0.4, 3: 0.5}),
       ("Peak", {1: 1.0, 2: 0.9, 3: 0.7})])
    P(c, "Snare Roll Build", "Break repeats turning into faster rolls, thinned by a high-pass.",
      {1: S("rtime", bank="Breakbeat Repeats"),
       2: S("stutterr", rate=R("1/8"), macro={"rate": 0.6}),
       3: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.7}),
       4: S("reverb", mode="Room", size=0.4, decay=1.2, mix=0.3)},
      [("Dry", {}), ("Repeats", {1: pat(4)}), ("Rolls", {1: pat(11), 2: 0.3}), ("Faster", {2: 0.6, 3: 0.4}),
       ("Peak", {2: 1.0, 3: 0.75, 4: 0.5})])
    P(c, "Triplet Tension", "Triplet stutters and a fast phaser over a rising high-pass.",
      {1: S("stutterq", rateSet="Triplet", rateSlow=R("1/4T"), rateFast=R("1/16T")),
       2: S("phaser", rateSync="1/8", depth=0.8, mix=0.6),
       3: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.75}),
       4: S("reverb", mode="Hall", mix=0.3)},
      [("Dry", {}), ("Phase", {2: 0.5}), ("Triplets", {1: 0.3, 2: 0.6}), ("Thin", {1: 0.6, 2: 0.7, 3: 0.4}),
       ("Peak", {1: 1.0, 2: 0.8, 3: 0.8, 4: 0.5})])
    P(c, "Gated Riser", "Euclidean gates tightening while the high-pass rises and tape warms it up.",
      {1: S("rvol", bank="Techno Gates"),
       2: S("fpattern", pattern="HP Rise", length="2 bars"),
       3: S("dist", curve="Tape", drive=8.0, output=-3.0),
       4: S("reverb", mode="Ambient", decay=5.0, mix=0.3)},
      [("Dry", {}), ("Gate 5/16", {1: pat(1)}), ("Gate 9/16", {1: pat(3), 2: 0.3}), ("Gate 13/16", {1: pat(5), 2: 0.6, 3: 0.4}),
       ("Peak", {1: pat(13), 2: 0.9, 3: 0.6, 4: 0.5})])
    P(c, "Pitch Climb", "A loop that rises a semitone each time, with shimmer above.",
      {1: S("looper", reverse="Alternate", pitchStep=1, pitchRange=12),
       2: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.6}),
       3: S("reverb", mode="Shimmer", shimmer=0.5, interval="+12", decay=5.0, mix=0.3)},
      [("Dry", {}), ("Loop", {1: 0.3}), ("Climb", {1: 0.6, 2: 0.3}), ("Shimmer", {1: 0.8, 2: 0.5, 3: 0.5}),
       ("Peak", {1: 1.0, 2: 0.7, 3: 0.8})])
    P(c, "Wobble Build", "Wobbles speed up into drive and 1/16 stutters.",
      {1: S("rfilt", bank="Wobbles", reso=0.5),
       2: S("dist", curve="Soft Clip", drive=10.0, output=-3.0),
       3: S("stutterq", rateSlow=R("1/8"), rateFast=R("1/32"))},
      [("Dry", {}), ("Slow Wobble", {1: pat(4)}), ("Wobble 1/8", {1: pat(2), 2: 0.3}), ("Speed Up", {1: pat(13), 2: 0.5}),
       ("Stutter", {1: pat(13), 2: 0.6, 3: 0.6}), ("Peak", {1: pat(14), 2: 0.8, 3: 1.0})])
    P(c, "Reverse Swell Build", "Reversed bars swelling into a big hall under a rising high-pass.",
      {1: S("rdelay", timeL="1 bar", timeR="1 bar", mix=0.5),
       2: S("reverb", mode="Hall", size=0.8, decay=4.0, mix=0.35),
       3: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.7}),
       4: S("stutterr", rate=R("1/16"))},
      [("Dry", {}), ("Swell", {1: 0.4}), ("Hall", {1: 0.6, 2: 0.4}), ("Thin", {1: 0.7, 2: 0.6, 3: 0.5}),
       ("Peak", {1: 0.8, 2: 0.8, 3: 0.8, 4: 0.7})])
    P(c, "Euclid Build", "Euclidean gates getting denser with repeats and a filter on top.",
      {1: S("rvol", bank="Techno Gates", smooth="Smooth"),
       2: S("stutterr", rate=R("1/8"), gate=0.7),
       3: S("filter", type="LP 24", reso=0.35)},
      [("Dry", {}), ("3/16", {1: pat(0)}), ("7/16", {1: pat(2), 3: 0.2}), ("11/16", {1: pat(4), 3: 0.3}),
       ("Repeats", {1: pat(4), 2: 0.4, 3: 0.4}), ("Peak", {2: 1.0, 3: 0.55})])
    P(c, "Granular Riser", "Octave-up grains floating into a shimmer, thinned from below.",
      {1: S("gran", pitch=12.0, size=60.0),
       2: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.7}),
       3: S("reverb", mode="Shimmer", shimmer=0.6, interval="+12", decay=6.0, mix=0.35)},
      [("Dry", {}), ("Grains", {1: 0.3}), ("Brighter", {1: 0.5, 2: 0.3}), ("Shimmer", {1: 0.7, 2: 0.5, 3: 0.4}),
       ("Peak", {1: 0.9, 2: 0.8, 3: 0.7})])
    P(c, "Loop Shrink Build", "A beat loop shrinking step by step until it buzzes, then a stutter on top.",
      {1: S("looper", size=0.3, macro={"size": 0.7}),
       2: S("stutterq", rateSlow=R("1/8"), rateFast=R("1/64")),
       3: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.6})},
      [("Dry", {}), ("1 Beat", {1: 0.15}), ("Half Beat", {1: 0.45}), ("Quarter Beat", {1: 0.75, 3: 0.3}),
       ("Buzz", {1: 1.0, 3: 0.5}), ("Stutter Peak", {2: 1.0, 3: 0.7})])
    P(c, "Jet Flanger Build", "A jet flanger and a rising high-pass ahead of 1/32 stutters.",
      {1: S("flanger", rateSync="1 bar", feedback=0.75, mix=0.6),
       2: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.75}),
       3: S("stutterq", rateSlow=R("1/4"), rateFast=R("1/32"))},
      [("Dry", {}), ("Jet", {1: 0.5}), ("Jet + Thin", {1: 0.7, 2: 0.4}), ("Stutter", {1: 0.8, 2: 0.6, 3: 0.4}),
       ("Peak", {1: 1.0, 2: 0.85, 3: 1.0})])

    # ================================================================ Drops & breaks
    c = "Drops & breaks"
    P(c, "Tape Stop Drop", "A one-bar tape stop into a hall - the knob drives it, Morph sets the space.",
      {1: S("tapestop", time="1 bar", downCurve=0.3),
       2: S("reverb", mode="Hall", decay=3.0, mix=0.35),
       3: S("filter", type="LP 24", reso=0.2)},
      [("Dry", {}), ("Darker", {3: 0.4}), ("Brake", {1: 0.5, 3: 0.4}), ("Brake + Hall", {1: 0.8, 2: 0.5, 3: 0.5}),
       ("Stop", {1: 1.0, 2: 0.6, 3: 0.6})])
    P(c, "Breakdown Low-pass", "Muffle, then sink under water with dub echoes and a hall.",
      {1: S("filter", type="LP 24", reso=0.3),
       2: S("dub", timeL="1/4.", timeR="1/4.", feedback=0.55, mix=0.4),
       3: S("reverb", mode="Hall", decay=3.5, mix=0.35)},
      [("Dry", {}), ("Muffle", {1: 0.4}), ("Deep", {1: 0.65, 2: 0.3}), ("Underwater", {1: 0.85, 2: 0.5, 3: 0.4}),
       ("Space", {1: 0.9, 2: 0.6, 3: 0.7})])
    P(c, "Half-time Break", "Half-time slices with a darker filter and a short room.",
      {1: S("slice", bank="Half-time Slices", type="Shuffle"),
       2: S("filter", type="LP 12", reso=0.2),
       3: S("reverb", mode="Room", size=0.35, decay=1.0, mix=0.3)},
      [("Dry", {}), ("Half-time", {1: 0.2}), ("Variation", {1: 0.5, 2: 0.3}), ("Darker", {1: 0.7, 2: 0.5, 3: 0.4}),
       ("Heavy", {1: 0.95, 2: 0.6, 3: 0.5})])
    P(c, "Beat Repeat Drop", "Quarter repeats collapsing into a tape stop.",
      {1: S("stutterr", rate=R("1/4"), macro={"rate": 0.4}),
       2: S("tapestop", time="1/2"),
       3: S("filter", type="LP 24")},
      [("Dry", {}), ("Repeat", {1: 0.2}), ("Faster", {1: 0.6, 3: 0.3}), ("Stop", {1: 0.6, 2: 0.8, 3: 0.4}),
       ("Full Stop", {2: 1.0, 3: 0.6})])
    P(c, "Kick Drop Filter", "The filter drops on every kick, with tube warmth.",
      {1: S("fpattern", pattern="Kick Drop", length="1 bar", reso=0.45),
       2: S("dist", curve="Tube", drive=9.0, output=-3.0),
       3: S("reverb", mode="Room", decay=0.9, mix=0.25)},
      [("Dry", {}), ("Drop", {1: 0.5}), ("Drive", {1: 0.7, 2: 0.4}), ("Room", {1: 0.8, 2: 0.5, 3: 0.5}),
       ("Heavy", {1: 1.0, 2: 0.8, 3: 0.4})])
    P(c, "Reverse Into Drop", "A reversed bar sucks into the drop; the high-pass clears the way.",
      {1: S("rdelay", timeL="1 bar", timeR="1 bar", mix=0.6),
       2: S("reverb", mode="Plate", decay=2.5, mix=0.3),
       3: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.7})},
      [("Dry", {}), ("Reverse", {1: 0.5}), ("Reverse + Plate", {1: 0.7, 2: 0.5}), ("Thin", {1: 0.8, 2: 0.6, 3: 0.5}),
       ("Suck In", {1: 1.0, 2: 0.7, 3: 0.8})])
    P(c, "Spin Back Drop", "A record spun back up after stutters.",
      {1: S("stutterq", rateSlow=R("1/8"), rateFast=R("1/32")),
       2: S("tapestop", mode="Spin Up", time="1/2"),
       3: S("reverb", mode="Chamber", decay=1.8, mix=0.3)},
      [("Dry", {}), ("Stutter", {1: 0.4}), ("Faster", {1: 0.8}), ("Spin", {2: 0.8, 3: 0.4}), ("Spin + Space", {2: 1.0, 3: 0.7})])
    P(c, "Silence Gaps", "Stop-and-go gates cutting holes into the groove before the drop.",
      {1: S("rvol", bank="Techno Gates"),
       2: S("filter", type="LP 24", reso=0.25),
       3: S("dub", timeL="1/8", timeR="1/8", pingpong="On", feedback=0.4, mix=0.3)},
      [("Dry", {}), ("Stop And Go", {1: pat(30)}), ("Bar Tail", {1: pat(31), 3: 0.3}), ("Two Stabs", {1: pat(21), 2: 0.3, 3: 0.5}),
       ("Stab Bar", {1: pat(20), 2: 0.5, 3: 0.6})])
    P(c, "Dub Breakdown", "Classic dub: echo throws in parallel with a hall, under a closing filter.",
      {1: S("filter", type="LP 24", reso=0.3),
       2: S("dub", timeL="1/4.", timeR="1/4.", feedback=0.65, filter="Low-pass", cutoff=2500.0, mix=0.5),
       3: S("reverb", mode="Hall", decay=4.0, mix=0.4)},
      [("Dry", {}), ("Echo", {2: 0.4}), ("Echo + Hall", {2: 0.6, 3: 0.4}), ("Close", {1: 0.5, 2: 0.7, 3: 0.6}),
       ("Deep Dub", {1: 0.8, 2: 0.9, 3: 0.8})],
      routing=[[1], [2, 3]])
    P(c, "Slice Breakdown", "Breakbeat slices with repeats folded in.",
      {1: S("slice", bank="Breakbeat Slices", type="Shuffle"),
       2: S("rtime", bank="Breakbeat Repeats"),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Shuffle", {1: 0.25}), ("More", {1: 0.55}), ("Repeats", {1: 0.55, 2: pat(5)}),
       ("Break", {1: 0.8, 2: pat(12), 3: 0.4}), ("Deep Break", {1: 1.0, 2: pat(13), 3: 0.6})])
    P(c, "Grain Freeze Break", "Grains hold one moment while the groove drops away.",
      {1: S("gran", mode="Position", direction="Ping Pong", size=250.0),
       2: S("filter", type="LP 24", reso=0.2),
       3: S("reverb", mode="Ambient", decay=6.0, mix=0.35)},
      [("Dry", {}), ("Hold", {1: 0.4}), ("Darker Hold", {1: 0.6, 2: 0.4}), ("Frozen", {1: 0.8, 2: 0.5, 3: 0.5}),
       ("Cloud", {1: 1.0, 2: 0.6, 3: 0.8})])
    P(c, "Drop Impact", "Drive, a quick tape stop and a huge hall for one big hit.",
      {1: S("dist", curve="Tube", drive=14.0, output=-4.0),
       2: S("tapestop", time="1/4"),
       3: S("reverb", mode="Hall", size=0.9, decay=5.0, mix=0.4)},
      [("Dry", {}), ("Push", {1: 0.4}), ("Impact", {1: 0.7, 3: 0.5}), ("Stop", {1: 0.6, 2: 0.9, 3: 0.6}),
       ("Tail", {3: 0.9})])

    # ================================================================ Transitions
    c = "Transitions"
    P(c, "Dub Echo Throw", "Throw the first 1/16 of each beat into a dub echo, thinned and spaced.",
      {1: S("dub", gate="1/16 ---", feedback=0.5, mix=0.4),
       2: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.6}),
       3: S("reverb", mode="Plate", mix=0.3)},
      [("Dry", {}), ("Throw", {1: 0.5}), ("Throw + Thin", {1: 0.7, 2: 0.4}), ("Out", {1: 0.9, 2: 0.6, 3: 0.6})])
    P(c, "Reverse Swell In", "Reverse delays swelling into the next section.",
      {1: S("rdelay", timeL="1/2", timeR="1/2", fade=0.2, mix=0.5),
       2: S("reverb", mode="Hall", decay=3.0, mix=0.35)},
      [("Dry", {}), ("Swell", {1: 0.4}), ("Bigger", {1: 0.7, 2: 0.4}), ("Full", {1: 1.0, 2: 0.7})])
    P(c, "Filter Sweep Out", "Low-pass closing with a phaser turning along.",
      {1: S("filter", type="LP 24", reso=0.4),
       2: S("phaser", rateSync="1 bar", depth=0.8, mix=0.5)},
      [("Dry", {}), ("Phase", {2: 0.5}), ("Close", {1: 0.5, 2: 0.6}), ("Closed", {1: 0.85, 2: 0.7}), ("Gone", {1: 1.0, 2: 0.8})])
    P(c, "Wash Out", "An ambient reverb and spectral bands washing everything away.",
      {1: S("spectral", relation="Third Octave", feedback=0.6, mix=0.4),
       2: S("reverb", mode="Ambient", decay=8.0, mix=0.4),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Haze", {1: 0.4}), ("Wash", {1: 0.6, 2: 0.5}), ("Wash Out", {1: 0.8, 2: 0.8, 3: 0.5}),
       ("Gone", {1: 1.0, 2: 1.0, 3: 0.7})])
    P(c, "Ping Pong Exit", "1/8 ping-pong echoes as the low end disappears.",
      {1: S("pdelay", pattern="Ping Pong", timeSync="1/8", mix=0.5),
       2: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.6})},
      [("Dry", {}), ("Echo", {1: 0.4}), ("Echo + Thin", {1: 0.6, 2: 0.4}), ("Exit", {1: 0.9, 2: 0.8})])
    P(c, "Tape Fall Out", "Falling tape echoes and a slow stop to leave the track.",
      {1: S("pdelay", pattern="Tape Fall", mix=0.5),
       2: S("tapestop", time="2 bars", downCurve=0.4)},
      [("Dry", {}), ("Fall", {1: 0.5}), ("Fall More", {1: 0.8}), ("Stop", {1: 0.8, 2: 1.0})])
    P(c, "Riser Echo", "Tonal echoes tuned in fifths while a high-pass rises.",
      {1: S("tonal", unit="Fifths", noteL=1, noteR=-1, feedback=0.8, mix=0.35),
       2: S("filter", type="HP 24", cutoff=20.0, macro={"cutoff": 0.7}),
       3: S("reverb", mode="Plate", mix=0.3)},
      [("Dry", {}), ("Tones", {1: 0.4}), ("Rise", {1: 0.6, 2: 0.5}), ("Peak", {1: 0.8, 2: 0.8, 3: 0.5})])
    P(c, "Stutter Fade Out", "Stutters fading out through a smooth volume pattern.",
      {1: S("stutterq", rateSlow=R("1/4"), rateFast=R("1/16")),
       2: S("rvol", bank="Techno Gates", smooth="Smooth")},
      [("Dry", {}), ("Stutter", {1: 0.4}), ("Fade", {1: 0.5, 2: pat(27)}), ("Fade More", {1: 0.7, 2: pat(27)}),
       ("Faded", {1: 0.9, 2: pat(27)})])
    P(c, "Phaser Transition", "A slow phaser and through-zero flanger sliding into the next part.",
      {1: S("phaser", stages="8", rateSync="2 bars", depth=0.9, mix=0.6),
       2: S("flanger", mode="Through-Zero", rateSync="2 bars", mix=0.5)},
      [("Dry", {}), ("Phase", {1: 0.5}), ("Phase + Flange", {1: 0.7, 2: 0.5}), ("Deep", {1: 1.0, 2: 0.8})])
    P(c, "Half-bar Repeat Out", "Loops the last half bar and lets it ring into the hall.",
      {1: S("looper", size=0.55),
       2: S("reverb", mode="Hall", decay=3.0, mix=0.35),
       3: S("filter", type="LP 24")},
      [("Dry", {}), ("Loop", {1: 0.2}), ("Loop + Hall", {1: 0.3, 2: 0.5}), ("Fade", {1: 0.3, 2: 0.7, 3: 0.6})])
    P(c, "Vinyl Stop Transition", "A detuned, darkening record stop to change sections.",
      {1: S("tapestop", time="1/2"),
       2: S("chorus", rateHz=0.2, depth=0.6, mix=0.5),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Detune", {2: 0.5}), ("Darker", {2: 0.6, 3: 0.4}), ("Stop", {1: 0.9, 2: 0.7, 3: 0.5})])
    P(c, "Granular Bridge", "Stretched grains and a hall bridging two sections.",
      {1: S("gran", size=150.0, distance=70.0),
       2: S("reverb", mode="Hall", decay=4.0, mix=0.35),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Stretch", {1: 0.4}), ("Bridge", {1: 0.7, 2: 0.5}), ("Far", {1: 0.9, 2: 0.8, 3: 0.5})])

    # ================================================================ Glitch & stutter
    c = "Glitch & stutter"
    P(c, "Random Stutter Glitch", "Random rates with pitch jumps; an S&H LFO moves the pan.",
      {1: S("stutterq", rateSlow=R("1/8"), rateFast=R("1/64"), mode="Random", jitter=12, chance=0.4),
       2: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.45})},
      [("Dry", {}), ("Glitch", {1: 0.4}), ("Busy", {1: 0.7}), ("Narrow", {1: 0.7, 2: 0.4}), ("Chaos", {1: 1.0, 2: 0.6})],
      lfos={1: Lfo("S&H", "1/16")}, mods=[Mod("lfo1", 1, "pan", 0.4, uni=True)])
    P(c, "Slice Mangler", "Glitch slice orders from mild to heavy.",
      {1: S("slice", bank="Glitch Slices", type="Glitch", fillA=0.3, fillB=0.2),
       2: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.4})},
      [("Dry", {}), ("Mild", {1: 0.15}), ("Mid", {1: 0.4}), ("Heavy", {1: 0.65, 2: 0.3}), ("Fills", {1: 0.9, 2: 0.4})])
    P(c, "Granular Stutter", "Tiny grains and 1/16 repeats for a digital buzz.",
      {1: S("gran", size=15.0, distance=10.0, window="Sharp"),
       2: S("stutterr", rate=R("1/16"), gate=0.6)},
      [("Dry", {}), ("Grains", {1: 0.4}), ("Repeats", {2: 0.4}), ("Both", {1: 0.6, 2: 0.6}), ("Buzz", {1: 1.0, 2: 0.9})])
    P(c, "Bit Glitch", "Bitcrushed repeats chopped by a gate.",
      {1: S("dist", curve="Bit", drive=20.0, output=-4.0),
       2: S("stutterr", rate=R("1/16")),
       3: S("rvol", bank="Techno Gates")},
      [("Dry", {}), ("Crush", {1: 0.4}), ("Crushed Repeats", {1: 0.5, 2: 0.4}), ("Chopped", {1: 0.6, 2: 0.5, 3: pat(6)}),
       ("Destroyed", {1: 0.9, 2: 0.8, 3: pat(14)})])
    P(c, "Ratchet Rolls", "Trap rolls and ratchets with a dub echo catching them.",
      {1: S("rtime", bank="Trap Rolls", step="1/32"),
       2: S("dub", timeL="1/8", timeR="1/8.", link="Off", feedback=0.3, mix=0.25)},
      [("Dry", {}), ("Roll Beat 4", {1: pat(0)}), ("Rolls 2 & 4", {1: pat(2)}), ("Machine", {1: pat(15), 2: 0.4}),
       ("Fast Machine", {1: pat(16), 2: 0.6})])
    P(c, "Transient Rolls", "Every hit turns into a fast roll, darkened by a filter.",
      {1: S("tlooper", hold="1/32", sensitivity=0.6),
       2: S("filter", type="LP 12", reso=0.3)},
      [("Dry", {}), ("Rolls", {1: 0.4}), ("More", {1: 0.7}), ("Dark Rolls", {1: 0.8, 2: 0.5})])
    P(c, "Pitch Jitter Repeats", "Fast pitched rolls with an S&H ring modulator.",
      {1: S("stutterr", rate=R("1/32"), jitter=7, chance=1.0),
       2: S("ring", freq=300.0, mix=0.4)},
      [("Dry", {}), ("Rolls", {1: 0.3}), ("Ring", {1: 0.5, 2: 0.4}), ("Wild", {1: 0.8, 2: 0.7})],
      lfos={1: Lfo("S&H", "1/8")}, mods=[Mod("lfo1", 2, "freq", 0.4)])
    P(c, "Glitch Pan Chop", "Gated, panning stutters over a 16th gate.",
      {1: S("stutterq", rateSlow=R("1/8"), rateFast=R("1/32"), gate=0.5, pan=0.8),
       2: S("rvol", bank="Techno Gates")},
      [("Dry", {}), ("Chop", {2: pat(13)}), ("Pan Stutter", {1: 0.4, 2: pat(13)}), ("Faster", {1: 0.8, 2: pat(14)})])
    P(c, "Reverse Glitch", "Alternating reverse loops and reversed slices.",
      {1: S("looper", reverse="Alternate", size=0.3),
       2: S("slice", type="Reverse", length="2 beats")},
      [("Dry", {}), ("Reverse Loop", {1: 0.3}), ("Slices", {2: 0.4}), ("Both", {1: 0.5, 2: 0.6}), ("Full", {1: 0.8, 2: 1.0})])
    P(c, "Micro Loops", "Very short loops with pitch steps - turning beats into tones.",
      {1: S("looper", size=0.6, pitchStep=2, pitchRange=12, macro={"size": 0.4}),
       2: S("filter", type="LP 12", reso=0.3)},
      [("Dry", {}), ("Short", {1: 0.3}), ("Shorter", {1: 0.6}), ("Tones", {1: 0.9, 2: 0.3}), ("Dark Tones", {1: 1.0, 2: 0.6})])
    P(c, "Digital Stutter", "1/64 stutters through a bitcrusher and a comb.",
      {1: S("stutterq", rateSlow=R("1/16"), rateFast=R("1/64")),
       2: S("dist", curve="Bit", drive=16.0, output=-4.0),
       3: S("comb", tune="Note", note=60, feedback=0.7, mix=0.4)},
      [("Dry", {}), ("Stutter", {1: 0.4}), ("Crush", {1: 0.5, 2: 0.4}), ("Comb", {1: 0.6, 2: 0.4, 3: 0.5}),
       ("Digital", {1: 1.0, 2: 0.7, 3: 0.7})])
    P(c, "Broken Machine", "Heavy glitch slices, scratches and drive.",
      {1: S("slice", bank="Glitch Slices", type="Glitch", fillA=0.4),
       2: S("tapestop", mode="Scratch", interval="1/2"),
       3: S("dist", curve="Asymmetric", drive=12.0, output=-4.0)},
      [("Dry", {}), ("Glitch", {1: 0.5}), ("Scratch", {1: 0.5, 2: 0.6}), ("Broken", {1: 0.8, 2: 0.6, 3: 0.5}),
       ("Smashed", {1: 1.0, 2: 0.8, 3: 0.8})])

    # ================================================================ Rhythmic gates
    c = "Rhythmic gates"
    P(c, "Trance Gate 16ths", "Classic trance gates with a filter and a plate.",
      {1: S("rvol", bank="Techno Gates"),
       2: S("filter", type="LP 24", reso=0.3),
       3: S("reverb", mode="Plate", decay=2.0, mix=0.3)},
      [("Dry", {}), ("Offbeat 16ths", {1: pat(13)}), ("Trance Chop", {1: pat(14)}), ("Chop + Plate", {1: pat(15), 3: 0.4}),
       ("Darker", {1: pat(14), 2: 0.4, 3: 0.5})])
    P(c, "Euclid Gate Groove", "Euclidean gates with dub echoes filling the gaps.",
      {1: S("rvol", bank="Techno Gates"),
       2: S("dub", timeL="1/8.", timeR="1/8.", feedback=0.45, mix=0.35)},
      [("Dry", {}), ("5/16", {1: pat(1)}), ("7/16", {1: pat(2)}), ("7/16 Echo", {1: pat(8), 2: 0.4}),
       ("9/16 Echo", {1: pat(9), 2: 0.6}), ("11/16 Echo", {1: pat(10), 2: 0.6})])
    P(c, "Trap Hat Gate", "32nd hat gates with rolls.",
      {1: S("rvol", bank="Trap Hats", step="1/32"),
       2: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.4})},
      [("Dry", {}), ("16ths", {1: pat(0)}), ("Roll Beat 4", {1: pat(2)}), ("Rolls", {1: pat(4)}),
       ("Thin Rolls", {1: pat(4), 2: 0.4}), ("Machine Gun", {1: pat(29), 2: 0.3})])
    P(c, "Half-time Pump", "Two-bar half-time gates under a gentle low-pass.",
      {1: S("rvol", bank="Half-time Gates", smooth="Smooth"),
       2: S("filter", type="LP 12", reso=0.2)},
      [("Dry", {}), ("Half Pulse", {1: pat(0)}), ("Half Chop", {1: pat(1)}), ("Lazy 8ths", {1: pat(5), 2: 0.3}),
       ("Heavy One", {1: pat(7), 2: 0.4})])
    P(c, "Sidechain Pump", "Smooth quarter-note pumping like a sidechained compressor.",
      {1: S("rvol", bank="Techno Gates", smooth="Smooth", depth=0.8),
       2: S("filter", type="LP 12")},
      [("Dry", {}), ("Soft Pump", {1: pat(19)}), ("Pump", {1: PUMP}), ("Pump + Dark", {1: PUMP, 2: 0.3})])
    P(c, "Filter Gate Acid", "Acid filter steps through a ladder with drive.",
      {1: S("rfilt", bank="Techno Filters", reso=0.6),
       2: S("dist", curve="Tape", drive=10.0, output=-3.0)},
      [("Dry", {}), ("Saw Beat", {1: pat(0)}), ("Acid", {1: pat(12)}), ("Acid 2", {1: pat(13), 2: 0.4}),
       ("Random Acid", {1: pat(20), 2: 0.6})])
    P(c, "Wobble Gate", "Synced wobbles with saturation, an LFO opening the resonance.",
      {1: S("rfilt", bank="Wobbles", reso=0.5),
       2: S("dist", curve="Soft Clip", drive=8.0, output=-2.0)},
      [("Dry", {}), ("Wobble 1/4", {1: pat(0)}), ("Wobble 1/8", {1: pat(2)}), ("Speed Change", {1: pat(12), 2: 0.4}),
       ("Heavy", {1: pat(14), 2: 0.7})],
      lfos={1: Lfo("Triangle", "1 bar")}, mods=[Mod("lfo1", 1, "reso", 0.3, uni=True)])
    P(c, "Repeat Gate Groove", "Break repeats and a gate interlocking.",
      {1: S("rtime", bank="Breakbeat Repeats"),
       2: S("rvol", bank="Techno Gates")},
      [("Dry", {}), ("Repeats", {1: pat(0)}), ("Gate", {1: pat(0), 2: pat(19)}), ("Rolls", {1: pat(9), 2: pat(18)}),
       ("Busy", {1: pat(12), 2: pat(23)})])
    P(c, "Chopped Pads", "Soft swung gates for pads and chords, with chorus and space.",
      {1: S("rvol", swing=0.4, smooth="Smooth"),
       2: S("chorus", mode="Wide", voices=5, mix=0.5),
       3: S("reverb", mode="Hall", decay=3.0, mix=0.35)},
      [("Dry", {}), ("Chop", {1: 0.3}), ("Chop + Width", {1: 0.4, 2: 0.5}), ("Lush", {1: 0.5, 2: 0.6, 3: 0.5}),
       ("Faster", {1: 0.8, 2: 0.6, 3: 0.5})])
    P(c, "Stereo Chop", "Panning stutters, a gate and a phaser.",
      {1: S("stutterq", rateSlow=R("1/8"), rateFast=R("1/16"), pan=1.0, gate=0.7),
       2: S("rvol", bank="Techno Gates"),
       3: S("phaser", rateSync="1/2", mix=0.5)},
      [("Dry", {}), ("Gate", {2: pat(16)}), ("Pan", {1: 0.3, 2: pat(16)}), ("Phase", {1: 0.3, 2: pat(17), 3: 0.5}),
       ("Wide", {1: 0.7, 2: pat(17), 3: 0.7})])
    P(c, "Triplet Gate", "Gates in 1/8 triplets under a filter.",
      {1: S("rvol", step="1/8T"),
       2: S("filter", type="LP 24", reso=0.3)},
      [("Dry", {}), ("Triplet", {1: 0.25}), ("Triplet 2", {1: 0.5}), ("Darker", {1: 0.5, 2: 0.4}), ("Busy", {1: 0.85, 2: 0.4})])
    P(c, "Gate And Echo", "Gates with ping-pong echoes in parallel.",
      {1: S("rvol", bank="Techno Gates"),
       2: S("dub", timeL="1/8", timeR="1/8", pingpong="On", feedback=0.5, mix=0.4)},
      [("Dry", {}), ("Gate", {1: pat(12)}), ("Echo", {1: pat(12), 2: 0.4}), ("More Echo", {1: pat(18), 2: 0.7})],
      routing=[[1, 2]])

    # ================================================================ Tape & vinyl
    c = "Tape & vinyl"
    P(c, "Vinyl Brake", "A slow vinyl brake with detune and a darker tone.",
      {1: S("tapestop", time="1 bar", downCurve=0.4),
       2: S("chorus", rateHz=0.3, depth=0.5, mix=0.4),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Warp", {2: 0.5}), ("Dark Warp", {2: 0.6, 3: 0.4}), ("Brake", {1: 0.8, 2: 0.6, 3: 0.5})])
    P(c, "Wow And Flutter", "Tape wow and flutter with saturation; a slow LFO wobbles the pitch feel.",
      {1: S("chorus", rateHz=0.5, depth=0.5, delay=8.0, mix=0.6),
       2: S("flanger", rateMode="Free", rateHz=0.15, depth=0.3, feedback=0.2, mix=0.3),
       3: S("dist", curve="Tape", drive=8.0, output=-2.0)},
      [("Dry", {}), ("Wow", {1: 0.5}), ("Flutter", {1: 0.6, 2: 0.5}), ("Saturated", {1: 0.7, 2: 0.6, 3: 0.5})],
      lfos={1: Lfo("Smooth Random", hz=0.7, trigger="Free")}, mods=[Mod("lfo1", 1, "depth", 0.25)])
    P(c, "Scratch Session", "Scratches on the beat and repeats between them.",
      {1: S("tapestop", mode="Scratch", interval="1/4"),
       2: S("stutterr", rate=R("1/8"))},
      [("Dry", {}), ("Scratch", {1: 0.5}), ("Repeat", {2: 0.4}), ("Both", {1: 0.6, 2: 0.5}), ("Wild", {1: 1.0, 2: 0.8})])
    P(c, "Tape Echo Chamber", "Dark tape echoes in a chamber with saturation.",
      {1: S("dub", timeL="1/8.", timeR="1/8.", filter="Low-pass", cutoff=1800.0, feedback=0.45, mix=0.4),
       2: S("reverb", mode="Chamber", decay=2.0, mix=0.3),
       3: S("dist", curve="Tape", drive=4.0, output=-3.0)},
      [("Dry", {}), ("Echo", {1: 0.5}), ("Chamber", {1: 0.6, 2: 0.5}), ("Saturated", {1: 0.8, 2: 0.6, 3: 0.5})])
    P(c, "Slowing Tape", "Echoes sag in pitch, then the tape stops.",
      {1: S("pdelay", pattern="Tape Fall", decay=0.6, mix=0.45),
       2: S("tapestop", time="2 bars")},
      [("Dry", {}), ("Sag", {1: 0.4}), ("Sag More", {1: 0.7}), ("Stop", {1: 0.7, 2: 1.0})])
    P(c, "Spin Up Intro", "Spin the record up from nothing, then open the filter.",
      {1: S("tapestop", mode="Spin Up", time="1 bar"),
       2: S("filter", type="LP 24", reso=0.2)},
      [("Dry", {}), ("Muffled", {2: 0.6}), ("Spin", {1: 1.0, 2: 0.6}), ("Spin Open", {1: 1.0, 2: 0.2})])
    P(c, "Old Record", "Narrow band, tape grit and a slight warble.",
      {1: S("filter", type="BP 12", cutoff=1400.0, reso=0.1, drive=12.0, macro={"cutoff": 0.0, "reso": 0.2}),
       2: S("dist", curve="Tape", drive=10.0, output=-3.0),
       3: S("chorus", rateHz=0.4, depth=0.3, mix=0.4)},
      [("Dry", {}), ("Narrow", {1: 0.5}), ("Grit", {1: 0.6, 2: 0.5}), ("Old", {1: 0.8, 2: 0.6, 3: 0.6})])
    P(c, "Tape Loop Repeat", "Loops through warm tape and a low-pass.",
      {1: S("looper", size=0.35),
       2: S("dist", curve="Tape", drive=8.0, output=-2.0),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Warm", {2: 0.5}), ("Loop", {1: 0.3, 2: 0.5}), ("Dark Loop", {1: 0.5, 2: 0.6, 3: 0.5})])
    P(c, "Cassette Wobble", "Chorus, slow phaser and tape saturation like a worn cassette.",
      {1: S("chorus", rateHz=0.8, depth=0.4, mix=0.5),
       2: S("phaser", rateSync="2 bars", depth=0.5, mix=0.3),
       3: S("dist", curve="Tape", drive=7.0, output=-2.0),
       4: S("filter", type="LP 12")},
      [("Dry", {}), ("Wobble", {1: 0.5}), ("Phase", {1: 0.5, 2: 0.4}), ("Worn", {1: 0.7, 2: 0.5, 3: 0.5, 4: 0.4})])
    P(c, "Brake And Scratch", "A brake every bar, then scratches on the beat.",
      {1: S("tapestop", time="1/4", interval="1 bar", downCurve=0.5),
       2: S("tapestop", mode="Scratch", interval="1/4"),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Brake", {1: 0.6}), ("Scratch", {2: 0.6}), ("Dark Scratch", {2: 0.8, 3: 0.4})])

    # ================================================================ Space & ambience
    c = "Space & ambience"
    P(c, "Hall Wash", "A big hall that darkens as it grows.",
      {1: S("reverb", mode="Hall", size=0.85, decay=5.0, mix=0.4),
       2: S("filter", type="LP 12")},
      [("Dry", {}), ("Hall", {1: 0.3}), ("Bigger", {1: 0.6}), ("Wash", {1: 0.9, 2: 0.4}), ("Far", {1: 1.0, 2: 0.6})])
    P(c, "Shimmer Rise", "Shimmer above, grains in the middle, the lows thinned out.",
      {1: S("reverb", mode="Shimmer", shimmer=0.6, interval="+12", decay=7.0, mix=0.4),
       2: S("filter", type="HP 12", cutoff=20.0, macro={"cutoff": 0.5}),
       3: S("gran", pitch=12.0, size=90.0, mix=0.4)},
      [("Dry", {}), ("Shimmer", {1: 0.4}), ("Lift", {1: 0.6, 2: 0.3}), ("Grains", {1: 0.7, 2: 0.4, 3: 0.5}),
       ("Heaven", {1: 1.0, 2: 0.6, 3: 0.7})])
    P(c, "Reverse Hall", "Reverse delays feeding a hall.",
      {1: S("rdelay", timeL="1/2", timeR="1/2", fade=0.25, mix=0.5),
       2: S("reverb", mode="Hall", decay=4.0, mix=0.4)},
      [("Dry", {}), ("Reverse", {1: 0.4}), ("Hall", {1: 0.5, 2: 0.5}), ("Deep", {1: 0.8, 2: 0.8})])
    P(c, "Infinite Pad", "Stretched grains, chorus and an ambient tail - turns anything into a pad.",
      {1: S("gran", size=200.0, distance=100.0, spray=0.3, mix=0.6),
       2: S("chorus", mode="Wide", voices=6, mix=0.5),
       3: S("reverb", mode="Ambient", decay=10.0, mix=0.45)},
      [("Dry", {}), ("Stretch", {1: 0.4}), ("Wide", {1: 0.5, 2: 0.5}), ("Pad", {1: 0.7, 2: 0.6, 3: 0.6}),
       ("Endless", {1: 1.0, 2: 0.7, 3: 0.9})])
    P(c, "Spectral Haze", "Third-octave band delays hazing into a plate.",
      {1: S("spectral", relation="Third Octave", feedback=0.65, mix=0.45),
       2: S("reverb", mode="Plate", decay=3.0, mix=0.35)},
      [("Dry", {}), ("Haze", {1: 0.4}), ("Thicker", {1: 0.7}), ("Plate", {1: 0.8, 2: 0.6})])
    P(c, "Tonal Resonance", "Tuned echoes on a major third, in a hall.",
      {1: S("tonal", feedback=0.85, mix=0.4),
       2: S("reverb", mode="Hall", decay=4.0, mix=0.35)},
      [("Dry", {}), ("Tones", {1: 0.4}), ("Ringing", {1: 0.7}), ("Space", {1: 0.8, 2: 0.6})], key=("A", 2))
    P(c, "Plate Echo Space", "Pattern echoes into a bright plate.",
      {1: S("pdelay", pattern="Dotted", mix=0.4),
       2: S("reverb", mode="Plate", decay=2.5, mix=0.35)},
      [("Dry", {}), ("Echo", {1: 0.4}), ("Plate", {1: 0.5, 2: 0.5}), ("Wide", {1: 0.8, 2: 0.7})])
    P(c, "Dub Space", "Dub echoes and a hall side by side.",
      {1: S("dub", timeL="1/4.", timeR="1/4", link="Off", feedback=0.6, mix=0.5),
       2: S("reverb", mode="Hall", decay=4.5, mix=0.45),
       3: S("filter", type="LP 12")},
      [("Dry", {}), ("Echo", {1: 0.4}), ("Hall", {1: 0.4, 2: 0.5}), ("Deep", {1: 0.7, 2: 0.7, 3: 0.4})],
      routing=[[1, 2], [3]])
    P(c, "Comb Clouds", "Detuned combs blooming into an ambient reverb.",
      {1: S("comb", tune="Note", note=57, spread=15.0, feedback=0.8, damping=0.4, mix=0.4),
       2: S("reverb", mode="Ambient", decay=7.0, mix=0.45)},
      [("Dry", {}), ("Comb", {1: 0.4}), ("Clouds", {1: 0.5, 2: 0.6}), ("Bloom", {1: 0.8, 2: 0.9})])
    P(c, "Wide Chorus Space", "A wide ensemble in a hall.",
      {1: S("chorus", mode="Wide", voices=6, mix=0.5),
       2: S("reverb", mode="Hall", decay=3.0, mix=0.35)},
      [("Dry", {}), ("Wide", {1: 0.5}), ("Space", {1: 0.6, 2: 0.5}), ("Huge", {1: 0.9, 2: 0.8})])
    P(c, "Grain Clouds", "Reversed grain clouds in an ambient tail.",
      {1: S("gran", direction="Backward", spray=0.6, size=180.0, mix=0.6),
       2: S("reverb", mode="Ambient", decay=8.0, mix=0.45)},
      [("Dry", {}), ("Grains", {1: 0.4}), ("Cloud", {1: 0.6, 2: 0.5}), ("Storm", {1: 1.0, 2: 0.8})])
    P(c, "Deep Drone Space", "Low drone bands under a dark, long reverb.",
      {1: S("spectral", freq=55.0, reso=0.8, feedback=0.8, mix=0.4),
       2: S("reverb", mode="Ambient", decay=9.0, damping=0.7, mix=0.45),
       3: S("filter", type="LP 24")},
      [("Dry", {}), ("Drone", {1: 0.4}), ("Deep", {1: 0.6, 2: 0.5}), ("Abyss", {1: 0.8, 2: 0.8, 3: 0.5})])

    # ================================================================ Drive & lo-fi
    c = "Drive & lo-fi"
    P(c, "Tube Push", "Tube drive with a low-pass to keep it warm.",
      {1: S("dist", curve="Tube", drive=10.0, output=-3.0),
       2: S("filter", type="LP 12", reso=0.15)},
      [("Dry", {}), ("Warm", {1: 0.3}), ("Push", {1: 0.6}), ("Hot", {1: 0.9, 2: 0.3})])
    P(c, "Bitcrushed Beat", "Bit reduction chopped by gates.",
      {1: S("dist", curve="Bit", drive=18.0, output=-4.0),
       2: S("rvol", bank="Techno Gates")},
      [("Dry", {}), ("Crush", {1: 0.4}), ("Gate", {1: 0.5, 2: pat(14)}), ("Heavy", {1: 0.9, 2: pat(15)})],
      )
    P(c, "Foldback Destroy", "Wavefolding with a filter and repeats - loud and nasty.",
      {1: S("dist", curve="Foldback", drive=20.0, output=-8.0),
       2: S("filter", type="LP 24", reso=0.35),
       3: S("stutterr", rate=R("1/16"))},
      [("Dry", {}), ("Fold", {1: 0.4}), ("Darker", {1: 0.6, 2: 0.4}), ("Repeats", {1: 0.7, 2: 0.4, 3: 0.5}),
       ("Destroy", {1: 1.0, 2: 0.5, 3: 0.8})])
    P(c, "Lo-fi Radio", "Band-passed, saturated and gently warbling.",
      {1: S("filter", type="BP 12", cutoff=1800.0, reso=0.1, drive=12.0, macro={"cutoff": 0.0, "reso": 0.2}),
       2: S("dist", curve="Tape", drive=10.0, output=-3.0),
       3: S("chorus", rateHz=0.5, depth=0.3, mix=0.4)},
      [("Dry", {}), ("Radio", {1: 0.5}), ("Grit", {1: 0.6, 2: 0.5}), ("Broken Radio", {1: 0.9, 2: 0.7, 3: 0.6})])
    P(c, "Fuzz Wall", "Fuzz into a plate - a wall of noise.",
      {1: S("dist", curve="Fuzz", drive=20.0, filter="Low-pass", cutoff=4000.0, output=-8.0),
       2: S("reverb", mode="Plate", decay=2.0, mix=0.3)},
      [("Dry", {}), ("Fuzz", {1: 0.4}), ("Wall", {1: 0.7, 2: 0.4}), ("Max", {1: 1.0, 2: 0.6})])
    P(c, "Driven Comb Grit", "A saturated comb and diode distortion.",
      {1: S("comb", tune="Note", note=48, drive=10.0, feedback=0.75, mix=0.5),
       2: S("dist", curve="Diode", drive=12.0, output=-4.0)},
      [("Dry", {}), ("Comb", {1: 0.4}), ("Grit", {1: 0.5, 2: 0.4}), ("Harsh", {1: 0.8, 2: 0.7})])
    P(c, "Saturated Filter Sweep", "A ladder filter through tape, swept by an LFO.",
      {1: S("filter", type="Ladder 24", reso=0.6, drive=6.0),
       2: S("dist", curve="Tape", drive=9.0, output=-3.0)},
      [("Dry", {}), ("Sweep", {1: 0.4}), ("Hot", {1: 0.5, 2: 0.5}), ("Deep", {1: 0.8, 2: 0.6})],
      lfos={1: Lfo("Triangle", "1 bar")}, mods=[Mod("lfo1", 1, "cutoff", 0.3)])
    P(c, "Crushed Repeats", "Repeats through a bitcrusher.",
      {1: S("stutterr", rate=R("1/8")),
       2: S("dist", curve="Bit", drive=16.0, output=-4.0)},
      [("Dry", {}), ("Repeat", {1: 0.3}), ("Crushed", {1: 0.4, 2: 0.5}), ("Fast Crush", {1: 0.8, 2: 0.7})])
    P(c, "Rectified Ring", "Full-wave rectification with a ring modulator.",
      {1: S("dist", curve="Rectify Full", drive=8.0, output=-6.0),
       2: S("ring", freq=180.0, mix=0.4)},
      [("Dry", {}), ("Rectify", {1: 0.4}), ("Ring", {1: 0.5, 2: 0.4}), ("Metal", {1: 0.8, 2: 0.7})])
    P(c, "Diode Phaser Grit", "Diode drive into a deep phaser.",
      {1: S("dist", curve="Diode", drive=12.0, output=-4.0),
       2: S("phaser", stages="8", rateSync="1/2", feedback=0.5, mix=0.6)},
      [("Dry", {}), ("Grit", {1: 0.4}), ("Phase", {1: 0.5, 2: 0.5}), ("Deep", {1: 0.8, 2: 0.8})])

    # ================================================================ Experimental
    c = "Experimental"
    P(c, "Robot Voice", "Square ring mod, a vowel filter and a comb - turns anything robotic.",
      {1: S("ring", wave="Pulse", freq=150.0, mix=0.5),
       2: S("vowel", vowelA="O", vowelB="E", reso=0.7),
       3: S("comb", tune="Note", note=50, feedback=0.6, mix=0.4)},
      [("Dry", {}), ("Ring", {1: 0.4}), ("Talk", {1: 0.5, 2: 0.5}), ("Robot", {1: 0.7, 2: 0.7, 3: 0.5})])
    P(c, "Formant Talk", "A vowel filter swept by an LFO over filter wobbles.",
      {1: S("vowel", vowelA="A", vowelB="U", reso=0.75),
       2: S("rfilt", bank="Wobbles", reso=0.4)},
      [("Dry", {}), ("Vowel", {1: 0.5}), ("Talk", {1: 0.6, 2: pat(2)}), ("Chatter", {1: 0.8, 2: pat(13)})],
      lfos={1: Lfo("Sine", "1/2")}, mods=[Mod("lfo1", 1, "morph", 0.4)])
    P(c, "Spectral Glitch", "Spectral band delays fed by glitch slices.",
      {1: S("slice", bank="Glitch Slices", type="Glitch"),
       2: S("spectral", delayMode="Sync", delaySync="1/16", relation="Scale", mix=0.4)},
      [("Dry", {}), ("Glitch", {1: 0.3}), ("Bands", {1: 0.4, 2: 0.5}), ("Spectral Mess", {1: 0.8, 2: 0.8})])
    P(c, "Chord Ring Pad", "A major-chord ring modulator smoothed by chorus and reverb.",
      {1: S("ring", tune="Note", note=60, chord="Major", mix=0.4),
       2: S("chorus", mode="Wide", voices=5, mix=0.5),
       3: S("reverb", mode="Hall", decay=5.0, mix=0.4)},
      [("Dry", {}), ("Chord", {1: 0.4}), ("Wide", {1: 0.5, 2: 0.5}), ("Pad", {1: 0.7, 2: 0.6, 3: 0.6})])
    P(c, "Granular Choir", "Octave grains through a vowel filter into shimmer.",
      {1: S("gran", pitch=12.0, size=120.0, mix=0.6),
       2: S("vowel", vowelA="A", vowelB="O", reso=0.6),
       3: S("reverb", mode="Shimmer", shimmer=0.5, interval="+12", decay=6.0, mix=0.4)},
      [("Dry", {}), ("Grains", {1: 0.4}), ("Choir", {1: 0.6, 2: 0.5}), ("Heaven", {1: 0.8, 2: 0.6, 3: 0.7})])
    P(c, "Pitch Fall Machine", "Loops falling in pitch and echoes that sag.",
      {1: S("looper", pitchStep=-2, pitchRange=24, size=0.4),
       2: S("pdelay", pattern="Tape Fall", mix=0.4)},
      [("Dry", {}), ("Fall", {1: 0.4}), ("Echo", {1: 0.5, 2: 0.5}), ("Machine", {1: 0.9, 2: 0.7})])
    P(c, "Comb Arpeggio", "A comb resonator with major-arpeggio echoes.",
      {1: S("comb", tune="Note", note=60, feedback=0.8, mix=0.4),
       2: S("pdelay", pattern="Major Arp", timeSync="1/16", mix=0.45)},
      [("Dry", {}), ("Comb", {1: 0.4}), ("Arp", {1: 0.5, 2: 0.5}), ("Sparkle", {1: 0.8, 2: 0.8})], key=("C", 1))
    P(c, "Parallel Chaos", "Stutter, grains and ring mod in parallel, all into one reverb; the envelope drives the ring.",
      {1: S("stutterq", mode="Random", rateSlow=R("1/8"), rateFast=R("1/64"), mix=0.6),
       2: S("gran", spray=0.7, size=80.0, mix=0.6),
       3: S("ring", freq=500.0, mix=0.6),
       4: S("reverb", mode="Ambient", decay=5.0, mix=0.35)},
      [("Dry", {}), ("Stutter", {1: 0.4}), ("Grains", {1: 0.4, 2: 0.5}), ("Ring", {1: 0.5, 2: 0.5, 3: 0.4}),
       ("Chaos", {1: 0.9, 2: 0.8, 3: 0.6, 4: 0.6})],
      routing=[[1, 2, 3], [4]], mods=[Mod("env", 3, "freq", 0.4, uni=True)])
