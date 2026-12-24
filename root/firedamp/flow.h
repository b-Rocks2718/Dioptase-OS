#ifndef FIREDAMP_FLOW_H
#define FIREDAMP_FLOW_H

/* The way to the hero, through the open, from anywhere around: worked out for
 * squares of 8 x 8 cells, several times a second. */

#define FLOW_FAR 4095                /* no way, or too far */

int flow_init(void);                 /* -1 if there is no memory for it */

void flow_tick(int x, int y);

/* Steps of 8 cells to the hero from a place (1/256 cells). */
int flow_steps(int x, int y);

/* The direction to go from there, length 256; returns 0 if there is no way. */
int flow_way(int x, int y, int* dx, int* dy);

#endif
