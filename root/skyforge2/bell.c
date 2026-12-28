/* THE LANTERN, a light whale of the pools: nobody fights it, one leads it to the sea. It follows real, connected deep water. Each sounding walks the wet
 * component a few cells per beat. A cut or a slide can change it while the
 * Lantern is travelling, so every step is sounded again before it is taken. */
#include "giant.h"
#include "land_load.h"
#include "figures.h"
#include "spark.h"

#define DRAUGHT HEIGHT(3)
#define SOUNDINGS 12288
#define BUCKETS 4096
#define PER_SOUND 76
#define IN_POOL 0
#define DRIFT 1
#define STRANDED 2
#define FREE 3
#define VIOLET 0xF7C

/* The queue doubles as a tree of shortest paths. Index zero ends a chain.
 * Only the game thread reads this scratch space, including while drawing. */
struct Sounding {
  short x;
  short y;
  short previous;
  short link;
};
static struct Sounding pool[SOUNDINGS];
static short bucket[BUCKETS];
static int first, last, best, next, underway;
static int still, dim;
static int home_x, home_y;

/* Hash by cell, keeping adjacent cells in different chains. */
static int chain(int x, int y){ return (x + y * 137) & (BUCKETS - 1); }

/* A river can pour into a held basin. Nothing floats out of it. */
static int deep(int at){ return g_water[at] >= DRAUGHT && g_from[at] != FROM_HELD; }

/* Before a path reaches salt water, favour the south coast over the harbour.
 * Disregard movements within the home pool until there is a real way out. */
static int shoreward(int x, int y){
  if (!underway && fx_near_hypot(x - home_x, y - home_y) < 38) return 0;
  return LAND_SIZE * 4 - 3 * y - x;
}

/* Insert the first visit only. At capacity we swim to the best frontier found
 * so far and explore afresh from there, keeping memory independent of floods. */
static void sound(int x, int y, int parent){
  if ((unsigned)x > LAND_LAST || (unsigned)y > LAND_LAST || last >= SOUNDINGS - 1) return;
  int at = LAND_AT(x, y);
  if (parent && !deep(at)) return;
  int b = chain(x, y);
  for (int k = bucket[b]; k; k = pool[k].link) if (pool[k].x == x && pool[k].y == y) return;
  struct Sounding* p = &pool[++last];
  p->x = (short)x;
  p->y = (short)y;
  p->previous = (short)parent;
  p->link = bucket[b];
  bucket[b] = (short)last;
  if (!parent || g_from[at] == FROM_SEA || shoreward(x, y) > shoreward(pool[best].x, pool[best].y)) best = last;
}

/* Unwind the parent chain in place once, so a beat of travel costs one link. */
static void course(void){
  int k = best, after = 0;
  while (k){
    int before = pool[k].previous;
    pool[k].previous = (short)after;
    after = k;
    k = before;
  }
  next = pool[1].previous;
  first = 0;
}

/* Clear only buckets used by the preceding search, in bounded batches. */
static void listen(void){
  if (!first){
    for (int n = 0; last && n < PER_SOUND * 3; ++n){
      bucket[chain(pool[last].x, pool[last].y)] = 0;
      --last;
    }
    if (last) return;
    sound(g_giant.x >> CELL_SHIFT, g_giant.y >> CELL_SHIFT, 0);
    first = 1;
  }
  for (int n = 0; n < PER_SOUND; ++n){
    if (first > last || last == SOUNDINGS - 1 || g_from[LAND_AT(pool[best].x, pool[best].y)] == FROM_SEA){
      course();
      return;
    }
    int x = pool[first].x, y = pool[first].y;
    sound(x, y - 1, first);
    sound(x - 1, y, first);
    sound(x + 1, y, first);
    sound(x, y + 1, first);
    ++first;
  }
}

/* A pulse carries the dome about thirty metres. Test the next four-metre
 * interval even if a dam has been raised since the last sounding. */
static int drift(void){
  if (!deep(land_at(g_giant.x >> CELL_SHIFT, g_giant.y >> CELL_SHIFT))) return 0;
  if (!next){
    listen();
    return 0;
  }
  int x = pool[next].x, y = pool[next].y;
  if (!deep(LAND_AT(x, y))){
    next = 0;
    return 0;
  }
  int target_x = M(x * CELL_M + 2), target_y = M(y * CELL_M + 2);
  int speed = PER_BEAT(2330) + (fx_sin(g_ticks * 670) >> 2);
  g_giant.x = fx_toward(g_giant.x, target_x, speed);
  g_giant.y = fx_toward(g_giant.y, target_y, speed);
  if (g_giant.x == target_x && g_giant.y == target_y) next = pool[next].previous;
  return 1;
}

/* Shore scavengers approach while the Lantern waits. A high wall stops their
 * approach. */
#define SCAVENGERS 6
#define CALL_BEATS 72
struct Scavenger {
  int x;
  int y;
  int z;
  int yaw;
  int age;
  int floor;
};
static struct Scavenger band[SCAVENGERS];

/* Flash and sound before they move. They steal light and do us no harm. */
static void gather(int i){
  struct Scavenger* s = &band[i];
  int a = i * 10923 + g_ticks * 7;
  s->x = g_giant.x + BYDIR(M(160), fx_cos(a));
  s->y = g_giant.y + BYDIR(M(160), fx_sin(a));
  s->z = land_surface(s->x, s->y);
  s->floor = s->z;
  s->yaw = a + DEGREES(180);
  s->age = 1;
  audio_effect(SFX_SPRING_SNAP, 165);
}

/* A resting Lantern can lose its last light. Water alone always revives it. */
static void scavenge(void){
  if (still > 240 && still % 105 == 0) gather(still / 105 % SCAVENGERS);
  for (int i = 0; i < SCAVENGERS; ++i){
    struct Scavenger* s = &band[i];
    if (!s->age) continue;
    ++s->age;
    if (s->age <= CALL_BEATS) continue;
    if (s->age > 630 || !still){
      s->age = 0;
      continue;
    }
    int pace = i & 1 ? PER_BEAT(1800) : PER_BEAT(2550);
    int x = s->x + BYDIR(pace, fx_cos(s->yaw)), y = s->y + BYDIR(pace, fx_sin(s->yaw));
    int floor = land_surface(x, y);
    if (floor > s->floor + M(3) || g_rising[land_at(x >> CELL_SHIFT, y >> CELL_SHIFT)] & RISING){
      s->age = 0;
      continue;
    }
    s->floor = floor;
    s->x = x;
    s->y = y;
    s->z = floor + (i & 1 ? 0 : fx_abs(fx_sin((s->age - CALL_BEATS) * 470)) * 54);
    if (fx_hypot(x - g_giant.x, y - g_giant.y) < M(50)){
      s->age = 0;
      dim = fx_min(dim + 1, 4);
      spark_burst(x, y, floor + M(5), PER_BEAT(820), 14, 60, 200, VIOLET, SPARK_LIGHT);
    }
  }
}

/* A bomb bursts against a scavenger. Nothing can hurt the dome. */
int bell_hit(struct Lump* l){
  for (int i = 0; i < SCAVENGERS; ++i){
    struct Scavenger* s = &band[i];
    if (!s->age || !lump_near(l, s->x, s->y, s->z + M(5), 18)) continue;
    s->age = 0;
    spark_burst(s->x, s->y, s->z, PER_BEAT(1600), 26, 65, 170, 0xACE, SPARK_GRAIN);
    audio_effect(SFX_DROP_SHELL, 200);
    return 1;
  }
  return 0;
}

/* It begins in its pool, and its band is not there yet. */
void bell_wake(void){
  first = next = underway = still = dim = 0;
  home_x = g_giant.x >> CELL_SHIFT;
  home_y = g_giant.y >> CELL_SHIFT;
  for (int i = 0; i < SCAVENGERS; ++i) band[i].age = 0;
  giant_stage(0, 0);
  giant_act(IN_POOL);
}

/* A rescue counts as a victory, without a wound or a shake. */
static void release(void){
  giant_act(FREE);
  g_giant.over = 1;
  st.giants |= 1 << GIANT_BELL;
  audio_effect(SFX_GIANT_CALM, 255);
  g_keep = 1;
}

/* Between successive soundings keep the previous pose for a few seconds.
 * Once clear of the pool the Lantern can be seen settling when a route closes. */
void bell_beat(void){
  if (g_giant.over){
    if (g_giant.over < 150 && g_ticks % 3 == 0)
      spark_burst(g_giant.x, g_giant.y, g_giant.z, PER_BEAT(3500), 5, 146, 440, VIOLET, SPARK_FLOAT);
    if (g_giant.over > 240) giant_sleep();
    return;
  }
  int moving = drift();
  int x = g_giant.x, y = g_giant.y;
  int at = land_at(x >> CELL_SHIFT, y >> CELL_SHIFT);
  g_giant.z = land_surface(x, y) + M(2);
  if (deep(at) && g_from[at] == FROM_SEA){
    release();
    return;
  }
  if (moving){
    if (g_giant.act != DRIFT){
      if (g_giant.stage == 0) giant_stage(1, 0);
      giant_act(DRIFT);
      audio_effect(SFX_GIANT_GLASS_NOTE, 230);
    }
    underway = 1;
    still = dim = 0;
    if (y < M(3200) && g_giant.stage == 1) giant_stage(2, 0);
    if (g_ticks % 6 == 0)
      spark_new(x + spark_about(M(6)), y + spark_about(M(6)), g_giant.z, 0, 0, 1500, 180, 295, VIOLET, SPARK_FLOAT);
  } else if (underway && ++still == 164){
    giant_act(STRANDED);
    dim = 1;
    audio_effect(SFX_GIANT_GLASS_NOTE, 112);
  }
  scavenge();
}

/* Light travels through four separate rings. The dome contracts in the
 * shallows and opens again, at full brilliance, as it slips under the sea. */
void bell_draw(struct Frame* f){
  int awake = g_giant.who == GIANT_BELL;
  if (st.giants >> GIANT_BELL & 1 && !awake) return;
  int i = thing_find(THING_GIANT, GIANT_BELL);
  if (i == NONE) return;
  int x = awake ? g_giant.x : g_things[i].x, y = awake ? g_giant.y : g_things[i].y;
  int z = land_surface(x, y) + M(2);
  int fade = awake ? g_giant.over : 0;
  if (fade > 170) return;
  int dark = awake && !fade ? dim : 0;
  int size = 256 - fx_max(0, fade - 42) * 2;
  if (fade) z -= M(fade) / 7;
  if (in_sight(f, x, y, z, M(130), NULL)){
    int anim = dark ? THE_BELL_DIM : THE_BELL_PULSE;
    int step = g_beats / 16;
    struct FigureDraw* d = figure_add(f, FIG_THE_BELL, figure_wave(FIG_THE_BELL, anim, step), x, y, z);
    d->pose2 = (short)figure_wave(FIG_THE_BELL, anim, step + 1);
    d->mix = (short)((g_beats & 15) * 16);
    d->lamps = (1 << (4 - dark)) - 1;
    d->scale = (short)size;
    d->shine = 196;
    if (dark){
      d->look = LOOK_TINTED;
      d->tint = 0x535;
      d->much = (unsigned char)(dark * 46);
    }
    for (int j = dark; j < 4; ++j){
      int a = j * DEGREES(90);
      int radius = M(36) / 256 * size;
      glow_add(f, x + BYDIR(radius, fx_cos(a)), y + BYDIR(radius, fx_sin(a)), z + M(32) / 256 * size,
               (fade ? 9600 : g_time >= 1024 ? 2700 : 1300) + (fx_sin(g_beats * 512 + a) >> 5), VIOLET, GLOW_ROUND);
    }
  }
  if (!awake || fade) return;
  for (int k = 0; k < SCAVENGERS; ++k){
    struct Scavenger* s = &band[k];
    if (!s->age || !in_sight(f, s->x, s->y, s->z, M(25), NULL)) continue;
    int fig = k & 1 ? FIG_CARRIER : FIG_HOPPER;
    int anim = k & 1 ? CARRIER_WALK : s->z > s->floor + M(1) ? HOPPER_LEAP : HOPPER_SIT;
    struct FigureDraw* d = figure_add(f, fig, figure_wave(fig, anim, s->age / 9), s->x, s->y, s->z);
    figure_turn(d, s->yaw, 0, 0);
    d->scale = k & 1 ? 430 : 300;
    if (s->age < CALL_BEATS)
      glow_add(f, s->x, s->y, s->z + M(14), 2100 + (fx_sin(s->age * 2450) >> 4), 0x27F, GLOW_RING);
  }
}
