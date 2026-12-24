#ifndef FIREDAMP_WAGER_H
#define FIREDAMP_WAGER_H

/* The shift's wagers: what each of the Stokers has bet that no fire can do in the deep shaft (deep.h). One that was
 * won stays won, in saved.wagers, and pays embers for the story at once. For every fourth the shift gives something
 * to take along from the start of every run after that. A wager has the number of the tag of the one who offers it
 * (TALLY_ of game.h). */
#define WAGERS 24
#define WAGER_EVERY 4                /* so many of them for each thing to take along */
#define WAGER_PAYS 40                /* embers for each */

/* What a run counts for them, in descent.counts (deep.h). */
#define COUNT_FLOODS 0               /* floors with high water that he got through, */
#define COUNT_DARKS 1                /* without a lamp, */
#define COUNT_CLIMBS 2               /* with the lift above, */
#define COUNT_ROOFS 3                /* and with a bad roof */
#define COUNT_REVIVALS 4             /* times an ember became a flame again, */
#define COUNT_LIFTED 5               /* those at the lamp of a lift */
#define COUNT_CLEAN 6                /* great ones that did not land a blow */
#define COUNT_SPRINGS 7              /* warm springs, the most on one floor */
#define COUNT_HOOKS 8                /* tags taken, the most on one landing */
#define COUNT_QUICK 9                /* floors that took him less than QUICK_TICKS, */
#define COUNT_GENTLE 10              /* on which nobody has died, */
#define COUNT_SWEPT 11               /* where all that lay about was taken, */
#define COUNT_PACED 12               /* and of which he has been in every hall */
#define COUNT_BREATH 13              /* foes that died one right after the other, the most */
#define COUNT_HANGING 14             /* foes that died while he hung from a ceiling */
#define COUNTS 15

/* ---- For deep.c ---- */

void wager_enter(void);              /* on a floor that has just been made */
void wager_tick(void);               /* every tick: counts what he does, and pays and says what is won */
void wager_leaves(void);             /* he has got to the lift, or the great one is dead: the floor is behind him */
void wager_told(void);               /* he has read what there was to read about them, or it was another run's */
void wager_spring(void);             /* a warm spring was used */
void wager_beat(void);               /* a great one is beaten */
int wager_takes(int place);          /* what the shift gives him to take along: the code of an offer, or 0 */

/* ---- For the landings and pages (screens.c) ---- */

void wager_hooks(int taken);         /* so many tags were taken from one landing */
void wager_home(void);               /* he goes home from there */
/* What was won just now, and what it brings, in a line of words, or NULL: `turn` 0, 1, ... goes through all there is to
 * tell, again and again. */
char* wager_news(int turn);
/* Once a picture on a page that shows that news (a landing, the ledger): what was won and has not been heard yet is
 * heard now, and the embers that are counted out for it go on clinking. In play, wager_tick does this as it tells. */
void wager_heard(int ticks);

int wager_paid(void);                /* how many of them have been won */
char* wager_text(int i);             /* what it asks for, in a few words, */
int wager_goal(int i);               /* and how many or how much of that */
int wager_now(int i);                /* how far this run is with it, or -1 if it cannot win it any more */
int wager_nearest(void);             /* one that this run has something for already, but not all; or -1 */

/* One of them can be picked out, to be told on every landing and on the map how it stands with that. The one that is picked
 * out and has not been won yet, or -1; pick another one out, or the same one to put it back. What is to be told on the map
 * of a floor, in a line of words, or NULL; and whether a hall is still missing for it (deep.h). */
int wager_picked(void);
void wager_pick(int i);
char* wager_stands(void);
int wager_owes(int hall);
char* wager_names(int bits);         /* whose they are, in a line of words */

/* The things to take along: the next one for a place, and whether it is open. The last place is for how Wick looks: its
 * first bit in saved.along says that he does not want to be of gold, and what is above that is the number of the wager that
 * is picked out, plus one. All this is about the story (deep_story), so it can be changed during a run for the next one. */
#define TAKE_GOLD 5
int wager_open(int place);
char* wager_gives(int place);        /* what it is for: "a salt" */
void wager_change(int place);        /* to the next thing he has that fits there; whoever calls this writes it down */
char* wager_kit(char* before);       /* all of them behind some words, as "With you: Copper, Jet.", or NULL without any */

/* Whether he is of gold, as only somebody can be who has won them all. */
int wager_gold(void);

#endif
