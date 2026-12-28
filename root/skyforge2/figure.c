/* Poses are packed in model axes: nose, left, up. Compose the two
 * rotations before unpacking the corners. The parent does all lighting
 * and clipping once, then publishes a list without private pointers. */
#include "span.h"
#include "blast.h"
#include "cast.h"
#include "plat.h"
#include "figure_normals.h"

/* Very small figures use a dot of their coarsest skin, including when
 * a crowded view would otherwise exhaust the projected face list. */
struct Fleck {
  int x; int y; int r; int depth; int colour;
};
static struct Fleck* dots;
static struct Fleck* banks;
static int paint_offset;             /* of the bank's palettes in paints[] */

/* Select the distant marks for this process. */
void figure_bank(int slot){
  dots = banks+slot*DRAWN_FIGURES;
  paint_offset = slot*DRAWN_FIGURES;
}

extern char figure_names[4096];     /* Upper bound on the generated name table. */
static struct FigHeader* files[FIG_COUNT];
struct Skin skins[FIG_COUNT];
static int name_at[FIG_COUNT];

/* A list of faces and of the corners they need: the number in a pose,
 * and above bit 16 the byte offset of its struct Corner. */
struct Model {
  int faces;                         /* negative: there is no such model */
  int count;
  int room;                          /* corners to be taken from the pool */
  unsigned parts;                    /* whose corners are listed, of the full model */
  struct Face* face;
  unsigned* list;
};
/* As made, and welded together in three degrees. Parent only. */
#define DEGREES_OF_WELD 3
static struct Model full[FIG_COUNT], welded[FIG_COUNT][DEGREES_OF_WELD];
/* Up to this radius in pixels the cells of a degree are not seen: they
 * are an eighth, a quarter and a half of the radius wide. */
static int blurred[DEGREES_OF_WELD] = {36,15,7};

/* The larger side of the box round three texels. */
static int texel_box(struct FigTri* t){
  int u = fx_max(t->ua,fx_max(t->ub,t->uc))-fx_min(t->ua,fx_min(t->ub,t->uc));
  int v = fx_max(t->va,fx_max(t->vb,t->vc))-fx_min(t->va,fx_min(t->vb,t->vc));
  return fx_max(u,v);
}

/* One face in the form that the parent runs through for every picture. */
static void face_set(struct Face* f, struct FigTri* t, int a, int b, int c){
  f->a = a << 4; f->b = b << 4; f->c = c << 4;
  f->flags = t->flags;
  if (t->flags & TRI_GLASS) f->flags |= SEE_THROUGH;
  f->part = t->part;
  f->lamp = t->lamp;
  f->ua = t->ua | t->va << 8; f->ub = t->ub | t->vb << 8; f->uc = t->uc | t->vc << 8;
  f->extent = texel_box(t);
}

/* Private memory for models, side by side. It is never given back. */
#define STORE 131072
static void* store(int bytes){
  static char* at;
  static int left;
  bytes = (bytes+15) & ~15;
  if (bytes > left){
    at = (char*)plat_alloc(STORE);
    left = at ? STORE : 0;
    if (!at) return NULL;
  }
  void* p = at;
  at += bytes;
  left -= bytes;
  return p;
}

/* The faces of the file, once. */
static struct Model* complete(struct FigHeader* h, int fig){
  struct Model* m = full+fig;
  if (m->faces) return m;
  m->face = (struct Face*)store(h->ntri*sizeof(struct Face)+h->nvert*4);
  if (!m->face) return NULL;
  m->list = (unsigned*)(m->face+h->ntri);
  struct FigTri* t = (struct FigTri*)((char*)h+h->at_tris);
  for (int i = 0; i < h->ntri; ++i, ++t) face_set(m->face+i,t,t->a,t->b,t->c);
  m->faces = h->ntri;
  m->room = h->nvert;
  return m;
}

/* The corners of folded equipment are not projected. The list keeps
 * their order so that neighbours in the pose are read together, and is
 * made anew when other equipment is seen. */
static void choose(struct FigHeader* h, struct Model* m, unsigned parts){
  static unsigned char marked[FIG_VERTS];
  if (m->count && m->parts == parts) return;
  m->parts = parts;
  m->count = 0;
  for (int i = 0; i < h->nvert; ++i) marked[i] = 0;
  struct FigTri* t = (struct FigTri*)((char*)h+h->at_tris);
  for (int i = 0; i < h->ntri; ++i, ++t){
    if (t->part && !(parts >> (t->part-1) & 1)) continue;
    marked[t->a] = marked[t->b] = marked[t->c] = 1;
  }
  for (int i = 0; i < h->nvert; ++i)
    if (marked[i]) m->list[m->count++] = i | i << 20;
}

/* Whether three corners of the rest pose, given one way and another,
 * look to the same side. */
static int same_side(unsigned* a, int p0, int p1, int p2, int q0, int q1, int q2){
  int n[6], e[6];
  for (int k = 0; k < 6; k += 3){
    unsigned o = a[k ? q0 : p0], u = a[k ? q1 : p1], v = a[k ? q2 : p2];
    e[0] = (int)(u & 1023)-(int)(o & 1023); e[3] = (int)(v & 1023)-(int)(o & 1023);
    e[1] = (int)(u >> 10 & 1023)-(int)(o >> 10 & 1023); e[4] = (int)(v >> 10 & 1023)-(int)(o >> 10 & 1023);
    e[2] = (int)(u >> 20)-(int)(o >> 20); e[5] = (int)(v >> 20)-(int)(o >> 20);
    n[k] = (e[1]*e[5]-e[2]*e[4]) >> 10;
    n[k+1] = (e[2]*e[3]-e[0]*e[5]) >> 10;
    n[k+2] = (e[0]*e[4]-e[1]*e[3]) >> 10;
  }
  return n[0]*n[3]+n[1]*n[4]+n[2]*n[5] > 0;
}

/* In a distant formation several hundred moving corners project onto
 * the same handful of pixels. Weld the corners of the rest pose that
 * share a cell of the packed cube, 64, 128 or 256 steps wide, onto that
 * of them which is farthest from the middle: wing tips stay where they
 * are. It is a real corner, so animation, paint, texels and shading
 * still follow the figure. A face that has turned over is seen from both
 * sides. A degree that hardly saves anything does not exist. */
#define GRID 16384
static struct Model* reduce(struct FigHeader* h, int fig, int degree){
  static short grid[GRID];
  static short rep[FIG_VERTS];
  static struct Face face[FIG_TRIS];
  static unsigned list[FIG_VERTS];
  struct Model* m = &welded[fig][degree];
  if (m->faces) return m->faces < 0 ? NULL : m;
  m->faces = -1;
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
  }
  struct FigTri* t = (struct FigTri*)((char*)h+h->at_tris);
  int n = 0;
  for (int i = 0; i < h->ntri; ++i, ++t){
    int x = rep[t->a], y = rep[t->b], z = rep[t->c];
    if (x == y || x == z || y == z) continue;
    face_set(face+n,t,x,y,z);
    if (!same_side(a,t->a,t->b,t->c,list[x] & 65535,list[y] & 65535,list[z] & 65535)) face[n].flags |= TRI_BOTH;
    ++n;
  }
  if (n < 8 || n*5 > h->ntri*4) return NULL;
  m->face = (struct Face*)store(n*sizeof(struct Face)+count*4);
  if (!m->face) return NULL;
  m->list = (unsigned*)(m->face+n);
  for (int i = 0; i < n; ++i) m->face[i] = face[i];
  for (int i = 0; i < count; ++i) m->list[i] = (list[i] & 65535) | i << 20;
  m->count = m->room = count;
  m->faces = n;
  return m;
}

/* Index the zero-ended names before forking. Map each file on demand. */
int figures_load(void){
  int pos = 0;
  for (int i = 0; i < FIG_COUNT; ++i){
    name_at[i] = pos;
    while (figure_names[pos]) ++pos;
    ++pos;
  }
  if (!dots) dots = banks = (struct Fleck*)plat_shared_alloc(2*sizeof(struct Fleck)*DRAWN_FIGURES);
  if (!dots || span_init() || glow_init() || overlay_init() || blast_init()) return -1;
  return shadow_init();
}

/* Reject invalid ranges before a packed table becomes a typed pointer. */
static int table(int bytes, int offset, int count, int size){
  return offset >= (int)sizeof(struct FigHeader) && !(offset & 3) && offset <= bytes &&
    count >= 0 && count <= (bytes-offset)/size;
}

/* Check the file's table dimensions once, including optional attachments. */
static int valid(struct FigHeader* h, int bytes){
  if (!h || bytes < (int)sizeof(struct FigHeader) || h->magic != FIG_MAGIC || h->version != FIG_VERSION ||
      h->bytes != bytes || h->nvert < 1 || h->nvert > FIG_VERTS || h->ntri < 1 || h->ntri > FIG_TRIS ||
      h->nframe < 1 || (unsigned)h->nlamp > 32 || h->nlamp > h->ntag || (unsigned)h->ntag > 65535 ||
      (unsigned)h->paint_first > 255 || (unsigned)h->paint_count > 256u-h->paint_first ||
      (h->skin_log2 != 6 && h->skin_log2 != 7)) return 0;
  return table(bytes,h->at_tris,h->ntri,sizeof(struct FigTri)) &&
    table(bytes,h->at_frames,h->nframe,h->nvert*4) && table(bytes,h->at_normals,h->nframe,(h->nvert+3)&~3) &&
    (!h->nanim || table(bytes,h->at_anims,h->nanim,sizeof(struct FigAnim))) &&
    (!h->ntag || table(bytes,h->at_tags,h->nframe,h->ntag*sizeof(struct FigSpot))) &&
    (!h->nlamp || table(bytes,h->at_lamps,h->nlamp,sizeof(struct FigLamp))) &&
    table(bytes,h->at_skin,1,h->skin_log2 == 7 ? 24576 : 8192);
}

/* DTEX keeps its 256-word palette and the smallest levels together,
 * then page-aligns the 64 and 128 texel levels. All stay read-only. */
struct FigHeader* figure_file(int fig){
  if ((unsigned)fig >= FIG_COUNT) return NULL;
  if (files[fig]) return files[fig];
  char path[64];
  char* name = figure_names+name_at[fig];
  char* prefix = "/skyforge2/data/";
  int n = 0;
  while (*prefix) path[n++] = *prefix++;
  while (*name && n < 58) path[n++] = *name++;
  path[n++] = '.'; path[n++] = 'f'; path[n++] = 'i'; path[n++] = 'g'; path[n] = 0;
  int bytes = 0;
  struct FigHeader* h = (struct FigHeader*)plat_map_file(path,&bytes);
  if (!valid(h,bytes)){
    int args[6];
    args[0] = (int)path;
    args[1] = bytes;
    plat_log("skyforge2: expected a version 1 figure in %s, got %d bytes or invalid tables\n",args);
    return NULL;
  }
  /* Validate indices before they can address the projection scratch,
   * pose cache or silhouette. File offsets were checked by valid(). */
  struct FigTri* t = (struct FigTri*)((char*)h+h->at_tris);
  for (int i = 0; i < h->ntri; ++i, ++t){
    if ((unsigned)t->a >= (unsigned)h->nvert || (unsigned)t->b >= (unsigned)h->nvert ||
        (unsigned)t->c >= (unsigned)h->nvert || t->part > 30){
      int args[6];
      args[0] = (int)path; args[1] = i; args[2] = h->nvert;
      plat_log("skyforge2: %s face %d needs indices below %d and part 0..30\n",args);
      return NULL;
    }
  }
  files[fig] = h;
  struct Skin* s = skins+fig;
  unsigned char* at = (unsigned char*)h+h->at_skin;
  s->palette = (unsigned*)at;
  s->log2 = h->skin_log2;
  s->level[s->log2-4] = at+1024;
  s->level[s->log2-5] = at+1280;
  s->level[s->log2-6] = at+4096;
  if (s->log2 == 7) s->level[0] = at+8192;
  return h;
}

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


/* What the palettes of this and the other bank were made from. */
#define PAINTS 192                   /* two banks of DRAWN_FIGURES */
struct Paint { int fig; int paint; int tint; int much; };
static struct Paint paints[PAINTS];

/* Preserve palette emission and the relative value of paint swatches.
 * One bit is added below, as facet.s wants it. A slot usually keeps its
 * figure from picture to picture, and then its colours as well. */
static void repaint(int index, struct FigHeader* h, struct FigureDraw* d){
  struct Paint* p = paints+paint_offset+index;
  int tint = d->look == LOOK_TINTED || d->look == LOOK_GHOST || d->look == LOOK_GLASS;
  int much = tint ? d->much+1 : 0;
  int ink = tint ? d->tint : 0;
  if (p->fig == d->fig+1 && p->paint == d->paint && p->much == much && p->tint == ink) return;
  p->fig = d->fig+1; p->paint = d->paint; p->much = much; p->tint = ink;
  unsigned* from = skins[d->fig].palette;
  unsigned* to = finishes[index].palette;
  int lo = d->paint >= 0 ? h->paint_first : 0;
  int hi = d->paint >= 0 ? lo+h->paint_count : 0;
  for (int i = 0; i < 256; ++i){
    unsigned w = from[i];
    int painted = i >= lo && i < hi;
    if (!tint && !painted){ to[i] = w << 1; continue; }
    int value = fx_max(w >> 1 & 31,fx_max(w >> 11 & 31,w >> 21 & 31));
    unsigned out = w & LIGHT_BITS;
    for (int j = 0; j < 3; ++j){
      int c = (w >> (1+j*10)) & 31;
      if (painted) c = value*((d->paint >> (4*j)) & 15)/15;
      if (tint) c += ((((d->tint >> (4*j)) & 15)*2-c)*d->much) >> 8;
      out |= (unsigned)c << (1+j*10);
    }
    to[i] = out << 1;
  }
}

#define DOT(v,a) (((v)[0]*(a)[0]+(v)[1]*(a)[1]+(v)[2]*(a)[2]) >> 14)

/* Reflection uses the eye ray reflected about the surface normal. The
 * band across the horizon separates warm sand from cool, bright sky.
 * All directions here are along the axes of the figure: nose, left, up. */
struct Lighting {
  int eye[3]; int sun[3]; int up[3];
  int above;                         /* the eye's height over the figure, 2.14 */
  int glance;                        /* eye and sun, 2.14 */
  int direct;
  int back;
  int lava;
  int sky[3]; int warm[3];           /* the hour's two lights, red, green and blue */
  int serial;                        /* marks the tones that belong to this figure */
  int shine;
  int gloss;                         /* how bright a mirror is in this sunlight */
};
/* The offsets are known to facet.s. */
static struct Lighting light;
struct Tone tones[TONES];
#ifndef HOST_BUILD
void facet_shade(struct Lighting* l, unsigned* list, int count, unsigned char* normals, short* table, struct Tone* tones);
#endif

/* A direction of the world along the figure's axes. */
static void turned(struct FigureDraw* d, int* dir, int* out){
  out[0] = DOT(dir,d->ahead);
  out[1] = -DOT(dir,d->right);
  out[2] = DOT(dir,d->up);
}

/* Transform the three directions only once for all the normal indices. */
static void lighting(struct Frame* f, struct FigureDraw* d){
  struct Hour* h = &f->hour;
  int dx = TO_UNITS(f->cam.x-d->x), dy = TO_UNITS(f->cam.y-d->y), dz = TO_UNITS(f->cam.z-d->z);
  int dist = fx_max(1,fx_hypot3(dx,dy,dz));
  int eye[3], sun[3];
  eye[0] = fx_muldiv(dx,DIR_ONE,dist);
  eye[1] = fx_muldiv(dy,DIR_ONE,dist);
  eye[2] = fx_muldiv(dz,DIR_ONE,dist);
  int c = fx_cos(h->sun_up);
  sun[0] = fx_cos(h->sun_yaw)*c >> 14;
  sun[1] = fx_sin(h->sun_yaw)*c >> 14;
  sun[2] = fx_sin(h->sun_up);
  turned(d,eye,light.eye);
  turned(d,sun,light.sun);
  light.up[0] = d->ahead[2]; light.up[1] = -d->right[2]; light.up[2] = d->up[2];
  light.above = eye[2];
  light.glance = DOT(eye,sun);
  light.direct = relief_sun(d->x,d->y,d->z);
  light.back = fx_max(0,-light.glance) >> 6;
  light.lava = h->biome == BIOME_CALDERA ? relief_lava(d->x,d->y,d->z) : 0;
  light.sky[0] = h->sky.r; light.sky[1] = h->sky.g; light.sky[2] = h->sky.b;
  light.warm[0] = h->sun.r; light.warm[1] = h->sun.g; light.warm[2] = h->sun.b;
  light.shine = d->shine;
  light.gloss = 160+(light.direct*3 >> 3);
  ++light.serial;
}

#ifdef HOST_BUILD
/* Keep a light in the range that the tables can take. */
#define WITHIN(x) if (x < LIGHT_LEAST) x = LIGHT_LEAST; if (x > LIGHT_MOST) x = LIGHT_MOST

/* A worn surface keeps some local colour. Tighten the glint by repeated
 * squaring, leaving a broader rim on the side away from the sun. The
 * calls to small functions are written out: this runs a hundred times
 * for each figure that is seen. */
static void illuminate(unsigned* list, int count, unsigned char* normals){
  int direct = light.direct, s = light.shine;
  for (int i = 0; i < count; ++i){
    int k = normals[list[i] & 65535];
    struct Tone* t = tones+k;
    if (t->serial == (unsigned)light.serial) continue;
    t->serial = light.serial;
    short* n = fig_normal[k];
    int x = n[0], y = n[1], z = n[2];
    int towards = (x*light.eye[0]+y*light.eye[1]+z*light.eye[2]) >> 14;
    int facing = (x*light.sun[0]+y*light.sun[1]+z*light.sun[2]) >> 14;
    int up = (x*light.up[0]+y*light.up[1]+z*light.up[2]) >> 14;
    int sun = facing > 0 ? facing*direct >> 14 : 0;
    int sky = 208+(up >> 8);
    int bounce = (DIR_ONE-up) >> 8;
    int edge = 256-((towards < 0 ? -towards : towards) >> 6);
    int rim = ((edge*edge >> 8)*light.back >> 8)*direct >> 8;
    sun += rim >> 1;
    int r = (light.sky[0]*sky+light.warm[0]*sun+156*bounce >> 8)+12;
    int g = (light.sky[1]*sky+light.warm[1]*sun+99*bounce >> 8)+10;
    int b = (light.sky[2]*sky+light.warm[2]*sun+55*bounce >> 8)+8;
    if (light.lava && up < 0){
      int heat = light.lava*-up >> 14;
      r += heat;
      g += heat >> 2;
    }
    WITHIN(r); WITHIN(g); WITHIN(b);
    t->metal = t->plain = LIGHT_AT(r,g,b);
    if (!s) continue;
    int high = ((2*towards*up >> 14)-light.above) >> 6;
    int mirror = (2*towards*facing >> 14)-light.glance;
    if (mirror < 0) mirror = 0;
    if (mirror > DIR_ONE) mirror = DIR_ONE;
    for (int j = 0; j < 5; ++j) mirror = mirror*mirror >> 14;
    int spot = (mirror*direct >> 14)+rim;
    int strength = ((high < 0 ? -high : high)-14)*5;
    if (strength < 0) strength = 0;
    if (strength > 256) strength = 256;
    strength = strength*light.gloss >> 8;
    int p = 254, q = 178, o = 121;
    if (high >= 0){ p = 318-(high >> 2); q = 335-(high >> 3); o = 346; }
    r += (20+(strength*p >> 8)+(spot*light.warm[0] >> 7)-(r*3 >> 2))*s >> 8;
    g += (25+(strength*q >> 8)+(spot*light.warm[1] >> 7)-(g*3 >> 2))*s >> 8;
    b += (33+(strength*o >> 8)+(spot*light.warm[2] >> 7)-(b*3 >> 2))*s >> 8;
    WITHIN(r); WITHIN(g); WITHIN(b);
    t->metal = LIGHT_AT(r,g,b);
  }
}
#endif

/* Fold the file's origin and scale into the rotation and project the
 * corners of a model. The origin of the figure is at `o` in the eye's
 * space. */
static void transform(struct Frame* f, struct FigureDraw* d, struct FigHeader* h, struct Vertex* o, struct Model* m,
                      struct Corner* out, int reach){
  struct Camera* cam = &f->cam;
  struct Place p;
  p.a = (unsigned*)((char*)h+h->at_frames)+d->pose*h->nvert;
  int pose = (unsigned)d->pose2 < (unsigned)h->nframe ? d->pose2 : d->pose;
  p.b = (unsigned*)((char*)h+h->at_frames)+pose*h->nvert;
  p.normals = (unsigned char*)h+h->at_normals+(d->mix > 128 ? pose : d->pose)*((h->nvert+3)&~3);
  p.mix = pose == d->pose ? 0 : d->mix;
  p.focal = cam->focal*16;
  int step = FXMUL(h->step,d->scale*256);
  /* A packed (10,10,12) vector is shorter than 4350 steps. Seven units
   * per step in 16.16 leave room for that dot product in a signed word.
   * Shift only large models, leaving small birds at full precision. */
  int shift = 0;
  while (step > 7 * 65536 && shift < 8){
    step >>= 1;
    ++shift;
  }
  p.post = 8 - shift;
  for (int i = 0; i < 3; ++i){
    short* axis = i == 0 ? cam->right : i == 1 ? cam->up : cam->ahead;
    int sign = i == 1 ? -1 : 1;
    int* row = p.m+i*3;
    row[0] = sign*DOT(axis,d->ahead);
    row[1] = -sign*DOT(axis,d->right);
    row[2] = sign*DOT(axis,d->up);
    /* Very large origins can also overflow a 2.14 dot product. */
    int offset = h->reach < 32768 ? DOT(row,h->org) :
      FXMUL(row[0]*4,h->org[0])+FXMUL(row[1]*4,h->org[1])+FXMUL(row[2]*4,h->org[2]);
    p.at[i] = (i == 0 ? o->x : i == 1 ? o->y : o->z)*256+offset*d->scale;
    for (int j = 0; j < 3; ++j) row[j] = FXMUL(row[j]*4,step);
  }
#ifndef HOST_BUILD
  facet_shade(&light,m->list,m->count,p.normals,fig_normal[0],tones);
#else
  illuminate(m->list,m->count,p.normals);
#endif
  span_project(&p,m->list,m->count,out,reach);
}

/* Match the land's piecewise half-distance haze. The hour's horizon
 * colour is available even before the initial sky jobs have run. */
static void mist(struct Finish* m, struct Hour* h, int dist, int depth){
  if (depth){
    /* The same clear foreground and blue extinction as the sea floor.
     * A distant object fades away by 250 m. */
    int deep = fx_min(12, depth >> 19);
    m->mist = fx_min(16, deep / 4 + fx_max(0, dist - 32) * 16 / 218);
    m->air = mix_ink(0x871, 0x320, deep);
    return;
  }
  int half = fx_max(1,h->haze);
  int left = 256 >> fx_min(8,dist/half);
  left -= left*(dist%half)/(2*half);
  m->mist = (264-left) >> 4;
  unsigned c = h->sky_low;
  m->air = (c >> 20 & 15) | (c >> 8 & 240) | (c << 4 & 3840);
}

/* What can be seen, from near to far: solids hide each other best in this
 * order, and glass is drawn in the opposite one. */
static unsigned char order[DRAWN_FIGURES];
static struct Vertex place[DRAWN_FIGURES];

/* A sphere encloses all poses, including tilted attachments. */
static int sphere(struct FigHeader* h, struct FigureDraw* d){
  return ((h->reach+h->height/2)*d->scale >> 8)+1;
}

/* Cast the shadows and sort what the picture holds. */
static int choose_figures(struct Frame* f){
  int count = 0, focal = f->cam.focal;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = f->figure+i;
    dots[i].r = 0;
    if (d->scale <= 0) continue;
    struct FigHeader* h = figure_file(d->fig);
    if (!h || (unsigned)d->pose >= (unsigned)h->nframe) continue;
    if (d->casts) shadow_figure(f,i,h);
    struct Vertex* o = place+i;
    eye_point(&f->cam,o,d->x,d->y,d->z);
    int r = sphere(h,d);
    if (o->z+r < Z_CLIP || (fx_abs(o->x)-r)*focal > (o->z+r)*(VIEW_W/2) ||
        (fx_abs(o->y)-r)*focal > (o->z+r)*(VIEW_H/2) || o->z > r*focal*2) continue;
    int k = count++;
    for (; k > 0 && place[order[k-1]].z > o->z; --k) order[k] = order[k-1];
    order[k] = i;
  }
  return count;
}

/* Project the figures of the picture and shade their corners. */
void figures_prepare(struct Frame* f){
  span_begin();
  shadow_begin(f);
  int count = choose_figures(f), focal = f->cam.focal;
  for (int n = 0; n < count; ++n){
    int i = order[n];
    struct FigureDraw* d = f->figure+i;
    struct Fleck* dot = dots+i;
    struct FigHeader* h = figure_file(d->fig);
    struct Vertex o = place[i];
    int r = sphere(h,d);
    struct Finish* m = finishes+i;
    m->fig = d->fig;
    m->opacity = d->look == LOOK_GHOST ? 5 : 8;
    mist(m,&f->hour,fx_hypot((d->x-f->cam.x) >> 12,(d->y-f->cam.y) >> 12) >> 4,f->under);
    if ((o.z*6 > r*focal && !f->effort_most) || !span_room(h->ntri)){
      if (o.z < Z_CLIP) continue;
      project_point(&f->cam,&o);
      dot->x = o.sx >> 4; dot->y = o.sy >> 4;
      dot->r = fx_clamp(r*focal/(o.z*2),1,5);
      dot->depth = fx_min(65535,o.q >> 4);
      struct Skin* s = skins+d->fig;
      unsigned w = s->palette[s->level[s->log2-4][136]];
      int c = (w >> 3 & 7) | (w >> 9 & 112) | (w >> 15 & 1792);
      dot->colour = mix_ink(d->paint >= 0 ? d->paint : c,m->air,m->mist);
      continue;
    }
    /* Space the channels a byte apart. For k > 0 the source weight
     * fits a nibble. The top nibble is reserved for glass coverage. */
    unsigned air = m->air;
    m->filter = m->mist ? (((air | air<<12)&0xf0f0f)*m->mist+0x80808) |
      ((16u-m->mist)<<24) : 0;
    unsigned mask = d->parts;
    if (!(mask & FIG_PARTS_EXPLICIT)) mask |= h->default_parts;
    struct Model* model = NULL;
    if (d->casts != CAST_OURS && !f->effort_most && h->ntri > 60)
      for (int j = DEGREES_OF_WELD-1; j >= 0 && !model; --j)
        if (o.z*blurred[j] > r*focal) model = reduce(h,d->fig,j);
    if (!model){
      model = complete(h,d->fig);
      if (!model) continue;
      choose(h,model,mask);
    }
    struct Facets list;
    list.corner = span_corners(model->room);
    if (!list.corner) continue;
    /* With all of the figure well before the eye and within the clipping
     * pyramid, no corner needs to be looked at for that. */
    int most = fx_max(fx_abs(o.x),fx_abs(o.y))+r;
    int stands = most >= 524288 ? SPAN_HUGE : o.z-r > Z_CLIP && most <= 2*(o.z-r) ? SPAN_WHOLE : SPAN_NEAR;
    lighting(f,d);
    repaint(i,h,d);
    transform(f,d,h,&o,model,list.corner,stands);
    list.face = model->face;
    list.count = model->faces;
    list.parts = mask;
    list.lamps = h->nlamp ? d->lamps & (0xffffffffu >> (32-h->nlamp)) : 0;
    list.look = d->look == LOOK_GHOST || d->look == LOOK_GLASS ? SEE_THROUGH : d->look == LOOK_NEAR ? IN_FRONT : 0;
    list.owner = i;
    list.levels = h->skin_log2-4;
    span_facets(&f->cam,&list,stands);
  }
}

/* Draw the distant marks first, then solids and finally translucent glass. */
void figures_draw(struct Frame* f, int first, int last){
  for (int i = 0; i < f->figures; ++i){
    struct Fleck* p = dots+i;
    if (!p->r || p->y+p->r <= first || p->y-p->r >= last) continue;
    int y1 = fx_min(last,p->y+p->r);
    for (int y = fx_max(first,p->y-p->r); y < y1; ++y){
      /* Wide in the middle and narrow above and below: wings, not a square. */
      int off = fx_abs(y-p->y), half = off ? p->r/2-off+1 : p->r;
      if (half <= 0) continue;
      int x1 = fx_min(VIEW_W,p->x+half);
      for (int x = fx_max(0,p->x-half); x < x1; ++x){
        int j = y*VIEW_W+x;
        if (p->depth > g_deep[j]){ g_pic[j] = p->colour; g_deep[j] = p->depth; }
      }
    }
  }
  span_draw(f,first,last,0);
  span_draw(f,first,last,1);
}
