/* What the test pilot (bot_air.c) has to know of the missions 3 and 8: the Runner and the Strider. */
#include "host.h"
#include "bot_air.h"
#include "../../game.h"
#include "../../mission.h"
#include "../../giant.h"
#include "../../tower.h"
#include "../../lump.h"
#include "../../land_load.h"
#include "../../plat.h"
#include "../../save.h"
#include "../../course.h"
#include "../../scene.h"

#define N3_CAREFUL 0
#define N3_MIDDLING 1
#define N3_CARELESS 2
#define N3_BLIND 3

/* How well a test pilot of these missions sees and aims. */
struct N3Profile {
  const char* name;
  int delay;                         /* beats after warning before reacting */
  int miss_mod;                      /* overlook 1 in miss_mod warnings; 0 never */
  int aim_jitter;                    /* degrees of slop when lining up shots */
};

static struct N3Profile n3_profiles[4] = {
  {"careful",  12, 0,  1},
  {"middling", 22, 6,  3},
  {"careless", 36, 2,  7},
  {"blind",   999, 1, 10},
};

static int n3_skill = N3_CAREFUL;
static unsigned n3_rng = 1337u;
static int n3_prev_warn;
static int n3_warn_age;
static int n3_warn_missed;
static int n3_dig_phase;
static int n3_dig_timer;
static int n3_dig_retries;
static int n3_trench_x;
static int n3_trench_y;
static int n3_water_x;
static int n3_water_y;
static int n3_shell_pass;

/* Forgets the last flight; the same seed flies the same way again. */
void bot_n3_open(int skill, unsigned seed){
  n3_skill = fx_clamp(skill, 0, 3);
  n3_rng = seed * 2654435761u + 31u;
  n3_prev_warn = TOWER_WARN_NONE;
  n3_warn_age = 0;
  n3_warn_missed = 0;
  n3_dig_phase = 0;
  n3_dig_timer = 0;
  n3_dig_retries = 0;
  n3_trench_x = n3_trench_y = 0;
  n3_water_x = n3_water_y = 0;
  n3_shell_pass = 0;
}

/* Steer toward (gx, gy, goal_z) in 16.16 absolute metres, avoiding terrain collisions. */
static int n3_steer(int gx, int gy, int goal_z, int hold_extra){
  struct Bird* b = &me.bird;
  int want = fx_atan2(gy - b->y, gx - b->x);
  int off = fx_turn(b->yaw, want);
  int k = hold_extra;
  if (off > DEGREES(3) - b->bank / 6) k |= IN_LEFT;
  else if (off < -DEGREES(3) - b->bank / 6) k |= IN_RIGHT;
  int look = 55;
  int ax = b->x + BYDIR(M(look), fx_cos(b->yaw));
  int ay = b->y + BYDIR(M(look), fx_sin(b->yaw));
  int floor_min = fx_max(land_surface(b->x, b->y), land_surface(ax, ay)) + M(16);
  if (goal_z < floor_min) goal_z = floor_min;
  int rise = goal_z - b->z - b->climb * 55;
  if (rise > M(2)) k |= IN_UP;
  else if (rise < -M(2)) k |= IN_DOWN;
  return k;
}

/* Shoot at a target with the hands of everybody else (bot_air.c: late, shaky, now and then absent), a little boost if it is
 * far off, and the missiles taken in hand. */
static int n3_attack_target(int slot, int* pressed){
  struct Bird* b = &me.bird;
  struct Target* t = &g_target[slot];
  int far = fx_hypot3(t->x - b->x, t->y - b->y, t->z - b->z);
  int k = bot_air_attack(slot, pressed);
  if (far > M(450) && b->boost > 80) k = (k & ~IN_BRAKE) | IN_PUSH;
  int mis_slot = arms.special[0] == ARM_MISSILES ? 0 : arms.special[1] == ARM_MISSILES ? 1 : -1;
  if (mis_slot >= 0 && arms.which != mis_slot) *pressed |= IN_SWAP;
  return k;
}

/* Whoever has come too near a giant flies on until there is room to turn, and only then comes back: 1 meanwhile. */
static int n3_out(int far, int near, int enough){
  static int out, last;
  if (g_ticks != last + 1) out = 0;
  last = g_ticks;
  if (far < M(near)) out = 1;
  else if (far > M(enough)) out = 0;
  return out;
}

/* Straight on at this height with boost, so many keys (IN_*). */
static int n3_away(int z){
  struct Bird* b = &me.bird;
  return n3_steer(b->x + BYDIR(M(500), fx_cos(b->yaw)), b->y + BYDIR(M(500), fx_sin(b->yaw)), z, IN_PUSH);
}

/* Find the nearest open giant spot target slot, or NONE. */
static int n3_open_giant_spot(void){
  struct Bird* b = &me.bird;
  int best = NONE, least = 1 << 30;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->kind != KIND_GIANT || (t->bits & TARGET_CLOSED)) continue;
    int d = fx_hypot3(t->x - b->x, t->y - b->y, t->z - b->z);
    if (d < least){ least = d; best = i; }
  }
  return best;
}

/* Find the nearest enemy flyer within range_m metres, or NONE. */
static int n3_nearest_foe_air(int range_m){
  struct Bird* b = &me.bird;
  int best = NONE, least = M(range_m);
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side != SIDE_FOE || (t->bits & (TARGET_GROUND | TARGET_HIDDEN | TARGET_CLOSED))) continue;
    if (t->kind == KIND_GIANT || t->kind == KIND_MINE) continue;
    int d = fx_hypot3(t->x - b->x, t->y - b->y, t->z - b->z);
    if (d < least){ least = d; best = i; }
  }
  return best;
}

/* Mission 8: THE WALKING TOWER autopilot. */
static int bot_m8(int* pressed){
  struct N3Profile* pr = &n3_profiles[n3_skill];
  struct Bird* b = &me.bird;
  int tx, ty, tz, tyaw;
  int stage, open, wk, wl;
  tower_where(&tx, &ty, &tz, &tyaw);
  tower_state(&stage, &open, &wk, &wl);
  int far_t = fx_hypot(tx - b->x, ty - b->y) >> 16;
  /* The cannons on its walls first: those that one sees. */
  if (!mission.phase){
    int best = NONE, least = 1 << 30;
    for (int i = 1; i < TARGETS; ++i){
      struct Target* t = &g_target[i];
      if (!t->hull || t->kind != KIND_FLAK) continue;
      int d = fx_near_hypot(t->x - b->x, t->y - b->y) + M(fx_abs(fx_turn(b->yaw, fx_atan2(t->y - b->y, t->x - b->x))) / 60);
      if (d < least){ least = d; best = i; }
    }
    if (arms.warned && arms.warned < 24 && n3_skill < N3_CARELESS && arms.flares) *pressed |= IN_FLARE;
    int dart = n3_nearest_foe_air(420);
    if (best == NONE || (dart != NONE && !n3_skill)) return n3_attack_target(dart, pressed);
    if (n3_out(fx_near_hypot(tx - b->x, ty - b->y), 150, 620)) return n3_away(tz + M(110));
    return n3_attack_target(best, pressed);
  }

  /* Track warning telegraph age and overlook probability. */
  if (wk != n3_prev_warn){
    int same = (n3_prev_warn == TOWER_WARN_SMASH && wk == TOWER_HAZARD_WAVE) ||
               (n3_prev_warn == TOWER_WARN_THROW && wk == TOWER_HAZARD_BALL);
    n3_prev_warn = wk;
    if (!same){
      n3_warn_age = 0;
      if (wk >= TOWER_WARN_SMASH && wk <= TOWER_WARN_THROW)
        n3_warn_missed = pr->miss_mod > 0 && (fx_random(&n3_rng, pr->miss_mod) == 0);
      else if (wk == TOWER_WARN_NONE)
        n3_warn_missed = 0;
    }
  } else if (wk != TOWER_WARN_NONE){
    ++n3_warn_age;
  }

  /* 1. Flares/barrel roll against incoming missiles or immediate Strider strikes. */
  if (arms.warned && arms.warned < 22 && n3_skill < N3_BLIND){
    if (arms.flares > 0) *pressed |= IN_FLARE;
    else if (!b->rolling && !b->roll_rest) *pressed |= IN_ROLL;
  }
  if (wk != TOWER_WARN_NONE && !n3_warn_missed && n3_warn_age >= pr->delay){
    if ((wk == TOWER_WARN_SMASH || wk == TOWER_HAZARD_WAVE) && b->above < M(34)){
      int want_z = land_surface(b->x, b->y) + M(60);
      int k = n3_steer(tx + BYDIR(M(220), fx_cos(tyaw + ANGLE_QUARTER)),
                       ty + BYDIR(M(220), fx_sin(tyaw + ANGLE_QUARTER)), want_z, IN_PUSH);
      if (wk == TOWER_HAZARD_WAVE && b->above < M(30) && !b->roll_rest) *pressed |= IN_ROLL;
      return k;
    }
    if (wk == TOWER_WARN_SWEEP && far_t < 145 && b->z < tz + M(44)){
      int away = fx_atan2(b->y - ty, b->x - tx);
      int k = n3_steer(tx + BYDIR(M(280), fx_cos(away)), ty + BYDIR(M(280), fx_sin(away)), tz + M(70), IN_PUSH);
      if (wl <= 8 && far_t < 120 && !b->roll_rest) *pressed |= IN_ROLL;
      return k;
    }
    if (wk == TOWER_WARN_THROW || wk == TOWER_HAZARD_BALL){
      int bx, by, bz, br;
      /* A roll at the last moment is enough; whoever flies away from every throw never gets a shot in. */
      if (tower_threat_where(&bx, &by, &bz, &br) == TOWER_HAZARD_BALL && us_near(bx, by, bz) < 85 && !b->roll_rest) *pressed |= IN_ROLL;
    }
  }

  /* 2. Stage 3 (Phase 2): bomb the sand drift off the buried shell mouth for the bonus,
   * or shoot the exposed Strider if the mouth is already open or bombs are reloading. */
  if (stage >= 2){
    int shx, shy;
    tower_shell_pos(&shx, &shy);
    int mx = shx + M(44), my = shy;
    int mouth_blocked = land_ground(mx, my) > M(238);
    int dart2 = n3_nearest_foe_air(520);
    if (dart2 != NONE && !mouth_blocked) return n3_attack_target(dart2, pressed);
    int bomb_slot = arms.special[0] == ARM_BOMBS ? 0 : arms.special[1] == ARM_BOMBS ? 1 :
                    arms.special[0] == ARM_TORPEDO ? 0 : arms.special[1] == ARM_TORPEDO ? 1 : -1;
    if (mouth_blocked && bomb_slot >= 0 && arms.left[bomb_slot] > 0){
      if (arms.which != bomb_slot) *pressed |= IN_SWAP;
      int d = fx_hypot(mx - b->x, my - b->y);
      int aim[3];
      int k = n3_steer(mx, my, land_surface(mx, my) + M(68), d < M(220) ? IN_BRAKE : 0);
      if (arms.which == bomb_slot && lump_aim(aim) && fx_hypot(aim[0] - mx, aim[1] - my) < M(26)){
        *pressed |= IN_DROP;
        ++n3_shell_pass;
      }
      return k;
    }
    /* If mouth is already cleared and Strider is close, orbit safely so it settles for the bonus! */
    if (!mouth_blocked && fx_hypot(tx - mx, ty - my) < M(480)){
      int orb = (g_ticks * 260) & ANGLE_MASK;
      return n3_steer(mx + BYDIR(M(260), fx_cos(orb)), my + BYDIR(M(260), fx_sin(orb)), land_surface(mx, my) + M(70), 0);
    }
    int spot2 = n3_open_giant_spot();
    if (spot2 != NONE){
      struct Target* stg = &g_target[spot2];
      int d = fx_hypot(stg->x - b->x, stg->y - b->y);
      if (n3_out(d, 190, 600)) return n3_away(stg->z + M(70));
      return n3_attack_target(spot2, pressed);
    }
    return n3_steer(mx, my, land_surface(mx, my) + M(60), 0);
  }

  /* 3. Clear nearby enemy Needles first when they close within 620 m so they don't chew our hull. */
  int dart = n3_nearest_foe_air(620);
  if (dart != NONE && !(open > 40)){
    return n3_attack_target(dart, pressed);
  }

  /* 4. If an open weak spot (water-shorted core, Stage 1 knee joint, or Stage 2 claw joint) is active, strike it! */
  int spot = n3_open_giant_spot();
  if (spot != NONE){
    struct Target* stg = &g_target[spot];
    int d = fx_hypot(stg->x - b->x, stg->y - b->y);
    int bomb_slot = arms.special[0] == ARM_BOMBS ? 0 : arms.special[1] == ARM_BOMBS ? 1 : -1;
    if (open > 40 && bomb_slot >= 0 && arms.left[bomb_slot] > 0 && d < M(520)){
      if (arms.which != bomb_slot) *pressed |= IN_SWAP;
      int aim[3];
      int gz = stg->z + (d > M(240) ? M(72) : M(46));
      int k = n3_steer(stg->x, stg->y, gz, d < M(220) ? IN_BRAKE : 0);
      if (arms.which == bomb_slot && lump_aim(aim) && fx_hypot(aim[0] - stg->x, aim[1] - stg->y) < M(40)){
        *pressed |= IN_DROP;
      }
      return k;
    }
    /* Extend briefly if too close so we always get a clean gun+missile pass on the joint. */
    if (n3_out(d, 170, 620)) return n3_away(tz + M(120));
    return n3_attack_target(spot, pressed);
  }

  /* 5. No spot open yet (e.g. Stage 2 between attacks): stay at ~360 m facing the Strider to bait claw strikes,
   * or drop a bomb/torpedo on the nearest pool rim to flood its path. */
  if (far_t < 240){
    int away = fx_atan2(b->y - ty, b->x - tx);
    return n3_steer(tx + BYDIR(M(440), fx_cos(away)), ty + BYDIR(M(440), fx_sin(away)), tz + M(55), 0);
  }
  return n3_steer(tx, ty, tz + M(45), IN_BRAKE);
}

/* Find the live Runner target slot in Mission 3, or NONE. */
static int n3_find_runner(void){
  for (int i = 1; i < TARGETS; ++i){
    if (g_target[i].hull && g_target[i].kind == KIND_MINER && g_target[i].side == SIDE_FOE) return i;
  }
  return NONE;
}

/* Mission 3: THE RUNNER pursuit autopilot. */
static int bot_m3(int* pressed){
  struct N3Profile* pr = &n3_profiles[n3_skill];
  struct Bird* b = &me.bird;
  int r = n3_find_runner();
  if (r == NONE) return 0;
  struct Target* rt = &g_target[r];
  int far = fx_hypot(rt->x - b->x, rt->y - b->y) >> 16;

  /* 1. Flares or barrel roll against incoming missiles. */
  if (arms.warned && arms.warned < 20 && n3_skill < N3_BLIND){
    if (arms.flares > 0) *pressed |= IN_FLARE;
    else if (!b->rolling && !b->roll_rest) *pressed |= IN_ROLL;
  }

  /* 2. Dodge mines dropped directly ahead in the canyon (careless/blind react late or miss). */
  if (n3_skill < N3_BLIND){
    for (int i = 1; i < TARGETS; ++i){
      struct Target* m = &g_target[i];
      if (!m->hull || m->kind != KIND_MINE) continue;
      int dx = m->x - b->x, dy = m->y - b->y, dz = m->z - b->z;
      int md = fx_hypot3(dx, dy, dz);
      int ahead = BYDIR(dx, b->nose_x) + BYDIR(dy, b->nose_y) + BYDIR(dz, b->nose_z);
      int react_m = n3_skill == N3_CAREFUL ? 110 : n3_skill == N3_MIDDLING ? 85 : 55;
      if (ahead > M(8) && md < M(react_m)){
        if (pr->miss_mod == 0 || (i + g_ticks / 30) % pr->miss_mod != 0){
          int perp = b->yaw + ((i & 1) ? DEGREES(26) : -DEGREES(26));
          return n3_steer(b->x + BYDIR(M(180), fx_cos(perp)), b->y + BYDIR(M(180), fx_sin(perp)), b->z + M(18), IN_PUSH);
        }
      }
    }
  }

  /* 3. Careful and middling pilots thread/climb cleanly over collapsed arch rubble blocks. */
  if (n3_skill <= N3_MIDDLING){
    for (int i = 1; i < TARGETS; ++i){
      struct Target* br = &g_target[i];
      if (!br->hull || br->kind != KIND_BRIDGE) continue;
      int dx = br->x - b->x, dy = br->y - b->y;
      int ahead = BYDIR(dx, b->nose_x) + BYDIR(dy, b->nose_y);
      if (ahead > M(15) && ahead < M(220) && fx_hypot(dx, dy) < M(220)){
        return n3_steer(rt->x, rt->y, br->z + M(34), far > 250 ? IN_PUSH : 0);
      }
    }
  }

  /* 4. Blind pilot flies lazily without boost and easily falls outside the 450 m leash. */
  if (n3_skill == N3_BLIND){
    return n3_steer(rt->x, rt->y, rt->z + M(18), IN_BRAKE);
  }
  /* Careless pilot reacts late with boost, occasionally clips mines/escorts, and risks losing the 400 m leash. */
  if (n3_skill == N3_CARELESS){
    int k = n3_attack_target(r, pressed);
    if ((g_ticks / 90 + (int)(n3_rng & 3)) % 3 == 0) k &= ~IN_PUSH;
    else if (far > 340 && b->boost > 110) k |= IN_PUSH;
    return k;
  }

  /* 5. Careful / middling: stay tight inside 280 m with boost and hammer the Runner with guns + missiles! */
  int k = n3_attack_target(r, pressed);
  if (far > 110) k &= ~IN_BRAKE;
  int push_at = n3_skill == N3_CAREFUL ? 190 : 260;
  if (far > push_at && b->boost > 20) k |= IN_PUSH;
  return k;
}

/* Keys for the missions 3 and 8; 0 for all others. */
int bot_mission_n3(int* pressed){
  *pressed = 0;
  n3_skill = fx_clamp(bot_air_skill, 0, 3);
  if (mission.number == 8) return bot_m8(pressed);
  if (mission.number == 3) return bot_m3(pressed);
  return 0;
}
