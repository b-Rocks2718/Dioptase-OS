#ifndef LAND_LOAD_H
#define LAND_LOAD_H
/* The game's immutable tables in the shared, read-only map of data/land.dat.
 * The caller keeps the file and mutable land maps alive for the whole game. */
#include "land_format.h"

extern struct LandHeader* g_land;
extern struct LandThing* g_things;
extern struct LandPlace* g_places;

/* In user mode, once after land_init and before starting workers. Zero on success. */
int land_open(void);
/* Independent jobs own disjoint [from,to) block ranges until the startup barrier.
 * Sequential consistency suffices. No other reader or writer may use these cells yet. */
void land_unpack(int from, int to);
/* Resolve a name index, returning the empty string for an unnamed thing. */
char* land_name(int i);

#endif
