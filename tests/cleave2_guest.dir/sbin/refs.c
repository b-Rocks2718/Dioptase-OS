/* The inner loops of CLEAVE 2 in C, under names that start with ref_. */
#define SPAN(name) ref_##name
#include "../../../root/cleave2/tools/host/span_ref.c"
#include "../../../root/cleave2/tools/host/walk_ref.c"
#include "../../../root/cleave2/tools/host/mix_ref.c"
