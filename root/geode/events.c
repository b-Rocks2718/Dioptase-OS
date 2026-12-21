#include "game.h"

/*
 * Things that happen in the world besides digging and building: blast
 * charges, and finding the buried geodes.
 */

/* ---- Blast charges ----
 * A lit charge burns for FUSE_TICKS, then clears a ball of blocks around
 * itself. Other charges caught in the ball are lit with a short fuse, so a
 * line of them goes off as a chain. */
#define FUSE_MAX 24
#define FUSE_TICKS 80
#define CHAIN_TICKS 8
#define BLAST_RADIUS 3
#define BLAST_RADIUS2 12            /* blocks whose center is within about 3.5 */
#define SHAKE_TICKS 24              /* the view shakes for 0.4 seconds after a blast */

/* A blast charge that has been lit, counting down to going off. */
struct Fuse {
  int on;
  int x;
  int y;
  int z;
  int ticks;
};
static struct Fuse fuses[FUSE_MAX];
static int shake;

/* The box of columns that blasts have opened up in this tick and that has
 * not been relit yet. Charges packed together go off in the same tick, and
 * relighting one box around all of them costs what relighting around one
 * does. */
static int relight_due;
static int relight_x0;
static int relight_z0;
static int relight_x1;
static int relight_z1;

/* Relight what this tick's blasts opened up. */
static void relight_blasts(void){
  if (!relight_due) return;
  edit_relight(relight_x0 - LIGHT_MAX, relight_z0 - LIGHT_MAX, relight_x1 + LIGHT_MAX, relight_z1 + LIGHT_MAX);
  relight_due = 0;
}

/* Add a blast at column (cx, cz) to the box to relight. A blast far from the
 * ones already noted gets a box of its own instead of stretching theirs
 * across the island. */
static void note_blast(int cx, int cz){
  int x0 = cx - BLAST_RADIUS;
  int z0 = cz - BLAST_RADIUS;
  int x1 = cx + BLAST_RADIUS;
  int z1 = cz + BLAST_RADIUS;
  if (relight_due && (x0 > relight_x1 + LIGHT_MAX || x1 < relight_x0 - LIGHT_MAX ||
                      z0 > relight_z1 + LIGHT_MAX || z1 < relight_z0 - LIGHT_MAX)){
    relight_blasts();
  }
  if (!relight_due){
    relight_due = 1;
    relight_x0 = x0;
    relight_z0 = z0;
    relight_x1 = x1;
    relight_z1 = z1;
    return;
  }
  if (x0 < relight_x0) relight_x0 = x0;
  if (z0 < relight_z0) relight_z0 = z0;
  if (x1 > relight_x1) relight_x1 = x1;
  if (z1 > relight_z1) relight_z1 = z1;
}

/* Start a fuse of `ticks` on the charge at (x, y, z), unless it is already
 * burning. With every fuse in use the charge simply stays unlit. */
static void light_fuse(int x, int y, int z, int ticks){
  for (int i = 0; i < FUSE_MAX; ++i){
    if (fuses[i].on && fuses[i].x == x && fuses[i].y == y && fuses[i].z == z) return;
  }
  for (int i = 0; i < FUSE_MAX; ++i){
    if (fuses[i].on) continue;
    fuses[i].on = 1;
    fuses[i].x = x;
    fuses[i].y = y;
    fuses[i].z = z;
    fuses[i].ticks = ticks;
    return;
  }
}

void events_reset(void){
  for (int i = 0; i < FUSE_MAX; ++i) fuses[i].on = 0;
  shake = 0;
  relight_due = 0;
}

void blast_ignite(int x, int y, int z){
  light_fuse(x, y, z, FUSE_TICKS);
}

/* Blocks a blast cannot remove. */
static int blast_proof(int type){
  return type == BLOCK_AIR || type == BLOCK_BEDROCK || type == BLOCK_OBSIDIAN || type == BLOCK_WATER ||
         type == BLOCK_DIOPTASE || type == BLOCK_DIOPTASE_ORE;
}

/* Clear the ball of blocks around (cx, cy, cz), light the charges in it,
 * note the hole for relighting, and start the view shaking. */
static void explode(int cx, int cy, int cz){
  if (world_get(cx, cy, cz) == BLOCK_BLAST) edit_set(cx, cy, cz, BLOCK_AIR);
  for (int dy = -BLAST_RADIUS; dy <= BLAST_RADIUS; ++dy){
    for (int dz = -BLAST_RADIUS; dz <= BLAST_RADIUS; ++dz){
      for (int dx = -BLAST_RADIUS; dx <= BLAST_RADIUS; ++dx){
        if (dx * dx + dy * dy + dz * dz > BLAST_RADIUS2) continue;
        int x = cx + dx;
        int y = cy + dy;
        int z = cz + dz;
        if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 1 || y >= WORLD_TOP_MAX) continue;
        int type = world_get(x, y, z);
        if (type == BLOCK_BLAST){
          light_fuse(x, y, z, CHAIN_TICKS + ((dx + dy + dz) & 3) * 3);
        } else if (!blast_proof(type)){
          edit_set(x, y, z, BLOCK_AIR);
        }
      }
    }
  }
  /* Under water the hole fills (world_hole). A place fills once water lies
   * on it or beside it, so the water works its way in from the hole's edge:
   * from the top down in each pass, and one more pass for every block it
   * has to go sideways or upward, which the hole's width bounds. */
  for (int pass = 0, filled = 1; pass <= 2 * BLAST_RADIUS && filled; ++pass){
    filled = 0;
    for (int dy = BLAST_RADIUS; dy >= -BLAST_RADIUS; --dy){
      for (int dz = -BLAST_RADIUS; dz <= BLAST_RADIUS; ++dz){
        for (int dx = -BLAST_RADIUS; dx <= BLAST_RADIUS; ++dx){
          if (dx * dx + dy * dy + dz * dz > BLAST_RADIUS2) continue;
          int x = cx + dx;
          int y = cy + dy;
          int z = cz + dz;
          if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 1 || y >= WORLD_TOP_MAX) continue;
          if (world_get(x, y, z) != BLOCK_AIR || world_hole(x, y, z) != BLOCK_WATER) continue;
          edit_set(x, y, z, BLOCK_WATER);
          filled = 1;
        }
      }
    }
  }
  note_blast(cx, cz);
  shake = SHAKE_TICKS;
}

int blast_burning(int x, int y, int z){
  for (int i = 0; i < FUSE_MAX; ++i){
    if (fuses[i].on && fuses[i].x == x && fuses[i].y == y && fuses[i].z == z) return 1;
  }
  return 0;
}

int events_tick(void){
  int boom = 0;
  /* Counted in ticks, like the fuses: by frames, a shake lasted four times
   * as long in the views that draw four times as slowly. */
  if (shake > 0) shake -= 1;
  for (int i = 0; i < FUSE_MAX; ++i){
    if (!fuses[i].on) continue;
    fuses[i].ticks -= 1;
    if (fuses[i].ticks > 0) continue;
    fuses[i].on = 0;
    /* The charge may have been dug out while its fuse burned. */
    if (world_get(fuses[i].x, fuses[i].y, fuses[i].z) == BLOCK_BLAST){
      explode(fuses[i].x, fuses[i].y, fuses[i].z);
      boom = 1;
    }
  }
  relight_blasts();
  return boom;
}

int events_shake(void){
  return (shake * 2) / 3;
}

/* ---- Geodes ---- */
unsigned char g_geode_found[GEODE_TOTAL];

int geodes_found(void){
  int count = 0;
  for (int i = 0; i < GEODE_TOTAL; ++i) count += g_geode_found[i];
  return count;
}

int geodes_visit(struct Player* p){
  int px = p->x >> FIX_SHIFT;
  int py = (p->y + FIX_ONE) >> FIX_SHIFT;
  int pz = p->z >> FIX_SHIFT;
  for (int i = 0; i < GEODE_TOTAL; ++i){
    if (g_geode_found[i]) continue;
    int dx = px - g_geode_x[i];
    int dy = py - g_geode_y[i];
    int dz = pz - g_geode_z[i];
    /* Inside the hollow: within three blocks of the center. */
    if (dx * dx + dy * dy + dz * dz <= 9){
      g_geode_found[i] = 1;
      return i;
    }
  }
  return -1;
}

/* An integer square root, rounded down. */
static int isqrt(int value){
  int root = 0;
  for (int bit = 1 << 15; bit != 0; bit >>= 1){
    int trial = root | bit;
    if (trial * trial <= value) root = trial;
  }
  return root;
}

int geodes_nearest(struct Player* p, int* distance){
  int px = p->x >> FIX_SHIFT;
  int pz = p->z >> FIX_SHIFT;
  int best = -1;
  int best_d2 = 0x7FFFFFFF;
  for (int i = 0; i < GEODE_TOTAL; ++i){
    if (g_geode_found[i]) continue;
    int dx = g_geode_x[i] - px;
    int dz = g_geode_z[i] - pz;
    int d2 = dx * dx + dz * dz;
    if (d2 < best_d2){
      best_d2 = d2;
      best = i;
    }
  }
  if (best >= 0) *distance = isqrt(best_d2);
  return best;
}
