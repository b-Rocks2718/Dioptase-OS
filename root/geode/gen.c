#include "geode.h"
#include "plat.h"

/*
 * World generator: one island in an ocean, built from a seed.
 *
 * Passes: (1) height and biome fields from smoothed value noise, (2) one
 * column of rock, soil, and water per (x, z), (3) cave tunnels, ore pockets,
 * and the hidden dioptase geodes, (4) trees and cacti. Everything is integer
 * arithmetic.
 */

#define SEA_LEVEL 20                /* water fills blocks below this height */
#define FIELD_CELLS 57600           /* WORLD_W * WORLD_W */
#define WORLD_CENTER 120
#define GEODE_COUNT 8                   /* GEODE_TOTAL in game.h */

/* xorshift32 state; never zero. */
static unsigned rng_state;

/* Next pseudo-random 32-bit value. */
static unsigned rng_next(void){
  unsigned x = rng_state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  rng_state = x;
  return x;
}

/* Pseudo-random value in [0, n) for n <= 65536, by scaling the high bits
 * instead of dividing. */
static int rng_below(int n){
  return (int)(((rng_next() >> 16) * (unsigned)n) >> 16);
}

/* Lattice hash for the noise: a seeded permutation of 0..255. */
static unsigned char perm[512];

/* Shuffle `perm` with the seeded generator, and double it so that lookups
 * of a sum of two indices need no wrap. */
static void perm_init(void){
  for (int i = 0; i < 256; ++i) perm[i] = i;
  for (int i = 255; i > 0; --i){
    int j = rng_below(i + 1);
    unsigned char t = perm[i];
    perm[i] = perm[j];
    perm[j] = t;
  }
  for (int i = 0; i < 256; ++i) perm[256 + i] = perm[i];
}

/* Value 0..255 of noise lattice point (ix, iz) in the layer named by `salt`. */
static int lattice(int ix, int iz, int salt){
  return perm[perm[(ix + salt) & 255] + (iz & 255)];
}

/* smoothstep(i / 64) * 256 for i = 0..64, built without division. */
static short fade64[65];

/* Fill fade64. */
static void fade_init(void){
  for (int i = 0; i <= 64; ++i){
    /* 3t^2 - 2t^3 with t = i/64, scaled by 256: (3*i*i*64 - 2*i*i*i) / 1024 */
    int sq = i * i;
    fade64[i] = (short)((sq * 192 - 2 * sq * i) >> 10);
  }
}

/* Add one layer of smooth value noise to `field` (WORLD_W x WORLD_W shorts).
 * Lattice spacing is 1 << shift blocks (shift 2..6). The layer's 0..255
 * values are scaled by weight / 256 before being added. */
static void noise_layer(short* field, int shift, int weight, int salt){
  int period = 1 << shift;
  int fade_step = 64 >> shift;
  for (int cz = 0; cz << shift < WORLD_W; ++cz){
    for (int cx = 0; cx << shift < WORLD_W; ++cx){
      int v00 = lattice(cx, cz, salt);
      int v10 = lattice(cx + 1, cz, salt);
      int v01 = lattice(cx, cz + 1, salt);
      int v11 = lattice(cx + 1, cz + 1, salt);
      for (int j = 0; j < period; ++j){
        int z = (cz << shift) + j;
        if (z >= WORLD_W) break;
        int fz = fade64[j * fade_step];
        int left = (v00 << 8) + (v01 - v00) * fz;
        int right = (v10 << 8) + (v11 - v10) * fz;
        int span = (right - left) >> 8;
        short* row = field + z * WORLD_W + (cx << shift);
        for (int i = 0; i < period; ++i){
          if ((cx << shift) + i >= WORLD_W) break;
          int value = (left + span * fade64[i * fade_step]) >> 8;   /* 0..255 */
          row[i] += (short)((value * weight) >> 8);
        }
      }
    }
  }
}

/* Island falloff: 256 inside INNER_RADIUS, 0 beyond OUTER_RADIUS, smooth
 * between, indexed by squared distance >> MASK_SHIFT. */
#define MASK_SHIFT 6
#define MASK_ENTRIES 512
static short island_mask[MASK_ENTRIES];
#define INNER_R2 4096               /* 64 blocks */
#define OUTER_R2 11664              /* 108 blocks */

/* Fill the island mask: full height out to the inner radius, falling
 * smoothly to nothing at the outer, by squared distance from the center. */
static void mask_init(void){
  for (int i = 0; i < MASK_ENTRIES; ++i){
    int r2 = i << MASK_SHIFT;
    if (r2 <= INNER_R2){
      island_mask[i] = 256;
    } else if (r2 >= OUTER_R2){
      island_mask[i] = 0;
    } else {
      /* t = (r2 - inner) / (outer - inner) as 0..64 */
      int t = ((r2 - INNER_R2) * 64) / (OUTER_R2 - INNER_R2);
      island_mask[i] = 256 - fade64[t];
    }
  }
}

/* Height (blocks) of the ground at each column, and its biome fields. */
static short* height_field;
static short* scratch_field;
static unsigned char* moisture_field;

/* Set block (x, y, z) if it is inside the world. */
static void put(int x, int y, int z, int type){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 1 || y >= WORLD_TOP_MAX) return;
  VOX(x, y, z) = type;
}

/* Pass 1: fill height_field and moisture_field. */
static void build_fields(void){
  short* base = height_field;
  short* aux = scratch_field;

  /* Broad terrain shape, 0..~478: four octaves. */
  plat_fill(base, 0, FIELD_CELLS * 2);
  noise_layer(base, 6, 256, 11);
  noise_layer(base, 5, 128, 23);
  noise_layer(base, 4, 64, 37);
  noise_layer(base, 3, 30, 41);

  /* Where the mountains are, 0..255, one broad octave plus detail. */
  plat_fill(aux, 0, FIELD_CELLS * 2);
  noise_layer(aux, 6, 200, 59);
  noise_layer(aux, 5, 56, 67);

  for (int i = 0; i < FIELD_CELLS; ++i){
    int rough = aux[i] - 96;
    if (rough < 0) rough = 0;
    rough = rough > 127 ? 255 : rough * 2;          /* 0..255, zero over the plains */
    int n = base[i];                                /* 0..478 */
    /* land height above the sea in 1/16 blocks: gentle plains, tall where rough */
    int amp = 40 + rough * 2;                       /* 40..550 */
    int land = 24 + ((n * amp) >> 8);               /* about 1.5 .. 66 */
    aux[i] = (short)land;
  }

  /* Coastline wobble, then blend land into sea floor by the island mask. */
  plat_fill(base, 0, FIELD_CELLS * 2);
  noise_layer(base, 5, 256, 73);
  noise_layer(base, 3, 64, 79);
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      int i = z * WORLD_W + x;
      int dx = x - WORLD_CENTER;
      int dz = z - WORLD_CENTER;
      int r2 = dx * dx + dz * dz + (base[i] - 160) * 28;
      if (r2 < 0) r2 = 0;
      int mi = r2 >> MASK_SHIFT;
      int mask = mi < MASK_ENTRIES ? island_mask[mi] : 0;
      /* sea floor sits 9 blocks under the surface; land rises from 1/16 units */
      int land16 = aux[i];
      int floor16 = -9 * 16;
      int h16 = floor16 + (((land16 - floor16) * mask) >> 8);
      int h = SEA_LEVEL + (h16 >> 4);
      if (h < 2) h = 2;
      if (h > WORLD_TOP_MAX - 11) h = WORLD_TOP_MAX - 11;   /* room for a tree on top */
      height_field[i] = (short)h;
    }
  }

  plat_fill(aux, 0, FIELD_CELLS * 2);
  noise_layer(aux, 6, 192, 97);
  noise_layer(aux, 4, 64, 101);
  for (int i = 0; i < FIELD_CELLS; ++i) moisture_field[i] = (unsigned char)aux[i];
}

/* The kinds of country, which decide a column's surface and what grows on it. */
#define BIOME_OCEAN 0
#define BIOME_BEACH 1
#define BIOME_DESERT 2
#define BIOME_PLAINS 3
#define BIOME_FOREST 4
#define BIOME_ROCK 5
#define BIOME_SNOW 6

/* The biome of a column, from its height and moisture. */
static int biome_at(int x, int z){
  int i = z * WORLD_W + x;
  int h = height_field[i];
  int wet = moisture_field[i];
  if (h < SEA_LEVEL) return BIOME_OCEAN;
  if (h <= SEA_LEVEL + 1) return BIOME_BEACH;
  if (h >= 46) return BIOME_SNOW;
  if (h >= 38) return BIOME_ROCK;
  if (wet < 78 && h < SEA_LEVEL + 12) return BIOME_DESERT;
  if (wet > 132) return BIOME_FOREST;
  return BIOME_PLAINS;
}

/* Pass 2: stack each column's blocks. */
static void build_columns(void){
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      int h = height_field[z * WORLD_W + x];
      int biome = biome_at(x, z);
      unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
      int top = BLOCK_GRASS;
      int under = BLOCK_DIRT;
      int soil = 3;
      if (biome == BIOME_OCEAN){
        top = h < SEA_LEVEL - 5 ? BLOCK_GRAVEL : BLOCK_SAND;
        under = BLOCK_SAND;
      } else if (biome == BIOME_BEACH){
        top = BLOCK_SAND;
        under = BLOCK_SAND;
      } else if (biome == BIOME_DESERT){
        top = BLOCK_SAND;
        under = BLOCK_SANDSTONE;
        soil = 4;
      } else if (biome == BIOME_ROCK){
        top = BLOCK_STONE;
        under = BLOCK_STONE;
        soil = 0;
      } else if (biome == BIOME_SNOW){
        top = BLOCK_SNOW;
        under = BLOCK_STONE;
        soil = 1;
      }
      col[0] = BLOCK_BEDROCK;
      for (int y = 1; y < h; ++y){
        col[y] = y >= h - 1 - soil ? under : BLOCK_STONE;
      }
      col[h - 1] = top;
      for (int y = h; y < SEA_LEVEL; ++y) col[y] = BLOCK_WATER;
    }
  }
}

/* Whether carving may remove this block: rock and soil, never water, sand
 * (which would let the sea in), or bedrock. */
static int carvable(int type){
  return type == BLOCK_STONE || type == BLOCK_DIRT || type == BLOCK_GRASS ||
         type == BLOCK_COAL_ORE || type == BLOCK_IRON_ORE || type == BLOCK_SANDSTONE ||
         type == BLOCK_SNOW;
}

/* Carve a ball of air of radius about r16 / 16 blocks around (cx, cy, cz).
 * Columns under the sea are left alone so tunnels never flood. */
static void carve_ball(int cx, int cy, int cz, int r16){
  int r = (r16 + 15) >> 4;
  int r2 = (r16 * r16) >> 8;
  for (int dz = -r; dz <= r; ++dz){
    for (int dx = -r; dx <= r; ++dx){
      int x = cx + dx;
      int z = cz + dz;
      if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_W - 1) continue;
      if (height_field[z * WORLD_W + x] < SEA_LEVEL + 1) continue;
      int d2 = dx * dx + dz * dz;
      for (int dy = -r; dy <= r; ++dy){
        int y = cy + dy;
        if (y < 2 || y >= WORLD_H) continue;
        if (d2 + dy * dy > r2) continue;
        if (carvable(VOX(x, y, z))) VOX(x, y, z) = BLOCK_AIR;
      }
    }
  }
}

/* Pass 3a: wandering tunnels. Each worm walks a block at a time, turning
 * gradually, and carves a ball at every step. */
static void carve_caves(void){
  for (int worm = 0; worm < 90; ++worm){
    int x = (20 + rng_below(WORLD_W - 40)) << 8;        /* 24.8 fixed */
    int z = (20 + rng_below(WORLD_W - 40)) << 8;
    int ground = height_field[(z >> 8) * WORLD_W + (x >> 8)];
    if (ground < SEA_LEVEL + 3) continue;
    int y = (5 + rng_below(ground - 6)) << 8;
    int yaw = rng_below(ANGLE_COUNT);
    int climb = rng_below(96) - 48;                     /* blocks per step, 8.8 */
    int length = 40 + rng_below(110);
    int radius = 22 + rng_below(20);                    /* 1/16 blocks */
    for (int step = 0; step < length; ++step){
      carve_ball(x >> 8, y >> 8, z >> 8, radius);
      x += g_sin[(yaw + ANGLE_QUARTER) & ANGLE_MASK] >> 6;   /* 2.14 -> 8.8 */
      z += g_sin[yaw & ANGLE_MASK] >> 6;
      y += climb;
      yaw += rng_below(301) - 150;
      climb += rng_below(33) - 16;
      if (climb > 80) climb = 80;
      if (climb < -80) climb = -80;
      radius += rng_below(7) - 3;
      if (radius < 18) radius = 18;
      if (radius > 44) radius = 44;
      if ((y >> 8) < 4) climb = 40;
    }
  }
}

/* Pass 3b: scatter `count` pockets of `ore` in stone between heights lo and hi. */
static void scatter_ore(int ore, int count, int lo, int hi, int size){
  for (int n = 0; n < count; ++n){
    int x = 2 + rng_below(WORLD_W - 4);
    int z = 2 + rng_below(WORLD_W - 4);
    int y = lo + rng_below(hi - lo);
    for (int k = 0; k < size; ++k){
      if (world_get(x, y, z) == BLOCK_STONE) put(x, y, z, ore);
      int axis = rng_below(6);
      if (axis == 0) x += 1;
      else if (axis == 1) x -= 1;
      else if (axis == 2) z += 1;
      else if (axis == 3) z -= 1;
      else if (axis == 4) y += 1;
      else y -= 1;
    }
  }
}

/* Where the geodes were buried, for the game's objective. */
int g_geode_x[GEODE_COUNT];
int g_geode_y[GEODE_COUNT];
int g_geode_z[GEODE_COUNT];

/* Pass 3c: bury the geodes: hollow balls of obsidian lined with dioptase,
 * spaced around the island. */
static void bury_geodes(void){
  for (int g = 0; g < GEODE_COUNT; ++g){
    int cx = 0;
    int cz = 0;
    int cy = 0;
    /* Try directions around the island until one has enough rock above. */
    for (int attempt = 0; attempt < 40; ++attempt){
      int angle = (g * (ANGLE_COUNT / GEODE_COUNT) + rng_below(ANGLE_COUNT / GEODE_COUNT)) & ANGLE_MASK;
      int reach = 28 + rng_below(48);
      cx = WORLD_CENTER + ((g_sin[(angle + ANGLE_QUARTER) & ANGLE_MASK] * reach) >> 14);
      cz = WORLD_CENTER + ((g_sin[angle] * reach) >> 14);
      cy = 8 + rng_below(6);
      if (height_field[cz * WORLD_W + cx] >= cy + 9) break;
    }
    g_geode_x[g] = cx;
    g_geode_y[g] = cy;
    g_geode_z[g] = cz;
    for (int dz = -5; dz <= 5; ++dz){
      for (int dx = -5; dx <= 5; ++dx){
        for (int dy = -5; dy <= 5; ++dy){
          int d2 = (dx * dx + dy * dy + dz * dz) * 4;   /* quarter-block units squared */
          int type;
          if (d2 > 81) continue;                        /* outside radius 4.5 */
          if (d2 > 49) type = BLOCK_OBSIDIAN;           /* shell beyond radius 3.5 */
          else if (d2 > 25) type = (rng_next() & 3) == 0 ? BLOCK_DIOPTASE : BLOCK_DIOPTASE_ORE;
          else type = BLOCK_AIR;
          put(cx + dx, cy + dy, cz + dz, type);
        }
      }
    }
  }
}

/* Pass 4 helpers. */

/* A round-topped tree with its trunk base at (x, y, z). */
static void plant_oak(int x, int y, int z){
  int trunk = 4 + rng_below(3);
  /* Each corner of the wide part is either there on both of its layers or
   * missing, so a column's leaves never have a gap: the renderer's fast path
   * covers columns with up to RUNS_MAX solid runs. */
  int corners = (int)(rng_next() & 15);
  for (int dy = trunk - 2; dy <= trunk + 1; ++dy){
    int reach = dy >= trunk ? 1 : 2;
    for (int dz = -reach; dz <= reach; ++dz){
      for (int dx = -reach; dx <= reach; ++dx){
        int corner = (dx == reach || dx == -reach) && (dz == reach || dz == -reach);
        if (corner){
          int which = (dx > 0 ? 1 : 0) + (dz > 0 ? 2 : 0);
          if (reach == 1 ? dy == trunk + 1 : !((corners >> which) & 1)) continue;
        }
        if (world_get(x + dx, y + dy, z + dz) == BLOCK_AIR) put(x + dx, y + dy, z + dz, BLOCK_LEAVES);
      }
    }
  }
  for (int dy = 0; dy < trunk; ++dy) put(x, y + dy, z, BLOCK_LOG);
}

/* A conical evergreen: a wide skirt, a narrow upper part, and a tip, so its
 * leaves are one solid run in every column. */
static void plant_pine(int x, int y, int z){
  int trunk = 6 + rng_below(3);
  for (int dy = 2; dy <= trunk + 1; ++dy){
    int reach = dy > trunk ? 0 : (dy >= trunk - 2 ? 1 : 2);
    for (int dz = -reach; dz <= reach; ++dz){
      for (int dx = -reach; dx <= reach; ++dx){
        if (reach == 2 && (dx == 2 || dx == -2) && (dz == 2 || dz == -2)) continue;
        if (world_get(x + dx, y + dy, z + dz) == BLOCK_AIR) put(x + dx, y + dy, z + dz, BLOCK_PINE_LEAVES);
      }
    }
  }
  for (int dy = 0; dy < trunk; ++dy) put(x, y + dy, z, BLOCK_LOG);
}

/* Pass 4: vegetation on a jittered grid so trees never touch trunks. */
static void plant_vegetation(void){
  for (int gz = 3; gz < WORLD_W - 3; gz += 4){
    for (int gx = 3; gx < WORLD_W - 3; gx += 4){
      int x = gx + rng_below(3) - 1;
      int z = gz + rng_below(3) - 1;
      int h = height_field[z * WORLD_W + x];
      int biome = biome_at(x, z);
      int roll = rng_below(100);
      if (world_get(x, h - 1, z) == BLOCK_AIR) continue;      /* a cave mouth */
      if (biome == BIOME_FOREST && roll < 55){
        if (h >= 34) plant_pine(x, h, z); else plant_oak(x, h, z);
      } else if (biome == BIOME_PLAINS && roll < 7){
        plant_oak(x, h, z);
      } else if (biome == BIOME_ROCK && roll < 12){
        plant_pine(x, h, z);
      } else if (biome == BIOME_DESERT && roll < 9){
        int tall = 2 + rng_below(2);
        for (int dy = 0; dy < tall; ++dy) put(x, h + dy, z, BLOCK_CACTUS);
      }
    }
  }
  /* Snow settles on whatever is highest above the snow line. */
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      if (height_field[z * WORLD_W + x] >= 42 && biome_at(x, z) != BIOME_SNOW){
        int h = height_field[z * WORLD_W + x];
        if (world_get(x, h - 1, z) == BLOCK_STONE && (rng_next() & 3) != 0) put(x, h - 1, z, BLOCK_SNOW);
      }
    }
  }
}

/* Height of the ground at (x, z) as generated (before caves and trees). */
int gen_ground_height(int x, int z){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) return 0;
  return height_field[z * WORLD_W + x];
}

void gen_world(unsigned seed, void (*progress)(int percent)){
  rng_state = seed * 2654435761u + 0x9E3779B9u;
  if (rng_state == 0) rng_state = 1;
  if (height_field == NULL){
    height_field = (short*)plat_alloc(FIELD_CELLS * 2);
    scratch_field = (short*)plat_alloc(FIELD_CELLS * 2);
    moisture_field = (unsigned char*)plat_alloc(FIELD_CELLS);
  }
  perm_init();
  fade_init();
  mask_init();
  if (progress != NULL) progress(2);
  build_fields();
  if (progress != NULL) progress(30);
  build_columns();
  if (progress != NULL) progress(45);
  carve_caves();
  if (progress != NULL) progress(60);
  scatter_ore(BLOCK_COAL_ORE, 420, 6, 40, 9);
  scatter_ore(BLOCK_IRON_ORE, 260, 4, 30, 6);
  scatter_ore(BLOCK_GOLD_ORE, 110, 3, 16, 5);
  scatter_ore(BLOCK_DIOPTASE_ORE, 50, 2, 12, 4);
  bury_geodes();
  if (progress != NULL) progress(70);
  plant_vegetation();
  if (progress != NULL) progress(80);
}
