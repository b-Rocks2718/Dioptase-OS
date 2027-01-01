/* Fixtures (sand.h): blocks that are not cubes, but models at a place: torches, chests,
 * doors, flowers, crops. In the world they are blocks like others, so they are dug, saved and
 * made by the land like others; the rays that draw the world do not see them.
 *
 * Every tile has a list of those that stand in it, made when it comes up and kept up to date
 * with every block that changes. From the lists come what is drawn, near ones first, and what
 * grows: the lists are gone through once in GROW_ROUND ticks. */
#include "game.h"
#include "sand.h"
#include "plat.h"
#include "models.h"

#define TILES 64
#define IN_TILE 320                  /* fixtures in one tile; more are not seen */
#define LIST_WORDS 20480             /* TILES * IN_TILE */
/* cx | cz << 5 | y << 10 | type << 17 | dir << 25 | variant << 27.
 * Local column and height, front (first four of dir_*), then the variety. */
static unsigned* lists;              /* LIST_WORDS of them, from the first fixture on */
static short counts[TILES];
#define FIX_CX(e) ((int)((e) & 31))
#define FIX_CZ(e) ((int)((e) >> 5 & 31))
#define FIX_Y(e) ((int)((e) >> 10 & 127))
#define FIX_TYPE(e) ((int)((e) >> 17 & 255))
#define FIX_DIR(e) ((int)((e) >> 25 & 3))

/* ---- the lists ---- */

/* The list of the tile that a column of the window belongs to. */
static int slot_of(int x, int z){ return (TILE_OF(win_x + x) & 7) + (TILE_OF(win_z + z) & 7) * 8; }

/* Does it matter which way one of these looks? That is noted with the place (keep.h). */
static int has_front(int type){ return type == BLOCK_CHEST || type == BLOCK_KILN || type == BLOCK_BENCH || type == BLOCK_ANVIL || type == BLOCK_BED; }

static int is_shape(int type){ return g_blocks[type].flags & BF_SHAPE; }

/* Choose a permanent variety when the tile arrives. Calling terra_biome for each
 * stem on every frame would keep rebuilding the terrain cache. */
static unsigned variety(int type, int X, int Z){
  if (type != BLOCK_FLOWERS && type != BLOCK_TUFT && type != BLOCK_TOADSTOOL &&
      type != BLOCK_CROP_YOUNG && type != BLOCK_CROP_RIPE && type != BLOCK_URN) return 0;
  unsigned h = (unsigned)X * 374761393u + (unsigned)Z * 668265263u;
  h ^= h >> 15;
  if (type == BLOCK_CROP_YOUNG || type == BLOCK_CROP_RIPE || type == BLOCK_URN) return h & 1;
  int b = terra_biome(X, Z);
  if (type == BLOCK_TOADSTOOL){
    if (b >= BIOME_GLOW_FOREST || b == BIOME_MIRE) return 2;
    return b == BIOME_CAPWOOD ? h % POSES_TOADSTOOLS : h & 1;
  }
  int dry = b == BIOME_DUNES || b == BIOME_REDSTEPS || b == BIOME_ASHLANDS || b == BIOME_BEACH;
  if (type == BLOCK_TUFT) return dry ? 3 : h % 3;
  if (b >= BIOME_GLOW_FOREST || b == BIOME_MIRE) return (h & 1) ? 7 : 4;
  if (dry) return (h & 1) ? 6 : 2;
  if (b == BIOME_BLOSSOM) return (h & 3) ? 5 : 1;
  if (b == BIOME_PINEFELL || b == BIOME_WHITE_CROWN) return (h & 1) ? 3 : 1;
  return h % 6;
}

/* Add one at a place of the window. */
static void enlist(int x, int y, int z, int type){
  int slot = slot_of(x, z);
  if (counts[slot] >= IN_TILE) return;
  if (!lists) lists = (unsigned*)plat_alloc(LIST_WORDS * 4);
  if (!lists) return;
  unsigned dir = 0;
  if (has_front(type)){
    unsigned words[KEEP_WORDS];
    if (keep_noted(win_x + x, y, win_z + z, NOTE_PART, words)) dir = words[0] & 3;
    if (type == BLOCK_CHEST && !keep_made(win_x + x, y, win_z + z) && !keep_noted(win_x + x, y, win_z + z, NOTE_DONE, words)){
      /* One that has stood here from the beginning, seen for the first time. */
      loot_chest(win_x + x, y, win_z + z, terra_place_of(win_x + x, y, win_z + z));
      words[0] = 1;
      keep_note(win_x + x, y, win_z + z, NOTE_DONE, words, 1);
    }
  }
  lists[slot * IN_TILE + counts[slot]] = (unsigned)(x % TILE_CELLS) | (unsigned)(z % TILE_CELLS) << 5 | (unsigned)y << 10 | (unsigned)type << 17
    | dir << 25 | variety(type, win_x + x, win_z + z) << 27;
  counts[slot] += 1;
}

/* Take the one at a place out. */
static void delist(int x, int y, int z){
  int slot = slot_of(x, z);
  unsigned place = (unsigned)(x % TILE_CELLS) | (unsigned)(z % TILE_CELLS) << 5 | (unsigned)y << 10;
  unsigned* list = lists + slot * IN_TILE;
  for (int i = 0; i < counts[slot]; ++i){
    if ((list[i] & 0x1FFFF) != place) continue;
    counts[slot] -= 1;
    list[i] = list[counts[slot]];
    return;
  }
}

static int grown_in(int type, int visits);

void fix_tile_in(int x0, int z0){
  static unsigned dull[FOURS];       /* four blocks among which there was no fixture */
  int slot = slot_of(x0, z0);
  counts[slot] = 0;
  /* What could have grown while nobody was here. */
  unsigned left[KEEP_WORDS];
  int visits = 0;
  if (keep_noted(win_x + x0, 0, win_z + z0, NOTE_LEFT, left)) visits = fx_clamp((sb.ticks - (int)left[0]) / 600, 0, 90);
  for (int z = z0; z < z0 + TILE_CELLS; ++z){
    for (int x = x0; x < x0 + TILE_CELLS; ++x){
      unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
      for (int y = 0; y < WORLD_H; y += 4){
        unsigned four = *(unsigned*)(col + y);
        if (four == 0 || four == dull[FOUR_HASH(four)]) continue;
        int any = 0;
        for (int i = y; i < y + 4; ++i){
          int type = col[i];
          if (!is_shape(type)) continue;
          any = 1;
          if (visits){
            int now = grown_in(type, visits);
            if (now != type && now > 0){
              set_block(x, i, z, now);
              continue;                                                /* fix_changed has put it on the list */
            }
          }
          enlist(x, i, z, type);
        }
        if (!any) dull[FOUR_HASH(four)] = four;
      }
    }
  }
}

void fix_tile_out(int x0, int z0){
  int slot = slot_of(x0, z0);
  int grows = 0;
  for (int i = 0; i < counts[slot] && !grows; ++i) grows = grown_in(FIX_TYPE(lists[slot * IN_TILE + i]), 0) < 0;
  if (grows){
    unsigned now[1];
    now[0] = (unsigned)sb.ticks;
    keep_note(win_x + x0, 0, win_z + z0, NOTE_LEFT, now, 1);
  }
  counts[slot] = 0;
}

/* The lists hold places in tiles: they do not mind when the window moves. */
void fix_shift(int dx, int dz){ if (dx == dz) return; }

/* ---- where they can stand ---- */

/* Ground that something can grow in. */
static int is_ground(int type){ return g_blocks[type].dig == DIG_SOFT && (g_blocks[type].flags & BF_SOLID) && !(g_blocks[type].flags & (BF_CLIMB | BF_SHAPE)); }

/* The side a torch leans against, 0 .. 3, or -1. */
static int wall_of(int x, int y, int z){
  for (int d = 0; d < 4; ++d){
    int flags = g_blocks[world_get(x + dir_x[d], y, z + dir_z[d])].flags;
    if ((flags & BF_SOLID) && !(flags & BF_SHAPE)) return d;
  }
  return -1;
}

/* Does a place hold one of this kind? */
static int holds(int x, int y, int z, int type){
  int under = world_get(x, y - 1, z);
  int flags = g_blocks[under].flags;
  if (type == BLOCK_LILYPAD) return under == BLOCK_WATER;
  if (type == BLOCK_DOOR_TOP || type == BLOCK_DOOR_OPEN_TOP) return under == BLOCK_DOOR || under == BLOCK_DOOR_OPEN;
  if (type == BLOCK_TORCH && wall_of(x, y, z) >= 0) return 1;
  if (!(flags & BF_SOLID) || (flags & BF_SHAPE)) return 0;
  if (type >= BLOCK_FLOWERS && type <= BLOCK_SAPLING_CAP) return is_ground(under) || (type == BLOCK_TOADSTOOL && g_blocks[under].dig != DIG_SHELL);
  return 1;
}

/* The one of the four directions the player looks in. */
static int look_dir(void){ return fx_abs(look_x) > fx_abs(look_z) ? (look_x > 0 ? 0 : 1) : (look_z > 0 ? 2 : 3); }

/* Note a lamp post for the opal way, or forget it. */
static void note_lamp(int x, int y, int z, int there){
  struct Where w;
  int free = -1;
  where_is(&w, x, y, z);
  for (int i = 0; i < SAND_LAMPS; ++i){
    struct Where* l = &sb.lamps[i];
    if (l->realm < 0){
      if (free < 0) free = i;
    } else if (l->realm == w.realm && l->X == w.X && l->y == w.y && l->Z == w.Z){
      if (!there) l->realm = -1;
      return;
    }
  }
  if (there && free >= 0) sb.lamps[free] = w;
}

int fix_put(int x, int y, int z, int type, int face){
  int dir = look_dir();
  unsigned words[1];
  if (type == BLOCK_TORCH && face < 4 && !(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) && wall_of(x, y, z) < 0) return 0;
  if (!holds(x, y, z, type)) return 0;
  if (type == BLOCK_DOOR){
    if (world_get(x, y + 1, z) != BLOCK_AIR || y + 1 >= WORLD_H - 2) return 0;
    set_block(x, y, z, BLOCK_DOOR);
    set_block(x, y + 1, z, BLOCK_DOOR_TOP);
    return 1;
  }
  if (type == BLOCK_BED){
    int hx = x + dir_x[dir];
    int hz = z + dir_z[dir];
    if (world_get(hx, y, hz) != BLOCK_AIR || !holds(hx, y, hz, type)) return 0;
    words[0] = (unsigned)dir;
    keep_note(win_x + x, y, win_z + z, NOTE_PART, words, 1);
    set_block(x, y, z, BLOCK_BED);
    set_block(hx, y, hz, BLOCK_BED_HEAD);
    return 1;
  }
  if (has_front(type)){
    /* It looks at whoever puts it there. */
    words[0] = (unsigned)(dir ^ 1);
    keep_note(win_x + x, y, win_z + z, NOTE_PART, words, 1);
  }
  set_block(x, y, z, type);
  if (type == BLOCK_LAMP_POST) note_lamp(x, y, z, 1);
  return 1;
}

/* Where the other half of a door or a bed is: 0 if it is no such thing. */
int fix_other(int x, int y, int z, int type, int* other){
  other[0] = x;
  other[1] = y;
  other[2] = z;
  if (type == BLOCK_DOOR || type == BLOCK_DOOR_OPEN) other[1] = y + 1;
  else if (type == BLOCK_DOOR_TOP || type == BLOCK_DOOR_OPEN_TOP) other[1] = y - 1;
  else if (type == BLOCK_BED || type == BLOCK_BED_HEAD){
    for (int d = 0; d < 4; ++d) if (world_get(x + dir_x[d], y, z + dir_z[d]) == (type == BLOCK_BED ? BLOCK_BED_HEAD : BLOCK_BED)){
      other[0] = x + dir_x[d];
      other[2] = z + dir_z[d];
      return 1;
    }
    return 0;
  } else return 0;
  return 1;
}

void fix_fall(int x, int y, int z){
  int type = world_get(x, y, z);
  /* The upper half of a door falls because the lower one has gone, and that is the door one gets. */
  int gives = type == BLOCK_DOOR_TOP || type == BLOCK_DOOR_OPEN_TOP ? 0 : g_blocks[type].gives;
  set_block(x, y, z, BLOCK_AIR);
  fix_gone(x, y, z, type);
  if (gives && sb.mode != SB_CREATIVE) loot((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + FIX_HALF, (z << FIX_SHIFT) + FIX_HALF, gives, 1);
}

void fix_gone(int x, int y, int z, int type){
  if (type == BLOCK_DOOR || type == BLOCK_DOOR_OPEN){
    int over = world_get(x, y + 1, z);
    if (over == BLOCK_DOOR_TOP || over == BLOCK_DOOR_OPEN_TOP) set_block(x, y + 1, z, BLOCK_AIR);
  } else if (type == BLOCK_DOOR_TOP || type == BLOCK_DOOR_OPEN_TOP){
    int under = world_get(x, y - 1, z);
    if (under == BLOCK_DOOR || under == BLOCK_DOOR_OPEN) set_block(x, y - 1, z, BLOCK_AIR);
  } else if (type == BLOCK_BED || type == BLOCK_BED_HEAD){
    for (int d = 0; d < 4; ++d){
      if (world_get(x + dir_x[d], y, z + dir_z[d]) != (type == BLOCK_BED ? BLOCK_BED_HEAD : BLOCK_BED)) continue;
      set_block(x + dir_x[d], y, z + dir_z[d], BLOCK_AIR);
      if (type == BLOCK_BED_HEAD && sb.mode != SB_CREATIVE) pack_give(BLOCK_BED, 1);
      break;
    }
  } else if (type == BLOCK_LAMP_POST) note_lamp(x, y, z, 0);
  if (has_front(type)) keep_note(win_x + x, y, win_z + z, NOTE_PART, NULL, 0);
}

void fix_changed(int x, int y, int z, int before, int now){
  if (is_shape(before)) delist(x, y, z);
  if (is_shape(now)) enlist(x, y, z, now);
  /* However a chest goes, what was in it stays: dug, blown up, drilled, built over. */
  if (before == BLOCK_CHEST) chest_spill(x, y, z);
  /* What has stood on this block, or hung on it, comes down with it. */
  if ((g_blocks[before].flags & BF_SOLID) && !(g_blocks[now].flags & BF_SOLID)){
    int over = world_get(x, y + 1, z);
    if (is_shape(over) && over != BLOCK_HEARTSTONE && !holds(x, y + 1, z, over)) fix_fall(x, y + 1, z);
    for (int d = 0; d < 4; ++d){
      int nx = x + dir_x[d];
      int nz = z + dir_z[d];
      if (world_get(nx, y, nz) == BLOCK_TORCH && !holds(nx, y, nz, BLOCK_TORCH)) fix_fall(nx, y, nz);
    }
  }
}

/* ---- touching them ---- */

/* Does the player stand in the way of a door that wants to shut? */
static int in_door(int x, int y, int z){
  return fx_abs((x << FIX_SHIFT) + FIX_HALF - pl.x) < FIX_HALF + BODY_HALF && fx_abs((z << FIX_SHIFT) + FIX_HALF - pl.z) < FIX_HALF + BODY_HALF && fx_abs((y << FIX_SHIFT) - pl.y) < 2 * FIX_ONE;
}

/* A door swings, and the one beside it, if they are two. */
static void swing(int x, int y, int z, int open, int both){
  int now = world_get(x, y, z);
  if (now == BLOCK_DOOR_TOP || now == BLOCK_DOOR_OPEN_TOP) y -= 1;
  if (!open && in_door(x, y, z)) return;
  set_block(x, y, z, open ? BLOCK_DOOR_OPEN : BLOCK_DOOR);
  set_block(x, y + 1, z, open ? BLOCK_DOOR_OPEN_TOP : BLOCK_DOOR_TOP);
  if (!both) return;
  for (int d = 0; d < 4; ++d) if (world_get(x + dir_x[d], y, z + dir_z[d]) == (open ? BLOCK_DOOR : BLOCK_DOOR_OPEN)) swing(x + dir_x[d], y, z + dir_z[d], open, 0);
}

int fix_use(int x, int y, int z){
  int type = world_get(x, y, z);
  if (type == BLOCK_CHEST || type == BLOCK_BENCH || type == BLOCK_KILN || type == BLOCK_ANVIL){
    pack_show(type, x, y, z);
    return 1;
  }
  if (type == BLOCK_DOOR || type == BLOCK_DOOR_TOP || type == BLOCK_DOOR_OPEN || type == BLOCK_DOOR_OPEN_TOP){
    int opens = type == BLOCK_DOOR || type == BLOCK_DOOR_TOP;
    swing(x, y, z, opens, 1);
    sound_at(opens ? SFX_DOOR_OPEN : SFX_DOOR_CLOSE, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 210);
    return 1;
  }
  if (type == BLOCK_BED || type == BLOCK_BED_HEAD){
    sand_sleep(x, y, z);
    return 1;
  }
  if (type == BLOCK_LAMP_POST && power(HEART_OPAL)){
    map_way();
    return 1;
  }
  return 0;
}

int fix_near(int type){
  int px = pl.x >> FIX_SHIFT;
  int py = pl.y >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  for (int z = pz - 5; z <= pz + 5; ++z) for (int x = px - 5; x <= px + 5; ++x) for (int y = py - 3; y <= py + 3; ++y) if (world_get(x, y, z) == type) return 1;
  return 0;
}

/* ---- growing ---- */

#define GROW_ROUND 600               /* ticks in which every one has its turn */
/* What grows: in so many of 256 turns it becomes something else; 0: a tree (terra.h). */
struct Grow {
  unsigned char from;
  unsigned char to;
  short chance;
  short tree;
};
#define GROWS 7
static struct Grow grows[GROWS] = {
  {BLOCK_CROP_YOUNG, BLOCK_CROP_RIPE, 12, 0}, {BLOCK_BUSH_BARE, BLOCK_BUSH, 9, 0},
  {BLOCK_SAPLING_BROAD, 0, 11, TREE_BROAD}, {BLOCK_SAPLING_PINE, 0, 11, TREE_PINE}, {BLOCK_SAPLING_PALE, 0, 11, TREE_PALE},
  {BLOCK_SAPLING_AMBER, 0, 11, TREE_AMBER}, {BLOCK_SAPLING_CAP, 0, 11, TREE_CAP}};

/* What one of this kind has become after so many turns; itself if nothing. With 0 turns: -1 if
 * it is one that grows at all. */
static int grown_in(int type, int visits){
  for (int i = 0; i < GROWS; ++i){
    struct Grow* g = &grows[i];
    if (g->from != type) continue;
    if (!visits) return -1;
    if (!g->to) return type;
    for (int k = 0; k < visits; ++k) if (fx_random(&g_seed, 256) < g->chance) return g->to;
    return type;
  }
  return type;
}

#define TREE_MOST 700
/* A sapling becomes a tree, if there is room for its trunk. */
static void tree_up(int x, int y, int z, int kind){
  static int parts[TREE_MOST];
  int n = terra_tree(kind, fx_rand(&g_seed), parts, TREE_MOST);
  for (int pass = 0; pass < 2; ++pass){
    if (pass) edit_begin();
    for (int i = 0; i < n; ++i){
      int px = x + (parts[i] & 63) - 32;
      int pz = z + (parts[i] >> 6 & 63) - 32;
      int py = y + (parts[i] >> 12 & 127);
      int type = parts[i] >> 20 & 255;
      int there = world_get(px, py, pz);
      int gives_way = there == BLOCK_AIR || is_shape(there) || (g_blocks[there].flags & BF_CLIMB);
      if (!pass){
        if (g_blocks[type].dig == DIG_WOOD && !gives_way && py > y) return;
      } else if (gives_way && py < WORLD_H - 2 && !(g_blocks[type].flags & BF_SOLID && fx_abs(px * FIX_ONE + FIX_HALF - pl.x) < FIX_ONE && fx_abs(pz * FIX_ONE + FIX_HALF - pl.z) < FIX_ONE && fx_abs(py * FIX_ONE - pl.y) < 2 * FIX_ONE)) set_block(px, py, pz, type);
    }
  }
  edit_end();
  sound_at(SFX_ROOT_GROW, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 255);
}

static int turn_slot;                /* where the round is */
static int turn_at;
static int turn_part;                /* what is left over of a turn, 1/GROW_ROUND */
void fix_tick(void){
  int all = 0;
  for (int i = 0; i < TILES; ++i) all += counts[i];
  turn_part += all + TILES;
  while (turn_part >= GROW_ROUND){
    turn_part -= GROW_ROUND;
    if (turn_at >= counts[turn_slot]){
      turn_slot = (turn_slot + 1) % TILES;
      turn_at = 0;
      continue;
    }
    unsigned e = lists[turn_slot * IN_TILE + turn_at];
    turn_at += 1;
    for (int i = 0; i < GROWS; ++i){
      struct Grow* g = &grows[i];
      if (g->from != FIX_TYPE(e) || fx_random(&g_seed, 256) >= g->chance) continue;
      /* The tile's place in the window. */
      int x = ((turn_slot & 7) - TILE_OF(win_x) & 7) * TILE_CELLS + FIX_CX(e);
      int z = ((turn_slot >> 3) - TILE_OF(win_z) & 7) * TILE_CELLS + FIX_CZ(e);
      if (light_here(x, FIX_Y(e), z) < 40 && sky_night() < 128) continue;
      if (g->to) set_block(x, FIX_Y(e), z, g->to);
      else tree_up(x, FIX_Y(e), z, g->tree);
      break;
    }
  }
}

/* ---- the picture ---- */

/* How one of a kind looks: a model, a pose or the first of several that take turns, how far
 * one sees it, and how it is turned: anyhow, or towards its front. */
struct Look {
  unsigned char block;
  unsigned char far;                 /* blocks */
  unsigned char turned;              /* 1: by its front; 2: a door */
  unsigned char poses;               /* that follow each other */
  short model;
  short pose;
};
#define LOOKS 30
static struct Look looks[LOOKS] = {
  {BLOCK_TORCH, 48, 0, POSES_RUSHLIGHT_BURN, MODEL_RUSHLIGHT, 0}, {BLOCK_LAMP_POST, 60, 0, 3, MODEL_LAMP_POST, POSE_LAMP_POST_BURNING},
  {BLOCK_BENCH, 40, 1, 1, MODEL_WORKBENCH, 0}, {BLOCK_KILN, 40, 1, 1, MODEL_BRICK_KILN, 0}, {BLOCK_ANVIL, 40, 1, 1, MODEL_ANVIL, 0},
  {BLOCK_CHEST, 44, 1, 1, MODEL_STRONGBOX, 0}, {BLOCK_BED, 40, 1, 1, MODEL_COT, 0}, {BLOCK_BED_HEAD, 0, 0, 1, 0, 0},
  {BLOCK_DOOR, 48, 2, 1, MODEL_PANEL_DOOR, 0}, {BLOCK_DOOR_TOP, 0, 0, 1, 0, 0}, {BLOCK_DOOR_OPEN, 48, 2, 1, MODEL_PANEL_DOOR, 0}, {BLOCK_DOOR_OPEN_TOP, 0, 0, 1, 0, 0},
  {BLOCK_URN, 36, 0, 1, MODEL_CLAY_URN, 0}, {BLOCK_NEST, 48, 0, 1, MODEL_BROOD, 0},
  {BLOCK_FLOWERS, 22, 0, 1, MODEL_WILDFLOWERS, 0}, {BLOCK_TUFT, 17, 0, 1, MODEL_TUSSOCK, 0}, {BLOCK_BUSH, 28, 0, 1, MODEL_BRAMBLE, POSE_BRAMBLE_FULL},
  {BLOCK_BUSH_BARE, 28, 0, 1, MODEL_BRAMBLE, POSE_BRAMBLE_BARE}, {BLOCK_REEDS, 24, 0, 1, MODEL_RUSHES, 0}, {BLOCK_LILYPAD, 22, 0, 1, MODEL_POND_LILY, 0},
  {BLOCK_TOADSTOOL, 24, 0, 1, MODEL_TOADSTOOLS, 0}, {BLOCK_CROP_YOUNG, 24, 0, 1, MODEL_GRAIN, POSE_GRAIN_YOUNG}, {BLOCK_CROP_RIPE, 28, 0, 1, MODEL_GRAIN, POSE_GRAIN_RIPE},
  {BLOCK_SAPLING_BROAD, 30, 0, 1, MODEL_SAPLINGS, POSE_SAPLINGS_BROAD}, {BLOCK_SAPLING_PINE, 30, 0, 1, MODEL_SAPLINGS, POSE_SAPLINGS_PINE}, {BLOCK_SAPLING_PALE, 30, 0, 1, MODEL_SAPLINGS, POSE_SAPLINGS_PALE},
  {BLOCK_SAPLING_AMBER, 30, 0, 1, MODEL_SAPLINGS, POSE_SAPLINGS_AMBER}, {BLOCK_SAPLING_CAP, 30, 0, 1, MODEL_SAPLINGS, POSE_SAPLINGS_CAP}, {BLOCK_DEWSTONE, 60, 0, 1, MODEL_DEWSTONE, 0},
  {BLOCK_HEARTSTONE, 60, 0, 1, MODEL_CRYSTAL_LARGE, 0}};
static unsigned char look_of[256];   /* the number of a block's look + 1 */

#define ROOM_LEFT 34                 /* models left for creatures and the rest */
#define RINGS 4
/* From where to where each ring goes, in blocks: the near ones have to be there. */
static unsigned char span_from[RINGS] = {0, 7, 13, 22};
static unsigned char span_to[RINGS] = {7, 13, 22, 60};

/* One of them comes into the picture, `far` blocks away. */
static void show(struct Frame* f, unsigned e, int x, int z, int far){
  struct Look* l = &looks[look_of[FIX_TYPE(e)] - 1];
  int type = FIX_TYPE(e);
  int y = FIX_Y(e);
  if (type == BLOCK_HEARTSTONE) return;                                 /* s_heart.c does that */
  unsigned h = (unsigned)((win_x + x) * 374761393 + (win_z + z) * 668265263 + y * 1274126177);
  h = h ^ h >> 15;
  struct ModelDraw* m = &f->model[f->models++];
  m->model = l->model;
  m->pose = (short)(l->pose + (int)(e >> 27) + (l->poses > 1 ? (g_ticks / 14 + (int)(h >> 5 & 7)) % l->poses : 0));
  /* The kiln always gives warmth and light. Its coals briefly die down.
   * The nest expands and contracts through the same middle pose. */
  if (type == BLOCK_KILN) m->pose = ((g_ticks / 10 + (int)(h & 7)) & 7) ? POSE_BRICK_KILN_LIT : POSE_BRICK_KILN_DARK;
  if (type == BLOCK_NEST){
    int breath = (g_ticks / 14 + (int)(h & 3)) & 3;
    m->pose = (short)(breath == 3 ? 1 : breath);
  }
  m->x = (x << FIX_SHIFT) + FIX_HALF;
  m->y = y << FIX_SHIFT;
  m->z = (z << FIX_SHIFT) + FIX_HALF;
  m->hue = HUE_OWN;
  m->bright = 0;
  static short quarter[4] = {0, 2048, 1024, 3072};                      /* towards +x, -x, +z, -z */
  if (l->turned == 1) m->yaw = quarter[FIX_DIR(e)];
  else if (l->turned == 2){
    /* It hangs between two walls; open it stands along one. */
    int west = world_get(x - 1, y, z);
    int east = world_get(x + 1, y, z);
    int across = west == BLOCK_DOOR_OPEN || east == BLOCK_DOOR_OPEN ||
      (g_blocks[west].flags & BF_SOLID) || (g_blocks[east].flags & BF_SOLID);
    m->yaw = (short)(across ? 1024 : 0);
    if (type == BLOCK_DOOR_OPEN){
      /* Swing against the jamb, leaving the centre of the opening clear.
       * A pair hangs from the outer edges of the two cells. */
      int neighbour = across ? west : world_get(x, y, z + 1);
      int side = neighbour == BLOCK_DOOR_OPEN ? 1 : -1;
      int edge = FIX_HALF - FIX_ONE / 8;
      if (across) m->x += side * edge;
      else m->z -= side * edge;
      m->yaw += ANGLE_QUARTER;
    }
  } else {
    m->yaw = (short)(h & ANGLE_MASK);
    if (l->far < 26){
      m->x += (int)(h >> 12 & 0x3FFF) - 8192;
      m->z += (int)(h >> 18 & 0x3FFF) - 8192;
    }
  }
  if (type == BLOCK_TORCH || type == BLOCK_LAMP_POST){
    if (type == BLOCK_TORCH && !(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID)){
      int d = wall_of(x, y, z);
      if (d >= 0){
        /* Three voxels of bracket run back from the shaft to the wall. */
        m->pose += POSE_RUSHLIGHT_WALL;
        m->yaw = quarter[d ^ 1];
        m->x += dir_x[d] * (FIX_HALF - 3 * (FIX_ONE / 16));
        m->z += dir_z[d] * (FIX_HALF - 3 * (FIX_ONE / 16));
        m->y += 12000;
      }
    }
    if (f->spots < SPOTS_MAX - 60){
      /* The flame, seen from far away as well. */
      struct Spot* s = &f->spot[f->spots++];
      s->x = m->x;
      s->y = m->y + (type == BLOCK_TORCH ? 38000 : 176000);
      s->z = m->z;
      s->size = (short)(12 + (far >> 1) + (fx_sin((g_ticks * 90 + (int)(h & 4095)) & ANGLE_MASK) >> 15));
      s->colour = 0x5BF;
      s->glow = 5;
      s->over = 0;
    }
  }
}

/* Where the light of the lost pack stands, leave bones on solid ground.
 * A death in the air or in water has only its usual light. */
static void bones_draw(struct Frame* f, struct Where* at){
  int x;
  int y;
  int z;
  if (!where_at(at, &x, &y, &z)) return;
  if (world_get(x, y, z) != BLOCK_AIR) return;
  if (f->models >= DRAWN_MODELS - ROOM_LEFT || !(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID)) return;
  struct ModelDraw* m = &f->model[f->models++];
  m->model = MODEL_BONES;
  m->pose = 0;
  m->x = (x << FIX_SHIFT) + FIX_HALF;
  m->y = y << FIX_SHIFT;
  m->z = (z << FIX_SHIFT) + FIX_HALF;
  m->yaw = ANGLE_QUARTER;
  m->hue = HUE_OWN;
  m->bright = 0;
}

/* Give the nearest things first claim on the frame's model list. */
void fix_draw(struct Frame* f){
  struct Where grave;
  for (int n = 0; n < GRAVES; ++n) if (grave_at(n, &grave)) bones_draw(f, &grave);
  int px = pl.x >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int py = pl.y >> FIX_SHIFT;
  int c = fx_cos(pl.yaw >> 4) >> 8;
  int s = fx_sin(pl.yaw >> 4) >> 8;
  if (!look_of[BLOCK_TORCH]) for (int i = 0; i < LOOKS; ++i) if (looks[i].block) look_of[looks[i].block] = (unsigned char)(i + 1);
  for (int k = 0; k < RINGS; ++k){
    int near = span_from[k];
    int out = span_to[k];
    for (int tz = fx_max(pz - out, 0) / TILE_CELLS; tz <= fx_min(pz + out, WORLD_W - 1) / TILE_CELLS; ++tz){
      for (int tx = fx_max(px - out, 0) / TILE_CELLS; tx <= fx_min(px + out, WORLD_W - 1) / TILE_CELLS; ++tx){
        int slot = slot_of(tx * TILE_CELLS, tz * TILE_CELLS);
        unsigned* list = lists + slot * IN_TILE;
        for (int i = 0; i < counts[slot]; ++i){
          unsigned e = list[i];
          int dx = tx * TILE_CELLS + FIX_CX(e) - px;
          int dz = tz * TILE_CELLS + FIX_CZ(e) - pz;
          int far = fx_max(fx_abs(dx), fx_abs(dz));
          if (far < near || far >= out || !look_of[FIX_TYPE(e)] || far >= looks[look_of[FIX_TYPE(e)] - 1].far) continue;
          /* Before the eye, and not far off to the side. */
          int ahead = dx * c + dz * s;
          int aside = dz * c - dx * s;
          if (ahead < -300 || fx_abs(aside) > ahead + 600 || fx_abs(FIX_Y(e) - py) > 40) continue;
          if (f->models >= DRAWN_MODELS - ROOM_LEFT) return;
          show(f, e, px + dx, pz + dz, far);
        }
      }
    }
  }
}
