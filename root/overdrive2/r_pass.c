/* THE PASS: 3:00 AM snow weather, dark night whiteouts, three Round 3 meetings
 * (stuck bus freed into City via meet(MET_BUS), chapel bell waking the valley,
 * whiteout stag leading to Mule 1), alpine avalanche, swaying cable-car gondolas,
 * and precomputed prop poses to keep per-frame CPU cost around 1-2 jiffies. */
#include "region.h"
#include "night.h"
#include "pace.h"
#include "traffic.h"
#include "figures.h"
#include "figure_format.h"

/* Cached edge indices resolved by name on region entry. */
static int e_foot;
static int e_hp1;
static int e_hp3;
static int e_hp6;
static int e_gal1;
static int e_top;
static int e_desc;
static int e_gate;
static int e_vlink;

/* Precomputed static prop placement so pass_draw() never calls road_lie() for
 * props that are kilometres away on other edges. */
struct StaticProp {
  int valid;
  int x;
  int y;
  int z;
  short ahead[3];
  short right[3];
  short up[3];
  short light;
  short fig;
  short pose;
  short kind;                        /* 0 plain, 1 st1 att, 2 st2 pump, 3 st2 att, 4 st3 att, 5 plough */
  unsigned lamps;
};

#define PROP_ST1_ATT 0
#define PROP_ST2_PUMP 1
#define PROP_ST2_ATT 2
#define PROP_ST3_PUMP 3
#define PROP_ST3_ATT 4
#define PROP_HP3_DRUM 5
#define PROP_HP6_PLOUGH 6
#define PROP_COUNT 7

static struct StaticProp props[PROP_COUNT];

/* Precomputed anchor lies for cable-car station, bus turnout, and chapel valley wave. */
static struct Lie cable_lie;
static int cable_ready;
static struct Lie bus_base_lie;
static int bus_base_ready;
static struct Lie chapel_lie;
static int chapel_ready;

/* Weather blend state (0..256) and snapshot of the region's base dark-snow hour. */
static struct Hour base_hour;
static struct Hour whiteout_hour;
static struct Hour summit_hour;
static int applied_near;
static int applied_far;
static unsigned applied_sky;
static int whiteout_mix;
static int summit_mix;
static int seen_whiteout1;
static int said_whiteout1;
static int said_after1;
static int said_hotel;
static int said_top;
static int summit_still;

/* One-shot alpine avalanche state. */
static int av_state;                 /* 0 armed, 1 chasing, 2 done */
static int av_edge;
static int av_along;
static int av_speed;
static int av_blind;
static int av_hurt_cd;

/* Meeting 1: Stuck Bus at HP 3 (Pass.2 204 m). */
#define BUS_STUCK 0
#define BUS_FREEING 1
#define BUS_DRIVING 2
#define BUS_GONE 3
static int bus_state;
static int bus_timer;
static int bus_rock;                 /* beats of rocking recoil when nudged */
static int bus_nudges;
static int bus_edge;
static int bus_along;
static int bus_across;
static int bus_speed;

/* Meeting 2: Chapel bell at HP 2 (Pass.1). */
static int chapel_rung;              /* 1 once chapel_bell is lit */
static int chapel_wave;              /* 1..220 expanding golden light wave down valley */

/* Meeting 3: Whiteout Stag on Pass.1 approaching hidden Mule 1 (along 820 m). */
#define STAG_STAND 0
#define STAG_GAZE 1
#define STAG_LEAD 2
#define STAG_BOLT 3
#define STAG_DONE 4
#define STAG_TRACKS 18
struct StagTrack {
  int valid;
  int x;
  int y;
  int z;
};
static int stag_state;
static int stag_timer;
static int stag_along;
static int stag_across;
static int stag_over;
static struct StagTrack stag_tracks[STAG_TRACKS];
static int stag_track_n;

/* Landmark coordinates (metres along their edges). */
#define ST1_ALONG 410
#define HP2_CHAPEL_ALONG 871
#define STAG_ALONG 975
#define HP3_BUS_ALONG 204
#define HP6_PLOUGH_ALONG 200
#define HOTEL_SAY_ALONG 845
#define ST2_ALONG 1654
#define CABLE_ALONG 1702
#define ST3_ALONG 1545
#define AV_TRIGGER_M 586
#define AV_REFUGE_M 426
#define GONDOLA_CABLE_Z CM(860)

/* Build dark-night whiteout and clear summit-above-clouds presets from base_hour. */
static void make_hours(void){
  /* Keep sky/haze RGB identical to base_hour (0x222C48) so make_sky() never
   * stalls during whiteout transitions; since 03e7d058 snow=16 preserves dark
   * night haze and activates flat-sky clearing whenever haze_far <= 30. */
  whiteout_hour = base_hour;
  whiteout_hour.haze_near = 4;
  whiteout_hour.haze_far = 28;
  whiteout_hour.snow = 16;

  summit_hour = base_hour;
  summit_hour.sky.r = 0x22;
  summit_hour.sky.g = 0x2B;
  summit_hour.sky.b = 0x48;
  summit_hour.haze = 0x16203C;
  summit_hour.haze_near = 140;
  summit_hour.haze_far = 900;
  summit_hour.sky_top = 0x05091B;
  summit_hour.sky_middle = 0x0E1632;
  summit_hour.sky_low = 0x243254;
  summit_hour.stars = 16;
  summit_hour.clouds = 2;
  summit_hour.snow = 0;
  summit_hour.moon_up = DEGREES(26);
}

/* Smooth 0..256 trapezoid weight for `along` inside [a, b] with `ramp` fade. */
static int band_weight(int along, int a, int b, int ramp){
  if (along <= a - ramp || along >= b + ramp) return 0;
  if (along < a) return fx_muldiv(along - (a - ramp), 256, ramp);
  if (along > b) return fx_muldiv((b + ramp) - along, 256, ramp);
  return 256;
}

/* Precompute one static prop's world transform once on region entry. */
static void bake_prop(int idx, int edge, int along, int across, int over,
                      int yaw_off, int fig, int pose, int kind, unsigned lamps){
  struct StaticProp* p = &props[idx];
  p->valid = 0;
  if (edge < 0) return;
  struct Spot s;
  struct Lie l;
  s.edge = edge;
  s.along = along;
  s.across = across;
  s.over = over;
  s.yaw = 0;
  road_lie(&l, &s);
  int a[3];
  int r[3];
  lie_axes(&l, yaw_off, a, r);
  p->valid = 1;
  p->x = l.x;
  p->y = l.y;
  p->z = l.z;
  for (int k = 0; k < 3; ++k){
    p->ahead[k] = (short)a[k];
    p->right[k] = (short)r[k];
    p->up[k] = (short)l.up[k];
  }
  p->light = (short)l.sample->light;
  p->fig = (short)fig;
  p->pose = (short)pose;
  p->kind = (short)kind;
  p->lamps = lamps;
}

/* Emit a FigureDraw from a precomputed StaticProp (zero road_lie calls). */
static struct FigureDraw* draw_baked(struct Frame* f, struct StaticProp* p, int pose, unsigned lamps){
  if (!p->valid || f->figures >= DRAWN_FIGURES) return NULL;
  int dx = fx_abs(p->x - me.car.lie.x);
  int dy = fx_abs(p->y - me.car.lie.y);
  if (dx > M(210) || dy > M(210)) return NULL;
  int far = dx + dy;
  if (!in_sight(f, p->x, p->y, far)) return NULL;
  struct FigureDraw* d = &f->figure[f->figures++];
  d->fig = p->fig;
  d->pose = d->pose2 = (short)pose;
  d->mix = 0;
  d->x = p->x;
  d->y = p->y;
  d->z = p->z;
  for (int k = 0; k < 3; ++k){
    d->ahead[k] = p->ahead[k];
    d->right[k] = p->right[k];
    d->up[k] = p->up[k];
  }
  d->scale = 256;
  light_of_hour(&d->light, p->light);
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 60;
  d->lamps = lamps;
  d->parts = 0;
  return d;
}

/* Place a dynamic figure (moving bus, swaying gondola, boarding passengers). */
static struct FigureDraw* place_dyn(struct Frame* f, int edge, int along, int across,
                                    int over, int yaw_off, int fig, int pose, unsigned lamps){
  if (edge < 0 || f->figures >= DRAWN_FIGURES) return NULL;
  struct Spot s;
  struct Lie l;
  s.edge = edge;
  s.along = along;
  s.across = across;
  s.over = over;
  s.yaw = 0;
  road_lie(&l, &s);
  int dx = fx_abs(l.x - me.car.lie.x);
  int dy = fx_abs(l.y - me.car.lie.y);
  if (dx > M(220) || dy > M(220) || !in_sight(f, l.x, l.y, dx + dy)) return NULL;
  int a[3];
  int r[3];
  lie_axes(&l, yaw_off, a, r);
  struct FigureDraw* d = &f->figure[f->figures++];
  d->fig = (short)fig;
  d->pose = d->pose2 = (short)pose;
  d->mix = 0;
  d->x = l.x;
  d->y = l.y;
  d->z = l.z;
  for (int k = 0; k < 3; ++k){
    d->ahead[k] = (short)a[k];
    d->right[k] = (short)r[k];
    d->up[k] = (short)l.up[k];
  }
  d->scale = 256;
  light_of_hour(&d->light, l.sample->light);
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 60;
  d->lamps = lamps;
  d->parts = 0;
  return d;
}

/* ---- Meeting 1: The Stuck Bus at HP 3 (Pass.2 204 m) ------------------- */

static void bus_beat(void){
  struct Car* c = &me.car;
  if (bus_rock > 0) bus_rock -= 1;

  if (bus_state == BUS_STUCK){
    if (e_hp3 < 0 || c->at.edge != e_hp3) return;
    int da = fx_abs(c->at.along - M(HP3_BUS_ALONG));
    /* Snow spray flying behind the bus's spinning rear wheels so it clearly wants help. */
    if (da < M(150) && (g_beats % 4) == 0 && bus_base_ready){
      unsigned k = fx_rand(&g_seed);
      int sx = bus_base_lie.x - BYDIR(CM(240), bus_base_lie.ahead[0]) + BYDIR(CM(30), bus_base_lie.right[0]);
      int sy = bus_base_lie.y - BYDIR(CM(240), bus_base_lie.ahead[1]) + BYDIR(CM(30), bus_base_lie.right[1]);
      spark_new(sx, sy, bus_base_lie.z + CM(35),
                -BYDIR(SPEED(10), bus_base_lie.ahead[0]) + (int)(k & 0x7FF) - 0x400,
                -BYDIR(SPEED(10), bus_base_lie.ahead[1]) + (int)(k >> 10 & 0x7FF) - 0x400,
                750, 22, 65, 0xB9A, SPARK_SMOKE);
    }
    /* Embers from the oil-drum fire beside the passengers. */
    if (da < M(130) && (g_beats % 5) == 0 && props[PROP_HP3_DRUM].valid){
      unsigned k = fx_rand(&g_seed);
      spark_new(props[PROP_HP3_DRUM].x, props[PROP_HP3_DRUM].y, props[PROP_HP3_DRUM].z + CM(110),
                (int)(k & 0x3FF) - 0x200, (int)(k >> 10 & 0x3FF) - 0x200, 850,
                24, 7, 0x39F, SPARK_LIGHT);
    }
    /* Shunt or firm bump against the right snowbank / bus frees it! */
    if (da < M(14) && c->at.across > M(2) && bus_rock < 12){
      int shunted = c->shunt != 0;
      int firm_push = c->at.across > CM(380) && c->v > SPEED(11);
      if (shunted || firm_push){
        bus_nudges += shunted ? 2 : 1;
        bus_rock = 48;
        me.shake = 7;
        audio_effect(SFX_BUS_COLD, 235);
        if (bus_nudges >= 2){
          bus_state = BUS_FREEING;
          bus_timer = 0;
          /* Burst snow off the bus as it shakes loose! */
          if (bus_base_ready){
            for (int i = 0; i < 12; ++i){
              unsigned k = fx_rand(&g_seed);
              spark_new(bus_base_lie.x + ((int)(k & 0x3FFFF) - 0x20000),
                        bus_base_lie.y + ((int)(k >> 8 & 0x3FFFF) - 0x20000),
                        bus_base_lie.z + CM(160),
                        (int)(k & 0xFFF) - 0x800, (int)(k >> 10 & 0xFFF) - 0x800,
                        1000, 26, 75, 0xB9A, SPARK_SMOKE);
            }
          }
        }
      }
    }
    return;
  }

  if (bus_state == BUS_FREEING){
    bus_timer += 1;
    /* Pull smoothly out of the snowbank onto the right lane. */
    if (bus_timer < 72){
      bus_across = fx_toward(bus_across, M(2) + CM(60), SPEED(5));
    }
    if (bus_timer == 72) audio_effect(SFX_BUS_HORN, 240);
    if (bus_timer == 124) audio_effect(SFX_BUS_DOOR, 235);
    if (bus_timer == 146){
      meet(MET_BUS);
      bus_state = BUS_DRIVING;
      bus_timer = 0;
      bus_speed = SPEED(6);
    }
    return;
  }

  if (bus_state == BUS_DRIVING){
    bus_timer += 1;
    bus_speed = fx_min(bus_speed + 240, SPEED(26));
    bus_along -= bus_speed;          /* drives off down the hill toward the City! */
    if (bus_edge == e_hp3 && bus_along < 0 && e_hp1 >= 0){
      bus_edge = e_hp1;
      bus_along = edge_length(e_hp1) - M(2);
    }
    if (bus_timer == 110) audio_effect(SFX_BUS_HORN, 200);
    if (bus_timer > 360 || bus_along < M(40)){
      bus_state = BUS_GONE;
    }
  }
}

static void bus_draw(struct Frame* f){
  if (bus_state == BUS_GONE || e_hp3 < 0) return;
  if (me.car.at.edge != e_hp3 && me.car.at.edge != e_hp1) return;

  int blink = (g_beats >> 4 & 1) == 0;
  unsigned haz = blink ? (BUS_LAMP_BLINK_FL | BUS_LAMP_BLINK_FR | BUS_LAMP_BLINK_RL | BUS_LAMP_BLINK_RR) : 0;

  if (bus_state == BUS_STUCK){
    int rock_off = bus_rock > 0 ? BYDIR(CM(55), fx_sin((bus_rock * 1800) & ANGLE_MASK))
                                : BYDIR(CM(18), fx_sin((g_beats * 420) & ANGLE_MASK));
    struct FigureDraw* b = place_dyn(f, e_hp3, M(HP3_BUS_ALONG) + M(3) + rock_off,
                                     bus_across, 0, DEGREES(18), FIG_BUS, BUS_STAND,
                                     BUS_LAMP_CABIN | BUS_LAMP_HEAD_L | BUS_LAMP_HEAD_R |
                                     BUS_LAMP_TAIL_L | BUS_LAMP_TAIL_R | haz);
    if (b) b->parts = FIG_PARTS_EXPLICIT | BUS_PART_WHEEL_SPIN;
    /* Passengers huddled around the oil-drum fire, looking up / waving as we approach. */
    int close = fx_abs(me.car.at.along - M(HP3_BUS_ALONG)) < M(80);
    int p_pose = close ? figure_pose(FIG_PEOPLE, PEOPLE_LOOK)
                       : figure_wave(FIG_PEOPLE, PEOPLE_WARM, g_beats >> 4);
    place_dyn(f, e_hp3, M(HP3_BUS_ALONG) - M(6), M(7) + CM(40), 0, -ANGLE_QUARTER,
              FIG_PEOPLE, p_pose, PEOPLE_LAMP_FIRE);
  } else if (bus_state == BUS_FREEING){
    int yaw = bus_timer < 10 ? DEGREES(18)
            : bus_timer < 72 ? DEGREES(18 + (bus_timer - 10) * 162 / 62)
            : ANGLE_HALF;
    struct FigureDraw* b = place_dyn(f, e_hp3, bus_along, bus_across, 0, yaw, FIG_BUS, BUS_STAND,
                                     BUS_LAMP_CABIN | BUS_LAMP_HEAD_L | BUS_LAMP_HEAD_R |
                                     BUS_LAMP_TAIL_L | BUS_LAMP_TAIL_R | (bus_timer < 72 ? haz : 0));
    if (b) b->parts = FIG_PARTS_EXPLICIT | (bus_timer < 72 ? BUS_PART_WHEEL_SPIN : BUS_PART_WHEEL_STILL);
    /* Passengers cheer as the bus shakes free, then board before the doors hiss shut. */
    if (bus_timer < 114){
      int step = bus_timer > 72 ? (bus_timer - 72) * CM(8) : 0;
      int p_pose = figure_wave(FIG_PEOPLE, PEOPLE_CHEER, g_beats >> 3);
      place_dyn(f, e_hp3, M(HP3_BUS_ALONG) - M(6) + step, M(7) + CM(40) - step, 0, -ANGLE_QUARTER,
                FIG_PEOPLE, p_pose, PEOPLE_LAMP_FIRE);
    }
  } else if (bus_state == BUS_DRIVING){
    struct FigureDraw* b = place_dyn(f, bus_edge, bus_along, bus_across, 0, ANGLE_HALF,
                                     FIG_BUS, BUS_STAND,
                                     BUS_LAMP_CABIN | BUS_LAMP_HEAD_L | BUS_LAMP_HEAD_R |
                                     BUS_LAMP_TAIL_L | BUS_LAMP_TAIL_R);
    if (b) b->parts = FIG_PARTS_EXPLICIT | BUS_PART_WHEEL_SPIN;
  }
}

/* ---- Meeting 2: The Chapel at HP 2 (Pass.1) ---------------------------- */

static void chapel_beat(void){
  if (!chapel_rung && thing_open("chapel_bell")){
    chapel_rung = 1;
    chapel_wave = 1;
    audio_effect(SFX_CHAPEL, 240);
  }
  if (chapel_wave > 0 && chapel_wave < 220) chapel_wave += 1;
}

static void chapel_draw(struct Frame* f){
  if (chapel_wave <= 0 || chapel_wave >= 220 || !chapel_ready) return;
  /* Warm golden light wave rippling outward down into the valley & city_below. */
  int rad = chapel_wave * M(2);
  int fade = 16 - chapel_wave * 15 / 220;
  int col = dimmed(0x4BF, fade);
  for (int i = 0; i < 6; ++i){
    int ang = (i * ANGLE_TURN / 6 + chapel_wave * 40) & ANGLE_MASK;
    int gx = chapel_lie.x + BYDIR(rad, fx_cos(ang));
    int gy = chapel_lie.y - M(40) + BYDIR(rad, fx_sin(ang));
    int gz = fx_max(M(18), chapel_lie.z - chapel_wave * CM(18));
    glow_add(f, gx, gy, gz, 240, col, GLOW_ROUND, 1);
  }
}

/* ---- Meeting 3: The Whiteout Stag (Pass.1 820 m -> Mule 1) ------------- */

static void stag_record_track(void){
  if (stag_track_n >= STAG_TRACKS || e_hp1 < 0) return;
  struct Spot s;
  struct Lie l;
  s.edge = e_hp1;
  s.along = stag_along;
  s.across = stag_across;
  s.over = CM(12);
  s.yaw = 0;
  road_lie(&l, &s);
  stag_tracks[stag_track_n].valid = 1;
  stag_tracks[stag_track_n].x = l.x;
  stag_tracks[stag_track_n].y = l.y;
  stag_tracks[stag_track_n].z = l.z;
  stag_track_n += 1;
}

static void stag_beat(void){
  if (e_hp1 < 0 || stag_state == STAG_DONE) return;
  struct Car* c = &me.car;

  if (stag_state == STAG_STAND){
    if (c->at.edge != e_hp1) return;
    int dist = stag_along - c->at.along;
    if (dist > 0 && dist < M(22)){
      if (c->v < SPEED(28)){
        /* Player lifted off / slowed: stag snorts and looks at us for a moment. */
        stag_state = STAG_GAZE;
        stag_timer = 0;
        audio_effect(SFX_STAG, 230);
      } else if (dist < M(16)){
        /* Fast approach: leaps cleanly off the road into the snowbank (never punishes). */
        stag_state = STAG_BOLT;
        stag_timer = 0;
        audio_effect(SFX_STAG, 225);
        audio_effect(SFX_HOOVES, 210);
      }
    }
    return;
  }

  if (stag_state == STAG_GAZE){
    stag_timer += 1;
    if (stag_timer == 52){
      stag_state = STAG_LEAD;
      stag_timer = 0;
      audio_effect(SFX_HOOVES, 235);
      thing_tell("pass_stag", 1);    /* light the subtle guide lantern at Mule 1 */
    }
    return;
  }

  if (stag_state == STAG_LEAD){
    stag_timer += 1;
    /* Bound gracefully ahead and left straight into hidden Mule 1 (along 1044 m, -7.5 m). */
    stag_along += SPEED(18);
    stag_across = fx_toward(stag_across, -(M(7) + CM(40)), SPEED(4));
    int hop = stag_timer % 24;
    stag_over = (hop * (24 - hop) * CM(28)) / 144;
    if ((stag_timer % 12) == 0) stag_record_track();
    if ((stag_timer % 48) == 0 && stag_timer < 180) audio_effect(SFX_HOOVES, 190);
    if (stag_along >= edge_length(e_hp1) - M(8) || stag_timer > 220){
      stag_state = STAG_DONE;
    }
    return;
  }

  if (stag_state == STAG_BOLT){
    stag_timer += 1;
    stag_along += CM(12);
    stag_across -= CM(18);
    stag_over = stag_timer < 44 ? (stag_timer * (44 - stag_timer) * CM(220)) / 484 : 0;
    if (stag_timer >= 48) stag_state = STAG_DONE;
  }
}

static void stag_draw(struct Frame* f){
  if (e_hp1 < 0 || (me.car.at.edge != e_hp1 && me.car.at.edge != e_hp3)) return;

  /* Luminous tracks left by the stag leading straight into hidden Mule 1! */
  for (int i = 0; i < stag_track_n; ++i){
    if (!stag_tracks[i].valid) continue;
    glow_add(f, stag_tracks[i].x, stag_tracks[i].y, stag_tracks[i].z, 46, 0xAFD, GLOW_ROUND, 0);
    if (i > 0 && stag_tracks[i - 1].valid){
      int a[3];
      int b[3];
      a[0] = stag_tracks[i - 1].x; a[1] = stag_tracks[i - 1].y; a[2] = stag_tracks[i - 1].z;
      b[0] = stag_tracks[i].x; b[1] = stag_tracks[i].y; b[2] = stag_tracks[i].z;
      stroke_add(f, a, b, 16, 0x8DE);
    }
  }

  if (stag_state == STAG_DONE) return;
  int yaw = stag_state == STAG_STAND ? -ANGLE_QUARTER
          : stag_state == STAG_GAZE ? ANGLE_HALF
          : stag_state == STAG_BOLT ? -ANGLE_QUARTER
          : 0;
  int pose = stag_state == STAG_STAND ? figure_pose(FIG_STAG, STAG_STAND)
           : stag_state == STAG_GAZE ? figure_pose(FIG_STAG, STAG_LOOK)
           : figure_wave(FIG_STAG, STAG_BOUND, stag_timer >> 2);
  struct FigureDraw* d = place_dyn(f, e_hp1, stag_along, stag_across, stag_over,
                                   yaw, FIG_STAG, pose, 0);
  /* Caught in our headlamps in the whiteout: boost local illumination & reflective eye-shine. */
  if (d){
    int dist = stag_along - me.car.at.along;
    if (dist > -M(6) && dist < M(38)){
      d->light.r = 245;
      d->light.g = 238;
      d->light.b = 225;
      d->scale = 300;
    }
    if (stag_state == STAG_STAND || stag_state == STAG_GAZE){
      int ex = d->x + BYDIR(CM(58), d->ahead[0]);
      int ey = d->y + BYDIR(CM(58), d->ahead[1]);
      int ez = d->z + CM(168);
      glow_add(f, ex + BYDIR(CM(11), d->right[0]), ey + BYDIR(CM(11), d->right[1]),
               ez, 24, 0x8EF, GLOW_ROUND, 1);
      glow_add(f, ex - BYDIR(CM(11), d->right[0]), ey - BYDIR(CM(11), d->right[1]),
               ez, 24, 0x8EF, GLOW_ROUND, 1);
    }
  }
}

/* ---- Avalanche & Swaying Cable Car Gondolas ---------------------------- */

static void avalanche_beat(void){
  struct Car* c = &me.car;
  if (av_blind) av_blind -= 1;
  if (av_hurt_cd) av_hurt_cd -= 1;
  if (av_state == 2) return;

  if (av_state == 0){
    if (!rival_duel() && e_gal1 >= 0 && c->at.edge == e_gal1 &&
        c->at.along > M(AV_TRIGGER_M) && fx_cos(c->course) >= 0){
      av_state = 1;
      av_edge = e_gal1;
      av_along = fx_max(c->at.along - M(88), M(480));
      av_speed = SPEED(52);
      me.shake = 18;
      audio_effect(SFX_AVALANCHE_CRACK, 255);
      radio_tell("pass_avalanche");
    }
    return;
  }

  av_speed = fx_min(av_speed + 4, SPEED(59));
  av_along += av_speed;
  if (av_edge == e_gal1 && av_along >= edge_length(e_gal1)){
    av_along -= edge_length(e_gal1);
    av_edge = e_top;
  }

  if (av_edge == e_top && av_along >= M(AV_REFUGE_M)){
    av_state = 2;
    audio_hum(HUM_AVALANCHE, 0);
    audio_effect(SFX_HIT, 210);
    radio_still(180);
    me.shake = 12;
    return;
  }

  struct Spot av_spot;
  av_spot.edge = av_edge;
  av_spot.along = av_along;
  av_spot.across = 0;
  av_spot.over = 0;
  av_spot.yaw = 0;
  int aside;
  int gap = road_gap(&av_spot, &c->at, &aside);

  int near = 0;
  if (gap != ROAD_FAR){
    int dist_m = fx_abs(gap) >> 16;
    if (dist_m < 240) near = 255 - dist_m * 255 / 240;
    if (gap < M(12) && gap > -M(35)){
      av_blind = fx_max(av_blind, 60);
      me.shake = fx_max(me.shake, 10);
      if (!av_hurt_cd && gap < M(6)){
        me_hurt();
        av_hurt_cd = 90;
      }
    }
  } else {
    av_state = 2;
    near = 0;
  }
  audio_hum(HUM_AVALANCHE, near);

  if (g_beats % 2 == 0){
    struct Lie l;
    road_lie(&l, &av_spot);
    for (int k = -1; k <= 1; k += 2){
      unsigned r = fx_rand(&g_seed);
      int off = k * (M(3) + (int)(r & 0x3FFFF));
      spark_new(l.x + BYDIR(off, l.right[0]),
                l.y + BYDIR(off, l.right[1]),
                l.z + CM(180) + (int)(r >> 10 & 0x3FFFF),
                BYDIR(av_speed, l.ahead[0]) / 2,
                BYDIR(av_speed, l.ahead[1]) / 2,
                1400 + (int)(r >> 18 & 0x7FF),
                28, 120 + (int)(r >> 6 & 63), 0xB9A, SPARK_SMOKE);
    }
  }
}

static void avalanche_draw(struct Frame* f){
  if (av_state != 1 || av_edge < 0) return;
  struct Spot s;
  struct Lie l;
  s.edge = av_edge;
  s.along = av_along;
  s.across = 0;
  s.over = 0;
  s.yaw = 0;
  road_lie(&l, &s);

  for (int i = 0; i < 16; ++i){
    int col = (i & 3) * 2 - 3;
    int row = i >> 2;
    int wobble = fx_sin((g_beats * 420 + i * 4100) & ANGLE_MASK);
    int lat = col * M(3) + BYDIR(CM(140), wobble);
    int up = CM(160) + row * CM(270) + BYDIR(CM(90), wobble);
    int back = -(row * CM(150));
    int x = l.x + BYDIR(lat, l.right[0]) + BYDIR(back, l.ahead[0]);
    int y = l.y + BYDIR(lat, l.right[1]) + BYDIR(back, l.ahead[1]);
    int z = l.z + up;
    int colour = row > 1 ? 0xEEF : 0xBCD;
    glow_add(f, x, y, z, 520 + row * 90, colour, GLOW_SMOKE, 0);
  }
  for (int k = 0; k < 4; ++k){
    int p0[3];
    int p1[3];
    int h = CM(200) + k * CM(240);
    p0[0] = l.x - BYDIR(M(10), l.right[0]);
    p0[1] = l.y - BYDIR(M(10), l.right[1]);
    p0[2] = l.z + h;
    p1[0] = l.x + BYDIR(M(10), l.right[0]);
    p1[1] = l.y + BYDIR(M(10), l.right[1]);
    p1[2] = l.z + h + CM(80);
    stroke_add(f, p0, p1, 95, 0xCDE | STROKE_COVERS);
  }
}

static void gondola_state(int idx, int* across, int* over){
  int ang = (g_beats * 240 + idx * ANGLE_HALF) & ANGLE_MASK;
  int s = fx_sin(ang);
  *across = BYDIR(M(9), s);
  int edge_lift = BYDIR(CM(200), fx_abs(s));
  *over = CM(110) + edge_lift;
}

static void gondolas_beat(void){
  struct Car* c = &me.car;
  if (e_top < 0 || c->at.edge != e_top) return;
  int dz = fx_abs(c->at.along - M(CABLE_ALONG));
  if (dz > M(2) + CAR_LONG) return;
  for (int i = 0; i < 2; ++i){
    int gx, gz;
    gondola_state(i, &gx, &gz);
    if (fx_abs(c->at.across - gx) < CM(175) && c->at.over + CM(150) > gz && gz < CM(210)){
      if (!me.hurt){
        audio_effect(SFX_HIT, 230);
        me.shake = 10;
        me_hurt();
      }
    }
  }
}

static void gondolas_draw(struct Frame* f){
  if (!cable_ready || me.car.at.edge != e_top) return;
  int dx = fx_abs(cable_lie.x - me.car.lie.x);
  int dy = fx_abs(cable_lie.y - me.car.lie.y);
  if (dx > M(240) || dy > M(240) || !in_sight(f, cable_lie.x, cable_lie.y, dx + dy)) return;

  int a[3];
  int b[3];
  int span = M(18);
  a[0] = cable_lie.x - BYDIR(span, cable_lie.right[0]);
  a[1] = cable_lie.y - BYDIR(span, cable_lie.right[1]);
  a[2] = cable_lie.z + GONDOLA_CABLE_Z;
  b[0] = cable_lie.x + BYDIR(span, cable_lie.right[0]);
  b[1] = cable_lie.y + BYDIR(span, cable_lie.right[1]);
  b[2] = cable_lie.z + GONDOLA_CABLE_Z;
  stroke_add(f, a, b, 14, 0x334 | STROKE_COVERS);

  for (int i = 0; i < 2; ++i){
    int gx, gz;
    gondola_state(i, &gx, &gz);
    int cx = cable_lie.x + BYDIR(gx, cable_lie.right[0]);
    int cy = cable_lie.y + BYDIR(gx, cable_lie.right[1]);
    int cz = cable_lie.z + gz;
    int top[3];
    int bot[3];
    top[0] = cx; top[1] = cy; top[2] = cable_lie.z + GONDOLA_CABLE_Z;
    bot[0] = cx; bot[1] = cy; bot[2] = cz + CM(220);
    stroke_add(f, top, bot, 10, 0x445 | STROKE_COVERS);
    place_dyn(f, e_top, M(CABLE_ALONG) + (i ? CM(90) : -CM(90)), gx, gz,
              ANGLE_QUARTER, FIG_GONDOLA, GONDOLA_STAND, GONDOLA_LAMP_CABIN);
  }
}

/* Draw precomputed static props (stations, HP 3 oil drum, HP 6 snow plough + beacon). */
static void static_props_draw(struct Frame* f){
  int wave = figure_pose(FIG_ATTENDANT, (g_beats >> 4 & 1) ? ATTENDANT_WAVE : ATTENDANT_RAISE);
  int stand = figure_pose(FIG_ATTENDANT, ATTENDANT_STAND);
  int st2_lit = g_style[1] > 4;

  for (int i = 0; i < PROP_COUNT; ++i){
    struct StaticProp* p = &props[i];
    if (!p->valid) continue;
    if (i == PROP_HP3_DRUM && bus_state != BUS_GONE) continue;
    int pose = p->pose;
    unsigned lamps = p->lamps;
    if (p->kind == 1){
      int close = me.car.at.edge == e_foot && fx_abs(me.car.at.along - M(ST1_ALONG)) < M(70);
      pose = close ? wave : stand;
    } else if (p->kind == 2){
      lamps = st2_lit ? PETROL_PUMP_LAMP_GLOBE : 0;
    } else if (p->kind == 3){
      int close = me.car.at.edge == e_top && fx_abs(me.car.at.along - M(ST2_ALONG)) < M(70);
      pose = (close && st2_lit) ? wave : stand;
      lamps = st2_lit ? 0xFFFFFFFF : 0;
    } else if (p->kind == 4){
      int close = me.car.at.edge == e_desc && fx_abs(me.car.at.along - M(ST3_ALONG)) < M(70);
      pose = close ? wave : stand;
    }
    struct FigureDraw* d = draw_baked(f, p, pose, lamps);
    if (d && p->kind == 5){
      /* HP 6 snow plough turning yellow roof beacon. */
      int ang = (g_beats * 920) & ANGLE_MASK;
      int rx = d->x + BYDIR(CM(30), d->ahead[0]);
      int ry = d->y + BYDIR(CM(30), d->ahead[1]);
      int rz = d->z + CM(345);
      int p0[3];
      int p1[3];
      p0[0] = rx; p0[1] = ry; p0[2] = rz;
      p1[0] = rx + BYDIR(M(4), fx_cos(ang));
      p1[1] = ry + BYDIR(M(4), fx_sin(ang));
      p1[2] = rz - CM(25);
      glow_add(f, rx, ry, rz, 110, 0x3BF, GLOW_ROUND, 1);
      stroke_add(f, p0, p1, 46, 0x2AF);
    }
  }
}

/* Initialise Pass edge handles, precomputed static props, weather, and meeting states. */
void pass_open(void){
  e_foot = region_edge("Pass.0");
  e_hp1 = region_edge("Pass.1");
  e_hp3 = region_edge("Pass.2");
  e_hp6 = region_edge("Pass.4");
  e_gal1 = region_edge("Pass.8");
  e_top = region_edge("Pass.9");
  e_desc = region_edge("Pass.10");
  e_gate = region_edge("Pass.11");
  e_vlink = region_edge("Valley_Link");

  /* Bake static prop transforms once so pass_draw() spends ~0 jiffies on distant edges. */
  bake_prop(PROP_ST1_ATT, e_foot, M(ST1_ALONG) + M(2), M(7) + CM(40), 0, -ANGLE_QUARTER,
            FIG_ATTENDANT, ATTENDANT_STAND, 1, 0xFFFFFFFF);
  bake_prop(PROP_ST2_PUMP, e_top, M(ST2_ALONG) - M(3), M(6) + CM(80), 0, 0,
            FIG_PETROL_PUMP, PETROL_PUMP_STAND, 2, PETROL_PUMP_LAMP_GLOBE);
  bake_prop(PROP_ST2_ATT, e_top, M(ST2_ALONG) + M(2), M(7) + CM(40), 0, -ANGLE_QUARTER,
            FIG_ATTENDANT, ATTENDANT_STAND, 3, 0xFFFFFFFF);
  bake_prop(PROP_ST3_PUMP, e_desc, M(ST3_ALONG) - M(3), M(6) + CM(80), 0, 0,
            FIG_PETROL_PUMP, PETROL_PUMP_STAND, 0, PETROL_PUMP_LAMP_GLOBE);
  bake_prop(PROP_ST3_ATT, e_desc, M(ST3_ALONG) + M(2), M(7) + CM(40), 0, -ANGLE_QUARTER,
            FIG_ATTENDANT, ATTENDANT_STAND, 4, 0xFFFFFFFF);
  bake_prop(PROP_HP3_DRUM, e_hp3, M(HP3_BUS_ALONG) - M(6), M(7) + CM(60), 0, 0,
            FIG_OIL_DRUM, OIL_DRUM_STAND, 0, OIL_DRUM_LAMP_FIRE);
  bake_prop(PROP_HP6_PLOUGH, e_hp6, M(HP6_PLOUGH_ALONG) + M(2), -(M(8) + CM(40)), 0, DEGREES(-14),
            FIG_HAUL, HAUL_STAND, 5,
            HAUL_LAMP_HEAD_L | HAUL_LAMP_HEAD_R | HAUL_LAMP_BEACON_L | HAUL_LAMP_BEACON_R);

  cable_ready = 0;
  if (e_top >= 0){
    struct Spot s = {e_top, M(CABLE_ALONG), 0, 0, 0};
    road_lie(&cable_lie, &s);
    cable_ready = 1;
  }
  bus_base_ready = 0;
  if (e_hp3 >= 0){
    struct Spot s = {e_hp3, M(HP3_BUS_ALONG) + M(3), M(5) + CM(60), 0, 0};
    road_lie(&bus_base_lie, &s);
    bus_base_ready = 1;
  }
  chapel_ready = 0;
  if (e_hp1 >= 0){
    struct Spot s = {e_hp1, M(HP2_CHAPEL_ALONG), -M(10), 0, 0};
    road_lie(&chapel_lie, &s);
    chapel_ready = 1;
  }

  base_hour = g_hour;
  make_hours();
  applied_near = g_hour.haze_near;
  applied_far = g_hour.haze_far;
  applied_sky = g_hour.sky_top;
  whiteout_mix = 0;
  summit_mix = 0;
  seen_whiteout1 = 0;
  said_whiteout1 = 0;
  said_after1 = 0;
  said_hotel = 0;
  said_top = 0;
  summit_still = 0;

  av_state = 0;
  av_edge = -1;
  av_along = 0;
  av_speed = 0;
  av_blind = 0;
  av_hurt_cd = 0;
  audio_hum(HUM_AVALANCHE, 0);

  /* Initialise the three Pass meetings from saved state. */
  bus_state = met(MET_BUS) ? BUS_GONE : BUS_STUCK;
  bus_timer = 0;
  bus_rock = 0;
  bus_nudges = 0;
  bus_edge = e_hp3;
  bus_along = M(HP3_BUS_ALONG) + M(3);
  bus_across = M(5) + CM(60);
  bus_speed = 0;

  chapel_rung = thing_open("chapel_bell") ? 1 : 0;
  chapel_wave = 0;

  stag_state = thing_open("pass_stag") ? STAG_DONE : STAG_STAND;
  stag_timer = 0;
  stag_along = M(STAG_ALONG);
  stag_across = -CM(175);
  stag_over = 0;
  stag_track_n = 0;
  for (int i = 0; i < STAG_TRACKS; ++i) stag_tracks[i].valid = 0;

  pace_open();

  /* Pre-map Pass figure assets at region entry so ext2 reads never hitch mid-drive. */
  figure_file(FIG_BUS);
  figure_file(FIG_OIL_DRUM);
  figure_file(FIG_ATTENDANT);
  figure_file(FIG_PETROL_PUMP);
  figure_file(FIG_HAUL);
  figure_file(FIG_GONDOLA);
  figure_file(FIG_CRATE);
  figure_file(FIG_STAG);
  figure_file(FIG_PEOPLE);

  if (st.rivals & (1 << RIVAL_VEIT)) thing_tell("snow_gate", 1);
}

/* Per-beat Pass update: snow gate, 3 AM dark whiteouts, Lou, meetings, avalanche, gondolas. */
void pass_beat(void){
  struct Car* c = &me.car;

  if ((st.rivals & (1 << RIVAL_VEIT)) && !thing_open("snow_gate")){
    thing_tell("snow_gate", 1);
  }

  if (g_hour.haze_near != applied_near || g_hour.haze_far != applied_far ||
      g_hour.sky_top != applied_sky){
    base_hour = g_hour;
    make_hours();
  }

  int target_w = 0;
  int veit_stage3 = rival_duel() && g_rival.who == RIVAL_VEIT && rival_stage() >= 2;
  int veit_snow = (rival_duel() && g_rival.who == RIVAL_VEIT) ? g_rival.memory[7] : 0;

  if (veit_stage3){
    target_w = 236;
  } else if (e_hp1 >= 0 && c->at.edge == e_hp1){
    target_w = band_weight(c->at.along, M(90), M(985), M(80));
    /* Clear whiteout by half around HP 2 Chapel (60 m before .. 40 m behind)
     * so its bell tower and the valley lighting up below can be seen clearly. */
    int chapel_gap = band_weight(c->at.along, M(HP2_CHAPEL_ALONG - 60), M(HP2_CHAPEL_ALONG + 40), M(24));
    target_w -= target_w * chapel_gap / 512;
    if (target_w >= 160) seen_whiteout1 = 1;
  } else if (e_desc >= 0 && c->at.edge == e_desc){
    target_w = band_weight(c->at.along, M(60), M(1100), M(90));
  } else if (e_vlink >= 0 && c->at.edge == e_vlink){
    target_w = band_weight(c->at.along, M(80), M(940), M(80));
  } else if (e_gate >= 0 && c->at.edge == e_gate){
    target_w = band_weight(c->at.along, M(40), M(460), M(70));
  }

  /* By day the sun shines up here; only he brings his weather along. */
  if (st.stage >= 9 && !veit_stage3) target_w = 0;

  int plume = 0;
  if (veit_snow > 0) plume = fx_min(veit_snow * 18, 256);
  if (av_blind > 0) plume = fx_max(plume, 256);
  if (plume > target_w) target_w = plume;

  int target_s = 0;
  if (st.stage < 9 && !veit_stage3 && plume == 0 && e_top >= 0 && c->at.edge == e_top){
    target_s = band_weight(c->at.along, M(3140), M(3620), M(120));
  }

  /* Nobody else drives where nobody can see: whoever is on the road goes when he is out of sight, and no new
   * one comes. A duel sends them away by itself. */
  if (!rival_duel()) traffic_quiet(target_w > 100 ? 0 : OTHERS);

  int rate = plume > whiteout_mix ? 24 : 5;
  int next_w = fx_toward(whiteout_mix, target_w, rate);
  int next_s = fx_toward(summit_mix, target_s, 4);
  int changed = (next_w != whiteout_mix || next_s != summit_mix);
  whiteout_mix = next_w;
  summit_mix = next_s;

  /* A stationary summit mix must not trigger a rebuild of the haze
   * tables on every beat of a whiteout transition, or vice versa. */
  int settled = whiteout_mix == target_w && summit_mix == target_s;
  if (changed && ((g_beats & 7) == 0 || settled || plume >= 180)){
    if (whiteout_mix > 0){
      g_hour = base_hour;
      g_hour.haze_near = base_hour.haze_near + (whiteout_hour.haze_near - base_hour.haze_near) * whiteout_mix / 256;
      g_hour.haze_far = base_hour.haze_far + (whiteout_hour.haze_far - base_hour.haze_far) * whiteout_mix / 256;
      g_hour.snow = (short)(base_hour.snow + (whiteout_hour.snow - base_hour.snow) * whiteout_mix / 256);
      if (plume >= 180) g_hour.haze_far = fx_min(g_hour.haze_far, 18);
    } else if (summit_mix > 0){
      int sk = summit_mix >= 192 ? 256 : summit_mix >= 64 ? 128 : 0;
      if (sk > 0) hour_between(&g_hour, &base_hour, &summit_hour, sk);
      else g_hour = base_hour;
    } else {
      g_hour = base_hour;
    }
    applied_near = g_hour.haze_near;
    applied_far = g_hour.haze_far;
    applied_sky = g_hour.sky_top;
  }

  if (!said_whiteout1 && seen_whiteout1 && !veit_stage3){
    said_whiteout1 = 1;
    radio_tell("pass_whiteout");
  }
  if (seen_whiteout1 && !said_after1 && whiteout_mix < 40 && !veit_stage3 &&
      ((e_hp1 >= 0 && c->at.edge == e_hp1 && c->at.along > M(930)) ||
       (e_hp3 >= 0 && c->at.edge == e_hp3))){
    said_after1 = 1;
    radio_tell("pass_after");
  }
  if (!said_hotel && e_top >= 0 && c->at.edge == e_top &&
      c->at.along > M(HOTEL_SAY_ALONG) && c->at.along < M(HOTEL_SAY_ALONG + 90)){
    said_hotel = 1;
    radio_tell("pass_hotel");
  }
  if (!said_top && summit_mix >= 140 && !rival_duel()){
    said_top = 1;
    radio_tell("pass_top");
  }
  if (summit_mix >= 140 && !rival_duel() && st.stage < 9){
    if (summit_still < 60 * 30){
      summit_still += 1;
      radio_still(90);
    }
  } else if (summit_mix < 90){
    summit_still = 0;
  }
  if (g_beats % 16 == 0 && night_hour() == HOUR_DAY){
    int open = c->lie.sample->room != ROOM_TUNNEL && c->lie.sample->room != ROOM_HALL ? 1 : 0;
    audio_hum(HUM_WIND_DAY, open * 120);
    audio_hum(HUM_BIRDS, open * (c->lie.z < M(160) ? 105 : 35));
  }

  /* Keep Pass traffic slow with snow chains and strictly on its own side of the
   * narrow mountain road (never changing lanes into our path on bends). */
  if ((g_beats & 3) == 0){
    for (int i = 0; i < 3; ++i){
      struct Other* o = &others[i];
      if (!o->there) continue;
      if (o->car.top > SPEED(19)) o->car.top = SPEED(19);
      if (o->car.v > SPEED(20)) o->car.v = fx_toward(o->car.v, SPEED(19), PULL(4));
      if (o->car.lie.sample && o->car.lie.sample->lanes == 2){
        int own = fx_cos(o->car.course) < 0 ? 0 : 1;
        o->lane = o->goal = own;
        o->blink = 0;
      }
    }
  }

  pace_beat(whiteout_mix >= 96 || veit_stage3);
  bus_beat();
  chapel_beat();
  stag_beat();
  avalanche_beat();
  gondolas_beat();
}

/* Draw Pass-specific figures, meetings, avalanche, gondolas, and pace signs. */
void pass_draw(struct Frame* f){
  static_props_draw(f);
  bus_draw(f);
  chapel_draw(f);
  stag_draw(f);
  gondolas_draw(f);
  avalanche_draw(f);
  pace_draw(f);
}
