/* The way to the player, for everybody who walks (s_mob.h).
 *
 * Instead of a search for each creature there is one for all: from the player's feet a wave
 * spreads over the ground around, a few columns in every tick, and notes for each column how
 * many steps it is away and how high the floor is there. Whoever stands in the field goes to
 * the neighbour that is a step nearer. While one field is being made the last one is used. It
 * only runs while somebody has asked for it a short while ago. */
#include "s_mob.h"

#define WAY_WIDE 48                  /* columns on a side, the player in the middle */
#define WAY_CELLS 2304               /* WAY_WIDE * WAY_WIDE */
#define WAY_PACE 36                  /* columns in a tick */
#define WAY_ASKED 90                 /* ticks it goes on after somebody has asked */
#define WAY_DROP 3                   /* so far down one jumps on the way */
#define WAY_MOST 60                  /* steps; what is farther is not looked at */

static unsigned char way_steps[2][WAY_CELLS];   /* 0: not reached; else steps + 1 */
static unsigned char way_floor[2][WAY_CELLS];
static int way_x[2];                 /* the window column of its first corner */
static int way_z[2];
static int way_have;                 /* 1: the finished one can be used */
static int way_done;                 /* which of the two is finished */
static short way_queue[WAY_CELLS];
static int way_in;
static int way_out;
static int way_busy;
static int way_asked;

void way_forget(void){
  way_have = 0;
  way_busy = 0;
  way_asked = 0;
}

void way_shift(int dx, int dz){
  for (int i = 0; i < 2; ++i){
    way_x[i] -= dx;
    way_z[i] -= dz;
  }
}

#define WAY_SOLID(type) (g_blocks[type].flags & BF_SOLID)
/* Can somebody two blocks high stand there, and not in deep water or embers? */
static int stands(unsigned char* col, int y){
  if (WAY_SOLID(col[y]) || WAY_SOLID(col[y + 1]) || col[y] == BLOCK_LAVA) return 0;
  int below = col[y - 1];
  if (WAY_SOLID(below)) return 1;
  return (g_blocks[below].flags & BF_LIQUID) && below != BLOCK_LAVA && WAY_SOLID(col[y - 2]);
}

/* The floor in a column from which one gets to the height y next to it: a step up from it at
 * most, or a jump down. -1: there is none. */
static int floor_before(int x, int y, int z){
  if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_W - 1 || y < 4 || y > WORLD_H - 8 || !win_ready(x, z)) return -1;
  unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
  if (stands(col, y)) return y;
  if (stands(col, y - 1)) return WAY_SOLID(col[y + 1]) ? -1 : y - 1;
  for (int k = 1; k <= WAY_DROP; ++k) if (stands(col, y + k)) return y + k;
  return -1;
}

/* Begin a new one round the player, if they stand somewhere. */
static void way_begin(void){
  int which = way_done ^ 1;
  int y = (pl.y + 2000) >> FIX_SHIFT;
  int x = pl.x >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  for (int k = 0; k < 6 && y > 2 && !WAY_SOLID(world_get(x, y - 1, z)); ++k) y -= 1;
  way_x[which] = x - WAY_WIDE / 2;
  way_z[which] = z - WAY_WIDE / 2;
  for (int i = 0; i < WAY_CELLS; ++i) way_steps[which][i] = 0;
  int at = WAY_WIDE / 2 * WAY_WIDE + WAY_WIDE / 2;
  way_steps[which][at] = 1;
  way_floor[which][at] = (unsigned char)y;
  way_queue[0] = (short)at;
  way_in = 1;
  way_out = 0;
  way_busy = 1;
}

void way_tick(void){
  if (way_asked <= 0) return;
  way_asked -= 1;
  if (!way_busy) way_begin();
  int which = way_done ^ 1;
  unsigned char* steps = way_steps[which];
  unsigned char* floors = way_floor[which];
  for (int n = 0; n < WAY_PACE && way_out < way_in; ++n){
    int at = way_queue[way_out++];
    int cx = at % WAY_WIDE;
    int cz = at / WAY_WIDE;
    int y = floors[at];
    if (steps[at] >= WAY_MOST) continue;
    for (int d = 0; d < 4; ++d){
      int nx = cx + dir_x[d];
      int nz = cz + dir_z[d];
      if (nx < 0 || nz < 0 || nx >= WAY_WIDE || nz >= WAY_WIDE) continue;
      int to = nz * WAY_WIDE + nx;
      if (steps[to]) continue;
      int f = floor_before(way_x[which] + nx, y, way_z[which] + nz);
      if (f < 0) continue;
      steps[to] = (unsigned char)(steps[at] + 1);
      floors[to] = (unsigned char)f;
      way_queue[way_in++] = (short)to;
    }
  }
  if (way_out >= way_in){
    way_done = which;
    way_have = 1;
    way_busy = 0;
  }
}

int way_next(int x, int y, int z, int* to_x, int* to_z){
  way_asked = WAY_ASKED;
  if (!way_have) return 0;
  int cx = (x >> FIX_SHIFT) - way_x[way_done];
  int cz = (z >> FIX_SHIFT) - way_z[way_done];
  if (cx < 1 || cz < 1 || cx >= WAY_WIDE - 1 || cz >= WAY_WIDE - 1) return 0;
  unsigned char* steps = way_steps[way_done];
  int at = cz * WAY_WIDE + cx;
  int least = steps[at] ? steps[at] : 255;
  int best = -1;
  int by = y >> FIX_SHIFT;
  for (int d = 0; d < 4; ++d){
    int to = at + dir_x[d] + dir_z[d] * WAY_WIDE;
    if (!steps[to] || steps[to] >= least || way_floor[way_done][to] > by + 1) continue;
    least = steps[to];
    best = d;
  }
  if (best < 0) return 0;
  *to_x = ((cx + dir_x[best] + way_x[way_done]) << FIX_SHIFT) + FIX_HALF;
  *to_z = ((cz + dir_z[best] + way_z[way_done]) << FIX_SHIFT) + FIX_HALF;
  return 1;
}
