/* Playable rowing boats across worlds (game.h): every `rowing_boat` prop that
 * lies in or beside water becomes a real craft — in the Island, the Still Sea,
 * or any other world. E boards from pier, stairs, or sea and steps out cleanly
 * onto nearby dry land/jetty or into the water. W A S D row and turn with
 * weighty inertia, animated oar strokes, foam wake, and oar splash sounds.
 * Each boat floats where left, slides off rocks without wedging, and returns to
 * its home mooring when abandoned far away or when the player leaves the world.
 *
 * Called from worlds.c via boat_begin, boat_tick, boat_draw, and boat_use. */
#include "game.h"
#include "models.h"
#include "air.h"

#define BOATS_MAX 4
#define BOAT_SIGNAL_BASE 95          /* THING_SIGNAL numbers 95..98 (clear of w_home's 90..92) */
#define HULL_RAD 44000               /* ~0.67 blocks water-clearance probe radius */
#define STROKE_LEN 44                /* ticks per rhythmic oar stroke (~0.73 s) */
#define ROW_MAX 6200                 /* ~5.7 blocks/sec max rowing speed */
#define BACK_MAX -3000               /* ~2.7 blocks/sec backing speed */
#define TURN_MAX 175                 /* 16-bit yaw units/tick (~58 deg/sec) */

/* Island sea-landmark centres for subtle ambient audio (WORLD_ISLAND only). */
#define STACK_X (30 << FIX_SHIFT)
#define STACK_Z (198 << FIX_SHIFT)
#define STEEPLE_X (34 << FIX_SHIFT)
#define STEEPLE_Z (44 << FIX_SHIFT)

struct Boat {
  int sea_y;                         /* local water surface y for this boat */
  int home_x;                        /* moored pier/shore position, 16.16 */
  int home_z;
  int home_yaw;                      /* initial open-water heading, 0..4095 */
  int x;                             /* live world position, 16.16 */
  int z;
  int yaw16;                         /* 0..65535 heading; model +z points along yaw16 >> 4 */
  int spd;                           /* signed forward speed along heading, 16.16/tick */
  int ang;                           /* angular velocity in 16-bit yaw units/tick */
  int aboard;                        /* 1 while the player sits at the oars */
  int stroke;                        /* 0..STROKE_LEN-1 oar stroke phase */
  int rowing;                        /* ticks since last active oar input */
  int stuck;                         /* consecutive blocked ticks while rowing */
  int cool;                          /* dismount cooldown ticks before auto-board */
  struct Thing* sig;                 /* interactive THING_SIGNAL carried with the hull */
};

static struct Boat boats[BOATS_MAX];
static int boat_count;
static int boat_active;              /* index of boarded boat, or -1 */
static int boat_tolled;              /* 1 once the island sunken steeple bell tolled */
static int boat_echo;                /* countdown for island sea-stack splash echo */

/* 1 if (bx, bz) has open water at sea_y and non-solid air above it. */
static int water_cell(int sea_y, int bx, int bz){
  if (bx < 6 || bz < 6 || bx >= WORLD_W - 6 || bz >= WORLD_W - 6) return 0;
  if (world_get(bx, sea_y, bz) != BLOCK_WATER) return 0;
  if (g_blocks[world_get(bx, sea_y + 1, bz)].flags & BF_SOLID) return 0;
  if (g_blocks[world_get(bx, sea_y + 2, bz)].flags & BF_SOLID) return 0;
  return 1;
}

/* 1 if a boat's hull footprint fits cleanly on open water at (x, z). */
static int boat_open(int sea_y, int x, int z){
  if (!water_cell(sea_y, x >> FIX_SHIFT, z >> FIX_SHIFT)) return 0;
  if (!water_cell(sea_y, (x + HULL_RAD) >> FIX_SHIFT, z >> FIX_SHIFT)) return 0;
  if (!water_cell(sea_y, (x - HULL_RAD) >> FIX_SHIFT, z >> FIX_SHIFT)) return 0;
  if (!water_cell(sea_y, x >> FIX_SHIFT, (z + HULL_RAD) >> FIX_SHIFT)) return 0;
  if (!water_cell(sea_y, x >> FIX_SHIFT, (z - HULL_RAD) >> FIX_SHIFT)) return 0;
  return 1;
}

/* Detect the water surface y at or right beside a prop at (px, py, pz), or -1 if dry. */
static int find_water_y(int px, int py, int pz){
  int bx = px >> FIX_SHIFT;
  int by = py >> FIX_SHIFT;
  int bz = pz >> FIX_SHIFT;
  int best = -1;
  for (int dz = -2; dz <= 2; ++dz){
    for (int dx = -2; dx <= 2; ++dx){
      for (int y = by + 1; y >= by - 3; --y){
        if (y < 2 || y >= WORLD_H - 3) continue;
        if (world_get(bx + dx, y, bz + dz) == BLOCK_WATER &&
            world_get(bx + dx, y + 1, bz + dz) == BLOCK_AIR){
          if (y > best) best = y;
          break;
        }
      }
    }
  }
  return best;
}

/* Find the nearest clean open-water mooring point within 2 blocks of (px, pz). */
static void find_open_home(int sea_y, int px, int pz, int* hx, int* hz){
  if (boat_open(sea_y, px, pz)){
    *hx = px;
    *hz = pz;
    return;
  }
  int best_d = 99999999;
  int bx = px;
  int bz = pz;
  for (int oz = -4; oz <= 4; ++oz){
    for (int ox = -4; ox <= 4; ++ox){
      int tx = px + ox * 24000;
      int tz = pz + oz * 24000;
      if (!boat_open(sea_y, tx, tz)) continue;
      int d = ox * ox + oz * oz;
      if (d < best_d){
        best_d = d;
        bx = tx;
        bz = tz;
      }
    }
  }
  *hx = bx;
  *hz = bz;
}

/* Pick an initial open-water heading from (hx, hz), keeping prop_yaw if clear ahead. */
static int find_open_yaw(int sea_y, int hx, int hz, int prop_yaw){
  /* On the island pier, face straight SW through the hollow sea stack arch;
   * in the Still Sea, face NW along the procession of underwater lights. */
  if (st.world == WORLD_ISLAND && fx_abs(hx - (70 << FIX_SHIFT)) < 6 << FIX_SHIFT &&
      fx_abs(hz - (169 << FIX_SHIFT)) < 6 << FIX_SHIFT) return 1625;
  if (st.world == WORLD_STILL_SEA && fx_abs(hx - (114 << FIX_SHIFT)) < 6 << FIX_SHIFT &&
      fx_abs(hz - (197 << FIX_SHIFT)) < 6 << FIX_SHIFT) return 2400;
  int best_yaw = prop_yaw & ANGLE_MASK;
  int best_run = -1;
  for (int k = 0; k < 16; ++k){
    int a = (prop_yaw + k * 256) & ANGLE_MASK;
    int c = fx_cos(a);
    int s = fx_sin(a);
    int run = 0;
    for (int step = 1; step <= 8; ++step){
      if (boat_open(sea_y, hx + c * step, hz + s * step)) run += 1;
      else break;
    }
    if (k == 0 && run >= 5) return a;
    if (run > best_run){
      best_run = run;
      best_yaw = a;
    }
  }
  return best_yaw;
}

/* Gently push a boat toward open water if it ever gets wedged against rocks. */
static void boat_unstick(struct Boat* b){
  static short dx8[8] = {1, 1, 0, -1, -1, -1, 0, 1};
  static short dz8[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  int bx = b->x >> FIX_SHIFT;
  int bz = b->z >> FIX_SHIFT;
  int best_d = -1;
  int best_open = 0;
  for (int d = 0; d < 8; ++d){
    int score = 0;
    for (int step = 1; step <= 3; ++step){
      if (water_cell(b->sea_y, bx + dx8[d] * step, bz + dz8[d] * step)) score += 1;
      else break;
    }
    if (score > best_open){
      best_open = score;
      best_d = d;
    }
  }
  if (best_d >= 0){
    b->x += dx8[best_d] * 5000;
    b->z += dz8[best_d] * 5000;
  }
}

/* Gentle wave bobbing offset in 16.16 blocks. */
static int boat_bob(int idx){
  return fx_sin((g_ticks * 18 + idx * 911) & ANGLE_MASK) >> 4;
}

/* Keep the interactive signal on the nearest point of the boat's hull toward the
 * player so E reaches ~5 blocks from the centre (including from high piers above). */
static void sync_signal(struct Boat* b){
  if (!b->sig) return;
  if (b->aboard){
    b->sig->x = b->x;
    b->sig->z = b->z;
    b->sig->y = pl.y + FIX_ONE;
  } else {
    int dx = fx_clamp(pl.x - b->x, -(2 << FIX_SHIFT), 2 << FIX_SHIFT);
    int dz = fx_clamp(pl.z - b->z, -(2 << FIX_SHIFT), 2 << FIX_SHIFT);
    int base_y = (b->sea_y << FIX_SHIFT) + FIX_ONE + FIX_HALF;
    int dy = fx_clamp((pl.y + FIX_ONE) - base_y, -32768, 150000);
    b->sig->x = b->x + dx;
    b->sig->z = b->z + dz;
    b->sig->y = base_y + dy;
  }
  b->sig->yaw = (short)((b->yaw16 >> 4) & ANGLE_MASK);
}

/* Pin the player onto the boat's aft thwart so the bow and both sweeping oars sit in view. */
static void seat_player(struct Boat* b, int idx){
  int a = (b->yaw16 >> 4) & ANGLE_MASK;
  int c = fx_cos(a);
  int s = fx_sin(a);
  pl.x = b->x - fx_mul(c, 48000);
  pl.z = b->z - fx_mul(s, 48000);
  pl.y = (b->sea_y << FIX_SHIFT) + 54000 + (boat_bob(idx) >> 1);
  pl.vx = 0;
  pl.vy = 0;
  pl.vz = 0;
  pl.ground = 1;
  pl.wet = 0;
  pl.air = 0;
  pl.climbing = 0;
  pl.glide = 0;
  pl.stride = 0;
}

/* Return a boat cleanly to its home mooring. */
static void boat_moor(struct Boat* b){
  b->x = b->home_x;
  b->z = b->home_z;
  b->yaw16 = b->home_yaw << 4;
  b->spd = 0;
  b->ang = 0;
  b->aboard = 0;
  b->stroke = 0;
  b->rowing = 0;
  b->stuck = 0;
  b->cool = 0;
  sync_signal(b);
}

/* Seat the player in boat `idx` with boarding sound and foam splash. */
static void board_boat(struct Boat* b, int idx, int keep_yaw){
  if (boat_active >= 0 && boat_active < boat_count){
    boats[boat_active].aboard = 0;
    sync_signal(&boats[boat_active]);
  }
  b->aboard = 1;
  b->stuck = 0;
  b->cool = 0;
  boat_active = idx;
  if (!keep_yaw){
    pl.yaw = b->yaw16;
    pl.pitch = -800;
  }
  seat_player(b, idx);
  sync_signal(b);
  audio_effect(SFX_STEP_WOOD, 110);
  audio_effect(SFX_STEP_WATER, 70);
  spark_burst(b->x, ((b->sea_y + 1) << FIX_SHIFT) + 4000, b->z, 0xEFF, 10, 1800, 2);
}

/* Emit foam wake sparks behind the stern or off the dipping oar blades. */
static void wake_sparks(struct Boat* b, int oar_dip){
  int a = (b->yaw16 >> 4) & ANGLE_MASK;
  int c = fx_cos(a);
  int s = fx_sin(a);
  int wy = ((b->sea_y + 1) << FIX_SHIFT) + 2000;
  if (oar_dip){
    for (int side = -1; side <= 1; side += 2){
      int ox = b->x + fx_mul(-s * side, 82000);
      int oz = b->z + fx_mul(c * side, 82000);
      for (int k = 0; k < 3; ++k){
        int vx = -fx_mul(c, 1200) + fx_random(&g_seed, 1400) - 700;
        int vz = -fx_mul(s, 1200) + fx_random(&g_seed, 1400) - 700;
        spark(ox, wy, oz, vx, 900 + fx_random(&g_seed, 900), vz, k ? 0xEFF : 0xDFB, 28 + fx_random(&g_seed, 16), 2);
      }
    }
    return;
  }
  int sx = b->x - fx_mul(c, 92000);
  int sz = b->z - fx_mul(s, 92000);
  int side = (g_ticks & 4) ? 1 : -1;
  int wx = sx + fx_mul(-s * side, 26000) + fx_random(&g_seed, 12000) - 6000;
  int wz = sz + fx_mul(c * side, 26000) + fx_random(&g_seed, 12000) - 6000;
  spark(wx, wy, wz, fx_mul(-s * side, 550), 350 + fx_random(&g_seed, 350), fx_mul(c * side, 550), 0xEFF, 34, 2);
}

/* 1 if (bx, by, bz) is a dry, solid, standable landing block with 2 blocks of air. */
static int dry_landing(int sea_y, int bx, int by, int bz){
  if (bx < 2 || bz < 2 || bx >= WORLD_W - 2 || bz >= WORLD_W - 2) return 0;
  if (by < sea_y || by > sea_y + 3) return 0;
  if (!(g_blocks[world_get(bx, by, bz)].flags & BF_SOLID)) return 0;
  if (g_blocks[world_get(bx, by + 1, bz)].flags & BF_SOLID) return 0;
  if (g_blocks[world_get(bx, by + 2, bz)].flags & BF_SOLID) return 0;
  if (world_get(bx, by + 1, bz) == BLOCK_WATER) return 0;
  return 1;
}

/* Step cleanly out of a boat onto nearby pier/land (up to 3.3 blocks away), or into the sea. */
static void disembark(struct Boat* b){
  int base = (pl.yaw >> 4) & ANGLE_MASK;
  static int radii[3] = {92000, 155000, 215000};
  /* Prefer a nearby plank pier/jetty first, then any dry shore or rock shelf. */
  for (int pass = 0; pass < 2; ++pass){
    for (int dist = 0; dist < 3; ++dist){
      int rad = radii[dist];
      for (int k = 0; k < 16; ++k){
        int ang = (base + (k & 1 ? (k + 1) / 2 : -k / 2) * 256) & ANGLE_MASK;
        int tx = b->x + fx_mul(fx_cos(ang), rad);
        int tz = b->z + fx_mul(fx_sin(ang), rad);
        int bx = tx >> FIX_SHIFT;
        int bz = tz >> FIX_SHIFT;
        for (int by = b->sea_y + 3; by >= b->sea_y; --by){
          if (!dry_landing(b->sea_y, bx, by, bz)) continue;
          int mat = world_get(bx, by, bz);
          if (pass == 0 && mat != BLOCK_PLANKS && mat != BLOCK_OLD_SLAB) continue;
          pl.x = (bx << FIX_SHIFT) + FIX_HALF;
          pl.y = (by + 1) << FIX_SHIFT;
          pl.z = (bz << FIX_SHIFT) + FIX_HALF;
          pl.vx = 0;
          pl.vy = 0;
          pl.vz = 0;
          pl.ground = 1;
          audio_effect(mat == BLOCK_PLANKS ? SFX_STEP_WOOD : SFX_LAND, 80);
          return;
        }
      }
    }
  }
  for (int k = 0; k < 8; ++k){
    int ang = (base + k * 512) & ANGLE_MASK;
    int tx = b->x + fx_mul(fx_cos(ang), 98000);
    int tz = b->z + fx_mul(fx_sin(ang), 98000);
    if (water_cell(b->sea_y, tx >> FIX_SHIFT, tz >> FIX_SHIFT)){
      pl.x = tx;
      pl.y = (b->sea_y << FIX_SHIFT) + 20000;
      pl.z = tz;
      pl.vx = 0;
      pl.vy = 0;
      pl.vz = 0;
      audio_effect(SFX_DIVE_IN, 95);
      spark_burst(tx, ((b->sea_y + 1) << FIX_SHIFT) + 4000, tz, 0xEFF, 14, 2400, 3);
      return;
    }
  }
  pl.x = b->x;
  pl.y = (b->sea_y + 1) << FIX_SHIFT;
  pl.z = b->z;
  pl.vx = 0;
  pl.vy = 0;
  pl.vz = 0;
}

void boat_begin(void){
  boat_count = 0;
  boat_active = -1;
  boat_tolled = 0;
  boat_echo = 0;
  /* Claim every `rowing_boat` prop that lies in or adjacent to water in this world. */
  for (int i = 0; i < thing_count && boat_count < BOATS_MAX; ++i){
    struct Thing* p = &things[i];
    if (p->kind != THING_PROP || p->model != MODEL_ROWING_BOAT) continue;
    int sea_y = find_water_y(p->x, p->y, p->z);
    if (sea_y < 0) continue;
    struct Boat* b = &boats[boat_count];
    b->sea_y = sea_y;
    find_open_home(sea_y, p->x, p->z, &b->home_x, &b->home_z);
    b->home_yaw = find_open_yaw(sea_y, b->home_x, b->home_z, p->yaw);
    /* Hide the static ghost prop and attach a live usable signal. */
    p->kind = 0;
    b->sig = thing_new(THING_SIGNAL, b->home_x, ((sea_y + 2) << FIX_SHIFT) + 16384, b->home_z);
    if (b->sig){
      b->sig->number = (short)(BOAT_SIGNAL_BASE + boat_count);
      b->sig->d = 1;
      b->sig->model = -1;
    }
    boat_moor(b);
    boat_count += 1;
  }
}

int boat_rows(void){ return boat_active >= 0 && boats[boat_active].aboard; }

void boat_use(struct Thing* t){
  if (!t || t->kind != THING_SIGNAL) return;
  int idx = t->number - BOAT_SIGNAL_BASE;
  if (idx < 0 || idx >= boat_count) return;
  struct Boat* b = &boats[idx];
  if (!b->aboard){
    board_boat(b, idx, 0);
  } else {
    b->aboard = 0;
    b->rowing = 0;
    b->cool = 50;
    boat_active = -1;
    disembark(b);
    sync_signal(b);
  }
}

void boat_tick(void){
  if (!boat_count) return;

  if (boat_echo > 0){
    boat_echo -= 1;
    if (boat_echo == 0) audio_effect(SFX_SURFACE, 32);
  }

  for (int i = 0; i < boat_count; ++i){
    struct Boat* b = &boats[i];
    if (!b->sig) continue;

    /* Empty boat: damp any residual glide, catch anyone who jumps/falls into the hull,
     * keep the pier-reach signal updated, and return to mooring if abandoned far away. */
    if (!b->aboard){
      if (b->cool > 0) b->cool -= 1;
      if (b->spd){
        int a = (b->yaw16 >> 4) & ANGLE_MASK;
        int nx = b->x + fx_mul(fx_cos(a), b->spd);
        int nz = b->z + fx_mul(fx_sin(a), b->spd);
        if (boat_open(b->sea_y, nx, b->z)) b->x = nx;
        if (boat_open(b->sea_y, b->x, nz)) b->z = nz;
        b->spd -= b->spd >> 4;
        if (fx_abs(b->spd) < 60) b->spd = 0;
      }
      /* Whoever jumps or falls into the hull is in the boat automatically. */
      if (!b->cool && !pl.lost && boat_active < 0 &&
          pl.y >= (b->sea_y << FIX_SHIFT) - 16000 &&
          pl.y <= ((b->sea_y + 2) << FIX_SHIFT) &&
          fx_abs(pl.x - b->x) < (2 << FIX_SHIFT) &&
          fx_abs(pl.z - b->z) < (2 << FIX_SHIFT)){
        int a = (b->yaw16 >> 4) & ANGLE_MASK;
        int c = fx_cos(a);
        int s = fx_sin(a);
        int rx = pl.x - b->x;
        int rz = pl.z - b->z;
        int along = fx_mul(rx, c) + fx_mul(rz, s);
        int across = fx_mul(rz, c) - fx_mul(rx, s);
        if (fx_abs(along) < 114000 && fx_abs(across) < 64000 && (!pl.ground || pl.vy < -400 || pl.wet)){
          board_boat(b, i, 1);
          continue;
        }
      }
      if (fx_abs(pl.x - b->x) < (6 << FIX_SHIFT) && fx_abs(pl.z - b->z) < (6 << FIX_SHIFT)) sync_signal(b);
      if (((g_ticks + i * 7) & 31) == 0 &&
          (fx_abs(b->x - b->home_x) > 4 << FIX_SHIFT || fx_abs(b->z - b->home_z) > 4 << FIX_SHIFT)){
        int far_boat = fx_near_hypot(pl.x - b->x, pl.z - b->z) >> FIX_SHIFT;
        int far_pier = fx_near_hypot(pl.x - b->home_x, pl.z - b->home_z) >> FIX_SHIFT;
        if (far_boat > 72 || (far_pier < 16 && far_boat > 28)) boat_moor(b);
      }
      continue;
    }

    /* Release cleanly if the player faded, drowned, or travelled away. */
    if (pl.lost || fx_near_hypot(pl.x - b->x, pl.z - b->z) > 6 << FIX_SHIFT){
      b->aboard = 0;
      boat_active = -1;
      sync_signal(b);
      continue;
    }

    /* Decode W/S (ahead) and A/D (turn) from the impulse player_tick gave pl.vx/vz. */
    int pa = (pl.yaw >> 4) & ANGLE_MASK;
    int pc = fx_cos(pa);
    int ps = fx_sin(pa);
    int fwd_in = fx_mul(pl.vx, pc) + fx_mul(pl.vz, ps);
    int side_in = fx_mul(pl.vz, pc) - fx_mul(pl.vx, ps);
    int ahead = fwd_in > 320 ? 1 : fwd_in < -320 ? -1 : 0;
    int turn_in = side_in > 320 ? 1 : side_in < -320 ? -1 : 0;

    /* Heavy rotational inertia; turning carries the player's heading with the bow. */
    int want_ang = turn_in * TURN_MAX;
    b->ang += (want_ang - b->ang) >> 4;
    if (!turn_in && fx_abs(b->ang) < 8) b->ang = 0;
    b->yaw16 = (b->yaw16 + b->ang) & 65535;
    pl.yaw = (pl.yaw + b->ang) & 65535;

    /* Rhythmic oar stroke cycle: surge on power pull, glide smoothly on recovery. */
    if (ahead || turn_in){
      b->rowing = 24;
      b->stroke = (b->stroke + 1) % STROKE_LEN;
      int power = b->stroke >= 4 && b->stroke <= 24;
      if (ahead > 0){
        int target = power ? ROW_MAX : (ROW_MAX * 3) >> 2;
        b->spd += (target - b->spd) >> (power ? 4 : 6);
      } else if (ahead < 0){
        int target = power ? BACK_MAX : BACK_MAX >> 1;
        b->spd += (target - b->spd) >> 4;
      } else {
        b->spd -= b->spd >> 5;
      }
      if (b->stroke == 5){
        audio_effect(SFX_SWIM, ahead ? 68 : 44);
        wake_sparks(b, 1);
        if (st.world == WORLD_ISLAND && fx_near_hypot(b->x - STACK_X, b->z - STACK_Z) < 11 << FIX_SHIFT) boat_echo = 14;
      } else if (b->stroke == 23){
        audio_effect(SFX_STEP_WATER, 32);
      }
    } else {
      if (b->rowing > 0) b->rowing -= 1;
      b->spd -= b->spd >> 6;
      if (fx_abs(b->spd) < 40) b->spd = 0;
    }

    /* Advance along heading with independent X/Z sliding against rocks and shores. */
    int a = (b->yaw16 >> 4) & ANGLE_MASK;
    int vx = fx_mul(fx_cos(a), b->spd);
    int vz = fx_mul(fx_sin(a), b->spd);
    int moved = 0;
    if (vx){
      if (boat_open(b->sea_y, b->x + vx, b->z)){ b->x += vx; moved = 1; }
      else b->spd = (b->spd * 3) >> 2;
    }
    if (vz){
      if (boat_open(b->sea_y, b->x, b->z + vz)){ b->z += vz; moved = 1; }
      else b->spd = (b->spd * 3) >> 2;
    }
    if (!boat_open(b->sea_y, b->x, b->z) || (!moved && ahead)){
      b->stuck += 1;
      if (b->stuck > 6){
        boat_unstick(b);
        b->stuck = 0;
      }
    } else {
      b->stuck = 0;
    }

    if (fx_abs(b->spd) > 1200 && (g_ticks % 5 == 0)) wake_sparks(b, 0);

    if (st.world == WORLD_ISLAND && !boat_tolled &&
        fx_near_hypot(b->x - STEEPLE_X, b->z - STEEPLE_Z) < 18 << FIX_SHIFT){
      boat_tolled = 1;
      sound_at(SFX_BELL_2, STEEPLE_X, 41 << FIX_SHIFT, STEEPLE_Z, 115);
    }

    seat_player(b, i);
    sync_signal(b);
  }
}

void boat_draw(struct Frame* f){
  if (!boat_count) return;
  for (int i = 0; i < boat_count && f->models < DRAWN_MODELS; ++i){
    struct Boat* b = &boats[i];
    if (!b->sig) continue;
    if (fx_near_hypot(b->x - pl.x, b->z - pl.z) > 84 << FIX_SHIFT) continue;
    struct ModelDraw* m = &f->model[f->models++];
    m->model = MODEL_ROWING_BOAT;
    if (b->aboard && b->rowing > 0){
      int phase = b->stroke < 12 ? 0 : b->stroke < 28 ? 1 : 2;
      m->pose = (short)(POSE_ROWING_BOAT_ROW + phase);
    } else {
      m->pose = POSE_ROWING_BOAT_IDLE;
    }
    m->x = b->x;
    m->y = (b->sea_y << FIX_SHIFT) + 28000 + boat_bob(i);
    m->z = b->z;
    m->yaw = (short)((b->yaw16 >> 4) & ANGLE_MASK);
    m->hue = HUE_OWN;
    m->bright = 0;
  }
}
