/* What moves on the Corniche (tools/regions/gp_corniche.py): a windmill at the point and a train on the viaduct beside
 * ours. The mill's four sails stand in the file six times, each a sixth of a quarter farther round; one of the six is
 * shown. The train comes out of its tunnel when we come round the mill and runs beside us over the water, a little slower
 * than we are; in the second lap it is on its way back and meets us. In the last lap it comes with us once more, and all
 * round the cove they shoot confetti over the road. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define FRAMES 6
#define COACHES 4
#define COACH_LONG CM(1300)

static int vanes[FRAMES];            /* chunks */
static int railway;                  /* its edge, NONE */
static int train;                    /* where its nose is, 16.16 m along the railway, */
static int runs;                     /* 1 with us, -1 towards us, 0 not on its way */
static int sent;                     /* the lap in which it has set out last, one-based */
static int from;                     /* where on the lap that is */

void corniche_open(void){
  static char* names[FRAMES] = {"vanes_0", "vanes_1", "vanes_2", "vanes_3", "vanes_4", "vanes_5"};
  for (int i = 0; i < FRAMES; ++i){
    int t = region_thing(names[i]);
    vanes[i] = t < 0 ? NONE : g_region.things[t].chunk;
  }
  railway = region_edge("Railway");
  runs = sent = 0;
  int t = region_thing("train_comes");
  struct Spot s;
  int branch;
  from = -1;
  if (t >= 0){
    thing_spot(t, &s);
    from = lap_of(&s, &branch);
  }
  figure_file(FIG_LOCO);
  figure_file(FIG_COACH);
  /* Noon. What is baked as the night's low sun stands high in the south-west here, shadows are blue, and
   * what is baked as the morning is the light that sea and road throw back into them. */
  g_hour.sky.r = 168;
  g_hour.sky.g = 178;
  g_hour.sky.b = 202;
  g_hour.dusk.r = 176;
  g_hour.dusk.g = 162;
  g_hour.dusk.b = 134;
  g_hour.dawn.r = 66;
  g_hour.dawn.g = 66;
  g_hour.dawn.b = 72;
  g_hour.lamp.r = 220;
  g_hour.lamp.g = 210;
  g_hour.lamp.b = 190;
  g_hour.sun_yaw = DEGREES(222);
  g_hour.sun_up = DEGREES(50);
  g_hour.sky_top = 0x1656C0;
  g_hour.sky_middle = 0x3FA2EE;
  g_hour.sky_low = 0xCDF0FA;
  g_hour.haze = 0xBFE4F6;
  g_hour.haze_near = 120;
  g_hour.haze_far = 900;
  g_hour.clouds = 4;
}

/* A handful of coloured paper, shot up at a place of the lap. */
void show_confetti(int at, int side){
  static short papers[6] = {0x34E, 0x3CF, 0xE84, 0x7B3, 0xB6E, 0xFFF};
  struct Spot s;
  struct Lie lie;
  lap_spot(&s, lap_wrap(at), side);
  road_lie(&lie, &s);
  for (int i = 0; i < 12; ++i){
    unsigned k = fx_rand(&g_seed);
    spark_new(lie.x, lie.y, lie.z + CM(150), (int)(k & 0x1FFF) - 0x1000, (int)(k >> 8 & 0x1FFF) - 0x1000, 9000 + (int)(k >> 18 & 0xFFF), 80, 44 + (i & 3) * 10, papers[i % 6], SPARK_SPLINTER);
  }
}

/* The mill turns even before the start. The train runs only during a race and keeps to our pace while it goes our way. */
void corniche_beat(void){
  int now = g_beats / 5 % FRAMES;
  for (int i = 0; i < FRAMES; ++i) chunk_show(vanes[i], i == now);
  struct Racer* r = g_racers;
  if (railway < 0 || from < 0 || g_prix.phase < GP_RACE) return;
  int length = edge_length(railway);
  int gap = lap_wrap(r->at - from);
  if (!runs && gap < M(30) && sent != r->laps + 1){
    sent = r->laps + 1;
    runs = sent % 2 ? 1 : -1;
    train = runs > 0 ? M(150) : length - M(20);
    audio_effect(SFX_HORN_HAUL, 190);
  }
  if (r->laps == g_prix.laps - 1 && g_prix.phase == GP_RACE && g_beats % 14 == 0 && r->car->lie.sample->room != ROOM_TUNNEL)
    show_confetti(r->at + r->car->v * 30 + M(24), g_beats % 28 ? CM(860) : -CM(860));
  if (!runs) return;
  if (runs > 0) train += fx_clamp(r->car->v - SPEED(4), SPEED(46), SPEED(60));
  else train -= SPEED(36);
  struct Spot s;
  struct Lie lie;
  s.edge = railway;
  s.along = fx_clamp(train - runs * COACH_LONG * 2, 0, length);
  s.across = s.over = s.yaw = 0;
  road_lie(&lie, &s);
  int far = fx_near_hypot(lie.x - r->car->lie.x, lie.y - r->car->lie.y) >> 16;
  if (g_beats % 4 == 0) audio_hum(HUM_TRAIN, far < 160 ? 230 - far * 230 / 160 : 0);
  if (train > length + COACH_LONG * (COACHES + 1) || train < -COACH_LONG * (COACHES + 1)){
    runs = 0;
    audio_hum(HUM_TRAIN, 0);
  }
}

void corniche_draw(struct Frame* f){
  if (!runs) return;
  int length = edge_length(railway);
  for (int i = 0; i <= COACHES; ++i){
    struct Spot s;
    s.edge = railway;
    s.along = train - runs * COACH_LONG * i;
    s.across = 0;
    s.over = CM(35);
    s.yaw = runs > 0 ? 0 : ANGLE_HALF;
    if (s.along < M(6) || s.along > length - M(6)) continue;
    struct FigureDraw* d = road_draw(f, i ? FIG_COACH : FIG_LOCO, 0, &s, 0xFFFFFFFF);
    if (d) d->shine = 90;
  }
}
