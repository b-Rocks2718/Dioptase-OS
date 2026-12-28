/* Mission 13, BELOW THE RADAR. The Caldera is watched by eyes on stalks: whoever flies higher than 45 m is seen, and whoever
 * is seen gets seekers and a patrol on his neck. So one flies low, between fountains of lava, and puts the eyes out one after
 * the other; each takes its piece of the ceiling along. When the last one is blind the sky is ours, and one needs it: the
 * Thorn's nest lies in a hollow below the rim of the lava lake. A bomb on the rim, and the lake comes down on it.
 *
 * The hollow is dug before the mission begins, into this mission's land only. What the lava does afterwards nobody tells it. */
#include "mission.h"
#include "water.h"
#include "stamp.h"
#include "giant.h"
#include "spark.h"
#include "figures.h"
#include "plat.h"

#define CEILING_M 45                 /* the eyes see what is higher over the ground (ground.c) */
#define EYE_FAR 1340                 /* and nearer than this, metres */
#define SEEN_BEATS 105               /* so long one may peep over it */

/* ---- The eyes and who stands round them ---- */

#define POSTS 7
#define FIRST 3                      /* so many belong to the first phase */
#define GUARDS 5
/* An eye on its needle and who stands round it. */
struct Post {
  int eye;                           /* a unit, NONE: it is blind */
  int guard[GUARDS];                 /* pods first, then spires, then crawlers */
};
static struct Post post[POSTS];
static int post_x[POSTS] = {5960, 6690, 6840, 7290, 7740, 7220, 6480};
static int post_y[POSTS] = {3950, 3970, 4440, 3340, 2770, 2720, 2960};
static int blind;                    /* bits: which are out for good, whatever happens to us */
static int seen;                     /* beats that they have us */
static int calm;                     /* beats since they had us */
static int spoken;                   /* somebody has told us off for it */


static int stand_at(int kind, int x, int y, int yaw, int fire){
  int u = unit_new(kind, SIDE_FOE, 0, M(x), M(y), yaw);
  unit_fire(u, fire);
  return u;
}

/* An eye with `pods`, a spire and `crawlers`. Pods and spires sleep until it wakes them. */
static void post_open(int i, int pods, int crawlers){
  struct Post* p = &post[i];
  p->eye = NONE;
  for (int k = 0; k < GUARDS; ++k) p->guard[k] = NONE;
  if (blind >> i & 1) return;
  int x = post_x[i], y = post_y[i];
  p->eye = stand_at(KIND_DISH, x, y, 0, 0);
  int t = unit_target(p->eye);
  if (t != NONE) g_target[t].bits |= TARGET_GOAL | TARGET_FOCUS;
  p->guard[0] = stand_at(KIND_SITE, x - 38, y - 26, 0, 0);
  if (pods > 1) p->guard[1] = stand_at(KIND_SITE, x + 6, y - 46, 0, 0);
  if (i % 3 != 2) p->guard[2] = stand_at(KIND_FLAK, x + 43, y + 12, 0, 0);
  for (int k = 0; k < crawlers; ++k) p->guard[3 + k] = stand_at(KIND_TANK, x + (k ? -52 : 56), y + (k ? 34 : -44), DEGREES(90 * k), 1);
}

/* Which of them could see somebody at this place if he were high enough; NONE. */
static int watched(int x, int y){
  for (int i = 0; i < POSTS; ++i)
    if (post[i].eye != NONE && fx_near_hypot((x >> 16) - post_x[i], (y >> 16) - post_y[i]) < EYE_FAR) return i;
  return NONE;
}

#define PATROL 2
#define PATROL_GIVES_UP 330          /* beats without seeing us */
static int patrol[PATROL];
static int round_trip;               /* the way it goes round, a number of air_route */
static int hunts;                    /* it has left its round */

/* They go round high above two posts and look at the horizon. */
static void patrol_open(int x, int y, int high){
  int way[12];
  for (int k = 0; k < 4; ++k){
    way[k * 3] = M(x) + BYDIR(M(330), fx_cos(k * ANGLE_QUARTER));
    way[k * 3 + 1] = M(y) + BYDIR(M(330), fx_sin(k * ANGLE_QUARTER));
    way[k * 3 + 2] = M(high);
  }
  hunts = 0;
  flyer_squad(KIND_SPARROW, SIDE_FOE, PATROL, x + 330, y - 60, high, DEGREES(90), ORDER_FREE, NONE, patrol);
  round_trip = air_route(way, 4);
  for (int k = 0; k < PATROL; ++k) flyer_order(patrol[k], ORDER_ROUTE, round_trip, -4);
}

/* Which eyes are left and whether one of them has us. Seen for long enough, the posts fire and the patrol leaves its
 * round; unseen for long enough, it goes back. */
static void posts_beat(void){
  int has = 0;
  for (int i = 0; i < POSTS; ++i){
    struct Post* p = &post[i];
    if (p->eye == NONE) continue;
    if (unit_target(p->eye) == NONE){
      p->eye = NONE;
      blind |= 1 << i;
      mission_points(300, "BLINDED");
      continue;
    }
    int sees = unit_alert(p->eye);
    has |= sees;
    for (int k = 0; k < 3; ++k) unit_fire(p->guard[k], sees && seen >= SEEN_BEATS ? 2 : 0);
  }
  if (!has){
    seen = 0;
    if (++calm != PATROL_GIVES_UP || !hunts || mission.phase != 1) return;
    hunts = 0;
    for (int k = 0; k < PATROL; ++k) if (patrol[k] != NONE) flyer_order(patrol[k], ORDER_ROUTE, round_trip, -4);
    return;
  }
  calm = 0;
  if (++seen == 1) audio_effect(SFX_RATCHET, 200);
  if (seen < SEEN_BEATS) return;
  if (seen == SEEN_BEATS){
    mission.bonus = -1;
    mission_shout("SEEN");
    if (!spoken) say_now(HUD_HERON, "THEY SEE YOU. GET DOWN\nBEFORE THE SEEKERS HATCH.");
    spoken = 1;
  }
  if (hunts) return;
  hunts = 1;
  for (int k = 0; k < PATROL; ++k) flyer_order(patrol[k], ORDER_FREE, NONE, 0);
}

/* ---- Fountains ---- */

#define VENTS 16
#define VENT_WARNS 58
#define VENT_BURNS 150
#define VENT_REACH 13
static short vent_x[VENTS] = {5790, 6130, 6260, 6400, 6530, 6860, 7000, 7090, 7180, 7280, 7205, 7150, 6990, 6850, 6720, 6620};
static short vent_y[VENTS] = {4180, 3990, 3930, 4010, 3950, 3860, 3740, 3650, 3520, 3130, 3010, 2850, 2760, 2800, 2900, 2920};
static int vent_beat[VENTS];         /* 0: asleep */
static int vent_hit;                 /* beats until one can burn us again */

/* The crack begins to glow when we come towards it, and burns when we are nearly there. */
static void vents_beat(void){
  struct Bird* b = &me.bird;
  if (vent_hit) --vent_hit;
  for (int i = 0; i < VENTS; ++i){
    int x = M(vent_x[i]), y = M(vent_y[i]);
    int dx = x - b->x, dy = y - b->y;
    int far = fx_near_hypot(dx, dy);
    if (!vent_beat[i]){
      if (far > M(265) || far < M(90) || BYDIR(dx, b->nose_x) + BYDIR(dy, b->nose_y) < far * 3 / 4) continue;
      vent_beat[i] = 1;
      audio_shot(SFX_FLAK, far >> 16, 0);
    }
    int n = ++vent_beat[i], z = land_surface(x, y);
    if (n < VENT_WARNS){
      if (n % 4 == 0) spark_burst(x, y, z + M(1), PER_BEAT(900), 3, 40, 300, 0x4BF, SPARK_LIGHT);
      continue;
    }
    if (n == VENT_WARNS) audio_shot(SFX_BLAST_MED, far >> 16, 0);
    if (n > VENT_WARNS + VENT_BURNS){
      if (n > VENT_WARNS + VENT_BURNS + 240) vent_beat[i] = 0;
      continue;
    }
    if (n % 2) for (int k = 0; k < 2; ++k)
      spark_new(x + spark_about(M(3)), y + spark_about(M(3)), z, spark_about(CM(9)), spark_about(CM(9)), CM(95) + spark_random(CM(60)), 74, 760, k ? 0x5CF : 0x28F, SPARK_LIGHT);
    if (vent_hit || far > M(VENT_REACH) || b->z > z + M(75) || b->rolling) continue;
    vent_hit = 60;
    target_hurt(TARGET_ME, 16, NONE, HOW_RAM);
    me_push(0, 0, PER_BEAT(2400));
  }
}

/* A fountain glows for a while before it comes, so that one can turn away. */
static void vents_draw(struct Frame* f){
  int foot[3], top[3];
  for (int i = 0; i < VENTS; ++i){
    int n = vent_beat[i];
    if (!n || n > VENT_WARNS + VENT_BURNS) continue;
    int x = M(vent_x[i]), y = M(vent_y[i]), z = land_surface(x, y);
    if (!in_sight(f, x, y, z + M(30), M(50), NULL)) continue;
    int warm = fx_min(n, VENT_WARNS);
    glow_add(f, x, y, z + M(2), 1200 + warm * 60 + (n % 8) * 90, 0x26F, GLOW_ROUND);
    if (n < VENT_WARNS) continue;
    int age = n - VENT_WARNS, high = fx_min(age * 5, fx_min((VENT_BURNS - age) * 4, 62));
    if (high < 2) continue;
    foot[0] = x;
    foot[1] = y;
    foot[2] = z;
    top[0] = x + (fx_sin(n * 1900) * 3 << 2);
    top[1] = y + (fx_cos(n * 1500) * 3 << 2);
    top[2] = z + M(high);
    stroke_add(f, foot, top, 1250, 420, 0x14D, STROKE_LIGHT);
    stroke_add(f, foot, top, 620, 160, 0x6DF, STROKE_LIGHT);
  }
}

/* ---- The hollow, the nest and the rim ---- */

#define HOLLOW_X 6800
#define HOLLOW_Y 3452
#define HOLLOW_R 84                  /* of its floor; its walls rise outside */
#define HOLLOW_FLOOR 317
#define LIP_X 6920
#define LIP_Y 3570
#define LAKE 352                     /* the lake's level */
#define NEST_HULL 900
#define GUARD_UNITS 7
static int nest;                     /* its target, NONE */
static int nest_burnt;               /* beats since the lava has taken it */
static int lip_whole;                /* the sum of the ground round the lip before anybody has touched it */
static int torn;                     /* the rim is open */

/* A place on the line from the hollow over the lip into the lake: metres along it, to the left of it. */
static int along_x(int u, int v){ return LIP_X + ((u - v) * 181 >> 8); }
static int along_y(int u, int v){ return LIP_Y + ((u + v) * 181 >> 8); }

/* Tells whoever keeps something of the land that it has changed there, in metres. */
static void dig(int x0, int y0, int x1, int y1){
  land_dirty(x0 >> 2, y0 >> 2, x1 >> 2, y1 >> 2);
  land_changed(x0 >> 2, y0 >> 2, x1 >> 2, y1 >> 2);
}

/* The hollow below the lake's rim, as a bowl of mud and rock. Its rim is left alone. */
static void hollow_dig(void){
  int r = HOLLOW_R + 52;
  for (int y = HOLLOW_Y - r; y <= HOLLOW_Y + r; y += 4) for (int x = HOLLOW_X - r; x <= HOLLOW_X + r; x += 4){
    int d = fx_near_hypot(x - HOLLOW_X, y - HOLLOW_Y);
    /* The rim itself stays as it is, or the lake would come at once. */
    if (d > r || x + y > LIP_X + LIP_Y - 34) continue;
    int at = LAND_AT(x >> 2, y >> 2);
    int floor = HEIGHT(HOLLOW_FLOOR) + fx_max(0, d - HOLLOW_R) * 34 + ((x * 7 + y * 13) & 15);
    if (g_ground[at] <= floor) continue;
    stamp_gone(at);
    g_ground[at] = (unsigned short)floor;
    g_cover[at] = d < HOLLOW_R ? COVER_MUD : COVER_ROCK;
  }
  dig(HOLLOW_X - r, HOLLOW_Y - r, HOLLOW_X + r, HOLLOW_Y + r);
}

/* Each eye stands on a needle of basalt, against the sky for whoever comes low. */
#define NEEDLE 24
static void needles_raise(void){
  for (int i = 0; i < POSTS; ++i){
    int cx = post_x[i] >> 2, cy = post_y[i] >> 2;
    int top = g_ground[LAND_AT(cx, cy)] + HEIGHT(NEEDLE);
    for (int y = -4; y <= 4; ++y) for (int x = -4; x <= 4; ++x){
      int d = x * x + y * y;
      if (d > 14) continue;
      int at = LAND_AT(cx + x, cy + y), high = top - (d > 5 ? HEIGHT(7) + (x * 5 + y * 3 & 7) * 20 : 0);
      if (high <= g_ground[at]) continue;
      stamp_gone(at);
      g_ground[at] = (unsigned short)high;
      g_cover[at] = COVER_ROCK;
    }
    dig(post_x[i] - 20, post_y[i] - 20, post_x[i] + 20, post_y[i] + 20);
  }
}

/* The height of the rim, summed over a net of places: when it gets less somebody has bombed it. */
static int lip_sum(void){
  int sum = 0;
  for (int u = -28; u <= 28; u += 8) for (int v = -32; v <= 32; v += 8) sum += g_ground[LAND_AT(along_x(u, v) >> 2, along_y(u, v) >> 2)];
  return sum;
}

/* What the bomb has begun the weight of the lake finishes: a gap as deep as its bed near the shore. */
static void lip_tears(int half){
  for (int u = -98; u <= 60; u += 2) for (int v = -half - 14; v <= half + 14; v += 2){
    int at = LAND_AT(along_x(u, v) >> 2, along_y(u, v) >> 2);
    int floor = HEIGHT(LAKE - 13) + fx_min(u, 0) * 9 + fx_max(0, fx_abs(v) - half) * 36;
    if (g_ground[at] <= floor) continue;
    stamp_gone(at);
    g_ground[at] = (unsigned short)floor;
    g_cover[at] = COVER_MUD;
  }
  dig(LIP_X - 90, LIP_Y - 90, LIP_X + 90, LIP_Y + 90);
  water_wake((LIP_X - 90) >> 2, (LIP_Y - 90) >> 2, (LIP_X + 90) >> 2, (LIP_Y + 90) >> 2);
}

/* The nest as a target; none if it has burnt already. */
static void nest_open(void){
  nest = NONE;
  if (nest_burnt) return;
  nest = target_new(KIND_BUNKER, SIDE_FOE, NONE, NEST_HULL, M(38), 600);
  if (nest == NONE) return;
  g_target[nest].x = M(HOLLOW_X);
  g_target[nest].y = M(HOLLOW_Y);
  g_target[nest].z = M(HOLLOW_FLOOR + 20);
  /* As long as the eyes are the task nobody is to be led there. */
  g_target[nest].bits |= TARGET_GROUND | TARGET_HARD | (mission.phase < 2 ? TARGET_HIDDEN : 0);
}

/* A pod, a spire and five clutches round it on the floor. */
static void nest_guards(void){
  static int kinds[GUARD_UNITS] = {KIND_SITE, KIND_FLAK, KIND_DEPOT, KIND_DEPOT, KIND_DEPOT, KIND_DEPOT, KIND_DEPOT};
  for (int k = 0; k < GUARD_UNITS; ++k){
    int a = DEGREES(20) + k * ANGLE_TURN / GUARD_UNITS;
    int t = unit_target(stand_at(kinds[k], HOLLOW_X + (68 * fx_cos(a) >> 14), HOLLOW_Y + (68 * fx_sin(a) >> 14), a, 1));
    /* The lava takes all of them at once, and each counts for the next. */
    if (t != NONE) g_target[t].worth = 50;
  }
}

/* The lava has reached its feet: it bursts from below. */
static void nest_beat(void){
  if (nest_burnt){
    if (++nest_burnt < 150 && nest_burnt % 12 == 0)
      fx_burst(BLAST_LARGE | (nest_burnt % 24 ? BLAST_THORN : 0), M(HOLLOW_X) + spark_about(M(40)), M(HOLLOW_Y) + spark_about(M(40)), M(HOLLOW_FLOOR + 14) + spark_random(M(30)), 0, 0, 0);
    return;
  }
  if (nest == NONE) return;
  /* The heat before the lava is enough: it goes up while one still looks at it. */
  if (g_target[nest].hull && !g_water[LAND_AT((HOLLOW_X + 47) >> 2, (HOLLOW_Y + 47) >> 2)] && (mission.phase < 3 || mission.since < 262)) return;
  if (g_target[nest].hull) target_hurt(nest, NEST_HULL, TARGET_ME, HOW_FLOOD);
  nest_burnt = 1;
  me.shake = fx_max(me.shake, 140);
  audio_effect(SFX_BLAST_LARGE, 250);
}

/* The nest in its hollow, dark once it has burnt for a while. */
static void nest_draw(struct Frame* f){
  int x = M(HOLLOW_X), y = M(HOLLOW_Y), z = land_ground(x, y);
  if (!in_sight(f, x, y, z + M(20), M(70), NULL)) return;
  int pose = nest_burnt > 24 ? NEST_BASE_BURNT : NEST_BASE_STAND;
  struct FigureDraw* d = figure_add(f, FIG_NEST_BASE, figure_wave(FIG_NEST_BASE, pose, 0), x, y, z);
  figure_turn(d, DEGREES(200), 0, 0);
  if (!nest_burnt) d->lamps = NEST_BASE_LAMP_CORE;
  else if (nest_burnt > 24){
    d->look = LOOK_TINTED;
    d->tint = 0x14A;
    d->much = 120;
  }
}

/* ---- Those that flee ---- */

#define CARRIERS 8
#define ESCAPE_MOST 4
#define ESCAPE_X 5540
static int carrier[CARRIERS];
static int caught;
static int away;

/* The carriers on the road to the west, the last one nearest to the hollow. */
static void carriers_open(void){
  static int road[12];
  static short xs[6] = {6660, 6520, 6330, 6120, 5880, 5500};
  static short ys[6] = {3496, 3490, 3470, 3500, 3570, 3640};
  for (int k = 0; k < 6; ++k){
    road[k * 2] = M(xs[k]);
    road[k * 2 + 1] = M(ys[k]);
  }
  /* The last one stands at the edge of the hollow, the first is already on its way. */
  for (int k = 0; k < CARRIERS; ++k){
    int x = 6655 - k * 52, from = x > 6530 ? 1 : 2;
    carrier[k] = unit_new(k % 4 == 3 ? KIND_TANK : KIND_TRUCK, SIDE_FOE, 0, M(x), M(x > 6520 ? 3493 : 3482), DEGREES(180));
    unit_route(carrier[k], road + 2 * from, 6 - from, g_skill < 110 ? 7 : 10, 0);
    int t = unit_target(carrier[k]);
    if (t != NONE) g_target[t].bits |= TARGET_GOAL | TARGET_FOCUS;
  }
  caught = away = 0;
}

/* They stay with the first carrier that still drives, and leave us alone as long as we are nowhere near it. */
static void escort(int kind, int n, int x, int y){
  int prey = NONE;
  for (int k = 0; k < CARRIERS && prey == NONE; ++k) prey = unit_target(carrier[k]);
  flyer_squad(kind, SIDE_FOE, n, x, y, mission_over(x, y, 200), DEGREES(0), prey == NONE ? ORDER_FREE : ORDER_GUARD, prey, NULL);
}

/* Counts those that are caught and those that get through; too many of these lose the mission. */
static void carriers_beat(void){
  for (int k = 0; k < CARRIERS; ++k){
    if (carrier[k] == NONE) continue;
    int t = unit_target(carrier[k]);
    if (t == NONE){
      carrier[k] = NONE;
      ++caught;
    } else if (g_target[t].x < M(ESCAPE_X)){
      target_gone(t);
      carrier[k] = NONE;
      if (++away == 1) say_now(HUD_HERON, "ONE OF THEM IS THROUGH.\nNO MORE.");
      if (away > ESCAPE_MOST) mission_failed("THEY GOT AWAY");
    }
  }
}

/* ---- Its course ---- */

static int farewell;                 /* beats of the last picture */

void below_open(void){
  mission.middle[0] = 6650;
  mission.middle[1] = 3500;
  mission.far = 2100;
  st.giants |= 1 << GIANT_BELL;
  if (!mission.beats){
    blind = torn = nest_burnt = spoken = 0;
    if (mission.phase > 0) blind |= 7;
    if (mission.phase > 1) blind |= 127;
    hollow_dig();
    needles_raise();
    lip_whole = lip_sum();
  }
  for (int i = 0; i < VENTS; ++i) vent_beat[i] = 0;
  for (int i = 0; i < POSTS; ++i) post[i].eye = NONE;
  for (int k = 0; k < PATROL; ++k) patrol[k] = NONE;
  for (int k = 0; k < CARRIERS; ++k) carrier[k] = NONE;
  seen = calm = hunts = vent_hit = farewell = 0;
  nest_open();
}

/* How many of the posts from..to are blind. */
static int eyes_out(int from, int to){
  int n = 0;
  for (int i = from; i <= to; ++i) n += blind >> i & 1;
  return n;
}

/* The gap opens in jerks while the eye stands on the other side of the hollow. */
static void breach(void){
  if (torn) return;
  int n = mission.since;
  if (n % 6 == 2) fx_burst(BLAST_LARGE, M(along_x(-10, n * 5 / 4 - 34)), M(along_y(-10, n * 5 / 4 - 34)), M(LAKE + 6), 0, 0, 0);
  if (n == 20) lip_tears(12);
  if (n == 36) lip_tears(24);
  if (n < 50) return;
  lip_tears(36);
  torn = 1;
  audio_effect(SFX_BLAST_LARGE, 255);
}

/* One place for the eye and one for what it looks at, metres; it drifts a little towards it. */
static void picture(struct Shot* s, int x, int y, int z, int to_x, int to_y, int to_z, int beats){
  s->from[0] = M(x);
  s->from[1] = M(y);
  s->from[2] = M(z);
  s->see0[0] = s->see1[0] = M(to_x);
  s->see0[1] = s->see1[1] = M(to_y);
  s->see0[2] = s->see1[2] = M(to_z);
  for (int i = 0; i < 3; ++i) s->to[i] = s->from[i] + (s->see0[i] - s->from[i]) / 7;
  s->beats = beats;
}

/* From high over the other bank: the rim gives way, the lake comes down, and the nest is gone. */
#define FALL_BEATS 390
/* The lake that comes down on the nest. */
static void breach_scene(void){
  static struct Shot s;
  picture(&s, HOLLOW_X - 215, HOLLOW_Y + 70, LAKE + 92, HOLLOW_X + 42, HOLLOW_Y + 46, HOLLOW_FLOOR + 14, FALL_BEATS);
  scene_play(&s, 1, NULL);
}

/* The eyes in two groups, then the rim, then the carriers that run from what comes down. */
void below_beat(void){
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(5420, 4590, 30, 311);
      goal_set(0, "BLIND THE EYES", FIRST);
      post_open(0, 1, 0);
      post_open(1, 1, 1);
      post_open(2, 1, 2);
      say(HUD_HERON, "THEIR EYES SEE NOTHING\nBELOW FORTY-FIVE METRES.");
    }
    if (AT(9)) say(HUD_MAGPIE, "SO THEY WILL NOT SEE ME EITHER.\nI AM STAYING HOME.");
    goal_count(0, eyes_out(0, FIRST - 1));
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(6720, 4040, 30, 275);
      goal_set(0, "BLIND THE EYES", POSTS - FIRST);
      for (int i = FIRST; i < POSTS; ++i) post_open(i, 1 + i % 2, i % 2);
      patrol_open(7180, 3020, 560);
      say(HUD_HERON, "FOUR MORE ROUND THE LAKE.\nTHE PATROL LOOKS UP, NOT DOWN.");
    }
    goal_count(0, eyes_out(FIRST, POSTS - 1));
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 2){
    if (AT(0)){
      mission_start(6250, 2950, 160, 45);
      mission_supply(6500, 3750, 190);
      goal_set(0, "BREAK THE RIM", 1);
      mission_mark(0, LIP_X, LIP_Y, LAKE + 8, "BOMB");
      nest_guards();
      if (nest != NONE) g_target[nest].bits &= ~TARGET_HIDDEN;
      flyer_squad(KIND_SPARROW, SIDE_FOE, 2, 7250, 4150, 560, DEGREES(225), ORDER_FREE, NONE, NULL);
      for (int k = 0; k < PATROL; ++k) if (patrol[k] != NONE) flyer_order(patrol[k], ORDER_LEAVE, NONE, 0);
      mission_shout("THE SKY IS OURS");
      say(HUD_HERON, "ALL BLIND. CLIMB, MARTIN.\nTHEIR NEST LIES BELOW THE LAKE.");
    }
    if (AT(12)) say(HUD_MAGPIE, "BELOW A LAKE OF LAVA. WHO\nPUTS A NEST BELOW A LAKE OF LAVA?");
    if (lip_whole - lip_sum() > HEIGHT(22)){
      goal_count(0, 1);
      mission_points(1000, "THE RIM");
      mission_next();
    }
  } else {
    if (AT(0)){
      mission_start(7060, 3720, 110, 215);
      /* Whoever is still in the air has a nest to look after no longer. */
      for (int k = 0; k < FLYERS; ++k){
        int who = flyer_at(k);
        if (who != NONE && g_target[flyer_target(who)].side == SIDE_FOE) flyer_order(who, ORDER_LEAVE, 0, 0);
      }
      if (!torn) breach_scene();
      /* The eye is elsewhere: when it comes back we are over the lake, and look down the way it has taken. */
      game_place(M(mission.start[0]), M(mission.start[1]), M(mission.start[2]), DEGREES(mission.start[3]));
      if (!nest_burnt && !torn) nest_guards();
      say(HUD_HERON, "HERE COMES THE LAKE.");
    }
    if (mission.since == 370){
      goal_set(0, "CARRIERS", CARRIERS - ESCAPE_MOST);
      if (!nest_burnt) goal_set(1, "THE NEST", 1);
      carriers_open();
      escort(KIND_DART, 1, 5700, 3300);
      mission_supply(6250, 3750, 170);
    }
    /* Their escort comes in turns, or the road would be a shooting range. */
    if (mission.since > 700 && EVERY(30) && caught < CARRIERS - ESCAPE_MOST && flyers_left(SIDE_FOE) < 2)
      escort(KIND_SPARROW, 2, 5650, 3900);
    if (mission.since == 400) say(HUD_WREN, "THEY ARE RUNNING WEST!\nCARRIERS ON THE BANK!");
    breach();
    if (mission.since > 370){
      carriers_beat();
      goal_count(0, caught);
      goal_count(1, nest_burnt > 0);
      if (!farewell && caught >= CARRIERS - ESCAPE_MOST && nest_burnt > 60){
        struct Shot s;
        fill_words((unsigned*)&s, 0, sizeof(struct Shot) / 4);
        shot_round(&s, M(HOLLOW_X), M(HOLLOW_Y), M(HOLLOW_FLOOR + 20), DEGREES(215), DEGREES(40), 250, 110, 230);
        scene_play(&s, 1, NULL);
        me.bird.climb = DEGREES(10);
        me.bird.bank = me.bird.turning = 0;
        farewell = 1;
        say_now(HUD_MAGPIE, "I TAKE IT BACK. PUT\nALL YOUR NESTS THERE.");
      }
      if (farewell && ++farewell > 200){
        if (!mission.bonus) mission.bonus = 1;       /* never seen */
        mission_won();
      }
    }
  }
  nest_beat();
  posts_beat();
  if (mission.phase < 3) vents_beat();
}

/* ---- What one sees of the ceiling ---- */

#define MESH 46                      /* metres between its knots */

/* Short lines of light where the eyes begin to see, the clearer the nearer we come to it from below. */
static void ceiling_draw(struct Frame* f){
  struct Bird* b = &me.bird;
  int above = b->above >> 16;
  if (above < 20 || above > 100) return;
  int thin = above < CEILING_M ? fx_max(0, 13 - (above - 20) / 2) : 0;
  int cx = ((b->x + BYDIR(M(150), fx_cos(b->yaw))) >> 16) / MESH, cy = ((b->y + BYDIR(M(150), fx_sin(b->yaw))) >> 16) / MESH;
  int a[3], c[3];
  for (int j = -3; j <= 3; ++j) for (int i = -3; i <= 3; ++i){
    int x = M((cx + i) * MESH), y = M((cy + j) * MESH);
    if (watched(x, y) == NONE) continue;
    int z = land_surface(x, y) + M(CEILING_M);
    if (!in_sight(f, x, y, z, M(12), NULL)) continue;
    a[0] = x - M(9);
    c[0] = x + M(9);
    a[1] = c[1] = y;
    a[2] = c[2] = z;
    struct Stroke* s = stroke_add(f, a, c, 95, 95, seen ? 0x44F : 0xF5B, STROKE_LIGHT);
    s->thin = (unsigned char)thin;
    a[0] = c[0] = x;
    a[1] = y - M(9);
    c[1] = y + M(9);
    s = stroke_add(f, a, c, 95, 95, seen ? 0x44F : 0xF5B, STROKE_LIGHT);
    s->thin = (unsigned char)thin;
  }
}

/* How high we are, beside the picture, and from where on it is too high. */
static void gauge_draw(struct Frame* f){
  int above = fx_clamp(me.bird.above >> 16, 0, 89);
  int x = 303, y = 54, high = 72;
  int limit = y + high - CEILING_M * high / 90, at = y + high - above * high / 90;
  hud_box(f, x - 3, y - 3, 16, high + 6, 0x321, 0);
  hud_box(f, x, y, 5, limit - y, seen && g_beats >> 2 & 1 ? 0xFFF : 0x32A, 0);
  hud_box(f, x, limit, 5, y + high - limit, 0x483, 0);
  hud_box(f, x - 1, at - 1, 12, 3, above >= CEILING_M ? 0x46F : above > 36 ? 0x4EF : 0xFFF, 0);
}

/* The look of each eye goes round; when it has us it holds us. */
static void looks_draw(struct Frame* f){
  int a[3], c[3];
  for (int i = 0; i < POSTS; ++i){
    if (post[i].eye == NONE) continue;
    int t = unit_target(post[i].eye);
    if (t == NONE) continue;
    struct Target* q = &g_target[t];
    if (us_far(q->x, q->y) > 1500) continue;
    a[0] = q->x;
    a[1] = q->y;
    a[2] = q->z + M(6);
    if (unit_alert(post[i].eye)){
      c[0] = me.bird.x;
      c[1] = me.bird.y;
      c[2] = me.bird.z;
      stroke_add(f, a, c, 160, 60, 0x64F, STROKE_LIGHT);
    } else {
      int yaw = g_ticks * 90 + i * 13000;
      c[0] = a[0] + BYDIR(M(420), fx_cos(yaw));
      c[1] = a[1] + BYDIR(M(420), fx_sin(yaw));
      c[2] = land_surface(c[0], c[1]) + M(CEILING_M + 8);
      struct Stroke* s = stroke_add(f, a, c, 120, 900, 0xC3A, STROKE_LIGHT);
      s->thin = 6;
    }
  }
}

/* The nest, the fountains, how far the eyes see, and over us the ceiling and its gauge while somebody could see us. */
void below_draw(struct Frame* f){
  nest_draw(f);
  if (mission.phase < 3) vents_draw(f);
  looks_draw(f);
  int sees = watched(me.bird.x, me.bird.y) != NONE;
  if (sees && !scene_runs() && !me.falling) ceiling_draw(f);
  if (sees && !scene_runs() && !mission.over && !me.leads && !me.falling) gauge_draw(f);
}
