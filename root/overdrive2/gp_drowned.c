/* Drowned Road (tools/regions/gp_drowned.py): the tide comes in from lap to lap. While we are on the motorway, with the
 * sands behind us, it rises by a step:
 *
 *   EBB     the first lap: sand, pools, people with lanterns among the walls
 *   FILM    the second: the first water lies on the way
 *   FLOOD   the third: the sea is over it. One floats: the wheels hold less, waves come towards one and throw the car into
 *           the air, where a trick can be done; the way through the wreck carries only those who are fast
 *
 * Way and sand get other pictures (Scene.turn) and other ground; the church rings when the water comes. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "things.h"
#include "figures.h"

#define EBB 0
#define FILM 1
#define FLOOD 2
#define GROUPS_MOST 12
#define WAVE_EVERY M(150)            /* from one wave to the next */
#define WAVE_RUNS (M(9) / 60)        /* how far one comes in a beat */
#define WAVE_HIGH CM(120)
#define WAVE_PIECES 6                /* of five metres, across the way */
#define WHEEL_CABINS 12
#define HOLD_AFLOAT 176              /* of 256: the grip of a car that floats */
#define SMOOTH 90                    /* what the way may bend where a wave stands up, as Step.bend */

static int from, to;                 /* the sands: where on the lap they begin and end, 16.16 m; -1: not this track */
static int turns;                    /* and where the tide does */
static int state;
static int since;                    /* beats in it */
static int hub;                      /* the thing in the middle of the big wheel */
static int run;                      /* how far the waves have come */
static int cutting;                  /* the edge of the way through the wreck, NONE */
static short ebbs[GROUPS_MOST], floods[GROUPS_MOST];
static int ebb_many, flood_many;

/* Where on the lap a mark of the script stands, 16.16 m, or -1. */
static int mark(char* name){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  return lap_of(&s, &branch);
}

/* Whether a name begins like this. */
static int begins(char* name, char* with){
  while (*with) if (*with++ != *name++) return 0;
  return 1;
}

/* What there is to be seen at a state of the tide. */
static void flood(int now){
  state = now;
  since = 0;
  for (int i = 0; i < ebb_many; ++i) chunk_show(ebbs[i], now != FLOOD);
  for (int i = 0; i < flood_many; ++i) chunk_show(floods[i], now == FLOOD);
}

/* Collects the pieces that are only there without water or only in it, and begins with the ebb. */
void drowned_open(void){
  from = mark("sand_begins");
  to = mark("sand_ends");
  turns = mark("tide_turns");
  cutting = region_edge("Keel");
  hub = region_thing("wheel_hub");
  ebb_many = flood_many = run = 0;
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_GATE || t->name < 0 || t->chunk < 0) continue;
    if (begins(region_name(t->name), "ebb_") && ebb_many < GROUPS_MOST) ebbs[ebb_many++] = t->chunk;
    if (begins(region_name(t->name), "flood_") && flood_many < GROUPS_MOST) floods[flood_many++] = t->chunk;
  }
  flood(EBB);
  /* The moon stands high over the sea and does nearly all of it: silver from the north-east, a deep blue in the shadows. */
  g_hour.sky.r = 78;
  g_hour.sky.g = 96;
  g_hour.sky.b = 150;
  g_hour.dusk.r = 96;
  g_hour.dusk.g = 124;
  g_hour.dusk.b = 158;
  g_hour.dawn.r = 34;
  g_hour.dawn.g = 34;
  g_hour.dawn.b = 60;
  g_hour.lamp.r = g_hour.lamp.g = g_hour.lamp.b = 256;
  g_hour.sun_up = DEGREES(-20);
  g_hour.moon_yaw = DEGREES(66);
  g_hour.moon_up = DEGREES(17);
  g_hour.sky_top = 0x060C2C;
  g_hour.sky_middle = 0x16356C;
  g_hour.sky_low = 0x5FA0B4;
  g_hour.haze = 0x2C5876;
  g_hour.haze_near = 110;
  g_hour.haze_far = 760;
  g_hour.stars = 12;
  g_hour.clouds = 3;
  g_hour.windows = 14;
  g_hour.wet = 9;
  g_hour.rain = g_hour.snow = 0;
}

/* How high a wave stands at a place of the lap: nothing at the ends of the sands and in the bends. */
static int stands(int at){
  int in = lap_wrap(at - from), out = lap_wrap(to - at), all = lap_wrap(to - from);
  if (in > all) return 0;
  int k = fx_clamp(fx_min(in, out) / M(40) * 256 + (fx_min(in, out) % M(40)) / (M(40) / 256), 0, 256);
  int bend = 0;
  for (int i = -1; i <= 1; ++i) bend = fx_max(bend, fx_abs(lap_step(lap_wrap(at + i * M(14)))->bend));
  k = k * fx_clamp((SMOOTH * 2 - bend) * 4, 0, 256) >> 8;
  return WAVE_HIGH / 256 * k;
}

/* Where the wave with this number is now. */
static int wave_at(int i){
  int all = lap_wrap(to - from);
  int many = all / WAVE_EVERY;
  return lap_wrap(from + (int)((unsigned)(all / many * (i + 1) - run % (all / many))));
}

/* How many of them there are on the sands at once. */
static int waves(void){ return lap_wrap(to - from) / WAVE_EVERY; }

/* Water that a car throws up at both sides. */
static void spray(struct Racer* r){
  struct Car* c = r->car;
  struct Lie* l = &c->lie;
  if (c->air || c->fall || c->v < SPEED(18) || fx_abs(gp_ahead(g_racers, r)) > M(90)) return;
  int out = (g_beats + r->no) & 1 ? 1 : -1;
  unsigned k = fx_rand(&g_seed);
  int x = l->x + BYDIR(out * CM(95), l->right[0]), y = l->y + BYDIR(out * CM(95), l->right[1]);
  int wide = CM(4) + (int)(k & 0xFFF);
  spark_new(x, y, l->z + CM(12), BYDIR(out * wide, l->right[0]), BYDIR(out * wide, l->right[1]), (state == FLOOD ? 3300 : 2100) + (int)(k >> 12 & 0x7FF), 22, 34 + (int)(k >> 24 & 31), state == FLOOD ? 0xCD7 : 0xBA8, SPARK_SMOKE);
  if (state == FLOOD && (k >> 30) == 0) spark_new(x, y, l->z + CM(10), BYDIR(out * wide / 2, l->right[0]), BYDIR(out * wide / 2, l->right[1]), 2600, 30, 34, 0xFF7, SPARK_LIGHT);
}

/* What is under the wheels of a car at this state. The ground in the road's file stays what it is: setts, and in the way
 * through the wreck sand. A car that floats holds less, and what setts or sand take from its speed it gets back; in the
 * wreck, where the water is deep, only a fast one does. */
static void wade(struct Racer* r, int on_way){
  struct Car* c = r->car;
  int ground = c->lie.sample->ground;
  int keel = r->branch && c->at.edge == cutting;
  g_hold[r->no] = 256;
  if (state != FLOOD || c->fall || (!on_way && !keel)) return;
  g_hold[r->no] = keel ? HOLD_AFLOAT + 40 : HOLD_AFLOAT;         /* between the walls of the wreck the water lies still */
  if (c->air || c->v <= 0) return;
  c->v += FXMUL(c->v, ground == GROUND_SAND ? 500 : ground == GROUND_COBBLES ? 60 : 0);
  if (keel && c->v < SPEED(38) && !c->floats){
    c->fall = 1;
    c->did |= DID_FALL;
    if (r == g_racers) audio_effect(SFX_WATER_SPLASH, 255);
  }
}

/* The waves run towards the race. Whoever meets one is thrown up by it, the higher the faster. */
static void swell(void){
  run += WAVE_RUNS;
  for (int i = 0; i < waves(); ++i){
    int at = wave_at(i);
    int high = stands(at);
    if (high < CM(40)) continue;
    for (int k = 0; k < g_prix.many; ++k){
      struct Racer* r = &g_racers[k];
      struct Car* c = r->car;
      int by = lap_wrap(r->at - at + g_lap.length / 2) - g_lap.length / 2;
      if (r->branch || c->air || c->fall || c->floats || by < -CM(60) || by > c->v + WAVE_RUNS || c->v < SPEED(16)) continue;
      c->air = 1;
      c->at.over = CM(20);
      c->climb = FXMUL(c->v, high / 14) + SPEED(1);
      c->did |= DID_JUMP;
      if (k == 0){
        audio_effect(SFX_WATER_SPLASH, 210);
        me.shake = fx_max(me.shake, 3);
      }
      for (int n = 0; n < 6; ++n){
        unsigned dice = fx_rand(&g_seed);
        spark_new(c->lie.x, c->lie.y, c->lie.z + CM(20), (int)(dice & 0x1FFF) - 0x1000, (int)(dice >> 8 & 0x1FFF) - 0x1000, 5200 + (int)(dice >> 18 & 0xFFF), 34, 60 + (n & 3) * 16, 0xED9, SPARK_SMOKE);
      }
    }
  }
}

/* The tide turns where we are on the motorway, by our own laps: nobody sees the water jump. Then it acts on every car on the
 * sands. */
void drowned_beat(void){
  if (from < 0 || to < 0 || turns < 0) return;
  ++since;
  if (g_prix.phase < GP_RACE) return;
  struct Racer* r = g_racers;
  int now = fx_min(r->laps + (lap_wrap(r->at - turns) < M(700) && r->at > turns), g_prix.laps > 1 ? FLOOD : EBB);
  if (now > state && lap_wrap(r->at - turns) < M(120)){
    flood(now);
    audio_effect(SFX_BELL_UNDER, 255);
  }
  if (state == EBB) return;
  int all = lap_wrap(to - from);
  for (int i = 0; i < g_prix.many; ++i){
    int on = lap_wrap(g_racers[i].at - from) < all;
    wade(&g_racers[i], on);
    if (on && (state == FLOOD || (g_beats + i) % 3 == 0)) spray(&g_racers[i]);
  }
  if (state == FLOOD && lap_wrap(r->at - from) < all && !r->car->air && r->car->v > SPEED(20) && g_beats % 24 == 0) audio_effect(SFX_WATER_SPLASH, 50);
  if (state == FLOOD) swell();
}

/* A wave: a slope of dark water, a crest that glows and is nowhere level, and the slope behind it. */
static void wave_draw(struct Frame* f, int at, int high){
  static short lines[4][3] = {{-230, 14, 0x742}, {-110, 62, 0xA84}, {0, 108, 0xFFD}, {100, 48, 0xA95}};
  struct Spot s;
  struct Lie lie;
  lap_spot(&s, at, 0);
  road_lie(&lie, &s);
  int far = fx_near_hypot(lie.x - f->scene.cam.x, lie.y - f->scene.cam.y);
  if (far < M(5) || far > M(170) || !in_sight(f, lie.x, lie.y, far)) return;
  int way = lap_back(&s) ? -1 : 1;
  for (int i = 3; i >= 0; --i){
    int last[3];
    for (int k = 0; k <= WAVE_PIECES; ++k){
      int here[3];
      int side = M(5) * k - M(5) * WAVE_PIECES / 2;
      int round = fx_sin(ANGLE_HALF * k / WAVE_PIECES);          /* it runs out at its ends */
      int swing = fx_sin(k * 9000 + (at >> 6) + i * 5000);
      int up = high / 112 * lines[i][1];
      up = BYDIR(up, round) + BYDIR(BYDIR(up, round) / 4, swing);
      int along = (CM(lines[i][0]) + BYDIR(CM(90), fx_sin(k * 12000 + (at >> 7)))) * way;
      for (int j = 0; j < 3; ++j) here[j] = (&lie.x)[j] + BYDIR(along, lie.ahead[j]) + BYDIR(side, lie.right[j]) + BYDIR(up, lie.up[j]);
      if (k) stroke_add(f, last, here, i == 2 ? 26 : 90, STROKE_COVERS | lines[i][2]);
      for (int j = 0; j < 3; ++j) last[j] = here[j];
    }
  }
}

/* The cabins of the big wheel on the pier go round. */
static void wheel_draw(struct Frame* f){
  static short inks[4] = {0x6CF, 0x55F, 0xDF7, 0xF8D};
  if (hub < 0) return;
  struct Thing* t = &g_region.things[hub];
  int x = FROM_UNITS(t->x), y = FROM_UNITS(t->y), z = FROM_UNITS(t->z);
  int far = fx_near_hypot(x - me.car.lie.x, y - me.car.lie.y);
  if (far > M(700) || !in_sight(f, x, y, far)) return;
  for (int i = 0; i < WHEEL_CABINS; ++i){
    int turn = i * (ANGLE_TURN / WHEEL_CABINS) + g_beats * 40;
    glow_add(f, x + BYDIR(M(24), fx_cos(turn)), y, z + BYDIR(M(24), fx_sin(turn)), 300, inks[i & 3], GLOW_ROUND, 0);
  }
}

/* Which pictures way and sand have in this frame, the big wheel, and the waves of the flood. */
void drowned_draw(struct Frame* f){
  if (from < 0) return;
  f->scene.turn = (unsigned char)state;
  wheel_draw(f);
  if (state == FLOOD) for (int i = 0; i < waves(); ++i){
    int at = wave_at(i);
    int high = stands(at);
    if (high >= CM(40)) wave_draw(f, at, high);
  }
}
