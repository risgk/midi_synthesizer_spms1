#!/usr/bin/env ruby
# Marks the functions of mruby/c that a script on core 0 runs (the MIDI handlers did, until v0.16.0) to go in
# RAM on the device, as MRBC_RAM_FUNC (vm_config.h: the section the sketch's linker script puts in
# RAM, .time_critical, and nothing on the hosts): from flash they are fetched through the XIP cache,
# which core 1 shares, and each miss costs both cores. Run it on the vendored sources again after
# updating them; a function already marked is left as it is, and one not found is reported.
#
#   ruby mrubyc_mcu/mark_ram.rb [DIR]
#
# DIR is the sources, spms1/src/mrubyc by default. The list is what an emulator run of the handlers
# on the sketch's ELF reached (notes, CCs, NRPNs, Pitch Bend, a SysEx of NRPN values and one of the
# name, Reset), about 15 KB of code.

FUNCS = %w[
  mrbc_vm_run send_by_name op_getconst op_enter sub_op_return mrbc_push_callinfo mrbc_pop_callinfo
  search_index search_builtin_symbol mrbc_search_symid mrbc_make_nested_symbol_s mrbc_symid_to_str
  mrbc_find_method mrbc_traverse_class_tree mrbc_find_class_by_object
  binary_search mrbc_kv_get mrbc_get_class_const mrbc_get_const
  mrbc_incref mrbc_decref mrbc_compare
  mrbc_raw_alloc mrbc_raw_free mrbc_raw_realloc nlz8 nlz16 calc_index add_free_block remove_free_block
  c_integer_lshift c_integer_rshift c_integer_and c_integer_or c_object_neq c_hash_dup
  c_array_get c_array_set c_array_deconstruct mrbc_array_get mrbc_array_set
].freeze

# A definition: at the start of a line, a return type and the name, not a declaration.
DEFINITION = FUNCS.to_h { |f| [f, /\A(?:static\s+)?(?:inline\s+)?[A-Za-z_][\w *]*?[\s*]#{f}\s*\(/] }

dir = ARGV[0] || File.join(__dir__, '..', 'spms1', 'src', 'mrubyc')
found = {}
Dir.glob(File.join(dir, '*.{c,h}')).sort.each do |path|
  text = File.read(path)
  lines = text.split("\n", -1).map do |line|
    FUNCS.each do |f|
      next unless DEFINITION[f].match?(line) && !line.rstrip.end_with?(';')

      found[f] = true
      line = "MRBC_RAM_FUNC #{line}" unless line.include?('MRBC_RAM_FUNC')
    end
    line
  end
  marked = lines.join("\n")
  File.write(path, marked) if marked != text
end
missing = FUNCS.reject { |f| found[f] }
puts "marked #{found.size} of #{FUNCS.size}" + (missing.empty? ? '' : "; not found: #{missing.join(' ')}")
exit(missing.empty? ? 0 : 1)
