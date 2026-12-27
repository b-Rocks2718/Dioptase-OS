/* Each edge and row interpolates 1/z, u/z and v/z. At adaptive intervals
 * (shorter at grazing angles) divide back to texels, then step linearly.
 * The top and left edges own ties, including edges shared across chunks. */
#include "span.h"
#include "plat.h"

#define NEAR (UNITS_PER_M / 2)
#define HAZE_STEPS 16
int draw_reference;
static unsigned short* haze;
/* One page for 32 lights x 32 inks x four dither phases. Store
 * twice the channel value so their packed sum is a haze byte offset. */
static unsigned char* shade;
static int fog_at[4096];             /* indexed by nearness, near 8 m and closer stay clear */
static int close_haze;
static int grain[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};

#ifndef HOST_BUILD
/* One interval in the order consumed by span.s, with 8 fractional
 * bits on colour and 14 on depth. Dither pairs wrap every four columns. */
struct Run {
  unsigned u; int v; int q;
  unsigned du; int dv; int dq;
  int r; int g; int b;
  int dr; int dg; int db;
  int mask; int shift;
  unsigned char* texels;
  unsigned* palette;
  unsigned short* haze;
  int flags;
  int vshift;
};
#define PAIR_STRIDE 264              /* 128 pixels plus any initial phase */
static unsigned pairs[1056];
/* Per-process table addresses for the assembler. The camera selects
 * the output page before each band, so the two page addresses are indirect. */
struct LineTables {
  unsigned short** pic;
  unsigned short** deep;
  unsigned char* material;
  unsigned* dots;
  int* fog;
  unsigned short* haze;
  int limit;                       /* maximum interval across sloping close fog */
  int far_q;                       /* below this reciprocal depth both ends are far */
};
struct LineTables span_tables;
/* A null palette means attenuate by the shadow mask. */
void span_patch(struct Run* run, int n, unsigned short* pic, unsigned short* deep,
                unsigned char* material, unsigned char* mask, unsigned* palette);
/* Return the number of samples hidden by closer geometry. */
int span_opaque(struct Run* run, int count, unsigned short* pic, unsigned short* deep, unsigned char* material, unsigned* dots);
#endif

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
  shade = (unsigned char*)plat_alloc(4096);
  if (!shade) return -1;
  static int tone[32] = {0,35,57,77,94,111,126,141,155,169,183,195,208,220,233,244,
    256,267,279,290,301,311,322,332,343,353,363,373,383,393,403,412};
  for (int i = 0; i < 1024; ++i)
    for (int k = 0; k < 4; ++k){
      int c = fx_min(15, ((i & 31)*tone[i >> 5]*15/31 + 32 + k*64) >> 8);
      shade[k*1024+i] = c*2;
    }
#ifndef HOST_BUILD
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 132; ++x){
      int k = grain[y*4+(x & 3)];
      pairs[y*PAIR_STRIDE+2*x] = k*0x401004u;
      pairs[y*PAIR_STRIDE+2*x+1] = (unsigned)(shade+(3-(k >> 2))*1024);
    }
#endif
  haze = (unsigned short*)plat_alloc(HAZE_STEPS * 4096 * 2);
#ifndef HOST_BUILD
  span_tables.pic = &g_pic;
  span_tables.deep = &g_deep;
  span_tables.material = surface;
  span_tables.dots = pairs;
  span_tables.fog = fog_at;
  span_tables.haze = haze;
#endif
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
#ifndef HOST_BUILD
  span_tables.far_q = far_q;
#endif
  if (start != h->haze_near || stop != h->haze_far){
    start = h->haze_near;
    stop = h->haze_far;
    close_haze = stop < 60;
#ifndef HOST_BUILD
    span_tables.limit = close_haze ? 8 : 128;
#endif
    /* Keep fractional metres in a short ramp. Rounding the distance
     * first can skip entire shades in a twenty-metre whiteout. */
    for (int i = 1; i < 4096; ++i){
      int distance = close_haze ? DEEP_AT_1M*16/i : (DEEP_AT_1M/i)*16;
      fog_at[i] = fx_clamp((distance-start*16)/fx_max(1,stop-start),0,15)*4096;
    }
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
  return index < 4096 ? haze+fog_at[index] : haze;
}

/* q has eight more fraction bits than the stored depth. A corner behind
 * the near plane gets only that outcode, so clipping always sees it. */
void project_point(struct Vertex* p){
  if (p->z < NEAR){ p->outside = BEHIND; return; }
  int f = drawing->cam.focal * 16;
  p->sx = VIEW_W*8 + p->x*f/p->z;
  p->sy = VIEW_H*8 + p->y*f/p->z;
  p->q = p->z == NEAR ? 0xffffff : 0x80000000u / (unsigned)p->z;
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

#ifndef HOST_BUILD
/* The fast walker consumes sorted endpoints and returns written pixels. */
int span_edges(struct Point* a, struct Point* b, struct Point* c, int first, int last, struct Picture* tex, int flags, int side);
#endif

/* Prepare the endpoints once per triangle. */
static void endpoint(struct Point* a, struct Vertex* p, int u, int v, int flags){
  a->x = p->sx;
  a->y = p->sy;
  a->q = p->q;
  a->u = FXMUL(u*128,p->q);
  a->v = FXMUL(v*128,p->q);
  int q = p->q >> 3;
  if (flags & CAST_LENS){ a->r = a->g = a->b = 495*q; return; }
  a->r = (flags & (FACE_GLOW | FACE_OLD) ? 256 : p->r)*q;
  a->g = (flags & (FACE_GLOW | FACE_OLD) ? 256 : p->g)*q;
  a->b = (flags & (FACE_GLOW | FACE_OLD) ? 256 : p->b)*q;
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
      if (close_haze && n > 8 && !(flags & (CAST_BEAM | CAST_SHADOW))){
        int d0 = s.q >> 8;
        int d1 = e.q >> 8;
        if ((d0 < 4096 ? fog_at[d0] : 0) != (d1 < 4096 ? fog_at[d1] : 0)){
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
#ifndef HOST_BUILD
    if (!draw_reference && (flags & (CAST_BEAM | CAST_SHADOW))){
      struct Run patch;
      patch.u = s.u; patch.v = s.v; patch.q = q;
      patch.du = du; patch.dv = dv; patch.dq = dq;
      int i = at+x;
      span_patch(&patch,n,g_pic+i,g_deep+i,surface+i,tex->level[0],
                 flags & CAST_SHADOW ? NULL : tex->palette);
      x += n;
      s = e;
      continue;
    }
#endif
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
    unsigned short* table = depth < 4096 ? haze+fog_at[depth] : haze;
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
    if (flags & (CAST_BEAM | CAST_SHADOW)) delta = 0;
    while (delta > 1600 && size > 4){ ++mip; --size; delta >>= 1; }
    int mask = (1 << size)-1;
    unsigned char* data = tex->level[mip];
#ifndef HOST_BUILD
    if (!draw_reference && !(flags & (FACE_FILM | FACE_OLD | CAST_GLASS | CAST_BEAM | CAST_SHADOW))){
      struct Run run;
      int shift = 32-10-tex->log2;
      run.u = (unsigned)u << shift; run.v = v; run.q = q;
      run.du = (unsigned)du << shift; run.dv = dv; run.dq = dq;
      run.r = r; run.g = g; run.b = b0;
      run.dr = dr; run.dg = dg; run.db = db;
      run.mask = mask << size;
      run.shift = 32-size;
      run.texels = data;
      run.palette = tex->palette;
      run.haze = table;
      /* Keep the transparency bit above the stored surface byte. */
      run.flags = material | ((flags & FACE_CLEAR) << 8);
      run.vshift = 10+mip-size;
      int i = at+x;
      int lost = span_opaque(&run,n,g_pic+i,g_deep+i,surface+i,pairs+(y & 3)*PAIR_STRIDE+(x & 3)*2);
      g_count.lost += lost;
      drawn += n-lost;
      x += n;
      s = e;
      continue;
    }
#endif
    /* Preserve the high precision for glass. For the common
     * opaque case keep one half-step of light in each ten-bit channel,
     * centring any residual across the row rather than at its end. */
    if (!(flags & (FACE_FILM | CAST_GLASS | CAST_BEAM | CAST_SHADOW))){
      r += (dr%128)*(n-1) >> 1;
      g += (dg%128)*(n-1) >> 1;
      b0 += (db%128)*(n-1) >> 1;
      dr = dr/128*128;
      dg = dg/128*128;
      db = db/128*128;
    }
    for (; n--; ++x){
      int d = fx_min(65535,q >> 14);
      int i = at+x;
      if (flags & (CAST_BEAM | CAST_SHADOW)){
        /* The projected patch follows the road samples, while the mesh
         * joins corners with chords. Allow a small disagreement on bends. */
        if ((surface[i] & FACE_ROAD) && fx_abs(d-g_deep[i]) <= 3+(d >> 3)){
          int k = data[(fx_clamp(v >> 10,0,63) << 6) + fx_clamp(u >> 10,0,63)];
          if (flags & CAST_SHADOW){
            int col = g_pic[i];
            int scale = 16-k;
            g_pic[i] = (((col & 0xf0f)*scale >> 4) & 0xf0f) | (((col & 0xf0)*scale >> 4) & 0xf0);
          } else g_pic[i] = light_add(g_pic[i],tex->palette[k]);
        }
      } else if ((flags & FACE_OLD) && !remembered(x,y,d)) ++g_count.lost;
      else if (d < g_deep[i] || (d == g_deep[i] && !(flags & CAST_GLASS))) g_count.lost++;
      else {
        int k = data[((v >> (10+mip) & mask) << size) + (u >> (10+mip) & mask)];
        if (k || !(flags & FACE_CLEAR)){
          int grain_at = grain[(y & 3)*4 + (x & 3)];
          unsigned l = ((unsigned)(r >> 8) << 2) | ((unsigned)(g >> 8) << 12) | ((unsigned)(b0 >> 8) << 22);
          unsigned w = ((l + grain_at*0x401004u) & LIGHT_BITS) | tex->palette[k];
          unsigned char* tab = shade+(3-(grain_at >> 2))*1024;
          int col = (tab[w >> 1 & 1023] >> 1) | (tab[w >> 11 & 1023] << 3) | (tab[w >> 21 & 1023] << 7);
          if (flags & CAST_GLASS){
            unsigned old = g_pic[i];
            unsigned tint = table[col];
            g_pic[i] = ((old & 0xeee) >> 1) + ((tint & 0xeee) >> 1) + (old & tint & 0x111);
          } else {
            g_pic[i] = table[col];
            g_deep[i] = d;
            surface[i] = material;
          }
          ++drawn;
        }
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
#ifndef HOST_BUILD
  if (!draw_reference) written = span_edges(a,b,c,first,last,tex,flags,side);
  else
#endif
  {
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
      if (!(flags & (CAST_BEAM | CAST_GLASS | CAST_SHADOW))){
        unsigned short* d = g_deep+y*VIEW_W;
        int q0 = LERP(a->q,c->q,t);
        int q1 = LERP(start->q,stop->q,u);
        int limit = (q0 > q1 ? q0 : q1) >> 8;
        int i = x;
        while (i < end && d[i] >= limit) ++i;
        if (i == end){ g_count.lost += end-x; continue; }
      }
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
  endpoint(p,&v,f->u[i]+FXMUL(f->u[j]-f->u[i],t),f->v[i]+FXMUL(f->v[j]-f->v[i],t),f->flags);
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
    endpoint(p,first,f->u[0],f->v[0],f->flags);
    endpoint(p+1,second,f->u[mid],f->v[mid],f->flags);
    endpoint(p+2,third,f->u[mid+1],f->v[mid+1],f->flags);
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
      endpoint(p+n++,a,f->u[i],f->v[i],f->flags);
    } else if (b->z >= NEAR) cut(p+n++,a,b,f,i,j);
    j = i;
  }
  for (int i = 2; i < n; ++i) triangle(p,p+i-1,p+i,tex,f->flags);
}

/* Reject a face wholly beyond one screen edge before preparing UVs. */
void paint_face(struct Vertex* pts, struct Face* f, struct Picture* tex){
  int out = pts[f->corner[0]].outside & pts[f->corner[2]].outside;
  if (!(out & pts[f->corner[1]].outside)) part(pts,f,tex,1);
  if (f->corner[2] != f->corner[3] && !(out & pts[f->corner[3]].outside)) part(pts,f,tex,2);
}
