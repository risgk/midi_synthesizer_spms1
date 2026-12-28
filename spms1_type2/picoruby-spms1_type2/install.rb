#!/usr/bin/env ruby
# Adds SPMS-1 to a checkout of PicoRuby, for the R2P2 of Raspberry Pi Pico 2 and Pico 2 W, or takes it out again:
#
#   ruby install.rb PICORUBY_FOLDER
#   ruby install.rb --remove PICORUBY_FOLDER
#
# A line in each build_config/r2p2-*-pico2*.rb, and one at the end of R2P2's CMakeLists.txt; nothing is copied, so
# this folder stays where it is.
remove = ARGV.delete('--remove')
root = ARGV[0]
cmake = root && File.join(root, 'mrbgems/picoruby-r2p2/cmake/CMakeLists.txt')
abort "usage: ruby install.rb [--remove] PICORUBY_FOLDER" unless ARGV.size == 1
abort "#{root} is not a checkout of PicoRuby 4.1" unless File.file?(cmake)

MARK = '# picoruby-spms1_type2'
OLD_MARK = '# picoruby-spms1'  # Its name in v0.17.0: MARK starts with it

def edit(path)
  content = File.read(path)
  changed = yield content.lines.reject { |line| line.include?(OLD_MARK) }.join
  puts "#{changed == content ? 'As it was' : 'Written'}: #{path}"
  File.write(path, changed) unless changed == content
end

Dir.glob(File.join(root, 'build_config/r2p2-*-pico2{,_w}.rb')).sort.each do |path|
  edit(path) do |content|
    next content if remove
    content.sub(/^end\s*\z/) { "  conf.gem #{__dir__.dump}  #{MARK}\n#{$&}" }
  end
end
edit(cmake) do |content|
  next content if remove
  content = "#{content}\n" unless content.end_with?("\n")
  "#{content}include(\"#{__dir__}/r2p2.cmake\")  #{MARK}\n"
end
