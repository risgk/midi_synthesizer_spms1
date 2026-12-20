#!/usr/bin/env python3
# Marks the functions of mruby/c that the MIDI handlers run (spms1_control.rb on core 0) to go in
# RAM on the device, as MRBC_RAM_FUNC (vm_config.h: the section the sketch's linker script puts in
# RAM, .time_critical, and nothing on the hosts): from flash they are fetched through the XIP cache,
# which core 1 shares, and each miss costs both cores. Run it on the vendored sources again after
# updating them; a function already marked is left as it is, and one not found is reported.
#
#   python3 mrubyc_mcu/mark_ram.py
#
# The list is what an emulator run of the handlers on the sketch's ELF reached (notes, CCs, NRPNs,
# Pitch Bend, a SysEx of NRPN values and one of the name, Reset), about 15 KB of code.
import os, re, sys

FUNCS = '''
mrbc_vm_run send_by_name op_getconst op_enter sub_op_return mrbc_push_callinfo mrbc_pop_callinfo
search_index search_builtin_symbol mrbc_search_symid mrbc_make_nested_symbol_s mrbc_symid_to_str
mrbc_find_method mrbc_traverse_class_tree mrbc_find_class_by_object
binary_search mrbc_kv_get mrbc_get_class_const mrbc_get_const
mrbc_incref mrbc_decref mrbc_compare
mrbc_raw_alloc mrbc_raw_free mrbc_raw_realloc nlz8 nlz16 calc_index add_free_block remove_free_block
c_integer_lshift c_integer_rshift c_integer_and c_integer_or c_object_neq c_hash_dup
c_array_get c_array_set c_array_deconstruct mrbc_array_get mrbc_array_set
'''.split()

src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'spms1', 'src', 'mrubyc')
files = sorted(f for f in os.listdir(src) if f.endswith(('.c', '.h')))
found = set()
for name in files:
    path = os.path.join(src, name)
    text = open(path).read()
    out = []
    for line in text.split('\n'):
        for func in FUNCS:
            # A definition: at the start of a line, a return type and the name, not a declaration.
            m = re.match(r'^((?:static\s+)?(?:inline\s+)?[A-Za-z_][\w \*]*?[\s\*])' + func + r'\s*\(', line)
            if m and not line.rstrip().endswith(';'):
                found.add(func)
                if 'MRBC_RAM_FUNC' not in line:
                    line = 'MRBC_RAM_FUNC ' + line
        out.append(line)
    new = '\n'.join(out)
    if new != text:
        open(path, 'w').write(new)
missing = [f for f in FUNCS if f not in found]
print('marked %d of %d' % (len(found), len(FUNCS)) + ('; not found: ' + ' '.join(missing) if missing else ''))
sys.exit(1 if missing else 0)
