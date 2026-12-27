/* Class SPMS1 (spms1_synth.rb) for mruby: the API of the synth (spms1_synth.h) to Ruby */
#ifndef SPMS1_SYNTH_MRUBY_H
#define SPMS1_SYNTH_MRUBY_H

#include "src/mruby/mruby.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Defines what spms1_synth.rb calls. */
void spms1_synth_mruby_init(mrb_state* mrb);

/* Lets go the note that the last message written left on. */
void spms1_synth_mruby_release(void);

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SYNTH_MRUBY_H */
