/* At the last tide a front of open sea advances up the channel. The sea
 * normally fills shallows a block at a time. Here the ditch is many metres
 * below the waterline, with a held basin behind it. Advance one connected
 * front through the actual cuts, including slanting ones, before admitting
 * the higher level to that basin. All work is done in the game process. */
#include "region.h"
#include "spark.h"
#include "figures.h"
#include "plat.h"

#define HIGH_SEA HEIGHT(262)
#define WEST 912                     /* cells in the collecting ditch and lock */
#define EAST 1238
#define FIRST_ROW 735
#define GATE_ROW 845
#define FRONT_CELLS ((EAST-WEST+1)*(GATE_ROW-FIRST_ROW+1))
static int* queue;
static unsigned char* seen;
static int head, tail, breach, reached, beach, approach;

/* The first open passage, in metres. The water need not yet have reached the gates. */
int sea_breach(void){ return breach; }

/* Reserve once. A search owns all its marks until it runs out of water to explore. */
void sea_open(void){
  if (!queue) queue = (int*)plat_alloc(FRONT_CELLS*4);
  if (!seen) seen = (unsigned char*)plat_alloc(FRONT_CELLS);
  head = tail = breach = reached = beach = approach = 0;
  if (seen) for (int i = 0; i < FRONT_CELLS; ++i) seen[i] = 0;
}

/* A cell is reached at most once per flood. Raised banks stay dry. */
static void admit(int x, int y, int back){
  if (x < WEST || x > EAST || y < FIRST_ROW || y > GATE_ROW) return;
  int i = (y-FIRST_ROW)*(EAST-WEST+1)+x-WEST;
  if (seen[i] || g_ground[LAND_AT(x,y)] >= HIGH_SEA) return;
  seen[i] = (unsigned char)back;
  queue[tail++] = (y << 16) | x;
}

/* At the last sea the wet shelf appears stripe by stripe. Its inner 900 by
 * 500 metres lie exactly level. The apron slopes back into the sea. */
static void bank(void){
  if (beach >= 157) return;
  int y = 42 + beach++;
  for (int x = 347; x <= 603; ++x){
    int i = LAND_AT(x,y);
    int d = fx_max(0,fx_max(fx_abs(4*x+2-1900)-450,fx_abs(4*y+2-480)-250));
    int z = HEIGHT(264)-HEIGHT(d);
    if (z < g_ground[i]) continue;
    g_ground[i] = (unsigned short)z;
    g_cover[i] = COVER_WET;
    g_from[i] = d <= 2 ? FROM_NOBODY : FROM_SEA;
    g_water[i] = (unsigned short)fx_max(0,HIGH_SEA-z);
  }
  land_changed(347,y,603,y);
  land_dirty(347,y,603,y);
}

/* The second sailing line bears west-southwest. At the final swell the
 * tall coil above the western creek washes down to the surrounding shoal.
 * The half-width is 200 m measured normal to the course. Only the lead-in
 * narrows, to clear the south face of the wall. */
static void passage(int x){
  int cy = (1178 + x*4*1622/4013)/4;
  int a = cy-57, b = fx_min(cy+57,FIRST_ROW);
  int cut = 0;
  for (int y = a; y <= b; ++y){
    int i = LAND_AT(x,y);
    if (g_ground[i] > HEIGHT(250)){
      g_ground[i] = HEIGHT(250);
      g_loose[i] = 0;
      cut = 1;
    }
    g_water[i] = (unsigned short)(HIGH_SEA-g_ground[i]);
    g_from[i] = FROM_SEA;
  }
  if (cut){
    land_changed(x,a,x,b);
    land_dirty(x,a,x,b);
  } else water_changed(x,a,x,b);
}

/* Finish the last swell on the sailing lane even if the background tide
 * walker has not visited these blocks yet. Never raise water over high ground. */
static void swell(void){
  if (approach > FIRST_ROW) return;
  int y = approach++;
  /* Divide the width into the same number of advances as the first lane. */
  for (int k = y*1004/(FIRST_ROW+1); k < (y+1)*1004/(FIRST_ROW+1); ++k) passage(k);
  int cx = y*43/30;
  int a = fx_max(0,cx-96), b = cx+96;
  if (y > 675){ a = fx_min(a,WEST); b = fx_max(b,EAST); }
  for (int x = a; x <= b; ++x){
    int i = LAND_AT(x,y);
    if (g_ground[i] >= HIGH_SEA) continue;
    g_from[i] = FROM_SEA;
    g_water[i] = (unsigned short)(HIGH_SEA-g_ground[i]);
  }
  water_changed(a,y,b,y);
}

/* Trace the first connected path from the ditch back to the crest, then
 * centre the sailing line between the two banks. At the ditch itself water
 * has already spread sideways and its first wet cell can be on dry land
 * when projected back to the crest. Directions are the reverse of admit. */
static int crossing(int x, int y){
  int crest = 3000/CELL_M;
  while (y > crest){
    int d = seen[(y-FIRST_ROW)*(EAST-WEST+1)+x-WEST];
    x += (d==1)-(d==2);
    y += (d==3)-(d==4);
  }
  int a = x, b = x;
  while (a > WEST && g_ground[LAND_AT(a-1,y)] < HIGH_SEA) --a;
  while (b < EAST && g_ground[LAND_AT(b+1,y)] < HIGH_SEA) ++b;
  return (a+b+1)*CELL_M/2;
}

/* Called by the harbour even while our plane is elsewhere. Keep probing a
 * closed wall. Marks are cleared in bounded chunks before the next sweep. */
int sea_inlet(void){
  if (g_sea < HIGH_SEA || !queue || !seen) return 0;
  bank();
  swell();
  if (approach <= FIRST_ROW) return 0;
  if (head == tail){
    if (reached) return 1;
    for (int n = 0; head && n < 256; ++n){
      int p = queue[--head];
      seen[((p >> 16)-FIRST_ROW)*(EAST-WEST+1)+(p & 65535)-WEST] = 0;
    }
    tail = head;
    if (head) return 0;
    for (int x = WEST; x <= EAST; ++x) admit(x,FIRST_ROW,5);
  }
  /* Fill a few dozen cells, then let the ordinary solver work at the lip. */
  int x0 = EAST, x1 = WEST, y0 = GATE_ROW, y1 = FIRST_ROW;
  for (int n = 0; head < tail && n < 78; ++n){
    int p = queue[head++], x = p & 65535, y = p >> 16;
    int i = LAND_AT(x,y);
    if (g_ground[i] >= HIGH_SEA) continue;
    if (y == 3044/CELL_M && !breach) breach = crossing(x,y);
    if (g_from[i] == FROM_HELD || y == GATE_ROW){
      reached = 1;
      continue;
    }
    if (g_from[i] != FROM_SEA || g_ground[i]+g_water[i] != HIGH_SEA){
      g_from[i] = FROM_SEA;
      g_water[i] = (unsigned short)(HIGH_SEA-g_ground[i]);
      g_flow[i] = 0;
      x0 = fx_min(x0,x); x1 = fx_max(x1,x);
      y0 = fx_min(y0,y); y1 = fx_max(y1,y);
    }
    admit(x-1,y,1); admit(x+1,y,2); admit(x,y-1,3); admit(x,y+1,4);
  }
  if (x1 >= x0) water_changed(x0,y0,x1,y1);
  return reached;
}

/* The long current follows the lamp line. A weaker stream carries grains
 * back at the outer edge of the shelf. */
static int drift(void){
  int y = me.bird.y >> 16;
  int off = y - 1040 - ((me.bird.x >> 16)-4270)*7/18;
  if (fx_abs(off) < 110) return -PER_BEAT(780);
  return y < 400 ? PER_BEAT(420) : 0;
}

/* Drifting grains make the push of the current visible from either direction. */
void sea_beat(void){
  if (!me.bird.under || me.bird.y > M(1200)) return;
  int v = drift();
  if (!v) return;
  me_push(v,v*7/18,0);
  int x = me.bird.x + M(spark_about(76)), y = me.bird.y + M(spark_about(76));
  int z = me.bird.z + M(spark_about(19));
  if (z < land_surface(x,y) && z > land_ground(x,y))
    spark_new(x,y,z,v*3,v*7/6,0,80,86,0x9DC,SPARK_FLOAT);
}

#define REEFS 10
/* Basalt heads in regions/sea.py, in metres. */
static short reefs[20] = {655,650,1040,960,2750,830,3510,395,4470,860,
                           4820,520,5420,810,6210,410,6960,890,7640,610};

/* A fan of waving flowers and a slow red star on the shoulder of a rock. */
static void reef(struct Frame* f, int x, int y){
  for (int j = 0; j < 7; ++j){
    int a = j*9300;
    int u = x + BYDIR(M(26),fx_cos(a)), v = y + BYDIR(M(26),fx_sin(a));
    int z = land_ground(u,v);
    if (!in_sight(f,u,v,z,M(23),NULL)) continue;
    int fig = j ? FIG_FLOWER : FIG_STAR;
    int act = j ? FLOWER_OPEN : STAR_CREEP;
    struct FigureDraw* d = figure_add(f,fig,figure_wave(fig,act,g_ticks/14+j),u,v,z);
    figure_turn(d,a,fx_sin(g_ticks*390+a)/14,0);
    d->scale = (short)(j ? 143 : 182);
  }
}

/* The two wings peel away, then turn back towards the school. */
static void school(struct Frame* f, int x, int y, int seed){
  int r = fx_max(0,110-us_far(x,y));
  for (int j = 0; j < 16; ++j){
    int a = g_ticks*73 + j*3283 + seed;
    int side = j&1 ? 1 : -1;
    int u = x + BYDIR(M(51),fx_cos(a)), v = y + M(side*(6+r/2)) + BYDIR(M(19),fx_sin(a));
    int z = land_surface(u,v) - M(22+j%5*3) + fx_sin(a*3)*16;
    if (z < land_ground(u,v)+M(4) || !in_sight(f,u,v,z,M(13),NULL)) continue;
    int act = r ? GLASSLING_DART : GLASSLING_HOVER;
    struct FigureDraw* d = figure_add(f,FIG_GLASSLING,figure_wave(FIG_GLASSLING,act,g_ticks/7+j),u,v,z);
    d->scale = (short)(95+j%4*21);
    d->shine = 200;
    figure_turn(d,a+ANGLE_QUARTER+side*r*97,0,0);
  }
}

/* Narrow moving flecks of light sweep over the bed below the swell. */
void sea_draw(struct Frame* f){
  if (!me.bird.under) return;
  for (int i = 0; i < REEFS; ++i){
    int x = M(reefs[2*i]), y = M(reefs[2*i+1]);
    if (us_far(x,y) < 380) reef(f,x,y);
  }
  for (int i = 0; i < 13; ++i){
    int x = M(4270-i*180), y = M(1040-i*70);
    if (us_far(x,y) < 265 && i%3 == 1) school(f,x,y,i*3799);
  }
  for (int j = 0; j < 32; ++j){
    int x = (me.bird.x & ~(M(32)-1)) + M((j*73&255)-110);
    int y = (me.bird.y & ~(M(32)-1)) + M((j*57&255)-110);
    x += fx_cos(g_ticks*193+j*783)*38;
    int z = land_ground(x,y)+M(1);
    if (z < land_surface(x,y) && in_sight(f,x,y,z,M(6),NULL))
      glow_add(f,x,y,z,700+fx_sin(g_ticks*461+j*1530)/32,0x364,GLOW_ROUND);
  }
}
