#ifndef FIREDAMP_SCREENS_H
#define FIREDAMP_SCREENS_H

/* Everything that takes the keys away from Wick: the title, menus, the map and
 * the story told in pictures. */

#define SCREEN_PLAY 0                /* none of them */
#define SCREEN_TITLE 1
#define SCREEN_TALE 2
#define SCREEN_MAP 3
#define SCREEN_PAUSE 4
#define SCREEN_LAMP 5                /* resting: what embers can buy */
#define SCREEN_TAGS 6                /* the Stokers' tags */
#define SCREEN_OPTIONS 7
#define SCREEN_KEYS 8
#define SCREEN_TRAVEL 9
#define SCREEN_SHAFT 10              /* which of the deep shafts */
#define SCREEN_LANDING 11            /* three things hang there */
#define SCREEN_LEDGER 12             /* what became of a run */
#define SCREEN_NOTES 13              /* what was found out in the crucible */
#define SCREEN_RIVALS 14             /* the great ones, to be fought again, and how that went */
#define SCREEN_KIT 15                /* what Wick's fire can do by now */
#define SCREEN_WAGERS 16             /* what the shift has bet on the deep shaft */
#define SCREEN_SAID 17               /* what Marl has said and the hints have told lately */

void screens_init(void);

/* A screen appears; one picture of it. Returns the screen that comes next. */
void screen_open(int screen);
int screen_frame(int screen, int ticks);

/* A story: 0 the prologue, 1..6 when that hearth burns, 7 the end. */
void tale_begin(int which);

#endif
