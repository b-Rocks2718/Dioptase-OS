/* The Ember: the garnet sun at the top of the volcanic pipe wakes when an ember
 * block is placed against it. Once it shines, the grating door of the smithy
 * over the lava lake (signal 1) opens, and the heart inside leaves GIFT_WARMTH. */
#include "game.h"
#include "models.h"
#include "icons.h"

#ifndef GIFT_WARMTH
#define GIFT_WARMTH 8
#endif

#define FLAG_GATE 1                  /* smithy grating door has opened */
static int gate_wait;

/* Origins of the three 2x2 steam basins climbing the volcanic pipe. */
static short basin_pos[3][3] = {
  {104, 49, 110}, {122, 62, 104}, {135, 76, 125}};

/* True if the player currently carries at least one block of `type` in their belt. */
static int ember_carries(int type){
  for (int i = 0; i < BELT; ++i){
    if (st.count[i] > 0 && st.kind[i] == type) return 1;
  }
  return 0;
}

/* Re-ignite any dug-out steam basin ember or drained basin water, and replenish
 * the spare ember vein on Ledge 5 if mined out while the sun still sleeps. */
static void replenish_ember(void){
  int px = pl.x >> FIX_SHIFT;
  int py = pl.y >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  for (int i = 0; i < 3; ++i){
    int bx = basin_pos[i][0];
    int by = basin_pos[i][1];
    int bz = basin_pos[i][2];
    for (int dx = 0; dx < 2; ++dx){
      for (int dz = 0; dz < 2; ++dz){
        int x = bx + dx;
        int z = bz + dz;
        int near_pl = fx_abs(px - x) <= 1 && fx_abs(pz - z) <= 1 && fx_abs(py - by) <= 2;
        if (near_pl) continue;
        int base = world_get(x, by, z);
        if (base == BLOCK_AIR || base == BLOCK_WATER) set_block(x, by, z, BLOCK_EMBER);
        if (world_get(x, by + 1, z) == BLOCK_AIR) set_block(x, by + 1, z, BLOCK_WATER);
      }
    }
  }
  if (!(HERE->suns & 2) && !ember_carries(BLOCK_EMBER)){
    if (world_get(116, 92, 133) == BLOCK_AIR && world_get(117, 92, 133) == BLOCK_AIR){
      if (fx_abs(px - 116) >= 6 || fx_abs(pz - 133) >= 6){
        set_block(116, 92, 133, BLOCK_EMBER);
      }
    }
  }
}

/* Open every grating block around signal 1 at the smithy entrance. */
static void open_grating(int quietly){
  struct Thing* s = thing_find(THING_SIGNAL, 1);
  if (!s) return;
  int sx = s->x >> FIX_SHIFT;
  int sy = s->y >> FIX_SHIFT;
  int sz = s->z >> FIX_SHIFT;
  edit_begin();
  for (int dy = -4; dy <= 5; ++dy){
    for (int dz = -2; dz <= 2; ++dz){
      for (int dx = -4; dx <= 4; ++dx){
        int type = world_get(sx + dx, sy + dy, sz + dz);
        if (type != BLOCK_GRATING) continue;
        set_block(sx + dx, sy + dy, sz + dz, BLOCK_AIR);
        if (!quietly) spark_burst(((sx + dx) << FIX_SHIFT) + FIX_HALF, ((sy + dy) << FIX_SHIFT) + FIX_HALF, ((sz + dz) << FIX_SHIFT) + FIX_HALF, 0x45F, 6, 4000, 5);
      }
    }
  }
  edit_end();
  if (!quietly){
    sound_at(SFX_GATE_OPEN, s->x, s->y, s->z, 255);
    g_quake = 35;
  }
}

/* True if a live ember block touches the sun's garnet cluster or star. */
static int ember_touches_sun(struct Thing* sun){
  int sx = sun->x >> FIX_SHIFT;
  int sy = sun->y >> FIX_SHIFT;
  int sz = sun->z >> FIX_SHIFT;
  for (int dy = -2; dy <= 5; ++dy){
    for (int dz = -4; dz <= 4; ++dz){
      for (int dx = -4; dx <= 4; ++dx){
        if (world_get(sx + dx, sy + dy, sz + dz) != BLOCK_EMBER) continue;
        /* Confirm the ember is face-adjacent to crystal_red or star, or right beside the sun core. */
        if (fx_abs(dx) <= 2 && fx_abs(dy) <= 2 && fx_abs(dz) <= 2) return 1;
        for (int d = 0; d < 6; ++d){
          int nb = world_get(sx + dx + dir_x[d], sy + dy + dir_y[d], sz + dz + dir_z[d]);
          if (nb == BLOCK_CRYSTAL_RED || nb == BLOCK_STAR) return 1;
        }
      }
    }
  }
  return 0;
}

void ember_begin(void){
  gate_wait = 0;
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind == THING_PROP && things[i].model == MODEL_SMITH) things[i].pose = POSE_SMITH_SIT;
  }
  if ((HERE->flags & FLAG_GATE) || (HERE->suns & 2)){
    HERE->flags |= FLAG_GATE;
    open_grating(1);
  }
}

void ember_tick(void){
  if (g_ticks % 180 == 90) replenish_ember();
  if (!(HERE->suns & 2)){
    if (g_ticks % 12 == 0){
      struct Thing* sun = thing_find(THING_SUN, 1);
      if (sun && ember_touches_sun(sun)) realm_sun(1);
    }
    return;
  }
  if (!(HERE->flags & FLAG_GATE)){
    gate_wait += 1;
    if (gate_wait > 120){
      gate_wait = 0;
      HERE->flags |= FLAG_GATE;
      open_grating(0);
      save_write();
    }
  }
}

void ember_heart(void){
  if (HERE->suns & 1) return;
  if (!(HERE->suns & 2)){
    audio_effect(SFX_LAMP_FADE, 160);
    return;
  }
  realm_sun(0);
  st.gifts |= GIFT_WARMTH;
  game_gift(ICON_SIGN_RED, 420);
}
