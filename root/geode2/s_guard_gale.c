/* The Gale, guardian of the white heart (s_guard.h).
 *
 * A ray of glass that never comes down by itself; what burns in it burns on its back. So one has to
 * go up, and the wind of its hall carries whoever steps into it.
 *
 * 1. Four winds blow out of the floor. One rises in one of them, lands on the ray as it passes
 *    below, and strikes the gold at one's feet, until it shines from tip to tip: then it turns
 *    over, and one had better have jumped. Enough of that, and it falls.
 * 2. The winds blow by turns, two and two. It hangs in the middle of the hall and screams, and the
 *    floor lights up from wall to wall: when that bursts one is in the air, or it is one's end.
 * 3. A storm. There is one wind left, a whirl that wanders about; everything that flies is carried
 *    round the hall.
 *
 * Nobody is hurt by a fall in here. From below its glass is as hard as stone. */
#include "s_guard.h"

#define BLOW_SHARD 0
#define BLOW_SWOOP 1
#define BLOW_ROLL 2
#define BLOW_BURST 3
#define BLOW_DART 4
#define BLOW_CRASH 5

#define SECOND 66
#define THIRD 33
#define PART_BACK 0                  /* the heart on its back */
#define PART_BELLY 1                 /* all the rest: glass */
#define BLOCKS(n) ((n) << FIX_SHIFT)

/* ---- where it is ---- */

static int kite_x;
static int kite_y;                    /* the middle of its body, over the floor */
static int kite_z;
static int kite_yaw;
static int kite_vx;                   /* what it has moved by in this tick, for whoever stands on it */
static int kite_vy;
static int kite_vz;
static int kite_turn;
static int bank;                     /* -256 .. 256: it leans to its right or left */
static int bank_to;
static int beat;                     /* 0 .. 4095: where the wings are in their beat */
static int beat_fast;
static int calm;                     /* ticks in which no wind blows, after it has got up again */
#define CALM 330
static int fallen;                   /* it lies on the floor */
#define FALLS_AT 6                   /* so many blows it stands in the air until it falls */
static int shine;                    /* ticks: it is about to turn over */
static int bare;
#define BACK_HIGH 42000              /* its back over its middle: there one stands */
#define FLIES_HIGH 430000            /* 6.6 blocks */
#define TAIL 7
static int tail_x[TAIL];
static int tail_y[TAIL];
static int tail_z[TAIL];

/* ---- the winds ---- */

#define VENTS 4
#define VENT_WIDE 108000
#define LIFT 8200                    /* the speed at which one rises, 16.16 blocks a tick */
#define FLOATS 2900                  /* and at which one sinks in the still air of the hall */
static int vent_on[VENTS];           /* how strong each blows, 0 .. 256 */
static int vent_to[VENTS];
static int whirl_x;                  /* the one of the last phase */
static int whirl_z;
static int whirl_yaw;
static int whirl_on;
/* Whoever has never been in one of the winds does not know what they are for: after a while one
 * leaves its place, comes to them and takes them up. Once is enough. */
#define UNLIFTED 1500                /* ticks */
static int unlifted;                 /* so many already; -1: they have been up */
static int storm;                    /* 0 .. 256 */
static int vents_time;

static int vent_far(void){ return guard.wide * 9 / 16; }
static void vent_at(int i, int* x, int* z){
  int a = i * 1024 + 512;
  *x = guard.x + fx_mul(fx_cos(a), vent_far());
  *z = guard.z + fx_mul(fx_sin(a), vent_far());
}

static int kite_high(void){ return fx_min(FLIES_HIGH + (guard.phase == 3 ? 60000 : 0), guard.top - BLOCKS(8)); }
/* So high they carry one: a good way over its back. */
static int hold_high(void){ return kite_high() + 190000; }

/* ---- what it does ---- */

#define DOES_FLY 0
#define DOES_SHARDS 1
#define DOES_SWOOP 2
#define DOES_SCREAM 3
#define DOES_DART 4
#define DOES_ROLL 5
#define DOES_CRASH 6
#define DOES_LIES 7
#define DOES_RISE 8
#define DOES_CHANGE 9
static int does;
static int step;
static int does_time;
static int last_does;
static int rest;
static int acts;
static int turns;                    /* which way round it flies */
static int target;
static int target_zone;
static int goal_x;
static int goal_z;
static int goal_y;
static int sign_time;
static int hurt_since;               /* what it has lost in the air since it has last lain down */
static int ridden;                   /* ticks somebody has been standing on it */
static int ride_most;                /* it does not stand it for the same time every time */
static int riding;                   /* 1: they do now */
static int shaken;                   /* ticks in which nobody can hold on to it */
static int high_for;                 /* ticks the player has been up in the air without being on it */
static int shown_first;
static int burst_time;               /* ticks since the floor has burst, or 0 */

#define SHARDS 10
struct Shard {
  int time;                          /* 0: a free place */
  int sign;
  int x;
  int z;
};
static struct Shard shards[SHARDS];
#define SHARD_FALLS 13               /* ticks */
#define SHARD_STANDS 44

static void begin(int what){
  if (does != DOES_FLY) last_does = does;
  does = what;
  step = 0;
  does_time = 0;
}
static void next_step(void){
  step += 1;
  does_time = 0;
}
static void pause_for(int ticks){
  begin(DOES_FLY);
  rest = ticks;
  acts += 1;
}

static int least_life(void){ return guard.phase == 1 ? guard.most * SECOND / 100 : guard.phase == 2 ? guard.most * THIRD / 100 : 0; }

int guard_carries(void){ return guard.stage != GS_NONE && guard.heart == HEART_WHITE; }

/* ---- flying ---- */

/* Along its heading, and towards a height. */
static void goes(int speed, int high, int soft){
  kite_x += fx_mul(fx_cos(kite_yaw), speed);
  kite_z += fx_mul(fx_sin(kite_yaw), speed);
  kite_y += (high - kite_y) >> soft;
}

static void heads(int yaw, int most){
  int was = kite_yaw;
  kite_yaw = guard_turn(kite_yaw, yaw, most);
  bank_to = fx_clamp(guard_between(kite_yaw, was) * 7, -170, 170);
}

/* Round the hall over the winds. */
static void circles(int speed, int high){
  int a = guard_way(kite_x, kite_z) + turns * 360;
  /* In the storm it keeps to the whirl, for it needs the wind as much as one does oneself. */
  int far = guard.phase == 3 ? fx_max(guard_out(whirl_x, whirl_z), BLOCKS(4)) : vent_far();
  int x = guard.x + fx_mul(fx_cos(a & ANGLE_MASK), far);
  int z = guard.z + fx_mul(fx_sin(a & ANGLE_MASK), far);
  heads(fx_atan2((z - kite_z) >> 4, (x - kite_x) >> 4), 26 + (speed >> 8));
  goes(speed, high + (fx_sin((g_ticks * 26) & ANGLE_MASK) >> 2), 5);
  beat_fast = 44;
}

static int circle_speed(void){ return guard.phase == 3 ? 6400 : 5000; }

static void gusts(int x, int y, int z, int count){
  for (int i = 0; i < count; ++i){
    int a = guard_random(ANGLE_COUNT);
    int v = 2000 + guard_random(4000);
    spark(x, guard.floor + y, z, fx_mul(fx_cos(a), v), guard_random(1200) - 300, fx_mul(fx_sin(a), v), 0xFFE, 34, 3);
  }
}

/* ---- splinters ---- */

static void shard_new(int x, int z, int sign){
  int at = -1;
  for (int i = 0; i < SHARDS; ++i) if (!shards[i].time) at = i;
  if (at < 0) return;
  guard_inside(&x, &z, guard.wide - 20000);
  shards[at].time = 1;
  shards[at].sign = sign;
  shards[at].x = x;
  shards[at].z = z;
  struct Zone* n = zone_new(ZONE_DISC, BLOW_SHARD, x, z, sign, 5, 6, 6000);
  n->r = 104000;
  n->high = 150000;
  /* Somebody up in the air: it falls past them, and they see it at their own height. */
  if (pl.y > guard.floor + BLOCKS(3)){
    n->plane = pl.y - guard.floor - 9000;
    n->high = guard.top;
  }
}

static void shards_tick(void){
  for (int i = 0; i < SHARDS; ++i){
    struct Shard* s = &shards[i];
    if (!s->time) continue;
    s->time += 1;
    if (s->time == s->sign){
      sound_at(SFX_BREAK_CRYSTAL, s->x, guard.floor, s->z, 230);
      spark_burst(s->x, guard.floor + 9000, s->z, 0xFFE, 10, 5200, 5);
      guard_shake(9);
    }
    if (s->time == s->sign + SHARD_STANDS - 8) sound_at(SFX_BRITTLE_BREAK, s->x, guard.floor, s->z, 120);
    if (s->time > s->sign + SHARD_STANDS) s->time = 0;
  }
}

/* A row of them, from below it over the player and beyond; or a rain. */
static void drops(void){
  circles(circle_speed(), kite_high());
  if (does_time == 1) sound_at(SFX_BRITTLE_SING_2, kite_x, guard.floor + kite_y, kite_z, 235);
  if (does_time == 14){
    int far = guard_far(kite_x, kite_z);
    int a = far > 30000 ? guard_angle(kite_x, kite_z) : kite_yaw;
    int first = fx_max(far - BLOCKS(4), 0);
    int sign = guard_ticks(pl.y > guard.floor + BLOCKS(3) ? 66 : 46);
    for (int i = 0; i < 5; ++i) shard_new(kite_x + fx_mul(fx_cos(a), first + i * 132000), kite_z + fx_mul(fx_sin(a), first + i * 132000), sign + i * 7);
    /* From the second phase on another one across it. */
    if (guard.phase > 1 && pl.y < guard.floor + BLOCKS(3)) for (int i = 0; i < 4; ++i){
      int off = (i < 2 ? i - 2 : i - 1) * 132000;
      shard_new(pl.x - fx_mul(fx_sin(a), off), pl.z + fx_mul(fx_cos(a), off), sign + 34 + fx_abs(off) / 22000);
    }
  }
  if (does_time > (guard.phase > 1 ? 130 : 100)) pause_for(50);
}

/* ---- it dives at one who stands below ---- */

#define SWOOP_LONG 1500000
static void swoops(void){
  if (step == 0){
    /* Outwards, and round. */
    circles(circle_speed(), kite_high() + 40000);
    if (does_time < 30) return;
    target = guard_angle(kite_x, kite_z);
    int out = guard_far(kite_x, kite_z);
    if (out < BLOCKS(5) && does_time < 160) return;
    sign_time = guard_ticks(52);
    /* The lane goes from wall to wall through where one stands. */
    goal_x = pl.x;
    goal_z = pl.z;
    struct Zone* n = zone_new(ZONE_LANE, BLOW_SWOOP, goal_x - fx_mul(fx_cos(target), BLOCKS(9)), goal_z - fx_mul(fx_sin(target), BLOCKS(9)), sign_time, 26, 8, 12000);
    n->yaw = target;
    n->r0 = 0;
    n->r = BLOCKS(18);
    n->half = 92000;
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 255);
    next_step();
    return;
  }
  if (step == 1){
    /* It hangs in the air behind the beginning of the lane and folds its wings. */
    int x = goal_x - fx_mul(fx_cos(target), fx_min(BLOCKS(9), guard.wide));
    int z = goal_z - fx_mul(fx_sin(target), fx_min(BLOCKS(9), guard.wide));
    guard_inside(&x, &z, guard.wide - BLOCKS(2));
    kite_x += (x - kite_x) >> 4;
    kite_z += (z - kite_z) >> 4;
    kite_y += (300000 - kite_y) >> 5;
    heads(target, 90);
    beat_fast = 90;
    if (does_time < sign_time - 4) return;
    sound_at(SFX_WING_DIVE, kite_x, guard.floor + kite_y, kite_z, 255);
    next_step();
    return;
  }
  /* On its side it goes through, one wing down. */
  kite_yaw = target;
  bank_to = 256 * turns;
  int t = does_time;
  int low = t < 8 ? 110000 : t < 26 ? 90000 : kite_high();
  goes(t < 30 ? 34000 : 14000, low, t < 26 ? 2 : 4);
  if (t < 26 && t % 2 == 0) guard_dust(kite_x, kite_z, BLOCK_SNOW, 3);
  int out = guard_out(kite_x, kite_z);
  if (out > guard.wide - BLOCKS(1)) guard_inside(&kite_x, &kite_z, guard.wide - BLOCKS(1));
  if (t < 30) return;
  heads(guard_way(kite_x, kite_z) + 2048, 110);
  if (t < 70) return;
  pause_for(50);
}

/* ---- at one who hangs about in the air ---- */

static void darts(void){
  if (step == 0){
    goal_x = pl.x;
    goal_z = pl.z;
    goal_y = fx_max(pl.y + FIX_ONE - guard.floor, BLOCKS(3));
    target = guard_angle(kite_x, kite_z);
    sign_time = guard_ticks(66);
    struct Zone* n = zone_new(ZONE_LANE, BLOW_DART, kite_x, kite_z, sign_time, 24, 6, 9000);
    n->yaw = target;
    n->r0 = 0;
    n->r = BLOCKS(17);
    n->half = 80000;
    n->low = goal_y - 90000;
    n->high = goal_y + 90000;
    n->plane = goal_y;
    target_zone = zone_index(n);
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 240);
    next_step();
  }
  if (riding && step == 1){
    /* Who has got on to it in the meantime is out of its way. */
    zones[target_zone].shape = 0;
    pause_for(30);
    return;
  }
  if (step == 1){
    heads(target, 80);
    kite_y += (goal_y - 20000 - kite_y) >> 3;
    beat_fast = 100;
    if (does_time < sign_time) return;
    sound_at(SFX_WING_DIVE, kite_x, guard.floor + kite_y, kite_z, 255);
    next_step();
    return;
  }
  goes(30000, goal_y - 20000, 3);
  if (guard_out(kite_x, kite_z) > guard.wide - BLOCKS(1)) guard_inside(&kite_x, &kite_z, guard.wide - BLOCKS(1));
  if (does_time < 26) return;
  pause_for(40);
}

/* ---- the scream, and the floor ---- */

#define SCREAMS 132                  /* ticks: the winds have to be reached, and they need a second to carry one up */
static void screams(void){
  int x = guard.x;
  int z = guard.z;
  kite_x += (x - kite_x) >> 4;
  kite_z += (z - kite_z) >> 4;
  kite_y += (kite_high() - 90000 - kite_y) >> 4;
  heads(guard_angle(kite_x, kite_z), 24);
  beat_fast = 130;
  if (step == 0){
    if (does_time == 1){
      for (int i = 0; i < VENTS; ++i) vent_to[i] = 256;
      sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 255);
      audio_effect(SFX_MOTH_CALL, 200);
    }
    if (does_time < 40) return;
    sign_time = guard_ticks(SCREAMS);
    struct Zone* n = zone_new(ZONE_DISC, BLOW_BURST, guard.x, guard.z, sign_time, 16, 10, 0);
    n->r = guard.wide + BLOCKS(2);
    n->high = 78000;
    n->shown = 0;
    next_step();
    return;
  }
  if (step == 1){
    guard_shake(3 + does_time / 12);
    if (does_time % 22 == 0) sound_at(SFX_BRITTLE_SING_0 + (does_time / 22 & 3), guard.x, guard.floor, guard.z, 170 + does_time / 2);
    if (does_time < sign_time) return;
    burst_time = 1;
    audio_effect(SFX_BREAK_CRYSTAL, 255);
    audio_effect(SFX_BLAST, 230);
    guard_shake(60);
    for (int i = 0; i < 60; ++i){
      int a = guard_random(ANGLE_COUNT);
      int far = guard_random(guard.wide);
      spark(guard.x + fx_mul(fx_cos(a), far), guard.floor + 9000, guard.z + fx_mul(fx_sin(a), far), 0, 3000 + guard_random(6000), 0, 0xFFE, 40, 6);
    }
    next_step();
    return;
  }
  /* It has nothing left for a while, and hangs there. */
  bare = PART_OPEN;
  beat_fast = 40;
  if (does_time > 220 || guard_full()) pause_for(40);
}

/* ---- somebody on its back ---- */

#define RIDE_MOST 170                /* ticks until it has had enough */
#define ROLL_SIGN 42
static void rolls(void){
  circles(circle_speed() * 5 / 4, kite_high());
  if (step == 0){
    shine = 1;
    if (does_time == 1) sound_at(SFX_SPINDLE_EYE, kite_x, guard.floor + kite_y, kite_z, 255);
    bank_to = does_time & 8 ? 60 : -60;
    if (does_time < guard_ticks(ROLL_SIGN)) return;
    shine = 0;
    if (riding){
      guard_hits(BLOW_ROLL, 9, kite_x, kite_z, 9000);
      pl.vy = -4000;
    }
    riding = 0;
    ride_most = RIDE_MOST / 2 + guard_random(RIDE_MOST / 2);
    shaken = 130;
    sound_at(SFX_SWISH_HEAVY, kite_x, guard.floor + kite_y, kite_z, 255);
    next_step();
    return;
  }
  bank_to = does_time < 34 ? (does_time * 16 & 511) - 256 : 0;
  if (does_time > 40) pause_for(30);
}

/* Is the player on its back? They go along with it, and turn with it. */
static void carries(void){
  int dx = pl.x - kite_x;
  int dz = pl.z - kite_z;
  int c = fx_cos(kite_yaw);
  int s = fx_sin(kite_yaw);
  int along = fx_mul(dx, c) + fx_mul(dz, s);
  int aside = fx_mul(dz, c) - fx_mul(dx, s);
  int back = guard.floor + kite_y + BACK_HIGH;
  int over = fx_abs(along) < 150000 && fx_abs(aside) < 170000;
  if (pl.lost || shaken || fallen || !over || pl.vy > 1200 || pl.y > back + 30000 || pl.y < back - 60000){
    riding = 0;
    return;
  }
  if (!riding){
    /* What falls out of the air falls past whoever is carried away under it. */
    for (int i = 0; i < ZONES; ++i) if (zones[i].shape && zones[i].name == BLOW_SHARD && zones[i].plane) zones[i].shape = 0;
    sound_at(SFX_LAND, pl.x, pl.y, pl.z, 220);
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 170);
    guard_shake(12);
  }
  riding = 1;
  ridden += 1;
  int x = pl.x + kite_vx;
  int z = pl.z + kite_vz;
  /* Round its middle, as it turns. */
  if (kite_turn){
    int tc = fx_cos(kite_turn & ANGLE_MASK);
    int ts = fx_sin(kite_turn & ANGLE_MASK);
    dx = x - kite_x;
    dz = z - kite_z;
    x = kite_x + fx_mul(dx, tc) - fx_mul(dz, ts);
    z = kite_z + fx_mul(dz, tc) + fx_mul(dx, ts);
    pl.yaw = (pl.yaw + (kite_turn << 4)) & 65535;
  }
  if (!body_fits(x, back + 600, z, BODY_HALF, BODY_HEIGHT)){
    riding = 0;
    return;
  }
  pl.x = x;
  pl.z = z;
  pl.y = back;
  pl.vy = 0;
  pl.ground = 1;
  pl.air = 0;
}

/* ---- down ---- */

#define CRASH_TIME 44
static void crashes(void){
  if (does_time == 1){
    riding = 0;
    shaken = 60;
    shine = 0;
    zones_clear();
    burst_time = 0;
    goal_x = kite_x + fx_mul(fx_cos(kite_yaw), BLOCKS(3));
    goal_z = kite_z + fx_mul(fx_sin(kite_yaw), BLOCKS(3));
    guard_inside(&goal_x, &goal_z, guard.wide - BLOCKS(4));
    struct Zone* n = zone_new(ZONE_DISC, BLOW_CRASH, goal_x, goal_z, CRASH_TIME, 5, 5, 10000);
    n->r = 184000;
    n->high = 150000;
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 255);
    sound_at(SFX_BRITTLE_BREAK, kite_x, guard.floor + kite_y, kite_z, 255);
    spark_burst(kite_x, guard.floor + kite_y, kite_z, 0x7DF, 40, 9000, 7);
  }
  int left = fx_max(CRASH_TIME + 1 - does_time, 1);
  kite_x += (goal_x - kite_x) / left;
  kite_z += (goal_z - kite_z) / left;
  kite_y += (20000 - kite_y) / left;
  bank_to = left > 8 ? (does_time * 30 & 511) - 256 : 0;
  kite_yaw = (kite_yaw + 60) & ANGLE_MASK;
  if (left > 1) return;
  fallen = 1;
  kite_y = 20000;
  for (int i = 0; i < 10; ++i) guard_dust(kite_x + guard_random(BLOCKS(8)) - BLOCKS(4), kite_z + guard_random(BLOCKS(8)) - BLOCKS(4), BLOCK_SNOW, 5);
  sound_at(SFX_CLOD_SLAM, kite_x, guard.floor, kite_z, 255);
  sound_at(SFX_BREAK_CRYSTAL, kite_x, guard.floor, kite_z, 255);
  guard_shake(54);
  hurt_since = 0;
  begin(DOES_LIES);
}

static void lies(void){
  bare = PART_OPEN;
  bank_to = 0;
  beat_fast = does_time > 60 && does_time % 70 < 22 ? 150 : 0;
  if (does_time % 70 == 62) sound_at(SFX_MOTH_WING, kite_x, guard.floor, kite_z, 200);
  if (does_time < 300 && !guard_full()) return;
  begin(DOES_RISE);
}

/* It beats itself up, and the wind of that sweeps everybody away from it. */
static void rises(void){
  if (does_time == 1){
    sound_at(SFX_WING_CRY, kite_x, guard.floor, kite_z, 235);
    sound_at(SFX_MOTH_WING, kite_x, guard.floor, kite_z, 255);
  }
  fallen = 0;
  beat_fast = 190;
  if (does_time < 34){
    guard_makes_room(kite_x, kite_z, BLOCKS(6));
    if (does_time % 3 == 0) gusts(kite_x, 20000, kite_z, 8);
  }
  if (does_time > 12) kite_y = guard_near(kite_y, kite_high(), 7600);
  if (does_time > 40) heads(guard_way(kite_x, kite_z) + turns * 1200, 30), goes(3000, kite_y, 5);
  if (kite_y < kite_high() - 9000) return;
  calm = CALM;
  pause_for(50);
}

#define CHANGE 150
static void changes(void){
  if (does_time == 1){
    zones_clear();
    fallen = 0;
    shine = 0;
    burst_time = 0;
    for (int i = 0; i < SHARDS; ++i) shards[i].time = 0;
  }
  kite_x += (guard.x - kite_x) >> 4;
  kite_z += (guard.z - kite_z) >> 4;
  kite_y = guard_near(kite_y, kite_high() + 50000, 7000);
  heads(guard_angle(kite_x, kite_z), 40);
  beat_fast = does_time < 40 ? 70 : 170;
  if (does_time == 40){
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 255);
    audio_effect(SFX_MOTH_CALL, 230);
    guard_shake(60);
    hall_light(guard.phase == 1 ? 0xB0D0FF : 0x9080D8);
    hall_air(guard.phase == 1 ? 0x182838 : 0x1C1430, 140);
  }
  if (does_time > 40 && does_time < 100){
    if (does_time % 4 == 0) gusts(kite_x, kite_y, kite_z, 10);
    guard_makes_room(kite_x, kite_z, BLOCKS(6));
  }
  if (does_time < CHANGE) return;
  guard_phase(guard.phase + 1);
  guard_music(MUSIC_SAND_GUARD_SURFACE, (1 << guard.phase) - 1);
  hurt_since = 0;
  acts = 0;
  vents_time = 0;
  if (guard.phase == 3){
    whirl_x = guard.x + BLOCKS(3);
    whirl_z = guard.z;
    whirl_yaw = 0;
    pause_for(60);
  } else begin(DOES_SCREAM);
}

/* ---- the winds in every tick ---- */

/* The player in a wind that comes out of the floor: up they go, to a little over the ray, and there
 * they hang. */
static void lifts(int x, int z, int strong, int wide, int high){
  if (strong < 100 || pl.lost || riding) return;
  if (fx_hypot(pl.x - x, pl.z - z) > wide) return;
  int up = guard.floor + high - pl.y;
  int want = fx_clamp(up / 22, -FLOATS, LIFT);
  if (pl.vy < want) pl.vy = guard_near(pl.vy, want, 1100);
  pl.ground = 0;
  if ((g_ticks & 31) == 0) audio_effect(SFX_MOTH_WING, 50);
}

/* One steers in this wind as one could not in still air: what the keys do to one's speed counts
 * three times. */
#define STEERS_MOST 5800
static int air_vx;
static int air_vz;
static void steers(void){
  if (!pl.ground && !pl.lost && !riding){
    pl.vx = fx_clamp(pl.vx + (pl.vx - air_vx) * 2, -STEERS_MOST, STEERS_MOST);
    pl.vz = fx_clamp(pl.vz + (pl.vz - air_vz) * 2, -STEERS_MOST, STEERS_MOST);
  }
  air_vx = pl.vx;
  air_vz = pl.vz;
}

static void winds(void){
  vents_time += 1;
  /* When it falls it takes the wind with it for a while: until that comes back it has the hall for
   * itself. When it screams the winds are there, whatever has been. */
  if (does == DOES_SCREAM) calm = 0;
  if (calm > 0 && --calm && guard.phase < 3){
    for (int i = 0; i < VENTS; ++i) vent_to[i] = 0;
    vents_time = 0;
  } else if (guard.phase == 2 && does != DOES_SCREAM && does != DOES_CHANGE){
    /* Two and two, and the next ones begin before the others stop. */
    int turn = vents_time / 330 & 1;
    int into = vents_time % 330;
    for (int i = 0; i < VENTS; ++i) vent_to[i] = (i & 1) == turn || into < 40 ? 256 : 0;
  } else if (guard.phase < 3) for (int i = 0; i < VENTS; ++i) vent_to[i] = 256;
  else for (int i = 0; i < VENTS; ++i) vent_to[i] = does == DOES_SCREAM ? 256 : 0;
  int near = 0;
  for (int i = 0; i < VENTS; ++i){
    int x;
    int z;
    vent_on[i] = guard_near(vent_on[i], vent_to[i], 6);
    vent_at(i, &x, &z);
    lifts(x, z, vent_on[i], VENT_WIDE, hold_high());
    near = fx_max(near, vent_on[i] * (255 - fx_min(guard_far(x, z) >> 12, 255)) >> 8);
  }
  if (unlifted >= 0) unlifted = pl.y > guard.floor + BLOCKS(5) ? -1 : unlifted + 1;
  int comes = unlifted > UNLIFTED && guard.phase < 3 && !calm && does != DOES_CHANGE;
  if (comes && !whirl_on){
    int least = BLOCKS(99);
    for (int i = 0; i < VENTS; ++i){
      int x;
      int z;
      vent_at(i, &x, &z);
      if (guard_far(x, z) >= least) continue;
      least = guard_far(x, z);
      whirl_x = x;
      whirl_z = z;
    }
  }
  if (comes) whirl_yaw = fx_atan2((pl.z - whirl_z) >> 4, (pl.x - whirl_x) >> 4);
  whirl_on = guard_near(whirl_on, (guard.phase == 3 && !calm && does != DOES_CHANGE) || comes ? 256 : 0, 4);
  if (whirl_on){
    whirl_yaw += guard_random(61) - 30;
    whirl_x += fx_mul(fx_cos(whirl_yaw & ANGLE_MASK), 2300);
    whirl_z += fx_mul(fx_sin(whirl_yaw & ANGLE_MASK), 2300);
    /* One that comes for somebody reaches them at the wall, too. */
    int most = guard.wide - (comes ? BLOCKS(2) : BLOCKS(3));
    if (guard_out(whirl_x, whirl_z) > most){
      guard_inside(&whirl_x, &whirl_z, most);
      whirl_yaw = guard_way(whirl_x, whirl_z) + 1500 + guard_random(1100);
    }
    lifts(whirl_x, whirl_z, whirl_on, VENT_WIDE * 3 / 2, hold_high());
    near = 220;
  }
  storm = guard_near(storm, guard.phase == 3 ? 256 : 0, 2);
  audio_hum(HUM_WIND, fx_min(near * 3 / 4 + storm / 3, 255));
  if (pl.lost || riding) return;
  /* One sinks slowly in here; and in the storm whoever is in the air is carried round. */
  if (pl.vy < -FLOATS && !pl.ground) pl.vy = -FLOATS;
  int in_whirl = whirl_on > 100 && fx_hypot(pl.x - whirl_x, pl.z - whirl_z) < VENT_WIDE * 3 / 2;
  if (in_whirl && !pl.ground){
    /* It takes one along, and draws one to its middle. */
    pl.x += fx_mul(fx_cos(whirl_yaw & ANGLE_MASK), 2300);
    pl.z += fx_mul(fx_sin(whirl_yaw & ANGLE_MASK), 2300);
    pl.vx += (whirl_x - pl.x) >> 10;
    pl.vz += (whirl_z - pl.z) >> 10;
  }
  if (storm > 100 && !in_whirl && !pl.ground && pl.y > guard.floor + BLOCKS(2)){
    int a = guard_way(pl.x, pl.z) + turns * 1024;
    pl.vx += fx_mul(fx_cos(a & ANGLE_MASK), 200);
    pl.vz += fx_mul(fx_sin(a & ANGLE_MASK), 200);
  }
}

/* What comes next. */
static void choose(void){
  int n = guard_random(100);
  int up = pl.y > guard.floor + BLOCKS(3);
  if (guard.phase >= 2 && acts >= (guard.phase == 2 ? 4 : 6)){
    acts = 0;
    begin(DOES_SCREAM);
    return;
  }
  if (up && !riding && high_for > (guard.phase == 1 ? 420 : 300)){
    high_for = 0;
    begin(DOES_DART);
    return;
  }
  if (up || riding){
    rest = 20;
    if (riding || guard.phase == 1) return;
    begin(DOES_SHARDS);
    return;
  }
  int what = n < 52 ? DOES_SHARDS : DOES_SWOOP;
  if (guard.phase == 1 && shown_first < 2) what = shown_first++ ? DOES_SWOOP : DOES_SHARDS;
  else if (what == last_does && n & 1) what = what == DOES_SHARDS ? DOES_SWOOP : DOES_SHARDS;
  begin(what);
}

/* ---- together ---- */

int gale_hit(int which, int harm, int how){
  if (does == DOES_CHANGE || does == DOES_CRASH || does == DOES_RISE || which == PART_BELLY) return -1;
  if (how == HOW_FIRE) return 0;
  if (!fallen) hurt_since += harm > 11 && bare != PART_OPEN ? 2 : 1;
  return harm;
}

void gale_floor(int dx, int dz, int* type){
  int flat = dx * dx + dz * dz;
  /* The winds come out of white cloud. */
  for (int i = 0; i < VENTS; ++i){
    int x;
    int z;
    vent_at(i, &x, &z);
    int vx = dx * FIX_ONE - (x - guard.x);
    int vz = dz * FIX_ONE - (z - guard.z);
    if (fx_hypot(vx, vz) < VENT_WIDE){
      *type = BLOCK_CLOUD;
      return;
    }
  }
  unsigned h = (unsigned)(dx * 374761393 + dz * 668265263);
  h = (h ^ h >> 13) * 1274126177u;
  int n = (int)(h >> 24);
  *type = (flat > 20 && flat < 32) || n < 40 ? BLOCK_BLUE_ICE : n < 150 ? BLOCK_ICE : BLOCK_SNOW;
}

void gale_wakes(void){
  kite_x = guard.x;
  kite_z = guard.z;
  kite_y = -BLOCKS(3);
  kite_yaw = 0;
  kite_vx = 0;
  kite_vy = 0;
  kite_vz = 0;
  kite_turn = 0;
  bank = 0;
  bank_to = 0;
  beat = 0;
  beat_fast = 0;
  fallen = 0;
  shine = 0;
  riding = 0;
  ridden = 0;
  ride_most = RIDE_MOST;
  shaken = 0;
  high_for = 0;
  storm = 0;
  whirl_on = 0;
  unlifted = 0;
  vents_time = 0;
  hurt_since = 0;
  calm = 0;
  acts = 0;
  shown_first = 0;
  last_does = 0;
  burst_time = 0;
  turns = guard_random(2) ? 1 : -1;
  for (int i = 0; i < VENTS; ++i){
    vent_on[i] = 0;
    vent_to[i] = 0;
  }
  for (int i = 0; i < SHARDS; ++i) shards[i].time = 0;
  for (int i = 0; i < TAIL; ++i){
    tail_x[i] = kite_x;
    tail_y[i] = kite_y;
    tail_z[i] = kite_z;
  }
  does = DOES_FLY;
  rest = 70;
  bare = PART_SHUT;
  guard_flesh(BLOCK_ICE, SFX_HIT_HARD);
  guard_hue = HUE_WHITE;
  guard_bright = 150;
}

/* The winds begin; the ray comes up through the floor as if that were water, and spreads its wings. */
static void comes(void){
  int t = guard.time;
  if (t == 90) for (int i = 0; i < VENTS; ++i) vent_to[i] = 256;
  for (int i = 0; i < VENTS; ++i) vent_on[i] = guard_near(vent_on[i], vent_to[i], 4);
  if (t > 40 && t < 130){
    guard_shake(10);
    if (t % 5 == 0) gusts(guard.x, 9000, guard.z, 6);
  }
  if (t == 60) sound_at(SFX_BRITTLE_SING_1, guard.x, guard.floor, guard.z, 230);
  if (t == 96){
    sound_at(SFX_BREAK_CRYSTAL, guard.x, guard.floor, guard.z, 255);
    for (int i = 0; i < 8; ++i) guard_dust(guard.x + guard_random(BLOCKS(4)) - BLOCKS(2), guard.z + guard_random(BLOCKS(4)) - BLOCKS(2), BLOCK_ICE, 6);
  }
  if (t > 96){
    kite_y = guard_near(kite_y, kite_high() - 60000, 6200);
    beat_fast = 120;
    kite_yaw = guard_turn(kite_yaw, guard_angle(kite_x, kite_z), 40);
  }
  if (t == 176){
    hall_light(0xFFFFFF);
    hall_air(0x283440, 120);
  }
  if (t == 186){
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 255);
    audio_effect(SFX_MOTH_CALL, 210);
    guard_music(MUSIC_SAND_GUARD_SURFACE, 1);
    guard_shake(50);
    gusts(kite_x, kite_y, kite_z, 30);
  }
}

static void follow(int was_x, int was_y, int was_z, int was_yaw){
  kite_vx = kite_x - was_x;
  kite_vy = kite_y - was_y;
  kite_vz = kite_z - was_z;
  kite_turn = guard_between(kite_yaw, was_yaw);
  bank = guard_near(bank, bank_to, 22);
  beat = (beat + beat_fast) & ANGLE_MASK;
  if (beat_fast > 60 && beat < beat_fast) sound_at(SFX_MOTH_WING, kite_x, guard.floor + kite_y, kite_z, 150);
  /* Every piece of the tail is drawn after the one before it. */
  int x = kite_x - fx_mul(fx_cos(kite_yaw), 170000);
  int y = kite_y;
  int z = kite_z - fx_mul(fx_sin(kite_yaw), 170000);
  for (int i = 0; i < TAIL; ++i){
    int dx = tail_x[i] - x;
    int dy = tail_y[i] - y;
    int dz = tail_z[i] - z;
    int far = fx_max(fx_hypot(fx_hypot(dx, dz), dy), 64);
    int part = fx_div(42000, far);
    if (far > 42000){
      tail_x[i] = x + fx_mul(dx, part);
      tail_y[i] = y + fx_mul(dy, part);
      tail_z[i] = z + fx_mul(dz, part);
    }
    if (tail_y[i] < 14000) tail_y[i] = 14000;
    x = tail_x[i];
    y = tail_y[i];
    z = tail_z[i];
  }
}

void gale_tick(void){
  int was_x = kite_x;
  int was_y = kite_y;
  int was_z = kite_z;
  int was_yaw = kite_yaw;
  if (guard.stage == GS_WAKES){
    comes();
    follow(was_x, was_y, was_z, was_yaw);
    return;
  }
  does_time += 1;
  guard.least = least_life();
  bare = PART_BARE;
  if (shaken > 0) shaken -= 1;
  if (burst_time && ++burst_time > 40) burst_time = 0;
  high_for = pl.y > guard.floor + BLOCKS(3) && !riding ? high_for + 1 : 0;
  if (does != DOES_CHANGE && guard.phase < 3 && guard.life <= guard.least) begin(DOES_CHANGE);
  else if (hurt_since >= FALLS_AT && !fallen && does != DOES_CRASH && does != DOES_CHANGE) begin(DOES_CRASH);
  else if (riding && ridden > ride_most && does == DOES_FLY) begin(DOES_ROLL);
  switch (does){
  case DOES_FLY:
    circles(circle_speed(), kite_high());
    if (rest > 0) rest -= 1;
    else choose();
    break;
  case DOES_SHARDS: drops(); break;
  case DOES_SWOOP: swoops(); break;
  case DOES_SCREAM: screams(); break;
  case DOES_DART: darts(); break;
  case DOES_ROLL: rolls(); break;
  case DOES_CRASH: crashes(); break;
  case DOES_LIES: lies(); break;
  case DOES_RISE: rises(); break;
  case DOES_CHANGE: changes(); break;
  }
  if (!riding) ridden = fx_max(ridden - 2, 0);
  follow(was_x, was_y, was_z, was_yaw);
  steers();
  winds();
  carries();
  shards_tick();
  guard_part(PART_BACK, 76000, 90000);
  guard_part(PART_BELLY, 120000, 60000);
  part_at(PART_BACK, kite_x, guard.floor + kite_y + 20000, kite_z, bare);
  part_at(PART_BELLY, kite_x, guard.floor + kite_y - 50000, kite_z, fallen || pl.y > guard.floor + kite_y ? PART_GONE : PART_SHUT);
}

/* It rises once more, the storm lies down, and it becomes clear as air from the tips of its wings
 * on; what is left is snow. */
void gale_falls(void){
  int t = guard.time;
  int was_x = kite_x;
  int was_y = kite_y;
  int was_z = kite_z;
  int was_yaw = kite_yaw;
  guard.from_x = kite_x;
  guard.from_z = kite_z;
  if (t == 1){
    riding = 0;
    fallen = 0;
    shine = 0;
    burst_time = 0;
    does = DOES_FLY;
    for (int i = 0; i < SHARDS; ++i) shards[i].time = 0;
    hall_light(0xFFF4D8);
    hall_air(0x605848, 150);
    sound_at(SFX_WING_CRY, kite_x, guard.floor + kite_y, kite_z, 220);
  }
  kite_x += (guard.x - kite_x) >> 6;
  kite_z += (guard.z - kite_z) >> 6;
  kite_y = guard_near(kite_y, t < 300 ? 330000 : 200000, 2600);
  kite_yaw = (kite_yaw + 8) & ANGLE_MASK;
  bank_to = 0;
  beat_fast = fx_max(60 - t / 6, 8);
  storm = guard_near(storm, 0, 4);
  whirl_on = guard_near(whirl_on, 0, 3);
  for (int i = 0; i < VENTS; ++i) vent_on[i] = guard_near(vent_on[i], 0, 2);
  audio_hum(HUM_WIND, fx_max(120 - t / 2, 0));
  if (pl.vy < -FLOATS && !pl.ground) pl.vy = -FLOATS;
  guard_makes_room(kite_x, kite_z, BLOCKS(4));
  follow(was_x, was_y, was_z, was_yaw);
  if (t > 90 && t < 330 && t % 2 == 0){
    /* Snow that shines falls from its wings. */
    int out = guard_random(BLOCKS(10)) - BLOCKS(5);
    spark(kite_x - fx_mul(fx_sin(kite_yaw), out), guard.floor + kite_y, kite_z + fx_mul(fx_cos(kite_yaw), out), guard_random(600) - 300, -1500, guard_random(600) - 300, guard_random(3) ? 0xFFF : 0x9EF, 130, 5);
  }
  if (t == 200 || t == 260 || t == 320) sound_at(SFX_BRITTLE_SING_0 + (t / 60 & 3), kite_x, guard.floor + kite_y, kite_z, 200);
  if (t == 330){
    spark_burst(kite_x, guard.floor + kite_y, kite_z, 0xFFF, 80, 9000, 8);
    sound_at(SFX_PANES_FALL, kite_x, guard.floor + kite_y, kite_z, 255);
  }
}

void gale_shift(int dx, int dz){
  kite_x -= dx;
  kite_z -= dz;
  goal_x -= dx;
  goal_z -= dz;
  whirl_x -= dx;
  whirl_z -= dz;
  for (int i = 0; i < TAIL; ++i){
    tail_x[i] -= dx;
    tail_z[i] -= dz;
  }
  for (int i = 0; i < SHARDS; ++i){
    shards[i].x -= dx;
    shards[i].z -= dz;
  }
}

/* ---- the picture ---- */

/* A wind one can see: bits of light that go up in a screw. */
static void wind_draw(struct Frame* f, int x, int z, int strong, int wide, int count, int high){
  if (strong < 20) return;
  for (int i = 0; i < count && f->spots < SPOTS_MAX - 60; ++i){
    int t = (g_ticks * 9 + i * 1024 / count * 7) & 1023;
    int y = fx_mul(t << 6, high);
    int a = (i * 1500 + t * 9) & ANGLE_MASK;
    int r = wide * (200 + (t >> 3)) >> 9;
    mob_spot(f, x + fx_mul(fx_cos(a), r), guard.floor + y, z + fx_mul(fx_sin(a), r), 5 + (i & 3), i % 5 ? 0xFFE : 0xFC9, fx_clamp(strong >> 5, 1, 1024 - t < 160 ? 2 : 5));
  }
}

static int wing_pose(int side){
  if (fallen) return 6;
  if (bank * side > 200) return 4;
  if (bank * side < -200) return 5;
  int lift = fx_sin(beat) * 24 / FIX_ONE + bank * side / 6;
  return lift > 18 ? 0 : lift > 3 ? 1 : lift > -12 ? 2 : 3;
}

void gale_draw(struct Frame* f){
  int gone = guard.stage == GS_FALLS && guard.time >= 330;
  if (kite_y > -BLOCKS(2) && !gone){
    int white = part_flash(PART_BACK) > 2 ? 2 : shine && (g_ticks & 4) ? 2 : 0;
    int x = kite_x;
    int z = kite_z;
    if (shine){
      x += (g_ticks & 2) ? 3000 : -3000;
      z += (g_ticks & 1) ? 2000 : -2000;
    }
    int hot = bare == PART_OPEN || (g_ticks / 10 & 1);
    int pose = guard.stage == GS_FALLS && guard.time > 200 ? POSE_GALE_BODY_DARK : fallen ? POSE_GALE_BODY_LIES + hot : POSE_GALE_BODY_FLIES + (bare == PART_OPEN);
    int y = guard.floor + kite_y;
    int c = fx_cos(kite_yaw);
    int s = fx_sin(kite_yaw);
    guard_model(f, MODEL_GALE_BODY, pose, x, y - 62000, z, kite_yaw, white);
    /* The figure's left is where its x grows: to the right of the heading as angles go. */
    guard_model(f, MODEL_GALE_LEFT, POSE_GALE_LEFT_BEATS + wing_pose(1), x + fx_mul(s, 46000), y - 176000, z - fx_mul(c, 46000), kite_yaw, white);
    guard_model(f, MODEL_GALE_RIGHT, POSE_GALE_RIGHT_BEATS + wing_pose(-1), x - fx_mul(s, 46000), y - 176000, z + fx_mul(c, 46000), kite_yaw, white);
    for (int i = 0; i < TAIL; ++i){
      int bx = i ? tail_x[i - 1] : kite_x;
      int bz = i ? tail_z[i - 1] : kite_z;
      int yaw = fx_atan2((bz - tail_z[i]) >> 3, (bx - tail_x[i]) >> 3);
      guard_model(f, MODEL_GALE_TAIL, i == TAIL - 1 ? 2 : i > 3, tail_x[i], guard.floor + tail_y[i] - 40000, tail_z[i], yaw, white);
    }
    if (shine) for (int i = 0; i < 14; ++i){
      int out = (i - 7) * 48000;
      mob_spot(f, x - fx_mul(s, out), y + 30000, z + fx_mul(c, out), 16, 0x4AF, 6);
    }
    else if (pose != POSE_GALE_BODY_DARK) {
      /* The gold on its back spreads with every blow until it falls. */
      int hurt = fallen ? 0 : fx_min(hurt_since, FALLS_AT);
      mob_spot(f, x + c / 8, y + 40000, z + s / 8, 28 + hurt * 9, 0x5DF, bare == PART_OPEN ? 6 : 4);
      for (int i = 0; i < hurt * 2; ++i){
        int out = (i & 1 ? 1 : -1) * (i / 2 + 1) * 44000;
        mob_spot(f, x - fx_mul(s, out), y + 30000, z + fx_mul(c, out), 13, 0x5DF, 6);
      }
    }
  }
  int count = guard.stage == GS_FALLS ? 8 : 20;
  for (int i = 0; i < VENTS; ++i){
    int x;
    int z;
    vent_at(i, &x, &z);
    wind_draw(f, x, z, vent_on[i], VENT_WIDE, count, hold_high() + 60000);
  }
  if (whirl_on) wind_draw(f, whirl_x, whirl_z, whirl_on, VENT_WIDE * 2, 64, hold_high() + 100000);
  if (storm > 40) for (int i = 0; i < 40; ++i){
    /* The storm: streaks that run round the hall. */
    int a = (i * 733 + turns * g_ticks * (20 + (i & 7) * 3)) & ANGLE_MASK;
    int r = guard.wide * (40 + i % 7 * 9) / 100;
    int y = BLOCKS(1) + (i * 37 % 100) * (guard.top - BLOCKS(6)) / 100;
    mob_spot(f, guard.x + fx_mul(fx_cos(a), r), guard.floor + y, guard.z + fx_mul(fx_sin(a), r), 5, 0xFCB, 4);
  }
  for (int i = 0; i < SHARDS; ++i){
    struct Shard* s = &shards[i];
    int t = s->time - s->sign;
    if (!s->time || t < -SHARD_FALLS) continue;
    int y = t < 0 ? -t * (guard.top - BLOCKS(4)) / SHARD_FALLS : 0;
    guard_model(f, MODEL_GALE_SHARD, t < 0 ? 0 : t < SHARD_STANDS - 8 ? 1 : 2, s->x, guard.floor + y, s->z, i * 700, 0);
  }
  if (does == DOES_SCREAM && step == 1 && guard.stage == GS_FIGHTS){
    /* The whole floor says when. */
    int stage = does_time > sign_time - 8 ? 3 : does_time * 3 / fx_max(sign_time - 8, 1);
    sign_draw(f, MODEL_SIGN_FIELD, POSE_SIGN_FIELD_SIX + stage, guard.x, guard.z, does_time * 6);
    for (int i = 0; i < 6; ++i){
      int a = i * ANGLE_COUNT / 6 + 200;
      int far = guard.wide - BLOCKS(3) - FIX_HALF;
      sign_draw(f, MODEL_SIGN_FIELD, POSE_SIGN_FIELD_FOUR + stage, guard.x + fx_mul(fx_cos(a & ANGLE_MASK), far), guard.z + fx_mul(fx_sin(a & ANGLE_MASK), far), -does_time * 9);
    }
  }
  if (burst_time) for (int i = 0; i < 26; ++i){
    /* Splinters stand all over it for a moment. */
    int a = i * 1597 & ANGLE_MASK;
    int far = fx_mul(guard.wide, (int)fx_isqrt((unsigned)(i * 2500 + 900)) << 8);
    int sink = burst_time > 28 ? (burst_time - 28) * 9000 : 0;
    guard_model(f, MODEL_GALE_SHARD, 2, guard.x + fx_mul(fx_cos(a), far), guard.floor - sink, guard.z + fx_mul(fx_sin(a), far), i * 900, 0);
  }
}

/* ---- for tests ---- */

void gale_advice(struct Advice* a){
  a->near = 60000;
  if (does == DOES_LIES) return;
  if (riding){
    a->go = 1;
    a->x = kite_x;
    a->z = kite_z;
    if (shine){
      /* Off it, to the side of the middle of the hall. */
      a->go = 2;
      a->x = guard.x;
      a->z = guard.z;
    }
    return;
  }
  if (does == DOES_CRASH || does == DOES_RISE) return;
  if (pl.y > guard.floor + kite_y + BACK_HIGH + 20000 && !shaken && !(does == DOES_SCREAM && step < 2)){
    /* Down on to it, a little ahead of where it is. */
    int left = fx_clamp((pl.y - guard.floor - kite_y - BACK_HIGH) / FLOATS, 0, 90);
    a->go = 1;
    a->x = kite_x + kite_vx * left;
    a->z = kite_z + kite_vz * left;
    int far = guard_far(a->x, a->z);
    /* As long as it is far away one stays in the wind. */
    if (far < 5200 * left + 90000) return;
  }
  int best = BLOCKS(60);
  for (int i = 0; i <= VENTS; ++i){
    int x = whirl_x;
    int z = whirl_z;
    if (i < VENTS) vent_at(i, &x, &z);
    if ((i < VENTS ? vent_on[i] : whirl_on) < 150) continue;
    int far = guard_far(x, z);
    if (far >= best) continue;
    best = far;
    a->go = 1;
    a->x = x;
    a->z = z;
  }
}
