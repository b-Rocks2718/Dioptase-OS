#ifndef GP_PAGE_H
#define GP_PAGE_H
#include "gp.h"

/* The pages of the Grand Prix (gp_page.c), what is remembered of it (gp_save.c) and the pale cars of the best runs
 * (gp_ghost.c). While a page is open the race behind it stands still, or runs out when it is over. */

#define PRIX_NONE 0
#define PRIX_HOME 1                  /* what to drive: cups, one race, against the clock, the last lamp */
#define PRIX_CAR 2
#define PRIX_CLASS 3
#define PRIX_PAUSE 4
#define PRIX_RESULT 5                /* who has come in how */
#define PRIX_TABLE 6                 /* and what that makes in the cup */
#define PRIX_TROPHY 7                /* at its end */

/* From the title. */
void prix_open(void);
/* For trying out: the race of a cup on this track, as whoever chooses it on the pages gets it, but nobody plays. */
void prix_watch(int track);
int prix_page(void);
extern char g_tours[2][5];            /* the tracks of the two tours of the last lamp */
/* A beat with a page open, and one of a race: which may open a page. */
void prix_beat(struct Input* in);
void prix_race(struct Input* in);
void prix_draw(struct Frame* f);
/* The car that stands behind the page: a number of g_drivers, or -1: the one that belongs there. */
int prix_shows(void);
/* How far below the car the eye looks, cm, so that a panel at the foot of the page does not hide it. */
int prix_aims(void);

/* ---- What is remembered ---- */

#define CUPS 4
/* The file of the Grand Prix, word for word. */
struct PrixSave {
  int magic;
  int version;
  int trophy[12];                    /* CLASSES * CUPS: the best place in it, 0: not driven to the end yet */
  int total[TRACKS];                 /* against the clock: the best run, beats, 0 none, */
  int lap[TRACKS];                   /* and the best single lap, in whatever race */
  int out[4];                        /* the last lamp: the best place on each way */
  int car;                           /* what was chosen last: one of g_drivers, */
  int class;
  int cup;
  int races;                         /* driven to the end */
  int spare[16];
  unsigned sum;
};
extern struct PrixSave g_prix_save;
void prix_save_read(void);
void prix_save_write(void);
/* Whether a car of g_drivers may be chosen. */
int prix_has(int who);

/* ---- Pale cars ---- */

/* A run against the clock begins: whose cars go along, if there are any. */
void ghosts_open(void);
void ghosts_beat(void);
/* It is over: ours is kept if it was the best. */
void ghosts_done(int beats, int best);
void ghosts_draw(struct Frame* f);
#endif
