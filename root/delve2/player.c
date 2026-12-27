/* The player: walking, jumping, climbing, swimming, being hurt; the eye and the hand with
 * the staff. */
#include "game.h"
#include "nightmare.h"
#include "figures.h"

struct Player pl;

#define RUN 5461                     /* 5 m/s, 16.16 m a tick */
#define CREEP 2400
#define WADE 3300
#define SWIM 3400
#define CLIMB 2500
#define JUMP 7291                    /* 1.2 m high */
#define FALL_MOST 40000
#define DASH 21845                   /* 4 m in 12 ticks */
#define DASH_TICKS 12
#define DASH_WAIT 52
#define SAFE_TICKS 54                /* after a wound nothing else hurts for so long */
#define LATE 6                       /* ticks after the edge in which one can still jump */
#define EARLY 9                      /* and before the ground */
#define PULL_UP 24                   /* ticks to get up an edge */
#define EDGE_LEAST 100               /* units: what is lower is a step */
#define EDGE_MOST 400                /* and higher out of reach (from the foot) */
#define PITCH_MOST 15000             /* 82 degrees */
#define REST 40                      /* ticks until breath comes back */
#define MEND 50                      /* ticks for a wound to close */
#define SPARK_WAIT 14

int flames_most(void){
  int n = 5 + (st.crystals >= 12) + (st.crystals >= 36) + (st.crystals >= 60) + (st.crystals >= 90);
  return n * 4;
}
int breath_most(void){
  int n = 6 + (st.crystals >= 24) + (st.crystals >= 48) + (st.crystals >= 75) + (st.crystals >= 105);
  return n * 16;
}

static void hand_reset(void);

/* Whether somebody who crouches has room at a place beside the player, 16.16 m away. */
static int room_at(int dx, int dy){
  int low = pl.over ? pl.m.z - FROM_UNITS(PLAYER_LOW) : pl.m.z;
  return clip_free(pl.m.x + dx, pl.m.y + dy, low, PLAYER_RADIUS, PLAYER_LOW, CLIP_WORLD);
}

/* Out of a wall that the player has been put into, by the shortest way; no further than they are
 * wide, so that it cannot be the other side of it. */
static void out_of_wall(void){
  static signed char way[16] = {1, 0, -1, 0, 0, 1, 0, -1, 1, 1, 1, -1, -1, 1, -1, -1};
  for (int far = 6; far <= PLAYER_RADIUS + 6; far += 6)
    for (int k = 0; k < 16; k += 2){
      int dx = FROM_UNITS(way[k] * far);
      int dy = FROM_UNITS(way[k + 1] * far);
      if (!room_at(dx, dy)) continue;
      pl.m.x = pl.px = pl.m.x + dx;
      pl.m.y = pl.py = pl.m.y + dy;
      return;
    }
}

void player_fit(void){
  int z = pl.m.z;
  int raised = 0;
  while (raised < 24 && !room_at(0, 0)){
    pl.m.z += FROM_UNITS(4) * player_up();
    raised += 1;
  }
  if (raised == 24){
    /* Not the floor: a wall. */
    pl.m.z = z;
    out_of_wall();
  }
  int high = pl.over ? pl.m.z - FROM_UNITS(PLAYER_HEIGHT) : pl.m.z;
  if (!clip_free(pl.m.x, pl.m.y, high, PLAYER_RADIUS, PLAYER_HEIGHT, CLIP_WORLD)) pl.crouch = 1;
  pl.m.height = (short)(pl.crouch ? PLAYER_LOW : PLAYER_HEIGHT);
}

void player_place(int x, int y, int z, int yaw){
  struct Player clean;
  int flames = pl.flames;
  int breath = pl.breath;
  int* a = (int*)&clean;
  for (int i = 0; i < (int)(sizeof(struct Player) / 4); ++i) a[i] = 0;
  pl = clean;
  pl.m.x = pl.px = x;
  pl.m.y = pl.py = y;
  pl.m.z = pl.pz = z + 1024;
  pl.m.radius = PLAYER_RADIUS;
  pl.m.height = PLAYER_HEIGHT;
  pl.m.step = 134;
  pl.yaw = yaw & ANGLE_MASK;
  pl.eye = EYE_HEIGHT;
  player_fit();
  if (pl.crouch) pl.eye = EYE_CROUCHED;
  pl.flames = flames;
  pl.breath = breath;
  pl.zone = region_zone(x, y, z + 65536, -1, 0);
  hand_reset();
}

int player_up(void){ return pl.over ? -1 : 1; }
int player_z(int height){ return pl.over ? pl.m.z - height : pl.m.z + height; }
int player_low(void){ return pl.over ? pl.m.z - FROM_UNITS(pl.m.height) : pl.m.z; }

void player_over(int over){
  if (pl.over == (over != 0)) return;
  int eye = player_z(pl.eye + pl.lag);
  int height = FROM_UNITS(pl.m.height);
  /* The body stays where it is: the foot is now where the head was. */
  pl.m.z += pl.over ? -height : height;
  pl.pz = pl.m.z;
  pl.over = over != 0;
  pl.m.over = pl.over;
  pl.m.vz = -pl.m.vz;
  pl.m.ground = 0;
  pl.cling = 0;
  pl.climb = 0;
  pl.fell = 0;
  pl.air = 20;
  pl.lag = (eye - pl.m.z) * player_up() - pl.eye;
}

void player_eye(int* at){
  at[0] = pl.m.x;
  at[1] = pl.m.y;
  at[2] = player_z(pl.eye);
}

void player_look(int* dir){
  int c = fx_cos(pl.pitch);
  dir[0] = (fx_cos(pl.yaw) * c) >> 14;
  dir[1] = (fx_sin(pl.yaw) * c) >> 14;
  dir[2] = fx_sin(pl.pitch);
}

int player_noticed(void){ return !pl.unseen && !pl.asleep && !pl.dead && !pl.skip; }

int player_hurt(int quarters, int x, int y, int push){
  if (pl.dead || pl.safe || pl.skip || pl.dash > 3 || game_fading()) return 0;
  int away = fx_atan2(pl.m.y - y, pl.m.x - x);
  if (!pl.heavy){
    pl.m.vx += BYDIR(push, fx_cos(away));
    pl.m.vy += BYDIR(push, fx_sin(away));
    if (push > 4000){
      pl.m.vz = fx_max(pl.m.vz, push / 3);
      pl.m.ground = 0;
    }
  }
  if (quarters <= 0) return 1;
  pl.hurt_yaw = (away + ANGLE_HALF) & ANGLE_MASK;
  pl.safe = SAFE_TICKS;
  pl.asleep = 0;
  pl.mend = 0;
  if (pl.ice){
    /* The skin of ice breaks instead. */
    pl.ice = 0;
    audio_effect(SFX_ICE_SHATTER, 230);
    dust_burst(pl.m.x, pl.m.y, player_z(65536), 0xFEB, 24, 4000);
    return 1;
  }
  pl.flames -= quarters;
  pl.hurt = 30;
  g_quake = fx_max(g_quake, 8);
  audio_moment(MOMENT_HURT, 0);
  if (pl.flames <= 0){
    pl.flames = 0;
    pl.dead = 1;
    audio_moment(MOMENT_DIE, 0);
  }
  return 1;
}

/* Is there water at a height over the foot? */
static int water_at(int up){
  int water = 0;
  int zone = region_zone(pl.m.x, pl.m.y, player_z(up), pl.zone, &water);
  return zone >= 0 && water;
}

/* A sweep of the player's, heights along their own up. */
static void sweep(struct Sweep* s, int* from, int* to, int radius, int high){ mover_sweep(&pl.m, s, from, to, radius, 0, high, CLIP_BODY); }

/* Is there an edge before the player that they can pull themselves up? Begins it. All heights
 * here are along their own up. */
static int edge(int dx, int dy){
  int foot = pl.m.z * player_up();
  int from[3];
  int to[3];
  struct Sweep s;
  int far = FROM_UNITS(PLAYER_RADIUS) + 14000;
  from[0] = pl.m.x + BYDIR(far, dx);
  from[1] = pl.m.y + BYDIR(far, dy);
  from[2] = foot + FROM_UNITS(EDGE_MOST + 20);
  to[0] = from[0];
  to[1] = from[1];
  to[2] = foot + FROM_UNITS(EDGE_LEAST);
  /* Up there first: nothing over the head, nothing before it. */
  int up[3];
  int at[3];
  at[0] = pl.m.x;
  at[1] = pl.m.y;
  at[2] = foot;
  up[0] = at[0];
  up[1] = at[1];
  up[2] = from[2];
  sweep(&s, from, to, 20, 40);
  if (!s.hit || s.n[2] < 11000 || s.part < 400) return 0;
  int top = s.z;
  int land_z = pl.over ? -(top + 600 + FROM_UNITS(PLAYER_LOW)) : top + 600;
  if (region_zone(from[0], from[1], (top + CM(50)) * player_up(), pl.zone, 0) < 0) return 0;
  if (!clip_free(from[0], from[1], land_z, PLAYER_RADIUS, PLAYER_LOW, CLIP_BODY)) return 0;
  up[2] = top + 6000;
  sweep(&s, at, up, PLAYER_RADIUS - 6, PLAYER_LOW);
  if (s.hit) return 0;
  from[2] = top + 6000;
  sweep(&s, up, from, PLAYER_RADIUS - 6, PLAYER_LOW);
  if (s.hit) return 0;
  for (int k = 0; k < 3; ++k) pl.climb_from[k] = at[k];
  pl.climb_to[0] = from[0];
  pl.climb_to[1] = from[1];
  pl.climb_to[2] = top + 600;
  pl.climb = PULL_UP;
  pl.m.vx = 0;
  pl.m.vy = 0;
  pl.m.vz = 0;
  audio_effect(SFX_CLIMB, 170);
  return 1;
}

/* A tick of pulling oneself up: first up, then forward. */
static void pull_up(void){
  pl.climb -= 1;
  int t = PULL_UP - pl.climb;
  int up = fx_min(t * 65536 / (PULL_UP * 2 / 3), 65536);
  int on = fx_max(t - PULL_UP / 3, 0) * 65536 / (PULL_UP - PULL_UP / 3);
  pl.m.x = pl.climb_from[0] + fx_mul(pl.climb_to[0] - pl.climb_from[0], on);
  pl.m.y = pl.climb_from[1] + fx_mul(pl.climb_to[1] - pl.climb_from[1], on);
  pl.m.z = (pl.climb_from[2] + fx_mul(pl.climb_to[2] - pl.climb_from[2], up)) * player_up();
  pl.m.ground = pl.climb == 0;
  if (pl.climb == 0 && !clip_free(pl.m.x, pl.m.y, pl.over ? pl.m.z - FROM_UNITS(PLAYER_HEIGHT) : pl.m.z, PLAYER_RADIUS, PLAYER_HEIGHT, CLIP_BODY)) pl.crouch = 1;
}

/* Up, down and along something that can be climbed. */
static int cling(struct Input* in){
  int out;
  if (pl.dash || pl.held || !things_climb(pl.m.x, pl.m.y, player_z(60000), &out)){
    pl.cling = 0;
    return 0;
  }
  int against = fx_turn(pl.yaw, out + ANGLE_HALF);
  int towards = (in->held & IN_FORWARD) && fx_abs(against) < 14000;
  if (!pl.cling && !(towards && (!pl.m.ground || pl.m.wall))) return 0;
  if (in->pressed & IN_JUMP){
    /* Off it, where one looks, or away from the wall. */
    pl.cling = 0;
    int away = fx_abs(against) < 14000 ? out : pl.yaw;
    pl.m.vx = BYDIR(4200, fx_cos(away));
    pl.m.vy = BYDIR(4200, fx_sin(away));
    pl.m.vz = 5200;
    pl.m.ground = 0;
    audio_effect(SFX_JUMP, 120);
    return 1;
  }
  pl.cling = 1;
  int along = ((in->held & IN_RIGHT) != 0) - ((in->held & IN_LEFT) != 0);
  int up = (in->held & IN_FORWARD) ? (pl.pitch * player_up() > -7000 ? CLIMB : -CLIMB) : (in->held & IN_BACK) ? -CLIMB : 0;
  pl.m.vx = BYDIR(-1400, fx_cos(out)) + BYDIR(along * 1800, fx_sin(pl.yaw));
  pl.m.vy = BYDIR(-1400, fx_sin(out)) - BYDIR(along * 1800, fx_cos(pl.yaw));
  pl.m.vz = up;
  if (up <= 0 && pl.m.ground){
    pl.cling = 0;
    return 0;
  }
  pl.m.ground = 0;
  if (up && g_ticks % 26 == 0) audio_effect(SFX_CLIMB, 90);
  /* Over the upper end. */
  if (up > 0 && edge(-fx_cos(out), -fx_sin(out))) pl.cling = 0;
  return 1;
}

/* What signs have done wears off; wounds close; breath comes back. */
static void wear(void){
  if (pl.safe) pl.safe -= 1;
  if (pl.hurt) pl.hurt -= 1;
  if (pl.glow) pl.glow -= 1;
  if (pl.unseen) pl.unseen -= 1;
  if (pl.burning) pl.burning -= 1;
  if (pl.ice) pl.ice -= 1;
  if (pl.feather) pl.feather -= 1;
  if (pl.heavy) pl.heavy -= 1;
  if (pl.swift) pl.swift -= 1;
  if (pl.asleep) pl.asleep -= 1;
  if (pl.sees) pl.sees -= 1;
  if (pl.skip) pl.skip -= 1;
  if (pl.held) pl.held -= 1;
  if (pl.dash_wait) pl.dash_wait -= 1;
  if (pl.spark_wait) pl.spark_wait -= 1;
  if (pl.mend && --pl.mend == 0 && !pl.dead){
    pl.flames = fx_min(pl.flames + 4, flames_most());
    audio_moment(MOMENT_FLAME, 0);
  }
  pl.rest += 1;
  if (pl.rest > REST && pl.breath < breath_most() && (g_ticks % 5 == 0 || pl.swift)) pl.breath += 1;
}

/* What water does. */
static void waters(void){
  int at_eye = water_at(pl.eye);
  int at_chest = water_at(72000);
  int at_knee = water_at(20000);
  int before = pl.wet;
  pl.wet = at_eye ? 3 : at_chest ? 2 : at_knee ? 1 : 0;
  if (pl.wet >= 2 && before < 2 && pl.m.vz < -4000) audio_effect(SFX_STEP_WATER, 220);
  else if ((pl.wet == 3 && before < 3) || (pl.wet < 3 && before == 3)) audio_effect(SFX_STEP_WATER, 130);
  if (pl.wet == 3) hum_at(HUM_WATER, pl.m.x, pl.m.y, pl.m.z, 125);
  if (pl.wet >= 2 && !pl.m.ground && g_ticks % 38 == 0 && fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py) > 600) audio_effect(SFX_FISH_SWIM, 85);
  if (pl.wet && pl.burning) pl.burning = 0;
  /* With a skin of ice one stands on it. */
  if (pl.ice && !at_knee && pl.m.vz <= 0 && water_at(-9000)){
    pl.m.vz = 0;
    pl.m.ground = 1;
    pl.m.on = HIT_NOTHING;
    if (g_ticks % 9 == 0) dust_burst(pl.m.x, pl.m.y, pl.m.z, 0xFEC, 3, 900);
  }
}

/* The way they want to go, in the world, of length up to 1 (16.16). */
static void wish(struct Input* in, int* x, int* y){
  int f = ((in->held & IN_FORWARD) != 0) - ((in->held & IN_BACK) != 0);
  int r = (((in->held & IN_RIGHT) != 0) - ((in->held & IN_LEFT) != 0)) * player_up();
  int one = f && r ? 46341 : 65536;
  int c = fx_cos(pl.yaw);
  int s = fx_sin(pl.yaw);
  *x = BYDIR(f * one, c) + BYDIR(r * one, s);
  *y = BYDIR(f * one, s) - BYDIR(r * one, c);
}

/* Steps are heard. */
static void steps(void){
  int went = fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py);
  int before = pl.stride;
  if (!pl.m.ground || pl.dash){
    return;
  }
  pl.stride += went;
  if (before / 144180 != pl.stride / 144180 && went > 400){
    int sound = pl.wet ? SFX_STEP_WATER : realm_step();
    audio_effect(sound, pl.crouch ? 40 : 105);
  }
}

/* Somebody who walks straight at a post or a door's frame and is only caught by the shoulder
 * steps aside a little, as one does without thinking: to the nearer side on which the way is
 * free. dx, dy: where they want to go, of length one. */
#define ASIDE 8500                   /* 13 cm; tried once, twice and three times as far */
#define ASIDE_STEP 2300              /* and gone so far in a tick, 2 m/s */
#define ASIDE_FREE 29500             /* 45 cm must be free ahead then */
static void shoulder(int dx, int dy){
  int from[3];
  int beside[3];
  int ahead[3];
  struct Sweep s;
  int far = fx_near_hypot(dx, dy);
  if (!pl.m.wall || far < 30000) return;
  dx = fx_div(dx, far) >> 2;
  dy = fx_div(dy, far) >> 2;
  if ((pl.m.wall_n[0] * dx + pl.m.wall_n[1] * dy) >> 14 > -11500) return;
  from[0] = pl.m.x;
  from[1] = pl.m.y;
  from[2] = beside[2] = ahead[2] = pl.m.z * player_up() + 700;
  for (int k = 1; k <= 3; ++k)
    for (int side = -1; side <= 1; side += 2){
      int off = side * k * ASIDE;
      beside[0] = from[0] + BYDIR(off, -dy);
      beside[1] = from[1] + BYDIR(off, dx);
      sweep(&s, from, beside, PLAYER_RADIUS, pl.m.height);
      if (s.hit) continue;
      ahead[0] = beside[0] + BYDIR(ASIDE_FREE, dx);
      ahead[1] = beside[1] + BYDIR(ASIDE_FREE, dy);
      sweep(&s, beside, ahead, PLAYER_RADIUS, pl.m.height);
      if (s.hit) continue;
      int nx = pl.m.x + BYDIR(side * ASIDE_STEP, -dy);
      int ny = pl.m.y + BYDIR(side * ASIDE_STEP, dx);
      /* What leans over was not in the way of somebody a little higher. */
      if (!clip_free(nx, ny, player_low(), PLAYER_RADIUS, pl.m.height, CLIP_WORLD)) continue;
      pl.m.x = nx;
      pl.m.y = ny;
      return;
    }
}

static int wedged;                   /* ticks in the air without getting anywhere */

void player_tick(struct Input* in){
  int wx;
  int wy;
  pl.px = pl.m.x;
  pl.py = pl.m.y;
  pl.pz = pl.m.z;
  pl.roll = fx_toward(pl.roll, pl.over ? ANGLE_HALF : 0, 1500);
  if (pl.dead){
    pl.dead += 1;
    pl.m.vx = pl.m.vx * 7 / 8;
    pl.m.vy = pl.m.vy * 7 / 8;
    pl.m.vz = fx_max(pl.m.vz - GRAVITY, -FALL_MOST);
    pl.eye = fx_max(pl.eye - 1800, 16000);
    mover_tick(&pl.m);
    return;
  }
  wear();
  if (pl.climb){
    pull_up();
    return;
  }
  waters();
  wish(in, &wx, &wy);
  if (pl.asleep){
    wx = 0;
    wy = 0;
    if (in->pressed & (IN_JUMP | IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_SEND | IN_WRITE)) pl.asleep = fx_min(pl.asleep, 20);
  }
  if (pl.held){
    wx = 0;
    wy = 0;
    pl.m.vx = 0;
    pl.m.vy = 0;
    pl.m.vz = 0;
  }
  /* Crouching; nobody can get up where there is no room. */
  if (in->held & IN_CROUCH) pl.crouch = 1;
  else if (pl.crouch){
    int from[3];
    int to[3];
    struct Sweep s;
    from[0] = to[0] = pl.m.x;
    from[1] = to[1] = pl.m.y;
    from[2] = pl.m.z * player_up() + 500;
    to[2] = from[2] - 500 + FROM_UNITS(PLAYER_HEIGHT - PLAYER_LOW);
    sweep(&s, from, to, PLAYER_RADIUS - 2, PLAYER_LOW);
    int stand_z = pl.over ? pl.m.z - FROM_UNITS(PLAYER_HEIGHT) : pl.m.z;
    if (!s.hit && clip_free(pl.m.x, pl.m.y, stand_z, PLAYER_RADIUS, PLAYER_HEIGHT, CLIP_BODY)) pl.crouch = 0;
  }
  pl.m.height = (short)(pl.crouch ? PLAYER_LOW : PLAYER_HEIGHT);
  if (in->pressed & IN_JUMP) pl.want_jump = EARLY;
  else if (pl.want_jump) pl.want_jump -= 1;

  if (!pl.held && cling(in)){
    mover_tick(&pl.m);
  } else if (pl.wet >= 2 && !pl.heavy){
    /* Swimming: where one looks. */
    int dir[3];
    player_look(dir);
    int f = ((in->held & IN_FORWARD) != 0) - ((in->held & IN_BACK) != 0);
    int vx = fx_mul(wx, SWIM);
    int vy = fx_mul(wy, SWIM);
    int vz = f && pl.wet == 3 ? BYDIR(f * SWIM, dir[2]) * player_up() : 0;
    if (in->held & IN_JUMP) vz = SWIM;
    if (in->held & IN_CROUCH) vz = -SWIM;
    if (!vz) vz = pl.wet == 3 ? 700 : 0;
    pl.m.vx += (vx - pl.m.vx) / 8;
    pl.m.vy += (vy - pl.m.vy) / 8;
    pl.m.vz += (vz - pl.m.vz) / 8;
    pl.m.ground = 0;
    /* Out over an edge. */
    if (pl.m.wall && (wx || wy) && edge(-pl.m.wall_n[0], -pl.m.wall_n[1])) return;
    mover_tick(&pl.m);
    pl.air = 0;
  } else {
    int most = pl.crouch ? CREEP : pl.wet ? WADE : RUN;
    if (pl.swift) most = most * 5 / 4;
    if (pl.heavy) most = most * 3 / 5;
    if (g_staff.writing) most = most * 3 / 4;
    int vx = fx_mul(wx, most);
    int vy = fx_mul(wy, most);
    int how = pl.m.ground ? 4 : 14;
    if (!pl.m.ground && !wx && !wy) how = 60;
    /* Let collision slide the dash along a wall, but do not let walking
     * acceleration cancel the impulse on the second and later ticks. */
    if (!pl.dash){
      pl.m.vx += (vx - pl.m.vx) / how;
      pl.m.vy += (vy - pl.m.vy) / how;
    }
    if ((in->pressed & IN_DASH) && !pl.dash_wait && !pl.held && !pl.asleep && !pl.crouch){
      pl.dash = DASH_TICKS;
      pl.dash_wait = DASH_WAIT;
      if (!wx && !wy){
        wx = -fx_cos(pl.yaw) * 4;
        wy = -fx_sin(pl.yaw) * 4;
      }
      pl.m.vx = fx_mul(wx, DASH);
      pl.m.vy = fx_mul(wy, DASH);
      pl.m.vz = fx_max(pl.m.vz, 0);
      audio_effect(SFX_DASH, 170);
    }
    if (pl.dash){
      pl.m.vz = fx_max(pl.m.vz, -200);
    } else {
      int pull = GRAVITY;
      if (pl.feather) pull = pl.m.vz < 0 ? GRAVITY / 7 : GRAVITY / 3;
      if (pl.heavy) pull = GRAVITY * 3;
      /* Who lets go of the key early jumps lower. */
      if (pl.m.vz > 2500 && !(in->held & IN_JUMP) && pl.air < 30 && pl.air > 0 && !pl.feather && pl.want_jump == 0 && pl.fell == 1) pull = GRAVITY * 2;
      pl.m.vz = fx_max(pl.m.vz - pull, pl.feather ? -2600 : -FALL_MOST);
    }
    if (pl.want_jump && (pl.m.ground || pl.air < LATE) && !pl.held && !pl.asleep){
      pl.want_jump = 0;
      pl.m.vz = JUMP;
      pl.m.ground = 0;
      pl.air = LATE;
      pl.fell = 1;                   /* a jump of one's own, not a throw */
      audio_effect(SFX_JUMP, 90);
    }
    int was = pl.m.ground;
    int speed = pl.m.vz;
    if (pl.m.ground && pl.m.vz < 0) pl.m.vz = 0;
    mover_tick(&pl.m);
    /* Cover the last full step before braking. */
    if (pl.dash && --pl.dash == 0){
      pl.m.vx = pl.m.vx / 4;
      pl.m.vy = pl.m.vy / 4;
    }
    if (pl.m.ground){
      if (!was && speed < -3000){
        audio_effect(speed < -9000 ? SFX_FALL_SHOCK : SFX_LAND, fx_min(60 - speed / 130, 220));
        pl.lag -= fx_min(-speed * 2, 26000);
        if (pl.heavy) act_at(SIGN_FALL, pl.m.x, pl.m.y, pl.m.z, pl.m.floor_n, pl.zone, BY_PLAYER);
      }
      pl.air = 0;
      pl.fell = 0;
      if (!pl.dash) shoulder(wx, wy);
    } else {
      pl.air += 1;
      /* Caught between two slopes, standing on neither: one can jump from there as well. */
      if (fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py) < 200 && fx_abs(pl.m.z - pl.pz) < 200) wedged += 1;
      else wedged = 0;
      if (wedged > 10) pl.air = 0;
      /* An edge before them, on the way up or down. */
      if (pl.m.wall && (in->held & IN_FORWARD) && pl.m.vz < 5200 && !pl.held){
        int facing = (pl.m.wall_n[0] * fx_cos(pl.yaw) + pl.m.wall_n[1] * fx_sin(pl.yaw)) >> 14;
        if (facing < -8000) edge(-pl.m.wall_n[0], -pl.m.wall_n[1]);
      }
    }
  }
  steps();
  /* The eye follows steps softly. */
  if (pl.m.ground && fx_abs(pl.m.stepped) > 2000) pl.lag -= fx_clamp(pl.m.stepped, -40000, 40000);
  pl.lag = pl.lag * 13 / 16;
  int want = pl.asleep ? 22000 : pl.crouch ? EYE_CROUCHED : EYE_HEIGHT;
  pl.eye += (want - pl.eye) / 5;
  int zone = region_zone(pl.m.x, pl.m.y, player_z(pl.eye), pl.zone, 0);
  if (zone >= 0) pl.zone = zone;
  /* Sparks. */
  if ((in->held & IN_SEND) && !g_staff.writing && g_staff.loaded[0] == SIGN_NONE && !pl.spark_wait && !pl.asleep && !pl.held && (st.flags & SAVED_STAFF)){
    int eye[3];
    int dir[3];
    player_eye(eye);
    player_look(dir);
    struct Shot* s = shot_new(SHOT_SPARK, SIGN_NONE, BY_PLAYER, eye, dir, 45000);
    if (s) s->power = (short)(st.crystals >= 40 ? 2 : 1);
    pl.spark_wait = SPARK_WAIT;
    audio_effect(SFX_SPARK, 105);
  }
}

/* ---- The hands ---- */

/* Deterministic eye-frame motion and spring state for the hands and staff. */
static int hand_beat;
static int hand_yaw;
static int hand_pitch;
static int sway_y;
static int sway_z;
static int fall_z;
static int walk_mix;
static int w_y;
static int w_z;
static int w_vy;
static int w_vz;
static int w_flick_y;
static int w_flick_z;
static int w_last_count;
static int climb_dist;
static int swim_phase;
static int sleep_at;
static int set_is_wall;
static int feel_at;
static int feel_wait;

/* Reset viewmodel lag and spring accumulators when placing the player. */
static void hand_reset(void){
  hand_beat = g_beats;
  hand_yaw = pl.yaw;
  hand_pitch = pl.pitch;
  sway_y = 0;
  sway_z = 0;
  fall_z = 0;
  walk_mix = 0;
  w_y = 0;
  w_z = 0;
  w_vy = 0;
  w_vz = 0;
  w_flick_y = 0;
  w_flick_z = 0;
  w_last_count = 0;
  climb_dist = 0;
  swim_phase = 0;
  sleep_at = 0;
  set_is_wall = 0;
  feel_at = 0;
  feel_wait = 0;
}

/* Compute interpolated tag position (16.16 m in eye frame) between pose and pose2. */
static void staff_spot(struct FigureDraw* d, int tag, int* out){
  int a[3];
  int b[3];
  int dir[3];
  figure_spot(FIG_STAFF, d->pose, tag, a, dir);
  if (d->mix && d->pose2 != d->pose){
    figure_spot(FIG_STAFF, d->pose2, tag, b, dir);
    for (int i = 0; i < 3; ++i) a[i] += (b[i] - a[i]) * d->mix >> 8;
  }
  out[0] = d->x + FROM_UNITS(a[0]);
  out[1] = d->y + FROM_UNITS(a[1]);
  out[2] = d->z + FROM_UNITS(a[2]);
}

/* Emit self-effect visuals directly onto a visible hand position (over = 2 eye frame).
 * Note: at hand depth (~0.45 m), glow size 1 is ~1.6 px radius, so sparks stay at size 1..2
 * and soft glows at size 5..14 to read cleanly at 320x236 without blocky squares. */
static void hand_effects_at(struct Frame* f, int* p, int seed){
  int px = p[0] - 800;
  int py = p[1];
  int pz = p[2];
  /* pl.burning: flickering orange-gold flame tongues and tiny rising embers off the knuckles. */
  if (pl.burning){
    for (int k = 0; k < 5; ++k){
      int phase = (g_beats * 3 + k * 6 + seed * 5) % 24;
      int ox = fx_sin(g_beats * 1400 + k * 14000 + seed * 9000) >> 5;
      int oz = phase * 340;
      int col = phase < 7 ? 0x6EF : phase < 14 ? 0x2AF : 0x15F;
      if (phase > 16) glow_add(f, px, py + ox, pz + 800 + oz, 1, 0x3BF, GLOW_SPARK, 2);
      else glow_add(f, px, py + ox, pz + 600 + oz, fx_max(11 - phase / 2, 4), col, GLOW_ROUND, 2);
    }
  }
  /* pl.ice: crisp cyan-white crystalline glints clinging to fingers and drifting frost mist. */
  if (pl.ice){
    for (int k = 0; k < 5; ++k){
      int ang = g_beats * 360 + k * 13107 + seed * 7000;
      int oy = (fx_cos(ang) * 3) >> 4;
      int oz = (fx_sin(ang) * 3) >> 4;
      int pulse = ((g_beats + k * 5) % 20) < 5;
      glow_add(f, px, py + oy, pz + oz, pulse ? 5 : 1, pulse ? 0xFFF : 0xFC8, pulse ? GLOW_ROUND : GLOW_SPARK, 2);
    }
    int fall = (g_beats * 2 + seed * 9) % 28;
    glow_add(f, px, py + (fx_sin(g_beats * 400 + seed * 5000) >> 4), pz - fall * 240, 9, 0xA85, GLOW_ROUND, 2);
  }
  /* pl.feather: buoyant sky-blue and pale-white motes floating lightly upward off fingers. */
  if (pl.feather){
    for (int k = 0; k < 4; ++k){
      int rise = (g_beats * 2 + k * 9 + seed * 7) % 32;
      int drift = fx_sin(g_beats * 620 + k * 16384 + seed * 4000) >> 3;
      glow_add(f, px, py + drift, pz - 800 + rise * 420, fx_max(7 - rise / 6, 3), k & 1 ? 0xE95 : 0xFEC, GLOW_ROUND, 2);
    }
  }
  /* pl.heavy: dense leaden-ochre motes sinking steadily down off the hand. */
  if (pl.heavy){
    for (int k = 0; k < 4; ++k){
      int drop = (g_beats * 3 + k * 8 + seed * 6) % 28;
      int ox = ((k - 1) * 1400) + (fx_sin(g_beats * 300 + k * 9000) >> 5);
      glow_add(f, px, py + ox, pz + 1800 - drop * 420, 1, 0x36A, GLOW_SPARK, 2);
      glow_add(f, px, py + ox, pz + 1800 - drop * 420, 5, 0x247, GLOW_ROUND, 2);
    }
  }
  /* pl.unseen: dark-indigo shadow specks and dim violet veil curling around the hand. */
  if (pl.unseen){
    for (int k = 0; k < 5; ++k){
      int ang = g_beats * 420 + k * 13107 + seed * 8000;
      int oy = fx_cos(ang) >> 2;
      int oz = fx_sin(ang) >> 3;
      if (k & 1) glow_add(f, px, py + oy, pz + oz, 1, 0x312, GLOW_DUST, 2);
      else glow_add(f, px, py + oy, pz + oz, 9, 0x514, GLOW_ROUND, 2);
    }
  }
  /* pl.glow: warm golden sunlight aura and fine bright sparkles around the hand. */
  if (pl.glow){
    int pulse = 18 + ((fx_sin(g_beats * 650 + seed * 5000) + 16384) >> 12);
    glow_add(f, px, py, pz + 600, pulse, 0x37B, GLOW_ROUND, 2);
    for (int k = 0; k < 3; ++k){
      int ang = g_beats * 520 + k * 21845 + seed * 9000;
      glow_add(f, px, py + (fx_cos(ang) >> 2), pz + (fx_sin(ang) >> 2), 1, 0xAEF, GLOW_SPARK, 2);
    }
  }
}

/* Advance deterministic hand lag, writing nib spring, climb/swim accumulators once per beat. */
static void hand_step(void){
  if (hand_beat == g_beats) return;
  hand_beat = g_beats;
  struct Staff* w = &g_staff;

  /* Turn and pitch lag: hand trails opposite camera rotation and springs back cleanly. */
  int dyaw = fx_turn(hand_yaw, pl.yaw);
  int dpitch = pl.pitch - hand_pitch;
  hand_yaw = pl.yaw;
  hand_pitch = pl.pitch;
  sway_y = fx_clamp(sway_y * 12 / 16 - dyaw * 3, -6400, 6400);
  sway_z = fx_clamp(sway_z * 12 / 16 - dpitch * 3, -5200, 5200);

  /* Smooth walk swing blend so starting/stopping never pops. */
  int walks = pl.m.ground && !pl.asleep && !pl.held && fx_near_hypot(pl.m.vx, pl.m.vy) > 1200;
  walk_mix = fx_toward(walk_mix, walks ? 256 : 0, 24);

  /* Falling rise / jump dip. */
  if (!pl.m.ground && pl.wet < 2 && !pl.cling && !pl.climb && !pl.held){
    int want = pl.m.vz < 0 ? fx_min(-pl.m.vz * 3 / 4, 7200) : -fx_min(pl.m.vz / 3, 2400);
    fall_z += (want - fall_z) / 4;
  } else {
    fall_z = fall_z * 12 / 16;
  }

  /* Hand-over-hand climb distance and swimming stroke phase. */
  if (pl.cling){
    climb_dist += fx_abs(pl.m.z - pl.pz) + fx_near_hypot(pl.m.x - pl.px, pl.m.y - pl.py) / 2;
  }
  if (pl.wet >= 2){
    int spd = fx_near_hypot(pl.m.vx, pl.m.vy) + fx_abs(pl.m.vz);
    swim_phase += 14 + fx_min(spd / 85, 44);
  }
  if (pl.asleep > 16) sleep_at = fx_min(sleep_at + 1, 24);
  else if (pl.asleep > 0) sleep_at = fx_max(sleep_at - 1, 0);
  else sleep_at = 0;

  /* Crouched in a narrow passage: periodically reach the left hand out to feel the wall. */
  if (feel_wait > 0) feel_wait -= 1;
  if (pl.crouch && pl.m.ground && !pl.asleep && !pl.held && !pl.climb && !pl.cling && pl.wet < 2 && !w->writing && !w->sent){
    if (feel_at > 0){
      feel_at += 1;
      if (feel_at >= 64){
        feel_at = 0;
        feel_wait = 150 + (g_beats & 63);
      }
    } else if (feel_wait == 0 && walk_mix > 60){
      int from[3];
      int to[3];
      struct Sweep s;
      int lx = -fx_sin(pl.yaw);
      int ly = fx_cos(pl.yaw);
      from[0] = pl.m.x;
      from[1] = pl.m.y;
      from[2] = pl.m.z * player_up() + 36000;
      to[0] = from[0] + BYDIR(FROM_UNITS(PLAYER_RADIUS) + 58000, lx);
      to[1] = from[1] + BYDIR(FROM_UNITS(PLAYER_RADIUS) + 58000, ly);
      to[2] = from[2];
      sweep(&s, from, to, 16, 40);
      if (s.hit) feel_at = 1;
      else feel_wait = 24;
    }
  } else {
    feel_at = 0;
  }

  /* Detect whether SAY_SET just stamped a floor/ceiling or a vertical wall. */
  if (w->sent == 1 && w->how == SAY_SET){
    int best = -1;
    int best_left = -1;
    for (int i = 0; i < RUNES_MAX; ++i){
      if (runes[i].sign == SIGN_NONE || runes[i].by != BY_PLAYER) continue;
      if (runes[i].left > best_left){
        best_left = runes[i].left;
        best = i;
      }
    }
    if (best >= 0) set_is_wall = fx_abs(runes[best].n[2]) < 10000;
    else set_is_wall = pl.pitch > -3500;
  }

  /* Weighted writing spring: follows the active stroke with acceleration, stop, and corner flick. */
  if (w->writing){
    static int way_x[4] = {0, -1, 1, 0};
    static int way_y[4] = {-1, 0, 0, 1};
    int cx = 0;
    int cy = 0;
    int lo_x = 0;
    int hi_x = 0;
    int lo_y = 0;
    int hi_y = 0;
    for (int i = 0; i < w->count; ++i){
      int len = 7600 * fx_min(w->age[i] + 2, 6) / 6;
      if (i == 3) len = len * 5 / 8;
      cx += way_x[(int)w->stroke[i]] * len;
      cy += way_y[(int)w->stroke[i]] * len;
      lo_x = fx_min(lo_x, cx);
      hi_x = fx_max(hi_x, cx);
      lo_y = fx_min(lo_y, cy);
      hi_y = fx_max(hi_y, cy);
    }
    int mx = (lo_x + hi_x) / 2;
    int my = (lo_y + hi_y) / 2;
    /* Eye-frame target: aligns staff crystal right onto writing_draw strokes (+y left, +z up). */
    int ty = -(cx - mx) - fx_clamp(w->drag_x * 260, -5600, 5600);
    int tz = (cy - my) - fx_clamp(w->drag_y * 260, -5600, 5600);
    if (w->count > w_last_count && w->count > 0){
      int s = (int)w->stroke[w->count - 1];
      w_vy += -way_x[s] * 1700;
      w_vz += way_y[s] * 1700;
      w_flick_y = -way_x[s] * 2600;
      w_flick_z = way_y[s] * 2600;
    }
    w_last_count = w->count;
    w_vy = w_vy * 9 / 16 + (ty - w_y) * 5 / 16;
    w_vz = w_vz * 9 / 16 + (tz - w_z) * 5 / 16;
    w_y = fx_clamp(w_y + w_vy, -14000, 16000);
    w_z = fx_clamp(w_z + w_vz, -11000, 12000);
    w_flick_y = w_flick_y * 10 / 16;
    w_flick_z = w_flick_z * 10 / 16;
  } else {
    w_last_count = 0;
    w_y = w_y * 10 / 16;
    w_z = w_z * 10 / 16;
    w_vy = 0;
    w_vz = 0;
    w_flick_y = 0;
    w_flick_z = 0;
  }
}

void player_draw(struct Frame* f){
  if (!(st.flags & SAVED_STAFF) || pl.dead > 40) return;
  hand_step();
  struct Staff* w = &g_staff;
  int anim = STAFF_REST;
  int at = g_beats;
  int held = w->loaded[0] != SIGN_NONE;
  int two_hand = 0;

  if (held) anim = STAFF_HOLD;
  else if (walk_mix > 40){
    anim = STAFF_WALK;
    at = pl.stride / 5200;
  }
  if (w->writing){
    anim = STAFF_WRITE;
    at = g_beats;
  }
  if (w->sent && w->sent <= 16){
    if (w->how == SAY_SEND) anim = STAFF_SEND;
    else if (w->how == SAY_SELF) anim = STAFF_SELF;
    else anim = set_is_wall ? STAFF_SET_WALL : STAFF_SET_DOWN;
    at = w->sent - 1;
  } else if (pl.spark_wait > 2 && !w->sent && !w->writing){
    anim = STAFF_SPARK;
    at = SPARK_WAIT - pl.spark_wait;
  }

  /* Two-handed full-body states take over cleanly when active. */
  if (pl.wet >= 2 && !w->writing && !(w->sent && w->sent <= 14)){
    anim = STAFF_SWIM;
    at = swim_phase / 16;
    two_hand = 1;
  }
  if (pl.cling){
    anim = STAFF_CLING;
    at = climb_dist / 12000;
    two_hand = 1;
  }
  if (pl.climb){
    anim = STAFF_CLIMB;
    at = PULL_UP - pl.climb;
    two_hand = 1;
  }
  if (pl.held){
    anim = STAFF_HELD;
    at = g_beats;
    two_hand = 1;
  }
  if (pl.hurt > 12){
    int front = fx_abs(fx_turn(pl.yaw, pl.hurt_yaw)) < 20000;
    anim = front ? STAFF_SHIELD : STAFF_HURT;
    at = (30 - pl.hurt) * 16 / 18;
    if (front) two_hand = 1;
  }
  if (pl.asleep){
    anim = STAFF_ASLEEP;
    at = sleep_at;
    two_hand = 1;
  }

  /* Crouched wall-feel and bare-staff (crystal gone at the end) overrides. */
  if (!two_hand && feel_at > 0 && !w->writing && !(w->sent && w->sent <= 16)){
    anim = w->bare ? STAFF_BARE_FEEL : STAFF_FEEL;
    at = feel_at;
  } else if (!two_hand && w->bare){
    if (w->writing){
      anim = STAFF_BARE_WRITE;
      at = g_beats;
    } else {
      anim = STAFF_BARE;
      at = walk_mix > 40 ? pl.stride / 5200 : g_beats;
    }
  }

  /* Eye-frame placement: rest pose is already composed cleanly in the lower-right. */
  int x = 0;
  int y = 0;
  int z = 0;
  int yaw = 0;
  int tip = 0;
  int lean = 0;

  /* Subtle chest breathing at rest, holding, bare, or sleeping. */
  if (anim == STAFF_REST || anim == STAFF_HOLD || anim == STAFF_ASLEEP || anim == STAFF_BARE){
    z += fx_sin(g_beats * 420) >> 5;
  }
  /* Bare staff cast impulse so gestures still read clearly when the crystal is gone. */
  if (w->bare && !two_hand && w->sent && w->sent <= 14){
    int k = w->sent <= 6 ? w->sent : 15 - w->sent;
    if (w->how == SAY_SEND){ x += k * 1400; y += k * 900; tip += k * 420; }
    else if (w->how == SAY_SELF){ x -= k * 900; y += k * 1600; z -= k * 700; }
    else { x += k * 1000; z -= k * 1200; tip += k * 460; }
  }
  /* Walking swing from pl.stride. */
  if (!two_hand && !w->writing && walk_mix > 0){
    int sx = (fx_sin(pl.stride / 5) >> 4) * walk_mix / 256;
    int sz = (fx_sin(pl.stride * 2 / 5) >> 5) * walk_mix / 256;
    y += sx;
    z += sz;
    lean += sx / 5;
  }
  /* Turn/pitch lag, landing dip (pl.lag), and falling rise (fall_z). */
  int lag_scale = two_hand ? 2 : 1;
  y += sway_y / lag_scale;
  z += sway_z / lag_scale + pl.lag / (two_hand ? 5 : 3) + (two_hand ? 0 : fall_z);
  yaw += -sway_y / (two_hand ? 7 : 4);
  tip += -sway_z / (two_hand ? 7 : 5) - (pl.lag < 0 ? (-pl.lag) / 14 : 0);
  lean += sway_y / (two_hand ? 8 : 5);

  /* Heavy sags leadenly; feather floats lightly upward. */
  if (pl.heavy && !pl.asleep){
    z -= 4200;
    tip += 1200;
  }
  if (pl.feather && !pl.asleep){
    z += 2600 + (fx_sin(g_beats * 680) >> 4);
  }
  /* Subtle tremor when burning. */
  if (pl.burning && !pl.asleep){
    y += fx_sin(g_beats * 3700) >> 7;
    z += fx_cos(g_beats * 4300) >> 7;
  }

  /* Weighted writing motion and corner flick angles. */
  if (anim == STAFF_WRITE || anim == STAFF_BARE_WRITE){
    y += w_y;
    z += w_z;
    yaw += -(w_vy + w_flick_y) / 2;
    tip += -(w_vz + w_flick_z) / 2;
    lean += (w_vy + w_flick_y) / 3;
  }

  struct FigureDraw* d = draw_figure(f, FIG_STAFF, anim, at, x, y, z, yaw, pl.zone);
  if (!d) return;
  d->look = LOOK_HELD;
  /* The held figure passes the crystal choice in the frame. Workers
   * do not consult the game process's copy of progress. */
  d->much = (st.spare[NIGHT_WINS] & NIGHT_ALL) == NIGHT_ALL;
  d->tip = (short)fx_clamp(tip, -6000, 6000);
  d->lean = (short)fx_clamp(lean, -6000, 6000);

  /* Sample true world light at the player's eye, then blend sign-light and self-effect hues. */
  unsigned lit = draw_light_at(pl.m.x, pl.m.y, player_z(pl.eye), pl.zone);
  int lr = fx_max((int)((lit >> 1) & 511), 36);
  int lg = fx_max((int)((lit >> 11) & 511), 40);
  int lb = fx_max((int)((lit >> 21) & 511), 46);
  /* Gentle green lantern light from the crystal onto the fingers and sleeve (unless bare). */
  if (!two_hand && !pl.unseen && !w->bare){
    lr += 18;
    lg += 44;
    lb += 24;
  }
  /* Loaded sign casts its own coloured light onto the fingers. */
  if (held && !two_hand){
    struct SignKind* sk = &g_sign[w->loaded[0]];
    lr += sk->r * 3 / 5;
    lg += sk->g * 3 / 5;
    lb += sk->b * 3 / 5;
  }
  /* Self-sign light floods hands and washes smoothly upward over the picture from below! */
  if (w->sent >= 2 && w->sent <= 15 && w->how == SAY_SELF){
    int sign = w->said >= 0 && w->said < SIGN_COUNT ? w->said : SIGN_LIGHT;
    struct SignKind* sk = &g_sign[sign];
    int k = w->sent <= 7 ? w->sent - 1 : 16 - w->sent;
    lr += sk->r * k / 7;
    lg += sk->g * k / 7;
    lb += sk->b * k / 7;
    int rise = -26000 + (w->sent - 2) * 1850;
    int fade_k = fx_clamp(k * 5 / 6 + 1, 1, 5);
    int col = dimmed_colour(sk->colour, fade_k);
    for (int s = -2; s <= 2; ++s){
      glow_add(f, 36000, s * 11000, rise - fx_abs(s) * 2800, 52 + k * 5, col, GLOW_ROUND, 2);
    }
    if (f->tint_by == 0){
      f->tint = sk->colour;
      f->tint_by = fx_min(k / 3 + 1, 3);
    }
  }
  /* Self-effects colour the hands directly so no status icon is needed. */
  if (pl.burning){
    int flick = (fx_sin(g_beats * 2100) >> 9);
    lr = fx_max(lr + 260 + flick, 420);
    lg = fx_max(lg + 105 + flick / 2, 185);
    lb = lb / 2;
  }
  if (pl.ice){
    lr = fx_max(lr, 145);
    lg = fx_max(lg + 175, 325);
    lb = fx_max(lb + 245, 445);
  }
  if (pl.feather){
    lr += 65;
    lg += 115;
    lb += 190;
  }
  if (pl.heavy){
    lr = lr * 2 / 3 + 48;
    lg = lg * 2 / 3 + 32;
    lb = lb / 2;
  }
  if (pl.glow){
    lr += 230;
    lg += 195;
    lb += 105;
  }
  if (pl.unseen){
    lr = lr / 4 + 14;
    lg = lg / 5 + 10;
    lb = lr + 34;
  }
  d->light = (unsigned)fx_clamp(lr, 8, 500) << 1 | (unsigned)fx_clamp(lg, 8, 500) << 11 | (unsigned)fx_clamp(lb, 8, 500) << 21;

  int head[3];
  int rhand[3];
  int lhand[3];
  staff_spot(d, STAFF_TAG_HEAD, head);
  staff_spot(d, STAFF_TAG_RHAND, rhand);
  staff_spot(d, STAFF_TAG_LHAND, lhand);

  if (d->much && !w->bare) glow_add(f, head[0] - 800, head[1], head[2], 22, 0x49F, GLOW_ROUND, 2);
  /* Writing nib glow right on the staff crystal, or at the fingertips when bare. */
  if (anim == STAFF_WRITE){
    glow_add(f, head[0] - 800, head[1], head[2], 12, d->much ? 0x5DF : 0x9FB, GLOW_ROUND, 2);
  } else if (anim == STAFF_BARE_WRITE){
    glow_add(f, rhand[0] - 800, rhand[1] + 1200, rhand[2] + 1600, 10, 0x9FB, GLOW_ROUND, 2);
  }
  /* Cast flashes for SEND and SET_DOWN / SET_WALL so each gesture reads clearly in 12 beats. */
  int* cast_at = w->bare ? rhand : head;
  if (w->sent >= 2 && w->sent <= 11 && w->how == SAY_SEND){
    int col = w->said >= 0 && w->said < SIGN_COUNT ? g_sign[w->said].colour : 0xAF9;
    int k = w->sent <= 6 ? 9 : (12 - w->sent) * 3 / 2;
    glow_add(f, cast_at[0] - 800, cast_at[1], cast_at[2], 18 + w->sent * 2, dimmed_colour(col, k), GLOW_ROUND, 2);
  } else if (w->sent >= 3 && w->sent <= 12 && w->how == SAY_SET){
    int col = w->said >= 0 && w->said < SIGN_COUNT ? g_sign[w->said].colour : 0xAF9;
    int k = fx_clamp((13 - w->sent) * 3 / 2, 2, 11);
    if (set_is_wall){
      glow_add(f, cast_at[0] - 1200, cast_at[1], cast_at[2], 18 + (w->sent - 3) * 5, dimmed_colour(col, k), GLOW_RING, 2);
    } else {
      glow_add(f, 38000, -4000, -17000, 22 + (w->sent - 3) * 6, dimmed_colour(col, k), GLOW_RING, 2);
    }
  }

  /* Show active self-effects right on the visible hands. */
  if (pl.burning || pl.ice || pl.feather || pl.heavy || pl.unseen || pl.glow){
    if (rhand[0] > 7000) hand_effects_at(f, rhand, 1);
    if (lhand[0] > 7000) hand_effects_at(f, lhand, 2);
  }

  /* What hangs on the staff: the loaded sign(s) over the crystal (or fingertips if bare). */
  if (held && !two_hand){
    int right[3];
    int up[3];
    right[0] = 0;
    right[1] = -16384;
    right[2] = 0;
    up[0] = 0;
    up[1] = 0;
    up[2] = 16384;
    int young = fx_min(g_beats - w->loaded_at, 16);
    int* anchor = w->bare ? rhand : head;
    for (int k = 0; k < 2; ++k){
      int sign = w->loaded[k];
      if (sign == SIGN_NONE) continue;
      int p[3];
      p[0] = anchor[0] - 1000;
      p[1] = anchor[1] + (w->loaded[1] != SIGN_NONE ? (k ? -2800 : 2800) : 0);
      p[2] = anchor[2] + 5400 + (fx_sin(g_beats * 700 + k * 9000) >> 5);
      sign_draw(f, sign, p, right, up, 2300 + (16 - young) * 180, 5 * 256, g_sign[sign].colour, 2);
      glow_add(f, p[0], p[1], p[2], 22, dimmed_colour(g_sign[sign].colour, 6), GLOW_ROUND, 2);
    }
    /* Soft wash of the loaded sign's light falling directly across the right fingers. */
    glow_add(f, rhand[0] - 900, rhand[1], rhand[2] + 800, 16, dimmed_colour(g_sign[w->loaded[0]].colour, 5), GLOW_ROUND, 2);
  }
}
