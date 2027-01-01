/* The window on the endless world (win.h).
 *
 * The tiles lie in a ring (geo.h), so the window moves without anything being copied: the
 * slots of the tiles that have been left behind belong to those that come in ahead. What
 * keeps a place between two ticks is told to move along.
 *
 * A tile that comes goes through the steps below. Two are on their way at a time, so that
 * the land of the next is made while light flows into the first. The workers do the pieces
 * between pictures; whoever finishes the last piece of a step opens the next. Until a tile's
 * rim is opened nothing gets in or out of it, neither light nor rays nor feet; when it is
 * finished the main process takes over: its borders lead to its neighbours, and what lives
 * in it is found.
 *
 * Blocks and light are touched by one party at a time: `gate` says by whom. Light is worked
 * out by one process alone; corners and faces by several, but not while light flows; the
 * main process has all of it from its first change in a tick until win_tick. Land may be
 * made at any time, for nobody looks at a tile that is not open. */
#include "game.h"
#include "sand.h"
#include "s_build.h"
#include "crew.h"
#include "plat.h"
#include "glow.h"
#include "body.h"

/* The words that several processes write; bcc's builtins take no order, gcc's want one. */
#ifdef GEO_HOST
#define SWAP(p, v) __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST)
#define PUT(p, v) __atomic_store_n(p, v, __ATOMIC_SEQ_CST)
#define GET(p) __atomic_load_n(p, __ATOMIC_SEQ_CST)
#define ADD(p, v) __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST)
#else
#define SWAP(p, v) __atomic_exchange_n(p, v)
#define PUT(p, v) __atomic_store_n(p, v)
#define GET(p) __atomic_load_n(p)
#define ADD(p, v) __atomic_fetch_add(p, v)
#endif

int win_realm;
int win_took[WIN_PARTS];
int win_pieces = 100000;

/* The player is kept this far from the window's sides: so there are at least 102 blocks to
 * see, and whoever turns round has seven blocks before the window follows. */
#define KEEP_LOW 102
#define KEEP_HIGH 138

/* The steps of a tile, and how many pieces each has. */
#define STEP_LAND 0                  /* ground, rock, water, caves */
#define STEP_GROW 1                  /* what stands on it, one piece after the other */
#define STEP_KEPT 2                  /* what somebody has changed */
#define STEP_COLUMNS 3               /* march words, runs, straight sun */
#define STEP_OPEN 4                  /* its rim: from here on light goes in and out */
#define STEP_FLOW 5                  /* the sun creeps on, */
#define STEP_SEAMS 6                 /* also over the seams */
#define STEP_LAMPS 7                 /* what shines here or into here */
#define STEP_WAIT 8                  /* until all of that has shone (glow_work) */
#define STEP_CORNERS 9
#define STEP_FACES 10
#define STEP_DONE 11
static int pieces_of[TILE_STEPS] = {TERRA_PARTS, TERRA_GROWS, 1, 6, 1, 3, 1, 1, 0, 6, 6, 0};

/* Who has the gate. */
#define GATE_FREE 0
#define GATE_LIGHT 1
#define GATE_FINISH 2                /* several */
#define GATE_FACES 3                 /* several */
#define GATE_MAIN 4

/* A tile on its way. */
struct Job {
  int on;
  int slot;
  int tx;
  int tz;
  int step;
  int next;                          /* pieces of the step that have been taken, */
  int done;                          /* and are done */
  int number;                        /* of glow_tile_lamps */
  int changes;                       /* words of what has been changed there */
};
#define JOBS 2
#define CHANGES_MAX 115200           /* every block of a tile another one than that below it: there cannot be more runs */

struct WinShared {
  int on;                            /* the sandbox has the world */
  int realm;
  unsigned seed;
  int x;
  int z;
  int lock;                          /* for all that follows */
  int stop;                          /* the window is about to move: begin nothing */
  int wanted;                        /* the main process waits for the gate */
  int gate;
  int inside;                        /* pieces that are being done behind the gate, */
  int running;                       /* and all pieces */
  int light_last;                    /* the last piece behind the gate was one of glow_work */
  struct Job job[JOBS];
  int first;                         /* the job that began earlier */
  int spent[TILE_STEPS];
  int tiles;
};
static struct WinShared* shared;
static unsigned* changes;            /* [JOBS * CHANGES_MAX]: keep.c's lists for the jobs */
static int begun = -1;               /* the land this process has been told of */
static unsigned begun_seed;
static int worst_shift;              /* the longest time, in jiffies, that a move of the window has taken, */
static int worst_in;                 /* and taking over a tile */
static int holding;                  /* 1: this process, the main one, has the gate */
static unsigned char swayed[64];     /* by slot: what win_passing says */

int win_init(void){
  shared = (struct WinShared*)plat_shared_alloc(sizeof(struct WinShared));
  changes = (unsigned*)plat_shared_pages(JOBS * CHANGES_MAX * 4);
  return shared && changes ? 0 : -1;
}

/* Only a few instructions are ever done between these two. */
static void lock(void){ while (SWAP(&shared->lock, 1)); }
static void unlock(void){ PUT(&shared->lock, 0); }

void win_at(int X, int Z){ if (win_x != X || win_z != Z) world_place(X, Z); }

void win_follow(void){
  win_at(shared->x, shared->z);
  glow_on = shared->on;
}

/* And which land it is. */
static void follow(void){
  win_follow();
  win_realm = shared->realm;
  if (begun == shared->realm && begun_seed == shared->seed) return;
  begun = shared->realm;
  begun_seed = shared->seed;
  terra_begin(begun, begun_seed);
}

unsigned char* win_column(int tx, int tz, int cx, int cz){ return g_vox + (TILE_CELL(TILE_SLOT(tx, tz), cx, cz) << COLUMN_SHIFT); }

int win_ready(int x, int z){ return x >= 0 && z >= 0 && x < WORLD_W && z < WORLD_W && g_there[CELL(x, z) >> SLOT_SHIFT] == TILE_THERE; }

int win_waiting(void){
  int n = 0;
  for (int i = 0; i < WORLD_TILES * WORLD_TILES; ++i) n += g_there[i] != TILE_THERE;
  return n;
}

int win_spent(int step){ return shared->spent[step]; }
int win_tiles(void){ return shared->tiles; }

/* Write a number and a space after what is there; returns where the next one goes. */
static int write_number(char* text, int at, int n){
  int size = 1;
  while (size * 10 <= n) size *= 10;
  for (; size; size /= 10) text[at++] = (char)('0' + n / size % 10);
  text[at++] = ' ';
  text[at] = 0;
  return at;
}

char* win_news(int line){
  static char text[3][120];
  int at = 0;
  if (line == 2){
    for (int i = 0; i < 6; ++i) at = write_number(text[2], at, crew_late()[i]);
    at = write_number(text[2], at, worst_shift);
    at = write_number(text[2], at, worst_in);
    return text[2];
  }
  if (line == 0) for (int i = 0; i < WIN_PARTS; ++i) at = write_number(text[0], at, fx_max(win_took[i], 0));
  else {
    at = write_number(text[1], at, shared->tiles);
    at = write_number(text[1], at, win_waiting());
    for (int i = 0; i < STEP_DONE; ++i) at = write_number(text[1], at, shared->spent[i] * 10 / fx_max(shared->tiles, 1));
  }
  return text[line];
}

/* ---- pieces ---- */

/* Rows of a tile whose blocks are all there: what the rays and the light need of them. */
static void columns(int slot, int from, int to){
  int day = fx_min(255 * g_lighting->awake[0] >> 8, 255);
  world_tile_rows(slot, from, to);
  glow_tile_sun(slot, from, to);
  for (int cz = from; cz < to; ++cz) for (int cx = 0; cx < TILE_CELLS; ++cx) g_day[TILE_CELL(slot, cx, cz)] = (unsigned char)day;
}

/* Put runs of changed blocks into a tile (keep.h, KEPT_*). */
static void put_changes(int slot, unsigned* list, int count){
  for (int i = 0; i < count; ++i){
    unsigned e = list[i];
    unsigned char* col = g_vox + (TILE_CELL(slot, KEPT_CX(e), KEPT_CZ(e)) << COLUMN_SHIFT);
    int end = KEPT_Y(e) + KEPT_COUNT(e);
    for (int y = KEPT_Y(e); y < end; ++y) col[y] = (unsigned char)KEPT_TYPE(e);
  }
}

static void job_piece(struct Job* j, int which, int step, int piece){
  int since = plat_clock();
  follow();
  if (step == STEP_LAND) terra_part(j->tx, j->tz, piece);
  else if (step == STEP_GROW) terra_grow_piece(j->tx, j->tz, piece);
  else if (step == STEP_KEPT) put_changes(j->slot, changes + which * CHANGES_MAX, j->changes);
  else if (step == STEP_COLUMNS) columns(j->slot, piece * TILE_FOUND_ROWS, (piece + 1) * TILE_FOUND_ROWS);
  else if (step == STEP_OPEN) glow_tile_open(j->slot);
  else if (step == STEP_FLOW) glow_tile_flow(j->slot, piece);
  else if (step == STEP_SEAMS) glow_tile_seams(j->slot);
  else if (step == STEP_LAMPS) j->number = glow_tile_lamps(j->slot);
  else glow_tile_finish(j->slot, piece, step == STEP_FACES);
  ADD(&shared->spent[step], plat_clock() - since);
}

/* What the gate has to say to a piece of a step. */
static int gate_of(int step){ return step < STEP_OPEN ? GATE_FREE : step < STEP_WAIT ? GATE_LIGHT : GATE_FINISH; }

/* May somebody go in? Called with the lock. */
static int goes_in(int gate){
  if (gate == GATE_FREE) return 1;
  if (shared->wanted) return 0;
  if (shared->gate == GATE_FREE) return 1;
  return shared->gate == gate && gate != GATE_LIGHT;
}

static void go_in(int gate){
  shared->running += 1;
  if (gate == GATE_FREE) return;
  shared->gate = gate;
  shared->inside += 1;
}

static void go_out(int gate){
  shared->running -= 1;
  if (gate == GATE_FREE) return;
  shared->inside -= 1;
  if (shared->inside == 0) shared->gate = GATE_FREE;
}

/* A step may be over, or have nothing to do: the next one. Called with the lock. */
static void step_on(struct Job* j){
  while (j->step < STEP_DONE && j->done == pieces_of[j->step]){
    if (j->step == STEP_WAIT){
      if (!glow_past(j->number)) return;
      g_there[j->slot] = TILE_LIT;
    }
    j->step += 1;
    j->next = 0;
    j->done = 0;
  }
}

int win_work(void){
  if (!shared->on || shared->stop) return 0;
  /* Most often there is nothing, and then nobody has to wait for anybody to find that out. */
  if (!shared->job[0].on && !shared->job[1].on && !glow_waiting()) return 0;
  lock();
  if (shared->stop){
    unlock();
    return 0;
  }
  /* A piece of light, unless a tile has waited for the last one; but what has been begun is
   * brought to its end. */
  int waits = glow_waiting();
  int tile_first = shared->light_last && !glow_begun();
  for (int round = 0; round < 2; ++round){
    if (waits && (round || !tile_first) && goes_in(GATE_LIGHT)){
      go_in(GATE_LIGHT);
      shared->light_last = 1;
      unlock();
      win_follow();
      int since = plat_clock();
      glow_work();
      ADD(&shared->spent[STEP_WAIT], plat_clock() - since);
      lock();
      go_out(GATE_LIGHT);
      unlock();
      return 1;
    }
    for (int k = 0; k < JOBS; ++k){
      int which = (shared->first + k) % JOBS;
      struct Job* j = &shared->job[which];
      if (!j->on) continue;
      step_on(j);
      int step = j->step;
      if (step == STEP_DONE || j->next >= pieces_of[step] || (step == STEP_GROW && j->next != j->done)) continue;
      int gate = gate_of(step);
      /* Light that is being worked out aside does not see what a tile adds meanwhile. */
      if (!goes_in(gate) || (gate == GATE_LIGHT && glow_begun())) continue;
      int piece = j->next;
      j->next += 1;
      go_in(gate);
      if (gate == GATE_LIGHT) shared->light_last = 0;
      unlock();
      job_piece(j, which, step, piece);
      lock();
      go_out(gate);
      j->done += 1;
      step_on(j);
      unlock();
      return 1;
    }
    if (!tile_first) break;
  }
  unlock();
  return 0;
}

/* Blocks from the player to the nearest tile that is missing; beyond FADED the fog hides
 * whether there is one. */
#define FADED 95
#define CLOSE 80
#define VERY_CLOSE 60
int win_hurry(void){
  int least = 1000;
  int x = pl.x >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (!shared->on) return 0;
  for (int n = 0; n < WORLD_TILES * WORLD_TILES; ++n){
    int x0 = n % WORLD_TILES * TILE_CELLS;
    int z0 = n / WORLD_TILES * TILE_CELLS;
    if (g_there[CELL(x0, z0) >> SLOT_SHIFT] == TILE_THERE) continue;
    int dx = x < x0 ? x0 - x : x >= x0 + TILE_CELLS ? x - x0 - TILE_CELLS + 1 : 0;
    int dz = z < z0 ? z0 - z : z >= z0 + TILE_CELLS ? z - z0 - TILE_CELLS + 1 : 0;
    least = fx_min(least, fx_near_hypot(dx, dz));
  }
  return least > FADED ? 0 : least > CLOSE ? 1 : least > VERY_CLOSE ? 2 : 3;
}

int win_faces_begin(int wait){
  if (!shared->on) return 1;
  for (;;){
    lock();
    if (goes_in(GATE_FACES) || (wait && holding)){
      if (!holding) go_in(GATE_FACES);
      unlock();
      return 1;
    }
    unlock();
    if (!wait) return 0;
  }
}

void win_faces_end(void){
  if (!shared->on || holding) return;
  lock();
  go_out(GATE_FACES);
  unlock();
}

/* ---- the main process ---- */

void win_hold(void){
  if (holding || !shared->on) return;
  shared->wanted = 1;
  for (;;){
    lock();
    if (shared->gate == GATE_FREE) break;
    unlock();
  }
  shared->gate = GATE_MAIN;
  shared->wanted = 0;
  unlock();
  holding = 1;
}

static void release(void){
  if (!holding) return;
  holding = 0;
  PUT(&shared->gate, GATE_FREE);
}

/* Nobody does anything for tiles or light until `go_on`. */
static void halt(void){
  if (!shared->on) return;
  win_hold();
  PUT(&shared->stop, 1);
  for (;;){
    lock();
    int left = shared->running;
    unlock();
    if (left == 0) return;
  }
}

static void go_on(void){ PUT(&shared->stop, 0); }

/* The effect on light of a block: whether two blocks differ in it. */
static int light_differs(int a, int b){
  return ((g_blocks[a].flags ^ g_blocks[b].flags) & (BF_OPAQUE | BF_SKY)) || g_blocks[a].light != g_blocks[b].light || (a == BLOCK_WATER) != (b == BLOCK_WATER);
}

#define SWAY_NEAR 16                 /* columns from a tile's side: farther in, the sun does not get out */
void win_passing(int x, int z, int before, int type){
  int cx = x % TILE_CELLS;
  int cz = z % TILE_CELLS;
  if (!light_differs(before, type)) return;
  /* In the middle of a tile only what has to do with lamps is felt outside. */
  int near = fx_min(fx_min(cx, TILE_CELLS - 1 - cx), fx_min(cz, TILE_CELLS - 1 - cz)) < SWAY_NEAR;
  if (near || g_blocks[before].light || g_blocks[type].light) swayed[CELL(x, z) >> SLOT_SHIFT] = 1;
}

/* Everything that lives in a tile that has just come up. */
static void tile_in(int slot, int x0, int z0){
  swayed[slot] = 0;
  sim_tile_in(slot, x0, z0);
  body_tile_in(slot, x0, z0);
  fix_tile_in(x0, z0);
}

/* And what has to be put away with one that goes. */
static void tile_out(int slot, int x0, int z0){
  sim_tile_out(x0, z0);
  fix_tile_out(x0, z0);
  mob_tile_out(x0, z0);
  /* Its light: the tiles around have some of it, which stays, for it will be the same when
   * it comes back; or if not, it is taken away. */
  if (swayed[slot]) glow_tile_swayed(TILE_OF(win_x + x0), TILE_OF(win_z + z0));
  swayed[slot] = 0;
}

/* The window moves by so many tiles. */
static void shift(int sx, int sz){
  int dx = sx * TILE_CELLS;
  int dz = sz * TILE_CELLS;
  /* The picture that is being drawn goes on: it keeps the place that it was begun with
   * (win_at), and the tiles that go lie beyond what is seen in it. */
  body_before_shift(dx, dz);
  halt();
  int tx = TILE_OF(win_x);
  int tz = TILE_OF(win_z);
  for (int j = 0; j < WORLD_TILES; ++j){
    for (int i = 0; i < WORLD_TILES; ++i){
      if (i >= sx && j >= sz && i < WORLD_TILES + sx && j < WORLD_TILES + sz) continue;
      int slot = TILE_SLOT(tx + i, tz + j);
      if (g_there[slot] == TILE_THERE) tile_out(slot, i * TILE_CELLS, j * TILE_CELLS);
      for (int k = 0; k < JOBS; ++k) if (shared->job[k].slot == slot) shared->job[k].on = 0;
      g_there[slot] = TILE_GONE;
      glow_tile_shut(slot);
    }
  }
  shared->x = win_x + dx;
  shared->z = win_z + dz;
  win_follow();
  world_borders();
  player_shift(dx, dz);
  things_shift(dx, dz);
  life_shift(dx, dz);
  sparks_shift(dx, dz);
  rings_shift(dx, dz);
  sim_shift(dx, dz);
  body_shift(dx, dz);
  fix_shift(dx, dz);
  loot_shift(dx, dz);
  power_shift(dx, dz);
  build_shift(dx, dz);
  fight_shift(dx, dz);
  mob_shift(dx, dz);
  guard_shift(dx, dz);
  go_on();
}

/* The tile that is wanted most: near the player, and before their eyes sooner than behind
 * them. Its place in the window, 0 .. 63, or -1. */
static int most_wanted(void){
  int best = -1;
  int least = 0;
  for (int n = 0; n < WORLD_TILES * WORLD_TILES; ++n){
    int x0 = n % WORLD_TILES * TILE_CELLS;
    int z0 = n / WORLD_TILES * TILE_CELLS;
    if (g_there[CELL(x0, z0) >> SLOT_SHIFT] != TILE_GONE) continue;
    int dx = x0 + TILE_CELLS / 2 - (pl.x >> FIX_SHIFT);
    int dz = z0 + TILE_CELLS / 2 - (pl.z >> FIX_SHIFT);
    int far = fx_hypot(dx << 8, dz << 8) >> 8;
    int ahead = dx * (look_x >> 8) + dz * (look_z >> 8) >> 8;
    int cost = far * 2 - ahead;
    if (best < 0 || cost < least){
      best = n;
      least = cost;
    }
  }
  return best;
}

/* Begin to make a tile. */
static void begin(struct Job* j, int which, int n){
  int slot = CELL(n % WORLD_TILES * TILE_CELLS, n / WORLD_TILES * TILE_CELLS) >> SLOT_SHIFT;
  int count;
  j->slot = slot;
  j->tx = TILE_OF(win_x) + n % WORLD_TILES;
  j->tz = TILE_OF(win_z) + n / WORLD_TILES;
  unsigned* list = keep_tile(j->tx, j->tz, &count);
  j->changes = fx_min(count, CHANGES_MAX);
  copy_words(changes + which * CHANGES_MAX, list, (unsigned)j->changes);
  j->step = STEP_LAND;
  j->next = 0;
  j->done = 0;
  g_there[slot] = TILE_COMES;
  lock();
  j->on = 1;
  if (!shared->job[1 - which].on) shared->first = which;
  unlock();
}

void win_close(void){
  if (!shared->on) return;
  for (int i = 0; i < BODIES_MAX; ++i) if (bodies[i].used) body_leave(i);
  release();
}

void win_tick(void){
  int x = pl.x >> FIX_SHIFT;
  int z = pl.z >> FIX_SHIFT;
  if (!shared->on) return;
  int sx = x > KEEP_HIGH ? 1 : x < KEEP_LOW ? -1 : 0;
  int sz = z > KEEP_HIGH ? 1 : z < KEEP_LOW ? -1 : 0;
  if (sx || sz){
    int since = plat_clock();
    shift(sx, sz);
    worst_shift = fx_max(worst_shift, plat_clock() - since);
  }
  glow_eye_x = pl.x >> FIX_SHIFT;
  glow_eye_z = pl.z >> FIX_SHIFT;
  if (crew_alone()) for (int i = 0; i < win_pieces; ++i){
    release();
    if (!win_work()) break;
  }
  for (int k = 0; k < JOBS; ++k){
    int which = (shared->first + k) % JOBS;
    struct Job* j = &shared->job[which];
    if (j->on && GET(&j->step) == STEP_DONE){
      g_there[j->slot] = TILE_THERE;
      j->on = 0;
      shared->tiles += 1;
      if (shared->first == which) shared->first = 1 - which;
      world_borders();
      win_hold();
      int since = plat_clock();
      tile_in(j->slot, (j->tx * TILE_CELLS) - win_x, (j->tz * TILE_CELLS) - win_z);
      worst_in = fx_max(worst_in, plat_clock() - since);
    }
    if (!j->on){
      int n = most_wanted();
      if (n >= 0) begin(j, which, n);
    }
  }
  release();
  /* Some of the work is this process's, too. */
  if (!crew_alone() && win_hurry() > 1) win_work();
  keep_tick();
}

/* ---- a whole window at once ---- */

#define ALL_LAND 0
#define ALL_COLUMNS 1
#define ALL_RIMS 2
#define ALL_LIGHT 3                  /* + a step of glow_world_piece */

void win_piece(int step, int piece){
  follow();
  if (step >= ALL_LIGHT){
    glow_world_piece(step - ALL_LIGHT, piece);
    return;
  }
  int slot = CELL(piece % WORLD_TILES * TILE_CELLS, piece / WORLD_TILES * TILE_CELLS) >> SLOT_SHIFT;
  int tx = TILE_OF(win_x) + piece % WORLD_TILES;
  int tz = TILE_OF(win_z) + piece / WORLD_TILES;
  if (step == ALL_LAND){
    for (int row = 0; row < TILE_CELLS; row += TERRA_ROWS) terra_rows(tx, tz, row);
    terra_grow(tx, tz);
  } else if (step == ALL_COLUMNS){
    for (int row = 0; row < TILE_CELLS; row += TILE_FOUND_ROWS) columns(slot, row, row + TILE_FOUND_ROWS);
    glow_tile_open(slot);
  }
}

int win_open(int realm, unsigned seed, int X, int Z){
  int all = WORLD_TILES * WORLD_TILES;
  int time = plat_clock();
  int was;
  crew_settle();
  crew_wait();
  halt();
  release();
  shared->on = 1;
  shared->realm = realm;
  shared->seed = seed;
  shared->x = TILE_OF(X - (KEEP_LOW + 3)) * TILE_CELLS;
  shared->z = TILE_OF(Z - (KEEP_LOW + 3)) * TILE_CELLS;
  for (int i = 0; i < JOBS; ++i) shared->job[i].on = 0;
  follow();
  g_mark_count = 0;
  fill_words((unsigned*)g_region, 0, WORLD_W * WORLD_W / 4);
  sim_clear();
  water_clear();
  circuit_clear();
  heat_clear();
  glow_clear();
  for (int i = 0; i < all; ++i) g_there[i] = TILE_COMES;
  crew_job(JOB_TILE, ALL_LAND, all);
  keep_realm(realm);
  for (int i = 0; i < all; ++i){
    int count;
    int tx = TILE_OF(win_x) + i % WORLD_TILES;
    int tz = TILE_OF(win_z) + i / WORLD_TILES;
    unsigned* list = keep_tile(tx, tz, &count);
    put_changes(TILE_SLOT(tx, tz), list, count);
  }
  was = time;
  time = plat_clock();
  win_took[0] = time - was;
  crew_job(JOB_TILE, ALL_COLUMNS, all);
  was = time;
  time = plat_clock();
  win_took[1] = time - was;
  light_sun_all();
  was = time;
  time = plat_clock();
  win_took[2] = time - was;
  for (int i = 0; i < all; ++i) glow_world_lamps(i);
  for (int i = 0; i < GLOW_WORLD_STEPS; ++i) crew_job(JOB_TILE, ALL_LIGHT + i, glow_world_pieces(i));
  was = time;
  time = plat_clock();
  win_took[3] = time - was;
  light_faces_all();
  for (int i = 0; i < all; ++i) g_there[i] = TILE_THERE;
  world_borders();
  glow_settled();
  was = time;
  time = plat_clock();
  win_took[4] = time - was;
  go_on();
  for (int i = 0; i < all; ++i) tile_in(CELL(i % WORLD_TILES * TILE_CELLS, i / WORLD_TILES * TILE_CELLS) >> SLOT_SHIFT, i % WORLD_TILES * TILE_CELLS, i / WORLD_TILES * TILE_CELLS);
  keep_ships();
  body_return();
  release();
  win_took[5] = plat_clock() - time;
  return 0;
}

void win_leave(void){
  crew_settle();
  halt();
  release();
  shared->on = 0;
  shared->x = 0;
  shared->z = 0;
  go_on();
  world_whole();
  glow_on = 0;
}
