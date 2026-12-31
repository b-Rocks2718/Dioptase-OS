/* The shape of the Surface: where there is sea, which land a place belongs to, where rivers run
 * and how high the ground is (terra_in.h).
 *
 * Every biome has a function of its own that makes its ground: waves of sand, tables of rock with
 * sheer walls, a volcano, steps of grass. A place near a border takes from each land its share, so
 * that no wall stands between a desert and a wood. Then the sea and the rivers draw the ground
 * down to them, each biome in its way: a river that comes through tables of rock has cut a canyon,
 * one in a meadow lies in a wide dale. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define SEA_Q (TERRA_SEA * 256)      /* heights are in 256ths of a block here */

#define LAND_SLOTS 64
static struct Land lands[LAND_SLOTS];
#define POINT_SLOTS 1024             /* 32 x 32 of them: 256 blocks each way */
static struct Point points[POINT_SLOTS];
#define QUAD_SLOTS 256               /* 16 x 16: 128 blocks each way */
static struct Quad quads[QUAD_SLOTS];

/* What a biome makes of a river, the coast and its neighbours. */
struct Manner {
  int bank;                          /* how far the dale of a river reaches: blocks, and 16ths of a block for every block of height */
  int climb;
  int coast;                         /* blocks from the beach to where the land is as high as it wants to be */
  int trees;                         /* how much higher it looks from afar */
};
static struct Manner manners[BIOMES] = {
  {9, 26, 70, 0}, {8, 18, 50, 11}, {6, 14, 34, 9}, {10, 16, 60, 0}, {10, 20, 60, 0}, {3, 3, 22, 0}, {8, 18, 46, 10}, {4, 6, 30, 3},
  {4, 8, 34, 8}, {8, 14, 50, 0}, {6, 12, 44, 6}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0},
  {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0}, {8, 16, 50, 0},
  {8, 16, 50, 0}};

static int land_size;                /* LAND_SIZE or HOLLOW_LAND, and where in its cell a land has its middle: */
static int land_rim;                 /* so far from the side at least, */
static int land_room;                /* and then anywhere in so many blocks */

void map_begin(void){
  land_size = terra_realm == SB_HOLLOW ? HOLLOW_LAND : LAND_SIZE;
  land_rim = terra_realm == SB_HOLLOW ? 40 : 55;
  land_room = land_size - 2 * land_rim;
  for (int i = 0; i < LAND_SLOTS; ++i) lands[i].full = 0;
  for (int i = 0; i < POINT_SLOTS; ++i) points[i].full = 0;
  for (int i = 0; i < QUAD_SLOTS; ++i) quads[i].full = 0;
}

/* ---- lands ---- */

/* The biome of a land by its climate, and where strangeness is high one of the wonders. */
static int biome_of(int gx, int gz, unsigned dice){
  int warm = noise_uv(gx * 23000 + gz * 9000 + 1000003, gz * 23000 - gx * 9000 + 77003) + (int)(dice & 63) - 32;
  int wet = noise_uv(gx * 25000 - gz * 12000 + 5000011, gz * 25000 + gx * 12000 + 330007) + (int)(dice >> 6 & 63) - 32;
  int odd = noise_uv(gx * 29000 + gz * 15000 + 9000017, gz * 29000 - gx * 15000 + 990013) + (int)(dice >> 12 & 127) - 64;
  if (odd > 58){
    if (warm > 36) return wet > 0 ? BIOME_BLOSSOM : BIOME_ASHLANDS;
    if (warm < -36) return wet > 40 ? BIOME_CAPWOOD : BIOME_SHARDLANDS;
    return wet > 20 ? BIOME_CAPWOOD : wet > -30 ? BIOME_BLOSSOM : (dice >> 20 & 1) ? BIOME_SHARDLANDS : BIOME_ASHLANDS;
  }
  if (warm < -66) return wet > 40 ? BIOME_PINEFELL : BIOME_WHITE_CROWN;
  if (warm > 62) return wet > 70 ? BIOME_MIRE : wet > 10 ? BIOME_REDSTEPS : BIOME_DUNES;
  if (wet > 92) return BIOME_MIRE;
  if (warm < -30) return BIOME_PINEFELL;
  if (wet > 16) return BIOME_BROADWOOD;
  if (warm > 34 && wet < -40) return BIOME_REDSTEPS;
  return BIOME_MEADOW;
}

struct Land* land_at(int gx, int gz){
  struct Land* l = &lands[(gx & 7) | (gz & 7) << 3];
  if (l->full && l->gx == gx && l->gz == gz) return l;
  unsigned d = place_dice(gx, gz, 101);
  l->gx = gx;
  l->gz = gz;
  l->dice = d;
  l->X = gx * land_size + (gz & 1) * (land_size >> 1) + land_rim + (int)((d & 255) * (unsigned)land_room >> 8);
  l->Z = gz * land_size + land_rim + (int)((d >> 8 & 255) * (unsigned)land_room >> 8);
  l->biome = terra_realm == SB_HOLLOW ? hollow_biome(gx, gz) : terra_realm == SB_EDGE ? BIOME_EDGE : biome_of(gx, gz, d >> 12);
  l->cos = fx_cos((int)(d >> 20)) >> 8;
  l->sin = fx_sin((int)(d >> 20)) >> 8;
  l->full = 1;
  return l;
}

/* ---- points ---- */

/* Lands lie in rows, every other row half a land further, like bricks. */
#define LANDS_NEAR 7
static int near_x[14] = {-1, 0, 1, -1, 0, -1, 0, -1, 0, 1, 0, 1, 0, 1};   /* of an even row, of an odd one */
static int near_z[7] = {0, 0, 0, -1, -1, 1, 1};
#define BORDER 14                    /* blocks to either side over which two lands go into each other */

/* Which lands a place belongs to, and how much to each. */
static void share_out(struct Point* p, int X, int Z){
  int wx = X + (NOISE_A(X, Z, WAVE(210), 11) * 120 + NOISE_B(X, Z, WAVE(66), 12) * 40) / 256;
  int wz = Z + (NOISE_A(X, Z, WAVE(210), 13) * 120 + NOISE_B(X, Z, WAVE(66), 14) * 40) / 256;
  int gz = floor_div(wz, land_size);
  int gx = floor_div(wx - (gz & 1) * (land_size >> 1), land_size);
  int away[LANDS_NEAR];                      /* half the squared distance to each of the nine */
  int best = 0;
  for (int i = 0; i < LANDS_NEAR; ++i){
    struct Land* l = land_at(gx + near_x[(gz & 1) * LANDS_NEAR + i], gz + near_z[i]);
    int dx = wx - l->X;
    int dz = wz - l->Z;
    away[i] = (dx * dx + dz * dz) >> 1;
    if (away[i] < away[best]) best = i;
  }
  struct Land* home = land_at(gx + near_x[(gz & 1) * LANDS_NEAR + best], gz + near_z[best]);
  p->land_x[0] = (short)home->gx;
  p->land_z[0] = (short)home->gz;
  p->share[0] = BORDER * 16;
  int count = 1;
  for (int i = 0; i < LANDS_NEAR; ++i){
    if (i == best || away[i] - away[best] > 9000) continue;
    struct Land* l = land_at(gx + near_x[(gz & 1) * LANDS_NEAR + i], gz + near_z[i]);
    /* The distance to the line in the middle between the two, in 16ths. */
    int s = BORDER * 16 - (away[i] - away[best]) * 16 / fx_max(fx_near_hypot(l->X - home->X, l->Z - home->Z), 40);
    if (s <= 0) continue;
    int at = count < POINT_LANDS ? count : p->share[POINT_LANDS - 1] < s ? POINT_LANDS - 1 : -1;
    if (at < 0) continue;
    if (count < POINT_LANDS) count += 1;
    while (at > 1 && p->share[at - 1] < s){
      p->land_x[at] = p->land_x[at - 1];
      p->land_z[at] = p->land_z[at - 1];
      p->share[at] = p->share[at - 1];
      at -= 1;
    }
    p->land_x[at] = (short)l->gx;
    p->land_z[at] = (short)l->gz;
    p->share[at] = (short)s;
  }
  int all = 0;
  for (int i = 0; i < count; ++i) all += p->share[i];
  int rest = 256;
  for (int i = 1; i < POINT_LANDS; ++i){
    p->share[i] = i < count ? (short)(p->share[i] * 256 / all) : 0;
    rest -= p->share[i];
  }
  p->share[0] = (short)rest;
}

/* About how many 16ths of a block it is to the sea. */
static int coast_at(int X, int Z){
  int c = NOISE_A(X, Z, WAVE(1000), 1) * 21 + NOISE_B(X, Z, WAVE(420), 2) * 9 + NOISE_A(X, Z, WAVE(150), 3) * 4;
  return c + 900;
}

/* The noise whose lines of zero are the rivers. */
static int stream(int X, int Z){
  return NOISE_B(X, Z, WAVE(640), 4) * 4 + NOISE_A(X, Z, WAVE(230), 5);
}

/* How far it is to the middle of a river, 16ths of a block, signed: how far the noise is from
 * zero, by how fast it changes. */
static int river_at(int X, int Z){
  int n = stream(X, Z);
  if (n > 420 || n < -420) return n > 0 ? 3000 : -3000;
  int a = stream(X + 16, Z) - n;
  int b = stream(X, Z + 16) - n;
  int steep = fx_max(fx_near_hypot(a, b), 9);
  return fx_clamp(n * 256 / steep, -3000, 3000);
}

struct Point* point_at(int gx, int gz){
  struct Point* p = &points[(gx & 31) | (gz & 31) << 5];
  if (p->full && p->gx == gx && p->gz == gz) return p;
  int X = gx * 8;
  int Z = gz * 8;
  p->gx = gx;
  p->gz = gz;
  p->full = 1;
  p->far = 0;
  share_out(p, X, Z);
  if (terra_realm != SB_SURFACE){
    /* No water anywhere near. */
    p->coast = 1 << 14;
    p->river = 3000;
    return p;
  }
  p->coast = coast_at(X, Z);
  p->river = river_at(X, Z);
  /* No river runs through a volcano or over the highest peaks: it begins on their slopes. */
  struct Land* l = land_at(p->land_x[0], p->land_z[0]);
  if (l->biome == BIOME_ASHLANDS || l->biome == BIOME_WHITE_CROWN){
    int near = 150 - fx_near_hypot(X - l->X, Z - l->Z);
    if (near > 0) p->river += p->river < 0 ? -near * 16 : near * 16;
  }
  return p;
}

/* ---- the ground of each biome: 256ths of a block over the sea ---- */

/* What a function of ground says of a place besides its height. */
static int on;

/* The noises with long waves, up to SLOW of them for a biome, are worked out at the corners of a
 * quad only, and go evenly in between: that is half the work. */
#define SLOW 4
static void slow_noise(struct Land* l, int X, int Z, int* n){
  int b = l->biome;
  if (b == BIOME_MEADOW){
    n[0] = NOISE_A(X, Z, WAVE(210), 20);
    n[1] = NOISE_B(X, Z, WAVE(95), 21);
  } else if (b == BIOME_BROADWOOD){
    n[0] = NOISE_A(X, Z, WAVE(80), 23);
    n[1] = NOISE_B(X, Z, WAVE(200), 25);
  } else if (b == BIOME_PINEFELL){
    n[0] = NOISE_A(X, Z, WAVE(125), 26);
    n[1] = NOISE_B(X, Z, WAVE(190), 28);
  } else if (b == BIOME_WHITE_CROWN){
    int bend = NOISE_B(X, Z, WAVE(60), 30) >> 2;
    n[0] = NOISE_A(X + bend, Z - bend, WAVE(105), 31);
  } else if (b == BIOME_DUNES){
    n[0] = NOISE_A(X, Z, WAVE(130), 34);
    n[1] = NOISE_B(X, Z, WAVE(84), 36);
    n[2] = NOISE_A(X, Z, WAVE(240), 37);
  } else if (b == BIOME_REDSTEPS){
    n[0] = NOISE_A(X, Z, WAVE(150), 38) * 3 + NOISE_B(X, Z, WAVE(58), 39);
    n[1] = NOISE_B(X, Z, WAVE(180), 41);
  } else if (b == BIOME_CAPWOOD){
    n[0] = NOISE_A(X, Z, WAVE(74), 42);
    n[1] = NOISE_B(X, Z, WAVE(190), 44);
  } else if (b == BIOME_MIRE) n[0] = NOISE_B(X, Z, WAVE(90), 46);
  else if (b == BIOME_SHARDLANDS) n[0] = NOISE_A(X, Z, WAVE(160), 50);
  else if (b == BIOME_ASHLANDS){
    n[0] = NOISE_A(X, Z, WAVE(48), 51);
    n[1] = NOISE_A(X, Z, WAVE(90), 53);
    /* Runnels go down the flanks: this noise changes with the direction from the crater, and
     * only slowly with the distance. */
    int dx = X - l->X;
    int dz = Z - l->Z;
    int away = fx_max(fx_near_hypot(dx, dz), 8);
    n[2] = noise_uv(dx * 125000 / away + away * 150 + (int)(l->dice & 0xFFFFF), dz * 125000 / away - away * 100 + (int)(l->dice >> 8 & 0xFFFFF)) + (NOISE_B(X, Z, WAVE(40), 54) >> 3);
    n[3] = NOISE_B(X, Z, WAVE(210), 55);
  } else if (b == BIOME_BLOSSOM) n[0] = NOISE_A(X, Z, WAVE(140), 56) * 17 + NOISE_B(X, Z, WAVE(52), 57) * 5;
}

static int ground_meadow(int X, int Z, int* n){
  int far = n[0];
  int hill = far > 40 ? (far - 40) * (far - 40) >> 3 : 0;
  return 1500 + n[1] * 8 + NOISE_A(X, Z, WAVE(34), 22) * 2 + hill;
}

static int ground_broadwood(int X, int Z, int* n){
  return 2500 + n[0] * 11 + NOISE_B(X, Z, WAVE(30), 24) * 3 + n[1] * 7;
}

/* Steep hills with ribs of rock: ridges, cut into rough steps. */
static int ground_pinefell(int X, int Z, int* n){
  int r = 200 - fx_abs(n[0]) - (fx_abs(NOISE_B(X, Z, WAVE(52), 27)) >> 1);
  r = r > 0 ? r * r >> 7 : 0;        /* 0 .. 310 */
  int h = 2300 + r * 22 + n[1] * 9 + NOISE_A(X, Z, WAVE(21), 29) * 3;
  /* The upper half of every seven blocks is steeper than the lower. */
  int part = h % 1792;
  int step = soft((part - 700) >> 2);
  if (part > 700 && part < 1700 && r > 60) on = ON_BARE;
  return h - part + ((part >> 1) + step * 7 / 2);
}

/* A massif with its highest peak in the middle of the land; ridges run down from it, and
 * glaciers lie between them. */
static int ground_white_crown(struct Land* l, int X, int Z, int* n){
  int away = (int)fx_isqrt((unsigned)((X - l->X) * (X - l->X) + (Z - l->Z) * (Z - l->Z)));
  int up = 256 - away * 256 / 215;
  if (up < 0) up = 0;
  int ridge = 230 - fx_abs(n[0]) * 2;
  int fine = 128 - fx_abs(NOISE_B(X, Z, WAVE(38), 32)) * 2;
  int high = up * (up + 90) >> 8;    /* 0 .. 346 */
  int h = 2100 + high * 26 + (ridge * (high + 30) >> 4) + (fine * (high + 20) >> 5) + NOISE_A(X, Z, WAVE(17), 33) * 2;
  if (up > 50 && ridge < 30){
    /* The floor of a trough is filled up with ice. */
    on = ON_GLACIER;
    h += (30 - ridge) * (high + 30) >> 7;
  }
  return h;
}

/* Waves of sand, all in one direction: a long slope before the wind and a short one behind. */
static int ground_dunes(struct Land* l, int X, int Z, int* n){
  int along = X * l->cos + Z * l->sin + n[0] * 58 + NOISE_B(X, Z, WAVE(46), 35) * 12;
  int t = (along / 38) & 255;        /* 38 blocks from crest to crest */
  int high = 2400 + n[1] * 13;
  if (high < 300) high = 300;
  int s = t < 186 ? soft(t * 352 >> 8) : soft((256 - t) * 936 >> 8);
  return 1100 + (s * high >> 8) + n[2] * 6;
}

/* Tables of rock: a rolling height, cut into steps with sheer walls between them, and canyons. */
static int ground_redsteps(struct Land* l, int X, int Z, int* n){
  int raw = 5400 + n[0] * 21 + NOISE_A(X, Z, WAVE(24), 40) * 2;
  int cut = fx_abs(n[1]) - 9;
  if (cut < 30) raw = 500 + (raw - 500) * fx_max(cut, 0) / 30;
  if (raw < 500) raw = 500;
  /* Steps of four to seven blocks, not all alike: the dice of the land say how high each is. */
  int at = 300;
  for (int i = 0; ; ++i){
    int tall = 1024 + (int)(l->dice >> (i * 3 & 15) & 3) * 256;
    if (raw < at + tall){
      int part = raw - at;
      int foot = tall - 300;
      return at + (part < foot ? part >> 4 : (foot >> 4) + (part - foot) * (tall - (foot >> 4)) / 300);
    }
    at += tall;
  }
  return at;
}

/* Soft hollows between round humps. */
static int ground_capwood(int X, int Z, int* n){
  int a = n[0];
  int b = NOISE_B(X, Z, WAVE(31), 43);
  return 700 + (a * a >> 2) + fx_abs(b) * 5 + n[1] * 6;
}

/* Hummocks, and water a hand deep between them. */
static int ground_mire(int X, int Z, int* n){
  int h = -60 + NOISE_A(X, Z, WAVE(23), 45) * 2 + n[0] * 3;
  return h < -500 ? -500 : h;
}

/* Broken slabs, each tilted in its own way. */
static int ground_shards(int X, int Z, int* n){
  int wx = X + (NOISE_A(X, Z, WAVE(33), 47) >> 6);
  int wz = Z + (NOISE_B(X, Z, WAVE(33), 48) >> 6);
  int gx = floor_div(wx, 27);
  int gz = floor_div(wz, 27);
  int best = 0x7FFFFFFF;
  int second = 0x7FFFFFFF;
  int out = 0;
  for (int k = gz - 1; k <= gz + 1; ++k) for (int i = gx - 1; i <= gx + 1; ++i){
    unsigned d = place_dice(i, k, 49);
    int dx = wx - (i * 27 + (int)(d & 31) - 2);
    int dz = wz - (k * 27 + (int)(d >> 5 & 31) - 2);
    int away = dx * dx + dz * dz;
    if (away < best){
      second = best;
      best = away;
      out = (int)(d >> 10 & 2047) + dx * ((int)(d >> 21 & 31) * 6 - 93) + dz * ((int)(d >> 26 & 31) * 6 - 93);
    } else if (away < second) second = away;
  }
  if (second - best < 60) out -= (60 - (second - best)) * 10;
  return 1500 + out + n[0] * 11;
}

#define CRATER 21                    /* blocks from the middle to the rim */
/* A volcano in the middle of the land, with a lake of lava in its crater, runnels in its
 * flanks, and streams of lava in some of them. */
static int ground_ash(struct Land* l, int X, int Z, int* n){
  int dx = X - l->X;
  int dz = Z - l->Z;
  int away = (int)fx_isqrt((unsigned)((dx * dx + dz * dz) * 16)) + (n[0] >> 4);   /* quarters */
  int up = fx_max(0, 175 * 4 - away) * 256 / (175 * 4);
  int rough = NOISE_B(X, Z, WAVE(28), 52);
  int h = 1100 + (up * up >> 8) * 50 + up * 10 + n[1] * 5 + rough * 2;
  int run = fx_abs(n[2]) * fx_min(away, 480) / 240;
  if (away > CRATER * 4){
    if (run < 34) h -= (34 - run) * (30 + up / 3) >> 3;
    if (run < 9 && up > 24 && (n[3] > -20 || up > 170)) on = ON_LAVA;
    return h;
  }
  int rim = h;
  int in = CRATER * 4 - away;
  h = rim - in * 90;
  int lake = 13200 - 10 * 256;
  if (h < lake){
    h = lake;
    on = ON_LAVA;
  }
  return h;
}

#define PADDY 768                    /* the terraces are three blocks high */
/* Steps of grass that follow the hill, each with a rim and still water behind it. */
static int ground_blossom(int* n){
  int raw = 3000 + n[0];
  if (raw < 300) raw = 300;
  int part = raw % PADDY;
  if (part > 150 && part < 650) on = ON_PADDY;
  return raw - part + 200 + (part > 700 ? (part - 700) * 6 : 0);
}

/* The ground of a land; n are its slow noises there. */
static int ground(struct Land* l, int X, int Z, int* n){
  int b = l->biome;
  on = ON_SOIL;
  if (b == BIOME_MEADOW) return ground_meadow(X, Z, n);
  if (b == BIOME_BROADWOOD) return ground_broadwood(X, Z, n);
  if (b == BIOME_PINEFELL) return ground_pinefell(X, Z, n);
  if (b == BIOME_WHITE_CROWN) return ground_white_crown(l, X, Z, n);
  if (b == BIOME_DUNES) return ground_dunes(l, X, Z, n);
  if (b == BIOME_REDSTEPS) return ground_redsteps(l, X, Z, n);
  if (b == BIOME_CAPWOOD) return ground_capwood(X, Z, n);
  if (b == BIOME_MIRE) return ground_mire(X, Z, n);
  if (b == BIOME_SHARDLANDS) return ground_shards(X, Z, n);
  if (b == BIOME_ASHLANDS) return ground_ash(l, X, Z, n);
  return ground_blossom(n);
}

/* The floor of the sea so many 16ths from the coast (coast < 0): a shelf, a slope, the deep. */
static int sea_floor(int coast, int X, int Z){
  int out = -coast;
  int h = -(out < 640 ? out * 3 : 1920);                               /* 40 blocks: 7.5 deep */
  h += NOISE_A(X, Z, WAVE(40), 60) * fx_min(out, 640) >> 8;
  if (out > 1150) h -= soft((out - 1150) / 6) * 13 + NOISE_B(X, Z, WAVE(70), 61) * fx_min(out - 1150, 640) / 128;
  return fx_clamp(h, -26 * 256, out < 24 ? 0 : -300);
}

/* What the ground is at a place in the end, 256ths of a block over y = 0: `want` is what the
 * lands make of it, `m` how the first of them deals with water. `on` says what lies on top. */
static int with_water(int want, struct Manner* m, int coast, int river, int X, int Z){
  if (coast <= 0){
    on = ON_BED;
    return SEA_Q + sea_floor(coast, X, Z);
  }
  int near = coast >> 4;
  if (near < m->coast && want > 0){
    int beach = fx_min(coast * 5, 700);
    if (want > beach) want = beach + ((want - beach) * soft(fx_max(near - 7, 0) * 256 / (m->coast - 7)) >> 8);
    if (near < 9 && want < 900) on = ON_SHORE;
  }
  river = fx_abs(river);
  int wide = 52 + (near < 90 ? (90 - near) / 2 : 0);                   /* half of it, 16ths */
  if (river < wide){
    on = ON_BED;
    int deep = (wide - river) * 14;
    return SEA_Q - 60 - fx_min(deep, 600);
  }
  int dale = m->bank * 16 + (want > 0 ? want * m->climb >> 8 : 0);
  if (river - wide < dale){
    int bank = fx_min((river - wide) * 9 + 130, 500);
    int s = (river - wide) * 256 / dale;
    if (want > bank) want = bank + ((want - bank) * soft(s) >> 8);
    else if (want < 60 && river - wide < 40) want = 130;
    if (river - wide < 36) on = ON_BANK;
    else if (on == ON_PADDY || on == ON_LAVA) on = ON_SOIL;
  }
  return SEA_Q + want;
}

/* ---- quads ---- */

/* The place of a land in the quad's list; it is added if it is not there. */
static int list_land(struct Quad* q, int gx, int gz){
  for (int i = 0; i < q->count; ++i) if (q->land_x[i] == gx && q->land_z[i] == gz) return i;
  if (q->count == QUAD_LANDS) return 0;
  q->land_x[q->count] = gx;
  q->land_z[q->count] = gz;
  q->count += 1;
  return q->count - 1;
}

struct Quad* quad_at(int gx, int gz){
  struct Quad* q = &quads[(gx & 15) | (gz & 15) << 4];
  if (q->full && q->gx == gx && q->gz == gz) return q;
  if (terra_realm != SB_SURFACE){
    q->gx = gx;
    q->gz = gz;
    q->full = 1;
    if (terra_realm == SB_HOLLOW) hollow_quad(q);
    else edge_quad(q);
    return q;
  }
  static int share[20];              /* QUAD_LANDS for each corner */
  struct Point* corner[4];
  struct Land* land[QUAD_LANDS];
  corner[0] = point_at(gx, gz);
  corner[1] = point_at(gx + 1, gz);
  corner[2] = point_at(gx, gz + 1);
  corner[3] = point_at(gx + 1, gz + 1);
  q->gx = gx;
  q->gz = gz;
  q->full = 1;
  q->count = 0;
  q->cleft = NOISE_A(gx * 8 + 4, gz * 8 + 4, WAVE(260), 104);
  q->coast = 0x7FFFFFFF;
  q->river = 0x7FFFFFFF;
  for (int i = 0; i < 20; ++i) share[i] = 0;
  for (int i = 0; i < POINT_LANDS; ++i) for (int k = 0; k < 4; ++k)
    if (corner[k]->share[i]) share[list_land(q, corner[k]->land_x[i], corner[k]->land_z[i]) + k * QUAD_LANDS] += corner[k]->share[i];
  for (int k = 0; k < 4; ++k){
    q->coast = fx_min(q->coast, corner[k]->coast);
    q->river = fx_min(q->river, fx_abs(corner[k]->river));
  }
  /* The two sides of a river have different signs; it runs between corners that do. Where such
   * corners are far from any, one of them has only been moved away from it (point_at). */
  int stream_at[4];
  int low = 0x7FFFFFFF;
  int top = -0x7FFFFFFF;
  for (int k = 0; k < 4; ++k){
    stream_at[k] = corner[k]->river;
    low = fx_min(low, stream_at[k]);
    top = fx_max(top, stream_at[k]);
  }
  if (low < 0 && top > 0){
    if (top - low < 420) q->river = 0;
    else for (int k = 0; k < 4; ++k) stream_at[k] = fx_abs(stream_at[k]);
  }
  /* [land * 16 + corner * 4 + which], and at the column in hand. */
  static int slow[80];
  int now[SLOW];
  int dry = 0;
  for (int k = 0; k < 4; ++k) dry |= corner[k]->coast > 0;
  for (int i = 0; i < q->count; ++i){
    land[i] = land_at(q->land_x[i], q->land_z[i]);
    if (dry) for (int k = 0; k < 4; ++k) slow_noise(land[i], (gx + (k & 1)) * 8, (gz + (k >> 1)) * 8, slow + i * 16 + k * 4);
  }
  /* Everything that goes evenly from corner to corner is carried along each row by adding. */
  static int share_now[QUAD_LANDS];
  static int share_step[QUAD_LANDS];
  static int slow_now[20];           /* QUAD_LANDS * SLOW */
  static int slow_step[20];
  int lands = q->count;
  int slows = dry ? lands * SLOW : 0;
  for (int z = 0; z < 8; ++z){
    int u = 8 - z;
    int coast_now = corner[0]->coast * u + corner[2]->coast * z;
    int coast_step = corner[1]->coast * u + corner[3]->coast * z - coast_now;
    int river_now = stream_at[0] * u + stream_at[2] * z;
    int river_step = stream_at[1] * u + stream_at[3] * z - river_now;
    coast_now <<= 3;
    river_now <<= 3;
    if (lands > 1) for (int i = 0; i < lands; ++i){
      share_now[i] = share[i] * u + share[i + 10] * z;
      share_step[i] = share[i + 5] * u + share[i + 15] * z - share_now[i];
      share_now[i] <<= 3;
    }
    for (int i = 0; i < slows; ++i){
      int* of = slow + (i >> 2) * 16 + (i & 3);
      slow_now[i] = of[0] * u + of[8] * z;
      slow_step[i] = of[4] * u + of[12] * z - slow_now[i];
      slow_now[i] <<= 3;
    }
    for (int x = 0; x < 8; ++x){
      int X = gx * 8 + x;
      int Z = gz * 8 + z;
      int at = x + z * 8;
      int coast = coast_now >> 6;
      int river = river_now >> 6;
      int most = 0;
      int first = 0;
      int want = 0;
      int first_on = ON_SOIL;
      coast_now += coast_step;
      river_now += river_step;
      if (lands == 1){
        if (dry){
          for (int n = 0; n < SLOW; ++n){
            now[n] = slow_now[n] >> 6;
            slow_now[n] += slow_step[n];
          }
          on = ON_SOIL;
          if (coast > 0) want = ground(land[0], X, Z, now);
          first_on = on;
        }
      } else {
        int jitter = (int)(place_dice(X, Z, 62) & 63) - 32 + (NOISE_B(X, Z, WAVE(11), 63) >> 2);
        for (int i = 0; i < lands; ++i){
          int s = share_now[i] >> 6;
          share_now[i] += share_step[i];
          if (dry) for (int n = i * SLOW; n < i * SLOW + SLOW; ++n){
            now[n & 3] = slow_now[n] >> 6;
            slow_now[n] += slow_step[n];
          }
          if (s <= 0) continue;
          on = ON_SOIL;
          if (coast > 0) want += ground(land[i], X, Z, now) * s;
          /* Which of them has the say here is thrown for near the border, so that they mix. */
          int say = s + (((land[i]->gx + land[i]->gz) & 1) ? jitter : -jitter);
          if (say > most){
            most = say;
            first = i;
            first_on = s > 215 || on == ON_BARE ? on : ON_SOIL;
          }
        }
        want >>= 8;
      }
      on = first_on;
      int biome = land[first]->biome;
      int h = with_water(want, &manners[biome], coast, river, X, Z);
      int high = fx_clamp((h + 128) >> 8, 16, 122);
      if (coast <= 0) biome = coast < -1250 ? BIOME_DEEP : BIOME_SHALLOWS;
      else if (on == ON_SHORE) biome = BIOME_BEACH;
      if (high >= TERRA_SEA && on == ON_BED) on = biome == BIOME_SHALLOWS ? ON_SHORE : ON_BANK;
      if (high < TERRA_SEA && on != ON_BED) on = ON_BED;
      q->high[at] = (unsigned char)high;
      q->biome[at] = (unsigned char)biome;
      q->what[at] = (unsigned char)on;
    }
  }
  return q;
}

int map_height(int X, int Z){
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  return q->high[(X & 7) + (Z & 7) * 8];
}

struct Land* land_of(int X, int Z){
  struct Point* p = point_at((X + 4) >> 3, (Z + 4) >> 3);
  return land_at(p->land_x[0], p->land_z[0]);
}

/* Work out the height at a point, bare and as it is seen from afar. */
static void rough_out(struct Point* p){
  if (terra_realm == SB_EDGE){
    p->rough = 2;
    p->far = 2;
    return;
  }
  if (terra_realm == SB_HOLLOW){
    p->rough = hollow_rough(p);
    p->far = p->rough;
    return;
  }
  int x = p->gx * 8;
  int z = p->gz * 8;
  int want = 0;
  struct Land* l = land_at(p->land_x[0], p->land_z[0]);
  struct Manner* m = &manners[l->biome];
  if (p->coast > 0){
    for (int i = 0; i < POINT_LANDS; ++i){
      int n[SLOW];
      if (!p->share[i]) continue;
      struct Land* o = land_at(p->land_x[i], p->land_z[i]);
      slow_noise(o, x, z, n);
      want += ground(o, x, z, n) * p->share[i];
    }
    want >>= 8;
  }
  int h = with_water(want, m, p->coast, p->river, x, z);
  int trees = on == ON_SOIL && p->coast > 200 && h < 90 * 256 ? m->trees : 0;
  if (trees) trees = trees * 3 / 4 + (int)(place_dice(x, z, 64) & 3);
  p->rough = fx_clamp((h + 128) >> 8, 16, 122);
  p->far = fx_clamp(((h + 128) >> 8) + trees, TERRA_SEA, 126);
}

int map_far(int X, int Z){
  struct Point* p = point_at((X + 4) >> 3, (Z + 4) >> 3);
  if (!p->far) rough_out(p);
  return p->far;
}

int map_rough(int X, int Z){
  struct Point* p = point_at((X + 4) >> 3, (Z + 4) >> 3);
  if (!p->far) rough_out(p);
  return p->rough;
}

/* ---- the start ---- */

void map_start(int* X, int* y, int* Z, int* yaw){
  /* The lands around the middle of the world, nearest first: a meadow well away from the sea,
   * with a wood next to it, and if it can be something wonderful within reach. */
  int best = -10000;
  struct Land* wood = 0;
  int bx = 0;
  int bz = 0;
  for (int gz = -8; gz <= 8; ++gz) for (int gx = -8; gx <= 8; ++gx){
    struct Land l = *land_at(gx, gz);
    int c = coast_at(l.X, l.Z);
    int score = (l.biome == BIOME_MEADOW ? 400 : l.biome == BIOME_BROADWOOD ? -100 : -900) - (gx * gx + gz * gz) * 6;
    if (c < 1000) score -= 1000 - c / 2;
    int seen = 0;
    for (int i = 0; i < 9; ++i){
      struct Land* n = land_at(gx + i % 3 - 1, gz + i / 3 - 1);
      if (i == 4 || (seen >> n->biome & 1)) continue;
      seen |= 1 << n->biome;
      score += n->biome == BIOME_BROADWOOD ? 90 : n->biome >= BIOME_CAPWOOD ? 30 : 15;
    }
    if (score > best){
      best = score;
      bx = gx;
      bz = gz;
    }
  }
  struct Land home = *land_at(bx, bz);
  int near = 0x7FFFFFFF;
  for (int i = 0; i < 9; ++i){
    struct Land* n = land_at(bx + i % 3 - 1, bz + i / 3 - 1);
    int d = fx_near_hypot(n->X - home.X, n->Z - home.Z);
    if (n->biome == BIOME_BROADWOOD && d < near){
      near = d;
      wood = n;
    }
  }
  int tx = wood ? wood->X : home.X + 100;
  int tz = wood ? wood->Z : home.Z;
  /* From its middle towards the wood until its trees are near, and there the highest dry place. */
  int x = home.X;
  int z = home.Z;
  int len = fx_max(fx_near_hypot(tx - x, tz - z), 1);
  for (int i = 0; i < 30; ++i){
    int nx = home.X + (tx - home.X) * i * 6 / len;
    int nz = home.Z + (tz - home.Z) * i * 6 / len;
    if (land_of(nx + (tx - home.X) * 45 / len, nz + (tz - home.Z) * 45 / len)->biome != home.biome || map_height(nx, nz) < TERRA_SEA + 3) break;
    x = nx;
    z = nz;
  }
  int high = -1;
  *X = x;
  *Z = z;
  for (int dz = -24; dz <= 24; dz += 4) for (int dx = -24; dx <= 24; dx += 4){
    int h = map_height(x + dx, z + dz);
    if (terra_biome(x + dx, z + dz) != home.biome || h < TERRA_SEA + 2 || h > 80 || h <= high || cave_mouth(x + dx, z + dz) || site_stands(x + dx, z + dz, 3) || tree_near(x + dx, z + dz, 5)) continue;
    high = h;
    *X = x + dx;
    *Z = z + dz;
  }
  *y = map_height(*X, *Z);
  *yaw = fx_atan2(tz - *Z, tx - *X);
}
