#ifndef SKY_H
#define SKY_H

/* sky.c: the painted sky. A new picture is begun: nothing is known of its rays yet. */
void sky_begin(int row0, int row1, int focal, int bright);
#ifndef DELVE_HOST
#define SKY_PENDING 0x8000          /* outside RGB444, distinct from deferred opaque pixels */
void sky_neighbour(int y, int x);
void sky_finish(void);
#endif
/* Draw what is seen of it in pixels x0 .. x1 - 1 of row y; tex is the region's texture that its
 * faces carry, the first of three. */
void sky_run(int tex, int y, int x0, int x1);

#endif
