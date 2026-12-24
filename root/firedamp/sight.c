/* Things to look at; see sight.h. Main process. */
#include "plat.h"
#include "num.h"
#include "land.h"
#include "sound.h"
#include "thing.h"
#include "crucible.h"
#include "game.h"
#include "sight.h"

/* One of them in the present world. */
struct Sight {
  short x;                           /* its middle, cells */
  short y;
  short w;
  short h;
  char* text;                        /* NULL if there is nothing to tell for now */
  int told;                          /* since this world was built */
  int thing;                         /* of the map: when that is done there is nothing left to tell about it */
  int changes;                       /* unless the stratum says what it tells */
  int after;                         /* nothing to tell before the great one of the stratum has been overcome */
};
#define SIGHTS 80
static struct Sight sights[SIGHTS];
static int sight_count;

/* Is it a stamp of the look? */
static int is_stamp(struct Thing* t){
  return thing_same(t->kind, "wall") || thing_same(t->kind, "hang") || thing_same(t->kind, "stamp") || thing_same(t->kind, "stampm");
}

/* The name under which the map tells about it: that of a stamp or a creature, that which a mere spot has been given, and
 * of all others their kind. */
static char* name_of(struct Thing* t){
  return is_stamp(t) || thing_same(t->kind, "foe") || thing_same(t->kind, "spot") ? t->word : t->kind;
}

#define PLAIN_W 28                   /* cells: the size of what is no stamp, and no spot with a size of its own */
#define PLAIN_H 76
void sight_enter(void){
  sight_count = 0;
  if (crucible_on) return;
  for (int i = 0; i < land->things && sight_count < SIGHTS; i++){
    struct Thing* t = &land->thing[i];
    char* name = name_of(t);
    if (!land_says(name, 0)) continue;
    int stamp = is_stamp(t) ? look_stamp_number(game_look, name) : -1;
    if (stamp < 0 && is_stamp(t)) continue;
    int nth = 0;
    for (int k = 0; k < i; k++) if (thing_same(name_of(&land->thing[k]), name)) nth++;
    struct Sight* s = &sights[sight_count++];
    s->x = t->x;
    int sized = thing_same(t->kind, "spot") && t->value;
    s->w = stamp >= 0 ? LOOK_STAMP(game_look, stamp)->w : sized ? t->value : PLAIN_W;
    s->h = stamp >= 0 ? LOOK_STAMP(game_look, stamp)->h : sized ? t->more : PLAIN_H;
    /* The map gives the middle of what is on the wall, and for the other stamps a place close to where they stand or hang. */
    s->y = stamp < 0 || thing_same(t->kind, "wall") ? t->y :
           thing_same(t->kind, "hang") ? t->y - (TILE >> 1) + (s->h >> 1) : t->y + (TILE >> 1) - (s->h >> 1);
    /* Where there are several lines about something, one place after the other has the next of them. */
    s->text = land_says(name, nth);
    s->told = 0;
    s->thing = i;
    s->changes = 0;
    s->after = thing_same(name, "after");
  }
}

void sight_says(int thing, char* text){
  for (int i = 0; i < sight_count; i++){
    if (sights[i].thing != thing) continue;
    sights[i].text = text;
    sights[i].told = 0;
    sights[i].changes = 1;
  }
}

void sight_stands(char* name, int x, int y){
  for (int i = 0; i < sight_count; i++){
    if (!thing_same(name_of(&land->thing[sights[i].thing]), name)) continue;
    sights[i].x = x;
    sights[i].y = y;
  }
}

/* The one that Wick is beside or below, or -1. If there are several it is the nearest of those that have not been told yet,
 * and only then the nearest. */
#define BESIDE 16                    /* cells beyond its edges to the left and right, */
#define BELOW 56                     /* below it, */
#define ABOVE 14                     /* and above */
#define KNOWN 4096                   /* as much farther away is what has been told: more than any place is from another */
static int beside(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int best = -1;
  int least = 2 * KNOWN;
  int won = saved.lamps[play.stratum] & LIT_BOSS;
  for (int i = 0; i < sight_count; i++){
    struct Sight* s = &sights[i];
    int dx = num_abs(x - s->x);
    int dy = y - s->y;
    int far = dx + num_abs(dy) + (s->told ? KNOWN : 0);
    if (dx > (s->w >> 1) + BESIDE || dy > (s->h >> 1) + BELOW || dy < -(s->h >> 1) - ABOVE || far >= least || !s->text || (!s->changes && game_done(s->thing)) || (s->after && !won)) continue;
    best = i;
    least = far;
  }
  return best;
}

#define PEACE 200                    /* and since anybody was about to fight */
#define OVERHEAD 40                  /* cells above him, or to his side, at which the words are at most: some of these are large */
char* sight_offer(int* x, int* y){
  /* While Marl speaks there is enough to read. */
  if (play.still < THING_PONDERS || play.fight < PEACE || play.held || play.died || play.ember || game_speaks()) return NULL;
  int i = beside();
  if (i < 0 || sights[i].told) return NULL;
  *x = num_clamp(sights[i].x << 8, wick.x - (OVERHEAD << 8), wick.x + (OVERHEAD << 8));
  *y = num_max((sights[i].y - (sights[i].h >> 1)) << 8, wick.y - (OVERHEAD << 8));
  return "E";
}

int sight_use(void){
  /* Nobody reads in the middle of a fight, or while Marl speaks, even if he has hit that key. */
  int i = play.held || play.died || play.fight < PEACE || game_speaks() ? -1 : beside();
  if (i < 0) return 0;
  /* Whatever would tell the same again keeps quiet about it, unless it is asked. */
  for (int k = 0; k < sight_count; k++) if (sights[k].text == sights[i].text) sights[k].told = 1;
  sound_play(SFX_MENU_MOVE, 160, 200);
  game_tell(sights[i].text);
  return 1;
}
