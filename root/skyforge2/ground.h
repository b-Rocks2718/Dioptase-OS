#ifndef GROUND_H
#define GROUND_H
#include "target.h"
#include "shot.h"

/* What fights on the land and on the water (ground.c). It stands on the ground as it is at this moment: water deeper than
 * they are tall drowns them, a trench swallows them, lava burns on contact, a ship without water lies there and leans. */

#define UNITS 48
#define ROUTE_POINTS 96

/* Coordinates and formations live with the land in tools/world/camps.py.
 * Each field has one depot and a light gun. Destroy the depot to close it. */
#define CAMP_COLUMN 1                /* tanks in the dry bed below the Downs lake */
#define CAMP_FIELD_W 2
#define CAMP_FIELD_N 3
#define CAMP_FIELD_E 4
#define CAMP_DOCK 5                  /* ships in the moat, dry at the start */
#define CAMP_MAST 6                  /* airship mooring */
#define CAMP_RAIL 7                  /* locomotive and wagons */
#define CAMP_FLEET 8                 /* three ships on shallow banks */
#define CAMP_RADAR 9                 /* dishes and launchers in the Rocks */
#define CAMP_SUPPLY 10               /* night convoy and searchlights */
#define CAMP_KEEP 11                 /* five tower guns in the Taken Land */

void ground_open(void);
void ground_beat(void);
void ground_draw(struct Frame* f);
/* KIND_TANK .. KIND_LIGHT; for KIND_SHIP and KIND_TRAIN `variant` says which (0: the smallest or the engine). Its number,
 * NONE. No other unit ever gets that number, so it may be kept after it is lost. */
int unit_new(int kind, int side, int variant, int x, int y, int yaw);
int unit_target(int u);              /* the slot of its (main) target */
/* Inspect a live slot. NONE after destruction or if no such member exists.
 * The index counts members of this kind from zero in original file order. */
int camp_unit(int camp, int kind, int index);
int unit_stranded(int u);            /* a ship stands clear of water and cannot fire */
int unit_alert(int u);               /* a dish or lamp sees the player */
/* It goes this way: places on the map, 16.16 m, x and y by turns, copied; at most ROUTE_POINTS, metres a second. Trucks and tanks follow each
 * other in the order in which they were made. At the end it stops, or begins again (`round`). */
void unit_route(int u, int* points, int n, int speed, int round);
/* Restart a moving column on another straight of its original route. */
void unit_rejoin(int u, int x, int y);
/* Whom it shoots at: 0 at nobody, 1 at whoever comes near, 2 at us first. */
void unit_fire(int u, int how);
/* A wave has reached it: lost to the flood, and the wreck goes along with it, 16.16 m a beat. */
void unit_sweep(int u, int vx, int vy);
int units_left(int kind, int side);

/* Camps that belong to the land and are built by tools/world (camp numbers in land_format.h's list of things,
 * THING_CAMP): everybody of one is put there, with their guns. How many. */
int camp_open(int camp, int side);
/* Deploy one member by file ordinal. Return its unit number or NONE. */
int camp_call(int camp, int side, int kind, int member);
/* Set the visible turrets and optionally read a point on deck in 16.16 metres. */
void unit_deck(int u, int guns, int ahead, int* at);

#endif
