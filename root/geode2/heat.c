/* Heat, blasts and bells (game.h).
 *
 * An ember is hot: ice beside it melts, wood and roots catch fire, and water beside it
 * boils: over it stands a column of steam, sixteen blocks high, that lifts whoever is in
 * it. What burns is ash after two seconds, and before that sets fire to some of what is
 * beside it. A charge goes off a while after it has been lit. A bell that rings is
 * answered by every bell of its pitch near enough, and brittle crystal of its pitch
 * breaks. */
#include "game.h"
#include "sand.h"
#include "plat.h"

/* ---- embers and steam ---- */

#define EMBERS_MAX 128
struct Ember {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char steam;               /* how high its column of steam is, 0 for none */
};
static struct Ember embers[EMBERS_MAX];
static int ember_count;
#define STEAM_MOST 16
#define STEAM_LIFT 7600              /* blocks a tick, 16.16 */

/* Register an ember block at (x, y, z) for periodic melting, ignition, and steam updates. */
static void ember_new(int x, int y, int z){
  if (ember_count == EMBERS_MAX) return;
  embers[ember_count].x = (unsigned char)x;
  embers[ember_count].y = (unsigned char)y;
  embers[ember_count].z = (unsigned char)z;
  embers[ember_count].steam = 0;
  ember_count += 1;
}

/* ---- fire ---- */

#define FIRES_MAX 96
struct Fire {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char time;
};
static struct Fire fires[FIRES_MAX];
static int fire_count;
#define BURN_TIME 110

/* Ignite a flammable block at (x, y, z) if it is not already burning and the fire list has room. */
static void set_fire(int x, int y, int z){
  if (fire_count == FIRES_MAX || !(g_blocks[world_get(x, y, z)].flags & BF_BURNS)) return;
  for (int i = 0; i < fire_count; ++i) if (fires[i].x == x && fires[i].y == y && fires[i].z == z) return;
  fires[fire_count].x = (unsigned char)x;
  fires[fire_count].y = (unsigned char)y;
  fires[fire_count].z = (unsigned char)z;
  fires[fire_count].time = 0;
  fire_count += 1;
  sound_at(SFX_FIRE_IGNITE, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 150);
}

/* Advance active fires, spreading to flammable neighbours halfway through and clearing burnt blocks. */
static void fire_tick(void){
  for (int i = 0; i < fire_count; ++i){
    struct Fire* f = &fires[i];
    int x = f->x;
    int y = f->y;
    int z = f->z;
    f->time += 1;
    if (f->time % 5 == 0){
      spark((x << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), (y << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), (z << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), 0, 1500, 0, f->time % 10 ? 0x28F : 0x4CF, 26, 6);
    }
    if (f->time == BURN_TIME / 2){
      for (int d = 0; d < 6; ++d) if (fx_random(&g_seed, 100) < 45) set_fire(x + dir_x[d], y + dir_y[d], z + dir_z[d]);
    }
    if (f->time < BURN_TIME) continue;
    if (g_blocks[world_get(x, y, z)].flags & BF_BURNS) set_block(x, y, z, BLOCK_AIR);
    fire_count -= 1;
    fires[i] = fires[fire_count];
    i -= 1;
  }
}

/* What an ember does to what is around it. */
static void ember_turn(struct Ember* e){
  int wet = 0;
  for (int d = 0; d < 6; ++d){
    int x = e->x + dir_x[d];
    int y = e->y + dir_y[d];
    int z = e->z + dir_z[d];
    int type = world_get(x, y, z);
    if (type == BLOCK_ICE){
      set_block(x, y, z, BLOCK_WATER);
      sound_at(SFX_ICE_MELT, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 200);
    } else if (g_blocks[type].flags & BF_BURNS) set_fire(x, y, z);
    else if (type == BLOCK_WATER || type == BLOCK_FALL) wet = 1;
  }
  int high = 0;
  if (wet) while (high < STEAM_MOST && !(g_blocks[world_get(e->x, e->y + 1 + high, e->z)].flags & BF_SOLID)) high += 1;
  if (high && !e->steam) sound_at(SFX_STEAM, e->x << FIX_SHIFT, e->y << FIX_SHIFT, e->z << FIX_SHIFT, 230);
  e->steam = (unsigned char)high;
}

int steam_lift(int x, int y, int z){
  for (int i = 0; i < ember_count; ++i){
    struct Ember* e = &embers[i];
    if (!e->steam) continue;
    int dx = x - (e->x << FIX_SHIFT) - FIX_HALF;
    int dz = z - (e->z << FIX_SHIFT) - FIX_HALF;
    if (fx_abs(dx) > 62000 || fx_abs(dz) > 62000) continue;
    int up = y - (e->y << FIX_SHIFT);
    if (up > 0 && up < (e->steam + 1) << FIX_SHIFT) return STEAM_LIFT;
  }
  return 0;
}

/* Update tracked embers on a staggered cadence, pruning removed ones and emitting steam sparks. */
static void ember_tick(void){
  for (int i = 0; i < ember_count; ++i){
    struct Ember* e = &embers[i];
    if (world_get(e->x, e->y, e->z) != BLOCK_EMBER){
      ember_count -= 1;
      embers[i] = embers[ember_count];
      i -= 1;
      continue;
    }
    if ((g_ticks + i * 7) % 20 == 0) ember_turn(e);
    if (e->steam && g_ticks % 3 == 0){
      int far = fx_near_hypot((e->x << FIX_SHIFT) - pl.x, (e->z << FIX_SHIFT) - pl.z);
      if (far < 40 << FIX_SHIFT){
        spark((e->x << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), ((e->y + 1) << FIX_SHIFT) + fx_random(&g_seed, e->steam << FIX_SHIFT), (e->z << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), 0, 5000, 0, 0xCCC, 30, 2);
      }
    }
  }
}

/* ---- charges ---- */

#define CHARGES_MAX 32
static struct Fire charges[CHARGES_MAX];
static int charge_count;
#define FUSE 80
#define BLAST_RADIUS 3

void blast_light(int x, int y, int z){
  if (charge_count == CHARGES_MAX || world_get(x, y, z) != BLOCK_BLAST) return;
  for (int i = 0; i < charge_count; ++i) if (charges[i].x == x && charges[i].y == y && charges[i].z == z) return;
  charges[charge_count].x = (unsigned char)x;
  charges[charge_count].y = (unsigned char)y;
  charges[charge_count].z = (unsigned char)z;
  charges[charge_count].time = 0;
  charge_count += 1;
}

/* Everything softer than old stone within the radius goes. */
static void explode(int cx, int cy, int cz){
  int x0 = cx << FIX_SHIFT;
  int y0 = cy << FIX_SHIFT;
  int z0 = cz << FIX_SHIFT;
  edit_begin();
  for (int y = -BLAST_RADIUS; y <= BLAST_RADIUS; ++y){
    for (int z = -BLAST_RADIUS; z <= BLAST_RADIUS; ++z){
      for (int x = -BLAST_RADIUS; x <= BLAST_RADIUS; ++x){
        if (x * x + y * y + z * z > BLAST_RADIUS * BLAST_RADIUS + 2) continue;
        int type = world_get(cx + x, cy + y, cz + z);
        int dig = g_blocks[type].dig;
        if (type == BLOCK_AIR || dig == DIG_NONE || dig >= DIG_HARD) continue;
        if (type == BLOCK_BLAST && (x || y || z)){
          blast_light(cx + x, cy + y, cz + z);
          continue;
        }
        set_block(cx + x, cy + y, cz + z, BLOCK_AIR);
      }
    }
  }
  edit_end();
  sound_at(SFX_BLAST, x0, y0, z0, 255);
  spark_burst(x0 + FIX_HALF, y0 + FIX_HALF, z0 + FIX_HALF, 0x4BF, 60, 14000, 8);
  spark_burst(x0 + FIX_HALF, y0 + FIX_HALF, z0 + FIX_HALF, 0x555, 40, 9000, 0);
  noise(x0, y0, z0, 255);
  g_quake = 50;
  int far = fx_near_hypot(fx_near_hypot(pl.x - x0, pl.z - z0), pl.y + FIX_ONE - y0);
  if (far < 6 << FIX_SHIFT && !(sand_on && power(HEART_RED))) player_hurt((6 << FIX_SHIFT) - far, x0, z0, 15000);
}

/* Count down lit blast charges with sparks and detonate each once its fuse expires. */
static void charge_tick(void){
  for (int i = 0; i < charge_count; ++i){
    struct Fire* c = &charges[i];
    c->time += 1;
    if (c->time % 4 == 0) spark((c->x << FIX_SHIFT) + FIX_HALF, (c->y << FIX_SHIFT) + FIX_ONE, (c->z << FIX_SHIFT) + FIX_HALF, fx_random(&g_seed, 2000) - 1000, 2500, fx_random(&g_seed, 2000) - 1000, 0x6EF, 14, 6);
    if (c->time < FUSE) continue;
    int x = c->x;
    int y = c->y;
    int z = c->z;
    charge_count -= 1;
    charges[i] = charges[charge_count];
    i -= 1;
    if (world_get(x, y, z) == BLOCK_BLAST) explode(x, y, z);
  }
}

/* ---- bells ---- */

#define RINGS_MAX 48
struct Ring {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char state;               /* 1: is to ring in `time` ticks; 2: has rung, and is quiet for so long */
  short time;
  short pitch;
};
static struct Ring rings[RINGS_MAX];
#define ANSWER_TIME 30
#define QUIET_TIME 75
#define ANSWER_REACH 16
#define BREAK_REACH 10

/* Return the active bell ring entry at (x, y, z), or NULL if that bell is idle. */
static struct Ring* ring_at(int x, int y, int z){
  for (int i = 0; i < RINGS_MAX; ++i) if (rings[i].state && rings[i].x == x && rings[i].y == y && rings[i].z == z) return &rings[i];
  return NULL;
}

/* Schedule or update a bell's pending echo (state 1) or post-ring quiet period (state 2). */
static void ring_note(int x, int y, int z, int state, int time, int pitch){
  struct Ring* r = ring_at(x, y, z);
  for (int i = 0; i < RINGS_MAX && !r; ++i) if (!rings[i].state) r = &rings[i];
  if (!r) return;
  r->x = (unsigned char)x;
  r->y = (unsigned char)y;
  r->z = (unsigned char)z;
  r->state = (unsigned char)state;
  r->time = (short)time;
  r->pitch = (short)pitch;
}

void bell_ring(int x, int y, int z){
  int pitch = world_get(x, y, z) - BLOCK_BELL0;
  int fx = (x << FIX_SHIFT) + FIX_HALF;
  int fy = (y << FIX_SHIFT) + FIX_HALF;
  int fz = (z << FIX_SHIFT) + FIX_HALF;
  if (pitch < 0 || pitch > 7) return;
  struct Ring* mine = ring_at(x, y, z);
  if (mine && mine->state == 2 && mine->time > QUIET_TIME - 12) return;
  sound_at(SFX_BELL_0 + pitch, fx, fy, fz, 255);
  spark_burst(fx, fy, fz, 0xF8D, 20, 4200, 5);
  ring_note(x, y, z, 2, QUIET_TIME, pitch);
  noise(fx, fy, fz, 255);
  /* Who answers, and what breaks. */
  int broke = 0;
  for (int by = y - ANSWER_REACH; by <= y + ANSWER_REACH; ++by){
    if (by < 1 || by >= WORLD_H) continue;
    for (int bz = z - ANSWER_REACH; bz <= z + ANSWER_REACH; ++bz){
      if (bz < 0 || bz >= WORLD_W) continue;
      for (int bx = x - ANSWER_REACH; bx <= x + ANSWER_REACH; ++bx){
        if (bx < 0 || bx >= WORLD_W) continue;
        int type = VOX(bx, by, bz);
        if (type < BLOCK_BELL0 || type > BLOCK_BRITTLE3) continue;
        int far = (bx - x) * (bx - x) + (by - y) * (by - y) + (bz - z) * (bz - z);
        if (type == BLOCK_BELL0 + pitch && far && far <= ANSWER_REACH * ANSWER_REACH){
          if (!ring_at(bx, by, bz)) ring_note(bx, by, bz, 1, ANSWER_TIME, pitch);
        } else if (type >= BLOCK_BRITTLE0 && type - BLOCK_BRITTLE0 == pitch && far <= BREAK_REACH * BREAK_REACH){
          set_block(bx, by, bz, BLOCK_AIR);
          spark_burst((bx << FIX_SHIFT) + FIX_HALF, (by << FIX_SHIFT) + FIX_HALF, (bz << FIX_SHIFT) + FIX_HALF, 0xF9C, 8, 5000, 4);
          if (broke++ < 2) sound_at(SFX_BRITTLE_BREAK, bx << FIX_SHIFT, by << FIX_SHIFT, bz << FIX_SHIFT, 220);
        }
      }
    }
  }
  world_bell(pitch, x, y, z);
}

/* Tick scheduled bell echoes and quiet timers, firing delayed sympathetic rings when due. */
static void bell_tick(void){
  for (int i = 0; i < RINGS_MAX; ++i){
    struct Ring* r = &rings[i];
    if (!r->state) continue;
    r->time -= 1;
    if (r->time > 0) continue;
    int state = r->state;
    r->state = 0;
    if (state == 1 && world_get(r->x, r->y, r->z) == BLOCK_BELL0 + r->pitch) bell_ring(r->x, r->y, r->z);
  }
}

/* ---- all of it ---- */

void heat_clear(void){
  ember_count = 0;
  fire_count = 0;
  charge_count = 0;
  for (int i = 0; i < RINGS_MAX; ++i) rings[i].state = 0;
}

/* Fires and charges, when a tile goes or the window moves. */
static int fires_out(struct Fire* list, int count, int x0, int z0){
  for (int i = 0; i < count; ++i){
    if (list[i].x < x0 || list[i].z < z0 || list[i].x >= x0 + TILE_CELLS || list[i].z >= z0 + TILE_CELLS) continue;
    count -= 1;
    list[i] = list[count];
    i -= 1;
  }
  return count;
}

static void fires_shift(struct Fire* list, int count, int dx, int dz){
  for (int i = 0; i < count; ++i){
    list[i].x = (unsigned char)(list[i].x - dx);
    list[i].z = (unsigned char)(list[i].z - dz);
  }
}

void heat_tile_out(int x0, int z0){
  for (int i = 0; i < ember_count; ++i){
    struct Ember* e = &embers[i];
    if (e->x < x0 || e->z < z0 || e->x >= x0 + TILE_CELLS || e->z >= z0 + TILE_CELLS) continue;
    ember_count -= 1;
    embers[i] = embers[ember_count];
    i -= 1;
  }
  fire_count = fires_out(fires, fire_count, x0, z0);
  charge_count = fires_out(charges, charge_count, x0, z0);
  for (int i = 0; i < RINGS_MAX; ++i){
    struct Ring* r = &rings[i];
    if (r->x >= x0 && r->z >= z0 && r->x < x0 + TILE_CELLS && r->z < z0 + TILE_CELLS) r->state = 0;
  }
}

void heat_shift(int dx, int dz){
  for (int i = 0; i < ember_count; ++i){
    embers[i].x = (unsigned char)(embers[i].x - dx);
    embers[i].z = (unsigned char)(embers[i].z - dz);
  }
  fires_shift(fires, fire_count, dx, dz);
  fires_shift(charges, charge_count, dx, dz);
  for (int i = 0; i < RINGS_MAX; ++i){
    rings[i].x = (unsigned char)(rings[i].x - dx);
    rings[i].z = (unsigned char)(rings[i].z - dz);
  }
}

void heat_changed(int x, int y, int z, int type){
  if (type == BLOCK_EMBER) ember_new(x, y, z);
}

void heat_tick(void){
  ember_tick();
  fire_tick();
  charge_tick();
  bell_tick();
}
