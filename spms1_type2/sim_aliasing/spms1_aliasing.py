# Measures the aliasing of SPMS-1 (type-2) with sim_render, the offline render of the Spinel output (the synth as the
# device runs it): renders single notes of the default patch, set by CCs, and measures the inharmonic part of the output,
# and prints the tables of README.md
#
#   python3 sim_aliasing/spms1_aliasing.py RENDER [RENDER_OF_ANOTHER_VERSION]
#
# The inharmonic part: the power out of the harmonics (+-8 bins of each, the 4-term Blackman-Harris window, 65536
# points, 0.73 Hz a bin) and above 20 Hz, in the bands 0-5 kHz and 12-24 kHz, against the whole output (dB) and as
# it is (dBFS, 0 dBFS a full-scale sine); the worst of the notes for each. The fundamental is found from the spectrum
# (within +-0.5% of the note, refined by the peaks of the harmonics), as the tuning may differ a little. With another
# version, its values against the whole output are shown in parentheses. Needs numpy
import itertools, os, subprocess, sys, tempfile, wave
from concurrent.futures import ProcessPoolExecutor
import numpy as np

# The default patch, made steady: Osc 2, the sub and the noise out (Mixer 2 Level 2-4), the filters' envelope off
# (Filter Mod 1 Amt), the amp on EG 2 (Amp Mod 1/2 Mix: an organ's envelope, full while held), and no chorus or delay
STEADY = [(20, 4), (21, 4), (23, 4), (24, 4), (36, 124), (93, 4), (94, 4)]
# Waves: name, CCs, notes. The sine is Osc 1's sub (an octave down), with Osc 1 itself out, at the level of Osc 1
SAW = ("Saw", [(102, 4)], [48, 60, 72])
PULSE = ("Pulse (50%)", [(102, 124), (47, 64)], [48, 60, 72])
SINE = ("Sine (Sub)", [(42, 4), (21, 64)], [72, 84, 96, 108])
DRIVES = [4, 52, 100, 124]  # x1, x4, x16, x32
BANDS = [(0, 5000), (12000, 24000)]

# Sections: title, waves, Filter Modes (CC#39), Cutoffs (CC#74), Filter 2 Resonances (CC#71), Filter Drives (CC#31),
# and Amp Distortions (CC#95, the columns if more than one)
SECTIONS = [
    ("Filter Mode LP", [SAW, PULSE, SINE], [("LP", 4)], [28, 64, 100, 116, 124], [4, 112], DRIVES, [4]),
    ("Filter Mode HP and BP", [SAW], [("HP", 64), ("BP", 94)], [100, 124], [4, 112], DRIVES, [4]),
    ("Amp Distortion (Filter Mode LP, Cutoff 124, Resonance 4, Drive 4)", [SAW, SINE], [("LP", 4)], [124], [4], [4],
     [4, 52, 100, 124]),
]

# The oscillators alone (the filters open: Cutoff 124, Resonance 4, Drive 4), a column a note: name, CCs
OPEN = [(74, 124), (71, 4), (31, 4), (39, 4), (95, 4)]
OSC_WAVES = [
    ("Saw", [(102, 4)]),
    ("Pulse (50%)", [(102, 124), (47, 64)]),
    ("Pulse (10%)", [(102, 124), (47, 16)]),
    # Osc 2 alone (Saw), synced to Osc 1, a fifth or an octave and a fifth up (Osc 2 Pitch Coarse)
    ("Osc 2 Saw, Sync, +7 semitones", [(42, 4), (20, 64), (104, 4), (112, 124), (85, 71), (76, 64)]),
    ("Osc 2 Saw, Sync, +19 semitones", [(42, 4), (20, 64), (104, 4), (112, 124), (85, 83), (76, 64)]),
]
OSC_NOTES = [48, 60, 72, 84, 96, 108]

# The hard limits: Saw at full level (Mixer 2 Level 1 at 124, 0.5) into Filter 1 at Gain 1 x1, x2 (the peaks at 1.0), and x4
# (2.0, 6 dB over), set by NRPN (category 4, Filter 1 Gain 1, which has no CC), with the filters open; and the sum of
# Mixer 2 over 1.0 (Osc 1 and Osc 2 in unison and the sub, all at full level: up to 1.5)
NRPN_FILTER_1_GAIN_1 = lambda v: [(99, 116), (98, 69), (6, v), (101, 127), (100, 127)]
UNISON = [(85, 64), (76, 64)]
LIMIT_CASES = [
    ("Saw at full level, Filter 1 Gain 1 x1", [(102, 4), (42, 124)] + NRPN_FILTER_1_GAIN_1(64)),
    ("Saw at full level, Filter 1 Gain 1 x2 (the peaks at 1.0)", [(102, 4), (42, 124)] + NRPN_FILTER_1_GAIN_1(89)),
    ("Saw at full level, Filter 1 Gain 1 x4 (6 dB over)", [(102, 4), (42, 124)] + NRPN_FILTER_1_GAIN_1(124)),
    ("Mixer 2 over 1.0 (Osc 1, Osc 2, and the sub at full level)", [(102, 4), (104, 4), (42, 124), (20, 124), (21, 124)] + UNISON),
]
LIMIT_NOTES = [48, 60, 72, 84, 93, 105]
NOTE_NAMES = {48: "C3", 60: "C4", 72: "C5", 84: "C6", 93: "A6", 96: "C7", 105: "A7", 108: "C8"}

# The self-oscillation of Filter 2 (Resonance 120 and 124) at the Cutoffs, with no input (Mixer 2 Level 1 at 4), against the
# self-oscillation: out of its harmonics (+-8 bins) and above 50 Hz
SELF_OSC_CUTOFFS = [96, 104, 108, 110, 112, 114, 116, 120, 124]
SELF_OSC_RESONANCES = [120, 124]
SELF_OSC_DRIVES = [4, 124]
SILENT = [(42, 4), (74, 124), (71, 4), (31, 4), (39, 4), (95, 4)]

# Audio-rate modulations (patches, by NRPN), Osc 2 (Saw) in unison with Osc 1 and not heard, as the modulator, so that the
# sound stays harmonic: Osc 2 on Osc 1 Pitch Mod 2 In (an FM of the oscillator, by the depth of Osc Pitch Mod 2 Amt, CC#13,
# Pol +0.2: 1.0 a semitone... up to an octave either way at 124), and on Filter 2 Mod 2 In (the cutoff, by Filter Mod 2 Amt,
# CC#25, Pol +0.2: up to 12 semitones either way at 124), the other ends of those (Osc 2 Pitch Mod 2 In and Filter 1 Mod 2 In)
# taken off the LFO; Cutoff 88 (about 1 kHz), Filter 2 Resonance 64 (the default), Drive 4
NRPN_INPUT = lambda entry, signal: [(99, 113), (98, entry), (6, signal), (101, 127), (100, 127)]
MOD_BASE = [(102, 4), (104, 4), (20, 4), (85, 64), (76, 64), (74, 88), (71, 64), (31, 4), (39, 4), (95, 4)]
MOD_CASES = [
    ("Osc 2 on Osc 1 Pitch (Osc Pitch Mod 2 Amt)", 13, NRPN_INPUT(14, 60) + NRPN_INPUT(19, 0)),
    ("Osc 2 on Filter 2 Cutoff (Filter Mod 2 Amt)", 25, NRPN_INPUT(36, 60) + NRPN_INPUT(31, 0)),
]
MOD_DEPTHS = [4, 34, 64, 124]
MOD_NOTES = [48, 60, 72]

def cutoff_freq(cutoff):
    return 440.0 * 2.0 ** ((cutoff + 8 - 69) / 12)  # MIDI note 12 at CC 4, a semitone a value

def note_freq(note):
    return 440.0 * 2.0 ** ((note - 69) / 12)

def render(binary, ccs, note):
    with tempfile.TemporaryDirectory() as d:
        score = os.path.join(d, "score.txt"); out = os.path.join(d, "out.wav")
        with open(score, "w") as f:
            f.writelines("0.0 B0 %02X %02X\n" % cc for cc in ccs)  # a line each (a line of the score holds a few)
            f.write("0.5 90 %02X 64\n" % note)
        subprocess.run([binary, "--score", score, "--seconds", "3", "--out", out], capture_output=True, check=True)
        with wave.open(out) as w:
            raw = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    v = raw[:, 0] | (raw[:, 1] << 8) | (raw[:, 2] << 16)
    v = np.where(v >= 1 << 23, v - (1 << 24), v) / float(1 << 23)
    return v[0::2][72000:72000 + 65536]  # the left, from 1.5 s (1 s after the note on)

def measure(job):
    binary, ccs, note = job
    x = render(binary, ccs, note)
    n = np.arange(len(x)); t = 2 * np.pi * n / len(x)
    window = 0.35875 - 0.48829 * np.cos(t) + 0.14128 * np.cos(2 * t) - 0.01168 * np.cos(3 * t)
    power = np.abs(np.fft.rfft((x - x.mean()) * window)) ** 2
    df = 48000 / len(x)
    f0_note = note_freq(note - 12) if dict(ccs).get(21, 4) > 4 else note_freq(note)  # with the sub (Mixer 2 Level 3): an octave down
    best = (-1.0, f0_note)
    for f0 in np.linspace(f0_note * 0.995, f0_note * 1.005, 2001):
        k = np.arange(1, int(24000 // f0) + 1)
        s = power[np.round(k * f0 / df).astype(int)].sum()
        if s > best[0]: best = (s, f0)
    # Refined by the peaks of the strong harmonics (interpolated), as the high harmonics need it within a bin
    num = den = 0.0
    for k in range(1, int(24000 // best[1]) + 1):
        c = int(round(k * best[1] / df)); lo = max(1, c - 12); i = lo + int(np.argmax(power[lo:c + 13]))
        if power[i] < power.sum() * 1e-8 or i + 1 >= len(power): continue
        a, b, g = np.log(power[i - 1] + 1e-300), np.log(power[i]), np.log(power[i + 1] + 1e-300)
        num += k * (i + 0.5 * (a - g) / (a - 2 * b + g)) * df * power[i]; den += k * k * power[i]
    f0 = num / den if den > 0 else best[1]
    mask = np.ones(len(power), bool); mask[:int(20 / df) + 1] = False
    for k in range(1, int(24000 // f0) + 1):
        c = int(round(k * f0 / df)); mask[max(0, c - 8):c + 9] = False
    f = np.arange(len(power)) * df
    level = 10 * np.log10(np.mean((x - x.mean()) ** 2) / 0.5 + 1e-30)
    result = []
    for lo, hi in BANDS:
        relative = 10 * np.log10(power[mask & (f >= lo) & (f < hi)].sum() / power.sum() + 1e-30)
        result.append((relative, relative + level))
    return result

def measure_self_osc(job):
    binary, ccs, note = job
    x = render(binary, ccs, note)
    n = np.arange(len(x)); t = 2 * np.pi * n / len(x)
    window = 0.35875 - 0.48829 * np.cos(t) + 0.14128 * np.cos(2 * t) - 0.01168 * np.cos(3 * t)
    power = np.abs(np.fft.rfft((x - x.mean()) * window)) ** 2
    df = 48000 / len(x)
    f = np.arange(len(power)) * df
    power[f < 50] = 0.0
    i = int(np.argmax(power))
    a, b, g = np.log(power[i - 1] + 1e-300), np.log(power[i]), np.log(power[i + 1] + 1e-300)
    fs = (i + 0.5 * (a - g) / (a - 2 * b + g)) * df
    mask = f >= 50
    for k in range(1, int(24000 // fs) + 1):
        c = int(round(k * fs / df)); mask[max(0, c - 8):c + 9] = False
    level = 10 * np.log10(power.sum() / (np.sum(window ** 2) * len(x) * 0.5) + 1e-30)
    result = []
    for lo, hi in BANDS:
        relative = 10 * np.log10(power[mask & (f >= lo) & (f < hi)].sum() / (power.sum() + 1e-300) + 1e-30)
        result.append((relative, relative + level))
    return result

def measure_any(job):
    return measure_self_osc(job[1]) if job[0] else measure(job[1])

def skipped(f0, cutoff, resonance):
    # A note far above the cutoff (about an octave or more) with a high Resonance leaves the resonance ringing at the
    # cutoff (not the aliasing, and not harmonic): left out
    return resonance >= 112 and f0 >= 1.9 * cutoff_freq(cutoff)

def jobs_of(binary, section):
    _, waves, modes, cutoffs, resonances, drives, distortions = section
    for (name, wave_ccs, notes) in waves:
        for (mode_name, mode), c, r, d, x, n in itertools.product(modes, cutoffs, resonances, drives, distortions, notes):
            f0 = note_freq(n - 12) if name.startswith("Sine") else note_freq(n)
            if skipped(f0, c, r): continue
            ccs = STEADY + wave_ccs + [(39, mode), (74, c), (71, r), (31, d), (95, x)]
            yield (name, mode_name, c, r, d, x), (binary, ccs, n)

def run(binary):
    keyed = [kj for section in SECTIONS for kj in jobs_of(binary, section)]
    keyed += [(("Osc", name, n), (binary, STEADY + OPEN + ccs, n)) for (name, ccs) in OSC_WAVES for n in OSC_NOTES]
    keyed += [(("Limit", name, n), (binary, STEADY + OPEN + ccs, n)) for (name, ccs) in LIMIT_CASES for n in LIMIT_NOTES]
    keyed += [(("Mod", name, depth), (binary, STEADY + MOD_BASE + ccs + [(cc, depth)], n))
              for (name, cc, ccs) in MOD_CASES for depth in MOD_DEPTHS for n in MOD_NOTES]
    keyed = [(key, (False, job)) for key, job in keyed]
    keyed += [(("Self-osc", c, r, d), (True, (binary, STEADY + SILENT + [(74, c), (71, r), (31, d)], 60)))
              for c in SELF_OSC_CUTOFFS for r in SELF_OSC_RESONANCES for d in SELF_OSC_DRIVES]
    with ProcessPoolExecutor() as ex:
        results = list(ex.map(measure_any, [job for _, job in keyed], chunksize=4))
    table = {}
    for (key, _), values in zip(keyed, results):
        worst = table.get(key, [(-999.0, -999.0)] * len(BANDS))
        table[key] = [(max(a[0], b[0]), max(a[1], b[1])) for a, b in zip(worst, values)]
    return table

def cell(table, other, key, band):
    if key not in table: return "-"
    relative, absolute = table[key][band]
    text = "%.0f / %.0f" % (relative, absolute)
    if other is not None and key in other: text += " (%.0f)" % other[key][band][0]
    return text

def main():
    table = run(sys.argv[1])
    other = run(sys.argv[2]) if len(sys.argv) > 2 else None
    for title, kind, cases, notes in [("The oscillators alone (the filters open: Cutoff 124, Resonance 4, Drive 4)", "Osc", OSC_WAVES, OSC_NOTES),
                                      ("The hard limits (the filters open)", "Limit", LIMIT_CASES, LIMIT_NOTES)]:
        for band, (lo, hi) in enumerate(BANDS):
            print("\n### %s, %g-%g kHz\n" % (title, lo / 1000, hi / 1000))
            print("| Case | " + " | ".join(NOTE_NAMES[n] for n in notes) + " |")
            print("| :-- | " + " | ".join("--:" for _ in notes) + " |")
            for (name, _) in cases:
                print("| %s | " % name + " | ".join(cell(table, other, (kind, name, n), band) for n in notes) + " |")
    for band, (lo, hi) in enumerate(BANDS):
        print("\n### The self-oscillation of Filter 2 (Filter Mode LP, no input), %g-%g kHz\n" % (lo / 1000, hi / 1000))
        print("| Cutoff, Resonance | " + " | ".join("Drive %d" % d for d in SELF_OSC_DRIVES) + " |")
        print("| :-- | " + " | ".join("--:" for _ in SELF_OSC_DRIVES) + " |")
        for c in SELF_OSC_CUTOFFS:
            for r in SELF_OSC_RESONANCES:
                print("| %d, %d | " % (c, r) + " | ".join(cell(table, other, ("Self-osc", c, r, d), band) for d in SELF_OSC_DRIVES) + " |")
    for band, (lo, hi) in enumerate(BANDS):
        print("\n### Audio-rate modulations (Osc 2 in unison as the modulator; Cutoff 88, Filter 2 Resonance 64; C3 to C5), %g-%g kHz\n" % (lo / 1000, hi / 1000))
        print("| Case | " + " | ".join("Depth %d" % x for x in MOD_DEPTHS) + " |")
        print("| :-- | " + " | ".join("--:" for _ in MOD_DEPTHS) + " |")
        for (name, _, _) in MOD_CASES:
            print("| %s | " % name + " | ".join(cell(table, other, ("Mod", name, x), band) for x in MOD_DEPTHS) + " |")
    for section in SECTIONS:
        title, waves, modes, cutoffs, resonances, drives, distortions = section
        for band, (lo, hi) in enumerate(BANDS):
            print("\n### %s, %g-%g kHz\n" % (title, lo / 1000, hi / 1000))
            if len(distortions) > 1:
                print("| Wave | " + " | ".join("Distortion %d" % x for x in distortions) + " |")
                print("| :-- | " + " | ".join("--:" for _ in distortions) + " |")
                for (name, *_) in waves:
                    print("| %s | " % name + " | ".join(cell(table, other, (name, "LP", 124, 4, 4, x), band) for x in distortions) + " |")
                continue
            print("| Wave, Mode, Cutoff, Resonance | " + " | ".join("Drive %d" % d for d in drives) + " |")
            print("| :-- | " + " | ".join("--:" for _ in drives) + " |")
            for (name, *_), (mode_name, _), c, r in itertools.product(waves, modes, cutoffs, resonances):
                keys = [(name, mode_name, c, r, d, 4) for d in drives]
                if all(k not in table for k in keys): continue
                print("| %s, %s, %d, %d | " % (name, mode_name, c, r) + " | ".join(cell(table, other, k, band) for k in keys) + " |")

if __name__ == "__main__":
    main()
