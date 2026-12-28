/* A sea moving through the local coordinates of the crossing. The strip,
 * the wind and each keel use the same asymmetric cross-section. Missing
 * pieces are stored by distance along the crest, so the cuts move with it.
 * The parent projects all corners before publication. Only the completed
 * spans are shared with the workers, as for ordinary figures. */
#include "sea_run.h"
#include "spark.h"
#include "span.h"
#include "blast.h"

#define HALF_WIDTH 1432
#define BINS 361                     /* 8 m between entries, centred on zero */
#define BIN_CENTRE 180
#define LIFE 1020                    /* beats a passage stays fully open */
#define COMES M(860)                 /* how far before the fleet a sea begins */
#define CLOSE 180
#define ROWS 9
#define COLS 61
#define TRAVEL PER_BEAT(2600)
#define ROLL PER_BEAT(4600)          /* the same for a race */
#define PAIR 380                     /* metres between two swells of a race */
#define SINKS 300                    /* metres before the beach where one begins to sink, */
#define RISES 160                    /* and out at sea in which it grows */

extern void (*g_surface_pass)(struct Frame* f);
extern int (*g_surf_air)(int x, int y, int z);
int g_chart[4] = {262995968, 183500800, SUN_X, SUN_Y}; /* the crossing: 4013, 2800 m */
int g_waves;
int g_swell;
int g_high;
int g_second;
int g_crest;
static int state;
static int rolls;                    /* a sea for a race: how many swells follow one another before the first comes again; */
static short* rolls_high;            /* how high each is, metres, */
static int rolls_now;                /* which one is the nearest to the beach, */
static int rolls_on;                 /* and the level they roll on, 16.16 m */
static int outward;
static int clock_beat;
static int recede;
static int struck;

/* A torpedo follows the moving swell for the same fourteen steps
 * as its trench on the ground, exploding once every four beats. */
struct Fuse {
  int u;
  int v;
  int du;
  int dv;
  int second;
  int left;
};
#define FUSES 6
static struct Fuse fuse[FUSES];
static int torn[722];             /* expiration beats, separate for each crest */
static short heights[7] = {40,60,80,100,130,160,200};
static short distance[ROWS] = {-240,-116,-45,-10,0,19,72,164,345};
static short rise[ROWS] = {0,15,54,158,256,237,162,66,0};
/* What each row takes, in sixteenths, of the sky at the horizon, of shallow and of white water; the rest is deep water. The feet
 * are the sea that lies round them, so that no zone and no hour shows a seam there. */
static short mirrors[ROWS] = {7,4,1,1,0,2,2,4,7};
static short shallow[ROWS] = {0,1,3,8,2,8,5,2,0};
static short white[ROWS]   = {0,0,0,0,12,1,0,0,0};

/* The still water under the waves. */
static int level(void){ return rolls ? rolls_on : HEIGHT_TO_FIX(g_sea); }

/* A pair shares a clock and direction but each crest has its own cuts. */
static int nearest(int u){
  return g_second && u-g_crest>g_second/2;
}

/* The closing interval starts at the two edges of a cut. */
static int fullness(int v, int second){
  if (rolls){
    int u = (g_crest+second*g_second)>>16, high = rolls_high[(rolls_now+second)%rolls]*256/g_high;
    return high*fx_clamp(u,0,SINKS)/SINKS*fx_clamp(2*PAIR-u,0,RISES)/RISES;
  }
  int bin = (v+M(4))>>19;
  if (bin<=-BIN_CENTRE || bin>=BIN_CENTRE) return 0;
  int left = torn[second*BINS+BIN_CENTRE+bin]-clock_beat;
  if (left<=0) return 256;
  return left>=CLOSE ? 16 : 256-left*240/CLOSE;
}

/* The first two seas are unbroken. Later the remaining shoulder of a
 * cut must be low enough for the stern as well as the bow. */
int wave_clear(int v, int second){
  return g_swell<2 || fullness(v,second)*g_high<=40*256;
}

int wave_gate(int v, int second){
  int bin = BIN_CENTRE+((v+M(4))>>19);
  if (g_swell<2 || (unsigned)bin>=BINS) return 0;
  /* While it closes there comes a moment at which the shoulder is too high. */
  int low = fx_min(40*256/g_high,256);
  return fx_max(0,torn[second*BINS+bin]-clock_beat-(256-low)*CLOSE/240);
}

#define ASIDE 17                     /* bins: so far the boats go out of their way */
int wave_gap(int v, int second){
  for (int k = 0; k <= ASIDE; ++k) for (int side = -1; side <= 1; side += 2){
    int at = v+M(k*8*side), wide = 1;
    for (int i = -2; i <= 2 && wide; ++i) wide = wave_gate(at+M(i*8),second) > 0;
    if (wide) return M(k*8*side);
    if (!k) break;
  }
  return WAVE_NONE;
}

/* From the middle of the fleet to its last boat, metres, for each sea (open_sea in fleet.c). */
static short stern[7] = {171,171,171,133,171,105,99};
int wave_due(int second){
  int low = fx_min(40*256/g_high,256), open = LIFE+CLOSE-(256-low)*CLOSE/240;
  int left = (g_crest+second*g_second-g_run+M(stern[g_swell]))/(TRAVEL+PER_BEAT(1400));
  return left < open-45;
}

/* Fraction of full height, 0..256. Distances are interpolated in 1/64 m. */
static int profile(int d){
  int x = rolls ? (d>>10)*8/5 : d>>10; /* a swell of a race is shorter */
  if (x<=distance[0]*64 || x>=distance[ROWS-1]*64) return 0;
  int j = x>0 ? 5 : 1;
  while (x>distance[j]*64) ++j;
  return rise[j-1]+(rise[j]-rise[j-1])*(x-distance[j-1]*64)/((distance[j]-distance[j-1])*64);
}

/* Small groups of rollers overtake each other along the breaking edge. */
static int ripple_at(int v){
  int x = v>>16;
  return fx_sin(x*176+clock_beat*107) + fx_sin(x*404-clock_beat*170)/2 + fx_sin(x*991+clock_beat*320)/3;
}

/* At the joint of two seas the higher shoulder covers the other. */
int wave_at(int u, int v){
  if (fx_abs(v)>M(HALF_WIDTH)) return 0;
  int d = u-g_crest;
  int h = profile(d)*fullness(v,0);
  if (g_second) h = fx_max(h,profile(d-g_second)*fullness(v,1));
  if (!h) return 0;
  return (h + ((h>>6)*(ripple_at(v)>>6)>>6))*g_high;
}

/* Leave the quiet sea and the land to their own solver. */
int wave_surface(int x, int y){
  if (!g_waves) return WAVE_NONE;
  int h = wave_at(RUN(x,y),PORT(x,y));
  return h ? level()+h : WAVE_NONE;
}

/* Air rises along the face before the water reaches us. In the trough
 * behind it the air sinks. Fade above the crest and at the tips. */
int wave_lift(int x, int y, int z){
  int v = PORT(x,y), u = RUN(x,y);
  if (!g_waves || fx_abs(v)>M(HALF_WIDTH)) return 0;
  int second = nearest(u);
  int d = (u-g_crest-second*g_second)>>16;
  int high = ((z-level())>>16)-g_high;
  if (d < -295 || d>295 || high>88) return 0;
  int air = d<0 ? fx_min(256,fx_min(295+d,-d*6)*2) : -fx_min(75,fx_min(d,295-d));
  int strength = 8+g_high/8;
  int fade = fx_clamp((88-high)*4,0,256);
  return air*strength*fade/256*fullness(v,second);
}

/* Move the water towards the predicted point of contact. The sight
 * never moves the actual wave or consumes any part of a torpedo. */
int wave_floor(int x, int y, int beats){
  int floor = land_surface(x,y);
  if (!g_waves || state!=WAVE_RUNNING) return floor;
  int h = wave_at(RUN(x,y)+beats*(TRAVEL+(g_run>M(3640) ? PER_BEAT(1400) : 0)),PORT(x,y));
  return h ? fx_max(floor,level()+h) : floor;
}

/* The bomb reaches 48 m either side of its centre. The lighter
 * torpedo charges overlap every twelve metres along their cut. */
static void burst(int v, int second, int splash, int reach){
  int bin = BIN_CENTRE+((v+M(4))>>19);
  if (fx_abs(v)>M(HALF_WIDTH)) return;
  int u=g_crest+second*g_second;
  int z=level()+wave_at(u,v);
  int x=SEA_X(u,v), y=SEA_Y(u,v);
  for (int k=-reach;k<=reach;++k){
    if ((unsigned)(bin+k)>=BINS) continue;
    int at=second*BINS+bin+k;
    torn[at]=fx_max(torn[at],clock_beat+LIFE+CLOSE-fx_abs(k)*18);
  }
  if (!splash) return;
  fx_burst(BLAST_MEDIUM,x,y,z,0,0,0);
  spark_burst(x,y,z,PER_BEAT(4300),22,60,92,0xCFF,SPARK_SPRAY);
  audio_effect(SFX_SPLASH_OUT,214);
}

/* A bomb bursts in the shoulder as well as the lip. A torpedo keeps
 * cutting through the water even if a previous gap has already opened. */
int wave_blast(int x, int y, int z, int vx, int vy, int torpedo){
  int u=RUN(x,y), v=PORT(x,y);
  int second=nearest(u);
  int d=u-g_crest-second*g_second;
  if (!g_waves || state!=WAVE_RUNNING || fx_abs(v)>M(HALF_WIDTH) || fx_abs(d)>M(217)) return 0;
  if (z>level()+wave_at(u,v)) return 0;
  burst(v,second,1,torpedo ? 5 : 6);
  if (torpedo){
    for (int i=0;i<FUSES;++i) if (!fuse[i].left){
      int angle=fx_atan2(vy,vx)-OUTWARD;
      struct Fuse* a=&fuse[i];
      a->u=d; a->v=v;
      a->du=fx_cos(angle)*48; a->dv=fx_sin(angle)*48;
      a->second=second;
      a->left=56;
      break;
    }
  }
  return 1;
}

/* Only the breaking part, still high enough to strike, throws the jet. */
void wave_touch(void){
  if (!g_waves || state!=WAVE_RUNNING) return;
  struct Bird* b = &me.bird;
  int u = RUN(b->x,b->y), v = PORT(b->x,b->y);
  int depth = level()+wave_at(u,v)-b->z;
  if (rolls){
    /* Up with it, and whoever stays close to the water is given back some of his boost. */
    if (wave_at(u,v) < M(2) || depth < -M(26)) return;
    b->boost = fx_min(b->boost+1,BOOST_MOST);
    if (depth < -M(7)) return;
    b->z += fx_min(depth+M(7),PER_BEAT(7000));
    b->climb = fx_max(b->climb,0);
    if (!(clock_beat&3)) spark_burst(b->x,b->y,b->z-M(5),PER_BEAT(1700),5,30,110,0xFFE,SPARK_SPRAY);
    return;
  }
  if (b->swims && depth>0) b->under = depth;
  int second = nearest(u);
  int d = u-g_crest-second*g_second;
  int dz = b->z-level()-M(g_high);
  if (fx_abs(v)>M(HALF_WIDTH) || fx_abs(d)>=M(10) || dz>M(25) || dz < -M(31)) return;
  if (!wave_clear(v,second) && !(struck & (1<<second))){
    struck |= 1<<second;
    if (me_brushed(b->x+M(4),b->y+M(2),b->z-M(3))) me_push(PER_BEAT(1900),PER_BEAT(800),PER_BEAT(2700));
  }
}

/* One channel of a row's colour, 0..256: shift 16 red, 8 green, 0 blue. */
static int row_colour(struct Hour* h, int j, int shift){
  int deep = h->water_deep >> shift & 255, shoal = h->water_shoal >> shift & 255, sky = h->sky_low >> shift & 255;
  int sun = shift == 16 ? h->sun.r : shift == 8 ? h->sun.g : h->sun.b;
  int lip = fx_min(120 + sun / 2, 250);
  return (deep * (16 - mirrors[j] - shallow[j] - white[j]) + sky * mirrors[j] + shoal * shallow[j] + lip * white[j]) >> 4;
}

/* Submit an untextured surface as ordinary double-sided spans. */
static void water_strip(struct Frame* f, int second){
  static struct Vertex v[122];
  static struct FigTri face;
  int base = g_crest+second*g_second;
  int sea = level();
  int strength[COLS], along[COLS], ripple[COLS];
  for (int i=0;i<COLS;++i){
    int k = i-COLS/2;
    int a = fx_abs(k);
    /* Fine spacing across the company, long facets on the wings. */
    int s = a<=16 ? a*16 : 256+(a-16)*84;
    along[i] = k<0 ? -M(s) : M(s);
    strength[i] = fullness(along[i],second);
    ripple[i] = ripple_at(along[i]);
  }
  for (int j=0; j<ROWS; ++j){
    int prev = (1-(j&1))*COLS;
    int row = (j&1)*COLS;
    int red = row_colour(&f->hour,j,16), green = row_colour(&f->hour,j,8), blue = row_colour(&f->hour,j,0);
    for (int i=0;i<COLS;++i){
      int d = rolls ? M(distance[j])*5/8 : M(distance[j]);
      int h = rise[j]*strength[i]*g_high;
      int noise = ripple[i];
      h += (noise>>6)*(h>>12);
      int u = base+d - (noise>>2)*rise[j]/3;
      if (j==4) u -= M(g_high)/12;
      int z = sea+h;
      if (!rise[j]) z -= M(12);         /* the feet go into the sea at an angle, not along its surface */
      int w = along[i];
      struct Vertex* p = &v[row+i];
      eye_point(&f->cam,p,SEA_X(u,w),SEA_Y(u,w),z);
      project_point(&f->cam,p);
      int glint = fx_clamp(94-fx_abs((w-PORT(f->cam.x,f->cam.y))>>18),0,94);
      int k = (noise>>10) + (glint*(j==4 ? 2 : 1)>>2);
      if (j>0 && j<8) k += fx_sin(i*14440+j*12452+clock_beat*222)>>10;
      if (j==3 && noise>6000) k += noise>>8;
      if (strength[i]<80 && j>=3 && j<=5) k -= 47;
      if (!rise[j]) k = 0;
      p->plain.r = fx_clamp(red+k,0,256);
      p->plain.g = fx_clamp(green+k,0,256);
      p->plain.b = fx_clamp(blue+(k>>1),0,256);
      if (!i || !j) continue;
      if (p->outside & v[row+i-1].outside & v[prev+i].outside & v[prev+i-1].outside) continue;
      if (!span_room(2)) return;
      face.a = (short)(prev+i-1); face.b = (short)(prev+i); face.c = (short)(row+i);
      span_face(&f->cam,v,&face,TRI_BOTH,DRAWN_FIGURES);
      face.b = (short)(row+i-1);
      span_face(&f->cam,v,&face,TRI_BOTH,DRAWN_FIGURES);
    }
  }
}

/* Called only during parent-side picture preparation, after the figures. */
static void strips(struct Frame* f){
  water_strip(f,0);
  if (g_second) water_strip(f,1);
}

/* Unhook both optional passes before returning to ordinary flight. */
static void quiet(void){
  outward = g_waves = 0;
  g_surface_pass = NULL;
  g_surf_air = NULL;
}

/* The driver may restart a mission without unloading any drawing data. */
void waves_open(void){
  quiet();
  rolls = 0;
  g_chart[0] = M(4013);
  g_chart[1] = M(2800);
  g_chart[2] = SUN_X;
  g_chart[3] = SUN_Y;
  state = WAVE_IDLE;
  g_swell = -1;
  g_second = 0;
}

/* The crossing takes about forty seconds including the trailing wake. */
void waves_send(int n){
  if ((unsigned)n>=7) return;
  outward = rolls = 0;
  g_swell = n;
  g_high = heights[n];
  g_crest = g_run+COMES;
  g_second = n==5 ? M(320) : 0;
  clock_beat = struck = recede = 0;
  for (int i=0; i<2*BINS; ++i) torn[i] = 0;
  for (int i=0;i<FUSES;++i) fuse[i].left=0;
  fleet_reset_pass();
  state = WAVE_RUNNING;
  g_surface_pass = strips;
  g_surf_air = wave_lift;
  g_waves = 1;
  audio_effect(SFX_WARN_WAVE,198);
}

void waves_roll(short* high, int many, int x, int y, int yaw){
  waves_send(0);
  /* The chart runs from the beach out to sea. */
  g_chart[0] = M(x);
  g_chart[1] = M(y);
  g_chart[2] = -fx_cos(yaw);
  g_chart[3] = -fx_sin(yaw);
  g_run = 0;
  g_crest = g_second = M(PAIR);
  g_swell = 2;
  rolls = many;
  rolls_high = high;
  rolls_now = 0;
  g_high = 1;
  for (int i = 0; i < many; ++i) g_high = fx_max(g_high,high[i]);
  rolls_on = land_surface(SEA_X(M(700),0),SEA_Y(M(700),0));
}

/* An impact on the near side sends a long low wave out to sea.
 * Its slope carries the column to open water. */
void waves_release(void){
  waves_send(1);
  g_crest=g_run-M(475);
  outward=1;
  state=WAVE_PASSED;
}

/* Keep the result latched while the last of the wake goes by. */
int wave_state(void){ return state; }

/* Do not repeat a failed wave until the tumbling boats have righted
 * themselves. Progress on the other waves belongs to the mission. */
void waves_beat(void){
  if (!g_waves) return;
  if (outward){
    g_crest += PER_BEAT(20200);
    if (++clock_beat>=350) quiet();
    return;
  }
  if (rolls){
    ++clock_beat;
    g_crest -= ROLL;
    if (g_crest > 0) return;
    g_crest += g_second;
    rolls_now = (rolls_now+1)%rolls;
    audio_effect(SFX_WARN_WAVE,150);
    return;
  }
  g_crest -= TRAVEL;
  /* At the edge of the chart the line heaves to. Bring the sea to
   * the stationary company with the same closing speed. */
  if (g_run>M(3640) && !fleet_failed()) g_crest -= PER_BEAT(1400);
  ++clock_beat;
  if (state!=WAVE_RUNNING){
    if (++recede>=525) quiet();
    return;
  }
  for (int i=0;i<FUSES;++i){
    struct Fuse* a=&fuse[i];
    if (!a->left || (--a->left&3)) continue;
    a->u+=a->du; a->v+=a->dv;
    if (fx_abs(a->u)<M(277)) burst(a->v,a->second,!(a->left%12),5);
  }
  if (fleet_failed()){
    if (++recede>=270){ state = WAVE_FAILED; recede = 0; }
  } else if (fleet_safe()==FLEET_SIZE) state = WAVE_PASSED;
  if (clock_beat==1180) audio_effect(SFX_WARN_WAVE,245);
}

/* Broken highlights run independently along the lip. White gold at the
 * edge of each passage remains visible against the teal water behind it. */
void waves_draw(struct Frame* f){
  if (!g_waves) return;
  int sea = level();
  for (int n=0; n<=(g_second!=0); ++n){
    int u = g_crest+n*g_second;
    for (int i=-64; i<=64; ++i){
      int v = i*M(22)+fx_sin(clock_beat*380+i*2741)*26;
      int h = fullness(v,n);
      if (h<64) continue;
      int edge = fullness(v+M(22),n)<64 || fullness(v-M(22),n)<64;
      int foam = ripple_at(v);
      int lip = u - M(g_high)/12 - (foam>>2)*256/3;
      int x = SEA_X(lip,v), y = SEA_Y(lip,v);
      int z = sea+h*g_high*256 + (foam>>6)*h*g_high/16;
      if (!in_sight(f,x,y,z,M(35),NULL)) continue;
      int flick = fx_sin(i*1826+clock_beat*730);
      if (edge || g_swell>=2){
        int a[3], b[3];
        a[0] = x; a[1] = y; a[2] = z;
        b[0] = x+M(4)+flick*14;
        b[1] = y+M(2);
        b[2] = z-M(5)-fx_abs(flick)*68;
        stroke_add(f,a,b,330+(foam>>7),24,edge ? 0xFFF : 0xABB,STROKE_LIGHT);
        if (edge || flick>3000) glow_add(f,x,y,z+M(2)+flick*6,edge ? 1900 : 410+(flick>>5),edge ? 0xFFF : 0x8CF,GLOW_ROUND);
        if (edge || foam>5000) glow_add(f,x+flick*17,y,z+M(6)+flick*24,154,0xCDF,GLOW_GRAIN);
      }
    }
  }
}
