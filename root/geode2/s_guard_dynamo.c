/* The Dynamo, guardian of the yellow heart (s_guard.h).
 *
 * A wheel of old brass that feeds four pylons, and is fed by them. It cannot be hurt as long as it
 * turns; so one has to stop it, and it is its own current that does it.
 *
 * 1. Three pylons shine and one is dark. It throws its lightning at whoever it sees: if that
 *    strikes the dark one, because one has stood before it, everything goes the wrong way, and the
 *    wheel falls over. Into one that shines it only feeds itself.
 * 2. The current goes round from pylon to pylon. A pylon that is dark just now can be broken with a
 *    blow or two, one that shines strikes back. When three are broken the current has nowhere to go.
 * 3. It has torn itself loose. It rolls, and bounces from the walls; it draws one to itself before
 *    it bursts with light. The stumps of the pylons still stand, and it does not get past them:
 *    whoever has one at their back sees it fall.
 *
 * What stands in the way of lightning holds it up, also two blocks that somebody has put there. */
#include "s_guard.h"

#define BLOW_WIRE 0
#define BLOW_BOLT 1
#define BLOW_ROLL 2
#define BLOW_FIELD 3
#define BLOW_SHOCK 4
#define BLOW_NOVA 5
#define BLOW_RING 6

#define SECOND 66
#define THIRD 34
#define PART_HUB 0
#define PART_COIL 1                  /* .. 4 */
#define BLOCKS(n) ((n) << FIX_SHIFT)

/* ---- the wheel ---- */

static int hub_x;
static int hub_z;
static int hub_y;                    /* its foot, over the floor */
static int hub_yaw;                  /* the way it rolls */
static int turned;                   /* how far it has rolled, 16.16 blocks */
static int spin;                     /* it turns on the spot: blocks a tick */
static int charged;
static int down;                     /* it lies on its side */
static int bare;
static int verse;                    /* so many other blows come before it does again what one can stop it by */
#define CIRCLE 210000                /* round the middle it rolls so far out */

/* ---- the pylons ---- */

#define PYLONS 4
#define COIL_DARK 0
#define COIL_LIT 1
#define COIL_BROKEN 2
static int coil[PYLONS];
static int coil_life[PYLONS];
static int coil_flash[PYLONS];
static int odd;                      /* the dark one of the first phase */
static int pulse;                    /* the one the current is at in the second */
static int pulse_time;

static void pylon_at(int i, int* dx, int* dz){
  int off = (((guard.wide * 9 / 16) >> 8) * 181 >> 16);
  *dx = i == 0 || i == 3 ? off : -off;
  *dz = i < 2 ? off : -off;
}
static void pylon_place(int i, int* x, int* z){
  int dx;
  int dz;
  pylon_at(i, &dx, &dz);
  *x = guard.x + BLOCKS(dx);
  *z = guard.z + BLOCKS(dz);
}

/* The first pylon that a thing so wide would run into on its way, or -1; *far becomes how far that
 * is, or the way to the wall. */
static int run_into(int x, int z, int yaw, int wide, int* far){
  int c = fx_cos(yaw & ANGLE_MASK);
  int s = fx_sin(yaw & ANGLE_MASK);
  for (int d = BLOCKS(1); d < BLOCKS(40); d += 22000){
    int px = x + fx_mul(c, d);
    int pz = z + fx_mul(s, d);
    for (int i = 0; i < PYLONS; ++i){
      int cx;
      int cz;
      pylon_place(i, &cx, &cz);
      if (fx_hypot(px - cx, pz - cz) < wide){
        *far = d;
        return i;
      }
    }
    if (guard_out(px, pz) > guard.wide - BLOCKS(1)){
      *far = d;
      return -1;
    }
  }
  *far = BLOCKS(40);
  return -1;
}

/* ---- lightning one sees ---- */

struct Arc {
  int time;                          /* ticks left, 0: a free place */
  int x;
  int z;
  int y;                             /* over the floor */
  int to_x;
  int to_z;
  int to_y;
};
#define ARCS 10
static struct Arc arcs[ARCS];
static void arc_new(int x, int y, int z, int to_x, int to_y, int to_z, int ticks){
  int at = 0;
  for (int i = 0; i < ARCS; ++i) if (arcs[i].time < arcs[at].time) at = i;
  arcs[at].time = ticks;
  arcs[at].x = x;
  arcs[at].y = y;
  arcs[at].z = z;
  arcs[at].to_x = to_x;
  arcs[at].to_y = to_y;
  arcs[at].to_z = to_z;
}
#define COIL_HIGH 230000             /* the ball of a pylon over the floor */
#define HUB_HIGH 188000

/* ---- what it does ---- */

#define DOES_ROLL_ON 0
#define DOES_WIRES 1
#define DOES_BOLT 2
#define DOES_RUSH 3
#define DOES_FIELD 4
#define DOES_NOVA 5
#define DOES_STOPS 6
#define DOES_LIES 7
#define DOES_RISES 8
#define DOES_CHANGE 9
static int does;
static int step;
static int does_time;
static int last_does;
static int rest;
static int lies_for;
static int shown_first;
static int sign_time;
static int aim;                      /* where the lightning is going */
static int aim_far;
static int aim_zone;
static int bolts;
static int turns;
static int field_first;              /* which two quarters of the floor are lit */
static int ring_x;                   /* the wave of a pylon that has been fed */
static int ring_z;
static int ring_time;
static int hop;                      /* it topples: how high it is thrown */

#define LEGS 3
struct Leg {
  int x;
  int z;
  int yaw;
  int far;
  int into;                          /* the pylon at its end, or -1 */
};
static struct Leg legs[LEGS];
static int leg_count;
static int leg_now;
static int leg_done;
#define RUSH_FAST 25000

static void begin(int what){
  if (does != DOES_ROLL_ON) last_does = does;
  does = what;
  step = 0;
  does_time = 0;
}
static void next_step(void){
  step += 1;
  does_time = 0;
}
static void pause_for(int ticks){
  begin(DOES_ROLL_ON);
  rest = ticks;
  charged = 0;
}

static int least_life(void){ return guard.phase == 1 ? guard.most * SECOND / 100 : guard.phase == 2 ? guard.most * THIRD / 100 : 0; }

static void sparks_at(int x, int y, int z, int count){
  spark_burst(x, guard.floor + y, z, 0xFEA, count, 7000, 8);
  spark_burst(x, guard.floor + y, z, 0xFFF, count / 2, 9000, 8);
}

/* Which of them shine in the first phase. */
static void choose_odd(void){
  int was = odd;
  odd = guard_random(PYLONS);
  if (odd == was) odd = (odd + 1) % PYLONS;
  for (int i = 0; i < PYLONS; ++i) coil[i] = i == odd ? COIL_DARK : COIL_LIT;
}

/* Everything stops: it falls over. */
static void stops(int ticks){
  lies_for = ticks;
  zones_clear();
  begin(DOES_STOPS);
}

/* It rolls round the middle of the hall, between the pylons. */
static void rolls_round(int speed){
  int a = guard_way(hub_x, hub_z) + turns * 500;
  int x = guard.x + fx_mul(fx_cos(a & ANGLE_MASK), CIRCLE);
  int z = guard.z + fx_mul(fx_sin(a & ANGLE_MASK), CIRCLE);
  hub_yaw = guard_turn(hub_yaw, fx_atan2((z - hub_z) >> 4, (x - hub_x) >> 4), 40);
  hub_x += fx_mul(fx_cos(hub_yaw), speed);
  hub_z += fx_mul(fx_sin(hub_yaw), speed);
  turned += speed;
  spin = 0;
  if (g_ticks % 26 == 0) sound_at(SFX_WHEEL_TURN, hub_x, guard.floor, hub_z, 170);
}

/* ---- the wires between the pylons ---- */

static void wire(int from, int to, int sign){
  int x;
  int z;
  int tx;
  int tz;
  pylon_place(from, &x, &z);
  pylon_place(to, &tx, &tz);
  struct Zone* n = zone_new(ZONE_LANE, BLOW_WIRE, x, z, sign, 16, 6, 6000);
  n->yaw = fx_atan2((tz - z) >> 4, (tx - x) >> 4) & ANGLE_MASK;
  n->r0 = 0;
  n->r = fx_hypot(tx - x, tz - z);
  n->half = 46000;
}

static void wire_jumps(int from, int to){
  int x;
  int z;
  int tx;
  int tz;
  pylon_place(from, &x, &z);
  pylon_place(to, &tx, &tz);
  arc_new(x, 90000, z, tx, 90000, tz, 16);
  arc_new(x, COIL_HIGH, z, tx, COIL_HIGH, tz, 16);
  sound_at(SFX_SPARK, x, guard.floor, z, 220);
}

/* Round the square, then across it. */
static void wires(void){
  rolls_round(3400);
  charged = 1;
  int sign = guard_ticks(56);
  int second = 62;
  if (does_time == 1){
    for (int i = 0; i < PYLONS; ++i) wire(i, (i + 1) % PYLONS, sign);
    audio_effect(SFX_DYNAMO_CHARGE, 210);
  }
  if (does_time == sign) for (int i = 0; i < PYLONS; ++i) wire_jumps(i, (i + 1) % PYLONS);
  if (does_time == second){
    wire(0, 2, sign);
    wire(1, 3, sign);
  }
  if (does_time == second + sign){
    wire_jumps(0, 2);
    wire_jumps(1, 3);
    guard_shake(14);
  }
  if (does_time > second + sign + 20) pause_for(40);
}

/* ---- its lightning ---- */

static void bolt(void){
  int c;
  int s;
  spin = 9000;
  if (step == 0){
    /* A thread of light holds on to one. */
    charged = 1;
    aim = guard_turn(aim, guard_angle(hub_x, hub_z), does_time < 3 ? 2048 : 34);
    aim_far = hall_reach(hub_x, hub_z, aim, 150000, guard.wide * 2);
    if (does_time == 1){
      sound_at(SFX_WIRE_PULSE, hub_x, guard.floor, hub_z, 255);
      sound_at(SFX_DYNAMO_CHARGE, hub_x, guard.floor, hub_z, 230);
    }
    if (does_time < (bolts ? 26 : guard_ticks(64))) return;
    sign_time = guard_ticks(42);
    struct Zone* n = zone_new(ZONE_LANE, BLOW_BOLT, hub_x, hub_z, sign_time, 12, 6, 11000);
    n->yaw = aim;
    n->r0 = 120000;
    n->r = aim_far;
    n->half = 46000;
    aim_zone = zone_index(n);
    next_step();
    return;
  }
  c = fx_cos(aim);
  s = fx_sin(aim);
  if (step == 1){
    aim_far = hall_reach(hub_x, hub_z, aim, 150000, guard.wide * 2);
    if (zones[aim_zone].shape == ZONE_LANE) zones[aim_zone].r = aim_far;
    if (does_time < sign_time) return;
    int x = hub_x + fx_mul(c, aim_far);
    int z = hub_z + fx_mul(s, aim_far);
    int pylon = -1;
    for (int i = 0; i < PYLONS; ++i){
      int px;
      int pz;
      pylon_place(i, &px, &pz);
      if (fx_hypot(px - x, pz - z) < 76000) pylon = i;
    }
    arc_new(hub_x, HUB_HIGH, hub_z, x, 90000, z, 14);
    arc_new(hub_x, HUB_HIGH, hub_z, x, pylon >= 0 ? COIL_HIGH : 90000, z, 14);
    sound_at(SFX_SPARK, x, guard.floor, z, 255);
    sound_at(SFX_BLAST, x, guard.floor, z, 190);
    guard_shake(26);
    sparks_at(x, 90000, z, 24);
    bolts += 1;
    if (pylon >= 0 && coil[pylon] == COIL_DARK && guard.phase == 1){
      /* That was the wrong one. */
      for (int i = 0; i < PYLONS; ++i){
        int px;
        int pz;
        pylon_place(i, &px, &pz);
        arc_new(px, COIL_HIGH, pz, hub_x, HUB_HIGH, hub_z, 34);
        sparks_at(px, COIL_HIGH, pz, 14);
      }
      audio_effect(SFX_COUNTER, 240);
      stops(300);
      return;
    }
    if (pylon >= 0 && coil[pylon] == COIL_LIT){
      /* It drinks that, and a wave of it runs out over the floor. */
      int px;
      int pz;
      pylon_place(pylon, &px, &pz);
      guard.life = fx_min(guard.life + 20, guard.phase == 1 ? guard.most : guard.most * SECOND / 100);
      arc_new(px, COIL_HIGH, pz, hub_x, HUB_HIGH, hub_z, 20);
      struct Zone* n = zone_new(ZONE_RING, BLOW_RING, px, pz, 18, 110, 5, 5000);
      n->r0 = 40000;
      n->speed = 8600;
      n->r = BLOCKS(20);
      n->half = 26000;
      n->high = 30000;
      n->shown = 0;
      ring_x = px;
      ring_z = pz;
      ring_time = 1;
    }
    next_step();
    return;
  }
  if (does_time < 14) return;
  if (guard.phase == 3 && bolts < 3){
    step = 0;
    does_time = 2;
    return;
  }
  if (guard.phase == 1 && bolts % 3 == 0) choose_odd();
  pause_for(46);
}

/* ---- rolling at one ---- */

static void plan(int count){
  int x = hub_x;
  int z = hub_z;
  int yaw = guard_angle(x, z);
  int time = guard_ticks(50);
  leg_count = 0;
  for (int i = 0; i < count; ++i){
    struct Leg* l = &legs[i];
    l->x = x;
    l->z = z;
    l->yaw = yaw & ANGLE_MASK;
    l->into = run_into(x, z, yaw, 84000, &l->far);
    struct Zone* n = zone_new(ZONE_LANE, BLOW_ROLL, x, z, time, l->far / RUSH_FAST + 4, 7, 12000);
    n->yaw = l->yaw;
    n->r0 = i ? 0 : 60000;
    n->r = l->far;
    n->half = 72000;
    time += l->far / RUSH_FAST;
    leg_count += 1;
    if (l->into >= 0) break;
    x += fx_mul(fx_cos(l->yaw), l->far);
    z += fx_mul(fx_sin(l->yaw), l->far);
    /* Off the wall as a ball would. */
    yaw = 2 * (guard_way(x, z) + 2048) - l->yaw + 2048;
  }
  leg_now = 0;
  leg_done = 0;
}

static void rushes(void){
  if (step == 0){
    spin = 14000 + does_time * 300;
    charged = 1;
    hub_yaw = guard_turn(hub_yaw, guard_angle(hub_x, hub_z), 70);
    if (does_time == 1) sound_at(SFX_THORN_SNORT, hub_x, guard.floor, hub_z, 240);
    if (does_time < 26) return;
    plan(guard.phase == 3 ? LEGS : guard.phase == 2 ? 2 : 1);
    sign_time = guard_ticks(50);
    next_step();
    return;
  }
  if (step == 1){
    spin = 24000;
    hub_yaw = guard_turn(hub_yaw, legs[0].yaw, 90);
    if (does_time % 5 == 0){
      guard_dust(hub_x - fx_cos(hub_yaw), hub_z - fx_sin(hub_yaw), BLOCK_IRON, 4);
      sparks_at(hub_x - fx_cos(hub_yaw), 9000, hub_z - fx_sin(hub_yaw), 3);
    }
    if (does_time % 14 == 0) sound_at(SFX_DRILL, hub_x, guard.floor, hub_z, 235);
    if (does_time < sign_time) return;
    spin = 0;
    next_step();
    return;
  }
  if (step == 2){
    struct Leg* l = &legs[leg_now];
    hub_yaw = l->yaw;
    leg_done = fx_min(leg_done + RUSH_FAST, l->far);
    turned += RUSH_FAST;
    hub_x = l->x + fx_mul(fx_cos(l->yaw), leg_done);
    hub_z = l->z + fx_mul(fx_sin(l->yaw), leg_done);
    guard_shake(12);
    if (does_time % 3 == 0) sparks_at(hub_x, 9000, hub_z, 3);
    if (does_time % 10 == 0) sound_at(SFX_WHEEL_TURN, hub_x, guard.floor, hub_z, 255);
    if (leg_done < l->far) return;
    sound_at(SFX_THORN_CRASH, hub_x, guard.floor, hub_z, 255);
    guard_shake(36);
    if (l->into >= 0){
      /* It does not get past a pylon. */
      sparks_at(hub_x, HUB_HIGH, hub_z, 34);
      sound_at(SFX_CLOD_SLAM, hub_x, guard.floor, hub_z, 255);
      stops(guard.phase == 3 ? 290 : 240);
      return;
    }
    leg_now += 1;
    leg_done = 0;
    if (leg_now < leg_count) return;
    next_step();
    return;
  }
  /* It has to find its balance again. */
  charged = 0;
  bare = PART_BARE;
  spin = -4000;
  hub_yaw = (hub_yaw + (does_time & 16 ? 14 : -14)) & ANGLE_MASK;
  if (does_time > 70) pause_for(30);
}

/* ---- the second phase: the current goes round ---- */

#define PULSE 96                     /* ticks from one pylon to the next */
static int broken_count(void){
  int n = 0;
  for (int i = 0; i < PYLONS; ++i) n += coil[i] == COIL_BROKEN;
  return n;
}

static void current_goes(void){
  if (guard.phase != 2 || does == DOES_STOPS || does == DOES_LIES || does == DOES_RISES || does == DOES_CHANGE) return;
  if (broken_count() >= 3){
    for (int i = 0; i < PYLONS; ++i){
      int x;
      int z;
      pylon_place(i, &x, &z);
      arc_new(x, COIL_HIGH, z, hub_x, HUB_HIGH, hub_z, 34);
      sparks_at(x, COIL_HIGH, z, 16);
      coil[i] = COIL_BROKEN;
    }
    audio_effect(SFX_COUNTER, 240);
    stops(340);
    return;
  }
  int next = pulse;
  for (int k = 0; k < PYLONS; ++k){
    next = (next + 1) % PYLONS;
    if (coil[next] != COIL_BROKEN) break;
  }
  pulse_time += 1;
  if (pulse_time == PULSE - guard_ticks(56) && next != pulse) wire(pulse, next, guard_ticks(56));
  if (pulse_time < PULSE) return;
  pulse_time = 0;
  if (next != pulse) wire_jumps(pulse, next);
  if (coil[pulse] == COIL_LIT) coil[pulse] = COIL_DARK;
  pulse = next;
  coil[pulse] = COIL_LIT;
}

/* Two quarters of the floor, then the other two. */
static void field(void){
  spin = 16000;
  charged = 1;
  int sign = guard_ticks(66);
  for (int k = 0; k < 2; ++k){
    if (does_time == 1 + k * 52){
      field_first = k ? field_first ^ 1 : guard_random(2);
      for (int i = 0; i < 2; ++i){
        struct Zone* n = zone_new(ZONE_PIE, BLOW_FIELD, guard.x, guard.z, sign, 14, 7, 0);
        n->yaw = field_first * 1024 + i * 2048;
        n->half = 512;
        n->r0 = 90000;
        n->r = guard.wide + BLOCKS(2);
        n->high = 100000;
        n->shown = 0;
      }
      audio_effect(SFX_WIRE_PULSE, 230);
    }
    if (does_time == 1 + k * 52 + sign){
      audio_effect(SFX_SPARK, 255);
      guard_shake(24);
      int first = field_first;
      if (!k) first = field_first ^ 1;
      for (int i = 0; i < 6; ++i){
        int a = first * 1024 + (i & 1) * 2048 + (i / 2 - 1) * 330;
        arc_new(hub_x, 60000, hub_z, guard.x + fx_mul(fx_cos(a & ANGLE_MASK), guard.wide), 30000, guard.z + fx_mul(fx_sin(a & ANGLE_MASK), guard.wide), 14);
      }
    }
  }
  if (does_time > 60 + sign + 16) pause_for(50);
}

/* ---- the third phase: it draws one to itself ---- */

static void nova(void){
  spin = 30000;
  charged = 1;
  if (step == 0){
    if (does_time == 1){
      sign_time = guard_ticks(104);
      struct Zone* n = zone_new(ZONE_DISC, BLOW_NOVA, hub_x, hub_z, sign_time, 10, 10, 13000);
      n->r = 384000;
      n->high = BLOCKS(5);
      sound_at(SFX_LISTENER_CLOSE, hub_x, guard.floor, hub_z, 255);
    }
    audio_hum(HUM_ENGINE, 120 + does_time);
    int far = guard_far(hub_x, hub_z);
    if (!pl.lost && far > BLOCKS(3)){
      int a = guard_angle(hub_x, hub_z);
      pl.vx -= fx_mul(fx_cos(a), 330);
      pl.vz -= fx_mul(fx_sin(a), 330);
    }
    if (does_time % 3 == 0){
      int a = guard_random(ANGLE_COUNT);
      spark_fly(hub_x + fx_mul(fx_cos(a), BLOCKS(7)), guard.floor + guard_random(BLOCKS(5)), hub_z + fx_mul(fx_sin(a), BLOCKS(7)), hub_x, guard.floor + HUB_HIGH, hub_z, 0xFEA, 30);
    }
    guard_shake(4 + does_time / 10);
    if (does_time < sign_time) return;
    audio_hum(HUM_ENGINE, 0);
    audio_effect(SFX_BLAST, 240);
    audio_effect(SFX_SPARK, 255);
    guard_shake(60);
    sparks_at(hub_x, HUB_HIGH, hub_z, 60);
    for (int i = 0; i < 8; ++i){
      int a = i * 512 + 100;
      arc_new(hub_x, HUB_HIGH, hub_z, hub_x + fx_mul(fx_cos(a & ANGLE_MASK), 384000), 40000, hub_z + fx_mul(fx_sin(a & ANGLE_MASK), 384000), 16);
    }
    next_step();
    return;
  }
  /* Empty. */
  charged = 0;
  spin = 1500;
  bare = PART_OPEN;
  if (does_time > 190 || guard_full()) pause_for(30);
}

/* ---- over ---- */

#define TOPPLE 34
static void toppling(void){
  charged = 0;
  if (does_time == 1){
    hop = 9000;
    sound_at(SFX_BREAK_METAL, hub_x, guard.floor, hub_z, 255);
    for (int i = 0; i < PYLONS; ++i) if (coil[i] == COIL_LIT) coil[i] = COIL_DARK;
    if (guard.phase == 2) for (int i = 0; i < PYLONS; ++i) coil[i] = COIL_BROKEN;
  }
  spin = does_time < 20 ? 6000 - does_time * 300 : 0;
  hub_y = fx_max(hub_y + hop, 0);
  hop -= 700;
  if (guard_out(hub_x, hub_z) > guard.wide - BLOCKS(3)){
    hub_x += (guard.x - hub_x) >> 5;
    hub_z += (guard.z - hub_z) >> 5;
  }
  if (does_time < TOPPLE) return;
  hub_y = 0;
  down = 1;
  sound_at(SFX_CLOD_SLAM, hub_x, guard.floor, hub_z, 255);
  sound_at(SFX_BREAK_METAL, hub_x, guard.floor, hub_z, 255);
  guard_shake(46);
  for (int i = 0; i < 8; ++i) guard_dust(hub_x + guard_random(BLOCKS(5)) - BLOCKS(5) / 2, hub_z + guard_random(BLOCKS(5)) - BLOCKS(5) / 2, BLOCK_BRASS, 4);
  begin(DOES_LIES);
}

static void lies(void){
  bare = PART_OPEN;
  spin = 0;
  if (does_time % 40 == 7) sparks_at(hub_x + guard_random(BLOCKS(4)) - BLOCKS(2), 70000, hub_z + guard_random(BLOCKS(4)) - BLOCKS(2), 5);
  if (does_time % 66 == 20) sound_at(SFX_WHEEL_TURN, hub_x, guard.floor, hub_z, 130);
  if (does_time < lies_for && !guard_full()) return;
  verse = guard.phase == 2 ? 2 : guard.phase == 1 ? 3 : 4;
  begin(DOES_RISES);
}

static void rises(void){
  if (does_time == 1){
    down = 0;
    sound_at(SFX_CLOD_RISE, hub_x, guard.floor, hub_z, 255);
    guard_shake(20);
    if (guard.phase == 1) choose_odd();
    if (guard.phase == 2){
      for (int i = 0; i < PYLONS; ++i){
        coil[i] = COIL_DARK;
        coil_life[i] = 1;
      }
      pulse_time = 0;
    }
  }
  spin = does_time * 260;
  guard_makes_room(hub_x, hub_z, BLOCKS(5));
  if (does_time < 56) return;
  pause_for(24);
}

#define CHANGE 150
static void changes(void){
  if (does_time == 1){
    zones_clear();
    down = 0;
    ring_time = 0;
    hub_y = 0;
    audio_hum(HUM_ENGINE, 0);
  }
  charged = does_time > 36;
  spin = does_time * 240;
  hub_x += (guard.x - hub_x) >> 5;
  hub_z += (guard.z - hub_z) >> 5;
  guard_makes_room(hub_x, hub_z, BLOCKS(5));
  if (does_time == 50){
    audio_effect(SFX_DYNAMO_SHIFT, 240);
    audio_effect(SFX_SPARK, 255);
    guard_shake(64);
    for (int i = 0; i < PYLONS; ++i){
      int x;
      int z;
      pylon_place(i, &x, &z);
      arc_new(hub_x, HUB_HIGH, hub_z, x, COIL_HIGH, z, 40);
      sparks_at(x, COIL_HIGH, z, 14);
      coil[i] = guard.phase == 2 ? COIL_BROKEN : COIL_DARK;
      coil_life[i] = 1;
    }
    hall_light(guard.phase == 1 ? 0xC8D8FF : 0xFF9860);
    hall_air(guard.phase == 1 ? 0x101C30 : 0x301408, 140);
  }
  if (does_time < CHANGE) return;
  guard_phase(guard.phase + 1);
  guard_music(MUSIC_SAND_GUARD_SURFACE, (1 << guard.phase) - 1);
  pulse = 0;
  pulse_time = 0;
  bolts = 0;
  verse = 0;
  if (guard.phase == 2) coil[0] = COIL_LIT;
  pause_for(30);
}

/* What comes next. */
static void choose(void){
  static int first[3] = {DOES_BOLT, DOES_WIRES, DOES_BOLT};
  int n = guard_random(100);
  int what;
  bolts = guard.phase == 1 ? bolts : 0;
  if (guard.phase == 1) what = n < 52 ? DOES_BOLT : n < 76 ? DOES_WIRES : DOES_RUSH;
  else if (guard.phase == 2) what = n < 50 ? DOES_FIELD : DOES_RUSH;
  else what = n < 46 ? DOES_RUSH : n < 74 ? DOES_NOVA : DOES_BOLT;
  if (guard.phase == 1 && shown_first < 3) what = first[shown_first++];
  else if (verse > 0){
    verse -= 1;
    what = guard.phase == 1 ? (verse & 1 ? DOES_WIRES : DOES_RUSH) : guard.phase == 2 ? DOES_FIELD : verse & 1 ? DOES_NOVA : DOES_BOLT;
  }
  else if (what == last_does && (what != DOES_BOLT || guard.phase == 3)) what = what == DOES_RUSH ? (guard.phase == 1 ? DOES_BOLT : guard.phase == 2 ? DOES_FIELD : DOES_NOVA) : DOES_RUSH;
  begin(what);
}

/* ---- together ---- */

int dynamo_hit(int which, int harm, int how){
  if (does == DOES_CHANGE || does == DOES_STOPS) return -1;
  if (which >= PART_COIL){
    int i = which - PART_COIL;
    if (guard.phase != 2 || coil[i] == COIL_BROKEN || how == HOW_FIRE) return -1;
    if (coil[i] == COIL_LIT){
      /* One does not strike what is full of current. */
      int x;
      int z;
      pylon_place(i, &x, &z);
      arc_new(x, COIL_HIGH, z, pl.x, pl.y - guard.floor + 60000, pl.z, 12);
      audio_effect(SFX_SPARK, 240);
      if (how <= HOW_SPEAR) guard_hits(BLOW_SHOCK, 5, x, z, 9000);
      return -1;
    }
    coil_life[i] -= 1;
    coil_flash[i] = 6;
    if (coil_life[i] < 0){
      int x;
      int z;
      pylon_place(i, &x, &z);
      coil[i] = COIL_BROKEN;
      sparks_at(x, COIL_HIGH, z, 30);
      sound_at(SFX_BREAK_METAL, x, guard.floor, z, 255);
      sound_at(SFX_BRITTLE_BREAK, x, guard.floor, z, 255);
      guard_shake(14);
    }
    return 4;
  }
  if (bare == PART_SHUT) return -1;
  return harm;
}

void dynamo_floor(int dx, int dz, int* type){
  /* Copper runs from pylon to pylon and to the middle, in plates of iron. */
  int px;
  int pz;
  pylon_at(0, &px, &pz);
  int ax = fx_abs(dx);
  int az = fx_abs(dz);
  int flat = dx * dx + dz * dz;
  if ((ax == px && az <= pz) || (az == pz && ax <= px) || (ax == az && ax <= px)) *type = BLOCK_COPPER_BLOCK;
  else if (flat < 12) *type = BLOCK_BRASS;
  else *type = (dx + dz) % 5 == 0 || (dx - dz) % 7 == 0 ? BLOCK_VERDIGRIS : BLOCK_IRON;
}

void dynamo_wakes(void){
  hub_x = guard.x;
  hub_z = guard.z;
  hub_y = -BLOCKS(6);
  hub_yaw = 0;
  turned = 0;
  spin = 0;
  charged = 0;
  down = 0;
  bare = PART_SHUT;
  bolts = 0;
  verse = 0;
  shown_first = 0;
  last_does = 0;
  ring_time = 0;
  odd = 0;
  turns = guard_random(2) ? 1 : -1;
  does = DOES_ROLL_ON;
  rest = 50;
  for (int i = 0; i < ARCS; ++i) arcs[i].time = 0;
  for (int i = 0; i < PYLONS; ++i){
    coil[i] = COIL_BROKEN;
    coil_life[i] = 1;
    coil_flash[i] = 0;
  }
  guard_flesh(BLOCK_COPPER_BLOCK, SFX_HIT_HARD);
  guard_hue = HUE_WHITE;
  guard_bright = 150;
}

/* The pylons rise out of the floor, the wheel comes up through it, and then the current. */
static void comes(void){
  int t = guard.time;
  if (t == 76 || t == 92){
    for (int i = 0; i < PYLONS; ++i){
      int dx;
      int dz;
      pylon_at(i, &dx, &dz);
      hall_build(dx, t == 76 ? 0 : 1, dz, BLOCK_BRASS);
    }
    audio_effect(SFX_MOVER, 240);
    guard_shake(16);
  }
  if (t > 90 && hub_y < 0){
    hub_y = fx_min(hub_y + 5200, 0);
    guard_shake(12);
    spin = 5000;
    if (t % 5 == 0) guard_dust(hub_x + guard_random(BLOCKS(3)) - BLOCKS(3) / 2, hub_z + guard_random(BLOCKS(3)) - BLOCKS(3) / 2, BLOCK_IRON, 4);
    if (t % 20 == 0) sound_at(SFX_WHEEL_TURN, hub_x, guard.floor, hub_z, 255);
  }
  if (t >= 172 && t < 212 && (t - 172) % 10 == 0){
    int i = (t - 172) / 10;
    int x;
    int z;
    pylon_place(i, &x, &z);
    coil[i] = i == odd ? COIL_DARK : COIL_LIT;
    if (i != odd){
      arc_new(hub_x, HUB_HIGH, hub_z, x, COIL_HIGH, z, 18);
      sound_at(SFX_SPARK, x, guard.floor, z, 255);
      sparks_at(x, COIL_HIGH, z, 14);
    }
  }
  if (t == 172){
    hall_light(0xFFFFFF);
    hall_air(0x282008, 110);
    guard_music(MUSIC_SAND_GUARD_SURFACE, 1);
  }
  if (t == 214){
    charged = 1;
    guard_shake(50);
    audio_effect(SFX_GATE_OPEN, 230);
  }
}

static void in_every_tick(void){
  turned += spin;
  for (int i = 0; i < ARCS; ++i) if (arcs[i].time > 0) arcs[i].time -= 1;
  for (int i = 0; i < PYLONS; ++i) if (coil_flash[i] > 0) coil_flash[i] -= 1;
  if (ring_time && ++ring_time > 128) ring_time = 0;
  if (hub_y > -BLOCKS(3)) guard_stands(hub_x, hub_z, down ? 170000 : 150000);
}

void dynamo_tick(void){
  if (guard.stage == GS_WAKES){
    comes();
    in_every_tick();
    return;
  }
  does_time += 1;
  guard.least = least_life();
  bare = PART_SHUT;
  if (does != DOES_CHANGE && guard.phase < 3 && guard.life <= guard.least) begin(DOES_CHANGE);
  switch (does){
  case DOES_ROLL_ON:
    rolls_round(guard.phase == 3 ? 5600 : 3800);
    if (rest > 0) rest -= 1;
    else choose();
    break;
  case DOES_WIRES: wires(); break;
  case DOES_BOLT: bolt(); break;
  case DOES_RUSH: rushes(); break;
  case DOES_FIELD: field(); break;
  case DOES_NOVA: nova(); break;
  case DOES_STOPS: toppling(); break;
  case DOES_LIES: lies(); break;
  case DOES_RISES: rises(); break;
  case DOES_CHANGE: changes(); break;
  }
  current_goes();
  in_every_tick();
  guard_part(PART_HUB, down ? 150000 : 96000, down ? 110000 : 250000);
  part_at(PART_HUB, hub_x, guard.floor + (down ? 0 : 30000), hub_z, bare);
  for (int i = 0; i < PYLONS; ++i){
    int x;
    int z;
    pylon_place(i, &x, &z);
    guard_part(PART_COIL + i, 42000, 170000);
    part_at(PART_COIL + i, x, guard.floor + 90000, z, guard.phase != 2 || coil[i] == COIL_BROKEN || does == DOES_CHANGE ? PART_GONE : coil[i] == COIL_LIT ? PART_SHUT : PART_BARE);
  }
}

/* It rolls a last round, slower and slower, wobbles like a coin and lies down; what is left of the
 * current goes back into the pylons and out into the crystals, and they shine. */
void dynamo_falls(void){
  int t = guard.time;
  guard.from_x = hub_x;
  guard.from_z = hub_z;
  if (t == 1){
    down = 0;
    charged = 0;
    ring_time = 0;
    hub_y = 0;
    audio_hum(HUM_ENGINE, 0);
    hall_light(0xFFF0B0);
    hall_air(0x504010, 130);
    sound_at(SFX_DYNAMO_DOWN, hub_x, guard.floor, hub_z, 255);
  }
  if (t < 190) rolls_round(fx_max(5200 - t * 24, 500));
  if (t >= 190 && t < 250){
    spin = 0;
    hub_yaw = (hub_yaw + 40 + (t - 190) * 3) & ANGLE_MASK;
    if (t % 12 == 0) sound_at(SFX_WHEEL_TURN, hub_x, guard.floor, hub_z, 240);
  }
  if (t == 250){
    down = 1;
    sound_at(SFX_CLOD_SLAM, hub_x, guard.floor, hub_z, 255);
    guard_shake(40);
  }
  if (t > 250 && t < 330 && t % 20 == 0){
    int i = t / 20 & 3;
    int x;
    int z;
    pylon_place(i, &x, &z);
    coil[i] = COIL_LIT;
    arc_new(hub_x, 70000, hub_z, x, COIL_HIGH, z, 24);
    arc_new(x, COIL_HIGH, z, guard.x + (x - guard.x) * 2, BLOCKS(9), guard.z + (z - guard.z) * 2, 30);
    sound_at(SFX_SPARK, x, guard.floor, z, 230);
  }
  if (t > 330) hub_y = (330 - t) * 1800;
  guard_makes_room(hub_x, hub_z, BLOCKS(4));
  in_every_tick();
}

void dynamo_shift(int dx, int dz){
  hub_x -= dx;
  hub_z -= dz;
  ring_x -= dx;
  ring_z -= dz;
  for (int i = 0; i < ARCS; ++i){
    arcs[i].x -= dx;
    arcs[i].z -= dz;
    arcs[i].to_x -= dx;
    arcs[i].to_z -= dz;
  }
  for (int i = 0; i < LEGS; ++i){
    legs[i].x -= dx;
    legs[i].z -= dz;
  }
}

/* ---- the picture ---- */

static void arc_draw(struct Frame* f, struct Arc* a, int number){
  int dx = a->to_x - a->x;
  int dz = a->to_z - a->z;
  int far = fx_hypot(dx, dz);
  int n = fx_max(far / 180000, 1);
  int yaw = fx_atan2(dz >> 4, dx >> 4);
  for (int i = 0; i < n; ++i){
    int part = (i * 2 + 1) * 128 / n;
    int y = a->y + (a->to_y - a->y) / 256 * part;
    mob_model(f, MODEL_DYNAMO_ARC, (g_ticks / 2 + i + number) & 3, a->x + dx / 256 * part, guard.floor + y - 64000, a->z + dz / 256 * part, (yaw + (g_ticks & 2 ? 0 : 2048)) & ANGLE_MASK, HUE_OWN, 255);
  }
}

void dynamo_draw(struct Frame* f){
  if (hub_y > -BLOCKS(6)){
    int white = part_flash(PART_HUB) > 2 ? 2 : 0;
    int pose = down ? (guard.stage == GS_FALLS && guard.time > 300 ? POSE_DYNAMO_WHEEL_DEAD : POSE_DYNAMO_WHEEL_LIES + (g_ticks / 9 & 1))
      : (charged ? POSE_DYNAMO_WHEEL_CHARGED : POSE_DYNAMO_WHEEL_ROLLS) + (turned >> 14 & 3);
    int shake = does == DOES_STOPS ? ((g_ticks & 2) ? 5000 : -5000) : 0;
    guard_model(f, MODEL_DYNAMO_WHEEL, pose, hub_x + shake, guard.floor + hub_y, hub_z - shake, hub_yaw, white);
    if (down && bare == PART_OPEN) mob_spot(f, hub_x, guard.floor + 116000, hub_z, 34, 0x6DF, 4);
    else if (!down) for (int k = -1; k <= 1; k += 2) mob_spot(f, hub_x - fx_mul(fx_sin(hub_yaw), k * 58000), guard.floor + hub_y + HUB_HIGH, hub_z + fx_mul(fx_cos(hub_yaw), k * 58000), bare == PART_SHUT ? 14 : 30, charged ? 0xFEA : 0x6DF, 4);
  }
  for (int i = 0; i < PYLONS; ++i){
    int x;
    int z;
    if (guard.time < 96 && guard.stage == GS_WAKES) break;
    pylon_place(i, &x, &z);
    guard_model(f, MODEL_DYNAMO_COIL, coil[i], x + (coil_flash[i] & 2 ? 4000 : 0), guard.floor + BLOCKS(2), z, i * 1024, coil_flash[i] > 3);
    if (coil[i] == COIL_LIT) mob_spot(f, x, guard.floor + COIL_HIGH + 20000, z, 34 + (g_ticks / 3 & 7), 0xFDA, 3);
  }
  for (int i = 0; i < ARCS; ++i) if (arcs[i].time > 0) arc_draw(f, &arcs[i], i);
  if (does == DOES_BOLT && step < 2 && guard.stage == GS_FIGHTS){
    /* The thread it holds one by. */
    for (int far = 100000; far < aim_far; far += 34000)
      mob_spot(f, hub_x + fx_mul(fx_cos(aim), far), guard.floor + HUB_HIGH - fx_min(far / 4, 100000) + (fx_sin((far / 40 + g_ticks * 400) & ANGLE_MASK) >> 4), hub_z + fx_mul(fx_sin(aim), far), step ? 5 : 3, step ? 0xFFF : 0xFEA, 6);
  }
  if (guard.phase == 2) for (int i = 0; i < ZONES; ++i){
    struct Zone* n = &zones[i];
    int comes = n->sign - n->time;
    if (n->shape != ZONE_PIE || comes < 0) continue;
    int stage = comes < 8 ? 3 : n->time * 3 / fx_max(n->sign - 8, 1);
    for (int k = -1; k <= 1; ++k) for (int far = 150000; far < guard.wide; far += 196608){
      int a = n->yaw + k * (far < 300000 ? 300 : 340);
      sign_draw(f, MODEL_SIGN_LANE, POSE_SIGN_LANE_BROAD + stage, n->x + fx_mul(fx_cos(a & ANGLE_MASK), far + 98304), n->z + fx_mul(fx_sin(a & ANGLE_MASK), far + 98304), a);
    }
  }
  if (ring_time > 18){
    int r = 40000 + 8600 * (ring_time - 18);
    for (int i = 0; i < 48; ++i){
      int a = i * 85 & ANGLE_MASK;
      int x = ring_x + fx_mul(fx_cos(a), r);
      int z = ring_z + fx_mul(fx_sin(a), r);
      if (guard_out(x, z) > guard.wide) continue;
      mob_spot(f, x, guard.floor + 9000, z, 7, 0xFEA, 7);
      mob_spot(f, x, guard.floor + 24000, z, 4, 0xFFF, 5);
    }
  }
}

/* ---- for tests ---- */

/* A place before a pylon, seen from the wheel. */
static void before_pylon(struct Advice* a, int i){
  int x;
  int z;
  pylon_place(i, &x, &z);
  int away = fx_atan2((hub_z - z) >> 4, (hub_x - x) >> 4) & ANGLE_MASK;
  a->go = 1;
  a->near = 40000;
  a->x = x + fx_mul(fx_cos(away), 98000);
  a->z = z + fx_mul(fx_sin(away), 98000);
}

void dynamo_advice(struct Advice* a){
  a->near = 60000;
  if (does == DOES_LIES || bare != PART_SHUT) return;
  if (guard.phase == 1){
    before_pylon(a, odd);
    return;
  }
  if (guard.phase == 2){
    /* The one after the next: it is dark, and the current is not on its way to it. */
    int best = -1;
    int least = BLOCKS(60);
    for (int i = 0; i < PYLONS; ++i){
      int x;
      int z;
      if (coil[i] != COIL_DARK || i == (pulse + 1) % PYLONS) continue;
      pylon_place(i, &x, &z);
      if (guard_far(x, z) < least) least = guard_far(x, z), best = i;
    }
    if (best < 0) return;
    int x;
    int z;
    pylon_place(best, &x, &z);
    /* Outside the square, where no wire runs. */
    int way = guard_way(x, z);
    a->go = 1;
    a->x = x + fx_mul(fx_cos(way), 120000);
    a->z = z + fx_mul(fx_sin(way), 120000);
    return;
  }
  if (does == DOES_NOVA) return;
  int best = 0;
  int least = BLOCKS(60);
  for (int i = 0; i < PYLONS; ++i){
    int x;
    int z;
    pylon_place(i, &x, &z);
    if (guard_far(x, z) < least) least = guard_far(x, z), best = i;
  }
  before_pylon(a, best);
}
