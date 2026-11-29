#include "geode.h"
#include "plat.h"

/*
 * Light: every air block carries sky light (how much open sky reaches it) and
 * block light (from glowing blocks), each 0..15, falling by one per block
 * travelled. Faces are shaded with the light of the air block they border.
 *
 * Water carries sky light too, for the view from under it (render_set_dry),
 * where faces border water: straight down from an open surface, fading
 * slowly with depth (WATER_LIGHT_BLOCKS), and from there, or from lit air,
 * into water under a roof, by a level a block as in air. It never leaves
 * the water again (light_enters), so nothing that is seen without looking
 * through water is lit differently for it.
 *
 * Light is always recomputed for a whole box of columns: the box is cleared,
 * reseeded from the sky, from its glowing blocks, and from the light standing
 * just outside its sides, and flooded again. A changed block can alter light
 * at most LIGHT_MAX blocks away, so a box that far around an edit, with the
 * unchanged light outside it as the boundary, gives the same result as
 * relighting the world.
 */

/* Work queue of block positions packed as x | z << 8 | y << 16. A ring: when
 * it is full further entries are dropped, which can only leave light dimmer
 * than it should be. */
#define QUEUE_SIZE 262144
#define QUEUE_MASK 262143
static int* queue;
static int queue_head;
static int queue_tail;

#define PACK_POS(x, y, z) ((x) | ((z) << 8) | ((y) << 16))

/* The box being relit: inclusive column bounds. Flooding never leaves it. */
static int box_x0;
static int box_z0;
static int box_x1;
static int box_z1;

/* Add a block position to the flood's work queue. */
static void queue_push(int pos){
  int next = (queue_tail + 1) & QUEUE_MASK;
  if (next == queue_head) return;
  queue[queue_tail] = pos;
  queue_tail = next;
}

/* Neighbor offsets: +x, -x, +z, -z, +y, -y. */
static int step_x[6] = {1, -1, 0, 0, 0, 0};
static int step_z[6] = {0, 0, 1, -1, 0, 0};
static int step_y[6] = {0, 0, 0, 0, 1, -1};

/* Whether light of the nibble `shift` selects passes from a block of type
 * `from` into a neighbor of type `into`. Any light goes from air to air. Sky
 * light also goes into water, from air or from other water, and never out
 * of it again: what reaches the sea bed must not light a cave beside it, or
 * anything else that is seen without looking through water. */
static int light_enters(int from, int into, int shift){
  if (into == BLOCK_AIR) return from == BLOCK_AIR;
  return shift == 4 && into == BLOCK_WATER && (from == BLOCK_AIR || from == BLOCK_WATER);
}

/* Drain the queue, spreading light outward within the box. `shift` selects
 * the nibble: 4 for sky light, 0 for block light. A neighbor is raised to one
 * less than the block being spread from and queued in turn. */
static void spread(int shift){
  while (queue_head != queue_tail){
    int pos = queue[queue_head];
    queue_head = (queue_head + 1) & QUEUE_MASK;
    int x = pos & 255;
    int z = (pos >> 8) & 255;
    int y = pos >> 16;
    int here = (CELL(x, z) << COLUMN_SHIFT) + y;
    int level = (g_light[here] >> shift) & 15;
    if (level <= 1) continue;
    for (int d = 0; d < 6; ++d){
      int nx = x + step_x[d];
      int nz = z + step_z[d];
      int ny = y + step_y[d];
      if (nx < box_x0 || nz < box_z0 || nx > box_x1 || nz > box_z1 || ny < 0 || ny >= WORLD_H) continue;
      int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
      if (!light_enters(g_vox[here], g_vox[index], shift)) continue;
      int have = (g_light[index] >> shift) & 15;
      if (have >= level - 1) continue;
      g_light[index] = (unsigned char)((g_light[index] & ~(15 << shift)) | ((level - 1) << shift));
      queue_push(PACK_POS(nx, ny, nz));
    }
  }
}

/* Height of the highest solid block plus one in column (x, z); 0 outside the
 * world, so its border never shades anything. */
static int column_top(int x, int z){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) return 0;
  return COL_TOP(g_cmap[CELL(x, z)]);
}

/* Whether column (x, z) is water that lies open to the sky over ground with
 * no hollow in it: then every block of water in the column is lit from
 * straight above, and none of it can be darker than the water beside it.
 * (Its record without water, g_cmap_dry, has no gap under its top.) A column
 * outside the world counts: there is nothing in it to light. */
static int open_water(int x, int z){
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) return 1;
  int cell = CELL(x, z);
  return COL_TYPE(g_cmap[cell]) == BLOCK_WATER && COL_GAP(g_cmap_dry[cell]) == 0;
}

/* Let the light standing in column (ox, oz), just outside the box, flow into
 * the box column (x, z) beside it: each block there that the light can
 * enter (light_enters) is raised to one less than its outside neighbor's
 * level in the nibble `shift` selects, and queued. */
static void inflow(int x, int z, int ox, int oz, int shift){
  if (ox < 0 || oz < 0 || ox >= WORLD_W || oz >= WORLD_W) return;
  unsigned char* inside = g_light + (CELL(x, z) << COLUMN_SHIFT);
  unsigned char* outside = g_light + (CELL(ox, oz) << COLUMN_SHIFT);
  unsigned char* blocks = g_vox + (CELL(x, z) << COLUMN_SHIFT);
  unsigned char* outside_blocks = g_vox + (CELL(ox, oz) << COLUMN_SHIFT);
  for (int y = 0; y < WORLD_H; ++y){
    int level = ((outside[y] >> shift) & 15) - 1;
    if (level <= 0 || !light_enters(outside_blocks[y], blocks[y], shift)) continue;
    if (((inside[y] >> shift) & 15) >= level) continue;
    inside[y] = (unsigned char)((inside[y] & ~(15 << shift)) | (level << shift));
    queue_push(PACK_POS(x, y, z));
  }
}

/* Seed the queue with the light entering the box through its four sides. */
static void inflow_sides(int shift){
  for (int x = box_x0; x <= box_x1; ++x){
    inflow(x, box_z0, x, box_z0 - 1, shift);
    inflow(x, box_z1, x, box_z1 + 1, shift);
  }
  for (int z = box_z0; z <= box_z1; ++z){
    inflow(box_x0, z, box_x0 - 1, z, shift);
    inflow(box_x1, z, box_x1 + 1, z, shift);
  }
}

void light_relight_box(int x0, int z0, int x1, int z1){
  if (queue == NULL) queue = (int*)plat_alloc(QUEUE_SIZE * 4);
  if (x0 < 0) x0 = 0;
  if (z0 < 0) z0 = 0;
  if (x1 > WORLD_W - 1) x1 = WORLD_W - 1;
  if (z1 > WORLD_W - 1) z1 = WORLD_W - 1;
  box_x0 = x0;
  box_z0 = z0;
  box_x1 = x1;
  box_z1 = z1;
  queue_head = 0;
  queue_tail = 0;

  /* Clear the box, then direct sky: every block above its column's highest
   * solid block. The column records' tops must be current. */
  for (int z = z0; z <= z1; ++z){
    for (int x = x0; x <= x1; ++x){
      int cell = CELL(x, z);
      int top = COL_TOP(g_cmap[cell]);
      unsigned* words = (unsigned*)(g_light + (cell << COLUMN_SHIFT));
      for (int i = 0; i < WORLD_H / 4; ++i) words[i] = 0;
      unsigned char* light = g_light + (cell << COLUMN_SHIFT);
      for (int y = top; y < WORLD_H; ++y) light[y] = LIGHT_FULL_SKY;
      /* Down through water that lies open to the sky. */
      unsigned char* blocks = g_vox + (cell << COLUMN_SHIFT);
      int depth = 0;
      for (int y = top - 1; y >= 0 && blocks[y] == BLOCK_WATER; --y){
        int level = LIGHT_MAX - 1 - depth / WATER_LIGHT_BLOCKS;
        if (level < WATER_LIGHT_MIN) level = WATER_LIGHT_MIN;
        light[y] = (unsigned char)(level << 4);
        depth += 1;
      }
    }
  }

  /* Sky light leaks sideways under overhangs: start from lit blocks that sit
   * lower than a neighboring column's top, and from the sky light outside. */
  for (int z = z0; z <= z1; ++z){
    for (int x = x0; x <= x1; ++x){
      int top = column_top(x, z);
      int reach = column_top(x + 1, z);
      int other = column_top(x - 1, z);
      if (other > reach) reach = other;
      other = column_top(x, z + 1);
      if (other > reach) reach = other;
      other = column_top(x, z - 1);
      if (other > reach) reach = other;
      for (int y = top; y < reach; ++y) queue_push(PACK_POS(x, y, z));
      /* And in water, into water under a roof: start from the lit water
       * that has dark water beside it. A column of open water over solid
       * ground has none at any height, and most of the sea's columns have
       * four of those around them: they are not looked through. */
      if (COL_TYPE(g_cmap[CELL(x, z)]) != BLOCK_WATER) continue;
      if (open_water(x + 1, z) && open_water(x - 1, z) && open_water(x, z + 1) && open_water(x, z - 1)) continue;
      unsigned char* blocks = g_vox + (CELL(x, z) << COLUMN_SHIFT);
      unsigned char* light = g_light + (CELL(x, z) << COLUMN_SHIFT);
      for (int y = top - 1; y >= 0 && blocks[y] == BLOCK_WATER; --y){
        int dark = 0;
        for (int d = 0; d < 4 && !dark; ++d){
          int nx = x + step_x[d];
          int nz = z + step_z[d];
          if (nx < x0 || nz < z0 || nx > x1 || nz > z1) continue;
          int index = (CELL(nx, nz) << COLUMN_SHIFT) + y;
          dark = g_vox[index] == BLOCK_WATER && (g_light[index] >> 4) + 1 < (light[y] >> 4);
        }
        if (dark) queue_push(PACK_POS(x, y, z));
      }
    }
  }
  inflow_sides(4);
  spread(4);

  /* Block light: glowing blocks light the air around them. That includes
   * the glowing blocks in the columns just outside the box, which light air
   * inside it: inflow_sides cannot bring that in, since it starts from the
   * light standing in the outside blocks, and a glowing block is no air
   * and holds none. (Without them the air beside a lamp at the box's edge
   * was lit only by way of the lamp's other neighbors, two levels short.) */
  int gx0 = x0 > 0 ? x0 - 1 : 0;
  int gz0 = z0 > 0 ? z0 - 1 : 0;
  int gx1 = x1 < WORLD_W - 1 ? x1 + 1 : WORLD_W - 1;
  int gz1 = z1 < WORLD_W - 1 ? z1 + 1 : WORLD_W - 1;
  for (int z = gz0; z <= gz1; ++z){
    for (int x = gx0; x <= gx1; ++x){
      int cell = CELL(x, z);
      unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
      int top = COL_TOP(g_cmap[cell]);
      for (int y = 1; y < top; ++y){
        int glow = g_blocks[col[y]].light;
        if (glow == 0) continue;
        for (int d = 0; d < 6; ++d){
          int nx = x + step_x[d];
          int nz = z + step_z[d];
          int ny = y + step_y[d];
          if (nx < x0 || nz < z0 || nx > x1 || nz > z1 || ny < 0 || ny >= WORLD_H) continue;
          int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
          if (BLOCK_SOLID(g_vox[index])) continue;
          if ((g_light[index] & 15) >= glow - 1) continue;
          g_light[index] = (unsigned char)((g_light[index] & 0xF0) | (glow - 1));
          queue_push(PACK_POS(nx, ny, nz));
        }
      }
    }
  }
  inflow_sides(0);
  spread(0);

  /* The column records cache the light above each column. */
  for (int z = z0; z <= z1; ++z){
    for (int x = x0; x <= x1; ++x){
      int cell = CELL(x, z);
      unsigned rec = g_cmap[cell];
      int top = COL_TOP(rec);
      unsigned light = top < WORLD_H ? g_light[(cell << COLUMN_SHIFT) + top] : LIGHT_FULL_SKY;
      g_cmap[cell] = (rec & ~0x00FF0000u) | (light << 16);
      rec = g_cmap_dry[cell];
      top = COL_TOP(rec);
      light = top < WORLD_H ? g_light[(cell << COLUMN_SHIFT) + top] : LIGHT_FULL_SKY;
      g_cmap_dry[cell] = (rec & ~0x00FF0000u) | (light << 16);
    }
  }
}

void light_init_world(void){
  light_relight_box(0, 0, WORLD_W - 1, WORLD_W - 1);
}
