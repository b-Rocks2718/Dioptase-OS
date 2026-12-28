/* Fire, flying fragments, tracers and contrails. Simulation pools belong
 * to the parent. It projects a compact list while the workers make land.
 * After LAND_STAGE the commands and mapped art stay read-only through
 * DRAW_STAGE. Each process only writes its own picture rows, never depth.
 * No locks, atomics, special processor state or TLS are needed here. */
#include "blast.h"
#include "figures.h"
#include "plat.h"
#include "land.h"

#define FIRES 12
#define ROUNDS 160
#define MOTORS 16
#define TRAILS 16
#define SAMPLES 100
#define FIRE_FRAMES 24
#define DUST 24
#define BLUE 25
#define AMBER 26
#define VIOLET 27
#define THORN_FIRE 28
#define TILES 52
#define SIDE 64
#define BAND 16                       /* crew warp and draw job height */
#define BANDS 15
#define PAINTS 512                    /* rounds, 16x13 chords, 12x9 fire parts, motors */

/* Explosion centre, drag and an independently anchored ground ring. */
struct Fire {
  int age; int life; int size; int x; int y; int z; int vx; int vy; int vz;
  int gx; int gy; int ground; int dust; int thorn;
};

/* A one-beat streak, or a nozzle with power in vx. */
struct Light {
  int x; int y; int z; int vx; int vy; int vz; int colour;
};

/* One historical position, retained after the source disappears. */
struct Sample {
  int x; int y; int z; int when;
};

/* The generation in the handle protects reallocated slots. */
struct Trail {
  int id; int kind; int newest; int n; int last; int stopped;
  struct Sample at[SAMPLES];
};

static struct Fire fire[FIRES];
static struct Trail trail[TRAILS];
static struct Light round_pool[ROUNDS], motor[MOTORS];
static int now, serial, rounds, motors, next_fire;

/* Projected centre and forward distance in sixteenths of a metre. */
struct Point {
  int x; int y; int z;
};

/* A DDA stroke or a scaled atlas frame. The null tile selects a stroke.
 * Its ink and rim are premultiplied words in the atlas format. */
struct Paint {
  int x; int y; int dx; int dy; int n; int depth;
  unsigned ink; unsigned rim;
  unsigned* tile;
};

/* Store indices in submission order in every intersected row band. */
struct Pass {
  int total;
  int count[BANDS];
  unsigned short index[BANDS][PAINTS];
  struct Paint paint[PAINTS];
};
static struct Pass* pass;
static struct Pass* banks;

/* Select the projected trails, tracers and bursts for this process. */
void blast_bank(int slot){
  pass = banks+slot;
}
static unsigned* atlas;

/* Empty current events. Keep serial advancing across mission changes. */
void blast_clear(void){
  now = rounds = motors = next_fire = 0;
  for (int i = 0; i < TRAILS; ++i) trail[i].id = 0;
  for (int i = 0; i < FIRES; ++i) fire[i].life = 0;
}

/* Map the fixed-size atlas before forking the drawing crew. */
int blast_init(void){
  if (pass) return 0;
  int bytes;
  atlas = (unsigned*)plat_map_file("/skyforge2/data/blast.dat",&bytes);
  if (!atlas || bytes != TILES*SIDE*SIDE*4){
    int args[2];
    args[0] = TILES*SIDE*SIDE*4; args[1] = atlas ? bytes : 0;
    plat_log("skyforge2: expected %d bytes of effects in blast.dat, read %d\n",args);
    return -1;
  }
  pass = banks = (struct Pass*)plat_shared_pages(2*sizeof(struct Pass));
  return pass ? 0 : -1;
}

/* Drag rapidly takes the carrier's motion out of the expanding cloud. */
void blast_beat(void){
  ++now;
  rounds = motors = 0;
  for (int i = 0; i < FIRES; ++i){
    struct Fire* b = fire+i;
    if (!b->life) continue;
    if (++b->age >= b->life){ b->life = 0; continue; }
    b->x += b->vx; b->y += b->vy; b->z += b->vz + CM(6)*(1+b->size);
    b->vx -= b->vx >> 3; b->vy -= b->vy >> 3; b->vz -= b->vz >> 3;
  }
  for (int i = 0; i < TRAILS; ++i)
    if (now-trail[i].last >= SAMPLES) trail[i].id = 0;
}

/* Query the land once at impact, outside the concurrent picture pass. */
void fx_burst(int size, int x, int y, int z, int vx, int vy, int vz){
  struct Fire* b = fire+next_fire;
  if (++next_fire == FIRES) next_fire = 0;
  b->thorn = size & BLAST_THORN;
  b->size = fx_clamp(size & ~BLAST_THORN,BLAST_SMALL,BLAST_LARGE);
  b->age = 0; b->life = 30+21*b->size;
  b->gx = b->x = x; b->gy = b->y = y; b->z = z;
  b->vx = vx >> 2; b->vy = vy >> 2; b->vz = vz >> 2;
  b->ground = land_surface(x,y)+CM(35);
  b->dust = z-b->ground < M(5+7*b->size);
}

/* A short segment behind the instantaneous head of the round. */
void fx_tracer(int x, int y, int z, int vx, int vy, int vz, int colour){
  if (rounds == ROUNDS) return;
  struct Light* b = round_pool+rounds++;
  b->x = x; b->y = y; b->z = z;
  b->vx = vx; b->vy = vy; b->vz = vz;
  b->colour = colour;
}

/* Warm and cold engines share the same soft falloff. */
void fx_engine(int x, int y, int z, int power, int colour){
  if (motors == MOTORS || power <= 0) return;
  struct Light* b = motor+motors++;
  b->x = x; b->y = y; b->z = z;
  b->vx = power > 256 ? 256 : power;
  b->colour = colour == TRACER_THORN ? VIOLET : (colour&15) > (colour >> 8) ? AMBER : BLUE;
}

/* Prefer unused slots, then stopped trails, then the stalest emitter. */
int trail_new(int kind){
  int slot = 0;
  for (int i = 0; i < TRAILS; ++i){
    if (!trail[i].id){ slot = i; break; }
    if (trail[i].stopped != trail[slot].stopped ? trail[i].stopped :
        trail[i].last < trail[slot].last) slot = i;
  }
  struct Trail* t = trail+slot;
  serial = (serial+16u)&0x7ffffff0;
  if (!serial) serial = TRAILS;
  t->id = serial+slot; t->kind = kind;
  t->stopped = t->n = t->newest = 0; t->last = now;
  return t->id;
}

/* Repeated calls in the same beat refine the latest sample. */
int trail_point(int id, int x, int y, int z){
  struct Trail* t = trail+(id & (TRAILS-1));
  if (!id || id != t->id || t->stopped) return 0;
  if (!t->n || t->last != now){
    if (++t->newest == SAMPLES) t->newest = 0;
    if (t->n < SAMPLES) ++t->n;
  }
  struct Sample* s = t->at+t->newest;
  s->x = x; s->y = y; s->z = z; s->when = t->last = now;
  return 1;
}

/* Let the tail thin out until its last sample expires or is reused. */
void trail_end(int id){
  struct Trail* t = trail+(id & (TRAILS-1));
  if (id == t->id) t->stopped = 1;
}

/* Sixteenths keep all dot products signed within the 4096 m cube.
 * Limit projected coordinates too, for the stroke gradient products. */
#define DOT(v) ((dx*(v)[0]+dy*(v)[1]+dz*(v)[2]) >> 14)
static int project(struct Camera* c, struct Point* p, int x, int y, int z){
  int dx = (x-c->x)>>12, dy = (y-c->y)>>12, dz = (z-c->z)>>12;
  if (((unsigned)(dx+65536)|(unsigned)(dy+65536)|(unsigned)(dz+65536)) >= 131072) return 0;
  int d = DOT(c->ahead);
  if (d < 32) return 0;
  int u = DOT(c->right)*c->focal/d, v = DOT(c->up)*c->focal/d;
  if (((unsigned)(u+4096)|(unsigned)(v+4096)) >= 8192) return 0;
  p->x = VIEW_W/2+u; p->y = VIEW_H/2-v; p->z = d;
  return 1;
}

/* Queue an inclusive y range. The pool bound follows from the fixed
 * per-emitter limits, so an index is always valid for this new command. */
static struct Paint* queue(int lo, int hi, int z){
  int k = pass->total++;
  lo = lo < 0 ? 0 : lo/BAND;
  hi = hi >= VIEW_H ? BANDS-1 : hi/BAND;
  for (int i = lo; i <= hi; ++i) pass->index[i][pass->count[i]++] = k;
  struct Paint* p = pass->paint+k;
  p->depth = z <= 128 ? 65535 : DEEP_AT_1M*16/z;
  return p;
}

/* Scale from texel centres, keeping both ends of an ellipse in bounds. */
static void tile(struct Point* s, int frame, int w, int h){
  int x = s->x-w/2, y = s->y-h/2;
  if (x >= VIEW_W || x+w <= 0 || y >= VIEW_H || y+h <= 0) return;
  struct Paint* p = queue(y,y+h-1,s->z);
  p->tile = atlas+frame*SIDE*SIDE;
  p->x = x; p->y = y; p->dx = w; p->dy = h;
}

/* Convert BGR nibbles to rounded, premultiplied byte lanes. */
static unsigned mist(unsigned colour, int alpha){
  return ((colour | colour << 12)&0xf0f0f)*alpha+0x80808 | ((unsigned)(16-alpha)<<24);
}

/* Limit a streak along its major axis. Smoke starts at the newer end
 * of the chord and stops one pixel short to avoid double-dark seams. */
static int streak(struct Point* a, struct Point* b, int limit, unsigned core, unsigned rim){
  int x = a->x, y = a->y;
  int dx = b->x-x, dy = b->y-y;
  int u = dx < 0 ? -dx : dx, v = dy < 0 ? -dy : dy;
  int n = u > v ? u : v;
  if (n == 0){
    if (core >> 24) return 0;
    dx = 1; n = 1;
  }
  dx = dx*256/n; dy = dy*256/n;
  if (!(core >> 24) && n < 3) n = 3;
  if (n > limit) n = limit;
  int last = y+((dy*(n-1)+128)>>8);
  int lo = y < last ? y : last, hi = y > last ? y : last;
  if (lo > VIEW_H || hi < -1 || x < -n || x >= VIEW_W+n) return 0;
  struct Paint* p = queue(lo-1,hi+1,a->z);
  p->tile = NULL;
  p->x = x*256+128; p->y = y*256+128;
  p->dx = dx; p->dy = dy; p->n = n;
  p->ink = core; p->rim = rim;
  return n;
}

/* Recent bends get more samples. An old wake fades into longer chords. */
static void plume(struct Camera* c, struct Trail* t, int budget){
  static int back[14] = {0,1,3,6,10,16,23,32,43,55,67,79,90,99};
  struct Point points[2];
  int ok = 0;
  int smoke = t->kind == TRAIL_SMOKE;
  int vapour = t->kind == TRAIL_VAPOUR;
  int life = vapour ? 27 : SAMPLES;
  unsigned colour = smoke ? 0x434 : vapour ? 0xffc : 0xdef;
  for (int i = 0; i < 14 && budget > 0; ++i){
    int k = back[i];
    if (k >= t->n) k = t->n-1;
    int j = t->newest-k;
    struct Sample* s = t->at+(j < 0 ? j+SAMPLES : j);
    int age = now-s->when;
    if (age >= life) break;
    struct Point* a = points+(i&1);
    int visible = project(c,a,s->x,s->y,s->z+(smoke ? age*CM(6) : 0));
    if (ok && visible){
      int alpha = 1+(life-age)*(vapour ? 7 : 12)/life;
      budget -= streak(points+((i+1)&1),a,budget,mist(colour,alpha),
                       (vapour || alpha < 3) ? 0 : mist(colour,alpha/3));
    }
    ok = visible;
    if (k == t->n-1) break;
  }
}

/* The fire drifts up while the dust stays at impact. Bright fragments
 * spread radially, slow down and curve downwards under gravity. */
static void erupt(struct Camera* c, struct Fire* b, int cap, int seed){
  struct Point s;
  if (!project(c,&s,b->x,b->y,b->z)) return;
  int phase = b->age*FIRE_FRAMES/b->life;
  int w = fx_clamp((9+13*b->size)*c->focal*16/s.z,7,cap);
  s.z -= w*s.z/(3*c->focal);
  if (b->dust && phase < 15){
    struct Point ground;
    if (project(c,&ground,b->gx,b->gy,b->ground)){
      int d = (w*(phase+5))>>3;
      int tilt = fx_clamp(fx_abs(c->z-b->ground)/256/ground.z,46,256);
      /* Keep foreshortened dust at full breadth. Seen from above,
       * limit its area to one extra sprite's share of the frame. */
      if (d*d*tilt > cap*cap*256) d = fx_isqrt(cap*cap*256/tilt);
      ground.z -= d*ground.z/(2*c->focal);
      tile(&ground,DUST,d,fx_max(2,d*tilt>>8));
    }
  }
  tile(&s,b->thorn ? THORN_FIRE+phase : phase,w,w);
  if (phase == 0 || phase > 15) return;
  int r = w*(phase+4)/17;
  for (int i = 0; i < 3+2*b->size; ++i){
    int angle = i*25031+seed*9311;
    int dx = fx_cos(angle), dy = fx_sin(angle);
    struct Point a, tail;
    a.x = s.x+(dx*r>>14);
    a.y = s.y+(dy*r>>14)+phase*phase*w/640;
    a.z = s.z;
    tail.x = a.x-(dx>>12); tail.y = a.y-(dy>>12)-phase/5;
    if (b->thorn){
      /* A shard tumbles across the expanding radius. The facet flashes
       * once on each half-turn before cooling to obsidian. */
      int tilt = angle+b->age*(2200+173*i);
      int face = fx_cos(tilt);
      tail.x = a.x+(face>>12);
      tail.y = a.y+(fx_sin(tilt)>>12);
      streak(&a,&tail,4,fx_abs(face) < 4800 ? 0xfff : 0xe5c,0x312);
    } else streak(&a,&tail,4,phase < 10 ? 0x6df : 0x235,0x127);
  }
}

/* Stage the shared command buffer while the immutable camera is valid.
 * Divide the detail allowance among active emitters, independently of
 * how many workers will eventually draw their assigned rows. */
void blast_prepare(struct Frame* f){
  struct Camera* c = &f->cam;
  pass->total = 0;
  for (int i = 0; i < BANDS; ++i) pass->count[i] = 0;
  int trails = 0, fires = 0;
  for (int i = 0; i < TRAILS; ++i) if (trail[i].id && trail[i].n > 1) ++trails;
  for (int i = 0; i < FIRES; ++i) if (fire[i].life) ++fires;
  /* Reduce expensive overdraw gradually in a crowded fight. Preserve
   * every head, nozzle and flash before spending on soft trailing edges. */
  int load = rounds+fires*8+motors*2;
  if (trails){
    int budget = fx_min(350,(1712-3*load)/trails);
    for (int i = 0; i < TRAILS; ++i)
      if (trail[i].id && trail[i].n > 1) plume(c,trail+i,budget);
  }
  if (fires){
    int cap = fx_isqrt((4200-rounds*10-trails*35)/fires);
    for (int i = 0; i < FIRES; ++i)
      if (fire[i].life) erupt(c,fire+i,cap,i);
  }
  for (int i = 0; i < motors; ++i){
    struct Light* b = motor+i;
    struct Point p;
    if (project(c,&p,b->x,b->y,b->z)){
      int w = fx_clamp(b->vx*c->focal/4/p.z,3,motors < 4 ? 19 : motors < 10 ? 9 : 7)|1;
      /* Keep a three-pixel core inside the violet falloff at ordinary
       * engagement distance. Distant engines recede to a single point. */
      if (b->colour == VIOLET && p.z < 500*16)
        w = fx_max(w,p.z < 320*16 ? 7 : 5);
      p.z -= 16;
      tile(&p,b->colour,w,w);
    }
  }
  int length = rounds > 60 ? 960/rounds : 16;
  for (int i = 0; i < rounds; ++i){
    struct Light* b = round_pool+i;
    struct Point p, q;
    if (!project(c,&p,b->x,b->y,b->z)) continue;
    if (!project(c,&q,b->x-b->vx,b->y-b->vy,b->z-b->vz)){
      q.x = p.x; q.y = p.y;
    }
    int cool = (b->colour >> 8) > (b->colour & 15);
    streak(&p,&q,length,b->colour ? b->colour : 0xaff,b->colour == TRACER_THORN ? 0xc39 : cool ? 0x943 : 0x139);
  }
}

#ifdef HOST_BUILD
/* A zero high byte denotes a display colour, bypassing the mixer. */
static unsigned blend(unsigned old, unsigned ink){
  if (!(ink>>24)) return ink;
  unsigned value = (((old | old<<12)&0xf0f0f)*(ink>>24)+ink)>>4 & 0xf0f0f;
  return (value | value>>12)&4095;
}

/* Read texels at pixel centres and composite only in front of terrain. */
static void ember_tile(struct Paint* p, int first, int last){
  int x0 = p->x, x1 = x0+p->dx, y0 = p->y, y1 = y0+p->dy;
  int du = SIDE*65536/p->dx, dv = SIDE*65536/p->dy;
  if (y0 < first) y0 = first;
  if (y1 > last) y1 = last;
  if (x0 < 0) x0 = 0;
  if (x1 > VIEW_W) x1 = VIEW_W;
  int v = (y0-p->y)*dv+dv/2;
  for (int y = y0; y < y1; ++y){
    unsigned* src = p->tile+(v>>16)*SIDE;
    int u = (x0-p->x)*du+du/2;
    for (int x = x0; x < x1; ++x){
      unsigned ink = src[u>>16];
      int i = y*VIEW_W+x;
      if (ink && p->depth >= g_deep[i]) g_pic[i] = blend(g_pic[i],ink);
      u += du;
    }
    v += dv;
  }
}

/* Smoke has a softer neighbour on each side. Tracers cast a dark
 * edge on just one side so the core stays legible against white. */
static void ember_line(struct Paint* p, int first, int last){
  int x = p->x, y = p->y;
  int horiz = p->dx == 256 || p->dx == -256;
  int w = horiz ? VIEW_W : 1;
  for (int n = 0; n < p->n; ++n){
    int u = x>>8, v = y>>8, i = v*VIEW_W+u;
    if ((unsigned)u < VIEW_W && v >= first && v < last && g_deep[i] <= p->depth)
      g_pic[i] = blend(g_pic[i],p->ink);
    if (p->rim){
      int r = horiz ? u : u+1, s = horiz ? v+1 : v;
      if ((unsigned)r < VIEW_W && s >= first && s < last && g_deep[i+w] <= p->depth)
        g_pic[i+w] = blend(g_pic[i+w],p->rim);
      r = horiz ? u : u-1; s = horiz ? v-1 : v;
      if ((p->ink>>24) && (unsigned)r < VIEW_W && s >= first && s < last && g_deep[i-w] <= p->depth)
        g_pic[i-w] = blend(g_pic[i-w],p->rim);
    }
    x += p->dx; y += p->dy;
  }
}

#else
/* Same command layout and half-open clip as the reference above. */
void ember_tile(struct Paint* p, int first, int last);
void ember_line(struct Paint* p, int first, int last);
#endif

/* The host may request the entire view. Clip every command to its band
 * even then, so that no translucent stroke can be visited twice. */
void blast_draw(int first, int last){
  for (int b = first/BAND; b*BAND < last; ++b){
    int lo = first > b*BAND ? first : b*BAND;
    int hi = last < (b+1)*BAND ? last : (b+1)*BAND;
    for (int j = 0; j < pass->count[b]; ++j){
      struct Paint* p = pass->paint+pass->index[b][j];
      if (p->tile) ember_tile(p,lo,hi);
      else ember_line(p,lo,hi);
    }
  }
}

/* Resolve a moving aircraft attachment in the same pose as its lamps.
 * The file's left axis points opposite FigureDraw.right. */
static void nozzle(struct FigureDraw* d, int tag, int* pos){
  int a[3], b[3], dir[3];
  figure_spot(d->fig,d->pose,tag,a,dir);
  if (d->mix){
    figure_spot(d->fig,d->pose2,tag,b,dir);
    for (int i = 0; i < 3; ++i) a[i] += (b[i]-a[i])*d->mix>>8;
  }
  for (int i = 0; i < 3; ++i){
    int centre = i == 0 ? d->x : i == 1 ? d->y : d->z;
    pos[i] = centre+((a[0]*d->ahead[i]-a[1]*d->right[i]+a[2]*d->up[i])>>14)*d->scale;
  }
}

/* Both layers add light. The thin, hot centre remains visible when
 * viewed along the jet axis and the outside tapers into clear air. */
static void column_light(struct Frame* f, int* a, int* b, int radius, int end, int colour, int thin){
  if (f->strokes >= STROKES_MAX) return;
  struct Stroke* p = f->stroke+f->strokes++;
  p->x0 = a[0]; p->y0 = a[1]; p->z0 = a[2];
  p->x1 = b[0]; p->y1 = b[1]; p->z1 = b[2];
  p->size0 = radius; p->size1 = end;
  p->kind = STROKE_LIGHT; p->thin = thin; p->colour = colour;
}

/* Small, depth-tested light sources, without consuming physics slots. */
static void flare(struct Frame* f, int* at, int size, int colour, int kind){
  if (f->glows >= GLOWS_MAX) return;
  struct Glow* g = f->glow+f->glows++;
  g->x = at[0]; g->y = at[1]; g->z = at[2];
  g->size = size; g->colour = colour; g->kind = kind;
  g->over = g->thin = 0;
}

/* Append the two exhausts on the parent as the aircraft is submitted.
 * Hot nodes follow the axis of each jet, even in a roll. */
void fx_jet(struct Frame* f, struct FigureDraw* d, int boost){
  int a[3], b[3], p[3];
  int beat = f->time;
  int length = (boost ? CM(950) : CM(450))+fx_sin(beat*4301)*(boost ? 3 : 1);
  for (int j = 0; j < 2; ++j){
    nozzle(d,j ? BIRD_TAG_BREATH_R : BIRD_TAG_BREATH_L,a);
    for (int k = 0; k < 3; ++k) b[k] = a[k]-BYDIR(length,d->ahead[k]);
    column_light(f,a,b,boost ? 237 : 173,42,0xc42,5);
    column_light(f,a,b,boost ? 145 : 94,16,0xfd7,1);
    flare(f,a,boost ? 305 : 215,0x842,GLOW_ROUND);
    int n = boost ? 3 : 1;
    for (int i = 0; i < n; ++i){
      for (int k = 0; k < 3; ++k) p[k] = a[k]+(b[k]-a[k])*(1+2*i)/(2*n+1);
      flare(f,p,161-27*i,0xffe,GLOW_ROUND);
    }
  }
}
