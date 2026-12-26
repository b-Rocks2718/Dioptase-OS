#ifndef CLEAVE_PARTS_H
#define CLEAVE_PARTS_H
#include "world.h"

/* What the parts of the simulation share: world.c (machines and boxes),
 * player.c and beam.c. For everybody else there is world.h. */

/* Speeds are Q16 metres per tick, accelerations per tick again; all of them for
 * bodies of size 0. */
#define GRAVITY 273                  /* 15 m/s^2 */
#define FALL_MAX 32768               /* 30 m/s */
#define SHOT_RANGE 3932160           /* 60 m */
#define LOST_LIMIT 5                 /* ticks inside a wall before that counts as an accident */
#define FOR_GOOD 3600                /* what stays pressed for a minute or more has done all it can */
#define THROW_TICKS 70               /* of flight from a pad that does not say */

/* world.c */
void cue_at(int what, int* at);
void event_at(int n, int* at);       /* a story event, raised at most once per attempt */
int weight(int size);                /* what a body of that size falls faster by in every tick */
int driven(struct LevelEntity* d);   /* whether everything it listens to is on; without inputs it is */
int present(struct LevelEntity* d);  /* whether a prop or a light is there at all (p6) */
int touching(int* alo, int* ahi, int* blo, int* bhi);
void box_extent(struct Thing* t);
void dissolve(int i);                /* send a box back to where it is dropped from */
int holder_of(int i);                /* the player who carries thing i of this world, or -1 */
void world_of(int* at);              /* make the world that a point is in the current one */
void memory_mark(int slot, int bit); /* set MEMORY_* of the region in a slot */

/* player.c */
void player_new(struct Player* p);   /* nobody in particular, nowhere */
/* One tick of a living player; `pressed` are the buttons that were not held
 * before. player_ease lets their camera drift back to where it belongs. */
void player_act(struct Player* p, struct Input* in, int pressed);
void player_ease(struct Player* p);
void player_die(int cause);          /* all of them */
void player_drop(struct Player* p);  /* let go of what they carry */
void player_carry(struct Player* p); /* give the box in their hands its speed */
void player_upright(struct Player* p, int up); /* another way is up for them now */
void players_join(void);             /* the second one goes back into the first, who keeps the number that
                                        the fork gave them until they leave the room */

/* Turn a box that points along `yaw`, as seen by somebody for whom `top` is up:
 * so, and then through end `which` of a passage unless that is -1. From now on it
 * falls away from now_up, whichever of its sides that is. */
void box_turn(struct Thing* t, int which, int yaw, int top, int now_up);

/* Whether the floor below a point is the bottom of a pit. */
int over_void(int* at, int up);

/* What the ground does to whoever stands on it: its speed. */
void ground_speed(int ground, int* v);

/* beam.c */
/* world_trace, but where it meets a passage it goes on behind it. Returns 1 +
 * the end it went into, or 0. */
int trace_through(int* from, int* dir, int reach, int skip, int seek, struct Trace* t);
/* Send out the beam of thing i. */
void cast_light(int i);
void cast_bus(int i);
void cast_still(int i);

#endif
