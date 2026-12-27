#ifndef THING_H
#define THING_H
#include "game.h"

/* What stands along the roads and answers (thing.c): petrol stations, gates, exits, lights, walls with
 * films, things to find, and everything solid. The kinds and what their numbers mean are written in
 * tools/kit/kinds.py. */

/* The region and the start to which an exit leads for us, now. */
int exit_leads(struct Thing* t, int* start);
/* A region has been entered: its things stand as the save says. */
void things_open(void);
void things_beat(void);
void things_draw(struct Frame* f);
/* We have flashed our lamps: whatever can answers. */
void things_flash(void);

/* Tell a thing by its name to open (1) or to shut (0): a gate, a row of lights. Nothing happens if there
 * is none. */
void thing_tell(char* name, int open);
/* Whether it is open, burns, has been taken. */
int thing_open(char* name);
/* The place of a thing. */
void thing_spot(int thing, struct Spot* s);
/* The number of the station of a number, or NONE. */
int station_thing(int number);
/* In how many beats we have last been under the roof of a station: 0 while we are. */
extern int g_station_ago;

/* What solid things on the road do to a car: DID_SLAM, DID_HIT or 0; ours also breaks what gives way. */
int blocks_meet(struct Car* c, int ours);
#endif
