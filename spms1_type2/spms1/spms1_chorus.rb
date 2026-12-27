module Spms1
  # Mono-in, stereo-out chorus: one audio input, two outputs, each a
  # crossfade of the dry input with a tap of one short delay line. It is an insert, as Delay 1 is:
  # Mix sets the balance of the two, rather than a send level. A triangle LFO swings the two taps
  # in opposite directions about a fixed delay, so the left and right outputs bend in pitch against
  # each other, and a mono source comes out spread across the stereo field.
  #
  # It keeps the bus's one unit: the input is held to one unit on the way in, and the low pass
  # filter in front of the line and the crossfade are weighted averages, which cannot reach past
  # what they average. The reading between samples, a cubic through four of them, can go a little
  # past them (up to about 11% after the low pass, on a full-scale edge), so it is held to one
  # unit as well.
  #
  # The outputs are read after process, from output_l and output_r: returning both would build an
  # Array every sample. output_mono, a sub output, is the two averaged, for a mono destination.
  class Chorus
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

    # The delay line, a power of two so that its index wraps with a mask: Ruby's % is a
    # floor-modulo, and sp_imod carries a sign correction the index can never need. It holds the longest delay at 48 kHz, 508 samples, plus the two older
    # samples the interpolation reads; a higher sample rate would need it longer. One line
    # serves both taps, since the input is mono. It is the host's (C.get_chorus_line and
    # C.set_chorus_line; spms1_dsp.h for the C builds, SPMS1_CHORUS_LINE_SIZE the same), as the
    # signal bus is, so that a read is one load (an Array checks the index and the element at each),
    # as the cubic reads four samples a tap; so the synth has one Chorus.
    DELAY_LINE_SIZE = 512
    DELAY_LINE_MASK = DELAY_LINE_SIZE - 1

    # The delay the taps swing about, in samples at 48 kHz: 5.33 ms, with no control of its own.
    BASE_TIME_AT_48K = 256.0
    # How far each tap swings at the top of Depth, in samples at 48 kHz: 5.25 ms. It stays 4
    # samples short of the base, so the nearer tap never reaches the sample about to be written.
    FULL_SCALE_DEPTH_AT_48K = 252.0

    # Rate lookup table, one entry per semitone, so the dial is linear in pitch as LFO 1 Rate's is:
    # 0.015 Hz at 0.0, 0.48 Hz at 0.5, 15.4 Hz at 1.0:
    # the default divided by 32 at the bottom and multiplied by 32 at the top.
    # 122 entries so that a rate of 1.0 still has an entry above it to interpolate against.
    FREQ_TABLE = Array.new(122, 0.0)
    for i in 0...122
      FREQ_TABLE[i] = 0.48 * (2.0 ** ((i.to_f - 60.0) * (1.0 / 12.0)))
    end
    Dsp.set_table(9, FREQ_TABLE)

    attr_reader :output_l, :output_r

    # The tap (or the repeats) alone, before the crossfade with the dry input.
    attr_reader :output_wet_l, :output_wet_r

    # The average of the two sides, worked out when read, which the loop does every sample.
    def output_mono
      (@output_l + @output_r) * 0.5
    end

    def initialize(sample_rate)
      @sample_rate = sample_rate
      @smoothing_target_blend = SMOOTHING_TARGET_BLEND_BASE * (48000.0 / @sample_rate) * (CONTROL_RATE_DIVISOR / 4.0)
      # The blend of the parameters smoothed once every 16 samples, four control ticks (see
      # smooth_parameters): the one above taken four times over, for the same time.
      @smoothing_16_blend = 1.0 - (1.0 - @smoothing_target_blend) ** 4.0
      # The LFO advances once per control-rate update, so its increment is per update, not per
      # sample.
      @inv_control_rate = CONTROL_RATE_DIVISOR.to_f / sample_rate
      @base_time = BASE_TIME_AT_48K * (@sample_rate / 48000.0)
      @full_scale_depth = FULL_SCALE_DEPTH_AT_48K * (@sample_rate / 48000.0)
      i = 0
      while i < DELAY_LINE_SIZE
        C.set_chorus_line(i, 0.0)
        i += 1
      end
      @write_index = 0
      # The state of the low pass filter in front of the line.
      @filtered = 0.0

      # Each parameter at its power-on value, and its smoothing where the parameter at 0.0 puts it,
      # as every module's starts.
      @rate = 0.5
      @stage_1_rate = 0.0
      @current_rate = 0.0
      @depth = 0.5
      @stage_1_depth = 0.0
      @current_depth = 0.0
      @mix = 0.25
      @stage_1_mix = 0.0
      @current_mix = 0.0

      @phase = 0.0
      # The delay each tap is read at, in samples, moved a step every sample so that it arrives at
      # each control-rate update's value on time. Both start at the base, where the LFO starts.
      @delay_l = @base_time
      @delay_r = @base_time
      @delay_step_l = 0.0
      @delay_step_r = 0.0

      @output_l = 0.0
      @output_wet_l = 0.0
      @output_wet_r = 0.0
      @output_r = 0.0
    end

    # Rate is unipolar, [0.0, 1.0], and read as a note number: 0.015 Hz at 0.0, 0.48 Hz at 0.5,
    # 15.4 Hz at 1.0.
    def set_rate(rate)
      @rate = Dsp.clamp(rate, 0.0, 1.0)
    end

    # Depth is unipolar, [0.0, 1.0], how far each tap swings either side of 5.33 ms: not at all at
    # 0.0, 2.63 ms at 0.5, 5.25 ms at 1.0.
    def set_depth(depth)
      @depth = Dsp.clamp(depth, 0.0, 1.0)
    end

    # Mix is unipolar, [0.0, 1.0], the delayed signal's share of each crossfade: the dry input at
    # 0.0, half and half at 0.5, and only
    # the delayed signal at 1.0, a vibrato apart on the two sides.
    def set_mix(mix)
      @mix = Dsp.clamp(mix, 0.0, 1.0)
    end

    # The parameters that scale no audio themselves -- rates, depths, times -- smoothed in two
    # stages once every 16 samples, four control ticks, by the main loop for every module whatever
    # runs, so that they cost a quarter as much and the same for any patch. What multiplies the
    # audio is smoothed at every control tick, where a coarser step would be heard.
    def smooth_parameters
      @stage_1_rate = Dsp.smooth(@rate, @stage_1_rate, @smoothing_16_blend)
      @current_rate = Dsp.smooth(@stage_1_rate, @current_rate, @smoothing_16_blend)
      @stage_1_depth = Dsp.smooth(@depth, @stage_1_depth, @smoothing_16_blend)
      @current_depth = Dsp.smooth(@stage_1_depth, @current_depth, @smoothing_16_blend)
    end

    def process(control_tick, audio_input = 0.0)
      if control_tick
        @stage_1_mix = Dsp.smooth(@mix, @stage_1_mix, @smoothing_target_blend)
        @current_mix = Dsp.smooth(@stage_1_mix, @current_mix, @smoothing_target_blend)

        # A triangle, -1.0 to 1.0, folded out of the phase ramp as LFO 1's is, with the same
        # quarter-turn shift so that it starts from 0.0, where both taps already are.
        shifted = @phase + 0.25
        shifted -= (shifted < 1.0) ? 0.0 : 1.0
        distance = shifted - 0.5
        triangle = 1.0 - 4.0 * distance.abs
        @phase += rate_to_freq_fast(@current_rate) * @inv_control_rate
        @phase -= (@phase < 1.0) ? 0.0 : 1.0

        # Where each tap should be by the next update, the two on opposite sides of the base, and
        # a quarter of the way there each sample. Interpolated rather than stepped, since a read
        # position held for the interval and then moved would modulate the delayed signal's phase
        # at the control rate.
        swing = triangle * @current_depth * @full_scale_depth
        @delay_step_l = (@base_time - swing - @delay_l) * 0.25
        @delay_step_r = (@base_time + swing - @delay_r) * 0.25
      end

      # Held to the bus's one unit on the way in, as the delay holds its inputs.
      input = Dsp.clamp(audio_input, -1.0, 1.0)

      @delay_l += @delay_step_l
      @delay_r += @delay_step_r
      @write_index = (@write_index + 1) & DELAY_LINE_MASK
      # Read before this sample's write, from at least 4 samples back, so truncating a delay is
      # flooring it and none of the samples read is the one about to be written. The 4-point cubic
      # (Hermite, Catmull-Rom) interpolation, through the sample a step newer and the two older
      # (since v0.14.0; linear between two before), which keeps the high frequencies of the delayed
      # signal as the delay sweeps (the linear one took them down, and moved them with the sweep,
      # by up to 3 dB at 12 kHz; about 1 dB now).
      whole_l = @delay_l.to_i
      delayed_l = read_cubic(@write_index - whole_l, @delay_l - whole_l.to_f)
      whole_r = @delay_r.to_i
      delayed_r = read_cubic(@write_index - whole_r, @delay_r - whole_r.to_f)

      # A gentle low pass in front of the line: 0.75 of what goes in and 0.25 of
      # the last value, which takes the edge off the delayed signal alone.
      @filtered = input + (@filtered - input) * 0.25
      C.set_chorus_line(@write_index, @filtered)

      @output_wet_l = delayed_l
      @output_wet_r = delayed_r
      @output_l = input + (delayed_l - input) * @current_mix
      @output_r = input + (delayed_r - input) * @current_mix
    end

    private

    # The line at index - fraction (fraction in [0.0, 1.0), toward the older sample): the cubic through
    # x0 (a step newer), x1 (at index), x2 and x3 (older), in the form of the polynomial's coefficients,
    # held to one unit, as it can go a little past the samples (see the class comment).
    def read_cubic(index, fraction)
      x0 = C.get_chorus_line(index + 1)
      x1 = C.get_chorus_line(index)
      x2 = C.get_chorus_line(index - 1)
      x3 = C.get_chorus_line(index - 2)
      c1 = 0.5 * (x2 - x0)
      c2 = x0 - 2.5 * x1 + 2.0 * x2 - 0.5 * x3
      c3 = 0.5 * (x3 - x0) + 1.5 * (x1 - x2)
      y = ((c3 * fraction + c2) * fraction + c1) * fraction + x1
      C.float_min(C.float_max(y, -1.0), 1.0)
    end

    def rate_to_freq_fast(rate)
      internal_rate = rate * 120.0
      index = internal_rate.to_i
      fraction = internal_rate - index.to_f
      f0 = C.get_table(9, index)
      f1 = C.get_table(9, index + 1)
      f0 + fraction * (f1 - f0)
    end
  end
end
