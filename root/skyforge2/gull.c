/* THE LEVIATHAN. The neck follows its own horizon, the outer
 * primaries follow the shoulders half a stroke late. All coordinates
 * are 16.16 metres. The joint centres are those of the rigid figures. */
#include "gull.h"
#include "sea_run.h"
#include "spark.h"
#include "blast.h"
#include "figures.h"
#include "harbour.h"

#define DOWNSTROKE 182
#define WAIT_PECK 438
#define PECK_TIME 50
#define FLIGHT_TIME 1500
#define BREAK_AWAY 275
#define CUT_BEATS 101
#define RETURN_TIME 560
#define PLUMES 9

/* One rigid segment, with its own axes relative to the world. */
struct Joint {
  int p[3];
  int yaw;
  int pitch;
  int roll;
};
/* A detached primary keeps its fall and crosswind as it rolls over. */
struct Plume {
  int p[3];
  int age;
  int yaw;
};
struct Gull gull;
static struct Joint trunk, neck, face, tail;
static struct Joint inner[2], outer[2], thigh[2], shank[2];
static struct Plume feather[PLUMES];
static int next;
static int speed;
static int lean;
static int fold;
static int tilt;
static int blink;
static int bill;
static int ray;                      /* sweep remaining */
static int focus[3];                 /* locked centre of the burn */
static int fire_at[3];               /* beam end this beat */
static int shore[3];                 /* the point of impact */
static int foot[2][3];
static int bite[3];
static int weak[GULL_MARKS][3];
static int hit_rest;
static int sunk;                     /* beats since it has come down in the sea */
static int torn;                     /* bits: joints that are broken for good, in the air and after */
static int wound[GULL_MARKS][3];     /* and where they burn */
static int beat;
static int start[3];
static int flying_in;
static int bow;
static int wall;
static int defended;
static int spray;
static int splash[3];
static int wheel;
static int free_at;
static int pass;
static int active;

/* Keep the pose changes local to the joint, with no matrix accumulation. */
static void joint(struct Joint* j, int* p, int yaw, int pitch, int roll){
  for (int k=0; k<3; ++k) j->p[k]=p[k];
  j->yaw=yaw; j->pitch=pitch; j->roll=roll;
}

/* Transform the sculptor's forward, port and vertical distances in the
 * same roll-pitch-yaw order as figure_turn. */
static void point(int* p, struct Joint* j, int x, int y, int z){
  int a = fx_cos(j->roll), b = fx_sin(j->roll);
  int left = y*a-z*b, high = z*a+y*b;
  a = fx_cos(j->pitch); b = fx_sin(j->pitch);
  int along = x*a-BYDIR(high,b);
  p[2] = j->p[2]+(x*b+BYDIR(high,a))*4;
  a = fx_cos(j->yaw); b = fx_sin(j->yaw);
  p[0] = j->p[0]+(BYDIR(along,a)-BYDIR(left,b))*4;
  p[1] = j->p[1]+(BYDIR(along,b)+BYDIR(left,a))*4;
}

/* Linear interpolation without multiplying two whole world coordinates. */
static int blend(int a, int b, int k){ return a+((b-a)>>8)*k; }

/* The feet tuck backwards. The head turns first, independent of the
 * bank, while the wingtips follow the root with a delay. */
static void pose(void){
  int p[3], yaw = gull.yaw, t = gull.since;
  int flight = gull.stage!=GULL_QUAY || flying_in || free_at;
  int flap = flight ? fx_sin(t*DOWNSTROKE) : 0;
  int h = fx_clamp(fold,0,256);
  joint(&trunk,gull.body,yaw,tilt,lean);
  point(p,&trunk,-155,0,10);
  joint(&tail,p,yaw,tilt+(flap>>4),lean);
  point(p,&trunk,155,0,18);
  int towards = fx_turn(yaw,fx_atan2(me.bird.y-p[1],me.bird.x-p[0]));
  int gaze = fx_clamp(towards,-DEGREES(68),DEGREES(68));
  if (gull.warning || gull.trapped || flying_in || ray) gaze = 0;
  if (gull.stage==GULL_AIR && (t%780)>200) gaze /= 5;
  int stretch = flight ? -tilt/2 + (flap>>5) : DEGREES(38);
  joint(&neck,p,yaw+gaze/3,blend(stretch,-DEGREES(75),bow),lean/3);
  point(p,&neck,110,0,12);
  joint(&face,p,yaw+gaze,blend(-tilt/6,-DEGREES(83),bow),lean/8);
  point(bite,&face,120,0,-6);
  for (int i=0;i<2;++i){
    int side = i ? -1 : 1;
    int phase = (t*DOWNSTROKE)&ANGLE_MASK;
    int alpha = lean+side*blend(flap/4,-DEGREES(42),h);
    int beta = lean+side*blend(fx_sin(phase-7100)/3,DEGREES(18),h);
    int sweep = h*DEGREES(56)/256;
    point(p,&trunk,20,side*68,22);
    joint(&inner[i],p,yaw+side*sweep,tilt,alpha);
    point(p,&inner[i],0,side*262,0);
    joint(&outer[i],p,yaw+side*(sweep+DEGREES(6)),tilt,beta);
    point(p,&trunk,-20,side*36,-54);
    int step = flight ? -DEGREES(62) : side*fx_sin(beat*445)/6;
    joint(&thigh[i],p,yaw,step,0);
    point(p,&thigh[i],0,0,-105);
    joint(&shank[i],p,yaw,flight ? -DEGREES(87) : step+DEGREES(4),0);
    point(foot[i],&shank[i],30,0,-125);
    if (gull.stage==GULL_QUAY){
      point(weak[i],&face,38,side*26,12);
      point(weak[2+i],&shank[i],25,0,-114);
    } else point(weak[i+1],&inner[i],0,side*225,7);
  }
  point(wound[0],&tail,-101,0,10);
  point(wound[1],&inner[0],0,225,7);
  point(wound[2],&inner[1],0,-225,7);
  point(wound[3],&neck,54,0,16);
  if (gull.stage==GULL_AIR){
    for (int i=0;i<3;++i){
      weak[0][i] = wound[0][i];
      weak[3][i] = wound[3][i];
    }
  } else if (gull.stage==GULL_DIVE) point(weak[0],&trunk,48,0,54);
}

/* Remove just the slots owned by this encounter. A reset may have
 * already given one of those numbers to somebody else. */
void gull_shut(void){
  if (!active) return;
  for (int i=0;i<GULL_MARKS;++i){
    int slot = gull.mark[i];
    if (slot>0 && g_target[slot].kind==KIND_GIANT && g_target[slot].owner==80+i) target_gone(slot);
    gull.mark[i] = NONE;
  }
  active = 0;
}

/* A new set of joints becomes vulnerable with each change in flight. */
static void stage_begin(int stage){
  gull_shut();
  active = 1;
  gull.stage = stage;
  sunk = 0;
  gull.since = gull.warning = gull.hits = gull.trapped = 0;
  hit_rest = free_at = pass = defended = gull.missed = 0;
  if (stage!=GULL_GONE) torn = stage==GULL_DIVE ? 15 : 0;
  for (int i=0;i<GULL_MARKS;++i) gull.mark[i] = NONE;
}

/* Restart from a reproducible flight line. On the first sighting the
 * silhouette starts on the far side of the last boats. */
void gull_open(int stage, int arrive){
  stage_begin(stage);
  gull.leaving = next = beat = ray = wheel = spray = 0;
  blink = bill = tilt = lean = bow = wall = 0;
  for (int i=0;i<PLUMES;++i) feather[i].age = 0;
  flying_in = arrive && stage==GULL_QUAY ? FLIGHT_TIME : 0;
  gull.shields = stage==GULL_QUAY ? 15 : 0;
  fold = stage==GULL_QUAY && !flying_in ? 256 : 0;
  speed = PER_BEAT(12000);
  start[0] = SEA_X(g_run+M(960),0);
  start[1] = SEA_Y(g_run+M(960),0);
  start[2] = M(784);
  gull.body[0] = M(4300);
  gull.body[1] = M(3650);
  gull.body[2] = stage==GULL_QUAY ? M(548) : M(877);
  gull.yaw = stage==GULL_AIR ? DEGREES(47) : -ANGLE_QUARTER;
  if (flying_in) for (int i=0; i<3; ++i) gull.body[i]=start[i];
  pose();
}

/* Follow a moving point, including its velocity for the gunsight.
 * Re-arm a struck place only after it has recoiled. */
static void mark(int i, int open, int hp, int radius){
  int slot = gull.mark[i];
  if (slot==NONE){
    slot = target_new(KIND_GIANT,SIDE_WILD,80+i,hp,M(radius),450);
    if (slot==NONE) return;
    gull.mark[i] = slot;
    g_target[slot].x = weak[i][0];
    g_target[slot].y = weak[i][1];
    g_target[slot].z = weak[i][2];
  }
  struct Target* a = &g_target[slot];
  a->vx = weak[i][0]-a->x; a->vy = weak[i][1]-a->y; a->vz = weak[i][2]-a->z;
  a->x = weak[i][0]; a->y = weak[i][1]; a->z = weak[i][2];
  a->bits = open ? TARGET_GOAL|TARGET_LOCKS : TARGET_CLOSED|TARGET_HIDDEN;
}

/* A shard of armour separates from the wing tips and rolls as it comes down. */
static void loose(int side){
  struct Plume* a = &feather[next];
  next = (next+1)%PLUMES;
  point(a->p,&outer[side],-55,side ? -249 : 249,0);
  a->yaw = gull.yaw;
  a->age = 600;
}

/* Count a burst only once, even if a blast caught both eyes. */
static void hits(void){
  if (hit_rest) --hit_rest;
  int n = gull.stage==GULL_DIVE ? 1 : GULL_MARKS;
  for (int i=0;i<n;++i){
    int slot = gull.mark[i];
    if (slot==NONE || g_target[slot].hull) continue;
    target_gone(slot);
    gull.mark[i] = NONE;
    if (gull.shields){
      gull.shields &= ~(1<<i);
      audio_effect(SFX_BLAST_MED,244);
      spark_burst(weak[i][0],weak[i][1],weak[i][2],PER_BEAT(6200),24,79,195,0xF5D,SPARK_LIGHT);
      continue;
    }
    if (hit_rest) continue;
    ++gull.hits;
    hit_rest = gull.stage==GULL_DIVE ? 75 : 252;
    /* The blow tears it loose: the next one takes another dive. */
    if (gull.stage==GULL_DIVE) gull.trapped = fx_min(gull.trapped,40);
    int* p = weak[i];
    spark_burst(p[0],p[1],p[2],PER_BEAT(3200),17,75,240,0xFFF,SPARK_SPRAY);
    if (gull.stage==GULL_AIR){
      torn |= 1<<i;
      loose(i&1);
      loose(i&1);
      fx_burst(BLAST_LARGE|BLAST_THORN,p[0],p[1],p[2],0,0,0);
    }
    audio_effect(SFX_GIANT_HURT,218);
  }
}

/* A ring runs from the beak along the wet ground, dying away at 310 m. */
static void splash_beat(void){
  if (!spray) return;
  int r = (106-spray)*3;
  --spray;
  if (fx_abs((fx_hypot(me.bird.x-splash[0],me.bird.y-splash[1])>>16)-r)<9 && me.bird.z<splash[2]+M(32))
    me_hurt(splash[0],splash[1],splash[2]);
}

/* A peck lands where it was marked, not at the player's new position. */
static void strike(void){
  int x = bite[0], y = bite[1], z = land_surface(x,y);
  forge_bowl(x,y,48,18);
  spark_burst(x,y,z,PER_BEAT(3200),27,80,320,0xBDF,SPARK_SPRAY);
  audio_effect(SFX_SPLASH_IN,255);
  spray = 105;
  splash[0]=x; splash[1]=y; splash[2]=z;
  if (fx_hypot3(me.bird.x-x,me.bird.y-y,me.bird.z-z)<M(82)) me_hurt(x,y,z);
}

/* Pass over the whole convoy on the way to the Citadel. A shallow last turn
 * gives time to circle around the lowered head. */
static void arrive(void){
  int t = FLIGHT_TIME - --flying_in;
  int k = t*4096/FLIGHT_TIME;
  int turn = fx_clamp(t-1160,0,340);
  gull.body[0] = start[0]+((M(4300)-start[0])>>12)*k;
  gull.body[1] = start[1]+((M(3650)-start[1])>>12)*k;
  gull.body[2] = M(784) - turn*M(1)/2 - (turn*turn/436)*16384;
  gull.yaw = fx_atan2(M(3650)-start[1],M(4300)-start[0])-turn*DEGREES(114)/340;
  fold = fx_clamp((turn-235)*3,0,256);
  lean = -fx_sin(turn*96)>>2;
}

/* The white warning line locks before the jaw opens. Burn the actual
 * ground along the sweep, or take a ship caught between its endpoints. */
static void sweep(void){
  int k = CUT_BEATS/2-ray;
  int side = k*6;
  fire_at[0] = focus[0]-side*fx_sin(gull.yaw)*4;
  fire_at[1] = focus[1]+side*fx_cos(gull.yaw)*4;
  fire_at[2] = land_surface(fire_at[0],fire_at[1]);
  if (!(ray%4)){
    forge_bowl(fire_at[0],fire_at[1],19,10);
    spark_burst(fire_at[0],fire_at[1],fire_at[2],PER_BEAT(2600),4,42,83,0xF6D,SPARK_LIGHT);
  }
  int u[3];
  for (int i=0;i<3;++i) u[i]=(fire_at[i]-bite[i])>>16;
  int x=(me.bird.x-bite[0])>>16, y=(me.bird.y-bite[1])>>16, z=(me.bird.z-bite[2])>>16;
  int dot = x*u[0]+y*u[1]+z*u[2];
  int length = u[0]*u[0]+u[1]*u[1]+u[2]*u[2];
  int at = fx_clamp(dot,0,length)*128/fx_max(1,length);
  x-=u[0]*at/128; y-=u[1]*at/128; z-=u[2]*at/128;
  if (x*x+y*y+z*z<32*32) me_hurt(bite[0],bite[1],bite[2]);
  --ray;
}

/* Hovering pylons share a revolution but have independent vertical
 * motion. Their target slots become available for the eyes after all
 * four are shattered. */
static void shield(void){
  for (int i=0;i<4;++i) if (gull.shields&(1<<i)){
    int angle = gull.since*43+i*ANGLE_QUARTER;
    weak[i][0]=gull.body[0]+fx_cos(angle)*1232;
    weak[i][1]=gull.body[1]+fx_sin(angle)*1232;
    weak[i][2]=gull.body[2]+fx_sin(angle*3)*375;
    mark(i,1,27,25);
  }
}

/* The open jaw follows a fixed sweep once the warning has finished. */
static void quay(void){
  if (flying_in){ arrive(); return; }
  int t = ++beat%WAIT_PECK;
  if (t==1 && !free_at){
    gull.warning = PECK_TIME;
    audio_effect(SFX_WARN_WAVE,216);
    int dx=me.bird.x-gull.body[0], dy=me.bird.y-gull.body[1];
    int scale=fx_min(256,M(567)/(fx_max(1,fx_hypot(dx,dy)>>8)));
    focus[0]=gull.body[0]+(dx>>8)*scale;
    focus[1]=gull.body[1]+(dy>>8)*scale;
    focus[2]=land_surface(focus[0],focus[1]);
  }
  if (gull.warning){
    int a = fx_atan2(focus[1]-gull.body[1],focus[0]-gull.body[0]);
    gull.yaw += fx_clamp(fx_turn(gull.yaw,a),-264,264);
    if (!--gull.warning){ ray=CUT_BEATS; audio_effect(SFX_BLAST_LARGE,231); }
  }
  bow = fx_clamp((t-29)*6,0,129)-fx_clamp((t-151)*3,0,129);
  tilt = -bow*DEGREES(14)/256;
  bill = ray>0;
  blink = hit_rest>120 || t%172<28;
  if (ray) sweep();
  if (t>=158){
    gull.body[0] += fx_cos(beat*73);
    gull.body[1] += fx_sin(beat*73)/3;
    if (!(beat%74)) audio_effect(SFX_GIANT_STEP,157);
  }
  int floor = land_surface(gull.body[0],gull.body[1]);
  gull.body[2] = fx_toward(gull.body[2],floor+M(282),M(2));
  if (gull.hits>=3){
    if (!free_at){
      free_at = gull.since;
      audio_effect(SFX_WARN_WAVE,245);
    }
    int age = gull.since-free_at;
    fold = fx_max(0,256-age*2);
    gull.body[2] += M(3);
    if (age==74) me_push(-PER_BEAT(2900),PER_BEAT(2100),PER_BEAT(2600));
    if (age>167){ stage_begin(GULL_AIR); gull.yaw = DEGREES(47); }
  }
}

/* A rising turn over the mountains and a long shallow pass over the
 * flats. Each corner has room for the outer primary and a turning chase. */
static short way_x[6]={6430,6380,3170,1310,2010,5240};
static short way_y[6]={5830,6840,6940,4560,1820,1920};
static short way_z[6]={990,1210,1080,840,610,730};

/* Add the slipstream to the speed, leaving the engine's part alone.
 * Riding a loose shard or the crown of the back restores boost. */
static void slip(int push, int skim){
  struct Bird* b = &me.bird;
  int extra = fx_toward(b->extra,push,CM(3));
  if (extra>b->extra){
    b->speed += extra-b->extra;
    b->extra = extra;
  }
  if (skim){
    b->skims = 256;
    b->boost = fx_min(BOOST_MOST,b->boost+3);
    b->lift = fx_max(b->lift,CM(11));
  }
}

/* Measure clearance in the moving frame, including the two long,
 * differently angled sections of each wing on the downstroke. */
static void wake(void){
  struct Bird* b = &me.bird;
  int x = b->x-gull.body[0], y = b->y-gull.body[1];
  int c = fx_cos(gull.yaw), s = fx_sin(gull.yaw);
  int u = (BYDIR(x,c)+BYDIR(y,s))>>16;
  int v = (BYDIR(y,c)-BYDIR(x,s))>>16;
  int z = (b->z-gull.body[2])>>16;
  int a = fx_abs(v);
  if (u>-1190 && u<160 && a<150-u/5 && fx_abs(z)<210 && fx_abs(fx_turn(b->yaw,gull.yaw))<DEGREES(48)){
    int back = 63-u*u/720-a*a/85;
    int over = u>-160 && a<68 && z>=back-8 && z<back+26;
    if (over && z<back+3) b->z += M(back+3-z);
    slip(PER_BEAT(4520),over);
  }
  if (u<-112 || u>78 || a<68 || a>650) return;
  int i = v<0;
  struct Joint* j = a>330 ? &outer[i] : &inner[i];
  int h = (j->p[2]>>16)+((a-(a>330 ? 330 : 68))*fx_sin(j->roll)*(i ? -1 : 1)>>14);
  int under = h-(b->z>>16);
  if (under>0 && under<185 && fx_cos(gull.since*DOWNSTROKE)<-1200)
    b->z -= fx_min(CM(46),fx_max(0,b->above-M(5)));
  if (fx_abs(under)<9 && fx_abs(lean)>DEGREES(40)) me_hurt(j->p[0],j->p[1],j->p[2]);
}

/* Shards glide on for ten seconds. Catch a shard on its bright
 * upper side to ride it, or be buffeted by the quill from below. */
static void plumes(void){
  for (int i=0;i<PLUMES;++i){
    struct Plume* a = &feather[i];
    if (!a->age) continue;
    --a->age;
    a->yaw += fx_sin(a->age*316)>>8;
    a->p[0] += fx_cos(a->yaw)*3;
    a->p[1] += fx_sin(a->yaw)*3;
    a->p[2] += fx_sin(a->age*513)-CM(22);
    int z = me.bird.z-a->p[2];
    if (fx_abs(z)>M(24) || fx_hypot(me.bird.x-a->p[0],me.bird.y-a->p[1])>M(39)) continue;
    if (z>=0) slip(PER_BEAT(5750),1);
    else if (z>-M(8)){
      me_push(fx_cos(a->yaw)*5,fx_sin(a->yaw)*5,-CM(41));
      a->age = 0;
    }
  }
}

/* A regular, readable wingbeat interrupted by a roll and a snap back
 * at the pursuer. The long side of the circuit invites a straight run. */
static void chase(void){
  int t = gull.since;
  int dx = M(way_x[wheel])-gull.body[0], dy = M(way_y[wheel])-gull.body[1];
  int dz = M(way_z[wheel])-gull.body[2];
  if (fx_hypot(dx,dy)<M(315)) wheel = (wheel+1)%6;
  int turn = fx_clamp(fx_turn(gull.yaw,fx_atan2(dy,dx)),-97,97);
  gull.yaw = (gull.yaw+turn)&ANGLE_MASK;
  int roll = (t+390)%1050;
  lean = fx_toward(lean,-turn*44,84);
  if (roll<280) lean = fx_sin(roll*234)*3/4;
  tilt = fx_toward(tilt,fx_clamp(dz>>12,-1100,2200),32);
  gull.body[0] += BYDIR(speed,fx_cos(gull.yaw));
  gull.body[1] += BYDIR(speed,fx_sin(gull.yaw));
  gull.body[2] += fx_clamp(dz/120,-CM(37),CM(49))+(fx_sin(t*DOWNSTROKE)>>1);
  blink = t%217<17;
  bill = t%780<94;
  if (t%780==94 && fx_hypot3(me.bird.x-bite[0],me.bird.y-bite[1],me.bird.z-bite[2])<M(92))
    me_hurt(bite[0],bite[1],bite[2]);
  if (!(t%219)) loose((t/219)&1);
  if (gull.hits>=4 && hit_rest<64) stage_begin(GULL_DIVE);
}

/* Commit to an intercept just over a second before striking. Record
 * the original ground so a crater dug while the shadow closes counts. */
static void aim(void){
  struct Bird* b = &me.bird;
  int ahead = b->speed*fx_min(gull.warning,68);
  gull.aim[0] = fx_clamp(b->x+BYDIR(ahead,b->nose_x),M(90),M(8090));
  gull.aim[1] = fx_clamp(b->y+BYDIR(ahead,b->nose_y),M(90),M(8090));
  gull.aim[2] = land_surface(gull.aim[0],gull.aim[1]);
  wall = gull.aim[2];
  defended = b->above<M(68);
}

/* Test actual relief across the approach. A narrow ridge in front of
 * the pilot intercepts the bill even if a valley floor lies beyond it. */
static int relief(int* at){
  int best = wall, low = wall;
  at[0] = gull.aim[0];
  at[1] = gull.aim[1];
  for (int i=-10;i<=10;++i){
    int x = gull.aim[0]+i*fx_cos(gull.yaw)*24;
    int y = gull.aim[1]+i*fx_sin(gull.yaw)*24;
    int h = land_ground(x,y);
    low = fx_min(low,land_surface(x,y));
    if (h>best){ best=h; at[0]=x; at[1]=y; }
  }
  at[2] = best;
  return best-low>=M(11) || best>=wall+M(9) || wall<=M(268);
}

/* In the last beat of the dive: does it run into something? Then that is where it lands. */
static int intercept(void){
  int at[3];
  if (!defended || !relief(at)) return 0;
  for (int i=0;i<3;++i) gull.aim[i] = at[i];
  return 1;
}

int gull_bait(void){
  int at[3];
  return !defended ? 0 : relief(at) ? 2 : 1;
}

/* The broken ship tries to regain the high air, shedding its tips.
 * The long descent finishes just astern of the convoy. */
static void leave(void){
  int t = ++gull.leaving;
  gull.trapped=0;
  if (t==1){
    for (int i=0;i<3;++i) start[i]=gull.body[i];
    shore[0]=SEA_X(g_run-M(475),0);
    shore[1]=SEA_Y(g_run-M(475),0);
    shore[2]=HEIGHT_TO_FIX(g_sea);
  }
  int angle = fx_atan2(shore[1]-start[1],shore[0]-start[0]);
  gull.yaw += fx_clamp(fx_turn(gull.yaw,angle),-212,212);
  bow=fx_max(0,256-t*3);
  lean=fx_sin(t*240)>>2;
  tilt=fx_cos(t*ANGLE_HALF/RETURN_TIME)>>2;
  blink=bill=0;
  int k=t*4096/RETURN_TIME;
  for (int i=0;i<3;++i) gull.body[i]=start[i]+((shore[i]-start[i])>>12)*k;
  gull.body[2]+=fx_sin(t*ANGLE_HALF/RETURN_TIME)*2480;
  if (!(t%46)){
    int side=(t/46)&1;
    loose(side);
    int* p=outer[side].p;
    spark_burst(p[0],p[1],p[2],PER_BEAT(9700),28,91,463,0xF8F,SPARK_LIGHT);
    audio_effect(SFX_BLAST_MED,205);
  }
  if (t==RETURN_TIME){
    audio_effect(SFX_BLAST_LARGE,255);
    spark_burst(shore[0],shore[1],shore[2],PER_BEAT(15300),57,122,936,0xEEF,SPARK_SPRAY);
    stage_begin(GULL_GONE);
  }
}

/* Climb around to the sun, then dive through the growing shadow. The
 * point of the bill, not the centre of the figure, lands on the mark. */
static void dive(void){
  if (gull.hits>=2 || gull.leaving){ leave(); return; }
  if (gull.trapped){
    blink = gull.trapped%210<16;
    if (!--gull.trapped) pass = 0;
    return;
  }
  if (++pass<=BREAK_AWAY){
    int left = BREAK_AWAY-pass+1;
    gull.body[0] += (me.bird.x-M(836)-gull.body[0])/left;
    gull.body[1] += (me.bird.y-M(338)-gull.body[1])/left;
    gull.body[2] += (fx_max(me.bird.z+M(714),M(1330))-gull.body[2])/left;
    gull.yaw += fx_clamp(fx_turn(gull.yaw,DEGREES(22)),-239,239);
    tilt = fx_toward(tilt,0,166);
    lean = fx_toward(lean,0,155);
    bow = fx_max(0,bow-4);
    blink = bill = 0;
    if (pass==BREAK_AWAY){
      gull.warning = 262;
      aim();
      audio_effect(SFX_WARN_WAVE,255);
    }
    return;
  }
  int t = gull.warning;
  if (t>=68) aim();
  if (t==68) audio_effect(SFX_WARN_WAVE,247);
  if (t==1){
    int low = defended;
    defended = intercept();
    gull.missed = defended ? 0 : low ? 2 : 1;
  }
  bow = fx_min(256,2*(262-t));
  tilt = -bow*DEGREES(24)/256;
  bill = t>20;
  pose();
  for (int i=0;i<3;++i) gull.body[i]+=(gull.aim[i]-bite[i])/t;
  if (--gull.warning) return;
  pose();
  if (defended){
    gull.trapped = 674;
    audio_effect(SFX_GIANT_STEP,255);
    spark_burst(bite[0],bite[1],bite[2],PER_BEAT(3100),24,92,113,0x7AC,SPARK_GRAIN);
  } else {
    strike();
    pass = 0;
  }
}

/* Register vulnerable places after posing so drawing, sight and shots
 * use the very same animation frame. */
void gull_beat(void){
  if (!active || gull.stage==GULL_GONE) return;
  ++gull.since;
  hits();
  splash_beat();
  plumes();
  if (gull.stage==GULL_QUAY) quay();
  else if (gull.stage==GULL_AIR) chase();
  else dive();
  pose();
  /* What is broken stays broken and burns, one after another. */
  int k = gull.since/3&3;
  if (!(gull.since%3) && torn>>k&1)
    spark_new(wound[k][0],wound[k][1],wound[k][2],0,0,PER_BEAT(400),54,2900,0x223,SPARK_PUFF);
  int open = !hit_rest && !gull.leaving;
  if (gull.stage==GULL_QUAY){
    /* The pylons lead the attack across the fleet. A pilot who turns
     * with the ship can strip them even on the flight to the quay. */
    if (gull.shields) shield();
    else if (!flying_in) for (int i=0;i<2;++i) mark(i,open && !blink && !free_at,20,24);
  } else if (gull.stage==GULL_AIR){
    wake();
    for (int i=0;i<4;++i) if (!(torn>>i&1)) mark(i,open,29,i==3 ? 35 : 51);
  } else if (gull.stage==GULL_DIVE) mark(0,open && gull.trapped,24,53);
}

#define SINKS_FOR 230                /* beats that it can still be seen */
void gull_sinks(void){
  static short after[7] = {2,11,19,30,44,61,85}, ahead[7] = {0,90,-80,40,-150,130,-30}, aside[7] = {0,60,-120,190,40,-210,80};
  if (gull.stage!=GULL_GONE || ++sunk>SINKS_FOR) return;
  ++gull.since;
  gull.body[2] -= CM(18)+sunk*CM(1)/3;
  tilt = fx_toward(tilt,-DEGREES(13),90);
  lean = fx_toward(lean,DEGREES(24),60);
  pose();
  for (int i=0;i<7;++i) if (sunk==after[i]){
    int p[3];
    point(p,&trunk,ahead[i],aside[i],20);
    fx_burst(BLAST_LARGE|(i&1 ? BLAST_THORN : 0),p[0],p[1],fx_max(p[2],shore[2]+M(6)),0,0,0);
    spark_burst(p[0],p[1],shore[2]+M(4),PER_BEAT(6400),18,80,900,0xEEF,SPARK_SPRAY);
    audio_effect(SFX_BLAST_LARGE,250-i*12);
  }
  if (sunk%3==0) spark_new(gull.body[0]+spark_about(M(60)),gull.body[1]+spark_about(M(60)),shore[2]+M(8),0,0,PER_BEAT(1500),90,3600,sunk&1 ? 0x223 : 0xBBC,SPARK_PUFF);
}

/* Pose a rigid part about its documented socket. */
static void part(struct Frame* f, struct Joint* j, int id, int frame){
  struct FigureDraw* d = figure_add(f,id,frame,j->p[0],j->p[1],j->p[2]);
  if (d) figure_turn(d,j->yaw,j->pitch,j->roll);
}

/* A live filament links each orbital generator to the shell. Flicker
 * white before firing, with a fine sight line along the ground. */
static void corona(struct Frame* f){
  for (int i=0;i<4;++i) if ((gull.shields&(1<<i)) && gull.mark[i]!=NONE){
    int* p=weak[i];
    struct FigureDraw* d=figure_add(f,FIG_MINE,0,p[0],p[1],p[2]);
    if (d){ d->scale=1320; figure_turn(d,gull.since*221,0,0); }
    stroke_add(f,p,gull.body,560,93,0xB38,STROKE_LIGHT);
    glow_add(f,p[0],p[1],p[2],4700+(fx_sin(gull.since*370+i*11420)>>4),0xF5E,GLOW_ROUND);
  }
  if (gull.stage!=GULL_QUAY) return;
  if (gull.warning){
    int a[3], b[3];
    int dx=fx_sin(gull.yaw)*1200, dy=fx_cos(gull.yaw)*1200;
    a[0]=focus[0]-dx; a[1]=focus[1]+dy; a[2]=focus[2]+M(9);
    b[0]=focus[0]+dx; b[1]=focus[1]-dy; b[2]=focus[2]+M(9);
    stroke_add(f,a,b,334,334,0xF7F,STROKE_LIGHT);
    stroke_add(f,bite,focus,320,174,0xC4B,STROKE_LIGHT);
    glow_add(f,bite[0],bite[1],bite[2],(54-gull.warning)*152,0xFFF,GLOW_ROUND);
  }
  if (ray){
    stroke_add(f,bite,fire_at,5230,3720,0xB2A,STROKE_LIGHT);
    stroke_add(f,bite,fire_at,1150,1640,0xFFF,STROKE_LIGHT);
    glow_add(f,fire_at[0],fire_at[1],fire_at[2],7150,0xF7F,GLOW_ROUND);
  }
}

/* One soft penumbra under the glide, closing on a much darker centre
 * as the dive becomes inescapable. Cast widths are whole metres. */
static void shade(struct Frame* f){
  if (f->casts>=CASTS_MAX) return;
  int dive_now = gull.stage==GULL_DIVE && gull.warning;
  int* p = dive_now ? gull.aim : gull.body;
  struct Cast* c = &f->cast[f->casts++];
  c->what = CAST_ROUND;
  c->x=p[0]; c->y=p[1]; c->z=land_surface(p[0],p[1])+M(4);
  c->wide = dive_now ? 725-gull.warning*2 : flying_in ? 1940 : 1160;
  c->turn=gull.yaw;
  c->stretch=104;
  c->dark = dive_now ? 237-gull.warning/2 : 112;
  c->soft = dive_now ? 65 : 190;
}

/* A low broken ring at the front of the splash. */
static void ring(struct Frame* f){
  int r = (106-spray)*3;
  int a[3], b[3];
  for (int i=0;i<=40;++i){
    int angle = i*ANGLE_TURN/40;
    b[0]=splash[0]+r*4*fx_cos(angle);
    b[1]=splash[1]+r*4*fx_sin(angle);
    b[2]=splash[2]+M(1)+spray*1500;
    if (i) stroke_add(f,a,b,spray*7,spray*5,0xEBA,STROKE_LIGHT);
    for (int k=0;k<3;++k) a[k]=b[k];
  }
}

/* Every joint is the origin of one rigid figure in the current pose. */
void gull_draw(struct Frame* f){
  if (!active || (gull.stage==GULL_GONE && sunk>SINKS_FOR)) return;
  shade(f);
  if (spray) ring(f);
  corona(f);
  for (int i=0;i<GULL_MARKS;++i) if (torn>>i&1) glow_add(f,wound[i][0],wound[i][1],wound[i][2],4300+(fx_sin(gull.since*900+i*9000)>>4),0x27F,GLOW_ROUND);
  /* Its heart, as long as it is stuck: it glows through the shell and beats faster and faster. */
  if (gull.stage==GULL_DIVE && gull.trapped){
    int push = fx_max(0,fx_sin(gull.since*(1100+(674-gull.trapped)*2)));
    glow_add(f,weak[0][0],weak[0][1],weak[0][2],4200+(push>>2),0x33F,GLOW_ROUND);
    glow_add(f,weak[0][0],weak[0][1],weak[0][2],1500+(push>>4),0xDDF,GLOW_ROUND);
  }
  part(f,&trunk,FIG_GULL_BODY,0);
  part(f,&face,FIG_GULL_HEAD,bill+blink*2);
  part(f,&neck,FIG_GULL_NECK,0);
  if (gull.leaving<410) part(f,&tail,FIG_GULL_TAIL,fold>128);
  for (int i=0;i<2;++i){
    part(f,&inner[i],i ? FIG_GULL_WING_IN_R : FIG_GULL_WING_IN_L,0);
    if (gull.leaving<290+i*150) part(f,&outer[i],i ? FIG_GULL_WING_OUT_R : FIG_GULL_WING_OUT_L,0);
    part(f,&thigh[i],FIG_GULL_LEG_A,0);
    part(f,&shank[i],FIG_GULL_LEG_B,fold<128);
  }
  for (int i=0;i<PLUMES;++i){
    struct Plume* a = &feather[i];
    if (!a->age) continue;
    struct Joint j;
    joint(&j,a->p,a->yaw,fx_sin(a->age*513)>>3,fx_sin(a->age*304)>>1);
    part(f,&j,FIG_GULL_FEATHER,0);
  }
}
