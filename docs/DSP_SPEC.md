# Multi-FX Plugin: DSP Design Spec (working draft)

Status: DSP complete for v1 (25 effects, 79 tests). Plugin layer done (10 tests). GUI first pass written (JUCE, OpenGL): all five pages + LFO strip render; screenshots in docs/gui-screenshots/. Pattern editors (Rhythm / Slice) not built yet.

## 1. Decisions so far

| Topic | Decision |
|---|---|
| Framework | JUCE (C++) |
| Format / OS | VST3, macOS + Windows |
| Top level | Turnado-style: slots with one main knob each, effects can be swapped between slots |
| Multiband | **Not in v1** |
| Effects | Everything from the three references (merged list in section 2), our own algorithms and names |
| Chain | Serial and parallel, following Turnado's structure |
| History buffer | Always recording, length 1/2/4/8 bars, synced to host tempo |
| Buffer features | Pitch/speed changes, reverse, slice envelopes (anti-click) |
| Modulation | 8 LFOs, all waveforms + S&H, editable shapes, drag-and-drop onto parameters, sync + free (Hz). Details later |
| Slots | 8 slots, 8 main knobs |
| Main knob | Macro: can be mapped to any parameter of the effect in its slot, each with +/- amount and a transformation curve |
| Activation threshold | Per effect (only some effects use it) |
| Morph knob | One global fader stepping through stored snapshots of the 8 main knobs (like Turnado's Dictator) |
| Routing | Modular routing on its own page; default = Turnado serial order |
| Slot dry/wet | Simple per-slot mix (one law) |
| History buffer | ONE global shared buffer recording the plugin input |
| Host stop | Clear buffer, but let effects play out their tails. **Revisit after a DAW production check** |
| Not enough audio in buffer | Pass the dry signal |
| Latency modes | Global switch. Live = 0 latency, min-phase, simple pitch, no oversampling. Quality = fixed reported latency, better pitch, optional oversampling |
| Rhythm effect | A loadable effect type (not a separate engine). Time / volume / filter sequence types, 36 patterns each. Macro knob selects patterns, in an order the user can rearrange. No MIDI-note triggering |
| Key Sync | Per slot, quantised start (very important for some effects) |
| Triggering | Knobs + MIDI CC + host automation / Bitwig modulators. **No MIDI-note gestures** |
| Audio quality | High-resolution standard |
| Process | Compile checks + offline DSP tests allowed once requirements are gathered. No GitHub builds or renders without permission |
| Name | **Mod8**. GitHub builds (later, only with permission) get a version in the name: Mod8 v2, Mod8 v2.1 ... |
| Precision | 32-bit float audio, 64-bit where it matters (filter state, phase accumulators, buffer positions) |
| Sample rates | 44.1 / 48 kHz are the targets. Engine stays sample-rate independent (no 352.8/384 kHz) |
| Interpolation | Windowed-sinc for all fractional buffer reads (both modes; history reads are in the past so cost no latency) |
| Smoothing | All parameters smoothed; effect swaps crossfade, never click |
| Macro | Can target ALL parameters of the slot's effect. Curves: my call (see section 5) |
| Slot off | Bypassed (zero CPU) when knob is exactly 0 |
| Knob to 0 | Switchable per slot: cut immediately, or let tails ring out |
| Morph | 16 snapshots of the 8 knob positions only. Glide (default) or jump, set in Morph settings. Round 19: the fader spans stored snapshots only; Jump can wait for the beat grid (section 26) |
| Key Sync values | Off, 1/32, 1/16, 1/8, 1/4, 1/2, 1 bar, 2 bars + triplet + dotted. Applies to start AND stop |
| Buffer length | Global: 1 / 2 / 4 / 8 bars (8 = max). Captures are copied (frozen) slices |
| Presets | Per-effect presets, global presets, rhythm patterns (36) saved as their own banks |
| Random | Per-slot random and global random |
| Undo/redo | Yes (undo/redo buttons) |
| Pages | Main page = Turnado-like knobs. Rhythm page = MRhythmizer-like with all options. More pages TBD |
| Control | MIDI CC/notes, Bitwig modulators, host automation |
| Host stop | Plugin stops when the host transport stops |
| Latency | Small latency by default, plus a zero-latency mode for live use |
| Output | Global dry/wet, output limiter, dry kept phase-aligned with wet |

## 2. Combined effect list (deduplicated)

Source key: SE = Stutter Edit 2, TU = Turnado, MR = MRhythmizerMB.

### Buffer / loop / time
1. Stutter (SE stutter engine: rate range, quantize modes, gate width/tail, jitter, buffer position, L/R pan alternation)
2. Looper: size, swing, retrigger, amp (TU)
3. Pitch Looper: pitch patterns, glide, decay/skip options (TU)
4. Pan Looper: pan + pitch per repeat (TU)
5. Transient Looper: auto-triggers on transients, freeze/reverb modes (TU "Reactor")
6. Slice Arranger: pattern re-ordering + rolls/fills (TU)
7. Time Sequencer: plays audio from N beats in the past per step (MR time sequences)
8. Freeze (SE)
9. Granulizer: stretch/position, grain size, distance, direction, pitch (TU)
10. Tape Stop / Vinyl: stop, scratch, slope curves (SE + TU)
11. Gate / Stutter-envelope: size, decay, shape morph, pan (TU Stutter) + MR volume sequences

### Delays
12. Pattern Delay: 8 taps with pitch patterns (TU)
13. Reverse Delay (TU)
14. Pitch/Dub Delay: input-gating patterns, pitch + filter in feedback (TU), plus SE delay (bandpass, audio-rate times)
15. Tonal Delay: tuned short delays, scales, hold (TU "Tonalizer")
16. Comb (SE)

### Modulation
17. Flanger (SE + TU)
18. Phaser (SE + TU)
19. Chorus (SE)

### Reverb
20. Reverb (SE + TU)
21. Freeze Reverb (TU)

### Filters
22. Multimode Filter: LP/HP/BP/Comb, per-channel resonance (SE + TU)
23. Filter Pattern: preset filter sweeps (TU)
24. Vowel Filter (TU)
25. Spectral Filter Bank: 32 delay+filter bands (TU "Spectralizer")
26. Sequenced Filter: band-pass driven by a step sequence (MR filter sequences)

### Amp / distortion / lo-fi
27. Distortion: 1-2 bands, many curve types, tone, DC/asymmetry (SE)
28. Amp Sim: 3-band drive + limiter (TU)
29. Lo-Fi / Levelizer: volume, pan, bit crush (normal/hi/low), sample-rate reduction (hard/dynamic/absurd) (SE + TU)

### Transformation
30. Ring Mod: chord modes, waveforms (TU)
31. Vocoder-synth: chord, arp, note (TU "Vocodizer")

### Output
- Limiter: threshold, output gain, can be modulated (SE)

## 3. Ideas taken from the references (not yet decided)

- TU per-slot: effect type, up to 5 parameters, per-parameter Amount (+/-) with transformation curves, dry/wet with 5 law modes (Equal, X-Fade, Dry, Wet, Wet Only), gain, Key Sync (quantised start).
- TU Settings: activation threshold, dynamic signal flow (last activated effect goes first), reset knobs on host stop, effect off at knob full.
- TU Dictator: one fader that steps through snapshots of all 8 knobs.
- SE gestures: curves over a set length, release modes (On Grid, Full, Latch, Instant, Stick), palindrome.
- MR crossovers: analog (zero latency, 6–120 dB/oct), linear-phase, level, panorama, mid/side, parallel, spectral, transient, serial.
- MR rhythm page: per band, time/volume/filter sequences, 36 sequences per type selected by MIDI note, sequence length in quarter notes, shuffle, speed, scratch, attack/release smoothing, click protection, trigger modes (immediate, next bar, single shot), note-off returns to sequence 1.

## 5. Engine architecture (my calls, open to change)

- **Pure C++ DSP library** (`dsp/`) with no JUCE dependency, so every module compiles and is tested offline. The JUCE plugin (`plugin/`) is a thin wrapper added later.
- **Latency:** Live mode = 0 samples total. Quality mode = a fixed per-slot latency budget (every slot, even bypassed, delays by exactly that amount; effects that need less are padded) + limiter lookahead. The total is constant, reported to the host, and the global dry path is delayed by the same amount, so dry/wet is always phase-aligned.
- **Effect swaps:** effects are created and prepared off the audio thread, handed over through a lock-free queue, crossfaded in, and the old instance is handed back for deletion off the audio thread. No allocation in the audio thread.
- **Macro curves:** Linear, Exponential, Logarithmic, S-Curve, Steps (2-16), Delayed start, Early finish, Custom (drawn points).
- **Routing:** an order of slots + per-slot "parallel with previous" grouping. Default = serial 1..8 (Turnado). The modular routing page builds on this.

## 6. Core engine: what exists (dsp/)

| Module | File | Notes |
|---|---|---|
| History buffer | core/HistoryBuffer | One global buffer, sized for 8 bars of 6/4 at 40 BPM. O(1) clear; old audio stays physically readable for tails |
| Captured slice | core/CapturedSlice | Frozen copy of a buffer region, copied in chunks (no CPU spike), usable instantly |
| Windowed sinc | core/SincInterpolator | Kaiser, 32 taps (Quality) / 16 (Live), 3 anti-alias bands for pitch-up. Measured: -89 dB (Quality), -75 dB (Live) |
| Parameters | core/Parameters | Normalised 0..1 domain, skew, discrete steps |
| Macro curves | core/TransformCurve | Linear, Exp, Log, S, Steps 2-16, Delayed start, Early finish, Custom 16 points |
| Key Sync | core/KeySync, core/NoteValue | 1/32 .. 2 bars, straight/triplet/dotted, start AND stop |
| Effect API | core/Effect | Wet-only process(), latency, tail, silence window, activation threshold flag, history flag |
| Slot | engine/Slot | Bypass at exactly 0, threshold, Key Sync, Cut/RingOut, 20 ms swap crossfade, 5 ms on/off fades, 20 ms param smoothing, latency padding |
| Morph | engine/Morph | 16 snapshots, glide/jump, "last moved wins" between knob and Morph |
| Auto gain (AGC) | engine/AutoGain | End of chain, before the limiter. K-weighted (LUFS-style) input vs output loudness, 400 ms response, amount 0-100%, max boost +12 / cut -24 dB, frozen when input is silent. Zero latency |
| Limiter | engine/Limiter | Lookahead brickwall (Quality 1.5 ms), zero-latency in Live. Never exceeds threshold (tested) |
| Engine | engine/Engine | Routing (order + parallel groups), host stop, global dry/wet, output gain, limiter. Latency: Live 0, Quality 328 samples @48k (6.8 ms) |

### Calls I made that you may want to change
1. **Slot dry/wet law:** linear (no level bump on correlated signals like filters and stutters).
2. **Parallel groups:** output = input + sum of each slot's change, so bypassed slots add nothing and dry is never doubled.
3. **Buffer clear:** on host stop AND on host start (fresh recording each playback). Part of your DAW production check.
4. **Host stop:** effects are forced off with ring-out, so delays/reverbs finish.
5. **Morph range:** spans the stored snapshots only (round 19; was a 2-16 count).
6. **Quality latency:** routing never changes the reported latency (chain always padded to 8 serial slots).

## 7. First effect group (round 4 answers)

| # | Effect | Decisions |
|---|---|---|
| 1 | Stutter Q | Stutter Edit-style: rate low/high range + quantize modes (Free, Closest, Walk, Skip, Stagger, Random), gate width/tail, L/R pan alternation, pitch jitter |
| 2 | Stutter R | One rate knob with tempo-synced steps, + gate, pan alternation, pitch jitter |
| 3 | Looper | Size, swing, retrigger, amp, + reverse and per-repeat pitch |
| 4 | Tape Stop | Slow down to stop only (scratch / spin-up later) |
| 5 | Filter | LP/HP/BP, 12 and 24 dB, drive stage, ladder character |
| 6 | Delay | Separate delay effects (Pattern / Reverse / Pitch-Dub are separate, later) |
| 7 | Reverb | Algorithmic, decay up to 20 s |
| 8 | Comb | Comb filter with drive knob, positive and negative feedback (replaces Lo-Fi) |
| 9 | Rhythm Sequencer | Time / volume / filter sequences, 36 patterns each, steps 4 / 8 / 16 / 32 / free, time sequences look back up to 8 beats |

## 8. Round 5 answers

- Auto gain: **off by default**; +12/-24 dB, 400 ms for now.
- Stutter Q range 1/128 .. 1 bar. Stutter R: 1 bar .. 1/64 incl. triplet + dotted.
- Pitch jitter snaps to semitones. Looper pitch = fixed step per repeat.
- Tape stop time tempo-synced (curve later).
- Filter: no self-oscillation; Ladder 24 is its own type.
- Delays in order: Pattern, then Pitch/Dub, then Reverse.
- Reverb: multi-mode incl. shimmer; pre-delay, damping, width, low cut. Decay up to 20 s.
- Comb: Hz and Note tuning; one bipolar feedback knob.

## 9. Effects implemented (dsp/src/effects)

| Effect | Parameters | Notes |
|---|---|---|
| Stutter R | Rate Set, Rate, Gate, Tail, Pan Alternate, Pitch Jitter (st), Jitter Chance, Retrigger | Captures at switch-on (first repeat = live input). Macro: Rate +50% |
| Stutter Q | Rate Set, Rate Slow, Rate Fast, Position, Auto Sweep, Quantize, Step, Mode (Free/Closest/Walk/Skip/Stagger/Random), + the 6 common | Rate changes land exactly on Step grid lines. Macro: Position +100% |
| Looper | Rate Set, Size (1 bar..1/128), Swing, Reverse (Off/On/Alternate), Pitch Step, Pitch Range, Amp, Retrigger, Trigger | Trigger re-samples on an upward crossing of 50% (for LFOs). Macro: Size +50% |
| Tape Stop | Stop Time (1/8 .. 4 bars) | Linear speed ramp to 0, sinc reads, fades out below 3% speed |
| Filter | Type (LP/HP/BP 12/24, Ladder 24), Cutoff (log), Resonance, Drive | TPT state-variable + ZDF ladder. Drive 2x oversampled in Quality (15 samples, phase-exact). Macro: Cutoff -85%, Reso +30% |
| Comb | Tune (Hz/Note), Frequency, Note, Fine, Feedback (+/-), Drive, Damping, Stereo Spread | Drive and damping inside the loop; stable at 99% feedback + 24 dB drive |

Shared: SliceRepeater (per-repeat length/pitch/direction/pan/gate, 1 ms de-click crossfades, loop-point crossfade for pitched repeats), 2x linear-phase oversampler, rate tables (straight/triplet/dotted sets).

Calls I made: Stutter **Retrigger** (Off, 1/4, 1/2, 1 bar, 2 bars) as suggested; every effect suggests a default macro mapping the user can change; comb drive is not oversampled (it sits inside the feedback loop).

## 10. Round 6 answers and second effect batch

| Effect | Parameters | Notes |
|---|---|---|
| Pattern Delay | Time Mode (Sync/Free), Time (1/2..1/32), Time ms (10-1000), Pattern (16), Pitch Amount, Decay, Taps (All / Every 2nd / Every 3rd), Feedback | 8 taps; time, pitch, pan, level per tap from the pattern. Pitched taps use a 2-head pitch shifter reading the delay line with windowed sinc. Macro: Amount +40%, Feedback +30% |
| Reverb | Mode (Room, Chamber, Hall, Plate, Ambient, Shimmer), Size, Decay (0.1-20 s), Pre-Delay, Damping, Low Cut, High Cut, Width, Modulation, Shimmer, Shimmer Interval (-12/+5/+7/+12/+19/+24), Freeze | 8-line FDN, modulated, damping in the loop. Shimmer knob works in every mode; the Shimmer mode is a bright, long space tuned for it. Freeze holds the tank and ignores input. Macro: Decay +25%, Size +20% |
| Rhythm Volume | Pattern, Step Size, Switch (Next Step / Next Bar), Transitions (Hard/Smooth), Swing, Depth | 36 factory patterns |
| Rhythm Filter | + Depth, High-pass Max, Low-pass Min, Resonance | MRhythmizer-style: 0 = HP at max / LP at min, 1 = open |
| Rhythm Time | (common only) | Value per step = look-back in steps, up to 8 beats. Step with look-back 0 passes the slot input; unrecorded audio passes dry |

16 delay patterns: Straight, Ping Pong, Rising, Falling, Octave Bounce, Octave Drop, Fifths, Major Arp, Minor Arp, Dotted, Triplet, Swing, Accelerate, Slow Down, Scatter, Tape Fall.

Rhythm pattern order: the order list may repeat patterns and may be 1-36 entries long; the main knob spreads evenly over it (confirmed).

## 11. Round 7 answers

- **Shimmer is its own mode**: Shimmer and Shimmer Interval only act when Mode = Shimmer.
- **Buffer source is an option** on Stutter R, Stutter Q, Looper, Tape Stop and Rhythm Time: `Source` = **Plugin In** (global shared buffer, default) or **Chain** (records the slot's own input, so upstream effects are heard). Chain mode uses a small per-effect buffer allocated in prepare(); it only holds audio from while the effect is switched on (Rhythm Time look-backs before that pass dry).

## 12. Modulation (round 8)

- **8 LFOs**: Sine, Triangle, Saw Up, Saw Down, Square, Sample & Hold, Smooth Random, Custom (up to 32 drawn points). No step sequencer yet.
- Rate: synced (8 bars .. 1/32 incl. dotted/triplet) or free (0.01-40 Hz). Phase offset, Amount, Smooth (output slew 0-100 ms).
- Trigger (all switchable): **Free**, **Song** (phase locked to song position), **Retrigger** (restarts when a chosen slot switches on). **One-shot** option (one cycle, then hold).
- **Envelope follower** (1): attack, release, gain, amount; follows the plugin input.
- **Matrix** (up to 128 assignments): source -> slot parameter (any slot), main knob, Morph, LFO rate (+-4 octaves), LFO amount. Depth -1..1, unipolar or bipolar. LFO -> LFO takes effect one control tick later (0.7 ms) so loops are impossible.
- Modulation is evaluated every 32 samples and added **after** parameter smoothing, so fast LFOs keep their full depth.
- A modulated main knob can switch a slot on/off (knob at 0 + LFO = rhythmic on/off). Modulating Morph never takes over a knob the user moved last.

## 13. Delays (round 8)

| Effect | Parameters | Notes |
|---|---|---|
| Pitch Dub Delay | Time Mode, Time L/R (1 bar .. 1/32), Link, Time L/R ms (10-2000), Feedback (0-100%, soft-saturated), Input Gate (Always; 1/4, 1/8, 1/16 x once / 1-on-3-off / alternate), Pitch (+-12 st), Filter (Off/LP/HP/BP), Filter Follow (Fixed / With Pitch / Inverse), Cutoff, Resonance, Ping Pong | Pitch and filter in the echo path, so repeats keep climbing/falling. Macro: Feedback +30% |
| Reverse Delay | Time Mode, Time L/R, Link, Time L/R ms (20-2000), Fade, Feedback | Each chunk is played backwards while the next records; time changes land on chunk boundaries. Macro: Feedback +30% |

## 15. Modulation effects (round 9)

Each has its own LFO: Rate Mode (Sync = song-locked while playing / Free Hz), Rate (8 bars .. 1/32), Rate Hz (0.01-20), Wave (Sine, Triangle, Saw Up, Saw Down, Random), plus Stereo Phase where relevant.

| Effect | Parameters | Notes |
|---|---|---|
| Flanger | Mode (Normal / Through-Zero), Delay (0.5-20 ms), Depth, LFO, Stereo Phase, Feedback (+-95%, negative = inverted), Tone (LP <- 0 -> HP in the loop) | Output = input + swept delay. Through-zero sweeps around a 3 ms internal reference, so in that mode the flanged sound sits 3 ms behind the dry signal. Macro: Feedback +40% |
| Phaser | Stages (2/4/6/8/12), Center (100-8000 Hz), Depth (+-2.5 oct), LFO, Stereo Phase, Feedback (+-95%) | First-order all-pass chain; notch measured -55 dB. Macro: Feedback +40% |
| Chorus | Mode (Classic 2 voices / Wide), Voices (3-6, Wide), Delay (5-40 ms), Depth, LFO, Stereo Spread, Feedback | Wide: spread phases, +-7% rate detune, +-15% delay offsets, voices panned across the field. Output = half dry + half voices (about -3 dB on noise). Macro: Depth +40% |

## 16. Distortion (round 10)

| Effect | Parameters | Notes |
|---|---|---|
| Distortion | Curve (Soft Clip, Hard Clip, Tube, Tape, Diode, Foldback, Sine Fold, Rectify Half, Rectify Full, Bit, Asymmetric, Fuzz), Drive (0-48 dB), Bias, Post Filter (Off/LP/HP/BP), Cutoff, Resonance, Output | Single band for now (**ask again later about 2 bands**). Bias adds even harmonics; a 10 Hz DC blocker removes the offset. Level compensated by 1/sqrt(drive). 2x oversampled in Quality: aliasing measured -24 dB (Live) vs -56 dB (Quality). Macro: Drive +50% |

**Dropped (round 10):** Amp Sim and Lo-Fi / Levelizer are not to be programmed.

## 17. Loop / DJ batch (round 11)

| Effect | Parameters | Notes |
|---|---|---|
| Tape Stop / Vinyl | Time (1/8 .. 4 bars), Source, Mode (Stop / Spin Up / Scratch), Interval (Once, 1/4, 1/2, 1 bar, 2 bars), Down Curve, Up Curve | One effect (round 11). Spin Up hands back to the live input when up to speed. Scratch swings around the switch-on point (strokes start 35% of a stroke behind it). Interval repeats the gesture on the grid, resyncing to "now" |
| Granulizer | Mode (Stretch / Position), Amount, Grain Size (10-500 ms), Distance (5-500 ms), Direction (Fwd / Back / Ping Pong), Pitch (+-24 st), Spray, Window (Smooth / Triangle / Wide / Sharp), Source | Up to 16 grains, windowed-sinc reads, overlap-normalised (neutral settings reproduce the input exactly, 10 samples late). Spray = random position (up to 250 ms back) + pitch (+-3 st) per grain. Position scrubs up to 1 bar back. Macro: Amount +80% |
| Transient Looper | Sensitivity, Hold (1/2 .. 1/32), Speed (1/1, 1/2, 1/4, 1/8 of the slice), Pitch (+-12 st), Decay, Source | Passes the input until a hit, then loops from the hit until the next one (at least one Hold later). Freeze mode only (Turnado's Reverb mode not built). Macro: Sensitivity +50% |
| Slice Arranger | Type (Shuffle / Reverse / Repeat / Glitch), Pattern (16 per type), Length (1 beat / 2 beats / 1 bar), Slices (8/16), Fill A + type, Fill B + type (Repeat, Up, Down, Hard, Pong, Soft), Decay, Source | Plays the previous region's slices rearranged; pattern changes on region boundaries. 4 x 16 factory patterns, editable bank (lock-free swap), expandable later. Macro: Pattern +100% |

**Dropped (round 11):** Pitch Looper (Looper is enough), Pan Looper.

## 18. Tonal batch (round 12)

**Global song key**: `EngineSettings::keyRoot` (C..B) + `keyScale` (Chromatic, Major, Minor, Dorian, Phrygian, Lydian, Mixolydian, Harmonic Minor, Pentatonic Major/Minor, Blues); travels to every effect with the transport.

| Effect | Parameters | Notes |
|---|---|---|
| Tonal Delay | Note L, Note R (-24..+24), Interval (Semitones / Scale Steps / Fifths / Octaves), Octave (1-5), Feedback, Damping, Hold | Notes count from the global key root. Hold freezes the tone (no loss, input muted). Macro: Feedback +12% |
| Ring Mod | Wave (Sine/Triangle/Pulse/Saw, band-limited), Tune (Hz / Note / Follow Input), Frequency, Note, Follow Interval (+-24 st), Fine, Chord (Single, Major, Minor, Fifth, Octaves, Sus4, Diminished), Ring > AM | Follow uses a YIN pitch tracker (220 Hz tracked as 220.01). Macro: Frequency +30% |
| Vowel Filter | Vowel A, Vowel B (A/E/I/O/U), Morph, Resonance, Shift (+-12 st) | Vowels only (round 12). 3 formants each. Macro: Morph +100% |
| Filter Pattern | Pattern (16), Length (1/2 .. 4 bars), Sweep Speed, Speed Mode (Once / Repeat / Ping Pong / Synced), Sweep Range, Resonance | Patterns: LP Open/Close, HP Rise/Fall, BP Up/Down, LP Wobble, LP Steps, LP to HP, HP to LP, BP Bounce, Rise & Fall, Fall & Rise, Random Steps, Kick Drop, Build Up. Filter type changes crossfade over 10 ms. Macro: Range +30% |
| Spectral Bank | Delay Mode (Tonal / Sync / Free), Delay Time (1/4..1/32), Delay ms, Frequency, Relation (Harmonic / Third Octave / Scale), Resonance, Bands (4-32), Pan (Off / Alternate / Spread), Feedback | As Turnado describes; Tonal = each band a resonator at its own frequency; Sync/Free = band delays spread 1/N..1x. Macro: Resonance +40%. **Detail review later** |

**Dropped (round 12):** Vocoder-synth.

## 20. Plugin layer (round 13)

**Identity:** company AATM, manufacturer code `Aatm`, plugin code `Mod8`, VST3, JUCE 8.0.15 (cloned to `external/JUCE`, not committed). **Licence:** JUCE's free licence is AGPLv3, so Mod8's source must be released under AGPLv3 (or compatible).

**Build (local compile checks only):**
```
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git external/JUCE
cmake -S . -B build-plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DMOD8_BUILD_PLUGIN=ON
cmake --build build-plugin
```

| Area | Decision / behaviour |
|---|---|
| Host parameters | Option B: every parameter of every effect for every slot, named like "S3 Filter Cutoff" (IDs like `s3_filter_cutoff`), grouped per slot and effect. 1,742 total (211 per slot x 8 + 54 globals). Values are kept per effect type, so switching effects and back restores them |
| Automatable globals | Knobs 1-8, Morph, slot mix and bypass, global mix, output gain, auto-gain amount, limiter on/off and threshold, LFO rate (Hz and sync) and amount |
| Not automatable | Effect type, routing, Quality mode, macro mappings, mod-matrix, LFO shapes (saved state, undoable) |
| Quality mode | Saved setting; switching re-prepares the engine and reports the new latency to the host |
| MIDI | CC 1-8 -> knobs 1-8 by default; MIDI Learn on any parameter (one CC per parameter); no program change in v1 |
| Presets | JSON in `Documents/Mod8/Presets/{Global,Effect,Rhythm,Slice}`. Global presets load with knobs reset to 0 (setting, default on), keep the user preferences (Quality mode, knob reset, CC lock), and keep MIDI mappings when CC Recall Lock is on. Effect presets load into any slot (params, macros, pattern bank). Factory presets: later |
| Session state | Full JSON (params, state, MIDI map); restores exactly (tested byte-for-byte) |
| Undo / redo | Every user change (effect swaps, structural edits, presets, random, GUI parameter drags as one step each), 200 steps; host automation and MIDI do not create undo steps |
| Random | Per slot and global; parameters only by default, effect types too with the modifier; "subtle" = +-12% around the current values. Source/Output parameters are not randomised |
| Settings | CC Recall Lock (round 13). Plus existing: Quality mode, knob reset on preset load, auto gain on/off, limiter release, stop with host, buffer bars, song key |
| Buses | Stereo in (or mono in) -> stereo out, optional stereo/mono sidechain that the envelope follower can follow |
| Threading | Non-parameter state is published to the audio thread as immutable snapshots ("latest wins", freed on the message thread); no locks or allocation on the audio thread |

Not run: a third-party plugin validator (pluginval) - its downloaded binary was not allowed to run in this environment; worth running on your machine or in CI later.

## 21. GUI decisions (round 14)

Mock-up canvas: https://claude.ai/artifact/Y2ygksPq3bqcAND1srEThE (Main page + Edit page, clickable).

| Topic | Decision |
|---|---|
| Look | Dark, skeuomorphic knobs. **Multiple skins later (remind the user)** |
| Window | Resizable, with zoom presets |
| Rendering | OpenGL accelerated |
| Pages (tabs) | Main, Edit, Routing, Morph, Settings. No Rhythm page (pattern editors live in the Edit page). LFOs + envelope follower are NOT a tab: 9 small panels always visible along the bottom |
| Main page | Slots in 2 rows of 4. Each: effect name (click to pick the effect), preset menu, big knob, bypass lamp, Key Sync, activity light, mix, Edit button. Global area: input gain, global mix, output, auto gain, limiter, in/out meters, Live/Quality, preset arrows, random, undo/redo, Morph fader + 16 snapshot buttons |
| Edit page | Main + Advanced (collapsible) sections. Mapping like the LFOs: drag the main knob's or an LFO's handle onto a control; rings on the knob show each mapping's range, chips under the knob name the source and amount, and a Mappings list shows everything mapped in the slot with depth bars. Fixed slot strip: mix, Key Sync, threshold, tail (Cut / Ring out), Source |
| LFO panels | Standard waves + S&H (no drawn custom shape in the GUI). All 8 visible as small panels |
| Modulated knobs | Show the live value moving |
| Morph | Snapshot buttons + Morph fader (no Dictator-style tracks) |
| Rhythm / Slice | Step grid + drag-to-reorder pattern list, inside the Edit page; Slice Arranger: 16-cell row with Fill A/B markers |
| Routing | Simple drag-and-drop list (order + parallel); round 18: see section 25 |
| Visual feedback | Essentials only (activity lights, moving LFO shapes, live values, meters) |

**New engine/plugin work from the GUI answers:** an **Input gain** parameter (before everything).

## 22. GUI first pass (round 15)

Code in `plugin/source/gui/`: `Theme.h` (all colours, for skins later), `Mod8LookAndFeel` (metal-cap knobs, lamps, wells), `ParamKnob` (knob + mapping rings + chips + live-value dot + drop target + right-click), `Mappings` (add / list / change / remove mappings), `MainPage`, `EditPage`, `LfoStrip`, `OtherPages` (Routing, Morph, Settings). Editor: 1280 x 800 design scaled to the window (fixed aspect, 75-200 % zoom saved with the session), OpenGL, Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z / Ctrl+Y redo, right-click any control for MIDI Learn / clear / reset.

Engine additions for the GUI: Input gain (host parameter `inputGain`, before everything); thread-safe read-outs of live parameter values, slot activity, effective knobs, LFO outputs and in/out peak levels.

Snapshot mode for review: `mod8_plugin_tests --snapshots <folder>` renders every page of a demo session to PNG.

Calls made, then answered in round 16 (section 23).

## 23. GUI round 16

Answers: (1) use my Main/Advanced proposal now, revisit later; (2) dropdowns for choice parameters; (3) drag mapping rings on the knobs; (4) bundle Inter; (5) pattern editors as proposed, right-click resets a step.

- **Main / Advanced** (`gui/EffectLayouts.h`, up to 6 Main controls, in this order; everything else is Advanced; Source is always in the slot strip):

| Effect | Main |
|---|---|
| Stutter Q | Rate Slow, Rate Fast, Position, Quantize, Mode, Gate |
| Stutter R | Rate, Rate Set, Gate, Tail, Pan, Jitter |
| Looper | Size, Swing, Reverse, Pitch Step, Amp, Retrigger |
| Tape Stop / Vinyl | Mode, Time, Interval, Down Curve, Up Curve |
| Granulizer | Mode, Amount, Size, Distance, Pitch, Spray |
| Transient Looper | Sensitivity, Hold, Speed, Pitch, Decay |
| Slice Arranger | Type, Pattern, Length, Fill A, Fill B, Decay |
| Filter | all (Type, Cutoff, Reso, Drive) |
| Comb | Tune, Freq, Note, Feedback, Drive, Damping |
| Vowel Filter | all |
| Filter Pattern | all |
| Spectral Bank | Delay Mode, Freq, Relation, Reso, Bands, Feedback |
| Tonal Delay | Note L, Note R, Unit, Feedback, Damping, Hold |
| Ring Mod | Wave, Tune, Freq, Note, Chord, Shape |
| Pattern Delay | Time Mode, Time Sync, Pattern, Amount, Decay, Feedback |
| Pitch / Dub Delay | Time L, Feedback, Gate, Pitch, Filter, Cutoff |
| Reverse Delay | Time Mode, Time L, Link, Fade, Feedback |
| Distortion | Curve, Drive, Bias, Filter, Cutoff, Output |
| Flanger | Mode, Delay, Depth, Rate Sync, Feedback, Tone |
| Phaser | Stages, Center, Depth, Rate Sync, Feedback, Stereo |
| Chorus | Mode, Voices, Delay, Depth, Spread, Feedback |
| Reverb | Mode, Size, Decay, Pre-delay, Damping, Freeze |
| Rhythm Volume | all |
| Rhythm Filter | Pattern, Step, Depth, HP Max, LP Min, Reso |
| Rhythm Time | Pattern, Step, Switch, Smooth, Swing |

- **Dropdowns** (`gui/ParamChoice`): every choice parameter is a menu (label, menu, mapping chips, drop target, right-click menu). It maps menu items to the parameter's real values, so choices that start above 0 (Tonal Delay Octave 1-5) are right.
- **Ring drag**: each mapping ring on a knob has a handle at its end; dragging it sets that mapping's depth (one undo step per drag). Bipolar LFO mappings keep their sign (the ring is symmetric), unipolar ones and the main knob follow the handle. The Mappings list bars still work too.
- **Inter** (SIL Open Font License 1.1): Regular and SemiBold are embedded (`plugin/resources/fonts`, licence text `Inter-OFL.txt`), used for every text in the GUI.
- **Rhythm editor** (Edit page display area, for the 3 Rhythm effects): step grid (click/drag draws, right-click resets a step: Volume/Filter to full, Time to 0 = no look-back), step count 1-64 (new steps repeat the pattern), Copy / Paste between patterns (paste keeps the name), the 36 patterns to pick from, and the knob order (drag a chip to reorder, + adds the edited pattern, right-click removes; at least 1 stays). One drawing stroke is one undo step.
- **Slice editor** (Slice Arranger): the 16 cells of the pattern chosen by Type + Pattern; click a cell to choose which slice plays there, shift-click cycles Fill none / A / B.
- For Rhythm and Slice Arranger the main section is compact and Advanced starts closed, so the editor has room.
- Tests: 11 plugin tests (new: drawing and resetting a step with undo, the Octave dropdown both ways, a ring drag, the Fill toggle); 79 engine tests.

## 24. GUI round 17: Edit page finished

Answers: ring past the knob's value turns the depth negative (all mapping kinds, unipolar included);
double-click the Rhythm Pattern knob = factory knob order (order capped at 36); slice cells show the
captured audio; live displays for the other effects later; finish the Edit page without more questions.

| Part | What it does |
|---|---|
| Header row | Bypass lamp (lit = on), effect picker (grouped, coloured, "Empty slot"), effect preset menu (presets of this effect only, "Save effect preset as..."), Random (Shift: subtle, Alt: also the effect type). Same menus as the Main page slot panels (`gui/SlotMenus.cpp`) |
| Ring drag | Handle at base + depth; `depth = clamp(handle - base, -1, 1)`. Dragging past the knob's own value flips the sign; unipolar/bipolar is kept |
| Mappings list | Scrolls (Viewport). Every row: source chip -> target, depth bar (double-click: 0), remove. Main-knob rows: curve menu (Linear, Exponential, Logarithmic, S-curve, Steps, Delayed start, Early finish; Custom shown only if set elsewhere), shape slider (hidden for Linear) and a curve preview. LFO / envelope rows: Unipolar / Bipolar switch. Rows update in place, so a drag is never cut off |
| Rhythm editor | Bank menu: Load bank (presets of this rhythm type), Save bank as..., Reset pattern N, Reset the knob order, Reset the whole bank. Knob order shows "n/36"; + is off at 36. Double-click the order strip or the Pattern knob: factory order 1..36 |
| Slice editor | Each cell draws the waveform of the slice it plays, from the last captured region (256-bin peak overview published by the DSP once per region, lock-free). Before any audio: bars + hint. 8-slice mode dims the odd cells. Bank menu: Load / Save, Reset this pattern, Reset the whole bank. Double-click the Pattern knob: the current pattern back to factory |
| Bank presets | `Presets/Rhythm/*.json` = `{kind: "rhythm", type, bank}` (loading refuses another rhythm type), `Presets/Slice/*.json` = `{kind: "slice", bank}`. A rhythm bank for another type than the live effect waits in the state |

DSP addition: `SliceArrangerEffect::overviewPeak(bin)` / `overviewCount()` (256 bins of max |L|,|R|
over the region; filled while the region records, published at the next region start).

Tests: engine 80/80 (gcc and clang, new "GUI overview shows the captured region's peaks"); plugin
12/12 (new "Edit page mappings, ring flip, pattern resets and bank presets": ring dragged below the
value gives -0.2 on a unipolar LFO, Unipolar -> Bipolar keeps the depth, curve menu sets Steps,
Pattern knob double-click restores 36 entries, rhythm bank preset round-trip + wrong-type refusal,
slice preset round-trip + pattern reset). ASan/UBSan clean, also the snapshot render.

Not changed: Routing, Morph and Settings pages; the display area of the other 22 effects (deferred).

## 25. Routing page and engine (round 18)

Answers: polished list (no separate drawing); per row bypass lamp + Mix + Solo; short crossfade on
routing changes; template menu; Solo = the other slots pass through; slot Mix = branch level (no
new controls); drop on a row's right half joins its parallel group (switch kept); Routing lock.

| Part | What it does |
|---|---|
| List | Top to bottom = signal flow. Left column: step numbers, arrows between steps, a bracket per parallel group; grouped rows are labelled 3a, 3b ... Each row: drag grip, bypass lamp (lit = on), activity light, slot number, effect name, Parallel switch (not on the first row), Solo, Mix |
| Drag | Drop between rows = move there (inside a parallel group it joins the group, else it becomes its own step). Drop on the right half of a row = run in parallel with that row (placed after it). A leader leaving its group hands the lead to the next member. One undo step per drop |
| Templates | All serial 1-8 (default), Two parallel groups of 4, Four parallel pairs, All 8 in parallel, 1-4 serial then 5-8 in parallel (slots in number order) |
| Routing lock | A preference (saved with the session, not in presets): while on, loading a preset or Init keeps the current routing |
| Solo | Not saved, no undo step. While any slot is soloed every other slot passes its input through (latency-aligned, 10 ms fade) but keeps running, so un-soloing is seamless. Several solos allowed. "Clear solo" button; the Routing tab reads "Routing (solo)" |
| Routing change (engine) | Click-free: the chain output fades to the latency-aligned dry signal (10 ms), the new routing is applied, it stays on dry until the alignment delays hold only new audio (Quality: 256 samples, Live: 0), then fades back (10 ms). Running old and new routing side by side is impossible: each effect has one memory fed by one input. A change undone during the fade-out fades straight back without switching |

Code: `plugin/source/RoutingEdit.h` (move / join / setParallel / templates, pure functions),
`RoutingPage` in `gui/OtherPages.cpp`, `Engine` (`appliedRouting`, `routingFade`, `routingHold`),
`Slot::setSoloMuted`. Constants `kRoutingFadeSeconds`, `kSoloFadeSeconds` (Constants.h).

Tests: engine 82/82 (gcc and clang; new "routing change while playing fades through dry" in Live
and Quality, max step < 0.003; "solo lets the other slots pass through, fading both ways"); plugin
15/15 (new routing-edit rules and templates; routing lock on/off with a preset, solo not saved;
Routing page drag onto a row's right half joins the group as one undo step, Parallel and Solo
buttons). ASan/UBSan clean, snapshot render included.

## 26. Morph and Settings pages (round 19)

Answers: the fader spans stored snapshots only; card edits = drag bars, copy / paste / clear, names,
random fill; Jump waits for the beat grid; cards + live position. Settings: preset folder, About,
tooltips on/off, OpenGL on/off, MIDI soft takeover, global defaults, grouped panels.

| Part | What it does |
|---|---|
| Morph range (engine) | `MorphSettings.stored[16]` replaces the snapshot count. The fader spans the stored snapshots in number order, skipping empty ones; one stored = the whole fader; none = the Morph has no effect (knobs stay in charge). Older states: a snapshot with any knob above 0 counts as stored |
| Jump on the grid (engine) | `MorphSettings.jumpSync` (note value; Off = immediately). In Jump mode the knobs move to the new snapshot at the next grid line (control-rate, within 32 samples). Stopped transport = immediately |
| Morph page | Fader with a ruler of the stored snapshots; Glide / Jump and "Jump on ..." grid menu; "Now" = the 8 knob positions the Morph gives. Cards: share of each snapshot at the fader (e.g. 74% / 26%), in Jump mode "now" and "next"; empty cards say so. Drag the bars to edit (one undo step per stroke; editing an empty card stores it). "..." / right-click: Copy, Paste, Clear, Random fill, Random variation of the current knobs, Rename. Double-click the name to rename. Recall moves the fader onto that snapshot |
| Main page | Snapshot buttons: stored ones bright, empty ones dim (click selects an empty one for Store) |
| Global defaults | `GlobalDefaults` (AATM/Mod8/Defaults.json in the user's app-data folder; `MOD8_DEFAULTS_FILE` overrides). Preferences (Live/Quality, window size, knob reset, stop with host, CC and routing locks, tooltips, soft takeover) the user changes are written there (only the changed fields, on the 20 Hz timer); new instances start from them; projects still recall their own and loading one never writes the defaults. Preset folder and OpenGL live only in this file |
| Presets | Loading a preset now also keeps Stop with host, tooltips and soft takeover (preferences) |
| Soft takeover | Off by default. On: a CC only moves its parameter once it reaches or passes the current value; moved elsewhere (mouse, automation), it has to catch it again. A freshly learned CC takes over at once. Audio thread, no allocation |
| Settings page | Panels Audio, Presets & state, MIDI, Display, About, one line of help under each option. Preset folder: path, Open, Change..., Default. OpenGL applies when the window reopens. About: version, AATM, AGPLv3, JUCE and Inter credits |

Tests: engine 83/83 (gcc and clang; morph stored-only range and one-snapshot case; "Morph Jump waits
for the beat grid"); plugin 18/18 (Morph cards: drag-to-store as one undo step, copy / paste /
clear / random, recall positions, names and jump grid saved; global defaults written only for
user changes, new instance starts from them, project load does not write them, preset folder and
OpenGL; soft takeover pickup, follow, loss after an outside change). ASan/UBSan clean, snapshot
render included. Tests use their own defaults file (temp folder).

## 27. Factory presets (round 20)

Answers: large set (100 global + 5 per effect); grouped by use; built into the plugin (read-only);
4-8 Morph scenes per global preset; Claude designs, the user auditions; browser with category menus,
a browser panel, favourites and factory sections in the effect preset menus; descriptive names;
a few extra pattern banks.

| Part | What it is |
|---|---|
| Global presets (100) | Build-ups 12, Drops & breaks 12, Transitions 12, Glitch & stutter 12, Rhythmic gates 12, Tape & vinyl 10, Space & ambience 12, Drive & lo-fi 10, Experimental 8. Each loads silent (knobs at 0) with 4-8 named Morph scenes, the first one dry: move the Morph fader left to right to perform it. LFO / envelope mappings and parallel routing where they help |
| Effect presets (125) | 5 per effect, factory section at the top of each slot's preset menu |
| Pattern banks (12) | Volume: Techno Gates, Trap Hats, Half-time Gates. Filter: Techno Filters, Wobbles, Filter Builds. Time: Breakbeat Repeats, Trap Rolls, Tape Echoes. Slice: Breakbeat Slices, Half-time Slices, Glitch Slices. Every bank complete (36 / 64 patterns), no duplicate patterns |
| Source | `tools/factory/` (Python): `factory_core.py` (format, checks), `banks.py`, `presets_global.py`, `presets_effects.py`, `make_factory.py`. Every parameter id, choice name, range and step is checked against `mod8_plugin_tests --dump-layout`. Output `plugin/resources/factory/{global,effect,banks}.json`, embedded as binary data (`Mod8Factory`) |
| Format | "sparse": only what differs from the defaults; the loader resets the rest (global: every host parameter; effect: that effect's parameters) |
| Browser | Header: Browse, < name >, star. Name menu: Favourites, factory categories, yours, Browse..., Save, Init, "< > steps through favourites only". Panel: categories (All, Favourites, factory, your folders), search (name, category, description), list with stars, details (description, slots, Morph scenes), Load / double-click (stays open), Escape closes. The loaded preset's name and key are saved with the project |
| Favourites | Stored in the global defaults file, by key (factory:... or user:path) |
| Audit | `mod8_plugin_tests --audit-factory report.md` renders every global preset (each scene 2 bars, then 12 s of silence) and every effect preset (4 bars at knob 0.6, then silence) with drums + a chord at 48 kHz. Report: `docs/factory-audit.md`. Result: 0 problems; 3 warnings (vowel filter presets 25-27 dB below the input on a full drum loop) |

Bugs found and fixed on the way:
- Slot hand-over queue (16) could overflow when many effects were set while audio was not running
  (browsing presets with the host idle): the slot kept an older effect and the processor's pointer to the
  newest one dangled (crash on the next bank edit / slice display). Now a latest-wins mailbox: a request
  the audio thread has not taken is replaced and deleted on the message thread. Engine test added.
- `GlobalDefaults::favourites()` read from a destroyed temporary (crash).

Tests: engine 84/84 (gcc and clang); plugin 21/21 (every factory preset and bank loads and matches;
sparse reset; favourites; browser categories, search, load, star; header stepping incl. favourites only).
ASan/UBSan clean.

## 28. Full code review (round 21)

All DSP, plugin and GUI code was read; each bug below was first shown by a failing test
(`tests/TestReview.cpp`, "Review plugin" tests in `plugin/tests/PluginTests.cpp`) and then fixed.

Sound and timing
| Area | Fix |
|---|---|
| Slots | An effect loaded into a slot whose knob is already up starts at once (Stutter, Looper, Tape Stop stayed silent). Emptying a sounding slot and two quick effect changes fade instead of clicking: one 20 ms swap at a time, the newest request waits. A new effect never runs with the previous effect's parameter values (`SlotSettings::effectId`) |
| Key Sync / Jump | The Key Sync wait follows transport jumps and tempo changes. Morph "Jump on ..." no longer misses a beat at odd tempos (`KeySync::gridLineWithin`) |
| Stutter / loopers | A retrigger no longer clicks. Long rolls stay on the beat (they drifted 68 samples in 100 repeats at 127 bpm). Retrigger also works after the host loops back or in a count-in |
| LFOs | One-shot can be switched off again. Smooth Random has no jumps with a phase offset, also on the right channel of Flanger / Phaser / Chorus. Saw sweeps in Flanger / Chorus are softened (3 ms) |
| Dub delay | Ping-pong bounces a mono sound: input summed to mono, enters left. Times longer than the line are clamped |
| Granulizer | Heavily overlapping grains keep their level. Position reaches back over the Shared buffer length (Settings), which nothing used before; Chain source: 1 bar. Rhythm Time look-backs follow it too (8 beats at most) |
| Tuning | Comb and Tonal Delay stay in tune with damping (were 27-31 cents flat) |
| Spectral Bank | Times and pitches glide (20 ms), no zipper noise |
| Safety | Broken samples (NaN, infinity) from the host never enter an effect; an effect that blows up is restarted and the dry signal plays |
| CPU | Ring Mod 3x lighter (pitch tracker only in Follow), Pattern Delay 30 % lighter. Heaviest effect about 2.5 % of a core at 48 kHz on the test machine |

Plugin and GUI
| Area | Fix |
|---|---|
| Sidechain | Works on mono tracks (its left channel was overwritten) |
| Host bypass | As late as the plugin in Quality mode, so bypass stays aligned |
| Typed values | "50%", "4.08 kHz" and names typed in the host are read correctly. Large values show as "4.08 kHz", not "4.08e+03 Hz" |
| Matrix | A mapping belongs to the effect it was made for and rests while another one is loaded (it used to move to the same parameter number of the new effect). Dropping an LFO twice maps it once. LFO -> LFO mappings: depth and Remove in the target LFO's right-click menu, rings on Rate / Amount |
| Morph | A project reopens with the Morph still in charge of its knobs. Recall works when the fader is already on that snapshot. Right-click the fader for MIDI Learn |
| Presets | An effect preset without a bank brings the factory patterns; effect preset names are saved with the project; names with a dot keep their ending; a failed save is reported. Damaged files are repaired when loaded |
| Tabs | Only one tab is lit; a snapshot click no longer recalls the previous one first |
| Other | Every instance randomises differently; undo keeps the window size; Envelope knobs reset to their defaults on double-click; fast strokes in the step grid leave no gaps; far less work per GUI frame and per drag |
| Factory | "First 16th Throw" (was "Last 16th Throw") and "Dub Echo Throw" now fire on every beat; "Metallic A" a little less feedback |

Tests: engine 101/101 (gcc and clang), plugin 32/32, factory audit 0 problems (3 quiet vowel / band-pass warnings).

## 19. Open questions log (to revisit)

1. Host start/stop buffer clearing - check in a DAW production session (round 2).
2. Distortion: add a 2-band version (round 10).
3. Song key: global now; per-effect key later? (round 12)
4. Spectral Bank: detailed review of modes/relations (round 12).
5. LFO step-sequencer mode (round 8).
6. Transient Looper: Turnado's Reverb mode not built (round 11).
7. Chorus level: about -3 dB on noise (half dry / half voices) - match input level? (round 9)
8. Skins: multiple GUI skins later (round 14 - remind the user).
9. Live displays for the 22 effects without a pattern editor (round 17 - later).
10. Custom transform curve: point editor in the mappings list (round 17; the type exists in the DSP).
11. Main page second look after rounds 17-19 (all other pages have had their second pass).
12. Vowel filter (and narrow band-pass) level: about -25 dB on full drum loops - add level compensation? (round 20)
13. Factory presets: audition and flag the ones that sound wrong (round 20).
14. Morph "Store" saves the knob positions on screen, not what the Morph is playing while it is in charge - change? (round 21)

## 14. Roadmap for the remaining effects (my call, from the manuals)

1. **Modulation**: Flanger, Phaser, Chorus (done)
2. **Drive**: Distortion (done, single band; 2 bands later). Amp Sim and Lo-Fi dropped
3. **Loop / DJ**: Granulizer, Vinyl, Transient Looper, Slice Arranger (done). Pitch Looper and Pan Looper dropped
4. **Tonal / transform**: Tonal Delay, Ring Mod, Vowel Filter, Filter Pattern, Spectral Bank (done). Vocoder dropped
5. Plugin layer (done). Then: GUI phase; later LFO step-sequencer mode, routing page details, factory presets (done, round 20)

## 4. Open questions
See the conversation; answers will be moved into section 1.
