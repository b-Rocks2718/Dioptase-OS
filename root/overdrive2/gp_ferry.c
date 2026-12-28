/* Ferry Hop (tools/regions/gp_ferry.py): the ferry that is part of the road, and a regatta.
 *
 *   lying     the first lap: its flaps are down on both piers; one drives through it
 *   out       the second: the flaps are up, it lies in the middle of the sound and drifts from side to side. One leaps from
 *             the pier onto its deck, and its far flap throws one on to the other pier
 *   gone      the third: it sails away; there is only water, and the wing
 *
 * It changes when the leader is far round the lap and nobody is near the sound. The road goes on over the sound as a gap
 * (GROUND_NOTHING); a car that finds planks there (Car.planks) is carried, and that is what the flaps and the deck are. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define FLAP M(34)
#define DECK M(72)
#define DECK_WIDE CM(690)
#define STYLE_WATER 16               /* as in the track's script */
#define STYLE_UNDER 17               /* the water on which the ship lies: nobody sees it before it has left */
#define LYING 0
#define OUT 1
#define GONE 2

static int stage;
static int pier, shore;              /* where on the lap the sound begins and ends, 16.16 m; -1: not this track */
static int away;                     /* how far to the side it is, 16.16 m, */
static int since;                    /* and for how many beats it has been in this stage */
static short flaps[2];               /* chunks */
static short pad;                    /* the arrows on its deck, in g_lying, NONE */

/* Whether a named group of faces is there; chunk_show the other way round. */
static void hide(int chunk, int hidden){
  if (chunk < 0) return;
  if (hidden) g_hidden[chunk >> 3] |= (unsigned char)(1 << (chunk & 7));
  else g_hidden[chunk >> 3] &= (unsigned char)~(1 << (chunk & 7));
}

/* Where on the lap a mark of the script stands, 16.16 m, or -1. */
static int mark(char* name){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  return lap_of(&s, &branch);
}

/* The ferry lies between its piers. The arrows on its deck are found again, for they have to go along with it. */
void ferry_open(void){
  pier = mark("sound_begins");
  shore = mark("sound_ends");
  stage = LYING;
  away = since = 0;
  for (int i = 0; i < 2; ++i){
    int t = region_thing(i ? "flap_b" : "flap_a");
    flaps[i] = (short)(t < 0 ? NONE : g_region.things[t].chunk);
  }
  pad = NONE;
  for (int i = 0; i < g_lyings; ++i) if (g_lying[i].kind == LIES_PAD && g_lying[i].at > pier && g_lying[i].at < shore) pad = (short)i;
  figure_file(FIG_CAR_FERRY);
  figure_file(FIG_SAIL);
  /* A long evening in June, ten o'clock: low gold from the west, a sky without a cloud, a dark blue sea. */
  g_hour.sky.r = 134;
  g_hour.sky.g = 150;
  g_hour.sky.b = 196;
  g_hour.dusk.r = 236;
  g_hour.dusk.g = 196;
  g_hour.dusk.b = 138;
  g_hour.dawn.r = 60;
  g_hour.dawn.g = 56;
  g_hour.dawn.b = 62;
  g_hour.sky_top = 0x2A64C4;
  g_hour.sky_middle = 0x7FB4E6;
  g_hour.sky_low = 0xFFE3B4;
  g_hour.haze = 0xE8D8C4;
  g_hour.haze_near = 140;
  g_hour.haze_far = 1100;
  g_hour.sun_yaw = DEGREES(150);
  g_hour.sun_up = DEGREES(24);
  g_hour.clouds = 5;
}

/* Nobody is on his way over the sound, or will be within some seconds. */
static int empty(void){
  for (int i = 0; i < g_prix.many; ++i){
    int gap = lap_wrap(shore - g_racers[i].at);
    if (gap < M(420) && !g_racers[i].done) return 0;
  }
  return 1;
}

/* Changes the ferry's stage while nobody is near, moves it, and tells every car over the sound whether there are planks under
 * it. */
void ferry_beat(void){
  if (pier < 0 || shore < 0) return;
  ++since;
  struct Racer* first = g_order[0];
  int round_ = first->laps;
  if (g_prix.phase == GP_RACE && stage < GONE && round_ >= stage && lap_wrap(first->at - shore) > M(700) && first->at > shore && empty()){
    ++stage;
    since = 0;
    int far = fx_abs(lap_wrap(g_racers[0].at - pier + g_lap.length / 2) - g_lap.length / 2) >> 16;
    audio_effect(SFX_SHIP_HELLO, fx_max(230 - far / 6, 60));
  }
  /* Out in the sound it drifts to and fro; afterwards it sails, slowly at first. */
  if (stage == OUT) away = fx_muldiv(CM(260), fx_sin(since * 90 & ANGLE_MASK), 16384);
  if (stage == GONE) away = fx_min(away + fx_min(SPEED(1) / 12 * (since / 8), SPEED(7)), M(190));
  hide(flaps[0], stage != LYING);
  hide(flaps[1], stage != LYING);
  if (pad >= 0){
    if (stage == GONE) g_lying[pad].gone = 2;
    g_lying[pad].side = stage == OUT ? away : 0;
    lap_spot(&g_lying[pad].spot, g_lying[pad].at, g_lying[pad].side);
    road_lie(&g_lying[pad].lie, &g_lying[pad].spot);
  }
  int bow = shore - FLAP;
  int stern = pier + FLAP;
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    struct Car* c = r->car;
    int on = 0;
    if (!r->branch && r->at > pier - M(3) && r->at < shore + M(3)){
      if (stage == LYING) on = 1;
      else if (stage == OUT) on = r->at > stern - M(1) && r->at < bow && fx_abs(r->side - away) < DECK_WIDE;
      /* The far flap stands up like a ramp. */
      if (stage == OUT && c->planks && !on && r->at >= bow && c->at.over < CM(40) && !c->fall){
        c->climb = SPEED(7);
        if (r == g_racers) audio_effect(SFX_JUMP, 220);
      }
    }
    c->planks = on;
  }
}

/* On the car deck one sees nothing of the world but what lies before the bow, as wide as the gate there: the rest need not
 * be painted under the ship. */
static void aboard(struct Frame* f){
  struct Lie* l = &me.car.lie;
  int to_bow = TO_UNITS(shore - FLAP - g_racers[0].at);
  int n = fx_min(g_region.head->nchunk, 1024);
  if (stage == LYING) for (int i = 0; i < n; ++i) if (g_region.chunks[i].style == STYLE_UNDER) f->scene.hidden[i >> 3] |= (unsigned char)(1 << (i & 7));
  if (g_racers[0].branch || g_racers[0].at < pier + FLAP + M(5) || to_bow < 0 || me.back || me.scene || stage == GONE) return;
  for (int i = 0; i < n; ++i){
    struct Chunk* k = &g_region.chunks[i];
    int dx = k->x - TO_UNITS(l->x), dy = k->y - TO_UNITS(l->y);
    int ahead = BYDIR(dx, l->ahead[0]) + BYDIR(dy, l->ahead[1]);
    int aside = fx_abs(BYDIR(dx, l->right[0]) + BYDIR(dy, l->right[1]));
    int water = k->style == STYLE_WATER && to_bow > (stage == LYING ? 20 : 45) << 8;
    if (!water && ahead + k->reach > to_bow && aside - k->reach < (12 << 8) + ahead * 10 / fx_max(to_bow >> 8, 14)) continue;
    f->scene.hidden[i >> 3] |= (unsigned char)(1 << (i & 7));
  }
}

/* Ten boats round two marks north of the planks. */
#define BOATS 10
static void regatta(struct Frame* f){
  static short colours[5] = {0x34E, 0x2BF, 0xC73, 0x5B4, 0xB5D};
  struct Spot s;
  lap_spot(&s, shore, 0);
  for (int i = 0; i < BOATS; ++i){
    int angle = g_beats * 13 + i * 5200 + (i * 7919 & 2047) & ANGLE_MASK;
    int wide = 60 + (i * 5 % 9);
    int x = M(250) + BYDIR(M(250), fx_cos(angle)), y = M(620) + BYDIR(M(wide), fx_sin(angle));
    int far = fx_near_hypot(x - me.car.lie.x, y - me.car.lie.y);
    if (far > M(700) || !in_sight(f, x, y, far)) continue;
    struct FigureDraw* d = road_draw(f, FIG_SAIL, 0, &s, 0);
    if (!d) return;
    int course = angle + ANGLE_QUARTER;
    d->x = x;
    d->y = y;
    d->z = BYDIR(CM(14), fx_sin(g_beats * 300 + i * 9000 & ANGLE_MASK));
    d->ahead[0] = (short)fx_cos(course);
    d->ahead[1] = (short)fx_sin(course);
    d->right[0] = (short)fx_sin(course);
    d->right[1] = (short)-fx_cos(course);
    d->ahead[2] = d->right[2] = d->up[0] = d->up[1] = 0;
    d->up[2] = 16384;
    d->paint = colours[i % 5];
    d->light.r = d->light.g = d->light.b = 256;
  }
}

/* The regatta, what one sees from the car deck, and the ship itself. */
void ferry_draw(struct Frame* f){
  struct Spot s;
  if (pier < 0 || shore < 0) return;
  regatta(f);
  aboard(f);
  int at = pier + FLAP + DECK / 2;
  lap_spot(&s, at, away);
  /* It turns its bow to the open sea. */
  if (stage == GONE) s.yaw = (s.yaw + fx_min(since * 14, DEGREES(70))) & ANGLE_MASK;
  s.over = stage == LYING ? 0 : BYDIR(CM(9), fx_sin(g_beats * 260 & ANGLE_MASK));
  struct Lie lie;
  road_lie(&lie, &s);
  int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
  if (!in_sight(f, lie.x, lie.y, fx_max(far - M(50), 0))) return;
  struct FigureDraw* d = road_draw(f, FIG_CAR_FERRY, 0, &s, 0xFFFFFFFF);
  if (d) d->shine = 60;
}
