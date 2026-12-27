/* THE FLATS: visceral ground speed (rushing polygon rims + hashed 16 m upright salt clutter
 * within 3..15 m + spread fine dust), deep starlit sky (Milky Way arch, extra stars, falling
 * stars, city & moon horizon glows), 20-lorry perimeter convoy, mirages, and the post-duel
 * rain-to-sky-mirror set piece (8 s silence -> MUSIC_RAIN_GLASS, doubled convoy lamps, tail
 * reflections under our car, upside-down stars & film 4, and fine silver water wake). */
#include "region.h"
#include "night.h"
#include "figure.h"

#define CONVOY_N 20
#define CONVOY_SPEED SPEED(16)
#define WAKE_N 20
#define MIRAGE_N 5
#define PLOUGH_N 7
#define RUNNER_N 8
#define PLOUGH_LIT_BEATS 3600        /* 60 s per pole before it goes dark again */

struct Lorry {
  struct Spot at;
  struct Lie lie;
  int flash;
  int kind;                          /* 0 box trailer, 1 tank trailer */
};

static struct Lorry convoy[CONVOY_N];
static int convoy_ok;
static int mirror_chunk;             /* named group chunk for upside-down film 4 */
static int rain_phase;               /* 0 dry night, 1 rain transition, 2 star mirror */
static int rain_beats;
static int wake_lx[WAKE_N];
static int wake_ly[WAKE_N];
static int wake_rx[WAKE_N];
static int wake_ry[WAKE_N];
static int wake_head;
static int wake_count;

/* Meeting 1: Broadcast hut under the 90 m mast (Pan s=1274, x=+62.5 -> world (74, -62.5)). */
static int hut_wave;

/* Meeting 2: The Plough — seven dark lamp-poles on north Pan mirroring the 7 bright stars above them. */
static short plough_xy[PLOUGH_N][2] = {
  {-460, 24},                        /* 0: Alkaid (handle tip near Pan lane) */
  {-360, 48},                        /* 1: Mizar */
  {-260, 70},                        /* 2: Alioth */
  {-160, 88},                        /* 3: Megrez (bowl NW) */
  {-110, 34},                        /* 4: Phecda (bowl SW) */
  {10,   42},                        /* 5: Merak  (bowl SE) */
  {30,   104}                        /* 6: Dubhe  (bowl NE) */
};
/* Matching 7-star Plough asterism standing brighter than its neighbours right above the poles! */
static short plough_sky[PLOUGH_N][2] = {
  {19, 17},
  {13, 19},
  {7,  20},
  {0,  19},
  {-2, 12},
  {-11, 12},
  {-13, 20}
};
static int plough_timer[PLOUGH_N];
static int plough_done;

/* Meeting 3: Playful hopping light that waits when you fall back and leads to the wreck pen. */
#define RTRAIL_N 6
static short runner_xy[RUNNER_N][2] = {
  {-280, -38},
  {-120, -48},
  {40, -54},
  {220, -56},
  {380, -36},
  {510, 6},
  {620, 44},
  {660, 88}
};
static int runner_x;
static int runner_y;
static int runner_z;
static int rtrail_x[RTRAIL_N];
static int rtrail_y[RTRAIL_N];
static int rtrail_z[RTRAIL_N];
static int rtrail_head;
static int runner_wp;
static int runner_hop;
static int runner_wait;
static int runner_spin;
static int runner_done;

/* Four mirages that fade out as one approaches, plus one steady beacon near the plane wreck. */
static short mirage_xy[MIRAGE_N][2] = {
  {-620, 420},
  {-140, 680},
  {980, 410},
  {420, -280},
  {580, 58}                          /* the fifth stays: the plane wreck */
};

/* Toggle a compiled named-group chunk in g_hidden (bounds checked). */
static void set_hidden(int chunk, int hidden){
  if (chunk < 0 || chunk >= 1024) return;
  if (hidden) g_hidden[chunk >> 3] |= (unsigned char)(1 << (chunk & 7));
  else g_hidden[chunk >> 3] &= (unsigned char)~(1 << (chunk & 7));
}

/* Set THE FLATS signature deep starlit sky: low moon north over the pass, painted Milky Way,
 * and full polished-salt sky reflection (`g_hour.mirror = 16`) after the post-duel rain. */
static void apply_salt_hour(int mirror){
  if (st.stage >= 9) return;
  hour_set(&g_hour, "night");
  /* Bright silver-blue moonlight on the dry salt crust; crisp dark-sky contrast when mirrored. */
  g_hour.sky.r = mirror ? 24 : 48;
  g_hour.sky.g = mirror ? 28 : 54;
  g_hour.sky.b = mirror ? 52 : 78;
  g_hour.sky_top = 0x050616;
  g_hour.sky_middle = 0x101634;
  g_hour.sky_low = 0x423156;
  g_hour.haze = 0x362848;
  g_hour.haze_near = 48;
  g_hour.haze_far = 900;
  g_hour.moon_yaw = DEGREES(90);     /* north: above the pass ahead */
  g_hour.moon_up = DEGREES(18);
  g_hour.stars = 16;
  g_hour.clouds = mirror ? 1 : 3;
  g_hour.wet = mirror ? 16 : 3;
  g_hour.mirror = mirror ? 16 : 0;
  g_hour.rain = 0;
}

/* Advance a convoy spot along the Pan -> SaltRim perimeter circuit, keeping an outer lane. */
static void convoy_step(struct Lorry* l, int dist){
  l->at.along += dist;
  int crossed = road_cross(&l->at);
  if (crossed < 0){
    int pan = region_edge("Pan");
    l->at.edge = pan >= 0 ? pan : 0;
    l->at.along = M(20);
  }
  road_lie(&l->lie, &l->at);
  int target = l->lie.right_side > M(100) ? M(96) : l->lie.right_side - M(18);
  if (target < M(20)) target = M(20);
  l->at.across = fx_toward(l->at.across, target, CM(14));
  road_lie(&l->lie, &l->at);
}

/* Seed 20 lorries spaced around the salt circuit so a slow necklace of lamps circles the lake. */
static void convoy_init(void){
  int pan = region_edge("Pan");
  convoy_ok = 0;
  if (pan < 0) return;
  for (int i = 0; i < CONVOY_N; ++i){
    struct Lorry* l = convoy + i;
    l->at.edge = pan;
    l->at.along = M(80);
    l->at.across = M(96);
    l->at.over = 0;
    l->at.yaw = 0;
    l->flash = 0;
    l->kind = i & 1;
    road_lie(&l->lie, &l->at);
    int steps = i * 11;
    for (int s = 0; s < steps; ++s) convoy_step(l, M(30));
  }
  convoy_ok = 1;
}

void salt_open(void){
  int mt = region_thing("film_4_mirror");
  mirror_chunk = mt >= 0 ? g_region.things[mt].chunk : NONE;
  set_hidden(mirror_chunk, 1);
  wake_head = 0;
  wake_count = 0;
  rain_beats = 0;
  hut_wave = 0;

  /* Restore persistent state for Meetings 2 (Plough) and 3 (Running light). */
  plough_done = thing_open("plough_done");
  for (int i = 0; i < PLOUGH_N; ++i){
    char nm[10] = "plough_0";
    nm[7] = (char)('0' + i);
    plough_timer[i] = plough_done ? PLOUGH_LIT_BEATS : 0;
    if (plough_done) thing_tell(nm, 1);
  }
  runner_done = thing_open("runner_done");
  runner_x = M((int)runner_xy[0][0]);
  runner_y = M((int)runner_xy[0][1]);
  runner_z = CM(90);
  for (int i = 0; i < RTRAIL_N; ++i){
    rtrail_x[i] = runner_x;
    rtrail_y[i] = runner_y;
    rtrail_z[i] = runner_z;
  }
  rtrail_head = 0;
  runner_wp = 0;
  runner_hop = 0;
  runner_wait = 1;
  runner_spin = 0;

  if (st.rivals & (1 << RIVAL_TWINS)){
    rain_phase = 2;
    apply_salt_hour(1);
  } else {
    rain_phase = 0;
    apply_salt_hour(0);
  }
  convoy_init();
}

void salt_beat(void){
  struct Car* c = &me.car;
  if (g_beats % 16 == 0 && night_hour() == HOUR_DAY){
    audio_hum(HUM_WIND_DAY, 125);
    audio_hum(HUM_CICADAS, 105);
    audio_hum(HUM_BIRDS, c->v < SPEED(40) ? 75 : 30);
    audio_hum(HUM_TRACTOR, c->v < SPEED(35) ? 65 : 0);
  }

  /* The lake has a night of its own, whatever the hour is elsewhere. */
  if (st.stage < 9) night_keep();
  /* Trigger the post-duel rain-to-mirror set piece: call flats_rain, silence music for 8 s, then MUSIC_RAIN_GLASS. */
  if (rain_phase == 0 && (st.rivals & (1 << RIVAL_TWINS))){
    rain_phase = 1;
    rain_beats = 0;
    radio_tell("flats_rain");
    radio_piece(MUSIC_RAIN_GLASS, 0);
    audio_effect(SFX_THUNDER, 195);
  }
  if (rain_phase == 1){
    rain_beats += 1;
    if (rain_beats == 480){
      /* Eight seconds of hushed rain complete: MUSIC_RAIN_GLASS enters softly as the mirror clears! */
      radio_piece(MUSIC_RAIN_GLASS, LAYER_STAGE_1 | LAYER_STAGE_2 | LAYER_STAGE_3);
    }
    if (rain_beats <= 480){
      int k = rain_beats;
      g_hour.rain = (k * 16) / 480;
      g_hour.clouds = 3 + (k * 13) / 480;
      g_hour.wet = 3 + (k * 13) / 480;
      g_hour.mirror = 0;
      g_hour.stars = 16 - (k * 16) / 480;
      g_hour.haze_far = 620 - (k * 380) / 480;
    } else if (rain_beats < 900){
      int k = rain_beats - 480;
      g_hour.rain = 16 - (k * 16) / 420;
      g_hour.clouds = 16 - (k * 15) / 420;
      g_hour.stars = (k * 16) / 420;
      g_hour.wet = 16;
      g_hour.mirror = (k * 16) / 420;
      g_hour.haze_far = 240 + (k * 380) / 420;
    } else {
      rain_phase = 2;
      apply_salt_hour(1);
      radio_piece(0, 0);
    }
  }

  /* Reveal the upside-down reflection of film 4 on the wet salt below the plane wreck. */
  set_hidden(mirror_chunk, !(g_hour.mirror >= 8 && film_runs() == 4));

  /* Record twin rear-tyre wake tracks and emit fine spread pale dust (dry) or delicate water wake (mirror). */
  if (!c->air && c->lie.sample->ground == GROUND_SALT && c->v > SPEED(10)){
    int ahead[3];
    int right[3];
    lie_axes(&c->lie, c->at.yaw, ahead, right);
    int rx = c->lie.x - BYDIR(CM(140), ahead[0]);
    int ry = c->lie.y - BYDIR(CM(140), ahead[1]);
    if (g_beats % 3 == 0){
      wake_lx[wake_head] = rx - BYDIR(CM(84), right[0]);
      wake_ly[wake_head] = ry - BYDIR(CM(84), right[1]);
      wake_rx[wake_head] = rx + BYDIR(CM(84), right[0]);
      wake_ry[wake_head] = ry + BYDIR(CM(84), right[1]);
      wake_head = (wake_head + 1) % WAKE_N;
      if (wake_count < WAKE_N) wake_count += 1;
    }
    int vx = BYDIR(c->v, ahead[0]) * 2 / 5;
    int vy = BYDIR(c->v, ahead[1]) * 2 / 5;
    if (g_hour.mirror < 8 && g_hour.wet < 12){
      /* Dry salt: fine soft pale dust scattered widely behind both tyres (no rigid beaded trails!). */
      for (int k = 0; k < 3; ++k){
        unsigned r = fx_rand(&g_seed);
        int s = (k == 0) ? -1 : (k == 1) ? 1 : ((r & 1) ? 1 : -1);
        int lat = CM(42) + (int)((r >> 1) & 63) * CM(2);
        int back_j = CM(100) + (int)((r >> 7) & 63) * CM(2);
        int out_v = -CM(4) + (int)((r >> 13) & 31);
        int sx = c->lie.x - BYDIR(back_j, ahead[0]) + BYDIR(lat * s, right[0]);
        int sy = c->lie.y - BYDIR(back_j, ahead[1]) + BYDIR(lat * s, right[1]);
        int svx = vx + BYDIR(out_v * s, right[0]);
        int svy = vy + BYDIR(out_v * s, right[1]);
        int sz = 14 + (int)((r >> 18) & 11);
        int col = (k == 0) ? 0xBBC : (k == 1) ? 0xAAB : 0x99A;
        spark_new(sx, sy, c->lie.z + CM(8) + (int)((r >> 22) & 15) * CM(1),
                  svx, svy, 85 + (int)((r >> 26) & 63) * 2,
                  10 + (int)((r >> 16) & 7), sz, col, SPARK_SMOKE);
      }
    } else {
      /* Mirror water: NO dust; whisper-fine spray with independent left/right births, small size,
       * and short life so droplets fade cleanly before reaching the bottom of the screen! */
      for (int s = -1; s <= 1; s += 2){
        unsigned r = fx_rand(&g_seed);
        if ((r % 5) != 0) continue;
        int lat = CM(76) + (int)((r >> 3) & 31);
        int back_j = CM(120) + (int)((r >> 8) & 31) * CM(2);
        int sx = c->lie.x - BYDIR(back_j, ahead[0]) + BYDIR(lat * s, right[0]);
        int sy = c->lie.y - BYDIR(back_j, ahead[1]) + BYDIR(lat * s, right[1]);
        int svx = vx + BYDIR((CM(5) + (int)((r >> 13) & 7) * CM(1)) * s, right[0]);
        int svy = vy + BYDIR((CM(5) + (int)((r >> 13) & 7) * CM(1)) * s, right[1]);
        spark_new(sx, sy, c->lie.z + CM(6), svx, svy, 120 + (int)((r >> 16) & 95),
                  5 + (int)((r >> 22) & 3), 6 + (int)((r >> 24) & 3), 0x78A, SPARK_FLOAT);
      }
    }
  }

  /* Move the 20-lorry convoy around the lake; provide slipstream, collision, and flash answer. */
  if (convoy_ok){
    for (int i = 0; i < CONVOY_N; ++i){
      struct Lorry* l = convoy + i;
      convoy_step(l, CONVOY_SPEED);
      if (l->flash > 0) l->flash -= 1;
      int dx = c->lie.x - l->lie.x;
      int dy = c->lie.y - l->lie.y;
      if (fx_abs(dx) > M(240) || fx_abs(dy) > M(240)) continue;
      if (me.flash == 2) l->flash = 22;
      int along = BYDIR(dx, l->lie.ahead[0]) + BYDIR(dy, l->lie.ahead[1]);
      int aside = BYDIR(dx, l->lie.right[0]) + BYDIR(dy, l->lie.right[1]);
      if (along < -M(12) && along > -M(46) && fx_abs(aside) < CM(360) && c->v > SPEED(18))
        me_draught();
      if (along > -M(13) && along < M(4) && fx_abs(aside) < CM(240) && c->at.over < M(4)){
        int push = aside >= 0 ? 1 : -1;
        c->push = push * CM(38);
        if (c->v > SPEED(28)) me_hurt();
        c->v = fx_min(c->v, CONVOY_SPEED + SPEED(4));
      }
    }
  }

  /* Meeting 1 ("A hundred and four and a half"): warm hut window at the foot of the 90 m mast.
   * Passing by the window sets MET_HUT, lights the ON-AIR beacon, and makes the operator raise
   * a hand casually without turning round from the turntable! */
  if (hut_wave > 0) hut_wave -= 1;
  {
    int hfar = fx_near_hypot(c->lie.x - M(74), c->lie.y - (-M(57)));
    if (hfar < M(28)){
      if (hut_wave < 90) hut_wave = 240;
      if (!met(MET_HUT)){
        meet(MET_HUT);
        thing_tell("hut_done", 1);
      }
    }
  }

  /* Meeting 2 ("The Plough"): flash within 120 m (145 m for Pole 0 near the pillars so an
   * accidental flash wakes it!) lights a pole for 60 s; all 7 burning locks them + bowl ON! */
  if (!plough_done){
    int lit_n = 0;
    for (int i = 0; i < PLOUGH_N; ++i){
      char nm[10] = "plough_0";
      nm[7] = (char)('0' + i);
      if (me.flash >= 20){
        int pfar = fx_near_hypot(c->lie.x - M((int)plough_xy[i][0]), c->lie.y - M((int)plough_xy[i][1]));
        int reach = (i == 0) ? M(145) : M(120);
        if (pfar < reach && plough_timer[i] < PLOUGH_LIT_BEATS - 60){
          plough_timer[i] = PLOUGH_LIT_BEATS;
          thing_tell(nm, 1);
          audio_effect(SFX_TUBES, 195);
        }
      }
      if (plough_timer[i] > 0){
        plough_timer[i] -= 1;
        if (plough_timer[i] == 0) thing_tell(nm, 0);
        else lit_n += 1;
      }
    }
    if (lit_n == PLOUGH_N){
      plough_done = 1;
      thing_tell("plough_done", 1);
      for (int i = 0; i < PLOUGH_N; ++i){
        char nm[10] = "plough_0";
        nm[7] = (char)('0' + i);
        plough_timer[i] = PLOUGH_LIT_BEATS;
        thing_tell(nm, 1);
      }
      audio_effect(SFX_DUEL_WIN, 220);
    }
  }

  /* Meeting 3 ("Something runs before us"): playful hopping light that beckons, runs ahead
   * 22..52 m in front of us, stops and double-hops playfully when we fall back, spin-hops on
   * flash, and leads straight to the hidden Plane Wreck Mesh Pen! */
  if (!runner_done){
    int d = fx_near_hypot(c->lie.x - runner_x, c->lie.y - runner_y);
    if (runner_spin > 0) runner_spin -= 1;
    if (me.flash == 24 && d < M(150)){
      runner_spin = 44;
      for (int k = 0; k < 5; ++k)
        spark_new(runner_x, runner_y, runner_z, ((int)(fx_rand(&g_seed) & 1023) - 512) * 3,
                  ((int)(fx_rand(&g_seed) & 1023) - 512) * 3, 950 + k * 250, 16, 12, 0x9FE, SPARK_LIGHT);
    }
    int tx = M((int)runner_xy[runner_wp][0]);
    int ty = M((int)runner_xy[runner_wp][1]);
    int at_end = (runner_wp == RUNNER_N - 1);
    int waiting = (runner_wp == 0 && d > M(52)) || (runner_wp > 0 && d > M(56)) || at_end;
    runner_wait = waiting;

    if ((g_beats & 1) == 0){
      rtrail_x[rtrail_head] = runner_x;
      rtrail_y[rtrail_head] = runner_y;
      rtrail_z[rtrail_head] = runner_z;
      rtrail_head = (rtrail_head + 1) % RTRAIL_N;
    }

    int prev_sin = fx_sin(runner_hop);
    runner_hop = (runner_hop + (waiting ? 1600 : 2250)) & ANGLE_MASK;
    int cur_sin = fx_sin(runner_hop);
    int bounce = fx_abs(cur_sin);
    int amp = runner_spin ? CM(360) : waiting ? CM(240) : CM(290);
    runner_z = CM(75) + BYDIR(amp, bounce);
    /* Emit a tiny sparkling touch-down puff each time the light bounces off the salt! */
    if ((prev_sin < 0 && cur_sin >= 0) || (prev_sin > 0 && cur_sin <= 0)){
      if (d < M(220))
        spark_new(runner_x, runner_y, CM(14), 0, 0, 340, 12, 14, 0x8FE, SPARK_LIGHT);
    }

    if (!waiting){
      /* Advance toward next waypoint, staying playfully 24..52 m ahead of the car. */
      int wx = tx - runner_x;
      int wy = ty - runner_y;
      int wd = fx_near_hypot(wx, wy);
      if (wd < M(14) && runner_wp < RUNNER_N - 1){
        runner_wp += 1;
      } else if (wd > M(2)){
        int spd = (d < M(32)) ? fx_max(SPEED(50), c->v + SPEED(12))
                : (d < M(46)) ? fx_max(SPEED(36), c->v + SPEED(3))
                : SPEED(20);
        if (spd > SPEED(64)) spd = SPEED(64);
        runner_x += fx_muldiv(wx, spd, wd);
        runner_y += fx_muldiv(wy, spd, wd);
      }
    } else if (runner_wp == 0 && d <= M(52)){
      runner_wp = 1;
    }

    /* Arrived at the hidden wreck pen together: celebratory spark fountain + light permanent trail! */
    if (at_end && d < M(58)){
      runner_done = 1;
      thing_tell("runner_done", 1);
      audio_effect(SFX_POSTCARD, 220);
      for (int k = 0; k < 12; ++k){
        int ang = k * (ANGLE_TURN / 12);
        spark_new(runner_x, runner_y, CM(120), BYDIR(SPEED(8), fx_cos(ang)),
                  BYDIR(SPEED(8), fx_sin(ang)), 1200 + (k & 3) * 300, 26, 14,
                  (k & 1) ? 0x9FE : 0x6EF, SPARK_LIGHT);
      }
    }
  }
}

/* Draw one convoy tractor (and coupled trailer) as full 3D figures when close. */
static void draw_lorry_close(struct Frame* f, struct Lorry* l){
  if (f->figures + 2 > DRAWN_FIGURES) return;
  int light = l->lie.sample ? l->lie.sample->light : 40;
  struct Tint tint;
  light_of_hour(&tint, light);

  struct FigureDraw* d = &f->figure[f->figures++];
  d->fig = FIG_HAUL;
  d->pose = d->pose2 = (short)figure_pose(FIG_HAUL, HAUL_STAND);
  d->mix = 0;
  d->x = l->lie.x;
  d->y = l->lie.y;
  d->z = l->lie.z;
  for (int k = 0; k < 3; ++k){
    d->ahead[k] = (short)l->lie.ahead[k];
    d->right[k] = (short)l->lie.right[k];
    d->up[k] = (short)l->lie.up[k];
  }
  d->scale = 256;
  d->light = tint;
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 70;
  d->lamps = HAUL_LAMP_HEAD_L | HAUL_LAMP_HEAD_R | HAUL_LAMP_BEACON_L | HAUL_LAMP_BEACON_R
           | HAUL_LAMP_TAIL_L | HAUL_LAMP_TAIL_R | (l->flash ? (HAUL_LAMP_FOG_L | HAUL_LAMP_FOG_R) : 0);
  d->parts = 0;

  struct FigureDraw* tr = &f->figure[f->figures++];
  int tfig = l->kind ? FIG_TRAILER_TANK : FIG_TRAILER_BOX;
  tr->fig = (short)tfig;
  tr->pose = tr->pose2 = (short)figure_pose(tfig, 0);
  tr->mix = 0;
  tr->x = l->lie.x - BYDIR(CM(960), l->lie.ahead[0]);
  tr->y = l->lie.y - BYDIR(CM(960), l->lie.ahead[1]);
  tr->z = l->lie.z - BYDIR(CM(960), l->lie.ahead[2]);
  for (int k = 0; k < 3; ++k){
    tr->ahead[k] = (short)l->lie.ahead[k];
    tr->right[k] = (short)l->lie.right[k];
    tr->up[k] = (short)l->lie.up[k];
  }
  tr->scale = 256;
  tr->light = tint;
  tr->paint = -1;
  tr->look = LOOK_PLAIN;
  tr->much = 0;
  tr->tint = 0;
  tr->shine = 60;
  tr->lamps = TRAILER_BOX_LAMP_TAIL_L | TRAILER_BOX_LAMP_TAIL_R;
  tr->parts = 0;
}

/* The broken rim of a salt plate only catches light at grazing angles.
 * Keep each chip fixed in the world, even when the camera swings aside.
 * On flooded ground the survey stakes and the wake take their place. */
static void draw_salt_clutter(struct Frame* f){
  struct Car* c = &me.car;
  if (c->lie.sample->ground != GROUND_SALT || c->at.over > M(10)) return;
  int mirror = g_hour.mirror >= 8 || g_hour.wet >= 12;
  int lit = me_lamps();
  if (!mirror && (!lit || g_hour.lamp.r <= 22)) return;
  int gx = (c->lie.x >> 20) * 16;
  int gy = (c->lie.y >> 20) * 16;
  int ahead[3];
  int right[3];
  lie_axes(&c->lie, c->at.yaw, ahead, right);
  /* Match the beam's one-metre half-width at the bumper and its
   * quarter-metre spread per metre ahead. Fade before the cell edge. */
  for (int ix = -2; ix <= 2; ++ix){
    for (int iy = -2; iy <= 2; ++iy){
      int cx = gx + ix * 16;
      int cy = gy + iy * 16;
      unsigned h = (unsigned)cx * 73856093u ^ (unsigned)cy * 19349663u ^ 0x5A17u;
      int count = mirror ? 2 : 10;
      for (int slot = 0; slot < count; ++slot){
        h = h * 1664525u + 1013904223u;
        int px = M(cx + (int)(h & 15));
        int py = M(cy + (int)((h >> 4) & 15));
        int dx = px - c->lie.x;
        int dy = py - c->lie.y;
        int fwd = BYDIR(dx, ahead[0]) + BYDIR(dy, ahead[1]);
        int lat = fx_abs(BYDIR(dx, right[0]) + BYDIR(dy, right[1]));
        if (fwd < M(4) || fwd > M(38) || lat >= CM(50) + fwd/4) continue;
        int a[3];
        int b[3];
        a[0] = px; a[1] = py; a[2] = CM(4);
        b[0] = px; b[1] = py;
        if (mirror){
          if ((h >> 8) % 5 != 2 || !lit) continue;
          b[2] = CM(90);
          stroke_add(f, a, b, 9, 0x345);
          glow_add(f, px, py, CM(92), 22, (h & 0x1000) ? 0x268 : 0x887, GLOW_ROUND, 1);
          continue;
        }

        /* A cool facet beneath a short warm edge gives the
         * chip thickness without drawing upright chevrons in the road. */
        int ang = (int)(h >> 12) & ANGLE_MASK;
        int len = CM(9 + (int)((h >> 21) & 15));
        int strength = fx_min(16, (M(38)-fwd) >> 16) * fx_min(4,lit) / 4;
        b[0] += BYDIR(len, fx_cos(ang));
        b[1] += BYDIR(len, fx_sin(ang));
        b[2] = CM(6 + (int)((h >> 10) & 3));
        int warm = dimmed((h & 0x100) ? 0x567 : 0x444, strength);
        if (warm) stroke_add(f, a, b, 11, warm);
        if (fwd < M(15)){
          b[0] = px + (b[0]-px)/3;
          b[1] = py + (b[1]-py)/3;
          b[2] = CM(4);
          stroke_add(f, a, b, 12, dimmed(0x321, strength));
        }
      }
    }
  }

  /* Whisper-fine short silver V-wake ONLY on the post-rain mirror water (fades well above bottom edge). */
  if (mirror && wake_count >= 2){
    int lim = wake_count < 8 ? wake_count : 8;
    for (int i = 1; i < lim; ++i){
      int ia = (wake_head - i + WAKE_N) % WAKE_N;
      int ib = (wake_head - i - 1 + WAKE_N) % WAKE_N;
      if (fx_abs(wake_lx[ia] - wake_lx[ib]) > M(18) || fx_abs(wake_ly[ia] - wake_ly[ib]) > M(18)) continue;
      int a[3];
      int b[3];
      a[0] = wake_lx[ia]; a[1] = wake_ly[ia]; a[2] = CM(5);
      b[0] = wake_lx[ib]; b[1] = wake_ly[ib]; b[2] = CM(5);
      stroke_add(f, a, b, 4, 0x679);
      a[0] = wake_rx[ia]; a[1] = wake_ry[ia]; a[2] = CM(5);
      b[0] = wake_rx[ib]; b[1] = wake_ry[ib]; b[2] = CM(5);
      stroke_add(f, a, b, 4, 0x679);
    }
  }
}

/* Deep sky dome enhancements: 3x pinpoint stars complementing the painted milky_0..3 panels,
 * occasional falling star stroke (both up in the sky and mirrored on the lake), eastern city
 * glow, northern pass moon glow, and our own crimson tail lamps reflected under Seven! */
static void draw_sky_and_mirror(struct Frame* f){
  int cam_x = f->scene.cam.x;
  int cam_y = f->scene.cam.y;
  int cam_z = f->scene.cam.z;
  int fwd_yaw = fx_atan2(f->scene.cam.ahead[1], f->scene.cam.ahead[0]);
  int mirror = (g_hour.mirror >= 8 && g_hour.stars >= 8);
  int star_vis = g_hour.stars;

  /* Eastern city light dome on the horizon (behind when heading west, ahead when heading east)
   * and cool silver moon glow over the northern pass (within haze_far so snow_limit keeps them). */
  if (in_sight(f, cam_x + M(720), cam_y + M(75), M(725)))
    glow_add(f, cam_x + M(720), cam_y + M(75), cam_z + M(18), 950, 0x358, GLOW_ROUND, mirror);
  if (in_sight(f, cam_x - M(40), cam_y + M(720), M(725)))
    glow_add(f, cam_x - M(40), cam_y + M(720), cam_z + M(34), 800, 0x976, GLOW_ROUND, mirror);

  if (star_vis >= 6){
    /* Extra crisp pinpoint stars (3x engine star count) above the horizon (r_hor < haze_far).
     * Note: sky.c paints milky_0..3 and mirrors the whole sky dome when g_hour.mirror > 0! */
    unsigned seed = 31337;
    for (int i = 0; i < 48; ++i){
      int syaw = (int)(fx_rand(&seed) & ANGLE_MASK);
      int diff = fx_turn(fwd_yaw, syaw);
      int elev_deg = 8 + (int)(fx_rand(&seed) % 36);
      if (fx_abs(diff) > DEGREES(45)) continue;

      int r_hor = M(520);
      int sx = cam_x + BYDIR(r_hor, fx_cos(syaw));
      int sy = cam_y + BYDIR(r_hor, fx_sin(syaw));
      int sz = cam_z + BYDIR(r_hor, fx_sin(DEGREES(elev_deg)));
      int col = (i % 5 == 0) ? 0xA98 : (i % 2 == 0) ? 0x98A : 0x765;
      int sz_px = 90 + ((g_beats + i * 11) >> 3 & 23);
      glow_add(f, sx, sy, sz, sz_px, dimmed(col, star_vis / 3), GLOW_ROUND, 0);
    }

    /* Meeting 2: The real 7-star Plough constellation stands unmistakably brighter than all
     * neighbouring stars right above the seven dark poles on the salt (r_hor = 500 m < haze_far). */
    for (int i = 0; i < PLOUGH_N; ++i){
      int syaw = DEGREES((int)plough_sky[i][0]);
      int diff = fx_turn(fwd_yaw, syaw);
      if (fx_abs(diff) > DEGREES(52)) continue;
      int elev = DEGREES((int)plough_sky[i][1]);
      int r_hor = M(500);
      int sx = cam_x + BYDIR(r_hor, fx_cos(syaw));
      int sy = cam_y + BYDIR(r_hor, fx_sin(syaw));
      int sz = cam_z + BYDIR(r_hor, fx_sin(elev));
      int lit = plough_done || plough_timer[i] > 0;
      int sz_halo = lit ? 1650 : 1280;
      int sz_core = lit ? 760 : 580;
      int col = lit ? 0xFFE : 0xDFF;
      glow_add(f, sx, sy, sz, sz_halo, dimmed(col, star_vis), GLOW_ROUND, mirror);
      glow_add(f, sx, sy, sz, sz_core, dimmed(0xFFF, star_vis), GLOW_ROUND, 0);
      glow_add(f, sx, sy, sz, sz_core * 2 / 3, dimmed(0xFFF, star_vis), GLOW_ROUND, 0);
      /* Subtle crisp 4-point star sparkle so the 7 Plough stars read instantly against the night sky. */
      int arm = lit ? M(6) : M(4);
      int a[3], b[3];
      a[0] = sx - BYDIR(arm, fx_sin(syaw)); a[1] = sy + BYDIR(arm, fx_cos(syaw)); a[2] = sz;
      b[0] = sx + BYDIR(arm, fx_sin(syaw)); b[1] = sy - BYDIR(arm, fx_cos(syaw)); b[2] = sz;
      stroke_add(f, a, b, 10, dimmed(col, star_vis));
      a[0] = sx; a[1] = sy; a[2] = sz - arm;
      b[0] = sx; b[1] = sy; b[2] = sz + arm;
      stroke_add(f, a, b, 10, dimmed(col, star_vis));
    }

    /* Occasional falling star (shooting star stroke streaking across the upper night sky every ~5 s!). */
    int cycle = g_beats % 320;
    if (cycle < 22){
      unsigned sh = (unsigned)((g_beats / 320) * 2654435761u);
      int base_yaw = fwd_yaw + ((int)(sh & 15) - 8) * DEGREES(4);
      int dir_y = (sh & 16) ? 1 : -1;
      int y0 = base_yaw + dir_y * cycle * DEGREES(1) / 2;
      int y1 = y0 - dir_y * DEGREES(4);
      int e0 = DEGREES(34) - cycle * DEGREES(1) / 3;
      int e1 = e0 + DEGREES(2);
      int a[3];
      int b[3];
      a[0] = cam_x + BYDIR(M(1500), fx_cos(y0));
      a[1] = cam_y + BYDIR(M(1500), fx_sin(y0));
      a[2] = cam_z + BYDIR(M(1500), fx_sin(e0));
      b[0] = cam_x + BYDIR(M(1500), fx_cos(y1));
      b[1] = cam_y + BYDIR(M(1500), fx_sin(y1));
      b[2] = cam_z + BYDIR(M(1500), fx_sin(e1));
      stroke_add(f, a, b, 220, 0xFFE);
      /* Reflect the falling star upside-down on the flooded salt mirror too! */
      if (mirror && cam_z < M(20)){
        a[0] = cam_x + BYDIR(M(160), fx_cos(y0));
        a[1] = cam_y + BYDIR(M(160), fx_sin(y0));
        a[2] = CM(6);
        b[0] = cam_x + BYDIR(M(190), fx_cos(y1));
        b[1] = cam_y + BYDIR(M(190), fx_sin(y1));
        b[2] = CM(6);
        stroke_add(f, a, b, 16, 0xEDF);
      }
    }
  }

  /* After rain: our own crimson tail lamps mirrored directly under Seven's rear bumper on the still water! */
  if (mirror && !me.car.air && me.car.lie.sample->ground == GROUND_SALT){
    int ahead[3];
    int right[3];
    lie_axes(&me.car.lie, me.car.at.yaw, ahead, right);
    for (int s = -1; s <= 1; s += 2){
      int tx = me.car.lie.x - BYDIR(CM(218), ahead[0]) + BYDIR(CM(62) * s, right[0]);
      int ty = me.car.lie.y - BYDIR(CM(218), ahead[1]) + BYDIR(CM(62) * s, right[1]);
      glow_add(f, tx, ty, me.car.lie.z + CM(4), 52, 0x12F, GLOW_ROUND, 0);
    }
  }
}

/* Draw THE FLATS' three meetings: broadcast hut operator, Plough poles & constellation lines,
 * and the playful hopping light. */
static void draw_meetings(struct Frame* f){
  struct Car* c = &me.car;
  int mirror = g_hour.mirror >= 8 || g_hour.wet >= 12;

  /* Meeting 1: Turntable operator in headphones silhouetted inside the open warm hut window at
   * (74, -61.2). Faces south (back turned to Pan) and raises a hand without turning round! */
  {
    int hx = M(74), hy = -M(61) - CM(20);
    int hfar = fx_near_hypot(c->lie.x - hx, c->lie.y - hy);
    if (hfar < M(110) && in_sight(f, hx, hy, hfar) && f->figures < DRAWN_FIGURES){
      struct FigureDraw* d = &f->figure[f->figures++];
      d->fig = FIG_ATTENDANT;
      if (hut_wave > 0){
        d->pose = d->pose2 = (short)figure_wave(FIG_ATTENDANT, ATTENDANT_WAVE, g_beats >> 3);
      } else {
        d->pose = d->pose2 = (short)figure_pose(FIG_ATTENDANT, ATTENDANT_STAND);
      }
      d->mix = 0;
      d->x = hx;
      d->y = hy;
      d->z = CM(55);
      /* Face south (0, -1, 0): back turned to the open Pan window — never turns round! */
      d->ahead[0] = 0;        d->ahead[1] = -DIR_ONE; d->ahead[2] = 0;
      d->right[0] = -DIR_ONE; d->right[1] = 0;        d->right[2] = 0;
      d->up[0] = 0;           d->up[1] = 0;           d->up[2] = DIR_ONE;
      d->scale = 245;
      d->light.r = 44; d->light.g = 32; d->light.b = 18;
      d->paint = -1;
      d->look = LOOK_PLAIN;
      d->much = 0;
      d->tint = 0;
      d->shine = 20;
      d->lamps = 0;
      d->parts = 0;
      /* Bold dark headphone headband + twin earcups silhouetted against the warm window + turntable! */
      int a[3], b[3];
      a[0] = hx - CM(20); a[1] = hy + CM(2); a[2] = CM(228);
      b[0] = hx + CM(20); b[1] = hy + CM(2); b[2] = CM(228);
      stroke_add(f, a, b, 17, 0x000 | STROKE_COVERS);
      a[0] = hx - CM(20); a[1] = hy + CM(2); a[2] = CM(226);
      b[0] = hx - CM(20); b[1] = hy + CM(2); b[2] = CM(200);
      stroke_add(f, a, b, 24, 0x000 | STROKE_COVERS);
      a[0] = hx + CM(20); a[1] = hy + CM(2); a[2] = CM(226);
      b[0] = hx + CM(20); b[1] = hy + CM(2); b[2] = CM(200);
      stroke_add(f, a, b, 24, 0x000 | STROKE_COVERS);
      /* Dark turntable deck + warm amber strobe dial beside them on the sill. */
      a[0] = hx - CM(72); a[1] = hy - CM(18); a[2] = CM(116);
      b[0] = hx - CM(24); b[1] = hy - CM(18); b[2] = CM(116);
      stroke_add(f, a, b, 18, 0x000 | STROKE_COVERS);
      glow_add(f, hx - CM(48), hy - CM(18), CM(120), 46, 0x39F, GLOW_ROUND, 0);
    }
  }

  /* Meeting 2: The Plough — cold faint pilot glints on unlit poles, bright starlight beacons
   * on lit poles, plus silver constellation lines connecting all 7 star-poles once complete! */
  {
    int any_lit = plough_done;
    for (int i = 0; i < PLOUGH_N; ++i){
      int px = M((int)plough_xy[i][0]);
      int py = M((int)plough_xy[i][1]);
      int pfar = fx_near_hypot(c->lie.x - px, c->lie.y - py);
      if (plough_timer[i] > 0) any_lit = 1;
      if (plough_done || plough_timer[i] > 0){
        if (pfar < M(880) && in_sight(f, px, py, pfar)){
          glow_add(f, px, py, CM(1140), 420, 0xFFE, GLOW_ROUND, 1);
          glow_add(f, px, py, CM(1140), 190, 0xFFF, GLOW_ROUND, 0);
        }
      } else if (pfar < M(420) && in_sight(f, px, py, pfar)){
        /* Subtle slow-pulsing cold blue pilot glint on each dark pole (distinct from warm lamps). */
        int pulse = 6 + ((fx_sin(g_beats * 320 + i * 7000) + DIR_ONE) >> 12);
        glow_add(f, px, py, CM(1140), any_lit ? 72 : 48, dimmed(0xFE9, pulse), GLOW_ROUND, mirror);
      }
    }
    if (plough_done){
      static signed char segs[7][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 3}};
      for (int s = 0; s < 7; ++s){
        int ia = segs[s][0], ib = segs[s][1];
        int ax = M((int)plough_xy[ia][0]), ay = M((int)plough_xy[ia][1]);
        int bx = M((int)plough_xy[ib][0]), by = M((int)plough_xy[ib][1]);
        int afar = fx_near_hypot(c->lie.x - ax, c->lie.y - ay);
        int bfar = fx_near_hypot(c->lie.x - bx, c->lie.y - by);
        /* Require BOTH endpoints well ahead of the near plane so clip_near never thickens a thread. */
        if (afar < M(32) || bfar < M(32) || afar > M(880) || bfar > M(880)) continue;
        if (!in_sight(f, ax, ay, afar) || !in_sight(f, bx, by, bfar)) continue;
        int a[3], b[3];
        a[0] = ax; a[1] = ay; a[2] = CM(1140);
        b[0] = bx; b[1] = by; b[2] = CM(1140);
        stroke_add(f, a, b, 14, 0xCEF);
      }
    }
  }

  /* Meeting 3: Playful hopping aquamarine-gold light + curved parabolic hop-arc trail! */
  if (!runner_done){
    int rfar = fx_near_hypot(c->lie.x - runner_x, c->lie.y - runner_y);
    if (rfar < M(720) && in_sight(f, runner_x, runner_y, rfar)){
      int bob = runner_wait ? ((fx_sin(g_beats * 900) >> 13) * 32) : 0;
      int rx = runner_x + BYDIR(CM(240), fx_cos(g_beats * 520)) * (runner_wait ? 1 : 0);
      int ry = runner_y + BYDIR(CM(240), fx_sin(g_beats * 520)) * (runner_wait ? 1 : 0);
      /* Warm turquoise-gold dancing wisp with crisp white core and soft mirror reflection! */
      glow_add(f, rx, ry, runner_z, 540 + bob, 0x5EF, GLOW_ROUND, 1);
      glow_add(f, rx, ry, runner_z, 290, 0xAFF, GLOW_ROUND, 0);
      glow_add(f, rx, ry, runner_z, 145, 0xFFE, GLOW_ROUND, 0);
      /* Curved fading hop-arc ribbon + luminous bounce stroke so its playful hop reads immediately! */
      int prev_p[3];
      prev_p[0] = rx; prev_p[1] = ry; prev_p[2] = runner_z;
      for (int i = 0; i < RTRAIL_N; ++i){
        int idx = (rtrail_head - 1 - i + RTRAIL_N) % RTRAIL_N;
        int cur_p[3];
        cur_p[0] = rtrail_x[idx]; cur_p[1] = rtrail_y[idx]; cur_p[2] = rtrail_z[idx];
        int tsz = 180 - i * 24;
        if (tsz > 30)
          glow_add(f, cur_p[0], cur_p[1], cur_p[2], tsz, dimmed(0x7FE, 14 - i * 2), GLOW_ROUND, 0);
        if (i < 3)
          stroke_add(f, prev_p, cur_p, 22 - i * 5, dimmed(0x8FE, 12 - i * 3));
        prev_p[0] = cur_p[0]; prev_p[1] = cur_p[1]; prev_p[2] = cur_p[2];
      }
      if (mirror)
        glow_add(f, rx, ry, CM(10), 340, 0x5DC, GLOW_ROUND, 0);
    }
  }
}

void salt_draw(struct Frame* f){
  struct Car* c = &me.car;
  int mirror = g_hour.mirror >= 8 || g_hour.wet >= 12;

  draw_meetings(f);
  draw_sky_and_mirror(f);
  draw_salt_clutter(f);

  /* Convoy of 20 lit lorries: nearest 3 as 3D figures, all others as distant (and doubled when mirrored!) necklaces. */
  if (convoy_ok){
    int drawn_3d = 0;
    for (int i = 0; i < CONVOY_N; ++i){
      struct Lorry* l = convoy + i;
      int far = fx_near_hypot(l->lie.x - c->lie.x, l->lie.y - c->lie.y);
      if (far > M(2800) || !in_sight(f, l->lie.x, l->lie.y, far)) continue;
      if (far < M(220) && drawn_3d < 3){
        draw_lorry_close(f, l);
        drawn_3d += 1;
      } else {
        int head_sz = l->flash ? 240 : 130;
        glow_add(f, l->lie.x, l->lie.y, l->lie.z + CM(150), head_sz, 0x8DF, GLOW_ROUND, 1);
        int tx = l->lie.x - BYDIR(M(12), l->lie.ahead[0]);
        int ty = l->lie.y - BYDIR(M(12), l->lie.ahead[1]);
        glow_add(f, tx, ty, l->lie.z + CM(140), 100, 0x22E, GLOW_ROUND, 1);
        /* Doubled reflection points directly beneath each lorry's lamps on the glassy mirror! */
        if (mirror){
          glow_add(f, l->lie.x, l->lie.y, l->lie.z + CM(8), head_sz * 3 / 4, 0x6BF, GLOW_ROUND, 0);
          glow_add(f, tx, ty, l->lie.z + CM(8), 75, 0x11C, GLOW_ROUND, 0);
        }
      }
    }
  }

  /* Five distant mirages: four shimmer and vanish as you close in; the fifth stays (the wreck). */
  for (int i = 0; i < MIRAGE_N; ++i){
    int mx = M((int)mirage_xy[i][0]);
    int my = M((int)mirage_xy[i][1]);
    int far = fx_near_hypot(mx - c->lie.x, my - c->lie.y);
    if (far > M(2400) || !in_sight(f, mx, my, far)) continue;
    int fade = 16;
    if (i < MIRAGE_N - 1){
      if (far < M(150)) continue;
      if (far < M(340)) fade = (far - M(150)) * 16 / M(190);
    }
    int shimmer = (fx_sin(g_beats * 420 + i * 9000) >> 12);
    int col = i == MIRAGE_N - 1 ? 0xBEF : 0x7DF;
    glow_add(f, mx, my, CM(220) + shimmer * CM(18), 115 + shimmer * 8, dimmed(col, fade), GLOW_ROUND, 1);
    if (i < MIRAGE_N - 1)
      glow_add(f, mx + M(14), my - M(6), CM(170), 80, dimmed(0x5AE, fade), GLOW_ROUND, 1);
  }

  /* Pre-duel sighting: two distant motorcycle headlamps watching from across the salt flat. */
  if (g_rival.who == RIVAL_TWINS && g_rival.phase == PHASE_WAITS){
    int rfar = fx_near_hypot(g_rival.car.lie.x - c->lie.x, g_rival.car.lie.y - c->lie.y);
    if (rfar > M(240) && c->lie.sample->ground == GROUND_SALT){
      int ahead[3];
      int right[3];
      lie_axes(&c->lie, c->at.yaw, ahead, right);
      int wx = c->lie.x + BYDIR(M(280), ahead[0]) - BYDIR(M(48), right[0]);
      int wy = c->lie.y + BYDIR(M(280), ahead[1]) - BYDIR(M(48), right[1]);
      if (in_sight(f, wx, wy, M(300))){
        glow_add(f, wx, wy, CM(110), 115, 0xFFE, GLOW_ROUND, 1);
        glow_add(f, wx + BYDIR(M(10), right[0]), wy + BYDIR(M(10), right[1]), CM(110), 115, 0xDFC, GLOW_ROUND, 1);
      }
    }
  }
}
