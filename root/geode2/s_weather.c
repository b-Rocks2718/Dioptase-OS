/* Weather, and what floats in the air of a land (sand.h).
 *
 * Whether it rains is a slow noise over time and place, the same for everybody who is there
 * at that hour. What falls, and what drifts about when nothing falls, belongs to the biome:
 * pollen over a meadow and fireflies there at night, spores in the capwood, petals, ash.
 *
 * Nothing of that is kept anywhere. A flake is a number; where it is follows from the number
 * and the clock, taken round in a box that goes along with the eye, so it stands in the world
 * and not before one's nose, and costs nothing while nobody looks. */
#include "game.h"
#include "sand.h"

/* Something that fills the air. */
struct Flakes {
  short count;                       /* in the box at full strength */
  short size;                        /* 16ths of a block */
  short glow;                        /* 0: solid, else like struct Spot */
  short tones[3];
  int vx;                            /* 16.16 blocks a tick */
  int vy;
  int vz;
  int sway;                          /* it swings by so much */
  unsigned char from_sky;            /* 1: only under the open sky */
  unsigned char blinks;              /* 1: it goes out and lights up again */
  unsigned char tail;                /* so many spots one behind the other; 0: a streak */
  unsigned char bits;                /* they fill a box so wide: 20 for 16 blocks, 21 for 32 */
};
#define AIR_RAIN 0
#define AIR_SNOW 1
#define AIR_SAND 2
#define AIR_ASH 3
#define AIR_PETALS 4
#define AIR_SPORES 5
#define AIR_POLLEN 6
#define AIR_FIREFLIES 7
#define AIR_LEAVES 8
#define AIR_GLIMMER 9
#define AIR_PLANKTON 10
#define AIR_DUST 11
#define AIR_EMBERS 12
#define AIR_GLOWDUST 13
#define AIR_KINDS 14
static struct Flakes airs[AIR_KINDS] = {
  {200, 11, 3, {0xEB9, 0xFCA, 0xDA8}, 1400, -23000, 500, 0, 1, 0, 0, 20},
  {190, 1, 0, {0xFFF, 0xFED, 0xEDC}, 900, -3200, 600, 24000, 1, 0, 1, 20},
  {90, 1, 4, {0x8BE, 0x9CF, 0x7AD}, 22000, -700, 5000, 9000, 1, 0, 3, 20},
  {60, 1, 0, {0x444, 0x666, 0x223}, 700, -1500, 300, 20000, 1, 0, 1, 20},
  {50, 2, 0, {0xDAF, 0xECF, 0xC8E}, 1300, -1400, 500, 40000, 1, 0, 1, 21},
  {44, 2, 5, {0xFA6, 0xC8F, 0xFC8}, 200, 420, 100, 30000, 0, 0, 1, 21},
  {24, 1, 4, {0x9EF, 0xBFF, 0xCFF}, 900, 80, 500, 30000, 1, 0, 1, 21},
  {90, 3, 8, {0x6EC, 0x5DE, 0x7FD}, 60, 30, 40, 60000, 0, 1, 1, 21},
  {12, 2, 0, {0x36B, 0x48C, 0x359}, 1100, -1700, 300, 50000, 1, 0, 1, 21},
  {30, 1, 7, {0xFDB, 0xFBE, 0xFFD}, 40, 160, 60, 20000, 0, 1, 1, 21},
  {60, 1, 3, {0xDC9, 0xCB8, 0xEDB}, 130, 60, 90, 20000, 0, 0, 1, 20},
  {16, 1, 2, {0x9AB, 0xABC, 0x89A}, 60, -40, 40, 18000, 0, 0, 1, 20},
  {44, 1, 7, {0x37F, 0x25E, 0x5AF}, 400, 1100, 200, 24000, 0, 1, 1, 21},
  {50, 2, 6, {0xEE5, 0xDC4, 0xC7F}, 120, 260, 60, 34000, 0, 1, 1, 21}};

/* What a biome has in its air: by day, by night, and what falls when it rains there (-1:
 * nothing). */
struct Climate {
  signed char day;
  signed char night;
  signed char falls;
};
static struct Climate climates[BIOMES] = {
  {AIR_POLLEN, AIR_FIREFLIES, AIR_RAIN}, {AIR_LEAVES, AIR_FIREFLIES, AIR_RAIN}, {-1, -1, AIR_SNOW}, {-1, AIR_GLIMMER, AIR_SNOW},
  {AIR_DUST, -1, AIR_SAND}, {AIR_DUST, -1, -1}, {AIR_SPORES, AIR_SPORES, AIR_RAIN}, {AIR_POLLEN, AIR_FIREFLIES, AIR_RAIN},
  {AIR_GLIMMER, AIR_GLIMMER, AIR_RAIN}, {AIR_ASH, AIR_EMBERS, AIR_ASH}, {AIR_PETALS, AIR_PETALS, AIR_RAIN}, {-1, -1, AIR_RAIN},
  {-1, -1, AIR_RAIN}, {-1, -1, AIR_RAIN}, {-1, -1, -1}, {-1, -1, -1},
  {AIR_GLOWDUST, AIR_GLOWDUST, -1}, {AIR_EMBERS, AIR_EMBERS, -1}, {AIR_DUST, AIR_DUST, -1}, {AIR_ASH, AIR_ASH, -1},
  {AIR_SNOW, AIR_SNOW, -1}, {AIR_DUST, AIR_DUST, -1}, {-1, -1, -1}, {-1, -1, -1},
  {AIR_GLIMMER, AIR_GLIMMER, -1}};

#define TURN_TIME 5400               /* ticks from one state of the weather to the next */
#define REGION 480                   /* blocks from one weather to another */
#define CLOUDS_FROM 118              /* of 0 .. 255: from here on the sky closes */
#define FALLS_FROM 160               /* and from here on something falls */
static int cloud;                    /* how closed the sky is, 0 .. 256 */
static int falls;                    /* how much falls, 0 .. 256 */
static int drift;                    /* what floats about, how much of it, 0 .. 256 */
static int air_now = -1;             /* AIR_* of both */
static int falls_now = -1;
static int flash;                    /* ticks of lightning left */
static int thunder;                  /* ticks until it is heard */

#define FAIR_TURNS 3                 /* a new world begins with a fair morning */

/* A number for a corner of the noise, 0 .. 255. */
static int corner(int t, int x, int z){
  if (t < FAIR_TURNS) return CLOUDS_FROM / 2;
  unsigned h = (unsigned)t * 374761393u + (unsigned)x * 668265263u + (unsigned)z * 2246822519u + sb.seed * 3266489917u;
  h = (h ^ h >> 13) * 1274126177u;
  return (int)((h ^ h >> 16) & 255);
}

/* Between corners in place and time: the weather here and now, 0 .. 255. */
static int weather_at(int X, int Z){
  int time = sb.day * (DAY_TICKS / TURN_TIME) + sb.time / TURN_TIME;
  int part = sb.time % TURN_TIME * 256 / TURN_TIME;
  int cx = (X >= 0 ? X : X - REGION + 1) / REGION;
  int cz = (Z >= 0 ? Z : Z - REGION + 1) / REGION;
  int fx = (X - cx * REGION) * 256 / REGION;
  int fz = (Z - cz * REGION) * 256 / REGION;
  int sum = 0;
  for (int k = 0; k < 2; ++k){
    int a = corner(time + k, cx, cz) * (256 - fx) + corner(time + k, cx + 1, cz) * fx;
    int b = corner(time + k, cx, cz + 1) * (256 - fx) + corner(time + k, cx + 1, cz + 1) * fx;
    sum += ((a >> 8) * (256 - fz) + (b >> 8) * fz >> 8) * (k ? part : 256 - part);
  }
  return sum >> 8;
}

int weather_cloud(void){ return cloud; }
int weather_flash(void){ return flash; }
int weather_falls(void){ return falls > 40 ? falls_now : -1; }

/* Is the open sky over a place of the window? */
static int open_sky(int x, int y, int z){
  if (y < 0 || y >= WORLD_H || x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) return 0;
  int lite = g_lite[(CELL(x, z) << COLUMN_SHIFT) + y];
  return !(lite & LITE_BLOCKED) && LITE_SUN(lite) == SUN_MAX;
}

void weather_tick(void){
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  if (flash > 0) flash -= 1;
  if (thunder > 0 && --thunder == 0) audio_effect(SFX_THUNDER, 210);
  if (g_ticks % 8 == 0){
    int biome = terra_biome(win_x + px, win_z + pz);
    struct Climate* c = &climates[biome];
    int w = win_realm != SB_SURFACE ? 0 : sb.weather ? (sb.weather == 1 ? 0 : sb.weather == 2 ? 150 : 230) : weather_at(win_x + px, win_z + pz);
    int want = fx_clamp((w - CLOUDS_FROM) * 5, 0, 256);
    int wet = c->falls >= 0 ? fx_clamp((w - FALLS_FROM) * 6, 0, 256) : 0;
    wet = fx_min(wet, fx_max(cloud - 130, 0) * 2);                     /* first the clouds, then the rain */
    int air = sky_night() > 128 ? c->night : c->day;
    cloud += fx_clamp(want - cloud, -3, 3);
    /* What is in the air changes over only when it has thinned out. */
    if (c->falls != falls_now && falls > 0) wet = 0;
    else falls_now = c->falls;
    falls += fx_clamp(wet - falls, -6, 6);
    int much = air == air_now && falls < 100 ? 256 : 0;
    if (air != air_now && !drift){
      air_now = air;
      much = 256;
    }
    drift += fx_clamp(much - drift, -10, 10);
  }
  int out = open_sky(px, (pl.y + pl.eye) >> FIX_SHIFT, pz);
  if (falls > 60 && falls_now == AIR_RAIN){
    /* Drops burst on the ground around. */
    for (int k = 0; k < 2; ++k){
      int x = px + fx_random(&g_seed, 17) - 8;
      int z = pz + fx_random(&g_seed, 17) - 8;
      if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_W - 1) continue;
      int y = (int)MARCH_FLOOR(g_march[CELL(x, z)]);
      while (y < WORLD_H - 2 && !open_sky(x, y, z)) y += 1;
      int dx = fx_random(&g_seed, FIX_ONE);
      int dz = fx_random(&g_seed, FIX_ONE);
      if (fx_abs((y << FIX_SHIFT) - pl.y) < 9 << FIX_SHIFT) spark((x << FIX_SHIFT) + dx, (y << FIX_SHIFT) + 3000, (z << FIX_SHIFT) + dz, 0, 1500, 0, 0xEB9, 7, 3);
    }
    if (falls > 220 && !thunder && !flash && fx_random(&g_seed, 1300) == 0){
      flash = 5;
      thunder = 30 + fx_random(&g_seed, 100);
    }
  }
  if (g_ticks % 8 == 4){
    int wind = falls_now == AIR_SAND || falls_now == AIR_SNOW ? falls * 3 / 4 : 0;
    /* It is windy high up. */
    wind = fx_max(wind, out ? fx_clamp(((pl.y >> FIX_SHIFT) - 84) * 6, 0, 130) : 0);
    audio_hum(HUM_WIND, out ? wind : wind / 3);
    audio_hum(HUM_RAIN, falls_now == AIR_RAIN ? falls * (out ? 130 : 48) >> 8 : 0);
  }
}

#define HIGH_BITS 20                 /* the box is 16 blocks high */
#define NEAREST 78000                /* so far before the eye they begin: closer a speck would fill the picture */
/* One kind of flakes around the eye, `much` of 256 of them. */
static void fill_air(struct Frame* f, int kind, int much){
  struct Flakes* a = &airs[kind];
  int box = 1 << a->bits;
  int high = 1 << HIGH_BITS;
  int n = a->count * much >> 8;
  /* The middle of the box lies before the eye: what is behind one costs nothing. */
  int ahead_x = fx_cos(f->cam.yaw) * (a->bits == 20 ? 7 : 12);
  int ahead_z = fx_sin(f->cam.yaw) * (a->bits == 20 ? 7 : 12);
  int here_x = (win_x << FIX_SHIFT) + f->cam.x + ahead_x;
  int here_z = (win_z << FIX_SHIFT) + f->cam.z + ahead_z;
  /* More of the box is over the eye than under it: down there is the ground. */
  int below = f->cam.pitch < -200 || kind == AIR_PLANKTON ? high / 2 : high / 5;
  int c = fx_cos(f->cam.yaw) >> 8;
  int s = fx_sin(f->cam.yaw) >> 8;
  for (int i = 0; i < n && f->spots + a->tail < SPOTS_MAX - 40; ++i){
    unsigned h = (unsigned)i * 2654435761u + (unsigned)kind * 40503u;
    h = (h ^ h >> 15) * 2246822519u;
    unsigned h2 = (h ^ h >> 13) * 3266489917u;
    unsigned h3 = (h2 ^ h2 >> 14) * 374761393u;
    h ^= h >> 16;
    h2 ^= h2 >> 15;
    h3 ^= h3 >> 16;
    int turn = g_ticks * (3 + (int)(h2 & 7)) + (int)(h3 & ANGLE_MASK);
    int sway_x = a->sway ? FXMUL(fx_sin(turn & ANGLE_MASK), a->sway) : 0;
    int sway_z = a->sway ? FXMUL(fx_cos(turn & ANGLE_MASK), a->sway) : 0;
    int dx = ((int)h + a->vx * g_ticks + sway_x - here_x + box / 2 & box - 1) - box / 2 + ahead_x;
    int dz = ((int)h2 + a->vz * g_ticks + sway_z - here_z + box / 2 & box - 1) - box / 2 + ahead_z;
    if ((dx >> 8) * c + (dz >> 8) * s < NEAREST) continue;
    int dy = ((int)h3 + a->vy * g_ticks - f->cam.y & high - 1) - below;
    int x = f->cam.x + dx;
    int y = f->cam.y + dy;
    int z = f->cam.z + dz;
    int bx = x >> FIX_SHIFT;
    int by = y >> FIX_SHIFT;
    int bz = z >> FIX_SHIFT;
    if (a->from_sky ? !open_sky(bx, by, bz) : world_get(bx, by, bz) != (kind == AIR_PLANKTON ? BLOCK_WATER : BLOCK_AIR)) continue;
    int glow = a->glow;
    if (a->blinks){
      int beat = fx_sin((g_ticks * (17 + (int)(h & 15)) + (int)(h3 >> 7 & ANGLE_MASK)) & ANGLE_MASK);
      if (beat < 0) continue;
      glow = glow * (beat >> 8) >> 8;
      if (!glow) continue;
    }
    for (int k = 0; k < fx_max(a->tail, 1); ++k){
      struct Spot* p = &f->spot[f->spots++];
      p->x = x - a->vx * k / 2;
      p->y = y - a->vy * k / 2;
      p->z = z - a->vz * k / 2;
      p->size = a->size;
      p->colour = a->tones[i % 3];
      p->glow = (short)fx_max(glow - k, glow ? 1 : 0);
      p->over = (short)(a->tail ? 0 : SPOT_STREAK);
    }
  }
}

void weather_draw(struct Frame* f){
  if (g_lighting->under) fill_air(f, AIR_PLANKTON, 256);
  else {
    if (falls > 0 && falls_now >= 0) fill_air(f, falls_now, falls);
    if (drift > 0 && air_now >= 0) fill_air(f, air_now, drift);
  }
  if (flash > 1) f->white = fx_max(f->white, flash);
}
