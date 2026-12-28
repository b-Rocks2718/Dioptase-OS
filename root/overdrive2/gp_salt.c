/* Salt Flat Sprint (tools/regions/gp_salt.py). The weather makes the laps: in the first the lake lies still and the sky
 * is in it; in the second a brown wall stands in the west; in the third the storm is over us. Three lorries with salt go
 * round on their own way all the time, slowly, and move aside for nobody. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"
#include "night.h"

#define LORRIES 3
#define WALLS 4
#define YACHTS 3
#define YACHT_FROM M(52)             /* so far from the middle of the road they turn round */
#define YACHT_SPEED (M(38) / 60)
#define LORRY_LARGE 420              /* how large they are drawn: 256 as made */

/* A lorry on its way round, 16.16 m each. */
struct Lorry {
  int at;                            /* on the lap */
  int side;
  int lane;                          /* where it wants to be */
};
static struct Lorry lorries[LORRIES];
static int walls[WALLS];             /* chunks */
static int yachts[YACHTS];           /* where on the lap the sails cross, -1 none, */
static int sailed[YACHTS];           /* and where between the two sides each of them is */
static int bound[YACHTS];            /* to which side it is on its way, 0: it waits */
static int storm;                    /* 0 .. 256: how much of it is here */
static int flash;                    /* beats left of a flash of lightning */
static struct Hour calm;             /* the sunrise */
static struct Hour wild;             /* and the storm */

void salt_show_open(void){
  static char* names[LORRIES] = {"lorry_0", "lorry_1", "lorry_2"};
  static char* pieces[WALLS] = {"zone_storm_0", "zone_storm_1", "zone_storm_2", "zone_storm_3"};
  for (int i = 0; i < LORRIES; ++i){
    struct Spot s;
    int branch;
    int t = region_thing(names[i]);
    lorries[i].at = -1;
    if (t < 0) continue;
    thing_spot(t, &s);
    lorries[i].at = lap_of(&s, &branch);
    lorries[i].side = lorries[i].lane = i & 1 ? M(10) : -M(10);
  }
  for (int i = 0; i < WALLS; ++i){
    int t = region_thing(pieces[i]);
    walls[i] = t < 0 ? NONE : g_region.things[t].chunk;
    chunk_show(walls[i], 0);
  }
  for (int i = 0; i < YACHTS; ++i){
    char name[8] = "yacht_0";
    struct Spot s;
    int branch;
    name[6] = (char)('0' + i);
    int t = region_thing(name);
    yachts[i] = -1;
    sailed[i] = i & 1 ? YACHT_FROM : -YACHT_FROM;
    bound[i] = 0;
    if (t < 0) continue;
    thing_spot(t, &s);
    yachts[i] = lap_of(&s, &branch);
  }
  figure_file(FIG_SAIL);
  storm = flash = 0;
  figure_file(FIG_HAUL);
  figure_file(FIG_TRAILER_TANK);
  /* The sun has just come up behind the camp: rose, gold and a green stripe, all of it twice. */
  g_hour.sky.r = 178;
  g_hour.sky.g = 156;
  g_hour.sky.b = 190;
  g_hour.dawn.r = 330;
  g_hour.dawn.g = 232;
  g_hour.dawn.b = 160;
  g_hour.dusk.r = 54;
  g_hour.dusk.g = 50;
  g_hour.dusk.b = 74;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sun_yaw = DEGREES(62);
  g_hour.sun_up = DEGREES(10);
  g_hour.sky_top = 0x2F62B4;
  g_hour.sky_middle = 0xC98CC0;
  g_hour.sky_low = 0xFFDC9E;
  g_hour.haze = 0xF6C6A8;
  g_hour.haze_near = 160;
  g_hour.haze_far = 1500;
  g_hour.stars = 0;
  g_hour.clouds = 6;
  g_hour.wet = 10;
  g_hour.mirror = 13;
  calm = g_hour;
  wild = calm;
  wild.sky.r = 150;
  wild.sky.g = 104;
  wild.sky.b = 78;
  wild.dawn.r = 90;
  wild.dawn.g = 56;
  wild.dawn.b = 30;
  wild.sky_top = 0x7A4A34;
  wild.sky_middle = 0xA8683E;
  wild.sky_low = 0xCE8A50;
  wild.haze = 0xC4824C;
  wild.haze_near = 4;
  wild.haze_far = 92;
  wild.sun_up = DEGREES(-20);
  wild.clouds = 12;
  wild.wet = 0;
  wild.mirror = 0;
}

/* Lorries, sails, and the weather, which follows our own laps. The storm takes 256 beats to come. */
void salt_show_beat(void){
  struct Racer* r = g_racers;
  int racing = g_prix.phase >= GP_RACE;
  for (int i = 0; i < LORRIES; ++i){
    struct Lorry* l = &lorries[i];
    if (l->at < 0 || !racing) continue;
    int speed = SPEED(21 + i * 2);
    l->at = lap_wrap(l->at + speed);
    if ((g_beats + i * 230) % 700 == 0) l->lane = M(fx_random(&g_seed, 3) * 10 - 10);
    int was = l->side;
    l->side = fx_toward(l->side, l->lane, CM(3));
    gp_large(0, l->at, l->side, M(9), CM(230), M(5), speed, l->side - was);
    int far = fx_abs(lap_wrap(l->at - r->at + g_lap.length / 2) - g_lap.length / 2) >> 16;
    if (far == 46 && g_beats % 8 == 0) audio_effect(SFX_HORN_HAUL, 170);
  }
  /* Sails on three wheels: each sets out when we come near, and is over before we are there. */
  for (int i = 0; i < YACHTS && racing; ++i){
    if (yachts[i] < 0) continue;
    int gap = lap_wrap(yachts[i] - r->at);
    if (!bound[i] && gap < M(250) && gap > M(200)) bound[i] = sailed[i] < 0 ? 1 : -1;
    sailed[i] += bound[i] * YACHT_SPEED;
    if (fx_abs(sailed[i]) > YACHT_FROM){
      sailed[i] = bound[i] * YACHT_FROM;
      bound[i] = 0;
    }
  }
  int last = r->laps >= g_prix.laps - 1;
  int before = r->laps == g_prix.laps - 2;
  for (int i = 0; i < WALLS; ++i) chunk_show(walls[i], before && racing);
  int was = storm;
  storm = fx_toward(storm, last ? 256 : 0, 1);
  if (storm != was && storm % 4 == 0){
    hour_between(&g_hour, &calm, &wild, storm);
    g_hour.haze_far = calm.haze_far + (wild.haze_far - calm.haze_far) * (512 - storm) / 256 * storm / 256;
  }
  if (last && !was) thing_tell("storm_lamps", 1);
  if (g_beats % 8 == 0) audio_hum(HUM_AVALANCHE, storm * 110 / 256);
  if (storm > 200){
    /* Sand runs over the road from the left. */
    if (g_beats % 3 == 0){
      struct Spot s;
      struct Lie l;
      int ahead = fx_random(&g_seed, 60);
      int side = fx_random(&g_seed, 26);
      int high = fx_random(&g_seed, 90);
      lap_spot(&s, r->at + M(8 + ahead), M(side - 16));
      road_lie(&l, &s);
      spark_new(l.x, l.y, l.z + CM(20 + high), BYDIR(CM(34), l.right[0]), BYDIR(CM(34), l.right[1]), 0, 40, 90, 0x5AD, SPARK_SMOKE);
    }
    if (flash) flash -= 1;
    else if (fx_random(&g_seed, 420) == 0) flash = 14;
    int bright = flash > 11 || (flash > 3 && flash < 7);
    g_hour.sky.r = (short)(bright ? 330 : wild.sky.r);
    g_hour.sky.g = (short)(bright ? 300 : wild.sky.g);
    g_hour.sky.b = (short)(bright ? 320 : wild.sky.b);
  }
}

/* The sails; one that waits stands at its side of the road and looks across it. */
static void yachts_draw(struct Frame* f){
  static short colours[YACHTS] = {0x34E, 0x2BF, 0xC73};
  for (int i = 0; i < YACHTS; ++i){
    struct Spot s;
    if (yachts[i] < 0) continue;
    lap_spot(&s, yachts[i], sailed[i]);
    struct FigureDraw* d = road_draw(f, FIG_SAIL, 0, &s, 0);
    if (!d) return;
    int way = (sailed[i] < 0) == !bound[i] || bound[i] > 0 ? 1 : -1;
    int x = d->ahead[0], y = d->ahead[1];
    /* It lies across the road, its bow to the other side. */
    d->ahead[0] = (short)(d->right[0] * way);
    d->ahead[1] = (short)(d->right[1] * way);
    d->right[0] = (short)(-x * way);
    d->right[1] = (short)(-y * way);
    d->scale = 460;
    d->paint = colours[i];
  }
}

/* Sails, sand in the air, and the lorries, each a cab and its trailer. */
void salt_show_draw(struct Frame* f){
  yachts_draw(f);
  f->dust = (short)(storm / 20);
  f->wind = (short)(storm / 6);
  for (int i = 0; i < LORRIES; ++i){
    struct Lorry* l = &lorries[i];
    if (l->at < 0) continue;
    for (int k = 0; k < 2; ++k){
      struct Spot s;
      lap_spot(&s, l->at + (k ? -M(6) : M(6)), l->side);
      struct FigureDraw* d = road_draw(f, k ? FIG_TRAILER_TANK : FIG_HAUL, 0, &s, 0xFFFFFFFF);
      if (!d) return;
      d->scale = LORRY_LARGE;
      moves_round_eye(f, d, M(6), CM(230), M(5));
    }
  }
}
