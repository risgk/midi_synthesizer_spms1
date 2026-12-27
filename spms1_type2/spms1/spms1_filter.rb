module Spms1
  # ZDF (zero-delay feedback) / TPT (topology-preserving transform) state variable filter, with a
  # nonlinear leak on the band pass integrator, solved within the sample by one step of Newton's
  # method, and one on the low pass integrator (since v0.11.0), which the Drive saturates. It puts out its low pass, high pass and band pass at once, each through a DC blocker
  # and the output clip of its own, and the three mixed by Mode: process returns the mix, and
  # output_lp, output_br, output_hp and output_bp give the low pass, the band reject (the low pass
  # and the high pass summed, a notch at the cutoff), the high pass and the band pass. The audio input drives it as it
  # arrives, so how hard is set ahead of it: by Mixer 2 Out Level in the default patch. That is
  # what decides how far the band pass runs into the leak, which the resonant peak reaches first:
  # the pass band itself stays nearly clean.
  # This implementation is not oversampled; the nonlinear behavior is kept intentionally simple.
  # Reference: https://www.discodsp.net/VAFilterDesign_2.1.2.pdf (The Art of VA Filter Design, by Vadim Zavalishin)
  # Reference: https://www.kvraudio.com/forum/viewtopic.php?t=349859 (Cheap non-linear zero-delay filters, by mystran)
  # Reference: https://jatinchowdhury18.medium.com/complex-nonlinearities-episode-4-nonlinear-biquad-filters-ae6b3f23cb0e (by Jatin Chowdhury)
  # The part of the coefficients by the cutoff is recomputed every sample (since v0.12.0; every 4 samples and ramped
  # between before), so that a modulation at an audio rate (an oscillator on the cutoff) is not sampled at the control
  # rate, which folded back its partials above f_s / 8: a table lookup and a division every sample. The part by the
  # resonance (k, the leak of the low pass, and the output level) stays at the control rate, as the resonance is not
  # modulated at an audio rate (see update_resonance). The parameters feeding them are smoothed at the control rate.
  class Filter
    # What leaves the filter, as opposed to what circulates inside it: exactly linear up to
    # OUTPUT_KNEE, then a quadratic shoulder that reaches OUTPUT_LIMIT with zero slope at
    # OUTPUT_CEILING. The limit is one unit, the widest thing the bus carries. A cubic here would have
    # no linear region and bend everything it passed -- 0.3 dB and a 1% third harmonic at half a
    # unit -- making the output clip, not the loop, the filter's main source of distortion. The
    # default patch peaks near 0.3 (Osc 1 alone, at Mixer 2 Level 1 0.5), under the knee, so it leaves untouched. The shoulder's curvature
    # steps at the knee, so what crosses it gains odd harmonics of every order rather than just the
    # third, falling as 1/n^3; a hard clamp, stepping in slope, falls as 1/n^2.
    OUTPUT_LIMIT       = 1.0
    OUTPUT_KNEE        = 0.75
    OUTPUT_CEILING     = OUTPUT_LIMIT + OUTPUT_LIMIT - OUTPUT_KNEE
    OUTPUT_FLOOR       = -OUTPUT_CEILING
    # 1 / (4 * (limit - knee)) for the shoulder: e^2 / 4 over the excess e past the knee, which at
    # 2 * (limit - knee) (the ceiling) takes off limit - knee, where the slope is zero.
    OUTPUT_KNEE_SCALE  = 1.0 / (4.0 * (OUTPUT_LIMIT - OUTPUT_KNEE))

    # The band pass integrator leaks at LEAK_RATE * (y - soft_clip_biased(y)) on top of what it
    # integrates, y being the band pass: nothing at small levels, more and more as y bends into the
    # cubic below. In continuous time,
    #   dy/dt = w_c * high_pass - LEAK_RATE * (y - soft_clip_biased(y))
    # which is an integrator with a soft limiter across its capacitor. The rate is that of
    # soft-clipping the state once a sample at 48 kHz, fixed in time rather than per sample, so
    # the distortion does not grow with the sample rate and needs no blend to hold it. That leak is what holds
    # the resonant peak down; the pass band, where y stays small, passes nearly clean.
    LEAK_RATE = 48000.0
    # The cubic is self-similar: scaling the ceiling scales the flat value, two thirds of it, with
    # it. What this value sets in play is how hard the curve bends below the rail, and so how fast
    # the leak grows with the level.
    # 8.0 since v0.11.0 (4.0 before), the bias 1/4 with it (1/8 before): the curve twice as wide, its shape the
    # same, so that the band pass goes twice as high before the leak holds it down (the resonance of a loud
    # input stands out more), and the self-oscillation, the same k, twice as high in the loop with the same pitch
    # and tone (taken back down on the output, see RESONANCE_LEVEL_TABLE)
    SOFT_CLIP_CEILING = 8.0
    # Everything the leak needs derived from the ceiling once, at startup. The vendored Spinel
    # emits Float constants as runtime globals rather than compile-time literals, so writing these
    # expressions inline in process would leave a real division and extra multiplies in a method
    # that runs every sample.
    SOFT_CLIP_FLOOR      = -SOFT_CLIP_CEILING
    SOFT_CLIP_GAIN_SCALE = 1.0 / (3.0 * SOFT_CLIP_CEILING * SOFT_CLIP_CEILING)
    # The clip is shifted by B, its output at zero, soft_clip(B), taken back off so that zero
    # still maps to zero, and its slope there, 1 - B^2 / ceiling^2, made up again:
    #   soft_clip_biased(x) = (soft_clip(x + B) - soft_clip(B)) / (1 - B^2 / ceiling^2)
    # so that the leak and its slope are both zero at zero. Without the make-up the leak would be
    # negative there, a gain in the loop at small signals. The bias gives the state even harmonics
    # and a DC that follows its level; the DC blocker on the output takes the DC back out.
    SOFT_CLIP_BIAS        = 0.25
    SOFT_CLIP_BIAS_OUTPUT = SOFT_CLIP_BIAS * (1.0 - SOFT_CLIP_BIAS * SOFT_CLIP_BIAS * SOFT_CLIP_GAIN_SCALE)
    SOFT_CLIP_BIAS_GAIN   = 1.0 / (1.0 - 3.0 * SOFT_CLIP_BIAS * SOFT_CLIP_BIAS * SOFT_CLIP_GAIN_SCALE)
    # With c the clamped x + B and G the make-up gain, soft_clip_biased(x) is
    # c * (G - c^2 * G / (3 * ceiling^2)) - G * soft_clip(B), and its slope G - c^2 * G / ceiling^2,
    # zero past the ceiling, where c is held at it. The leak's slope is one minus that.
    LEAK_CLIP_GAIN_SCALE = SOFT_CLIP_GAIN_SCALE * SOFT_CLIP_BIAS_GAIN
    LEAK_CLIP_OFFSET     = SOFT_CLIP_BIAS_GAIN * SOFT_CLIP_BIAS_OUTPUT
    LEAK_SLOPE_OFFSET    = 1.0 - SOFT_CLIP_BIAS_GAIN
    LEAK_SLOPE_SCALE     = 3.0 * LEAK_CLIP_GAIN_SCALE
    # Drive brings the leaks' ceiling and their biases down by its gain D, 2^(5 * drive), 1.0 to 32.0
    # (6 dB every fifth of the dial): the same as driving the loop D times harder and taking what
    # leaves it D times down ahead of the output clip, as the curve is self-similar and the biases
    # come down with the ceiling. So the leak of the band pass bends sooner, at the resonance first,
    # and the leak of the low pass (since v0.11.0) saturates the low pass, while the level stays about
    # the same (lower as it saturates) and the output clip stays where it is. Since v0.11.0 the biases
    # grow with D too (see smooth_parameters), so that the 2nd harmonic comes with the 3rd. With the ceiling C / D and the bias B / D, the
    # make-up gain G is the same whatever D; the leak's offset comes down by D, and its gain and
    # slope scales, which go as 1 / C^2, go up by D^2. smooth_parameters works these out from the
    # smoothed Drive every 16 samples, whatever it is, so the load is the same; process reads them
    # where it read the constants. The gain is read from DRIVE_TABLE, 2^(i * 5 / 32), between entries.
    DRIVE_TABLE = Array.new(34, 0.0)
    for i in 0...33
      DRIVE_TABLE[i] = 2.0 ** (i.to_f * (5.0 / 32.0))
    end
    DRIVE_TABLE[33] = DRIVE_TABLE[32]
    Dsp.set_table(4, DRIVE_TABLE)
    # One-pole high pass on the output at f_s * coefficient / (2 * pi), 7.5 Hz at 48 kHz; initialize
    # scales the coefficient with the sample rate to hold that frequency.
    DC_BLOCKER_COEFFICIENT_BASE = 1.0 / 1024.0
    # The guard on the low pass state that process describes, well above anything ordinary use
    # reaches.
    LOW_PASS_STATE_CEILING = 16.0
    LOW_PASS_STATE_FLOOR   = -LOW_PASS_STATE_CEILING
    # Blend at the reference rate on the line below, for each of two cascaded stages. The two move
    # together: their product is what fixes the time constant, so changing one without the other
    # changes how fast smoothing is. Two stages at 1/64 (5.3 ms each at 48 kHz) delay a step by
    # 10.7 ms on average, as one stage at 1/128 would, but start from zero slope, so that the steps
    # of a controller sending sparse CCs (e.g. every 20 ms) are rounded off rather than heard,
    # and settle sooner, 99% in 35 ms.
    SMOOTHING_TARGET_BLEND_BASE = 0.015625
    # Samples between control-rate updates. The main loop sets the cadence, handing every module
    # the same control tick once every CONTROL_RATE_DIVISOR samples (see spms1_main.rb), and the
    # rates derived here assume this, so the two have to match; smoothing speed is kept approximately
    # constant if both are changed.
    CONTROL_RATE_DIVISOR = 4

    # Damping lookup, k = 1 / Q, one entry per step of the resonance dial, written against the
    # dial position r = i / 120, i = CC - 4: Q = 0.707 * 2^(5r), doubling every 24 steps, up to
    # Q 9.51 at i = 90 (CC 94).
    # Past that a quadratic term in (i - 90) is added to log2(Q), so that the slope grows smoothly
    # rather than stepping up, reaching Q 256 at i = 114 (CC 118); above that k is zero, and the
    # self-oscillation that update_coefficients adds takes over. The last entry repeats the one
    # before it so that interpolating at the top of the dial reads a real entry rather than past
    # the end.
    K_TABLE = Array.new(122, 0.0)
    BASE_Q = 0.7071067811865476
    Q_CURVE_C = (8.0 - (114.0 / 24.0 - 0.5)) / ((114.0 - 90.0) * (114.0 - 90.0))
    for i in 0...121
      if i <= 90
        K_TABLE[i] = 1.0 / (BASE_Q * (2.0 ** (i.to_f * (1.0 / 24.0))))
      elsif i <= 114
        d = (i - 90).to_f
        K_TABLE[i] = 1.0 / (2.0 ** (i.to_f * (1.0 / 24.0) - 0.5 + Q_CURVE_C * d * d))
      end
    end
    K_TABLE[121] = K_TABLE[120]
    Dsp.set_table(2, K_TABLE)

    # The output level by the resonance, one entry per step of the dial as K_TABLE, so that a high
    # resonance is about as loud as a moderate one, while the loop, and so how readily the
    # self-oscillation starts and holds against the input, stays as it was. 1.0 up to i = 72 (CC
    # 76, Q 5.7), then lower, -0.85 dB an octave of Q and 2 dB more from i = 108 (see below), to -6.7 dB
    # at i = 114 (CC 118, Q 256): what the resonance brings up there is the harmonic near the cutoff.
    # Past that the self-oscillation takes over, SELF_OSC_LEVEL * sqrt(t) in the loop (twice as high as
    # before v0.11.0), and the level is set so that it comes out as before, at 0.15 at i = 115 (CC 119),
    # 0.21 at i = 116, 0.25 at i = 117 (CC 121), 0.28 at i = 118, and SELF_OSC_OUTPUT_MAX at i = 119
    # (CC 123), held there, the level going down with the resonance all the way, -9.5 dB at i = 115 to
    # -10.5 dB at i = 119: still louder with the resonance, but by less. It scales the three
    # outputs ahead of their clip, so Out, Out LP, Out HP and Out BP all follow it.
    SELF_OSC_OUTPUT_MAX = 0.3
    RESONANCE_LEVEL_TABLE = Array.new(122, 1.0)
    for i in 0...121
      x = i.to_f
      if i >= 115
        t = (x - 114.0) / 5.0
        t = 1.0 if t > 1.0
        target = SELF_OSC_OUTPUT_MAX
        if i == 115
          target = 0.15
        elsif i == 116
          target = 0.21
        elsif i == 117
          target = 0.25
        elsif i == 118
          target = 0.28
        end
        RESONANCE_LEVEL_TABLE[i] = target / (1.0 * Math.sqrt(t))  # 1.0: SELF_OSC_LEVEL, below
      else
        # Since v0.11.0: from i = 72 (Q 5.7) to 114 (Q 256), -0.85 dB an octave of Q, and
        # 2 dB more from i = 108 to 114 by a quadratic, so that the input steps down less where the
        # self-oscillation, as loud as before and so with the input about 6 dB lower, takes over
        db = 0.0
        if i > 72
          db = -0.85 * Math.log(K_TABLE[72] / K_TABLE[i]) / Math.log(2.0)
          if i > 108
            ease = (x - 108.0) / 6.0
            db -= 2.0 * ease * ease
          end
        end
        RESONANCE_LEVEL_TABLE[i] = 10.0 ** (db / 20.0)
      end
    end
    RESONANCE_LEVEL_TABLE[121] = RESONANCE_LEVEL_TABLE[120]
    Dsp.set_table(3, RESONANCE_LEVEL_TABLE)

    # Negative damping at the top of the resonance dial, as k = -t * kappa / g with t the amount
    # dialed in. The leak settles the oscillation where it takes out what the negative damping
    # puts in: g * |k| against h * A^2 / (4 * ceiling^2) for a band pass of amplitude A, with h the
    # leak's step that initialize sets, so at about 2 * ceiling * sqrt(|k| * g / h), 11.3 *
    # sqrt(|k| * g) at 48 kHz (11.4 as measured). Both sit in the same implicit equation, so the
    # balance holds whatever the cutoff, the top octaves included, and this holds the oscillation
    # near SELF_OSC_LEVEL, which the output level takes down to 0.3 at most (see RESONANCE_LEVEL_TABLE), below
    # the output clip's knee, so that the oscillation leaves the filter as a clean sine. The value is for
    # 48 kHz; initialize scales it with h.
    # 1.0 with the ceiling 8.0 (0.5 with 4.0 before): the same kappa, 22.8 for 11.4 (2 * ceiling)
    SELF_OSC_LEVEL = 1.0
    SELF_OSC_KAPPA = (SELF_OSC_LEVEL / 22.8) * (SELF_OSC_LEVEL / 22.8)
    # How negative k may go. Below about 150 Hz, -kappa / g grows large enough to pull the
    # oscillation's pitch down; held here, the amplitude falls off there instead.
    SELF_OSC_K_FLOOR = -0.2
    # The loop cannot start oscillating from states of exactly zero. This is added to the band
    # pass state at every control-rate step with a random sign, from a 16-bit LFSR (a few integer
    # operations), so the states never rest at zero and never rest on a point that a change of k
    # leaves in place; a constant would do the latter, as k does not move the loop's DC balance.
    # A sign flipped each time, as before, is a tone at f_s / 8, and with it the oscillation did not
    # always start (not at Resonance CC 119, the bottom of it, at any cutoff); a random sign spreads
    # it over every frequency, the cutoff's included. Well above flush_tiny's dead zone, and far
    # below anything audible.
    SELF_OSC_SEED = 1e-7
    # Where the self-oscillation starts on the resonance dial, r = 114/120 (CC 118), where K_TABLE
    # reaches Q 256.
    SELF_OSC_START = 114.0 / 120.0
    # The leak on the band pass gives the oscillation a 3rd harmonic, which folds back
    # to |f_s - 3 * f_0| once 3 * f_0 is above f_s / 2 (an inharmonic 11.8 kHz tone for f_0 = 19.9
    # kHz at 48 kHz). The oscillation therefore fades out as the cutoff, modulation included, rises
    # from f_s / 6 to f_s / 4.8, linearly on the cutoff dial, where the folded tone is still above
    # 0.375 * f_s; above that the resonance past SELF_OSC_START acts as SELF_OSC_START. At 48 kHz
    # that is 8 kHz to 10 kHz, CC 108 to 112. The fade's width on the dial does not depend on the
    # sample rate: log2(6 / 4.8) octaves, at 10 octaves to the dial.
    SELF_OSC_FADE_WIDTH = Math.log(6.0 / 4.8) / (10.0 * Math.log(2.0))
    # The weight of the leak of the low pass left at the top of the cutoff (since v0.13.0; 0 before): the fade
    # goes down to a quarter, not to zero, so that the Drive adds a little there too (the harmonics about 12 dB
    # lower than below the fade), with its 3rd harmonic folding back little
    LP_LEAK_TOP_WEIGHT = 0.25

    def initialize(sample_rate)
      @sample_rate = sample_rate
      @smoothing_target_blend = SMOOTHING_TARGET_BLEND_BASE * (48000.0 / @sample_rate) * (CONTROL_RATE_DIVISOR / 4.0)
      # The blend of the parameters smoothed once every 16 samples, four control ticks (see
      # smooth_parameters): the one above taken four times over, for the same time.
      @smoothing_16_blend = 1.0 - (1.0 - @smoothing_target_blend) ** 4.0

      # The leak's rate over the trapezoidal rule's step, LEAK_RATE * T / 2, as g is w_c * T / 2
      # (prewarped); a half at 48 kHz.
      @leak_step = 0.5 * LEAK_RATE / @sample_rate
      @one_over_leak_step = 1.0 / @leak_step
      @self_osc_kappa = SELF_OSC_KAPPA * (48000.0 / @sample_rate)
      @dc_blocker_coefficient = DC_BLOCKER_COEFFICIENT_BASE * (48000.0 / @sample_rate)
      @self_osc_seed_lfsr = 0xACE1
      # The fade's weight is offset - cutoff * scale, clamped to [0, 1]: one at f_s / 6 and below,
      # zero at f_s / 4.8 and above. The dial puts MIDI note 12 at 0.0 and 132 at 1.0, 440 Hz at
      # 0.475. At a sample rate of 96 kHz or more, f_s / 4.8 lies past the top of the dial and the
      # oscillation never fades out entirely.
      self_osc_fade_end = 0.475 + Math.log(sample_rate * (1.0 / (4.8 * 440.0))) / (10.0 * Math.log(2.0))
      @self_osc_fade_scale = 1.0 / SELF_OSC_FADE_WIDTH
      @self_osc_fade_offset = self_osc_fade_end * @self_osc_fade_scale

      # Integrator gain lookup, g = tan(pi * f_0 / f_s), one entry per semitone of MIDI note 12
      # (16.4 Hz) to 132 (16.7 kHz), the cutoff dial's range. It depends on the sample rate, so it is
      # built here rather than as a constant. The prewarp puts the cutoff exactly where the note
      # says, all the way up; the guard entry at the end serves as K_TABLE's does.
      @g_table = Array.new(122, 0.0)
      i = 0
      while i < 121
        freq = 440.0 * (2.0 ** ((i.to_f - 57.0) * (1.0 / 12.0)))
        @g_table[i] = Math.tan(Math::PI * freq * (1.0 / sample_rate))
        i += 1
      end
      @g_table[121] = @g_table[120]
      Dsp.set_table(1, @g_table)

      @cutoff = 1.0
      @resonance = 0.0
      # Each Mod Amt and its Mod Pol are multiplied before smoothing, so only their product,
      # the depth, carries a smoothing state.
      @modulation_1_amount = 0.0
      @modulation_2_amount = 0.0
      @modulation_1_polarity = 1.0
      @modulation_2_polarity = 1.0
      @modulation_1_depth = 0.0
      @modulation_2_depth = 0.0
      @pitch_amount = 0.0
      @pitch_polarity = 1.0
      @pitch_depth = 0.0
      @mode_lp = 1.0
      @mode_hp = 0.0
      @mode_bp = 0.0

      # The smoothing starts where the parameters at 0.0 put it, as every module's does: Mode 0.0 is
      # the low pass alone.
      @stage_1_cutoff = 0.0
      @stage_1_resonance = 0.0
      @stage_1_modulation_1_depth = 0.0
      @stage_1_modulation_2_depth = 0.0
      @stage_1_pitch_depth = 0.0
      @stage_1_mode_lp = 1.0
      @stage_1_mode_hp = 0.0
      @stage_1_mode_bp = 0.0
      @current_cutoff = 0.0
      @current_resonance = 0.0
      @current_modulation_1_depth = 0.0
      @current_modulation_2_depth = 0.0
      @current_pitch_depth = 0.0
      @current_mode_lp = 1.0
      @current_mode_hp = 0.0
      @current_mode_bp = 0.0

      @g = 0.0
      @g_plus_k = 0.0
      @one_over_a0 = 1.0
      @output_level = 1.0
      @k = 0.0
      @s1 = 0.0
      @s2 = 0.0
      @dc_blocker = 0.0
      @dc_blocker_hp = 0.0
      @dc_blocker_bp = 0.0
      @output_lp = 0.0
      @output_hp = 0.0
      @output_bp = 0.0

      @current_pitch_input = 0.0
      @current_modulation_1_input = 0.0
      @current_modulation_2_input = 0.0
      @gain_1 = 1.0
      @stage_1_gain_1 = 0.0
      @current_gain_1 = 0.0
      @gain_2 = 1.0
      @stage_1_gain_2 = 0.0
      @current_gain_2 = 0.0
      @drive = 0.0
      @stage_1_drive = 0.0
      @current_drive = 0.0
      @leak_bias = SOFT_CLIP_BIAS
      @leak_ceiling = SOFT_CLIP_CEILING
      @leak_floor = SOFT_CLIP_FLOOR
      @leak_gain_scale = LEAK_CLIP_GAIN_SCALE
      @leak_offset = LEAK_CLIP_OFFSET
      @leak_slope_scale = LEAK_SLOPE_SCALE
      @leak_bias_gain = SOFT_CLIP_BIAS_GAIN
      @leak_slope_offset = LEAK_SLOPE_OFFSET
      # The leak of the low pass integrator (since v0.11.0, see process): its bias, make-up gain, offset and gain
      # scale at the Drive's gain, as the band pass's, and its step, by the cutoff (see update_coefficients)
      @lp_leak_bias = 0.0
      @lp_leak_bias_gain = 1.0
      @lp_leak_offset = 0.0
      @lp_leak_gain_scale = SOFT_CLIP_GAIN_SCALE
      @lp_leak_step = 0.0

      smooth_mode_and_gains
      update_resonance
      update_coefficients
    end

    # Drive: unipolar, [0.0, 1.0], the leak's ceiling down by 2^(5 * drive) (see DRIVE_TABLE).
    def set_drive(drive)
      @drive = Dsp.clamp(drive, 0.0, 1.0)
    end

    # Gain 1 and Gain 2, of Audio In 1 and Audio In 2, which are summed into the filter: each
    # unipolar, [0.0, 1.0], squared and taken four times, as Amp's Gain 1 is, so that the middle of
    # the dial is unity and the top drives the filter 12 dB harder. Smoothed at the control rate,
    # as Mode is, being gains on the audio.
    def set_gain_1(gain)
      clamped_gain = Dsp.clamp(gain, 0.0, 1.0)
      @gain_1 = 4.0 * clamped_gain * clamped_gain
    end

    def set_gain_2(gain)
      clamped_gain = Dsp.clamp(gain, 0.0, 1.0)
      @gain_2 = 4.0 * clamped_gain * clamped_gain
    end

    # Every parameter but the two Mod Pols is unipolar, [0.0, 1.0], which is what the smoothing, the
    # modulation sum and the table lookups below are written against.
    # Cutoff range: MIDI note 12 (16.4 Hz) at 0.0, MIDI note 72 (C5, 523 Hz) at 0.5, MIDI note 132
    # (16.7 kHz) at 1.0: a C every 12 values from CC 4, and with Pitch Amt at 1.0 the cutoff at 0.5
    # an octave above the note played.
    def set_cutoff(cutoff)
      @cutoff = Dsp.clamp(cutoff, 0.0, 1.0)
    end

    # Each modulation amount is unipolar, [0.0, 1.0], a plain multiplier on its input: at 1.0 a
    # unit of input is the whole cutoff range, and at 0.0 the input leaves the cutoff alone. Each
    # modulation's polarity multiplies its amount.
    def set_modulation_1_amount(amount)
      @modulation_1_amount = Dsp.clamp(amount, 0.0, 1.0)
      @modulation_1_depth = @modulation_1_amount * @modulation_1_polarity
    end

    def set_modulation_2_amount(amount)
      @modulation_2_amount = Dsp.clamp(amount, 0.0, 1.0)
      @modulation_2_depth = @modulation_2_amount * @modulation_2_polarity
    end

    # Mod 1 Pol and Mod 2 Pol are bipolar, [-0.5, 0.5], each doubled into a multiplier on
    # its modulation: at +0.5 it moves the cutoff as its amount says, at -0.5 the other way, so the
    # envelope closes the filter, and at 0.0 not at all.
    def set_modulation_1_polarity(polarity)
      clamped = Dsp.clamp(polarity, -0.5, 0.5)
      @modulation_1_polarity = clamped + clamped
      @modulation_1_depth = @modulation_1_amount * @modulation_1_polarity
    end

    def set_modulation_2_polarity(polarity)
      clamped = Dsp.clamp(polarity, -0.5, 0.5)
      @modulation_2_polarity = clamped + clamped
      @modulation_2_depth = @modulation_2_amount * @modulation_2_polarity
    end

    # Pitch Amt is unipolar, [0.0, 1.0], how far the cutoff follows Pitch In, the keyboard
    # tracking: the cutoff dial and the pitch both span 120 semitones a unit, so at 1.0 the cutoff
    # follows the note a semitone for a semitone, unmoved at note 60, and at 0.0 not at all. It is
    # added on its own, as an oscillator's Pitch In is outside its Pitch Mod Amts. Pitch Pol
    # multiplies it as Mod 1 Pol does Mod 1 Amt: bipolar, [-0.5, 0.5], doubled, so at +0.5 the
    # cutoff follows the note as Pitch Amt says, at -0.5 the other way, and at 0.0 not at all.
    # Only their product, the depth, is smoothed.
    def set_pitch_amount(amount)
      @pitch_amount = Dsp.clamp(amount, 0.0, 1.0)
      @pitch_depth = @pitch_amount * @pitch_polarity
    end

    def set_pitch_polarity(polarity)
      clamped = Dsp.clamp(polarity, -0.5, 0.5)
      @pitch_polarity = clamped + clamped
      @pitch_depth = @pitch_amount * @pitch_polarity
    end

    # Q range: ~0.7 (0.0), 4.0 (0.5), ~9.5 (0.75), ~40 (0.875), 256 (0.95); self-oscillation from there,
    # growing to its full level at ~0.992 and staying there to 1.0, fading out at a high cutoff.
    def set_resonance(resonance)
      @resonance = Dsp.clamp(resonance, 0.0, 1.0)
    end

    # Mode is unipolar, [0.0, 1.0], and mixes Out from the low pass, the high pass and the band
    # pass, LP to BR to HP to BP to LP: 0.0 the low pass alone; 0.25 the band reject, the low pass
    # and the high pass both at 1.0, whose sum is the input less k times the band pass, a notch at
    # the cutoff, the pass band whole (on the way the high pass comes in, and the notch comes down from the top);
    # 0.5 the high pass alone (on the way the low pass goes out, and the notch goes on down); 0.75
    # the band pass alone; and 1.0 the low pass alone again. The high pass to the band pass and the
    # band pass to the low pass are crossfades of two that are 90 degrees apart at every frequency,
    # so that no notch comes in between, the resonant peak as high (at the cutoff each is Q times).
    # Only the three factors are smoothed.
    def set_mode(mode)
      x = Dsp.clamp(mode, 0.0, 1.0) * 4.0
      if x <= 1.0
        @mode_lp = 1.0
        @mode_hp = x
        @mode_bp = 0.0
      elsif x <= 2.0
        @mode_lp = 2.0 - x
        @mode_hp = 1.0
        @mode_bp = 0.0
      elsif x <= 3.0
        @mode_lp = 0.0
        @mode_hp = 3.0 - x
        @mode_bp = x - 2.0
      else
        @mode_lp = x - 3.0
        @mode_hp = 0.0
        @mode_bp = 4.0 - x
      end
    end

    # The parameters that scale no audio themselves -- rates, depths, times -- smoothed in two
    # stages once every 16 samples, four control ticks, by the main loop for every module whatever
    # runs, so that they cost a quarter as much and the same for any patch. What multiplies the
    # audio is smoothed at every control tick, where a coarser step would be heard.
    def smooth_parameters
      @stage_1_cutoff = Dsp.smooth(@cutoff, @stage_1_cutoff, @smoothing_16_blend)
      @current_cutoff = Dsp.smooth(@stage_1_cutoff, @current_cutoff, @smoothing_16_blend)
      @stage_1_resonance = Dsp.smooth(@resonance, @stage_1_resonance, @smoothing_16_blend)
      @current_resonance = Dsp.smooth(@stage_1_resonance, @current_resonance, @smoothing_16_blend)
      @stage_1_modulation_1_depth = Dsp.smooth(@modulation_1_depth, @stage_1_modulation_1_depth, @smoothing_16_blend)
      @current_modulation_1_depth = Dsp.smooth(@stage_1_modulation_1_depth, @current_modulation_1_depth, @smoothing_16_blend)
      @stage_1_modulation_2_depth = Dsp.smooth(@modulation_2_depth, @stage_1_modulation_2_depth, @smoothing_16_blend)
      @current_modulation_2_depth = Dsp.smooth(@stage_1_modulation_2_depth, @current_modulation_2_depth, @smoothing_16_blend)
      @stage_1_pitch_depth = Dsp.smooth(@pitch_depth, @stage_1_pitch_depth, @smoothing_16_blend)
      @current_pitch_depth = Dsp.smooth(@stage_1_pitch_depth, @current_pitch_depth, @smoothing_16_blend)
      @stage_1_drive = Dsp.smooth(@drive, @stage_1_drive, @smoothing_16_blend)
      @current_drive = Dsp.smooth(@stage_1_drive, @current_drive, @smoothing_16_blend)
      # The leak's ceiling, bias, offset and scales at the Drive's gain (see DRIVE_TABLE), every
      # time, so that the load does not depend on the Drive.
      position = @current_drive * 32.0
      index = position.to_i
      drive_gain = C.get_table(4, index) + (position - index.to_f) * (C.get_table(4, index + 1) - C.get_table(4, index))
      one_over_drive = 1.0 / drive_gain
      drive_squared = drive_gain * drive_gain
      # The biases grow with the level that the Drive brings into the loop (since v0.11.0):
      # the low pass's (gain - 1) / 64 (0.48 at x32; (gain - 1) / 16 in v0.11.0), so that the 2nd harmonic stays about
      # 6 dB below the 3rd (as much as the 3rd, or more, in v0.11.0), and the band pass's SOFT_CLIP_BIAS and a half of
      # that more, (gain - 1) / 128 (the same as in v0.11.0), 0.5 at most, so that a higher Drive adds the 2nd harmonic
      # to the resonance too; each with the make-up gain
      # 1 / (1 - bias^2 / ceiling^2) and the offset soft_clip(bias) that its bias needs, all at the Drive's
      # gain as below (the ceiling and the biases down by it)
      lp_bias = C.float_min((drive_gain - 1.0) * 0.015625, 0.5)
      bp_bias = C.float_min(SOFT_CLIP_BIAS + lp_bias * 0.5, 0.5)
      bp_bias_squared_scaled = bp_bias * bp_bias * SOFT_CLIP_GAIN_SCALE
      lp_bias_squared_scaled = lp_bias * lp_bias * SOFT_CLIP_GAIN_SCALE
      @leak_bias_gain = 1.0 / (1.0 - 3.0 * bp_bias_squared_scaled)
      @leak_slope_offset = 1.0 - @leak_bias_gain
      @lp_leak_bias_gain = 1.0 / (1.0 - 3.0 * lp_bias_squared_scaled)
      @leak_bias = bp_bias * one_over_drive
      @leak_ceiling = SOFT_CLIP_CEILING * one_over_drive
      @leak_floor = SOFT_CLIP_FLOOR * one_over_drive
      @leak_offset = @leak_bias_gain * bp_bias * (1.0 - bp_bias_squared_scaled) * one_over_drive
      @leak_gain_scale = SOFT_CLIP_GAIN_SCALE * @leak_bias_gain * drive_squared
      @leak_slope_scale = 3.0 * @leak_gain_scale
      @lp_leak_bias = lp_bias * one_over_drive
      @lp_leak_offset = @lp_leak_bias_gain * lp_bias * (1.0 - lp_bias_squared_scaled) * one_over_drive
      @lp_leak_gain_scale = SOFT_CLIP_GAIN_SCALE * @lp_leak_bias_gain * drive_squared
    end

    def process(control_tick, audio_input_1 = 0.0, audio_input_2 = 0.0, pitch_input = 0.0, modulation_1_input = 0.0, modulation_2_input = 0.0)
      @current_pitch_input = pitch_input
      @current_modulation_1_input = modulation_1_input
      @current_modulation_2_input = modulation_2_input

      if control_tick
        smooth_mode_and_gains
        update_resonance
        @self_osc_seed_lfsr = (@self_osc_seed_lfsr >> 1) ^ ((0 - (@self_osc_seed_lfsr & 1)) & 0xB400)
        @s1 = Dsp.flush_tiny(@s1) + SELF_OSC_SEED * ((@self_osc_seed_lfsr & 2) - 1).to_f
        @s2 = Dsp.flush_tiny(@s2)
        @dc_blocker = Dsp.flush_tiny(@dc_blocker)
        @dc_blocker_hp = Dsp.flush_tiny(@dc_blocker_hp)
        @dc_blocker_bp = Dsp.flush_tiny(@dc_blocker_bp)
      end

      # The part of the coefficients by the cutoff every sample (the part by the resonance at the control tick above),
      # so that a modulation at an audio rate is not sampled at the control rate, which folds back its partials above
      # f_s / 8 (6 kHz at 48 kHz)
      update_coefficients

      audio_input = audio_input_1 * @current_gain_1 + audio_input_2 * @current_gain_2

      # The clamp is a guard that ordinary use never reaches: nothing else bounds the low pass
      # state, and a cutoff thrown across its range every step, as audio on the modulation input
      # at full depth does, with k negative at the top of the resonance dial, is where to expect
      # it if anywhere.
      s2 = Dsp.clamp(@s2, LOW_PASS_STATE_FLOOR, LOW_PASS_STATE_CEILING)

      # With the high pass x - s2 - (g + k) * y, the band pass y = s1 + g * high_pass - h * leak(y)
      # (the trapezoidal rule on the equation LEAK_RATE describes, h being @leak_step) is
      #   a0 * y + h * leak(y) = b,  a0 = 1 + g * (g + k),  b = s1 + g * (x - s2)
      # Without the leak, y = b / a0: that is the guess, from the control-rate 1 / a0, so no
      # division for it. The leak is small next to a0 * y wherever the curve is nearly straight,
      # so one Newton step from there lands within 1e-5 of the root on a loud input and much
      # closer on an ordinary one; starting from the last sample's y instead, the step falls short
      # at a high cutoff, where y moves far between samples, and lifts the self-oscillation there.
      # The denominator, a0 + h * leak'(y), is at least a0 - 0.001 * h, since the clip's slope
      # never exceeds its make-up gain, 1.001: well clear of zero, as a0 stays above 0.99 with k
      # held at SELF_OSC_K_FLOOR. No branch: Dsp.clamp is a max and a min.
      # This is neither the delayed soft clipping it replaces, which clipped the band pass state of
      # the previous sample before the linear solve, nor the "gain prediction" of the KVR thread,
      # which puts a gain predicted from the previous sample into the linear solve: the leak is
      # evaluated at this sample's linear solution, and Newton's step takes it off.
      b =@s1 + @g * (audio_input - s2)
      a0 = 1.0 + @g * @g_plus_k
      guess = b * @one_over_a0
      shifted = guess + @leak_bias
      clamped = Dsp.clamp(shifted, @leak_floor, @leak_ceiling)
      clamped_squared = clamped * clamped
      leak = guess - clamped * (@leak_bias_gain - clamped_squared * @leak_gain_scale) + @leak_offset
      leak_slope = @leak_slope_offset + clamped_squared * @leak_slope_scale
      band_pass = guess - (a0 * guess + @leak_step * leak - b) / (a0 + @leak_step * leak_slope)

      # Two trapezoidal integrators in series. Each new state is twice the output less the old
      # state, s1 + 2 * (g * high_pass - h * leak) and s2 + 2 * g * y, the leak taken as Newton's
      # step took it, which is what makes y satisfy its equation to the last bit.
      low_pass = s2 + @g * band_pass
      # The low pass integrator leaks too (since v0.11.0), by the same curve with its own bias
      # (see smooth_parameters), at a step in proportion to the cutoff (see update_coefficients), so that the Drive
      # saturates the low pass: next to nothing at the Drive 0, and more and more of the 3rd and the 2nd harmonics
      # as it goes up; within the integrator, so that what it adds comes out rolled off by the cutoff (low aliasing).
      # The step taken from the explicit output, s2 + g * band_pass
      lp_clamped = Dsp.clamp(low_pass + @lp_leak_bias, @leak_floor, @leak_ceiling)
      lp_leak = low_pass - lp_clamped * (@lp_leak_bias_gain - lp_clamped * lp_clamped * @lp_leak_gain_scale) + @lp_leak_offset
      low_pass -= @lp_leak_step * lp_leak
      # The high pass as the loop has it, x - s2 - (g + k) * y, taken from the solved band pass,
      # so that with the band pass the three add up as a state variable filter's do:
      # x = lp + k * bp + hp.
      high_pass = audio_input - s2 - @g_plus_k * band_pass
      @s1 = band_pass + band_pass - @s1
      @s2 = low_pass + low_pass - s2

      # Ahead of clip_output, so that the output limit holds on what actually leaves. The leak's
      # bias gives the state a DC that reaches every output, so each has a blocker of its own. The
      # band pass is the state itself, unnormalized: its peak at the cutoff is Q times the input.
      @dc_blocker_hp += (high_pass - @dc_blocker_hp) * @dc_blocker_coefficient
      @output_hp = clip_output((high_pass - @dc_blocker_hp) * @output_level)
      @dc_blocker += (low_pass - @dc_blocker) * @dc_blocker_coefficient
      @output_lp = clip_output((low_pass - @dc_blocker) * @output_level)
      @dc_blocker_bp += (band_pass - @dc_blocker_bp) * @dc_blocker_coefficient
      @output_bp = clip_output((band_pass - @dc_blocker_bp) * @output_level)
      # Taken from the outputs as they leave, so not clipped again: in the pass band one side is all
      # there is, and around the cutoff, where two are, the notch takes them down or they are 90
      # degrees apart, adding up to no more than the larger.
      @output_lp * @current_mode_lp + @output_hp * @current_mode_hp + @output_bp * @current_mode_bp
    end

    # The low pass, the band reject, the high pass and the band pass of the last sample process took,
    # read after it as Chorus's outputs are. The band reject is the low pass and the high pass as
    # they leave, summed, as Out at BR, not clipped again.
    def output_lp
      @output_lp
    end

    def output_br
      @output_lp + @output_hp
    end

    def output_hp
      @output_hp
    end

    def output_bp
      @output_bp
    end

    private

    def cutoff_to_g_fast(clamped_cutoff)
      internal_cutoff = clamped_cutoff * 120.0
      index = internal_cutoff.to_i
      fraction = internal_cutoff - index.to_f

      g0 = C.get_table(1, index)
      g1 = C.get_table(1, index + 1)

      g0 + fraction * (g1 - g0)
    end

    def resonance_to_k_fast(resonance)
      internal_resonance = resonance * 120.0
      index = internal_resonance.to_i
      fraction = internal_resonance - index.to_f

      k0 = C.get_table(2, index)
      k1 = C.get_table(2, index + 1)

      k0 + fraction * (k1 - k0)
    end

    # The three coefficients ramp together from the last step's set to this one's over the next
    # four samples, as the EG's output does, so a fast cutoff sweep is a line rather than a
    # staircase at a quarter of the sample rate. process forms a0 from g and g + k itself, so the
    # equation it solves is exact all along the ramp; 1 / a0, ramped on its own, only feeds the
    # guess, and Newton's step takes up the difference. Each ramp starts from the stored set
    # rather than from where the additions got to, so rounding does not build up. 0.25 is
    # 1 / CONTROL_RATE_DIVISOR, written out for the reason Mixer#process gives.
    def smooth_mode_and_gains
      @stage_1_mode_lp = Dsp.smooth(@mode_lp, @stage_1_mode_lp, @smoothing_target_blend)
      @current_mode_lp = Dsp.smooth(@stage_1_mode_lp, @current_mode_lp, @smoothing_target_blend)
      @stage_1_mode_hp = Dsp.smooth(@mode_hp, @stage_1_mode_hp, @smoothing_target_blend)
      @current_mode_hp = Dsp.smooth(@stage_1_mode_hp, @current_mode_hp, @smoothing_target_blend)
      @stage_1_mode_bp = Dsp.smooth(@mode_bp, @stage_1_mode_bp, @smoothing_target_blend)
      @current_mode_bp = Dsp.smooth(@stage_1_mode_bp, @current_mode_bp, @smoothing_target_blend)
      @stage_1_gain_1 = Dsp.smooth(@gain_1, @stage_1_gain_1, @smoothing_target_blend)
      @current_gain_1 = Dsp.smooth(@stage_1_gain_1, @current_gain_1, @smoothing_target_blend)
      @stage_1_gain_2 = Dsp.smooth(@gain_2, @stage_1_gain_2, @smoothing_target_blend)
      @current_gain_2 = Dsp.smooth(@stage_1_gain_2, @current_gain_2, @smoothing_target_blend)
    end

    # The cutoff modulated (its inputs and its depths), clamped to the dial
    def modulated_cutoff
      # The pitch and modulation inputs arrive as they are; clamping total_cutoff below is what holds
      # the table lookup in range, and a source that swings both ways moves the cutoff both ways.
      modulation = (@current_modulation_1_input * @current_modulation_1_depth) + (@current_modulation_2_input * @current_modulation_2_depth)
      total_cutoff = @current_cutoff + @current_pitch_input * @current_pitch_depth + modulation
      Dsp.clamp(total_cutoff, 0.0, 1.0)
    end

    # The part of the coefficients by the resonance, at the control rate: k, the leak of the low pass,
    # and the output level, with the cutoff of this step for the fade and for k's term by g, as the resonance is not
    # modulated at an audio rate
    def update_resonance
      clamped_cutoff = modulated_cutoff
      g = cutoff_to_g_fast(clamped_cutoff)

      # The resonance past SELF_OSC_START, scaled down toward it by the fade's weight, so that a
      # high cutoff fades out the self-oscillation as SELF_OSC_FADE_WIDTH describes.
      weight = @self_osc_fade_offset - clamped_cutoff * @self_osc_fade_scale
      weight = Dsp.clamp(weight, 0.0, 1.0)
      self_osc_over = C.float_max(@current_resonance - SELF_OSC_START, 0.0)
      resonance = @current_resonance - self_osc_over * (1.0 - weight)

      # The self-oscillation amount: zero up to r = 114/120 (CC 118), rising to one at 119/120
      # (CC 123) and held there.
      t = resonance * 24.0 - 22.8
      t = Dsp.clamp(t, 0.0, 1.0)
      # The step of the leak of the low pass: 4 * g, 0.5 at most, faded down to LP_LEAK_TOP_WEIGHT with the
      # self-oscillation at a high cutoff (its 3rd harmonic would fold back); it takes out of the self-oscillation as
      # the leak of the band pass does at h, so kappa is raised by 1 + step / h, so that the level holds as without it
      @lp_leak_step = C.float_min(g * 4.0, 0.5) * (LP_LEAK_TOP_WEIGHT + (1.0 - LP_LEAK_TOP_WEIGHT) * weight)
      k = resonance_to_k_fast(resonance) - t * @self_osc_kappa * (1.0 + @lp_leak_step * @one_over_leak_step) / g
      # The output level by the resonance after the fade, so that it follows the self-oscillation
      # out at a high cutoff (see RESONANCE_LEVEL_TABLE).
      level_position = resonance * 120.0
      level_index = level_position.to_i
      level_fraction = level_position - level_index.to_f
      @output_level = C.get_table(3, level_index) + level_fraction * (C.get_table(3, level_index + 1) - C.get_table(3, level_index))
      @k = C.float_max(k, SELF_OSC_K_FLOOR)
    end

    # The part by the cutoff, every sample, so that a modulation at an audio rate is not sampled at the control rate
    def update_coefficients
      g = cutoff_to_g_fast(modulated_cutoff)
      g_plus_k = g + @k
      @g = g
      @g_plus_k = g_plus_k
      @one_over_a0 = 1.0 / (1.0 + g * g_plus_k)
    end

    # Bounds what the module hands to the bus. Separate from the leak, which holds the band pass
    # down inside the loop at a much higher level and has to stay where it is. With only the band
    # pass held, a high Q on a loud input reaches the shoulder here.
    # No comparisons, so nothing for the compiler to turn into a branch: the clamp is a max and a
    # min, and the knee the distance past it on each side, the larger of it and zero above and the
    # smaller below (C.float_max and C.float_min, one vmaxnm.f32 and one vminnm.f32), which keeps
    # the linear region bit-exact -- a sample inside it has nothing added to it or taken away.
    # excess is the signed distance past the knee (one side of the two is zero); excess * |excess|
    # keeps the shoulder odd without a sign test. Every addition and subtraction here is exact in
    # single precision below 2^23, far past anything the filter can produce, so fed past the
    # ceiling the curve lands on exactly OUTPUT_LIMIT. The floor is a stored constant rather than a
    # negated one, for the reason the constants above give.
    def clip_output(sample)
      clamped = C.float_min(C.float_max(sample, OUTPUT_FLOOR), OUTPUT_CEILING)
      excess  = C.float_max(clamped - OUTPUT_KNEE, 0.0) + C.float_min(clamped + OUTPUT_KNEE, 0.0)
      clamped - (excess * excess.abs) * OUTPUT_KNEE_SCALE
    end
  end
end
