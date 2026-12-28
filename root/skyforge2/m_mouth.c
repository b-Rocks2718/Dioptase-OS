/* Mission 16, THE MAW: what lives in the great pit of ash. Fire into its jaws until it digs itself in; then let the lake of
 * lava in the north run down to it, so that it has to come up; then it climbs. It breeds: as long as its throat is over the
 * ground, thornlings crawl out of it. The bonus is for a bomb down its throat. */
#include "mission.h"
#include "giant.h"
#include "land_load.h"
#include "water.h"
#include "spark.h"

#define PIT_X 5300
#define PIT_Y 6500
#define DAM_X 5566                   /* the saddle that shuts the lake */
#define DAM_Y 7272

#define LAST_HITS 3                  /* while it climbs */
#define DAM_HIGH 441                 /* metres over the datum: a crater deeper than this lets the lake through */
#define WASHED 22                    /* steps of a metre in which the lake takes the rest of the dam */

static int flooded;                  /* 1: the lava runs, 2: it has reached the pit */
static int to_go;                    /* hits that this phase still needs: a new plane of ours goes on where the last one fell */
static int surge;                    /* metres that the head of the flood has come, NONE: there is none */
static int washing;                  /* steps that the lake has taken since the dam broke */

void mouthm_open(void){
  mission.middle[0] = PIT_X;
  mission.middle[1] = PIT_Y + 250;
  mission.far = 1900;
  if (!mission.beats){
    flooded = washing = 0;
    surge = NONE;
  }
  giant_wake(GIANT_MOUTH);
  if (mission.phase) mouth_stage(mission.phase);
  if (mission.beats && mission.since < 0 && to_go > 0) g_giant.hits = to_go;
  int wing = flyer_new(KIND_WING, SIDE_US, 5200, 5700, mission_over(5200, 5700, 170), DEGREES(90));
  if (wing != NONE){
    flyer_name(wing, NAME_WREN);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
}

/* A crater in the saddle, and the lake scours out the rest of it: a bed from its shore down to the old dry one. */
static void dam(void){
  if (!washing){
    int cx = DAM_X / CELL_M, cy = DAM_Y / CELL_M, low = 65535;
    for (int y = cy - 7; y <= cy + 7; ++y) for (int x = cx - 7; x <= cx + 7; ++x) low = fx_min(low, g_ground[LAND_AT(x, y)]);
    if (low >= HEIGHT(DAM_HIGH)) return;
    say(HUD_WREN, "IT GIVES WAY!");
    /* The lake is fed from below, or a pit of this size would be a puddle. */
    if (g_springs < SPRINGS_MAX){
      struct Spring* s = &g_spring[g_springs++];
      s->x = 5600 / CELL_M;
      s->y = 7412 / CELL_M;
      s->rate = 60;
      s->from = 2;
      s->level = HEIGHT(440);
      s->stage = 0;
    }
    audio_effect(SFX_LAND_SLIDE, 230);
  }
  if ((washing >= WASHED && flooded) || g_ticks % 5) return;
  ++washing;
  for (int y = 1788; y <= 1842; ++y){
    int mid = 1375 + (y - 1792) * 17 / 40, floor = HEIGHT(425) + (y - 1792) * 2;
    for (int x = mid - 9; x <= mid + 9; ++x){
      int at = LAND_AT(x, y), want = floor + fx_max(0, fx_abs(x - mid) - 3) * 30;
      if (g_ground[at] > want) g_ground[at] = (unsigned short)fx_max(want, g_ground[at] - HEIGHT(1));
      /* What it scours out it leaves in the craters of whoever goes on bombing, or they would swallow the whole lake. */
      else if (g_ground[at] < want - HEIGHT(1)) g_ground[at] = (unsigned short)(g_ground[at] + HEIGHT(1));
    }
  }
  land_dirty(1364, 1787, 1406, 1843);
  land_changed(1364, 1787, 1406, 1843);
  water_wake(1364, 1787, 1406, 1843);
  spark_burst(M(DAM_X - 30), M(DAM_Y - 50), land_surface(M(DAM_X - 30), M(DAM_Y - 50)) + M(3), PER_BEAT(1500), 9, 50, 700, 0x59F, SPARK_PUFF);
}

/* The head of the flood: a wave of three metres that runs down the old bed at 36 metres a second, faster than lava would by
 * itself, and a spring in the pit once it is there. One can fly along with it. */
#define BENDS 10
#define SURGE_STEP 4                 /* metres it goes on, */
#define SURGE_EVERY 7                /* in so many beats */
static short bend_x[BENDS] = {5566, 5500, 5455, 5452, 5446, 5420, 5385, 5345, 5320, 5303};
static short bend_y[BENDS] = {7290, 7168, 7090, 6985, 6915, 6840, 6770, 6695, 6610, 6515};

/* The lava runs down its bed in steps, bend by bend, until it is at the pit; from there on a spring keeps it coming. */
static void surges(void){
  if (surge < 0 || g_ticks % SURGE_EVERY) return;
  int left = surge += SURGE_STEP, k = 0, long_ = 0;
  for (; k < BENDS - 1; ++k){
    long_ = fx_max(1, fx_near_hypot(bend_x[k + 1] - bend_x[k], bend_y[k + 1] - bend_y[k]));
    if (left < long_) break;
    left -= long_;
  }
  if (k == BENDS - 1){
    surge = NONE;
    if (g_springs >= SPRINGS_MAX) return;
    struct Spring* s = &g_spring[g_springs++];
    s->x = PIT_X / CELL_M;
    s->y = PIT_Y / CELL_M;
    s->rate = 210;
    s->from = 2;
    s->level = HEIGHT(372);
    s->stage = 0;
    return;
  }
  int cx = (bend_x[k] + (bend_x[k + 1] - bend_x[k]) * left / long_) / CELL_M, cy = (bend_y[k] + (bend_y[k + 1] - bend_y[k]) * left / long_) / CELL_M;
  for (int y = cy - 3; y <= cy + 3; ++y) for (int x = cx - 3; x <= cx + 3; ++x){
    int at = LAND_AT(x, y);
    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > 11 || g_water[at] >= HEIGHT(3)) continue;
    g_water[at] = HEIGHT(3);
    g_from[at] = FROM_WATER(2);
  }
  water_changed(cx - 3, cy - 3, cx + 3, cy + 3);
  water_wake(cx - 3, cy - 3, cx + 3, cy + 3);
  int x = M(cx * CELL_M), y = M(cy * CELL_M);
  spark_burst(x, y, land_surface(x, y) + M(2), PER_BEAT(1700), 9, 50, 420, 0x3AF, SPARK_LIGHT);
  if (surge % 60 == 0) audio_shot(SFX_LAND_SLIDE, us_near(x, y, me.bird.z), 0);
}

/* Whether the pit holds some water. */
static int wet(void){ return g_water[land_at((PIT_X + 24) / CELL_M, (PIT_Y + 24) / CELL_M)] > HEIGHT(3); }

/* Some Needles; metres over the ground, degrees. */
static void darts(int n, int x, int y, int yaw){ flyer_squad(KIND_DART, SIDE_FOE, n, x, y, mission_over(x, y, 220), DEGREES(yaw), ORDER_FREE, NONE, NULL); }

/* Those that feed it stand in the old bed between the lake and the pit: whoever breaks the dam breaks them, too. */
#define FEEDERS 6
/* Carriers and crawlers on the road to the pit, below the dam: whoever breaks it washes them away. */
static void feeders(void){
  static short at_x[FEEDERS] = {5450, 5452, 5446, 5420, 5385, 5345};
  static short at_y[FEEDERS] = {7050, 6985, 6915, 6840, 6770, 6695};
  for (int i = 0; i < FEEDERS; ++i){
    int u = unit_new(i % 3 == 1 ? KIND_TANK : KIND_TRUCK, SIDE_FOE, 0, M(at_x[i]), M(at_y[i]), DEGREES(260));
    if (g_skill < 160) unit_fire(u, i == 4);
  }
}

/* Thornlings out of its throat, one after the other in a rising spiral. */
static void breed(int n){
  int z = land_ground(M(PIT_X), M(PIT_Y));
  for (int i = 0; i < n; ++i) flyer_new(KIND_SPARROW, SIDE_FOE, PIT_X + i * 9, PIT_Y - i * 9, (z >> 16) + 45 + i * 22, DEGREES(i * 120));
  spark_burst(M(PIT_X), M(PIT_Y), z + M(20), PER_BEAT(2400), 24, 60, 700, 0x92B, SPARK_PUFF);
}

/* One bar for all three stages: what is left of this one and all of those to come. */
static void bar(void){
  static short most[3] = {2, 2, LAST_HITS};
  int part = 0;
  for (int s = 0; s < 3; ++s) part += s > g_giant.stage ? most[s] : s == g_giant.stage ? g_giant.hits : 0;
  mission_bar("THE MAW", (part * 256 - giant_harm(0)) / (4 + LAST_HITS));
}

/* Its jaws, then the dam and what the lava drives up, then its climb out of the pit. */
void mouthm_beat(void){
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(5300, 5700, 160, 90);
      goal_set(0, "OPEN JAWS", 2);
      say(HUD_HERON, "THE THORN FEED IT.\nFIRE WHEN IT OPENS ITS JAWS.");
    }
    if (AT(10)) breed(2);
    if (AT(45)) mission_supply(5700, 6100, 170);
    if (AT(14)) say(HUD_WREN, "IT TAKES A BREATH BEFORE IT THROWS!");
    if (EVERY(13) && mission.since > 20 * 60 && flyers_left(SIDE_FOE) < 2) breed(2);
    goal_count(0, g_giant.stage ? 2 : 2 - g_giant.hits);
    if (g_giant.stage > 0) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(5420, 6750, 230, 75);
      goal_set(0, "OPEN THE LAKE", 1);
      if (!flooded){
        mission_mark(0, DAM_X, DAM_Y, mission_over(DAM_X, DAM_Y, 6), "BOMB");
        say(HUD_HERON, "IT HAS DUG ITSELF IN.\nBOMB THE DAM. SEND IT THE LAKE.");
        feeders();
      } else {
        goal_count(0, 1);
        goal_set(1, "HIT IT WHEN IT COMES UP", 2);
      }
      mission_supply(5750, 6950, 150);
    }
    if (AT(12)) darts(g_skill < 160 ? 1 : 2, 6300, 7300, 200);
    dam();
    surges();
    if (!flooded && g_ticks % 20 == 0 && g_water[land_at(5500 / CELL_M, 7168 / CELL_M)] > HEIGHT(1)){
      flooded = 1;
      surge = 0;
      goal_count(0, 1);
      mission_mark(0, 0, 0, 0, NULL);
      goal_set(1, "HIT IT WHEN IT COMES UP", 2);
      say(HUD_WREN, "THE LAVA IS RUNNING!");
      breed(3);
    }
    if (flooded == 1 && wet()){
      flooded = 2;
      say(HUD_MAGPIE, "WARM ENOUGH FOR YOU?");
    }
    if (flooded) goal_count(1, g_giant.stage > 1 ? 2 : 2 - g_giant.hits);
    if (EVERY(22) && !AT(0) && flyers_left(SIDE_FOE) < 2){
      if (mission.since / (22 * 60) & 1) breed(2);
      else darts(g_skill < 160 ? 1 : 2, 4400, 6900, 330);
    }
    if (g_giant.stage > 1) mission_next();
  } else {
    if (AT(0)){
      mission_start(5300, 6000, 170, 90);
      goal_set(0, "KNOCK IT BACK", LAST_HITS);
      g_giant.hits = to_go > 0 ? to_go : LAST_HITS;
      say(HUD_HERON, "IT IS COMING OUT. IT MUST NOT.");
      mission_supply(5000, 6050, 170);
      breed(3);
    }
    goal_count(0, g_giant.over ? LAST_HITS : LAST_HITS - g_giant.hits);
    if (EVERY(23) && !AT(0) && flyers_left(SIDE_FOE) < 2 && !g_giant.over) breed(3);
    if (g_giant.over == 420){
      say(HUD_WREN, "IT HAS WINGS? THAT IS NOT FAIR.");
      mission_won();
    }
  }
  to_go = g_giant.stage == mission.phase && mission.since > 0 ? g_giant.hits : 0;
  if (!g_giant.over) bar();
  else mission_bar(NULL, 0);
}

/* The Maw and its throws are drawn by mouth.c. */
void mouthm_draw(struct Frame* f){ (void)f; }
