/* Mission 17, HIVE WEATHER: three-sided air battle over the Cryo Spires coolant basin.
 * Wild Hive Drones (SIDE_WILD) erupt from the stirred coolant pool and attack whoever is
 * nearest — both Martin and the Thorn.
 *
 *   Phase 0: Destroy 3 Thorn extractors around the basin rim and their Thornling patrol;
 *            skimming the pool or breaking extractors stirs up the wild drone hive.
 *   Phase 1: Intercept two staggered Bloom bomber flights and Thornling escorts over the
 *            pool; dragging Thorn craft across the hive lets wild drones thin them out.
 *   Phase 2: Six shielded tankers run with the coolant. The whole hive has risen in one column that follows
 *            the glow of our engines: lead it over them. No gun of ours gets through the shields.
 *   Phase 3: Break 2 heavy Thorn syphons on the rim and clear the final Thorn air waves.
 *   Bonus:   10 Thorn craft brought down by wild Hive Drones. */
#include "mission.h"
#include "land_load.h"
#include "spark.h"
#include "lump.h"
#include "figures.h"

#define POOL_X 1810
#define POOL_Y 7660
#define POOL_Z 408
#define POOL_R 115
#define WILD_CAP 5                   /* concurrent wild drones so air stays readable */
#define BONUS_HIVE_KILLS 10

static int goal_ground[4];           /* unit indices for current phase's ground objectives */
static int n_ground;
static int wild_ids[WILD_CAP];       /* flyer indices of active wild drones */
static int n_wild;
static int ground_need;
static int air_need;
static int bloom_need;
static int ground_down;
static int air_down;
static int bloom_down;
static int wave2_sent;               /* 1 once staggered reinforcement wave has entered */
static int wild_kills;               /* Thorn targets brought down by SIDE_WILD drones */
static int stir_cd;                  /* cooldown between skimmer-triggered hive surges */
static int wild_shake_cd;            /* beats wild drones stay off a rolling/boosting player */
static int stirred_once;             /* 1 once radio acknowledged the stirred hive */
static int ending;                   /* 1 during victory scene */

/* ---- The storm: the hive as one whirling column ---- */

#define STORM_HIGH 300               /* metres */
#define STORM_PACE PER_BEAT(4900)
#define STORM_SEES 900               /* metres: farther off it forgets us and goes home */
#define STORM_EATS 52                /* metres round its middle */
#define TANKERS 6
#define TANKERS_LOST 3               /* so many may not get away */
struct Storm {
  int on;
  int x;                             /* 16.16 m, its foot */
  int y;
  int vx;
  int vy;
  int age;
  int bite;                          /* beats until it bites us again */
};
static struct Storm storm;
static int tanker[TANKERS];          /* units, NONE: gone */
static int tankers_eaten;            /* these two are kept across a fall */
static int tankers_away;

/* A Thorn craft or tanker goes to the hive's account. */
static void hive_credit(void){
  dare_count(++wild_kills, BONUS_HIVE_KILLS);
  mission_points(140, "HIVE KILL");
  if (wild_kills == BONUS_HIVE_KILLS && mission.bonus == 0){
    mission.bonus = 1;
    mission_points(800, "HIVE WEATHER");
    say_now(HUD_MAGPIE, "TEN DOWN TO THE HIVE.\nTHAT IS HOW YOU USE THE WEATHER.");
  }
}

/* For the test pilot, who cannot see it: its foot, 16.16 m. 0: there is none. */
int wasp_storm(int* at){
  at[0] = storm.x;
  at[1] = storm.y;
  return storm.on;
}

/* The hive comes up out of the pool as one column. */
static void storm_rises(void){
  storm.on = 1;
  storm.x = M(POOL_X);
  storm.y = M(POOL_Y);
  storm.vx = storm.vy = storm.age = storm.bite = 0;
}

/* It runs after the brightest thing it can see, which is us, with the weight of ten thousand drones: it is slower than we
 * are and swings out in bends. Whatever of the Thorn it touches is gone. */
static void storm_beat(void){
  if (!storm.on) return;
  struct Bird* b = &me.bird;
  ++storm.age;
  if (storm.bite) --storm.bite;
  int dx = b->x - storm.x, dy = b->y - storm.y, far = fx_hypot(dx, dy);
  if (far > M(STORM_SEES) || me.falling){
    dx = M(POOL_X) - storm.x;
    dy = M(POOL_Y) - storm.y;
  }
  int way = fx_max(fx_hypot(dx, dy), M(1));
  int pace = fx_min(STORM_PACE, storm.age * 300);
  storm.vx += (fx_muldiv(dx, pace, way) - storm.vx) / 40;
  storm.vy += (fx_muldiv(dy, pace, way) - storm.vy) / 40;
  storm.x += storm.vx;
  storm.y += storm.vy;
  int floor = land_surface(storm.x, storm.y);
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side != SIDE_FOE || t->z > floor + M(STORM_HIGH) || fx_near_hypot(t->x - storm.x, t->y - storm.y) > M(STORM_EATS)) continue;
    t->bits &= ~TARGET_CLOSED;
    if (target_hurt(i, t->hull, TARGET_ME, HOW_RAY)) hive_credit();
    fx_burst(BLAST_LARGE | BLAST_THORN, t->x, t->y, t->z, 0, 0, 0);
    audio_effect(SFX_WARN_QUEEN, 200);
  }
  if (far < M(44) && b->z < floor + M(STORM_HIGH) && !storm.bite && !b->rolling && !me.falling){
    storm.bite = 24;
    target_hurt(TARGET_ME, 9, NONE, HOW_RAM);
    me.shake = fx_max(me.shake, 120);
  }
  if (g_ticks % 2 == 0){
    int a = spark_random(65536);
    spark_new(storm.x + BYDIR(M(34), fx_cos(a)), storm.y + BYDIR(M(34), fx_sin(a)), floor + M(1), -BYDIR(PER_BEAT(2500), fx_sin(a)), BYDIR(PER_BEAT(2500), fx_cos(a)), PER_BEAT(1700), 60, 900, 0xFFE, SPARK_PUFF);
  }
}

/* A cloud of drones that goes round and round, wider towards the top, in three streams with ragged edges, and snow at its foot.
 * Each speck has its own height, distance and haste from its number, so that nothing has to be remembered. */
#define SPECKS 230
static void storm_draw(struct Frame* f){
  if (!storm.on) return;
  int floor = land_surface(storm.x, storm.y), up = fx_min(storm.age * 3, STORM_HIGH), far;
  if (!in_sight(f, storm.x, storm.y, floor + M(150), M(200), &far)) return;
  int size = 260 + fx_min(far >> 16, 900) / 2;
  for (int k = 0; k < SPECKS; ++k){
    int own = k * 7919 & 1023, climbs = (own * 5 + g_ticks * (1 + (k & 3))) % 1024;
    int z = climbs * up >> 10, wide = 10 + (z * 50 >> 8) + (own & 15);
    int turn = k % 3 * 21845 + z * 170 - g_ticks * (1700 - wide * 9) + (own << 4);
    int sway = BYDIR(M(z) / 9, fx_sin(g_ticks * 230 + z * 90));
    int x = storm.x + BYDIR(M(wide), fx_cos(turn)) + sway, y = storm.y + BYDIR(M(wide), fx_sin(turn)) + sway / 2;
    if (k % 19 == 0 && far < M(800)){
      struct FigureDraw* d = figure_add(f, FIG_STRIPED, figure_wave(FIG_STRIPED, 0, g_ticks / 2 + k), x, y, floor + M(z));
      figure_turn(d, turn - ANGLE_QUARTER, 0, -DEGREES(30));
      d->scale = 230;
      d->casts = 0;
    } else glow_add(f, x, y, floor + M(z), size + (own & 63), k % 5 == 0 ? 0x4DF : k & 1 ? 0x125 : 0x238, k % 5 == 0 ? GLOW_SPARK : GLOW_GRAIN);
  }
  /* So far it reaches. */
  ring_draw(f, storm.x, storm.y, 0, STORM_EATS, 0x27F, STROKE_COVERS);
  /* A thin haze holds them together. */
  for (int k = 0; k < 7; ++k){
    int z = up * k / 7;
    glow_add(f, storm.x + BYDIR(M(z) / 9, fx_sin(g_ticks * 230 + z * 90)), storm.y, floor + M(z + 14), 4600 + z * 34, 0x348, GLOW_PUFF);
    if (f->glows) f->glow[f->glows - 1].thin = 11;
  }
  for (int k = 0; k < 5; ++k){
    int turn = k * 13107 - g_ticks * 900;
    glow_add(f, storm.x + BYDIR(M(26), fx_cos(turn)), storm.y + BYDIR(M(26), fx_sin(turn)), floor + M(8), 4600, 0xEDC, GLOW_PUFF);
  }
}

/* Those that are left drive off to the south-east in a line; whoever is not caught in time is away. */
static void tankers_open(void){
  static int road[10];
  static short xs[5] = {2080, 2330, 2560, 2690, 2700};
  static short ys[5] = {7560, 7560, 7640, 7480, 6900};
  for (int k = 0; k < 5; ++k){
    road[k * 2] = M(xs[k]);
    road[k * 2 + 1] = M(ys[k]);
  }
  for (int k = 0; k < TANKERS; ++k){
    tanker[k] = NONE;
    if (k < tankers_eaten + tankers_away) continue;
    int x = 2620 - k * 122, from = x > 2560 ? 3 : x > 2330 ? 2 : x > 2080 ? 1 : 0;
    int u = unit_new(KIND_TRUCK, SIDE_FOE, 0, M(x), M(x > 2330 ? 7580 : 7560), 0);
    unit_route(u, road + from * 2, 5 - from, 8, 0);
    int t = unit_target(u);
    if (t == NONE) continue;
    tanker[k] = u;
    g_target[t].bits |= TARGET_GOAL | TARGET_CLOSED;
    g_target[t].worth = 250;
  }
}

/* Counts those that the storm has taken and those that are through; too many of these lose the mission. */
static void tankers_beat(void){
  for (int k = 0; k < TANKERS; ++k){
    if (tanker[k] == NONE) continue;
    int t = unit_target(tanker[k]);
    if (t == NONE) ++tankers_eaten;
    else if (g_target[t].y < M(6960)){
      target_gone(t);
      if (++tankers_away == TANKERS_LOST) mission_lost("THE COOLANT IS GONE");
    } else continue;
    tanker[k] = NONE;
  }
}

/* A bubble round each of them; it flickers when the hive is nearly there. */
static void tankers_draw(struct Frame* f){
  for (int k = 0; k < TANKERS; ++k){
    int t = mission.phase != 2 || tanker[k] == NONE ? NONE : unit_target(tanker[k]);
    if (t == NONE) continue;
    struct Target* q = &g_target[t];
    int soon = storm.on && fx_near_hypot(q->x - storm.x, q->y - storm.y) < M(STORM_EATS * 3);
    glow_add(f, q->x, q->y, q->z, 3700 + (fx_sin(g_beats * 700 + k * 9000) >> 6), !soon ? 0xE5B : g_beats & 4 ? 0xFFF : 0x4DF, GLOW_RING);
    glow_add(f, q->x, q->y, q->z, 2600, 0x725, GLOW_ROUND);
  }
}

/* Compact live wild drone list and return count. */
static int prune_wild(void){
  int n = 0;
  for (int i = 0; i < n_wild; ++i){
    int t = flyer_target(wild_ids[i]);
    if (t != NONE && g_target[t].side == SIDE_WILD) wild_ids[n++] = wild_ids[i];
  }
  n_wild = n;
  return n;
}

/* Spawn up to `want` wild Hive Drones over the coolant basin without crowding FLYERS. */
static void stir_hive(int want){
  int cur = prune_wild();
  int total = flyers_left(SIDE_WILD) + flyers_left(SIDE_FOE) + flyers_left(SIDE_US);
  int room = fx_min(WILD_CAP - cur, FLYERS - 3 - total);
  int n = fx_min(want, room);
  for (int i = 0; i < n; ++i){
    int a = (int)fx_random(&g_seed, ANGLE_TURN);
    int r = 35 + (int)fx_random(&g_seed, 75);
    int x = POOL_X + (BYDIR(M(r), fx_cos(a)) >> 16);
    int y = POOL_Y + (BYDIR(M(r), fx_sin(a)) >> 16);
    int z = POOL_Z + 42 + (int)fx_random(&g_seed, 55);
    int w = flyer_new(KIND_WASP, SIDE_WILD, x, y, z, (a + ANGLE_QUARTER) & ANGLE_MASK);
    if (w != NONE){
      flyer_order(w, ORDER_FREE, NONE, 0);
      if (n_wild < WILD_CAP) wild_ids[n_wild++] = w;
    }
  }
  if (n > 0){
    audio_effect(SFX_WARN_QUEEN, 180);
    spark_burst(M(POOL_X), M(POOL_Y), M(POOL_Z + 4), PER_BEAT(1900), 20, 48, 180, 0x3DF, SPARK_SPRAY);
  }
}

/* Assign each wild drone to the closest aircraft, capping how many chase us at once
 * (at most 2, or 1 when hurt) and breaking off whenever we roll, loop, or boost away. */
static void direct_hive(void){
  prune_wild();
  int max_us = wild_shake_cd > 0 ? 0 : me.hull < 55 ? 1 : 2;
  int on_us = 0;
  for (int k = 0; k < n_wild; ++k){
    int wt = flyer_target(wild_ids[k]);
    if (wt == NONE) continue;
    struct Target* w = &g_target[wt];
    int best = NONE, best_d = M(1800);
    for (int i = 0; i < TARGETS; ++i){
      struct Target* t = &g_target[i];
      if (!t->hull || t->side == SIDE_WILD || (t->bits & (TARGET_CLOSED | TARGET_HIDDEN | TARGET_GROUND))) continue;
      if (t->kind == KIND_BALLOON || t->kind == KIND_MINE || t->kind == KIND_GIANT) continue;
      if (i == TARGET_ME && on_us >= max_us) continue;
      int d = fx_near_hypot(t->x - w->x, t->y - w->y) + fx_abs(t->z - w->z);
      if (d < best_d){
        best_d = d;
        best = i;
      }
    }
    if (best != NONE){
      if (best == TARGET_ME) ++on_us;
      flyer_order(wild_ids[k], ORDER_ATTACK, best, 0);
    }
  }
}

/* Spawn one ground objective unit, mark it TARGET_GOAL, and track it for HUD marks. */
static int add_ground_goal(int kind, int variant, int x, int y, int yaw){
  int u = unit_new(kind, SIDE_FOE, variant, M(x), M(y), DEGREES(yaw));
  if (u != NONE){
    unit_fire(u, 0);                 /* extractors and syphons are pumps, not AA cannons */
    int t = unit_target(u);
    if (t != NONE) g_target[t].bits |= TARGET_GOAL;
    if (n_ground < 4) goal_ground[n_ground++] = u;
  }
  return u;
}

/* Spawn a squad of Thorn aircraft marked as phase objectives; returns count created. */
static int add_air_squad(int kind, int n, int x, int y, int above, int yaw, int order){
  int out[8];
  int made = flyer_squad(kind, SIDE_FOE, n, x, y, mission_over(x, y, above), DEGREES(yaw), order, NONE, out);
  for (int i = 0; i < made; ++i){
    int t = flyer_target(out[i]);
    if (t != NONE) g_target[t].bits |= TARGET_GOAL;
  }
  return made;
}

/* Keep HUD marks pinned to surviving ground objectives in the current phase. */
static void update_marks(char* label){
  for (int i = 0; i < 3; ++i){
    if (i < n_ground && unit_target(goal_ground[i]) != NONE){
      int t = unit_target(goal_ground[i]);
      mission_mark(i, g_target[t].x >> 16, g_target[t].y >> 16, (g_target[t].z >> 16) + 12, label);
    } else {
      mission_mark(i, 0, 0, 0, NULL);
    }
  }
}

/* Scan this beat's kill events for phase counters and wild-drone bonus credit. */
static void tally_events(void){
  for (int i = 0; i < g_events; ++i){
    struct Event* e = &g_event[i];
    if (e->what != EVENT_DOWN || e->a <= TARGET_ME) continue;
    if (g_target[e->a].side != SIDE_FOE) continue;
    if (e->by > TARGET_ME && g_target[e->by].side == SIDE_WILD){
      hive_credit();
    }
    if (e->kind == KIND_DEPOT || e->kind == KIND_BUNKER){
      ++ground_down;
      stir_hive(2);
    } else if (e->kind == KIND_KETTLE){
      ++bloom_down;
    } else if (e->kind == KIND_SPARROW || e->kind == KIND_DART){
      ++air_down;
    }
  }
}

/* The pool, Wren, and nobody else; each phase calls its own. */
void wasp_m_open(void){
  mission.middle[0] = POOL_X;
  mission.middle[1] = POOL_Y;
  mission.far = 2400;
  n_ground = 0;
  n_wild = 0;
  ground_need = air_need = bloom_need = 0;
  ground_down = air_down = bloom_down = 0;
  wave2_sent = 0;
  stir_cd = 0;
  wild_shake_cd = 0;
  ending = 0;
  storm.on = 0;
  for (int k = 0; k < TANKERS; ++k) tanker[k] = NONE;
  if (mission.phase < 2) tankers_eaten = tankers_away = 0;
  if (mission.phase == 0){
    wild_kills = 0;
    stirred_once = 0;
  }
  int wing = flyer_new(KIND_WING, SIDE_US, 1620, 6540, mission_over(1620, 6540, 175), DEGREES(90));
  if (wing != NONE){
    flyer_name(wing, NAME_WREN);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
}

/* Wild drones attack whoever is nearest, in every phase; the phases bring the Thorn to them. */
void wasp_m_beat(void){
  if (ending){
    if (!scene_runs()) mission_won();
    return;
  }

  tally_events();

  /* Rolling, looping, or boosting sheds wild drones chasing our tail immediately. */
  if (me.bird.rolling || me.bird.looping || me.bird.pushing){
    int was_clear = wild_shake_cd == 0;
    wild_shake_cd = 150;
    if (was_clear) direct_hive();
  } else if (wild_shake_cd > 0){
    --wild_shake_cd;
  }

  /* Periodically retarget wild drones onto whichever aircraft is closest. */
  if (g_ticks % 75 == 0) direct_hive();

  /* Skimming low over the coolant pool stirs up fresh wild drones on demand. */
  if (stir_cd > 0) --stir_cd;
  int dpool = mission.phase == 2 ? POOL_R : fx_near_hypot((me.bird.x >> 16) - POOL_X, (me.bird.y >> 16) - POOL_Y);
  if (dpool < POOL_R && me.bird.above < M(34) && !stir_cd){
    stir_hive(3);
    direct_hive();
    stir_cd = 210;
    if (!stirred_once){
      stirred_once = 1;
      say(HUD_WREN, "POOL STIRRED. DRONES SWARMING.");
    }
  }

  /* Ambient coolant spray over the pool so the landmark reads from afar. */
  if (g_ticks % 8 == 0 && dpool < 1200){
    int a = spark_random(65536), r = M(spark_random(POOL_R - 16));
    spark_new(M(POOL_X) + BYDIR(r, fx_cos(a)), M(POOL_Y) + BYDIR(r, fx_sin(a)), M(POOL_Z + 1),
              0, 0, PER_BEAT(400), 44, 130, 0x3DF, SPARK_FLOAT);
  }

  if (mission.phase == 0){
    if (AT(0)){
      n_ground = 0;
      ground_down = air_down = bloom_down = 0;
      wave2_sent = 0;
      mission_start(1700, 6600, 160, 90);
      add_ground_goal(KIND_DEPOT, 1, 1700, 7645, 20);
      add_ground_goal(KIND_DEPOT, 1, 1855, 7550, 120);
      add_ground_goal(KIND_DEPOT, 1, 1895, 7740, 230);
      unit_new(KIND_FLAK, SIDE_FOE, 0, M(1915), M(7660), DEGREES(170));
      ground_need = n_ground;
      air_need = add_air_squad(KIND_SPARROW, 4, 1780, 7420, 155, 250, ORDER_FREE);
      stir_hive(4);
      direct_hive();
      goal_set(0, "EXTRACTORS", ground_need);
      goal_set(1, "THORN CRAFT", air_need + 6);
      say(HUD_HERON, "EXTRACTORS ON THE COOLANT POOL.\nBREAK ALL THREE AND CLEAR THE AIR.");
    }
    if (AT(10)) say(HUD_MAGPIE, "WILD DRONES HIT WHOEVER IS CLOSEST.\nROLL OR BOOST TO SHAKE THEM OFF.");
    if (!wave2_sent && (ground_down >= 1 || air_down >= 3)){
      wave2_sent = 1;
      bloom_need = add_air_squad(KIND_KETTLE, 1, 2680, 7740, 235, 185, ORDER_FREE);
      air_need += add_air_squad(KIND_SPARROW, 5, 2480, 7680, 185, 195, ORDER_FREE);
      goal_set(1, "THORN CRAFT", bloom_need + air_need);
      stir_hive(3);
      direct_hive();
      say(HUD_HERON, "REINFORCEMENTS FROM THE EAST.\nTEN HIVE KILLS EARNS A BONUS.");
    }
    if (EVERY(18) && !AT(0)){ stir_hive(2); direct_hive(); }
    update_marks("EXTRACTOR");
    goal_count(0, ground_down);
    goal_count(1, bloom_down + air_down);
    if (wave2_sent && goal_full(0) && goal_full(1)){
      mission_points(400, "EXTRACTION HALTED");
      mission_next();
    }
  } else if (mission.phase == 1){
    if (AT(0)){
      n_ground = 0;
      ground_down = air_down = bloom_down = 0;
      wave2_sent = 0;
      mission_start(1560, 7060, 185, 60);
      mission_shout("SWARM UP");
      bloom_need = add_air_squad(KIND_KETTLE, 1, 2680, 7740, 230, 185, ORDER_FREE);
      air_need = add_air_squad(KIND_SPARROW, 4, 2480, 7680, 190, 190, ORDER_FREE);
      stir_hive(5);
      direct_hive();
      goal_set(0, "BLOOMS", bloom_need + 1);
      goal_set(1, "ESCORTS", air_need + 4);
      mission_mark(0, POOL_X, POOL_Y, POOL_Z + 12, "POOL");
      say(HUD_HERON, "BLOOMS INBOUND FROM THE EAST.\nPULL THEIR ESCORTS OVER THE HIVE.");
    }
    if (AT(11)) say(HUD_MAGPIE, "SKIM THE POOL TO WAKE MORE DRONES.\nSTAY MOVING OR THEY WILL PICK YOU.");
    if (!wave2_sent && (bloom_down >= 1 || air_down >= 3)){
      wave2_sent = 1;
      bloom_need += add_air_squad(KIND_KETTLE, 1, 2760, 7600, 245, 175, ORDER_FREE);
      air_need += add_air_squad(KIND_SPARROW, 4, 2560, 7820, 200, 200, ORDER_FREE);
      goal_set(0, "BLOOMS", bloom_need);
      goal_set(1, "ESCORTS", air_need);
      stir_hive(3);
      direct_hive();
    }
    if (EVERY(15) && !AT(0)){ stir_hive(2); direct_hive(); }
    goal_count(0, bloom_down);
    goal_count(1, air_down);
    if (wave2_sent && goal_full(0) && goal_full(1)){
      mission_points(500, "WAVE BROKEN");
      mission_next();
    }
  } else if (mission.phase == 2){
    if (AT(0)){
      n_ground = 0;
      mission_start(1500, 7560, 150, 0);
      mission_shout("THE HIVE RISES");
      storm_rises();
      tankers_open();
      goal_set(0, "CARRIERS", TANKERS - TANKERS_LOST + 1);
      add_air_squad(KIND_SPARROW, 3, 2700, 7900, 210, 200, ORDER_FREE);
      goal_mark(KIND_SPARROW, 0);    /* here only the tankers count */
      mission_supply(1700, 7300, 170);
      say(HUD_HERON, "THEY RUN WITH THE COOLANT. SHIELDED.\nYOUR GUNS WILL NOT DO.");
      say(HUD_MAGPIE, "THE WHOLE HIVE IS UP AND CHASES\nWHAT GLOWS. THAT IS YOU, MARTIN.");
    }
    if (AT(24) && !tankers_eaten) say(HUD_WREN, "LEAD IT OVER THEM!");
    storm_beat();
    tankers_beat();
    mission_mark(0, storm.x >> 16, storm.y >> 16, (land_surface(storm.x, storm.y) >> 16) + 170, "HIVE");
    goal_count(0, tankers_eaten);
    if (goal_full(0) && !mission.over){
      mission_points(600, "SHIELDS DO NOT HELP");
      storm.on = 0;
      for (int k = 0; k < 30; ++k) spark_new(storm.x + spark_about(M(50)), storm.y + spark_about(M(50)), land_surface(storm.x, storm.y) + spark_random(M(280)), spark_about(9000), spark_about(9000), spark_about(4000), 90, 200, 0x3CF, SPARK_LIGHT);
      mission_next();
    }
  } else {
    if (AT(0)){
      n_ground = 0;
      ground_down = air_down = bloom_down = 0;
      wave2_sent = 0;
      mission_start(1480, 7420, 185, 25);
      mission_shout("FINAL WAVE");
      add_ground_goal(KIND_BUNKER, 0, 1760, 7765, 280);
      add_ground_goal(KIND_BUNKER, 0, 1925, 7605, 130);
      ground_need = n_ground;
      bloom_need = add_air_squad(KIND_KETTLE, 1, 2680, 7560, 235, 175, ORDER_FREE);
      air_need = add_air_squad(KIND_SPARROW, 4, 2460, 7740, 195, 195, ORDER_FREE);
      stir_hive(5);
      direct_hive();
      goal_set(0, "SYPHONS", ground_need);
      goal_set(1, "THORN CRAFT", bloom_need + air_need + 4);
      say(HUD_MAGPIE, "HEAVY SYPHONS ON THE BASIN RIM.\nEND THIS BEFORE THEY LOCK THE POOL.");
    }
    if (!wave2_sent && (ground_down >= 1 || air_down >= 3)){
      wave2_sent = 1;
      air_need += add_air_squad(KIND_SPARROW, 3, 2560, 7660, 200, 185, ORDER_FREE);
      air_need += add_air_squad(KIND_DART, 1, 2020, 8080, 225, 255, ORDER_FREE);
      goal_set(1, "THORN CRAFT", bloom_need + air_need);
      stir_hive(3);
      direct_hive();
    }
    if (EVERY(16) && !AT(0)){ stir_hive(2); direct_hive(); }
    update_marks("SYPHON");
    goal_mark(KIND_SPARROW, 1);      /* also those that are left of the last fight */
    goal_count(0, ground_down);
    goal_count(1, bloom_down + air_down);
    if (wave2_sent && goal_full(0) && goal_full(1)){
      struct Shot s;
      say_now(HUD_HERON, "COOLANT BASIN CLEAR.\nTHE HIVE CAN KEEP IT.");
      shot_round(&s, M(POOL_X), M(POOL_Y), M(POOL_Z + 45), DEGREES(220), DEGREES(65), 185, 70, 180);
      scene_play(&s, 1, NULL);
      ending = 1;
    }
  }
}

/* The storm, and the shields of the tankers. */
void wasp_m_draw(struct Frame* f){
  storm_draw(f);
  tankers_draw(f);
}
