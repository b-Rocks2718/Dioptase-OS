/* Kit in the tunnel (kit.h). The lamps of the tunnel are out, the moped's are, too: it is pushed towards the
 * sea, a step at a time. In the light of a car that stays close it can be ridden; when the light goes ahead
 * or falls behind, it is pushed again. At the mouth the lamps come back. Nothing is won here that could be
 * counted; it is remembered. */
#include "kit.h"
#include "night.h"
#include "radio.h"
#include "thing.h"
#include "traffic.h"
#include "figures.h"
#include "figure_format.h"

#define NOBODY 0
#define PUSHES 1
#define RIDES 2
#define OUT 3                        /* at the mouth: stands and waves */
#define STANDS M(900)                /* metres of the last piece of the Corniche; its mouth to the sea: */
#define MOUTH M(398)
#define INSIDE M(384)
static struct Car moped;
static int state;
static int beats;                    /* in this state */
static int lit;                      /* beats in our light, */
static int dark;                     /* and since then without it */
static int tunnel;                   /* the edge */
static int gap;                      /* 16.16 m that it is ahead of us, ROAD_FAR */
static int alone;                    /* the others have been asked to stay away */

static void turn_to(int next){
  state = next;
  beats = 0;
}

void kit_open(void){
  int late = night_hour() == HOUR_LATE || night_hour() == HOUR_GREY;
  tunnel = region_edge("Corniche.8");
  state = NOBODY;
  me.gloom = 0;
  thing_tell("tunnel_lamps", !late || met(MET_KIT));
  if (!late || met(MET_KIT) || tunnel < 0 || st.region != REGION_COAST) return;
  car_place(&moped, tunnel, STANDS, -CM(370), 1);
  lit = dark = alone = 0;
  turn_to(PUSHES);
}

/* As fast as it can be ridden or walked, along its side of the road. */
static void ride(int speed, int across){
  struct Drive d;
  moped.v = fx_toward(moped.v, speed, speed > moped.v ? PULL(3) : PULL(7));
  drive_follow(&moped, &d, across, moped.v);
  int v = moped.v;
  d.gas = d.brake = 0;
  car_tick(&moped, &d);
  moped.v = v;
  moped.did = 0;
}

void kit_beat(void){
  if (state == NOBODY) return;
  struct Car* c = &me.car;
  int side;
  gap = road_gap(&c->at, &moped.at, &side);
  /* Nobody else comes by while we are near; and far from us nothing goes on in there. */
  int here = gap != ROAD_FAR && fx_abs(gap) < M(420) && state != OUT;
  if (here != alone){
    alone = here;
    traffic_quiet(here ? 0 : OTHERS);
  }
  if (!here && state != OUT){
    if (state == RIDES) turn_to(PUSHES);
    lit = 0;
    me.gloom = fx_toward(me.gloom, 0, 1);
    return;
  }
  beats += 1;
  /* Dark as it is in there, our own car is, too. */
  int inside = c->at.edge == tunnel && c->at.along > INSIDE;
  me.gloom = fx_toward(me.gloom, inside && state != OUT ? 16 : 0, 1);
  if (inside && state != OUT) radio_still(90);
  if (state == OUT){
    ride(0, -CM(430));
    if (beats == 40) radio_tell("coast_kit_out");
    if (beats % 4 == 0) audio_hum(HUM_MOPED, fx_max(60 - beats / 4, 0));
    return;
  }
  int near = gap != ROAD_FAR && gap < M(38) && gap > -M(15) && !me.dark;
  if (near){
    lit += 1;
    dark = 0;
  } else {
    dark += 1;
    if (dark > 100) lit = 0;
  }
  if (gap != ROAD_FAR && gap < M(130) && gap > 0) radio_tell("coast_kit");
  if (state == PUSHES){
    ride(CM(120) / 60, -CM(390));
    if (lit > 50 && c->v < SPEED(26)){
      turn_to(RIDES);
      audio_effect(SFX_MOPED_HORN, 150);
    }
  } else {
    ride(near ? SPEED(14) : SPEED(4), -CM(340));
    if (dark > 150) turn_to(PUSHES);
  }
  if (beats % 4 == 0) audio_hum(HUM_MOPED, state == RIDES && gap != ROAD_FAR ? fx_clamp(40 + moped.v * 600 / 65536 - fx_abs(gap) / M(1), 0, 220) : 0);
  /* Nobody is pushed over here. */
  if (gap != ROAD_FAR && gap > 0 && gap < CM(330) && fx_abs(side) < CM(130) && c->v > moped.v){
    c->v = moped.v;
    if (g_beats % 50 == 0) audio_effect(SFX_MOPED_HORN, 200);
  }
  if (moped.at.along > MOUTH) return;
  meet(MET_KIT);
  thing_tell("tunnel_lamps", 1);
  audio_effect(SFX_TUBES, 220);
  turn_to(OUT);
}

void kit_draw(struct Frame* f){
  if (state == NOBODY || gap == ROAD_FAR || fx_abs(gap) > M(260)) return;
  int pose = figure_pose(FIG_MOPED, MOPED_STAND);
  unsigned lamps = MOPED_LAMP_HEAD | MOPED_LAMP_TAIL;
  struct Spot at = moped.at;
  if (state == PUSHES){
    pose = gap > 0 && gap < M(70) && lit < 60 ? figure_wave(FIG_MOPED, MOPED_WAVE, g_beats >> 3) : figure_wave(FIG_MOPED, MOPED_PUSH, g_beats >> 4);
    lamps = (g_beats * 7919 >> 9 & 31) < 4 ? MOPED_LAMP_TAIL : 0;
  } else if (state == RIDES){
    pose = beats % 260 > 215 ? figure_pose(FIG_MOPED, MOPED_LOOK) : figure_wave(FIG_MOPED, MOPED_RIDE, g_beats >> 3);
    lamps = MOPED_LAMP_TAIL;
  } else pose = figure_wave(FIG_MOPED, MOPED_WAVE, g_beats >> 3);
  struct FigureDraw* d = road_draw(f, FIG_MOPED, pose, &at, lamps);
  if (!d) return;
  /* Seen by our lamps, or hardly. */
  int k = state == OUT ? 150 : gap > 0 && gap < M(60) ? 250 - gap / 65536 * 3 : 34;
  d->light.r = (short)fx_max((int)d->light.r, k);
  d->light.g = (short)fx_max((int)d->light.g, k * 15 / 16);
  d->light.b = (short)fx_max((int)d->light.b, k * 13 / 16);
}
