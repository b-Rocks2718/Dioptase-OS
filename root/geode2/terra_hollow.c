/* The shape of the Hollow, and what its rock is (terra_in.h): a cavern without end.
 *
 * Every biome has a floor and a roof of its own: steps of moss, a sea of lava with black
 * beaches, thin walls of ringing stone, a plain under a vault, domes of ice, the squares of a
 * city. Where two meet, both go over into each other. Then come the cones that hang from the
 * roof and stand under it, and the pillars: they are widest above and below, and where floor and
 * roof have come together they are rock from end to end.
 *
 * Round most pillars a ledge winds up from the floor to the roof, four blocks wide and sixteen
 * higher with every turn, so whoever has feet gets everywhere. Bridges (terra_deep.c) go from
 * the ledge of one to that of the next. Geodes hang in pillars that are there for them alone,
 * with veins of their crystal that one sees from afar. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define HIGHEST 119                  /* the roof is rock from here on */
#define LEAST_ROOM 768               /* less air than so many 256ths between floor and roof is none */

/* ---- which land is where ---- */

/* The six stand in every block of three by two lands, each time in another order: whatever one
 * looks for is never far. */
int hollow_biome(int gx, int gz){
  int bx = floor_div(gx, 3);
  int bz = floor_div(gz, 2);
  unsigned d = place_dice(bx, bz, 210);
  int order[6];
  for (int i = 0; i < 6; ++i) order[i] = i;
  for (int i = 5; i > 0; --i){
    int k = (int)(d % (unsigned)(i + 1));
    int was = order[i];
    order[i] = order[k];
    order[k] = was;
    d = d / 7u;
  }
  return BIOME_GLOW_FOREST + order[gx - bx * 3 + (gz - bz * 2) * 3];
}

/* ---- pillars ---- */

#define PILLAR_SLOTS 64
static struct Pillar pillars[PILLAR_SLOTS];
#define FLARE 30                     /* blocks from its waist to where it is no more felt */
#define FLARES 121                   /* FLARE * 4 + 1 */
static short flare_low[FLARES];  /* how much higher the floor is so many quarters from the waist, 256ths */
static short flare_high[FLARES];       /* and how much lower the roof */
#define SPREADS 64
static unsigned char spread[SPREADS];    /* how far from the waist the foot is so many blocks high, quarters */

void hollow_begin(void){
  for (int i = 0; i < PILLAR_SLOTS; ++i) pillars[i].full = 0;
  for (int i = 0; i <= FLARE * 4; ++i){
    flare_low[i] = (short)(46 * 1024 / (i + 4) - 46 * 1024 / (FLARE * 4 + 4));
    flare_high[i] = (short)(80 * 1024 / (i + 4) - 80 * 1024 / (FLARE * 4 + 4));
  }
  for (int y = 0; y < SPREADS; ++y){
    int i = 0;
    while (i < 80 && flare_low[i] > y * 256) i += 1;
    spread[y] = (unsigned char)i;
  }
}

/* How many of 16 cells have a pillar, and how thick they are at the waist, by biome. */
static unsigned char pillar_chance[6] = {11, 9, 7, 3, 7, 12};
static unsigned char pillar_least[6] = {6, 5, 7, 13, 6, 9};
static unsigned char pillar_more[6] = {8, 7, 6, 8, 6, 6};

/* The geode whose pillar reaches a place: its colour, or -1. */
static int geode_pillar(int X, int Z, int reach, int* out){
  for (int c = HEART_VIOLET; c <= HEART_BLACK; ++c) if (geode_nearest(c, X, Z, reach, out)) return c;
  return -1;
}

struct Pillar* pillar_at(int cx, int cz){
  struct Pillar* p = &pillars[(cx & 7) | (cz & 7) << 3];
  if (p->full && p->cx == cx && p->cz == cz) return p;
  unsigned d = place_dice(cx, cz, 211);
  int at[3];
  p->cx = cx;
  p->cz = cz;
  p->full = 1;
  p->dice = d;
  p->X = cx * PILLAR_NET + 20 + (int)((d & 255) * 48 >> 8);
  p->Z = cz * PILLAR_NET + 20 + (int)((d >> 8 & 255) * 48 >> 8);
  int kind = land_of(p->X, p->Z)->biome - BIOME_GLOW_FOREST;
  p->there = (int)(d >> 16 & 15) < pillar_chance[kind] && geode_pillar(p->X, p->Z, 62, at) < 0;
  p->r = pillar_least[kind] + (int)((d >> 20 & 15) * pillar_more[kind] >> 4);
  p->y = map_rough(p->X, p->Z);
  p->phase = (int)(d >> 4 & 4095);
  p->turn = p->r < 7 || kind == 1 && (d >> 24 & 1) ? 0 : (d >> 25 & 1) ? 1 : -1;
  p->colour = -1;
  return p;
}

int pillars_near(int X0, int Z0, int X1, int Z1, int reach, struct Pillar* out, int most){
  int n = 0;
  int far = reach + 22;              /* none is thicker */
  for (int cz = floor_div(Z0 - far - 68, PILLAR_NET); cz <= floor_div(Z1 + far - 20, PILLAR_NET); ++cz) for (int cx = floor_div(X0 - far - 68, PILLAR_NET); cx <= floor_div(X1 + far - 20, PILLAR_NET); ++cx){
    struct Pillar* p = pillar_at(cx, cz);
    int r = p->r + reach;
    if (p->there && n < most && p->X + r >= X0 && p->X - r <= X1 && p->Z + r >= Z0 && p->Z - r <= Z1) out[n++] = *p;
  }
  int at[3];
  int middle_X = (X0 + X1) >> 1;
  int middle_Z = (Z0 + Z1) >> 1;
  int c = geode_pillar(middle_X, middle_Z, reach + 24 + ((X1 - X0) >> 1) + ((Z1 - Z0) >> 1), at);
  if (c >= 0 && n < most){
    struct Geode* g = geode_at(c, floor_div(at[0], GEODE_SIZE), floor_div(at[2], GEODE_SIZE));
    struct Pillar* p = &out[n++];
    p->there = 1;
    p->X = g->X;
    p->Z = g->Z;
    p->r = g->r + 6;
    p->y = map_rough(g->X, g->Z);
    p->phase = (int)(g->dice >> 9 & 4095);
    p->turn = (g->dice >> 8 & 1) ? 1 : -1;
    p->dice = g->dice;
    p->colour = c;
  }
  return n;
}

int hollow_pillar(int X, int Z, int room){
  static struct Pillar near[4];
  int n = pillars_near(X, Z, X, Z, room, near, 4);
  for (int i = 0; i < n; ++i) if (fx_near_hypot(X - near[i].X, Z - near[i].Z) < near[i].r + room) return 1;
  return 0;
}

/* The angle of a place seen from the middle of a pillar, the way its ledge goes up. */
static int pillar_angle(struct Pillar* p, int X, int Z){
  int a = fx_atan2(Z - p->Z, X - p->X) + p->phase;
  return (p->turn < 0 ? -a : a) & 4095;
}

int pillar_ledge(struct Pillar* p, int X, int Z, int k){ return p->y + (pillar_angle(p, X, Z) * LEDGE_RISE >> 12) + k * LEDGE_RISE; }

/* ---- floors and roofs, in 256ths of a block over y = 0 ---- */

static int floor_now;
static int roof_now;
static int on;

/* Steps of moss, four blocks high with slopes between them, under a rolling roof. */
static void shape_glow(int X, int Z){
  int raw = 34 * 256 + NOISE_A(X, Z, WAVE(96), 220) * 11 + NOISE_B(X, Z, WAVE(37), 221) * 3;
  int part = raw & 1023;
  floor_now = raw - part + (part < 640 ? part >> 3 : 80 + (part - 640) * 944 / 384);
  roof_now = 99 * 256 + NOISE_B(X, Z, WAVE(58), 222) * 12;
}

/* A sea of lava in the middle of the land, islands in it, and low black shores. */
static void shape_ember(struct Land* l, int X, int Z){
  int dx = X - l->X;
  int dz = Z - l->Z;
  int away = (int)fx_isqrt((unsigned)(dx * dx + dz * dz));
  int in = soft((150 - away) * 256 / 120);
  int raw = 28 * 256 + NOISE_A(X, Z, WAVE(74), 223) * 9 + NOISE_B(X, Z, WAVE(27), 224) * 5 - in * 9;
  int shore = 23 * 256;
  /* The beach is flat, and the bottom of the sea falls away behind it. */
  if (raw > shore && raw < shore + 1024) raw = shore + ((raw - shore) * (raw - shore) >> 10);
  floor_now = raw;
  roof_now = 106 * 256 + NOISE_B(X, Z, WAVE(66), 225) * 9;
}

/* Thin walls, high as towers, along lines that wind about; others hang down from the roof. */
static void shape_bell(int X, int Z){
  int base = 27 * 256 + NOISE_A(X, Z, WAVE(88), 226) * 4;
  int n = fx_abs(NOISE_A(X, Z, WAVE(60), 227));
  int gap = NOISE_B(X, Z, WAVE(70), 228);
  floor_now = base;
  roof_now = 104 * 256 + NOISE_B(X, Z, WAVE(80), 229) * 8;
  if (n < 24 && gap > -70){
    int high = 34 * 256 + NOISE_B(X, Z, WAVE(41), 230) * 34;
    int s = fx_min((24 - n) * 32, 256);
    if (gap < -30) high = high * (gap + 70) / 40;
    if (high > 0) floor_now += high * s >> 8;
    on = ON_WALL;
  }
  int m = fx_abs(NOISE_B(X, Z, WAVE(64), 231));
  if (m < 18){
    int down = 20 * 256 + NOISE_A(X, Z, WAVE(35), 232) * 26;
    if (down > 0) roof_now -= down * fx_min((18 - m) * 40, 256) >> 8;
  }
}

/* Wide and even, dust in long low waves, and far above it the vault. */
static void shape_bone(int X, int Z){
  floor_now = 30 * 256 + NOISE_A(X, Z, WAVE(130), 233) * 6 + NOISE_B(X, Z, WAVE(36), 234) * 3;
  roof_now = 114 * 256 + NOISE_B(X, Z, WAVE(90), 235) * 5;
}

/* Domes of ice side by side; where they meet the roof comes low and the floor rises. */
static void shape_frost(int X, int Z){
  int wx = X + (NOISE_A(X, Z, WAVE(40), 236) >> 5);
  int wz = Z + (NOISE_B(X, Z, WAVE(40), 237) >> 5);
  int gx = floor_div(wx, 50);
  int gz = floor_div(wz, 50);
  int best = 0x7FFFFFFF;
  int second = 0x7FFFFFFF;
  int tall = 0;
  for (int k = gz - 1; k <= gz + 1; ++k) for (int i = gx - 1; i <= gx + 1; ++i){
    unsigned d = place_dice(i, k, 238);
    int dx = wx - (i * 50 + 8 + (int)((d & 255) * 34 >> 8));
    int dz = wz - (k * 50 + 8 + (int)((d >> 8 & 255) * 34 >> 8));
    int away = dx * dx + dz * dz;
    if (away < best){
      second = best;
      best = away;
      tall = (int)(d >> 16 & 31);
    } else if (away < second) second = away;
  }
  int rim = (int)fx_isqrt((unsigned)second) - (int)fx_isqrt((unsigned)best);     /* 0 where two meet */
  int s = rim >= 26 ? 256 : 256 - ((26 - rim) * (26 - rim) * 256) / 676;
  floor_now = 27 * 256 + (rim < 12 ? (12 - rim) * (12 - rim) * 9 : 0) + (NOISE_A(X, Z, WAVE(22), 239) * fx_max(18 - rim, 0) >> 3);
  roof_now = 50 * 256 + (36 + tall) * s;
  if (rim > 14) on = ON_GLACIER;
}

/* Even squares eight blocks apart in height, and slopes from one to the next. */
static void shape_city(int X, int Z){
  int raw = 35 * 256 + NOISE_A(X, Z, WAVE(120), 240) * 16 + NOISE_B(X, Z, WAVE(50), 241) * 2;
  int part = raw & 2047;
  floor_now = raw - part + (part < 1500 ? 0 : (part - 1500) * 2048 / 548);
  roof_now = 108 * 256 + NOISE_B(X, Z, WAVE(60), 242) * 9;
}

static void shape(struct Land* l, int X, int Z){
  int b = l->biome;
  on = ON_SOIL;
  if (b == BIOME_GLOW_FOREST) shape_glow(X, Z);
  else if (b == BIOME_EMBER_COAST) shape_ember(l, X, Z);
  else if (b == BIOME_BELL_CANYON) shape_bell(X, Z);
  else if (b == BIOME_BONE_PLAIN) shape_bone(X, Z);
  else if (b == BIOME_FROST_GROTTO) shape_frost(X, Z);
  else shape_city(X, Z);
}

int hollow_rough(struct Point* p){
  int all = 0;
  int roof = 0;
  for (int i = 0; i < POINT_LANDS; ++i){
    if (!p->share[i]) continue;
    struct Land* l = land_at(p->land_x[i], p->land_z[i]);
    shape(l, p->gx * 8, p->gz * 8);
    all += (floor_now >> 4) * p->share[i];
    roof += (roof_now >> 4) * p->share[i];
  }
  p->roof = fx_clamp((roof + 2048) >> 12, 20, HIGHEST);
  return fx_clamp((all + 2048) >> 12, 8, 100);
}

int hollow_far(int X, int Z){
  int floor = map_rough(X, Z);
  struct Point* p = point_at((X + 4) >> 3, (Z + 4) >> 3);
  return fx_max(floor, sea_top) | p->roof << 8 | (land_at(p->land_x[0], p->land_z[0])->biome - BIOME_GLOW_FOREST) << 16;
}

/* Of 256 cells of nine blocks so many have a cone hanging from the roof, how long they are at
 * most, and how many stand on the floor. */
static unsigned char cone_chance[6] = {60, 70, 0, 26, 150, 20};
static unsigned char cone_long[6] = {12, 16, 0, 30, 20, 8};
static unsigned char cone_stands[6] = {0, 26, 0, 0, 40, 0};
#define CONE_NET 9

static void cones(int kind, int X, int Z){
  int cx = floor_div(X, CONE_NET);
  int cz = floor_div(Z, CONE_NET);
  unsigned d = place_dice(cx, cz, 243);
  int n = (int)(d & 255);
  int hangs = n < cone_chance[kind];
  int stands = 255 - n < cone_stands[kind];
  if (!hangs && !stands) return;
  int r = 1 + (int)(d >> 8 & 1) + (cone_long[kind] > 25);
  int dx = X - cx * CONE_NET - 3 - (int)(d >> 9 & 3);
  int dz = Z - cz * CONE_NET - 3 - (int)(d >> 11 & 3);
  int away = dx * dx + dz * dz;
  if (away > r * r + 1) return;
  int len = 3 + (int)((d >> 13 & 255) * cone_long[kind] >> 8);
  int here = len * 256 * (r * r + 2 - away) / (r * r + 2);
  if (hangs) roof_now -= here;
  else {
    floor_now += here >> 1;
    on = ON_BARE;
  }
}

/* What the pillars make of floor and roof at a place. */
static void with_pillars(struct Pillar* near, int count, int X, int Z){
  for (int i = 0; i < count; ++i){
    struct Pillar* p = &near[i];
    int dx = X - p->X;
    int dz = Z - p->Z;
    int most = p->r + FLARE;
    int flat = dx * dx + dz * dz;
    if (flat >= most * most) continue;
    int t = (int)fx_isqrt((unsigned)flat * 16) - p->r * 4 + (NOISE_A(X, Z, WAVE(19), 244) >> 5);
    if (t >= FLARE * 4) continue;
    if (t <= 0){
      floor_now = HIGHEST * 256;
      on = ON_BARE;
      return;
    }
    floor_now += flare_low[t];
    roof_now -= flare_high[t];
    if (t < 40) on = ON_BARE;
  }
}

/* The land's place in the quad's list; it is added if it is not there. */
static int list_land(struct Quad* q, int gx, int gz){
  for (int i = 0; i < q->count; ++i) if (q->land_x[i] == gx && q->land_z[i] == gz) return i;
  if (q->count == QUAD_LANDS) return 0;
  q->land_x[q->count] = gx;
  q->land_z[q->count] = gz;
  q->count += 1;
  return q->count - 1;
}

#define NEAR_PILLARS 6
void hollow_quad(struct Quad* q){
  static struct Pillar near[NEAR_PILLARS];
  static int share[20];              /* QUAD_LANDS for each corner */
  struct Land* land[QUAD_LANDS];
  int X0 = q->gx * 8;
  int Z0 = q->gz * 8;
  q->coast = 1 << 14;
  q->river = 3000;
  q->cleft = 0;
  q->count = 0;
  for (int i = 0; i < 20; ++i) share[i] = 0;
  for (int k = 0; k < 4; ++k){
    struct Point* p = point_at(q->gx + (k & 1), q->gz + (k >> 1));
    for (int i = 0; i < POINT_LANDS; ++i) if (p->share[i]) share[list_land(q, p->land_x[i], p->land_z[i]) + k * QUAD_LANDS] += p->share[i];
  }
  int count = pillars_near(X0, Z0, X0 + 7, Z0 + 7, FLARE, near, NEAR_PILLARS);
  for (int i = 0; i < q->count; ++i) land[i] = land_at(q->land_x[i], q->land_z[i]);
  for (int z = 0; z < 8; ++z) for (int x = 0; x < 8; ++x){
    int X = X0 + x;
    int Z = Z0 + z;
    int first = 0;
    int first_on;
    if (q->count == 1){
      shape(land[0], X, Z);
      first_on = on;
    } else {
      int floor = 0;
      int roof = 0;
      int most = -1000;
      int jitter = (int)(place_dice(X, Z, 62) & 63) - 32 + (NOISE_B(X, Z, WAVE(11), 63) >> 2);
      first_on = ON_SOIL;
      for (int i = 0; i < q->count; ++i){
        int s = ((share[i] * (8 - x) + share[i + 5] * x) * (8 - z) + (share[i + 10] * (8 - x) + share[i + 15] * x) * z) >> 6;
        if (s <= 0) continue;
        shape(land[i], X, Z);
        floor += floor_now * s;
        roof += roof_now * s;
        int say = s + (((land[i]->gx + land[i]->gz) & 1) ? jitter : -jitter);
        if (say <= most) continue;
        most = say;
        first = i;
        first_on = s > 200 ? on : ON_SOIL;
      }
      floor_now = floor >> 8;
      roof_now = roof >> 8;
    }
    on = first_on;
    int biome = land[first]->biome;
    cones(biome - BIOME_GLOW_FOREST, X, Z);
    with_pillars(near, count, X, Z);
    int at = x + z * 8;
    int high = fx_clamp((floor_now + 128) >> 8, 8, HIGHEST);
    int roof = fx_clamp((roof_now + 128) >> 8, 10, HIGHEST);
    if (roof_now - floor_now < LEAST_ROOM || roof < high + 2) roof = high;
    q->high[at] = (unsigned char)high;
    q->roof[at] = (unsigned char)roof;
    q->biome[at] = (unsigned char)biome;
    q->what[at] = (unsigned char)on;
  }
}

/* ---- what it is made of ---- */

struct Stuff {
  unsigned char top;                 /* the ground, */
  unsigned char other;               /* another kind of it, in patches, */
  unsigned char third;               /* and one in spots */
  unsigned char under;
  unsigned char rock;                /* pillars and walls, */
  unsigned char band;                /* layers in them, */
  unsigned char roof;                /* the roof, */
  unsigned char roof_too;            /* and patches of it */
};
static struct Stuff stuffs[6] = {
  {BLOCK_HOLLOWMOSS, BLOCK_ROSEMOSS, BLOCK_HOLLOWROCK, BLOCK_HOLLOWROCK, BLOCK_HOLLOWROCK, BLOCK_MOSSROCK, BLOCK_HOLLOWROCK, BLOCK_HOLLOWMOSS},
  {BLOCK_SOOT, BLOCK_BASALT, BLOCK_ASH, BLOCK_BASALT, BLOCK_BASALT, BLOCK_SLAG, BLOCK_BASALT, BLOCK_EMBERCRUST},
  {BLOCK_VIOLETROCK, BLOCK_BELLSTONE, BLOCK_SLATE, BLOCK_VIOLETROCK, BLOCK_BELLSTONE, BLOCK_VIOLETROCK, BLOCK_VIOLETROCK, BLOCK_BELLSTONE},
  {BLOCK_ASH, BLOCK_SALT, BLOCK_BONE, BLOCK_CHALK, BLOCK_CHALK, BLOCK_DRIPSTONE, BLOCK_MUDSTONE, BLOCK_DRIPSTONE},
  {BLOCK_SNOW, BLOCK_ICE, BLOCK_BLUE_ICE, BLOCK_BLUE_ICE, BLOCK_BLUE_ICE, BLOCK_ICE, BLOCK_BLUE_ICE, BLOCK_SNOW},
  {BLOCK_HOLLOWBRICK, BLOCK_HOLLOWROCK, BLOCK_OLD_TILE, BLOCK_HOLLOWROCK, BLOCK_HOLLOWROCK, BLOCK_HOLLOWBRICK, BLOCK_HOLLOWROCK, BLOCK_HOLLOWBRICK}};

static short crystal_of[4] = {BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_RED, BLOCK_CRYSTAL_OPAL, BLOCK_CRYSTAL_BLACK};

/* Fill [a, b) of a column. */
static void fill(unsigned char* col, int a, int b, int type){
  unsigned four = (unsigned)type * 0x01010101u;
  while (a < b && (a & 3)) col[a++] = (unsigned char)type;
  for (; a + 4 <= b; a += 4) *(unsigned*)(col + a) = four;
  while (a < b) col[a++] = (unsigned char)type;
}

/* The turns of a pillar's ledge in a column: rock to walk on, and air over it. */
static void ledges(struct Pillar* p, unsigned char* col, int X, int Z, int high, int roof, struct Stuff* s){
  int dx = X - p->X;
  int dz = Z - p->Z;
  int most = p->r + 22;
  int flat = dx * dx + dz * dz;
  if (!p->turn || flat > most * most || flat < (p->r - 2) * (p->r - 2)) return;
  int t = (int)fx_isqrt((unsigned)flat * 16) - p->r * 4;
  int y = pillar_ledge(p, X, Z, 0);
  for (int k = 0; k < 7; ++k, y += LEDGE_RISE){
    int over = y - p->y;
    if (over >= SPREADS + 16 || y + 4 > HIGHEST) break;
    int in = t - (over < SPREADS ? spread[over] : 0);
    if (in < -5 || in > 13) continue;
    if (roof > high && y < high - 8) continue;                           /* under the open floor beside it */
    if (over > 24 && y + 4 > roof && roof > high && in > 7) break;       /* it goes on as a passage in the rock */
    int thin = in > 9;
    for (int u = y - (thin ? 1 : 2); u < y; ++u) if (u >= high) col[u] = s->rock;
    for (int u = y; u < y + 5 && u < HIGHEST; ++u) col[u] = u < sea_top ? BLOCK_LAVA : BLOCK_AIR;
    if (y > sea_top && in < 9) col[y - 1] = s->top == BLOCK_ASH ? BLOCK_CHALK : s->top;
  }
}

static void column(unsigned char* col, int X, int Z, struct Pillar* near, int count){
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  int at = (X & 7) + (Z & 7) * 8;
  int h = q->high[at];
  int roof = q->roof[at];
  int kind = q->biome[at] - BIOME_GLOW_FOREST;
  int what = q->what[at];
  struct Stuff* s = &stuffs[kind];
  unsigned dice = place_dice(X, Z, 70);
  int patch = NOISE_A(X, Z, WAVE(34), 245) + (int)(dice & 31) - 16;
  int vein = NOISE_B(X, Z, WAVE(23), 246);
  fill(col, 0, 2, BLOCK_RIND_BLACK);
  fill(col, 2, fx_min(h, 20), BLOCK_DEEPSTONE);
  fill(col, 20, h, s->rock);
  /* Layers in what stands upright. */
  if (h > 44){
    int shift = (vein >> 4) + 64;
    for (int y = 30; y < h; ++y) if (((y + shift) % 13) < 2) col[y] = s->band;
  }
  int top = s->top;
  if (patch > 40) top = s->other;
  else if (vein > 105) top = s->third;
  if (kind == 1){
    if (h < sea_top + 2 && vein > 20) top = BLOCK_EMBERCRUST;
    else if (h > sea_top + 9 && patch < -40) top = BLOCK_EMBERCRUST;
  } else if (kind == 4 && what == ON_GLACIER) top = vein > 60 ? BLOCK_SNOW : patch > 0 ? BLOCK_ICE : BLOCK_BLUE_ICE;
  if (what == ON_WALL && h > 34) top = s->rock;
  if (roof > h && what != ON_BARE) fill(col, fx_max(h - 3, 2), h - 1, s->under);
  if (what == ON_BARE && h > 52) top = s->rock;
  col[h - 1] = (unsigned char)top;
  if (roof > h){
    int air = h;
    if (h < sea_top){
      fill(col, h, sea_top, BLOCK_LAVA);
      air = sea_top;
    }
    if (roof <= air) roof = air;
    fill(col, air, roof, BLOCK_AIR);
  } else roof = h;
  fill(col, roof, WORLD_H, s->roof);
  if (patch > (kind == 1 ? 90 : 50)) fill(col, roof, fx_min(roof + 2, WORLD_H), s->roof_too);
  if (what == ON_WALL && h > 40 && q->roof[at] > h - 1){
    /* A way through the wall. */
    int n = fx_abs(NOISE_B(X, Z, WAVE(47), 247));
    int base = (27 * 256 + NOISE_A(X, Z, WAVE(88), 226) * 4 + 128) >> 8;
    if (n < 26) for (int y = base; y < base + 5 + (26 - n) / 4; ++y) col[y] = BLOCK_AIR;
  }
  for (int i = 0; i < count; ++i) ledges(&near[i], col, X, Z, h, q->roof[at], s);
  /* Veins of crystal in the pillar of a geode. */
  for (int i = 0; i < count; ++i){
    if (near[i].colour < 0 || q->roof[at] > h) continue;
    int n = fx_abs(NOISE_A(X * 2, Z * 2, WAVE(31), 248));
    if (n < 16) for (int y = 34 + (int)(dice >> 8 & 7); y < 96; ++y) if (col[y] != BLOCK_AIR && ((y + n + (vein >> 3)) & 31) < 14) col[y] = (unsigned char)crystal_of[near[i].colour - HEART_VIOLET];
  }
}

void hollow_part(int tx, int tz, int part){
  static struct Pillar near[NEAR_PILLARS];
  int row = (part >> 1) * TERRA_ROWS;
  int from = (part & 1) * TERRA_PART_WIDE;
  int X0 = tx * TILE_CELLS + from;
  int Z0 = tz * TILE_CELLS + row;
  int count = pillars_near(X0, Z0, X0 + TERRA_PART_WIDE - 1, Z0 + TERRA_ROWS - 1, 23, near, NEAR_PILLARS);
  for (int z = 0; z < TERRA_ROWS; ++z) for (int x = 0; x < TERRA_PART_WIDE; ++x)
    column(win_column(tx, tz, from + x, row + z), X0 + x, Z0 + z, near, count);
}

/* ---- where one arrives ---- */

/* How far one sees southwards from a height in front of a pillar, 0 .. 12, and is it another land
 * that one sees? */
static int prospect(int X, int y, int Z){
  int own = land_of(X, Z)->biome;
  int score = 0;
  for (int far = 8; far <= 96; far += 8){
    int what = hollow_far(X, Z + far);
    if (hollow_pillar(X, Z + far, 2) || (what & 255) > y - 4 || (what >> 8 & 255) < y + 9) break;
    score += 1;
  }
  return score + (land_of(X, Z + 130)->biome != own) * 3;
}

void terra_arrive(int* X, int* y, int* Z, int high){
  if (high){
    int cx = floor_div(*X, PILLAR_NET);
    int cz = floor_div(*Z, PILLAR_NET);
    int best = 5;
    int to_X = *X;
    int to_Z = *Z;
    for (int i = 0; i < 25; ++i){
      struct Pillar p = *pillar_at(cx + i % 5 - 2, cz + i / 5 - 2);
      if (!p.there || !p.turn) continue;
      int out = p.Z + p.r + 1;
      int h = pillar_ledge(&p, p.X, out, 0);
      if (h < p.y + 10) h += LEDGE_RISE;
      int score = prospect(p.X, h, out) - fx_near_hypot(p.X - *X, p.Z - *Z) / 50;
      if (score <= best) continue;
      best = score;
      to_X = p.X;
      to_Z = out + spread[h - p.y] / 4;
      *y = h;
    }
    *X = to_X;
    *Z = to_Z;
    if (*y > 0) return;
  }
  for (int r = 0; r < 90; r += 2) for (int i = 0; i < 16; ++i){
    int x = *X + (fx_cos(i * 256) * r >> FIX_SHIFT);
    int z = *Z + (fx_sin(i * 256) * r >> FIX_SHIFT);
    struct Quad* q = quad_at(x >> 3, z >> 3);
    int at = (x & 7) + (z & 7) * 8;
    if (q->high[at] <= sea_top || q->roof[at] < q->high[at] + 8 || q->what[at] == ON_BARE || q->what[at] == ON_WALL) continue;
    *X = x;
    *Z = z;
    return;
  }
}
