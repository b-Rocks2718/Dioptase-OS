#ifndef FAR_H
#define FAR_H
#include "geo.h"

/* What lies beyond the last blocks one sees: the outline of the land against the sky, in two
 * layers of haze, from the heights that terra_far (terra.h) gives. Only in the sandbox; the
 * story's worlds end where they end. */

/* Find the shared memory. 0, or -1. */
int far_init(void);
/* The outline as it is seen from here, all of it at once: after a world has come up. */
void far_open(void);
/* Go on with it, a share of the directions with every tick. */
void far_tick(void);
/* Is there an outline to be drawn? Another realm, the ground over one's head, or water take it
 * away. */
void far_show(int on);

/* For the renderer: the outline in one column of the fan, before everything see-through is
 * drawn. (rx, rz) is the column's ray and length how long that is; rows [row0, row1) of the
 * view are free where they are SKY_BIT, and get a colour of View.haze and the depth `deep_as`. */
void far_column(struct View* v, int heading, int length, unsigned short* out, unsigned short* deep, int row0, int row1, int deep_as);

#endif
