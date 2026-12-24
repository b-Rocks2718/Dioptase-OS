/* The shift's wagers; see wager.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "sound.h"
#include "words.h"
#include "thing.h"
#include "beast.h"
#include "game.h"
#include "save.h"
#include "deep.h"

/* What a wager is about if it is none of the counts. */
#define OF_FLAME 20
#define OF_SALTS 21
#define OF_KILLS 22
#define OF_EMBERS 23
#define OF_FLOOR 24
#define OF_PLAIN 25                  /* the floor, for whoever has not taken any salt, */
#define OF_TIME 26                   /* or has not been under way for longer than SOON */
#define SOON 14400                   /* ticks: four minutes */

/* One of them; its number is that of the Stoker who offers it. */
struct Wager {
  char* text;                        /* at most 38 letters */
  int what;                          /* COUNT_ or OF_ */
  int goal;                          /* it is won with so many of that, */
  int home;                          /* but, for some, only by somebody who gets home with them */
};
static struct Wager wagers[WAGERS] = {
  {"A flame of 200 points.", OF_FLAME, 200, 0},
  {"Every chest of a floor, two at least.", COUNT_SWEPT, 1, 0},
  {"Floor 5 within four minutes.", OF_TIME, 5, 0},
  {"Two warm springs on one floor.", COUNT_SPRINGS, 2, 0},
  {"Floor 16.", OF_FLOOR, 16, 0},
  {"All three tags from one landing.", COUNT_HOOKS, 3, 0},
  {"Five salts beside plain carbon.", OF_SALTS, 5, 0},
  {"Three floors under a bad roof.", COUNT_ROOFS, 3, 0},
  {"Three floors with high water.", COUNT_FLOODS, 3, 0},
  {"Home with 300 embers.", OF_EMBERS, 300, 1},
  {"An ember, relit by the lamp of a lift.", COUNT_LIFTED, 1, 0},
  {"An ember, relit three times.", COUNT_REVIVALS, 3, 0},
  {"Three floors without a lamp.", COUNT_DARKS, 3, 0},
  {"Floor 7 without taking a salt.", OF_PLAIN, 7, 0},
  {"A floor within forty seconds.", COUNT_QUICK, 1, 0},
  {"A floor where no foe dies at all.", COUNT_GENTLE, 1, 0},
  {"Three floors that lead up.", COUNT_CLIMBS, 3, 0},
  {"Five foes, each within a second.", COUNT_BREATH, 5, 0},
  {"A great one, and not one blow taken.", COUNT_CLEAN, 1, 0},
  {"A floor, and every hall of it.", COUNT_PACED, 1, 0},
  {"Home from floor 12 or below.", OF_FLOOR, 12, 1},
  {"Ten foes from the ceiling.", COUNT_HANGING, 10, 0},
  {"Eighty foes on one run.", OF_KILLS, 80, 0},
  {"Floor 25. I never got that far.", OF_FLOOR, 25, 0}
};

/* What is watched on this floor. */
static int kills_before;             /* foes that had died before he came here, */
static int kills_seen;               /* and up to the last tick */
static int was_ember;
static int was_hurt;                 /* wick.hurt in the last tick */
static int blows;                    /* that he has taken here */
static int springs;
static int been;                     /* a bit for each hall that he has been in */
static int breath;                   /* foes in a row, */
static int breath_time;              /* and the ticks for which the row goes on without another one */
static int news;                     /* wagers that were won, and he has not been told yet: a bit each, */
static int opened;                   /* and the places for something to take along that came of them, likewise */
static int unheard;                  /* of the wagers, the ones whose paying has not been heard yet */
static int paying;                   /* ticks of the clinks of what is paid */

#define BREATH_LASTS 60
#define QUICK_TICKS 2400
#define CHECKED_EVERY 16             /* ticks */

/* How many bits of a number are set. */
static int bits_of(int n){
  int count = 0;
  for (int i = 0; i < 32; i++) count += n >> i & 1;
  return count;
}

int wager_paid(void){ return bits_of(saved.wagers); }
char* wager_text(int i){ return wagers[i].text; }
int wager_goal(int i){ return wagers[i].goal; }

int wager_now(int i){
  int what = wagers[i].what;
  if (what < COUNTS) return descent.counts[what];
  if (what == OF_FLAME) return game_most() >> 4;
  if (what == OF_SALTS) return bits_of(saved.salts >> 1);  /* the plain one is none */
  if (what == OF_KILLS) return saved.kills;
  if (what == OF_EMBERS) return saved.embers;
  if ((what == OF_PLAIN && saved.salts >> 1) || (what == OF_TIME && saved.ticks > SOON)) return -1;
  if ((what == OF_PLAIN || what == OF_TIME) && descent.above) return -1;       /* these two are about the way from the top */
  return deep_floor;
}

/* Whoever has won something by now is paid for it. With every fourth there is a place more for something to take along,
 * and it is not empty: nobody should have to find out first that he must choose. */
static void check(void){
  int paid = 0;
  for (int i = 0; i < WAGERS; i++){
    if (saved.wagers >> i & 1 || (wagers[i].home && !descent.home) || wager_now(i) < wagers[i].goal) continue;
    descent.won |= 1 << i;
    news |= 1 << i;
    unheard |= 1 << i;
    paid = 1;
    deep_paid(i, WAGER_PAYS);
    if (wager_paid() % WAGER_EVERY) continue;
    int place = wager_paid() / WAGER_EVERY - 1;
    opened |= 1 << place;
    if (place != TAKE_GOLD && !deep_story()->along[place]) wager_change(place);
  }
  if (paid) save_write_of(deep_story());
}

void wager_enter(void){
  paying = 0;
  kills_before = saved.kills;
  kills_seen = saved.kills;
  was_ember = 0;
  was_hurt = 0;
  blows = 0;
  springs = 0;
  been = 0;
  breath_time = 0;
}

/* Words at the end of a text. Returns how long it is then. */
static int add(char* text, int n, char* s){
  while (*s) text[n++] = *s++;
  text[n] = 0;
  return n;
}

/* What there is to be had for every fourth of them. */
static char* takes[6] = {"a salt", "a special", "a gift", "a tag", "another tag", "gold"};
char* wager_gives(int place){ return takes[place]; }

/* The name of what he takes along at a place, or NULL. */
static char* taken(int place){
  struct Offer o;
  if (!wager_takes(place)) return NULL;
  deep_describe(&o, wager_takes(place));
  return o.name;
}

char* wager_kit(char* before){
  static char line[96];
  int n = add(line, 0, "");
  for (int i = 0; i < TAKES; i++){
    if (!wager_takes(i)) continue;
    n = add(line, add(line, n, n ? ", " : before), taken(i));
  }
  if (!n) return NULL;
  add(line, n, ".");
  return line;
}

/* What there is to tell of a place that has just been opened, in at most 50 letters: a landing has no room for more. */
static char* opens(int place){
  static char line[60];
  if (place == TAKE_GOLD) return "All have paid! Gold, from the nose to the tail.";
  if (wager_takes(place)){
    int n = add(line, add(line, 0, "From now on you start each run with "), taken(place));
    add(line, n, place > 2 ? "'s tag." : ".");
  } else add(line, add(line, add(line, 0, "You may take "), takes[place]), " along, once you have one.");
  return line;
}

/* How many bits of a number are set below one of them. */
static int below(int n, int i){ return bits_of(n & ((1 << i) - 1)); }

char* wager_news(int turn){
  static char line[80];
  int won = bits_of(news);
  int all = won + bits_of(opened);
  if (!all) return NULL;
  turn %= all;
  int i = 0;
  if (turn >= won){
    while (!(opened >> i & 1) || below(opened, i) != turn - won) i++;
    return opens(i);
  }
  while (!(news >> i & 1) || below(news, i) != turn) i++;
  add(line, add(line, add(line, 0, word_tally[i]), " pays: "), wagers[i].text);
  return line;
}

void wager_told(void){
  news = 0;
  opened = 0;
  unheard = 0;
}

/* Whoever pays counts out embers, which clink as they do when Wick picks them up one after the other, higher each time,
 * over the beginning of the sting: from 0.3 s on its brighter notes would cover them. */
#define PAID_CLINKS 5
#define PAID_APART 4                 /* ticks */
#define PAID_LOUD 120                /* as loud as an ember that is picked up, */
#define PAID_RISE 14                 /* and rising as a row of them does */

/* The clinks that are still to come, for so many ticks. */
static void clink(int ticks){
  for (; ticks > 0 && paying > 0; ticks--)
    if (--paying % PAID_APART == 0) sound_play(SFX_EMBER, PAID_LOUD, 256 + (PAID_CLINKS - paying / PAID_APART) * PAID_RISE);
}

/* What has been won and is told now is heard as well, once: the sting of something found, and the embers counted out. */
static void pays(int bits){
  if (!(unheard & bits)) return;
  unheard &= ~bits;
  sound_sting(STING_FOUND);
  paying = PAID_CLINKS * PAID_APART;
}

void wager_heard(int ticks){
  clink(ticks);
  pays(unheard);
}

void wager_tick(void){
  int* counts = descent.counts;
  int died = saved.kills - kills_seen;
  clink(1);
  kills_seen = saved.kills;
  if (breath_time > 0 && --breath_time == 0) breath = 0;
  if (died > 0){
    breath += died;
    breath_time = BREATH_LASTS;
    counts[COUNT_BREATH] = num_max(counts[COUNT_BREATH], breath);
    if (wick.mode == HERO_HOLDS && wick.ny > 170) counts[COUNT_HANGING] += died;
  }
  if (was_ember && !play.ember && !play.died) counts[COUNT_REVIVALS]++;
  was_ember = play.ember;
  if (wick.hurt > was_hurt) blows++;
  was_hurt = wick.hurt;
  if (play.time % CHECKED_EVERY) return;
  if (!deep_boss){
    int hall = deep_hall_at(wick.x >> 8 + TILE_SHIFT, wick.y >> 8 + TILE_SHIFT);
    int all = (1 << deep_hall_count()) - 1;
    if (hall >= 0 && been != all && (been |= 1 << hall) == all) counts[COUNT_PACED]++;
  }
  check();
  /* He is told as soon as there is no other note to read. */
  if (!(news | opened) || play.held || play.died || game_noted()) return;
  game_note(wager_news(0));
  if (news){
    pays(news & -news);
    news &= news - 1;                /* it was the lowest bit */
    return;
  }
  if (opened >> TAKE_GOLD & 1) hero_dress(saved.hue);      /* he is of gold from now on */
  opened &= opened - 1;
}

void wager_spring(void){
  springs++;
  descent.counts[COUNT_SPRINGS] = num_max(descent.counts[COUNT_SPRINGS], springs);
}

void wager_beat(void){ if (!blows) descent.counts[COUNT_CLEAN]++; }

void wager_hooks(int taken){
  descent.counts[COUNT_HOOKS] = num_max(descent.counts[COUNT_HOOKS], taken);
  check();
}

/* Whether there was something lying about on this floor, and he has taken it all. One chest alone does not count. */
#define SWEPT_LEAST 2
static int is_swept(void){
  int lay = 0;
  for (int i = 0; i < land->things; i++){
    if (!thing_same(land->thing[i].kind, "cache")) continue;
    if (!game_done(i)) return 0;
    lay++;
  }
  return lay >= SWEPT_LEAST;
}

void wager_leaves(void){
  int* counts = descent.counts;
  if (!deep_boss){
    counts[COUNT_FLOODS] += deep_mood == MOOD_FLOOD || deep_mood == MOOD_RISING;
    counts[COUNT_DARKS] += deep_mood == MOOD_DARK;
    counts[COUNT_CLIMBS] += deep_mood == MOOD_CLIMB || deep_mood == MOOD_RISING;
    counts[COUNT_ROOFS] += deep_mood == MOOD_FALLING;
    counts[COUNT_QUICK] += play.time < QUICK_TICKS;
    counts[COUNT_GENTLE] += saved.kills == kills_before;
    counts[COUNT_SWEPT] += is_swept();
  }
  check();
}

void wager_home(void){ check(); }

int wager_nearest(void){
  int best = -1;
  int least = 256;
  for (int i = 0; i < WAGERS; i++){
    int now = wager_now(i);
    int goal = wagers[i].goal;
    int left = 256 - now * 256 / goal;
    /* What everybody has some of from the start is not worth a word before half of it is there. */
    if (saved.wagers >> i & 1 || now <= 0 || now >= goal || left >= least || (wagers[i].what >= COUNTS && left > 128)) continue;
    best = i;
    least = left;
  }
  return best;
}

#define NAMED 12                     /* so many names are told, and how many more there are */
char* wager_names(int bits){
  static char line[200];
  int n = 0;
  int told = 0;
  for (int i = 0; i < WAGERS; i++){
    if (!(bits >> i & 1)) continue;
    if (told++ == NAMED){
      add(line, n, word_with(", and # more", bits_of(bits) - NAMED));
      return line;
    }
    n = add(line, n ? add(line, n, ", ") : 0, word_tally[i]);
  }
  line[n] = 0;
  return line;
}

int wager_open(int place){ return wager_paid() >= (place + 1) * WAGER_EVERY; }

int wager_takes(int place){ return wager_open(place) && place < TAKES ? deep_story()->along[place] : 0; }

void wager_change(int place){
  int* along = deep_story()->along;
  if (place == TAKE_GOLD){
    along[place] ^= 1;
    return;
  }
  int other = place == 3 ? along[4] : place == 4 ? along[3] : -1;
  along[place] = num_max(deep_next(place, along[place] ? along[place] : -1, other), 0);
}

int wager_gold(void){ return wager_open(TAKE_GOLD) && !(deep_story()->along[TAKE_GOLD] & 1); }

int wager_picked(void){
  int i = (deep_story()->along[TAKE_GOLD] >> 1) - 1;
  return i >= 0 && i < WAGERS && !(saved.wagers >> i & 1) ? i : -1;
}

void wager_pick(int i){
  int* at = &deep_story()->along[TAKE_GOLD];
  *at = (*at & 1) | (wager_picked() == i ? 0 : i + 1) << 1;
}

int wager_owes(int hall){
  int i = wager_picked();
  return i >= 0 && wagers[i].what == COUNT_PACED && !(been >> hall & 1);
}

/* A name, one number of another, and what they are of, in a buffer that the next call writes again. */
static char* stands(int i, int now, int of, char* what){
  static char line[80];
  int n = add(line, 0, word_tally[i]);
  n = add(line, n, word_with(": #/", now));
  add(line, add(line, n, word_with("#", of)), what);
  return line;
}

char* wager_stands(void){
  static char line[80];
  int i = wager_picked();
  if (i < 0 || !deep_floor) return NULL;
  int what = wagers[i].what;
  char* says = NULL;
  if (deep_boss) return NULL;
  if (what == COUNT_PACED) return stands(i, bits_of(been), deep_hall_count(), " halls. ? is one that is missing.");
  if (what == COUNT_SWEPT){
    int all = 0;
    int taken = 0;
    for (int k = 0; k < land->things; k++){
      if (!thing_same(land->thing[k].kind, "cache")) continue;
      all++;
      taken += game_done(k);
    }
    if (all < SWEPT_LEAST) says = all ? "only one chest on this floor. It takes two." : "there is no chest on this floor.";
    else return stands(i, taken, all, " chests emptied on this floor.");
  }
  if (what == COUNT_GENTLE) says = saved.kills == kills_before ? "nobody has died here yet." : "somebody has died here.";
  else if (what == COUNT_QUICK) says = play.time < QUICK_TICKS ? word_with("# seconds are left.", (QUICK_TICKS - play.time) / 60) : "too late for this floor.";
  else if (wager_now(i) < 0) says = "not on this run any more.";
  if (!says) return stands(i, num_min(wager_now(i), wagers[i].goal), wagers[i].goal, " on this run.");
  add(line, add(line, add(line, 0, word_tally[i]), ": "), says);
  return line;
}
