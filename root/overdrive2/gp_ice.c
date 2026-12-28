/* The Ice Tunnel (tools/regions/gp_ice.py): northern lights over the start, and icicles in the great hall.
 *
 * Six icicles as long as a bus hang over the road. One of them comes down every few seconds: it trembles and glitters for
 * two seconds, its shadow on the ice grows, then it falls. Whoever is under it gets a blow; what is left of it lies in
 * the way for a while and melts. In the first lap they come one at a time, in the last all six, as fast as they can. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define ICICLES 6
#define HANGS M(17)                  /* so high over the road is its root */
#define LONG M(9)
#define WARNS 120                    /* beats of trembling */
#define FALLS 34                     /* and of falling */
#define LIES 200                     /* and of lying about */

static int where[ICICLES];           /* on the lap, 16.16 m, -1 none */
static int side_of[ICICLES];
static int phase[ICICLES];           /* 0 hangs, else beats since it has begun to tremble */
static int next;                     /* beats until another one begins */
static int turn;                     /* which one that will be */

void ice_open(void){
  char name[10] = "icicle_0";
  for (int i = 0; i < ICICLES; ++i){
    struct Spot s;
    int branch;
    name[7] = (char)('0' + i);
    int t = region_thing(name);
    where[i] = -1;
    phase[i] = 0;
    if (t < 0) continue;
    thing_spot(t, &s);
    where[i] = lap_of(&s, &branch);
    side_of[i] = lap_side(&s);
  }
  next = 600;
  turn = 0;
  figure_file(FIG_ICICLE);
  figure_file(FIG_ICE_RUBBLE);
  /* Late dusk over snow: everything is blue, only the sky's edge still has some rose. */
  g_hour.sky.r = 100;
  g_hour.sky.g = 134;
  g_hour.sky.b = 176;
  g_hour.sky_top = 0x070E30;
  g_hour.sky_middle = 0x16305E;
  g_hour.sky_low = 0x6C8CC0;
  g_hour.haze = 0x5C80B4;
  g_hour.haze_near = 110;
  g_hour.haze_far = 900;
  g_hour.stars = 14;
  g_hour.clouds = 0;
  g_hour.wet = 6;
}

/* Metres from us to one of them along the lap, either way. */
static int by_us(int i){ return fx_abs(lap_wrap(g_racers[0].at - where[i] + g_lap.length / 2) - g_lap.length / 2) >> 16; }

/* Lets the next one begin to tremble when it is time, and takes every one that has begun through trembling, falling and
 * lying. */
void ice_beat(void){
  if (g_prix.phase < GP_RACE) return;
  int lap = g_racers[0].laps + 1 >= g_prix.laps && g_prix.laps > 1 ? 2 : fx_min(g_order[0]->laps, 1);
  if (--next <= 0){
    static short pause[3] = {200, 120, 38};
    next = pause[lap];
    for (int k = 0; k < ICICLES; ++k){
      int i = (turn + k) % ICICLES;
      if (where[i] < 0 || phase[i]) continue;
      phase[i] = 1;
      turn = (i + 5) % ICICLES;
      if (by_us(i) < 120) audio_effect(SFX_AVALANCHE_CRACK, 210 - by_us(i));
      break;
    }
  }
  for (int i = 0; i < ICICLES; ++i){
    if (!phase[i]) continue;
    int age = ++phase[i] - WARNS;
    if (age > FALLS + LIES + 160){ phase[i] = 0; continue; }     /* another one has grown */
    if (age > FALLS + LIES) continue;
    if (age < FALLS - 6){
      if (age > -80) gp_beware(where[i], side_of[i], M(2), CM(170));
      continue;
    }
    if (age <= FALLS + 6) gp_large(0, where[i], side_of[i], CM(260), CM(200), M(8), 0, 0);
    else {
      /* The heap: whoever drives into it stumbles, no more. */
      gp_beware(where[i], side_of[i], CM(180), CM(160));
      for (int k = 0; k < g_prix.many; ++k){
        struct Racer* r = &g_racers[k];
        int by = lap_wrap(r->at - where[i] + g_lap.length / 2) - g_lap.length / 2;
        if (r->branch || r->car->air || r->car->floats || fx_abs(by) > CM(200) || fx_abs(r->side - side_of[i]) > CM(230)) continue;
        r->car->v = fx_max(r->car->v - SPEED(3), SPEED(26));
        if (k == 0) me.shake = fx_max(me.shake, 4);
      }
    }
    if (age != FALLS) continue;
    struct Spot s;
    struct Lie lie;
    lap_spot(&s, where[i], side_of[i]);
    road_lie(&lie, &s);
    if (by_us(i) < 160){
      audio_effect(SFX_LAMP_BREAK, 250 - by_us(i));
      audio_effect(SFX_LAND, 230 - by_us(i));
      if (by_us(i) < 40) me.shake = 8;
      for (int k = 0; k < 22; ++k){
        unsigned d = fx_rand(&g_seed);
        spark_new(lie.x, lie.y, lie.z + CM(60), (int)(d & 0x3FFF) - 0x2000, (int)(d >> 9 & 0x3FFF) - 0x2000, 4000 + (int)(d >> 19 & 0x1FFF), 40 + k, 34 + (k & 3) * 14, k & 1 ? 0xFFE : 0xFD8, SPARK_SPLINTER);
      }
    }
  }
}

void ice_draw(struct Frame* f){
  for (int i = 0; i < ICICLES; ++i){
    struct Spot s;
    struct Lie lie;
    if (where[i] < 0) continue;
    int age = phase[i] - WARNS;
    lap_spot(&s, where[i], side_of[i]);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far > M(260) || !in_sight(f, lie.x, lie.y, far)) continue;
    if (phase[i] && age >= FALLS){
      if (age > FALLS + LIES) continue;
      struct FigureDraw* d = road_draw(f, FIG_ICE_RUBBLE, 0, &s, 0);
      if (d) d->scale = (short)(256 - fx_max(age - FALLS - LIES + 80, 0) * 2);
      continue;
    }
    int fell = age > 0 ? fx_min(age * age * 14 * 256 / 1000 * 64, HANGS - LONG) : 0;
    int shakes = phase[i] && age <= 0;
    s.over = HANGS - fell;
    if (shakes) s.across += BYDIR(CM(12), fx_sin(phase[i] * 14000 & ANGLE_MASK));
    struct FigureDraw* d = road_draw(f, FIG_ICICLE, 0, &s, 0);
    if (d){
      d->scale = 384;
      d->light.r = d->light.g = d->light.b = (short)(shakes && phase[i] >> 2 & 1 ? 400 : 270);
    }
    if (!phase[i]) continue;
    /* Its shadow, larger and darker the nearer the moment is; round it a ring of light that shrinks. */
    int k = fx_clamp(phase[i], 0, WARNS);
    int wide = CM(60) + CM(150) / WARNS * k;
    for (int j = -2; j <= 2; ++j){
      int a[3], b[3];
      int across = wide * (9 - j * j) / 9;
      for (int m = 0; m < 3; ++m){
        int p = (&lie.x)[m] + BYDIR(wide / 3 * j, lie.ahead[m]) + BYDIR(CM(4), lie.up[m]);
        a[m] = p - BYDIR(across, lie.right[m]);
        b[m] = p + BYDIR(across, lie.right[m]);
      }
      stroke_add(f, a, b, (wide >> 8) / 5, STROKE_COVERS | 0x632);
    }
    glow_add(f, lie.x, lie.y, lie.z + CM(20), (wide >> 8) + (WARNS - k) * 5, 0x8AF, GLOW_RING, 0);
  }
}
