/* SKYFORGE 2 Sky League Races Mode (race.h): 16 closed-loop courses across four
 * cups and six Planet Dioptase biomes, eight futuristic hangar jets per race,
 * tight pack AI with distinct rival personalities, wing drift with three spark
 * tiers, slipstream vortex ribbons, boost rings, six jet pickups (including
 * Plasma Mines and Rocket Pods), time-trial ghosts, and continuous glowing track
 * rails with bend chevron walls and turning 3D pickup cubes.
 *
 * Performance architecture: all spline edge rails, chevron walls, gate heights,
 * and HUD minimap coordinates are precomputed once per course; hot loops avoid
 * bicubic terrain splines and square roots; rival AI staggers 1 rival/beat with
 * lightweight per-beat velocity integration for all 7 rivals. */
#include "race.h"
#include "course.h"
#include "hangar.h"
#include "land_load.h"
#include "figures.h"
#include "figure_format.h"
#include "ribbon.h"
#include "spark.h"
#include "blast.h"
#include "target.h"
#include "hud.h"
#include "water.h"
#include "sea_run.h"

struct RaceHud g_race_hud;

/* ---- Active course spline & precomputed visual anchors (128 closed samples) ---- */

#define SPLINE_N 128
#define SPLINE_S_N 129
static struct CourseGate gates[RACE_GATES_MAX];
static int ngates;
static int gate_sp[RACE_GATES_MAX];  /* nearest spline sample index for each gate */
static int gate_gz[RACE_GATES_MAX];  /* precomputed world Z (16.16 m) of each gate */
static int sp_x[SPLINE_N];           /* centreline 16.16 m */
static int sp_y[SPLINE_N];
static int sp_z[SPLINE_N];           /* target flight altitude, 16.16 m */
static int sp_yaw[SPLINE_N];         /* tangent heading, 65536 = turn */
static int sp_turn[SPLINE_N];        /* signed bend curvature per step */
static int sp_s[SPLINE_S_N];         /* cumulative arc length in metres */
static int sp_lx[SPLINE_N];          /* precomputed left (cyan) edge rail anchor */
static int sp_ly[SPLINE_N];
static int sp_lz[SPLINE_N];
static int sp_rx[SPLINE_N];          /* precomputed right (orange) edge rail anchor */
static int sp_ry[SPLINE_N];
static int sp_rz[SPLINE_N];
static int sp_cx[SPLINE_N];          /* precomputed outer-bend chevron anchor */
static int sp_cy[SPLINE_N];
static int sp_cz[SPLINE_N];
static short sp_cfx[SPLINE_N];       /* 2.14 tangent cos/sin for bend chevrons */
static short sp_cfy[SPLINE_N];
static signed char sp_cside[SPLINE_N]; /* -1 left bend wall, +1 right bend wall, 0 straight */
static int lap_len;                  /* total closed-loop length in metres */

/* ---- Eight racers: slot 0 = player, slots 1..7 = seven named rivals ---- */

struct Racer {
  int id;                            /* 0..7 */
  int plane;                         /* hangar g_planes[] index 0..7 */
  int x;                             /* 16.16 m */
  int y;
  int z;
  int vx;                            /* cached 16.16 m/beat velocity for fast integration */
  int vy;
  int vz;
  int speed;                         /* 16.16 m / beat */
  int yaw;
  int climb;
  int bank;
  int lap;                           /* 0..laps-1 */
  int gate;                          /* next gate index 0..ngates-1 */
  int sp_idx;                        /* last matched spline index 0..SPLINE_N-1 */
  int progress;                      /* total continuous metres raced across laps */
  int done;                          /* finish beat, 0 while racing */
  int boost;                         /* extra speed (16.16 m/beat) decaying over time */
  int boost_beats;                   /* beats left of active boost */
  int shield;                        /* beats left of Energy Shield */
  int sling_hit;                     /* beats left of disruption wobble */
  int lane;                          /* current lateral offset target, metres */
  int alt_off;                       /* preferred altitude bias, metres */
  int slip_beats;                    /* driver mistake timer */
  int slip_dir;                      /* -1 or +1 */
  int slip_cd;
  int drift_spark;                   /* >0 while visibly drifting a bend */
  int action_cd;                     /* cooldown for wild boosts / blocker drops */
  int surge_phase;                   /* oscillating pack duel phase */
  int form;                          /* per-race driver form offset (-3..+3 %) */
  int wobble;                        /* bend wobble phase */
  unsigned rng;
};
static struct Racer racers[RACE_PLANES];
static int standings[RACE_PLANES];   /* racer ids sorted 1st..8th */

/* ---- Active pickups, boost rings, mines, seekers, and rockets ---- */

#define PICK_ORBS 4
#define PICK_ROWS_MAX 8
static int pick_gate[PICK_ROWS_MAX];
static int pick_cd[PICK_ROWS_MAX][PICK_ORBS];
static int pick_rows;

#define BOOST_MAX 10
static int boost_gate[BOOST_MAX];
static int boost_cool[RACE_PLANES];
static int nboosts;

/* Homing Seeker Pulse (player -> rival, or rival -> leader!). */
struct SlingShot {
  int active;
  int owner;                         /* racer id who fired it */
  int target;                        /* target racer id (0 = player!) */
  int x;
  int y;
  int z;
  int life;
};
static struct SlingShot sling;       /* player's seeker */
static struct SlingShot foe_seeker;  /* rival's seeker targeting the leader */
static int seeker_eta;               /* beats until it is here */
static int foe_seeker_cd;

/* Hovering Plasma Mines dropped behind jets (persist across laps until triggered). */
#define MINES_MAX 8
struct RaceMine {
  int active;
  int owner;
  int arm;                           /* beats until armed so dropper clears safely */
  int x;
  int y;
  int z;
};
static struct RaceMine mines[MINES_MAX];

/* Unguided Rocket Pod salvo projectiles (three fired per pod, crater dry ground on hit). */
#define ROCKETS_MAX 9
struct RaceRocket {
  int active;
  int owner;
  int life;
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
};
static struct RaceRocket rockets[ROCKETS_MAX];

/* ---- Time trial ghost (15 Hz recording, up to 160 s = 2400 samples) ---- */

#define GHOST_MAX 2400
#define GHOST_STEP 4
/* Where the best flight was, every GHOST_STEP beats. */
struct GhostPt {
  short x;                           /* metres */
  short y;
  short z;
  short yaw;
  short bank;
};
static struct GhostPt ghost_best[GHOST_MAX];
static struct GhostPt ghost_rec[GHOST_MAX];
static int ghost_course = -1;
static int ghost_best_n;
static int ghost_best_beats;
static int ghost_rec_n;

/* ---- Mode state ---- */

static int cur_cup;
static int cur_course;               /* 0..15 */
static int cur_class;                /* 0..2 */
static int cur_trial;                /* 1 if time trial */
static int cur_laps;
static int active;
static int finished;
static int countdown;                /* 120..0 beats (3-2-1-GO) */
static int go_flash;
static int race_beat_n;
static int lap_start_beat;
static int best_lap_beats;
static int land_dirty_flag;
static int us_pace;                  /* smoothed player course-progress pace (16.16 m/beat) */
static int prev_us_prog;             /* player progress snapshot 30 beats earlier */

/* Player-specific arcade race mechanics. */
#define DRIFT_KEEPS 96               /* hundredths of the cruising speed: a drift must be worth it */
static int drift_dir;                /* -1 left, +1 right, 0 not drifting */
static int drift_beats;              /* beats charged in current wing drift */
static int drift_level;              /* 0..3 (blue / orange / violet) */
static int our_boost;                /* decaying speed boost, 16.16 m / beat */
static int our_boost_beats;
static int slip_charge;              /* 0..256 slipstream draft meter */
static int slip_target;              /* rival id we are drafting behind, NONE */
static int slip_sling;               /* beats left of post-draft slingshot */
static int our_pickup;               /* PICK_* held */
static int our_shield;               /* beats left of Energy Shield */
static int our_prev_along;
static int our_prev_gate;
#define MISSED_AFTER 45              /* metres behind a gate at which it is missed */
static int wrong_way_beats;
static int our_wrong_way;
static int our_finish_wait;

static int saved_quick;              /* hangar Bird.quick before class scaling */
static int saved_nimble;             /* hangar Bird.nimble */
static int saved_swims;
static int race_waves_on;
static int lava_cd;
static int prev_place;
static int lead_cd;
static int taunt_cd;
static char* ann_text;
static int ann_col;
static int ann_beats;
static int lap_split;
static int lap_split_beats;
static int final_lap_beats;
static struct RaceResult last_result;
static short cup_points[RACE_PLANES] = {10, 8, 6, 5, 4, 3, 2, 1};

/* Fast 1-cell terrain height lookups (1/32 m -> 16.16 m, zero bicubic spline cost). */
static int fast_surface(int x, int y){
  int at = land_at(x >> CELL_SHIFT, y >> CELL_SHIFT), level = (g_ground[at] + g_water[at]) << 11;
  return g_waves ? fx_max(level, wave_surface(x, y)) : level;
}

/* How far a swell lifts whatever floats there: gates, rails, cubes of light. */
static int swell(int x, int y){ return g_waves ? wave_at(RUN(x, y), PORT(x, y)) : 0; }

/* The seven of SEVEN SWELLS, metres, one after the other; they roll in from the south over the home straight. */
static short swells[7] = {24, 32, 40, 30, 48, 38, 60};

/* The same without the water, for gates that lie in it. */
static int fast_ground(int x, int y){
  int at = land_at(x >> CELL_SHIFT, y >> CELL_SHIFT);
  return g_ground[at] << 11;
}

/* Smooth interpolation toward b by fraction k/256. */
static int ease(int a, int b, int k){
  int d = (b - a) * k;
  return a + (d >= 0 ? (d + 255) >> 8 : -((255 - d) >> 8));
}

/* Flash a brief Sky League announcer or rival radio banner above the horizon. */
static void announce(char* text, int col, int beats){
  ann_text = text;
  ann_col = col;
  ann_beats = beats;
}

/* World height (16.16 m) of gate g using exact land_surface (called once in build_spline). */
static int compute_gate_z(int g){
  int x = M(gates[g].x), y = M(gates[g].y);
  if (gates[g].flags & GATE_ABS) return M(gates[g].z);
  return land_surface(x, y) + M(gates[g].z);
}

/* Catmull-Rom 1D fixed-point evaluation for t in 0..256 between p1 and p2. */
static int catmull(int p0, int p1, int p2, int p3, int t){
  int t2 = (t * t) >> 8;
  int t3 = (t2 * t) >> 8;
  int a = 2 * p1;
  int b = p2 - p0;
  int c = 2 * p0 - 5 * p1 + 4 * p2 - p3;
  int d = -p0 + 3 * p1 - 3 * p2 + p3;
  return (a + ((b * t) >> 8) + ((c * t2) >> 8) + ((d * t3) >> 8)) >> 1;
}

/* Build the 128-point closed-loop Catmull-Rom spline, arc-length table, and all
 * precomputed edge-rail & bend-chevron coordinates so race_draw does zero terrain queries. */
static void build_spline(void){
  int gx[RACE_GATES_MAX], gy[RACE_GATES_MAX], gz[RACE_GATES_MAX];
  for (int i = 0; i < ngates; ++i){
    gate_gz[i] = compute_gate_z(i);
    gx[i] = gates[i].x;
    gy[i] = gates[i].y;
    gz[i] = gate_gz[i] >> 16;
  }
  for (int i = 0; i < SPLINE_N; ++i){
    int u = i * ngates * 256 / SPLINE_N;
    int seg = (u >> 8) % ngates;
    int t = u & 255;
    int i0 = (seg + ngates - 1) % ngates;
    int i1 = seg;
    int i2 = (seg + 1) % ngates;
    int i3 = (seg + 2) % ngates;
    int x = catmull(gx[i0], gx[i1], gx[i2], gx[i3], t);
    int y = catmull(gy[i0], gy[i1], gy[i2], gy[i3], t);
    int z = catmull(gz[i0], gz[i1], gz[i2], gz[i3], t);
    sp_x[i] = M(x);
    sp_y[i] = M(y);
    int surf = land_surface(sp_x[i], sp_y[i]) + M(8);
    sp_z[i] = (gates[i1].flags & (GATE_ABS | GATE_UNDER)) ? M(z) : fx_max(M(z), surf);
  }
  sp_s[0] = 0;
  for (int i = 0; i < SPLINE_N; ++i){
    int nxt = (i + 1) % SPLINE_N;
    int dx = (sp_x[nxt] - sp_x[i]) >> 16;
    int dy = (sp_y[nxt] - sp_y[i]) >> 16;
    sp_yaw[i] = fx_atan2(sp_y[nxt] - sp_y[i], sp_x[nxt] - sp_x[i]);
    sp_s[i + 1] = sp_s[i] + fx_max(fx_hypot(dx, dy), 1);
  }
  lap_len = fx_max(sp_s[SPLINE_N], 100);
  for (int i = 0; i < SPLINE_N; ++i){
    int prv = (i + SPLINE_N - 1) % SPLINE_N;
    int nxt = (i + 1) % SPLINE_N;
    sp_turn[i] = fx_turn(sp_yaw[prv], sp_yaw[nxt]);
  }
  for (int g = 0; g < ngates; ++g){
    gate_sp[g] = (g * SPLINE_N / ngates) % SPLINE_N;
  }
  /* Precompute cyan-left & orange-right edge rails and outer-bend chevron anchors once. */
  for (int i = 0; i < SPLINE_N; ++i){
    int g_near = (i * ngates / SPLINE_N) % ngates;
    int gflag = gates[g_near].flags;
    int abs_g = (gflag & (GATE_ABS | GATE_UNDER)) != 0;
    int hw = M(fx_clamp(gates[g_near].hw - 4, 24, 38));
    int sx = fx_sin(sp_yaw[i]), sy = -fx_cos(sp_yaw[i]);
    sp_lx[i] = sp_x[i] - BYDIR(hw, sx);
    sp_ly[i] = sp_y[i] - BYDIR(hw, sy);
    sp_lz[i] = abs_g ? (sp_z[i] - M(10)) : (land_surface(sp_lx[i], sp_ly[i]) + M(2));
    sp_rx[i] = sp_x[i] + BYDIR(hw, sx);
    sp_ry[i] = sp_y[i] + BYDIR(hw, sy);
    sp_rz[i] = abs_g ? (sp_z[i] - M(10)) : (land_surface(sp_rx[i], sp_ry[i]) + M(2));

    int curv = sp_turn[i];
    int force_side = (gflag & GATE_CHEVRON_R) ? -1 : (gflag & GATE_CHEVRON_L) ? 1 : 0;
    if (fx_abs(curv) > DEGREES(7) || force_side){
      int os = force_side ? force_side : (curv > 0 ? 1 : -1);
      sp_cside[i] = (signed char)os;
      sp_cx[i] = sp_x[i] + BYDIR((hw + M(5)) * os, sx);
      sp_cy[i] = sp_y[i] + BYDIR((hw + M(5)) * os, sy);
      sp_cz[i] = abs_g ? (sp_z[i] - M(10)) : (land_surface(sp_cx[i], sp_cy[i]) + M(2));
      sp_cfx[i] = (short)fx_cos(sp_yaw[i]);
      sp_cfy[i] = (short)fx_sin(sp_yaw[i]);
    } else {
      sp_cside[i] = 0;
    }
  }
}

/* Incremental spline progress lookup: checks only 5 local points with squared distance
 * and fx_near_hypot (zero square roots). */
static void update_progress(struct Racer* rc){
  int best = rc->sp_idx;
  int best_d = 1 << 30;
  for (int off = -1; off <= 4; ++off){
    int idx = (rc->sp_idx + off + SPLINE_N) % SPLINE_N;
    int dx = (sp_x[idx] - rc->x) >> 16;
    int dy = (sp_y[idx] - rc->y) >> 16;
    int d = dx * dx + dy * dy;
    if (d < best_d){
      best_d = d;
      best = idx;
    }
  }
  rc->sp_idx = best;
  int gate_s = sp_s[gate_sp[rc->gate]];
  int rem = fx_near_hypot((M(gates[rc->gate].x) - rc->x) >> 16, (M(gates[rc->gate].y) - rc->y) >> 16);
  int expected = rc->gate == 0 ? lap_len : gate_s;
  int lap_prog = expected - rem;
  if (rc->lap > 0 && lap_prog < 0) lap_prog = 0;
  rc->progress = rc->done ? (cur_laps + 1) * lap_len + (100000 - rc->done) : rc->lap * lap_len + lap_prog;
}

/* Sort all 8 racers into 1st..8th standings by continuous race progress. */
static void sort_standings(void){
  int n = cur_trial ? 1 : RACE_PLANES;
  for (int i = 0; i < n; ++i) standings[i] = i;
  for (int i = 1; i < n; ++i){
    int id = standings[i], j = i - 1;
    while (j >= 0 && racers[standings[j]].progress < racers[id].progress){
      standings[j + 1] = standings[j];
      --j;
    }
    standings[j + 1] = id;
  }
}

/* The place of a plane, from one, at the last sorting. */
static int place_of(int id){
  int n = cur_trial ? 1 : RACE_PLANES;
  for (int i = 0; i < n; ++i) if (standings[i] == id) return i + 1;
  return 1;
}

/* Class speed multiplier (256 = Open class 90 m/s), multiplied with hangar Bird.quick. */
static short class_pace[RACE_CLASSES] = {218, 256, 286};
/* How fast the chosen class is, 256 for the one in the middle. */
static int class_quick(void){ return class_pace[fx_clamp(cur_class, 0, RACE_CLASSES - 1)]; }

#define PUSHED 190                   /* hundredths of the cruising speed that a jet reaches under boost */
int race_class_kmh(int speed_class){
  int kmh = ((CRUISE * 60 >> 8) * 36 / 10 * class_pace[speed_class] >> 16) * PUSHED / 100;
  return (kmh + 5) / 10 * 10;
}

/* Nominal class cruise speed (16.16 m/beat) incorporating the player's chosen hangar plane. */
static int class_cruise(void){
  int q = me.bird.quick ? me.bird.quick : 256;
  return FXMUL(CRUISE, q << 8);
}

/* Raise Bird.extra without stealing from Bird's own base speed in fly.c. */
static void apply_player_extra(int want_extra){
  struct Bird* b = &me.bird;
  if (want_extra <= b->extra) return;
  int own = b->speed - b->extra;
  int cap = PER_BEAT(17200);
  b->extra = fx_min(want_extra, fx_max(cap - own, 0));
  b->speed = fx_clamp(own + b->extra, PER_BEAT(1400), cap);
}

/* A boost for us; of two at once the stronger and the longer count, they do not add up. */
static void add_player_boost(int extra, int beats){
  if (extra > our_boost) our_boost = extra;
  if (beats > our_boost_beats) our_boost_beats = beats;
  apply_player_extra(our_boost);
}

/* Place-weighted pickup roll: leaders get defensive mines/shields, back-markers get Slipdrive & Seekers. */
static int roll_pickup(int place, unsigned* rng){
  int r = (int)fx_random(rng, 100);
  if (place <= 2){
    if (r < 38) return PICK_MINE;
    if (r < 72) return PICK_SHIELD;
    if (r < 88) return PICK_GUST;
    return PICK_ROCKETS;
  }
  if (place <= 4){
    if (r < 26) return PICK_GUST;
    if (r < 50) return PICK_SLING;
    if (r < 70) return PICK_ROCKETS;
    if (r < 86) return PICK_MINE;
    return PICK_SHIELD;
  }
  /* Back-markers (5th..8th): strong comeback help! */
  if (r < 56) return PICK_GALE;
  if (r < 80) return PICK_SLING;
  if (r < 94) return PICK_GUST;
  return PICK_ROCKETS;
}

/* Deploy a hovering Plasma Mine behind (x, y, z) facing `yaw`; bursts with a crater on dry land. */
static void drop_plasma_mine(int owner, int x, int y, int z, int yaw){
  int slot = 0;
  for (int i = 0; i < MINES_MAX; ++i){
    if (!mines[i].active){ slot = i; break; }
  }
  struct RaceMine* m = &mines[slot];
  m->active = 1;
  m->owner = owner;
  m->arm = 24;
  m->x = x - BYDIR(M(22), fx_cos(yaw));
  m->y = y - BYDIR(M(22), fx_sin(yaw));
  m->z = fx_max(z, fast_surface(m->x, m->y) + M(6));
  if (owner == 0) audio_effect(SFX_RELOAD, 230);
  spark_burst(m->x, m->y, m->z, PER_BEAT(1200), 10, 32, 90, 0x26F, SPARK_LIGHT);
}

/* Fire a 3-rocket unguided salvo straight ahead in a tight spread. */
static void fire_rocket_pod(int owner, int x, int y, int z, int yaw0, int climb){
  static short spread[3] = {-DEGREES(2), 0, DEGREES(2)};
  int cp = fx_cos(climb), sp = fx_sin(climb);
  int spd = PER_BEAT(22000);
  int sx = fx_sin(yaw0), sy = -fx_cos(yaw0);
  int fx0 = fx_cos(yaw0), fy0 = fx_sin(yaw0);
  for (int s = 0; s < 3; ++s){
    int slot = s;
    for (int i = 0; i < ROCKETS_MAX; ++i){
      if (!rockets[i].active){ slot = i; break; }
    }
    struct RaceRocket* rk = &rockets[slot];
    int yaw = (yaw0 + spread[s]) & ANGLE_MASK;
    rk->active = 1;
    rk->owner = owner;
    rk->life = 120;
    rk->x = x + BYDIR(M(14), fx0) + BYDIR(M((s - 1) * 5), sx);
    rk->y = y + BYDIR(M(14), fy0) + BYDIR(M((s - 1) * 5), sy);
    rk->z = z - M(1);
    rk->vx = BYDIR(spd, fx_cos(yaw) * cp >> 14);
    rk->vy = BYDIR(spd, fx_sin(yaw) * cp >> 14);
    rk->vz = BYDIR(spd, sp);
  }
  if (owner == 0) audio_effect(SFX_MISSILE_LAUNCH, 235);
  spark_burst(x + BYDIR(M(14), fx0), y + BYDIR(M(14), fy0), z, PER_BEAT(1800), 12, 26, 90, 0x2AF, SPARK_LIGHT);
}

/* Trigger the player's currently held Sky League pickup. */
static void fire_pickup(void){
  struct Bird* b = &me.bird;
  int p = our_pickup;
  if (!p) return;
  our_pickup = PICK_NONE;
  if (p == PICK_GUST){
    add_player_boost(PER_BEAT(3500), 88);
    audio_effect(SFX_BREATH, 240);
    spark_burst(b->x, b->y, b->z, PER_BEAT(2200), 18, 40, 120, 0xFE2, SPARK_LIGHT);
  } else if (p == PICK_MINE){
    drop_plasma_mine(0, b->x, b->y, b->z, b->yaw);
  } else if (p == PICK_SLING){
    int my_place = place_of(0);
    int target = my_place > 1 ? standings[my_place - 2] : (cur_trial ? NONE : standings[1]);
    if (target != NONE && target != 0){
      sling.active = 1;
      sling.owner = 0;
      sling.target = target;
      sling.x = b->x + BYDIR(M(14), fx_cos(b->yaw));
      sling.y = b->y + BYDIR(M(14), fx_sin(b->yaw));
      sling.z = b->z;
      sling.life = 180;
      audio_effect(SFX_MISSILE_LAUNCH, 225);
    } else {
      add_player_boost(PER_BEAT(2800), 68);
      audio_effect(SFX_BREATH, 220);
    }
  } else if (p == PICK_SHIELD){
    our_shield = 360;
    racers[0].shield = 360;
    audio_effect(SFX_FOUND_SMALL, 230);
    spark_burst(b->x, b->y, b->z, PER_BEAT(1400), 14, 42, 90, 0x6F8, SPARK_LIGHT);
  } else if (p == PICK_ROCKETS){
    fire_rocket_pod(0, b->x, b->y, b->z, b->yaw, b->climb);
  } else if (p == PICK_GALE){
    add_player_boost(PER_BEAT(5000), 160);
    our_shield = fx_max(our_shield, 160);
    racers[0].shield = our_shield;
    announce("SLIPDRIVE!", 0xFE2, 85);
    audio_effect(SFX_RACE_START, 240);
    audio_effect(SFX_BREATH, 250);
    spark_burst(b->x, b->y, b->z, PER_BEAT(2800), 26, 52, 150, 0x6FF, SPARK_LIGHT);
  }
}

static char* taunt_text;             /* on the air, for so many more beats, from whom */
static int taunt_beats;
static int taunt_who;

/* Short rival radio curses/taunts on close bumps or passes (throttled by taunt_cd): three for each of them, in turn. */
static void rival_taunt(int rival_id){
  static char* lines[21] = {
    "TRY AND HOLD IT!", "TOO SLOW, MARTIN.", "SEE YOU AT THE LINE.",
    "OUT OF MY AIR!", "I SAW THAT GATE FIRST.", "BLINK AND I AM GONE.",
    "WATCH THE WING!", "MIND THE PAINT!", "THAT WAS MY SHADOW.",
    "EAT MY WAKE!", "SIDEWAYS IS FASTER.", "WHEE!",
    "MY LANE, PILOT!", "STEADY. STEADY.", "NOTHING PERSONAL.",
    "COMING THROUGH!", "OOPS.", "MOVE OR BE MOVED.",
    "NOT DONE YET!", "WAIT FOR ME!", "DID YOU SEE THAT?"};
  static unsigned char said[RACE_RIVALS];
  if (taunt_cd > 0 || rival_id < 1 || rival_id > RACE_RIVALS) return;
  taunt_who = rival_id;
  taunt_text = lines[(rival_id - 1) * 3 + said[rival_id - 1] % 3];
  ++said[rival_id - 1];
  taunt_beats = 100;
  taunt_cd = 260;
}

void race_open(void){
  audio_race_lap(0);
  audio_warn(0);
  for (int i = 0; i < OTHER_SLOTS; ++i) audio_other(i, OTHER_NONE, 0, 0, 0, 0);
  if (race_waves_on){ waves_open(); race_waves_on = 0; }
  active = 0;
  finished = 0;
  countdown = 0;
  go_flash = 0;
  land_dirty_flag = 0;
  our_pickup = PICK_NONE;
  ann_text = NULL;
  ann_beats = taunt_beats = 0;
  lap_split = 0;
  lap_split_beats = 0;
  final_lap_beats = 0;
  sling.active = 0;
  foe_seeker.active = 0;
  for (int i = 0; i < MINES_MAX; ++i) mines[i].active = 0;
  for (int i = 0; i < ROCKETS_MAX; ++i) rockets[i].active = 0;
  g_race_hud.active = 0;
  hud.race = 0;
}

/* Start either a full 8-plane cup race (`trial == 0`) or a solo ghost time trial (`trial == 1`). */
static void start_mode(int cup, int course, int speed_class, int trial){
  cur_cup = fx_clamp(cup, 0, RACE_CUPS - 1);
  cur_course = fx_clamp(cur_cup * RACE_PER_CUP + course, 0, RACE_COURSES - 1);
  cur_class = fx_clamp(speed_class, 0, RACE_CLASSES - 1);
  cur_trial = trial;
  cur_laps = g_courses[cur_course].laps;
  ngates = race_course_gates(cur_course, gates, RACE_GATES_MAX);

  /* Load player's chosen hangar plane stats so plane selection multiplies with speed class. */
  hangar_take();
  saved_quick = me.bird.quick ? me.bird.quick : 256;
  saved_nimble = me.bird.nimble ? me.bird.nimble : 256;
  if (!active) saved_swims = me.bird.swims;
  int stg = g_courses[cur_course].stage;
  st.stage = fx_clamp(stg, 0, NIGHT_STAGE);
  g_biome = g_courses[cur_course].biome;
  course_restore();
  g_time = st.stage * 256;
  day_wind(g_time);
  me.bird.swims = g_courses[cur_course].flags & COURSE_WATER ? 1 : 0;
  if (g_courses[cur_course].flags & COURSE_WAVES){
    waves_roll(swells, 7, 4150, 1350, DEGREES(90));
    race_waves_on = 1;
  } else if (race_waves_on){
    waves_open();
    race_waves_on = 0;
  }

  build_spline();

  /* Populate static HUD route minimap once per race instead of every beat. */
  hud.gates = HUD_ROUTE;
  for (int i = 0; i < HUD_ROUTE; ++i){
    int si = (i * SPLINE_N / HUD_ROUTE) % SPLINE_N;
    hud.route[i][0] = sp_x[si] >> 16;
    hud.route[i][1] = sp_y[si] >> 16;
  }

  /* Index boost gates and pickup rows. */
  pick_rows = 0;
  nboosts = 0;
  for (int g = 0; g < ngates; ++g){
    if ((gates[g].flags & GATE_PICKUP) && pick_rows < PICK_ROWS_MAX){
      pick_gate[pick_rows] = g;
      for (int k = 0; k < PICK_ORBS; ++k) pick_cd[pick_rows][k] = 0;
      ++pick_rows;
    }
    if ((gates[g].flags & GATE_BOOST) && nboosts < BOOST_MAX){
      boost_gate[nboosts++] = g;
    }
  }

  /* Scale player's hangar Bird.quick by the chosen speed class (Light / Open / Ace). */
  int player_quick = (saved_quick * class_quick()) >> 8;
  me.bird.quick = player_quick;

  /* Arrange 8 futuristic hangar jets on a 2x4 staggered starting grid behind Gate 0. */
  int start_yaw = sp_yaw[0];
  int fx = fx_cos(start_yaw), fy = fx_sin(start_yaw);
  int sx = fx_sin(start_yaw), sy = -fx_cos(start_yaw);
  int g0x = M(gates[0].x), g0y = M(gates[0].y), g0z = gate_gz[0];
  int nplanes = cur_trial ? 1 : RACE_PLANES;
  static signed char rival_alt[RACE_RIVALS] = {-3, 2, 0, -2, 3, 12, 5};
  int p_idx = plane_open(st.plane & 7) ? (st.plane & 7) : 0;
  for (int i = 0; i < nplanes; ++i){
    struct Racer* rc = &racers[i];
    int grid = cur_trial ? 0 : (i == 0 ? 5 : (i <= 5 ? i - 1 : i));
    int back = 36 + (grid / 2) * 24;
    int side = (grid & 1 ? 16 : -16);
    if (!cur_trial && grid >= 6) side = (grid & 1 ? 26 : -26);
    rc->id = i;
    rc->plane = i == 0 ? p_idx : ((p_idx + i) & 7);
    rc->x = g0x - BYDIR(M(back), fx) + BYDIR(M(side), sx);
    rc->y = g0y - BYDIR(M(back), fy) + BYDIR(M(side), sy);
    int base_fl = (gates[0].flags & GATE_UNDER) ? land_ground(rc->x, rc->y) + M(8) : land_surface(rc->x, rc->y) + M(12);
    rc->z = fx_max(base_fl, g0z + M((grid / 2) * 2));
    rc->vx = rc->vy = rc->vz = 0;
    rc->speed = 0;
    rc->yaw = start_yaw;
    rc->climb = 0;
    rc->bank = 0;
    rc->lap = 0;
    rc->gate = 1;
    rc->sp_idx = 0;
    rc->progress = -back;
    rc->done = 0;
    rc->boost = 0;
    rc->boost_beats = 0;
    rc->shield = 0;
    rc->sling_hit = 0;
    rc->lane = i == 0 ? 0 : g_rivals[i - 1].lane;
    rc->alt_off = i == 0 ? 0 : rival_alt[i - 1];
    rc->slip_beats = 0;
    rc->slip_dir = 1;
    rc->slip_cd = 100 + i * 35;
    rc->drift_spark = 0;
    rc->action_cd = 180 + i * 50;
    rc->surge_phase = i * 9300 + (int)fx_random(&rc->rng, 16384);
    rc->form = i == 0 ? 0 : ((int)fx_random(&rc->rng, 11) - 5);
    rc->wobble = i * 9000;
    rc->rng = g_seed ^ (unsigned)(cur_course * 4099 + i * 7919 + 53);
    boost_cool[i] = 0;
  }

  /* Place the player jet on its grid spot with multiplied hangar + class speed. */
  int above = (gates[0].flags & GATE_UNDER)
                ? racers[0].z - land_surface(racers[0].x, racers[0].y)
                : fx_max(racers[0].z - land_surface(racers[0].x, racers[0].y), M(8));
  game_place(racers[0].x, racers[0].y, above, start_yaw);
  me.bird.quick = player_quick;
  me.bird.nimble = saved_nimble;
  me.bird.grip = 256;
  me.bird.extra = 0;
  me.bird.speed = class_cruise() * 3 / 4;
  if (gates[0].flags & GATE_UNDER){
    int lvl = land_surface(me.bird.x, me.bird.y);
    me.bird.under = lvl > me.bird.z ? lvl - me.bird.z : 0;
  }

  active = 1;
  finished = 0;
  countdown = 120;
  go_flash = 0;
  race_beat_n = 0;
  lap_start_beat = 0;
  best_lap_beats = 0;
  land_dirty_flag = 0;
  us_pace = class_cruise() * 116 / 100;
  prev_us_prog = racers[0].progress;
  drift_dir = 0;
  me.bird.slides = 0;
  drift_beats = 0;
  drift_level = 0;
  our_boost = 0;
  our_boost_beats = 0;
  slip_charge = 0;
  slip_target = NONE;
  slip_sling = 0;
  our_pickup = PICK_NONE;
  our_shield = 0;
  our_prev_gate = NONE;
  our_prev_along = -M(500);
  wrong_way_beats = 0;
  our_wrong_way = 0;
  our_finish_wait = 0;
  lava_cd = 0;
  prev_place = cur_trial ? 1 : 6;
  lead_cd = 180;
  taunt_cd = 180;
  lap_split = 0;
  lap_split_beats = 0;
  final_lap_beats = 0;
  announce(g_courses[cur_course].name, 0xFE2, 120);
  sling.active = 0;
  foe_seeker.active = 0;
  foe_seeker_cd = 360;
  for (int i = 0; i < MINES_MAX; ++i) mines[i].active = 0;
  for (int i = 0; i < ROCKETS_MAX; ++i) rockets[i].active = 0;
  ghost_rec_n = 0;

  audio_music(MUSIC_RACE_1 + cur_cup);
  audio_race_lap(0);
  audio_warn(0);
  sort_standings();
}

/* Against the seven rivals; the cup's points come with race_over. */
void race_begin(int cup, int course, int speed_class){
  start_mode(cup, course, speed_class, 0);
}

/* Alone against the clock, with our best flight of this course as a ghost, if this session has one. */
void race_trial(int cup, int course, int speed_class){
  start_mode(cup, course, speed_class, 1);
}

void race_shut(void){
  if (active){
    me.bird.quick = saved_quick ? saved_quick : 256;
    me.bird.nimble = saved_nimble ? saved_nimble : 256;
    me.bird.grip = 256;
    me.bird.slides = 0;
    me.bird.extra = 0;
    me.bird.swims = saved_swims;
    audio_race_lap(0);
    audio_warn(0);
    for (int i = 0; i < OTHER_SLOTS; ++i) audio_other(i, OTHER_NONE, 0, 0, 0, 0);
    if (race_waves_on){ waves_open(); race_waves_on = 0; }
  }
  active = 0;
  finished = 0;
  ann_text = NULL;
  ann_beats = taunt_beats = 0;
  lap_split = 0;
  lap_split_beats = 0;
  final_lap_beats = 0;
  g_race_hud.active = 0;
  g_race_hud.shout = NULL;
  g_race_hud.shout_beats = 0;
  g_race_hud.gap_ahead = 0;
  g_race_hud.gap_behind = 0;
  g_race_hud.split = 0;
  g_race_hud.split_beats = 0;
  g_race_hud.final_lap = 0;
  hud.race = 0;
  hud.pickup = NULL;
  sling.active = 0;
  foe_seeker.active = 0;
  for (int i = 0; i < MINES_MAX; ++i) mines[i].active = 0;
  for (int i = 0; i < ROCKETS_MAX; ++i) rockets[i].active = 0;
}

int race_active(void){ return active; }
/* Our last lap has begun; nothing at the start is urgent. */
int race_urgent(void){ return active && !countdown && racers[0].lap >= cur_laps - 1; }
int race_land_dirty(void){ return land_dirty_flag; }
int race_biome(void){ return active ? g_courses[cur_course].biome : BIOME_EMERALD; }

/* Where a gate stands now, with the swell under it: x, y, z in 16.16 m, half its width in metres, the way through it.
 * */
int race_gate_world(int g, int* out){
  if (!active || g < 0 || g >= ngates) return 0;
  out[0] = M(gates[g].x);
  out[1] = M(gates[g].y);
  out[2] = gate_gz[g] + swell(M(gates[g].x), M(gates[g].y));
  out[3] = gates[g].hw;
  out[4] = sp_yaw[gate_sp[g]];
  return 1;
}

int race_next_gate(int* out){
  return race_gate_world(racers[0].gate, out);
}

int race_nearest_boost(int* out){
  if (!active) return 0;
  struct Bird* b = &me.bird;
  int best = NONE, least = 450;
  for (int i = 0; i < nboosts; ++i){
    int g = boost_gate[i];
    if (g != racers[0].gate && g != (racers[0].gate + 1) % ngates) continue;
    int gx = M(gates[g].x), gy = M(gates[g].y);
    int d = fx_near_hypot((gx - b->x) >> 16, (gy - b->y) >> 16);
    if (d < least){ least = d; best = g; }
  }
  return best != NONE ? race_gate_world(best, out) : 0;
}

int race_nearest_pickup(int* out){
  if (!active || our_pickup != PICK_NONE) return 0;
  int g = racers[0].gate;
  if (!(gates[g].flags & GATE_PICKUP)) return 0;
  return race_gate_world(g, out);
}

/* Full AI think step for ONE rival (called once every 7 beats in turn!).
 * Implements pack pacing relative to the player (the limits are below), distinct personalities (ace, wild booster,
 * two blockers, drifter, high diver, late charger), visible drifts/boosts/cubes,
 * rival-vs-rival bumps, and leader danger (seekers & slipstream overtakes). */
static void rival_think(struct Racer* rc){
  struct RivalInfo* rv = &g_rivals[rc->id - 1];
  struct Plane* pl = &g_planes[rc->plane];
  int base_spd = FXMUL(CRUISE, ((pl->quick * class_quick()) >> 8) << 8);
  int g = rc->gate;
  int gx = M(gates[g].x), gy = M(gates[g].y);
  int dist_g = fx_near_hypot((gx - rc->x) >> 16, (gy - rc->y) >> 16);

  /* Spline aim with tight gate lock within 240 m (handles long Grand Dioptase legs cleanly). */
  int look_steps = lap_len > 10000 ? 1 : 2;
  int look_idx = (rc->sp_idx + look_steps) % SPLINE_N;
  int tx = sp_x[look_idx], ty = sp_y[look_idx], tz = sp_z[look_idx] + M(rc->alt_off);
  if (dist_g < 240){
    tx = gx;
    ty = gy;
    tz = gate_gz[g] + swell(M(gates[g].x), M(gates[g].y)) + M(rc->alt_off >> 1);
  }

  /* Blocker personalities (Sparrow id=3 & Tern id=5) actively weave into the player's lane when ahead! */
  int lane = rc->lane;
  int delta = rc->progress - racers[0].progress;
  if ((rc->id == 3 || rc->id == 5) && delta > -15 && delta < 85 && !cur_trial){
    int sx0 = fx_sin(sp_yaw[rc->sp_idx]), sy0 = -fx_cos(sp_yaw[rc->sp_idx]);
    int us_lat = (BYDIR(racers[0].x - sp_x[rc->sp_idx], sx0) + BYDIR(racers[0].y - sp_y[rc->sp_idx], sy0)) >> 16;
    lane = fx_clamp(us_lat, -24, 24);
  } else {
    lane = dist_g < 140 ? lane * dist_g / 140 : lane;
    if ((gates[g].flags & GATE_BOOST) && rv->skill > 170 && dist_g < 220) lane = lane >> 2;
  }
  int sx = fx_sin(sp_yaw[look_idx]), sy = -fx_cos(sp_yaw[look_idx]);
  tx += BYDIR(M(lane), sx);
  ty += BYDIR(M(lane), sy);

  /* Driver mistakes on tight bends (wild Kestrel overshoots more often!). */
  int bend = fx_abs(sp_turn[rc->sp_idx]);
  if (rc->slip_beats > 0) rc->slip_beats = fx_max(0, rc->slip_beats - 7);
  else if (rc->slip_cd > 0) rc->slip_cd = fx_max(0, rc->slip_cd - 7);
  else if (bend > DEGREES(9)){
    int ch = rc->id == 2 ? 7 : rv->mistakes;
    if (fx_random(&rc->rng, (unsigned)ch) == 0){
      rc->slip_beats = 28 + (int)fx_random(&rc->rng, 22);
      rc->slip_dir = fx_random(&rc->rng, 2) ? 1 : -1;
    }
    rc->slip_cd = 120 + (int)fx_random(&rc->rng, 90);
  }

  /* Crisp 7-beat turning authority (~260 deg/s) so rivals rail tight corners and never miss gates. */
  int want_yaw = fx_atan2(ty - rc->y, tx - rc->x);
  int err = fx_turn(rc->yaw, want_yaw);
  rc->wobble += 2800;
  int wob = (fx_sin(rc->wobble) * (280 - rv->skill)) >> 14;
  if (rc->slip_beats) wob += rc->slip_dir * DEGREES(11);
  if (rc->sling_hit > 0){
    wob += fx_sin(g_beats * 3600) * 2;
    tz += M(18);
  }
  int max_turn = (DEGREES(32) * pl->nimble) >> 8;
  int turn_step = fx_clamp(err + wob, -max_turn, max_turn);
  rc->yaw = (rc->yaw + turn_step) & ANGLE_MASK;
  int want_bank = fx_clamp(-turn_step * 3, -DEGREES(64), DEGREES(64));
  rc->bank = ease(rc->bank, want_bank, 160);

  /* Visible wing-drift sparks when a rival carves hard through a corner! */
  rc->drift_spark = (fx_abs(rc->bank) > DEGREES(38) && bend > DEGREES(7)) ? (rc->id == 4 ? 3 : 2) : 0;

  /* Fast 1-cell terrain clearance (zero bicubic spline cost!). */
  int ax = rc->x + BYDIR(M(58), fx_cos(rc->yaw));
  int ay = rc->y + BYDIR(M(58), fx_sin(rc->yaw));
  int ground_ahead = (gates[g].flags & GATE_UNDER) ? fast_ground(ax, ay) + M(8) : fast_surface(ax, ay) + M(10);
  if (ground_ahead > tz) tz = ground_ahead;
  int d_hor = fx_max(fx_near_hypot((tx - rc->x) >> 16, (ty - rc->y) >> 16), 24);
  int want_climb = fx_atan2((tz - rc->z) >> 8, d_hor * 256);
  if (want_climb > 32767) want_climb -= 65536;
  int max_cl = (gates[g].flags & GATE_ABS) ? DEGREES(54) : DEGREES(44);
  want_climb = fx_clamp(want_climb, -DEGREES(52), max_cl);
  rc->climb = ease(rc->climb, want_climb, 160);

  /* ---- Pack-centric speed control anchored between class nominal and player progress pace ---- */
  /* Oscillating personal surge + per-race driver form creates genuine overtakes. */
  rc->surge_phase += 2400 + rc->id * 430;
  int surge = (fx_sin(rc->surge_phase) * 8) >> 14;  /* -8% .. +8% natural pack ebb & flow */
  int on_last_lap = racers[0].lap >= cur_laps - 1 || rc->lap >= cur_laps - 1;
  int total_race_m = cur_laps * lap_len;
  int final_sprint = racers[0].progress > total_race_m - 420;

  /* Blend 1/3 smoothed player progress pace with 2/3 rival's own class+hangar pace: whoever flies well gets away. */
  int own_nom = base_spd * 134 / 100;
  int anchor = (us_pace + own_nom * 2) / 3;
  /* Personality offsets across a smooth peloton:
   * Ace Swallow (+9%), Wild Kestrel (+7% + bursts), Blocker Sparrow (+4%), Drifter Pipit (+6%),
   * Blocker Tern (-4%), High Diver Rook (-9%), Late Charger Finch (-3% early -> +6% last lap). */
  static signed char role_bias[RACE_RIVALS] = {9, 7, 4, 6, -4, -9, -3};
  int bias = role_bias[rc->id - 1] + rc->form + (rc->id == 7 && on_last_lap ? 9 : 0);
  int target_spd = anchor * (100 + bias + surge) / 100;

  /* Corner feathering (skilled drifter Pipit carries extra apex speed). */
  if (bend > DEGREES(8)){
    int slow = fx_min((bend - DEGREES(8)) * 20 / DEGREES(24), 20);
    if (rv->style == 2) slow = slow >> 1;
    target_spd -= target_spd * slow / 100;
  }

  /* Pack cohesion rubber-band relative to the PLAYER (disabled in final 420 m honest sprint):
   * - Ahead of player (>250 m, 20 m more for each rival): ease down towards 92% of player progress pace, 84% once
   *   95 m farther, and suppress rival boost bursts, so nobody vanishes ahead even against a careless pilot.
   * - Behind player past rival's peloton slot: front contenders stay in reach (-90..-330 m), the rear
   *   peloton stretches to -1180 m. Whoever is farther back is pushed to 112% (116% in the last lap). */
  int eased_ahead = 0;
  if (!final_sprint && !rc->done){
    static short tail_slots[RACE_RIVALS] = {-90, -150, -330, -230, -700, -1180, -600};
    int lead_lim = 250 + (rc->id - 1) * 20;
    int tail_lim = tail_slots[rc->id - 1];
    if (rc->id == 7 && on_last_lap) tail_lim = -160;
    if (delta > lead_lim){
      eased_ahead = 1;
      int over = fx_min(delta - lead_lim, 220);
      int floor_pct = delta > lead_lim + 95 ? 84 : 92;
      int ease_pct = 100 - (over * (100 - floor_pct) / 220);
      int lim = us_pace * ease_pct / 100;
      if (lim < target_spd) target_spd = lim;
    } else if (delta < tail_lim){
      int lag = fx_min(tail_lim - delta, 240);
      int cap_pct = on_last_lap ? 116 : 112;
      int push_pct = 100 + lag * (cap_pct - 100) / 240;
      int catch_spd = fx_max(anchor, fx_max(us_pace, me.bird.speed)) * push_pct / 100;
      if (catch_spd > target_spd) target_spd = catch_spd;
    }
  }

  /* Personality bursts & active abilities:
   * - Wild Kestrel (id=2) pops frequent boosts; trailing rivals overtake the leader with slipstream bursts!
   * - Blockers (Sparrow/Tern) drop Plasma Mines when ahead of us; trailing rivals fire Seekers at P1/P2! */
  if (rc->action_cd > 0) rc->action_cd = fx_max(0, rc->action_cd - 7);
  else if (!rc->done && !finished){
    if (rc->id == 1 && on_last_lap && rc->form >= 0 && delta > -110 && delta < 40){
      /* Ace Swallow challenges fiercely for P1 on the final lap when on hot form! */
      rc->boost = PER_BEAT(3200);
      rc->boost_beats = 76;
      rc->action_cd = 170 + (int)fx_random(&rc->rng, 90);
    } else if (rc->id == 2 && delta > -140 && delta < 120){
      rc->boost = PER_BEAT(3400);
      rc->boost_beats = 68;
      rc->action_cd = 210 + (int)fx_random(&rc->rng, 140);
    } else if (delta < -10 && delta > -110 && place_of(0) <= 2 && fx_random(&rc->rng, 3) == 0){
      /* Slipstream overtake surge past the leader! */
      rc->boost = PER_BEAT(3000);
      rc->boost_beats = 62;
      rc->action_cd = 240 + (int)fx_random(&rc->rng, 140);
    } else if ((rc->id == 3 || rc->id == 5) && delta > 20 && delta < 90 && fx_random(&rc->rng, 4) == 0){
      drop_plasma_mine(rc->id, rc->x, rc->y, rc->z, rc->yaw);
      rc->action_cd = 320 + (int)fx_random(&rc->rng, 180);
    } else if (!foe_seeker.active && foe_seeker_cd == 0 && place_of(0) <= 2 && delta < -25 && delta > -180){
      /* Danger for the leader: rival behind fires a Seeker Pulse with cockpit warning! */
      foe_seeker.active = 1;
      foe_seeker.owner = rc->id;
      foe_seeker.target = 0;
      foe_seeker.x = rc->x;
      foe_seeker.y = rc->y;
      foe_seeker.z = rc->z;
      foe_seeker.life = 150;
      foe_seeker_cd = 420 + (int)fx_random(&rc->rng, 240);
      seeker_eta = 150;
      audio_effect(SFX_MISSILE_LAUNCH, 220);
      rc->action_cd = 300;
    }
  }

  if (rc->boost_beats > 0 && !eased_ahead) target_spd += rc->boost;
  if (rc->slip_beats) target_spd = target_spd * 91 / 100;
  if (rc->sling_hit) target_spd = target_spd * 82 / 100;
  target_spd -= BYDIR(PER_BEAT(1500), fx_sin(rc->climb));
  if (rc->done) target_spd = base_spd * 75 / 100;
  rc->speed = ease(rc->speed, fx_clamp(target_spd, PER_BEAT(4400), PER_BEAT(17800)), 96);

  /* Cache velocity vector so rival_move() needs zero trig per beat. */
  int c = fx_cos(rc->climb);
  rc->vx = BYDIR(rc->speed, fx_cos(rc->yaw) * c >> 14);
  rc->vy = BYDIR(rc->speed, fx_sin(rc->yaw) * c >> 14);
  rc->vz = BYDIR(rc->speed, fx_sin(rc->climb));

  /* Rival-vs-rival & rival-vs-player close-quarters bump with sparks & radio taunt! */
  for (int j = 0; j < RACE_PLANES; ++j){
    if (j == rc->id) continue;
    int dx = (rc->x - racers[j].x) >> 16;
    int dy = (rc->y - racers[j].y) >> 16;
    if (fx_abs(dx) > 14 || fx_abs(dy) > 14) continue;
    int dz = fx_abs((rc->z - racers[j].z) >> 16);
    if (dz < 10 && dx * dx + dy * dy < 144){
      rc->x += M(dx >= 0 ? 3 : -3);
      rc->y += M(dy >= 0 ? 3 : -3);
      spark_burst(rc->x, rc->y, rc->z, PER_BEAT(1400), 8, 22, 70, 0x4FF, SPARK_LIGHT);
      if (j == 0){
        me.shake = fx_max(me.shake, 75);
        rival_taunt(rc->id);
      }
      break;
    }
  }

  update_progress(rc);
}

/* Lightweight per-beat motion integration for all 7 rivals (zero trig, zero sqrt, zero bicubic splines). */
static void rival_move(struct Racer* rc){
  rc->x += rc->vx;
  rc->y += rc->vy;
  rc->z += rc->vz;
  if (!rc->done) rc->progress += (rc->speed + 32768) >> 16;
  int g = rc->gate;
  int floor = (gates[g].flags & GATE_UNDER) ? fast_ground(rc->x, rc->y) + M(6) : fast_surface(rc->x, rc->y) + M(4);
  if (rc->z < floor) rc->z = floor;

  if (rc->boost_beats > 0){
    --rc->boost_beats;
    rc->boost -= rc->boost / 48;
    if ((g_ticks & 3) == (rc->id & 3))
      spark_new(rc->x, rc->y, rc->z, -rc->vx >> 2, -rc->vy >> 2, 0, 14, 65, g_rivals[rc->id - 1].colour, SPARK_LIGHT);
  }
  if (rc->drift_spark && (g_ticks & 3) == (rc->id & 3)){
    static short dcol[4] = {0xFFF, 0xF82, 0x28F, 0xE4D};
    spark_new(rc->x, rc->y, rc->z - M(1), spark_about(7000), spark_about(7000), 4000, 18, 60, dcol[rc->drift_spark], SPARK_LIGHT);
  }
  if (rc->sling_hit > 0) --rc->sling_hit;
  if (rc->shield > 0) --rc->shield;
  if (boost_cool[rc->id] > 0) --boost_cool[rc->id];

  /* Caldera lava slows rivals who dip too close to glowing magma pools. */
  if (g_courses[cur_course].biome == BIOME_CALDERA && (g_ticks & 3) == (rc->id & 3)){
    int at = land_at(rc->x >> CELL_SHIFT, rc->y >> CELL_SHIFT);
    if (g_water[at] && rc->z - floor < M(4)){
      rc->speed = rc->speed * 88 / 100;
      rc->z = floor + M(5);
      spark_new(rc->x, rc->y, rc->z - M(2), spark_about(7000), spark_about(7000), 5000, 20, 100, 0x16F, SPARK_LIGHT);
    }
  }

  /* Fast squared-distance gate clearance (+ wide forward-plane fallback so rivals never miss a gate). */
  int dx = (rc->x - M(gates[g].x)) >> 16;
  int dy = (rc->y - M(gates[g].y)) >> 16;
  int cap = gates[g].hw + 28;
  int hit = 0;
  if (fx_abs(dx) < cap && fx_abs(dy) < cap && dx * dx + dy * dy < cap * cap) hit = 1;
  else {
    int wide = gates[g].hw + 60;
    if (fx_abs(dx) < wide && fx_abs(dy) < wide){
      int gyaw = sp_yaw[gate_sp[g]];
      int along = (dx * fx_cos(gyaw) + dy * fx_sin(gyaw)) >> 14;
      if (along >= 0 && along < 40) hit = 1;
    }
  }
  if (hit){
    if ((gates[g].flags & GATE_BOOST) && !boost_cool[rc->id]){
      rc->boost = PER_BEAT(3800);
      rc->boost_beats = 86;
      boost_cool[rc->id] = 60;
    }
    if (gates[g].flags & GATE_PICKUP){
      /* Rivals visibly pop a pickup cube as they fly through the row! */
      for (int r = 0; r < pick_rows; ++r){
        if (pick_gate[r] == g){
          int k = rc->id & 3;
          if (!pick_cd[r][k]){
            pick_cd[r][k] = 200;
            if ((rc->id & 1) && !rc->boost_beats){ rc->boost = PER_BEAT(2400); rc->boost_beats = 55; }
          }
          break;
        }
      }
    }
    rc->sp_idx = gate_sp[g];
    ++rc->gate;
    if (rc->gate >= ngates){
      rc->gate = 0;
    } else if (rc->gate == 1 && !rc->done){
      ++rc->lap;
      if (rc->lap >= cur_laps) rc->done = race_beat_n;
    }
    update_progress(rc);
  }
}

/* Compute final standings & cup points when the player completes all laps. */
static void finish_race(void){
  finished = 1;
  our_finish_wait = 240;
  audio_warn(0);
  sort_standings();
  last_result.cup = cur_cup;
  last_result.course = cur_course - cur_cup * RACE_PER_CUP;
  last_result.speed_class = cur_class;
  last_result.trial = cur_trial;
  last_result.total_beats = race_beat_n;
  last_result.best_lap = best_lap_beats ? best_lap_beats : race_beat_n;
  last_result.place = place_of(0);
  last_result.points = cup_points[fx_clamp(last_result.place - 1, 0, RACE_PLANES - 1)];
  last_result.new_record = 0;
  int n = cur_trial ? 1 : RACE_PLANES;
  for (int i = 0; i < RACE_PLANES; ++i){
    int id = i < n ? standings[i] : i;
    last_result.order[i] = id;
    last_result.pts[i] = cup_points[i];
    if (i < n && racers[id].done) last_result.times[i] = racers[id].done;
    else {
      int rem = fx_max(0, cur_laps * lap_len - racers[id].progress);
      last_result.times[i] = race_beat_n + rem * 60 / fx_max(us_pace * 60 >> 16, 45);
    }
  }
  if (!st.lap[cur_course] || last_result.best_lap < st.lap[cur_course]){
    st.lap[cur_course] = last_result.best_lap;
    g_keep = 1;
  }
  if (!st.time[cur_course] || last_result.total_beats < st.time[cur_course]){
    st.time[cur_course] = last_result.total_beats;
    g_keep = 1;
  }
  if (cur_trial && (ghost_course != cur_course || !ghost_best_beats || race_beat_n < ghost_best_beats)){
    ghost_course = cur_course;
    ghost_best_beats = race_beat_n;
    ghost_best_n = ghost_rec_n;
    for (int i = 0; i < ghost_rec_n; ++i) ghost_best[i] = ghost_rec[i];
    last_result.new_record = 1;
  }
  audio_race_lap(0);
  audio_effect(last_result.place == 1 ? SFX_FIRST_PLACE : last_result.place <= 3 ? SFX_RACE_WIN : SFX_RACE_GATE, 245);
  audio_effect(SFX_CHEER, last_result.place == 1 ? 245 : 175);
  for (int k = 0; k < 36; ++k)
    spark_new(me.bird.x + spark_about(M(26)), me.bird.y + spark_about(M(26)), me.bird.z + M(4) + spark_random(M(16)),
              spark_about(7000), spark_about(7000), 2200 + spark_random(4500), 80 + spark_random(40), 85,
              (k & 1) ? 0x6FF : 0xFFF, SPARK_FLOAT);
}

/* 1 once we have crossed the line for the last time; `out` may be NULL. */
int race_over(struct RaceResult* out){
  if (!finished) return 0;
  if (out) *out = last_result;
  return 1;
}

/* Sync both g_race_hud and struct Hud (route minimap is pre-filled once in start_mode). */
static void update_hud(void){
  int p = place_of(0);
  g_race_hud.active = active;
  g_race_hud.countdown = countdown;
  g_race_hud.go_flash = go_flash;
  g_race_hud.place = p;
  g_race_hud.lap = fx_min(racers[0].lap + 1, cur_laps);
  g_race_hud.laps = cur_laps;
  g_race_hud.beat = race_beat_n;
  g_race_hud.lap_beat = race_beat_n - lap_start_beat;
  g_race_hud.best_lap = best_lap_beats;
  g_race_hud.speed_kmh = (me.bird.speed * 60 >> 16) * 36 / 10;
  g_race_hud.drift_level = drift_level;
  g_race_hud.drift_charge = fx_min(drift_beats * 256 / 145, 256);
  g_race_hud.slip = slip_charge;
  g_race_hud.pickup = our_pickup;
  g_race_hud.shield = our_shield;
  g_race_hud.wrong_way = our_wrong_way;
  int at[5];
  if (race_next_gate(at)) for (int i = 0; i < 3; ++i) g_race_hud.next[i] = at[i];
  g_race_hud.over = finished;
  g_race_hud.shout = ann_beats > 0 ? ann_text : NULL;
  g_race_hud.shout_beats = ann_beats;
  g_race_hud.shout_colour = ann_col;
  g_race_hud.taunt = taunt_beats > 0 ? taunt_text : NULL;
  g_race_hud.taunt_who = taunt_who;
  g_race_hud.seeker = foe_seeker.active ? fx_max(seeker_eta, 1) : 0;
  g_race_hud.split = lap_split;
  g_race_hud.split_beats = lap_split_beats;
  g_race_hud.final_lap = final_lap_beats;
  g_race_hud.gap_ahead = 0;
  g_race_hud.gap_behind = 0;
  if (active && !cur_trial && !countdown){
    /* In seconds at the speed of the class: our own changes too much from one bend to the next. */
    int pos = p - 1;
    int spd = fx_max(class_cruise() * 60 >> 16, 40);
    if (pos > 0){
      struct Racer* ahead = &racers[standings[pos - 1]];
      g_race_hud.ahead = ahead->id;
      g_race_hud.gap_ahead = ahead->done
                               ? fx_max(1, race_beat_n - ahead->done)
                               : fx_max(0, ahead->progress - racers[0].progress) * 60 / spd;
    }
    if (pos + 1 < RACE_PLANES){
      struct Racer* behind = &racers[standings[pos + 1]];
      g_race_hud.behind = behind->id;
      g_race_hud.gap_behind = fx_max(0, racers[0].progress - behind->progress) * 60 / spd;
    }
  }

  hud.race = active;
  if (!active) return;
  hud.place = p;
  hud.racers = cur_trial ? 1 : RACE_PLANES;
  hud.lap = g_race_hud.lap;
  hud.laps = cur_laps;
  hud.time = race_beat_n;
  hud.best = best_lap_beats;
  hud.drift = g_race_hud.drift_charge;
  hud.pickup = our_pickup != PICK_NONE ? race_pickup_name(our_pickup) : NULL;
  for (int i = 0; i < hud.racers && i < HUD_RACERS; ++i){
    hud.pilot[i][0] = racers[i].x >> 16;
    hud.pilot[i][1] = racers[i].y >> 16;
  }
}

/* One beat of everybody in the race. It comes after our own plane has moved, and corrects its speed, grip and bank. */
void race_beat(struct Input* in){
  if (!active){
    g_race_hud.active = 0;
    return;
  }
  struct Bird* b = &me.bird;
  /* Races never kill/teleport the player to a flag; knocked hits cost at most ~1.2 s. */
  g_target[TARGET_ME].hull = 100;
  me.hull = 100;
  if (b->bump == 2){
    b->speed = fx_max(b->speed, class_cruise() * 82 / 100);
    b->extra >>= 1;
  }

  /* 3-2-1-GO starting grid countdown: hold planes poised on the grid. */
  if (countdown > 0){
    if (countdown == 120 || countdown == 80 || countdown == 40) audio_effect(SFX_COUNT_321, 235);
    --countdown;
    b->x = racers[0].x;
    b->y = racers[0].y;
    b->z = racers[0].z;
    b->yaw = racers[0].yaw;
    b->climb = 0;
    b->bank = 0;
    b->turning = 0;
    b->extra = 0;
    b->grip = 256;
    b->speed = class_cruise() * 3 / 4;
    if (gates[0].flags & GATE_UNDER){
      int lvl = fast_surface(b->x, b->y);
      b->under = lvl > b->z ? lvl - b->z : 0;
    }
    if (countdown == 0){
      go_flash = 60;
      audio_effect(SFX_COUNT_GO, 245);
      add_player_boost(PER_BEAT(2400), 42);
      int spd0 = class_cruise() * 9 / 10;
      int fx0 = fx_cos(sp_yaw[0]), fy0 = fx_sin(sp_yaw[0]);
      for (int i = 1; i < RACE_PLANES; ++i){
        racers[i].speed = spd0;
        racers[i].vx = BYDIR(spd0, fx0);
        racers[i].vy = BYDIR(spd0, fy0);
        racers[i].vz = 0;
      }
    }
    update_hud();
    return;
  }

  if (go_flash > 0) --go_flash;
  if (ann_beats > 0) --ann_beats;
  if (taunt_beats > 0) --taunt_beats;
  if (lap_split_beats > 0) --lap_split_beats;
  if (final_lap_beats > 0) --final_lap_beats;
  if (lava_cd > 0) --lava_cd;
  if (lead_cd > 0) --lead_cd;
  if (taunt_cd > 0) --taunt_cd;
  if (foe_seeker_cd > 0) --foe_seeker_cd;
  if (race_waves_on){
    waves_beat();
  }
  if (our_shield > 0){ --our_shield; racers[0].shield = our_shield; }
  if (boost_cool[0] > 0) --boost_cool[0];

  if (!finished){
    ++race_beat_n;
    /* Smoothly track player's actual forward course-progress pace every 30 beats (0.5 s). */
    if ((race_beat_n % 30) == 0){
      int dp = racers[0].progress - prev_us_prog;
      prev_us_prog = racers[0].progress;
      int prog_spd = (dp << 16) / 30;
      int clamped = fx_clamp(prog_spd, class_cruise() * 48 / 100, class_cruise() * 145 / 100);
      us_pace = ease(us_pace, clamped, 64);
    }
  } else if (our_finish_wait > 0) --our_finish_wait;

  /* ---- 1. Wing Drift (Brake + Left/Right turn) -> 3 levels of sparks ---- */
  int brake = in ? ((in->held & IN_BRAKE) != 0) : 0;
  int steer = in ? ((in->held & IN_RIGHT ? 1 : 0) - (in->held & IN_LEFT ? 1 : 0)) : 0;
  if (brake && (steer != 0 || drift_dir != 0) && !finished){
    if (!drift_dir) drift_dir = steer;
    b->slides = CRUISE * DRIFT_KEEPS / 100;
    b->grip = steer == drift_dir ? 365 : steer == 0 ? 300 : 195;
    if (steer == 0) b->yaw = (b->yaw - 48 * drift_dir) & ANGLE_MASK;
    b->bank = ease(b->bank, drift_dir * DEGREES(68), 26);
    drift_beats += (steer == drift_dir ? 2 : 1);
    int new_lvl = drift_beats >= 142 ? 3 : drift_beats >= 84 ? 2 : drift_beats >= 36 ? 1 : 0;
    if (new_lvl > drift_level){
      drift_level = new_lvl;
      audio_effect(new_lvl == 3 ? SFX_FOUND_SMALL : SFX_MENU_MOVE, 200);
    }
    if (drift_level > 0 && (g_ticks & 1) == 0){
      static short spark_col[4] = {0xFFF, 0xF82, 0x28F, 0xE4D};
      int sx = fx_sin(b->yaw), sy = -fx_cos(b->yaw);
      for (int side = -1; side <= 1; side += 2)
        spark_new(b->x + BYDIR(M(7) * side, sx), b->y + BYDIR(M(7) * side, sy), b->z - M(1),
                  spark_about(10000), spark_about(10000), spark_random(8000),
                  22 + drift_level * 6, 55 + drift_level * 18, spark_col[drift_level], SPARK_LIGHT);
    }
  } else {
    b->grip = 256;
    b->slides = 0;
    if (drift_dir != 0){
      if (drift_level == 1) add_player_boost(PER_BEAT(1600), 38);
      else if (drift_level == 2) add_player_boost(PER_BEAT(2600), 60);
      else if (drift_level == 3){
        add_player_boost(PER_BEAT(3800), 88);
        announce("ULTRA DRIFT!", 0xE5F, 65);
      }
      if (drift_level > 0){
        audio_effect(SFX_BREATH, 180 + drift_level * 22);
        me.shake = fx_max(me.shake, drift_level * 45);
      }
      drift_dir = 0;
      drift_beats = 0;
      drift_level = 0;
    }
  }

  /* ---- 2. Slipstream behind rivals (stronger, wider wakes when trailing in P5..P8!) ---- */
  int my_p = place_of(0);
  int trailing = my_p >= 5;
  slip_target = NONE;
  if (!cur_trial && !finished){
    int fx = fx_cos(b->yaw), fy = fx_sin(b->yaw);
    int best_d = trailing ? 180 : 145;
    int max_lat = trailing ? 24 : 18;
    for (int i = 1; i < RACE_PLANES; ++i){
      int dx = (racers[i].x - b->x) >> 16;
      int dy = (racers[i].y - b->y) >> 16;
      if (fx_abs(dx) > best_d || fx_abs(dy) > best_d) continue;
      int dz = fx_abs((racers[i].z - b->z) >> 16);
      if (dz >= 16) continue;
      int ahead = (dx * fx + dy * fy) >> 14;
      int lat = fx_abs((dx * fy - dy * fx) >> 14);
      if (ahead > 14 && ahead < best_d && lat < max_lat){
        best_d = ahead;
        slip_target = i;
      }
    }
  }
  if (slip_target != NONE){
    slip_charge = fx_min(slip_charge + (trailing ? 7 : 5), 256);
    if (slip_charge >= 180) slip_sling = trailing ? 80 : 64;
  } else {
    slip_charge = fx_max(slip_charge - 6, 0);
  }
  if (slip_sling > 0) --slip_sling;

  /* ---- 3. Arcade speed extras via Bird.extra + Caldera lava heat ---- */
  if (in && (in->pressed & IN_DROP) && !finished) fire_pickup();
  if (!finished){
    int extra_want = 0;
    if (b->above < M(18)) extra_want += PER_BEAT(1000) * (18 - (b->above >> 16)) / 18;
    if (slip_charge > 20) extra_want += PER_BEAT(trailing ? 1800 : 1200) * slip_charge / 256;
    else if (slip_sling > 0) extra_want += PER_BEAT(trailing ? 2300 : 1600);
    if (our_boost_beats > 0){
      --our_boost_beats;
      extra_want += our_boost;
      if (our_boost_beats < 24) our_boost = our_boost * 23 / 24;
    } else our_boost = 0;
    if (extra_want > 0) apply_player_extra(extra_want);
  }
  if (g_courses[cur_course].biome == BIOME_CALDERA && !finished){
    int at = land_at(b->x >> CELL_SHIFT, b->y >> CELL_SHIFT);
    if (g_water[at] && b->above < M(4) && !lava_cd){
      lava_cd = 48;
      if (!our_shield){
        b->speed = fx_max(b->speed * 84 / 100, class_cruise() * 82 / 100);
        b->extra >>= 1;
        b->z += M(4);
        me.stung = 190;
        me.shake = 140;
        announce("LAVA HEAT!", 0x26F, 65);
      }
      spark_burst(b->x, b->y, b->z - M(2), PER_BEAT(2000), 16, 40, 140, 0x16F, SPARK_LIGHT);
      audio_effect(SFX_WALL_BREAK, 210);
    }
  }
  if (b->speed > PER_BEAT(7800) && b->above < M(22) && (g_ticks & 3) == 0){
    int sx = fx_sin(b->yaw), sy = -fx_cos(b->yaw);
    int side = (g_ticks & 4) ? 1 : -1;
    spark_new(b->x + BYDIR(M(45), fx_cos(b->yaw)) + BYDIR(M(10 + spark_random(14)) * side, sx),
              b->y + BYDIR(M(45), fx_sin(b->yaw)) + BYDIR(M(10 + spark_random(14)) * side, sy),
              b->z - M(2) + spark_about(M(4)),
              -BYDIR(b->speed >> 1, fx_cos(b->yaw)), -BYDIR(b->speed >> 1, fx_sin(b->yaw)), 0,
              14, 40, 0xEFF, SPARK_LIGHT);
  }

  /* ---- 4. Update Seekers (ours & incoming leader danger!), Plasma Mines, and Rocket Pods ---- */
  if (sling.active){
    if (--sling.life <= 0) sling.active = 0;
    else {
      struct Racer* tg = &racers[sling.target];
      int dx = (tg->x - sling.x) >> 8, dy = (tg->y - sling.y) >> 8, dz = (tg->z - sling.z) >> 8;
      int d = fx_max(fx_near_hypot(fx_near_hypot(dx, dy), dz), 1);
      int spd = PER_BEAT(18500) >> 8;
      sling.x += dx * spd / d * 256;
      sling.y += dy * spd / d * 256;
      sling.z += dz * spd / d * 256;
      if ((g_ticks & 1) == 0)
        spark_new(sling.x, sling.y, sling.z, spark_about(5000), spark_about(5000), 4000, 20, 110, 0x4EF, SPARK_LIGHT);
      if (d < 16 * 256){
        sling.active = 0;
        if (!tg->shield){
          tg->sling_hit = 48;
          announce("SEEKER HIT!", 0x5F6, 65);
          fx_burst(BLAST_SMALL, tg->x, tg->y, tg->z, 0, 0, 0);
          audio_effect(SFX_BLAST_SMALL, 210);
        }
      }
    }
  }

  if (foe_seeker.active){
    if (--foe_seeker.life <= 0 || finished){
      foe_seeker.active = 0;
      audio_warn(0);
    } else if (b->rolling){
      /* Clean barrel roll dodges the incoming seeker! */
      foe_seeker.active = 0;
      audio_warn(0);
      announce("SEEKER EVADED!", 0x5F6, 60);
      spark_burst(foe_seeker.x, foe_seeker.y, foe_seeker.z, PER_BEAT(1600), 12, 30, 90, 0x5F6, SPARK_LIGHT);
    } else {
      int dx = (b->x - foe_seeker.x) >> 8, dy = (b->y - foe_seeker.y) >> 8, dz = (b->z - foe_seeker.z) >> 8;
      int d = fx_max(fx_near_hypot(fx_near_hypot(dx, dy), dz), 1);
      int spd = PER_BEAT(17800) >> 8;
      seeker_eta = d / fx_max(spd, 1);
      foe_seeker.x += dx * spd / d * 256;
      foe_seeker.y += dy * spd / d * 256;
      foe_seeker.z += dz * spd / d * 256;
      audio_warn(fx_clamp(256 - (d >> 8), 80, 255));
      if ((g_ticks & 1) == 0)
        spark_new(foe_seeker.x, foe_seeker.y, foe_seeker.z, spark_about(4000), spark_about(4000), 3000, 18, 120, 0x24F, SPARK_LIGHT);
      if (d < 15 * 256){
        foe_seeker.active = 0;
        audio_warn(0);
        fx_burst(BLAST_SMALL, b->x, b->y, b->z, 0, 0, 0);
        audio_effect(SFX_BLAST_SMALL, 220);
        if (!our_shield){
          b->speed = fx_max(b->speed * 86 / 100, class_cruise() * 82 / 100);
          b->extra >>= 1;
          me.shake = 140;
          me.stung = 160;
          announce("SEEKER IMPACT!", 0x24F, 60);
        }
      }
    }
  } else {
    audio_warn(0);
  }

  /* Hovering Plasma Mines (Manhattan reject first; craters only dry ground so lava never wakes water_beat). */
  int nplanes = cur_trial ? 1 : RACE_PLANES;
  for (int i = 0; i < MINES_MAX; ++i){
    struct RaceMine* m = &mines[i];
    if (!m->active) continue;
    if (m->arm > 0){ --m->arm; continue; }
    for (int r = 0; r < nplanes; ++r){
      struct Racer* rc = &racers[r];
      int dx = (rc->x - m->x) >> 16, dy = (rc->y - m->y) >> 16;
      if (fx_abs(dx) >= 26 || fx_abs(dy) >= 26) continue;
      int dz = (rc->z - m->z) >> 16;
      if (fx_abs(dz) < 22 && dx * dx + dy * dy + dz * dz < 26 * 26){
        m->active = 0;
        fx_burst(BLAST_MEDIUM, m->x, m->y, m->z, 0, 0, 0);
        audio_effect(SFX_BLAST_MED, 235);
        int mat = land_at(m->x >> CELL_SHIFT, m->y >> CELL_SHIFT);
        if (!g_water[mat] && m->z - fast_surface(m->x, m->y) < M(42)){
          forge_lump(m->x, m->y, LOAD_BASE, PER_BEAT(8000));
          land_dirty_flag = 1;
        }
        if (r == 0){
          if (!our_shield){
            b->speed = fx_max(b->speed * 84 / 100, class_cruise() * 82 / 100);
            b->extra >>= 1;
            me.shake = 150;
            me.stung = 160;
            announce("MINE BLAST!", 0x26F, 65);
          }
        } else if (!rc->shield){
          rc->sling_hit = 48;
          if (m->owner == 0) announce("MINE HIT!", 0x5F6, 65);
        }
        break;
      }
    }
  }

  /* Unguided Rocket Pod salvos. */
  for (int i = 0; i < ROCKETS_MAX; ++i){
    struct RaceRocket* rk = &rockets[i];
    if (!rk->active) continue;
    rk->x += rk->vx;
    rk->y += rk->vy;
    rk->z += rk->vz;
    fx_tracer(rk->x, rk->y, rk->z, rk->vx, rk->vy, rk->vz, 0);
    if (--rk->life <= 0){ rk->active = 0; continue; }
    if (rk->z <= fast_surface(rk->x, rk->y) + M(2)){
      rk->active = 0;
      fx_burst(BLAST_SMALL, rk->x, rk->y, rk->z + M(2), 0, 0, 0);
      int rat = land_at(rk->x >> CELL_SHIFT, rk->y >> CELL_SHIFT);
      if (!g_water[rat]){
        forge_lump(rk->x, rk->y, LOAD_BASE / 2, PER_BEAT(12000));
        land_dirty_flag = 1;
      }
      audio_effect(SFX_BLAST_SMALL, 185);
      continue;
    }
    for (int r = 1; r < nplanes; ++r){
      struct Racer* rc = &racers[r];
      int dx = (rc->x - rk->x) >> 16, dy = (rc->y - rk->y) >> 16;
      if (fx_abs(dx) >= 18 || fx_abs(dy) >= 18) continue;
      int dz = (rc->z - rk->z) >> 16;
      if (fx_abs(dz) < 16 && dx * dx + dy * dy + dz * dz < 18 * 18){
        rk->active = 0;
        fx_burst(BLAST_SMALL, rk->x, rk->y, rk->z, 0, 0, 0);
        audio_effect(SFX_BLAST_SMALL, 220);
        if (!rc->shield){
          rc->sling_hit = 44;
          if (rk->owner == 0) announce("ROCKET HIT!", 0x5F6, 65);
        }
        break;
      }
    }
  }

  /* ---- 5. Sync player slot 0, check gates, boost rings, and pickup cubes ---- */
  racers[0].x = b->x;
  racers[0].y = b->y;
  racers[0].z = b->z;
  racers[0].speed = b->speed;
  racers[0].yaw = b->yaw;
  racers[0].climb = b->climb;
  racers[0].bank = b->bank;

  if (!finished){
    int g = racers[0].gate;
    int gx = M(gates[g].x), gy = M(gates[g].y), gz = gate_gz[g] + swell(gx, gy);
    int gyaw = sp_yaw[gate_sp[g]];
    int dx = b->x - gx, dy = b->y - gy;
    int fx = fx_cos(gyaw), fy = fx_sin(gyaw);
    int along = BYDIR(dx, fx) + BYDIR(dy, fy);
    int across = BYDIR(dx, fy) - BYDIR(dy, fx);
    int dz = b->z - gz;
    int hw = gates[g].hw;
    int z_ok = (gates[g].flags & (GATE_ABS | GATE_UNDER)) ? fx_abs(dz) <= M(hw + 14) : (dz >= -M(18) && dz <= M(66));
    if (fx_abs(fx_turn(b->yaw, fx_atan2(gy - b->y, gx - b->x))) > DEGREES(120)) ++wrong_way_beats;
    else wrong_way_beats = 0;
    our_wrong_way = wrong_way_beats >= 120;

    if (our_prev_gate != g){
      our_prev_gate = g;
      our_prev_along = along;
    }
    int crossed = (our_prev_along <= M(12) && along >= -M(12)) || fx_abs(along) <= M(24);
    int through = crossed && z_ok && fx_abs(across) <= M(hw + 18);
    /* Past it on the outside, or over it: that counts as well, for nobody turns round in a race, but it costs more than any
     * short cut brings. Only whoever has left the course altogether has to come back. */
    int missed = !through && our_prev_along <= M(MISSED_AFTER) && along > M(MISSED_AFTER) && along < M(MISSED_AFTER + 100) && fx_abs(across) <= M(hw * 3 + 70);
    if (missed){
      announce("GATE MISSED", 0x24F, 80);
      our_boost_beats = 0;
      b->extra = 0;
      b->speed = class_cruise() * 55 / 100;
      b->boost = fx_max(b->boost - 90, 0);
      me.shake = 90;
      audio_effect(SFX_BLAST_SMALL, 160);
    }
    if (through || missed){
      if (through && (gates[g].flags & GATE_BOOST) && !boost_cool[0]){
        add_player_boost(PER_BEAT(2800), 75);
        b->boost = fx_min(b->boost + 90, BOOST_MOST);
        boost_cool[0] = 45;
        audio_effect(SFX_BREATH, 230);
        spark_burst(gx, gy, gz + M(12), PER_BEAT(2400), 18, 40, 110, 0xFF6, SPARK_LIGHT);
      }
      if (through) audio_effect(SFX_RACE_GATE, 225);
      our_prev_gate = NONE;
      if (g == 0){
        int lap_t = race_beat_n - lap_start_beat;
        int prev_best = best_lap_beats ? best_lap_beats : st.lap[cur_course];
        if (prev_best > 0){
          lap_split = lap_t - prev_best;
          lap_split_beats = 150;
        }
        if (!best_lap_beats || lap_t < best_lap_beats) best_lap_beats = lap_t;
        lap_start_beat = race_beat_n;
        ++racers[0].lap;
        if (racers[0].lap >= cur_laps){
          racers[0].done = race_beat_n;
          finish_race();
        } else {
          racers[0].gate = 1;
          if (racers[0].lap == cur_laps - 1){
            audio_race_lap(1);
            audio_effect(SFX_LAST_LAP, 240);
            final_lap_beats = 120;
            announce("FINAL LAP!", 0x4FF, 120);
          } else {
            audio_effect(SFX_FLAG_BELL, 230);
          }
        }
      } else {
        racers[0].gate = (g + 1) % ngates;
      }
    }
    our_prev_along = along;

    /* Check pickup cube rows (fast Manhattan cull skips distant rows). */
    for (int r = 0; r < pick_rows; ++r){
      int pg = pick_gate[r];
      int px0 = M(gates[pg].x), py0 = M(gates[pg].y);
      int any_cd = 0;
      for (int k = 0; k < PICK_ORBS; ++k) if (pick_cd[r][k] > 0){ --pick_cd[r][k]; any_cd = 1; }
      (void)any_cd;
      if (our_pickup != PICK_NONE) continue;
      if (fx_abs((px0 - b->x) >> 16) > 100 || fx_abs((py0 - b->y) >> 16) > 100) continue;
      int pz0 = gate_gz[pg] + M(6) + swell(px0, py0);
      int pyaw = sp_yaw[gate_sp[pg]];
      int sx = fx_sin(pyaw), sy = -fx_cos(pyaw);
      for (int k = 0; k < PICK_ORBS; ++k){
        if (pick_cd[r][k] > 0) continue;
        int off = (k * 2 - (PICK_ORBS - 1)) * gates[pg].hw / PICK_ORBS;
        int ox = px0 + BYDIR(M(off), sx), oy = py0 + BYDIR(M(off), sy);
        int ddx = (ox - b->x) >> 16, ddy = (oy - b->y) >> 16, ddz = (pz0 - b->z) >> 16;
        if (ddx * ddx + ddy * ddy + ddz * ddz < 20 * 20){
          pick_cd[r][k] = 220;
          our_pickup = roll_pickup(my_p, &racers[0].rng);
          audio_effect(SFX_FOUND_SMALL, 235);
          spark_burst(ox, oy, pz0, PER_BEAT(1600), 12, 34, 95, 0x6FF, SPARK_LIGHT);
          break;
        }
      }
    }
  }
  update_progress(&racers[0]);

  if (cur_trial && !finished && (race_beat_n % GHOST_STEP == 0) && ghost_rec_n < GHOST_MAX){
    struct GhostPt* gp = &ghost_rec[ghost_rec_n++];
    gp->x = (short)(b->x >> 16);
    gp->y = (short)(b->y >> 16);
    gp->z = (short)(b->z >> 16);
    gp->yaw = (short)b->yaw;
    gp->bank = (short)b->bank;
  }

  /* ---- 6. Staggered rival AI (1 thinks/beat, all 7 move/beat) + throttled Doppler audio ---- */
  if (!cur_trial){
    int thinker = (race_beat_n % RACE_RIVALS) + 1;
    rival_think(&racers[thinker]);
    for (int i = 1; i < RACE_PLANES; ++i) rival_move(&racers[i]);
  }
  {
    int eflags = ENG_RUNNING | ((b->pushing || our_boost_beats > 0) ? ENG_BOOST : 0) |
                 (b->braking ? ENG_BRAKE : 0) | (b->climb < -DEGREES(22) ? ENG_DIVE : 0) |
                 (b->rolling ? ENG_ROLL : 0) | (drift_level > 0 ? ENG_DRIFT : 0);
    int thr = (b->pushing || our_boost_beats > 0) ? 255 : b->braking ? 95 : 185;
    audio_engine(st.plane, b->speed * 6000 >> 16, thr, eflags);
    if ((race_beat_n & 3) == 0){
      int best_id[OTHER_SLOTS], best_d[OTHER_SLOTS];
      for (int s = 0; s < OTHER_SLOTS; ++s){ best_id[s] = NONE; best_d[s] = 600; }
      if (!cur_trial){
        for (int i = 1; i < RACE_PLANES; ++i){
          int d = fx_near_hypot((racers[i].x - b->x) >> 16, (racers[i].y - b->y) >> 16);
          if (d >= 600) continue;
          for (int s = 0; s < OTHER_SLOTS; ++s){
            if (d < best_d[s]){
              for (int k = OTHER_SLOTS - 1; k > s; --k){ best_d[k] = best_d[k - 1]; best_id[k] = best_id[k - 1]; }
              best_d[s] = d; best_id[s] = i;
              break;
            }
          }
        }
      }
      int pv_x = BYDIR(b->speed, fx_cos(b->yaw)), pv_y = BYDIR(b->speed, fx_sin(b->yaw));
      for (int s = 0; s < OTHER_SLOTS; ++s){
        int id = best_id[s];
        if (id == NONE){ audio_other(s, OTHER_NONE, 0, 0, 0, 0); continue; }
        struct Racer* rc = &racers[id];
        int dx = (rc->x - b->x) >> 16, dy = (rc->y - b->y) >> 16;
        int dist = fx_max(best_d[s], 1);
        int rel_x = (pv_x - rc->vx) * 6000 >> 16, rel_y = (pv_y - rc->vy) * 6000 >> 16;
        int approach = (rel_x * dx + rel_y * dy) / dist;
        int pan = fx_clamp(((dx * fx_sin(b->yaw) - dy * fx_cos(b->yaw)) >> 14) * 127 / dist, -127, 127);
        audio_other(s, OTHER_RACER, rc->speed * 6000 >> 16, best_d[s], approach, pan);
      }
    }
  }
  sort_standings();
  if (!cur_trial && !finished){
    /* As for the figure in the corner a new place has to last for a moment. */
    static int lasts;
    int now_p = place_of(0);
    if (now_p == prev_place) lasts = 0;
    else if (++lasts > 31){
      if (now_p == 1 && prev_place > 1 && !lead_cd){
        announce("TAKING THE LEAD!", 0x6FF, 80);
        lead_cd = 240;
      }
      prev_place = now_p;
      lasts = 0;
    }
  }
  update_hud();
}

/* ---- Drawing: precomputed glowing track rails, chevron walls, gates, boost rings, turning cubes ---- */

/* Lines of light are added to what is behind them, and on ice by day there is nothing left to add. There they are paint: thicker, in
 * a deep colour with a dark edge, violet for what is blue elsewhere, orange for what is yellow, magenta for white. */
static int painted;
static void line(struct Frame* f, int* a, int* b, int from, int to, int colour){
  if (!painted){
    stroke_add(f, a, b, from, to, colour, STROKE_LIGHT);
    return;
  }
  int red = colour & 15, green = colour >> 4 & 15, blue = colour >> 8 & 15;
  int ink = red + green + blue > 40 ? 0x60F : blue > red ? 0xC06 : 0x05F;
  stroke_add(f, a, b, from * 5 / 4, to * 5 / 4, ink, STROKE_COVERS);
}

/* Draw one gate as a thick glowing Sky League holographic light frame (+ double boost ring & start crowd). */
static void draw_gate_frame(struct Frame* f, int g, int rank){
  int gx = M(gates[g].x), gy = M(gates[g].y), gz = gate_gz[g] + swell(gx, gy);
  int far;
  if (!in_sight(f, gx, gy, gz + M(18), M(gates[g].hw + 32), &far) || far > M(2600)) return;
  int yaw = sp_yaw[gate_sp[g]];
  int sx = fx_sin(yaw), sy = -fx_cos(yaw);
  int hw = M(gates[g].hw);
  int is_abs = (gates[g].flags & (GATE_ABS | GATE_UNDER)) != 0;
  int z0 = is_abs ? gz - hw : gz - M(4);
  int z1 = is_abs ? gz + hw : gz + M(38);
  int is_start = (gates[g].flags & GATE_START) != 0;
  int is_boost = (gates[g].flags & GATE_BOOST) != 0;
  int col = is_start ? 0xFE4 : is_boost ? 0x5FF : rank == 0 ? 0xFFF : rank == 1 ? 0xFE6 : 0xA96;
  int thick = rank == 0 ? 300 : rank == 1 ? 220 : 130;

  int bl[3], tl[3], tr[3], br[3];
  bl[0] = gx - BYDIR(hw, sx); bl[1] = gy - BYDIR(hw, sy); bl[2] = z0;
  tl[0] = bl[0];              tl[1] = bl[1];              tl[2] = z1;
  br[0] = gx + BYDIR(hw, sx); br[1] = gy + BYDIR(hw, sy); br[2] = z0;
  tr[0] = br[0];              tr[1] = br[1];              tr[2] = z1;
  int lcol = (is_start || is_boost) ? col : (rank == 0 ? 0xFE2 : 0xEC4);
  int rcol = (is_start || is_boost) ? col : (rank == 0 ? 0x2AF : 0x38D);
  line(f, bl, tl, thick, thick, lcol);
  line(f, br, tr, thick, thick, rcol);
  line(f, tl, tr, thick, thick, is_start ? 0xFFF : col);
  if (is_start){
    int t2l[3], t2r[3], t3l[3], t3r[3];
    t2l[0] = tl[0]; t2l[1] = tl[1]; t2l[2] = z1 + M(6);
    t2r[0] = tr[0]; t2r[1] = tr[1]; t2r[2] = z1 + M(6);
    t3l[0] = tl[0]; t3l[1] = tl[1]; t3l[2] = z1 + M(12);
    t3r[0] = tr[0]; t3r[1] = tr[1]; t3r[2] = z1 + M(12);
    line(f, t2l, t2r, 150, 150, 0xFE2);
    line(f, t3l, t3r, 110, 110, ((g_beats / 8) & 1) ? 0x2AF : 0xFFF);
    if (far < M(1300)){
      static short crowd_col[4] = {0xFE2, 0xE4F, 0x2AF, 0xFFF};
      int fx = fx_cos(yaw), fy = fx_sin(yaw);
      for (int side = -1; side <= 1; side += 2){
        for (int row = 0; row < 2; ++row){
          for (int k = 0; k < 6; ++k){
            int cx = gx + BYDIR(hw + M(12 + row * 12), sx) * side + BYDIR(M((k - 2) * 14), fx);
            int cy = gy + BYDIR(hw + M(12 + row * 12), sy) * side + BYDIR(M((k - 2) * 14), fy);
            int cz = fx_max(fast_surface(cx, cy) + M(4 + row * 7), gz + M(row * 6));
            int twinkle = ((g_beats / 6 + k * 3 + row + side) & 3) == 0 ? 360 : 185;
            glow_add(f, cx, cy, cz, twinkle, crowd_col[(k + row + (side > 0)) & 3], GLOW_SPARK);
          }
        }
      }
    }
  }
  if (is_abs || is_boost) line(f, bl, br, thick, thick, col);
  if (rank <= 1 && !is_boost){
    int il[3], ir[3];
    il[0] = tl[0] + BYDIR(M(7), sx); il[1] = tl[1] + BYDIR(M(7), sy); il[2] = z1 - M(6);
    ir[0] = tr[0] - BYDIR(M(7), sx); ir[1] = tr[1] - BYDIR(M(7), sy); ir[2] = z1 - M(6);
    line(f, il, ir, rank == 0 ? 95 : 65, rank == 0 ? 95 : 65, 0xFE2);
  }
  glow_add(f, tl[0], tl[1], tl[2], rank == 0 ? 740 : 480, lcol, GLOW_ROUND);
  glow_add(f, tr[0], tr[1], tr[2], rank == 0 ? 740 : 480, rcol, GLOW_ROUND);

  if (is_boost){
    int outer_r = M(gates[g].hw * 3 / 4);
    int inner_r = M(gates[g].hw * 1 / 2);
    int mid_z = (z0 + z1) >> 1;
    int spin = g_beats * 750;
    int p0[3], p1[3], q0[3], q1[3];
    for (int k = 0; k <= 6; ++k){
      int a = spin + k * 65536 / 6;
      int b2 = -spin * 3 / 2 + k * 65536 / 6;
      int ca = fx_cos(a), sa = fx_sin(a), cb = fx_cos(b2), sb = fx_sin(b2);
      p1[0] = gx + BYDIR(BYDIR(outer_r, ca), sx);
      p1[1] = gy + BYDIR(BYDIR(outer_r, ca), sy);
      p1[2] = mid_z + BYDIR(outer_r, sa);
      q1[0] = gx + BYDIR(BYDIR(inner_r, cb), sx);
      q1[1] = gy + BYDIR(BYDIR(inner_r, cb), sy);
      q1[2] = mid_z + BYDIR(inner_r, sb);
      if (k){
        line(f, p0, p1, 165, 165, (k & 1) ? 0x3FF : 0xFE2);
        line(f, q0, q1, 105, 105, (k & 1) ? 0xFFF : 0x5FF);
      }
      p0[0] = p1[0]; p0[1] = p1[1]; p0[2] = p1[2];
      q0[0] = q1[0]; q0[1] = q1[1]; q0[2] = q1[2];
    }
    glow_add(f, gx, gy, mid_z, 520, 0x5FF, GLOW_SPARK);
  }
}

/* Draw the precomputed glowing course ribbon (zero terrain queries per frame!):
 * cyan-left / orange-right continuous edge rails with posts & forward pulses,
 * two-tier outer bend chevron walls, and turning 3D wireframe pickup light cubes. */
static void draw_course_guides(struct Frame* f){
  int start_i = racers[0].sp_idx;
  int pulse_head = (g_beats / 3) & 3;

  for (int step = 0; step < 12; ++step){
    int idx = (start_i + step) % SPLINE_N;
    int nxt = (idx + 1) % SPLINE_N;
    int is_pulse = ((idx - pulse_head) & 3) == 0;
    int far;
    int left = sp_lz[idx] + swell(sp_lx[idx], sp_ly[idx]), left_on = sp_lz[nxt] + swell(sp_lx[nxt], sp_ly[nxt]);
    int right = sp_rz[idx] + swell(sp_rx[idx], sp_ry[idx]), right_on = sp_rz[nxt] + swell(sp_rx[nxt], sp_ry[nxt]);

    /* Left edge (cyan) */
    if (in_sight(f, sp_lx[idx], sp_ly[idx], left + M(6), M(48), &far) && far < M(1400)){
      int p0[3], top0[3], top1[3];
      p0[0] = sp_lx[idx]; p0[1] = sp_ly[idx]; p0[2] = left;
      top0[0] = p0[0];    top0[1] = p0[1];    top0[2] = p0[2] + M(9);
      top1[0] = sp_lx[nxt]; top1[1] = sp_ly[nxt]; top1[2] = left_on + M(9);
      int col = is_pulse ? 0xFFF : 0xFE2;
      line(f, p0, top0, 115, 115, col);
      line(f, top0, top1, is_pulse ? 210 : 150, is_pulse ? 210 : 150, col);
      if (is_pulse || step < 5) glow_add(f, top0[0], top0[1], top0[2], is_pulse ? 420 : 230, col, GLOW_ROUND);
    }

    /* Right edge (orange) */
    if (in_sight(f, sp_rx[idx], sp_ry[idx], right + M(6), M(48), &far) && far < M(1400)){
      int p0[3], top0[3], top1[3];
      p0[0] = sp_rx[idx]; p0[1] = sp_ry[idx]; p0[2] = right;
      top0[0] = p0[0];    top0[1] = p0[1];    top0[2] = p0[2] + M(9);
      top1[0] = sp_rx[nxt]; top1[1] = sp_ry[nxt]; top1[2] = right_on + M(9);
      int col = is_pulse ? 0x9EF : 0x28F;
      line(f, p0, top0, 115, 115, col);
      line(f, top0, top1, is_pulse ? 210 : 150, is_pulse ? 210 : 150, col);
      if (is_pulse || step < 5) glow_add(f, top0[0], top0[1], top0[2], is_pulse ? 420 : 230, col, GLOW_ROUND);
    }

    /* Outer bend two-tier chevron wall */
    if (sp_cside[idx] && step < 10 && in_sight(f, sp_cx[idx], sp_cy[idx], sp_cz[idx] + M(18), M(24), &far) && far < M(1600)){
      int pcol = ((g_beats / 4 - step) & 3) == 0 ? 0xFFF : (sp_cside[idx] < 0 ? 0xFE2 : 0x2AF);
      int dfx = BYDIR(M(10), sp_cfx[idx]), dfy = BYDIR(M(10), sp_cfy[idx]);
      int dbx = BYDIR(M(7), sp_cfx[idx]),  dby = BYDIR(M(7), sp_cfy[idx]);
      for (int tier = 0; tier < 2; ++tier){
        int cz = sp_cz[idx] + M(12 + tier * 13);
        int tip[3], top[3], bot[3];
        tip[0] = sp_cx[idx] + dfx; tip[1] = sp_cy[idx] + dfy; tip[2] = cz;
        top[0] = sp_cx[idx] - dbx; top[1] = sp_cy[idx] - dby; top[2] = cz + M(6);
        bot[0] = top[0];           bot[1] = top[1];           bot[2] = cz - M(6);
        line(f, top, tip, 215, 215, pcol);
        line(f, bot, tip, 215, 215, pcol);
      }
    }
  }

  /* Pickups as turning 3D wireframe light cubes spanning the pickup row. */
  for (int r = 0; r < pick_rows; ++r){
    int pg = pick_gate[r];
    int px0 = M(gates[pg].x), py0 = M(gates[pg].y), pz0 = gate_gz[pg] + M(6) + swell(px0, py0);
    int far;
    if (!in_sight(f, px0, py0, pz0, M(gates[pg].hw + 14), &far) || far > M(1100)) continue;
    int pyaw = sp_yaw[gate_sp[pg]];
    int sx = fx_sin(pyaw), sy = -fx_cos(pyaw);
    static short pcols[4] = {0xFE2, 0xE5F, 0x2DF, 0x5F6};
    for (int k = 0; k < PICK_ORBS; ++k){
      if (pick_cd[r][k] > 0) continue;
      int off = (k * 2 - (PICK_ORBS - 1)) * gates[pg].hw / PICK_ORBS;
      int ox = px0 + BYDIR(M(off), sx), oy = py0 + BYDIR(M(off), sy);
      int oz = pz0 + fx_sin(g_beats * 600 + k * 9000) * 4;
      int col = pcols[(k + g_beats / 12) & 3];
      glow_add(f, ox, oy, oz, 380, col, GLOW_SPARK);
      if (far < M(700)){
        int ang = (g_beats * 950 + k * 8192) & ANGLE_MASK;
        int cr = M(4), ux = BYDIR(cr, fx_cos(ang)), uy = BYDIR(cr, fx_sin(ang));
        int vx = -uy, vy = ux;
        int top4[4][3], bot4[4][3];
        static signed char csign[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
        for (int c = 0; c < 4; ++c){
          int dx = ux * csign[c][0] + vx * csign[c][1];
          int dy = uy * csign[c][0] + vy * csign[c][1];
          top4[c][0] = ox + dx; top4[c][1] = oy + dy; top4[c][2] = oz + cr;
          bot4[c][0] = ox + dx; bot4[c][1] = oy + dy; bot4[c][2] = oz - cr;
        }
        for (int c = 0; c < 4; ++c){
          int cn = (c + 1) & 3;
          line(f, top4[c], top4[cn], 100, 100, col);
          line(f, bot4[c], bot4[cn], 100, 100, col);
          line(f, bot4[c], top4[c], 100, 100, 0xFFF);
        }
      }
    }
  }
}

/* Draw the 7 rival futuristic hangar jets in loud Sky League liveries, slipstream vortex ribbons,
 * Energy Shield, hovering Plasma Mines, incoming Seeker, and time-trial ghost. */
static void draw_planes(struct Frame* f){
  if (!cur_trial){
    for (int i = 1; i < RACE_PLANES; ++i){
      struct Racer* rc = &racers[i];
      int far;
      if (!in_sight(f, rc->x, rc->y, rc->z, M(14), &far) || far > M(2200)) continue;
      int fig = g_planes[rc->plane].fig;
      int pose = rc->bank > DEGREES(20) ? BIRD_BANK_R : rc->bank < -DEGREES(20) ? BIRD_BANK_L : BIRD_GLIDE;
      struct FigureDraw* d = figure_add(f, fig, figure_first(fig, pose), rc->x, rc->y, rc->z);
      figure_turn(d, rc->yaw, rc->climb, rc->bank);
      d->paint = g_rivals[i - 1].colour;
      d->shine = 256;
      d->lamps = BIRD_LAMP_BREATH_L | BIRD_LAMP_BREATH_R;
      d->casts = far < M(350);
      if (far < M(1100)) glow_add(f, rc->x, rc->y, rc->z + M(3), rc->boost_beats > 0 ? 440 : 240, g_rivals[i - 1].colour, GLOW_ROUND);
    }
  } else if (ghost_course == cur_course && ghost_best_n > 1){
    int idx = fx_min(race_beat_n / GHOST_STEP, ghost_best_n - 1);
    struct GhostPt* gp = &ghost_best[idx];
    int gx = M(gp->x), gy = M(gp->y), gz = M(gp->z), far;
    if (in_sight(f, gx, gy, gz, M(14), &far) && far < M(2200)){
      int fig = me.fig ? me.fig : FIG_BIRD;
      struct FigureDraw* d = figure_add(f, fig, figure_first(fig, BIRD_GLIDE), gx, gy, gz);
      figure_turn(d, gp->yaw, 0, gp->bank);
      d->look = LOOK_GHOST;
      d->tint = 0xFD9;
      d->much = 180;
    }
  }

  /* Twin shimmering white vortex ribbons streaming from drafted rival's wingtips to our nose. */
  if (slip_target != NONE && slip_charge > 20){
    struct Racer* tg = &racers[slip_target];
    struct Bird* b = &me.bird;
    int sx = fx_sin(tg->yaw), sy = -fx_cos(tg->yaw);
    int thin = (unsigned char)fx_clamp(14 - slip_charge / 22, 1, 13);
    for (int side = -1; side <= 1; side += 2){
      int a[3], c[3];
      a[0] = tg->x + BYDIR(M(6) * side, sx); a[1] = tg->y + BYDIR(M(6) * side, sy); a[2] = tg->z;
      c[0] = b->x + BYDIR(M(4) * side, fx_sin(b->yaw));
      c[1] = b->y - BYDIR(M(4) * side, fx_cos(b->yaw));
      c[2] = b->z;
      struct Stroke* s = stroke_add(f, a, c, 28, 52, 0xFFF, STROKE_LIGHT);
      s->thin = (unsigned char)thin;
    }
  }

  if (our_shield > 0){
    struct Bird* b = &me.bird;
    glow_add(f, b->x, b->y, b->z, 1900, 0x5E6, GLOW_RING);
  }
  if (foe_seeker.active){
    glow_add(f, foe_seeker.x, foe_seeker.y, foe_seeker.z, 700, 0x24F, GLOW_RING);
    glow_add(f, foe_seeker.x, foe_seeker.y, foe_seeker.z, 360, 0xFFF, GLOW_SPARK);
  }
  for (int i = 0; i < MINES_MAX; ++i){
    struct RaceMine* m = &mines[i];
    if (!m->active) continue;
    int far;
    if (!in_sight(f, m->x, m->y, m->z, M(10), &far) || far > M(1400)) continue;
    figure_turn(figure_add(f, FIG_MINE, 0, m->x, m->y, m->z), g_beats * 300, 0, 0);
    if (g_beats / 8 & 1) glow_add(f, m->x, m->y, m->z, 2600, 0x23F, GLOW_ROUND);
  }
}

/* The course and everybody on it. How fast it looks (Frame.rush) grows with boost, slipstream and drift. */
void race_draw(struct Frame* f){
  if (!active) return;
  painted = g_courses[cur_course].biome == BIOME_CRYO && !(g_courses[cur_course].flags & COURSE_NIGHT);
  int extra_rush = (our_boost_beats > 0 ? 110 : 0) + (slip_charge >> 2) + (drift_level * 28);
  f->rush = fx_min(255, f->rush + extra_rush);
  int g0 = racers[0].gate;
  for (int k = 0; k < 3; ++k){
    int g = (g0 + k) % ngates;
    draw_gate_frame(f, g, k);
  }
  if (race_waves_on) waves_draw(f);
  draw_course_guides(f);
  draw_planes(f);
}
