/* CLEAVE 2's raster once more, built on the C loops of refs.c, so that the test
 * can draw the same picture both ways. */
#define walk_row ref_walk_row
#define span_dim ref_span_dim
#define span_copy ref_span_copy
#define raster_rows ref_raster_rows
#include "../../../root/cleave2/raster.c"
