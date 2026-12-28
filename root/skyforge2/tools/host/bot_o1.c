/* What the test pilot has to know of missions 5, 11, 13 and 15: when to let go of a gun and take a bomb, which way in and out.
 * It has the keys and nothing else, and the mistakes of bot_air.c. */
#include "bot_air.h"
#include "host.h"
char* getenv(const char* name);

/* A slot of the rack that holds this weapon, NONE: it is not on board. */
static int rack(int arm){ return arms.special[0] == arm ? 0 : arms.special[1] == arm ? 1 : NONE; }

/* Over a target with bombs: at `high` metres above it, and let go when the fall and the flight meet. Hands are early or late. */
static int bomb_run(struct Target* t, int high, int* pressed){
  struct Bird* b = &me.bird;
  int slot = rack(ARM_BOMBS);
  int dx = t->x - b->x, dy = t->y - b->y, dz = b->z - t->z;
  int far = fx_hypot(dx, dy);
  if (arms.which != slot && g_ticks % 20 == 0) *pressed |= IN_SWAP;
  int held = bot_air_to(t->x, t->y, t->z + M(high), 0);
  if (dz < M(40) || arms.which != slot) return held;
  int time = 0, fall = 0, v = PER_BEAT(400);
  while (fall < dz && time < 400){
    v += PER_BEAT(33);
    fall += v;
    ++time;
  }
  int slip = (g_ticks / 37 % 5 - 2) * bot_air_skill * M(14);
  int goes = BYDIR(b->speed, b->nose_x) * time;
  int gy = BYDIR(b->speed, b->nose_y) * time;
  if (fx_near_hypot(dx - goes, dy - gy) < M(26) + fx_abs(slip) && fx_abs(far - fx_hypot(goes, gy) - slip) < M(22)) *pressed |= IN_DROP;
  return held;
}

/* The large flower: bombs from above as long as there are any, guns while it is open. */
static int flower(int* pressed){
  static int turn;
  struct Bird* b = &me.bird;
  int best = NONE;
  for (int i = 1; i < TARGETS; ++i) if (g_target[i].hull_most >= 200 && g_target[i].side == SIDE_FOE) best = i;
  if (best == NONE) return bot_air_attack(NONE, pressed);
  struct Target* t = &g_target[best];
  int far = fx_hypot(t->x - b->x, t->y - b->y);
  if (turn > g_ticks || turn < g_ticks - 9000) turn = turn > g_ticks + 400 || turn < g_ticks - 9000 ? g_ticks : turn;
  if (far < M(110)) turn = g_ticks + 170;
  if (turn > g_ticks) return bot_air_to(b->x + BYDIR(M(300), fx_cos(b->yaw + DEGREES(20))), b->y + BYDIR(M(300), fx_sin(b->yaw + DEGREES(20))), M(690), IN_PUSH);
  int slot = rack(ARM_BOMBS);
  if (slot != NONE && arms.left[slot] && bot_air_skill < BOT_CARELESS) return bomb_run(t, 95, pressed);
  if (t->bits & TARGET_CLOSED) return bot_air_to(t->x, t->y, t->z + M(40), far < M(500) ? IN_BRAKE : 0);
  if (rack(ARM_MISSILES) != NONE && arms.special[arms.which] != ARM_MISSILES && g_ticks % 20 == 0) *pressed |= IN_SWAP;
  return bot_air_attack(best, pressed);
}

/* Metres of free way in a direction off the nose, up to `most`; `rise` more of the path's climb. */
static int free_way(int off, int rise, int most){
  struct Bird* b = &me.bird;
  int yaw = b->yaw + off, climb = b->climb + rise;
  for (int d = 25; d <= most; d += 15){
    int x = b->x + BYDIR(M(d), fx_cos(yaw)), y = b->y + BYDIR(M(d), fx_sin(yaw));
    if (land_surface(x, y) + M(9) > b->z + BYDIR(M(d), fx_sin(climb))) return d;
  }
  return most;
}

/* Nobody flies into a wall that he sees: look ahead along the path, and if something is there go to the side that is free,
 * or over it. The careless look less far. */
static int minds(int held, int most){
  static int side, until;
  int ahead = free_way(-me.bird.turning * 20, 0, most);
  if (until > g_ticks + 60) until = 0;
  if (ahead >= most && g_ticks >= until) return held;
  if (g_ticks >= until){
    int left = free_way(DEGREES(38), DEGREES(4), most), right = free_way(-DEGREES(38), DEGREES(4), most), over = free_way(0, DEGREES(32), most);
    side = over >= most && ahead > 110 ? 0 : left > right ? 1 : left < right ? -1 : held & IN_RIGHT ? -1 : 1;
    until = g_ticks + 14;
  }
  held &= ~(IN_PUSH | IN_DOWN | IN_LEFT | IN_RIGHT);
  held |= side > 0 ? IN_LEFT : side < 0 ? IN_RIGHT : 0;
  return held | IN_UP | (ahead < 130 ? IN_BRAKE : 0);
}

/* The same, and the better the pilot the farther the look. */
static int mind(int held){ return minds(held, 230 - 35 * bot_air_skill); }

/* Take the missiles in hand. */
static void take(int arm, int* pressed){
  int slot = rack(arm);
  if (slot != NONE && arms.which != slot && g_ticks % 20 == 0) *pressed |= IN_SWAP;
}

/* Something follows us: a flare if there is one, or a roll at the last moment. Not everybody hears the tone. */
static void shake_off(int* pressed){
  static int rest;
  if (!arms.warned || (rest > g_ticks && rest < g_ticks + 200)) return;
  if (g_ticks % (bot_air_skill * 2 + 1)) return;
  if (arms.flares && arms.warned < 50 && bot_air_skill < BOT_CARELESS) *pressed |= IN_FLARE;
  else if (arms.warned < 22) *pressed |= IN_ROLL;
  else return;
  rest = g_ticks + 80;
}

/* Below the ceiling of the eyes: over the ground as it comes, towards an eye, and shoot at it from where one is. */
static int creep(int t, int over, int* pressed){
  struct Bird* b = &me.bird;
  struct Target* q = &g_target[t];
  static int out;                    /* until when we fly on before we turn round for another run */
  int dx = q->x - b->x, dy = q->y - b->y, far = fx_hypot(dx, dy);
  if (out > g_ticks + 300 || far > M(620)) out = 0;
  if (far < M(330) && fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx))) > DEGREES(50)) out = g_ticks + 280;
  if (out > g_ticks){
    dx = fx_cos(b->yaw) << 9;
    dy = fx_sin(b->yaw) << 9;
    far = M(5000);
  }
  int off = fx_turn(b->yaw, fx_atan2(dy, dx) + (g_ticks / 41 % 3 - 1) * bot_air_skill * DEGREES(2));
  int held = off - b->turning * 8 > DEGREES(1) ? IN_LEFT : off - b->turning * 8 < -DEGREES(1) ? IN_RIGHT : 0;
  /* In a fast plane one brakes for the turn earlier, and for the shot as well. */
  int fast = b->quick > 270;
  if (fx_abs(off) > DEGREES(fast ? 14 : 40) || (fast && far < M(420))) held |= IN_BRAKE;
  int need = -DEGREES(40), high = over + 5 * bot_air_skill;
  /* The careless one forgets both the ground and the ceiling now and then. */
  if (bot_air_skill == BOT_CARELESS && g_ticks / 100 % 5 == 0){
    high += 22;
    held &= ~(IN_LEFT | IN_RIGHT);
  }
  for (int d = 30; d <= 190; d += 20){
    int x = b->x + BYDIR(M(d), fx_cos(b->yaw)), y = b->y + BYDIR(M(d), fx_sin(b->yaw));
    int slope = fx_turn(0, fx_atan2(land_surface(x, y) + M(high) - b->z, M(d)));
    /* What is far off can wait, unless it is steep. */
    if (d < 90 || slope > DEGREES(16)) need = fx_max(need, slope);
  }
  if (far < M(560) && fx_abs(off) < DEGREES(14)){
    int aim = fx_turn(0, fx_atan2(q->z - b->z, far));
    int least = -DEGREES(40);
    for (int d = 30; d < far >> 16 && d <= 170; d += 20){
      int x = b->x + BYDIR(M(d), fx_cos(b->yaw)), y = b->y + BYDIR(M(d), fx_sin(b->yaw));
      if (d < (far >> 16) - 25) least = fx_max(least, fx_turn(0, fx_atan2(land_surface(x, y) + M(9) - b->z, M(d))));
    }
    if (far > M(120)) need = fx_max(aim, least);
    if (arms.target != t && g_ticks % 40 == 0) *pressed |= IN_NEXT;
    if (fx_abs(off) < DEGREES(7)) held |= IN_FIRE;
    if (q->lock == 256 && arms.special[arms.which] == ARM_MISSILES && arms.left[arms.which] && g_ticks % 50 == 0) *pressed |= IN_DROP;
  }
  int rise = need - b->climb;
  if (rise > DEGREES(1)) held |= IN_UP;
  if (rise < -DEGREES(1)) held |= IN_DOWN;
  return held;
}

/* The nearest eye that still sees. */
static int next_eye(void){
  int best = NONE, least = 1 << 30;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* q = &g_target[i];
    if (!q->hull || q->kind != KIND_DISH || !(q->bits & TARGET_GOAL)) continue;
    int far = fx_near_hypot(q->x - me.bird.x, q->y - me.bird.y);
    /* The pillars east of the lake come last. */
    if (q->x > M(7250) && q->y > M(3000)) far += M(700);
    if (far < least){
      least = far;
      best = i;
    }
  }
  return best;
}

/* The rim is where the mark is; come from the open side, or go round for another try. */
static int rim(int* pressed){
  static int away;
  struct Bird* b = &me.bird;
  static struct Target t;
  t.x = M(hud.mark[0].x);
  t.y = M(hud.mark[0].y);
  t.z = M(hud.mark[0].z);
  int far = fx_hypot(t.x - b->x, t.y - b->y);
  if (mission.since < 3 || far > M(900)) away = 0;
  if (far < M(150)) away = 1;
  if (away) return bot_air_to(t.x - M(800), t.y - M(500), t.z + M(120), 0);
  return bomb_run(&t, 110, pressed);
}

int stilts_near(void);
void cavern_ahead(int metres, int to, int* at);
int cavern_shutter(int to, int* far, int* side);

/* Along the gorge: towards its middle some way before us, through the opening of the next shutter, and slower if it is shut. */
static int gorge(int to, int* pressed){
  struct Bird* b = &me.bird;
  int at[3], far, side, held = 0;
  int look = to < 0 ? 95 : 80;
  cavern_ahead(look + 12 * bot_air_skill, to, at);
  int gap = cavern_shutter(to, &far, &side);
  if (far < 170 && far > 6 && gap < 44){
    int p[3], q[3];
    cavern_ahead(far, to, p);
    cavern_ahead(far - 12, to, q);
    int yaw = fx_atan2(p[1] - q[1], p[0] - q[0]);
    int aside = side * to + (g_ticks / 60 % 3 - 1) * bot_air_skill * 6;
    at[0] = p[0] - BYDIR(M(aside), fx_sin(yaw));
    at[1] = p[1] + BYDIR(M(aside), fx_cos(yaw));
    if (to > 0 && gap < 30 && far > 20 + 15 * bot_air_skill) held |= IN_BRAKE;
  }
  if (to < 0){
    at[2] += M(18);
    if (bot_air_skill < BOT_CARELESS || b->boost > 200) held |= IN_PUSH;
  } else if (arms.aims && g_target[arms.target].hull) held |= IN_FIRE;
  int z = at[2] + fx_sin(g_ticks * 300) * 20 * bot_air_skill;
  held = bot_air_to(at[0], at[1], z, held);
  if (!(held & IN_BRAKE) || to < 0) held &= ~IN_BRAKE;
  shake_off(pressed);
  return held;
}

/* Across the hall and at the core, past it on one side, on to the wall, round, and again; above or below the rays while we
 * do not shoot. */
static int bore(int* pressed){
  static int out, way;
  struct Bird* b = &me.bird;
  int at[3];
  cavern_ahead(9999, 1, at);
  int dx = at[0] - b->x, dy = at[1] - b->y, far = fx_hypot(dx, dy), to = fx_atan2(dy, dx);
  int best = NONE, high = b->z > at[2] + M(8) ? 70 : 24;
  for (int i = 1; i < TARGETS; ++i) if (g_target[i].hull && g_target[i].bits & TARGET_FOCUS) best = i;
  if (mission.since < 3) out = 0;
  if (!out && far < M(112)){
    out = 1;
    way = b->yaw + (fx_turn(b->yaw, to) > 0 ? -DEGREES(42) : DEGREES(42));
  }
  if (out && far > M(172)) out = 0;
  if (getenv("O1") && best != NONE && g_ticks % 30 == 0) printf("  core %d%s, out %d, far %d, off %d, my z %d, its %d, aims %d at %d\n", g_target[best].hull, g_target[best].bits & TARGET_CLOSED ? " closed" : "", out, far >> 16, fx_turn(b->yaw, to) * 360 / 65536, b->z >> 16, g_target[best].z >> 16, arms.aims, arms.target == best);
  shake_off(pressed);
  int floor = at[2] - M(42);
  if (out) return bot_air_to(at[0] + BYDIR(M(210), fx_cos(way)), at[1] + BYDIR(M(210), fx_sin(way)), floor + M(high), 0) & ~IN_BRAKE;
  int off = fx_abs(fx_turn(b->yaw, to));
  if (best != NONE && off < DEGREES(40) && !(g_target[best].bits & TARGET_CLOSED)) return bot_air_attack(best, pressed) & ~IN_PUSH;
  return bot_air_to(at[0], at[1], floor + M(high), off > DEGREES(30) ? IN_BRAKE : 0);
}

/* Every other goal is somebody to shoot at. */
int bot_mission_o1(int* pressed){
  static int told;
  if (mission.over) return 0;
  int now = mission.number * 100 + mission.phase * 10 + mission.lives;
  if (now != told && getenv("O1")) printf("  o1: phase %d at %d s, lives %d, hull %d, bonus %d\n", mission.phase, mission.beats / 60, mission.lives, me.hull, mission.bonus);
  told = now;
  if (mission.number == 5 && mission.phase == 3) return mind(flower(pressed));
  if (mission.number == 13 && mission.phase < 2){
    int t = next_eye();
    shake_off(pressed);
    take(ARM_MISSILES, pressed);
    if (t != NONE) return creep(t, 22, pressed);
  }
  /* Whoever is any good first shakes off who sits on his neck. */
  static int fights;
  if (fights > g_ticks + 600) fights = 0;
  if (me.stung > 60 && fights < g_ticks - 240) fights = g_ticks + 270;
  if (mission.number == 13 && mission.phase == 3 && bot_air_skill < BOT_CARELESS && g_ticks < fights) for (int i = 1; i < TARGETS; ++i){
    struct Target* q = &g_target[i];
    if (!q->hull || (q->kind != KIND_DART && q->kind != KIND_SPARROW) || fx_near_hypot(q->x - me.bird.x, q->y - me.bird.y) > M(bot_air_skill ? 330 : 520)) continue;
    take(ARM_MISSILES, pressed);
    return mind(bot_air_attack(i, pressed));
  }
  if ((mission.number == 13 && mission.phase == 3)){
    int best = NONE, least = 1 << 30;
    for (int i = 1; i < TARGETS; ++i){
      struct Target* q = &g_target[i];
      int far = fx_near_hypot(q->x - me.bird.x, q->y - me.bird.y) - (i == arms.target ? M(260) : 0);
      if (q->hull && q->bits & TARGET_GOAL && far < least){
        least = far;
        best = i;
      }
    }
    take(ARM_MISSILES, pressed);
    if (best != NONE) {
      shake_off(pressed);
      return creep(best, 60, pressed);
    }
  }
  if (mission.number == 13 && mission.phase == 2) shake_off(pressed);
  if (mission.number == 13 && mission.phase == 2) return mind(rim(pressed));
  if (mission.number == 15 && mission.phase){
    if (mission.phase == 2) return bore(pressed);
    if (hud.mark[0].text && hud.mark[0].text[0] == 'I') return bot_air_to(M(hud.mark[0].x), M(hud.mark[0].y), M(hud.mark[0].z), 0);
    return gorge(mission.phase == 1 ? 1 : -1, pressed);
  }
  if (mission.number == 11){
    static int rest;
    if (rest > g_ticks + 900) rest = 0;
    /* Somebody is near us and near the legs: that is what flares are for here. */
    if (arms.flares && rest < g_ticks && bot_air_skill < BOT_CARELESS && me.bird.above < M(170) && stilts_near() < 250)
      for (int i = 1; i < TARGETS; ++i){
        struct Target* q = &g_target[i];
        if (!q->hull || q->side != SIDE_FOE || q->bits & TARGET_CLOSED || fx_near_hypot(q->x - me.bird.x, q->y - me.bird.y) > M(230) || q->z > me.bird.z + M(60)) continue;
        *pressed |= IN_FLARE;
        rest = g_ticks + 200 + 300 * bot_air_skill;
        break;
      }
  }
  return mind(bot_air_attack(NONE, pressed));
}
