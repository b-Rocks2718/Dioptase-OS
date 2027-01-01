/* The land of the sandbox from above, or cut through: what a hundred walks would not show.
 *
 * (run from root/geode2)
 *
 *   map SEED X Z SIDE STEP OUT.ppm          biomes in colours with shaded heights around a place:
 *                                           SIDE pixels each way, one for STEP blocks
 *   map SEED X Z SIDE blocks OUT.ppm        the land as it is made, trees and all, a pixel a block
 *   map SEED X Z SIDE cut OUT.ppm           cut from west to east through Z, three pixels a block
 *   map SEED start                          where a new game begins, and what is around
 *   map SEED lands [N]                     the lands around the middle, N each way
 *   map SEED spot X Z                      the nearest place to that with nothing overhead: X Z y
 *   map SEED vista X Z                     somewhere near there with a wide view: X Z y YAW,YAW,YAW; with
 *                                           a height after it, not below that
 *   map SEED feet X Z                      where one gets on foot from there, and whether back
 *   map SEED slab X y Z                    what is solid around a place at one height
 *   map SEED col X Z                       what a column is made of
 *   map eSEED leaps                         the Edge: where one gets by leaping from the gate
 *   map SEED test N [X Z]                  N tiles come out the same alone and in any company; and
 *                                           how much is hollow, what floats, what would leak
 *   map SEED halls [N]                     the halls under it and where they open; its geodes
 *   map SEED view X y Z FAR                 where to stand, about FAR blocks away, to see that place:
 *                                           X Z yaw pitch y
 *   map N starts                            is there room to stand at the start of the first N seeds?
 *   map N reach                             how far those who begin there have to go: to each kind of
 *                                           geode and place on the Surface, and in the Hollow from
 *                                           where the nearest gate leads
 *   map SEED X Z SIDE count                 how much of each biome there is
 *
 * A seed with an h before it (h7) means the Hollow, one with an e the Edge.
 */
#include "host.h"
#include "../../game.h"
#include "../../sand.h"
#include "../../terra_in.h"

int win_x;
int win_z;
/* Room for eight by eight tiles, the last that have been made. */
static unsigned char tile[64 * TILE_CELLS * TILE_STRIDE * WORLD_H];
unsigned char* win_column(int tx, int tz, int cx, int cz){ return tile + (((tx & 7) + (tz & 7) * 8) * TILE_CELLS * TILE_STRIDE + cx + cz * TILE_STRIDE << COLUMN_SHIFT); }

static char* names[BIOMES] = {"meadow", "broadwood", "pinefell", "white crown", "dunes", "redsteps", "capwood", "mire", "shardlands", "ashlands", "blossom", "shallows", "deep", "beach", "", "",
  "glow forest", "ember coast", "bell canyon", "bone plain", "frost grotto", "old city", "", "", "edge"};
static int colours[BIOMES] = {0x8CC04A, 0x2F7A2C, 0x2C5A4C, 0xF0F4FC, 0xF0CC78, 0xC8603A, 0x8858B0, 0x5C6440, 0x6A4CD0, 0x3A3030, 0xF0A0C4, 0x48A8C8, 0x1C4C90, 0xF0E0A8, 0, 0,
  0x20A090, 0xC04020, 0x9080C0, 0xB0A080, 0x4080C0, 0x406070, 0, 0, 0x201030};

static int realm = SB_SURFACE;

static unsigned char* picture;
static int width;
static void dot(int x, int y, int colour, int light){
  for (int k = 0; k < 3; ++k) picture[(y * width + x) * 3 + k] = (unsigned char)fx_clamp(((colour >> (16 - k * 8)) & 255) * light / 256, 0, 255);
}
static void write_out(char* name, int high){
  void* f = fopen(name, "wb");
  char head[64];
  sprintf(head, "P6\n%d %d\n255\n", width, high);
  fwrite(head, 1, strlen(head), f);
  fwrite(picture, 1, width * high * 3, f);
  fclose(f);
}

#define KINDS 15
#define LANDS_ASKED 60
static char* kinds[KINDS] = {"green geode", "blue geode", "white geode", "yellow geode", "violet geode", "red geode", "opal geode", "black geode", "gate", "tower", "temple", "hall", "workshop", "wreck", "camp"};
static int reach[KINDS + 1][LANDS_ASKED];

/* How far it is from a place to the nearest of each kind, into a column of reach[]; which kinds:
 * bits. The gate's place goes to gate[]. */
static void ask_reach(int which, int X, int Z, int column, int* gate){
  for (int k = 0; k < KINDS; ++k){
    if (!(which >> k & 1)) continue;
    int at[3];
    int there = terra_nearest(k, X, Z, 4000, at);
    int far = there ? fx_hypot((at[0] - X) << 4, (at[2] - Z) << 4) >> 4 : 9999;
    int row = k == PLACE_GATE && which < 256 + 256 && !(which & 15) ? KINDS : k;
    reach[row][column] = far;
    if (k == PLACE_GATE && gate){
      gate[0] = there ? at[0] : X;
      gate[1] = there ? at[2] : Z;
    }
  }
}

/* map N reach */
static void tell_reach(int n){
  n = fx_min(n, LANDS_ASKED);
  for (int i = 0; i < n; ++i){
    unsigned seed = (unsigned)i * 7919u;
    int X, y, Z, yaw;
    int gate[2];
    terra_begin(SB_SURFACE, seed);
    terra_start(&X, &y, &Z, &yaw);
    ask_reach(0x7F0F, X, Z, i, gate);
    terra_begin(SB_HOLLOW, seed);
    ask_reach(0x1F0, gate[0] / 4, gate[1] / 4, i, 0);
  }
  for (int k = 0; k <= KINDS; ++k){
    int* r = reach[k];
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) if (r[j] < r[i]){
      int t = r[i];
      r[i] = r[j];
      r[j] = t;
    }
    printf("%-14s nearest %5d   half of them within %5d   nine in ten %5d   farthest %5d\n", k == KINDS ? "Hollow's gate" : kinds[k], r[0], r[n / 2], r[n * 9 / 10], r[n - 1]);
  }
}

/* The mean colour of every block seen from above, from the pictures (data/sand.dat). */
static int sand_ink[256];
static void colours_of(char* path){
  static unsigned char file[400000];
  void* f = fopen(path, "rb");
  if (!f || fread(file, 1, sizeof file, f) < 776) exit(1);
  fclose(f);
  int tiles = *(int*)(file + 4);
  for (int b = 0; b < 256; ++b){
    int c = ((unsigned short*)(file + 8))[file[776 + tiles * 256 + sand_blocks[b].tile[0]]];
    sand_ink[b] = (c & 15) * 0x110000 | (c >> 4 & 15) * 0x1100 | (c >> 8 & 15) * 0x11;
  }
}

static void make(int tx, int tz){
  for (int row = 0; row < TILE_CELLS; row += TERRA_ROWS) terra_rows(tx, tz, row);
  terra_grow(tx, tz);
}

/* A sum over the blocks of a tile. */
static unsigned sum_of(int tx, int tz){
  unsigned h = 0;
  for (int z = 0; z < TILE_CELLS; ++z) for (int x = 0; x < TILE_CELLS; ++x){
    unsigned* col = (unsigned*)win_column(tx, tz, x, z);
    for (int i = 0; i < WORLD_H / 4; ++i) h = (h ^ col[i]) * 16777619u + (h >> 15);
  }
  return h;
}

/* A block of the window of tiles in memory. */
static int block_at(int X, int y, int Z){ return win_column(TILE_OF(X), TILE_OF(Z), X - TILE_OF(X) * TILE_CELLS, Z - TILE_OF(Z) * TILE_CELLS)[y]; }

static int free_at(int X, int y, int Z){ return !(g_blocks[block_at(X, y, Z)].flags & BF_SOLID) && block_at(X, y, Z) != BLOCK_LAVA; }
static int foot_at(int X, int y, int Z){ return y > 1 && y < 126 && free_at(X, y, Z) && free_at(X, y + 1, Z) && (g_blocks[block_at(X, y - 1, Z)].flags & BF_SOLID); }

static int test(unsigned seed, int n, int X, int Z){
  unsigned rng = seed * 77u + 5u;
  int bad = 0;
  int tx0 = TILE_OF(X);
  int tz0 = TILE_OF(Z);
  static unsigned sums[4096];
  n = fx_min(n, 4096);
  int side = 1;
  while (side * side < n) side += 1;
  /* Each alone, with nothing known; then in another order, among others from far away. */
  for (int i = 0; i < n; ++i){
    terra_begin(realm, seed);
    make(tx0 + i % side, tz0 + i / side);
    sums[i] = sum_of(tx0 + i % side, tz0 + i / side);
  }
  int step = 7919 % n ? 7919 : 1;
  for (int i = 0; i < n; ++i){
    int k = i * step % n;
    if (fx_random(&rng, 4) == 0) terra_far(tx0 * 30 + fx_random(&rng, 9000), tz0 * 30 - fx_random(&rng, 9000));
    if (fx_random(&rng, 6) == 0) make(tx0 - 40 + fx_random(&rng, 80), tz0 + 60 + fx_random(&rng, 9));
    make(tx0 + k % side, tz0 + k / side);
    if (sum_of(tx0 + k % side, tz0 + k / side) != sums[k]){
      bad += 1;
      if (bad < 5) printf("tile %d %d is another one in company\n", tx0 + k % side, tz0 + k / side);
    }
  }
  /* The land itself, 7 x 7 tiles at a time. */
  int columns = 0;
  int hollow = 0;
  int runs = 0;
  int leaks = 0;
  int thin = 0;
  int adrift = 0;
  int shines = 0;
  int wet = 0;
  int open = 0;
  for (int b = 0; b < n; b += 49){
    int bx = tx0 + b / 49 % 8 * 7;
    int bz = tz0 + b / 49 / 8 * 7;
    for (int i = 0; i < 49; ++i) make(bx + i % 7, bz + i / 7);
    for (int z = bz * 30 + 1; z < bz * 30 + 209; ++z) for (int x = bx * 30 + 1; x < bx * 30 + 209; ++x){
      unsigned char* col = win_column(TILE_OF(x), TILE_OF(z), x - TILE_OF(x) * 30, z - TILE_OF(z) * 30);
      int h = terra_height(x, z);
      int caves = 0;
      int before = 0;
      columns += 1;
      if (col[0] != BLOCK_RIND_BLACK || col[1] != BLOCK_RIND_BLACK || col[2] == BLOCK_AIR) thin += 1;
      for (int y = 2; y < WORLD_H; ++y){
        int solid = col[y] != BLOCK_AIR && !(g_blocks[col[y]].flags & (BF_SHAPE | BF_CLEAR));
        if (solid && !before) runs += 1;
        if (!solid && y < h - 1 && col[y] != BLOCK_WATER) caves = 1;
        before = solid;
        shines += g_blocks[col[y]].light != 0;
        if (col[y] == BLOCK_WATER && !(g_blocks[col[y]].flags & BF_SHAPE)){
          for (int d = 0; d < 5; ++d){
            int o = block_at(x + (d == 0) - (d == 1), y - (d == 4), z + (d == 2) - (d == 3));
            if (o == BLOCK_AIR){
              leaks += 1;
              if (leaks % 9 == 1) printf("water at %d %d %d has air %s it\n", x, y, z, d == 4 ? "under" : "beside");
              break;
            }
          }
        }
        if (y > 2 && y < 100 && g_blocks[col[y]].dig == DIG_WOOD && col[y - 1] == BLOCK_WATER && col[y] != BLOCK_OLDROOT){
          wet += 1;
          if (wet < 5) printf("wood %d on water at %d %d %d\n", col[y], x, y, z);
        }
        if (solid && y > h && g_blocks[col[y]].dig != DIG_WOOD){
          int held = 0;
          for (int d = 0; d < 6; ++d) held |= block_at(x + (d == 0) - (d == 1), y + (d == 4) - (d == 5), z + (d == 2) - (d == 3)) != BLOCK_AIR;
          adrift += !held;
          if (!held && adrift < 60) printf("block %d hangs alone at %d %d %d\n", col[y], x, y, z);
        }
      }
      hollow += caves;
      open += h > TERRA_SEA && col[h - 1] == BLOCK_AIR;
    }
  }
  printf("%d tiles, %d of them not always the same; hollow under %d.%d%% of the columns, open to the day %d.%d%%, %d.%02d runs a column, %d leaks, %d holes in the bottom, %d single blocks in the air, %d trunks in water, %d shining blocks a tile\n", n, bad,
    hollow * 100 / columns, hollow * 1000 / columns % 10, open * 100 / columns, open * 1000 / columns % 10, 1 + runs / columns, (runs % columns) * 100 / columns, leaks, thin, adrift, wet, shines / (columns / 900));
  return bad || thin;
}

/* Where feet get from the middle of 7 x 7 tiles: a step up of one, down as far as one likes to
 * fall (4), two high. Says how much of the floor that is, how high one gets, and from where one
 * does not get back. */
#define ROUND 210
static unsigned char way_been[ROUND * ROUND * WORLD_H];
static int way_list[4000000];
static void walk_about(int X, int Z){
  int x0 = (TILE_OF(X) - 3) * TILE_CELLS;
  int z0 = (TILE_OF(Z) - 3) * TILE_CELLS;
  static int dx[4] = {1, -1, 0, 0};
  static int dz[4] = {0, 0, 1, -1};
  for (int i = 0; i < 49; ++i) make(TILE_OF(x0) + i % 7, TILE_OF(z0) + i / 7);
  int first = 0;
  for (int r = 0; r < 60 && !first; ++r) for (int k = 0; k < 8 && !first; ++k){
    int x = X - x0 + (fx_cos(k * 512) * r >> 16);
    int z = Z - z0 + (fx_sin(k * 512) * r >> 16);
    int y = terra_height(x0 + x, z0 + z);
    if (y > sea_top && y < 50 && foot_at(x0 + x, y, z0 + z)) first = x + z * ROUND + y * ROUND * ROUND;
  }
  for (int pass = 1; pass < 3; ++pass){
    /* First from there, then the same way back. */
    int in = 0;
    int out = 0;
    way_list[in++] = first;
    way_been[first] |= pass;
    while (out < in){
      int at = way_list[out++];
      int x = at % ROUND;
      int z = at / ROUND % ROUND;
      int y = at / (ROUND * ROUND);
      for (int k = 0; k < 4; ++k){
        int nx = x + dx[k];
        int nz = z + dz[k];
        if (nx < 0 || nz < 0 || nx >= ROUND || nz >= ROUND) continue;
        for (int up = pass == 1 ? -4 : -1; up <= (pass == 1 ? 1 : 4); ++up){
          int ny = y + up;
          if (!foot_at(x0 + nx, ny, z0 + nz)) continue;
          int low = up > 0 ? y : ny;
          int over_x = up > 0 ? x : nx;       /* the lower of the two has to be free up to the higher one's head */
          int over_z = up > 0 ? z : nz;
          int free = 1;
          for (int u = low; u < fx_max(y, ny) + 2; ++u) free &= free_at(x0 + over_x, u, z0 + over_z);
          int to = nx + nz * ROUND + ny * ROUND * ROUND;
          if (!free || (way_been[to] & pass) || pass == 2 && !(way_been[to] & 1)) continue;
          way_been[to] |= pass;
          way_list[in++] = to;
        }
      }
    }
  }
  int floors = 0;
  int got = 0;
  int high = 0;
  int up70 = 0;
  int stuck = 0;
  int told = 0;
  for (int z = 0; z < ROUND; ++z) for (int x = 0; x < ROUND; ++x){
    int h = terra_height(x0 + x, z0 + z);
    if (h > sea_top && h < 60 && foot_at(x0 + x, h, z0 + z)){
      floors += 1;
      got += way_been[x + z * ROUND + h * ROUND * ROUND] & 1;
    }
    for (int y = 2; y < 126; ++y){
      int been = way_been[x + z * ROUND + y * ROUND * ROUND];
      if (been) high = fx_max(high, y);
      up70 += been && y >= 70;
      if (been == 1){
        stuck += 1;
        if (told < 6 && stuck % 23 == 1){
          told += 1;
          printf("  no way back from %d %d %d (%s)\n", x0 + x, y, z0 + z, names[terra_biome(x0 + x, z0 + z)]);
        }
      }
    }
  }
  printf("from %d %d %d on foot: %d%% of %d places on the floor, up to %d (%d places over 70), %d without a way back\n", x0 + first % ROUND, first / (ROUND * ROUND), z0 + first / ROUND % ROUND, got * 100 / fx_max(floors, 1), floors, high, up70, stuck);
}

/* Flood over all that one can stand on at the Edge, from the gate, with leaps of up to three
 * columns, one up and three down; what one gets to at each twelfth of the ring, and on the disc. */
static void walk_leaps(void){
  static unsigned char been[240 * 240 * 128];
  static int list[2000000];
  int in = 0;
  int out = 0;
  for (int i = 0; i < 64; ++i) make(i % 8 - 4, i / 8 - 1);
  list[in++] = 120 + 34 * 240 + terra_height(0, 4) * 57600;
  been[list[0]] = 1;
  while (out < in){
    int at = list[out++];
    int x = at % 240;
    int z = at / 240 % 240;
    int y = at / 57600;
    for (int dz = -3; dz <= 3; ++dz) for (int dx = -3; dx <= 3; ++dx) for (int dy = -3; dy <= 1; ++dy){
      int nx = x + dx;
      int nz = z + dz;
      if (dx * dx + dz * dz > 10 || nx < 0 || nz < 0 || nx > 239 || nz > 239 || !foot_at(nx - 120, y + dy, nz - 30)) continue;
      int to = nx + nz * 240 + (y + dy) * 57600;
      if (been[to]) continue;
      been[to] = 1;
      list[in++] = to;
    }
  }
  int got[13];
  for (int i = 0; i < 13; ++i) got[i] = 0;
  for (int i = 0; i < in; ++i){
    int x = list[i] % 240 - 120;
    int z = list[i] / 240 % 240 - 30 - 84;
    if (x * x + z * z < 27 * 27) got[12] += 1;
    else got[((fx_atan2(z, x) - 3072 + 170) & 4095) / 342] += 1;
  }
  printf("one gets to so many places on the pieces, from the gate's on:");
  for (int i = 0; i < 12; ++i) printf(" %d", got[i]);
  printf("; on the disc %d; kinds", got[12]);
  for (int i = 0; i < 12; ++i) printf(" %d", edge_kind(i));
  printf("\n");
}

static void from_above(int X0, int Z0, int side){
  int* high = calloc(4, side * side);
  int* type = calloc(4, side * side);
  for (int tz = TILE_OF(Z0); tz <= TILE_OF(Z0 + side - 1); ++tz) for (int tx = TILE_OF(X0); tx <= TILE_OF(X0 + side - 1); ++tx){
    make(tx, tz);
    for (int cz = 0; cz < TILE_CELLS; ++cz) for (int cx = 0; cx < TILE_CELLS; ++cx){
      int x = tx * TILE_CELLS + cx - X0;
      int z = tz * TILE_CELLS + cz - Z0;
      if (x < 0 || z < 0 || x >= side || z >= side) continue;
      unsigned char* col = win_column(tx, tz, cx, cz);
      int y = WORLD_H - 1;
      /* In the Hollow, from under its roof. */
      if (realm == SB_HOLLOW) while (y > 0 && col[y] != BLOCK_AIR) y -= 1;
      while (y > 0 && (col[y] == BLOCK_AIR || (g_blocks[col[y]].flags & BF_SHAPE))) y -= 1;
      int under = y;
      while (col[y] == BLOCK_WATER && col[under] == BLOCK_WATER) under -= 1;
      type[z * side + x] = col[y] | col[under] << 8 | (y - under) << 16;
      high[z * side + x] = y;
    }
  }
  for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x){
    int h = high[z * side + x];
    int t = type[z * side + x];
    int lit = 200 + h - 50 + (h - high[fx_max(z - 1, 0) * side + fx_max(x - 1, 0)]) * 26;
    int c = sand_ink[t & 255];
    if ((t & 255) == BLOCK_WATER){
      int a = sand_ink[t >> 8 & 255];
      int d = fx_min((t >> 16) * 22 + 60, 230);
      c = 0;
      for (int k = 0; k < 24; k += 8) c |= (((a >> k & 255) * (256 - d) + (0x2868A8 >> k & 255) * d) >> 8) << k;
    }
    dot(x, z, c, fx_clamp(lit, 90, 400));
  }
}

int main(int argc, char** argv){
  if (argc < 3) return 1;
  fx_init();
  colours_of("data/sand.dat");
  g_blocks = sand_blocks;
  if (argv[1][0] == 'h' || argv[1][0] == 'e'){
    realm = argv[1][0] == 'h' ? SB_HOLLOW : SB_EDGE;
    argv[1] += 1;
  }
  terra_begin(realm, (unsigned)atoi(argv[1]));
  if (!strcmp(argv[2], "starts")){
    int bad = 0;
    int meadows = 0;
    int woods = 0;
    for (int seed = 0; seed < atoi(argv[1]); ++seed){
      int X, y, Z, yaw;
      terra_begin(SB_SURFACE, (unsigned)seed * 7919u);
      terra_start(&X, &y, &Z, &yaw);
      make(TILE_OF(X), TILE_OF(Z));
      int in[3];
      for (int i = -1; i < 2; ++i) in[i + 1] = block_at(X, y + i, Z);
      if (!(g_blocks[in[0]].flags & BF_SOLID) || g_blocks[in[1]].flags & BF_SOLID || g_blocks[in[2]].flags & BF_SOLID){
        printf("seed %u: at %d %d %d stands %d %d %d\n", (unsigned)seed * 7919u, X, y, Z, in[0], in[1], in[2]);
        bad += 1;
      }
      meadows += terra_biome(X, Z) == BIOME_MEADOW;
      int there = 0;
      for (int i = 0; i < 16; ++i) there |= terra_biome(X + (fx_cos(i * 256) * 70 >> 16), Z + (fx_sin(i * 256) * 70 >> 16)) == BIOME_BROADWOOD;
      woods += there;
    }
    printf("%d without room, %d in a meadow, %d with a broadwood within 70 blocks\n", bad, meadows, woods);
    return 0;
  }
  if (!strcmp(argv[2], "reach")){
    tell_reach(atoi(argv[1]));
    return 0;
  }
  if (!strcmp(argv[2], "start")){
    int X, y, Z, yaw;
    terra_start(&X, &y, &Z, &yaw);
    printf("start %d %d %d, yaw %d: %s\n", X, y, Z, yaw * 360 / 4096, names[terra_biome(X, Z)]);
    return 0;
  }
  if (!strcmp(argv[2], "lands")){
    int n = argc > 3 ? atoi(argv[3]) : 4;
    for (int gz = -n; gz <= n; ++gz) for (int gx = -n; gx <= n; ++gx){
      struct Land* l = land_at(gx, gz);
      if (terra_height(l->X, l->Z) >= sea_top || realm == SB_HOLLOW) printf("%-12s %6d %6d  %3d\n", names[l->biome], l->X, l->Z, terra_height(l->X, l->Z));
    }
    return 0;
  }
  if (!strcmp(argv[2], "spot")){
    int X = atoi(argv[3]);
    int Z = atoi(argv[4]);
    int best = 1000000;
    int out[3] = {0, 0, 0};
    for (int tz = TILE_OF(Z) - 1; tz <= TILE_OF(Z) + 1; ++tz) for (int tx = TILE_OF(X) - 1; tx <= TILE_OF(X) + 1; ++tx){
      make(tx, tz);
      for (int cz = 0; cz < TILE_CELLS; ++cz) for (int cx = 0; cx < TILE_CELLS; ++cx){
        int x = tx * TILE_CELLS + cx;
        int z = tz * TILE_CELLS + cz;
        int h = fx_max(terra_height(x, z), sea_top);
        if (realm == SB_HOLLOW && win_column(tx, tz, cx, cz)[h - 1] == BLOCK_LAVA) continue;
        int d = (x - X) * (x - X) + (z - Z) * (z - Z);
        unsigned char* col = win_column(tx, tz, cx, cz);
        int y = h;
        while (y < WORLD_H && (col[y] == BLOCK_AIR || (g_blocks[col[y]].flags & BF_SHAPE))) y += 1;
        if (y < (realm == SB_HOLLOW ? fx_max(h + 12, 60) : WORLD_H) || d >= best) continue;
        best = d;
        out[0] = x;
        out[1] = z;
        out[2] = h;
      }
    }
    printf("%d %d %d\n", out[0], out[1], out[2]);
    return 0;
  }
  if (!strcmp(argv[2], "vista")){
    /* Of some places around, the one from which one sees farthest, and its best directions. */
    int X = atoi(argv[3]);
    int Z = atoi(argv[4]);
    int most = -1;
    int out[3] = {0, 0, 0};
    int far[16];
    unsigned rng = 5;
    for (int i = -3; i <= 3; ++i) for (int k = -3; k <= 3; ++k) make(TILE_OF(X) + i, TILE_OF(Z) + k);
    for (int n = 0; n < 400; ++n){
      int x = X - 45 + fx_random(&rng, 91);
      int z = Z - 45 + fx_random(&rng, 91);
      int y = terra_height(x, z);
      if (argc > 5) for (y = atoi(argv[5]); y < 110 && !foot_at(x, y, z); ) y += 1;
      if (y < sea_top || y > 109 || block_at(x, y, z) || block_at(x, y + 1, z) || block_at(x, y + 2, z) || !(g_blocks[block_at(x, y - 1, z)].flags & BF_SOLID)) continue;
      int here[16];
      int sum = 0;
      for (int a = 0; a < 16; ++a){
        int least = 1000;
        for (int up = 1; up < 8; up += 3){
          int t = 0;
          while (t < 60 && !block_at(x + (fx_cos(a * 256) * t >> 16), y + up, z + (fx_sin(a * 256) * t >> 16))) t += 1;
          least = fx_min(least, t);
        }
        here[a] = least;
        sum += least < 6 ? least * 3 - 60 : least;
      }
      if (sum <= most) continue;
      most = sum;
      out[0] = x;
      out[1] = y;
      out[2] = z;
      for (int a = 0; a < 16; ++a) far[a] = here[a];
    }
    printf("%d %d %d ", out[0], out[2], out[1]);
    for (int i = 0; i < 3; ++i){
      int a = 0;
      for (int k = 1; k < 16; ++k) if (far[k] > far[a]) a = k;
      printf(i ? ",%d" : "%d", a * 360 / 16);
      for (int k = -2; k <= 2; ++k) far[(a + k) & 15] = -1;
    }
    printf("\n");
    return 0;
  }
  if (!strcmp(argv[2], "ledge")){
    /* A pillar's ledge, turn by turn: where one can stand on it (the way down there is .), 64
     * places to a turn and four beside each other. */
    static struct Pillar near[6];
    int n = pillars_near(atoi(argv[3]), atoi(argv[4]), atoi(argv[3]), atoi(argv[4]), 60, near, 6);
    for (int i = 0; i < n; ++i){
      struct Pillar* p = &near[i];
      printf("pillar at %d %d, %d thick, floor %d, turn %d\n", p->X, p->Z, p->r, p->y, p->turn);
      if (!p->turn) continue;
      for (int tx = -2; tx <= 2; ++tx) for (int tz = -2; tz <= 2; ++tz) make(TILE_OF(p->X) + tx, TILE_OF(p->Z) + tz);
      for (int k = 0; k < 6; ++k) for (int out = 0; out < 4; ++out){
        for (int a = 0; a < 64; ++a){
          int angle = (p->turn < 0 ? -(a * 64) : a * 64) - p->phase;
          int over = a / 4 + k * LEDGE_RISE;
          int foot = 0;
          while (foot < 20 && 46 / (foot + 1) - 1 > over) foot += 1;
          int far = p->r + foot + out;
          int x = p->X + (fx_cos(angle & 4095) * far >> 16);
          int z = p->Z + (fx_sin(angle & 4095) * far >> 16);
          int y = p->y + over;
          printf("%c", foot_at(x, y, z) || foot_at(x, y + 1, z) || foot_at(x, y - 1, z) ? '.' : block_at(x, y, z) ? '#' : ' ');
        }
        printf("  %d %d\n", k, out);
      }
    }
    return 0;
  }
  if (!strcmp(argv[2], "slab")){
    /* Around a place at that height, 60 blocks each way: . air, # blocks, o blocks one can stand on. */
    int X = atoi(argv[3]);
    int y = atoi(argv[4]);
    int Z = atoi(argv[5]);
    for (int tx = -1; tx <= 1; ++tx) for (int tz = -1; tz <= 1; ++tz) make(TILE_OF(X) + tx, TILE_OF(Z) + tz);
    for (int z = Z - 20; z <= Z + 20; ++z){
      for (int x = X - 30; x <= X + 30; ++x) printf("%c", foot_at(x, y, z) ? 'o' : block_at(x, y, z) ? '#' : foot_at(x, y - 1, z) ? '-' : foot_at(x, y + 1, z) ? '+' : '.');
      printf("\n");
    }
    return 0;
  }
  if (!strcmp(argv[2], "col")){
    /* What a column is made of, from below. */
    int X = atoi(argv[3]);
    int Z = atoi(argv[4]);
    make(TILE_OF(X), TILE_OF(Z));
    printf("height %d:", terra_height(X, Z));
    for (int y = 0; y < WORLD_H; ++y) if (!y || block_at(X, y, Z) != block_at(X, y - 1, Z)) printf(" %d:%s", y, block_at(X, y, Z) ? sand_names[block_at(X, y, Z)] : "-");
    printf("\n");
    return 0;
  }
  if (!strcmp(argv[2], "leaps")){
    /* The Edge: is there a way round and to the disc with leaps over two blocks and one up? */
    walk_leaps();
    return 0;
  }
  if (!strcmp(argv[2], "feet")){
    walk_about(atoi(argv[3]), atoi(argv[4]));
    return 0;
  }
  if (!strcmp(argv[2], "halls")){
    static char* kinds[5] = {"drip", "glow", "ice", "ember", "roots"};
    int n = argc > 3 ? atoi(argv[3]) : 3;
    for (int cz = -n; cz <= n; ++cz) for (int cx = -n; cx <= n; ++cx){
      struct Hall* h = hall_at(cx, cz);
      if (h->there) printf("%-6s %5d %5d y %3d, %2d wide; %s %5d %5d\n", kinds[h->kind], h->X, h->Z, h->y, h->wide, h->way ? "opens at" : "shut", h->mouth_X, h->mouth_Z);
    }
    for (int c = 0; c < 4; ++c) for (int i = 0; i < 4; ++i){
      struct Geode* g = geode_at(c + (realm == SB_HOLLOW ? HEART_VIOLET : 0), (i & 1) - 1, (i >> 1) - 1);
      printf("geode %d: %d %d %d, %s\n", c, g->X, g->y, g->Z, g->r ? names[terra_biome(g->X, g->Z)] : "none");
    }
    if (realm == SB_HOLLOW) for (int cz = -3; cz < 3; ++cz) for (int cx = -3; cx < 3; ++cx){
      int X;
      int Z;
      if (giant_at(cx, cz, &X, &Z)) printf("giant    %5d %5d\n", X, Z);
    }
    static char* places[13] = {"gate", "tower", "temple", "hall", "workshop", "wreck", "camp", "small", "", "", "", "", "bridge"};
    for (int k = PLACE_GATE; k <= PLACE_SMALL + 5; ++k) for (int i = 0; i < 9; ++i){
      int at[3];
      if (terra_nearest(k, (i % 3 - 1) * 400, (i / 3 - 1) * 400, 200, at)) printf("%-8s %5d %3d %5d in %s, %s\n", places[k - PLACE_GATE], at[0], at[1], at[2], names[terra_biome(at[0], at[2])], k > PLACE_SMALL || terra_place_of(at[0], at[1], at[2]) == k ? "ok" : "BUT IS SOMETHING ELSE");
    }
    return 0;
  }
  if (!strcmp(argv[2], "test")) return test((unsigned)atoi(argv[1]), atoi(argv[3]), argc > 5 ? atoi(argv[4]) : 0, argc > 5 ? atoi(argv[5]) : 0);
  if (!strcmp(argv[2], "view")){
    int X = atoi(argv[3]);
    int y = atoi(argv[4]);
    int Z = atoi(argv[5]);
    int far = atoi(argv[6]);
    int best = -1;
    int out[3] = {0, 0, 0};
    for (int i = -2; i <= 2; ++i) for (int k = -2; k <= 2; ++k) make(TILE_OF(X) + i, TILE_OF(Z) + k);
    for (int z = Z - far - 4; z <= Z + far + 4; ++z) for (int x = X - far - 4; x <= X + far + 4; ++x){
      int d = fx_near_hypot(x - X, z - Z);
      if (fx_abs(d - far) > 4) continue;
      int h = fx_max(terra_height(x, z), y < TERRA_SEA ? 0 : sea_top);
      if (block_at(x, h, z) || block_at(x, h + 1, z)) continue;
      int clear = 0;
      for (int up = -2; up <= 6; ++up) for (int side = -5; side <= 5; side += 5){
        int n = 1;
        for (; n < 40; ++n){
          int px = x * 40 + (X + (fx_abs(x - X) < fx_abs(z - Z) ? side : 0) - x) * n;
          int py = (h * 40 + 64) + (y + up - h - 2) * n;
          int pz = z * 40 + (Z + (fx_abs(x - X) < fx_abs(z - Z) ? 0 : side) - z) * n;
          int t = block_at(px / 40, py / 40, pz / 40);
          if (t && t != BLOCK_WATER && !(g_blocks[t].flags & BF_SHAPE)) break;
        }
        clear += n;
      }
      if (clear <= best) continue;
      best = clear;
      out[0] = x;
      out[1] = h;
      out[2] = z;
    }
    int yaw = fx_atan2(Z - out[2], X - out[0]) * 360 / 4096;
    int pitch = fx_atan2(y + 2 - out[1] - 2, far) * 360 / 4096;
    printf("%d %d %d %d %d\n", out[0], out[2], yaw, pitch > 180 ? pitch - 360 : pitch, out[1]);
    return 0;
  }
  int side = atoi(argv[4]);
  int X = atoi(argv[2]);
  int Z = atoi(argv[3]);
  if (!strcmp(argv[5], "count")){
    int count[BIOMES];
    for (int i = 0; i < BIOMES; ++i) count[i] = 0;
    for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x) count[terra_biome(X + (x - side / 2) * 32, Z + (z - side / 2) * 32)] += 1;
    for (int i = 0; i < BIOMES; ++i) if (count[i]) printf("%-12s %4.1f\n", names[i], count[i] * 100.0 / (side * side));
    return 0;
  }
  width = side;
  int high = side;
  picture = calloc(3, side * 3 * side * 3);
  if (!strcmp(argv[5], "blocks")) from_above(X - side / 2, Z - side / 2, side);
  else if (!strcmp(argv[5], "cut")){
    width = side * 3;
    high = WORLD_H * 3;
    int last = -1000000;
    for (int x = 0; x < side; ++x){
      int wx = X - side / 2 + x;
      int tx = TILE_OF(wx);
      int tz = TILE_OF(Z);
      if (tx != last) make(tx, tz);
      last = tx;
      unsigned char* col = win_column(tx, tz, wx - tx * TILE_CELLS, Z - tz * TILE_CELLS);
      for (int y = 0; y < WORLD_H; ++y) for (int k = 0; k < 9; ++k)
        dot(x * 3 + k % 3, (WORLD_H - 1 - y) * 3 + k / 3, col[y] ? sand_ink[col[y]] : y < terra_height(wx, Z) ? 0x101018 : 0xB8D8F0, 256);
    }
  } else {
    int step = atoi(argv[5]);
    for (int z = 0; z < side; ++z) for (int x = 0; x < side; ++x){
      int wx = X + (x - side / 2) * step;
      int wz = Z + (z - side / 2) * step;
      int h = terra_height(wx, wz);
      int b = terra_biome(wx, wz);
      int slope = h - terra_height(wx - step, wz - step);
      int c = colours[b];
      if (h < sea_top && b != BIOME_SHALLOWS && b != BIOME_DEEP) c = 0x60B8E0;
      dot(x, z, c, h < TERRA_SEA ? 256 - (TERRA_SEA - h) * 4 : fx_clamp(170 + (h - 50) * 2 + slope * 60 / step, 80, 380));
    }
  }
  write_out(argv[6], high);
  return 0;
}
