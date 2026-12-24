/* Learning by doing; see teach.h. */
#include "plat.h"
#include "num.h"
#include "scene.h"
#include "hud.h"
#include "game.h"
#include "beast.h"
#include "thing.h"
#include "teach.h"

/* ---- Keys ---- */

/* How the caps of a set are pressed, in a beat of BEAT ticks. */
#define PRESS_TURNS 0                /* one after the other */
#define PRESS_WITH 1                 /* the last one while the first is held */
#define PRESS_LONG 2                 /* for as long as it takes */
#define PRESS_TWICE 3
#define BEAT 72
#define PRESSED 13                   /* ticks that a finger stays on a key */

/* What is to be seen for each of KEYS_: the caps, see hud_keys, by where his hands are (teach_hands). */
struct Act {
  char* arrows;                      /* HANDS_ARROWS */
  char* letters;                     /* HANDS_LETTERS */
  char* mouse;                       /* HANDS_MOUSE */
  int how;                           /* PRESS_ */
};
static struct Act acts[15] = {     /* KEYS_ALL */
  {"< >", "A D", "A D", PRESS_TURNS},
  {"SPACE", "SPACE", "SPACE", PRESS_TURNS},
  {"X", "J", "(", PRESS_TURNS},
  {"^ X", "W J", "(", PRESS_WITH},
  {"SHIFT", "SHIFT", "SHIFT", PRESS_LONG},
  {"R", "U I", "=", PRESS_TURNS},
  {"C", "K", ")", PRESS_TURNS},
  {"F", "O", "F", PRESS_TURNS},
  {"V", "L", "V", PRESS_TURNS},
  {"^ V", "W L", "W V", PRESS_WITH},
  {"SPACE", "SPACE", "SPACE", PRESS_TWICE},
  {"SPACE", "SPACE", "SPACE", PRESS_LONG},
  {"v", "S", "S", PRESS_LONG},
  {"M", "M", "M", PRESS_TURNS},
  {"TAB", "TAB", "TAB", PRESS_TURNS}
};
#define HANDS_ARROWS 0
#define HANDS_LETTERS 1
#define HANDS_MOUSE 2
static int hands;

static int now = -1;                 /* which of them is there, or -1, */
static int left;                     /* for so many ticks more, */
static int age;                      /* since when, */
static int asked;                    /* the tick in which somebody has said last that it is of use, */
static int in_fight;                 /* and whether that was in the middle of a fight behind bars */
#define GOES 14                      /* ticks for which they are still there once he has done it */

/* The last word of saved.tubes has room for a bit each: Marl has far fewer lines than the four could count. */
#define KNOWN saved.tubes[3]

int teach_done(int which){ return KNOWN >> which & 1; }

/* Nobody has to hear of keys for what he does not have. */
static int has(int which){
  switch (which){
  case KEYS_SALT: return (saved.salts & (saved.salts - 1)) != 0;
  case KEYS_SPECIAL: return saved.forms != 0;
  case KEYS_FORM: return (saved.forms & (saved.forms - 1)) != 0;
  case KEYS_DASH:
  case KEYS_DASH_UP: return HAS_GIFT(GIFT_DASH) != 0;
  case KEYS_PUFF: return HAS_GIFT(GIFT_PUFF) != 0;
  case KEYS_SAIL: return HAS_GIFT(GIFT_SAIL) != 0;
  }
  return 1;
}

/* Is Wick shut in with somebody? Then whatever has been of use outside waits until that is over. */
static int fights(void){ return thing_boss >= 0 || thing_left(); }
static int waits(void){ return !in_fight && fights(); }

/* Holding on does something only for him who is on a wall or under a roof: the cap for it waits until he is there again. */
static int idles(void){ return now == KEYS_HOLD && (wick.mode != HERO_HOLDS || wick.ny < -170); }

void teach_keys(int which, int ticks){
  if ((unsigned)which >= KEYS_ALL || teach_done(which) || !has(which) || play.stratum == STRATUM_TITLE || play.stratum == STRATUM_CRUCIBLE) return;
  if (now >= 0 && now != which && asked == play.time) return;                /* of two at once the first one goes first */
  if (now != which){
    age = 0;
    left = 0;
  }
  now = which;
  asked = play.time;
  in_fight = fights();
  left = num_max(left, ticks);
}

void teach_did(int which){
  if (!has(which)) return;
  KNOWN |= 1 << which;
  if (now == which) left = num_min(left, GOES);
}

void teach_hands(int arrows, int letters, int mouse){
  if (arrows != letters) hands = arrows ? HANDS_ARROWS : mouse ? HANDS_MOUSE : HANDS_LETTERS;
}

char* teach_caps(int which){
  struct Act* a = &acts[which];
  return hands == HANDS_ARROWS ? a->arrows : hands == HANDS_LETTERS ? a->letters : a->mouse;
}

int teach_pressed(int which, int ticks){
  int how = acts[which].how;
  int t = ticks % BEAT;
  if (how == PRESS_TURNS) return t < PRESSED ? 1 : t >= BEAT / 2 && t < BEAT / 2 + PRESSED ? 2 : 0;
  if (how == PRESS_WITH) return (t < BEAT * 2 / 3) | (t >= BEAT / 4 && t < BEAT / 4 + PRESSED) << 1;
  if (how == PRESS_LONG) return t < BEAT * 2 / 3;
  return t < PRESSED || (t >= PRESSED * 2 && t < PRESSED * 3);
}

/* ---- Creatures ---- */

#define DEAR 90                      /* points of flame that a kind has to cost, or as many as eighteen spits in vain count, */
#define OUT_COSTS 40                 /* and so much more if it was the end of him */
static short cost[KINDS];            /* what each has cost him since the program began */
static struct Kind* last;            /* the one that did it last */
static struct Kind* owed;            /* he has a line to read about this one */

/* Has he put one of that kind out before? The saved game knows. */
static int is_known(struct Kind* k){ return saved.met[k->number >> 5] >> (k->number & 31) & 1; }

void teach_costs(struct Kind* k, int points){
  if (!k->line || k->flags & KIND_BOSS || is_known(k)) return;
  last = k;
  cost[k->number] += points;
  if (cost[k->number] >= DEAR) owed = k;
}

void teach_beaten(struct Kind* k){
  saved.met[k->number >> 5] |= 1 << (k->number & 31);
  if (owed == k) owed = NULL;
  if (last == k) last = NULL;
}

void teach_out(void){
  if (last) teach_costs(last, OUT_COSTS);
}

void teach_forget(void){
  for (int i = 0; i < KINDS; i++) cost[i] = 0;
  last = NULL;
  owed = NULL;
  now = -1;
  left = 0;
}

/* ---- */

#define CALM 90                      /* ticks after the last blow */
void teach_tick(void){
  static int ran;                    /* ticks for which he has run */
  age++;
  if (left && !waits() && !idles() && --left == 0) now = -1;
  if (wick.run) ran++;
  if (ran > 40) teach_did(KEYS_RUN);
  if (!owed || play.fight < CALM || play.held || play.died || play.ember || thing_boss >= 0 || thing_left()) return;
  if (game_reading() || game_noted() || game_speaks()) return;
  game_teach(owed->line);
  teach_beaten(owed);
}

#define OVER_WICK 60                 /* screen pixels between his middle and that of the caps, */
#define UNDER_WICK 52                /* also where there is no room over him */
#define HIGHEST 92                   /* the lantern and what is beside it is above that */
#define BESIDE_X 98                  /* the middle of the cap beside the special's icon */
#define BESIDE_Y 34
int teach_shows(void){
  if (now < 0 || play.held || play.died || waits() || idles()) return 0;
  return now == KEYS_FORM && !play.ember ? TEACH_BESIDE : TEACH_OVER;
}

void teach_draw(void){
  int shows = teach_shows();
  if (!shows) return;
  if (shows == TEACH_BESIDE){
    hud_keys(PLACE_KEYS + 1, teach_caps(now), BESIDE_X, BESIDE_Y, teach_pressed(now, age));
    return;
  }
  int x = (wick.x - (scene->view.x << 8)) >> 7;
  int y = (wick.y - (scene->view.y << 8)) >> 7;
  /* They come up from him, and hang there. */
  int rises = num_max(8 - age, 0);
  y = y - OVER_WICK < HIGHEST ? y + UNDER_WICK : y - OVER_WICK;
  hud_keys(PLACE_KEYS, teach_caps(now), num_clamp(x, 60, SCREEN_W * 2 - 60), y + rises * 2, teach_pressed(now, age));
}
