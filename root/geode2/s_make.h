#ifndef S_MAKE_H
#define S_MAKE_H

/* What can be made of what (s_make.c). */
struct Recipe {
  short makes;
  short count;
  short at;                          /* the station that has to be near: a block, or HANDS */
  short tab;                         /* where it stands in the list */
  short part[10];                    /* item, how many; item, how many ... 0 */
};
#define PARTS 5
#define HANDS 0
#define TAB_NOW 0                    /* no recipe says so: what can be made as one stands there */
#define TAB_TOOLS 1
#define TAB_WEAR 2
#define TAB_FOOD 3
#define TAB_HOME 4                   /* stations, light, furniture, and what other things are made of */
#define TAB_BLOCKS 5
#define TAB_MACHINES 6
#define TABS 7

/* One of several things that do equally well stands for them in a recipe. */
#define ANY_PLANKS 400
#define ANY_LOG 401
#define ANY_STONE 402
#define ANY_CLOTH 403
#define ANY_SHARD 404
#define ANY_STRING 405
#define ANY_LEAVES 406
#define ANY_FUEL 407
#define ANY_STRAW 408
#define ANY_ROAST 409
#define ANY_CAP 410
#define ANY_ICE 411
#define ANYS 12
#define ANY_MOST 16
struct Any {
  short code;
  short item[ANY_MOST];              /* 0 after the last */
};
extern struct Any anys[ANYS];

struct Recipe* recipe_at(int i);
extern int recipe_count;

/* Has one ever held a part of it, or the thing itself? Only then it is shown. */
int make_known(struct Recipe* r);
/* Is its station near? (Looked up a few times a second.) */
int make_near(int station);
/* How often it can be made with what is in the pack, station or not. */
int make_times(struct Recipe* r);
/* Make it once: 0 if something is missing or there is no room. */
int make_it(struct Recipe* r);
/* The pack has changed, or may have: count anew. What is said below holds until the next time. */
void make_count(void);
/* Of what is asked for in a part: how many one has, and which of several things to show. */
int make_have(int part);
int make_shown(int part);

#endif
