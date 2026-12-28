/* Mission 23. Each watch starts with a new rotor. The wind and blows
 * on the turning vanes drive the rotor either way. Only a hit on
 * the exposed core counts against the Warden. */
#include "mission.h"
#include "giant.h"
#include "king.h"

static int previous;
static int announced;
static int sheltered;                /* what the goal of the second watch says just now: 1: draw him out, 0: stop the rotor */

/* Restore the ordinary wind and silence the works on any exit. */
void duel_shut(void){
  audio_spring(0,0,0);
  day_wind(g_time);
  giant_sleep();
}

/* Set a high approach down the middle of the four towers. */
void duel_open(void){
  mission.middle[0]=KING_COURT_X>>16;
  mission.middle[1]=KING_COURT_Y>>16;
  mission.far=980;
  mission_start(3890,7100,220,90);
  giant_wake(GIANT_KING);
  king_stage(mission.phase);
  if (mission.beats) mission.bonus=-1;
  else mission_clock((g_skill<110 ? 520 : 345)*60,"STORM");
}

/* The new direction matters in the last watch. The mark is upwind
 * for shelter, downwind for lift, just beyond the moving blades. */
static void bank(void){
  int k[3];
  king_key(k);
  int d = g_giant.stage==2 ? 68 : -68;
  int x = (k[0]>>16)+(fx_cos(g_wind.yaw)*d>>14);
  int y = (k[1]>>16)+(fx_sin(g_wind.yaw)*d>>14);
  if (g_giant.open || g_giant.over) mission_mark(0,0,0,0,NULL);
  else mission_mark(0,x,y,mission_over(x,y,35),"WIND");
}

/* The short closing shot is already owned by the giant. Let it finish
 * before the medal page can take over. */
void duel_beat(void){
  struct Giant* g = &g_giant;
  int need=king_needs(mission.phase);
  if (AT(0)){
    previous=fx_min(need,g->hits);
    announced=0;
    if (!mission.phase){
      say(HUD_HERON,"NOBODY HAS COME BACK FROM HIM.\nBONUS FOR A CLEAN HULL.");
      goal_set(0,"STOP THE ROTOR",2);
    } else if (mission.phase==1){
      say(HUD_WARDEN,"THE STONE IS OURS.");
      goal_set(0,"DRAW HIM OUT",need);
      sheltered=1;
    } else {
      say(HUD_MAGPIE,"THE WIND HAS TURNED.\nOVERLOAD HIS ROTOR.");
      goal_set(0,"OVERLOAD IT",2);
    }
  }
  if (AT(0)) goal_count(0,need-previous);
  /* Under his tower the rotor runs on whatever we do. */
  if (mission.phase==1 && !AT(0) && king_sheltered()!=sheltered){
    sheltered=king_sheltered();
    goal_set(0,sheltered ? "DRAW HIM OUT" : "STOP THE ROTOR",need);
    goal_count(0,need-previous);
  }
  /* Whoever has found it by himself is not told. */
  if (AT(14) && mission.phase==0 && king_travel()>230 && previous==need) say(HUD_WREN,"HE RUNS ON THE ROTOR ON HIS BACK.");
  if (AT(30) && mission.phase==0 && previous==need) say(HUD_WREN,"SHOOT THE VANES. THEN THE CORE.");
  if (AT(3) && mission.phase==1) say(HUD_HERON,"AWAY FROM THAT TOWER.\nMAKE HIM FOLLOW YOU.");
  /* The front closes in over the court, even across a restart. */
  mission.storm=fx_clamp(20-mission_time()/900,0,16);
  if (!g->over && !mission_time()){ mission_lost("THE STORM CLOSED IN"); return; }
  /* It is his fight: a pair of Thornlings now and then, Needles only where it is meant to be hard. */
  if (!g->over && EVERY(24) && !AT(0) && flyers_left(SIDE_FOE)<(g_skill>160 ? 3 : 1)){
    int side=mission.phase==1 ? -1 : 1;
    int swarm=g_skill<160 || mission.since/(24*60)&1;
    flyer_squad(swarm ? KIND_SPARROW : KIND_DART,SIDE_FOE,swarm && g_skill>100 ? 2 : 1,3890+side*630,7160,803,
                side>0 ? DEGREES(146) : DEGREES(34),swarm ? ORDER_FREE : ORDER_ATTACK,swarm ? NONE : TARGET_ME,NULL);
  }
  if (me.hull<100 || me.falling) mission.bonus=-1;
  if (g->open && !announced){ mission_shout("CORE EXPOSED"); announced=1; }
  if (!g->open) announced=0;
  int left = g->stage>mission.phase || g->over ? 0 : g->hits;
  if (left<previous){
    mission_points(1750,"CORE");
    previous=left;
    goal_count(0,need-left);
  }
  bank();
  hud.alarm=king_gusts() ? "BREAK AWAY" : NULL;
  if (g->over){
    king_falls();
    mission_bar(NULL,0);
    if (!scene_runs()){
      if (!mission.bonus) mission.bonus=1;
      mission_won();
    }
    return;
  }
  mission_bar("SPIN",king_travel());
  if (king_sheltered()) mission_bar_shield();
  if (g->stage>mission.phase) mission_next();
}

/* The giant submits its own joints, warning strokes and sparks. */
void duel_draw(struct Frame* f){ (void)f; }
