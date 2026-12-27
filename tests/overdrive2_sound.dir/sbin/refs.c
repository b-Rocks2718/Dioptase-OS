/* Compile the C reference DSP loops in root/overdrive2/mix.c under ref_* names
 * for bit-identity verification against the Dioptase assembly loops in mix.s. */
#define MIX_REF_ONLY 1
#define MIX_REF_SYM(name) ref_##name
#include "../../../root/overdrive2/mix.c"
