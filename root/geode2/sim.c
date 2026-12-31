/* Living blocks (game.h): seeds and their roots, glowcaps, what falls. Water, current and
 * heat have files of their own; from here they are told of every change.
 *
 * Every block that does something of its own accord has an entry in a list, made when
 * it is put into the world and taken out when it goes. The list is gone through a part
 * with every tick. A block's place in the world is the truth; an entry whose block is
 * no longer there is dropped when its turn comes. */
#include "game.h"
#include "air.h"
#include "sand.h"

int dir_x[6] = {1, -1, 0, 0, 0, 0};
int dir_y[6] = {0, 0, 0, 0, 1, -1};
int dir_z[6] = {0, 0, 1, -1, 0, 0};

#define LIVE_MAX 2048
struct Live {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char type;                /* what it was made for; 0: a free place */
  short timer;
  short dir;                         /* of a seed */
  short length;                      /* of its root */
  short dark;                        /* ticks without light */
};
static struct Live live[LIVE_MAX];
static int live_count;               /* places used */
static int planted_dir = 4;          /* where the next seed points */

#define ROOT_MAX 12
#define ROOT_REACHES 26              /* the longest, where a sun draws it */
#define ROOT_PACE 7                  /* ticks for a block of root */
#define SPROUT_TIME 70               /* ticks a seed that was just planted takes to wake: time to step on it */
#define DARK_TIME 120                /* ticks a root waits in the dark */
#define GROW_LIGHT 24                /* of 0..255: what a seed needs */
#define CAP_TIME 3600                /* ticks until a glowcap that was eaten shines again */
#define FALL_PACE 4                  /* ticks for a block that falls by one */

/* A new entry, or NULL if there are too many. */
static struct Live* live_new(int x, int y, int z, int type){
  int i = 0;
  while (i < live_count && live[i].type) i += 1;
  if (i == LIVE_MAX) return NULL;
  if (i == live_count) live_count += 1;
  struct Live* l = &live[i];
  l->x = (unsigned char)x;
  l->y = (unsigned char)y;
  l->z = (unsigned char)z;
  l->type = (unsigned char)type;
  l->timer = 0;
  l->dir = 4;
  l->length = 0;
  l->dark = 0;
  return l;
}

/* The entry for a block at a place, or NULL. */
static struct Live* live_at(int x, int y, int z, int type){
  for (int i = 0; i < live_count; ++i){
    struct Live* l = &live[i];
    if (l->type == type && l->x == x && l->y == y && l->z == z) return l;
  }
  return NULL;
}

void sim_clear(void){ live_count = 0; }

/* Seeds, as the file has them: x | z << 8 | y << 16 | dir << 24 | length of the root << 27.
 * The root itself is no change of the world, but whoever saves on top of one is to find it
 * under their feet again. */
static unsigned planted[512];
static int planted_count;

int sim_seeds_out(unsigned* out, int most){
  int n = 0;
  for (int i = 0; i < live_count && n < most; ++i){
    struct Live* l = &live[i];
    if (l->type == BLOCK_SEED) out[n++] = (unsigned)(l->x | l->z << 8 | l->y << 16) | (unsigned)l->dir << 24 | (unsigned)l->length << 27;
  }
  return n;
}

void sim_seeds_in(unsigned* in, int count){
  planted_count = 0;
  for (int i = 0; i < count && i < 512; ++i) planted[planted_count++] = in[i];
}

int light_here(int x, int y, int z){
  int bright = 0;
  if (x >= 0 && z >= 0 && y >= 0 && x < WORLD_W && z < WORLD_W && y < WORLD_H){
    int cell = CELL(x, z);
    int lite = g_lite[(cell << COLUMN_SHIFT) + y];
    if (!(lite & LITE_BLOCKED)){
      int glow = g_lighting->glow[LITE_GLOW(lite) * 2];
      int sun = g_lighting->sun[LITE_SUN(lite)] * g_day[cell] >> 8;
      bright = glow > sun ? glow + (sun >> 1) : sun + (glow >> 1);
    }
  }
  return bright > 255 ? 255 : bright;
}

/* Whether a seed at a place has the light it needs, in the cell before it. */
static int seed_lit(int x, int y, int z){
  if (light_here(x, y, z) >= GROW_LIGHT) return 1;
  if (pl.lamp < FIX_ONE || pl.lost) return 0;
  /* Three quarters of the lamp's radius. */
  int dx = fx_abs((x << FIX_SHIFT) + FIX_HALF - pl.x) >> 8;
  int dy = fx_abs((y << FIX_SHIFT) + FIX_HALF - pl.y - EYE_HEIGHT) >> 8;
  int dz = fx_abs((z << FIX_SHIFT) + FIX_HALF - pl.z) >> 8;
  int reach = (pl.lamp >> 2) * 3 >> 8;
  return dx < reach && dy < reach && dz < reach && dx * dx + dy * dy + dz * dz < reach * reach;
}

/* Can a root grow into a block of this kind? */
static int gives_way(int type){
  return type == BLOCK_AIR || type == BLOCK_WATER || type == BLOCK_FALL || type == BLOCK_FERN || type == BLOCK_KELP;
}

/* The player stands where a root wants to grow: it takes them along. 0 if it cannot. */
static int push_player(int x, int y, int z, int dir){
  int bx = x << FIX_SHIFT;
  int by = y << FIX_SHIFT;
  int bz = z << FIX_SHIFT;
  if (pl.x + BODY_HALF <= bx || pl.x - BODY_HALF >= bx + FIX_ONE || pl.z + BODY_HALF <= bz || pl.z - BODY_HALF >= bz + FIX_ONE ||
      pl.y + BODY_HEIGHT <= by || pl.y >= by + FIX_ONE) return 1;
  int to_x = dir_x[dir] > 0 ? bx + FIX_ONE + BODY_HALF + 64 : dir_x[dir] < 0 ? bx - BODY_HALF - 64 : pl.x;
  int to_z = dir_z[dir] > 0 ? bz + FIX_ONE + BODY_HALF + 64 : dir_z[dir] < 0 ? bz - BODY_HALF - 64 : pl.z;
  int to_y = dir_y[dir] > 0 ? by + FIX_ONE : pl.y;
  if (dir_y[dir] < 0) return 0;
  if (!body_fits(to_x, to_y, to_z, BODY_HALF, BODY_HEIGHT)) return 0;
  if (to_y > pl.y){
    pl.eye -= to_y - pl.y;
    pl.vy = fx_max(pl.vy, 0);
    pl.ground = 1;
  }
  pl.x = to_x;
  pl.y = to_y;
  pl.z = to_z;
  return 1;
}

/* In the endless world: where a seed points and how long its root is, for when it comes back. */
static void note_seed(struct Live* l){
  unsigned words[2];
  words[0] = (unsigned)l->dir;
  words[1] = (unsigned)l->length;
  keep_note(win_x + l->x, l->y, win_z + l->z, NOTE_SEED, words, 2);
}

/* A seed's turn, every ROOT_PACE ticks. */
static void seed_turn(struct Live* l){
  int dx = dir_x[l->dir];
  int dy = dir_y[l->dir];
  int dz = dir_z[l->dir];
  int here = world_get(l->x, l->y, l->z) == BLOCK_SEED;
  /* Something has cut the root: what is beyond goes. */
  for (int i = 1; i <= l->length; ++i){
    if (world_get(l->x + dx * i, l->y + dy * i, l->z + dz * i) == BLOCK_ROOT) continue;
    for (int k = i + 1; k <= l->length; ++k){
      if (world_get(l->x + dx * k, l->y + dy * k, l->z + dz * k) == BLOCK_ROOT) set_passing(l->x + dx * k, l->y + dy * k, l->z + dz * k, BLOCK_AIR);
    }
    l->length = (short)(i - 1);
    if (sand_on && here) note_seed(l);
    break;
  }
  if (here && seed_lit(l->x + dx, l->y + dy, l->z + dz)){
    l->dark = 0;
    if (l->timer < SPROUT_TIME){
      l->timer += ROOT_PACE;
      spark((l->x << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), (l->y << FIX_SHIFT) + FIX_ONE, (l->z << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE), 0, 500, 0, 0x6EB, 24, 4);
      return;
    }
    if (l->length >= ROOT_MAX && !(l->length < ROOT_REACHES && l->dir == DIR_UP && world_root_longs(l->x, l->y, l->z))) return;
    int x = l->x + dx * (l->length + 1);
    int y = l->y + dy * (l->length + 1);
    int z = l->z + dz * (l->length + 1);
    if (!gives_way(world_get(x, y, z)) || y >= WORLD_H - 2 || !push_player(x, y, z, l->dir)) return;
    if (l->length % 3 == 0) sound_at(SFX_ROOT_GROW, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 200);
    l->length += 1;
    if (sand_on) note_seed(l);
    set_passing(x, y, z, BLOCK_ROOT);
    world_root(x, y, z);
    return;
  }
  l->dark += ROOT_PACE;
  if (here && l->dark < DARK_TIME) return;
  if (l->length > 0){
    int x = l->x + dx * l->length;
    int y = l->y + dy * l->length;
    int z = l->z + dz * l->length;
    if (l->length % 4 == 0) sound_at(SFX_ROOT_RETRACT, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 150);
    l->length -= 1;
    if (sand_on && here) note_seed(l);
    set_passing(x, y, z, BLOCK_AIR);
  } else if (!here) l->type = 0;
}

/* The roots of seeds that are gone draw back at once instead of block by block: for a test that
 * wants to see the world at rest. */
void sim_settle(void){
  for (int i = 0; i < live_count; ++i){
    struct Live* l = &live[i];
    if (l->type != BLOCK_SEED || world_get(l->x, l->y, l->z) == BLOCK_SEED) continue;
    while (l->type) seed_turn(l);
  }
}

/* A loose block falls by one if there is nothing under it. */
static void fall_turn(struct Live* l){
  int type = world_get(l->x, l->y, l->z);
  int below = l->y > 0 ? world_get(l->x, l->y - 1, l->z) : BLOCK_RIND_BLACK;
  if (!(g_blocks[type].flags & BF_LOOSE) || (g_blocks[below].flags & BF_SOLID)){
    l->type = 0;
    return;
  }
  set_block(l->x, l->y, l->z, BLOCK_AIR);
  l->y -= 1;
  if (l->y == 0) l->type = 0;
  else set_block(l->x, l->y, l->z, type);
}

void sim_seed(int x, int y, int z, int dir){
  planted_dir = dir;
  set_block(x, y, z, BLOCK_SEED);
  planted_dir = 4;
}

void sim_pod(int x, int y, int z, int dir){
  if (world_get(x, y, z) != BLOCK_AIR) return;
  if (fx_abs(pl.x - (x * FIX_ONE + FIX_HALF)) < FIX_ONE &&
      fx_abs(pl.z - (z * FIX_ONE + FIX_HALF)) < FIX_ONE &&
      fx_abs(pl.y - y * FIX_ONE) < 2 * FIX_ONE) return;
  sim_seed(x, y, z, dir);
}

void sim_eat(int x, int y, int z){
  if (world_get(x, y, z) == BLOCK_GLOWCAP) set_passing(x, y, z, BLOCK_GLOWCAP_OUT);
}

/* A block that lives has come into the world. */
static void begin_life(int x, int y, int z, int type){
  if (type == BLOCK_SEED){
    struct Live* l = live_new(x, y, z, type);
    if (l) l->dir = (short)planted_dir;
    if (l && sand_on) note_seed(l);
  } else if (type == BLOCK_GLOWCAP_OUT) live_new(x, y, z, type);
}

/* Is there anything loose at a place that has lost its hold? */
static void check_loose(int x, int y, int z){
  if (y < 1 || y >= WORLD_H) return;
  int type = world_get(x, y, z);
  if (!(g_blocks[type].flags & BF_LOOSE)) return;
  if (g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) return;
  if (!live_at(x, y, z, BLOCK_SAND)) live_new(x, y, z, BLOCK_SAND);
}

/* The hall needs the old material before the living blocks react. */
void world_changed(int x, int y, int z, int before);

void sim_changed(int x, int y, int z, int before){
  world_changed(x, y, z, before);
  int now = world_get(x, y, z);
  if (before == BLOCK_GLOWCAP_OUT){
    struct Live* l = live_at(x, y, z, before);
    if (l) l->type = 0;
  }
  if (g_blocks[now].flags & BF_LIVE) begin_life(x, y, z, now);
  water_changed(x, y, z);
  circuit_changed(x, y, z, now);
  heat_changed(x, y, z, now);
  check_loose(x, y, z);
  check_loose(x, y + 1, z);
}

/* A root stands again as it stood when the game was saved. If its light has gone it draws
 * back as any other does. */
static void root_back(struct Live* l, int length){
  while (l->length < length){
    int x = l->x + dir_x[l->dir] * (l->length + 1);
    int y = l->y + dir_y[l->dir] * (l->length + 1);
    int z = l->z + dir_z[l->dir] * (l->length + 1);
    if (!gives_way(world_get(x, y, z)) || y < 0 || y >= WORLD_H - 2) return;
    set_passing(x, y, z, BLOCK_ROOT);
    l->length += 1;
  }
}

void sim_find(void){
  sim_clear();
  water_clear();
  circuit_clear();
  heat_clear();
  for (int piece = 0; piece < FOUND_PIECES; ++piece){
    int* found = g_found + piece * FOUND_MAX;
    for (int i = 0; i < g_found_count[piece]; ++i){
      int x = found[i] & 255;
      int z = found[i] >> 8 & 255;
      int y = found[i] >> 16;
      int type = VOX(x, y, z);
      int flags = g_blocks[type].flags;
      if (!(flags & (BF_LIVE | BF_PART))) continue;
      begin_life(x, y, z, type);
      heat_changed(x, y, z, type);
      if (flags & BF_PART) circuit_changed(x, y, z, type);
      if (type == BLOCK_SPRING) water_changed(x, y, z);
    }
  }
  /* Seeds that have been here for long wake at once. */
  for (int i = 0; i < live_count; ++i) if (live[i].type == BLOCK_SEED) live[i].timer = SPROUT_TIME;
  /* The ones that were planted before the player came say where they point. */
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    if (m->kind != MARK_SEED) continue;
    struct Live* l = live_at(m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT, BLOCK_SEED);
    if (l) l->dir = (short)(m->p[0] % 6);
    circuit_dir(m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT, m->p[0] % 6);
  }
  /* Those the player has planted are remembered, with their roots. */
  for (int i = 0; i < planted_count; ++i){
    unsigned p = planted[i];
    struct Live* l = live_at((int)(p & 255), (int)(p >> 16) & 255, (int)(p >> 8) & 255, BLOCK_SEED);
    if (!l) continue;
    l->dir = (short)((p >> 24 & 7) % 6);
    root_back(l, (int)(p >> 27));
  }
}

/* ---- tiles of the endless world ---- */

/* Is a place in the tile that begins there? */
#define IN_TILE(px, pz, x0, z0) ((px) >= (x0) && (pz) >= (z0) && (px) < (x0) + TILE_CELLS && (pz) < (z0) + TILE_CELLS)

void sim_tile_in(int slot, int x0, int z0){
  for (int part = 0; part < TILE_FOUND_PARTS; ++part){
    int* found = TILE_FOUND(slot, part);
    int count = g_found_count[slot * TILE_FOUND_PARTS + part];
    for (int i = 0; i < count; ++i){
      int x = x0 + (found[i] & 255);
      int z = z0 + (found[i] >> 8 & 255);
      int y = found[i] >> 16;
      int type = VOX(x, y, z);
      int flags = g_blocks[type].flags;
      unsigned words[KEEP_WORDS];
      if (!(flags & (BF_LIVE | BF_PART))) continue;
      if (type == BLOCK_SEED){
        struct Live* l = live_new(x, y, z, type);
        if (!l) continue;
        l->timer = SPROUT_TIME;
        if (!keep_noted(win_x + x, y, win_z + z, NOTE_SEED, words)) continue;
        l->dir = (short)(words[0] % 6);
        root_back(l, (int)words[1]);
        continue;
      }
      if (type == BLOCK_GLOWCAP_OUT) live_new(x, y, z, type);
      heat_changed(x, y, z, type);
      if (flags & BF_PART) circuit_tile_part(x, y, z, type);
      if (type == BLOCK_SPRING) water_changed(x, y, z);
    }
  }
  water_tile_in(x0, z0);
}

void sim_tile_out(int x0, int z0){
  for (int i = 0; i < live_count; ++i){
    struct Live* l = &live[i];
    if (!l->type || !IN_TILE(l->x, l->z, x0, z0)) continue;
    if (l->type == BLOCK_SEED){
      note_seed(l);
      /* What of its root is in other tiles draws back at once: nobody would ever take it away. */
      for (int k = 1; k <= l->length; ++k){
        int x = l->x + dir_x[l->dir] * k;
        int y = l->y + dir_y[l->dir] * k;
        int z = l->z + dir_z[l->dir] * k;
        if (!IN_TILE(x, z, x0, z0) && world_get(x, y, z) == BLOCK_ROOT) set_passing(x, y, z, BLOCK_AIR);
      }
    }
    l->type = 0;
  }
  water_tile_out(x0, z0);
  circuit_tile_out(x0, z0);
  heat_tile_out(x0, z0);
}

void sim_shift(int dx, int dz){
  for (int i = 0; i < live_count; ++i){
    live[i].x = (unsigned char)(live[i].x - dx);
    live[i].z = (unsigned char)(live[i].z - dz);
  }
  water_shift(dx, dz);
  circuit_shift(dx, dz);
  heat_shift(dx, dz);
}

void sim_tick(void){
  water_tick();
  circuit_tick();
  heat_tick();
  int turn = g_ticks % ROOT_PACE;
  for (int i = 0; i < live_count; ++i){
    struct Live* l = &live[i];
    if (l->type == BLOCK_SEED){
      if (i % ROOT_PACE == turn) seed_turn(l);
    } else if (l->type == BLOCK_SAND){
      l->timer += 1;
      if (l->timer >= FALL_PACE){
        l->timer = 0;
        fall_turn(l);
      }
    } else if (l->type == BLOCK_GLOWCAP_OUT){
      l->timer += 1;
      if (l->timer >= CAP_TIME) set_passing(l->x, l->y, l->z, BLOCK_GLOWCAP);
    }
  }
}
