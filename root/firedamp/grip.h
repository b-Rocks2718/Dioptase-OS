#ifndef FIREDAMP_GRIP_H
#define FIREDAMP_GRIP_H

/* Feeling for surfaces: what everything that walks, crawls or flies uses to
 * find its way along rough, crumbling ground. */

/* What a body feels of the ground around it. */
struct Grip {
  int near;                          /* distance to the closest firm cell, 1/256 cells; 0 inside one */
  int nx;                            /* direction away from what is firm, length 256; 0, 0 if nothing is */
  int ny;
  int count;                         /* firm cells felt; loose ones that are falling are none */
};

#define GRIP_REACH 9                 /* cells it feels around */
#define GRIP_CRUMB 5                 /* firm cells within that, up to which nothing is there to hold on to: a drop of
                                      * wax in the air, a splinter */
#define GRIP_NONE 4096               /* near, if there is nothing */

/* Make the table of offsets. Returns 0 or -1. */
int grip_init(void);

/* Feel around a place. If (nx, ny) is not zero it is the way the back points of
 * someone who holds on to a surface: then what lies on the other side counts
 * for little, so that a low ceiling does not confuse who walks on the floor. */
void grip_feel(struct Grip* g, int x, int y, int nx, int ny);

/* Go from (x, y) in direction (dx, dy), length 256, until something firm or
 * for `most` cells. Returns the distance in 1/256 cells, -1 if nothing was met. */
int grip_ray(int x, int y, int dx, int dy, int most);

/* Is the cell at this place (1/256 cells) firm? */
int grip_firm(int x, int y);

#endif
