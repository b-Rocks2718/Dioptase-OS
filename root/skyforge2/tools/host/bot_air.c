/* A pilot that only has the keys. It trims the bank before arriving on a
 * heading and makes mistakes tracking a moving opponent. No part of the
 * test pilot moves an aircraft, changes a target or awards a point. */
#include "bot_air.h"

int bot_air_skill;
static unsigned chance;
static int delay;
static int watch;
static int yaw_error;
static int up_error;
static int switch_after;
static int dodge_after;
static int fire_after;
static int loop_after;
static int run_out;
static int look_after;
static int straight_until;
static int lapse_after;
static int steer_after;
static int steering;
static int thinking;
static int sloppy;
static int hold_missile;

/* Start a fresh sequence of reactions and small errors for this pilot. */
void bot_air_open(int skill, unsigned seed){
  static int waits[4] = {15,22,32,60};
  bot_air_skill = skill;
  chance = seed*4717+13;
  delay = waits[skill];
  watch = NONE;
  run_out = look_after = straight_until = steer_after = steering = 0;
  thinking = sloppy = hold_missile = 0;
  lapse_after = g_ticks + 270 + fx_random(&chance,180);
  yaw_error = up_error = 0;
  switch_after = dodge_after = fire_after = loop_after = 0;
}

/* Stop turning early to allow for the pilot's hands and the aircraft's
 * inertia. Tap the elevator near the desired slope to hold it there. */
static int steer(int x, int y, int z, int held, int yaw_bias, int pitch_bias){
  struct Bird* b = &me.bird;
  int dx = x-b->x, dy = y-b->y;
  int far = fx_hypot(dx,dy);
  int turn = fx_turn(b->yaw,fx_atan2(dy,dx)+yaw_bias);
  int off = turn-b->turning*8/16;
  if (off > DEGREES(1)) held |= IN_LEFT;
  if (off < -DEGREES(1)) held |= IN_RIGHT;
  int pitch = fx_turn(0,fx_atan2(z-b->z,fx_max(M(5),far)))+pitch_bias;
  /* Everybody sees the hill in front of him, the careless one late. */
  for (int d = 45; d <= 165-30*bot_air_skill && M(d+30) < far; d += 40){
    int x1 = b->x+BYDIR(M(d),fx_cos(b->yaw)), y1 = b->y+BYDIR(M(d),fx_sin(b->yaw));
    pitch = fx_max(pitch,fx_turn(0,fx_atan2(land_surface(x1,y1)+M(11)-b->z,M(d))));
  }
  int rise = pitch - b->climb;
  if (rise > DEGREES(1)) held |= IN_UP;
  if (rise < -DEGREES(1)) held |= IN_DOWN;
  if (fx_abs(turn) > DEGREES(40)) held |= IN_BRAKE;
  return held;
}

/* Route legs use the same turn predictor as combat, without aiming jitter. */
int bot_air_to(int x, int y, int z, int held){ return steer(x,y,z,held,0,0); }

/* Prefer the marked objective, then whatever is already in the sights. */
static int opponent(void){
  int best = NONE, cost = 100000;
  struct Bird* b = &me.bird;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side == SIDE_US || t->bits & (TARGET_CLOSED | TARGET_HIDDEN)) continue;
    int dx = t->x-b->x, dy = t->y-b->y;
    int rank = fx_near_hypot(dx,dy) >> 16;
    rank += fx_abs(fx_turn(b->yaw,fx_atan2(dy,dx)))/20;
    if (t->bits & TARGET_GOAL) rank -= 2700;
    /* Turn the wreck only after the bridge is silent. The first engine
     * hit may otherwise send an armed ship straight into the ridge. */
    if (mission.number == 7 && t->kind == KIND_AIRSHIP && mission.phase == 3 && t->owner == 9) rank -= 1350;
    if (i == watch) rank -= 340;
    if (i == arms.target) rank -= 100;
    if (rank < cost){
      cost = rank;
      best = i;
    }
  }
  return best;
}

/* Hold aim errors for a reaction interval, not just a single frame. */
int bot_air_attack(int t, int* pressed){
  struct Bird* b = &me.bird;
  if (bot_air_skill == BOT_BLIND) return 0;
  if ((unsigned)t >= TARGETS || !g_target[t].hull){
    /* Finish looking at the current mark before searching the sky.
     * A destroyed or shielded target is always abandoned at once. */
    if (g_ticks < look_after && watch > 0 && g_target[watch].hull &&
        !(g_target[watch].bits & (TARGET_CLOSED | TARGET_HIDDEN))) t = watch;
    else {
      t = opponent();
      look_after = g_ticks + delay*4;
    }
  }
  if (t == NONE) return bot_air_to(M(mission.middle[0]),M(mission.middle[1]),b->z,0);
  struct Target* q = &g_target[t];
  if (bot_air_skill == BOT_CARELESS){
    if (g_ticks >= lapse_after){
      straight_until = g_ticks + 108 + fx_random(&chance,58);
      lapse_after = straight_until + 305 + fx_random(&chance,175);
    }
    if (g_ticks < straight_until) return IN_FIRE;
  }
  if (mission.number == 7 && q->kind == KIND_AIRSHIP){
    /* Make a new pass after crossing the shell. Otherwise a pilot
     * trying to turn on top of an eye can orbit it indefinitely. */
    int distance = fx_near_hypot(q->x-b->x,q->y-b->y);
    if (distance < M(86)) run_out = 1;
    if (distance > M(390)) run_out = 0;
    if (run_out){
      if (arms.warned && arms.flares) *pressed |= IN_FLARE;
      else if (me.stung > 30 && bot_air_skill == BOT_CAREFUL && !b->rolling) *pressed |= IN_ROLL;
      return IN_PUSH | (b->climb < DEGREES(7) ? IN_UP : 0);
    }
  }
  /* What stands on the ground cannot be shot at in circles: past it, on
   * for four hundred metres, and round for another run. */
  if (q->bits & TARGET_GROUND){
    int distance = fx_near_hypot(q->x-b->x,q->y-b->y);
    int aside = fx_abs(fx_turn(b->yaw,fx_atan2(q->y-b->y,q->x-b->x)));
    if (watch != t) run_out = 0;
    if (distance < M(190) && aside > DEGREES(50)) run_out = 1;
    if (distance > M(430-60*bot_air_skill)) run_out = 0;
    if (run_out){
      if (arms.warned && arms.warned < 30 && arms.flares && g_ticks%(1+bot_air_skill*9) == 0) *pressed |= IN_FLARE;
      return bot_air_to(b->x+BYDIR(M(400),fx_cos(b->yaw)),b->y+BYDIR(M(400),fx_sin(b->yaw)),q->z+M(95),0);
    }
  }
  if (watch != t){
    watch = t;
    switch_after = g_ticks + delay;
    steering = 0;
    steer_after = switch_after;
    thinking = 0;
    hold_missile = fx_random(&chance,8) < bot_air_skill*2;
  }
  if (g_ticks < switch_after) return 0;
  if (g_ticks >= thinking){
    /* A poor burst stays off target long enough to see it miss. */
    sloppy = fx_random(&chance,8) < fx_min(5,bot_air_skill*4);
    thinking = g_ticks + 50;
    if (sloppy) yaw_error = (fx_random(&chance,2) ? 1 : -1)*DEGREES(7+bot_air_skill);
  }
  if (g_ticks%delay == 0){
    int spread = DEGREES(1+bot_air_skill);
    if (!sloppy) yaw_error = fx_random(&chance,2*spread+1)-spread;
    up_error = fx_random(&chance,2*spread+1)-spread;
  }
  int dx = q->x-b->x, dy = q->y-b->y, dz = q->z-b->z;
  int far = fx_hypot3(dx,dy,dz);
  int off = fx_abs(fx_turn(b->yaw,fx_atan2(dy,dx)));
  int x = q->x, y = q->y, z = q->z;
  if (arms.target == t && arms.aims){
    x = arms.aim[0];
    y = arms.aim[1];
    z = arms.aim[2];
  }
  /* The gunner of a Bloom does not see below its tail. Whoever knows
   * that gets under it first and then climbs at it. */
  int aft = q->kind == KIND_KETTLE && q->reach < M(40) && BYDIR(dx,fx_cos(fx_atan2(q->vy,q->vx)))+BYDIR(dy,fx_sin(fx_atan2(q->vy,q->vx))) > 0;
  if (aft && bot_air_skill < BOT_CARELESS && far < M(750) && far > M(130+90*bot_air_skill) && dz < far*3/10+M(6) &&
      b->above > M(60)) z = q->z-far*45/100-M(10);
  /* Stick corrections arrive in taps. Keeping a key down a few beats
   * past the ideal instant causes the familiar overshoot in a turn. */
  if (g_ticks >= steer_after){
    steering = steer(x,y,z,0,yaw_error,up_error);
    steer_after = g_ticks + 4 + bot_air_skill*2;
  }
  int held = steering;
  /* Watch the altitude during a strafing pass. Pull out before the nose
   * runs into the hill, even if it costs the pilot a clear shot. */
  if (bot_air_skill < BOT_CARELESS && b->climb < 0 && b->above < M(45) && far < M(170)){
    held &= ~IN_DOWN;
    held |= IN_UP;
  }
  if (arms.warned && arms.warned < (arms.flares ? 34 : 18) && g_ticks >= dodge_after){
    dodge_after = g_ticks + 66;
    if (fx_random(&chance,8) >= bot_air_skill*3) *pressed |= arms.flares ? IN_FLARE : IN_ROLL;
  } else if (flyer_turns(t) > 28 + bot_air_skill*6 && far < M(330) && !b->rolling && !b->roll_rest && !b->looping && g_ticks >= dodge_after){
    dodge_after = g_ticks + 70;
    if (fx_random(&chance,8) >= bot_air_skill*2) *pressed |= IN_ROLL;
  } else if (g_ticks >= dodge_after && !b->roll_rest && !b->rolling && !b->looping &&
             (me.stung > 70 || (far < M(81) && off < DEGREES(38) && q->kind == KIND_ACE))){
    dodge_after = g_ticks + 64 + bot_air_skill*22;
    if (fx_random(&chance,8) >= bot_air_skill*3) *pressed |= IN_ROLL;
  }
  if (off > DEGREES(128) && g_ticks >= loop_after && far > M(95)){
    *pressed |= IN_LOOP;
    loop_after = g_ticks + 180;
  }
  if (off < DEGREES(18) && far > M(790)) held |= IN_PUSH;
  if (far < M(160) && off > DEGREES(10)) held |= IN_BRAKE;
  if (b->looping) return held;
  if (arms.target != t && off < DEGREES(25) && g_ticks%delay == 0) *pressed |= IN_NEXT;
  if (off < DEGREES(13+bot_air_skill*4) && far < M(595+bot_air_skill*95)) held |= IN_FIRE;
  int slot = arms.which, mode = arms.special[slot];
  if (mode == ARM_LANCE && off < DEGREES(9)) held |= IN_DROP;
  /* Bombs are no use against what flies. */
  int other = arms.special[1-slot];
  if ((mode == ARM_BOMBS || mode == ARM_TORPEDO) && !(q->bits & TARGET_GROUND) && arms.left[1-slot] &&
      (other == ARM_MISSILES || other == ARM_SWARM) && g_ticks%(delay*4) == 0) *pressed |= IN_SWAP;
  if (g_ticks >= fire_after && (mode == ARM_MISSILES || mode == ARM_SWARM)){
    if (hold_missile && q->lock == 256){
      hold_missile = 0;
      fire_after = g_ticks + delay*6;
    } else if (q->lock == 256 && arms.left[slot] && far > M(70)){
      *pressed |= IN_DROP;
      fire_after = g_ticks + delay*3;
    } else if (!arms.left[slot] && arms.left[1-slot] &&
               (arms.special[1-slot] == ARM_MISSILES || arms.special[1-slot] == ARM_SWARM)) *pressed |= IN_SWAP;
  }
  return held;
}

int bot_ground_mission(int* pressed);
int bot_mission_n3(int* pressed);
int bot_mission_n5(int* pressed);
int bot_mission_a3(int* pressed);
int bot_mission_a4(int* pressed);
int bot_mission_o1(int* pressed);
int bot_mission_lead(int* pressed);

/* Let mission-specific route instructions take precedence over free pursuit. */
int bot_air_beat(int* pressed){
  if (me.falling || me.leads || scene_runs()) return 0;
  int n = mission.number;
  if (bot_air_skill == BOT_BLIND) return 0;
  /* Whoever is badly hurt looks for the green ring. */
  int drone = mission_supplies();
  if (drone != NONE && me.hull < 58-14*bot_air_skill){
    struct Target* s = &g_target[drone];
    int far = fx_near_hypot(s->x-me.bird.x,s->y-me.bird.y), off = fx_abs(fx_turn(me.bird.yaw,fx_atan2(s->y-me.bird.y,s->x-me.bird.x)));
    if (far < M(1500)){
      if (arms.warned && arms.warned < 30 && arms.flares) *pressed |= IN_FLARE;
      if (far < M(230) && off > DEGREES(50)) return IN_PUSH;
      return bot_air_to(s->x,s->y,s->z,far > M(400) && off < DEGREES(20) ? IN_PUSH : 0);
    }
  }
  if (n == 7 && mission.phase == 3 && goal_full(0) && goal_full(1))
    return bot_air_to(M(4400),M(3650),M(605),0);
  if (n == 12 && !mission.phase && mission.since < 435) return bot_air_to(M(3800),M(2720),me.bird.z,0);
  if (n == 2 || n == 6 || n == 9 || n == 10 || n == 14 || n == 25) return bot_ground_mission(pressed);
  if (n == 17 || n == 18 || n == 20) return bot_mission_n5(pressed);
  if (n == 3 || n == 8) return bot_mission_n3(pressed);
  if (n == 19) return bot_mission_a3(pressed);
  if (n >= 22 && n <= 24) return bot_mission_a4(pressed);
  if (n == 16 || n == 21) return bot_mission_lead(pressed);
  if (n == 5 || n == 11 || n == 13 || n == 15) return bot_mission_o1(pressed);
  return bot_air_attack(NONE,pressed);
}
