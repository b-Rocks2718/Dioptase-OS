/* Neon Mile (tools/regions/gp_mile.py): light that runs down the street and takes along whoever is in it.
 *
 * Every five seconds a bar of light sets out at the lower end of the mile and runs to the winding, a little faster than one
 * cruises. In both walls the tubes light up as it passes, over the road stands a gate of light. It overtakes: whoever is in
 * its stretch then is pushed to its own speed, so he stays in it as long as he keeps on straight and nobody gets
 * in his way. In the last lap it comes twice as often, and there are fireworks. An airship goes round over the roofs. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define STYLE_RUN 30                 /* as in the track's script: sixteen lamp styles, one every twenty metres, over and over */
#define STYLES 16
#define TUBE_M 20
#define WAVES 4
#define WAVE_FAST 74                 /* metres a second in the class of the night */
#define WAVE_BEFORE M(5)             /* it carries whoever is so far before its middle, */
#define WAVE_BEHIND M(24)            /* or behind it */
#define EVERY 300

static int begins, ends;             /* the mile on the lap, 16.16 m */
static int wave[WAVES];              /* how far each has come, 16.16 m; -1 none */
static int until;                    /* beats until the next one */
static int carried;                  /* beats for which one has carried us */
static int rocket[3];                /* beats of a firework, 0: none */
static int rocket_at[3][3];

/* Where on the lap a mark of the script stands, 16.16 m, or -1. */
static int mark(char* name){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  return lap_of(&s, &branch);
}

/* The first wave sets out a second after the start. */
void mile_open(void){
  begins = mark("mile_begins");
  ends = mark("mile_ends");
  for (int i = 0; i < WAVES; ++i) wave[i] = -1;
  for (int i = 0; i < 3; ++i) rocket[i] = 0;
  until = 60;
  carried = 0;
  figure_file(FIG_AIRSHIP);
  /* The blue hour: the sun is gone, the sky is not. */
  g_hour.sky.r = 104;
  g_hour.sky.g = 100;
  g_hour.sky.b = 168;
  g_hour.sky_top = 0x141A5C;
  g_hour.sky_middle = 0x4A46A8;
  g_hour.sky_low = 0xFF9A9C;
  g_hour.haze = 0x9C6CA4;
  g_hour.haze_near = 120;
  g_hour.haze_far = 1000;
  g_hour.windows = 14;
  g_hour.wet = 11;
  g_hour.stars = 5;
  g_hour.clouds = 5;
}

/* Ours, not the leader's: the show is for whoever plays. */
static int last_lap(void){ return g_prix.laps > 1 && g_racers[0].laps + 1 >= g_prix.laps; }

/* Up to three rockets at a time, high over what lies before us; each bursts in a ring that faces us. */
static void firework(void){
  static short papers[5] = {0x3CF, 0xF6E, 0xFC4, 0x4F8, 0x46F};
  struct Lie* l = &g_racers[0].car->lie;
  for (int i = 0; i < 3; ++i){
    int way = lap_back(&g_racers[0].car->at) ? -1 : 1;
    if (!rocket[i]){
      if (fx_random(&g_seed, 70)) continue;
      int ahead = M(130 + fx_random(&g_seed, 160)), aside = M(fx_random(&g_seed, 240) - 120);
      rocket[i] = 1;
      for (int k = 0; k < 2; ++k) rocket_at[i][k] = (&l->x)[k] + way * BYDIR(ahead, l->ahead[k]) + BYDIR(aside, l->right[k]);
      rocket_at[i][2] = l->z + M(46 + fx_random(&g_seed, 34));
      continue;
    }
    if (++rocket[i] > 100) rocket[i] = 0;
    if (rocket[i] == 26){
      int colour = papers[fx_random(&g_seed, 5)];
      for (int k = 0; k < 18; ++k){
        int a = k * ANGLE_TURN / 18;
        int fast = k & 1 ? 26000 : 17000;
        spark_new(rocket_at[i][0], rocket_at[i][1], rocket_at[i][2], BYDIR(fast, BYDIR(l->right[0], fx_cos(a))), BYDIR(fast, BYDIR(l->right[1], fx_cos(a))), BYDIR(fast, fx_sin(a)) + 6000, 70, 420, colour, SPARK_FLOAT);
      }
      audio_effect(SFX_EXHAUST_POP, 130);
    }
  }
}

/* Sends the waves off and lets them carry whoever is in one and drives fast enough. A push lasts two beats, so it ends with the
 * wave. */
void mile_beat(void){
  if (begins < 0 || ends < 0 || g_prix.phase < GP_RACE) return;
  int length = lap_wrap(ends - begins);
  if (--until <= 0){
    until = last_lap() ? EVERY / 2 : EVERY;
    for (int i = 0; i < WAVES; ++i) if (wave[i] < 0){ wave[i] = 0; break; }
  }
  int with_us = 0;
  for (int i = 0; i < WAVES; ++i){
    if (wave[i] < 0) continue;
    wave[i] += gp_quick(SPEED(WAVE_FAST));
    if (wave[i] > length){ wave[i] = -1; continue; }
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* r = &g_racers[k];
      if (r->branch || r->fetched || r->hit) continue;
      int here = lap_wrap(r->at - begins) - wave[i];
      if (here > WAVE_BEFORE || here < -WAVE_BEHIND || r->car->v < SPEED(30)) continue;
      /* Those at its tail a little more, so that they come forward in it, those at its head a little less. */
      gp_push(r, gp_quick(SPEED(WAVE_FAST)) - gp_quick(CRUISE) + (here < -M(9) ? SPEED(3) : -SPEED(1)), 2);
      if (k == 0) with_us = 1;
    }
  }
  if (with_us && !carried) audio_effect(SFX_GP_SLINGSHOT, 220);
  carried = with_us ? carried + 1 : 0;
  if (last_lap()) firework();
}

/* Whether the tubes at a place of the mile burn, 16 or 0: from fourteen metres before a wave to forty-six behind it. */
static int tube(int at){
  int best = 0;
  for (int i = 0; i < WAVES; ++i){
    if (wave[i] < 0) continue;
    int here = at - wave[i] >> 16;
    if (here < 14 && here > -46) best = 16;
  }
  return best;
}

/* Which tubes burn in this picture, the gates of light, and the airship. */
void mile_draw(struct Frame* f){
  if (begins < 0 || ends < 0) return;
  int length = lap_wrap(ends - begins);
  /* Sixteen styles serve the whole mile over and over: it is the stretch round the eye that counts. */
  int us = lap_wrap(g_racers[0].at - begins);
  int first = us < length + M(100) ? fx_max((us >> 16) / TUBE_M - 3, 0) : 0;
  for (int k = 0; k < STYLES; ++k){
    int tube_at = first + (k - first % STYLES + STYLES) % STYLES;
    f->scene.style[STYLE_RUN + k] = (unsigned char)tube(M(tube_at * TUBE_M + TUBE_M / 2));
  }
  for (int i = 0; i < WAVES; ++i){
    struct Spot s;
    struct Lie lie;
    if (wave[i] < 0) continue;
    lap_spot(&s, lap_wrap(begins + wave[i]), 0);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far > M(420) || !in_sight(f, lie.x, lie.y, far)) continue;
    /* A gate of light over the road, and its mirror image on it. */
    int a[3], b[3], c[3], d[3];
    for (int k = 0; k < 3; ++k){
      a[k] = (&lie.x)[k] - BYDIR(CM(1000), lie.right[k]) + BYDIR(CM(10), lie.up[k]);
      b[k] = a[k] + BYDIR(CM(830), lie.up[k]);
      d[k] = (&lie.x)[k] + BYDIR(CM(1000), lie.right[k]) + BYDIR(CM(10), lie.up[k]);
      c[k] = d[k] + BYDIR(CM(830), lie.up[k]);
    }
    stroke_add(f, a, b, 130, 0xF93);
    stroke_add(f, b, c, 130, 0xF6A);
    stroke_add(f, c, d, 130, 0xB4F);
    stroke_add(f, a, b, 40, 0xFFE);
    stroke_add(f, b, c, 40, 0xFFF);
    stroke_add(f, c, d, 40, 0xFEF);
    /* What it leaves behind it on the road. */
    for (int k = 0; k < 3; ++k){
      int from[3], to[3];
      for (int j = 0; j < 3; ++j){
        int p = (&lie.x)[j] - BYDIR(M(k * 8) * (s.yaw ? -1 : 1), lie.ahead[j]) + BYDIR(CM(6), lie.up[j]);
        from[j] = p - BYDIR(CM(940), lie.right[j]);
        to[j] = p + BYDIR(CM(940), lie.right[j]);
      }
      stroke_add(f, from, to, 90 - k * 24, dimmed(0xD5C, 13 - k * 4));
    }
  }
  /* The airship: round the tower, slowly. */
  int angle = g_beats * 9 & ANGLE_MASK;
  int x = M(60) + BYDIR(M(210), fx_cos(angle)), y = M(120) + BYDIR(M(330), fx_sin(angle));
  int far = fx_near_hypot(x - me.car.lie.x, y - me.car.lie.y);
  if (far > M(620) || !in_sight(f, x, y, far)) return;
  struct Spot s;
  lap_spot(&s, begins, 0);
  struct FigureDraw* ship = road_draw(f, FIG_AIRSHIP, 0, &s, g_beats >> 5 & 1 ? 0xFFFFFFFF : 0);
  if (!ship) return;
  int course = fx_atan2(BYDIR(M(330), fx_cos(angle)), -BYDIR(M(210), fx_sin(angle)));
  ship->x = x;
  ship->y = y;
  ship->z = M(74);
  ship->ahead[0] = (short)fx_cos(course);
  ship->ahead[1] = (short)fx_sin(course);
  ship->right[0] = (short)fx_sin(course);
  ship->right[1] = (short)-fx_cos(course);
  ship->ahead[2] = ship->right[2] = ship->up[0] = ship->up[1] = 0;
  ship->up[2] = 16384;
  ship->light.r = ship->light.g = ship->light.b = 200;
}
