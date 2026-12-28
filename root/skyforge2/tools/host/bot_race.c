/* A test pilot for SKYFORGE 2 Races Mode (race.h): flies any closed-loop course
 * using only real stick inputs (turn, climb, push, brake for wing drift, drop for
 * pickups) with skill-dependent reaction delay, cornering, drift discipline, and
 * boost management (careful, middling, careless). */
#include "bot.h"
#include "../../race.h"

static int r_skill;
static unsigned r_seed;
static int seen_gate_x;
static int seen_gate_y;
static int switch_cd;                /* beats before reacting to a newly advanced gate */
static int wob_phase;
static int aim_off_x;                /* per-gate lateral aim offset, 16.16 m */
static int aim_off_y;
static int slip_beats;               /* momentary steering lapse */
static int slip_key;
static int drifting;                 /* 1 while actively holding a wing drift */
static int pickup_wait;              /* human delay before pressing IN_DROP */

/* Pick a small human lateral aim offset when locking onto a new gate. */
static void pick_aim(int yaw){
  static int spread[4] = {4, 12, 17, 26};
  int s = spread[fx_clamp(r_skill, 0, 3)];
  int sx = fx_sin(yaw), sy = -fx_cos(yaw);
  int off = (int)fx_random(&r_seed, (unsigned)(s * 2 + 1)) - s;
  aim_off_x = BYDIR(M(off), sx);
  aim_off_y = BYDIR(M(off), sy);
}

/* How well it flies, and dice of its own: the same seed flies the same race. */
void bot_race_open(int skill, unsigned seed){
  r_skill = fx_clamp(skill, 0, 3);
  r_seed = seed * 6151u + 31u;
  seen_gate_x = seen_gate_y = 0;
  switch_cd = 0;
  wob_phase = (int)fx_random(&r_seed, 65536);
  aim_off_x = aim_off_y = 0;
  slip_beats = 0;
  slip_key = 0;
  drifting = 0;
  pickup_wait = 0;
}

/* Keys held for this beat, and those pressed in `pressed`: towards the next gate, later and less exactly the worse it
 * is. */
int bot_race_beat(int* pressed){
  static int react[4] = {4, 14, 20, 40};
  static int wob_amp[4] = {100, 350, 560, 950};
  static int slip_ch[4] = {480, 170, 105, 45};
  struct Bird* b = &me.bird;
  *pressed = 0;
  if (!g_race_hud.active || g_race_hud.over || g_race_hud.countdown > 0) return 0;

  int info[5];
  if (!race_next_gate(info)) return 0;
  if (info[0] != seen_gate_x || info[1] != seen_gate_y){
    if (switch_cd == 0) switch_cd = react[r_skill] + (int)fx_random(&r_seed, 5);
    if (--switch_cd <= 0){
      seen_gate_x = info[0];
      seen_gate_y = info[1];
      pick_aim(info[4]);
    }
  }

  int tx = info[0] + aim_off_x;
  int ty = info[1] + aim_off_y;
  int dist = fx_hypot((tx - b->x) >> 16, (ty - b->y) >> 16);
  /* If we overshot a gate, arc back slightly behind its entry plane so we re-enter cleanly. */
  if (g_race_hud.wrong_way && dist < 160){
    tx = info[0] - BYDIR(M(95), fx_cos(info[4]));
    ty = info[1] - BYDIR(M(95), fx_sin(info[4]));
  }
  int surf = land_surface(info[0], info[1]);
  int under = info[2] < surf - M(2);
  int tz = under ? info[2] : info[2] + (info[2] - surf <= M(8) ? M(7) : M(10));
  /* Careful pilots hug the deck slightly lower to harvest the ground-effect speed bonus. */
  if (!under && r_skill == BOT_CAREFUL && tz > surf + M(11) && info[2] - surf < M(40)) tz -= M(3);

  /* Look ahead over rising hills or Sand Walls (or seabed when racing underwater). */
  int look_x = b->x + BYDIR(M(54), fx_cos(b->yaw));
  int look_y = b->y + BYDIR(M(54), fx_sin(b->yaw));
  int floor_ahead = (under || b->swims && b->under) ? land_ground(look_x, look_y) : land_surface(look_x, look_y);
  int safe_z = floor_ahead + (r_skill == BOT_CAREFUL ? M(8) : M(13));
  if (tz < safe_z) tz = safe_z;

  /* Steering with skill-appropriate wobble and occasional momentary lapse. */
  wob_phase += 350 + r_skill * 110;
  int wob = (fx_sin(wob_phase) * wob_amp[r_skill]) >> 14;
  int off = fx_turn(b->yaw, fx_atan2(ty - b->y, tx - b->x)) + wob;
  int k = 0;
  int dead = DEGREES(2) + r_skill * DEGREES(2);
  if (off > dead - b->bank / 6) k |= IN_LEFT;
  else if (off < -dead - b->bank / 6) k |= IN_RIGHT;

  int rise = tz - b->z - b->climb * 64;
  if (rise > M(2)) k |= IN_UP;
  else if (rise < -M(2)) k |= IN_DOWN;

  /* Wing drift on sharp bends: enter when angle error is wide, release once lined up to pop turbo! */
  if (r_skill <= BOT_MIDDLING){
    int enter = r_skill == BOT_CAREFUL ? DEGREES(24) : DEGREES(42);
    int leave = r_skill == BOT_CAREFUL ? DEGREES(9) : DEGREES(18);
    if (!drifting && fx_abs(off) > enter && (k & (IN_LEFT | IN_RIGHT))) drifting = 1;
    else if (drifting && (fx_abs(off) < leave || g_race_hud.drift_level >= 3)) drifting = 0;
    if (drifting) k |= IN_BRAKE;
  }

  /* Momentary steering lapse for middling/careless pilots. */
  if (slip_beats > 0){
    --slip_beats;
    k = (k & ~(IN_LEFT | IN_RIGHT | IN_BRAKE)) | slip_key;
  } else if (fx_random(&r_seed, (unsigned)slip_ch[r_skill]) == 0){
    slip_beats = 8 + r_skill * 5 + (int)fx_random(&r_seed, 8);
    slip_key = fx_random(&r_seed, 2) ? IN_LEFT : IN_RIGHT;
  }

  /* Fire pickups with a short human reaction pause. */
  if (g_race_hud.pickup != PICK_NONE){
    if (!pickup_wait) pickup_wait = 18 + r_skill * 24 + (int)fx_random(&r_seed, 20);
    else if (--pickup_wait == 0) *pressed |= IN_DROP;
  } else pickup_wait = 0;

  /* Boost discipline (uses Bird.boost): careful pushes on straights & climbs; middling saves boost; careless rarely. */
  if (!drifting && b->boost > 24){
    if (r_skill == BOT_CAREFUL){
      if (fx_abs(off) < DEGREES(15) && (b->climb > DEGREES(3) || g_race_hud.lap == g_race_hud.laps || b->boost > 140))
        k |= IN_PUSH;
    } else if (r_skill == BOT_MIDDLING){
      if (fx_abs(off) < DEGREES(10) && b->boost > 185) k |= IN_PUSH;
    } else if (r_skill == BOT_CARELESS){
      if (fx_abs(off) < DEGREES(8) && b->boost > 225) k |= IN_PUSH;
    }
  }
  return k;
}
