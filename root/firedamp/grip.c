/* Feeling for surfaces; see grip.h. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"

/* The cells within GRIP_REACH, nearest first in no particular order: where they
 * are as an offset into world_cells, and how much they count. */
#define FEELERS 253
static int* feel_at;
static signed char* feel_x;
static signed char* feel_y;
static unsigned short* feel_weight;  /* by nearness; 0 .. 4096 */
static unsigned short* feel_far;     /* distance in 1/256 cells */
static int feelers;

int grip_init(void){
  feel_at = (int*)plat_shared_pages(FEELERS * 4);
  feel_x = (signed char*)plat_shared_pages(FEELERS);
  feel_y = (signed char*)plat_shared_pages(FEELERS);
  feel_weight = (unsigned short*)plat_shared_pages(FEELERS * 2);
  feel_far = (unsigned short*)plat_shared_pages(FEELERS * 2);
  if (!feel_at || !feel_x || !feel_y || !feel_weight || !feel_far) return -1;
  int most = GRIP_REACH * GRIP_REACH;
  for (int y = -GRIP_REACH; y <= GRIP_REACH; y++){
    for (int x = -GRIP_REACH; x <= GRIP_REACH; x++){
      int d = x * x + y * y;
      if (d >= most || feelers >= FEELERS) continue;
      feel_at[feelers] = y * WORLD_W + x;
      feel_x[feelers] = x;
      feel_y[feelers] = y;
      int w = (most - d) * 64 / most;
      feel_weight[feelers] = w * w;
      feel_far[feelers++] = num_root(d << 16);
    }
  }
  return 0;
}

int grip_firm(int x, int y){
  int cx = x >> 8;
  int cy = y >> 8;
  if ((unsigned)cx >= WORLD_W || (unsigned)cy >= (unsigned)world->height) return 1;
  return IS_FIRM(CELL_MAT(world_cells[(cy << WORLD_SHIFT) + cx]));
}

void grip_feel(struct Grip* g, int x, int y, int nx, int ny){
  int cx = x >> 8;
  int cy = y >> 8;
  int sx = 0;
  int sy = 0;
  int near = GRIP_NONE;
  int count = 0;
  if (cx < WORLD_RIM || cy < WORLD_RIM || cx >= WORLD_W - WORLD_RIM || cy >= world->height - WORLD_RIM){
    /* In the rim of the world: the way out is inwards. */
    g->near = 0;
    g->count = FEELERS;
    g->nx = cx < WORLD_RIM ? 256 : cx >= WORLD_W - WORLD_RIM ? -256 : 0;
    g->ny = g->nx ? 0 : cy < WORLD_RIM ? 256 : -256;
    return;
  }
  unsigned short* here = world_cells + (cy << WORLD_SHIFT) + cx;
  for (int i = 0; i < feelers; i++){
    int c = here[feel_at[i]];
    if (!c || !IS_FIRM(CELL_MAT(c))) continue;
    /* A grain on its way down is no hold. */
    if (CELL_MAT(c) < LOOSE_END && !here[feel_at[i] + WORLD_W]) continue;
    int w = feel_weight[i];
    int fx = feel_x[i];
    int fy = feel_y[i];
    int far = feel_far[i];
    count++;
    if (fx * nx + fy * ny > 128){
      w >>= 3;
      far += 512;
    }
    if (far < near) near = far;
    sx -= fx * w;
    sy -= fy * w;
  }
  if (count <= GRIP_CRUMB) near = GRIP_NONE;
  g->count = count;
  g->near = near;
  if (near < GRIP_NONE && near >= 256){
    /* Add the part of the place within its cell, for smooth movement: measured
     * along the direction found below, a cell's near side is half a cell away. */
    near -= 128;
  }
  while (sx > 32767 || sx < -32767 || sy > 32767 || sy < -32767){
    sx >>= 1;
    sy >>= 1;
  }
  int l = num_length(sx, sy);
  if (l < 8){
    g->nx = nx;
    g->ny = ny;
  } else {
    g->nx = sx * 256 / l;
    g->ny = sy * 256 / l;
  }
  if (near < GRIP_NONE && near >= 128) near += (((x & 255) - 128) * g->nx + ((y & 255) - 128) * g->ny) >> 8;
  g->near = near;
}

int grip_ray(int x, int y, int dx, int dy, int most){
  for (int i = 0; i <= most; i++){
    if (grip_firm(x, y)) return i << 8;
    x += dx;
    y += dy;
  }
  return -1;
}
