/* Mission 8, THE STRIDER: boss fight across the Shallows against a six-legged
 * Thorn walker carrying an armoured fortress on its back, flanked by Needles.
 *
 * Phase 0 (Cannons): four cannons on the walls of the fortress feed its shields
 *   and fire bursts of bolts at whoever comes near. One has to go all round it.
 * Phase 1 (Short the Shields): cut water from a mirror pool into the Strider's
 *   path to short out its shields and trip it, then strike the exposed core
 *   with bombs, missiles, or guns (2 hits).
 * Phase 2 (Claw Joint): the Strider steps around dry trenches; flood a trench
 *   so it blends with the mirror or blast its glowing claw joint during strikes
 *   (2 hits).
 * Phase 3 (The Leap): its carapace cracks and it flees west toward a buried
 *   shell; dig out the shell mouth with the blade so it settles peacefully
 *   (bonus goal), or finish its exposed frame. */
#include "mission.h"
#include "giant.h"
#include "tower.h"
#include "figure_format.h"
#include "figures.h"
#include "spark.h"

#define GUNS 4
#define GUN_HULL 30
#define GUN_CYCLE 420                /* beats between two bursts of one of them */
#define GUN_WARNS 44                 /* so long it glows before */
#define GUN_REACH 560                /* metres */
static int gun[GUNS];                /* targets, NONE: gone */
static int guns_lost;                /* bits: what is gone stays gone when we fall */

#define POOL_COUNT 5
static short pools[POOL_COUNT][2] = {
  {3720, 2080},
  {2850, 2060},
  {3880, 2660},
  {4780, 2120},
  {2420, 2560},
};

/* Find the closest mirror pool to the Tower so the waypoint always points to usable water. */
static void mark_nearest_pool(int slot, int tx, int ty){
  int best = 1 << 30, bi = 0;
  for (int i = 0; i < POOL_COUNT; ++i){
    int px = M(pools[i][0]), py = M(pools[i][1]);
    int d = fx_near_hypot(px - tx, py - ty) >> 16;
    if (d < best){ best = d; bi = i; }
  }
  int px = pools[bi][0], py = pools[bi][1];
  mission_mark(slot, px, py, mission_over(px, py, 10), "POOL");
}

/* The Strider is put where the phase wants it and woken at the right stage. While its cannons stand nothing can hurt
 * it. */
void tower_m_open(void){
  mission.middle[0] = 3350;
  mission.middle[1] = 2180;
  mission.far = 2600;
  /* Magpie rides wing to draw off some of the Darts. */
  int wing = flyer_new(KIND_WING, SIDE_US, 3140, 1940, mission_over(3140, 1940, 130), DEGREES(352));
  if (wing != NONE){
    flyer_name(wing, NAME_MAGPIE);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
  tower_open();
  if (!mission.beats) guns_lost = 0;
  for (int i = 0; i < GUNS; ++i) gun[i] = NONE;
  tower_guarded = !mission.phase;
  if (mission.phase >= 3) tower_place(M(2620), M(2560), DEGREES(180));
  else tower_place(M(3660), M(1900), DEGREES(100));
  giant_wake(GIANT_TOWER);
  tower_set_stage(fx_max(0, mission.phase - 1));
}

/* Outside the mission it is not guarded, and it sleeps. */
void tower_m_shut(void){
  tower_guarded = 0;
  giant_sleep();
}

/* One of the cannons: it glows, then throws three bolts at where we shall be. */
static void gun_fires(int i, struct Target* t){
  int beat = (mission.since + i * 71) % GUN_CYCLE;
  if (beat != GUN_WARNS && beat != GUN_WARNS + 9 && beat != GUN_WARNS + 18) return;
  if (us_near(t->x, t->y, t->z) > GUN_REACH) return;
  int from[3], at[3];
  from[0] = t->x;
  from[1] = t->y;
  from[2] = t->z;
  int time = shot_lead(from, NULL, PER_BEAT(23000), TARGET_ME, at);
  int miss = M(7);
  if (!time) return;
  for (int k = 0; k < 3; ++k) at[k] = (at[k] + spark_about(miss) - from[k]) / time;
  shot_new(SHOT_GUN, gun[i], from[0], from[1], from[2], at[0], at[1], at[2], NONE);
}

/* How many of them are left. */
static int guns_beat(void){
  int n = 0;
  for (int i = 0; i < GUNS; ++i){
    if (guns_lost >> i & 1) continue;
    int at[3];
    tower_gun_where(i, at);
    if (gun[i] == NONE){
      gun[i] = target_new(KIND_FLAK, SIDE_FOE, NONE, GUN_HULL, M(17), 350);
      if (gun[i] == NONE) continue;
      g_target[gun[i]].bits |= TARGET_GOAL;
      g_target[gun[i]].x = at[0];
      g_target[gun[i]].y = at[1];
      g_target[gun[i]].z = at[2];
    }
    struct Target* t = &g_target[gun[i]];
    if (!t->hull){
      guns_lost |= 1 << i;
      fx_burst(BLAST_LARGE | BLAST_THORN, t->x, t->y, t->z, 0, 0, 0);
      spark_burst(t->x, t->y, t->z, PER_BEAT(2200), 18, 60, 200, 0xF5E, SPARK_LIGHT);
      audio_shot(SFX_BLAST_MED, us_near(t->x, t->y, t->z), 0);
      target_gone(gun[i]);
      gun[i] = NONE;
      continue;
    }
    t->vx = at[0] - t->x;
    t->vy = at[1] - t->y;
    t->vz = at[2] - t->z;
    t->x = at[0];
    t->y = at[1];
    t->z = at[2];
    gun_fires(i, t);
    ++n;
  }
  return n;
}

/* Update the boss health bar across all three stages (6 total hits). */
static void update_bar(void){
  if (g_giant.over){
    mission_bar(NULL, 0);
    return;
  }
  int rem = fx_max(0, (2 - g_giant.stage) * 2 + g_giant.hits);
  mission_bar("THE STRIDER", fx_clamp(rem * 256 / 6, 0, 256));
}

/* First its four cannons, then its three stages as in tower.c, with company from the air all the while. */
void tower_m_beat(void){
  static int dart_wave;
  /* Re-wake the Strider on the first live beat after a checkpoint respawn (giant_wake skips while me.falling). */
  if (!me.falling && g_giant.who != GIANT_TOWER && !g_giant.over && !(st.giants >> GIANT_TOWER & 1)){
    giant_wake(GIANT_TOWER);
    tower_set_stage(fx_max(0, mission.phase - 1));
  }
  int tx, ty, tz, tyaw;
  int stage, open, wk, wl;
  tower_where(&tx, &ty, &tz, &tyaw);
  tower_state(&stage, &open, &wk, &wl);
  update_bar();

  /* Whoever turns round for another run meets somebody on the way back. */
  if (mission.phase && EVERY(17) && !AT(0) && !g_giant.over && flyers_left(SIDE_FOE) < 2){
    int x = tx > me.bird.x ? (me.bird.x >> 16) - 620 : (me.bird.x >> 16) + 620, y = me.bird.y >> 16;
    flyer_squad(KIND_SPARROW, SIDE_FOE, g_skill < 110 ? 1 : 2, x, y, mission_over(x, y, 170), tx > me.bird.x ? 0 : ANGLE_HALF, ORDER_FREE, NONE, NULL);
  }
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(3000, 1980, 130, 352);
      goal_set(0, "CANNONS", GUNS);
      flyer_squad(g_skill < 160 ? KIND_SPARROW : KIND_DART, SIDE_FOE, 2, 3680, 1960, mission_over(3680, 1960, 150), DEGREES(180), ORDER_FREE, NONE, NULL);
      say(HUD_HERON, "THORN STRIDER ON THE SHALLOWS.\nFOUR CANNONS FEED ITS SHIELDS.");
    }
    int left = guns_beat();
    goal_count(0, GUNS - left);
    if (EVERY(25) && !AT(0) && flyers_left(SIDE_FOE) < 2)
      flyer_squad(KIND_SPARROW, SIDE_FOE, 2, 4300, 2150, mission_over(4300, 2150, 190), DEGREES(185), ORDER_FREE, NONE, NULL);
    if (!left){
      tower_guarded = 0;
      mission_next();
    }
  } else if (mission.phase == 1){
    if (AT(0)){
      dart_wave = 0;
      mission_start(3200, 1980, 130, 352);
      goal_set(0, "SHIELDS", 2);
      flyer_squad(KIND_DART, SIDE_FOE, 2, 3680, 1960, mission_over(3680, 1960, 150), DEGREES(180), ORDER_FREE, NONE, NULL);
      mission_supply(2700, 1900, 130);
      say(HUD_HERON, "NOW FLOOD ITS PATH\nOR HIT ITS JOINTS.");
    }
    if (AT(7)) say(HUD_MAGPIE, "NEEDLES OVERHEAD.\nWATER SHORTS ITS SHIELDS OUT.");
    if (open > 0){
      int sx, sy, sz;
      tower_soft_where(&sx, &sy, &sz);
      mission_mark(0, sx >> 16, sy >> 16, sz >> 16, "HIT");
    } else {
      mark_nearest_pool(0, tx, ty);
    }
    int done = g_giant.stage > 0 ? 2 : 2 - g_giant.hits;
    goal_count(0, fx_clamp(done, 0, 2));
    if (g_giant.stage >= 1){
      mission_points(800, "TRIPPED");
      mission_next();
    }
  } else if (mission.phase == 2){
    if (AT(0)){
      dart_wave = 0;
      mission_start(3100, 2240, 140, 0);
      mission_supply(2700, 2350, 130);
      goal_set(0, "CARAPACE", 2);
      mission_shout("STAGE 2");
      flyer_squad(KIND_DART, SIDE_FOE, 3, 3920, 2180, mission_over(3920, 2180, 170), DEGREES(200), ORDER_FREE, NONE, NULL);
      say(HUD_HERON, "IT STEPS ROUND DRY CRATERS.\nFLOOD A CRATER OR HIT THE CLAW JOINT.");
    }
    /* One extra pair of Darts if the player clears the first wave early. */
    if (!dart_wave && mission.since > 1200 && flyers_left(SIDE_FOE) == 0){
      dart_wave = 1;
      flyer_squad(KIND_DART, SIDE_FOE, 2, 4200, 1980, mission_over(4200, 1980, 180), DEGREES(170), ORDER_FREE, NONE, NULL);
    }
    if (open > 0 && wk == TOWER_WARN_NONE){
      int sx, sy, sz;
      tower_soft_where(&sx, &sy, &sz);
      mission_mark(0, sx >> 16, sy >> 16, sz >> 16, "HIT");
    } else if (wk >= TOWER_WARN_SMASH && wk <= TOWER_WARN_THROW){
      int jx, jy, jz;
      tower_claw_joint_where(&jx, &jy, &jz);
      mission_mark(0, jx >> 16, jy >> 16, jz >> 16, "CLAW");
    } else {
      mark_nearest_pool(0, tx, ty);
    }
    int done = g_giant.stage > 1 ? 2 : 2 - g_giant.hits;
    goal_count(0, fx_clamp(done, 0, 2));
    if (g_giant.stage >= 2){
      mission_points(1000, "SHELL CRACKED");
      mission_next();
    }
  } else {
    if (AT(0)){
      mission_start(2820, 2520, 130, 170);
      goal_set(0, "STRIDER", 1);
      mission_shout("FINAL STAGE");
      int need = fx_clamp(3 - flyers_left(SIDE_FOE), 1, 3);
      flyer_squad(KIND_DART, SIDE_FOE, need, 2320, 2540, mission_over(2320, 2540, 150), DEGREES(0), ORDER_FREE, NONE, NULL);
      say(HUD_MAGPIE, "IT DROPPED THE FORTRESS!\nBOMB THAT SHELL OPEN OR FINISH IT.");
    }
    int shx, shy;
    tower_shell_pos(&shx, &shy);
    mission_mark(0, (shx >> 16) + 44, shy >> 16, mission_over((shx >> 16) + 44, shy >> 16, 10), "SHELL");
    mission_mark(1, tx >> 16, ty >> 16, (tz >> 16) + 18, "STRIDER");
    if (g_giant.over > 0){
      goal_count(0, 1);
      mission_mark(0, 0, 0, 0, NULL);
      mission_mark(1, 0, 0, 0, NULL);
      if (tower_settled()){
        mission.bonus = 1;
        mission_points(1500, "NEW SHELL");
        say_now(HUD_HERON, "IT TOOK THE EMPTY SHELL.\nTHE CITADEL IS CLEAR.");
      } else {
        mission.bonus = -1;
        mission_points(1200, "STRIDER DOWN");
        say_now(HUD_MAGPIE, "STRIDER DOWN.\nONE LESS THORN FORTRESS ON LEGS.");
      }
      struct Shot end_shot;
      shot_round(&end_shot, tx, ty, tz + M(24), tyaw - DEGREES(40), DEGREES(75), 240, 75, 210);
      scene_play(&end_shot, 1, NULL);
      mission_won();
    }
  }
}

/* The cannons on its wall, which light up before they fire. */
void tower_m_draw(struct Frame* f){
  if (mission.phase) return;
  for (int i = 0; i < GUNS; ++i){
    if (gun[i] == NONE) continue;
    struct Target* t = &g_target[gun[i]];
    int far;
    if (!t->hull || !in_sight(f, t->x, t->y, t->z, M(24), &far) || far > M(1900)) continue;
    int warns = (mission.since + i * 71) % GUN_CYCLE < GUN_WARNS + 18, dx = me.bird.x - t->x, dy = me.bird.y - t->y;
    struct FigureDraw* d = figure_add(f, FIG_TURRET, figure_wave(FIG_TURRET, warns ? TURRET_FIRE : TURRET_STAND, g_beats / 4), t->x, t->y, t->z);
    figure_turn(d, fx_atan2(dy, dx), fx_atan2(me.bird.z - t->z, fx_near_hypot(dx, dy)), 0);
    d->scale = 420;
    if (warns) d->lamps = TURRET_LAMP_MUZZLE;
    glow_add(f, t->x, t->y, t->z, t->flash || warns ? 4400 : 2300, t->flash || warns ? 0xFFF : 0xF5E, GLOW_ROUND);
  }
}
