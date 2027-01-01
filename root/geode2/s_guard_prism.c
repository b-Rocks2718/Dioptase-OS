/* The Prism has one eye and six colours. Its lighthouse beam stops at the four mirrors.
 * Turn one to send the light back. When it splits, look for a shadow. At the end there is
 * nothing left above the glass but the place in the air where the eye ought to be. */
#include "s_guard.h"

#define EYE 6
#define COLOURS 6
#define MIRRORS 4
#define LIGHTHOUSE 6
#define CROSS 7
#define WATCH 0
#define RETURN 1
#define SHINE 2
#define WAIT 3
#define BREAK 4
#define DIVE 5
#define DISTANCE (7 * FIX_ONE)
#define SWEEP_STEP 8
#define QUARTER 128                 /* 1024 angle units at eight per tick */
#define GLASS_RADIUS 8

static int x;
static int z;
static int from_x;
static int from_z;
static int to_x;
static int to_z;
static int act;
static int age;
static int target;
static int turned[MIRRORS];
static int broken[COLOURS];
static int colour[COLOURS] = {0x44F, 0x28F, 0x5FF, 0x9F4, 0xFA3, 0xF6B};
static int wants;                    /* so often the light has to come back until the eye opens: once, then twice, then three times */
static int returned;
static int crossings;                /* of the light that are still to come before the eye rises */
static int real;
static int singer;
static int songs;                    /* since the last split: three others have theirs before the true one */
static int turn;
static int yaw;
static int ray;
static int windup;

/* Pale stone takes a dark shadow well. The centre becomes glass in the last movement. */
void prism_floor(int dx, int dz, int* type){
  *type = (dx == 0 || dz == 0) ? BLOCK_TIDESTONE : BLOCK_MARBLE;
}

/* Mirrors and kites both stand on this circle, in groups of four and six respectively. */
static int angle(int i){ return guard.phase == 1 ? i * 1024 + 512 : (turn + i * 4096 / COLOURS) & ANGLE_MASK; }
/* The stands are relative to the hall even when the window moves. */
static int stand_x(int i){ return guard.x + 7 * fx_cos(angle(i)); }
/* Each ray points from the centre through a stand. */
static int stand_z(int i){ return guard.z + 7 * fx_sin(angle(i)); }

/* Every change of movement retires the old hazards before putting down the next sign. */
static void begin(int next){
  act = next;
  age = 0;
}

/* A quarter-turn starts just beyond the previous mirror. The hot line grows brighter
 * while the eye takes aim. A turned mirror is remembered until the light reaches it. */
static void sweep(void){
  begin(SHINE);
  target = (target + 1) & 3;
  windup = guard_ticks(66);
  yaw = (angle(target) - 1024) & ANGLE_MASK;
  struct Zone* n = zone_new(ZONE_SWEEP, LIGHTHOUSE, guard.x, guard.z, windup, QUARTER + 1, 8, 8700);
  n->yaw = yaw;
  n->speed = SWEEP_STEP;
  n->r0 = 110000;
  n->r = DISTANCE;
  n->half = 44000;
  ray = zone_index(n);
  audio_effect(SFX_SPINDLE_EYE, 200);
}

/* Clip both the visible ray and its hit area at the glass. The dark wedge behind a pane
 * is safe even when the player has not turned it. */
static void lighthouse(void){
  guard_stands(guard.x, guard.z, 150000);
  if (act == WATCH){
    if (age >= 56) sweep();
  } else if (act == SHINE){
    struct Zone* n = &zones[ray];
    int t = n->time + 1 - windup;
    yaw = (n->yaw + fx_max(0, t) * SWEEP_STEP) & ANGLE_MASK;
    int off = (yaw - 512) & 1023;
    n->r = fx_min(off, 1024 - off) <= 174 ? DISTANCE : guard.wide + 2 * FIX_ONE;
    if (!t) audio_effect(SFX_SPINDLE_BOLT, 220);
    if (t >= QUARTER){
      if (turned[target]){
        turned[target] = 0;
        zones_clear();
        begin(RETURN);
        audio_effect(SFX_BRITTLE_SING_3, 210);
      } else begin(WATCH);
    }
  } else if (act == RETURN){
    if (age % 2 == 0) spark_fly(stand_x(target), guard.floor + 140000, stand_z(target), x, guard.floor + 140000, z, 0xFFF, 18);
    if (age >= 22){
      returned += 1;
      begin(returned < wants ? WATCH : WAIT);
      guard_shake(23);
      guard.life = fx_max(guard.least, guard.life - 28);
      spark_burst(x, guard.floor + 140000, z, 0x6DF, 25, 7800, 6);
    }
  } else if (age >= 250 || guard_full()){
    returned = 0;
    wants = fx_min(wants + 1, 3);
    begin(WATCH);
  } else if (returned && age % 3 == 0) spark(x + guard_random(90000) - 45000, guard.floor + 90000, z + guard_random(90000) - 45000, 0, 1500, 0, 0x5DF, 24, 6);
  if (act != WAIT && returned && age % 4 == 0) spark(x + guard_random(120000) - 60000, guard.floor + 90000 + guard_random(100000), z + guard_random(120000) - 60000, 0, 1500, 0, 0x5DF, 24, 7);
  /* From a mirror that has been turned a thread of gold leads to the eye until the light has gone
   * that way: one sees what is going to happen. */
  for (int i = 0; i < MIRRORS; ++i) if (turned[i] && g_ticks % 5 == 0) spark_fly(stand_x(i), guard.floor + 140000, stand_z(i), x, guard.floor + 140000, z, 0x5DF, 26);
  for (int i = 0; i < MIRRORS; ++i){
    int next = act == SHINE ? target : (target + 1) & 3;
    guard_part(i, 89000, 215000);
    part_at(i, stand_x(i), guard.floor, stand_z(i), (act == SHINE || act == WATCH) && i == next && !turned[i] ? PART_BARE : PART_SHUT);
  }
}

/* A bright seam cuts straight ahead. Two of these can make a fork or a crossing. */
static void lane(int name, int sx, int sz, int a, int half){
  struct Zone* n = zone_new(ZONE_LANE, name, sx, sz, windup, 10, name == CROSS ? 9 : 7, 7500);
  n->yaw = a & ANGLE_MASK;
  n->r = hall_reach(sx, sz, n->yaw, 0, 2 * guard.wide);
  n->half = half;
}

/* Red falls, orange forks, yellow cuts wide, green travels low, blue flashes twice across
 * the same point and violet leaves just the centre of a ring safe at close range. */
static void light(int i){
  int sx = stand_x(i);
  int sz = stand_z(i);
  int a = guard_angle(sx, sz);
  struct Zone* n;
  windup = guard_ticks(57);
  audio_effect(SFX_BRITTLE_SING_0 + (i & 3), 188);
  if (i == 0){
    n = zone_new(ZONE_DISC, i, pl.x, pl.z, windup, 8, 8, 8600);
    n->r = 176000;
    n->high = 5 * FIX_ONE;
  } else if (i == 1){
    lane(i, sx, sz, a - 125, 46000);
    lane(i, sx, sz, a + 125, 46000);
  } else if (i == 2) lane(i, sx, sz, a, 94000);
  else if (i == 3){
    n = zone_new(ZONE_RING, i, sx, sz, windup, 75, 7, 6800);
    n->r0 = 100000;
    n->r = 2 * guard.wide;
    n->speed = 18500;
    n->high = 31500;
  } else if (i == 4){
    lane(i, sx, sz, a, 60000);
    windup += 36;
    lane(i, sx, sz, a + 128, 60000);
  } else {
    n = zone_new(ZONE_RING, i, sx, sz, windup, 9, 8, 8300);
    n->r0 = 170000;
    n->r = 240000;
    n->half = 36000;
    n->shown = 0;
  }
}

/* A missed or broken decoy cannot take the real one's place until the next split. */
static void split(void){
  for (int i = 0; i < COLOURS; ++i) broken[i] = 0;
  /* Three others at least have their turn first. */
  real = (singer + 4 + guard_random(2)) % COLOURS;
  turn = guard_random(680);
  songs = 0;
  begin(WATCH);
  audio_effect(SFX_SHARD_CURLS, 184);
}

/* The real kite keeps its shadow through the attack and opens after it. */
static void colours(void){
  if (act == WATCH && age >= 52){
    int others = 0;
    for (int i = 0; i < COLOURS; ++i) others += i != real && !broken[i];
    singer = (singer + 1) % COLOURS;
    while (broken[singer] || (singer == real && songs < 3 && others)) singer = (singer + 1) % COLOURS;
    songs += 1;
    begin(SHINE);
    light(singer);
  } else if (act == SHINE && age >= windup + 24) begin(WAIT);
  else if (act == WAIT && (age >= 240 || guard_full())) split();
  for (int i = 0; i < COLOURS; ++i){
    guard_part(i, 76000, 212000);
    int state = broken[i] ? PART_GONE : i != real ? PART_BARE : act == WAIT ? PART_OPEN : PART_SHUT;
    part_at(i, stand_x(i), guard.floor + 27000, stand_z(i), state);
  }
}

/* Replace the stone a strip at a time. There is three blocks' clearance below the glass
 * and a solid backing. All these cells are inside even the smallest hall's original shell. */
static void glass(int dx){
  for (int dz = -GLASS_RADIUS; dz <= GLASS_RADIUS; ++dz){
    if (dx * dx + dz * dz > GLASS_RADIUS * GLASS_RADIUS) continue;
    hall_build(dx, -1, dz, BLOCK_GLASS);
    for (int dy = -4; dy <= -2; ++dy) hall_build(dx, dy, dz, BLOCK_AIR);
    hall_build(dx, -5, dz, BLOCK_NIGHTGLASS);
  }
}

/* The reflected eye swims to a new point. Light crosses the glass through the place
 * the player occupied at the end of the glide. Its origin is exposed afterwards. */
static void reflection(void){
  if (act == WATCH || (act == WAIT && (age >= 220 || guard_full()))){
    from_x = x;
    from_z = z;
    int a = (guard_way(x, z) + 2048 + guard_random(1450) - 725) & ANGLE_MASK;
    to_x = guard.x + 5 * fx_cos(a);
    to_z = guard.z + 5 * fx_sin(a);
    begin(DIVE);
    audio_effect(SFX_BRITTLE_SING_1, 140);
  } else if (act == DIVE){
    int t = (FIX_ONE - fx_cos(age * 2048 / 94)) >> 9;
    x = from_x + (to_x - from_x) * t / 256;
    z = from_z + (to_z - from_z) * t / 256;
    if (age == 94){
      begin(SHINE);
      windup = guard_ticks(65);
      int a = guard_angle(x, z);
      lane(CROSS, x, z, a, 68000);
      int b = (a + 1024) & ANGLE_MASK;
      lane(CROSS, pl.x - 5 * fx_cos(b), pl.z - 5 * fx_sin(b), b, 49000);
      audio_effect(SFX_SPINDLE_EYE, 215);
    }
  } else if (act == SHINE && age >= windup + 16){
    if (crossings > 0){
      crossings -= 1;
      begin(WATCH);
    } else {
      crossings = 5;
      begin(WAIT);
    }
  }
  if (age % 4 == 0) spark(x, guard.floor, z, 0, 2400, 0, act == WAIT ? 0x5DF : 0xFFF, 21, 4);
}

/* The mirrors turn with one touch. A false colour breaks harmlessly. Only a returning
 * beam, a shadow's owner or the empty place above the image can cost it life. */
int prism_hit(int which, int harm, int how){
  (void)how;
  if (which == EYE) return act == WAIT ? harm : -1;
  if (guard.phase == 1){
    if (!turned[which]){
      turned[which] = 1;
      audio_effect(SFX_BRITTLE_SING_2, 210);
      spark_burst(stand_x(which), guard.floor + 140000, stand_z(which), 0x5DF, 15, 6000, 6);
    }
    return 0;
  }
  if (which == real) return act == WAIT ? harm : -1;
  if (broken[which]) return 0;
  /* Every false one that is gone brings the turn of the true one nearer. */
  if (which == singer && act == SHINE){
    zones_clear();
    begin(WATCH);
  }
  broken[which] = 1;
  part_at(which, stand_x(which), guard.floor, stand_z(which), PART_GONE);
  audio_effect(SFX_BRITTLE_BREAK, 200);
  spark_burst(stand_x(which), guard.floor + 140000, stand_z(which), colour[which], 30, 8500, 7);
  return 0;
}

/* Assemble the colours over the heart, looking along the first ray. */
void prism_wakes(void){
  x = from_x = to_x = guard.x;
  z = from_z = to_z = guard.z;
  yaw = 0;
  target = 0;
  real = 0;
  singer = 0;
  turn = 0;
  wants = 1;
  returned = 0;
  crossings = 0;
  for (int i = 0; i < MIRRORS; ++i) turned[i] = 0;
  guard_hue = HUE_WHITE;
  guard_bright = 182;
  guard_flesh(BLOCK_CRYSTAL_OPAL, SFX_BREAK_CRYSTAL);
  begin(WATCH);
}

/* More of the life goes into the fast returns. Finding the shadow and following the
 * reflection take longer per blow, especially when several false colours are still up. */
static int remaining(void){
  return guard.most * (guard.phase == 1 ? 60 : guard.phase == 2 ? 24 : 0) / 100;
}

/* Give the new floor and the new bodies time to settle before aiming the first ray. */
void prism_tick(void){
  if (guard.stage == GS_WAKES){
    yaw = guard_angle(x, z);
    if (guard.time == 91) hall_light(0xADB8FF);
    if (guard.time == 164) guard_music(MUSIC_SAND_GUARD_HOLLOW, 1);
    return;
  }
  guard.least = remaining();
  if (guard.life && guard.life <= guard.least){
    guard_phase(guard.phase + 1);
    guard.least = remaining();
    guard_music(MUSIC_SAND_GUARD_HOLLOW, (1 << guard.phase) - 1);
    begin(BREAK);
    zones_clear();
    for (int i = 0; i < COLOURS; ++i) part_at(i, x, guard.floor, z, PART_GONE);
    audio_effect(SFX_BRITTLE_BREAK, 235);
    for (int i = 0; i < COLOURS; ++i) spark_burst(x, guard.floor + 150000, z, colour[i], 11, 11000, 6);
    hall_light(guard.phase == 2 ? 0xFFF6FA : 0x9488ED);
  }
  age += 1;
  if (act == BREAK){
    if (guard.phase == 3 && age <= 2 * GLASS_RADIUS + 1) glass(age - GLASS_RADIUS - 1);
    if (age >= 70){
      if (guard.phase == 2) split();
      else begin(WATCH);
    }
  } else if (guard.phase == 1) lighthouse();
  else if (guard.phase == 2) colours();
  else reflection();
  guard_part(EYE, guard.phase == 1 ? 126000 : 93000, guard.phase == 1 ? 260000 : 61000);
  part_at(EYE, x, guard.floor, z, guard.phase == 2 || act == BREAK ? PART_GONE : act == WAIT ? PART_OPEN : PART_SHUT);
}

/* All six colours return to a single white point. */
void prism_falls(void){
  guard.from_x = x;
  guard.from_z = z;
  if (guard.time == 1) hall_light(0xFFFFFF);
  if (guard.time == 180){
    spark_burst(x, guard.floor + 3 * FIX_ONE, z, 0xFFF, 75, 9500, 7);
    audio_effect(SFX_SHARD_SHOTS, 220);
  }
}

/* The endpoints of a glide are window positions just like the image itself. */
void prism_shift(int dx, int dz){
  x -= dx;
  z -= dz;
  from_x -= dx;
  from_z -= dz;
  to_x -= dx;
  to_z -= dz;
}

/* The warning and the live beam use the same ray. A fan of arrows leads towards the
 * next mirror and a stream of white light runs back to the eye when it turns. */
static void beam(struct Frame* f){
  if (act != SHINE && act != RETURN) return;
  int left = act == RETURN ? 0 : zone_comes(&zones[ray]);
  int reach = act == RETURN ? DISTANCE : zones[ray].r;
  int c = fx_cos(yaw);
  int s = fx_sin(yaw);
  if (left){
    int stage = left < 7 ? 3 : (windup - left) * 3 / (windup - 6);
    for (int i = 0; i < 5; ++i){
      int a = (yaw + i * 200) & ANGLE_MASK;
      sign_draw(f, MODEL_SIGN_ARROW, stage, x + 5 * fx_cos(a), z + 5 * fx_sin(a), a + 1024);
    }
  }
  for (int d = 100000; d < reach; d += left ? 36000 : 14000)
    mob_spot(f, x + fx_mul(c, d), guard.floor + 103000, z + fx_mul(s, d), left ? 6 : 19, act == RETURN ? 0xFFF : 0x4BF, 5);
}

/* An edge-on view of the travelling ring, the violet rim and the flashes of the lanes. */
static void ray_draw(struct Frame* f, struct Zone* n){
  int left = zone_comes(n);
  if (n->name == 5){
    if (left) sign_draw(f, MODEL_SIGN_RIM, left < 7 ? 3 : n->time * 3 / (windup - 6), n->x, n->z, 0);
  } else if (n->name == 3){
    int r = n->r0 + fx_max(n->time - n->sign, 0) * n->speed;
    for (int i = 0; i < 48; ++i){
      int a = i * 4096 / 48;
      mob_spot(f, n->x + fx_mul(r, fx_cos(a)), guard.floor + 17000, n->z + fx_mul(r, fx_sin(a)), left ? 4 : 12, colour[3], 4);
    }
  } else if (!left && n->shape == ZONE_LANE){
    for (int d = 0; d < n->r; d += 23800)
      mob_spot(f, n->x + fx_mul(d, fx_cos(n->yaw)), guard.floor + FIX_ONE, n->z + fx_mul(d, fx_sin(n->yaw)), 15, n->name == CROSS ? 0xFFF : colour[n->name], 5);
  } else if (!left) mob_spot(f, n->x, guard.floor + FIX_ONE, n->z, 56, colour[0], 6);
}

/* The shadow is an opaque silhouette. In the last movement nothing marks the empty
 * air except motes rising straight out of the inverted image. */
void prism_draw(struct Frame* f){
  if (guard.stage == GS_FALLS){
    if (guard.time > 195) return;
    int r = fx_max(0, 7 * FIX_ONE - guard.time * 2500);
    for (int i = 0; i < 72; ++i){
      int a = (i * 4096 / 72 + guard.time * 11) & ANGLE_MASK;
      mob_spot(f, x + fx_mul(r, fx_cos(a)), guard.floor + 3 * FIX_ONE + fx_mul(r / 2, fx_sin(a)), z + fx_mul(r, fx_sin(a)), 14, colour[i / 12], 5);
    }
    guard_model(f, MODEL_PRISM_EYE, 0, x, guard.floor, z, guard_angle(x, z), guard.time > 163 ? 1 : 2);
    return;
  }
  if (guard.stage == GS_WAKES && guard.time < 72) return;
  if (guard.phase == 1){
    int h = guard.stage == GS_WAKES ? fx_min(0, (guard.time - 162) * 5000) : 0;
    int face = act == WAIT ? guard_angle(x, z) : yaw;
    guard_model(f, MODEL_PRISM_EYE, act == WAIT, x, guard.floor + h, z, face, part_flash(EYE) ? 2 : 0);
    for (int i = 0; i < MIRRORS; ++i){
      int lit = i == (act == SHINE ? target : (target + 1) & 3);
      guard_model(f, MODEL_PRISM_PANE, turned[i], stand_x(i), guard.floor, stand_z(i), angle(i) + (turned[i] ? 0 : 430), lit ? 2 : 0);
      if (lit) mob_spot(f, stand_x(i), guard.floor + 320000, stand_z(i), 20, 0x5DF, 5);
    }
    beam(f);
  } else if (guard.phase == 2 && act != BREAK){
    sign_draw(f, MODEL_PRISM_SHADE, 0, stand_x(real), stand_z(real), angle(real));
    for (int i = 0; i < COLOURS; ++i){
      if (broken[i]) continue;
      int h = 35000 + (fx_sin((g_ticks * 24 + i * 680) & ANGLE_MASK) >> 2);
      guard_model(f, MODEL_PRISM_KITE, i, stand_x(i), guard.floor + h, stand_z(i), guard_angle(stand_x(i), stand_z(i)), part_flash(i) ? 1 : 0);
      if ((act == SHINE && singer == i) || (act == WAIT && real == i))
        mob_spot(f, stand_x(i), guard.floor + 166000, stand_z(i), 33, act == WAIT ? 0x5DF : colour[i], 5);
    }
  } else if (guard.phase == 3){
    guard_model(f, MODEL_PRISM_IMAGE, act == WAIT, x, guard.floor - 4 * FIX_ONE, z, g_ticks * 9, part_flash(EYE) ? 1 : 2);
    if (act == WAIT) mob_spot(f, x, guard.floor + 18000, z, 15, 0x5DF, 5);
  }
  if (guard.phase > 1) for (int i = 0; i < ZONES; ++i) if (zones[i].shape) ray_draw(f, &zones[i]);
}

/* Learn the shadow before the opening and approach it as the colour prepares its blow. */
void prism_advice(struct Advice* a){
  if (guard.phase == 2 && act != BREAK && act != WAIT){
    a->go = 1;
    a->x = stand_x(real);
    a->z = stand_z(real);
    a->near = 2 * FIX_ONE;
  }
}
