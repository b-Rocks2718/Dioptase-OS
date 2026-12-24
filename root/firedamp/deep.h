#ifndef FIREDAMP_DEEP_H
#define FIREDAMP_DEEP_H
#include "wager.h"

/* The deep shaft: floor below floor of halls that nobody has drawn, for as long
 * as the fire lasts. A run begins with nothing but plain fire and the dash. The
 * air is thin down there: the flame dwindles all the time, and only what burns,
 * foes among it, keeps it going. On every landing, and at one place of every
 * floor, hang three tags, of which one can be taken: a salt, a special, a gift,
 * what a Stoker could do; farther down some have a price. From a landing two ways lead
 * on, and it is known what is wrong with either and what it is good for. Every fifth
 * floor is the hall of a boss that was beaten in the story: of two of them one can be
 * chosen, and the harder one pays with a second tag.
 *
 * While a run is on, `saved` holds what this run has found, and the story's is
 * put aside. Each floor borrows the look, the creatures and the number
 * (play.stratum) of one of the strata Wick has seen. */

extern int deep_floor;               /* from 1 on; 0 while no run is on */
extern int deep_boss;                /* this one belongs to a boss */
extern int deep_mood;                /* what is special about it */
#define MOOD_PLAIN 0
#define MOOD_FLOOD 1
#define MOOD_DARK 2
#define MOOD_GAS 3
#define MOOD_POWDER 4
#define MOOD_CROWD 5
#define MOOD_QUIET 6
#define MOOD_COLD 7
#define MOOD_CLIMB 8                 /* the lift is above, not below */
#define MOOD_RISING 9                /* that too, and water rises from the bottom */
#define MOOD_FALLING 10              /* pieces of the roof come down */
#define MOODS 11

/* A way down from a landing: what can be said up there of the floor that it leads to. */
struct DeepWay {
  int stratum;                       /* what it looks like */
  int mood;                          /* MOOD_ */
  int promise;                       /* what one hall more of it is for than of others: DEEP_SPRING, DEEP_HOARD or DEEP_TAG;
                                        DEEP_TWICE; or DEEP_NOTHING */
  int boss;                          /* a great one waits there: that of the stratum */
  int halls;                         /* the number from which they are made */
};
#define WAYS 2
extern struct DeepWay ways[2];

/* How much harder a floor is for what is special about it, 0 to 3. */
int deep_danger(int mood);

/* Light in the open, as much of it as there is on this floor: little where no lamp was ever lit. */
int deep_dims(int light);

/* A blow of so many points as it is felt on a run: less if a great one of a lower stratum deals it, which was made for a
 * larger flame, and more for somebody whose flame has turned to glass (PRICE_GLASS). */
int deep_blow(int points);

/* Room for what it needs; -1 if there is none. */
int deep_init(void);

/* A shaft has a name of two words, 64 of each: always the same halls. */
#define SHAFTS 4096
char* deep_name(int shaft);
int deep_any(void);                  /* some shaft */

/* A new run, and one that was left. deep_waits is the floor where one waits, 0 if
 * none does; it is given up when a new one begins. After both, deep_stratum is where to go.
 * Whoever has been far down may leave out the first floors, `above` of them: up to the great one on the last of those, for
 * which deep_above gives the choice after this one, and 0 after the last. He begins on the landing below it, and there one
 * rack after the other comes down to him. */
void deep_begin(int shaft, int above);
int deep_above(int above);
int deep_racks(int above);           /* how many racks that are */
int deep_waits(void);
int deep_resume(void);
int deep_stratum(void);

/* Leave the run on the landing where Wick is: it goes on from there another day. The landing does this when he gets there
 * already, for whoever just switches the machine off, and once more when he says that he stops. */
void deep_leave(void);

/* The run is over, or put aside until it is taken up again: `saved` is the
 * story's again. */
void deep_end(int over);

/* How it went, for the last page. */
struct Descent {
  int shaft;
  int floor;
  int picks;                         /* landings and places with something to take that he has been to */
  int others;                        /* times other ones were paid for */
  int bosses;
  int extras;                        /* offers that were paid for, beside the one of each landing */
  int waits;                         /* it was left on the landing below the floor, not on the floor */
  int home;                          /* he went up again, with all his embers */
  int before;                        /* what the floor above this one looked like: a stratum */
  int offered[8];                    /* how often a way to each stratum was to be had */
  int bouts[8];                      /* how often he has met the great one of each */
  int free;                          /* tags, after the first, that cost nothing on the landing below this floor */
  int prices;                        /* a bit for each PRICE_ that he pays */
  int above;                         /* floors that he has left out, and */
  int racks;                         /* how many racks, with the one that hangs there, are still to come for those */
  struct DeepWay here;               /* the way that he took to this floor */
  int won;                           /* the wagers that this run has won (wager.h), a bit each, */
  int counts[COUNTS];                /* and what is counted for them */
};
extern struct Descent descent;

/* ---- For game.c ---- */

/* Fill in land for this floor (not for a boss's: that is on the map of its
 * stratum); then, when the world is built, what else is special about it. */
void deep_map(void);
/* On the map of a stratum of which only the great one is fought, wall up the way from the rest of it to the hall: before the
 * world is built. */
void deep_bricks(void);
void deep_enter(void);
void deep_tick(void);
void deep_draw(void);
void deep_draw_front(void);          /* what is in front of Wick */

/* The things that only stand here: cage, lift, offer, spring. As in struct
 * Stratum of strata.h, and what key E does; see thing_offer. */
int deep_thing(struct Thing* t, int number);
char* deep_can(int* x, int* y);
int deep_use(void);

/* The name of a creature of that stratum which needs no more than a place to be
 * put, or NULL. */
char* deep_dweller(int stratum, int pick);

/* A creature of the map has come out. */
struct Beast;
void deep_came(struct Beast* b);

/* ---- Landings (screens.c) ---- */

/* Is it time to choose something: 1 on the way down, 2 at a place of this floor? */
#define LANDING_LIFT 1
#define LANDING_PLACE 2
extern int deep_landing;
/* After a great one the landing opens by itself. Not before so many ticks from now: something is still going on. */
void deep_stay(int ticks);

/* Some of what hangs there has a price, which is paid for as long as the run lasts. */
#define PRICE_THIRST 0               /* the air takes twice as much of his flame, */
#define PRICE_GLASS 1                /* every blow half as much again, */
#define PRICE_DEBT 2                 /* and no landing has more than two tags for him */
#define PRICES 3

/* The three things that hang there. */
#define OFFERS 3
struct Offer {
  char* name;
  char* text;
  char* price;                       /* what else comes of it, or NULL */
  char* icon;                        /* of data/ui */
  int code;                          /* -1: an empty hook */
  int harm;                          /* what a spit would do with it, */
  int most;                          /* and how much flame there would be room for (game_most); 0: the same as now */
  int cost;                          /* points of flame that it takes each time, or 0 */
};
extern struct Offer offers[OFFERS];
void deep_offer(int others);         /* find them; others: not those that hang there now */
int deep_price(void);                /* what it costs, embers, to be shown others, */
int deep_price_more(void);           /* and to take another one after the first */
void deep_take(int i);               /* take one of them */
int deep_next_rack(void);            /* he has taken something: the next rack comes down if there is one more, which it tells */
void deep_bought(void);              /* he has taken one more than the first: what it costs next time */
int deep_ways(void);                 /* find the ways down, and tell how many there are: two, or one if there is no choice */
char* deep_way(int i);               /* one of them in a line of words, valid until the next one is asked for */
char* deep_way_tells(int i);         /* what is known of the floor it leads to, */
char* deep_way_pays(int i);          /* and what there is more of than on others */
void deep_go(int way);               /* leave the landing: that way, or back to the place where these hung */
/* What he has got together on this run, or in the story, and what can be seen on him: the code (deep_describe) that comes
 * after this one, -1 for the first; -1 if there is no other. The salt that burns is not among them. */
int deep_carried(int code);

/* The state of the story, whether a run is on or not. */
struct Saved;
struct Saved* deep_story(void);

/* What the shift gives him to take along (wager.h), as codes of offers. What an offer with a code is: in `o`. The
 * next code of a kind after this one that the story has given him and that is not `other`, or -1. */
#define TAKES 5
void deep_describe(struct Offer* o, int code);
int deep_next(int kind, int code, int other);

/* The shift pays for a wager: the story gets the embers at once, and nothing can take it back once that is written
 * down, which is left to the caller (save_write_of). */
void deep_paid(int wager, int embers);

/* ---- On the map (screens.c) ---- */

/* The icon that stands for a thing of this floor that can still be used, and whether it is known from the landing
 * above; or NULL. */
char* deep_icon(int thing, int* known);

/* What the draught can be made to lead to on a floor (draught_aim), for a line of words: a thing, or -1 for the lift. */
char* deep_aim_name(int thing);

/* ---- For deep_halls.c ---- */

/* What a stratum is made of. */
struct DeepStyle {
  char* seams;                       /* the grounds that run through its rock; the first is what burns there, or is mined */
  int built;                         /* the walls of its rooms, */
  int inner;                         /* what is behind them, */
  int floor;                         /* and what lies across them: '=' or '-' */
  int pool;                          /* what stands in the hollows of its halls, */
  int pools;                         /* and in how many of 100 there is such a hollow */
  int gas;                           /* 0 for none */
  int thin;                          /* what sticks out of its walls */
  char* decors;                      /* which of its stamps decor-a, decor-b, ... hang there: none that looks as if it were of use, */
  int niche;                         /* but for this one, in which a small fire may burn; 0 for none */
};

/* What a hall is for. */
#define DEEP_NOTHING 0
#define DEEP_ENTRANCE 1
#define DEEP_LIFT 2
#define DEEP_TAG 3
#define DEEP_SPRING 4
#define DEEP_BRAWL 5
#define DEEP_HOARD 6
#define DEEP_NEST 7
#define DEEP_TWICE 8                 /* no hall, but what the harder way to a great one is good for: on the landing after it a
                                        second tag costs nothing */

/* Room for making floors; -1 if there is none. */
int deep_halls_init(void);

/* Make a floor. */
void deep_halls(struct DeepStyle* style, unsigned seed);

/* How many halls it has, and the number of the one that a place (characters of the map) is in, or -1. The thing that
 * was promised of it, by its number on the map, or -1. */
int deep_hall_count(void);
int deep_hall_at(int col, int row);
void deep_hall_middle(int hall, int* x, int* y);           /* cells */
int deep_promised(void);

/* Whether Wick can get from the cage to the lift easily, and somehow to what was promised and to every rack of tags and
 * warm spring on the map: every floor is made anew until he can. Only embers may lie where he has to dig. */
int deep_whole(void);

/* Where a creature wants to be put: on the ground, below a ceiling (it hangs or
 * flies), or in a pool. */
#define DWELLS_LOW 0
#define DWELLS_HIGH 1
#define DWELLS_WET 2

/* Whether there is anybody in this stratum for such a place. */
int deep_dwells(int where);

/* Put a creature of this stratum on the map, in a place of that sort; `pick` says
 * which. Returns how dangerous it is. And one of them as a nest, or as a part of a
 * wave. */
int deep_creature(int col, int row, int where, int pick);
void deep_nest(int col, int row, int pick);
void deep_wave(int col, int row, int wave, int pick);

#endif
