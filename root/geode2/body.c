/* Bodies made of blocks: how they come loose, float, sink, sail and carry (body.h).
 *
 * A piece of the world of at most LOOSE_MOST blocks that touches nothing else, with a
 * float or a helm in it, is taken out of the world and becomes a body. It rises if there
 * is a float for every eight other blocks, hangs if that is just so, and sinks if there
 * are fewer. Fans on it push it. It stops at whatever is solid. */
#include "game.h"
#include "sand.h"
#include "body.h"
#include "plat.h"

static int body_meets(struct Body* b, int px, int py, int pz);

struct Body* bodies;
#define LOOSE_MOST 1200
#define HEAP_SIZE 1208               /* LOOSE_MOST and a few more */
#define LIFT_EACH 8
#define RISE_MOST 2400               /* 16.16 blocks a tick: 2.2 a second */
#define SINK_MOST 1800
#define SAIL 4200
#define SEEN_NEAR (16 << FIX_SHIFT)  /* from how far one sees what its floats and fans do */
#define LOOKED_AT 10                 /* blocks a tick */
#define FLOAT_LIGHT 0xFAC            /* their sparks when they carry, and when they do not */
#define FLOAT_WEAK 0x66C
#define HOLD_LIGHT 0x6BF             /* and what a ship that is being built is held by */
#define WAITING_MOST 64              /* ships that wait outside the window in one realm; what is more becomes blocks */
#define WAITING_HEAD 2               /* words before one of them: where the window was */
#define NEARER (24 << FIX_SHIFT)     /* one that comes back takes the room of one that is farther away than this */

int body_ray_x;
int body_ray_y;
int body_ray_z;
int body_ray_face;
int body_ray_dist;

/* What a body has moved by in this tick, for whoever stands on it. */
static int moved_x[BODIES_MAX];
static int moved_y[BODIES_MAX];
static int moved_z[BODIES_MAX];
static int moved_yaw[BODIES_MAX];

/* What holds a ship that is being built (body_ask), as long as it is shown. */
#define HOLDS_SHOWN 24
#define HELD_TIME 900                /* ticks */
static int held_x[HOLDS_SHOWN];
static int held_y[HOLDS_SHOWN];
static int held_z[HOLDS_SHOWN];
static int held_count;
static int held_time;
static int held_by[3];               /* the helm that was asked */

int body_init(void){
  bodies = (struct Body*)plat_shared_pages(BODIES_MAX * sizeof(struct Body));
  return bodies ? 0 : -1;
}

void body_clear(void){
  held_time = 0;
  for (int i = 0; i < BODIES_MAX; ++i){
    bodies[i].used = 0;
    moved_x[i] = 0;
    moved_y[i] = 0;
    moved_z[i] = 0;
    moved_yaw[i] = 0;
  }
}

/* The runs of one column of a body. */
static void find_runs(struct Body* b, int x, int z){
  unsigned char* runs = b->runs + (z * BODY_W + x) * 8;
  unsigned char* col = b->vox + (z * BODY_W + x) * BODY_H;
  int n = 0;
  int y = 0;
  for (int i = 0; i < 8; ++i) runs[i] = 0;
  while (y < b->h && n < 4){
    while (y < b->h && !(g_blocks[col[y]].flags & BF_SOLID)) y += 1;
    if (y == b->h) break;
    runs[n * 2] = (unsigned char)y;
    while (y < b->h && (g_blocks[col[y]].flags & BF_SOLID)) y += 1;
    runs[n * 2 + 1] = (unsigned char)y;
    n += 1;
  }
}

/* Pick the horizontal push direction of a fan at (x, y, z) on body `b`, or -1.
 * Prefer a non-fan solid mount whose opposite outlet is free so rows of adjacent
 * fans never cancel each other or push sideways; fall back to any solid mount with
 * a free opposite outlet. */
static int fan_dir(struct Body* b, int x, int y, int z){
  for (int pass = 0; pass < 2; ++pass){
    for (int d = 0; d < 4; ++d){
      int nx = x + dir_x[d];
      int nz = z + dir_z[d];
      int ox = x - dir_x[d];
      int oz = z - dir_z[d];
      if (nx < 0 || nz < 0 || nx >= b->w || nz >= b->d) continue;
      int nb = BODY_AT(b, nx, y, nz);
      if (!nb || (pass == 0 && nb == BLOCK_FAN)) continue;
      if (ox >= 0 && oz >= 0 && ox < b->w && oz < b->d && BODY_AT(b, ox, y, oz)) continue;
      return d;
    }
  }
  return -1;
}

/* 1 if a fan at (x, y, z) has at least one free horizontal outlet face. */
static int fan_has_outlet(struct Body* b, int x, int y, int z){
  for (int d = 0; d < 4; ++d){
    int ox = x + dir_x[d];
    int oz = z + dir_z[d];
    if (ox < 0 || oz < 0 || ox >= b->w || oz >= b->d || !BODY_AT(b, ox, y, oz)) return 1;
  }
  return 0;
}

/* Count what a body is made of. */
static void weigh(struct Body* b){
  b->blocks = 0;
  b->floats = 0;
  b->ballast = 0;
  b->star_x = -1;
  b->helm = 0;
  b->fan_x = 0;
  b->fan_z = 0;
  b->fans = 0;
  for (int z = 0; z < b->d; ++z){
    for (int x = 0; x < b->w; ++x){
      for (int y = 0; y < b->h; ++y){
        int type = BODY_AT(b, x, y, z);
        if (type == BLOCK_AIR) continue;
        b->blocks += 1;
        if (type == BLOCK_FLOAT) b->floats += 1;
        if (type == BLOCK_BALLAST) b->ballast += 1;
        if (type == BLOCK_STAR && b->star_x < 0){
          b->star_x = x;
          b->star_y = y;
          b->star_z = z;
        }
        if (type == BLOCK_HELM){
          b->helm = 1;
          b->helm_x = x;
          b->helm_y = y;
          b->helm_z = z;
        }
        /* A fan blows out its free side and pushes toward its mount; any fan with
         * an open horizontal outlet adds helm speed, even when lined up in a row. */
        if (type == BLOCK_FAN){
          int d = fan_dir(b, x, y, z);
          if (d >= 0){
            b->fan_x += dir_x[d];
            b->fan_z += dir_z[d];
            b->fans += 1;
          } else if (fan_has_outlet(b, x, y, z)){
            b->fans += 1;
          }
        }
      }
      find_runs(b, x, z);
    }
  }
}

/* A free place for a body, or -1. */
static int body_free(void){
  for (int i = 0; i < BODIES_MAX; ++i) if (!bodies[i].used) return i;
  return -1;
}

/* ---- coming loose ---- */

static int heap[HEAP_SIZE];          /* the blocks found, x | z << 8 | y << 16 */
static int heap_count;
/* A table to tell quickly whether a block has been found. */
static short known[4096];

/* Record packed cell `at` in the open-addressed flood-fill set; returns 1 if already visited. */
static int seen_before(int at){
  unsigned h = ((unsigned)at * 2654435761u) >> 20;
  while (known[h]){
    if (heap[known[h] - 1] == at) return 1;
    h = (h + 1) & 4095;
  }
  if (heap_count < HEAP_SIZE) known[h] = (short)(heap_count + 1);
  return 0;
}

/* Collect everything solid that hangs together with a block. 0 if that is too much. */
static int collect(int x, int y, int z){
  for (int i = 0; i < 4096; ++i) known[i] = 0;
  heap_count = 0;
  int first = x | z << 8 | y << 16;
  seen_before(first);
  heap[heap_count++] = first;
  for (int i = 0; i < heap_count; ++i){
    int at = heap[i];
    x = at & 255;
    z = (at >> 8) & 255;
    y = at >> 16;
    for (int d = 0; d < 6; ++d){
      int nx = x + dir_x[d];
      int ny = y + dir_y[d];
      int nz = z + dir_z[d];
      if (nx < 0 || nz < 0 || nx >= WORLD_W || nz >= WORLD_W || ny < 0) return 0;
      if (!(g_blocks[world_get(nx, ny, nz)].flags & BF_SOLID)) continue;
      int next = nx | nz << 8 | ny << 16;
      if (seen_before(next)) continue;
      if (heap_count >= LOOSE_MOST) return 0;
      heap[heap_count++] = next;
    }
  }
  return 1;
}

/* Take the blocks of the heap out of the world into a new body: its number, or -1. */
static int cut_out(int kind){
  int lo[3];
  int hi[3];
  int which = body_free();
  if (which < 0) return -1;
  for (int i = 0; i < 3; ++i){
    lo[i] = 1000;
    hi[i] = -1;
  }
  for (int i = 0; i < heap_count; ++i){
    int x = heap[i] & 255;
    int z = (heap[i] >> 8) & 255;
    int y = heap[i] >> 16;
    lo[0] = fx_min(lo[0], x);
    lo[1] = fx_min(lo[1], y);
    lo[2] = fx_min(lo[2], z);
    hi[0] = fx_max(hi[0], x);
    hi[1] = fx_max(hi[1], y);
    hi[2] = fx_max(hi[2], z);
  }
  struct Body* b = &bodies[which];
  int w = hi[0] - lo[0] + 1;
  int h = hi[1] - lo[1] + 1;
  int d = hi[2] - lo[2] + 1;
  if (w > BODY_W || d > BODY_D || h > BODY_H) return -1;
  for (int i = 0; i < BODY_CELLS; ++i) b->vox[i] = 0;
  b->w = w;
  b->d = d;
  b->h = h;
  edit_begin();
  for (int i = 0; i < heap_count; ++i){
    int x = heap[i] & 255;
    int z = (heap[i] >> 8) & 255;
    int y = heap[i] >> 16;
    BODY_AT(b, x - lo[0], y - lo[1], z - lo[2]) = (unsigned char)world_get(x, y, z);
    set_block(x, y, z, BLOCK_AIR);
  }
  edit_end();
  b->kind = kind;
  b->x = (lo[0] << FIX_SHIFT) + (w << FIX_SHIFT) / 2;
  b->y = lo[1] << FIX_SHIFT;
  b->z = (lo[2] << FIX_SHIFT) + (d << FIX_SHIFT) / 2;
  b->yaw = 0;
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  b->turn = 0;
  b->a = 0;
  b->b = 0;
  b->deck = 0;
  b->from = 0;
  weigh(b);
  b->used = 1;
  return which;
}

/* What somebody has built around a helm is a ship only when nothing holds it any more.
 * Asked, the helm shows what does: a light goes from it to every place where that which
 * has been built touches what was there before. There it stands for a while, also through
 * planks, and goes out when that hold is cut. */

/* Find the holds of what has been built around the helm. */
static void find_holds(void){
  held_count = 0;
  if (world_get(held_by[0], held_by[1], held_by[2]) != BLOCK_HELM){
    held_time = 0;
    return;
  }
  for (int i = 0; i < 4096; ++i) known[i] = 0;
  heap_count = 0;
  int first = held_by[0] | held_by[2] << 8 | held_by[1] << 16;
  seen_before(first);
  heap[heap_count++] = first;
  for (int i = 0; i < heap_count; ++i){
    int at = heap[i];
    int x = at & 255;
    int z = (at >> 8) & 255;
    int y = at >> 16;
    for (int d = 0; d < 6; ++d){
      int nx = x + dir_x[d];
      int ny = y + dir_y[d];
      int nz = z + dir_z[d];
      if (nx < 0 || nz < 0 || nx >= WORLD_W || nz >= WORLD_W || ny < 0 || !(g_blocks[world_get(nx, ny, nz)].flags & BF_SOLID)) continue;
      if (edit_made(nx, ny, nz)){
        int next = nx | nz << 8 | ny << 16;
        if (heap_count < LOOSE_MOST && !seen_before(next)) heap[heap_count++] = next;
      } else if (held_count < HOLDS_SHOWN){
        held_x[held_count] = (x << FIX_SHIFT) + FIX_HALF + dir_x[d] * FIX_HALF;
        held_y[held_count] = (y << FIX_SHIFT) + FIX_HALF + dir_y[d] * FIX_HALF;
        held_z[held_count] = (z << FIX_SHIFT) + FIX_HALF + dir_z[d] * FIX_HALF;
        held_count += 1;
      }
    }
  }
}

void body_ask(int x, int y, int z){
  held_by[0] = x;
  held_by[1] = y;
  held_by[2] = z;
  held_time = HELD_TIME;
  find_holds();
  x = (x << FIX_SHIFT) + FIX_HALF;
  y = (y << FIX_SHIFT) + FIX_HALF;
  z = (z << FIX_SHIFT) + FIX_HALF;
  for (int i = 0; i < held_count; ++i) spark_fly(x, y, z, held_x[i], held_y[i], held_z[i], HOLD_LIGHT, 24 + i);
  sound_at(held_count ? SFX_FLOAT_0 : SFX_FLOAT_CARRIES, x, y, z, 200);
}

void body_check(int x, int y, int z){
  /* The Still Sea also has a moored float raft. Cutting its tether
   * works before the player has ever carried a float. */
  if (st.world != WORLD_DRIFT && st.world != WORLD_STILL_SEA && !st.free && !g_edit_floats) return;
  if (held_time) find_holds();
  for (int d = 0; d < 6; ++d){
    int nx = x + dir_x[d];
    int ny = y + dir_y[d];
    int nz = z + dir_z[d];
    if (!(g_blocks[world_get(nx, ny, nz)].flags & BF_SOLID)) continue;
    if (!collect(nx, ny, nz)) continue;
    int lifts = 0;
    for (int i = 0; i < heap_count && !lifts; ++i){
      int type = world_get(heap[i] & 255, heap[i] >> 16, (heap[i] >> 8) & 255);
      lifts = type == BLOCK_FLOAT || type == BLOCK_HELM;
    }
    if (lifts && cut_out(BODY_LOOSE) >= 0) sound_at(SFX_BODY_FREE, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 200);
  }
}

int body_take(int x0, int y0, int z0, int w, int h, int d, int kind){
  int which = body_free();
  if (which < 0 || w > BODY_W || h > BODY_H || d > BODY_D) return -1;
  struct Body* b = &bodies[which];
  for (int i = 0; i < BODY_CELLS; ++i) b->vox[i] = 0;
  edit_begin();
  for (int z = 0; z < d; ++z){
    for (int x = 0; x < w; ++x){
      for (int y = 0; y < h; ++y){
        int type = world_get(x0 + x, y0 + y, z0 + z);
        if (type == BLOCK_AIR) continue;
        BODY_AT(b, x, y, z) = (unsigned char)type;
        /* A marked box is lifted again at every load. A rock freed
         * during play must leave a permanent hole at its old site. */
        if (kind == BODY_HOME) set_block(x0 + x, y0 + y, z0 + z, BLOCK_AIR);
        else set_passing(x0 + x, y0 + y, z0 + z, BLOCK_AIR);
      }
    }
  }
  edit_end();
  b->kind = kind;
  b->w = w;
  b->d = d;
  b->h = h;
  b->x = (x0 << FIX_SHIFT) + (w << FIX_SHIFT) / 2;
  b->y = y0 << FIX_SHIFT;
  b->z = (z0 << FIX_SHIFT) + (d << FIX_SHIFT) / 2;
  b->yaw = 0;
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  b->turn = 0;
  b->a = 0;
  b->b = 0;
  b->deck = 0;
  b->from = 0;
  weigh(b);
  b->used = 1;
  return which;
}

/* Take everything in the box of a mark out of the world. */
static void body_take_box(struct Mark* m, int number){
  int w = m->p[0];
  int h = m->p[1];
  int d = m->p[2];
  int which = body_take((m->x - (w << FIX_SHIFT) / 2 + FIX_HALF) >> FIX_SHIFT, (m->y - (h << FIX_SHIFT) / 2 + FIX_HALF) >> FIX_SHIFT,
                        (m->z - (d << FIX_SHIFT) / 2 + FIX_HALF) >> FIX_SHIFT, w, h, d, m->p[3]);
  if (which >= 0) bodies[which].from = number + 1;
}

void body_from_marks(void){
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_BODY || m->p[3] == BODY_LOOSE) continue;
    body_take_box(m, i);
  }
}

int body_new(int w, int h, int d){
  int which = body_free();
  if (which < 0 || w > BODY_W || h > BODY_H || d > BODY_D) return -1;
  struct Body* b = &bodies[which];
  for (int i = 0; i < BODY_CELLS; ++i) b->vox[i] = 0;
  b->kind = BODY_LOOSE;
  b->w = w;
  b->d = d;
  b->h = h;
  b->yaw = 0;
  b->vx = 0;
  b->vy = 0;
  b->vz = 0;
  b->turn = 0;
  b->a = 0;
  b->b = 0;
  b->deck = 0;
  b->from = 0;
  return which;
}

int body_ready(int which, int x, int y, int z){
  struct Body* b = &bodies[which];
  if (body_meets(b, x, y, z)) return 0;
  b->x = x;
  b->y = y;
  b->z = z;
  weigh(b);
  b->used = 1;
  return 1;
}

/* ---- from the world into a body's axes, and back ---- */

/* A point in the body's own blocks, 16.16: (0, 0, 0) is the corner of its box. */
static void into(struct Body* b, int x, int y, int z, int* lx, int* ly, int* lz){
  int dx = x - b->x;
  int dz = z - b->z;
  if (b->yaw){
    int c = fx_cos(b->yaw >> 4);
    int s = fx_sin(b->yaw >> 4);
    int t = fx_mul(dx, c) + fx_mul(dz, s);
    dz = fx_mul(dz, c) - fx_mul(dx, s);
    dx = t;
  }
  *lx = dx + (b->w << FIX_SHIFT) / 2;
  *ly = y - b->y;
  *lz = dz + (b->d << FIX_SHIFT) / 2;
}

void body_out(struct Body* b, int lx, int ly, int lz, int* x, int* y, int* z){
  int dx = lx - (b->w << FIX_SHIFT) / 2;
  int dz = lz - (b->d << FIX_SHIFT) / 2;
  if (b->yaw){
    int c = fx_cos(b->yaw >> 4);
    int s = fx_sin(b->yaw >> 4);
    int t = fx_mul(dx, c) - fx_mul(dz, s);
    dz = fx_mul(dz, c) + fx_mul(dx, s);
    dx = t;
  }
  *x = b->x + dx;
  *y = b->y + ly;
  *z = b->z + dz;
}

/* The flags of a block of a body; outside of its box there are none. */
static int flags_in(struct Body* b, int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= b->w || y >= b->h || z >= b->d) return 0;
  return g_blocks[BODY_AT(b, x, y, z)].flags;
}

/* Is a block of a body with one of these flags in a box? The number of the body + 1, or 0. */
static int body_has(int x, int y, int z, int half, int height, int flags){
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    int lx;
    int ly;
    int lz;
    if (!b->used) continue;
    into(b, x, y, z, &lx, &ly, &lz);
    if (lx + half < 0 || lz + half < 0 || ly + height < 0 || lx - half > b->w << FIX_SHIFT || lz - half > b->d << FIX_SHIFT || ly > b->h << FIX_SHIFT) continue;
    for (int by = ly >> FIX_SHIFT; by <= (ly + height - 1) >> FIX_SHIFT; ++by){
      for (int bz = (lz - half) >> FIX_SHIFT; bz <= (lz + half - 1) >> FIX_SHIFT; ++bz){
        for (int bx = (lx - half) >> FIX_SHIFT; bx <= (lx + half - 1) >> FIX_SHIFT; ++bx) if (flags_in(b, bx, by, bz) & flags) return i + 1;
      }
    }
  }
  return 0;
}

int body_stops(int x, int y, int z, int half, int height){ return body_has(x, y, z, half, height, BF_SOLID); }

int body_climbed(int x, int y, int z, int half, int height){ return body_has(x, y, z, half, height, BF_CLIMB); }

int body_railed(int x, int y, int z, int half, int height){ return body_has(x, y, z, half, height, BF_RAIL); }

int body_under(int x, int y, int z, int half){
  /* Probe past the 3300/tick ship descent speed so steering down keeps the rider aboard. */
  return body_stops(x, y - 4500, z, half, 4500) - 1;
}

int body_air(int which, int x, int y, int z, int out){
  int lx;
  int ly;
  int lz;
  if (which < 0 || !bodies[which].used) return 0;
  struct Body* b = &bodies[which];
  into(b, x, y, z, &lx, &ly, &lz);
  return lx > -out && ly > -out && lz > -out && lx < (b->w << FIX_SHIFT) + out && ly < (b->h << FIX_SHIFT) + out && lz < (b->d << FIX_SHIFT) + out;
}

void body_carry(int which, int* x, int* y, int* z, int* yaw){
  struct Body* b = &bodies[which];
  if (which < 0 || !b->used) return;
  if (moved_yaw[which]){
    /* Match the 12-bit quantized yaw table used by into() and body_out() so
     * riders pressed against a rotating body's walls stay at the same local spot. */
    int old_ang = ((b->yaw - moved_yaw[which]) & 65535) >> 4;
    int new_ang = (b->yaw & 65535) >> 4;
    if (old_ang != new_ang){
      int dx = *x - (b->x - moved_x[which]);
      int dz = *z - (b->z - moved_z[which]);
      int da = (new_ang - old_ang) & 4095;
      int c = fx_cos(da);
      int s = fx_sin(da);
      *x = b->x + fx_mul(dx, c) - fx_mul(dz, s);
      *z = b->z + fx_mul(dz, c) + fx_mul(dx, s);
    } else {
      *x += moved_x[which];
      *z += moved_z[which];
    }
    *yaw = (*yaw + moved_yaw[which]) & 65535;
  } else {
    *x += moved_x[which];
    *z += moved_z[which];
  }
  *y += moved_y[which];
}

int body_ray(int x, int y, int z, int dx, int dy, int dz, int far){
  int best = -1;
  body_ray_dist = far;
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    int at[3];
    int dir[3];
    int pos[3];
    int next[3];
    int delta[3];
    int gx = dx;
    int gz = dz;
    if (!b->used) continue;
    into(b, x, y, z, &pos[0], &pos[1], &pos[2]);
    if (b->yaw){
      int c = fx_cos(b->yaw >> 4);
      int s = fx_sin(b->yaw >> 4);
      gx = fx_mul(dx, c) + fx_mul(dz, s);
      gz = fx_mul(dz, c) - fx_mul(dx, s);
    }
    int reach = far + FIX_ONE;
    if (pos[0] < -reach || pos[1] < -reach || pos[2] < -reach || pos[0] > (b->w << FIX_SHIFT) + reach || pos[1] > (b->h << FIX_SHIFT) + reach || pos[2] > (b->d << FIX_SHIFT) + reach) continue;
    dir[0] = gx;
    dir[1] = dy;
    dir[2] = gz;
    for (int k = 0; k < 3; ++k){
      int size = fx_abs(dir[k]);
      at[k] = pos[k] >> FIX_SHIFT;
      delta[k] = size < 64 ? FX_RECIP_MAX : fx_recip(size);
      next[k] = size < 64 ? FX_RECIP_MAX : fx_mul(dir[k] < 0 ? pos[k] & FIX_MASK : FIX_ONE - (pos[k] & FIX_MASK), delta[k]);
    }
    for (;;){
      int axis = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
      int d = next[axis];
      if (d >= body_ray_dist) break;
      at[axis] += dir[axis] < 0 ? -1 : 1;
      next[axis] += delta[axis];
      if (!(flags_in(b, at[0], at[1], at[2]) & BF_SOLID)) continue;
      best = i;
      body_ray_dist = d;
      body_ray_x = at[0];
      body_ray_y = at[1];
      body_ray_z = at[2];
      body_ray_face = axis == 0 ? (dir[0] < 0 ? 0 : 1) : axis == 2 ? (dir[2] < 0 ? 2 : 3) : (dir[1] < 0 ? 4 : 5);
      break;
    }
  }
  return best;
}

/* Make room on the sides of a body where a block is to be put: everything in it goes by
 * so much, and its middle along. */
static int grow(struct Body* b, int dx, int dy, int dz){
  int w = b->w + (dx ? 1 : 0);
  int h = b->h + (dy ? 1 : 0);
  int d = b->d + (dz ? 1 : 0);
  if (w > BODY_W || h > BODY_H || d > BODY_D) return 0;
  int sx = dx < 0;
  int sy = dy < 0;
  int sz = dz < 0;
  if (sx || sy || sz){
    for (int z = b->d - 1; z >= 0; --z){
      for (int x = b->w - 1; x >= 0; --x){
        for (int y = b->h - 1; y >= 0; --y){
          int type = BODY_AT(b, x, y, z);
          BODY_AT(b, x, y, z) = 0;
          BODY_AT(b, x + sx, y + sy, z + sz) = (unsigned char)type;
        }
      }
    }
  }
  /* The corner stays where it is, or goes out by one; the middle follows. */
  int half_x = dx * FIX_HALF;
  int half_z = dz * FIX_HALF;
  if (b->yaw){
    int c = fx_cos(b->yaw >> 4);
    int s = fx_sin(b->yaw >> 4);
    b->x += fx_mul(half_x, c) - fx_mul(half_z, s);
    b->z += fx_mul(half_z, c) + fx_mul(half_x, s);
  } else {
    b->x += half_x;
    b->z += half_z;
  }
  if (sy) b->y -= FIX_ONE;
  b->w = w;
  b->h = h;
  b->d = d;
  return 1;
}

/* How much more its floats carry than there is: below zero it sinks. */
static int lift_of(struct Body* b){ return b->floats * (LIFT_EACH + 1) - b->blocks; }

int body_lift(int which){ return lift_of(&bodies[which]); }

int body_put(int which, int x, int y, int z, int type, int face){
  struct Body* b = &bodies[which];
  int before = lift_of(b);
  int dx = x < 0 ? -1 : x >= b->w ? 1 : 0;
  int dy = y < 0 ? -1 : y >= b->h ? 1 : 0;
  int dz = z < 0 ? -1 : z >= b->d ? 1 : 0;
  if (dx || dy || dz){
    if (!grow(b, dx, dy, dz)) return 0;
    if (dx < 0) x += 1;
    if (dy < 0) y += 1;
    if (dz < 0) z += 1;
  }
  BODY_AT(b, x, y, z) = (unsigned char)type;
  weigh(b);
  if (face < 0 && b->blocks == 0) b->used = 0;
  /* Every float sings higher the more of the weight is carried; when all of it is, that is
   * heard and seen. */
  if (type == BLOCK_FLOAT) sound_at(SFX_FLOAT_0 + fx_clamp(b->floats * (LIFT_EACH + 1) * 4 / fx_max(b->blocks, 1), 0, 3), pl.x, pl.y, pl.z, 200);
  if (before < 0 && lift_of(b) >= 0 && b->floats){
    sound_at(SFX_FLOAT_CARRIES, pl.x, pl.y, pl.z, 240);
    spark_burst(b->x, b->y + (b->h << FIX_SHIFT) / 2, b->z, FLOAT_LIGHT, 60, 7000, 6);
  }
  return 1;
}

/* ---- moving ---- */

/* Would a body at this place meet something of the world? Only for those that do not
 * turn. */
static int body_meets(struct Body* b, int px, int py, int pz){
  int x0 = px - (b->w << FIX_SHIFT) / 2;
  int z0 = pz - (b->d << FIX_SHIFT) / 2;
  for (int z = 0; z < b->d; ++z){
    for (int x = 0; x < b->w; ++x){
      unsigned char* runs = b->runs + (z * BODY_W + x) * 8;
      if (!runs[1]) continue;
      int wx0 = (x0 + (x << FIX_SHIFT) + 400) >> FIX_SHIFT;
      int wx1 = (x0 + (x << FIX_SHIFT) + FIX_ONE - 400) >> FIX_SHIFT;
      int wz0 = (z0 + (z << FIX_SHIFT) + 400) >> FIX_SHIFT;
      int wz1 = (z0 + (z << FIX_SHIFT) + FIX_ONE - 400) >> FIX_SHIFT;
      for (int k = 0; k < 4 && runs[k * 2 + 1]; ++k){
        int y0 = (py + (runs[k * 2] << FIX_SHIFT) + 400) >> FIX_SHIFT;
        int y1 = (py + (runs[k * 2 + 1] << FIX_SHIFT) - 400) >> FIX_SHIFT;
        for (int wy = y0; wy <= y1; ++wy){
          for (int wz = wz0; wz <= wz1; ++wz) for (int wx = wx0; wx <= wx1; ++wx) if (g_blocks[world_get(wx, wy, wz)].flags & BF_SOLID) return 1;
        }
      }
    }
  }
  return 0;
}

int body_shove(int which, int dx, int dy, int dz){
  struct Body* b = &bodies[which];
  if (body_meets(b, b->x + dx, b->y + dy, b->z + dz)) return 0;
  b->x += dx;
  b->y += dy;
  b->z += dz;
  return 1;
}

/* What one cannot see in a thing that floats: sparks rise from its floats, bright and quick
 * when all together carry it, dull and sinking when they do not, and the air streams out
 * of its fans, away from where they push. Some of its blocks are looked at in every tick. */
static void show_forces(struct Body* b){
  int c = fx_cos(b->yaw >> 4);
  int s = fx_sin(b->yaw >> 4);
  for (int n = 0; n < LOOKED_AT; ++n){
    int x = fx_random(&g_seed, b->w);
    int y = fx_random(&g_seed, b->h);
    int z = fx_random(&g_seed, b->d);
    int type = BODY_AT(b, x, y, z);
    if (type != BLOCK_FLOAT && type != BLOCK_FAN) continue;
    int wx;
    int wy;
    int wz;
    body_out(b, (x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, &wx, &wy, &wz);
    int aside = fx_random(&g_seed, 60000) - 30000;
    if (type == BLOCK_FLOAT){
      if (lift_of(b) >= 0) spark(wx + aside, wy + FIX_HALF, wz - aside, 0, 4200, 0, FLOAT_LIGHT, 36, 5);
      else spark(wx + aside, wy - FIX_HALF, wz - aside, 0, -1500, 0, FLOAT_WEAK, 30, 3);
      continue;
    }
    int d = fan_dir(b, x, y, z);
    if (d < 0) continue;
    int out_x = dir_z[d] * s - dir_x[d] * c;
    int out_z = -dir_z[d] * c - dir_x[d] * s;
    spark(wx + (out_x >> 1), wy + aside, wz + (out_z >> 1), out_x >> 3, 0, out_z >> 3, 0xEED, 30, 4);
  }
}

/* A ship that nobody is aboard of waits for whoever has left it: while they are near, its
 * deck keeps level with their feet, so that it need not hang out of their reach. Returns
 * how fast it goes up or down for that. */
#define WAIT_NEAR (9 << FIX_SHIFT)
#define WAIT_HIGH (9 << FIX_SHIFT)
#define WAIT_LEVEL 11000             /* no nearer than this: a sixth of a block */
#define WAIT_PACE 1300               /* 1.2 blocks a second */
static int waits(struct Body* b){
  int lx;
  int ly;
  int lz;
  if (!b->deck || !pl.ground || pl.on_body >= 0 || pl.lost) return 0;
  into(b, pl.x, pl.y, pl.z, &lx, &ly, &lz);
  int out = fx_max(fx_max(-lx, lx - (b->w << FIX_SHIFT)), fx_max(-lz, lz - (b->d << FIX_SHIFT)));
  int off = ly - b->deck;
  /* Not down upon somebody who stands right under it. */
  if (out < FIX_HALF || out > WAIT_NEAR || fx_abs(off) > WAIT_HIGH || fx_abs(off) < WAIT_LEVEL) return 0;
  return fx_clamp(off >> 4, -WAIT_PACE, WAIT_PACE);
}

/* What has a helm and no floats swims, in the sandbox: how fast it has to go up or down to lie
 * in the water as deep as half a block; without water it falls. */
#define DRAUGHT 40000                /* so much of it is under water */
#define ROWS 4                       /* it is as fast as a ship with this for its fans */
static int swims(struct Body* b){
  int x = b->x >> FIX_SHIFT;
  int z = b->z >> FIX_SHIFT;
  int y = (b->y + DRAUGHT) >> FIX_SHIFT;
  int over = 0;
  while (over < 4 && world_get(x, y + over, z) == BLOCK_WATER) over += 1;
  if (!over && world_get(x, y - 1, z) != BLOCK_WATER) return -2600;
  int off = ((y + over) << FIX_SHIFT) - DRAUGHT - b->y;
  return fx_clamp(off >> 4, -2600, 2600) + (fx_sin(g_ticks * 14 & ANGLE_MASK) >> 8);
}

/* Float, sink and sail. */
static void loose_tick(struct Body* b){
  int lift = lift_of(b);
  int want_y = lift > 0 ? fx_min(700 + lift * 60, RISE_MOST) : lift < 0 ? fx_max(-300 + lift * 40, -SINK_MOST) : fx_sin(g_ticks * 12) >> 9;
  int want_x = b->fan_x * SAIL;
  int want_z = b->fan_z * SAIL;
  /* A ship lies still until somebody at its helm wants to go somewhere; each fan
   * with a free outlet adds speed (0 -> 1, 1 -> 3, 2 -> 5, 3+ -> 7). */
  if (b->helm){
    int raft = sand_on && !b->floats;
    int fans = raft ? ROWS : b->fans ? fx_min(b->fans * 2 + 1, 7) : 1;
    want_x = b->go_x * fans >> 1;
    want_z = b->go_z * fans >> 1;
    if (!b->go_x && !b->go_y && !b->go_z) b->go_y = waits(b);
    if (lift >= -4) want_y = b->go_y ? b->go_y : fx_sin(g_ticks * 12) >> 9;
    if (raft) want_y = swims(b);
    b->go_x = 0;
    b->go_y = 0;
    b->go_z = 0;
  }
  b->vx += (want_x - b->vx) >> 5;
  b->vz += (want_z - b->vz) >> 5;
  /* The last bit of a pace is never used up by that, and a ship at rest would creep away. */
  if (!want_x && fx_abs(b->vx) < 32) b->vx = 0;
  if (!want_z && fx_abs(b->vz) < 32) b->vz = 0;
  b->vy += (want_y - b->vy) >> 4;
  if (b->vy && body_meets(b, b->x, b->y + b->vy, b->z)) b->vy = 0;
  b->y += b->vy;
  if (b->vx && body_meets(b, b->x + b->vx, b->y, b->z)) b->vx = 0;
  b->x += b->vx;
  if (b->vz && body_meets(b, b->x, b->y, b->z + b->vz)) b->vz = 0;
  b->z += b->vz;
  /* Lost in the deep, or up against the roof. */
  if (b->y < -(BODY_H << FIX_SHIFT)) b->used = 0;
}

/* ---- the endless world ---- */

/* Floats and helms that have come up with their tile and may belong to something loose. */
#define WAKING_MAX 48
static int waking_x[WAKING_MAX];
static int waking_y[WAKING_MAX];
static int waking_z[WAKING_MAX];
static int waking;

void body_before_shift(int dx, int dz){
  /* The columns that stay, in the window as it is. */
  int lo_x = fx_max(dx, 0) << FIX_SHIFT;
  int hi_x = (WORLD_W + fx_min(dx, 0)) << FIX_SHIFT;
  int lo_z = fx_max(dz, 0) << FIX_SHIFT;
  int hi_z = (WORLD_W + fx_min(dz, 0)) << FIX_SHIFT;
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    int half_x = (b->w << FIX_SHIFT) / 2;
    int half_z = (b->d << FIX_SHIFT) / 2;
    if (!b->used || pl.on_body == i) continue;
    if (b->x - half_x < lo_x || b->x + half_x > hi_x || b->z - half_z < lo_z || b->z + half_z > hi_z) body_leave(i);
  }
}

void body_shift(int dx, int dz){
  for (int i = 0; i < BODIES_MAX; ++i){
    bodies[i].x -= dx << FIX_SHIFT;
    bodies[i].z -= dz << FIX_SHIFT;
  }
  for (int i = 0; i < held_count; ++i){
    held_x[i] -= dx << FIX_SHIFT;
    held_z[i] -= dz << FIX_SHIFT;
  }
  held_by[0] -= dx;
  held_by[2] -= dz;
  for (int i = 0; i < waking; ++i){
    waking_x[i] -= dx;
    waking_z[i] -= dz;
  }
}

void body_tile_in(int slot, int x0, int z0){
  int count;
  unsigned* list = keep_tile(TILE_OF(win_x + x0), TILE_OF(win_z + z0), &count);
  if (slot < 0) return;
  for (int i = 0; i < count; ++i){
    int type = KEPT_TYPE(list[i]);
    if ((type != BLOCK_HELM && type != BLOCK_FLOAT) || waking == WAKING_MAX) continue;
    waking_x[waking] = x0 + KEPT_CX(list[i]);
    waking_y[waking] = KEPT_Y(list[i]);
    waking_z[waking] = z0 + KEPT_CZ(list[i]);
    waking += 1;
  }
}

/* Are all tiles there that something at a place could reach into? */
static int all_there(int x, int z){
  for (int dz = -TILE_CELLS; dz <= TILE_CELLS; dz += TILE_CELLS){
    for (int dx = -TILE_CELLS; dx <= TILE_CELLS; dx += TILE_CELLS) if (!win_ready(x + dx, z + dz)) return 0;
  }
  return 1;
}

static void come_back(int n);

/* One of those that are waking in each tick. */
static void wake_one(void){
  int i = g_ticks % fx_max(waking, 1);
  if (i >= waking) return;
  int x = waking_x[i];
  int y = waking_y[i];
  int z = waking_z[i];
  int out = x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W;
  if (!out && !all_there(x, z)) return;
  waking -= 1;
  waking_x[i] = waking_x[waking];
  waking_y[i] = waking_y[waking];
  waking_z[i] = waking_z[waking];
  if (out) return;
  int type = world_get(x, y, z);
  if ((type == BLOCK_HELM || type == BLOCK_FLOAT) && collect(x, y, z)) cut_out(BODY_LOOSE);
}

void body_tick(void){
  if (held_time > 0) held_time -= 1;
  if (waking) wake_one();
  if (sand_on) come_back(g_ticks % WAITING_MOST);
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    moved_x[i] = 0;
    moved_y[i] = 0;
    moved_z[i] = 0;
    moved_yaw[i] = 0;
    if (!b->used) continue;
    int x = b->x;
    int y = b->y;
    int z = b->z;
    int yaw = b->yaw;
    if (b->kind == BODY_WHALE) world_body(i);
    else {
      if (b->kind != BODY_HOME) loose_tick(b);
      if (fx_near_hypot(b->x - pl.x, b->z - pl.z) < SEEN_NEAR) show_forces(b);
      world_body(i);
    }
    moved_x[i] = b->x - x;
    moved_y[i] = b->y - y;
    moved_z[i] = b->z - z;
    moved_yaw[i] = ((b->yaw - yaw + 32768) & 65535) - 32768;
  }
}

void body_land(int which){
  struct Body* b = &bodies[which];
  int x0 = (b->x - (b->w << FIX_SHIFT) / 2 + FIX_HALF) >> FIX_SHIFT;
  int y0 = (b->y + FIX_HALF) >> FIX_SHIFT;
  int z0 = (b->z - (b->d << FIX_SHIFT) / 2 + FIX_HALF) >> FIX_SHIFT;
  edit_begin();
  for (int z = 0; z < b->d; ++z){
    for (int x = 0; x < b->w; ++x){
      for (int y = 0; y < b->h; ++y){
        int type = BODY_AT(b, x, y, z);
        if (type != BLOCK_AIR && world_get(x0 + x, y0 + y, z0 + z) == BLOCK_AIR) set_block(x0 + x, y0 + y, z0 + z, type);
      }
    }
  }
  edit_end();
  b->used = 0;
  /* Snapping the deck up to the grid can leave its rider ankle deep in
   * solid rock. The moving body no longer exists to push them clear. */
  if (pl.on_body == which && !body_fits(pl.x, pl.y, pl.z, BODY_HALF, BODY_HEIGHT)){
    int floor = (pl.y + FIX_MASK) & ~FIX_MASK;
    if (body_fits(pl.x, floor, pl.z, BODY_HALF, BODY_HEIGHT)) pl.y = floor;
  }
}

/* A body in the file: these words, then its box four blocks to a word. */
#define SAVED_HEAD 12
static int words_for(struct Body* b){ return SAVED_HEAD + b->w * b->d * b->h / 4 + 1; }

static void words_of(struct Body* b, unsigned* out){
  int cells = b->w * b->d * b->h;
  unsigned char* to = (unsigned char*)(out + SAVED_HEAD);
  int n = 0;
  out[0] = (unsigned)(b->used | b->kind << 8 | b->from << 16);
  out[1] = (unsigned)b->w;
  out[2] = (unsigned)b->d;
  out[3] = (unsigned)b->h;
  out[4] = (unsigned)b->x;
  out[5] = (unsigned)b->y;
  out[6] = (unsigned)b->z;
  out[7] = (unsigned)b->yaw;
  out[8] = (unsigned)b->b;
  out[9] = (unsigned)cells;
  out[10] = (unsigned)b->deck;
  out[11] = 0;
  for (int z = 0; z < b->d && cells; ++z) for (int x = 0; x < b->w; ++x) for (int y = 0; y < b->h; ++y) to[n++] = BODY_AT(b, x, y, z);
}

int body_save(unsigned* out, int most){
  int at = 0;
  /* The slot of a landed body can already hold another one. Record
   * missing marks first so loading frees those slots before filling them. */
  for (int m = 0; m < g_mark_count; ++m){
    if (g_marks[m].kind != MARK_BODY || g_marks[m].p[3] == BODY_LOOSE) continue;
    int present = 0;
    for (int i = 0; i < BODIES_MAX; ++i) if (bodies[i].used && bodies[i].from == m+1) present = 1;
    if (present || at + SAVED_HEAD + 1 > most) continue;
    out[at] = (unsigned)(m+1) << 16;
    for (int j = 1; j <= SAVED_HEAD; ++j) out[at+j] = 0;
    at += SAVED_HEAD + 1;
  }
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    if (!b->used) continue;
    if (at + words_for(b) > most) break;
    words_of(b, out + at);
    at += words_for(b);
  }
  return at;
}

void body_load(unsigned* in, int words){
  int at = 0;
  while (at + SAVED_HEAD <= words){
    unsigned* h = in + at;
    int from = (int)(h[0] >> 16);
    int cells = (int)h[9];
    int which = -1;
    /* What was made from the same mark is this one. */
    for (int i = 0; i < BODIES_MAX; ++i) if (bodies[i].used && from && bodies[i].from == from) which = i;
    if (which < 0) which = body_free();
    at += SAVED_HEAD + cells / 4 + 1;
    if (which < 0 || at > words || h[1] > BODY_W || h[2] > BODY_D || h[3] > BODY_H) continue;
    struct Body* b = &bodies[which];
    b->used = (int)(h[0] & 1);
    if (!b->used) continue;
    b->kind = (int)(h[0] >> 8) & 255;
    b->from = from;
    b->w = (int)h[1];
    b->d = (int)h[2];
    b->h = (int)h[3];
    b->x = (int)h[4];
    b->y = (int)h[5];
    b->z = (int)h[6];
    b->yaw = (int)h[7];
    b->b = (int)h[8];
    b->deck = (int)h[10];
    b->a = 0;
    b->vx = 0;
    b->vy = 0;
    b->vz = 0;
    b->turn = 0;
    for (int i = 0; i < BODY_CELLS; ++i) b->vox[i] = 0;
    unsigned char* box = (unsigned char*)(h + SAVED_HEAD);
    int n = 0;
    for (int z = 0; z < b->d; ++z) for (int x = 0; x < b->w; ++x) for (int y = 0; y < b->h; ++y) BODY_AT(b, x, y, z) = box[n++];
    weigh(b);
  }
}

/* ---- ships that wait ----
 *
 * A ship outside the window is a list of words (keep.h), just as it lay there: in front of a body in
 * the file stands where the window was. With its place it comes back. Turned into blocks of the
 * world it would lose what stands in the water, and hang fast at the shore. */

void body_leave(int which){
  struct Body* b = &bodies[which];
  int count = 0;
  int n = 0;
  while (n < WAITING_MOST && keep_list(LIST_SHIPS + n, &count) && count) n += 1;
  unsigned* to = n < WAITING_MOST && b->kind == BODY_LOOSE ? keep_list_new(LIST_SHIPS + n, WAITING_HEAD + words_for(b)) : NULL;
  if (!to){
    body_land(which);
    return;
  }
  to[0] = (unsigned)win_x;
  to[1] = (unsigned)win_z;
  words_of(b, to + WAITING_HEAD);
  b->used = 0;
}

/* The one that is farthest from the player, if a nearer one needs its room: it waits instead. */
static void make_room(int near){
  int far = -1;
  int most = near + NEARER;
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    int d = fx_near_hypot(b->x - pl.x, b->z - pl.z);
    if (!b->used) return;
    if (pl.on_body == i || b->kind != BODY_LOOSE || d < most) continue;
    far = i;
    most = d;
  }
  if (far >= 0) body_leave(far);
}

/* A list whose ship is in the window again gives it back. */
static void come_back(int n){
  int count;
  unsigned* list = keep_list(LIST_SHIPS + n, &count);
  if (!list || count <= WAITING_HEAD + SAVED_HEAD) return;
  unsigned* h = list + WAITING_HEAD;
  int x = (int)list[0] + ((int)h[4] >> FIX_SHIFT) - win_x;
  int z = (int)list[1] + ((int)h[6] >> FIX_SHIFT) - win_z;
  int half = fx_max((int)h[1], (int)h[2]) / 2 + 1;
  if (x < half || z < half || x >= WORLD_W - half || z >= WORLD_W - half || !all_there(x, z)) return;
  make_room(fx_near_hypot((x << FIX_SHIFT) - pl.x, (z << FIX_SHIFT) - pl.z));
  int which = body_free();
  if (which < 0) return;
  /* (make_room may have moved the list.) */
  list = keep_list(LIST_SHIPS + n, &count);
  body_load(list + WAITING_HEAD, count - WAITING_HEAD);
  bodies[which].x += ((int)list[0] - win_x) << FIX_SHIFT;
  bodies[which].z += ((int)list[1] - win_z) << FIX_SHIFT;
  keep_list_new(LIST_SHIPS + n, 0);
}

void body_return(void){ for (int n = 0; n < WAITING_MOST; ++n) come_back(n); }

/* For tests: so many blocks of a kind are built into the ships here; or `waiting`: into those that wait
 * in the realm (keep_realm). */
int body_goods(int item, int waiting){
  int n = 0;
  for (int i = 0; i < BODIES_MAX && !waiting; ++i){
    struct Body* b = &bodies[i];
    for (int k = 0; k < BODY_CELLS && b->used; ++k) n += b->vox[k] == item;
  }
  for (int i = 0; i < WAITING_MOST && waiting; ++i){
    int count;
    unsigned* list = keep_list(LIST_SHIPS + i, &count);
    unsigned char* box = (unsigned char*)(list + WAITING_HEAD + SAVED_HEAD);
    for (int k = 0; count && k < (int)list[WAITING_HEAD + 9]; ++k) n += box[k] == item;
  }
  return n;
}

void body_steer(int which, int x, int y, int z){
  struct Body* b = &bodies[which];
  b->go_x = x;
  b->go_y = y;
  b->go_z = z;
}

int body_helm_near(int x, int y, int z){
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    int hx;
    int hy;
    int hz;
    if (!b->used || !b->helm) continue;
    body_out(b, (b->helm_x << FIX_SHIFT) + FIX_HALF, b->helm_y << FIX_SHIFT, (b->helm_z << FIX_SHIFT) + FIX_HALF, &hx, &hy, &hz);
    if (fx_near_hypot(hx - x, hz - z) < 3 << FIX_SHIFT && fx_abs(hy - y) < 2 << FIX_SHIFT) return i;
  }
  return -1;
}

void body_draw(struct Frame* f){
  f->bodies = 0;
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    if (!b->used) continue;
    struct BodyDraw* d = &f->body[f->bodies];
    f->bodies += 1;
    d->which = i;
    d->x = b->x;
    d->y = b->y;
    d->z = b->z;
    d->yaw = (b->yaw >> 4) & ANGLE_MASK;
    d->flash = 0;
  }
  for (int i = 0; i < held_count && held_time > 0 && f->spots < SPOTS_MAX; ++i){
    struct Spot* p = &f->spot[f->spots++];
    p->x = held_x[i];
    p->y = held_y[i];
    p->z = held_z[i];
    p->size = (short)(8 + (fx_sin((g_ticks * 60 + i * 700) & ANGLE_MASK) >> 15));
    p->colour = HOLD_LIGHT;
    p->glow = 8;
    p->over = 1;
  }
}
