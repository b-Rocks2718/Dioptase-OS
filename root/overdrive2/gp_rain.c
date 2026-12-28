/* The Rain Ring (tools/regions/gp_rain.py): a thunderstorm over an arena.
 *
 * Puddles lie on the lines one would like to drive. Whoever goes through one throws up water, loses speed and slides a
 * little; from lap to lap they are larger. Where the way crosses itself, one leaps over those who are on it for the first
 * time; whoever comes too low meets somebody. When the last lap begins, lightning strikes: the floodlights go out, and
 * whatever they have lit is there only for the blink of a flash. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"

#define STYLE_FLOOD 10               /* as in the track's script: whatever the floodlights light, */
#define STYLE_TURF 11                /* and the turf, which is a piece of its own so that the road is painted before it */
#define PUDDLES 8

static int puddle[PUDDLES];          /* where on the lap, 16.16 m, -1 none */
static int side_of[PUDDLES];
static int cross_low, cross_high;    /* the crossing: the first time and the second */
static int dark;                     /* beats since the lights have gone out, 0: they burn */
static int flash;                    /* beats left of a lightning */
static int next;                     /* beats until the next one */
static struct Hour calm;             /* the light as it is with the floodlights */

static int mark(char* name, int* side){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  *side = lap_side(&s);
  return lap_of(&s, &branch);
}

/* Keeps the hour with the floodlights, from which every beat begins again. */
void rain_open(void){
  char name[10] = "puddle_0";
  int none;
  for (int i = 0; i < PUDDLES; ++i){
    name[7] = (char)('0' + i);
    puddle[i] = mark(name, &side_of[i]);
  }
  cross_low = mark("cross_low", &none);
  cross_high = mark("cross_high", &none);
  dark = flash = 0;
  next = 300;
  /* Cold and wet, but one sees everything. */
  g_hour.sky.r = 112;
  g_hour.sky.g = 126;
  g_hour.sky.b = 158;
  g_hour.sky_top = 0x0B1024;
  g_hour.sky_middle = 0x2C4068;
  g_hour.sky_low = 0x7C9CC4;
  g_hour.haze = 0x506C8C;
  g_hour.haze_near = 70;
  g_hour.haze_far = 620;
  g_hour.rain = 14;
  g_hour.wet = 16;
  g_hour.clouds = 16;
  g_hour.stars = 0;
  calm = g_hour;
}

/* How large a puddle is now: half its length, 16.16 m. */
static int large(int i){
  int laps = fx_min(g_order[0]->laps, 2);
  return M(4) + CM(170) * laps + CM(60) * (i & 1);
}

/* Water at both sides of a car, only near us. */
static void splash(struct Racer* r, int strong){
  struct Lie* l = &r->car->lie;
  if (fx_abs(gp_ahead(g_racers, r)) > M(60)) return;
  for (int i = 0; i < strong; ++i){
    unsigned k = fx_rand(&g_seed);
    int out = i & 1 ? 1 : -1;
    int x = l->x + BYDIR(out * CM(90), l->right[0]), y = l->y + BYDIR(out * CM(90), l->right[1]);
    spark_new(x, y, l->z + CM(10), BYDIR(out * CM(7), l->right[0]) + (int)(k & 0x7FF) - 0x400, BYDIR(out * CM(7), l->right[1]) + (int)(k >> 8 & 0x7FF) - 0x400, 3800 + (int)(k >> 18 & 0x7FF), 26, 60 + (i & 3) * 14, 0xEDB, SPARK_SMOKE);
  }
}

/* Slows whoever is in one and pushes them a little to the side; the drivers are told to steer round. */
static void puddles(void){
  for (int i = 0; i < PUDDLES; ++i){
    if (puddle[i] < 0) continue;
    int half = large(i), wide = half * 3 / 8;
    gp_beware(puddle[i], side_of[i], half, wide);
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* r = &g_racers[k];
      struct Car* c = r->car;
      int by = lap_wrap(r->at - puddle[i] + g_lap.length / 2) - g_lap.length / 2;
      if (r->branch || c->air || c->fall || c->floats || fx_abs(by) > half || fx_abs(r->side - side_of[i]) > wide + CM(50)) continue;
      c->v -= c->v / 70;
      if (!c->push) c->push = (r->side > side_of[i] ? CM(5) : -CM(5)) * (lap_back(&c->at) ? -1 : 1);
      splash(r, 3);
      if (k == 0 && g_beats % 8 == 0) audio_effect(SFX_WATER_SPLASH, 110);
    }
  }
}

/* Two who are on the crossing at the same time, one in the air and one on the ground, and too near to one another. */
static void meetings(void){
  if (cross_low < 0 || cross_high < 0) return;
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* a = &g_racers[i];
    if (a->branch || fx_abs(lap_wrap(a->at - cross_high + g_lap.length / 2) - g_lap.length / 2) > M(14)) continue;
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* b = &g_racers[k];
      if (b == a || b->branch || fx_abs(lap_wrap(b->at - cross_low + g_lap.length / 2) - g_lap.length / 2) > M(14)) continue;
      int dx = a->car->lie.x - b->car->lie.x, dy = a->car->lie.y - b->car->lie.y, dz = a->car->lie.z - b->car->lie.z;
      if (fx_abs(dx) > CM(320) || fx_abs(dy) > CM(320) || fx_abs(dz) > CM(130)) continue;
      gp_blow(a, 50, 1);
      gp_blow(b, 50, 1);
    }
  }
}

/* Puddles, the crossing, the lights that go out in our last lap, and the hour of this beat with or without a flash. */
void rain_beat(void){
  if (g_prix.phase < GP_RACE) return;
  puddles();
  meetings();
  if (!dark && g_prix.laps > 1 && g_racers[0].laps + 1 >= g_prix.laps){
    dark = 1;
    flash = 14;
    next = 200;
    audio_effect(SFX_THUNDER, 255);
    audio_effect(SFX_SWITCH, 230);
  } else if (dark) ++dark;
  if (flash) --flash;
  if (--next <= 0){
    flash = 9 + fx_random(&g_seed, 6);
    next = dark ? 150 + fx_random(&g_seed, 160) : 500 + fx_random(&g_seed, 500);
    audio_effect(SFX_THUNDER, dark ? 220 : 120);
  }
  /* A flash is bright, flickers once and goes. */
  int bright = flash > 5 || flash == 3 || flash == 2;
  g_hour = calm;
  if (dark){
    g_hour.sky.r = 34;
    g_hour.sky.g = 38;
    g_hour.sky.b = 62;
    g_hour.haze = 0x101A30;
    g_hour.sky_low = 0x1C2A48;
    g_hour.sky_middle = 0x101A34;
  }
  if (bright && flash){
    g_hour.sky.r = 215;
    g_hour.sky.g = 225;
    g_hour.sky.b = 256;
    g_hour.haze = 0x8CA0C8;
    g_hour.sky_low = 0xC4D4F4;
    g_hour.sky_middle = 0x7488B8;
    g_hour.sky_top = 0x4C5C90;
  }
}

/* Whatever the floodlights light, and the puddles with their rings. */
void rain_draw(struct Frame* f){
  /* The tubes of the floodlights flicker before they die. */
  if (dark) f->scene.style[STYLE_FLOOD] = f->scene.style[STYLE_TURF] = (unsigned char)(dark < 40 && (dark * 7 >> 3 & 1) ? 12 : 0);
  for (int i = 0; i < PUDDLES; ++i){
    struct Spot s;
    struct Lie lie;
    if (puddle[i] < 0) continue;
    lap_spot(&s, puddle[i], side_of[i]);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far > M(150) || !in_sight(f, lie.x, lie.y, far)) continue;
    int half = large(i), wide = half * 3 / 8;
    int sheen = flash > 5 ? 0xFED : dark ? 0x532 : 0xA86;
    for (int k = -3; k <= 3; ++k){
      int a[3], b[3];
      int across = wide * (12 - k * k) / 12;
      for (int j = 0; j < 3; ++j){
        int p = (&lie.x)[j] + BYDIR(half / 7 * 2 * k, lie.ahead[j]) + BYDIR(CM(3), lie.up[j]);
        a[j] = p - BYDIR(across, lie.right[j]);
        b[j] = p + BYDIR(across, lie.right[j]);
      }
      stroke_add(f, a, b, (half >> 8) / 7 + 6, STROKE_COVERS | dimmed(sheen, 13 + ((k + g_beats / 12) & 3)));
    }
    /* Drops that fall into it. */
    unsigned drop = (unsigned)(i * 7919 + g_beats / 9 * 31);
    for (int k = 0; k < 2; ++k, drop = drop * 1103515245u + 12345){
      int x = (int)(drop >> 16 & 255) - 128, y = (int)(drop >> 8 & 255) - 128;
      int p[3];
      for (int j = 0; j < 3; ++j) p[j] = (&lie.x)[j] + BYDIR(half / 170 * y, lie.ahead[j]) + BYDIR(wide / 170 * x, lie.right[j]) + BYDIR(CM(6), lie.up[j]);
      glow_add(f, p[0], p[1], p[2], 20 + g_beats % 9 * 9, 0x655, GLOW_RING, 0);
    }
  }
}
