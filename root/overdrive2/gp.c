/* A race of the Grand Prix (gp.h).
 *
 * Every car is driven by the same arithmetic as ours (car_tick): the others have hands, too (gp_driver.c), and whatever
 * they gain they gain by drifting, by somebody's slipstream, by what lies on the road. What a race adds to a car is here:
 * pushes, blows, falls, tricks, and how twelve of them touch.
 *
 * Who is before whom follows from one number, how far each has come since the line at the start (Racer.gone). It grows by
 * what lap_of says a place is worth, a beat at a time, so it goes down for whoever drives the wrong way, and nobody gets a
 * lap for crossing the line back and forth. */
#include "../crt/string.h"
#include "gp.h"
#include "gp_moves.h"
#include "rival.h"
#include "traffic.h"
#include "thing.h"
#include "film.h"
#include "things.h"
#include "hud.h"

struct Prix g_prix;
struct Racer g_racers[RACERS];
struct Racer* g_order[RACERS];
static struct Car cars[RACERS];      /* of the others; the first is not used */
static int revs;                     /* beats for which we have been on the gas before the start */
static int stalls;                   /* beats left in which the engine coughs, after too much of that */
static int backwards;                /* beats of driving the wrong way */
static char* tour;                   /* the tracks of the last lamp */
static int tapped;                   /* beats for which a tap on the key for the cassette still holds */
static int hopped;                   /* the key for the drift was down a beat ago */

#define DROP_LONG 46                 /* beats of a fall until somebody hangs on the hook, */
#define HOOK_LONG 44                 /* and until he is let go */
#define HOOK_HIGH M(4)
#define SAFE_AFTER 190
#define TAP_HOLDS 70                 /* beats for which a tap on the key for the cassette is remembered */
#define TRICK_WISH 20                /* beats for which a wish for a trick holds */
#define TRICK_LEAST 13               /* beats in the air that make one */
#define DRAUGHT_FULL 90

int gp_runs(void){ return g_prix.phase != GP_OFF; }

int gp_quick(int speed){
  static short shares[CLASSES] = {218, 256, 302};
  return speed / 256 * shares[g_prix.class];
}

int gp_ahead(struct Racer* a, struct Racer* b){ return fx_clamp(b->gone - a->gone, -400 * 256, 400 * 256) * 256; }

int gp_tailed(void){
  struct Racer* us = g_racers;
  int close = 0;
  for (int i = us->place; i < g_prix.many && i < us->place + 3; ++i){
    struct Racer* r = g_order[i];
    int gap = gp_ahead(r, us);
    if (gap > M(15) || r->branch != us->branch || fx_abs(r->side - us->side) > CM(230)) continue;
    close = fx_max(close, 256 - fx_max(gap - M(5), 0) / M(1) * 25);
  }
  return close;
}

void gp_sound(struct Racer* r, int effect, int loud){
  int far = r == g_racers ? 0 : fx_abs(gp_ahead(g_racers, r)) >> 16;
  loud = loud * (90 - far) / 90;
  if (loud > 8) audio_effect(effect, loud);
}

/* A large word over the picture; it takes the place of the one that is there. */
static void announce(int what, int beats){
  g_prix.call = what;
  g_prix.calls = beats;
}

/* ---- What happens to a car ---- */

void gp_push(struct Racer* r, int speed, int beats){
  struct Car* c = r->car;
  r->push = r->push_beats ? fx_max(r->push, speed) : speed;
  r->push_beats = fx_max(r->push_beats, beats);
  c->kick = fx_max(c->kick, speed);
  c->v = fx_max(c->v, fx_min(c->v + speed * 2 / 3, c->top + speed));
}

/* ---- Mercy ---- */

static int blows;                    /* of rivals that have hit us in this race, or on this leg of a tour */
static int blow_at;                  /* when the last one did, or set out to; 0 never */
static int blow_by[2];               /* and the last two who did, numbers among g_racers */
#define PAUSE 720                    /* beats after a blow */

int gp_may(struct Racer* by){
  static short most[CLASSES] = {3, 4, 6};
  if (blow_at && g_prix.time - blow_at < PAUSE) return 0;
  /* Nobody throws us off just before a gap that one has to be fast for. */
  for (int k = 0; k < 180; k += STEP_M) if (lap_step(g_racers[0].at + M(k))->ground == GROUND_NOTHING) return 0;
  if (!by) return 1;
  if (blows >= (g_prix.tour ? (most[g_prix.class] + 2) / 4 : most[g_prix.class])) return 0;
  return by->no != blow_by[0] && by->no != blow_by[1];
}

void gp_took(struct Racer* by, int blow){
  blow_at = fx_max(g_prix.time, 1);
  if (!by) return;
  if (blow) blows += 1;
  if (blow_by[0] == by->no) return;
  blow_by[1] = blow_by[0];
  blow_by[0] = by->no;
}

struct Blame g_blame[2];
char* g_mover;

void gp_blame(struct Racer* hurt, struct Racer* by, int what){
  int ours = hurt != g_racers;
  if (ours && by != g_racers) return;
  struct Blame* b = &g_blame[ours];
  /* Several at the same moment are one deed. */
  b->many = ours && b->beats > BLAME_LONG - 8 && b->what == what ? b->many + 1 : 1;
  b->beats = BLAME_LONG;
  b->what = what;
  b->who = ours ? hurt->who : by ? by->who : NONE;
  b->name = g_mover ? g_mover : g_tracks[g_lap.track].mover;
  if (ours && b->many == 1) audio_effect(SFX_GP_POINT_TICK, 220);
}

int gp_blow(struct Racer* r, int beats, int bulbs){
  struct Car* c = r->car;
  if (r->safe || r->light || r->bus || r->fetched || c->fall || r->done) return 0;
  /* A heavy car under our hands is itself again sooner than a light one. */
  if (r == g_racers) beats = beats * (16 - g_drivers[r->who].tough) / 16;
  r->hit = r->hit_whole = beats;
  r->safe = beats + SAFE_AFTER;
  r->push_beats = r->drags = r->towed = r->trick = r->draught = 0;
  c->slide = c->charge = c->kick = c->shunt = c->rushing = 0;
  c->v = c->v * 3 / 4;
  bulbs_scatter(r, bulbs);
  gp_sound(r, SFX_GP_SPIN, 240);
  if (r != g_racers && fx_abs(gp_ahead(g_racers, r)) < M(40)) audio_shout(r->who, 1);
  if (r == g_racers) me.shake = 12;
  int* p = &c->lie.x;
  for (int i = 0; i < 14; ++i){
    unsigned k = fx_rand(&g_seed);
    spark_new(p[0], p[1], p[2] + CM(50), (int)(k & 0x3FFF) - 0x2000, (int)(k >> 9 & 0x3FFF) - 0x2000, (int)(k >> 20 & 0xFFF), 20 + i, 6, i & 1 ? 0xCEF : 0x59F, SPARK_LIGHT);
  }
  return 1;
}

struct Danger g_dangers[DANGERS_MAX];
int g_danger;

void gp_beware(int at, int side, int half, int wide){
  if (g_danger == DANGERS_MAX) return;
  struct Danger* d = &g_dangers[g_danger++];
  d->branch = d->runs = d->goes = 0;
  d->at = lap_wrap(at);
  d->side = side;
  d->half = half;
  d->wide = wide;
}

/* `way` 2: away from its middle. */
static int sweep(int branch, int at, int side, int half, int wide, int low, int high, int way){
  int hit = 0;
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    int by = lap_wrap(r->at - at + g_lap.length / 2) - g_lap.length / 2;
    if (fx_abs(by) > half + CM(g_drivers[r->who].half) || fx_abs(r->side - side) > wide + CAR_HALF || r->branch != branch) continue;
    if (r->car->at.over > high || r->car->at.over + CM(130) < low || !gp_blow(r, 60, 3)) continue;
    gp_blame(r, NULL, ITEM_NONE);
    if (r == g_racers) gp_took(NULL, 0);
    int to = way == 2 ? r->side < side ? -1 : 1 : way;
    if (to) r->car->push = (lap_back(&r->car->at) ? -to : to) * CM(40);
    ++hit;
  }
  return hit;
}

int gp_sweep(int at, int side, int half, int wide, int low, int high, int way){ return sweep(0, at, side, half, wide, low, high, way); }

int gp_large(int branch, int at, int side, int half, int wide, int high, int runs, int goes){
  int n = g_danger;
  gp_beware(at, side, half, wide);
  if (g_danger > n){
    g_dangers[n].branch = branch;
    g_dangers[n].runs = runs;
    g_dangers[n].goes = goes;
  }
  return sweep(branch, at, side, half, wide, 0, high, 2);
}

/* From the hook back to the road: on the lap, at the next place where the road is whole for a while. */
static void fetch(struct Racer* r){
  int at = fx_max(r->at, 0);
  int whole = 0, from = at;
  for (int k = 0; k < 60 && whole < 14; ++k){
    if (lap_step(at)->ground == GROUND_NOTHING){
      whole = 0;
      from = at + M(STEP_M);
    } else ++whole;
    at += M(STEP_M);
  }
  struct Spot s;
  lap_spot(&s, lap_wrap(from), CM(lap_step(from)->line));
  struct Car* c = r->car;
  int bar = c->bar;
  car_place(c, s.edge, s.along, s.across, lap_back(&s));
  c->bar = bar;
  c->v = SPEED(24);
  r->fetched = HOOK_LONG;
  r->safe = HOOK_LONG + SAFE_AFTER;
  r->hit = r->trick = r->push_beats = r->towed = 0;
  gp_sound(r, SFX_GP_WINCH, 220);
  if (r == g_racers) game_eye(1);
}

/* On the hook of the breakdown lorry nobody drives: it swings along over the road and lets go. */
static void hangs(struct Racer* r){
  struct Car* c = r->car;
  r->fetched -= 1;
  c->did = 0;
  c->at.along += lap_back(&c->at) ? -c->v : c->v;
  if (road_cross(&c->at) > 0) c->course = c->at.yaw;
  int k = r->fetched * 256 / HOOK_LONG;
  c->at.over = HOOK_HIGH / 256 * (k * k >> 8);
  road_lie(&c->lie, &c->at);
  if (r->fetched) return;
  c->at.over = 0;
  c->v = SPEED(44);
  gp_sound(r, SFX_LAND, 120);
}

/* Somebody else's wake pulls: the longer one stays in it the more, and whoever has had all of it is slung past. */
static void slipstream(struct Racer* r){
  struct Car* c = r->car;
  int in = 0;
  for (int i = r->place - 2; i >= 0 && i >= r->place - 5 && c->v > SPEED(35); --i){
    struct Racer* o = g_order[i];
    int gap = (o->gone - r->gone) * 256;
    if (gap > M(26)) break;
    if (gap > M(4) && o->branch == r->branch && fx_abs(o->side - r->side) < CM(170) && o->car->v > SPEED(30)) in = 1;
  }
  if (in){
    r->draught = fx_min(r->draught + 2, DRAUGHT_FULL);
    c->bar = fx_min(c->bar + 90, FIX_ONE);
  } else {
    if (r->draught == DRAUGHT_FULL){
      gp_push(r, SPEED(11), 40);
      gp_sound(r, SFX_GP_SLINGSHOT, 210);
    }
    r->draught = fx_max(r->draught - 3, 0);
  }
}

/* A leap: whoever presses the key for the drift at the edge does a trick, and lands with a push. */
static void trick(struct Racer* r, struct Drive* d){
  struct Car* c = r->car;
  if (r->wants) r->wants -= 1;
  if (c->did & DID_JUMP) r->trick = r->trick_beats = 0;
  if (c->air && c->air <= TRICK_WISH && r->wants && !r->trick && c->v > SPEED(28) && !r->hit){
    r->trick = d->steer > 90 ? 1 : d->steer < -90 ? -1 : 2;
    r->wants = 0;
    gp_sound(r, SFX_GP_TRICK, 200);
  }
  if (r->trick) r->trick_beats += 1;
  if (c->did & DID_LAND){
    if (r->trick && r->trick_beats >= TRICK_LEAST){
      gp_push(r, SPEED(14), 34);
      gp_sound(r, SFX_GP_TRICK_LAND, 220);
      if (r == g_racers) g_prix.landed = 50;
    }
    r->trick = 0;
  }
  if (c->fall) r->trick = 0;
}

/* One car, one beat: hands, what happens to it, and how far it has come. */
static void drive(struct Racer* r, struct Drive* d){
  struct Car* c = r->car;
  if (r->safe) r->safe -= 1;
  if (r->hop) r->hop -= 1;
  if (r->light && --r->light == 0) gp_sound(r, SFX_GP_GHOST_OFF, 200);
  if (r->bus) r->bus -= 1;
  if (r->dark && --r->dark == 0 && r == g_racers) audio_effect(SFX_GP_BLACKOUT_BACK, 220);
  r->pad += 1;
  if (r->fetched){
    hangs(r);
    return;
  }
  if (r->hit){
    r->hit -= 1;
    d->gas = d->brake = d->drift = d->rush = d->shunt = d->steer = 0;
    c->stun = 2;
    c->v = fx_max(c->v - c->v / 44, fx_min(c->v, SPEED(15)));
    if (r->hit % 5 == 0) spark_new(c->lie.x, c->lie.y, c->lie.z + CM(20), 0, 0, 300, 28, 70, 0x667, SPARK_SMOKE);
  }
  int top = gp_quick(CRUISE);
  top += top / 128 * r->bulbs + SPEED(5) / DRAUGHT_FULL * r->draught;
  if (r != g_racers || r->done || g_prix.shown) top = top / 256 * r->quick;
  /* Whoever has no lamps gropes along; we lose less than the others, as we have a dark picture as well. */
  if (r->dark){ top = r == g_racers ? top * 9 / 10 : top * 3 / 4; d->rush = 0; }
  if (r->bus) top = gp_quick(SPEED(92));
  if (r == g_racers && !r->done && !g_prix.shown) top += top / 256 * g_drivers[r->who].pace;
  c->top = top;
  c->fastest = gp_quick(RUSH);
  c->floats = r->light > 0 || r->bus > 0;
  c->grip = 256 * (r->bus ? 2 : 1) + (g_prix.class == 2 ? 100 : 44);
  c->hold = g_prix.class == 2 ? 340 : 290;
  if (r == g_racers){
    c->grip += 9 * g_drivers[r->who].holds;
    c->hold += 9 * g_drivers[r->who].holds;
  }
  c->grip = c->grip * g_hold[r->no] / 256;
  if (r->bus && c->air > 4) d->drift = 1;      /* it has a wing as well */
  if (r->push_beats){
    r->push_beats -= 1;
    c->kick = fx_max(c->kick, r->push);
  }
  c->did = 0;
  car_tick(c, d);
  /* However deep it falls, a bus is no faster than a bus. */
  if (r->bus) c->v = fx_min(c->v, top + SPEED(4));
  c->did |= blocks_meet(c, 0);
  if (c->did & DID_HIT && !r->bus) c->v = c->v * 7 / 8;
  trick(r, d);
  if (c->fall > DROP_LONG) fetch(r);
}

/* The last lamp: somebody is over the line at the end of a leg. Whoever comes in among the last two has to stay, and as
 * soon as all others are through we need not come in any more. 1: that is the end of it for us; 0: the tour goes on. */
static int passed_on(struct Racer* r){
  struct Racer* us = g_racers;
  int through = g_prix.leg + 1 < g_prix.tour ? g_prix.many - 2 : g_prix.many;
  if (g_prix.phase != GP_RACE || g_prix.next) return 0;
  if (r == us){
    if (g_prix.home <= through && g_prix.leg + 1 < g_prix.tour){
      g_prix.next = 1;
      announce(CALL_LAP, 60);
      audio_effect(SFX_STATION_BELL, 240);
      return 0;
    }
    g_prix.place = g_prix.home;
    return 1;
  }
  if (us->done || g_prix.home < through || g_prix.leg + 1 == g_prix.tour) return 0;
  us->done = g_prix.time;
  g_prix.place = fx_max(us->place, through + 1);
  g_prix.phase = GP_OVER;
  g_prix.beats = 0;
  announce(CALL_OUT, 200);
  audio_effect(SFX_GP_BLACKOUT_ON, 240);
  return 0;
}

/* How far it has come, and what follows from that. */
static void count(struct Racer* r){
  struct Car* c = r->car;
  int branch;
  int at = lap_of(&c->at, &branch);
  if (at < 0) return;
  int by = at - r->at;
  if (by > g_lap.length / 2) by -= g_lap.length;
  else if (by < -g_lap.length / 2) by += g_lap.length;
  r->at = at;
  r->side = lap_side(&c->at);
  r->branch = branch;
  r->gone += (at >> 8) - (at - by >> 8);
  int lap = g_lap.length >> 8;
  if (r->done || r->gone < (r->laps + 1) * lap) return;
  r->laps += 1;
  int took = g_prix.time - r->lap_began;
  r->lap_began = g_prix.time;
  if (!r->lap_best || took < r->lap_best) r->lap_best = took;
  if (r->laps >= g_prix.laps){
    r->done = g_prix.time;
    g_prix.home += 1;
  }
  if (g_prix.tour && r->done && !passed_on(r)) return;
  if (r != g_racers) return;
  if (r->done){
    if (!g_prix.tour) g_prix.place = r->place;
    announce(g_prix.tour && g_prix.place > 1 ? CALL_OUT : CALL_DONE, 200);
    audio_effect(SFX_GP_FINISH, 240);
    g_prix.phase = GP_OVER;
    g_prix.beats = 0;
    r->item = r->spare = r->drags = 0;
  } else {
    announce(r->laps + 1 == g_prix.laps ? CALL_LAST : CALL_LAP, r->laps + 1 == g_prix.laps ? 72 : 120);
    if (r->laps + 1 == g_prix.laps) audio_last_lap(1);
    audio_effect(r->laps + 1 == g_prix.laps ? SFX_GP_LAST_LAP_BELL : SFX_GP_LAP, 235);
  }
}

/* ---- How they touch ---- */

/* Two cars of which b is at most a few metres before a. Flank to flank they push each other aside, the heavier one the
 * lighter; a shunt throws; whoever runs into somebody from behind loses a little and gives it to him. */
static void touch(struct Racer* a, struct Racer* b){
  struct Car* p = a->car;
  struct Car* q = b->car;
  int half = CM(g_drivers[a->who].half + g_drivers[b->who].half) + (a->bus || b->bus ? CM(320) : 0);
  int long_by = half - (b->gone - a->gone) * 256;
  int wide_by = CAR_HALF * 2 + (a->bus || b->bus ? CM(40) : 0) - fx_abs(b->side - a->side);
  if (long_by <= 0 || wide_by <= 0 || fx_abs(p->at.over - q->at.over) > CM(150)) return;
  if (a->fetched || b->fetched || p->fall || q->fall) return;
  if (a->bus != 0 != (b->bus != 0)){
    struct Racer* small = a->bus ? b : a;
    /* A bus that may not hit us any more only shoves us aside. */
    if (small == g_racers && !gp_may(a->bus ? a : b)){
      small->car->push = (small->car->at.across > 0 ? -1 : 1) * CM(30);
      return;
    }
    if (gp_blow(small, 66, 3)){
      if (small == g_racers) gp_took(a->bus ? a : b, 1);
      small->car->push = (small->car->at.across > 0 ? -1 : 1) * CM(30);
      gp_blame(small, a->bus ? a : b, ITEM_BUS);
    }
    return;
  }
  if (a->light || b->light) return;
  int way = b->side >= a->side ? 1 : -1;     /* b is to the right, as the race looks */
  int pa = lap_back(&p->at) ? way : -way;    /* which way each is pushed, across its own road */
  int pb = lap_back(&q->at) ? -way : way;
  int ours = a == g_racers || b == g_racers;
  int heavy = g_drivers[a->who].heavy * 256 / (g_drivers[a->who].heavy + g_drivers[b->who].heavy);
  if ((p->shunt && (p->shunt > 0) == (way > 0)) || (q->shunt && (q->shunt < 0) == (way > 0))){
    int by_a = p->shunt && (p->shunt > 0) == (way > 0);
    struct Car* hit = by_a ? q : p;
    struct Racer* who = by_a ? b : a;
    (by_a ? p : q)->shunt = 0;
    hit->push = (by_a ? pb : pa) * CM(42);
    if (!who->safe){
      hit->stun = 24;
      hit->v = hit->v * 9 / 10;
      hit->slide = hit->charge = 0;
      bulbs_scatter(who, 1);
      who->safe = 50;
      gp_blame(who, by_a ? a : b, ITEM_NONE);
    }
    if (ours){
      audio_effect(SFX_SHUNT_HIT, 230);
      me.shake = fx_max(me.shake, 6);
    }
    return;
  }
  if (wide_by < long_by){
    p->at.across += pa * (wide_by / 256 * (256 - heavy) + CM(1));
    q->at.across += pb * (wide_by / 256 * heavy + CM(1));
    /* A knock, not a glue: both are off again. */
    p->push = pa * (CM(3) + CM(7) * (256 - heavy) / 256);
    q->push = pb * (CM(3) + CM(7) * heavy / 256);
    if (ours && g_beats % 6 == 0) audio_effect(SFX_HIT_LIGHT, 130);
    return;
  }
  int fast = p->v, slow = q->v;
  if (fast <= slow) return;
  q->v = slow + (fast - slow) * heavy / 256 + SPEED(1);
  p->v = fast - (fast - slow) * (256 - heavy) / 256 - SPEED(2);
  if (a == g_racers){
    /* To run into somebody costs us a sixth at the most. He gets a kick, and we slip off to a side of him, or the same
     * knock would come again in every beat until nothing is left. */
    p->v = fx_max(p->v, fast * 5 / 6);
    q->v = fx_max(q->v, p->v + SPEED(1));
    p->push = pa * CM(14);
  }
  if (ours){
    if (fast - slow > SPEED(6)) me.shake = fx_max(me.shake, 4);
    if (fast - slow > SPEED(4)) audio_effect(SFX_HIT_LIGHT, 170);
  }
}

/* Everybody by place; neighbours in that order are the only ones who can touch. */
static void sort(void){
  int n = g_prix.many;
  int was = g_racers[0].place;
  for (int i = 1; i < n; ++i){
    struct Racer* r = g_order[i];
    int j = i - 1;
    while (j >= 0 && !g_order[j]->done && (r->done || g_order[j]->gone < r->gone)){
      g_order[j + 1] = g_order[j];
      --j;
    }
    g_order[j + 1] = r;
  }
  for (int i = 0; i < n; ++i) g_order[i]->place = i + 1;
  g_prix.passed += 1;
  if (g_racers[0].place != was && was){
    g_prix.better = g_racers[0].place < was;
    if (g_prix.passed > 40 && g_prix.phase == GP_RACE && g_prix.time > 180) audio_effect(g_prix.better ? SFX_GP_PLACE_UP : SFX_GP_PLACE_DOWN, 120);
    /* Whoever has just gone by has something to say about it. */
    if (!g_prix.better && g_prix.phase == GP_RACE && g_prix.time > 300 && g_racers[0].place > 1 && gp_ahead(g_racers, g_order[g_racers[0].place - 2]) < M(12)) audio_shout(g_order[g_racers[0].place - 2]->who, 0);
    g_prix.passed = 0;
  }
}

/* Everybody who is near enough to somebody else to touch, and while the race runs everybody's slipstream. */
static void meet_all(void){
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* front = g_order[i];
    for (int j = i + 1; j < g_prix.many; ++j){
      struct Racer* back = g_order[j];
      if (front->gone - back->gone > 13 * 256) break;
      if (front->branch == back->branch) touch(back, front);
    }
  }
  if (g_prix.phase != GP_RACE) return;
  for (int i = 0; i < g_prix.many; ++i) slipstream(&g_racers[i]);
}

/* ---- The course of a race ---- */

/* Whoever steps on it as the third lamp comes on gets away best; whoever has done so long before, late. */
static void go(void){
  announce(CALL_GO, 60);
  audio_effect(SFX_GP_GO, 240);
  g_prix.phase = GP_RACE;
  g_prix.beats = 0;
  if (revs > 6 && revs <= 70) gp_push(g_racers, revs > 14 && revs <= 64 ? SPEED(22) : SPEED(12), 50);
  else if (revs > 130){
    stalls = 50;
    audio_effect(SFX_EXHAUST_POP, 220);
  }
  for (int i = 1; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    if (fx_random(&r->dice, 130) < g_drivers[r->who].clean) gp_push(r, SPEED(8 + fx_random(&r->dice, 10)), 40);
  }
}

/* What we do with the keys that a race adds: the hop, the wish for a trick, what we hold. */
static void our_hands(struct Drive* d, struct Input* in){
  struct Racer* r = g_racers;
  struct Car* c = r->car;
  game_hands(d, in);
  if (d->drift && !hopped){
    r->wants = TRICK_WISH;
    if (!c->air && !r->hit){
      r->hop = 14;
      if (c->v > SPEED(12)) audio_effect(SFX_GP_HOP, 130);
    }
  }
  hopped = d->drift;
  /* What flashes the lamps at night plays the cassette here. What one can drop hangs behind the car as long as the key
   * is held, and is let go with it; with the key for overdrive, when there is none left, it is thrown forward. */
  int held = in->held & IN_FLASH || (in->held & IN_OK && !d->drift);     /* the key for the drift says yes on pages, too */
  int pressed = in->pressed & IN_FLASH || (in->pressed & IN_OK && !(in->pressed & IN_DRIFT));
  int drops = r->item == ITEM_OIL || r->item == ITEM_WORKS || r->item == ITEM_FLARE;
  /* Whoever taps the key too early, while the cassette still rattles or the car turns, has asked for it all the same: it
   * plays as soon as it can. */
  if (pressed && r->item) tapped = TAP_HOLDS;
  if (!r->item || r->drags) tapped = 0;
  if (tapped) tapped -= 1;
  /* While the overdrive burns, its key is down for that. */
  int ahead = d->rush && !c->rushing;
  if (tapped && !r->rattles && !r->hit && !r->fetched && !c->fall){
    int had = r->item, left = r->many;
    /* Whoever looks back shoots back. */
    if (in->held & IN_BACK && r->item == ITEM_FLARE) item_play(r, -1);
    else if (drops && !ahead && held) r->drags = 1;
    else item_play(r, ahead);
    if (r->drags || r->item != had || r->many != left || had == ITEM_ROPE) tapped = 0;
  } else if (r->drags && !held){
    r->drags = 0;
    item_play(r, 0);
  }
  if (stalls){
    stalls -= 1;
    d->gas = 0;
    d->rush = 0;
  }
}

/* The engines around us, the four nearest. */
static void engines(void){
  int slot = 0;
  int here = g_racers[0].place - 1;
  for (int away = 1; away < g_prix.many && slot < OTHER_COUNT; ++away) for (int way = -1; way <= 1; way += 2){
    int i = here + way * away;
    if (i < 0 || i >= g_prix.many || slot >= OTHER_COUNT) continue;
    struct Racer* o = g_order[i];
    int gap = gp_ahead(g_racers, o);
    if (fx_abs(gap) > M(70)) continue;
    int closing = me.car.v - o->car->v;
    audio_other(slot++, g_drivers[o->who].voice, o->car->v / 656 * 60, fx_abs(gap) >> 16, (gap > 0 ? closing : -closing) / 656 * 60, fx_clamp(o->side - g_racers[0].side >> 12, -64, 64));
  }
  while (slot < OTHER_COUNT) audio_other(slot++, VEH_NONE, 0, 0, 0, 0);
}

/* Set somebody down in the row before the line, on whatever track is open. */
static void line_up(struct Racer* r, int row, int behind, int v){
  struct Spot s;
  r->at = lap_wrap(-behind);
  r->side = row & 1 ? CM(300) : -CM(300);
  r->branch = 0;
  r->gone = -(behind >> 8);
  r->place = row + 1;
  g_order[row] = r;
  lap_spot(&s, r->at, r->side);
  int bar = r->car->bar;
  car_place(r->car, s.edge, s.along, s.across, lap_back(&s));
  r->car->bar = bar;
  r->car->v = v;
  r->car->magnets = r->car->skirt = r->car->wing = 1;
  r->car->grip = 256;
}

/* The next track of the last lamp: without the last two, in the order in which they have come in, and nobody has stopped. */
static void next_leg(void){
  static struct Racer kept[RACERS];
  int many = g_prix.many - 2;
  int n = 1, ours = 0;
  kept[0] = g_racers[0];
  for (int i = 0; i < 2; ++i) g_prix.stays[i] = g_order[g_prix.many - 2 + i]->who;
  for (int i = 0; i < g_prix.many && n <= many; ++i){
    if (g_order[i] == g_racers){ ours = i; continue; }
    if (n < many) kept[n++] = *g_order[i];
  }
  ours = fx_min(ours, many - 1);
  g_prix.leg += 1;
  g_prix.next = g_prix.home = 0;
  g_prix.many = many;
  if (track_open(tour[g_prix.leg])) track_open(TRACKS - 1);
  int row = 0;
  for (int i = 0; i < many; ++i){
    struct Racer* r = &g_racers[i];
    struct Car* c = i ? &cars[i] : &me.car;
    int bar = kept[i].car->bar;
    *r = kept[i];
    r->car = c;
    c->bar = bar;
    r->no = i;
    r->laps = r->done = r->hit = r->towed = r->trick = r->fetched = r->push_beats = r->cut = r->asked = r->wish = 0;
    r->tows = NONE;
    r->lap_began = g_prix.time;
    r->safe = 60;
    if (i && row == ours) ++row;
    int place = i ? row++ : ours;
    line_up(r, place, M(12) + place * M(9), gp_quick(SPEED(50)));
  }
  me.burning = (1 << st.lamps) - 1;
  items_open();
  g_danger = 0;
  moves_open();
  game_eye(1);
  blows = 0;
  g_prix.beats = 0;
  g_prix.passed = 1000;
  announce(CALL_OUT, 130);
  audio_music(g_tracks[g_lap.track].music);
}

void gp_beat(struct Input* in){
  struct Drive d;
  struct Racer* us = g_racers;
  g_ticks += 1;
  g_beats += 1;
  g_prix.beats += 1;
  if (g_prix.calls) g_prix.calls -= 1;
  for (int i = 0; i < 2; ++i) if (g_blame[i].beats) g_blame[i].beats -= 1;
  if (me.shake) me.shake -= 1;
  if (in->pressed & IN_CAMERA) me.view = (me.view + 1) % CAMERAS;
  me.back = fx_toward(me.back, in->held & IN_BACK ? 256 : 0, 256);
  if (g_prix.phase == GP_GRID || g_prix.phase == GP_COUNT){
    if (g_prix.phase == GP_GRID){
      me.scene = 3;
      if (g_prix.beats > 110 || in->pressed & IN_OK){
        g_prix.phase = GP_COUNT;
        g_prix.beats = 0;
        me.scene = 0;
      }
    } else {
      revs = in->held & IN_GAS ? revs + 1 : 0;
      if (g_prix.beats % COUNT_BEATS == 0 && g_prix.beats < COUNT_LONG) audio_effect(SFX_GP_COUNT, 240);
      if (g_prix.beats >= COUNT_LONG) go();
    }
    int rev = revs ? 30 + fx_random(&g_seed, 12) : 0;
    audio_engine(rev * 40, 1, revs ? 255 : 0, ENG_RUNNING);
    for (int i = 0; i < g_prix.many; ++i) g_racers[i].car->sink = (i * 7919 + g_beats * 211 & 255) * -4;
    things_beat();
    items_beat();
    g_danger = 0;
    moves_beat();
    game_eye(0);
    sparks_tick();
    return;
  }
  if (g_prix.next && ++g_prix.next > 26){
    next_leg();
    return;
  }
  g_prix.time += 1;
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    d.steer = d.gas = d.brake = d.drift = d.rush = d.shunt = 0;
    if (!i && !r->done && !g_prix.shown) our_hands(&d, in);
    else driver_drive(r, &d);
    if (r->bus && !i) driver_drive(r, &d);
    drive(r, &d);
    count(r);
    if (!i) game_noises(r->car, &d);
  }
  if (us->car->did & DID_SHUNT) me.jump = me.jump_left = 0;
  sort();
  meet_all();
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    road_cross(&r->car->at);
    road_lie(&r->car->lie, &r->car->at);
  }
  items_beat();
  g_danger = 0;
  moves_beat();
  things_beat();
  film_beat();
  engines();
  audio_hum(HUM_GP_GHOST, us->light ? 230 : 0);
  audio_hum(HUM_GP_BUS, us->bus ? 240 : 0);
  /* The wrong way? */
  int against = (fx_cos(us->car->course) < 0) != lap_back(&us->car->at);
  backwards = against && us->car->v > SPEED(6) && !us->hit && !us->done ? backwards + 1 : 0;
  if (backwards > 70) announce(CALL_WRONG, 20);
  if (g_prix.phase == GP_OVER) me.scene = g_prix.beats > 70 ? 3 : 0;
  int fast = us->car->v > SPEED(40);
  audio_layers(LAYER_STAND | LAYER_ROLL | LAYER_CRUISE | (fast ? LAYER_FAST : 0) | (us->car->rushing || us->laps + 1 >= g_prix.laps ? LAYER_OVERDRIVE : 0));
  game_eye(0);
  sparks_tick();
}

int gp_start(int track, int class, int grid, int alone, int who){
  gp_stop();
  if (track_open(track)) return -1;
  g_prix.class = class;
  g_prix.laps = g_tracks[track].laps;
  g_prix.alone = alone;
  g_prix.many = alone ? 1 : RACERS;
  g_prix.time = g_prix.beats = g_prix.home = g_prix.calls = g_prix.landed = g_prix.darks = 0;
  g_prix.passed = 1000;
  revs = stalls = backwards = hopped = tapped = 0;
  g_blame[0].beats = g_blame[1].beats = g_let_go.what = 0;
  blows = blow_at = blow_by[0] = blow_by[1] = 0;
  g_form = (g_seed >> 4) % (RACERS - 1);
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = &g_racers[i];
    memset(r, 0, sizeof(struct Racer));
    r->car = i ? &cars[i] : &me.car;
    memset(r->car, 0, sizeof(struct Car));
    r->no = i;
    r->who = !i ? who : i == who ? 0 : i;
    r->tows = NONE;
    r->dice = g_seed * 31 + i * 7907 + 1;
    /* The row: ours at its place, the others in their order round it. */
    int row = alone ? 0 : i ? i - (i < grid) : grid - 1;
    int behind = M(9) + row * CM(720);
    line_up(r, row, behind, 0);
    driver_open(r);
  }
  me.burning = (1 << st.lamps) - 1;
  me.hurt = me.dark = me.still = me.flash = me.draught = me.thrown = me.leave = me.arrive = me.old = me.gloom = me.title = me.found = me.shake = me.jump = me.jump_left = me.back = 0;
  me.gear = 1;
  me.scene = 3;
  items_open();
  g_danger = 0;
  moves_open();
  if (alone){
    g_racers[0].item = ITEM_NITRO;
    g_racers[0].many = 3;
  }
  game_eye(1);
  audio_music(g_tracks[track].music);
  audio_layers(LAYER_STAND | LAYER_ROLL);
  g_prix.tour = g_prix.leg = g_prix.next = 0;
  g_prix.place = 0;
  g_prix.phase = GP_GRID;
  return 0;
}

void gp_tour(char* tracks, int many){
  tour = tracks;
  g_prix.tour = many;
  g_prix.laps = 1;
}


/* Puts out only what would go on by itself, hums and the view round the car; whoever stops a race opens what comes next. */
void gp_stop(void){
  audio_hum(HUM_GP_GHOST, 0);
  audio_hum(HUM_GP_BUS, 0);
  g_prix.phase = GP_OFF;
  me.scene = 0;
}
