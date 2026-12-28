/* The Lantern follows the hot river from the crater to the sea. A living
 * escort target, she can regain light between attacks. Each broken dam
 * stays open across a retry. The glow marks her even in a dark ravine. */
#include "mission.h"
#include "figures.h"
#include "spark.h"
#include "water.h"

#define LANTERN_HULL 100
#define DRIFT_STEP (M(18)/60)
#define LAST_BEND 18
static short river[38] = {
  7050,3700, 6920,3570, 6860,3520, 6726,3431, 6650,3380, 6525,3370,
  6384,3359, 6325,3357, 6298,3305, 6258,3234, 6200,3140, 6010,3060,
  5880,2910, 5830,2790, 5510,2440, 5598,2160, 5310,1940, 5250,1610, 4890,1100
};
static int light;
static int bend;
static int dim;
static int quiet;
static int low[2];
static int opened;
#define PACK 6                        /* so many of theirs in the air, before two more join them */

/* Sample a short line across the channel, allowing off-centre bomb hits. */
static int sill(int gate){
  int n = gate ? 8 : 1;
  int cx = river[n*2]/4, cy = river[n*2+1]/4;
  int h = HEIGHT(900);
  for (int i = -3; i <= 3; ++i){
    int at = LAND_AT(cx+i,cy-(gate ? i/2 : i));
    h = fx_min(h,g_ground[at]);
  }
  return h;
}

/* The sleeping figure at the pool gives way to the moving one. Every
 * checkpoint starts on the safe side of its own dam. */
void longway_open(void){
  st.giants |= 1<<GIANT_BELL;
  mission.middle[0] = 6100;
  mission.middle[1] = 2650;
  mission.far = 2350;
  if (!mission.beats){
    opened = 0;
    low[0] = sill(0);
    low[1] = sill(1);
  }
  bend = !mission.phase ? 0 : mission.phase == 1 ? 7 : 13;
  dim = quiet = 0;
  light = target_new(KIND_FRIEND,SIDE_US,NONE,LANTERN_HULL,M(38),0);
  if (light == NONE) return;
  struct Target* t = &g_target[light];
  t->x = M(river[bend*2]);
  t->y = M(river[bend*2+1]);
  t->z = land_surface(t->x,t->y)+M(18);
  t->bits = 0;
}

/* Follow the grade over the live surface. Slow to a hover before a
 * blocked bend. The target velocity is also used by the attacking pilots. */
static void drift(struct Target* t){
  int stop = mission.phase == 0 ? 7 : mission.phase == 1 ? 13 : LAST_BEND;
  int dx = M(river[2*bend+2])-t->x;
  int dy = M(river[2*bend+3])-t->y;
  int far = fx_hypot(dx,dy);
  int blocked = (bend == 0 && !(opened&1)) || (bend == 7 && !(opened&2));
  t->vx = t->vy = 0;
  if (!blocked || far > M(65)){
    t->vx = far <= DRIFT_STEP ? dx : fx_muldiv(dx,DRIFT_STEP,far);
    t->vy = far <= DRIFT_STEP ? dy : fx_muldiv(dy,DRIFT_STEP,far);
    t->x += t->vx;
    t->y += t->vy;
    if (far <= DRIFT_STEP) ++bend;
  }
  int z = land_surface(t->x,t->y)+M(18);
  t->vz = fx_clamp(z-t->z,-CM(32),CM(60));
  t->z += t->vz;
  if (!(mission.since&7)) mission_mark(0,t->x>>16,t->y>>16,t->z>>16,"LANTERN");
  if (bend == stop){
    if (stop != LAST_BEND) mission_next();
    else {
      if (!mission.bonus) mission.bonus = 1;
      say_now(HUD_WREN,"LOOK AT HER GO.");
      mission_won();
    }
  }
}

/* Attack in small flights from the direction of the next bend. Later groups
 * dive straight for the Lantern while the others draw the escort away. */
static void hunters(struct Target* t){
  int gap = g_skill < 110 ? 12 : 11;
  int k = mission.since/(gap*60);
  /* The next ones wait until some of those that are there have fallen. */
  if (!EVERY(gap) || flyers_left(SIDE_FOE) > PACK-2) return;
  int x = (t->x>>16)-470, y = (t->y>>16)+(k&1 ? 300 : -340);
  int z = fx_max((t->z>>16)+150,mission_over(x,y,90));
  int kind = k%3 == 1 ? KIND_DART : k%3 == 2 ? KIND_SPARROW : KIND_WASP;
  flyer_squad(kind,SIDE_FOE,2,x,y,z,DEGREES(k&1 ? -30 : 34),ORDER_ATTACK,light,NULL);
  if (k%2 == 0) flyer_squad(KIND_SPARROW,SIDE_FOE,2,x,y+140,z+30,0,ORDER_FREE,NONE,NULL);
}

/* Track both the original crest and the amount of light still visible. */
void longway_beat(void){
  if (light == NONE || !g_target[light].hull){
    mission_failed("THE LIGHT WENT OUT");
    return;
  }
  struct Target* t = &g_target[light];
  int phase = mission.phase;
  if (AT(0)){
    if (phase == 0){
      mission_start(6900,3800,120,200);
      say(HUD_HERON,"OPEN THE CRATER WITH BOMBS.\nKEEP THE LANTERN BRIGHT.");
    } else if (phase == 1){
      mission_start(6520,3600,123,226);
      say(HUD_WREN,"THEY DAMMED THE SOUTH FORK.\nI WILL COVER YOUR BOMB RUN.");
      int w = flyer_new(KIND_WING,SIDE_US,6600,3440,504,DEGREES(225));
      flyer_name(w,NAME_WREN);
      flyer_order(w,ORDER_GUARD,light,0);
    } else {
      mission_start(6090,3050,133,235);
      say(HUD_HERON,"CLEAR TO THE SEA.\nWATCH FOR NEEDLES BELOW THE RIDGE.");
    }
    if (phase < 2){
      int n = phase ? 8 : 1;
      goal_set(0,"BOMB DAM",1);
      mission_mark(1,river[n*2],river[n*2+1],low[phase]/32+2,"BOMB");
    }
    goal_set(1,"ESCORT LANTERN",0);
  }
  if (phase < 2 && !goal_full(0) && ((opened&(1<<phase)) || sill(phase) < low[phase]-HEIGHT(4))){
    opened |= 1<<phase;
    goal_count(0,1);
    mission_mark(1,0,0,0,NULL);
    mission_points(350,"OPEN CHANNEL");
  }
  if (!phase && AT(9)) say(HUD_MAGPIE,"KEEP HER ABOVE TWO THIRDS.\nI WANT TO SEE HER SHINE.");
  if (t->flash) quiet = 0;
  else if (++quiet > (g_skill < 110 ? 90 : 150) && !(g_ticks & (g_skill < 110 ? 3 : 7)) && t->hull < LANTERN_HULL) ++t->hull;
  dim = t->hull < LANTERN_HULL*2/3;
  if (dim && !mission.bonus){
    mission.bonus = -1;
    say(HUD_MAGPIE,"SHE IS FADING. GIVE HER A MOMENT.");
  }
  mission_guard("LIGHT",t->hull*256/LANTERN_HULL);
  hunters(t);
  drift(t);
}

/* Pulse at the same cadence as the dormant animal, dimming the rings
 * as her health falls. */
void longway_draw(struct Frame* f){
  if (light == NONE) return;
  struct Target* t = &g_target[light];
  if (!t->hull || !in_sight(f,t->x,t->y,t->z,M(130),NULL)) return;
  int act = dim ? THE_BELL_DIM : THE_BELL_PULSE;
  int step = g_beats/16;
  struct FigureDraw* d = figure_add(f,FIG_THE_BELL,figure_wave(FIG_THE_BELL,act,step),t->x,t->y,t->z);
  d->pose2 = (short)figure_wave(FIG_THE_BELL,act,step+1);
  d->mix = (short)((g_beats&15)*16);
  d->lamps = dim ? 3 : 15;
  d->shine = dim ? 96 : 230;
  if (t->flash){ d->look = LOOK_TINTED; d->tint = 0xFFF; d->much = 170; }
}
