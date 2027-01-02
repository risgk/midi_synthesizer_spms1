# The MIDI side of Spms1::C for the CRuby hosts (spms1_sim.rb and spms1_render.rb): the MIDI
# tables spms1_main.rb reads and the functions of Host, as spms1_midi_state.h has them for
# the sketch and the C hosts, the signal bus, as spms1_bus.h has it, and the larger and the smaller
# of two Floats, as spms1_dsp.h has them. Each host adds the audio side.
require 'yaml'

module Spms1
  module C
    @note_on_pitch = Array.new(16, 60)
    @note_on_state = Array.new(16, 0)
    @pitch_bend    = Array.new(16, 0)
    @cc_values     = Array.new(16) { Array.new(128, 0) }
    @nrpn_values   = Array.new(16) { Array.new(640, 0) }
    # When each slot of the run order was last written, as in spms1_midi_state.h.
    @run_order_writes  = Array.new(16, 0)
    @run_order_written = Array.new(16) { Array.new(32, 0) }
    # Mute (NRPN 117/0), as in spms1_midi_state.h.
    @mute = Array.new(16, 0)
    @mute_count = Array.new(16, 0)
    # Save (NRPN 117/2), Load (117/3), and Program Change #0-15, as in spms1_midi_state.h, with the programs kept in RAM: the patch made as Save arrives, with its
    # program, and the ones written when the synth stores them, as [NRPN table, CC values, run
    # order ranks, name], or nil; and the name of the patch, 32 bytes.
    @save_count = Array.new(16, 0)
    @program_pending = Array.new(16, 0)
    @program_count = Array.new(16, 0)
    @patch_name = Array.new(16) { Array.new(32, 0) }
    @editor_data = Array.new(16) { [] }
    @patch_image_program = 0
    # The controls whose CCs' values a Save keeps, by entry: all but the performance controls', as
    # g_spms1_saved_cc_entries in spms1_default_patch.h has them.
    patch_yaml = YAML.load_file(File.expand_path('../spms1_patch.yaml', __dir__))
    @saved_cc_entries = patch_yaml.fetch('controls').reject { |c| c['performance'] }.map { |c| c['entry'] }
    # The factory programs by number and Initial, each as its name and [entry, CC, value] for what it
    # has in place of the default patch's CCs and values, as g_spms1_factory_programs has them.
    fixed_patch = lambda do |f|
      ccs = f['ccs'] || {}
      [f['name'], (f['values'].keys | ccs.keys).map do |key|
        control = patch_yaml['controls'].find { |c| [c['module'], c['key']].compact.join('_') == key }
        [control['entry'], ccs[key] || control['cc'].to_i, f['values'][key] || control['value']]
      end]
    end
    @factory_programs = patch_yaml['factory_programs'].to_h { |f| [f['program'], fixed_patch.call(f)] }
    @initial_patch = fixed_patch.call(patch_yaml['initial_patch'])
    @patch_image = nil
    @stored_images = Array.new(8)

    # The signal bus SignalBus reads and writes, as spms1_bus.h has it for the C builds.
    @bus_signals = Array.new(512, 0.0)
    @active_modules = Array.new(32, 0)
    # The delay line of the chorus, as spms1_dsp.h has it for the C builds.
    @chorus_line = Array.new(512, 0.0)
    @tables = Array.new(11) { Array.new(128, 0.0) }
    @limiter_line = Array.new(256, 0.0)
    @delay_line = Array.new(2) { Array.new(16384, 0.0) }
    @output = Array.new(2) { Array.new(64, 0.0) }

    @sample_rate = 48000
    @audio_buffers = 2
    @audio_buffer_words = 64

    @midi_queue = Thread::Queue.new  # a MIDI input may write from a thread of its own

    # SPMS1_PATCH_SPEC_HASH, which a SysEx carries, as spms1_default_patch.h has it.
    @patch_spec_hash = Integer(File.read(File.expand_path('../spms1/spms1_default_patch.h', __dir__))[/#define SPMS1_PATCH_SPEC_HASH \((0x\h+)u\)/, 1])

    class << self
      # spms1_main.rb declares the functions the sketch provides. They are all defined by the host
      # already, so a declaration only checks that nothing it needs is missing.
      def ffi_func(name, _args, _ret)
        raise NotImplementedError, "Spms1::C.#{name} is not simulated" unless respond_to?(name)
      end

      def set_midi_note_on_pitch(ch, v) = (@note_on_pitch[ch] = v)
      def get_midi_note_on_pitch(ch) = @note_on_pitch[ch]
      def set_midi_note_on_state(ch, v) = (@note_on_state[ch] = v)
      def get_midi_note_on_state(ch) = @note_on_state[ch]
      def set_midi_pitch_bend(ch, v) = (@pitch_bend[ch] = v)
      def get_midi_pitch_bend(ch) = @pitch_bend[ch]
      def set_midi_cc_value(ch, n, v) = (@cc_values[ch][n] = v)
      def get_midi_cc_value(ch, n) = @cc_values[ch][n]
      def set_midi_nrpn_value(ch, i, v)
        return unless i >= 0 && i < 640
        @nrpn_values[ch][i] = v
        @run_order_written[ch][i] = (@run_order_writes[ch] += 1) if i < 32
      end
      def get_midi_run_order_written(ch, slot) = ((slot >= 0 && slot < 32) ? @run_order_written[ch][slot] : 0)
      def get_midi_nrpn_value(ch, i) = ((i >= 0 && i < 640) ? @nrpn_values[ch][i] : 0)
      def get_midi_mute(ch) = @mute[ch]
      def get_midi_mute_count(ch) = @mute_count[ch]
      def get_midi_save_count(ch) = @save_count[ch]
      def store_patch_image(_ch) = (@stored_images[@patch_image_program] = @patch_image)
      def get_midi_storing = 0
      def get_midi_program_count(ch) = @program_count[ch]
      def load_program_patch(ch) = put_program(ch, @program_pending[ch])

      # The rest of Host, for the handlers in Ruby, as in spms1_midi_state.h
      def request_midi_program(ch, program)
        return unless program < 16
        @program_pending[ch] = program
        @program_count[ch] += 1
      end

      def set_midi_mute(ch, on)
        @mute[ch] = on
        @mute_count[ch] += 1 if on != 0
      end

      def save_midi_patch(ch, program)
        make_patch_image(ch)
        @patch_image_program = program
        @save_count[ch] += 1
      end

      # Clear: the program not kept, written as a Save is.
      def clear_midi_program(ch, program)
        @patch_image = nil
        @patch_image_program = program
        @save_count[ch] += 1
      end

      def load_midi_patch(ch, program) = put_program(ch, program)
      def reset_midi_patch(ch) = reset_patch(ch)
      def request_midi_dump(_ch) = nil  # as the simulators in C, which send nothing back
      def get_nrpn_size = 640
      def get_patch_spec_hash_byte(i) = ((@patch_spec_hash >> (7 * i)) & 0x7F)
      def set_midi_patch_name(ch, i, c) = (@patch_name[ch][i] = c)
      def set_midi_editor_size(ch, size) = (@editor_data[ch] = Array.new(size, 0))
      def set_midi_editor_data(ch, i, value) = (@editor_data[ch][i] = value)

      # The patch as spms1_make_patch_image takes it: the CC values of the controls but the
      # performance ones, and each run order slot's time as a rank, 1 the first written, 0 never.
      def make_patch_image(ch)
        written = @run_order_written[ch]
        ranks = written.map { |w| w == 0 ? 0 : written.count { |o| o != 0 && o <= w } }
        cc = Array.new(128, 0)
        @saved_cc_entries.each do |entry|
          number = @nrpn_values[ch][384 + entry]
          cc[number] = @cc_values[ch][number] if number > 0 && number < 128
        end
        @patch_image = [@nrpn_values[ch].dup, cc, ranks, @patch_name[ch].dup, @editor_data[ch].dup]
      end

      # Load and a Program Change, as spms1_put_program: the program kept, a factory one (for
      # a #0-7 not kept, the one 8 above), or Initial.
      def put_program(ch, program)
        if program < 8
          return if apply_patch_image(ch, @stored_images[program])
          program += 8
        end
        put_fixed_patch(ch, @factory_programs[program] || @initial_patch)
      end

      # Power-up: program #0, if it is kept; if not, the default patch stays, as the factory #8.
      def load_saved_patch(ch)
        set_patch_name(ch, @factory_programs[8][0]) unless apply_patch_image(ch, @stored_images[0])
      end

      def set_patch_name(ch, name) = (@patch_name[ch] = name.bytes + Array.new(32 - name.size, 0))

      # As spms1_apply_patch_image, over the default patch.
      def apply_patch_image(ch, image)
        return unless image
        nrpn, cc, ranks, name, editor_data = image
        @nrpn_values[ch] = nrpn.dup
        @cc_values[ch] = cc.dup
        @run_order_writes[ch] = 0
        @run_order_written[ch].fill(0)
        (1..32).each { |rank| 32.times { |slot| set_midi_nrpn_value(ch, slot, nrpn[slot]) if ranks[slot] == rank } }
        @patch_name[ch] = name.dup
        @editor_data[ch] = editor_data.dup
        true
      end

      # The reset NRPN: Initial.
      def reset_patch(ch) = put_fixed_patch(ch, @initial_patch)

      # A factory program or Initial, as spms1_put_fixed_patch: every entry, the times the run order
      # was written and every CC to 0, then the default patch, written as at power-up by
      # spms1_patch.rb, and the CCs and the values it has in place of those.
      def put_fixed_patch(ch, patch)
        @nrpn_values[ch].fill(0)
        @run_order_writes[ch] = 0
        @run_order_written[ch].fill(0)
        @cc_values[ch].fill(0)
        spms1_write_default_patch(ch)
        name, values = patch
        values.each do |entry, cc, value|
          set_midi_nrpn_value(ch, 384 + entry, cc)
          set_midi_nrpn_value(ch, 512 + entry, value)
          set_midi_cc_value(ch, cc, value) if cc != 0
        end
        set_patch_name(ch, name)
        @editor_data[ch] = []
      end
      def get_bus_signal(slot) = @bus_signals[slot & 511]
      def set_bus_signal(slot, v) = (@bus_signals[slot & 511] = v)
      def get_active_module(slot) = @active_modules[slot & 31]
      def set_active_module(slot, v) = (@active_modules[slot & 31] = v)
      def float_max(a, b) = (a > b ? a : b)
      def float_min(a, b) = (a < b ? a : b)
      def set_chorus_line(index, v) = (@chorus_line[index & 511] = v)

      def get_chorus_line(index) = @chorus_line[index & 511]

      def set_table(number, index, v) = (@tables[number][index & 127] = v)

      def get_table(number, index) = @tables[number][index & 127]

      def set_limiter_line(index, v) = (@limiter_line[index & 255] = v)

      def get_limiter_line(index) = @limiter_line[index & 255]

      def set_delay_line(channel, index, v) = (@delay_line[channel][index & 16383] = (v * 32768.0).to_i.clamp(-32768, 32767) / 32768.0)

      def get_delay_line(channel, index) = @delay_line[channel][index & 16383]

      def set_output(channel, index, v) = (@output[channel][index & 63] = v)

      def get_output(channel, index) = @output[channel][index & 63]
      def set_sample_rate(v) = (@sample_rate = v)
      def get_sample_rate = @sample_rate
      def set_audio_buffers(v) = (@audio_buffers = v)
      def get_audio_buffers = @audio_buffers
      def set_audio_buffer_words(v) = (@audio_buffer_words = v)
      def get_audio_buffer_words = @audio_buffer_words

      # The MIDI on its way to the synth, bytes, which the parser and the handlers in Ruby
      # (spms1_midi_parser.rb and spms1_control.rb), the ones Spinel compiles, take at the start of each
      # buffer. One port (0), where spms1_midi_state.h has three.
      def write_midi(*bytes) = bytes.each { |b| @midi_queue << b }
      def receive_midi_byte = (@midi_queue.empty? ? -1 : @midi_queue.pop)
    end
  end
end

# Host, whose functions the MIDI handlers in Ruby call: those above.
module Host
  def self.ffi_func(name, _args, _ret)
    raise NotImplementedError, "Host.#{name} is not simulated" unless Spms1::C.respond_to?(name)
    define_singleton_method(name) { |*args| Spms1::C.public_send(name, *args) }
  end
end
