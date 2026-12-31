/* The Carillon walks in time. Each note has a colour and a height, on the tower and on the
 * four little bells in the floor. At first it simply plays three blows and kneels. Then it
 * rehearses them first, and waits for an answer. When the stilts go there is only the great
 * bell left. The safest place in the hall is under it, beside the golden clapper. */
#include "s_guard.h"

#define LOW 0
#define LANE 1
#define DROP 2
#define HIGH 3
#define RIM 4
#define GREAT 4                     /* parts 0 .. 3 are the bells in the floor */
#define CLAPPER 5
#define WALK 0
#define SING 1
#define STRIKE 2
#define LISTEN 3
#define KNEEL 4
#define LEAP 5
#define LANDED 6
#define STRIDE 22
#define RADIUS 170000               /* the lip of the great bell, 21 voxels at eight to a block */
#define EDGE 36000
#define WITHIN 95000

/* Each foot stays where it was until the walking hoop pulls it forward. */
struct Stilt {
  int x;
  int z;
  int to_x;
  int to_z;
  int lift;
  int left;
};
static struct Stilt feet[4];
static int pitch[4] = {SFX_BELL_5, SFX_BELL_0, SFX_BELL_1, SFX_BELL_2};
static int glint[4] = {0xF84, 0x8F4, 0xA5F, 0xFFF};
static int x;
static int z;
static int height;
static int act;
static int age;
static int note;
static int tune[5];
static int notes;                    /* in the tune: three until it has knelt once */
static int tolls;                    /* notes that the great bell still plays before it leaps again */
static int beat;
static int caught;
static int rest;
static int strike;
static int step;
static int face;

/* Copper spokes lead to the four yokes. */
void bells_floor(int dx, int dz, int* type){
  int d = dx * dx + dz * dz;
  *type = fx_abs(dx) == fx_abs(dz) || (d >= 60 && d <= 68) ? BLOCK_COPPER_BLOCK : BLOCK_HOLLOWBRICK;
}

/* The yokes stand clear of the tower's four feet. */
static int post_x(int i){ return guard.x + (i == 0 || i == 3 ? 6 : -6) * FIX_ONE; }
/* Opposite pairs have opposite colours. */
static int post_z(int i){ return guard.z + (i < 2 ? 6 : -6) * FIX_ONE; }

/* One foot at a time describes a half sine. The tower keeps walking while the note dies away. */
static void walk(void){
  if (act == WALK || act == SING || (act == STRIKE && age > strike)){
    int a = guard.time * 3 & ANGLE_MASK;
    x = guard_near(x, guard.x + 3 * fx_cos(a), 1300);
    z = guard_near(z, guard.z + 3 * fx_sin(a), 1300);
  }
  for (int i = 0; i < 4; ++i){
    struct Stilt* p = &feet[i];
    int tx = x + 4 * fx_cos(i * 1024);
    int tz = z + 4 * fx_sin(i * 1024);
    if (!p->left && i == step && guard.time % STRIDE == 0 && fx_hypot(tx - p->x, tz - p->z) > FIX_ONE){
      p->left = STRIDE;
      p->to_x = tx;
      p->to_z = tz;
      step = (step + 1) & 3;
    }
    if (p->left){
      p->x += (p->to_x - p->x) / p->left;
      p->z += (p->to_z - p->z) / p->left;
      p->left -= 1;
      p->lift = fx_sin(p->left * 2048 / STRIDE) / 2;
      if (!p->left) guard_dust(p->x, p->z, BLOCK_COPPER_BLOCK, 3);
    }
  }
}

/* Hold the tune fixed through both its rehearsal and its performance. */
static void begin(int next){
  act = next;
  age = 0;
  if (next == WALK){
    beat = 0;
    note = -1;
    tune[0] = guard_random(3);
    tune[1] = (tune[0] + 1 + guard_random(3)) & 3;
    for (int i = 2; i < 5; ++i) tune[i] = (tune[i - 1] + 1 + guard_random(3)) & 3;
  }
}

/* The pitch is heard everywhere. The two rings are also visible edge-on at their true height. */
static void play(void){
  struct Zone* n;
  note = tune[beat];
  audio_effect(pitch[note], 170);
  strike = guard_ticks(guard.phase == 1 ? 64 : 48);
  if (note == DROP){
    n = zone_new(ZONE_DISC, DROP, pl.x, pl.z, strike, 7, 8, 9000);
    n->r = 176000;
    n->high = 6 * FIX_ONE;
  } else if (note == LANE){
    n = zone_new(ZONE_LANE, LANE, x, z, strike, 10, 7, 8200);
    n->yaw = guard_angle(x, z);
    n->r = hall_reach(x, z, n->yaw, 0, guard.wide + 5 * FIX_ONE);
    n->half = 68000;
  } else {
    n = zone_new(ZONE_RING, note, x, z, strike, 76, 6, 6400);
    n->r0 = RADIUS;
    n->r = guard.wide + 6 * FIX_ONE;
    n->half = 24000;
    n->speed = 17500;
    if (note == LOW) n->high = 34000;
    else {
      n->low = BODY_HEIGHT + 9000;
      n->high = n->low + FIX_ONE;
      n->shown = 0;
    }
  }
}

/* Kneeling exposes the long golden seam on the side towards the player. */
static void kneel(void){
  begin(KNEEL);
  notes = guard.phase == 1 ? 5 : 4;
  note = -1;
  face = guard_angle(x, z);
  guard_shake(24);
  audio_effect(SFX_THUMP, 200);
}

/* While the last note hangs, a stream of its colour joins the two bells even with sound off. */
static void tower(void){
  walk();
  guard_stands(x, z, RADIUS + BODY_HALF);
  height = guard_near(height, act == KNEEL ? 0 : 110000 + (fx_sin(guard.time * 32 & ANGLE_MASK) >> 3), 6500);
  if (act == WALK && age >= 65) begin(guard.phase == 1 ? STRIKE : SING);
  if (act == SING){
    if (age % 36 == 0){
      note = tune[age / 36];
      audio_effect(pitch[note], 142);
    }
    if (age == notes * 36 - 1) begin(STRIKE);
  }
  if (act == STRIKE){
    if (!age) play();
    if (age == strike - 1){
      audio_effect(pitch[note], 222);
      guard_shake(note == DROP ? 24 : 12);
    }
    if (age >= strike + (guard.phase == 1 ? 100 : 78)){
      beat += 1;
      if (beat < notes){
        begin(STRIKE);
        play();
      } else if (guard.phase == 1) kneel();
      else begin(LISTEN);
    }
  } else if (act == LISTEN){
    if (age % 45 == 1) audio_effect(pitch[note], 134);
    if (age % 4 == 0) spark_fly(x, guard.floor + height + (note + 2) * FIX_ONE, z, post_x(note), guard.floor + 105000, post_z(note), glint[note], 36);
    if (age >= 290) begin(WALK);
  } else if (act == KNEEL && (age >= 270 || guard_full())) begin(WALK);
}

/* Fix the landing point towards open ground. It never follows a player after the sign appears. */
static void leap(void){
  int a = (guard_way(pl.x, pl.z) + 2048 + guard_random(901) - 450) & ANGLE_MASK;
  int far = 104000 + guard_random(84000);
  int tx = pl.x + fx_mul(fx_cos(a), far);
  int tz = pl.z + fx_mul(fx_sin(a), far);
  guard_inside(&tx, &tz, guard.wide - RADIUS);
  begin(LEAP);
  caught = 0;
  strike = guard_ticks(52);
  struct Zone* n = zone_new(ZONE_RING, RIM, tx, tz, strike, 4, 9, 12500);
  n->r0 = RADIUS;
  n->r = RADIUS + EDGE + BODY_HALF;
  n->half = EDGE;
  n->high = 5 * FIX_ONE;
  n->shown = 0;
  audio_effect(pitch[0], 170);
  hall_light(0xD6B9FF);
}

/* Close the rim only after the impact. A missed jump ends quickly, a catch gives time to turn
 * around and strike. Never push through a block somebody has put down inside. */
static void hops(void){
  if (act == WALK){
    guard_stands(x, z, RADIUS + BODY_HALF);
    if (tolls){
      /* It hangs over the floor and plays, as it did when it still had its legs. */
      height = guard_near(height, 110000, 6500);
      x = guard_near(x, guard.x, 1300);
      z = guard_near(z, guard.z, 1300);
      if (age == 20){
        beat = tolls - 1;
        play();
      }
      if (age == 20 + strike - 1) audio_effect(pitch[note], 222);
      if (age < 20 + strike + 80) return;
      tolls -= 1;
      age = 0;
      return;
    }
    if (age < 75) return;
    zones_clear();
    leap();
    return;
  }
  if (act == LEAP){
    struct Zone* n = &zones[0];
    int left = strike - age;
    x += (n->x - x) / left;
    z += (n->z - z) / left;
    height = 6 * fx_sin(2048 * (left - 1) / strike);
    if (age % 3 == 0) spark(n->x, guard.floor + 10000, n->z, 0, 3000, 0, 0x5DF, 28, 6);
    if (left > 1) return;
    caught = guard_far(x, z) < RADIUS - EDGE - BODY_HALF && pl.y < guard.floor + 2 * FIX_ONE;
    begin(LANDED);
    guard_shake(40);
    audio_effect(pitch[0], 244);
    if (caught) hall_light(0x231732);
    rest = caught ? 235 : 55;
    return;
  }
  if (caught){
    int a = guard_angle(x, z);
    int tx = x + fx_mul(fx_cos(a), WITHIN);
    int tz = z + fx_mul(fx_sin(a), WITHIN);
    if (guard_far(x, z) > WITHIN && body_fits(tx, pl.y, tz, BODY_HALF, BODY_HEIGHT)){
      pl.x = tx;
      pl.z = tz;
    }
    guard_stands(x, z, 67000);
  } else if (age >= 4) guard_stands(x, z, RADIUS + BODY_HALF);
  if (caught && (age >= rest || guard_full())){
    /* It shakes one out, and has its say. */
    caught = 0;
    begin(WALK);
    tolls = 5;
    hall_light(0xD6B9FF);
  } else if (age >= rest) leap();
}

/* The small bells ring even when they are the wrong answer. */
int bells_hit(int which, int harm, int how){
  (void)how;
  if (which < GREAT){
    audio_effect(pitch[which], 215);
    if (act != LISTEN || which != note) return 0;
    kneel();
    return 40;
  }
  if (which == GREAT && act == KNEEL) return harm;
  if (which == CLAPPER && act == LANDED && caught) return harm;
  return -1;
}

/* Start below the floor with the four feet planted. */
void bells_wakes(void){
  x = guard.x;
  z = guard.z;
  height = -10 * FIX_ONE;
  step = 0;
  face = 0;
  caught = 0;
  notes = 3;
  tolls = 0;
  for (int i = 0; i < 4; ++i){
    feet[i].x = feet[i].to_x = x + 4 * fx_cos(i * 1024);
    feet[i].z = feet[i].to_z = z + 4 * fx_sin(i * 1024);
    feet[i].left = feet[i].lift = 0;
  }
  begin(WALK);
  guard_hue = HUE_WHITE;
  guard_bright = 180;
  guard_flesh(BLOCK_COPPER_BLOCK, SFX_HIT_HARD);
}

/* Ring each bell once on the way up, then keep the same beat for every performance. */
void bells_tick(void){
  if (guard.stage == GS_WAKES){
    int t = guard.time;
    if (t > 48) height = guard_near(height, 110000, 7300);
    if (t >= 92 && t < 212 && (t - 92) % 30 == 0){
      note = 3 - (t - 92) / 30;
      audio_effect(pitch[note], 182);
    }
    if (t == 160) hall_light(0xD6B9FF);
    if (t == 218){
      note = -1;
      guard_music(MUSIC_SAND_GUARD_HOLLOW, 1);
    }
    return;
  }
  age += 1;
  guard.least = guard.most * (3 - guard.phase) / 3;
  if (guard.life > 0 && guard.life <= guard.least){
    zones_clear();
    guard_phase(guard.phase + 1);
    guard.least = guard.most * (3 - guard.phase) / 3;
    begin(WALK);
    guard_music(MUSIC_SAND_GUARD_HOLLOW, (1 << guard.phase) - 1);
    guard_shake(40);
    audio_effect(SFX_BODY_FREE, 220);
    if (guard.phase == 3){
      height = 0;
      for (int i = 0; i < 4; ++i) guard_dust(feet[i].x, feet[i].z, BLOCK_COPPER_BLOCK, 15);
    }
  }
  if (guard.phase < 3) tower();
  else hops();
  for (int i = 0; i < 4; ++i){
    guard_part(i, 49000, 114000);
    part_at(i, post_x(i), guard.floor + 30000, post_z(i), guard.phase == 3 ? PART_GONE : act == LISTEN && i == note ? PART_OPEN : PART_SHUT);
  }
  guard_part(GREAT, RADIUS, 220000);
  part_at(GREAT, x, guard.floor + height, z, caught ? PART_GONE : act == KNEEL ? PART_OPEN : PART_SHUT);
  guard_part(CLAPPER, 41000, 85000);
  part_at(CLAPPER, x, guard.floor + 49000, z, caught ? PART_OPEN : PART_GONE);
}

/* One last peal, then six petals of bronze fall away from the clapper. */
void bells_falls(void){
  int t = guard.time;
  guard.from_x = x;
  guard.from_z = z;
  if (t == 1) hall_light(0xF7CFFF);
  guard_makes_room(x, z, 5 * FIX_ONE);
  if (t <= 120 && t % 30 == 0){
    int i = 4 - t / 30;
    audio_effect(pitch[i], 210);
    spark_burst(x, guard.floor + 2 * FIX_ONE, z, glint[i], 35, 6000, 7);
  }
  if (t > 180) height -= 2800;
}

/* Feet are world anchors. The yokes are always relative to the hall. */
void bells_shift(int dx, int dz){
  x -= dx;
  z -= dz;
  for (int i = 0; i < 4; ++i){
    feet[i].x -= dx;
    feet[i].z -= dz;
    feet[i].to_x -= dx;
    feet[i].to_z -= dz;
  }
}

/* The leg bends outwards. Pick the nearest of the seven elevations for each three-block bone. */
static void leg(struct Frame* f, int i){
  struct Stilt* p = &feet[i];
  int tx = x + fx_mul(fx_cos(i * 1024), 164000);
  int tz = z + fx_mul(fx_sin(i * 1024), 164000);
  int far = fx_hypot(tx - p->x, tz - p->z);
  int a = fx_atan2((tz - p->z) >> 4, (tx - p->x) >> 4);
  int rise = height + 175000 - p->lift;
  int low = fx_clamp((fx_atan2(rise >> 4, far >> 4) + 85) / 171, 0, 6);
  int reach = fx_hypot(far, rise);
  int bend = 0;
  while (bend < 5 && reach < 6 * fx_cos(bend * 171 + 85)) bend += 1;
  int shin = low + bend;
  int thigh = fx_max(low - bend, 0);
  int ky = p->lift + 3 * fx_sin(shin * 171);
  int kx = p->x + fx_mul(fx_cos(a), 3 * fx_cos(shin * 171));
  int kz = p->z + fx_mul(fx_sin(a), 3 * fx_cos(shin * 171));
  guard_model(f, MODEL_BELL_STRUT, shin > 6 ? 12 - shin : shin, p->x, guard.floor + p->lift, p->z, a + (shin > 6 ? 2048 : 0), 0);
  guard_model(f, MODEL_BELL_STRUT, POSE_BELL_STRUT_THIGH + thigh, kx, guard.floor + ky, kz, a, 0);
}

/* Rings rise or skim the floor. A beam of green sparks shows the lane edge-on. */
static void wave(struct Frame* f, struct Zone* n){
  int left = zone_comes(n);
  if (n->name == RIM){
    if (left) sign_draw(f, MODEL_SIGN_RIM, left < 7 ? 3 : n->time * 3 / (n->sign - 6), n->x, n->z, 0);
  } else if (n->name == DROP){
    guard_model(f, MODEL_BELL_DROP, 0, n->x, guard.floor + left * left * 108, n->z, g_ticks * 30, 2);
  } else if (n->name == LANE){
    for (int d = g_ticks % 4 * 8000; d < n->r; d += left ? 64000 : 18000)
      mob_spot(f, n->x + fx_mul(fx_cos(n->yaw), d), guard.floor + FIX_ONE, n->z + fx_mul(fx_sin(n->yaw), d), left ? 4 : 16, glint[LANE], 4);
  } else {
    int r = n->r0 + fx_max(0, n->time - n->sign) * n->speed;
    int y = guard.floor + (n->name == HIGH ? n->low + 15000 : 18000);
    for (int i = 0; i < 64; ++i){
      int a = (i * 64 + g_ticks * 3) & ANGLE_MASK;
      mob_spot(f, n->x + fx_mul(fx_cos(a), r), y, n->z + fx_mul(fx_sin(a), r), left ? 6 : 14, left && left < 7 ? 0xFFF : glint[n->name], 4);
    }
  }
}

/* Only the clapper shines inside. The tower and yokes are gone once the stilts break. */
void bells_draw(struct Frame* f){
  if (guard.stage == GS_WAKES && guard.time < 48) return;
  if (guard.stage == GS_FALLS && guard.time > 280) return;
  int y = guard.floor + height;
  int pose = POSE_BELL_GREAT_HANGS + (act == KNEEL ? 2 : 0) + (note == LOW);
  int swing = g_ticks / 9 & 1;
  if (guard.stage == GS_FALLS) pose = POSE_BELL_GREAT_OPENS + (guard.time > 90) + (guard.time > 132);
  else if (guard.phase == 3){
    pose = POSE_BELL_GREAT_BARE + (act == LEAP);
    guard_model(f, MODEL_BELL_CLAPPER, 1, x, y, z, guard_angle(x, z), part_flash(CLAPPER) ? 1 : 0);
  } else {
    int high[3] = {310000, 442000, 540000};
    for (int i = 0; i < 3; ++i){
      int lit = note == i + 1;
      guard_model(f, MODEL_BELL_TWO + i, lit ? 4 + swing : 0, x, y + high[i], z, face + 1024, lit ? 2 : 0);
    }
    if (height > -FIX_ONE){
      guard_model(f, MODEL_BELL_RING, 0, x, y + 175000, z, 512, 0);
      for (int i = 0; i < 4; ++i) leg(f, i);
    }
    for (int i = 0; i < 4; ++i){
      int lit = act == LISTEN && i == note;
      guard_model(f, MODEL_BELL_POST, i + (lit ? 4 + 4 * swing : 0), post_x(i), guard.floor, post_z(i), i * 1024 + 2560, lit ? 2 : 0);
    }
  }
  guard_model(f, MODEL_BELL_GREAT, pose, x, y, z, face, part_flash(GREAT) ? 2 : 0);
  for (int i = 0; i < ZONES; ++i) if (zones[i].shape) wave(f, &zones[i]);
}

/* A player who knows the trick runs into the open centre as soon as the rim is visible. */
void bells_advice(struct Advice* a){
  if (act != LEAP) return;
  a->go = 1;
  a->x = zones[0].x;
  a->z = zones[0].z;
  a->near = WITHIN;
}
