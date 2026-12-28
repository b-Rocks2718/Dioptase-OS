/* Mission 5, FIVE TOWERS. Blooms come for the colony's towers: over the northern two, then from two sides at once, then low
 * through the lanes between them; at the end one that is as large as a tower itself and wants the middle one.
 *
 * Each tower is a target of ours that three bombs bring down; then it settles into a heap (sinking.c), and stays one.
 * As long as it stands it shoots by itself, and when the large flower opens within its reach it throws light into it:
 * whoever has kept all five has the shorter fight at the end. */
#include "mission.h"
#include "sea_run.h"
#include "fleet.h"
#include "lump.h"
#include "giant.h"
#include "spark.h"
#include "figures.h"
#include "plat.h"

#define TOWERS 5
#define MIDDLE 0                     /* the order is that of sinking.c */
#define FLOOR 268                    /* metres over the datum: the streets between them */
#define ROOF 440                     /* where their guns stand */
#define BOMB 40                      /* what a bomb takes */
#define TOWER_HULL (3 * BOMB)
#define TOWER_REACH 95
#define GUN_FAR 620
#define GUN_REST 150                 /* beats between two bursts of a tower */
#define GUN_FAST M(6)
#define LOST_MOST 3                  /* so many may not fall */

static short tower_x[TOWERS] = {4300, 4100, 4100, 4500, 4500};
static short tower_y[TOWERS] = {4000, 3800, 4200, 4200, 3800};
static int slot[TOWERS];             /* of the list of targets, NONE: it has fallen */
static int hull[TOWERS];             /* at the last checkpoint: a fall of ours does not mend a tower, nor hurt it again */
static int hit[TOWERS];              /* beats that its lamp still blinks */
static int fallen;

/* ---- The towers ---- */

/* How much of a tower stands, 0..TOWER_HULL. */
static int stands(int i){ return slot[i] == NONE ? 0 : g_target[slot[i]].hull; }

/* The tower nearest to a place that still stands, but not `other` if there is a second one. */
static int nearest(int x, int y, int other){
  int best = NONE, least = 1 << 30;
  for (int i = 0; i < TOWERS; ++i){
    if (!stands(i)) continue;
    int far = fx_near_hypot((x >> 16) - tower_x[i], (y >> 16) - tower_y[i]) + (i == other ? 4000 : 0);
    if (far < least){
      least = far;
      best = i;
    }
  }
  return best;
}

/* The towers that still stand, as targets for the Blooms that our own weapons do not see. What they have lost in an
 * earlier phase they keep. */
static void towers_place(void){
  for (int i = 0; i < TOWERS; ++i){
    slot[i] = NONE;
    hit[i] = 0;
    if (hull[i] <= 0) continue;
    int t = target_new(KIND_FRIEND, SIDE_US, i, TOWER_HULL, M(TOWER_REACH), 0);
    if (t == NONE) continue;
    slot[i] = t;
    g_target[t].hull = hull[i];
    g_target[t].x = M(tower_x[i]);
    g_target[t].y = M(tower_y[i]);
    g_target[t].z = M((FLOOR + ROOF) / 2);
    g_target[t].bits = TARGET_GROUND | TARGET_HIDDEN;
  }
}

/* A burst at the nearest of them. The rounds leave from the edge of the roof, or it would hit itself. */
static void tower_fires(int i){
  int beat = (mission.beats + i * 23) % GUN_REST;
  if (beat >= 25 || beat % 5) return;
  int x = M(tower_x[i]), y = M(tower_y[i]);
  int t = target_find(SIDE_FOE, x, y, M(ROOF), NULL, ANGLE_HALF, M(GUN_FAR));
  if (t == NONE || g_target[t].kind == KIND_MINE) return;
  int yaw = fx_atan2(g_target[t].y - y, g_target[t].x - x);
  int from[3], at[3];
  from[0] = x + BYDIR(M(70), fx_cos(yaw));
  from[1] = y + BYDIR(M(70), fx_sin(yaw));
  from[2] = M(ROOF);
  int time = shot_lead(from, NULL, GUN_FAST, t, at);
  if (!time) return;
  int miss = M(20);
  /* One throw of the dice after the other: arguments are worked out in any order. */
  for (int k = 0; k < 3; ++k) at[k] = (at[k] + spark_about(miss) - from[k]) / time;
  shot_new(SHOT_GUN, slot[i], from[0], from[1], from[2], at[0], at[1], at[2], NONE);
  spark_new(from[0], from[1], from[2], 0, 0, 0, 5, 1500, 0xFD8, SPARK_LIGHT);
}

/* What has hit them; one that has nothing left goes down. */
static void towers_stand(void){
  for (int i = 0; i < TOWERS; ++i){
    if (hit[i]) --hit[i];
    if (slot[i] == NONE) continue;
    struct Target* t = &g_target[slot[i]];
    if (t->flash == 7) hit[i] = 90;
    if (t->hull){
      tower_fires(i);
      continue;
    }
    target_gone(slot[i]);
    slot[i] = NONE;
    ++fallen;
    towers_fall(i);
    for (int k = 0; k < 5; ++k)
      fx_burst(BLAST_LARGE, t->x + spark_about(M(70)), t->y + spark_about(M(70)), M(ROOF - k * 34), 0, 0, 0);
    me.shake = fx_max(me.shake, 150);
    mission.bonus = -1;
    if (fallen >= LOST_MOST) mission_lost("THREE TOWERS LOST");
    else say_now(HUD_HERON, fallen == 1 ? "A TOWER IS DOWN.\nNOT ONE MORE, MARTIN." : "THE SECOND ONE. IF ANOTHER FALLS\nTHE CITY FALLS.");
  }
  towers_beat();
}

/* ---- The Blooms ---- */

#define BLOOMS 6
#define BLOOM_HULL 30                /* there are six at once: thinner ones than elsewhere */
#define HIGH 172                     /* over a tower's middle */
#define LOW 62                       /* over the streets */
struct Bloom {
  int who;                           /* its number with the flyers, NONE */
  int tower;                         /* which one it is after */
  int over;                          /* it has been over it */
  int lane;                          /* 0: it bombs from above; 1..: the lane it runs through */
  int rest;                          /* beats until it can drop again */
};
static struct Bloom bloom[BLOOMS];
static int down;

/* A Bloom that is on its way to a tower. */
static void bloom_new(int i, int x, int y, int z, int yaw, int tower){
  struct Bloom* b = &bloom[i];
  b->who = flyer_new(KIND_KETTLE, SIDE_FOE, x, y, z, DEGREES(yaw));
  b->tower = tower;
  b->over = b->lane = b->rest = 0;
  int t = flyer_target(b->who);
  if (t == NONE) return;
  g_target[t].bits |= TARGET_GOAL;
  g_target[t].hull = g_target[t].hull_most = BLOOM_HULL;
  flyer_order(b->who, ORDER_BOMB, slot[tower], HIGH);
}

/* A lane is a straight line between two rows of towers, and a wide way round outside. Four of them make a pinwheel. */
static void bloom_lane(int i, int lane, int late){
  static short lanes[4][10] = {
    {3560, 3460, 3860, 3760, 4490, 4390, 5150, 4900, 5250, 3600},
    {5040, 3460, 4740, 3760, 4110, 4390, 3450, 4900, 3350, 3600},
    {3560, 4540, 3860, 4240, 4490, 3610, 5100, 3050, 5300, 4500},
    {5040, 4540, 4740, 4240, 4110, 3610, 3500, 3050, 3300, 4500}};
  static short heights[5] = {360, FLOOR + LOW, FLOOR + LOW, 400, 430};
  int way[15];
  short* p = lanes[lane];
  for (int k = 0; k < 5; ++k){
    way[k * 3] = M(p[k * 2]);
    way[k * 3 + 1] = M(p[k * 2 + 1]);
    way[k * 3 + 2] = M(heights[k]);
  }
  struct Bloom* b = &bloom[i];
  int yaw = fx_atan2(p[3] - p[1], p[2] - p[0]);
  int x = p[0] - (late * fx_cos(yaw) >> 14), y = p[1] - (late * fx_sin(yaw) >> 14);
  b->who = flyer_new(KIND_KETTLE, SIDE_FOE, x, y, 390, yaw);
  b->tower = NONE;
  b->lane = lane + 1;
  b->over = b->rest = 0;
  int t = flyer_target(b->who);
  if (t == NONE) return;
  g_target[t].bits |= TARGET_GOAL;
  g_target[t].hull = g_target[t].hull_most = BLOOM_HULL;
  flyer_order(b->who, ORDER_ROUTE, air_route(way, 5), -5);
}

/* Those that bomb from above turn round once they are far enough past; those in the lanes let one go at the foot of every
 * tower that they pass. */
static void blooms_beat(void){
  for (int i = 0; i < BLOOMS; ++i){
    struct Bloom* b = &bloom[i];
    int t = b->who == NONE ? NONE : flyer_target(b->who);
    if (t == NONE) continue;
    struct Target* q = &g_target[t];
    if (b->rest) --b->rest;
    if (b->lane){
      int n = nearest(q->x, q->y, NONE);
      if (n == NONE || b->rest || q->z > M(FLOOR + 110) || fx_near_hypot(q->x - M(tower_x[n]), q->y - M(tower_y[n])) > M(155)) continue;
      int dx = M(tower_x[n]) - q->x, dy = M(tower_y[n]) - q->y;
      shot_new(SHOT_BOMB, t, q->x, q->y, q->z - M(8), dx / 80, dy / 80, 0, NONE);
      b->rest = g_skill < 110 ? 1100 : 560;
      continue;
    }
    int far = b->tower == NONE ? 0 : fx_near_hypot(q->x - M(tower_x[b->tower]), q->y - M(tower_y[b->tower]));
    if (far < M(170) || flyer_leaves(b->who)) b->over = 1;
    /* One that we have lost sight of turns at once, or it would be gone for good and never be counted. */
    if (b->over ? far > M(760) || us_far(q->x, q->y) > 1500 : b->tower == NONE || !stands(b->tower)){
      int n = nearest(q->x, q->y, b->tower);
      if (n == NONE) continue;
      b->tower = n;
      b->over = 0;
      flyer_order(b->who, ORDER_BOMB, slot[n], HIGH);
    }
  }
}

/* Some of a kind, free to hunt; metres over the datum, degrees. */
static void escort(int kind, int n, int x, int y, int z, int yaw){
  flyer_squad(kind, SIDE_FOE, n, x, y, z, DEGREES(yaw), ORDER_FREE, NONE, NULL);
}

/* ---- The large one ---- */

#define GREAT_SCALE 920              /* 3.6 times a Bloom */
#define GREAT_HULL 260
#define GREAT_HIGH 575               /* metres over the datum */
#define GREAT_PACE PER_BEAT(2150)
#define SHUT_BEATS 250
#define OPEN_BEATS 380
#define WARN_BEATS 60                /* it glows before it opens */
#define FALL_BEATS 190
/* The great Bloom of the last phase. */
struct Great {
  int slot;
  int x;                             /* 16.16 m */
  int y;
  int z;
  int beat;                          /* since it has opened or shut */
  int open;                          /* 0, 1 */
  int petals;                        /* 0..256: how far open one sees it */
  int opened;                        /* how often */
  int falls;                         /* beats since the last hit, 0: it flies */
  int spin;
};
static struct Great great;

/* A bomb of ours meets it in the air: into the open flower it does what it should, on the shut one it breaks it open. */
static int great_bombed(struct Lump* l){
  if (great.slot == NONE || great.falls || !lump_near(l, great.x, great.y, great.z, 62)) return 0;
  fx_burst(BLAST_LARGE, l->x, l->y, l->z, 0, 0, 0);
  me.shake = fx_max(me.shake, 110);
  audio_effect(SFX_BLAST_LARGE, 235);
  g_target[great.slot].bits &= ~TARGET_CLOSED;
  target_hurt(great.slot, great.open ? 45 : 25, TARGET_ME, HOW_BOMB);
  if (!great.open){
    great.open = 1;
    great.beat = 0;
    ++great.opened;
  }
  return 1;
}

/* It begins closed, and opens soon after we have seen it. */
static void great_new(int x, int y){
  great.x = M(x);
  great.y = M(y);
  great.z = M(GREAT_HIGH);
  great.beat = SHUT_BEATS - 100;
  great.open = great.petals = great.opened = great.falls = great.spin = 0;
  great.slot = target_new(KIND_KETTLE, SIDE_FOE, NONE, GREAT_HULL, M(56), 1500);
  if (great.slot == NONE) return;
  g_target[great.slot].bits |= TARGET_GOAL | TARGET_CLOSED;
  g_lump_hits = great_bombed;
}

/* A ring of plasma that grows towards us: one flies through it or round it. */
static void great_ring(void){
  int from[3], at[3];
  from[0] = great.x;
  from[1] = great.y;
  from[2] = great.z;
  int time = shot_lead(from, NULL, PER_BEAT(17000), TARGET_ME, at);
  if (!time || time > 420) return;
  int yaw = fx_atan2(at[1] - from[1], at[0] - from[0]);
  int spread = M(34);
  for (int k = 0; k < 8; ++k){
    int a = k * ANGLE_TURN / 8 + great.opened * 4096;
    int side = BYDIR(spread, fx_cos(a)), high = BYDIR(spread, fx_sin(a));
    shot_new(SHOT_GUN, great.slot, from[0], from[1], from[2], (at[0] - from[0] + BYDIR(side, fx_sin(yaw))) / time,
             (at[1] - from[1] - BYDIR(side, fx_cos(yaw))) / time, (at[2] - from[2] + high) / time, NONE);
  }
  audio_shot(SFX_FLAK, fx_near_hypot(great.x - me.bird.x, great.y - me.bird.y) >> 16, 0);
}

/* The towers in reach of it while it is open: how many. */
static int in_reach(void){
  int n = 0;
  for (int i = 0; i < TOWERS; ++i) if (stands(i) && fx_near_hypot(great.x - M(tower_x[i]), great.y - M(tower_y[i])) < M(900)) ++n;
  return n;
}

/* Its end: we look on, it sinks in fire, and where it lies the mission is won. */
static void great_falls(void){
  if (great.falls == 1){
    mission_clock(0, NULL);
    mission_bar(NULL, 0);
    struct Shot s;
    fill_words((unsigned*)&s, 0, sizeof(struct Shot) / 4);
    int yaw = fx_atan2(me.bird.y - great.y, me.bird.x - great.x);
    shot_round(&s, great.x, great.y, great.z, yaw, DEGREES(38), 330, 70, FALL_BEATS + 40);
    s.see1[2] = M(ROOF - 60);
    scene_play(&s, 1, NULL);
    /* We wait in the air meanwhile, and are not to dive into the ground once it is over. */
    me.bird.climb = DEGREES(10);
    me.bird.bank = me.bird.turning = 0;
    say_now(HUD_MAGPIE, "IT IS OPEN. IT IS VERY OPEN.");
  }
  ++great.falls;
  great.petals = fx_min(great.petals + 6, 256);
  great.spin += great.falls * 9;
  if (great.falls > 60) great.z -= PER_BEAT(33) * (great.falls - 60) * 4;
  if (great.falls % 13 == 0)
    fx_burst((great.falls % 2 ? BLAST_LARGE : BLAST_MEDIUM) | BLAST_THORN, great.x + spark_about(M(45)), great.y + spark_about(M(45)), great.z + spark_about(M(25)), 0, 0, 0);
  int floor = land_surface(great.x, great.y);
  if (great.falls > 60 && great.z < floor + M(20)){
    for (int k = 0; k < 6; ++k) fx_burst(BLAST_LARGE | BLAST_THORN, great.x + spark_about(M(60)), great.y + spark_about(M(60)), floor + M(8 + k * 9), 0, 0, 0);
    forge_bowl(great.x, great.y, 40, 15);
    audio_effect(SFX_BLAST_LARGE, 255);
    me.shake = 256;
    great.falls = 0;
    target_gone(great.slot);
    great.slot = NONE;
    if (!fallen) mission.bonus = 1;                /* all five stand */
    mission_won();
  }
}

/* It drifts to the middle tower. Closed nothing harms it; open it shoots, and can be hit. */
static void great_beat(void){
  if (great.slot == NONE) return;
  struct Target* t = &g_target[great.slot];
  if (great.falls){
    great_falls();
    return;
  }
  if (!t->hull){
    great.falls = 1;
    return;
  }
  int dx = M(tower_x[MIDDLE]) - great.x, dy = M(tower_y[MIDDLE]) - great.y;
  int far = fx_max(fx_hypot(dx, dy), 1), yaw = fx_atan2(dy, dx);
  t->vx = BYDIR(GREAT_PACE, fx_cos(yaw));
  t->vy = BYDIR(GREAT_PACE, fx_sin(yaw));
  if (far > M(8)){
    great.x += t->vx;
    great.y += t->vy;
  } else if (!mission.over){
    if (slot[MIDDLE] != NONE) towers_fall(MIDDLE);
    fx_burst(BLAST_LARGE | BLAST_THORN, great.x, great.y, M(ROOF), 0, 0, 0);
    mission_lost("THE MIDDLE TOWER IS LOST");
    return;
  }
  great.z = M(GREAT_HIGH) + (fx_sin(mission.since * 260) * 5 << 2);
  t->x = great.x;
  t->y = great.y;
  t->z = great.z;
  great.spin += great.open ? 60 : 130;
  great.petals = fx_toward(great.petals, great.open ? 256 : 0, great.open ? 14 : 8);
  mission_clock(fx_max(far / GREAT_PACE, 1), "ARRIVES");
  mission_bar(great.open ? "OPEN" : "SHUT", t->hull * 256 / GREAT_HULL);
  if (!great.open) mission_bar_shield();
  ++great.beat;
  int near = us_near(great.x, great.y, great.z);
  if (near < 48) me_hurt(great.x, great.y, great.z);
  if (!great.open){
    if (great.beat == SHUT_BEATS - WARN_BEATS) audio_effect(SFX_RATCHET, 220);
    if (great.beat < SHUT_BEATS) return;
    great.open = 1;
    great.beat = 0;
    ++great.opened;
    t->bits &= ~TARGET_CLOSED;
    if (great.opened == 1) say(HUD_HERON, "IT OPENS TO SHOOT.\nTHAT IS WHEN IT BLEEDS.");
    if (great.opened == 3) say(HUD_MAGPIE, "FROM ABOVE. A BOMB DOWN ITS THROAT.");
    return;
  }
  if (great.beat >= 50 && great.beat % 66 == 50) great_ring();
  if (great.beat == 90 && flyers_left(SIDE_FOE) < 3) escort(great.opened % 2 ? KIND_SPARROW : KIND_DART, great.opened % 2 ? 2 : 1, great.x >> 16, great.y >> 16, (great.z >> 16) - 60, yaw * 360 / 65536);
  if (great.beat > 40 && great.beat % 20 == 0) target_hurt(great.slot, in_reach(), NONE, HOW_RAY);
  if (great.beat < OPEN_BEATS) return;
  great.open = 0;
  great.beat = 0;
  t->bits |= TARGET_CLOSED;
}

/* The flower, its light, and what the towers throw into it. */
static void great_draw(struct Frame* f){
  if (great.slot == NONE) return;
  int far;
  if (!in_sight(f, great.x, great.y, great.z, M(110), &far)) return;
  int yaw = great.spin >> 1;
  int fig = figure_wave(FIG_KETTLE, KETTLE_FLY, 0);
  struct FigureDraw* d = figure_add(f, FIG_KETTLE, fig, great.x, great.y, great.z);
  d->scale = GREAT_SCALE;
  d->pose2 = (short)figure_wave(FIG_KETTLE, 3, 0);
  d->mix = (short)great.petals;
  d->lamps = KETTLE_LAMP_ENGINE_L | KETTLE_LAMP_ENGINE_R;
  figure_turn(d, yaw, great.falls ? fx_min(great.falls * 60, DEGREES(70)) : 0, 0);
  struct Target* t = &g_target[great.slot];
  if (t->flash){
    d->look = LOOK_TINTED;
    d->tint = 0xFFF;
    d->much = t->flash * 20;
  }
  int warns = !great.open && great.beat > SHUT_BEATS - WARN_BEATS;
  int light = warns ? great.beat % 16 * 12 : great.petals;
  if (light > 8){
    /* Whoever flies through it is not to be blinded. */
    int size = fx_min(7000 + light * 30, far >> 10);
    glow_add(f, great.x, great.y, great.z, size, warns ? 0xFEF : 0xF8E, GLOW_ROUND);
    glow_add(f, great.x, great.y, great.z, size >> 2, 0xFEF, GLOW_ROUND);
  }
  if (!great.open || great.beat < 40 || great.falls) return;
  int to[3], from[3];
  to[0] = great.x;
  to[1] = great.y;
  to[2] = great.z;
  for (int i = 0; i < TOWERS; ++i){
    if (!stands(i) || fx_near_hypot(great.x - M(tower_x[i]), great.y - M(tower_y[i])) >= M(900)) continue;
    from[0] = M(tower_x[i]);
    from[1] = M(tower_y[i]);
    from[2] = M(ROOF + 12);
    int thick = 260 + (fx_sin(g_beats * 5000 + i * 9000) >> 7);
    stroke_add(f, from, to, thick, thick * 2, 0x8FA, STROKE_LIGHT);
    glow_add(f, from[0], from[1], from[2], 2600, 0x9FB, GLOW_ROUND);
  }
}

/* ---- Its course ---- */

void five_open(void){
  mission.middle[0] = 4300;
  mission.middle[1] = 4000;
  mission.far = 2500;
  if (!mission.beats){
    towers_open();
    fallen = 0;
    for (int i = 0; i < TOWERS; ++i) hull[i] = TOWER_HULL;
  }
  towers_place();
  great.slot = NONE;
  great.falls = 0;
  for (int i = 0; i < BLOOMS; ++i) bloom[i].who = NONE;
  int wing = flyer_new(KIND_WING, SIDE_US, 4240, 3000, 440, DEGREES(90));
  if (wing != NONE){
    flyer_name(wing, NAME_MAGPIE);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
}

/* A checkpoint: what stands now stands again after a fall. */
static void phase_begins(void){
  down = 0;
  for (int i = 0; i < TOWERS; ++i) hull[i] = stands(i);
  for (int i = 0; i < BLOOMS; ++i) bloom[i].who = NONE;
}

/* Three waves of Blooms, from the north, from both sides, low between the towers; then the great one. */
void five_beat(void){
  if (AT(0)) phase_begins();
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(4300, 3000, 190, 90);
      goal_set(0, "BLOOMS", 3);
      bloom_new(0, 4300, 5300, 560, 270, 2);
      bloom_new(1, 4130, 5420, 575, 270, 2);
      bloom_new(2, 4480, 5420, 575, 270, 3);
      escort(KIND_SPARROW, 4, 4300, 4700, 520, 270);
      say(HUD_HERON, "BLOOMS FROM THE NORTH.\nTHEY WANT THE TOWERS.");
    }
    if (AT(10)) say(HUD_MAGPIE, "FIVE TOWERS. I HAVE COUNTED.\nLET US KEEP IT AT FIVE.");
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(4300, 3150, 200, 90);
      goal_set(0, "BLOOMS", 6);
      bloom_new(0, 2950, 3850, 550, 0, 1);
      bloom_new(1, 2850, 4100, 565, 0, 2);
      bloom_new(4, 2600, 3980, 580, 0, 0);
      escort(KIND_SPARROW, 2, 3350, 4000, 520, 0);
      mission_shout("WEST");
      say(HUD_HERON, "THREE MORE FROM THE WEST.");
    }
    if (AT(11)){
      bloom_new(2, 5850, 3850, 550, 180, 4);
      bloom_new(3, 5950, 4100, 565, 180, 3);
      bloom_new(5, 6200, 3980, 580, 180, 0);
      escort(KIND_DART, 2, 5700, 4000, 580, 180);
      mission_shout("AND EAST");
      say(HUD_MAGPIE, "AND THREE FROM THE EAST.\nI HATE PUNCTUAL PEOPLE.");
    }
  } else if (mission.phase == 2){
    if (AT(0)){
      mission_start(4300, 5000, 170, 270);
      goal_set(0, "BLOOMS", 5);
      mission_supply(4300, 5150, 190);
      bloom_lane(0, 0, 0);
      bloom_lane(1, 1, 60);
      bloom_lane(2, 2, 330);
      bloom_lane(3, 3, 390);
      bloom_lane(4, 0, 820);
      escort(KIND_SPARROW, 3, 4300, 3300, 420, 90);
      mission_shout("LOW");
      say(HUD_HERON, "THE NEXT ONES COME LOW.\nBETWEEN THE TOWERS. SO DO YOU.");
    }
  } else {
    if (AT(0)){
      mission_start(4300, 4900, 260, 270);
      goal_set(0, "THE GREAT BLOOM", 1);
      mission_supply(4300, 4000, 260);
      great_new(4300, 2150);
      say(HUD_HERON, "SOUTH. THAT IS NO BOMBER.\nTHAT IS A FLOWERBED.");
    }
    if (AT(9)) say(HUD_WREN, "IT WANTS THE MIDDLE TOWER!");
    great_beat();
  }
  towers_stand();
  blooms_beat();
  if (mission.phase > 2 || mission.over) return;
  down += fell(KIND_KETTLE);
  goal_count(0, down);
  if (goal_full(0)) mission_next();
}

/* The towers as they stand on the map, with what each has left. */
static void towers_draw(struct Frame* f){
  static short px[TOWERS] = {8, 0, 0, 16, 16};
  static short py[TOWERS] = {8, 16, 0, 0, 16};
  hud_box(f, 287, 54, 29, 29, 0x321, 0);
  for (int i = 0; i < TOWERS; ++i){
    int x = 291 + px[i], y = 57 + py[i], h = stands(i);
    int lit = h * 6 / TOWER_HULL;
    int colour = h > 2 * BOMB ? 0xFD8 : h > BOMB ? 0x4EF : 0x36F;
    if (hit[i] && hit[i] >> 3 & 1) colour = 0xFFF;
    hud_box(f, x, y, 5, 6, 0x654, h ? 0 : 8);
    if (h) hud_box(f, x, y + 6 - fx_max(lit, 1), 5, fx_max(lit, 1), colour, 0);
  }
}

/* The great Bloom, the signs of the towers, and a glow under a Bloom that is about to let go. */
void five_draw(struct Frame* f){
  great_draw(f);
  for (int i = 0; i < BLOOMS; ++i){
    int t = bloom[i].who == NONE || !bloom[i].lane ? NONE : flyer_target(bloom[i].who);
    if (t != NONE && bloom[i].rest > 520) glow_add(f, g_target[t].x, g_target[t].y, g_target[t].z - M(8), 3400, 0xFAF, GLOW_ROUND);
  }
  if (!scene_runs() && !mission.over && !me.leads && !me.falling) towers_draw(f);
}
