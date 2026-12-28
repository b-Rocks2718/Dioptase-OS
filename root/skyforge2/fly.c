/* How we fly. A path that has a direction and an angle over the horizon, both turned by the hands with a little weight to
 * them, at a speed that wants to be the cruise, the boost or the brake.
 *
 * The ground is kind: whoever comes down flat is caught by the air between wing and ground and carried on, over every rise
 * that is not too steep. Only what stands up like a wall hurts. */
#include "fly.h"
#include "wind.h"
#include "water.h"

#define TURN 183                     /* 1/65536 of a turn a beat, leaning all the way: 60 degrees a second */
#define TURN_BRAKE 273               /* 90 */
#define TURN_BOOST 137               /* 45 */
#define BANK_MOST DEGREES(64)
#define CLIMB_MOST DEGREES(64)
#define CLIMB_RATE 15                /* of 256 a beat towards where the hands want the nose */
#define WALL_ANGLE DEGREES(44)       /* steeper than this ahead: a wall */
#define EXTRA_FADES 42               /* the extra speed of a race: a part of it goes with every beat */

/* Part of the way towards a value: k of 256. */
static int ease(int a, int b, int k){
  int d = (b - a) * k;
  return a + (d >= 0 ? (d + 255) >> 8 : -((255 - d) >> 8));
}

/* What stands at a place: for whoever can swim, the ground. */
static int floor_at(struct Bird* b, int x, int y){ return b->swims && !g_lava ? land_ground(x, y) : land_surface(x, y); }

/* The angle at which one must climb to pass over what lies `far` ahead with `gap` to spare. */
static int angle_over(struct Bird* b, int far, int gap){
  int h = floor_at(b, b->x + BYDIR(far, fx_cos(b->yaw)), b->y + BYDIR(far, fx_sin(b->yaw)));
  int a = fx_atan2((h + gap - b->z) >> 8, far >> 8);
  return a > 32767 ? a - 65536 : a;
}

/* Boost, brake or neither: which speed it wants and how hard it goes there, 16.16 m a beat and beat. */
static void speeds(struct Bird* b, struct Stick* s){
  int want = CRUISE, hard = PER_BEAT(50);
  if (s->push && b->boost > 0){
    want = BOOST;
    hard = PER_BEAT(130);
    --b->boost;
    ++b->pushing;
    b->braking = 0;
  } else {
    static int part;
    b->pushing = 0;
    if (!s->push && b->boost < BOOST_MOST && ++part >= BOOST_BACK){
      part = 0;
      ++b->boost;
    }
    if (s->brake){
      want = b->slides ? b->slides : BRAKE;
      hard = PER_BEAT(b->slides ? 50 : 110);
      ++b->braking;
    } else b->braking = 0;
  }
  want = FXMUL(want, b->quick << 8);
  /* Downhill is a little faster. */
  want -= BYDIR(PER_BEAT(2200), fx_sin(b->climb));
  int own = b->speed - b->extra;
  own = own < want ? fx_min(own + hard, want) : fx_max(own - hard, want);
  b->extra -= b->extra / EXTRA_FADES;
  if (b->extra < 300) b->extra = 0;
  b->speed = fx_clamp(own + b->extra, PER_BEAT(1400), FASTEST);
}

/* A half loop: up, over, round on its own axis, and away in the other direction. */
static void loop(struct Bird* b){
  int angle = (LOOP_BEATS - b->looping) * (32768 / LOOP_BEATS);
  int v = PER_BEAT(9500), flat = BYDIR(v, fx_cos(angle));
  b->x += BYDIR(flat, fx_cos(b->yaw));
  b->y += BYDIR(flat, fx_sin(b->yaw));
  b->z += BYDIR(v, fx_sin(angle)) >> 1;
  b->speed = v;
  b->climb = 0;
  b->bank = ease(b->bank, 0, 30);
  if (--b->looping) return;
  b->yaw = (b->yaw + 32768) & ANGLE_MASK;
  b->nose_x = fx_cos(b->yaw);
  b->nose_y = fx_sin(b->yaw);
  b->nose_z = 0;
}

/* The ground does not give way. */
static void touch(struct Bird* b){
  int floor = floor_at(b, b->x, b->y);
  b->bump = 0;
  if (b->z < floor + BELLY){
    int east, north;
    land_slope(b->x, b->y, &east, &north);
    /* How the land rises along our way, as an angle. */
    int rise = (east * fx_cos(b->yaw) + north * fx_sin(b->yaw)) >> 14;
    int slope = fx_atan2(rise, 256);
    if (slope > 32767) slope -= 65536;
    if (slope - b->climb > DEGREES(36)){
      b->bump = 2;
      b->speed = b->speed * 5 >> 3;
      b->climb = fx_min(slope + DEGREES(12), DEGREES(70));
      b->z = floor + BELLY + M(1);
    } else {
      b->bump = 1;
      b->z = floor + BELLY;
      if (b->climb < slope) b->climb = slope;
    }
  }
  /* In the air it is the surface that counts, whoever could dive into it. */
  int level = land_surface(b->x, b->y);
  b->under = b->swims && b->z < level ? level - b->z : 0;
  b->above = b->z - (b->under ? floor : fx_max(floor, level));
  /* The ordinary hard collision path applies hull damage and its grace period. */
  if (g_lava && b->z < level+M(3) && g_water[land_at(b->x >> CELL_SHIFT,b->y >> CELL_SHIFT)]) b->bump = 2;
}

#define LATER 40                     /* beats for which a wish waits */

void fly(struct Bird* b, struct Stick* s){
  int air[3];
  /* Whoever wants to turn over in the middle of a roll, or to roll in the middle of a turn, does so as soon as that is over. */
  static int loop_later, roll_later, roll_way;
  if (b->roll_rest) --b->roll_rest;
  if (loop_later) --loop_later;
  if (roll_later) --roll_later;
  if (s->loop && b->rolling) loop_later = LATER;
  if (s->roll && b->looping){
    roll_later = LATER;
    roll_way = s->roll;
  }
  if ((s->loop || loop_later) && !b->looping && !b->rolling){
    b->looping = LOOP_BEATS;
    s->loop = 0;
    loop_later = 0;
  }
  if (b->looping){
    loop(b);
    touch(b);
    return;
  }
  /* Turning: the wings lean at once, the turn follows. */
  int most = b->pushing ? TURN_BOOST : b->braking ? TURN_BRAKE : TURN;
  most = (most * b->nimble >> 8) * b->grip >> 8;
  b->turning = ease(b->turning, -s->turn * most / 256 * 16, s->turn ? 34 : 44);
  b->bank = ease(b->bank, s->turn * BANK_MOST / 256, 30);
  b->yaw = (b->yaw + (b->turning >> 4)) & ANGLE_MASK;
  /* The nose goes where the hands want it, and back to the horizon when they let go; in a dive at something only as far as to
   * look at that. */
  int want = s->climb || !s->down ? CLIMB_MOST * s->climb / 256 : fx_min(fx_max(b->climb, s->down), 0);
  b->climb = ease(b->climb, want, s->climb ? CLIMB_RATE + (b->braking ? 6 : 0) : 14);
  /* The ground carries. */
  int floor = floor_at(b, b->x, b->y);
  b->above = b->z - floor;
  b->skims = 0;
  if (b->above < M(90)){
    int near = angle_over(b, M(8) + b->speed * 12, SKIM), far = angle_over(b, M(20) + b->speed * 30, SKIM);
    int need = near > far ? near : far;
    if (need > b->climb && need < WALL_ANGLE){
      b->climb = ease(b->climb, need, near > b->climb ? 80 : 40);
      b->skims = 256;
    }
    if (b->above < M(16)) b->skims = fx_max(b->skims, (int)((M(16) - b->above) >> 12));
    if (b->skims > 256) b->skims = 256;
  }
  speeds(b, s);
  /* A roll goes aside. */
  if ((s->roll || roll_later) && !b->rolling && !b->roll_rest){
    b->rolling = ROLL_BEATS;
    b->roll_rest = ROLL_REST + ROLL_BEATS;
    b->roll_way = s->roll ? s->roll : roll_way;
    roll_later = 0;
  }
  /* The air: one feels it, no more. */
  wind_at(b->x, b->y, b->z, air);
  b->lift = b->under ? 0 : ease(b->lift, fx_max(air[2] / 60, 0), 10);
  int c = fx_cos(b->climb);
  b->nose_x = fx_cos(b->yaw) * c >> 14;
  b->nose_y = fx_sin(b->yaw) * c >> 14;
  b->nose_z = fx_sin(b->climb);
  b->x += BYDIR(b->speed, b->nose_x);
  b->y += BYDIR(b->speed, b->nose_y);
  b->z += BYDIR(b->speed, b->nose_z) + (b->lift >> 1);
  if (b->rolling){
    int aside = PER_BEAT(9000) * b->rolling / ROLL_BEATS * b->roll_way;
    b->x += BYDIR(aside, fx_sin(b->yaw));
    b->y -= BYDIR(aside, fx_cos(b->yaw));
    --b->rolling;
  }
  b->nose = ease(b->nose, s->climb * DEGREES(8) / 256, 24);
  touch(b);
}

void bird_axes(struct Bird* b, int* ahead, int* right, int* up){
  int pitch = b->climb + b->nose;
  int roll = b->bank;
  if (b->rolling) roll += b->roll_way * (ROLL_BEATS - b->rolling) * (65536 / ROLL_BEATS);
  if (b->looping){
    int done = LOOP_BEATS - b->looping;
    pitch = done * (32768 / LOOP_BEATS);
    /* In the last part it turns the right way up again. */
    roll += fx_max(0, done - LOOP_BEATS * 5 / 8) * (32768 / (LOOP_BEATS * 3 / 8));
  }
  int cy = fx_cos(b->yaw), sy = fx_sin(b->yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int r[3], u[3];
  r[0] = sy;
  r[1] = -cy;
  r[2] = 0;
  u[0] = -(cy * sp >> 14);
  u[1] = -(sy * sp >> 14);
  u[2] = cp;
  ahead[0] = cy * cp >> 14;
  ahead[1] = sy * cp >> 14;
  ahead[2] = sp;
  for (int i = 0; i < 3; ++i){
    right[i] = (r[i] * cr - u[i] * sr) >> 14;
    up[i] = (u[i] * cr + r[i] * sr) >> 14;
  }
}
