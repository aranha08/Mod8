"""Factory effect presets (round 20): 5 per effect, 125 in all."""

from factory_core import rate as R


def build(f):
    e = f.effect_preset

    # ---- Loop
    e("stutterq", "Quarter To 32nd Build", "The knob climbs from 1/4 repeats to 1/32 - the classic build.",
      rateSlow=R("1/4"), rateFast=R("1/32"), mode="Closest")
    e("stutterq", "Triplet Stutter", "Triplet repeats from 1/4T to 1/16T.",
      rateSet="Triplet", rateSlow=R("1/4T"), rateFast=R("1/16T"))
    e("stutterq", "Auto Sweep 2 Bars", "Each time it starts, the rate sweeps from 1/4 to 1/64 over two bars.",
      sweep="2 bars", rateSlow=R("1/4"), rateFast=R("1/64"))
    e("stutterq", "Gated Pan Stutter", "Short gated repeats bouncing left and right.",
      rateSlow=R("1/8"), rateFast=R("1/32"), gate=0.5, pan=0.8)
    e("stutterq", "Pitch Jitter Glitch", "Random rates with random pitch jumps for glitchy fills.",
      rateSlow=R("1/8"), rateFast=R("1/64"), mode="Random", jitter=12, chance=0.4)

    e("stutterr", "Eighth Repeat", "Plain 1/8 repeats; the knob reaches faster rates.", rate=R("1/8"))
    e("stutterr", "Sixteenth Gate", "Half-length gated 1/16 repeats.", rate=R("1/16"), gate=0.5)
    e("stutterr", "Wide Pan Repeat", "Repeats alternate hard left and right.", rate=R("1/8"), pan=1.0)
    e("stutterr", "Pitched Roll", "Fast rolls with a fifth of random pitch movement.", rate=R("1/32"), jitter=7, chance=1.0)
    e("stutterr", "Dotted Repeat", "Dotted repeats for an off-grid lilt.", rateSet="Dotted", rate=R("1/8."))

    e("looper", "Beat Loop", "Loops the last beat; the knob shortens the loop.", size=0.3)
    e("looper", "Reverse Loop", "The loop plays backwards.", reverse="On", size=0.35)
    e("looper", "Pitch Down Steps", "Each repeat drops two semitones, within an octave.", pitchStep=-2, pitchRange=12)
    e("looper", "Swing Loop", "A swung loop for shuffled repeats.", swing=0.4)
    e("looper", "Alternate Reverse Rise", "Forwards and backwards in turn, rising a semitone each time.",
      reverse="Alternate", pitchStep=1)

    e("tapestop", "Quarter Stop", "A quick tape stop over one beat.", time="1/4")
    e("tapestop", "Bar Stop", "A slow wind-down over a full bar.", time="1 bar", downCurve=0.3)
    e("tapestop", "Spin Up", "Spins up from a standstill over half a bar.", mode="Spin Up", time="1/2")
    e("tapestop", "Scratch Beat", "Vinyl scratches every beat.", mode="Scratch", interval="1/4")
    e("tapestop", "Repeating Brake", "Brakes on every bar for a chopped, falling feel.", time="1/4", interval="1 bar",
      downCurve=0.5)

    e("gran", "Stretch Smear", "Time-stretched smear of the recent audio.", size=120.0, distance=60.0)
    e("gran", "Octave Up Grains", "Bright grains an octave up.", pitch=12.0, size=60.0)
    e("gran", "Reverse Cloud", "Long backwards grains with scattered timing.", direction="Backward", spray=0.5, size=200.0)
    e("gran", "Tiny Grains", "Very short sharp grains - buzzy and digital.", size=15.0, distance=10.0, window="Sharp")
    e("gran", "Ping Pong Freeze", "Long grains read back and forth from one spot.", mode="Position", direction="Ping Pong",
      size=250.0)

    e("tlooper", "Hit Repeat 1/8", "Each hit repeats in 1/8 notes.", hold="1/8")
    e("tlooper", "Hit Roll 1/32", "Each hit turns into a fast roll.", hold="1/32", sensitivity=0.6)
    e("tlooper", "Half Speed Hits", "Hits replay at half speed, an octave down.", speed="1/2", hold="1/4")
    e("tlooper", "Pitched Hits", "Hits replay a fourth lower.", pitch=-5.0, hold="1/8")
    e("tlooper", "Decaying Hits", "1/16 repeats that fade away.", hold="1/16", decay=0.6)

    e("slice", "Bar Shuffle", "Shuffles the last bar's slices.", type="Shuffle")
    e("slice", "Beat Reverse", "Reverses slices of single beats.", type="Reverse", length="1 beat")
    e("slice", "Repeat Rolls", "Repeated slices with rising rolls on Fill A.", type="Repeat", fillA=0.6, fillAType="Up")
    e("slice", "Glitch Fills", "Glitch orders with repeat and ping-pong fills.", type="Glitch", fillA=0.4, fillB=0.3,
      fillBType="Pong")
    e("slice", "Breakbeat Bank", "The Breakbeat Slices bank: swaps, reversals and repeats for breaks.",
      bank="Breakbeat Slices", type="Shuffle")

    # ---- Filter
    e("filter", "LP Sweep Down", "The knob closes a 24 dB low-pass.", type="LP 24", reso=0.3)
    e("filter", "HP Rise", "The knob raises a 24 dB high-pass - thin out before a drop.", type="HP 24", cutoff=20.0,
      reso=0.25, macro={"cutoff": 0.8})
    e("filter", "Ladder Acid", "Squelchy ladder filter with drive.", type="Ladder 24", reso=0.7, drive=6.0)
    e("filter", "Telephone Band", "A narrow band with drive; the knob adds resonance.", type="BP 12", cutoff=1200.0,
      reso=0.1, drive=12.0, macro={"cutoff": 0.0, "reso": 0.3})
    e("filter", "Warm Low-pass", "Gentle 12 dB low-pass with a little drive.", type="LP 12", drive=9.0, reso=0.2)

    e("comb", "Metallic A", "A comb tuned to A3 - metallic ring.", tune="Note", note=57, feedback=0.78)
    e("comb", "Negative Hollow", "Negative feedback for a hollow, odd-harmonic tone.", freq=300.0, feedback=-0.8)
    e("comb", "Resonant Sub", "Deep comb at C2 with damped highs.", tune="Note", note=36, feedback=0.9, damping=0.6)
    e("comb", "Wide Shimmer Comb", "Two slightly detuned combs spread across the stereo field.", tune="Note", note=69,
      spread=20.0, feedback=0.75)
    e("comb", "Driven Comb", "Saturated comb at C3.", tune="Note", note=48, drive=12.0, feedback=0.8)

    e("vowel", "A To I", "The knob moves from 'ah' to 'ee'.", vowelA="A", vowelB="I")
    e("vowel", "O To E", "From 'oh' to 'eh'.", vowelA="O", vowelB="E")
    e("vowel", "Deep U To A", "Lowered formants, 'oo' to 'ah'.", vowelA="U", vowelB="A", shift=-5.0)
    e("vowel", "Bright E To I", "Raised, resonant 'eh' to 'ee'.", vowelA="E", vowelB="I", shift=5.0, reso=0.8)
    e("vowel", "Talking Wah", "A resonant 'oh' to 'ah' wah.", vowelA="O", vowelB="A", reso=0.75)

    e("fpattern", "Kick Drop Bar", "The filter drops on the kick, every bar.", pattern="Kick Drop", length="1 bar")
    e("fpattern", "Build Up 4 Bars", "A four-bar filter build, once.", pattern="Build Up", length="4 bars",
      speedMode="Once")
    e("fpattern", "Synced Wobble", "Low-pass wobble locked to the tempo.", pattern="LP Wobble", speedMode="Synced",
      reso=0.5)
    e("fpattern", "HP Rise 2 Bars", "A rising high-pass over two bars.", pattern="HP Rise", length="2 bars")
    e("fpattern", "Random Steps", "Random filter steps with resonance.", pattern="Random Steps", reso=0.5)

    e("spectral", "Harmonic Bank 110", "Harmonic band delays on A2.", )
    e("spectral", "Third Octave Wash", "Third-octave bands with long feedback.", relation="Third Octave", feedback=0.7)
    e("spectral", "Scale Delay 1/8", "Bands in the song's scale, echoing in 1/8 notes.", delayMode="Sync",
      delaySync="1/8", relation="Scale")
    e("spectral", "Free Shimmer", "Free-time bands spread wide.", delayMode="Free", delayMs=300.0, freq=220.0, pan="Spread")
    e("spectral", "Low Drone", "Low, resonant drone bands.", freq=55.0, reso=0.8, feedback=0.85)

    # ---- Delay / transform
    e("tonal", "Major Third Echo", "Root on the left, major third on the right.")
    e("tonal", "Wide Fifths", "A fifth up left, a fifth down right.", unit="Fifths", noteL=1, noteR=-1)
    e("tonal", "Octave Drone", "Octave-tuned, long-ringing resonator.", unit="Octaves", noteL=1, noteR=0, feedback=0.88)
    e("tonal", "Scale Steps", "Resonators on scale degrees 3 and 5.", unit="Scale Steps", noteL=2, noteR=4)
    e("tonal", "Dark Resonator", "Lower octave, darker tone.", octave=2, damping=0.7)

    e("ring", "Bell 440", "Classic ring modulation at 440 Hz - bell-like.")
    e("ring", "Slow AM Tremolo", "Amplitude modulation at 20 Hz for a fast tremolo.", shape=1.0, freq=20.0)
    e("ring", "Follow Fifth", "Follows the input's pitch a fifth up.", tune="Follow Input", interval=7)
    e("ring", "Square Robot", "Pulse-wave ring mod at 200 Hz - robotic.", wave="Pulse", freq=200.0)
    e("ring", "Major Chord Ring", "Ring mod with a C major chord.", tune="Note", note=60, chord="Major")

    e("pdelay", "Ping Pong 1/8", "1/8 echoes bouncing left and right.", pattern="Ping Pong", timeSync="1/8")
    e("pdelay", "Rising Fifths", "Echoes stepping up in fifths.", pattern="Fifths", amount=0.6)
    e("pdelay", "Tape Fall", "Echoes that sag in pitch like slowing tape.", pattern="Tape Fall")
    e("pdelay", "Major Arp Echo", "1/16 echoes arpeggiating a major chord.", pattern="Major Arp", timeSync="1/16")
    e("pdelay", "Scatter", "Scattered echoes with a longer decay.", pattern="Scatter", decay=0.7)

    e("dub", "Dub Throw 1/4.", "Dotted-quarter dub echo.", timeL="1/4.", timeR="1/4.", feedback=0.6)
    e("dub", "Ping Pong 1/8", "Ping-pong 1/8 echoes.", timeL="1/8", timeR="1/8", pingpong="On")
    e("dub", "Pitch Down Dub", "Each echo a fourth lower, filter following.", pitch=-5.0, follow="With Pitch")
    e("dub", "First 16th Throw", "Catches the first 1/16 of every beat and echoes it.", gate="1/16 ---", feedback=0.55)
    e("dub", "Dark Tape Echo", "Low-passed dotted-1/8 echoes.", timeL="1/8.", timeR="1/8.", filter="Low-pass",
      cutoff=1500.0, feedback=0.7)

    e("rdelay", "Reverse 1/4", "Each beat played backwards.", timeL="1/4", timeR="1/4")
    e("rdelay", "Reverse Bar", "Whole bars backwards - huge swells.", timeL="1 bar", timeR="1 bar")
    e("rdelay", "Wide Reverse", "Different reverse lengths left and right.", link="Off", timeL="1/4", timeR="1/4.")
    e("rdelay", "Soft Reverse Echo", "Gently faded reverse echoes.", fade=0.3, feedback=0.5)
    e("rdelay", "Fast Reverse 1/16", "Tiny reversed fragments.", timeL="1/16", timeR="1/16")

    # ---- Drive
    e("dist", "Tube Warmth", "Gentle tube saturation.", curve="Tube", drive=9.0)
    e("dist", "Tape Saturation", "Tape-style saturation.", curve="Tape", drive=12.0)
    e("dist", "Foldback Grit", "Wavefolding for gritty harmonics.", curve="Foldback", drive=18.0, output=-6.0)
    e("dist", "Bitcrush", "Bit reduction.", curve="Bit", drive=20.0, output=-3.0)
    e("dist", "Fuzz Low-pass", "Fuzz tamed by a low-pass.", curve="Fuzz", filter="Low-pass", cutoff=3000.0, output=-6.0)

    # ---- Modulation
    e("flanger", "Jet 1 Bar", "Jet sweep once per bar.", rateSync="1 bar", feedback=0.7)
    e("flanger", "Through-Zero", "Tape-style through-zero flange over two bars.", mode="Through-Zero", rateSync="2 bars")
    e("flanger", "Fast Metallic", "Fast, metallic 1/16 flange.", rateSync="1/16", feedback=0.85, delay=1.0)
    e("flanger", "Slow Free Flange", "Slow free-running sweep.", rateMode="Free", rateHz=0.1)
    e("flanger", "Negative Flange", "Hollow negative-feedback flange.", feedback=-0.7)

    e("phaser", "Classic 4 Stage", "A classic four-stage phaser.")
    e("phaser", "Deep 12 Stage", "Deep twelve-stage phasing.", stages="12", feedback=0.6)
    e("phaser", "Fast Sync 1/8", "Phaser sweeping every 1/8.", rateSync="1/8")
    e("phaser", "Slow Sweep", "A slow four-bar sweep.", rateSync="4 bars", depth=0.9)
    e("phaser", "Random Phaser", "Random steps every 1/16.", wave="Random", rateSync="1/16")

    e("chorus", "Classic Chorus", "Two-voice chorus.")
    e("chorus", "Wide Ensemble", "Six wide voices.", mode="Wide", voices=6)
    e("chorus", "Slow Detune", "Slow, deep detune.", rateHz=0.2, depth=0.6)
    e("chorus", "Fast Vibrato Chorus", "Short delay, fast and deep - almost vibrato.", delay=5.0, depth=0.8, rateHz=5.0)
    e("chorus", "Synced Chorus 1/4", "Chorus moving every beat.", rateMode="Sync", rateSync="1/4")

    # ---- Reverb
    e("reverb", "Small Room", "A short, natural room.", mode="Room", size=0.3, decay=0.8)
    e("reverb", "Big Hall", "A large hall with a long tail.", mode="Hall", size=0.8, decay=4.0)
    e("reverb", "Bright Plate", "A bright plate.", mode="Plate", decay=2.0)
    e("reverb", "Ambient Wash", "A long ambient wash.", mode="Ambient", decay=8.0)
    e("reverb", "Shimmer Octave", "Shimmer an octave up.", mode="Shimmer", shimmer=0.6, interval="+12", decay=6.0)

    # ---- Rhythm
    e("rvol", "Factory Gates", "The built-in volume patterns.")
    e("rvol", "Techno Gates", "Euclidean and classic chops.", bank="Techno Gates")
    e("rvol", "Trap Hats", "Hat gates with rolls, in 1/32 steps.", bank="Trap Hats", step="1/32")
    e("rvol", "Half-time Gates", "Two-bar half-time gates.", bank="Half-time Gates")
    e("rvol", "Swung Smooth Gates", "Factory gates, swung, with soft edges.", swing=0.5, smooth="Smooth")

    e("rfilt", "Factory Filters", "The built-in filter patterns.")
    e("rfilt", "Techno Filters", "Saws, squares and acid steps.", bank="Techno Filters")
    e("rfilt", "Wobbles", "Synced wobbles with resonance.", bank="Wobbles", reso=0.5)
    e("rfilt", "Filter Builds", "Rises over 1-4 bars; changes land on the bar.", bank="Filter Builds", switch="Next Bar")
    e("rfilt", "Resonant Steps", "Factory patterns with more resonance and a higher high-pass.", reso=0.6, hpMax=2000.0)

    e("rtime", "Factory Repeats", "The built-in repeat patterns.")
    e("rtime", "Breakbeat Repeats", "Beat and 1/16 repeats for breaks.", bank="Breakbeat Repeats")
    e("rtime", "Trap Rolls", "1/32 rolls and ratchets.", bank="Trap Rolls", step="1/32")
    e("rtime", "Tape Echoes", "Look-backs that sound like echoes.", bank="Tape Echoes")
    e("rtime", "Smooth Swung Repeats", "Factory repeats, swung, with smooth edges.", smooth="Smooth", swing=0.3)
