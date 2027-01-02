```
  [MIDI Synthesizer]                                              Date: 2026-12-28                      
  Model: SPMS-1 (type-2)          MIDI Implementation Chart       Version: 0.18.0                       
+-------------------------------+---------------+---------------+--------------------------------------+
| Function...                   | Transmitted   | Recognized    | Remarks                              |
+-------------------------------+---------------+---------------+--------------------------------------+
| Basic        Default          | x             | 1             |                                      |
| Channel      Changed          | x             | x             |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Mode         Default          | x             | Mode 4        |                                      |
|              Messages         | x             | x             |                                      |
|              Altered          | ************* |               |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Note                          | x             | 0-127         |                                      |
| Number       : True Voice     | ************* | 0-120         |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Velocity     Note ON          | x             | x             |                                      |
|              Note OFF         | x             | x             |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| After        Key's            | x             | x             |                                      |
| Touch        Ch's             | x             | x             |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Pitch Bend                    | x             | o             | Pitch 1 Bend In, +-12 Semitones      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Control                   102 | x             | o             | Osc 1 Wave (Saw to Pulse)            |
| Change                    104 | x             | o             | Osc 2 Wave (Saw to Pulse)            |
|                            89 | x             | o             | Osc Pitch Mod 1 Amt (EG)             |
|                            13 | x             | o             | Osc Pitch Mod 2 Amt (LFO)            |
|                            47 | x             | o             | Osc 1 PW (0% to 100%)                |
|                             8 | x             | o             | Osc 1 PW Mod 1 Amt (EG)              |
|                           103 | x             | o             | Osc 1 PW Mod 2 Amt (LFO)             |
|                            85 | x             | o             | Osc 2 Pitch Coarse (+-60 Semitones)  |
|                            76 | x             | o             | Osc 2 Pitch Fine (+-50 Cents)        |
|                           118 | x             | o             | Osc 1 Pitch Mod 1 Sw [Off|On]        |
|                           112 | x             | o             | Osc 2 Sync Sw [Off|On]               |
|                            74 | x             | o             | Filter Cutoff                        |
|                            71 | x             | o             | Filter 2 Resonance                   |
|                            31 | x             | o             | Filter Drive (x1 to x32)             |
|                            24 | x             | o             | Filter Mod 1 Amt (EG)                |
|                            25 | x             | o             | Filter Mod 2 Amt (LFO)               |
|                           117 | x             | o             | Filter Mod 1 Pol (-1 to +1)          |
|                             9 | x             | o             | Filter Pitch Amt                     |
|                            39 | x             | o             | Filter Mode (LP, BR, HP, BP, LP)     |
|                           116 | x             | o             | Filter 1 Mode $1                     |
|                            48 | x             | o             | Filter 1 Cutoff $1                   |
|                            49 | x             | o             | Filter 1 Resonance $1                |
|                            41 | x             | o             | Filter 1 Drive $1                    |
|                           114 | x             | o             | Filter 1 Pitch Amt $1                |
|                            50 | x             | o             | Filter 1 Mod 1 Amt (EG) $1           |
|                            83 | x             | o             | Filter 1 Mod 1 Pol $1                |
|                            51 | x             | o             | Filter 1 Mod 2 Amt (LFO) $1          |
|                            42 | x             | o             | Mixer 2 Level 1 (Osc 1 Level)        |
|                            20 | x             | o             | Mixer 2 Level 2 (Osc 2 Level)        |
|                            21 | x             | o             | Mixer 2 Level 3 (Osc 1 Sub Level)    |
|                            23 | x             | o             | Mixer 2 Level 4 (Noise Level)        |
|                           115 | x             | o             | Noise Color (White to Red)           |
|                            15 | x             | o             | Amp Gain 2                           |
|                            95 | x             | o             | Amp Distortion (x1 to x32)           |
|                            36 | x             | o             | Amp Mod 1/2 Mix (EG 1 to EG 2)       |
|                            73 | x             | o             | EG 1 Attack (Time)                   |
|                            75 | x             | o             | EG 1 Decay (Time)                    |
|                            30 | x             | o             | EG 1 Sustain (Level)                 |
|                           105 | x             | o             | EG 1/2 Release Sw [Off|On]           |
|                            52 | x             | o             | EG 2 Attack (Time)                   |
|                            53 | x             | o             | EG 2 Decay (Time)                    |
|                            54 | x             | o             | EG 2 Sustain (Level)                 |
|                             3 | x             | o             | LFO Rate                             |
|                            45 | x             | o             | LFO Level                            |
|                            33 | x             | o             | LFO Wave (Triangle to Square)        |
|                           113 | x             | o             | LFO Reset Sw [Off|On]                |
|                            93 | x             | o             | Chorus Mix                           |
|                            58 | x             | o             | Chorus Rate                          |
|                            59 | x             | o             | Chorus Depth                         |
|                            90 | x             | o             | Delay Time                           |
|                            94 | x             | o             | Delay Mix                            |
|                            92 | x             | o             | Delay Feedback                       |
|                             5 | x             | o             | Pitch Glide (Portamento Time)        |
|                            34 | x             | o             | Pitch Out 1/2 Glide Sw [Off|On]      |
|                            57 | x             | o             | Pitch Bend Amt (Pitch Bend Range)    |
|                           119 | x             | o             | Pitch Out 1 Bend Sw [Off|On]         |
|                            22 | x             | o             | Pitch Stretch                        |
|                             1 | x             | o             | Mod Wheel (Unipolar)                 |
|                             2 | x             | o             | Breath (Unipolar)                    |
|                            16 | x             | o             | General 1 (Unipolar, 13 forms)       |
|                            17 | x             | o             | General 2 (Unipolar, 13 forms)       |
|                            99 | x             | o             | NRPN MSB (112-117)                   |
|                            98 | x             | o             | NRPN LSB                             |
|                             6 | x             | o             | Data Entry MSB (NRPN value)          |
|                       101,100 | x             | o             | RPN select: suspends NRPN data entry |
+-------------------------------+---------------+---------------+--------------------------------------+
| Program                       | x             | o             | 0-7: kept (Save), 8-15: factory      |
| Change       : True #         | ************* | 0-15          |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| System Exclusive              | x             | o             | Patch, name, editor data (Patching)  |
+-------------------------------+---------------+---------------+--------------------------------------+
| System       : Song Pos       | x             | x             |                                      |
| Common       : Song Sel       | x             | x             |                                      |
|              : Tune           | x             | x             |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| System       : Clock          | x             | x             |                                      |
| Real Time    : Commands       | x             | x             |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Aux          : All Sound OFF  | x             | o 120         | As All Notes OFF                     |
| Messages     : Reset All Ctrl | x             | o 121         | Pitch Bend, CC 1 and NRPN selection  |
|              : Local ON/OFF   | x             | x             |                                      |
|              : All Notes OFF  | x             | o 123-127     |                                      |
|              : Active Sense   | x             | x             |                                      |
|              : Reset          | x             | x             |                                      |
+-------------------------------+---------------+---------------+--------------------------------------+
| Notes                         | Control Change 4-124, centered on 64. NRPN is 7-bit, CC 6 only.      |
|                               | Dump (NRPN 117/6) transmits the patch as the editor sends one: NRPN  |
|                               | (CC 99, 98 and 6), the CC values, and the name and the editor data   |
|                               | (SysEx), by the port that it came from (see Patching)                |
|                               | $1: In the factory programs #10 and #11, whose Filter 1 is a high    |
|                               | pass of its own; the other Filter CCs are of Filter 2 alone in them  |
+-------------------------------+----------------------------------------------------------------------+
  Mode 1: Omni On,  Poly          Mode 2: Omni On,  Mono          o: Yes                                
  Mode 3: Omni Off, Poly          Mode 4: Omni Off, Mono          x: No                                 
```
