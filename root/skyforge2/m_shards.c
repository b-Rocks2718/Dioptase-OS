/* The two Shards share a repair beam. A pass through it, a ridge
 * between the ships or fresh hits on both ends interrupt the repair.
 * Once both shells crack they close together around a single core. */
#include "mission.h"
#include "spark.h"

#define HALF_HULL 154
#define CRACK 30
#define CORE_HULL 311
#define LINK_RANGE M(530)
#define CUT_DISTANCE 31
#define BOTH_HIT 180

static int shard[2];
static int wren;
static int cracked;
static int cracks;                   /* bits: which half; what is broken stays broken when we fall */
static int link_on;
static int break_time;
static int recent[2];
static int join_time;
static int meet[3];

/* Recreate the link and the wingman from the current checkpoint. */
void shards_open(void){
  mission.middle[0] = 3800;
  mission.middle[1] = 2300;
  mission.far = 2070;
  shard[0] = shard[1] = wren = NONE;
  link_on = break_time = join_time = 0;
  if (!mission.beats || mission.phase != 1) cracks = 0;
  cracked = (cracks & 1) + (cracks >> 1);
  recent[0] = recent[1] = 0;
}

/* A half retains its name and location when the opening pass ends. */
static int half_ship(int i, int x, int y, int z){
  int who = flyer_new(KIND_ACE,SIDE_FOE,x,y,z,DEGREES(270));
  int slot = flyer_target(who);
  if (slot == NONE) return NONE;
  flyer_name(who,i ? NAME_CRANK : NAME_COG);
  struct Target* t = &g_target[slot];
  t->reach = M(14);
  t->hull = t->hull_most = HALF_HULL;
  t->bits |= TARGET_GOAL;
  flyer_speed(who,92);
  return who;
}

/* Wren starts at the player's wing and breaks away to pursue threats. */
static void escort(void){
  struct Bird* b = &me.bird;
  wren = flyer_new(KIND_WING,SIDE_US,(b->x>>16)+60,b->y>>16,(b->z>>16)+30,b->yaw);
  flyer_name(wren,NAME_WREN);
  flyer_order(wren,ORDER_KEEP,NONE,1);
}

/* Project the player onto the segment in whole metres. The projection
 * must be between the ships, so buzzing either nose alone is not a cut. */
static int crosses(struct Target* a, struct Target* b){
  int x = (b->x-a->x)>>16, y = (b->y-a->y)>>16, z = (b->z-a->z)>>16;
  int u = (me.bird.x-a->x)>>16, v = (me.bird.y-a->y)>>16, w = (me.bird.z-a->z)>>16;
  int length = x*x+y*y+z*z;
  int along = x*u+y*v+z*w;
  if (length < 900 || along <= 0 || along >= length) return 0;
  int k = fx_muldiv(along,256,length);
  u -= x*k>>8;
  v -= y*k>>8;
  w -= z*k>>8;
  return u*u+v*v+w*w < CUT_DISTANCE*CUT_DISTANCE;
}

/* Sample the beam against the actual surface including ridges. */
static int obstructed(struct Target* a, struct Target* b){
  for (int i = 1; i < 8; ++i){
    int x = a->x+(b->x-a->x)/8*i, y = a->y+(b->y-a->y)/8*i;
    if (land_surface(x,y) > a->z+(b->z-a->z)/8*i) return 1;
  }
  return 0;
}

/* Recharge only while both ships can supply power. Wren can create
 * the second opening, but the risky crossing earns the medal bonus. */
static void beam(struct Target* a, struct Target* b){
  if (a->flash) recent[0] = BOTH_HIT;
  if (b->flash) recent[1] = BOTH_HIT;
  for (int i = 0; i < 2; ++i) if (recent[i]) --recent[i];
  if (break_time) --break_time;
  link_on = !break_time && fx_hypot3(b->x-a->x,b->y-a->y,b->z-a->z) < LINK_RANGE;
  if (!link_on) return;
  int cut = crosses(a,b);
  if (cut || (recent[0] && recent[1]) || (!(mission.since & 7) && obstructed(a,b))){
    link_on = 0;
    break_time = 570;
    recent[0] = recent[1] = 0;
    if (cut){
      mission.bonus = 1;
      /* The jet intercepts the charge that would repair the pair. */
      struct Target* me_slot = &g_target[TARGET_ME];
      me_slot->hull = fx_min(me_slot->hull_most,me_slot->hull+22);
    }
    mission_shout("LINK CUT");
    mission_points(450,"");
    fx_burst(BLAST_MEDIUM | BLAST_THORN,(a->x+b->x)/2,(a->y+b->y)/2,(a->z+b->z)/2,0,0,0);
    return;
  }
  if (mission.phase == 1 && !(mission.since % 30)){
    if (a->hull < HALF_HULL) ++a->hull;
    if (b->hull < HALF_HULL) ++b->hull;
  }
}

/* Keep the first link level with the incoming jet. If the player
 * misses it, the pair comes around and tries again. */
static void opening(void){
  if (AT(0)){
    mission_start(3800,1700,220,90);
    escort();
    for (int i = 0; i < 2; ++i){
      int x = 3690+i*220;
      int z = (me.bird.z>>16)+5;
      shard[i] = half_ship(i,x,2770,z);
      int route[6];
      route[0] = route[3] = M(x);
      route[1] = M(1440);
      route[4] = M(2930);
      route[2] = route[5] = M(z);
      flyer_order(shard[i],ORDER_ROUTE,air_route(route,2),-2);
    }
    goal_set(0,"CUT THE LINK",0);
    say(HUD_WREN,"FLY THROUGH THE SPARKS.\nOR HIT BOTH ENDS.");
  }
  if (AT(10)) say(HUD_HERON,"BOTH SHIPS, WITHIN THREE SECONDS.");
  if (break_time || cracked) mission_next();
}

/* Close both shells and arc towards a shared point. This is a short
 * transition, not a third target that the player must shoot. */
static void converge(struct Target* a, struct Target* b){
  if (!join_time){
    meet[0] = (a->x+b->x)/2;
    meet[1] = (a->y+b->y)/2;
    meet[2] = fx_max((a->z+b->z)/2,land_surface(meet[0],meet[1])+M(80));
    int path = air_route(meet,1);
    for (int i = 0; i < 2; ++i) flyer_order(shard[i],ORDER_ROUTE,path,1);
    link_on = 0;
    goal_set(0,"KEEP CLEAR",0);
    say(HUD_SHARD_A,"WE WERE TWO.");
  }
  if (++join_time >= 145 || fx_hypot3(a->x-b->x,a->y-b->y,a->z-b->z) < M(48)){
    flyer_withdraw(shard[0]);
    flyer_withdraw(shard[1]);
    fx_burst(BLAST_LARGE | BLAST_THORN,meet[0],meet[1],meet[2],0,0,0);
    mission_next();
  }
}

/* Shield each damaged half as soon as it reaches the joining threshold. */
static void duel(void){
  if (AT(0)){
    mission_start(3800,1690,210,90);
    if (shard[0] == NONE){
      escort();
      for (int i = 0; i < 2; ++i) shard[i] = half_ship(i,3670+i*260,2520,(me.bird.z>>16)+30);
    }
    for (int i = 0; i < 2; ++i){
      flyer_order(shard[i],ORDER_ATTACK,TARGET_ME,0);
      int t = flyer_target(shard[i]);
      if (cracks >> i & 1 && t != NONE) g_target[t].hull = CRACK;
    }
    flyer_order(wren,ORDER_ATTACK,flyer_target(shard[1]),0);
    goal_set(0,"BREAK SHELLS",2);
    say(HUD_SHARD_B,"ONE BLEEDS. ONE MENDS.");
  }
  if (AT(9) && flyer_target(wren) != NONE){
    int w = flyer_target(wren);
    target_hurt(w,fx_max(0,g_target[w].hull-4),flyer_target(shard[1]),HOW_GUN);
    flyer_order(wren,ORDER_LEAVE,NONE,0);
    /* A patrol joins the fight as Wren breaks away. */
    flyer_squad(KIND_SPARROW,SIDE_FOE,2,4050,2640,mission_over(4050,2640,235),DEGREES(240),ORDER_FREE,NONE,NULL);
    say(HUD_WREN,"I TOOK A HIT. GOING LOW.");
  }
  int a = flyer_target(shard[0]), b = flyer_target(shard[1]);
  if (a == NONE || b == NONE){
    flyer_withdraw(shard[0]);
    flyer_withdraw(shard[1]);
    join_time = 0;
    mission_next();
    return;
  }
  struct Target* left = &g_target[a];
  struct Target* right = &g_target[b];
  /* A cracked half cannot shoot through its shield. It withdraws
   * to a holding pattern while the other half fights alone. */
  for (int i = 0; i < 2; ++i){
    struct Target* t = i ? right : left;
    if (t->hull > CRACK || (t->bits & TARGET_CLOSED)) continue;
    t->bits = TARGET_CLOSED;
    cracks |= 1 << i;
    fx_burst(BLAST_LARGE | BLAST_THORN,t->x,t->y,t->z,0,0,0);
    me.shake = fx_max(me.shake,120);
    int orbit[9];
    for (int j = 0; j < 3; ++j){
      orbit[j*3] = t->x+BYDIR(M(235),fx_cos(j*DEGREES(120)));
      orbit[j*3+1] = t->y+BYDIR(M(235),fx_sin(j*DEGREES(120)));
      orbit[j*3+2] = t->z+M(55);
    }
    flyer_order(shard[i],ORDER_ROUTE,air_route(orbit,3),-3);
  }
  int broken = (left->bits == TARGET_CLOSED)+(right->bits == TARGET_CLOSED);
  if (broken > cracked) mission_points((broken-cracked)*1200,"SHELL");
  cracked = broken;
  goal_count(0,cracked);
  int whole = left->hull+right->hull;
  mission_bar(link_on && whole < 2*HALF_HULL ? "THEY MEND" : "SHARDS",whole*128/HALF_HULL);
  if (cracked == 2) converge(left,right);
}

static int slot_was;                 /* of the joined ship, for its end */

/* The joined ship has a larger silhouette but can turn at full speed.
 * Wren rejoins from the player's wing after the first solo exchange. */
static void united(void){
  if (AT(0)){
    mission_start(3800,1660,240,90);
    if (!join_time){
      meet[0] = M(3800);
      meet[1] = M(2530);
      meet[2] = me.bird.z+M(50);
    }
    link_on = 0;
    shard[0] = half_ship(0,meet[0]>>16,meet[1]>>16,meet[2]>>16);
    flyer_join(shard[0]);
    flyer_speed(shard[0],116);
    int t = flyer_target(shard[0]);
    if (t == NONE) return;
    g_target[t].hull = g_target[t].hull_most = CORE_HULL;
    g_target[t].worth = 3700;
    flyer_order(shard[0],ORDER_ATTACK,TARGET_ME,0);
    goal_set(0,"BREAK CORE",0);
    flyer_squad(KIND_SPARROW,SIDE_FOE,2,(meet[0]>>16)+230,meet[1]>>16,(meet[2]>>16)+92,ANGLE_HALF,ORDER_FREE,NONE,NULL);
    say(HUD_SHARD_B,"WE ARE ONE.");
  }
  if (AT(10)){
    int w = flyer_target(wren);
    if (w != NONE && g_target[w].kind == KIND_WING) flyer_withdraw(wren);
    escort();
    say(HUD_WREN,"STILL FLYING. STILL TWO OF US.");
  }
  int slot = flyer_target(shard[0]);
  if (slot == NONE){
    if (mission_downfall(slot_was)) mission_won();
    return;
  }
  slot_was = slot;
  mission_bar("CORE",g_target[slot].hull*256/CORE_HULL);
}

/* Hits on both ends in the current beat are available before checking
 * whether the beam has survived. */
void shards_beat(void){
  if (mission.phase < 2 && !cracked && !AT(0)){
    int a = flyer_target(shard[0]), b = flyer_target(shard[1]);
    if (a != NONE && b != NONE) beam(&g_target[a],&g_target[b]);
    else cracked = 1;
  } else link_on = 0;
  if (mission.phase == 0) opening();
  else if (mission.phase == 1) duel();
  else united();
}

/* The white pulse travels both ways, between the actual moving ends. */
void shards_draw(struct Frame* f){
  if (!link_on) return;
  int a = flyer_target(shard[0]), b = flyer_target(shard[1]);
  if (a == NONE || b == NONE) return;
  struct Target* l = &g_target[a];
  struct Target* r = &g_target[b];
  int p[3], q[3];
  p[0] = l->x;
  p[1] = l->y;
  p[2] = l->z;
  q[0] = r->x;
  q[1] = r->y;
  q[2] = r->z;
  stroke_add(f,p,q,1180,1180,0xF3B,STROKE_LIGHT);
  stroke_add(f,p,q,720,720,0xA18,STROKE_COVERS);
  stroke_add(f,p,q,240,240,0xFEF,STROKE_COVERS);
  for (int i = 0; i < 2; ++i){
    int u = g_beats & 63;
    if (i) u = 63-u;
    glow_add(f,p[0]+(q[0]-p[0])/64*u,p[1]+(q[1]-p[1])/64*u,p[2]+(q[2]-p[2])/64*u,1550,0xFEF,GLOW_ROUND);
  }
}
