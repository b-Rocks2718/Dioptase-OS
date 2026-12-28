/* The painter of textured faces, for the road and everything on it.
 *
 * Within one triangle light, nearness and texels change evenly over the
 * screen. So the steps to the right and down are found once, with four
 * divisions, and no row needs anything but its two ends. Where the depth
 * varies too much in one face for its texture (STEEP) u, v and the depth
 * itself run evenly instead, and the texels are divided by it at both
 * ends of a run, which is the longer the less the depth changes in it.
 *
 * An edge is taken at the centre of every row, always from the upper to the
 * lower corner, so that neighbouring faces meet exactly.
 *
 * This is for the development machine. facet.s does the same bit for bit;
 * tools/draw/facets.py writes it. */
#include "span.h"
#include "facet.h"

/* Everything about one triangle: factors from the differences between its
 * corners to steps over the screen, and where the centre of its first
 * pixel lies as seen from one corner. */
struct Trine {
  int across0; int across1; int down0; int down1;   /* b and c to the steps right and down */
  int shift;                                        /* by how much products with them are too large */
  int over;                                         /* of a steep one: 2^31 by its area */
  int fx; int rest; int rows; int c0;
};
/* The steps of one quantity, and its value in column 0 of the first row,
 * which may lie far outside: all of it is modulo 2^32. */
struct Plane { int x; int y; int at; };

#ifdef HOST_BUILD
/* Stand on corner v. Row `row0` is the first of the triangle, not of the
 * band, because steps are rounded. */
static void corner(struct Trine* t, struct Vertex* v, int row0){
  int fy = row0*16+8-v->sy;
  t->fx = 8-(v->sx & 15); t->rows = fy >> 4; t->rest = fy & 15; t->c0 = v->sx >> 4;
}

/* `b` and `c` are the differences of two corners to the first one, at most
 * 16 bits large. */
static void plane(struct Plane* o, struct Trine* t, int at, int b, int c, int shift){
  int half = 1 << shift >> 1;
  o->x = (b*t->across0-c*t->across1+half) >> shift;
  o->y = (c*t->down1-b*t->down0+half) >> shift;
  o->at = at+o->y*t->rows+(o->x >> 4)*t->fx+(o->y >> 4)*t->rest-o->x*t->c0;
}

/* The difference of two products of up to 30 bits, divided by the area, and
 * in *part a sixteenth of that. A thin triangle leaves little of the
 * difference: raise it first. There one step can be larger than a word,
 * so that only the sixteenth is still true for parts of a step. */
static int slope(struct Trine* t, int d, int* part){
  if (t->shift <= 0){
    d = MULH(d,t->over) >> -t->shift;
    *part = d >> 4;
    return d;
  }
  int up = fx_min(t->shift,CLZ(fx_abs(d) | 1)-1);
  d = MULH(d << up,t->over);
  up = t->shift-up;
  *part = up < 4 ? d >> (4-up) : d << (up-4);
  return d << up;
}
/* The same for numbers of up to 31 bits, in which a corner may count for
 * a thousand times as much as another. No factor is rounded before the
 * large parts have cancelled. */
static void plane_steep(struct Plane* o, struct Trine* t, int at, int b, int c){
  int xpart, ypart;
  o->x = slope(t,MULH(b,t->across0)-MULH(c,t->across1),&xpart);
  o->y = slope(t,MULH(c,t->down1)-MULH(b,t->down0),&ypart);
  o->at = at+o->y*t->rows+xpart*t->fx+ypart*t->rest-o->x*t->c0;
}

/* Everything that goes along a row. */
struct Run { int q; int dq; unsigned uv; unsigned duv; unsigned light; unsigned step; };

/* What stays the same for all rows of a face. */
struct Paint {
  struct Picture* tex;
  int size;                          /* log2 of the side of the mip in use */
  int material;                      /* for the surface buffer */
  int clear;                         /* texel 0 is a hole */
  int glass;                         /* half of what is behind shows, and owns depth and surface */
  int fog;                           /* what kind of haze: 1 post, 2 sea */
  int cast;                          /* CAST_BEAM or CAST_SHADOW: light on the road, or its absence */
};

/* The step of haze for a depth, from the coarse copy of span_fog. */
static int misty(int depth){
  return depth >= 4096 ? 0 : span_mist[depth < 256 ? depth : 256+(depth >> 4)];
}

/* The haze of the middle of a run, as a table from colours to colours. */
static unsigned short* air(struct Paint* p, int q){
  int depth = q >> 14;
  if (p->fog & 1) depth = depth*5 >> 3;
  if (p->fog & 2) depth *= 4;
  return span_tables.haze+misty(depth)*4096;
}

/* The smaller copies of a picture for steps of more than a texel and a half. */
static int smaller(struct Picture* tex, unsigned duv, int cast){
  if (cast) return tex->log2;
  int du = (int)duv >> 16, dv = (int)(duv << 16) >> 16;
  int delta = fx_max(fx_abs(du),fx_abs(dv)), size = tex->log2;
  int most = 100 << (10-size);
  while (delta > most && size > 4){ --size; delta >>= 1; }
  return size;
}

/* The headlamps' cone or a shadow, k steps strong at pixel i. The patch
 * follows the road's samples, while the mesh joins corners with chords:
 * allow an eighth of the depth between them on bends. A pixel with its
 * channels a byte apart leaves room for what an addition carries over. */
#define SPREAD 0xf0f0f
static void laid(int i, int d, int k, struct Paint* p){
  if (!k || !(surface[i] & FACE_ROAD) || fx_abs(d-g_deep[i]) > 3+(d >> 3)) return;
  unsigned w = (g_pic[i] | g_pic[i] << 12) & SPREAD;
  if (p->cast == CAST_BEAM){
    w += p->tex->palette[k];
    unsigned over = w & 0x101010;
    w |= over-(over >> 4);
  } else w = w*(16-k) >> 4;
  w &= SPREAD;
  g_pic[i] = (w | w >> 12) & 0xfff;
}

/* Shade n pixels from column x of row y. */
static int run(struct Run* r, int x, int n, int y, struct Paint* p){
  int size = p->size, mask = ((1 << size)-1) << size, drawn = 0;
  unsigned char* map = p->tex->level[p->tex->log2-size];
  unsigned short* table = air(p,r->q+(n >> 1)*r->dq);
  for (int i = y*VIEW_W+x; n--; ++i, r->q += r->dq, r->uv += r->duv, r->light += r->step){
    int d = r->q >> 14;
    if (p->cast){
      laid(i,d,map[r->uv >> (32-size) | (r->uv >> (16-2*size) & mask)],p);
      ++drawn;
      continue;
    }
    if (d < g_deep[i]+!p->glass) continue;
    int id = map[r->uv >> (32-size) | (r->uv >> (16-2*size) & mask)];
    if (!id && p->clear) continue;
    unsigned* pair = span_pairs+(y & 3)*PAIR_STRIDE+(i-y*VIEW_W & 3)*2;
    unsigned w = ((r->light+pair[0]) & LIGHT_BITS) | p->tex->palette[id];
    unsigned char* tab = (unsigned char*)pair[1];
    int ink = table[(tab[w >> 1 & 1023] | tab[w >> 11 & 1023] << 4 | tab[w >> 21 & 1023] << 8) >> 1];
    if (p->glass) g_pic[i] = (g_pic[i] & ink)+(((g_pic[i] ^ ink) & 0xeee) >> 1);
    else {
      g_pic[i] = ink;
      g_deep[i] = d;
      surface[i] = p->material;
    }
    ++drawn;
  }
  g_count.pixels += drawn;
  return drawn;
}

/* Light goes into a word of three ten-bit fields as half units, less the
 * half that whole numbers lose on average, and one below: the lowest bit
 * is for carries of the dither. */
#define HALVES(l) fx_max(2*(l)-1,1)
#define FIELDS(r,g,b) (((unsigned)(b) << 20 | (g) << 10 | (r)) << 1)
/* A light as a factor for depths, half a unit less too. */
#define WEIGHT(l) ((l) > 0 ? ((l) << 22)-(1 << 21) : 0)

/* What a steep face has at one place of a row: texels, 65536 to the side
 * of the picture, and light with five bits below the point. */
struct Place { int u; int v; int r; int g; int b; };
/* From the depth and its products there. `fine` is by how much the inverse
 * has to be raised for the texels. At a corner a product can be a little
 * below nothing: harmless for texels, too dark a light for its field. */
static void divide(struct Place* o, int w, int u, int v, int* light, int fine){
  int up = CLZ(w)-1;
  if (up < 0) up = 0;
  int inv = 0xffffffffu/(unsigned)(w << up >> 15 | 1);
  o->u = MULH(u << up,inv << fine);
  o->v = MULH(v << up,inv << fine);
  o->r = MULH(light[0] << up,inv)+8;
  o->g = MULH(light[1] << up,inv)+8;
  o->b = MULH(light[2] << up,inv)+8;
}

/* A corner of the triangle with its texels. */
struct Tip { struct Vertex* p; int u; int v; };

/* Paint one triangle, corners in the order of its winding. Its rows are
 * those of this band. */
static void paint(struct Tip* a, struct Tip* b, struct Tip* c, int flags, struct Picture* tex){
  struct Tip* swap;
  int turned = 0;
  if (a->p->sy > b->p->sy){ swap = a; a = b; b = swap; turned ^= 1; }
  if (b->p->sy > c->p->sy){ swap = b; b = c; c = swap; turned ^= 1; }
  if (a->p->sy > b->p->sy){ swap = a; a = b; b = swap; turned ^= 1; }
  int ax = a->p->sx, ay = a->p->sy, xb = b->p->sx-ax, yb = b->p->sy-ay, xc = c->p->sx-ax, yc = c->p->sy-ay;
  int wide = fx_max(fx_max(fx_abs(xb),fx_abs(xc)),yc);
  if (wide == 0) return;
  /* Twice the area, exactly or of a large one the upper 29 bits. */
  int s = wide < 16384 ? 0 : CLZ(wide)-2;
  int area = s ? MULH(xb << s,yc << s)-MULH(yb << s,xc << s) : xb*yc-yb*xc;
  if (area == 0 || ((area < 0) != turned && !(flags & FACE_BOTH))) return;
  int row0 = fx_max(0,(ay+7) >> 4), first = fx_max(top_row,row0), last = fx_min(end_row,(c->p->sy+7) >> 4);
  if (first >= last) return;
  struct Paint p;
  p.tex = tex;
  p.clear = flags & FACE_CLEAR;
  p.glass = (flags & CAST_GLASS) != 0;
  p.material = flags & (FACE_WET | FACE_ROAD);
  p.cast = flags & (CAST_BEAM | CAST_SHADOW);
  p.fog = 0;
  if (tex->flags & PICTURE_MIRROR) p.material |= MIRROR_PIXEL;
  if (tex->flags & PICTURE_POST) p.fog = 1;
  if (tex->flags & PICTURE_SEA){ p.fog |= 2; p.material = SEA_PIXEL; }
  int fine = 11-tex->log2;
  int qa = a->p->q, qb = b->p->q, qc = c->p->q;
  int least = fx_min(qa,fx_min(qb,qc)), most = fx_max(qa,fx_max(qb,qc)), deep = most-least;
  /* Evenly stepped, a texel lies wrong by a quarter of the face's width
   * times the relative difference in depth. Allow half a pixel. Splinters
   * need the more exact way too. */
  int e = CLZ(wide), n = CLZ(fx_abs(area));
  int even = !span_close && wide <= FACET_EVEN && 9+e-n >= 12 && deep < 1 << 21 && (wide >> 4)*deep <= 2*least;
  struct Trine t;
  struct Plane near, u, v, w, light[3];
  struct Run r;
  /* One light for the whole face is not worth any steps. */
  int la[3], lb[3], lc[3], flat = 1;
  la[0] = a->p->r; la[1] = a->p->g; la[2] = a->p->b;
  lb[0] = b->p->r; lb[1] = b->p->g; lb[2] = b->p->b;
  lc[0] = c->p->r; lc[1] = c->p->g; lc[2] = c->p->b;
  if (flags & (CAST_LENS | FACE_GLOW)) la[0] = la[1] = la[2] = flags & CAST_LENS ? 495 : 256;
  else for (int i = 0; i < 3; ++i) if (la[i] != lb[i] || la[i] != lc[i]) flat = 0;
  /* So is a small one's: its middle light does. */
  if (!flat && wide <= FACET_SMALL){
    flat = 1;
    for (int i = 0; i < 3; ++i) la[i] = (la[i]+lb[i]+lc[i])*85 >> 8;
  }
  unsigned same = FIELDS(HALVES(la[0]),HALVES(la[1]),HALVES(la[2]));
  unsigned rbat = 0, rbx = 0, rby = 0;
  int gat = 0, gx = 0, gy = 0;
  if (even){
    /* Two divisions for each direction, with fourteen good bits whatever
     * the size. */
    int d = (int)(((unsigned)fx_abs(area) << n) >> 16);
    if (area < 0) d = -d;
    t.across0 = (yc << (e-3))/d; t.across1 = (yb << (e-3))/d;
    t.down0 = (xc << (e-3))/d; t.down1 = (xb << (e-3))/d;
    t.shift = 9+e-n;
    corner(&t,a->p,row0);
    /* Nearness, 16384 to one of the depth buffer. Fifteen bits of its
     * differences are enough. */
    s = fx_max(32-15-CLZ(deep),0);
    plane(&near,&t,qa << 6,(qb-qa) >> s,(qc-qa) >> s,t.shift-6-s);
    r.dq = near.x;
    r.step = 0;
    if (!flat){
      /* Six bits below the half units, two lights in one word, and one for
       * what the steps may lose. */
      for (int i = 0; i < 3; ++i){
        int l = HALVES(la[i]);
        plane(light+i,&t,(l << 6)+32,HALVES(lb[i])-l,HALVES(lc[i])-l,t.shift-6);
      }
      rbat = ((unsigned)light[2].at << 16)+light[0].at;
      rbx = ((unsigned)light[2].x << 16)+light[0].x;
      rby = ((unsigned)light[2].y << 16)+light[0].y;
      gat = light[1].at; gx = light[1].x; gy = light[1].y;
      /* Rounded towards zero they stay between the lights of the ends. */
      r.step = (light[2].x/64*1048576+light[1].x/64*1024+light[0].x/64)*2;
    }
    plane(&u,&t,a->u << fine,b->u-a->u,c->u-a->u,t.shift-fine);
    plane(&v,&t,a->v << fine,b->v-a->v,c->v-a->v,t.shift-fine);
    r.duv = (u.x << 16)+v.x;
    p.size = smaller(tex,r.duv,p.cast);
  } else {
    /* From here on `a` is the farthest corner. It is exact, and from there
     * the errors grow with the depth, so that they never count. */
    int *nb = lb, *nc = lc, *na = la;
    if (qb < qa && qb <= qc){ swap = a; a = b; b = c; c = swap; n = qa; qa = qb; qb = qc; qc = n; na = lb; nb = lc; nc = la; }
    else if (qc < qa){ swap = a; a = c; c = b; b = swap; n = qa; qa = qc; qc = qb; qb = n; na = lc; nb = la; nc = lb; }
    s = e-3;
    t.across0 = (c->p->sy-a->p->sy) << s; t.across1 = (b->p->sy-a->p->sy) << s;
    t.down0 = (c->p->sx-a->p->sx) << s; t.down1 = (b->p->sx-a->p->sx) << s;
    int large = MULH(t.down1,t.across0)-MULH(t.across1,t.down0);
    n = CLZ(fx_abs(large) | 1);
    t.over = 0x7fffffff/((unsigned)(fx_abs(large) | 1) << n >> 16) << 14;
    if (large < 0) t.over = -t.over;
    t.shift = s+n-25;
    corner(&t,a->p,row0);
    int up = CLZ(most)-2;
    int wa = qa << up, wb = qb << up, wc = qc << up;
    plane_steep(&w,&t,wa,wb-wa,wc-wa);
    near = w;
    r.dq = w.x >> (up-6);
    /* Products are cut to 28 bits for texels, to 29 for light. */
    int at = MULH(a->u << 14,wa);
    plane_steep(&u,&t,at,MULH(b->u << 14,wb)-at,MULH(c->u << 14,wc)-at);
    at = MULH(a->v << 14,wa);
    plane_steep(&v,&t,at,MULH(b->v << 14,wb)-at,MULH(c->v << 14,wc)-at);
    fine += 3;
    if (!flat) for (int i = 0; i < 3; ++i){
      at = MULH(WEIGHT(na[i]),wa);
      plane_steep(light+i,&t,at,MULH(WEIGHT(nb[i]),wb)-at,MULH(WEIGHT(nc[i]),wc)-at);
    }
    s = up-6;
  }
  if (even) s = 0;
  int drawn = 0;
  for (int y = first; y < last; ++y){
    int sy = y*16+8, down = y-row0;
    int long_x = (ax << 6)+MULH(xc << 8,(sy-ay)*(0x40000000/yc));
    int short_x = sy < ay+yb ? (ax << 6)+MULH(xb << 8,(sy-ay)*(0x40000000/yb))
                             : (ax+xb << 6)+MULH((xc-xb) << 8,(sy-ay-yb)*(0x40000000/(yc-yb)));
    int x = ((area < 0 ? short_x : long_x)+511) >> 10, end = ((area < 0 ? long_x : short_x)+511) >> 10;
    if (x < 0) x = 0;
    if (end > VIEW_W) end = VIEW_W;
    if (x >= end) continue;
    int q = near.at+down*near.y+x*near.x, left = end-x;
    /* The larger of both ends bounds the whole row. */
    int limit = fx_max(q,q+(left-1)*near.x) >> s >> 14, i = x;
    limit += p.glass;
    if (p.cast) limit = 65536;
    while (i < end && g_deep[y*VIEW_W+i] >= limit) ++i;
    if (i == end) continue;
    r.q = q >> s;
    if (even){
      r.uv = (u.at << 16)+v.at+down*((u.y << 16)+v.y)+x*r.duv;
      r.light = same;
      if (!flat){
        int mid = x+(left >> 1);
        unsigned rb = rbat+down*rby+mid*rbx;
        r.light = FIELDS(rb >> 6 & 1023,(unsigned)(gat+down*gy+mid*gx) >> 6 & 1023,rb >> 22)-(left >> 1)*r.step;
      }
      drawn += run(&r,x,left,y,&p);
      continue;
    }
    int w0 = w.at+down*w.y, u0 = u.at+down*u.y, v0 = v.at+down*v.y, l0[3], at[3];
    for (i = 0; i < 3; ++i){ l0[i] = flat ? 0 : light[i].at+down*light[i].y; at[i] = flat ? 0 : l0[i]+x*light[i].x; }
    /* The less the depth changes the longer the runs. */
    int step = fx_abs(w.x), low = fx_min(w0+x*w.x,w0+(end-1)*w.x);
    int longest = step <= low >> 10 ? 6 : step <= low >> 8 ? 5 : step <= low >> 5 ? 4 : 3;
    struct Place one, two;
    divide(&one,w0+x*w.x,u0+x*u.x,v0+x*v.x,at,fine);
    while (left){
      int m = longest;
      if (span_close && m > 3 && misty(r.q >> 14) != misty((r.q+(r.dq << m)) >> 14)) m = 3;
      /* The last run may end behind the row. No run goes where the depth
       * has halved. */
      if (left < 1 << m) m = 32-CLZ(left-1);
      int here = w0+x*w.x, to = here+(w.x << m);
      while (m && to < here >> 1){ --m; to = here+(w.x << m); }
      n = fx_min(left,1 << m);
      for (i = 0; i < 3; ++i) at[i] = flat ? 0 : l0[i]+(x+(1 << m))*light[i].x;
      two = one;
      if (to > 0) divide(&two,to,u0+(x+(1 << m))*u.x,v0+(x+(1 << m))*v.x,at,fine);
      r.uv = (one.u << 16)+(one.v & 65535);
      r.duv = ((two.u-one.u >> m) << 16)+(two.v-one.v >> m);
      p.size = smaller(tex,r.duv,p.cast);
      r.light = same;
      r.step = 0;
      if (!flat){
        /* Exact in the middle, so that what the steps lose shows least. */
        int half = n >> 1, dr = two.r-one.r, dg = two.g-one.g, db = two.b-one.b;
        r.step = (db/(16 << m)*1048576+dg/(16 << m)*1024+dr/(16 << m))*2;
        r.light = FIELDS(one.r+(dr*half >> m) >> 4,one.g+(dg*half >> m) >> 4,one.b+(db*half >> m) >> 4)-half*r.step;
      }
      drawn += run(&r,x,n,y,&p);
      x += n;
      left -= n;
      one = two;
    }
  }
  if (drawn){
    band_materials |= flags;
    ++g_count.shown;
  }
}

/* Paint half a face, or return 1 if it must be cut at the near plane first. */
static int half(struct Tip* a, struct Tip* b, struct Tip* c, int flags, struct Picture* tex){
  if (a->p->outside & b->p->outside & c->p->outside) return 0;
  if ((a->p->outside | b->p->outside | c->p->outside) & BEHIND) return 1;
  /* Far rails and signs often fit between the centres of pixels. */
  int y = (a->p->sy+7) >> 4, x = (a->p->sx+7) >> 4;
  if (y == (b->p->sy+7) >> 4 && y == (c->p->sy+7) >> 4) return 0;
  if (x == (b->p->sx+7) >> 4 && x == (c->p->sx+7) >> 4) return 0;
  paint(a,b,c,flags,tex);
  return 0;
}

int facet_three(struct Vertex* a, struct Vertex* b, struct Vertex* c, struct Face* f, struct Picture* tex){
  struct Tip tip[3];
  for (int i = 0; i < 3; ++i){ tip[i].p = i == 0 ? a : i == 1 ? b : c; tip[i].u = f->u[i]; tip[i].v = f->v[i]; }
  return half(tip,tip+1,tip+2,f->flags,tex);
}

/* Both halves of a face in this band. A half with a corner behind the
 * near plane is left to the caller: its bit in the result is set. */
int facet_face(struct Vertex* pts, struct Face* f, struct Picture* tex){
  struct Tip tip[4];
  for (int i = 0; i < 4; ++i){ tip[i].p = pts+f->corner[i]; tip[i].u = f->u[i]; tip[i].v = f->v[i]; }
  int slow = half(tip,tip+1,tip+2,f->flags,tex);
  if (f->corner[2] != f->corner[3]) slow |= half(tip,tip+2,tip+3,f->flags,tex) << 1;
  return slow;
}

void facet_list(struct Vertex* pts, struct Face* faces, short* list, int n, struct Piece* pieces){
  for (; n; --n, ++list){
    struct Piece* p = *list >= JOB_FACES ? pieces+*list-JOB_FACES : NULL;
    struct Face* f = p ? &p->f : faces+*list;
    paint_face(p ? p->v : pts,f,g_textures+f->tex);
  }
}

void facet_panes(struct Pane* pane, short* list, int n, struct Vertex* corner, struct Vertex* gleaming, struct Picture* tex){
  for (; n; --n, ++list){
    struct Pane* p = pane+*list;
    struct Vertex* v = p->shiny ? gleaming : corner;
    paint_three(v+p->corner[0],v+p->corner[1],v+p->corner[2],&p->face,tex);
  }
}
#endif
