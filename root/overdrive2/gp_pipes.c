/* The Pipe Works (tools/regions/gp_pipes.py): shutters that turn in the great main, steam, and a gauge that says how much
 * pressure there is.
 *
 * A shutter is a third of a disc of steel; it turns about the middle of the pipe, one way and at one speed, so that whoever
 * comes sees where it will be and goes round the pipe to where it is not. In the yard steam comes out of the ground at
 * four places. It hisses for a while, then it blows, and whoever is over it then is thrown up like from a ramp. On the
 * short cut it comes from the side and does hurt; the lamp there is green as long as one still gets through.
 * The needle of the gauge over the start climbs from lap to lap. In the last lap it stands in the red: the shutters turn
 * twice as fast and every other one the other way round, steam comes without rest, the rings in the pipes flicker, and the
 * flame on the chimney is as high as a house. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define SHUTTERS 3
#define GEYSERS 4
#define PIPE_RADIUS M(8)
#define ROUND 3294199                /* once round the pipe, 16.16 m: 2 pi times eight metres */
#define BLADE CM(790)                /* half of what a shutter covers of that */
#define STYLE_LAMPS 10               /* as in the track's script: the rings in the pipes */

static int shutter[SHUTTERS];        /* where on the lap, 16.16 m, -1 none */
static int angle[SHUTTERS];          /* where it stands: how far round the pipe, 16.16 m */
static int geyser[GEYSERS];
static int side_of[GEYSERS];
static int blast;                    /* the thing on the short cut, -1 none */
static int blast_at, blast_branch;
static int flame;                    /* the thing on the chimney's top */
static int gauge;                    /* the thing under the gauge */
static int needle;                   /* 0 .. 256 */
static int late;                     /* beats since the last lap has begun, 0 before it */

static int mark(char* name, int* side){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  *side = lap_side(&s);
  return lap_of(&s, &branch);
}

/* The shutters begin a third of a turn apart. */
void pipes_open(void){
  char name[12] = "shutter_0";
  char other[12] = "geyser_0";
  int none;
  for (int i = 0; i < SHUTTERS; ++i){
    name[8] = (char)('0' + i);
    shutter[i] = mark(name, &none);
    angle[i] = ROUND / 3 * i - ROUND / 2;
  }
  for (int i = 0; i < GEYSERS; ++i){
    other[7] = (char)('0' + i);
    geyser[i] = mark(other, &side_of[i]);
  }
  blast = region_thing("blast");
  blast_branch = 0;
  if (blast >= 0){
    struct Spot s;
    thing_spot(blast, &s);
    blast_at = lap_of(&s, &blast_branch);
  }
  gauge = region_thing("gauge");
  flame = region_thing("flame");
  needle = late = 0;
  figure_file(FIG_SHUTTER);
  /* Deep night; the haze over the works has the colour of its lamps. */
  g_hour.sky.r = 62;
  g_hour.sky.g = 60;
  g_hour.sky.b = 92;
  g_hour.sky_top = 0x070818;
  g_hour.sky_middle = 0x221C38;
  g_hour.sky_low = 0x7A4A34;
  g_hour.haze = 0x3A2A34;
  g_hour.haze_near = 90;
  g_hour.haze_far = 760;
  g_hour.stars = 6;
  g_hour.clouds = 6;
  g_hour.wet = 10;
}

/* Metres from us along the lap, either way. */
static int far_from_us(int at){ return fx_abs(lap_wrap(g_racers[0].at - at + g_lap.length / 2) - g_lap.length / 2) >> 16; }

/* How strongly the steam comes now, 0 .. 16: it breathes for two seconds, blows for one. */
static int blows(int i, int* soon){
  int round = late ? 100 : 210;
  int t = (g_beats + i * 67) % round;
  int left = round - 66;
  *soon = t > left - 50 && t < left;
  return t >= left ? fx_min(16, fx_min((t - left) * 2, (round - t) * 2)) : 0;
}

/* The jet across the short cut: hardly half a second, then a long breath, or nobody would gain anything there. */
static int jet(int* soon){
  int round = late ? 200 : 310;
  int t = g_beats % round;
  int left = round - 34;
  *soon = t > left - 60 && t < left;
  return t >= left ? fx_min(16, fx_min((t - left) * 3, (round - t) * 3)) : 0;
}

/* Turns them and says where each is; round the pipe `side` has a seam, so near it a blade is said twice. */
static void shutters(void){
  for (int i = 0; i < SHUTTERS; ++i){
    if (shutter[i] < 0) continue;
    int way = i & 1 && late ? -1 : 1;
    int goes = way * (late ? CM(17) : CM(9) + CM(1) * i);
    angle[i] += goes;
    if (angle[i] >= ROUND / 2) angle[i] -= ROUND;
    if (angle[i] < -ROUND / 2) angle[i] += ROUND;
    gp_large(0, shutter[i], angle[i], CM(40), BLADE, M(6), 0, goes);
    /* The pipe has a seam at the top; the blade reaches over it. */
    if (angle[i] > ROUND / 2 - BLADE) gp_large(0, shutter[i], angle[i] - ROUND, CM(40), BLADE, M(6), 0, goes);
    if (angle[i] < BLADE - ROUND / 2) gp_large(0, shutter[i], angle[i] + ROUND, CM(40), BLADE, M(6), 0, goes);
  }
}

/* Whoever is over a grating while it blows is thrown up; it costs nothing. */
static void geysers(void){
  for (int i = 0; i < GEYSERS; ++i){
    int soon;
    if (geyser[i] < 0) continue;
    int now = blows(i, &soon);
    if (now == 2 && far_from_us(geyser[i]) < 90) audio_effect(SFX_BUS_DOOR, 230 - far_from_us(geyser[i]));
    if (now < 6) continue;
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* r = &g_racers[k];
      struct Car* c = r->car;
      int by = lap_wrap(r->at - geyser[i] + g_lap.length / 2) - g_lap.length / 2;
      if (r->branch || c->air || c->fall || c->floats || fx_abs(by) > M(3) || fx_abs(r->side - side_of[i]) > CM(330)) continue;
      c->climb = SPEED(9);
      c->at.over = CM(5);
      c->air = 1;
      c->did |= DID_JUMP;
      if (k == 0){
        me.shake = 4;
        audio_effect(SFX_JUMP, 230);
      }
    }
  }
}

/* The steam across the short cut: it stops everybody on both sides alike, only its moment counts. */
static void sideways(void){
  int soon;
  if (blast < 0 || !blast_branch) return;
  int now = jet(&soon);
  if (now < 6) return;
  g_mover = "STEAM";
  gp_large(blast_branch, blast_at, 0, CM(120), CM(420), M(3), 0, 0);
  g_mover = NULL;
}

/* Our own last lap raises the pressure, whoever leads. The needle creeps after it. */
void pipes_beat(void){
  int laps = fx_max(g_prix.laps, 1);
  int done = g_prix.phase < GP_RACE ? 0 : fx_min(g_racers[0].laps, laps - 1);
  if (!late && g_prix.phase >= GP_RACE && laps > 1 && done == laps - 1){
    late = 1;
    audio_effect(SFX_BUS_DOOR, 255);
    audio_effect(SFX_CRANE_CLANK, 255);
    me.shake = fx_max(me.shake, 6);
  } else if (late) ++late;
  int want = late ? 226 : 40 + 90 * done;
  needle = fx_toward(needle, want, 1);
  shutters();
  geysers();
  sideways();
}

/* A cloud at a place: puffs that go up, or along a direction. */
static void plume(struct Frame* f, struct Lie* l, int* out, int strong, int long_){
  for (int k = 0; k < 9; ++k){
    int age = (g_beats * 3 + k * 18) % 160;
    int far = long_ / 160 * age;
    int size = 240 + age * 6;
    int p[3];
    if (age * 16 > strong * 170) continue;
    for (int j = 0; j < 3; ++j) p[j] = (&l->x)[j] + BYDIR(far, out[j]) + BYDIR(((k * 37 + age) % 9 - 4) * CM(14), l->right[j]);
    int before = f->glows;
    glow_add(f, p[0], p[1], p[2], size, age < 60 ? 0xFEE : 0xCBB, GLOW_SMOKE, 0);
    if (f->glows > before) f->glow[f->glows - 1].thin = (unsigned char)(age / 14);
  }
}

/* The needle of the gauge; it trembles in the red. */
static void needle_draw(struct Frame* f){
  struct Spot s;
  struct Lie lie;
  if (gauge < 0) return;
  thing_spot(gauge, &s);
  road_lie(&lie, &s);
  int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
  if (far > M(300) || !in_sight(f, lie.x, lie.y, far)) return;
  /* From the lower left over the top to the lower right, three quarters of a circle. */
  int a = DEGREES(225) - DEGREES(1) * needle * 270 / 256 + (late ? fx_sin(g_beats * 3000 & ANGLE_MASK) / 60 : 0);
  int from[3], to[3];
  for (int j = 0; j < 3; ++j){
    from[j] = (&lie.x)[j] + BYDIR(M(17), lie.right[j]) - BYDIR(CM(150), lie.ahead[j]) + (j == 2 ? M(16) : 0);
    to[j] = from[j] + BYDIR(BYDIR(M(6), fx_cos(a & ANGLE_MASK)), lie.right[j]) + (j == 2 ? BYDIR(M(6), fx_sin(a & ANGLE_MASK)) : 0);
  }
  stroke_add(f, from, to, 150, STROKE_COVERS | (late ? 0x11D : 0x211));
}

/* The flame on the chimney: what is too much is burnt there, and in the last lap that is a lot. One sees it from
 * everywhere but from inside a pipe. */
static void flame_draw(struct Frame* f){
  if (flame < 0 || me.car.lie.sample->curl) return;
  struct Thing* t = &g_region.things[flame];
  int x = FROM_UNITS(t->x), y = FROM_UNITS(t->y), z = FROM_UNITS(t->z);
  int high = late ? M(26) : M(11);
  if (!in_sight(f, x, y, fx_near_hypot(x - me.car.lie.x, y - me.car.lie.y))) return;
  for (int k = 0; k < 6; ++k){
    int age = (g_beats * 2 + k * 16) % 96;
    int size = (late ? 2100 : 1100) * (110 - age) / 110;
    int sway = BYDIR(M(2), fx_sin((g_beats * 700 + age * 500) & ANGLE_MASK)) * age / 64;
    glow_add(f, x + sway + CM(6) * age, y, z + high / 96 * age, size, age < 26 ? 0x4CF : age < 60 ? 0x17E : 0x028, GLOW_ROUND, 0);
  }
}

/* The rings in the pipes, shutters, steam with its gratings and lamps, needle and flame. */
void pipes_draw(struct Frame* f){
  int soon;
  /* Under too much pressure the rings in the pipes flicker, one after the other. */
  if (late) for (int i = 0; i < 4; ++i) f->scene.style[STYLE_LAMPS + i] = (unsigned char)((g_beats / 6 + i) % 4 ? 10 : 26);
  else for (int i = 0; i < 4; ++i) f->scene.style[STYLE_LAMPS + i] = 16;
  for (int i = 0; i < SHUTTERS; ++i){
    struct Spot s;
    struct Lie lie;
    if (shutter[i] < 0) continue;
    lap_spot(&s, shutter[i], angle[i]);
    s.over = PIPE_RADIUS;
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far > M(330) || !in_sight(f, lie.x, lie.y, far)) continue;
    /* While the eye passes through it, it would be nothing but a wall before the glass. */
    struct Camera* eye = &f->scene.cam;
    int before = BYDIR(eye->x - lie.x, lie.ahead[0]) + BYDIR(eye->y - lie.y, lie.ahead[1]) + BYDIR(eye->z - lie.z, lie.ahead[2]);
    if (far < M(30) && fx_abs(before) < M(3)) continue;
    struct FigureDraw* d = road_draw(f, FIG_SHUTTER, 0, &s, 0);
    if (!d) return;
    d->light.r = fx_max(d->light.r, 210);
    d->light.g = fx_max(d->light.g, 190);
    d->light.b = fx_max(d->light.b, 170);
    d->lamps = g_beats >> 3 & 1 ? 7 : late ? 0 : 1;
  }
  for (int i = 0; i < GEYSERS; ++i){
    struct Spot s;
    struct Lie lie;
    if (geyser[i] < 0) continue;
    lap_spot(&s, geyser[i], side_of[i]);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far > M(260) || !in_sight(f, lie.x, lie.y, far)) continue;
    int up[3];
    up[0] = up[1] = 0;
    up[2] = 16384;
    int now = blows(i, &soon);
    /* The grating it comes from: a square with an edge that lights up before it blows. */
    int half = CM(260), c[4][3];
    for (int k = 0; k < 4; ++k) for (int j = 0; j < 3; ++j)
      c[k][j] = (&lie.x)[j] + BYDIR(k == 0 || k == 3 ? -half : half, lie.right[j]) + BYDIR(k < 2 ? -half : half, lie.ahead[j]) + BYDIR(CM(4), lie.up[j]);
    for (int k = 0; k < 4; ++k) stroke_add(f, c[k], c[(k + 1) & 3], 22, STROKE_COVERS | (now || (soon && g_beats >> 2 & 1) ? 0xFFF : 0x28C));
    for (int k = 1; k < 5; ++k){
      int a[3], b[3];
      for (int j = 0; j < 3; ++j){
        a[j] = c[0][j] + (c[3][j] - c[0][j]) / 5 * k;
        b[j] = c[1][j] + (c[2][j] - c[1][j]) / 5 * k;
      }
      stroke_add(f, a, b, 12, STROKE_COVERS | 0x146);
    }
    plume(f, &lie, up, now ? now : 3, now ? M(9) : M(3));
  }
  if (blast >= 0){
    struct Spot s;
    struct Lie lie;
    thing_spot(blast, &s);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far < M(220) && in_sight(f, lie.x, lie.y, far)){
      int now = jet(&soon);
      int out[3], p[3];
      for (int j = 0; j < 3; ++j){
        p[j] = (&lie.x)[j] + BYDIR(CM(480), lie.right[j]) + BYDIR(CM(120), lie.up[j]);
        out[j] = -lie.right[j];
      }
      struct Lie from = lie;
      from.x = p[0];
      from.y = p[1];
      from.z = p[2];
      plume(f, &from, out, now ? now : 2, now ? M(10) : M(3));
      glow_add(f, p[0], p[1], p[2] + M(3), 420, now || soon ? 0x22F : 0x6F2, GLOW_ROUND, 0);
    }
  }
  needle_draw(f);
  flame_draw(f);
}
