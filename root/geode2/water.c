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
#include "sand.h"
#include "plat.h"

#define FLOW_MAX 32768               /* entries of the table; a power of two */
#define FLOW_MASK 32767
#define FLOW_LIMIT 24000             /* cells that may run at the same time, */
#define STORY_FLOW 6000              /* and in the story */
#define FULL 8
/* x | z << 8 | y << 16 | strength << 24; 0 free, GONE a place that was in use. */
static unsigned* table;
#define GONE 0xFFFFFFFF
#define PLACE 0x00FFFFFF
static int flowing;

#define TURN_MAX 32768
#define TURN_MASK 32767
#define STORY_TURNS 4095             /* in the story what is more is forgotten, and a cell may stand there twice */
static unsigned* turns;
static unsigned* moved;              /* for water_shift */
/* In the sandbox: which cells stand in the queue, a bit for each, by the column's number. */
static unsigned* in_turn;
#define IN_TURN_WORDS 262144
static int turn_in;
static int turn_out;
#define PACE 5                       /* ticks between two rounds */

static unsigned place_of(int x, int y, int z){ return (unsigned)(x | z << 8 | y << 16); }
static unsigned hash_of(unsigned place){ return (place * 2654435761u) >> 17; }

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
  if (flowing >= (sand_on ? FLOW_LIMIT : STORY_FLOW)) return;
  unsigned h = hash_of(place);
  while (table[h] != 0 && table[h] != GONE) h = (h + 1) & FLOW_MASK;
  table[h] = place | (unsigned)strength << 24;
  flowing += 1;
}

/* Enqueue an in-bounds block coordinate for strength recalculation on a later water tick, dropping if the ring buffer is full. */
static void turn_for(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return;
  if (guard_tide && guard_waters(x, y, z)) return;
  if (sand_on){
    int at = (CELL(x, z) << COLUMN_SHIFT) + y;
    if (in_turn[at >> 5] >> (at & 31) & 1) return;
    in_turn[at >> 5] |= 1u << (at & 31);
  } else if (((turn_in - turn_out) & TURN_MASK) == STORY_TURNS) return;
  turns[turn_in] = place_of(x, y, z);
  turn_in = (turn_in + 1) & TURN_MASK;
}

int water_runs(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return 0;
  int at = find(place_of(x, y, z));
  return at < 0 ? 0 : (int)(table[at] >> 24);
}

int water_put(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return 0;
  int at = find(place_of(x, y, z));
  if (at >= 0) forget(at);
  return at >= 0;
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

/* Whether water goes on sideways depends on what it stands on: so the cells beside the one
 * above are asked, too. (Not in the story, whose waters have long found their way.) */
static void over_beside(int x, int y, int z){
  if (sand_on) for (int d = 0; d < 4; ++d) turn_for(x + dir_x[d], y + 1, z + dir_z[d]);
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
  over_beside(x, y, z);
  if (now) world_water(x, y, z);
}

void water_changed(int x, int y, int z){
  turn_for(x, y, z);
  for (int d = 0; d < 6; ++d) turn_for(x + dir_x[d], y + dir_y[d], z + dir_z[d]);
  over_beside(x, y, z);
}

void water_clear(void){
  if (!table){
    table = (unsigned*)plat_alloc(FLOW_MAX * 4);
    turns = (unsigned*)plat_alloc(TURN_MAX * 4);
    moved = (unsigned*)plat_alloc(TURN_MAX * 4);
    in_turn = (unsigned*)plat_alloc(IN_TURN_WORDS * 4);
  }
  for (int i = 0; i < FLOW_MAX; ++i) table[i] = 0;
  flowing = 0;
  turn_in = 0;
  turn_out = 0;
  if (sand_on) fill_words(in_turn, 0, IN_TURN_WORDS);
}

/* The next cell out of the queue. */
static unsigned turn_next(void){
  unsigned place = turns[turn_out];
  turn_out = (turn_out + 1) & TURN_MASK;
  if (sand_on){
    int at = (CELL(place & 255, place >> 8 & 255) << COLUMN_SHIFT) + (int)(place >> 16);
    in_turn[at >> 5] &= ~(1u << (at & 31));
  }
  return place;
}

void water_tick(void){
  if (g_ticks % PACE) return;
  int n = (turn_in - turn_out) & TURN_MASK;
  if (n > 300) n = 300;
  for (; n > 0; --n){
    cell_turn(turn_next());
  }
}

/* ---- tiles of the endless world ---- */

/* Has a column anything in it that one sees through? If it has none, there is no water. */
static int may_be_wet(int x, int z){
  return x >= 0 && z >= 0 && x < WORLD_W && z < WORLD_W && (g_runs[CELL(x, z) * RUN_BYTES + RUNS_CLEAR + 1] || g_runs[CELL(x, z) * RUN_BYTES] == RUNS_MORE);
}

/* Is there water at a place, or does it come from there? */
static int is_wet(int x, int y, int z){
  int type = world_get(x, y, z);
  return type == BLOCK_WATER || type == BLOCK_FALL || type == BLOCK_SPRING;
}

/* A block that somebody has once changed: whatever water did then it does again. */
static void run_again(int x, int y, int z){
  int wet = is_wet(x, y, z);
  for (int d = 0; d < 6 && !wet; ++d) wet = is_wet(x + dir_x[d], y + dir_y[d], z + dir_z[d]);
  for (int d = 0; d < 4 && !wet; ++d) wet = is_wet(x + dir_x[d], y + 1, z + dir_z[d]);
  if (wet) water_changed(x, y, z);
}

void water_again(int x0, int z0, int x1, int z1){
  if (!flowing) return;
  for (int i = 0; i < FLOW_MAX; ++i){
    if (table[i] == 0 || table[i] == GONE) continue;
    int x = (int)(table[i] & 255);
    int z = (int)(table[i] >> 8) & 255;
    if (x >= x0 && z >= z0 && x <= x1 && z <= z1) water_changed(x, (int)(table[i] >> 16) & 255, z);
  }
}

/* What somebody has changed in a tile, in the columns [x0, x1] x [z0, z1] of the window. */
static void changes_again(int tile_x, int tile_z, int x0, int z0, int x1, int z1){
  int count;
  unsigned* list = keep_tile(TILE_OF(win_x + tile_x), TILE_OF(win_z + tile_z), &count);
  for (int i = 0; i < count; ++i){
    unsigned e = list[i];
    int x = tile_x + KEPT_CX(e);
    int z = tile_z + KEPT_CZ(e);
    if (x < x0 || z < z0 || x > x1 || z > z1) continue;
    if (!may_be_wet(x, z) && !may_be_wet(x + 1, z) && !may_be_wet(x - 1, z) && !may_be_wet(x, z + 1) && !may_be_wet(x, z - 1)) continue;
    int end = KEPT_Y(e) + KEPT_COUNT(e);
    for (int y = KEPT_Y(e); y < end; ++y) run_again(x, y, z);
  }
}

void water_tile_in(int x0, int z0){
  int x1 = x0 + TILE_CELLS;
  int z1 = z0 + TILE_CELLS;
  changes_again(x0, z0, x0, z0, x1 - 1, z1 - 1);
  /* Beside it nobody could know what is here. */
  if (x0 > 0) changes_again(x0 - TILE_CELLS, z0, x0 - 1, z0, x0 - 1, z1 - 1);
  if (z0 > 0) changes_again(x0, z0 - TILE_CELLS, x0, z0 - 1, x1 - 1, z0 - 1);
  if (x1 < WORLD_W) changes_again(x1, z0, x1, z0, x1, z1 - 1);
  if (z1 < WORLD_W) changes_again(x0, z1, x0, z1, x1 - 1, z1);
  water_again(x0 - 1, z0 - 1, x1, z1);
}

void water_tile_out(int x0, int z0){
  if (!flowing) return;
  for (int i = 0; i < FLOW_MAX; ++i){
    if (table[i] == 0 || table[i] == GONE) continue;
    int x = (int)(table[i] & 255);
    int z = (int)(table[i] >> 8) & 255;
    if (x >= x0 && z >= z0 && x < x0 + TILE_CELLS && z < z0 + TILE_CELLS) forget(i);
  }
}

void water_shift(int dx, int dz){
  int count = 0;
  for (int i = 0; i < FLOW_MAX && flowing; ++i){
    if (table[i] != 0 && table[i] != GONE) moved[count++] = table[i];
    table[i] = 0;
  }
  flowing = 0;
  for (int i = 0; i < count; ++i){
    int x = (int)(moved[i] & 255) - dx;
    int z = ((int)(moved[i] >> 8) & 255) - dz;
    if (x >= 0 && z >= 0 && x < WORLD_W && z < WORLD_W) put(place_of(x, (int)(moved[i] >> 16) & 255, z), (int)(moved[i] >> 24));
  }
  int in = turn_in;
  int out = turn_out;
  turn_in = 0;
  turn_out = 0;
  count = 0;
  for (; out != in; out = (out + 1) & TURN_MASK) moved[count++] = turns[out];
  if (count) fill_words(in_turn, 0, IN_TURN_WORDS);
  for (int i = 0; i < count; ++i) turn_for((int)(moved[i] & 255) - dx, (int)(moved[i] >> 16) & 255, ((int)(moved[i] >> 8) & 255) - dz);
}

int water_count(void){ return flowing; }
int water_rests(void){ return turn_in == turn_out; }

void water_settle(void){
  int ticks = g_ticks;
  for (int i = 0; i < 400 && turn_in != turn_out; ++i){
    g_ticks = i * PACE;
    water_tick();
  }
  g_ticks = ticks;
}
