/* Compile the C reference DSP loops under ref_* names for guest comparison
 * against the Dioptase assembly routines in root/delve2/mix.s. */
#define MIX_REF_SYM(name) ref_##name
#include "../../../root/delve2/tools/host/mix_ref.c"
