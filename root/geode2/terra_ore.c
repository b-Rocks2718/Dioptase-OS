/* Ores, and the geodes with the seams that lead to them (terra_in.h). */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

/* ---- ores ---- */

#define CLUMP 8                      /* one clump at most in a cube so wide */

/* What the clump in a cube is of, 0: there is none. Coal and copper lie close below the grass, for
 * whoever digs for the first time needs them first: of a hundred stairs of thirty steps forty come
 * past copper (`prospect` in tools/host/play.c). Iron comes further down, and lumen only deep. */
#define SHALLOW 34                   /* blocks high: above it, much coal and copper */
static int ore_of(int y, int biome, unsigned d){
  int n = (int)(d & 255);
  if (biome == BIOME_REDSTEPS && y > 30 && n >= 200 && n < 240) return BLOCK_COPPER_ORE;
  if (biome == BIOME_SHARDLANDS && y < 70 && n >= 236) return BLOCK_LUMEN_ORE;
  if (y >= SHALLOW) return n < 80 ? BLOCK_COAL_ORE : n < 166 ? BLOCK_COPPER_ORE : n < 200 && y < 46 ? BLOCK_IRON_ORE : 0;
  if (n < 48) return y >= 10 ? BLOCK_COAL_ORE : 0;
  if (n < 84) return y >= 14 ? BLOCK_COPPER_ORE : 0;
  if (n < 140) return BLOCK_IRON_ORE;
  return n < 162 && y < 26 ? BLOCK_LUMEN_ORE : 0;
}

#define SEAM_FAR 7                   /* blocks that a clump leads away from where it begins at the most */
static void ores(int X0, int Z0){
  if (terra_realm == SB_HOLLOW) return;
  for (int gz = (Z0 - SEAM_FAR) >> 3; gz <= (Z0 + TILE_CELLS + SEAM_FAR - 1) >> 3; ++gz) for (int gx = (X0 - SEAM_FAR) >> 3; gx <= (X0 + TILE_CELLS + SEAM_FAR - 1) >> 3; ++gx){
    int biome = terra_biome(gx * CLUMP + 4, gz * CLUMP + 4);
    int most = map_height(gx * CLUMP + 4, gz * CLUMP + 4);
    for (int gy = 0; gy * CLUMP < fx_min(most, 92); ++gy){
      unsigned d = place_dice(gx + gy * 7919, gz - gy * 104729, 130);
      int type = ore_of(gy * CLUMP, biome, d);
      if (!type) continue;
      int X = gx * CLUMP + (int)(d >> 8 & 7);
      int y = gy * CLUMP + (int)(d >> 11 & 7);
      int Z = gz * CLUMP + (int)(d >> 14 & 7);
      if (y < 4) y = 4;
      /* A walk of some steps, each block beside one before. Coal and copper lie in seams: they keep
       * their way for a while and are longer, so that one comes upon them. */
      int seam = type == BLOCK_COAL_ORE || type == BLOCK_COPPER_ORE;
      int count = type == BLOCK_LUMEN_ORE ? 4 + (int)(d >> 17 & 1) : seam ? 12 + (int)(d >> 17 & 7) : 6 + (int)(d >> 17 & 3);
      int from_X = X;
      int from_Z = Z;
      roll_from(d * 69069u + 1u);
      int step = roll(6);
      for (int i = 0; i < count; ++i){
        draw_ore(X, y, Z, type);
        if (i & 1) draw_ore(X, y + 1, Z, type);
        if (!seam || roll(5) < 2) step = roll(6);
        if (step < 2) X = fx_clamp(X + step * 2 - 1, from_X - SEAM_FAR, from_X + SEAM_FAR);
        else if (step < 4) Z = fx_clamp(Z + step * 2 - 5, from_Z - SEAM_FAR, from_Z + SEAM_FAR);
        else y += step * 2 - 9;
      }
    }
  }
}

/* ---- geodes ---- */

#define COLOURS 4                    /* in each realm; the Hollow's begin with HEART_VIOLET */
#define FIRST (terra_realm == SB_HOLLOW ? HEART_VIOLET : HEART_GREEN)
#define GEODE_SLOTS 64
static struct Geode geodes[GEODE_SLOTS];
static short crystals[8] = {BLOCK_CRYSTAL_GREEN, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_WHITE, BLOCK_CRYSTAL_YELLOW, BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_RED, BLOCK_CRYSTAL_OPAL, BLOCK_CRYSTAL_BLACK};

void geode_begin(void){ for (int i = 0; i < GEODE_SLOTS; ++i) geodes[i].full = 0; }

/* Is a land one that the geodes of a colour lie under? 2: just so, 1: it will do. */
static int suits(int colour, int X, int Z){
  struct Point* p = point_at((X + 4) >> 3, (Z + 4) >> 3);
  int biome = land_at(p->land_x[0], p->land_z[0])->biome;
  if (colour == HEART_BLUE) return p->coast < -320 && p->coast > -1100 ? 2 : p->coast < 0;
  if (p->coast < 500) return 0;
  if (colour == HEART_VIOLET) return biome == BIOME_BELL_CANYON ? 2 : 1;
  if (colour == HEART_RED) return biome == BIOME_EMBER_COAST ? 2 : 1;
  if (colour == HEART_OPAL) return biome == BIOME_FROST_GROTTO || biome == BIOME_GLOW_FOREST ? 2 : 1;
  if (colour == HEART_BLACK) return biome == BIOME_BONE_PLAIN || biome == BIOME_OLD_CITY ? 2 : 1;
  if (colour == HEART_GREEN) return biome == BIOME_BROADWOOD || biome == BIOME_PINEFELL ? 2 : 1;
  if (colour == HEART_WHITE) return biome == BIOME_WHITE_CROWN ? 2 : 1;
  return biome == BIOME_DUNES || biome == BIOME_REDSTEPS ? 2 : 1;
}

struct Geode* geode_at(int colour, int cx, int cz){
  struct Geode* g = &geodes[(colour & 3) | (cx & 3) << 2 | (cz & 3) << 4];
  if (g->full && g->colour == colour && g->cx == cx && g->cz == cz) return g;
  g->colour = colour;
  g->cx = cx;
  g->cz = cz;
  g->full = 1;
  g->dice = place_dice(cx, cz, 140 + colour);
  int best = -1;
  /* The first of some places that lies under its own sort of land, or else the best. The four
   * colours keep to quarters of their own in turn, so that no two are in the same place. */
  for (int i = 0; i < 40 && best < 2; ++i){
    unsigned d = place_dice(cx * 40 + i, cz, 150 + colour);
    int X = cx * GEODE_SIZE + 40 + (int)((d & 1023) * 620 >> 10);
    int Z = cz * GEODE_SIZE + 40 + (int)((d >> 10 & 1023) * 620 >> 10);
    if (((X >> 5) + (Z >> 5) * 2 & 3) != (colour & 3)) continue;
    /* In the middle of its square of 32, away from those of the others. */
    X = (X & ~31) + 16;
    Z = (Z & ~31) + 16;
    int s = suits(colour, X, Z);
    if (s <= best) continue;
    best = s;
    g->X = X;
    g->Z = Z;
    g->r = 13 + (int)(d >> 20 & 3);
    int ground = map_rough(X, Z);
    int most = ground - g->r - 7;
    g->y = 5 + g->r + (int)(d >> 22 & 7);
    if (g->y > most) g->y = most;
    if (g->y < g->r + 3) g->y = g->r + 3;
  }
  /* In the Hollow it hangs in a pillar that is there for it alone (terra_hollow.c). */
  if (terra_realm == SB_HOLLOW) g->y = map_rough(g->X, g->Z) + g->r + (int)(g->dice >> 5 & 7);
  if (best < 1) g->r = 0;
  /* The heart stands on a pillar over the floor. */
  else g->y -= g->r / 2 - 3;
  return g;
}

int geode_nearest(int colour, int X, int Z, int most, int* out){
  if (colour < FIRST || colour >= FIRST + COLOURS) return 0;
  int best = most + 1;
  for (int cz = floor_div(Z - most, GEODE_SIZE); cz <= floor_div(Z + most, GEODE_SIZE); ++cz) for (int cx = floor_div(X - most, GEODE_SIZE); cx <= floor_div(X + most, GEODE_SIZE); ++cx){
    struct Geode* g = geode_at(colour, cx, cz);
    int d = fx_near_hypot(g->X - X, g->Z - Z);
    if (!g->r || d >= best) continue;
    best = d;
    out[0] = g->X;
    out[1] = g->y;
    out[2] = g->Z;
  }
  return best <= most;
}

int geode_around(int X, int y, int Z){
  int at[3];
  for (int c = FIRST; c < FIRST + COLOURS; ++c) if (geode_nearest(c, X, Z, 20, at) && fx_abs(at[1] - y) < 24) return c;
  return -1;
}

/* The floor lies so far under the heart. */
#define HEART_OVER 3

/* What the ball is in the column (x, z) from its middle, into the column's blocks; all else in
 * there is left as it is. */
static void ball_column(struct Geode* g, int x, int z, unsigned char* col){
  int r = g->r;
  int out = r + 2;
  int floor = g->y - HEART_OVER;
  int cy = floor + r / 2;            /* the middle of the ball */
  int type = crystals[g->colour];
  int inner = r * r;
  int shell = out * out + 2;
  int flat = x * x + z * z;
  if (flat > shell) return;
  unsigned d = place_dice(g->X + x, g->Z + z, 141);
  int s = (int)fx_isqrt((unsigned)(shell - flat));
  int in = flat < inner ? (int)fx_isqrt((unsigned)(inner - flat)) : 0;
  for (int y = fx_max(cy - s, 2); y <= cy + s; ++y) col[y] = BLOCK_NIGHTGLASS;
  if (!in) return;
  /* Crystals all round, some of them long. */
  int thick = 1 + (d & 3) / 2;
  int hang = (d >> 4 & 15) == 0 ? 3 + (int)(d >> 8 & 3) : (d >> 4 & 3) == 0 ? 1 : 0;
  int roof = cy + in - thick - hang;
  for (int y = fx_max(cy - in, 3); y <= cy + in; ++y) col[y] = (unsigned char)type;
  if (roof < floor) return;
  int wall = flat > (r - 3) * (r - 3);
  int stand = wall && (d >> 12 & 1) ? 1 + (int)(d >> 13 & 3) : 0;
  for (int y = floor + stand; y < roof; ++y) col[y] = BLOCK_AIR;
  /* The floor is smooth, with a ring in it. */
  if (!wall) col[floor - 1] = flat > 30 && flat < 45 || flat < 5 ? type : BLOCK_NIGHTGLASS;
}

int terra_geode(int X, int y, int Z, int* out){
  if (terra_realm == SB_EDGE) return -1;
  int at[3];
  for (int c = FIRST; c < FIRST + COLOURS; ++c){
    if (!geode_nearest(c, X, Z, 30, at) || fx_abs(at[1] - y) > 40) continue;
    struct Geode* g = geode_at(c, floor_div(at[0], GEODE_SIZE), floor_div(at[2], GEODE_SIZE));
    out[0] = g->X;
    out[1] = g->y;
    out[2] = g->Z;
    out[3] = g->r;
    out[4] = HEART_OVER;
    return c;
  }
  return -1;
}

void terra_geode_column(int colour, int X, int Z, int x, int z, unsigned char* col){
  ball_column(geode_at(colour, floor_div(X, GEODE_SIZE), floor_div(Z, GEODE_SIZE)), x, z, col);
}

static void draw_geode(struct Geode* g){
  int out = g->r + 2;
  int floor = g->y - HEART_OVER;
  int type = crystals[g->colour];
  for (int z = -out; z <= out; ++z) for (int x = -out; x <= out; ++x){
    unsigned char* col = draw_column(g->X + x, g->Z + z);
    if (col) ball_column(g, x, z, col);
  }
  for (int y = floor; y < g->y; ++y) draw_set(g->X, y, g->Z, type);
  draw_set(g->X, g->y, g->Z, BLOCK_HEARTSTONE);
}

#define SEAM_MOST 62
/* Three seams of crystal go out from it into the rock, thinner and thinner. */
static void draw_seams(struct Geode* g){
  int cy = g->y;
  int type = crystals[g->colour];
  for (int i = 0; i < 3; ++i){
    int a = (int)(g->dice >> 7 & 4095) + i * 1365;
    int cos = fx_cos(a) >> 8;
    int sin = fx_sin(a) >> 8;
    for (int t = g->r + 1; t < SEAM_MOST; ++t){
      int bend = noise_uv(t * 3500 + i * 700001, (int)(g->dice & 0xFFFFFF)) >> 4;
      int X = g->X + (cos * t - sin * bend >> 8);
      int Z = g->Z + (sin * t + cos * bend >> 8);
      if (!draws_near(X, Z, 1)) continue;
      int y = cy + (noise_uv(t * 4100 + i * 900001, (int)(g->dice >> 4 & 0xFFFFFF)) >> 4) + t / 8;
      int tall = t < 30 ? 3 : 2;
      for (int k = 0; k < tall; ++k) draw_ore(X, y + k, Z, type);
      if (t < 40){
        draw_ore(X + 1, y, Z, type);
        draw_ore(X, y, Z + 1, type);
      }
    }
  }
}

void ore_grow(int tx, int tz){
  int X0 = tx * TILE_CELLS;
  int Z0 = tz * TILE_CELLS;
  ores(X0, Z0);
  for (int colour = FIRST; colour < FIRST + COLOURS; ++colour) for (int i = 0; i < 4; ++i){
    int cx = floor_div(X0 + 15 + (i & 1 ? SEAM_MOST + 16 : -SEAM_MOST - 16), GEODE_SIZE);
    int cz = floor_div(Z0 + 15 + (i & 2 ? SEAM_MOST + 16 : -SEAM_MOST - 16), GEODE_SIZE);
    if (i & 1 && cx == floor_div(X0 - 1 - SEAM_MOST, GEODE_SIZE) || i & 2 && cz == floor_div(Z0 - 1 - SEAM_MOST, GEODE_SIZE)) continue;
    struct Geode* g = geode_at(colour, cx, cz);
    if (!g->r || !draws_near(g->X, g->Z, SEAM_MOST + 8)) continue;
    draw_seams(g);
    if (draws_near(g->X, g->Z, g->r + 2)) draw_geode(g);
  }
}
