# MIDI Synthesizer SPMS-1 (type-2): the loop mruby/c runs the MIDI handlers (spms1_control.rb) in
#
# compiled after spms1_control.rb into the same bytecode (control_gen.sh). The host (spms1_control.c)
# resumes the VM with each message; midi_receive handles it, and its next Host.receive_midi_message,
# finding none, stops the VM, which the next message resumes here.
while true
  midi_receive
end
