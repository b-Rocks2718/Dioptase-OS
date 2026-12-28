/* The last sortie. A missed passage costs the bonus and time. Even the
 * slowest line of boats can reform, and only the pilot can lose a life.
 * Checkpoints go between seas and between the three fights. */
#include "mission.h"
#include "harbour.h"
#include "region.h"
#include "sea_run.h"
#include "spark.h"
#include "gull.h"
#include "lump.h"

#define FIRST_FLIGHT 3
#define SEA_COUNT 7
static int number;                   /* next or current wave, from zero */
static int wait;                     /* calm before the next advance */
static int sailed;
static int line;                     /* target slot, shared by the company */
static int rescue;                  /* beats after impact */
static int unshielded;
static int saluted;
static int radio_at;
static int opening;
static int crack;                    /* x of a bomb strike on the sluice */
static int collapse;                 /* metres remaining to fall */
static int crest;                    /* how high the dam stands before anybody has touched it */
static int turned;                   /* this sea has turned the boats back, and that has been said */
static int signalled;                /* the fleet has given the signal for this sea */
static int seen;                     /* bits: the last one has been looked at as it comes, and as it takes off */
static int more;                     /* beats until a second flight comes in a sea in which there is nothing to cut */

/* A direct hit shatters the narrow sluice. Keep the bomb itself for
 * the ordinary crater, damage and sound before the masonry collapses. */
static int sluice(struct Lump* l){
  if (!collapse && l->by==TARGET_ME && fx_abs(l->x-M(4300))<M(37) &&
      fx_abs(l->y-M(3000))<M(25) && l->z<=land_surface(l->x,l->y)){
    crack=l->x;
    collapse=96;
  }
  return 0;
}

/* The breach starts on the wet side. Dig one strip per impact, leaving
 * the sea to find and fill the new opening like a torpedo trench. */
static void crumble(void){
  /* Whatever has torn a good piece out of its middle brings down the rest: a trench that began a little too early, too. */
  if (!collapse && land_ground(M(4300),M(3000))<crest-M(5)){
    crack=M(4300);
    collapse=96;
  }
  if (!collapse || mission.beats%4) return;
  collapse-=12;
  int y=M(2952+collapse);
  int z=land_surface(crack,y);
  forge_dig(crack,y,M(239),-ANGLE_QUARTER,14,2);
  fx_burst(BLAST_MEDIUM,crack,y,z,0,0,0);
}

/* Remove the special sea surface and its wind, even on a menu exit. */
void landfall_shut(void){
  if (g_lump_hits==sluice) g_lump_hits=NULL;
  gull_shut();
  fleet_open();
  waves_open();
  if (line>0 && g_target[line].kind==KIND_FRIEND) target_gone(line);
  line = NONE;
}

/* What the line of boats bears before one of them burns. */
static int stands(void){ return g_skill<110 ? 620 : g_skill>170 ? 300 : 420; }

/* Mark the actual centre of the moving line for the attackers. Losing
 * its escort bonus never removes the hulls from the water. */
static void convoy(void){
  int p[3];
  fleet_middle(p);
  mission.middle[0] = p[0]>>16;
  mission.middle[1] = p[1]>>16;
  if (line!=NONE && !g_target[line].hull){
    mission.bonus = -1;
    target_gone(line);
    line = NONE;
    say(HUD_WREN,"A BARGE BURNS.\nKEEP THEM OFF US!");
  }
  if (line==NONE) line = target_new(KIND_FRIEND,SIDE_US,0,stands(),M(31),0);
  if (line==NONE) return;
  struct Target* t = &g_target[line];
  t->vx=p[0]-t->x; t->vy=p[1]-t->y; t->vz=p[2]-t->z;
  t->x=p[0]; t->y=p[1]; t->z=p[2];
  t->bits = TARGET_HIDDEN;
  if (sailed) mission_guard("FLEET",t->hull*256/stands());
  mission_mark(3,t->x>>16,t->y>>16,(t->z>>16)+14,"FLEET");
}

/* Form up at the pilot's own height. */
static int companion(int kind, int name, int offset){
  struct Bird* b = &me.bird;
  int who = flyer_new(kind,SIDE_US,(b->x>>16)+offset,(b->y>>16)+92,(b->z>>16)+28,b->yaw);
  if (who!=NONE){
    flyer_name(who,name);
    flyer_order(who,ORDER_KEEP,NONE,offset>0);
  }
  return who;
}

/* Clear the escort skirmish before the ship passes over the line.
 * Only the two colony fighters follow us back to the Citadel. */
static void recall(void){
  if (line!=NONE) target_gone(line);
  line = NONE;
  mission_guard(NULL,0);
  for (int i=0;i<FLYERS;++i){
    int who = flyer_at(i);
    if (who==NONE) continue;
    if (g_target[flyer_target(who)].side==SIDE_FOE) flyer_order(who,ORDER_LEAVE,0,0);
    else flyer_order(who,ORDER_KEEP,NONE,i);
  }
  saluted = NONE;
  mission.middle[0]=4000; mission.middle[1]=4000;
  mission.far=5800;
}

/* Build the checkpoint before the runtime places the pilot. The ground
 * and the cut in the breakwater survive a fall. */
void landfall_open(void){
  int phase = mission.phase;
  landfall_shut();
  /* Even a pilot who brought only guided weapons must be able to
   * break the dam. Issue the trench rack for this flight only. */
  if (arms.special[0]!=ARM_TORPEDO && arms.special[1]!=ARM_TORPEDO &&
      arms.special[0]!=ARM_BOMBS && arms.special[1]!=ARM_BOMBS)
    arms_open(ARM_TORPEDO,arms.special[0]);
  /* The five colony feeds are full even before the cut lets the sea
   * in. Do this once, preserving an existing inlet on a retry. */
  if (st.waters!=62){ st.waters=62; harbour_open(); }
  g_sea = g_sea_goal = HEIGHT(262);
  mission.far = 2250;
  number = !phase ? 0 : phase==1 ? 2 : phase==2 ? 5 : SEA_COUNT;
  wait = phase ? 120 : 0;
  sailed = phase!=0;
  radio_at = 0;
  opening = 1;
  unshielded = rescue = turned = signalled = more = 0;
  if (!phase){
    if (!mission.beats){
      collapse=seen=0;
      crest=land_ground(M(4300),M(3000));
    }
    g_lump_hits=sluice;
    fleet_ready();
    mission_start(4300,3700,96,270);
  } else {
    fleet_board();
    fleet_go(M(4300),M(3000));
    fleet_at_sea();
    mission_start(3370,2600,115,202);
    if (phase>=FIRST_FLIGHT){
      if (phase==3) mission_start(4300,2760,253,90);
      if (phase==4) mission_start(3910,3230,541,47);
      if (phase==5) mission_start(4070,2450,78,90);
      gull_open(phase-FIRST_FLIGHT,0);
    }
  }
}

/* Stagger the runs to leave time for the pilot to come round again. */
static void darts(void){
  if (line==NONE || flyers_left(SIDE_FOE)>=5) return;
  int u = g_run+M(672), v = number&1 ? M(317) : -M(317);
  int x = fx_clamp(SEA_X(u,v)>>16,160,7990);
  int y = SEA_Y(u,v)>>16;
  flyer_squad(KIND_DART,SIDE_FOE,2,x,y,455,OUTWARD+ANGLE_HALF,ORDER_ATTACK,line,NULL);
}

static int gates;                    /* how many of them stand open in this beat */

/* The marker travels with the crest: grey as long as a gap would close
 * again before the last boat, yellow from the signal on, and over a
 * gap the seconds for which it is still wide enough. */
static void lip(int slot, int v, int second){
  static char words[3][8] = {"OPEN 00","OPEN 00","OPEN 00"};
  int u = g_crest+second*g_second, gap = wave_gap(M(v),second), at = M(v)+(gap==WAVE_NONE ? 0 : gap);
  int left = gap==WAVE_NONE ? 0 : wave_gate(at,second)/60, x = fx_max(1,SEA_X(u,at)>>16), y = SEA_Y(u,at)>>16;
  if (left>0){
    words[slot][5] = (char)('0'+left/10);
    words[slot][6] = (char)('0'+left%10);
    mission_mark(slot,x,y,262+g_high/3,words[slot]);
    mission_mark_how(slot,MARK_OPEN);
    ++gates;
    return;
  }
  int due = wave_due(second);
  mission_mark(slot,x,y,262+g_high,due ? "BOMB" : "WAIT");
  if (!due) mission_mark_how(slot,MARK_LATER);
}

/* Three green stars go up from the first boats: now. */
static void stars(void){
  if (signalled || number<2 || !wave_due(0)) return;
  signalled=1;
  int p[3];
  fleet_middle(p);
  for (int i=0;i<18;++i)
    spark_new(p[0]+M(i%3*14-14),p[1]+M(i%3*9-9),p[2]+M(8),spark_about(M(1)/8),spark_about(M(1)/8),PER_BEAT(6400+i%3*900+i*60),110,i<3 ? 1700 : 640,0x6F8,SPARK_LIGHT);
  audio_effect(SFX_GLYPH_DONE,245);
  if (number==2) mission_shout("THE SIGNAL");
}

/* Leave the unbroken water unmarked. The three columns ask for both ends
 * and the middle. The double crest has two independently closing gaps. */
static void passage(void){
  gates=0;
  if (number==3){ lip(0,-96,0); lip(1,96,0); }
  else if (number==6){ lip(0,-184,0); lip(1,0,0); lip(2,184,0); }
  else {
    lip(0,0,0);
    if (g_second) lip(1,0,1);
  }
  goal_count(1,gates);
}

/* Explain only the change from the last sea. */
static void advance(void){
  waves_send(number);
  darts();
  turned = signalled = 0;
  more = number<2 ? 540 : 0;
  static short needs[SEA_COUNT] = {0,0,1,2,1,2,3};
  goal_set(1,needs[number] ? "GATES" : NULL,needs[number]);
  if (mission.beats<radio_at) return;
  if (number==0) say(HUD_WREN,"FIRST SWELL. STAY ABOVE IT.");
  if (number==1) say(HUD_MAGPIE,"THE BARGES CAN RIDE THIS ONE.");
  if (number==2) say(HUD_HERON,"WAIT FOR THE SIGNAL.\nBOMB THE FOAM.");
  if (number==3) say(HUD_WREN,"TWO LINES OF LIGHT. TWO GATES.");
  if (number==4) say(HUD_MAGPIE,"RIDE THE WIND UP ITS FACE.");
  if (number==5) say(HUD_WREN,"ONE BEHIND THE OTHER!");
  if (number==6) say(HUD_HERON,"THREE COLUMNS, THREE GATES.\nTHEN WE ARE THROUGH.");
  radio_at = mission.beats+480;
}

/* Hold on the wet side until a continuous channel has been cut and
 * filled. Continue sailing through the short rests between crests. */
static void crossing(void){
  waves_beat();
  convoy();
  if (!sailed){
    if (AT(0)){
      goal_set(0,"BREAK THE DAM",0);
      say(HUD_HERON,"BREAK THE DAM. BONUS IF NO BARGE\nIS TURNED BACK.");
      darts();
    }
    crumble();
    mission_mark(0,4300,3000,arms.special[arms.which]==ARM_TORPEDO ? 275 : 307,"DAM");
    if (sea_breach()){
      g_lump_hits=NULL;
      mission_mark(0,0,0,0,NULL);
      if (!turned){
        /* One does not see it from the seat: the sea comes in where the dam stood. */
        turned=1;
        mission_shout("THE DAM IS OPEN");
        mission_deed(4300,3000,266);
        goal_set(0,"THROUGH THE SWELLS",SEA_COUNT);
      }
      if (harbour_level()==HEIGHT(262)){
        fleet_go(M(sea_breach()),M(3000));
        sailed = 1;
        wait = 1080;
        say(HUD_WREN,"CHANNEL OPEN. BARGES MOVING.");
        goal_set(0,"THROUGH THE SWELLS",SEA_COUNT);
      }
    }
    return;
  }
  if (AT(0)){
    goal_set(0,"THROUGH THE SWELLS",SEA_COUNT);
    goal_count(0,number);
  }
  if (wait){
    if (wait==1000 || wait==520) darts();
    if (!--wait) advance();
    return;
  }
  if (wave_state()==WAVE_RUNNING){
    if (more && !--more) darts();
    if (fleet_failed()){
      if (!turned){
        turned=1;
        mission.bonus=-1;
        for (int i=0;i<3;++i) mission_mark(i,0,0,0,NULL);
        mission_shout("THEY TURN BACK");
        say_now(HUD_WREN,"TOO HIGH! ONCE MORE.");
      }
      return;
    }
    stars();
    if (number>1) passage();
    return;
  }
  for (int i=0;i<3;++i) mission_mark(i,0,0,0,NULL);
  goal_set(1,NULL,0);
  wait = 190;
  if (wave_state()==WAVE_FAILED){ mission.bonus=-1; wait=40; return; }
  if (wave_state()!=WAVE_PASSED) return;
  ++number;
  goal_count(0,number);
  mission_points(740,"PASSAGE");
  if (number==2 || number==5) mission_next();
  if (number==SEA_COUNT){
    if (!mission.bonus) mission.bonus=1;
    waves_open();
    gull_open(GULL_QUAY,1);
    recall();
    mission_next();
  }
}

/* The last warning belongs to the whole formation. Never leave a
 * released target number in an attack order when it is recycled. */
static void volley(void){
  int mark = gull.trapped ? gull.mark[0] : NONE;
  if (mark==saluted) return;
  saluted=mark;
  for (int i=0;i<FLYERS;++i){
    int who = flyer_at(i);
    if (who==NONE || g_target[flyer_target(who)].side!=SIDE_US) continue;
    if (mark!=NONE) flyer_order(who,ORDER_ATTACK,mark,0);
    else flyer_order(who,ORDER_KEEP,NONE,i);
  }
}

/* Two short camera tracks frame the impact and the outward swell.
 * The world keeps advancing through both, even when a shot is skipped. */
static void impact(void){
  if (!rescue){
    struct Shot s[2];
    int u=g_run-M(476);
    shot_round(&s[0],SEA_X(u,0),SEA_Y(u,0),M(307),OUTWARD+ANGLE_HALF-DEGREES(20),DEGREES(30),560,92,190);
    shot_round(&s[1],SEA_X(g_run,0),SEA_Y(g_run,0),M(279),OUTWARD+ANGLE_HALF-DEGREES(24),DEGREES(24),615,103,137);
    scene_play(s,2,NULL);
    waves_release();
    say_now(HUD_WREN,"LAST BARGE CLEAR.");
  }
  waves_beat();
  gull_sinks();
  if (++rescue>=327) mission_won();
}

/* The first patrol turns out from the island towards the incoming
 * column. The second and third come from farther up the approach.
 * In the dive, a Needle peels off high above the descending jet. */
static void escort(int stage){
  if (flyers_left(SIDE_FOE)>=3) return;
  if (stage==GULL_QUAY && (AT(7) || AT(16) || AT(25))){
    int x=1700+100*(mission.since/60-7);
    flyer_squad(KIND_DART,SIDE_FOE,1,x,1178+x*2/5,762,OUTWARD,ORDER_ATTACK,TARGET_ME,NULL);
  }
  if (stage==GULL_DIVE && (AT(3) || AT(15) || AT(26)) && !gull.leaving && !flyers_left(SIDE_FOE)){
    struct Bird* b=&me.bird;
    int x=(b->x+BYDIR(M(522),fx_cos(b->yaw)))>>16;
    int y=(b->y+BYDIR(M(522),fx_sin(b->yaw)))>>16;
    flyer_squad(KIND_DART,SIDE_FOE,1,fx_clamp(x,170,8000),fx_clamp(y,170,8000),
                (b->z>>16)+105,b->yaw+ANGLE_HALF,ORDER_ATTACK,TARGET_ME,NULL);
  }
}

/* The radio is also the introduction to each new choice of weapon. */
static void flight(void){
  int stage = mission.phase-FIRST_FLIGHT;
  if (AT(0)){
    if (stage==GULL_QUAY){
      goal_set(0,"SHIELD PYLONS",4);
      say_now(HUD_MAGPIE,"LEVIATHAN INBOUND.\nBREAK ITS FOUR PYLONS.");
    } else if (stage==GULL_AIR){
      goal_set(0,"BREAK WING JOINTS",4);
      say_now(HUD_WREN,"GET IN ITS WAKE.\nAIM FOR THE JOINTS.");
    } else {
      goal_set(0,"EXPOSE THE HEART",2);
      say_now(HUD_HERON,"FLY LOW OVER A RIDGE.\nMAKE IT STRIKE THE GROUND.");
    }
    radio_at=mission.beats+480;
  }
  escort(stage);
  gull_beat();
  /* It is larger than anything before it: as it comes, and as it spreads its wings, the eye goes there once by itself. */
  if (AT(1) && stage!=GULL_DIVE && !(seen>>stage&1)){
    seen|=1<<stage;
    mission_watch_large(gull.body[0]>>16,gull.body[1]>>16,(gull.body[2]>>16)+50,170,680);
  }
  if (gull.stage==GULL_GONE){
    impact();
    return;
  }
  if (gull.stage!=stage){ mission_next(); return; }
  if (stage==GULL_QUAY && !unshielded){
    int n=0;
    for (int i=0;i<4;++i) if (!(gull.shields&(1<<i))) ++n;
    goal_count(0,n);
    if (n==4){
      unshielded=1;
      goal_set(0,"HIT THE EYE",3);
      say(HUD_HERON,"ITS SHIELD IS DOWN.\nHIT IT IN THE EYE.");
    }
  } else goal_count(0,gull.hits);
  if (stage==GULL_DIVE){
    volley();
    hud.alarm=NULL;
    if (gull.warning){
      /* Where it will strike; green as soon as there is something there for it to run into. */
      int bait=gull_bait();
      mission_mark(0,gull.aim[0]>>16,gull.aim[1]>>16,gull.aim[2]>>16,"IMPACT");
      if (bait==2) mission_mark_how(0,MARK_OPEN);
      else hud.alarm=bait ? "FIND A RIDGE" : "GET LOW";
    } else if (gull.leaving){
      /* It is over for it: nobody shoots any more, and one sees it stagger away. */
      if (gull.leaving==20){
        recall();
        mission_watch_large(gull.body[0]>>16,gull.body[1]>>16,gull.body[2]>>16,546,560);
      }
      if (me.leads==LEADS_WATCH) for (int i=0;i<3;++i) me.watch_at[i]=gull.body[i];
      mission_mark(0,0,0,0,NULL);
    } else if (gull.trapped) mission_mark(0,0,0,0,NULL);
    else mission_mark(0,fx_max(1,gull.body[0]>>16),gull.body[1]>>16,gull.body[2]>>16,"LEVIATHAN");
    if (gull.missed){
      if (!radio_busy()) say(HUD_HERON,gull.missed==1 ? "TOO HIGH. STAY ON THE DECK." : "TOO FLAT. FIND A RIDGE.");
      gull.missed=0;
    }
    if (gull.trapped && gull.hits==0 && mission.beats>=radio_at){
      say_now(HUD_MAGPIE,"FIRE ON THE HEART. NOW.");
      radio_at=mission.beats+674;
    }
  } else {
    mission_mark(0,fx_max(1,gull.body[0]>>16),gull.body[1]>>16,gull.body[2]>>16,"LEVIATHAN");
    if (stage==GULL_QUAY && AT(11)) say(HUD_HERON,"STAY OFF THE WHITE LINE.\nTHAT IS WHERE IT FIRES.");
  }
}

/* Work after flight and shooting so this beat's impacts all count. */
void landfall_beat(void){
  if (opening){
    opening=0;
    companion(KIND_WING,NAME_MAGPIE,-66);
    companion(KIND_WING,NAME_WREN,66);
    if (mission.phase>=FIRST_FLIGHT) recall();
  }
  fleet_beat();
  if (mission.phase<FIRST_FLIGHT) crossing();
  else flight();
}

/* Submit the closest actors first, before the lanterns use any spare
 * figure slots. The water itself is an optional parent drawing pass. */
void landfall_draw(struct Frame* f){
  if (mission.phase>=FIRST_FLIGHT) gull_draw(f);
  if (g_waves) waves_draw(f);
  fleet_draw(f);
}
