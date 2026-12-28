#ifndef AIR_H
#define AIR_H
#include "target.h"
#include "shot.h"

/* All aircraft but our own (air.c): how they fly, what goes on in their heads, how they look and how they fall. They use
 * the same air and the same land as we do: a ridge can catch a low-flying attacker. */

#define FLYERS 24

/* What somebody has been told to do. He does it until he is told otherwise, but defends himself if he is shot at. */
#define ORDER_FREE 0                 /* looks for somebody of the other side and fights him */
#define ORDER_KEEP 1                 /* flies with `a` (a flyer; NONE: us), slot `b` of the formation */
#define ORDER_ATTACK 2               /* a: a target's slot */
#define ORDER_GUARD 3                /* stays near target a, fights who comes near it */
#define ORDER_ROUTE 4                /* a: the first of its points (air_route), b: how many; round and round if b < 0 */
#define ORDER_BOMB 5                 /* a: target; flies straight and level over it, then home. b: height above target in metres, 0 for 126 */
#define ORDER_FLEE 6                 /* away from us, low, through canyons */
#define ORDER_LEAVE 7                /* goes home and is gone when nobody sees it */

#define ORDER_DOCK 8                 /* descend to a, b in whole metres and hover just over the surface */

/* The places of a route, 16.16 m: they are copied. Its number for ORDER_ROUTE. */
int air_route(int* points, int n);

void air_open(void);
void air_beat(void);
void air_draw(struct Frame* f);
/* A new one: KIND_SPARROW ... KIND_BALLOON, or KIND_WING. Whole metres over the datum, yaw 65536 to the turn. Its number, NONE if the air is full.
 * No other flier ever gets that number, so it may be kept after it has fallen. */
int flyer_new(int kind, int side, int x, int y, int z, int yaw);
void flyer_order(int who, int order, int a, int b);
/* A formation of n of them; the numbers go to `out` if that is not NULL. How many there are. */
int flyer_squad(int kind, int side, int n, int x, int y, int z, int yaw, int order, int a, int* out);
/* Current zero-based waypoint for a route, or NONE after leaving it. */
int flyer_point(int who);
/* Set a cruising speed in metres per second, with gradual acceleration. */
void flyer_speed(int who, int mps);
int flyer_target(int who);           /* its slot in the list of targets; NONE: it has fallen or gone home */
/* The number of whoever flies in place i of 0..FLYERS-1 at present, NONE: nobody. To go through all of them. */
int flyer_at(int i);
/* 1 while it is on its way home (ORDER_LEAVE), as a bomber is once it has let go. */
int flyer_leaves(int who);
int flyers_left(int side);
/* 0..256: how well they aim, see, fly: from the difficulty; a named one adds his own. */
extern int g_skill;
extern int g_keen;                   /* the same for this mission: the later in the war, the better they are */

/* The named ones. */
#define NAME_NONE 0
#define NAME_MAGPIE 1
#define NAME_WREN 2
#define NAME_RIVET 3
#define NAME_COG 4
#define NAME_CRANK 5
#define NAME_PEWTER 6
#define NAME_KING 7
#define NAMES 8
/* Join both halves of a Shard around one flight path and target. */
void flyer_join(int who);
/* Beats since an ace has turned round to come at us, flaring white; 0: he has not. */
int flyer_turns(int slot);
/* A seeker has come close enough for the ace to see it. One if decoyed. */
int flyer_flare(int slot);
/* Withdraw a live pilot without awarding a kill or leaving a wreck. */
void flyer_withdraw(int who);
void flyer_name(int who, int name);

#endif
