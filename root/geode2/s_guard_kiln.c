/* Kilnheart fights with the floor itself. Plates are three blocks square. Where one has gone
 * there is a thin crust on the ember. It holds a running player, but under someone standing
 * still a blister forms and bursts. A cistern cools all the plates at once. */
#include "s_guard.h"

#define PLATES 25
#define PITCH 3
#define JARS 4
#define BODY 4
#define TOSS 1
#define BLAST 2
#define ROLL 3
#define BOIL 4
#define REST 5
#define COOL 6
#define OPEN 7
#define SWIM 8
#define JAR_AT (9 * FIX_ONE)
#define WIDTH 158000

static int x;
static int z;
static int y;
static int face;
static int act;
static int age;
static int delay;
static int count;
static int throws;                   /* so many of them before it has to breathe: more after the first time */
static int verse;                    /* blows that come before it can be opened again */
static int source;
static int landing;
static int target;
static int drained[JARS];
static int hot[PLATES];
static int sinking;
static int foot;
static int boil_rest;
static int rebuilding;
static int goal_x;
static int goal_z;
static int shot;

/* Signed offsets from the middle of the five by five field. */
static int col(int p){ return (p % 5 - 2) * PITCH; }
/* Each row has one common depth in the hall. */
static int row(int p){ return (p / 5 - 2) * PITCH; }

/* The apron round the field has no loose plates. */
static int plate(int dx, int dz){
  if (fx_abs(dx) > 7 || fx_abs(dz) > 7) return -1;
  return (dz + 7) / PITCH * 5 + (dx + 7) / PITCH;
}

/* Alternate pale and dark firebrick so the pieces can be counted before any are lifted. */
void kiln_floor(int dx, int dz, int* type){
  int p = plate(dx, dz);
  *type = p < 0 ? BLOCK_BASALT : p & 1 ? BLOCK_REDBRICK : BLOCK_REDROCK_BRICK;
}

/* Replace one plate in the fight's floor. The original floor is restored by the hall on loss.
 * The crust stays solid so neither the player nor a placed block can be buried on a refill. */
static void lay(int p, int kind){
  if (p < 0) return;
  hot[p] = kind == BLOCK_EMBERCRUST;
  for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j){
    int dx = col(p) + i;
    int dz = row(p) + j;
    int type = kind;
    if (!type) kiln_floor(dx, dz, &type);
    hall_build(dx, -1, dz, type);
  }
}

/* A hole never does passive damage. The swelling has its own sign and can be jumped. */
static void floor_tick(void){
  int p = plate((pl.x >> 16) - (guard.x >> 16), (pl.z >> 16) - (guard.z >> 16));
  if (rebuilding){
    rebuilding -= 1;
    if (hot[rebuilding]) lay(rebuilding, 0);
  }
  if (boil_rest) boil_rest -= 1;
  if (p != foot || pl.y > guard.floor + FIX_HALF) sinking = 0;
  foot = p;
  if (p < 0 || act == COOL || rebuilding) return;
  sinking += 1;
  if (guard.phase == 3 && !hot[p] && sinking >= 32){
    lay(p, BLOCK_EMBERCRUST);
    guard_dust(pl.x, pl.z, BLOCK_SLAG, 8);
  }
  if (hot[p] && sinking >= 12 && !boil_rest && !power(HEART_RED)){
    int bx = guard.x + col(p) * FIX_ONE;
    int bz = guard.z + row(p) * FIX_ONE;
    struct Zone* n = zone_new(ZONE_DISC, BOIL, bx, bz, guard_ticks(52), 7, 6, 5400);
    n->high = 30000;
    n->r = 106000;
    boil_rest = 105;
    audio_effect(SFX_STEAM, 138);
  }
}

/* The four jars face one another across the kiln. */
static int jar_x(int i){ return guard.x + 9 * fx_cos(i * 1024); }
/* Their distance leaves room to pass between a jar and the crystals. */
static int jar_z(int i){ return guard.z + 9 * fx_sin(i * 1024); }

/* Once all plates are missing the kiln scoops up slag. */
static void pull(void){
  source = guard_random(PLATES);
  for (int k = 0; k < PLATES && (hot[source] || source == foot); ++k) source = (source + 1) % PLATES;
  lay(source, BLOCK_EMBERCRUST);
  guard_dust(guard.x + col(source) * FIX_ONE, guard.z + row(source) * FIX_ONE, BLOCK_REDBRICK, 9);
  audio_effect(SFX_SLAG_LADLE, 205);
}

/* Each attack fixes its direction before any brick is seen in the air. */
static void begin(int next){
  age = 0;
  act = next;
  if (next != BLAST && next != ROLL && next != TOSS) return;
  face = guard_angle(x, z);
  delay = guard_ticks(next == BLAST ? 58 : 68);
  if (next != BLAST) pull();
  else audio_effect(SFX_FIRE_IGNITE, 215);
  struct Zone* n;
  if (next == TOSS){
    n = zone_new(ZONE_DISC, TOSS, pl.x, pl.z, delay, 7, 8, 9000);
    n->r = 180000;
    n->high = 6 * FIX_ONE;
    landing = foot;
  } else {
    target = -1;
    if (next == ROLL){
      int i = ((face + 512) >> 10) & 3;
      if (!drained[i] && fx_abs(guard_between(face, i * 1024)) < 232) target = i;
    }
    n = zone_new(ZONE_LANE, next, x, z, delay, next == BLAST ? 25 : 12, 8, 10000);
    n->yaw = face;
    n->r = hall_reach(x, z, face, 0, target >= 0 ? JAR_AT : guard.wide + FIX_ONE);
    n->half = 96000;
    if (n->r < JAR_AT) target = -1;
  }
  shot = zone_index(n);
}

/* The water front races in from the broken cistern, one plate restored per tick. */
static void quench(void){
  drained[target] = 1;
  begin(COOL);
  rebuilding = PLATES;
  zones_clear();
  audio_effect(SFX_BREAK_CRYSTAL, 230);
  spark_burst(jar_x(target), guard.floor + 2 * FIX_ONE, jar_z(target), 0xFD6, 46, 8500, 6);
  int left = 0;
  for (int i = 0; i < JARS; ++i) if (!drained[i]) left += 1;
  if (!left) for (int i = 0; i < JARS; ++i) drained[i] = 0;
}

/* The loose coal dives after a throw. Its wake leads to the next opening. */
static void swim(void){
  if (age == 1){
    int a = guard_random(4096);
    goal_x = guard.x + 5 * fx_cos(a);
    goal_z = guard.z + 5 * fx_sin(a);
  }
  x += (goal_x - x) / (100 - age);
  z += (goal_z - z) / (100 - age);
  y = -2 * fx_sin(age * 2048 / 99);
  if (age % 3 == 0) spark(x, guard.floor, z, 0, 2300, 0, 0x37F, 20, 6);
  if (age < 99) return;
  if (verse > 0){
    verse -= 1;
    begin(TOSS);
  } else begin(OPEN);
}

/* Two plates, then a jet and an open mouth. Later the same bricks roll through a lane
 * into the wall. The final throws make new islands where they land. */
static void attack(void){
  if (age == delay - 1){
    audio_effect(act == BLAST ? SFX_STEAM : SFX_THUMP, 218);
    guard_shake(25);
    if (act == TOSS){
      guard_dust(zones[shot].x, zones[shot].z, BLOCK_REDBRICK, 16);
      if (guard.phase == 3){
        lay(landing, 0);
        sinking = 0;
      }
    }
  }
  if (act == ROLL && age == delay + 10 && target >= 0){
    quench();
    return;
  }
  if (age < delay + 54) return;
  if (act == BLAST) begin(guard.phase == 2 ? REST : OPEN);
  else if (guard.phase == 3) begin(SWIM);
  else if (guard.phase == 2) begin(REST);
  else {
    count += 1;
    begin(count >= throws ? BLAST : TOSS);
  }
}

/* A bright mouth or a surfaced coal takes the whole blow. Striking a cistern makes it
 * slosh and draws a line of water to the kiln, showing where to stand. */
int kiln_hit(int which, int harm, int how){
  (void)how;
  if (which < JARS){
    spark_fly(jar_x(which), guard.floor + FIX_ONE, jar_z(which), x, guard.floor + FIX_ONE, z, 0xFD8, 40);
    return -1;
  }
  if (act == OPEN || (act == COOL && age >= 36)) return harm;
  return -1;
}

/* Leave the centre free until the hall has finished closing. */
void kiln_wakes(void){
  x = goal_x = guard.x;
  z = goal_z = guard.z;
  y = -7 * FIX_ONE;
  face = guard_angle(x, z);
  count = 0;
  throws = 2;
  verse = 0;
  foot = -1;
  sinking = 0;
  rebuilding = 0;
  boil_rest = 0;
  for (int i = 0; i < JARS; ++i) drained[i] = 0;
  for (int i = 0; i < PLATES; ++i) hot[i] = 0;
  begin(REST);
  guard_flesh(BLOCK_SLAG, SFX_HIT_HARD);
  guard_hue = HUE_WHITE;
  guard_bright = 188;
}

/* Shed the hoops at the first threshold and the whole pot at the second. */
static void change(void){
  guard_phase(guard.phase + 1);
  guard.least = guard.most * (3 - guard.phase) / 3;
  zones_clear();
  rebuilding = 0;
  verse = 0;
  begin(REST);
  audio_effect(SFX_BREAK_METAL, 240);
  guard_shake(40);
  guard_music(MUSIC_SAND_GUARD_HOLLOW, (1 << guard.phase) - 1);
  spark_burst(x, guard.floor + 2 * FIX_ONE, z, 0x6BF, 55, 11000, 7);
  hall_light(guard.phase == 2 ? 0xFFF5DC : 0xFF7155);
}

/* Enforce a pause to line up a throw. Only the closed pot keeps the player outside it. */
void kiln_tick(void){
  if (guard.stage == GS_WAKES){
    if (guard.time > 72) y = guard_near(y, 0, 5000);
    if (guard.time == 96){
      audio_effect(SFX_CLOD_RISE, 220);
      hall_light(0xFFA883);
    }
    if (guard.time == 177) guard_music(MUSIC_SAND_GUARD_HOLLOW, 1);
    return;
  }
  guard.least = guard.most * (3 - guard.phase) / 3;
  if (guard.life && guard.life <= guard.least) change();
  age += 1;
  floor_tick();
  if (guard.phase == 3 && guard.phase_time <= PLATES && guard.phase_time % 3)
    lay(guard.phase_time - 1, BLOCK_EMBERCRUST);
  if (act == REST){
    face = guard_turn(face, guard_angle(x, z), 26);
    if (age >= (guard.phase == 2 ? 104 : 64)) {
      if (guard.phase == 2 && verse > 0){
        verse -= 1;
        begin(BLAST);
      } else begin(guard.phase == 2 ? ROLL : TOSS);
    }
  } else if (act == COOL){
    if (age < 36 && !(age & 1)) spark_fly(jar_x(target), guard.floor + FIX_ONE, jar_z(target), x, guard.floor, z, 0xFD6, 22);
    if (age == 36){
      audio_effect(SFX_STEAM, 230);
      spark_burst(x, guard.floor + 2 * FIX_ONE, z, 0xFFF, 60, 7600, 6);
      hall_light(0x91D5FF);
    }
    if (age >= 300 || guard_full()){
      hall_light(0xFFF5DC);
      verse = 3;
      begin(REST);
    }
  } else if (act == OPEN){
    if (age >= (guard.phase == 3 ? 215 : 260) || guard_full()){
      count = 0;
      throws = 5;
      verse = 3;
      begin(guard.phase == 3 ? TOSS : REST);
    }
  } else if (act == SWIM) swim();
  else attack();
  int wide = guard.phase == 3 ? 85000 : WIDTH;
  if (act != SWIM) guard_stands(x, z, wide + BODY_HALF);
  guard_part(BODY, wide, guard.phase == 3 ? 190000 : 270000);
  int bare = act == OPEN || (act == COOL && age >= 36);
  part_at(BODY, x, guard.floor + y, z, act == SWIM ? PART_GONE : bare ? PART_OPEN : PART_SHUT);
  for (int i = 0; i < JARS; ++i){
    guard_part(i, 84000, 210000);
    part_at(i, jar_x(i), guard.floor, jar_z(i), guard.phase != 2 || drained[i] ? PART_GONE : act == REST ? PART_BARE : PART_SHUT);
  }
}

/* Glass spreads inwards from the apron. The last live coal sinks through it. */
void kiln_falls(void){
  guard.from_x = x;
  guard.from_z = z;
  if (guard.time == 1) audio_effect(SFX_STEAM, 220);
  if (guard.time <= 200 && guard.time % 8 == 0){
    int p = guard.time / 8 - 1;
    int i = p & 1 ? PLATES - 1 - p / 2 : p / 2;
    lay(i, BLOCK_GLASS_RED);
    spark_burst(guard.x + col(i) * FIX_ONE, guard.floor, guard.z + row(i) * FIX_ONE, 0xADF, 8, 4000, 5);
  }
  if (guard.time > 125) y -= 1900;
}

/* Only the coal and the end of its wake move independently of the hall. */
void kiln_shift(int dx, int dz){
  x -= dx;
  z -= dz;
  goal_x -= dx;
  goal_z -= dz;
}

/* Show the plate being pulled up, carried to the mouth, then lobbed or rolled. */
static void brick(struct Frame* f){
  struct Zone* n = &zones[shot];
  int sx = guard.x + col(source) * FIX_ONE;
  int sz = guard.z + row(source) * FIX_ONE;
  int h = 3 * FIX_ONE;
  int t = age * 256 / delay;
  int bx;
  int bz;
  if (t < 96){
    bx = sx + (x - sx) * t / 96;
    bz = sz + (z - sz) * t / 96;
    h = h * t / 96;
  } else if (act == TOSS){
    t = fx_min(160, t - 96);
    bx = x + (n->x - x) * t / 160;
    bz = z + (n->z - z) * t / 160;
    h = h * (160 - t) / 160 + 4 * fx_sin(t * 2048 / 160);
  } else {
    int d = fx_clamp(age - delay + 1, 0, 10) * n->r / 10;
    bx = x + fx_mul(fx_cos(face), d);
    bz = z + fx_mul(fx_sin(face), d);
    h = fx_max(0, delay - age) * 4500;
  }
  guard_model(f, MODEL_KILN_PLATE, 0, bx, guard.floor + h, bz, t * 8, 0);
}

/* The jet follows the same line and stops at the same obstruction as its floor mark. */
void kiln_draw(struct Frame* f){
  if (guard.stage == GS_WAKES && guard.time < 74) return;
  int bare = act == OPEN || (act == COOL && age >= 36);
  if (guard.phase == 3 || guard.stage == GS_FALLS){
    if (y > -4 * FIX_ONE) guard_model(f, MODEL_KILN_COAL, bare && guard.stage == GS_FIGHTS, x, guard.floor + y, z, g_ticks * 11, part_flash(BODY) ? 1 : 0);
  } else {
    int pose = guard.phase == 2 ? bare ? 4 : 3 : bare ? 2 : act == BLAST ? 1 : 0;
    guard_model(f, MODEL_KILN_POT, pose, x, guard.floor + y, z, face, part_flash(BODY) ? 2 : 0);
    /* The water appears with the white-hot pot, only when it can be used. */
    if (guard.phase == 2) for (int i = 0; i < JARS; ++i){
      int lit = !drained[i];
      guard_model(f, MODEL_KILN_JAR, drained[i], jar_x(i), guard.floor, jar_z(i), i * 1024, lit ? 2 : 0);
      if (lit) mob_spot(f, jar_x(i), guard.floor + 290000, jar_z(i), 22, 0xFC5, 4);
    }
  }
  if (guard.stage != GS_FIGHTS) return;
  if ((act == TOSS || act == ROLL) && age < delay + 11) brick(f);
  if (act == BLAST && age >= delay - 1 && age < delay + 24){
    for (int d = WIDTH; d < zones[shot].r; d += 17000){
      int off = fx_sin((d / 31 + g_ticks * 130) & ANGLE_MASK);
      mob_spot(f, x + fx_mul(d, fx_cos(face)) - fx_mul(off, fx_sin(face)), guard.floor + 92000 + off / 2,
        z + fx_mul(d, fx_sin(face)) + fx_mul(off, fx_cos(face)), 28, d & 16384 ? 0x4AF : 0x36F, 6);
    }
  }
  for (int i = 0; i < ZONES; ++i){
    struct Zone* n = &zones[i];
    if (n->shape && n->name == BOIL) mob_spot(f, n->x, guard.floor + (zone_comes(n) ? 8000 : 34000), n->z, zone_comes(n) ? 9 : 42, 0x46F, 5);
  }
}

/* Stand on the radius of a full cistern, with space on both sides to dodge the rolling plate. */
void kiln_advice(struct Advice* a){
  if (guard.phase != 2 || act != REST) return;
  int best = 50 * FIX_ONE;
  for (int i = 0; i < JARS; ++i){
    int far = guard_far(jar_x(i), jar_z(i));
    if (drained[i] || far >= best) continue;
    best = far;
    a->go = 1;
    a->x = guard.x + 6 * fx_cos(i * 1024);
    a->z = guard.z + 6 * fx_sin(i * 1024);
    a->near = FIX_ONE;
  }
}
