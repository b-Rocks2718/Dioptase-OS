#ifndef REGION_H
#define REGION_H
#include "game.h"
#include "giant.h"                   /* us_far and its like */

/* What only happens in one region (r_NAME.c): NAME_open once when a land has been loaded, NAME_beat with every beat while
 * we are within REGION_NEAR metres of it, NAME_draw when it may be seen. region.c has the table. */

void regions_open(void);
void regions_beat(void);
void regions_draw(struct Frame* f);
/* Which region we are in: the nearest of the large places of the land (REGION_*). */
int region_here(void);

/* The sea can reach the harbour even when our plane is far from the shore. */
void sea_open(void);
void sea_beat(void);
void sea_draw(struct Frame* f);
int sea_inlet(void);
int sea_breach(void);
void flats_open(void);
void flats_beat(void);
void flats_draw(struct Frame* f);
void lastsea_open(void);
void lastsea_beat(void);
void lastsea_draw(struct Frame* f);
void funnels_open(void);
void funnels_beat(void);
void funnels_draw(struct Frame* f);
void stripes_open(void);
void stripes_beat(void);
void stripes_draw(struct Frame* f);
void oldland_open(void);
void oldland_beat(void);
void oldland_draw(struct Frame* f);

#endif
