#ifndef GP_H
#define GP_H
#include "game.h"

/* GRAND PRIX: twelve cars, short closed tracks, three laps. It is a game of its own beside the night: it has files of
 * its own for its roads (data/gp_NAME.road) and for what is remembered, and while it runs nothing of the night does
 * (game.c asks gp_runs first). What both share is how a car drives (car.c), the eye, the renderer, the sounds.
 *
 *   gp_track.c   a track: the lap as a row of steps of four metres, the line one drives, short cuts, what lies on it
 *   gp.c         a race: the start, twelve cars, how they touch, places, falls, the finish
 *   gp_driver.c  the eleven others: who they are and how they drive
 *   gp_item.c    bulbs, cassettes and what is in them
 *   gp_draw.c    the cars, what they do and what lies on the road
 *   gp_hud.c     what lies over the picture during a race
 *   gp_moves.c   what moves on single tracks, each of them in a file gp_NAME.c, and gp_zone.c, what is drawn only at times
 *   gp_page.c    the pages, with gp_save.c and gp_ghost.c: what is remembered (gp_page.h)
 *
 * Distances along the lap are 16.16 metres from the line in the direction of the race; `side` is 16.16 metres to the
 * right of the road's middle as the race looks, whichever way the road itself has been laid out. */

/* ---- The track (gp_track.c) ---- */

/* A track as the pages and the start of a race need it. */
struct Track {
  char* file;                        /* data/FILE.road */
  char* name;                        /* as it stands on the page */
  short laps;
  short hour;                        /* HOUR_* */
  short music;                       /* MUSIC_* */
  short region;                      /* whose look the hour takes, REGION_* */
  char* mover;                       /* what is in the way there and moves */
  short ease;                        /* so many 256ths the others are slower here, where nothing but bends makes it hard to follow them */
};
#define TRACKS 17                    /* four cups of four; the last is the one for trying things out */
extern struct Track g_tracks[TRACKS];

#define STEP_M 4                     /* metres: as far apart as the samples of the roads */
#define STEPS_MAX 2048
/* Four metres of the lap. */
struct Step {
  int sample;                        /* its number among the region's */
  short edge;
  short back;                        /* the race runs against the road here */
  short bend;                        /* 1/16384 per metre, positive to the right as the race looks */
  short left;                        /* how far one can drive to either side, centimetres */
  short right;
  short line;                        /* where a good driver is, centimetres right of the middle */
  unsigned char ground;
  unsigned char fall;                /* there is nothing under one, or an edge without a rail beside one */
};

#define CUTS_MAX 4
/* A short cut. */
struct Cut {
  int edge;                          /* the first road of it */
  int from;                          /* where it leaves the lap, 16.16 m from the line, */
  int to;                            /* and where it comes back */
  int side;                          /* where one has to be on the road to get into it, 16.16 m */
  int often;                         /* how many of a hundred drivers take it; tracks open and shut a cut with this */
  int push;                          /* they need a push in hand for it, or a full bar */
};

/* The lap of the track that is open, as far as it is not in the single steps: its length, its short cuts, its plan. */
struct Lap {
  int ready;                         /* a track is open */
  int track;
  int steps;                         /* how many, */
  int length;                        /* and how long that is, 16.16 m */
  int line;                          /* where the line is from the first step, 16.16 m */
  int cuts;
  struct Cut cut[CUTS_MAX];
  int map_step;                      /* the plan in the corner: a point for so many steps, */
  int map_x;                         /* the place in its middle, units, */
  int map_y;
  int map_scale;                     /* and how many units one point of the picture stands for */
};
extern struct Lap g_lap;
extern struct Step g_steps[STEPS_MAX];

/* Open a track by its number. 0, or -1: there is no such file, or no lap in it. */
int track_open(int track);
/* A place in the lap brought to 0 .. its length. */
int lap_wrap(int at);
/* The step at a place of the lap. */
struct Step* lap_step(int at);
/* The place on a road that lies `at` along the lap and `side` to the right. */
void lap_spot(struct Spot* s, int at, int side);
/* How far a place on a road is along the lap, or -1 if it is on no road of this track. *branch: 0 on the lap itself, else the
 * number of the short cut. */
int lap_of(struct Spot* s, int* branch);
/* Whether the race runs against the road at a place, and how far right of the middle it is as the race looks. */
int lap_back(struct Spot* s);
int lap_side(struct Spot* s);
/* So that somebody at this side of the road near the end of a leg does not get into a short cut by mistake. */
int lap_keep(int at, int side);
/* A place of the world (16.16 m) on the plan, in points from its middle. */
void lap_plan(int wx, int wy, int* x, int* y);
#define PLAN_W 46
#define PLAN_H 36

/* ---- A race (gp.c) ---- */

#define RACERS 12
#define BULBS_MOST 10
#define CLASSES 3                    /* evening, night, midnight */

/* Somebody in the race. Beats count down unless it says something else. */
struct Racer {
  struct Car* car;                   /* ours is me.car */
  int no;                            /* its number among g_racers, 0: we */
  int who;                           /* which of g_drivers */
  int at;                            /* along the lap, */
  int side;
  int branch;                        /* and on which road (lap_of) */
  int gone;                          /* since the line at the start, units of 1/256 m: what the places are made from */
  int laps;                          /* finished */
  int place;                         /* 1 .. */
  int done;                          /* the beat in which it has finished, 0: it still races */
  int lap_began;                     /* beat */
  int lap_best;                      /* beats, 0 none yet */
  /* What it has: */
  int bulbs;
  int item;                          /* ITEM_* in hand */
  int many;                          /* how many of it are left */
  int spare;                         /* the one behind it */
  int rattles;                       /* beats until the cassette plays */
  int drags;                         /* it holds the thing behind the car: beats, or 1 as long as we hold the key */
  int horn;                          /* beats left of the ring round whoever blows it */
  int patience;                      /* beats for which it has waited for a good moment */
  /* What happens to it: */
  int push;                          /* speed of a push that is held, 16.16 m a beat, */
  int push_beats;                    /* for so long */
  int hit;                           /* beats left of turning round and round after a blow, */
  int hit_whole;                     /* of so many */
  int safe;                          /* beats left in which nothing can happen to it */
  int light;                         /* beats left of being light */
  int bus;                           /* beats left at the wheel of the bus */
  int dark;                          /* beats left without lamps */
  int towed;                         /* beats left on the rope, */
  int tows;                          /* and who pulls, NONE */
  int fetched;                       /* beats left on the hook of the breakdown lorry */
  int hop;                           /* beats left of a hop */
  int trick;                         /* 0, or -1, 1, 2: rolls to a side, spins; until it lands */
  int trick_beats;
  int wants;                         /* beats for which a wish for a trick holds */
  int draught;                       /* 0 .. 90: in somebody's slipstream */
  int pad;                           /* beats since the last pad */
  /* How it is driven (gp_driver.c): */
  int cut;                           /* the short cut it has decided for, one-based; 0 none, */
  int asked;                         /* and the one about which it has decided already */
  int lane;                          /* 16.16 m beside the line, going over slowly */
  int slips;                         /* beats left of a mistake */
  int nerve;                         /* beats until it may make the next one */
  int waits;                         /* beats until it plays its cassette */
  int wish;                          /* something is worth going for, or round, */
  int wish_side;                     /* and where that is */
  int turns;                         /* beats for which a bend has asked for less than a drift */
  int quick;                         /* its share of the cruising speed now, in 256 */
  int form;                          /* 0 .. 10: how many of the others are in better form today */
  unsigned dice;
};
extern struct Racer g_racers[RACERS];
/* Racers by place, the first first. */
extern struct Racer* g_order[RACERS];

#define GP_OFF 0
#define GP_GRID 1                    /* they stand, the eye looks round */
#define GP_COUNT 2                   /* the lamps of the gantry go on */
#define GP_RACE 3
#define GP_OVER 4                    /* we are over the line; the others come in */
/* The race itself: how far it is, what kind of race, and what is to be said over the picture. */
struct Prix {
  int phase;
  int beats;                         /* in this phase */
  int time;                          /* since the start */
  int class;                         /* 0..2 */
  int laps;
  int many;                          /* cars */
  int home;                          /* how many have finished */
  int alone;                         /* against the clock */
  int shown;                         /* nobody plays: our car is driven like the others */
  int tour;                          /* the last lamp: how many laps it has, each on another track; 0: an ordinary race */
  int leg;                           /* which of them, 0 .. */
  int next;                          /* beats of the dark in which the next one is opened, 0 not */
  int place;                         /* ours at the end of a tour */
  int stays[2];                      /* the two who had to stay at its last pump */
  int less;                          /* for measuring, bits: 1 the others are not drawn, 2 nor what lies about,
                                        8 nor anything over the picture */
  int calls;                         /* beats left of a large word over the picture, */
  int call;                          /* CALL_* */
  int passed;                        /* beats since our place has changed, */
  int better;                        /* and whether for the better */
  int landed;                        /* beats left in which it says that a trick of ours has come off */
  int darks;                         /* how often our lamps have been put out in this race */
};
extern struct Prix g_prix;
#define CALL_GO 1
#define CALL_LAST 2                  /* the last lap */
#define CALL_DONE 3
#define CALL_WRONG 4                 /* the wrong way */
#define CALL_LAP 5
#define CALL_OUT 6                   /* two have lost their lamps */

/* Lamps go on at these beats, and out at the last: go. */
#define COUNT_BEATS 60
#define COUNT_LONG 240               /* four times that: a breath, three, two, one */

int gp_runs(void);
/* Begin a race; 0, or -1: no such track. `grid`: our place in the row, 1 ..; `who`: which of g_drivers we are. */
int gp_start(int track, int class, int grid, int alone, int who);
/* After gp_start: a tour over these tracks, a lap each, after which the last two have to stay. */
void gp_tour(char* tracks, int many);
void gp_stop(void);
void gp_beat(struct Input* in);
/* Everything of ours in a picture, and what lies over it. */
void gp_draw(struct Frame* f);
void gp_hud(struct Frame* f);

/* Push somebody: so much faster than its cruising speed, for so many beats, then it fades. */
void gp_push(struct Racer* r, int speed, int beats);
/* A blow: it turns round for so many beats, slower than before, and loses so many bulbs. 0: it is protected. */
int gp_blow(struct Racer* r, int beats, int bulbs);
/* Said for a moment over our car: what has hit us and who it was, or whom we have caught. `by` NULL: something that belongs
 * to the track. Nothing happens if we have no part in it. */
#define BLAME_LONG 80
struct Blame {
  int beats;                         /* that it still stands there */
  int what;                          /* ITEM_*, ITEM_NONE for the track's own things and for a throw */
  int who;                           /* which of g_drivers, NONE: the track, and then it has a */
  char* name;
  int many;                          /* how many we have caught at once */
};
/* What we have let fall last, and when. */
struct Dropped {
  int at;                            /* g_beats */
  int what;                          /* ITEM_* */
  int ahead;
};
extern struct Dropped g_let_go;
extern struct Blame g_blame[2];      /* 0 what has hit us, 1 what we have done */
void gp_blame(struct Racer* hurt, struct Racer* by, int what);
/* What the others may do to us: only so many blows a race, a pause after each, and nobody again before two others have had
 * their turn. Whoever may not aims at somebody else or keeps what he has. `by` NULL: only the pause. */
int gp_may(struct Racer* by);
/* One of them has set out for us or has hit us. */
void gp_took(struct Racer* by, int blow);
/* What the thing of the track is called that moves now; NULL: as in the table of the tracks. */
extern char* g_mover;
/* Something large sweeps over the road: every car that touches a box round a place of the lap gets a blow, or is thrown
 * aside. `at`, `side`: its middle; `half`, `wide`: half its length and its width along and across the road; `low`, `high`:
 * from where to where over it, all 16.16 m; `way`: to which side it throws, -1 left, 1 right, 0 neither. How many it hit. */
int gp_sweep(int at, int side, int half, int wide, int low, int high, int way);
/* Something solid is, or will soon be, in the way at this place: the drivers steer round it or brake before it. It holds
 * for one beat, so whoever moves it says so in every beat; at most twenty of them. It hits nobody by itself. */
void gp_beware(int at, int side, int half, int wide);
#define DANGERS_MAX 20
struct Danger {
  int at;                            /* as in gp_sweep */
  int side;
  int half;
  int wide;
  int branch;                        /* 0 on the lap, else the number of the short cut */
  int runs;                          /* how far it gets along the lap in a beat, */
  int goes;                          /* and to the right */
};
extern struct Danger g_dangers[DANGERS_MAX];
extern int g_danger;                 /* how many there are in this beat */
/* Something as high as `high` that moves by itself, a tram, a container on its hook: whoever touches it now gets a blow and
 * is thrown off it, and the drivers steer round where it will be when they get there. `runs`, `goes`: how far it gets
 * in a beat along the lap and to the right. To be said in every beat. How many it hit. */
int gp_large(int branch, int at, int side, int half, int wide, int high, int runs, int goes);
/* How close somebody sits on our tail, 0 .. 256: from fifteen metres behind us to our bumper, in our lane. */
int gp_tailed(void);
/* How much farther along the race b is than a, 16.16 m, clamped to four hundred metres. */
int gp_ahead(struct Racer* a, struct Racer* b);
/* The cruising speed of the class, 16.16 m a beat, and that share of a speed. */
int gp_quick(int speed);
/* The sound of something that happens at a racer, as loud as it is near. */
void gp_sound(struct Racer* r, int effect, int loud);

/* ---- The others (gp_driver.c) ---- */

/* One of the twelve who can be chosen, or raced against. */
struct Driver {
  char* name;
  short fig;                         /* FIG_* */
  short paint;                       /* 0x0BGR, -1 as made */
  short ink;                         /* the colour of the name */
  short voice;                       /* VEH_* */
  short horn;                        /* SFX_HORN_* */
  short half;                        /* half its length, cm */
  short heavy;                       /* 256: as ours */
  /* How: */
  short quick;                       /* of its cruising speed, in 256: 256 is all of the class */
  short clean;                       /* 0..100: how rarely it makes mistakes */
  short drifts;                      /* 0..100: how much it likes to */
  short lines;                       /* 0..100: how close it keeps to the line */
  short rough;                       /* 0..100: how easily it pushes others aside */
  short keen;                        /* 0..100: goes out of its way for bulbs, pads and cassettes */
  int lamps;                         /* bits of its figure that always burn, */
  int brake;                         /* and when it brakes */
  /* For whoever plays, -3 .. 3: */
  short pace;
  short holds;
  short tough;                       /* how soon it is itself again after a blow, a sixteenth of the time for each */
  short prize;                       /* 1..4: only after this cup has been won */
};
#define DRIVERS 12
extern struct Driver g_drivers[DRIVERS];

/* Who is in good form changes from race to race: a number that says how. Set before driver_open. */
extern int g_form;
void driver_open(struct Racer* r);
/* What somebody who is not us does in a beat. */
void driver_drive(struct Racer* r, struct Drive* d);

/* ---- Bulbs and cassettes (gp_item.c) ---- */

#define ITEM_NONE 0
#define ITEM_NITRO 1
#define ITEM_FLARE 2
#define ITEM_OIL 3
#define ITEM_WORKS 4
#define ITEM_ROPE 5
#define ITEM_HORN 6
#define ITEM_BLACKOUT 7
#define ITEM_LIGHT 8
#define ITEM_BUS 9
#define ITEMS 10

#define LYING_MAX 200
#define LIES_BULB 1
#define LIES_TAPE 2
#define LIES_OIL 3
#define LIES_WORKS 4
#define LIES_PAD 5
#define LIES_FLARE 6
#define LIES_RAMP 7
/* Something on the road, or on its way along it. */
struct Lying {
  int kind;                          /* 0: free */
  int at;                            /* along the lap */
  int side;
  int over;
  int branch;
  int gone;                          /* beats until it is there again; pads and tapes are there always or again */
  int from;                          /* the racer whose it is, NONE */
  int life;                          /* beats left, 0: for ever */
  int v;                             /* a flare's speed, */
  int to;                            /* and whom it follows */
  int half;                          /* half its length and width, 16.16 m */
  int wide;
  int colour;                        /* a bulb's; of a flare: beats for which we have been warned */
  int back;                          /* a flare that was fired backwards: whom it follows comes towards it */
  struct Spot spot;                  /* the same place on its road */
  struct Lie lie;
};
/* So many metres behind us a flare is, when the keys that dodge it are shown. */
#define WARN_NEAR 40
extern struct Lying g_lying[LYING_MAX];
extern int g_lyings;                 /* the first so many are looked at */

void items_open(void);
void items_beat(void);
/* What somebody holds is played; `ahead`: 1 thrown forward instead of dropped, -1 a flare fired backwards. */
void item_play(struct Racer* r, int ahead);
/* Something worth going for, or in the way, within so many metres before a racer: where to be on the road.
 * 0: nothing. */
int item_wish(struct Racer* r, int metres, int* side);
/* How near the flare is that follows a racer, 16.16 m, 0: none within a hundred and twenty metres. */
int flare_near(struct Racer* r);
/* Whether somebody pulls himself up to us by a rope: a leap aside tears it off. */
int rope_on_us(void);
/* One of the others thinks about what he holds. */
void item_think(struct Racer* r);
/* Loses that many bulbs, which roll over the road. */
void bulbs_scatter(struct Racer* r, int many);

/* The car of one of g_drivers in the place of ours, for the pages. */
struct FigureDraw* gp_draw_shown(struct Frame* f, int who);
/* The podium at the end of a cup, before the eye: `best` are the first three of it (g_drivers), `ours` which of these gets
 * the trophy of this cup, 0..2; it comes together within the first two seconds of `beats`. */
void gp_podium(struct Frame* f, int* best, int ours, int cup, int beats);
/* All cars with what happens to them, and all that lies on the road (gp_draw.c). */
void gp_draw_cars(struct Frame* f);
void gp_draw_lying(struct Frame* f);
#endif
