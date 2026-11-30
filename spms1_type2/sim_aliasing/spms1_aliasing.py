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

def cutoff_freq(cutoff):
    return 440.0 * 2.0 ** ((cutoff + 8 - 69) / 12)  # MIDI note 12 at CC 4, a semitone a value

def note_freq(note):
    return 440.0 * 2.0 ** ((note - 69) / 12)

def render(binary, ccs, note):
    with tempfile.TemporaryDirectory() as d:
        score = os.path.join(d, "score.txt"); out = os.path.join(d, "out.wav")
        with open(score, "w") as f:
            f.write("0.0 " + " ".join("B0 %02X %02X" % cc for cc in ccs) + "\n")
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
    f0_note = note_freq(note - 12) if (42, 4) in ccs else note_freq(note)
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
    with ProcessPoolExecutor() as ex:
        results = list(ex.map(measure, [job for _, job in keyed], chunksize=4))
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
