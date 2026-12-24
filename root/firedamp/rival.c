/* The great ones, once more; see rival.h. Main process. */
#include "plat.h"
#include "num.h"
#include "game.h"
#include "strata.h"
#include "save.h"
#include "deep.h"
#include "rival.h"

#define WON_STAYS 330                /* ticks from a victory to what comes next */

static struct Saved* kept;           /* the story's, while one of them is fought */
int rival_on;
int rival_row;
int rival_over;
int rival_first;
static int met;                      /* it has appeared: the clock runs */
static int clock;                    /* ticks of this fight */
static int before;                   /* and of those before it in a row */
static int flame;                    /* what the last fight in a row has left of it, 0 for a new fire */
static int since;                    /* ticks since the victory */

int rival_init(void){
  kept = (struct Saved*)plat_shared_pages(sizeof(struct Saved));
  return kept ? 0 : -1;
}

int rival_best(int stratum){ return rival_on ? kept->fights[stratum] : saved.fights[stratum]; }

int rival_known(int stratum){
  if (stratum) return rival_best(stratum) > 0;
  for (int s = 1; s <= STRATUM_LAST; s++) if (!rival_best(s)) return 0;
  return 1;
}

int rival_time(void){ return before + clock; }

/* Note a victory in so many ticks. Returns whether nobody was faster. */
static int note(struct Saved* s, int which, int ticks){
  int* best = s->fights + which;
  if (*best && *best <= ticks) return 0;
  *best = ticks;
  return 1;
}

/* Everything as it was before the first fight with the one of this stratum, but for
 * the tags: those that are worn in the story. The salt, the form and the gift that lie
 * in the stratum itself he had found by then, and one of its hearts; its hearth, which
 * makes the fire hotter, was still ahead. */
static void prepare(int stratum){
  save_equip(stratum + 1);
  saved.stratum = stratum;
  saved.heat = stratum - 1;
  saved.tallies = kept->tallies;
  saved.worn = kept->worn;
  saved.ring = kept->ring;
  deep_boss = 1;
  rival_on = stratum;
  rival_over = 0;
  rival_first = 0;
  met = 0;
  clock = 0;
  since = 0;
}

void rival_begin(int stratum, int row){
  if (!rival_on) save_copy(kept, &saved);
  rival_row = row;
  before = 0;
  flame = 0;
  prepare(row ? 1 : stratum);
}

void rival_end(void){
  if (!rival_on) return;
  save_settings(kept, &saved);
  save_copy(&saved, kept);
  rival_on = 0;
  deep_boss = 0;
  save_write();
}

void rival_enter(void){ if (rival_on && flame) play.flame = num_min(flame + game_most() / 2, game_most()); }

void rival_met(void){
  met = 1;
  clock = 0;
}

void rival_beat(void){
  if (!met) return;
  met = 0;
  if (!rival_on){
    /* In the deep shaft Wick has other means. */
    if (!deep_floor) note(&saved, play.stratum, num_max(clock, 1));
    return;
  }
  rival_first = note(kept, rival_on, num_max(clock, 1));
  before += clock;
  clock = 0;
  if (rival_row && rival_on == STRATUM_LAST) rival_first = note(kept, 0, before);
  rival_over = RIVAL_WON;
}

void rival_tick(void){
  if (met && !play.held) clock++;
  /* The last scene of who has lost is played to the end. */
  if (rival_over != RIVAL_WON || play.died || play.held || ++since != WON_STAYS) return;
  if (!rival_row || rival_on == STRATUM_LAST){
    game_rivals();
    return;
  }
  flame = play.flame;
  prepare(rival_on + 1);
  game_start(rival_on, -1);
}
