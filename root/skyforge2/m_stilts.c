/* Mission 11, STILTS. Seven natives of this world, two hundred metres high, walk to and fro with the surf and stab at whatever
 * glitters. The Thorn hide between their legs, and the Shards with them. Whoever throws a flare there wakes the walkers, and
 * they stab at the nearest thing that flies low: at a follower of ours, if he is nearer than we are.
 *
 * A stab is always announced: a shadow lies down on the water and a ring closes round it; then the lance comes. */
#include "mission.h"
#include "giant.h"
#include "spark.h"
#include "figures.h"

/* ---- The walkers ---- */

#define WALKERS 7
#define HIP 196                      /* metres over the ground */
#define WAVE 560                     /* beats from one wave to the next */
#define WARN 54                      /* beats of shadow before the lance */
#define LOCK 19                      /* so many before it the shadow stands still; for us it stands still sooner */
#define LOCK_US 30
#define HOLD 26                      /* beats that the lance stays down */
#define REST 80
#define REACH 21                     /* what it hits round its point */
#define REACH_US 14
#define HIGHEST 165                  /* metres over the ground up to which it hits */
#define LURED 330                    /* metres from a flare within which one of them wakes */
#define AWAKE 330                    /* beats */
struct Walker {
  int x;                             /* 16.16 m, between its feet */
  int y;
  int home;
  int stride;
  int beat;                          /* 0: walks; then of the stab */
  int rest;
  int awake;                         /* beats that it still looks for prey */
  int prey;                          /* a slot, NONE: only at a place */
  int at_x;                          /* where the lance goes */
  int at_y;
  int yaw;
  int shows;                         /* this stab is the one that shows us how it is done: it does not count */
};
static struct Walker walker[WALKERS];
static int home_x[WALKERS] = {2560, 2880, 3190, 3510, 3820, 4120, 4430};
static int stabbed;                  /* of theirs, in the whole mission */
static int flares;                   /* how many we had a beat ago */
static int lure[3];                  /* where the last one hangs, 16.16 m */
static int lure_beats;

/* All of them to their places in the surf, asleep. */
static void walkers_open(void){
  for (int k = 0; k < WALKERS; ++k){
    struct Walker* w = &walker[k];
    w->home = home_x[k];
    w->x = M(w->home);
    w->y = M(1390);
    w->stride = k * 13000;
    w->beat = w->awake = w->shows = 0;
    w->rest = 60 + k * 40;
    w->prey = NONE;
    w->yaw = DEGREES(270);
  }
  lure_beats = 0;
  flares = arms.flares;
}

/* Somebody low enough for the lance and near enough to this one: theirs before us, who are nearer. */
static int prey_of(struct Walker* w){
  int best = NONE, least = M(250);
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side != SIDE_FOE || t->bits & (TARGET_GROUND | TARGET_CLOSED) || t->kind == KIND_MINE) continue;
    if (t->z > land_surface(t->x, t->y) + M(HIGHEST - 12)) continue;
    int far = fx_near_hypot(t->x + t->vx * WARN - w->x, t->y + t->vy * WARN - w->y);
    if (far < least){
      least = far;
      best = i;
    }
  }
  return best;
}

/* It has chosen: whom, and the spot where that one is now. The needle comes WARN beats later, wherever they are by
 * then. */
static void stab(struct Walker* w, int prey, int x, int y){
  w->beat = 1;
  w->prey = prey;
  w->at_x = x;
  w->at_y = y;
}

/* The shadow goes ahead of its prey, to where that will be when the lance arrives. */
static void follow(struct Walker* w){
  if (w->prey == NONE) return;
  struct Target* t = &g_target[w->prey];
  if (!t->hull || w->beat > WARN - (w->prey == TARGET_ME ? LOCK_US : LOCK)) return;
  int left = WARN - w->beat;
  w->at_x = t->x + t->vx * left;
  w->at_y = t->y + t->vy * left;
}

/* The needle goes in: spray, and whatever of the Thorn or of us is near the spot and low enough is hit, shields or not.
 * */
static void strike(struct Walker* w){
  int z = land_surface(w->at_x, w->at_y), far = us_far(w->at_x, w->at_y);
  spark_burst(w->at_x, w->at_y, z + M(1), PER_BEAT(3600), 34, 70, 220, 0xFFE, SPARK_SPRAY);
  spark_burst(w->at_x, w->at_y, z + M(1), PER_BEAT(1500), 10, 80, 1200, 0xFFD, SPARK_PUFF);
  audio_shot(SFX_DROP_WATER, far, 0);
  audio_shot(SFX_WALL_CRASH, far, 0);
  if (far < 160) me.shake = fx_max(me.shake, 200 - far);
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side != SIDE_FOE || t->z > z + M(HIGHEST)) continue;
    if (fx_near_hypot(t->x - w->at_x, t->y - w->at_y) > M(REACH) + t->reach / 2) continue;
    int bits = t->bits;
    t->bits &= ~TARGET_CLOSED;
    int dead = target_hurt(i, 46, TARGET_ME, HOW_RAY);
    t->bits = (unsigned short)bits;
    fx_burst(BLAST_LARGE | BLAST_THORN, t->x, t->y, t->z, 0, 0, 0);
    mission_points(dead ? 300 : 150, "STABBED");
    if (w->shows){
      w->shows = 0;
      continue;
    }
    dare_count(++stabbed, 3);
    if (stabbed == 3){
      mission.bonus = 1;
      mission_shout("THREE STABBED");
    }
  }
  if (!me.falling && far < REACH_US && me.bird.z < z + M(HIGHEST)) me_hurt(w->at_x, w->at_y, me.bird.z);
}

/* The place of a joint of a leg: side -1, 1; joint 0 the hip, 1 the knee, 2 the foot. */
static void joint(struct Walker* w, int side, int which, int* at){
  int step = fx_sin(w->stride + (side > 0 ? ANGLE_HALF : 0)), walks = !w->beat;
  int c = fx_cos(w->yaw), s = fx_sin(w->yaw), aside = M(which ? 26 : 17) * side;
  int along = which == 2 ? (walks ? BYDIR(M(34), step) : M(6) * side) : which == 1 ? -M(24) + (walks ? BYDIR(M(20), step) : 0) : 0;
  at[0] = w->x + BYDIR(along, c) - BYDIR(aside, s);
  at[1] = w->y + BYDIR(along, s) + BYDIR(aside, c);
  int ground = land_ground(w->x, w->y), dip = w->beat > WARN ? 26 : w->beat ? 26 * w->beat / WARN : 0;
  int lift = walks && which == 2 ? fx_max(0, BYDIR(M(26), fx_cos(w->stride + (side > 0 ? ANGLE_HALF : 0)))) : 0;
  at[2] = which == 0 ? ground + M(HIP - dip) : which == 1 ? ground + M(102 - dip / 2) + lift / 2 : land_ground(at[0], at[1]) + lift;
}

static int leg_rest;                 /* beats until one can hurt us again */

/* Whoever flies into a leg has seen it for two hundred metres. */
static void legs_hit(struct Walker* w){
  struct Bird* b = &me.bird;
  if (us_far(w->x, w->y) > 90 || b->rolling) return;
  for (int side = -1; side <= 1; side += 2) for (int j = 0; j < 2; ++j){
    int a[3], c[3];
    joint(w, side, j, a);
    joint(w, side, j + 1, c);
    if (b->z > a[2] || b->z < c[2] || a[2] - c[2] < M(5)) continue;
    int k = fx_muldiv(a[2] - b->z, 256, a[2] - c[2]);
    int x = a[0] + (c[0] - a[0]) / 256 * k, y = a[1] + (c[1] - a[1]) / 256 * k;
    if (fx_near_hypot(b->x - x, b->y - y) >= M(9) || leg_rest) continue;
    leg_rest = 60;
    int away = fx_atan2(b->y - y, b->x - x);
    target_hurt(TARGET_ME, 18, NONE, HOW_RAM);
    me_push(BYDIR(PER_BEAT(3600), fx_cos(away)), BYDIR(PER_BEAT(3600), fx_sin(away)), 0);
    audio_effect(SFX_WALL_CRASH, 220);
  }
}

/* The ring under us is hard to see from behind us. If the lance will come down where we shall be, that is said like a seeker's
 * coming, for a roll helps against it as well. */
static void warn(struct Walker* w){
  struct Bird* b = &me.bird;
  int left = WARN - w->beat;
  if (left > 44 || me.falling || b->above > M(HIGHEST)) return;
  int x = b->x + BYDIR(b->speed, b->nose_x) * left, y = b->y + BYDIR(b->speed, b->nose_y) * left;
  if (fx_near_hypot(x - w->at_x, y - w->at_y) < M(REACH_US + 12)) arms.warned = left;
}

/* A beat of all walkers: they go up and down the beach with the waves, a flare wakes those near it, and whoever is
 * awake or has somebody below stabs. */
static void walkers_beat(void){
  int ph = mission.beats % WAVE;
  int wash = ph < 250 ? M(1470) - M(230) / 250 * ph : M(1240) + M(230) / 310 * (ph - 250);
  /* A flare of ours wakes those near it. */
  if (arms.flares < flares){
    lure[0] = me.bird.x;
    lure[1] = me.bird.y;
    lure[2] = me.bird.z;
    lure_beats = AWAKE;
    for (int k = 0; k < WALKERS; ++k) if (us_far(walker[k].x, walker[k].y) < LURED){
      walker[k].awake = AWAKE;
      walker[k].rest = 0;
    }
  }
  flares = arms.flares;
  if (lure_beats){
    --lure_beats;
    lure[2] = fx_max(lure[2] - PER_BEAT(700), land_surface(lure[0], lure[1]) + M(3));
    if (lure_beats % 3 == 0) spark_new(lure[0], lure[1], lure[2], spark_about(1500), spark_about(1500), 1500, 46, 260, 0x9EF, SPARK_LIGHT);
  }
  if (leg_rest) --leg_rest;
  int nearest = 2000;
  for (int k = 0; k < WALKERS; ++k){
    struct Walker* w = &walker[k];
    int far = us_far(w->x, w->y);
    nearest = fx_min(nearest, far);
    legs_hit(w);
    if (w->awake) --w->awake;
    if (w->beat){
      follow(w);
      int to = fx_atan2(w->at_y - w->y, w->at_x - w->x);
      w->yaw = (w->yaw + fx_clamp(fx_turn(w->yaw, to), -500, 500)) & ANGLE_MASK;
      if (++w->beat == WARN) strike(w);
      if (w->beat < WARN) warn(w);
      if (w->beat > WARN + HOLD){
        w->beat = 0;
        w->rest = w->awake ? 34 : REST;
      }
      continue;
    }
    /* With the waves, each a little on its own. */
    int gx = M(w->home) + BYDIR(M(46), fx_cos(g_ticks * 40 + k * 13000)), gy = wash + BYDIR(M(40), fx_sin(k * 17000));
    int dx = gx - w->x, dy = gy - w->y, way = fx_hypot(dx, dy);
    if (way > M(5)){
      int speed = PER_BEAT(2600);
      w->x += fx_muldiv(dx, speed, way);
      w->y += fx_muldiv(dy, speed, way);
      w->stride += 620;
      w->yaw = (w->yaw + fx_clamp(fx_turn(w->yaw, fx_atan2(dy, dx)), -340, 340)) & ANGLE_MASK;
      if ((w->stride & 32767) < 620 && far < 550) audio_effect(SFX_RUNNER_STEP, 150 - far / 5);
    }
    if (w->rest){
      --w->rest;
      continue;
    }
    if (w->awake){
      int prey = prey_of(w);
      if (prey != NONE) stab(w, prey, g_target[prey].x, g_target[prey].y);
      else if (lure_beats > 40 && fx_near_hypot(lure[0] - w->x, lure[1] - w->y) < M(LURED)) {
        int x = lure[0] + spark_about(M(20)), y = lure[1] + spark_about(M(20));
        stab(w, NONE, x, y);
      }
      else w->rest = 12;
      continue;
    }
    /* We glitter ourselves when we hurry past them low. */
    if (far < 170 && me.bird.pushing && me.bird.above < M(110) && !me.falling && mission_runs()){
      static int told;
      if (!told && !radio_busy()){
        say(HUD_WREN, "YOUR BOOST GLITTERS, TOO!");
        told = 1;
      }
      stab(w, TARGET_ME, me.bird.x, me.bird.y);
    }
    else if (ph > 60 && ph < 230 && fx_random(&g_seed, 90) == 0) stab(w, NONE, w->x + BYDIR(M(52), fx_cos(w->yaw)), w->y + BYDIR(M(52), fx_sin(w->yaw)));
  }
  audio_hum(HUM_RUNNERS, nearest < 750 ? 220 - nearest * 220 / 750 : 0);
}

/* A segment of a leg, or the lance, from a to b. */
static void limb(struct Frame* f, int fig, int* a, int* b){
  int dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2], far = fx_max(fx_hypot3(dx, dy, dz), M(1));
  struct FigureDraw* d = figure_add(f, fig, 0, a[0], a[1], a[2]);
  /* It hangs along -z: that way goes from a to b. */
  int k = fx_div(DIR_ONE, far);
  int ux = -FXMUL(dx, k), uy = -FXMUL(dy, k), uz = -FXMUL(dz, k);
  int flat = fx_max(fx_hypot(uz << 8, uy << 8) >> 8, 1);
  int rx = 0, ry = uz * DIR_ONE / flat, rz = -uy * DIR_ONE / flat;
  d->up[0] = (short)ux;
  d->up[1] = (short)uy;
  d->up[2] = (short)uz;
  d->right[0] = (short)rx;
  d->right[1] = (short)-ry;
  d->right[2] = (short)-rz;
  d->ahead[0] = (short)((ry * uz - rz * uy) >> 14);
  d->ahead[1] = (short)((rz * ux - rx * uz) >> 14);
  d->ahead[2] = (short)((rx * uy - ry * ux) >> 14);
  d->scale = (short)(far / (M(100) >> 8));
  d->casts = 0;
}

/* For the test pilot: metres to the nearest of them. */
int stilts_near(void){
  int least = 9999;
  for (int k = 0; k < WALKERS; ++k) least = fx_min(least, us_far(walker[k].x, walker[k].y));
  return least;
}

/* Body, two legs of two pieces, and while it stabs the ring on the water and the needle. */
static void walkers_draw(struct Frame* f){
  for (int k = 0; k < WALKERS; ++k){
    struct Walker* w = &walker[k];
    int ground = land_ground(w->x, w->y), far;
    if (!in_sight(f, w->x, w->y, ground + M(100), M(170), &far) || far > M(2300)) continue;
    int a[3], c[3], dip = w->beat > WARN ? 26 : w->beat ? 26 * w->beat / WARN : 0;
    for (int side = -1; side <= 1; side += 2) for (int j = 0; j < 2; ++j){
      joint(w, side, j, a);
      joint(w, side, j + 1, c);
      limb(f, FIG_STILT_LEG, a, c);
    }
    int z = ground + M(HIP - dip) + M(6);
    struct FigureDraw* d = figure_add(f, FIG_STILT_BODY, figure_wave(FIG_STILT_BODY, STILT_BODY_RUN, w->stride >> 14 & 3), w->x, w->y, z);
    d->pose2 = (short)(w->beat ? figure_first(FIG_STILT_BODY, STILT_BODY_STAB) : figure_wave(FIG_STILT_BODY, STILT_BODY_RUN, (w->stride >> 14 & 3) + 1));
    d->mix = (short)(w->beat ? fx_min(w->beat * 8, 256) : (w->stride & 16383) >> 6);
    figure_turn(d, w->yaw, 0, 0);
    if (w->beat || w->awake) d->lamps = STILT_BODY_LAMP_EYE;
    int sea = land_surface(w->x, w->y);
    glow_add(f, w->x, w->y, sea + CM(60), 5200, 0x443, GLOW_PUFF);
    if (!w->beat) continue;
    /* The mouth, and what comes out of it. */
    int floor = land_surface(w->at_x, w->at_y);
    a[0] = w->x + BYDIR(M(38), fx_cos(w->yaw));
    a[1] = w->y + BYDIR(M(38), fx_sin(w->yaw));
    a[2] = z - M(10);
    c[0] = w->at_x;
    c[1] = w->at_y;
    if (w->beat < WARN){
      int ring = 1500 + (WARN - w->beat) * 150;
      glow_add(f, w->at_x, w->at_y, floor + CM(60), 5200, 0x221, GLOW_PUFF);
      glow_add(f, w->at_x, w->at_y, floor + M(2), ring, w->prey == TARGET_ME ? 0x46F : 0x6DF, GLOW_RING);
      c[2] = a[2] - M(24) - (w->beat > WARN - 6 ? (w->beat - WARN + 6) * M(14) : 0);
      c[0] = a[0] + (w->at_x - a[0]) / 5;
      c[1] = a[1] + (w->at_y - a[1]) / 5;
    } else c[2] = floor - M(2);
    limb(f, FIG_STILT_NEEDLE, a, c);
    if (w->beat >= WARN && w->beat < WARN + 8) stroke_add(f, a, c, 1500, 600, 0xBEF, STROKE_LIGHT);
  }
}

/* ---- The Shards ---- */

#define SPARE 30                     /* of its hull it takes home */
#define HIDES 560                    /* beats between the legs, */
#define HUNTS 760                    /* and after us, by turns */
static int shard[2];
static int gone[2];                  /* it has had enough */
static int shard_beat[2];

/* One of the two Shards, with `hull` that can be shot away and some to spare. */
static void shard_new(int i, int x, int y, int hull){
  shard[i] = flyer_new(KIND_ACE, SIDE_FOE, x, y, 262, DEGREES(270));
  int t = flyer_target(shard[i]);
  if (t == NONE) return;
  flyer_name(shard[i], i ? NAME_CRANK : NAME_COG);
  g_target[t].hull = g_target[t].hull_most = hull + SPARE;
  g_target[t].bits |= TARGET_GOAL | TARGET_FOCUS;
  g_target[t].worth = 600;
  shard_beat[i] = i * 380;
  gone[i] = 0;
}

/* In and out between the walkers, low over the surf. */
static void hide(int i){
  int way[18];
  for (int k = 0; k < 6; ++k){
    int n = i ? 5 - k : k;
    way[k * 3] = M(home_x[n] + 156);
    way[k * 3 + 1] = M(k & 1 ? 1500 : 1230);
    way[k * 3 + 2] = M(268);
  }
  int route = air_route(way, 6);
  if (route != NONE) flyer_order(shard[i], ORDER_ROUTE, route, -6);
}

/* What is left of a Shard over its reserve goes to the bar; at the end of it, it draws off. */
static void shards_beat(void){
  int left = 0, most = 0;
  for (int i = 0; i < 2; ++i){
    if (gone[i] || shard[i] == NONE) continue;
    int t = flyer_target(shard[i]);
    if (t == NONE || g_target[t].hull <= SPARE){
      gone[i] = 1;
      if (t != NONE){
        struct Target* q = &g_target[t];
        fx_burst(BLAST_LARGE | BLAST_THORN, q->x, q->y, q->z, q->vx, q->vy, q->vz);
        q->bits |= TARGET_CLOSED;
        q->bits &= ~(TARGET_GOAL | TARGET_FOCUS | TARGET_LOCKS);
        flyer_order(shard[i], ORDER_LEAVE, NONE, 0);
        flyer_speed(shard[i], 150);
      }
      mission_points(800, "DRIVEN OFF");
      say_now(i ? HUD_SHARD_B : HUD_SHARD_A, i ? "THE SEA KEEPS WHAT IT CUTS." : "ONE EDGE IS DULL.\nTHE OTHER IS NOT.");
      continue;
    }
    left += g_target[t].hull - SPARE;
    most += g_target[t].hull_most - SPARE;
    int n = shard_beat[i]++ % (HIDES + HUNTS);
    if (n == 0) hide(i);
    if (n == HIDES) flyer_order(shard[i], ORDER_FREE, NONE, 0);
  }
  if (most) mission_bar(mission.phase == 1 ? "SHARD A" : "THE SHARDS", left * 256 / most);
  else mission_bar(NULL, 0);
}

/* ---- Its course ---- */

static int down;
static int more;                     /* the second squad has come */

static void stand(void){
  if (!mission.phase) mission_start(4780, 1560, 120, 188);
  else if (mission.phase == 1) mission_start(4600, 1700, 130, 200);
  else if (mission.phase == 2) mission_start(2700, 1650, 140, 350);
  else mission_start(2500, 1750, 130, 340);
}

/* Called for every phase that is begun, so it leaves the count of the stabbed alone except at the very start. */
void stilts_open(void){
  mission.middle[0] = 3550;
  mission.middle[1] = 1450;
  mission.far = 2000;
  if (!mission.beats) stabbed = 0;
  shard[0] = shard[1] = NONE;
  gone[0] = gone[1] = 0;
  walkers_open();
  stand();
}

/* Some Thorn craft, all of a kind, free to hunt; metres over the ground, degrees. */
static void squad(int kind, int n, int x, int y, int above, int yaw){
  flyer_squad(kind, SIDE_FOE, n, x, y, mission_over(x, y, above), DEGREES(yaw), ORDER_FREE, NONE, NULL);
}

/* From one of the natives to the next, as low as a flower goes. */
static void bloom(int k){
  static int over[3] = {0, 3, 0};
  int who = flyer_new(KIND_KETTLE, SIDE_FOE, 5250 + k * 110, 1300 + k * 130, 372 + k * 12, DEGREES(180));
  int slot = flyer_target(who);
  if (slot == NONE) return;
  g_target[slot].bits |= TARGET_GOAL;
  g_target[slot].hull = g_target[slot].hull_most = 42;
  int way[9];
  over[0] = 6 - k;
  for (int j = 0; j < 3; ++j){
    way[j * 3] = M(home_x[over[j]] + 70);
    way[j * 3 + 1] = M(1300 + (j & 1) * 160);
    way[j * 3 + 2] = M(336 + k * 10);
  }
  flyer_order(who, ORDER_ROUTE, air_route(way, 3), -3);
}

/* First the Thornlings between the legs, then the Shards. */
void stilts_beat(void){
  if (AT(0)){
    stand();
    down = more = 0;
  }
  walkers_beat();
  if (mission.phase == 0){
    static int first;
    if (AT(0)){
      goal_set(0, "THORNLINGS", 10);
      squad(KIND_SPARROW, 5, 3700, 1400, 90, 0);
      /* One of them is to show what the natives do: it flies right between the legs of the first. */
      first = flyer_new(KIND_SPARROW, SIDE_FOE, 4560, 1720, 250, DEGREES(255));
      int way[6];
      way[0] = M(4430);
      way[1] = M(1420);
      way[2] = M(236);
      way[3] = M(4300);
      way[4] = M(1100);
      way[5] = M(260);
      flyer_order(first, ORDER_ROUTE, air_route(way, 2), 2);
      say(HUD_HERON, "THORN IN THE SURF.\nTHEY HIDE BETWEEN THE NATIVES.");
    }
    int t = first == NONE ? NONE : flyer_target(first);
    if (t != NONE && g_target[t].y < M(1610) && !walker[6].beat && mission.since < 600){
      stab(&walker[6], t, g_target[t].x, g_target[t].y);
      walker[6].shows = 1;
      first = NONE;
    }
    if (AT(7)) say(HUD_MAGPIE, "THEY STAB AT WHATEVER GLITTERS.\nFLARES GLITTER, MARTIN.");
    down += fell(KIND_SPARROW);
    goal_mark(KIND_SPARROW, 1);
    if (down >= 4 && !more){
      more = 1;
      squad(KIND_SPARROW, 4, me.bird.x < M(3500) ? 4500 : 2600, 1900, 180, me.bird.x < M(3500) ? 200 : 340);
      say(HUD_WREN, "MORE OF THEM FROM THE BEACH!");
    }
    goal_count(0, down);
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      goal_set(0, "SHARD A", 1);
      mission_supply(2700, 1950, 150);
      shard_new(0, 3300, 1950, 190);
      hide(0);
      if (g_skill > 160) squad(KIND_DART, 1, 2900, 1700, 200, 0);
      say(HUD_SHARD_A, "WE SEE A SMALL BRIGHT THING.");
      say(HUD_SHARD_B, "BRIGHT THINGS BREAK.");
    }
    if (AT(14)) say(HUD_HERON, "TWO VOICES, ONE SHIP. WHERE\nIS THE OTHER HALF?");
    if (AT(24) && flyers_left(SIDE_FOE) < 4) squad(KIND_SPARROW, 3, 4500, 1900, 160, 200);
    shards_beat();
    goal_count(0, gone[0]);
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 2){
    if (AT(0)){
      goal_set(0, "BLOOMS", 5);
      for (int k = 0; k < 3; ++k) bloom(k);
      if (g_skill > 160) squad(KIND_DART, 1, 5000, 1700, 230, 190);
      mission_supply(3400, 2000, 160);
      say(HUD_HERON, "BLOOMS. THEY ARE AFTER THE\nNATIVES. THAT I DO NOT LIKE.");
    }
    /* They let one go now and then as long as they are over the herd. */
    for (int i = 1; i < TARGETS; ++i){
      struct Target* q = &g_target[i];
      if (q->hull && q->kind == KIND_KETTLE && (mission.since + i * 50) % 190 == 0 && q->x < M(4700))
        shot_new(SHOT_BOMB, i, q->x, q->y, q->z - M(8), q->vx, q->vy, 0, NONE);
    }
    down += fell(KIND_KETTLE);
    /* The last two come when one of the first is down. */
    if (down && !more){
      more = 1;
      bloom(3);
      bloom(4);
      mission_supply(3400, 2000, 160);
    }
    goal_count(0, down);
    if (goal_full(0)) mission_next();
  } else {
    if (AT(0)){
      goal_set(0, "BOTH SHARDS", 2);
      shard_new(0, 4300, 1950, 170);
      shard_new(1, 4400, 1050, 170);
      hide(0);
      hide(1);
      squad(KIND_SPARROW, g_skill < 160 ? 1 : 2, 3900, 1700, 170, 180);
      mission_supply(3400, 1950, 170);
      mission_shout("BOTH OF THEM");
      say(HUD_SHARD_B, "HERE IS THE OTHER HALF.");
    }
    if (AT(9)) say(HUD_WREN, "THEY FOLLOW YOU EVERYWHERE.\nEVEN BETWEEN THE LEGS!");
    if (AT(30) && flyers_left(SIDE_FOE) < 5 && g_skill > 160) squad(KIND_DART, 1, 2600, 1900, 200, 0);
    shards_beat();
    goal_count(0, gone[0] + gone[1]);
    if (goal_full(0)){
      say(HUD_HERON, "THEY WILL BE BACK. THAT KIND IS.");
      mission_won();
    }
  }
}

/* The Shards are flyers and drawn with them. */
void stilts_draw(struct Frame* f){ walkers_draw(f); }
