/* Signal Street (tools/regions/gp_signal.py): one light rules the town. On green the rails belong to whoever races, on red
 * to the trams. All signals show the same, the giants at the ends of the streets as well as the small ones over the
 * road, in three lamp styles.
 *
 *   green   13 s   the underpass is open, its arrows push
 *   amber    2 s   it blinks, bells: the trams are about to start
 *   red     11 s   three trams go over the crossing in Signal Street, two come through the underpass, whose arrows are out
 *
 * On the avenue two trams set out with every red and take their time: one climbs towards us, one goes down with us. Each
 * comes out of a side street, swings onto its track and leaves by another one. No tram is as long as the road is
 * wide at the crossing, so there is always a way round its nose or its tail. In our last lap everything runs at once: over
 * the crossing from both sides together, and on the avenue on every light. */
#include "gp.h"
#include "gp_moves.h"
#include "thing.h"
#include "figures.h"

#define GREEN_LONG (13 * 60)
#define AMBER_LONG (2 * 60)
#define RED_LONG (11 * 60)
#define ROUND (GREEN_LONG + AMBER_LONG + RED_LONG)
#define STYLE_RED 10                 /* as in the track's script */
#define STYLE_AMBER 11
#define STYLE_GREEN 12
#define STYLE_STOP 13                /* the crosses over the underpass: amber and red */

#define COACH_LONG CM(1290)
#define TRAM_HALF CM(140)
#define TRAM_HIGH CM(390)
#define TRAM_FROM M(74)              /* from the middle of the crossing to where one comes out of the dark */

/* One tram of so many coaches; what its numbers mean depends on where it goes. */
struct Tram {
  int runs;                          /* it is on its way */
  int gone;                          /* 16.16 m since it has set out */
  int speed;                         /* a beat */
  int coaches;
  int way;                           /* 1 or -1 */
};
#define CROSSERS 6                   /* the second three only in the last lap, from the other side */
static struct Tram crosser[CROSSERS];
static struct Tram climber[4];       /* 0 climbs towards us, 1 goes down with us; 2 and 3 as well, in the last lap */
static struct Tram diver[2];
static int crossing;                 /* where on the lap, 16.16 m */
static int top, foot;                /* the avenue's ends on the lap */
static int tunnel;                   /* the underpass's edge, NONE */
static int phase;                    /* beats into the round */
static short pads[8];                /* the arrows of the underpass, numbers in g_lying */
static int npads;

/* Where on the lap a mark of the script stands, or -1. */
static int mark(char* name){
  int t = region_thing(name);
  struct Spot s;
  int branch;
  if (t < 0) return -1;
  thing_spot(t, &s);
  return lap_of(&s, &branch);
}

/* Finds the crossing, the avenue and the underpass with its arrows; no tram is on its way. */
void signal_open(void){
  crossing = mark("tram_cross");
  top = mark("tram_top");
  foot = mark("tram_foot");
  tunnel = region_edge("Under");
  phase = 0;
  for (int i = 0; i < CROSSERS; ++i) crosser[i].runs = 0;
  for (int i = 0; i < 4; ++i) climber[i].runs = 0;
  diver[0].runs = diver[1].runs = 0;
  npads = 0;
  for (int i = 0; i < g_lyings && npads < 8; ++i) if (g_lying[i].kind == LIES_PAD && g_lying[i].branch == 1) pads[npads++] = (short)i;
  figure_file(FIG_TRAM);
  figure_file(FIG_TRAM_CAR);
  /* A night after rain over a town that glows: violet, never black. */
  g_hour.sky.r = 62;
  g_hour.sky.g = 52;
  g_hour.sky.b = 104;
  g_hour.sky_top = 0x0A0A2C;
  g_hour.sky_middle = 0x2A1C58;
  g_hour.sky_low = 0xA2407E;
  g_hour.haze = 0x55306A;
  g_hour.haze_near = 90;
  g_hour.haze_far = 900;
  g_hour.windows = 15;
  g_hour.wet = 12;
}

/* The lamps of all signals in this picture. Not by g_style: things_beat brings those slowly to where a thing wants them. */
static void lamps(unsigned char* style){
  int green = phase < GREEN_LONG;
  int red = phase >= GREEN_LONG + AMBER_LONG;
  int blink = !(phase >> 3 & 1);
  style[STYLE_GREEN] = (unsigned char)(green && (phase < GREEN_LONG - 90 || !blink) ? 16 : 0);
  style[STYLE_AMBER] = (unsigned char)(!green && !red && blink ? 16 : 0);
  style[STYLE_RED] = (unsigned char)(red ? 16 : 0);
  style[STYLE_STOP] = (unsigned char)(red || (!green && blink) ? 16 : 0);
}

/* Send one off, if it is not still on its way. */
static void send(struct Tram* t, int way, int speed, int coaches){
  if (t->runs) return;
  t->runs = 1;
  t->gone = 0;
  t->way = way;
  t->speed = speed;
  t->coaches = coaches;
}

/* The place of a coach that is `gone` along the avenue: out of a side street on the outer side, onto its track, and out
 * again at the other end. The climber's side is the left one as we race. */
static void rail_spot(struct Tram* t, int left, int gone, int* at, int* side){
  int long_ = lap_wrap(foot - top);
  int swing = M(34);
  int off = gone < swing ? swing - gone : gone > long_ - swing ? gone - (long_ - swing) : 0;
  int k = fx_mul(fx_div(off, swing), fx_div(off, swing));
  *at = lap_wrap(t->way > 0 ? top + gone : foot - gone);
  *side = (CM(260) + fx_mul(M(20), k)) * (left ? -1 : 1);
}

/* The nearer the louder, silent from 220 metres on. */
static void bell(int at){
  int far = fx_abs(lap_wrap(at - g_racers[0].at + g_lap.length / 2) - g_lap.length / 2) >> 16;
  if (far < 220) audio_effect(SFX_STATION_BELL, 230 - far * 170 / 220);
}

/* Moves every tram and says where each of its coaches is. Those on the avenue only count on the road itself, not in the side
 * streets. */
static void trams_beat(void){
  for (int i = 0; i < CROSSERS; ++i){
    struct Tram* t = &crosser[i];
    if (!t->runs) continue;
    t->gone += t->speed;
    if (t->gone > TRAM_FROM * 2){ t->runs = 0; continue; }
    int side = t->way * (t->gone - TRAM_FROM);
    if (fx_abs(side) < M(44)) gp_large(0, crossing + t->way * CM(-240), side, TRAM_HALF, COACH_LONG / 2, TRAM_HIGH, 0, t->way * t->speed);
  }
  int length = lap_wrap(foot - top);
  for (int i = 0; i < 4; ++i){
    struct Tram* t = &climber[i];
    if (t->runs){
      t->gone += t->speed;
      if (t->gone > length + COACH_LONG) t->runs = 0;
      for (int k = 0; k < t->coaches && t->runs; ++k){
        int at, side;
        int gone = t->gone - COACH_LONG * k;
        if (gone < 0 || gone > length) continue;
        rail_spot(t, !(i & 1), gone, &at, &side);
        if (fx_abs(side) < M(12)) gp_large(0, at, side, COACH_LONG / 2, TRAM_HALF, TRAM_HIGH, t->way * t->speed, 0);
      }
    }
  }
  for (int i = 0; i < 2; ++i){
    struct Tram* t = &diver[i];
    if (t->runs && tunnel >= 0){
      t->gone += t->speed;
      if (t->gone > edge_length(tunnel) - M(70)) t->runs = 0;
      for (int k = 0; k < t->coaches && t->runs; ++k){
        struct Spot s;
        int branch;
        s.edge = tunnel;
        s.along = edge_length(tunnel) - M(34) - t->gone + COACH_LONG * k;
        s.across = i ? CM(290) : -CM(290);
        s.over = s.yaw = 0;
        if (s.along > edge_length(tunnel) - M(30)) continue;
        int at = lap_of(&s, &branch);
        gp_large(branch, at, s.across, COACH_LONG / 2, TRAM_HALF, TRAM_HIGH, -t->speed, 0);
      }
    }
  }
}

/* The round of the light, from which everything here follows. The drivers rarely take the underpass unless the green lasts long
 * enough to get through. */
void signal_beat(void){
  if (crossing < 0 || top < 0 || foot < 0) return;
  phase = g_prix.phase < GP_RACE ? 0 : g_prix.time % ROUND;
  int green = phase < GREEN_LONG;
  int red = phase >= GREEN_LONG + AMBER_LONG;
  if (g_prix.phase < GP_RACE) return;
  int since = phase - GREEN_LONG - AMBER_LONG;
  if (!green && !red && phase % 20 == 0) bell(crossing);
  if (since == 0){
    if (!g_prix.alone || g_prix.time > ROUND) audio_effect(SFX_SWITCH, 120);
    send(&climber[0], -1, SPEED(15), 2);
    send(&climber[1], 1, SPEED(19), 2);
  }
  int last = g_racers[0].laps + 1 >= g_prix.laps && g_prix.laps > 1;
  if (since >= 0 && since % 190 == 0 && since / 190 < 3){
    int k = since / 190;
    send(&crosser[k], k & 1 ? -1 : 1, SPEED(20), 1);
    if (last) send(&crosser[k + 3], k & 1 ? 1 : -1, SPEED(17), 1);
  }
  if (last && phase == 0){
    send(&climber[2], -1, SPEED(15), 2);
    send(&climber[3], 1, SPEED(19), 2);
  }
  if (since == 0 || since == 170) send(&diver[since > 0], 1, SPEED(24), 2);
  trams_beat();
  /* The arrows down there are out as long as the trams have the way. */
  if (!green) for (int i = 0; i < npads; ++i) g_lying[pads[i]].gone = 2;
  g_lap.cut[0].often = green && phase < GREEN_LONG - 100 ? 72 : 12;
}

/* A tram or its trailer, with its lamps. */
static void coach(struct Frame* f, struct Spot* s, int head, int tail){
  struct Lie lie;
  int a[3], r[3], p[3];
  road_lie(&lie, s);
  int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y);
  if (far > M(420) || !in_sight(f, lie.x, lie.y, far)) return;
  struct FigureDraw* d = road_draw(f, head ? FIG_TRAM : FIG_TRAM_CAR, 0, s, 0xFFFFFFFF);
  if (!d) return;
  d->shine = 150;
  if (moves_round_eye(f, d, COACH_LONG / 2, TRAM_HALF, TRAM_HIGH)) return;
  d->light.r = fx_max(d->light.r, 210);
  d->light.g = fx_max(d->light.g, 190);
  d->light.b = fx_max(d->light.b, 170);
  lie_axes(&lie, s->yaw, a, r);
  if (head){
    for (int k = 0; k < 3; ++k) p[k] = (&lie.x)[k] + BYDIR(CM(640), a[k]) + BYDIR(CM(285), lie.up[k]);
    glow_add(f, p[0], p[1], p[2], 520, 0xBEF, GLOW_ROUND, 1);
    glow_add(f, p[0], p[1], p[2], 120, 0xFFF, GLOW_SMOKE, 0);
  }
  if (tail) for (int k = 0; k < 3; ++k) p[k] = (&lie.x)[k] - BYDIR(CM(630), a[k]) + BYDIR(CM(120), lie.up[k]);
  if (tail) glow_add(f, p[0], p[1], p[2], 200, 0x22F, GLOW_ROUND, 1);
}

/* The lamps, then all trams, coach by coach, each turned the way its rails go there. */
void signal_draw(struct Frame* f){
  struct Spot s;
  if (crossing < 0 || top < 0 || foot < 0) return;
  lamps(f->scene.style);
  for (int i = 0; i < CROSSERS; ++i){
    struct Tram* t = &crosser[i];
    if (!t->runs) continue;
    lap_spot(&s, crossing + t->way * CM(-240), t->way * (t->gone - TRAM_FROM));
    s.yaw = (s.yaw + (t->way > 0 ? ANGLE_QUARTER : -ANGLE_QUARTER)) & ANGLE_MASK;
    coach(f, &s, 1, 1);
  }
  int length = lap_wrap(foot - top);
  for (int i = 0; i < 4; ++i){
    struct Tram* t = &climber[i];
    for (int k = 0; k < t->coaches && t->runs; ++k){
      int at, side, to, there;
      int gone = t->gone - COACH_LONG * k;
      if (gone < 0 || gone > length) continue;
      rail_spot(t, !(i & 1), gone, &at, &side);
      rail_spot(t, !(i & 1), gone + M(1), &to, &there);
      lap_spot(&s, at, side);
      s.yaw = (s.yaw + (t->way > 0 ? 0 : ANGLE_HALF) + fx_turn(0, fx_atan2((there - side) * t->way, M(1)))) & ANGLE_MASK;
      coach(f, &s, !k, k == t->coaches - 1);
    }
  }
  for (int i = 0; i < 2; ++i){
    struct Tram* t = &diver[i];
    for (int k = 0; k < t->coaches && t->runs; ++k){
      s.edge = tunnel;
      s.along = edge_length(tunnel) - M(34) - t->gone + COACH_LONG * k;
      s.across = i ? CM(290) : -CM(290);
      s.over = 0;
      s.yaw = ANGLE_HALF;
      if (s.along > edge_length(tunnel) - M(30)) continue;
      coach(f, &s, !k, k == t->coaches - 1);
    }
  }
}
