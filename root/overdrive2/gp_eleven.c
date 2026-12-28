/* Eleven Bends (tools/regions/gp_eleven.py). In the first two laps a snow plough works its way down the bends, slowly,
 * its lamps turning, and throws a wall of snow to its right. In the last lap, when somebody comes to the fourth bend, the
 * slope lets go: it runs over the roof of the gallery, takes the fence with it, and leaves a way straight down. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define PLOUGH_SPEED SPEED(17)
#define PLOUGH_SIDE CM(300)          /* it clears the right half */
#define SLIDES 210                   /* beats that the avalanche takes */

static int plough;                   /* where on the lap it is, */
static int from, to;                 /* and between which places it works */
static int fence, tongue;            /* chunks */
static int chute;                    /* the edge down which it goes, NONE */
static int slides;                   /* beats since it has begun, 0: not yet */

void eleven_open(void){
  int t = region_thing("ava_fence");
  fence = t < 0 ? NONE : g_region.things[t].chunk;
  t = region_thing("ava_after");
  tongue = t < 0 ? NONE : g_region.things[t].chunk;
  chute = region_edge("Avalanche");
  slides = 0;
  from = M(150);
  to = g_lap.cuts ? lap_wrap(g_lap.cut[0].to) + M(420) : g_lap.length / 2;
  plough = from + M(60);
  g_lap.cut[0].often = 0;
  chunk_show(tongue, 0);
  figure_file(FIG_HAUL);
  /* An hour after the sun: snow that still gives back the whole sky, and fire. */
  g_hour.sky.r = 104;
  g_hour.sky.g = 124;
  g_hour.sky.b = 206;
  g_hour.dusk.r = 96;
  g_hour.dusk.g = 74;
  g_hour.dusk.b = 120;
  g_hour.dawn.r = 20;
  g_hour.dawn.g = 34;
  g_hour.dawn.b = 70;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sun_up = DEGREES(-20);
  g_hour.moon_yaw = DEGREES(70);
  g_hour.moon_up = DEGREES(24);
  g_hour.sky_top = 0x0C1648;
  g_hour.sky_middle = 0x2C4AA0;
  g_hour.sky_low = 0xD08ABE;
  g_hour.haze = 0x7C86C8;
  g_hour.haze_near = 70;
  g_hour.haze_far = 560;
  g_hour.stars = 12;
  g_hour.clouds = 3;
  g_hour.windows = 16;
  g_hour.wet = 5;
  g_hour.rain = 0;
  g_hour.snow = 3;
}

/* A puff of snow at a place of a road. */
static void puff(struct Spot* s, int vx, int vy, int vz, int size, int life){
  struct Lie l;
  road_lie(&l, s);
  spark_new(l.x, l.y, l.z + CM(80), vx, vy, vz, life, size, 0xFED, SPARK_SMOKE);
}

/* The plough goes down its stretch and begins again at the top. Once the slope has come down in the last lap its work is
 * over: it is gone as soon as we cannot see it. */
static void plough_beat(int last){
  struct Racer* r = g_racers;
  struct Spot s;
  struct Lie l;
  int over = last && slides > SLIDES;
  int far = fx_abs(lap_wrap(plough - r->at + g_lap.length / 2) - g_lap.length / 2) >> 16;
  if (over && far > 320) plough = to;
  if (over && plough == to) return;
  plough += PLOUGH_SPEED;
  /* At the end of its work it drives back up another way: it is at the top again when nobody is there to see it. */
  int ours = lap_wrap(r->at);
  if (plough > to) plough = over ? to : ours > from + M(500) || ours < from - M(140) ? from : to;
  if (plough == to) return;
  gp_large(0, plough, PLOUGH_SIDE, CM(520), CM(190), M(4), PLOUGH_SPEED, 0);
  if (g_beats % 2 == 0){
    lap_spot(&s, plough + M(5), PLOUGH_SIDE + CM(190));
    road_lie(&l, &s);
    int way = lap_back(&s) ? -1 : 1;
    int k = fx_random(&g_seed, 5000);
    puff(&s, BYDIR(way * (9000 + k), l.right[0]), BYDIR(way * (9000 + k), l.right[1]), 3200 + k / 2, 60, 34);
  }
  if (far < 90 && g_beats % 46 == 0) audio_effect(SFX_HAZARD_THEIRS, 190 - far);
}

/* The avalanche: waits for somebody near in the last lap, runs, and opens the short cut in its first third. */
static void slope_beat(int last){
  struct Racer* r = g_racers;
  if (!slides){
    if (!last || chute < 0) return;
    /* As soon as anybody is so near that he will have it open, and we see it if we are near, too. */
    int until = lap_wrap(g_lap.cut[0].from - g_order[0]->at);
    int ours = lap_wrap(g_lap.cut[0].from - r->at);
    if (g_order[0]->laps < g_prix.laps - 1 || (until > M(330) && ours > M(330))) return;
    slides = 1;
    audio_effect(SFX_AVALANCHE_CRACK, 255);
    return;
  }
  if (slides > SLIDES) return;
  slides += 1;
  int gone = fx_muldiv(edge_length(chute), slides, SLIDES * 2 / 3);
  if (gone < edge_length(chute)){
    for (int i = 0; i < 3; ++i){
      struct Spot s;
      int back = fx_random(&g_seed, 30);
      int side = fx_random(&g_seed, 16);
      int up = fx_random(&g_seed, 2600);
      s.edge = chute;
      s.along = fx_max(gone - M(back), 0);
      s.across = M(side - 8);
      s.over = 0;
      s.yaw = 0;
      puff(&s, 0, 0, up, 330, 70);
    }
  }
  if (slides == SLIDES / 3){
    thing_tell("ava_fence", 1);
    chunk_show(tongue, 1);
    g_lap.cut[0].often = 88;
  }
  int far = lap_wrap(g_lap.cut[0].from - r->at) >> 16;
  if (far < 420) me.shake = fx_max(me.shake, 3);
  if (g_beats % 4 == 0) audio_hum(HUM_AVALANCHE, slides < SLIDES ? 220 : 0);
}

/* Nothing moves before the start. */
void eleven_beat(void){
  int last = g_racers[0].laps >= g_prix.laps - 1 || g_order[0]->laps >= g_prix.laps - 1;
  if (g_prix.phase < GP_RACE) return;
  plough_beat(last);
  slope_beat(last);
}

/* The plough with its blade and its lamps; the avalanche is made of sparks and pieces of the track. */
void eleven_draw(struct Frame* f){
  struct Spot s;
  if (plough >= to) return;
  lap_spot(&s, plough, PLOUGH_SIDE);
  struct Lie l;
  road_lie(&l, &s);
  int far = fx_near_hypot(l.x - me.car.lie.x, l.y - me.car.lie.y);
  if (far > M(300) || !in_sight(f, l.x, l.y, far)) return;
  struct FigureDraw* d = road_draw(f, FIG_HAUL, 0, &s, 0xFFFFFFFF);
  if (d){
    d->paint = 0x2AF;
    d->scale = 330;
    if (moves_round_eye(f, d, CM(520), CM(190), M(4))) return;
  }
  /* Its blade, and the two lamps that turn on its roof. */
  int a[3], b[3];
  int way = lap_back(&s) ? -1 : 1;
  for (int j = 0; j < 4; ++j){
    for (int k = 0; k < 3; ++k){
      a[k] = (&l.x)[k] + BYDIR(way * CM(520), l.ahead[k]) - BYDIR(way * CM(210), l.right[k]) + BYDIR(CM(20 + j * 38), l.up[k]);
      b[k] = (&l.x)[k] + BYDIR(way * CM(640), l.ahead[k]) + BYDIR(way * CM(230), l.right[k]) + BYDIR(CM(20 + j * 38), l.up[k]);
    }
    stroke_add(f, a, b, 42, STROKE_COVERS | (j & 1 ? 0x28F : 0xEEE));
  }
  int turn = g_beats * 1700 & ANGLE_MASK;
  for (int side = -1; side <= 1; side += 2){
    int size = 120 + (BYDIR(200, fx_cos(turn + (side > 0 ? ANGLE_HALF : 0))));
    if (size > 60) glow_add(f, l.x + BYDIR(CM(side * 90), l.right[0]), l.y + BYDIR(CM(side * 90), l.right[1]), l.z + CM(480), size, 0x2AF, GLOW_ROUND, 1);
  }
}
