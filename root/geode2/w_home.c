/* Small things that answer in and around the house on the island:
 *  1. The picture book on the table (part 1, book.c)
 *  2. The hearth (crackle when near, E pokes embers & sends sparks out the chimney)
 *  3. Doorway wind-chime (swings and tinkles softly when passing briskly through, or E)
 *  4. Coat on the hook (sways gently in the draft of the open door, or when one pulls at it)
 *  5. Perched songbirds on the garden fence (flush when run at, return later)
 *  6. Garden fireflies at night (drift toward a still lantern, scatter on movement)
 *  7. Frogs in the dry garden bed (quiet distant chirps, fall silent when approached)
 *  8. Brass spyglass on the headland (E looks through at magnified sky signs & moon)
 *
 * Called from w_island.c by four small hooks: home_begin, home_tick, home_draw,
 * home_use. Per-tick work stays under two dozen small objects. */
#include "game.h"
#include "models.h"

#define SIG_BOOK 90                  /* usable table book signal */
#define SIG_HEARTH 91                /* usable hearth firebox signal */
#define SIG_SPYGLASS 92              /* usable headland spyglass signal */
#define SIG_COAT 93                  /* the coat: whoever pulls at it sets it swinging */
#define SIG_CHIME 94                 /* the chime over the door: it rings */

/* House interior landmarks (tools/worlds/island/home.py). */
#define BOOK_X ((122 << FIX_SHIFT) + FIX_HALF)
#define BOOK_Y ((38 << FIX_SHIFT) + 57344)       /* small_table top = 14/16 blocks */
#define BOOK_Z ((148 << FIX_SHIFT) + FIX_HALF)
#define HEARTH_X ((124 << FIX_SHIFT) + 52000)
#define HEARTH_Y ((39 << FIX_SHIFT) + 16384)
#define HEARTH_Z ((151 << FIX_SHIFT) + FIX_HALF)
#define CHIMNEY_X ((126 << FIX_SHIFT) + FIX_HALF)
#define CHIMNEY_Y ((52 << FIX_SHIFT) + 16384)
#define CHIMNEY_Z ((151 << FIX_SHIFT) + FIX_HALF)
#define CHIME_X ((120 << FIX_SHIFT) + FIX_HALF)
#define CHIME_Y ((41 << FIX_SHIFT) + 60000)
#define CHIME_Z ((144 << FIX_SHIFT) + FIX_HALF)
#define SPY_X ((182 << FIX_SHIFT) + FIX_HALF)
#define SPY_Y (60 << FIX_SHIFT)
#define SPY_Z ((117 << FIX_SHIFT) + FIX_HALF)

/* ---- Hearth & chimney ---- */
static int hearth_poke;              /* ticks of lively hearth/chimney sparks remaining */

/* ---- Doorway wind-chime & swaying coat ---- */
static int chime_swing;              /* ticks of doorway chime oscillation remaining */
static int was_in_door;              /* 1 if player stood south of door z=144.5 last tick */
static struct Thing* coat_prop;      /* coat_on_hook prop inside the house, or NULL */
static int coat_base_yaw;
static int coat_ang;                 /* fixed-point pendulum angle (1/16 yaw unit) */
static int coat_vel;

/* ---- Perched songbirds on garden fence posts ---- */
#define BIRDS 3
struct Bird {
  int home_x;
  int home_y;
  int home_z;
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int yaw;
  int state;                         /* 0 perched, 1 flushing out, 2 away, 3 returning */
  int timer;
};
static struct Bird birds[BIRDS];

/* ---- Night fireflies over the garden beds ---- */
#define FLIES 10
struct Fly {
  int bx;
  int by;
  int bz;
  int x;
  int y;
  int z;
  int phase;
};
static struct Fly flies[FLIES];
static int garden_still;             /* ticks player stood still near garden at night */

/* ---- Frogs in the dry runnel bed ---- */
#define FROGS 2
struct Frog {
  int x;
  int y;
  int z;
  int yaw;
  int next_croak;
  int hop;
};
static struct Frog frogs[FROGS];

/* ---- Headland brass spyglass ---- */
static int spy_on;                   /* 1 while peering through the spyglass */
static int spy_guard;                /* ticks before E/W/S exits after entering */
static int spy_yaw;                  /* 4096 to the turn */
static int spy_pitch;                /* 4096 to the turn, positive up */

/* Mirror of island sky signs so the spyglass shows them magnified & crisp. */
#define SPY_SIGNS 7
#define SPY_STARS 8
#define SPY_DEG(n) ((n) * 1024 / 90)
static short spy_sign_world[SPY_SIGNS] = {
  WORLD_UNDERWOOD, WORLD_STILL_SEA, WORLD_DRIFT, WORLD_WORKS, WORLD_HUSH, WORLD_EMBER, WORLD_NURSERY
};
static short spy_sign_head[SPY_SIGNS] = {2560, 1580, 80, 3584, 3050, 512, 1024};
static short spy_sign_elev[SPY_SIGNS] = {27, 25, 28, 27, 33, 30, 34};
static short spy_sign_col[SPY_SIGNS] = {0x9F8, 0xFB5, 0xFFE, 0x5DF, 0xF8C, 0x56F, 0xDDF};
static short spy_sign_pts[112] = {
  0, -8, 0, -4, 0, 1, -3, 4, -6, 6, 3, 6, 6, 9, 9, 9,
  -10, -1, -7, 2, -4, 3, -1, 1, 2, -2, 5, -3, 8, -1, 11, 2,
  0, 9, -4, 4, 4, 4, 0, -2, 1, -5, -1, -8, 2, -11, 0, 3,
  0, 7, 5, 5, 7, 0, 5, -5, 0, -7, -5, -5, -7, 0, -5, 5,
  0, 8, -3, 5, 3, 5, -4, 0, 4, 0, -7, -5, 7, -5, 0, -8,
  0, 9, -2, 5, 3, 4, -5, 0, 4, 0, -4, -5, 3, -5, 0, -2,
  -6, -6, 0, -6, 6, -6, -6, 0, 6, 0, -4, 4, 4, 4, 0, 8
};

/* Dark moon position high over the north-east sea (heading ~3400, elevation 26 deg). */
#define MOON_HEAD 3400
#define MOON_ELEV SPY_DEG(26)

/* Find solid floor y directly beneath (bx, start_y, bz). */
static int floor_y(int bx, int start_y, int bz){
  int y = start_y;
  while (y > 2 && !(g_blocks[world_get(bx, y - 1, bz)].flags & BF_SOLID)) y -= 1;
  return y;
}

/* Spawn a usable THING_SIGNAL at (x, y, z) with the given number. */
static void spawn_use(int number, int x, int y, int z){
  struct Thing* t = thing_new(THING_SIGNAL, x, y, z);
  if (!t) return;
  t->number = (short)number;
  t->d = 1;
}

int home_spy_open(void){
  return spy_on;
}

void home_begin(void){
  book_home_enter();
  spawn_use(SIG_BOOK, BOOK_X, BOOK_Y, BOOK_Z);
  spawn_use(SIG_HEARTH, HEARTH_X, HEARTH_Y, HEARTH_Z);
  spawn_use(SIG_SPYGLASS, SPY_X, SPY_Y + FIX_ONE, SPY_Z);

  hearth_poke = 0;
  chime_swing = 0;
  was_in_door = pl.z >= (144 << FIX_SHIFT) + FIX_HALF;
  spy_on = 0;
  spy_guard = 0;
  garden_still = 0;

  /* Locate coat_on_hook inside the house so the doorway draft can sway it. */
  coat_prop = NULL;
  coat_ang = 0;
  coat_vel = 0;
  for (int i = 0; i < thing_count; ++i){
    if (things[i].kind == THING_PROP && things[i].model == MODEL_COAT_ON_HOOK){
      coat_prop = &things[i];
      coat_base_yaw = coat_prop->yaw;
      break;
    }
  }

  if (coat_prop) spawn_use(SIG_COAT, coat_prop->x, coat_prop->y, coat_prop->z);
  spawn_use(SIG_CHIME, CHIME_X, CHIME_Y - FIX_ONE, CHIME_Z);

  /* Three perched songbirds along the garden fence posts. */
  static short bx[BIRDS] = {111, 111, 129};
  static short bz[BIRDS] = {136, 139, 136};
  static short byaw[BIRDS] = {400, 3800, 2100};
  for (int i = 0; i < BIRDS; ++i){
    int gy = floor_y(bx[i], 42, bz[i]);
    birds[i].home_x = (bx[i] << FIX_SHIFT) + FIX_HALF;
    birds[i].home_y = gy << FIX_SHIFT;
    birds[i].home_z = (bz[i] << FIX_SHIFT) + FIX_HALF;
    birds[i].x = birds[i].home_x;
    birds[i].y = birds[i].home_y;
    birds[i].z = birds[i].home_z;
    birds[i].vx = 0;
    birds[i].vy = 0;
    birds[i].vz = 0;
    birds[i].yaw = byaw[i];
    birds[i].state = 0;
    birds[i].timer = 0;
  }

  /* Ten garden fireflies anchored above the flower & fern beds. */
  unsigned seed = 31337u;
  for (int i = 0; i < FLIES; ++i){
    int fx = (113 + (int)fx_random(&seed, 15)) << FIX_SHIFT;
    int fz = (136 + (int)fx_random(&seed, 7)) << FIX_SHIFT;
    int fy = (39 << FIX_SHIFT) + (int)fx_random(&seed, FIX_ONE);
    flies[i].bx = fx;
    flies[i].by = fy;
    flies[i].bz = fz;
    flies[i].x = fx;
    flies[i].y = fy;
    flies[i].z = fz;
    flies[i].phase = (int)fx_random(&seed, 4096);
  }

  /* Two frogs resting in the mossy dry runnel bed west of the garden. */
  static short fx_pos[FROGS] = {109, 108};
  static short fz_pos[FROGS] = {131, 141};
  for (int i = 0; i < FROGS; ++i){
    int gy = floor_y(fx_pos[i], 41, fz_pos[i]);
    frogs[i].x = (fx_pos[i] << FIX_SHIFT) + FIX_HALF;
    frogs[i].y = gy << FIX_SHIFT;
    frogs[i].z = (fz_pos[i] << FIX_SHIFT) + FIX_HALF;
    frogs[i].yaw = i ? 600 : 2800;
    frogs[i].next_croak = 90 + i * 110;
    frogs[i].hop = 0;
  }
}

void home_use(struct Thing* t){
  if (t->number == SIG_BOOK){
    book_open_ui();
    return;
  }
  if (t->number == SIG_HEARTH){
    /* Poke the hearth: ember crackle inside and rising sparks from the chimney outside. */
    hearth_poke = 240;
    sound_at(SFX_FIRE_IGNITE, HEARTH_X, HEARTH_Y, HEARTH_Z, 185);
    sound_at(SFX_EMBER_HISS, HEARTH_X, HEARTH_Y, HEARTH_Z, 130);
    spark_burst(HEARTH_X, HEARTH_Y + 12000, HEARTH_Z, 0x48F, 26, 2600, 4);
    spark_burst(HEARTH_X, HEARTH_Y + 16000, HEARTH_Z, 0x7DF, 14, 2200, 5);
    return;
  }
  if (t->number == SIG_COAT){
    /* It has hung there for long: dust comes out of it. */
    coat_vel += 90;
    sound_at(SFX_ROOT_RETRACT, t->x, t->y, t->z, 110);
    spark_burst(t->x, t->y + FIX_ONE, t->z, 0xACD, 16, 1500, 0);
    return;
  }
  if (t->number == SIG_CHIME){
    chime_swing = 150;
    sound_at(SFX_BELL_7, CHIME_X, CHIME_Y, CHIME_Z, 100);
    return;
  }
  if (t->number == SIG_SPYGLASS && !spy_on){
    spy_on = 1;
    spy_guard = 10;
    /* Aim gently toward the dark moon & eastern sky signs when first looking in. */
    spy_yaw = MOON_HEAD;
    spy_pitch = MOON_ELEV;
    audio_effect(SFX_SWITCH, 90);
  }
}

void home_spy_tick(struct Input* in){
  if (!spy_on) return;
  if (spy_guard > 0) spy_guard -= 1;
  /* Smooth magnified panning by mouse or A/D keys. */
  int dyaw = (in->turn >> 6);
  int dpitch = (in->look >> 6);
  if (in->held & IN_LEFT) dyaw -= 14;
  if (in->held & IN_RIGHT) dyaw += 14;
  spy_yaw = (spy_yaw + dyaw) & ANGLE_MASK;
  spy_pitch = fx_clamp(spy_pitch + dpitch, -SPY_DEG(15), SPY_DEG(68));
  /* Keep player's camera roughly aligned so 3D terrain around the horizon matches. */
  pl.yaw = (spy_yaw << 4) & 65535;
  pl.pitch = fx_clamp(spy_pitch << 4, -PITCH_MAX << 4, PITCH_MAX << 4);
  if (spy_guard == 0 && (in->pressed & (IN_USE | IN_MENU | IN_FORWARD | IN_BACK))){
    spy_on = 0;
    audio_effect(SFX_SWITCH, 70);
  }
}

/* Update hearth crackle and chimney smoke/sparks outside. */
static void tick_hearth(void){
  int dh = fx_near_hypot(pl.x - HEARTH_X, pl.z - HEARTH_Z);
  if (dh < (10 << FIX_SHIFT)){
    int near = fx_clamp(115 - (dh >> 12), 20, 115);
    audio_hum(HUM_FIRE, hearth_poke ? fx_min(near + 65, 190) : near);
    if (g_ticks % (hearth_poke ? 5 : 22) == 0){
      spark(HEARTH_X + (int)fx_random(&g_seed, 24000) - 12000,
            HEARTH_Y + 8000,
            HEARTH_Z + (int)fx_random(&g_seed, 24000) - 12000,
            (int)fx_random(&g_seed, 600) - 300,
            1800 + (int)fx_random(&g_seed, 1200),
            (int)fx_random(&g_seed, 600) - 300,
            (g_ticks & 4) ? 0x7DF : 0x47F, 34, 4);
    }
  }
  if (hearth_poke > 0){
    hearth_poke -= 1;
    if (hearth_poke % 3 == 0){
      /* Sparks and warm smoke rising out of the chimney top outside. */
      spark(CHIMNEY_X + (int)fx_random(&g_seed, 42000) - 21000,
            CHIMNEY_Y,
            CHIMNEY_Z + (int)fx_random(&g_seed, 42000) - 21000,
            (int)fx_random(&g_seed, 1200) - 400,
            3400 + (int)fx_random(&g_seed, 2200),
            (int)fx_random(&g_seed, 1200) - 600,
            (hearth_poke & 3) ? 0x6BF : 0xBBB, 120, (hearth_poke & 3) ? 6 : 2);
    }
  }
}

/* Update doorway wind-chime and coat-on-hook draft pendulum. */
static void tick_door_and_coat(void){
  int in_door = pl.z >= (144 << FIX_SHIFT) + FIX_HALF;
  int near_x = pl.x >= (118 << FIX_SHIFT) && pl.x <= (123 << FIX_SHIFT);
  int near_z = fx_abs(pl.z - ((144 << FIX_SHIFT) + FIX_HALF)) < (2 << FIX_SHIFT);
  if (in_door != was_in_door && near_x && near_z){
    int spd = fx_abs(pl.vx) + fx_abs(pl.vz);
    /* Any crossing gives the coat a gentle draft; brisk crossings ring the wind-chime. */
    coat_vel += in_door ? 42 : -42;
    if (spd > 4200 || chime_swing == 0){
      chime_swing = spd > 5200 ? 150 : 75;
      sound_at(SFX_BELL_7, CHIME_X, CHIME_Y, CHIME_Z, spd > 5200 ? 95 : 62);
    }
  }
  was_in_door = in_door;

  if (chime_swing > 0){
    chime_swing -= 1;
    if (chime_swing == 124) sound_at(SFX_BELL_6, CHIME_X, CHIME_Y, CHIME_Z, 80);
    if (chime_swing == 104) sound_at(SFX_BELL_5, CHIME_X, CHIME_Y, CHIME_Z, 64);
    if (chime_swing == 82)  sound_at(SFX_BELL_7, CHIME_X, CHIME_Y, CHIME_Z, 48);
  }

  /* Occasional gentle island breeze through the open doorway. */
  if (g_ticks % 720 == 180) coat_vel += 18;
  coat_vel -= coat_ang / 18;
  coat_vel = coat_vel * 96 / 100;
  coat_ang += coat_vel;
  if (coat_prop){
    coat_prop->yaw = (short)((coat_base_yaw + (coat_ang >> 3)) & ANGLE_MASK);
  }
}

/* Update perched songbirds that flush when run at and return quietly later. */
static void tick_birds(void){
  int spd = fx_abs(pl.vx) + fx_abs(pl.vz);
  int scare_r = spd > 5000 ? (7 << FIX_SHIFT) : (4 << FIX_SHIFT);
  int flush_all = 0;
  for (int i = 0; i < BIRDS; ++i){
    if (birds[i].state == 0 && fx_near_hypot(pl.x - birds[i].x, pl.z - birds[i].z) < scare_r) flush_all = 1;
  }
  for (int i = 0; i < BIRDS; ++i){
    struct Bird* b = &birds[i];
    if (b->state == 0){
      if (flush_all){
        b->state = 1;
        b->timer = 0;
        b->vx = (i == 2 ? 4200 : -4600) + (int)fx_random(&g_seed, 1600) - 800;
        b->vy = 3200 + i * 450;
        b->vz = -3400 - (int)fx_random(&g_seed, 1400);
        b->yaw = fx_atan2(b->vz, b->vx);
        if (i == 0) sound_at(SFX_MOTH_WING, b->x, b->y, b->z, 105);
      }
    } else if (b->state == 1){
      b->timer += 1;
      b->x += b->vx;
      b->y += b->vy;
      b->z += b->vz;
      if (b->timer > 40 && b->vy > 1400) b->vy -= 30;
      if (b->timer > 240){
        b->state = 2;
        b->timer = 900 + i * 90;       /* ~15..18 s away before gliding home */
      }
    } else if (b->state == 2){
      if (b->timer > 0) b->timer -= 1;
      else if (fx_near_hypot(pl.x - b->home_x, pl.z - b->home_z) > (11 << FIX_SHIFT)){
        b->state = 3;
        b->x = b->home_x + (i == 2 ? (12 << FIX_SHIFT) : -(12 << FIX_SHIFT));
        b->y = b->home_y + (9 << FIX_SHIFT);
        b->z = b->home_z - (10 << FIX_SHIFT);
      }
    } else {
      int dx = b->home_x - b->x;
      int dy = b->home_y - b->y;
      int dz = b->home_z - b->z;
      int d = fx_near_hypot(dx, dz);
      if (d < 16000 && fx_abs(dy) < 16000){
        b->x = b->home_x;
        b->y = b->home_y;
        b->z = b->home_z;
        b->state = 0;
      } else {
        b->x += dx / 28;
        b->y += dy / 28;
        b->z += dz / 28;
        b->yaw = fx_atan2(dz, dx);
      }
    }
  }
}

/* Update garden fireflies at night: drift toward a still player's lantern, scatter on move. */
static void tick_fireflies(void){
  if (st.ending == 2) return;
  int in_garden = pl.x >= (108 << FIX_SHIFT) && pl.x <= (132 << FIX_SHIFT) &&
                  pl.z >= (131 << FIX_SHIFT) && pl.z <= (145 << FIX_SHIFT);
  int moving = fx_abs(pl.vx) + fx_abs(pl.vz) > 1400;
  if (in_garden && !moving && !pl.lost) garden_still = fx_min(garden_still + 1, 600);
  else garden_still = 0;

  int attracted = garden_still > 150;
  for (int i = 0; i < FLIES; ++i){
    struct Fly* fl = &flies[i];
    int ang = (g_ticks * (11 + (i & 3) * 3) + fl->phase) & ANGLE_MASK;
    int tx = fl->bx + (fx_cos(ang) >> 1) * 2;
    int ty = fl->by + (fx_sin((ang * 2) & ANGLE_MASK) >> 2);
    int tz = fl->bz + (fx_sin(ang) >> 1) * 2;
    if (attracted){
      /* Curl gently around the player's warm lantern at ~2.0 blocks radius, clearly in sight. */
      int oang = (g_ticks * (16 + (i & 3) * 4) + fl->phase) & ANGLE_MASK;
      tx = pl.x + (fx_cos(oang) * 2);
      ty = pl.y + 84000 + (fx_sin((oang * 2) & ANGLE_MASK) >> 2);
      tz = pl.z + (fx_sin(oang) * 2);
    }
    int rate = attracted ? 45 : (moving && in_garden ? 14 : 36);
    fl->x += (tx - fl->x) / rate;
    fl->y += (ty - fl->y) / rate;
    fl->z += (tz - fl->z) / rate;
  }
}

/* Update frogs in the dry runnel bed: soft chirps at a distance, silent when approached. */
static void tick_frogs(void){
  for (int i = 0; i < FROGS; ++i){
    struct Frog* fr = &frogs[i];
    int d = fx_near_hypot(pl.x - fr->x, pl.z - fr->z);
    if (fr->hop > 0) fr->hop -= 1;
    if (d < (7 << FIX_SHIFT)){
      /* Fall completely silent when someone comes near; small startle hop if right beside. */
      if (d < (3 << FIX_SHIFT) && fr->hop == 0) fr->hop = 24;
      fr->next_croak = 140 + (int)fx_random(&g_seed, 160);
      continue;
    }
    if (d > (28 << FIX_SHIFT)) continue;
    if (--fr->next_croak <= 0){
      fr->next_croak = 190 + (int)fx_random(&g_seed, 240);
      int loud = fx_clamp(78 - ((d >> FIX_SHIFT) * 2), 24, 70);
      sound_at(SFX_CLERK_CHIRP, fr->x, fr->y, fr->z, loud);
    }
  }
}

void home_tick(void){
  book_home_tick();
  tick_hearth();
  tick_door_and_coat();
  tick_birds();
  tick_fireflies();
  tick_frogs();
}

/* ---- Spyglass magnified sky & dark moon overlay ---- */

/* Project a sky direction (heading, elev in 4096/turn) onto the spyglass aperture (radius 96). */
static int spy_project(int head, int elev, int* out_x, int* out_y){
  int dh = ((head - spy_yaw + 2048) & ANGLE_MASK) - 2048;
  int de = elev - spy_pitch;
  if (fx_abs(dh) > 460 || fx_abs(de) > 380) return 0;
  /* 2.5x magnification (~400 px per radian -> ~0.61 px per 4096-step). */
  int sx = VIEW_W / 2 + (dh * 62) / 100;
  int sy = VIEW_H / 2 - (de * 62) / 100;
  int dx = sx - VIEW_W / 2;
  int dy = sy - VIEW_H / 2;
  if (dx * dx + dy * dy > 92 * 92) return 0;
  *out_x = sx;
  *out_y = sy;
  return 1;
}

/* Draw the circular brass spyglass eyepiece, magnified sky signs, and secret dark moon. */
void home_spy_draw(struct Frame* f){
  if (!spy_on) return;
  int cx = VIEW_W / 2;
  int cy = VIEW_H / 2;
  int r = 98;

  /* Darken slightly inside lens for crisp star contrast, then project magnified stars & moon. */
  int mx = 0;
  int my = 0;
  if (spy_project(MOON_HEAD, MOON_ELEV, &mx, &my)){
    /* Dark shadowed moon disc (radius ~18 px) only clearly seen through the spyglass. */
    for (int row = -18; row <= 18; row += 2){
      int hw = fx_isqrt(18 * 18 - row * row);
      hud_box(f, mx - hw, my + row, hw * 2, 2, 0x211, 0);
    }
    /* Delicate luminous hairline crack across the dark moon face + faint inner gleam. */
    hud_box(f, mx - 5, my - 9, 2, 4, 0x9EF, 0);
    hud_box(f, mx - 3, my - 5, 2, 4, 0xDFF, 0);
    hud_box(f, mx - 1, my - 1, 2, 4, 0xEFF, 0);
    hud_box(f, mx + 1, my + 3, 2, 4, 0xDFF, 0);
    hud_box(f, mx + 3, my + 7, 2, 3, 0x9EF, 0);
    /* Nine microscopic pinpricks in a quiet ring inside the dark disc (invisible to naked eye). */
    for (int k = 0; k < 9; ++k){
      int a = k * 455;
      int px = mx + (fx_cos(a) * 11 >> FIX_SHIFT);
      int py = my + (fx_sin(a) * 11 >> FIX_SHIFT);
      hud_box(f, px, py, 1, 1, k == 8 ? 0xFFF : 0x7DF, 0);
    }
  }

  /* Magnified sky signs (all currently lit signs shine clearly through the glass). */
  int dark = (st.worlds[WORLD_ISLAND].flags & 1) != 0;
  for (int s = 0; s < SPY_SIGNS; ++s){
    int lit = !dark || (st.worlds[spy_sign_world[s]].suns & 1) || (st.worlds[WORLD_ISLAND].flags & (256 << s));
    int elev0 = SPY_DEG(spy_sign_elev[s]);
    for (int k = 0; k < SPY_STARS; ++k){
      int h = (spy_sign_head[s] + SPY_DEG(spy_sign_pts[(s * SPY_STARS + k) * 2])) & ANGLE_MASK;
      int e = elev0 + SPY_DEG(spy_sign_pts[(s * SPY_STARS + k) * 2 + 1]);
      int sx = 0;
      int sy = 0;
      if (!spy_project(h, e, &sx, &sy)) continue;
      if (lit){
        int col = spy_sign_col[s];
        hud_box(f, sx - 2, sy - 2, 5, 5, col, 4);
        hud_box(f, sx - 1, sy - 3, 3, 7, col, 2);
        hud_box(f, sx - 3, sy - 1, 7, 3, col, 2);
        hud_box(f, sx - 1, sy - 1, 3, 3, 0xFFF, 0);
      } else {
        /* Faint cold socket pinpoint where an extinguished sign waits. */
        hud_box(f, sx, sy, 2, 2, 0x433, 3);
      }
    }
  }

  /* Circular dark eyepiece mask built from horizontal strips (12-bit brass rim 0x369 / 0x58b). */
  hud_box(f, 0, 0, VIEW_W, cy - r, 0x111, 0);
  hud_box(f, 0, cy + r, VIEW_W, VIEW_H - (cy + r), 0x111, 0);
  int step = 6;
  for (int y = cy - r; y < cy + r; y += step){
    int dy = (y + step / 2) - cy;
    int inside = r * r - dy * dy;
    int hw = inside > 0 ? fx_isqrt(inside) : 0;
    int left = fx_max(cx - hw, 0);
    int right = fx_min(cx + hw, VIEW_W);
    if (left > 0) hud_box(f, 0, y, left, step, 0x111, 0);
    if (right < VIEW_W) hud_box(f, right, y, VIEW_W - right, step, 0x111, 0);
    /* Fine weathered brass lens rim along the inner edge of the circle. */
    if (left >= 2) hud_box(f, left, y, 2, step, 0x369, 0);
    if (right <= VIEW_W - 2) hud_box(f, right - 2, y, 2, step, 0x369, 0);
  }
  /* Subtle hairline brass cross-ticks at the four compass edges of the eyepiece. */
  hud_box(f, cx - 1, cy - r + 2, 2, 8, 0x58b, 2);
  hud_box(f, cx - 1, cy + r - 10, 2, 8, 0x58b, 2);
  hud_box(f, cx - r + 2, cy - 1, 8, 2, 0x58b, 2);
  hud_box(f, cx + r - 10, cy - 1, 8, 2, 0x58b, 2);
}

/* Queue one home prop model if within range and frame slots remain. */
static void put_model(struct Frame* f, int model, int pose, int x, int y, int z, int yaw, int bright){
  if (f->models >= DRAWN_MODELS) return;
  struct ModelDraw* m = &f->model[f->models++];
  m->model = (short)model;
  m->pose = (short)pose;
  m->x = x;
  m->y = y;
  m->z = z;
  m->yaw = (short)(yaw & ANGLE_MASK);
  m->hue = HUE_OWN;
  m->bright = (unsigned char)bright;
}

void home_draw(struct Frame* f){
  /* 1. Picture book on the table inside the house. */
  if (fx_abs(pl.x - BOOK_X) < (18 << FIX_SHIFT) && fx_abs(pl.z - BOOK_Z) < (18 << FIX_SHIFT)){
    int pose = POSE_BOOK_CLOSED;
    if (book_open()) pose = POSE_BOOK_OPEN;
    else if (book_stirring()){
      int cyc = g_ticks % 90;
      pose = cyc < 66 ? POSE_BOOK_STIR + (cyc / 16) % POSES_BOOK_STIR : POSE_BOOK_OPEN;
    }
    put_model(f, MODEL_BOOK, pose, BOOK_X, BOOK_Y, BOOK_Z, 1024, book_stirring() ? 36 : 16);
  }

  /* 2. Doorway wind-chime hanging from the lintel. */
  if (fx_abs(pl.x - CHIME_X) < (20 << FIX_SHIFT) && fx_abs(pl.z - CHIME_Z) < (20 << FIX_SHIFT)){
    int cpose = chime_swing ? POSE_WIND_CHIME_SWING + ((g_ticks / 10) % POSES_WIND_CHIME_SWING) : POSE_WIND_CHIME_STILL;
    put_model(f, MODEL_WIND_CHIME, cpose, CHIME_X, CHIME_Y, CHIME_Z, 0, 12);
  }

  /* 3. Perched & fluttering garden songbirds. */
  for (int i = 0; i < BIRDS; ++i){
    struct Bird* b = &birds[i];
    if (b->state == 2) continue;
    if (fx_abs(pl.x - b->x) > (36 << FIX_SHIFT) || fx_abs(pl.z - b->z) > (36 << FIX_SHIFT)) continue;
    int bpose = b->state == 0
      ? POSE_ISLAND_BIRD_PERCH + (((g_ticks / 55 + i) & 3) == 0)
      : POSE_ISLAND_BIRD_FLY + ((g_ticks / 5 + i) & 1);
    put_model(f, MODEL_ISLAND_BIRD, bpose, b->x, b->y, b->z, b->yaw, 10);
  }

  /* 4. Frogs in the dry runnel bed. */
  for (int i = 0; i < FROGS; ++i){
    struct Frog* fr = &frogs[i];
    if (fx_abs(pl.x - fr->x) > (22 << FIX_SHIFT) || fx_abs(pl.z - fr->z) > (22 << FIX_SHIFT)) continue;
    int fpose = fr->hop ? POSE_FROG_HOP + ((fr->hop / 6) % POSES_FROG_HOP) : POSE_FROG_SIT;
    put_model(f, MODEL_FROG, fpose, fr->x, fr->y, fr->z, fr->yaw, 8);
  }

  /* 5. Brass spyglass on the headland. */
  if (fx_abs(pl.x - SPY_X) < (44 << FIX_SHIFT) && fx_abs(pl.z - SPY_Z) < (44 << FIX_SHIFT)){
    put_model(f, MODEL_SPYGLASS, POSE_SPYGLASS_IDLE, SPY_X, SPY_Y, SPY_Z, MOON_HEAD, 16);
  }

  /* 6. Garden fireflies at night (small warm drifting specks). */
  if (st.ending != 2 && fx_abs(pl.x - (120 << FIX_SHIFT)) < (32 << FIX_SHIFT) &&
      fx_abs(pl.z - (139 << FIX_SHIFT)) < (32 << FIX_SHIFT)){
    for (int i = 0; i < FLIES && f->spots < SPOTS_MAX; ++i){
      int pulse = fx_sin((g_ticks * 28 + flies[i].phase) & ANGLE_MASK);
      if (pulse < -24000) continue;
      struct Spot* s = &f->spot[f->spots++];
      s->x = flies[i].x;
      s->y = flies[i].y;
      s->z = flies[i].z;
      s->size = (short)(pulse > 12000 ? 6 : 4);
      s->colour = (short)(pulse > 12000 ? 0x8EF : 0x6DF);
      s->glow = (short)(pulse > 12000 ? 6 : 4);
      s->over = 0;
    }
  }
}
