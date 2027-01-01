/* What the ground of the Surface is made of (terra_in.h): soil on top, in patches of two or
 * three kinds for every biome; rock where it is too steep for soil; under it rock in layers and
 * lenses, darker the deeper; water in the sea, on the terraces and in the pools. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

/* What lies on top of a biome's ground, a second and a third kind of it, what is below, how
 * deep, and what comes out where it is steep. */
struct Soil {
  unsigned char top;
  unsigned char other;
  unsigned char third;
  unsigned char under;
  unsigned char deep;
  unsigned char rock;
  unsigned char share;               /* the second kind lies where a noise is above this (128: about half) ... */
  unsigned char share_third;         /* ... the third where another one is */
};
static struct Soil soils[BIOMES] = {
  {BLOCK_GRASS, BLOCK_MEADOW, BLOCK_GRASS, BLOCK_DIRT, 4, BLOCK_STONE, 150, 255},
  {BLOCK_GRASS, BLOCK_MOSS, BLOCK_HUMUS, BLOCK_LOAM, 4, BLOCK_MOSSROCK, 160, 185},
  {BLOCK_NEEDLES, BLOCK_MOSS, BLOCK_NEEDLES, BLOCK_DIRT, 3, BLOCK_STONE, 170, 255},
  {BLOCK_SNOW, BLOCK_SNOW, BLOCK_ICE, BLOCK_SNOW, 3, BLOCK_CLIFF, 255, 225},
  {BLOCK_DUNE, BLOCK_DUNE, BLOCK_DUNE, BLOCK_DUNE, 5, BLOCK_SANDSTONE, 255, 255},
  {BLOCK_AMBERGRASS, BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_REDROCK, 1, BLOCK_REDROCK, 165, 200},
  {BLOCK_HUMUS, BLOCK_MOSS, BLOCK_LOAM, BLOCK_LOAM, 4, BLOCK_MOSSROCK, 128, 210},
  {BLOCK_MUD, BLOCK_MOSS, BLOCK_HUMUS, BLOCK_MUD, 5, BLOCK_MUDSTONE, 128, 170},
  {BLOCK_VIOLETROCK, BLOCK_SLATE, BLOCK_NIGHTGLASS, BLOCK_VIOLETROCK, 5, BLOCK_VIOLETROCK, 170, 232},
  {BLOCK_SOOT, BLOCK_BASALT, BLOCK_ASH, BLOCK_BASALT, 2, BLOCK_BASALT, 140, 205},
  {BLOCK_PETALGRASS, BLOCK_WINDGRASS, BLOCK_PETALGRASS, BLOCK_LOAM, 3, BLOCK_CLOUDSTONE, 150, 255},
  {BLOCK_SAND, BLOCK_SEABED, BLOCK_GRAVEL, BLOCK_SAND, 3, BLOCK_STONE, 140, 225},
  {BLOCK_SEABED, BLOCK_CLAY, BLOCK_TIDESTONE, BLOCK_CLAY, 3, BLOCK_TIDESTONE, 170, 205},
  {BLOCK_SAND, BLOCK_SAND, BLOCK_SAND, BLOCK_SAND, 5, BLOCK_SANDSTONE, 255, 255},
  {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}};

/* The layers of the tables of rock, from below: red, ochre and cream, some thick, some thin. */
#define BANDS 32
static unsigned char bands[BANDS] = {
  BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_SANDSTONE, BLOCK_SANDSTONE,
  BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_CHALK, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_OCHRE,
  BLOCK_OCHRE, BLOCK_OCHRE, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_SANDSTONE, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_REDROCK,
  BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_CHALK, BLOCK_OCHRE, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_OCHRE};

/* Lenses of another rock in the stone. */
static unsigned char lenses[4] = {BLOCK_SLATE, BLOCK_MUDSTONE, BLOCK_CHALK, BLOCK_GRAVEL};

/* The heights of half of five rows of a tile and of the columns around them. */
#define AROUND 17
#define HIGHS 119                    /* seven rows */
static unsigned char high[HIGHS];

void rock_begin(void){ }

/* Fill [a, b) of a column. */
static void fill(unsigned char* col, int a, int b, int type){
  unsigned four = (unsigned)type * 0x01010101u;
  while (a < b && (a & 3)) col[a++] = (unsigned char)type;
  for (; a + 4 <= b; a += 4) *(unsigned*)(col + a) = four;
  while (a < b) col[a++] = (unsigned char)type;
}

/* A column: its rock, its soil, the water in it. */
static void column(unsigned char* col, int X, int Z, unsigned char* here){
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  int at = (X & 7) + (Z & 7) * 8;
  int h = here[0];
  int what = q->what[at];
  int biome = q->biome[at];
  struct Soil* s = &soils[biome];
  int lowest = fx_min(fx_min(here[-1], here[1]), fx_min(here[-AROUND], here[AROUND]));
  int drop = h - lowest;
  unsigned dice = place_dice(X, Z, 70);
  int patch = NOISE_A(X, Z, WAVE(17), 71) + (int)(dice & 31) + 112;    /* 0 .. 255, mostly about 128 */
  int vein = NOISE_B(X, Z, WAVE(44), 72);
  /* Rock, from below. */
  int deep = 20 + (vein >> 6) + (int)(dice >> 5 & 1);
  fill(col, 0, 2, BLOCK_RIND_BLACK);
  fill(col, 2, deep, BLOCK_DEEPSTONE);
  fill(col, deep, h, BLOCK_STONE);
  if (vein > 70 || vein < -80){
    int thick = vein > 0 ? (vein - 62) >> 3 : (-72 - vein) >> 3;
    int from = 26 + (NOISE_A(X, Z, WAVE(150), 73) >> 3) + (vein > 0 ? 10 : 0);
    if (from > 21) fill(col, from, fx_min(from + thick, h), lenses[(vein > 0 ? 1 : 0) + (NOISE_B(X, Z, WAVE(400), 74) > 0 ? 2 : 0)]);
  }
  if (biome == BIOME_REDSTEPS || biome == BIOME_DUNES){
    int from = biome == BIOME_DUNES ? h - 12 : 40;
    int shift = (NOISE_B(X, Z, WAVE(170), 75) >> 5) + 64;
    if (biome == BIOME_DUNES) fill(col, from, h, BLOCK_SANDSTONE);
    else for (int y = from; y < h; ++y) col[y] = bands[(y + shift) & (BANDS - 1)];
  } else if (h > 24) fill(col, h - (drop > 6 ? drop + 2 : 6), h, s->rock);
  /* What lies on top. */
  int top = s->top;
  int under = s->under;
  int soil = drop < 2 ? s->deep : drop < 4 ? 2 : 1;
  if (patch > s->share) top = s->other;
  if (vein + (int)(dice >> 6 & 15) + 128 > s->share_third) top = s->third;
  if (what == ON_BED || what == ON_SHORE || what == ON_BANK){
    if (biome == BIOME_MIRE) under = BLOCK_MUD;
    else if (biome != BIOME_SHALLOWS && biome != BIOME_DEEP){
      int cold = biome == BIOME_WHITE_CROWN || biome == BIOME_PINEFELL;
      under = cold ? BLOCK_GRAVEL : biome == BIOME_ASHLANDS ? BLOCK_ASH : biome == BIOME_REDSTEPS ? BLOCK_OCHRE : BLOCK_SAND;
      top = what == ON_BED && patch > 165 ? BLOCK_CLAY : under;
      if (what == ON_BANK && patch < 100) top = s->top;
      soil = fx_max(soil, 2);
    }
  } else if (biome == BIOME_WHITE_CROWN){
    if (what == ON_GLACIER){
      /* Old ice, with cracks in it. */
      int crack = fx_abs(NOISE_B(X, Z, WAVE(25), 76));
      top = crack < 7 ? BLOCK_AIR : patch > 150 ? BLOCK_SNOW : BLOCK_BLUE_ICE;
      under = BLOCK_BLUE_ICE;
      soil = 7;
    } else if (drop > 3) top = under = s->rock;
  } else if (biome == BIOME_PINEFELL){
    if (drop > 3) top = under = s->rock;
    else if (h > 78 + (patch >> 5)) top = h > 90 ? BLOCK_SNOW : BLOCK_SNOWY_GRASS;
  } else if (biome == BIOME_DUNES){
    /* Between the waves the wind has laid bare the floor. */
    if (h < 56 && drop == 0 && patch > 152) top = under = BLOCK_SANDSTONE;
    soil = 5;
  } else if (biome == BIOME_REDSTEPS){
    if (drop > 2 && top == BLOCK_AMBERGRASS) top = bands[(h + 63) & 31];
    under = 0;
    soil = 1;
  } else if (biome == BIOME_SHARDLANDS){
    under = BLOCK_VIOLETROCK;
  } else if (biome == BIOME_ASHLANDS){
    if (what == ON_LAVA) top = BLOCK_LAVA;
    else if (drop > 4) top = BLOCK_BASALT;
    else {
      /* The crust around a stream of lava glows. */
      int near = 0;
      for (int i = 0; i < 4; ++i){
        int x = X + (i == 0 ? 2 : i == 1 ? -2 : 0);
        int z = Z + (i == 2 ? 2 : i == 3 ? -2 : 0);
        struct Quad* o = quad_at(x >> 3, z >> 3);
        near |= o->what[(x & 7) + (z & 7) * 8] == ON_LAVA;
      }
      if (near) top = patch > 110 ? BLOCK_EMBERCRUST : BLOCK_BASALT;
    }
  } else if (h > 96) top = under = BLOCK_SNOW;
  if (under) fill(col, h - soil, h - 1, under);
  col[h - 1] = (unsigned char)top;
  if (what == ON_GLACIER && top == BLOCK_AIR){
    for (int y = h - 1; y > h - 6; --y) col[y] = BLOCK_AIR;
  }
  int air = h;
  if (h < TERRA_SEA){
    fill(col, h, TERRA_SEA, BLOCK_WATER);
    air = TERRA_SEA;
    if (biome == BIOME_WHITE_CROWN) col[TERRA_SEA - 1] = BLOCK_ICE;
  } else if (what == ON_PADDY && lowest >= h && !site_stands(X, Z, 3)){
    /* A step of the terraces holds water if everything around is at least as high. */
    col[h - 1] = BLOCK_WATER;
    col[h - 2] = BLOCK_LOAM;
  }
  fill(col, air, WORLD_H, BLOCK_AIR);
  /* Looking for sites may have taken the quad's place in its table. */
  cave_carve(col, X, Z, h, fx_min(lowest, h), quad_at(X >> 3, Z >> 3));
}

void rock_part(int tx, int tz, int part){
  int row = (part >> 1) * TERRA_ROWS;
  int from = (part & 1) * TERRA_PART_WIDE;
  int X0 = tx * TILE_CELLS + from;
  int Z0 = tz * TILE_CELLS + row;
  for (int z = 0; z < TERRA_ROWS + 2; ++z) for (int x = 0; x < TERRA_PART_WIDE + 2; ++x) high[z * AROUND + x] = (unsigned char)map_height(X0 + x - 1, Z0 + z - 1);
  cave_rows(X0, Z0);
  for (int z = 0; z < TERRA_ROWS; ++z) for (int x = 0; x < TERRA_PART_WIDE; ++x)
    column(win_column(tx, tz, from + x, row + z), X0 + x, Z0 + z, high + (z + 1) * AROUND + x + 1);
}
