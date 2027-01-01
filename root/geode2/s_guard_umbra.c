/* Umbra is solid only where there is light. At first it must bend over a lantern to drink.
 * When only one light is left, fingers coming out of the ground try to take it. Then the
 * whole roof is one shadow. Free the lights, fold by fold, until only a small hood is left. */
#include "s_guard.h"

#define LAMPS 4
#define HOOD 4                     /* the other parts are the four lamps */
#define POOL 211000                /* inside the scalloped edge at 13 voxels, four per block */
#define REACHING 1
#define GRASP 2
#define RAKE 3
#define POUNCE 4
#define SEEK 0
#define DRINK 1
#define MOVE 2
#define REACH_OUT 3
#define PALM 4
#define DOME 5
#define RUN 6
#define CURL 7

static int x;
static int z;
static int lamp_x;
static int lamp_z;
static int goal_x;
static int goal_z;
static int target;
static int lit[LAMPS];
static int bound[LAMPS];
static int act;
static int age;
static int sign_time;
static int count;
static int verse;                    /* blows that come before it drinks, holds or lies still again */
static int last;
static int face;
static int turn;
static int drift;
static int caught;
static int reach_zone;
static int darkness[5] = {0x241C38, 0x4C395B, 0x785983, 0xB5869F, 0xE8BEAF};

/* Pale stepping stones lead to each of the four lamps even during a blackout. */
void umbra_floor(int dx, int dz, int* type){
  int r = dx * dx + dz * dz;
  *type = fx_abs(dx) == fx_abs(dz) && r <= 72 ? BLOCK_TIDESTONE : r < 12 ? BLOCK_HOLLOWBRICK : BLOCK_DEEP_BRICK;
}

/* Each lamp has a permanent place on the diagonal and a place in the shrinking canopy. */
static int side_x(int i){ return i == 0 || i == 3 ? 1 : -1; }
/* Opposite lanterns stand on opposite sides of both axes. */
static int side_z(int i){ return i < 2 ? 1 : -1; }

/* In the dome each released light takes a fold of darkness away with it. */
static int span(void){ return guard.phase == 3 ? 5 * FIX_ONE - count * 37000 : 5 * FIX_ONE; }
/* The folds draw together while the rescued lamps return to their original positions. */
static int hook_x(int i){ return guard.x + side_x(i) * span(); }
/* The positions follow the hall when it crosses a tile boundary. */
static int hook_z(int i){ return guard.z + side_z(i) * span(); }

/* Change the number of real lights and the colour of the surrounding crystal together. */
static void kindle(int i, int on){
  if (lit[i] == on) return;
  lit[i] = on;
  count += on ? 1 : -1;
  int dx = side_x(i) * 5;
  int dz = side_z(i) * 5;
  hall_build(dx, -1, dz, on ? BLOCK_LAMP_YELLOW : BLOCK_TIDESTONE);
  hall_light(darkness[count]);
  audio_effect(on ? SFX_LAMP_ON : SFX_LAMP_FADE, 220);
  spark_burst(guard.x + dx * FIX_ONE, guard.floor + FIX_ONE, guard.z + dz * FIX_ONE, on ? 0x6DF : 0xC7A, 22, 5500, 5);
}

/* The starting tick of each movement is also the tick its warning is laid down. */
static void begin(int next){
  act = next;
  age = 0;
}

/* Hands rise where somebody stood when the fingers first scratched the floor. */
static void grasp(int name, int ticks){
  struct Zone* n = zone_new(ZONE_DISC, name, pl.x, pl.z, guard_ticks(ticks), 9, 8, 9100);
  n->r = 171000;
  n->high = 4 * FIX_ONE;
  audio_effect(SFX_ECHO_LIFTS, 200);
}

/* A trail leads from the eyes to the next lit cage. With no light the eyes keep circling
 * until a player strikes any cage. No damage or particular weapon is needed to relight it. */
static void seek(void){
  begin(SEEK);
  target = -1;
  for (int j = 1; j <= LAMPS; ++j){
    int i = (last + j) & 3;
    if (!lit[i]) continue;
    target = i;
    last = i;
    goal_x = guard.x + side_x(i) * 3 * FIX_ONE;
    goal_z = guard.z + side_z(i) * 3 * FIX_ONE;
    break;
  }
  grasp(REACHING, 63);
}

/* Before drinking it sends a claw straight out of the pool. The warm throat is exposed
 * after the claw passes. An unlit cage is always a valid target. */
static void feed(void){
  if (act == SEEK){
    if (target < 0){
      x = guard.x + 4 * fx_cos(guard.time * 8 & ANGLE_MASK);
      z = guard.z + 4 * fx_sin(guard.time * 8 & ANGLE_MASK);
      if (count || age > 145){
        zones_clear();
        seek();
      }
    } else {
      int left = 122 - age;
      x += (goal_x - x) / left;
      z += (goal_z - z) / left;
      if (age % 7 == 0) spark_fly(x, guard.floor + 160000, z, hook_x(target), guard.floor + FIX_ONE, hook_z(target), 0xE9B, 30);
      if (left == 1){
        begin(DRINK);
        face = guard_angle(x, z);
        sign_time = guard_ticks(54);
        struct Zone* n = zone_new(ZONE_LANE, RAKE, x, z, sign_time, 9, 7, 8800);
        n->yaw = face;
        n->r = hall_reach(x, z, face, 0, 2 * guard.wide);
        n->half = 73000;
        audio_effect(SFX_GLOOM_SIGN, 210);
      }
    }
  } else {
    guard_stands(x, z, 118000);
    if (age == sign_time - 1) audio_effect(SFX_GLOOM_DART, 230);
    if (verse > 0 && age >= sign_time + 9){
      /* Only a claw this time: it goes on to the next light. */
      verse -= 1;
      seek();
      return;
    }
    if (age == sign_time + 10) audio_effect(SFX_QUEEN_DRINK, 190);
    if (age > sign_time && !(age & 3))
      spark_fly(hook_x(target), guard.floor + 110000, hook_z(target), x, guard.floor + 100000, z, 0x6DF, 24);
    if (age >= sign_time + 250 || guard_full()){
      kindle(target, 0);
      verse = 4;
      seek();
    }
  }
  for (int i = 0; i < LAMPS; ++i){
    guard_part(i, 65000, 180000);
    part_at(i, hook_x(i), guard.floor, hook_z(i), !lit[i] && act == SEEK ? PART_BARE : PART_SHUT);
  }
}

/* The last light floats from pool to pool. Its path is continuous across a turn boundary. */
static void float_light(void){
  begin(MOVE);
  drift = guard_random(2) ? 9 : -9;
}

/* Fingers outside the circle, then a long arm into its centre. The hand has to stay
 * solid in the pool while it tries to close around the lamp. */
static void hunt(void){
  if (act == MOVE){
    turn = (turn + drift) & ANGLE_MASK;
    lamp_x = guard.x + 5 * fx_cos(turn);
    lamp_z = guard.z + 5 * fx_sin(turn);
    if (age % 80 == 40 && age < 137 + verse * 90 && guard_far(lamp_x, lamp_z) > POOL) grasp(GRASP, 61);
    if (age >= 137 + verse * 90){
      begin(REACH_OUT);
      sign_time = guard_ticks(68);
      struct Zone* n = zone_new(ZONE_LANE, RAKE, guard.x, guard.z, sign_time, 12, 9, 10800);
      n->yaw = turn;
      n->r = 7 * FIX_ONE;
      n->half = 94000;
      reach_zone = zone_index(n);
      audio_effect(SFX_ECHO_FORMS, 215);
    }
  } else if (act == REACH_OUT){
    struct Zone* n = &zones[reach_zone];
    int t = fx_clamp(age - sign_time + 1, 0, 12);
    x = guard.x + (lamp_x - guard.x) * t / 12;
    z = guard.z + (lamp_z - guard.z) * t / 12;
    if (n->time == sign_time - 2) audio_effect(SFX_CLOD_SLAM, 225);
    if (t == 12){
      begin(PALM);
      spark_burst(x, guard.floor + FIX_ONE, z, 0x5DF, 18, 6000, 6);
    }
  } else {
    guard_stands(x, z, 92000);
    if (age > 225 || guard_full()){
      verse = 5;
      float_light();
    }
  }
}

/* From one dark corner to the next. The small remnant pauses after its pounce and
 * cannot flee farther than the bare floor or keep a player against the crystal. */
static void flee(void){
  begin(RUN);
  int a = (guard_way(pl.x, pl.z) + 2048 + guard_random(1200) - 600) & ANGLE_MASK;
  goal_x = guard.x + 8 * fx_cos(a);
  goal_z = guard.z + 8 * fx_sin(a);
  grasp(POUNCE, 65);
}

/* A pool that still hangs in the canopy is a separate weak point. Breaking all four
 * leaves just the last fraction of life in the small hood. */
static void canopy(void){
  for (int i = 0; i < LAMPS; ++i){
    guard_part(i, 83000, 215000);
    part_at(i, hook_x(i), guard.floor + 18000, hook_z(i), lit[i] ? PART_GONE : PART_OPEN);
  }
  if (act == DOME){
    if (count == LAMPS){
      zones_clear();
      flee();
    } else if (age % 256 == 33) grasp(GRASP, 60);
    else if (age % 256 == 161){
      /* Each remaining fold can reach once across the floor before the next hand rises. */
      int i = age / 256 & 3;
      while (lit[i]) i = (i + 1) & 3;
      int a = guard_angle(hook_x(i), hook_z(i));
      struct Zone* n = zone_new(ZONE_LANE, RAKE, hook_x(i), hook_z(i), guard_ticks(62), 12, 8, 9600);
      n->yaw = a;
      n->r = hall_reach(n->x, n->z, a, 0, 2 * guard.wide);
      n->half = 94000;
      audio_effect(SFX_GLOOM_SIGN, 215);
    }
  } else if (act == RUN){
    int left = 123 - age;
    x += (goal_x - x) / left;
    z += (goal_z - z) / left;
    if (left == 1){
      if (verse > 0){
        verse -= 1;
        flee();
      } else begin(CURL);
    }
  } else if (age >= 235 || guard_full()){
    verse = 4;
    flee();
  }
}

/* Lanterns give exactly their share of the remaining life, even on a heavy blow.
 * A second hit in the same tick cannot release the same lamp twice. */
int umbra_hit(int which, int harm, int how){
  (void)how;
  if (which == HOOD) return caught ? harm : -1;
  if (lit[which]) return -1;
  if (guard.phase == 1){
    kindle(which, 1);
    return 0;
  }
  if (guard.phase != 3 || act != DOME) return -1;
  int loss = fx_min(harm, bound[which]);
  bound[which] -= loss;
  if (!bound[which]){
    spark_fly(hook_x(which), guard.floor + 2 * FIX_ONE, hook_z(which), guard.x + side_x(which) * 5 * FIX_ONE,
      guard.floor + FIX_ONE, guard.z + side_z(which) * 5 * FIX_ONE, 0x6DF, 24);
    kindle(which, 1);
    guard_shake(28);
    part_at(which, x, guard.floor, z, PART_GONE);
  }
  return loss;
}

/* Start the eyes in the middle. The floor lamps come on in sequence after the floor spreads. */
void umbra_wakes(void){
  x = goal_x = lamp_x = guard.x;
  z = goal_z = lamp_z = guard.z;
  target = -1;
  last = 0;
  face = 0;
  turn = 0;
  count = 0;
  verse = 0;
  caught = 0;
  for (int i = 0; i < LAMPS; ++i){
    lit[i] = 0;
    bound[i] = guard.most / 30;
  }
  begin(SEEK);
  guard_hue = HUE_WHITE;
  guard_bright = 176;
  guard_flesh(BLOCK_CLOTH_BLACK, SFX_HIT);
}

/* All stationary lights go into the hood. The same positions are used again when freed. */
static void change(void){
  zones_clear();
  guard_phase(guard.phase + 1);
  guard.least = guard.most * (3 - guard.phase) / 3;
  guard_music(MUSIC_SAND_GUARD_HOLLOW, (1 << guard.phase) - 1);
  for (int i = 0; i < LAMPS; ++i){
    if (lit[i]) kindle(i, 0);
    part_at(i, x, guard.floor, z, PART_GONE);
  }
  guard_shake(41);
  audio_effect(SFX_WISP_DIMS, 220);
  hall_light(guard.phase == 2 ? darkness[1] : darkness[0]);
  x = guard.x;
  z = guard.z;
  verse = 0;
  if (guard.phase == 2) float_light();
  else begin(DOME);
}

/* Only the object currently holding light can be struck through the darkness. */
void umbra_tick(void){
  if (guard.stage == GS_WAKES){
    int t = guard.time;
    if (t >= 105 && t <= 195 && (t - 105) % 30 == 0) kindle((t - 105) / 30, 1);
    if (t == 202){
      guard_music(MUSIC_SAND_GUARD_HOLLOW, 1);
      hall_air(0x0F0922, 150);
    }
    return;
  }
  guard.least = guard.most * (3 - guard.phase) / 3;
  if (guard.life && guard.life <= guard.least) change();
  age += 1;
  if (guard.phase == 1){
    if (guard.time == 1) seek();
    feed();
  } else if (guard.phase == 2) hunt();
  else canopy();
  caught = (act == DRINK && age > sign_time + 9) || act == PALM || act == CURL;
  if (act != DRINK || caught) face = guard_angle(x, z);
  guard_part(HOOD, act == CURL ? 57000 : 104000, act == CURL ? 150000 : 210000);
  part_at(HOOD, x, guard.floor, z, caught ? PART_OPEN : PART_GONE);
}

/* Nothing remains in the last patch of shade once the eyes close. */
void umbra_falls(void){
  guard.from_x = x;
  guard.from_z = z;
  if (guard.time == 1) audio_effect(SFX_WISP_DIMS, 220);
  if (guard.time == 103){
    hall_light(0xFFFFFF);
    hall_air(0, 0);
    spark_burst(x, guard.floor + FIX_ONE, z, 0xFCB, 35, 4600, 7);
  }
}

/* Carry the moving light, the hood and its destination across a window shift. */
void umbra_shift(int dx, int dz){
  x -= dx;
  z -= dz;
  lamp_x -= dx;
  lamp_z -= dz;
  goal_x -= dx;
  goal_z -= dz;
}

/* The rising fingers and the slash appear exactly on the marked floor. */
static void hands(struct Frame* f){
  for (int i = 0; i < ZONES; ++i){
    struct Zone* n = &zones[i];
    if (!n->shape) continue;
    int left = zone_comes(n);
    if (n->shape == ZONE_DISC){
      int h = left ? -215000 + (n->time * 60000 / n->sign) : -30000;
      guard_model(f, MODEL_UMBRA_HAND, 0, n->x, guard.floor + h, n->z, guard_angle(n->x, n->z), 0);
    } else if (!left){
      for (int d = 0; d < n->r; d += 26000)
        mob_spot(f, n->x + fx_mul(fx_cos(n->yaw), d), guard.floor + 63000, n->z + fx_mul(fx_sin(n->yaw), d), 19, 0xF9B, 4);
    }
  }
}

/* A lamp is a bright pool, a solid cage, or a light hanging from a fold of the canopy. */
static void lantern(struct Frame* f, int i){
  int lx = guard.x + side_x(i) * 5 * FIX_ONE;
  int lz = guard.z + side_z(i) * 5 * FIX_ONE;
  if (act == DOME && !lit[i] && guard.stage == GS_FIGHTS){
    int a = i * 1024 + 512;
    lx = hook_x(i);
    lz = hook_z(i);
    guard_model(f, MODEL_UMBRA_FOLD, 0, lx - fx_cos(a), guard.floor + 2 * FIX_ONE, lz - fx_sin(a), a + 2048, 0);
    guard_model(f, MODEL_UMBRA_LAMP, 1, lx, guard.floor + 24000, lz, guard_angle(lx, lz), part_flash(i) ? 1 : 2);
    mob_spot(f, lx, guard.floor + 144000, lz, 26, 0x5DF, 5);
    return;
  }
  guard_model(f, MODEL_UMBRA_LAMP, lit[i], lx, guard.floor, lz, i * 1024 + 512, 0);
  if (lit[i]) mob_spot(f, lx, guard.floor + 113000, lz, 20, 0x6DF, 4);
}

/* In the dark only the travelling eyes remain. The wandering light is small enough to
 * see the attacking hand through it, with a clear gold boundary on the floor. */
void umbra_draw(struct Frame* f){
  if (guard.stage == GS_WAKES && guard.time < 65) return;
  if (guard.phase != 2) for (int i = 0; i < LAMPS; ++i) lantern(f, i);
  if (guard.stage == GS_FALLS){
    if (guard.time < 103) guard_model(f, MODEL_UMBRA_SMALL, 0, x, guard.floor - guard.time * 1400, z, face, 0);
    return;
  }
  if (guard.phase == 1){
    int body = act == DRINK;
    for (int i = 0; i < LAMPS; ++i) if (lit[i] && fx_hypot(hook_x(i) - x, hook_z(i) - z) < POOL) body = 1;
    int h = act == DRINK ? -24000 : 8000 + (fx_sin(g_ticks * 27 & ANGLE_MASK) >> 3);
    guard_model(f, MODEL_UMBRA_HOOD, caught ? 2 : body, x, guard.floor + h, z, face, part_flash(HOOD) ? 2 : 0);
  } else if (guard.phase == 2){
    sign_draw(f, MODEL_UMBRA_POOL, 0, lamp_x, lamp_z, g_ticks * 3);
    mob_spot(f, lamp_x, guard.floor + 207000, lamp_z, 33, 0x6EF, 6);
    if (act == REACH_OUT || act == PALM)
      guard_model(f, MODEL_UMBRA_HAND, caught, x, guard.floor, z, face, part_flash(HOOD) ? 1 : 0);
    else guard_model(f, MODEL_UMBRA_HOOD, 0, guard.x, guard.floor + FIX_ONE, guard.z, guard_angle(guard.x, guard.z), 0);
  } else if (act == DOME){
    guard_model(f, MODEL_UMBRA_HOOD, 1, guard.x, guard.floor + (5 - count) * FIX_ONE, guard.z, face, 0);
  } else guard_model(f, MODEL_UMBRA_SMALL, caught, x, guard.floor, z, face, part_flash(HOOD) ? 1 : 0);
  hands(f);
}

/* Follow the light and wait just to one side of the reaching hand. */
void umbra_advice(struct Advice* a){
  if (guard.phase == 1 && act == SEEK && target >= 0){
    a->go = 1;
    a->x = hook_x(target);
    a->z = hook_z(target);
    a->near = 2 * FIX_ONE;
  } else if (guard.phase == 2 && act != PALM){
    int side = (turn + 1024) & ANGLE_MASK;
    a->go = 1;
    a->x = lamp_x + fx_mul(fx_cos(side), 159000);
    a->z = lamp_z + fx_mul(fx_sin(side), 159000);
    a->near = FIX_ONE;
  }
}
