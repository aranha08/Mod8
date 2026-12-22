# Factory audit (generated)

Offline render at 48 kHz, 120 bpm: drums + a soft chord. For every global preset each Morph scene plays 2 bars, then 12 s of silence with the knobs at 0. Columns per scene: output level change vs. the input (dB) / how different the output is from the input (dB, lower = closer to dry). Checks: finite, peak <= 1.0, the dry scene is dry (difference < -60 dB), every other scene changes the sound (difference > -40 dB) and keeps a sensible level (-36..+8 dB; -36..-24 dB is a warning), the tail dies away (last second < -60 dBFS).

## Global presets

| Category | Preset | Scenes: level / difference (dB) | Peak | Tail (dBFS) | Result |
|---|---|---|---|---|---|
| Build-ups | Quarter Stutter Build | Dry 0.0/-174.8, Bar 1 2.0/2.7, Bar 2 2.1/4.0, Bar 3 -2.7/1.8, Peak -15.7/0.1, Release -3.0/-6.0 | 0.56 | -200.0 | ok |
| Build-ups | Filter Riser 4 Bars | Dry 0.0/-174.8, Filter 4.8/3.1, Filter + Space -0.3/1.3, Repeats 1.9/2.5, Peak 0.4/2.8 | 0.58 | -200.0 | ok |
| Build-ups | Snare Roll Build | Dry 0.0/-174.8, Repeats 2.3/0.6, Rolls 4.5/4.2, Faster 5.1/6.5, Peak -14.2/0.1 | 0.56 | -200.0 | ok |
| Build-ups | Triplet Tension | Dry 0.0/-174.8, Phase 1.1/-5.5, Triplets 5.0/4.4, Thin 1.5/4.0, Peak -3.5/1.6 | 0.58 | -200.0 | ok |
| Build-ups | Gated Riser | Dry 0.0/-174.8, Gate 5/16 -3.8/-2.6, Gate 9/16 1.3/1.8, Gate 13/16 -3.6/0.6, Peak -2.0/0.6 | 0.56 | -200.0 | ok |
| Build-ups | Pitch Climb | Dry 0.0/-174.8, Loop 4.2/4.9, Climb -1.6/2.7, Shimmer -5.7/1.0, Peak 0.7/3.4 | 0.56 | -200.0 | ok |
| Build-ups | Wobble Build | Dry 0.0/-174.8, Slow Wobble -0.7/-2.2, Wobble 1/8 -1.9/0.5, Speed Up -3.1/1.0, Stutter 6.0/6.5, Peak 4.9/6.2 | 0.56 | -200.0 | ok |
| Build-ups | Reverse Swell Build | Dry 0.0/-174.8, Swell -6.0/-6.0, Hall -8.1/-2.0, Thin -6.7/1.1, Peak -5.2/1.1 | 0.56 | -200.0 | ok |
| Build-ups | Euclid Build | Dry 0.0/-174.8, 3/16 -7.9/-1.8, 7/16 -6.7/-2.2, 11/16 -2.7/-4.7, Repeats 2.5/2.5, Peak -4.2/0.5 | 0.56 | -200.0 | ok |
| Build-ups | Granular Riser | Dry 0.0/-174.8, Grains -3.2/1.7, Brighter -0.7/2.8, Shimmer -7.5/0.6, Peak -12.8/0.2 | 0.56 | -200.0 | ok |
| Build-ups | Loop Shrink Build | Dry 0.0/-174.8, 1 Beat 3.0/1.9, Half Beat 4.9/5.8, Quarter Beat -3.1/1.7, Buzz -1.6/2.3, Stutter Peak -0.1/3.0 | 0.56 | -200.0 | ok |
| Build-ups | Jet Flanger Build | Dry 0.0/-174.8, Jet -1.5/-3.3, Jet + Thin -2.1/1.1, Stutter 4.2/4.6, Peak 2.1/4.2 | 0.56 | -200.0 | ok |
| Drops & breaks | Tape Stop Drop | Dry 0.0/-174.8, Darker -0.8/-6.8, Brake -0.1/2.2, Brake + Hall -170.6/-0.0, Stop -174.8/0.0 | 0.56 | -200.0 | ok |
| Drops & breaks | Breakdown Low-pass | Dry 0.0/-174.8, Muffle -0.8/-6.8, Deep -2.3/-0.4, Underwater -4.0/-0.3, Space -2.4/0.8 | 0.56 | -200.0 | ok |
| Drops & breaks | Half-time Break | Dry 0.0/-174.8, Half-time 1.3/0.4, Variation 1.2/1.5, Darker -1.6/1.7, Heavy -2.3/-0.7 | 0.56 | -200.0 | ok |
| Drops & breaks | Beat Repeat Drop | Dry 0.0/-174.8, Repeat 1.9/2.6, Faster 1.0/1.1, Stop -5.1/0.8, Full Stop -174.8/0.0 | 0.56 | -200.0 | ok |
| Drops & breaks | Kick Drop Filter | Dry 0.0/-174.8, Drop 1.5/1.0, Drive 0.7/0.8, Room -1.6/-0.1, Heavy -2.1/0.3 | 0.59 | -200.0 | ok |
| Drops & breaks | Reverse Into Drop | Dry 0.0/-174.8, Reverse -8.0/-4.4, Reverse + Plate -7.4/-1.0, Thin -5.7/0.5, Suck In -12.9/-0.3 | 0.56 | -200.0 | ok |
| Drops & breaks | Spin Back Drop | Dry 0.0/-174.8, Stutter 4.5/4.2, Faster 4.0/5.4, Spin -1.9/-0.3, Spin + Space -2.6/-8.4 | 0.56 | -200.0 | ok |
| Drops & breaks | Silence Gaps | Dry 0.0/-174.8, Stop And Go -3.9/-2.6, Bar Tail -3.4/-4.6, Two Stabs -6.8/-1.8, Stab Bar -10.2/-0.8 | 0.56 | -200.0 | ok |
| Drops & breaks | Dub Breakdown | Dry 0.0/-174.8, Echo -2.8/-4.4, Echo + Hall -0.4/0.1, Close 2.8/1.9, Deep Dub 4.7/3.9 | 0.70 | -200.0 | ok |
| Drops & breaks | Slice Breakdown | Dry 0.0/-174.8, Shuffle -0.0/-0.4, More -0.0/-0.7, Repeats -0.7/-2.2, Break 3.7/3.6, Deep Break 0.2/-0.6 | 0.56 | -200.0 | ok |
| Drops & breaks | Grain Freeze Break | Dry 0.0/-174.8, Hold -4.4/1.1, Darker Hold -5.1/1.3, Frozen -7.4/-0.0, Cloud -6.7/0.5 | 0.56 | -200.0 | ok |
| Drops & breaks | Drop Impact | Dry 0.0/-174.8, Push 1.3/-5.3, Impact -0.1/-1.1, Stop -2.8/2.1, Tail -1.0/-2.4 | 0.56 | -200.0 | ok |
| Transitions | Dub Echo Throw | Dry 0.0/-174.8, Throw -3.8/-7.1, Throw + Thin -3.3/-0.0, Out 2.8/4.6 | 0.56 | -200.0 | ok |
| Transitions | Reverse Swell In | Dry 0.0/-174.8, Swell -5.0/-4.8, Bigger -7.3/-2.7, Full -5.7/-3.1 | 0.56 | -200.0 | ok |
| Transitions | Filter Sweep Out | Dry 0.0/-174.8, Phase -0.3/-7.6, Close -0.8/-2.9, Closed -0.8/1.5, Gone 3.3/6.0 | 0.59 | -200.0 | ok |
| Transitions | Wash Out | Dry 0.0/-174.8, Haze -4.1/-8.3, Wash -7.1/-4.0, Wash Out -5.6/-2.5, Gone 1.2/1.9 | 0.56 | -200.0 | ok |
| Transitions | Ping Pong Exit | Dry 0.0/-174.8, Echo 0.0/-1.6, Echo + Thin -0.3/1.9, Exit -8.9/-0.2 | 0.56 | -200.0 | ok |
| Transitions | Tape Fall Out | Dry 0.0/-174.8, Fall -1.6/-2.1, Fall More -1.9/-1.1, Stop 0.2/2.6 | 0.56 | -200.0 | ok |
| Transitions | Riser Echo | Dry 0.0/-174.8, Tones -1.4/-10.2, Rise 1.2/4.2, Peak -12.4/-0.6 | 0.56 | -200.0 | ok |
| Transitions | Stutter Fade Out | Dry 0.0/-174.8, Stutter 2.0/2.7, Fade -1.8/2.0, Fade More -3.2/1.6, Faded -3.4/1.5 | 0.56 | -200.0 | ok |
| Transitions | Phaser Transition | Dry 0.0/-174.8, Phase -1.5/-6.4, Phase + Flange -2.6/0.5, Deep 0.5/2.3 | 0.56 | -200.0 | ok |
| Transitions | Half-bar Repeat Out | Dry 0.0/-174.8, Loop 4.2/4.8, Loop + Hall -6.3/0.7, Fade -6.5/0.9 | 0.56 | -200.0 | ok |
| Transitions | Vinyl Stop Transition | Dry 0.0/-174.8, Detune -2.1/-9.0, Darker -2.8/-5.4, Stop -7.2/0.4 | 0.56 | -200.0 | ok |
| Transitions | Granular Bridge | Dry 0.0/-174.8, Stretch -0.5/2.4, Bridge -4.3/1.3, Far -5.0/0.9 | 0.56 | -200.0 | ok |
| Glitch & stutter | Random Stutter Glitch | Dry 0.0/-174.8, Glitch 4.8/5.8, Busy 2.8/4.7, Narrow 6.5/7.3, Chaos 3.5/5.2 | 0.78 | -200.0 | ok |
| Glitch & stutter | Slice Mangler | Dry 0.0/-174.8, Mild -0.6/1.8, Mid 0.5/2.8, Heavy 7.5/7.9, Fills 4.2/5.8 | 0.63 | -200.0 | ok |
| Glitch & stutter | Granular Stutter | Dry 0.0/-174.8, Grains -0.5/2.9, Repeats -6.7/0.8, Both -6.5/0.8, Buzz -6.4/0.9 | 0.56 | -200.0 | ok |
| Glitch & stutter | Bit Glitch | Dry 0.0/-174.8, Crush 2.9/-1.4, Crushed Repeats 5.3/5.6, Chopped -7.5/0.2, Destroyed -6.6/1.0 | 0.56 | -200.0 | ok |
| Glitch & stutter | Ratchet Rolls | Dry 0.0/-174.8, Roll Beat 4 3.7/1.8, Rolls 2 & 4 5.6/4.7, Machine 4.4/4.2, Fast Machine 7.4/7.1 | 0.56 | -200.0 | ok |
| Glitch & stutter | Transient Rolls | Dry 0.0/-174.8, Rolls 4.0/2.8, More 3.0/1.1, Dark Rolls 0.1/-3.2 | 0.56 | -200.0 | ok |
| Glitch & stutter | Pitch Jitter Repeats | Dry 0.0/-174.8, Rolls -5.6/1.0, Ring -9.2/0.5, Wild -9.2/0.5 | 0.56 | -200.0 | ok |
| Glitch & stutter | Glitch Pan Chop | Dry 0.0/-174.8, Chop -7.8/-1.0, Pan Stutter -1.5/2.2, Faster -9.0/0.5 | 0.69 | -200.0 | ok |
| Glitch & stutter | Reverse Glitch | Dry 0.0/-174.8, Reverse Loop 4.1/4.8, Slices -0.0/1.8, Both -0.0/2.5, Full -0.0/2.4 | 0.56 | -200.0 | ok |
| Glitch & stutter | Micro Loops | Dry 0.0/-174.8, Short -5.6/1.0, Shorter -5.9/1.0, Tones -6.2/0.9, Dark Tones 2.0/4.1 | 0.56 | -200.0 | ok |
| Glitch & stutter | Digital Stutter | Dry 0.0/-174.8, Stutter 4.2/4.8, Crush 1.6/3.9, Comb 0.9/3.4, Digital 0.5/3.3 | 0.56 | -200.0 | ok |
| Glitch & stutter | Broken Machine | Dry 0.0/-174.8, Glitch 1.6/2.5, Scratch -4.5/1.3, Broken 0.4/3.3, Smashed 0.2/3.2 | 0.56 | -200.0 | ok |
| Rhythmic gates | Trance Gate 16ths | Dry 0.0/-174.8, Offbeat 16ths -7.8/-1.0, Trance Chop -1.2/-6.5, Chop + Plate -4.5/-3.5, Darker -4.5/-2.6 | 0.56 | -200.0 | ok |
| Rhythmic gates | Euclid Gate Groove | Dry 0.0/-174.8, 5/16 -3.8/-2.6, 7/16 -3.5/-2.8, 7/16 Echo -7.2/-1.5, 9/16 Echo -5.5/-2.1, 11/16 Echo -3.4/-2.4 | 0.56 | -200.0 | ok |
| Rhythmic gates | Trap Hat Gate | Dry 0.0/-174.8, 16ths -1.2/-7.0, Roll Beat 4 -0.9/-8.2, Rolls -0.5/-10.2, Thin Rolls 3.1/4.0, Machine Gun 5.5/5.1 | 0.61 | -200.0 | ok |
| Rhythmic gates | Half-time Pump | Dry 0.0/-174.8, Half Pulse -3.5/-3.5, Half Chop -2.5/-6.1, Lazy 8ths -5.8/-2.6, Heavy One -6.8/-1.9 | 0.56 | -200.0 | ok |
| Rhythmic gates | Sidechain Pump | Dry 0.0/-174.8, Soft Pump -2.1/-11.1, Pump -2.4/-8.5, Pump + Dark -3.0/-5.0 | 0.56 | -200.0 | ok |
| Rhythmic gates | Filter Gate Acid | Dry 0.0/-174.8, Saw Beat -1.6/1.4, Acid -1.3/1.6, Acid 2 5.4/5.1, Random Acid 3.7/3.6 | 0.65 | -200.0 | ok |
| Rhythmic gates | Wobble Gate | Dry 0.0/-174.8, Wobble 1/4 -3.6/-0.6, Wobble 1/8 -6.3/-0.3, Speed Change 1.1/1.6, Heavy 3.0/2.5 | 0.57 | -200.0 | ok |
| Rhythmic gates | Repeat Gate Groove | Dry 0.0/-174.8, Repeats 2.1/-1.1, Gate -1.9/-0.8, Rolls 1.6/3.5, Busy -1.5/2.2 | 0.56 | -200.0 | ok |
| Rhythmic gates | Chopped Pads | Dry 0.0/-174.8, Chop -3.6/-5.9, Chop + Width -6.2/-2.6, Lush -16.0/-0.5, Faster -5.5/-4.6 | 0.56 | -200.0 | ok |
| Rhythmic gates | Stereo Chop | Dry 0.0/-174.8, Gate -4.3/-2.3, Pan 0.3/2.7, Phase 2.6/4.2, Wide 3.2/4.6 | 0.75 | -200.0 | ok |
| Rhythmic gates | Triplet Gate | Dry 0.0/-174.8, Triplet -3.9/-4.4, Triplet 2 -9.7/-0.7, Darker -3.4/-2.7, Busy -2.8/-3.2 | 0.56 | -200.0 | ok |
| Rhythmic gates | Gate And Echo | Dry 0.0/-174.8, Gate -7.8/-1.0, Echo -4.2/1.8, More Echo -0.5/1.7 | 0.56 | -200.0 | ok |
| Tape & vinyl | Vinyl Brake | Dry 0.0/-174.8, Warp -1.8/-10.7, Dark Warp -2.5/-6.0, Brake -2.8/1.0 | 0.56 | -200.0 | ok |
| Tape & vinyl | Wow And Flutter | Dry 0.0/-174.8, Wow -3.3/-6.5, Flutter -4.6/-5.0, Saturated 0.6/-4.9 | 0.56 | -200.0 | ok |
| Tape & vinyl | Scratch Session | Dry 0.0/-174.8, Scratch -4.2/1.5, Repeat 4.5/4.2, Both 5.3/6.1, Wild -4.2/1.4 | 0.56 | -200.0 | ok |
| Tape & vinyl | Tape Echo Chamber | Dry 0.0/-174.8, Echo -2.8/-4.7, Chamber -4.8/-3.4, Saturated 3.0/2.3 | 0.56 | -200.0 | ok |
| Tape & vinyl | Slowing Tape | Dry 0.0/-174.8, Sag -1.1/-3.0, Sag More -0.9/-2.0, Stop -0.1/2.3 | 0.58 | -200.0 | ok |
| Tape & vinyl | Spin Up Intro | Dry 0.0/-174.8, Muffled -0.5/-3.1, Spin -0.2/2.8, Spin Open -0.7/-6.7 | 0.56 | -200.0 | ok |
| Tape & vinyl | Old Record | Dry 0.0/-174.8, Narrow -19.4/-0.0, Grit -12.1/0.2, Old -14.0/0.2 | 0.56 | -200.0 | ok |
| Tape & vinyl | Tape Loop Repeat | Dry 0.0/-174.8, Warm 3.6/-2.7, Loop 6.0/5.9, Dark Loop 4.8/5.8 | 0.56 | -200.0 | ok |
| Tape & vinyl | Cassette Wobble | Dry 0.0/-174.8, Wobble -2.3/-8.6, Phase -2.7/-8.0, Worn 0.6/-4.0 | 0.56 | -200.0 | ok |
| Tape & vinyl | Brake And Scratch | Dry 0.0/-174.8, Brake -5.2/0.2, Scratch -4.2/1.4, Dark Scratch -4.2/1.4 | 0.56 | -200.0 | ok |
| Space & ambience | Hall Wash | Dry 0.0/-174.8, Hall -4.2/-7.2, Bigger -3.1/-6.5, Wash -2.3/-2.6, Far 1.8/1.4 | 0.56 | -200.0 | ok |
| Space & ambience | Shimmer Rise | Dry 0.0/-174.8, Shimmer -3.9/-5.1, Lift 0.7/2.4, Grains -3.1/0.9, Heaven -4.0/0.0 | 0.56 | -200.0 | ok |
| Space & ambience | Reverse Hall | Dry 0.0/-174.8, Reverse -5.1/-4.9, Hall -7.8/-2.4, Deep -6.6/-2.3 | 0.56 | -200.0 | ok |
| Space & ambience | Infinite Pad | Dry 0.0/-174.8, Stretch -3.5/-2.2, Wide -5.9/-1.7, Pad -9.8/-0.7, Endless -8.4/-0.7 | 0.56 | -200.0 | ok |
| Space & ambience | Spectral Haze | Dry 0.0/-174.8, Haze -4.6/-7.3, Thicker -4.6/-7.3, Plate -4.9/-2.8 | 0.56 | -200.0 | ok |
| Space & ambience | Tonal Resonance | Dry 0.0/-174.8, Tones 0.1/-6.0, Ringing 1.2/-3.4, Space 0.1/-1.4 | 0.56 | -200.0 | ok |
| Space & ambience | Plate Echo Space | Dry 0.0/-174.8, Echo -1.8/-4.0, Plate -4.4/-2.4, Wide -3.6/-2.1 | 0.56 | -200.0 | ok |
| Space & ambience | Dub Space | Dry 0.0/-174.8, Echo -1.0/-4.9, Hall 0.6/-0.6, Deep 2.9/1.5 | 0.74 | -200.0 | ok |
| Space & ambience | Comb Clouds | Dry 0.0/-174.8, Comb -1.3/-8.0, Clouds -5.2/-2.7, Bloom -4.8/-2.8 | 0.56 | -200.0 | ok |
| Space & ambience | Wide Chorus Space | Dry 0.0/-174.8, Wide -2.0/-7.0, Space -5.4/-4.8, Huge -5.1/-4.1 | 0.56 | -200.0 | ok |
| Space & ambience | Grain Clouds | Dry 0.0/-174.8, Grains -5.6/-3.3, Cloud -9.4/-1.9, Storm -8.3/-1.8 | 0.56 | -200.0 | ok |
| Space & ambience | Deep Drone Space | Dry 0.0/-174.8, Drone -3.2/-8.4, Deep -4.8/-3.4, Abyss -3.6/-1.1 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Tube Push | Dry 0.0/-174.8, Warm 1.6/-7.5, Push 2.4/-3.8, Hot 1.7/-1.6 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Bitcrushed Beat | Dry 0.0/-174.8, Crush 3.1/-1.7, Gate 1.4/-1.2, Heavy -1.6/-1.4 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Foldback Destroy | Dry 0.0/-174.8, Fold -2.5/0.2, Darker -4.8/1.1, Repeats 2.2/3.7, Destroy -5.4/1.0 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Lo-fi Radio | Dry 0.0/-174.8, Radio -20.1/-0.0, Grit -12.8/0.2, Broken Radio -13.7/0.2 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Fuzz Wall | Dry 0.0/-174.8, Fuzz -3.5/-2.7, Wall -8.5/-1.5, Max -10.3/-1.0 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Driven Comb Grit | Dry 0.0/-174.8, Comb -2.0/-8.5, Grit 0.2/-4.6, Harsh 0.4/-3.3 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Saturated Filter Sweep | Dry 0.0/-174.8, Sweep -0.0/-1.9, Hot 3.1/1.5, Deep 2.0/2.3 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Crushed Repeats | Dry 0.0/-174.8, Repeat 4.1/4.6, Crushed 4.3/5.7, Fast Crush 2.0/4.1 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Rectified Ring | Dry 0.0/-174.8, Rectify -5.1/1.0, Ring -8.5/0.5, Metal -9.4/0.4 | 0.56 | -200.0 | ok |
| Drive & lo-fi | Diode Phaser Grit | Dry 0.0/-174.8, Grit 0.7/-6.6, Phase -0.6/-3.6, Deep -0.2/-1.6 | 0.56 | -200.0 | ok |
| Experimental | Robot Voice | Dry 0.0/-174.8, Ring -3.0/-3.1, Talk -15.3/0.1, Robot -12.7/0.2 | 0.56 | -200.0 | ok |
| Experimental | Formant Talk | Dry 0.0/-174.8, Vowel -11.3/0.0, Talk -13.5/0.1, Chatter -18.6/0.0 | 0.56 | -200.0 | ok |
| Experimental | Spectral Glitch | Dry 0.0/-174.8, Glitch 0.8/1.0, Bands -3.7/-0.7, Spectral Mess -4.0/0.3 | 0.56 | -200.0 | ok |
| Experimental | Chord Ring Pad | Dry 0.0/-174.8, Chord -4.3/-7.3, Wide -6.5/-4.2, Pad -9.4/-2.2 | 0.56 | -200.0 | ok |
| Experimental | Granular Choir | Dry 0.0/-174.8, Grains -5.3/-3.2, Choir -22.0/0.0, Heaven -25.2/0.0 | 0.56 | -200.0 | ok; warning: Heaven quiet (-25.2 dB) |
| Experimental | Pitch Fall Machine | Dry 0.0/-174.8, Fall -1.2/1.5, Echo -6.2/1.0, Machine -8.8/0.6 | 0.56 | -200.0 | ok |
| Experimental | Comb Arpeggio | Dry 0.0/-174.8, Comb -1.1/-7.7, Arp -3.6/-2.1, Sparkle -1.6/-1.3 | 0.56 | -200.0 | ok |
| Experimental | Parallel Chaos | Dry -0.0/-141.5, Stutter 1.2/1.2, Grains 1.6/4.5, Ring 3.7/6.9, Chaos -1.2/4.2 | 0.73 | -200.0 | ok |

## Effect presets

Each preset in slot 1 with the knob at 0.6 (4 bars), then the knob at 0 and 12 s of silence.

| Effect | Preset | Level (dB) | Difference (dB) | Peak | Tail (dBFS) | Result |
|---|---|---|---|---|---|---|
| Stutter Q | Quarter To 32nd Build | 4.5 | 4.4 | 0.56 | -200.0 | ok |
| Stutter Q | Triplet Stutter | 4.5 | 4.4 | 0.56 | -200.0 | ok |
| Stutter Q | Auto Sweep 2 Bars | -0.4 | 2.5 | 0.56 | -200.0 | ok |
| Stutter Q | Gated Pan Stutter | -7.6 | 0.7 | 0.10 | -200.0 | ok |
| Stutter Q | Pitch Jitter Glitch | 3.5 | 5.1 | 0.59 | -200.0 | ok |
| Stutter R | Eighth Repeat | 4.8 | 5.7 | 0.56 | -200.0 | ok |
| Stutter R | Sixteenth Gate | -7.2 | 0.8 | 0.07 | -200.0 | ok |
| Stutter R | Wide Pan Repeat | 4.8 | 5.8 | 0.79 | -200.0 | ok |
| Stutter R | Pitched Roll | -4.9 | 1.2 | 0.07 | -200.0 | ok |
| Stutter R | Dotted Repeat | 4.0 | 4.7 | 0.56 | -200.0 | ok |
| Looper | Beat Loop | 4.8 | 5.7 | 0.56 | -200.0 | ok |
| Looper | Reverse Loop | 3.6 | 4.7 | 0.56 | -200.0 | ok |
| Looper | Pitch Down Steps | -4.9 | 1.2 | 0.07 | -200.0 | ok |
| Looper | Swing Loop | 2.7 | 3.7 | 0.56 | -200.0 | ok |
| Looper | Alternate Reverse Rise | -4.9 | 1.2 | 0.07 | -200.0 | ok |
| Tape Stop / Vinyl | Quarter Stop | -7.5 | 1.0 | 0.58 | -200.0 | ok |
| Tape Stop / Vinyl | Bar Stop | -2.1 | 1.6 | 0.55 | -200.0 | ok |
| Tape Stop / Vinyl | Spin Up | 0.3 | -2.4 | 0.58 | -200.0 | ok |
| Tape Stop / Vinyl | Scratch Beat | -4.3 | 1.3 | 0.15 | -200.0 | ok |
| Tape Stop / Vinyl | Repeating Brake | -5.3 | 0.2 | 0.56 | -200.0 | ok |
| Granulizer | Stretch Smear | -1.4 | 2.4 | 0.47 | -200.0 | ok |
| Granulizer | Octave Up Grains | -2.9 | 1.8 | 0.44 | -200.0 | ok |
| Granulizer | Reverse Cloud | -5.1 | 1.4 | 0.22 | -200.0 | ok |
| Granulizer | Tiny Grains | -1.3 | 2.4 | 0.50 | -200.0 | ok |
| Granulizer | Ping Pong Freeze | -3.3 | 0.6 | 0.56 | -200.0 | ok |
| Transient Looper | Hit Repeat 1/8 | 0.4 | -7.9 | 0.58 | -200.0 | ok |
| Transient Looper | Hit Roll 1/32 | 2.0 | -0.6 | 0.56 | -200.0 | ok |
| Transient Looper | Half Speed Hits | 2.3 | 0.2 | 0.56 | -200.0 | ok |
| Transient Looper | Pitched Hits | 0.5 | -7.5 | 0.62 | -200.0 | ok |
| Transient Looper | Decaying Hits | 0.3 | -3.9 | 0.56 | -200.0 | ok |
| Slice Arranger | Bar Shuffle | 0.2 | -2.2 | 0.56 | -200.0 | ok |
| Slice Arranger | Beat Reverse | -0.0 | 3.2 | 0.56 | -200.0 | ok |
| Slice Arranger | Repeat Rolls | 2.5 | 1.5 | 0.56 | -200.0 | ok |
| Slice Arranger | Glitch Fills | 0.8 | -0.5 | 0.56 | -200.0 | ok |
| Slice Arranger | Breakbeat Bank | 0.2 | -3.1 | 0.56 | -200.0 | ok |
| Filter | LP Sweep Down | -0.5 | -3.2 | 0.34 | -200.0 | ok |
| Filter | HP Rise | -7.5 | -0.9 | 0.30 | -200.0 | ok |
| Filter | Ladder Acid | -1.3 | -5.5 | 0.29 | -200.0 | ok |
| Filter | Telephone Band | -20.6 | -0.0 | 0.06 | -200.0 | ok |
| Filter | Warm Low-pass | 4.1 | -1.4 | 0.51 | -200.0 | ok |
| Comb | Metallic A | 7.3 | 7.1 | 0.24 | -200.0 | ok |
| Comb | Negative Hollow | -6.0 | -4.0 | 0.34 | -200.0 | ok |
| Comb | Resonant Sub | -4.6 | 0.5 | 0.10 | -200.0 | ok |
| Comb | Wide Shimmer Comb | -7.6 | -1.5 | 0.22 | -200.0 | ok |
| Comb | Driven Comb | -5.1 | -2.0 | 0.16 | -200.0 | ok |
| Vowel Filter | A To I | -18.4 | -0.0 | 0.06 | -200.0 | ok |
| Vowel Filter | O To E | -24.7 | -0.0 | 0.06 | -200.0 | ok; warning: quiet (-24.7 dB) |
| Vowel Filter | Deep U To A | -16.6 | 0.0 | 0.06 | -200.0 | ok |
| Vowel Filter | Bright E To I | -23.2 | -0.0 | 0.06 | -200.0 | ok |
| Vowel Filter | Talking Wah | -26.9 | -0.0 | 0.06 | -200.0 | ok; warning: quiet (-26.9 dB) |
| Filter Pattern | Kick Drop Bar | 0.9 | 0.5 | 0.53 | -200.0 | ok |
| Filter Pattern | Build Up 4 Bars | 2.8 | 1.6 | 0.61 | -200.0 | ok |
| Filter Pattern | Synced Wobble | 2.4 | 0.5 | 0.53 | -200.0 | ok |
| Filter Pattern | HP Rise 2 Bars | 0.7 | 1.6 | 0.61 | -200.0 | ok |
| Filter Pattern | Random Steps | -4.4 | 0.0 | 0.45 | -200.0 | ok |
| Spectral Bank | Harmonic Bank 110 | -12.9 | -0.5 | 0.06 | -200.0 | ok |
| Spectral Bank | Third Octave Wash | -11.4 | -0.3 | 0.06 | -200.0 | ok |
| Spectral Bank | Scale Delay 1/8 | -15.1 | 0.0 | 0.06 | -200.0 | ok |
| Spectral Bank | Free Shimmer | -20.9 | -0.1 | 0.06 | -200.0 | ok |
| Spectral Bank | Low Drone | -3.5 | -0.0 | 0.12 | -200.0 | ok |
| Tonal Delay | Major Third Echo | 1.7 | 1.6 | 0.38 | -200.0 | ok |
| Tonal Delay | Wide Fifths | 1.9 | 1.8 | 0.35 | -200.0 | ok |
| Tonal Delay | Octave Drone | 7.2 | 6.5 | 0.41 | -200.0 | ok |
| Tonal Delay | Scale Steps | 1.5 | 1.5 | 0.33 | -200.0 | ok |
| Tonal Delay | Dark Resonator | -0.6 | 0.2 | 0.34 | -200.0 | ok |
| Ring Mod | Bell 440 | -3.0 | 1.8 | 0.55 | -200.0 | ok |
| Ring Mod | Slow AM Tremolo | -3.9 | -5.0 | 0.52 | -200.0 | ok |
| Ring Mod | Follow Fifth | -3.0 | 1.5 | 0.50 | -200.0 | ok |
| Ring Mod | Square Robot | -0.1 | 3.0 | 0.56 | -200.0 | ok |
| Ring Mod | Major Chord Ring | -8.9 | 0.5 | 0.40 | -200.0 | ok |
| Pattern Delay | Ping Pong 1/8 | 5.0 | 5.1 | 0.97 | -200.0 | ok |
| Pattern Delay | Rising Fifths | 2.9 | 4.6 | 0.85 | -200.0 | ok |
| Pattern Delay | Tape Fall | 1.2 | 4.4 | 0.56 | -200.0 | ok |
| Pattern Delay | Major Arp Echo | 2.3 | 4.6 | 0.83 | -200.0 | ok |
| Pattern Delay | Scatter | 3.4 | 5.2 | 0.82 | -200.0 | ok |
| Pitch Dub Delay | Dub Throw 1/4. | 2.8 | 3.2 | 0.71 | -200.0 | ok |
| Pitch Dub Delay | Ping Pong 1/8 | 6.3 | 6.1 | 0.97 | -200.0 | ok |
| Pitch Dub Delay | Pitch Down Dub | -0.7 | 2.7 | 0.33 | -200.0 | ok |
| Pitch Dub Delay | Last 16th Throw | 6.3 | 7.1 | 0.97 | -200.0 | ok |
| Pitch Dub Delay | Dark Tape Echo | 6.8 | 7.3 | 0.97 | -200.0 | ok |
| Reverse Delay | Reverse 1/4 | 0.9 | 2.7 | 0.59 | -200.0 | ok |
| Reverse Delay | Reverse Bar | -4.0 | 1.5 | 0.53 | -200.0 | ok |
| Reverse Delay | Wide Reverse | 0.6 | 2.6 | 0.59 | -200.0 | ok |
| Reverse Delay | Soft Reverse Echo | -1.9 | 1.6 | 0.28 | -200.0 | ok |
| Reverse Delay | Fast Reverse 1/16 | 1.1 | 3.0 | 0.57 | -200.0 | ok |
| Distortion | Tube Warmth | 5.3 | 0.5 | 0.28 | -200.0 | ok |
| Distortion | Tape Saturation | 5.8 | 1.8 | 0.24 | -200.0 | ok |
| Distortion | Foldback Grit | -1.7 | 1.6 | 0.10 | -200.0 | ok |
| Distortion | Bitcrush | 3.1 | -0.5 | 0.14 | -200.0 | ok |
| Distortion | Fuzz Low-pass | -0.8 | -2.6 | 0.10 | -200.0 | ok |
| Flanger | Jet 1 Bar | 0.1 | 1.1 | 0.45 | -200.0 | ok |
| Flanger | Through-Zero | 4.2 | 6.2 | 0.69 | -200.0 | ok |
| Flanger | Fast Metallic | 0.1 | 0.9 | 0.46 | -200.0 | ok |
| Flanger | Slow Free Flange | 0.1 | 1.1 | 0.45 | -200.0 | ok |
| Flanger | Negative Flange | -2.5 | -3.7 | 0.39 | -200.0 | ok |
| Phaser | Classic 4 Stage | 1.2 | -0.8 | 0.70 | -200.0 | ok |
| Phaser | Deep 12 Stage | 1.3 | 1.9 | 0.63 | -200.0 | ok |
| Phaser | Fast Sync 1/8 | 3.0 | -0.1 | 0.70 | -200.0 | ok |
| Phaser | Slow Sweep | 2.3 | -0.3 | 0.64 | -200.0 | ok |
| Phaser | Random Phaser | -0.4 | -1.5 | 0.51 | -200.0 | ok |
| Chorus | Classic Chorus | -3.5 | -2.6 | 0.44 | -200.0 | ok |
| Chorus | Wide Ensemble | -1.9 | -1.1 | 0.52 | -200.0 | ok |
| Chorus | Slow Detune | -3.1 | -3.0 | 0.44 | -200.0 | ok |
| Chorus | Fast Vibrato Chorus | -3.0 | -3.1 | 0.43 | -200.0 | ok |
| Chorus | Synced Chorus 1/4 | -3.5 | -2.7 | 0.44 | -200.0 | ok |
| Reverb | Small Room | 1.5 | 4.5 | 0.22 | -200.0 | ok |
| Reverb | Big Hall | -4.2 | 1.1 | 0.15 | -200.0 | ok |
| Reverb | Bright Plate | 2.5 | 4.2 | 0.29 | -200.0 | ok |
| Reverb | Ambient Wash | -1.4 | 2.9 | 0.19 | -200.0 | ok |
| Reverb | Shimmer Octave | -0.4 | 3.0 | 0.22 | -200.0 | ok |
| Rhythm Volume | Factory Gates | -0.7 | -9.1 | 0.48 | -200.0 | ok |
| Rhythm Volume | Techno Gates | -5.5 | -1.5 | 0.32 | -200.0 | ok |
| Rhythm Volume | Trap Hats | -1.2 | -7.0 | 0.48 | -200.0 | ok |
| Rhythm Volume | Half-time Gates | -1.0 | -7.3 | 0.56 | -200.0 | ok |
| Rhythm Volume | Swung Smooth Gates | -2.7 | -6.3 | 0.35 | -200.0 | ok |
| Rhythm Filter | Factory Filters | -0.4 | -0.5 | 0.50 | -200.0 | ok |
| Rhythm Filter | Techno Filters | -3.2 | 0.8 | 0.39 | -200.0 | ok |
| Rhythm Filter | Wobbles | 0.7 | 1.9 | 0.79 | -200.0 | ok |
| Rhythm Filter | Filter Builds | -3.1 | 1.0 | 0.42 | -200.0 | ok |
| Rhythm Filter | Resonant Steps | -1.1 | -0.3 | 0.55 | -200.0 | ok |
| Rhythm Time | Factory Repeats | -0.8 | 1.4 | 0.53 | -200.0 | ok |
| Rhythm Time | Breakbeat Repeats | 1.4 | -2.4 | 0.56 | -200.0 | ok |
| Rhythm Time | Trap Rolls | 1.4 | -2.7 | 0.56 | -200.0 | ok |
| Rhythm Time | Tape Echoes | -1.3 | -2.5 | 0.56 | -200.0 | ok |
| Rhythm Time | Smooth Swung Repeats | -0.6 | 1.4 | 0.56 | -200.0 | ok |

0 preset(s) with problems, 3 with warnings (quiet: -24 to -36 dB below the input - band-pass and vowel filters on a full drum loop).
