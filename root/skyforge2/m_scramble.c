/* Mission 1, SCRAMBLE: thornlings over the colony's first settlement, more of them from the east, needles behind our
 * wingman, pods on the hills that hatch seekers, and at last the three blooms that all of them were there for: whatever they
 * drop hits the settlement, and it stands five bombs. The bonus is for five brought down in one chain. */
#include "mission.h"
#include "giant.h"

#define VILLAGE_X 2300
#define VILLAGE_Y 3900
#define BLOOMS 3
#define BLOOM_HULL 40                /* half of what one stands elsewhere: there are three of them */
#define VILLAGE_HULL 200             /* five bombs */
#define PODS 2

static int wing;                     /* Magpie */
static int down;                     /* brought down in this phase */
static int needles[3];
static int pod[PODS];                /* units */
static int bloom[BLOOMS];
static int over[BLOOMS];             /* it has dropped its bomb and flies on before it turns round for another run */
static int village;                  /* its target */
static int relief;                   /* the second escort has been sent */
static int hatched;                  /* the first pod has begun */

void scramble_open(void){
  mission.middle[0] = VILLAGE_X + 200;
  mission.middle[1] = VILLAGE_Y;
  mission.far = 2500;
  int x = mission.start[0] - 40, y = mission.start[1] - 60;
  wing = flyer_new(KIND_WING, SIDE_US, x, y, mission_over(x, y, mission.start[2] + 12), DEGREES(mission.start[3]));
  if (wing != NONE){
    flyer_name(wing, NAME_MAGPIE);
    flyer_order(wing, ORDER_KEEP, NONE, 1);
  }
}

/* A line of thornlings. */
static void swarm(int n, int x, int y, int above, int yaw, int order){
  flyer_squad(KIND_SPARROW, SIDE_FOE, n, x, y, mission_over(x, y, above), DEGREES(yaw), order, NONE, NULL);
}

/* Three needles from the sun, straight at Magpie. */
static void ambush(void){
  int prey = wing == NONE ? NONE : flyer_target(wing);
  for (int i = 0; i < 3; ++i){
    int x = 3300, y = 3300 + i * 90;
    needles[i] = flyer_new(KIND_DART, SIDE_FOE, x, y, mission_over(x, y, 330 + i * 30), DEGREES(150));
    if (needles[i] == NONE) continue;
    if (prey != NONE) flyer_order(needles[i], ORDER_ATTACK, prey, 0);
    g_target[flyer_target(needles[i])].bits |= TARGET_GOAL;
  }
}

/* How many of the three behind Magpie still fly. */
static int needles_left(void){
  int n = 0;
  for (int i = 0; i < 3; ++i) if (needles[i] != NONE && flyer_target(needles[i]) != NONE) ++n;
  return n;
}

/* On the crests left and right of the valley. */
static void pods_land(void){
  static short x[PODS] = {2770, 1980};
  static short y[PODS] = {4050, 4285};
  for (int i = 0; i < PODS; ++i){
    pod[i] = unit_new(KIND_SITE, SIDE_FOE, 0, M(x[i]), M(y[i]), DEGREES(220));
    int t = unit_target(pod[i]);
    if (t != NONE) g_target[t].bits |= TARGET_GOAL;
    unit_fire(pod[i], 0);
  }
}

/* How many of the pods still stand. */
static int pods_left(void){
  int n = 0;
  for (int i = 0; i < PODS; ++i) if (unit_target(pod[i]) != NONE) ++n;
  return n;
}

/* Two side by side, and the third some way behind them: one learns on the first two how it is done. */
static void blooms_come(void){
  village = target_new(KIND_FRIEND, SIDE_US, NONE, VILLAGE_HULL, M(60), 0);
  if (village != NONE){
    g_target[village].x = M(VILLAGE_X);
    g_target[village].y = M(VILLAGE_Y);
    g_target[village].z = land_surface(M(VILLAGE_X), M(VILLAGE_Y)) + M(12);
    g_target[village].bits = TARGET_GROUND | TARGET_HIDDEN;
  }
  for (int i = 0; i < BLOOMS; ++i){
    int x = i == 2 ? 5150 : 4500 + i * 90, y = 4250 + (i - 1) * 110;
    bloom[i] = flyer_new(KIND_KETTLE, SIDE_FOE, x, y, mission_over(x, y, 300), DEGREES(190));
    over[i] = 0;
    int t = flyer_target(bloom[i]);
    if (t == NONE) continue;
    flyer_order(bloom[i], ORDER_BOMB, village, 150);
    g_target[t].hull = g_target[t].hull_most = BLOOM_HULL;
    g_target[t].bits |= TARGET_GOAL;
  }
}

/* They come back until nothing of the settlement is left. How many there are. */
static int blooms_beat(void){
  int n = 0;
  for (int i = 0; i < BLOOMS; ++i){
    int t = bloom[i] == NONE ? NONE : flyer_target(bloom[i]);
    if (t == NONE) continue;
    ++n;
    int far = fx_near_hypot(g_target[t].x - M(VILLAGE_X), g_target[t].y - M(VILLAGE_Y));
    if (far < M(170) || flyer_leaves(bloom[i])) over[i] = 1;
    /* They turn at once if we are far off, or they would be gone for good. */
    if (!over[i] || (far < M(820) && us_far(g_target[t].x, g_target[t].y) < 1500)) continue;
    over[i] = 0;
    flyer_order(bloom[i], ORDER_BOMB, village, 150);
  }
  return n;
}

/* Two waves, the Needles behind Magpie, then the pods and the Blooms over First Light. */
void scramble_beat(void){
  down += fell(KIND_SPARROW);
  if (mission.phase < 2) goal_mark(KIND_SPARROW, 1);
  dare_count(mission.chain, 5);
  if (mission.chain >= 5 && !mission.bonus){
    mission.bonus = 1;
    mission_shout("FIVE IN A ROW");
  }
  if (mission.phase == 0){
    if (AT(0)){
      down = 0;
      mission_start(1250, 3420, 90, 48);
      goal_set(0, "THORNLINGS", 5);
      swarm(5, 2300, 4150, 150, 215, ORDER_FREE);
      say(HUD_HERON, "MAGPIE HAS YOUR WING, MARTIN.\nBRING EVERYBODY HOME.");
    }
    goal_count(0, down);
    if (AT(9)) say(HUD_MAGPIE, "THEY OPEN UP BEFORE THEY FIRE.\nVERY POLITE OF THEM.");
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      down = 0;
      mission_start(1500, 3600, 140, 40);
      goal_set(0, "THORNLINGS", 10);
      swarm(5, 3500, 4500, 260, 200, ORDER_FREE);
      mission_shout("SECOND WAVE");
      say(HUD_MAGPIE, mission.bonus > 0 ? "MORE OF THEM.\nSHOW ME THAT AGAIN." : "MORE OF THEM. BET YOU CANNOT\nGET FIVE IN A ROW.");
    }
    if (AT(6)) swarm(5, 3700, 3600, 200, 170, ORDER_FREE);
    goal_count(0, down);
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 2){
    if (AT(0)){
      mission_start(1900, 3500, 190, 30);
      goal_set(0, "SAVE MAGPIE", 3);
      ambush();
      say_now(HUD_MAGPIE, "NEEDLES, BEHIND ME! THREE OF THEM!\nA LITTLE HELP?");
    }
    int left = needles_left();
    goal_count(0, 3 - left);
    if (AT(14) && left) say(HUD_MAGPIE, "ANY TIME YOU LIKE, MARTIN.");
    if (!left){
      say(HUD_MAGPIE, "I HAD THEM WHERE I WANTED THEM.");
      mission_next();
    }
  } else if (mission.phase == 3){
    if (AT(0)){
      mission_start(2050, 3450, 170, 60);
      goal_set(0, "PODS", PODS);
      pods_land();
      hatched = 0;
      mission_shout("SEEKERS");
      say(HUD_HERON, "PODS ON THE HILLS. THEY HATCH SEEKERS.\nFLARES. THEN DIVE ON THEM.");
    }
    /* First the word, then the pods, and one after the other: here one is to learn what the alarm means. */
    if (!hatched && mission.since > 5 * 60 && (!radio_busy() || mission.since > 11 * 60)){
      hatched = 1;
      unit_fire(pod[0], 2);
    }
    if (AT(12) || AT(32)) swarm(3, 3200, 3300, 200, 160, ORDER_FREE);
    int left = pods_left();
    goal_count(0, PODS - left);
    if (left == 1) for (int i = 0; i < PODS; ++i) unit_fire(pod[i], 2);
    if (!left) mission_next();
  } else {
    if (AT(0)){
      mission_start(1700, 3700, 200, 30);
      goal_set(0, "BLOOMS", BLOOMS);
      blooms_come();
      relief = 0;
      swarm(3, 4400, 4450, 380, 190, ORDER_FREE);
      say(HUD_HERON, "THAT IS WHAT THEY WERE HERE FOR.\nBRING THE BIG ONES DOWN.");
    }
    if (AT(12)) say(HUD_MAGPIE, "THEY HAVE AN EYE IN THE TAIL.\nCOME FROM BELOW.");
    int left = blooms_beat(), stands = village == NONE ? 0 : g_target[village].hull;
    mission_guard("FIRST LIGHT", stands * 256 / VILLAGE_HULL);
    goal_count(0, BLOOMS - left);
    if (left < BLOOMS && !relief){
      relief = 1;
      swarm(3, 3300, 4500, 260, 200, ORDER_FREE);
    }
    if (!stands){
      fx_burst(BLAST_LARGE, M(VILLAGE_X), M(VILLAGE_Y), land_surface(M(VILLAGE_X), M(VILLAGE_Y)), 0, 0, 0);
      mission_lost("FIRST LIGHT HAS BEEN BOMBED");
    } else if (!left){
      say_now(HUD_MAGPIE, "NOT SO PRETTY FROM THE INSIDE.");
      mission_won();
    }
  }
}

/* Everything here is drawn by others. */
void scramble_draw(struct Frame* f){ (void)f; }
