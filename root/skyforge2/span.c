/* Scan convert textured triangles. Pixel centres on a top or left edge
 * belong to the face, and every edge is walked from its upper to its
 * lower corner, so neighbouring faces have exactly coincident ends.
 *
 * The parent writes a list of small records: three corners, texels and
 * rows. The hands do the rest. Inside one triangle light, nearness and
 * texels change evenly over the screen, which gives two steps for each,
 * to the right and down. Only where the depth in one face varies too
 * much for its texture (STEEP) are the texels divided by the depth,
 * every sixteen pixels. The lights of a row travel together: red and
 * blue in one word, green in another, with the dither added to all of
 * them at once.
 *
 * What the C below does, facet.s does on the machine, bit for bit; the
 * C remains for the development machine and for figures that have to be
 * clipped. */
#include "span.h"
#include "plat.h"

#define FACE_POOL 5632               /* include a clipped 48 by 7 strip */
#define CORNER_POOL 8192
#define OWNERS 97                    /* DRAWN_FIGURES and the waves */
#define BANDS 15                     /* 16 rows per crew job */
#define PIXEL(x) (((x)+7) >> 4)
#define STEEP 128                    /* flag: divide the texels by the depth */
#define SMALL 4                      /* flag, in place of TRI_GLASS: one light for all of the face */
#define CUT 1                        /* flag, in place of TRI_BOTH: finer texels lie where the metal light was */
#define SMALL_WIDE 160               /* ten pixels */
#define FLAT_WIDE 1024               /* an evenly stepped face is at most 64 pixels wide */
#define Q_MOST 0xffffff
#define WIDE_X 524288                /* 2 km, up to which x * focal fits a word */

/* Six words. The corners are sorted from top to bottom. They lie in
 * memory that has the same address in every process. */
struct Triangle {
  unsigned char first; unsigned char last; unsigned char flags; unsigned char owner;
  unsigned short ua; unsigned short ub; unsigned short uc;
  unsigned short link;               /* mip in the lowest three bits, then 1 + the next of the same bin */
  struct Corner* a; struct Corner* b; struct Corner* c;
};

/* Triangles that begin in the same band of rows hang together. Figures
 * come from near to far. A solid that is nearer than the first of its bin
 * goes before it, others behind the last, so that much of what is hidden
 * is drawn late and costs only a look at the depth. Glass goes before
 * all other glass. `most` is the end of the lowest, `front` the depth of
 * the first solid. */
struct Bin { int head; struct Triangle* tail; int most; int front; };

/* What the parent touches for every face lies in the first page. The
 * dither goes with it, for the hands. Four rows of eight words: four
 * noises, spread over the three lights, and the two tone tables that
 * take turns along a row. */
#define GRAIN_SIDE 16
struct Speck { unsigned noise; unsigned tone; }; /* the grain of one pixel */
struct Batch {
  int count;
  int corners;
  int serial;                        /* another number for every picture */
  int spare;
  struct Bin bin[2][BANDS];
  unsigned phase[4][8];
  struct Speck speck[GRAIN_SIDE][GRAIN_SIDE];     /* the same, pixel by pixel and beyond the edge, for small faces */
  struct Triangle face[FACE_POOL];
  struct Corner corner[CORNER_POOL];
};
static struct Batch* batch;
struct Finish* finishes;
static struct Batch* banks;
static struct Finish* materials;

/* Select the triangles and the matching painted palettes for this process. */
void span_bank(int slot){
  batch = banks+slot;
  finishes = materials+slot*(DRAWN_FIGURES+1);
}
/* The untextured material is one white texel. Set the addresses in the
 * parent before fork, as for the immutable tone table. */
static struct Skin solid;
static unsigned char texel;
/* Four tables of light << 5 | ink, for the last two bits of the dither. */
static unsigned char* shade;
static int grain[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
#ifndef HOST_BUILD
void facet_band(struct Batch* batch, int first, int last, int pass, struct Finish* finishes, struct Skin** dress);
void facet_project(struct Place* p, unsigned* list, int count, struct Corner* out, struct Tone* tones);
void facet_submit(struct Facets* f, struct Batch* batch);
void facet_project_near(struct Place* p, unsigned* list, int count, struct Corner* out, struct Tone* tones);
void facet_submit_near(struct Facets* f, struct Batch* batch);
#endif

/* Mild compression near white still leaves room for a bright sun glint. */
int span_init(void){
  if (batch) return 0;
  finishes = materials = (struct Finish*)plat_shared_pages(2*(DRAWN_FIGURES+1)*sizeof(struct Finish));
  batch = banks = (struct Batch*)plat_shared_pages(2*sizeof(struct Batch));
  shade = (unsigned char*)plat_shared_pages(4096);
  if (!finishes || !batch || !shade) return -1;
  solid.level[0] = &texel;
  solid.log2 = 0;
  for (int i = DRAWN_FIGURES; i < 2*(DRAWN_FIGURES+1); i += DRAWN_FIGURES+1){
    materials[i].opacity = 8;
    materials[i].palette[0] = (31 << 2) | (31 << 12) | (31 << 22);
  }
  static int tone[32] = {0,35,57,77,94,111,126,141,155,169,183,195,208,220,233,244,
    256,267,279,290,301,311,322,332,343,353,363,373,383,393,403,412};
  for (int i = 0; i < 1024; ++i)
    for (int k = 0; k < 4; ++k)
      shade[k*1024+i] = fx_min(15, ((i & 31)*tone[i >> 5]*15/31 + 32 + k*64) >> 8);
  for (int k = 0; k < 2; ++k)
    for (int i = 0; i < 16; ++i){
      banks[k].phase[i >> 2][i & 3] = grain[i]*0x802008u;
      if (!(i & 2)) banks[k].phase[i >> 2][4+(i & 1)] = (unsigned)(shade+(3-(grain[i] >> 2))*1024);
    }
  for (int k = 0; k < 2; ++k)
    for (int i = 0; i < GRAIN_SIDE; ++i)
      for (int j = 0; j < GRAIN_SIDE; ++j){
        banks[k].speck[i][j].noise = banks[k].phase[i & 3][j & 3];
        banks[k].speck[i][j].tone = banks[k].phase[i & 3][4+(j & 1)];
      }
  return 0;
}

/* Reuse the lists only after the previous draw barrier. */
void span_begin(void){
  static int serial;
  batch->serial = ++serial;
  batch->count = batch->corners = 0;
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < BANDS; ++j) batch->bin[i][j].head = batch->bin[i][j].most = batch->bin[i][j].front = 0;
}

/* A clipped triangle can become several. Reserve some before starting a model. */
int span_room(int faces){
  return batch->count+faces*2 <= FACE_POOL && batch->corners+faces*4 <= CORNER_POOL;
}

/* Corners are never given back within one picture. */
struct Corner* span_corners(int n){
  if (batch->corners+n > CORNER_POOL) return NULL;
  struct Corner* c = batch->corner+batch->corners;
  batch->corners += n;
  return c;
}

/* Use the high product before summing so the entire land is in range. */
#define ALONG(d) (MULH(x,(d)[0] << 16)+MULH(y,(d)[1] << 16)+MULH(z,(d)[2] << 16) >> 6)
void eye_point(struct Camera* c, struct Vertex* p, int x, int y, int z){
  x -= c->x; y -= c->y; z -= c->z;
  p->x = ALONG(c->right);
  p->y = -ALONG(c->up);
  p->z = ALONG(c->ahead);
}

/* Sixteenths of a pixel from the middle of the picture. */
static int onto(int x, int focal, int z){
  if ((unsigned)(x+WIDE_X) < 2*WIDE_X) return x*focal/z;
  return (x >> 5)*focal/(z >> 5);
}

/* Outcodes on the near side cannot reject an edge that crosses the plane. */
#define NEAR_BIT 16
/* To the screen in sixteenths of a pixel, with the edges that it is beyond as bits; before the near plane it gets no
 * place. */
void project_point(struct Camera* c, struct Vertex* p){
  if (p->z < Z_CLIP){ p->outside = NEAR_BIT; p->q = 0; return; }
  int f = c->focal * 16;
  p->sx = VIEW_W*8 + onto(p->x,f,p->z);
  p->sy = VIEW_H*8 + onto(p->y,f,p->z);
  p->q = 0x80000000u / (unsigned)p->z;
  p->outside = (p->sx < 0) | ((p->sx >= VIEW_W*16) << 1) |
    ((p->sy < 0) << 2) | ((p->sy >= VIEW_H*16) << 3);
}

/* The corners of the figure in hand in the eye's space, by the same
 * offsets as in the pool, for faces that must be clipped. */
static struct View view[FIG_VERTS];
static unsigned short cuts[FIG_TRIS];

/* Interpolate packed poses before applying the scaled rotation, keeping
 * eight fractional bits to avoid shimmer. */
void span_project(struct Place* p, unsigned* list, int count, struct Corner* out, int reach){
#ifndef HOST_BUILD
  p->view = view;
  if (reach == SPAN_WHOLE){ facet_project(p,list,count,out,tones); return; }
  if (reach == SPAN_NEAR){ facet_project_near(p,list,count,out,tones); return; }
#endif
  (void)reach;
  int* m = p->m;
  for (int j = 0; j < count; ++j){
    int i = list[j] & 65535, at = list[j] >> 20;
    unsigned w = p->a[i];
    int x = w & 1023, y = w >> 10 & 1023, z = w >> 20;
    if (p->mix){
      w = p->b[i];
      x += ((int)(w & 1023)-x)*p->mix >> 8;
      y += ((int)(w >> 10 & 1023)-y)*p->mix >> 8;
      z += ((int)(w >> 20)-z)*p->mix >> 8;
    }
    struct View* v = view+at;
    v->x = (p->at[0]+((m[0]*x+m[1]*y+m[2]*z) >> p->post)) >> 8;
    v->y = (p->at[1]+((m[3]*x+m[4]*y+m[5]*z) >> p->post)) >> 8;
    v->z = (p->at[2]+((m[6]*x+m[7]*y+m[8]*z) >> p->post)) >> 8;
    struct Tone* l = tones+p->normals[i];
    struct Corner* c = out+at;
    c->plain = l->plain; c->metal = l->metal;
    int deep = v->z, wide = fx_max(fx_abs(v->x),fx_abs(v->y));
    v->out = (deep < Z_CLIP) | (v->x > deep) << 1 | (v->x < -deep) << 2 | (v->y > deep) << 3 | (v->y < -deep) << 4 |
      (deep < Z_CLIP || wide > 2*deep) << 5;
    if (deep < Z_CLIP) continue;
    c->x = VIEW_W*8 + onto(v->x,p->focal,v->z);
    c->y = VIEW_H*8 + onto(v->y,p->focal,v->z);
    c->q = fx_min(Q_MOST,0x80000000u/(unsigned)v->z);
  }
}

/* Sort by rows, find the mip and hang the triangle into its bin. The
 * coordinates are within 8192 of the middle of the picture, so that all
 * products of two differences fit. A face seen from behind or without
 * the centre of a pixel in its box is gone before anything is written. */
static void submit(struct Corner* a, struct Corner* b, struct Corner* c, unsigned ua, unsigned ub, unsigned uc,
                   int extent, int flags, int owner, int levels, int cut){
  int area = (b->x-a->x)*(c->y-a->y)-(b->y-a->y)*(c->x-a->x);
  if (area == 0 || (area < 0 && !(flags & TRI_BOTH))) return;
  int lo = fx_min(a->x,fx_min(b->x,c->x)), hi = fx_max(a->x,fx_max(b->x,c->x));
  int left = PIXEL(lo), right = PIXEL(hi);
  if (left >= right || right <= 0 || left >= VIEW_W) return;
  struct Corner* swap; unsigned u;
  if (a->y > b->y){ swap = a; a = b; b = swap; u = ua; ua = ub; ub = u; }
  if (b->y > c->y){ swap = b; b = c; c = swap; u = ub; ub = uc; uc = u; }
  if (a->y > b->y){ swap = a; a = b; b = swap; u = ua; ua = ub; ub = u; }
  int first = fx_max(0,PIXEL(a->y)), last = fx_min(VIEW_H,PIXEL(c->y));
  if (first >= last) return;
  /* One mip per face by its longest screen and skin extents. */
  int wide = fx_max(hi-lo,c->y-a->y);
  int level = 0;
  for (int w = wide; extent*8 > w && level < levels; w *= 2) ++level;
  /* The texels of an evenly stepped face are wrong by a quarter of the
   * extent times the relative difference in depth. Allow half a texel. */
  int least = fx_min(a->q,fx_min(b->q,c->q)), most = fx_max(a->q,fx_max(b->q,c->q));
  flags &= ~(SMALL | TRI_BOTH);
  if (cut) flags = (flags & ~TRI_SHINY) | CUT;
  if (wide > FLAT_WIDE || extent*((most-least) >> 6) > least >> 5) flags |= STEEP;
  else if (wide <= SMALL_WIDE && left >= 0 && right <= VIEW_W && most <= 0xfffff && most-least < 32768 &&
           !(flags & (TRI_CLEAR | SEE_THROUGH | IN_FRONT | CUT))) flags |= SMALL;
  int k = batch->count++;
  struct Triangle* t = batch->face+k;
  t->first = first; t->last = last; t->flags = flags; t->owner = owner;
  t->ua = ua; t->ub = ub; t->uc = uc;
  t->link = level;
  t->a = a; t->b = b; t->c = c;
  struct Bin* bin = batch->bin[flags >> 5 & 1]+(first >> 4);
  if (flags & SEE_THROUGH || most > bin->front){
    if (!bin->head) bin->tail = t;
    t->link |= bin->head << 3;
    bin->head = k+1;
    bin->front = most;
  } else {
    bin->tail->link |= (k+1) << 3;
    bin->tail = t;
  }
  if (last > bin->most) bin->most = last;
}

/* One end of a cut edge, with everything that changes along it. */
struct Cut { int x; int y; int z; int u; int v; int r; int g; int b; };

/* How far a point lies inside one of the five planes: in front of the
 * eye, and within a pyramid twice as wide as it is deep. */
static int inside(struct Cut* p, int plane){
  return plane == 0 ? p->z-Z_CLIP : plane == 1 ? p->z*2-p->x : plane == 2 ? p->z*2+p->x :
         plane == 3 ? p->z*2-p->y : p->z*2+p->y;
}

/* The point where an edge crosses a plane, always from its hidden end
 * towards the visible one, so that two faces get the same. */
static void cross(struct Cut* o, struct Cut* p, struct Cut* q, int dp, int dq){
  int k = fx_div(-dp,dq-dp);
  o->x = p->x+FXMUL(q->x-p->x,k);
  o->y = p->y+FXMUL(q->y-p->y,k);
  o->z = p->z+FXMUL(q->z-p->z,k);
  o->u = p->u+FXMUL(q->u-p->u,k);
  o->v = p->v+FXMUL(q->v-p->v,k);
  o->r = p->r+FXMUL(q->r-p->r,k);
  o->g = p->g+FXMUL(q->g-p->g,k);
  o->b = p->b+FXMUL(q->b-p->b,k);
}

/* Cut a polygon that was a triangle and pass on what is left of it.
 * Whole texels would be too coarse for the new corners, so they get
 * 256ths of them, and only the light that the face uses. */
static void clip(struct Camera* cam, struct Cut* p, int extent, int flags, int owner, int levels){
  struct Cut other[8];
  int n = 3;
  for (int plane = 0; plane < 5; ++plane){
    struct Cut* o = plane & 1 ? p : other;
    struct Cut* s = plane & 1 ? other : p;
    int m = 0, j = n-1;
    for (int i = 0; i < n; ++i){
      int di = inside(s+i,plane), dj = inside(s+j,plane);
      if ((di < 0) != (dj < 0)){
        if (di < 0) cross(o+m++,s+i,s+j,di,dj);
        else cross(o+m++,s+j,s+i,dj,di);
      }
      if (di >= 0) o[m++] = s[i];
      j = i;
    }
    n = m;
    if (n < 3) return;
  }
  struct Corner* c = span_corners(n);
  if (!c || batch->count+n > FACE_POOL) return;
  int f = cam->focal*16;
  for (int i = 0; i < n; ++i){
    struct Cut* s = other+i;
    int z = fx_max(Z_CLIP,s->z);
    c[i].x = fx_clamp(VIEW_W*8 + onto(s->x,f,z),VIEW_W*8-8191,VIEW_W*8+8191);
    c[i].y = fx_clamp(VIEW_H*8 + onto(s->y,f,z),VIEW_W*8-8191,VIEW_W*8+8191);
    c[i].q = fx_min(Q_MOST,0x80000000u/(unsigned)z);
    c[i].plain = LIGHT_AT(s->r,s->g,s->b);
    c[i].metal = s->u | s->v << 16;
  }
  for (int i = 2; i < n; ++i) submit(c,c+i-1,c+i,0,0,0,extent,flags,owner,levels,1);
}

/* Spread a corner for the clipping planes. */
static void spread(struct Cut* o, int x, int y, int z, unsigned uv, unsigned light){
  o->x = x; o->y = y; o->z = z;
  o->u = (uv & 255) << 8; o->v = uv & 0xff00;
  o->r = light & 1023; o->g = light >> 10 & 1023; o->b = light >> 20;
}

/* Cut one face of the figure in hand. */
static void cut_face(struct Camera* cam, struct Facets* f, struct Face* t){
  int flags = t->flags | f->look;
  if (t->lamp && f->lamps >> (t->lamp-1) & 1) flags |= LIT_LENS;
  struct Cut cut[8];
  int at = t->a;
  unsigned uv = t->ua;
  for (int i = 0; i < 3; ++i){
    struct View* v = view+(at >> 4);
    struct Corner* c = f->corner+(at >> 4);
    spread(cut+i,v->x,v->y,v->z,uv,flags & TRI_SHINY ? c->metal : c->plain);
    at = i ? t->c : t->b;
    uv = i ? t->uc : t->ub;
  }
  clip(cam,cut,t->extent,flags,f->owner,f->levels);
}

/* Take in all faces of a figure whose corners have been projected,
 * first those that need no cutting, then the others. */
void span_facets(struct Camera* cam, struct Facets* f, int reach){
  struct Face* t = f->face;
  f->view = view;
  f->cuts = cuts;
  f->cut = 0;
#ifndef HOST_BUILD
  if (reach == SPAN_WHOLE){ facet_submit(f,batch); return; }
  if (reach == SPAN_NEAR) facet_submit_near(f,batch);
  else
#endif
  for (int j = 0; j < f->count; ++j, ++t){
    if (t->part && !(f->parts >> (t->part-1) & 1)) continue;
    int a = view[t->a >> 4].out, b = view[t->b >> 4].out, c = view[t->c >> 4].out;
    if (a & b & c & OUT_SIDES) continue;
    if ((a | b | c) & OUT_CUT){ cuts[f->cut++] = j; continue; }
    int flags = t->flags | f->look;
    if (t->lamp && f->lamps >> (t->lamp-1) & 1) flags |= LIT_LENS;
    submit(f->corner+(t->a >> 4),f->corner+(t->b >> 4),f->corner+(t->c >> 4),t->ua,t->ub,t->uc,
           t->extent,flags,f->owner,f->levels,0);
  }
  for (int i = 0; i < f->cut; ++i) cut_face(cam,f,f->face+cuts[i]);
  (void)reach;
}

/* Single faces with corners of their own: the crests of waves. */
void span_face(struct Camera* cam, struct Vertex* v, struct FigTri* t, int flags, int owner){
  struct Vertex* a = v+t->a; struct Vertex* b = v+t->b; struct Vertex* c = v+t->c;
  if (a->outside & b->outside & c->outside) return;
  struct Vertex* s = a;
  struct Cut cut[8];
  for (int i = 0; i < 3; ++i){
    unsigned light = LIGHT_AT(fx_clamp(s->plain.r,LIGHT_LEAST,LIGHT_MOST),fx_clamp(s->plain.g,LIGHT_LEAST,LIGHT_MOST),
                              fx_clamp(s->plain.b,LIGHT_LEAST,LIGHT_MOST));
    spread(cut+i,s->x,s->y,s->z,0,light);
    s = i ? c : b;
  }
  clip(cam,cut,0,flags,owner,0);
}

#ifdef HOST_BUILD
/* The steps of one quantity to the right and down, and its value at the
 * centre of the first pixel. */
struct Plane { int x; int y; int at; };

/* The pixel that everything starts from, and the inverse of the
 * triangle: a step is a sum of two products, `shift` bits too large. */
struct Frame3 { int across0; int across1; int down0; int down1; int shift; int fx; int rows; int rest; };

/* `b` and `c` are the differences to the upper corner. */
static void plane(struct Plane* o, struct Frame3* t, int at, int b, int c, int shift){
  int half = 1 << shift >> 1;
  o->x = (b*t->across0-c*t->across1+half) >> shift;
  o->y = (c*t->down1-b*t->down0+half) >> shift;
  o->at = at+o->y*t->rows+((o->x*t->fx+o->y*t->rest) >> 4);
}

/* The same for numbers of up to 31 bits. */
static void plane_wide(struct Plane* o, struct Frame3* t, int at, int b, int c){
  int x = MULH(b,t->across0 << 16)-MULH(c,t->across1 << 16);
  int y = MULH(c,t->down1 << 16)-MULH(b,t->down0 << 16);
  int s = t->shift-16;
  o->x = s < 0 ? x << -s : x >> s;
  o->y = s < 0 ? y << -s : y >> s;
  o->at = at+o->y*t->rows+(o->x >> 4)*t->fx+(o->y >> 4)*t->rest;
}

/* Texels at a place where w and u, v times w are known, packed: 65536
 * to the side of the skin, u in the upper half. */
static unsigned texels(int w, int u, int v, int shift){
  unsigned inv = 0xffffffffu/(unsigned)(w >> 9 | 1);
  return ((MULHU(u,inv) >> shift) << 16)+(MULHU(v,inv) >> shift);
}

/* Everything that goes along a row. */
struct Run { int q; unsigned uv; unsigned rb; unsigned g; int dq; unsigned duv; unsigned drb; unsigned dg; };

/* The texel of the mip that a place on the skin falls on. */
static int texel_at(unsigned uv, int size){
  return size ? uv >> (32-size) | (uv >> (16-2*size) & ((1 << size)-1) << size) : 0;
}

/* The colour of an ink in a light at column x of the dither, in bytes. */
static unsigned shaded(unsigned rb, unsigned g, unsigned ink, unsigned* phase, int x, unsigned filter){
  unsigned n = phase[x & 3];
  unsigned w = ((rb+n) & 0xf8000f80u) | ((g+n) & 0x3e0000u) | ink;
  unsigned char* tab = (unsigned char*)phase[4+(x & 1)];
  unsigned c = tab[w >> 2 & 1023] | tab[w >> 22] << 8 | tab[w >> 12 & 1023] << 16;
  int keep = filter >> 24 & 15;
  if (keep) c = (c*keep+(filter & 0xffffff)) >> 4 & 0xf0f0f;
  return c;
}

/* Shade pixels x..end-1 of row y. Only solid pixels take ownership of depth. */
static void run(struct Run* r, int x, int end, int y, struct Triangle* t, unsigned char* map, unsigned* palette,
                int size, unsigned filter){
  unsigned* phase = batch->phase[y & 3];
  int opacity = filter >> 28;
  for (; x < end; ++x, r->q += r->dq, r->uv += r->duv, r->rb += r->drb, r->g += r->dg){
    int i = y*VIEW_W+x;
    int d = r->q >> 10;
    if (d < g_deep[i] || (d == g_deep[i] && !(t->flags & SEE_THROUGH))) continue;
    int id = map[texel_at(r->uv,size)];
    if (!id && (t->flags & TRI_CLEAR)) continue;
    unsigned c = shaded(r->rb,r->g,palette[id],phase,x,filter);
    if (opacity){
      unsigned old = g_pic[i];
      old = (old | old << 12) & 0xf0f0f;
      c = (c*opacity+old*(16-opacity)+0x80808) >> 4 & 0xf0f0f;
    } else g_deep[i] = d;
    g_pic[i] = (c | c >> 12) & 4095;
  }
}

/* A figure at its usual distance consists of faces of a few pixels. They
 * get one light. All their differences are so small that every step
 * needs just one division, without any bits to spare or to lose. */
static void small_paint(struct Triangle* t, int first, int end, unsigned char* map, unsigned* palette, int size,
                        unsigned filter){
  struct Corner* a = t->a; struct Corner* b = t->b; struct Corner* c = t->c;
  int xb = b->x-a->x, yb = b->y-a->y, xc = c->x-a->x, yc = c->y-a->y;
  int area = xb*yc-xc*yb;
  int c0 = a->x >> 4, fx = 8-(a->x & 15), fy = first*16+8-a->y;
  int qb = b->q-a->q, qc = c->q-a->q;
  int qx = ((qb*yc-qc*yb) << 7)/area << 3, qy = ((qc*xb-qb*xc) << 7)/area << 3;
  int q = ((a->q << 10)+qx*fx+qy*fy >> 4)-c0*qx;
  int fine = size+(t->link & 7) == 7 ? 13 : 14;
  int ua = t->ua & 255, ub = (t->ub & 255)-ua, uc = (t->uc & 255)-ua;
  int va = t->ua >> 8, vb = (t->ub >> 8)-va, vc = (t->uc >> 8)-va;
  int ux = ((ub*yc-uc*yb) << fine)/area, uy = ((uc*xb-ub*xc) << fine)/area;
  int vx = ((vb*yc-vc*yb) << fine)/area, vy = ((vc*xb-vb*xc) << fine)/area;
  unsigned uv = ((((2*ua+1) << (fine-1))+ux*fx+uy*fy >> 4) << 16)+(((2*va+1) << (fine-1))+vx*fx+vy*fy >> 4);
  unsigned duv = (ux << 16)+vx, down = (uy << 16)+vy;
  uv -= c0*duv;
  unsigned la, lb, lc;
  if (t->flags & LIT_LENS) la = lb = lc = LIGHT_AT(LIGHT_MOST,LIGHT_MOST,LIGHT_MOST);
  else if (t->flags & TRI_SHINY){ la = a->metal; lb = b->metal; lc = c->metal; }
  else { la = a->plain; lb = b->plain; lc = c->plain; }
  /* Half of the middle corner, a quarter of each other one, in fields of
   * ten bits, which leaves one below the point. */
  unsigned light = (((la+lc) >> 1 & LIGHT_AT(511,511,511))+lb) << 2;
  int knee = PIXEL(b->y), mask = ((1 << size)-1) << size, keep = filter >> 24 & 15;
  for (int y = first; y < end; ++y, q += qy, uv += down){
    int sy = y*16+8;
    struct Corner* h = y < knee ? a : b;
    struct Corner* l = y < knee ? b : c;
    int far = (a->x << 12)+((sy-a->y)*((xc << 16)/yc) >> 4);
    int near = (h->x << 12)+((sy-h->y)*(((l->x-h->x) << 16)/(l->y-h->y)) >> 4);
    int x = ((area < 0 ? near : far)+32767) >> 16, stop = ((area < 0 ? far : near)+32767) >> 16;
    for (; x < stop; ++x){
      int i = y*VIEW_W+x, d = q+x*qx >> 10;
      if (d <= g_deep[i]) continue;
      g_deep[i] = d;
      unsigned at = uv+x*duv;
      struct Speck* s = &batch->speck[y & 3][x & 3];
      unsigned w = ((light+s->noise) & 0xf83e0f80u) |
        palette[map[size ? at >> (32-size) | (at >> (16-2*size) & mask) : 0]];
      unsigned char* tab = (unsigned char*)s->tone;
      unsigned p = tab[w >> 2 & 1023] | tab[w >> 22] << 8 | tab[w >> 12 & 1023] << 16;
      if (keep) p = (p*keep+(filter & 0xffffff)) >> 4 & 0xf0f0f;
      g_pic[i] = (p | p >> 12) & 4095;
    }
  }
}

/* Draw the rows first..end-1 of a triangle, all of them its own. */
static void facet_paint(struct Triangle* t, int first, int end, unsigned char* map, unsigned* palette, int size,
                        unsigned filter){
  struct Corner* a = t->a; struct Corner* b = t->b; struct Corner* c = t->c;
  int xb = b->x-a->x, yb = b->y-a->y, xc = c->x-a->x, yc = c->y-a->y;
  int area = xb*yc-xc*yb;
  /* Two divisions for each direction, with fourteen good bits whatever
   * the size. A splinter of less than a quarter pixel gets no steps. */
  int e = CLZ(fx_max(fx_max(fx_abs(xb),fx_abs(xc)),yc));
  int n = CLZ(fx_abs(area));
  int d = (int)(((unsigned)fx_abs(area) << n) >> 16);
  if (area < 0) d = -d;
  struct Frame3 p;
  p.across0 = (yc << (e-3))/d; p.across1 = (yb << (e-3))/d;
  p.down0 = (xc << (e-3))/d; p.down1 = (xb << (e-3))/d;
  p.shift = 9+e-n;
  if (p.shift < 11){ p.across0 = p.across1 = p.down0 = p.down1 = 0; p.shift = 11; }
  int c0 = a->x >> 4, fy = t->first*16+8-a->y;
  p.fx = 8-(a->x & 15); p.rows = fy >> 4; p.rest = fy & 15;
  /* All of it starts from the first row of the face, not of the band, for
   * the steps are rounded. Nearness, 1024 to one of the depth buffer. */
  struct Plane near;
  int qa = fx_min(a->q,0xfffff), qb = fx_min(b->q,0xfffff), qc = fx_min(c->q,0xfffff);
  /* What stands in front of everything keeps its own order in the
   * topmost sixty-fourth of the range. */
  if (t->flags & IN_FRONT){ qa = 0xfc000+(qa >> 6); qb = 0xfc000+(qb >> 6); qc = 0xfc000+(qc >> 6); }
  qb -= qa; qc -= qa;
  int s = p.shift-6;
  if (((unsigned)(qb+32768) | (unsigned)(qc+32768)) >= 65536){ qb >>= 5; qc >>= 5; s -= 5; }
  int half = 1 << s >> 1;
  near.x = (qb*p.across0-qc*p.across1+half) >> s;
  near.y = (qc*p.down1-qb*p.down0+half) >> s;
  near.at = (qa << 6)+near.y*p.rows+(near.x >> 4)*p.fx+(near.y >> 4)*p.rest;
  /* Light with ten more bits. */
  unsigned la, lb, lc;
  if (t->flags & LIT_LENS) la = lb = lc = LIGHT_AT(LIGHT_MOST,LIGHT_MOST,LIGHT_MOST);
  else if (t->flags & TRI_SHINY){ la = a->metal; lb = b->metal; lc = c->metal; }
  else { la = a->plain; lb = b->plain; lc = c->plain; }
  struct Plane light[3];
  for (int i = 0; i < 3; ++i){
    int l = la >> (10*i) & 1023;
    plane(light+i,&p,l << 10,(int)(lb >> (10*i) & 1023)-l,(int)(lc >> (10*i) & 1023)-l,p.shift-10);
  }
  struct Run r;
  r.dq = near.x;
  r.drb = (((light[2].x+64) >> 7) << 20)+((light[0].x+64) >> 7);
  r.dg = light[1].x << 3;
  /* Texels in 256ths of one, from the centre of each. They run in
   * 65536ths of the skin's side, or both times the depth. */
  int fine = size+(t->link & 7) == 7 ? 9 : 10, steep = t->flags & STEEP;
  int ua, ub, uc, va, vb, vc;
  if (t->flags & CUT){
    ua = a->metal & 65535; ub = b->metal & 65535; uc = c->metal & 65535;
    va = a->metal >> 16; vb = b->metal >> 16; vc = c->metal >> 16;
  } else {
    ua = (t->ua & 255) << 8; ub = (t->ub & 255) << 8; uc = (t->uc & 255) << 8;
    va = t->ua & 0xff00; vb = t->ub & 0xff00; vc = t->uc & 0xff00;
  }
  struct Plane u, v, w;
  if (steep){
    int k = CLZ(fx_max(a->q,fx_max(b->q,c->q)));
    int wa = ((unsigned)a->q << k) >> 10, wb = ((unsigned)b->q << k) >> 10, wc = ((unsigned)c->q << k) >> 10;
    plane_wide(&w,&p,wa,wb-wa,wc-wa);
    wa >>= 7; wb >>= 7; wc >>= 7;
    int o = (ua+128)*wa;
    plane_wide(&u,&p,o,(ub+128)*wb-o,(uc+128)*wc-o);
    o = (va+128)*wa;
    plane_wide(&v,&p,o,(vb+128)*wb-o,(vc+128)*wc-o);
  } else {
    plane(&u,&p,(ua+128) << (fine-8),ub-ua,uc-ua,p.shift-fine+8);
    plane(&v,&p,(va+128) << (fine-8),vb-va,vc-va,p.shift-fine+8);
    r.duv = (u.x << 16)+v.x;
  }
  /* Close to a giant one texel may cover half of the picture. While it
   * stays the same and the light moves by less than half of its steps,
   * four colours do for as many columns as `still` says. */
  int still = 0, slope = fx_max(fx_abs(light[0].x),fx_max(fx_abs(light[1].x),fx_abs(light[2].x)));
  if (slope < 512 && !(t->flags & TRI_CLEAR)) still = 8192/fx_max(slope,128);
  int knee = PIXEL(b->y);
  for (int y = first; y < end; ++y){
    int sy = y*16+8;
    struct Corner* h = y < knee ? a : b;
    struct Corner* l = y < knee ? b : c;
    int far = (a->x << 12)+((sy-a->y)*((xc << 16)/yc) >> 4);
    int near_edge = (h->x << 12)+((sy-h->y)*(((l->x-h->x) << 16)/(l->y-h->y)) >> 4);
    int x = ((area < 0 ? near_edge : far)+32767) >> 16, stop = ((area < 0 ? far : near_edge)+32767) >> 16;
    if (x < 0) x = 0;
    if (stop > VIEW_W) stop = VIEW_W;
    int down = y-t->first, i = x-c0;
    r.q = near.at+down*near.y+i*near.x;
    if (!steep){
      if (x >= stop) continue;
      r.uv = (u.at << 16)+v.at+down*((u.y << 16)+v.y)+i*r.duv;
      r.rb = ((light[2].at >> 7) << 20)+(light[0].at >> 7)+
             down*((((light[2].y+64) >> 7) << 20)+((light[0].y+64) >> 7))+i*r.drb;
      r.g = (light[1].at+down*light[1].y+i*light[1].x) << 3;
      run(&r,x,stop,y,t,map,palette,size,filter);
      continue;
    }
    /* Large faces often lie behind others. Pass over what is hidden
     * before any texel is looked for. */
    int glass = !!(t->flags & SEE_THROUGH);
    for (; x < stop; ++x, r.q += near.x)
      if ((r.q >> 10)+glass > g_deep[y*VIEW_W+x]) break;
    /* Sixteen pixels at a time, the last piece up to its last pixel. */
    int fresh = 0, held = 0;
    unsigned four[4];
    while (x < stop){
      int m = stop-x > 16 ? 16 : stop-x-1;
      i = x-c0;
      r.q = near.at+down*near.y+i*near.x;
      r.uv = texels(w.at+down*w.y+i*w.x,u.at+down*u.y+i*u.x,v.at+down*v.y+i*v.x,10-fine);
      r.duv = 0;
      if (m > 0){
        i += m;
        unsigned to = texels(w.at+down*w.y+i*w.x,u.at+down*u.y+i*u.x,v.at+down*v.y+i*v.x,10-fine);
        int same = texel_at(r.uv,size);
        if (still && m >= 6 && same == texel_at(to,size)){
          if (x >= fresh || same != held){
            fresh = x+still;
            held = same;
            i = fx_min(x+still/2,stop-1)-c0;
            unsigned rb = (((light[2].at+down*light[2].y+i*light[2].x) >> 7) << 20)+
                          ((light[0].at+down*light[0].y+i*light[0].x) >> 7);
            unsigned g = (light[1].at+down*light[1].y+i*light[1].x) << 3;
            for (int j = 0; j < 4; ++j){
              four[j] = shaded(rb,g,palette[map[same]],batch->phase[y & 3],j,filter);
              if (glass) four[j] = four[j]*(filter >> 28)+0x80808;
            }
          }
          int until = fx_min(stop,x+16);
          for (; x < until; ++x, r.q += near.x){
            int at = y*VIEW_W+x;
            unsigned ink = four[x & 3];
            if ((r.q >> 10)+glass <= g_deep[at]) continue;
            if (glass) ink = (ink+((g_pic[at] | g_pic[at] << 12) & 0xf0f0f)*(16-(filter >> 28))) >> 4 & 0xf0f0f;
            else g_deep[at] = r.q >> 10;
            g_pic[at] = (ink | ink >> 12) & 4095;
          }
          continue;
        }
        int dv = (int)(to & 65535)-(int)(r.uv & 65535), du = (int)(to >> 16)-(int)(r.uv >> 16);
        r.duv = ((du/m) << 16)+dv/m;
        i -= m;
      }
      r.rb = (((light[2].at+down*light[2].y+i*light[2].x) >> 7) << 20)+((light[0].at+down*light[0].y+i*light[0].x) >> 7);
      r.g = (light[1].at+down*light[1].y+i*light[1].x) << 3;
      run(&r,x,fx_min(stop,x+16),y,t,map,palette,size,filter);
      x += 16;
    }
  }
}
#endif

/* Each process has its own mappings of the skins, by owner. */
static struct Skin* dress[OWNERS];
static int dressed;

/* Each sixteen-row job looks through the bins down to its own. Wider
 * calls, including the unsplit test oracle, see the same order. */
void span_draw(struct Frame* f, int first, int last, int pass){
  if (dressed != batch->serial){
    for (int i = 0; i < f->figures; ++i){
      int fig = finishes[i].fig;
      dress[i] = skins+fig;
      if (!dress[i]->level[0]) figure_file(fig);
    }
    dress[DRAWN_FIGURES] = &solid;
    dressed = batch->serial;
  }
#ifndef HOST_BUILD
  facet_band(batch,first,last,pass,finishes,dress);
#else
  for (int b = 0; b*16 < last; ++b){
    struct Bin* bin = batch->bin[pass]+b;
    if (!bin->head || bin->most <= first) continue;
    int i = bin->head;
    while (i){
      struct Triangle* t = batch->face+i-1;
      i = t->link >> 3;
      if (t->first >= last || t->last <= first) continue;
      struct Finish* m = finishes+t->owner;
      struct Skin* s = dress[t->owner];
      int level = t->link & 7;
      unsigned filter = m->filter;
      if (pass) filter |= (unsigned)m->opacity << 28;
      if (t->flags & SMALL)
        small_paint(t,fx_max(first,t->first),fx_min(last,t->last),s->level[level],m->palette,s->log2-level,filter);
      else
        facet_paint(t,fx_max(first,t->first),fx_min(last,t->last),s->level[level],m->palette,s->log2-level,filter);
    }
  }
#endif
}
