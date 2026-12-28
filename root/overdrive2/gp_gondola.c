/* Gondola (tools/regions/gp_gondola.py). Three small cable lines run over the track, their cabins to and fro as they have
 * always done; the large ones, on whose roofs one drives, stand still for the race. When somebody begins the last lap, the
 * one that has hung before the upper cable has gone, and the way on the cable itself is open. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define LINES 3
#define CARS 4                       /* on each line */
#define LINE_TIME 2600               /* beats from one end to the other */

static int ends[LINES][2][3];        /* where the lines begin and end, 16.16 m */
static int lines;
static int opened;

/* Finds the ends of the small lines and shuts the short cut over the cable until the last lap. */
void gondola_open(void){
  static char* names[LINES][2] = {{"cars_0_a", "cars_0_b"}, {"cars_1_a", "cars_1_b"}, {"cars_2_a", "cars_2_b"}};
  lines = opened = 0;
  for (int i = 0; i < LINES; ++i){
    int a = region_thing(names[i][0]);
    int b = region_thing(names[i][1]);
    if (a < 0 || b < 0) continue;
    for (int k = 0; k < 2; ++k){
      struct Thing* t = &g_region.things[k ? b : a];
      ends[lines][k][0] = FROM_UNITS(t->x);
      ends[lines][k][1] = FROM_UNITS(t->y);
      ends[lines][k][2] = FROM_UNITS(t->z);
    }
    ++lines;
  }
  for (int i = 0; i < g_lap.cuts; ++i) if (g_lap.cut[i].often == 1) g_lap.cut[i].often = 0;
  figure_file(FIG_GONDOLA);
  /* Ten in the morning in winter: a white sun, blue in every shadow, and light from below, from the clouds. */
  g_hour.sky.r = 150;
  g_hour.sky.g = 176;
  g_hour.sky.b = 224;
  g_hour.dusk.r = 190;
  g_hour.dusk.g = 172;
  g_hour.dusk.b = 138;
  g_hour.dawn.r = 60;
  g_hour.dawn.g = 66;
  g_hour.dawn.b = 80;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 200;
  g_hour.sun_yaw = DEGREES(214);
  g_hour.sun_up = DEGREES(38);
  g_hour.sky_top = 0x0C3FA8;
  g_hour.sky_middle = 0x3C92EA;
  g_hour.sky_low = 0xE4F4FF;
  g_hour.haze = 0xD8ECFC;
  g_hour.haze_near = 140;
  g_hour.haze_far = 1000;
  g_hour.clouds = 1;
  g_hour.wet = 0;
}

/* Only one thing happens here, once: the leader begins the last lap, and the way on the cable is open. */
void gondola_beat(void){
  if (opened || g_prix.phase < GP_RACE || g_order[0]->laps < g_prix.laps - 1) return;
  opened = 1;
  thing_tell("cable_shut", 1);
  for (int i = 0; i < g_lap.cuts; ++i) if (!g_lap.cut[i].often) g_lap.cut[i].often = 40;
  audio_effect(SFX_CRANE_CLANK, 200);
}

/* The cabins, each a place on its line; where they turn at an end nobody looks. */
void gondola_draw(struct Frame* f){
  for (int i = 0; i < lines; ++i) for (int k = 0; k < CARS * 2; ++k){
    int back = k >= CARS;
    int t = (g_beats + k % CARS * (LINE_TIME / CARS) + i * 300) % LINE_TIME;
    if (back) t = LINE_TIME - t;
    int p[3];
    for (int j = 0; j < 3; ++j) p[j] = ends[i][0][j] + (ends[i][1][j] - ends[i][0][j]) / LINE_TIME * t;
    p[1] += back ? M(4) : -M(4);
    p[2] -= BYDIR(M(9), fx_sin(t * (ANGLE_HALF / 16) / (LINE_TIME / 16)));
    int far = fx_near_hypot(p[0] - f->scene.cam.x, p[1] - f->scene.cam.y);
    if (far > M(420) || !in_sight(f, p[0], p[1], far) || f->figures >= DRAWN_FIGURES) continue;
    int turn = fx_atan2(ends[i][1][1] - ends[i][0][1], ends[i][1][0] - ends[i][0][0]);
    struct FigureDraw* d = &f->figure[f->figures++];
    d->fig = FIG_GONDOLA;
    d->pose = d->pose2 = 0;
    d->mix = 0;
    d->x = p[0];
    d->y = p[1];
    d->z = p[2];
    d->ahead[0] = (short)fx_cos(turn);
    d->ahead[1] = (short)fx_sin(turn);
    d->right[0] = (short)fx_sin(turn);
    d->right[1] = (short)-fx_cos(turn);
    d->ahead[2] = d->right[2] = d->up[0] = d->up[1] = 0;
    d->up[2] = DIR_ONE;
    d->scale = 420;
    light_of_hour(&d->light, 40);
    d->paint = (short)(i == 1 ? 0x3AF : i ? 0xC73 : 0x33E);
    d->look = LOOK_PLAIN;
    d->much = 0;
    d->tint = 0;
    d->shine = 80;
    d->lamps = d->parts = 0;
  }
}
