SPMS-1 (type-2) Aliasing Measurement
====================================

- [README](../README.md) / [Development](../spms1_development.md)

"sim_aliasing" measures the aliasing of the synth with sim_render, the offline render of the Spinel output
(the synth as the device runs it), and keeps the measurement of the latest change below (replaced when the
oscillators, the filters, or the amp's distortion change the sound; the earlier ones are in the history of this file).

- "spms1_aliasing.py" renders single notes of the default patch, made steady by CCs (Osc 2, the sub and the
  noise out, the filters' envelope off, the amp on EG 2, which holds full while the note is held, and no chorus or
  delay), 1 s after the note on, 65536 samples, and measures the inharmonic part of them (the aliasing): the
  power out of the harmonics (+-8 bins of each, the 4-term Blackman-Harris window, 0.73 Hz a bin) and above 20 Hz,
  in the bands 0-5 kHz (heard the most) and 12-24 kHz, shown as "against the whole output (dB) / as it is (dBFS)",
  the worst of the notes for each (0 dBFS: a full-scale sine)
    - Osc 1 Wave Saw (value 4) and Pulse (value 124, PW 50%), at C3, C4, and C5; and a sine, Osc 1's sub alone
      (Mixer 2 Level 3 at 64, Level 1 at 4), at C4 to C7 (an octave below the notes played), which has next to no
      aliasing of its own, so that it shows what the filters add
    - The two filters in series, as in the default patch: Cutoff (CC#74) 28, 64, 100, 116, and 124 (about 65 Hz,
      523 Hz, 4.2 kHz, 10.5 kHz, and 16.7 kHz), Filter 2 Resonance (CC#71) 4 and 112 (Q 0.71, and a high Q between Q 35 at 108
      and Q 256 at 118, below the self-oscillation), and Drive (CC#31) 4, 52, 100, and 124 (x1, x4, x16, and x32); Mode (CC#39) LP, and HP and BP (Saw, Cutoff 100 and 124)
    - The oscillators alone (the filters open: Cutoff 124, Resonance 4, Drive 4), C3 to C8: Saw, Pulse 50% and 10% (PW 64 and 16),
      and Osc 2 alone (Saw) synced to Osc 1 (Osc 2 Sync Sw on), a fifth and an octave and a fifth up (Osc 2 Pitch Coarse 71 and 83)
    - The hard limits (the filters open), C3 to A7: Saw at full level (Mixer 2 Level 1 at 124, 0.5) into Filter 1 at Gain 1 x1, x2 (the peaks
      at 1.0), and x4 (2.0, 6 dB over), by NRPN (category 4, entry 69); and the sum of Mixer 2 over 1.0 (Osc 1 and Osc 2 in unison and the sub,
      all at full level: up to 1.5)
    - The self-oscillation of Filter 2 (Resonance 120 and 124, Drive 4 and 124) at Cutoff 96 to 124, with no input (Mixer 2 Level 1 at 4):
      against the self-oscillation, out of its harmonics and above 50 Hz
    - Audio-rate modulations (by NRPN), Osc 2 (Saw, in unison, not heard) as the modulator: on Osc 1 Pitch Mod 2 In (Osc Pitch Mod 2 Amt,
      CC#13) and on Filter 2 Mod 2 In (Filter Mod 2 Amt, CC#25) at 4, 34, 64, and 124, the other ends taken off the LFO; Cutoff 88, C3 to C5
    - Amp Distortion (CC#95) 4, 52, 100, and 124 (x1, x4, x16, and x32), with the filters open (Cutoff 124, Resonance 4, Drive 4)
    - Left out: a note an octave or more above the cutoff with Resonance 112, which leaves the resonance ringing at
      the cutoff (not the aliasing)
- "spms1_aliasing.sh" builds sim_render (sim_render/build.sh, `--no-spinel` passed on) and measures; with the
  "spms1_type2" of another version (e.g. a worktree of a tag), it builds that one's too and measures it, against
  the whole output in parentheses (about 1 min with 4 CPUs)

    ```
    git worktree add ../spms1-type-2-v0.11.0 type-2-v0.11.0
    sh sim_aliasing/spms1_aliasing.sh --no-spinel ../spms1-type-2-v0.11.0/spms1_type2
    ```

    - Needs a C compiler, python3, and numpy. Tried on Linux


## Results

- v0.13.0 (v0.12.0 in parentheses): a quarter of the saturation of the low pass left at the top of the cutoff (from about Cutoff 115 up),
  so that the Drive adds a little there: the same up to Cutoff 100, and at Drive x1 within 1 dB; at Cutoff 116 and 124 with Drive 100 and 124,
  higher below 5 kHz where it adds the harmonics, up to -61 dB (Pulse at Cutoff 124, Resonance 112, and Drive 124; -73 dB in v0.12.0),
  and lower where it holds the resonant peak down (Saw at Cutoff 124, Resonance 112, and Drive 124: -63 dB, -55 dB in v0.12.0); above 12 kHz
  within 4 dB. v0.12.0 changed only an audio-rate modulation of the cutoff against v0.11.0, and the rest by 3 dB or less below 5 kHz;
  v0.11.0 was about the same as v0.10.0 but where the comparisons below say (against v0.10.0, from the measurement at v0.11.0)
- In short, the aliasing is low enough in almost all cases: -55 dB or lower below 5 kHz (heard the most); the higher values are
  the oscillators' own above 12 kHz, passed by a high cutoff, HP, or BP, or against a very low output; the exceptions are a level past
  the hard limits (Filter 1 driven 6 dB over: -42 dB), the sync at a high note (-51 dB at C8), and an audio-rate modulation of a pitch by a patch
- The oscillators alone, below 5 kHz: -65 dB or lower at C3 to C8 (Saw -68 dB, Pulse 10% -65 dB at C7), and with the sync, more at a high
  note (a fifth up: -58 dB at C7; +19 semitones: -61 dB at C6, -57 dB at C7, -51 dB at C8); above 12 kHz, PolyBLEP keeps less back the higher
  the note (Saw -53 dB at C3 to -37 dB at C8; Pulse 10% and the sync to -33 and -30 dB at C8), as "Ranges worth knowing" says
- The hard limits, below 5 kHz: the output clip of Filter 1 (linear up to 0.75) -62 dB or lower at C3 and -50 dB at A6 and A7 with the peaks
  at 1.0, and -42 to -51 dB driven 6 dB over (Gain 1 x4); the sum of Mixer 2 over 1.0 -57 dB or lower (up to A7)
- The self-oscillation: its 3rd harmonic folding back -88 dB or lower (12-24 kHz, Cutoff 112-114), as it fades out from about
  Cutoff 111 to 115 (f_s / 6 to f_s / 4.8); above that there is no self-oscillation (about -140 dBFS: the values against it look high)
- Audio-rate modulations: of the cutoff, -82 to -69 dB below 5 kHz (v0.11.0 -35 to -23 dB, when the filters read their Mod Ins every fourth
  sample, which folded back the modulator's partials above 6 kHz about 12 kHz); of the pitch, inharmonic, more with the depth (-30 dB at 34),
  as an FM of the pitch, exponential, moves the pitch off the note (an oscillator reads its Pitch Mod Ins every sample). Kept to the LFO and
  the envelopes, or slow sources, both are clean (-84 dB at 4)
- Filter Mode LP, below 5 kHz: -59 dB or lower, the most at Cutoff 100 with Resonance 112 and Drive x1 (Pulse -59 dB, -77 dBFS, the oscillator's own raised by the resonance)
    - The filters add next to nothing by themselves: the sine stays at -78 dB or lower wherever the output is not very low
    - A high Drive is about the same as v0.10.0 or lower, by up to about 9 dB (Saw at Cutoff 116, Resonance 112, and Drive 124:
      -66 dB, v0.10.0 -57 dB), the low pass integrator leaking too
    - A low Cutoff (28), or the sine at Cutoff 64, looks higher (up to -36 dB with Saw, -1 dB with the sine), with any Drive and in v0.10.0 too,
      only as the output is very low (a note far above the cutoff of the fourth order): as it is, the inharmonic part is about -115 dBFS or lower
- 12-24 kHz: the oscillators' own aliasing near the top (PolyBLEP keeps less back there), as it is at a high Cutoff (Saw at Cutoff 124:
  -47 dB, -67 dBFS) and raised by the resonance there (Resonance 112: -29 dB, -50 dBFS), the same with any Drive and in v0.10.0
- Filter Mode HP and BP: below 5 kHz about the same as LP, and as v0.10.0 or lower (HP at Cutoff 124 with Resonance 112 and Drive 124:
  -48 dB, v0.10.0 -41 dB); above 12 kHz, HP and BP at a high Cutoff leave the oscillators' own aliasing as it is
  (Saw HP at Cutoff 124: -8 dB, -55 dBFS, as the harmonics below it are taken out)
- Amp Distortion (ADAA, the same as v0.10.0): the sine -87 dB or lower below 5 kHz with any Distortion; Saw -66 dB at 100 and -55 dB at 124 (-72 dBFS)




### The oscillators alone (the filters open: Cutoff 124, Resonance 4, Drive 4), 0-5 kHz

| Case | C3 | C4 | C5 | C6 | C7 | C8 |
| :-- | --: | --: | --: | --: | --: | --: |
| Saw | -80 / -100 (-80) | -77 / -97 (-77) | -75 / -95 (-75) | -73 / -93 (-73) | -68 / -88 (-68) | -73 / -94 (-73) |
| Pulse (50%) | -81 / -97 (-81) | -79 / -94 (-79) | -75 / -91 (-75) | -78 / -93 (-78) | -67 / -83 (-67) | -76 / -92 (-76) |
| Pulse (10%) | -78 / -98 (-78) | -74 / -94 (-74) | -71 / -91 (-71) | -72 / -92 (-72) | -65 / -86 (-65) | -70 / -93 (-70) |
| Osc 2 Saw, Sync, +7 semitones | -78 / -98 (-78) | -76 / -97 (-76) | -70 / -91 (-70) | -66 / -87 (-66) | -58 / -79 (-58) | -64 / -87 (-64) |
| Osc 2 Saw, Sync, +19 semitones | -75 / -95 (-75) | -71 / -91 (-71) | -67 / -88 (-67) | -61 / -82 (-61) | -57 / -79 (-57) | -51 / -74 (-51) |

### The oscillators alone (the filters open: Cutoff 124, Resonance 4, Drive 4), 12-24 kHz

| Case | C3 | C4 | C5 | C6 | C7 | C8 |
| :-- | --: | --: | --: | --: | --: | --: |
| Saw | -53 / -73 (-53) | -50 / -70 (-50) | -47 / -67 (-47) | -44 / -64 (-44) | -40 / -61 (-40) | -37 / -58 (-37) |
| Pulse (50%) | -55 / -70 (-55) | -52 / -67 (-52) | -49 / -64 (-49) | -46 / -61 (-46) | -42 / -58 (-42) | -43 / -59 (-43) |
| Pulse (10%) | -50 / -70 (-50) | -47 / -67 (-47) | -44 / -64 (-44) | -43 / -63 (-43) | -35 / -56 (-35) | -33 / -56 (-33) |
| Osc 2 Saw, Sync, +7 semitones | -52 / -72 (-52) | -49 / -69 (-49) | -46 / -66 (-46) | -43 / -63 (-43) | -39 / -60 (-39) | -38 / -60 (-38) |
| Osc 2 Saw, Sync, +19 semitones | -48 / -69 (-48) | -45 / -66 (-45) | -42 / -63 (-42) | -38 / -59 (-38) | -34 / -56 (-34) | -30 / -53 (-30) |

### The hard limits (the filters open), 0-5 kHz

| Case | C3 | C4 | C5 | C6 | A6 | A7 |
| :-- | --: | --: | --: | --: | --: | --: |
| Saw at full level, Filter 1 Gain 1 x1 | -80 / -94 (-80) | -77 / -91 (-77) | -75 / -89 (-75) | -73 / -87 (-73) | -69 / -83 (-69) | -66 / -81 (-66) |
| Saw at full level, Filter 1 Gain 1 x2 (the peaks at 1.0) | -62 / -71 (-62) | -58 / -66 (-58) | -55 / -63 (-55) | -52 / -60 (-52) | -50 / -59 (-50) | -50 / -59 (-50) |
| Saw at full level, Filter 1 Gain 1 x4 (6 dB over) | -51 / -57 (-51) | -48 / -54 (-48) | -46 / -51 (-45) | -43 / -49 (-43) | -42 / -48 (-42) | -45 / -51 (-45) |
| Mixer 2 over 1.0 (Osc 1, Osc 2, and the sub at full level) | -65 / -72 (-65) | -66 / -73 (-66) | -65 / -72 (-65) | -62 / -69 (-62) | -60 / -67 (-60) | -57 / -65 (-57) |

### The hard limits (the filters open), 12-24 kHz

| Case | C3 | C4 | C5 | C6 | A6 | A7 |
| :-- | --: | --: | --: | --: | --: | --: |
| Saw at full level, Filter 1 Gain 1 x1 | -53 / -67 (-53) | -50 / -64 (-50) | -47 / -61 (-47) | -44 / -58 (-44) | -41 / -56 (-41) | -38 / -53 (-38) |
| Saw at full level, Filter 1 Gain 1 x2 (the peaks at 1.0) | -51 / -59 (-51) | -50 / -58 (-50) | -47 / -55 (-47) | -44 / -52 (-44) | -42 / -50 (-42) | -39 / -48 (-39) |
| Saw at full level, Filter 1 Gain 1 x4 (6 dB over) | -49 / -54 (-49) | -46 / -51 (-46) | -42 / -48 (-42) | -39 / -45 (-39) | -37 / -43 (-37) | -33 / -39 (-33) |
| Mixer 2 over 1.0 (Osc 1, Osc 2, and the sub at full level) | -52 / -60 (-52) | -53 / -60 (-53) | -52 / -59 (-52) | -49 / -56 (-49) | -48 / -55 (-48) | -43 / -51 (-43) |

### The self-oscillation of Filter 2 (Filter Mode LP, no input), 0-5 kHz

| Cutoff, Resonance | Drive 4 | Drive 124 |
| :-- | --: | --: |
| 96, 120 | -98 / -121 (-98) | -86 / -139 (-86) |
| 96, 124 | -96 / -116 (-96) | -89 / -139 (-89) |
| 104, 120 | -117 / -139 (-117) | -99 / -152 (-99) |
| 104, 124 | -128 / -148 (-128) | -103 / -153 (-103) |
| 108, 120 | -120 / -143 (-120) | -102 / -155 (-102) |
| 108, 124 | -134 / -154 (-134) | -105 / -155 (-105) |
| 110, 120 | -126 / -148 (-126) | -102 / -155 (-102) |
| 110, 124 | -129 / -149 (-129) | -105 / -155 (-105) |
| 112, 120 | -130 / -154 (-128) | -101 / -155 (-101) |
| 112, 124 | -127 / -147 (-126) | -106 / -155 (-105) |
| 114, 120 | -28 / -155 (-27) | -21 / -155 (-21) |
| 114, 124 | -127 / -151 (-128) | -102 / -156 (-102) |
| 116, 120 | -21 / -155 (-21) | -16 / -155 (-16) |
| 116, 124 | -21 / -155 (-21) | -16 / -155 (-16) |
| 120, 120 | -19 / -155 (-19) | -17 / -156 (-17) |
| 120, 124 | -19 / -155 (-19) | -17 / -156 (-17) |
| 124, 120 | -17 / -156 (-17) | -14 / -155 (-14) |
| 124, 124 | -16 / -156 (-16) | -14 / -155 (-14) |

### The self-oscillation of Filter 2 (Filter Mode LP, no input), 12-24 kHz

| Cutoff, Resonance | Drive 4 | Drive 124 |
| :-- | --: | --: |
| 96, 120 | -128 / -150 (-128) | -99 / -152 (-99) |
| 96, 124 | -130 / -149 (-130) | -102 / -152 (-102) |
| 104, 120 | -125 / -147 (-125) | -99 / -152 (-99) |
| 104, 124 | -129 / -149 (-129) | -102 / -152 (-102) |
| 108, 120 | -128 / -150 (-128) | -99 / -152 (-99) |
| 108, 124 | -119 / -139 (-119) | -102 / -152 (-102) |
| 110, 120 | -127 / -150 (-127) | -99 / -152 (-99) |
| 110, 124 | -123 / -143 (-123) | -102 / -152 (-102) |
| 112, 120 | -97 / -121 (-98) | -95 / -149 (-95) |
| 112, 124 | -88 / -108 (-88) | -88 / -138 (-88) |
| 114, 120 | -25 / -152 (-24) | -18 / -152 (-18) |
| 114, 124 | -88 / -111 (-90) | -87 / -141 (-90) |
| 116, 120 | -18 / -152 (-18) | -13 / -152 (-13) |
| 116, 124 | -18 / -152 (-18) | -13 / -152 (-13) |
| 120, 120 | -3 / -139 (-3) | -2 / -141 (-2) |
| 120, 124 | -3 / -139 (-3) | -2 / -141 (-2) |
| 124, 120 | -2 / -142 (-2) | -2 / -143 (-2) |
| 124, 124 | -2 / -142 (-2) | -2 / -143 (-2) |

### Audio-rate modulations (Osc 2 in unison as the modulator; Cutoff 88, Filter 2 Resonance 64; C3 to C5), 0-5 kHz

| Case | Depth 4 | Depth 34 | Depth 64 | Depth 124 |
| :-- | --: | --: | --: | --: |
| Osc 2 on Osc 1 Pitch (Osc Pitch Mod 2 Amt) | -84 / -102 (-84) | -30 / -49 (-30) | -9 / -27 (-9) | -0 / -19 (-0) |
| Osc 2 on Filter 2 Cutoff (Filter Mod 2 Amt) | -84 / -102 (-84) | -82 / -101 (-82) | -78 / -97 (-78) | -69 / -90 (-69) |

### Audio-rate modulations (Osc 2 in unison as the modulator; Cutoff 88, Filter 2 Resonance 64; C3 to C5), 12-24 kHz

| Case | Depth 4 | Depth 34 | Depth 64 | Depth 124 |
| :-- | --: | --: | --: | --: |
| Osc 2 on Osc 1 Pitch (Osc Pitch Mod 2 Amt) | -122 / -140 (-122) | -104 / -122 (-104) | -100 / -119 (-100) | -99 / -118 (-99) |
| Osc 2 on Filter 2 Cutoff (Filter Mod 2 Amt) | -122 / -140 (-122) | -95 / -114 (-95) | -88 / -108 (-88) | -80 / -100 (-80) |

### Filter Mode LP, 0-5 kHz

| Wave, Mode, Cutoff, Resonance | Drive 4 | Drive 52 | Drive 100 | Drive 124 |
| :-- | --: | --: | --: | --: |
| Saw, LP, 28, 4 | -35 / -129 (-35) | -36 / -130 (-36) | -36 / -130 (-36) | -36 / -131 (-36) |
| Saw, LP, 64, 4 | -92 / -114 (-92) | -92 / -114 (-92) | -91 / -116 (-91) | -89 / -118 (-89) |
| Saw, LP, 64, 112 | -92 / -100 (-92) | -92 / -108 (-92) | -92 / -116 (-92) | -91 / -120 (-91) |
| Saw, LP, 100, 4 | -79 / -100 (-79) | -79 / -100 (-79) | -77 / -99 (-77) | -72 / -97 (-72) |
| Saw, LP, 100, 112 | -63 / -82 (-63) | -66 / -85 (-66) | -71 / -95 (-71) | -71 / -97 (-71) |
| Saw, LP, 116, 4 | -75 / -95 (-75) | -75 / -95 (-75) | -73 / -94 (-75) | -68 / -89 (-73) |
| Saw, LP, 116, 112 | -77 / -97 (-77) | -76 / -97 (-77) | -76 / -99 (-78) | -66 / -90 (-70) |
| Saw, LP, 124, 4 | -75 / -95 (-75) | -74 / -95 (-75) | -71 / -91 (-75) | -66 / -87 (-75) |
| Saw, LP, 124, 112 | -77 / -98 (-77) | -75 / -96 (-75) | -66 / -88 (-61) | -63 / -86 (-55) |
| Pulse (50%), LP, 28, 4 | -41 / -128 (-41) | -41 / -129 (-41) | -42 / -131 (-42) | -43 / -132 (-43) |
| Pulse (50%), LP, 64, 4 | -92 / -108 (-92) | -92 / -109 (-92) | -92 / -112 (-92) | -90 / -116 (-90) |
| Pulse (50%), LP, 64, 112 | -92 / -98 (-92) | -92 / -106 (-92) | -92 / -113 (-92) | -91 / -117 (-91) |
| Pulse (50%), LP, 100, 4 | -81 / -96 (-81) | -81 / -96 (-81) | -77 / -95 (-77) | -71 / -93 (-71) |
| Pulse (50%), LP, 100, 112 | -59 / -77 (-59) | -66 / -83 (-66) | -72 / -92 (-72) | -70 / -93 (-70) |
| Pulse (50%), LP, 116, 4 | -75 / -91 (-76) | -75 / -91 (-76) | -74 / -90 (-76) | -69 / -86 (-75) |
| Pulse (50%), LP, 116, 112 | -75 / -93 (-75) | -75 / -93 (-75) | -73 / -91 (-75) | -65 / -84 (-75) |
| Pulse (50%), LP, 124, 4 | -75 / -91 (-75) | -75 / -91 (-75) | -72 / -88 (-75) | -67 / -83 (-75) |
| Pulse (50%), LP, 124, 112 | -75 / -94 (-75) | -75 / -93 (-75) | -72 / -90 (-75) | -61 / -80 (-73) |
| Sine (Sub), LP, 28, 4 | -2 / -130 (-2) | -1 / -130 (-1) | -1 / -130 (-1) | -1 / -130 (-1) |
| Sine (Sub), LP, 64, 4 | -51 / -115 (-51) | -51 / -115 (-51) | -51 / -118 (-51) | -51 / -118 (-51) |
| Sine (Sub), LP, 64, 112 | -92 / -99 (-92) | -92 / -107 (-92) | -92 / -115 (-92) | -92 / -120 (-92) |
| Sine (Sub), LP, 100, 4 | -91 / -110 (-91) | -91 / -110 (-91) | -91 / -112 (-91) | -90 / -114 (-90) |
| Sine (Sub), LP, 100, 112 | -78 / -97 (-78) | -79 / -98 (-79) | -88 / -109 (-88) | -90 / -113 (-90) |
| Sine (Sub), LP, 116, 4 | -90 / -109 (-90) | -90 / -109 (-90) | -90 / -109 (-90) | -90 / -109 (-90) |
| Sine (Sub), LP, 116, 112 | -90 / -111 (-90) | -90 / -111 (-90) | -90 / -111 (-90) | -90 / -112 (-90) |
| Sine (Sub), LP, 124, 4 | -90 / -109 (-90) | -90 / -109 (-90) | -90 / -109 (-90) | -90 / -109 (-90) |
| Sine (Sub), LP, 124, 112 | -90 / -112 (-90) | -90 / -112 (-90) | -90 / -112 (-90) | -90 / -112 (-90) |

### Filter Mode LP, 12-24 kHz

| Wave, Mode, Cutoff, Resonance | Drive 4 | Drive 52 | Drive 100 | Drive 124 |
| :-- | --: | --: | --: | --: |
| Saw, LP, 28, 4 | -55 / -149 (-55) | -55 / -149 (-55) | -55 / -149 (-55) | -55 / -149 (-55) |
| Saw, LP, 64, 4 | -120 / -147 (-120) | -120 / -147 (-120) | -119 / -148 (-119) | -117 / -149 (-117) |
| Saw, LP, 64, 112 | -114 / -122 (-114) | -125 / -143 (-125) | -123 / -148 (-123) | -119 / -149 (-119) |
| Saw, LP, 100, 4 | -99 / -120 (-99) | -99 / -120 (-99) | -98 / -120 (-98) | -97 / -121 (-97) |
| Saw, LP, 100, 112 | -108 / -122 (-108) | -104 / -122 (-104) | -97 / -120 (-97) | -84 / -110 (-84) |
| Saw, LP, 116, 4 | -64 / -84 (-64) | -64 / -84 (-64) | -63 / -84 (-64) | -62 / -83 (-64) |
| Saw, LP, 116, 112 | -60 / -80 (-60) | -59 / -80 (-60) | -56 / -78 (-57) | -60 / -84 (-56) |
| Saw, LP, 124, 4 | -47 / -67 (-47) | -47 / -67 (-47) | -47 / -68 (-47) | -47 / -68 (-47) |
| Saw, LP, 124, 112 | -29 / -50 (-29) | -29 / -51 (-29) | -30 / -53 (-29) | -34 / -58 (-30) |
| Pulse (50%), LP, 28, 4 | -61 / -149 (-61) | -61 / -149 (-61) | -61 / -149 (-61) | -61 / -149 (-61) |
| Pulse (50%), LP, 64, 4 | -125 / -143 (-125) | -124 / -143 (-124) | -122 / -146 (-122) | -119 / -148 (-119) |
| Pulse (50%), LP, 64, 112 | -96 / -102 (-96) | -126 / -141 (-126) | -124 / -146 (-124) | -120 / -148 (-120) |
| Pulse (50%), LP, 100, 4 | -102 / -118 (-102) | -102 / -118 (-102) | -100 / -118 (-100) | -97 / -119 (-97) |
| Pulse (50%), LP, 100, 112 | -103 / -120 (-103) | -102 / -120 (-102) | -96 / -116 (-96) | -81 / -104 (-81) |
| Pulse (50%), LP, 116, 4 | -66 / -82 (-66) | -66 / -82 (-66) | -66 / -81 (-66) | -64 / -81 (-66) |
| Pulse (50%), LP, 116, 112 | -60 / -78 (-60) | -60 / -78 (-60) | -60 / -78 (-61) | -60 / -80 (-60) |
| Pulse (50%), LP, 124, 4 | -49 / -64 (-49) | -49 / -64 (-49) | -49 / -65 (-49) | -49 / -65 (-49) |
| Pulse (50%), LP, 124, 112 | -29 / -47 (-29) | -30 / -48 (-29) | -30 / -49 (-29) | -32 / -51 (-31) |
| Sine (Sub), LP, 28, 4 | -22 / -149 (-22) | -22 / -150 (-22) | -23 / -149 (-23) | -23 / -149 (-23) |
| Sine (Sub), LP, 64, 4 | -83 / -146 (-83) | -83 / -146 (-83) | -83 / -148 (-83) | -83 / -149 (-83) |
| Sine (Sub), LP, 64, 112 | -100 / -107 (-100) | -127 / -146 (-127) | -125 / -147 (-125) | -121 / -148 (-121) |
| Sine (Sub), LP, 100, 4 | -129 / -147 (-129) | -128 / -147 (-128) | -127 / -148 (-127) | -124 / -148 (-124) |
| Sine (Sub), LP, 100, 112 | -126 / -145 (-126) | -126 / -146 (-126) | -125 / -146 (-125) | -92 / -116 (-92) |
| Sine (Sub), LP, 116, 4 | -103 / -121 (-103) | -103 / -121 (-103) | -102 / -121 (-103) | -101 / -121 (-103) |
| Sine (Sub), LP, 116, 112 | -94 / -115 (-94) | -94 / -115 (-94) | -93 / -114 (-94) | -92 / -114 (-94) |
| Sine (Sub), LP, 124, 4 | -90 / -108 (-90) | -90 / -108 (-90) | -90 / -109 (-90) | -89 / -109 (-90) |
| Sine (Sub), LP, 124, 112 | -65 / -86 (-65) | -65 / -86 (-65) | -67 / -89 (-65) | -71 / -93 (-65) |

### Filter Mode HP and BP, 0-5 kHz

| Wave, Mode, Cutoff, Resonance | Drive 4 | Drive 52 | Drive 100 | Drive 124 |
| :-- | --: | --: | --: | --: |
| Saw, HP, 100, 4 | -66 / -101 (-66) | -66 / -101 (-66) | -65 / -101 (-65) | -63 / -99 (-63) |
| Saw, HP, 100, 112 | -60 / -82 (-60) | -60 / -84 (-60) | -59 / -88 (-59) | -59 / -91 (-59) |
| Saw, HP, 124, 4 | -106 / -154 (-106) | -99 / -147 (-99) | -88 / -136 (-88) | -80 / -128 (-81) |
| Saw, HP, 124, 112 | -98 / -123 (-98) | -76 / -102 (-76) | -56 / -84 (-56) | -48 / -78 (-48) |
| Saw, BP, 100, 4 | -64 / -101 (-64) | -64 / -102 (-64) | -64 / -103 (-64) | -64 / -104 (-64) |
| Saw, BP, 100, 112 | -60 / -82 (-60) | -60 / -85 (-60) | -61 / -91 (-61) | -62 / -96 (-62) |
| Saw, BP, 124, 4 | -78 / -128 (-78) | -77 / -128 (-78) | -75 / -126 (-78) | -71 / -121 (-78) |
| Saw, BP, 124, 112 | -100 / -130 (-100) | -91 / -116 (-98) | -71 / -98 (-78) | -62 / -92 (-70) |

### Filter Mode HP and BP, 12-24 kHz

| Wave, Mode, Cutoff, Resonance | Drive 4 | Drive 52 | Drive 100 | Drive 124 |
| :-- | --: | --: | --: | --: |
| Saw, HP, 100, 4 | -21 / -55 (-21) | -21 / -55 (-21) | -20 / -55 (-20) | -19 / -55 (-19) |
| Saw, HP, 100, 112 | -42 / -58 (-42) | -39 / -58 (-39) | -31 / -58 (-31) | -27 / -58 (-27) |
| Saw, HP, 124, 4 | -8 / -55 (-8) | -8 / -55 (-8) | -8 / -55 (-8) | -8 / -55 (-8) |
| Saw, HP, 124, 112 | -16 / -50 (-16) | -16 / -50 (-16) | -17 / -51 (-16) | -18 / -52 (-17) |
| Saw, BP, 100, 4 | -55 / -93 (-55) | -55 / -93 (-55) | -54 / -93 (-54) | -53 / -93 (-53) |
| Saw, BP, 100, 112 | -80 / -96 (-80) | -76 / -96 (-76) | -68 / -95 (-68) | -61 / -95 (-61) |
| Saw, BP, 124, 4 | -18 / -68 (-18) | -18 / -68 (-18) | -18 / -68 (-18) | -19 / -68 (-18) |
| Saw, BP, 124, 112 | -16 / -51 (-16) | -16 / -51 (-16) | -17 / -52 (-17) | -18 / -54 (-17) |

### Amp Distortion (Filter Mode LP, Cutoff 124, Resonance 4, Drive 4), 0-5 kHz

| Wave | Distortion 4 | Distortion 52 | Distortion 100 | Distortion 124 |
| :-- | --: | --: | --: | --: |
| Saw | -75 / -95 (-75) | -75 / -94 (-75) | -66 / -85 (-66) | -55 / -72 (-55) |
| Sine (Sub) | -90 / -109 (-90) | -90 / -108 (-90) | -90 / -108 (-90) | -87 / -103 (-87) |

### Amp Distortion (Filter Mode LP, Cutoff 124, Resonance 4, Drive 4), 12-24 kHz

| Wave | Distortion 4 | Distortion 52 | Distortion 100 | Distortion 124 |
| :-- | --: | --: | --: | --: |
| Saw | -47 / -67 (-47) | -50 / -69 (-50) | -53 / -72 (-53) | -48 / -65 (-48) |
| Sine (Sub) | -90 / -108 (-90) | -93 / -110 (-93) | -76 / -94 (-76) | -61 / -78 (-61) |
