/*
 * MIDI Synthesizer SPMS-1 (type-2): runs a Ruby script ("script.rb") on core 0, on mruby or mruby/c, which plays the synth
 * by the class SPMS1 of the gem. With a VM of your own, this is what the gem needs:
 *
 * - The init of the gem: mruby's own build calls it for a gem of its build_config; with neither, call it as here
 * - The class in Ruby, "mrblib/spms1.rb": here compiled with the script
 * - `sleep_ms`, which the class waits by when the synth has no room for a message
 */
#include "pico/stdlib.h"

extern const uint8_t script_bytecode[];

#if !defined(SPMS1_MRUBYC)

#include <mruby.h>

#include "../../../spms1/spms1_synth_ruby.h"

static mrb_value m_sleep_ms(mrb_state *mrb, mrb_value self) {
  mrb_int ms;
  mrb_get_args(mrb, "i", &ms);
  sleep_ms(ms > 0 ? (uint32_t)ms : 0);
  return mrb_nil_value();
}

/* Returns when the script has ended: false if by an exception */
static bool run_script(void) {
  mrb_state *mrb = mrb_open();
  if (!mrb) {
    return false;
  }
  mrb_define_method(mrb, mrb->kernel_module, "sleep_ms", m_sleep_ms, MRB_ARGS_REQ(1));
  mrb_picoruby_spms1_type2_gem_init(mrb);
  mrb_load_irep(mrb, script_bytecode);
  return !mrb->exc;
}

#else

#include <mrubyc.h>

#include "../../../spms1/spms1_synth_ruby.h"

static uint8_t s_memory[32 * 1024] __attribute__((aligned(8)));  /* the VM's */

static void c_sleep_ms(mrbc_vm *vm, mrbc_value *v, int argc) {
  int ms = (argc >= 1 && mrbc_type(v[1]) == MRBC_TT_INTEGER) ? (int)mrbc_integer(v[1]) : 0;
  sleep_ms(ms > 0 ? (uint32_t)ms : 0);
  SET_NIL_RETURN();
}

void mrbc_hal_abort(const char *s) {
  (void)s;
  panic_unsupported();
}

/* Returns when the script has ended: false if by an exception */
static bool run_script(void) {
  mrbc_init_alloc(s_memory, sizeof(s_memory));
  mrbc_init_global();
  mrbc_init_class();
  mrbc_define_method(0, mrbc_class_object, "sleep_ms", c_sleep_ms);
  mrbc_spms1_type2_init(0);

  mrbc_vm *vm = mrbc_vm_open(0);
  if (!vm || mrbc_load_mrb(vm, script_bytecode) != 0) {
    return false;
  }
  mrbc_vm_begin(vm);
  while (mrbc_vm_run(vm) == 0 && !mrbc_israised(vm)) {
  }
  return !mrbc_israised(vm);
}

#endif

int main(void) {
  gpio_init(PICO_DEFAULT_LED_PIN);
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  gpio_put(PICO_DEFAULT_LED_PIN, true);  /* on while the script runs, blinking after an exception */

  bool ended = run_script();
  for (;;) {
    gpio_put(PICO_DEFAULT_LED_PIN, false);
    sleep_ms(200);
    gpio_put(PICO_DEFAULT_LED_PIN, !ended);
    sleep_ms(200);
  }
}
