/* Circuits (game.h): blocks that carry current, and what it drives.
 *
 * Every tenth of a second is a step. First it is found out what gives current: sparks,
 * switches that are on, plates that something stands on, eyes that see light, wheels in
 * running water, inverters over a wire that has none. From there it spreads through all
 * wires that touch. Then everything takes its new state from the current as it was found,
 * all at the same time; so an inverter answers one step after its input, and one that is
 * fed from its own output blinks.
 *
 * Parts are kept in a list with a table from places to entries. A gate that is open is a
 * part without a block. (After the first GEODE's circuits, by Claude Fable 5.2.) */
#include "game.h"
#include "sand.h"

#define PARTS_MAX 1536
#define SLOTS 4096
#define KIND_WIRE 1
#define KIND_SWITCH 2
#define KIND_PLATE 3
#define KIND_EYE 4
#define KIND_INVERTER 5
#define KIND_LAMP 6
#define KIND_SPARK 7
#define KIND_WHEEL 8
#define KIND_GATE 9
#define KIND_MOVER 10
#define KIND_DRILL 11
#define KIND_FAN 12
#define KIND_BELL 13
#define KIND_BLAST 14
struct Part {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char kind;
  unsigned char on;                  /* gives current, or has it, or is open */
  unsigned char next;
  unsigned char dir;                 /* where a mover, a drill or a fan looks */
  unsigned char timer;
};
static struct Part parts[PARTS_MAX];
static int part_count;
static short slot[SLOTS];            /* number of a part + 1; 0 free */
static int stale;                    /* the table has to be made anew */
static short queue[PARTS_MAX];
static int planted = 4;              /* where the next part looks */
#define STEP 6                       /* ticks */
#define PUSH_MOST 6
#define EYE_LIGHT 140
#define WIND_REACH 12

/* The kind of part that a block is, and whether it is one that is on. */
static int kind_of(int type, int* on){
  *on = 0;
  if (type == BLOCK_WIRE_ON || type == BLOCK_SWITCH_ON || type == BLOCK_PLATE_ON || type == BLOCK_EYE_ON || type == BLOCK_INVERTER_ON || type == BLOCK_LAMP_ON){
    *on = 1;
    type -= 1;
  }
  if (type == BLOCK_WIRE) return KIND_WIRE;
  if (type == BLOCK_SWITCH) return KIND_SWITCH;
  if (type == BLOCK_PLATE) return KIND_PLATE;
  if (type == BLOCK_EYE) return KIND_EYE;
  if (type == BLOCK_INVERTER) return KIND_INVERTER;
  if (type == BLOCK_LAMP) return KIND_LAMP;
  if (type == BLOCK_SPARK) return KIND_SPARK;
  if (type == BLOCK_WHEEL) return KIND_WHEEL;
  if (type == BLOCK_GATE) return KIND_GATE;
  if (type == BLOCK_MOVER || type == BLOCK_MOVER_OUT) return KIND_MOVER;
  if (type == BLOCK_DRILL) return KIND_DRILL;
  if (type == BLOCK_FAN) return KIND_FAN;
  if (type >= BLOCK_BELL0 && type <= BLOCK_BELL7) return KIND_BELL;
  if (type == BLOCK_BLAST) return KIND_BLAST;
  return 0;
}

static unsigned hash_of(int x, int y, int z){ return ((unsigned)(x | z << 8 | y << 16) * 2654435761u) >> 20; }

/* The part at a place, or -1. */
static int find(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0) return -1;
  if (stale){
    for (int i = 0; i < SLOTS; ++i) slot[i] = 0;
    for (int i = 0; i < part_count; ++i){
      unsigned h = hash_of(parts[i].x, parts[i].y, parts[i].z);
      while (slot[h]) h = (h + 1) & (SLOTS - 1);
      slot[h] = (short)(i + 1);
    }
    stale = 0;
  }
  unsigned h = hash_of(x, y, z);
  while (slot[h]){
    struct Part* p = &parts[slot[h] - 1];
    if (p->x == x && p->y == y && p->z == z) return slot[h] - 1;
    h = (h + 1) & (SLOTS - 1);
  }
  return -1;
}

void circuit_clear(void){
  part_count = 0;
  stale = 1;
}

void circuit_look(int dir){ planted = dir; }

void circuit_changed(int x, int y, int z, int type){
  int on;
  int kind = kind_of(type, &on);
  int at = find(x, y, z);
  if (at >= 0){
    struct Part* p = &parts[at];
    if (p->kind == kind) return;                                      /* the same in another state */
    if (p->kind == KIND_GATE && p->on && type == BLOCK_AIR) return;   /* an open gate */
    part_count -= 1;
    parts[at] = parts[part_count];
    stale = 1;
  }
  if (!kind || part_count == PARTS_MAX) return;
  struct Part* p = &parts[part_count];
  part_count += 1;
  p->x = (unsigned char)x;
  p->y = (unsigned char)y;
  p->z = (unsigned char)z;
  p->kind = (unsigned char)kind;
  p->on = (unsigned char)on;
  p->next = (unsigned char)on;
  p->dir = (unsigned char)planted;
  p->timer = 0;
  stale = 1;
  if (sand_on && kind >= KIND_MOVER && kind <= KIND_FAN){
    unsigned words[1];
    words[0] = (unsigned)planted;
    keep_note(win_x + x, y, win_z + z, NOTE_PART, words, 1);
  }
}

void circuit_tile_part(int x, int y, int z, int type){
  int before = planted;
  unsigned words[KEEP_WORDS];
  if (keep_noted(win_x + x, y, win_z + z, NOTE_PART, words)) planted = (int)(words[0] % 6);
  circuit_changed(x, y, z, type);
  planted = before;
}

void circuit_tile_out(int x0, int z0){
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    if (p->x < x0 || p->z < z0 || p->x >= x0 + TILE_CELLS || p->z >= z0 + TILE_CELLS) continue;
    part_count -= 1;
    parts[i] = parts[part_count];
    i -= 1;
    stale = 1;
  }
}

void circuit_shift(int dx, int dz){
  for (int i = 0; i < part_count; ++i){
    parts[i].x = (unsigned char)(parts[i].x - dx);
    parts[i].z = (unsigned char)(parts[i].z - dz);
  }
  stale = 1;
}

void circuit_dir(int x, int y, int z, int dir){
  int at = find(x, y, z);
  if (at >= 0) parts[at].dir = (unsigned char)dir;
}

/* Running water beside a wheel. */
static int turned(struct Part* p){
  for (int d = 0; d < 6; ++d) if (water_runs(p->x + dir_x[d], p->y + dir_y[d], p->z + dir_z[d])) return 1;
  return 0;
}

int circuit_touched(int x, int y, int z){
  int at = find(x, y, z);
  return at >= 0 && (parts[at].kind == KIND_BELL || parts[at].kind == KIND_SWITCH || parts[at].kind == KIND_WHEEL);
}

int circuit_toggle(int x, int y, int z){
  int at = find(x, y, z);
  if (at < 0) return 0;
  struct Part* p = &parts[at];
  if (p->kind == KIND_BELL){
    bell_ring(x, y, z);
    return 1;
  }
  if (p->kind == KIND_WHEEL && !turned(p)){
    /* By hand it goes a little way round and stops, and shows what it waits for. */
    int mx = (x << FIX_SHIFT) + FIX_HALF;
    int mz = (z << FIX_SHIFT) + FIX_HALF;
    sound_at(SFX_WHEEL_TURN, mx, y << FIX_SHIFT, mz, 120);
    for (int i = 0; i < 5; ++i) spark(mx, ((y + 2) << FIX_SHIFT) + i * 52000, mz, 0, -5200, 0, i & 1 ? 0xFFE : 0xFB5, 38 + i * 9, 8);
    return 1;
  }
  if (p->kind != KIND_SWITCH) return 0;
  p->on = (unsigned char)!p->on;
  set_block(x, y, z, p->on ? BLOCK_SWITCH_ON : BLOCK_SWITCH);
  sound_at(SFX_SWITCH, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 200);
  return 1;
}

/* Something with weight stands on a plate: the player, a creature, a block. */
static int pressed(struct Part* p){
  int above = world_get(p->x, p->y + 1, p->z);
  if (g_blocks[above].flags & BF_SOLID) return 1;
  int x = p->x << FIX_SHIFT;
  int y = (p->y + 1) << FIX_SHIFT;
  int z = p->z << FIX_SHIFT;
  if (pl.x + BODY_HALF > x && pl.x - BODY_HALF < x + FIX_ONE && pl.z + BODY_HALF > z && pl.z - BODY_HALF < z + FIX_ONE && fx_abs(pl.y - y) < FIX_ONE / 4) return 1;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_CLERK && t->kind != THING_GNAWER && t->kind != THING_STILL) continue;
    if (t->x >> FIX_SHIFT == p->x && t->z >> FIX_SHIFT == p->z && fx_abs(t->y - y) < FIX_ONE / 2) return 1;
  }
  return 0;
}

/* Light falls on an eye. */
static int sees(struct Part* p){
  for (int d = 0; d < 6; ++d) if (light_here(p->x + dir_x[d], p->y + dir_y[d], p->z + dir_z[d]) >= EYE_LIGHT) return 1;
  int dx = fx_abs((p->x << FIX_SHIFT) + FIX_HALF - pl.x);
  int dy = fx_abs((p->y << FIX_SHIFT) + FIX_HALF - pl.y - EYE_HEIGHT);
  int dz = fx_abs((p->z << FIX_SHIFT) + FIX_HALF - pl.z);
  return pl.lamp > 3 << FIX_SHIFT && fx_near_hypot(fx_near_hypot(dx, dz), dy) < 5 << FIX_SHIFT;
}

/* Whether part `at`, which lies in direction d from another, gives that one current. */
static int gives(int at, int d){
  if (at < 0) return 0;
  struct Part* p = &parts[at];
  if (p->kind == KIND_INVERTER && d == 4) return 0;                   /* its underside takes */
  if (p->kind == KIND_WIRE || p->kind == KIND_SWITCH || p->kind == KIND_PLATE || p->kind == KIND_EYE || p->kind == KIND_INVERTER ||
      p->kind == KIND_SPARK || p->kind == KIND_WHEEL) return p->on;
  return 0;
}

/* Does anything beside a part give it current? */
static int fed(struct Part* p){
  for (int d = 0; d < 6; ++d) if (gives(find(p->x + dir_x[d], p->y + dir_y[d], p->z + dir_z[d]), d)) return 1;
  return 0;
}

/* Is there a wire beside it at all? */
static int wired(struct Part* p){
  for (int d = 0; d < 6; ++d){
    int n = find(p->x + dir_x[d], p->y + dir_y[d], p->z + dir_z[d]);
    if (n >= 0 && parts[n].kind == KIND_WIRE) return 1;
  }
  return 0;
}

/* The player or a thing stands in a cell. */
static int somebody_in(int x, int y, int z){
  int bx = x << FIX_SHIFT;
  int by = y << FIX_SHIFT;
  int bz = z << FIX_SHIFT;
  return pl.x + BODY_HALF > bx && pl.x - BODY_HALF < bx + FIX_ONE && pl.z + BODY_HALF > bz && pl.z - BODY_HALF < bz + FIX_ONE && pl.y + BODY_HEIGHT > by && pl.y < by + FIX_ONE;
}

/* The same structural material resists a blast, a drill and a ram.
 * In the sandbox (st.free) hard blocks can be moved and cut all the same. */
static int fixed_part(int type){
  int dig = g_blocks[type].dig;
  return dig == DIG_SHELL || dig == DIG_NONE || (dig == DIG_HARD && !st.free);
}

/* A mover's arm goes out: what stands before it goes on by one, up to PUSH_MOST blocks. */
static void push_on(struct Part* p){
  int dx = dir_x[p->dir];
  int dy = dir_y[p->dir];
  int dz = dir_z[p->dir];
  int n = 1;
  while (n <= PUSH_MOST + 1){
    int type = world_get(p->x + dx * n, p->y + dy * n, p->z + dz * n);
    if (!(g_blocks[type].flags & BF_SOLID)) break;
    if (fixed_part(type)) return;
    n += 1;
  }
  if (n > PUSH_MOST + 1) return;
  if (somebody_in(p->x + dx * n, p->y + dy * n, p->z + dz * n)){
    if (dy < 0 || !body_fits(pl.x + dx * FIX_ONE, pl.y + dy * FIX_ONE, pl.z + dz * FIX_ONE, BODY_HALF, BODY_HEIGHT)) return;
    pl.x += dx * FIX_ONE;
    pl.y += dy * FIX_ONE;
    pl.z += dz * FIX_ONE;
  }
  for (int i = n; i > 1; --i) set_block(p->x + dx * i, p->y + dy * i, p->z + dz * i, world_get(p->x + dx * (i - 1), p->y + dy * (i - 1), p->z + dz * (i - 1)));
  set_block(p->x + dx, p->y + dy, p->z + dz, BLOCK_MOVER_HEAD);
  /* One that has nothing left to push is not to be heard across half a world. */
  sound_at(SFX_MOVER, p->x << FIX_SHIFT, p->y << FIX_SHIFT, p->z << FIX_SHIFT, n > 1 ? 230 : 100);
}

/* And back. */
static void pull_back(struct Part* p){
  int x = p->x + dir_x[p->dir];
  int y = p->y + dir_y[p->dir];
  int z = p->z + dir_z[p->dir];
  if (world_get(x, y, z) == BLOCK_MOVER_HEAD) set_block(x, y, z, BLOCK_AIR);
}

/* A powered bit takes the solid block touching its front face. */
static void drill(struct Part* p){
  int x = p->x + dir_x[p->dir];
  int y = p->y + dir_y[p->dir];
  int z = p->z + dir_z[p->dir];
  int type = world_get(x, y, z);
  if (!(g_blocks[type].flags & BF_SOLID) || fixed_part(type)) return;
  set_block(x, y, z, BLOCK_AIR);
  /* In the sandbox what it cuts lies there for whoever comes by. */
  if (sand_on && g_blocks[type].gives) loot((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, g_blocks[type].gives, 1);
  sound_at(SFX_DRILL, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 230);
  spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, 0x577, 10, 3000, 0);
}

/* Sound a gate from its lower corner. The other cells of the same
 * panel used to play dozens of identical impacts on a single tick. */
static void gate_sound(int effect, int x, int y, int z){
  for (int d = 1; d < 6; d += 2){
    int n = find(x + dir_x[d], y + dir_y[d], z + dir_z[d]);
    if (n >= 0 && parts[n].kind == KIND_GATE) return;
  }
  sound_at(effect, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 160);
}

/* A step of all parts. */
static void step(void){
  int queued = 0;
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    p->next = p->on;
    if (p->kind == KIND_WIRE) p->on = 0;
    else if (p->kind == KIND_PLATE) p->on = (unsigned char)pressed(p);
    else if (p->kind == KIND_EYE) p->on = (unsigned char)sees(p);
    else if (p->kind == KIND_WHEEL) p->on = (unsigned char)turned(p);
    else if (p->kind == KIND_SPARK) p->on = 1;
  }
  /* The current spreads through the wires. */
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    if (p->kind == KIND_WIRE && fed(p) && !p->on){
      p->on = 1;
      queue[queued++] = (short)i;
    }
  }
  for (int head = 0; head < queued; ++head){
    struct Part* p = &parts[queue[head]];
    for (int d = 0; d < 6; ++d){
      int n = find(p->x + dir_x[d], p->y + dir_y[d], p->z + dir_z[d]);
      if (n >= 0 && parts[n].kind == KIND_WIRE && !parts[n].on){
        parts[n].on = 1;
        queue[queued++] = (short)n;
      }
    }
  }
  /* New states of what takes it. Before that `next` holds what a part was. */
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    int was = p->next;
    int now = p->on;
    if (p->kind == KIND_INVERTER){
      int under = find(p->x, p->y - 1, p->z);
      now = !gives(under, 5);
    } else if (p->kind >= KIND_LAMP && p->kind != KIND_SPARK && p->kind != KIND_WHEEL){
      now = fed(p);
      if (p->kind == KIND_FAN && !wired(p)) now = 1;
    }
    p->next = (unsigned char)now;
    p->timer = (unsigned char)(was != now ? 1 : 0);                   /* it has changed in this step */
  }
  /* A gate opens if any of those it touches has current: the state goes round. */
  for (int round = 0; round < 8; ++round){
    int more = 0;
    for (int i = 0; i < part_count; ++i){
      struct Part* p = &parts[i];
      if (p->kind != KIND_GATE || p->next) continue;
      for (int d = 0; d < 6 && !p->next; ++d){
        int n = find(p->x + dir_x[d], p->y + dir_y[d], p->z + dir_z[d]);
        if (n >= 0 && parts[n].kind == KIND_GATE && parts[n].next){
          p->next = 1;
          more = 1;
        }
      }
    }
    if (!more) break;
  }
  /* Show it, and do it. The list may grow and shrink while blocks move, so each part is
   * looked at once more by its place. */
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    int was = p->on;
    int now = p->next;
    int x = p->x;
    int y = p->y;
    int z = p->z;
    int here = world_get(x, y, z);
    int ignored;
    p->on = (unsigned char)now;
    if (p->kind == KIND_WIRE || p->kind == KIND_PLATE || p->kind == KIND_EYE || p->kind == KIND_INVERTER || p->kind == KIND_LAMP){
      int off = here;
      if (kind_of(here, &ignored) != p->kind) continue;
      if (ignored) off = here - 1;
      if (here != off + now){
        set_passing(x, y, z, off + now);
        if (p->kind == KIND_PLATE) sound_at(now ? SFX_PLATE_DOWN : SFX_PLATE_UP, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 200);
        if (p->kind == KIND_LAMP && now) sound_at(SFX_LAMP_ON, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 90);
        if (p->kind == KIND_WIRE && now) world_current(x, y, z);
      }
    } else if (p->kind == KIND_GATE){
      if (now && here == BLOCK_GATE){
        set_passing(x, y, z, BLOCK_AIR);
        if (!was) gate_sound(SFX_GATE_OPEN, x, y, z);
      } else if (!now && here == BLOCK_AIR){
        if (somebody_in(x, y, z)) p->on = 1;
        else {
          set_passing(x, y, z, BLOCK_GATE);
          if (was) gate_sound(SFX_GATE_CLOSE, x, y, z);
        }
      }
    } else if (p->kind == KIND_MOVER){
      if (now && !was) push_on(p);
      if (!now && was) pull_back(p);
    } else if (p->kind == KIND_DRILL){
      if (now && g_ticks % (STEP * 10) < STEP) drill(p);
    } else if (p->kind == KIND_BELL){
      if (now && !was) bell_ring(x, y, z);
    } else if (p->kind == KIND_BLAST){
      if (now) blast_light(x, y, z);
    }
  }
}

void circuit_tick(void){
  if (g_ticks % STEP == 0 && part_count) step();
}

/* What the fans blow on at a place: a push along each axis. */
void circuit_wind(int x, int y, int z, int* push_x, int* push_y, int* push_z){
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    if (p->kind != KIND_FAN || !p->on) continue;
    int dx = x - (p->x << FIX_SHIFT) - FIX_HALF;
    int dy = y - (p->y << FIX_SHIFT) - FIX_HALF;
    int dz = z - (p->z << FIX_SHIFT) - FIX_HALF;
    int along = dx * dir_x[p->dir] + dy * dir_y[p->dir] + dz * dir_z[p->dir];
    if (along < 0 || along > WIND_REACH << FIX_SHIFT) continue;
    int off = fx_near_hypot(fx_near_hypot(dx * (dir_x[p->dir] == 0), dy * (dir_y[p->dir] == 0)), dz * (dir_z[p->dir] == 0));
    if (off > 95000) continue;
    int force = 420 - (along >> 12);
    *push_x += dir_x[p->dir] * force;
    *push_y += dir_y[p->dir] * force;
    *push_z += dir_z[p->dir] * force;
  }
}
