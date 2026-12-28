/* Trails, beams and floating lights. Prepare projected endpoints once on the
 * parent. A hand shades only its own rows, testing the land and figure
 * depth there. Opaque strokes and grains take depth, lights never do. */
#include "span.h"
#include "plat.h"
#define SPOTS 528                    /* GLOWS_MAX plus the lamps */
#define BANDS 15                     /* sixteen rows of the picture each */
#define CENTRE(x) (((x)+7) >> 4)
#define MAX_RADIUS (VIEW_W*16)

/* A projected capsule in sixteenths of a pixel, with a linear taper
 * and two tones across the cloth. Direction cosines have 10 extra bits.
 * The assembly in brush.s and facet.s knows the offsets. */
struct Line {
  int x; int y; int dx; int dy;
  int length; int r; int dr;
  int near; int dn;
  int left; int right; int first; int last;
  int pad; int kind; int thin;
  int lit; int dark;                 /* of a light: its colour in three bytes, and nothing */
  int taper; int slant;              /* width in 65536ths and depth in 256ths to each sixteenth of the length */
  struct Line* link;                 /* the next one that begins in the same band */
};

/* A soft disc or hard square, sorted implicitly by depth during drawing. */
struct Spot {
  int x; int y; int radius;
  int first; int last; int left; int right;
  int near; int thin; int kind;
  int colour; int shade; int stride; int quota;
  struct Spot* link;
};

/* Only counts and the used prefix change before a picture is published. */
struct Effects {
  int lines; int spots;
  /* Where the lines and spots of a band begin, in the order in which
   * they came, and the end of the lowest one. */
  struct Line* line_head[BANDS]; struct Line* line_tail[BANDS]; int line_most[BANDS];
  struct Spot* spot_head[BANDS]; struct Spot* spot_tail[BANDS]; int spot_most[BANDS];
  struct Line line[STROKES_MAX];
  struct Spot spot[SPOTS];
};
static struct Effects* effects;
static struct Effects* banks;

/* Select the projected discs and lines for this process. */
void glow_bank(int slot){
  effects = banks+slot;
}
/* The first plane is the player's. Only the parent projects it. */
static int bird_depth;
static unsigned char fall[64], ring[64];     /* sixteenths of a round light and of a ring, by the squared radius */
/* Round stroke caps are usually within four pixels of their centre. */
static unsigned char root[4096];
static unsigned char grain[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};

/* Precompute a soft inverse-square falloff in squared radius. */
int glow_init(void){
  if (effects) return 0;
  effects = banks = (struct Effects*)plat_shared_pages(2*sizeof(struct Effects));
  if (!effects) return -1;
  for (int i = 0; i < 64; ++i)
    for (int j = i*i; j < (i+1)*(i+1); ++j) root[j] = i;
  for (int i = 0; i < 64; ++i){
    fall[i] = (64-i)*(64-i)/(16+i) >> 4;
    ring[i] = fx_max(0,16-fx_abs(i-51)*2);
  }
  return 0;
}

/* Add saturated channels independently, folding overflow into four ones. */
int light_add(unsigned pixel, unsigned colour){
  unsigned a = (pixel & 0xf0f)+(colour & 0xf0f);
  unsigned g = (pixel & 0xf0)+(colour & 0xf0);
  unsigned over = (a & 0x1010) | (g & 0x100);
  return ((a & 0xf0f) | (g & 0xf0)) | (over-(over >> 4));
}

/* Diffuse skylight on both sides, direct sunlight on the exposed side. */
static int dye(struct Hour* h, int ink, int strength){
  int r = (ink & 15)*(h->sky.r+44+(h->sun.r*strength >> 8));
  int g = (ink >> 4 & 15)*(h->sky.g+32+(h->sun.g*strength >> 8));
  int b = (ink >> 8 & 15)*(h->sky.b+24+(h->sun.b*strength >> 8));
  return fx_min(15,(r+128) >> 8) | (fx_min(15,(g+128) >> 8) << 4) | (fx_min(15,(b+128) >> 8) << 8);
}

/* Clip the width along with the hidden endpoint. */
static int trim(struct Vertex* a, struct Vertex* b, int ra, int rb){
  int t = fx_div(Z_CLIP-a->z,b->z-a->z);
  a->x += FXMUL(b->x-a->x,t);
  a->y += FXMUL(b->y-a->y,t);
  a->z = Z_CLIP;
  return ra+FXMUL(rb-ra,t);
}

/* When a long stroke crosses behind the eye, near clipping alone can
 * put a cap hundreds of thousands of subpixels off screen. That would
 * overflow length times depth or taper. Cut the line against a loose
 * pyramid twice as wide as it is deep, outside even the boost view.
 * Leave an extra radius for a cap which still touches the picture, but
 * no more than the depth: a shaft of light twenty metres wide that goes
 * by the eye would else end up a hundred pictures away. */
static int sides(struct Vertex* a, struct Vertex* b, int* r, int* e){
  for (int i = 0; i < 4; ++i){
    int u = i < 2 ? a->x : a->y;
    int v = i < 2 ? b->x : b->y;
    int da = a->z*2+fx_min(*r,a->z)+((i&1) ? u : -u);
    int db = b->z*2+fx_min(*e,b->z)+((i&1) ? v : -v);
    if (da >= 0 && db >= 0) continue;
    if (da < 0 && db < 0) return 0;
    struct Vertex* p = da < 0 ? a : b;
    struct Vertex* q = da < 0 ? b : a;
    int k = da < 0 ? fx_div(-da,db-da) : fx_div(-db,da-db);
    p->x += FXMUL(q->x-p->x,k);
    p->y += FXMUL(q->y-p->y,k);
    p->z += FXMUL(q->z-p->z,k);
    if (da < 0) *r += FXMUL(*e-*r,k);
    else *e += FXMUL(*r-*e,k);
  }
  return 1;
}

/* The eye's axes for a high product: 16.16 metres times these are 2.14
 * of a metre in the upper word. Good for all strokes and lights of a
 * picture. */
static int sight[9];
static int eye[3];
#define SEEN(i,x,y,z) (MULH(x,sight[i])+MULH(y,sight[i+1])+MULH(z,sight[i+2]) >> 6)

/* Set them once. */
static void look(struct Camera* c){
  for (int i = 0; i < 3; ++i){
    sight[i] = c->right[i] << 16;
    sight[i+3] = -c->up[i] << 16;
    sight[i+6] = c->ahead[i] << 16;
  }
  eye[0] = c->x; eye[1] = c->y; eye[2] = c->z;
}

/* The root of a number below 2^30, to one in a thousand, from a guess
 * that is made better three times. */
static int near_root(int n){
  if (n < 4096) return root[n];
  int s = (33-CLZ(n)) >> 1;
  int x = (1 << s)+(n >> s) >> 1;
  x = x+n/x >> 1;
  return x+n/x >> 1;
}

/* Steeper strokes have a narrow horizontal interval at each y. Solve
 * for its centre and allow both endpoint caps before clipping to a row. */
static void prepare_line(struct Frame* f, struct Stroke* s){
  struct Vertex a, b;
  int x = s->x0-eye[0], y = s->y0-eye[1], z = s->z0-eye[2];
  a.z = SEEN(6,x,y,z);
  a.x = SEEN(0,x,y,z);
  a.y = SEEN(3,x,y,z);
  x = s->x1-eye[0]; y = s->y1-eye[1]; z = s->z1-eye[2];
  b.z = SEEN(6,x,y,z);
  if (a.z < Z_CLIP && b.z < Z_CLIP) return;
  b.x = SEEN(0,x,y,z);
  b.y = SEEN(3,x,y,z);
  int r = s->size0, e = s->size1;
  /* The picture is less wide than deep, so this side of both ends is out. */
  if ((a.x > a.z+r && b.x > b.z+e) || (a.x < -a.z-r && b.x < -b.z-e)) return;
  if (a.z < Z_CLIP) r = trim(&a,&b,r,e);
  if (b.z < Z_CLIP) e = trim(&b,&a,e,r);
  if ((a.x < -2*a.z || a.x > 2*a.z || a.y < -2*a.z || a.y > 2*a.z ||
       b.x < -2*b.z || b.x > 2*b.z || b.y < -2*b.z || b.y > 2*b.z) &&
      !sides(&a,&b,&r,&e)) return;
  project_point(&f->cam,&a); project_point(&f->cam,&b);
  int kind = s->kind & 3, focal = f->cam.focal*16;
  int width = kind == STROKE_LIT ? 9 : 6;
  /* The luminous core stays narrow even as a race gate goes by the
   * eye. A strand of cloth, in contrast, has a physical width. */
  int limit = kind == STROKE_LIGHT ? 8*16 : MAX_RADIUS;
  r = r*focal/a.z;
  if (r < width) r = width;
  if (r > limit) r = limit;
  e = e*focal/b.z;
  if (e < width) e = width;
  if (e > limit) e = limit;
  int thick = (r > e ? r : e)+8;
  int dx = b.sx-a.sx, dy = b.sy-a.sy;
  int left = CENTRE((dx < 0 ? b.sx : a.sx)-thick), right = CENTRE((dx < 0 ? a.sx : b.sx)+thick);
  int first = CENTRE((dy < 0 ? b.sy : a.sy)-thick), last = CENTRE((dy < 0 ? a.sy : b.sy)+thick);
  if (left < 0) left = 0;
  if (right > VIEW_W) right = VIEW_W;
  if (first < 0) first = 0;
  if (last > VIEW_H) last = VIEW_H;
  if (first >= last || left >= right) return;
  struct Line* l = effects->line+effects->lines++;
  l->left = left; l->right = right; l->first = first; l->last = last;
  l->x = a.sx; l->y = a.sy;
  /* Beyond this the squares would not fit any more. */
  int length = fx_abs(dx) < 23000 && fx_abs(dy) < 23000 ? near_root(dx*dx+dy*dy) : fx_near_hypot(dx,dy);
  if (length < 1) length = 1;
  l->length = length;
  l->dx = dx || dy ? dx*1024/length : 1024;
  l->dy = dy*1024/length;
  l->pad = l->dy ? thick*1024/fx_abs(l->dy)+4 : 0;
  if (l->pad > (right-left)*8) l->pad = 0;
  l->r = r; l->dr = e-r;
  l->near = fx_min(65535,a.q >> 4);
  l->dn = fx_min(65535,b.q >> 4)-l->near;
  if (s->kind & STROKE_OVER){ l->near = 65535; l->dn = 0; }
  l->taper = (l->dr << 16)/length;
  l->slant = (l->dn << 8)/length;
  l->kind = kind;
  l->thin = s->thin;
  l->lit = l->dark = s->colour;
  if (kind == STROKE_LIGHT) l->lit = (s->colour | s->colour << 12) & 0xf0f0f;
  if (kind == STROKE_LIT){
    int sun = relief_sun(s->x0,s->y0,s->z0);
    int k = 180+(l->dx >> 4);
    l->lit = dye(&f->hour,s->colour,sun*k >> 8);
    l->dark = dye(&f->hour,s->colour,sun*(300-k) >> 9);
  }
  int at = first >> 4;
  l->link = NULL;
  if (effects->line_head[at]) effects->line_tail[at]->link = l;
  else effects->line_head[at] = l;
  effects->line_tail[at] = l;
  if (last > effects->line_most[at]) effects->line_most[at] = last;
}

#ifndef HOST_BUILD
/* The common small cloth stroke has no transparency except at its edge. */
void cloth(struct Line* l, int first, int last, unsigned char* roots);
/* Strokes of light, and round lights and rings (facet.s). */
void beam(struct Line* l, int first, int last, unsigned char* roots);
void halo(struct Spot* s, int first, int last, unsigned char* fall, unsigned char* roots);
#endif

/* Add a colour in three bytes, sixteenths of it, to a pixel. Channels
 * that overflow stay at their most. */
static int glare(unsigned pixel, unsigned colour, int alpha){
  unsigned c = (colour*alpha+0x80808 >> 4) & 0xf0f0f;
  c += (pixel | pixel << 12) & 0xf0f0f;
  unsigned over = c & 0x101010;
  c = (c | (over-(over >> 4))) & 0xf0f0f;
  return (c | c >> 12) & 4095;
}

/* Round caps overlap at knots, including on sharp turns. Blend the
 * outer half-pixel for continuous edges at very shallow angles. */
static void stroke(struct Line* l, int first, int last){
  int stop = fx_min(last,l->last);
#ifndef HOST_BUILD
  if (l->kind == STROKE_LIGHT){
    beam(l,fx_max(first,l->first),stop,root);
    return;
  }
  if (!l->thin && l->r <= 56 && l->r+l->dr <= 56){
    cloth(l,fx_max(first,l->first),stop,root);
    return;
  }
#endif
  for (int y = fx_max(first,l->first); y < stop; ++y){
    int py = y*16+8-l->y;
    int left = l->left, right = l->right;
    if (l->pad){
      int centre = l->x+py*l->dx/l->dy;
      left = fx_max(left,(centre-l->pad) >> 4);
      right = fx_min(right,((centre+l->pad) >> 4)+1);
    }
    int px = left*16+8-l->x;
    int along = px*l->dx+py*l->dy, side = py*l->dx-px*l->dy;
    for (int x = left; x < right; ++x, along += l->dx*16, side -= l->dy*16){
      int a = along >> 10;
      int pos = a < 0 ? 0 : a > l->length ? l->length : a;
      int w = l->kind == STROKE_LIGHT ? l->r+(l->taper*pos >> 16) : l->r+l->dr*pos/l->length;
      int off = side >> 10;
      int dist = off < 0 ? -off : off;
      if (dist >= w+8) continue;
      if (a != pos){
        int past = a-pos;
        if (past < -w-8 || past > w+8) continue;
        int square = dist*dist+past*past;
        if (square >= (w+8)*(w+8)) continue;
        dist = square < 4096 ? root[square] : l->kind == STROKE_LIGHT ? root[square >> 4]*4 : near_root(square);
      }
      int i = y*VIEW_W+x;
      int d = l->near+(l->kind == STROKE_LIGHT ? l->slant*pos >> 8 : pos*l->dn/l->length);
      if (d < g_deep[i]) continue;
      int alpha = (w+8-dist);
      if (alpha > 16) alpha = 16;
      alpha = alpha*(16-l->thin) >> 4;
      if (l->kind == STROKE_LIGHT){
        g_pic[i] = glare(g_pic[i],l->lit,alpha*(w+8-dist)/(w+8));
      } else {
        int ink = off > w/4 ? l->dark : l->lit;
        g_pic[i] = alpha == 16 ? ink : mix_ink(g_pic[i],ink,alpha);
        if (alpha >= 8 && l->near != 65535) g_deep[i] = d;
      }
    }
  }
}

#define GRAIN_NEAR (12*256)          /* nearer than twelve metres a grain is left out */

/* Centres behind the near plane cannot cover the eye. A lamp may
 * stand just inside its lens, so let its near edge own the depth test. */
static void prepare_spot(struct Frame* f, struct Glow* g, int lamp){
  if (effects->spots == SPOTS || g->size <= 0 || g->thin >= 16) return;
  struct Vertex a;
  int x = g->x-eye[0], y = g->y-eye[1], z = g->z-eye[2];
  a.z = SEEN(6,x,y,z);
  if (a.z < Z_CLIP || (g->kind == GLOW_GRAIN && a.z < GRAIN_NEAR)) return;
  a.x = SEEN(0,x,y,z);
  a.y = SEEN(3,x,y,z);
  project_point(&f->cam,&a);
  /* A pickup at the near plane must never turn into a full-screen
   * flash, nor a splinter into a flat square. Bound only halo and grain,
   * leaving smoke at its true scale. Rings can still surround both wings
   * of a racing jet. */
  int limit = g->kind == GLOW_SPARK ? 6*16 : g->kind == GLOW_GRAIN ? 4*16 : g->kind == GLOW_ROUND ? 20*16 :
              g->kind == GLOW_RING ? 64*16 : MAX_RADIUS;
  int r = fx_clamp(g->size*f->cam.focal*16/a.z,8,limit);
  /* Large smoke bursts become transparent as the eye flies through
   * them. Limit work as well as coverage when many shells burst at once.
   * Depth here is in 256ths of a metre, radius in 16ths of a pixel. */
  int quota = 16;
  if (g->kind == GLOW_PUFF && g->size >= 1024 && a.z < 105*256){
    int metres = a.z >> 8;
    if (metres < 14) return;
    quota = metres < 70 ? 1+(metres-14)/19 : 3+(metres-70)*13/35;
    r = fx_min(r,(metres+10)*11);
  }
  struct Spot* t = effects->spot+effects->spots;
  t->left = fx_max(0,CENTRE(a.sx-r)); t->right = fx_min(VIEW_W,CENTRE(a.sx+r));
  t->first = fx_max(0,CENTRE(a.sy-r)); t->last = fx_min(VIEW_H,CENTRE(a.sy+r));
  if (t->left >= t->right || t->first >= t->last) return;
  ++effects->spots;
  t->x = a.sx; t->y = a.sy; t->radius = r;
  int depth = lamp ? DEEP_AT_1M*256/fx_max(Z_CLIP,a.z-g->size) : a.q >> 4;
  t->near = g->over ? 65535 : fx_min(65535,depth);
  t->kind = g->kind;
  t->thin = g->thin;
  t->colour = g->colour;
  t->stride = 1; t->quota = quota;
  if (t->kind == GLOW_PUFF){
    if (a.z < bird_depth || quota <= 8) t->stride = 2;
    if (quota <= 3) t->stride = 4;
    int sun = relief_sun(g->x,g->y,g->z);
    t->colour = dye(&f->hour,g->colour,sun*3 >> 2);
    t->shade = dye(&f->hour,g->colour,sun >> 2);
  }
  if (t->kind == GLOW_ROUND || t->kind == GLOW_RING) t->shade = (t->colour | t->colour << 12) & 0xf0f0f;
  int at = t->first >> 4;
  t->link = NULL;
  if (effects->spot_head[at]) effects->spot_tail[at]->link = t;
  else effects->spot_head[at] = t;
  effects->spot_tail[at] = t;
  if (t->last > effects->spot_most[at]) effects->spot_most[at] = t->last;
}

/* Rotate every lit attachment through the same two poses as its skin. */
static void lamps(struct Frame* f, struct FigureDraw* d){
  struct FigHeader* h = figure_file(d->fig);
  if (!h || !h->nlamp || (unsigned)d->pose >= (unsigned)h->nframe) return;
  struct FigLamp* bulb = (struct FigLamp*)((char*)h+h->at_lamps);
  struct FigSpot* a = (struct FigSpot*)((char*)h+h->at_tags)+d->pose*h->ntag;
  struct FigSpot* b = (unsigned)d->pose2 < (unsigned)h->nframe ? a+(d->pose2-d->pose)*h->ntag : a;
  for (int i = 0; i < h->nlamp; ++i){
    if (!(d->lamps & (1u << i))) continue;
    int x = a[i].x+((b[i].x-a[i].x)*d->mix >> 8);
    int y = a[i].y+((b[i].y-a[i].y)*d->mix >> 8);
    int z = a[i].z+((b[i].z-a[i].z)*d->mix >> 8);
    int offset[3];
    for (int k = 0; k < 3; ++k)
      offset[k] = ((x*d->ahead[k]-y*d->right[k]+z*d->up[k]) >> 14)*d->scale;
    struct Glow g;
    g.x = d->x+offset[0]; g.y = d->y+offset[1]; g.z = d->z+offset[2];
    g.kind = GLOW_ROUND; g.over = 0; g.thin = 0;
    g.size = bulb[i].size*d->scale >> 8; g.colour = bulb[i].colour;
    prepare_spot(f,&g,1);
  }
}

/* Project each effect once, with lamp room independent of gameplay slots. */
void glow_prepare(struct Frame* f){
  effects->lines = effects->spots = 0;
  for (int i = 0; i < BANDS; ++i){
    effects->line_head[i] = NULL;
    effects->spot_head[i] = NULL;
    effects->line_most[i] = effects->spot_most[i] = 0;
  }
  look(&f->cam);
  bird_depth = 0;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = f->figure+i;
    if (d->fig != FIG_BIRD) continue;
    struct Vertex a;
    eye_point(&f->cam,&a,d->x,d->y,d->z);
    bird_depth = a.z;
    break;
  }
  for (int i = 0; i < f->strokes; ++i)
    if (f->stroke[i].thin < 16) prepare_line(f,f->stroke+i);
  for (int i = 0; i < f->glows; ++i) prepare_spot(f,f->glow+i,0);
  for (int i = 0; i < f->figures; ++i)
    if (f->figure[i].lamps) lamps(f,f->figure+i);
}

/* A round light or a ring, row by row, only as far as its circle goes. */
static void round_light(struct Spot* s, int first, int last){
  int inv = 65536/s->radius;
  for (int y = first; y < last; ++y){
    int dy = (y*16+8-s->y)*inv >> 10;
    int rest = 4095-dy*dy;
    if (rest < 0) continue;
    int half = root[rest]*s->radius+64 >> 6;
    int left = fx_max(s->left,CENTRE(s->x-half)), right = fx_min(s->right,CENTRE(s->x+half));
    int dx = (left*16+8-s->x)*inv;
    for (int x = left; x < right; ++x, dx += inv*16){
      int i = y*VIEW_W+x;
      if (g_deep[i] > s->near) continue;
      int u = dx >> 10;
      int k = (u*u+dy*dy) >> 6;
      if (k >= 64) continue;
      int alpha = s->kind == GLOW_RING ? ring[k] : fall[k];
      if (alpha) g_pic[i] = glare(g_pic[i],s->shade,alpha);
    }
  }
}

/* Dither coverage at the rim of a puff. A covered pixel keeps its
 * depth, so another cloud behind it cannot shine through that grain. */
static void disc(struct Spot* s, int first, int last){
  int stop = fx_min(last,s->last);
  first = fx_max(first,s->first);
  if ((s->kind == GLOW_ROUND && s->radius > 12) || s->kind == GLOW_RING){
#ifndef HOST_BUILD
    halo(s,first,stop,s->kind == GLOW_RING ? ring : fall,root);
#else
    round_light(s,first,stop);
#endif
    return;
  }
  int inv = 65536/s->radius;
  for (int y = first; y < stop; ++y){
    int dy = (y*16+8-s->y)*inv >> 10;
    /* All near bursts share the same 4x4 coverage mask. Even a stack of
     * puffs can cover only three of sixteen cells out to seventy metres.
     * Within that set the individual clouds have independent edge noise. */
    int step = s->stride;
    if (step == 4 && (y&3) >= s->quota) continue;
    int left = s->left+((y-s->left) & (step-1));
    int dx = (left*16+8-s->x)*inv;
    int i = y*VIEW_W+left;
    for (int x = left; x < s->right; x += step, i += step, dx += inv*16*step){
      if (g_deep[i] > s->near) continue;
      int col = s->colour;
      if (s->kind == GLOW_GRAIN){
        /* From five pixels on a splinter, no square: leaning to one side or the other, and lit from the left. */
        if (s->radius > 38){
          int u = dx >> 10, lean = (s->x ^ s->y) & 32 ? dy >> 1 : -(dy >> 1);
          if (fx_abs(u+lean)+fx_abs(dy)*3/4 > 54) continue;
          if (u+lean > 6) col = col >> 1 & 0x777;
        }
        g_pic[i] = col;
        g_deep[i] = s->near;
        continue;
      }
      if (s->kind != GLOW_PUFF){ g_pic[i] = light_add(g_pic[i],col); continue; }
      int u = dx >> 10;
      int k = (u*u+dy*dy) >> 6;
      if (k >= 64) continue;
      if (step != 4 && s->quota < 16 && grain[(y&3)*4+(x&3)] >= s->quota) continue;
      int chance = (16-s->thin)*(64-k) >> 5;
      int noise = grain[((y & 3)*4+((x/step) & 3)) ^ ((s->x >> 4) & 15)];
      if (noise >= chance) continue;
      int light = fx_clamp(10-(dy >> 3)-(k >> 4)+(noise & 3),1,16);
      g_pic[i] = mix_ink(s->shade,col,light);
      g_deep[i] = s->near;
    }
  }
}

/* Every hand follows only what begins in its rows or above and may
 * reach down to them. */
void glow_draw(int first, int last){
  for (int b = 0; b*16 < last; ++b){
    if (effects->line_most[b] <= first) continue;
    for (struct Line* l = effects->line_head[b]; l; l = l->link)
      if (l->last > first && l->first < last) stroke(l,first,last);
  }
  for (int b = 0; b*16 < last; ++b){
    if (effects->spot_most[b] <= first) continue;
    for (struct Spot* s = effects->spot_head[b]; s; s = s->link)
      if (s->last > first && s->first < last) disc(s,first,last);
  }
}
