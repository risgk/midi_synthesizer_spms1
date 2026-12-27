# The gems of the mruby that SPMS-1 can run the sequencer on (see update.sh): no compiler and no I/O
MRuby::CrossBuild.new('spms1') do |conf|
  toolchain :gcc
  conf.mrbcfile = "#{MRUBY_ROOT}/build/host/bin/mrbc"
  conf.gem core: 'mruby-fiber'       # sleep_ms gives the time back from a Fiber
  conf.gem core: 'mruby-string-ext'  # Integer#chr
end
