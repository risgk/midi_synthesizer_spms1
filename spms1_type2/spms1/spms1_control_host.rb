# MIDI Synthesizer SPMS-1 (type-2): Host, the C functions the MIDI handlers (spms1_control.rb) call,
# as Spinel takes them
#
# spms1_midi_state.h defines them, for the device and every host that runs the synth's C.
module Host
  ffi_func :receive_midi_byte,        [],                       :int32
  ffi_func :get_midi_storing,         [],                       :int32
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
  ffi_func :set_midi_editor_size,     [:uint8, :int32],         :void
  ffi_func :set_midi_editor_data,     [:uint8, :int32, :uint8], :void
end
