/* What grows and stands where on the Surface (terra_in.h).
 *
 * Tall things come out of two nets of cells, each with room for one thing somewhere in it: a
 * wide one for giants, rocks and towers, a narrow one for ordinary trees, which keep away from
 * the giants. How many of the cells are taken follows a slow noise, so that there are thickets
 * and clearings and not trees at even distances. A tile looks at all cells from which something
 * could reach into it, always in the same order. Small plants come last, in patches of a kind. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define WIDE 15                      /* the net of the big things */
#define WIDE_REACH 14
#define NARROW 6
#define NARROW_REACH 9

#define BIG_NONE 0
#define BIG_BROAD 1
#define BIG_PINE 2
#define BIG_PALE 3
#define BIG_AMBER 4
#define BIG_CAP 5
#define BIG_WILLOW 6
#define BIG_CHAR 7
#define BIG_PALM 8
#define BIG_BOULDER 9
#define BIG_NEEDLE 10                /* of sandstone */
#define BIG_HOODOO 11
#define BIG_ICE 12
#define BIG_TOWER 13                 /* of crystal */
#define BIG_BASALT 14
#define BIG_REEF 15
#define BIG_STACK 16                 /* a tower of tidestone in the deep */
#define BIG_FALLEN 17
#define BIG_SPIKES 18
#define BIG_BONES 19
#define BIG_ARCH 20
struct Big {
  int cx;                            /* which cell */
  int cz;
  int full;
  int what;
  int X;
  int Z;
  int y;
  unsigned dice;
};
#define BIG_SLOTS 64
static struct Big bigs[BIG_SLOTS];

void grow_begin(void){ for (int i = 0; i < BIG_SLOTS; ++i) bigs[i].full = 0; }

static int biome_at(int X, int Z){ return terra_biome(X, Z); }

/* Is there soil, and level enough to stand on? */
static int stands(int X, int Z, int slope){
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  int at = (X & 7) + (Z & 7) * 8;
  int h = q->high[at];
  if (h < TERRA_SEA || q->what[at] == ON_PADDY || q->what[at] == ON_LAVA || q->what[at] == ON_BED || q->what[at] == ON_BARE) return 0;
  if (wet_at(X + 1, Z) || wet_at(X, Z + 1) || wet_at(X + 1, Z + 1)) return 0;
  return fx_abs(map_height(X + 1, Z) - h) <= slope && fx_abs(map_height(X - 1, Z) - h) <= slope &&
         fx_abs(map_height(X, Z + 1) - h) <= slope && fx_abs(map_height(X, Z - 1) - h) <= slope;
}

/* ---- the wide net ---- */

/* What a biome has a place for, by a throw of 0 .. 255. */
static int big_kind(int biome, int n, int grove, int h){
  if (biome == BIOME_MEADOW) return n < 34 ? BIG_BROAD : n < 46 ? BIG_BOULDER : BIG_NONE;
  if (biome == BIOME_BROADWOOD) return grove < -90 ? (n < 40 ? BIG_FALLEN : BIG_NONE) : n < 58 ? BIG_BROAD : n < 76 ? BIG_BOULDER : n < 118 ? BIG_FALLEN : BIG_NONE;
  if (biome == BIOME_PINEFELL) return h > 92 ? (n < 60 ? BIG_BOULDER : BIG_NONE) : n < 80 ? BIG_PINE : n < 130 ? BIG_BOULDER : n < 150 ? BIG_FALLEN : BIG_NONE;
  if (biome == BIOME_WHITE_CROWN) return h < 64 && n < 90 ? BIG_PINE : n < 26 ? BIG_ICE : BIG_NONE;
  if (biome == BIOME_DUNES) return n < 14 ? BIG_NEEDLE : n < 50 ? BIG_SPIKES : n < 53 ? BIG_BONES : BIG_NONE;
  if (biome == BIOME_REDSTEPS) return n < 46 ? BIG_AMBER : n < 74 ? BIG_HOODOO : n < 90 ? BIG_ARCH : BIG_NONE;
  if (biome == BIOME_CAPWOOD) return n < 118 ? BIG_CAP : n < 134 ? BIG_FALLEN : BIG_NONE;
  if (biome == BIOME_MIRE) return n < 96 ? BIG_WILLOW : n < 120 ? BIG_FALLEN : BIG_NONE;
  if (biome == BIOME_SHARDLANDS) return n < 104 + grove / 2 ? BIG_TOWER : BIG_NONE;
  if (biome == BIOME_ASHLANDS) return n < 40 ? BIG_CHAR : n < 76 ? BIG_BASALT : BIG_NONE;
  if (biome == BIOME_BLOSSOM) return n < 120 ? BIG_PALE : BIG_NONE;
  if (biome == BIOME_SHALLOWS) return n < 90 + grove ? BIG_REEF : BIG_NONE;
  if (biome == BIOME_DEEP) return n < 26 ? BIG_STACK : BIG_NONE;
  if (biome == BIOME_BEACH) return n < 60 ? BIG_PALM : BIG_NONE;
  return BIG_NONE;
}

/* What stands in a cell of the wide net. */
static struct Big* big_at(int cx, int cz){
  struct Big* b = &bigs[(cx & 7) | (cz & 7) << 3];
  if (b->full && b->cx == cx && b->cz == cz) return b;
  unsigned d = place_dice(cx, cz, 80);
  b->cx = cx;
  b->cz = cz;
  b->full = 1;
  b->dice = d;
  b->X = cx * WIDE + (int)((d & 255) * WIDE >> 8);
  b->Z = cz * WIDE + (int)((d >> 8 & 255) * WIDE >> 8);
  b->y = map_height(b->X, b->Z);
  int biome = biome_at(b->X, b->Z);
  b->what = big_kind(biome, (int)(d >> 16 & 255), NOISE_A(b->X, b->Z, WAVE(75), 81), b->y);
  if (!b->what || b->what == BIG_REEF || b->what == BIG_STACK) return b;
  int rock = b->what == BIG_BOULDER || b->what >= BIG_NEEDLE && b->what <= BIG_BASALT || b->what == BIG_ARCH;
  if (!stands(b->X, b->Z, rock ? 3 : 1) || cave_mouth(b->X, b->Z) || site_stands(b->X, b->Z, 6)) b->what = BIG_NONE;
  /* No palms where there is snow or ash inland of the beach. */
  if (b->what == BIG_PALM){
    int inland = land_of(b->X, b->Z)->biome;
    if (inland == BIOME_WHITE_CROWN || inland == BIOME_PINEFELL || inland == BIOME_ASHLANDS || inland == BIOME_SHARDLANDS) b->what = BIG_BOULDER;
  }
  return b;
}

/* The colour of the leaves of broad trees at a place: green, and in parts gold and red. */
static int leaf_at(int X, int Z, unsigned dice){
  int autumn = NOISE_B(X, Z, WAVE(190), 82) + (int)(dice & 63) - 32;
  if (autumn > 78) return (dice >> 6 & 3) ? BLOCK_RED_LEAVES : BLOCK_AMBER_LEAVES;
  if (autumn > 40) return (dice >> 6 & 3) ? BLOCK_AMBER_LEAVES : BLOCK_LEAVES;
  return BLOCK_LEAVES;
}

/* The two colours that the crystals of a shardland have: most the first, some the second. */
static int crystal_at(int X, int Z, unsigned dice){
  struct Land* l = land_of(X, Z);
  static short pairs[12] = {BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_WHITE, BLOCK_CRYSTAL_GREEN, BLOCK_CRYSTAL_WHITE,
    BLOCK_CRYSTAL_RED, BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_OPAL, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_YELLOW, BLOCK_CRYSTAL_RED};
  int pair = (int)(l->dice >> 4 & 0xFFFF) % 6;
  return pairs[pair * 2 + ((dice & 7) < 2)];
}

/* A stem of coral with arms, a fan or a table: nothing of it comes out of the water. */
static void reef(int X, int Z){
  static short corals[4] = {BLOCK_CORAL_RED, BLOCK_CORAL_GOLD, BLOCK_CORAL_BLUE, BLOCK_CORAL_VIOLET};
  int top = TERRA_SEA - 2;
  int first = roll(4);
  for (int i = 0; i < 9; ++i){
    int cx = X - 6 + roll(13);
    int cz = Z - 6 + roll(13);
    int type = corals[roll(3) ? first : roll(4)];
    int form = roll(4);
    int high = 1 + roll(5);
    int turn = roll(2);
    if (!draws_near(cx, cz, 3)) continue;
    int g = ground_at(cx, cz);
    if (g + high > top) high = top - g;
    if (high < 1) continue;
    if (form == 0){
      for (int k = 0; k < high; ++k) draw_set(cx, g + k, cz, type);
      draw_set(cx + 1, g + high - 1, cz, type);
      draw_set(cx - 1, g + high - 1, cz, type);
      draw_set(cx, g + high - 1, cz + 1, type);
      draw_set(cx, g + high - 1, cz - 1, type);
    } else if (form == 1){
      for (int k = -2; k <= 2; ++k) for (int u = 0; u < high - fx_abs(k) / 2; ++u) draw_set(cx + (turn ? k : 0), g + u, cz + (turn ? 0 : k), type);
    } else if (form == 2){
      for (int k = 0; k < fx_min(high, 2); ++k) for (int d = 0; d < 9; ++d) if (d == 4 || k == 0 || (d & 1)) draw_set(cx + d % 3 - 1, fx_max(g + k, ground_at(cx + d % 3 - 1, cz + d / 3 - 1)), cz + d / 3 - 1, type);
    } else for (int k = 0; k < high; ++k) draw_set(cx, g + k, cz, type);
  }
}

/* A broken tower in the dark of the sea, square, with a crust of what lives there. */
static void stack(int X, int y, int Z){
  int r = 2 + roll(2);
  int high = 6 + roll(12);
  if (y + high > TERRA_SEA - 5) high = TERRA_SEA - 5 - y;
  for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x){
    int rim = fx_abs(x) == r || fx_abs(z) == r;
    int cut = (int)(place_dice(X + x, Z + z, 83) & 3) + (x + r) / 2;
    if (!draws_near(X + x, Z + z, 0) || !rim) continue;
    for (int k = ground_at(X + x, Z + z) - 1; k < y + high - cut; ++k)
      draw_set(X + x, k, Z + z, (k - y) % 6 == 4 ? BLOCK_OLD_CARVED : (place_dice(X + x, Z + z, 90 + k) & 7) == 0 ? BLOCK_BARNACLE : BLOCK_TIDESTONE);
  }
}

/* A pillar that wind has left standing, thinner in the middle, under a harder stone. */
static void hoodoo(int X, int y, int Z){
  int high = 6 + roll(8);
  int r = 1 + roll(2);
  static short layers[4] = {BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_REDROCK, BLOCK_SANDSTONE};
  for (int k = -2; k < high; ++k) draw_disc(X, y + k, Z, k < 2 || k > high - 4 ? r : r - 1 + (k & 1 & r), layers[(y + k) >> 1 & 3]);
  draw_disc(X, y + high, Z, r + 1, BLOCK_CHALK);
  draw_disc(X, y + high + 1, Z, r, BLOCK_OCHRE);
}

/* An arch that wind and water have left of a wall of rock. */
static void arch(int X, int y, int Z){
  static short layers[8] = {BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_REDROCK, BLOCK_SANDSTONE, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_OCHRE};
  int along = roll(2);
  int wide = 6 + roll(4);
  int high = 7 + roll(6);
  for (int i = 0; i <= 32; ++i){
    int out = (fx_cos(i * 64) >> 8) * wide >> 8;
    int up = (fx_sin(i * 64) >> 8) * high >> 8;
    int thick = up < high / 2 ? 2 : 1;
    int cx = X + (along ? out : 0);
    int cz = Z + (along ? 0 : out);
    if (!draws_near(cx, cz, 3)) continue;
    int from = i < 3 || i > 29 ? -4 : up - 1;
    for (int k = from; k <= up + 1; ++k) draw_disc(cx, y + k, cz, thick, layers[(y + k) & 7]);
  }
}

/* Six-sided columns of basalt close together, like organ pipes. */
static void pipes(int X, int y, int Z){
  int high = 4 + roll(7);
  for (int z = -3; z <= 3; ++z) for (int x = -3; x <= 3; ++x){
    int d = x * x + z * z;
    int k = high - d / 2 + (int)(place_dice((X + x) >> 1, (Z + z) >> 1, 84) & 3);
    if (d > 13 || k < 1) continue;
    draw_run(X + x, Z + z, ground_at(X + x, Z + z), y + k, BLOCK_BASALT);
  }
}

/* A clump of spike pillars of different height. */
static void spikes(int X, int y, int Z){
  int count = 1 + roll(4);
  for (int i = 0; i < count; ++i){
    int cx = X + (i ? roll(5) - 2 : 0);
    int cz = Z + (i ? roll(5) - 2 : 0);
    int high = i ? 1 + roll(4) : 3 + roll(5);
    int g = ground_at(cx, cz);
    if (fx_abs(g - y) > 2) continue;
    draw_run(cx, cz, g, g + high, BLOCK_SPIKEPILLAR);
    if (i == 0 && high > 4){
      int side = roll(2);
      int at = g + 2 + roll(2);
      draw_run(cx + (side ? 1 : 0), cz + (side ? 0 : 1), at, at + 1, BLOCK_SPIKEPILLAR);
      draw_run(cx + (side ? 2 : 0), cz + (side ? 0 : 2), at, at + 3, BLOCK_SPIKEPILLAR);
    }
  }
}

/* The ribs of something that lay down here a long time ago. */
static void bones(int X, int y, int Z){
  int along = roll(2);
  for (int i = 0; i < 5; ++i){
    int up = 5 - fx_abs(i - 2);
    int out = 3 - (i == 0 || i == 4);
    for (int side = -1; side <= 1; side += 2) for (int k = -1; k <= up; ++k){
      int off = k < up - 1 ? out * side : k < up ? (out - 1) * side : (out - 2) * side;
      draw_leaf(X + (along ? i * 3 - 6 : off), y + k, Z + (along ? off : i * 3 - 6), BLOCK_BONE);
      if (k >= up - 1) draw_leaf(X + (along ? i * 3 - 6 : off + side), y + k, Z + (along ? off + side : i * 3 - 6), BLOCK_BONE);
    }
  }
  for (int i = -7; i <= 7; ++i) draw_leaf(X + (along ? i : 0), ground_at(X + (along ? i : 0), Z + (along ? 0 : i)), Z + (along ? 0 : i), BLOCK_BONE);
}

static void draw_big(struct Big* b){
  int X = b->X;
  int y = b->y;
  int Z = b->Z;
  roll_from(b->dice * 1103515245u + 12345u);
  int biome = biome_at(X, Z);
  /* Two throws never stand in the arguments of one call: compilers differ in which they do
   * first. */
  int high = b->what == BIG_ICE ? 5 + roll(9) : 0;
  int wide = b->what == BIG_ICE ? 1 + roll(2) : 0;
  if (b->what == BIG_TOWER){
    high = 10 + roll(10);
    high += roll(14);
    wide = 1 + roll(3) + (b->dice >> 28 == 0);
  }
  switch (b->what){
  case BIG_BROAD: tree_broad(X, y, Z, biome == BIOME_BROADWOOD ? 2 : 1, leaf_at(X, Z, b->dice >> 3)); break;
  case BIG_PINE: tree_pine(X, y, Z, 2); break;
  case BIG_PALE: tree_pale(X, y, Z, 2); break;
  case BIG_AMBER: tree_amber(X, y, Z, 2); break;
  case BIG_CAP: tree_cap(X, y, Z, 2); break;
  case BIG_WILLOW: tree_willow(X, y, Z); break;
  case BIG_CHAR: tree_dead(X, y, Z, 8 + roll(7), BLOCK_CHARWOOD); break;
  case BIG_PALM: tree_palm(X, y, Z); break;
  case BIG_BOULDER: rock_boulder(X, y, Z, 2 + roll(2), biome == BIOME_MEADOW || biome == BIOME_BEACH ? BLOCK_STONE : BLOCK_MOSSROCK); break;
  case BIG_NEEDLE: rock_spike(X, y, Z, 9 + roll(11), 2, 20, BLOCK_SANDSTONE, BLOCK_SANDSTONE); break;
  case BIG_HOODOO: hoodoo(X, y, Z); break;
  case BIG_ARCH: arch(X, y, Z); break;
  case BIG_ICE: rock_spike(X, y, Z, high, wide, 60, BLOCK_BLUE_ICE, BLOCK_ICE); break;
  case BIG_TOWER: rock_spike(X, y, Z, high, wide, 30 + roll(90), crystal_at(X, Z, b->dice >> 5), crystal_at(X, Z, b->dice >> 9)); break;
  case BIG_BASALT: pipes(X, y, Z); break;
  case BIG_REEF: reef(X, Z); break;
  case BIG_STACK: stack(X, y, Z); break;
  case BIG_FALLEN: tree_fallen(X, y, Z, biome == BIOME_PINEFELL ? BLOCK_PINE_LOG : biome == BIOME_MIRE ? BLOCK_BOG_LOG : biome == BIOME_CAPWOOD ? BLOCK_STEM : BLOCK_LOG); break;
  case BIG_SPIKES: spikes(X, y, Z); break;
  case BIG_BONES: bones(X, y, Z); break;
  }
}

/* ---- the narrow net ---- */

/* Does a tree stand in a cell of the narrow net? Where, goes to X and Z. */
static int small_stands(int cx, int cz, int* to_X, int* to_Z){
  unsigned d = place_dice(cx, cz, 85);
  int X = cx * NARROW + (int)(d & 7) * NARROW / 8;
  int Z = cz * NARROW + (int)(d >> 3 & 7) * NARROW / 8;
  *to_X = X;
  *to_Z = Z;
  int biome = biome_at(X, Z);
  int n = (int)(d >> 6 & 255);
  int grove = NOISE_A(X, Z, WAVE(52), 86);
  int chance = 0;
  if (biome == BIOME_MEADOW) chance = grove > 95 ? 110 : 3;
  else if (biome == BIOME_BROADWOOD) chance = grove < -60 ? 8 : 80 + grove / 2;
  else if (biome == BIOME_PINEFELL) chance = 150 + grove;
  else if (biome == BIOME_WHITE_CROWN) chance = 60 + grove;
  else if (biome == BIOME_REDSTEPS) chance = grove > 70 ? 60 : 5;
  else if (biome == BIOME_CAPWOOD) chance = 46 + grove / 2;
  else if (biome == BIOME_MIRE) chance = 40;
  else if (biome == BIOME_SHARDLANDS) chance = 60 + grove;
  else if (biome == BIOME_ASHLANDS) chance = grove > 0 ? 60 : 14;
  else if (biome == BIOME_BLOSSOM) chance = 46 + grove / 2;
  else if (biome == BIOME_DUNES) chance = 3;
  if (n >= chance || !stands(X, Z, biome == BIOME_PINEFELL ? 3 : 2)) return 0;
  int y = map_height(X, Z);
  if (biome == BIOME_WHITE_CROWN && y > 66 + (int)(d >> 24 & 7) || y > 100) return 0;
  if (cave_mouth(X, Z) || site_stands(X, Z, 3)) return 0;
  /* Room for the giants. */
  int bx = floor_div(X, WIDE);
  int bz = floor_div(Z, WIDE);
  for (int i = 0; i < 9; ++i){
    struct Big* b = big_at(bx + i % 3 - 1, bz + i / 3 - 1);
    if (b->what == BIG_NONE || b->what == BIG_BOULDER) continue;
    int dx = X - b->X;
    int dz = Z - b->Z;
    if (dx * dx + dz * dz < (b->what == BIG_FALLEN || b->what == BIG_TOWER ? 25 : 50)) return 0;
  }
  return 1;
}

int tree_near(int X, int Z, int room){
  int x;
  int z;
  for (int cz = floor_div(Z - room, NARROW) - 1; cz <= floor_div(Z + room, NARROW); ++cz) for (int cx = floor_div(X - room, NARROW) - 1; cx <= floor_div(X + room, NARROW); ++cx)
    if (small_stands(cx, cz, &x, &z) && fx_max(fx_abs(x - X), fx_abs(z - Z)) <= room) return 1;
  for (int cz = floor_div(Z - room, WIDE); cz <= floor_div(Z + room, WIDE); ++cz) for (int cx = floor_div(X - room, WIDE); cx <= floor_div(X + room, WIDE); ++cx){
    struct Big* b = big_at(cx, cz);
    if (b->what && fx_max(fx_abs(b->X - X), fx_abs(b->Z - Z)) <= room) return 1;
  }
  return 0;
}

/* The tree in a cell of the narrow net, if there is one. */
static void draw_small(int cx, int cz){
  unsigned d = place_dice(cx, cz, 85);
  int X = cx * NARROW + (int)(d & 7) * NARROW / 8;
  int Z = cz * NARROW + (int)(d >> 3 & 7) * NARROW / 8;
  if (!draws_near(X, Z, NARROW_REACH) || !small_stands(cx, cz, &X, &Z)) return;
  int biome = biome_at(X, Z);
  int y = map_height(X, Z);
  roll_from(d * 1103515245u + 54321u);
  int size = (d >> 16 & 3) == 0 ? 0 : 1;
  int high = biome == BIOME_SHARDLANDS ? 2 + roll(5) : 0;
  if (biome == BIOME_BROADWOOD || biome == BIOME_MEADOW) tree_broad(X, y, Z, size, leaf_at(X, Z, d >> 18));
  else if (biome == BIOME_PINEFELL || biome == BIOME_WHITE_CROWN) tree_pine(X, y, Z, (d >> 16 & 3) < 2 ? 0 : 1);
  else if (biome == BIOME_REDSTEPS) tree_amber(X, y, Z, size);
  else if (biome == BIOME_CAPWOOD) tree_cap(X, y, Z, size);
  else if (biome == BIOME_MIRE) tree_dead(X, y, Z, 3 + roll(7), BLOCK_BOG_LOG);
  else if (biome == BIOME_SHARDLANDS) rock_spike(X, y, Z, high, 1, 40 + roll(100), crystal_at(X, Z, d >> 18), 0);
  else if (biome == BIOME_ASHLANDS) tree_dead(X, y, Z, 3 + roll(6), BLOCK_CHARWOOD);
  else if (biome == BIOME_BLOSSOM) tree_pale(X, y, Z, size);
  else if (biome == BIOME_DUNES) spikes(X, y, Z);
}

/* ---- small plants ---- */

/* What one column has on its ground. `patch` belongs to a patch of 5 x 5 blocks. */
static int plant_at(int biome, unsigned d, unsigned patch, int soil){
  int n = (int)(d & 255);
  int thick = (int)(patch & 15);     /* how much grows in this patch, 0 .. 15 */
  int kind = (int)(patch >> 4 & 15);
  if (biome == BIOME_MEADOW) return soil == BLOCK_MEADOW && n < thick * 4 ? BLOCK_FLOWERS : n < thick * 3 ? (kind < 2 ? BLOCK_FLOWERS : BLOCK_TUFT) : n == 255 && kind == 5 ? BLOCK_BUSH : 0;
  if (biome == BIOME_BROADWOOD) return n < thick * 3 ? (kind < 4 ? BLOCK_FERN : kind < 7 ? BLOCK_TOADSTOOL : kind == 7 ? BLOCK_BUSH : BLOCK_TUFT) : 0;
  if (biome == BIOME_PINEFELL) return n < thick * 2 ? (kind < 5 ? BLOCK_FERN : kind < 7 ? BLOCK_TOADSTOOL : kind == 8 ? BLOCK_BUSH : 0) : 0;
  if (biome == BIOME_CAPWOOD) return n < thick * 3 ? (kind < 7 ? BLOCK_TOADSTOOL : kind < 9 ? BLOCK_GLOWCAP : kind < 13 ? BLOCK_FERN : 0) : 0;
  if (biome == BIOME_MIRE) return n < thick * 5 ? (kind < 9 ? BLOCK_REEDS : kind < 11 ? BLOCK_TOADSTOOL : BLOCK_TUFT) : 0;
  if (biome == BIOME_REDSTEPS) return soil == BLOCK_AMBERGRASS && n < thick * 2 ? (kind == 3 ? BLOCK_BUSH_BARE : BLOCK_TUFT) : 0;
  if (biome == BIOME_DUNES) return n < 3 && kind < 6 ? BLOCK_BUSH_BARE : 0;
  if (biome == BIOME_BLOSSOM) return n < thick * 4 ? (kind < 7 ? BLOCK_FLOWERS : kind < 9 ? BLOCK_REEDS : BLOCK_TUFT) : 0;
  if (biome == BIOME_WHITE_CROWN) return 0;
  return 0;
}

static void plants(int tx, int tz){
  for (int cz = 0; cz < TILE_CELLS; ++cz) for (int cx = 0; cx < TILE_CELLS; ++cx){
    int X = tx * TILE_CELLS + cx;
    int Z = tz * TILE_CELLS + cz;
    struct Quad* q = quad_at(X >> 3, Z >> 3);
    int at = (X & 7) + (Z & 7) * 8;
    int biome = q->biome[at];
    int h = q->high[at];
    unsigned char* col = draw_column(X, Z);
    unsigned d = place_dice(X, Z, 87);
    unsigned patch = place_dice(floor_div(X, 5), floor_div(Z, 5), 88);
    if (h < TERRA_SEA){
      if (biome == BIOME_SHALLOWS || biome == BIOME_DEEP){
        /* Kelp in woods, as high as it likes but never out of the water. */
        if (h > TERRA_SEA - 4 || col[h] != BLOCK_WATER || (d & 255) > (patch & 15) * 4 || (patch >> 4 & 15) > 6) continue;
        int top = fx_min(h + 2 + (int)(d >> 8 & 7) + (int)(patch >> 8 & 3), TERRA_SEA - 2);
        for (int y = h; y < top; ++y) col[y] = BLOCK_KELP;
      } else if (biome == BIOME_MIRE && (d & 255) < 20 && col[TERRA_SEA - 1] == BLOCK_WATER && col[TERRA_SEA] == BLOCK_AIR) col[TERRA_SEA] = BLOCK_LILYPAD;
      continue;
    }
    if (col[h] != BLOCK_AIR || !(g_blocks[col[h - 1]].flags & BF_SOLID)){
      if (col[h - 1] == BLOCK_WATER && col[h] == BLOCK_AIR && (d & 255) < (patch & 15) * 2) col[h] = BLOCK_LILYPAD;
      continue;
    }
    if (q->what[at] == ON_SHORE || q->what[at] == ON_BANK){
      if (q->what[at] == ON_BANK && h < TERRA_SEA + 2 && (patch >> 4 & 3) == 0 && (d & 255) < 90) col[h] = BLOCK_REEDS;
      continue;
    }
    int type = plant_at(biome, d, patch, col[h - 1]);
    if (type) col[h] = (unsigned char)type;
  }
}

/* The rows of a net that a tile has to look at begin and end with these. */
static int first_row(int from, int net, int reach){ return floor_div(from - reach - net + 1, net); }
static int last_row(int from, int net, int reach){ return floor_div(from + TILE_CELLS + reach, net); }

#define WIDE_PIECES 3
#define NARROW_PIECES 4
void tree_grow(int tx, int tz, int piece){
  int X0 = tx * TILE_CELLS;
  int Z0 = tz * TILE_CELLS;
  draw_on_tile(tx, tz);
  if (piece == 0){
    cave_grow(tx, tz);
    ore_grow(tx, tz);
    return;
  }
  piece -= 1;
  if (piece == WIDE_PIECES + NARROW_PIECES){
    drift_grow(X0, Z0);
    site_grow(X0, Z0);
    plants(tx, tz);
    return;
  }
  int wide = piece < WIDE_PIECES;
  int net = wide ? WIDE : NARROW;
  int reach = wide ? WIDE_REACH : NARROW_REACH;
  int from = first_row(Z0, net, reach);
  int rows = last_row(Z0, net, reach) - from + 1;
  int of = wide ? WIDE_PIECES : NARROW_PIECES;
  int k = wide ? piece : piece - WIDE_PIECES;
  int x0 = first_row(X0, net, reach);
  int x1 = last_row(X0, net, reach);
  for (int cz = from + rows * k / of; cz < from + rows * (k + 1) / of; ++cz) for (int cx = x0; cx <= x1; ++cx){
    if (!wide){
      draw_small(cx, cz);
      continue;
    }
    struct Big* b = big_at(cx, cz);
    if (b->what && draws_near(b->X, b->Z, WIDE_REACH)) draw_big(b);
  }
}
