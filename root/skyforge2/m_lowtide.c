/* Low Tide. Each ship has separate bomb targets on deck. A torpedo can hit
 * several of the mounts in a single run along the keel. */
#include "mission.h"

static int fleet[3];
static int guns[9];
#define SKIMMERS 10
#define LAUNCH_GAP 8
#define MOLE_HITS 4
static int boats[SKIMMERS];
static int screen;
static int disarmed;
static int impacts;
static int sunk;                     /* skimmers so far; */
static int before;                   /* and those that had been sunk when we fell: they need not come again */

/* A phase restart recreates just its own ships. Keep the first two
 * results through the crossing and any retries of the third phase. */
void lowtide_open(void){
  mission.storm = 12;
  mission.middle[0] = 5820;
  mission.middle[1] = 840;
  mission.far = 2400;
  if (!mission.beats || !mission.phase) disarmed = 0;
  before = mission.beats && mission.phase == 1 ? sunk : 0;
  screen = 0;
  for (int i = 0; i < 3; ++i) fleet[i] = NONE;
}

/* Bring the guns into action at the same deck positions as the model. */
static void launch(int i){
  int u = camp_call(CAMP_FLEET,SIDE_FOE,KIND_SHIP,i);
  fleet[i] = u;
  int t = unit_target(u);
  if (t == NONE) return;
  /* A well placed trench can hit the same keel many times. The armour
   * must survive those hits for the individual guns to matter. */
  g_target[t].bits = TARGET_GROUND | TARGET_HARD;
  g_target[t].hull = g_target[t].hull_most = i == 2 ? 820 : 570;
  g_target[t].reach = M(32);
  for (int j = 0; j < 3; ++j){
    int g = target_new(KIND_SHIP,SIDE_FOE,NONE,i == 2 ? 26 : 18,M(18),200);
    guns[i*3+j] = g;
    if (g != NONE) g_target[g].bits |= TARGET_GOAL | TARGET_GROUND | TARGET_HARD;
  }
}

/* The last hit removes the lock, leaves the hull in the water and
 * stops its patrol. The roll itself continues after the checkpoint. */
static int stopped(int i){
  static int offset[3] = {76,46,-68};
  int u = fleet[i];
  if (u == NONE) return 1;
  int t = unit_target(u), dry = unit_stranded(u), mask = 0;
  for (int j = 0; j < 3; ++j){
    int g = guns[i*3+j];
    if (g == NONE) continue;
    struct Target* q = &g_target[g];
    if (t == NONE || dry || !q->hull){
      if (!q->hull) fx_burst(BLAST_MEDIUM | BLAST_THORN,q->x,q->y,q->z,0,0,0);
      target_gone(g);
      guns[i*3+j] = NONE;
    } else {
      mask |= 1 << j;
      int at[3];
      unit_deck(u,mask,M(offset[j]),at);
      q->x = at[0]; q->y = at[1]; q->z = at[2];
      q->vx = g_target[t].vx; q->vy = g_target[t].vy;
    }
  }
  if (!dry) unit_deck(u,mask,0,NULL);
  if (mask) return 0;
  if (t != NONE){
    disarmed |= 1 << i;
    mission_points(700,"DISARMED");
    mission_deed(g_target[t].x >> 16,g_target[t].y >> 16,g_target[t].z >> 16);
    unit_fire(u,0);
    unit_route(u,NULL,0,0,0);
    g_target[t].bits = TARGET_HIDDEN | TARGET_CLOSED;
  }
  fleet[i] = NONE;
  return 1;
}

/* A torpedo launch heads directly for the feet of the two piers. */
static void torpedo(int i){
  int x = 5960+95*(i%5);
  int way[2] = {M(6040+(i&1)*220),M(1060)};
  int u = unit_new(KIND_SHIP,SIDE_FOE,0,M(x),M(130+70*(i%3)),DEGREES(90));
  boats[i] = u;
  int t = unit_target(u);
  if (t == NONE) return;
  g_target[t].hull = g_target[t].hull_most = 12;
  g_target[t].bits |= TARGET_GOAL;
  unit_route(u,way,1,22,0);
}

/* Two hits are survivable. Keeping the mole intact takes priority over
 * chasing launches which have already run onto the bank. */
static void defend(void){
  if (AT(0)){
    mission_start(5610,760,95,-28);
    mission_mark(0,6150,1060,218,"MOLE");
    goal_set(0,"SKIMMERS",SKIMMERS);
    say(HUD_HERON,"SKIMMERS FROM THE SOUTH!\nFOUR HITS AND WE LOSE THE MOLE.");
    impacts = 0;
    for (int i = 0; i < SKIMMERS; ++i) boats[i] = NONE;
  }
  if (AT(34)) flyer_squad(KIND_SPARROW,SIDE_FOE,3,5650,620,365,0,ORDER_FREE,NONE,NULL);
  int count = before;
  for (int i = before; i < SKIMMERS; ++i){
    if (AT((i-before)*LAUNCH_GAP)) torpedo(i);
    if (mission.since < (i-before)*LAUNCH_GAP*60) continue;
    int t = unit_target(boats[i]);
    if (t != NONE && g_target[t].y >= M(1055)){
      target_hurt(t,g_target[t].hull,NONE,HOW_RAM);
      ++impacts;
      t = NONE;
    }
    /* A later launch may reuse the slot of an earlier wreck. Retire
     * the reference before it can count the new arrival twice. */
    if (t == NONE || unit_stranded(boats[i])){
      boats[i] = NONE;
      ++count;
    }
  }
  int mole = g_skill < 110 ? MOLE_HITS+3 : MOLE_HITS;
  mission_guard("MOLE",(mole-impacts)*256/mole);
  goal_count(0,count);
  sunk = count;
  if (impacts >= mole) mission_failed("MOLE DESTROYED");
  else if (goal_full(0)) mission_next();
}

/* How many of the turrets first..last are out of the fight. */
static int silent(int first, int last){
  int n = 0;
  for (int j = first; j <= last; ++j) if (guns[j] == NONE) ++n;
  return n;
}

/* Each ship can be disabled by either method independently. */
void lowtide_beat(void){
  if (!mission.phase){
    if (AT(0)){
      mission_start(5200,1700,120,210);
      goal_set(0,"MANTA TURRETS",6);
      launch(0);
      launch(1);
      say(HUD_HERON,"BOMB THEIR GUNS. RUN A TORPEDO\nALONG THE SPINE.");
    }
    if (AT(23)) flyer_squad(KIND_SPARROW,SIDE_FOE,4,5320,1290,410,DEGREES(255),ORDER_FREE,NONE,NULL);
    if (AT(9)) say(HUD_MAGPIE,"STRIP ALL THREE OF THEIR GUNS.\nLEAVE THE HULLS INTACT.");
    stopped(0);
    stopped(1);
    goal_count(0,silent(0,5));
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 1) defend();
  else {
    if (AT(0)){
      mission_guard(NULL,0);
      mission_start(6130,910,120,-25);
      launch(2);
      int a = flyer_new(KIND_WING,SIDE_US,6380,970,387,0);
      flyer_name(a,NAME_WREN);
      flyer_order(a,ORDER_FREE,NONE,0);
      screen = 0;
      goal_set(0,"ALPHA TURRETS",3);
      flyer_squad(KIND_DART,SIDE_FOE,2,7380,940,350,DEGREES(180),ORDER_GUARD,unit_target(fleet[2]),NULL);
      say(HUD_HERON,"ALPHA MANTA TO THE EAST.\nSHE HAS COMPANY.");
    }
    int down = stopped(2);
    int n = silent(6,8);
    goal_count(0,n);
    if (n && !screen && !down){
      screen = n;
      flyer_squad(KIND_SPARROW,SIDE_FOE,2,6860,1350,390,DEGREES(-90),ORDER_FREE,NONE,NULL);
    }
    if (down){
      mission.bonus = disarmed == 7 ? 1 : -1;
      mission_won();
    }
  }
}

/* The mounts are drawn on their own ships by the ground renderer. */
void lowtide_draw(struct Frame* f){ (void)f; }
