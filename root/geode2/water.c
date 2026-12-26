/* Water that runs (game.h).
 *
 * The world's own water stands: blocks of `water` that nobody has made flow. What runs
 * comes from a spring, or from standing water that has found a hole, and every cell of
 * it has an entry in a table with its strength: 8 where it falls or has come down, one
 * less with every block it goes sideways, until nothing is left. It goes sideways only
 * where it cannot fall.
 *
 * A cell that may have to change stands in a queue. When its turn comes its strength is
 * worked out from its neighbours; if that is not what it was, the block changes and the
 * neighbours get into the queue. Without a source strengths go down round after round,
 * and so what is cut off runs dry. */
#include "game.h"

#define FLOW_MAX 8192                /* entries of the table; a power of two */
#define FLOW_MASK 8191
#define FLOW_LIMIT 6000              /* cells that may run at the same time */
#define FULL 8
/* x | z << 8 | y << 16 | strength << 24; 0 free, GONE a place that was in use. */
static unsigned table[FLOW_MAX];
#define GONE 0xFFFFFFFF
#define PLACE 0x00FFFFFF
static int flowing;

#define TURN_MAX 4096
#define TURN_MASK 4095
static unsigned turns[TURN_MAX];
static int turn_in;
static int turn_out;
#define PACE 5                       /* ticks between two rounds */

static unsigned place_of(int x, int y, int z){ return (unsigned)(x | z << 8 | y << 16); }
static unsigned hash_of(unsigned place){ return (place * 2654435761u) >> 19; }

/* The entry of a place, or -1. */
static int find(unsigned place){
  unsigned h = hash_of(place);
  for (int i = 0; i < FLOW_MAX; ++i){
    unsigned e = table[h];
    if (e == 0) return -1;
    if (e != GONE && (e & PLACE) == place) return (int)h;
    h = (h + 1) & FLOW_MASK;
  }
  return -1;
}

/* Mark slot at in the open-addressed flow table as a tombstone and decrement the active flowing-cell count. */
static void forget(int at){
  table[at] = GONE;
  flowing -= 1;
}

/* Insert or update a flowing cell's strength in the flow hash table, skipping new entries once FLOW_LIMIT is reached. */
static void put(unsigned place, int strength){
  int at = find(place);
  if (at >= 0){
    table[at] = place | (unsigned)strength << 24;
    return;
  }
  if (flowing >= FLOW_LIMIT) return;
  unsigned h = hash_of(place);
  while (table[h] != 0 && table[h] != GONE) h = (h + 1) & FLOW_MASK;
  table[h] = place | (unsigned)strength << 24;
  flowing += 1;
}

/* Enqueue an in-bounds block coordinate for strength recalculation on a later water tick, dropping if the ring buffer is full. */
static void turn_for(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return;
  if (((turn_in + 1) & TURN_MASK) == turn_out) return;
  turns[turn_in] = place_of(x, y, z);
  turn_in = (turn_in + 1) & TURN_MASK;
}

int water_runs(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return 0;
  int at = find(place_of(x, y, z));
  return at < 0 ? 0 : (int)(table[at] >> 24);
}

/* Can water be in a block of this kind? */
static int lets_in(int type){ return type == BLOCK_AIR || type == BLOCK_FERN || type == BLOCK_WATER || type == BLOCK_FALL || type == BLOCK_KELP; }

/* What stands under a cell: 0 nothing that holds, water falls through; 1 something. */
static int held(int x, int y, int z){
  if (y == 0) return 0;
  int type = world_get(x, y - 1, z);
  if (!lets_in(type)) return 1;
  return type == BLOCK_WATER;
}

/* The strength that water has in a cell from what is around it. */
static int strength_at(int x, int y, int z){
  int best = 0;
  int above = world_get(x, y + 1, z);
  if (above == BLOCK_SPRING || above == BLOCK_WATER || above == BLOCK_FALL) return FULL;
  for (int d = 0; d < 4; ++d){
    int nx = x + dir_x[d];
    int nz = z + dir_z[d];
    int type = world_get(nx, y, nz);
    if (type == BLOCK_SPRING){
      best = fx_max(best, FULL - 1);
      continue;
    }
    if (type != BLOCK_WATER && type != BLOCK_FALL) continue;
    int runs = water_runs(nx, y, nz);
    /* The sea flows into every hole; running water only from where it stands on
     * something, and not from a cell that itself stands on water. */
    if (runs == 0) best = fx_max(best, FULL - 1);
    else if (held(nx, y, nz) && world_get(nx, y - 1, nz) != BLOCK_WATER) best = fx_max(best, runs - 1);
  }
  return best;
}

/* Bring one cell up to date. */
static void cell_turn(unsigned place){
  int x = (int)(place & 255);
  int z = (int)(place >> 8) & 255;
  int y = (int)(place >> 16) & 255;
  int type = world_get(x, y, z);
  int at = find(place);
  if (!lets_in(type)){
    if (at >= 0) forget(at);
    return;
  }
  /* Water that stands stays. */
  if (type == BLOCK_WATER && at < 0) return;
  int was = at < 0 ? 0 : (int)(table[at] >> 24);
  int now = strength_at(x, y, z);
  int look = now == 0 ? BLOCK_AIR : held(x, y, z) ? BLOCK_WATER : BLOCK_FALL;
  if (now == was && (now == 0 || look == type)) return;
  if (now == 0){
    if (at >= 0) forget(at);
  } else {
    put(place, now);
    if (find(place) < 0) return;
  }
  set_passing(x, y, z, look);
  turn_for(x, y - 1, z);
  turn_for(x, y + 1, z);
  for (int d = 0; d < 4; ++d) turn_for(x + dir_x[d], y, z + dir_z[d]);
  if (now) world_water(x, y, z);
}

void water_changed(int x, int y, int z){
  turn_for(x, y, z);
  for (int d = 0; d < 6; ++d) turn_for(x + dir_x[d], y + dir_y[d], z + dir_z[d]);
}

void water_clear(void){
  for (int i = 0; i < FLOW_MAX; ++i) table[i] = 0;
  flowing = 0;
  turn_in = 0;
  turn_out = 0;
}

void water_tick(void){
  if (g_ticks % PACE) return;
  int n = (turn_in - turn_out) & TURN_MASK;
  if (n > 300) n = 300;
  for (; n > 0; --n){
    unsigned place = turns[turn_out];
    turn_out = (turn_out + 1) & TURN_MASK;
    cell_turn(place);
  }
}

void water_settle(void){
  int ticks = g_ticks;
  for (int i = 0; i < 400 && turn_in != turn_out; ++i){
    g_ticks = i * PACE;
    water_tick();
  }
  g_ticks = ticks;
}
