/* Three abreast in the canal, in long separate arcs around the moat.
 * Each hull has a berth along the same measured route. On open water
 * they can turn, close up or fan out while keeping their order. */
#include "sea_run.h"
#include "land_load.h"
#include "figures.h"
#include "spark.h"
#include "harbour.h"

#define NEAR_HULLS 14
#define BOARD_TIME 480
#define PACE M(20)                   /* distance between rows along the canal */
#define HALF_LINE M(390)
#define DITCH M(445)                 /* distance from the moat to y=3070 */
#define OFFING M(4013)

/* A hull has a position relative to the line, a village lamp, and its
 * own memory of which crests it has already crossed this time. */
struct Hull {
  int x; int y; int z;
  int u; int v;
  int yaw;
  int passed;
  int dark;
  int light[3];
};
static struct Hull boats[FLEET_SIZE];
static short craft[5] = {FIG_BOAT_NUT,FIG_BOAT_SEED,FIG_BOAT_SHELL,FIG_BOAT_CORK,FIG_BOAT_PAPER};
static short lamp[8] = {0x6CF,0x5AF,0xBEE,0x89F,0xFE9,0xAFD,0x9BF,0x6BF};
static int boarding;
static int sailing;
static int breach;
static int turn_at;                  /* end of the collecting ditch */
static int clear_at;                 /* beyond the Wall */
static int offshore;                 /* beginning of the straight run */
static int outside;
static int detour[3][2];             /* how far aside of its place the gap lies that a file steers for, at the first and the second crest */
static int through;
static int lost_way;
static int backwash;
int g_mouth_x;
int g_run;
int g_embarked;

/* Start from the ordinary moorings, including on a return to the title. */
void fleet_open(void){
  g_embarked = boarding = sailing = outside = through = lost_way = backwash = 0;
  g_mouth_x = OFFING;
  g_run = 0;
  towers_open();
}

/* The boats on opposite shores alternate at the canal. The first row
 * on either side joins the straight before its opposite number arrives. */
static void channel(struct Hull* b, int s, int rank, int lane){
  int cross = lane*M(7);
  if (s<0){
    int sign = rank&1 ? -1 : 1;
    int angle = -ANGLE_QUARTER-sign*(s/1710);
    int radius = M(485)+sign*lane*M(13);
    b->x = HARBOUR_X + BYDIR(radius,fx_cos(angle));
    b->y = HARBOUR_Y + BYDIR(radius,fx_sin(angle));
    b->yaw = angle-sign*ANGLE_QUARTER;
    if (s>-M(42)){
      int t = (s+M(42))/10752;
      b->x += ((HARBOUR_X+cross-b->x)>>8)*t;
      b->y += ((M(3515)-s-b->y)>>8)*t;
      b->yaw += fx_turn(b->yaw,-ANGLE_QUARTER)*t/256;
    }
  } else if (s<DITCH){
    b->x = HARBOUR_X + cross;
    b->y = M(3515)-s;
    b->yaw = -ANGLE_QUARTER;
  } else if (s<turn_at){
    int dir = breach>HARBOUR_X ? 1 : -1;
    b->x = HARBOUR_X + dir*(s-DITCH);
    b->y = M(3070) + dir*cross;
    b->yaw = dir>0 ? 0 : ANGLE_HALF;
  } else if (s<clear_at){
    b->x = breach + cross;
    b->y = M(3070)-(s-turn_at);
    b->yaw = -ANGLE_QUARTER;
  } else {
    int k = fx_div(s-clear_at,offshore-clear_at);
    b->x = breach + FXMUL(OFFING-breach,k) + cross;
    b->y = M(2850)-k*50;
    b->yaw = fx_atan2(-M(50),OFFING-breach);
  }
  int at = land_at(b->x>>CELL_SHIFT,b->y>>CELL_SHIFT);
  b->z = HEIGHT_TO_FIX(g_ground[at]+g_water[at]);
}

/* Distribute the village lights among the harbour stairs. The lamps
 * already on the five towers start at their own heights. */
void fleet_board(void){
  if (g_embarked) return;
  g_embarked = 1;
  int n = 0;
  for (int i = 0; i<FLEET_SIZE; ++i){
    struct Hull* b = &boats[i];
    b->passed = b->dark = 0;
    channel(b,-(i/3)*PACE,i/3,i%3-1);
    int* p = b->light;
    int yaw = fx_atan2(b->y-HARBOUR_Y,b->x-HARBOUR_X);
    p[0] = HARBOUR_X + BYDIR(M(335),fx_cos(yaw));
    p[1] = HARBOUR_Y + BYDIR(M(335),fx_sin(yaw));
    p[2] = land_ground(p[0],p[1])+M(4);
    while (g_land && n<g_land->nthing){
      struct LandThing* t = &g_things[n++];
      if (t->kind!=THING_LAMP || fx_abs(t->x-HARBOUR_X)>M(690) || fx_abs(t->y-HARBOUR_Y)>M(690)) continue;
      p[0] = t->x;
      p[1] = t->y;
      p[2] = thing_z(n-1);
      break;
    }
  }
}

/* The old gate is at 3400. The breakwater beyond its ditch lies at 3000. */
void fleet_go(int x, int y){
  (void)y;
  if (!g_embarked) fleet_board();
  if (sailing>0) return;
  int ready = sailing<0;
  sailing = 1;
  boarding = BOARD_TIME;
  breach = fx_clamp(x,M(3700),M(4900));
  turn_at = DITCH+fx_abs(breach-HARBOUR_X);
  clear_at = turn_at+M(220);
  offshore = clear_at+fx_hypot(OFFING-breach,M(50));
  g_run = (ready ? DITCH : 0)-offshore-HALF_LINE;
}

/* For a running start, the front rank waits in the collecting ditch.
 * The tail still follows both arcs of the moat. */
void fleet_ready(void){
  fleet_board();
  sailing = -1;
  boarding = BOARD_TIME;
  for (int i=0; i<FLEET_SIZE; ++i) channel(&boats[i],DITCH-(i/3)*PACE,i/3,i%3-1);
}

/* Mark each hull afresh. On a second attempt the line reforms in place. */
void fleet_reset_pass(void){
  through = lost_way = backwash = 0;
  for (int i=0; i<6; ++i) detour[i/2][i%2] = 0;
  for (int i=0; i<FLEET_SIZE; ++i) boats[i].passed = 0;
}

/* A capsized lamp belongs to its boat and returns with it. */
int fleet_failed(void){ return lost_way; }
/* Both crests of a pair must be astern of the hull. */
int fleet_safe(void){ return through; }

/* Cross only in a gap that is still wide enough for the hull. The
 * backwash takes the company together so latecomers are never stranded. */
static void crossing(struct Hull* b, int i){
  int done = g_second ? 2 : 1;
  if (b->passed>=done) return;
  if (b->u < g_crest + (b->passed ? g_second : 0)) return;
  if (wave_clear(b->v,b->passed)){
    if (++b->passed==done) ++through;
  } else {
    if (!lost_way){
      backwash = 480;
      audio_effect(SFX_SPLASH_IN,225);
    }
    lost_way = 1;
    if (!(i%5)) b->dark = 180+i;
    b->passed = done+1;
  }
}

/* The fourth sea is crossed in two files and the last in three, each through a gap of its own. */
static int file_of(int i){ return g_swell==3 ? i%2 : g_swell==6 ? i%3 : 0; }
static int middle_of(int file){ return g_swell==3 ? (file ? M(96) : -M(96)) : g_swell==6 ? (file-1)*M(184) : 0; }

/* Look every quarter of a second where the gaps are. */
static void look_ahead(void){
  for (int file = 0; file < 3; ++file) for (int second = 0; second <= (g_second!=0); ++second){
    int gap = g_swell>1 ? wave_gap(middle_of(file),second) : 0;
    detour[file][second] = gap==WAVE_NONE ? 0 : gap;
  }
}

/* Close up for a single passage, separate round the shoal, or go in
 * three columns. Changes are speed-limited in both directions. */
static void open_sea(struct Hull* b, int i, int rank, int lane){
  int across = (i%6*2-5)*M(3);
  int along = (19-i/6*2)*M(9);
  if (g_swell==3){
    along = (19-i/6*2)*M(7);
    across = middle_of(i%2) + (i%6/2-1)*M(11);
  } else if (g_swell==5){
    /* Close ranks before taking the pair in quick succession. */
    across = (i%8*2-7)*M(3);
    along = (7-i/8)*M(15);
  } else if (g_swell==6){
    across = middle_of(i%3) + (i/3%4*2-3)*M(8);
    along = (9-i/12*2)*M(11);
  }
  /* A gap that lies somewhat aside will do as well: the line steers for it. */
  if (g_waves && g_swell>1 && !lost_way && b->passed<=(g_second!=0)) across += detour[file_of(i)][b->passed];
  if (!g_waves || lost_way){
    across = lane*M(17) + fx_sin(g_beats*33+i*597)*24;
    along = HALF_LINE-rank*PACE;
  }
  int v = fx_toward(b->v, across, PER_BEAT(1480));
  int u = fx_toward(b->u,g_run+along,(backwash ? PER_BEAT(3100) : outside<FLEET_SIZE ? PER_BEAT(3700) : PER_BEAT(2580)));
  int turn = backwash ? ANGLE_HALF : (v-b->v)/2;
  b->yaw += fx_clamp(fx_turn(b->yaw,OUTWARD+turn),-410,410);
  b->v = v;
  b->u = u;
  b->x = SEA_X(u,v);
  b->y = SEA_Y(u,v);
  b->z = HEIGHT_TO_FIX(g_sea);
  if (b->dark) --b->dark;
  if (g_waves){
    b->z += wave_at(u,v);
    if (wave_state()==WAVE_RUNNING) crossing(b,i);
  }
}

/* Lay the line out as after the whole passage for a test flight. */
void fleet_at_sea(void){
  g_run = M(815);
  outside = FLEET_SIZE;
  for (int i=0; i<FLEET_SIZE; ++i){
    struct Hull* b = &boats[i];
    b->u = g_run+HALF_LINE-(i/3)*PACE;
    b->v = (i%3-1)*M(17);
    b->yaw = OUTWARD;
    open_sea(b,i,i/3,i%3-1);
  }
}

/* A line going too far beyond its escort heaves to. It remains in reach
 * after a missed approach and after a return from a fall. */
void fleet_beat(void){
  towers_beat();
  if (!g_embarked || sailing<0) return;
  if (!sailing){
    if (boarding<BOARD_TIME){
      if (!(boarding%60)) audio_effect(SFX_FLAG_BELL,134+boarding/6);
      ++boarding;
    }
    return;
  }
  int pace = outside<FLEET_SIZE ? PER_BEAT(3550) : PER_BEAT(1400);
  if (backwash){
    pace = g_run>M(510) ? -PER_BEAT(3000) : 0;
    --backwash;
  } else if (g_run>M(680) && g_run>RUN(me.bird.x,me.bird.y)+M(540) && g_swell!=6) pace = 0;
  if (g_waves && g_swell==2 && g_crest-g_run<M(315) && !through && !lost_way) pace = 0;
  /* Keep the line within the flying field during repeated attempts. */
  if (g_run>M(3640) && !backwash) pace = 0;
  g_run += pace;
  outside = 0;
  if (g_waves && !(g_ticks&15)) look_ahead();
  for (int i=0; i<FLEET_SIZE; ++i){
    struct Hull* b = &boats[i];
    int rank = i/3, lane = i%3-1;
    int s = g_run+offshore+HALF_LINE-rank*PACE;
    if (s>=turn_at+M(120)) ++outside;
    if (s<offshore){
      channel(b,s,rank,lane);
      b->u = 0;
      b->v = lane*M(7);
    } else open_sea(b,i,rank,lane);
  }
}

/* Follow an actual middle rank through the bends of the canal. */
void fleet_middle(int* p){
  struct Hull* b = &boats[FLEET_SIZE/2+1];
  p[0] = g_embarked ? b->x : HARBOUR_X;
  p[1] = g_embarked ? b->y : M(3515);
  p[2] = g_embarked ? b->z : HEIGHT_TO_FIX(g_sea);
}

/* Walk the light down to the quay in two legs. */
static void boarding_light(struct Frame* f, struct Hull* b, int i, int colour){
  int t = fx_clamp((boarding-i%70)*256/410,0,256);
  int x = b->light[0] + ((b->x-b->light[0])>>8)*t;
  int y = b->light[1] + ((b->y-b->light[1])>>8)*t;
  int z = b->light[2] + ((b->z+M(6)-b->light[2])>>8)*t;
  int at = land_at(x>>CELL_SHIFT,y>>CELL_SHIFT);
  z = fx_max(z,HEIGHT_TO_FIX(g_ground[at])+M(3));
  glow_add(f,x,y,z,1050,colour,GLOW_ROUND);
}

/* Tilt the keel along the travelling water. Bow foam spreads to either
 * side. A short waving arm is enough at this distance. */
static void hull(struct Frame* f, struct Hull* b, int i, int z, int colour, int range2){
  int yaw = b->yaw, pitch = fx_sin(g_beats*221+i*301)>>6;
  int roll = fx_sin(g_beats*360+i*893)>>5;
  if (g_waves && b->u>0){
    int dz = wave_at(b->u+M(5),b->v)-wave_at(b->u-M(5),b->v);
    pitch += fx_turn(0,fx_atan2(dz,M(10)));
    roll += fx_turn(0,fx_atan2(wave_at(b->u,b->v+M(3))-wave_at(b->u,b->v-M(3)),M(6)));
  }
  int fig = craft[i%5];
  struct FigureDraw* d = figure_add(f,fig,figure_first(fig,fig==FIG_BOAT_PAPER ? 0 : 2),b->x,b->y,z);
  figure_turn(d,yaw,pitch,roll);
  d->scale = (short)(112 + (i*7%3)*25);
  if (range2>310*310) return;
  int a[3], q[3];
  a[0] = b->x; a[1] = b->y; a[2] = z+M(3);
  int c = fx_cos(yaw), s = fx_sin(yaw);
  q[0] = b->x - s*6;
  q[1] = b->y + c*6;
  q[2] = z + M(5) + fx_sin(g_beats*790+i*1975)*3;
  stroke_add(f,a,q,92,56,colour,STROKE_COVERS);
  glow_add(f,a[0],a[1],a[2],148,0x9CE,GLOW_GRAIN);
  if (sailing<=0 || fx_abs(pitch)>DEGREES(12)) return;
  a[2] = z+CM(72);
  for (int k=-1;k<=1;k+=2){
    q[0] = a[0]-c*63-k*s*17;
    q[1] = a[1]-s*63+k*c*17;
    q[2] = a[2];
    stroke_add(f,a,q,78,15,0x976,STROKE_LIGHT);
  }
}

/* Keep the distant hull under its lamp, broad at the stern. Its
 * heading and heave are the same as those of the full model. */
static void far_hull(struct Frame* f, int i){
  struct Hull* b = &boats[i];
  int dx = fx_cos(b->yaw)*20, dy = fx_sin(b->yaw)*20;
  int a[3], q[3];
  a[0] = b->x-dx; a[1] = b->y-dy;
  q[0] = b->x+dx; q[1] = b->y+dy;
  q[2] = a[2] = b->z+M(1)+fx_sin(g_beats*230+i*8321)*2;
  stroke_add(f,a,q,390,175,0x348,STROKE_LIT);
}

/* Sort by squared distance to the eye, including altitude. When a
 * closer boat displaces the last one, it still needs its hull stroke. */
void fleet_draw(struct Frame* f){
  if (!g_embarked) return;
  int near[NEAR_HULLS], range[NEAR_HULLS], count=0;
  for (int i=0; i<FLEET_SIZE; ++i){
    struct Hull* b = &boats[i];
    int far;
    int colour = lamp[i&7];
    if (boarding<BOARD_TIME) boarding_light(f,b,i,colour);
    if (!in_sight(f,b->x,b->y,b->z,M(16),&far)) continue;
    int z = b->z + fx_sin(g_beats*230+i*8321)*2;
    if (!b->dark && boarding>=BOARD_TIME && (g_swell!=2 || !g_waves || through || (g_beats+i/6)%38>9)){
      int size = fx_clamp(600+(far>>15),650,4600);
      glow_add(f,b->x,b->y,z+M(6),size,colour,GLOW_ROUND);
      int a[3], q[3];
      a[0]=b->x; a[1]=b->y; a[2]=z+M(1);
      int t = fx_clamp(2200/(1+(far>>16)),1,38);
      q[0]=a[0]+((f->cam.x-b->x)>>8)*t;
      q[1]=a[1]+((f->cam.y-b->y)>>8)*t;
      q[2]=a[2];
      stroke_add(f,a,q,174+(far>>16),34,colour,STROKE_LIGHT);
    }
    int dx = (b->x-f->cam.x)>>16, dy = (b->y-f->cam.y)>>16, dz = (z-f->cam.z)>>16;
    int r2 = dx*dx+dy*dy+dz*dz;
    if (r2>350*350 || (count==NEAR_HULLS && r2>=range[count-1])){
      far_hull(f,i);
      continue;
    }
    if (count==NEAR_HULLS) far_hull(f,near[count-1]);
    int j = count<NEAR_HULLS ? count++ : NEAR_HULLS-1;
    while (j && r2<range[j-1]){
      near[j]=near[j-1]; range[j]=range[j-1]; --j;
    }
    near[j]=i; range[j]=r2;
  }
  for (int j=0;j<count;++j){
    int i = near[j];
    struct Hull* b = &boats[i];
    hull(f,b,i,b->z+fx_sin(g_beats*230+i*8321)*2,lamp[i&7],range[j]);
  }
}
