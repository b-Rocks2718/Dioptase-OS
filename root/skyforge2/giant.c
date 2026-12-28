/* What is the same for all giants (giant.h). */
#include "giant.h"
#include "land_load.h"
#include "spark.h"
#include "mission.h"
#include "race.h"

struct Giant g_giant;

/* The places at which it can be hurt, as targets for guns and missiles. */
#define SPOTS 4
#define SPOT_HULL 30000              /* never used up: what is missing after a beat is what has been done to it */
#define HARM_MOST 30                 /* as much as a second of guns or two missiles do: one hit */
struct Spot {
  int target;                        /* its slot, NONE */
  int harm;
  int seen;                          /* the beat in which its giant has spoken of it last */
};
static struct Spot spot[SPOTS];

static struct GiantKind kinds[GIANTS];
/* metres at which it wakes (0: wakes itself when provoked), at which it gives up, its music */
static short numbers[15] = {
  340, 620, MUSIC_MOUTH,
  0, 1200, MUSIC_TOWER,
  400, 4000, MUSIC_BELL,
  380, 800, MUSIC_QUEEN,
  360, 700, MUSIC_TIN_KING,
};

/* The compiler takes no functions in tables, so they are written in at the start. */
static void introduce(int who, void (*awake)(void), void (*every_beat)(void), void (*draw)(struct Frame* f), int (*hit)(struct Lump* l)){
  struct GiantKind* k = &kinds[who];
  k->wake = awake;
  k->beat = every_beat;
  k->draw = draw;
  k->hit = hit;
  k->reach = numbers[who * 3];
  k->leash = numbers[who * 3 + 1];
  k->music = numbers[who * 3 + 2];
}

static short home[GIANTS];           /* their things */
static void spots_shut(int all);

int us_far(int x, int y){ return fx_hypot(x - me.bird.x, y - me.bird.y) >> 16; }
int us_inside(void){
  int x = me.bird.x >> 16, y = me.bird.y >> 16;
  return fx_min(fx_min(x, y), fx_min(LAND_SIZE * CELL_M - x, LAND_SIZE * CELL_M - y));
}
int us_near(int x, int y, int z){ return fx_hypot3(x - me.bird.x, y - me.bird.y, z - me.bird.z) >> 16; }
int lump_near(struct Lump* l, int x, int y, int z, int reach){ return fx_hypot3(x - l->x, y - l->y, z - l->z) >> 16 < reach; }

/* What the bombs ask: whether one has hit the great one that is awake. */
static int hits(struct Lump* l){ return g_giant.who == NONE || g_giant.over ? 0 : kinds[g_giant.who].hit(l); }

/* Nobody is awake; also takes the weak spots off the list of targets. */
static void sleep_again(void){
  g_giant.who = NONE;
  g_giant.act = 0;
  g_giant.over = 0;
  g_lump_hits = NULL;
  spots_shut(1);
}

/* Where they are on the land is looked up here, so the land must have been read. */
void giants_open(void){
  introduce(GIANT_MOUTH, mouth_wake, mouth_beat, mouth_draw, mouth_hit);
  introduce(GIANT_TOWER, tower_wake, tower_beat, tower_draw, tower_hit);
  introduce(GIANT_BELL, bell_wake, bell_beat, bell_draw, bell_hit);
  introduce(GIANT_QUEEN, queen_wake, queen_beat, queen_draw, queen_hit);
  introduce(GIANT_KING, king_wake, king_beat, king_draw, king_hit);
  for (int i = 0; i < GIANTS; ++i) home[i] = (short)thing_find(THING_GIANT, i);
  for (int k = 0; k < SPOTS; ++k) spot[k].target = NONE;
  g_giant.tries = 0;
  sleep_again();
}

/* Its places are gone from the list of targets, all or those that it has not spoken of in this beat. */
static void spots_shut(int all){
  for (int k = 0; k < SPOTS; ++k){
    if (spot[k].target == NONE || (!all && spot[k].seen == g_ticks)) continue;
    target_gone(spot[k].target);
    spot[k].target = NONE;
  }
}

int giant_spot(int k, int x, int y, int z, int reach, int open){
  struct Spot* s = &spot[k];
  if (s->target == NONE){
    s->target = target_new(KIND_GIANT, SIDE_FOE, k, SPOT_HULL, M(reach), 0);
    s->harm = 0;
    if (s->target == NONE) return 0;
  }
  struct Target* t = &g_target[s->target];
  /* The moment in which it can be hurt is short: the sight goes there by itself. */
  if (open && t->bits & TARGET_CLOSED) sight_on(s->target);
  if (open) s->harm += SPOT_HULL - t->hull;
  t->hull = SPOT_HULL;
  t->x = x;
  t->y = y;
  t->z = z;
  t->reach = M(reach);
  t->bits = (unsigned char)(TARGET_LOCKS | TARGET_GOAL | (open ? 0 : TARGET_CLOSED));
  s->seen = g_ticks;
  if (s->harm < HARM_MOST) return 0;
  s->harm = 0;
  return 1;
}

int giant_harm(int k){ return spot[k].target == NONE ? 0 : fx_min(spot[k].harm * 256 / HARM_MOST, 255); }

int giant_fights(void){ return g_giant.who != NONE && !g_giant.over; }

void giant_act(int act){
  g_giant.act = act;
  g_giant.beat = 0;
}

void giant_stage(int stage, int hits_needed){
  g_giant.stage = stage;
  g_giant.hits = hits_needed;
  g_giant.open = 0;
}

/* It begins where its thing stands on the land, whatever it did before. */
static void wake(int who){
  g_giant.who = who;
  g_giant.thing = home[who];
  g_giant.over = 0;
  g_giant.open = 0;
  g_giant.flash = 0;
  g_giant.seen = 0;
  if (home[who] != NONE){
    struct LandThing* t = &g_things[home[who]];
    g_giant.x = t->x;
    g_giant.y = t->y;
    g_giant.z = thing_z(home[who]);
    g_giant.yaw = t->yaw;
  }
  g_giant.door[0] = 0;
  g_giant.door[1] = 0;
  giant_act(0);
  g_lump_hits = hits;
  kinds[who].wake();
  if (g_giant.who == who) audio_music(kinds[who].music);
}

void giant_wake(int who){
  if (g_giant.who != NONE || (unsigned)who >= GIANTS || st.giants >> who & 1 || me.falling) return;
  g_giant.tries = 1;
  wake(who);
}

void giant_sleep(void){ sleep_again(); }

/* In free flight whoever comes near one wakes it, and it sleeps again when we are far away. In a mission only the
 * mission wakes it. */
void giants_beat(void){
  if (g_giant.who == NONE){
    int i = g_ticks % GIANTS;
    if (mission.number || race_active()) return;       /* there somebody calls them */
    if (home[i] == NONE || !kinds[i].reach || st.giants >> i & 1 || me.falling || thing_far(home[i]) > kinds[i].reach) return;
    g_giant.tries = 1;
    wake(i);
    return;
  }
  ++g_giant.beat;
  ++g_giant.seen;
  if (g_giant.open) --g_giant.open;
  if (g_giant.flash) --g_giant.flash;
  if (g_giant.over) ++g_giant.over;
  kinds[g_giant.who].beat();
  spots_shut(0);
  if (g_giant.who != NONE && !mission.number && !me.falling && !g_giant.over && us_far(g_giant.x, g_giant.y) > kinds[g_giant.who].leash) sleep_again();
  else if (g_giant.over > 900) sleep_again();
}

/* In a mission there is no giant but the one that it has called, in a race none; otherwise those in sight stand where they
 * live. */
static int stands(int who){
  if (home[who] == NONE) return 0;
  if (g_giant.who == who) return 1;
  if (mission.number || race_active()) return 0;
  return thing_far(home[who]) < 2600 || (who == GIANT_KING && st.giants >> who & 1);
}

void giants_draw(struct Frame* f){
  for (int i = 0; i < GIANTS; ++i) if (stands(i)) kinds[i].draw(f);
}

int giant_hit(int x, int y, int z){
  if (!g_giant.open || g_giant.flash) return 0;
  g_giant.flash = 24;
  g_slow = 24;
  g_giant.open = fx_min(g_giant.open, 30);
  me.shake = 220;
  audio_effect(SFX_GIANT_HURT, 255);
  spark_burst(x, y, z, PER_BEAT(2200), 30, 50, 120, 0xFFF, SPARK_LIGHT);
  if (mission.number) mission_points(400, "HIT");
  if (--g_giant.hits > 0) return 0;
  g_slow = 60;
  if (g_giant.stage < 2) return 1;
  st.giants |= 1 << g_giant.who;
  g_giant.over = 1;
  g_keep = 1;
  audio_effect(SFX_GIANT_CALM, 255);
  return 1;
}

int giant_again(void){
  if (g_giant.who == NONE || g_giant.over || !g_giant.door[0]) return 0;
  int* d = g_giant.door;
  int stage = fx_max(g_giant.stage - 1, 0), tries = g_giant.tries + 1;
  int x = d[0], y = d[1], above = d[2], yaw = d[3];
  game_place(x, y, above, yaw);
  wake(g_giant.who);
  g_giant.stage = stage;
  g_giant.tries = tries;
  return 1;
}
