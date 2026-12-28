/* Cutting at the near plane, the tables of light and haze, and the painter for what facet.c does not know: faces of the film
 * and of memory. In that one each edge and row interpolates 1/z, u/z and v/z. At adaptive intervals (shorter at grazing angles)
 * divide back to texels, then step linearly. The top and left edges own ties, including edges shared across chunks. */
#include "span.h"
#include "facet.h"
#include "plat.h"

#define NEAR (UNITS_PER_M / 2)
#define HAZE_STEPS 16
static unsigned short* haze;
/* span_shade is one page for 32 lights x 32 inks x four dither phases. Store
 * twice the channel value so their packed sum is a haze byte offset.
 * span_fog gives the step of haze by nearness, near 8 m and closer stay clear. */
extern unsigned char span_shade[4096];
extern unsigned char span_fog[4096];

/* The words and tables which drawing looks up all the time. On the machine
 * hot.s defines them, close together on few pages. Sizes there must agree. */
#ifdef HOST_BUILD
unsigned char span_shade[4096];
unsigned char span_fog[4096];
unsigned char span_mist[512];
unsigned short* g_pic;
unsigned short* g_deep;
int top_row; int end_row;
struct Scene* drawing;
int draw_reference;
int band_materials;
int g_effort;
int lamp_level;
int snow_limit;
int light_count;
struct DrawCount g_count;
struct LineTables span_tables;
unsigned span_pairs[1056];
#endif
int span_close;
static int grain[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};

/* The dither threshold is shared by the sky and the horizon. */
int display_colour(unsigned rgb, int x, int y){
  int k = grain[(y & 3)*4 + (x & 3)];
  int r = ((rgb >> 16 & 255)*15 + k*16) >> 8;
  int g = ((rgb >> 8 & 255)*15 + k*16) >> 8;
  int b = ((rgb & 255)*15 + k*16) >> 8;
  return r | (g << 4) | (b << 8);
}

/* Raise low lamp levels gently, keeping level 16 at the painted value. */
int span_init(void){
  static int tone[32] = {0,35,57,77,94,111,126,141,155,169,183,195,208,220,233,244,
    256,267,279,290,301,311,322,332,343,353,363,373,383,393,403,412};
  for (int i = 0; i < 1024; ++i)
    for (int k = 0; k < 4; ++k){
      int c = fx_min(15, ((i & 31)*tone[i >> 5]*15/31 + 32 + k*64) >> 8);
      span_shade[k*1024+i] = c*2;
    }
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 132; ++x){
      int k = grain[y*4+(x & 3)];
      span_pairs[y*PAIR_STRIDE+2*x] = k*0x401004u;
      span_pairs[y*PAIR_STRIDE+2*x+1] = (unsigned)(span_shade+(3-(k >> 2))*1024);
    }
  haze = (unsigned short*)plat_alloc(HAZE_STEPS * 4096 * 2);
  span_tables.material = surface;
  span_tables.dots = span_pairs;
  span_tables.fog = span_fog;
  span_tables.haze = haze;
  return haze ? 0 : -1;
}

/* Double the gradient allowance twice on distant isles of geometry.
 * The half-depth safety check and the eight-pixel fog limit still apply. */
static int far_q;

/* Only the distance ramp and the horizon colour need tables. Cache both
 * independently in each worker across pictures. */
void draw_hour(struct Hour* h){
  static int last = -1;
  static int start = -1;
  static int stop = -1;
  far_q = g_effort <= 4 ? DEEP_AT_1M*256/(12+8*g_effort) : 0;
  if (start != h->haze_near || stop != h->haze_far){
    start = h->haze_near;
    stop = h->haze_far;
    span_close = stop < 60;
    /* Keep fractional metres in a short ramp. Rounding the distance
     * first can skip entire shades in a twenty-metre whiteout. */
    for (int i = 1; i < 4096; ++i){
      int distance = span_close ? DEEP_AT_1M*16/i : (DEEP_AT_1M/i)*16;
      span_fog[i] = fx_clamp((distance-start*16)/fx_max(1,stop-start),0,15);
    }
    for (int i = 0; i < 512; ++i) span_mist[i] = span_fog[i < 256 ? i : (i-256)*16+8 & 4095];
  }
  int rgb = display_colour(h->haze, 1, 0);
  if (last == rgb) return;
  last = rgb;
  for (int k = 0; k < HAZE_STEPS; ++k){
    int channel[48];
    for (int j = 0; j < 3; ++j)
      for (int i = 0; i < 16; ++i)
        channel[j*16+i] = ((i*(15-k) + ((rgb >> (j*4)) & 15)*k + 7)/15) << (j*4);
    for (int i = 0; i < 4096; ++i)
      haze[k*4096+i] = channel[i & 15] | channel[16+(i >> 4 & 15)] | channel[32+(i >> 8)];
  }
}

/* Small vehicles occupy one haze step. Their origin is in front. */
unsigned short* panel_haze(int z){
  int index = (DEEP_AT_1M*UNITS_PER_M)/z;
  return index < 4096 ? haze+span_fog[index]*4096 : haze;
}

/* q has eight more fraction bits than the stored depth, which stays below
 * its largest value however a painter rounds. A corner behind the near
 * plane gets only that outcode, so clipping always sees it. */
void project_point(struct Vertex* p){
  if (p->z < NEAR){ p->outside = BEHIND; return; }
  int f = drawing->cam.focal * 16;
  p->sx = VIEW_W*8 + p->x*f/p->z;
  p->sy = VIEW_H*8 + p->y*f/p->z;
  p->q = p->z == NEAR ? 0xfffe00 : 0x80000000u / (unsigned)p->z;
  p->outside = (p->sx < 0) | ((p->sx >= VIEW_W*16) << 1)
    | ((p->sy < top_row*16) << 2) | ((p->sy >= end_row*16) << 3);
}

/* Projective attributes use q/512 as multiplier for 11.5 texels, q/8
 * for light. Both still fit at the closest possible point. */
struct Point {
  int x; int y;
  int q; int u; int v;
  int r; int g; int b;
};

/* Prepare the endpoints once per triangle. */
static void endpoint(struct Point* a, struct Vertex* p, int u, int v){
  a->x = p->sx;
  a->y = p->sy;
  a->q = p->q;
  a->u = FXMUL(u*128,p->q);
  a->v = FXMUL(v*128,p->q);
  int q = p->q >> 3;
  a->r = 256*q;
  a->g = 256*q;
  a->b = 256*q;
}

/* A fraction of a segment in 2.30. Use the high product even for a long
 * edge clipped just in front of the eye. */
#define LERP(a,b,t) ((a) + MULH((b)-(a),t)*4)
static void between(struct Point* p, struct Point* a, struct Point* b, int t){
  p->q = LERP(a->q,b->q,t);
  p->u = LERP(a->u,b->u,t);
  p->v = LERP(a->v,b->v,t);
  p->r = LERP(a->r,b->r,t);
  p->g = LERP(a->g,b->g,t);
  p->b = LERP(a->b,b->b,t);
}

/* Invert q once at each boundary. Both texture axes use 10 fraction bits. */
static void sample_at(struct Point* p, struct Point* a, struct Point* b, int t){
  struct Point w;
  between(&w,a,b,t);
  p->q = w.q;
  /* Normalize q into bit 23. UV/q is bounded by 64, so its numerator
   * can be shifted by the same amount. One reciprocal serves both UVs.
   * The product high word leaves 14 bits, converting 11.5 to 22.10. */
  int shift = CLZ(w.q)-8;
  int reciprocal = (0x80000000u / ((w.q << shift) >> 9)) << 6;
  p->u = MULH(w.u << shift,reciprocal);
  p->v = MULH(w.v << shift,reciprocal);
  int q = w.q >> 3;
  p->r = w.r/q;
  p->g = w.g/q;
  p->b = w.b/q;
}

/* Project a pixel ray onto the lamps' three axes. A point on that
 * ray is the ray slope plus the eye offset times reciprocal depth.
 * Keeping all lengths multiplied by focal/depth removes the divide
 * from the per-pixel test and works on a rolled or inverted road. */
struct Axis {
  int dx; int dy; int base; int eye;
};
static struct Axis ahead, across, above;
static int old_lamps;

/* Slopes have eight fractional bits. Limit the eye offset for a camera
 * that has left the car, so even a half-metre sample fits one word. */
static void axis(struct Axis* a, struct Camera* c, struct Lie* l, int* dir){
  a->dx = a->dy = a->base = 0;
  for (int i = 0; i < 3; ++i){
    a->dx += c->right[i]*dir[i];
    a->dy -= c->up[i]*dir[i];
    a->base += c->ahead[i]*dir[i];
  }
  a->dx >>= 20;
  a->dy >>= 20;
  a->base = (a->base >> 20)*c->focal-a->dx*(VIEW_W/2)-a->dy*(VIEW_H/2);
  int delta = BYDIR(c->x-l->x,dir[0])+BYDIR(c->y-l->y,dir[1])+BYDIR(c->z-l->z,dir[2]);
  a->eye = fx_clamp(TO_UNITS(delta),-M(40)/256,M(40)/256)*c->focal >> 7;
}

/* The game lists the driver first when the old lamps are lit. Without
 * a beam, no face can claim the corresponding depth. */
void old_begin(struct Scene* s){
  struct Beam* b = s->beam;
  old_lamps = 0;
  if (!s->nbeam || !b->lamps || !g_region.head || (unsigned)b->edge >= (unsigned)g_region.head->nedge) return;
  struct Spot at;
  at.edge = b->edge; at.along = b->along; at.across = b->across; at.over = 0;
  at.yaw = b->way < 0 ? ANGLE_HALF-b->yaw : b->yaw;
  struct Lie l;
  int front[3], side[3];
  road_lie(&l,&at);
  lie_axes(&l,at.yaw,front,side);
  axis(&ahead,&s->cam,&l,front);
  axis(&across,&s->cam,&l,side);
  axis(&above,&s->cam,&l,l.up);
  old_lamps = s->old;
}

#define ALONG(a) (a.base+a.dx*x+a.dy*y+((a.eye*d) >> 8))

/* Dither over the last metres, the flanks of the beam and the ground
 * trailing the rear axle. A missing texel must leave depth open too. */
static int remembered(int x, int y, int d){
  int grain_at = grain[(y & 3)*4+(x & 3)];
  if (grain_at >= old_lamps) return 0;
  int metre = drawing->cam.focal*d >> 7;
  int z = ALONG(ahead);
  if (z < -6*metre+(grain_at*metre >> 2) || z > (90-grain_at)*metre) return 0;
  int radius = 4*metre+(z >> 2);
  radius -= radius*grain_at >> 6;
  return fx_abs(ALONG(across)) <= radius && fx_abs(ALONG(above)) <= radius;
}

/* Choose the mip by the texture footprint along the row. The light and
 * texel fields meet by OR, preserving emissive bits in the palette. */
int span_row(struct Point* a, struct Point* b, int x, int end, int y, struct Picture* tex, int flags){
  int inv = 0x40000000/(b->x-a->x);
  int t = (x*1024+512-a->x)*inv;
  int dt = 1024*inv;
  int at = y*VIEW_W;
  int drawn = 0;
  struct Point s;
  struct Point e;
  sample_at(&s,a,b,t);
  /* Linear UV interpolation has quadratic error in the interval length.
   * At shallow depth gradients the road can use one long interval with
   * subpixel error. Use the lesser reciprocal depth for a
   * conservative estimate of the gradient along the row. */
  int span = 16;
  if (end-x > 16){
    int step = fx_abs(MULH(b->q-a->q,dt))*4;
    int low = a->q < b->q ? a->q : b->q;
    if (a->q < far_q && b->q < far_q) step >>= 2;
    if (step <= (low >> 12)) span = 128;
    else if (step <= (low >> 10)) span = 64;
    else if (step <= (low >> 8)) span = 32;
  }
  while (x < end){
    int n = span < end-x ? span : end-x;
    int steps = n == end-x ? n-1 : n;
    if (steps){
      sample_at(&e,a,b,t+steps*dt);
      /* A long chord is still exact in front of the fog, behind it
       * or within a single shade. Split only across a visible change. */
      if (span_close && n > 8){
        int d0 = s.q >> 8;
        int d1 = e.q >> 8;
        if ((d0 < 4096 ? span_fog[d0] : 0) != (d1 < 4096 ? span_fog[d1] : 0)){
          n = steps = 8;
          sample_at(&e,a,b,t+steps*dt);
        }
      }
      while (steps > 2 && fx_abs(s.q-e.q) > fx_min(s.q,e.q)/2){
        steps /= 2;
        n = steps;
        sample_at(&e,a,b,t+steps*dt);
      }
    } else { e = s; steps = 1; }
    int du = (e.u-s.u)/steps;
    int dv = (e.v-s.v)/steps;
    int dq = ((e.q-s.q)*64)/steps;
    int q = s.q*64;
    t += n*dt;
    int dr = (e.r-s.r)*256/steps;
    int dg = (e.g-s.g)*256/steps;
    int db = (e.b-s.b)*256/steps;
    int r = s.r*256;
    int g = s.g*256;
    int b0 = s.b*256;
    int u = s.u;
    int v = s.v;
    int depth = (s.q+e.q) >> 9;
    if (tex->flags & PICTURE_POST) depth = depth*5 >> 3;
    /* Water fades into the dark reflected sky below the horizon. */
    if (tex->flags & PICTURE_SEA) depth *= 4;
    int material = tex->flags & PICTURE_SEA ? SEA_PIXEL : flags & (FACE_WET | FACE_ROAD);
    if (tex->flags & PICTURE_MIRROR) material |= MIRROR_PIXEL;
    unsigned short* table = depth < 4096 ? haze+span_fog[depth]*4096 : haze;
    /* Projectors supply fully lit display colours. Take the shared
     * frame directly, with distance haze and normal depth ownership. */
    if (flags & FACE_FILM){
      for (; n--; ++x){
        int i = at+x;
        int d = q >> 14;
        if (d > g_deep[i]){
          int yfilm = fx_clamp(v >> 10,0,FILM_H-1);
          int xfilm = fx_clamp(u >> 10,0,FILM_W-1);
          g_pic[i] = table[g_film[yfilm*FILM_W+xfilm] & 0xfff];
          g_deep[i] = d;
          surface[i] = material;
          ++drawn;
        } else ++g_count.lost;
        u += du; v += dv; q += dq;
      }
      s = e;
      continue;
    }
    int size = tex->log2;
    int mip = 0;
    int delta = fx_max(fx_abs(du),fx_abs(dv));
    while (delta > 1600 && size > 4){ ++mip; --size; delta >>= 1; }
    int mask = (1 << size)-1;
    unsigned char* data = tex->level[mip];
    /* Keep one half-step of light in each ten-bit channel, centring any
     * residual across the row rather than at its end. */
    r += (dr%128)*(n-1) >> 1;
    g += (dg%128)*(n-1) >> 1;
    b0 += (db%128)*(n-1) >> 1;
    dr = dr/128*128;
    dg = dg/128*128;
    db = db/128*128;
    for (; n--; ++x){
      int d = fx_min(65535,q >> 14);
      int i = at+x;
      int k = 0;
      if (d > g_deep[i] && remembered(x,y,d))
        k = data[((v >> (10+mip) & mask) << size) + (u >> (10+mip) & mask)] + 1;
      if (k > (flags & FACE_CLEAR)){
        int grain_at = grain[(y & 3)*4 + (x & 3)];
        unsigned l = ((unsigned)(r >> 8) << 2) | ((unsigned)(g >> 8) << 12) | ((unsigned)(b0 >> 8) << 22);
        unsigned w = ((l + grain_at*0x401004u) & LIGHT_BITS) | tex->palette[k-1];
        unsigned char* tab = span_shade+(3-(grain_at >> 2))*1024;
        g_pic[i] = table[(tab[w >> 1 & 1023] >> 1) | (tab[w >> 11 & 1023] << 3) | (tab[w >> 21 & 1023] << 7)];
        g_deep[i] = d;
        surface[i] = material;
        ++drawn;
      }
      u += du; v += dv; q += dq;
      r += dr; g += dg; b0 += db;
    }
    s = e;
  }
  return drawn;
}

/* Limit the rows when the top or bottom vertex is outside the
 * picture. Both edges use the walker's truncated 2.30 reciprocal of
 * dy. Bound the fraction at the vertical screen edge from below for
 * entry and from above for exit, leaving a subpixel for x rounding.
 * Flat edges and edges wholly outside can only meet at the other end. */
static int crossing(struct Point* a, struct Point* b, int side, int exit){
  int ax = side ? VIEW_W*16-a->x : a->x;
  int bx = side ? VIEW_W*16-b->x : b->x;
  if (b->y == a->y) return a->y;
  if (exit){
    if (ax < 0) return a->y;
    int inv = 0x40000000/(b->y-a->y);
    return a->y+(ax+1)*(0x40000000/(ax-bx)+1)/inv+1;
  }
  if (bx < 0) return b->y;
  int inv = 0x40000000/(b->y-a->y);
  return a->y+(-ax-1)*(0x40000000/(bx-ax))/inv;
}

/* Sort by y, retaining winding. The long edge is on the left of a
 * clockwise triangle if sorting did not exchange an odd number of pairs. */
static void triangle(struct Point* a, struct Point* b, struct Point* c, struct Picture* tex, int flags){
  struct Point* tmp;
  int flip = 0;
  if (a->y > b->y){ tmp = a; a = b; b = tmp; flip ^= 1; }
  if (b->y > c->y){ tmp = b; b = c; c = tmp; flip ^= 1; }
  if (a->y > b->y){ tmp = a; a = b; b = tmp; flip ^= 1; }
  int first = (a->y+7) >> 4;
  int last = (c->y+7) >> 4;
  if (first < top_row) first = top_row;
  if (last > end_row) last = end_row;
  if (first >= last) return;
  /* Most projected differences fit in 15 bits. Use the exact signed
   * area there, falling back to a ratio for edges close to the eye. */
  int ax = b->x-a->x;
  int bx = c->x-a->x;
  int height = c->y-a->y;
  int side;
  if ((unsigned)(ax+32767) < 65535 && (unsigned)(bx+32767) < 65535 && height < 32768)
    side = bx*(b->y-a->y) > ax*height;
  else side = FXMUL(bx,fx_div(b->y-a->y,height)) > ax;
  if (side != flip && !(flags & FACE_BOTH)) return;
  /* Reject whole stretches of tall terrain before walking even the
   * empty rows. The nearer bound of two edges always favours drawing. */
  if (!draw_reference && last-first > 6){
    if ((unsigned)a->x > VIEW_W*16){
      int edge = a->x > 0;
      int y = fx_min(crossing(a,b,edge,0),crossing(a,c,edge,0));
      first = fx_max(first,(y+7) >> 4);
    }
    if ((unsigned)c->x > VIEW_W*16){
      int edge = c->x > 0;
      int y = fx_max(crossing(a,c,edge,1),crossing(b,c,edge,1));
      last = fx_min(last,(y+7) >> 4);
    }
    if (first >= last) return;
  }
  int written = 0;
  int inv = 0x40000000/height;
  for (int y = first; y < last; ++y){
    /* Intersect both edges at the pixel centre. Keep six extra bits on
     * x so a nearly vertical edge follows its neighbours exactly. */
    int sy = y*16+8;
    struct Point* start = sy < b->y ? a : b;
    struct Point* stop = sy < b->y ? b : c;
    int t = (sy-a->y)*inv;
    int u = (sy-start->y)*(0x40000000/(stop->y-start->y));
    int long_x = (a->x << 6) + MULH(bx << 8,t);
    int short_x = (start->x << 6) + MULH((stop->x-start->x) << 8,u);
    int x = ((side ? short_x : long_x)+511) >> 10;
    int end = ((side ? long_x : short_x)+511) >> 10;
    if (x < 0) x = 0;
    if (end > VIEW_W) end = VIEW_W;
    if (end <= x) continue;
    /* A covered row needs no perspective attributes. A bound on depth
     * from the two row intersections also handles near-clipped faces. */
    unsigned short* d = g_deep+y*VIEW_W;
    int q0 = LERP(a->q,c->q,t);
    int q1 = LERP(start->q,stop->q,u);
    int limit = (q0 > q1 ? q0 : q1) >> 8;
    int i = x;
    while (i < end && d[i] >= limit) ++i;
    if (i == end){ g_count.lost += end-x; continue; }
    struct Point p;
    struct Point q;
    p.x = long_x;
    q.x = short_x;
    between(&p,a,c,t);
    between(&q,start,stop,u);
    struct Point* left = side ? &q : &p;
    struct Point* right = side ? &p : &q;
    written += span_row(left,right,x,end,y,tex,flags);
  }
  g_count.pixels += written;
  if (written){
    band_materials |= flags;
    ++g_count.shown;
  }
}

/* Intersect in one canonical direction so neighbouring faces agree. */
static void cut(struct Point* p, struct Vertex* a, struct Vertex* b, struct Face* f, int i, int j){
  struct Vertex v;
  int t = fx_div(NEAR-a->z,b->z-a->z);
  v.x = a->x + FXMUL(b->x-a->x,t);
  v.y = a->y + FXMUL(b->y-a->y,t);
  v.z = NEAR;
  v.r = a->r + FXMUL(b->r-a->r,t);
  v.g = a->g + FXMUL(b->g-a->g,t);
  v.b = a->b + FXMUL(b->b-a->b,t);
  project_point(&v);
  endpoint(p,&v,f->u[i]+FXMUL(f->u[j]-f->u[i],t),f->v[i]+FXMUL(f->v[j]-f->v[i],t));
}

/* A clipped triangle can become a quadrangle. Split non-planar road
 * quads on their original diagonal before clipping. */
static void part(struct Vertex* pts, struct Face* f, struct Picture* tex, int mid){
  struct Point p[4];
  struct Vertex* first = pts+f->corner[0];
  struct Vertex* second = pts+f->corner[mid];
  struct Vertex* third = pts+f->corner[mid+1];
  if (!((first->outside | second->outside | third->outside) & BEHIND)){
    /* Far rails, signs and roofs frequently fit between pixel centres.
     * Reject these before computing any perspective attributes. */
    int y = (first->sy+7) >> 4;
    if (y == ((second->sy+7) >> 4) && y == ((third->sy+7) >> 4)) return;
    int x = (first->sx+7) >> 4;
    if (x == ((second->sx+7) >> 4) && x == ((third->sx+7) >> 4)) return;
    if (!(f->flags & FACE_BOTH)){
      /* Most back faces never need UVs or lighting. Near the eye the
       * projected differences can overflow a signed product, so defer
       * those to the wider triangle test. */
      int ax = second->sx-first->sx;
      int ay = second->sy-first->sy;
      int bx = third->sx-first->sx;
      int by = third->sy-first->sy;
      if (BACK_FACE(ax,ay,bx,by)) return;
    }
    endpoint(p,first,f->u[0],f->v[0]);
    endpoint(p+1,second,f->u[mid],f->v[mid]);
    endpoint(p+2,third,f->u[mid+1],f->v[mid+1]);
    triangle(p,p+1,p+2,tex,f->flags);
    return;
  }
  int n = 0;
  int j = mid+1;
  for (int i = 0; i <= mid+1; i += i == 0 ? mid : 1){
    struct Vertex* a = pts+f->corner[i];
    struct Vertex* b = pts+f->corner[j];
    if (a->z >= NEAR){
      if (b->z < NEAR) cut(p+n++,b,a,f,j,i);
      endpoint(p+n++,a,f->u[i],f->v[i]);
    } else if (b->z >= NEAR) cut(p+n++,a,b,f,i,j);
    j = i;
  }
  for (int i = 2; i < n; ++i) triangle(p,p+i-1,p+i,tex,f->flags);
}

/* Where the edge from a behind the near plane to b in front of it crosses it.
 * Always from the one to the other, so that neighbouring faces agree. */
static void cross(struct Vertex* v, int* uv, struct Vertex* a, struct Vertex* b, struct Face* f, int i, int j){
  int t = fx_div(NEAR-a->z,b->z-a->z);
  v->x = a->x + FXMUL(b->x-a->x,t);
  v->y = a->y + FXMUL(b->y-a->y,t);
  v->z = NEAR;
  v->r = a->r + FXMUL(b->r-a->r,t);
  v->g = a->g + FXMUL(b->g-a->g,t);
  v->b = a->b + FXMUL(b->b-a->b,t);
  project_point(v);
  uv[0] = f->u[i]+FXMUL(f->u[j]-f->u[i],t);
  uv[1] = f->v[i]+FXMUL(f->v[j]-f->v[i],t);
}

/* Cut half `mid` of a face off at the near plane. What is left, up to four
 * corners, becomes a face of its own. Returns 0 if nothing is. */
int span_cut(struct Piece* o, struct Vertex* pts, struct Face* f, int mid){
  int uv[8];
  int n = 0;
  int j = mid+1;
  for (int i = 0; i <= mid+1; i += i == 0 ? mid : 1){
    struct Vertex* a = pts+f->corner[i];
    struct Vertex* b = pts+f->corner[j];
    if ((a->z < NEAR) != (b->z < NEAR)){
      if (b->z < NEAR) cross(o->v+n,uv+2*n,b,a,f,j,i);
      else cross(o->v+n,uv+2*n,a,b,f,i,j);
      ++n;
    }
    if (a->z >= NEAR){ o->v[n] = *a; uv[2*n] = f->u[i]; uv[2*n+1] = f->v[i]; ++n; }
    j = i;
  }
  if (n < 3) return 0;
  o->f.flags = f->flags;
  o->f.tex = f->tex;
  for (int i = 0; i < 4; ++i){
    j = fx_min(i,n-1);
    o->f.corner[i] = j;
    o->f.u[i] = uv[2*j];
    o->f.v[i] = uv[2*j+1];
  }
  return 1;
}

/* Ordinary faces go to facet.c (facet.s), and what of them reaches behind the near plane is cut off first. Faces of the film
 * and of memory are painted here, unless they lie wholly beyond one screen edge. */
void paint_face(struct Vertex* pts, struct Face* f, struct Picture* tex){
  if (!(f->flags & FACE_SPECIAL)){
    int halves = facet_face(pts,f,tex);
    for (int i = 1; halves; ++i, halves >>= 1){
      struct Piece piece;
      if ((halves & 1) && span_cut(&piece,pts,f,i)) facet_face(piece.v,&piece.f,tex);
    }
    return;
  }
  int out = pts[f->corner[0]].outside & pts[f->corner[2]].outside;
  if (!(out & pts[f->corner[1]].outside)) part(pts,f,tex,1);
  if (f->corner[2] != f->corner[3] && !(out & pts[f->corner[3]].outside)) part(pts,f,tex,2);
}

/* The same for one triangle of a figure, whose corners do not count in bytes. */
void paint_three(struct Vertex* a, struct Vertex* b, struct Vertex* c, struct Face* f, struct Picture* tex){
  if (!facet_three(a,b,c,f,tex)) return;
  struct Vertex v[3];
  v[0] = *a; v[1] = *b; v[2] = *c;
  struct Face own;
  own = *f;
  own.corner[0] = 0; own.corner[1] = 1; own.corner[2] = own.corner[3] = 2;
  paint_face(v,&own,tex);
}
