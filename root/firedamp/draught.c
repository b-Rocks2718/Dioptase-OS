/* The way to what comes next, and the sparks that drift along it; see draught.h.
 * Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "light.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "land.h"
#include "game.h"
#include "beast.h"
#include "thing.h"
#include "deep.h"
#include "crucible.h"
#include "words.h"
#include "draught.h"

/* ---- What comes next ---- */

/* Something to be done. */
struct Goal {
  int x;                             /* cells */
  int y;
  int thing;                         /* number on the map of what stands there, or -1 */
  int passed;                        /* Wick has been there */
  int waits;                         /* a goal about a signal: its own number on the map; -1 for others */
  int only;                          /* it counts only while this signal is on; 0: always */
  int branch;                        /* a letter, see find_open; 0 for most */
  int lasts;                         /* it is about something that he needs, and that he has for good then; the others only
                                      * open the way there */
};
#define GOALS 48
static struct Goal goals[GOALS];
static int goal_count;
#define OPEN 4
static int open_goals[OPEN];         /* what he can go for now, by their numbers; the first is the one that the map names first */
static int open_count;               /* 0 when all are done */
static int open_sum;                 /* a number that is another one if any of them is */

/* Things a goal is not about, though they may stand beside it. */
#define SCENERY 23
static char* scenery[SCENERY] = {
  "stamp", "stampm", "hang", "wall", "foe", "nest", "light", "vent", "hint", "start", "stand", "arena", "boss", "door", "bars", "frame", "goal", "wave",
  "lantern", "keg", "barrel", "callbell", "spot"
};

/* Is it one of those? */
static int is_scenery(char* kind){
  for (int i = 0; i < SCENERY; i++) if (thing_same(kind, scenery[i])) return 1;
  return 0;
}

/* Things that he has for good; a tear is a colour of the Damp (stratum7.c), and a door further on may want it. */
#define LASTING 9
static char* lasting[LASTING] = {"lamp", "altar", "shrine", "gift", "heart", "brawl", "gate", "hearth", "tear"};

/* Is it one of those? */
static int is_lasting(char* kind){
  for (int i = 0; i < LASTING; i++) if (thing_same(kind, lasting[i])) return 1;
  return 0;
}

#define BESIDE 44                    /* cells between a goal and what it is about, at most */
/* One more of them, if there is room; thing: what stands there, or -1. */
static void add_goal(int x, int y, int thing){
  if (goal_count >= GOALS) return;
  struct Goal* g = &goals[goal_count++];
  g->x = x;
  g->y = y;
  g->thing = thing;
  g->passed = 0;
  g->waits = -1;
  g->only = 0;
  g->branch = 0;
  g->lasts = thing >= 0 && is_lasting(land->thing[thing].kind);
}

/* Has that been done, by whatever is the sign of it for what stands there? */
static int is_done(struct Goal* g){
  if (g->only) return !thing_signal(g->only);
  if (g->waits >= 0){
    /* Once is enough: what the signal says may be undone later, as with a lake that
     * sinks and rises. */
    if (!game_done(g->waits) && thing_signal(land->thing[g->waits].value)) game_do(g->waits);
    return game_done(g->waits);
  }
  if (g->thing < 0) return g->passed;
  struct Thing* t = &land->thing[g->thing];
  int lit = saved.lamps[play.stratum];
  if (thing_same(t->kind, "lamp")) return lit >> t->value & 1;
  /* What comes after the gate before the great one is behind it, once it has opened. */
  if (thing_same(t->kind, "gate") && !t->value && game_done(g->thing)) return 1;
  if (thing_same(t->kind, "gate")) return (lit & (t->value == 2 ? LIT_HEARTH : LIT_BOSS)) != 0;
  if (thing_same(t->kind, "hearth")) return (lit & LIT_HEARTH) != 0;
  if (thing_same(t->kind, "way") || thing_same(t->kind, "lift")) return 0;
  if (thing_same(t->kind, "lever") || thing_same(t->kind, "bowl") || thing_same(t->kind, "coil") || thing_same(t->kind, "eye") || thing_same(t->kind, "zone"))
    return thing_signal(t->value);
  return game_done(g->thing);
}

/* Has he got to what lies behind goal number i already, which only opens the way there? However he has done that, nobody
 * shall send him back to a lever that has sprung back since, or to a place that he was at on another day. The next thing that
 * lasts tells, on the same way, or on any of those that begin after it. */
static int is_behind(int i){
  int branch = goals[i].branch;
  int missing = 0;                   /* ways, a bit for each letter, on which he has not got to that yet */
  if (goals[i].lasts || goals[i].only) return 0;
  for (int k = i + 1; k < goal_count; k++){
    struct Goal* g = &goals[k];
    if (!g->lasts || g->only || (branch && g->branch && g->branch != branch) || missing >> (g->branch & 31) & 1) continue;
    if (is_done(g)) return 1;
    if (branch || !g->branch) return 0;
    missing |= 1 << (g->branch & 31);
  }
  return 0;
}

/* What can he go for now? The goals of a map are done one after the other, as they are named there. Those with a word are an
 * exception: of goals next to each other with several words, each word is a way of its own, and it does not matter which
 * comes first. Then the first that is not done of each of them is open. */
static void find_open(void){
  open_count = 0;
  open_sum = 0;
  for (int i = 0; i < goal_count && open_count < OPEN; i++){
    int same = 0;
    if (is_done(&goals[i]) || is_behind(i)) continue;
    if (open_count && !(goals[i].branch && goals[open_goals[0]].branch)) return;
    for (int k = 0; k < open_count; k++) same |= goals[open_goals[k]].branch == goals[i].branch;
    if (same) continue;
    open_goals[open_count++] = i;
    open_sum = open_sum * GOALS + i + 1;
  }
}

/* The gates of this map. They are as hard as rock, but the day comes when they sink. */
struct Gate {
  int x;                             /* cells: the middle of its foot */
  int y;
};
#define GATES 6
static struct Gate gates[GATES];
static int gate_count;
static int gate_w;                   /* the size of each, cells */
static int gate_h;

/* Where they stand. */
static void find_gates(void){
  struct Stamp* s = look_stamp(game_look, "gate");
  gate_count = 0;
  if (!s) return;
  gate_w = s->w;
  gate_h = s->h;
  for (int i = 0; i < land->things && gate_count < GATES; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "gate")) continue;
    gates[gate_count].x = t->x;
    gates[gate_count++].y = (t->y >> TILE_SHIFT) + 1 << TILE_SHIFT;
  }
}

/* Is that cell in one of them? */
static int in_a_gate(int x, int y){
  for (int i = 0; i < gate_count; i++)
    if (num_abs(x - gates[i].x) <= gate_w / 2 && y < gates[i].y && y >= gates[i].y - gate_h) return 1;
  return 0;
}

/* A goal that is about a fight behind bars is in the middle of its room, on the floor. */
static void into(struct Goal* g, struct Thing* room){
  g->x = room->x + (room->value << TILE_SHIFT - 1);
  g->y = room->y + (room->more << TILE_SHIFT) - 8;
  while (g->y > room->y && IS_FIRM(CELL_MAT(world_at(g->x, g->y)))) g->y -= TILE;
}

static int aimed;                    /* what he wants to get to on a floor of the deep shaft, see draught_aim */

/* The goals of this map: those it names, or else its lamps, the boss, the hearth and the way down; in the deep shaft
 * the lift, or what he wants to get to first; and where only a great one is fought, its hall. */
static void find_goals(void){
  static char* rows[4] = {"lamp", "gate", "hearth", "way"};
  find_gates();
  goal_count = 0;
  if (deep_boss){
    int x;
    int y;
    if (thing_find("boss", -1, &x, &y) >= 0) add_goal(x, y, -1);
    return;
  }
  if (deep_floor && aimed >= 0){
    add_goal(land->thing[aimed].x, land->thing[aimed].y, aimed);
    return;
  }
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "goal")) continue;
    int best = -1;
    int least = BESIDE;
    for (int k = 0; k < land->things; k++){
      struct Thing* o = &land->thing[k];
      int dx = num_abs(o->x - t->x);
      int dy = num_abs(o->y - t->y);
      if (dx >= BESIDE || dy >= BESIDE || is_scenery(o->kind)) continue;
      int far = num_length(dx, dy);
      if (far >= least) continue;
      best = k;
      least = far;
    }
    add_goal(t->x, t->y, best);
    if (t->value && goal_count) goals[goal_count - 1].waits = i;
    else if (best >= 0 && thing_same(land->thing[best].kind, "brawl") && goal_count) into(&goals[goal_count - 1], &land->thing[best]);
    if (goal_count) goals[goal_count - 1].only = t->more;
    if (goal_count && t->word) goals[goal_count - 1].branch = t->word[0];
  }
  if (goal_count) return;
  for (int r = 0; r < 4; r++){
    for (int i = 0; i < land->things; i++){
      struct Thing* t = &land->thing[i];
      if (!thing_same(t->kind, deep_floor ? "lift" : rows[r])) continue;
      if ((r == 1 && t->value) || (r == 3 && t->value < play.stratum)) continue;
      add_goal(t->x, t->y, i);
    }
    if (deep_floor) return;
  }
}

/* ---- How far it is ---- */

#define TILES 12288                  /* MAP_W x MAP_H: the map is looked at by characters */
#define NOWHERE 0xFFFF
#define LOOKS 60                     /* characters in a tick */
#define PONDERS 4                    /* so many ticks' worth of them for each picture of the map page */
#define STALE 900                    /* ticks until it is worked out again: walls burn, doors open; */
#define LOST 240                     /* and sooner as long as no way is known from where he is */

/* From every character the cheapest way to the goal. */
struct Way {
  unsigned short* cost;              /* or NOWHERE */
  unsigned char* step;               /* the first step of it, a number for step_x and step_y; AT_GOAL if there is none; */
};                                   /* and from bit 4 on, what is in the way of that step */
#define AT_GOAL 8
static struct Way field;             /* the one that is in use, */
static struct Way draft;             /* and the next one, being worked out */
static unsigned* heap;               /* what is still to be looked at, the cheapest first: cost << 16 | character */
#define HEAP 24576
static int heap_count;
static int known;                    /* field is good */
static int field_sum;                /* which goals it leads to, see open_sum; -1 if it leads nowhere */
static int draft_sum;                /* the same of the draft, -1 while none is worked on */
static int age;                      /* ticks since the field was finished */
static int step_x[4] = {1, -1, 0, 0};
static int step_y[4] = {0, 0, 1, -1};

/* What is said to be barred, or to open in a moment: see draught_bar and draught_opens. */
struct Bar {
  short x;                           /* cells: the middle, */
  short y;
  short half_w;                      /* and half its size */
  short half_h;
  int opens;                         /* the latter */
};
#define BARS 12
static struct Bar bars[BARS];
static int bar_count;
static int bar_sum;                  /* a number that is another one if any of them is */
static int new_bars;                 /* those said since the last tick, which replace the others */
static int new_sum;
static int bars_moved;               /* they are others than the last field was begun with */

/* What can be in the way. */
#define FREE 0
#define BURNS 1                      /* Wick can get it out of the way right now, */
#define GLOWS 2                      /* or after a long while: coal */
#define SHUT 3                       /* something else has to be done first */
#define NEVER 4
static char stays[MATS];             /* by material */

/* What steps cost. He runs, climbs and falls: a way along floors and walls is worth more to him than a short one through the
 * middle of the air, which he can only leap. Something to burn is worth a detour of a dozen characters, and so is a dash or
 * a puff in the middle of a leap; where not even these take him up, any way round is better, and what is shut comes last. */
#define EASY 2
#define FAIR 3
#define LEAP 8
#define HIGH 10
#define DARK 14                      /* what the Damp is made of drinks his flame: rather a leap over it */
#define SLIDES 2                     /* besides, beside a wall that gives no hold: nobody shall think that he could climb it */
#define COSTS_FIRE 26
#define COSTS_COAL 260               /* a wall of it that is two characters thick glows for as long as he needs for some two hundred */
#define COSTS_GIFT 30
#define COSTS_WINGS 150
#define COSTS_KEY 8000
#define COST_MOST 65000

/* Which material is what? Not all that burns is in the way, and he can dash through heaps. */
static void judge(void){
  for (int m = 0; m < MATS; m++) stays[m] = m < LIQUID_END ? FREE : sim_burns[m] || m == BURNING ? BURNS : SHUT;
  stays[COAL] = GLOWS;
  stays[COKE] = GLOWS;
  for (int m = LIQUID_END; m < LOOSE_END; m++) stays[m] = HAS_GIFT(GIFT_DASH) ? FREE : SHUT;
  if (HAS_GIFT(GIFT_BURROW)) stays[DIRT] = FREE;
  if (!(saved.salts >> HUE_POTASSIUM & 1)) stays[LAVA] = SHUT;
  /* Ice melts, but a wall of it is a wall. */
  stays[ICE] = SHUT;
  stays[ROCK] = NEVER;
  stays[HARDROCK] = NEVER;
  stays[BRICK] = NEVER;
  stays[BEDROCK] = NEVER;
}

/* What is in the way in that cell? A ward yields to the salt it is made for, and a gate is only shut. */
static int in_the_way(int x, int y){
  int c = world_at(x, y);
  int mat = CELL_MAT(c);
  if (stays[mat] == NEVER && in_a_gate(x, y)) return SHUT;
  return mat == WARD && saved.salts >> WARD_HUE(CELL_COL(c)) & 1 ? BURNS : stays[mat];
}

/* What keeps him from going from the middle of a character to the middle of the next one?
 * Two lanes beside each other have to be free, each four cells wide. */
static int gap(int at, int step){
  int dx = step_x[step];
  int dy = step_y[step];
  int x = ((at & (MAP_W - 1)) << TILE_SHIFT) + 8;
  int y = (at / MAP_W << TILE_SHIFT) + 8;
  int best = NEVER;
  int last = NEVER;
  for (int lane = -6; lane <= 6 && best; lane += 4){
    int worst = FREE;
    for (int k = 0; k <= 16; k += 4) worst = num_max(worst, in_the_way(x + dx * k + dy * lane, y + dy * k + dx * lane));
    best = num_min(best, num_max(worst, last));
    last = worst;
  }
  if (best == NEVER) return best;
  for (int i = 0; i < bar_count; i++){
    struct Bar* b = &bars[i];
    if (b->opens == (best == SHUT) && num_abs(x + dx * 8 - b->x) < b->half_w + num_abs(dx) * 8 && num_abs(y + dy * 8 - b->y) < b->half_h + num_abs(dy) * 8)
      return b->opens ? FREE : SHUT;
  }
  return best;
}

/* What there is to go along in a character. */
#define FLOOR 1
#define WALL 2
#define ROOF 4
#define SWIMS 8
#define BRIM 16                      /* only the end of a thin board or stage, in its upper part */
#define DROWNS 32
#define SLICK 64                     /* beside ice, for whoever has no pale fire: nothing to go along, on the contrary */
/* Does the matter so far from a place, or a little farther, hold him? Heaps only from above. */
static int holds(int x, int y, int dx, int dy, int from){
  for (int k = from; k <= 17; k += 7){
    int mat = CELL_MAT(world_at(x + dx * k, y + dy * k));
    if (mat >= LOOSE_END ? mat != ICE && mat != GLASS || dy > 0 : IS_FIRM(mat) && dy > 0) return 1;
  }
  return 0;
}

/* Is there a wall of ice on that side of a place, and his fire too warm for it? */
static int melts(int x, int y, int dx){
  return CELL_MAT(world_at(x + dx * 10, y)) == ICE && !(saved.salts >> HUE_CRYOLITE & 1);
}

/* What he can go along in the character with that number. */
static int footing(int at){
  int x = ((at & (MAP_W - 1)) << TILE_SHIFT) + 8;
  int y = (at / MAP_W << TILE_SHIFT) + 8;
  int mat = CELL_MAT(world_at(x, y));
  if (IS_LIQUID(mat)) return mat == GLOOM ? DROWNS : SWIMS;
  int wall = holds(x, y, 1, 0, 10) || holds(x, y, -1, 0, 10);
  int brim = !wall && (holds(x, y - 5, 1, 0, 10) || holds(x, y - 5, -1, 0, 10));
  int slick = !wall && (melts(x, y, 1) || melts(x, y, -1));
  return (holds(x, y, 0, 1, 10) ? FLOOR : 0) | (wall ? WALL : brim ? BRIM : 0) | (holds(x, y, 0, -1, 3) ? ROOF : 0) | (slick ? SLICK : 0);
}

/* What all characters have to go along, and how high above the last of it each lies that has nothing: ROW_UP for every row,
 * and one for every step to a side on the way up. Three rows is what he leaps, and four where a wall is that he can hold on to
 * up there. Found out row by row from below before a field is worked out, since only the way up matters. */
static unsigned char* foot;
static unsigned char* rise;
#define ROW_UP 5
#define UNKNOWN 255                  /* ground, or so high that it makes no difference any more */
#define REACH 19
#define REACH_WALL 22
#define REACH_GIFT 16                /* what a dash adds, and a puff as well */
#define SURVEYED 6                   /* rows in a tick */
static int survey_row;               /* the next of them, -1 when all have been looked at */

/* Look at a row of characters; the one below it has been looked at. */
static void survey(int row){
  int first = row * MAP_W;
  unsigned char* up = rise + first;
  for (int col = 0; col < MAP_W; col++){
    int open = col < land->width && in_the_way((col << TILE_SHIFT) + 8, (row << TILE_SHIFT) + 8) != NEVER;
    foot[first + col] = open ? footing(first + col) : 0;
    up[col] = !open ? UNKNOWN : foot[first + col] & ~SLICK ? 0 : row + 1 < MAP_H ? num_min(up[col + MAP_W] + ROW_UP, UNKNOWN - 1) : UNKNOWN - 1;
  }
  for (int col = 1; col < MAP_W; col++) if (up[col] != UNKNOWN && up[col] > up[col - 1]) up[col] = up[col - 1] + 1;
  for (int col = MAP_W - 2; col >= 0; col--) if (up[col] != UNKNOWN && up[col] > up[col + 1]) up[col] = up[col + 1] + 1;
}

/* What the step up from one character to the next costs besides, if a leap does not take him there. */
static int climb(int from, int to){
  int high = rise[from] + ROW_UP - (foot[to] & WALL ? REACH_WALL : REACH);
  if (high <= 0) return 0;
  high -= (HAS_GIFT(GIFT_DASH) ? REACH_GIFT : 0) + (HAS_GIFT(GIFT_PUFF) ? REACH_GIFT : 0);
  return high <= 0 ? COSTS_GIFT : COSTS_WINGS;
}

/* What such a step costs him from a character with that footing to one with this. up: he goes up (1), down (-1) or to a side. */
static int toll(int from, int to, int up){
  int both = from & to;
  int either = from | to;
  if (either & DROWNS) return DARK;
  if (either & SWIMS || up < 0) return EASY;
  if (up) return both & WALL ? EASY : either & WALL ? FAIR : (from & FLOOR ? LEAP : HIGH) + (either & SLICK ? SLIDES : 0);
  return both & FLOOR ? EASY : either & (FLOOR | WALL) || both & ROOF ? FAIR : LEAP;
}

/* One more to be looked at. */
static void heap_put(unsigned e){
  if (heap_count >= HEAP) return;
  int i = heap_count++;
  while (i > 0 && heap[(i - 1) >> 1] > e){
    heap[i] = heap[(i - 1) >> 1];
    i = (i - 1) >> 1;
  }
  heap[i] = e;
}

/* The cheapest of all, which is taken out. */
static unsigned heap_take(void){
  unsigned least = heap[0];
  unsigned e = heap[--heap_count];
  int i = 0;
  while (i * 2 + 1 < heap_count){
    int k = i * 2 + 1;
    if (k + 1 < heap_count && heap[k + 1] < heap[k]) k++;
    if (heap[k] >= e) break;
    heap[i] = heap[k];
    i = k;
  }
  heap[i] = e;
  return least;
}

/* Begin a new field from the open goals: it will lead to the nearest of them from everywhere. */
static void begin(void){
  draft_sum = open_sum;
  bars_moved = 0;
  judge();
  survey_row = land->height - 1;
  for (int i = 0; i < TILES; i++) draft.cost[i] = NOWHERE;
  heap_count = 0;
  /* One may stand in a corner: what is around it counts as well. A gate that is a goal itself fills all of that. */
  for (int n = 0; n < open_count; n++){
    struct Goal* g = &goals[open_goals[n]];
    for (int j = -1; j <= 1; j++){
      for (int i = -1; i <= 1; i++){
        int col = (g->x >> TILE_SHIFT) + i;
        int row = (g->y >> TILE_SHIFT) + j;
        int x = (col << TILE_SHIFT) + 8;
        int y = (row << TILE_SHIFT) + 8;
        int cost = (num_abs(i) + num_abs(j)) * EASY;
        int at = row * MAP_W + col;
        if (col < 1 || row < 1 || col >= MAP_W - 1 || row >= MAP_H - 1 || (in_the_way(x, y) >= SHUT && !in_a_gate(x, y)) || draft.cost[at] <= cost) continue;
        draft.cost[at] = cost;
        draft.step[at] = AT_GOAL;
        heap_put(cost << 16 | at);
      }
    }
  }
}

/* The character that a place (1/256 cells) is in, by its number; at the rim the nearest one inside. */
static int tile_of(int x, int y){
  return num_clamp(y >> 8 + TILE_SHIFT, 1, MAP_H - 2) * MAP_W + num_clamp(x >> 8 + TILE_SHIFT, 1, MAP_W - 2);
}

/* That one, or if no way leads from there, the best beside it from which one does; it may be that there is none either. */
static int nearest(struct Way* w, int at){
  int best = at;
  if (w->cost[at] != NOWHERE) return at;
  for (int k = 0; k < 4; k++){
    int to = at + step_x[k] + step_y[k] * MAP_W;
    if (to >= 0 && to < TILES && w->cost[to] < w->cost[best]) best = to;
  }
  return best;
}

/* The next character on the way from this one, or the same one at its end. */
static int onward(int at){
  int k = field.step[at] & 15;
  return field.cost[at] == NOWHERE || k == AT_GOAL ? at : at + step_x[k] + step_y[k] * MAP_W;
}

/* What is in the way of that step just now. Whatever was when the field was worked out may be gone, which is a reason to
 * work it out again. */
static int ahead(int at){
  if (field.cost[at] == NOWHERE || field.step[at] < 16) return FREE;
  int is = gap(at, field.step[at] & 3);
  if (!is) age = num_max(age, STALE - 60);
  return is;
}

/* A few characters more; and at the end, what to make of it. */
static void spread(void){
  if (survey_row >= 0){
    for (int n = 0; n < SURVEYED && survey_row >= 0; n++) survey(survey_row--);
    return;
  }
  for (int n = 0; n < LOOKS && heap_count; n++){
    unsigned e = heap_take();
    int at = e & 0xFFFF;
    int cost = e >> 16;
    if (cost > draft.cost[at]) continue;
    for (int k = 0; k < 4; k++){
      int to = at + step_x[k] + step_y[k] * MAP_W;
      if (to < 0 || to >= TILES || draft.cost[to] <= cost + EASY) continue;
      int is = gap(at, k);
      if (is == NEVER) continue;
      int all = cost + toll(foot[to], foot[at], step_y[k]) + (is == BURNS ? COSTS_FIRE : is == GLOWS ? COSTS_COAL : is == SHUT ? COSTS_KEY : 0);
      if (step_y[k] > 0) all += climb(to, at);
      all = num_min(all, COST_MOST);
      if (draft.cost[to] <= all) continue;
      draft.cost[to] = all;
      draft.step[to] = is << 4 | (k ^ 1);
      heap_put(all << 16 | to);
    }
  }
  if (heap_count) return;
  struct Way old;
  old = field;
  field = draft;
  draft = old;
  known = field.cost[nearest(&field, tile_of(wick.x, wick.y))] != NOWHERE;
  field_sum = draft_sum;
  draft_sum = -1;
  age = 0;
}

/* ---- The sparks ---- */

#define PATIENCE 200                 /* ticks he has to sit still */
#define BREATH 150                   /* from one breath of the draught to the next */
#define BREATH_SPARKS 6              /* and how many sparks each takes along */
#define BREATH_STEP 8                /* one after the other */
#define DRIFTERS 14
#define DRIFT_LIVES 240              /* ticks */
#define DRIFT_FAST 500               /* 1/256 cells in a tick */
#define LEAD_LIVES 110               /* the same for the light that runs ahead of each breath: past the edge of the */
#define LEAD_FAST 950                /* picture, and too fast for anybody to take its way for that of a stray spark */
#define FLUTTERS 70                  /* ticks for which one stays before what is shut, */
#define FLUTTER_FAST 420             /* and how fast it is there, at most to each side */
/* A spark on its way. */
struct Drifter {
  int life;
  int x;
  int y;
  int vx;
  int vy;
  int hue;
  int fast;                          /* DRIFT_FAST or LEAD_FAST */
  int lit_x;                         /* where its light is in the last picture */
  int lit_y;
};
static struct Drifter drifters[DRIFTERS];

/* Another spark leaves him, if one is free: the light ahead of all others, or one of those. */
static void set_out(int leads){
  for (int i = 0; i < DRIFTERS; i++){
    struct Drifter* d = &drifters[i];
    if (d->life) continue;
    d->life = leads ? LEAD_LIVES : DRIFT_LIVES;
    d->fast = leads ? LEAD_FAST : DRIFT_FAST;
    d->x = wick.x + wick.nx * 5;
    d->y = wick.y + wick.ny * 5;
    d->vx = wick.nx + num_spread(120);
    d->vy = wick.ny + num_spread(120);
    d->hue = saved.hue;
    return;
  }
}

/* It moves on, but never into the ground: off that it glances towards the middle of the character it is in. */
static void go(struct Drifter* d, int at){
  int x = d->x + d->vx;
  int y = d->y + d->vy;
  if (IS_FIRM(CELL_MAT(world_at(x >> 8, y >> 8)))){
    x = d->x + (((at & (MAP_W - 1)) * TILE + 8 << 8) - d->x) / 6;
    y = d->y + ((at / MAP_W * TILE + 8 << 8) - d->y) / 6;
    d->vx /= 2;
    d->vy /= 2;
  }
  d->x = x;
  d->y = y;
}

/* One tick of a spark's way: from character to character as the field says, and out where that ends. What is in the way
 * stops it: there it flutters about until it dies, like a moth at a window. seed: which one it is, so that no two sway
 * alike. */
static void drift(struct Drifter* d, int seed){
  int at = nearest(&field, tile_of(d->x, d->y));
  int leads = d->fast == LEAD_FAST;
  int turns = leads ? 5 : 9;         /* ticks: how soon it follows a bend */
  int next = onward(at);
  d->life--;
  if (field.cost[at] == NOWHERE || !known) d->life = num_max(d->life - 6, 0);
  if (ahead(at)){
    d->life = num_min(d->life, FLUTTERS);
    d->vx += (num_spread(FLUTTER_FAST) - d->vx) / 3;
    d->vy += (num_spread(FLUTTER_FAST) - d->vy) / 3;
    go(d, at);
    spark_add(SPARK_GLINT, d->x, d->y, d->vx / 2, d->vy / 2 - 10, 16 + num_random(16), fire_tone(d->hue, 4 + num_random(3)), 1 + num_random(2) + SPARK_ADD);
    return;
  }
  /* It heads for the character after the next, which rounds the corners, unless there is something in the corner. */
  if (next == at) d->life = num_min(d->life, 14);
  int then = ahead(next) ? next : onward(next);
  if (field.cost[at + then - next] == NOWHERE) then = next;
  int dx = ((then & (MAP_W - 1)) * TILE + 8 << 8) - d->x;
  int dy = ((then / MAP_W) * TILE + 8 << 8) - d->y;
  int l = num_length(dx, dy) + 1;
  d->vx += (dx * d->fast / l - d->vx) / turns;
  d->vy += (dy * d->fast / l - d->vy) / turns;
  go(d, at);
  if (leads){
    /* A white head, and a trail that stays for a while and shows the way it has taken. */
    spark_add(SPARK_GLINT, d->x, d->y, d->vx, d->vy, 4, fire_tone(d->hue, 7), 3 + SPARK_ADD);
    for (int k = 0; k < 2; k++) spark_add(SPARK_GLINT, d->x - d->vx * k / 2 + num_spread(300), d->y - d->vy * k / 2 + num_spread(300), num_spread(30), num_spread(30) - 10, 34 + num_random(24), fire_tone(d->hue, 5 + k), 2 + SPARK_ADD);
    return;
  }
  /* Each sways in its own time, up to five cells to each side, once it is on its way. */
  int sway = (num_sin(play.time * (13 + seed % 5) + seed * 300) * 5 >> 4) * num_min(DRIFT_LIVES - d->life, 50) / 50;
  int x = d->x + sway * d->vy / DRIFT_FAST;
  int y = d->y - sway * d->vx / DRIFT_FAST;
  int bright = play.time + seed & 3;
  if (IS_FIRM(CELL_MAT(world_at(x >> 8, y >> 8)))) return;
  spark_add(SPARK_GLINT, x, y, d->vx / 5 + num_spread(24), d->vy / 5 - 16 + num_spread(24), bright ? 18 : 34, fire_tone(d->hue, bright ? 4 : 5), 1 + SPARK_ADD);
  if (bright == 1) spark_add(SPARK_GLINT, x, y, d->vx, d->vy, 5, fire_tone(d->hue, 5), 2 + SPARK_ADD);
}

/* Whoever is lost seldom sits still. If he has come no nearer to the goal for some minutes the sparks set out all the same,
 * again and again. Nothing is said about it, except where nothing leads out any more and only the list of the pause
 * helps. */
#define WANDERS 9000                 /* ticks of that, */
#define WANDER_BREATH 330            /* and from one breath to the next */
#define TRAPPED_TOLD 900             /* the same where no way leads out */
#define NEARER 8                     /* so much less of the way has to be left */
static int least;                    /* the least that has been left of the way to this goal */
static int wanders;                  /* ticks since then */
static int trapped;                  /* ticks for which no way has been known */
static char* busy_with;              /* what he has to do right where he is, empty if the map says it, or NULL: see draught_stays */
static char* busy_now;               /* the same in the last tick */

/* One tick of that. at: where he is; here: he has something to do there. Whoever is shut in with somebody is not
 * lost. */
static void wander(int at, int here){
  int cost = field.cost[at];
  if (thing_boss >= 0 || thing_left()) trapped = 0;
  if (play.held || play.died || play.fight <= 240 || thing_boss >= 0 || thing_left()) return;
  trapped = cost == NOWHERE ? trapped + 1 : 0;
  if (trapped == TRAPPED_TOLD) game_teach("Nothing leads out of here. In the list of the pause (P) is a way back to the last lamp.");
  if (cost + NEARER <= least || cost == NOWHERE){
    least = num_min(least, cost);
    wanders = 0;
  } else wanders++;
  if (here || wanders < WANDERS || play.still >= PATIENCE) return;
  int beat = (wanders - WANDERS) % WANDER_BREATH;
  if (beat % BREATH_STEP == 0 && beat < BREATH_SPARKS * BREATH_STEP) set_out(beat == 0);
}

/* ---- For the game ---- */

int draught_init(void){
  char* room = (char*)plat_shared_pages(TILES * 8 + HEAP * 4);
  if (!room) return -1;
  heap = (unsigned*)room;
  field.cost = (unsigned short*)(room + HEAP * 4);
  draft.cost = field.cost + TILES;
  field.step = (unsigned char*)(draft.cost + TILES);
  draft.step = field.step + TILES;
  foot = draft.step + TILES;
  rise = foot + TILES;
  return 0;
}

/* One more of them. */
static void add_bar(int x, int y, int w, int h, int opens){
  if (new_bars >= BARS) return;
  struct Bar* b = &bars[new_bars++];
  b->half_w = w >> 1;
  b->half_h = h >> 1;
  b->x = x + b->half_w;
  b->y = y + b->half_h;
  b->opens = opens;
  new_sum = new_sum * 31 + (b->x * 7 + b->y << 8) + b->half_w * 64 + b->half_h + opens;
}

void draught_bar(int x, int y, int w, int h){ add_bar(x, y, w, h, 0); }

void draught_opens(int x, int y, int w, int h){ add_bar(x, y, w, h, 1); }

void draught_stays(char* what){ busy_with = what ? what : ""; }

/* What has been said to be barred since the last tick is what counts from now on; if it is anything else than before, the
 * way is looked for again as soon as the field being worked on is finished. */
static void take_bars(void){
  if (new_bars != bar_count || new_sum != bar_sum) bars_moved = 1;
  bar_count = new_bars;
  bar_sum = new_sum;
  new_bars = 0;
  new_sum = 0;
}

void draught_enter(void){
  known = 0;
  goal_count = 0;
  open_count = 0;
  open_sum = 0;
  field_sum = -1;
  draft_sum = -1;
  least = COST_MOST + 1;
  wanders = 0;
  trapped = 0;
  busy_with = NULL;
  busy_now = NULL;
  aimed = -1;
  for (int i = 0; i < DRIFTERS; i++) drifters[i].life = 0;
  if (play.stratum != STRATUM_TITLE && !crucible_on) find_goals();
}

void draught_anew(void){
  bars_moved = 1;
  draft_sum = -1;
}

void draught_aim(int thing){
  aimed = thing;
  known = 0;
  field_sum = -1;
  open_sum = 0;
  find_goals();
  draught_anew();
}

int draught_aimed(void){ return aimed; }

/* Which goals are open by now? With others it begins anew how near he has come to them. */
static void look_ahead(void){
  int was = open_sum;
  find_open();
  if (open_sum != was) least = COST_MOST + 1;
}

int draught_ponder(void){
  if (!goal_count) return 0;
  look_ahead();
  for (int n = 0; n < PONDERS && open_count; n++){
    if (draft_sum < 0 && field_sum == open_sum && !bars_moved) return 0;
    if (draft_sum != open_sum) begin();
    spread();
    if (draft_sum < 0) return 1;
  }
  return 0;
}

void draught_tick(void){
  char* here = busy_with;
  busy_now = here;
  busy_with = NULL;
  take_bars();
  if (!goal_count) return;
  age++;
  /* What he wanted has been used: on to the lift. */
  int unused;
  if (aimed >= 0 && !deep_icon(aimed, &unused)) draught_aim(-1);
  if (play.time % 20 == 0 || !open_sum){
    for (int i = 0; i < open_count; i++){
      struct Goal* g = &goals[open_goals[i]];
      if (num_length(num_clamp((wick.x >> 8) - g->x, -999, 999), num_clamp((wick.y >> 8) - g->y, -999, 999)) < BESIDE) g->passed = 1;
    }
    look_ahead();
  }
  if (!open_count) return;
  if (draft_sum >= 0){
    if (draft_sum != open_sum) begin();
    spread();
  } else if (field_sum != open_sum || bars_moved || age > STALE || (age > LOST && (!known || field.cost[nearest(&field, tile_of(wick.x, wick.y))] == NOWHERE))) begin();
  if (field_sum == open_sum) wander(nearest(&field, tile_of(wick.x, wick.y)), here != NULL);
  /* Whoever is shut in with a great one does not want to know the way out. */
  if (play.still >= PATIENCE && known && field_sum == open_sum && play.fight > 240 && thing_boss < 0 && !play.held && !play.died){
    int beat = (play.still - PATIENCE) % BREATH;
    if (beat % BREATH_STEP == 0 && beat < BREATH_SPARKS * BREATH_STEP) set_out(beat == 0);
  }
  for (int i = 0; i < DRIFTERS; i++) if (drifters[i].life) drift(&drifters[i], i);
}

void draught_draw(void){
  for (int i = 0; i < DRIFTERS; i++){
    struct Drifter* d = &drifters[i];
    if (!d->life || !game_near(d->x, d->y, 0)) continue;
    d->lit_x = d->x;
    d->lit_y = d->y;
    if (d->fast == LEAD_FAST) fire_lamp(d->x, d->y, 17, d->hue, num_min(d->life * 24, 1000));
    else fire_lamp(d->x, d->y, 7, d->hue, num_min(d->life * 12, 280));
  }
}

int draught_shines(int x, int y){
  for (int i = 0; i < DRIFTERS; i++) if (drifters[i].lit_x == x && drifters[i].lit_y == y) return 1;
  return 0;
}

int draught_way(unsigned short* out, int most){
  int n = 0;
  if (!open_count || !known || field_sum != open_sum) return 0;
  int at = nearest(&field, tile_of(wick.x, wick.y));
  while (n < most && field.cost[at] != NOWHERE){
    out[n++] = at;
    if (field.step[at] == AT_GOAL || ahead(at) == SHUT) break;
    at = onward(at);
  }
  return n;
}

int draught_digs(int at){
  int k = field.step[at] & 15;
  if (field.cost[at] == NOWHERE || k == AT_GOAL) return AIR;
  int dx = step_x[k];
  int dy = step_y[k];
  int x = ((at & (MAP_W - 1)) << TILE_SHIFT) + 8;
  int y = (at / MAP_W << TILE_SHIFT) + 8;
  int best = NEVER * 2 + 2;
  int last = best;
  int last_mat = AIR;
  int found = AIR;
  /* As in gap(): of two lanes beside each other the worse one counts, and of all such pairs the best. What a dash goes
   * through is free to the guide, and comes right after what is empty. */
  for (int lane = -6; lane <= 6; lane += 4){
    int worst = 0;
    int mat = AIR;
    for (int j = 0; j <= 16; j += 4){
      int cx = x + dx * j + dy * lane;
      int cy = y + dy * j + dx * lane;
      int is = CELL_MAT(world_at(cx, cy));
      int bars = in_the_way(cx, cy) * 2 + IS_FIRM(is);
      if (bars <= worst) continue;
      worst = bars;
      mat = is;
    }
    if (num_max(worst, last) < best){
      best = num_max(worst, last);
      found = worst > last ? mat : last_mat;
    }
    last = worst;
    last_mat = mat;
  }
  return found;
}

/* The one of the open goals that the way from the character `at` leads to, by its number, and how many characters off it
 * is along the way. While no way is known, the one that the map names first, and -1. */
static int heads_for(int at, int* far){
  int best = open_goals[0];
  *far = -1;
  if (!known || field_sum != open_sum || field.cost[at] == NOWHERE) return best;
  /* Which of them it is shows at the end of the way. */
  for (*far = 0; onward(at) != at; ++*far) at = onward(at);
  int beside = 9999;
  for (int i = 0; i < open_count; i++){
    struct Goal* g = &goals[open_goals[i]];
    int off = num_abs((g->x >> TILE_SHIFT) - (at & (MAP_W - 1))) + num_abs((g->y >> TILE_SHIFT) - at / MAP_W);
    if (off >= beside) continue;
    beside = off;
    best = open_goals[i];
  }
  return best;
}

int draught_leads(int* x, int* y, int* far){
  if (!open_count) return 0;
  int at = nearest(&field, tile_of(wick.x, wick.y));
  int best = heads_for(at, far);
  *x = goals[best].x;
  *y = goals[best].y;
  return *far < 0 ? 3 : field.cost[at] < COSTS_KEY ? 1 : 2;
}

char* draught_advice(void){
  int far;
  if (busy_now && busy_now[0]) return busy_now;
  /* Down the shaft and with a great one alone there is nothing to be asked. */
  if (!open_count || deep_floor || deep_boss) return NULL;
  return land_says(word_with("goal-#", heads_for(nearest(&field, tile_of(wick.x, wick.y)), &far)), 0);
}

/* What the goal about that signal is about runs about, so the way to it is looked for again whenever it is this far, in
 * characters, from where the last search began: not oftener, for one takes some two hundred ticks. */
#define STRAYS 3
void draught_moves(int signal, int x, int y){
  for (int i = 0; i < goal_count; i++){
    struct Goal* g = &goals[i];
    if (g->waits < 0 || land->thing[g->waits].value != signal) continue;
    if (num_abs(x - g->x) + num_abs(y - g->y) < STRAYS << TILE_SHIFT) return;
    g->x = x;
    g->y = y;
    bars_moved = 1;
    return;
  }
}

int draught_place(int signal, int* x, int* y){
  for (int i = 0; i < goal_count; i++){
    if (goals[i].waits < 0 || land->thing[goals[i].waits].value != signal) continue;
    *x = goals[i].x;
    *y = goals[i].y;
    return 1;
  }
  return 0;
}
