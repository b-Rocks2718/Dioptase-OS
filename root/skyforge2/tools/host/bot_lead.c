/* What a test pilot knows of the missions 16 and 21: passes at a beast that opens its jaws, a bomb for the dam, and a road
 * at night with lamps along it. */
#include "bot_air.h"
#include "../../lump.h"

/* How soon a pilot minds something that flies at it, in beats, and how often in eight it does not. */
static short sees[4] = {30, 26, 20, 0};
static short sleeps[4] = {0, 2, 4, 8};
static unsigned dice = 77;
int mouth_threat(void);

/* Fly over a place at that height and let go when the ring of the sight lies on it; then away, and round again. */
static int bomb(int x, int y, int over, int* pressed){
  static int off, off_x, off_y, last;
  struct Bird* b = &me.bird;
  int far = fx_near_hypot(x - b->x, y - b->y), z = land_surface(x, y) + M(over);
  if (g_ticks != last + 1) off = 0;
  last = g_ticks;
  if (off > 0){
    --off;
    return bot_air_to(off_x, off_y, z, 0);
  }
  if (arms.special[arms.which] != ARM_BOMBS && arms.special[1 - arms.which] == ARM_BOMBS) *pressed |= IN_SWAP;
  int at[3];
  if (far < M(400) && arms.left[arms.which] && !(*pressed & IN_SWAP) && lump_aim(at) && fx_near_hypot(at[0] - x, at[1] - y) < M(9 + bot_air_skill * 3)) *pressed |= IN_DROP;
  if (far < M(70) || *pressed & IN_DROP){
    off = 230;
    off_x = b->x + BYDIR(M(900), fx_cos(b->yaw));
    off_y = b->y + BYDIR(M(900), fx_sin(b->yaw));
  }
  return bot_air_to(x, y, z, IN_BRAKE);
}

/* The slot of the giant's open spot, NONE. */
static int spot(void){
  for (int i = 1; i < TARGETS; ++i) if (g_target[i].hull && g_target[i].kind == KIND_GIANT) return i;
  return NONE;
}

/* Out until there is room to turn, then at it, firing while it is open; whoever stands in the way is shot at too. */
static int passes(int* pressed){
  static int out, last;
  struct Bird* b = &me.bird;
  int t = spot();
  if (t == NONE) return bot_air_attack(NONE, pressed);
  struct Target* q = &g_target[t];
  int far = fx_near_hypot(q->x - b->x, q->y - b->y);
  if (arms.special[arms.which] == ARM_BOMBS && arms.special[1 - arms.which] != ARM_BOMBS) *pressed |= IN_SWAP;
  if (g_ticks != last + 1) out = 0;
  last = g_ticks;
  if (far < M(190)) out = 1;
  else if (far > M(760)) out = 0;
  int soon = mouth_threat();
  if (soon && soon < sees[bot_air_skill] && !b->rolling && !b->roll_rest && fx_random(&dice, 8) >= sleeps[bot_air_skill]) *pressed |= IN_ROLL;
  if (arms.target != t && g_ticks % 20 == 0 && far < M(700) && !out) *pressed |= IN_NEXT;
  if (out) return bot_air_to(b->x + BYDIR(M(600), fx_cos(b->yaw)), b->y + BYDIR(M(600), fx_sin(b->yaw)), q->z + M(210), IN_PUSH);
  if (!(q->bits & TARGET_CLOSED)) return bot_air_attack(t, pressed);
  return bot_air_to(q->x, q->y, q->z + M(80), 0);
}

/* A road by night: from a hundred metres down at the next vehicle, away low over the ground, below the beams, then round
 * again. */
static int road(int* pressed){
  static int past, last;
  struct Bird* b = &me.bird;
  int best = NONE, least = 1 << 30;
  if (g_ticks != last + 1) past = 0;
  last = g_ticks;
  if (arms.warned && arms.warned < sees[bot_air_skill] && arms.flares && g_ticks % 40 == 0) *pressed |= IN_FLARE;
  if (me.stung > 80 && !b->rolling && !b->roll_rest && fx_random(&dice, 8) >= sleeps[bot_air_skill]) *pressed |= IN_ROLL;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || !(t->bits & TARGET_GOAL)) continue;
    int far = fx_near_hypot(t->x - b->x, t->y - b->y), off = fx_abs(fx_turn(b->yaw, fx_atan2(t->y - b->y, t->x - b->x)));
    if (far + M(off / 90) < least){
      least = far + M(off / 90);
      best = i;
    }
  }
  if (best == NONE) return bot_air_attack(NONE, pressed);
  struct Target* t = &g_target[best];
  int far = fx_near_hypot(t->x - b->x, t->y - b->y), off = fx_abs(fx_turn(b->yaw, fx_atan2(t->y - b->y, t->x - b->x)));
  int floor = land_surface(b->x + BYDIR(M(70), b->nose_x), b->y + BYDIR(M(70), b->nose_y)), low = floor + M(24 + bot_air_skill * 6);
  if (past > 0){
    --past;
    return bot_air_to(b->x + BYDIR(M(500), fx_cos(b->yaw)), b->y + BYDIR(M(500), fx_sin(b->yaw)), low, 0);
  }
  if (far < M(110 + 45 * bot_air_skill)) past = 150;
  if (off < DEGREES(16) && far < M(560)){
    int up = fx_abs(fx_turn(b->climb, fx_atan2(t->z - b->z, far)));
    int spread = DEGREES(1 + bot_air_skill), shaky = fx_random(&dice, 2 * spread + 1) - spread;
    return bot_air_to(t->x + t->vx * 40, t->y + t->vy * 40, t->z + BYDIR(far, fx_sin(shaky)), off + up < DEGREES(7 + 2 * bot_air_skill) ? IN_FIRE : 0);
  }
  return bot_air_to(t->x, t->y, floor + M(100), off > DEGREES(50) ? IN_BRAKE : 0);
}

/* Special ways for the missions 16 and 21; else it shoots at whoever is offered. */
int bot_mission_lead(int* pressed){
  if (mission.number == 21 && !mission.phase) return road(pressed);
  if (mission.number == 16){
    if (mission.phase == 1 && !goal_full(0)) return bomb(M(5566), M(7272), 90, pressed);
    if (mission.phase == 1){
      int t = spot();
      if (t == NONE || g_target[t].bits & TARGET_CLOSED) if (flyers_left(SIDE_FOE)) return bot_air_attack(NONE, pressed);
    }
    if (mission.phase == 0 && flyers_left(SIDE_FOE) > 2) return bot_air_attack(NONE, pressed);
    return passes(pressed);
  }
  return bot_air_attack(NONE, pressed);
}
