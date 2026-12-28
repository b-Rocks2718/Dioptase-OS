/* The harbour. Its moat is a body of water that is held at a height (FROM_HELD): whatever runs into it vanishes there, and its
 * level rises when a new water has arrived for good. */
#include "harbour.h"
#include "region.h"
#include "scene.h"
#include "land_load.h"
#include "folk.h"
#include "spark.h"
#include "hud.h"
#include "plat.h"

#define BASIN_MOST 80000
static int* basin;                   /* cells of the moat, by index */
static int cells;
static int level;                    /* as it is, 1/32 m */
static int walk;                     /* the cell that is brought to the level next */
static int walks;                    /* rounds that are still to be made */
static short goals[6] = {0, 244, 249, 253, 256, 258};      /* metres, by how many waters */

int harbour_level(void){ return level; }

/* All cells that hang together with the bed of the moat and are lower than its quays. */
static void find_basin(void){
  static int* queue;
  int head = 0, tail = 0;
  /* Large tables of their own: what is in the program itself must stay within its reach of a megabyte. */
  if (!basin) basin = (int*)plat_alloc(BASIN_MOST * 4);
  if (!queue) queue = (int*)plat_alloc(BASIN_MOST * 4);
  /* A held cell can still be dry, so restoring dirty water blocks
   * alone need not clear the visited marks from the previous flight.
   * Retain any new source assigned during the land restore. */
  for (int i = 0; i < cells; ++i){
    int at = basin[i];
    if (g_from[at] == FROM_HELD) g_from[at] = FROM_NOBODY;
  }
  cells = 0;
  if (!basin || !queue) return;
  int sx = (HARBOUR_X >> CELL_SHIFT) + 121, sy = HARBOUR_Y >> CELL_SHIFT;          /* 485 m east of the middle: the moat's own middle */
  int first = LAND_AT(sx, sy);
  if (g_ground[first] > HEIGHT(262)) return;
  g_from[first] = FROM_HELD;
  queue[tail++] = sy << 16 | sx;
  basin[cells++] = first;
  while (head < tail){
    int x = queue[head] & 65535, y = queue[head] >> 16;
    ++head;
    for (int d = 0; d < 4; ++d){
      int xx = x + (d == 0) - (d == 1), yy = y + (d == 2) - (d == 3);
      int dx = xx - (HARBOUR_X >> CELL_SHIFT), dy = yy - (HARBOUR_Y >> CELL_SHIFT);
      if (dx * dx + dy * dy > 156 * 156 || cells >= BASIN_MOST) continue;
      int at = LAND_AT(xx, yy);
      if (g_from[at] == FROM_HELD || g_ground[at] > HEIGHT(262)) continue;
      g_from[at] = FROM_HELD;
      basin[cells++] = at;
      queue[tail++] = yy << 16 | xx;
    }
  }
  /* In the order of the maps, so that a stretch of the list lies in one or two blocks. */
  int n = cells;
  cells = 0;
  for (int b = 0; b < 4096 && cells < n; ++b){
    int dx = ((b & 63) << 5) + 16 - (HARBOUR_X >> CELL_SHIFT), dy = ((b >> 6) << 5) + 16 - (HARBOUR_Y >> CELL_SHIFT);
    if (dx * dx + dy * dy > 180 * 180) continue;
    for (int at = b << 10; at < (b + 1) << 10; ++at) if (g_from[at] == FROM_HELD) basin[cells++] = at;
  }
}

/* Bring some cells to the level; the picture learns of it block by block. */
static void fill(int many){
  int block = -1;
  while (many-- > 0 && cells){
    int at = basin[walk];
    int deep = level - g_ground[at];
    g_water[at] = (unsigned short)(deep > 0 ? deep : 0);
    if (at >> 10 != block){
      block = at >> 10;
      int x = (block & 63) << 5, y = (block >> 6) << 5;
      water_changed(x, y, x + 31, y + 31);
    }
    if (++walk >= cells){
      walk = 0;
      if (walks) --walks;
      if (!walks) return;
    }
  }
}

/* How high it stands with the waters that have come. */
static int goal_level(void){
  int n = 0;
  for (int i = 1; i <= 5; ++i) n += st.waters >> i & 1;
  return goals[n] * HEIGHT_PER_M;
}

void harbour_open(void){
  sea_open();
  find_basin();
  level = goal_level();
  walk = 0;
  walks = 1;
  fill(cells);
  for (int i = 0; i < 16; ++i) g_arrived[i] = 0;
}

void harbour_arrive(int n){
  if (st.waters >> n & 1) return;
  st.waters |= 1 << n;
  audio_effect(SFX_WATER_ARRIVE, 255);
  audio_effect(SFX_CHEER, 230);
  g_keep = 1;
}

void harbour_beat(void){
  if (g_ticks % 20 == 0) for (int n = 1; n <= 5; ++n) if (g_arrived[n] > 3000 && !(st.waters >> n & 1)) harbour_arrive(n);
  int goal = goal_level();
  if (sea_inlet()) goal = HEIGHT(262);
  if (level < goal && g_ticks % 4 == 0){
    if (!level) level = HEIGHT(224);
    level = fx_min(level + 2, goal);
    walks = 2;
  }
  if (walks) fill(fx_max(cells / 12, 1));
}
