/* THE QUEEN (giant.h, queen.h): royal hive giant over the coolant basin in the Cryo
 * Spires, scaled for 90 m/s jet combat and targetable via giant_spot() by guns, missiles,
 * swarm salvos, bombs, and the Lance.
 *
 * Three-stage aerial boss battle:
 *   Stage 0 (1 of 3): Hive drones form a glowing line behind her (50-beat telegraph),
 *     then dive in staggered succession. Shoot or swarm them down, roll through them,
 *     or lead them low into the coolant pool. Stirring the coolant draws
 *     the Queen down to drink (OPEN!).
 *   Stage 1 (2 of 3): Her hive clutch hangs under the spire arch. Bomb it (ARM_BOMBS)
 *     for the direct-bomb bonus, or blast it loose with guns/swarm; she circles low in
 *     panic (OPEN!).
 *   Stage 2 (3 of 3): She carries the focusing lens herself, hanging still while drawing
 *     a burning beam across the snow (50-beat telegraph). Shade breaks the beam; while
 *     she hangs aiming she is OPEN! */
#include "queen.h"
#include "giant.h"
#include "glass.h"
#include "target.h"
#include "blast.h"
#include "mission.h"
#include "land_load.h"
#include "figures.h"
#include "spark.h"
#include "ribbon.h"
#include "lump.h"

#define LAKE_X M(1810)
#define LAKE_Y M(7660)
#define LAKE_Z M(408)
#define LAKE_R 108                   /* metres radius of the coolant pool */
#define NEST_X M(1902)
#define NEST_Y M(7718)
#define NEST_CLEAR M(40)             /* metres the clutch hangs over the ground at start of stage 2 */
#define NEST_TOUCH M(9)              /* ground within this distance knocks the nest down */
#define WAKE_LAKE_M 380              /* distance from lake at which the swarm turns hostile */

#define ACT_WATCH 1                  /* circling peacefully until player enters the lake */
#define ACT_ORBIT 2                  /* patrolling above the Golden Lake between attacks */
#define ACT_WARN_LINE 3              /* 50 beats: workers line up glowing behind Queen */
#define ACT_LINE_DIVE 4              /* workers dive in staggered succession */
#define ACT_WARN_SWEEP 5             /* 48 beats: Queen flares and aims a fast swoop */
#define ACT_SWEEP 6                  /* Queen swoops past the player */
#define ACT_DRINK 7                  /* Queen lands on stirred Golden Lake to drink (OPEN) */
#define ACT_EXPOSED 8                /* Stage 2: nest just fell, Queen hovers low (OPEN) */
#define ACT_WARN_BEAM 9              /* 50 beats: Stage 3 lens flare + pale sighting ray */
#define ACT_BEAM 10                  /* Stage 3: Queen hangs still sweeping burning line (OPEN) */
#define ACT_HURT 11                  /* hit recoil */
#define ACT_CALM 12                  /* fight over: Queen rises peacefully */
#define ACT_FALL 13                  /* fight over: she falls into her pool */
#define GONE_M 26                    /* metres under its surface: there nothing of her is seen any more */

#define WARN_LINE_BEATS 64           /* 1.07 s buzzing + bright abdomen before first diver */
#define WARN_SWEEP_BEATS 52          /* 0.87 s seen and heard before Queen swoops */
#define WARN_BEAM_BEATS 50           /* 0.83 s seen and heard before lens beam scorches */
#define BEAM_ACTIVE_BEATS 230        /* 3.83 s hanging aiming window */
#define DRINK_OPEN_BEATS 380         /* 6.33 s drinking window */
#define EXPOSED_OPEN_BEATS 380       /* 6.33 s panicked window after clutch falls */

#define SWARM_MAX 8
#define W_ORBIT 0
#define W_FORM 1
#define W_DIVE 2
#define W_STUCK 3
#define W_STUNNED 4
#define W_FLEE 5

#define WORKER_OWNER_BASE 100        /* distinctive g_target.owner offset for Queen workers */
#define NEST_OWNER_ID 110            /* distinctive g_target.owner for Stage 2 hanging nest */
#define NEST_HULL 32                 /* for guns; one bomb is enough */

/* One drone of the Queen's swarm, 18 m long. */
struct Worker {
  int x;                             /* 16.16 m */
  int y;
  int z;
  int vx;                            /* 16.16 m per beat */
  int vy;
  int vz;
  int yaw;
  int pitch;
  int state;                         /* W_* */
  int timer;                         /* beats in current state or launch delay */
  int slot;                          /* formation index 0..SWARM_MAX-1 */
  int target;                        /* g_target slot while airborne, or NONE */
  unsigned char gen;                 /* generation matching g_target[target].generation */
};

static struct Worker swarm[SWARM_MAX];
static int orbit_ang;                /* Queen's patrol angle around the Golden Lake */
static int atk_cool;                 /* beats until next attack */
static int atk_seq;                  /* alternates attacks for readable rhythm */
static int stir;                     /* 0..100 Golden Lake agitation */
#define STIRRED 60                   /* so much of it draws her down */
#define SKIM_M 40                    /* metres over the pool: whoever flies lower stirs it */
static int stirred;                  /* that has been said */
static int nest_fallen;              /* 1 once Stage 2 hanging clutch has fallen */
static int nest_bomb;                /* 1 if clutch fell from a bomb (bonus) */
static int nest_z;                   /* 16.16 m bottom of hanging nest */
static int nest_target;              /* g_target slot of hanging nest, or NONE */
static unsigned char nest_gen;
static int prev_hits;                /* tracks hits landed through giant_spot() */
static int sweep_dir[3];             /* locked sweep velocity (16.16 m/beat) */
static int sweep_hit;                /* 1 if this sweep already struck our plane */
static int beam_spot[3];             /* 16.16 m burning ground spot in Stage 3 */
static int beam_burn_cool;           /* brief cooldown between beam burns */
static int beam_shaded;              /* 1 when player is protected by shade */
static int warn_age;                 /* beats elapsed in current warning */
static int swarm_ready;              /* 1 once swarm positions are initialized */

/* Release a worker's target slot safely if it still belongs to that worker. */
static void worker_target_drop(struct Worker* w, int idx){
  if (w->target > TARGET_ME && w->target < TARGETS &&
      g_target[w->target].generation == w->gen &&
      g_target[w->target].owner == WORKER_OWNER_BASE + idx)
    target_gone(w->target);
  w->target = NONE;
}

/* Release the hanging nest target slot safely if still active. */
static void nest_target_drop(void){
  if (nest_target > TARGET_ME && nest_target < TARGETS &&
      g_target[nest_target].generation == nest_gen &&
      g_target[nest_target].owner == NEST_OWNER_ID)
    target_gone(nest_target);
  nest_target = NONE;
}

/* Publish or update the hanging nest as a lockable mission target during Stage 1. */
static void nest_target_sync(void){
  if (g_giant.stage != 1 || nest_fallen || g_giant.over){
    nest_target_drop();
    return;
  }
  if (nest_target == NONE || g_target[nest_target].generation != nest_gen ||
      g_target[nest_target].owner != NEST_OWNER_ID){
    nest_target = target_new(KIND_DEPOT, SIDE_FOE, NEST_OWNER_ID, NEST_HULL, M(22), 300);
    if (nest_target != NONE) nest_gen = g_target[nest_target].generation;
  }
  if (nest_target != NONE){
    struct Target* t = &g_target[nest_target];
    t->x = NEST_X;
    t->y = NEST_Y;
    t->z = nest_z + M(12);
    t->vx = t->vy = t->vz = 0;
    t->bits = TARGET_LOCKS | TARGET_GOAL;
  }
}

/* Place all workers in an orderly peaceful orbit around the Golden Lake. */
static void swarm_reset(void){
  swarm_ready = 1;
  for (int i = 0; i < SWARM_MAX; ++i){
    struct Worker* w = &swarm[i];
    worker_target_drop(w, i);
    int a = i * (ANGLE_TURN / SWARM_MAX);
    int r = M(95 + (i & 1) * 40);
    w->x = LAKE_X + BYDIR(r, fx_cos(a));
    w->y = LAKE_Y + BYDIR(r, fx_sin(a));
    w->z = LAKE_Z + M(38 + (i % 3) * 18);
    w->vx = w->vy = w->vz = 0;
    w->yaw = (a + ANGLE_QUARTER) & ANGLE_MASK;
    w->pitch = 0;
    w->state = W_ORBIT;
    w->timer = 0;
    w->slot = i;
    w->target = NONE;
    w->gen = 0;
  }
}

/* Deal scaled boss-attack damage with knockback (respecting roll, loop, and invulnerability). */
static int boss_hurt(int x, int y, int z, int much){
  struct Bird* b = &me.bird;
  if (me.hurt || b->rolling || b->looping || me.falling || scene_runs()) return 0;
  target_hurt(TARGET_ME, much, NONE, HOW_RAM);
  me.hurt = HURT_BEATS;
  int dx = (b->x - x) >> 8, dy = (b->y - y) >> 8, dz = (b->z - z) >> 8;
  int far = fx_max(fx_hypot3(dx, dy, dz), 1);
  me_push(PER_BEAT(2200) / 64 * (dx * 64 / far), PER_BEAT(2200) / 64 * (dy * 64 / far), PER_BEAT(1100));
  return 1;
}

/* Smoothly steer a point toward target (tx, ty, tz) at speed spd (16.16 m/beat). */
static void steer_to(int* x, int* y, int* z, int* yaw, int tx, int ty, int tz, int spd){
  int dx = tx - *x, dy = ty - *y, dz = tz - *z;
  int d = fx_hypot3(dx, dy, dz);
  if (d > M(2)){
    int step = fx_min(spd, d);
    *x += fx_muldiv(dx, step, d);
    *y += fx_muldiv(dy, step, d);
    *z += fx_muldiv(dz, step, d);
    if (fx_hypot(dx, dy) > M(4)){
      int want = fx_atan2(dy, dx);
      *yaw = (*yaw + fx_clamp(fx_turn(*yaw, want), -1200, 1200)) & ANGLE_MASK;
    }
  }
}

/* ---- Observable telemetry & mission hooks ---- */

int queen_nest_by_bomb(void){ return nest_bomb; }

short g_queen_needs[3] = {3, 2, 3};

void queen_set_stage(int stage){
  stage = fx_clamp(stage, 0, 2);
  int need = g_queen_needs[stage];
  giant_stage(stage, need);
  prev_hits = need;
  stir = 0;
  nest_fallen = 0;
  nest_bomb = 0;
  nest_z = land_ground(NEST_X, NEST_Y) + NEST_CLEAR;
  nest_target_drop();
  if (stage == 1) nest_target_sync();
  giant_act(ACT_ORBIT);
  atk_cool = 55;
}

void queen_info(struct QueenInfo* out){
  int awake = g_giant.who == GIANT_QUEEN && !g_giant.over;
  out->awake = awake;
  out->stage = awake ? g_giant.stage : 0;
  out->act = awake ? g_giant.act : 0;
  out->open = awake ? g_giant.open : 0;
  out->warn = awake && (g_giant.act == ACT_WARN_LINE || g_giant.act == ACT_WARN_SWEEP || g_giant.act == ACT_WARN_BEAM);
  out->warn_beats = out->warn ? warn_age : 0;
  out->danger = awake && (g_giant.act == ACT_LINE_DIVE || g_giant.act == ACT_SWEEP || g_giant.act == ACT_BEAM);
  out->nest_fallen = nest_fallen;
  out->nest_target = (awake && g_giant.stage == 1 && !nest_fallen) ? nest_target : NONE;
  out->nest_x = NEST_X;
  out->nest_y = NEST_Y;
  out->nest_z = nest_z;
  out->lake_x = LAKE_X;
  out->lake_y = LAKE_Y;
  out->lake_z = LAKE_Z;
  out->stir = stir;
  out->beam_x = beam_spot[0];
  out->beam_y = beam_spot[1];
  out->beam_z = beam_spot[2];
  int td = 9999;
  if (awake){
    for (int i = 0; i < SWARM_MAX; ++i){
      if (swarm[i].state == W_DIVE){
        int d = us_near(swarm[i].x, swarm[i].y, swarm[i].z);
        if (d < td) td = d;
      }
    }
    if (g_giant.act == ACT_SWEEP){
      int d = us_near(g_giant.x, g_giant.y, g_giant.z);
      if (d < td) td = d;
    }
    if (g_giant.act == ACT_BEAM && !beam_shaded){
      int d = us_far(beam_spot[0], beam_spot[1]);
      if (me.bird.above < M(65) && d < td) td = d;
    }
  }
  out->threat_dist = td;
}

/* ---- Wake & setup ---- */

void queen_wake(void){
  nest_target = NONE;
  nest_gen = 0;
  swarm_reset();
  orbit_ang = 0;
  atk_cool = 55;
  atk_seq = 0;
  stir = 0;
  nest_fallen = 0;
  nest_bomb = 0;
  nest_z = land_ground(NEST_X, NEST_Y) + NEST_CLEAR;
  sweep_hit = 0;
  beam_burn_cool = 0;
  beam_shaded = 0;
  warn_age = 0;
  g_giant.x = LAKE_X + M(90);
  g_giant.y = LAKE_Y + M(30);
  g_giant.z = LAKE_Z + M(72);
  g_giant.yaw = DEGREES(210);
  giant_stage(0, g_queen_needs[0]);
  prev_hits = 3;
  /* Respawn door at Flag 26 overlooking the Golden Lake (for non-mission play). */
  int f = thing_find(THING_FLAG, 26);
  if (f != NONE){
    g_giant.door[0] = g_things[f].x;
    g_giant.door[1] = g_things[f].y;
    g_giant.door[2] = M(54);
    g_giant.door[3] = fx_atan2(LAKE_Y - g_things[f].y, LAKE_X - g_things[f].x);
  }
  giant_act((mission.number || us_far(LAKE_X, LAKE_Y) <= WAKE_LAKE_M) ? ACT_ORBIT : ACT_WATCH);
}

/* ---- Worker swarm simulation ---- */

/* Launch a single formed worker on a diving intercept toward our plane. */
static void launch_diver(struct Worker* w){
  struct Bird* b = &me.bird;
  int spd = g_giant.stage == 0 ? PER_BEAT(10200) : g_giant.stage == 1 ? PER_BEAT(12600) : PER_BEAT(14400);
  int raw_d = fx_max(fx_hypot3(b->x - w->x, b->y - w->y, b->z - w->z), M(1));
  int lead = fx_clamp(raw_d / fx_max(spd, 1), 6, 36);
  int tx = b->x + BYDIR(b->speed * lead, b->nose_x);
  int ty = b->y + BYDIR(b->speed * lead, b->nose_y);
  int tz = b->z + BYDIR(b->speed * lead, b->nose_z);
  int dx = tx - w->x, dy = ty - w->y, dz = tz - w->z;
  int d = fx_max(fx_hypot3(dx, dy, dz), M(1));
  w->vx = fx_muldiv(dx, spd, d);
  w->vy = fx_muldiv(dy, spd, d);
  w->vz = fx_muldiv(dz, spd, d);
  w->yaw = fx_atan2(dy, dx);
  w->pitch = fx_atan2(dz, fx_max(fx_hypot(dx, dy), M(1)));
  w->state = W_DIVE;
  w->timer = 95;
}

/* Her workers: they circle, attack in stages, fall when they are shot, and flee from the lance. Asleep they fly about
 * the lake. */
static void swarm_beat(int active_fight){
  int gspot[3];
  int has_glass = glass_spot(gspot);
  int active_count = g_giant.stage == 1 ? 7 : g_giant.stage == 2 ? 5 : 6;
  int qx = active_fight ? g_giant.x : LAKE_X + BYDIR(M(90), fx_cos(g_ticks * 120));
  int qy = active_fight ? g_giant.y : LAKE_Y + BYDIR(M(90), fx_sin(g_ticks * 120));
  int qz = active_fight ? g_giant.z : LAKE_Z + M(72);
  for (int i = 0; i < SWARM_MAX; ++i){
    struct Worker* w = &swarm[i];
    if (i >= active_count && w->state == W_ORBIT){
      worker_target_drop(w, i);
      continue;
    }
    /* Check if player guns, swarm missiles, or Lance shot this worker down! */
    if (active_fight && w->target != NONE){
      if (g_target[w->target].generation != w->gen || g_target[w->target].owner != WORKER_OWNER_BASE + i){
        w->target = NONE;
      } else if (!g_target[w->target].hull){
        worker_target_drop(w, i);
        w->state = W_STUNNED;
        w->timer = 260;
        w->vx = w->vy = 0;
        stir = fx_min(100, stir + 24);
        fx_burst(BLAST_SMALL | BLAST_THORN, w->x, w->y, w->z, 0, 0, 0);
        spark_burst(w->x, w->y, w->z, PER_BEAT(1600), 14, 40, 140, 0xF5F, SPARK_LIGHT);
        continue;
      }
    }
    /* Any free worker near the player's Lance focal spot flees away from it. */
    if (has_glass && (w->state == W_ORBIT || w->state == W_FORM || w->state == W_DIVE)){
      int gd = fx_hypot(w->x - gspot[0], w->y - gspot[1]) >> 16;
      if (gd < 95){
        w->state = W_FLEE;
        w->timer = 90;
        int ang = fx_atan2(w->y - gspot[1], w->x - gspot[0]);
        w->vx = BYDIR(PER_BEAT(6400), fx_cos(ang));
        w->vy = BYDIR(PER_BEAT(6400), fx_sin(ang));
        w->vz = PER_BEAT(1500);
        w->yaw = ang;
      }
    }
    int px = w->x, py = w->y, pz = w->z;
    if (w->state == W_STUCK){
      worker_target_drop(w, i);
      w->z = LAKE_Z + CM(60);
      if (g_ticks % 10 == i % 10)
        spark_new(w->x + spark_about(M(4)), w->y + spark_about(M(4)), LAKE_Z + M(2),
                  spark_about(4000), spark_about(4000), PER_BEAT(400), 32, 110, 0x2BF, SPARK_SPRAY);
      if (--w->timer <= 0) w->state = W_ORBIT;
    } else if (w->state == W_STUNNED){
      worker_target_drop(w, i);
      int gz = land_surface(w->x, w->y) + M(2);
      if (w->z > gz){
        w->x += w->vx >> 1;
        w->y += w->vy >> 1;
        w->z = fx_max(gz, w->z - PER_BEAT(1800));
      }
      if (--w->timer <= 0) w->state = W_ORBIT;
    } else if (w->state == W_FLEE){
      w->x += w->vx;
      w->y += w->vy;
      w->z = fx_min(LAKE_Z + M(180), w->z + w->vz);
      if (--w->timer <= 0) w->state = W_ORBIT;
    } else if (w->state == W_FORM){
      /* Line up visibly behind the Queen during ACT_WARN_LINE, then launch staggered. */
      int back = M(34 + w->slot * 24);
      int tx = qx - BYDIR(back, fx_cos(g_giant.yaw));
      int ty = qy - BYDIR(back, fx_sin(g_giant.yaw));
      int tz = qz + M(12 + w->slot * 6);
      steer_to(&w->x, &w->y, &w->z, &w->yaw, tx, ty, tz, PER_BEAT(8000));
      w->yaw = fx_atan2(me.bird.y - w->y, me.bird.x - w->x);
      w->pitch = 0;
      if (g_giant.act == ACT_LINE_DIVE){
        if (--w->timer <= 0) launch_diver(w);
      } else if (g_giant.act != ACT_WARN_LINE){
        w->state = W_ORBIT;
      }
    } else if (w->state == W_DIVE){
      /* Straight locked dive corridor: flying straight blindly gets stung, while banking,
       * rolling, raising a wall, skimming the lake, or shooting them down wins. */
      w->x += w->vx;
      w->y += w->vy;
      w->z += w->vz;
      if ((g_ticks + i) % 3 == 0)
        spark_new(w->x, w->y, w->z, 0, 0, 0, 18, 110, 0x2AF, SPARK_LIGHT);
      int bd = us_near(w->x, w->y, w->z);
      if ((me.bird.rolling || me.bird.looping) && bd < 36){
        worker_target_drop(w, i);
        w->state = W_STUNNED;
        w->timer = 180;
        w->vx = -w->vx >> 1;
        w->vy = -w->vy >> 1;
        audio_effect(SFX_ROLL, 190);
        spark_burst(w->x, w->y, w->z, PER_BEAT(1400), 10, 32, 110, 0x6DF, SPARK_LIGHT);
        continue;
      }
      if (bd < 18){
        int dmg = g_giant.stage == 0 ? 6 : g_giant.stage == 1 ? 8 : 22;
        if (boss_hurt(w->x, w->y, w->z, dmg)){
          w->state = W_ORBIT;
          continue;
        }
      }
      int ld = fx_hypot(w->x - LAKE_X, w->y - LAKE_Y) >> 16;
      if (ld < LAKE_R && w->z <= LAKE_Z + M(18)){
        worker_target_drop(w, i);
        w->state = W_STUCK;
        w->timer = 260;
        w->z = LAKE_Z + CM(60);
        stir = fx_min(100, stir + 45);
        audio_effect(SFX_DROP_WATER, 190);
        spark_burst(w->x, w->y, LAKE_Z + M(2), PER_BEAT(1600), 16, 44, 140, 0x2BF, SPARK_SPRAY);
        continue;
      }
      int gz = land_ground(w->x, w->y);
      if (w->z <= gz + M(5)){
        worker_target_drop(w, i);
        w->state = W_STUNNED;
        w->timer = 200;
        w->z = gz + M(3);
        audio_effect(SFX_WALL_CRASH, 190);
        spark_burst(w->x, w->y, gz + M(3), PER_BEAT(1400), 14, 42, 420, 0x9CE, SPARK_PUFF);
        continue;
      }
      if (--w->timer <= 0) w->state = W_ORBIT;
    } else {
      int a = (g_ticks * (260 + i * 28) + i * 8192) & ANGLE_MASK;
      int r = M(82 + (i % 3) * 34);
      int tx = qx + BYDIR(r, fx_cos(a));
      int ty = qy + BYDIR(r, fx_sin(a));
      int tz = qz + M(16 * ((i & 1) ? 1 : -1)) + (fx_sin(g_ticks * 300 + i * 7000) * 8);
      tz = fx_max(tz, land_surface(tx, ty) + M(22));
      steer_to(&w->x, &w->y, &w->z, &w->yaw, tx, ty, tz, PER_BEAT(5600));
      w->pitch = 0;
    }
    /* Publish live airborne workers into g_target[] during the battle so guns & swarm lock them. */
    if (active_fight && !g_giant.over && g_giant.act != ACT_CALM &&
        (w->state == W_ORBIT || w->state == W_FORM || w->state == W_DIVE || w->state == W_FLEE)){
      if (w->target == NONE){
        w->target = target_new(KIND_WASP, SIDE_WILD, WORKER_OWNER_BASE + i, 4, M(14), 80);
        if (w->target != NONE) w->gen = g_target[w->target].generation;
      }
      if (w->target != NONE){
        struct Target* t = &g_target[w->target];
        t->x = w->x;
        t->y = w->y;
        t->z = w->z;
        t->vx = w->x - px;
        t->vy = w->y - py;
        t->vz = w->z - pz;
        t->bits = TARGET_LOCKS;
      }
    } else {
      worker_target_drop(w, i);
    }
  }
}

/* ---- Stage & act helpers ---- */

static void start_line_dive(void){
  int want = g_giant.stage == 0 ? 3 : g_giant.stage == 1 ? 4 : 5;
  int gap = g_giant.stage == 0 ? 26 : g_giant.stage == 1 ? 19 : 14;
  int assigned = 0;
  for (int i = 0; i < SWARM_MAX && assigned < want; ++i){
    if (swarm[i].state == W_ORBIT){
      swarm[i].state = W_FORM;
      swarm[i].slot = assigned;
      swarm[i].timer = assigned * gap;
      ++assigned;
    }
  }
  if (!assigned) giant_act(ACT_WARN_SWEEP);
  else giant_act(ACT_WARN_LINE);
  warn_age = 0;
  audio_effect(SFX_WARN_QUEEN, 250);
}

/* The blow is over: she circles again for `cool` beats, fewer on NORMAL and HARD. */
static void enter_orbit(int cool){
  atk_cool = g_skill < 110 ? cool : g_skill > 160 ? cool / 2 : cool * 5 / 8;
  warn_age = 0;
  giant_act(ACT_ORBIT);
}

/* Handle a hit landed via either giant_spot() (guns, missiles, bombs, Lance) or queen_hit(). */
static void on_hit_landed(void){
  if (g_giant.over){
    giant_act(ACT_FALL);
    nest_target_drop();
    for (int i = 0; i < SWARM_MAX; ++i){
      worker_target_drop(&swarm[i], i);
      int away = fx_atan2(swarm[i].y - LAKE_Y, swarm[i].x - LAKE_X);
      swarm[i].state = W_FLEE;
      swarm[i].timer = 9999;
      swarm[i].yaw = away;
      swarm[i].vx = BYDIR(PER_BEAT(5200), fx_cos(away));
      swarm[i].vy = BYDIR(PER_BEAT(5200), fx_sin(away));
      swarm[i].vz = PER_BEAT(900);
    }
    spark_burst(g_giant.x, g_giant.y, g_giant.z, PER_BEAT(2400), 36, 70, 140, 0x7FF, SPARK_LIGHT);
    prev_hits = 0;
    return;
  }
  if (g_giant.hits <= 0 && g_giant.stage < 2){
    int next_stage = g_giant.stage + 1;
    giant_stage(next_stage, g_queen_needs[next_stage]);
    if (next_stage == 1){
      nest_fallen = 0;
      nest_bomb = 0;
      nest_z = land_ground(NEST_X, NEST_Y) + NEST_CLEAR;
    }
    nest_target_drop();
  }
  stir = 0;
  g_giant.open = 0;
  prev_hits = g_giant.hits;
  giant_act(ACT_HURT);
}

/* Drop Stage 1's hanging hive clutch and expose the Queen over it. */
static void fell_nest(int by_bomb){
  nest_fallen = 1;
  nest_bomb = by_bomb;
  nest_target_drop();
  audio_effect(SFX_WALL_BREAK, 255);
  audio_effect(SFX_GIANT_HURT, 220);
  me.shake = 180;
  fx_burst(BLAST_LARGE | BLAST_THORN, NEST_X, NEST_Y, nest_z, 0, 0, 0);
  spark_burst(NEST_X, NEST_Y, nest_z, PER_BEAT(1800), 28, 60, 620, 0xD5E, SPARK_PUFF);
  giant_act(ACT_EXPOSED);
  g_giant.open = EXPOSED_OPEN_BEATS;
}

/* Whether the pool can draw her down at present. */
static int drinks(void){ return !g_giant.over && (g_giant.stage == 0 || (g_giant.stage == 1 && nest_fallen)); }

/* Update Golden Lake stir meter from low flight skimming and golden bubble ambience. */
static void lake_beat(void){
  struct Bird* b = &me.bird;
  int ld = us_far(LAKE_X, LAKE_Y);
  if (ld < LAKE_R + 18 && b->above < M(SKIM_M) && !me.falling){
    stir = fx_min(100, stir + 4);
    if (g_ticks % 3 == 0)
      spark_new(b->x + spark_about(M(6)), b->y + spark_about(M(6)), LAKE_Z + M(2),
                spark_about(5000), spark_about(5000), PER_BEAT(800), 34, 150, 0x2DF, SPARK_SPRAY);
  } else if (stir > 0 && g_ticks % 14 == 0){
    --stir;
  }
  /* It is seen and heard when that is enough: she comes as soon as she is through with what she does. */
  if (stir < STIRRED) stirred = 0;
  else if (!stirred && drinks()){
    stirred = 1;
    mission_points(100, "STIRRED");
    audio_effect(SFX_DROP_WATER, 230);
    spark_burst(LAKE_X, LAKE_Y, LAKE_Z + M(3), PER_BEAT(2400), 40, 60, 200, 0x2DF, SPARK_SPRAY);
  }
  if (g_ticks % 7 == 0 && ld < 1100){
    int a = spark_random(65536), r = M(spark_random(LAKE_R - 14));
    spark_new(LAKE_X + BYDIR(r, fx_cos(a)), LAKE_Y + BYDIR(r, fx_sin(a)), LAKE_Z + CM(50),
              0, 0, PER_BEAT(350), 46, 120, 0x2CF, SPARK_FLOAT);
  }
}

/* A beat of her end, for the scene that shows it (while a scene runs no giant moves by itself): she tumbles into her pool, and
 * what is left of her drones flies away. */
void queen_falls(void){
  int was = g_giant.z > LAKE_Z;
  if (g_giant.act != ACT_FALL) return;
  ++g_giant.beat;
  if (g_giant.flash) --g_giant.flash;
  swarm_beat(0);
  g_giant.x += (LAKE_X - g_giant.x) >> 6;
  g_giant.y += (LAKE_Y - g_giant.y) >> 6;
  g_giant.yaw = (g_giant.yaw + 700) & ANGLE_MASK;
  /* A moment in which she hangs there, and then faster and faster. */
  if (g_giant.beat > 24 && g_giant.z > LAKE_Z - M(GONE_M)) g_giant.z -= fx_min((g_giant.beat - 24) * CM(4), M(2));
  if (g_ticks % 3 == 0 && was) spark_new(g_giant.x + spark_about(M(9)), g_giant.y + spark_about(M(9)), g_giant.z, 0, 0, PER_BEAT(500), 60, 1500, 0x223, SPARK_PUFF);
  if (!was || g_giant.z > LAKE_Z) return;
  fx_burst(BLAST_LARGE | BLAST_THORN, g_giant.x, g_giant.y, LAKE_Z, 0, 0, 0);
  spark_burst(g_giant.x, g_giant.y, LAKE_Z + M(2), PER_BEAT(3600), 60, 90, 420, 0xFFE, SPARK_SPRAY);
  audio_effect(SFX_BLAST_LARGE, 250);
}

/* ---- Main Queen fight beat ---- */

void queen_beat(void){
  struct Bird* b = &me.bird;
  lake_beat();
  swarm_beat(1);
  nest_target_sync();

  /* Publish the Queen's hittable spot for guns, missiles, swarm, bombs, and Lance. */
  if (!g_giant.over && g_giant.act != ACT_CALM && g_giant.act != ACT_FALL){
    if (giant_spot(0, g_giant.x, g_giant.y, g_giant.z + M(4), 32, g_giant.open > 0)){
      giant_hit(g_giant.x, g_giant.y, g_giant.z + M(4));
      on_hit_landed();
      return;
    }
  }

  int qfar = us_far(g_giant.x, g_giant.y);
  int hum = qfar < 900 ? 230 - qfar * 230 / 900 : 0;
  if (g_giant.act == ACT_WARN_LINE || g_giant.act == ACT_LINE_DIVE) hum = fx_min(255, hum + 70);
  audio_hum(HUM_QUEEN_SWARM, g_giant.over ? hum >> 2 : hum);

  /* Stage 1: check if hanging hive clutch was destroyed by bombs or weapon fire. */
  if (g_giant.stage == 1 && !nest_fallen && g_giant.act != ACT_HURT && g_giant.act != ACT_EXPOSED){
    if (nest_target != NONE && g_target[nest_target].generation == nest_gen && !g_target[nest_target].hull){
      int by_bomb = 0;
      for (int i = 0; i < g_events; ++i)
        if (g_event[i].what == EVENT_DOWN && g_event[i].a == nest_target && g_event[i].how == HOW_BOMB) by_bomb = 1;
      fell_nest(by_bomb);
      return;
    }
  }

  switch (g_giant.act){
    case ACT_WATCH: {
      orbit_ang = (orbit_ang + 150) & ANGLE_MASK;
      int tx = LAKE_X + BYDIR(M(120), fx_cos(orbit_ang));
      int ty = LAKE_Y + BYDIR(M(120), fx_sin(orbit_ang));
      steer_to(&g_giant.x, &g_giant.y, &g_giant.z, &g_giant.yaw, tx, ty, LAKE_Z + M(72), PER_BEAT(4400));
      if (us_far(LAKE_X, LAKE_Y) <= WAKE_LAKE_M || stir >= 15) enter_orbit(55);
      break;
    }

    case ACT_ORBIT: {
      orbit_ang = (orbit_ang + (g_giant.stage == 2 ? 250 : 195)) & ANGLE_MASK;
      int cx = g_giant.stage == 1 && !nest_fallen ? NEST_X : LAKE_X;
      int cy = g_giant.stage == 1 && !nest_fallen ? NEST_Y : LAKE_Y;
      int rad = g_giant.stage == 2 ? M(190) : g_giant.stage == 1 ? M(165) : M(145);
      int alt = g_giant.stage == 2 ? LAKE_Z + M(118) : g_giant.stage == 1 ? nest_z + M(58) : LAKE_Z + M(78);
      int tx = cx + BYDIR(rad, fx_cos(orbit_ang));
      int ty = cy + BYDIR(rad, fx_sin(orbit_ang));
      steer_to(&g_giant.x, &g_giant.y, &g_giant.z, &g_giant.yaw, tx, ty, alt, PER_BEAT(6200));
      /* Stage 0 (or Stage 1 after nest fell): stirred Golden Lake draws her down to drink! */
      if (drinks() && stir >= STIRRED){
        stir = 0;
        giant_act(ACT_DRINK);
        g_giant.open = DRINK_OPEN_BEATS;
        audio_effect(SFX_GIANT_WINGS, 220);
        spark_burst(LAKE_X, LAKE_Y, LAKE_Z + M(3), PER_BEAT(1600), 20, 48, 160, 0x2DF, SPARK_SPRAY);
        break;
      }
      if (--atk_cool <= 0){
        ++atk_seq;
        if (g_giant.stage == 2){
          if (atk_seq % 3 != 0){
            giant_act(ACT_WARN_BEAM);
            warn_age = 0;
            beam_spot[0] = b->x;
            beam_spot[1] = b->y;
            beam_spot[2] = land_surface(b->x, b->y) + CM(50);
            audio_effect(SFX_WARN_QUEEN, 250);
          } else start_line_dive();
        } else if (g_giant.stage == 1){
          if (atk_seq % 2 == 1) start_line_dive();
          else {
            giant_act(ACT_WARN_SWEEP);
            warn_age = 0;
            audio_effect(SFX_WARN_QUEEN, 240);
          }
        } else {
          if (atk_seq % 3 == 0){
            giant_act(ACT_WARN_SWEEP);
            warn_age = 0;
            audio_effect(SFX_WARN_QUEEN, 240);
          } else start_line_dive();
        }
      }
      break;
    }

    case ACT_WARN_LINE: {
      ++warn_age;
      int want = fx_atan2(b->y - g_giant.y, b->x - g_giant.x);
      g_giant.yaw = (g_giant.yaw + fx_clamp(fx_turn(g_giant.yaw, want), -900, 900)) & ANGLE_MASK;
      if (g_giant.beat >= WARN_LINE_BEATS){
        giant_act(ACT_LINE_DIVE);
        audio_effect(SFX_GIANT_WINGS, 230);
      }
      break;
    }

    case ACT_LINE_DIVE: {
      orbit_ang = (orbit_ang + 160) & ANGLE_MASK;
      int tx = LAKE_X + BYDIR(M(135), fx_cos(orbit_ang));
      int ty = LAKE_Y + BYDIR(M(135), fx_sin(orbit_ang));
      steer_to(&g_giant.x, &g_giant.y, &g_giant.z, &g_giant.yaw, tx, ty, LAKE_Z + M(84), PER_BEAT(5000));
      int busy = 0;
      for (int i = 0; i < SWARM_MAX; ++i)
        if (swarm[i].state == W_FORM || swarm[i].state == W_DIVE) busy = 1;
      if (!busy || g_giant.beat > 210) enter_orbit(g_giant.stage == 0 ? 96 : g_giant.stage == 1 ? 74 : 56);
      break;
    }

    case ACT_WARN_SWEEP: {
      ++warn_age;
      int want = fx_atan2(b->y - g_giant.y, b->x - g_giant.x);
      g_giant.yaw = (g_giant.yaw + fx_clamp(fx_turn(g_giant.yaw, want), -1100, 1100)) & ANGLE_MASK;
      if (g_giant.beat >= WARN_SWEEP_BEATS){
        int spd = PER_BEAT(15200);
        int raw_d = fx_max(fx_hypot3(b->x - g_giant.x, b->y - g_giant.y, b->z - g_giant.z), M(1));
        int lead = fx_clamp(raw_d / fx_max(spd, 1), 6, 30);
        int dx = b->x + BYDIR(b->speed * lead, b->nose_x) - g_giant.x;
        int dy = b->y + BYDIR(b->speed * lead, b->nose_y) - g_giant.y;
        int dz = b->z + BYDIR(b->speed * lead, b->nose_z) - g_giant.z;
        int d = fx_max(fx_hypot3(dx, dy, dz), M(1));
        sweep_dir[0] = fx_muldiv(dx, spd, d);
        sweep_dir[1] = fx_muldiv(dy, spd, d);
        sweep_dir[2] = fx_muldiv(dz, spd, d);
        sweep_hit = 0;
        giant_act(ACT_SWEEP);
        audio_effect(SFX_GIANT_WINGS, 250);
      }
      break;
    }

    case ACT_SWEEP: {
      g_giant.x += sweep_dir[0];
      g_giant.y += sweep_dir[1];
      g_giant.z = fx_max(land_surface(g_giant.x, g_giant.y) + M(16), g_giant.z + sweep_dir[2]);
      if (!sweep_hit && us_near(g_giant.x, g_giant.y, g_giant.z) < 28){
        int sdmg = g_giant.stage == 0 ? 10 : g_giant.stage == 1 ? 14 : 28;
        if (boss_hurt(g_giant.x, g_giant.y, g_giant.z, sdmg)) sweep_hit = 1;
      }
      if (g_giant.beat > 52) enter_orbit(g_giant.stage == 0 ? 105 : 82);
      break;
    }

    case ACT_DRINK: {
      steer_to(&g_giant.x, &g_giant.y, &g_giant.z, &g_giant.yaw, LAKE_X, LAKE_Y, LAKE_Z + M(11), PER_BEAT(7200));
      if (g_giant.beat % 8 == 0)
        spark_new(LAKE_X + spark_about(M(18)), LAKE_Y + spark_about(M(18)), LAKE_Z + M(3),
                  spark_about(3000), spark_about(3000), PER_BEAT(450), 34, 130, 0x3EF, SPARK_SPRAY);
      if (!g_giant.open || g_giant.beat > DRINK_OPEN_BEATS) enter_orbit(60);
      break;
    }

    case ACT_EXPOSED: {
      int a = g_giant.beat * 360;
      int tx = NEST_X + BYDIR(M(40), fx_cos(a));
      int ty = NEST_Y + BYDIR(M(40), fx_sin(a));
      int tz = land_surface(tx, ty) + M(30);
      steer_to(&g_giant.x, &g_giant.y, &g_giant.z, &g_giant.yaw, tx, ty, tz, PER_BEAT(5600));
      if (!g_giant.open || g_giant.beat > EXPOSED_OPEN_BEATS) enter_orbit(65);
      break;
    }

    case ACT_WARN_BEAM: {
      ++warn_age;
      int want = fx_atan2(b->y - g_giant.y, b->x - g_giant.x);
      g_giant.yaw = (g_giant.yaw + fx_clamp(fx_turn(g_giant.yaw, want), -800, 800)) & ANGLE_MASK;
      int sx = b->x - BYDIR(M(36), b->nose_x);
      int sy = b->y - BYDIR(M(36), b->nose_y);
      beam_spot[0] += (sx - beam_spot[0]) >> 3;
      beam_spot[1] += (sy - beam_spot[1]) >> 3;
      beam_spot[2] = land_surface(beam_spot[0], beam_spot[1]) + CM(50);
      if (g_giant.beat >= WARN_BEAM_BEATS){
        giant_act(ACT_BEAM);
        g_giant.open = BEAM_ACTIVE_BEATS;
        beam_burn_cool = 0;
      }
      break;
    }

    case ACT_BEAM: {
      int want = fx_atan2(b->y - g_giant.y, b->x - g_giant.x);
      g_giant.yaw = (g_giant.yaw + fx_clamp(fx_turn(g_giant.yaw, want), -550, 550)) & ANGLE_MASK;
      beam_shaded = !glass_in_sun(b->x, b->y, b->z) || !glass_in_sun(g_giant.x, g_giant.y, g_giant.z);
      if (!beam_shaded){
        int dx = b->x - beam_spot[0], dy = b->y - beam_spot[1];
        int d = fx_hypot(dx, dy);
        int chase = PER_BEAT(8600);
        if (d > M(2)){
          int step = fx_min(chase, d);
          beam_spot[0] += fx_muldiv(dx, step, d);
          beam_spot[1] += fx_muldiv(dy, step, d);
        }
        beam_spot[2] = land_surface(beam_spot[0], beam_spot[1]) + CM(50);
        if (g_ticks % 2 == 0){
          spark_new(beam_spot[0] + spark_about(M(4)), beam_spot[1] + spark_about(M(4)), beam_spot[2] + M(1),
                    spark_about(4000), spark_about(4000), PER_BEAT(900), 34, 140, 0x2AF, SPARK_LIGHT);
          spark_new(beam_spot[0] + spark_about(M(5)), beam_spot[1] + spark_about(M(5)), beam_spot[2] + M(2),
                    spark_about(3000), spark_about(3000), PER_BEAT(650), 48, 420, 0x333, SPARK_PUFF);
        }
        if (beam_burn_cool) --beam_burn_cool;
        else if (us_far(beam_spot[0], beam_spot[1]) < 26 && b->above < M(64)){
          if (boss_hurt(beam_spot[0], beam_spot[1], beam_spot[2], 24)) beam_burn_cool = 34;
        }
      }
      if (!g_giant.open || g_giant.beat >= BEAM_ACTIVE_BEATS) enter_orbit(52);
      break;
    }

    case ACT_HURT: {
      g_giant.open = 0;
      g_giant.z += PER_BEAT(650);
      if (g_giant.beat > 55) enter_orbit(85);
      break;
    }

    case ACT_FALL:                   /* queen_falls */
      break;

    case ACT_CALM: {
      orbit_ang = (orbit_ang + 95) & ANGLE_MASK;
      int tx = LAKE_X + BYDIR(M(110), fx_cos(orbit_ang));
      int ty = LAKE_Y + BYDIR(M(110), fx_sin(orbit_ang));
      steer_to(&g_giant.x, &g_giant.y, &g_giant.z, &g_giant.yaw, tx, ty, LAKE_Z + M(125), PER_BEAT(3600));
      break;
    }

    default:
      enter_orbit(55);
      break;
  }
}

/* ---- Bombs hitting drones, the coolant pool, the clutch, or the Queen ---- */

int queen_hit(struct Lump* l){
  if (g_giant.act == ACT_CALM || g_giant.act == ACT_FALL) return 0;
  /* 1. Bomb on a worker's wings brings it straight down. */
  for (int i = 0; i < SWARM_MAX; ++i){
    struct Worker* w = &swarm[i];
    if (w->state == W_STUCK || w->state == W_STUNNED) continue;
    if (lump_near(l, w->x, w->y, w->z, 38)){
      worker_target_drop(w, i);
      w->state = W_STUNNED;
      w->timer = 220;
      w->vx = w->vy = 0;
      stir = fx_min(100, stir + 24);
      audio_drop(DROP_SAND, 160, 7000);
      spark_burst(w->x, w->y, w->z, PER_BEAT(1300), 16, 44, 380, 0x9CE, SPARK_PUFF);
    }
  }
  /* 2. Dropping a bomb into the Golden Lake stirs it up right away. */
  if (fx_hypot(l->x - LAKE_X, l->y - LAKE_Y) < M(LAKE_R) && l->z < LAKE_Z + M(16)){
    stir = fx_min(100, stir + 55);
    spark_burst(l->x, l->y, LAKE_Z + M(2), PER_BEAT(1900), 22, 54, 170, 0x2DF, SPARK_SPRAY);
  }
  /* 3. Bomb hitting Stage 1 hanging hive clutch blasts it loose (direct bomb bonus!). */
  if (g_giant.stage == 1 && !nest_fallen && lump_near(l, NEST_X, NEST_Y, nest_z + M(12), 42)){
    fell_nest(1);
    return 1;
  }
  /* 4. Direct bomb onto the Queen herself. */
  if (!lump_near(l, g_giant.x, g_giant.y, g_giant.z + M(4), 34)) return 0;
  spark_burst(l->x, l->y, l->z, PER_BEAT(1600), 18, 48, 520, 0x9CE, SPARK_PUFF);
  if (!g_giant.open){
    audio_drop(DROP_SHELL, 150, 6000);
    return 1;
  }
  giant_hit(g_giant.x, g_giant.y, g_giant.z + M(4));
  on_hit_landed();
  return 1;
}

/* ---- Drawing ---- */

/* Draw the hanging or fallen grey-paper nest under the bottle's neck. */
static void nest_draw(struct Frame* f, int awake){
  int nz = awake ? (nest_fallen ? land_ground(NEST_X, NEST_Y) : nest_z) : land_ground(NEST_X, NEST_Y) + NEST_CLEAR;
  int far;
  if (!in_sight(f, NEST_X, NEST_Y, nz + M(28), M(44), &far) || far > M(2000)) return;
  int anim = (awake && nest_fallen) ? NEST_FALL : NEST_HANG;
  int pose = figure_wave(FIG_NEST, anim, g_beats / 16);
  struct FigureDraw* d = figure_add(f, FIG_NEST, pose, NEST_X, NEST_Y, nz);
  if (d){
    figure_turn(d, DEGREES(20), 0, 0);
    d->casts = far < M(700);
    if (awake && nest_target != NONE && g_target[nest_target].flash){
      d->look = LOOK_TINTED;
      d->tint = 0xFFF;
      d->much = 180;
    }
  }
  if (awake && g_giant.stage == 1 && !nest_fallen){
    int gz = land_ground(NEST_X, NEST_Y);
    int pulse = 1300 + (fx_sin(g_beats * 1200) >> 6);
    glow_add(f, NEST_X, NEST_Y, gz + M(2), (short)pulse, 0x6CF, GLOW_RING);
  }
}

/* The Queen, her nest and her workers, also while she sleeps. */
void queen_draw(struct Frame* f){
  int awake = g_giant.who == GIANT_QUEEN;
  int calmed = (st.giants >> GIANT_QUEEN) & 1;
  if (!swarm_ready) swarm_reset();
  if (!awake){
    if (g_ticks % 2 == 0) swarm_beat(0);
  }
  nest_draw(f, awake);

  int qx, qy, qz, qyaw;
  if (awake){
    qx = g_giant.x; qy = g_giant.y; qz = g_giant.z; qyaw = g_giant.yaw;
  } else {
    int a = (g_beats * 90) & ANGLE_MASK;
    qx = LAKE_X + BYDIR(M(90), fx_cos(a));
    qy = LAKE_Y + BYDIR(M(90), fx_sin(a));
    qz = LAKE_Z + M(calmed ? 115 : 68) + (fx_sin(g_beats * 240) * 5);
    qyaw = (a + ANGLE_QUARTER) & ANGLE_MASK;
  }
  int far, falls = awake && g_giant.act == ACT_FALL;
  /* The stirred pool shows itself: a ring grows on it and blinks when that is enough. */
  if (awake && drinks() && stir > 5)
    ring_draw(f, LAKE_X, LAKE_Y, LAKE_Z, 24 + (LAKE_R - 24) * fx_min(stir, STIRRED) / STIRRED, stir >= STIRRED && g_beats & 4 ? 0xFFF : 0x4DF, STROKE_COVERS);
  if ((awake || !calmed) && !(falls && qz <= LAKE_Z - M(GONE_M)) && in_sight(f, qx, qy, qz, M(42), &far) && far < M(2600)){
    int anim = !awake ? QUEEN_FLY
             : g_giant.act == ACT_DRINK ? QUEEN_DRINK
             : g_giant.act == ACT_HURT || falls ? QUEEN_HURT
             : (g_giant.act == ACT_WARN_BEAM || g_giant.act == ACT_BEAM) ? QUEEN_HANG
             : QUEEN_FLY;
    int pose = figure_wave(FIG_QUEEN, anim, g_beats / 5);
    struct FigureDraw* d = figure_add(f, FIG_QUEEN, pose, qx, qy, qz);
    if (d){
      int pitch = awake && g_giant.act == ACT_SWEEP ? -DEGREES(18) : 0;
      figure_turn(d, qyaw, pitch, falls ? g_giant.beat * 520 : 0);
      d->casts = far < M(900);
      if (awake && g_giant.flash){
        d->look = LOOK_TINTED;
        d->tint = 0xFFF;
        d->much = (unsigned char)(g_giant.flash * 9);
      }
      if (awake && g_giant.stage == 2 && !g_giant.over){
        int at[3], dir[3];
        figure_spot(FIG_QUEEN, pose, QUEEN_TAG_CARRY, at, dir);
        int lx = qx + BYDIR(at[0] * 256, d->ahead[0]) - BYDIR(at[1] * 256, d->right[0]) + BYDIR(at[2] * 256, d->up[0]);
        int ly = qy + BYDIR(at[0] * 256, d->ahead[1]) - BYDIR(at[1] * 256, d->right[1]) + BYDIR(at[2] * 256, d->up[1]);
        int lz = qz + BYDIR(at[0] * 256, d->ahead[2]) - BYDIR(at[1] * 256, d->right[2]) + BYDIR(at[2] * 256, d->up[2]);
        struct FigureDraw* ld = figure_add(f, FIG_LENS, figure_first(FIG_LENS, LENS_STAND), lx, ly, lz);
        if (ld){
          figure_turn(ld, qyaw, -DEGREES(35), 0);
          ld->shine = 256;
        }
        if (g_giant.act == ACT_WARN_BEAM){
          int a0[3]; a0[0] = lx; a0[1] = ly; a0[2] = lz;
          int pulse = 950 + (fx_sin(g_beats * 3200) >> 5);
          glow_add(f, lx, ly, lz, (short)pulse, 0xBFF, GLOW_ROUND);
          glow_add(f, lx, ly, lz, (short)(pulse + 600), 0x4DF, GLOW_RING);
          stroke_add(f, a0, beam_spot, 160, 120, 0x8EF, STROKE_LIGHT);
          glow_add(f, beam_spot[0], beam_spot[1], beam_spot[2], 950, 0x7EF, GLOW_RING);
        } else if (g_giant.act == ACT_BEAM && !beam_shaded){
          int a0[3]; a0[0] = lx; a0[1] = ly; a0[2] = lz;
          stroke_add(f, a0, beam_spot, 520, 340, 0x3DF, STROKE_LIGHT);
          stroke_add(f, a0, beam_spot, 220, 140, 0xFFF, STROKE_LIGHT);
          glow_add(f, lx, ly, lz, 1400, 0xFFF, GLOW_ROUND);
          glow_add(f, beam_spot[0], beam_spot[1], beam_spot[2], 1650, 0x2AF, GLOW_ROUND);
          glow_add(f, beam_spot[0], beam_spot[1], beam_spot[2] + CM(40), 760, 0xFFF, GLOW_ROUND);
        }
      }
    }
    if (awake && g_giant.open && !g_giant.over){
      int r = 1450 + (fx_sin(g_beats * 2400) >> 5);
      glow_add(f, qx, qy, qz + M(14), (short)r, 0x7FF, GLOW_RING);
      glow_add(f, qx, qy, qz + M(14), (short)(r >> 1), 0xCFF, GLOW_ROUND);
    }
    if (awake && g_giant.act == ACT_WARN_SWEEP){
      int a0[3], a1[3];
      a0[0] = qx; a0[1] = qy; a0[2] = qz;
      a1[0] = me.bird.x; a1[1] = me.bird.y; a1[2] = me.bird.z;
      glow_add(f, qx, qy, qz, (short)(1400 + (fx_sin(g_beats * 3400) >> 5)), 0x2AF, GLOW_ROUND);
      stroke_add(f, a0, a1, 220, 90, 0x2AF, STROKE_LIGHT);
    }
  }

  int shown = awake ? SWARM_MAX : calmed ? 0 : 6;
  for (int i = 0; i < shown; ++i){
    struct Worker* w = &swarm[i];
    int wf;
    if (!in_sight(f, w->x, w->y, w->z, M(16), &wf) || wf > M(2000)) continue;
    int anim = w->state == W_DIVE ? STRIPED_DIVE
             : w->state == W_STUCK ? STRIPED_STUCK
             : w->state == W_STUNNED ? STRIPED_CRAWL
             : STRIPED_FLY;
    int pose = figure_wave(FIG_STRIPED, anim, g_beats / 3 + i);
    struct FigureDraw* wd = figure_add(f, FIG_STRIPED, pose, w->x, w->y, w->z);
    if (wd){
      figure_turn(wd, w->yaw, w->pitch, 0);
      wd->casts = wf < M(650);
      if (w->target != NONE && g_target[w->target].flash){
        wd->look = LOOK_TINTED;
        wd->tint = 0xFFF;
        wd->much = 180;
      }
    }
    if (awake && w->state == W_FORM){
      int a0[3], a1[3];
      a0[0] = w->x; a0[1] = w->y; a0[2] = w->z;
      a1[0] = me.bird.x; a1[1] = me.bird.y; a1[2] = me.bird.z;
      /* Bright pulsing abdomen flare while buzzing in formation so every diver is unmistakable. */
      int pulse = 860 + (fx_sin(g_beats * 3600 + i * 4096) >> 5);
      glow_add(f, w->x, w->y, w->z, (short)pulse, 0x5EF, GLOW_ROUND);
      glow_add(f, w->x, w->y, w->z, (short)(pulse + 320), 0x2AF, GLOW_RING);
      if (i == 0) stroke_add(f, a0, a1, 160, 75, 0x3DF, STROKE_LIGHT);
    }
  }
}
