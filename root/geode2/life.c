/* Ambient small life that populates lit worlds around the player.
 *
 * Maintains a fixed table of up to 24 creatures independent of things[],
 * spawning out of sight within 40 blocks where daylight (or lamp light for
 * moths and fireflies) permits and despawning beyond 60 blocks. Each creature
 * updates its steering on a staggered 8- or 16-tick cadence and takes cheap
 * collision-checked steps in between so nothing clips into blocks, walks on
 * water, or falls indefinitely.
 */
#include "game.h"
#include "models.h"

#define LIFE_MAX 24
#define LIFE_DRAW_MAX 16
#define LIFE_TURN (ANGLE_MASK + 1)
#define SPAWN_NEAR (8 << FIX_SHIFT)
#define SPAWN_FAR (22 << FIX_SHIFT)
#define SPAWN_MAX (40 << FIX_SHIFT)
#define DESPAWN_DIST (60 << FIX_SHIFT)
#define GLOWCAP_WAIT (12 * TICKS)

#define LIFE_NONE 0
#define LIFE_DEER 1
#define LIFE_FROG 2
#define LIFE_MOTH 3
#define LIFE_FIREFLY 4
#define LIFE_SNAIL 5
#define LIFE_FISH 6
#define LIFE_JELLY 7
#define LIFE_CRAB 8
#define LIFE_DRIFT_BIRD 9
#define LIFE_PERCH_BIRD 10
#define LIFE_DUST_BOT 11
#define LIFE_LANTERN_MOTH 12

#define DEER_GRAZE 0
#define DEER_LOOK 1
#define DEER_ALERT 2
#define DEER_FLEE 3
#define DEER_APPROACH 4

#define FROG_SIT 0
#define FROG_HOP 1

#define BIRD_PERCH 0
#define BIRD_FLY 1

#define BOT_MOVE 0
#define BOT_WAIT 1

/* One active small creature in the ambient life table. */
struct Life {
  short kind;
  short state;
  short role;                        /* herd/school member index (0 = leader/lookout) */
  short group;                       /* shared herd or school identifier */
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int hx;                            /* home anchor or target x */
  int hy;                            /* home anchor or target y */
  int hz;                            /* home anchor or target z */
  short yaw;                         /* 4096 to the turn */
  short model;
  short pose;
  short timer;
  short aux;                         /* leader slot, facing dir, or phase seed */
  short spare;
};

static struct Life lives[LIFE_MAX];
static int next_group;
static int still_ticks;              /* ticks the player has stood still */
static int spawn_step;               /* rotating species selector for spawn checks */

void life_shift(int dx, int dz){
  for (int i = 0; i < LIFE_MAX; ++i){
    lives[i].x -= dx << FIX_SHIFT;
    lives[i].z -= dz << FIX_SHIFT;
    lives[i].hx -= dx << FIX_SHIFT;
    lives[i].hz -= dz << FIX_SHIFT;
  }
}

/* Check whether a block cell is solid to bodies. */
static int solid_at(int bx, int by, int bz){
  return g_blocks[world_get(bx, by, bz)].flags & BF_SOLID;
}

/* Check whether a block cell contains water or lava. */
static int liquid_at(int bx, int by, int bz){
  return g_blocks[world_get(bx, by, bz)].flags & BF_LIQUID;
}

/* Return approximate horizontal distance in 16.16 blocks from the player. */
static int dist_pl_xz(int x, int z){
  return fx_near_hypot(x - pl.x, z - pl.z);
}

/* Return approximate 3D distance in 16.16 blocks from the player. */
static int dist_pl(int x, int y, int z){
  return fx_near_hypot(fx_near_hypot(x - pl.x, z - pl.z), y - pl.y);
}

/* Check whether a world position is out of sight (behind player or > 22 blocks) and within 40. */
static int spawn_hidden(int x, int y, int z){
  int d = dist_pl(x, y, z);
  if (d < SPAWN_NEAR || d > SPAWN_MAX) return 0;
  if (d >= SPAWN_FAR) return 1;
  int dot = fx_mul(x - pl.x, look_x) + fx_mul(z - pl.z, look_z);
  return dot < 0;
}

/* Count currently alive creatures of a given kind. */
static int count_kind(int kind){
  int n = 0;
  for (int i = 0; i < LIFE_MAX; ++i) if (lives[i].kind == kind) n += 1;
  return n;
}

/* Allocate a free slot in the life table, or return -1 if full. */
static int life_alloc(void){
  for (int i = 0; i < LIFE_MAX; ++i){
    if (lives[i].kind == LIFE_NONE){
      struct Life* a = &lives[i];
      a->kind = LIFE_NONE;
      a->state = 0;
      a->role = 0;
      a->group = 0;
      a->x = 0;
      a->y = 0;
      a->z = 0;
      a->vx = 0;
      a->vy = 0;
      a->vz = 0;
      a->hx = 0;
      a->hy = 0;
      a->hz = 0;
      a->yaw = 0;
      a->model = -1;
      a->pose = 0;
      a->timer = 0;
      a->aux = 0;
      return i;
    }
  }
  return -1;
}

/* Find a dry, standable floor block height near prefer_y in column (bx, bz), or -1. */
static int find_dry_floor(int bx, int bz, int prefer_y, int need_h){
  if (bx < 2 || bz < 2 || bx >= WORLD_W - 2 || bz >= WORLD_W - 2) return -1;
  int mf = (int)MARCH_FLOOR(g_march[CELL(bx, bz)]);
  int tries[2];
  tries[0] = prefer_y;
  tries[1] = mf;
  for (int pass = 0; pass < 2; ++pass){
    int base = tries[pass];
    if (base < 2 || base >= WORLD_H - 4) continue;
    for (int off = 0; off <= 12; ++off){
      int dy = (off & 1) ? -((off + 1) >> 1) : (off >> 1);
      int by = base + dy;
      if (by < 2 || by >= WORLD_H - 4) continue;
      if (!solid_at(bx, by - 1, bz) || liquid_at(bx, by - 1, bz)) continue;
      int ok = 1;
      for (int h = 0; h < need_h; ++h){
        if (world_get(bx, by + h, bz) != BLOCK_AIR) ok = 0;
      }
      if (ok) return by;
    }
  }
  return -1;
}

/* Find a solid sandy floor either dry or underwater (never floating on water), or -1. */
static int find_crab_floor(int bx, int bz, int prefer_y){
  if (bx < 2 || bz < 2 || bx >= WORLD_W - 2 || bz >= WORLD_W - 2) return -1;
  int tries[2];
  tries[0] = prefer_y;
  tries[1] = (int)MARCH_FLOOR(g_march[CELL(bx, bz)]);
  for (int pass = 0; pass < 2; ++pass){
    int base = tries[pass];
    if (base < 2 || base >= WORLD_H - 4) continue;
    for (int off = 0; off <= 16; ++off){
      int dy = (off & 1) ? -((off + 1) >> 1) : (off >> 1);
      int by = base + dy;
      if (by < 2 || by >= WORLD_H - 4) continue;
      int fl = world_get(bx, by - 1, bz);
      if (fl != BLOCK_SAND && fl != BLOCK_SEABED && fl != BLOCK_CHALK && fl != BLOCK_TIDESTONE) continue;
      int above = world_get(bx, by, bz);
      if (above == BLOCK_AIR || above == BLOCK_WATER) return by;
    }
  }
  return -1;
}

/* Step a ground creature horizontally, staying out of solids and off steep drops. */
static int ground_step(struct Life* a, int dx, int dz, int half, int height, int step_up, int allow_wet){
  if (dx == 0 && dz == 0) return 1;
  int nx = a->x + dx;
  int nz = a->z + dz;
  int bx = nx >> FIX_SHIFT;
  int by = a->y >> FIX_SHIFT;
  int bz = nz >> FIX_SHIFT;
  if (bx < 2 || bz < 2 || bx >= WORLD_W - 2 || bz >= WORLD_W - 2) return 0;
  if (!allow_wet && (liquid_at(bx, by, bz) || liquid_at(bx, by - 1, bz))) return 0;
  if (liquid_at(bx, by - 1, bz)) return 0;

  if (body_fits(nx, a->y, nz, half, height)){
    if (solid_at(bx, by - 1, bz)){
      a->x = nx;
      a->z = nz;
      return 1;
    }
    /* Allow stepping down one block onto solid ground. */
    if (by > 2 && solid_at(bx, by - 2, bz) && !liquid_at(bx, by - 2, bz) && body_fits(nx, a->y - FIX_ONE, nz, half, height)){
      a->x = nx;
      a->y -= FIX_ONE;
      a->z = nz;
      return 1;
    }
    return 0;
  }

  /* Step up onto a one-block ledge when permitted (e.g. fleeing deer). */
  if (step_up && (allow_wet || !liquid_at(bx, by + 1, bz))){
    int up = (a->y & ~FIX_MASK) + FIX_ONE;
    if (body_fits(a->x, up, a->z, half, height) && body_fits(nx, up, nz, half, height) && solid_at(bx, by, bz)){
      a->x = nx;
      a->y = up;
      a->z = nz;
      return 1;
    }
  }
  return 0;
}

/* Move an airborne creature safely, bouncing gently off solid blocks or water. */
static int air_step_life(struct Life* a, int half, int height){
  int moved = 0;
  int nx = a->x + a->vx;
  int ny = a->y + a->vy;
  int nz = a->z + a->vz;
  int bx = nx >> FIX_SHIFT;
  int by = ny >> FIX_SHIFT;
  int bz = nz >> FIX_SHIFT;
  if (bx >= 2 && bz >= 2 && bx < WORLD_W - 2 && bz < WORLD_W - 2 && by >= 3 && by < WORLD_H - 3){
    if (world_get(bx, by, bz) == BLOCK_AIR && body_fits(nx, ny, nz, half, height)){
      a->x = nx;
      a->y = ny;
      a->z = nz;
      return 1;
    }
  }
  if (body_fits(a->x + a->vx, a->y, a->z, half, height) && world_get((a->x + a->vx) >> FIX_SHIFT, a->y >> FIX_SHIFT, a->z >> FIX_SHIFT) == BLOCK_AIR){
    a->x += a->vx;
    moved = 1;
  } else a->vx = -a->vx >> 1;
  if (body_fits(a->x, a->y, a->z + a->vz, half, height) && world_get(a->x >> FIX_SHIFT, a->y >> FIX_SHIFT, (a->z + a->vz) >> FIX_SHIFT) == BLOCK_AIR){
    a->z += a->vz;
    moved = 1;
  } else a->vz = -a->vz >> 1;
  if (body_fits(a->x, a->y + a->vy, a->z, half, height) && world_get(a->x >> FIX_SHIFT, (a->y + a->vy) >> FIX_SHIFT, a->z >> FIX_SHIFT) == BLOCK_AIR){
    a->y += a->vy;
    moved = 1;
  } else a->vy = -a->vy >> 1;
  return moved;
}

/* Move an aquatic creature strictly inside water blocks and clear of solids. */
static int water_step_life(struct Life* a, int half, int height){
  int nx = a->x + a->vx;
  int ny = a->y + a->vy;
  int nz = a->z + a->vz;
  int bx = nx >> FIX_SHIFT;
  int by = ny >> FIX_SHIFT;
  int bz = nz >> FIX_SHIFT;
  if (bx >= 2 && bz >= 2 && bx < WORLD_W - 2 && bz < WORLD_W - 2 && by >= 2 && by < WORLD_H - 3){
    if (world_get(bx, by, bz) == BLOCK_WATER && body_fits(nx, ny, nz, half, height)){
      a->x = nx;
      a->y = ny;
      a->z = nz;
      return 1;
    }
  }
  a->vx = -a->vx >> 1;
  a->vz = -a->vz >> 1;
  a->vy = -a->vy >> 1;
  return 0;
}

/* Pick a random out-of-sight column: behind the player (10..24) or anywhere beyond 22..37. */
static void pick_candidate_xz(int* bx, int* bz){
  int ang;
  int rad;
  if (fx_random(&g_seed, 2) == 0){
    ang = ((pl.yaw >> 4) + 2048 + fx_random(&g_seed, 1800) - 900) & ANGLE_MASK;
    rad = 10 + fx_random(&g_seed, 15);
  } else {
    ang = fx_random(&g_seed, LIFE_TURN);
    rad = 22 + fx_random(&g_seed, 16);
  }
  *bx = (pl.x >> FIX_SHIFT) + ((fx_cos(ang) * rad) >> FIX_SHIFT);
  *bz = (pl.z >> FIX_SHIFT) + ((fx_sin(ang) * rad) >> FIX_SHIFT);
}

/* Check whether a block is a woodland or meadow ground block suited to leaf deer. */
static int deer_ground(int b){
  return b == BLOCK_MOSS || b == BLOCK_MOSSROCK || b == BLOCK_GRASS || b == BLOCK_MEADOW
    || b == BLOCK_HUMUS || b == BLOCK_LOAM || b == BLOCK_OLDROOT || b == BLOCK_DIRT || b == BLOCK_MUDSTONE;
}

/* ---- Spawners ---- */

/* Spawn a herd of count leaf deer (3 in Underwood, 2 on Island) on lit ground. */
static void try_spawn_deer(int want_count, int max_total){
  if (count_kind(LIFE_DEER) + want_count > max_total) return;
  for (int attempt = 0; attempt < 5; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    if (day_at(bx, bz) < 160) continue;
    int by = find_dry_floor(bx, bz, pl.y >> FIX_SHIFT, 2);
    if (by < 2 || !deer_ground(world_get(bx, by - 1, bz))) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz)) continue;
    if (!body_fits(wx, wy, wz, 16000, 96000)) continue;

    int grp = ++next_group;
    int ox[3];
    int oz[3];
    ox[0] = 0; oz[0] = 0;
    ox[1] = 2; oz[1] = 1;
    ox[2] = -2; oz[2] = 2;
    for (int k = 0; k < want_count; ++k){
      int sx = bx + ox[k];
      int sz = bz + oz[k];
      int sy = find_dry_floor(sx, sz, by, 2);
      if (sy < 2) continue;
      int px = (sx << FIX_SHIFT) + FIX_HALF;
      int py = sy << FIX_SHIFT;
      int pz = (sz << FIX_SHIFT) + FIX_HALF;
      if (!body_fits(px, py, pz, 16000, 96000)) continue;
      int id = life_alloc();
      if (id < 0) break;
      struct Life* a = &lives[id];
      a->kind = LIFE_DEER;
      a->state = k == 0 ? DEER_LOOK : DEER_GRAZE;
      a->role = (short)k;
      a->group = (short)grp;
      a->x = px;
      a->y = py;
      a->z = pz;
      a->hx = wx;
      a->hy = wy;
      a->hz = wz;
      a->yaw = (short)fx_random(&g_seed, LIFE_TURN);
      a->model = MODEL_LEAF_DEER;
      a->pose = k == 0 ? POSE_LEAF_DEER_STAND : POSE_LEAF_DEER_GRAZE;
      a->timer = (short)(80 + fx_random(&g_seed, 160));
    }
    return;
  }
}

/* Spawn a frog on dry ground right beside water in lit Underwood. */
static void try_spawn_frog(void){
  if (count_kind(LIFE_FROG) >= 3) return;
  for (int attempt = 0; attempt < 8; ++attempt){
    int bx;
    int bz;
    if (attempt < 2 && st.world == WORLD_UNDERWOOD && dist_pl_xz(93 << FIX_SHIFT, 143 << FIX_SHIFT) < SPAWN_MAX){
      /* Underwood's garden pool sits at (92..94, 39, 142..144). */
      bx = 91 + fx_random(&g_seed, 5);
      bz = 141 + fx_random(&g_seed, 5);
    } else {
      pick_candidate_xz(&bx, &bz);
    }
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    if (day_at(bx, bz) < 160) continue;
    int by = find_dry_floor(bx, bz, pl.y >> FIX_SHIFT, 1);
    if (by < 2) continue;
    int wdx = 0;
    int wdz = 0;
    int found_w = 0;
    for (int d = 0; d < 4 && !found_w; ++d){
      for (int step = 1; step <= 2 && !found_w; ++step){
        int nx = bx + dir_x[d] * step;
        int nz = bz + dir_z[d] * step;
        if (world_get(nx, by - 1, nz) == BLOCK_WATER || world_get(nx, by, nz) == BLOCK_WATER){
          wdx = dir_x[d];
          wdz = dir_z[d];
          found_w = 1;
        }
      }
    }
    if (!found_w) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 10000, 24000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_FROG;
    a->state = FROG_SIT;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->hx = wdx;
    a->hz = wdz;
    a->yaw = (short)fx_atan2(wdz << FIX_SHIFT, wdx << FIX_SHIFT);
    a->model = MODEL_FROG;
    a->pose = POSE_FROG_SIT;
    a->timer = (short)(900 + fx_random(&g_seed, 700));
    return;
  }
}

/* Spawn a moth orbiting any burning lamp post within range (works in dark regions too). */
static void try_spawn_moth(int max_moths){
  if (count_kind(LIFE_MOTH) >= max_moths) return;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_LAMP || !t->state) continue;
    int d = dist_pl(t->x, t->y, t->z);
    if (d < (6 << FIX_SHIFT) || d > SPAWN_MAX) continue;
    /* Cap to two moths per lamp post. */
    int around = 0;
    for (int j = 0; j < LIFE_MAX; ++j){
      if (lives[j].kind == LIFE_MOTH && fx_abs(lives[j].hx - t->x) < FIX_ONE && fx_abs(lives[j].hz - t->z) < FIX_ONE) around += 1;
    }
    if (around >= 2) continue;
    int tx = t->x + FIX_HALF;
    int ty = t->y + 160000;
    int tz = t->z + FIX_HALF;
    if (!spawn_hidden(tx, ty, tz) && d < (16 << FIX_SHIFT)) continue;
    if (!body_fits(tx, ty, tz, 8000, 16000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_MOTH;
    a->x = tx;
    a->y = ty;
    a->z = tz;
    a->hx = t->x;
    a->hy = t->y + 170000;
    a->hz = t->z;
    a->aux = (short)fx_random(&g_seed, LIFE_TURN);
    a->model = MODEL_MOTH;
    a->pose = POSE_MOTH_FLY;
    a->timer = (short)(80 + fx_random(&g_seed, 120));
    return;
  }
}

/* Spawn fireflies along the dark/light edge or shaded woodland border. */
static void try_spawn_firefly(void){
  if (count_kind(LIFE_FIREFLY) >= 3) return;
  for (int attempt = 0; attempt < 5; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    int by = find_dry_floor(bx, bz, pl.y >> FIX_SHIFT, 3);
    if (by < 2) continue;
    int day = day_at(bx, bz);
    int lit = light_here(bx, by + 1, bz);
    int at_edge = (day >= 30 && day <= 195) || (day >= 160 && lit >= 24 && lit <= 145);
    if (!at_edge) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = ((by + 1) << FIX_SHIFT) + FIX_HALF;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 8000, 16000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_FIREFLY;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->hx = wx;
    a->hy = wy;
    a->hz = wz;
    a->aux = (short)fx_random(&g_seed, LIFE_TURN);
    a->model = MODEL_FIREFLIES;
    a->pose = POSE_FIREFLIES_DRIFT;
    return;
  }
}

/* Spawn a giant snail clinging slowly to a root or moss wall in lit Underwood. */
static void try_spawn_snail(void){
  if (count_kind(LIFE_SNAIL) >= 2) return;
  for (int attempt = 0; attempt < 6; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    if (day_at(bx, bz) < 160) continue;
    int by = find_dry_floor(bx, bz, pl.y >> FIX_SHIFT, 2);
    if (by < 2) continue;
    int wall_dir = -1;
    for (int d = 0; d < 4; ++d){
      int nb = world_get(bx + dir_x[d], by, bz + dir_z[d]);
      if (nb == BLOCK_OLDROOT || nb == BLOCK_ROOT || nb == BLOCK_MOSSROCK || nb == BLOCK_MUDSTONE || nb == BLOCK_DEADWOOD){
        wall_dir = d;
        break;
      }
    }
    if (wall_dir < 0 && world_get(bx, by - 1, bz) != BLOCK_OLDROOT && world_get(bx, by - 1, bz) != BLOCK_MOSS) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 14000, 36000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_SNAIL;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->aux = (short)(wall_dir >= 0 ? (wall_dir ^ 2) : fx_random(&g_seed, 4));
    a->yaw = (short)fx_atan2(dir_z[a->aux & 3] << FIX_SHIFT, dir_x[a->aux & 3] << FIX_SHIFT);
    a->model = MODEL_GIANT_SNAIL;
    a->pose = POSE_GIANT_SNAIL_CRAWL;
    return;
  }
}

/* Spawn a school of fish (9 in Still Sea, 6 in Island lagoon) strictly inside water. */
static void try_spawn_fish(int school_size, int fix_x, int fix_z){
  if (count_kind(LIFE_FISH) > 0) return;
  for (int attempt = 0; attempt < 6; ++attempt){
    int bx;
    int bz;
    if (fix_x > 0){
      bx = fix_x + fx_random(&g_seed, 11) - 5;
      bz = fix_z + fx_random(&g_seed, 11) - 5;
    } else {
      pick_candidate_xz(&bx, &bz);
    }
    if (bx < 5 || bz < 5 || bx >= WORLD_W - 5 || bz >= WORLD_W - 5) continue;
    if (fix_x == 0 && day_at(bx, bz) < 160) continue;
    int by = -1;
    int start_y = fix_x > 0 ? 27 : fx_clamp((pl.y >> FIX_SHIFT), 23, 41);
    for (int off = 0; off < 22; ++off){
      int dy = (off & 1) ? -((off + 1) >> 1) : (off >> 1);
      int y = start_y + dy;
      if (y < 5 || y >= WORLD_H - 4) continue;
      if (world_get(bx, y, bz) == BLOCK_WATER && world_get(bx, y + 1, bz) == BLOCK_WATER && world_get(bx, y - 1, bz) == BLOCK_WATER){
        by = y;
        break;
      }
    }
    if (by < 0) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = (by << FIX_SHIFT) + FIX_HALF;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz)) continue;

    int leader_id = life_alloc();
    if (leader_id < 0) return;
    int grp = ++next_group;
    int yaw0 = fx_random(&g_seed, LIFE_TURN);
    struct Life* l = &lives[leader_id];
    l->kind = LIFE_FISH;
    l->role = 0;
    l->group = (short)grp;
    l->x = wx;
    l->y = wy;
    l->z = wz;
    l->hx = fix_x > 0 ? (fix_x << FIX_SHIFT) : wx;
    l->hy = wy;
    l->hz = fix_z > 0 ? (fix_z << FIX_SHIFT) : wz;
    l->yaw = (short)yaw0;
    l->vx = (fx_cos(yaw0) * 1800) >> FIX_SHIFT;
    l->vz = (fx_sin(yaw0) * 1800) >> FIX_SHIFT;
    l->model = MODEL_FISH;
    l->pose = POSE_FISH_SWIM;
    l->aux = (short)leader_id;

    for (int k = 1; k < school_size; ++k){
      int fx = wx + ((k % 3) - 1) * 32000;
      int fy = wy + (((k / 3) - 1) * 20000);
      int fz = wz + ((k / 3) - 1) * 32000;
      if (world_get(fx >> FIX_SHIFT, fy >> FIX_SHIFT, fz >> FIX_SHIFT) != BLOCK_WATER){
        fx = wx;
        fy = wy;
        fz = wz;
      }
      int id = life_alloc();
      if (id < 0) break;
      struct Life* f = &lives[id];
      f->kind = LIFE_FISH;
      f->role = (short)k;
      f->group = (short)grp;
      f->x = fx;
      f->y = fy;
      f->z = fz;
      f->hx = l->hx;
      f->hy = l->hy;
      f->hz = l->hz;
      f->vx = l->vx;
      f->vz = l->vz;
      f->yaw = l->yaw;
      f->model = MODEL_FISH;
      f->pose = (short)(POSE_FISH_SWIM + (k & 3));
      f->aux = (short)leader_id;
    }
    return;
  }
}

/* Spawn a glowing jellyfish in deep lit water of the Still Sea. */
static void try_spawn_jelly(void){
  if (count_kind(LIFE_JELLY) >= 6) return;
  for (int attempt = 0; attempt < 8; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 5 || bz < 5 || bx >= WORLD_W - 5 || bz >= WORLD_W - 5) continue;
    if (day_at(bx, bz) < 160) continue;
    int by = -1;
    int start_y = fx_clamp(pl.y >> FIX_SHIFT, 24, 40);
    for (int off = 0; off < 16; ++off){
      int dy = (off & 1) ? -((off + 1) >> 1) : (off >> 1);
      int y = start_y + dy;
      if (y < 6 || y >= WORLD_H - 5) continue;
      if (world_get(bx, y, bz) == BLOCK_WATER && world_get(bx, y + 1, bz) == BLOCK_WATER && world_get(bx, y - 1, bz) == BLOCK_WATER){
        by = y;
        break;
      }
    }
    if (by < 0) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 14000, 44000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_JELLY;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->hy = wy;
    a->aux = (short)fx_random(&g_seed, LIFE_TURN);
    a->model = MODEL_JELLYFISH;
    a->pose = POSE_JELLYFISH_PULSE;
    return;
  }
}

/* Spawn a crab on sand or seabed (Still Sea shores/floor or Island beaches). */
static void try_spawn_crab(int max_crabs){
  if (count_kind(LIFE_CRAB) >= max_crabs) return;
  for (int attempt = 0; attempt < 6; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    if (st.world != WORLD_ISLAND && day_at(bx, bz) < 160) continue;
    int by = find_crab_floor(bx, bz, pl.y >> FIX_SHIFT);
    if (by < 2) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 12000, 24000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_CRAB;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->yaw = (short)fx_random(&g_seed, LIFE_TURN);
    a->aux = (short)(fx_random(&g_seed, 2) ? 1 : -1);
    a->timer = (short)(50 + fx_random(&g_seed, 100));
    a->model = MODEL_CRAB;
    a->pose = POSE_CRAB_WALK;
    return;
  }
}

/* Spawn a loose V of 5 long-tailed Drift birds high over a lit Drift island. */
static void try_spawn_drift_v(void){
  if (count_kind(LIFE_DRIFT_BIRD) > 0) return;
  int bx = pl.x >> FIX_SHIFT;
  int bz = pl.z >> FIX_SHIFT;
  if (day_at(bx, bz) < 160) return;
  int ang = ((pl.yaw >> 4) + 2048 + fx_random(&g_seed, 1024) - 512) & ANGLE_MASK;
  int wx = pl.x + ((fx_cos(ang) * 26) >> 0);
  int wz = pl.z + ((fx_sin(ang) * 26) >> 0);
  int wy = fx_clamp(pl.y + (10 << FIX_SHIFT), 32 << FIX_SHIFT, (WORLD_H - 8) << FIX_SHIFT);
  if (world_get(wx >> FIX_SHIFT, wy >> FIX_SHIFT, wz >> FIX_SHIFT) != BLOCK_AIR) return;
  int leader_id = life_alloc();
  if (leader_id < 0) return;
  int grp = ++next_group;
  struct Life* l = &lives[leader_id];
  l->kind = LIFE_DRIFT_BIRD;
  l->role = 0;
  l->group = (short)grp;
  l->x = wx;
  l->y = wy;
  l->z = wz;
  l->hx = pl.x;
  l->hy = wy;
  l->hz = pl.z;
  l->yaw = (short)((ang + 1024) & ANGLE_MASK);
  l->aux = (short)leader_id;
  l->model = MODEL_DRIFT_BIRD;
  l->pose = POSE_DRIFT_BIRD_FLY;

  for (int k = 1; k < 5; ++k){
    int id = life_alloc();
    if (id < 0) break;
    struct Life* b = &lives[id];
    b->kind = LIFE_DRIFT_BIRD;
    b->role = (short)k;
    b->group = (short)grp;
    b->x = wx + (k & 1 ? 1 : -1) * (k << (FIX_SHIFT + 1));
    b->y = wy + (k << 14);
    b->z = wz + (k << (FIX_SHIFT + 1));
    b->hx = pl.x;
    b->hy = wy;
    b->hz = pl.z;
    b->yaw = l->yaw;
    b->aux = (short)leader_id;
    b->model = MODEL_DRIFT_BIRD;
    b->pose = POSE_DRIFT_BIRD_FLY;
  }
}

/* Spawn a perched white bird on a rock edge (Drift) or roof/ledge (Island). */
static void try_spawn_perch_bird(int max_birds){
  if (count_kind(LIFE_PERCH_BIRD) >= max_birds) return;
  for (int attempt = 0; attempt < 8; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    if (st.world != WORLD_ISLAND && day_at(bx, bz) < 160) continue;
    int by = find_dry_floor(bx, bz, pl.y >> FIX_SHIFT, 2);
    if (by < 2) continue;
    int edge = 0;
    for (int d = 0; d < 4; ++d){
      if (!solid_at(bx + dir_x[d], by - 1, bz + dir_z[d]) && world_get(bx + dir_x[d], by, bz + dir_z[d]) == BLOCK_AIR){
        edge = 1;
        break;
      }
    }
    if (st.world == WORLD_DRIFT && !edge) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 10000, 28000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_PERCH_BIRD;
    a->state = BIRD_PERCH;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->yaw = (short)fx_random(&g_seed, LIFE_TURN);
    a->model = MODEL_WHITE_BIRD;
    a->pose = POSE_WHITE_BIRD_PERCH;
    a->timer = (short)(120 + fx_random(&g_seed, 240));
    return;
  }
}

/* Spawn a sweeping dust bot on a lit Works floor or before the Island house. */
static void try_spawn_dust_bot(int max_bots, int fix_x, int fix_z){
  if (count_kind(LIFE_DUST_BOT) >= max_bots) return;
  for (int attempt = 0; attempt < 6; ++attempt){
    int bx;
    int bz;
    if (fix_x > 0){
      bx = fix_x + fx_random(&g_seed, 7) - 3;
      bz = fix_z + fx_random(&g_seed, 7) - 3;
    } else {
      pick_candidate_xz(&bx, &bz);
    }
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    if (fix_x == 0 && day_at(bx, bz) < 160) continue;
    int by = find_dry_floor(bx, bz, fix_x > 0 ? 38 : (pl.y >> FIX_SHIFT), 2);
    if (by < 2) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = by << FIX_SHIFT;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 14000, 32000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_DUST_BOT;
    a->state = BOT_MOVE;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->hx = fix_x > 0 ? (fix_x << FIX_SHIFT) : wx;
    a->hz = fix_z > 0 ? (fix_z << FIX_SHIFT) : wz;
    a->aux = (short)fx_random(&g_seed, 4);
    a->yaw = (short)fx_atan2(dir_z[a->aux] << FIX_SHIFT, dir_x[a->aux] << FIX_SHIFT);
    a->model = MODEL_DUST_BOT;
    a->pose = POSE_DUST_BOT_DUST;
    return;
  }
}

/* Spawn a quiet lantern moth in the lit Hush or on the Island after Hush. */
static void try_spawn_lantern_moth(int max_moths){
  if (count_kind(LIFE_LANTERN_MOTH) >= max_moths) return;
  for (int attempt = 0; attempt < 5; ++attempt){
    int bx;
    int bz;
    pick_candidate_xz(&bx, &bz);
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    int by = find_dry_floor(bx, bz, pl.y >> FIX_SHIFT, 3);
    if (by < 2) continue;
    int wx = (bx << FIX_SHIFT) + FIX_HALF;
    int wy = ((by + 2) << FIX_SHIFT) + FIX_HALF;
    int wz = (bz << FIX_SHIFT) + FIX_HALF;
    if (!spawn_hidden(wx, wy, wz) || !body_fits(wx, wy, wz, 10000, 20000)) continue;
    int id = life_alloc();
    if (id < 0) return;
    struct Life* a = &lives[id];
    a->kind = LIFE_LANTERN_MOTH;
    a->x = wx;
    a->y = wy;
    a->z = wz;
    a->hx = wx;
    a->hy = wy;
    a->hz = wz;
    a->aux = (short)fx_random(&g_seed, LIFE_TURN);
    a->model = MODEL_LANTERN_MOTH;
    a->pose = POSE_LANTERN_MOTH_FLY;
    return;
  }
}

/* ---- Creature behaviours ---- */

/* Advance one leaf deer: grazing herd with lookout, 9-block alert, 6-block flee, glowcap trust. */
static void tick_deer(struct Life* a, int slot){
  int think = ((g_ticks + slot) & 7) == 0;
  if (think){
    int d = dist_pl(a->x, a->y, a->z);
    int holding_cap = st.count[st.slot] > 0 && st.kind[st.slot] == BLOCK_GLOWCAP;
    int tame_ok = still_ticks >= GLOWCAP_WAIT && holding_cap;

    if (a->state == DEER_FLEE){
      if (d > (18 << FIX_SHIFT) || a->timer <= 0){
        a->state = a->role == 0 ? DEER_LOOK : DEER_GRAZE;
        a->vx = 0;
        a->vz = 0;
        a->timer = 120;
      } else {
        int dx = a->x - pl.x;
        int dz = a->z - pl.z;
        int ang = fx_atan2(dz, dx);
        a->yaw = (short)ang;
        a->vx = (fx_cos(ang) * 4600) >> FIX_SHIFT;
        a->vz = (fx_sin(ang) * 4600) >> FIX_SHIFT;
        if (a->timer % 32 == 0) sound_at(SFX_STEP_LEAVES, a->x, a->y, a->z, 50);
      }
    } else if (a->state == DEER_APPROACH){
      if (!tame_ok || d > (20 << FIX_SHIFT)){
        a->state = DEER_LOOK;
        a->vx = 0;
        a->vz = 0;
        a->timer = 90;
      } else if (d > (2 << FIX_SHIFT) + FIX_HALF){
        int ang = fx_atan2(pl.z - a->z, pl.x - a->x);
        a->yaw = (short)ang;
        a->vx = (fx_cos(ang) * 1400) >> FIX_SHIFT;
        a->vz = (fx_sin(ang) * 1400) >> FIX_SHIFT;
      } else {
        a->vx = 0;
        a->vz = 0;
        a->yaw = (short)fx_atan2(pl.z - a->z, pl.x - a->x);
      }
    } else {
      if (d < (6 << FIX_SHIFT) && !tame_ok){
        /* Startle the whole herd together. */
        for (int i = 0; i < LIFE_MAX; ++i){
          if (lives[i].kind == LIFE_DEER && lives[i].group == a->group){
            lives[i].state = DEER_FLEE;
            lives[i].timer = 220;
          }
        }
        sound_at(SFX_STEP_LEAVES, a->x, a->y, a->z, 65);
      } else if (tame_ok && d < (16 << FIX_SHIFT) && a->role == 0){
        a->state = DEER_APPROACH;
      } else if (d < (9 << FIX_SHIFT)){
        /* Lift heads in alert across the herd. */
        for (int i = 0; i < LIFE_MAX; ++i){
          if (lives[i].kind == LIFE_DEER && lives[i].group == a->group && lives[i].state < DEER_ALERT){
            lives[i].state = DEER_ALERT;
            lives[i].vx = 0;
            lives[i].vz = 0;
          }
        }
        a->yaw = (short)fx_atan2(pl.z - a->z, pl.x - a->x);
      } else if (a->state == DEER_ALERT){
        a->state = a->role == 0 ? DEER_LOOK : DEER_GRAZE;
        a->timer = 100;
      } else {
        /* Calm herd grazing: role 0 keeps lookout; others graze and amble gently. */
        if (a->timer <= 0){
          a->timer = (short)(90 + fx_random(&g_seed, 160));
          if (a->role == 0){
            a->state = DEER_LOOK;
            a->vx = 0;
            a->vz = 0;
            a->yaw = (short)((a->yaw + fx_random(&g_seed, 1200) - 600) & ANGLE_MASK);
          } else if (fx_random(&g_seed, 3) == 0){
            int ang = fx_atan2(a->hz - a->z, a->hx - a->x) + fx_random(&g_seed, 1600) - 800;
            a->yaw = (short)(ang & ANGLE_MASK);
            a->vx = (fx_cos(a->yaw) * 1100) >> FIX_SHIFT;
            a->vz = (fx_sin(a->yaw) * 1100) >> FIX_SHIFT;
            a->state = DEER_GRAZE;
          } else {
            a->vx = 0;
            a->vz = 0;
            a->state = DEER_GRAZE;
          }
        }
      }
    }
  }

  if (a->timer > 0) a->timer -= 1;
  int moving = a->vx != 0 || a->vz != 0;
  if (moving){
    int step_up = (a->state == DEER_FLEE || a->state == DEER_APPROACH) ? 1 : 0;
    if (!ground_step(a, a->vx, a->vz, 16000, 96000, step_up, 0)){
      /* Steer around obstacle when fleeing, or stop when grazing. */
      if (a->state == DEER_FLEE){
        a->yaw = (short)((a->yaw + (slot & 1 ? 640 : -640)) & ANGLE_MASK);
        a->vx = (fx_cos(a->yaw) * 4200) >> FIX_SHIFT;
        a->vz = (fx_sin(a->yaw) * 4200) >> FIX_SHIFT;
      } else {
        a->vx = 0;
        a->vz = 0;
      }
      moving = 0;
    }
  }

  if (moving){
    int rate = a->state == DEER_FLEE ? 4 : 8;
    a->pose = (short)(POSE_LEAF_DEER_WALK + ((g_ticks / rate + slot) % POSES_LEAF_DEER_WALK));
  } else if (a->state == DEER_GRAZE){
    a->pose = (short)(POSE_LEAF_DEER_GRAZE + ((g_ticks / 24 + slot) & 1));
  } else {
    a->pose = (short)(POSE_LEAF_DEER_STAND + ((g_ticks / 30 + slot) & 1));
  }
}

/* Advance one frog: sits beside water and hops in with a quiet splash when approached. */
static void tick_frog(struct Life* a, int slot){
  if (a->state == FROG_SIT){
    a->pose = (short)(POSE_FROG_SIT + ((g_ticks / 24 + slot) & 1));
    if (a->timer > 0) a->timer -= 1;
    if (((g_ticks + slot) & 7) == 0){
      int d = dist_pl(a->x, a->y, a->z);
      if (d < (5 << FIX_SHIFT) || a->timer <= 0){
        a->state = FROG_HOP;
        a->vx = a->hx * 3400;
        a->vz = a->hz * 3400;
        a->vy = 4200;
        a->yaw = (short)fx_atan2(a->hz << FIX_SHIFT, a->hx << FIX_SHIFT);
        a->timer = 32;
      }
    }
  } else {
    a->pose = (short)(POSE_FROG_HOP + (a->vy > 0 ? 0 : 1));
    a->vy -= 360;
    int nx = a->x + a->vx;
    int ny = a->y + a->vy;
    int nz = a->z + a->vz;
    int bx = nx >> FIX_SHIFT;
    int by = ny >> FIX_SHIFT;
    int bz = nz >> FIX_SHIFT;
    if (world_get(bx, by, bz) == BLOCK_WATER || world_get(bx, by - 1, bz) == BLOCK_WATER){
      sound_at(SFX_DIVE_IN, nx, ny, nz, 55);
      for (int k = 0; k < 3; ++k){
        spark(nx, ny + 12000, nz, fx_random(&g_seed, 1600) - 800, 1400 + fx_random(&g_seed, 1200), fx_random(&g_seed, 1600) - 800, 0xEA6, 22, 0);
      }
      a->kind = LIFE_NONE;
      return;
    }
    if (body_fits(nx, ny, nz, 10000, 24000)){
      a->x = nx;
      a->y = ny;
      a->z = nz;
    } else {
      a->state = FROG_SIT;
      a->vx = 0;
      a->vy = 0;
      a->vz = 0;
      a->timer = 90;
    }
    if (--a->timer <= 0){
      a->kind = LIFE_NONE;
    }
  }
}

/* Advance one moth orbiting a burning lamp post. */
static void tick_moth(struct Life* a, int slot){
  if (((g_ticks + slot) & 7) == 0){
    a->aux = (short)((a->aux + 220 + (slot & 1 ? 40 : -30)) & ANGLE_MASK);
    int rad = 52000 + ((fx_sin((g_ticks * 11 + slot * 400) & ANGLE_MASK) * 24000) >> FIX_SHIFT);
    int tx = a->hx + ((fx_cos(a->aux) * rad) >> FIX_SHIFT);
    int ty = a->hy + ((fx_sin((a->aux * 2) & ANGLE_MASK) * 26000) >> FIX_SHIFT);
    int tz = a->hz + ((fx_sin(a->aux) * rad) >> FIX_SHIFT);
    a->vx = (tx - a->x) >> 3;
    a->vy = (ty - a->y) >> 3;
    a->vz = (tz - a->z) >> 3;
    a->yaw = (short)fx_atan2(a->vz, a->vx);
  }
  air_step_life(a, 6000, 14000);
  a->pose = (short)(POSE_MOTH_FLY + ((g_ticks / 4 + slot) % POSES_MOTH_FLY));
}

/* Whoever comes close to a cloud of fireflies is led by it: it sings, gives a little light,
 * and settles a few steps on, towards the next lamp of the wood that is dark, or, when
 * all of them burn, towards what still sleeps. Elsewhere it only sings. */
#define LEAD_NEAR (3 << FIX_SHIFT)
#define LEAD_STEP 9                  /* blocks */
#define LEAD_SPEED 7000              /* 16.16 blocks a tick, 6.4 a second */
static void firefly_leads(struct Life* a){
  struct Thing* to = NULL;
  int least = 0x7FFFFFFF;
  a->timer = 45;
  sound_at(SFX_DROP_RISE, a->x, a->y, a->z, 125);
  spark_burst(a->x, a->y, a->z, 0x5EE, 12, 2600, 5);
  pl.lamp = fx_min(pl.lamp + FIX_HALF, lamp_full());
  if (st.world != WORLD_UNDERWOOD || st.free) return;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->state || (t->kind != THING_LAMP && t->kind != THING_SUN)) continue;
    int far = fx_near_hypot(t->x - a->x, t->z - a->z) + (t->kind == THING_SUN ? 200 << FIX_SHIFT : 0);
    if (far >= least) continue;
    least = far;
    to = t;
  }
  if (!to) return;
  int far = fx_near_hypot(to->x - a->hx, to->z - a->hz) >> FIX_SHIFT;
  if (far < 4) return;
  int step = fx_min(LEAD_STEP, far - 1);
  int way = fx_atan2(to->z - a->hz, to->x - a->hx);
  for (int k = 0; k < 7; ++k){
    /* Straight on, or as little to one side as there is ground to hover over. */
    int turn = way + (k + 1) / 2 * (k & 1 ? 300 : -300) & ANGLE_MASK;
    int x = a->hx + fx_cos(turn) * step;
    int z = a->hz + fx_sin(turn) * step;
    int bx = x >> FIX_SHIFT;
    int bz = z >> FIX_SHIFT;
    if (bx < 4 || bz < 4 || bx >= WORLD_W - 4 || bz >= WORLD_W - 4) continue;
    int by = find_dry_floor(bx, bz, a->hy >> FIX_SHIFT, 3);
    if (by < 2 || fx_abs(by - (a->hy >> FIX_SHIFT)) > 7) continue;
    a->hx = x;
    a->hy = ((by + 1) << FIX_SHIFT) + FIX_HALF;
    a->hz = z;
    return;
  }
}

/* Advance one firefly cluster drifting softly at the edge of light and dark. */
static void tick_firefly(struct Life* a, int slot){
  if (a->timer > 0) a->timer -= 1;
  else if (!pl.lost && dist_pl(a->x, a->y, a->z) < LEAD_NEAR) firefly_leads(a);
  if (((g_ticks + slot) & 15) == 0){
    int ph = (g_ticks * 9 + a->aux) & ANGLE_MASK;
    int tx = a->hx + ((fx_cos(ph) * 90000) >> FIX_SHIFT);
    int ty = a->hy + ((fx_sin((ph * 2) & ANGLE_MASK) * 45000) >> FIX_SHIFT);
    int tz = a->hz + ((fx_sin(ph) * 90000) >> FIX_SHIFT);
    a->vx = fx_clamp((tx - a->x) >> 5, -LEAD_SPEED, LEAD_SPEED);
    a->vy = fx_clamp((ty - a->y) >> 5, -LEAD_SPEED, LEAD_SPEED);
    a->vz = fx_clamp((tz - a->z) >> 5, -LEAD_SPEED, LEAD_SPEED);
  }
  air_step_life(a, 6000, 14000);
  a->pose = (short)(POSE_FIREFLIES_DRIFT + ((g_ticks / 10 + slot) % POSES_FIREFLIES_DRIFT));
}

/* Advance one giant snail creeping slowly along root walls and mossy ledges. */
static void tick_snail(struct Life* a, int slot){
  if (((g_ticks + slot) & 15) == 0){
    int d = dist_pl(a->x, a->y, a->z);
    if (d < (3 << FIX_SHIFT) + FIX_HALF){
      a->state = 1;
      a->vx = 0;
      a->vz = 0;
    } else {
      a->state = 0;
      int dir = a->aux & 3;
      a->vx = dir_x[dir] * 75;
      a->vz = dir_z[dir] * 75;
      a->yaw = (short)fx_atan2(a->vz, a->vx);
    }
  }
  if (a->state){
    a->pose = POSE_GIANT_SNAIL_HIDE;
    return;
  }
  if (!ground_step(a, a->vx, a->vz, 14000, 36000, 0, 0)){
    a->aux = (short)((a->aux + 1) & 3);
    a->vx = 0;
    a->vz = 0;
  }
  a->pose = (short)(POSE_GIANT_SNAIL_CRAWL + ((g_ticks / 28 + slot) % POSES_GIANT_SNAIL_CRAWL));
}

/* Advance one fish in a coordinated school that turns together and parts around the player. */
static void tick_fish(struct Life* a, int slot){
  if (((g_ticks + slot) & 7) == 0){
    int tx;
    int ty;
    int tz;
    if (a->role == 0){
      /* Leader swims in wide smooth loops around its home water volume. */
      int ang = (a->yaw + 140 + ((fx_sin((g_ticks * 7 + a->group * 500) & ANGLE_MASK) * 160) >> FIX_SHIFT)) & ANGLE_MASK;
      int home_d = fx_near_hypot(a->x - a->hx, a->z - a->hz);
      if (home_d > (14 << FIX_SHIFT)){
        int back = fx_atan2(a->hz - a->z, a->hx - a->x);
        int diff = ((back - a->yaw + 2048) & ANGLE_MASK) - 2048;
        ang = (a->yaw + fx_clamp(diff, -260, 260)) & ANGLE_MASK;
      }
      int want_x = (fx_cos(ang) * 2000) >> FIX_SHIFT;
      int want_z = (fx_sin(ang) * 2000) >> FIX_SHIFT;
      int want_y = ((a->hy + ((fx_sin((g_ticks * 12) & ANGLE_MASK) * 40000) >> FIX_SHIFT)) - a->y) >> 4;
      a->vx += (want_x - a->vx) >> 2;
      a->vy += (want_y - a->vy) >> 3;
      a->vz += (want_z - a->vz) >> 2;
    } else {
      /* Followers trail the leader with lag so the school curves smoothly together. */
      struct Life* l = &lives[a->aux];
      if (l->kind != LIFE_FISH || l->group != a->group){
        a->role = 0;
        a->aux = (short)slot;
        return;
      }
      int side = (a->role & 1) ? 1 : -1;
      int rank = (a->role + 1) >> 1;
      int fx_c = fx_cos(l->yaw);
      int fx_s = fx_sin(l->yaw);
      tx = l->x - ((fx_c * (rank * 42000)) >> FIX_SHIFT) + ((fx_s * (side * (28000 + rank * 12000))) >> FIX_SHIFT);
      tz = l->z - ((fx_s * (rank * 42000)) >> FIX_SHIFT) - ((fx_c * (side * (28000 + rank * 12000))) >> FIX_SHIFT);
      ty = l->y + ((a->role % 3) - 1) * 22000;
      int want_x = fx_clamp((tx - a->x) >> 3, -2400, 2400);
      int want_y = fx_clamp((ty - a->y) >> 4, -900, 900);
      int want_z = fx_clamp((tz - a->z) >> 3, -2400, 2400);
      a->vx += (want_x - a->vx) >> 2;
      a->vy += (want_y - a->vy) >> 2;
      a->vz += (want_z - a->vz) >> 2;
    }

    /* Part smoothly around the player when close. */
    int dx = a->x - pl.x;
    int dy = a->y - (pl.y + FIX_ONE);
    int dz = a->z - pl.z;
    int pd = fx_near_hypot(fx_near_hypot(dx, dz), dy);
    if (pd < (4 << FIX_SHIFT) + FIX_HALF && pd > 1000){
      int push = ((5 << FIX_SHIFT) - pd) >> 6;
      a->vx += fx_mul(fx_div(dx, pd), push);
      a->vy += fx_mul(fx_div(dy, pd), push >> 1);
      a->vz += fx_mul(fx_div(dz, pd), push);
    }

    if (fx_abs(a->vx) + fx_abs(a->vz) > 120){
      a->yaw = (short)fx_atan2(a->vz, a->vx);
    }
  }

  if (!water_step_life(a, 10000, 18000)){
    a->yaw = (short)((a->yaw + 1024) & ANGLE_MASK);
  }
  a->pose = (short)(POSE_FISH_SWIM + ((g_ticks / 5 + slot) % POSES_FISH_SWIM));
}

/* Advance one glowing jellyfish rising and sinking in deep water. */
static void tick_jelly(struct Life* a, int slot){
  if (((g_ticks + slot) & 15) == 0){
    int ph = (g_ticks * 11 + a->aux) & ANGLE_MASK;
    int pulse = fx_sin(ph);
    a->vy = pulse > 0 ? (pulse >> 7) : (pulse >> 8);
    a->vx = (fx_cos((ph >> 1) & ANGLE_MASK)) >> 9;
    a->vz = (fx_sin((ph >> 1) & ANGLE_MASK)) >> 9;
  }
  water_step_life(a, 14000, 44000);
  a->pose = (short)(POSE_JELLYFISH_PULSE + ((g_ticks / 12 + slot) % POSES_JELLYFISH_PULSE));
}

/* Advance one crab walking sideways on sand and raising pincers when approached. */
static void tick_crab(struct Life* a, int slot){
  if (((g_ticks + slot) & 7) == 0){
    int d = dist_pl(a->x, a->y, a->z);
    if (d < (5 << FIX_SHIFT)){
      /* Face player and raise pincers while sidestepping slowly. */
      a->state = 1;
      a->yaw = (short)fx_atan2(pl.z - a->z, pl.x - a->x);
      int side_ang = (a->yaw + (a->aux > 0 ? 1024 : -1024)) & ANGLE_MASK;
      a->vx = (fx_cos(side_ang) * 900) >> FIX_SHIFT;
      a->vz = (fx_sin(side_ang) * 900) >> FIX_SHIFT;
    } else {
      a->state = 0;
      if (a->timer <= 0){
        a->timer = (short)(60 + fx_random(&g_seed, 120));
        if (fx_random(&g_seed, 3) == 0) a->aux = (short)-a->aux;
        if (fx_random(&g_seed, 2) == 0){
          int side_ang = (a->yaw + (a->aux > 0 ? 1024 : -1024)) & ANGLE_MASK;
          a->vx = (fx_cos(side_ang) * 1400) >> FIX_SHIFT;
          a->vz = (fx_sin(side_ang) * 1400) >> FIX_SHIFT;
        } else {
          a->vx = 0;
          a->vz = 0;
        }
      }
    }
  }
  if (a->timer > 0) a->timer -= 1;
  if (a->vx != 0 || a->vz != 0){
    if (!ground_step(a, a->vx, a->vz, 12000, 24000, 0, 1)){
      a->aux = (short)-a->aux;
      a->vx = -a->vx;
      a->vz = -a->vz;
    }
  }
  if (a->state){
    a->pose = (short)(POSE_CRAB_PINCH + ((g_ticks / 8 + slot) % POSES_CRAB_PINCH));
  } else if (a->vx != 0 || a->vz != 0){
    a->pose = (short)(POSE_CRAB_WALK + ((g_ticks / 6 + slot) % POSES_CRAB_WALK));
  } else {
    a->pose = POSE_CRAB_WALK;
  }
}

/* Advance one Drift bird in a loose V circling a rock or gliding beside the kite. */
static void tick_drift_bird(struct Life* a, int slot){
  if (((g_ticks + slot) & 7) == 0){
    if (a->role == 0){
      if (pl.glide){
        /* Escort the gliding player slightly ahead and to one side. */
        int tx = pl.x + (look_x * 11) + (look_z * 7);
        int tz = pl.z + (look_z * 11) - (look_x * 7);
        int ty = pl.y + (2 << FIX_SHIFT);
        a->vx += (fx_clamp((tx - a->x) >> 3, -5200, 5200) - a->vx) >> 2;
        a->vy += (fx_clamp((ty - a->y) >> 4, -2200, 2200) - a->vy) >> 2;
        a->vz += (fx_clamp((tz - a->z) >> 3, -5200, 5200) - a->vz) >> 2;
      } else {
        /* Circle around the player's rock at 20..26 blocks radius. */
        int orbit = (g_ticks * 4 + a->group * 300) & ANGLE_MASK;
        int tx = pl.x + ((fx_cos(orbit) * 22) << 0);
        int tz = pl.z + ((fx_sin(orbit) * 22) << 0);
        int ty = fx_clamp(pl.y + (10 << FIX_SHIFT) + ((fx_sin((orbit * 2) & ANGLE_MASK) * 3) << 0), 24 << FIX_SHIFT, (WORLD_H - 6) << FIX_SHIFT);
        a->vx += (fx_clamp((tx - a->x) >> 4, -3800, 3800) - a->vx) >> 2;
        a->vy += (fx_clamp((ty - a->y) >> 4, -1200, 1200) - a->vy) >> 2;
        a->vz += (fx_clamp((tz - a->z) >> 4, -3800, 3800) - a->vz) >> 2;
      }
      if (fx_abs(a->vx) + fx_abs(a->vz) > 200) a->yaw = (short)fx_atan2(a->vz, a->vx);
    } else {
      struct Life* l = &lives[a->aux];
      if (l->kind != LIFE_DRIFT_BIRD || l->group != a->group){
        a->role = 0;
        a->aux = (short)slot;
        return;
      }
      int side = (a->role & 1) ? 1 : -1;
      int rank = (a->role + 1) >> 1;
      int c = fx_cos(l->yaw);
      int s = fx_sin(l->yaw);
      int tx = l->x - ((c * (rank * 130000)) >> FIX_SHIFT) + ((s * (side * rank * 120000)) >> FIX_SHIFT);
      int tz = l->z - ((s * (rank * 130000)) >> FIX_SHIFT) - ((c * (side * rank * 120000)) >> FIX_SHIFT);
      int ty = l->y + rank * 18000;
      a->vx += (fx_clamp((tx - a->x) >> 3, -5400, 5400) - a->vx) >> 2;
      a->vy += (fx_clamp((ty - a->y) >> 3, -2400, 2400) - a->vy) >> 2;
      a->vz += (fx_clamp((tz - a->z) >> 3, -5400, 5400) - a->vz) >> 2;
      a->yaw = l->yaw;
    }
  }
  air_step_life(a, 14000, 22000);
  if (pl.glide || ((g_ticks + slot * 31) % 150) > 95){
    a->pose = (short)(POSE_DRIFT_BIRD_GLIDE + ((g_ticks / 16 + slot) % POSES_DRIFT_BIRD_GLIDE));
  } else {
    a->pose = (short)(POSE_DRIFT_BIRD_FLY + ((g_ticks / 6 + slot) % POSES_DRIFT_BIRD_FLY));
  }
}

/* Advance a perched white bird that takes off at 5 blocks and circles away. */
static void tick_perch_bird(struct Life* a, int slot){
  if (a->state == BIRD_PERCH){
    a->pose = (short)(POSE_WHITE_BIRD_PERCH + ((g_ticks / 26 + slot) % POSES_WHITE_BIRD_PERCH));
    if (((g_ticks + slot) & 7) == 0){
      int d = dist_pl(a->x, a->y, a->z);
      if (d < (5 << FIX_SHIFT)){
        a->state = BIRD_FLY;
        int away_ang = fx_atan2(a->z - pl.z, a->x - pl.x);
        a->yaw = (short)away_ang;
        a->vx = (fx_cos(away_ang) * 3600) >> FIX_SHIFT;
        a->vz = (fx_sin(away_ang) * 3600) >> FIX_SHIFT;
        a->vy = 1800;
        a->timer = 300;
        sound_at(SFX_MOTH_WING, a->x, a->y, a->z, 40);
      }
    }
  } else {
    if (((g_ticks + slot) & 7) == 0){
      a->yaw = (short)((a->yaw + 90) & ANGLE_MASK);
      a->vx = (fx_cos(a->yaw) * 3400) >> FIX_SHIFT;
      a->vz = (fx_sin(a->yaw) * 3400) >> FIX_SHIFT;
      a->vy = a->timer > 220 ? 1400 : ((fx_sin((g_ticks * 12) & ANGLE_MASK)) >> 9);
    }
    air_step_life(a, 10000, 22000);
    a->pose = (short)(POSE_WHITE_BIRD_FLY + ((g_ticks / 5 + slot) % POSES_WHITE_BIRD_FLY));
    if (--a->timer <= 0) a->kind = LIFE_NONE;
  }
}

/* Advance a dust bot moving in straight lines, turning at walls, waiting for player, and dusting. */
static void tick_dust_bot(struct Life* a, int slot){
  if (((g_ticks + slot) & 7) == 0){
    int dir = a->aux & 3;
    int pdx = pl.x - a->x;
    int pdz = pl.z - a->z;
    int pd = fx_near_hypot(pdx, pdz);
    int ahead = pdx * dir_x[dir] + pdz * dir_z[dir];
    if (pd < (2 << FIX_SHIFT) + FIX_HALF && fx_abs(pl.y - a->y) < (2 << FIX_SHIFT) && ahead > 0){
      a->state = BOT_WAIT;
      a->vx = 0;
      a->vz = 0;
    } else {
      a->state = BOT_MOVE;
      a->vx = dir_x[dir] * 1650;
      a->vz = dir_z[dir] * 1650;
      a->yaw = (short)fx_atan2(a->vz, a->vx);
      /* On Island, stay neatly in front of the house. */
      if (st.world == WORLD_ISLAND && fx_near_hypot(a->x - a->hx, a->z - a->hz) > (4 << FIX_SHIFT)){
        int dx = a->hx - a->x;
        int dz = a->hz - a->z;
        int nd = fx_abs(dx) > fx_abs(dz) ? (dx > 0 ? 0 : 1) : (dz > 0 ? 2 : 3);
        a->aux = (short)nd;
        a->vx = dir_x[nd] * 1650;
        a->vz = dir_z[nd] * 1650;
        a->yaw = (short)fx_atan2(a->vz, a->vx);
      }
    }
    /* Puff a small spark of dust as it cleans behind the player. */
    if (a->state == BOT_MOVE && pd < (16 << FIX_SHIFT) && (g_ticks % 24 == 0)){
      spark(a->x - dir_x[dir] * 18000, a->y + 14000, a->z - dir_z[dir] * 18000, fx_random(&g_seed, 700) - 350, 700, fx_random(&g_seed, 700) - 350, 0x89A, 26, 0);
      if (g_ticks % 96 == 0) sound_at(SFX_CLERK_STEP, a->x, a->y, a->z, 24);
    }
  }

  if (a->state == BOT_WAIT){
    a->pose = POSE_DUST_BOT_IDLE;
    return;
  }

  if (!ground_step(a, a->vx, a->vz, 14000, 32000, 0, 0)){
    /* Turn cleanly 90 degrees at walls or edges (dir 0/1 = +-x, 2/3 = +-z). */
    int dir = a->aux & 3;
    int turn = dir < 2 ? (2 + fx_random(&g_seed, 2)) : fx_random(&g_seed, 2);
    a->aux = (short)turn;
    a->vx = dir_x[a->aux] * 1650;
    a->vz = dir_z[a->aux] * 1650;
    a->yaw = (short)fx_atan2(a->vz, a->vx);
    sound_at(SFX_CLERK_CHIRP, a->x, a->y, a->z, 28);
  }
  a->pose = (short)(POSE_DUST_BOT_DUST + ((g_ticks / 6 + slot) % POSES_DUST_BOT_DUST));
}

/* Advance a lantern moth in the Hush or Island whose light slowly breathes in and out. */
static void tick_lantern_moth(struct Life* a, int slot){
  if (((g_ticks + slot) & 15) == 0){
    int ph = (g_ticks * 6 + a->aux) & ANGLE_MASK;
    int tx = a->hx + ((fx_cos(ph) * 140000) >> FIX_SHIFT);
    int ty = a->hy + ((fx_sin((ph * 2) & ANGLE_MASK) * 55000) >> FIX_SHIFT);
    int tz = a->hz + ((fx_sin(ph) * 140000) >> FIX_SHIFT);
    a->vx = (tx - a->x) >> 5;
    a->vy = (ty - a->y) >> 5;
    a->vz = (tz - a->z) >> 5;
    if (fx_abs(a->vx) + fx_abs(a->vz) > 40) a->yaw = (short)fx_atan2(a->vz, a->vx);
  }
  air_step_life(a, 10000, 20000);
  a->pose = (short)(POSE_LANTERN_MOTH_FLY + ((g_ticks / 7 + slot) % POSES_LANTERN_MOTH_FLY));
}

/* ---- World spawn dispatch ---- */

/* Run one lightweight spawn attempt appropriate to the current world and what is lit. */
static void life_spawn_step(void){
  int w = st.world;
  spawn_step += 1;
  if (st.free){
    int bright = day_at(pl.x >> FIX_SHIFT, pl.z >> FIX_SHIFT);
    if (bright >= 140){
      int k = spawn_step % 6;
      if (k == 0) try_spawn_deer(2, 3);
      else if (k == 1) try_spawn_perch_bird(4);
      else if (k == 2) try_spawn_drift_v();
      else if (k == 3) try_spawn_frog();
      else if (k == 4) try_spawn_fish(6, 0, 0);
      else try_spawn_crab(3);
    } else {
      int k = spawn_step % 3;
      if (k == 0) try_spawn_moth(4);
      else if (k == 1) try_spawn_firefly();
      else try_spawn_lantern_moth(3);
    }
    return;
  }
  if (w == WORLD_UNDERWOOD || w == WORLD_SAMPLER){
    int k = spawn_step % 5;
    if (k == 0) try_spawn_deer(3, 6);
    else if (k == 1) try_spawn_frog();
    else if (k == 2) try_spawn_moth(4);
    else if (k == 3) try_spawn_firefly();
    else try_spawn_snail();
  } else if (w == WORLD_STILL_SEA){
    int k = spawn_step % 3;
    if (k == 0) try_spawn_fish(9, 0, 0);
    else if (k == 1) try_spawn_jelly();
    else try_spawn_crab(4);
  } else if (w == WORLD_DRIFT){
    if (spawn_step & 1) try_spawn_drift_v();
    else try_spawn_perch_bird(4);
  } else if (w == WORLD_WORKS){
    try_spawn_dust_bot(6, 0, 0);
  } else if (w == WORLD_HUSH){
    if (HERE->suns & 1) try_spawn_lantern_moth(3);
  } else if (w == WORLD_ISLAND){
    int k = spawn_step % 7;
    if (k == 0 && (st.worlds[WORLD_UNDERWOOD].suns & 1)) try_spawn_deer(2, 2);
    else if (k == 1 && (st.worlds[WORLD_UNDERWOOD].suns & 1)) try_spawn_moth(2);
    else if (k == 2 && (st.worlds[WORLD_STILL_SEA].suns & 1)) try_spawn_fish(6, 50, 165);
    else if (k == 3 && (st.worlds[WORLD_STILL_SEA].suns & 1)) try_spawn_crab(2);
    else if (k == 4 && (st.worlds[WORLD_DRIFT].suns & 1)) try_spawn_perch_bird(3);
    else if (k == 5 && (st.worlds[WORLD_WORKS].suns & 1)) try_spawn_dust_bot(1, 120, 142);
    else if (k == 6 && (st.worlds[WORLD_HUSH].suns & 1)) try_spawn_lantern_moth(2);
  }
}

/* ---- Public lifecycle ---- */

/* Reset all ambient life when entering a world. */
void life_clear(void){
  for (int i = 0; i < LIFE_MAX; ++i) lives[i].kind = LIFE_NONE;
  next_group = 0;
  still_ticks = 0;
  spawn_step = 0;
}

/* Advance spawning, despawning, and staggered movement for all ambient creatures. */
void life_tick(void){
  /* Quiet worlds (unlit Island, dark Hush, hidden geodes) exit immediately. */
  if (!st.free){
    if (st.world == WORLD_HUSH && !(HERE->suns & 1)) return;
    if (st.world == WORLD_ISLAND){
      int any = (st.worlds[WORLD_UNDERWOOD].suns | st.worlds[WORLD_STILL_SEA].suns
        | st.worlds[WORLD_DRIFT].suns | st.worlds[WORLD_WORKS].suns | st.worlds[WORLD_HUSH].suns) & 1;
      if (!any) return;
    }
    if (st.world >= WORLD_EMBER) return;
  }

  /* Track player stillness for Underwood leaf-deer glowcap approach (12 s). */
  if (pl.ground && fx_abs(pl.vx) + fx_abs(pl.vz) + fx_abs(pl.vy) < 400 && pl.swing == 0){
    if (still_ticks < GLOWCAP_WAIT + 60) still_ticks += 1;
  } else {
    still_ticks = 0;
  }

  /* Run staggered spawn check (every 8 ticks while sparse, every 16 once populated). */
  int alive = 0;
  for (int i = 0; i < LIFE_MAX; ++i) if (lives[i].kind != LIFE_NONE) alive += 1;
  if ((g_ticks & (alive < 12 ? 7 : 15)) == 0) life_spawn_step();

  for (int i = 0; i < LIFE_MAX; ++i){
    struct Life* a = &lives[i];
    if (a->kind == LIFE_NONE) continue;
    if (fx_abs(a->x - pl.x) > DESPAWN_DIST || fx_abs(a->z - pl.z) > DESPAWN_DIST || dist_pl(a->x, a->y, a->z) > DESPAWN_DIST){
      a->kind = LIFE_NONE;
      continue;
    }
    if (a->kind == LIFE_DEER) tick_deer(a, i);
    else if (a->kind == LIFE_FROG) tick_frog(a, i);
    else if (a->kind == LIFE_MOTH) tick_moth(a, i);
    else if (a->kind == LIFE_FIREFLY) tick_firefly(a, i);
    else if (a->kind == LIFE_SNAIL) tick_snail(a, i);
    else if (a->kind == LIFE_FISH) tick_fish(a, i);
    else if (a->kind == LIFE_JELLY) tick_jelly(a, i);
    else if (a->kind == LIFE_CRAB) tick_crab(a, i);
    else if (a->kind == LIFE_DRIFT_BIRD) tick_drift_bird(a, i);
    else if (a->kind == LIFE_PERCH_BIRD) tick_perch_bird(a, i);
    else if (a->kind == LIFE_DUST_BOT) tick_dust_bot(a, i);
    else if (a->kind == LIFE_LANTERN_MOTH) tick_lantern_moth(a, i);
  }
}

/* Emit a soft light halo spot for glowing creatures such as fireflies, jellyfish, and lantern moths. */
static void life_halo(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* Add up to 16 visible ambient creature models to the frame while keeping headroom under DRAWN_MODELS - 12. */
void life_draw(struct Frame* f){
  int drawn = 0;
  int cap = DRAWN_MODELS - 12;
  for (int i = 0; i < LIFE_MAX; ++i){
    struct Life* a = &lives[i];
    if (a->kind == LIFE_NONE || a->model < 0) continue;
    if (drawn >= LIFE_DRAW_MAX || f->models >= cap) break;
    if (dist_pl_xz(a->x, a->z) > (56 << FIX_SHIFT)) continue;

    struct ModelDraw* m = &f->model[f->models];
    f->models += 1;
    drawn += 1;
    m->model = a->model;
    m->pose = a->pose;
    m->x = a->x;
    m->y = a->y;
    m->z = a->z;
    m->yaw = a->yaw;
    m->hue = HUE_OWN;
    m->bright = 0;

    if (a->kind == LIFE_FIREFLY){
      int p = fx_sin((g_ticks * 16 + i * 700) & ANGLE_MASK);
      if (p > -12000) life_halo(f, a->x, a->y + 18000, a->z, 10 + (p >> 13), 0x5FD, 5);
    } else if (a->kind == LIFE_JELLY){
      int p = fx_sin((g_ticks * 11 + a->aux) & ANGLE_MASK);
      life_halo(f, a->x, a->y + 28000, a->z, 20 + (p >> 12), 0xFD6, 5);
      m->bright = (short)(95 + (p >> 10));
    } else if (a->kind == LIFE_LANTERN_MOTH){
      int p = fx_sin((g_ticks * 10 + a->aux) & ANGLE_MASK);
      if (p > 0){
        int glow = 2 + (p >> 14);
        life_halo(f, a->x, a->y + 14000, a->z, 8 + (p >> 12), 0xADF, glow);
        m->bright = (short)(80 + (p >> 9));
      }
    }
  }
}
