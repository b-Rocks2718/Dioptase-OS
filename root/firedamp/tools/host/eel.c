/* Players for the fight with the Weir and for other fights in water; see eel.h. The
 * places are those of the hall in tools/map3.py, in cells. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../num.h"
#include "../../world.h"
#include "../../input.h"
#include "../../game.h"
#include "../../fire.h"
#include "../../flame.h"
#include "../../beast.h"
#include "../../thing.h"
#include "../../spit.h"
#include "../../scene.h"
#include "../../stratum3.h"
#include "host.h"
#include "path.h"
#include "eel.h"

/* What the eel does, as stratum3_weir.c numbers it. */
#define COMES 0
#define ROAMS 1
#define DIVES 2
#define LURKS 3
#define LEAPS 4
#define SPEWS 6
#define RACES 8
#define HUNTS 9
#define LIES 10
#define REARS 11
#define FLOODS 12
#define REELS 13
#define RETURNS 15
#define ENDS 16
#define HEAVES 18

#define LATE 10                      /* ticks until it has noticed something, at best */
#define MIDDLE 1040
#define GALLERY 1194                 /* where one stands on the stones below a lever, */
#define STONES 248                   /* which are that far from the middle, */
#define PLANKS 1162                  /* and on the planks beside them */
#define PLANKS_OFF 128
#define GALLERY_SURFACE 1232         /* the water is below both */
#define FLOOR 1482
#define BELLY_BEHIND 118             /* from the head: there it cannot snap at him */
#define SHOT_FAR 190                 /* nobody aims farther than that */
#define BALL_NEAR 44                 /* what it spits is so near that he leaps */
#define HAND 34                      /* pixels the pointer moves in a tick */
#define POOL 1079                    /* the water in the cupola, when it is at rest, */
#define HALL_ROOF 1104               /* and in the hall when that is full, */
#define NICHE_ROOF 1032              /* and he under the ceiling beside a ledge there, */
#define VAULT_ROOF 1048              /* or in a vault, */
#define DOME 1016                    /* or under the dome, */
#define DOME_OFF 52                  /* so far from the middle */
#define CORNER 20                    /* from the middle of a ledge to its far corner */
#define AIMS 60                      /* from that step on its head draws back to strike in the cupola */
#define STARES 76                    /* and from there on it does not turn any more: whoever is quick waits for that */
#define GREAT_SURGE 3                /* the last one of the great tide, */
#define LEAP_COMES 4                 /* and what follows it */
#define SWIM_ROOM 44                 /* cells of water that he needs on the side to which he swims out of its way */
#define LURKS_ON 20                  /* ticks after which it does not follow him any more before it leaps */
#define QUICK 20                     /* who is less late than that can wait until it does not follow him any more */
#define PULLS 44                     /* cells from a lever to him, for E */
#define LANDS 54                     /* ticks after it begins to throw itself up it comes down on the floor */
#define LEAP_LASTS 46                /* a leap as high as he can takes so long; */
#define OVER_IT 36                   /* he leaps at that tick, so that it does while he is in the air, */
#define OVER_BOTH 41                 /* or a little later, so that the wave which it sends out passes under him as well */

/* The ledges with a fire beside them: in the vaults, and on both sides of the cupola. */
#define LEDGES 4
#define CUPOLA_LEDGE 2               /* the first of those in the cupola */
static int ledge_x[LEDGES] = {776, 1304, 936, 1144};
static int ledge_y[LEDGES] = {1082, 1082, 1066, 1066};

/* What was to be seen of it in one tick. */
struct Sight {
  int state;
  int step;
  int count;
  int timer;
  int x;
  int y;
  int facing;
  int level;                         /* where the water stands, */
  int wave;                          /* and how high a wave runs through the hall */
};
#define SIGHTS 128
static struct Sight sight[SIGHTS];
static int now;

static int late = LATE;              /* ticks until it has noticed what goes on now, */
static int slow;                     /* and how much of that it is worse than at its best, or half as much again */
static int care = 100;               /* of 100 attacks it does something about so many, */
static unsigned dice = 3;            /* and of 100 quiet moments it wastes 100 - care on its scales */

void eel_skill(int more, int cares){
  slow = more;
  late = LATE + more;
  care = cares;
  dice = play.time * 7 + 3;
}

/* The next random number. */
static int throw_dice(void){
  dice = dice * 1664525u + 1013904223u;
  return (int)(dice >> 16);
}

/* Is it wide awake this time? */
static int is_awake(void){ return throw_dice() % 100 < care; }

/* What it sees in this tick. Everything new takes its own time to be noticed, and nothing is seen after what came later. */
static struct Sight* seen(int state){
  static int at;
  static int last;
  if (state != last && slow > 1) late = num_min(LATE + slow + throw_dice() % (slow / 2 + 1), SIGHTS - 1);
  last = state;
  at = num_max(at, now - late);
  return &sight[at & SIGHTS - 1];
}

/* Does it pay attention to what the eel is about to do? That is decided once for each time. */
static int cares(int state, int step){
  static int last;
  static int last_step;
  static int minds;
  if (state != HEAVES) step = 0;
  if (state != last || step != last_step) minds = is_awake();
  last = state;
  last_step = step;
  return minds || (state != LURKS && state != LEAPS && state != SPEWS && state != HUNTS && state != HEAVES);
}

static struct Stroke way[600];
static int strokes;
static int next;
static int stroke_time;
static int goal_x;
static int goal_y;

static int tells = -1;               /* EEL_TELLS=1 in the environment: say what happens */
static int spent[4];                 /* ticks in each third, */
static int hits[4];                  /* and blows it took there */
static int was_hurt;

/* Hold the arrows that go that way. */
static void aim(int x, int y){
  host_key(KEY_RIGHT, x > 0);
  host_key(KEY_LEFT, x < 0);
  host_key(KEY_DOWN, y > 0);
  host_key(KEY_UP, y < 0);
}

/* Go on towards a place. Returns whether it holds on to something there. */
#define PLAN_LASTS 40                /* ticks: by then the world has changed */
static int go(int x, int y, int near){
  static int planned;
  int cx = wick.x >> 8;
  int cy = wick.y >> 8;
  if (num_length(cx - x, cy - y) <= near){
    if (wick.mode == HERO_HOLDS){
      strokes = 0;
      return 1;
    }
    if (stroke_time == 0 && next >= strokes){
      aim(0, y - cy < -3 ? -1 : 0);
      return 0;
    }
  }
  int off = stroke_time == 0 && next > 0 && next <= strokes && (num_abs(wick.x - way[next - 1].at_x) > 5 << 8 || num_abs(wick.y - way[next - 1].at_y) > 5 << 8);
  if (stroke_time == 0 && (next >= strokes || off || now - planned > PLAN_LASTS || num_abs(x - goal_x) + num_abs(y - goal_y) > 14)){
    path_dash = HAS_GIFT(GIFT_DASH) != 0;
    strokes = 0;
    next = 0;
    path_plan(&wick, x, y, num_max(near / 2, 6), way, 600, &strokes);
    planned = now;
    goal_x = x;
    goal_y = y;
  }
  if (stroke_time == 0){
    if (next >= strokes) return 0;
    struct Stroke* s = &way[next++];
    stroke_time = s->ticks;
    aim(s->x, s->y);
    host_key(' ', 0);
    host_key(' ', s->leap || s->hold);
    host_key('v', s->dash);
  } else host_key('v', 0);
  stroke_time--;
  return 0;
}

/* Forget the way it was on. */
static void rest(void){
  strokes = 0;
  next = 0;
  stroke_time = 0;
}

/* Stand still. */
static void stay(void){
  rest();
  aim(0, 0);
  host_key(' ', 0);
  host_key('v', 0);
}

/* Move the pointer towards a place as fast as a hand does, and spit when it is there. */
static void shoot(int x, int y){
  int px = num_clamp((x - scene->view.x) * 2, 0, 639);
  int py = num_clamp((y - scene->view.y) * 2, 0, 479);
  input_x += num_clamp(px - input_x, -HAND, HAND);
  input_y += num_clamp(py - input_y, -HAND, HAND);
  input_moved = host_frames;
  host_key(KEY_CLICK_LEFT, num_abs(px - input_x) + num_abs(py - input_y) < 20);
}

/* Keep still and spit at a place with the arrows. */
static void spit_at(int x, int y){
  int dx = x - (wick.x >> 8);
  int dy = y - (wick.y >> 8);
  rest();
  host_key(' ', 0);
  host_key('v', 0);
  host_key(KEY_SHIFT, 1);
  aim(num_abs(dx) * 5 > num_abs(dy) * 2 ? dx : 0, num_abs(dy) * 5 > num_abs(dx) * 2 ? dy : 0);
  host_key('x', 1);
}

/* The nearest lever that is not broken, or NULL; and whether its lamp is green. */
#define BROKEN 2
static struct Beast* lever(int* ready){
  struct Beast* best = NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || strcmp(b->kind->name, "sluice") || b->state == BROKEN) continue;
    if (!best || b->far < best->far) best = b;
  }
  *ready = best && best->kind->use(best, 0) != NULL;
  return best;
}

/* How many levers of the hall are broken. */
static int broken(void){
  int n = 0;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && !strcmp(b->kind->name, "sluice") && b->state == BROKEN && num_abs((b->x >> 8) - MIDDLE) < 400) n++;
  }
  return n;
}

/* Is something that it has spat about to hit him? */
static int ball_comes(void){
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_THEIRS) continue;
    int dx = s->x - wick.x >> 8;
    int dy = s->y - wick.y >> 8;
    if (num_abs(dx) < BALL_NEAR && num_abs(dy) < BALL_NEAR && dx * (s->vx >> 4) + dy * (s->vy >> 4) < 0) return 1;
  }
  return 0;
}

/* Off the ground, as high as he can, and nowhere else. */
static void straight_up(void){
  rest();
  aim(0, 0);
  host_key('v', 0);
  host_key(' ', wick.mode != HERO_HOLDS || now & 1);
}

/* A wave runs towards him: he leaps so that it passes under him. That can be reckoned, but not by everybody as well. */
#define WAVE_FAR 124                 /* cells from its crest: then it passes at the top of his leap; */
#define LOW_FAR 150                  /* and a low one on the floor, which is faster */
static int leaps_wave(void){
  static int was;                    /* which way the last one ran */
  static int off;                    /* cells by which he is wrong about this one */
  static int minds;                  /* does he see it at all? */
  int at;
  int way;
  int wave = cistern_wave(&at, &way);
  if (way != was){
    off = throw_dice() % (late * 3 + 1) - late * 3 / 2;
    minds = is_awake();
  }
  was = way;
  int far = ((wick.x >> 8) - at) * way;
  if (!wave || !minds || far < -20 || far > num_max((wick.y >> 8 > FLOOR - 60 ? LOW_FAR : WAVE_FAR) + off, 30) || wick.wet > 3 || wick.y >> 8 < GALLERY - 60) return 0;
  if (wick.mode == HERO_HOLDS && wick.y >> 8 < GALLERY - 10) return 0;
  straight_up();
  return 1;
}

/* Nothing firm between two places (cells)? */
static int clear(int x0, int y0, int x1, int y1);

/* Out of the way of something that is about to rush at him from there, dx, dy cells away, and has been for so many ticks:
 * across its line, to where there is room. That is decided once, when he first sees it. */
static void swims_off(int dx, int dy, int timer){
  static int to_x[8] = {1, 1, 0, -1, -1, -1, 0, 1};
  static int to_y[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  static int began;
  static int last;
  static int way;
  if (now - last > 1 || now - timer > began + 2){
    int best = -1;
    int cx = wick.x >> 8;
    int cy = wick.y >> 8;
    for (int i = 0; i < 8; i++){
      int far = i & 1 ? SWIM_ROOM * 3 / 4 : SWIM_ROOM;
      int across = num_abs(dx * to_y[i] - dy * to_x[i]) * (i & 1 ? 3 : 4);
      if (!clear(cx, cy, cx + to_x[i] * far, cy + to_y[i] * far)) across /= 8;
      if (across <= best) continue;
      best = across;
      way = i;
    }
    began = now - timer;
  }
  last = now;
  rest();
  aim(to_x[way], to_y[way]);
  host_key(' ', 0);
}

/* Onto the nearest ledge, of those from `first` on, and stay there. Returns whether he is there. */
static int to_ledge(int first){
  static int which = -1;
  int x = wick.x >> 8;
  if (which < first || play.time % 90 == 0){
    which = first;
    for (int i = first; i < LEDGES; i++) if (num_abs(ledge_x[i] - x) < num_abs(ledge_x[which] - x) - 12) which = i;
  }
  if (!go(ledge_x[which], ledge_y[which], 14)) return 0;
  stay();
  return 1;
}

/* In the last third: up to the ceiling when the pool draws back, under the dome for the greatest surge, away from there when
 * the eel comes up itself, out of the line of its teeth, and otherwise fire into its mouth. */
static void in_cupola(struct Sight* s, struct Beast* b){
  static int evades;                 /* -1 down, 1 up: out of the line of its teeth */
  static int minds;                  /* does he see it coming this time? */
  static int was;                    /* what it did in the last tick */
  static int step;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int side = x < MIDDLE ? -1 : 1;
  int ledge = side < 0 ? ledge_x[CUPOLA_LEDGE] : ledge_x[CUPOLA_LEDGE + 1];
  if (s->state == RETURNS && (was != RETURNS || s->step < step)){
    minds = is_awake();
    evades = 0;
  }
  was = s->state;
  step = s->step;
  if (s->state == HEAVES && s->step == GREAT_SURGE){
    if (go(MIDDLE + side * DOME_OFF, DOME, 12)) stay();
    return;
  }
  if ((s->state == HEAVES && s->step < GREAT_SURGE) || (s->state == LURKS && s->level > POOL + 2)){
    if (go(ledge, NICHE_ROOF, 10)) stay();
    return;
  }
  if (s->state == HEAVES || (s->state == LEAPS && num_abs(x - s->x) < 50)){
    if (go(ledge, NICHE_ROOF, 14)) stay();
    return;
  }
  if (s->state == RETURNS && s->step >= num_max(STARES - late, AIMS) && s->step < AIMS + 60 && minds){
    if (!evades) evades = y < (NICHE_ROOF + ledge_y[CUPOLA_LEDGE]) / 2 ? -1 : 1;
    if (go(ledge + side * CORNER, evades > 0 ? NICHE_ROOF : ledge_y[CUPOLA_LEDGE], 8)) stay();
    if (wick.mode == HERO_HOLDS && next >= strokes && b->far < SHOT_FAR) shoot(b->x >> 8, b->y >> 8);
    return;
  }
  evades = 0;
  if (s->state == RETURNS && s->step > 0 && late < QUICK && y < (NICHE_ROOF + ledge_y[CUPOLA_LEDGE]) / 2 && minds){
    /* He will leap when it strikes, so he has to be down before that. */
    go(ledge + side * CORNER, ledge_y[CUPOLA_LEDGE], 8);
    return;
  }
  int there = wick.mode == HERO_HOLDS && wick.wet < 4 && num_abs(x - ledge) < 28 && y < POOL;
  if (there) stay();
  else there = to_ledge(CUPOLA_LEDGE);
  if (there && (s->state == RETURNS || s->state == REELS || s->state == LEAPS) && b->far < SHOT_FAR) shoot(b->x >> 8, b->y >> 8);
}

/* Does he press the wrong keys at the moment? Nobody's fingers do what is meant all the time: he runs off somewhere, or
 * leaps where he should not. */
#define FUMBLE_EVERY 60              /* ticks between two chances for that, */
#define FUMBLE_TICKS 24              /* and how long it takes him to come round */
static int fumbles(void){
  static int left;
  static int way_x;
  if (now % FUMBLE_EVERY == 0 && !is_awake() && dice >> 20 & 1){
    left = FUMBLE_TICKS;
    way_x = dice >> 21 & 1 ? 1 : -1;
  }
  if (left <= 0) return 0;
  left--;
  rest();
  aim(way_x, 0);
  host_key(' ', left > FUMBLE_TICKS / 2 && dice >> 22 & 1);
  return 1;
}

/* One tick of somebody who has understood what the lamps, the belly and the mouth are for, but sees everything `late`,
 * overlooks some of it, spits at its scales when nothing else is to do, and presses the wrong keys now and then. */
void eel_keys(void){
  static int episode;                /* when the present quiet time began, */
  static int wastes;                 /* and how many ticks of it go to its scales */
  static int was_state = -1;
  host_key('x', 0);
  host_key('c', 0);
  host_key('e', 0);
  host_key(KEY_SHIFT, 0);
  host_key(KEY_CLICK_LEFT, 0);
  now++;
  if (thing_boss < 0 || play.held || play.died){
    stay();
    return;
  }
  struct Beast* b = &beasts[thing_boss];
  struct Sight* s = &sight[now & SIGHTS - 1];
  s->state = b->state;
  s->step = b->c;
  s->count = b->d;
  s->timer = b->timer;
  s->x = b->x >> 8;
  s->y = b->y >> 8;
  s->facing = b->facing;
  s->level = water_named("weir")->level;
  s->wave = cistern_wave(NULL, NULL);
  s = seen(b->state);
  struct Sight idle = *s;
  idle.state = ROAMS;
  if (!cares(s->state, s->step)) s = &idle;
  int third = 1 + broken();
  spent[third]++;
  if (tells < 0) tells = getenv("EEL_TELLS") != NULL;
  if (wick.hurt > was_hurt){
    hits[third]++;
    int at;
    int wave = cistern_wave(&at, NULL);
    if (tells) printf("%6d   HIT in state %d at %d (%d, %d), head %d %d, he %d %d, wave %d at %d, water %d, flame %d\n", now, b->state, b->timer, b->c, b->d, b->x >> 8, b->y >> 8, wick.x >> 8, wick.y >> 8, wave, at, water_named("weir")->level, play.flame >> 4);
  }
  was_hurt = wick.hurt;
  int level = water_named("weir")->level;
  if (b->state != was_state){
    was_state = b->state;
    if (tells) printf("%6d state %2d third %d life %4d water %4d head %4d %4d he %4d %4d%s flame %3d hits %d %d %d\n", now, b->state, third, b->life, level, b->x >> 8, b->y >> 8, wick.x >> 8, wick.y >> 8, wick.wet > 4 ? " wet" : "", play.flame >> 4, hits[1], hits[2], hits[3]);
    if (b->state == ROAMS){
      episode = now;
      wastes = is_awake() ? 0 : 60 + (int)(dice >> 8 & 127);
    }
  }

  int x = wick.x >> 8;
  int side = x < MIDDLE ? -1 : 1;
  host_key('1', saved.hue != HUE_CARBON && now & 1);
  host_key('o', saved.form != FORM_NOVA && now % 8 == 0);

  if (s->state == COMES && s->step < 2){
    stay();
    return;
  }
  if (s->state == ENDS || s->state == FLOODS){
    stay();
    return;
  }
  if (fumbles()) return;
  /* It is about to rush at him through the water. */
  if (s->state == HUNTS && wick.wet > 3){
    swims_off((b->x >> 8) - x, (b->y >> 8) - (wick.y >> 8), b->timer);
    return;
  }
  if (third == 3){
    in_cupola(s, b);
    return;
  }
  /* Where the water stands up to the ceiling: beside a fire, and at its mouth when it comes up; but when the water draws
   * back up to the ceiling of the niche, until it has gone down again. */
  static int up;
  up = level < GALLERY_SURFACE - 60 && ((s->state == LURKS && s->level > HALL_ROOF + 2) || (up && level != HALL_ROOF));
  if (up){
    int far = num_abs(x - MIDDLE) > 140;
    if (go(ledge_x[(far ? 0 : CUPOLA_LEDGE) + (side > 0)], far ? VAULT_ROOF : NICHE_ROOF, 10)) stay();
    return;
  }
  if (level < GALLERY_SURFACE - 60 || (s->state == REARS && third == 2)){
    if (to_ledge(0) && (s->state == REELS || s->state == LEAPS) && b->far < SHOT_FAR) shoot(b->x >> 8, b->y >> 8);
    return;
  }
  if (s->state == LIES){
    static int belly;
    int best = num_clamp(s->x - s->facing * BELLY_BEHIND, 780, 1300);
    if (num_abs(best - belly) > 44) belly = best;
    static int leaps_at;             /* tick of its throw, 0: he has not noticed that it does so */
    static int counted;              /* the last tick of a throw that he has seen: a smaller one belongs to the next */
    if (s->step != 2 || s->count < counted) leaps_at = 0;
    counted = s->count;
    if (s->step == 2 && !leaps_at) leaps_at = is_awake() ? (third == 2 ? OVER_BOTH : OVER_IT) + throw_dice() % (late / 2 + 1) - late / 4 : LANDS;
    /* It throws itself up, and comes down: he knows when. */
    static int aloft;                /* until when he stays up in the air */
    if (leaps_at && b->state == LIES && b->c == 2 && b->d >= leaps_at && b->d <= LANDS){
      if (wick.mode == HERO_HOLDS) aloft = now + LEAP_LASTS;
      straight_up();
      return;
    }
    if (now < aloft && wick.mode != HERO_HOLDS){
      straight_up();
      return;
    }
    if (s->wave && leaps_wave()) return;
    if (go(belly, FLOOR, 30)) spit_at(belly, FLOOR - 60);
    return;
  }
  int ready;
  struct Beast* handle = lever(&ready);
  int from = handle ? handle->x >> 8 : MIDDLE + side * 240;
  int inwards = from < MIDDLE ? 1 : -1;
  if (s->state == LURKS && late < QUICK && s->timer < LURKS_ON - late){
    stay();
    return;
  }
  if (s->state == LURKS || s->state == LEAPS){
    /* Away from there, to the stones or to the planks, and then fire at it. */
    int stones = MIDDLE + side * STONES;
    int planks = MIDDLE + side * PLANKS_OFF;
    if (num_abs(planks - s->x) > num_abs(stones - s->x)) go(planks, PLANKS, 14);
    else go(stones, GALLERY, 14);
    if (s->state == LEAPS && b->far < SHOT_FAR) shoot(b->x >> 8, b->y >> 8);
    return;
  }
  if (s->wave && s->state != REELS && leaps_wave()) return;
  if ((s->state == SPEWS || s->state == REELS) && b->far < SHOT_FAR && wick.wet < 4){
    /* At its mouth or its belly, and over what it spits. */
    if (wick.mode != HERO_HOLDS || !ball_comes()) stay();
    else host_key(' ', now & 1);
    shoot(b->x >> 8, b->y >> 8);
    return;
  }
  if (level > GALLERY_SURFACE + 60 && s->state != REARS){
    /* It is falling: he waits at the edge for the eel to lie down. */
    go(from + inwards * 26, GALLERY, 12);
    return;
  }
  /* Nothing threatens. Some first try whether its scales burn after all. */
  if (s->state == ROAMS && wick.wet < 4 && wick.mode == HERO_HOLDS && now - episode < wastes && b->far < SHOT_FAR){
    stay();
    shoot(b->x >> 8, b->y >> 8);
    return;
  }
  /* As soon as the lever has its sign he pulls it, also out of the water when no ledge is left beside it. */
  if (go(from + inwards * 4, GALLERY, 9)) aim(0, 0);
  if (ready && handle->far < PULLS && s->state != REARS) host_key('e', now & 1);
}

/* ---- Fights in rooms full of water ---- */

static int clear(int x0, int y0, int x1, int y1){
  int n = num_max(num_abs(x1 - x0), num_abs(y1 - y0)) / 3 + 1;
  for (int i = 1; i < n; i++) if (IS_FIRM(CELL_MAT(world_at(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n)))) return 0;
  return 1;
}

/* Can one hang on to something there, in the dry? */
static int is_perch(int x, int y){
  static int ax[4] = {0, 0, -1, 1};
  static int ay[4] = {-1, 1, 0, 0};
  for (int j = -6; j <= 6; j += 3) for (int i = -6; i <= 6; i += 3) if (CELL_MAT(world_at(x + i, y + j)) != AIR) return 0;
  for (int k = 0; k < 4; k++) if (IS_FIRM(CELL_MAT(world_at(x + ax[k] * 10, y + ay[k] * 10)))) return 1;
  return 0;
}

/* Places he has tried in vain to get at, the last few. */
#define VAIN 6
static int vain_x[VAIN];
static int vain_y[VAIN];
static int vain;

/* The room of the fight behind bars that Wick is in, in cells; everything if there is
 * none. */
struct Room {
  int x0;
  int y0;
  int x1;
  int y1;
};

/* The room of the brawl it is in, or everything if it is in none. */
static struct Room room_here(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    struct Room r = {t->x, t->y, t->x + t->value * TILE, t->y + t->more * TILE};
    if (!strcmp(t->kind, "brawl") && x > r.x0 && y > r.y0 && x < r.x1 && y < r.y1) return r;
  }
  struct Room all = {0, 0, WORLD_W, world->height};
  return all;
}

/* How good a place is to fight that enemy from; small is good. */
#define PERCH_FAR 80                 /* cells: the best distance */
#define PERCH_MOST 104               /* farther away he hits nothing */
#define PERCH_ROOM 46                /* closer than that to any of them is bad */
#define PERCH_USELESS 300
static int perch_cost(int x, int y, struct Beast* foe){
  int far = num_length(x - (foe->x >> 8), y - (foe->y >> 8));
  int cost = num_abs(far - PERCH_FAR) + num_length(x - (wick.x >> 8), y - (wick.y >> 8)) / 2;
  if (!clear(x, y, foe->x >> 8, foe->y >> 8) || far > PERCH_MOST) cost += PERCH_USELESS;
  for (int i = 0; i < VAIN; i++) if (num_abs(x - vain_x[i]) + num_abs(y - vain_y[i]) < 34) cost += 160;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || (b->kind->flags & KIND_CALM)) continue;
    int d = num_length(x - (b->x >> 8), y - (b->y >> 8));
    if (d < PERCH_ROOM) cost += (PERCH_ROOM - d) * 5;
    /* Nor below what may fall on him. */
    if (b->ny > 200 && num_abs(x - (b->x >> 8)) < 16 && y > b->y >> 8) cost += 90;
  }
  return cost;
}

#define PERCH_TRIES 40
#define PERCH_LASTS 24               /* ticks between two thoughts */
#define PERCH_BETTER 45              /* so much better another one must be */
#define PERCH_PATIENCE 130           /* ticks for getting there and for hitting something */
void brawl_keys(struct Beast* foe){
  static int perch_x;
  static int perch_y;
  static int thought;
  static int tried;                  /* ticks since he has chosen it or last hurt somebody from there */
  static int life;
  static unsigned dice = 7;
  now++;
  host_key('x', 0);
  host_key(KEY_SHIFT, 0);
  if (!foe || play.held || play.died){
    rest();
    aim(0, 0);
    host_key(' ', 0);
    return;
  }
  /* As long as they swim the lever of a sluice comes first, if its lamp is green: fire
   * pulls it too. */
  int ready;
  struct Beast* handle = lever(&ready);
  if (ready && handle->far < 260 && CELL_MAT(world_at(foe->x >> 8, foe->y >> 8)) == WATER) foe = handle;
  if (tells < 0) tells = getenv("EEL_TELLS") != NULL;
  if (tells && now % 60 == 0) printf("%6d %s at %d %d life %d state %d far %d sees %d; he at %d %d mode %d perch %d %d flame %d\n", play.time, foe->kind->name, foe->x >> 8, foe->y >> 8, foe->life, foe->state, foe->far, foe->sees, wick.x >> 8, wick.y >> 8, wick.mode, perch_x, perch_y, play.flame >> 4);
  int hue = CELL_MAT(world_at(foe->x >> 8, foe->y >> 8)) == WATER && (saved.salts >> HUE_SODIUM & 1) ? HUE_SODIUM : HUE_CARBON;
  host_key('1' + hue, saved.hue != hue && now & 1);
  host_key('1' + (hue == HUE_SODIUM ? HUE_CARBON : HUE_SODIUM), 0);
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  if (foe->life < life) tried = 0;
  life = foe->life;
  if (++tried > PERCH_PATIENCE){
    vain_x[vain] = perch_x;
    vain_y[vain] = perch_y;
    vain = (vain + 1) % VAIN;
    tried = 0;
    thought = 0;
    perch_x = 0;
  }
  int was_x = perch_x;
  if (now - thought > PERCH_LASTS || !is_perch(perch_x, perch_y)){
    int best = is_perch(perch_x, perch_y) ? perch_cost(perch_x, perch_y, foe) - PERCH_BETTER : 1 << 20;
    if (is_perch(x, y) && wick.mode == HERO_HOLDS && perch_cost(x, y, foe) - PERCH_BETTER / 2 < best){
      best = perch_cost(x, y, foe) - PERCH_BETTER / 2;
      perch_x = x;
      perch_y = y;
    }
    struct Room room = room_here();
    for (int i = 0; i < PERCH_TRIES * 6; i++){
      dice = dice * 1664525u + 1013904223u;
      int around = i & 1 ? foe->x >> 8 : x;
      int about = i & 1 ? foe->y >> 8 : y;
      int tx = around + (int)(dice >> 13 & 255) - 128;
      int ty = about + (int)(dice >> 22 & 255) - 128;
      if (tx < room.x0 || ty < room.y0 || tx > room.x1 || ty > room.y1 || !is_perch(tx, ty)) continue;
      int cost = perch_cost(tx, ty, foe);
      if (cost >= best) continue;
      best = cost;
      perch_x = tx;
      perch_y = ty;
    }
    thought = now;
  }
  if (perch_x != was_x) tried = 0;
  if (!go(perch_x, perch_y, 12)) return;
  if (foe->sees && foe->far < 150) spit_at(foe->x >> 8, foe->y >> 8);
}

void eel_report(void){
  printf("the Weir: ticks in the thirds %d %d %d, blows taken %d %d %d\n", spent[1], spent[2], spent[3], hits[1], hits[2], hits[3]);
}
