/* Lighthouse (tools/regions/gp_spiral.py): a storm. The lamp on the tower turns, two beams, once round in seven seconds,
 * and where one of them passes it is day for a moment. The sea comes over the wall of the
 * mole at five places, one after the other: it swells, stands over the road, and falls; the half of the road at the wall
 * is no place to be then. Two of the places are on the outer wall, the short cut, and there is no other half there.
 * When somebody begins the last lap lightning strikes the tower: the clockwork stops, and from then on the keeper turns
 * the lamp by hand and holds it on whoever leads. The waves come higher then, over two thirds of the road. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "things.h"

#define WAVES 5
#define PARTS 3                      /* pictures of a wave: it swells, stands, falls */
#define ROUND 330                    /* beats from one wave at a place to the next */
#define SWELLS 200                   /* the beats of a round at which it begins to swell, */
#define STANDS 236                   /* stands over the road, */
#define FALLS 268                    /* falls, */
#define GONE 300                     /* and has run off */
#define TURN (ANGLE_TURN / 420)      /* the lamp, in a beat */
#define BEAM_LONG M(46)              /* one of the pieces a beam is drawn in */
#define BEAM_PIECES 6

static int places[WAVES];            /* where on the lap, 16.16 m, -1 none, */
static int ways[WAVES];              /* and on which short cut, 0 on none */
static short parts[WAVES][PARTS];    /* chunks */
static int lamp;                     /* the thing where the lamp is, NONE */
static int points;                   /* where to: an angle */
static int held;                     /* beats since the last lap has begun, 0: it still turns */
static int glare;                    /* 0 .. 256: how much of the beam falls on us */
static int flash;                    /* beats left of a lightning, */
static int next;                     /* and until the next one */
static struct Hour calm;             /* the light between the beams */

/* Where on the lap a mark of the script stands, 16.16 m, or -1, and on which short cut. */
static int mark(char* name, int* branch){
  int t = region_thing(name);
  struct Spot s;
  *branch = 0;
  if (t < 0) return -1;
  thing_spot(t, &s);
  return lap_of(&s, branch);
}

/* All pictures of the waves are hidden at first, and the hour without beam is kept, from which every beat begins again. */
void spiral_open(void){
  char wave[8] = "wave_0";
  char crash[12] = "crash_0_0";
  for (int i = 0; i < WAVES; ++i){
    wave[5] = (char)('0' + i);
    places[i] = mark(wave, &ways[i]);
    for (int j = 0; j < PARTS; ++j){
      crash[6] = (char)('0' + i);
      crash[8] = (char)('0' + j);
      int t = region_thing(crash);
      parts[i][j] = (short)(t < 0 ? NONE : g_region.things[t].chunk);
      chunk_show(parts[i][j], 0);
    }
  }
  lamp = region_thing("great_lamp");
  points = held = glare = flash = 0;
  next = 420;
  /* Hardly any light but what people have lit; along the horizon a stripe of dull rose. */
  g_hour.sky.r = 66;
  g_hour.sky.g = 76;
  g_hour.sky.b = 104;
  g_hour.dusk.r = 74;
  g_hour.dusk.g = 72;
  g_hour.dusk.b = 62;
  g_hour.dawn.r = 26;
  g_hour.dawn.g = 34;
  g_hour.dawn.b = 58;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sun_up = DEGREES(-20);
  g_hour.moon_up = DEGREES(-20);
  g_hour.sky_top = 0x080716;
  g_hour.sky_middle = 0x282244;
  g_hour.sky_low = 0xA06A78;
  g_hour.haze = 0x483E58;
  g_hour.haze_near = 90;
  g_hour.haze_far = 860;
  g_hour.stars = 0;
  g_hour.clouds = 16;
  g_hour.windows = 14;
  g_hour.wet = 14;
  g_hour.rain = 12;
  g_hour.snow = 0;
  calm = g_hour;
}

/* The angle at which somebody is seen from the lamp, and how far away he is. */
static int seen_at(struct Lie* l, int* far){
  struct Thing* t = &g_region.things[lamp];
  int x = l->x - FROM_UNITS(t->x), y = l->y - FROM_UNITS(t->y);
  *far = fx_near_hypot(x, y);
  return fx_atan2(y, x);
}

/* The difference of two angles, -ANGLE_HALF .. ANGLE_HALF. */
static int between(int a, int b){ return ((a - b + ANGLE_HALF) & ANGLE_MASK) - ANGLE_HALF; }

/* Where the lamp points, and what of it reaches us. */
static void shine(void){
  int far;
  if (lamp < 0) return;
  if (held > 90) points += fx_clamp(between(seen_at(&g_order[0]->car->lie, &far), points) / 12, -500, 500);
  else if (!held) points += TURN;
  points &= ANGLE_MASK;
  int off = fx_abs(between(seen_at(&g_racers[0].car->lie, &far), points));
  if (off > ANGLE_HALF / 2) off = ANGLE_HALF - off;              /* the other beam */
  int now = fx_clamp((DEGREES(15) - off) * 256 / DEGREES(9), 0, 256);
  if (held && held <= 90) now = 0;
  if (far < M(100)) now = now * 3 / 5;                           /* it goes over the heads of those at the tower's foot */
  glare = fx_toward(glare, now, 40);
}

/* The waves at the wall. */
static void sea_beat(void){
  int half = M(8), wide = held ? CM(520) : CM(360);
  int side = held ? -CM(230) : -CM(390);
  for (int i = 0; i < WAVES; ++i){
    if (places[i] < 0) continue;
    int t = (g_prix.time + i * 97) % ROUND;
    chunk_show(parts[i][0], t >= SWELLS && t < STANDS);
    chunk_show(parts[i][1], t >= STANDS && t < FALLS);
    chunk_show(parts[i][2], t >= FALLS && t < GONE);
    if (ways[i]){                                                /* the outer wall is narrow: there it takes all of it */
      if (t >= STANDS + 4 && t < FALLS) gp_large(ways[i], places[i], 0, half, M(5), M(5), 0, 0);
    } else {
      if (t >= SWELLS - 70 && t < GONE) gp_beware(places[i], side, half, wide);
      if (t >= STANDS + 4 && t < FALLS + 10) gp_sweep(places[i], side, half, wide, 0, M(5), 1);
    }
    int gap = fx_abs(lap_wrap(g_racers[0].at - places[i] + g_lap.length / 2) - g_lap.length / 2) >> 16;
    if (gap > 150) continue;
    if (t == STANDS || t == FALLS) audio_effect(SFX_WATER_SPLASH, 250 - gap);
    if (t == STANDS && gap < 60) me.shake = fx_max(me.shake, 5);
    if (t < SWELLS - 40 || t > FALLS + 14) continue;
    /* What flies before it and after it. */
    if (ways[i]) continue;
    struct Spot s;
    struct Lie l;
    int high = t >= STANDS;
    unsigned k = fx_rand(&g_seed);
    lap_spot(&s, lap_wrap(places[i] + M((int)(k & 15) - 8)), -M(8));
    road_lie(&l, &s);
    int out = CM(high ? 14 : 5) + (int)(k >> 8 & 0xFFF);
    int way = lap_back(&s) ? -1 : 1;
    spark_new(l.x, l.y, l.z + CM(150), BYDIR(out * way, l.right[0]), BYDIR(out * way, l.right[1]), (high ? 9000 : 4600) + (int)(k >> 20 & 0xFFF), 40, 70 + (int)(k >> 4 & 63), 0xEEC, SPARK_SMOKE);
  }
}

/* Lamp, sea and lightning, and the light that all of them make in this beat. */
void spiral_beat(void){
  if (g_prix.phase < GP_RACE){
    points = (points + TURN) & ANGLE_MASK;
    return;
  }
  if (!held && g_prix.laps > 1 && g_order[0]->laps >= g_prix.laps - 1){
    held = 1;
    flash = 16;
    next = 260;
    audio_effect(SFX_THUNDER, 255);
    audio_effect(SFX_SWITCH, 200);
  } else if (held) ++held;
  shine();
  sea_beat();
  if (flash) --flash;
  if (--next <= 0){
    int longer = fx_random(&g_seed, 420);
    flash = 9 + fx_random(&g_seed, 6);
    next = 420 + longer;
    audio_effect(SFX_THUNDER, 170);
  }
  int bolt = flash > 5 || flash == 3 || flash == 2;
  g_hour = calm;
  /* A beam lights what the low lights of the hour fall on. Hour.sky stays as it is: the panorama is mixed with it, and
   * a panorama that changes in every beat is painted anew in every beat. */
  g_hour.dusk.r = (short)(calm.dusk.r + glare * 190 / 256);
  g_hour.dusk.g = (short)(calm.dusk.g + glare * 180 / 256);
  g_hour.dusk.b = (short)(calm.dusk.b + glare * 120 / 256);
  g_hour.dawn.r = (short)(calm.dawn.r + glare * 130 / 256);
  g_hour.dawn.g = (short)(calm.dawn.g + glare * 122 / 256);
  g_hour.dawn.b = (short)(calm.dawn.b + glare * 84 / 256);
  if (bolt){
    g_hour.sky.r = 160;
    g_hour.sky.g = 168;
    g_hour.sky.b = 208;
    g_hour.haze = 0x8CA0B4;
    g_hour.sky_low = 0xD8DCC8;
    g_hour.sky_middle = 0x7488A0;
    g_hour.sky_top = 0x40506C;
  }
}

/* The two beams, wider and paler the farther they reach, and the lamp itself, which dazzles whoever is in one of them. */
void spiral_draw(struct Frame* f){
  if (lamp < 0) return;
  struct Thing* t = &g_region.things[lamp];
  int from[3];
  int far = 0, leads = 0;
  from[0] = FROM_UNITS(t->x);
  from[1] = FROM_UNITS(t->y);
  from[2] = FROM_UNITS(t->z);
  if (held && held < 90 && held / 6 % 3) return;                 /* it flickers after the blow */
  seen_at(&g_racers[0].car->lie, &far);
  seen_at(&g_order[0]->car->lie, &leads);
  for (int n = 0; n < 2; ++n){
    int angle = (points + n * ANGLE_HALF) & ANGLE_MASK;
    int before[3];
    int falls = held && !n ? (from[2] - g_order[0]->car->lie.z) / fx_max(leads / BEAM_LONG, 1) : M(4);
    for (int j = 0; j < 3; ++j) before[j] = from[j];
    for (int k = 1; k <= BEAM_PIECES; ++k){
      int to[3];
      to[0] = from[0] + BYDIR(BEAM_LONG * k, fx_cos(angle));
      to[1] = from[1] + BYDIR(BEAM_LONG * k, fx_sin(angle));
      to[2] = from[2] - fx_min(falls, M(16)) * k;
      stroke_add(f, before, to, 200 + 300 * k, dimmed(0x8CD, 11 - k));
      for (int j = 0; j < 3; ++j) before[j] = to[j];
    }
  }
  if (in_sight(f, from[0], from[1], far)) glow_add(f, from[0], from[1], from[2], 1100 + glare * 9, 0x9DF, GLOW_ROUND, 1);
}
