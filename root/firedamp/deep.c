/* The deep shaft; see deep.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "edit.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "mote.h"
#include "beast.h"
#include "flame.h"
#include "sound.h"
#include "words.h"
#include "save.h"
#include "thing.h"
#include "game.h"
#include "deep.h"
#include "wager.h"
#include "draught.h"

int deep_floor;
int deep_boss;
int deep_mood;
int deep_landing;
struct Descent descent;
struct Offer offers[OFFERS];
struct DeepWay ways[2];

static struct Saved* kept;           /* the story's */
struct Saved* deep_story(void){ return deep_floor ? kept : &saved; }

/* What stands on a floor and is found nowhere else. */
#define STANDS 8
#define STAND_CAGE 1
#define STAND_LIFT 2
#define STAND_OFFER 3
#define STAND_SPRING 4
struct Stand {
  int kind;
  int thing;
  int x;                             /* cells: the middle of its foot */
  int y;
  int used;
  int timer;
  int roof;                          /* the first free row above it */
};
static struct Stand stands[STANDS];
static int stand_count;

/* What they are painted from (data/all.fig). */
#define PART_CAGE 0
#define PART_FRONT 1
#define PART_RACK 2
#define PART_BRASS 3
#define PART_SPRING 4
#define PART_MARK 5                  /* and three more: MARK_ - 1 */
#define PARTS 9
static char* part_names[PARTS] = {"cage", "cage-front", "rack", "brass", "spring", "mark-1", "mark-2", "mark-3", "mark-4"};
static int parts[PARTS];

/* A floor begins with the ride of the cage down to it. */
#define RIDE 76                      /* ticks */
#define CAGE_H 44                    /* cells from its foot to the chain */
#define RACK_H 40                    /* and of the rack with three checks to its upper end */
#define SIT 9                        /* cells from Wick's chest to the corner behind it */
static int riding;                   /* ticks left */
static int ride_from;                /* cells above the floor where it begins */

/* ---- The styles of the strata, and who lives there ---- */

static struct DeepStyle styles[8] = {
  {"c", 'B', ',', '=', '~', 36, 0, '^', "abc", 0},
  {"cccd", 'B', ',', '=', '~', 36, 'f', '^', "abcdefgiklmno", 'e'},
  {"dddc", 'W', ';', '=', '~', 36, 'm', 'h', "adfgikl", 0},
  {"dHz", 'B', ',', '-', '~', 75, 'k', '^', "abcefghil", 0},
  {"inni", 'I', ',', '=', '~', 36, 'k', '^', "abdefghijkl", 0},
  {"cHc", 'M', ',', '-', 'l', 36, 'f', '^', "abcdfghikl", 0},
  {"zzH", 'B', ',', '-', 'g', 36, 'f', '^', "abcdefghijl", 'f'},
  {"Hbd", 'X', ',', '-', 'a', 36, 'u', '^', "abcdefghijkl", 0}
};

/* Creatures that need no more than a place to be put. */
struct Dweller {
  char* name;
  int stratum;
  int where;                         /* DWELLS_ */
  int cost;                          /* how dangerous it is */
  int from;                          /* the first floor it is on */
};
#define DWELLERS 33
static struct Dweller dwellers[DWELLERS] = {
  {"drip", 1, DWELLS_HIGH, 1, 1},
  {"sootbat", 1, DWELLS_HIGH, 2, 1},
  {"toad", 1, DWELLS_LOW, 3, 2},
  {"husk", 1, DWELLS_LOW, 3, 1},
  {"fuseworm", 1, DWELLS_LOW, 2, 1},
  {"moth", 2, DWELLS_HIGH, 1, 1},
  {"cocoon", 2, DWELLS_HIGH, 2, 2},
  {"snap", 2, DWELLS_HIGH, 3, 2},
  {"snap", 2, DWELLS_LOW, 3, 1},
  {"puff", 2, DWELLS_LOW, 2, 1},
  {"grub", 2, DWELLS_LOW, 2, 1},
  {"fig", 2, DWELLS_LOW, 5, 3},
  {"weevil", 2, DWELLS_LOW, 6, 4},
  {"crab", 3, DWELLS_LOW, 3, 1},
  {"crab", 3, DWELLS_HIGH, 3, 1},
  {"pump", 3, DWELLS_LOW, 3, 1},
  {"leaper", 3, DWELLS_WET, 2, 1},
  {"jelly", 3, DWELLS_WET, 2, 1},
  {"rimeowl", 4, DWELLS_HIGH, 3, 1},
  {"snowdrift", 4, DWELLS_LOW, 3, 1},
  {"frosthound", 4, DWELLS_LOW, 3, 1},
  {"iceram", 4, DWELLS_LOW, 6, 4},
  {"kettle", 5, DWELLS_LOW, 2, 1},
  {"snuffer", 5, DWELLS_HIGH, 3, 1},
  {"warden", 5, DWELLS_LOW, 3, 1},
  {"press", 5, DWELLS_LOW, 5, 4},
  {"salter", 6, DWELLS_LOW, 2, 1},
  {"singer", 6, DWELLS_LOW, 3, 3},
  {"singer", 6, DWELLS_HIGH, 3, 1},
  {"censer", 6, DWELLS_HIGH, 3, 2},
  {"gloomling", 7, DWELLS_LOW, 2, 1},
  {"mask", 7, DWELLS_HIGH, 5, 3},
  {"watcher", 7, DWELLS_HIGH, 5, 1}
};

/* How many of the creatures of this stratum are for such a place on this floor. */
static int dwells(int where){
  int n = 0;
  for (int i = 0; i < DWELLERS; i++) n += dwellers[i].stratum == play.stratum && dwellers[i].where == where && dwellers[i].from <= deep_floor;
  return n;
}

int deep_dwells(int where){ return dwells(where) > 0; }

/* One of them; NULL if there is none. */
static struct Dweller* choose(int where, int pick){
  int n = dwells(where);
  if (!n) return NULL;
  pick %= n;
  for (int i = 0; i < DWELLERS; i++){
    if (dwellers[i].stratum != play.stratum || dwellers[i].where != where || dwellers[i].from > deep_floor) continue;
    if (pick-- == 0) return &dwellers[i];
  }
  return NULL;
}

char* deep_dweller(int stratum, int pick){
  int n = 0;
  for (int i = 0; i < DWELLERS; i++) n += dwellers[i].stratum == stratum;
  if (!n) return NULL;
  pick %= n;
  for (int i = 0; i < DWELLERS; i++) if (dwellers[i].stratum == stratum && pick-- == 0) return dwellers[i].name;
  return NULL;
}

/* Copy a name into a thing, at most 15 letters of it. */
static void copy(char* to, char* from){
  int i = 0;
  for (; from[i] && i < 15; i++) to[i] = from[i];
  to[i] = 0;
}

/* Put a thing on the map, or return NULL if there are too many. */
static struct Thing* place(char* kind, char* word, int col, int row, int value, int more){
  if (land->things >= THINGS) return NULL;
  struct Thing* t = &land->thing[land->things++];
  copy(t->kind, kind);
  copy(t->word, word);
  t->x = col * 16 + 8;
  t->y = row * 16 + 8;
  t->value = value;
  t->more = more;
  return t;
}

/* ---- Marks: some creatures are more than the others of their kind ---- */

static char marks[THINGS];           /* MARK_ by the number of the thing on the map */

int deep_creature(int col, int row, int where, int pick){
  struct Dweller* d = choose(where, pick);
  if (!d) return 1;
  int n = land->things;
  if (!place("foe", d->name, col, row, 0, 0)) return 1;
  int often = num_min(4 + deep_floor * 2, 30);
  marks[n] = deep_floor > 1 && pick / 7 % 100 < often ? 1 + pick / 3 % 4 : 0;
  return marks[n] ? d->cost * 2 : d->cost;
}

void deep_nest(int col, int row, int pick){
  struct Dweller* d = choose(DWELLS_HIGH, pick);
  if (d) place("nest", d->name, col, row, 0, 2 + (deep_floor > 5));
}

void deep_wave(int col, int row, int wave, int pick){
  struct Dweller* d = choose(pick & 1 ? DWELLS_HIGH : DWELLS_LOW, pick >> 1);
  if (d) place("wave", d->name, col, row, wave, 0);
}

/* A great one was made for the fire that Wick has when he comes to it in the story: a fifth hotter in every stratum than
 * where he began, and a flame that is larger each time. A run gives him neither. So those of the lower strata lose here
 * what they had been given for that, and only then does the floor add to all of them alike. */
static int great_life(int life){ return life * (50 + deep_floor * 8) / 100 * 5 / (4 + deep_stratum()); }
static int great_blow(int points){ return (points * 14 + 7) / (13 + deep_stratum()); }

void deep_came(struct Beast* b){
  if (!deep_floor) return;
  if (b->kind->flags & KIND_BOSS){
    b->life = great_life(b->life);
    b->most = b->life;
    return;
  }
  if (!(b->kind->flags & KIND_CALM)) b->life = b->life * (100 + num_min(deep_floor * 9, 300)) / 100;
  /* A floor may be made several times over: the number of a creature that was given
   * up can be that of a lantern now. */
  b->mark = b->thing >= 0 && !deep_boss && thing_same(land->thing[b->thing].kind, "foe") ? marks[b->thing] : 0;
  if (b->mark == MARK_STOUT) b->life *= 3;
  if (b->mark == MARK_RICH) b->life = b->life * 3 / 2;
  b->most = b->life;
}

/* ---- Names ---- */

static char* adjectives[64] = {
  "Amber", "Ashen", "Bitter", "Black", "Blind", "Bright", "Broken", "Buried", "Burning", "Candle", "Clever", "Cold", "Copper", "Crooked", "Crown", "Deaf",
  "Distant", "Early", "Echo", "Empty", "Faithful", "Fallen", "Feather", "Foolish", "Gentle", "Gilded", "Glass", "Golden", "Greedy", "Grey", "Hidden", "Hollow",
  "Honest", "Hungry", "Iron", "Kind", "Lantern", "Last", "Laughing", "Little", "Lonely", "Lost", "Loud", "Lucky", "Merry", "Midnight", "Old", "Patient",
  "Pious", "Proud", "Quiet", "Red", "Restless", "Rusty", "Salt", "Silver", "Sleeping", "Sober", "Stubborn", "Thirsty", "Velvet", "Wandering", "Weeping", "Winter"
};
static char* nouns[64] = {
  "Abbess", "Anvil", "Apple", "Badger", "Baker", "Beggar", "Bell", "Bishop", "Bride", "Button", "Cat", "Clock", "Cousin", "Crow", "Daughter", "Donkey",
  "Drum", "Eel", "Fiddle", "Fox", "Friar", "Giant", "Goose", "Hammer", "Hand", "Hare", "Hat", "Heron", "Horse", "Judge", "Key", "King",
  "Kettle", "Ladder", "Lamb", "Maiden", "Mill", "Miner", "Mole", "Monk", "Moon", "Mother", "Needle", "Nun", "Owl", "Ox", "Piper", "Plough",
  "Queen", "Rose", "Sailor", "Saint", "Shoe", "Sister", "Spoon", "Stag", "Star", "Swan", "Tailor", "Thief", "Tooth", "Widow", "Wolf", "Wren"
};

char* deep_name(int shaft){
  static char name[32];
  char* a = adjectives[shaft >> 6 & 63];
  char* b = nouns[shaft & 63];
  int n = 0;
  for (int i = 0; "The "[i]; i++) name[n++] = "The "[i];
  for (int i = 0; a[i]; i++) name[n++] = a[i];
  name[n++] = ' ';
  for (int i = 0; b[i]; i++) name[n++] = b[i];
  name[n] = 0;
  return name;
}

/* The clock makes sure that it is not the same one after every start. */
int deep_any(void){ return (num_random(SHAFTS) ^ plat_frames()) & (SHAFTS - 1); }

/* Numbers that belong to a shaft: the same n always gives the same one, 0 .. most - 1. */
static int fate(int n, int most){
  unsigned h = (unsigned)(descent.shaft + 1) * 2654435761u ^ (unsigned)n * 374761393u;
  h ^= h >> 15;
  h *= 2246822519u;
  h ^= h >> 13;
  h *= 3266489917u;
  h ^= h >> 16;
  return (int)((h >> 4) % (unsigned)most);
}

/* ---- Beginning and end ---- */

/* Whether the boss of a stratum was beaten in the game itself, whose state is kept
 * meanwhile. */
static int is_beaten(int stratum){ return kept->lamps[stratum] >> 3 & 1; }

/* Whether a stratum has been seen in the game itself. */
static int is_known(int stratum){ return kept->lamps[stratum] >> 5 & 1; }

/* ---- The ways down ---- */

/* The same for a floor and one of the ways to it; k says for what. */
#define FOR_STRATUM 0
#define FOR_MOOD 1
#define FOR_WHICH 2
#define FOR_PAY 3
#define FOR_HALLS 4
#define FOR_BOSS 5
static int way_fate(int floor, int way, int k, int most){ return fate(0x100000 + floor * 16 + way * 8 + k, most); }

/* The great ones of a floor, by their strata: how many, and which ones into `pair`. Every fifth floor is one of theirs, and
 * there are two to choose from, of those that were beaten in the story: rather such as this run has not met yet. One of them
 * is among the first of the story that are left, and the other may be from further down, so that not every run begins with
 * the same two. Whoever has beaten only one has the choice between that one and a crowd. */
#define BOSS_EVERY 5
#define BOSS_AMONG 3                 /* one of them is of the next three, */
#define BOSS_OTHERS 5                /* and the other of the next five */
static int great_ones(int floor, int* pair){
  int next[STRATUM_LAST];
  int n = 0;
  int least = 9999;
  int most = 0;
  if (floor % BOSS_EVERY) return 0;
  for (int s = 1; s <= STRATUM_LAST; s++){
    if (!is_beaten(s)) continue;
    least = num_min(least, descent.bouts[s]);
    most = num_max(most, descent.bouts[s]);
  }
  for (int bouts = least; bouts <= most; bouts++)
    for (int s = 1; s <= STRATUM_LAST; s++) if (is_beaten(s) && descent.bouts[s] == bouts) next[n++] = s;
  if (!n) return 0;
  int first = way_fate(floor, 0, FOR_BOSS, num_min(n, BOSS_AMONG));
  pair[0] = next[first];
  if (n == 1) return 1;
  int second = way_fate(floor, 1, FOR_BOSS, num_min(n, BOSS_OTHERS) - 1);
  pair[1] = next[second + (second >= first)];
  return 2;
}

/* The stratum that a floor looks like for whoever goes that way: one that was seen, and if possible neither `not_this` nor,
 * if there are more than two, `nor_this`. Those that this run has been offered least come first, so that he gets to see
 * all of them. After every fifth floor one more joins them that he has not come to in the story yet. */
static int stratum_for(int floor, int way, int not_this, int nor_this){
  int known[STRATUM_LAST];
  int n = 0;
  int least = 9999;
  for (int s = 1; s <= STRATUM_LAST; s++) if (is_known(s)) known[n++] = s;
  int seen = num_max(n, 1);
  for (int s = 1; s <= STRATUM_LAST; s++) if (!is_known(s)) known[n++] = s;
  n = num_min(seen + (floor - 1) / BOSS_EVERY, STRATUM_LAST);
  if (n <= 2) nor_this = 0;
  for (int i = 0; i < n; i++) if (known[i] != not_this && known[i] != nor_this) least = num_min(least, descent.offered[known[i]]);
  /* The first that will do, from a number on that belongs to the floor. */
  int pick = way_fate(floor, way, FOR_STRATUM, n);
  for (int i = 0; i < n; i++){
    int s = known[(pick + i) % n];
    if (s != not_this && s != nor_this && descent.offered[s] <= least + 1) return s;
  }
  return known[pick];
}

#define MOODY 72                     /* of 100 floors that are nobody's hall */
#define RISING_FROM 4                /* whoever is hunted by the water should have found something first */
/* What is special about a floor for whoever goes that way, but not `not_this`. */
static int mood_for(int floor, int way, int not_this){
  if (floor % BOSS_EVERY == 0) return MOOD_CROWD;
  /* On the first floors nothing is, on one of the two ways; and never on both. */
  if (floor <= 2 && way == 0) return MOOD_PLAIN;
  if (not_this != MOOD_PLAIN && way_fate(floor, way, FOR_MOOD, 100) >= MOODY) return MOOD_PLAIN;
  int mood = 1 + way_fate(floor, way, FOR_WHICH, MOODS - 1);
  while (mood == not_this || (mood == MOOD_RISING && floor < RISING_FROM)) mood = mood % (MOODS - 1) + 1;
  return mood;
}

int deep_danger(int mood){
  static char danger[11] = {0, 1, 1, 2, 2, 3, 0, 2, 1, 3, 3};
  return danger[mood];
}

/* What can be wrong with the hall of each great one besides, two or three things for each: what there is room for in it, and
 * what is worth seeing there. */
#define TWISTS 3
static char twists[24] = {
  0, 0, 0,
  MOOD_DARK, MOOD_FALLING, MOOD_CROWD,
  MOOD_COLD, MOOD_CROWD, MOOD_FALLING,
  MOOD_DARK, MOOD_COLD, MOOD_CROWD,
  MOOD_COLD, MOOD_DARK, MOOD_FALLING,
  MOOD_DARK, MOOD_FALLING, MOOD_CROWD,
  MOOD_DARK, MOOD_FALLING, MOOD_COLD,
  MOOD_COLD, MOOD_FALLING, MOOD_CROWD
};

/* What there can be one more of, from the least to the best. */
static char pays[4] = {DEEP_NOTHING, DEEP_SPRING, DEEP_HOARD, DEEP_TAG};

int deep_ways(void){
  int floor = deep_floor + 1;
  int great[2];
  int next[2];
  int count = great_ones(floor, great);
  int last = descent.here.stratum;
  int before = great_ones(floor + 1, next) ? next[0] : descent.before;
  for (int i = 0; i < WAYS; i++){
    struct DeepWay* w = &ways[i];
    w->boss = i < count;
    w->stratum = w->boss ? great[i] : i ? stratum_for(floor, i, ways[0].stratum, last) : stratum_for(floor, i, last, before);
    w->mood = w->boss ? MOOD_PLAIN : mood_for(floor, i, i ? ways[0].mood : -1);
    w->promise = DEEP_NOTHING;
    w->halls = way_fate(floor, i, FOR_HALLS, 1 << 27);
  }
  if (count){
    /* One of two great ones is not all that is wrong with its hall, and that one pays better. The only one that he knows
     * has embers enough of its own, so the crowd has more tags. */
    struct DeepWay* w = &ways[count == 2 ? way_fate(floor, 0, FOR_PAY, 2) : 1];
    if (count == 2) w->mood = twists[w->stratum * TWISTS + way_fate(floor, 0, FOR_WHICH, TWISTS)];
    w->promise = count == 2 ? DEEP_TWICE : DEEP_TAG;
    return WAYS;
  }
  /* The harder way always pays better, or nobody would ever take it. If both are as hard as each other, it is a rack of
   * tags on either; and if both are easy, two things that are not needed at the same time. */
  int hard = deep_danger(ways[1].mood) > deep_danger(ways[0].mood);
  int least = deep_danger(ways[1 - hard].mood);
  int most = deep_danger(ways[hard].mood);
  if (least == most){
    int one = way_fate(floor, 0, FOR_PAY, 2);
    ways[one].promise = least > 1 ? DEEP_TAG : DEEP_SPRING;
    ways[1 - one].promise = least > 1 ? DEEP_TAG : DEEP_HOARD;
  } else {
    int low = num_min(least + way_fate(floor, 0, FOR_PAY, 2), 2);
    int high = num_max(num_min(most + way_fate(floor, 1, FOR_PAY, 2), 3), low + 1);
    ways[1 - hard].promise = pays[low];
    ways[hard].promise = pays[high];
  }
  /* Somebody who knows only one stratum may have no choice: a crowd here, or a crowd there. */
  return ways[0].stratum == ways[1].stratum && ways[0].mood == ways[1].mood ? 1 : WAYS;
}

int deep_stratum(void){ return descent.here.stratum; }

#define NO_LAMP 90                   /* of 256 parts of the light in the open, where no lamp was ever lit */
int deep_dims(int light){ return deep_floor && deep_mood == MOOD_DARK ? light * NO_LAMP >> 8 : light; }

int deep_blow(int points){
  if (!deep_floor) return points;
  if (deep_boss) points = great_blow(points);
  return descent.prices >> PRICE_GLASS & 1 ? points * 3 / 2 : points;
}

/* What is asked of a floor before it is made. */
static void look_ahead(void){
  stand_count = 0;
  deep_boss = descent.here.boss;
  deep_mood = descent.here.mood;
}

/* Nothing of a floor is on Wick's map. */
static void wipe_seen(void){ for (int i = 0; i < 3456; i++) saved.seen[i] = 0; }

/* Everything on the map is new. */
static void wipe(void){
  for (int i = 0; i < 9; i++) saved.lamps[i] = 0;
  for (int i = 0; i < 90; i++) saved.done[i] = 0;
  wipe_seen();
}

/* Whom Wick has met and what he has been taught is the same for the story and for its shafts: from one to the other. */
static void share_met(struct Saved* to, struct Saved* from){
  for (int i = 0; i < 3; i++) to->met[i] |= from->met[i];
  to->tubes[3] |= from->tubes[3];
}

/* ---- What can be had ---- */

/* The code of each. */
#define OFFER_SALT 0
#define OFFER_FORM 8
#define OFFER_GIFT 16
#define OFFER_HEAT 20
#define OFFER_FLAME 21
#define OFFER_TALLY 32
#define OFFER_PRICED 56              /* + PRICE_ */
#define OFFER_BURNT 59               /* this one is paid for at once, with all his embers */
#define OFFER_CODES 60
#define OFFER_TALLIES_END 56         /* the end of the tags among them */

#define HEAT_MORE 2                  /* what "Hotter fire" adds to saved.heat, */
#define FLAME_MORE 20                /* and "A larger flame" to saved.most */
#define GLASS_MORE 80                /* the same for a flame of glass, */
#define DEBT_GIVES 200               /* the embers that are lent him, */
#define BURNT_EACH 40                /* and how many of his own make his fire hotter by one: both are told in words, too */

/* What a spit gains by it all: a thirsty fire does half as much again, whatever it did before. */
static int thirst_gives(void){ return (5 + saved.heat) / 2; }

/* Room for so many more points of flame, and they burn at once. */
static void grow(int points){
  saved.most += points;
  play.flame = num_min(play.flame + points * 16, game_most());
}

/* Wick has it from now on. */
static void have(int code){
  if (code < OFFER_FORM){
    saved.salts |= 1 << code;
    flame_hue(code);
  } else if (code < OFFER_GIFT){
    saved.forms |= 1 << (code - OFFER_FORM);
    saved.form = code - OFFER_FORM;
  } else if (code < OFFER_HEAT) saved.gifts |= 1 << (code - OFFER_GIFT);
  else if (code == OFFER_HEAT) saved.heat += HEAT_MORE;
  else if (code == OFFER_FLAME) grow(FLAME_MORE);
  else if (code == OFFER_BURNT){
    saved.heat += saved.embers / BURNT_EACH;
    saved.embers = 0;
  } else if (code >= OFFER_PRICED){
    int price = code - OFFER_PRICED;
    descent.prices |= 1 << price;
    if (price == PRICE_THIRST) saved.heat += thirst_gives();
    else if (price == PRICE_GLASS) grow(GLASS_MORE);
    else saved.embers += DEBT_GIVES;
  } else {
    saved.worn |= 1 << (code - OFFER_TALLY);
    saved.tallies = saved.worn;
  }
}

/* Whether he has it already, in the story or on this run. */
static int is_had(struct Saved* in, int code){
  if (code < OFFER_FORM) return in->salts >> code & 1;
  if (code < OFFER_GIFT) return code - OFFER_FORM < FORMS && in->forms >> (code - OFFER_FORM) & 1;
  if (code < OFFER_HEAT) return in->gifts >> (code - OFFER_GIFT) & 1;
  return code >= OFFER_TALLY && in->tallies >> (code - OFFER_TALLY) & 1;
}

int deep_next(int kind, int code, int other){
  /* A salt but the plain one, a special, a gift but the dash, which everybody has down there, and twice a tag. */
  static char first[5] = {OFFER_SALT + 1, OFFER_FORM, OFFER_GIFT + 1, OFFER_TALLY, OFFER_TALLY};
  static char end[5] = {OFFER_FORM, OFFER_GIFT, OFFER_HEAT, OFFER_TALLIES_END, OFFER_TALLIES_END};
  code = code < 0 ? first[kind] : code + 1;
  while (code < end[kind] && (!is_had(deep_story(), code) || code == other || code == OFFER_TALLY + TALLY_QUERN)) code++;
  return code < end[kind] ? code : -1;
}

static void write_run(int floor);

/* What he gets for five floors that he leaves out: the five things from their landings, and one for all that may have been
 * found on them. No embers, or he would only have to go home with those. */
#define RACKS 6
#define ABOVE_MOST 10                /* the more racks, the longer it takes until something happens */
int deep_racks(int above){ return above / BOSS_EVERY * RACKS; }

int deep_above(int above){
  above += BOSS_EVERY;
  return above > ABOVE_MOST || above >= deep_story()->deepest ? 0 : above;
}

void deep_begin(int shaft, int above){
  wager_told();                                            /* what there was to tell was about another run */
  save_copy(kept, &saved);
  save_fresh();
  share_met(&saved, kept);
  saved.gifts = GIFT_DASH;
  saved.ring = TALLIES_ALL;
  descent.shaft = shaft & (SHAFTS - 1);
  descent.above = above;
  descent.racks = deep_racks(above);
  descent.picks = 0;
  descent.others = 0;
  descent.bosses = 0;
  descent.extras = 0;
  descent.waits = above > 0;
  descent.home = 0;
  descent.before = 0;
  descent.free = 0;
  descent.prices = 0;
  for (int i = 0; i <= STRATUM_LAST; i++){
    descent.offered[i] = 0;
    descent.bouts[i] = 0;
  }
  descent.won = 0;
  for (int i = 0; i < COUNTS; i++) descent.counts[i] = 0;
  deep_floor = num_max(above, 1);
  deep_landing = above ? LANDING_LIFT : 0;
  descent.here.stratum = stratum_for(deep_floor, 0, 0, 0);
  descent.here.mood = MOOD_PLAIN;
  descent.here.promise = DEEP_NOTHING;
  descent.here.boss = 0;
  descent.here.halls = way_fate(deep_floor, 0, FOR_HALLS, 1 << 27);
  for (int i = 0; i < TAKES; i++) if (wager_takes(i)) have(wager_takes(i));
  play.flame = num_min(play.flame, game_most());           /* a run starts with the plain hundred */
  wipe();
  look_ahead();
  write_run(deep_floor);
}

/* What a run is while nobody plays it. */
struct RunFile {
  int version;
  struct Descent descent;
  struct Saved saved;
  int times;                         /* this and the sum belong to the pair (save.h) */
  int sum;
};
#define RUN_WORDS ((int)sizeof(struct RunFile) / 4)
static struct RunFile* file;
static struct Pair files = {"/firedamp/shaft", "/firedamp/shaft-2", 0};

int deep_init(void){
  kept = (struct Saved*)plat_shared_pages(sizeof(struct Saved));
  file = (struct RunFile*)plat_shared_pages(sizeof(struct RunFile));
  if (!kept || !file) return -1;
  pair_read(&files, (int*)file, RUN_WORDS);
  return deep_halls_init();
}

#define RUN_VERSION 5
/* Write down a run that is to go on at a floor, unless it is only for practice. */
static void write_run(int floor){
  if (save_visits()) return;
  file->version = RUN_VERSION;
  file->descent = descent;
  file->descent.floor = floor;
  save_copy(&file->saved, &saved);
  if (pair_write(&files, (int*)file, RUN_WORDS)) plat_log("firedamp: could not write the run to /firedamp/shaft\n", 0);
}

int deep_waits(void){
  return pair_read(&files, (int*)file, RUN_WORDS) == 0 && file->version == RUN_VERSION ? file->descent.floor : 0;
}

int deep_resume(void){
  if (!deep_waits()) return 0;
  wager_told();
  save_copy(kept, &saved);
  save_copy(&saved, &file->saved);
  saved.wagers = kept->wagers;                             /* there may have been other runs since */
  descent = file->descent;
  deep_floor = descent.floor;
  play.flame = num_min(play.flame, game_most());
  look_ahead();
  if (descent.waits) deep_landing = LANDING_LIFT;
  return 1;
}

void deep_leave(void){
  descent.waits = 1;
  write_run(deep_floor);
}

/* What may have been changed on the way belongs to the story as well. */
static void keep(void){
  save_settings(kept, &saved);
  share_met(kept, &saved);
}

void deep_paid(int wager, int embers){
  keep();
  saved.wagers |= 1 << wager;
  kept->wagers |= 1 << wager;
  kept->embers += embers;
}

void deep_end(int over){
  if (!deep_floor) return;
  if (over) write_run(0);
  keep();
  if (descent.home) kept->embers += saved.embers;
  if (deep_floor > kept->deepest){
    kept->deepest = deep_floor;
    kept->best = descent.shaft;
  }
  save_copy(&saved, kept);
  play.flame = num_min(play.flame, game_most());           /* it may have been larger down there */
  deep_floor = 0;
  deep_boss = 0;
  deep_mood = 0;
  deep_landing = 0;
  save_write();
}

/* ---- What hangs on the landings ---- */

/* Whether an offer makes sense for what Wick has already. */
static int is_offered(int code){
  if (code == OFFER_HEAT) return saved.heat < 12;
  if (code == OFFER_FLAME) return saved.most < 300;
  if (code == OFFER_BURNT) return saved.embers >= 3 * BURNT_EACH;
  if (code >= OFFER_PRICED) return !(descent.prices >> (code - OFFER_PRICED) & 1);
  /* Not a number without anything to it, nor what is of no use here. */
  if ((code >= OFFER_FORM + FORMS && code < OFFER_GIFT) || (code > OFFER_FLAME && code < OFFER_TALLY) || code == OFFER_TALLY + TALLY_QUERN) return 0;
  return !is_had(&saved, code);
}

/* How often each kind turns up. What has a price waits until he knows what he has got together. */
#define PRICED_FROM 5
static int weight_of(int code){
  if (code < OFFER_FORM) return descent.picks < 1 ? 100 : 16;
  if (code < OFFER_GIFT) return descent.picks == 1 ? 100 : 12;
  if (code < OFFER_HEAT) return descent.picks < 1 ? 0 : 14;
  if (code < OFFER_TALLY) return descent.picks < 2 ? 0 : 22;
  if (code < OFFER_PRICED) return descent.picks < 2 ? 0 : 7;
  return descent.picks < PRICED_FROM ? 0 : 12;
}

void deep_describe(struct Offer* o, int code){
  static char* price_icons[PRICES] = {"price-0", "price-1", "price-2"};
  static char* tally_icons[TALLIES_ALL] = {
    "tally-0", "tally-1", "tally-2", "tally-3", "tally-4", "tally-5", "tally-6", "tally-7", "tally-8", "tally-9", "tally-10", "tally-11",
    "tally-12", "tally-13", "tally-14", "tally-15", "tally-16", "tally-17", "tally-18", "tally-19", "tally-20", "tally-21", "tally-22", "tally-23"
  };
  o->code = code;
  o->price = NULL;
  o->harm = 0;
  o->most = 0;
  o->cost = 0;
  if (code < OFFER_FORM){
    o->harm = flame_power(code);
    o->name = word_hue[code];
    o->text = word_hue_text[code];
    o->icon = game_salt_icons[code];
  } else if (code < OFFER_GIFT){
    o->name = word_form[code - OFFER_FORM];
    o->text = word_form_text[code - OFFER_FORM];
    o->icon = game_form_icons[code - OFFER_FORM];
    o->cost = flame_cost(code - OFFER_FORM);
  } else if (code < OFFER_HEAT){
    o->name = word_gift[code - OFFER_GIFT];
    o->text = word_gift_text[code - OFFER_GIFT];
    o->icon = game_gift_icons[code - OFFER_GIFT];
  } else if (code == OFFER_HEAT){
    o->name = "Hotter fire";
    o->text = "Your spits and specials do more harm.";
    o->icon = "heat";
    o->harm = flame_power_at(saved.hue, saved.heat + HEAT_MORE);
  } else if (code == OFFER_FLAME){
    o->name = "A larger flame";
    o->text = "Your flame lasts longer, and grows by as much at once.";
    o->icon = "flame";
    o->most = game_most_with(FLAME_MORE);
  } else if (code == OFFER_BURNT){
    o->name = "Burnt embers";
    o->text = "Your fire grows hotter for every forty of your embers.";
    o->icon = "ember";
    o->harm = flame_power_at(saved.hue, saved.heat + saved.embers / BURNT_EACH);
    o->price = "All of them are gone.";
  } else if (code == OFFER_PRICED + PRICE_THIRST){
    o->name = "Thirst";
    o->text = "Your spits and specials do half as much harm again.";
    o->icon = price_icons[PRICE_THIRST];
    o->harm = flame_power_at(saved.hue, saved.heat + thirst_gives());
    o->price = "From now on the thin air takes twice as much of your flame.";
  } else if (code == OFFER_PRICED + PRICE_GLASS){
    o->name = "Glass";
    o->text = "A flame larger than any you have had.";
    o->icon = price_icons[PRICE_GLASS];
    o->most = game_most_with(GLASS_MORE);
    o->price = "From now on every blow takes half as much again.";
  } else if (code == OFFER_PRICED + PRICE_DEBT){
    o->name = "A debt";
    o->text = "Two hundred embers, here and now.";
    o->icon = price_icons[PRICE_DEBT];
    o->price = "From now on no more than two tags hang there for you.";
  } else {
    o->name = word_tally[code - OFFER_TALLY];
    /* Nobody rests down here. */
    o->text = code == OFFER_TALLY + TALLY_MARL ? "Once on every floor, your fire returns." : word_tally_does[code - OFFER_TALLY];
    o->icon = tally_icons[code - OFFER_TALLY];
    if (code == OFFER_TALLY + TALLY_TAM) o->most = game_most_with(saved.most / 4);
  }
}

int deep_carried(int code){
  while (++code < OFFER_CODES){
    if (code == saved.hue) continue;
    if (code < OFFER_TALLY ? is_had(&saved, code) : code < OFFER_TALLIES_END ? saved.worn >> (code - OFFER_TALLY) & 1
        : deep_floor && descent.prices >> (code - OFFER_PRICED) & 1) return code;
  }
  return -1;
}

/* The same run always gets the same ones: they hang on the shaft, on how many landings there were, and on how many
 * were sent back. Others are really others, as long as there are any. */
void deep_offer(int others){
  char weights[OFFER_CODES];
  int all = 0;
  int hooks = descent.prices >> PRICE_DEBT & 1 ? OFFERS - 1 : OFFERS;
  for (int c = 0; c < OFFER_CODES; c++) weights[c] = is_offered(c) ? weight_of(c) : 0;
  for (int c = 0; c < OFFER_CODES; c++) all += weights[c];
  for (int i = 0; i < OFFERS && others; i++){
    int c = offers[i].code;
    if (c < 0 || all <= weights[c]) continue;
    all -= weights[c];
    weights[c] = 0;
  }
  for (int i = 0; i < OFFERS; i++) offers[i].code = -1;
  for (int i = 0; i < hooks && all > 0; i++){
    int at = fate(1000 + descent.picks * 64 + descent.others * 4096 + i, all);
    int c = 0;
    while (at >= weights[c]) at -= weights[c++];
    all -= weights[c];
    weights[c] = 0;
    deep_describe(&offers[i], c);
  }
}

/* Dearer every time. */
int deep_price(void){ return 15 + descent.others * 15; }

/* What one thing more than his choice costs on a landing: more each time he has bought one. */
int deep_price_more(void){ return descent.free ? 0 : 40 + descent.extras * 20; }

void deep_bought(void){
  if (descent.free) descent.free--;
  else descent.extras++;
}

void deep_take(int i){
  int code = offers[i].code;
  offers[i].code = -1;
  if (code >= 0) have(code);
}

int deep_next_rack(void){
  if (descent.racks < 2) return 0;
  descent.racks--;
  descent.picks++;
  deep_offer(0);
  return 1;
}

/* He leaves a landing: with the lift it is one floor further down, otherwise back to the floor he is on. */
void deep_go(int way){
  descent.picks++;
  descent.racks = 0;
  descent.waits = 0;
  int down = deep_landing == LANDING_LIFT;
  deep_landing = 0;
  if (!down) return;
  wager_told();
  descent.free = 0;
  int count = deep_ways();
  if (way >= count) way = 0;
  for (int i = 0; i < count; i++) descent.offered[ways[i].stratum]++;
  descent.before = descent.here.stratum;
  descent.here = ways[way];
  deep_floor++;
  descent.floor = deep_floor;
  wipe();
  look_ahead();
  write_run(deep_floor);
}

/* Words at the end of a text. Returns how long it is then. */
static int add_words(char* text, int n, char* s){
  while (*s) text[n++] = *s++;
  text[n] = 0;
  return n;
}

/* What is said of a way: with a stratum's name before it, and one hall more after it, it is a line of 56 letters. A great
 * one has a name of its own. */
static char* mood_name[11] = {
  "nothing amiss", "high water", "no lamp was lit", "firedamp", "powder", "a crowd", "hardly anybody", "a cold draught", "the lift is above",
  "rising water", "a bad roof"
};
static char* mood_known[11] = {
  "Nothing out of the way is known of it.", "The water has risen there.", "No lamp was ever lit there.", "The air there is full of firedamp.",
  "They kept their powder there.", "It is crowded down there.", "Hardly anything lives there: little harm, and little to burn.", "A cold draught blows there. It eats your flame.",
  "The chain ran out too far there: the lift is above.", "Water comes in from below there. The lift is above.",
  "The roof is bad there. Gravel first, then the rest."
};

static char* great_known[11] = {
  "A great one waits there.", NULL, "A great one waits there, and no lamp was ever lit.", NULL,
  NULL, "A great one waits there, and it is not alone.", NULL, "A great one waits there, in a cold draught that eats your flame.",
  NULL, NULL, "A great one waits there, under a bad roof."
};

char* deep_way(int i){
  static char line[96];
  struct DeepWay* w = &ways[i];
  int n = add_words(line, 0, w->boss ? word_boss[w->stratum] : word_stratum[w->stratum]);
  if (!w->boss || w->mood) n = add_words(line, add_words(line, n, ": "), w->boss && w->mood == MOOD_CROWD ? "not alone" : mood_name[w->mood]);
  if (w->promise != DEEP_NOTHING)
    add_words(line, n, w->promise == DEEP_TAG ? ", more tags" : w->promise == DEEP_HOARD ? ", a hoard" : w->promise == DEEP_SPRING ? ", a second spring" : ", then two tags");
  return line;
}

char* deep_way_tells(int i){ return ways[i].boss ? great_known[ways[i].mood] : mood_known[ways[i].mood]; }

char* deep_way_pays(int i){
  int p = ways[i].promise;
  return p == DEEP_TAG ? "One more rack of tags hangs there." : p == DEEP_HOARD ? "Somebody has hoarded embers there." : p == DEEP_SPRING ? "There is a second warm spring."
         : p == DEEP_TWICE ? "Whoever beats it may take two tags on the landing below." : "";
}

/* ---- A floor ---- */

void deep_map(void){
  copy(land->name, "deep");
  wipe_seen();                       /* the last floor has still been looked at until the picture was dark */
  for (int i = 0; i < PARTS; i++) parts[i] = skin_figure(part_names[i]);
  for (int i = 0; i < 512; i++) marks[i] = 0;
  deep_halls(&styles[play.stratum], (unsigned)descent.here.halls);
}

/* The passage that leads from the rest of each stratum to the door of its hall: the first character of a row of it, that
 * row, and how many there are; none where a gate of the map closes it. Whoever is only there for the great one would go up
 * there and look for it among all that was to be done in the story. */
static unsigned char passage[8][3] = {{0, 0, 0}, {101, 70, 4}, {88, 78, 5}, {0, 0, 0}, {0, 0, 0}, {82, 74, 5}, {0, 0, 0}, {36, 82, 4}};
#define BRICKS_HIGH 2                /* rows */

void deep_bricks(void){
  int x = passage[play.stratum][0];
  int y = passage[play.stratum][1];
  int n = passage[play.stratum][2];
  /* Of the same as what is to the left of it. */
  for (int row = y; row < y + BRICKS_HIGH; row++) for (int col = x; col < x + n; col++) land->grid[row * MAP_W + col] = land_char(x - 1, row);
}

static int boss_down;                /* ticks since the boss of this floor has died */
#define DOWN_FOR 420                 /* of which it takes that many until the landing opens */

char* deep_icon(int thing, int* known){
  if (deep_boss) return NULL;                              /* the map is that of the story */
  *known = thing == deep_promised();
  for (int i = 0; i < stand_count; i++){
    struct Stand* s = &stands[i];
    if (s->thing != thing || (s->used && s->kind != STAND_LIFT)) continue;
    return s->kind == STAND_LIFT ? "gate" : s->kind == STAND_OFFER ? "tally-5" : s->kind == STAND_SPRING ? "flame" : NULL;
  }
  /* A hoard: its first cache stands for all. */
  return *known && !game_done(thing) ? "ember" : NULL;
}

char* deep_aim_name(int thing){
  char* kind = thing < 0 ? "lift" : land->thing[thing].kind;
  return thing_same(kind, "offer") ? "the tags" : thing_same(kind, "spring") ? "the spring" : thing_same(kind, "cache") ? "the hoard" : "the lift";
}

int deep_thing(struct Thing* t, int number){
  int kind = thing_same(t->kind, "cage") ? STAND_CAGE : thing_same(t->kind, "lift") ? STAND_LIFT : thing_same(t->kind, "offer") ? STAND_OFFER
           : thing_same(t->kind, "spring") ? STAND_SPRING : 0;
  if (!kind || stand_count >= STANDS) return kind;
  struct Stand* s = &stands[stand_count++];
  s->kind = kind;
  s->thing = number;
  s->x = t->x;
  s->y = land_floor(t->x, t->y - 16);
  s->used = 0;
  s->timer = 0;
  s->roof = s->y;
  while (s->roof > WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(s->x, s->roof - 1)))) s->roof--;
  return 1;
}

/* ---- Water that rises ---- */

#define RISE_WAITS 540               /* ticks before it begins, */
#define RISES 13                     /* and for each row of cells */
#define RISE_STOPS 26                /* so far below the lift it stops, cells */
static int water_row;                /* the next row that fills */
static int water_top;                /* and the last one */

/* It begins in the lowest hollow, and spares the hall with the lift. */
static void water_begins(void){
  water_top = 0;
  for (int i = 0; i < stand_count; i++) if (stands[i].kind == STAND_LIFT) water_top = stands[i].y + RISE_STOPS;
  water_row = world->height - WORLD_RIM - 1;
  for (int open = 0; water_row > water_top; water_row -= 4){
    for (int x = WORLD_RIM; x < land->width * TILE; x += 8) open |= CELL_MAT(world_at(x, water_row)) == AIR;
    if (open) break;
  }
}

/* One row more: what is air there is water. */
static void water_rises(void){
  if (water_row <= water_top || play.time < RISE_WAITS || play.time % RISES) return;
  scene_edit(EDIT_SWAP, WORLD_RIM, water_row, land->width * TILE - 2 * WORLD_RIM, 1, AIR | WATER << 6);
  if (play.time / RISES % 24 == 0) sound_play(SFX_VALVE, 90, 150);
  water_row--;
}

/* ---- A roof that comes down ---- */

/* A piece of it near Wick: gravel trickles where it is loose, and then it falls. */
struct Fall {
  int time;                          /* ticks until it does; -1: it falls; 0: there is none */
  int x;
  int y;
  int vy;
  int angle;
  int spin;
};
#define FALLS 3
static struct Fall falls[FALLS];
static int next_fall;                /* ticks */
#define FALL_WARNS 46
#define FALL_EVERY 60                /* from one to the next, and up to twice that, */
#define FALL_FEWER 30                /* and so much more where a great one has to be watched as well; */
#define FALL_AGAIN 9                 /* until another place is tried where there was no such roof */
#define FALL_NEAR 60                 /* cells to each side of Wick, */
#define FALL_HIGH 120                /* and at most so far above him, */
#define FALL_LOW 24                  /* and not nearer than that */
#define FALL_HALF 8                  /* cells */
#define FALL_HARM 9
#define FALL_BREAKS 170              /* force, see edit.h */

/* Somewhere above him it becomes loose, if it is stone or coal there, and high enough for him to see it come. The roof of
 * a great one's hall is far above the picture: there it comes from the upper edge. Tells whether there was such a place. */
static int roof_loosens(struct Fall* f){
  f->x = wick.x + wick.vx * 24 + num_spread(FALL_NEAR << 8);
  int up = grip_ray(f->x, wick.y, 0, -256, FALL_HIGH);
  int edge = (scene->view.y - FALL_HALF - 4) << 8;
  f->y = up < 0 && deep_boss ? edge : wick.y - up;
  if ((up < 0 && !deep_boss) || wick.y - f->y < FALL_LOW << 8) return 0;
  int mat = CELL_MAT(world_at(f->x >> 8, (f->y >> 8) - 3));
  if (up >= 0 && mat != ROCK && mat != COAL && mat != DIRT && mat != BRICK) return 0;
  f->time = FALL_WARNS;
  f->vy = 0;
  f->angle = 0;
  f->spin = num_spread(1100);
  return 1;
}

/* One tick of a piece that is loose or falls. */
static void roof_falls(struct Fall* f){
  if (f->time > 1){
    f->time--;
    if (f->time % 3 == 0) spark_carry(f->x + num_spread(1700), f->y + 500, num_spread(50), 300 + num_random(500), CELL(RUBBLE, COL_RUBBLE));
    if (f->time % 9 == 0) spark_cloud(f->x + num_spread(1200), f->y + 900, 0, 420, 1500, 40, SKIN_STONE);
    if (f->time == FALL_WARNS - 1) sound_play(SFX_CRUMBLE, 150, 330);
    return;
  }
  if (f->time == 1){
    if (grip_firm(f->x, f->y - (3 << 8))) scene_edit(EDIT_BLAST, f->x >> 8, (f->y >> 8) - 1, FALL_HALF, FALL_BREAKS, HUE_CARBON);
    f->y += (FALL_HALF + 2) << 8;
    f->time = -1;
    sound_play(SFX_CRUMBLE, 200, 230);
  }
  f->vy = num_min(f->vy + 40, 1700);
  f->y += f->vy;
  f->angle += f->spin;
  if (!beast_strike(f->x, f->y, (FALL_HALF + 1) << 8, FALL_HARM) && !grip_firm(f->x, f->y + (FALL_HALF << 8))) return;
  f->time = 0;
  beast_harm_around(f->x, f->y, (FALL_HALF + 6) << 8, 24, HUE_CARBON);
  scene_edit(EDIT_POUR, f->x >> 8, (f->y >> 8) + 2, 6, RUBBLE, 170);
  for (int side = -1; side <= 1; side += 2) spark_cloud(f->x + side * 1500, f->y + 1100, side * 520, -90, 2300, 44, SKIN_STONE);
  for (int i = 0; i < 9; i++) spark_carry(f->x + num_spread(1800), f->y, num_spread(800), -300 - num_random(800), CELL(RUBBLE, COL_RUBBLE));
  sound_play(SFX_CRUMBLE, 240, 190 + num_random(60));
  if (game_near(f->x, f->y, 0)) game_shake(500);
}

/* All of them, one tick; and now and then the next. */
static void roof_tick(void){
  struct Fall* idle = NULL;
  for (int i = 0; i < FALLS; i++){
    if (falls[i].time) roof_falls(&falls[i]);
    else idle = &falls[i];
  }
  if (play.died || !idle || --next_fall > 0) return;
  int every = deep_boss ? FALL_EVERY + FALL_FEWER : FALL_EVERY;
  next_fall = roof_loosens(idle) ? every + num_random(every) : FALL_AGAIN;
}

/* A block of stone as it falls, with edges that show how it turns. */
static void draw_fall(struct Fall* f){
  skin_open();
  skin_ball(f->x, f->y, FALL_HALF * 230, SKIN_STONE);
  for (int k = 0; k < 5; k++){
    int at = f->angle / 256 + k * TURN / 5;
    int far = (FALL_HALF - 3 + (k & 1) * 2) << 8;
    skin_ball(f->x + (num_cos(at) * far >> 12), f->y + (num_sin(at) * far >> 12), 900 + (k * 5 % 3) * 160, k == 2 ? SKIN_COAL : SKIN_STONE);
  }
  skin_close(0);
}

/* ---- A great one that is not alone ---- */

/* Somebody who lives in its stratum comes to its aid, again and again, to one side of Wick: where it will come out the dark
 * gathers first, as it does for the waves of a fight behind bars (thing.c). */
#define AID_FIRST 300                /* ticks from the beginning of the fight, */
#define AID_EVERY 540                /* and from one to the next; */
#define AID_BATS 240                 /* bats come more often: one spit is enough for each, but they get whoever stays where he
                                        is, in the middle of the track as well */
#define AID_AGAIN 20                 /* or until another place is tried where there was no room */
#define AID_GATHERS 40               /* so many of them it can be seen to come */
#define AID_MOST 3                   /* of them at a time */
#define AID_NEAR 70                  /* cells from Wick, */
#define AID_FAR 130                  /* and at most so many; */
#define AID_HIGH 44                  /* so high above him those that fly */
static char* aids[8] = {"", "sootbat", "moth", "crab", "snowdrift", "kettle", "salter", "gloomling"};
static int next_aid;                 /* ticks of the fight */
static int aid_x;                    /* cells: where the next one comes out, 0 while that is not known */
static int aid_y;

/* Finds a place for it: in the hall, and either in the air or on a floor. Returns whether there was one. */
static int aid_finds(void){
  int x = (wick.x >> 8) + (num_random(2) ? 1 : -1) * (AID_NEAR + num_random(AID_FAR - AID_NEAR));
  int y = (wick.y >> 8) - (play.stratum <= 2 ? AID_HIGH : 8);
  if (x < play.arena[0] + 24 || x > play.arena[2] - 24 || grip_firm(x << 8, y << 8)) return 0;
  if (play.stratum > 2){
    int down = grip_ray(x << 8, y << 8, 0, 256, 90);
    if (down < 0) return 0;
    y += (down >> 8) - 9;
  }
  if (IS_LIQUID(CELL_MAT(world_at(x, y)))) return 0;
  aid_x = x;
  aid_y = y;
  return 1;
}

/* One tick of the fight. */
static void aid_tick(void){
  char* name = aids[play.stratum];
  /* The dark clings to them, so that they can be told from what else is in the hall, and seen in front of dark walls. */
  for (int i = 0; i < BEASTS && play.time % 5 == 0; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && b->hunts) spark_add(SPARK_GLINT, b->x + num_spread(1500), b->y + num_spread(1500), 0, -60, 20, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
  }
  if (--next_aid > AID_GATHERS) return;
  if (!aid_x){
    int here = 0;
    for (int i = 0; i < BEASTS; i++) here += beasts[i].kind && thing_same(beasts[i].kind->name, name);
    if (here >= AID_MOST || !aid_finds()){
      next_aid = AID_GATHERS + AID_AGAIN;
      return;
    }
    sound_play(SFX_SLURP, 150, 200 + num_random(60));
  }
  int a = num_random(TURN);
  int d = 400 + next_aid * 26;
  spark_add(SPARK_DUST, (aid_x << 8) + num_cos(a) * d / 1024, (aid_y << 8) + num_sin(a) * d / 1024, -num_cos(a) / 28, -num_sin(a) / 28, 22, skin_mix(34, 26, 52, 0), 2);
  if (next_aid % 3 == 0) spark_add(SPARK_GLINT, (aid_x << 8) + num_spread(900), (aid_y << 8) + num_spread(900), 0, 0, 14, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
  if (next_aid > 0) return;
  struct Beast* b = beast_spawn(name, aid_x << 8, aid_y << 8);
  if (b){
    b->hunts = 1;
    deep_came(b);
    spark_burst(SPARK_DUST, b->x, b->y, 16, 700, 0, -80, 34, skin_mix(40, 32, 60, 0), 2);
  }
  aid_x = 0;
  next_aid = play.stratum == 1 ? AID_BATS : AID_EVERY;
}

/* How high above its place a cage is, 1/256 cells: it slows down as it comes. */
static int cage_above(struct Stand* s){
  return s->kind == STAND_CAGE && riding ? ride_from * 256 * riding / RIDE * riding / RIDE : 0;
}

/* Put Wick into the cage: its head in the gate, its tail up along the left jamb, or
 * it would stick out behind. */
static void sit(struct Stand* s){
  int foot = (s->y << 8) - cage_above(s);
  int x = (s->x - 3) << 8;
  int y = foot - 6 * 256;
  hero_place(&wick, x, y);
  wick.mode = HERO_HOLDS;
  for (int i = SIT; i < TRAIL; i++){
    int at = -i & (TRAIL - 1);
    int up = i - SIT;                /* cells since the corner */
    int turn = num_min(up, 4);
    wick.trail_x[at] = x - (SIT << 8) - num_min(up, 2) * 160;
    wick.trail_y[at] = y - num_max(up - 1, 0) * 256;
    wick.trail_nx[at] = turn * 64;
    wick.trail_ny[at] = turn * 64 - 256;
  }
}

void deep_enter(void){
  boss_down = 0;
  riding = 0;
  wager_enter();
  for (int i = 0; i < FALLS; i++) falls[i].time = 0;
  next_fall = 2 * FALL_EVERY;
  next_aid = AID_FIRST;
  aid_x = 0;
  /* A run that was left on a landing goes on there: he does not come down to this floor again, and nothing is said of it. */
  if (deep_landing){
    play.held = 1;
    return;
  }
  if (deep_boss) return;
  if (deep_mood == MOOD_RISING) water_begins();
  for (int i = 0; i < stand_count; i++){
    if (stands[i].kind != STAND_CAGE) continue;
    ride_from = num_clamp(stands[i].y - stands[i].roof - CAGE_H - 4, 0, 90);
    riding = RIDE;
    play.held = 1;
  }
}

/* The cage comes down, and lets go of Wick at the bottom. The air of the shaft rushes past it, asked for as loud as the
 * cage is fast; the wind glides after that (0.8 s), so it swells during the ride and settles within a second and a half
 * after the landing. With 60 and 150 it stood about 10 dB under the music of a floor's beginning; these give it 2 to
 * 4 dB more. */
#define RIDE_AIR 100                 /* nearness of the wind at the bottom, */
#define RIDE_RUSH 156                /* and so much more at the top */
static void ride(void){
  struct Stand* s = stands;
  while (s->kind != STAND_CAGE) s++;
  riding--;
  sit(s);
  if (riding){
    sound_loop(LOOP_WIND, RIDE_AIR + RIDE_RUSH * riding / RIDE);
    return;
  }
  play.held = 0;
  sound_play(SFX_LAND, 230, 150);
  game_shake(500);
  for (int i = -1; i <= 1; i += 2) spark_burst(SPARK_DUST, (s->x + i * 17) << 8, (s->y - 2) << 8, 7, 300, i * 160, -60, 26, skin_mix(120, 112, 104, 0), 1);
  /* On the first floor nothing is out of the way: there is room for what he has got with him. */
  char* kit = deep_floor == 1 ? wager_kit("With you: ") : NULL;
  if (kit) game_note(kit);
}

/* Cells from the hero to one of them. */
static int away(struct Stand* s, int up){
  return num_length(num_clamp((wick.x >> 8) - s->x, -2000, 2000), num_clamp((wick.y >> 8) - (s->y - up), -2000, 2000));
}

/* The lift or the offer that Wick is close enough to for E, or NULL. */
static struct Stand* near_stand(void){
  if (play.held || play.died || play.ember) return NULL;
  for (int i = 0; i < stand_count; i++){
    struct Stand* s = &stands[i];
    if ((s->kind == STAND_LIFT || (s->kind == STAND_OFFER && !s->used)) && away(s, 14) < 32) return s;
  }
  return NULL;
}

char* deep_can(int* x, int* y){
  struct Stand* s = deep_floor ? near_stand() : NULL;
  if (!s) return NULL;
  *x = s->x << 8;
  *y = (s->y - (s->kind == STAND_LIFT ? CAGE_H : RACK_H)) << 8;
  return "E";
}

int deep_use(void){
  struct Stand* s = deep_floor ? near_stand() : NULL;
  if (!s) return 0;
  s->used = 1;
  if (s->kind == STAND_LIFT) wager_leaves();
  deep_landing = s->kind == STAND_LIFT ? LANDING_LIFT : LANDING_PLACE;
  return 1;
}

#define COLD_HALL 2                  /* so many times as long the air of a cold hall takes for a point as that of a cold floor */
void deep_tick(void){
  if (riding) ride();
  wager_tick();
  /* Thin air: a point less every so many ticks, but nobody dies of it alone. */
  int over = deep_boss && saved.lamps[play.stratum] & LIT_BOSS;                /* the great one of this floor is dead */
  if (deep_mood == MOOD_RISING && !play.held) water_rises();
  if (deep_mood == MOOD_FALLING && !play.held && !over) roof_tick();
  if (deep_boss && deep_mood == MOOD_CROWD && thing_boss >= 0 && !play.held && !play.died) aid_tick();
  int every = num_max(110 - deep_floor * 3, 46);
  if (deep_mood == MOOD_COLD) every = every * 5 / 8;
  if (deep_boss) every = deep_mood == MOOD_COLD ? every * COLD_HALL : 0;       /* the halls have air of their own */
  if (descent.prices >> PRICE_THIRST & 1) every /= 2;
  if (every && !over && !play.held && !play.died && !play.ember && !play.warm && play.time % every == 0 && play.flame > 6 * 16) play.flame -= 16;
  for (int i = 0; i < stand_count; i++){
    struct Stand* s = &stands[i];
    s->timer++;
    /* The lamp of the lift burns, and an ember that has got so far needs nothing more. */
    if (s->kind == STAND_LIFT && play.ember && away(s, 14) < 28){
      flame_gain(12);
      if (!play.ember) descent.counts[COUNT_LIFTED]++;
    }
    if (s->kind != STAND_SPRING) continue;
    int fx = s->x << 8;
    int fy = (s->y - 6) << 8;
    if (!s->used && game_near(fx, fy, 0) && s->timer % 3 == 0) spark_fire(SPARK_EMBER, fx + num_spread(1800), fy, 1, 200, 0, -260, HUE_CARBON);
    if (s->used || away(s, 10) > 24 || play.died) continue;
    s->used = 1;
    wager_spring();
    flame_gain(1000);
    game_flash(60);
    sound_play(SFX_REVIVE, 220, 256);
    spark_fire(SPARK_SPARK, fx, fy, 60, 1500, 0, -300, HUE_CARBON);
  }
  /* Its last scene is played to the end. */
  if (over && !play.held && ++boss_down == DOWN_FOR && !play.died){
    descent.bosses++;
    descent.bouts[play.stratum]++;
    descent.free = descent.here.promise == DEEP_TWICE;
    wager_beat();
    wager_leaves();
    deep_landing = LANDING_LIFT;
  }
}

void deep_stay(int ticks){
  boss_down = num_min(boss_down, DOWN_FOR - ticks);
}

/* The cage at the foot of a floor, and that of the lift, on their chains. The part
 * of it that is in front of Wick comes later. */
static void draw_cage(struct Stand* s){
  int x = s->x << 8;
  int y = (s->y << 8) - cage_above(s);
  int from = num_max(s->roof << 8, y - 200 * 256);
  int k = 0;
  skin_open();
  skin_limb(x, from, 200, x, y - CAGE_H * 256, 200, SKIN_COAL);
  for (int link = y - (CAGE_H + 2) * 256; link > from; link -= 4 * 256) {
    skin_ball(x, link, k ? 300 : 430, k ? SKIN_IRON : SKIN_BRASS);
    k = 1 - k;
  }
  skin_layer = 2;
  skin_part(parts[PART_CAGE], x, y, 0, 0, 256, 256);
  skin_close(0);
  if (s->kind == STAND_LIFT) fire_lamp(x, y - 26 * 256, 30, HUE_CARBON, 1200);
}

/* Three brass checks on hooks, as at the board where the shift hung its tags. */
static void draw_offer(struct Stand* s){
  static signed char hook_x[3] = {-10, 0, 10};
  static signed char hook_y[3] = {-27, -30, -27};
  int x = s->x << 8;
  int y = s->y << 8;
  skin_open();
  skin_part(parts[PART_RACK], x, y, 0, 0, 256, 256);
  skin_layer = 2;
  for (int k = 0; k < 3 && !s->used; k++) skin_part(parts[PART_BRASS], x + hook_x[k] * 256, y + hook_y[k] * 256, num_sin(play.time * 9 + k * 300) >> 6 & (TURN - 1), 0, 256, 256);
  skin_close(0);
  if (!s->used) fire_lamp(x, y - 20 * 256, 24, HUE_SODIUM, 1000);
}

void deep_draw(void){
  for (int i = 0; i < stand_count; i++){
    struct Stand* s = &stands[i];
    int x = s->x << 8;
    int y = s->y << 8;
    if (!game_near(x, y, 60)) continue;
    if (s->kind == STAND_CAGE || s->kind == STAND_LIFT) draw_cage(s);
    if (s->kind == STAND_OFFER) draw_offer(s);
    if (s->kind != STAND_SPRING) continue;
    skin_open();
    skin_part(parts[PART_SPRING], x, y, 0, 0, 256, 256);
    skin_close(0);
    if (!s->used) fire_lamp(x, y - 8 * 256, 44, HUE_CARBON, 1700 + num_random(200));
  }
}

/* The bars of the cages, which are in front of Wick, and the marks over enemies that
 * have one. */
void deep_draw_front(void){
  static unsigned char mark_hues[5] = {0, HUE_STRONTIUM, HUE_SODIUM, HUE_CARBON, HUE_COPPER};
  /* The stones would not be seen behind a great one. */
  for (int i = 0; i < FALLS; i++) if (falls[i].time < 0 && game_near(falls[i].x, falls[i].y, 12)) draw_fall(&falls[i]);
  for (int i = 0; i < stand_count; i++){
    struct Stand* s = &stands[i];
    if ((s->kind != STAND_CAGE && s->kind != STAND_LIFT) || !game_near(s->x << 8, s->y << 8, 60)) continue;
    skin_open();
    skin_part(parts[PART_FRONT], s->x << 8, (s->y << 8) - cage_above(s), 0, 0, 256, 256);
    skin_close(0);
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || !b->mark || !game_near(b->x, b->y, 20)) continue;
    int hue = mark_hues[b->mark];
    int y = b->y - b->kind->radius - (12 << 8) + (num_sin(b->age * 10) >> 4);
    skin_open();
    skin_part(parts[PART_MARK + b->mark - 1], b->x, y, 0, 0, 256, 256);
    skin_tint = fire_tint(hue);
    skin_close(0);
    fire_lamp(b->x, b->y, 13, hue, 620);
    if (b->age % 5 == 0) spark_fire(SPARK_GLINT, b->x + num_spread(b->kind->radius), b->y + num_spread(b->kind->radius), 1, 120, 0, -90, hue);
  }
}
