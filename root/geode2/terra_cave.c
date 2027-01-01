/* What is hollow under the Surface (terra_in.h).
 *
 * - Tunnels: where two noises in space are both near zero, which is along winding lines. The
 *   noises are known on a net of 5 x 8 x 5 blocks and go evenly in between. A slow noise says
 *   where there are many and where none.
 * - Halls: one in most cells of 132 blocks, with an even floor, pillars, sometimes a lake, each
 *   made of what its land gives: dripstone, glowing caps, ice, ember or roots. From most of
 *   them a way leads up to the day, so that one always finds a mouth not far off.
 * - Clefts: narrow lenses cut 20 and more deep into the land, open to the sky.
 *
 * None of them comes near the bottom of the sea or of a river, and lava lies in the deepest. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define NET 5
#define LEVELS 13                    /* of 8 blocks: up to y 96 */
#define NET_LINES 2
#define NET_WIDE 4                   /* for half a row of a tile */
#define NET_ALL 104                  /* LEVELS * NET_LINES * NET_WIDE */
#define NET_LINE 52
/* The second line of the net is the first one of the next five rows: it is kept, for each half
 * of a row, with the place it is for. */
struct Line {
  int x;
  int z;
  int full;
  short a[NET_LINE];
  short b[NET_LINE];
};
static struct Line kept_lines[2];
static short net_a[NET_ALL];
static short net_b[NET_ALL];
static int rows_from;                /* world Z of the first of the five rows */
static int rows_x;
static int many;                     /* how wide tunnels are around here; 0: there are none */

#define HALL_SLOTS 64
static struct Hall halls[HALL_SLOTS];
#define NEAR_HALLS 9
/* Those that reach into these rows: copies, for the table may need their places while we are
 * still at it. */
static struct Hall near_halls[NEAR_HALLS];
static int near_count;

#define DEEPEST 5                    /* nothing is hollow below; lava stands in what is not over it */
#define LAVA_TOP 7
#define WAY_RISE 150                 /* 256ths of a block that the way to the day climbs with each block */
#define WAY_MOST 104

void cave_begin(void){
  kept_lines[0].full = 0;
  kept_lines[1].full = 0;
  for (int i = 0; i < HALL_SLOTS; ++i) halls[i].full = 0;
}

/* ---- halls ---- */

struct Hall* hall_at(int cx, int cz){
  struct Hall* h = &halls[(cx & 7) | (cz & 7) << 3];
  if (h->full && h->cx == cx && h->cz == cz) return h;
  unsigned d = place_dice(cx, cz, 100);
  h->cx = cx;
  h->cz = cz;
  h->full = 1;
  h->dice = d;
  h->X = cx * HALL_SIZE + 24 + (int)((d & 255) * 84 >> 8);
  h->Z = cz * HALL_SIZE + 24 + (int)((d >> 8 & 255) * 84 >> 8);
  h->wide = 11 + (int)(d >> 16 & 7);
  h->high = 8 + (int)(d >> 19 & 7);
  h->y = 12 + (int)(d >> 22 & 15);
  h->way = 0;
  int ground = map_rough(h->X, h->Z);
  int biome = land_of(h->X, h->Z)->biome;
  struct Point* p = point_at((h->X + 4) >> 3, (h->Z + 4) >> 3);
  /* On high land it may lie higher. */
  if (ground > 70) h->y += (int)(d >> 26 & 15) + 4;
  if (h->y + h->high > ground - 9) h->y = ground - 9 - h->high;
  h->there = h->y >= 9 && (d >> 30) != 0 && !(biome == BIOME_ASHLANDS && fx_near_hypot(h->X - land_of(h->X, h->Z)->X, h->Z - land_of(h->X, h->Z)->Z) < 50);
  h->kind = biome == BIOME_WHITE_CROWN ? HALL_ICE : biome == BIOME_ASHLANDS || h->y < 13 ? HALL_EMBER : biome == BIOME_CAPWOOD || biome == BIOME_MIRE ? HALL_GLOW :
            biome == BIOME_BROADWOOD || biome == BIOME_PINEFELL ? ((d >> 28 & 1) ? HALL_ROOTS : HALL_GLOW) : (d >> 28 & 3) == 0 ? HALL_GLOW : HALL_DRIP;
  if (!h->there || p->coast < 640) return h;
  /* The way up: of two directions the one that is sooner in the open, on dry land. */
  for (int k = 0; k < 2; ++k){
    int a = (int)(d >> 5 & 4095) + k * 1700;
    int cos = fx_cos(a) >> 8;
    int sin = fx_sin(a) >> 8;
    for (int t = 28; t < WAY_MOST; t += 6){
      int X = h->X + (cos * t >> 8);
      int Z = h->Z + (sin * t >> 8);
      int up = h->y + (t * WAY_RISE >> 8);
      int g = map_rough(X, Z);
      struct Point* o = point_at((X + 4) >> 3, (Z + 4) >> 3);
      if (o->coast < 480 || fx_abs(o->river) < 640 || g < TERRA_SEA + 3) break;
      if (up < g) continue;
      int on = land_at(o->land_x[0], o->land_z[0])->biome;
      if (on == BIOME_MIRE || on == BIOME_BLOSSOM) break;
      if (h->way && h->way <= t + 8) break;
      h->way = t + 8;
      h->cos = cos;
      h->sin = sin;
      h->mouth_X = X;
      h->mouth_Z = Z;
      break;
    }
  }
  return h;
}

/* The halls that reach into a square, with their ways up, into near_halls. */
static void halls_near(int X0, int Z0, int X1, int Z1){
  near_count = 0;
  int cx = floor_div((X0 + X1) / 2, HALL_SIZE);
  int cz = floor_div((Z0 + Z1) / 2, HALL_SIZE);
  for (int i = 0; i < 9; ++i){
    struct Hall* h = hall_at(cx + i % 3 - 1, cz + i / 3 - 1);
    if (!h->there) continue;
    int far_x = h->X + (h->way ? h->cos * h->way >> 8 : 0);
    int far_z = h->Z + (h->way ? h->sin * h->way >> 8 : 0);
    int r = h->wide + 5;
    if (fx_max(h->X, far_x) + r < X0 || fx_min(h->X, far_x) - r > X1 || fx_max(h->Z, far_z) + r < Z0 || fx_min(h->Z, far_z) - r > Z1) continue;
    near_halls[near_count++] = *h;
  }
}

int cave_mouth(int X, int Z){
  if (terra_realm != SB_SURFACE) return 0;
  int cx = floor_div(X, HALL_SIZE);
  int cz = floor_div(Z, HALL_SIZE);
  for (int i = 0; i < 9; ++i){
    struct Hall* h = hall_at(cx + i % 3 - 1, cz + i / 3 - 1);
    if (h->there && h->way && fx_near_hypot(X - h->mouth_X, Z - h->mouth_Z) < 15) return 1;
  }
  if (quad_at(X >> 3, Z >> 3)->cleft < 48) return 0;
  int n = NOISE_A(X, Z, WAVE(260), 104);
  return n > 60 && fx_abs(NOISE_B(X, Z, WAVE(120), 105)) < (n - 60) / 3 + 8;
}

/* ---- the net of the two noises ---- */

void cave_rows(int X0, int Z0){
  rows_x = X0;
  rows_from = Z0;
  halls_near(X0, Z0, X0 + TERRA_PART_WIDE - 1, Z0 + TERRA_ROWS - 1);
  int tile = floor_div(X0, TILE_CELLS) * TILE_CELLS;
  int n = NOISE_B(tile + 15, Z0 + 2, WAVE(330), 101) + 40;
  many = n <= -20 ? 0 : fx_min(13 + (n >> 3), 26);
  if (!many) return;
  struct Line* l = &kept_lines[X0 != tile];
  int first = l->full && l->x == X0 && l->z == Z0;
  if (first) for (int i = 0; i < NET_LINE; ++i){
    net_a[i] = l->a[i];
    net_b[i] = l->b[i];
  }
  int at = first ? NET_LINE : 0;
  for (int z = first; z < NET_LINES; ++z) for (int x = 0; x < NET_WIDE; ++x){
    int u = (X0 + x * NET) * 4 + (Z0 + z * NET) * 3;
    int v = (Z0 + z * NET) * 4 - (X0 + x * NET) * 3;
    for (int y = 0; y < LEVELS; ++y){
      /* Flat rather than steep, so that one can walk in them. */
      net_a[at] = (short)noise_space(u * WAVE(52), y * 8 * (65536 / 27), v * WAVE(52));
      net_b[at] = (short)noise_space(u * WAVE(44) + 7000003, y * 8 * (65536 / 34) + 900001, v * WAVE(44) + 3000017);
      at += 1;
    }
  }
  l->x = X0;
  l->z = Z0 + NET;
  l->full = 1;
  for (int i = 0; i < NET_LINE; ++i){
    l->a[i] = net_a[i + NET_LINE];
    l->b[i] = net_b[i + NET_LINE];
  }
}

/* ---- one column ---- */

/* What floors and roofs of tunnels are made of around here: the stone itself, or something
 * that belongs to the land. */
static int lining(int biome, int y, int patch){
  if (y < 14) return patch > 20 ? BLOCK_EMBERCRUST : BLOCK_BASALT;
  if (biome == BIOME_WHITE_CROWN) return patch > 0 ? BLOCK_BLUE_ICE : BLOCK_ICE;
  if (biome == BIOME_CAPWOOD) return patch > 30 ? BLOCK_GLOWMOSS : BLOCK_MOSS;
  if (patch > 70) return BLOCK_DRIPSTONE;
  if (patch < -75) return BLOCK_MOSS;
  if (patch > 40 && y < 40) return BLOCK_GRAVEL;
  return 0;
}

/* Hollow out [a, b) of a column, with something else for its floor and roof. */
static void hollow(unsigned char* col, int a, int b, int floor, int roof){
  if (a < DEEPEST) a = DEEPEST;
  if (a >= b) return;
  for (int y = a; y < b; ++y) col[y] = y < LAVA_TOP ? BLOCK_LAVA : BLOCK_AIR;
  if (floor && a > DEEPEST && col[a - 1] != BLOCK_AIR && col[a - 1] != BLOCK_LAVA) col[a - 1] = (unsigned char)floor;
  if (roof && b < WORLD_H && col[b] != BLOCK_AIR && col[b] != BLOCK_WATER) col[b] = (unsigned char)roof;
}

static void tunnels(unsigned char* col, int X, int Z, int most, int biome){
  int x = X - rows_x;
  int z = Z - rows_from;
  int i = x / NET;
  int fx = x - i * NET;
  int w0 = (NET - fx) * (NET - z);
  int w1 = fx * (NET - z);
  int w2 = (NET - fx) * z;
  int w3 = fx * z;
  int p = i * LEVELS;
  int q = p + NET_WIDE * LEVELS;
  int a0 = net_a[p] * w0 + net_a[p + LEVELS] * w1 + net_a[q] * w2 + net_a[q + LEVELS] * w3;    /* 25ths */
  int near = many * 25;
  int open = -1;                     /* where the hollow began that goes on */
  int patch = -1000;
  for (int k = 0; k + 1 < LEVELS && k * 8 < most; ++k){
    p += 1;
    q += 1;
    int a1 = net_a[p] * w0 + net_a[p + LEVELS] * w1 + net_a[q] * w2 + net_a[q + LEVELS] * w3;
    int from = a0;
    a0 = a1;
    if ((from > near && a1 > near || from < -near && a1 < -near) && open < 0) continue;
    int b0 = net_b[p - 1] * w0 + net_b[p - 1 + LEVELS] * w1 + net_b[q - 1] * w2 + net_b[q - 1 + LEVELS] * w3;
    int b1 = net_b[p] * w0 + net_b[p + LEVELS] * w1 + net_b[q] * w2 + net_b[q + LEVELS] * w3;
    if ((b0 > near && b1 > near || b0 < -near && b1 < -near) && open < 0) continue;
    int step_a = (a1 - from) >> 3;
    int step_b = (b1 - b0) >> 3;
    for (int y = k * 8; y < k * 8 + 8; ++y){
      int in = fx_abs(from) + fx_abs(b0) < near && y < most;
      from += step_a;
      b0 += step_b;
      if (in && open < 0) open = y;
      else if (!in && open >= 0){
        if (patch == -1000) patch = NOISE_A(X, Z, WAVE(48), 102);
        /* Nothing lower than one can walk through. */
        if (y - open >= 2) hollow(col, open, fx_max(y, fx_min(open + 3, most)), lining(biome, open, patch), lining(biome, y, patch + 20));
        open = -1;
      }
    }
  }
  if (open >= 0 && most - open >= 2) hollow(col, open, most, 0, 0);
}

/* The share of a hall and of its way up in a column. */
static void hall_part(struct Hall* h, unsigned char* col, int X, int Z, int most, int ground){
  int dx = X - h->X;
  int dz = Z - h->Z;
  int d = dx * dx + dz * dz;
  int wide = h->wide * h->wide;
  int rough = NOISE_A(X, Z, WAVE(14), 106);
  int edge = wide + (rough * h->wide >> 4);
  unsigned dice = place_dice(X, Z, 107);
  if (d < edge && most > h->y + 2){
    int in = 256 - d * 256 / edge;   /* 256 in the middle */
    int s = in > 128 ? 256 - ((256 - in) * (256 - in) >> 8) : in * 3 / 2;
    int roof = h->y + 2 + (h->high * s >> 8) + (rough >> 6);
    int floor = h->y + (in < 50 ? (50 - in) / 14 : 0) + (rough > 90);
    int lake = (h->dice >> 13 & 3) != 0 && NOISE_B(X, Z, WAVE(26), 108) > 34 && in > 40;
    if (roof > most) roof = most;
    static short floors[5] = {BLOCK_DRIPSTONE, BLOCK_MOSS, BLOCK_ICE, BLOCK_BASALT, BLOCK_LOAM};
    static short others[5] = {BLOCK_STONE, BLOCK_GLOWMOSS, BLOCK_BLUE_ICE, BLOCK_EMBERCRUST, BLOCK_MOSS};
    static short pillars[5] = {BLOCK_DRIPSTONE, BLOCK_MOSSROCK, BLOCK_BLUE_ICE, BLOCK_BASALT, BLOCK_OLDROOT};
    int kind = h->kind;
    int lining = rough > 30 ? others[kind] : floors[kind];
    if (lake){
      floor = h->y - 3 + (rough > 40);
      hollow(col, floor, roof, floors[kind], pillars[kind]);
      for (int y = fx_max(floor, DEEPEST); y < h->y; ++y) col[y] = kind == HALL_EMBER ? BLOCK_LAVA : BLOCK_WATER;
      if (kind == HALL_ICE) col[h->y - 1] = BLOCK_ICE;
    } else {
      hollow(col, floor, roof, lining, pillars[kind]);
      /* Pillars, and what hangs and stands. */
      int post = NOISE_B(X, Z, WAVE(12), 109);
      if (post > 118 && in > 20) for (int y = floor; y < roof; ++y) col[y] = (unsigned char)pillars[kind];
      else if (kind != HALL_GLOW && (dice & 31) == 0){
        int up = 1 + (int)(dice >> 5 & 3);
        for (int y = floor; y < floor + up && y < roof - 3; ++y) col[y] = (unsigned char)pillars[kind];
      }
    }
    if ((dice >> 8 & 15) == 0){
      int down = 1 + (int)(dice >> 12 & 7) * h->high / 14;
      for (int y = roof - 1; y >= roof - down && y > h->y + 2; --y) col[y] = (unsigned char)pillars[kind];
    }
  }
  if (!h->way) return;
  int along = (dx * h->cos + dz * h->sin) >> 8;
  if (along < h->wide - 5 || along > h->way) return;
  int aside = ((dz * h->cos - dx * h->sin) >> 8) + (noise_uv(along * (65536 / 23) + (int)(h->dice & 0xFFFF), 30000) * fx_min(along - h->wide + 5, 24) >> 9);
  if (aside < -4 || aside > 4) return;
  static short rounds[5] = {4, 4, 3, 2, 1};
  int up = h->y + (along * WAY_RISE >> 8);
  int tall = rounds[fx_abs(aside)] + (rough > 60);
  if (up > ground + 2) return;
  /* It breaks through to the day, but it must not leave a lid of a block or two. */
  int top = up + tall;
  if (top > ground - 3 && ground - up < 9 && ground < 118) top = ground;
  if (top > ground) top = ground;
  int base = up - (fx_abs(aside) < 3);
  for (int y = fx_max(base, DEEPEST); y < top; ++y) if (col[y] != BLOCK_WATER) col[y] = BLOCK_AIR;
  if (base > DEEPEST && col[base - 1] != BLOCK_AIR && col[base - 1] != BLOCK_WATER && base < ground - 2) col[base - 1] = rough > 20 ? BLOCK_GRAVEL : BLOCK_STONE;
}

/* A cleft: how deep the land is cut here, 0: not at all. */
static void cleft(unsigned char* col, int X, int Z, int h, struct Quad* q){
  if (q->cleft < 48 || h < 55 || q->coast < 900 || q->river < 800) return;
  int n = NOISE_A(X, Z, WAVE(260), 104);
  if (n < 62) return;
  int m = fx_abs(NOISE_B(X, Z, WAVE(120), 105));
  int wide = (n - 60) / 5;
  if (wide > 11) wide = 11;
  if (m >= wide) return;
  int biome = q->biome[(X & 7) + (Z & 7) * 8];
  if (biome == BIOME_BLOSSOM || biome == BIOME_MIRE || biome == BIOME_ASHLANDS || biome == BIOME_BEACH || biome == BIOME_DUNES) return;
  int floor = h - 14 - (wide - m) * 5 + (NOISE_A(X, Z, WAVE(19), 110) >> 6);
  if (floor < 20) floor = 20;
  for (int y = floor; y < h; ++y) col[y] = BLOCK_AIR;
  col[floor - 1] = (place_dice(X, Z, 111) & 3) ? BLOCK_GRAVEL : BLOCK_MOSS;
}

/* Under the floor of a hall the rock is whole: a lake stands on it. */
static void whole_floors(unsigned char* col, int X, int Z){
  for (int i = 0; i < near_count; ++i){
    struct Hall* l = &near_halls[i];
    int far = l->wide + 6;
    if ((X - l->X) * (X - l->X) + (Z - l->Z) * (Z - l->Z) > far * far) continue;
    for (int y = l->y - 5; y < l->y; ++y) if (col[y] == BLOCK_AIR || col[y] == BLOCK_LAVA && y > LAVA_TOP) col[y] = BLOCK_STONE;
  }
}

void cave_carve(unsigned char* col, int X, int Z, int h, int lowest, struct Quad* q){
  int biome = q->biome[(X & 7) + (Z & 7) * 8];
  /* How high up it may be hollow: rock and soil stay over it, more under water. */
  int most = h - 5;
  if (h < TERRA_SEA + 1) most = h - 7;
  if (q->coast < 560) most = fx_min(most, 36);
  if (q->river < 640) most = fx_min(most, 38);
  if (biome == BIOME_MIRE || biome == BIOME_BLOSSOM) most = fx_min(most, h - 8);
  /* A pool or the sea right beside it. */
  int shut = lowest < TERRA_SEA;
  if (shut) most = fx_min(most, lowest - 4);
  if (biome == BIOME_ASHLANDS){
    struct Land* l = land_of(X, Z);
    if (fx_near_hypot(X - l->X, Z - l->Z) < 44) return;
  }
  if (many && most > DEEPEST + 2) tunnels(col, X, Z, most, biome);
  if (!shut) cleft(col, X, Z, h, q);
  whole_floors(col, X, Z);
  for (int i = 0; i < near_count; ++i) hall_part(&near_halls[i], col, X, Z, most, shut ? most : h);
  /* Again, for one hall or its way may go through the bed of another's lake. */
  if (near_count > 1) whole_floors(col, X, Z);
}

/* ---- what is in them ---- */

/* The floors of a column's hollows that are under a roof: things grow and lie there. */
static void floor_things(unsigned char* col, int X, int Z, int h){
  unsigned d = place_dice(X, Z, 112);
  if ((d & 15) > 2) return;
  int y = DEEPEST + 1;
  int top = h - 4;
  while (y < top){
    if ((y & 3) == 0 && y + 4 <= top && *(unsigned*)(col + y) == *(unsigned*)(col + y - 4) && col[y] != BLOCK_AIR){
      y += 4;
      continue;
    }
    if (col[y] == BLOCK_AIR && col[y - 1] != BLOCK_AIR && (g_blocks[col[y - 1]].flags & BF_SOLID)){
      int soil = col[y - 1];
      int n = (int)(d >> 8 & 1023);
      int type = 0;
      if (soil == BLOCK_MOSS || soil == BLOCK_GLOWMOSS) type = n < 260 ? BLOCK_GLOWCAP : n < 560 ? BLOCK_TOADSTOOL : n < 720 ? BLOCK_FERN : 0;
      else if (soil == BLOCK_LOAM) type = n < 200 ? BLOCK_TOADSTOOL : 0;
      if (!type && n > 1016) type = BLOCK_DEWSTONE;
      if (type) col[y] = (unsigned char)type;
      return;
    }
    y += 1;
  }
}

void cave_grow(int tx, int tz){
  int X0 = tx * TILE_CELLS;
  int Z0 = tz * TILE_CELLS;
  for (int z = 0; z < TILE_CELLS; ++z) for (int x = 0; x < TILE_CELLS; ++x) floor_things(draw_column(X0 + x, Z0 + z), X0 + x, Z0 + z, map_height(X0 + x, Z0 + z));
  halls_near(X0, Z0, X0 + TILE_CELLS - 1, Z0 + TILE_CELLS - 1);
  for (int i = 0; i < near_count; ++i){
    struct Hall* h = &near_halls[i];
    roll_from(h->dice * 40503u + 99u);
    /* Two dewstones, each on a stone of its own; and what the kind of hall has. */
    for (int k = 0; k < 2; ++k){
      int X = h->X - h->wide / 2 + roll(h->wide);
      int Z = h->Z - h->wide / 2 + roll(h->wide);
      draw_run(X, Z, h->y - 3, h->y + 1, BLOCK_SLATE);
      draw_set(X, h->y, Z, BLOCK_SLATE);
      draw_set(X, h->y + 1, Z, BLOCK_DEWSTONE);
    }
    if (h->way){
      /* Rocks stand round the mouth, so that one sees from afar that there is one. */
      int rock = map_rough(h->mouth_X, h->mouth_Z) > 90 ? BLOCK_CLIFF : (h->dice >> 9 & 1) ? BLOCK_MOSSROCK : BLOCK_STONE;
      for (int k = -1; k <= 1; ++k){
        int along = k ? h->way - 6 + roll(3) : h->way + 5;
        int aside = k * (7 + roll(2));
        int X = h->X + (h->cos * along - h->sin * aside >> 8);
        int Z = h->Z + (h->sin * along + h->cos * aside >> 8);
        int r = k ? 2 : 3;
        if (draws_near(X, Z, 8)) rock_boulder(X, map_height(X, Z), Z, r, rock);
        else for (int skip = 0; skip < 2; ++skip) roll(2);
      }
    }
    if (h->kind == HALL_GLOW) for (int k = 0; k < 5; ++k){
      int X = h->X - h->wide * 2 / 3 + roll(h->wide * 4 / 3);
      int Z = h->Z - h->wide * 2 / 3 + roll(h->wide * 4 / 3);
      int high = 2 + roll(h->high / 2);
      draw_run(X, Z, h->y - 1, h->y + high, BLOCK_STEM);
      int r = 2 + roll(2);
      draw_clump(X, h->y + high, Z, r, 1, 0, roll(2) ? BLOCK_GLOWCAP : BLOCK_CAP_BLUE);
    }
    if (h->kind == HALL_ROOTS) for (int k = 0; k < 6; ++k){
      int X = h->X - h->wide / 2 + roll(h->wide);
      int Z = h->Z - h->wide / 2 + roll(h->wide);
      int to = roll(h->high);
      int end_X = X - 3 + roll(7);
      int end_Z = Z - 3 + roll(7);
      draw_limb(X, h->y + h->high + 2, Z, end_X, h->y + to, end_Z, BLOCK_OLDROOT);
    }
  }
}
