/* Light in the endless world (glow.h). It is stored as light.c has it, but there a world is
 * lit once and then only changed; here tiles come and go all the time, and after hours of
 * that the light must still be what it would be if everything were lit anew. So light is
 * defined here without any order of things, as a function of the blocks alone:
 *
 * Sun. In a column that is open to the sky each second block of water takes a level: that
 * is the straight sun of a cell. The sun of a cell is the most that any straight sun leaves
 * after losing a level with every block of the way, round corners as well.
 *
 * Glow. A lamp gives a cell what is left after the distance to it, or after 0.58 of the
 * shortest way there, whichever is farther. The cell has the most that any lamp gives it;
 * among equals the hue with the larger number. No flood ends early because somewhere
 * another light is stronger, as in light.c, for then it would matter which came first.
 *
 * Both only ever grow when something is added, a tile or a lamp or a hole, in whatever
 * order. To take something away, the sun is taken back from where it came from, and the glow
 * of a box is worked out anew beside the world and put into it when it is ready, so that
 * nothing flickers.
 *
 * Of many blocks that shine side by side one in every cube shines for the others: the first
 * that has air beside it. Cubes are those of the tile, and a cube only looks at its own
 * tile, so that which one it is does not depend on what else is there.
 *
 * Lamps are kept by tile and by their place in it. The cells whose light has changed make
 * their column "touched"; corners and faces of touched columns are made anew. The player's
 * process does at once what is near the player; everything else is a list of tasks that
 * workers go through in small pieces. win.c sees to it that only one process at a time
 * touches light. Places in the lists are those of the world, for the window may move. */
#include "geo.h"
#include "plat.h"
#include "glow.h"
#include "sand_blocks.h"

int glow_on;
int glow_eye_x;
int glow_eye_z;

/* ---- lamps ---- */

#define LAMPS_MAX 8192
#define LAMPS_MASK 8191
#define SLOTS 64
struct Lamp {
  unsigned char cx;
  unsigned char y;
  unsigned char cz;
  unsigned char reach;               /* 0: a free place */
  unsigned char hue;
  unsigned char type;                /* the block, or 0 for one that is none */
  unsigned char slot;
  unsigned char due;                 /* is in the queue of those that are to shine */
  short next;                        /* the next of the tile, or of the free ones, + 1 */
  short spare;
};

/* What the lists say is to be done to a box. */
#define TASK_GLOW 1                  /* its glow anew */
#define TASK_SUN 2                   /* blocks in it are others now: the sun anew, there and as far as it creeps */
struct Task {
  int kind;
  int X0;
  int y0;
  int Z0;
  int X1;
  int y1;
  int Z1;
};
#define TASKS_MAX 64
#define TASKS_MASK 63

/* Columns of the world, X1 < X0 for none. */
struct Area {
  int X0;
  int Z0;
  int X1;
  int Z1;
};

struct Shine {
  int free;                          /* the first free lamp + 1 */
  int used;                          /* places of the pool that have ever been in use */
  int lamps;
  short head[SLOTS];                 /* the first lamp of each tile + 1 */
  struct Task task[TASKS_MAX];
  int due_in;
  int due_out;
  int task_in;
  int task_out;
  /* The task in hand. */
  int stage;                         /* 0: not begun */
  int at;                            /* how far this stage has come */
  int box_x0;                        /* the part of it that is worked on, world columns */
  int box_z0;
  int box_x1;
  int box_z1;
  /* What is still to get its corners and faces, and what is just getting them. */
  struct Area pending;
  struct Area finish;
  int finish_at;
  int floods;                        /* since the last time */
};
static struct Shine* sh;
static struct Lamp* lamps;
static short* due;                   /* a ring of lamps that are to shine */
static unsigned char* touched;       /* [cell]: light in this column has changed */
/* Where light is worked out beside the world: glow and hue as in g_lite for a box of
 * SCRATCH_W x SCRATCH_W columns, or levels of sun for one of SUN_W x SUN_W. */
static unsigned short* scratch;
static unsigned char* levels;
#define SCRATCH_W 96
#define SUN_W 160
#define SUN_BOX 128                  /* a box with other blocks in it, and SUN_CREEPS to each side */
#define SUN_CREEPS 15
#define SCRATCH_BYTES 3276800        /* 160 * 160 * 128 */

static int* gone;                    /* this process's: cells that have lost their sun, and what they had */
static unsigned char* gone_level;
#define GONE_MAX 65536
#define GONE_MASK 65535

#ifndef GEO_HOST
static int flood_init(void);
#endif

int glow_init(void){
  sh = (struct Shine*)plat_shared_alloc(sizeof(struct Shine));
  lamps = (struct Lamp*)plat_shared_alloc(LAMPS_MAX * sizeof(struct Lamp));
  due = (short*)plat_shared_alloc(LAMPS_MAX * 2);
  touched = (unsigned char*)plat_shared_alloc(MAP_RECORDS);
  scratch = (unsigned short*)plat_shared_pages(SCRATCH_BYTES);
  levels = (unsigned char*)scratch;
  gone = (int*)plat_alloc(GONE_MAX * 4);
  gone_level = (unsigned char*)plat_alloc(GONE_MAX);
  if (!sh || !lamps || !due || !touched || !scratch || !gone || !gone_level) return -1;
#ifndef GEO_HOST
  return flood_init();
#else
  return 0;
#endif
}

/* Nothing yet. */
static void area_empty(struct Area* a){
  a->X0 = 1;
  a->X1 = 0;
}

static void area_add(struct Area* a, int X0, int Z0, int X1, int Z1){
  if (a->X1 < a->X0){
    a->X0 = X0;
    a->Z0 = Z0;
    a->X1 = X1;
    a->Z1 = Z1;
    return;
  }
  a->X0 = fx_min(a->X0, X0);
  a->Z0 = fx_min(a->Z0, Z0);
  a->X1 = fx_max(a->X1, X1);
  a->Z1 = fx_max(a->Z1, Z1);
}

void glow_clear(void){
  sh->free = 0;
  sh->used = 0;
  sh->lamps = 0;
  sh->due_in = 0;
  sh->due_out = 0;
  sh->task_in = 0;
  sh->task_out = 0;
  sh->stage = 0;
  sh->floods = 0;
  for (int i = 0; i < SLOTS; ++i) sh->head[i] = 0;
  area_empty(&sh->pending);
  area_empty(&sh->finish);
  fill_words((unsigned*)lamps, 0, LAMPS_MAX * sizeof(struct Lamp) / 4);
  fill_words((unsigned*)touched, 0, MAP_RECORDS / 4);
}

/* The window's first column of a slot's tile, along x and along z. */
static int slot_x(int slot){ return (((slot & 7) - TILE_OF(win_x)) & 7) * TILE_CELLS; }
static int slot_z(int slot){ return (((slot >> 3) - TILE_OF(win_z)) & 7) * TILE_CELLS; }

/* A new lamp: its number, or -1 if there are too many. */
static int lamp_new(int slot, int cx, int y, int cz, int reach, int hue, int type){
  int i = sh->free;
  if (i) sh->free = lamps[i - 1].next;
  else {
    if (sh->used == LAMPS_MAX) return -1;
    sh->used += 1;
    i = sh->used;
  }
  struct Lamp* l = &lamps[i - 1];
  l->cx = (unsigned char)cx;
  l->y = (unsigned char)y;
  l->cz = (unsigned char)cz;
  l->reach = (unsigned char)fx_min(reach, 31);
  l->hue = (unsigned char)hue;
  l->type = (unsigned char)type;
  l->slot = (unsigned char)slot;
  /* If the place is still in the queue from what was there before, that serves as well. */
  l->next = sh->head[slot];
  sh->head[slot] = (short)i;
  sh->lamps += 1;
  g_lighting->sources = sh->lamps;
  return i - 1;
}

/* Lamp `i` is to shine: into every cell that has less. */
static void lamp_due(int i){
  if (lamps[i].due) return;
  lamps[i].due = 1;
  due[sh->due_in & LAMPS_MASK] = (short)i;
  sh->due_in += 1;
}

/* It goes out of the lists. */
static void lamp_free(int i){
  struct Lamp* l = &lamps[i];
  short* from = &sh->head[l->slot];
  while (*from != i + 1) from = &lamps[*from - 1].next;
  *from = l->next;
  l->reach = 0;
  l->next = (short)sh->free;
  sh->free = i + 1;
  sh->lamps -= 1;
  g_lighting->sources = sh->lamps;
}

/* The lamp of a kind at a place of a tile: its number, or -1. */
static int lamp_at(int slot, int cx, int y, int cz, int type){
  for (int i = sh->head[slot] - 1; i >= 0; i = lamps[i].next - 1){
    struct Lamp* l = &lamps[i];
    if (l->cx == cx && l->y == y && l->cz == cz && l->type == type) return i;
  }
  return -1;
}

int glow_nearest(int type, int x, int y, int z, int reach, int* out){
  int least = reach * reach + 1;
  for (int i = 0; i < sh->used; ++i){
    struct Lamp* l = &lamps[i];
    if (!l->reach || (type >= 0 && l->type != type)) continue;
    int dx = slot_x(l->slot) + l->cx - x;
    int dy = l->y - y;
    int dz = slot_z(l->slot) + l->cz - z;
    int far = dx * dx + dy * dy + dz * dz;
    if (far >= least) continue;
    least = far;
    out[0] = x + dx;
    out[1] = l->y;
    out[2] = z + dz;
  }
  return least <= reach * reach;
}

/* ---- which blocks shine for their neighbours ---- */

/* How large the cubes are, as a power of two, of which one block shines for the others; 0:
 * each shines for itself. That is for models and for whatever current switches, which stand
 * alone. The cubes of crystals are the largest: a geode is a hollow ball of a thousand of
 * them, and with cubes of four its light took a second and a half. So are those of a sea of lava
 * and the crust beside it, and of the crowns and vines of the glow forest. */
#define MANY(type) ((type) >= BLOCK_CRYSTAL_GREEN && (type) <= BLOCK_CRYSTAL_BLACK || (type) == BLOCK_LAVA || (type) == BLOCK_EMBERCRUST || (type) == BLOCK_GLOW_LEAVES || (type) == BLOCK_ROSE_LEAVES || (type) == BLOCK_GLOWVINE)
static int shared_by(int type){
  struct Block* b = &g_blocks[type];
  if (b->flags & (BF_SHAPE | BF_PART)) return 0;
  return MANY(type) ? 3 : b->light >= 6 && b->light <= 12 ? 2 : 1;
}

/* How far the lamp reaches that such a block is. Those of the largest cubes are farther apart than others. */
static int reach_of(int type){ return g_blocks[type].light + (MANY(type) && type != BLOCK_LAVA ? 2 : 0); }

/* Is there air beside a block of a tile, or anything else that light goes through? 1 for
 * certain, 2 only if there is in the tile next to it, which is not looked at. */
static int bare(int slot, int cx, int y, int cz){
  int cell = TILE_CELL(slot, cx, cz);
  unsigned char* col = g_vox + (cell << COLUMN_SHIFT) + y;
  if (y == WORLD_H - 1 || !(g_blocks[col[1]].flags & BF_OPAQUE)) return 1;
  if (y > 0 && !(g_blocks[col[-1]].flags & BF_OPAQUE)) return 1;
  if (cx > 0 && !(g_blocks[col[-WORLD_H]].flags & BF_OPAQUE)) return 1;
  if (cx < TILE_CELLS - 1 && !(g_blocks[col[WORLD_H]].flags & BF_OPAQUE)) return 1;
  if (cz > 0 && !(g_blocks[col[-WORLD_H * TILE_STRIDE]].flags & BF_OPAQUE)) return 1;
  if (cz < TILE_CELLS - 1 && !(g_blocks[col[WORLD_H * TILE_STRIDE]].flags & BF_OPAQUE)) return 1;
  return cx == 0 || cz == 0 || cx == TILE_CELLS - 1 || cz == TILE_CELLS - 1 ? 2 : 0;
}

/* The block that shines in the cube of a place for all of that kind: cx | cz << 8 | y << 16,
 * or -1. */
static int shines_for(int slot, int cx, int y, int cz, int type){
  int size = shared_by(type);
  int side = 1 << size;
  int x0 = cx >> size << size;
  int y0 = y >> size << size;
  int z0 = cz >> size << size;
  int second = -1;
  for (int z = z0; z < z0 + side && z < TILE_CELLS; ++z){
    for (int x = x0; x < x0 + side && x < TILE_CELLS; ++x){
      unsigned char* col = g_vox + (TILE_CELL(slot, x, z) << COLUMN_SHIFT);
      for (int k = y0 + side - 1; k >= y0; --k){
        if (col[k] != type) continue;
        int how = bare(slot, x, k, z);
        if (how == 1) return x | z << 8 | k << 16;
        if (how == 2 && second < 0) second = x | z << 8 | k << 16;
      }
    }
  }
  return second;
}

/* Does the block at a place of a tile shine? */
int glow_shines(int slot, int cx, int y, int cz){
  int type = g_vox[(TILE_CELL(slot, cx, cz) << COLUMN_SHIFT) + y];
  if (!g_blocks[type].light) return 0;
  return !shared_by(type) || shines_for(slot, cx, y, cz, type) == (cx | cz << 8 | y << 16);
}

/* ---- the lists ---- */

/* Would two boxes be hardly more work as one? */
static int together(struct Task* t, int X0, int y0, int Z0, int X1, int y1, int Z1){
  int own = (t->X1 - t->X0 + 1) * (t->y1 - t->y0 + 1) * (t->Z1 - t->Z0 + 1);
  int new = (X1 - X0 + 1) * (y1 - y0 + 1) * (Z1 - Z0 + 1);
  int w = fx_max(t->X1, X1) - fx_min(t->X0, X0) + 1;
  int d = fx_max(t->Z1, Z1) - fx_min(t->Z0, Z0) + 1;
  int both = w * d * (fx_max(t->y1, y1) - fx_min(t->y0, y0) + 1);
  return w <= SCRATCH_W && d <= SCRATCH_W && both <= fx_max(own, new) + (fx_max(own, new) >> 1);
}

/* Note a box of the window. One that is much the same as another that waits becomes one with
 * it. A box for the sun is at most SUN_BOX wide. */
static void task_new(int kind, int x0, int y0, int z0, int x1, int y1, int z1){
  int X0 = win_x + fx_max(x0, 0);
  int Z0 = win_z + fx_max(z0, 0);
  int X1 = win_x + fx_min(x1, WORLD_W - 1);
  int Z1 = win_z + fx_min(z1, WORLD_W - 1);
  y0 = fx_max(y0, 0);
  y1 = fx_min(y1, WORLD_H - 1);
  if (X1 < X0 || Z1 < Z0 || y1 < y0) return;
  /* The first may be in somebody's hands. */
  for (int i = sh->task_in - 1; i > sh->task_out; --i){
    struct Task* t = &sh->task[i & TASKS_MASK];
    if (t->kind != kind || !together(t, X0, y0, Z0, X1, y1, Z1)) continue;
    t->X0 = fx_min(t->X0, X0);
    t->y0 = fx_min(t->y0, y0);
    t->Z0 = fx_min(t->Z0, Z0);
    t->X1 = fx_max(t->X1, X1);
    t->y1 = fx_max(t->y1, y1);
    t->Z1 = fx_max(t->Z1, Z1);
    return;
  }
  /* So much at once: then whoever has made it does some of the work. */
  while (sh->task_in - sh->task_out >= TASKS_MAX - 1) glow_work();
  struct Task* t = &sh->task[sh->task_in & TASKS_MASK];
  t->kind = kind;
  t->X0 = X0;
  t->y0 = y0;
  t->Z0 = Z0;
  t->X1 = X1;
  t->y1 = y1;
  t->Z1 = Z1;
  sh->task_in += 1;
}

/* Is the sun to be worked out anew somewhere? Then what changes meanwhile has to be noted,
 * too, or the result of that would be put over it. */
static int sun_waits(void){
  for (int i = sh->task_out; i < sh->task_in; ++i) if (sh->task[i & TASKS_MASK].kind == TASK_SUN) return 1;
  return 0;
}

/* The faces of these columns of the window are to be made anew, those of them that are
 * touched and what is beside them. */
static void finish_later(int x0, int z0, int x1, int z1){ area_add(&sh->pending, win_x + x0, win_z + z0, win_x + x1, win_z + z1); }

/* ---- corners and faces ---- */

#define CHUNK_ROWS 6
#define WANT_W 244
#define WANT_CORNER 1
#define WANT_FACE 2
static unsigned char want[1952];     /* (CHUNK_ROWS + 2) * WANT_W */

/* Make the corners and faces anew that belong to the touched columns of at most CHUNK_ROWS
 * rows of the window. */
static void finish_rows(int x0, int z0, int x1, int z1){
  int any = 0;
  x0 = fx_max(x0, 0);
  z0 = fx_max(z0, 0);
  x1 = fx_min(x1, WORLD_W - 1);
  z1 = fx_min(z1, WORLD_W - 1);
  if (x1 < x0 || z1 < z0) return;
  fill_words((unsigned*)want, 0, (CHUNK_ROWS + 2) * WANT_W / 4);
  /* want[row][x + 1]: row 0 is z0 - 1. */
  for (int z = z0; z <= z1; ++z){
    unsigned char* row = want + (z - z0 + 1) * WANT_W + 1;
    for (int x = x0; x <= x1; ++x){
      int cell = CELL(x, z);
      if (!touched[cell]) continue;
      /* A tile that is being made does it itself. */
      if (g_there[cell >> SLOT_SHIFT] < TILE_LIT) continue;
      touched[cell] = 0;
      any = 1;
      for (int k = -WANT_W; k <= WANT_W; k += WANT_W){
        row[x + k - 1] |= WANT_FACE;
        row[x + k] |= WANT_FACE;
        row[x + k + 1] |= WANT_FACE;
      }
      row[x] |= WANT_CORNER;
      row[x + 1] |= WANT_CORNER;
      row[x + WANT_W] |= WANT_CORNER;
      row[x + WANT_W + 1] |= WANT_CORNER;
    }
  }
  if (!any) return;
  for (int what = WANT_CORNER; what <= WANT_FACE; ++what){
    for (int z = fx_max(z0 - 1, 0); z <= fx_min(z1 + 1, WORLD_W - 1); ++z){
      unsigned char* row = want + (z - z0 + 1) * WANT_W + 1;
      for (int x = fx_max(x0 - 1, 0); x <= fx_min(x1 + 1, WORLD_W - 1); ++x){
        if (!(row[x] & what)) continue;
        if (what == WANT_CORNER) light_corners(x, z, 1, WORLD_H - 1);
        else if (g_there[CELL(x, z) >> SLOT_SHIFT] >= TILE_LIT) light_face_anew(x, z);
      }
    }
  }
}

/* All touched columns of a box at once. */
static void finish_now(int x0, int z0, int x1, int z1){
  for (int z = z0; z <= z1; z += CHUNK_ROWS) finish_rows(x0, z, x1, fx_min(z + CHUNK_ROWS - 1, z1));
}

/* A piece of the area in hand. */
static void finish_piece(void){
  struct Area* a = &sh->finish;
  /* So wide that it takes about as long as other pieces. */
  int rows = fx_clamp(320 / (a->X1 - a->X0 + 1), 1, CHUNK_ROWS);
  finish_rows(a->X0 - win_x, sh->finish_at - win_z, a->X1 - win_x, fx_min(sh->finish_at + rows - 1, a->Z1) - win_z);
  sh->finish_at += rows;
  if (sh->finish_at > a->Z1) area_empty(a);
}

/* ---- sun ---- */

static int queue_in;
static int queue_out;

/* Put a cell that has a new light into the queue. */
static void enqueue(int x, int y, int z){
  light_queue[queue_in] = PLACE_WORD(x, y, z);
  queue_in = (queue_in + 1) & QUEUE_MASK;
}

static int side_x[6] = {1, -1, 0, 0, 0, 0};
static int side_y[6] = {0, 0, 0, 0, -1, 1};
static int side_z[6] = {0, 0, 1, -1, 0, 0};

/* The columns, in the window, in which the sun has changed since touch_none. */
static int touch_x0;
static int touch_z0;
static int touch_x1;
static int touch_z1;

static void touch_none(void){
  touch_x0 = WORLD_W;
  touch_z0 = WORLD_W;
  touch_x1 = -1;
  touch_z1 = -1;
}

static void touch(int x, int z){
  touched[CELL(x, z)] = 1;
  if (x < touch_x0) touch_x0 = x;
  if (x > touch_x1) touch_x1 = x;
  if (z < touch_z0) touch_z0 = z;
  if (z > touch_z1) touch_z1 = z;
}

/* Let the sun flow on from all cells in the queue. */
static void sun_flow(void){
  while (queue_out != queue_in){
    int at = light_queue[queue_out];
    queue_out = (queue_out + 1) & QUEUE_MASK;
    int x = at & 255;
    int z = (at >> 8) & 255;
    int y = at >> 16;
    int next = LITE_SUN(g_lite[(CELL(x, z) << COLUMN_SHIFT) + y]) - 1;
    if (next < 1) continue;
    for (int i = 0; i < 6; ++i){
      int nx = x + side_x[i];
      int ny = y + side_y[i];
      int nz = z + side_z[i];
      if (nx < 0 || nz < 0 || ny < 0 || nx >= WORLD_W || nz >= WORLD_W || ny >= WORLD_H) continue;
      int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
      int lite = g_lite[index];
      if ((lite & LITE_BLOCKED) || LITE_SUN(lite) >= next) continue;
      g_lite[index] = (unsigned short)((lite & 0x41FF) | next << 9);
      touch(nx, nz);
      enqueue(nx, ny, nz);
    }
  }
}

/* The straight sun of a cell: the way up. */
static int straight(int x, int y, int z){
  unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
  int water = 0;
  while (y < WORLD_H){
    if ((y & 3) == 0 && *(unsigned*)(col + y) == 0){
      y += 4;
      continue;
    }
    int type = col[y];
    y += 1;
    if (type == BLOCK_WATER) water += 1;
    else if (g_blocks[type].flags & BF_OPAQUE){
      if (!(g_blocks[type].flags & BF_SKY)) return 0;
      break;
    }
  }
  return fx_max(SUN_MAX - (water >> 1), 0);
}

static int gone_in;
static int gone_out;

/* A cell has lost its light: those that may have had it from there have to be asked. */
static void lost(int x, int y, int z, int had){
  gone[gone_in] = PLACE_WORD(x, y, z);
  gone_level[gone_in] = (unsigned char)had;
  gone_in = (gone_in + 1) & GONE_MASK;
}

/* Take the sun from all that had it from cells that have lost it; what is lit around them
 * flows back. */
static void sun_ebb(void){
  while (gone_out != gone_in){
    int at = gone[gone_out];
    int less = gone_level[gone_out] - 1;
    gone_out = (gone_out + 1) & GONE_MASK;
    int x = at & 255;
    int z = (at >> 8) & 255;
    int y = at >> 16;
    for (int i = 0; i < 6; ++i){
      int nx = x + side_x[i];
      int ny = y + side_y[i];
      int nz = z + side_z[i];
      if (nx < 0 || nz < 0 || ny < 0 || nx >= WORLD_W || nz >= WORLD_W || ny >= WORLD_H) continue;
      int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
      int lite = g_lite[index];
      int sun = LITE_SUN(lite);
      if ((lite & LITE_BLOCKED) || sun == 0) continue;
      if (sun == less){
        int own = straight(nx, ny, nz);
        if (own < sun){
          g_lite[index] = (unsigned short)((lite & 0x41FF) | own << 9);
          touch(nx, nz);
          lost(nx, ny, nz, sun);
          if (own > 1) enqueue(nx, ny, nz);
          continue;
        }
      }
      if (sun > 1) enqueue(nx, ny, nz);
    }
  }
}

/* What the straight sun of a column has met on its way down. */
struct Fall {
  int open;                          /* there is sun at all */
  int water;                         /* blocks of it */
};

/* The straight sun of the next cell down, with this block in it. */
static int falls(struct Fall* f, int type){
  if (type == BLOCK_WATER) f->water += 1;
  else if (type){
    int flags = g_blocks[type].flags;
    if (flags & BF_OPAQUE){
      f->open = flags & BF_SKY;
      f->water = 0;
      return 0;
    }
  }
  return f->open ? fx_max(SUN_MAX - (f->water >> 1), 0) : 0;
}

/* One block has changed: the sun of its cell and of all below it, and what flows from there
 * or did. */
static void sun_change(int x, int y, int z, int before){
  int base = CELL(x, z) << COLUMN_SHIFT;
  struct Fall was;
  struct Fall now;
  queue_in = 0;
  queue_out = 0;
  gone_in = 0;
  gone_out = 0;
  was.open = 1;
  was.water = 0;
  int over = y == WORLD_H - 1 ? 0 : g_vox[base + y + 1];
  if (g_blocks[over].flags & BF_OPAQUE) was.open = g_blocks[over].flags & BF_SKY;
  else if (y < WORLD_H - 1){
    /* As much water as there is up to the sky, or no sun. */
    int k = y + 1;
    for (; k < WORLD_H; ++k){
      int type = g_vox[base + k];
      if (type == BLOCK_WATER) was.water += 1;
      else if (g_blocks[type].flags & BF_OPAQUE){
        was.open = g_blocks[type].flags & BF_SKY;
        break;
      }
    }
  }
  now = was;
  for (int k = y; k >= 0; --k){
    int type = g_vox[base + k];
    int s_was = falls(&was, k == y ? before : type);
    int s_now = falls(&now, type);
    int lite = g_lite[base + k];
    int had = LITE_SUN(lite);
    if (k == y){
      int stops = g_blocks[type].flags & BF_OPAQUE;
      if (lite & LITE_BLOCKED){
        had = 0;
        lite = 0;
      }
      if (stops){
        g_lite[base + k] = LITE_BLOCKED | LITE_SEEN;
        if (had) lost(x, k, z, had);
      } else {
        int stays = !(g_blocks[before].flags & BF_OPAQUE) && had > s_was ? had : s_now;
        g_lite[base + k] = (unsigned short)((lite & 0x1FF) | fx_max(stays, s_now) << 9 | (type ? LITE_SEEN : 0));
        if (fx_max(stays, s_now) < had) lost(x, k, z, had);
        if (fx_max(stays, s_now) > 1) enqueue(x, k, z);
        /* Light comes in from all sides. */
        for (int i = 0; i < 6; ++i){
          int nx = x + side_x[i];
          int ny = k + side_y[i];
          int nz = z + side_z[i];
          if (nx < 0 || nz < 0 || ny < 0 || nx >= WORLD_W || nz >= WORLD_W || ny >= WORLD_H) continue;
          enqueue(nx, ny, nz);
        }
      }
      continue;
    }
    if (g_blocks[type].flags & BF_OPAQUE) break;
    if (s_was == s_now && was.water == now.water && !was.open == !now.open) break;
    if (s_now < s_was && had == s_was){
      g_lite[base + k] = (unsigned short)((lite & 0x41FF) | s_now << 9);
      lost(x, k, z, had);
      if (s_now > 1) enqueue(x, k, z);
    } else if (s_now > had){
      g_lite[base + k] = (unsigned short)((lite & 0x41FF) | s_now << 9);
      enqueue(x, k, z);
    }
  }
  sun_ebb();
  sun_flow();
}

/* ---- glow ---- */

/* The same six steps in the box around a lamp, where x, z and y have six bits each. */
static int side_local[6] = {1, -1, 64, -64, -4096, 4096};

/* The box of the window that a flood is to fill in `scratch` instead of the world. */
static int box_x0;
static int box_y0;
static int box_z0;
static int box_x1;
static int box_y1;
static int box_z1;

#ifndef GEO_HOST
/* What flood.s needs to know of a flood, all in one page. A place in the box around the lamp
 * is y | z << 6 | x << 12 there, the lamp at 32, 32, 32. */
struct Spread {
  int* ring;                         /* as in flood */
  unsigned char* seen;               /* the marks, in that order */
  unsigned short* lite;              /* of the height that y = 0 of the box is */
  unsigned char* hit;                /* [x << 6 | z]: this column has got more light */
  int mark;
  int limit;                         /* square of the reach */
  int y_low;                         /* what of the box is inside the world */
  int y_high;
  int hue;                           /* << 5 */
  int column_x[64];                  /* bytes from `lite` to a column, or BEYOND */
  int column_z[64];
  int square[64];                    /* of the distance along one axis */
  unsigned char roots[1024];         /* light_roots */
  unsigned char left[256];           /* by distance: what is left of the light, 0 for nothing */
};
#define BEYOND 0x40000000
extern int flood_layout[14];
int flood_fast(struct Spread* s);
static struct Spread* spread;

/* Is flood.s of the same mind about struct Spread? Then what stays the same in it. */
static int flood_init(void){
  int at;
  spread = (struct Spread*)plat_alloc(8192);
  if (!spread) return -1;
  at = (int)spread;
  spread->hit = (unsigned char*)spread + 4096;
  if (sizeof(struct Spread) > 4096 || flood_layout[0] != (int)&spread->ring - at || flood_layout[1] != (int)&spread->seen - at || flood_layout[2] != (int)&spread->lite - at ||
      flood_layout[3] != (int)&spread->hit - at || flood_layout[4] != (int)&spread->mark - at || flood_layout[5] != (int)&spread->limit - at ||
      flood_layout[6] != (int)&spread->y_low - at || flood_layout[7] != (int)&spread->y_high - at || flood_layout[8] != (int)&spread->hue - at ||
      flood_layout[9] != (int)&spread->column_x - at || flood_layout[10] != (int)&spread->column_z - at || flood_layout[11] != (int)&spread->square - at ||
      flood_layout[12] != (int)&spread->roots - at || flood_layout[13] != (int)&spread->left - at){
    plat_log("geode2 glow_init: flood.s and struct Spread do not agree\n", NULL);
    return -1;
  }
  for (int i = 0; i < 64; ++i) spread->square[i] = (i - 32) * (i - 32);
  for (int i = 0; i < 1024; ++i) spread->roots[i] = light_roots[i];
  return 0;
}

/* The flood of a lamp into the world, by flood.s. */
static int flood_world_fast(struct Lamp* l, int scale){
  struct Spread* s = spread;
  int ox = slot_x(l->slot) + l->cx - 32;
  int oy = l->y - 32;
  int oz = slot_z(l->slot) + l->cz - 32;
  int reach = l->reach;
  s->ring = light_queue;
  s->seen = light_seen;
  s->lite = g_lite + oy;
  s->mark = light_seen_now;
  s->limit = reach * reach;
  s->y_low = fx_max(-oy, 0);
  s->y_high = fx_min(WORLD_H - 1 - oy, 63);
  s->hue = l->hue << 5;
  for (int d = 0; d < 256; ++d){
    int part = d * scale >> 8;
    s->left[d] = part < 32 ? light_fall[part] : 0;
  }
  for (int i = 32 - reach; i <= 32 + reach; ++i){
    int x = ox + i;
    int z = oz + i;
    s->column_x[i] = x >= 0 && x < WORLD_W ? g_cell_x[x] << (COLUMN_SHIFT + 1) : BEYOND;
    s->column_z[i] = z >= 0 && z < WORLD_W ? g_cell_z[z] << (COLUMN_SHIFT + 1) : BEYOND;
  }
  light_queue[0] = 32 | 32 << 6 | 32 << 12;
  light_seen[light_queue[0]] = (unsigned char)light_seen_now;
  int cells = flood_fast(s);
  for (int i = 33 - reach; i < 32 + reach; ++i){
    unsigned char* row = s->hit + (i << 6);
    for (int k = 33 - reach; k < 32 + reach; ++k){
      if (!row[k]) continue;
      row[k] = 0;
      touched[(s->column_x[i] + s->column_z[k]) >> (COLUMN_SHIFT + 1)] = 1;
    }
  }
  return cells;
}
#endif

/* Let one lamp shine: into every cell that it reaches and that has less light yet, of the
 * world, or if `aside` of the box in `scratch`. Returns about how many cells it went through. */
static int flood(struct Lamp* l, int aside){
  int reach = l->reach;
  if (reach == 0) return 0;
  int limit = reach * reach;
  int hue = l->hue << 5;
  /* 1/32 of the reach per eighth of a block, << 8. */
  int scale = 1024 / reach;
  int lx = slot_x(l->slot) + l->cx;
  int lz = slot_z(l->slot) + l->cz;
  int ox = lx - 32;
  int oy = l->y - 32;
  int oz = lz - 32;
  /* Far from the sides of the window there is no need to look for them. */
  int inside = lx >= reach && lz >= reach && l->y >= reach && lx + reach < WORLD_W && lz + reach < WORLD_W && l->y + reach < WORLD_H;
  unsigned char* seen = light_seen;
  int* ring = light_queue;
  int in = 1;
  int out = 0;
  light_seen_now += 1;
  if (light_seen_now > 255){
    fill_words((unsigned*)seen, 0, 65536);
    light_seen_now = 1;
  }
  int mark = light_seen_now;
  if (!aside || (lx >= box_x0 && lx <= box_x1 && l->y >= box_y0 && l->y <= box_y1 && lz >= box_z0 && lz <= box_z1)){
    int index = (CELL(lx, lz) << COLUMN_SHIFT) + l->y;
    if (!(g_lite[index] & LITE_BLOCKED)){
      unsigned short* own = aside ? scratch + (((lz - box_z0) * SCRATCH_W + lx - box_x0) << COLUMN_SHIFT) + l->y : g_lite + index;
      if (LITE_GLOW(*own) < GLOW_MAX || LITE_HUE(*own) < l->hue) *own = (unsigned short)((*own & 0xFE00) | hue | GLOW_MAX);
      if (!aside) touched[index >> COLUMN_SHIFT] = 1;
    }
  }
#ifndef GEO_HOST
  if (!aside) return flood_world_fast(l, scale);
#endif
  /* An entry: x, z, y in the box around the lamp, six bits each, then the blocks gone so far. */
  ring[0] = 32 | 32 << 6 | 32 << 12;
  seen[ring[0]] = (unsigned char)mark;
  while (out < in){
    int from = ring[out++];
    int steps = (from >> 18) + 1;
    /* A way of n blocks is as good as a straight line of n / 1.73. */
    int way = (steps * 37) >> 3;
    from &= 0x3FFFF;
    for (int i = 0; i < 6; ++i){
      int local = from + side_local[i];
      if (seen[local] == mark) continue;
      seen[local] = (unsigned char)mark;
      int x = local & 63;
      int z = local >> 6 & 63;
      int y = local >> 12;
      int far = (x - 32) * (x - 32) + (y - 32) * (y - 32) + (z - 32) * (z - 32);
      if (far >= limit) continue;
      x += ox;
      y += oy;
      z += oz;
      if (!inside && (x < 0 || z < 0 || y < 0 || x >= WORLD_W || z >= WORLD_W || y >= WORLD_H)) continue;
      int index = (CELL(x, z) << COLUMN_SHIFT) + y;
      int lite = g_lite[index];
      if (lite & LITE_BLOCKED) continue;
      int d = light_roots[far];
      if (way > d) d = way;
      int part = (d * scale) >> 8;
      if (part >= 32) continue;
      ring[in++] = local | steps << 18;
      int glow = light_fall[part];
      if (aside){
        if (x < box_x0 || x > box_x1 || y < box_y0 || y > box_y1 || z < box_z0 || z > box_z1) continue;
        unsigned short* to = scratch + (((z - box_z0) * SCRATCH_W + x - box_x0) << COLUMN_SHIFT) + y;
        if (glow > LITE_GLOW(*to) || (glow == LITE_GLOW(*to) && hue > (*to & 0x1E0))) *to = (unsigned short)(hue | glow);
      } else if (glow > LITE_GLOW(lite) || (glow == LITE_GLOW(lite) && hue > (lite & 0x1E0))){
        g_lite[index] = (unsigned short)((lite & 0xFE00) | hue | glow);
        touched[index >> COLUMN_SHIFT] = 1;
      }
    }
  }
  return in;
}

/* A lamp shines into the world, and what it has changed is noted. */
static int flood_world(struct Lamp* l){
  int x = slot_x(l->slot) + l->cx;
  int z = slot_z(l->slot) + l->cz;
  int cells = flood(l, 0);
  if (cells) finish_later(x - l->reach, z - l->reach, x + l->reach, z + l->reach);
  return cells;
}

/* Is the light of a lamp needed to work out a box of the window? */
static int reaches(struct Lamp* l, int x0, int y0, int z0, int x1, int y1, int z1){
  int r = l->reach;
  if (!r) return 0;
  int x = slot_x(l->slot) + l->cx;
  int z = slot_z(l->slot) + l->cz;
  int dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0;
  int dy = l->y < y0 ? y0 - l->y : l->y > y1 ? l->y - y1 : 0;
  int dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0;
  return dx * dx + dy * dy + dz * dz < r * r;
}

/* ---- pieces of work ---- */

#define PIECE_CELLS 4000             /* that floods go through in one piece, or a little more */

int glow_waiting(void){ return sh->due_in != sh->due_out || sh->task_in != sh->task_out || sh->finish.X1 >= sh->finish.X0 || sh->pending.X1 >= sh->pending.X0; }
int glow_begun(void){ return sh->stage != 0; }
int glow_past(int number){ return sh->due_out - number >= 0; }

/* Lamps that wait to shine. */
static void due_piece(void){
  int cells = 0;
  while (sh->due_in != sh->due_out && cells < PIECE_CELLS){
    struct Lamp* l = &lamps[due[sh->due_out & LAMPS_MASK]];
    sh->due_out += 1;
    l->due = 0;
    cells += flood_world(l) + 100;
    sh->floods += 1;
  }
}

/* The box of the task in hand, as places of the window. */
static void box_here(struct Task* t){
  box_x0 = sh->box_x0 - win_x;
  box_z0 = sh->box_z0 - win_z;
  box_x1 = sh->box_x1 - win_x;
  box_z1 = sh->box_z1 - win_z;
  box_y0 = t->y0;
  box_y1 = t->y1;
}

/* The window has moved away from all or a part of a task: what is left of it. 0: nothing. */
static int task_clip(struct Task* t){
  t->X0 = fx_max(t->X0, win_x);
  t->Z0 = fx_max(t->Z0, win_z);
  t->X1 = fx_min(t->X1, win_x + WORLD_W - 1);
  t->Z1 = fx_min(t->Z1, win_z + WORLD_W - 1);
  return t->X1 >= t->X0 && t->Z1 >= t->Z0;
}

/* The next stage of the task in hand. */
static void stage_next(void){
  sh->stage += 1;
  sh->at = 0;
}

static void task_done(void){
  sh->stage = 0;
  sh->task_out += 1;
}

/* The glow of a box anew: an empty box beside the world (1), all lamps that reach it shine
 * into that (2), and it is put in its place (3). Boxes larger than `scratch` in several. */
static void task_glow(struct Task* t){
  if (sh->stage == 0){
    if (!task_clip(t)){
      task_done();
      return;
    }
    sh->box_x0 = t->X0;
    sh->box_z0 = t->Z0;
    stage_next();
  }
  if (sh->stage == 1){
    sh->box_x1 = fx_min(sh->box_x0 + SCRATCH_W - 1, t->X1);
    sh->box_z1 = fx_min(sh->box_z0 + SCRATCH_W - 1, t->Z1);
    box_here(t);
    int from = box_y0 & ~1;
    int words = ((box_y1 | 1) + 1 - from) / 2;
    for (int z = 0; z <= box_z1 - box_z0; ++z){
      for (int x = 0; x <= box_x1 - box_x0; ++x) fill_words((unsigned*)(scratch + ((z * SCRATCH_W + x) << COLUMN_SHIFT) + from), 0, (unsigned)words);
    }
    stage_next();
    return;
  }
  box_here(t);
  if (sh->stage == 2){
    int cells = 0;
    for (; sh->at < sh->used && cells < PIECE_CELLS; sh->at += 1){
      struct Lamp* l = &lamps[sh->at];
      if (reaches(l, box_x0, box_y0, box_z0, box_x1, box_y1, box_z1)) cells += flood(l, 1) + 100;
    }
    if (sh->at >= sh->used) stage_next();
    return;
  }
  /* Put it into the world, some rows at a time. */
  int rows = fx_clamp(1000 / (box_x1 - box_x0 + 1), 1, 40);
  for (; rows > 0 && sh->at <= box_z1 - box_z0; --rows, sh->at += 1){
    for (int x = box_x0; x <= box_x1; ++x){
      int cell = CELL(x, box_z0 + sh->at);
      if (g_there[cell >> SLOT_SHIFT] < TILE_OPEN) continue;
      unsigned short* lite = g_lite + (cell << COLUMN_SHIFT);
      unsigned short* from = scratch + ((sh->at * SCRATCH_W + x - box_x0) << COLUMN_SHIFT);
      for (int y = box_y0; y <= box_y1; ++y){
        int is = lite[y];
        if ((is & 0x1FF) == from[y] || (is & LITE_BLOCKED)) continue;
        lite[y] = (unsigned short)((is & 0xFE00) | from[y]);
        touched[cell] = 1;
      }
    }
  }
  if (sh->at <= box_z1 - box_z0) return;
  finish_later(box_x0, box_z0, box_x1, box_z1);
  /* The next part of a large one. */
  sh->box_x0 += SCRATCH_W;
  if (sh->box_x0 > t->X1){
    sh->box_x0 = t->X0;
    sh->box_z0 += SCRATCH_W;
  }
  if (sh->box_z0 > t->Z1) task_done();
  else sh->stage = 1;
}

#define LEVEL_AT(x, y, z) levels[((((z) - box_z0) * SUN_W + (x) - box_x0) << COLUMN_SHIFT) + (y)]
#define LEVEL_ROCK 255

/* Let the sun flow in the box beside the world. */
static void levels_flow(void){
  while (queue_out != queue_in){
    int at = light_queue[queue_out];
    queue_out = (queue_out + 1) & QUEUE_MASK;
    int x = at & 255;
    int z = (at >> 8) & 255;
    int y = at >> 16;
    int next = LEVEL_AT(x, y, z) - 1;
    if (next < 1) continue;
    for (int i = 0; i < 6; ++i){
      int nx = x + side_x[i];
      int ny = y + side_y[i];
      int nz = z + side_z[i];
      if (nx < box_x0 || nz < box_z0 || ny < 0 || nx > box_x1 || nz > box_z1 || ny >= WORLD_H) continue;
      unsigned char* to = &LEVEL_AT(nx, ny, nz);
      if (*to >= next) continue;
      *to = (unsigned char)next;
      enqueue(nx, ny, nz);
    }
  }
}

/* The sun of a box anew, with SUN_CREEPS columns around it, for farther than that no change
 * in it is felt: the straight sun of every column (1), then it flows, also in from what is
 * around (2), and is put into the world (3). */
static void task_sun(struct Task* t){
  if (sh->stage == 0){
    if (!task_clip(t)){
      task_done();
      return;
    }
    sh->box_x0 = fx_max(t->X0 - SUN_CREEPS, win_x);
    sh->box_z0 = fx_max(t->Z0 - SUN_CREEPS, win_z);
    sh->box_x1 = fx_min(fx_min(t->X1 + SUN_CREEPS, sh->box_x0 + SUN_W - 1), win_x + WORLD_W - 1);
    sh->box_z1 = fx_min(fx_min(t->Z1 + SUN_CREEPS, sh->box_z0 + SUN_W - 1), win_z + WORLD_W - 1);
    stage_next();
  }
  box_here(t);
  int wide = box_x1 - box_x0 + 1;
  int rows = fx_clamp(280 / wide, 1, 8);
  queue_in = 0;
  queue_out = 0;
  for (; rows > 0 && sh->at <= box_z1 - box_z0; --rows, sh->at += 1){
    int z = box_z0 + sh->at;
    for (int x = box_x0; x <= box_x1; ++x){
      int cell = CELL(x, z);
      int shut = g_there[cell >> SLOT_SHIFT] < TILE_OPEN;
      unsigned char* to = &LEVEL_AT(x, 0, z);
      unsigned short* lite = g_lite + (cell << COLUMN_SHIFT);
      if (sh->stage == 1){
        struct Fall f;
        unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
        f.open = 1;
        f.water = 0;
        if (shut) fill_words((unsigned*)to, 0xFFFFFFFF, WORLD_H / 4);
        else for (int y = WORLD_H - 1; y >= 0; --y){
          int type = col[y];
          int level = falls(&f, type);
          to[y] = (unsigned char)(g_blocks[type].flags & BF_OPAQUE ? LEVEL_ROCK : level);
        }
      } else if (sh->stage == 2){
        for (int i = 0; i < 4; ++i){
          int nx = x + side_x[i];
          int nz = z + side_z[i];
          if (nx < 0 || nz < 0 || nx >= WORLD_W || nz >= WORLD_W) continue;
          int own = nx >= box_x0 && nz >= box_z0 && nx <= box_x1 && nz <= box_z1;
          unsigned char* beside = own ? &LEVEL_AT(nx, 0, nz) : NULL;
          unsigned short* past = g_lite + (CELL(nx, nz) << COLUMN_SHIFT);
          for (int y = 0; y < WORLD_H; ++y){
            if (own){
              if ((y & 3) == 0 && *(unsigned*)(beside + y) == *(unsigned*)(to + y)){
                y += 3;
                continue;
              }
              /* Lighter here than there: it flows. What is rock counts as very light there. */
              if (to[y] == LEVEL_ROCK || to[y] < 2 || beside[y] + 1 >= to[y]) continue;
            } else {
              int sun = past[y] & LITE_BLOCKED ? 0 : LITE_SUN(past[y]);
              if (sun < 2 || to[y] >= sun - 1) continue;
              to[y] = (unsigned char)(sun - 1);
            }
            enqueue(x, y, z);
          }
        }
        /* And straight up and down, where air is under a roof beside the light. */
        for (int y = 1; y < WORLD_H; ++y){
          if (to[y] == to[y - 1] || to[y] == LEVEL_ROCK || to[y - 1] == LEVEL_ROCK) continue;
          if (to[y] > to[y - 1] + 1) enqueue(x, y, z);
          if (to[y - 1] > to[y] + 1) enqueue(x, y - 1, z);
        }
        if (((queue_in - queue_out) & QUEUE_MASK) > QUEUE_MAX / 2) levels_flow();
      } else if (!shut){
        for (int y = 0; y < WORLD_H; ++y){
          int is = lite[y];
          if ((is & LITE_BLOCKED) || to[y] == LEVEL_ROCK || LITE_SUN(is) == to[y]) continue;
          lite[y] = (unsigned short)((is & 0x41FF) | to[y] << 9);
          touched[cell] = 1;
        }
      }
    }
  }
  if (sh->stage == 2) levels_flow();
  if (sh->at <= box_z1 - box_z0) return;
  if (sh->stage < 3) stage_next();
  else {
    finish_later(box_x0, box_z0, box_x1, box_z1);
    task_done();
  }
}

void glow_work(void){
  if (sh->stage == 0){
    /* Corners and faces when there is enough of it, or nothing else to do. */
    if (sh->finish.X1 >= sh->finish.X0){
      finish_piece();
      return;
    }
    int idle = sh->due_in == sh->due_out && sh->task_in == sh->task_out;
    if (sh->pending.X1 >= sh->pending.X0 && (idle || sh->floods > 60)){
      sh->finish = sh->pending;
      /* The window may have moved away from it. */
      sh->finish.X0 = fx_max(sh->finish.X0, win_x);
      sh->finish.Z0 = fx_max(sh->finish.Z0, win_z);
      sh->finish.X1 = fx_min(sh->finish.X1, win_x + WORLD_W - 1);
      sh->finish.Z1 = fx_min(sh->finish.Z1, win_z + WORLD_W - 1);
      sh->finish_at = sh->finish.Z0;
      if (sh->finish.Z1 < sh->finish.Z0) area_empty(&sh->finish);
      area_empty(&sh->pending);
      sh->floods = 0;
      return;
    }
    if (sh->task_in == sh->task_out){
      if (!idle) due_piece();
      return;
    }
  }
  struct Task* t = &sh->task[sh->task_out & TASKS_MASK];
  if (t->kind == TASK_GLOW) task_glow(t);
  else task_sun(t);
}

/* ---- changes ---- */

/* Are all tiles around a place there? If not, a lamp may have shone there that is forgotten
 * now. */
static int surrounded(int x, int z){
  for (int dz = -TILE_CELLS; dz <= TILE_CELLS; dz += TILE_CELLS){
    for (int dx = -TILE_CELLS; dx <= TILE_CELLS; dx += TILE_CELLS){
      int nx = x + dx;
      int nz = z + dz;
      if (nx < 0 || nz < 0 || nx >= WORLD_W || nz >= WORLD_W || g_there[CELL(nx, nz) >> SLOT_SHIFT] < TILE_OPEN) return 0;
    }
  }
  return 1;
}

/* The longest way that light of a reach goes: 1.73 of it. */
#define LONGEST(reach) ((reach) * 111 / 64 + 1)

/* A block has come into a cell that had glow: whatever may have gone through there is worked
 * out anew. */
static void glow_stopped(int x, int y, int z){
  int lo_x = 1000;
  int lo_y = 1000;
  int lo_z = 1000;
  int hi_x = -1000;
  int hi_y = -1000;
  int hi_z = -1000;
  if (!surrounded(x, z)){
    int far = LONGEST(31);
    task_new(TASK_GLOW, x - far, y - far, z - far, x + far, y + far, z + far);
    return;
  }
  for (int i = 0; i < sh->used; ++i){
    struct Lamp* l = &lamps[i];
    if (!reaches(l, x, y, z, x, y, z)) continue;
    int lx = slot_x(l->slot) + l->cx;
    int lz = slot_z(l->slot) + l->cz;
    int r = l->reach;
    /* Around the lamp, and not farther from here than the rest of the way. */
    int rest = LONGEST(r) - fx_abs(lx - x) - fx_abs(l->y - y) - fx_abs(lz - z);
    if (rest <= 0) continue;
    lo_x = fx_min(lo_x, fx_max(lx - r, x - rest));
    lo_y = fx_min(lo_y, fx_max(l->y - r, y - rest));
    lo_z = fx_min(lo_z, fx_max(lz - r, z - rest));
    hi_x = fx_max(hi_x, fx_min(lx + r, x + rest));
    hi_y = fx_max(hi_y, fx_min(l->y + r, y + rest));
    hi_z = fx_max(hi_z, fx_min(lz + r, z + rest));
  }
  if (hi_x >= lo_x) task_new(TASK_GLOW, lo_x, lo_y, lo_z, hi_x, hi_y, hi_z);
}

/* Light can go through a cell now: every lamp that could shine there does so again, and the
 * strongest of them at once, so that what has been laid open is not black for a moment. */
static void glow_through(int x, int y, int z){
  int lit = 0;
  for (int i = 0; i < 6 && !lit; ++i){
    int nx = x + side_x[i];
    int ny = y + side_y[i];
    int nz = z + side_z[i];
    if (nx < 0 || nz < 0 || ny < 0 || nx >= WORLD_W || nz >= WORLD_W || ny >= WORLD_H) continue;
    int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
    /* A block that shines itself has no light in it. */
    lit = LITE_GLOW(g_lite[index]) || g_blocks[g_vox[index]].light;
  }
  if (!lit) return;
  int best = -1;
  int most = 0;
  for (int i = 0; i < sh->used; ++i){
    struct Lamp* l = &lamps[i];
    if (!reaches(l, x, y, z, x, y, z)) continue;
    int dx = slot_x(l->slot) + l->cx - x;
    int dy = l->y - y;
    int dz = slot_z(l->slot) + l->cz - z;
    int glow = light_fall[(light_roots[dx * dx + dy * dy + dz * dz] * (1024 / l->reach)) >> 8];
    if (glow > most){
      most = glow;
      best = i;
    }
    lamp_due(i);
  }
  if (best >= 0) flood_world(&lamps[best]);
}

/* The place of a lamp that no longer shines: all it has given goes. */
static void lamp_out(int i){
  struct Lamp* l = &lamps[i];
  int x = slot_x(l->slot) + l->cx;
  int z = slot_z(l->slot) + l->cz;
  int r = l->reach;
  int y = l->y;
  lamp_free(i);
  task_new(TASK_GLOW, x - r, y - r, z - r, x + r, y + r, z + r);
}

/* See to it that the right block of a cube shines for all of its kind in it. The cube is
 * that of a place of a tile. */
static void cube_anew(int slot, int cx, int y, int cz, int type){
  int size = shared_by(type);
  int at = size ? shines_for(slot, cx, y, cz, type) : g_vox[(TILE_CELL(slot, cx, cz) << COLUMN_SHIFT) + y] == type ? cx | cz << 8 | y << 16 : -1;
  int is = 0;
  for (int i = sh->head[slot] - 1; i >= 0;){
    struct Lamp* l = &lamps[i];
    int next = l->next - 1;
    if (l->type == type && l->cx >> size == cx >> size && l->cz >> size == cz >> size && l->y >> size == y >> size){
      if ((l->cx | l->cz << 8 | l->y << 16) == at) is = 1;
      else lamp_out(i);
    }
    i = next;
  }
  if (is || at < 0) return;
  int i = lamp_new(slot, at & 255, at >> 16, at >> 8 & 255, reach_of(type), g_blocks[type].hue, type);
  if (i >= 0) lamp_due(i);
}

/* A block has changed: does it shine, does it no longer, and do those beside it that it has
 * covered or laid bare? */
static void lamps_around(int x, int y, int z, int before, int now){
  int slot = CELL(x, z) >> SLOT_SHIFT;
  int cx = x % TILE_CELLS;
  int cz = z % TILE_CELLS;
  if (g_blocks[before].light) cube_anew(slot, cx, y, cz, before);
  if (g_blocks[now].light && now != before) cube_anew(slot, cx, y, cz, now);
  if (((g_blocks[before].flags ^ g_blocks[now].flags) & BF_OPAQUE) == 0) return;
  for (int i = 0; i < 6; ++i){
    int nx = cx + side_x[i];
    int ny = y + side_y[i];
    int nz = cz + side_z[i];
    if (nx < 0 || nz < 0 || ny < 0 || nx >= TILE_CELLS || nz >= TILE_CELLS || ny >= WORLD_H) continue;
    int type = g_vox[(TILE_CELL(slot, nx, nz) << COLUMN_SHIFT) + ny];
    if (g_blocks[type].light && shared_by(type)) cube_anew(slot, nx, ny, nz, type);
  }
}

#define AT_ONCE 5                    /* columns around a change whose faces the player's process makes */
#define NEAR_EYE 24                  /* from the player: beyond, workers do all of it */

/* What has been touched around a column: there at once, the rest later. */
static void finish_around(int x, int z){
  if (touch_x1 < touch_x0) return;
  if (fx_abs(x - glow_eye_x) <= NEAR_EYE && fx_abs(z - glow_eye_z) <= NEAR_EYE){
    int x0 = fx_max(touch_x0, x - AT_ONCE);
    int z0 = fx_max(touch_z0, z - AT_ONCE);
    int x1 = fx_min(touch_x1, x + AT_ONCE);
    int z1 = fx_min(touch_z1, z + AT_ONCE);
    finish_now(x0, z0, x1, z1);
    if (x0 == touch_x0 && z0 == touch_z0 && x1 == touch_x1 && z1 == touch_z1) return;
  }
  finish_later(touch_x0, touch_z0, touch_x1, touch_z1);
}

void glow_change(int x, int y, int z, int before){
  int index = (CELL(x, z) << COLUMN_SHIFT) + y;
  int now = g_vox[index];
  int was = g_lite[index];
  int stops = g_blocks[now].flags & BF_OPAQUE;
  int stopped = g_blocks[before].flags & BF_OPAQUE;
  touch_none();
  touch(x, z);
  if (sun_waits()){
    if (stops) g_lite[index] = LITE_BLOCKED | LITE_SEEN;
    else if (stopped) g_lite[index] = 0;
    task_new(TASK_SUN, x, y, z, x, y, z);
  } else if (!stops != !stopped || (now == BLOCK_WATER) != (before == BLOCK_WATER) || ((g_blocks[now].flags ^ g_blocks[before].flags) & BF_SKY)) sun_change(x, y, z, before);
  if (!stops) g_lite[index] = (unsigned short)((g_lite[index] & ~LITE_SEEN) | (now == BLOCK_AIR ? 0 : LITE_SEEN));
  lamps_around(x, y, z, before, now);
  if (stops && !stopped){
    if (LITE_GLOW(was)) glow_stopped(x, y, z);
  } else if (!stops && stopped) glow_through(x, y, z);
  finish_around(x, z);
}

void glow_add(int x, int y, int z, int reach, int hue){
  int i = lamp_new(CELL(x, z) >> SLOT_SHIFT, x % TILE_CELLS, y, z % TILE_CELLS, reach, hue, 0);
  if (i >= 0) lamp_due(i);
}

void glow_remove(int x, int y, int z){
  int i = lamp_at(CELL(x, z) >> SLOT_SHIFT, x % TILE_CELLS, y, z % TILE_CELLS, 0);
  if (i >= 0) lamp_out(i);
}

/* Many blocks have changed. */
void glow_box_changed(int x0, int y0, int z0, int x1, int y1, int z1){
  int lo_x = x0;
  int lo_y = y0;
  int lo_z = z0;
  int hi_x = x1;
  int hi_y = y1;
  int hi_z = z1;
  int any = 0;
  touch_none();
  for (int z = z0; z <= z1; ++z){
    for (int x = x0; x <= x1; ++x){
      int base = CELL(x, z) << COLUMN_SHIFT;
      touch(x, z);
      for (int y = y0; y <= y1; ++y){
        int type = g_vox[base + y];
        int lite = g_lite[base + y];
        if (g_blocks[type].flags & BF_OPAQUE) g_lite[base + y] = LITE_BLOCKED | LITE_SEEN;
        else g_lite[base + y] = (unsigned short)((lite & LITE_BLOCKED ? 0 : lite & 0x1FFF) | (type ? LITE_SEEN : 0));
      }
    }
  }
  /* Lamps in the box and in the cubes that it touches. */
  for (int i = 0; i < sh->used; ++i){
    struct Lamp* l = &lamps[i];
    if (!l->reach || !l->type) continue;
    int x = slot_x(l->slot) + l->cx;
    int z = slot_z(l->slot) + l->cz;
    if (x < x0 - 4 || x > x1 + 4 || z < z0 - 4 || z > z1 + 4 || l->y < y0 - 4 || l->y > y1 + 4) continue;
    if (g_vox[(TILE_CELL(l->slot, l->cx, l->cz) << COLUMN_SHIFT) + l->y] != l->type || !glow_shines(l->slot, l->cx, l->y, l->cz)) lamp_out(i);
  }
  for (int z = fx_max(z0 - 4, 0); z <= fx_min(z1 + 4, WORLD_W - 1); ++z){
    for (int x = fx_max(x0 - 4, 0); x <= fx_min(x1 + 4, WORLD_W - 1); ++x){
      int cell = CELL(x, z);
      int slot = cell >> SLOT_SHIFT;
      if (g_there[slot] < TILE_OPEN) continue;
      for (int y = fx_max(y0 - 4, 0); y <= fx_min(y1 + 4, WORLD_H - 1); ++y){
        int type = g_vox[(cell << COLUMN_SHIFT) + y];
        if (!g_blocks[type].light) continue;
        int cx = x % TILE_CELLS;
        int cz = z % TILE_CELLS;
        if (lamp_at(slot, cx, y, cz, type) >= 0 || !glow_shines(slot, cx, y, cz)) continue;
        int i = lamp_new(slot, cx, y, cz, reach_of(type), g_blocks[type].hue, type);
        if (i >= 0) lamp_due(i);
      }
    }
  }
  /* The glow of all lamps that reach the box. */
  for (int i = 0; i < sh->used; ++i){
    struct Lamp* l = &lamps[i];
    if (!reaches(l, x0, y0, z0, x1, y1, z1)) continue;
    int x = slot_x(l->slot) + l->cx;
    int z = slot_z(l->slot) + l->cz;
    int r = l->reach;
    any = 1;
    lo_x = fx_min(lo_x, x - r);
    lo_y = fx_min(lo_y, l->y - r);
    lo_z = fx_min(lo_z, z - r);
    hi_x = fx_max(hi_x, x + r);
    hi_y = fx_max(hi_y, l->y + r);
    hi_z = fx_max(hi_z, z + r);
  }
  int far = LONGEST(31);
  if (!surrounded(x0, z0) || !surrounded(x1, z1)) task_new(TASK_GLOW, x0 - far, y0 - far, z0 - far, x1 + far, y1 + far, z1 + far);
  else if (any) task_new(TASK_GLOW, lo_x, lo_y, lo_z, hi_x, hi_y, hi_z);
  task_new(TASK_SUN, x0, y0, z0, x1, y1, z1);
  finish_around((x0 + x1) / 2, (z0 + z1) / 2);
}

/* ---- tiles ---- */

/* The columns at the rim of a tile, by number: 116 of them. */
#define RIM 116
static int rim_cell(int slot, int n){
  if (n < TILE_CELLS) return TILE_CELL(slot, n, 0);
  n -= TILE_CELLS;
  if (n < TILE_CELLS) return TILE_CELL(slot, n, TILE_CELLS - 1);
  n -= TILE_CELLS;
  return TILE_CELL(slot, n & 1 ? TILE_CELLS - 1 : 0, 1 + (n >> 1));
}

void glow_tile_shut(int slot){
  while (sh->head[slot]) lamp_free(sh->head[slot] - 1);
  for (int i = 0; i < RIM; ++i){
    int cell = rim_cell(slot, i);
    fill_words((unsigned*)(g_lite + (cell << COLUMN_SHIFT)), LITE_BLOCKED * 0x00010001u, WORLD_H / 2);
    fill_words(g_solid + cell * MASK_WORDS, 0xFFFFFFFF, MASK_WORDS);
    fill_words(g_present + cell * MASK_WORDS, 0xFFFFFFFF, MASK_WORDS);
  }
  fill_words((unsigned*)(touched + slot * TILE_RECORDS), 0, TILE_RECORDS / 4);
  /* What was being worked out has the wrong places now. */
  sh->stage = 0;
}

void glow_tile_sun(int slot, int from, int to){
  for (int cz = fx_max(from, 1); cz < fx_min(to, TILE_CELLS - 1); ++cz){
    for (int cx = 1; cx < TILE_CELLS - 1; ++cx) light_sun_first(TILE_CELL(slot, cx, cz));
  }
}

void glow_tile_open(int slot){
  for (int i = 0; i < RIM; ++i) light_sun_first(rim_cell(slot, i));
  g_there[slot] = TILE_OPEN;
}

void glow_tile_flow(int slot, int piece){
  int from = piece * TILE_CELLS / GLOW_FLOWS;
  int to = (piece + 1) * TILE_CELLS / GLOW_FLOWS;
  int x0 = slot_x(slot);
  int z0 = slot_z(slot);
  queue_in = 0;
  queue_out = 0;
  touch_none();
  for (int cz = from; cz < to; ++cz){
    for (int cx = 0; cx < TILE_CELLS; ++cx){
      unsigned* lit = light_sunny + TILE_CELL(slot, cx, cz) * MASK_WORDS;
      if ((lit[0] | lit[1] | lit[2] | lit[3]) == 0) continue;
      unsigned* dim[4];
      dim[0] = light_shady + TILE_CELL(slot, fx_min(cx + 1, TILE_CELLS - 1), cz) * MASK_WORDS;
      dim[1] = light_shady + TILE_CELL(slot, fx_max(cx - 1, 0), cz) * MASK_WORDS;
      dim[2] = light_shady + TILE_CELL(slot, cx, fx_min(cz + 1, TILE_CELLS - 1)) * MASK_WORDS;
      dim[3] = light_shady + TILE_CELL(slot, cx, fx_max(cz - 1, 0)) * MASK_WORDS;
      for (int k = 0; k < MASK_WORDS; ++k){
        unsigned bits = lit[k] & (dim[0][k] | dim[1][k] | dim[2][k] | dim[3][k]);
        while (bits){
          int y = k * 32 + __builtin_ctz(bits);
          bits &= bits - 1;
          enqueue(x0 + cx, y, z0 + cz);
        }
      }
    }
    sun_flow();
  }
  if (touch_x1 >= touch_x0) finish_later(touch_x0, touch_z0, touch_x1, touch_z1);
}

/* The sun of two columns beside each other: from either into the other. */
static void seam(int x, int z, int nx, int nz){
  if (nx < 0 || nz < 0 || nx >= WORLD_W || nz >= WORLD_W) return;
  int other = CELL(nx, nz);
  if (g_there[other >> SLOT_SHIFT] < TILE_OPEN) return;
  unsigned short* a = g_lite + (CELL(x, z) << COLUMN_SHIFT);
  unsigned short* b = g_lite + (other << COLUMN_SHIFT);
  for (int y = 0; y < WORLD_H; ++y){
    if ((y & 1) == 0 && *(unsigned*)(a + y) == *(unsigned*)(b + y)){
      y += 1;
      continue;
    }
    if ((a[y] | b[y]) & LITE_BLOCKED) continue;
    int one = LITE_SUN(a[y]);
    int two = LITE_SUN(b[y]);
    if (one > two + 1) enqueue(x, y, z);
    else if (two > one + 1) enqueue(nx, y, nz);
  }
}

void glow_tile_seams(int slot){
  int x0 = slot_x(slot);
  int z0 = slot_z(slot);
  int end = TILE_CELLS - 1;
  queue_in = 0;
  queue_out = 0;
  touch_none();
  for (int i = 0; i < TILE_CELLS; ++i){
    seam(x0, z0 + i, x0 - 1, z0 + i);
    seam(x0 + end, z0 + i, x0 + TILE_CELLS, z0 + i);
    seam(x0 + i, z0, x0 + i, z0 - 1);
    seam(x0 + i, z0 + end, x0 + i, z0 + TILE_CELLS);
  }
  sun_flow();
  if (touch_x1 >= touch_x0) finish_later(touch_x0, touch_z0, touch_x1, touch_z1);
}

/* The lamps among the blocks that world_tile_rows has found. */
static void lamps_found(int slot, int shine){
  for (int part = 0; part < TILE_FOUND_PARTS; ++part){
    int* list = TILE_FOUND(slot, part);
    int count = g_found_count[slot * TILE_FOUND_PARTS + part];
    for (int i = 0; i < count; ++i){
      int cx = list[i] & 255;
      int cz = list[i] >> 8 & 255;
      int y = list[i] >> 16;
      int type = g_vox[(TILE_CELL(slot, cx, cz) << COLUMN_SHIFT) + y];
      if (!g_blocks[type].light || ((g_blocks[type].flags & BF_LIVE) && !glow_shines(slot, cx, y, cz))) continue;
      int l = lamp_new(slot, cx, y, cz, reach_of(type), g_blocks[type].hue, type);
      if (l >= 0 && shine) lamp_due(l);
    }
  }
}

int glow_tile_lamps(int slot){
  int x0 = slot_x(slot);
  int z0 = slot_z(slot);
  /* Where light stands before this tile, beyond its sides. */
  int lo[3];
  int hi[3];
  for (int i = 0; i < 3; ++i){
    lo[i] = 1000;
    hi[i] = -1;
  }
  for (int n = 0; n < TILE_CELLS * 4; ++n){
    int i = n >> 2;
    int side = n & 3;
    int x = side == 0 ? x0 - 1 : side == 1 ? x0 + TILE_CELLS : x0 + i;
    int z = side == 2 ? z0 - 1 : side == 3 ? z0 + TILE_CELLS : z0 + i;
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) continue;
    int cell = CELL(x, z);
    if (g_there[cell >> SLOT_SHIFT] < TILE_OPEN) continue;
    unsigned short* lite = g_lite + (cell << COLUMN_SHIFT);
    for (int y = 0; y < WORLD_H; y += 2){
      unsigned two = *(unsigned*)(lite + y);
      if ((two & 0x001F001F) == 0) continue;
      lo[0] = fx_min(lo[0], x);
      hi[0] = fx_max(hi[0], x);
      lo[1] = fx_min(lo[1], y);
      hi[1] = fx_max(hi[1], y + 1);
      lo[2] = fx_min(lo[2], z);
      hi[2] = fx_max(hi[2], z);
    }
  }
  if (hi[0] >= 0) for (int i = 0; i < sh->used; ++i) if (reaches(&lamps[i], lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]) && reaches(&lamps[i], x0, 0, z0, x0 + TILE_CELLS - 1, WORLD_H - 1, z0 + TILE_CELLS - 1)) lamp_due(i);
  lamps_found(slot, 1);
  return sh->due_in;
}

void glow_tile_finish(int slot, int piece, int faces){
  int rows = TILE_CELLS / GLOW_FINISHES;
  int from = piece * rows;
  int to = from + rows;
  int x0 = slot_x(slot);
  int z0 = slot_z(slot);
  if (!faces){
    /* The corners at its far sides, too: those are the tile's as well. */
    fill_words((unsigned*)(touched + slot * TILE_RECORDS + (from + 1) * TILE_STRIDE), 0, (unsigned)(rows * TILE_STRIDE / 4));
    if (piece == GLOW_FINISHES - 1) to += 1;
    for (int cz = from; cz < to; ++cz) for (int cx = 0; cx <= TILE_CELLS; ++cx) light_corners(x0 + cx, z0 + cz, 1, WORLD_H - 1);
    return;
  }
  /* And the faces of the columns beside it, which have looked into the dark so far. */
  if (piece == 0) from -= 1;
  if (piece == GLOW_FINISHES - 1) to += 1;
  for (int cz = from; cz < to; ++cz){
    int z = z0 + cz;
    if (z < 0 || z >= WORLD_W) continue;
    for (int x = fx_max(x0 - 1, 0); x <= fx_min(x0 + TILE_CELLS, WORLD_W - 1); ++x){
      int cell = CELL(x, z);
      if (g_there[cell >> SLOT_SHIFT] >= TILE_LIT) light_face_anew(x, z);
    }
  }
}

void glow_tile_swayed(int tx, int tz){
  int x0 = tx * TILE_CELLS - win_x;
  int z0 = tz * TILE_CELLS - win_z;
  task_new(TASK_GLOW, x0 - 31, 0, z0 - 31, x0 + TILE_CELLS + 30, WORLD_H - 1, z0 + TILE_CELLS + 30);
  task_new(TASK_SUN, x0 - 1, 0, z0 - 1, x0 + TILE_CELLS, WORLD_H - 1, z0 + TILE_CELLS);
}

/* ---- a whole window ---- */

#define SLAB_ROWS 40                 /* a lamp reaches SLAB_NEAR to each side of its slab at most: two */
#define SLAB_NEAR 19                 /* slabs with one in between do not touch the same cells */

void glow_world_lamps(int slot){ lamps_found(slot, 0); }

int glow_world_pieces(int step){ return step == 0 ? 1 : WORLD_W / SLAB_ROWS / 2; }

void glow_world_piece(int step, int piece){
  int z0 = (piece * 2 + step - 1) * SLAB_ROWS;
  for (int i = 0; i < sh->used; ++i){
    struct Lamp* l = &lamps[i];
    if (l->reach == 0 || (l->reach > SLAB_NEAR) != (step == 0)) continue;
    int z = slot_z(l->slot) + l->cz;
    if (step && (z < z0 || z >= z0 + SLAB_ROWS)) continue;
    flood(l, 0);
  }
}

void glow_settled(void){
  fill_words((unsigned*)touched, 0, MAP_RECORDS / 4);
  area_empty(&sh->pending);
  area_empty(&sh->finish);
}
