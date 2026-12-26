/* The two endings of GEODE 2 (game.h): calm eased camera flights, world
 * transitions hidden in solid white or black with zero mid-music stalls,
 * close-up waking tableaux staged in WORLD_HEARTS, morning meadow choreography,
 * and faded credit cards. */
#include "game.h"
#include "models.h"
#include "air.h"
#include "crew.h"

/* Active ending state: 0 idle, 1 lamp lit, 2 way out dug. */
static int active;
static int tick;                     /* ticks since ending_begin */
static int music_tick;               /* ticks since ending music began (host fallback) */
static int song_last_at;             /* last audio_music_time() observed */
static int song_tail;                /* ticks elapsed after audio_music_time() stops at piece end */
static int hold_fade;                /* 0 none, 1..16 black or white hold */
static int fade_white;               /* 1 white fade, 0 black fade */

/* Current camera pose written into Frame by ending_draw (16.16 blocks, 4096 yaw/pitch). */
static int cam_x;
static int cam_y;
static int cam_z;
static int cam_yaw;
static int cam_pitch;

/* Keyframe for an eased camera flight segment (blocks in eighths, angles in degrees). */
struct CamKey {
  short t;                           /* tick within the sequence */
  short x;                           /* eighths of a block */
  short y;
  short z;
  short yaw;                         /* degrees: 0 east, 90 south */
  short pitch;                       /* degrees: positive looks up */
};

/* Cubic smoothstep in 0..1024 for p in 0..1024: 3p^2 - 2p^3. */
static int smooth1024(int p){
  if (p <= 0) return 0;
  if (p >= 1024) return 1024;
  int p2 = (p * p) >> 10;
  return (p2 * (3072 - 2 * p)) >> 10;
}

/* Shortest angular difference in degrees [-180, 180]. */
static int wrap_deg(int d){
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

/* Evaluate a piecewise cubic-eased camera track at time t. */
static void cam_eval(struct CamKey* keys, int count, int t){
  if (t <= keys[0].t){
    cam_x = keys[0].x * 8192;
    cam_y = keys[0].y * 8192;
    cam_z = keys[0].z * 8192;
    cam_yaw = (keys[0].yaw * 512 / 45) & ANGLE_MASK;
    cam_pitch = keys[0].pitch * 512 / 45;
    return;
  }
  for (int i = 0; i < count - 1; ++i){
    if (t <= keys[i + 1].t){
      int span = fx_max(keys[i + 1].t - keys[i].t, 1);
      int u = smooth1024(((t - keys[i].t) * 1024) / span);
      int dx = keys[i + 1].x - keys[i].x;
      int dy = keys[i + 1].y - keys[i].y;
      int dz = keys[i + 1].z - keys[i].z;
      int dyaw = wrap_deg(keys[i + 1].yaw - keys[i].yaw);
      int dp = keys[i + 1].pitch - keys[i].pitch;
      cam_x = (keys[i].x * 8192) + (dx * 8 * u);
      cam_y = (keys[i].y * 8192) + (dy * 8 * u);
      cam_z = (keys[i].z * 8192) + (dz * 8 * u);
      int deg_y = keys[i].yaw * 1024 + dyaw * u;
      int deg_p = keys[i].pitch * 1024 + dp * u;
      cam_yaw = ((deg_y / 1024) * 512 / 45 + ((deg_y % 1024) * 512 / (45 * 1024))) & ANGLE_MASK;
      cam_pitch = (deg_p / 1024) * 512 / 45 + ((deg_p % 1024) * 512 / (45 * 1024));
      return;
    }
  }
  int last = count - 1;
  cam_x = keys[last].x * 8192;
  cam_y = keys[last].y * 8192;
  cam_z = keys[last].z * 8192;
  cam_yaw = (keys[last].yaw * 512 / 45) & ANGLE_MASK;
  cam_pitch = keys[last].pitch * 512 / 45;
}

/* Flush fog/day and crystal lighting tables immediately after a world load. */
static void flush_air(int day){
  for (int r = 0; r < 4; ++r) g_lighting->awake[r] = day;
  while (air_day(day)) {}
  air_settle();
}

/* Switch world air colours across the 4-core crew in ~0.04 s without reloading. */
static void switch_air(int world, int day){
  air_palette(world);
  air_shade();
  while (air_day(day)) {}
}

/* Return audio clock in 60 Hz ticks when audio is running, else local tick count.
 * Once a one-shot piece reaches its end and audio_music_time() stops advancing,
 * continue counting gently so the ending always finishes and never hangs. */
static int song_clock(void){
  int at = audio_music_time();
  if (at >= 0){
    if (at > song_last_at){
      song_last_at = at;
      song_tail = 0;
    } else if (at > 0 && at == song_last_at){
      song_tail += 1;
    }
    return at + (song_tail > 24 ? song_tail - 24 : 0);
  }
  return music_tick;
}

/* Reset both host and hardware song clock trackers before starting a piece. */
static void song_reset(void){
  music_tick = 0;
  song_last_at = 0;
  song_tail = 0;
}

/* Find solid ground block height near (bx, bz) so figures stand flush. */
static int ground_y(int bx, int bz, int guess){
  int y = guess;
  for (int k = 0; k < 8 && (g_blocks[world_get(bx, y, bz)].flags & BF_SOLID); ++k) y += 1;
  for (int k = 0; k < 8 && !(g_blocks[world_get(bx, y - 1, bz)].flags & BF_SOLID); ++k) y -= 1;
  return y;
}

/* Append one model to the frame. */
static void put_fig(struct Frame* f, int model, int pose, int x, int y, int z, int yaw_deg, int hue, int bright){
  if (f->models >= DRAWN_MODELS) return;
  struct ModelDraw* m = &f->model[f->models];
  f->models += 1;
  m->model = (short)model;
  m->pose = (short)pose;
  m->x = x;
  m->y = y;
  m->z = z;
  m->yaw = (short)((yaw_deg * 512 / 45) & ANGLE_MASK);
  m->hue = (unsigned char)hue;
  m->bright = (unsigned char)bright;
}

/* Append one luminous spot halo to the frame, keeping spot count modest. */
static void put_spot(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= 180 || f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)fx_clamp(glow, 0, 8);
  s->over = 0;
}

/* Draw one centered line of spaced uppercase letters with fade 0..8. */
static void put_line(struct Frame* f, int y, char* text, int fade, int wide){
  if (!text || !text[0] || fade >= 8) return;
  if (!wide){
    int w = hud_width(text);
    hud_text(f, (VIEW_W - w) / 2, y, text, fade);
    return;
  }
  int gap = 3;
  int w = 0;
  for (char* p = text; *p; ++p){
    char one[2];
    one[0] = *p;
    one[1] = 0;
    w += hud_width(one) + gap;
  }
  int x = (VIEW_W - w + gap) / 2;
  for (char* p = text; *p; ++p){
    char one[2];
    one[0] = *p;
    one[1] = 0;
    hud_text(f, x, y, one, fade);
    x += hud_width(one) + gap;
  }
}

/* Draw a 1..3 line credit card fading smoothly in and out during [t0, t1]. */
static void credit_card(struct Frame* f, int t, int t0, int t1, char* a, char* b, char* c, int y0, int wide){
  if (t < t0 || t >= t1) return;
  int in_t = t - t0;
  int out_t = t1 - t;
  int fade = 0;
  if (in_t < 36) fade = 8 - in_t / 4;
  else if (out_t < 36) fade = 8 - out_t / 4;
  fade = fx_clamp(fade, 0, 8);
  if (fade >= 8) return;
  if (a) put_line(f, y0, a, fade, wide);
  if (b) put_line(f, y0 + 14, b, fade, wide);
  if (c) put_line(f, y0 + 28, c, fade, wide);
}

/* Linear interpolation of integer coordinates (eighths -> 16.16) over [t0, t1]. */
static int lerp_pos(int v0_e, int v1_e, int t, int t0, int t1){
  if (t <= t0) return v0_e * 8192;
  if (t >= t1) return v1_e * 8192;
  int span = fx_max(t1 - t0, 1);
  int dt = t - t0;
  return v0_e * 8192 + ((v1_e - v0_e) * dt / span) * 8192 + (((v1_e - v0_e) * dt % span) * 8192 / span);
}

/* ========================================================================
 * Ending 1: the ninth lamp is lit.
 *   Phase 0 (0..840): Rind lamp lights ring by ring (no music, no load).
 *   Load WORLD_ISLAND in solid white before starting MUSIC_END_ONE.
 *   Phase 1 (m = 0..3600 = 60.0 s of MUSIC_END_ONE): no world loads.
 *   Load WORLD_RIND in solid black after MUSIC_END_ONE finishes.
 * ======================================================================== */

static int e1_phase;                 /* 0 rind, 1 island */

static struct CamKey e1_rind_cam[3] = {
  {0,   1368, 554, 992,  352,  14},
  {300, 1320, 580, 1020, 344,  18},
  {600, 1280, 608, 1044, 340,  22}};

static struct CamKey e1_isl_cam[11] = {
  /* 0..720 (0..12 s): high aerial sweep over tower under full starry sky */
  {0,    1152, 504, 1104, 224,  14},
  {360,  1064, 528, 1008, 198,  18},
  {720,  960,  496, 1088, 270,  16},
  /* 720..1440 (12..24 s): calm descent to house & empty table laid for eight */
  {721,  992,  344, 1080, 102, -12},
  {1080, 968,  328, 1096, 94,  -10},
  {1440, 944,  324, 1104, 82,  -8},
  /* 1440..2160 (24..36 s): high above blossoming wood & ring of stones */
  {1441, 864,  512, 1048, 240, -10},
  {1800, 816,  528, 872,  310, -10},
  {2160, 912,  408, 624,  335,   2},
  /* 2160..3600 (36..60 s): small lone player before the house looking up */
  {2161, 984,  328, 1080, 104,   0},
  {3600, 964,  320, 1092, 96,    8}};

/* When nobody is named any more, flowers open on the ground one after another, away from the
 * house and out of the picture. Whoever stands there with the lamp sees them, and goes after
 * them: so nobody takes this for all there is. */
#define TRAIL_FLOWERS 8
#define TRAIL_FROM 2930              /* ticks of the music */
#define TRAIL_PACE 34
#define TRAIL_TURN 3110              /* the small one turns to them */
#define TRAIL_WALK 3180
#define SMALL_X 964                  /* where the small one stands, eighths of a block */
#define SMALL_Z 1132
static short trail_x[TRAIL_FLOWERS] = {972, 980, 987, 995, 1003, 1012, 1021, 1031};
static short trail_z[TRAIL_FLOWERS] = {1126, 1129, 1126, 1130, 1127, 1131, 1128, 1132};

/* Draw the trail of flowers opening sequentially in the grass near the end of Ending 1. */
static void trail_draw(struct Frame* f, int m){
  for (int i = 0; i < TRAIL_FLOWERS; ++i){
    int open = m - TRAIL_FROM - i * TRAIL_PACE;
    if (open < 0) return;
    int x = trail_x[i] * 8192;
    int z = trail_z[i] * 8192;
    int y = ground_y(x >> FIX_SHIFT, z >> FIX_SHIFT, 38) << FIX_SHIFT;
    put_fig(f, MODEL_FLOWER, POSE_FLOWER_STANDING, x, y, z, 0, HUE_OWN, 120);
    /* It opens with a flash, and goes on glowing. */
    put_spot(f, x, y + 34000, z, 24 + fx_max(30 - open, 0), 0xFFE, open < 30 ? 8 : 6);
  }
}

/* Advance Ending 1's Rind lamp ignition, white transition to the Island, camera flight, and return. */
static void ending1_tick(void){
  if (e1_phase == 0){
    cam_eval(e1_rind_cam, 3, tick);
    if (tick % 18 == 0 && tick <= 432){
      int ring = tick / 18;
      int by = 68 + ring;
      int lx = 178;
      int lz = 120;
      set_passing(180, by, lz, BLOCK_STAR);
      if (ring % 3 == 0){
        light_add(lx, by, lz, 20, HUE_WARM);
        audio_effect(SFX_BELL_0 + (ring / 3) % 8, 160);
      }
      spark_burst((lx << FIX_SHIFT) + FIX_HALF, (by << FIX_SHIFT) + FIX_HALF, (lz << FIX_SHIFT) + FIX_HALF, 0x7DF, 16, 2600, 6);
    }
    int crystal_bright = fx_clamp(24 + tick * 231 / 450, 24, 255);
    for (int i = 0; i < 8; ++i) air_crystal(i, crystal_bright);
    air_step();
    air_day(fx_clamp(tick * 160 / 460, 0, 160));
    fade_white = 1;
    hold_fade = tick >= 540 ? fx_clamp((tick - 540) * 16 / 58, 0, 16) : 0;
    if (tick == 600){
      /* Load Island in pure white before MUSIC_END_ONE begins so no load interrupts the score. */
      hold_fade = 16;
      st.ending = 1;
      realm_enter(WORLD_ISLAND, MARK_START, 0);
      island_sky_all();
      flush_air(224);
      game_title(NULL);
      e1_phase = 1;
      song_reset();
      audio_music(MUSIC_END_ONE);
    }
    return;
  }

  /* Phase 1: Island under full starry sky — 60.0 s of MUSIC_END_ONE, zero loads. */
  music_tick += 1;
  int m = song_clock();
  cam_eval(e1_isl_cam, 11, m);
  if (m < 60){
    fade_white = 1;
    hold_fade = fx_clamp(16 - m * 16 / 60, 0, 16);
  } else if (m >= 3390){
    fade_white = 0;
    hold_fade = fx_clamp((m - 3390) * 16 / 160, 0, 16);
  } else {
    hold_fade = 0;
  }

  if (m >= 3570){
    active = 0;
    hold_fade = 0;
    st.ending = 1;
    book_unlock_ending(1);
    save_write();
    realm_enter(WORLD_RIND, MARK_START, 0);
    /* A little to the side, so that beside the dark lamp one sees what stands behind it. */
    player_place((169 << FIX_SHIFT) + FIX_HALF, 67 << FIX_SHIFT, (125 << FIX_SHIFT) + FIX_HALF, 345 * 65536 / 360);
  }
}

/* Emit Ending 1's figures, glowing lamp rings, flower trail, and sky credit cards into the frame. */
static void ending1_draw(struct Frame* f){
  if (e1_phase == 0){
    int lit_rings = fx_min(tick / 18, 23);
    for (int r = 0; r <= lit_rings; r += 2){
      put_spot(f, (178 << FIX_SHIFT) + FIX_HALF, ((68 + r) << FIX_SHIFT) + FIX_HALF, (120 << FIX_SHIFT) + FIX_HALF, 40 + r * 2, 0x6CF, 6);
    }
    if (tick > 290){
      put_spot(f, (179 << FIX_SHIFT) + FIX_HALF, 92 << FIX_SHIFT, (120 << FIX_SHIFT) + FIX_HALF, 130, 0xEFF, 8);
    }
    /* Behind it, at the edge of the round place, he looks back once more, and goes down. */
    int gone = fx_max(tick - 330, 0);
    int hx = (198 << FIX_SHIFT) + FIX_HALF + gone * 2600;
    int hz = (124 << FIX_SHIFT) + FIX_HALF;
    if (gone < 200) put_fig(f, MODEL_EIGHTH, gone ? POSE_EIGHTH_WALK + (tick / 8) % POSES_EIGHTH_WALK : POSE_EIGHTH_LOOK_BACK + fx_min(tick / 60, POSES_EIGHTH_LOOK_BACK - 1),
                            hx, ground_y(hx >> FIX_SHIFT, hz >> FIX_SHIFT, 67) << FIX_SHIFT, hz, 0, HUE_OWN, 34);
    return;
  }

  int m = song_clock();
  if (m >= 720 && m < 1480){
    int gy = ground_y(120, 144, 38) << FIX_SHIFT;
    for (int k = -1; k <= 1; ++k){
      int tx = ((120 + k * 2) << FIX_SHIFT) + FIX_HALF;
      put_fig(f, MODEL_SMALL_TABLE, 0, tx, gy, (144 << FIX_SHIFT) + FIX_HALF, 0, HUE_OWN, 18);
    }
    for (int k = 0; k < 4; ++k){
      int sx = ((118 + k) << FIX_SHIFT) + 52000;
      put_fig(f, MODEL_STOOL, 0, sx, gy, (143 << FIX_SHIFT) + 16000, 0, HUE_OWN, 16);
      put_fig(f, MODEL_STOOL, 0, sx, gy, (145 << FIX_SHIFT) + 48000, 0, HUE_OWN, 16);
    }
    put_fig(f, MODEL_CANDLE, POSE_CANDLE_LIT, (120 << FIX_SHIFT) + FIX_HALF, gy + (1 << FIX_SHIFT), (144 << FIX_SHIFT) + FIX_HALF, 0, HUE_WARM, 200);
    put_spot(f, (120 << FIX_SHIFT) + FIX_HALF, gy + (1 << FIX_SHIFT) + 28000, (144 << FIX_SHIFT) + FIX_HALF, 28, 0x6BF, 5);
  }

  if (m >= 2160){
    int px = lerp_pos(SMALL_X, trail_x[TRAIL_FLOWERS - 1], m, TRAIL_WALK, TRAIL_WALK + 300);
    int pz = lerp_pos(SMALL_Z, trail_z[TRAIL_FLOWERS - 1], m, TRAIL_WALK, TRAIL_WALK + 300);
    int py = ground_y(px >> FIX_SHIFT, pz >> FIX_SHIFT, 38) << FIX_SHIFT;
    int pose = POSE_PLAYER_SMALL_LOOK_UP + (m / 50) % POSES_PLAYER_SMALL_LOOK_UP;
    if (m >= TRAIL_TURN) pose = POSE_PLAYER_SMALL_STAND_LAMP;
    if (m >= TRAIL_WALK) pose = POSE_PLAYER_SMALL_WALK_LAMP + (m / 9) % POSES_PLAYER_SMALL_WALK_LAMP;
    int yaw = 270 + fx_clamp((m - TRAIL_TURN) * 85 / 40, 0, 85);
    put_fig(f, MODEL_PLAYER_SMALL, pose, px, py, pz, yaw, HUE_OWN, 44);
    put_spot(f, px - 18000, py + 44000, pz, 30, 0x6BF, 6);
    trail_draw(f, m);
  }

  credit_card(f, m, 120,  420,  "GEODE 2", "THE NINTH", NULL, 184, 1);
  credit_card(f, m, 460,  700,  "MADE FOR THE DIOPTASE", "A HOME-MADE COMPUTER", NULL, 188, 0);
  credit_card(f, m, 800,  1080, "GAME AND ENGINE", "CLAUDE OPUS 5.6", NULL, 192, 0);
  credit_card(f, m, 1120, 1400, "WORLDS", "GPT-6.3 ASTRA", "GEMINI NEON", 180, 0);
  credit_card(f, m, 1500, 1800, "PICTURES AND RENDERER", "GPT-6.3 ASTRA", NULL, 192, 0);
  credit_card(f, m, 1840, 2120, "FIGURES AND SCENES", "GEMINI NEON", NULL, 192, 0);
  credit_card(f, m, 2240, 2520, "MUSIC AND SOUND", "GEMINI NEON", NULL, 24, 0);
  credit_card(f, m, 2600, 2980, "AFTER GEODE", "BY CLAUDE FABLE 5.2", NULL, 24, 0);
}

/* ========================================================================
 * Ending 2: the way out.
 *   Prelude (0..180 = 3 s): breach, white sunlight, silence, wind, one bird.
 *   Load WORLD_HEARTS once in white before MUSIC_END_ALL begins.
 *   Music clock m (0..5580 = 93 s of MUSIC_END_ALL):
 *     0..600    (0..10 s, D3 bow):       Field 7 of WORLD_HEARTS — sunlit breach,
 *                                        he stands before the ragged hole and unhoods.
 *     600..2640 (10..44 s, 7 voices):    Fields 0..6 of WORLD_HEARTS — no world loads;
 *                                        close-up 2.8..3.2 blocks, figure half screen tall.
 *     2640..2880 (44..48 s, white rest): Load WORLD_ISLAND in calm white breath.
 *     2880..3360 (48..56 s):             Island in morning sun.
 *     3360..3600 (56..60 s, white rest): Load WORLD_MEADOW in rising sunrise white.
 *     3600..5580 (60..93 s, Dmaj13):     Meadow opens on the 60.0 s full chord.
 * ======================================================================== */

struct HeartStage {
  short m0;                          /* music tick start */
  short m1;                          /* music tick end */
  short world_air;                   /* WORLD_* for soft background palette */
  short model;
  short pose_sit;
  short pose_hand;                   /* brief hand-stirring pose before hood light opens */
  short pose_up;
  short poses_up;
  short pose_stand;
  short crystal_pose;
  short hx;                          /* figure block x, y, z inside WORLD_HEARTS */
  short hy;
  short hz;
  short fyaw;                        /* figure facing yaw deg */
  short cam_dz;                      /* +1 camera south looking north, -1 camera north */
  short spark_col;
};

static struct HeartStage stages[7] = {
  /* 0: Underwood — Gardener (10..15 s, Field 0,0 -> 40, 80, 40) */
  {600, 900, WORLD_UNDERWOOD, MODEL_GARDENER, POSE_GARDENER_SIT, POSE_GARDENER_CLAP,
   POSE_GARDENER_SIT_DOWN, POSES_GARDENER_SIT_DOWN, POSE_GARDENER_STAND,
   POSE_CRYSTAL_LARGE_GREEN_GLOW, 40, 80, 40, 90, +1, 0x9F8},
  /* 1: Still Sea — Diver (15..21 s, Field 1,0 -> 120, 6, 40) */
  {900, 1260, WORLD_STILL_SEA, MODEL_DIVER, POSE_DIVER_SIT, POSE_DIVER_LIFT_LAMP,
   POSE_DIVER_SIT_DOWN, POSES_DIVER_SIT_DOWN, POSE_DIVER_STAND,
   POSE_CRYSTAL_LARGE_BLUE_GLOW, 120, 6, 40, 90, +1, 0xFB5},
  /* 2: Drift — Kite Flyer (21..26 s, Field 2,0 -> 200, 95, 40) */
  {1260, 1560, WORLD_DRIFT, MODEL_KITE_FLYER, POSE_KITE_FLYER_SIT, POSE_KITE_FLYER_POINT_UP,
   POSE_KITE_FLYER_SIT_DOWN, POSES_KITE_FLYER_SIT_DOWN, POSE_KITE_FLYER_POINT_UP,
   POSE_CRYSTAL_LARGE_WHITE_GLOW, 200, 95, 40, 90, +1, 0xFFE},
  /* 3: Works — Machinist (26..31 s, Field 0,1 -> 40, 10, 120) */
  {1560, 1860, WORLD_WORKS, MODEL_MACHINIST, POSE_MACHINIST_SIT, POSE_MACHINIST_COUNT,
   POSE_MACHINIST_SIT_DOWN, POSES_MACHINIST_SIT_DOWN, POSE_MACHINIST_STAND,
   POSE_CRYSTAL_LARGE_YELLOW_GLOW, 40, 10, 120, 90, +1, 0x5DF},
  /* 4: Hush — Singer (31..36 s, Field 1,1 -> 120, 34, 120) */
  {1860, 2160, WORLD_HUSH, MODEL_SINGER, POSE_SINGER_SIT, POSE_SINGER_RING_BELL,
   POSE_SINGER_SIT_DOWN, POSES_SINGER_SIT_DOWN, POSE_SINGER_SING,
   POSE_CRYSTAL_LARGE_VIOLET_GLOW, 120, 34, 120, 90, +1, 0xF8C},
  /* 5: Ember — Smith (36..39 s, Field 2,1 -> 200, 22, 120) */
  {2160, 2340, WORLD_EMBER, MODEL_SMITH, POSE_SMITH_SIT, POSE_SMITH_CARRY_PAN,
   POSE_SMITH_SIT_DOWN, POSES_SMITH_SIT_DOWN, POSE_SMITH_STAND,
   POSE_CRYSTAL_LARGE_RED_GLOW, 200, 22, 120, 270, -1, 0x56F},
  /* 6: Nursery — Grandmother (39..44 s, Field 0,2 -> 40, 35, 200) */
  {2340, 2640, WORLD_NURSERY, MODEL_GRANDMOTHER, POSE_GRANDMOTHER_SIT, POSE_GRANDMOTHER_LAUGH,
   POSE_GRANDMOTHER_SIT_DOWN, POSES_GRANDMOTHER_SIT_DOWN, POSE_GRANDMOTHER_LAUGH,
   POSE_CRYSTAL_LARGE_OPAL_GLOW, 40, 35, 200, 270, -1, 0xEDF}};

/* Shot 1 inside Field 7 (120, 59, 200) of WORLD_HEARTS: low close framing before jagged breach. */
static struct CamKey e2_breach_cam[2] = {
  {0,   932, 481, 1614, 342, 4},     /* (116.5, 60.1, 201.75) close, below eyes, looking ENE at breach */
  {600, 940, 482, 1609, 350, 5}};    /* (117.5, 60.25, 201.1) gentle slow push in as hood drops */

/* Shot 3: Island in real blue morning sun (m = 2880..3360 = 48..56 s). */
static struct CamKey e2_isl_cam[3] = {
  {2880, 1144, 432, 1176, 234, -4},
  {3120, 984,  424, 1168, 266, -2},
  {3360, 848,  416, 1120, 304,  0}};

/* Shot 4 & 5: Morning Meadow opening right on 60.0 s (m = 3600..5580 = 60..93 s). */
static struct CamKey e2_meadow_cam[8] = {
  /* 3600..4020 (60..67 s): emerging from the rock crack into wildflowers */
  {3600, 924,  344, 780,  288, -4},
  {4020, 996,  344, 796,  256, -5},
  /* 4020..4440 (67..74 s): kite rising & machinist fetching eighth by the hand */
  {4021, 1024, 344, 812,  240, -4},
  {4440, 944,  348, 796,  26,  -2},
  /* 4440..4920 (74..82 s): the ninth steps out, looks at lamp, puts it in grass */
  {4441, 984,  334, 758,  250, -6},
  {4920, 956,  332, 748,  276, -4},
  /* 4920..5640 (82..94 s): wide morning pullback over all nine, brook & snowy peaks */
  {4921, 936,  352, 704,  76,  -5},
  {5640, 864,  416, 688,  66,  -8}};

static int e2_phase;                 /* 0 prelude, 1 hearts, 2 island, 3 meadow */
static int e2_air_idx;               /* which stage's world air is active (-2 none, -1 rind, 0..6) */
static int e2_cracked;               /* bitmask of wake shots whose crystal crack fired */

/* Advance Ending 2 across its prelude, WORLD_HEARTS cutouts, Island morning, and Meadow flight. */
static void ending2_tick(void){
  /* Prelude (0..90): breach, white light, silence, wind, one bird. */
  if (e2_phase == 0){
    cam_x = (232 << FIX_SHIFT) + FIX_HALF;
    cam_y = (64 << FIX_SHIFT) + FIX_HALF;
    cam_z = (120 << FIX_SHIFT) + FIX_HALF;
    cam_yaw = 0;
    cam_pitch = 20;
    audio_hum(HUM_WIND, fx_min(140, tick * 2));
    if (tick == 1){
      audio_music(MUSIC_NONE);
      audio_effect(SFX_BREAK_STONE, 230);
      spark_burst(235 << FIX_SHIFT, 64 << FIX_SHIFT, (120 << FIX_SHIFT) + FIX_HALF, 0xEFF, 60, 7000, 8);
    }
    if (tick == 55) audio_effect(SFX_BELL_7, 85);
    fade_white = 1;
    hold_fade = tick < 65 ? fx_clamp(tick * 16 / 64, 0, 16) : 16;
    if (tick == 90){
      /* Load WORLD_HEARTS once in pure white before MUSIC_END_ALL starts. */
      hold_fade = 16;
      realm_enter(WORLD_HEARTS, MARK_START, 0);
      switch_air(WORLD_RIND, 256);
      game_title(NULL);
      e2_phase = 1;
      e2_air_idx = -1;
      e2_cracked = 0;
      song_reset();
      audio_music(MUSIC_END_ALL);
    }
    return;
  }

  music_tick += 1;
  int m = song_clock();

  /* Shot 1 (m = 0..600, 0..10 s): Field 7 of WORLD_HEARTS — sunlit breach. */
  if (m < 600){
    cam_eval(e2_breach_cam, 2, m);
    audio_hum(HUM_WIND, 85);
    /* Delicate sunlit dust specks drifting diagonally down-west from the ragged hole. */
    if (m % 5 == 0){
      spark((122 << FIX_SHIFT) - fx_random(&g_seed, 3 << FIX_SHIFT),
            (60 << FIX_SHIFT) + fx_random(&g_seed, 3 << FIX_SHIFT),
            (199 << FIX_SHIFT) + fx_random(&g_seed, 3 << FIX_SHIFT),
            -380, -80, 20, 0xDEF, 70, 2);
    }
    fade_white = 1;
    if (m < 36) hold_fade = fx_clamp(16 - m * 16 / 36, 0, 16);
    else if (m >= 582) hold_fade = fx_clamp((m - 582) * 12 / 18, 0, 12);
    else hold_fade = 0;
    return;
  }

  /* Shots 2a..2g (m = 600..2640, 10..44 s): Fields 0..6 of WORLD_HEARTS without reloading. */
  if (m < 2640){
    int idx = 0;
    for (int i = 0; i < 7; ++i){
      if (m >= stages[i].m0 && m < stages[i].m1){
        idx = i;
        break;
      }
    }
    struct HeartStage* hs = &stages[idx];
    int local = m - hs->m0;
    int dur = hs->m1 - hs->m0;
    if (e2_air_idx != idx){
      e2_air_idx = idx;
      /* Soft coloured atmosphere for this world via parallel 4-core JOB_SHADE (~0.04 s). */
      switch_air(hs->world_air, 224);
      sparks_clear();
    }
    /* Close-up camera: 3.1 -> 2.7 blocks away, slightly below eyes (+1.12 m),
     * tilted gently up (+5 deg) so the figure fills half the height of the screen. */
    int u = smooth1024((local * 1024) / fx_max(dur, 1));
    int dist_e = 25 - (u * 3) / 1024;  /* 3.125 -> 2.75 blocks */
    cam_x = (hs->hx << FIX_SHIFT) + FIX_HALF;
    cam_y = (hs->hy << FIX_SHIFT) + 73000;   /* ~1.11 blocks above feet, below eye level */
    cam_z = (hs->hz << FIX_SHIFT) + FIX_HALF + hs->cam_dz * dist_e * 8192;
    cam_yaw = ((hs->cam_dz > 0 ? 270 : 90) * 512 / 45) & ANGLE_MASK;
    cam_pitch = 5 * 512 / 45;

    /* Crystal cracks & bursts upward at 20% of shot duration. */
    int crack_t = dur / 5;
    if (local >= crack_t && !(e2_cracked & (1 << idx))){
      e2_cracked |= 1 << idx;
      audio_effect(SFX_ICE_CRACK, 150);
      spark_burst((hs->hx << FIX_SHIFT) + FIX_HALF, (hs->hy + 1) << FIX_SHIFT, (hs->hz << FIX_SHIFT) + FIX_HALF, hs->spark_col, 42, 3400, 6);
    }
    if (local > crack_t && local < crack_t + 60 && local % 4 == 0){
      spark((hs->hx << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE) - FIX_HALF,
            (hs->hy << FIX_SHIFT) + fx_random(&g_seed, 2 << FIX_SHIFT),
            (hs->hz << FIX_SHIFT) + fx_random(&g_seed, FIX_ONE) - FIX_HALF,
            0, 2200, 0, hs->spark_col, 50, 5);
    }
    fade_white = 1;
    if (local < 10) hold_fade = fx_clamp(12 - local * 12 / 10, 0, 12);
    else if (idx == 6 && local > dur - 18) hold_fade = fx_clamp((local - (dur - 18)) * 16 / 18, 0, 16);
    else if (local > dur - 10) hold_fade = fx_clamp((local - (dur - 10)) * 12 / 10, 0, 12);
    else hold_fade = 0;
    return;
  }

  /* White musical breath (m = 2640..2880 = 44..48 s): load WORLD_ISLAND in solid white. */
  if (m < 2880){
    fade_white = 1;
    hold_fade = 16;
    if (e2_phase < 2){
      e2_phase = 2;
      st.ending = 2;
      realm_enter(WORLD_ISLAND, MARK_START, 0);
      island_sun_day();
      flush_air(256);
      game_title(NULL);
    }
    cam_eval(e2_isl_cam, 3, 2880);
    return;
  }

  /* Shot 3 (m = 2880..3360 = 48..56 s): the Island in morning sun. */
  if (m < 3360){
    cam_eval(e2_isl_cam, 3, m);
    fade_white = 1;
    if (m < 2915) hold_fade = fx_clamp(16 - (m - 2880) * 16 / 35, 0, 16);
    else if (m >= 3325) hold_fade = fx_clamp((m - 3325) * 16 / 35, 0, 16);
    else hold_fade = 0;
    return;
  }

  /* White sunrise crescendo (m = 3360..3600 = 56..60 s): load WORLD_MEADOW in solid white. */
  if (m < 3600){
    fade_white = 1;
    hold_fade = 16;
    if (e2_phase < 3){
      e2_phase = 3;
      st.ending = 2;
      realm_enter(WORLD_MEADOW, MARK_START, 0);
      flush_air(256);
      game_title(NULL);
    }
    cam_eval(e2_meadow_cam, 8, 3600);
    return;
  }

  /* Shots 4 & 5 (m = 3600..5500 = 60..91.7 s): Meadow opens on the 60.0 s full chord. */
  cam_eval(e2_meadow_cam, 8, m);
  audio_hum(HUM_WIND, 75);
  if (m % 12 == 0){
    spark((116 << FIX_SHIFT) + fx_random(&g_seed, 24 << FIX_SHIFT),
          (42 << FIX_SHIFT) + fx_random(&g_seed, 6 << FIX_SHIFT),
          (88 << FIX_SHIFT) + fx_random(&g_seed, 24 << FIX_SHIFT),
          700, 160, 400, 0xEFF, 85, 2);
  }
  fade_white = 1;
  if (m < 3640) hold_fade = fx_clamp(16 - (m - 3600) * 16 / 40, 0, 16);
  else if (m >= 5430 && m < 5490) hold_fade = fx_clamp((m - 5430) * 16 / 60, 0, 16);
  else if (m >= 5490) hold_fade = 16;
  else hold_fade = 0;

  if (m >= 5500){
    active = 0;
    hold_fade = 0;
    st.ending = 2;
    st.pick = 0;
    st.gifts |= GIFT_KITE;
    book_unlock_ending(2);
    save_write();
    int sy = ground_y(120, 88, 40);
    player_place((120 << FIX_SHIFT) + FIX_HALF, sy << FIX_SHIFT, (88 << FIX_SHIFT) + FIX_HALF, 16384);
    audio_music(MUSIC_TITLE);
    audio_layers(3);
  }
}

/* Draw one figure on the Meadow hillside at fixed-point (x, z), ground-snapped. */
static void put_meadow_fig(struct Frame* f, int model, int pose, int x, int z, int yaw_deg, int bright){
  int gy = ground_y(x >> FIX_SHIFT, z >> FIX_SHIFT, 40);
  put_fig(f, model, pose, x, gy << FIX_SHIFT, z, yaw_deg, HUE_OWN, bright);
}

/* Emit Ending 2's figures, dust motes, waking crystals, meadow choreography, and credit cards. */
static void ending2_draw(struct Frame* f){
  if (e2_phase == 0){
    int sz = 40 + tick * 2;
    put_spot(f, 236 << FIX_SHIFT, 65 << FIX_SHIFT, (120 << FIX_SHIFT) + FIX_HALF, fx_min(sz, 320), 0xEFF, 8);
    return;
  }

  int m = song_clock();

  /* Shot 1 (0..10 s): Real jagged sunlit opening in Field 7 (120, 59, 200).
   * Real daylight lights the rim and floor; tiny dust motes float in the slanting beam. */
  if (m < 600){
    /* Fine sunlit dust motes suspended along the diagonal beam without a large halo disc. */
    for (int k = 0; k < 10; ++k){
      int ph = (m * 2 + k * 97) & 255;
      int dx = (122 << FIX_SHIFT) - (ph * 860);
      int dy = (62 << FIX_SHIFT) - (ph * 280) + ((k & 3) - 1) * 24000;
      int dz = (200 << FIX_SHIFT) + FIX_HALF + ((k % 5) - 2) * 22000;
      put_spot(f, dx, dy, dz, 2, 0xDEF, 2);
    }
    int pose = POSE_EIGHTH_UNHOODED_UNHOOD + fx_min(m / 95, POSES_EIGHTH_UNHOODED_UNHOOD - 1);
    if (m >= 420) pose = POSE_EIGHTH_UNHOODED_STAND + ((m - 420) / 48) % POSES_EIGHTH_UNHOODED_STAND;
    put_fig(f, MODEL_EIGHTH_UNHOODED, pose,
            (120 << FIX_SHIFT) + 16000, 59 << FIX_SHIFT, (200 << FIX_SHIFT) + 16000, 195, HUE_OWN, 90);
    return;
  }

  /* Shots 2a..2g (10..44 s): Intimate close-up of each of the seven waking,
   * one small movement at a time: clouded crystal -> gone -> hand -> hood light -> rises. */
  if (m < 2640){
    int idx = 0;
    for (int i = 0; i < 7; ++i){
      if (m >= stages[i].m0 && m < stages[i].m1){
        idx = i;
        break;
      }
    }
    struct HeartStage* hs = &stages[idx];
    int local = m - hs->m0;
    int dur = fx_max(hs->m1 - hs->m0, 1);
    int pct = (local * 100) / dur;
    int fx = (hs->hx << FIX_SHIFT) + FIX_HALF;
    int fy = hs->hy << FIX_SHIFT;
    int fz = (hs->hz << FIX_SHIFT) + FIX_HALF;

    /* Subtle floating dust motes in the overhead skylight shaft. */
    for (int k = 0; k < 5; ++k){
      int dy = ((local * 2 + k * 47) % 180) * 1400;
      put_spot(f, fx + ((k - 2) * 16000), fy + (3 << FIX_SHIFT) - dy, fz + (((k * 3) % 5 - 2) * 12000), 4, hs->spark_col, 4);
    }

    if (pct < 20){
      /* 1. Clouded & cracked crystal enclosing the still dark figure inside. */
      put_fig(f, hs->model, hs->pose_sit, fx, fy, fz, hs->fyaw, HUE_OWN, 20);
      put_fig(f, MODEL_CRYSTAL_LARGE, hs->crystal_pose, fx, fy, fz, 18, HUE_WARM, 110 + pct * 4);
    } else if (pct < 42){
      /* 2. Crystal gone: figure stays seated and dim, one hand stirs first. */
      int sit_shift = pct < 28 ? 0 : 1;
      put_fig(f, hs->model, hs->pose_sit + sit_shift, fx, fy, fz, hs->fyaw, HUE_OWN, 36);
      if (pct >= 28){
        put_spot(f, fx + 12000, fy + 46000, fz + hs->cam_dz * 18000, 10, 0xEFF, 5);
      }
    } else if (pct < 62){
      /* 3. Still seated: the light under the hood opens. */
      int t_eye = pct - 42;
      put_fig(f, hs->model, hs->pose_sit + 1, fx, fy, fz, hs->fyaw, HUE_WARM, 60 + t_eye * 6);
      put_spot(f, fx, fy + 68000, fz + hs->cam_dz * 12000, 7 + t_eye / 2, 0xEFF, 6);
    } else if (pct < 82){
      /* 4. Lifts head and rises gently once from sitting to standing. */
      int step = fx_clamp(((pct - 62) * hs->poses_up) / 20, 0, hs->poses_up - 1);
      int rev = (hs->poses_up - 1) - step;
      put_fig(f, hs->model, hs->pose_up + rev, fx, fy, fz, hs->fyaw, HUE_OWN, 160);
    } else {
      /* 5. Standing awake in the soft daylight of their world. */
      put_fig(f, hs->model, hs->pose_stand, fx, fy, fz, hs->fyaw, HUE_OWN, 190);
    }
    return;
  }

  /* Shot 3 (44..56 s): Island in real morning sun (handled by island_sun_day). */
  if (m < 3600) return;

  /* Shots 4 & 5 (60..94 s): the meadow outside. */
  if (m < 4020){
    /* 4a (60..67 s): Emerging from the crack, blinking, shading eyes, sitting, kneeling. */
    int e = m - 3600;
    int ex = lerp_pos(964, 1008, e, 0, 160);
    int ez = lerp_pos(660, 688, e, 0, 160);
    int epose = e < 160 ? POSE_EIGHTH_UNHOODED_WALK + (e / 9) % POSES_EIGHTH_UNHOODED_WALK
                        : POSE_EIGHTH_UNHOODED_SHADE_EYES + fx_min((e - 160) / 36, POSES_EIGHTH_UNHOODED_SHADE_EYES - 1);
    put_meadow_fig(f, MODEL_EIGHTH_UNHOODED, epose, ex, ez, e < 160 ? 35 : 105, 18);

    int gx = lerp_pos(964, 944, e, 30, 210);
    int gz = lerp_pos(660, 736, e, 30, 210);
    int gpose = e < 210 ? POSE_GRANDMOTHER_WALK + (e / 11) % POSES_GRANDMOTHER_WALK
              : e < 280 ? POSE_GRANDMOTHER_SIT_DOWN + fx_min((e - 210) / 24, POSES_GRANDMOTHER_SIT_DOWN - 1)
                        : POSE_GRANDMOTHER_LAUGH + ((e - 280) / 22) % POSES_GRANDMOTHER_LAUGH;
    if (e >= 30) put_meadow_fig(f, MODEL_GRANDMOTHER, gpose, gx, gz, 95, 18);

    int fx = lerp_pos(964, 904, e, 70, 230);
    int fz = lerp_pos(660, 728, e, 70, 230);
    int fpose = e < 230 ? POSE_GARDENER_WALK + (e / 10) % POSES_GARDENER_WALK
                        : POSE_GARDENER_KNEEL_PLANT + ((e - 230) / 28) % POSES_GARDENER_KNEEL_PLANT;
    if (e >= 70) put_meadow_fig(f, MODEL_GARDENER, fpose, fx, fz, 120, 18);

    if (e >= 110){
      put_meadow_fig(f, MODEL_KITE_FLYER, POSE_KITE_FLYER_RUN + (e / 6) % POSES_KITE_FLYER_RUN,
                     lerp_pos(964, 1020, e, 110, 420), lerp_pos(660, 768, e, 110, 420), 65, 18);
    }
    if (e >= 150){
      put_meadow_fig(f, MODEL_DIVER, POSE_DIVER_WALK + (e / 10) % POSES_DIVER_WALK,
                     lerp_pos(964, 932, e, 150, 360), lerp_pos(660, 756, e, 150, 360), 100, 18);
    }
    if (e >= 180){
      put_meadow_fig(f, MODEL_MACHINIST, POSE_MACHINIST_WALK + (e / 8) % POSES_MACHINIST_WALK,
                     lerp_pos(964, 984, e, 180, 380), lerp_pos(660, 720, e, 180, 380), 70, 18);
    }
    if (e >= 220){
      put_meadow_fig(f, MODEL_SINGER, POSE_SINGER_STAND + (e / 30) % POSES_SINGER_STAND,
                     lerp_pos(964, 916, e, 220, 400), lerp_pos(660, 704, e, 220, 400), 110, 18);
    }
    if (e >= 260){
      put_meadow_fig(f, MODEL_SMITH, POSE_SMITH_STAND + (e / 32) % POSES_SMITH_STAND,
                     lerp_pos(964, 888, e, 260, 420), lerp_pos(660, 708, e, 260, 420), 95, 18);
    }
  } else if (m < 4440){
    /* 4b (67..74 s): Kite rises; Machinist fetches Eighth by the hand. */
    int e = m - 4020;
    int mx, mz, myaw, mpose;
    int ex, ez, eyaw, epose;
    if (e < 150){
      mx = lerp_pos(984, 1000, e, 0, 150);
      mz = lerp_pos(720, 692, e, 0, 150);
      myaw = 300;
      mpose = POSE_MACHINIST_WALK + (e / 8) % POSES_MACHINIST_WALK;
      ex = 1008 * 8192; ez = 688 * 8192; eyaw = 120;
      epose = POSE_EIGHTH_UNHOODED_STAND + (e / 36) % POSES_EIGHTH_UNHOODED_STAND;
    } else if (e < 210){
      mx = 1000 * 8192; mz = 692 * 8192; myaw = 330; mpose = POSE_MACHINIST_COUNT;
      ex = 1008 * 8192; ez = 688 * 8192; eyaw = 150; epose = POSE_EIGHTH_UNHOODED_STAND;
    } else {
      mx = lerp_pos(1000, 976, e, 210, 420);
      mz = lerp_pos(692, 744, e, 210, 420);
      myaw = 115;
      mpose = POSE_MACHINIST_WALK + (e / 9) % POSES_MACHINIST_WALK;
      ex = lerp_pos(1008, 988, e, 210, 420);
      ez = lerp_pos(688, 744, e, 210, 420);
      eyaw = 115;
      epose = POSE_EIGHTH_UNHOODED_WALK + (e / 10) % POSES_EIGHTH_UNHOODED_WALK;
    }
    put_meadow_fig(f, MODEL_MACHINIST, mpose, mx, mz, myaw, 18);
    put_meadow_fig(f, MODEL_EIGHTH_UNHOODED, epose, ex, ez, eyaw, 18);

    int kx = lerp_pos(1020, 1096, e, 0, 320);
    int kz = lerp_pos(768, 864, e, 0, 320);
    int kpose = e < 320 ? POSE_KITE_FLYER_RUN + (e / 6) % POSES_KITE_FLYER_RUN
                        : POSE_KITE_FLYER_FLY_KITE + (e / 14) % POSES_KITE_FLYER_FLY_KITE;
    put_meadow_fig(f, MODEL_KITE_FLYER, kpose, kx, kz, 55, 18);
    int kite_y = lerp_pos(320, 396, e, 40, 340);
    put_fig(f, MODEL_KITE, POSE_KITE_FLY, kx + (2 << FIX_SHIFT), kite_y, kz + (2 << FIX_SHIFT), 55, HUE_OWN, 44);

    put_meadow_fig(f, MODEL_GRANDMOTHER, POSE_GRANDMOTHER_SIT + (e / 40) % POSES_GRANDMOTHER_SIT, 944 * 8192, 736 * 8192, 90, 18);
    put_meadow_fig(f, MODEL_GARDENER, POSE_GARDENER_KNEEL_PLANT + (e / 34) % POSES_GARDENER_KNEEL_PLANT, 904 * 8192, 728 * 8192, 110, 18);
    put_meadow_fig(f, MODEL_DIVER, POSE_DIVER_STAND + (e / 36) % POSES_DIVER_STAND, 932 * 8192, 768 * 8192, 80, 18);
    put_meadow_fig(f, MODEL_SINGER, POSE_SINGER_SING + (e / 24) % POSES_SINGER_SING, 916 * 8192, 712 * 8192, 95, 18);
    put_meadow_fig(f, MODEL_SMITH, POSE_SMITH_STAND + (e / 40) % POSES_SMITH_STAND, 888 * 8192, 716 * 8192, 85, 18);
  } else if (m < 4920){
    /* 4c (74..82 s): The last one steps out, looks at their small lamp, sets it in the grass. */
    int e = m - 4440;
    int px = 964 * 8192;
    int pz = lerp_pos(660, 708, e, 0, 180);
    int ppose;
    if (e < 180) ppose = POSE_PLAYER_SMALL_WALK_LAMP + (e / 9) % POSES_PLAYER_SMALL_WALK_LAMP;
    else if (e < 260) ppose = POSE_PLAYER_SMALL_STAND_LAMP + ((e - 180) / 36) % POSES_PLAYER_SMALL_STAND_LAMP;
    else if (e < 360) ppose = POSE_PLAYER_SMALL_SET_LAMP + fx_min((e - 260) / 34, POSES_PLAYER_SMALL_SET_LAMP - 1);
    else ppose = POSE_PLAYER_SMALL_STAND_FREE + ((e - 360) / 36) % POSES_PLAYER_SMALL_STAND_FREE;
    put_meadow_fig(f, MODEL_PLAYER_SMALL, ppose, px, pz, 90, 18);
    if (e >= 340){
      int ly = ground_y(120, 89, 40);
      put_fig(f, MODEL_HAND_LAMP, POSE_HAND_LAMP_LIT, (120 << FIX_SHIFT) + FIX_HALF, ly << FIX_SHIFT, (89 << FIX_SHIFT) + FIX_HALF, 0, HUE_OWN, 20);
      put_spot(f, (120 << FIX_SHIFT) + FIX_HALF, (ly << FIX_SHIFT) + 22000, (89 << FIX_SHIFT) + FIX_HALF, 10, 0x6BF, 2);
    }
    put_meadow_fig(f, MODEL_GRANDMOTHER, POSE_GRANDMOTHER_SIT, 944 * 8192, 744 * 8192, 260, 18);
    put_meadow_fig(f, MODEL_EIGHTH_UNHOODED, POSE_EIGHTH_UNHOODED_STAND, 988 * 8192, 744 * 8192, 240, 18);
    put_meadow_fig(f, MODEL_MACHINIST, POSE_MACHINIST_STAND, 976 * 8192, 744 * 8192, 250, 18);
  } else {
    /* Shot 5 (82..94 s): Wide morning vista with all nine across the meadow and kite high. */
    int e = m - 4920;
    int ly = ground_y(120, 89, 40);
    put_fig(f, MODEL_HAND_LAMP, POSE_HAND_LAMP_LIT, (120 << FIX_SHIFT) + FIX_HALF, ly << FIX_SHIFT, (89 << FIX_SHIFT) + FIX_HALF, 0, HUE_OWN, 20);
    put_meadow_fig(f, MODEL_PLAYER_SMALL, POSE_PLAYER_SMALL_STAND_FREE + (e / 40) % POSES_PLAYER_SMALL_STAND_FREE, 964 * 8192, 728 * 8192, 85, 18);
    put_meadow_fig(f, MODEL_GARDENER, POSE_GARDENER_KNEEL_PLANT + (e / 36) % POSES_GARDENER_KNEEL_PLANT, 904 * 8192, 756 * 8192, 70, 18);
    put_meadow_fig(f, MODEL_DIVER, POSE_DIVER_STAND + (e / 36) % POSES_DIVER_STAND, 936 * 8192, 824 * 8192, 95, 18);
    put_meadow_fig(f, MODEL_KITE_FLYER, POSE_KITE_FLYER_FLY_KITE + (e / 16) % POSES_KITE_FLYER_FLY_KITE, 1088 * 8192, 856 * 8192, 70, 18);
    int sway = fx_sin((e * 18) & ANGLE_MASK) >> 1;
    put_fig(f, MODEL_KITE, POSE_KITE_FLY, 1112 * 8192 + sway, 384 * 8192, 888 * 8192, 70, HUE_OWN, 44);
    put_meadow_fig(f, MODEL_MACHINIST, POSE_MACHINIST_STAND + (e / 32) % POSES_MACHINIST_STAND, 996 * 8192, 764 * 8192, 90, 18);
    put_meadow_fig(f, MODEL_EIGHTH_UNHOODED, POSE_EIGHTH_UNHOODED_STAND + (e / 38) % POSES_EIGHTH_UNHOODED_STAND, 1012 * 8192, 760 * 8192, 85, 18);
    put_meadow_fig(f, MODEL_SINGER, POSE_SINGER_STAND + (e / 38) % POSES_SINGER_STAND, 880 * 8192, 800 * 8192, 80, 18);
    put_meadow_fig(f, MODEL_GRANDMOTHER, POSE_GRANDMOTHER_SIT + (e / 44) % POSES_GRANDMOTHER_SIT, 948 * 8192, 780 * 8192, 90, 18);
  }

  /* Credit cards for Ending 2 — all names in exact order, tucked calmly in the sky. */
  credit_card(f, m, 3660, 3840, "MADE FOR THE DIOPTASE", "A HOME-MADE COMPUTER", NULL, 20, 0);
  credit_card(f, m, 3870, 4050, "GAME AND ENGINE", "CLAUDE OPUS 5.6", NULL, 20, 0);
  credit_card(f, m, 4080, 4260, "WORLDS", "GPT-6.3 ASTRA", "GEMINI NEON", 18, 0);
  credit_card(f, m, 4290, 4470, "PICTURES AND RENDERER", "GPT-6.3 ASTRA", NULL, 20, 0);
  credit_card(f, m, 4500, 4680, "FIGURES AND SCENES", "GEMINI NEON", NULL, 20, 0);
  credit_card(f, m, 4710, 4890, "MUSIC AND SOUND", "GEMINI NEON", NULL, 20, 0);
  credit_card(f, m, 4920, 5080, "AFTER GEODE", "BY CLAUDE FABLE 5.2", NULL, 20, 0);
  credit_card(f, m, 5100, 5240, "AND YOU, THE NINTH", NULL, NULL, 26, 0);
  credit_card(f, m, 5260, 5430, "GEODE 2", "THE NINTH", NULL, 96, 1);
}

/* ---- Public ending interface called from game.c ---- */

void ending_begin(int which){
  if (which != 1 && which != 2) return;
  active = which;
  tick = 0;
  song_reset();
  hold_fade = 0;
  fade_white = 0;
  e1_phase = 0;
  e2_phase = 0;
  e2_air_idx = -2;
  e2_cracked = 0;
}

int ending_running(void){
  return active != 0;
}

void ending_tick(struct Input* in){
  if (!active) return;
  if (in){
    in->held = 0;
    in->pressed = 0;
  }
  sparks_tick();
  if (active == 1) ending1_tick();
  else if (active == 2) ending2_tick();
  tick += 1;
}

void ending_draw(struct Frame* f){
  if (!active) return;
  f->flats = 0;
  f->box = 0;
  if (f->models > DRAWN_MODELS - 16) f->models = DRAWN_MODELS - 16;
  f->cam.x = cam_x | 8;
  f->cam.y = fx_clamp(cam_y, FIX_ONE, (WORLD_H - 2) << FIX_SHIFT);
  f->cam.z = cam_z | 8;
  f->cam.yaw = cam_yaw & ANGLE_MASK;
  f->cam.pitch = fx_clamp(cam_pitch, -PITCH_MAX, PITCH_MAX);
  f->view = tables_view(f->cam.y, f->cam.pitch);
  air_lamp(0);
  tables_sky(f->view);

  if (active == 1) ending1_draw(f);
  else if (active == 2) ending2_draw(f);

  if (fade_white){
    f->white = fx_clamp(hold_fade, 0, 16);
    f->dark = 0;
  } else {
    f->dark = fx_clamp(hold_fade, 0, 16);
    f->white = 0;
  }
}
