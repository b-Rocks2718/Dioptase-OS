/* Mission 15, GREEN HALL. Under the black plain runs a cavern of the planet's crystal, a gorge with a roof, a kilometre and a
 * half long; at its end the Thorn bore for the vein. We break the gate, fly in between shutters and guns, circle round the
 * drill and hit its core three times; then everything comes down, from the back to the front, and we
 * have twenty seconds to the light.
 *
 * The gorge is dug into this mission's land before it begins. Within it we are kept off the walls and below the roof by this
 * file (corridor), for whoever touches a steep wall would else be lifted over it. Its course is a line of places some four
 * metres apart; everything in it stands at a number of metres along that line. */
#include "mission.h"
#include "stamp.h"
#include "giant.h"
#include "spark.h"
#include "figures.h"
#include "plat.h"

/* ---- The course of the gorge ---- */

#define KNOTS 8
static short knot_x[KNOTS] = {6330, 6470, 6640, 6880, 7170, 7440, 7650, 7840};
static short knot_y[KNOTS] = {6130, 6130, 6130, 5950, 6180, 5980, 6060, 6170};
#define WAY_MOST 480
#define WAY_STEP 4                   /* metres between two places */
static int way_x[WAY_MOST];          /* 16.16 m */
static int way_y[WAY_MOST];
static int way_n;
#define HALL_X 7840                  /* the middle of the hall at its end */
#define HALL_Y 6170
#define HALL_R 232                   /* half its floor */
#define BED 214                      /* metres over the datum: the gorge's floor */
#define PLAIN 322                    /* the black plain above it, about */
#define HALF 43                      /* half the gorge's floor */
#define FREE 30                      /* so far from its middle we may go */
#define ROOF 292                     /* and so high */
#define RAMP 190                     /* metres from the mouth to where the floor is level and the roof begins */

/* A curve through the middles between the knots, bent towards each of them; then places at equal distances. */
static void way_make(void){
  int last_x = M(knot_x[0]), last_y = M(knot_y[0]);
  way_n = 0;
  way_x[way_n] = last_x;
  way_y[way_n++] = last_y;
  for (int k = 1; k < KNOTS; ++k){
    int end = k == KNOTS - 1;
    int ax = k == 1 ? M(knot_x[0]) : M(knot_x[k - 1] + knot_x[k]) / 2, ay = k == 1 ? M(knot_y[0]) : M(knot_y[k - 1] + knot_y[k]) / 2;
    int bx = M(knot_x[k]), by = M(knot_y[k]);
    int cx = end ? bx : M(knot_x[k] + knot_x[k + 1]) / 2, cy = end ? by : M(knot_y[k] + knot_y[k + 1]) / 2;
    for (int t = 0; t <= 1024; ++t){
      int b = 2 * (1024 - t) * t >> 10, c = t * t >> 10;
      int x = ax + ((bx - ax) >> 10) * b + ((cx - ax) >> 10) * c;
      int y = ay + ((by - ay) >> 10) * b + ((cy - ay) >> 10) * c;
      if (way_n >= WAY_MOST || fx_near_hypot(x - last_x, y - last_y) < M(WAY_STEP)) continue;
      way_x[way_n] = last_x = x;
      way_y[way_n++] = last_y = y;
    }
  }
}

/* The direction of the way at a place, from the mouth to the hall. */
static int way_yaw(int i){
  int a = fx_clamp(i - 3, 0, way_n - 1), b = fx_clamp(i + 3, 0, way_n - 1);
  return fx_atan2(way_y[b] - way_y[a], way_x[b] - way_x[a]);
}

/* How deep the floor is at a place, metres over the datum. */
static int way_bed(int i){ return BED + fx_max(0, RAMP - i * WAY_STEP) * (PLAIN - BED) / RAMP; }

/* The place nearest to a point; `from` is where it was before, NONE: look everywhere. */
static int way_near(int x, int y, int from){
  int a = from == NONE ? 0 : fx_max(0, from - 14), b = from == NONE ? way_n - 1 : fx_min(way_n - 1, from + 14);
  int best = a, least = 1 << 30;
  for (int i = a; i <= b; ++i){
    int far = fx_near_hypot(x - way_x[i], y - way_y[i]);
    if (far < least){
      least = far;
      best = i;
    }
  }
  return best;
}

/* ---- Digging it ---- */

/* Two covers that the Caldera has for its crystal (finish.h). */
#define CRYSTAL COVER_HARD_BLUE
#define SEAM COVER_HARD_YELLOW

/* The ground at d metres from the middle: a level floor, crystals at the foot of the walls, walls. */
static int profile(int d, int half, int bed, int x, int y){
  int rough = (x * 13 ^ y * 7) & 63;
  if (d < half - 12) return HEIGHT(bed) + (rough & 15);
  if (d < half) return HEIGHT(bed) + ((x * 5 + y * 3 & 31) < 7 ? HEIGHT(4) + rough * 8 : rough);
  return HEIGHT(bed) + (d - half) * 330 + rough * 3;
}

/* Lower a cell to the profile. Its walls are crystal in bands, basalt between them. */
static void dig_cell(int cx, int cy, int d, int half, int bed, int band){
  int at = LAND_AT(cx, cy), floor = profile(d, half, bed, cx, cy);
  if (g_ground[at] <= floor) return;
  stamp_gone(at);
  g_ground[at] = (unsigned short)floor;
  int seam = (cx * 5 + cy * 3 & 31) < 5 || (d < half - 12 && (cx - cy & 15) == 0);
  g_cover[at] = seam ? SEAM : band && d >= half - 12 ? CRYSTAL : COVER_ROCK;
}

/* A stretch of the gorge. */
static void way_dig(int from, int to){
  for (int i = from; i <= to; i += 2){
    int x = way_x[i] >> 18, y = way_y[i] >> 18, bed = way_bed(i), band = i / 6 % 3 != 0;
    for (int v = -14; v <= 14; ++v) for (int u = -14; u <= 14; ++u){
      int d = fx_near_hypot(u * 4, v * 4);
      if (d <= 56) dig_cell(x + u, y + v, d, HALF, bed, band);
    }
  }
}

/* The hall at the end of the way: a round room with ribs of crystal, and a stump of it in the middle under the drill.
 * */
static void hall_dig(void){
  int r = (HALL_R + 16) >> 2;
  for (int v = -r; v <= r; ++v) for (int u = -r; u <= r; ++u){
    int d = fx_hypot(u * 4, v * 4);
    if (d <= HALL_R + 14) dig_cell((HALL_X >> 2) + u, (HALL_Y >> 2) + v, d, HALL_R, BED - 8, (fx_atan2(v, u) >> 11) % 3 != 0);
  }
  /* The heart: a stump of crystal in the middle, under the drill. */
  for (int v = -5; v <= 5; ++v) for (int u = -5; u <= 5; ++u){
    int d = u * u + v * v;
    if (d > 24) continue;
    int at = LAND_AT((HALL_X >> 2) + u, (HALL_Y >> 2) + v);
    g_ground[at] = (unsigned short)HEIGHT(BED + 34 - d);
    g_cover[at] = d > 14 ? CRYSTAL : SEAM;
  }
}

/* The saves are to know of it, and the picture: a cut keeps whatever it has not been told of. */
static void dug(void){
  int x0 = 6330 >> 2, x1 = (HALL_X + HALL_R + 20) >> 2, y0 = 5890 >> 2, y1 = (HALL_Y + HALL_R + 20) >> 2;
  land_dirty(x0, y0, x1, y1);
  land_changed(x0, y0, x1, y1);
}

/* ---- We in it ---- */

static int here;                     /* the place of the way nearest to us */
static int inside;                   /* 0: over the plain; 1: in the gorge; 2: in the hall */
static int knock;                    /* beats until the wall rings again */
static int door;                     /* the place where the gorge opens into the hall */

/* Metres to the left of the way's middle. */
static int aside(int i, int x, int y){
  int yaw = way_yaw(i);
  return (BYDIR(y - way_y[i], fx_cos(yaw)) - BYDIR(x - way_x[i], fx_sin(yaw))) >> 16;
}

/* The wall gives us back: a blow if we came to it at an angle, sparks if not. */
static void wall(int yaw, int hard){
  struct Bird* b = &me.bird;
  int off = fx_turn(b->yaw, yaw);
  if (fx_abs(off) > DEGREES(90)) off = fx_turn(b->yaw, yaw + ANGLE_HALF);
  b->yaw = (b->yaw + fx_clamp(off, -DEGREES(3), DEGREES(3))) & ANGLE_MASK;
  if (knock || !hard) return;
  knock = 40;
  target_hurt(TARGET_ME, inside == 2 ? 2 : 6, NONE, HOW_WALL);
  spark_burst(b->x, b->y, b->z, PER_BEAT(1500), 14, 36, 90, 0xBF6, SPARK_LIGHT);
  audio_effect(SFX_DROP_SHELL, 170);
  me.shake = fx_max(me.shake, 90);
}

/* Off the walls and below the roof; and nobody comes in through the roof. */
static void corridor(void){
  struct Bird* b = &me.bird;
  if (knock) --knock;
  int hx = b->x - M(HALL_X), hy = b->y - M(HALL_Y), far = fx_hypot(hx, hy);
  here = way_near(b->x, b->y, inside == 1 ? here : NONE);
  int off = aside(here, b->x, b->y), deep = b->z < M(PLAIN - 14);
  if (!deep && !inside){
    if (here * WAY_STEP > RAMP && (fx_abs(off) < 60 || far < M(HALL_R + 20)) && b->z < M(PLAIN + 12)){
      b->z = M(PLAIN + 12);
      b->climb = fx_max(b->climb, DEGREES(6));
    }
    return;
  }
  if (far < M(HALL_R - 26)) inside = 2;
  else if (inside != 2 || here < door - 4) inside = here * WAY_STEP > RAMP - 60 && fx_abs(off) < 60 ? 1 : deep && inside ? inside : 0;
  if (!inside) return;
  if (inside == 2 && (here >= door || mission.phase == 2)){
    int most = M(HALL_R - 18);
    /* The way to the gorge is open unless the shutter has fallen behind us. */
    if (far > most && !(mission.phase != 2 && here < way_n - 8 && fx_abs(off) < FREE + 4)){
      int yaw = fx_atan2(hy, hx);
      b->x = M(HALL_X) + BYDIR(most, fx_cos(yaw));
      b->y = M(HALL_Y) + BYDIR(most, fx_sin(yaw));
      wall(yaw + ANGLE_QUARTER, fx_abs(fx_turn(b->yaw, yaw)) < DEGREES(60));
    }
  } else if (fx_abs(off) > FREE){
    int yaw = way_yaw(here), over = (fx_abs(off) - FREE) * (off > 0 ? 1 : -1);
    b->x += BYDIR(M(over), fx_sin(yaw));
    b->y -= BYDIR(M(over), fx_cos(yaw));
    int across = fx_turn(yaw, b->yaw);
    wall(yaw, fx_abs(across) > DEGREES(16) && fx_abs(across) < DEGREES(164));
  }
  if (here * WAY_STEP > RAMP && b->z > M(ROOF)){
    b->z = M(ROOF);
    b->climb = fx_min(b->climb, -DEGREES(3));
  }
}

/* For the test pilot, who has no eyes: the middle of the gorge so many metres before us, in the direction `to` (1: in, -1: out). */
void cavern_ahead(int metres, int to, int* at){
  int i = fx_clamp(here + to * metres / WAY_STEP, 0, way_n - 1);
  at[0] = way_x[i];
  at[1] = way_y[i];
  at[2] = M(way_bed(i) + 42);
}

/* ---- The gate and the shutters ---- */

#define SHUTTERS 5
#define SHUT_ROUND 230               /* beats from one closing to the next */
struct Shutter {
  int at;                            /* its place of the way */
  int gap;                           /* half its opening now, metres */
  int side;                          /* where the middle of the opening is, metres to the left */
  int near;                          /* we were before it (1) or behind it (0) a beat ago */
};
static struct Shutter shutter[SHUTTERS];
static short shutter_m[SHUTTERS] = {205, 470, 740, 1010, 1270};
static int gate_open;                /* beats since the first one has lost its locks */

static void shutters_place(void){
  static short stuck[SHUTTERS] = {0, 15, -15, 14, -13};
  for (int i = 0; i < SHUTTERS; ++i){
    struct Shutter* s = &shutter[i];
    s->at = shutter_m[i] / WAY_STEP;
    s->near = here < s->at;
    s->side = mission.phase == 3 ? stuck[i] : 0;
    s->gap = 0;
  }
}

/* The gate is shut until its locks are gone; the others open and close in turns; on the way out they hang askew. */
static void shutters_beat(void){
  struct Bird* b = &me.bird;
  if (mission.phase > 0) ++gate_open;
  for (int i = 0; i < SHUTTERS; ++i){
    struct Shutter* s = &shutter[i];
    if (mission.phase == 3) s->gap = i ? 21 : 44;
    else if (!i) s->gap = fx_min(gate_open / 2, 44);
    else {
      int n = (mission.beats + i * 67) % SHUT_ROUND;
      int goal = n < 118 ? 44 : n < 150 ? (150 - n) * 44 / 32 : n < 190 ? 0 : (n - 190) * 44 / 40;
      if (n == 150 && us_far(way_x[s->at], way_y[s->at]) < 260) audio_shot(SFX_WALL_CRASH, 120, 0);
      s->gap = goal;
    }
    int near = here < s->at;
    int passed = near != s->near && inside == 1 && fx_abs(here - s->at) < 6;
    s->near = near;
    if (!passed) continue;
    int off = aside(s->at, b->x, b->y) - s->side;
    if (fx_abs(off) <= s->gap + 1 || b->rolling) continue;
    me.hurt = 0;
    target_hurt(TARGET_ME, 26, NONE, HOW_RAM);
    spark_burst(b->x, b->y, b->z, PER_BEAT(2600), 24, 44, 120, 0xF8F, SPARK_LIGHT);
    audio_effect(SFX_WALL_CRASH, 230);
    me.shake = 200;
  }
}

/* Likewise for the test pilot: how far open the next shutter in that direction is now, how far away, and where its opening. */
int cavern_shutter(int to, int* far, int* side){
  int best = NONE, least = 1 << 30;
  for (int i = 0; i < SHUTTERS; ++i){
    int d = (shutter[i].at - here) * to * WAY_STEP;
    if (d < 0 || d >= least) continue;
    least = d;
    best = i;
  }
  *far = least;
  *side = best == NONE ? 0 : shutter[best].side;
  return best == NONE ? 44 : shutter[best].gap;
}

/* Two halves each, which slide into the walls as far as it is open. */
static void shutters_draw(struct Frame* f){
  for (int i = 0; i < SHUTTERS; ++i){
    struct Shutter* s = &shutter[i];
    int x = way_x[s->at], y = way_y[s->at], z = M(way_bed(s->at));
    if (us_far(x, y) > 620 || !in_sight(f, x, y, z + M(45), M(100), NULL)) continue;
    int yaw = way_yaw(s->at);
    for (int half = -1; half <= 1; half += 2){
      /* Its closing edge lies 44 m from its foot: it slides into the wall as far as it is open. */
      int foot = s->side + half * (44 + s->gap);
      struct FigureDraw* d = figure_add(f, FIG_IRIS, 0, x - BYDIR(M(foot), fx_sin(yaw)), y + BYDIR(M(foot), fx_cos(yaw)), z);
      figure_turn(d, half > 0 ? yaw : yaw + ANGLE_HALF, 0, 0);
      d->lamps = IRIS_LAMP_EDGE;
    }
  }
}

/* ---- The roof ---- */

#define BAY 12                       /* places of the way from one piece of the roof to the next */
#define SPRING 299                   /* where it begins, metres over the datum */
#define DOME 15

static int front;                    /* the place up to which all has come down, counted from the mouth; way_n: none */

static void roof_draw(struct Frame* f){
  for (int i = RAMP / WAY_STEP + 4; i < door + 6; i += BAY){
    if (fx_abs(i - here) > 86 || i > front + 2) continue;
    int fall = mission.phase == 3 && front - i < 26 ? 26 - (front - i) : 0;
    int z = M(SPRING) - fall * CM(35) + (fall ? spark_about(CM(40)) : 0);
    if (!in_sight(f, way_x[i], way_y[i], z, M(62), NULL)) continue;
    struct FigureDraw* d = figure_add(f, FIG_VAULT, figure_first(FIG_VAULT, i / BAY & 1), way_x[i], way_y[i], z);
    figure_turn(d, way_yaw(i) + (i / BAY & 2 ? ANGLE_HALF : 0), 0, fall * 70);
    d->scale = 282;
    d->casts = 0;
    if (mission.phase == 3) d->parts |= VAULT_PART_BROKEN;
  }
  if (front < door || us_far(M(HALL_X), M(HALL_Y)) > 700) return;
  for (int k = 0; k < DOME; ++k){
    int a = k * ANGLE_TURN / DOME, x = M(HALL_X) + BYDIR(M(HALL_R - 46), fx_cos(a)), y = M(HALL_Y) + BYDIR(M(HALL_R - 46), fx_sin(a));
    if (!in_sight(f, x, y, M(SPRING), M(90), NULL)) continue;
    struct FigureDraw* d = figure_add(f, FIG_VAULT, figure_first(FIG_VAULT, k & 1), x, y, M(SPRING + 4));
    figure_turn(d, a, DEGREES(14), 0);
    d->scale = 340;
    d->casts = 0;
    if (mission.phase == 3) d->parts |= VAULT_PART_BROKEN;
  }
}

/* ---- Guns ---- */

static int gun(int kind, int at, int side, int fire){
  int i = at / WAY_STEP, yaw = way_yaw(i);
  int u = unit_new(kind, SIDE_FOE, 0, way_x[i] - BYDIR(M(side), fx_sin(yaw)), way_y[i] + BYDIR(M(side), fx_cos(yaw)), yaw + ANGLE_HALF);
  unit_fire(u, fire);
  return u;
}

/* ---- The drill ---- */

#define BLOWS 3
#define CORE_HULL 30                 /* what it stands before it shuts and goes on with one ray more */
#define CORE_Z 262                   /* metres over the datum */
#define RAY_TURN 105                 /* angle a beat */
#define RAY_WARNS 100
static int core;                     /* its target, NONE */
static int blows;
static int look;                     /* where the core looks */
static int look_way;                 /* which way its rays go round */
static int watching;                 /* beats that it has been open */
#define WATCHES 330
#define WINKS 90
static int shut;                     /* beats until it opens again */
static int ray;                      /* where the first of its rays points */
static int ray_age;
static int ray_hit;

/* The target sits on the side of the drill that looks at us. */
static void core_place(void){
  if (core == NONE) return;
  struct Target* t = &g_target[core];
  t->x = M(HALL_X) + BYDIR(M(17), fx_cos(look));
  t->y = M(HALL_Y) + BYDIR(M(17), fx_sin(look));
  t->z = M(CORE_Z);
}

/* The drill with its core, looking down the way by which we come. */
static void drill_open(void){
  core = target_new(KIND_BUNKER, SIDE_FOE, NONE, CORE_HULL, M(15), 500);
  if (core != NONE) g_target[core].bits |= TARGET_GOAL | TARGET_FOCUS;
  look = way_yaw(way_n - 1) + ANGLE_HALF;
  look_way = 1;
  shut = watching = 0;
  ray = look + ANGLE_QUARTER;
  ray_age = ray_hit = 0;
  core_place();
}

/* The core turns after us and shuts now and then, and a ray more after each blow goes round. Whoever is not at its height, or not
 * where it points, is safe; it only glows before it burns. */
static void drill_beat(void){
  struct Bird* b = &me.bird;
  if (core == NONE) return;
  struct Target* t = &g_target[core];
  int yaw = fx_atan2(b->y - M(HALL_Y), b->x - M(HALL_X));
  look = (look + fx_clamp(fx_turn(look, yaw), -230, 230)) & ANGLE_MASK;
  if (!shut && ++watching > WATCHES){
    watching = 0;
    shut = WINKS;
  }
  if (!shut) t->bits &= ~TARGET_CLOSED;
  else t->bits |= TARGET_CLOSED;
  core_place();
  if (shut) --shut;
  mission_bar(shut ? "SHUT" : "CORE", shut ? 256 : t->hull * 256 / CORE_HULL);
  if (shut) mission_bar_shield();
  ++ray_age;
  ray = (ray - look_way * (RAY_TURN - 20 + blows * 14)) & ANGLE_MASK;
  if (ray_hit) --ray_hit;
  int far = us_far(M(HALL_X), M(HALL_Y));
  /* Its claws throw us off. */
  if (far < 27 && b->z > M(BED + 22) && !ray_hit){
    ray_hit = 50;
    target_hurt(TARGET_ME, 16, core, HOW_RAM);
    me_push(BYDIR(PER_BEAT(6000), fx_cos(yaw)), BYDIR(PER_BEAT(6000), fx_sin(yaw)), 0);
    audio_effect(SFX_WALL_CRASH, 220);
    me.shake = 180;
  }
  if (ray_age > RAY_WARNS && !ray_hit && !b->rolling && fx_abs(b->z - M(CORE_Z)) < M(11))
    for (int k = 0; k <= blows; ++k){
      int off = fx_abs(fx_turn(ray + k * ANGLE_TURN / (blows + 1), yaw));
      if (off > DEGREES(30) || off * far / 10430 > 9) continue;      /* 10430 is one radian */
      ray_hit = 50;
      target_hurt(TARGET_ME, 18, core, HOW_RAY);
    }
  if (t->hull) return;
  ++blows;
  for (int k = 0; k < 4; ++k) fx_burst(BLAST_LARGE | BLAST_THORN, t->x + spark_about(M(14)), t->y + spark_about(M(14)), t->z + spark_about(M(22)), 0, 0, 0);
  audio_effect(SFX_BLAST_LARGE, 240);
  me.shake = fx_max(me.shake, 170);
  goal_count(0, blows);
  target_gone(core);
  core = NONE;
  if (blows >= BLOWS) return;
  int way = -look_way;
  drill_open();
  look_way = way;
  shut = 110;
}

/* The drill, its core, and its rays: thin while they warn, thick when they burn; one more after every blow it has
 * taken. */
static void drill_draw(struct Frame* f){
  int x = M(HALL_X), y = M(HALL_Y), z = M(BED + 78);
  if (front < way_n - 20 || us_far(x, y) > 900 || !in_sight(f, x, y, z, M(70), NULL)) return;
  int down = blows >= BLOWS ? fx_min(mission.since * 40, DEGREES(24)) : 0;
  struct FigureDraw* d = figure_add(f, FIG_DRILL, figure_wave(FIG_DRILL, DRILL_TURN, g_ticks / 3), x, y, z);
  d->pose2 = (short)figure_wave(FIG_DRILL, DRILL_TURN, g_ticks / 3 + 1);
  d->mix = (short)(g_ticks % 3 * 85);
  figure_turn(d, look, -DEGREES(90) + down, 0);
  d->scale = 600;
  d->lamps = shut ? 0 : DRILL_LAMP_CORE;
  if (blows) d->parts |= DRILL_PART_DMG;
  if (core == NONE) return;
  struct Target* t = &g_target[core];
  if (t->flash){
    d->look = LOOK_TINTED;
    d->tint = 0xFFF;
    d->much = t->flash * 24;
  }
  int bright = shut ? 900 : 3300 + (fx_sin(g_beats * 1200) >> 5);
  glow_add(f, t->x, t->y, t->z, bright, shut ? 0x535 : 0xF6F, GLOW_ROUND);
  if (!shut) glow_add(f, t->x, t->y, t->z, bright / 3, 0xFFF, GLOW_ROUND);
  int a[3], c[3];
  a[0] = x;
  a[1] = y;
  a[2] = c[2] = M(CORE_Z);
  for (int k = 0; k <= blows; ++k){
    int yaw = ray + k * ANGLE_TURN / (blows + 1);
    c[0] = x + BYDIR(M(HALL_R + 6), fx_cos(yaw));
    c[1] = y + BYDIR(M(HALL_R + 6), fx_sin(yaw));
    int warm = ray_age < RAY_WARNS;
    stroke_add(f, a, c, warm ? 90 : 900, warm ? 90 : 1300, warm ? 0x82A : 0xA3D, STROKE_LIGHT);
    if (warm) continue;
    stroke_add(f, a, c, 380, 520, 0xFBF, STROKE_LIGHT);
    glow_add(f, c[0], c[1], c[2], 2600, 0xF8F, GLOW_ROUND);
  }
}

/* ---- All comes down ---- */

#define ESCAPE_BEATS 1200
#define FRONT_WAITS 130              /* beats before it starts behind us */
#define FALLS 7
/* A block of the roof that comes down before us on the way out. */
struct Fall {
  short at;                          /* metres of the way */
  short side;
  int beat;                          /* 0: hangs; then since it has let go */
};
static struct Fall fall[FALLS];
static short fall_at[FALLS] = {1360, 1140, 900, 820, 610, 380, 300};
static short fall_side[FALLS] = {12, -14, 10, -18, 16, -10, 18};

/* Broken crystal between the walls: it fills them to a good half. */
static void way_fills(int from, int to){
  for (int i = from; i >= to; --i){
    int x = way_x[i] >> 18, y = way_y[i] >> 18;
    for (int v = -12; v <= 12; ++v) for (int u = -12; u <= 12; ++u){
      int d = fx_near_hypot(u * 4, v * 4);
      if (d > 48) continue;
      int at = LAND_AT(x + u, y + v), rough = (x + u) * 29 ^ (y + v) * 17;
      int high = HEIGHT(way_bed(i) + 34) + (rough & 15) * 50;
      if (g_ground[at] >= high) continue;
      g_ground[at] = (unsigned short)high;
      g_cover[at] = rough & 5 ? COVER_ROCK : CRYSTAL;
    }
    /* The picture is not told: this happens behind us, in a cloud, and would cost it a third of its rate. */
    if (i % 3 == 0) land_dirty(x - 13, y - 13, x + 13, y + 13);
  }
}

/* A block of the roof on the floor: as wide as a house, 46 m high. */
static void block_lies(struct Fall* p){
  int i = p->at / WAY_STEP, yaw = way_yaw(i);
  int x = (way_x[i] - BYDIR(M(p->side), fx_sin(yaw))) >> 18, y = (way_y[i] + BYDIR(M(p->side), fx_cos(yaw))) >> 18;
  for (int v = -3; v <= 3; ++v) for (int u = -3; u <= 3; ++u){
    int d = u * u + v * v;
    if (d > 10) continue;
    int at = LAND_AT(x + u, y + v), high = HEIGHT(way_bed(i) + 46 - d * 2);
    if (g_ground[at] >= high) continue;
    g_ground[at] = (unsigned short)high;
    g_cover[at] = d < 4 ? SEAM : CRYSTAL;
  }
  land_dirty(x - 4, y - 4, x + 4, y + 4);
  land_changed(x - 4, y - 4, x + 4, y + 4);
  fx_burst(BLAST_LARGE, M(x * 4), M(y * 4), M(way_bed(i) + 20), 0, 0, 0);
  spark_burst(M(x * 4), M(y * 4), M(way_bed(i) + 12), PER_BEAT(2200), 14, 80, 900, 0x7B8, SPARK_PUFF);
  me.shake = fx_max(me.shake, 120);
}

#define DROP_BEATS 44
/* Each lets go when we are near enough to see it, and lies in the way in the end. */
static void falls_beat(void){
  for (int k = 0; k < FALLS; ++k){
    struct Fall* p = &fall[k];
    int ahead = here * WAY_STEP - p->at;
    if (!p->beat && ahead > 0 && ahead < 270) p->beat = 1;
    if (!p->beat || p->beat > DROP_BEATS) continue;
    if (++p->beat > DROP_BEATS) block_lies(p);
  }
}

/* The blocks that are on their way down. */
static void falls_draw(struct Frame* f){
  for (int k = 0; k < FALLS; ++k){
    struct Fall* p = &fall[k];
    if (p->beat > DROP_BEATS || mission.phase != 3) continue;
    int i = p->at / WAY_STEP, yaw = way_yaw(i), n = p->beat;
    int x = way_x[i] - BYDIR(M(p->side), fx_sin(yaw)), y = way_y[i] + BYDIR(M(p->side), fx_cos(yaw));
    int z = M(SPRING - 4) - n * n * CM(4);
    if (!n || !in_sight(f, x, y, z, M(40), NULL)) continue;
    struct FigureDraw* d = figure_add(f, FIG_VAULT, figure_first(FIG_VAULT, k & 1), x, y, z);
    figure_turn(d, yaw + n * 160, n * 90, n * 130);
    d->scale = 110;
    d->parts |= VAULT_PART_BROKEN;
  }
}

/* It runs after us as fast as the clock. Whoever it reaches is buried. */
static void collapse_beat(void){
  int n = mission.since - FRONT_WAITS;
  int goal = n < 0 ? way_n : way_n - way_n * n / (ESCAPE_BEATS - FRONT_WAITS);
  /* It comes down close behind whoever is faster than the clock, too: only the clock itself buries anybody. */
  int to = inside == 1 ? fx_min(front, fx_max(goal, here + 24)) : fx_max(goal, door + 2);
  to = fx_max(to, 4);
  if (front - to >= 3){
    if (front < way_n - 1) way_fills(front, to);
    front = to;
    int x = way_x[to], y = way_y[to], z = M(way_bed(to));
    if (mission.since % 3 == 0) fx_burst(BLAST_LARGE, x + spark_about(M(30)), y + spark_about(M(30)), z + spark_random(M(70)), 0, 0, 0);
    for (int k = 0; k < 3; ++k)
      spark_new(x + spark_about(M(34)), y + spark_about(M(34)), z + spark_random(M(80)), 0, 0, 900, 90, 2600, k & 1 ? 0x7A8 : 0x568, SPARK_PUFF);
    audio_shot(SFX_BLAST_MED, us_far(x, y), 0);
  }
  me.shake = fx_max(me.shake, 30 + fx_max(0, 60 - fx_abs(front - here)));
  /* Splinters come out of the roof before us. */
  if (inside == 1 && mission.since % 2 == 0){
    int i = fx_max(here - 8 - spark_random(44), 4);
    spark_new(way_x[i] + spark_about(M(32)), way_y[i] + spark_about(M(32)), M(SPRING), spark_about(900), spark_about(900), -CM(30), 80, 40 + spark_random(90), i & 1 ? 0xCFD : 0x7E9, SPARK_LIGHT);
  }
  if (here > goal + 2 || (!mission_time() && inside)) target_hurt(TARGET_ME, 200, NONE, HOW_WALL);
}

/* The cloud at its front, for whoever looks back or is too slow. */
static void collapse_draw(struct Frame* f){
  if (mission.phase != 3 || front >= way_n - 1) return;
  int x = way_x[front], y = way_y[front], z = M(way_bed(front)), yaw = way_yaw(front);
  if (us_far(x, y) > 500) return;
  for (int k = 0; k < 12; ++k){
    int side = M((k % 4 - 2) * 20 + 10), high = M(k / 4 * 28 + 8);
    glow_add(f, x - BYDIR(side, fx_sin(yaw)), y + BYDIR(side, fx_cos(yaw)), z + high + (fx_sin(g_beats * 900 + k * 9000) * 8), 5200, k % 3 ? 0x576 : 0x8C9, GLOW_PUFF);
  }
  glow_add(f, x, y, z + M(40), 9000, 0x274, GLOW_ROUND);
}

/* ---- Its course ---- */

static void stand(void);

static int locks[2];
static int out;                      /* beats since we are out */

void cavern_open(void){
  mission.middle[0] = 6900;
  mission.middle[1] = 6130;
  mission.far = 1900;
  if (!mission.beats){
    way_make();
    door = way_n - (HALL_R + 10) / WAY_STEP;
    way_dig(0, way_n - 1);
    hall_dig();
    dug();
  } else if (front < way_n){
    /* The last try has filled it: it hangs again as it was. */
    for (int i = 0; i < way_n; i += 1){
      int x = way_x[i] >> 18, y = way_y[i] >> 18;
      for (int v = -12; v <= 12; ++v) for (int u = -12; u <= 12; ++u){
        int d = fx_near_hypot(u * 4, v * 4), at = LAND_AT(x + u, y + v);
        if (d < HALF - 12) g_ground[at] = (unsigned short)fx_min(g_ground[at], profile(d, HALF, way_bed(i), x + u, y + v));
      }
    }
    way_dig(0, way_n - 1);
    hall_dig();
    dug();
  }
  front = way_n;
  inside = knock = 0;
  here = 0;
  core = NONE;
  out = 0;
  if (!mission.beats || mission.phase < 2) blows = 0;
  if (mission.phase > 2) blows = BLOWS;
  gate_open = mission.phase ? 200 : 0;
  locks[0] = locks[1] = NONE;
  for (int k = 0; k < FALLS; ++k){
    fall[k].at = fall_at[k];
    fall[k].side = fall_side[k];
    fall[k].beat = 0;
  }
  shutters_place();
  stand();
}

/* Where one stands up in each phase. */
static void stand(void){
  if (!mission.phase) mission_start(5400, 6130, 110, 0);
  else if (mission.phase == 1) mission_start(5700, 6130, 110, 0);
  else if (mission.phase == 2) mission_start(HALL_X - 186, HALL_Y - 84, 40, 20);
  else mission_start(HALL_X - 40, HALL_Y - 40, 50, 205);
}

/* Some Thornlings, free to hunt; metres over the ground, degrees. */
static void escort(int n, int x, int y, int above, int yaw){
  flyer_squad(KIND_SPARROW, SIDE_FOE, n, x, y, mission_over(x, y, above), DEGREES(yaw), ORDER_FREE, NONE, NULL);
}

/* From outside: dust and light out of the mouth, and along the plain where the roof was. */
static void out_scene(void){
  static struct Shot s;
  fill_words((unsigned*)&s, 0, sizeof(struct Shot) / 4);
  s.from[0] = M(6200);
  s.from[1] = M(5940);
  s.from[2] = M(372);
  s.to[0] = M(6180);
  s.to[1] = M(5915);
  s.to[2] = M(430);
  s.see0[0] = M(6480);
  s.see0[1] = M(6120);
  s.see0[2] = M(300);
  s.see1[0] = M(6620);
  s.see1[1] = M(6110);
  s.see1[2] = M(330);
  s.beats = 230;
  scene_play(&s, 1, NULL);
}

static int fallen;                   /* thornlings outside the gate */

void cavern_beat(void){
  corridor();
  if (AT(0)) stand();
  if (mission.phase == 0){
    if (AT(0)){
      goal_set(0, "BREAK THE LOCKS", 2);
      goal_set(1, "THORNLINGS", 5);
      fallen = 0;
      for (int k = 0; k < 2; ++k){
        locks[k] = unit_new(KIND_DEPOT, SIDE_FOE, 0, M(6085), M(k ? 6055 : 6205), 0);
        int t = unit_target(locks[k]);
        if (t != NONE){
          g_target[t].bits |= TARGET_GOAL | TARGET_FOCUS;
          g_target[t].hull = g_target[t].hull_most = 16;
        }
      }
      unit_fire(unit_new(g_skill < 160 ? KIND_TANK : KIND_FLAK, SIDE_FOE, 0, M(6040), M(6130), 0), 1);
      escort(3, 6150, 6130, 130, 180);
      say(HUD_HERON, "THEY ARE DRILLING FOR THE VEIN.\nTHE WAY DOWN IS LOCKED.");
    }
    if (AT(14)) escort(2, 5500, 6900, 150, 270);
    if (AT(9)) say(HUD_MAGPIE, "A HOLE IN THE GROUND WITH A DOOR.\nWHAT COULD BE IN THERE.");
    int left = (unit_target(locks[0]) != NONE) + (unit_target(locks[1]) != NONE);
    goal_count(0, 2 - left);
    fallen += fell(KIND_SPARROW);
    goal_mark(KIND_SPARROW, 1);
    goal_count(1, fallen);
    if (goal_full(0) && goal_full(1)) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      goal_set(0, "FIND THE DRILL", 0);
      mission_mark(0, 6440, 6130, PLAIN - 30, "IN");
      gun(KIND_FLAK, 600, 22, 1);
      gun(KIND_TANK, 660, -20, 1);
      mission_supply(5950, 6130, 130);
      gun(KIND_TANK, 1130, 20, 1);
      gun(KIND_FLAK, 1180, -20, 1);
      audio_effect(SFX_WALL_CRASH, 230);
      say(HUD_HERON, "IT IS OPEN. IN YOU GO.\nTHE SHUTTERS KEEP TIME. SO DO YOU.");
    }
    if (inside == 1) mission_mark(0, HALL_X, HALL_Y, CORE_Z, "DRILL");
    if (inside == 2 && us_far(M(HALL_X), M(HALL_Y)) < HALL_R - 24) mission_next();
  } else if (mission.phase == 2){
    if (AT(0)){
      goal_set(0, "HIT THE CORE", BLOWS);
      goal_count(0, blows);        /* those from before a fall still count */
      drill_open();
      mission_supply(HALL_X - 150, HALL_Y + 120, 46);
      for (int k = 0; k < 2; ++k){
        int a = DEGREES(70) + k * DEGREES(150);
        unit_fire(unit_new(KIND_TANK, SIDE_FOE, 0, M(HALL_X) + BYDIR(M(HALL_R - 40), fx_cos(a)), M(HALL_Y) + BYDIR(M(HALL_R - 40), fx_sin(a)), a + ANGLE_HALF), 1);
      }
      say(HUD_HERON, "THAT IS THE DRILL. HIT ITS CORE.\nMIND THE RAYS.");
    }
    drill_beat();
    if (goal_full(0)) mission_next();
  } else {
    if (AT(0)){
      goal_set(0, "GET OUT", 0);
      mission_bar(NULL, 0);
      mission_mark(0, 6420, 6130, PLAIN - 20, "OUT");
      mission_clock(ESCAPE_BEATS, "ROOF");
      shutters_place();
      ground_open();
      say_now(HUD_HERON, "THE ROOF IS COMING DOWN. OUT!");
      audio_effect(SFX_TOWER_FALL, 250);
    }
    if (AT(6)) say(HUD_WREN, "DO NOT LOOK BACK! IT IS\nRIGHT BEHIND YOU!");
    if (!out){
      collapse_beat();
      falls_beat();
      if (here * WAY_STEP < 100 && !me.falling && g_target[TARGET_ME].hull){
        out = 1;
        if (mission_time() >= 300) mission.bonus = 1;
        mission_clock(0, NULL);
        out_scene();
        /* We are well away from it when the eye comes back. */
        game_place(M(6000), M(6000), M(150), DEGREES(200));
        say_now(HUD_MAGPIE, mission.bonus > 0 ? "SECONDS TO SPARE. SHOW-OFF." : "I HAD ALREADY WRITTEN\nSOMETHING NICE ABOUT YOU.");
      }
    } else {
      ++out;
      if (out < 170 && out % 7 == 0){
        int i = 20 + out * 2, x = way_x[i], y = way_y[i];
        fx_burst(BLAST_LARGE, x + spark_about(M(20)), y + spark_about(M(20)), M(PLAIN - 20), 0, 0, 0);
        spark_burst(x, y, M(PLAIN - 10), PER_BEAT(2600), 6, 120, 2600, 0x7A8, SPARK_PUFF);
      }
      if (out > 205) mission_won();
    }
  }
  shutters_beat();
}

/* Everything under the roof, and at the end the light that comes out of the open cut. Inside the air is violet. */
void cavern_draw(struct Frame* f){
  shutters_draw(f);
  roof_draw(f);
  if (!mission.over) drill_draw(f);
  falls_draw(f);
  if (!out) collapse_draw(f);
  else {
    /* What has lain under the roof shines through the dust. */
    int a[3], c[3];
    for (int i = 40; i < fx_min(way_n, 40 + out * 3); i += 26){
      a[0] = c[0] = way_x[i];
      a[1] = c[1] = way_y[i];
      a[2] = M(PLAIN - 60);
      c[2] = M(PLAIN + 260);
      stroke_add(f, a, c, 3000, 5200, 0x142, STROKE_LIGHT);
    }
  }
  if (!inside) return;
  f->tint = 0x373;
  f->tint_by = 1;
}
