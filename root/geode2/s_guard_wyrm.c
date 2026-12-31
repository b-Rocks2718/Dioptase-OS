/* The Tidewyrm, guardian of the blue heart (s_guard.h).
 *
 * Its hall fills and empties. On the ground it is slow and strong, in the water it is fast; and
 * when the water leaves faster than it can follow it lies there on its back, and that is the time
 * to strike. Four stacks of stone stand in the hall: at low tide one hides behind them, at high
 * tide one stands on them, for they are just as high as the water.
 *
 * 1. The tide comes and goes by itself. It bites and cannot get its teeth out of the floor for a
 *    while, it spits, it runs through the hall from wall to wall and against it.
 * 2. It keeps the water in. Three mouths in the wall pour; the lamp in the top of a stack is red as
 *    long as the one beside it does, and goes blue under one's foot. When all three are shut the
 *    sea falls out of the hall.
 * 3. There is no water left but what it throws: a wave as high as a wall runs through the hall, and
 *    one stands behind a stone, or behind two blocks that one has just put there. It rides on it,
 *    and lies on the other side. */
#include "s_guard.h"

#define BLOW_BITE 0
#define BLOW_JET 1
#define BLOW_RUSH 2
#define BLOW_LEAP 3
#define BLOW_SNATCH 4
#define BLOW_CRUSH 5
#define BLOW_WAVE 6

#define SECOND 66
#define THIRD 34
#define PART_HEAD 0
#define PART_BODY 1                  /* .. 5 */
#define BODY_PARTS 5
#define BLOCKS(n) ((n) << FIX_SHIFT)
#define DEEP 4                       /* blocks of water at high tide; the stacks are as high */

/* ---- its body: it goes where the head has been ---- */

#define PIECES 12
#define TRAIL 256
#define TRAIL_STEP 16384             /* from one place to the next */
#define PIECE_LONG 80000
#define NECK_LONG 118000
static int trail[768];               /* TRAIL places, three numbers each */
static int verse;                    /* so often it only spits before it does again what leaves it open */
static int trail_end;                /* the newest */
static int head_x;
static int head_y;                   /* the middle, over the floor */
static int head_z;
static int head_yaw;
static int snout_x;                  /* where the head is drawn: it can shoot forward from the neck */
static int snout_y;
static int snout_z;
static int jaws;                     /* 0 shut .. 256 */
static int jaws_to;
static int belly;                    /* it lies on its back */
static int glows;                    /* light runs along its side: something is coming */
static int bare;                     /* PART_*: how the head can be struck */
static int body_bare;

static void trail_put(int x, int y, int z){
  trail_end = (trail_end + 1) % TRAIL;
  trail[trail_end * 3] = x;
  trail[trail_end * 3 + 1] = y;
  trail[trail_end * 3 + 2] = z;
}

/* A place on its way, so far behind the head. */
static void behind(int far, int* x, int* y, int* z){
  int k = far / TRAIL_STEP;
  int part = far % TRAIL_STEP;
  int a = ((trail_end - k) % TRAIL + TRAIL) % TRAIL * 3;
  int b = ((trail_end - k - 1) % TRAIL + TRAIL) % TRAIL * 3;
  *x = trail[a] + (trail[b] - trail[a]) / 128 * (part >> 7);
  *y = trail[a + 1] + (trail[b + 1] - trail[a + 1]) / 128 * (part >> 7);
  *z = trail[a + 2] + (trail[b + 2] - trail[a + 2]) / 128 * (part >> 7);
}

/* The head goes to a place at once; the way there becomes part of the trail. */
static void head_to(int x, int y, int z){
  for (int i = 0; i < 24; ++i){
    int dx = x - trail[trail_end * 3];
    int dy = y - trail[trail_end * 3 + 1];
    int dz = z - trail[trail_end * 3 + 2];
    int far = fx_hypot(fx_hypot(dx, dz), dy);
    if (far < TRAIL_STEP) break;
    int part = fx_div(TRAIL_STEP, far);
    trail_put(trail[trail_end * 3] + fx_mul(dx, part), trail[trail_end * 3 + 1] + fx_mul(dy, part), trail[trail_end * 3 + 2] + fx_mul(dz, part));
  }
  head_x = x;
  head_y = y;
  head_z = z;
}

/* It goes on along its heading. */
static void goes(int speed, int to_y){
  int y = head_y + ((to_y - head_y) >> 4);
  head_to(head_x + fx_mul(fx_cos(head_yaw), speed), y, head_z + fx_mul(fx_sin(head_yaw), speed));
}

/* Round the hall along the wall, outside the stacks. */
static int turns = 1;                /* which way round */
static int ring_wide(void){ return guard.wide - 100000; }
static void round_the_hall(int speed, int to_y){
  int a = guard_way(head_x, head_z) + turns * 420;
  int x = guard.x + fx_mul(fx_cos(a & ANGLE_MASK), ring_wide());
  int z = guard.z + fx_mul(fx_sin(a & ANGLE_MASK), ring_wide());
  int to = fx_atan2((z - head_z) >> 4, (x - head_x) >> 4) & ANGLE_MASK;
  head_yaw = guard_turn(head_yaw, to, 40 + (speed >> 7));
  goes(speed, to_y);
}

/* ---- the hall: stacks, mouths, water ---- */

#define STACKS 4
#define STACK_WIDE 5                 /* the square of the radius of its top, in blocks, */
#define STEM_WIDE 0                  /* and that of what it stands on */
#define MOUTHS 3
static int broken[STACKS];           /* so many of its layers are gone */
static int lit[STACKS];              /* 1: its lamp is red and wants a foot; 2: it has gone blue */
static void stack_at(int i, int* dx, int* dz){
  int far = guard.wide * 9 / 16 >> FIX_SHIFT;
  int off = (far * 181 + 128) >> 8;
  *dx = i & 1 ? off : -off;
  *dz = i & 2 ? off : -off;
}

void wyrm_floor(int dx, int dz, int* type){
  unsigned h = (unsigned)(dx * 374761393 + dz * 668265263);
  h = (h ^ h >> 13) * 1274126177u;
  int n = (int)(h >> 24);
  int flat = dx * dx + dz * dz;
  *type = flat < 6 ? BLOCK_CORAL_BLUE : n < 26 ? BLOCK_CORAL_VIOLET : n < 60 ? BLOCK_GRAVEL : BLOCK_SEABED;
}

/* A layer of a stack comes or goes. */
static void stack_layer(int i, int dy, int there){
  int sx;
  int sz;
  stack_at(i, &sx, &sz);
  for (int dz = -2; dz <= 2; ++dz) for (int dx = -2; dx <= 2; ++dx){
    /* A table of coral: a wide top on a slim stem, so that one sees through under it. */
    if (dx * dx + dz * dz > (dy == DEEP - 1 ? STACK_WIDE : STEM_WIDE)) continue;
    if (there) hall_build(sx + dx, dy, sz + dz, dy == DEEP - 1 && !dx && !dz ? BLOCK_LAMP_BLUE : dy == DEEP - 1 ? BLOCK_CORAL_BLUE : BLOCK_TIDESTONE);
    else hall_build(sx + dx, dy, sz + dz, BLOCK_AIR);
  }
}

static int tide;                     /* layers of water that are there */
static int tide_to;
static int tide_done;                /* columns of the layer that is on its way */
static int tide_fast;                /* columns in a tick */
static short order[1800];            /* the columns of the hall, dx and dz, from the wall to the middle */
static int columns;

static void order_columns(void){
  columns = 0;
  for (int k = guard.r; k >= 0; --k) for (int dz = -k; dz <= k; ++dz) for (int dx = -k; dx <= k; ++dx){
    int flat = dx * dx + dz * dz;
    if (flat > k * k || (k && flat <= (k - 1) * (k - 1)) || columns >= 900) continue;
    order[columns * 2] = (short)dx;
    order[columns * 2 + 1] = (short)dz;
    columns += 1;
  }
}

static void tide_tick(void){
  if (tide == tide_to) return;
  int up = tide_to > tide;
  int dy = up ? tide : tide - 1;
  hall_water(tide);
  for (int n = tide_fast; n > 0; --n){
    /* It comes from the walls and leaves through the middle. */
    int k = up ? tide_done : columns - 1 - tide_done;
    int dx = order[k * 2];
    int dz = order[k * 2 + 1];
    int now = hall_get(dx, dy, dz);
    if (up && now == BLOCK_AIR) hall_put(dx, dy, dz, BLOCK_WATER);
    if (!up && (now == BLOCK_WATER || now == BLOCK_FALL)) hall_put(dx, dy, dz, BLOCK_AIR);
    tide_done += 1;
    if (tide_done < columns) continue;
    tide_done = 0;
    tide += up ? 1 : -1;
    hall_water(tide);
    return;
  }
}

static void tide_goes(int to, int ticks){
  tide_to = to;
  tide_fast = columns * fx_max(fx_abs(to - tide), 1) / ticks + 1;
}

/* The mouth beside a stack: water that falls down the wall, or none. */
static void mouth(int i, int pours){
  int sx;
  int sz;
  stack_at(i, &sx, &sz);
  int a = fx_atan2(sz << 8, sx << 8) & ANGLE_MASK;
  int far = guard.wide - FIX_HALF;
  int dx = (fx_mul(fx_cos(a), far) + FIX_HALF) >> FIX_SHIFT;
  int dz = (fx_mul(fx_sin(a), far) + FIX_HALF) >> FIX_SHIFT;
  for (int dy = DEEP; dy < DEEP + 6; ++dy) for (int k = 0; k < 2; ++k){
    int x = dx + (k && fx_abs(dx) <= fx_abs(dz) ? 1 : 0);
    int z = dz + (k && fx_abs(dx) > fx_abs(dz) ? 1 : 0);
    if (hall_was(x, dy, z) != BLOCK_AIR) continue;
    if (pours && hall_get(x, dy, z) == BLOCK_AIR) hall_put(x, dy, z, BLOCK_FALL);
    if (!pours && hall_get(x, dy, z) == BLOCK_FALL) hall_put(x, dy, z, BLOCK_AIR);
  }
}

static void lamp_of(int i, int type){
  int sx;
  int sz;
  stack_at(i, &sx, &sz);
  hall_build(sx, DEEP - 1, sz, type);
}

/* The stack the player stands on, or -1. */
static int stack_under(int x, int z){
  for (int i = 0; i < STACKS; ++i){
    int sx;
    int sz;
    stack_at(i, &sx, &sz);
    if (fx_hypot(x - guard.x - BLOCKS(sx), z - guard.z - BLOCKS(sz)) < 176000) return i;
  }
  return -1;
}

/* ---- what it does ---- */

#define DOES_REST 0
#define DOES_BITE 1
#define DOES_SPIT 2
#define DOES_RUSH 3
#define DOES_RISE 4                  /* the tide comes */
#define DOES_LEAP 5
#define DOES_SNATCH 6
#define DOES_CRUSH 7
#define DOES_EBB 8                   /* and goes */
#define DOES_LIES 9
#define DOES_WAVE 10
#define DOES_CHANGE 11
static int does;
static int step;                     /* of what it does */
static int does_time;                /* ticks in this step */
static int last_does;
static int rest;
static int acts;                     /* since the tide has turned */
static int lies_for;
static int goal_x;
static int goal_z;
static int sign_time;
static int jet_yaw[3];
static int jet_far[3];
static int jet_zone[3];
static int jets;
static int jet_time;                 /* ticks the jets are to be seen */
static int target;                   /* a stack */
static int grip;                     /* what it can still stand before it lets go */
static int wave_dir;                 /* 0 +x, 1 -x, 2 +z, 3 -z; and where its front is */
static int wave_at;
static int waves;
static int wound;                    /* ticks it has wound itself round a stack */
static int refill;                   /* 1: a stack has broken, and water is to stand in its place */
static int shown_first;              /* so many of its blows it has shown one by one */

static void begin(int what){
  if (does != DOES_REST) last_does = does;
  does = what;
  step = 0;
  does_time = 0;
}

static void next_step(void){
  step += 1;
  does_time = 0;
}

static void pause_for(int ticks){
  begin(DOES_REST);
  rest = ticks;
  acts += 1;
}

static int least_life(void){ return guard.phase == 1 ? guard.most * SECOND / 100 : guard.phase == 2 ? guard.most * THIRD / 100 : 0; }

/* The height at which it moves: on the floor, or a little under the water. */
#define LIES_HIGH 60000
static int its_height(void){ return tide >= DEEP - 1 ? BLOCKS(tide) - 90000 : LIES_HIGH; }

static void spray(int x, int y, int z, int count, int speed){
  spark_burst(x, y, z, 0xFEC, count, speed, 5);
  spark_burst(x, y, z, 0xFFF, count / 2, speed * 3 / 4, 0);
}

/* ---- at low tide ---- */

/* After it has lain there it needs so many ticks to get away from whoever has struck it; less, the
 * more angry it is. */
static int goes_away(void){ return 64 - guard.phase * 10; }

#define BITE_AIM 30
#define BITE_FAR 520000              /* so far the head shoots out */
#define BITE_STUCK 150
static void bites(void){
  int far = guard_far(head_x, head_z);
  if (step == 0){
    /* Up with the head, and it looks for one; nearer, if one is too far away. */
    head_yaw = guard_turn(head_yaw, guard_angle(head_x, head_z), 50);
    if (far > BITE_FAR - 40000 && does_time < 150){
      goes(5200, LIES_HIGH);
      snout_y = guard_near(snout_y, 90000, 3000);
      return;
    }
    snout_y = guard_near(snout_y, 215000, 9000);
    jaws_to = 120;
    if (does_time == 1) sound_at(SFX_THORN_SNORT, head_x, guard.floor, head_z, 240);
    if (snout_y < 210000 || does_time < BITE_AIM) return;
    goal_x = pl.x + pl.vx * 8;
    goal_z = pl.z + pl.vz * 8;
    guard_inside(&goal_x, &goal_z, guard.wide - 30000);
    if (fx_hypot(goal_x - head_x, goal_z - head_z) > BITE_FAR){
      int a = guard_angle(head_x, head_z);
      goal_x = head_x + fx_mul(fx_cos(a), BITE_FAR);
      goal_z = head_z + fx_mul(fx_sin(a), BITE_FAR);
    }
    sign_time = guard_ticks(36);
    struct Zone* n = zone_new(ZONE_DISC, BLOW_BITE, goal_x, goal_z, sign_time, 6, 7, 9000);
    n->r = 106000;
    jaws_to = 256;
    glows = 1;
    sound_at(SFX_LISTENER_CLOSE, head_x, guard.floor + BLOCKS(3), head_z, 240);
    next_step();
    return;
  }
  if (step == 1){
    int to = fx_atan2((goal_z - head_z) >> 4, (goal_x - head_x) >> 4);
    head_yaw = guard_turn(head_yaw, to, 60);
    int back = fx_min(does_time * 1600, 50000);
    snout_x = head_x - fx_mul(fx_cos(head_yaw), back);
    snout_z = head_z - fx_mul(fx_sin(head_yaw), back);
    snout_y = guard_near(snout_y, 250000, 2000);
    if (does_time < sign_time - 5) return;
    /* Down it comes. */
    int left = fx_max(sign_time + 1 - does_time, 1);
    snout_x += (goal_x - snout_x) / left;
    snout_z += (goal_z - snout_z) / left;
    snout_y += (60000 - snout_y) / left;
    if (left > 1) return;
    glows = 0;
    guard_dust(goal_x, goal_z, BLOCK_SEABED, 20);
    sound_at(SFX_CLOD_SLAM, goal_x, guard.floor, goal_z, 250);
    guard_shake(24);
    jaws_to = 150;
    next_step();
    return;
  }
  /* Its teeth are in the floor. */
  bare = PART_OPEN;
  snout_x = goal_x + ((does_time & 8) && does_time > 30 ? 3000 : -3000);
  snout_z = goal_z;
  snout_y = 52000 + (does_time > 30 ? fx_abs(fx_sin((does_time * 200) & ANGLE_MASK)) >> 3 : 0);
  if (does_time % 22 == 0) sound_at(SFX_DIG_STONE, goal_x, guard.floor, goal_z, 160);
  if (guard_full()) verse = 2;
  if (does_time < BITE_STUCK && !guard_full()) return;
  /* The body follows to where the head is. */
  head_to(goal_x, LIES_HIGH, goal_z);
  pause_for(goes_away());
}

/* Water out of its throat, in one line or in three. */
#define JET_LASTS 22
static void spits(void){
  int n = guard.phase == 3 ? 3 : 1;
  if (step == 0){
    snout_y = guard_near(snout_y, 150000, 6000);
    head_yaw = guard_turn(head_yaw, guard_angle(head_x, head_z), 60);
    jaws_to = 110;
    if (does_time == 1) sound_at(SFX_PUFF_AIR, head_x, guard.floor, head_z, 230);
    if (does_time < 30) return;
    sign_time = guard_ticks(40);
    jets = n;
    for (int i = 0; i < n; ++i){
      jet_yaw[i] = (guard_angle(snout_x, snout_z) + (n == 1 ? 0 : (i - 1) * 330)) & ANGLE_MASK;
      struct Zone* z = zone_new(ZONE_LANE, BLOW_JET, snout_x, snout_z, sign_time, JET_LASTS, 6, 11000);
      z->yaw = jet_yaw[i];
      z->r0 = 90000;
      z->half = 50000;
      jet_zone[i] = zone_index(z);
    }
    jaws_to = 256;
    glows = 1;
    next_step();
  }
  if (step == 1){
    /* Whatever stands in the way holds it up, also what has been put there just now. */
    for (int i = 0; i < jets; ++i){
      jet_far[i] = hall_reach(snout_x, snout_z, jet_yaw[i], 100000, guard.wide * 2);
      if (zones[jet_zone[i]].shape == ZONE_LANE) zones[jet_zone[i]].r = jet_far[i];
    }
    if (does_time == sign_time){
      jet_time = JET_LASTS;
      sound_at(SFX_STEAM, snout_x, guard.floor, snout_z, 255);
      sound_at(SFX_WING_DIVE, snout_x, guard.floor, snout_z, 235);
      glows = 0;
    }
    if (jet_time){
      jet_time -= 1;
      for (int i = 0; i < jets; ++i) spray(snout_x + fx_mul(fx_cos(jet_yaw[i]), jet_far[i] - 20000), guard.floor + 70000, snout_z + fx_mul(fx_sin(jet_yaw[i]), jet_far[i] - 20000), 3, 6000);
      guard_shake(8);
    }
    if (does_time < sign_time + JET_LASTS) return;
    next_step();
    return;
  }
  /* It is out of breath, and the jaws hang open: that hurts, but it is no opening. */
  bare = PART_BARE;
  jaws_to = 190;
  snout_y = guard_near(snout_y, 90000, 5000);
  if (does_time > 90) pause_for(goes_away());
}

/* Through the middle of the hall, from wall to wall. */
#define RUSH_FAST 27000
static void rushes(void){
  if (step == 0){
    /* To the nearest end of one of the two free ways, and it turns round there. */
    int best = 0;
    int least = 4096;
    int a = guard_way(head_x, head_z);
    for (int i = 0; i < 4; ++i){
      int off = fx_abs(guard_between(i * 1024, a));
      if (off < least) least = off, best = i;
    }
    if (does_time == 1) turns = guard_between(best * 1024, a) >= 0 ? 1 : -1;
    int x = guard.x + fx_mul(fx_cos(best * 1024), ring_wide());
    int z = guard.z + fx_mul(fx_sin(best * 1024), ring_wide());
    if (fx_hypot(x - head_x, z - head_z) > 90000 && does_time < 200){
      round_the_hall(9000, LIES_HIGH);
      return;
    }
    target = (best * 1024 + 2048) & ANGLE_MASK;
    sign_time = guard_ticks(46);
    struct Zone* n = zone_new(ZONE_LANE, BLOW_RUSH, x, z, sign_time, 2 * ring_wide() / RUSH_FAST + 22, 7, 12000);
    n->yaw = target;
    n->r0 = 0;
    n->r = guard.wide + ring_wide();
    n->half = 80000;
    goal_x = x;
    goal_z = z;
    glows = 1;
    sound_at(SFX_THORN_SNORT, head_x, guard.floor, head_z, 255);
    next_step();
    return;
  }
  if (step == 1){
    head_yaw = guard_turn(head_yaw, target, 90);
    head_to(head_x + ((goal_x - head_x) >> 3), LIES_HIGH, head_z + ((goal_z - head_z) >> 3));
    jaws_to = does_time & 8 ? 60 : 0;
    if (does_time % 15 == 6){
      guard_dust(head_x, head_z, BLOCK_SEABED, 8);
      sound_at(SFX_DIG_SAND, head_x, guard.floor, head_z, 255);
    }
    if (does_time < sign_time) return;
    sound_at(SFX_WING_DIVE, head_x, guard.floor, head_z, 255);
    next_step();
    return;
  }
  if (step == 2){
    head_yaw = target;
    goes(RUSH_FAST, LIES_HIGH);
    guard_dust(head_x, head_z, BLOCK_SEABED, 3);
    guard_shake(12);
    if (guard_out(head_x, head_z) < ring_wide() || does_time < 20) return;
    glows = 0;
    sound_at(SFX_THORN_CRASH, head_x, guard.floor, head_z, 255);
    sound_at(SFX_CLOD_SLAM, head_x, guard.floor, head_z, 255);
    guard_shake(46);
    spark_burst(head_x, guard.floor + FIX_ONE, head_z, 0xFB8, 30, 8000, 7);
    next_step();
    return;
  }
  /* Its head rings. */
  bare = PART_OPEN;
  jaws_to = 150;
  if (guard_full()) verse = 2;
  if (does_time > 180 || guard_full()) pause_for(goes_away());
}

/* ---- at high tide ---- */

/* Out of the water and over a stack, or over whoever swims. */
#define LEAP_LONG 860000             /* the way of it */
#define LEAP_TIME 46
static int leap_x;
static int leap_z;
static void leaps(void){
  if (step == 0){
    round_the_hall(12000, its_height());
    /* From where it has the right run-up, not from right beside. */
    int far = guard_far(head_x, head_z);
    if (does_time < 24 || (does_time < 160 && (far < 400000 || far > 720000))) return;
    int a = guard_angle(head_x, head_z);
    target = a;
    leap_x = pl.x - fx_mul(fx_cos(a), LEAP_LONG / 2);
    leap_z = pl.z - fx_mul(fx_sin(a), LEAP_LONG / 2);
    sign_time = guard_ticks(48);
    struct Zone* n = zone_new(ZONE_LANE, BLOW_LEAP, leap_x, leap_z, sign_time + 10, LEAP_TIME - 14, 7, 9000);
    n->yaw = a;
    n->r0 = 150000;
    n->r = LEAP_LONG - 130000;
    n->half = 66000;
    n->low = BLOCKS(DEEP) - 60000;
    n->high = BLOCKS(DEEP) + 160000;
    glows = 1;
    sound_at(SFX_EEL_GLIDE, head_x, guard.floor + BLOCKS(DEEP), head_z, 255);
    next_step();
    return;
  }
  if (step == 1){
    /* To the beginning of it, down where one just sees its light. */
    int left = fx_max(sign_time - does_time, 1);
    int to = fx_atan2((leap_z - head_z) >> 4, (leap_x - head_x) >> 4);
    if (fx_hypot(leap_x - head_x, leap_z - head_z) > 60000) head_yaw = guard_turn(head_yaw, to, 200);
    else head_yaw = guard_turn(head_yaw, target, 200);
    head_to(head_x + (leap_x - head_x) / left, head_y + (70000 - head_y) / left, head_z + (leap_z - head_z) / left);
    if (g_ticks % 5 == 0) spark(head_x + guard_random(80000) - 40000, guard.floor + BLOCKS(tide) - 9000, head_z + guard_random(80000) - 40000, 0, 1500, 0, 0xFFE, 26, 5);
    if (does_time < sign_time) return;
    jaws_to = 256;
    next_step();
    return;
  }
  /* In a high arc; whoever stands beside it can reach it now. */
  int t = fx_min(does_time, LEAP_TIME);
  int part = t * FIX_ONE / LEAP_TIME;
  int up = fx_mul(part, FIX_ONE - part) * 4;                           /* 0 .. 1 .. 0 */
  head_yaw = target;
  head_to(leap_x + fx_mul(fx_cos(target), fx_mul(LEAP_LONG, part)), 40000 + fx_mul(BLOCKS(DEEP) + 30000, up), leap_z + fx_mul(fx_sin(target), fx_mul(LEAP_LONG, part)));
  bare = PART_BARE;
  body_bare = PART_BARE;
  if (does_time == 8 || does_time == LEAP_TIME - 8){
    spray(head_x, guard.floor + BLOCKS(tide), head_z, 34, 11000);
    sound_at(does_time == 8 ? SFX_SURFACE : SFX_WHALE_BREACH, head_x, guard.floor + BLOCKS(tide), head_z, 255);
  }
  if (does_time < LEAP_TIME) return;
  jaws_to = 0;
  glows = 0;
  guard_shake(20);
  if (does_time > LEAP_TIME + 4){
    turns = guard_between(target, guard_way(head_x, head_z)) >= 0 ? 1 : -1;
    pause_for(40);
  }
}

/* From below, at somebody who swims. */
static void snatches(void){
  if (step == 0){
    goal_x = pl.x;
    goal_z = pl.z;
    sign_time = guard_ticks(74);
    struct Zone* n = zone_new(ZONE_DISC, BLOW_SNATCH, goal_x, goal_z, sign_time, 12, 5, 8000);
    n->r = 112000;
    n->high = BLOCKS(DEEP) - 20000;
    glows = 1;
    sound_at(SFX_EEL_GLIDE, head_x, guard.floor + BLOCKS(2), head_z, 240);
    next_step();
  }
  if (step == 1){
    int left = fx_max(sign_time - 8 - does_time, 1);
    head_yaw = guard_turn(head_yaw, fx_atan2((goal_z - head_z) >> 4, (goal_x - head_x) >> 4), 120);
    head_to(head_x + (goal_x - head_x) / left, head_y + (30000 - head_y) / left, head_z + (goal_z - head_z) / left);
    jaws_to = 256;
    if (g_ticks % 4 == 0) spark(goal_x + guard_random(160000) - 80000, guard.floor + BLOCKS(tide) - 9000, goal_z + guard_random(160000) - 80000, 0, 900, 0, 0xFFE, 26, 5);
    if (does_time < sign_time - 8) return;
    next_step();
    return;
  }
  head_to(head_x, does_time < 14 ? head_y + 21000 : head_y - 14000, head_z);
  bare = PART_BARE;
  if (does_time == 9){
    spray(head_x, guard.floor + BLOCKS(tide), head_z, 34, 11000);
    sound_at(SFX_WHALE_BREACH, head_x, guard.floor + BLOCKS(tide), head_z, 255);
    guard_shake(24);
  }
  if (does_time == 20) jaws_to = 0;
  if (does_time < 34) return;
  glows = 0;
  pause_for(50);
}

/* Round a stack, tighter and tighter: until it breaks, or until it has been struck so much that it
 * lets go. */
#define CRUSH_TIME 190
#define GRIP 5                       /* blows until it lets go */
static void crushes(void){
  int sx;
  int sz;
  if (step == 0){
    target = stack_under(pl.x, pl.z);
    if (target < 0 || broken[target]){
      begin(DOES_LEAP);
      return;
    }
    grip = GRIP;
    next_step();
  }
  stack_at(target, &sx, &sz);
  int x = guard.x + BLOCKS(sx);
  int z = guard.z + BLOCKS(sz);
  int round = 226000;
  if (step == 1){
    /* It winds itself round it and up. */
    int a = fx_atan2((head_z - z) >> 4, (head_x - x) >> 4) + 260;
    int px = x + fx_mul(fx_cos(a & ANGLE_MASK), round);
    int pz = z + fx_mul(fx_sin(a & ANGLE_MASK), round);
    int far = fx_max(fx_hypot(px - head_x, pz - head_z), 1);
    int fast = fx_min(13000, far);
    head_yaw = guard_turn(head_yaw, fx_atan2((pz - head_z) >> 4, (px - head_x) >> 4), 220);
    int winds = fx_hypot(head_x - x, head_z - z) < round + 60000;
    if (winds) wound += 1;
    head_to(head_x + fx_mul(fx_div(px - head_x, far), fast), guard_near(head_y, winds ? 120000 + fx_min(wound, 100) * 1700 : its_height(), 3000), head_z + fx_mul(fx_div(pz - head_z, far), fast));
    glows = winds;
    if (wound < 105 && does_time < 400) return;
    struct Zone* n = zone_new(ZONE_DISC, BLOW_CRUSH, x, z, CRUSH_TIME, 6, 5, 9000);
    n->r = 180000;
    n->high = BLOCKS(DEEP + 4);
    sign_time = zone_index(n);
    jaws_to = 160;
    next_step();
    return;
  }
  if (step == 2){
    bare = PART_BARE;
    body_bare = PART_BARE;
    head_yaw = guard_turn(head_yaw, fx_atan2((z - head_z) >> 4, (x - head_x) >> 4), 40);
    guard_shake(4 + does_time / 24);
    if (does_time % 16 == 0){
      sound_at(SFX_STILL_MOVE, x, guard.floor + BLOCKS(DEEP), z, 160 + does_time / 3);
      dust(guard.X - win_x + sx + guard_random(5) - 2, guard.y + DEEP, guard.Z - win_z + sz + guard_random(5) - 2, BLOCK_CORAL_BLUE, 6);
    }
    if (grip <= 0){
      /* It lets go and drifts, dazed. */
      zones[sign_time].shape = 0;
      spark_burst(head_x, guard.floor + head_y, head_z, 0xF95, 30, 8000, 7);
      sound_at(SFX_WHALE_CALL, head_x, guard.floor + head_y, head_z, 230);
      glows = 0;
      step = 4;
      does_time = 0;
      return;
    }
    if (does_time < CRUSH_TIME) return;
    broken[target] = 2;
    stack_layer(target, DEEP - 1, 0);
    stack_layer(target, DEEP - 2, 0);
    for (int i = 0; i < 9; ++i) lump_new(BLOCK_TIDESTONE, x + guard_random(BLOCKS(4)) - BLOCKS(2), guard.floor + BLOCKS(DEEP), z + guard_random(BLOCKS(4)) - BLOCKS(2), guard_random(6000) - 3000, 4000 + guard_random(3000), guard_random(6000) - 3000);
    tide_done = 0;
    refill = 1;
    sound_at(SFX_BREAK_STONE, x, guard.floor + BLOCKS(DEEP), z, 255);
    sound_at(SFX_BLAST, x, guard.floor + BLOCKS(DEEP), z, 190);
    guard_shake(44);
    next_step();
    return;
  }
  if (step == 3){
    glows = 0;
    round_the_hall(9000, its_height());
    if (does_time > 60) pause_for(30);
    return;
  }
  /* Dazed, its head on the water beside the stack. */
  bare = PART_OPEN;
  belly = 1;
  jaws_to = 130;
  head_to(head_x, guard_near(head_y, tide >= DEEP ? BLOCKS(DEEP) - 10000 : LIES_HIGH, 3000), head_z);
  if (does_time < 240 && !guard_full()) return;
  belly = 0;
  pause_for(40);
}

/* ---- the turn of the tide ---- */

static void rises(void){
  if (does_time == 1){
    tide_goes(DEEP, guard.phase == 2 ? 300 : 340);
    sound_at(SFX_WHALE_CALL, head_x, guard.floor + BLOCKS(3), head_z, 255);
    audio_hum(HUM_FALL, 200);
    hall_light(guard.phase == 2 ? 0x90A8FF : 0xA8C8FF);
    guard.plane = guard.floor + BLOCKS(DEEP);
    if (guard.phase == 2){
      int without = guard_random(STACKS);
      for (int i = 0; i < STACKS; ++i){
        for (int k = 0; k < broken[i]; ++k) stack_layer(i, DEEP - 1 - k, 1);
        broken[i] = 0;
        lit[i] = i != without;
        lamp_of(i, lit[i] ? BLOCK_LAMP_RED : BLOCK_TIDESTONE);
        if (lit[i]) mouth(i, 1);
      }
    }
  }
  round_the_hall(tide >= 2 ? 10000 : 4600, its_height());
  if (tide != tide_to || does_time < 60) return;
  audio_hum(HUM_FALL, guard.phase == 2 ? 140 : 0);
  acts = 0;
  begin(DOES_REST);
  rest = 30;
}

static void ebbs(void){
  if (does_time == 1){
    tide_goes(0, 130);
    audio_effect(SFX_WHALE_BREACH, 240);
    audio_hum(HUM_FALL, 255);
    hall_light(0xFFFFFF);
    glows = 0;
    jaws_to = 0;
  }
  guard_shake(6);
  /* It is drawn to the middle with the water, and does not get away in time. */
  int far = guard_out(head_x, head_z);
  int a = guard_way(head_x, head_z) + turns * 300;
  int r = fx_max(far - 3000, BLOCKS(3));
  int x = guard.x + fx_mul(fx_cos(a & ANGLE_MASK), r);
  int z = guard.z + fx_mul(fx_sin(a & ANGLE_MASK), r);
  head_yaw = guard_turn(head_yaw, fx_atan2((z - head_z) >> 4, (x - head_x) >> 4), 160);
  goes(9000, fx_max(BLOCKS(tide) - 90000, LIES_HIGH));
  if (tide > 0 && does_time < 400) return;
  guard.plane = guard.floor;
  audio_hum(HUM_FALL, 0);
  lies_for = guard.phase == 2 ? 350 : 300;
  sound_at(SFX_CLOD_SLAM, head_x, guard.floor, head_z, 255);
  guard_shake(34);
  begin(DOES_LIES);
}

/* On its back on the dry floor. */
static void lies(void){
  belly = 1;
  bare = PART_OPEN;
  body_bare = PART_OPEN;
  jaws_to = does_time / 24 & 1 ? 200 : 90;
  if (does_time % 48 == 5) sound_at(SFX_THUMP, head_x, guard.floor, head_z, 190);
  if (does_time < lies_for && !guard_full()) return;
  verse = 2;
  belly = 0;
  jaws_to = 0;
  acts = 0;
  begin(DOES_REST);
  rest = 40;
}

/* ---- the wave ---- */

#define WAVE_PACE 5                  /* ticks for a block */
#define WAVE_HIGH 3
static void wave_cell(int along, int across, int dy, int there){
  int s = wave_dir & 1 ? -1 : 1;
  int dx = wave_dir < 2 ? along * s : across;
  int dz = wave_dir < 2 ? across : along * s;
  int now = hall_get(dx, dy, dz);
  if (there && now == BLOCK_AIR && hall_was(dx, dy, dz) == BLOCK_AIR) hall_put(dx, dy, dz, BLOCK_WATER);
  if (!there && now == BLOCK_WATER) hall_put(dx, dy, dz, BLOCK_AIR);
}

/* Its front goes on by a block: high before, lower behind. */
static void wave_goes(void){
  for (int across = -guard.r; across <= guard.r; ++across){
    for (int dy = 0; dy < WAVE_HIGH; ++dy) wave_cell(wave_at, across, dy, 1);
    for (int dy = 0; dy < WAVE_HIGH; ++dy) wave_cell(wave_at - 1 - (WAVE_HIGH - dy), across, dy, 0);
  }
  wave_at += 1;
}

static void makes_wave(void){
  int start = -(guard.r + 1);
  int angle = wave_dir < 2 ? (wave_dir & 1) * 2048 : 1024 + (wave_dir & 1) * 2048;
  if (step == 0){
    if (does_time == 1){
      waves = 0;
      /* It gathers on the side where it is. */
      int a = guard_way(head_x, head_z);
      wave_dir = a < 512 || a >= 3584 ? 1 : a < 1536 ? 3 : a < 2560 ? 0 : 2;
      sound_at(SFX_WHALE_CALL, head_x, guard.floor + BLOCKS(2), head_z, 255);
    }
    angle = wave_dir < 2 ? (wave_dir & 1) * 2048 : 1024 + (wave_dir & 1) * 2048;
    if (does_time == 2){
      sign_time = guard_ticks(74);
      wave_at = start;
      struct Zone* n = zone_new(ZONE_WALL, BLOW_WAVE, guard.x, guard.z, sign_time, (2 * guard.r + 3) * WAVE_PACE, 8, 13000);
      n->yaw = angle;
      n->r0 = BLOCKS(start);
      n->speed = FIX_ONE / WAVE_PACE;
      n->r = BLOCKS(40);
      n->half = 60000;
      n->high = BLOCKS(WAVE_HIGH);
      guard_tide = 1;
    }
    /* It rears up behind the water that piles up at the wall. */
    int x = guard.x - fx_mul(fx_cos(angle), ring_wide());
    int z = guard.z - fx_mul(fx_sin(angle), ring_wide());
    head_yaw = guard_turn(head_yaw, angle, 90);
    head_to(head_x + ((x - head_x) >> 4), guard_near(head_y, 190000, 5000), head_z + ((z - head_z) >> 4));
    jaws_to = 256;
    glows = 1;
    guard_shake(6 + does_time / 8);
    if (does_time % 12 == 3) sound_at(SFX_EEL_GLIDE, head_x, guard.floor, head_z, 160 + does_time);
    if (does_time > 20) for (int i = 0; i < 2; ++i){
      int across = guard_random(2 * guard.wide) - guard.wide;
      spray(x - fx_mul(fx_sin(angle), across), guard.floor + guard_random(BLOCKS(3)), z + fx_mul(fx_cos(angle), across), 3, 5000);
    }
    if (does_time < sign_time) return;
    sound_at(SFX_WHALE_BREACH, head_x, guard.floor, head_z, 255);
    next_step();
    return;
  }
  /* It rides on it. */
  guard_shake(16);
  head_yaw = guard_turn(head_yaw, angle, 90);
  if (guard_out(head_x + fx_mul(fx_cos(angle), 40000), head_z + fx_mul(fx_sin(angle), 40000)) < ring_wide() || does_time < 30) goes(FIX_ONE / WAVE_PACE, 150000);
  if (does_time % WAVE_PACE == 0) wave_goes();
  if (does_time % 9 == 0) sound_at(SFX_STEP_WATER, guard.x + fx_cos(angle) * wave_at, guard.floor, guard.z + fx_sin(angle) * wave_at, 255);
  for (int i = 0; i < 2; ++i){
    int across = guard_random(2 * guard.wide) - guard.wide;
    spray(guard.x + fx_cos(angle) * wave_at - fx_mul(fx_sin(angle), across), guard.floor + BLOCKS(WAVE_HIGH), guard.z + fx_sin(angle) * wave_at + fx_mul(fx_cos(angle), across), 2, 5000);
  }
  if (wave_at <= guard.r + 5) return;
  waves += 1;
  glows = 0;
  /* Near its end a second one comes back from the other side at once. */
  if (waves < 2 && guard.life < guard.most * 20 / 100){
    wave_dir ^= 1;
    step = 0;
    does_time = 1;
    return;
  }
  sound_at(SFX_THORN_CRASH, head_x, guard.floor, head_z, 255);
  lies_for = 240;
  begin(DOES_LIES);
}

/* ---- from one phase to the next ---- */

#define CHANGE 150
static void changes(void){
  if (does_time == 1){
    zones_clear();
    jet_time = 0;
    belly = 0;
    glows = 1;
    for (int i = 0; i < STACKS; ++i) mouth(i, 0);
    if (guard.phase == 2) tide_goes(0, 100);
  }
  int x = guard.x + fx_mul(fx_cos(guard_way(head_x, head_z)), ring_wide());
  int z = guard.z + fx_mul(fx_sin(guard_way(head_x, head_z)), ring_wide());
  head_yaw = guard_turn(head_yaw, guard_angle(head_x, head_z), 60);
  head_to(head_x + ((x - head_x) >> 5), guard_near(head_y, 300000, 6000), head_z + ((z - head_z) >> 5));
  jaws_to = does_time > 34 && does_time < 120 ? 256 : 0;
  if (does_time == 40){
    sound_at(SFX_WHALE_CALL, head_x, guard.floor + head_y, head_z, 255);
    audio_effect(SFX_MOTH_CALL, 200);
    guard_shake(70);
    for (int i = 0; i < 40; ++i) spark(head_x, guard.floor + head_y, head_z, fx_mul(fx_cos(i * 102), 15000), guard_random(4000) - 2000, fx_mul(fx_sin(i * 102), 15000), 0xFB8, 40, 7);
  }
  if (does_time < CHANGE || tide != tide_to) return;
  glows = 0;
  guard_phase(guard.phase + 1);
  verse = 0;
  guard.plane = guard.floor;
  acts = 0;
  guard_music(MUSIC_SAND_GUARD_SURFACE, (1 << guard.phase) - 1);
  if (guard.phase == 2) begin(DOES_RISE);
  else {
    hall_light(0xC0D8FF);
    for (int i = 0; i < STACKS; ++i){
      for (int k = 0; k < broken[i]; ++k) stack_layer(i, DEEP - 1 - k, 1);
      broken[i] = 0;
      lamp_of(i, BLOCK_LAMP_BLUE);
    }
    begin(DOES_WAVE);
  }
}

/* What comes next. */
static void choose(void){
  int n = guard_random(100);
  int what;
  if (tide >= DEEP){
    int on = stack_under(pl.x, pl.z);
    int swims = pl.wet || pl.y < guard.floor + BLOCKS(DEEP) - 40000;
    if (guard.phase == 1 && acts >= 3){
      begin(DOES_EBB);
      return;
    }
    what = swims ? DOES_SNATCH : on >= 0 && !broken[on] && last_does != DOES_CRUSH && acts > 0 && n < 45 ? DOES_CRUSH : DOES_LEAP;
    if (what == DOES_CRUSH) wound = 0;
    begin(what);
    return;
  }
  if (verse > 0){
    verse -= 1;
    begin(DOES_SPIT);
    return;
  }
  if (guard.phase == 1 && acts >= 4){
    begin(DOES_RISE);
    return;
  }
  if (guard.phase == 3 && acts >= 2){
    acts = 0;
    begin(DOES_WAVE);
    return;
  }
  /* Whoever stays up there when the water has gone does not stay long. */
  int up = pl.y > guard.floor + BLOCKS(2) ? stack_under(pl.x, pl.z) : -1;
  if (up >= 0 && !broken[up]){
    wound = 0;
    begin(DOES_CRUSH);
    return;
  }
  static int first[3] = {DOES_BITE, DOES_SPIT, DOES_RUSH};
  if (guard.phase == 1 && shown_first < 3) what = first[shown_first++];
  else {
    what = n < 40 ? DOES_BITE : n < 70 ? DOES_SPIT : DOES_RUSH;
    if (what == last_does) what = what == DOES_BITE ? DOES_SPIT : DOES_BITE;
  }
  begin(what);
}

/* ---- together ---- */

void wyrm_wakes(void){
  verse = 0;
  order_columns();
  tide = 0;
  tide_to = 0;
  tide_done = 0;
  refill = 0;
  for (int i = 0; i < STACKS; ++i){
    broken[i] = 0;
    lit[i] = 0;
  }
  /* It has slept rolled up under the heart. */
  trail_end = 0;
  for (int i = 0; i < TRAIL; ++i){
    trail[i * 3] = guard.x;
    trail[i * 3 + 1] = -BLOCKS(4);
    trail[i * 3 + 2] = guard.z;
  }
  head_x = guard.x;
  head_y = -BLOCKS(4);
  head_z = guard.z;
  head_yaw = 0;
  snout_x = head_x;
  snout_y = head_y;
  snout_z = head_z;
  jaws = 0;
  jaws_to = 0;
  belly = 0;
  glows = 1;
  jet_time = 0;
  acts = 0;
  shown_first = 0;
  last_does = 0;
  does = DOES_REST;
  rest = 40;
  bare = PART_SHUT;
  body_bare = PART_SHUT;
  guard_flesh(BLOCK_CORAL_BLUE, SFX_HIT);
  guard_hue = HUE_WHITE;
  guard_bright = 150;
}

/* It winds itself up out of the floor in the middle, and the stacks rise. */
static void comes(void){
  int t = guard.time;
  if (t == 60) sound_at(SFX_WHALE_CALL, guard.x, guard.floor, guard.z, 230);
  if (t > 64 && t < 170) guard_shake(14);
  if (t >= 70 && t < 70 + DEEP * 18 && (t - 70) % 18 == 0){
    for (int i = 0; i < STACKS; ++i) stack_layer(i, (t - 70) / 18, 1);
    audio_effect(SFX_CLOD_RISE, 220);
  }
  if (t > 90){
    int turn = (t - 90) * 52;
    int r = fx_min((t - 90) * 5200, ring_wide());
    int x = guard.x + fx_mul(fx_cos(turn & ANGLE_MASK), r);
    int z = guard.z + fx_mul(fx_sin(turn & ANGLE_MASK), r);
    head_yaw = (turn + 1024) & ANGLE_MASK;
    head_to(x, t < 130 ? guard_near(head_y, 260000, 14000) : guard_near(head_y, LIES_HIGH, 3000), z);
    if (t % 4 == 0) spray(head_x, guard.floor + 20000, head_z, 6, 6000);
  }
  if (t == 178){
    hall_light(0xFFFFFF);
    hall_air(0x061828, 130);
  }
  if (t == 188){
    jaws_to = 256;
    sound_at(SFX_WHALE_CALL, head_x, guard.floor + head_y, head_z, 255);
    audio_effect(SFX_MOTH_CALL, 190);
    guard_music(MUSIC_SAND_GUARD_SURFACE, 1);
    guard_shake(56);
  }
  if (t == 226) jaws_to = 0;
  turns = 1;
}

static void parts_follow(void){
  guard_part(PART_HEAD, 84000, 150000);
  part_at(PART_HEAD, snout_x, guard.floor + fx_max(snout_y - 70000, 0), snout_z, bare);
  for (int i = 0; i < BODY_PARTS; ++i){
    int x;
    int y;
    int z;
    guard_part(PART_BODY + i, 64000, 110000);
    behind(NECK_LONG + (1 + i * 2) * PIECE_LONG, &x, &y, &z);
    part_at(PART_BODY + i, x, guard.floor + fx_max(y - 55000, 0), z, body_bare);
  }
}

int wyrm_hit(int which, int harm, int how){
  if (does == DOES_CHANGE || how == HOW_FIRE) return -1;
  if (which == PART_HEAD && bare == PART_SHUT) return -1;
  if (which != PART_HEAD && body_bare == PART_SHUT) return -1;
  if (does == DOES_CRUSH) grip -= harm > 11 ? 2 : 1;
  return harm;
}

/* The lamps in the stacks: under a foot red becomes blue, and the mouth beside it runs dry. */
static void lamps_tick(void){
  int left = 0;
  int any = 0;
  if (guard.phase != 2 || tide < DEEP || does == DOES_EBB || does == DOES_LIES || does == DOES_RISE || does == DOES_CHANGE) return;
  int on = pl.ground && pl.y >= guard.floor + BLOCKS(DEEP) - 9000 ? stack_under(pl.x, pl.z) : -1;
  for (int i = 0; i < STACKS; ++i){
    if (lit[i] == 1 && (i == on || broken[i])){
      int sx;
      int sz;
      stack_at(i, &sx, &sz);
      lit[i] = 2;
      if (!broken[i]) lamp_of(i, BLOCK_LAMP_BLUE);
      mouth(i, 0);
      spark_burst(guard.x + BLOCKS(sx), guard.floor + BLOCKS(DEEP) + 9000, guard.z + BLOCKS(sz), 0xF95, 34, 6400, 7);
      audio_effect(SFX_BELL_3 + (any & 3), 220);
      audio_effect(SFX_GATE_CLOSE, 180);
    }
    any += lit[i] != 0;
    left += lit[i] == 1;
  }
  /* In the middle of a leap it does not notice yet. */
  if (any && !left && does == DOES_REST) begin(DOES_EBB);
}

/* What a broken stack leaves in the water fills up. */
static void refill_tick(void){
  if (!refill || tide != DEEP) return;
  for (int dy = DEEP - 2; dy < DEEP; ++dy) for (int dz = -2; dz <= 2; ++dz) for (int dx = -2; dx <= 2; ++dx){
    int sx;
    int sz;
    stack_at(target, &sx, &sz);
    if (hall_get(sx + dx, dy, sz + dz) == BLOCK_AIR) hall_put(sx + dx, dy, sz + dz, BLOCK_WATER);
  }
  refill = 0;
}

/* Nobody stands in its body; it pushes one aside. */
static void beside(void){
  if (pl.lost || pl.wet) return;
  for (int k = -1; k < PIECES - 1; ++k){
    int x = snout_x;
    int y = snout_y;
    int z = snout_z;
    if (k >= 0) behind(NECK_LONG + k * PIECE_LONG, &x, &y, &z);
    if (fx_abs(guard.floor + y - pl.y - FIX_ONE) < 100000) guard_stands(x, z, k < 0 ? 92000 : 76000);
  }
}

void wyrm_tick(void){
  if (guard.stage == GS_WAKES) comes();
  else {
    does_time += 1;
    guard.least = least_life();
    bare = PART_SHUT;
    body_bare = PART_SHUT;
    if (does != DOES_CHANGE && guard.phase < 3 && guard.life <= guard.least) begin(DOES_CHANGE);
    lamps_tick();
    tide_tick();
    refill_tick();
    switch (does){
    case DOES_REST:
      round_the_hall(tide >= DEEP - 1 ? 9500 : 7000, its_height());
      jaws_to = 0;
      if (rest > 0) rest -= 1;
      else choose();
      break;
    case DOES_BITE: bites(); break;
    case DOES_SPIT: spits(); break;
    case DOES_RUSH: rushes(); break;
    case DOES_RISE: rises(); break;
    case DOES_LEAP: leaps(); break;
    case DOES_SNATCH: snatches(); break;
    case DOES_CRUSH: crushes(); break;
    case DOES_EBB: ebbs(); break;
    case DOES_LIES: lies(); break;
    case DOES_WAVE: makes_wave(); break;
    case DOES_CHANGE: changes(); break;
    }
  }
  if (!(does == DOES_BITE && step > 0) || guard.stage == GS_WAKES){
    /* The head sits on the neck, higher if it is raised. */
    int raised = does == DOES_BITE || (does == DOES_SPIT && guard.stage != GS_WAKES);
    snout_x = head_x;
    snout_z = head_z;
    if (!raised) snout_y += (head_y - snout_y) >> 1;
  }
  jaws = guard_near(jaws, jaws_to, 24);
  beside();
  if (guard.stage == GS_FIGHTS) parts_follow();
}

/* The sea takes it back: the hall fills once more, slowly, with light; it swims a last round, slower
 * and slower, comes apart into bubbles from the tail on, and the water sinks away. */
void wyrm_falls(void){
  int t = guard.time;
  guard.from_x = head_x;
  guard.from_z = head_z;
  if (t == 1){
    jet_time = 0;
    glows = 1;
    belly = 0;
    jaws_to = 60;
    for (int i = 0; i < STACKS; ++i) mouth(i, 0);
    guard.plane = guard.floor;
    tide_goes(2, 120);
    hall_light(0xFFFFFF);
    hall_air(0x103848, 150);
    sound_at(SFX_WHALE_CALL, head_x, guard.floor + BLOCKS(2), head_z, 255);
  }
  if (t == 280) tide_goes(0, 120);
  tide_tick();
  guard_makes_room(head_x, head_z, BLOCKS(4));
  round_the_hall(fx_max(7600 - t * 20, 700), t < 250 ? 110000 : 60000);
  snout_x = head_x;
  snout_y = head_y;
  snout_z = head_z;
  jaws = guard_near(jaws, jaws_to, 8);
  if (t > 120){
    /* From the tail to the head. */
    int k = PIECES - (t - 120) * PIECES / 170;
    int x;
    int y;
    int z;
    behind(NECK_LONG + fx_max(k, 0) * PIECE_LONG, &x, &y, &z);
    if (t < 300 && t % 3 == 0) spark_burst(x, guard.floor + y, z, t & 1 ? 0xFEC : 0xFC8, 5, 2600, 6);
    if (t < 300 && t % 15 == 0) sound_at(SFX_DROP_0 + (t / 15 & 3), x, guard.floor + y, z, 200);
  }
}

void wyrm_shift(int dx, int dz){
  for (int i = 0; i < TRAIL; ++i){
    trail[i * 3] -= dx;
    trail[i * 3 + 2] -= dz;
  }
  head_x -= dx;
  head_z -= dz;
  snout_x -= dx;
  snout_z -= dz;
  goal_x -= dx;
  goal_z -= dz;
  leap_x -= dx;
  leap_z -= dz;
}

/* ---- the picture ---- */

void wyrm_draw(struct Frame* f){
  if (head_y < -BLOCKS(3)) return;
  int gone = guard.stage == GS_FALLS && guard.time > 120 ? PIECES - (guard.time - 120) * PIECES / 170 : PIECES + 1;
  int flat = tide >= 2 && head_y > 90000;
  for (int k = fx_min(PIECES, gone); k >= 0; --k){
    int x;
    int y;
    int z;
    int ax;
    int ay;
    int az;
    int far = NECK_LONG + k * PIECE_LONG;
    behind(far, &x, &y, &z);
    behind(far + 40000, &ax, &ay, &az);
    int yaw = fx_atan2((z - az) >> 2, (x - ax) >> 2);
    if (fx_abs(x - ax) + fx_abs(z - az) < 2000) yaw = head_yaw;
    /* It breathes, winds, and on its back it kicks. */
    int wave = fx_sin((g_ticks * (belly ? 130 : 50) - k * 620) & ANGLE_MASK);
    if (belly) y += fx_max(wave, 0) >> 2;
    else {
      int out = fx_mul(wave, 9000 + k * 700);
      x -= fx_mul(fx_sin(yaw & ANGLE_MASK), out);
      z += fx_mul(fx_cos(yaw & ANGLE_MASK), out);
    }
    if (y < -FIX_ONE) continue;
    int white = k && (k & 1) && part_flash(PART_BODY + fx_min(k / 2, BODY_PARTS - 1)) > 2;
    if (k == PIECES) guard_model(f, MODEL_WYRM_TAIL, flat, x, guard.floor + y - 64000, z, yaw, 0);
    else {
      int light = glows && ((g_ticks / 3 - k) & 3) == 0;
      int thin = k > 7;
      int pose = belly ? (thin ? POSE_WYRM_BODY_THIN + 2 : POSE_WYRM_BODY_BELLY + (k == 2)) : thin ? POSE_WYRM_BODY_THIN + light : (k == 2 ? POSE_WYRM_BODY_FINS : POSE_WYRM_BODY_BACK) + light;
      guard_model(f, MODEL_WYRM_BODY, pose, x, guard.floor + y - 62000, z, yaw, white);
    }
  }
  if (gone < 0) return;
  /* The neck between the body and a head that has shot forward. */
  int off = fx_hypot(fx_hypot(snout_x - head_x, snout_z - head_z), snout_y - head_y);
  int n = off / 70000;
  for (int i = 1; i <= n; ++i){
    int part = i * 256 / (n + 1);
    guard_model(f, MODEL_WYRM_BODY, POSE_WYRM_BODY_THIN + (glows && (g_ticks / 3 + i & 3) == 0), head_x + (snout_x - head_x) / 256 * part, guard.floor + head_y + (snout_y - head_y) / 256 * part - 62000, head_z + (snout_z - head_z) / 256 * part, head_yaw, 0);
  }
  int dazed = bare == PART_OPEN;
  int pose = dazed ? POSE_WYRM_HEAD_DAZED + (jaws > 140) : jaws < 40 ? POSE_WYRM_HEAD_SHUT : jaws < 110 ? POSE_WYRM_HEAD_OPENS : jaws < 200 ? POSE_WYRM_HEAD_OPENS + 1 : POSE_WYRM_HEAD_OPEN + (g_ticks / 6 & 1);
  guard_model(f, MODEL_WYRM_HEAD, pose, snout_x, guard.floor + snout_y - 114000, snout_z, head_yaw, part_flash(PART_HEAD) > 2 ? 2 : 0);
  if (jaws > 40 || dazed) mob_spot(f, snout_x + fx_mul(fx_cos(head_yaw), 30000), guard.floor + snout_y, snout_z + fx_mul(fx_sin(head_yaw), 30000), dazed ? 26 : 16 + (g_ticks / 4 & 3), 0x6DF, dazed ? 4 : 3);
  if (jet_time) for (int i = 0; i < jets; ++i){
    int c = fx_cos(jet_yaw[i]);
    int s = fx_sin(jet_yaw[i]);
    int reach = fx_min(jet_far[i], (JET_LASTS - jet_time) * 130000);
    for (int far = 130000; far < reach; far += 126000)
      guard_model(f, MODEL_WYRM_JET, (g_ticks / 2 + far / 126000) % 3, snout_x + fx_mul(c, far), guard.floor + 22000 + fx_mul(snout_y - 80000, fx_max(FIX_ONE - far / 5, 0)), snout_z + fx_mul(s, far), jet_yaw[i], 0);
  }
}

/* ---- for tests ---- */

void wyrm_advice(struct Advice* a){
  a->near = 120000;
  if (does == DOES_LIES || (does == DOES_BITE && step == 2) || (does == DOES_RUSH && step == 3) || (does == DOES_SPIT && step == 2)) return;
  if (tide_to < DEEP && tide < DEEP) return;
  int under = stack_under(pl.x, pl.z);
  if (under >= 0 && pl.y < guard.floor + BLOCKS(3) - 9000){
    /* Out from under its top first. */
    int sx;
    int sz;
    stack_at(under, &sx, &sz);
    int way = guard_way(guard.x + BLOCKS(sx), guard.z + BLOCKS(sz)) + 2048;
    a->go = 1;
    a->near = 30000;
    a->x = guard.x + BLOCKS(sx) + fx_mul(fx_cos(way & ANGLE_MASK), 215000);
    a->z = guard.z + BLOCKS(sz) + fx_mul(fx_sin(way & ANGLE_MASK), 215000);
    return;
  }
  /* On to a stack: one whose lamp is red, else the nearest that stands. */
  int best = BLOCKS(60);
  int wants = 0;
  for (int i = 0; i < STACKS; ++i) wants |= lit[i] == 1 && !broken[i];
  if (guard.phase != 2 || does == DOES_RISE) wants = 0;
  for (int i = 0; i < STACKS; ++i){
    int sx;
    int sz;
    if (broken[i] || (wants && lit[i] != 1)) continue;
    stack_at(i, &sx, &sz);
    int far = guard_far(guard.x + BLOCKS(sx), guard.z + BLOCKS(sz));
    if (far >= best) continue;
    best = far;
    a->go = 1;
    a->near = 60000;
    a->x = guard.x + BLOCKS(sx);
    a->z = guard.z + BLOCKS(sz);
    /* The water lifts one beside it, not under it. */
    if (pl.y < guard.floor + BLOCKS(3) - 9000){
      int way = guard_way(a->x, a->z) + 2048;
      a->x += fx_mul(fx_cos(way & ANGLE_MASK), 230000);
      a->z += fx_mul(fx_sin(way & ANGLE_MASK), 230000);
    }
  }
}
