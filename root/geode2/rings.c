/* Rings of light (game.h). In the Hush nothing shines, and one sees what sounds.
 *
 * A sound is a ring that runs out from where it was made, twenty blocks a second, bright
 * at its edge, with a glow behind it that fades. What the player does sounds at the
 * player: the renderer adds the light of their lamp by its distance from the eye, so such
 * a ring is nothing but another table of brightness by distance, made anew for every
 * picture. A bell is a source of light like a lamp post; how much of its light is seen
 * depends on how much is left of it at a place, and that is a table too: the ring runs
 * through it. The lamps that burn are the only exception: they are always seen, for a
 * few blocks around them. */
#include "game.h"
#include "air.h"

#define RINGS_MAX 12
#define BELL_REACH 18                /* blocks; what a bell lights */
#define RING_EDGE 24                 /* eighths of a block behind the edge in which light changes quickly */
#define TRAIL 168                    /* eighths of a block behind the edge until all is dark */
struct Ring {
  int start;                         /* the tick it began in; 0 for a free place */
  int reach;                         /* blocks */
  int bell;                          /* 1: a bell at x, y, z (blocks); 0: the player */
  int x;
  int y;
  int z;
};
static struct Ring rings[RINGS_MAX];
static int on;                       /* the world has no other light */
static int bells;                    /* rings of bells there were in the last tick */
static unsigned char way[64];        /* glow at a corner -> how far from its source, in 32nds of the reach */
#define POOL_FROM 36                 /* the glow at a corner from which on a burning lamp is seen without any sound: six blocks around it */
#define POOL_RISE 6
static unsigned char pool[64];

int rings_only(void){ return on; }

void rings_dark(int dark){
  on = dark;
  bells = 0;
  for (int i = 0; i < RINGS_MAX; ++i) rings[i].start = 0;
  for (int i = 0; i < 64; ++i){
    way[i] = (unsigned char)light_way(i);
    pool[i] = (unsigned char)fx_max((i - POOL_FROM) * POOL_RISE, 0);
  }
  if (dark) air_lamp_hue(236, 186, 333);
}

/* A place for a new ring: a free one, or that of the oldest. */
static struct Ring* ring_new(int reach){
  int best = 0;
  for (int i = 1; i < RINGS_MAX; ++i) if (rings[i].start < rings[best].start) best = i;
  struct Ring* r = &rings[best];
  if (r->start && r->bell) light_remove(r->x, r->y, r->z);
  r->start = g_ticks;
  r->reach = reach;
  r->bell = 0;
  return r;
}

void rings_shift(int dx, int dz){
  for (int i = 0; i < RINGS_MAX; ++i){
    rings[i].x -= dx;
    rings[i].z -= dz;
  }
}

void ring_here(int reach){
  if (!on) return;
  /* Who is weak is not heard far. */
  ring_new(fx_max(reach * (pl.lamp + LAMP_FULL) / (2 * LAMP_FULL), 2));
}

/* A ring that runs out from a block. */
static void ring_at(int x, int y, int z, int reach, int hue){
  if (!on) return;
  for (int i = 0; i < RINGS_MAX; ++i){
    struct Ring* r = &rings[i];
    if (r->start && r->bell && r->x == x && r->y == y && r->z == z){
      r->start = g_ticks;
      return;
    }
  }
  struct Ring* r = ring_new(reach);
  r->bell = 1;
  r->x = x;
  r->y = y;
  r->z = z;
  r->start = g_ticks + 5;                                             /* the light has to be worked out first */
  light_add(x, y, z, reach, hue);
}

void ring_from(int x, int y, int z){ ring_at(x, y, z, BELL_REACH, HUE_VIOLET); }

void ring_small(int x, int y, int z){ ring_at(x, y, z, 7, HUE_VIOLET); }

void ring_rose(int x, int y, int z){ ring_at(x, y, z, 12, HUE_ROSE); }

/* How bright a ring is so many eighths of a block from where it began: nothing before its
 * edge, much at it, and less and less behind. */
static int brightness(struct Ring* r, int far){
  int behind = ((g_ticks - r->start) * 45 >> 4) - far;
  if (behind < 0 || behind > TRAIL || far > r->reach << 3) return 0;
  int strong = 252 - 110 * far / (r->reach << 3);
  return behind < 8 ? strong : strong * (TRAIL - behind) * 3 / (TRAIL * 4);
}

int ring_light(int x, int y, int z){
  int best = 0;
  for (int i = 0; i < RINGS_MAX; ++i){
    struct Ring* r = &rings[i];
    if (!r->start) continue;
    int dx = r->bell ? (r->x << FIX_SHIFT) + FIX_HALF - x : pl.x - x;
    int dy = r->bell ? (r->y << FIX_SHIFT) + FIX_HALF - y : pl.y + EYE_HEIGHT - y;
    int dz = r->bell ? (r->z << FIX_SHIFT) + FIX_HALF - z : pl.z - z;
    best = fx_max(best, brightness(r, fx_near_hypot(fx_near_hypot(dx, dz), dy) >> 13));
  }
  return best;
}

void rings_tick(void){
  struct Lighting* l = g_lighting;
  int now = 0;
  if (!on) return;
  l->lamp_scale = 256;
  for (int i = 0; i < 256; ++i) l->lamp[i] = 0;
  for (int i = 0; i < 64; ++i) l->glow[i] = pool[i];
  for (int i = 0; i < RINGS_MAX; ++i){
    struct Ring* r = &rings[i];
    if (!r->start) continue;
    int edge = (g_ticks - r->start) * 45 >> 4;
    if (edge > (r->reach << 3) + TRAIL){
      r->start = 0;
      if (r->bell) light_remove(r->x, r->y, r->z);
      continue;
    }
    if (!r->bell){
      int to = fx_min(fx_min(edge, r->reach << 3), 255);
      for (int k = fx_max(edge - TRAIL, 0); k <= to; ++k) l->lamp[k] = (unsigned char)fx_max(l->lamp[k], brightness(r, k));
      continue;
    }
    now += 1;
    for (int k = 1; k < 64; ++k) l->glow[k] = (unsigned char)fx_max(l->glow[k], brightness(r, way[k] * r->reach >> 2));
  }
  /* Floors and ceilings are kept ready, so those near a bell have to be made again: half
   * of the rows in one tick, half in the next; a quarter while the ring is through and
   * only its glow fades. */
  l->curves += 1;
  if (now || bells){
    for (int i = 0; i < RINGS_MAX; ++i){
      struct Ring* r = &rings[i];
      if (!r->bell || !(r->start || bells != now)) continue;
      int every = r->start && ((g_ticks - r->start) * 45 >> 4) > (r->reach << 3) + RING_EDGE ? 4 : 2;
      light_near(r->x, r->z, r->reach + 1, every, g_ticks % every);
    }
  }
  if (now == bells || !(g_ticks & 1)) bells = now;
}
