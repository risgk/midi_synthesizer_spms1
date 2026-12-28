# MIDI Synthesizer SPMS-1 (type-2) on R2P2 (PicoRuby or FemtoRuby), Raspberry Pi Pico 2: save this as /home/app.rb,
# which R2P2 runs at power-up
#
# It sends the default patch as MIDI, then passes UART MIDI IN (GP5, 31250 bps) on to the synth, and plays a phrase until
# MIDI comes. The synth powers up with this patch already: it is here to be changed, a value, a wire (INPUTS) or the CC of a
# control (see spms1_patching.md for the numbers).
require 'gpio'
require 'uart'
require 'spms1_type2'

# patch_gen patch (the tables below are written from spms1_patch.yaml)
# The modules, in the order they run (NRPN category 0)
ORDER = [
  1,         # Pitch 1
  2,         # EG 1
  3,         # EG 2
  4,         # LFO 1
  5,         # Mixer 1
  6,         # Osc 1
  7,         # Osc 2
  8,         # Noise 1
  9,         # Mixer 2
  10,        # Filter 1
  11,        # Filter 2
  12,        # Amp 1
  13,        # Chorus 1
  14,        # Delay 1
]

# What each input takes, by Signal ID (category 1)
INPUTS = [
  5,         # Pitch 1 Pitch In <- NOTE_PITCH
  6,         # Pitch 1 Gate In <- NOTE_GATE
  7,         # Pitch 1 Bend In <- PITCH_BEND
  6,         # EG 1 Gate In <- NOTE_GATE
  6,         # EG 2 Gate In <- NOTE_GATE
  0,         # LFO 1 Rate Mod In <- NONE
  8,         # LFO 1 Level Mod In <- MOD_WHEEL
  6,         # LFO 1 Reset In <- NOTE_GATE
  0,         # Mixer 1 In 1 <- NONE
  0,         # Mixer 1 In 2 <- NONE
  0,         # Mixer 1 In 3 <- NONE
  0,         # Mixer 1 In 4 <- NONE
  42,        # Osc 1 Pitch In <- PITCH_1_OUTPUT_1
  44,        # Osc 1 Pitch Mod 1 In <- EG_1_OUTPUT
  48,        # Osc 1 Pitch Mod 2 In <- LFO_1_OUTPUT
  44,        # Osc 1 PW Mod 1 In <- EG_1_OUTPUT
  48,        # Osc 1 PW Mod 2 In <- LFO_1_OUTPUT
  43,        # Osc 2 Pitch In <- PITCH_1_OUTPUT_2
  44,        # Osc 2 Pitch Mod 1 In <- EG_1_OUTPUT
  48,        # Osc 2 Pitch Mod 2 In <- LFO_1_OUTPUT
  44,        # Osc 2 PW Mod 1 In <- EG_1_OUTPUT
  48,        # Osc 2 PW Mod 2 In <- LFO_1_OUTPUT
  57,        # Osc 2 Sync In <- OSC_1_OUTPUT_SAW
  56,        # Mixer 2 In 1 <- OSC_1_OUTPUT
  60,        # Mixer 2 In 2 <- OSC_2_OUTPUT
  59,        # Mixer 2 In 3 <- OSC_1_OUTPUT_SUB
  63,        # Mixer 2 In 4 <- NOISE_1_OUTPUT
  66,        # Filter 1 Audio In 1 <- MIXER_2_OUTPUT
  0,         # Filter 1 Audio In 2 <- NONE
  42,        # Filter 1 Pitch In <- PITCH_1_OUTPUT_1
  44,        # Filter 1 Mod 1 In <- EG_1_OUTPUT
  48,        # Filter 1 Mod 2 In <- LFO_1_OUTPUT
  66,        # Filter 2 Audio In 1 <- MIXER_2_OUTPUT
  68,        # Filter 2 Audio In 2 <- FILTER_1_OUTPUT
  42,        # Filter 2 Pitch In <- PITCH_1_OUTPUT_1
  44,        # Filter 2 Mod 1 In <- EG_1_OUTPUT
  48,        # Filter 2 Mod 2 In <- LFO_1_OUTPUT
  68,        # Amp 1 Audio In 1 <- FILTER_1_OUTPUT
  73,        # Amp 1 Audio In 2 <- FILTER_2_OUTPUT
  44,        # Amp 1 Mod 1 In <- EG_1_OUTPUT
  46,        # Amp 1 Mod 2 In <- EG_2_OUTPUT
  78,        # Chorus 1 Audio In <- AMP_1_OUTPUT
  79,        # Delay 1 Audio In L <- CHORUS_1_OUTPUT_L
  80,        # Delay 1 Audio In R <- CHORUS_1_OUTPUT_R
  84,        # L <- DELAY_1_OUTPUT_L
  85,        # R <- DELAY_1_OUTPUT_R
  64,        # LFO 1 S&H In <- NOISE_1_OUTPUT_WHITE
]

# Each control's CC, 0 for none (category 3), and its value (category 4)
CONTROLS = [
  5, 4,      # Pitch 1 Glide
  34, 124,   # Pitch 1 Out 1 Glide Sw
  34, 124,   # Pitch 1 Out 2 Glide Sw
  57, 28,    # Pitch 1 Bend Amt
  0, 124,    # Pitch 1 Bend Pol
  119, 124,  # Pitch 1 Out 1 Bend Sw
  0, 124,    # Pitch 1 Out 2 Bend Sw
  22, 4,     # Pitch 1 Stretch
  73, 4,     # EG 1 Attack
  75, 88,    # EG 1 Decay
  30, 124,   # EG 1 Sustain
  105, 124,  # EG 1 Release Sw
  0, 124,    # EG 1 Level
  52, 4,     # EG 2 Attack
  53, 4,     # EG 2 Decay
  54, 124,   # EG 2 Sustain
  105, 124,  # EG 2 Release Sw
  0, 124,    # EG 2 Level
  33, 4,     # LFO 1 Wave
  3, 72,     # LFO 1 Rate
  45, 124,   # LFO 1 Level
  0, 124,    # LFO 1 Rate Mod Amt
  0, 124,    # LFO 1 Level Mod Amt
  113, 4,    # LFO 1 Reset Sw
  0, 4,      # Mixer 1 Level 1
  0, 4,      # Mixer 1 Level 2
  0, 4,      # Mixer 1 Level 3
  0, 4,      # Mixer 1 Level 4
  0, 64,     # Mixer 1 Out Level
  102, 4,    # Osc 1 Wave
  47, 64,    # Osc 1 PW
  0, 64,     # Osc 1 Pitch Coarse
  0, 64,     # Osc 1 Pitch Fine
  89, 4,     # Osc 1 Pitch Mod 1 Amt
  0, 76,     # Osc 1 Pitch Mod 1 Pol
  118, 124,  # Osc 1 Pitch Mod 1 Sw
  13, 4,     # Osc 1 Pitch Mod 2 Amt
  0, 76,     # Osc 1 Pitch Mod 2 Pol
  0, 124,    # Osc 1 Pitch Mod 2 Sw
  8, 4,      # Osc 1 PW Mod 1 Amt
  0, 124,    # Osc 1 PW Mod 1 Pol
  103, 4,    # Osc 1 PW Mod 2 Amt
  0, 124,    # Osc 1 PW Mod 2 Pol
  104, 4,    # Osc 2 Wave
  0, 64,     # Osc 2 PW
  85, 64,    # Osc 2 Pitch Coarse
  76, 76,    # Osc 2 Pitch Fine
  89, 4,     # Osc 2 Pitch Mod 1 Amt
  0, 76,     # Osc 2 Pitch Mod 1 Pol
  0, 124,    # Osc 2 Pitch Mod 1 Sw
  13, 4,     # Osc 2 Pitch Mod 2 Amt
  0, 76,     # Osc 2 Pitch Mod 2 Pol
  0, 124,    # Osc 2 Pitch Mod 2 Sw
  0, 4,      # Osc 2 PW Mod 1 Amt
  0, 124,    # Osc 2 PW Mod 1 Pol
  0, 4,      # Osc 2 PW Mod 2 Amt
  0, 124,    # Osc 2 PW Mod 2 Pol
  112, 4,    # Osc 2 Sync Sw
  115, 4,    # Noise 1 Color
  0, 124,    # Noise 1 Level
  42, 64,    # Mixer 2 Level 1
  20, 4,     # Mixer 2 Level 2
  21, 4,     # Mixer 2 Level 3
  23, 4,     # Mixer 2 Level 4
  0, 124,    # Mixer 2 Out Level
  39, 4,     # Filter 1 Mode
  74, 88,    # Filter 1 Cutoff
  0, 4,      # Filter 1 Resonance
  31, 4,     # Filter 1 Drive
  0, 64,     # Filter 1 Gain 1
  0, 4,      # Filter 1 Gain 2
  9, 4,      # Filter 1 Pitch Amt
  0, 124,    # Filter 1 Pitch Pol
  24, 28,    # Filter 1 Mod 1 Amt
  117, 124,  # Filter 1 Mod 1 Pol
  25, 4,     # Filter 1 Mod 2 Amt
  0, 76,     # Filter 1 Mod 2 Pol
  39, 4,     # Filter 2 Mode
  74, 88,    # Filter 2 Cutoff
  71, 64,    # Filter 2 Resonance
  31, 4,     # Filter 2 Drive
  0, 4,      # Filter 2 Gain 1
  0, 64,     # Filter 2 Gain 2
  9, 4,      # Filter 2 Pitch Amt
  0, 124,    # Filter 2 Pitch Pol
  24, 28,    # Filter 2 Mod 1 Amt
  117, 124,  # Filter 2 Mod 1 Pol
  25, 4,     # Filter 2 Mod 2 Amt
  0, 76,     # Filter 2 Mod 2 Pol
  0, 4,      # Amp 1 Gain 1
  15, 46,    # Amp 1 Gain 2
  95, 4,     # Amp 1 Distortion
  36, 4,     # Amp 1 Mod 1/2 Mix
  0, 124,    # Amp 1 Limiter Sw
  93, 64,    # Chorus 1 Mix
  58, 64,    # Chorus 1 Rate
  59, 64,    # Chorus 1 Depth
  94, 34,    # Delay 1 Mix
  90, 64,    # Delay 1 Time
  92, 64,    # Delay 1 Feedback
  1, 4,      # Mod Wheel
  2, 4,      # Breath
  16, 4,     # General 1
  17, 4,     # General 2
]
PARAMETERS_SIZE = 100  # the controls that are parameters of modules, first in CONTROLS
PLAYED = [100, 101]  # Mod Wheel and Breath: no value kept
# patch_gen end

def send_patch(synth)
  synth.nrpn(117, 0, 127)  # Mute on
  ORDER.each_with_index { |id, i| synth.nrpn(112, i, id) }
  INPUTS.each_with_index { |id, i| synth.nrpn(113, i, id) }
  PARAMETERS_SIZE.times { |i| synth.nrpn(114, i, 127) }  # each parameter takes its own control
  (CONTROLS.size / 2).times do |i|
    cc = CONTROLS[i * 2]
    value = CONTROLS[i * 2 + 1]
    synth.nrpn(115, i, cc)
    synth.nrpn(116, i, value) unless PLAYED.include?(i)
    synth.control_change(cc, value) if cc > 0
  end
  synth.nrpn(117, 0, 0)  # Mute off
end

# I2S, with the pins of Pimoroni Pico Audio Pack; for another DAC, SPMS1.new(data_pin: 9, bclk_pin: 10, mute_off_pin: -1),
# and for PWM audio, without a DAC, SPMS1.new(audio: :pwm, pwm_l_pin: 28, pwm_r_pin: 27)
synth = SPMS1.new
send_patch(synth)

GPIO.new(5, GPIO::IN | GPIO::PULL_UP)  # RX: no noise taken as MIDI with nothing connected
midi_in = UART.new(unit: :RP2040_UART1, txd_pin: 4, rxd_pin: 5, baudrate: 31_250)

# Anything but the System Real Time messages, which some devices send all the time (Timing Clock, Active Sensing)
def played?(data)
  data.bytesize.times { |i| return true if data.getbyte(i) < 0xF8 }
  false
end

PHRASE = [48, 60, 55, 63, 58, 60, 67, 70]
STEP_MS = 125
GATE_MS = 100

phrase = true
note = nil  # the one that sounds
start_ms = Machine.board_millis
report_ms = start_ms
while true
  data = midi_in.read
  if data
    if phrase && played?(data)
      synth.note_off(note) if note
      phrase = false
    end
    synth.write(data)
  end

  now_ms = Machine.board_millis
  if phrase
    elapsed_ms = now_ms - start_ms
    gate = elapsed_ms % STEP_MS < GATE_MS
    if gate && !note
      note = PHRASE[elapsed_ms / STEP_MS % PHRASE.size]
      synth.note_on(note)
    elsif !gate && note
      synth.note_off(note)
      note = nil
    end
  end

  if now_ms - report_ms >= 4000
    report_ms = now_ms
    status = synth.status
    puts "max: #{status[:max_us]} of #{status[:budget_us]} us, underruns: #{status[:underruns]}"
  end
  sleep_ms 1
end
