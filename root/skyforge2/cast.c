/* Project the visible land back into the sun's plane. The ring stores
 * reciprocal forward depth, not radial distance. In a single column
 * the horizontal direction is fixed, so two dot products plus the
 * row slope recover both mask coordinates even on a steep slope. */
#include "cast.h"

struct Shadows* shadows;
#define SLOPE_ONE 4096
#define MAX_RUN 65536                /* 4096 metres in sixteenths */
#define SPREAD(c) (((c) | ((c) << 16)) & 0x07e0f81fu)

/* Clamp a slope to the range of march.c's table before dividing. */
static int slope_limit(int dv, int r, int solar, int flat){
  int s = fx_clamp(dv*SLOPE_ONE/r,-24576,24576)+solar;
  return fx_clamp(s*DIR_ONE/flat,-16384,16383);
}

/* Blur the silhouette in proportion to distance from the caster. The
 * centre tap keeps thin appendages visible when the other taps miss. */
static int sample(struct Beam* b, int u, int v, int away){
  if (b->picture){
    v = v*b->squeeze >> 8;
    int x = (BYDIR(u,b->cosine)+BYDIR(v,b->sine))*64/b->radius+64;
    int y = (BYDIR(u,b->sine)-BYDIR(v,b->cosine))*64/b->radius+64;
    if ((unsigned)(x|y) >= CAST_SIDE) return 0;
    int a = b->mask[y*CAST_SIDE+x];
    if (b->soft){
      int r = (x-64)*(x-64)+(y-64)*(y-64);
      a += (fx_max(0,255-(r >> 4))-a)*b->soft >> 8;
    }
    return a;
  }
  int x = (u+b->radius)*32/b->radius;
  int y = (v+b->radius)*32/b->radius;
  unsigned char* p = b->mask+y*MASK_SIDE+x;
  int r = away/(b->radius*4);
  if (r > 3) r = 3;
  if (!r || (unsigned)(x-r) >= (unsigned)(MASK_SIDE-2*r) ||
            (unsigned)(y-r) >= (unsigned)(MASK_SIDE-2*r)) return *p;
  return (*p*2+p[-r]+p[r]+p[-r*MASK_SIDE]+p[r*MASK_SIDE])/6;
}

/* The high view already has the land position. Transform once per
 * sample in metres, then recover sixteenths before mask lookup. */
unsigned cast_remote(int x, int y, int z, unsigned colour){
  struct Shadows* p = shadows;
  if (!p || !p->wide) return colour;
  x -= p->eye_x; y -= p->eye_y; z -= p->eye_z;
  int u = (y*p->east-x*p->north) >> 10;
  int along = (x*p->east+y*p->north) >> 10;
  int v = (z*p->flat >> 10)-BYDIR(along,p->up);
  for (int i = 0; i < p->wide; ++i){
    struct Beam* b = p->large+i;
    int s = u+b->u, t = v+b->v;
    if ((unsigned)(s+b->radius) >= (unsigned)(b->radius*2) ||
        (unsigned)(t+b->height) >= (unsigned)(b->height*2)) continue;
    int away = (t*p->up >> 14)-along-b->along;
    if (away < 0) continue;
    int level = sample(b,s,t,away)*b->dark >> 12;
    if (level) colour = p->wash[(level-1)*65536+(colour & 65535)];
  }
  return colour;
}

#ifndef HOST_BUILD
/* solar.s projects silhouettes and unrotated square masks. Clamp the
 * expanded limits before entering its inner loop. */
void figure_ray(unsigned* first, unsigned* end, int* slope, int forward, int climb,
              struct Beam* b, int across, int along, int lo, int hi, int v0, int v1);
#endif

/* A faint, broad stain is sampled once per eight rays and twelve rows.
 * The private queue is drained before returning a job. Hold addresses
 * only while this worker owns the actual land interval in each ray. */
#define STRIP 8
struct SampleRay {
  unsigned* out;
  int first; int end;
  int across; int along; int forward; int climb;
};
static struct SampleRay rays[STRIP];
static int pending;
static unsigned short* tones[64];     /* one entry per twelve ring rows */

#ifdef HOST_BUILD
/* The real renderer substitutes only colour, even on the last partial
 * tile at the horizon. Leave sky above the land interval untouched. */
static void wash_column(unsigned* out, int first, int end, unsigned short** levels){
  for (int y = first; y < end; ++y){
    unsigned short* level = levels[y / 12];
    if (level) out[y] = (out[y] & 0xffff0000u) | level[out[y] & 65535];
  }
}
#else
void wash_column(unsigned* out, int first, int end, unsigned short** levels);
#endif

/* Use the centre ray's depths for low spatial frequencies. The enclosing
 * eight-by-twelve cell changes only its tone. Each ray keeps its own
 * lit texture, water, occlusion and position of the skyline. */
void cast_end(void){
  if (!pending) return;
  struct SampleRay* m = rays+(pending >> 1);
  struct Shadows* p = shadows;
  int solar = m->along*p->up >> 16;
  int first = 0, stop = (m->end-m->first+11)/12;
  for (int i = 0; i < p->wide; ++i){
    struct Beam* b = p->large+i;
    int low = stop, high = first;
    for (int j = first; j < stop; ++j){
      tones[j] = NULL;
      int y = m->first+j*12+6;
      if (y < m->first) y = m->first;
      if (y >= m->end) y = m->end-1;
      int q = m->out[y] >> 16;
      if (!q) continue;
      int slope = p->slope[y];
      int scale = m->forward+(m->climb*slope >> 12);
      if (scale <= 0) continue;
      int r = (int)(((unsigned)(DEEP_AT_1M*16/q) << 14)/(unsigned)scale);
      if ((unsigned)r > MAX_RUN) continue;
      int x = b->u+(m->across*r >> 14);
      if ((unsigned)(x+b->radius) >= (unsigned)(b->radius*2)) continue;
      int v = b->v+(((slope*p->flat >> 14)-solar)*r >> 12);
      if ((unsigned)(v+b->height) >= (unsigned)(b->height*2)) continue;
      int away = (v*p->up >> 14)-b->along-(r*m->along >> 14);
      if (away < 0) continue;
      int coverage;
      if (b->cosine == DIR_ONE && !b->sine && b->squeeze == 256){
        int u = x*64/b->radius, t = -v*64/b->radius;
        if (t >= 64) continue;
        coverage = b->mask[(t+64)*CAST_SIDE+(u+64)];
        int fade = 255-((u*u+t*t) >> 4);
        if (fade < 0) fade = 0;
        coverage += (fade-coverage)*b->soft >> 8;
      } else coverage = sample(b,x,v,away);
      int level = coverage*b->dark >> 12;
      if (!level) continue;
      tones[j] = p->wash+(level-1)*65536;
      if (low > j) low = j;
      high = j+1;
    }
    if (low >= high) continue;
    int start = m->first+low*12;
    int finish = m->first+high*12;
    for (int j = 0; j < pending; ++j){
      struct SampleRay* a = rays+j;
      int y0 = a->first > start ? a->first : start;
      int y1 = a->end < finish ? a->end : finish;
      if (y0 < y1) wash_column(a->out+start,y0-start,y1-start,tones+low);
    }
  }
  pending = 0;
}

/* A duplicated direction has the same depth limits and ray geometry,
 * but a separate address. Duplicate only after the source copy. */
void cast_copy(unsigned* out){
  struct SampleRay copy = rays[pending-1];
  if (pending == STRIP) cast_end();
  rays[pending] = copy;
  rays[pending++].out = out;
}

/* For range r down the ray, transverse distance is u+r*across.
 * Intersect its two limits and the sunward end cap first. At either
 * range limit v gives a pair of bounding slopes. All the intervening
 * slopes lie in their union. No test ever changes the depth word. */
void cast_column(unsigned* out, int first, int end, int cx, int cy, int forward, int climb, unsigned short* rows){
  struct Shadows* p = shadows;
  int across = (cy*p->east-cx*p->north) >> 14;
  int along = (cx*p->east+cy*p->north) >> 14;
  int solar = along*p->up >> 16;
  if (p->wide){
    if (pending == STRIP) cast_end();
    struct SampleRay* a = rays+pending++;
    a->out = out; a->first = first; a->end = end;
    a->across = across; a->along = along;
    a->forward = forward; a->climb = climb;
  }
  for (int i = 0; i < p->count; ++i){
    struct Beam* b = p->beam+i;
    int rad = b->radius, h = b->height;
    int u = across < 0 ? -b->u : b->u;
    int lo = 1, hi = MAX_RUN;
    int cap = (h*p->up >> 14)-b->along;
    if (along > 0){
      if (cap < 0) continue;
      if (cap < along*4) hi = cap*DIR_ONE/along;
    } else if (cap < 0){
      if (cap < along*4 || !along) continue;
      lo = cap*DIR_ONE/along;
      if (lo < 1) lo = 1;
    }
    /* Bound filter support before pruning the empty mask border. */
    int spread = 0;
    if (!b->picture){
      int away = cap-(along*(along < 0 ? hi : lo) >> 14);
      int blur = away/(rad*4);
      if (blur > 3) blur = 3;
      spread = (blur*rad+31) >> 5;
    }
    int side = b->half+spread;
    if (u > side+1) continue;
    int step = across < 0 ? -across : across;
    if (u < -side-1){
      if (!step || u+step*4 < -side-1) continue;
      int enter = (-side-1-u)*DIR_ONE/step;
      if (enter > lo) lo = enter;
    }
    if (step && side-u < step*4){
      int leave = (side+1-u)*DIR_ONE/step;
      if (leave < hi) hi = leave;
    }
    if (hi < lo) continue;
    int vmax = b->top+spread, vmin = b->bottom-spread;
    int high = slope_limit(vmax-b->v,b->v > vmax ? hi : lo,solar,p->flat);
    int low = slope_limit(vmin-b->v,b->v < vmin ? hi : lo,solar,p->flat);
    int top = fx_max(first,rows[high >> 2]-1);
    int stop = fx_min(end,rows[low >> 2]+2);
    if (stop <= top) continue;
#ifndef HOST_BUILD
    if (!b->picture || (b->cosine == DIR_ONE && !b->sine && b->squeeze == 256)){
      figure_ray(out+top,out+stop,p->slope+top,forward,climb,b,across,along,lo,hi,
                 vmin < -h ? -h : vmin,vmax > h ? h : vmax);
      continue;
    }
#endif
    for (int j = top; j < stop; ++j){
      unsigned word = out[j];
      int q = word >> 16;
      if (!q) continue;
      int slope = p->slope[j];
      int scale = forward+(climb*slope >> 12);
      if (scale <= 0) continue;
      int r = (int)(((unsigned)(DEEP_AT_1M*16/q) << 14)/(unsigned)scale);
      if (r < lo || r > hi) continue;
      int x = b->u+(across*r >> 14);
      if ((unsigned)(x+rad) >= (unsigned)(rad*2)) continue;
      int v = b->v+(((slope*p->flat >> 14)-solar)*r >> 12);
      if (v < vmin || v >= vmax || (unsigned)(v+h) >= (unsigned)(h*2)) continue;
      int away = (v*p->up >> 14)-b->along-(r*along >> 14);
      if (away < 0) continue;
      int coverage;
      if (!b->picture && away < rad*4)
        coverage = b->mask[((v+rad)*32/rad)*MASK_SIDE+(x+rad)*32/rad];
      else coverage = sample(b,x,v,away);
      int ink = coverage*b->dark >> 12;
      if (!ink) continue;
      /* Cool light remains in the shade. Preserve a little more blue. */
      unsigned c = word & 65535;
      unsigned dark = (SPREAD(c)*(32-ink) >> 5) & 0x07e0f81fu;
      unsigned blue = ((c >> 11)*(32-(ink >> 1)) >> 5) << 11;
      out[j] = (word & 0xffff0000u) | ((dark | (dark >> 16)) & 2047) | blue;
    }
  }
}
