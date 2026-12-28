/* Class SPMS1 for mruby and mruby/c: the API of the synth (spms1_synth.h) to Ruby (spms1_synth_ruby.c), after the header of
   the VM */
#ifndef SPMS1_SYNTH_RUBY_H
#define SPMS1_SYNTH_RUBY_H

#ifdef __cplusplus
extern "C" {
#endif

/* Define what the class calls. The names are those that mruby and FemtoRuby give the init of a gem. */
#if defined(SPMS1_MRUBYC)
void mrbc_spms1_type2_init(mrbc_vm *vm);  /* after mrbc_init_class; vm may be 0 */
#else
void mrb_picoruby_spms1_type2_gem_init(mrb_state *mrb);
void mrb_picoruby_spms1_type2_gem_final(mrb_state *mrb);
#endif

/* Lets go the note that the last message written left on. */
void spms1_synth_ruby_release(void);

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SYNTH_RUBY_H */
