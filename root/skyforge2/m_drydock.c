/* Dry Dock. Four plugs divide a descending aqueduct. The last pair are
 * close enough for one torpedo. A real spring feeds the moat through
 * the opened channel and the gunships can fire only when they float. */
#include "mission.h"
#include "water.h"
#include "harbour.h"
#include "spark.h"

static short sluice[4] = {3122,3322,3522,3642};
#define RUSH_FROM 2984               /* metres: where the flood sets out once all four are open, */
#define RUSH_TO 3692                 /* and the lip of the basin */
static int breached;
static int rush;                     /* how far it has come */
static int first;
static int wren;
static int flights;

/* The survey has a two-metre fall in every thirty-two. */
static int grade(int x){ return HEIGHT(227)+(3700-x)*2; }

/* Prepare once, before the first escort takes off. A retry retains the
 * craters, the water in transit and any gates already breached. */
static void aqueduct(void){
  for (int i = 742; i <= 929; ++i){
    int x = 4*i+2;
    int gate = 0;
    for (int k = 0; k < 4; ++k) if (fx_abs(x-sluice[k]) <= 8) gate = 1;
    for (int j = 989; j <= 1010; ++j){
      int at = LAND_AT(i,j);
      int d = fx_abs(4*j+2-4000);
      if (g_from[at] == FROM_HELD && x > 3690){
        if (d <= 14) g_ground[at] = HEIGHT(225);
        continue;
      }
      int z = grade(x);
      if (d > 14 || x < 2980) z += HEIGHT(16);
      else if (gate) z += HEIGHT(9);
      if (d > 30) z += (g_ground[at]-z)*(d-30)/12;
      g_ground[at] = z;
      g_cover[at] = d > 14 ? COVER_STONE_WHITE : gate ? COVER_SAND : COVER_MUD;
      g_water[at] = !gate && x < 3122 && z < HEIGHT(270) ? HEIGHT(270)-z : 0;
      g_from[at] = g_water[at] ? FROM_WATER(1) : FROM_NOBODY;
    }
  }
  if (g_springs < SPRINGS_MAX){
    struct Spring* s = &g_spring[g_springs++];
    s->x = 762;
    s->y = 1000;
    s->rate = 34;
    s->from = 1;
    s->level = HEIGHT(270);
    s->stage = 0;
  }
  land_dirty(742,989,929,1010);
  land_changed(742,989,929,1010);
  water_wake(742,989,929,1010);
}

/* The same three hulls serve as shelter and anti-aircraft batteries. */
void drydock_open(void){
  mission.middle[0] = 3950;
  mission.middle[1] = 4000;
  mission.far = 2130;
  if (!mission.beats){
    breached = 0;
    rush = RUSH_FROM;
    first = NONE;
    aqueduct();
    if (mission.phase == 2) harbour_arrive(1);
  }
  camp_open(CAMP_DOCK,SIDE_US);
  for (int j = 0; j < 3; ++j){
    int ship = unit_target(camp_unit(CAMP_DOCK,KIND_SHIP,j));
    if (ship != NONE) g_target[ship].hull = g_target[ship].hull_most = 115;
  }
  wren = flyer_new(KIND_WING,SIDE_US,3290,4060,428,0);
  if (wren != NONE){
    flyer_name(wren,NAME_WREN);
    flyer_order(wren,ORDER_GUARD,unit_target(camp_unit(CAMP_DOCK,KIND_SHIP,1)),0);
  }
}

/* A channel opened anywhere across the sand plug concentrates the flow
 * and scours out the rest of the loose material at the same gate. */
static void check_gate(int k){
  if (breached & (1<<k)) return;
  int x = sluice[k]/4;
  int cut = 0;
  for (int y = 997; y <= 1002; ++y)
    if (g_ground[LAND_AT(x,y)] <= grade(sluice[k])+HEIGHT(3)) cut = 1;
  if (!cut) return;
  for (int i = x-2; i <= x+2; ++i) for (int j = 997; j <= 1002; ++j){
    int at = LAND_AT(i,j);
    g_ground[at] = fx_min(g_ground[at],grade(4*i+2));
  }
  land_changed(x-2,997,x+2,1002);
  water_wake(x-2,997,x+2,1002);
  if (first == NONE){
    first = mission.beats;
    mission_clock(12*60,"ALL FOUR");
  }
  breached |= 1<<k;
  mission_mark(k,0,0,0,NULL);
  mission_points(300,"BREACH");
}

/* With nothing in its way the water comes down the channel as one head. It fills the pits that many torpedoes have dug into
 * the bed, or it would stand in them for minutes. */
static void flood(void){
  if (rush >= RUSH_TO || mission.since%4) return;
  int i = rush/4, z = grade(rush);
  for (int j = 997; j <= 1002; ++j){
    int at = LAND_AT(i,j);
    g_ground[at] = (unsigned short)fx_clamp(g_ground[at],z-HEIGHT(3),z);
    g_water[at] = (unsigned short)(z+HEIGHT(5)-g_ground[at]);
    g_from[at] = FROM_WATER(1);
  }
  land_dirty(i,997,i,1002);
  land_changed(i,997,i,1002);
  water_changed(i,997,i,1002);
  water_wake(i-1,997,i+1,1002);
  if (!(rush%24)) spark_burst(M(rush),M(4000),HEIGHT_TO_FIX(z)+M(6),PER_BEAT(2200),8,60,110,0xFEA,SPARK_SPRAY);
  rush += 4;
  mission_mark(0,rush,4000,z/32+9,"WATER");
  mission_mark_how(0,MARK_OPEN);
}

/* The breach markers remain in place until each dam is low enough to drain. */
static void trench(void){
  if (AT(0)){
    mission_start(2650,4000,96,0);
    goal_set(0,"BREACH DAMS",4);
    for (int k = 0; k < 4; ++k) if (!(breached & (1<<k)))
      mission_mark(k,sluice[k],4000,grade(sluice[k])/32+10,"DIG");
    unit_new(KIND_FLAK,SIDE_FOE,0,M(3510),M(4190),DEGREES(180));
    unit_new(KIND_FLAK,SIDE_FOE,0,M(3720),M(3870),DEGREES(180));
    if (breached != 15) say(HUD_HERON,"TORPEDOES DOWN THE CHANNEL.\nTHE LAST TWO DAMS SHARE A SHOT.");
  }
  if (AT(7) || AT(36)){
    flyer_squad(KIND_SPARROW,SIDE_FOE,2,2590,3900,450,0,ORDER_ATTACK,flyer_target(wren),NULL);
  }
  if (!(mission.since&3)){
    int n = 0;
    for (int k = 0; k < 4; ++k){
      check_gate(k);
      if (breached & (1<<k)) ++n;
    }
    if (n == 4) mission_clock(0,NULL);
    if (n == 4 && !goal_full(0)){
      goal_set(1,"FLOAT FLEET",3);
      flyer_order(wren,ORDER_FREE,NONE,0);
      /* Not once more for the next plane, if we are shot down meanwhile. */
      if (rush == RUSH_FROM){
        mission.bonus = mission.beats-first < 12*60 ? 1 : -1;
        mission_deed(sluice[1],4000,grade(sluice[1])/32+8);
        say(HUD_WREN,"WATER ON ITS WAY.\nI WILL TAKE THE SPIRES.");
      }
    }
    goal_count(0,n);
  }
  /* While the water is on its way they try the ships that lie dry. */
  if (goal_full(0) && EVERY(12) && flyers_left(SIDE_FOE) < 2){
    int east = mission.since/(12*60)&1;
    flyer_squad(KIND_SPARROW,SIDE_FOE,2,east ? 5300 : 2700,east ? 4150 : 3800,480,east ? DEGREES(180) : 0,ORDER_FREE,NONE,NULL);
  }
  if (goal_full(0)){
    flood();
    /* The aqueduct runs to the lip of the held basin. The tide in the
     * rest of the moat is governed by harbour.c once the stream arrives. */
    if (!(st.waters & 2)) for (int j = 997; j <= 1002; ++j){
      int at = LAND_AT(921,j);
      if (HAS_WATER(at,1) && g_water[at] > HEIGHT(1)) harbour_arrive(1);
    }
    int n = 0;
    for (int k = 0; k < 3; ++k){
      int u = camp_unit(CAMP_DOCK,KIND_SHIP,k);
      if (u == NONE) continue;
      struct Target* ship = &g_target[unit_target(u)];
      if (unit_stranded(u)){
        /* The water is there: now they rise. */
        if (rush >= RUSH_TO){
          mission_mark(0,ship->x >> 16,ship->y >> 16,(ship->z >> 16)+9,"FLEET");
          mission_mark_how(0,MARK_OPEN);
        }
        continue;
      }
      /* The first one that rises off the ground. */
      if (!hud.goal[1].count && !n) mission_deed(ship->x >> 16,ship->y >> 16,ship->z >> 16);
      ++n;
    }
    goal_count(1,n);
    if (n && n == units_left(KIND_SHIP,SIDE_US)) mission_next();
  }
}

/* Three raids come in on different bearings. A ship can take two direct
 * hits, so there is still time to cover another vessel after the first raid. */
static void raid(void){
  int x = flights == 1 ? 2820 : 5410;
  int yaw = flights == 1 ? 0 : DEGREES(180);
  for (int i = 0; i < 3; ++i){
    int t = unit_target(camp_unit(CAMP_DOCK,KIND_SHIP,i));
    int a = flyer_new(KIND_KETTLE,SIDE_FOE,x,3760+i*230,545,yaw);
    flyer_order(a,ORDER_BOMB,t,170);
    int b = flyer_target(a);
    if (b != NONE){
      /* These light raiders trade armour for their low approach. */
      g_target[b].hull = g_target[b].hull_most = 40;
      g_target[b].bits |= TARGET_GOAL;
    }
  }
  if (flights) flyer_squad(flights == 1 ? KIND_SPARROW : KIND_DART,SIDE_FOE,2,x,3990,590,yaw,ORDER_FREE,NONE,NULL);
  ++flights;
}

/* Wren's intercept ends near the head of the aqueduct. The last battery
 * is afloat before the first raid, even if we have to retry the defence. */
void drydock_beat(void){
  if (!units_left(KIND_SHIP,SIDE_US)){
    mission_lost("FLEET DESTROYED");
    return;
  }
  if (!mission.phase){
    if (AT(0)){
      mission_start(3100,3950,120,0);
      goal_set(0,"COVER WREN",g_skill > 160 ? 17 : 13);
      flights = 0;
      flyer_squad(KIND_SPARROW,SIDE_FOE,6,3900,3980,470,DEGREES(180),ORDER_FREE,NONE,NULL);
      say(HUD_WREN,"SIX ON MY NOSE. I CAN TAKE TWO.");
    }
    if (AT(8)) say(HUD_MAGPIE,"FOUR DAMS IN ONE PASS.\nTHAT WOULD BE A FIRST.");
    if (flyers_left(SIDE_FOE) <= 1 && flights < (g_skill > 160 ? 3 : 2)){
      int west = !(flights&1);
      flyer_squad(flights == 1 ? KIND_DART : KIND_SPARROW,SIDE_FOE,flights == 1 ? 3 : 4,
                  west ? 2590 : 4250,west ? 3920 : 4250,490,west ? 0 : DEGREES(180),ORDER_FREE,NONE,NULL);
      ++flights;
    }
    goal_mark(KIND_SPARROW,1);
    goal_mark(KIND_DART,1);
    goal_count(0,6+flights*4-(flights >= 2)-flyers_left(SIDE_FOE));
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 1) trench();
  else {
    if (AT(0)){
      mission_start(3570,3800,175,14);
      goal_set(0,"STOP BLOOMS",9);
      int a = flyer_new(KIND_WING,SIDE_US,4270,3970,455,0);
      flyer_name(a,NAME_MAGPIE);
      flyer_order(a,ORDER_FREE,NONE,0);
      flights = 0;
      say(HUD_HERON,"BLOOMS OVER THE CITADEL.\nTHE FLEET HAS YOUR BACK.");
    }
    int left = targets_left(KIND_KETTLE,SIDE_FOE,0);
    goal_count(0,flights*3-left);
    if ((!left || (left == 1 && EVERY(12))) && flights < 3) raid();
    if (goal_full(0)) mission_won();
  }
}

#define ARROWS 9
#define ARROW_STEP 110               /* metres from one to the next */

/* Arrows run along the channel the way that a torpedo should go, until all four dams are open. */
void drydock_draw(struct Frame* f){
  if (mission.phase != 1 || mission.over || breached == 15) return;
  for (int k = 0; k < ARROWS; ++k){
    int x = 2690+k*ARROW_STEP+g_beats*3/2%ARROW_STEP, z = grade(x)/32+22, far;
    if (!in_sight(f,M(x),M(4000),M(z),M(24),&far) || far > M(1100)) continue;
    int tip[3], end[3];
    tip[0] = M(x);
    tip[1] = M(4000);
    tip[2] = M(z);
    end[0] = M(x-17);
    end[2] = M(z);
    for (int side = -1; side < 2; side += 2){
      end[1] = M(4000+side*19);
      sight_line(f,tip,end,900,900,0x4DF,0);
    }
  }
}
