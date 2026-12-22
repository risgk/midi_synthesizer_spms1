# MIDI Synthesizer SPMS-1 (type-2): Host, the C functions the MIDI handlers (spms1_control.rb) call,
# as Spinel takes them, for SPMS-1 Web, which compiles the handlers with the synth
#
# spms1_midi_state.h defines them, for every host that runs the synth's C. mruby/c, which runs the
# handlers elsewhere, does not read this file: spms1_control.c defines Host there, the same names
# calling the same functions.
module Host
  ffi_func :receive_midi_message,     [],                       :int32
  ffi_func :get_sysex_byte,           [:int32],                 :int32
  ffi_func :get_patch_spec_hash_byte, [:int32],                 :int32
  ffi_func :get_nrpn_size,            [],                       :int32
  ffi_func :get_midi_note_on_pitch,   [:uint8],                 :uint8
  ffi_func :get_midi_note_on_state,   [:uint8],                 :uint8
  ffi_func :get_midi_mute,            [:uint8],                 :uint8
  ffi_func :set_midi_note_on_pitch,   [:uint8, :uint8],         :void
  ffi_func :set_midi_note_on_state,   [:uint8, :uint8],         :void
  ffi_func :set_midi_pitch_bend,      [:uint8, :int32],         :void
  ffi_func :set_midi_cc_value,        [:uint8, :uint8, :uint8], :void
  ffi_func :set_midi_nrpn_value,      [:uint8, :int32, :uint8], :void
  ffi_func :set_midi_mute,            [:uint8, :uint8],         :void
  ffi_func :reset_midi_patch,         [:uint8],                 :void
  ffi_func :save_midi_patch,          [:uint8, :uint8],         :void
  ffi_func :load_midi_patch,          [:uint8, :uint8],         :void
  ffi_func :clear_midi_program,       [:uint8, :uint8],         :void
  ffi_func :request_midi_program,     [:uint8, :uint8],         :void
  ffi_func :request_midi_dump,        [:uint8],                 :void
  ffi_func :set_midi_patch_name,      [:uint8, :int32, :uint8], :void
end
