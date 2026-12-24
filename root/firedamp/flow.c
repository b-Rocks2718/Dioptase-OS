/* The way to the hero; see flow.h. A flood from the hero's square outwards. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "flow.h"

#define FIELD_W 64
#define FIELD_SHIFT 6
#define FIELD_H 48
#define FIELD_ALL 3072
#define EVERY 10                     /* ticks between two floods */

static short* steps;                 /* FIELD_ALL: from every square to the hero */
static short* queue;                 /* the squares from which the flood still has to go on */
static int corner_x;                 /* of the field, in squares */
static int corner_y;
static int wait;

/* Memory for the field that hunters follow. Shared pages, because the picture's
 * processes do not need it but the pages are laid out before the fork. 0, or -1 if
 * there is none. */
int flow_init(void){
  steps = (short*)plat_shared_pages(FIELD_ALL * 2);
  queue = (short*)plat_shared_pages(FIELD_ALL * 2);
  return steps && queue ? 0 : -1;
}

/* Can something fly through a square? Its four blocks have at most a quarter of
 * solid cells. Ice that lets light in counts for less in its blocks than there is
 * of it (tools/pack.py, clear), so for ice it is the square's middle that says. */
static int open(int sx, int sy){
  unsigned* b = world_blocks + (sy << (BLOCKS_SHIFT + 1)) + (sx << 1);
  if (BLOCK_SOLIDITY(b[0]) + BLOCK_SOLIDITY(b[1]) + BLOCK_SOLIDITY(b[BLOCKS_W]) + BLOCK_SOLIDITY(b[BLOCKS_W + 1]) > 16) return 0;
  return CELL_MAT(world_cells[((sy << 3 | 4) << WORLD_SHIFT) + (sx << 3 | 4)]) != ICE;
}

/* Ask every tick: it works it out anew every few of them. */
void flow_tick(int x, int y){
  if (wait > 0){
    wait--;
    return;
  }
  wait = EVERY;
  int hx = x >> 11;
  int hy = y >> 11;
  corner_x = num_clamp(hx - FIELD_W / 2, 0, WORLD_W / 8 - FIELD_W);
  corner_y = num_clamp(hy - FIELD_H / 2, 0, (world->height >> 3) - FIELD_H);
  for (int i = 0; i < FIELD_ALL; i++) steps[i] = -1;
  int in = 0;
  int out = 0;
  int at = ((hy - corner_y) << FIELD_SHIFT) + hx - corner_x;
  if (at < 0 || at >= FIELD_ALL) return;
  steps[at] = 0;
  queue[in++] = at;
  while (out < in){
    at = queue[out++];
    int n = steps[at] + 1;
    int fx = at & (FIELD_W - 1);
    int fy = at >> FIELD_SHIFT;
    for (int k = 0; k < 4; k++){
      int nx = fx + (k == 0) - (k == 1);
      int ny = fy + (k == 2) - (k == 3);
      if ((unsigned)nx >= FIELD_W || (unsigned)ny >= FIELD_H) continue;
      int to = (ny << FIELD_SHIFT) + nx;
      if (steps[to] != -1) continue;
      if (!open(corner_x + nx, corner_y + ny)){
        steps[to] = FLOW_FAR;
        continue;
      }
      steps[to] = n;
      queue[in++] = to;
    }
  }
}

int flow_steps(int x, int y){
  int fx = (x >> 11) - corner_x;
  int fy = (y >> 11) - corner_y;
  if ((unsigned)fx >= FIELD_W || (unsigned)fy >= FIELD_H) return FLOW_FAR;
  int n = steps[(fy << FIELD_SHIFT) + fx];
  return n < 0 ? FLOW_FAR : n;
}

int flow_way(int x, int y, int* dx, int* dy){
  int here = flow_steps(x, y);
  int sx = 0;
  int sy = 0;
  *dx = 0;
  *dy = 0;
  if (here == 0) return 0;
  /* All neighbours that are closer pull. */
  for (int j = -1; j <= 1; j++){
    for (int i = -1; i <= 1; i++){
      int n = flow_steps(x + (i << 11), y + (j << 11));
      if (n >= here && here != FLOW_FAR) continue;
      if (n == FLOW_FAR) continue;
      /* Not around a corner. */
      if (i && j && (flow_steps(x + (i << 11), y) == FLOW_FAR || flow_steps(x, y + (j << 11)) == FLOW_FAR)) continue;
      sx += i;
      sy += j;
    }
  }
  if (!sx && !sy) return 0;
  int l = num_length(sx * 64, sy * 64);
  *dx = sx * 64 * 256 / l;
  *dy = sy * 64 * 256 / l;
  return 1;
}
