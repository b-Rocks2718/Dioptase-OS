#ifndef PAGES_H
#define PAGES_H
#include "menu.h"
#include "race.h"

/* What the pages know (menu.c decides, pages.c draws). */

#define ROWS_MOST 9
#define SETS 5
#define SET_MUSIC 0
#define SET_SOUNDS 1
#define SET_SKILL 2
#define SET_SHAKE 3
#define SET_INVERT 4

/* One for all pages: what is chosen, and what the last flight has left for its page. */
struct Pages {
  int page;
  int at;                            /* the row that is chosen */
  int beats;                         /* since the page was opened */
  int moved;                         /* since the choice has last changed */
  int refused;                       /* beats left of shaking the head: a locked thing was chosen */
  int front;                         /* 0..5: the one that the page of the war shows */
  int chosen;                        /* its mission, 1..24 */
  int cup;                           /* the one that the page of the races shows, */
  int race;                          /* cup * 4 + course, */
  int speed;                         /* class, 0..2, */
  int trial;                         /* alone against the clock */
  int whole;                         /* 1: all four races of the cup, one after the other */
  int raced;                         /* how many of them have been flown */
  int shown;                         /* the race that the table is about */
  struct RaceResult result;          /* of the last race */
  int standing[RACE_PLANES];         /* points of the cup, by plane */
  int day_after;                     /* the page of the long day shows a battle that is over */
  int plane;                         /* the hangar's: may be one that is still locked */
  int settings[SETS];
  int mends;                         /* MEND_*: what the row about the land says */
  int shutter;                       /* 0 the land is seen .. SHUTTER_BEATS it is covered, while the eye goes elsewhere */
  /* What the last mission has brought: it is put away when the page of the war opens. */
  int fresh;
  int looks;                         /* ARM_*: a weapon we do not have, shown in the chosen row; NONE: the one on board */
  int open_before;                   /* bits: the missions that could be flown before this one was */
  int best_before;                   /* the most points in this mission before it was flown now, 0: it had not been won */
};
#define SHUTTER_BEATS 7
#define MEDAL_AT 112                 /* beats after which the medal lands on the page with the points */
#define MEND_NO 0
#define MEND_ASKS 1
#define MEND_DONE 2
extern struct Pages pg;

/* Its words, in the order of their numbers in menu.c; returns how many. */
int page_rows(char** w);
/* What opens a mission: `want` won ones from `from` to `to`, and `must` among them (0: any). The front before opens the first
 * three of a front, two of these its boss, so that in every front one may be left out. mission_gate returns how many of the
 * wanted ones are won, at most `want`; without a gate `want` is 0. */
struct Gate {
  int from;
  int to;
  int want;
  int must;
};
int mission_gate(int m, struct Gate* g);
int mission_open(int m);
int mission_next_one(int m);         /* another one to fly after m: open, not won; NONE */
/* Whether a weapon may be taken along: 0 no, 1 ours, 2 lent. */
int weapon_open(int arm);
/* 1: the weapon in this place is the one that the mission cannot do without. */
int weapon_needed(int slot);
#endif
