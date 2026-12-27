# The gems of the mruby that SPMS-1 can run a script, or the phrase, on (see update.sh): no compiler and no I/O
MRuby::CrossBuild.new('spms1') do |conf|
  toolchain :gcc
  conf.mrbcfile = "#{MRUBY_ROOT}/build/host/bin/mrbc"
  conf.ports :spms1                  # that of mruby-task is in update.sh
  conf.gem core: 'mruby-task'        # sleep_ms, and the timer, stop the VM between two instructions
  # What mruby/c has too, and what goes with it
  conf.gem core: 'mruby-array-ext'
  conf.gem core: 'mruby-hash-ext'
  conf.gem core: 'mruby-math'
  conf.gem core: 'mruby-numeric-ext'
  conf.gem core: 'mruby-object-ext'
  conf.gem core: 'mruby-range-ext'
  conf.gem core: 'mruby-sprintf'
  conf.gem core: 'mruby-string-ext'  # Integer#chr
end
