/* Script hands for the Old Land and the sea. These pilots steer and fire
 * through the usual keys. They never change the state of their goals. */
#include "bot_air.h"
#include "../../sea_run.h"
#include "../../harbour.h"
#include "../../gull.h"
#include "../../region.h"
#include "../../king.h"

/* Select a demolition weapon and use the same fall prediction as the
 * ring. The torpedo enters in the ditch just inside the dam. */
static int rack(int* pressed){
  int special=arms.special[arms.which];
  if (special==ARM_TORPEDO || special==ARM_BOMBS) return special;
  *pressed |= IN_SWAP;
  return NONE;
}

/* A second run needs room to turn south before releasing. */
static int open_ditch(int* pressed){
  struct Bird* b=&me.bird;
  int mode=rack(pressed);
  int p[3];
  if (b->y<M(2870) || (b->y<M(3170) && fx_abs(b->x-M(4300))>M(130)))
    return bot_air_to(M(4300),M(3550),M(375),0);
  if (mode!=NONE && arms.left[arms.which] && lump_aim(p)){
    int at = mode==ARM_TORPEDO ? 3070 : 3000;
    if (fx_abs((p[1]>>16)-at)<15 && fx_abs((p[0]>>16)-4300)<26 &&
        fx_abs(fx_turn(b->yaw,-ANGLE_QUARTER))<DEGREES(12)) *pressed|=IN_DROP;
  }
  return bot_air_to(M(4300),M(2670),M(368),0);
}

/* Predict the first impact with the moving water. A torpedo running
 * sideways along it opens a long cut, a head-on hit a single notch. */
int bot_sea_drop(int wide, int error, int* pressed){
  static int release;
  static int sent;
  static int swell;
  static int seen;
  int mode=rack(pressed), p[3];
  if (g_ticks-seen>580 || swell!=g_swell || g_crest-g_run>M(780) || g_ticks<release-90){
    sent=0; release=0; swell=g_swell;
  }
  seen=g_ticks;
  if (mode==NONE || g_ticks<release || !arms.left[arms.which] || !lump_aim(p)) return 0;
  int second=(g_second && (sent&1)) ? 1 : 0;
  if (second && (!wave_clear(0,0) || g_crest-RUN(me.bird.x,me.bird.y)>-M(45))) return 0;
  int v=PORT(p[0],p[1])>>16;
  int d=(g_crest+second*g_second-RUN(p[0],p[1]))>>16;
  if (d>146+error || d < -206 || (g_swell==6 && fx_abs(fx_turn(me.bird.yaw,OUTWARD+ANGLE_QUARTER))>DEGREES(27))) return 0;
  if (!wide){
    if (fx_abs(v)>20 || (sent & (1<<second))) return 0;
    sent|=1<<second;
  } else {
    int aim = g_swell==3 ? -108 : -216;
    int step=g_swell==6 ? 147 : 180;
    if (mode==ARM_BOMBS){
      aim=g_swell==6 ? -144 : -96;
      step=g_swell==6 ? 96 : 192;
    }
    if (v<aim+step*sent-(mode==ARM_BOMBS ? 1 : 13) || v>aim+step*sent+40 || v>205) return 0;
    ++sent;
  }
  release=g_ticks+34;
  *pressed|=IN_DROP;
  return 1;
}

/* Switch to guided weapons between demolition runs. Break off low
 * pursuit over the sea before the jet runs out of room to pull up. */
static int pursue(int t, int* pressed){
  struct Bird* b=&me.bird;
  int other=arms.special[1-arms.which];
  if ((other==ARM_MISSILES || other==ARM_SWARM) && arms.left[1-arms.which] &&
      (arms.special[arms.which]==ARM_TORPEDO || arms.special[arms.which]==ARM_BOMBS))
    *pressed |= IN_SWAP;
  if (mission.number==24 && b->above<M(71) && b->climb<0)
    return IN_UP | IN_BRAKE;
  int held=bot_air_attack(t,pressed);
  /* Save loops for clear sky. Below the crest, finish a turn level. */
  if (mission.number==24 && b->above<M(156)) *pressed &= ~IN_LOOP;
  return held;
}

/* Follow a moving line, taking a tangent on the two broad passages.
 * The shorter ones are crossed straight on, late enough for the stern. */
static int surf(int* pressed){
  struct Bird* b = &me.bird;
  int u = RUN(b->x,b->y), v = PORT(b->x,b->y);
  int gap = (g_crest-g_run)>>16;
  if (g_swell<2 || wave_state()!=WAVE_RUNNING || gap>800){
    if (flyers_left(SIDE_FOE) && fx_abs(u-g_run)<M(990) && fx_abs(v)<M(810)) return pursue(NONE,pressed);
    return bot_air_to(SEA_X(g_run+M(80),0),SEA_Y(g_run+M(80),0),M(388),0);
  }
  int wide = g_swell==3 || g_swell==6;
  int z = M(262+(g_swell==6 ? 84 : g_high+31));
  int held = 0;
  int d = (g_crest-u)>>16;
  int to = g_crest;
  if (g_second && wave_clear(0,0)){ d+=320; to+=g_second; }
  int need = g_swell==3 ? 96 : g_swell==6 ? 184 : 0;
  int port = 0;
  if (wide){
    int entry = -need-58;
    if (gap>495){
      to = g_crest-M(gap-357);
      port = M(entry-(g_swell==6 ? 225 : 130));
    } else {
      int on = v>=M(entry-35) || wave_clear(M(-need),0);
      port = on ? M(need+105) : M(entry);
      to -= M(fx_clamp((port-v)>>18,0,98));
      if (fx_abs(d)<32 && v>M(entry-80)) to=u;
    }
  } else if (gap>(g_second ? 338 : 405)){
    to=g_run+(g_second ? -M(49) : M(88));
  } else if (fx_abs(v)<M(30) && d<150) to+=M(170);
  int far = fx_hypot(to-u,port-v);
  if (far>M(560)) held |= IN_PUSH;
  if (g_second && d>65 && d<325 && wave_clear(0,0)) held |= IN_BRAKE;
  if (gap<475) bot_sea_drop(wide,0,pressed);
  if (wide && v>M(need+35) && fx_abs(d)<47)
    return bot_air_to(SEA_X(u+M(130),v+M(125)),SEA_Y(u+M(130),v+M(125)),z+M(65),0);
  if ((!wide || v>M(need+35)) && wave_clear(M(need),0) && (!g_second || wave_clear(0,1)) && (!wide || wave_clear(M(-need),0)))
    return bot_air_to(SEA_X(g_run,0),SEA_Y(g_run,0),z+M(90),0);
  return bot_air_to(SEA_X(to,port),SEA_Y(to,port),z,held);
}

/* Hit the marked joints, and at the last warning skim level over a
 * ridge as the moving shadow overtakes the aircraft. */
static int chase(int* pressed){
  struct Bird* b=&me.bird;
  if (mission.phase==5 && !gull.trapped && !gull.leaving){
    int x=M(4320), y=M(2680);
    if (gull.warning){
      x=b->x+200*4*fx_cos(b->yaw);
      y=b->y+200*4*fx_sin(b->yaw);
    }
    return bot_air_to(x,y,land_surface(b->x,b->y)+M(25),0);
  }
  for (int i=0;i<GULL_MARKS;++i){
    int t=gull.mark[i];
    if (t!=NONE && !(g_target[t].bits&TARGET_CLOSED)) return pursue(NONE,pressed);
  }
  return bot_air_to(gull.body[0],gull.body[1],gull.body[2]+M(95),IN_PUSH);
}

/* Fly through the sights in long passes, break off above the court and
 * roll as the shield is due. A late turn exposes the whole aircraft. */
static int duel(int* pressed){
  static int away;
  struct Giant* g=&g_giant;
  struct Bird* b=&me.bird;
  int far=us_far(g->x,g->y);
  if (mission.since<3 || far>342) away=0;
  /* Stay on the collapsed shell until the last climb out. At full
   * height the sweep needs more room than the stationary rotor. */
  if (far<(g->open ? 54 : 118)) away=1;
  int due=KING_WARN+(g->act==KING_THROW ? KING_FLIGHT : KING_STROKE/2);
  /* The middling pilot overlooks a third of the warnings. */
  int asleep=bot_air_skill==BOT_MIDDLING && ((unsigned)g_ticks*2654435761u>>16)%3==0;
  /* Out from over his head before the air shoots up. */
  if (king_gusts() && king_gusts() < 40-bot_air_skill*14) return IN_PUSH | IN_RIGHT;
  if (g->act>=KING_CHOP && g->act<=KING_THROW && g->beat==due-16+bot_air_skill*6 && !asleep) *pressed |= IN_ROLL;
  int t=NONE;
  for (int i=1;i<TARGETS;++i) if (g_target[i].kind==KIND_GIANT && g_target[i].hull && !(g_target[i].bits&TARGET_CLOSED)) t=i;
  if (!away && t!=NONE) return pursue(t,pressed);
  int yaw=fx_atan2(b->y-g->y,b->x-g->x);
  if (!away) yaw+=DEGREES(67);
  return bot_air_to(g->x+fx_cos(yaw)*1650,g->y+fx_sin(yaw)*1650,g->z+M(136),away ? IN_PUSH : 0);
}

/* Cross the casemate in a climbing turn, clear of the taller spires
 * on both flanks. Use the missile sight again on the next pass. */
static int strafe(int* pressed){
  static int climb_out;
  struct Bird* b=&me.bird;
  int t=NONE, best=M(20000);
  for (int i=1;i<TARGETS;++i){
    struct Target* a=&g_target[i];
    if (!a->hull || (a->kind!=KIND_BUNKER && a->kind!=KIND_FLAK && a->kind!=KIND_SITE)) continue;
    int d=fx_near_hypot(a->x-b->x,a->y-b->y);
    int off=fx_abs(fx_turn(b->yaw,fx_atan2(a->y-b->y,a->x-b->x)));
    int rank=d+(off<<10);
    if (rank<best){ t=i; best=rank; }
  }
  if (mission.since<2) climb_out=0;
  if (b->above<M(64) && b->climb<0) climb_out=49;
  if (climb_out>0){
    --climb_out;
    return IN_PUSH | (b->climb<DEGREES(22) ? IN_UP : 0);
  }
  return bot_air_attack(t,pressed);
}

/* How far off the mark this run's torpedo goes in, metres: another one
 * for every three seconds, none for the careful. */
static int slip(void){
  unsigned n=(unsigned)(g_ticks/180)*2654435761u;
  return ((int)(n>>16&63)-32)*bot_air_skill;
}

/* Each sluice needs a northbound attack. Cross the turning point well
 * south of the moat, then line up on the paired entry lights. */
static int drains(int* pressed){
  struct Bird* b=&me.bird;
  static int previous;
  static int lining;
  static int released;
  int x=hud.mark[0].x, y=hud.mark[0].y;
  if (mission.since<3 || x!=previous){
    previous=x;
    lining=0;
    released=0;
  }
  if (!x){
    for (int i=1;i<TARGETS;++i)
      if (g_target[i].hull && g_target[i].kind==KIND_DART) return bot_air_attack(i,pressed);
    return bot_air_to(M(4400),M(7360),M(760),0);
  }
  if (b->y<M(y-610)) lining=1;
  if (b->y>M(y+25) || (released && g_ticks>released+150)){ lining=0; released=0; }
  if (!lining) return bot_air_to(M(x+90),M(y-810),M(709),IN_PUSH);
  int at[3];
  if (arms.special[arms.which]!=ARM_TORPEDO) *pressed|=IN_SWAP;
  else if (!released && arms.left[arms.which] && !(g_ticks%(1+bot_air_skill*11)) && lump_aim(at) &&
      fx_abs((at[1]>>16)-y+54-slip())<12 && fx_abs((at[0]>>16)-x)<45 &&
      fx_abs(fx_turn(b->yaw,ANGLE_QUARTER))<DEGREES(37)){
    *pressed|=IN_DROP;
    released=g_ticks;
  }
  return bot_air_to(M(x),M(y),M(618),IN_BRAKE);
}

/* Line up on the white guide lights from the high side. If a dam is
 * missed, set up another straight pass. While the flood runs down, pull
 * away to engage any airborne patrols without spoiling the water bonus. */
static int spillway(int* pressed){
  struct Bird* b=&me.bird;
  static int released;
  static int approach;
  static int after;
  int goal=hud.mark[0].x;
  if (mission.since<3){ released=after=0; approach=0; }
  if (arms.special[0]!=ARM_TORPEDO && arms.special[1]!=ARM_TORPEDO)
    return strafe(pressed);
  /* A bombing run is no use with somebody at one's throat. */
  static int fights;
  if (g_ticks>fights+600) fights=0;
  if (me.stung>90 && b->above>M(100)) fights=g_ticks+240;
  if (g_ticks<fights && bot_air_skill<BOT_CARELESS) for (int i=1;i<TARGETS;++i)
    if (g_target[i].hull && (g_target[i].kind==KIND_DART || g_target[i].kind==KIND_SPARROW) &&
        fx_near_hypot(g_target[i].x-b->x,g_target[i].y-b->y)<M(700)) return pursue(NONE,pressed);
  if (mission.phase==2) return pursue(NONE,pressed);
  if (mission.phase && (!goal || hud.mark[0].y!=7880)) return drains(pressed);
  if (!goal){
    for (int i=1;i<TARGETS;++i)
      if (g_target[i].hull && g_target[i].kind==KIND_DART) return bot_air_attack(i,pressed);
    if (++after>3420) return bot_air_attack(NONE,pressed);
    return bot_air_to(M(5060),M(7300),M(839),0);
  }
  after=0;
  if (b->x<M(goal-58) && g_ticks>released+172) approach=1;
  if (b->x>M(goal+485)) approach=0;
  if (approach) return bot_air_to(M(goal+575),M(7880),M(786),IN_PUSH);
  int at[3];
  if (arms.special[arms.which]!=ARM_TORPEDO) *pressed|=IN_SWAP;
  else if (g_ticks>released+90 && arms.left[arms.which] && lump_aim(at) &&
      fx_abs((at[0]>>16)-goal-67-slip())<10 && fx_abs((at[1]>>16)-7880)<33 &&
      fx_abs(fx_turn(b->yaw,ANGLE_HALF))<DEGREES(13)){
    *pressed|=IN_DROP;
    released=g_ticks;
  }
  int z=548+((b->x>>16)-4000)/15+86;
  return bot_air_to(b->x-M(180),M(7880),M(z),IN_BRAKE);
}

/* One input sample for each running beat of the three missions. */
int bot_mission_a4(int* pressed){
  if (bot_air_skill==BOT_BLIND) return 0;
  /* During the bombing run the pilot glances at the incoming warning
   * between sight checks. A late response can cost a missile hit. */
  int glance=mission.number==22 ? 1+bot_air_skill*10 : 1;
  if (arms.warned && arms.warned<26 && arms.flares && !(g_ticks%glance)) *pressed|=IN_FLARE;
  if (mission.number==22 && arms.warned && !arms.flares && !me.bird.rolling &&
      arms.warned<19-bot_air_skill*8) *pressed|=IN_ROLL;
  if (mission.number==22) return spillway(pressed);
  if (mission.number==23) return duel(pressed);
  if (mission.number!=24) return bot_air_attack(NONE,pressed);
  if (mission.phase>=3) return chase(pressed);
  if (!mission.phase && !sea_breach() && mission.since<530) return open_ditch(pressed);
  if (!mission.phase && !sea_breach() && mission.since>1550) return open_ditch(pressed);
  return surf(pressed);
}
