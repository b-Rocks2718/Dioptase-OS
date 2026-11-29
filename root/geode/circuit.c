#include "game.h"

/*
 * Circuits: blocks that carry a signal, so that logic can be built in the
 * world. Only the game process runs them; their effects reach the render
 * workers as ordinary block edits.
 *
 * Parts, and the rules a step applies:
 *   switch    a source of power while it is on. The player flips it.
 *   wire      powered when a chain of touching wires (the six faces) leads
 *             to a source. A source powers the wires touching it, except
 *             that an inverter does not power the wire under it.
 *   inverter  a source that is on unless the block under it is powered: a
 *             powered wire, or a switch or inverter that is on. Its input
 *             is below, its output on its other five faces.
 *   lamp      lit when it touches a powered wire or a source that is on
 *             (other than an inverter standing on it).
 * A blast charge touching a powered wire has its fuse lit.
 *
 * A step works out every wire's power from the sources as they are, then
 * every inverter's and lamp's new state from that power, and only then
 * changes them. So an inverter answers one step after its input, which is
 * what makes feedback well defined: an inverter over a wire fed from its
 * own output blinks, and two cross-coupled NOR gates hold a bit.
 *
 * The parts are kept in a list with a hash index from position to list
 * entry, both maintained from the block edits (circuit_changed) rather than
 * by searching the world.
 */

#define PARTS_MAX 1024
#define SLOTS 2048                  /* hash slots: twice PARTS_MAX, a power of two */

#define KIND_WIRE 0
#define KIND_SWITCH 1
#define KIND_LAMP 2
#define KIND_INVERTER 3

/* Blocks out to which a lit lamp's light reaches: the level it emits. */
#define LAMP_REACH LAMP_LIGHT
/* Lamps changed in one step are relit as one box of columns unless they are
 * spread wider than this; then each gets its own. */
#define RELIGHT_BOX_MAX 48

/* A block that takes part in circuits (a switch, wire, inverter, or lamp)
 * and where it is. Its state lives beside the list, in part_on. */
struct Part {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char kind;
};

static struct Part parts[PARTS_MAX];
static int part_count;
/* A switch's or inverter's state, a wire's power, a lamp's light. */
static unsigned char part_on[PARTS_MAX];
static unsigned char part_next[PARTS_MAX];
/* slot[h] is a part's index plus one, or 0 for an empty slot. Rebuilt from
 * the list when `index_stale` is set, so removing a part needs no deletion
 * from an open-addressed table. */
static short slot[SLOTS];
static int index_stale;
static short queue[PARTS_MAX];
static int overflowed;

/* The six neighbors, down first: an inverter treats that one differently. */
static int side_x[6] = {0, 0, 1, -1, 0, 0};
static int side_y[6] = {-1, 1, 0, 0, 0, 0};
static int side_z[6] = {0, 0, 0, 0, 1, -1};
#define SIDE_DOWN 0
#define SIDE_UP 1

/* Whether a block type is a circuit part, and which. */
static int kind_of(int type){
  return type >= BLOCK_WIRE && type <= BLOCK_INVERTER_ON ? (type - BLOCK_WIRE) >> 1 : -1;
}

/* The slot a position's search starts at. */
static unsigned hash(int x, int y, int z){
  return ((unsigned)(x * 73 + z * 151 + y * 211) * 2654435761u) >> 21;       /* 11 bits: SLOTS */
}

/* Rebuild the position index from the list of parts. */
static void index_parts(void){
  for (int i = 0; i < SLOTS; ++i) slot[i] = 0;
  for (int i = 0; i < part_count; ++i){
    unsigned h = hash(parts[i].x, parts[i].y, parts[i].z);
    while (slot[h] != 0) h = (h + 1) & (SLOTS - 1);
    slot[h] = (short)(i + 1);
  }
  index_stale = 0;
}

/* The part at (x, y, z), or -1. */
static int find(int x, int y, int z){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y >= WORLD_H) return -1;
  if (index_stale) index_parts();
  unsigned h = hash(x, y, z);
  while (slot[h] != 0){
    struct Part* p = &parts[slot[h] - 1];
    if (p->x == x && p->y == y && p->z == z) return slot[h] - 1;
    h = (h + 1) & (SLOTS - 1);
  }
  return -1;
}

void circuit_reset(void){
  part_count = 0;
  overflowed = 0;
  index_stale = 1;
}

int circuit_overflowed(void){
  int was = overflowed;
  overflowed = 0;
  return was;
}

void circuit_changed(int x, int y, int z, int type){
  int kind = kind_of(type);
  int at = find(x, y, z);
  if (at >= 0){
    if (parts[at].kind == kind) return;             /* the same part in its other state */
    part_count -= 1;
    parts[at] = parts[part_count];
    part_on[at] = part_on[part_count];
    index_stale = 1;
  }
  if (kind < 0) return;
  if (part_count >= PARTS_MAX){
    /* The block stays in the world but takes no part in any circuit. */
    overflowed = 1;
    return;
  }
  parts[part_count].x = (unsigned char)x;
  parts[part_count].y = (unsigned char)y;
  parts[part_count].z = (unsigned char)z;
  parts[part_count].kind = (unsigned char)kind;
  part_on[part_count] = (unsigned char)((type - BLOCK_WIRE) & 1);
  part_count += 1;
  index_stale = 1;
}

void circuit_scan(void){
  circuit_reset();
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned char* column = &VOX(x, 0, z);
      for (int y = 0; y < WORLD_H; ++y){
        if (kind_of(column[y]) >= 0) circuit_changed(x, y, z, column[y]);
      }
    }
  }
}

int circuit_toggle(int x, int y, int z){
  int at = find(x, y, z);
  if (at < 0 || parts[at].kind != KIND_SWITCH) return 0;
  part_on[at] = (unsigned char)!part_on[at];
  edit_set(x, y, z, part_on[at] ? BLOCK_SWITCH_ON : BLOCK_SWITCH);
  return 1;
}

/* Whether part `at`, as a neighbor on side `side` of another part, gives
 * that part power. */
static int powers(int at, int side){
  if (at < 0) return 0;
  int kind = parts[at].kind;
  if (kind == KIND_LAMP) return 0;
  /* An inverter's underside is its input, not an output. */
  if (kind == KIND_INVERTER && side == SIDE_UP) return 0;
  return part_on[at];
}

void circuit_tick(void){
  if (part_count == 0) return;
  /* Power: clear the wires, then flood out from every source that is on. */
  int queued = 0;
  for (int i = 0; i < part_count; ++i){
    if (parts[i].kind == KIND_WIRE) part_on[i] = 0;
  }
  for (int i = 0; i < part_count; ++i){
    int kind = parts[i].kind;
    if ((kind != KIND_SWITCH && kind != KIND_INVERTER) || !part_on[i]) continue;
    for (int s = kind == KIND_INVERTER ? SIDE_UP : SIDE_DOWN; s < 6; ++s){
      int n = find(parts[i].x + side_x[s], parts[i].y + side_y[s], parts[i].z + side_z[s]);
      if (n >= 0 && parts[n].kind == KIND_WIRE && !part_on[n]){
        part_on[n] = 1;
        queue[queued] = (short)n;
        queued += 1;
      }
    }
  }
  for (int head = 0; head < queued; ++head){
    int i = queue[head];
    for (int s = 0; s < 6; ++s){
      int n = find(parts[i].x + side_x[s], parts[i].y + side_y[s], parts[i].z + side_z[s]);
      if (n >= 0 && parts[n].kind == KIND_WIRE && !part_on[n]){
        part_on[n] = 1;
        queue[queued] = (short)n;
        queued += 1;
      }
    }
  }

  /* New states, all from the power just found. */
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    int next = part_on[i];
    if (p->kind == KIND_INVERTER){
      next = !powers(find(p->x, p->y - 1, p->z), SIDE_DOWN);
    } else if (p->kind == KIND_LAMP){
      next = 0;
      for (int s = 0; s < 6 && !next; ++s){
        next = powers(find(p->x + side_x[s], p->y + side_y[s], p->z + side_z[s]), s);
      }
    }
    part_next[i] = (unsigned char)next;
  }

  /* Show them. Only a lamp changes the light around it. */
  int lamps = 0;
  int x0 = WORLD_W;
  int z0 = WORLD_W;
  int x1 = -1;
  int z1 = -1;
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    part_on[i] = part_next[i];
    int type = BLOCK_WIRE + p->kind * 2 + part_on[i];
    if (world_get(p->x, p->y, p->z) == type) continue;
    edit_set(p->x, p->y, p->z, type);
    if (p->kind != KIND_LAMP) continue;
    lamps += 1;
    if (p->x < x0) x0 = p->x;
    if (p->x > x1) x1 = p->x;
    if (p->z < z0) z0 = p->z;
    if (p->z > z1) z1 = p->z;
  }
  if (lamps > 0 && x1 - x0 <= RELIGHT_BOX_MAX && z1 - z0 <= RELIGHT_BOX_MAX){
    edit_relight(x0 - LAMP_REACH, z0 - LAMP_REACH, x1 + LAMP_REACH, z1 + LAMP_REACH);
  } else if (lamps > 0){
    /* Too spread out for one box: relight around every lamp. A lamp whose
     * block already matched was skipped above, so relight them all. */
    for (int i = 0; i < part_count; ++i){
      struct Part* p = &parts[i];
      if (p->kind != KIND_LAMP) continue;
      edit_relight(p->x - LAMP_REACH, p->z - LAMP_REACH, p->x + LAMP_REACH, p->z + LAMP_REACH);
    }
  }

  /* A powered wire sets off the blast charges it touches. */
  for (int i = 0; i < part_count; ++i){
    struct Part* p = &parts[i];
    if (p->kind != KIND_WIRE || !part_on[i]) continue;
    for (int s = 0; s < 6; ++s){
      int x = p->x + side_x[s];
      int y = p->y + side_y[s];
      int z = p->z + side_z[s];
      if (world_get(x, y, z) == BLOCK_BLAST) blast_ignite(x, y, z);
    }
  }
}
