/* First-person hands, tools, held block, lamp health, bell, kite, and helm.
 *
 * Drives all visible player hand motion from player state in game.h: gentle
 * breathing when still, figure-of-eight walking sway, turning inertia, jump
 * lift and landing dip, pick swings with hit-stop and hard-block bounce,
 * 6-tick lower/raise transitions between pick and held block cube, multi-stage
 * lamp flame reflecting pl.lamp health, and special poses for swimming,
 * climbing, gliding with the kite, steering a helm, touching things, and
 * ringing the bell of the Hush.
 */
#include "game.h"
#include "held.h"

int hands_reach;                     /* set to 1 when the player touches something with E */

static int sway_x;                   /* figure-of-eight walk offset, 24.8 pixels */
static int sway_y;
static int move_amp;                 /* eased walk/run amplitude, 24.8 pixels */
static int lag_x;                    /* turning inertia offset, 24.8 pixels */
static int lag_y;
static int air_y;                    /* jump lift and landing dip, 24.8 pixels */
static int land_dip;
static int prev_yaw;
static int prev_pitch;
static int prev_ground;
static int prev_vy;
static int prev_lamp;
static int init_done;

static int swap_t;                   /* 0 raised .. 6 lowered out of sight */
static int swap_down;                /* 1 while lowering to switch held item */
static int shown_block;              /* 1 holding a block cube, 0 holding pick/bare hand */
static int shown_kind;
static int shown_pick;

static int reach_t;                  /* 24-tick left-hand reach when touching with E */
static int ring_t;                   /* 24-tick bell ring animation */
static int flare_t;                  /* gentle lamp flare when light returns */
static int swim_ph;                  /* underwater stroke phase */

/* Start the 24-tick bell-ringing motion in the left hand. */
void hands_ring(void){
  ring_t = 24;
}

/* Push one flat held sprite onto the frame, darkened by fade eighths. */
static void put_held(struct Frame* f, int what, int x, int y, int dark){
  if (f->flats >= FLATS_MAX) return;
  struct Flat* t = &f->flat[f->flats];
  f->flats += 1;
  t->kind = FLAT_HELD;
  t->what = (short)what;
  t->x = (short)x;
  t->y = (short)y;
  t->w = 0;
  t->h = 0;
  t->colour = 0;
  t->fade = (short)fx_clamp(dark, 0, 7);
}

/* Push one small isometric block cube resting in the cupped right hand. */
static void put_cube(struct Frame* f, int block_kind, int x, int y, int dark){
  if (f->flats >= FLATS_MAX) return;
  struct Flat* t = &f->flat[f->flats];
  f->flats += 1;
  t->kind = FLAT_CUBE;
  t->what = (short)block_kind;
  t->x = (short)x;
  t->y = (short)y;
  t->w = 0;
  t->h = 0;
  t->colour = 0;
  t->fade = (short)fx_clamp(dark, 0, 6);
}

/* Wrap a 16-bit angle difference into [-32768, 32767]. */
static int wrap_yaw(int d){
  return ((d + 32768) & 65535) - 32768;
}

/* Advance all eased hand motion, swap transitions, and timers by one 60 Hz tick. */
void hands_tick(void){
  if (!init_done){
    prev_yaw = pl.yaw;
    prev_pitch = pl.pitch;
    prev_ground = pl.ground;
    prev_vy = pl.vy;
    prev_lamp = pl.lamp;
    shown_pick = st.pick;
    shown_kind = st.count[st.slot] ? st.kind[st.slot] : 0;
    shown_block = shown_kind ? 1 : 0;
    init_done = 1;
  }

  /* Detect landing impact for a smooth damped dip. */
  if (!prev_ground && pl.ground && prev_vy < -1500){
    land_dip = fx_clamp((-prev_vy) >> 4, 2 * 256, 7 * 256);
  }
  if (land_dip > 0){
    land_dip -= (land_dip + 7) >> 3;
    if (land_dip < 16) land_dip = 0;
  }

  /* Walk and run figure-of-eight sway; completely still when standing. */
  int spd = fx_near_hypot(pl.vx, pl.vz);
  int target_amp = 0;
  if (pl.ground && !pl.steers && !pl.climbing && spd > 500){
    target_amp = spd > 6200 ? 960 : 540;         /* ~2.1 px walk (< 3 px), ~3.7 px run */
  }
  move_amp += (target_amp - move_amp) >> 3;
  if (target_amp == 0 && move_amp < 24) move_amp = 0;

  if (move_amp > 0){
    int ph = (pl.stride >> 5) & ANGLE_MASK;
    int tx = (fx_sin(ph) * move_amp) >> FIX_SHIFT;
    int ty = (fx_sin((ph * 2) & ANGLE_MASK) * ((move_amp * 3) >> 2)) >> FIX_SHIFT;
    sway_x += (tx - sway_x) >> 2;
    sway_y += (ty - sway_y) >> 2;
  } else {
    sway_x -= sway_x >> 2;
    sway_y -= sway_y >> 2;
    if (fx_abs(sway_x) < 16) sway_x = 0;
    if (fx_abs(sway_y) < 16) sway_y = 0;
  }

  /* Gentle upward lift when jumping and soft settling in air. */
  int target_air = 0;
  if (!pl.ground && !pl.climbing && pl.wet < 2 && !pl.glide){
    target_air = fx_clamp((-pl.vy) >> 5, -5 * 256, 5 * 256);
  }
  air_y += (target_air - air_y) >> 3;
  if (target_air == 0 && fx_abs(air_y) < 16) air_y = 0;

  /* Turning lag eases a few pixels behind yaw and pitch changes. */
  int dyaw = wrap_yaw(pl.yaw - prev_yaw);
  int dpitch = pl.pitch - prev_pitch;
  int wish_lx = fx_clamp((-dyaw) >> 2, -6 * 256, 6 * 256);
  int wish_ly = fx_clamp(dpitch >> 3, -4 * 256, 4 * 256);
  lag_x += (wish_lx - lag_x) >> 3;
  lag_y += (wish_ly - lag_y) >> 3;
  if (dyaw == 0 && fx_abs(lag_x) < 20) lag_x = 0;
  if (dpitch == 0 && fx_abs(lag_y) < 20) lag_y = 0;

  /* Underwater slow stroke phase. */
  if (pl.wet == 2) swim_ph = (swim_ph + 36) & ANGLE_MASK;

  /* Touching with E: explicit hands_reach flag or non-dig swing near a thing. */
  if (hands_reach || (pl.swing == 1 && !pl.dig && thing_near && reach_t == 0)){
    reach_t = 24;
    hands_reach = 0;
  }
  if (reach_t > 0) reach_t -= 1;
  if (ring_t > 0) ring_t -= 1;

  /* Lamp recovery flare when light returns near a lamp post. */
  if (!pl.lost && pl.lamp > prev_lamp + 400) flare_t = 24;
  else if (flare_t > 0) flare_t -= 1;

  /* Right-hand swap transition (6 ticks down, swap, 6 ticks up) between pick and block. */
  int slot_kind = st.count[st.slot] ? st.kind[st.slot] : 0;
  int want_block = (slot_kind != 0 && pl.swing == 0 && pl.dig == 0) ? 1 : 0;
  int want_pick = st.pick;
  int mismatch = (want_block != shown_block)
    || (want_block && slot_kind != shown_kind)
    || (!want_block && want_pick != shown_pick);

  /* Immediate swap on dig start so the pick is visible before impact at tick 6. */
  if ((pl.swing > 0 || pl.dig > 0) && shown_block){
    shown_block = 0;
    shown_pick = want_pick;
    swap_t = 3;
    swap_down = 0;
  } else if (mismatch && !swap_down){
    swap_down = 1;
  }

  if (swap_down){
    swap_t += 1;
    if (swap_t >= 6){
      swap_t = 6;
      swap_down = 0;
      shown_block = want_block;
      shown_kind = slot_kind;
      shown_pick = want_pick;
    }
  } else if (swap_t > 0){
    swap_t -= 1;
  }

  prev_yaw = pl.yaw;
  prev_pitch = pl.pitch;
  prev_ground = pl.ground;
  prev_vy = pl.vy;
  prev_lamp = pl.lamp;
}

/* Choose the left-hand lamp sprite that communicates current pl.lamp health. */
static int lamp_sprite(int* jitter_x, int* jitter_y){
  *jitter_x = 0;
  *jitter_y = 0;
  if (pl.lost) return HELD_LAMP_DARK;
  int full = lamp_full();
  if (pl.lamp < (4 << FIX_SHIFT)){
    /* Guttering below 4 blocks: irregular sputtering spark and slight tremble. */
    int fl = (g_ticks * 13 + (g_ticks >> 2)) & 7;
    if (fl < 2) *jitter_x = -1;
    else if (fl == 5) *jitter_y = 1;
    return fl < 3 ? HELD_LAMP_GUTTER_1 : HELD_LAMP_GUTTER_0;
  }
  if (pl.lamp < (full * 32) / 100) return HELD_LAMP_LOW;
  if (pl.lamp < (full * 52) / 100) return HELD_LAMP_MID;
  if (pl.lamp < (full * 80) / 100) return HELD_LAMP_HIGH;
  if (flare_t > 0){
    *jitter_y = -2;
    return HELD_LAMP_FLARE;
  }
  return HELD_LAMP_0 + ((g_ticks / 16) % 3);
}

/* Draw the left-hand lamp or Hush bell with hurt jerk, reach, and ring motion. */
static void draw_left(struct Frame* f, int dark, int bx, int by){
  int lx = 4 - bx;
  int ly = 168 + by;

  /* Underwater slow drift. */
  if (pl.wet == 2){
    lx += (fx_sin(swim_ph) * 5) >> FIX_SHIFT;
    ly += (fx_cos(swim_ph) * 4) >> FIX_SHIFT;
  }

  /* Touching a lamp post or interactive thing with E (24 ticks). */
  if (reach_t > 0){
    int p = 24 - reach_t;
    int ext = p < 10 ? (p * 256) / 10 : p < 14 ? 256 : ((24 - p) * 256) / 10;
    lx += (ext * 28) >> 8;
    ly -= (ext * 14) >> 8;
  }

  /* Outside in the sunlit meadow: no lamp in the left hand. */
  if (st.world == WORLD_MEADOW) return;

  /* The Hush with dark heart: no lamp, bell only once GIFT_BELL is owned. Anywhere else
   * the bell takes the lamp's place while it rings. */
  int hushed = st.world == WORLD_HUSH && !(HERE->suns & 1);
  if (hushed && !(st.gifts & GIFT_BELL)) return;
  if (hushed || ring_t > 0){
    int b_pose = HELD_BELL_0;
    if (ring_t > 0){
      if (ring_t > 17){
        b_pose = HELD_BELL_1;
        lx -= 2;
        ly -= 3;
      } else if (ring_t > 8){
        b_pose = HELD_BELL_2;
        lx += 6;
        ly -= 5;
      } else {
        b_pose = HELD_BELL_0;
        lx += ring_t >> 2;
      }
    }
    put_held(f, b_pose, lx, ly, dark);
    return;
  }

  /* Hurt jerk on the lamp during ticks 1..14 of pl.hurt. */
  if (pl.hurt > 0 && pl.hurt < 16){
    int k = 16 - pl.hurt;
    lx -= (k >> 1) + ((pl.hurt & 1) ? 2 : -1);
    ly += (k >> 1) + ((pl.hurt & 2) ? 1 : -1);
  }

  int jx = 0;
  int jy = 0;
  int sp = lamp_sprite(&jx, &jy);
  int ldark = pl.lost ? fx_min(dark + 1, 6) : 0;
  if (!pl.lost && pl.lamp < (4 << FIX_SHIFT)) ldark = 1;
  put_held(f, sp, lx + jx, ly + jy, ldark);
}

void hands_flare(void){ flare_t = 60; }

void hands_lamp(struct Frame* f){
  int jx = 0;
  int jy = 0;
  int sp = lamp_sprite(&jx, &jy);
  put_held(f, sp, 4 + jx, 168 + jy, 0);
}

/* Draw the right hand: pick with swing/bounce, cupped block cube, or bare hand. */
static void draw_right(struct Frame* f, int dark, int bx, int by){
  int rx = 232 + bx;
  int ry = 152 + by + swap_t * 6;

  /* Underwater slow swimming stroke when not actively swinging a pick. */
  if (pl.wet == 2 && pl.swing == 0){
    int sx = (fx_cos(swim_ph) * 8) >> FIX_SHIFT;
    int sy = (fx_sin(swim_ph) * 6) >> FIX_SHIFT;
    put_held(f, HELD_HAND_0, rx - 4 + sx, ry + 6 + sy, dark);
    return;
  }

  /* Block held in the cupped right hand, thrusting forward when placing (pl.wait). */
  if (shown_block && shown_kind){
    int px = 0;
    int py = 0;
    if (pl.wait > 0){
      /* pl.wait starts at 11 and counts down: quick forward thrust then smooth return. */
      int w = pl.wait;
      int thrust = w >= 8 ? (12 - w) * 3 : (w * 9) / 8;
      px = -thrust;
      py = -(thrust + (thrust >> 1));
    }
    put_held(f, HELD_BLOCK_HAND, rx + px, ry + py, dark);
    put_cube(f, shown_kind, rx + px + 41, ry + py + 40, dark);
    return;
  }

  int base = shown_pick ? (shown_pick - 1) * 6 : HELD_HAND_0;
  int pose = 0;
  int ox = 0;
  int oy = 0;

  if (pl.swing > 0){
    int s = pl.swing;
    if (pl.aim == 2){
      /* Too hard for this pick: stops short at tick 6 and trembles in recoil. */
      if (s == 1) pose = 1;
      else if (s <= 3) pose = 2;
      else if (s <= 5) pose = 3;
      else if (s <= 10){
        pose = 3;
        ox = 6 + ((s & 1) ? 2 : -2);
        oy = -4 + ((s & 2) ? 2 : -1);
      } else {
        pose = 5;
        ox = 2;
      }
    } else {
      /* Crisp swing: quick draw back, exact hit at tick 6, hair of a stop on aim. */
      if (s == 1) pose = 1;
      else if (s <= 3) pose = 2;
      else if (s <= 5) pose = 3;
      else if (s == 6 || (s == 7 && pl.aim == 1)){
        pose = 4;
        ox = -3;
        oy = 2;
      } else if (s <= 10) pose = 5;
      else pose = 0;
    }
  } else if (pl.wait > 0){
    /* Bare-hand push when placing with an empty slot transition. */
    pose = pl.wait > 6 ? 3 : 5;
  }

  put_held(f, base + pose, rx + ox, ry + oy, dark);
}

/* Emit all first-person held sprites for the current frame. */
void hands_draw(struct Frame* f){
  int light = fx_max(light_here(pl.x >> FIX_SHIFT, (pl.y + FIX_ONE) >> FIX_SHIFT, pl.z >> FIX_SHIFT), pl.lamp >> 12);
  int dark = fx_clamp(6 - light / 30, 0, 5);

  /* Quiet breathing: 1 pixel every two seconds when standing still. */
  int breath = (fx_sin((g_ticks * 34) & ANGLE_MASK) * 256) >> FIX_SHIFT;
  int bx = (sway_x + lag_x) >> 8;
  int by = (sway_y + lag_y + air_y + land_dip + breath) >> 8;

  /* Gliding with the kite: canopy cloth across upper edge, both hands on the bar. */
  if (pl.glide){
    int trem = ((g_ticks >> 2) & 1);
    put_held(f, HELD_KITE_0 + trem, 0, (g_ticks & 4) ? -1 : 0, dark > 2 ? dark - 1 : dark);
    put_held(f, HELD_KITE_BAR, 90 + (lag_x >> 8), 189 + (breath >> 8) + trem, dark);
    return;
  }

  /* Steering a floating ship's helm: both hands low in the middle on the wheel. */
  if (pl.steers){
    int turned = fx_abs(lag_x) > 300 ? 1 : 0;
    put_held(f, HELD_HELM_0 + turned, 90 + (lag_x >> 9), 183 + (breath >> 8), dark);
    return;
  }

  /* Actively climbing a root or rope: bare hands reach up in turns; hanging still shows held tool/block. */
  if (pl.climbing && pl.vy != 0){
    int cph = (pl.y >> 5) & ANGLE_MASK;
    int lift = (fx_sin(cph) * 14) >> FIX_SHIFT;
    put_held(f, HELD_HAND_L, -4 + (lag_x >> 9), 156 + lift, dark);
    put_held(f, HELD_HAND_0, 234 + (lag_x >> 9), 156 - lift, dark);
    return;
  }

  draw_right(f, dark, bx, by);
  draw_left(f, dark, bx, by);
}
