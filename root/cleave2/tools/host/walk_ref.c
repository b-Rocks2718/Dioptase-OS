/* walk.s in C, with the same results bit for bit; see raster.h. The
 * development machine runs this, and the guest test cleave_guest compares the
 * two (it compiles this file with SPAN(name) giving other names). */
#include "../../fx.h"
#include "../../render.h"
#include "../../raster.h"

#ifndef SPAN
#define SPAN(name) name
#endif

void SPAN(span_fill)(unsigned short* dst, int n, int color);
void SPAN(span_add)(unsigned short* dst, int n, int color);
void SPAN(span_add_row)(unsigned short* dst, int n, unsigned short* src);
void SPAN(span_dark)(unsigned short* dst, int n);
void SPAN(span_glaze)(unsigned short* dst, int n, int phase);
void SPAN(span_veil)(unsigned short* dst, int n, int k);
static void SPAN(things)(struct Row* row, int view, int x0, int x1);

#define MOST_HOLES 18               /* openings of a node that one row can cross: the stairs of the hall have 15 */
#define RUN 16                       /* pixels between two true positions on a texture */

/* Depths z[0..n) = s, s + ds, ... */
static void SPAN(deep)(int* z, int n, int s, int ds){
  for (; n > 0; n--){
    *z++ = s;
    s += ds;
  }
}

/* 1/z of a plane in column x. */
static int SPAN(nearness)(struct Plane* p, int* ray, int x){
  return MULH(ray[2*p->axis] + ray[2*p->axis+1] * x, p->inv);
}

/* The distance for 1/z = s, `fine` doublings of it: 11 and one for each doubling
 * of the texels of a metre. Dividing by zero gives all ones, as div does on
 * Dioptase. */
static int SPAN(distance)(int s, int fine){
  unsigned d = (unsigned)s >> 6;
  unsigned z = d ? 2147483647u / d : 4294967295u;
  return z << fine;
}

/* A row of a texture that is certain to be memory. A wall seen edge-on may end
 * metres away from where the edge of its pixels says, a fraction of a column
 * off. */
static int SPAN(held)(struct Row* row, int v){
  if (v < (int)row->tex_lo) v = (int)row->tex_lo;
  if (v > (int)row->tex_hi) v = (int)row->tex_hi;
  return v;
}

/* n pixels of the texture of a plane. at holds the ray components for depth, u
 * and v at the first of them, step their change per pixel; 1/z is s at the
 * first and last at the last one.
 *
 * With z = 1 / (1/z), u and v are ray component * z + position of the eye's
 * foot point. In between both move by equal steps, over the whole length if
 * that is never wrong by more than half a pixel, or else over 16 pixels at a
 * time. The error is greatest in the middle: a quarter of the length times
 * the part by which 1/z changes over it. */
static void SPAN(texture)(struct Row* row, unsigned short* dst, int n, struct Plane* p, int mip, int* at, int* step, int s, int last){
  int b = at[1];
  int c = at[2];
  int u0 = p->u0[mip];
  int v0 = p->v0[mip];
  int fine = p->textured - mip;
  int z = SPAN(distance)(s, fine);
  int u = MULH(b, z) + u0;
  int v = SPAN(held)(row, (MULH(c, z) >> 6) + v0);
  int change = last > s ? last - s : s - last;
  if (n > RUN && (change >> 8) * n > s >> 7){
    int a = at[0];
    do {
      a += step[0] * RUN;
      b += step[1] * RUN;
      c += step[2] * RUN;
      z = SPAN(distance)(MULH(a, p->inv), fine);
      int du = (MULH(b, z) + u0 - u) >> 4;
      int dv = (SPAN(held)(row, (MULH(c, z) >> 6) + v0) - v) >> 4;
      for (int i = 0; i < RUN; i++){
        *dst++ = *(unsigned short*)((v & ~1023) + ((u >> 15) & 1022));
        u += du;
        v += dv;
      }
      n -= RUN;
    } while (n > RUN);
  }
  /* The steps come from the position of the very last pixel, since the wall may
   * end just beyond it. */
  int du = 0;
  int dv = 0;
  if (n > 1){
    int k = n - 1;
    z = SPAN(distance)(last, fine);
    du = (MULH(b + step[1] * k, z) + u0 - u) / k;
    dv = (SPAN(held)(row, (MULH(c + step[2] * k, z) >> 6) + v0) - v) / k;
  }
  while (n-- > 0){
    *dst++ = *(unsigned short*)((v & ~1023) + ((u >> 15) & 1022));
    u += du;
    v += dv;
  }
}

/* The texture level for a wall at 1/z = s. */
static int SPAN(level_at)(struct Plane* p, int s){
  if (s >= p->far1) return 0;
  if (s >= p->far2) return 1;
  return s >= p->far3 ? 2 : 3;
}

/* Columns x0..x1 of one wall, which has 1/z = s in the first and last in the
 * last of them. It is cut where the texture level changes. */
static void SPAN(wall)(struct Row* row, struct Plane* p, int* reach, int* ray, int x0, int x1, int s, int last){
  int a = reach[0] > x0 ? reach[0] : x0;
  int b = reach[1] < x1 ? reach[1] : x1;
  if (a < b) SPAN(deep)(row->depth + a, b - a, SPAN(nearness)(p, ray, a), p->ds);
  if (!p->textured){
    SPAN(span_fill)(row->out + x0, x1 - x0, 0);
    return;
  }
  int end_level = SPAN(level_at)(p, last);
  while (1){
    int mip = SPAN(level_at)(p, s);
    int end = x1;
    int next = 0;
    if (mip != end_level){
      /* Not for a sliver at the end. */
      int most = x1 - x0 - 6;
      int up = p->ds > 0;
      int limit = mip == up ? p->far1 : (mip == up + 1 ? p->far2 : p->far3);
      int k = p->ds ? (limit - s) / p->ds : -1;
      if (most > 0 && (unsigned)k < (unsigned)most){
        end = x0 + k + 1;
        next = SPAN(nearness)(p, ray, end);
      }
    }
    int at[3];
    int step[3];
    int axis = p->axis;
    for (int i = 0; i < 3; i++){
      at[i] = ray[2*axis] + ray[2*axis+1] * x0;
      step[i] = ray[2*axis+1];
      axis = i ? p->v_axis : p->u_axis;
    }
    SPAN(texture)(row, row->out + x0, end - x0, p, mip, at, step, s, end < x1 ? SPAN(nearness)(p, ray, end - 1) : last);
    if (end == x1) return;
    x0 = end;
    s = next;
  }
}

/* The walls of node n in columns x0..x1. In every column the wall that is hit
 * first is the one with the largest 1/z. That is a straight line for each of
 * them, so along the row the winners get ever steeper, and one that wins at
 * both ends does so everywhere between. */
static void SPAN(walls)(struct Row* row, struct Node* n, int* ray, int x0, int x1){
  int* reach = row->reach + n->view * 2;
  struct Plane* here = 0;
  struct Plane* there = 0;
  int s = 0;
  int last = 0;
  for (int i = 0; i < 6; i++){
    if (!n->inv[i]) continue;
    struct Plane* p = &n->plane[i];
    int t = SPAN(nearness)(p, ray, x0);
    if (t > s){
      s = t;
      here = p;
    }
    t = SPAN(nearness)(p, ray, x1 - 1);
    if (t > last){
      last = t;
      there = p;
    }
  }
  if (!here || !there) return;
  while (here != there){
    /* Where the last one overtakes the first; but if yet another is in front of
     * both there, it must have overtaken before. */
    struct Plane* next = there;
    struct Plane* other = there;
    int at;
    int lead;
    while (other){
      int ahead = s - SPAN(nearness)(next, ray, x0);
      int gain = next->ds - here->ds;
      if (ahead < 0) ahead = 0;
      if (gain < 1) gain = 1;
      at = x0 + ahead / gain + 1;
      if (at > x1 - 1) at = x1 - 1;
      lead = SPAN(nearness)(next, ray, at);
      other = 0;
      for (int i = 0; i < 6; i++){
        if (!n->inv[i]) continue;
        struct Plane* p = &n->plane[i];
        if (p->ds <= here->ds || p->ds >= next->ds) continue;
        int t = SPAN(nearness)(p, ray, at);
        if (t > lead){
          lead = t;
          other = p;
        }
      }
      /* Column `at` lies behind the true crossing. A third wall can be in front
       * of both there and all the way back from it, and yet not in that column,
       * if the next one is steep. So the column before is looked at, too, unless
       * it is the first one. */
      int most = SPAN(nearness)(here, ray, at - 1);
      if (!other && at - 1 > x0) for (int i = 0; i < 6; i++){
        if (!n->inv[i]) continue;
        struct Plane* p = &n->plane[i];
        if (p->ds <= here->ds || p->ds >= next->ds) continue;
        int t = SPAN(nearness)(p, ray, at - 1);
        if (t > most){
          most = t;
          other = p;
        }
      }
      if (other) next = other;
    }
    if (at > x0) SPAN(wall)(row, here, reach, ray, x0, at, s, SPAN(nearness)(here, ray, at - 1));
    x0 = at;
    here = next;
    s = lead;
  }
  SPAN(wall)(row, here, reach, ray, x0, x1, s, last);
}

/* Limit the columns *l..*r of row y to those within all the edges e, of which
 * the left ones come first. */
static void SPAN(limit)(struct ScreenEdge* e, int nleft, int nright, int y, int* l, int* r){
  for (; nleft > 0; nleft--){
    int x = (e->x0 + e->slope * y) >> 12;
    if (x > *l) *l = x;
    e++;
  }
  for (; nright > 0; nright--){
    int x = (e->x0 + e->slope * y) >> 12;
    if (x < *r) *r = x;
    e++;
  }
}

/* What node n shows in columns x0..x1, and all that is behind its openings.
 * ray is for its view what Row.ray is for view 0. */
static void SPAN(node)(struct Row* row, struct Node* n, int* ray, int x0, int x1){
  struct Node* hole[MOST_HOLES];
  int hl[MOST_HOLES];
  int hr[MOST_HOLES];
  int holes = 0;
  int y = row->y;
  for (struct Node* c = n->child; c; c = c->sibling){
    if (y < c->y0 || y >= c->y1) continue;
    int l = x0;
    int r = x1;
    SPAN(limit)(c->edge, c->nleft, c->nright, y, &l, &r);
    if (l >= r || holes == MOST_HOLES) continue;
    /* From left to right. */
    int i = holes++;
    while (i > 0 && hl[i-1] > l){
      hl[i] = hl[i-1];
      hr[i] = hr[i-1];
      hole[i] = hole[i-1];
      i--;
    }
    hl[i] = l;
    hr[i] = r;
    hole[i] = c;
  }
  /* The walls between the openings. */
  int x = x0;
  for (int i = 0; i < holes; i++){
    if (hl[i] < x) hl[i] = x;
    /* One stray pixel between two openings is rounding, not wall. */
    if (hl[i] - x == 1 && x > x0) hl[i] = x;
    if (hl[i] > x) SPAN(walls)(row, n, ray, x, hl[i]);
    if (hr[i] > x) x = hr[i];
  }
  if (x < x1) SPAN(walls)(row, n, ray, x, x1);
  /* What is behind them. */
  for (int i = 0; i < holes; i++){
    struct Node* c = hole[i];
    int l = hl[i];
    int r = hr[i];
    if (l >= r) continue;
    if (c->kind == NODE_CLEFT){
      struct View* v = &row->view[c->view];
      int inner[6];
      for (int a = 0; a < 3; a++){
        inner[2*a] = v->d0[a] + v->dy[a] * y;
        inner[2*a+1] = v->dx[a];
      }
      SPAN(node)(row, c, inner, l, r);
      SPAN(things)(row, c->view, l, r);
      if (c->veil){
        /* A mirror is a wall that light is added to: drawing that wall gives
         * its depth as well. */
        unsigned short* out = row->out;
        SPAN(span_veil)(out + l, r - l, c->veil);
        row->out = row->glow;
        SPAN(walls)(row, n, ray, l, r);
        row->out = out;
        SPAN(span_add_row)(out + l, r - l, row->glow + l);
        continue;
      }
      /* To the outer view the cleft is as deep as the wall it is in. */
      int* reach = row->reach + n->view * 2;
      if (l < reach[0]) l = reach[0];
      if (r > reach[1]) r = reach[1];
      if (l < r){
        int* a = ray + 2 * c->door_axis;
        SPAN(deep)(row->depth + l, r - l, MULH(a[0] + a[1] * l, c->door_inv), MULH(a[1], c->door_inv));
      }
    } else {
      SPAN(node)(row, c, ray, l, r);
      /* The streaks run down to the left. */
      if (c->kind == NODE_GLASS) SPAN(span_glaze)(row->out + l, r - l, (l + y) & 63);
    }
  }
}

/* Columns x..end of a polygon, as far as they are in front of what is there. */
static void SPAN(thing)(struct Row* row, struct Poly* p, int x, int end){
  int y = row->y;
  int at[3];
  int base[3];
  int ds = p->plane.ds;
  int inv = p->plane.inv;
  for (int i = 0; i < 3; i++) base[i] = p->r0[i] + p->ry[i] * y;
  while (1){
    int s = MULH(base[0] + p->rx[0] * x, inv);
    while (x < end && s <= row->depth[x]){
      s += ds;
      x++;
    }
    if (x >= end) return;
    /* The depth is worked out again, which may give a unit less, but the pixel
     * that was just found to show is drawn in any case. */
    int first = x;
    s = MULH(base[0] + p->rx[0] * x, inv);
    int z = s;
    do {
      if (p->fill == FILL_FLAT || p->fill == FILL_TEX) row->depth[x] = z;
      z += ds;
      x++;
    } while (x < end && z > row->depth[x]);
    unsigned short* out = row->out + first;
    int n = x - first;
    if (p->fill == FILL_FLAT) SPAN(span_fill)(out, n, p->color);
    else if (p->fill == FILL_GLOW) SPAN(span_add)(out, n, p->color);
    else if (p->fill == FILL_DARK) SPAN(span_dark)(out, n);
    else {
      int last = MULH(base[0] + p->rx[0] * (x - 1), inv);
      if (s < 64) s = 64;
      if (last < 64) last = 64;
      for (int i = 0; i < 3; i++) at[i] = base[i] + p->rx[i] * first;
      SPAN(texture)(row, p->fill == FILL_TEX ? out : row->glow, n, &p->plane, p->mip, at, p->rx, s, last);
      if (p->fill == FILL_TEXGLOW) SPAN(span_add_row)(out, n, row->glow);
    }
  }
}

/* The polygons of a view in columns x0..x1. */
static void SPAN(things)(struct Row* row, int view, int x0, int x1){
  int tag = view * THING_VIEW;
  unsigned short* e = row->thing;
  while (*e < tag) e += SCR_H;
  for (; *e < tag + THING_VIEW; e += SCR_H){
    struct Poly* p = &row->poly[*e - tag];
    int l = x0;
    int r = x1;
    SPAN(limit)(p->edge, p->nleft, p->nright, row->y, &l, &r);
    if (l < r) SPAN(thing)(row, p, l, r);
  }
}

/* See raster.h. */
void SPAN(walk_row)(struct Row* row, struct Node* first, int x0, int x1){
  SPAN(node)(row, first, row->ray[0], x0, x1);
  SPAN(things)(row, first->view, x0, x1);
}
