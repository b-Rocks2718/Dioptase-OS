/* The Upside Down Docks (tools/regions/gp_docks.py): four cranes, two on the quay and two on the ceiling, that carry a
 * container across the road, to and fro, just over the ground. One on the quay and one on the ceiling work in the first lap,
 * three in the second, all four in the last. A container is as long as two cars along the road and narrow, and it stands
 * still for a moment at either side: there is always half a road beside it, and one sees from afar on which side that will
 * be. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define HOOKS 4
#define WIDE CM(640)                 /* how far to either side it goes */
#define ROUND 420                    /* beats for once to and fro */

static int hook[HOOKS];              /* where on the lap, 16.16 m; -1 none */
static int busy;                     /* how many work */
static int from[HOOKS];              /* the beat in which each has begun */

void docks_open(void){
  char name[8] = "hook_0";
  for (int i = 0; i < HOOKS; ++i){
    struct Spot s;
    int branch;
    name[5] = (char)('0' + i);
    int t = region_thing(name);
    hook[i] = -1;
    if (t < 0) continue;
    thing_spot(t, &s);
    hook[i] = lap_of(&s, &branch);
  }
  busy = 0;
  figure_file(FIG_CONTAINER);
  figure_file(FIG_CRANE_HOOK);
  /* The sun has just touched the water: everything is orange on one side and violet on the other. */
  g_hour.sky.r = 120;
  g_hour.sky.g = 100;
  g_hour.sky.b = 150;
  g_hour.dusk.r = 250;
  g_hour.dusk.g = 158;
  g_hour.dusk.b = 84;
  g_hour.dawn.r = 60;
  g_hour.dawn.g = 44;
  g_hour.dawn.b = 86;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sky_top = 0x2B2C74;
  g_hour.sky_middle = 0xB4568E;
  g_hour.sky_low = 0xFFB45E;
  g_hour.haze = 0xD98A6A;
  g_hour.haze_near = 130;
  g_hour.haze_far = 1000;
  g_hour.sun_yaw = DEGREES(172);
  g_hour.sun_up = DEGREES(7);
  g_hour.clouds = 8;
  g_hour.windows = 12;
}

/* Which one works as the number n: a crane on the quay first, then one on the ceiling. */
static int order(int n){
  static char who[HOOKS] = {0, 2, 1, 3};
  return who[n];
}

/* Where the container of a crane is now, 16.16 m right of the middle, and how far it gets in this beat. It slows down at
 * either side. */
static int place(int i, int* goes){
  int angle = (g_beats - from[i]) * (ANGLE_TURN / ROUND) & ANGLE_MASK;
  *goes = fx_muldiv(WIDE, fx_cos(angle), 16384) / (ROUND * 100 / 628);
  return fx_muldiv(WIDE, fx_sin(angle), 16384);
}

/* Puts one more crane to work when it is time, and says where every container is in this beat. Before the start one of them
 * works already. */
void docks_beat(void){
  int want = g_prix.phase < GP_RACE ? 1 : g_racers[0].laps + 1 >= g_prix.laps ? HOOKS : fx_min(g_order[0]->laps + 2, 3);
  while (busy < want){
    from[order(busy)] = g_beats;
    ++busy;
    if (busy > 1) audio_effect(SFX_CRANE_CLANK, 200);
  }
  for (int n = 0; n < busy; ++n){
    int i = order(n), goes;
    if (hook[i] < 0) continue;
    int side = place(i, &goes);
    gp_large(0, hook[i], side, M(6) + CM(20), CM(135), M(3), 0, goes);
    int far = fx_abs(lap_wrap(g_racers[0].at - hook[i] + g_lap.length / 2) - g_lap.length / 2) >> 16;
    if (far < 90 && fx_abs(goes) < CM(1) && (g_beats - from[i]) % (ROUND / 2) == ROUND / 4) audio_effect(SFX_CRANE_CLANK, 220 - far * 2);
  }
}

/* The containers with their chains, large on purpose, and a red lamp on the side to which each goes. */
void docks_draw(struct Frame* f){
  static short paint[HOOKS] = {0x2BF, 0xDC4, 0x34F, 0x6E7};
  for (int n = 0; n < busy; ++n){
    int i = order(n), goes;
    struct Spot s;
    struct Lie lie;
    if (hook[i] < 0) continue;
    int side = place(i, &goes);
    lap_spot(&s, hook[i], side);
    s.over = CM(35);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
    if (far > M(420) || !in_sight(f, lie.x, lie.y, far)) continue;
    struct FigureDraw* d = road_draw(f, FIG_CONTAINER, 0, &s, 0);
    if (!d) return;
    d->scale = 512;
    if (moves_round_eye(f, d, M(6) + CM(20), CM(135), CM(270))) continue;
    d->paint = paint[i];
    d->shine = 60;
    d->light.r = fx_max(d->light.r, 230);
    d->light.g = fx_max(d->light.g, 215);
    d->light.b = fx_max(d->light.b, 215);
    /* Four chains to the hook, and from there the rope, up to the crane or down to the ceiling's far side. */
    int top[3], a[3], b[3], rope[3];
    for (int k = 0; k < 3; ++k) top[k] = (&lie.x)[k] + BYDIR(CM(860), lie.up[k]);
    for (int k = 0; k < 3; ++k) rope[k] = top[k] + BYDIR(CM(1400), lie.up[k]);
    for (int e = -1; e <= 1; e += 2) for (int j = -1; j <= 1; j += 2){
      for (int k = 0; k < 3; ++k) a[k] = (&lie.x)[k] + BYDIR(CM(540), lie.up[k]) + BYDIR(e * CM(560), lie.ahead[k]) + BYDIR(j * CM(110), lie.right[k]);
      stroke_add(f, a, top, 8, STROKE_COVERS | 0x112);
    }
    stroke_add(f, top, rope, 12, STROKE_COVERS | 0x112);
    /* Lamps at its corners: red where it is going to, so that one reads its way. */
    for (int j = -1; j <= 1; j += 2){
      int lit = (goes > 0) == (j > 0);
      for (int k = 0; k < 3; ++k) b[k] = (&lie.x)[k] + BYDIR(CM(280), lie.up[k]) - BYDIR((lap_back(&s) ? -1 : 1) * CM(610), lie.ahead[k]) + BYDIR(j * CM(150), lie.right[k]);
      if (lit && g_beats >> 3 & 1) glow_add(f, b[0], b[1], b[2], 260, 0x2AF, GLOW_ROUND, 0);
    }
  }
}
