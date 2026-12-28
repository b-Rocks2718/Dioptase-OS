/* Mission test pilot for N5's five arcade war missions (M20 Queen in Stripes,
 * M17 Wasp Weather, M18 Ice Block, M15 Green Hall, M13 Below the Radar).
 * Uses only the real keyboard controls via bot_air.h helpers and observable HUD/world state.
 */
#include "bot_air.h"
#include "../../queen.h"
#include "../../giant.h"
#include "../../glass.h"
#include "../../lump.h"
#include "../../land_load.h"

static unsigned n5_rng = 1;
static int n5_roll_cd;
static int n5_last_mission;
static int n5_extend_beats;
static int n5_extend_yaw;

/* The nearest target of a kind and a side (KIND_NONE, NONE: any) that can be hit, NONE if there is none. */
static int find_target(int kind, int side, int require_goal){
  struct Bird* b = &me.bird;
  int best = NONE, best_d = 0x7fffffff;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull) continue;
    if (kind != KIND_NONE && t->kind != kind) continue;
    if (side != NONE && t->side != side) continue;
    if (t->bits & (TARGET_CLOSED | TARGET_HIDDEN)) continue;
    if (require_goal && !(t->bits & TARGET_GOAL)) continue;
    int d = fx_near_hypot(t->x - b->x, t->y - b->y) + fx_abs(t->z - b->z);
    if (d < best_d){ best_d = d; best = i; }
  }
  return best;
}

/* Fly an extending leg away from a target/point so the next pass comes in straight. */
static int extend_from(int tx, int ty, int alt_z, int want_far){
  struct Bird* b = &me.bird;
  int far = fx_hypot(b->x - tx, b->y - ty) >> 16;
  if (far >= want_far) n5_extend_beats = 0;
  int ax = tx + BYDIR(M(want_far + 160), fx_cos(n5_extend_yaw));
  int ay = ty + BYDIR(M(want_far + 160), fx_sin(n5_extend_yaw));
  return bot_air_to(ax, ay, alt_z, IN_PUSH);
}

/* Straight-line attack run on a slow or stationary target (giant spot, depot, dish, core). */
static int attack_run(int t, int* pressed, int safe_z){
  struct Bird* b = &me.bird;
  struct Target* q = &g_target[t];
  int dx = q->x - b->x, dy = q->y - b->y;
  int far = fx_hypot(dx, dy) >> 16;
  int off = fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx)));
  if (n5_extend_beats > 0){
    --n5_extend_beats;
    return extend_from(q->x, q->y, fx_max(safe_z, q->z + M(70)), 370);
  }
  if (far < 130 && off > DEGREES(26)){
    n5_extend_beats = 135;
    n5_extend_yaw = fx_atan2(b->y - q->y, b->x - q->x);
    return extend_from(q->x, q->y, fx_max(safe_z, q->z + M(70)), 370);
  }
  int h = bot_air_attack(t, pressed);
  if (far < 420 && off < DEGREES(20)) h = (h & ~IN_PUSH) | IN_BRAKE;
  if (b->z < safe_z) h = (h & ~IN_DOWN) | IN_UP;
  return h;
}

/* Straight pass over a ground spot (for raising sand, skimming a lake, or cutting a channel). */
static int pass_over(int tx, int ty, int pass_z, int hold_key, int hold_r){
  struct Bird* b = &me.bird;
  int dx = tx - b->x, dy = ty - b->y;
  int far = fx_hypot(dx, dy) >> 16;
  int off = fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx)));
  if (n5_extend_beats > 0){
    --n5_extend_beats;
    return extend_from(tx, ty, pass_z + M(45), 260);
  }
  if (far < 110 && off > DEGREES(42)){
    n5_extend_beats = 105;
    n5_extend_yaw = fx_atan2(b->y - ty, b->x - tx);
    return extend_from(tx, ty, pass_z + M(45), 260);
  }
  int extra = (far < hold_r && off < DEGREES(55)) ? hold_key : 0;
  return bot_air_to(tx, ty, pass_z, extra);
}

/* ---- Mission 20: QUEEN IN STRIPES ---- */

static int fly_queen(int* pressed){
  struct Bird* b = &me.bird;
  struct QueenInfo qi;
  queen_info(&qi);
  int sk = bot_air_skill;
  if (sk == BOT_BLIND) return 0;

  /* 1. React to incoming divers, Queen sweeps, or active burning beam. */
  int dodge_r = sk == BOT_CAREFUL ? 86 : sk == BOT_MIDDLING ? 62 : 44;
  int dodge_p = sk == BOT_CAREFUL ? 96 : sk == BOT_MIDDLING ? 64 : 36;
  if (qi.threat_dist < dodge_r && n5_roll_cd <= 0 && !b->rolling && !b->looping){
    if ((int)fx_random(&n5_rng, 100) < dodge_p){
      *pressed |= IN_ROLL;
      n5_roll_cd = sk == BOT_CAREFUL ? 32 : sk == BOT_MIDDLING ? 66 : 110;
    } else {
      n5_roll_cd = 28;
    }
  }

  /* 3. Stage 1 hanging clutch: careful bombs it for the bonus, others shoot it. */
  if (qi.stage == 1 && !qi.nest_fallen){
    if (sk == BOT_CAREFUL && ((arms.special[0] == ARM_BOMBS && arms.left[0]) || (arms.special[1] == ARM_BOMBS && arms.left[1]))){
      if (arms.special[arms.which] != ARM_BOMBS && g_ticks % 10 == 0) *pressed |= IN_SWAP;
      int aim[3];
      if (arms.special[arms.which] == ARM_BOMBS && lump_aim(aim) &&
          fx_hypot(aim[0] - qi.nest_x, aim[1] - qi.nest_y) < M(38))
        *pressed |= IN_DROP;
      return pass_over(qi.nest_x, qi.nest_y, qi.nest_z + M(72), IN_BRAKE, 260);
    }
    if (arms.special[arms.which] != ARM_SWARM && arms.special[1 - arms.which] == ARM_SWARM && (g_ticks % 20 == 0))
      *pressed |= IN_SWAP;
    if (qi.nest_target != NONE && g_target[qi.nest_target].hull)
      return attack_run(qi.nest_target, pressed, qi.lake_z + M(32));
  }

  /* Ensure swarm missiles are selected for aerial hits. */
  if (arms.special[arms.which] != ARM_SWARM && arms.special[1 - arms.which] == ARM_SWARM && (g_ticks % 20 == 0))
    *pressed |= IN_SWAP;

  /* 2. Whenever the Queen is open, run clean attack passes on her giant_spot target! */
  if (qi.open > 0){
    int gt = find_target(KIND_GIANT, SIDE_FOE, 0);
    if (gt != NONE){
      int safe_z = (qi.stage == 2 && sk == BOT_CAREFUL) ? land_surface(b->x, b->y) + M(76) : qi.lake_z + M(24);
      return attack_run(gt, pressed, safe_z);
    }
  }

  /* 4. Stage 0 (or Stage 1 after nest falls): skim the Golden Lake to draw her down. */
  if (qi.stage == 0 || (qi.stage == 1 && qi.nest_fallen)){
    if (qi.stir < 65 && (sk == BOT_CAREFUL || (g_ticks / 150) % 2 == 0))
      return pass_over(qi.lake_x, qi.lake_y, qi.lake_z + M(16), IN_BRAKE, 120);
  }

  /* 5. Otherwise engage airborne striped workers or orbit ready above the Golden Lake. */
  int wt = find_target(KIND_WASP, SIDE_WILD, 0);
  if (wt != NONE) return bot_air_attack(wt, pressed);
  int ang = (g_ticks * 160) & ANGLE_MASK;
  int ox = qi.lake_x + BYDIR(M(340), fx_cos(ang));
  int oy = qi.lake_y + BYDIR(M(340), fx_sin(ang));
  int oz = qi.lake_z + M(qi.stage == 2 ? 125 : 90);
  return bot_air_to(ox, oy, oz, 0);
}

/* ---- Mission 17: HIVE WEATHER ---- */

int wasp_storm(int* at);

/* Keys for HIVE WEATHER; 0 where the ordinary pilot does as well. */
static int fly_wasp(int* pressed){
  struct Bird* b = &me.bird;
  int sk = bot_air_skill;
  if (sk == BOT_BLIND) return 0;

  /* Defensive roll on missile lock OR sustained gun hits (scales cleanly by skill). */
  int dodge_p = sk == BOT_CAREFUL ? 96 : sk == BOT_MIDDLING ? 62 : 16;
  int danger = (arms.warned && arms.warned < 30) || (me.stung > (sk == BOT_CAREFUL ? 16 : sk == BOT_MIDDLING ? 44 : 85));
  if (danger && n5_roll_cd <= 0 && !b->rolling && !b->looping){
    if ((int)fx_random(&n5_rng, 100) < dodge_p){
      *pressed |= IN_ROLL;
      n5_roll_cd = sk == BOT_CAREFUL ? 32 : 56;
    } else n5_roll_cd = 32;
  }

  /* The storm follows us: circle over the tanker that is nearest to it until it comes, and go on to the next. */
  if (mission.phase == 2){
    int at[3], best = NONE, least = 1 << 30;
    wasp_storm(at);
    for (int i = 1; i < TARGETS; ++i){
      struct Target* q = &g_target[i];
      if (!q->hull || q->kind != KIND_TRUCK || !(q->bits & TARGET_GOAL)) continue;
      int far = fx_near_hypot(q->x - at[0], q->y - at[1]);
      if (far < least){
        least = far;
        best = i;
      }
    }
    if (best != NONE){
      struct Target* q = &g_target[best];
      int near = fx_near_hypot(at[0] - b->x, at[1] - b->y);
      int yaw = fx_atan2(q->y - at[1], q->x - at[0]);
      int past = near < M(150 + 40 * sk) ? 260 : 30 + sk * 40;
      int held = bot_air_to(q->x + BYDIR(M(past), fx_cos(yaw)), q->y + BYDIR(M(past), fx_sin(yaw)), q->z + M(85), 0);
      return near < M(130) ? held & ~IN_BRAKE : held | (near > M(260) ? IN_BRAKE : 0);
    }
  }

  /* Careful prioritizes fast Needles and Blooms first, then rim pumps, then Thornlings. */
  int dt = find_target(KIND_DART, SIDE_FOE, 1);
  int kt = find_target(KIND_KETTLE, SIDE_FOE, 1);
  int st = find_target(KIND_SPARROW, SIDE_FOE, 1);
  int gt = find_target(KIND_DEPOT, SIDE_FOE, 1);
  if (gt == NONE) gt = find_target(KIND_BUNKER, SIDE_FOE, 1);

  if (sk == BOT_CAREFUL){
    if (dt != NONE) return bot_air_attack(dt, pressed);
    if (kt != NONE) return bot_air_attack(kt, pressed);
    if (gt != NONE) return attack_run(gt, pressed, M(460));
    if (st != NONE) return bot_air_attack(st, pressed);
  } else {
    if (gt != NONE) return attack_run(gt, pressed, M(450));
    if (dt != NONE) return bot_air_attack(dt, pressed);
    if (kt != NONE) return bot_air_attack(kt, pressed);
    if (st != NONE) return bot_air_attack(st, pressed);
  }

  int ang = (g_ticks * 160) & ANGLE_MASK;
  return bot_air_to(M(1810) + BYDIR(M(340), fx_cos(ang)), M(7660) + BYDIR(M(340), fx_sin(ang)), M(560), 0);
}

/* ---- Mission 18: ICE BLOCK ---- */

/* The nearest clutch that is still frozen in, NONE. */
static int frozen(void){
  int best = NONE, least = 0x7fffffff;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->kind != KIND_DEPOT || (t->bits & (TARGET_CLOSED | TARGET_GOAL)) != (TARGET_CLOSED | TARGET_GOAL)) continue;
    int d = fx_near_hypot(t->x - me.bird.x, t->y - me.bird.y);
    if (d < least){
      least = d;
      best = i;
    }
  }
  return best;
}

/* A long pass from well above with the lance on it. */
static int thaw_run(int t){
  struct Bird* b = &me.bird;
  struct Target* q = &g_target[t];
  int dx = q->x - b->x, dy = q->y - b->y;
  int far = fx_hypot(dx, dy) >> 16, off = fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx)));
  if (n5_extend_beats > 0){
    --n5_extend_beats;
    return extend_from(q->x, q->y, q->z + M(150), 480);
  }
  if (far < 150 || b->above < M(36)){
    n5_extend_beats = 150;
    n5_extend_yaw = fx_atan2(-dy, -dx);
    return extend_from(q->x, q->y, q->z + M(150), 480);
  }
  int hold = far < 620 && off < DEGREES(10) ? IN_BRAKE | (arms.hot ? 0 : IN_DROP) : 0;
  return bot_air_to(q->x, q->y, q->z, hold);
}

/* The same for ICE BLOCK, with the lance. */
static int fly_ice(int* pressed){
  struct Bird* b = &me.bird;
  int sk = bot_air_skill;
  if (sk == BOT_BLIND) return 0;

  /* Defensive roll when hit or warned. */
  int dodge_p = sk == BOT_CAREFUL ? 95 : sk == BOT_MIDDLING ? 56 : 16;
  int danger = (arms.warned && arms.warned < 30) || (me.stung > (sk == BOT_CAREFUL ? 18 : sk == BOT_MIDDLING ? 48 : 85));
  if (danger && n5_roll_cd <= 0 && !b->rolling && !b->looping){
    if ((int)fx_random(&n5_rng, 100) < dodge_p){
      *pressed |= IN_ROLL;
      n5_roll_cd = sk == BOT_CAREFUL ? 34 : 58;
    } else n5_roll_cd = 32;
  }

  /* Keep ARM_LANCE selected in slot 0. */
  if (arms.special[arms.which] != ARM_LANCE && arms.special[1 - arms.which] == ARM_LANCE && g_ticks % 12 == 0)
    *pressed |= IN_SWAP;

  /* Phase 1: melt the W4 East Ice Dam (2040, 6800) with safe sunlit Lance passes,
   * then watch the roaring glacial river sweep the Thorn valley camp away! */
  if (mission.phase == 1 && hud.mark[0].x == 2040){
    int tx = M(2040), ty = M(6800), tz = M(430);
    int dx = tx - b->x, dy = ty - b->y;
    int far = fx_hypot(dx, dy) >> 16;
    int off = fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx)));
    if (n5_extend_beats > 0){
      --n5_extend_beats;
      return extend_from(tx, ty, M(560), 460);
    }
    if (far < 210 || b->above < M(58)){
      n5_extend_beats = 135;
      n5_extend_yaw = DEGREES(350); /* extend east in clear sun for west-bound Lance run */
      return extend_from(tx, ty, M(560), 460);
    }
    int hold = 0;
    if (far < 580 && off < DEGREES(14)){
      hold |= IN_BRAKE;
      if (!arms.hot) hold |= IN_DROP;
    }
    int h = bot_air_to(tx, ty, tz, hold);
    if (b->above < M(64)) h = (h & ~IN_DOWN) | IN_UP;
    return h;
  }

  /* Phase 1 after dam melts: fight the Thorn counterattack while the flood sweeps the camp! */
  if (mission.phase == 1){
    int ft = find_target(KIND_DART, SIDE_FOE, 0);
    if (ft == NONE) ft = find_target(KIND_KETTLE, SIDE_FOE, 0);
    if (ft == NONE) ft = find_target(KIND_SPARROW, SIDE_FOE, 0);
    if (ft != NONE) return bot_air_attack(ft, pressed);
    if (sk == BOT_CAREFUL && mission.bonus == 0 && mission.since < 60 * 35){
      int ang = (g_ticks * 140) & ANGLE_MASK;
      return bot_air_to(M(2040) + BYDIR(M(420), fx_cos(ang)), M(6800) + BYDIR(M(420), fx_sin(ang)), M(640), 0);
    }
  }

  /* General combat: engage air threats first when careful, then marked ground objectives. */
  int dt = find_target(KIND_DART, SIDE_FOE, 1);
  int kt = find_target(KIND_KETTLE, SIDE_FOE, 1);
  int st = find_target(KIND_SPARROW, SIDE_FOE, 1);
  int gt = find_target(KIND_DEPOT, SIDE_FOE, 1);
  if (gt == NONE) gt = find_target(KIND_BUNKER, SIDE_FOE, 1);
  if (gt == NONE) gt = find_target(KIND_TANK, SIDE_FOE, 1);
  if (gt == NONE) gt = find_target(KIND_TRUCK, SIDE_FOE, 1);
  int cold = mission.phase ? NONE : frozen();

  if (sk == BOT_CAREFUL){
    if (dt != NONE) return bot_air_attack(dt, pressed);
    if (kt != NONE) return bot_air_attack(kt, pressed);
    if (st != NONE) return bot_air_attack(st, pressed);
    if (gt != NONE) return attack_run(gt, pressed, M(460));
    if (cold != NONE) return thaw_run(cold);
  } else {
    if (gt != NONE) return attack_run(gt, pressed, M(455));
    if (cold != NONE) return thaw_run(cold);
    if (dt != NONE) return bot_air_attack(dt, pressed);
    if (kt != NONE) return bot_air_attack(kt, pressed);
    if (st != NONE) return bot_air_attack(st, pressed);
  }

  int ang = (g_ticks * 160) & ANGLE_MASK;
  return bot_air_to(M(1980) + BYDIR(M(340), fx_cos(ang)), M(7020) + BYDIR(M(340), fx_sin(ang)), M(570), 0);
}

/* Entry point called by A5's bot_air.c when running any of N5's missions. */
int bot_mission_n5(int* pressed){
  if (n5_roll_cd > 0) --n5_roll_cd;
  if (mission.number != n5_last_mission){
    n5_last_mission = mission.number;
    n5_roll_cd = 0;
    n5_extend_beats = 0;
  }
  if (mission.number == 20) return fly_queen(pressed);
  if (mission.number == 17) return fly_wasp(pressed);
  if (mission.number == 18) return fly_ice(pressed);
  return bot_air_attack(NONE, pressed);
}
