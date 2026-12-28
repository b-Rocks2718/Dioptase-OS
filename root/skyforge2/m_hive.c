/* The hive ship moves as one rigid body. Only live organs occupy a
 * target slot. Four eyes guard it. Once it is blind it sows: a dozen
 * seeds drift down on the city, and each that lands hatches a crawler.
 * Then come three sacs, each of which exposes the next one, and the
 * final descent exposes the bridge and both engines. */
#include "mission.h"
#include "figure_format.h"
#include "figures.h"
#include "spark.h"

#define LOOKS 0                      /* its phases */
#define SOWS 1
#define SACS 2
#define FALLS 3

#define EYES 4
#define SAC 4
#define PORT 7
#define STARBOARD 8
#define BRIDGE 9
#define ORGANS 10
#define MAST_X 5380
#define MAST_Y 4140
#define FALL_TIME 4140
#define PLUNGE_TIME 540             /* nine seconds to clear the camp */
#define PLUNGE_SPEED CM(210)
#define SAC_HULL 122
#define EYE_HULL 46

/* A seed hangs under its own small flower and glides to a street. */
#define SEEDS 12
#define SEED_HULL 5
#define SEED_EVERY 128               /* beats from one to the next */
#define SEED_SINKS PER_BEAT(840)
#define SEED_GLIDES PER_BEAT(2900)
#define SEEDS_MOST 7                 /* so many may not land */
struct Seed {
  int slot;                          /* NONE: still in the ship, or done with */
  int x;
  int y;
  int z;
  int to_x;
  int to_y;
};
static struct Seed seed[SEEDS];
static int sown, caught, landed;     /* kept across a fall of ours */

/* Local coordinates follow the attachment points of the shell, with
 * the fourth eye on the underside forward of the bridge. */
static short organ[10][3] = {
  {52,0,34},{-52,0,34},{-20,0,-38},{79,0,-25},
  {82,0,0},{0,0,0},{-82,0,0},
  {-10,38,-18},{-10,-38,-18},{36,0,-31}
};
static int slot[ORGANS];
static int flash[EYES];
static int blind;                    /* bits: eyes that are out */
static int hx, hy, hz, heading;
static int burst_sacs;
static int engines;
static int bridge_down;
static int falling;
static int crashed;

/* Reconstruct a plausible place above the sea wall for each checkpoint. */
void hive_open(void){
  static int places[4] = {3160,3400,3400,3630};
  mission.middle[0] = 4560;
  mission.middle[1] = 3610;
  mission.far = 2200;
  hx = M(4300);
  hy = M(places[mission.phase]);
  hz = M(544);
  heading = DEGREES(27);
  /* What has been put out stays out. */
  if (!mission.beats) blind = 0;
  if (mission.phase < SACS) burst_sacs = 0;
  if (mission.phase == FALLS) burst_sacs = 3;
  /* Whatever was in the air when we fell is sown once more. */
  if (mission.phase != SOWS) sown = caught = landed = 0;
  sown = caught+landed;
  for (int i = 0; i < SEEDS; ++i) seed[i].slot = NONE;
  engines = bridge_down = falling = crashed = 0;
  for (int i = 0; i < ORGANS; ++i) slot[i] = NONE;
  for (int i = 0; i < EYES; ++i) flash[i] = 0;
}

/* Measure velocity from consecutive transformed points so the sight
 * also leads the outer organs correctly while the ship turns. */
static void position(int i, int fresh){
  struct Target* t = &g_target[slot[i]];
  int c = fx_cos(heading), s = fx_sin(heading);
  int x = hx + (organ[i][0]*c-organ[i][1]*s)*4;
  int y = hy + (organ[i][0]*s+organ[i][1]*c)*4;
  int z = hz + M(organ[i][2]);
  if (!fresh){
    t->vx = x-t->x;
    t->vy = y-t->y;
    t->vz = z-t->z;
  }
  t->x = x;
  t->y = y;
  t->z = z;
}

/* Nothing else is targetable under an unopened shell. */
static void expose(int i, int hull, int reach, int worth){
  int t = target_new(KIND_AIRSHIP,SIDE_FOE,i,hull,M(reach),worth);
  if (t == NONE) return;
  slot[i] = t;
  g_target[t].bits |= TARGET_GOAL;
  position(i,1);
}

/* Every eye charges for half a second, then fires three violet bolts.
 * The four attacks are staggered so that a single roll can beat a volley. */
static void eye(int i, struct Target* t){
  int beat = (mission.since+95*i)%(g_skill<110 ? 380 : 300);
  flash[i] = beat < 48;
  if (beat != 30 && beat != 38 && beat != 46) return;
  if (fx_near_hypot(t->x-me.bird.x,t->y-me.bird.y) > M(520)) return;
  int from[3], at[3];
  from[0] = t->x;
  from[1] = t->y;
  from[2] = t->z;
  int time = shot_lead(from,NULL,PER_BEAT(24000),TARGET_ME,at);
  if (time) shot_new(SHOT_GUN,slot[i],t->x,t->y,t->z,(at[0]-t->x)/time,(at[1]-t->y)/time,(at[2]-t->z)/time,NONE);
}

/* The wreck needs its bridge disabled to stop firing. The engines are
 * optional. Each one lost slews it farther to the east, away from town. */
static void descent(void){
  int remaining = fx_max(1,falling);
  int x = M(4310+535*engines);
  int y = M(4140);
  if (bridge_down && !engines) y = M(3840);
  /* Without either engine the ruptured hull plunges along the last
   * course. Repeated flashes show where the falling mass is going. */
  int plunging = bridge_down && engines == 2;
  int speed = plunging ? PLUNGE_SPEED : CM(92);
  int dx = fx_clamp((x-hx)/remaining,-speed,speed);
  int dy = fx_clamp((y-hy)/remaining,-speed,speed);
  if (plunging && !(remaining % 34)){
    int length = M(42)*((remaining/34)%5-2);
    fx_burst(BLAST_MEDIUM | BLAST_THORN,hx+BYDIR(length,fx_cos(heading)),hy+BYDIR(length,fx_sin(heading)),hz,dx,dy,0);
  }
  hx += dx;
  hy += dy;
  if (dx || dy) heading += fx_clamp(fx_turn(heading,fx_atan2(dy,dx)),-80,80);
  int floor = land_surface(hx,hy)+M(38);
  hz -= fx_max(CM(3),(hz-floor)/remaining);
  if (--falling > 0 && hz > floor) return;
  crashed = 1;
  hz = floor;
  for (int i = -2; i <= 2; ++i){
    int u = hx+BYDIR(M(i*39),fx_cos(heading)), v = hy+BYDIR(M(i*39),fx_sin(heading));
    forge_bowl(u,v,24,13);
    fx_burst(BLAST_LARGE | BLAST_THORN,u,v,hz-M(20),0,0,0);
  }
  audio_shot(SFX_BLAST_LARGE,0,0);
  shot_blast(hx,hy,hz-M(32),M(148),180,TARGET_ME,HOW_BOMB);
  if (!bridge_down) mission_lost("THE HIVE SURVIVED");
  else {
    if (fx_hypot(hx-M(MAST_X),hy-M(MAST_Y)) < M(140)){
      mission.bonus = 1;
      mission_points(1800,"DIRECT HIT");
    }
    mission_won();
  }
}

/* Release a broken organ once, leaving its wreckage attached visually. */
static void destroy(int i, struct Target* t){
  fx_burst(BLAST_LARGE | BLAST_THORN,t->x,t->y,t->z,t->vx,t->vy,t->vz);
  target_gone(slot[i]);
  slot[i] = NONE;
  if (i < SAC) blind |= 1 << i;
  if (i < SAC) return;
  if (i < PORT){
    ++burst_sacs;
    if (burst_sacs < 3) expose(SAC+burst_sacs,SAC_HULL,29,870);
  } else if (i == BRIDGE){
    bridge_down = 1;
    goal_count(0,1);
    if (engines < 2) say(HUD_MAGPIE,"THE ENGINES. SEND IT BACK TO THEM.");
  } else {
    ++engines;
    goal_count(1,engines);
  }
  if (bridge_down && engines == 2 && falling > PLUNGE_TIME){
    falling = PLUNGE_TIME;
    mission_clock(falling,"IMPACT");
  }
}

/* One leaves the belly every two seconds, for one street after the
 * other round the middle tower. */
static void sow(void){
  if (sown >= SEEDS || mission.since%SEED_EVERY != 40) return;
  struct Seed* p = &seed[sown%SEEDS];
  int a = sown*DEGREES(137);
  p->x = hx;
  p->y = hy;
  p->z = hz-M(44);
  p->to_x = M(4300)+BYDIR(M(200+sown%4*62),fx_cos(a));
  p->to_y = M(4000)+BYDIR(M(200+sown%4*62),fx_sin(a));
  p->slot = target_new(KIND_MINE,SIDE_FOE,sown,SEED_HULL,M(13),120);
  if (p->slot == NONE) return;
  g_target[p->slot].bits |= TARGET_GOAL;
  audio_shot(SFX_FLAK,fx_near_hypot(p->x-me.bird.x,p->y-me.bird.y)>>16,0);
  ++sown;
}

/* What reaches the ground opens there. */
static void hatch(struct Seed* p){
  fx_burst(BLAST_LARGE | BLAST_THORN,p->x,p->y,p->z,0,0,0);
  forge_bowl(p->x,p->y,16,5);
  int u = unit_new(KIND_TANK,SIDE_FOE,0,p->x,p->y,0);
  unit_fire(u,1);
  target_gone(p->slot);
  p->slot = NONE;
  ++landed;
  if (landed == 1) say_now(HUD_WREN,"ONE IS DOWN IN THE STREETS!\nIT HAS LEGS!");
  if (landed == (g_skill < 110 ? SEEDS_MOST+3 : SEEDS_MOST)) mission_lost("THE CITY IS OVERRUN");
}

/* They glide until they are over their street and then come straight
 * down, slowly enough for two passes at each. */
static void seeds_beat(void){
  sow();
  int left = 0;
  for (int i = 0; i < SEEDS; ++i){
    struct Seed* p = &seed[i];
    if (p->slot == NONE) continue;
    struct Target* t = &g_target[p->slot];
    if (!t->hull){
      fx_burst(BLAST_MEDIUM | BLAST_THORN,p->x,p->y,p->z,0,0,0);
      target_gone(p->slot);
      p->slot = NONE;
      ++caught;
      continue;
    }
    ++left;
    int dx = p->to_x-p->x, dy = p->to_y-p->y, far = fx_hypot(dx,dy);
    t->vx = t->vy = 0;
    if (far > SEED_GLIDES){
      t->vx = fx_muldiv(dx,SEED_GLIDES,far);
      t->vy = fx_muldiv(dy,SEED_GLIDES,far);
    }
    t->vz = -SEED_SINKS;
    p->x += t->vx;
    p->y += t->vy;
    p->z += t->vz;
    t->x = p->x;
    t->y = p->y;
    t->z = p->z;
    if (p->z < land_surface(p->x,p->y)+M(5)) hatch(p);
  }
  if (hud.goal[0].need != SEEDS-landed) goal_set(0,"SEEDS",SEEDS-landed);
  goal_count(0,caught);
  if (caught+landed >= SEEDS && !left && !mission.over) mission_next();
}

/* Keep the marked organs in sync with the shell through all its passes. */
void hive_beat(void){
  if (AT(0)){
    mission_start(hx>>16,(hy>>16)-640,260,90);
    if (mission.phase == LOOKS){
      goal_set(0,"EYES",4);
      say(HUD_HERON,"BLIND IT. FOUR EYES, TWO BELOW.");
      for (int i = 0; i < EYES; ++i) if (!(blind >> i & 1)) expose(i,EYE_HULL,13,550);
    } else if (mission.phase == SOWS){
      flyer_squad(KIND_SPARROW,SIDE_FOE,2,4500,3500,600,DEGREES(230),ORDER_FREE,NONE,NULL);
      mission_supply(4080,3560,230);
      say(HUD_HERON,"IT IS SOWING. CATCH THEM IN THE AIR\nBEFORE THEY TAKE ROOT IN THE CITY.");
    } else if (mission.phase == SACS){
      goal_set(0,"BURN SACS",3);
      int wing = flyer_new(KIND_WING,SIDE_US,(me.bird.x>>16)-60,me.bird.y>>16,(me.bird.z>>16)+55,me.bird.yaw);
      flyer_name(wing,NAME_MAGPIE);
      flyer_order(wing,ORDER_KEEP,NONE,1);
      expose(SAC+burst_sacs,SAC_HULL,29,870);
      flyer_squad(KIND_SPARROW,SIDE_FOE,2,4360,3740,570,DEGREES(270),ORDER_FREE,NONE,NULL);
      say(HUD_MAGPIE,"THREE SACS. LIGHT THEM ONE AT A TIME.");
    } else {
      goal_set(0,"BRIDGE",1);
      goal_set(1,"ENGINES",2);
      camp_open(CAMP_MAST,SIDE_FOE);
      expose(PORT,23,14,590);
      expose(STARBOARD,23,14,590);
      expose(BRIDGE,44,18,1800);
      mission_mark(0,MAST_X,MAST_Y,mission_over(MAST_X,MAST_Y,50),"CAMP");
      falling = FALL_TIME;
      mission_clock(falling,"IMPACT");
      say(HUD_HERON,"KILL THE BRIDGE. HIT BOTH ENGINES\nTO TURN IT INTO THEIR CAMP.");
    }
  }
  if (!mission.phase && AT(9)) say(HUD_MAGPIE,"BONUS IF IT LANDS ON THEIR CAMP.");
  if (mission.phase == SOWS && AT(13)) say(HUD_MAGPIE,"FLOWERS FROM ABOVE. HOW ROMANTIC.");
  if (mission.phase == FALLS){
    /* Count hits from the last beat of the fall before testing impact. */
    for (int i = PORT; i <= BRIDGE; ++i){
      if (slot[i] != NONE && !g_target[slot[i]].hull) destroy(i,&g_target[slot[i]]);
    }
    descent();
    if (crashed) return;
  } else hy += fx_clamp((M(mission.phase == SACS ? 3630 : 3400)-hy)/250,0,CM(15));
  int left = 0, health = 0;
  for (int i = 0; i < ORGANS; ++i){
    if (slot[i] == NONE) continue;
    struct Target* t = &g_target[slot[i]];
    if (!t->hull){
      destroy(i,t);
      continue;
    }
    ++left;
    health += t->hull;
    position(i,0);
    if (i < SAC) eye(i,t);
    if (i == BRIDGE && mission.since%270 == 120){
      shot_new(SHOT_MISSILE,slot[i],t->x,t->y,t->z,0,0,-M(2),TARGET_ME);
    }
  }
  if (mission.phase == SOWS) seeds_beat();
  else if (mission.phase == LOOKS){
    goal_count(0,EYES-left);
    mission_bar("EYES",health*256/(EYE_HULL*EYES));
    if (!left) mission_next();
  } else if (mission.phase == SACS){
    goal_count(0,burst_sacs);
    mission_bar("SACS",fx_max(0,((2-burst_sacs)*SAC_HULL+health)*256/(3*SAC_HULL)));
    if (burst_sacs == 3) mission_next();
  } else if (bridge_down && engines == 2){
    mission_bar(NULL,0);
    if (!hud.goal[2].text) goal_set(2,"CLEAR THE CAMP",0);
  } else mission_bar("HIVE SHIP",health*256/90);
}

/* The seeds under their flowers, with a light that beats faster the
 * nearer they are to the ground. */
static void seeds_draw(struct Frame* f){
  for (int i = 0; i < SEEDS; ++i){
    struct Seed* p = &seed[i];
    if (p->slot == NONE || !in_sight(f,p->x,p->y,p->z,M(30),NULL)) continue;
    int low = p->z-land_surface(p->x,p->y) < M(130);
    struct FigureDraw* d = figure_add(f,FIG_KETTLE,figure_wave(FIG_KETTLE,KETTLE_OPEN,0),p->x,p->y,p->z+M(9));
    figure_turn(d,g_ticks*170+i*9000,0,0);
    d->scale = 170;
    d->casts = 0;
    if (g_target[p->slot].flash){
      d->look = LOOK_TINTED;
      d->tint = 0xFFF;
      d->much = 200;
    }
    d = figure_add(f,FIG_MINE,figure_wave(FIG_MINE,0,g_beats/4),p->x,p->y,p->z);
    d->scale = 420;
    d->casts = 1;
    int beat = g_beats/(low ? 4 : 12)&1;
    glow_add(f,p->x,p->y,p->z,beat ? 3600 : 1700,low ? 0x46F : 0xF5E,GLOW_ROUND);
  }
}

/* Charred sacs and extinguished engine lights stay visible from either
 * side. An eye points straight at the player while charging. */
void hive_draw(struct Frame* f){
  if (mission.phase == SOWS) seeds_draw(f);
  if (crashed || !in_sight(f,hx,hy,hz,M(150),NULL)) return;
  int pose = figure_wave(FIG_AIRSHIP,burst_sacs == 3 ? AIRSHIP_BURNT : AIRSHIP_FLY,g_beats/4);
  struct FigureDraw* d = figure_add(f,FIG_AIRSHIP,pose,hx,hy,hz);
  figure_turn(d,heading,0,0);
  d->parts = FIG_PARTS_EXPLICIT;
  for (int i = 0; i < 3; ++i) d->parts |= (i < burst_sacs ? AIRSHIP_PART_BURN_0 : AIRSHIP_PART_CELL_0) << i;
  if (!bridge_down) d->lamps |= AIRSHIP_LAMP_BRIDGE;
  if (mission.phase < FALLS || slot[PORT] != NONE) d->lamps |= AIRSHIP_LAMP_ENGINE_L;
  if (mission.phase < FALLS || slot[STARBOARD] != NONE) d->lamps |= AIRSHIP_LAMP_ENGINE_R;
  for (int i = 0; i < ORGANS; ++i){
    if (slot[i] == NONE) continue;
    struct Target* t = &g_target[slot[i]];
    if (i < EYES){
      int dx = me.bird.x-t->x, dy = me.bird.y-t->y;
      struct FigureDraw* gun = figure_add(f,FIG_TURRET,figure_wave(FIG_TURRET,flash[i],g_beats/4),t->x,t->y,t->z);
      figure_turn(gun,fx_atan2(dy,dx),fx_atan2(me.bird.z-t->z,fx_near_hypot(dx,dy)),i >= 2 ? ANGLE_HALF : 0);
      if (flash[i]) gun->lamps = TURRET_LAMP_MUZZLE;
    }
    int white = t->flash || (i < EYES && flash[i]);
    glow_add(f,t->x,t->y,t->z,white ? 4800 : 2550,white ? 0xFFF : 0xF5E,GLOW_ROUND);
  }
}
