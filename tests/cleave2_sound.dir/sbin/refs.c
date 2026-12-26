/* The inner loops of the sound in C, under names that start with ref_. */
#define SPAN(name) ref_##name
#include "../../../root/cleave2/tools/host/mix_ref.c"
