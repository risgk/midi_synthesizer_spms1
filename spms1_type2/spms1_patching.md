MIDI Synthesizer SPMS-1 (type-2): Patching
==========================================

- [README](./README.md) / [日本語版](./spms1_patching.ja.md)


## The run order

Every module is in it: Pitch 1 first, so that every module after it reads the note in the same
sample, then the modulation sources -- the envelopes ahead of the LFO, so that the LFO's Mod Ins can
read them in the same sample, as a vibrato fading in with an envelope does -- Mixer 1 between them and the oscillators, Noise 1 after the oscillators, as it is mostly a sound of its own (a modulation
taking it is a sample late, which it does not hear), Mixer 2 between them and the filters, the two
filters one after the other, and the chorus and the delay last:

1. Pitch 1
2. EG 1
3. EG 2
4. LFO 1
5. Mixer 1
6. Osc 1
7. Osc 2
8. Noise 1
9. Mixer 2
10. Filter 1
11. Filter 2
12. Amp 1
13. Chorus 1
14. Delay 1

Mixer 1 has nothing routed to it, so it costs its slot every sample and changes nothing until
a patch gives it something. Where it sits is what it buys: a module sees the current sample's
value only from something ahead of it in this order, and last sample's from anything behind.
Mixer 1 can reach the envelopes and the LFO, and the oscillators, the filters and the amp can reach
Mixer 1. Pitch 1 comes before them all, so that every module reads the note in the same sample:
the oscillators and the filters, and a modulation source that follows the keys. A modulation of
Pitch 1 itself -- a bend from the LFO through Bend In, say -- is then a sample late, which it does
not hear. Mixer 2 sits between the oscillators and the filters, where it gathers the
audio. Filter 1 feeds Filter 2 in the same sample, and Filter 2 the amp; Mixer 2 also reaches
Filter 2, and Filter 1 the amp, at a gain of 0.0, so that the filters can be set side by side.

A mixer is what lets two of anything meet, and what makes a signal that runs one way, such as the
envelope, swing both ways. See the examples below.

## Modules

### Filter 1 and Filter 2

Two filters of the same kind, in series by default, Filter 1 into Filter 2 into Amp 1, as one low
pass of the fourth order (24 dB/oct). The default patch wires them for parallel too, at a gain of
0.0: Mixer 2 on Filter 2's Audio In 1 (Filter 1 being on its Audio In 2) and Filter 1 on Amp 1's
Audio In 1 (Filter 2 being on its Audio In 2). Turning Filter 2 Gain 1 and Amp 1 Gain 1 up and
Filter 2 Gain 2 down sets them side by side, each on the oscillators, with no rewiring.

The two take the same CCs and power-up values, so each of
those CCs moves both, but for the Resonance: Filter 2's, on CC#71, powers up at value 64, Q 4.0, and
Filter 1's, with no CC, at its bottom, value 4, Q 0.71, so that the resonant peak is Filter 2's alone
rather than the two of them together. Either can be set apart from the other, by NRPN or by a CC of its own (see Patch Editing below).

The factory programs #10, HP-LP Lead, and #11, Fat HP-LP Lead, do so, with the same wiring: Filter 1 is a high pass of the
second order (12 dB/oct), Mode at value 64, and Filter 2 a low pass of the second order. Filter 1 has CCs of its own:

|  | Filter 2, low pass | Filter 1, high pass |
| --- | --- | --- |
| Mode | CC#39 | CC#116 |
| Cutoff | CC#74 | CC#48 |
| Resonance | CC#71 | CC#49 |
| Drive | CC#31 | CC#41 |
| Pitch Amt | CC#9 | CC#114 |
| Mod 1 Amt (EG 1) | CC#24 | CC#50 |
| Mod 1 Pol | CC#117 | CC#83 |
| Mod 2 Amt (LFO 1) | CC#25 | CC#51 |

The high pass starts at its lowest cutoff, about 16 Hz, where it takes almost nothing away, and neither EG 1 nor the
note moves it. To have it follow the note as the low pass does, turn both Pitch Amts up.

Each takes two audio inputs, Audio In 1 and Audio In 2, and sums them, each after its own gain,
Gain 1 and Gain 2, which follow the resonance among its parameters, with no CC. A gain is squared and taken four times,
as Amp 1's are: unity at value 64, where they power up but for Filter 1 Gain 2 and Filter 2 Gain 1,
at value 4, silent, and 12 dB up at value 124, which drives the filter harder. Filter 1's Audio In 2
is unrouted by default, so a second source, such as the noise, can be brought in with no mixer,
its Gain 2 turned up.

Each filter is a zero-delay feedback state variable filter. The band pass integrator leaks, more and more as the
band pass bends into a soft clip curve, and that is what holds the resonance down; at small levels
the leak is next to nothing, so the pass band passes nearly clean. The loop equation, leak
included, is solved every sample by the one-step Newton method from the linear solution, which
lands almost on the root. The leak's rate is fixed in time, so the sound does not change with the
sample rate. The soft clip's ceiling is 8.0 and its bias 1/4 (4.0 and 1/8 before v0.11.0), so the
resonance of a loud input stands out more; the output level by the resonance, -0.85 dB an octave of Q
from Q 5.7 up, and 2 dB more just below the self-oscillation, keeps it about as loud. The low pass
integrator leaks too (since v0.11.0), by the same curve at a step in proportion to the cutoff (4 * g,
0.5 at most, from about 1.9 kHz, value 86, up; faded down to a quarter at a high cutoff as the self-oscillation fades out), next to nothing until Drive brings
it in; both states have a clamp at 16 as a guard that ordinary use never reaches. The output clip comes
last. At the top of the resonance dial k turns negative and the loop oscillates, as loud as before
v0.11.0 (twice as high in the loop, taken back down on the output), so an input is about 6 dB lower
against it.

Drive, on CC#31 for both filters, brings the leaks' ceiling down, from x1 at value 4, where it powers up and the
filter is as it was, to x32 at value 124, 6 dB every 24 values. That is the same as driving the
loop that much harder and taking what leaves it down by as much ahead of the output clip: the low
pass saturates (since v0.11.0), the 3rd harmonic from about value 28 and the 2nd about 6 to 12 dB
below it (since v0.12.0; as much as the 3rd from about 52 in v0.11.0), as the biases of the leaks grow
with the Drive, and the resonance runs into the leak sooner and saturates, with its even harmonics,
while the level stays about the same (lower as it saturates) and the output clip stays where it is.
The low pass saturates about the same at any cutoff up to about 1.9 kHz (value 86); above it the step is
held at 0.5 (the step of the leak of the band pass), so it gets milder as the cutoff goes up (the step a half of
4 * g at about 4 kHz, value 99), and it fades down to a quarter near the top with the
oscillation (from about value 111 to 115, below): above that the Drive adds a little (the harmonics about
12 dB lower; none before v0.13.0), so drive an open sound harder with the Amp's Distortion.
At a low cutoff the step is small (0.0043 at value 4), and what it rounds stays far below the output (the
inharmonic part -125 dBFS or lower at Cutoff 4-28 with a low resonance, at any Drive). The leak of the band pass, its rate fixed in time, bends sooner
the lower the cutoff (about 6 dB more of the harmonics an octave down), so a resonant bass at a low
cutoff gets a little rough even at Drive x1. A signal at the cutoff is held
down with the peak, so a cutoff on the notes' fundamentals comes out quieter as Drive goes up, and
the self-oscillation comes out lower by the Drive too. Unlike turning Gain 1 or Gain 2 up, it does
not drive the output clip, which would bend the whole band past the resonance.

The two leaks differ on purpose, as they do different jobs. The leak of the band pass holds the
resonance and the self-oscillation down, as a limiter (e.g. diodes) across the capacitor of an analog
filter, whose time constant does not follow the cutoff: its rate fixed in time keeps the
self-oscillation steady, and it bends sooner the lower the cutoff (a resonant bass at a low cutoff
gets a little rough, above). The leak of the low pass makes the tone of the Drive, as the saturation
of the OTAs whose gain sets the cutoff, in proportion to it, so that the Drive sounds about the same
at any cutoff up to about 1.9 kHz (at the fixed rate of the band pass, it would be far stronger at a low cutoff, the level
and the tone changing with the cutoff, and fold back more).

The filter puts out its low pass and high pass at once, as Out LP and Out HP, each through a DC
blocker and an output clip of its own, and Out BR, the band reject, the two summed; and Out, the low
pass, the high pass and the band pass mixed by Mode (CC#39), LP to BR to HP to BP to LP. At 0.0
(value 4), where it powers up, Out is the low pass alone; at 0.25 (value 34) the band reject (BR), the
low pass and the high pass both at full, whose sum, the input less k·BP, is a notch at the cutoff
with both sides of it passed whole; at 0.5 (value 64) the high pass
alone; at 0.75 (value 94) the band pass alone; and at 1.0 (value 124) the low pass alone again. On
the way to BR the high pass comes in, the notch coming down from the top, and on the way
to the high pass the low pass goes out, the notch going on down. The high pass to the band pass,
and the band pass to the low pass, are crossfades of two that are 90 degrees apart at every
frequency, so no notch comes in between, and the resonant peak stays as high. Out is the one the
default patch uses, Filter 1's feeding Filter 2's Audio In 2 (and Amp 1's Audio In 1, at a gain of
0.0) and Filter 2's Amp 1's Audio In 2, so it plays the low pass until Mode is turned up. Out is not
clipped again: in the pass band one side is all there is, and around the cutoff, where two are, the
notch takes them down or they are 90 degrees apart. The three factors are smoothed as the other
levels are.

The band pass leaves too, as Out BP, through a DC blocker and an output clip of its own, outside
the Mode crossfade. It is the integrator's state as it is, not normalized, so its peak at the
cutoff is Q times the input: 0.707 times at Resonance 0.0, and into the output clip's shoulder at
a high resonance on a loud input, which Mixer 2 Out Level takes down. The default patch leaves it
unconnected.

```mermaid
flowchart LR
  IN([Input]) --> SUM((Σ))
  SUM -->|HP| I1["Integrator 1<br/>BP, state s1"]
  I1 -->|BP| OC
  I1 -->|BP| I2["Integrator 2<br/>LP, state s2"]
  I2 -->|LP| OC["Output clips<br/>linear up to 0.75"]
  SUM -->|HP| OC
  OC -->|LP| OUT_LP([Out LP])
  OC -->|LP + HP| OUT_BR([Out BR])
  OC -->|HP| OUT_HP([Out HP])
  OC -->|BP| OUT_BP([Out BP])
  OC -->|LP| XF["Mode<br/>LP / BR / HP / BP / LP"]
  OC -->|HP| XF
  OC -->|BP| XF
  XF --> OUT([Out])
  SC["Nonlinear leak<br/>ceiling 8.0, one-step Newton"] -.- I1
  L2["Nonlinear leak (since v0.11.0)<br/>step 4g (0.5 at most), for the Drive,<br/>faded to 1/4 at a high cutoff"] -.- I2
  I1 -->|"−k·BP"| SUM
  I2 -->|"−LP"| SUM
  classDef nl fill:#FAECE7,stroke:#D85A30,color:#712B13
  class SC,L2,OC nl
```

The same structure redrawn as an op-amp integrator filter. The diode pairs stand for the
nonlinear leaks (the one across C2, since v0.11.0, for the saturation of the low pass by the Drive) and the output limiter for the output clip. It is an interpretation, not a reproduction of
an actual circuit.

```mermaid
flowchart LR
  IN([Input]) --> A1["Summing amp Σ"]
  A1 -->|HP| A2["Integrator ∫<br/>C1"]
  D["Diode pair"] -.-|across C1| A2
  A2 -->|BP| LIM
  A2 -->|BP| A3["Integrator ∫<br/>C2"]
  D2["Diode pair<br/>scaled by the cutoff, for the Drive"] -.-|across C2| A3
  A3 -->|LP| LIM["Output limiters"]
  A1 -->|HP| LIM
  LIM -->|LP| OUT_LP([Out LP])
  LIM -->|LP + HP| OUT_BR([Out BR])
  LIM -->|HP| OUT_HP([Out HP])
  LIM -->|BP| OUT_BP([Out BP])
  LIM -->|LP| XF["Mixer<br/>Mode"]
  LIM -->|HP| XF
  LIM -->|BP| XF
  XF --> OUT([Out])
  A2 -->|"R/k (resonance)"| A1
  A3 -->|R| A1
  classDef nl fill:#FAECE7,stroke:#D85A30,color:#712B13
  class D,D2,LIM nl
```

### Amp 1

Two audio inputs, each with a gain of its own (x0 to x4, +12 dB), summed and scaled by the
modulation: Mod 1 In and Mod 2 In crossfaded by Mod 1/2 Mix and held within one unit, so that it
can scale the sound down but never up. What comes out goes through the distortion, and then a
look-ahead limiter holds it under the one-unit clamp.

```mermaid
flowchart LR
  IN1([Audio In 1]) --> G1["× Gain 1<br/>x0 to x4"]
  IN2([Audio In 2]) --> G2["× Gain 2<br/>x0 to x4"]
  G1 --> SUM((Σ))
  G2 --> SUM
  SUM --> M["× Mod<br/>within ±1"]
  MOD1([Mod 1 In]) -.-> MX["Mod 1/2 Mix<br/>crossfade"]
  MOD2([Mod 2 In]) -.-> MX
  MX -.-> M
  M --> DRV["× Distortion<br/>x1 to x32"]
  DRV --> SC["Soft clip, ADAA<br/>linear up to 1.0,<br/>2.0 at 3.0, -1.5 at -2.0"]
  SC --> TONE["Tone<br/>Low pass 1-pole<br/>none to 5 kHz"]
  TONE --> MU["× Distortion^(−15/16)"]
  MU --> LIM["Look-ahead limiter<br/>0.9, 1 ms (Limiter Sw)"]
  LIM --> CL["Clamp<br/>±1.0"]
  CL --> OUT([Out])
  classDef nl fill:#FAECE7,stroke:#D85A30,color:#712B13
  class SC,LIM,CL nl
```

At Distortion x1, where it powers up, a sound within one unit reaches no shoulder and passes as it
is; the distortion is described under Amp 1 Distortion in "Ranges worth knowing" below. The limiter
delays the output by its look-ahead, 1 ms; with Limiter Sw off, only the clamp holds the output.

### Chorus 1

A mono-in, stereo-out chorus, put in the chain as an insert, as the
delay is: Mix sets the balance of dry and chorused, rather than a send level. The input goes through a gentle low pass
filter into one short delay line, which is read at two taps. A triangle LFO swings the two taps in
opposite directions about 5.33 ms, so the left and right delayed signals bend in pitch against
each other. Each output is a crossfade of the input with its own tap, so a mono source comes out
spread across the stereo field. The taps are read between the samples by the 4-point cubic interpolation
(since v0.14.0; the linear one before), which keeps the high frequencies of the delayed signals as the delay
sweeps (about 1 dB down at 12 kHz at most; up to 3 dB before), held to one unit, as it can go a little past them.

```mermaid
flowchart LR
  IN([Audio In]) --> LPF["Low pass<br/>1-pole"]
  LPF --> DL["Delay line<br/>5.33 ms ± Depth"]
  LFO["Triangle LFO<br/>Rate"] -.->|"−"| DL
  LFO -.->|"+"| DL
  DL -->|"Tap L"| XL["Crossfade<br/>Mix"]
  DL -->|"Tap R"| XR["Crossfade<br/>Mix"]
  IN --> XL
  IN --> XR
  XL --> OUTL([Output L])
  XR --> OUTR([Output R])
```

It needs no limiter and no clip after it: the input is held to one unit on the way in, and the
filter, the reading between two samples and the crossfades are all weighted averages, which cannot
reach past what they average. The delay the taps swing about is fixed.

Out Mono, a sub output, is the average of Out L and Out R, for a mono destination such as a
mixer input or the filter. The two taps summed make a gentler chorus than the spread, with some
comb filtering where they meet.

### Delay 1

A stereo delay with feedback. Each side has a
delay line and a loop of its own: half its input and its delayed signal at the Feedback gain go
through a gentle low pass filter into its line, and its output is its input and its delayed signal
mixed by Mix. Time, Feedback and Mix are shared, so the two sides repeat together and keep
the stereo image they came in with.

```mermaid
flowchart LR
  IN([Audio In L / R]) --> H["× 0.5"]
  H --> SUM((Σ))
  SUM --> LPF["Low pass<br/>1-pole"]
  LPF --> DL["Delay line<br/>up to 340 ms"]
  DL --> FB["× Feedback<br/>0 to 0.5"]
  FB --> SUM
  DL --> X["Mix"]
  IN --> X
  X --> OUT([Output L / R])
```

The diagram is one side; the other is the same. The loop needs no limiter and no clip. With
half the input coming in and at most half the delayed signal going round again, what is written
back stays within one unit as long as the delayed signal does, and it starts from silence; the
filter and the reading between two samples are weighted averages, which cannot reach past what they
average. The price is that the first repeat comes 6 dB under the dry signal. The output keeps the
dry input at full up to the middle of Mix, so that the level does not dip there, and can go past one
unit where the dry input and the repeats meet in phase: the output's clip holds that, a few samples
in a thousand at most with the limiter at work and Mix in the middle.
Each input is held to one unit on the way in, as the amp holds its modulation, so whatever
is routed to it the bound holds.

Out Mono, a sub output, is the average of Out L and Out R, for a mono destination.

## Patch Editing (NRPN)

The patch is data, and NRPN rewrites it while the synth is running: which modules run and in what
order, what feeds each module input, where each parameter takes its value from, which CC fills
each control slot, and the value of each parameter that has no CC. Every module reads from a numbered signal slot and writes to one, so rewiring is
a matter of changing slot numbers. Each parameter also has a control slot of its own, which its CC
fills, or with no CC its value in category 4, and which only it can read: a parameter source of 127 names it, and no slot number reaches
it from anywhere else.

An edit is three CCs: CC#99 picks a category, 112 plus its number, CC#98 an entry in it, and CC#6 the
value. To feed Filter 1 Cutoff from the envelope, for example: CC#99 = 114 (category 2, where each
parameter takes its value from), CC#98 = 66 (Filter 1 Cutoff, in the entry tables below), CC#6 = 44
(EG 1 Out, in the Signal IDs); then CC#98 = 78 and CC#6 = 44 do the same for Filter 2 Cutoff, the
category standing. The editor is the easier way to the same end, a wire dragged from EG 1 Out to
Filter 1 Cutoff on its Patch tab, and it sends exactly these; its Export panel, with the format
"MIDI bytes (hex)" or "NRPN list" and comments on, shows the whole patch as them, each named, so
the NRPN for anything done there can be read off and sent from anything that sends MIDI. The
examples below give each edit both ways.

### Sending

- CC#99 selects the category, CC#98 the entry within it, in either order
- CC#99 is 112 (0x70) + the category number, clear of the NRPNs of GS and XG (MSB 1 and 20-31)
  and of the low MSBs other synths tend to use. A CC#6 after an MSB below 112 is ignored
- CC#6 (Data Entry MSB) commits the value, and takes effect on the next audio buffer
- CC#38 (Data Entry LSB) is ignored: every value here is 7-bit
- CC#101 and CC#100 (RPN select) suspend data entry, so an RPN is never taken as a patch edit.
  Send CC#99 or CC#98 again to resume
- Edits are kept only until power-off, unless the patch is saved (Save, below) as one of the
  programs #0-7: at power-on the synth loads program #0, or the factory program #8 if none is saved
  there. Reset (below) puts Initial on; to have the synth start with #8 again, Clear #0
- Program Change #0-15 puts a program on: of #0-7, the one saved; the factory programs, which cannot be written, #8,
  Bass Lead, the default patch, #9, Fat Bass Lead, with Osc 2 and the sub oscillator mixed in, and #10, HP-LP Lead, and #11, Fat HP-LP Lead, the two with
  Filter 1 a high pass; a #0-7 not saved, the
  factory program 8 above it, so that #0 is #8, as at power-on, and #1 to #3 are #9 to #11; and for one with nothing, #12-15 and so
  #4-7 not saved, Initial, a neutral patch to start from (the default patch with Osc 1's sawtooth through open filters,
  no resonance, no envelope on the cutoff, EG 1's decay and release at the shortest, and no effects). It fades the output out and in (about 20 ms
  of silence between). #16-127 are ignored. There is no
  program the synth is "on": a program put back is the patch, edited from there as any patch is
    - Wait about 30 ms after a Program Change before sending CCs or NRPN: the program is put back
      once the output has faded out, about 5 ms after it, and what arrives before that is replaced
      by the program's. Notes are kept, but one that starts in the silence is heard only as the
      output fades in, its attack gone by then
    - Program Changes in a row put back the last of them only; one that arrives while the output
      is silent puts its program back too, and holds the output silent longer

### Sending as SysEx

The entries of categories 0-4 can also go as System Exclusive, a value a byte: the default patch is
about 600 bytes so, CCs and Mute included, where it is about 2,400 as NRPN. NRPN works as before,
and the two can be mixed. The editor sends SysEx where the browser allows it, and always to SPMS-1
Web; NRPN otherwise. Format "MIDI bytes, SysEx (hex)" in its Export panel copies the patch so.

```
F0 7D 53 31 ch 01 h0 h1 h2 h3 h4 category entry value ... F7
```

- `7D` is the ID for non-commercial use, and `53 31` is "S1"
- `ch`: the MIDI channel whose patch it writes, 0-15 for channel 1-16
- `01`: the command, NRPN values
- `h0`-`h4`: the patch spec hash of the sketch, 7 bits a byte, the lowest first. A sketch
  numbered otherwise -- whose module ids, Signal IDs or entries differ, as for a patch saved --
  ignores the message, which it would read as something else. Copy it from the editor (Format
  "MIDI bytes, SysEx (hex)"), which has the hash of its own version
- `category`: 0-4, as CC#99 less 112
- `entry`: the first entry, as CC#98
- `value ...`: the value of the first entry and of each next one, up to entry 127, written one after
  another as CC#6 writes them, the run order's included (the last write wins)
- The message is taken whole or not at all: one that runs past entry 127, has a byte of 128 or
  more, or is cut short is ignored. The device takes 128 bytes at most, F0 and F7 included, so
  114 values at most: the editor sends a message a category, and would split one past 112
- The system entries (category 5) are NRPN only: send Mute on before the patch and Mute off after
  it, as with NRPN
- Command `02`, the name of the patch, which Save keeps with it: `F0 7D 53 31 ch 02 h0 h1 h2 h3 h4
  name ... F7`, the name 0-32 bytes of printable ASCII (20-7E), in place of the name before (none
  for 0 bytes). Reset names it Initial, and a program put on brings its own. The synth does not
  show it; Dump sends it back
- Command `03`, the editor's data of the patch, which Save keeps with it too: `F0 7D 53 31 ch 03 h0 h1 h2 h3
  h4 data ... F7`, 0-116 bytes, in place of those before (none for 0 bytes). They are the favorites and the
  places of the nodes, as the editor packs them (see `panelsSysex` in "spms1_editor.html"); the synth only
  keeps them, for Dump to send back. Reset, a factory program and Initial have none

### Categories (CC#99)

| CC#99 (category) | CC#98 | Sets | CC#6 value |
| ----- | ----- | ---- | ---------- |
| 112 (0) | 0-31 | Run order, slot by slot | Module ID |
| 113 (1) | 0-46 | What feeds a module input | Signal ID |
| 114 (2) | 0-99 | Where a parameter takes its value | Signal ID, or 127 for its own control slot |
| 115 (3) | 0-103 | Which CC fills a control slot | CC number, or 0 for none |
| 116 (4) | 0-99, 102-103 | What a control slot holds while it has no CC, but the Mod Wheel's and Breath's | CC value |
| 117 (5) | 0-6 | System: Mute, Reset, Save, Load, Program, Clear, Dump (below), not a part of the patch | 0-63 or 64-127; 0-7 for Program |

Category 5 has the system entries, which act on the synth rather than set a part of the patch:

- Entry 0, Mute: 64-127 fades the output out over 4 ms and holds it silent, 11 ms at least; 0-63
  fades it in again (the delay's repeats come back with it). Send a whole patch between Mute on and off, so
  that it is not heard half sent. No waits are needed between them: every Mute on is taken,
  however soon Mute off follows it, and the output comes back about 15 ms after Mute off at the
  soonest. What the patch changes during the fades, 4 ms each, may be heard faintly. Mute is off
  at power-on, and only Mute off or switching the synth off and on turns it off: a sender that
  stops after Mute on leaves the synth silent, Reset included
- Entry 1, Reset: 64-127 puts Initial (above) on: every entry of categories 0-4, every CC
  value and the name. The notes, Pitch Bend and Mute are kept, and so is the patch
  saved. Send it between Mute on and off for it to be heard as silence, since the synth may
  otherwise play a buffer of the patch half reset
- Entry 2, Save: 64-127, while Mute is on, keeps the patch in the flash as the program that entry 4
  gives, every entry of categories 0-4, the values of the CCs the controls have and the name, in
  place of the one saved there before; the synth loads program #0 at power-on, and Program Change
  the others. The Mod Wheel and Breath are played rather than set, so a CC that only
  one of them has, whichever it is, is saved at 0, and so is every CC no control has; a CC that a parameter or a
  General control has, too or alone, is saved as it is.
  A sketch numbered otherwise -- a version whose module ids, Signal IDs or entries differ -- does
  not load a patch saved by another, which it would read as something else: it starts with the
  default patch, and the patch saved stays in the flash until the next Save of it. A patch saved by an earlier version
  is loaded, though, if only numbers have been added since (since v0.15.0 so far). Copying a UF2 file
  (a new version, say) keeps it too: the UF2 file does not write that part of the flash. It is
  written once the output is silent, and the MIDI input stops for about 0.1 s meanwhile:
  MIDI sent meanwhile may be lost, so send Mute off after it and wait before the next. A patch
  the same as the one saved is not written again. Taken only while Mute is on, so that no stray
  CC#6 saves; the editor's Save to Device sends Mute on, the whole patch, the name and the editor's data (as
  SysEx), Program, Save and Mute off. A patch saved before v0.8.0, which had one, is read as
  program #0 until #0 is saved
- Entry 3, Load: 64-127, while Mute is on, puts the program that entry 4 gives on, as a
  Program Change does; with none saved there, the factory program 8 above it, or Initial
- Entry 4, Program: 0-7 gives the program that the next Save or Load acts on, #0 without it (at
  power-on, and again after each Save, Load and Clear); send it before each of them. 8-127 are ignored
- Entry 5, Clear: 64-127, while Mute is on, makes the program that entry 4 gives not kept: a Program
  Change to it then puts the factory program 8 above it on, or Initial while there is none: with #0
  cleared, #8, which the synth then starts with too. It is written
  as Save writes, once the output is silent, and the MIDI input stops for about 0.1 s meanwhile
- Entry 6, Dump: 64-127 sends the patch of the channel back, by the port that it came from (USB MIDI
  or UART MIDI), as the editor sends a patch, so that the editor's Get Patch takes it: the run order
  (the slots never written first, and then the others in the order that they were written, so that
  the last write still wins), every other entry of categories 0-4 by NRPN, the values of the CCs
  that the controls have (not CC#6, 38 and 98-101, nor 120-127), the name (SysEx command 02) and the editor's data, if any (command 03),
  a part a loop of the sketch (about 1 ms; about 0.5 s in all, more by UART MIDI, which it waits
  for). No Mute: what comes back to the synth (through the editor's MIDI Out) is the same patch,
  which changes nothing. One asked while one is being sent is ignored; SPMS-1 Web sends none

The run order is read from slot 0 upwards and stops at the first Module ID 0, so a patch shorter
than 32 modules ends itself. It is separate from the module numbering: a module only sees the
current sample's value from something listed before it, and last sample's from something after.
A module listed more than once runs once, at the slot written last, as if its other slots were
not there: the last write wins, whether its slot is ahead of the others or after them. A module
written to a new slot moves there, and the module that slot held leaves the order.

In category 3, CC number 0 means the control has no CC. A parameter's control slot then holds its
value in category 4, whatever CC it had before, so the patch alone sets what the parameter reads; so
do General 1 and 2, and the Mod Wheel slot holds 0.0. Category 4 takes a value as a CC would and is read the same way, so value 64
is 0.0 on a bipolar parameter. While the parameter has a CC, its category 4 value is kept but not
read. Each powers up at the parameter's power-up value.

There are two oscillators, two envelopes, one LFO, two filters, one amp, two mixers, one chorus,
one delay, one pitch module and one noise source, and **all fourteen are in the default run order**, so a patch only ever has to route, never to switch something
on first. The synth is built to keep time with every module running, so taking one out of the
order is never what makes a patch fit; to leave one out of the sound, route around it and let it
run unread (see the examples below).
Mixer 1 has no CC: its levels hold 0.0, so it is silent until a patch turns them up, as its
category 4 values or by giving them CCs. Mixer 2 has a CC on each level, CC#42, 20, 21 and 23, of which
Level 1 powers up at 0.5 (value 64) and Level 2 to 4 at 0.0, so Osc 1 alone is heard at first. Each mixer's Out Level has no CC: Mixer 1's holds 0.5, and Mixer 2's
1.0 (value 124), which sets how hard the audio drives the filters. Osc 1 alone reaches them at 0.25,
as until v0.4.0 (when Out Level held 0.5 and Level 1 powered up at 1.0; in v0.4.1, Level 1 at 1.0
drove them 6 dB harder), so the self-oscillation holds against it while a note plays, and Amp 1
Gain 2 brings the level back up.

### Entries (CC#98), category 1

<!-- patch_gen inputs -->

| CC#98 | Module input | | CC#98 | Module input |
| ----- | ------ | - | ----- | ------ |
| 0 | Pitch 1 Pitch In | | 24 | Mixer 2 In 2 |
| 1 | Pitch 1 Gate In | | 25 | Mixer 2 In 3 |
| 2 | Pitch 1 Bend In | | 26 | Mixer 2 In 4 |
| 3 | EG 1 Gate In | | 27 | Filter 1 Audio In 1 |
| 4 | EG 2 Gate In | | 28 | Filter 1 Audio In 2 |
| 5 | LFO 1 Rate Mod In | | 29 | Filter 1 Pitch In |
| 6 | LFO 1 Level Mod In | | 30 | Filter 1 Mod 1 In |
| 7 | LFO 1 Reset In | | 31 | Filter 1 Mod 2 In |
| 8 | Mixer 1 In 1 | | 32 | Filter 2 Audio In 1 |
| 9 | Mixer 1 In 2 | | 33 | Filter 2 Audio In 2 |
| 10 | Mixer 1 In 3 | | 34 | Filter 2 Pitch In |
| 11 | Mixer 1 In 4 | | 35 | Filter 2 Mod 1 In |
| 12 | Osc 1 Pitch In | | 36 | Filter 2 Mod 2 In |
| 13 | Osc 1 Pitch Mod 1 In | | 37 | Amp 1 Audio In 1 |
| 14 | Osc 1 Pitch Mod 2 In | | 38 | Amp 1 Audio In 2 |
| 15 | Osc 1 PW Mod 1 In | | 39 | Amp 1 Mod 1 In |
| 16 | Osc 1 PW Mod 2 In | | 40 | Amp 1 Mod 2 In |
| 17 | Osc 2 Pitch In | | 41 | Chorus 1 Audio In |
| 18 | Osc 2 Pitch Mod 1 In | | 42 | Delay 1 Audio In L |
| 19 | Osc 2 Pitch Mod 2 In | | 43 | Delay 1 Audio In R |
| 20 | Osc 2 PW Mod 1 In | | 44 | Final Output L |
| 21 | Osc 2 PW Mod 2 In | | 45 | Final Output R |
| 22 | Osc 2 Sync In | | 46 | LFO 1 S&H In |
| 23 | Mixer 2 In 1 | |  |  |

<!-- patch_gen end -->

Most of these take what their name suggests, but three do not say it on their face. A Gate is a
threshold rather than a level: an envelope triggers as the signal reaches 0.25 and releases as it
falls back. A pitch, as Note Pitch carries one to Pitch In, is -0.5 to +0.5 across MIDI notes
0 to 120, so 0.0 is note 60 and a tenth of a unit is an octave. And a Mod In is taken as it arrives:
nothing is held to a range on the way in, and what gets clamped is the value the module ends up with
-- cutoff to the ends of its dial, pitch to -0.5 and +0.5, pulse width to -0.5 and +0.5. The
oscillator's Pitch In, Pitch Mod Ins and PW Mod Ins are Mod Ins too. A mixer adds without a
ceiling, so a loud modulation pins its destination at one
end rather than being trimmed on the way in. The amp is the exception, and holds its modulation,
the crossfade of its two Mod Ins, to -1.0 and +1.0: it is an attenuator, so a modulation may scale its gain down but never up;
a negative one inverts. The chorus and the delay hold their audio inputs to the same one unit. Pitch 1 Pitch In takes anything,
as a Mod In does, and puts out what it takes, glided, bent and stretched, held to -1.0 and +1.0
as a mixer's output is.

The two sides of the final output are read separately, so either can be pointed anywhere; point
both at the same signal for a mono output.

### Entries (CC#98), categories 2, 3 and 4

<!-- patch_gen params -->

| CC#98 | Parameter | | CC#98 | Parameter | | CC#98 | Parameter |
| ----- | ------ | - | ----- | ------ | - | ----- | ------ |
| 0 | Pitch 1 Glide | | 34 | Osc 1 Pitch Mod 1 Pol | | 68 | Filter 1 Drive |
| 1 | Pitch 1 Out 1 Glide Sw | | 35 | Osc 1 Pitch Mod 1 Sw | | 69 | Filter 1 Gain 1 |
| 2 | Pitch 1 Out 2 Glide Sw | | 36 | Osc 1 Pitch Mod 2 Amt | | 70 | Filter 1 Gain 2 |
| 3 | Pitch 1 Bend Amt | | 37 | Osc 1 Pitch Mod 2 Pol | | 71 | Filter 1 Pitch Amt |
| 4 | Pitch 1 Bend Pol | | 38 | Osc 1 Pitch Mod 2 Sw | | 72 | Filter 1 Pitch Pol |
| 5 | Pitch 1 Out 1 Bend Sw | | 39 | Osc 1 PW Mod 1 Amt | | 73 | Filter 1 Mod 1 Amt |
| 6 | Pitch 1 Out 2 Bend Sw | | 40 | Osc 1 PW Mod 1 Pol | | 74 | Filter 1 Mod 1 Pol |
| 7 | Pitch 1 Stretch | | 41 | Osc 1 PW Mod 2 Amt | | 75 | Filter 1 Mod 2 Amt |
| 8 | EG 1 Attack | | 42 | Osc 1 PW Mod 2 Pol | | 76 | Filter 1 Mod 2 Pol |
| 9 | EG 1 Decay | | 43 | Osc 2 Wave | | 77 | Filter 2 Mode |
| 10 | EG 1 Sustain | | 44 | Osc 2 PW | | 78 | Filter 2 Cutoff |
| 11 | EG 1 Release Sw | | 45 | Osc 2 Pitch Coarse | | 79 | Filter 2 Resonance |
| 12 | EG 1 Level | | 46 | Osc 2 Pitch Fine | | 80 | Filter 2 Drive |
| 13 | EG 2 Attack | | 47 | Osc 2 Pitch Mod 1 Amt | | 81 | Filter 2 Gain 1 |
| 14 | EG 2 Decay | | 48 | Osc 2 Pitch Mod 1 Pol | | 82 | Filter 2 Gain 2 |
| 15 | EG 2 Sustain | | 49 | Osc 2 Pitch Mod 1 Sw | | 83 | Filter 2 Pitch Amt |
| 16 | EG 2 Release Sw | | 50 | Osc 2 Pitch Mod 2 Amt | | 84 | Filter 2 Pitch Pol |
| 17 | EG 2 Level | | 51 | Osc 2 Pitch Mod 2 Pol | | 85 | Filter 2 Mod 1 Amt |
| 18 | LFO 1 Wave | | 52 | Osc 2 Pitch Mod 2 Sw | | 86 | Filter 2 Mod 1 Pol |
| 19 | LFO 1 Rate | | 53 | Osc 2 PW Mod 1 Amt | | 87 | Filter 2 Mod 2 Amt |
| 20 | LFO 1 Level | | 54 | Osc 2 PW Mod 1 Pol | | 88 | Filter 2 Mod 2 Pol |
| 21 | LFO 1 Rate Mod Amt | | 55 | Osc 2 PW Mod 2 Amt | | 89 | Amp 1 Gain 1 |
| 22 | LFO 1 Level Mod Amt | | 56 | Osc 2 PW Mod 2 Pol | | 90 | Amp 1 Gain 2 |
| 23 | LFO 1 Reset Sw | | 57 | Osc 2 Sync Sw | | 91 | Amp 1 Distortion |
| 24 | Mixer 1 Level 1 | | 58 | Noise 1 Color | | 92 | Amp 1 Mod 1/2 Mix |
| 25 | Mixer 1 Level 2 | | 59 | Noise 1 Level | | 93 | Amp 1 Limiter Sw |
| 26 | Mixer 1 Level 3 | | 60 | Mixer 2 Level 1 | | 94 | Chorus 1 Mix |
| 27 | Mixer 1 Level 4 | | 61 | Mixer 2 Level 2 | | 95 | Chorus 1 Rate |
| 28 | Mixer 1 Out Level | | 62 | Mixer 2 Level 3 | | 96 | Chorus 1 Depth |
| 29 | Osc 1 Wave | | 63 | Mixer 2 Level 4 | | 97 | Delay 1 Mix |
| 30 | Osc 1 PW | | 64 | Mixer 2 Out Level | | 98 | Delay 1 Time |
| 31 | Osc 1 Pitch Coarse | | 65 | Filter 1 Mode | | 99 | Delay 1 Feedback |
| 32 | Osc 1 Pitch Fine | | 66 | Filter 1 Cutoff | |  |  |
| 33 | Osc 1 Pitch Mod 1 Amt | | 67 | Filter 1 Resonance | |  |  |

<!-- patch_gen end -->

### Entries (CC#98), categories 3 and 4, for the controllers

These belong to no parameter, so category 2 has no entry for them. Category 3 gives each a CC,
which fills the Mod Wheel, Breath or general slots on the bus, and category 4 holds General 1's
and General 2's values while they have no CC; the Mod Wheel and Breath, played rather than set,
have none there. See below.

<!-- patch_gen controllers -->

| CC#98 | CC for | Fills |
| ----- | ------ | ----- |
| 100 | Mod Wheel | Mod Wheel, Mod Wheel Rev, Mod Wheel Inv, Mod Wheel Rev Inv |
| 101 | Breath | Breath, Breath Rev, Breath Inv, Breath Rev Inv |
| 102 | General 1 | General 1, General 1 Rev, General 1 Inv, General 1 Rev Inv, General 1 Bipolar, General 1 Bipolar Inv, General 1 Cos, General 1 Sin, General 1 Lo, General 1 Hi, General 1 Neg, General 1 Mid, General 1 Pos |
| 103 | General 2 | General 2, General 2 Rev, General 2 Inv, General 2 Rev Inv, General 2 Bipolar, General 2 Bipolar Inv, General 2 Cos, General 2 Sin, General 2 Lo, General 2 Hi, General 2 Neg, General 2 Mid, General 2 Pos |

<!-- patch_gen end -->

### Module IDs

<!-- patch_gen modules -->

| ID | Module |
| ----- | ------ |
| 0 | None (ends the run order) |
| 1 | Pitch 1 |
| 2 | EG 1 |
| 3 | EG 2 |
| 4 | LFO 1 |
| 5 | Mixer 1 |
| 6 | Osc 1 |
| 7 | Osc 2 |
| 8 | Noise 1 |
| 9 | Mixer 2 |
| 10 | Filter 1 |
| 11 | Filter 2 |
| 12 | Amp 1 |
| 13 | Chorus 1 |
| 14 | Delay 1 |

<!-- patch_gen end -->

### Signal IDs

<!-- patch_gen signals -->

| ID | Signal | | ID | Signal | | ID | Signal |
| ----- | ------ | - | ----- | ------ | - | ----- | ------ |
| 0 | None (constant 0.0) | | 31 | General 2 Inv | | 62 | Osc 2 Output Pulse ± |
| 1 | Constant 1.0 | | 32 | General 2 Rev Inv | | 63 | Noise 1 Output ± |
| 2 | Constant 0.5 | | 33 | General 2 Bipolar ± | | 64 | Noise 1 Output White ± |
| 3 | Constant -0.5 | | 34 | General 2 Bipolar Inv ± | | 65 | Noise 1 Output Red ± |
| 4 | Constant -1.0 | | 35 | General 2 Cos | | 66 | Mixer 2 Output ± |
| 5 | Note Pitch ± | | 36 | General 2 Sin | | 67 | Mixer 2 Output Inv ± |
| 6 | Note Gate | | 37 | General 2 Lo | | 68 | Filter 1 Output ± |
| 7 | Pitch Bend ± | | 38 | General 2 Hi | | 69 | Filter 1 Output LP ± |
| 8 | Mod Wheel | | 39 | General 2 Neg | | 70 | Filter 1 Output BR ± |
| 9 | Mod Wheel Rev | | 40 | General 2 Mid | | 71 | Filter 1 Output HP ± |
| 10 | Mod Wheel Inv | | 41 | General 2 Pos | | 72 | Filter 1 Output BP ± |
| 11 | Mod Wheel Rev Inv | | 42 | Pitch 1 Output 1 ± | | 73 | Filter 2 Output ± |
| 12 | Breath | | 43 | Pitch 1 Output 2 ± | | 74 | Filter 2 Output LP ± |
| 13 | Breath Rev | | 44 | EG 1 Output | | 75 | Filter 2 Output BR ± |
| 14 | Breath Inv | | 45 | EG 1 Output Inv | | 76 | Filter 2 Output HP ± |
| 15 | Breath Rev Inv | | 46 | EG 2 Output | | 77 | Filter 2 Output BP ± |
| 16 | General 1 | | 47 | EG 2 Output Inv | | 78 | Amp 1 Output ± |
| 17 | General 1 Rev | | 48 | LFO 1 Output ± | | 79 | Chorus 1 Output L ± |
| 18 | General 1 Inv | | 49 | LFO 1 Output Inv ± | | 80 | Chorus 1 Output R ± |
| 19 | General 1 Rev Inv | | 50 | LFO 1 Output Triangle ± | | 81 | Chorus 1 Output Mono ± |
| 20 | General 1 Bipolar ± | | 51 | LFO 1 Output Triangle Inv ± | | 82 | Chorus 1 Output Wet L ± |
| 21 | General 1 Bipolar Inv ± | | 52 | LFO 1 Output Square ± | | 83 | Chorus 1 Output Wet R ± |
| 22 | General 1 Cos | | 53 | LFO 1 Output Square Inv ± | | 84 | Delay 1 Output L ± |
| 23 | General 1 Sin | | 54 | Mixer 1 Output ± | | 85 | Delay 1 Output R ± |
| 24 | General 1 Lo | | 55 | Mixer 1 Output Inv ± | | 86 | Delay 1 Output Mono ± |
| 25 | General 1 Hi | | 56 | Osc 1 Output ± | | 87 | Delay 1 Output Wet L ± |
| 26 | General 1 Neg | | 57 | Osc 1 Output Saw ± | | 88 | Delay 1 Output Wet R ± |
| 27 | General 1 Mid | | 58 | Osc 1 Output Pulse ± | | 89 | LFO 1 Output S&H ± |
| 28 | General 1 Pos | | 59 | Osc 1 Output Sub ± | | 90 | LFO 1 Output Square Unipolar |
| 29 | General 2 | | 60 | Osc 2 Output ± | | 91 | LFO 1 Output Square Unipolar Inv |
| 30 | General 2 Rev | | 61 | Osc 2 Output Saw ± | |  |  |

<!-- patch_gen end -->

A **±** marks a signal that swings both ways: a module output reaches -0.5 and +0.5 at full
scale, and a mixer sums two of them and stops at one.
Everything unmarked runs one way: 0.0 to 1.0 -- the envelope, Note Gate and Mod Wheel -- or,
for an Inv form, 0.0 down to -1.0. The
bus carries both kinds under one numbering, so the range belongs to the slot rather than to the
sort of thing that wrote it. The numbers missing from the table are free; 127 is not a slot but a
parameter's own control slot.

A parameter's own control slot holds the value arriving from its CC, or with no CC its value in
category 4, off the bus, and a parameter reads it by default: Signal ID 127 in category 2. Each parameter is unipolar or bipolar, and its
slot takes the same range. A unipolar one
runs 0.0 to 1.0 from value 4 to value 124, the span of an envelope, so an envelope pointed at one sweeps
the whole of its dial. A bipolar one runs -0.5 to +0.5 with value 64 at 0.0, the span of an LFO, so a
bipolar source pointed at one swings it about the middle. Osc 1 Pitch Coarse and Fine are
bipolar, since their middle is no change at all. Pointing a parameter at a
slot on the bus is what makes a modulation. No input or other
parameter can read a parameter's control slot: a CC meant for more than one parameter, or for a
module input, is given to each parameter in category 3, as Osc 1 and Osc 2 share theirs, or, as
the mod wheel, goes on the Mod Wheel slot. The other way round, a parameter that shares a CC, as
Osc 2's and Filter 1's do Osc 1's and Filter 2's, is set apart by a CC of its own in category 3:
CC#40 and several after it, for example, are free.

Slot 8, Mod Wheel, is a control slot that no parameter owns: a CC put on the bus for any module
input or parameter to read. It reads CC#1 by default, runs 0.0 to 1.0 and powers up at value 4, so
it is at 0.0 until the wheel moves; the default patch puts it on LFO 1 Level Mod In, where it adds nothing while LFO 1 Level is at
its power-up 1.0. Slots 9 to
11 carry it in three more forms of its value u: Mod Wheel Rev 1 - u, Inv -u and Rev Inv u - 1, so
the wheel can take something out, or the other way, with no mixer to turn it round. The editor
shows it with the keyboard's signals, on its Controller node, the forms
as outputs below it, and as a wheel beside the soft keyboard. Slots 12 to 15 are Breath, the
breath controller, the same again: it reads CC#2 by default, powers up at value 4, the default
patch routes none of it, and the editor shows it on the Controller node and as a wheel beside the
mod wheel.

Slots 16 to 41 are General 1 and General 2, two more control slots that no parameter owns, read
from CC#16 and CC#17, General Purpose Controllers 1 and 2. With no CC (category 3 at 0), each holds
its value in category 4 (CC#99 = 116, CC#98 = 102 and 103) instead, as a parameter with no CC does,
which the editor's slider sets. Each CC fills thirteen slots at once, each
a form of its value u, which runs 0.0 to 1.0 from value 4 to value 124: General n itself, Rev
1 - u, Inv -u, Rev Inv u - 1, Bipolar u - 0.5, Bipolar Inv 0.5 - u, Cos cos(u * pi / 2), Sin
sin(u * pi / 2), Lo min(1, 2 - 2u), Hi min(1, 2u), Neg max(0, 1 - 2u), Mid 1 - |2u - 1|
and Pos max(0, 2u - 1). So one knob can bring one thing in as it takes another out, or swing a bipolar
parameter about its middle, with no mixer to turn it round. Cos and Sin are an equal-power pair:
their squares sum to one at every step, so two levels taking them crossfade with no dip in the
middle, where both are 0.707 at value 64; General n and Rev, a straight crossfade, are both 0.5
there, which sounds 3 dB down when the two sources are not in phase. Lo and Hi are the pair a filter's
Mode crossfades by: each at 1.0 over its own half and falling to 0.0 over the other, both at
1.0 in the middle. Neg and Pos are the two sides of Bipolar doubled: 0.0 in the middle, rising
to 1.0 at the bottom for Neg and at the top for Pos, so one knob can bring in one thing turned
down from the middle and another turned up. Mid is 1.0 in the middle and 0.0 at both ends, so
with Neg and Pos one knob crossfades three things. A parameter taking one of these slots, a mixer
level or a Mod Amt, smooths it as it does its CC, the shape taken before the smoothing. A module
input, which smooths nothing itself, takes a copy smoothed in the same two stages, made once a
buffer from the smoothed value u, so a wheel or a knob moves it without steps; a gate input,
Gate In, Reset In or Sync In, takes the slot as it is, so that it acts at once. The same goes for
Mod Wheel and its forms. They power up at value 4, so u is 0.0, and with no CC the Mod Wheel's u
stays 0.0; the default patch routes none of them. Their values are a part of the patch, which the Mod Wheel's is
not, so the editor shows them apart from the Controller, as a module of their own, General, which
the synth does not have: on the General node, the forms as outputs below each, and as sliders on
the General panel of the Controls tab.

Note Pitch, Note Gate and Pitch Bend are what the keyboard puts on the bus. Note Pitch carries
MIDI notes 0 to 120 as -0.5 to +0.5, the same span the oscillator reads as its whole pitch
range, and Pitch Bend is bipolar too, one unit across the whole wheel: exactly -0.5 and +0.5 at
the ends of its travel and exactly zero at the center detent, so it can feed a module input
without a mixer to shift it. Note Gate is 0.0 or 1.0, and an envelope triggers at 0.25. Pitch Bend
is routed to Pitch 1 Bend In by default.

The newest note sounds, and the note it took over from is remembered while it is still held: one
note, no more. When the newest note is released, the remembered one comes back with Note Gate
left at 1.0, so the envelopes go on without a new attack, and holding one key while tapping
another plays a trill. Releasing the remembered note only forgets it, and with three keys held,
releasing the newest goes back to the second, and releasing that closes the gate, even with the
first still held.

Slots 0-4 are constants that nothing writes, for inputs that want a fixed value rather than a
source: 0.0, 1.0, 0.5, -0.5 and -1.0. Signal 0 is also what an entry nobody has set reads as, so an unrouted
input is silent rather than wired to whatever sits in the first slot. Signal 1 is the value an
unmodulated input wants: routing an amp's modulation input to it leaves that side at full level.
Signals 0 and 1 are the two ends of a unipolar parameter's range and Signals 3 and 2 of a bipolar
one, for pinning one there; Signal 2 is also the middle of a unipolar dial, and Signal 4 is the
negative of Signal 1. A constant on a mixer's second input shifts
a signal between the two kinds: -0.5 turns one that runs one way into one that swings both, and +0.5
the other way round.

The ID numbers are not stable across firmware versions. Each list is numbered in order --
modules in the default run order, the bus from the constants through MIDI to the module outputs,
inputs and parameters module by module -- with no gaps, so a new module type, another instance of
one, or another signal renumbers everything after it. A patch sent as NRPN bytes is for the
version it was made for; the editor keeps a patch by name, and sends it numbered for the version
it is built with. Read these tables again after an update.

### Ranges worth knowing

Osc 1 Pitch Coarse and Pitch Fine transpose the oscillator. Both are centered on value 64: Coarse
moves a semitone per CC step, reaching 60 either way, and Fine reaches 50 cents either way, a
quarter tone at each quarter of the dial (values 34 and 94). They are summed, so any pitch is reachable, and Coarse swept by hand
serves a sync sweep, a semitone a step. Osc 1's two hold 0.0 by default and have no CC; Osc 2's
Pitch Coarse and Pitch Fine, on CC#85 and 76, set the interval and the detune between the oscillators,
10 cents sharp at power-up (values 64 and 76). None of them is smoothed.

Pitch 1 Stretch, on CC#22, widens the keys about note 60, last, by multiplying the pitch
after the glide and the bend: every interval from note 60 grows by the same share, so the stretch is often given as how
much an octave widens. At 0.0 (value 4), where it powers up, the keys are as they are; from value 5 the
widening grows by a semitone's ratio a step, as the envelope's times do: 1.2 cents an octave at
value 5, 38 at value 64, and a whole octave at value 124, which doubles every interval and turns the
keyboard into whole tones. The low end is a piano's stretch tuning, a few cents an octave. The
glide and the bend are widened with the keys, so a bend of an octave becomes two at the top, and
turning it glides the pitch rather than stepping it. At its top, notes more than 30 semitones from note 60 run past the
oscillator's range.

LFO 1 puts out a triangle and a square at once, each on an output of its own, Out Triangle and
Out Square, and the two crossfaded on Out. The triangle has its corners rounded off by PolyBLAMP
and the square its steps by PolyBLEP, so at the top of the rate range, 130.8 Hz (C3), where the
LFO is an audible tone, the square's aliases are 43 dB down on it (at 220 Hz 41 dB, rather than 24
dB without). The square is
0.5 while the triangle is above zero and -0.5 while it is below, stepping where it crosses, so both
swing about zero. Out Square Unipolar is the same square moved up, 1.0 and 0.0, so it gates, or trills up
from the note on an oscillator's pitch, and Out Square
Unipolar Inv is that negated, 0.0 and -1.0, for a trill down. LFO 1 Wave (CC#33) crossfades Out in a straight line from the triangle at 0.0 (value 4), where it
powers up, to the square at 1.0 (value 124), and is smoothed as the level is; the
middle of the swing stays at zero all the way. Out is what the default patch routes, so the LFO
is a triangle until Wave is turned up.

LFO 1 Level scales the LFO's outputs, as a mixer's Level scales its input: from silent at 0.0
(value 4) to full at 1.0 (value 124). It is on CC#45 and powers up at 1.0, so the LFO runs at
full level and what it moves sets the depth. LFO 1 Level Mod In adds to it, held to the same range, by Level Mod Amt, and it takes
Mod Wheel by default at a depth of 1.0 (Level Mod Amt has no CC and holds 1.0), so with Level
turned down the wheel brings the LFO in, up to full at its top. Turning the LFO the
other way up is for Out Inv, Out negated, or for a mixer's Out Inv; the triangle and the square
have theirs too, Out Triangle Inv and Out Square Inv. The default patch leaves them unrouted.

LFO 1 Rate (CC#3) is read as a note number, a semitone a step: 0.128 Hz at value 4, 4.09 Hz (C-2)
at value 64 and 130.8 Hz (C3) at value 124, so a C every 12 values from value 4. It powers up at
value 72, 6.49 Hz, a vibrato's rate.

LFO 1 Rate Mod In moves the rate by LFO 1 Rate Mod Amt, as Osc 1 Pitch Mod 2 In moves the oscillator's
pitch: a unit of input times depth is the whole rate range, ten octaves, so 0.1 is an octave.
Rate Mod Amt has no CC and holds 1.0, and the default patch leaves Rate Mod In unrouted, so routing a source to it is all it takes. Rate Mod In
is read every fourth sample, where the LFO works out its rate, rather than every sample as most module inputs are;
Level Mod In is read every sample (since v0.12.0).

LFO 1 Reset In restarts the LFO's cycle where it rises above zero, from the start, where Out is
0.0 and the triangle on its way up. It takes Note Gate by default, so every note starts its
vibrato the same way (key sync), but only with LFO 1 Reset Sw on: on CC#113, it takes Reset In
at value 64 and above and ignores it below, and powers up off (value 4), so the LFO runs free until
it is turned on. Reset In is read every sample (since v0.12.0; every fourth before), so an audio
signal on it restarts the cycle on the sample it rises.

LFO 1 S&H In (since v0.15.0) is sampled at the start of each cycle and where Reset In restarts it,
and held to the next: Out S&H puts out what it holds, times Level, in steps with no slew. With Noise
1 White on it, Out S&H steps to a random value at the rate, a sample and hold; with Reset Sw on, a
new one at each note as well. The default patch has Noise 1 White on S&H In (since v0.15.1; nothing
before), and Out S&H unrouted. As MIDI, Out S&H on Osc 1 Pitch Mod 2 In, for random notes as fast as
the vibrato with CC#13 up: CC#99 = 113, CC#98 = 14, CC#6 = 89; then CC#13

EG 1 Level scales the envelope's output the same way, over the same range. It has no CC, and
holds 1.0, which passes the envelope through as it is. The
envelope runs one way, 0.0 to 1.0; turning it the other way up is for Out Inv, the envelope
negated, from 0.0 down to -1.0, or for a mixer's Out Inv. The default patch leaves
Out Inv unrouted.

EG 1 Release Sw, on CC#105, picks the release, after the note's gate falls: on from value 64,
as a MIDI switch is, it runs at the decay's rate, set by EG 1 Decay; off, below value 64, it runs at
the shortest decay's, 10 ms, whatever the decay is, so a long decay still ends a note short. It
powers up on, at value 124. It is a switch, so it is not smoothed.

EG 2 is a second envelope of the same kind, on Note Gate too, for the amp: the default patch puts
it on Amp 1 Mod 2 In (below). Its Attack, Decay and Sustain are on CC#52, 53 and 54, and power up as an organ's: Attack and Decay at 0.0 (value 4), Sustain at
1.0 (value 124), so it opens at once to full and holds while a key is held. Its Release Sw is
on EG 1's CC#105 as well, one switch for both envelopes, and powers up on, so the
release runs at its decay's rate, 10 ms at power-up: the note stops short, as an organ's does. Its
Level has no CC and holds 1.0, as EG 1's does.

Osc 1 takes two modulations to the pitch, on Pitch Mod 1 In and Pitch Mod 2 In, and two to the
pulse width, on PW Mod 1 In and PW Mod 2 In, each by a depth of its own: Pitch Mod 1 Amt and Pitch
Mod 2 Amt, PW Mod 1 Amt and PW Mod 2 Amt, all unipolar. Pitch Mod 1 Amt and Pitch Mod 2 Amt are on CC#89 and 13, and PW Mod 1 Amt and PW Mod 2 Amt on CC#8 and 103; all four power up at 0.0. Each has a Mod Pol after it,
bipolar and with no CC, which multiplies it from -1.0 at value 4 through none at value 64 to +1.0
at value 124: the sign, so a modulation runs the way its source does or the other way up, and
what the top of the Mod Amt is worth. The two pairs of inputs are wired alike by default, EG 1 on
each Mod 1 In and the LFO on each Mod 2 In, so a source goes to the pulse width as well as the
pitch, or to either alone, either way up, with no rewiring, and either can be given a source of its
own.

Each pitch depth is its Pitch Mod Amt times its Pitch Mod Pol. At a depth of 1.0 a
modulation reaches the whole pitch range: a bipolar source at full depth swings the pitch five
octaves up and five down. That is a coarse range for vibrato, which is why the Pitch Mod Pols
power up at +0.2 (value 76), the depth at the top of a Pitch Mod Amt; the PW Mod Pols power up at
+1.0 (value 124). So Pitch Mod 2 Amt puts
50 cents of vibrato at value 9, a semitone at value 14 and an octave at the top of the dial, a step
being 10 cents, and Pitch Mod 1 Amt sweeps
the pitch from the envelope a semitone at value 9, an octave at value 64 and two octaves at the top.

Osc 1 Pitch In is where the note comes in, from Pitch 1 in the default patch. It has no depth:
the pitch it takes is added whole, so the note plays in tune, a key a semitone.

Osc 1 Pitch Mod 1 In and PW Mod 1 In take the envelope in the default patch, for a pitch envelope,
and Pitch Mod 2 In and PW Mod 2 In the LFO, for vibrato. Every Mod Amt powers up at 0.0, so the LFO, at Level 1.0, and the envelope
leave the oscillator alone until one is turned up: CC#13 brings the vibrato in.

Osc 1 PW, the pulse width, shifts the second of the two sawtooths that the morph is made of, either way
from half a cycle: it is bipolar, -0.5 (value 4) to +0.5 (value 124), and powers up at 0.0 (value 64). At
the pulse end of Osc 1 Wave that is a pulse of 50% at value 64, 75% at value 94 and 25% at value 34, and
silence at either end, a pulse of 0% or 100%; it is on CC#47.
The modulations move it by PW Mod 1 Amt (CC#8) and PW Mod 2 Amt (CC#103), which power up at 0.0.
A unit of input is the whole pulse width range, so with PW Mod 2 Amt at the top the LFO swings
the pulse width half the range either way: with PW at value 64, from nearly 0% to nearly 100%; and
with PW Mod 1 Amt at the top the envelope sweeps it across the whole range, from PW up, or down
from an inverted envelope. The pulse width the modulation adds
up to is held to -0.5 to +0.5.

Each oscillator puts out the two ends of its morph on their own as well, whatever Wave is: Out
Saw, the sawtooth, and Out Pulse, the pulse at the pulse width, as Out is at the pulse end of
Wave. Both run at the same level as Out, -0.5 to +0.5, and the default patch uses neither, so a
mixer can take the two from one oscillator at levels of their own, or one oscillator can feed a
saw to one place and a pulse to another.

The sawtooth's steps, and so the pulse's, are rounded off by PolyBLEP over the sample on either
side, which holds what folds back under 5 kHz to -59 dB or less on any note, and under 10 kHz to
-47 dB or less. Above that it keeps less back the higher the note: the folded tones gather between
10 kHz and the top of the band, from C8 (4.2 kHz) up -36 dB under 16 kHz and -24 dB above, and
at C9 (8.4 kHz) and above, where little of the wave itself is left under 24 kHz, -29 to -31 dB under
16 kHz and -13 to -18 dB above. They are not in tune with the note, and a glide or a bend moves them
the other way, so the top octaves can be heard as a whistle above the note. It is left as it is:
a longer BLEP would delay the oscillator further and dull it lower down, and a fade to a sine at
the top would cost every note. Kept to C8 and below, or with the filter closing on the top, it is
not heard.

Osc 1 also puts out a sub, Out Sub: a sine an octave down, at the same level, -0.5 to
+0.5. It is locked to the oscillator's phase, starting each of its cycles where every other cycle
of the sawtooth starts, so it follows the pitch, the glide and the modulation exactly. A sine has
nothing to alias, so it is clean however high it goes. The default patch puts Osc 1's on Mixer 2
In 3, whose Level 3 (CC#21) powers up at 0.0: turning it up brings the sub in under the note.
Osc 2 has none: it is the one that syncs, and is lighter without it.

Osc 2 syncs to Osc 1 (hard sync). Osc 2 Sync In restarts Osc 2's phase where it rises through
zero, from zero or below on one sample to above zero on the next, as the comparator on an analog
oscillator's sync input does, and it takes Osc 1 Out Saw by default, which rises through zero
once a cycle, at its wrap. Osc 2 starts again from the point between the two samples where it
crossed, so the synced wave repeats at Osc 1's pitch with a period as exact as Osc 1's; a restart
rounded to a sample would make the period jitter by one, which is heard as roughness. The point is
found as where a step rounded off by PolyBLEP, as the sawtooth's is, would be: a line drawn between
the two samples would miss it by up to a twelfth of a sample. The step the restart makes in Osc 2's
wave is rounded off by PolyBLEP too, on the sample after the crossing and the one before it, which
is why everything Osc 2 puts out comes one sample (21 us) late. Left as it was, the step folded
back some 30 dB more than the rest of the oscillator, heard as a grain under a sync sweep from about
C5 up; now a synced Osc 2 aliases about as little as an unsynced one, -50 dB or less under 5 kHz up
to C8. The delay is heard only where Osc 2 plays in unison with Osc 1, with no detune: their sum
then loses 0.5 dB at 5 kHz and 2 dB at 10 kHz. Any signal can be routed there instead, though one
that is not a step from one level to the same level the other side of zero, a slow wave or a pulse
off center, is placed a little off, the same each cycle: a pulse rises once a cycle too, though at the
ends of its width it has no step to rise at; a wave that rises through zero more than once a
cycle restarts Osc 2 each time. Osc 2 Sync Sw, on CC#112, takes Sync In at value 64 and above
and ignores it below; it powers up off (value 4), so the default patch is unsynced until it is
turned on. Raise Osc 2's pitch above Osc 1's (Pitch Coarse, CC#85, or a pitch modulation) to hear
the sync sweep. A gate on Sync In, which rises from 0.0 to 1.0, restarts Osc 2 on that sample:
Note Gate there, with the switch on, starts every note at the same point of the wave.

Noise 1 puts out two noises from one generator, at Noise 1 Level, each on an output of its own
and the two crossfaded on Out. Out White is white noise,
flat across the spectrum: from silence at 0.0 to noise filling -0.5 to +0.5 at 1.0, the
oscillator's range. Out Red is the same noise through a one-pole low pass, falling 6 dB an octave
above a fixed cutoff on the A of a MIDI note number, note 21 (A0, 27.5 Hz), so across the whole
audible band. A gain holds it at the white's RMS over the square root of 2, and it is held to -0.5
to +0.5, which cuts the rarest peaks, 1.5% of the samples. Noise 1 Color (CC#115) crossfades Out
in a straight line from the white at 0.0 (value 4), where it powers up, to the red at 1.0 (value 124),
each end as its own output is, so the red end is 3 dB down. Out keeps the slot the white had, and
is what the default patch puts on Mixer 2, so the noise there is white until Color is turned up,
and darkens as it is. Color is smoothed as the level is. The level has no CC and holds 1.0, so
the noise runs at full level and Mixer 2 Level 4 (CC#23), or the depth of whatever it modulates,
sets how much of it is heard. The level is smoothed as the other levels are. The noise repeats only after 2^32 samples,
over a day at 48 kHz, and starts the same every time, so a render comes out the same.

How hard the input drives a filter, which is also what decides how far it runs into its own
saturation, is set by its Gain 1 and Gain 2 and ahead of it: by Mixer 2 Out Level in the default
patch, which has no CC and holds 1.0, Mixer 2 Level 1 at 0.5, and Filter 1's Gain 1 at unity, so Osc 1
alone reaches 0.25 at the filter. Osc 1 and Osc 2 both at 0.5 drive it to 0.5, and both at full level
to 1.0, where Filter 1's output clip begins to round the peaks: turn Out Level or Gain 1 down to keep
the level, or leave them up to drive the saturation. At Drive x1 the saturation sits on the resonance rather than the pass band: a low cutoff
passes a loud note nearly clean, while turning the drive up rounds off the resonant peak and saturates the low pass too.

A filter moves the cutoff by each of its two modulations at a depth of its own, Mod 1 Amt and
Mod 2 Amt, as Osc 1's PW Mod Amts move the pulse width. They are unipolar, on CC#24 and 25: Mod 1 Amt powers up at 0.2 (value 28), two octaves at the
envelope's peak, and Mod 2 Amt at 0.0 (value 4). A unit of input is the whole cutoff range, so with Mod 2 Amt at the top the
LFO would swing the cutoff five octaves either way. Mod 1 Pol and Mod 2 Pol multiply
each modulation, from -1.0 at value 4 through none at value 64 to +1.0 at value 124. Mod 1
Pol, on CC#117, powers up at +1.0: below value 64 the envelope closes the filter as it
rises. Mod 2 Pol has no CC and powers up at +0.2 (value 76), so Mod 2 Amt at the top swings
the cutoff an octave either way with the LFO.
Pitch In, the keyboard tracking, is added on its own by Pitch Amt (CC#9) times Pitch Pol, as an
oscillator's Pitch In is outside its Pitch Mod Amts: Pitch Amt is unipolar, a semitone for a
semitone at the top, unmoved at note 60, and 0.0 at power-up, and Pitch Pol, with no CC and
+1.0 at power-up, is the sign and the share of that: below value 64 the cutoff falls as the note
rises.

Resonance raises the resonant peak 6 dB every 24 CC steps, Q doubling each time, from
Q 0.71 at value 4 up to Q 9.51 at value 94, and from there Q rises faster and faster, without a sudden
step, through Q 35 at value 108 to Q 256 at value 118. Filter 2's, on CC#71, powers up at value 64, Q 4.0, and Filter 1's, with no CC, at value 4, Q 0.71. Above value 118 the filter oscillates on its own: a sine at the cutoff
frequency, growing to its full level of about 1.0 in the loop by value 123 (0.5 before v0.11.0) and holding it to the top of the
dial. Above value 76 (Q 5.7) the filter's outputs are lowered with the resonance, -0.85 dB an octave of Q and 2 dB
more from value 112, by 6.7 dB at value 118 and 10.5 dB at value 123, so that a high resonance is about as loud
as a moderate one: the oscillation comes out at 0.15 at value 119 to 0.3 at value 123, while how readily it holds
against the input follows its level in the loop. Low in that range the oscillation builds slowly and shares the filter with the input; at
the top it takes the input over. Its level holds across the cutoff range down to about 150 Hz
and falls below that. Near the top of the cutoff range it fades out, before its 3rd harmonic
folds back as an inharmonic tone: at 48 kHz, from 8 kHz (value 111) to 10 kHz (value 115), modulation
included. Above that the resonance acts as at Q 256. With the cutoff following the keyboard, as
in the examples below, it plays as a sine voice.

Amp 1 Gain 1 and Gain 2, of Audio In 1 and Audio In 2, which the amp sums, are each squared and taken four times into a gain: silent at value 4, half,
6 dB down, at value 46, unity at value 64, twice, 6 dB up, at value 89, and four times, 12 dB up,
at value 124, so a quiet sound can be brought well up as well as a loud one taken down. The
default patch puts Filter 2, the fourth order, on Audio In 2: Gain 2, on CC#15, powers up at value
46, half, with Mixer 2 Level 1 at 0.5 ahead of the filters, and the default patch's peaks come
to about -13 dBFS, about as loud as a lead sound of a typical synth, so that Gain 2 has room to
bring a sound up and the Amp 1 Distortion turned up has room before the limiter (until v0.5.0
Gain 2 powered up at 64, unity, about 6 dB louder; in v0.4.1, with Level 1 at 1.0, it was about 6 dB louder still;
until v0.4.0 Gain 2 powered up at 88, 1.96 times, with Mixer 2 Out Level at 0.5). Filter 1, the
second order, is on Audio In 1, and Gain 1, which has no CC, powers up at value 4, silent, so the
fourth order is heard alone until Gain 1 brings the second order in beside it, through the same
envelope and limiter.
The amp holds its output to -1.0 and +1.0, as a mixer holds its sum, so the gain cannot take the
output past one unit.

What would cross that is taken down first by a look-ahead limiter, Amp 1 Limiter Sw, which has no
CC and powers up on (value 124; off below value 64). Everything the amp puts out comes 1 ms (48
samples) late, and while it is in that delay the limiter has already seen it: where the level
would pass 0.9 (-0.9 dB), it brings the gain down over that 1 ms, before the peak arrives, so the
peak comes out at 0.9, and lets it back up over about 100 ms. It takes the peak from the last 25
to 50 ms, longer than a cycle of a note down to 20 Hz, so that on a held note it does not let the
gain up between the crests and take it down again at each one, which would ripple the sound at its
pitch. The gain moves smoothly, so where the clamp would cut corners into a sound and fold their
harmonics back below the audible band, the limiter does not: a sawtooth taken 12 dB past one unit
at A4 to A7 aliases -46 to -53 dB under 5 kHz with it, and -29 to -37 dB on the clamp. Off, the
output is just as late, and the clamp is reached. Limiting is heard on a loud passage as its peaks
held level, and the release as the sound coming back up after one. The default patch stays under
it, with Osc 1 on the sawtooth or on the pulse, and Amp 1 Gain 2 turned up to about value 86 (about 1.8 times)
starts to reach it. The filter's output
clip (linear up to 0.75) and a mixer's sum (held to one unit) still round or cut what goes past them: a sawtooth
driven 6 dB over into Filter 1 (Gain 1 x4) aliases -42 to -51 dB under 5 kHz at C3 to A7 (-42 and -45 dB at A6
and A7), and the sum of Mixer 2 taken to 1.5 (Osc 1, Osc 2 and the sub at full level) -57 dB or lower
(see [sim_aliasing/README.md](sim_aliasing/README.md)); keep the levels before the filters where the peaks only just
reach one unit, and bring the sound up with the amp instead.

Amp 1 Distortion (CC#95) drives the gained sound into a soft clip ahead of the limiter, from x1 at
value 4, where it powers up, to x32 at value 124, 6 dB every 24 values: a straight line up to one
unit, then a quadratic shoulder that lands on two units at three (below zero, one half as long, to
minus one and a half at minus two, so that even harmonics come too, with the DC that makes taken
off). What comes out is taken back down
by 15/16 of the drive in dB up to x16 (value 100), and by as much as there from x16 on, where
most of a sound is past the shoulder already, so the level stays within about 2 dB as the drive
goes up (a little up halfway, and a little down where it saturates hard), and the limiter holds what is left
over. At x1 nothing at the gains' unity reaches the shoulder, and the amp is as
it was; Gain 1 and Gain 2 turned up drive it too. The curve's part beyond the straight line goes
through first-order antiderivative anti-aliasing (ADAA), so a sample that reaches no shoulder passes
exactly, and past it the aliasing is lower: a sine at C5 to C8 driven x32 folds back -77 to -57 dB
under 5 kHz (-83 to -62 dB at x16, against -71 to -25 dB without it). After the curve, a 1-pole low pass, the tone, takes
the edge off the harmonics, more with more drive: none at x1, about 10 kHz halfway, 5 kHz at x32.

Amp 1 takes two modulations, Mod 1 In and Mod 2 In, and scales the gain by a crossfade of the
two: Amp 1 Mod 1/2 Mix (CC#36) runs in a straight line from Mod 1 In alone at 0.0 (value 4) to Mod 2 In
alone at 1.0 (value 124). The default patch puts EG 1 on Mod 1 In and EG 2 on Mod 2 In, and Mod 1/2
Mix powers up at 0.0, so EG 1 shapes the note, as it shapes the filters; value 124 hands the amp to
EG 2, an organ's envelope at power-up, and anything between blends the two, for a sustain that EG
1's short decay does not take down to nothing. Mod 1/2 Mix is smoothed as the gain is.

A mixer takes each of its four inputs at its own level, then adds them. Level runs from silent
at 0.0 (value 4) to full at 1.0 (value 124). Out Level then scales the sum, over the same range and at
0.5 by default, so one control can take a blend of two sources up and down together; it is
applied before the sum is held to its range, so turning it down also brings a sum that would have
been cut back inside it. The mixer puts out the sum on Out and the sum negated on Out Inv, so a
mixer with one input routed is a buffer, an attenuator or an inverter. A negative constant on
another input shifts a unipolar signal down.

The sum, after Out Level, is held to -1.0 and +1.0. An oscillator or the noise at full level
reaches half of that, so at an Out Level of 0.5 (Mixer 1's power-up) even three of them at full
level, 1.5 at most, come to 0.75 and nothing ordinary is cut; Out Level keeps that up to 0.67
(value 84). At Mixer 2's 1.0 two of them at full level just reach the limit and a third is cut, so
with Osc 2 or the noise brought up to full as well, take a Level or Out Level down. A narrow pulse is
the exception: its peak-to-peak stays one unit, but held round zero it spends most of its time
just below zero and spikes up to 0.95. Two of them stay inside at an Out Level of 0.5, but with the noise at full
level as well their spikes can meet its peaks and be cut, which an Out Level of 0.42 (value 54) or
less, or lower levels, prevents. What the limit stops is a mixer wired back to its own input, which would otherwise double every
sample until the number stopped being a number and took the oscillator or the filter with it.
The filter is held to the same one unit, by a curve rather than a corner: its output passes
untouched up to three quarters of a unit, well above anything the default patch reaches, and
above that bends smoothly onto the limit. Its resonant peak can climb past one unit on a sweep,
and rounding that off makes far weaker high harmonics than a hard edge would fold back down into
the note.

The three Chorus 1 parameters are unipolar and move in steps of 1/120. Rate is read as a note
number, a semitone a step, as LFO 1 Rate is: 0.015 Hz at value 4, 0.48 Hz at value 64 and 15.4 Hz at
value 124, the default divided and multiplied by 32. Depth is how far each tap swings either side of 5.33 ms, in a straight line from not at
all at value 4, through 2.63 ms at value 64, to 5.25 ms at value 124. Mix is each tap's share of its side's
crossfade: the dry input alone at value 4, half and half at value 64, and only the taps at value 124, a vibrato on each side, the two moving opposite ways.
Rate and Depth power up at value 64, and Mix at value 64 too, 0.5, half and half. The halves of the crossfade are what hold the chorus to one unit, so
at the default the dry signal is 6 dB down, and the sum with the tap makes up some of it.

The three Delay 1 parameters are unipolar and move in steps of 1/120, as every unipolar dial
does. Time runs in a straight line, 2.83 ms a step, from 0 at value 4 to 340 ms at value 124, and is
clipped to 2.83 ms at the bottom, so it holds 2.83 ms up to value 5; it is 170 ms at value 64. Turning
it bends the pitch of the repeats, by at most 25%, as a tape delay's would, and they reach the new
time a moment later. Feedback is the gain from the repeats back into the line, from 0 at value 4, a
single repeat, to 0.5 at value 124, where each repeat comes back 6 dB down and a little darker; it is
0.25 at value 64. Mix brings the repeats up to full at value 64 with the dry input at full, from the dry input alone at value 4,
and then takes the dry input down to none at value 124, where the repeats are alone. Time and Feedback power up at value 64 and Mix at
value 34, 0.25: the dry signal at full and the first repeat 12 dB under it.

Pitch 1 Glide is unipolar and moves in steps of 1/120, a semitone of time a step, as EG 1 Decay
does and over the same range: from about 10 ms at value 5 through 320 ms at value 64 to 10.24 s at value 124,
each the time to come within 1/1024 of the way, where a glide of an octave is a hundredth of a
semitone short; nine tenths of the way take a third of it. At value 4 and below, 0.0, the portamento
is off, and its output is its input exactly. The glide is exponential, quick at first and slowing
as it lands, as an analog synth's portamento is, and it starts from wherever the output is, so a
note played during a glide takes it over from there. It moves only while Gate In is on, from
0.25 up, as an envelope's gate is; with the gate off it holds, and Glide at 0.0 still passes the
input whatever the gate does. Gate In at Constant 1.0 glides on through the rests. The time is not smoothed: a change in it
changes only how fast the output moves, so it cannot step it. An output's Glide Sw off, below
value 64, takes that output to the input at once, mid-glide too, as Glide at 0.0 does; each
output has a glide of its own, so one switched on again glides on from where it is, with no step.

Osc 1 and Osc 2 each have a Pitch Mod 1 Sw and a Pitch Mod 2 Sw, on at power-up. Osc 1's Pitch
Mod 1 Sw is on CC#118, and the rest have no CC. One set off, below value 64, takes its Pitch Mod In off the pitch, the depth going to 0.0 as
smoothly as a Pitch Mod Amt moves, and keeps the Pitch Mod Amt for when it is on again; the pulse
width's modulation is not switched. So the envelope on Pitch Mod 1 In can sweep Osc 2 alone for a sync
sweep while Osc 1 holds the note.

### Examples

Each is given as what to do in the editor, then as the MIDI that does the same, which is what the
editor sends. They start from the default patch, Bass Lead (Recall Factory #8 in the editor, or
Program Change #8). A slider is on the Controls tab, with "Show favorites only" cleared for one that is no favorite, and so is a parameter with no CC, with "Show
parameters with no CC" ticked (it has a value on the Patch tab too); a wire, a CC# field and a run
order are on the Patch tab, where a wire ends on an input or on a parameter, and a parameter
unplugged reads its own CC or value again. A value is the 4 to 124 the editor shows.

- Vibrato: wired by default, the LFO, at full level (LFO 1 Level at value 124, where it powers up),
  going straight to the oscillator's Pitch Mod 2 input, so Osc 1 Pitch Mod 2 Amt brings it in: none at
  value 4, where it powers up, 50 cents either way at value 9, a semitone at value 14 and an octave at
  the top, and LFO 1 Rate sets the rate. As MIDI: CC#13 (the amount) and CC#3 (the rate)
- A vibrato on the mod wheel, as a GM2 sound module's: LFO 1 Level down to 4, 0.0, so the wheel
  on its Level Mod In brings the LFO in, and Osc 1 Pitch Mod 2 Amt at 9 makes the wheel's top 50
  cents either way, the Modulation Depth Range GM2 powers up at, or at 14 a semitone. As MIDI:
  CC#45 = 4, CC#13 = 9 or 14
- A bend range of 2 semitones, as a GM sound module's: Pitch 1 Bend Amt at 8. As MIDI: CC#57 = 8
- The LFO on the cutoff: wired by default too, on the filters' Mod 2 inputs, so Filter 2 Mod 2 Amt
  sweeps the cutoff with it, on top of the envelope on Mod 1 (Filter 1's follows, on the same CC).
  As MIDI: CC#25
- A second oscillator: wired by default too, on Mixer 2's second input, silent at power-up. Mixer 2
  Level 1 and Level 2 at 88 each put the two at 0.7, about as loud together as one at full level,
  Osc 2 beating slowly against Osc 1 from the 10 cents of its Pitch Fine at power-up. Osc 2 Pitch
  Coarse and Pitch Fine tune it, a semitone a step and 50 cents either way: Coarse at 76 an octave
  up, at 71 a fifth, and Fine at 64 in unison. As MIDI: CC#42 = 88, CC#20 = 88, CC#85 = 76 or 71,
  CC#76 = 64
- Noise: wired by default too, its Out on Mixer 2's fourth input beside the oscillators, so Mixer 2
  Level 4 brings it in under the note, at a level of 0.1 at value 16, and Level 1 at 4 takes the
  oscillator out, leaving the noise alone, through the filters; Noise 1 Color turns it from white to
  red. As MIDI: CC#23 = 16, CC#42 = 4, CC#115
- Keyboard tracking: wired by default as well, the pitch from Pitch 1 on the filters' Pitch inputs,
  so Filter 2 Pitch Amt sets how far the cutoff follows the keys (Filter 1's follows it): all the way
  at value 124, half way at value 64, and not at all at value 4, where it powers up; Pitch Pol, with
  no CC, turned below value 64 runs it the other way. As MIDI: CC#9; Pitch Pol in category 4
- The filter as a sine voice, playing its own oscillation in tune: Filter 2 Resonance at 124 makes it
  oscillate, Filter 2 Pitch Amt at 124 has the cutoff follow the keys, and Cutoff at 52 puts it on
  note 60 at note 60, and so on the note played everywhere; Filter 2 Mod 1 Amt at 4 takes the
  envelope off the cutoff, and Mixer 2 Level 1 at 4 takes the oscillator out, leaving the sine alone.
  It is within 5 cents of the note from middle C up, and 17 cents flat an octave below. As MIDI:
  CC#71 = 124, CC#9 = 124, CC#74 = 52, CC#24 = 4, CC#42 = 4
- A pitch envelope: wired by default too, the envelope on the oscillator's Pitch Mod 1 input, so
  Osc 1 Pitch Mod 1 Amt sets its depth: the note starts a semitone sharp at value 9, an octave at
  value 64 and two octaves at the top, and with EG 1 Sustain brought down to 4, 0.0, it falls back to
  pitch with the decay. As MIDI: CC#89, CC#30 = 4
- Noise as a modulation source, a random jitter of the cutoff: on the Patch tab, wire Noise 1 Out
  Red to Filter 1 and Filter 2 Mod 2 In, in the LFO's place, and Filter 2 Mod 2 Amt sets how much;
  Out White instead is finer still. The red is on no mixer, and Noise 1 Out, white at power-up, is
  heard only once Mixer 2 Level 4 brings it up, so neither is heard as well. As MIDI: CC#99 = 113,
  CC#98 = 31 and 36, CC#6 = 65 (64 for the white), then CC#25
- Filter cutoff driven by the envelope instead of its CC: on the Patch tab, wire EG 1 Out to Filter
  1 and Filter 2 Cutoff, the parameter itself. The envelope and the cutoff are both unipolar, so it
  opens the cutoff from the bottom of its dial to the top. As MIDI: CC#99 = 114, CC#98 = 66 and 78,
  CC#6 = 44
- Amp gain and filter cutoff share one CC: on the Patch tab, 74 in the CC# field of Amp 1 Gain 2.
  As MIDI: CC#99 = 115, CC#98 = 90, CC#6 = 74
- Amp at full level with no envelope: on the Patch tab, wire the constant +1.0 to Amp 1 Mod 1 In.
  As MIDI: CC#99 = 113, CC#98 = 39, CC#6 = 1
- Amp opened and closed by the note as an organ's, while EG 1 still shapes the filter: Amp 1 Mod 1/2
  Mix at 124 crossfades its modulation to Mod 2 In, EG 2. As MIDI: CC#36 = 124
- Disconnect the filters' Mod 1 inputs, and with them the envelope: on the Patch tab, unplug Filter
  1 and Filter 2 Mod 1 In (drag the input away, or click the wire and press Delete). As MIDI: CC#99 = 113, CC#98 = 30 and 35, CC#6 = 0
- A finer pitch envelope, 50 cents deep: on the Patch tab, wire EG 1 Out to Osc 1 Pitch Fine, which
  then sweeps the tuning from in tune up to 50 cents sharp, reached at half the envelope's peak. As
  MIDI: CC#99 = 114, CC#98 = 32, CC#6 = 44
- The envelope drives the filter harder as a note starts: on the Patch tab, wire EG 1 Out to Mixer 2
  Out Level, the filter's input level, which then goes from silence up to the top of its dial and
  back. As MIDI: CC#99 = 114, CC#98 = 64, CC#6 = 44
- Portamento: wired by default, Note Pitch reaching the oscillator through Pitch 1, so Pitch 1 Glide
  sets the time; at value 64 a glide covers nine tenths of the way in about a tenth of a second.
  Every note glides, played legato or not. On the Patch tab, a wire from Mod Wheel to Pitch 1 Glide
  takes the time from the wheel instead, so the wheel brings the portamento in. As MIDI: CC#5; the
  wire CC#99 = 114, CC#98 = 0, CC#6 = 8
- A mod wheel that bends the pitch up: on the Patch tab, wire Mod Wheel to Osc 1 and Osc 2 Pitch Mod
  2 In, in the LFO's place. The wheel is unipolar, so it bends only up from the note, as far as Osc 1
  Pitch Mod 2 Amt allows: two octaves at value 124, two semitones at value 14. As MIDI: CC#99 = 113,
  CC#98 = 14 and 19, CC#6 = 8, then CC#13
- A pitch envelope that rises into the note: on the Patch tab, wire EG 1 Out Inv, the envelope
  negated, to Osc 1 and Osc 2 Pitch Mod 1 In. With Osc 1 Pitch Mod 1 Amt at the top the note starts
  two octaves flat, and with EG 1 Sustain brought down to 4, it rises back to pitch with the decay.
  As MIDI: CC#99 = 113, CC#98 = 13 and 18, CC#6 = 45, then CC#89 = 124, CC#30 = 4
- A mod wheel that closes the filter as it rises: on the Patch tab, wire Mod Wheel Inv to Filter 1
  and Filter 2 Mod 2 In, in the LFO's place. With Filter 2 Mod 2 Amt at 64, the wheel closes the
  filter from Cutoff down, an octave at its top (two with the amount at the top). As MIDI: CC#99 =
  113, CC#98 = 31 and 36, CC#6 = 10, then CC#25 = 64
- A breath controller that opens the filter: on the Patch tab, wire Breath to Filter 1 and Filter 2
  Mod 1 In, in the envelope's place, and Filter 2 Mod 1 Amt sets how far: at its power-up value 28,
  blowing opens the cutoff two octaves above Cutoff, and at the top ten octaves (Mod 1 Pol is +1.0),
  as far as the top of the range: with Cutoff at the bottom, the breath sweeps the whole range. As
  MIDI: CC#99 = 113, CC#98 = 30 and 35, CC#6 = 12, then CC#24 and CC#74
- A knob that detunes Osc 2: on the Patch tab, wire General 1 Bipolar to Osc 2 Pitch Fine, so the
  knob on CC#16 moves it from -50 to +50 cents, in tune at value 64, heard with Osc 2 brought in
  (Mixer 2 Level 1 and Level 2 at 88). As MIDI: CC#99 = 114, CC#98 = 46, CC#6 = 20, then CC#16
- A knob that crossfades the oscillators: on the Patch tab, wire General 1 Sin to Mixer 2 Level 1
  and General 1 Cos to Level 2, so the knob on CC#16 takes Osc 2 out as it brings Osc 1 in, at equal
  power: at value 64 both are at 0.707, about as loud as one at full level. As MIDI: CC#99 = 114,
  CC#98 = 60, CC#6 = 23 and CC#98 = 61, CC#6 = 22, then CC#16
- A pitch bend for Osc 2 alone: with Osc 2 brought in (Mixer 2 Level 1 and Level 2 at 88), Pitch 1
  Out 1 Bend Sw off, so the wheel bends Osc 2 against Osc 1, which holds its note with the filter;
  with Osc 2 Sync Sw on, the wheel sweeps the sync sound. As MIDI: CC#42 = 88, CC#20 = 88, CC#119 =
  4, CC#112 = 124
- A sync sweep: Mixer 2 Level 1 at 4 and Level 2 at 124 put Osc 2 alone on the mixer, Osc 2 Sync Sw
  on syncs it, Osc 1 Pitch Mod 1 Sw off keeps Osc 1 on the note it is synced to, and Osc 1 Pitch Mod
  1 Amt turned up then sweeps Osc 2 alone with the envelope (Osc 2's amount follows it, on the same
  CC). As MIDI: CC#42 = 4, CC#20 = 124, CC#112 = 124, CC#118 = 4, then CC#89
- The envelope on the resonance: on the Patch tab, wire EG 2 Out to Filter 1 and Filter 2 Resonance,
  the parameters themselves, so that the peak rises as a note starts and falls back with the decay:
  EG 2 Sustain at 4 and EG 2 Decay set how fast. EG 2 is on the amp's Mod 2 In, which the amp does not
  hear at its power-up Mod 1/2 Mix, so it is free for this; EG 2 Level, with no CC, at 112 stops the
  peak at value 112, just below where the filter oscillates (118). As MIDI: CC#99 = 114, CC#98 = 67
  and 79, CC#6 = 46; CC#99 = 116, CC#98 = 17, CC#6 = 112; then CC#54 = 4 and CC#53
- The envelope on the wave, a pulse that turns into a sawtooth: on the Patch tab, wire EG 2 Out to Osc
  1 Wave, the morph itself, so that a note starts at the pulse end and slides to the sawtooth as EG 2
  decays, with EG 2 Sustain at 4 and EG 2 Decay setting how fast. As MIDI: CC#99 = 114, CC#98 = 29,
  CC#6 = 46, then CC#54 = 4 and CC#53
- A ring modulator: on the Patch tab, wire Osc 2 Out to Amp 1 Mod 2 In, and Amp 1 Mod 1/2 Mix at 124
  makes the amp multiply the filtered Osc 1 by Osc 2, which swings both ways and so inverts it every
  other half cycle: what comes out is the sum and the difference of the two pitches. The envelope is
  then off the amp, so wire EG 1 Out to Mixer 2 Out Level, the filters' input level, to close the
  sound between the notes (a parameter, smoothed, so the attack takes about 10 ms at the least).
  Osc 2 at full level reaches half a unit, so Amp 1 Gain 2 at 64, unity, makes up for it. Osc 2 Pitch
  Coarse and Fine set the second pitch: at 76 and 64, an octave up in tune, it sounds harmonic, and
  off the semitones a bell. As MIDI: CC#99 = 113, CC#98 = 40, CC#6 = 60; CC#99 = 114, CC#98 = 64,
  CC#6 = 44; then CC#36 = 124, CC#15 = 64, CC#85 and CC#76
- Take the filters out of the chain: on the Patch tab, wire Mixer 2 Out to Amp 1 Audio In 2, the
  amp's second audio input, the one heard. The filters keep running and keep their slots; nothing
  reads them. As MIDI: CC#99 = 113, CC#98 = 38, CC#6 = 66
- The two filters side by side, a low pass and a high pass: with "Show parameters with no CC"
  ticked, Filter 2 Gain 1 up to 64 and Gain 2 down to 4, so that it takes Mixer 2 rather than Filter
  1, and Amp 1 Gain 1 up to 64 brings Filter 1 in beside it; then, on the Patch tab, 0 in the CC#
  field of Filter 1 Mode takes it off CC#39, and its value at 64 makes it the high pass, so
  that Cutoff moves a low pass and a high pass at once. As MIDI: CC#99 = 116, CC#98 = 81, CC#6 = 64,
  CC#98 = 82, CC#6 = 4, CC#98 = 89, CC#6 = 64; CC#99 = 115, CC#98 = 65, CC#6 = 0; CC#99 = 116, CC#98
  = 65, CC#6 = 64
- Echoes that only come in with the mod wheel: on the Patch tab, wire Mod Wheel to Delay 1 Mix. The
  wheel powers up at 0.0, so the output is dry until it moves. As MIDI: CC#99 = 114, CC#98 = 97,
  CC#6 = 8
- Chorus that only comes in with the mod wheel: on the Patch tab, wire Mod Wheel to Chorus 1 Mix,
  so the output stays mono until the wheel moves. As MIDI: CC#99 = 114, CC#98 = 94, CC#6 = 8
- Leave the chorus out of the sound, keeping the delay: on the Patch tab, wire Amp 1 Out to Delay 1
  Audio In L and Audio In R. The chorus keeps running and nothing reads it, and the output is then
  mono. As MIDI: CC#99 = 113, CC#98 = 42 and 43, CC#6 = 78
- Echoes ahead of the filters: on the Patch tab, wire Osc 1 Out to Delay 1 Audio In L, Delay 1 Out L
  to Filter 1 Audio In 1, and Chorus 1 Out L and Out R to the final output's L and R, the chorus
  still taking the amp. The repeats then go through the filters and the amp's envelope as the note
  does, so they die away with it. Delay 1 still runs after the filters, which read it a sample
  late; for an echo that does not matter. As MIDI: CC#99 = 113, CC#98 = 42, CC#6 = 56; CC#98 = 27,
  CC#6 = 84; CC#98 = 44 and 45, CC#6 = 79 and 80

### Notes

- Module inputs (category 1) are read every sample (EG 1's and EG 2's Gate In and LFO 1's Rate Mod In every fourth; since v0.12.0,
  each filter's Pitch, Mod 1 and Mod 2 In, and LFO 1's Level Mod In and Reset In every sample, every fourth before) and are not
  smoothed, but for the mod wheel, the breath controller and the general controls, which a module input other than a gate
  input takes smoothed; parameters (category 2) are read once per buffer and are smoothed by their
  destination. Route a fast source through a module input, a stepped one through a parameter
- An audio-rate source on a module input read every fourth sample is sampled there (12 kHz), so its partials above 6 kHz
  fold back about 12 kHz as inharmonic sidebands. Since v0.12.0 the filters' Pitch, Mod 1 and Mod 2 In are read every
  sample, with the part of their coefficients by the cutoff computed every sample (the part by the resonance every fourth), so an oscillator on the cutoff (an FM of the filter) no longer
  folds back (-82 to -69 dB below 5 kHz, Osc 2 straight on Filter 2 Mod 2 In at Filter Mod 2 Amt 34 to 124, C3 to C5;
  -35 to -23 dB before), and LFO 1's Level Mod In and Reset In too. LFO 1's Rate Mod In and the envelopes' Gate In stay at
  every fourth sample, which costs less: they are for slow sources, and an oscillator on them is read only at those steps
- The smoothing takes two stages (10.7 ms average delay, 99% in 35 ms at 48 kHz), which round off
  the steps of a controller sending sparse CCs (e.g. every 20 ms). What multiplies the audio --
  levels, gains, mixes, an oscillator's Wave, a filter's Mode -- is smoothed every 4 samples; the
  rates, depths and times every 16, which costs a quarter as much and steps nothing that is heard,
  in the same time. The oscillators' Pitch Coarse and Pitch
  Fine are not smoothed, so that the pitch follows right away, and neither is Pitch 1 Glide, which
  cannot step what it sets, nor the envelopes' Attack, Decay and Sustain, which each envelope's own curve
  already moves between
- A source may point at any slot number. A free one reads 0 until something writes it, which
  leaves a parameter pointed at one at the bottom of a unipolar dial or the middle of a bipolar
  one; 127, a parameter's own control slot, reads 0 as a module input's source
- A parameter clamps its value to its own range, 0.0 to 1.0 or -0.5 to +0.5, and its control slot
  holds that same range. Mod Wheel routed to a module input runs one way, as an envelope does
- The NRPN CCs are stored as ordinary controls too, so a parameter may be mapped to CC#6 -- which
  then moves it every time a patch edit is sent
- A feedback loop through the bus -- a mixer wired back to its own input at a level below full,
  directly or through other modules -- decays toward zero and lands on it: the synth runs with
  flush-to-zero, on the device and in the C simulators alike, so a denormal comes out as 0.0. The
  CRuby simulator has no such mode, and there it can settle on a denormal, which x86 computes
  slowly
- Some patches fold back above the band (aliasing), as the oscillators' and the LFO's own edges are
  rounded off but what a patch does to them afterwards is not. It shows most with:
    - an oscillator on another's audio path through Amp 1 Mod In (a ring modulator): the sums of their
      partials go past 24 kHz, the most with two sawtooths or pulses
    - an oscillator on another's Pitch Mod In or PW Mod In (FM, PWM at an audio rate): the sidebands go
      past 24 kHz, the more the deeper and the higher the note
    - a mixer summing past one unit, where it clamps: a hard clip
    - an audio signal on LFO 1 Reset In, or LFO 1 Out S&H on the audio path: steps not rounded off
    - an oscillator above C8 (see Ranges worth knowing)

  To soften it: take Osc 1 Out Sub, a sine, as the other side of a ring modulator or an FM, which
  has no partials to add; put a low pass after it; and keep a mixer's levels so that it stays
  under one unit
