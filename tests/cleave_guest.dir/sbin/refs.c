/* The inner loops of CLEAVE in C, under names that start with ref_. */
#define SPAN(name) ref_##name
#include "../../../root/cleave/tools/host/span_ref.c"
#include "../../../root/cleave/tools/host/walk_ref.c"
#include "../../../root/cleave/tools/host/mix_ref.c"
