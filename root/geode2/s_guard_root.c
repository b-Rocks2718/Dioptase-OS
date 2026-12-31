/* The Rootmother, guardian of the green heart (s_guard.h).
 *
 * What one has to understand, a thing for each phase:
 *
 * 1. What lies there can be cut. An arm rears up, follows one, stands still for a moment and comes
 *    down along a line that glows; then it lies there with a golden seam. Three clean blows part it,
 *    light runs from the cut into her, and at once the bud comes down to the floor and opens: gold
 *    is where she can be hurt. Later that takes two arms.
 * 2. What she throws goes back. Now she keeps the bud high up and spits seeds with a burning seam.
 *    Struck in the air they fly home, and the bud falls out of the air, open.
 * 3. She does not get through crystal. She has let go of the floor and hunts one under the earth,
 *    a ridge that runs, and breaks out where one stands. Five slabs of crystal lie in her floor,
 *    and roots have never come up through them: whoever waits on one makes her run her head
 *    against it.
 *
 * In all three light runs along the floor before roots break out of it, and an arm that lies low
 * goes round like a scythe, to be jumped over. */
#include "s_guard.h"

#define BLOW_ROOTS 0                 /* the names of her blows, for tests */
#define BLOW_SLAM 1
#define BLOW_SWEEP 2
#define BLOW_SNAP 3
#define BLOW_SEED 4
#define BLOW_BREACH 5
#define BLOW_RING 6

#define SECOND 66                    /* so much of a hundred is left when a phase begins */
#define THIRD 36

/* Her parts (MOB_PART + n). */
#define PART_BULB 0
#define PART_BUD 1
#define PART_ARM 2                   /* 2, 3, 4: along the arm that lies there */
#define PART_SEED 5                  /* 5, 6, 7 */

#define BLOCKS(n) ((n) << FIX_SHIFT)

/* ---- where she is ---- */

static int bulb_x;
static int bulb_y;                   /* over the floor; below -BULB_DEEP nothing of her is seen */
static int bulb_z;
static int bulb_pose;
static int bulb_shake;
static int bulb_yaw;                 /* her wound looks to whoever has made it */
#define BULB_DEEP 393216             /* six blocks */
#define BULB_WIDE 212000             /* nobody walks through it */
static int bud_x;                    /* the middle of the bud; it goes to where it wants to be */
static int bud_y;                    /* over the floor */
static int bud_z;
static int bud_to_x;
static int bud_to_y;
static int bud_to_z;
static int bud_yaw;
static int bud_pace;                 /* 1 / 2^pace of the way in a tick */
static int bud_open;                 /* 0 shut .. 256 */
static int bud_open_to;
static int bud_bare;                 /* the core can be struck */

/* ---- what she does ---- */

#define DOES_REST 0
#define DOES_ROOTS 1
#define DOES_SLAM 2
#define DOES_SWEEP 3
#define DOES_DRINK 4
#define DOES_SPIT 5
#define DOES_DROPS 6                 /* her own seed has hit her: the bud lies on the floor */
#define DOES_CHANGE 7                /* from one phase to the next */
#define DOES_HUNT 8                  /* under the ground */
#define DOES_BREACH 9
#define DOES_LIES 10                 /* she has come up and can be struck */
#define DOES_SINK 11
static int does;
static int does_time;
static int last_does;
static int rest;                     /* ticks until she does the next thing */
static int torn;                     /* arms cut off since she has last drunk */
static int verse;                    /* so many of her blows come before she offers an arm again */
static int opens;                    /* ticks until the light from the cut has reached the bud and opens it */
static int lies_for;
static int bumped;                   /* she has run into crystal */
static int breaches;                 /* since the last time she threw roots all round */
static int drink_way;                /* to which side the bud comes down */
static int last_side;                /* which way the last arm has gone round */
static int hunt_yaw;
static int rises;                    /* her speed upwards when she breaks out */
static int ring_time;                /* the wave when she has come down: ticks, 0 none */
static int shown_first;              /* so many of her blows she has shown one by one */

static void begin(int what){
  if (does != DOES_REST) last_does = does;
  does = what;
  does_time = 0;
}

/* ---- the floor ---- */

#define SLABS 5
/* The middle of a slab, in blocks from the middle of the hall. */
static void slab_at(int i, int* dx, int* dz){
  int a = 400 + i * ANGLE_COUNT / SLABS;
  int far = guard.wide * 5 / 8;
  *dx = (fx_mul(fx_cos(a & ANGLE_MASK), far) + FIX_HALF) >> FIX_SHIFT;
  *dz = (fx_mul(fx_sin(a & ANGLE_MASK), far) + FIX_HALF) >> FIX_SHIFT;
}

void root_floor(int dx, int dz, int* type){
  for (int i = 0; i < SLABS; ++i){
    int sx;
    int sz;
    slab_at(i, &sx, &sz);
    if (fx_abs(dx - sx) <= 1 && fx_abs(dz - sz) <= 1){
      *type = BLOCK_CRYSTAL_GREEN;
      return;
    }
  }
  int flat = dx * dx + dz * dz;
  unsigned h = (unsigned)(dx * 374761393 + dz * 668265263);
  h = (h ^ h >> 13) * 1274126177u;
  int n = (int)(h >> 24);
  *type = flat < 10 || n < 70 ? BLOCK_HUMUS : n < 190 || flat < 40 ? BLOCK_LOAM : BLOCK_MOSS;
}

/* The slab under a place, or -1. */
static int slab_under(int x, int z){
  int dx = (x - guard.x + FIX_HALF) >> FIX_SHIFT;
  int dz = (z - guard.z + FIX_HALF) >> FIX_SHIFT;
  if (hall_get(dx, -1, dz) != BLOCK_CRYSTAL_GREEN) return -1;
  for (int i = 0; i < SLABS; ++i){
    int sx;
    int sz;
    slab_at(i, &sx, &sz);
    if (fx_abs(dx - sx) <= 1 && fx_abs(dz - sz) <= 1) return i;
  }
  return -1;
}

static void slab_breaks(int i){
  int sx;
  int sz;
  slab_at(i, &sx, &sz);
  for (int dz = -1; dz <= 1; ++dz) for (int dx = -1; dx <= 1; ++dx){
    int x = guard.x + BLOCKS(sx + dx);
    int z = guard.z + BLOCKS(sz + dz);
    guard_dust(x, z, BLOCK_CRYSTAL_GREEN, 6);
    hall_put(sx + dx, -1, sz + dz, BLOCK_LOAM);
  }
}

/* ---- roots that break out along a line ---- */

struct Line {
  int time;                          /* 0: a free place; ticks since it was begun */
  int sign;
  int x;
  int z;
  int yaw;
  int from;
  int to;
};
#define LINES 10
#define LINE_STANDS 46               /* ticks that the roots are to be seen */
#define LINE_WIDE 46000
#define LINE_FIRST 157286            /* so far from her the first one breaks out */
static struct Line lines[LINES];

static void line_new(int x, int z, int yaw, int sign, int from){
  int at = -1;
  for (int i = 0; i < LINES; ++i) if (!lines[i].time) at = i;
  if (at < 0) return;
  struct Line* l = &lines[at];
  l->time = 1;
  l->sign = sign;
  l->x = x;
  l->z = z;
  l->yaw = yaw & ANGLE_MASK;
  l->from = from;
  l->to = from;
  /* As far as the wall, or to the first crystal. */
  int c = fx_cos(l->yaw);
  int s = fx_sin(l->yaw);
  while (l->to < BLOCKS(28)){
    int px = x + fx_mul(c, l->to);
    int pz = z + fx_mul(s, l->to);
    if (guard_out(px, pz) > guard.wide + FIX_HALF || slab_under(px, pz) >= 0) break;
    l->to += FIX_HALF;
  }
  if (l->to - from < FIX_ONE){
    l->time = 0;
    return;
  }
  struct Zone* n = zone_new(ZONE_LANE, BLOW_ROOTS, x, z, sign, 14, 5, 5200);
  n->yaw = l->yaw;
  n->r0 = from;
  n->r = l->to;
  n->half = LINE_WIDE;
  n->high = 104857;
}

static void lines_tick(void){
  for (int i = 0; i < LINES; ++i){
    struct Line* l = &lines[i];
    if (!l->time) continue;
    l->time += 1;
    if (l->time == l->sign){
      int mid = (l->from + l->to) / 2;
      int x = l->x + fx_mul(fx_cos(l->yaw), mid);
      int z = l->z + fx_mul(fx_sin(l->yaw), mid);
      sound_at(SFX_GNAWER_BREAK, x, guard.floor, z, 220);
      for (int far = l->from; far < l->to; far += FIX_ONE + FIX_HALF) guard_dust(l->x + fx_mul(fx_cos(l->yaw), far), l->z + fx_mul(fx_sin(l->yaw), far), BLOCK_LOAM, 4);
      guard_shake(9);
    }
    if (l->time > l->sign + LINE_STANDS) l->time = 0;
  }
}

static void lines_draw(struct Frame* f){
  for (int i = 0; i < LINES; ++i){
    struct Line* l = &lines[i];
    int t = l->time - l->sign;
    if (!l->time || t < -14) continue;
    int left = LINE_STANDS - t;
    int pose = t < -4 ? 0 : t < 0 || left < 8 ? 1 : t < 14 ? 2 : 3;
    int k = 0;
    for (int far = l->from + 20000; far < l->to; far += 78000){
      int off = k & 1 ? 9000 : -9000;
      int sink = left < 12 ? (12 - left) * 5000 : 0;
      guard_model(f, MODEL_ROOT_THORN, pose, l->x + fx_mul(fx_cos(l->yaw), far) - fx_mul(fx_sin(l->yaw), off), guard.floor - sink, l->z + fx_mul(fx_sin(l->yaw), far) + fx_mul(fx_cos(l->yaw), off), l->yaw + k * 700, 0);
      k += 1;
    }
  }
}

/* A fan of lines from her towards the player, `n` of them, `gap` apart; aside: they fall between
 * those of the one before. */
static void fan(int n, int gap, int sign, int aside){
  int yaw = guard_angle(bulb_x, bulb_z) + (aside ? gap / 2 : 0);
  for (int i = 0; i < n; ++i) line_new(bulb_x, bulb_z, yaw + (i - n / 2) * gap, sign, LINE_FIRST);
  sound_at(SFX_ROOT_GROW, bulb_x, guard.floor, bulb_z, 240);
}

static void arms_leave(void);

/* ---- arms ----
 *
 * An arm is a row of round pieces that begins at her foot. It is bent in the upright plane over
 * its heading: `lift` is the angle in which it leaves the floor, `curl` what is added to that from
 * piece to piece. Both go softly to where they are wanted. */

#define ARMS 2
#define BEADS 12
#define ARM_GONE 0
#define ARM_COMES 1                  /* out of the floor, and up */
#define ARM_AIMS 2                   /* it turns after the player */
#define ARM_SIGN 3                   /* it stands still: there it will come down */
#define ARM_FALLS 4
#define ARM_LIES 5
#define ARM_TORN 6
#define ARM_LEAVES 7
#define ARM_SPREADS 8                /* low, to one side */
#define ARM_WAITS 9
#define ARM_SWINGS 10
struct Arm {
  int state;
  int time;
  int yaw;
  int lift;
  int lift_to;
  int curl;
  int curl_to;
  int grown;                         /* 0 .. 256 of its length */
  int tough;                         /* what it still stands until it is cut */
  int turn;                          /* a swing: angles a tick */
  int high;                          /* a swing: over the heads */
  int flash;                         /* ticks that the place is white where it has been struck */
  int where;                         /* that is this piece */
  int cut_at;                        /* the tick of the last blow: one that meets it in three places is one */
};
static struct Arm arms[ARMS];
/* What has been cut off lies there for a while; and the light runs from the cut to the bud. */
struct Stump {
  struct Arm arm;
  int time;                          /* ticks it still lies there */
};
static struct Stump stumps[ARMS];
static struct Arm ran;               /* the arm along which it runs */
static int runs;                     /* ticks since the cut, 0: none */
static int runs_up;                  /* it goes on to the bud */
#define RUN_ARM 14                   /* ticks along the arm, and up to the bud */
#define RUN_UP 14
#define STUMP_LIES 420
#define SEAM 80000                   /* so high over the middle of a piece its back is */
#define ARM_TOUGH 6                  /* a blow takes two, a heavy one three */
#define ARM_FEW(n) (n == 1 ? 1 : 2)  /* so many arms open her in a phase */
#define ARM_FROM 118000              /* it begins so far from her middle */
#define ARM_LIES_FOR 180
#define SWING_FAST 42
#define SWING_WAY 2350               /* angles: 206 degrees */
#define SWING_HIGH 131072            /* what goes round so high over the floor misses who stands */

static void arm_state(struct Arm* a, int state){
  a->state = state;
  a->time = 0;
}

static struct Arm* arm_free(void){
  for (int i = 0; i < ARMS; ++i) if (arms[i].state == ARM_GONE) return &arms[i];
  return NULL;
}

static int arm_long(void){ return guard.wide - ARM_FROM + 20000; }

/* Where piece k of an arm is; its height is that of the middle of the piece over the floor. */
static void bead_at(struct Arm* a, int k, int* x, int* y, int* z){
  int step = fx_mul(arm_long(), a->grown << 8) / BEADS;
  int out = ARM_FROM;
  int up = a->high ? SWING_HIGH + 24000 : -20000;
  int angle = a->lift;
  for (int i = 0; i < k; ++i){
    out += fx_mul(fx_cos(angle & ANGLE_MASK), step);
    up += fx_mul(fx_sin(angle & ANGLE_MASK), step);
    angle += a->curl;
  }
  int yaw = a->yaw + (fx_sin((g_ticks * 40 + k * 300) & ANGLE_MASK) >> 11) * k / BEADS;
  *x = bulb_x + fx_mul(fx_cos(yaw & ANGLE_MASK), out);
  *z = bulb_z + fx_mul(fx_sin(yaw & ANGLE_MASK), out);
  *y = fx_max(up, a->high ? 0 : 12000);
}

static void arm_begins(struct Arm* a, int state, int yaw){
  arm_state(a, state);
  a->yaw = yaw & ANGLE_MASK;
  a->grown = 0;
  a->tough = ARM_TOUGH;
  a->flash = 0;
  a->high = 0;
  a->turn = 0;
  a->lift = 900;
  a->lift_to = 1000;
  a->curl = 0;
  a->curl_to = 0;
  int x = bulb_x + fx_mul(fx_cos(a->yaw), ARM_FROM);
  int z = bulb_z + fx_mul(fx_sin(a->yaw), ARM_FROM);
  guard_dust(x, z, BLOCK_LOAM, 14);
  sound_at(SFX_ROOT_GROW, x, guard.floor, z, 240);
}

/* An arm that rears up and comes down on the player. */
static void slam(struct Arm* a){ arm_begins(a, ARM_COMES, guard_angle(bulb_x, bulb_z) + guard_random(500) - 250); }

/* One that goes round, low or over the heads; side 1 or -1. */
static void swing(struct Arm* a, int side, int high, int wait){
  arm_begins(a, ARM_SPREADS, guard_angle(bulb_x, bulb_z) - side * 900);
  a->turn = side * SWING_FAST;
  a->high = high;
  a->lift = high ? 0 : 240;
  a->lift_to = 0;
  int sign = 28 + guard_ticks(34) + wait;
  struct Zone* n = zone_new(ZONE_SWEEP, BLOW_SWEEP, bulb_x, bulb_z, sign, SWING_WAY / SWING_FAST, 5, 7000);
  n->yaw = a->yaw;
  n->speed = a->turn;
  n->r0 = ARM_FROM;
  n->r = guard.wide + 20000;
  n->half = 24000;
  n->low = high ? SWING_HIGH : 0;
  n->high = high ? SWING_HIGH + BLOCKS(1) : 36000;
  a->tough = sign;                                                     /* until then it waits */
}

/* She lets go of whatever she is doing: what is announced does not come, what stands goes. */
static void lets_go(void){
  zones_clear();
  for (int i = 0; i < LINES; ++i) if (lines[i].time) lines[i].time = lines[i].time < lines[i].sign ? 0 : fx_max(lines[i].time, lines[i].sign + LINE_STANDS - 8);
}

static void arm_cut(struct Arm* a){
  int x;
  int y;
  int z;
  struct Stump* s = &stumps[arms == a ? 0 : 1];
  torn += 1;
  s->arm = *a;
  s->time = STUMP_LIES;
  ran = *a;
  runs = 1;
  runs_up = torn >= ARM_FEW(guard.phase);
  if (runs_up){
    opens = RUN_ARM + RUN_UP;
    lets_go();
    arms_leave();
  }
  arm_state(a, ARM_TORN);
  bead_at(a, a->where, &x, &y, &z);
  y += SEAM - 20000;
  spark_burst(x, guard.floor + y + 20000, z, 0x5DF, 40, 8000, 8);
  spark_burst(x, guard.floor + y + 20000, z, 0xFFF, 14, 4000, 8);
  audio_effect(SFX_COUNTER, 220);
  fight_stop(7);
  for (int k = 1; k < BEADS; k += 2){
    bead_at(a, k, &x, &y, &z);
    spark_burst(x, guard.floor + y, z, 0x6E8, 9, 5200, 7);
    guard_dust(x, z, BLOCK_ROOT, 4);
  }
  sound_at(SFX_BREAK_WOOD, bulb_x, guard.floor, bulb_z, 255);
  sound_at(SFX_MOTH_CALL, bud_x, guard.floor + bud_y, bud_z, 200);
  guard_shake(16);
  bulb_shake = 40;
}

static void arm_tick(struct Arm* a, int with_parts){
  int x;
  int y;
  int z;
  if (a->state == ARM_GONE) return;
  a->time += 1;
  if (a->flash > 0) a->flash -= 1;
  int soft = a->state == ARM_FALLS ? 1 : a->state == ARM_COMES || a->state == ARM_LEAVES || a->state == ARM_TORN ? 4 : 3;
  a->lift += (a->lift_to - a->lift) >> soft;
  a->curl += (a->curl_to - a->curl) >> soft;
  int bare = 0;
  switch (a->state){
  case ARM_COMES:
    a->grown = fx_min(a->grown + 9, 256);
    a->lift_to = 1060;
    a->curl_to = -40;
    a->yaw = guard_turn(a->yaw, guard_angle(bulb_x, bulb_z), 30);
    if (a->time >= 28) arm_state(a, ARM_AIMS);
    break;
  case ARM_AIMS:
    a->grown = 256;
    a->yaw = guard_turn(a->yaw, guard_angle(bulb_x, bulb_z), 30);
    if (a->time < guard_ticks(26)) break;
    arm_state(a, ARM_SIGN);
    a->curl_to = 70;                                                   /* it leans back */
    a->lift_to = 1100;
    a->tough = guard_ticks(30);
    struct Zone* n = zone_new(ZONE_LANE, BLOW_SLAM, bulb_x, bulb_z, a->tough, 5, 6, 8000);
    n->yaw = a->yaw;
    n->r0 = ARM_FROM;
    n->r = guard.wide + 30000;
    n->half = 62000;
    sound_at(SFX_CLOD_ARMS, bulb_x, guard.floor + BLOCKS(4), bulb_z, 230);
    break;
  case ARM_SIGN:
    if (a->time < a->tough - 6) break;
    a->tough = ARM_TOUGH;
    a->lift_to = 0;
    a->curl_to = 0;
    arm_state(a, ARM_FALLS);
    break;
  case ARM_FALLS:
    if (a->time < 7) break;
    a->lift = 0;
    a->curl = 0;
    arm_state(a, ARM_LIES);
    for (int k = 1; k < BEADS; ++k){
      bead_at(a, k, &x, &y, &z);
      guard_dust(x, z, BLOCK_LOAM, 4);
    }
    sound_at(SFX_CLOD_SLAM, x, guard.floor, z, 250);
    sound_at(SFX_THUMP, x, guard.floor, z, 250);
    guard_shake(26);
    break;
  case ARM_LIES:
    bare = 1;
    if (a->time == 6) sound_at(SFX_BRITTLE_SING_2, bulb_x, guard.floor, bulb_z, 200);
    if (a->tough <= 0) arm_cut(a);
    else if (a->time > ARM_LIES_FOR) arm_state(a, ARM_LEAVES);
    break;
  case ARM_TORN:
    a->lift_to = 500 + (a->time & 8 ? 200 : 0);
    a->curl_to = a->time & 16 ? 110 : -110;
    a->grown = fx_max(a->grown - 5, 0);
    if (!a->grown) arm_state(a, ARM_GONE);
    break;
  case ARM_LEAVES:
    a->lift_to = 700;
    a->curl_to = 60;
    a->grown = fx_max(a->grown - 8, 0);
    if (!a->grown) arm_state(a, ARM_GONE);
    break;
  case ARM_SPREADS:
    a->grown = fx_min(a->grown + 10, 256);
    if (a->time >= 28) arm_state(a, ARM_WAITS);
    break;
  case ARM_WAITS:
    /* It draws back a little before it goes. */
    if (a->time == a->tough - 28 - 16) sound_at(SFX_BOW_DRAW, bulb_x, guard.floor, bulb_z, 240);
    if (a->time < a->tough - 28) break;
    arm_state(a, ARM_SWINGS);
    sound_at(SFX_SWISH_HEAVY, bulb_x, guard.floor, bulb_z, 255);
    break;
  case ARM_SWINGS:
    a->yaw = (a->yaw + a->turn) & ANGLE_MASK;
    if (a->time % 5 == 0 && !a->high){
      bead_at(a, BEADS - 3, &x, &y, &z);
      guard_dust(x, z, BLOCK_LOAM, 2);
    }
    if (a->time % 18 == 0) sound_at(SFX_SWISH_HEAVY, bulb_x, guard.floor, bulb_z, 220);
    if (a->time < SWING_WAY / SWING_FAST) break;
    if (a->high || verse) arm_state(a, ARM_LEAVES);
    else {
      /* It has swung itself out and lies there as well. */
      a->tough = ARM_TOUGH;
      arm_state(a, ARM_LIES);
      a->time = ARM_LIES_FOR / 2;
    }
    break;
  }
  if (!with_parts || !bare) return;
  for (int i = 0; i < 3; ++i){
    bead_at(a, 3 + i * 4, &x, &y, &z);
    part_at(PART_ARM + i, x, guard.floor, z, PART_BARE);
  }
}

static void arms_leave(void){
  for (int i = 0; i < ARMS; ++i) if (arms[i].state != ARM_GONE && arms[i].state != ARM_LEAVES && arms[i].state != ARM_TORN) arm_state(&arms[i], ARM_LEAVES);
}

static void arm_draw(struct Frame* f, struct Arm* a){
  if (a->state == ARM_GONE) return;
  int lit = (a->state == ARM_LIES && (g_ticks & 31) < 14) || a->state == ARM_SIGN || (a->state == ARM_WAITS && (a->time & 4)) || a->state == ARM_FALLS || a->state == ARM_SWINGS;
  int slim = a->turn != 0;                                             /* what one is to jump over */
  for (int k = BEADS; k >= 0; --k){
    int x;
    int y;
    int z;
    if (a->state == ARM_TORN && k > a->where) continue;
    bead_at(a, k, &x, &y, &z);
    int size = k == BEADS ? 3 : k > 8 ? 2 : k > 3 || slim ? 1 : 0;
    if (slim && k > 3 && k < BEADS) size = 2;
    if (a->state == ARM_SIGN || a->state == ARM_WAITS) x += (g_ticks & 2) ? 1800 : -1800;
    /* A piece is a block high over its foot. */
    int down = slim && !a->high ? 82000 : 62000;
    guard_model(f, MODEL_ROOT_BEAD, size * 2 + lit, x, guard.floor + y - down + 24000, z, a->yaw + k * 600, a->flash && fx_abs(k - a->where) < 2);
  }
  if (a->state == ARM_LIES){
    /* The seam: gold is where it can be hurt, and wider where it has been. */
    int cut = (ARM_TOUGH - a->tough) / 2;
    for (int k = 2; k < BEADS * 2 - 2; ++k){
      int x;
      int y;
      int z;
      int nx;
      int ny;
      int nz;
      bead_at(a, k / 2, &x, &y, &z);
      bead_at(a, k / 2 + 1, &nx, &ny, &nz);
      if (k & 1) x = (x + nx) / 2, y = (y + ny) / 2, z = (z + nz) / 2;
      int near = cut && fx_abs(k / 2 - a->where) < 2;
      int beat = fx_sin(g_ticks * 70 + k * 260 & ANGLE_MASK) >> 14;
      mob_spot(f, x, guard.floor + y + SEAM, z, 7 + beat / 2 + (near ? cut * 5 : 0), near ? 0xBEF : 0x4CF, near ? 7 : 5);
    }
  }
  if (a->state == ARM_WAITS && !a->high){
    /* Which way it will go: lights that run along the floor before it. */
    for (int i = 0; i < 4; ++i) for (int r = 5; r < 11; r += 2){
      int ahead = 130 + (i * 190 + a->time * 12) % 760;
      int side = a->turn > 0 ? 1 : -1;
      int at = a->yaw + side * ahead;
      sign_draw(f, MODEL_SIGN_ARROW, POSE_SIGN_ARROW_POINTS + 2 - ahead / 330, bulb_x + fx_cos(at & ANGLE_MASK) * r, bulb_z + fx_sin(at & ANGLE_MASK) * r, at + side * 1024);
    }
  }
}

/* What has been cut off, dark, and at the end sinking; and the light on its way. */
static void cuts_draw(struct Frame* f){
  int x;
  int y;
  int z;
  for (int i = 0; i < ARMS; ++i) if (stumps[i].time){
    int bright = guard_bright;
    int sink = fx_max(40 - stumps[i].time, 0) * 2200;
    int fallen = fx_min(STUMP_LIES - stumps[i].time, 10);
    guard_bright = 70;
    for (int k = stumps[i].arm.where + 1; k <= BEADS; ++k){
      bead_at(&stumps[i].arm, k, &x, &y, &z);
      guard_model(f, MODEL_ROOT_BEAD, (k == BEADS ? 3 : k > 8 ? 2 : k > 3 ? 1 : 0) * 2, x + fallen * 2600, guard.floor - 34000 - sink, z + fallen * 2600, stumps[i].arm.yaw + k * 600, 0);
    }
    guard_bright = bright;
  }
  if (!runs) return;
  for (int i = 0; i < 9; ++i){
    int t = runs - i;
    if (t < 0 || t > RUN_ARM + (runs_up ? RUN_UP : 0)) continue;
    if (t < RUN_ARM){
      bead_at(&ran, ran.where * (RUN_ARM - t) / RUN_ARM, &x, &y, &z);
      y += SEAM;
    } else {
      int up = (t - RUN_ARM) * 256 / RUN_UP;
      x = bulb_x + (bud_x - bulb_x) / 256 * up;
      z = bulb_z + (bud_z - bulb_z) / 256 * up;
      y = BLOCKS(1) + (bud_y - BLOCKS(1)) / 256 * up;
    }
    mob_spot(f, x, guard.floor + y, z, 90 - i * 8, i < 2 ? 0xFFF : 0x5DF, 8 - i / 2);
    f->spot[f->spots - 1].over = 1;                                    /* one sees it through her */
  }
}

/* ---- seeds ---- */

struct Seed {
  int time;                          /* 0: a free place */
  int whole;                         /* ticks it is on its way */
  int from_x;
  int from_y;
  int from_z;
  int to_x;
  int to_z;
  int back;                          /* it has been struck and flies home */
  int zone;                          /* where it will come down */
  int x;
  int y;                             /* over the floor */
  int z;
};
#define SEEDS 3
#define SEED_FLIES 70
#define SEED_BACK 24
static struct Seed seeds[SEEDS];
static int spat;

static void seed_new(int lead){
  int at = -1;
  for (int i = 0; i < SEEDS; ++i) if (!seeds[i].time) at = i;
  if (at < 0) return;
  struct Seed* s = &seeds[at];
  s->time = 1;
  s->whole = guard_ticks(SEED_FLIES);
  s->back = 0;
  s->from_x = bud_x + fx_mul(fx_cos(bud_yaw), 60000);
  s->from_y = bud_y;
  s->from_z = bud_z + fx_mul(fx_sin(bud_yaw), 60000);
  s->to_x = pl.x + pl.vx * lead;
  s->to_z = pl.z + pl.vz * lead;
  guard_inside(&s->to_x, &s->to_z, guard.wide - 20000);
  s->x = s->from_x;
  s->y = s->from_y;
  s->z = s->from_z;
  struct Zone* n = zone_new(ZONE_DISC, BLOW_SEED, s->to_x, s->to_z, s->whole, 5, 5, 7000);
  n->r = 108000;
  s->zone = zone_index(n);
  sound_at(SFX_PUFF_BURST, bud_x, guard.floor + bud_y, bud_z, 235);
}

static void seeds_tick(void){
  for (int i = 0; i < SEEDS; ++i){
    struct Seed* s = &seeds[i];
    if (!s->time){
      part_at(PART_SEED + i, guard.x, guard.floor, guard.z, PART_GONE);
      continue;
    }
    s->time += 1;
    int t = s->time * 4096 / s->whole;                                 /* 0 .. 4096 */
    if (s->back){
      s->to_x = bud_x;
      s->to_z = bud_z;
      s->x = s->from_x + fx_mul(s->to_x - s->from_x, t << 4);
      s->z = s->from_z + fx_mul(s->to_z - s->from_z, t << 4);
      s->y = s->from_y + fx_mul(bud_y - s->from_y, t << 4);
      spark(s->x, guard.floor + s->y, s->z, 0, 0, 0, 0x9FF, 18, 6);
    } else {
      int arc = fx_mul(t << 4, (4096 - t) << 4) * 14;                  /* 3.5 blocks over the straight way */
      s->x = s->from_x + fx_mul(s->to_x - s->from_x, t << 4);
      s->z = s->from_z + fx_mul(s->to_z - s->from_z, t << 4);
      s->y = fx_mul(s->from_y, (4096 - t) << 4) + arc;
      if (s->time & 1) spark(s->x, guard.floor + s->y, s->z, 0, 0, 0, 0x4AF, 14, 4);
    }
    part_at(PART_SEED + i, s->x, guard.floor + s->y - 40000, s->z, s->back ? PART_GONE : PART_BARE);
    if (s->time < s->whole) continue;
    s->time = 0;
    if (s->back){
      spark_burst(bud_x, guard.floor + bud_y, bud_z, 0x9FF, 40, 9000, 8);
      sound_at(SFX_COUNTER, bud_x, guard.floor + bud_y, bud_z, 250);
      sound_at(SFX_MOTH_CALL, bud_x, guard.floor + bud_y, bud_z, 235);
      guard_shake(24);
      guard.life = fx_max(guard.life - 30, guard.least);
      if (does != DOES_CHANGE && does != DOES_DROPS){
        drink_way = guard_angle(bulb_x, bulb_z);
        begin(DOES_DROPS);
      }
      continue;
    }
    spark_burst(s->x, guard.floor + 20000, s->z, 0x4AF, 24, 7000, 7);
    guard_dust(s->x, s->z, BLOCK_LOAM, 10);
    sound_at(SFX_BLAST, s->x, guard.floor, s->z, 160);
    guard_shake(10);
  }
}

/* ---- being struck ---- */

/* What is left of her at the end of this phase. */
static int least_life(void){ return guard.phase == 1 ? guard.most * SECOND / 100 : guard.phase == 2 ? guard.most * THIRD / 100 : 0; }

int root_hit(int which, int harm, int how){
  if (does == DOES_CHANGE) return -1;
  if (which >= PART_SEED){
    struct Seed* s = &seeds[which - PART_SEED];
    if (how == HOW_FIRE || how == HOW_FROST) return 0;
    /* Home it goes, if one looks at all towards her; else it bursts. */
    zones[s->zone].shape = 0;
    s->back = 1;
    s->time = 1;
    s->whole = SEED_BACK;
    s->from_x = s->x;
    s->from_y = s->y;
    s->from_z = s->z;
    spark_burst(s->x, guard.floor + s->y, s->z, 0xFFF, 18, 7000, 7);
    audio_effect(SFX_COUNTER, 230);
    fight_stop(5);
    guard_shake(8);
    return 0;
  }
  if (which >= PART_ARM){
    int hit = 0;
    for (int i = 0; i < ARMS; ++i) if (arms[i].state == ARM_LIES && g_ticks - arms[i].cut_at > 5){
      arms[i].cut_at = g_ticks;
      arms[i].tough -= how == HOW_HAMMER || harm > 11 ? 3 : 2;
      arms[i].flash = 5;
      arms[i].where = fx_min(3 + (which - PART_ARM) * 3, 8);
      hit = harm;
    }
    return hit;
  }
  if (which == PART_BUD && !bud_bare) return -1;
  if (which == PART_BULB && does != DOES_LIES) return -1;
  return harm;
}

/* ---- what she does, one by one ---- */

/* The bud keeps watch over the player from up there. */
static void bud_watches(int high){
  int a = guard_angle(bulb_x, bulb_z);
  int sway = fx_sin((g_ticks * 22) & ANGLE_MASK);
  bud_to_x = bulb_x + fx_mul(fx_cos((a + (sway >> 8)) & ANGLE_MASK), 236000);
  bud_to_z = bulb_z + fx_mul(fx_sin((a + (sway >> 8)) & ANGLE_MASK), 236000);
  bud_to_y = high + fx_sin((g_ticks * 31) & ANGLE_MASK) / 3;
  bud_pace = 4;
}

/* It lies before her on the floor. */
static void bud_lies(int pace){
  bud_to_x = bulb_x + fx_mul(fx_cos(drink_way), 340000);
  bud_to_z = bulb_z + fx_mul(fx_sin(drink_way), 340000);
  bud_to_y = 150000 + (fx_sin((g_ticks * 26) & ANGLE_MASK) >> 4);
  bud_pace = pace;
}

#define BUD_HIGH 285000              /* over the floor, when it watches */
#define LONG_DRINK 330
#define DOWN 22                      /* ticks in which the bud comes down */
#define SNAP 40                      /* ticks in which the petals tremble before they shut */

/* The last of the time in which the bud is open: it snaps. Returns 1 when that is over. */
static int bud_snaps(int left){
  if (left == SNAP){
    struct Zone* n = zone_new(ZONE_DISC, BLOW_SNAP, bud_x, bud_z, SNAP, 6, 6, 9000);
    n->r = 190000;
    sound_at(SFX_SPINDLE_EYE, bud_x, guard.floor + bud_y, bud_z, 230);
  }
  if (left < SNAP) bud_open_to = left & 4 ? 256 : 180;
  if (left == 0){
    bud_open_to = 0;
    bud_open = 90;
    bud_bare = 0;
    sound_at(SFX_THORN_CRASH, bud_x, guard.floor + bud_y, bud_z, 240);
    guard_shake(16);
  }
  return left <= 0;
}

/* Light runs in from the walls and into her. */
static void drinks(void){
  if (does_time % 9 == 0) for (int i = 0; i < 3; ++i){
    int a = drink_way + 1024 + i * 1024 + (does_time * 3 & 255);
    spark_fly(guard.x + fx_mul(fx_cos(a & ANGLE_MASK), guard.wide + FIX_ONE), guard.floor + 90000, guard.z + fx_mul(fx_sin(a & ANGLE_MASK), guard.wide + FIX_ONE), bulb_x, guard.floor + BLOCKS(3), bulb_z, 0x6E8, 46);
  }
  if (does_time % 50 == 20) sound_at(SFX_QUEEN_DRINK, bulb_x, guard.floor, bulb_z, 220);
}

static void part_bud(void){
  int x = bud_x + fx_mul(fx_cos(bud_yaw), 30000);
  int z = bud_z + fx_mul(fx_sin(bud_yaw), 30000);
  part_at(PART_BUD, x, guard.floor + bud_y - 120000, z, bud_bare ? PART_OPEN : does == DOES_CHANGE ? PART_GONE : PART_SHUT);
}

/* What comes next, in the first two phases. */
static void choose(void){
  struct Arm* a = arm_free();
  if (verse > 0){
    /* Between two openings she has her say. */
    static int says[4] = {DOES_ROOTS, DOES_SWEEP, DOES_ROOTS, DOES_SWEEP};
    verse -= 1;
    begin(says[verse] == DOES_SWEEP && !a ? DOES_ROOTS : says[verse]);
    return;
  }
  int n = guard_random(100);
  int what = guard.phase == 1 ? (n < 48 ? DOES_SLAM : n < 78 ? DOES_ROOTS : DOES_SWEEP) : n < 40 ? DOES_SPIT : n < 60 ? DOES_SLAM : n < 82 ? DOES_ROOTS : DOES_SWEEP;
  /* The first three things she shows one after the other. */
  static int first[3] = {DOES_SLAM, DOES_ROOTS, DOES_SWEEP};
  if (guard.phase == 1 && shown_first < 3) what = first[shown_first++];
  else if (guard.phase == 2 && shown_first < 4){
    what = DOES_SPIT;
    shown_first = 4;
  } else if (what == last_does) what = what == DOES_SLAM ? DOES_ROOTS : DOES_SLAM;
  if ((what == DOES_SLAM || what == DOES_SWEEP) && !a) what = DOES_ROOTS;
  begin(what);
}

/* A tick of the first two phases. */
static void rooted(void){
  int hurry = guard.phase == 2;
  /* The light has reached her: she lets go of whatever she is doing, and drinks. */
  if (opens && --opens == 0 && does != DOES_DRINK && does != DOES_DROPS){
    torn = 0;
    drink_way = guard_angle(bulb_x, bulb_z);
    lets_go();
    arms_leave();
    for (int i = 0; i < SEEDS; ++i) if (!seeds[i].back) seeds[i].time = 0;
    begin(DOES_DRINK);
  }
  if (does != DOES_DRINK && does != DOES_DROPS){
    bud_watches(BUD_HIGH + (hurry ? 80000 : 0));
    bud_open_to = 0;
  }
  bulb_pose = POSE_ROOT_BULB_BREATHE + (fx_sin((g_ticks * 24) & ANGLE_MASK) + FIX_ONE) * 3 / (2 * FIX_ONE + 1);
  switch (does){
  case DOES_REST:
    if (rest > 0) rest -= 1;
    else choose();
    break;
  case DOES_SLAM:
    if (does_time == 1) slam(arm_free());
    /* In the second phase roots come while it aims. */
    if (hurry && does_time == 30) fan(3, 460, guard_ticks(56), 0);
    if (does_time > 95){
      begin(DOES_REST);
      rest = hurry ? 70 : 90;
    }
    break;
  case DOES_ROOTS:
    if (does_time == 1) fan(hurry ? 5 : 3, 430, guard_ticks(54), 0);
    if (does_time == 48) fan(hurry ? 5 : 4, 430, guard_ticks(54), 1);
    if (does_time == 96 && (hurry || guard.life < guard.most * 80 / 100)) fan(5, 430, guard_ticks(52), 0);
    if (does_time > 150){
      begin(DOES_REST);
      rest = 40;
    }
    break;
  case DOES_SWEEP:
    if (does_time == 1){
      int side = guard_random(2) ? 1 : -1;
      swing(arm_free(), side, 0, 0);
      last_side = side;
    }
    /* Then one that goes over the heads: whoever jumps now jumps into it. */
    if (hurry && does_time == 64 && arm_free()) swing(arm_free(), -last_side, 1, 0);
    if (does_time > (hurry ? 190 : 150)){
      begin(DOES_REST);
      rest = 40;
    }
    break;
  case DOES_SPIT:
    if (does_time == 1){
      spat = 0;
      sound_at(SFX_PUFF_AIR, bud_x, guard.floor + bud_y, bud_z, 240);
    }
    /* It leans back and swells, and one sees the gold in it. */
    bud_to_y = BUD_HIGH + 40000;
    bud_to_x -= fx_mul(fx_cos(bud_yaw), 90000);
    bud_to_z -= fx_mul(fx_sin(bud_yaw), 90000);
    bud_open_to = 90;
    if (does_time >= 44 && (does_time - 44) % 44 == 0 && spat < 3){
      bud_open = 200;
      bud_x += fx_mul(fx_cos(bud_yaw), 60000);
      bud_z += fx_mul(fx_sin(bud_yaw), 60000);
      seed_new(spat == 0 ? 0 : 20);
      spat += 1;
    }
    if (does_time > 44 * 3 + SEED_FLIES + 20){
      begin(DOES_REST);
      rest = 30;
    }
    break;
  case DOES_DRINK:
    bud_lies(3);
    if (does_time < DOWN) break;
    if (does_time == DOWN){
      bud_open_to = 256;
      bud_bare = 1;
      sound_at(SFX_LISTENER_GLANCE, bud_x, guard.floor + bud_y, bud_z, 160);
    }
    if (guard_full()) does_time = fx_max(does_time, DOWN + LONG_DRINK - SNAP - 1);
    if (does_time < DOWN + LONG_DRINK - SNAP) drinks();
    if (bud_snaps(DOWN + LONG_DRINK - does_time)){
      verse = 4;
      begin(DOES_REST);
      rest = 60;
    }
    break;
  case DOES_DROPS:
    bud_lies(3);
    if (does_time == 1) arms_leave();
    if (does_time == 16){
      guard_dust(bud_x, bud_z, BLOCK_LOAM, 30);
      sound_at(SFX_CLOD_SLAM, bud_x, guard.floor, bud_z, 255);
      guard_shake(34);
      bud_open = 256;
      bud_open_to = 256;
      bud_bare = 1;
    }
    if (guard_full()) does_time = fx_max(does_time, 16 + LONG_DRINK - SNAP - 1);
    if (does_time > 16 && bud_snaps(16 + LONG_DRINK - does_time)){
      verse = 4;
      begin(DOES_REST);
      rest = 60;
      torn = 0;
    }
    break;
  }
}

/* She pulls herself together: a cry, light in every vein, and whoever stands close is blown back. */
#define CHANGE 170
static void changes(void){
  bud_open_to = does_time > 30 && does_time < 120 ? 256 : 0;
  bud_bare = 0;
  bud_watches(BUD_HIGH + 90000);
  if (does_time == 1){
    arms_leave();
    zones_clear();
    for (int i = 0; i < LINES; ++i) lines[i].time = 0;
    for (int i = 0; i < SEEDS; ++i) seeds[i].time = 0;
    hall_light(guard.phase == 1 ? 0xFFC070 : 0x90B8A0);
    bulb_shake = 60;
  }
  if (does_time == 40){
    sound_at(SFX_MOTH_CALL, bud_x, guard.floor + bud_y, bud_z, 255);
    audio_effect(SFX_BLAST, 150);
    guard_shake(70);
    for (int i = 0; i < 40; ++i) spark(bulb_x, guard.floor + FIX_ONE, bulb_z, fx_mul(fx_cos(i * 102), 15000), 500, fx_mul(fx_sin(i * 102), 15000), 0x6E8, 40, 7);
    if (guard_far(bulb_x, bulb_z) < BLOCKS(6)){
      int a = guard_angle(bulb_x, bulb_z);
      pl.vx = fx_mul(fx_cos(a), 9000);
      pl.vz = fx_mul(fx_sin(a), 9000);
      pl.vy = 2600;
      pl.ground = 0;
    }
  }
  if (guard.phase == 2 && does_time > 90){
    /* Into the ground. */
    if (does_time == 91) sound_at(SFX_GNAWER_BREAK, bulb_x, guard.floor, bulb_z, 255);
    bulb_y = fx_max(bulb_y - 6400, -BULB_DEEP);
    guard_dust(bulb_x + guard_random(BLOCKS(4)) - BLOCKS(2), bulb_z + guard_random(BLOCKS(4)) - BLOCKS(2), BLOCK_LOAM, 4);
    bud_to_y = bulb_y;
    bud_to_x = bulb_x;
    bud_to_z = bulb_z;
  }
  if (does_time < CHANGE) return;
  guard_phase(guard.phase + 1);
  torn = 0;
  opens = 0;
  verse = 0;
  rest = 20;
  breaches = 0;
  begin(guard.phase == 3 ? DOES_HUNT : DOES_REST);
  guard_music(MUSIC_SAND_GUARD_SURFACE, (1 << guard.phase) - 1);
}

/* ---- the third phase: she hunts ---- */

#define HUNTS 150                    /* ticks at most until she breaks out */
#define FLIGHT 34                    /* ticks from breaking out to coming down */
static void hunts(void){
  switch (does){
  case DOES_HUNT: {
    int a = guard_angle(bulb_x, bulb_z);
    int far = guard_far(bulb_x, bulb_z);
    int fast = 5200 + fx_min(does_time, HUNTS) * 26;
    bulb_y = -BULB_DEEP;
    bud_bare = 0;
    bud_open_to = 0;
    if (does_time > 10){
      hunt_yaw = guard_turn(hunt_yaw, a, 60 + fx_min(does_time, HUNTS));
      if (far > 16000){
        bulb_x += fx_mul(fx_cos(hunt_yaw), fx_min(fast, far));
        bulb_z += fx_mul(fx_sin(hunt_yaw), fx_min(fast, far));
      }
      guard_inside(&bulb_x, &bulb_z, guard.wide - 40000);
    } else hunt_yaw = a;
    if (g_ticks % 3 == 0) guard_dust(bulb_x + guard_random(60000) - 30000, bulb_z + guard_random(60000) - 30000, slab_under(bulb_x, bulb_z) >= 0 ? BLOCK_CRYSTAL_GREEN : BLOCK_LOAM, 4);
    if (does_time % 20 == 0) sound_at(SFX_GNAWER_NEAR, bulb_x, guard.floor, bulb_z, 240);
    /* After an opening she stays below for a while, and roots break out before her. */
    if (verse > 0 && does_time % 70 == 50){
      verse -= 1;
      for (int i = -1; i < 2; ++i) line_new(bulb_x, bulb_z, a + i * 420, guard_ticks(52), 60000);
      sound_at(SFX_ROOT_GROW, bulb_x, guard.floor, bulb_z, 230);
    }
    if (verse == 0 && ((far < 60000 && does_time > 70) || does_time > HUNTS)){
      begin(DOES_BREACH);
      bumped = slab_under(bulb_x, bulb_z);
      struct Zone* n = zone_new(ZONE_DISC, BLOW_BREACH, bulb_x, bulb_z, guard_ticks(38), 10, 7, 10000);
      n->r = 184000;
      if (bumped >= 0) n->harm = 0;
      sound_at(SFX_CLOD_RISE, bulb_x, guard.floor, bulb_z, 255);
    }
    break;
  }
  case DOES_BREACH: {
    int t = does_time - guard_ticks(38);
    if (t < 0){
      guard_shake(7);
      if (does_time % 4 == 0) guard_dust(bulb_x + guard_random(180000) - 90000, bulb_z + guard_random(180000) - 90000, bumped >= 0 ? BLOCK_CRYSTAL_GREEN : BLOCK_LOAM, 4);
      break;
    }
    if (t == 0){
      if (bumped >= 0){
        slab_breaks(bumped);
        audio_effect(SFX_BRITTLE_BREAK, 255);
        spark_burst(bulb_x, guard.floor + 20000, bulb_z, 0x6E8, 60, 9000, 8);
      }
      for (int i = 0; i < 8; ++i) guard_dust(bulb_x + guard_random(220000) - 110000, bulb_z + guard_random(220000) - 110000, BLOCK_LOAM, 5);
      sound_at(SFX_GNAWER_BREAK, bulb_x, guard.floor, bulb_z, 255);
      guard_shake(50);
      bulb_y = -BLOCKS(5);
      rises = 64000;
      bud_x = bulb_x;
      bud_z = bulb_z;
      bud_y = 0;
      if (bumped < 0){
        /* The wave runs out when she comes down: that she is in the air is its sign. */
        struct Zone* n = zone_new(ZONE_RING, BLOW_RING, bulb_x, bulb_z, FLIGHT, 90, 5, 6000);
        n->r0 = 140000;
        n->speed = 9200;
        n->r = BLOCKS(24);
        n->half = 26000;
        n->high = 30000;
        n->shown = 0;
      }
    }
    /* Up into the air, and down on her foot. */
    bulb_y += rises;
    rises -= 3300;
    bud_open_to = 256;
    if (t < FLIGHT) break;
    bulb_y = 0;
    guard_shake(44);
    sound_at(SFX_CLOD_SLAM, bulb_x, guard.floor, bulb_z, 255);
    breaches += 1;
    if (bumped < 0) ring_time = 1;
    lies_for = bumped >= 0 ? 300 : 190;
    bulb_yaw = guard_angle(bulb_x, bulb_z);
    begin(DOES_LIES);
    break;
  }
  case DOES_LIES:
    bulb_pose = POSE_ROOT_BULB_SPLIT;
    /* Every second time roots break out all round before she goes; not when she is dazed. */
    if (bumped < 0 && does_time == lies_for - 46 && (breaches & 1) == 0){
      int a = guard_angle(bulb_x, bulb_z);
      for (int i = 0; i < 7; ++i) line_new(bulb_x, bulb_z, a + i * ANGLE_COUNT / 7, guard_ticks(46), 170000);
    }
    if (guard_full()) verse = 5;
    if (does_time > lies_for || (guard_full() && does_time < lies_for - 46)) begin(DOES_SINK);
    break;
  case DOES_SINK:
    bulb_pose = POSE_ROOT_BULB_BREATHE;
    bulb_y -= 11000;
    guard_dust(bulb_x + guard_random(BLOCKS(4)) - BLOCKS(2), bulb_z + guard_random(BLOCKS(4)) - BLOCKS(2), BLOCK_LOAM, 4);
    if (bulb_y > -BULB_DEEP) break;
    begin(DOES_HUNT);
    break;
  }
  /* The bud hangs beside her, spent. */
  if (does == DOES_LIES){
    int a = guard_angle(bulb_x, bulb_z) + 700;
    bud_to_x = bulb_x + fx_mul(fx_cos(a & ANGLE_MASK), 260000);
    bud_to_z = bulb_z + fx_mul(fx_sin(a & ANGLE_MASK), 260000);
    bud_to_y = bumped >= 0 ? 170000 : 250000;
    bud_pace = 4;
    bud_open_to = bumped >= 0 ? 256 : 120;
  } else {
    bud_to_x = bulb_x;
    bud_to_z = bulb_z;
    bud_to_y = does == DOES_BREACH ? bulb_y + BLOCKS(6) + 20000 : -BULB_DEEP;
    bud_pace = 2;
  }
}

/* ---- together ---- */

void root_wakes(void){
  for (int i = 0; i < LINES; ++i) lines[i].time = 0;
  for (int i = 0; i < ARMS; ++i) arms[i].state = ARM_GONE;
  for (int i = 0; i < SEEDS; ++i) seeds[i].time = 0;
  bulb_x = guard.x;
  bulb_z = guard.z;
  bulb_y = -BULB_DEEP;
  bulb_pose = POSE_ROOT_BULB_DIM;
  bulb_shake = 0;
  bulb_yaw = 0;
  bud_x = guard.x;
  bud_y = -BULB_DEEP;
  bud_z = guard.z;
  bud_yaw = 0;
  bud_open = 0;
  bud_open_to = 0;
  bud_bare = 0;
  bud_pace = 3;
  torn = 0;
  opens = 0;
  verse = 0;
  runs = 0;
  for (int i = 0; i < ARMS; ++i) stumps[i].time = 0;
  shown_first = 0;
  last_does = 0;
  ring_time = 0;
  begin(DOES_REST);
  rest = 50;
  guard_flesh(BLOCK_ROOT, SFX_HIT);
  guard_hue = HUE_WHITE;
  guard_bright = 160;
}

/* The bud and the neck follow. */
static void body_tick(void){
  bud_x += (bud_to_x - bud_x) >> bud_pace;
  bud_y += (bud_to_y - bud_y) >> bud_pace;
  bud_z += (bud_to_z - bud_z) >> bud_pace;
  bud_yaw = guard_turn(bud_yaw, guard_angle(bud_x, bud_z), does == DOES_DRINK || does == DOES_DROPS ? 12 : 60);
  bud_open = guard_near(bud_open, bud_open_to, 11);
  if (bulb_shake > 0) bulb_shake -= 1;
  if (runs && ++runs > RUN_ARM + RUN_UP + 10) runs = 0;
  for (int i = 0; i < ARMS; ++i) if (stumps[i].time > 0) stumps[i].time -= 1;
  if (ring_time && ++ring_time > 90) ring_time = 0;
  /* Nobody walks through her, nor into the bud. */
  if (bud_y > -FIX_ONE && bud_y < BLOCKS(3) && pl.y < guard.floor + BLOCKS(4)) guard_stands(bud_x, bud_z, 104000);
  if (bulb_y < -BLOCKS(3) || pl.lost) return;
  if (pl.y < guard.floor + bulb_y + BLOCKS(4)) guard_stands(bulb_x, bulb_z, BULB_WIDE);
}

/* She comes up where the heart has stood. */
static void comes(void){
  int t = guard.time;
  if (t == 70) sound_at(SFX_GNAWER_FAR, guard.x, guard.floor, guard.z, 255);
  if (t > 70 && t < 170){
    guard_shake(12 + t / 8);
    if (t % 3 == 0) guard_dust(guard.x + guard_random(BLOCKS(5)) - BLOCKS(5) / 2, guard.z + guard_random(BLOCKS(5)) - BLOCKS(5) / 2, BLOCK_LOAM, 6);
    if (t % 24 == 0) sound_at(SFX_ROOT_GROW, guard.x, guard.floor, guard.z, 255);
  }
  if (t > 84) bulb_y = fx_min(bulb_y + 4700, 0);
  bulb_pose = t < 176 ? POSE_ROOT_BULB_DIM : POSE_ROOT_BULB_BREATHE;
  if (t == 120) sound_at(SFX_CLOD_RISE, guard.x, guard.floor, guard.z, 255);
  if (t < 140){
    bud_to_x = guard.x;
    bud_to_z = guard.z;
    bud_to_y = bulb_y;
  } else bud_watches(BUD_HIGH);
  if (t == 176){
    hall_light(0xC8FFB0);
    hall_air(0x0C2010, 120);
  }
  if (t == 186){
    bud_open_to = 256;
    sound_at(SFX_MOTH_CALL, bud_x, guard.floor + bud_y, bud_z, 255);
    guard_music(MUSIC_SAND_GUARD_SURFACE, 1);
    guard_shake(56);
    bulb_shake = 40;
  }
  if (t == 222) bud_open_to = 0;
}

void root_tick(void){
  if (guard.stage == GS_WAKES){
    comes();
    body_tick();
    return;
  }
  guard_part(PART_BULB, 150000, BLOCKS(4));
  guard_part(PART_BUD, 82000, 250000);
  for (int i = 0; i < 3; ++i){
    guard_part(PART_ARM + i, 78000, 76000);
    guard_part(PART_SEED + i, 46000, 80000);
    part_at(PART_ARM + i, guard.x, guard.floor, guard.z, PART_GONE);
  }
  does_time += 1;
  guard.least = least_life();
  if (does == DOES_CHANGE) changes();
  else if (guard.phase < 3 && guard.life <= guard.least) begin(DOES_CHANGE);
  else if (guard.phase < 3) rooted();
  else hunts();
  body_tick();
  for (int i = 0; i < ARMS; ++i) arm_tick(&arms[i], 1);
  lines_tick();
  seeds_tick();
  part_bud();
  part_at(PART_BULB, bulb_x, guard.floor + bulb_y, bulb_z, bulb_y < -BLOCKS(2) ? PART_GONE : does == DOES_LIES ? PART_OPEN : PART_SHUT);
}

/* She opens once more, as wide as she can, and gives back all the light she has drunk; then she is
 * dry wood, and sinks into the earth. */
void root_falls(void){
  int t = guard.time;
  guard.from_x = bulb_x;
  guard.from_z = bulb_z;
  if (t == 1){
    for (int i = 0; i < LINES; ++i) lines[i].time = 0;
    for (int i = 0; i < SEEDS; ++i) seeds[i].time = 0;
    arms_leave();
    does = DOES_REST;
    bulb_shake = 90;
    bulb_pose = POSE_ROOT_BULB_SPLIT;
    hall_light(0xFFF0A0);
    hall_air(0x504818, 150);
  }
  for (int i = 0; i < ARMS; ++i) arm_tick(&arms[i], 0);
  if (t < 200) guard_makes_room(bulb_x, bulb_z, BLOCKS(7));
  bulb_y = t < 330 ? guard_near(bulb_y, 0, 6000) : bulb_y - 2600;
  if (t < 250){
    bud_to_x = bulb_x;
    bud_to_z = bulb_z;
    bud_to_y = BLOCKS(8) + 30000;
    bud_pace = 5;
    bud_open_to = t < 60 ? 60 : 256;
    if (t == 60) sound_at(SFX_LISTENER_ECHO, bulb_x, guard.floor + BLOCKS(6), bulb_z, 255);
    if (t < 60) guard_shake(14);
    if (t > 60 && t % 4 == 0){
      int a = guard_random(ANGLE_COUNT);
      int far = guard_random(guard.wide);
      spark_fly(bud_x, guard.floor + bud_y, bud_z, guard.x + fx_mul(fx_cos(a), far), guard.floor + guard_random(BLOCKS(9)), guard.z + fx_mul(fx_sin(a), far), guard_random(3) ? 0x7DF : 0x6E8, 70);
    }
    if (t > 80 && t % 5 == 0){
      /* Petals fall. */
      int a = guard_random(ANGLE_COUNT);
      spark(bud_x + fx_mul(fx_cos(a), 90000), guard.floor + bud_y, bud_z + fx_mul(fx_sin(a), 90000), fx_mul(fx_cos(a), 1500), -900, fx_mul(fx_sin(a), 1500), 0x43B, 150, 2);
    }
  } else {
    bud_to_y = fx_max(bulb_y + 200000, -BULB_DEEP);
    bud_to_x = bulb_x + fx_mul(fx_cos(bud_yaw), 230000);
    bud_to_z = bulb_z + fx_mul(fx_sin(bud_yaw), 230000);
    bud_pace = 6;
    bulb_pose = POSE_ROOT_BULB_DRY;
    if (t == 250) sound_at(SFX_BREAK_WOOD, bulb_x, guard.floor, bulb_z, 230);
    if (t > 330 && t % 3 == 0) guard_dust(bulb_x + guard_random(BLOCKS(5)) - BLOCKS(5) / 2, bulb_z + guard_random(BLOCKS(5)) - BLOCKS(5) / 2, BLOCK_LOAM, 3);
  }
  does_time += 1;
  body_tick();
}

void root_shift(int dx, int dz){
  bulb_x -= dx;
  bulb_z -= dz;
  bud_x -= dx;
  bud_z -= dz;
  bud_to_x -= dx;
  bud_to_z -= dz;
  for (int i = 0; i < LINES; ++i){
    lines[i].x -= dx;
    lines[i].z -= dz;
  }
  for (int i = 0; i < SEEDS; ++i){
    struct Seed* s = &seeds[i];
    s->x -= dx;
    s->z -= dz;
    s->from_x -= dx;
    s->from_z -= dz;
    s->to_x -= dx;
    s->to_z -= dz;
  }
}

/* ---- the picture ---- */

#define NECK 9
void root_draw(struct Frame* f){
  int shake = bulb_shake || (does == DOES_BREACH && bulb_y > -BULB_DEEP) ? ((g_ticks & 2) ? 2600 : -2600) : 0;
  if (bulb_y > -BULB_DEEP + 9000) guard_model(f, MODEL_ROOT_BULB, bulb_pose, bulb_x + shake, guard.floor + bulb_y, bulb_z - shake / 2, bulb_yaw, part_flash(PART_BULB) > 2 ? 2 : 0);
  /* The neck: from the crown of the bulb up and over to the bud. */
  if (bud_y > -BLOCKS(2) && !(does == DOES_HUNT && guard.stage == GS_FIGHTS)){
    int from_y = bulb_y + 320000;
    int back_x = bud_x - fx_mul(fx_cos(bud_yaw), 70000);
    int back_z = bud_z - fx_mul(fx_sin(bud_yaw), 70000);
    int over = fx_max(from_y + BLOCKS(3), bud_y + 90000);
    int dry = bulb_pose == POSE_ROOT_BULB_DRY;
    for (int i = 0; i < NECK; ++i){
      int t = (i + 1) * 256 / (NECK + 1);
      int u = 256 - t;
      /* A bow with its highest point in the middle. */
      int a = u * u >> 8;
      int b = 2 * t * u >> 8;
      int c = t * t >> 8;
      int mx = bulb_x + (back_x - bulb_x) / 3;
      int mz = bulb_z + (back_z - bulb_z) / 3;
      int x = bulb_x + ((mx - bulb_x) >> 8) * b + ((back_x - bulb_x) >> 8) * c;
      int z = bulb_z + ((mz - bulb_z) >> 8) * b + ((back_z - bulb_z) >> 8) * c;
      int y = (from_y >> 8) * a + (over >> 8) * b + (bud_y >> 8) * c;
      if (y > -FIX_ONE) guard_model(f, MODEL_ROOT_BEAD, (i < 4 ? 0 : 2) + (!dry && (does == DOES_DRINK && ((g_ticks / 5 + i) & 3) == 0)), x + shake, guard.floor + y - 62000, z, i * 900, 0);
    }
    int pose = bud_open < 30 ? POSE_ROOT_BUD_SHUT : bud_open < 90 ? POSE_ROOT_BUD_OPENS : bud_open < 160 ? POSE_ROOT_BUD_OPENS + 1 : bud_open < 230 ? POSE_ROOT_BUD_OPENS + 2 : POSE_ROOT_BUD_OPEN + (g_ticks / 12 & 1);
    if (dry) pose = POSE_ROOT_BUD_WILT + (guard.time > 280);
    guard_model(f, MODEL_ROOT_BUD, pose, bud_x, guard.floor + bud_y - 180000, bud_z, bud_yaw, part_flash(PART_BUD) > 2 ? 2 : 0);
    if (bud_bare && f->spots < SPOTS_MAX - 60) mob_spot(f, bud_x + fx_mul(fx_cos(bud_yaw), 60000), guard.floor + bud_y, bud_z + fx_mul(fx_sin(bud_yaw), 60000), 58 + (fx_sin(g_ticks * 60 & ANGLE_MASK) >> 13), 0x5DF, 5);
  }
  for (int i = 0; i < ARMS; ++i) arm_draw(f, &arms[i]);
  cuts_draw(f);
  lines_draw(f);
  for (int i = 0; i < SEEDS; ++i) if (seeds[i].time){
    guard_model(f, MODEL_ROOT_POD, g_ticks / 5 % 3, seeds[i].x, guard.floor + seeds[i].y - 56000, seeds[i].z, g_ticks * 90, seeds[i].back);
    mob_spot(f, seeds[i].x, guard.floor + seeds[i].y, seeds[i].z, 20, 0x3AF, 3);
  }
  if (does == DOES_HUNT && guard.stage == GS_FIGHTS){
    /* The ridge that runs: thorns that just break the ground, and light under them. */
    for (int i = 0; i < 7; ++i){
      int back = i * 52000;
      int off = (i & 1 ? 20000 : -20000) + (fx_sin((g_ticks * 160 + i * 700) & ANGLE_MASK) >> 3);
      guard_model(f, MODEL_ROOT_THORN, i < 3 ? 1 : 0, bulb_x - fx_mul(fx_cos(hunt_yaw), back) - fx_mul(fx_sin(hunt_yaw), off), guard.floor - i * 1500, bulb_z - fx_mul(fx_sin(hunt_yaw), back) + fx_mul(fx_cos(hunt_yaw), off), g_ticks * 60 + i * 900, 0);
    }
    mob_spot(f, bulb_x, guard.floor + 16000, bulb_z, 44, 0x5E7, 5);
  }
  if (ring_time > 2){
    /* The wave that runs out over the floor when she has come down. */
    int r = 140000 + 9200 * (ring_time - 2);
    for (int i = 0; i < 52; ++i){
      int a = i * 79 & ANGLE_MASK;
      int x = bulb_x + fx_mul(fx_cos(a), r);
      int z = bulb_z + fx_mul(fx_sin(a), r);
      if (guard_out(x, z) > guard.wide) continue;
      mob_spot(f, x, guard.floor + 9000, z, 7, 0x8FC, 7);
      mob_spot(f, x, guard.floor + 24000, z, 4, 0x6E8, 5);
    }
  }
}

/* ---- for tests ---- */

void root_advice(struct Advice* a){
  a->near = 150000;
  if (bud_bare){
    a->go = 1;
    a->x = bud_x + fx_mul(fx_cos(bud_yaw), 150000);
    a->z = bud_z + fx_mul(fx_sin(bud_yaw), 150000);
    a->near = 50000;
    return;
  }
  if (guard.phase < 3) return;
  if (does != DOES_HUNT && does != DOES_BREACH) return;
  int best = BLOCKS(40);
  for (int i = 0; i < SLABS; ++i){
    int sx;
    int sz;
    slab_at(i, &sx, &sz);
    int far = guard_far(guard.x + BLOCKS(sx), guard.z + BLOCKS(sz));
    if (hall_get(sx, -1, sz) != BLOCK_CRYSTAL_GREEN || far >= best) continue;
    best = far;
    a->go = 1;
    a->near = 30000;
    a->x = guard.x + BLOCKS(sx);
    a->z = guard.z + BLOCKS(sz);
  }
}
