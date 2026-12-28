/* Razor owns three clutches. An empty clutch cannot repair a ship.
 * During the dive the shield is closed, but on the ground even a
 * single hit will break the repair circuit. Each field is a checkpoint. */
#include "mission.h"
#include "spark.h"

#define THIRD 68
#define LAST_STAND 23
#define REPAIR 720

static int field_x[3] = {526,1450,2830};
static int field_y[3] = {3740,4740,3590};
static int razor;
static int retreat;
static int repair_hull;
static int spent;
static int slot_was;                 /* his slot, for the end, */
static int fallen;                   /* and whether that has come */

/* Recreate only the current ship after a fall. Old clutches stay closed. */
void razor_open(void){
  mission.middle[0] = 1650;
  mission.middle[1] = 4100;
  mission.far = 2180;
  razor = NONE;
  spent = fallen = slot_was = 0;
}

/* Marker and orders change together so the HUD points at the vulnerable
 * end of the circuit even before the player sees the repair field. */
static void attack(struct Target* t){
  retreat = 0;
  t->bits = TARGET_LOCKS | TARGET_GOAL;
  flyer_order(razor,ORDER_ATTACK,TARGET_ME,0);
  flyer_speed(razor,95+8*mission.phase);
  goal_set(0,"RAZOR",0);
  mission_clock(0,NULL);
  mission_mark(0,0,0,0,NULL);
}

/* Start each round with a fresh field, retaining any damage beyond the
 * last third on a continuous run. A checkpoint starts at the threshold. */
static void round_start(int k){
  int x = 1500, y = 4300;
  if (k){
    x = field_x[k-1]+120;
    y = field_y[k-1]+350;
  }
  mission_start(x,y,150,270);
  camp_open(CAMP_FIELD_W+k,SIDE_FOE);
  if (razor == NONE){
    razor = flyer_new(KIND_ACE,SIDE_FOE,x,y-870,mission_over(x,y-870,208),DEGREES(90));
    flyer_name(razor,NAME_RIVET);
    int slot = flyer_target(razor);
    if (slot == NONE) return;
    struct Target* t = &g_target[slot];
    t->hull_most = 3*THIRD + LAST_STAND;
    t->hull = (3-k)*THIRD+LAST_STAND;
    t->worth = 2500;
    t->reach = M(14);
  }
  int slot = flyer_target(razor);
  if (slot == NONE) return;
  attack(&g_target[slot]);
  spent = 0;
  if (!k){
    say(HUD_HERON,"HE RAMS WHATEVER HE HATES.\nROLL, AND LET HIM PASS.");
    flyer_squad(KIND_SPARROW,SIDE_FOE,2,x+60,y-680,mission_over(x,y-680,175),DEGREES(90),ORDER_FREE,NONE,NULL);
  } else {
    /* Each fresh clutch sends a guard to cover the next retreat. */
    int fx = field_x[k], fy = field_y[k];
    flyer_squad(KIND_SPARROW,SIDE_FOE,g_skill<110 ? 1 : 2,fx,fy,mission_over(fx,fy,190),DEGREES(180),ORDER_FREE,NONE,NULL);
    if (k == 1) say(HUD_RAZOR,"YOU CUT. I GROW.");
    else say(HUD_HERON,"LAST CLUTCH. EAST OF THE RIVER.");
  }
}

/* A failed repair sends Razor back to fight. The last time he has
 * only one blade left and can still ram us before the finishing blow. */
static void deny(struct Target* t, int depot){
  int gun = camp_unit(CAMP_FIELD_W+mission.phase,KIND_FLAK,0);
  if (gun != NONE) unit_fire(gun,0);
  if (depot != NONE) g_target[depot].bits &= ~TARGET_GOAL;
  mission_clock(0,NULL);
  mission_mark(0,0,0,0,NULL);
  mission_points(1700,"REPAIR DENIED");
  if (mission.phase < 2){
    mission_next();
  } else {
    spent = 1;
    attack(t);
    say(HUD_RAZOR,"ONE BLADE IS ENOUGH.");
    spark_burst(t->x,t->y,t->z,PER_BEAT(3200),19,72,230,0xF6E,SPARK_LIGHT);
  }
}

/* The dive is shielded only until touchdown. A destroyed depot interrupts
 * the dive immediately, including one destroyed on the opening pass. */
void razor_beat(void){
  int k = mission.phase;
  if (AT(0)) round_start(k);
  int slot = flyer_target(razor);
  if (slot == NONE){
    if (razor == NONE){
      mission_lost("RAZOR OUT OF RANGE");
      return;
    }
    if (mission.bonus >= 0) mission.bonus = 1;
    if (g_target[slot_was].kind == KIND_ACE && !fallen){
      fallen = 1;
      say_now(HUD_RAZOR,"CUT ME DOWN.\nSEE WHAT GROWS.");
    }
    if (mission_downfall(slot_was)) mission_won();
    return;
  }
  slot_was = slot;
  struct Target* t = &g_target[slot];
  mission_bar(retreat == 1 ? "SHIELD UP" : "RAZOR",t->hull*256/t->hull_most);
  if (retreat == 1) mission_bar_shield();
  /* He is never alone for long. */
  if (EVERY(22) && !AT(0) && flyers_left(SIDE_FOE) < 2 && g_skill > 100)
    flyer_squad(KIND_SPARROW,SIDE_FOE,2,field_x[k],field_y[k],mission_over(field_x[k],field_y[k],210),DEGREES(180),ORDER_FREE,NONE,NULL);
  if (!k && AT(9) && !retreat) say(HUD_MAGPIE,"I CAN SEE ONE OF HIS CLUTCHES,\nDUE WEST.");
  if (spent || t->hull > (2-k)*THIRD+LAST_STAND) return;
  int depot = unit_target(camp_unit(CAMP_FIELD_W+k,KIND_DEPOT,0));
  if (depot == NONE){
    deny(t,NONE);
    return;
  }
  if (!retreat){
    retreat = 1;
    t->bits = TARGET_CLOSED;
    t->lock = 0;
    g_target[depot].bits |= TARGET_GOAL;
    flyer_order(razor,ORDER_DOCK,field_x[k],field_y[k]);
    goal_set(0,"BREAK CLUTCH",0);
    if (k == 0) say(HUD_HERON,"HIT THE CLUTCH OR HIT RAZOR\nWHEN HE LANDS.");
    else say(HUD_MAGPIE,"HE IS GOING DOWN TO FEED.");
    return;
  }
  /* Where it is, unless one has it in the sight already. */
  mission_mark(0,arms.target == depot ? 0 : field_x[k],field_y[k],mission_over(field_x[k],field_y[k],14),"CLUTCH");
  if (retreat == 1){
    if (t->vx || t->vy || t->vz) return;
    retreat = 2;
    repair_hull = t->hull;
    mission_clock(REPAIR,"REPAIR");
    t->bits = TARGET_LOCKS | TARGET_GOAL;
    goal_set(0,"CLUTCH OR RAZOR",0);
  }
  if (t->hull < repair_hull){
    deny(t,depot);
    return;
  }
  if (!mission_time()){
    mission.bonus = -1;
    t->hull += THIRD;
    g_target[depot].bits &= ~TARGET_GOAL;
    attack(t);
    say(HUD_RAZOR,"WHOLE AGAIN.");
  }
}

/* Light flows from the clutch to the hovering ship during repairs. */
void razor_draw(struct Frame* f){
  int slot = flyer_target(razor);
  if (retreat != 2 || slot == NONE || mission.since < 0) return;
  int depot = unit_target(camp_unit(CAMP_FIELD_W+mission.phase,KIND_DEPOT,0));
  if (depot == NONE) return;
  struct Target* a = &g_target[depot];
  struct Target* b = &g_target[slot];
  int from[3], to[3];
  from[0] = a->x;
  from[1] = a->y;
  from[2] = a->z;
  to[0] = b->x;
  to[1] = b->y;
  to[2] = b->z;
  stroke_add(f,from,to,640,230,0xF5D,STROKE_LIGHT);
  int k = g_beats & 31;
  glow_add(f,a->x+(b->x-a->x)/32*k,a->y+(b->y-a->y)/32*k,a->z+(b->z-a->z)/32*k,1250,0xFEF,GLOW_ROUND);
}
