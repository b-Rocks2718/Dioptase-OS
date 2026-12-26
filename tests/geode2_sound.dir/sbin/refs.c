/* Compile the C reference DSP loops under ref_* names for guest comparison
 * against the Dioptase assembly routines in root/geode2/mix.s. */
#define MIX_REF_SYM(name) ref_##name
#include "../../../root/geode2/tools/host/mix_ref.c"
