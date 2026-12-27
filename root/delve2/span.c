/* Rows of pixels in C: what span.s does in assembly, step for step the same, so that a
 * test can compare them; the development machine draws with these. */
#include "fx.h"
#include "draw.h"
#include "span.h"

int draw_reference;
unsigned short* g_shade;
unsigned g_grain[4];
unsigned char g_order[4][4];
/* For pictures of 64 and of 128 texels: what to add to a place for pixels
 * (x & 1) + (y & 1) * 2: u by -1, 0, 1, -2 and v by -2, 1, 0, -1 quarters of a texel; then
 * twice nothing. */
unsigned g_beside[10] = {0xFEFFFFE0, 0x00000010, 0x01000000, 0xFDFFFFF0, 0xFF7FFFC0, 0x00000020, 0x00800000, 0xFEFFFFE0, 0, 0};

/* 2^32 / n and 2^16 / n for the last, short piece of a run. */
int span_recip32[17] = {0, 0, 0x7FFFFFFF, 1431655765, 1073741824, 858993459, 715827882, 613566756,
  536870912, 477218588, 429496729, 390451572, 357913941, 330382099, 306783378, 286331153, 268435456};
int span_recip16[17] = {0, 65536, 32768, 21845, 16384, 13107, 10922, 9362, 8192, 7281, 6553, 5957, 5461, 5041, 4681, 4369, 4096};

/* Keep the C implementations callable by the guest comparison, while
 * the development viewer links only these public C names. */
#ifndef DELVE_HOST
#define span_run span_run_c
#define span_run_holes span_run_holes_c
#define span_nearer span_nearer_c
#define span_blend span_blend_c
#endif

/* Intersect the ray at x with the texture plane, in UV_FRAC units. */
void span_place(struct Paint* p, int x, int* u, int* v){
  int a = p->a + x * p->ax;
  if (a < 1) a = 1;
  int c = CLZ(a);
  unsigned m = ((unsigned)a << c) >> 16;
  int t = (int)((0x80000000u / m) * (unsigned)p->dist);
  int s = p->shift - c;
  if (s < 0) s = 0;
  *u = p->u + (MULH(t, p->b + x * p->bx) >> s);
  *v = p->v + (MULH(t, p->c + x * p->cx) >> s);
}

/* Bilinear light at a projected endpoint, clamped to the net. */
unsigned span_light(struct Paint* p, int u, int v){
  int s = p->net_shift;
  int i = (u - p->net_u) >> s;
  int j = (v - p->net_v) >> s;
  int f = ((u - p->net_u) >> (s - 3)) & 7;
  int g = ((v - p->net_v) >> (s - 3)) & 7;
  /* A pixel at the rim may lie a little outside. */
  if ((unsigned)i >= (unsigned)(p->net_w - 1)){ f = i < 0 ? 0 : 7; i = i < 0 ? 0 : p->net_w - 2; }
  if ((unsigned)j >= (unsigned)(p->net_h - 1)){ g = j < 0 ? 0 : 7; j = j < 0 ? 0 : p->net_h - 2; }
  unsigned* at = p->net + j * p->net_w + i;
  unsigned l00 = at[0];
  unsigned l10 = at[1];
  unsigned l01 = at[p->net_w];
  unsigned l11 = at[p->net_w + 1];
  unsigned rb0 = ((l00 >> 1) & 0x1FF001FF) * (8 - f) + ((l10 >> 1) & 0x1FF001FF) * f;
  unsigned rb1 = ((l01 >> 1) & 0x1FF001FF) * (8 - f) + ((l11 >> 1) & 0x1FF001FF) * f;
  unsigned g0 = ((l00 >> 11) & 511) * (8 - f) + ((l10 >> 11) & 511) * f;
  unsigned g1 = ((l01 >> 11) & 511) * (8 - f) + ((l11 >> 11) & 511) * f;
  unsigned rb = ((rb0 >> 3) & 0x1FF001FF) * (8 - g) + ((rb1 >> 3) & 0x1FF001FF) * g;
  unsigned gr = (g0 * (8 - g) + g1 * g) >> 3;
  return ((rb >> 1) & 0x7FE007FE) | ((gr << 9) & 0x1FF800);
}

/* What to add to light for each of 16 pixels to get from l0 to l1. Each field is rounded by
 * itself; the differences are taken with a bit put before them, so that none borrows from its
 * neighbour. */
static unsigned light_step16(unsigned l0, unsigned l1){
  unsigned rb = ((l1 & 0x7FE007FE) | 0x80000800) - (l0 & 0x7FE007FE) + 0x01000010;
  unsigned g = ((l1 & 0x1FF800) | 0x200000) - (l0 & 0x1FF800) + 0x4000;
  return (((rb >> 4) & 0x0FE000FE) - 0x08000080) + (((g >> 4) & 0x3F800) - 0x20000);
}

/* The same for n pixels. */
static unsigned light_step(unsigned l0, unsigned l1, int n){
  int r = (((int)((l1 >> 1) & 1023) - (int)((l0 >> 1) & 1023)) * span_recip16[n] + 32768) >> 16;
  int g = (((int)((l1 >> 11) & 1023) - (int)((l0 >> 11) & 1023)) * span_recip16[n] + 32768) >> 16;
  int b = (((int)((l1 >> 21) & 1023) - (int)((l0 >> 21) & 1023)) * span_recip16[n] + 32768) >> 16;
  return ((unsigned)r << 1) + ((unsigned)g << 11) + ((unsigned)b << 21);
}

/* Add without a carry crossing from one four-bit channel into another.
 * Each carry makes the four bits under it all ones. */
static unsigned add_colour(unsigned a, unsigned b){
  unsigned rb = (a & 0xF0F) + (b & 0xF0F);
  unsigned g = (a & 0x0F0) + (b & 0x0F0);
  unsigned over = (rb & 0x1010) | (g & 0x100);
  return (rb & 0xF0F) | (g & 0x0F0) | (over - (over >> 4));
}

/* The same light and palette lookup feeds opaque and blended runs.
 * Only a solid texel can hide what is drawn after it. */
static void run(struct Paint* p, int y, int x0, int x1, int flags){
  unsigned short* pic = g_pic + y * VIEW_W;
  unsigned short* deep = g_deep + y * VIEW_W;
  unsigned char* order = g_order[y & 3];
  int u0;
  int v0;
  int u1;
  int v1;
  int deep_at = p->deep + x0 * p->deepx;
  span_place(p, x0, &u0, &v0);
  unsigned light = span_light(p, u0, v0);
  int x = x0;
  while (x < x1){
    int end = (x | (SPAN - 1)) + 1;
    if (end > x1) end = x1;
    int n = end - x;
    /* The last pixel's own place, not the one behind it: that may lie beyond the horizon. */
    int last = end == x1 ? end - 1 : end;
    int steps = last - x;
    unsigned next = light;
    unsigned dl = 0;
    int du = 0;
    int dv = 0;
    u1 = u0;
    v1 = v0;
    if (steps){
      span_place(p, last, &u1, &v1);
      next = span_light(p, u1, v1);
      if (steps == SPAN){
        du = (u1 - u0) >> 4;
        dv = (v1 - v0) >> 4;
        dl = light_step16(light, next);
      } else {
        du = MULH(u1 - u0, span_recip32[steps]);
        dv = MULH(v1 - v0, span_recip32[steps]);
        if (steps == 1){ du = u1 - u0; dv = v1 - v0; }
        dl = light_step(light, next, steps);
      }
    }
    /* Which copy of the picture, by the nearness in the middle. */
    int near = (int)((unsigned)(deep_at + (n >> 1) * p->deepx) >> 16);
    int mip = near >= p->near0 ? 0 : near >= p->near1 ? 1 : near >= p->near2 ? 2 : 3;
    if (mip > p->log2 - 4) mip = p->log2 - 4;
    int size = p->log2 - mip;
    int vs = UV_FRAC + mip - size;
    unsigned mask = (unsigned)((1 << size) - 1) << size;
    unsigned uv = ((unsigned)u0 << (32 - UV_FRAC - p->log2)) + (((unsigned)(v0 + ((1 << vs) >> 1)) >> vs) & ((1 << (2 * size)) - 1));
    unsigned duv = ((unsigned)du << (32 - UV_FRAC - p->log2)) + (unsigned)((dv + ((1 << vs) >> 1)) >> vs);
    unsigned char* texels = p->level[mip];
    unsigned l = light;
    /* Near by each pixel looks a part of a texel beside its place, in a pattern of 2 x 2, so
     * that the edges between texels get soft. */
    unsigned* side = mip == 0 && near >= p->near0 * 3 / 2 ? &g_beside[(size - 6) * 4 + (y & 1) * 2] : &g_beside[8];
    for (; x < end; ++x){
      unsigned at = uv + side[x & 1];
      int texel = texels[(at & mask) + (at >> (32 - size))];
      if (texel || !(flags & FACE_CLEAR)){
        int k = order[x & 3];
        unsigned w = ((l + g_grain[k]) & LIGHT_BITS) | p->palette[texel];
        unsigned short* t = g_shade + k * 3;
        unsigned colour = (t[((w >> 1) & 1023) << 4] | t[(((w >> 11) & 1023) << 4) + 1] | t[(((w >> 21) & 1023) << 4) + 2]);
        if (flags & FACE_ADD) colour = add_colour(pic[x], colour);
        else if (flags & FACE_WATER){
          /* Average each nibble separately, dropping half steps. */
          colour = (pic[x] & colour) + (((pic[x] ^ colour) & 0xEEE) >> 1);
        } else deep[x] = (unsigned short)((unsigned)deep_at >> 16);
        pic[x] = (unsigned short)colour;
      }
      uv += duv;
      l += dl;
      deep_at += p->deepx;
    }
    u0 = u1;
    v0 = v1;
    light = next;
  }
}

/* A solid run always overwrites the destination. */
void span_run(struct Paint* p, int y, int x0, int x1){ run(p, y, x0, x1, 0); }
/* Texel zero leaves both the colour and the depth intact. */
void span_run_holes(struct Paint* p, int y, int x0, int x1){ run(p, y, x0, x1, FACE_CLEAR); }
/* Preserve the depth of the opaque surface behind the water or light. */
void span_blend(struct Paint* p, int y, int x0, int x1, int flags){ run(p, y, x0, x1, flags); }

/* Pieces win ties so a thin decal stays visible on a distant wall. */
int span_nearer(struct Paint* p, int y, int x0, int x1, short* out, int most){
  unsigned short* deep = g_deep + y * VIEW_W;
  int at = p->deep + x0 * p->deepx;
  int n = 0;
  int open = 0;
  for (int x = x0; x < x1; ++x){
    int nearer = ((unsigned)at >> 16) >= deep[x];
    if (nearer != open){
      if (nearer){
        if (n == most) return n;
        out[2 * n] = (short)x;
      } else {
        out[2 * n + 1] = (short)x;
        n += 1;
      }
      open = nearer;
    }
    at += p->deepx;
  }
  if (open){
    out[2 * n + 1] = (short)x1;
    n += 1;
  }
  return n;
}
