/* The grid of cells; see world.h. */
#include "plat.h"
#include "loops.h"
#include "world.h"

struct World* world;
unsigned short* world_cells;
unsigned short* world_wall;
unsigned* world_wake[2];
unsigned* world_blocks;
unsigned* world_base;
unsigned* world_gives;

int world_init(void){
  world = (struct World*)plat_shared_pages(sizeof(struct World));
  world_gives = (unsigned*)plat_shared_pages(COLOURS * 4);
  world_cells = (unsigned short*)plat_shared_pages(WORLD_CELLS * 2);
  world_wall = (unsigned short*)plat_shared_pages(WORLD_CELLS * 2);
  world_wake[0] = (unsigned*)plat_shared_pages(WAKE_WORDS * 4);
  world_wake[1] = (unsigned*)plat_shared_pages(WAKE_WORDS * 4);
  world_blocks = (unsigned*)plat_shared_pages((BLOCKS_ALL + 2 * BLOCKS_BEYOND * BLOCKS_W) * 4);
  world_base = (unsigned*)plat_shared_pages(BLOCKS_ALL * 4);
  if (!world || !world_gives || !world_cells || !world_wall) return -1;
  if (!world_wake[0] || !world_wake[1] || !world_blocks || !world_base) return -1;
  world_blocks += BLOCKS_BEYOND * BLOCKS_W;
  return 0;
}

void world_open(int height){
  world->height = height;
  world->tick = 0;
  world->random = 12345;
  clear_words(world_wake[0], WAKE_WORDS);
  clear_words(world_wake[1], WAKE_WORDS);
  clear_words(world_base, BLOCKS_ALL);
  for (int i = -BLOCKS_BEYOND * BLOCKS_W; i < 0; i++) world_blocks[i] = BLOCK_SOLID;
  for (int i = height >> BLOCK_SHIFT << BLOCKS_SHIFT; i < BLOCKS_ALL + BLOCKS_BEYOND * BLOCKS_W; i++) world_blocks[i] = BLOCK_SOLID;
}

void world_clear(int height, int cell, int wall){
  unsigned short* p = world_cells;
  unsigned short* w = world_wall;
  world_open(height);
  for (int y = 0; y < height; y++){
    int edge = y < WORLD_RIM || y >= height - WORLD_RIM;
    for (int x = 0; x < WORLD_W; x++){
      *p++ = edge || x < WORLD_RIM || x >= WORLD_W - WORLD_RIM ? CELL(BEDROCK, COL_EDGE) : cell;
      *w++ = wall;
    }
  }
}

int world_at(int x, int y){
  if ((unsigned)x >= WORLD_W || (unsigned)y >= (unsigned)world->height) return CELL(BEDROCK, COL_EDGE);
  return world_cells[(y << WORLD_SHIFT) + x];
}

void world_touch(int x, int y){
  int from = x - 1;
  unsigned* row = world_wake[world->now] + ((y - 1) << WAKE_SHIFT) + (from >> 5);
  int bit = from & 31;
  unsigned mask = 7u << bit;
  row[0] |= mask;
  row[WAKE_W] |= mask;
  row[2 * WAKE_W] |= mask;
  if (bit > 29){
    mask = 7u >> (32 - bit);
    row[1] |= mask;
    row[1 + WAKE_W] |= mask;
    row[1 + 2 * WAKE_W] |= mask;
  }
}

void world_put(int x, int y, int cell){
  if (x < WORLD_RIM || y < WORLD_RIM || x >= WORLD_W - WORLD_RIM || y >= world->height - WORLD_RIM) return;
  world_cells[(y << WORLD_SHIFT) + x] = cell;
  world_touch(x, y);
}

void world_sum(int x0, int y0, int x1, int y1){
  unsigned* gives = world_gives;
  int bx0 = x0 >> BLOCK_SHIFT;
  int bx1 = (x1 + BLOCK - 1) >> BLOCK_SHIFT;
  int by1 = (y1 + BLOCK - 1) >> BLOCK_SHIFT;
  for (int by = y0 >> BLOCK_SHIFT; by < by1; by++){
    unsigned* out = world_blocks + (by << BLOCKS_SHIFT) + bx0;
    unsigned* base = world_base + (by << BLOCKS_SHIFT) + bx0;
    unsigned short* p = world_cells + (by << (BLOCK_SHIFT + WORLD_SHIFT)) + (bx0 << BLOCK_SHIFT);
    for (int bx = bx0; bx < bx1; bx++){
      unsigned sum = *base++;
      for (int j = 0; j < BLOCK; j++){
        unsigned short* q = p + (j << WORLD_SHIFT);
        sum += gives[q[0] >> COL_SHIFT] + gives[q[1] >> COL_SHIFT] + gives[q[2] >> COL_SHIFT] + gives[q[3] >> COL_SHIFT];
      }
      *out++ = sum;
      p += BLOCK;
    }
  }
}

void world_sum_all(void){
  world_sum(0, 0, WORLD_W, world->height);
}

void world_sum_wall(int y0, int y1){
  int end = y1 << WORLD_SHIFT;
  for (int i = y0 >> BLOCK_SHIFT << BLOCKS_SHIFT; i < y1 >> BLOCK_SHIFT << BLOCKS_SHIFT; i++) world_base[i] = 0;
  for (int at = y0 << WORLD_SHIFT; at < end; at++){
    unsigned shine = BLOCK_SHINES(world_gives[world_wall[at]]);
    if (shine && world_cells[at] == AIR){
      int x = at & (WORLD_W - 1);
      world_base[(at >> (WORLD_SHIFT + BLOCK_SHIFT) << BLOCKS_SHIFT) + (x >> BLOCK_SHIFT)] += shine;
    }
  }
}
