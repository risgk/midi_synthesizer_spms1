/* Class SPMS1 (spms1_synth.rb) for mruby/c: the API of the synth (spms1_synth.h) to Ruby */
#ifndef SPMS1_SYNTH_MRUBYC_H
#define SPMS1_SYNTH_MRUBYC_H

#ifdef __cplusplus
extern "C" {
#endif

/* Defines what spms1_synth.rb calls, after mrbc_init_class. */
void spms1_synth_mrubyc_init(void);

/* Lets go the note that the last message written left on. */
void spms1_synth_mrubyc_release(void);

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SYNTH_MRUBYC_H */
