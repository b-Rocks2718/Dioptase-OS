/* Grand Hotel (tools/regions/gp_hotel.py). The house has two sets of lamps: the chandeliers burn until somebody begins the
 * last lap, then they go out, candles are lit, over the roofs rockets go up, and the kitchen doors stand open. The marble
 * stairs are felt, and it does not snow indoors. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define SNOWFALL 5
#define ROCKET_EVERY 34              /* beats */

static int fountain;                 /* where it stands on the lap, -1: nowhere */
static int stairs;                   /* where they begin */
static int dark;                     /* beats since the lights have gone, 0: they burn */

void hotel_open(void){
  struct Spot s;
  int branch;
  int t = region_thing("fountain");
  fountain = -1;
  if (t >= 0){
    thing_spot(t, &s);
    fountain = lap_of(&s, &branch);
  }
  stairs = lap_wrap(fountain + M(60));
  dark = 0;
  thing_tell("house_lamps", 1);
  thing_tell("house_candles", 0);
  for (int i = 0; i < g_lap.cuts; ++i) if (g_lap.cut[i].often == 1) g_lap.cut[i].often = 0;
  /* Seven in the evening: the snow is blue, everything that has a lamp is gold. */
  g_hour.sky.r = 92;
  g_hour.sky.g = 98;
  g_hour.sky.b = 156;
  g_hour.dusk.r = 60;
  g_hour.dusk.g = 56;
  g_hour.dusk.b = 90;
  g_hour.dawn.r = 34;
  g_hour.dawn.g = 34;
  g_hour.dawn.b = 60;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sun_up = DEGREES(-20);
  g_hour.moon_yaw = DEGREES(60);
  g_hour.moon_up = DEGREES(22);
  g_hour.sky_top = 0x141038;
  g_hour.sky_middle = 0x4A2C68;
  g_hour.sky_low = 0xE0886A;
  g_hour.haze = 0x7A5A86;
  g_hour.haze_near = 90;
  g_hour.haze_far = 620;
  g_hour.stars = 9;
  g_hour.clouds = 5;
  g_hour.windows = 16;
  g_hour.wet = 4;
  g_hour.rain = 0;
  g_hour.snow = SNOWFALL;
}

/* A rocket bursts, high over what lies before us. */
static void rocket(struct Racer* r){
  static short inks[5] = {0x55F, 0x4DF, 0x8F6, 0xF95, 0xE6F};
  struct Lie* l = &r->car->lie;
  int back = lap_back(&r->car->at);
  int ahead = M(120 + fx_random(&g_seed, 90)) * (back ? -1 : 1);
  int aside = M(fx_random(&g_seed, 160) - 80);
  int high = M(46 + fx_random(&g_seed, 34));
  int ink = inks[fx_random(&g_seed, 5)];
  int x = l->x + BYDIR(ahead, l->ahead[0]) + BYDIR(aside, l->right[0]);
  int y = l->y + BYDIR(ahead, l->ahead[1]) + BYDIR(aside, l->right[1]);
  for (int i = 0; i < 22; ++i){
    int turn = i * (ANGLE_TURN / 22);
    int up = fx_random(&g_seed, 0x7000);
    spark_new(x, y, l->z + high, BYDIR(M(1), fx_cos(turn)), BYDIR(M(1), fx_sin(turn)), up - 0x2000, 46 + (i & 7), 60, i & 1 ? ink : 0xDFF, SPARK_LIGHT);
  }
  spark_new(x, y, l->z + high, 0, 0, 0, 14, 900, ink, SPARK_FLOAT);
  audio_effect(SFX_EXHAUST_POP, 110);
}

/* Snow only outside, the fountain to be driven round, the stairs in the wheel, and the change of lamps in the last lap. */
void hotel_beat(void){
  struct Racer* r = g_racers;
  int inside = r->car->lie.sample->room == ROOM_HALL;
  g_hour.snow = (short)(inside ? 0 : SNOWFALL);
  if (g_prix.phase < GP_RACE) return;
  if (fountain >= 0) gp_beware(fountain, 0, M(3), M(3));
  int down = lap_wrap(r->at - stairs);
  if (down < M(50) && !r->branch && !r->car->air && !r->car->fall && g_beats % 5 == 0){
    me.shake = fx_max(me.shake, 3);
    audio_effect(SFX_HIT_LIGHT, 60);
  }
  if (!dark){
    if (g_order[0]->laps < g_prix.laps - 1) return;
    dark = 1;
    thing_tell("house_lamps", 0);
    thing_tell("house_candles", 1);
    thing_tell("kitchen_shut", 1);
    for (int i = 0; i < g_lap.cuts; ++i) if (!g_lap.cut[i].often) g_lap.cut[i].often = 55;
    audio_effect(SFX_SWITCH, 255);
    return;
  }
  dark += 1;
  if (dark % ROCKET_EVERY == 0 && !inside) rocket(r);
}

/* Inside, by candlelight, all that a chandelier has lit is a dim brown. */
void hotel_draw(struct Frame* f){
  int in = lap_wrap(g_racers[0].at - stairs + M(130));
  if (dark && in < M(520) && me.car.lie.sample->room == ROOM_HALL){
    int k = fx_max(256 - dark * 6, 0);
    int flicker = (fx_sin(g_beats * 2900) >> 11);
    f->scene.hour.lamp.r = (short)(84 + flicker + k * 170 / 256);
    f->scene.hour.lamp.g = (short)(56 + flicker + k * 198 / 256);
    f->scene.hour.lamp.b = (short)(34 + k * 220 / 256);
  }
}
