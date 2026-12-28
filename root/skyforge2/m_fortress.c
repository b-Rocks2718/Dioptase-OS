/* The Fortress. A stepped spillway lies above the Thorn battlements.
 * The five dry basins belong only to this mission. Each cut must cross
 * the actual embankment. Water follows it down to the old ring moat.
 * The cast iron sluices on the south lip hold back five separate
 * undercurrents, one per tower. Both lines can also fall to gunfire.
 * Over the ruins waits somebody who should have been dead since the
 * third day of the war: Razor, grown back, without a clutch to feed at. */
#include "mission.h"
#include "stamp.h"
#include "spark.h"

#define DAMS 6                       /* spring cap and the five outlets */
#define AXIS 7880
#define SOURCE 5500
#define SPACING 300
#define MOUTH 4000
#define END_X 3890

#define TOWERS 5
#define RAZOR_HULL 120
#define SIDE 88
#define ALL_DAMS ((1<<DAMS)-1)
#define OPEN 9                       /* metres over its bed: under this the water finds its way */
#define CRACKED 15                   /* a crest cut down to this gives way by itself */

static int broken;                    /* bit per open dam */
static int works[TOWERS];             /* numbered from the centre out */
static int down;                      /* piers already destroyed on this sortie */
static int swept;                    /* battery sites washed out by the first wave */
static int poured;                   /* mask of sluices with a connected outlet */
static int surge_at[TOWERS];         /* leading edge, southwards from the moat */
static int wet;                      /* the moat is full, sluices can be opened */
static int guns;                     /* how many batteries fell to incoming water */
static int razor;                    /* flyer, NONE */
static int razor_left;               /* its hull when we fell */
static int reserve;                  /* when the next patrol comes */
static int flight;                   /* and which one it is */
static int sluice_x[TOWERS]={3880,3480,4280,3680,4080};
static int sluice_y[TOWERS]={7160,7270,7270,7110,7110};
static int path_order[TOWERS]={1,2,3,4,0};
static int flood_x;
static int flood_y;
static int moat;
static int fallen;
static int by_water;
static int seen;                     /* the flood among the towers has been shown */
static int told;                     /* how a torpedo is used has been said */

/* The axis loses about twenty metres from one lake to the next. */
static int bed(int x){ return HEIGHT(548)+HEIGHT(x-MOUTH)/15; }

/* The pale rib crosses the whole bowl. It rises only where its bed is
 * normally dry. The pilot has room to strike from either side. */
static int high(int x, int y){
  int d=fx_abs(y-AXIS);
  int a=fx_abs((x-MOUTH+SPACING*2+SPACING/2)%SPACING-SPACING/2);
  int width=28+fx_min(42,a*2/5);
  int rise=fx_max(0,(d-width)*2);
  if (a<20 && x>MOUTH-25 && x<SOURCE+25) rise=fx_max(rise,fx_min(19,(20-a)*2));
  return bed(x)+HEIGHT(rise);
}

/* Shape the spillway on entering the sortie, leaving the terrain of
 * the previous convoy mission intact on disk. Mark every touched block
 * for course_restore, including the wet cells at the spring. */
static void basins(void){
  int x0=END_X/4-10, x1=SOURCE/4+45;
  int y0=(AXIS-SIDE-36)/4, y1=(AXIS+SIDE+36)/4;
  for (int j=y0;j<=y1;++j) for (int i=x0;i<=x1;++i){
    int x=i*4+2, y=j*4+2;
    int edge=fx_min(fx_min(x-END_X+40,SOURCE+180-x),SIDE+36-fx_abs(y-AXIS));
    if (edge<=0) continue;
    int at=LAND_AT(i,j), z=high(x,y);
    if (x<3950) z=bed(x)+HEIGHT(fx_max(0,fx_abs(y-AXIS)-30));
    if (x>SOURCE+95) z+=HEIGHT((x-SOURCE-95)/2);
    g_ground[at]=(unsigned short)(g_ground[at]+(z-g_ground[at])*fx_min(edge,36)/36);
    g_cover[at]=z>bed(x)+HEIGHT(10) ? COVER_SHELLS : COVER_DAMP;
    g_water[at]=(unsigned short)(x>SOURCE ? fx_max(0,bed(SOURCE)+HEIGHT(12)-g_ground[at]) : 0);
    g_from[at]=g_water[at] ? FROM_POND : FROM_NOBODY;
    stamp_gone(at);
  }
  land_dirty(x0,y0,x1,y1);
  land_changed(x0,y0,x1,y1);
  water_changed(x0,y0,x1,y1);
}

/* Five narrow outfalls face the south. A long, level entry pool on
 * the low side gives a returning pilot room to line up the next shot. */
static void outfalls(void){
  for (int k=0;k<TOWERS;++k){
    int x=sluice_x[k], y=sluice_y[k];
    int a=(x-80)/4,b=(x+80)/4,c=(y-190)/4,d=7400/4;
    for (int j=c;j<=d;++j) for (int i=a;i<=b;++i){
      int u=fx_abs(4*i+2-x), v=4*j+2-y;
      int lip=fx_clamp((20-fx_abs(v))*2,0,25);
      int z=HEIGHT(498+fx_max(lip,fx_max(0,u-38)));
      int blend=fx_clamp(fx_min(80-u,v+190),0,30);
      int at=LAND_AT(i,j);
      g_ground[at]=(unsigned short)(g_ground[at]+(z-g_ground[at])*blend/30);
      g_water[at]=0;
      g_from[at]=FROM_NOBODY;
      g_cover[at]=lip ? COVER_SHELLS : COVER_DAMP;
      stamp_gone(at);
    }
    land_dirty(a,c,b,d);
    land_changed(a,c,b,d);
    water_changed(a,c,b,d);
  }
}

/* Test connected cells lower than `under` metres over the bed across all
 * twelve rows of a dam, permitting a slanting cut. Neighbouring bits are
 * neighbouring four-metre cells. */
static int cut(int number,int south,int under){
  int x=(south ? sluice_y[number] : SOURCE-number*SPACING)/4;
  int y=(south ? sluice_x[number] : AXIS)/4;
  unsigned path=0x7FFFFFFF;
  for (int i=x+5;i>=x-6 && path;--i){
    unsigned next=0;
    int half=south ? 11 : 15;
    for (int j=-half;j<=half;++j){
      unsigned bit=1u<<(j+15);
      int at=south ? LAND_AT(y+j,i) : LAND_AT(i,y+j);
      int z=south ? HEIGHT(498) : bed(i*4+2);
      if ((path&bit) && g_ground[at]<z+HEIGHT(under)) next|=bit;
    }
    path=next|(next<<1)|(next>>1);
  }
  return path!=0;
}

/* Whether a dam or a sluice is open. One that has been hit well enough
 * but has kept a thin wall somewhere gives way by itself a moment later:
 * whoever sees his bomb go off on it may count on it. */
static int opens(int number,int south){
  if (cut(number,south,OPEN)) return 1;
  if (cut(number,south,CRACKED)){
    int x=south ? sluice_x[number] : SOURCE-number*SPACING, y=south ? sluice_y[number] : AXIS;
    fx_burst(BLAST_MEDIUM,M(x),M(y),land_surface(M(x),M(y)),0,0,0);
    forge_bowl(M(x),M(y),26,14);
  }
  return 0;
}

/* Add the incoming head of water to a strip; ordinary waves, splashes
 * and flow then run on the same map used by craft and ground units. */
static void fill(int x0, int y0, int x1, int y1, int level){
  x0/=4; y0/=4; x1/=4; y1/=4;
  for (int j=y0;j<=y1;++j) for (int i=x0;i<=x1;++i){
    int at=LAND_AT(i,j), deep=level-g_ground[at];
    if (deep<=g_water[at]) continue;
    g_water[at]=(unsigned short)deep;
    g_from[at]=FROM_POND;
  }
  land_dirty(x0,y0,x1,y1);
  water_changed(x0,y0,x1,y1);
  water_wake(x0,y0,x1,y1);
}

/* Call the guns first. What stays below each emplacement is a
 * separate hardened target, uncovered when the first line falls. */
static void deploy(void){
  for (int i=0;i<TOWERS;++i){
    works[i]=NONE;
    if (down&(1<<i)) continue;
    if (mission.phase) works[i]=camp_call(CAMP_KEEP,SIDE_FOE,KIND_BUNKER,i);
    else works[i]=i ? camp_call(CAMP_KEEP,SIDE_FOE,KIND_SITE,i-1) :
                      camp_call(CAMP_KEEP,SIDE_FOE,KIND_FLAK,0);
    int t=unit_target(works[i]);
    if (t==NONE){ mission_lost("FORTRESS BATTERY MISSING"); return; }
    g_target[t].bits |= TARGET_GOAL;
    g_target[t].hull=g_target[t].hull_most=mission.phase ? 63 : 23;
  }
}

/* The rush reaches a battery first. The second flood scours its base
 * only after a pilot blows the corresponding exit on the far bank. */
static void wash(int i){
  int t=unit_target(works[i]);
  if (t==NONE) return;
  int x=g_target[t].x, y=g_target[t].y, z=g_target[t].z;
  if (target_hurt(t,g_target[t].hull,TARGET_ME,HOW_FLOOD)){
    if (mission.phase){ ++by_water; forge_bowl(x,y,53,34); }
    else ++guns;
    fx_burst(BLAST_LARGE|BLAST_THORN,x,y,z,0,0,0);
    audio_effect(SFX_BLAST_LARGE,190);
    spark_burst(x,y,z,PER_BEAT(3500),22,85,180,0xFD9,SPARK_SPRAY);
    spark_burst(x,y,land_surface(x,y),PER_BEAT(5200),40,110,420,0xFEC,SPARK_SPRAY);
    mission_deed(x>>16,y>>16,z>>16);
  }
}

/* Spread across the moat between the spires. The high water at each
 * outfall advances as far as the gate before spilling over. */
static void surge(void){
  if (!(broken&1) || wet) return;
  if (flood_x>END_X){
    int k=fx_clamp((SOURCE-flood_x+24)/SPACING,0,DAMS-1);
    if (!(broken&(1<<k))) return;
    /* With nothing in its way any more it comes twice as fast. */
    if (mission.beats%(broken==ALL_DAMS ? 3 : 6)) return;
    fill(flood_x-4,AXIS-SIDE,flood_x,AXIS+SIDE,bed(flood_x)+HEIGHT(10));
    flood_x-=4;
    if (flood_x<=END_X) say(HUD_WREN,"WATER IN THE MOAT!");
    if (!(flood_x%32)) spark_burst(M(flood_x),M(AXIS),HEIGHT_TO_FIX(bed(flood_x))+M(10),PER_BEAT(2200),9,63,112,0xFEA,SPARK_SPRAY);
  } else if (flood_y>7400){
    if (mission.beats%4) return;
    int r=fx_min(444,36+AXIS-flood_y);
    fill(END_X-r,flood_y-4,END_X+r,flood_y,HEIGHT(511+(flood_y-7400)/15));
    flood_y-=4;
  } else {
    if (mission.beats%3) return;
    int y=7400-moat;
    /* What one has worked for: the towers go down one after another. */
    if (!mission.phase && !seen && mission_sees(3880,7130,560)){
      seen=1;
      mission_watch(3880,7130,520,260);
    }
    for (int i=0;i<TOWERS;++i) if (y>sluice_y[i]+20)
      fill(sluice_x[i]-43,y-4,sluice_x[i]+43,y,HEIGHT(509));
    moat+=4;
    if (!mission.phase && moat%60==0 && swept<TOWERS){
      static int order[TOWERS]={3,4,0,1,2};
      wash(order[swept++]);
    }
    if (moat>=300) wet=1;
  }
}

/* Check each lock against the actual ground. A telltale jet travels
 * down the opened race for four seconds before its pier gives way. */
static void drains(void){
  int slot=0;
  for (int k=0;k<TOWERS;++k){
    int i=path_order[k], x=sluice_x[i], y=sluice_y[i];
    if (unit_target(works[i])==NONE) continue;
    if (!(poured&(1<<i)) && opens(i,1)){
      poured|=1<<i;
      surge_at[i]=y+24;
      mission_points(460,"SLUICE");
      audio_effect(SFX_WATER_ARRIVE,195);
    }
    if (!(poured&(1<<i))){
      if (slot<3) mission_mark(slot++,x,y,529,"SLUICE");
      continue;
    }
    if (!wet) continue;
    int pos=surge_at[i];
    fill(x-39,pos-8,x+39,pos,HEIGHT(509));
    spark_burst(M(x),M(pos),M(510),PER_BEAT(2500),7,47,122,0xBFF,SPARK_SPRAY);
    surge_at[i]-=8;
    if (pos<=y-148) wash(i);
  }
  while (slot<3) mission_mark(slot++,0,0,0,NULL);
}

/* The battlefield and masks survive a fall. The new patrol and fresh
 * targets are created only after the runtime clears the combat pools. */
void fortress_open(void){
  mission.middle[0]=4460; mission.middle[1]=7420; mission.far=2030;
  if (!mission.beats){
    basins();
    outfalls();
    broken=moat=swept=down=fallen=by_water=guns=wet=poured=seen=told=0;
    flood_x=SOURCE+24; flood_y=AXIS;
    if (mission.phase){
      /* Starting a test at the second checkpoint still needs real
       * water behind the gates. Prime the moat, then fill its races. */
      broken=ALL_DAMS;
      flood_x=END_X;
      flood_y=7400;
      guns=TOWERS;
      fill(END_X-440,7400,END_X+440,7440,HEIGHT(511));
    }
  }
  razor=NONE;
  if (!mission.beats) razor_left=RAZOR_HULL;
  if (mission.phase==2) mission_start(3500,6500,330,60);
  else if (mission.phase) mission_start(3480,6440,245,90);
  else mission_start(6040,AXIS,133,180);
  reserve=mission.beats+462;
  flight=0;
  if (mission.phase<2) deploy();
}

/* Neighbouring batteries alternate so a jet can turn across the
 * firing line. Suppress duplicate points after a checkpoint. */
static void count(void){
  int n=0;
  for (int i=0;i<TOWERS;++i){
    if (unit_target(works[i])!=NONE){
      int first=(mission.beats/238)%TOWERS;
      unit_fire(works[i],i==first || i==(first+2)%TOWERS);
    } else { down|=1<<i; ++n; }
  }
  int washed=mission.phase ? by_water : guns;
  if (n>washed) mission.bonus=-1;
  dare_count(mission.phase ? TOWERS+by_water : guns,2*TOWERS);
  if (n>fallen){
    mission_points((mission.phase ? 1180 : 630)*(n-fallen),mission.phase ? "BUNKER" : "TOWER");
    fallen=n;
  }
  goal_count(0,fallen);
}

/* Mark the next live outlet. Ignore the order in which they were cut,
 * so a second attack run can pick up any that were missed. */
static void dams(void){
  int n=0, slot=0;
  for (int i=0;i<DAMS;++i){
    if (!(broken&(1<<i)) && opens(i,0)){
      broken |= 1<<i;
      mission_points(460,"DAM");
      audio_effect(SFX_WATER_ARRIVE,202);
      if (broken==ALL_DAMS && !mission.phase){
        say_now(HUD_MAGPIE,"HERE IT COMES. GET OUT\nOF THE VALLEY!");
        mission_deed(flood_x,AXIS,mission_over(flood_x,AXIS,8));
      }
    }
    if (broken&(1<<i)){ ++n; continue; }
    if (slot>=3) continue;
    int x=SOURCE-i*SPACING;
    mission_mark(slot++,x,AXIS,mission_over(x,AXIS,6),i ? "DAM" : "SPRING");
  }
  while (slot<3) mission_mark(slot++,0,0,0,NULL);
  if (!mission.phase) goal_count(1,n);
}

/* Between two bombing runs there is somebody to shake off first: by
 * turns a Needle and a swarm. Among the bunkers, which send no seekers,
 * the Needles come in pairs. They enter from the opposite side of the
 * court, visible above the skyline.
 * Whoever has shot them down has ten seconds without anybody. */
static void patrol(void){
  int left=flyers_left(SIDE_FOE);
  if (left && mission.phase<2) reserve=fx_max(reserve,mission.beats+600);
  if (mission.beats<reserve || left>=2) return;
  reserve=mission.beats+(mission.phase==2 ? 1500 : 1020);
  int x=mission.phase ? 3560 : 4710;
  if ((flight++&1) || mission.phase==2) flyer_squad(KIND_SPARROW,SIDE_FOE,mission.phase==2 ? 2 : 3,x,6730,741,DEGREES(73),ORDER_FREE,NONE,NULL);
  else flyer_squad(KIND_DART,SIDE_FOE,(mission.phase ? g_skill>110 : g_skill>170) ? 2 : 1,x,6730,741,DEGREES(73),ORDER_ATTACK,TARGET_ME,NULL);
}

/* No repairs this time: he rams and shoots until he falls. */
static void last_guard(void){
  if (AT(0)){
    int x=4300, y=7350;
    goal_set(0,"RAZOR",0);
    mission_supply(3880,6900,220);
    mission_shout("RAZOR");
    say_now(HUD_RAZOR,"YOU CUT ME DOWN.\nI GREW BACK.");
    razor=flyer_new(KIND_ACE,SIDE_FOE,x,y,mission_over(x,y,260),DEGREES(215));
    flyer_name(razor,NAME_RIVET);
    int t=flyer_target(razor);
    if (t==NONE){ mission_won(); return; }
    g_target[t].hull_most=RAZOR_HULL;
    g_target[t].hull=razor_left;
    g_target[t].worth=2500;
    g_target[t].reach=M(14);
    g_target[t].bits|=TARGET_GOAL;
    flyer_order(razor,ORDER_ATTACK,TARGET_ME,0);
    flyer_speed(razor,g_skill<160 ? 100 : 112);
    flyer_squad(KIND_SPARROW,SIDE_FOE,g_skill<160 ? 1 : 2,x+90,y+60,mission_over(x,y,300),DEGREES(215),ORDER_FREE,NONE,NULL);
    reserve=mission.beats+1300;
  }
  if (AT(30)) mission_supply(3700,6700,220);
  patrol();
  int t=flyer_target(razor);
  if (t==NONE){
    say_now(HUD_MAGPIE,"LET US SEE HIM GROW OUT OF THAT.");
    mission_won();
    return;
  }
  razor_left=g_target[t].hull;
  mission_bar("RAZOR",razor_left*256/RAZOR_HULL);
}

/* The reservoirs and the five sluices have independent marks. Direct
 * destruction also works if the pilot came without trench torpedoes. */
void fortress_beat(void){
  if (mission.phase==2){
    surge();
    last_guard();
    return;
  }
  if (AT(0)){
    if (!mission.phase){
      goal_set(0,"BREAK THE TOWERS",TOWERS);
      goal_set(1,"OPEN THE DAMS",DAMS);
      if (!broken) say(HUD_HERON,"OPEN THE SPRING, THEN THE DAMS.\nTHE FLOOD TAKES THE TOWERS.");
    } else {
      goal_set(0,"BREAK THE BUNKERS",TOWERS);
      mission_shout("THE BUNKERS");
      say_now(HUD_MAGPIE,"BOMB THE BUNKERS. OR CUT THE\nSLUICES AND DROWN THEM.");
    }
  }
  if (AT(9) && !mission.phase && !told && broken!=ALL_DAMS && (arms.special[0]==ARM_TORPEDO || arms.special[1]==ARM_TORPEDO)){
    told=1;
    say(HUD_WREN,"AIM SHORT. THE TORPEDO RUNS\nUNDER THE DAM.");
  }
  patrol();
  surge();
  if (!(mission.since%10)){
    if (!mission.phase || broken!=ALL_DAMS) dams();
    else drains();
  }
  if (!wet && (broken&1)){
    mission_mark(3,flood_x,flood_y,mission_over(flood_x,flood_y,22),"SURGE");
  } else mission_mark(3,0,0,0,NULL);
  count();
  if (fallen!=TOWERS) return;
  if (mission.phase){
    mission.bonus=guns==TOWERS && by_water==TOWERS ? 1 : -1;
    for (int j=0;j<4;++j) mission_mark(j,0,0,0,NULL);
    mission_next();
  } else {
    mission_next();
    fallen=down=0;
    deploy();
  }
}

/* A white pair of lights marks the entry side of each breach, where
 * the torpedo must go in before it reaches the raised lip. */
void fortress_draw(struct Frame* f){
  if (mission.phase==2) return;
  if (mission.phase && broken==ALL_DAMS){
    for (int i=0;i<TOWERS;++i){
      if ((down|poured)&(1<<i)) continue;
      int y=M(sluice_y[i]-55);
      for (int side=-1;side<=1;side+=2){
        int x=M(sluice_x[i]+side*16);
        glow_add(f,x,y,land_surface(x,y)+M(5),1480,0xEFF,GLOW_ROUND);
      }
    }
    return;
  }
  for (int i=0;i<DAMS;++i){
    if (broken&(1<<i)) continue;
    int x=M(SOURCE-i*SPACING+55);
    for (int side=-1;side<=1;side+=2){
      int y=M(AXIS+side*15);
      glow_add(f,x,y,land_surface(x,y)+M(5),1380,0xEFF,GLOW_ROUND);
    }
  }
}
