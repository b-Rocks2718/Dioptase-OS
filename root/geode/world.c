#include "geode.h"
#include "plat.h"

/*
 * World storage: block types, light, and the per-column records the renderer
 * marches through. See "World layout" and "Column records" in geode.h.
 */

unsigned char* g_vox;
unsigned char* g_light;
unsigned* g_cmap;
unsigned char* g_runs;
unsigned* g_cmap_dry;
unsigned char* g_runs_dry;
int g_world_top;
/* The highest column top in each square of COARSE_CELLS x COARSE_CELLS
 * columns: [(z >> COARSE_SHIFT) * COARSE_W + (x >> COARSE_SHIFT)]. */
static unsigned char coarse_top[900];       /* COARSE_W * COARSE_W */
int g_cell_x[WORLD_W];
int g_cell_z[WORLD_W];

#define T(name) TEX_##name
struct BlockInfo g_blocks[BLOCK_COUNT] = {
  /* top, side, bottom, light */
  {0, 0, 0, 0},                                                   /* air */
  {T(GRASS_TOP), T(GRASS_SIDE), T(DIRT), 0},
  {T(DIRT), T(DIRT), T(DIRT), 0},
  {T(STONE), T(STONE), T(STONE), 0},
  {T(SAND), T(SAND), T(SAND), 0},
  {T(GRAVEL), T(GRAVEL), T(GRAVEL), 0},
  {T(SNOW), T(SNOW), T(SNOW), 0},
  {T(ICE), T(ICE), T(ICE), 0},
  {T(WATER0), T(WATER0), T(WATER0), 0},
  {T(LAVA0), T(LAVA0), T(LAVA0), 15},
  {T(LOG_TOP), T(LOG_SIDE), T(LOG_TOP), 0},
  {T(LEAVES), T(LEAVES), T(LEAVES), 0},
  {T(PINE_LEAVES), T(PINE_LEAVES), T(PINE_LEAVES), 0},
  {T(CACTUS_TOP), T(CACTUS_SIDE), T(CACTUS_TOP), 0},
  {T(COAL_ORE), T(COAL_ORE), T(COAL_ORE), 0},
  {T(IRON_ORE), T(IRON_ORE), T(IRON_ORE), 0},
  {T(GOLD_ORE), T(GOLD_ORE), T(GOLD_ORE), 0},
  {T(DIOPTASE_ORE), T(DIOPTASE_ORE), T(DIOPTASE_ORE), 8},
  {T(DIOPTASE_BLOCK), T(DIOPTASE_BLOCK), T(DIOPTASE_BLOCK), 15},
  {T(BEDROCK), T(BEDROCK), T(BEDROCK), 0},
  {T(OBSIDIAN), T(OBSIDIAN), T(OBSIDIAN), 0},
  {T(SANDSTONE), T(SANDSTONE), T(SANDSTONE), 0},
  {T(MOSSY_STONE), T(MOSSY_STONE), T(MOSSY_STONE), 0},
  {T(CLAY), T(CLAY), T(CLAY), 0},
  {T(PLANKS), T(PLANKS), T(PLANKS), 0},
  {T(COBBLE), T(COBBLE), T(COBBLE), 0},
  {T(BRICK), T(BRICK), T(BRICK), 0},
  {T(STONE_BRICK), T(STONE_BRICK), T(STONE_BRICK), 0},
  {T(GLASS), T(GLASS), T(GLASS), 0},
  {T(PLANKS), T(BOOKSHELF), T(PLANKS), 0},
  {T(CRATE), T(CRATE), T(CRATE), 0},
  {T(LANTERN), T(LANTERN), T(LANTERN), 15},
  /* Of the circuit parts only a lit lamp gives light: a wire that glowed
   * would have the world relit every time a signal moved. */
  {T(WIRE_OFF), T(WIRE_OFF), T(WIRE_OFF), 0},
  {T(WIRE_ON), T(WIRE_ON), T(WIRE_ON), 0},
  {T(SWITCH_OFF), T(SWITCH_OFF), T(SWITCH_OFF), 0},
  {T(SWITCH_ON), T(SWITCH_ON), T(SWITCH_ON), 0},
  {T(LAMP_OFF), T(LAMP_OFF), T(LAMP_OFF), 0},
  {T(LAMP_ON), T(LAMP_ON), T(LAMP_ON), LAMP_LIGHT},
  {T(INVERTER_OFF), T(INVERTER_OFF), T(INVERTER_OFF), 0},
  {T(INVERTER_ON), T(INVERTER_ON), T(INVERTER_ON), 0},
  {T(BLAST_TOP), T(BLAST_SIDE), T(BLAST_TOP), 0},
  {T(SNOW), T(SNOW_SIDE), T(DIRT), 0},
  {T(WOOL_WHITE), T(WOOL_WHITE), T(WOOL_WHITE), 0},
  {T(WOOL_RED), T(WOOL_RED), T(WOOL_RED), 0},
  {T(WOOL_ORANGE), T(WOOL_ORANGE), T(WOOL_ORANGE), 0},
  {T(WOOL_YELLOW), T(WOOL_YELLOW), T(WOOL_YELLOW), 0},
  {T(WOOL_GREEN), T(WOOL_GREEN), T(WOOL_GREEN), 0},
  {T(WOOL_CYAN), T(WOOL_CYAN), T(WOOL_CYAN), 0},
  {T(WOOL_BLUE), T(WOOL_BLUE), T(WOOL_BLUE), 0},
  {T(WOOL_PURPLE), T(WOOL_PURPLE), T(WOOL_PURPLE), 0},
  {T(WOOL_BLACK), T(WOOL_BLACK), T(WOOL_BLACK), 0},
};
#undef T

int block_is_solid(int type){
  return BLOCK_SOLID(type);
}

/* Mark the border records of every tile: COL_EDGE where the border faces out
 * of the world, COL_GUARD between tiles. */
static void init_guards(unsigned* map, int tiles){
  for (int tz = 0; tz < tiles; ++tz){
    for (int tx = 0; tx < tiles; ++tx){
      unsigned* tile = map + (tz * tiles + tx) * TILE_RECORDS;
      for (int i = 0; i < TILE_STRIDE; ++i){
        int west = tx == 0 ? COL_EDGE : COL_GUARD;
        int east = tx == tiles - 1 ? COL_EDGE : COL_GUARD;
        int north = tz == 0 ? COL_EDGE : COL_GUARD;
        int south = tz == tiles - 1 ? COL_EDGE : COL_GUARD;
        tile[i * TILE_STRIDE] = COL_PACK(0, west, 0, 0);
        tile[i * TILE_STRIDE + TILE_STRIDE - 1] = COL_PACK(0, east, 0, 0);
        /* Rows last, so a corner belongs to the row border. A ray never
         * reaches a corner: it is moved to the next tile as soon as it steps
         * onto any border record. */
        tile[i] = COL_PACK(0, north, 0, 0);
        tile[(TILE_STRIDE - 1) * TILE_STRIDE + i] = COL_PACK(0, south, 0, 0);
      }
    }
  }
}

int world_init(void){
  g_vox = (unsigned char*)plat_alloc(VOXEL_BYTES);
  g_light = g_vox == NULL ? NULL : g_vox + WORLD_H;
  g_cmap = (unsigned*)plat_alloc(MAP_RECORDS * 4);
  g_runs = (unsigned char*)plat_alloc(MAP_RECORDS * RUN_BYTES);
  g_cmap_dry = (unsigned*)plat_alloc(MAP_RECORDS * 4);
  g_runs_dry = (unsigned char*)plat_alloc(MAP_RECORDS * RUN_BYTES);
  if (g_vox == NULL || g_light == NULL || g_cmap == NULL || g_runs == NULL) return -1;
  if (g_cmap_dry == NULL || g_runs_dry == NULL) return -1;

  for (int i = 0; i < WORLD_W; ++i){
    int tile = i / TILE_CELLS;
    int local = i % TILE_CELLS;
    g_cell_x[i] = tile * TILE_RECORDS + local + 1;
    g_cell_z[i] = tile * WORLD_TILES * TILE_RECORDS + (local + 1) * TILE_STRIDE;
  }
  init_guards(g_cmap, WORLD_TILES);
  init_guards(g_cmap_dry, WORLD_TILES);
  return 0;
}

int world_get(int x, int y, int z){
  /* The sides first: they are bedrock at every height, above the world's
   * top too, where everything inside them is air. A player who can fly
   * above the top must still not be able to leave. */
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 0) return BLOCK_BEDROCK;
  if (y >= WORLD_H) return BLOCK_AIR;
  return VOX(x, y, z);
}

/* Set by build_column when the column it scanned holds water. */
static int column_has_water;

/* Write the run list of the column of blocks `col` into `runs`, and return
 * its record, for a view that passes through `clear` as through air
 * (BLOCK_STOPS). Only the blocks below `height` are looked at: the caller
 * knows the ones from there up to be air. Sets column_has_water. */
static unsigned build_column(unsigned char* col, unsigned char* runs, int clear, int height){
  int count = 0;
  int top = 0;
  int gap = 0;
  int y = 0;
  int water = 0;
  for (int i = 0; i < RUN_BYTES; ++i) runs[i] = 0;
  while (y < height){
    while (y < height && !BLOCK_STOPS(col[y], clear)) y += 1;
    if (y >= height) break;
    int bottom = y;
    while (y < height && BLOCK_STOPS(col[y], clear)){
      water |= col[y] == BLOCK_WATER;
      y += 1;
    }
    if (count < RUNS_MAX){
      runs[count * 2] = (unsigned char)bottom;
      runs[count * 2 + 1] = (unsigned char)y;
    }
    count += 1;
    top = y;
    gap = bottom;
  }
  if (count > RUNS_MAX) runs[0] = RUNS_OVERFLOW;
  int type = top > 0 ? col[top - 1] : BLOCK_AIR;
  /* The light byte of the cell above the top: g_light is g_vox + WORLD_H. */
  int light = top < WORLD_H ? col[WORLD_H + top] : LIGHT_FULL_SKY;
  column_has_water = water;
  return COL_PACK(top, gap, type, light);
}

int world_hole(int x, int y, int z){
  int wet = world_get(x, y + 1, z) == BLOCK_WATER || world_get(x + 1, y, z) == BLOCK_WATER ||
            world_get(x - 1, y, z) == BLOCK_WATER || world_get(x, y, z + 1) == BLOCK_WATER ||
            world_get(x, y, z - 1) == BLOCK_WATER;
  return wet ? BLOCK_WATER : BLOCK_AIR;
}

void world_rebuild_column(int x, int z){
  int cell = CELL(x, z);
  unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
  unsigned char* runs = g_runs + cell * RUN_BYTES;
  unsigned char* dry = g_runs_dry + cell * RUN_BYTES;
  g_cmap[cell] = build_column(col, runs, BLOCK_AIR, WORLD_H);
  int top = COL_TOP(g_cmap[cell]);
  if (column_has_water){
    /* Without its water: there is none above the ordinary top to look for. */
    g_cmap_dry[cell] = build_column(col, dry, BLOCK_WATER, top);
  } else {
    /* The same column either way, as most on land are. */
    for (int i = 0; i < RUN_BYTES; ++i) dry[i] = runs[i];
    g_cmap_dry[cell] = g_cmap[cell];
  }
  /* The ordinary tops bound the dry ones too: taking water away only lowers
   * a column. */
  if (top > g_world_top) g_world_top = top;
  unsigned char* coarse = &coarse_top[(z >> COARSE_SHIFT) * COARSE_W + (x >> COARSE_SHIFT)];
  if (top > *coarse) *coarse = (unsigned char)top;
}

int world_top_near(int x, int z, int reach){
  int cx = x >> COARSE_SHIFT;
  int cz = z >> COARSE_SHIFT;
  int top = 0;
  for (int sz = cz - reach; sz <= cz + reach; ++sz){
    if (sz < 0 || sz >= COARSE_W) continue;
    for (int sx = cx - reach; sx <= cx + reach; ++sx){
      if (sx < 0 || sx >= COARSE_W) continue;
      if (coarse_top[sz * COARSE_W + sx] > top) top = coarse_top[sz * COARSE_W + sx];
    }
  }
  return top;
}

void world_set(int x, int y, int z, int type){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 0 || y >= WORLD_TOP_MAX) return;
  VOX(x, y, z) = (unsigned char)type;
  world_rebuild_column(x, z);
}

void world_rebuild_all(void){
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      world_rebuild_column(x, z);
    }
  }
}
