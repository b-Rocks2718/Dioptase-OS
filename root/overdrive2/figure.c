/* Figures use the same depth, clipping and lighting rules as the road.
 * The model looks along +x with +y to the left. Its three world axes can
 * therefore follow a bank or a loop without a special case for the roof.
 * Each process keeps its own pose scratch and recoloured palette. */
#include "span.h"
#include "facet.h"
#include "plat.h"
#include "figure.h"
#include "figure_normals.h"

#define FIGURES_MAX 96
static struct FigHeader* files[FIGURES_MAX];
static struct Picture skins[FIGURES_MAX];
static int road_lights;
static int name_at[FIGURES_MAX];
static unsigned char patch[4096];
static struct Picture shadow;

static int desk_set(void);

/* Index the generated names and make a soft elliptical shadow once. */
int figures_load(void){
  if (FIG_COUNT > FIGURES_MAX || desk_set()) return -1;
  int pos = 0;
  for (int i = 0; i < FIG_COUNT; ++i){
    name_at[i] = pos;
    while (figure_names[pos]) ++pos;
    ++pos;
  }
  shadow.level[0] = patch;
  shadow.log2 = 6;
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x){
      int r = (x-32)*(x-32)+(y-32)*(y-32);
      patch[y*64+x] = fx_clamp((1024-r)/64,0,9);
    }
  return 0;
}

/* Skin mipmaps and poses remain in the read-only file. */
struct FigHeader* figure_file(int fig){
  if ((unsigned)fig >= FIG_COUNT || fig >= FIGURES_MAX) return NULL;
  if (files[fig]) return files[fig];
  char path[64];
  char* name = figure_names+name_at[fig];
  char* prefix = "/overdrive2/data/";
  int n = 0;
  while (*prefix) path[n++] = *prefix++;
  while (*name && n < 58) path[n++] = *name++;
  path[n++] = '.'; path[n++] = 'f'; path[n++] = 'i'; path[n++] = 'g'; path[n] = 0;
  int bytes = 0;
  struct FigHeader* h = (struct FigHeader*)plat_map_file(path,&bytes);
  if (!h || bytes < (int)sizeof(struct FigHeader) || h->magic != FIG_MAGIC || h->version != FIG_VERSION ||
      h->bytes != bytes || (unsigned)h->nvert > FIG_VERTS || (unsigned)h->ntri > FIG_TRIS ||
      (unsigned)h->nlamp > 32 || h->nlamp > h->ntag || (unsigned)h->paint_first + (unsigned)h->paint_count > 256){
    int args[2];
    args[0] = (int)path;
    args[1] = bytes;
    plat_log("overdrive2: expected a version 1 figure in %s, got %d bytes or invalid tables\n",args);
    return NULL;
  }
  files[fig] = h;
  picture_at(&skins[fig],(unsigned char*)h+h->at_skin,h->skin_log2,0);
  return h;
}

#ifndef HOST_BUILD
/* Never open a new model just to read ahead. Poses in an existing file
 * may extend well beyond the header page that figure_file has read. */
int figure_warm(void){
  static int offset[FIGURES_MAX];
  for (int i = 0; i < FIG_COUNT; ++i){
    if (!files[i] || offset[i] + PICTURE_PAGE >= files[i]->bytes) continue;
    offset[i] += PICTURE_PAGE;
    volatile unsigned char* file = (volatile unsigned char*)files[i];
    file[offset[i]];
    return 1;
  }
  return 0;
}
#endif

/* An animation is a range of baked poses. */
struct FigAnim* figure_anim(int fig, int anim){
  struct FigHeader* h = figure_file(fig);
  if (!h || (unsigned)anim >= (unsigned)h->nanim) return NULL;
  return (struct FigAnim*)((char*)h+h->at_anims)+anim;
}

/* Missing attachments have zero direction, distinguishable from any tag. */
void figure_spot(int fig, int pose, int tag, int* at, int* dir){
  struct FigHeader* h = figure_file(fig);
  for (int i = 0; i < 3; ++i) at[i] = dir[i] = 0;
  if (!h || (unsigned)tag >= (unsigned)h->ntag || (unsigned)pose >= (unsigned)h->nframe) return;
  struct FigSpot* s = (struct FigSpot*)((char*)h+h->at_tags)+pose*h->ntag+tag;
  at[0] = s->x; at[1] = s->y; at[2] = s->z;
  dir[0] = s->dx; dir[1] = s->dy; dir[2] = s->dz;
}

/* Model units to world displacement in 16.16 metres, including scale. */
#define OFFSET(d,i,x,y,z) (((d->ahead[i]*(x)-d->right[i]*(y)+d->up[i]*(z)) >> 6)*d->scale >> 8)

/* Traffic still has to signal turns and braking in the midday sun. */
static int lens_level(int kind){
  return kind == LAMP_BRAKE || kind == LAMP_BLINK ? 16 : lamp_level;
}

/* Resolve the moving lamp tags before drawing the road reflections. */
void figure_lights(struct Frame* f){
  road_lights = light_count;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = f->figure+i;
    if (!d->lamps || d->look == LOOK_NEAR) continue;
    struct FigHeader* h = figure_file(d->fig);
    if (!h || (unsigned)d->pose >= (unsigned)h->nframe) continue;
    struct FigLamp* lamp = (struct FigLamp*)((char*)h+h->at_lamps);
    struct FigSpot* tags = (struct FigSpot*)((char*)h+h->at_tags);
    for (int k = 0; k < h->nlamp; ++k){
      if (!(d->lamps & (1u << k))) continue;
      int level = lens_level(lamp[k].kind);
      if (!level) continue;
      int colour = lamp[k].colour;
      colour = (((colour & 0xf0f)*level >> 4) & 0xf0f) | (((colour & 0xf0)*level >> 4) & 0xf0);
      struct FigSpot* a = tags+d->pose*h->ntag+k;
      struct FigSpot* b = d->mix && (unsigned)d->pose2 < (unsigned)h->nframe ? tags+d->pose2*h->ntag+k : a;
      int x = a->x+((b->x-a->x)*d->mix >> 8);
      int y = a->y+((b->y-a->y)*d->mix >> 8);
      int z = a->z+((b->z-a->z)*d->mix >> 8);
      light_put(d->x+OFFSET(d,0,x,y,z),d->y+OFFSET(d,1,x,y,z),d->z+OFFSET(d,2,x,y,z),
        lamp[k].size*d->scale >> 8,colour,lamp[k].mirrors);
    }
  }
}

/* The faces of a figure and the corners that they need: as made, or welded
 * together for a distance. Every process makes its own when it first needs
 * them and keeps them. */
struct Shape {
  int faces;                         /* negative: there is no such shape */
  int corners;
  struct FigTri* tri;                /* its corners count within `corner` */
  short* corner;                     /* numbers in a pose, or NULL: all in order */
};
#define ON_TOP 0x4000                /* a corner of a lens, which the welded body must not swallow */
/* Up to this radius in pixels the cells of a degree are not seen: they are
 * an eighth, a quarter and a half of the radius wide. */
#define WELDS 3
static int blurred[WELDS] = {16,8,4};
static struct Shape shapes[FIGURES_MAX][WELDS];

/* The visible faces of the nearer figures and their projected corners, each worked out once by whoever claims it before
 * the bands are drawn, and immutable until every band is finished. A slot contains no pointers into a process's private
 * file maps. */
#define POSES 16
#define POSE_BANDS 8
struct CarPose {
  int ready;
  int count[POSE_BANDS];
  short list[POSE_BANDS][FIG_TRIS];  /* solid faces first, then glass */
  unsigned palette[256];
  struct Pane pane[FIG_TRIS];
  struct Vertex point[FIG_VERTS];
};
static struct CarPose* poses;

/* Private memory of a process that is too large to lie beside its code. */
#define GRID 16384
struct Desk {
  struct CarPose own;                /* for whoever draws alone */
  struct Vertex gleaming[FIG_VERTS]; /* the corners which shine, in the light of this band's lamps */
  unsigned gleams[FIG_VERTS];        /* for which figure, a value of serial */
  /* For welded(). */
  short grid[GRID];
  short rep[FIG_VERTS];
  short lens[FIG_VERTS];             /* the same corner for a lens, or -1 */
  struct FigTri tri[FIG_TRIS];
  unsigned list[FIG_VERTS];
};
static struct Desk* desk;
/* Every process needs one of its own, before its first figure. 0, or -1. */
static int desk_set(void){
  if (!desk) desk = (struct Desk*)plat_alloc(sizeof(struct Desk));
  return desk ? 0 : -1;
}

/* Called by the parent in user mode before the crew forks. The direct
 * path needs no shared state and uses private scratch for every model. */
int figure_pool(void){
  poses = (struct CarPose*)plat_shared_pages(POSES*sizeof(struct CarPose));
  return poses ? 0 : -1;
}
static int prepared;                 /* this process draws a picture whose poses have been worked out */

void figures_prepared(int are){ prepared = are; }
/* The same for whoever else reads what the crew's preparation has left. */
int bands_prepared(void){ return prepared; }

/* Whether a figure does not have the colours of its file. */
static int painted(struct FigHeader* h, struct FigureDraw* d){
  return (d->paint >= 0 && h->paint_count) || d->look == LOOK_TINTED || d->look == LOOK_GHOST;
}

/* Preserve the value of paint swatches and their emissive bits. Other
 * colours, including glass and tyres, stay independent of the paint. */
static void repaint(unsigned* palette, struct FigHeader* h, struct FigureDraw* d){
  unsigned* from = skins[d->fig].palette;
  for (int i = 0; i < 256; ++i){
    unsigned w = from[i];
    int value = fx_max(w >> 1 & 31,fx_max(w >> 11 & 31,w >> 21 & 31));
    unsigned out = w & 0x7c1f07c0;
    for (int j = 0; j < 3; ++j){
      int c = (w >> (1+j*10)) & 31;
      if (d->paint >= 0 && i >= h->paint_first && i < h->paint_first+h->paint_count)
        c = value*((d->paint >> (4*j)) & 15)/15;
      if (d->look == LOOK_TINTED || d->look == LOOK_GHOST)
        c += ((((d->tint >> (4*j)) & 15)*2-c)*d->much) >> 8;
      out |= (unsigned)c << (1+j*10);
    }
    palette[i] = out;
  }
}

/* Draw the patch in the plane of the axles. A depth test in span.c
 * rejects pixels in the air and on other levels of a bridge. */
static void shade_ground(struct FigureDraw* d, struct FigHeader* h){
  struct Vertex v[4];
  struct Face f;
  for (int i = 0; i < 4; ++i){
    int x = (i == 1 || i == 2 ? 1 : -1)*h->reach;
    int y = (i < 2 ? 1 : -1)*h->radius*5/4;
    eye_point(v+i,d->x+OFFSET(d,0,x,y,0),d->y+OFFSET(d,1,x,y,0),d->z+OFFSET(d,2,x,y,0));
    project_point(v+i);
    v[i].r = v[i].g = v[i].b = 0;
    f.corner[i] = i;
    f.u[i] = y > 0 ? 0 : 63*32;
    f.v[i] = x > 0 ? 0 : 63*32;
  }
  f.flags = CAST_SHADOW | FACE_BOTH;
  paint_face(v,&f,&shadow);
}

/* Lamp halfway vectors in model space. Per-normal results are cached
 * lazily because most cars use only a small part of the direction table. */
struct Highlight {
  int x; int y; int z;
  int colour; int power;
};
static struct Highlight spec[2];
static struct Tint reflected[FIG_NORMAL_COUNT];
static unsigned stamp[FIG_NORMAL_COUNT];
static unsigned serial;

/* Normalize a world vector expressed in road units, with room for a sum. */
static void direction(int* v){
  int len = fx_max(1,fx_hypot3(v[0],v[1],v[2]));
  for (int k = 0; k < 3; ++k) v[k] = fx_muldiv(v[k],DIR_ONE,len);
}

#define DOT(v,a) (((v)[0]*(a)[0]+(v)[1]*(a)[1]+(v)[2]*(a)[2]) >> 14)

/* Ignore the car's own lenses when choosing the closest moving highlights. */
static void highlights(struct FigureDraw* d, int lamps){
  int best[2];
  int which[2];
  best[0] = best[1] = 32*32*256;
  which[0] = which[1] = -1;
  for (int i = 0; i < lamps; ++i){
    struct Glow* g = lights+i;
    int x = (g->x-d->x) >> 12;
    int y = (g->y-d->y) >> 12;
    int z = (g->z-d->z) >> 12;
    if (fx_abs(x) > 512 || fx_abs(y) > 512 || fx_abs(z) > 512) continue;
    int dist = x*x+y*y+z*z;
    if (dist >= best[1]) continue;
    int k = dist < best[0] ? 0 : 1;
    if (!k){ best[1] = best[0]; which[1] = which[0]; }
    best[k] = dist;
    which[k] = i;
  }
  int view[3];
  view[0] = TO_UNITS(drawing->cam.x-d->x);
  view[1] = TO_UNITS(drawing->cam.y-d->y);
  view[2] = TO_UNITS(drawing->cam.z-d->z);
  direction(view);
  for (int i = 0; i < 2; ++i){
    struct Highlight* l = spec+i;
    l->power = 0;
    if (which[i] < 0) continue;
    struct Glow* g = lights+which[i];
    int v[3];
    v[0] = TO_UNITS(g->x-d->x);
    v[1] = TO_UNITS(g->y-d->y);
    v[2] = TO_UNITS(g->z-d->z);
    direction(v);
    for (int k = 0; k < 3; ++k) v[k] += view[k];
    direction(v);
    l->x = DOT(v,d->ahead);
    l->y = -DOT(v,d->right);
    l->z = DOT(v,d->up);
    l->colour = g->colour;
    l->power = 256-(best[i] >> 10);
  }
  ++serial;
}

/* The sky catches upper panels. A narrow power lobe slides across
 * smooth normals as the eye or one of the nearest light sources moves. */
static void highlight(struct Vertex* p, int index, struct FigureDraw* d){
  struct Tint* h = reflected+index;
  if (stamp[index] != serial){
    stamp[index] = serial;
    short* n = fig_normal[index];
    int up = fx_max(0,(n[0]*d->ahead[2]-n[1]*d->right[2]+n[2]*d->up[2]) >> 14);
    unsigned sky = drawing->hour.sky_middle;
    int r = ((sky >> 16) & 255)*up >> 15;
    int g = ((sky >> 8) & 255)*up >> 15;
    int b = (sky & 255)*up >> 15;
    for (int i = 0; i < 2; ++i){
      struct Highlight* l = spec+i;
      if (!l->power) continue;
      int a = (n[0]*l->x+n[1]*l->y+n[2]*l->z) >> 14;
      if (a < 10000) continue;
      for (int j = 0; j < 4; ++j) a = a*a >> 14;
      int k = a*l->power >> 17;
      r += k*(l->colour & 15);
      g += k*(l->colour >> 4 & 15);
      b += k*(l->colour >> 8 & 15);
    }
    h->r = r*d->shine >> 8;
    h->g = g*d->shine >> 8;
    h->b = b*d->shine >> 8;
  }
  p->r = fx_min(495,p->r+h->r);
  p->g = fx_min(495,p->g+h->g);
  p->b = fx_min(495,p->b+h->b);
}

/* How the corners of a pose get into the picture. */
struct Moves {
  int mat[9];                        /* packed coordinates to right, down and ahead in 1/65536 units */
  int org[3];
  int focal;                         /* sixteenths of a pixel */
  unsigned* a;                       /* corners of the pose, */
  unsigned* b;                       /* and of another one that is mixed in, or NULL */
  int mix;
  short* corner;                     /* which corners, or NULL: all in order */
  unsigned char* normals;
  struct Tint* lamp;                 /* the light that falls on the whole figure */
  short* way;                        /* fig_normal, for the assembly */
};
#ifndef HOST_BUILD
/* What corners() does, in facet.s. */
void figure_corners(struct Vertex* out, int n, struct Moves* m);
#else
static void corners(struct Vertex* p, int n, struct Moves* m){
  for (int k = 0; k < n; ++k, ++p){
    int i = m->corner ? m->corner[k] & 0x3fff : k;
    unsigned w = m->a[i];
    int x = w & 1023;
    int y = w >> 10 & 1023;
    int z = w >> 20;
    if (m->b){
      w = m->b[i];
      x += ((int)(w & 1023)-x)*m->mix >> 8;
      y += ((int)(w >> 10 & 1023)-y)*m->mix >> 8;
      z += ((int)(w >> 20)-z)*m->mix >> 8;
    }
    p->x = (m->org[0]+((m->mat[0]*x+m->mat[1]*y+m->mat[2]*z) >> 8)) >> 8;
    p->y = (m->org[1]+((m->mat[3]*x+m->mat[4]*y+m->mat[5]*z) >> 8)) >> 8;
    p->z = (m->org[2]+((m->mat[6]*x+m->mat[7]*y+m->mat[8]*z) >> 8)) >> 8;
    project_point(p);
    if (m->corner && (m->corner[k] & ON_TOP)) p->q += p->q >> 5;
    int scale = 204+(fig_normal[m->normals[i]][2] >> 8);
    p->r = fx_min(495,m->lamp->r*scale >> 8);
    p->g = fx_min(495,m->lamp->g*scale >> 8);
    p->b = fx_min(495,m->lamp->b*scale >> 8);
  }
}
#endif

/* Bake the camera and model axes into one matrix. One pose interpolation
 * then supplies a projected corner for every triangle that shares it. */
static void transform(struct FigureDraw* d, struct FigHeader* h, unsigned char* normals, struct Shape* shape, struct Vertex* vertex){
  unsigned* a = (unsigned*)((char*)h+h->at_frames)+d->pose*h->nvert;
  unsigned* b = d->mix && (unsigned)d->pose2 < (unsigned)h->nframe ?
    (unsigned*)((char*)h+h->at_frames)+d->pose2*h->nvert : a;
  struct Vertex o;
  eye_point(&o,d->x,d->y,d->z);
  int mat[9];
  int org[3];
  int step = FXMUL(h->step,d->scale*256);
  for (int i = 0; i < 3; ++i){
    short* axis = i == 0 ? drawing->cam.right : i == 1 ? drawing->cam.up : drawing->cam.ahead;
    int sign = i == 1 ? -1 : 1;
    int* row = mat+i*3;
    row[0] = sign*DOT(axis,d->ahead);
    row[1] = -sign*DOT(axis,d->right);
    row[2] = sign*DOT(axis,d->up);
    org[i] = (i == 0 ? o.x : i == 1 ? o.y : o.z)*256 + DOT(row,h->org)*d->scale;
    for (int j = 0; j < 3; ++j) row[j] = FXMUL(row[j]*4,step);
  }
  struct Moves m;
  m.a = a;
  m.b = d->mix ? b : NULL;
  m.corner = shape->corner;
  m.normals = normals;
  m.mix = d->mix;
  m.lamp = &d->light;
  m.way = fig_normal[0];
  for (int i = 0; i < 9; ++i) m.mat[i] = mat[i];
  for (int i = 0; i < 3; ++i) m.org[i] = org[i];
  m.focal = drawing->cam.focal*16;
#ifndef HOST_BUILD
  figure_corners(vertex,shape->corners,&m);
#else
  corners(vertex,shape->corners,&m);
#endif
}

/* A distant vehicle needs the outline of its roof, deck and bumpers.
 * These profiles follow the model dimensions in 1/256 m. The lamp tags
 * still come from the animated model, including brakes and indicators. */
struct Profile {
  int rear; int nose; int half;
  int belt; int roof; int back; int front; int paint;
};
static struct Profile profiles[16] = {
  {-548,558,240,202,305,-218,14,0x23a},     /* Seven */
  {-565,585,236,197,312,-192,22,0xbbb},    /* Odette */
  {-574,565,230,231,384,-496,58,0x565},    /* estate */
  {-578,558,241,290,501,-554,313,0x888},   /* van */
  {-450,465,212,220,356,-312,36,0x755},    /* hatch */
  {-563,559,230,221,354,-200,41,0x546},    /* saloon */
  {-580,578,245,235,420,-72,112,0x458},    /* pickup */
  {-1092,1092,303,392,697,-1086,1086,0x775}, /* bus */
  {-550,530,232,247,445,113,353,0x975},    /* milk float */
  {-559,559,230,221,354,-200,41,0x28b},    /* taxi */
  {-592,585,240,215,350,-230,50,0x853},    /* Bram */
  {-285,270,70,200,350,-120,60,0x4a4},     /* Pim */
  {-436,430,220,235,400,-330,60,0x3ce},    /* Veit */
  {-610,600,250,220,370,-60,240,0x773},    /* Sal */
  {-790,790,300,330,820,60,560,0x26d},     /* Haul */
  {-548,558,240,202,305,-218,14,0x23a}     /* the other Seven */
};

/* Which of the profiles belongs to a figure, or -1: it is always drawn whole.
 * So is Pim's motorbike: a box of panels looks like anything but that, and
 * it is so short that it would be one from a few metres on. */
static int profile_of(int fig){
  if (fig <= FIG_TAXI) return fig;
  return fig == FIG_BRAM ? 10 : fig == FIG_VEIT ? 12 : fig == FIG_SAL ? 13 : fig == FIG_HAUL ? 14 : fig == FIG_TWIN ? 15 : -1;
}

/* From this distance on a shell of panels stands for a car (distant), nearer
 * a figure with fewer faces, and our own car is always whole. */
#define SHELL_M 80
static int far_away(struct FigureDraw* d, int z, int traffic){
  return traffic && profile_of(d->fig) >= 0 && d->scale == 256 && d->look == LOOK_PLAIN && z >= SHELL_M*UNITS_PER_M;
}

int figure_jobs(struct Frame* f){ return fx_min(f->figures,POSES); }

/* Private memory for shapes, side by side. It is never given back. */
#define STORE 65536
static void* store(int bytes){
  static char* at;
  static int left;
  bytes = (bytes+3) & ~3;
  if (bytes > left){
    at = (char*)plat_alloc(STORE);
    left = at ? STORE : 0;
    if (!at || bytes > left) return NULL;
  }
  void* p = at;
  at += bytes;
  left -= bytes;
  return p;
}

/* Whether three corners of the first pose, given one way and another, look
 * to the same side. */
static int same_side(unsigned* a, int* p, int* q){
  int n[6], e[6];
  for (int k = 0; k < 6; k += 3){
    int* c = k ? q : p;
    unsigned o = a[c[0]], u = a[c[1]], v = a[c[2]];
    e[0] = (int)(u & 1023)-(int)(o & 1023); e[3] = (int)(v & 1023)-(int)(o & 1023);
    e[1] = (int)(u >> 10 & 1023)-(int)(o >> 10 & 1023); e[4] = (int)(v >> 10 & 1023)-(int)(o >> 10 & 1023);
    e[2] = (int)(u >> 20)-(int)(o >> 20); e[5] = (int)(v >> 20)-(int)(o >> 20);
    n[k] = (e[1]*e[5]-e[2]*e[4]) >> 10;
    n[k+1] = (e[2]*e[3]-e[0]*e[5]) >> 10;
    n[k+2] = (e[0]*e[4]-e[1]*e[3]) >> 10;
  }
  return n[0]*n[3]+n[1]*n[4]+n[2]*n[5] > 0;
}

/* Far away several hundred corners project onto the same few pixels. Weld
 * those of the first pose that share a cell of the packed cube, 64, 128 or
 * 256 steps wide, onto that of them which is farthest from the middle, so
 * that the outline stays. It is a real corner: movement, paint, texels and
 * shading still follow the figure. A face that has turned over is seen
 * from both sides. Lenses stay as they are, a little in front, as one has
 * to see others brake. A degree that hardly saves anything does not exist. */
static struct Shape* welded(struct FigHeader* h, int fig, int degree){
  short* grid = desk->grid;
  short* rep = desk->rep;
  short* lens = desk->lens;
  struct FigTri* tri = desk->tri;
  unsigned* list = desk->list;
  struct Shape* s = &shapes[fig][degree];
  if (s->faces) return s->faces < 0 ? NULL : s;
  s->faces = -1;
  unsigned* a = (unsigned*)((char*)h+h->at_frames);
  fill_words((unsigned*)grid,0,GRID/2);
  int cell = 6+degree;
  int least[3], most[3];
  for (int j = 0; j < 3; ++j){ least[j] = 4096; most[j] = 0; }
  for (int i = 0; i < h->nvert; ++i)
    for (int j = 0; j < 3; ++j){
      int p = a[i] >> (10*j) & (j == 2 ? 4095 : 1023);
      if (p < least[j]) least[j] = p;
      if (p > most[j]) most[j] = p;
    }
  int count = 0;
  for (int i = 0; i < h->nvert; ++i){
    int at = 0, far = 0;
    for (int j = 0; j < 3; ++j){
      int p = a[i] >> (10*j) & (j == 2 ? 4095 : 1023);
      at = at << (j == 2 ? 6 : 4) | p >> cell;
      far += fx_abs(p*2-least[j]-most[j]);
    }
    int k = grid[at];
    if (!k){
      grid[at] = k = ++count;
      list[k-1] = 0;
    }
    /* The distance waits above the number until all have been seen. */
    if (far >= (int)(list[k-1] >> 16)) list[k-1] = far << 16 | i;
    rep[i] = k-1;
    lens[i] = -1;
  }
  struct FigTri* t = (struct FigTri*)((char*)h+h->at_tris);
  int n = 0;
  for (int i = 0; i < h->ntri; ++i, ++t){
    int x = rep[t->a], y = rep[t->b], z = rep[t->c];
    if (t->lamp){
      int c[3];
      c[0] = t->a; c[1] = t->b; c[2] = t->c;
      for (int k = 0; k < 3; ++k) if (lens[c[k]] < 0){
        if (count == FIG_VERTS) return NULL;
        list[count] = c[k] | ON_TOP;
        lens[c[k]] = count++;
      }
      x = lens[t->a]; y = lens[t->b]; z = lens[t->c];
    }
    if (x == y || x == z || y == z) continue;
    int was[3], is[3];
    was[0] = t->a; was[1] = t->b; was[2] = t->c;
    is[0] = list[x] & 0x3fff; is[1] = list[y] & 0x3fff; is[2] = list[z] & 0x3fff;
    tri[n] = *t;
    tri[n].a = x; tri[n].b = y; tri[n].c = z;
    if (!same_side(a,was,is)) tri[n].flags |= TRI_BOTH;
    ++n;
  }
  if (n < 8 || n*5 > h->ntri*4) return NULL;
  s->tri = (struct FigTri*)store(n*sizeof(struct FigTri)+count*2);
  if (!s->tri) return NULL;
  s->corner = (short*)(s->tri+n);
  for (int i = 0; i < n; ++i) s->tri[i] = tri[i];
  for (int i = 0; i < count; ++i) s->corner[i] = list[i] & 65535;
  s->corners = count;
  s->faces = n;
  return s;
}

/* Corners, colours and visible faces of a figure, for `hands` bands between
 * `edges`. Its shape is as made if `whole`. */
static void work_out(struct FigureDraw* d, struct FigHeader* h, struct CarPose* pose, int z, int whole, int hands, int* edges){
  struct Shape made;
  struct Shape* shape = &made;
  made.faces = h->ntri; made.corners = h->nvert; made.corner = NULL;
  made.tri = (struct FigTri*)((char*)h+h->at_tris);
  if (!whole){
    /* The coarsest that is fine enough, or the next one to it that exists. */
    int radius = h->reach*d->scale/256*drawing->cam.focal/fx_max(z,1);
    if (g_effort <= 3) radius = radius*5/8;   /* where time is short the coarser ones come sooner */
    for (int k = WELDS-1; k >= 0; --k) if (radius < blurred[k]){
      struct Shape* s = welded(h,d->fig,k);
      if (s){ shape = s; break; }
    }
  }
  if (painted(h,d)) repaint(pose->palette,h,d);
  unsigned char* normals = (unsigned char*)h+h->at_normals+d->pose*((h->nvert+3) & ~3);
  transform(d,h,normals,shape,pose->point);
  for (int t = 0; t < hands; ++t) pose->count[t] = 0;
  unsigned mask = d->parts;
  if (!(mask & FIG_PARTS_EXPLICIT)) mask |= h->default_parts;
  struct Vertex* vertex = pose->point;
  int n = 0;
  for (int pass = 0; pass <= 1; ++pass){
    struct FigTri* t = shape->tri;
    for (int i = 0; i < shape->faces; ++i, ++t){
      if (!!(t->flags & TRI_GLASS) != pass) continue;
      if (t->part && !(mask & (1u << (t->part-1)))) continue;
      struct Vertex* a = vertex+t->a;
      struct Vertex* b = vertex+t->b;
      struct Vertex* c = vertex+t->c;
      if (a->outside & b->outside & c->outside) continue;
      int lo = 0;
      int hi = VIEW_H;
      if (!((a->outside|b->outside|c->outside) & BEHIND)){
        int y = (a->sy+7) >> 4;
        lo = hi = y;
        y = (b->sy+7) >> 4;
        if (y < lo) lo = y; else hi = y;
        y = (c->sy+7) >> 4;
        if (y < lo) lo = y; else if (y > hi) hi = y;
        if (lo == hi) continue;
        y = (a->sx+7) >> 4;
        if (y == ((b->sx+7) >> 4) && y == ((c->sx+7) >> 4)) continue;
        if (!(t->flags & TRI_BOTH)){
          int ax = b->sx-a->sx;
          int ay = b->sy-a->sy;
          int bx = c->sx-a->sx;
          int by = c->sy-a->sy;
          if (BACK_FACE(ax,ay,bx,by)) continue;
        }
      }
      struct Pane* p = pose->pane+n;
      struct Face* f = &p->face;
      f->u[0] = t->ua*32; f->v[0] = t->va*32;
      f->u[1] = t->ub*32; f->v[1] = t->vb*32;
      f->u[2] = t->uc*32; f->v[2] = t->vc*32;
      int flags = t->flags & TRI_BOTH ? FACE_BOTH : 0;
      if (t->flags & TRI_CLEAR) flags |= FACE_CLEAR;
      if (pass || d->look == LOOK_GHOST) flags |= CAST_GLASS;
      if (t->lamp && (d->lamps & (1u << (t->lamp-1)))){
        struct FigLamp* bulbs = (struct FigLamp*)((char*)h+h->at_lamps);
        if (t->lamp <= h->nlamp && lens_level(bulbs[t->lamp-1].kind)) flags |= CAST_LENS;
      }
      f->flags = flags;
      p->corner[0] = t->a; p->corner[1] = t->b; p->corner[2] = t->c;
      p->shiny = (t->flags & TRI_SHINY) && d->shine;
      if (p->shiny){
        for (int k = 0; k < 3; ++k)
          p->normal[k] = normals[shape->corner ? shape->corner[p->corner[k]] & 0x3fff : p->corner[k]];
      }
      for (int k = 0; k < hands; ++k)
        if (lo < edges[k+1] && hi > edges[k]) pose->list[k][pose->count[k]++] = n;
      ++n;
    }
  }
}

/* Whoever claims a figure works it out for everybody. The writes,
 * including ready, precede the sequentially consistent count of finished
 * jobs in crew.c, and every reader has seen that complete before model().
 * A host strip runs the same calls in order. Our own car, the first of all
 * figures, keeps every face. */
void figure_prepare(struct Frame* f, int i, int hands, int* edges){
  struct CarPose* pose = poses+i;
  struct FigureDraw* d = f->figure+i;
  pose->ready = 0;
  if (d->look == LOOK_NEAR || !d->scale) return;
  struct FigHeader* h = figure_file(d->fig);
  if (!h || (unsigned)d->pose >= (unsigned)h->nframe) return;
  if (!draw_sees(d->x,d->y,d->z,(h->reach+h->height/2)*d->scale)) return;
  struct Vertex origin;
  eye_point(&origin,d->x,d->y,d->z);
  if (far_away(d,origin.z,i != 0)) return;
  work_out(d,h,pose,origin.z,i == 0,hands,edges);
  pose->ready = 1;
}

static int here;                     /* the band that this process draws */
void figure_band(int which){ here = which; }

/* Light the corners of a shining face with this band's lamps, each of them once. */
static void gleam(struct CarPose* pose, struct Pane* p, struct FigureDraw* d){
  for (int i = 0; i < 3; ++i){
    int k = p->corner[i];
    if (desk->gleams[k] == serial) continue;
    desk->gleams[k] = serial;
    struct Vertex* v = desk->gleaming+k;
    *v = pose->point[k];
    highlight(v,p->normal[i],d);
  }
}

/* Draw what has been worked out: an opaque shell and its interior first,
 * then the glass, which does not change the depth. */
static void model(struct FigureDraw* d, struct FigHeader* h, struct CarPose* pose, int which){
  struct Picture skin;
  skin = skins[d->fig];
  if (painted(h,d)) skin.palette = pose->palette;
  int n = pose->count[which];
  short* next = pose->list[which];
  if (d->shine){
    highlights(d,road_lights);
    for (int i = 0; i < n; ++i) if (pose->pane[next[i]].shiny) gleam(pose,pose->pane+next[i],d);
  }
  facet_panes(pose->pane,next,n,pose->point,desk->gleaming,&skin);
}

/* A small convex panel has at most two intersections on each raster
 * row. Store them at pixel centres and interpolate reciprocal depth,
 * preserving silhouettes where it crosses another vehicle or a wall. */
struct Border {
  int x;
  int q;
};
static struct Border sides[2][VIEW_H];

/* The caller has verified all four vertices are past the near plane. */
static void panel(struct Vertex* v, int i, int j, int k, int l, int colour){
  struct Vertex* p[4];
  p[0] = v+i; p[1] = v+j; p[2] = v+k; p[3] = v+l;
  if (p[0]->outside & p[1]->outside & p[2]->outside & p[3]->outside) return;
  int first = end_row;
  int last = top_row;
  for (int a = 0; a < 4; ++a){
    struct Vertex* start = p[a];
    struct Vertex* stop = p[(a+1)&3];
    int right = start->sy < stop->sy;
    if (!right){ struct Vertex* swap = start; start = stop; stop = swap; }
    int lo = (start->sy+7) >> 4;
    int hi = (stop->sy+7) >> 4;
    if (lo < top_row) lo = top_row;
    if (hi > end_row) hi = end_row;
    if (lo >= hi) continue;
    if (first > lo) first = lo;
    if (last < hi) last = hi;
    int dy = stop->sy-start->sy;
    struct Border* edge = sides[right];
    for (int y = lo; y < hi; ++y){
      int t = y*16+8-start->sy;
      edge[y].x = start->sx+(stop->sx-start->sx)*t/dy;
      edge[y].q = (start->q >> 4)+((stop->q-start->q) >> 4)*t/dy;
    }
  }
  for (int y = first; y < last; ++y){
    int left = sides[0][y].x;
    int right = sides[1][y].x;
    int x = (left+7) >> 4;
    int end = (right+7) >> 4;
    if (x < 0) x = 0;
    if (end > VIEW_W) end = VIEW_W;
    if (x >= end) continue;
    int delta = sides[1][y].q-sides[0][y].q;
    int step = delta*16/(right-left);
    int q = sides[0][y].q+delta*(x*16+8-left)/(right-left);
    int at = y*VIEW_W+x;
    for (; x < end; ++x, ++at){
      int depth = q >> 4;
      if (depth > g_deep[at]){
        g_deep[at] = depth;
        g_pic[at] = colour;
        ++g_count.pixels;
      }
      q += step;
    }
  }
}

/* Four corners in clockwise order seen from above. */
static void belt(struct FigureDraw* d, struct Vertex* v, int rear, int front, int w, int z){
  for (int i = 0; i < 4; ++i){
    int x = i == 1 || i == 2 ? front : rear;
    int y = i < 2 ? w : -w;
    eye_point(v+i,d->x+OFFSET(d,0,x,y,z),d->y+OFFSET(d,1,x,y,z),d->z+OFFSET(d,2,x,y,z));
    project_point(v+i);
  }
}

/* Limit this approximation to plain cars when their projected
 * half-length falls below 35 pixels. Keep the first car at that
 * threshold even when traffic starts using shells a little closer. */
static int distant(struct FigureDraw* d, struct FigHeader* h, int z, int traffic){
  if (!far_away(d,z,traffic)) return 0;
  struct Profile* p = profiles+profile_of(d->fig);
  struct Vertex v[28];
  int w = p->half;
  int back = fx_max(p->rear,p->back-145);
  int front = fx_min(p->nose,p->front+119);
  belt(d,v,p->rear+65,p->nose-65,w,8);
  belt(d,v+4,p->rear,p->nose,w,64);
  belt(d,v+8,p->rear,p->nose,w,p->belt);
  belt(d,v+12,back,front,w,p->belt);
  belt(d,v+16,p->back,p->front,w*4/5,p->roof);
  belt(d,v+20,p->rear,p->nose,w,p->belt-30);
  belt(d,v+24,p->rear,p->nose,w,95);
  int ink = d->paint < 0 ? p->paint : d->paint;
  int paint = fx_min(14,(ink&15)*d->light.r >> 8)
    | (fx_min(14,(ink>>4 & 15)*d->light.g >> 8) << 4)
    | (fx_min(14,(ink>>8 & 15)*d->light.b >> 8) << 8);
  unsigned short* tint = panel_haze(z);
  int roof = tint[light_add(paint,0x222)];
  int flank = tint[(((paint & 0xf0f)*3 >> 2) & 0xf0f) | (((paint & 0xf0)*3 >> 2) & 0xf0)];
  int bumper = tint[0x111];
  int glass = tint[0x433];
  int rear = d->fig <= FIG_ODETTE ? tint[0x211] : flank;
  paint = tint[paint];
  for (int i = 0; i < 4; ++i){
    int j = (i+1)&3;
    panel(v,i,j,j+4,i+4,bumper);
    panel(v,i+4,j+4,j+24,i+24,i & 1 ? paint : flank);
    panel(v,i+24,j+24,j+20,i+20,i & 1 ? rear : flank);
    panel(v,i+20,j+20,j+8,i+8,i & 1 ? paint : roof);
    panel(v,i+12,j+12,j+16,i+16,i & 1 ? glass : bumper);
  }
  panel(v,8,12,15,11,roof);
  panel(v,13,9,10,14,roof);
  panel(v,16,17,18,19,roof);
  /* The plate and the band of tail lenses occupy only a few pixels.
   * Place them just outside the transom so panel depth never hides them. */
  if (z < 40*UNITS_PER_M){
    struct Vertex tag[4];
    for (int i = 0; i < 4; ++i){
      int x = p->rear-8;
      int y = i < 2 ? -48 : 48;
      int up = i == 1 || i == 2 ? 72 : 100;
      eye_point(tag+i,d->x+OFFSET(d,0,x,y,up),d->y+OFFSET(d,1,x,y,up),d->z+OFFSET(d,2,x,y,up));
      project_point(tag+i);
    }
    panel(tag,0,1,2,3,tint[0x999]);
    struct FigLamp* lamps = (struct FigLamp*)((char*)h+h->at_lamps);
    struct FigSpot* tags = (struct FigSpot*)((char*)h+h->at_tags)+d->pose*h->ntag;
    for (int k = 0; k < h->nlamp; ++k){
      if (lamps[k].kind != (lamp_level ? LAMP_TAIL : LAMP_BRAKE)) continue;
      for (int i = 0; i < 4; ++i){
        int x = p->rear-7;
        int y = tags[k].y+(i < 2 ? -47 : 47);
        int up = tags[k].z+(i == 1 || i == 2 ? -22 : 22);
        eye_point(tag+i,d->x+OFFSET(d,0,x,y,up),d->y+OFFSET(d,1,x,y,up),d->z+OFFSET(d,2,x,y,up));
        project_point(tag+i);
      }
      panel(tag,0,1,2,3,tint[d->lamps & (1u << k) ? 0x11c : 0x004]);
    }
  }
  return 1;
}

/* Draw farther figures first so nearer windscreens include the traffic
 * behind them. What the crew's preparation has worked out is only painted here; everything else, and all of it without a
 * crew, is worked out first. */
void figures_draw(struct Frame* f, int row0, int row1, int near){
  int order[DRAWN_FIGURES];
  int distance[DRAWN_FIGURES];
  int n = 0;
  if (row0 >= row1) return;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = f->figure+i;
    if ((d->look == LOOK_NEAR) != near || !d->scale) continue;
    struct FigHeader* h = figure_file(d->fig);
    if (!h || (unsigned)d->pose >= (unsigned)h->nframe) continue;
    if (!near && !draw_sees(d->x,d->y,d->z,(h->reach+h->height/2)*d->scale)) continue;
    struct Vertex v;
    eye_point(&v,d->x,d->y,d->z);
    if (!near && snow_limit && v.z > DEEP_AT_1M*UNITS_PER_M/snow_limit) continue;
    int k = n++;
    while (k && distance[k-1] < v.z){
      distance[k] = distance[k-1]; order[k] = order[k-1]; --k;
    }
    distance[k] = v.z; order[k] = i;
  }
  for (int i = 0; i < n; ++i){
    struct FigureDraw* d = f->figure+order[i];
    struct FigHeader* h = files[d->fig];
    if (!near && d->look != LOOK_GHOST && distance[i] < 40*UNITS_PER_M) shade_ground(d,h);
    if (!near && distant(d,h,distance[i],order[i] != 0)) continue;
    if (prepared && order[i] < POSES && poses[order[i]].ready){
      struct CarPose* pose = poses+order[i];
      if (pose->count[here]) model(d,h,pose,here);
      continue;
    }
    int whole[2];
    whole[0] = 0; whole[1] = VIEW_H;
    work_out(d,h,&desk->own,distance[i],near || order[i] == 0,1,whole);
    model(d,h,&desk->own,0);
  }
}
