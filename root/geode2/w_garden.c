/* The small tree beside the stair, a few steps from the door of the house: what the great
 * worlds below ask for, once, small, before one has gone anywhere.
 *
 * Earth lies in a dead stump, and over it on a branch hangs a bud that sleeps. A drop falls
 * from the one on the other every two seconds, as everywhere where something is missing. In
 * a pot by the way glows a pod. When what grows out of it reaches the bud, that opens; the
 * leaves blossom, the slope around it turns to meadow, and its light flies over the island to
 * where the first way down begins, again and again, until somebody has gone there. */
#include "game.h"

#define FLAG_BUD 65536               /* of the island (w_island.c has the lower ones): it is open */
#define BUD_X 125
#define BUD_Y 45
#define BUD_Z 133
#define POT_X 122
#define POT_Y 39
#define POT_Z 136
#define POT_PACE 420                 /* ticks until a pod that was taken in vain is replaced */
#define SLOPE 7                      /* so many blocks round the tree turn green again */
#define SLOPE_PACE 5                 /* ticks from one ring of them to the next, a quarter block wide */
#define CALL_FIRST 210               /* ticks from the opening to the first light that flies off */
#define CALL_PACE 1100
#define DROPS_NEAR (26 << FIX_SHIFT)
static int since;                    /* ticks since it opened, or since one has come back */

/* What a block of the slope or of the tree becomes once the bud is open; 0: it stays. */
static int alive(int type){
  return type == BLOCK_GRASS ? BLOCK_MEADOW : type == BLOCK_LEAVES ? BLOCK_BLOSSOM : 0;
}

/* Turn what lies between two distances from the tree, in quarters of a block. */
static void turn_green(int from, int to, int early){
  for (int z = BUD_Z - SLOPE; z <= BUD_Z + SLOPE; ++z){
    for (int x = BUD_X - SLOPE; x <= BUD_X + SLOPE; ++x){
      int far = fx_hypot((x - BUD_X) << FIX_SHIFT, (z - BUD_Z) << FIX_SHIFT) >> (FIX_SHIFT - 2);
      if (far < from || far >= to || far > SLOPE * 4) continue;
      for (int y = 36; y < 50; ++y){
        int to_be = alive(world_get(x, y, z));
        if (!to_be) continue;
        if (early) VOX(x, y, z) = (unsigned char)to_be;
        else {
          set_passing(x, y, z, to_be);
          if ((x + z) & 1) spark((x << FIX_SHIFT) + FIX_HALF, (y + 1) << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, 0, 900, 0, 0x9F9, 40, 4);
        }
      }
    }
  }
}

/* Before there is any light in the island: what has opened once is open. */
void garden_prepare(void){
  if (!(HERE->flags & FLAG_BUD)) return;
  VOX(BUD_X, BUD_Y, BUD_Z) = BLOCK_STAR;
  turn_green(0, SLOPE * 4 + 1, 1);
}

void garden_begin(void){
  since = 0;
  if (HERE->flags & FLAG_BUD) light_add(BUD_X, BUD_Y, BUD_Z, 12, HUE_GREEN);
  else sim_pod(POT_X, POT_Y, POT_Z, 5);
}

/* A root has grown to there. */
void garden_root(int x, int y, int z){
  if ((HERE->flags & FLAG_BUD) || fx_abs(x - BUD_X) + fx_abs(y - BUD_Y) + fx_abs(z - BUD_Z) > 1) return;
  int mx = (BUD_X << FIX_SHIFT) + FIX_HALF;
  int my = (BUD_Y << FIX_SHIFT) + FIX_HALF;
  int mz = (BUD_Z << FIX_SHIFT) + FIX_HALF;
  HERE->flags |= FLAG_BUD;
  since = 0;
  set_passing(BUD_X, BUD_Y, BUD_Z, BLOCK_STAR);
  light_add(BUD_X, BUD_Y, BUD_Z, 12, HUE_GREEN);
  spark_burst(mx, my, mz, 0x9F9, 70, 5600, 8);
  audio_moment(MOMENT_FOUND, WORLD_UNDERWOOD);
  save_write();
}

void garden_tick(void){
  if (!(HERE->flags & FLAG_BUD)){
    int far = fx_near_hypot(pl.x - (BUD_X << FIX_SHIFT), pl.z - (BUD_Z << FIX_SHIFT));
    if (far < DROPS_NEAR) light_drips((BUD_X << FIX_SHIFT) + FIX_HALF, BUD_Y << FIX_SHIFT, (BUD_Z << FIX_SHIFT) + FIX_HALF, 0, 2);
    if (g_ticks % POT_PACE == 0) sim_pod(POT_X, POT_Y, POT_Z, 5);
    return;
  }
  since += 1;
  if (since % SLOPE_PACE == 0 && since / SLOPE_PACE <= SLOPE * 4 + 1) turn_green(since / SLOPE_PACE - 1, since / SLOPE_PACE, 0);
  /* Its light shows the way to where a larger one waits. */
  if (since % CALL_PACE != CALL_FIRST || st.worlds[WORLD_UNDERWOOD].lamps) return;
  struct Thing* way = thing_find(THING_EXIT, WORLD_UNDERWOOD);
  if (!way) return;
  spark_call((BUD_X << FIX_SHIFT) + FIX_HALF, (BUD_Y + 1) << FIX_SHIFT, (BUD_Z << FIX_SHIFT) + FIX_HALF, way->x, 44 << FIX_SHIFT, way->z, 0x9F8);
  sound_at(SFX_CALL_OUT, BUD_X << FIX_SHIFT, BUD_Y << FIX_SHIFT, BUD_Z << FIX_SHIFT, 195);
}

/* The bud breathes while it sleeps, like the great ones, and shines when it is open. */
void garden_draw(struct Frame* f){
  int open = HERE->flags & FLAG_BUD;
  int now = g_ticks % 190;
  int beat = fx_max(fx_max(256 - fx_abs(now - 16) * 16, 170 - fx_abs(now - 46) * 8), 0);
  if (f->spots >= SPOTS_MAX || fx_abs(pl.x - (BUD_X << FIX_SHIFT)) > 70 << FIX_SHIFT) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = (BUD_X << FIX_SHIFT) + FIX_HALF;
  s->y = (BUD_Y << FIX_SHIFT) + (open ? FIX_HALF : -6000);
  s->z = (BUD_Z << FIX_SHIFT) + FIX_HALF;
  s->size = (short)(open ? 84 : 26 + (beat >> 4));
  s->colour = 0x9F8;
  s->glow = (short)(open ? 5 : 2 + (beat >> 6));
  s->over = 0;
}
