#ifndef FIREDAMP_STRATUM7_LAST_H
#define FIREDAMP_STRATUM7_LAST_H
#include "stratum7.h"

/* The last hall, and who lives there: what the files of the last fight share. All
 * of it runs in the main process.
 *
 * It begins as a duel with Wick's own reflection. Then it remembers other shapes,
 * one after the other, and gets none of them right. Then it gives up: a cold
 * heart in a crust of eight plates, which drinks the light of the hall. When all
 * plates are gone it is not to be fought any more, but warmed, and then it is
 * day. */

/* ---- The hall, stratum7_hall.c ---- */

#define LAST_NONE 0                  /* nobody is there */
#define LAST_MIRROR 1                /* the reflection stays behind, and comes out */
#define LAST_DUEL 2
#define LAST_SHAPES 3
#define LAST_HEART 4
#define LAST_BARE 5                  /* no crust is left: it wants to be warmed */
#define LAST_DAWN 6
#define LAST_DAY 7                   /* for good */

/* How far the fight has got, and how large the hall is. */
struct Last {
  int stage;                         /* LAST_ */
  int time;                          /* ticks since it began */
  int x0;                            /* cells: from wall to wall; x1 0 if there is no such hall */
  int x1;
  int top;                           /* its ceiling */
  int floor;                         /* its black glass */
  int middle;                        /* below the shaft */
};
extern struct Last last;

void last_go(int stage);

/* What it cries with when it comes, and lower each time that it takes another shape for
 * good; three seconds and a half as it is. */
#define ITS_CRY (SFX_CRY + 6)

void hall_begin(void);
int hall_thing(struct Thing* t, int number);
void bright_hall_enter(void);
void hall_rest(void);
void bright_hall_tick(void);
void bright_hall_draw(void);

/* Is he in there? */
int hall_in(void);

/* Eight cold lamps hang in it. So many of them have been drunk; where one hangs,
 * 1/256 cells. */
#define HALL_LAMPS 8
void hall_drunk(int lamps);
void hall_lamp(int n, int* x, int* y);

/* A cold wave runs along the floor from x on, 1/256 cells, way -1 or 1, for so
 * many cells, and hurts who stands in its way. */
void hall_wave(int x, int way, int cells, int points);

/* The black glass trembles in rings around x, as if it were water. */
void hall_ring(int x, int strong);

/* The whole hall jumps, and who hangs on a wall without holding on falls off. Something has
 * to be heard half a second before. */
void hall_jumps(int strength);

/* What a light of a hue above x leaves on the glass. strong: 0 .. 256. */
void hall_shine(int x, int hue, int strong);

/* What somebody at y shows in the glass is as far below it. */
int hall_below(int y);

/* ---- The duel, stratum7_duel.c ---- */

/* Whoever has come out of the mirror. */
extern struct Hero other;

void duel_begin(struct Beast* b);
void duel_think(struct Beast* b);
void duel_draw(struct Beast* b);
/* What of a blow gets through. */
int duel_struck(struct Beast* b, int points, int hue);

/* ---- Liquid darkness, stratum7_drops.c ---- */

/* A body of drops that flow to where the shape it wants to be needs them. */
#define DROPS 56
struct Drop {
  int x;                             /* 1/256 cells */
  int y;
  int r;
  int vx;
  int vy;
  int to_x;
  int to_y;
  int to_r;
};
extern struct Drop drops[DROPS];

/* They all begin at a place, or along somebody's body. */
void drops_from(struct Hero* h);

/* One tick on their way; (vx, vy) is how fast the whole shape moves, so that they
 * do not lag behind it; stiff: 1 slowly, 2 as usual, 3 at once. */
void drops_flow(int vx, int vy, int stiff);
void drops_draw(int flash);

/* Two of them hang together by a strand in the next picture. */
void drops_tie(int a, int b);
/* The colour of their edge, one of SKIN_FIRE. As long as it is the cold one that they begin with it takes on that of Wick's
 * fire when he comes close. */
#define COLD_EDGE SKIN_FIRE(HUE_DAMP, 1)
extern int drops_edge;

/* Is a circle in one of them? */
int drops_touch(int x, int y, int r);

/* Begin to draw something made of the dark: no lamp makes it bright. */
void drops_open(void);

/* Drops that fly off where it is hit. */
void drops_bleed(int x, int y, int count, int speed);

/* Fire of a hue has hit the body: for a moment its edge shines in that colour. */
void drops_glow(int hue);

/* ---- The shapes it remembers, stratum7_forms.c ---- */

void forms_dress(void);
void forms_begin(struct Beast* b);
/* Returns 0 when it has tried them all. */
int forms_think(struct Beast* b);
void forms_draw(struct Beast* b);
int forms_struck(struct Beast* b, int points, int hue, int x, int y);
int forms_touch(int x, int y, int r);

/* ---- Its heart, stratum7_heart.c ---- */

void heart_dress(void);
void heart_begin(struct Beast* b);
void heart_think(struct Beast* b);
void heart_draw(struct Beast* b);
int heart_struck(struct Beast* b, int points, int hue, int x, int y);
int heart_touch(struct Beast* b, int x, int y, int r);

/* The hue that burns the plate it holds against him, as its eye shows; or -1. */
int heart_front(void);

/* ---- The day, stratum7_dawn.c ---- */

void dawn_dress(void);
void dawn_begin(int x, int y);       /* the light comes down to this place, 1/256 cells */
void dawn_tick(void);
void dawn_draw(void);
void dawn_stays(void);               /* it was day already when he came in */
int dawn_bright(void);               /* has the sun begun to come out? */

/* How dark it is outside: 0 as it was, 256 black. */
void dawn_far(int dark);

#endif
