/* Harbour Lights (tools/regions/gp_harbour.py). Two cranes load a freighter and swing their containers over the road, in
 * turn: a bell, two red lamps under the box, then it comes across, waits, and goes back. In the second lap, while we are
 * behind the stacks, the ship casts off: in the last lap its place at the wharf is empty and it stands out in the bay with
 * all its lamps, and the red containers in the corner of the canyon are gone, too. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define LOADS 2
#define ROUND 560                    /* beats from one crossing to the next */
#define OVER 190                     /* beats that one takes */
#define NEAR_SIDE M(17)              /* from the road's middle to where a box waits */
#define BOX_LONG CM(600)             /* half its size, as large as it is drawn */
#define BOX_WIDE CM(250)

/* What hangs on one crane. */
struct Load {
  int at;                            /* on the lap, 16.16 m */
  int side;                          /* now, to the right */
  int over;                          /* and how high */
  int goes;                          /* how far in this beat */
  int warns;                         /* it is about to come, or on its way */
};
static struct Load loads[LOADS];
static int over;                     /* where a box goes to and fro high over the way home, 16.16 m, -1 nowhere */
static int ship[2];                  /* chunks */
static int away;                     /* beats since it has cast off, 0: it lies there */
static int opened;

/* Finds the cranes and the pieces of the ship; the way through the corner is shut until the last lap. */
void harbour_show_open(void){
  static char* anchors[LOADS] = {"swing_0", "swing_1"};
  static char* pieces[2] = {"zone_ship_0", "zone_ship_1"};
  for (int i = 0; i < LOADS; ++i){
    struct Spot s;
    int branch;
    int t = region_thing(anchors[i]);
    loads[i].at = -1;
    if (t < 0) continue;
    thing_spot(t, &s);
    loads[i].at = lap_of(&s, &branch);
  }
  for (int i = 0; i < 2; ++i){
    int t = region_thing(pieces[i]);
    ship[i] = t < 0 ? NONE : g_region.things[t].chunk;
  }
  over = -1;
  int t = region_thing("ferries_over");
  if (t >= 0){
    struct Spot s;
    int branch;
    thing_spot(t, &s);
    over = lap_of(&s, &branch);
  }
  away = opened = 0;
  g_lap.cut[0].often = 0;
  figure_file(FIG_CONTAINER);
  figure_file(FIG_CRANE_HOOK);
  figure_file(FIG_FERRY);
  /* The sun is a hand's breadth over the breakwater; everything that looks west is copper, the rest violet. */
  g_hour.sky.r = 118;
  g_hour.sky.g = 98;
  g_hour.sky.b = 150;
  g_hour.dusk.r = 300;
  g_hour.dusk.g = 186;
  g_hour.dusk.b = 96;
  g_hour.dawn.r = 60;
  g_hour.dawn.g = 58;
  g_hour.dawn.b = 96;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sun_yaw = DEGREES(186);
  g_hour.sun_up = DEGREES(7);
  g_hour.moon_up = DEGREES(-30);
  g_hour.sky_top = 0x2B2A78;
  g_hour.sky_middle = 0xA2508E;
  g_hour.sky_low = 0xFFB25E;
  g_hour.haze = 0xE08A64;
  g_hour.haze_near = 90;
  g_hour.haze_far = 820;
  g_hour.stars = 1;
  g_hour.clouds = 7;
  g_hour.windows = 10;
  g_hour.wet = 6;
}

/* Where a box is so many beats into its round: it waits on one side, comes over, waits on the other. */
static void swing(struct Load* l, int beat){
  int half = beat % (2 * ROUND) >= ROUND;
  int k = fx_clamp(beat % ROUND, 0, OVER);
  int was = l->side;
  int way = fx_cos(ANGLE_HALF * k / OVER);     /* 1 .. -1 in 2.14 */
  l->side = BYDIR(NEAR_SIDE, half ? way : -way);
  l->goes = l->side - was;
  l->over = CM(90) + BYDIR(CM(420), DIR_ONE - fx_sin(ANGLE_HALF * k / OVER));
  l->warns = beat % ROUND > ROUND - 100 || k < OVER;
}

/* Swings both loads, lets the ship cast off, and opens the corner. Before the start everything hangs still. */
void harbour_show_beat(void){
  struct Racer* r = g_racers;
  int racing = g_prix.phase >= GP_RACE;
  for (int i = 0; i < LOADS; ++i){
    struct Load* l = &loads[i];
    if (l->at < 0) continue;
    int beat = (racing ? g_prix.time : 0) + OVER + 40 + i * (ROUND / 2);
    swing(l, beat);
    if (!racing) continue;
    if (fx_abs(l->side) < NEAR_SIDE - M(1)) gp_large(0, l->at, l->side, BOX_LONG, BOX_WIDE, l->over + M(4), 0, l->goes);
    int far = fx_abs(lap_wrap(l->at - r->at + g_lap.length / 2) - g_lap.length / 2) >> 16;
    if (far < 160 && beat % ROUND >= ROUND - 100 && beat % 25 == 0) audio_effect(SFX_CRANE_CLANK, 200 - far);
  }
  /* The ship leaves while we are behind the stacks for the second time, and the way through the corner opens. */
  int metres = lap_wrap(r->at + g_lap.line) >> 16;
  if (!away && r->laps == g_prix.laps - 2 && metres > 1100 && metres < 1900 && racing){
    away = 1;
    audio_effect(SFX_SHIP_HORN, 235);
  }
  if (away) away += 1;
  for (int i = 0; i < 2; ++i) chunk_show(ship[i], !away);
  if (!opened && g_order[0]->laps >= g_prix.laps - 1 && racing){
    opened = 1;
    thing_tell("red_wall", 1);
    thing_tell("corner_lamps", 1);
    g_lap.cut[0].often = 62;
    audio_effect(SFX_CRANE_CLANK, 150);
  }
}

/* A figure in the world, turned from the east against the sun. */
static struct FigureDraw* stands(struct Frame* f, int fig, int x, int y, int z, int turn, int size, int paint){
  if (f->figures >= DRAWN_FIGURES) return NULL;
  struct FigureDraw* d = &f->figure[f->figures++];
  d->fig = (short)fig;
  d->pose = d->pose2 = 0;
  d->mix = 0;
  d->x = x;
  d->y = y;
  d->z = z;
  d->ahead[0] = (short)fx_cos(turn);
  d->ahead[1] = (short)fx_sin(turn);
  d->ahead[2] = 0;
  d->right[0] = (short)fx_sin(turn);
  d->right[1] = (short)-fx_cos(turn);
  d->right[2] = 0;
  d->up[0] = d->up[1] = 0;
  d->up[2] = DIR_ONE;
  d->scale = (short)size;
  light_of_hour(&d->light, 90);
  d->paint = (short)paint;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 90;
  d->lamps = 0xFFFFFFFF;
  d->parts = 0;
  return d;
}

/* A box that the crane at the end of the wharf carries over the way home all the time, too high for anybody to touch. */
static void carried(struct Frame* f){
  struct Spot s;
  struct Lie l;
  if (over < 0) return;
  lap_spot(&s, over, BYDIR(M(17), fx_sin(g_beats * (ANGLE_TURN / 420))));
  road_lie(&l, &s);
  int far = fx_near_hypot(l.x - f->scene.cam.x, l.y - f->scene.cam.y);
  if (far > M(330) || !in_sight(f, l.x, l.y, far)) return;
  int z = l.z + M(11);
  stands(f, FIG_CONTAINER, l.x, l.y, z, fx_atan2(l.ahead[1], l.ahead[0]), 500, 0x5C4);
  for (int k = -1; k <= 1; k += 2){
    int a[3], b[3];
    a[0] = l.x + BYDIR(k * M(5), l.ahead[0]);
    a[1] = l.y + BYDIR(k * M(5), l.ahead[1]);
    a[2] = z + CM(510);
    b[0] = l.x + BYDIR(k * M(2), l.ahead[0]);
    b[1] = l.y + BYDIR(k * M(2), l.ahead[1]);
    b[2] = M(29);
    stroke_add(f, a, b, 8, STROKE_COVERS | 0x334);
  }
  glow_add(f, l.x, l.y, z - CM(20), 90, g_beats / 20 % 2 ? 0x34F : 0x126, GLOW_ROUND, 1);
}

/* The boxes on their ropes with lamps and shadow, and the ship once it has left. */
void harbour_show_draw(struct Frame* f){
  carried(f);
  static short paints[LOADS] = {0x3AF, 0x24E};
  for (int i = 0; i < LOADS; ++i){
    struct Load* l = &loads[i];
    struct Spot s;
    struct Lie lie;
    if (l->at < 0) continue;
    lap_spot(&s, l->at, l->side);
    road_lie(&lie, &s);
    int far = fx_near_hypot(lie.x - f->scene.cam.x, lie.y - f->scene.cam.y);
    if (far > M(260) || !in_sight(f, lie.x, lie.y, far)) continue;
    int z = lie.z + l->over;
    int turn = fx_atan2(lie.ahead[1], lie.ahead[0]);
    struct FigureDraw* d = stands(f, FIG_CONTAINER, lie.x, lie.y, z, turn, 500, paints[i]);
    if (d && moves_round_eye(f, d, BOX_LONG, BOX_WIDE, M(5))) continue;
    for (int k = -1; k <= 1; k += 2){
      int a[3], b[3];
      a[0] = lie.x + BYDIR(k * M(5), lie.ahead[0]);
      a[1] = lie.y + BYDIR(k * M(5), lie.ahead[1]);
      a[2] = z + CM(510);
      b[0] = lie.x + BYDIR(k * M(2), lie.ahead[0]);
      b[1] = lie.y + BYDIR(k * M(2), lie.ahead[1]);
      b[2] = M(29);
      stroke_add(f, a, b, 16, STROKE_COVERS | 0x212);
      if (l->warns && g_beats & 8) glow_add(f, a[0], a[1], z + CM(20), 330, 0x23F, GLOW_ROUND, 1);
    }
    /* Its shadow, where it will come down on somebody. */
    if (l->warns && fx_abs(l->side) < M(12)){
      int a[3], b[3];
      for (int k = 0; k < 3; ++k){
        a[k] = (&lie.x)[k] - BYDIR(M(6), lie.ahead[k]) + BYDIR(CM(5), lie.up[k]);
        b[k] = (&lie.x)[k] + BYDIR(M(6), lie.ahead[k]) + BYDIR(CM(5), lie.up[k]);
      }
      stroke_add(f, a, b, 400, STROKE_COVERS | 0x100);
    }
  }
  if (away){
    /* It goes out into the sun, first quickly, as nobody sees that. */
    int gone = M(120) + fx_min(away, 3600) * (M(1) / 20);
    stands(f, FIG_FERRY, M(40) - gone, -M(80) - gone / 2, -M(1), ANGLE_HALF + DEGREES(24), 1900, -1);
  }
}
