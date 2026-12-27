/* The world as polygons, from front to back.
 *
 * A zone is walked by its tree of planes, always the side of the eye first, so whatever is
 * drawn later is behind what is there; a row remembers with one bit a pixel what is taken,
 * and nothing is drawn twice. An opening hangs in the tree like a wall: when its turn comes,
 * what is seen through it is drawn, the zone behind it by its own tree, but only within the
 * outline of the opening.
 *
 * Nothing is clipped. An edge of a polygon and the eye make a plane, and that plane meets
 * the picture in a straight line, wherever the ends of the edge are, also behind the eye. So
 * a row of a polygon runs from the farthest right of its left lines to the farthest left of
 * its right ones, and a polygon that is not there has rows that end before they begin. Every
 * line is moved out by a sixteenth of a pixel; neighbours overlap instead of leaving cracks,
 * and as the nearer one was first, nobody sees it.
 *
 * Pieces (doors, mouldings, rubble) come after all zones, pixel by pixel where they are
 * at least as near as what is there. A piece that has moved is drawn by moving the eye.
 *
 * Light: each face has a net of points with the light of its lamps, a layer for each lamp
 * that can change. Before the first row of a face is drawn the layers are added up as bright
 * as they are now, the moving lights are added, and what the distance swallows is taken
 * off. */
#include "fx.h"
#include "plat.h"
#include "draw.h"
#include "span.h"
#include "sky.h"

unsigned short* g_pic;
unsigned short* g_deep;
struct Eye g_eye;
struct DrawCount g_count;

static struct Scene* scene;
static int band0;                    /* the rows of this process */
static int band1;

/* One bit for each pixel that is taken, ten words a row. */
#define COVER_WORDS 10
unsigned span_cover[2400];
int span_free;                       /* uncovered pixels in the current band */

/* What of the picture one sees through an opening: for each row the first pixel and the
 * one after the last. */
struct Window {
  short lo[VIEW_H];
  short hi[VIEW_H];
  int top;                           /* rows that are not empty: top .. bottom - 1 */
  int bottom;
  int left;                          /* bounds of all rows */
  int right;
};
#define DEPTH_MAX 20                 /* openings behind one another */
static struct Window* windows;

/* A zone as it was seen, so that its pieces can be drawn afterwards: the bounds of all
 * windows it was seen through. */
struct Seen {
  short zone;
  unsigned char later;               /* tree faces needing a depth test */
  short blend_first;                /* half-open interval of pieces to revisit */
  short blend_end;
  short left;
  short right;
  short top;
  short bottom;
};
#define SEEN_MAX 96
static struct Seen seen[SEEN_MAX];
static int nseen;
/* Each piece belongs to just one zone. Within that zone the second pass
 * must see the same order, with the same window and piece transforms. */
static short blends[PIECES_MAX];
static int nblend;
static unsigned char piece_modes[PIECES_MAX];
static unsigned char sheet_modes[32768]; /* nodes have signed halfword indices */
static unsigned char seen_at[1024];  /* by zone: number in seen + 1 */

/* The moving lights with their falloff: colour at 64 steps of the squared distance. */
static unsigned glow[1536];          /* GLIMS_MAX * 64 */
static unsigned glim_inv[GLIMS_MAX]; /* 64 * 2^32 / radius^2, in units */
static int glim_at[72];              /* place in units, GLIMS_MAX * 3; moved with the eye */
static unsigned glims_here;          /* a bit for each that reaches the zone being drawn */
static unsigned* zone_glims;         /* the same for every zone, for this picture */

/* How long the axes of each mapping are, 256 for 64 texels a metre. */
static short* map_scale;
static int map_scale_of;             /* the region they were worked out for */

/* The net of light of the face being drawn. */
#define NET_MAX 1089                 /* 33 x 33 */
static unsigned net[NET_MAX];

#define FIELDS(n) ((unsigned)(n) * 0x200802u)   /* the same number in all three fields */
#define FULL 0x3FEFFBFEu             /* the three fields of nine bits */
#define CARRY 0x40100400u            /* the bit over each of them */
#define DARKER 26                    /* taken off all light, so that nothing gets too bright for its field */

/* ---- Tables ---- */

/* The dither: thresholds in sixteenths, and which of them each pixel of a square of 4 x 4 has.
 * Light takes the opposite ones, so that the two roundings do not add up. */
static int place[4] = {2, 10, 6, 14};
static unsigned char order[16] = {0, 2, 1, 3, 3, 1, 2, 0, 2, 0, 3, 1, 1, 3, 0, 2};

void draw_tables(int dark_r, int dark_g, int dark_b){
  /* What a step of light does to a colour, 256 being as painted: (step / 16) ^ 0.72, so
   * that weak light shows more than it would by its number. */
  static short tone_of[32] = {0, 35, 57, 77, 94, 111, 126, 141, 155, 169, 183, 195, 208, 220, 233, 244,
    256, 267, 279, 290, 301, 311, 322, 332, 343, 353, 363, 373, 383, 393, 403, 412};
  int dark[3];
  dark[0] = dark_r;
  dark[1] = dark_g;
  dark[2] = dark_b;
  for (int light = 0; light < 32; ++light)
    for (int texel = 0; texel < 32; ++texel)
      for (int j = 0; j < 3; ++j){
        /* In 1/256 of a step of the pixel's colour. Step 16 of light is as painted. The dark
         * colour is there without light, and light drives it out. */
        int full = texel * tone_of[light] * 15 / 31;
        int least = dark[j] * 15 * 256 / 255;
        int tone = full + (light < 16 ? least * (16 - light) / 16 : 0);
        for (int k = 0; k < 4; ++k){
          int v = (tone + place[k] * 16) >> 8;
          if (v > 15) v = 15;
          g_shade[((light << 5) + texel) * 16 + k * 3 + j] = (unsigned short)(v << (4 * j));
        }
      }
}

/* Eight pairs per row allow a four-pixel read starting at any phase.
 * The address is valid in all workers because g_shade predates the fork. */
#ifdef DELVE_HOST
unsigned span_dither[64];
#else
extern unsigned span_dither[64];
#endif

/* Allocate tables and per-process scratch before the crew starts. */
int draw_init(void){
  for (int i = 0; i < 16; ++i) g_order[i >> 2][i & 3] = order[i];
  for (int k = 0; k < 4; ++k) g_grain[k] = (unsigned)(32 - 2 * place[k] - 2) * 0x200802u;
  g_shade = (unsigned short*)plat_shared_pages(SHADE_WORDS * 4);
  if (!g_shade) return -1;
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 8; ++x){
    int k = g_order[y][x & 3];
    span_dither[y * 16 + x * 2] = g_grain[k];
    span_dither[y * 16 + x * 2 + 1] = (unsigned)(g_shade + k * 3);
  }
  windows = (struct Window*)plat_alloc(DEPTH_MAX * sizeof(struct Window));
  zone_glims = (unsigned*)plat_alloc(4096);
  map_scale = (short*)plat_alloc(65536);
  return g_shade && windows && zone_glims && map_scale ? 0 : -1;
}

/* ---- The eye ---- */

/* The product of two directions, 2.14. */
static int dot14(int* a, int* b){ return (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + 8192) >> 14; }

/* Set up the eye from a camera. */
static void eye_of(struct Eye* e, struct Camera* c){
  int sy = fx_sin(c->yaw);
  int cy = fx_cos(c->yaw);
  int sp = fx_sin(c->pitch);
  int cp = fx_cos(c->pitch);
  e->ux = c->x >> 8;
  e->uy = c->y >> 8;
  e->uz = c->z >> 8;
  e->fx = (c->x >> 4) & 15;
  e->fy = (c->y >> 4) & 15;
  e->fz = (c->z >> 4) & 15;
  e->fw[0] = (cy * cp) >> 14;
  e->fw[1] = (sy * cp) >> 14;
  e->fw[2] = sp;
  int right[3];
  int up[3];
  right[0] = sy;
  right[1] = -cy;
  right[2] = 0;
  up[0] = -((cy * sp) >> 14);
  up[1] = -((sy * sp) >> 14);
  up[2] = cp;
  int sr = fx_sin(c->roll);
  int cr = fx_cos(c->roll);
  for (int i = 0; i < 3; ++i){
    e->rt[i] = (right[i] * cr - up[i] * sr) >> 14;
    e->up[i] = (up[i] * cr + right[i] * sr) >> 14;
  }
}

/* ---- Moving lights ---- */

/* Mark a zone as reached by light g, and those behind its openings that are near enough. */
static void glim_spread(int g, int zone, int depth){
  struct Zone* z = &g_region.zones[zone];
  int* l = &glim_at[g * 3];
  int reach = scene->glim[g].radius >> 8;
  zone_glims[zone] |= 1u << g;
  if (depth == 0) return;
  for (int i = 0; i < z->nportal; ++i){
    struct Portal* p = &g_region.portals[z->portal + i];
    if (p->door >= 0 && scene->shut[p->door]) continue;
    if (zone_glims[p->zone] >> g & 1) continue;
    int away = 0;
    for (int k = 0; k < 3; ++k){
      if (l[k] < p->lo[k]) away += p->lo[k] - l[k];
      else if (l[k] > p->hi[k]) away += l[k] - p->hi[k];
    }
    if (away < reach) glim_spread(g, p->zone, depth - 1);
  }
}

/* The falloff of every light, and the zones each of them gets to. */
static void glims_begin(void){
  for (int i = 0; i < g_region.head->nzone; ++i) zone_glims[i] = 0;
  for (int g = 0; g < scene->nglim; ++g){
    struct Glim* l = &scene->glim[g];
    int r = fx_clamp(l->radius >> 8, 16, 3840);
    glim_at[g * 3] = l->x >> 8;
    glim_at[g * 3 + 1] = l->y >> 8;
    glim_at[g * 3 + 2] = l->z >> 8;
    /* 2^38 / r^2 in two steps. */
    glim_inv[g] = (0xFFFFFFFFu / (unsigned)r) / (unsigned)r << 6;
    for (int k = 0; k < 64; ++k){
      /* 1 at the light, half at a third of the way, 0 at the end. */
      int far = 64 - k;
      int f = far * far / (16 + k);   /* 0 .. 256 */
      int cr = fx_min(l->r * f >> 8, 511);
      int cg = fx_min(l->g * f >> 8, 511);
      int cb = fx_min(l->b * f >> 8, 511);
      glow[g * 64 + k] = (unsigned)cr << 1 | (unsigned)cg << 11 | (unsigned)cb << 21;
    }
    if (l->zone >= 0) glim_spread(g, l->zone, 4);
  }
}

/* Add two words of light; what gets too large for its field stays at the top of it. */
static unsigned light_add(unsigned a, unsigned b){
  unsigned x = a + b;
  unsigned over = x & CARRY;
  return (x | (over - (over >> 9))) & FULL;
}

/* A word of light times s / 16. */
static unsigned light_scale(unsigned a, int s){
  unsigned r = ((a >> 1) & 511) * (unsigned)s >> 4;
  unsigned g = ((a >> 11) & 511) * (unsigned)s >> 4;
  unsigned b = ((a >> 21) & 511) * (unsigned)s >> 4;
  return r << 1 | g << 11 | b << 21;
}

#ifndef DELVE_HOST
/* Assembly writes only this process's net. The C loops below also
 * run on the guest when the selftest requests a reference frame. */
void span_layer(unsigned* dst, unsigned* layer, int count, int scale, int have);
void span_glim(struct Paint* p, unsigned* table, unsigned inv, int step, int lu, int lv, int height2);
void span_fog(struct Paint* p, int z, int su, int sv, int fog);
#endif

/* Work out the net of light of a face as it is now. p has the mapping already. */
static void net_make(struct Face* f, struct Paint* p, struct Eye* e, int* n, int facing){
  int count = f->w * f->h;
  unsigned* layer = g_region.luxels + f->lux;
  g_count.luxels += count;
  p->net = net;
  p->net_w = f->w;
  p->net_h = f->h;
  p->net_shift = UV_FRAC + f->lux_shift;
  p->net_u = f->s0 << p->net_shift;
  p->net_v = f->t0 << p->net_shift;
  /* The layers. */
  int have = 0;
  for (int k = 0; k < 4 && f->style[k] != STYLE_NONE; ++k, layer += count){
    int s = scene->style[f->style[k]];
    if (s == 0) continue;
#ifndef DELVE_HOST
    if (!draw_reference){
      span_layer(net, layer, count, s, have);
      have = 1;
      continue;
    }
#endif
    if (!have){
      if (s == 16) for (int i = 0; i < count; ++i) net[i] = layer[i];
      else for (int i = 0; i < count; ++i) net[i] = light_scale(layer[i], s);
    } else if (s == 16) for (int i = 0; i < count; ++i) net[i] = light_add(net[i], layer[i]);
    else for (int i = 0; i < count; ++i) net[i] = light_add(net[i], light_scale(layer[i], s));
    have = 1;
  }
  if (!have) for (int i = 0; i < count; ++i) net[i] = 0;
  /* From here on lengths in units; a step of the net is so many. */
  struct TexMap* m = &g_region.maps[f->map];
  struct Plane* pl = &g_region.planes[f->plane];
  int scale = map_scale[f->map];
  int step = (4 << f->lux_shift) * 256 / scale;
  unsigned todo = glims_here;
  while (todo){
    int g = CTZ(todo);
    int* l = &glim_at[g * 3];
    todo &= todo - 1;
    int h = (pl->nx * l[0] + pl->ny * l[1] + pl->nz * l[2] - pl->d) >> 14;
    if (!facing) h = -h;
    int r = scene->glim[g].radius >> 8;
    if (h < -40 || h >= r) continue;
    /* The light's foot on the plane, from the first point of the net, in units. */
    int lu = ((((m->ux * l[0] + m->uy * l[1] + m->uz * l[2]) >> 6) + m->u0 * 4) - p->net_u) >> 8;
    int lv = ((((m->vx * l[0] + m->vy * l[1] + m->vz * l[2]) >> 6) + m->v0 * 4) - p->net_v) >> 8;
    lu = lu * 256 / scale;
    lv = lv * 256 / scale;
    if (lu < -r || lv < -r || lu > step * (f->w - 1) + r || lv > step * (f->h - 1) + r) continue;
    unsigned* table = &glow[g * 64];
    unsigned inv = glim_inv[g];
#ifndef DELVE_HOST
    if (!draw_reference){
      span_glim(p, table, inv, step, lu, lv, h * h);
      continue;
    }
#endif
    unsigned* at = net;
    for (int j = 0; j < f->h; ++j){
      int dv = j * step - lv;
      int d2 = h * h + dv * dv + lu * lu;
      int grow = step * step - 2 * step * lu;
      for (int i = 0; i < f->w; ++i, ++at){
        unsigned k = MULHU((unsigned)d2, inv);
        if (k < 64) *at = light_add(*at, table[k]);
        d2 += grow;
        grow += 2 * step * step;
      }
    }
  }
  /* Translate the texture and the origin of the net together. Their
   * difference stays fixed, so neither lamps nor fog drift with the water.
   * Wall v points down. Taking one texel off per tick moves the image down. */
  if (f->flags & (FACE_WATER | FACE_FLOW)){
    int tick = scene->time & ANGLE_MASK;
    int du = 0;
    int dv = 0;
    if (f->flags & FACE_WATER){
      du = fx_sin(tick * 347) >> 2;
      dv = fx_sin(tick * 509) >> 3;
    }
    if (f->flags & FACE_FLOW) dv -= (tick & ((1 << p->log2) - 1)) << UV_FRAC;
    p->u += du;
    p->v += dv;
    p->net_u += du;
    p->net_v += dv;
  }
  /* What the distance takes: how far before the eye the points of the net are is a
   * straight function of their place. */
  int zu = ((m->ux * e->fw[0] + m->uy * e->fw[1] + m->uz * e->fw[2]) >> 14) * 256 / scale;
  int zv = ((m->vx * e->fw[0] + m->vy * e->fw[1] + m->vz * e->fw[2]) >> 14) * 256 / scale;
  int zn = (n[0] * e->fw[0] + n[1] * e->fw[1] + n[2] * e->fw[2]) >> 14;
  int far = pl->nx * e->ux + pl->ny * e->uy + pl->nz * e->uz - pl->d;
  if (!facing) far = -far;
  int z0 = -MULH(far, zn << 4);      /* units: far is 2^-14 units */
  int fog = scene->fog;
  z0 += (((p->net_u - p->u) >> 8) * 256 / scale * zu + ((p->net_v - p->v) >> 8) * 256 / scale * zv) >> 14;
  int su = (step * zu * 16) >> 14;
  int sv = (step * zv * 16) >> 14;
#ifndef DELVE_HOST
  if (!draw_reference){
    span_fog(p, z0 * 16, su, sv, fog >> 2);
    return;
  }
#endif
  unsigned* at = net;
  for (int j = 0; j < f->h; ++j){
    int z = z0 * 16 + j * sv;
    for (int i = 0; i < f->w; ++i, ++at){
      int k = z > 0 ? (z * (fog >> 2)) >> 14 : 0;
      if (k > 480) k = 480;
      unsigned x = (*at | CARRY) - FIELDS(k + DARKER);
      unsigned keep = x & CARRY;
      *at = (x & (keep - (keep >> 9))) + FIELDS(LIGHT_LEAST);
      z += su;
    }
  }
}

/* ---- Polygons ---- */

/* The lines that bound a polygon in the picture. x and slope are in 1/4096 of a pixel. */
struct Line {
  int x;
  int slope;
};
#define LINES_MAX 32
#ifdef DELVE_HOST
struct Line span_left[LINES_MAX];
struct Line span_right[LINES_MAX];
#else
extern struct Line span_left[LINES_MAX];
extern struct Line span_right[LINES_MAX];
#endif
int span_nleft;
int span_nright;
static int row_base;                 /* the row the lines are set up for */
static int row0;                     /* the rows it can have */
static int row1;

#define X_LIMIT 1073741824

/* n / d with 12 bits after the point, rounded; d is not 0 and below 2^22. */
static int quot12(int n, int d){
  int q = n / d;
  int r = n - q * d;
  if (q > 262000) return X_LIMIT;
  if (q < -262000) return -X_LIMIT;
  r <<= 8;
  int f = r / d;
  r = (r - f * d) << 5;
  int g = r / d;                     /* 13 bits by now */
  return (q << 12) + (((f << 5) + g + 1) >> 1);
}

#ifndef DELVE_HOST
/* Process-private while projecting one face. The two adjacent words
 * left and right bound every nonempty row of this window. */
int* span_bounds;

/* The assembly projection returns the base of its line equations or
 * -1 for rejection. It narrows the same row range as the C path. */
int span_outline(struct Eye* e, unsigned short* corner, int count, int turned, int focal, struct Vert* verts, int* first, int* end);
#endif

/* Find the lines and the rows of a polygon, `count` corners by their numbers, within a
 * window. Returns 0 if it cannot be seen. turned: the corners go round the other way. */
static int outline(struct Eye* e, unsigned short* corner, int count, int turned, struct Window* w){
  static int nx[FACE_CORNERS];
  static int ny[FACE_CORNERS];
  static int nz[FACE_CORNERS];
  int focal = scene->cam.focal;
  row0 = w->top > band0 ? w->top : band0;
  row1 = w->bottom < band1 ? w->bottom : band1;
  if (row0 >= row1) return 0;
#ifndef DELVE_HOST
  if (!draw_reference){
    span_bounds = &w->left;
    row_base = span_outline(e, corner, count, turned, focal, g_region.verts, &row0, &row1);
    return row_base >= 0;
  }
#endif
  int ex = e->ux * 16 + e->fx;
  int ey = e->uy * 16 + e->fy;
  int ez = e->uz * 16 + e->fz;
  int behind = 0;
  int ahead = 0;
  int highest = X_LIMIT;
  int lowest = -X_LIMIT;
  /* The corners as seen from the eye, each shortened to 13 bits: only directions count. */
  for (int i = 0; i < count; ++i){
    struct Vert* v = &g_region.verts[corner[i]];
    int x = v->x * 16 - ex;
    int y = v->y * 16 - ey;
    int z = v->z * 16 - ez;
    int s = 19 - (int)CLZ(fx_abs(x) | fx_abs(y) | fx_abs(z));
    if (s > 0){
      x >>= s;
      y >>= s;
      z >>= s;
    } else {
      x <<= -s;
      y <<= -s;
      z <<= -s;
    }
    nx[i] = x;
    ny[i] = y;
    nz[i] = z;
    int far = (x * e->fw[0] + y * e->fw[1] + z * e->fw[2]) >> 7;
    if (far < 20000){                /* nearly beside the eye, or behind it */
      behind += 1;
      if (far < 0) continue;
    }
    ahead += 1;
    int high = ((x * e->up[0] + y * e->up[1] + z * e->up[2]) >> 7) * focal;
    if (far == 0) far = 1;
    int q = high / far;
    if (q > 8000000) q = 8000000;
    if (q < -8000000) q = -8000000;
    int row = VIEW_H * 128 - 128 - q * 256 - (high - q * far) * 256 / far;
    if (row < highest) highest = row;
    if (row > lowest) lowest = row;
  }
  if (!ahead) return 0;
  if (!behind){
    row0 = fx_max(row0, (highest - 24) >> 8);
    row1 = fx_min(row1, ((lowest + 24) >> 8) + 1);
    if (row0 >= row1) return 0;
  }
  row_base = row0;
  span_nleft = 0;
  span_nright = 0;
  for (int i = 0; i < count; ++i){
    int k = i + 1 == count ? 0 : i + 1;
    int a = turned ? k : i;
    int b = turned ? i : k;
    /* The plane through the eye and the edge; inside is where its product with the ray is
     * positive. */
    int px = (ny[a] * nz[b] - nz[a] * ny[b]) << 3;
    int py = (nz[a] * nx[b] - nx[a] * nz[b]) << 3;
    int pz = (nx[a] * ny[b] - ny[a] * nx[b]) << 3;
    int er = (MULH(px, e->rt[0] << 16) + MULH(py, e->rt[1] << 16) + MULH(pz, e->rt[2] << 16)) >> 8;
    int eu = (MULH(px, e->up[0] << 16) + MULH(py, e->up[1] << 16) + MULH(pz, e->up[2] << 16)) >> 8;
    int ef = (MULH(px, e->fw[0] << 16) + MULH(py, e->fw[1] << 16) + MULH(pz, e->fw[2] << 16)) >> 8;
    int at = 2 * focal * ef + (VIEW_H - 1 - 2 * row_base) * eu;
    if (fx_abs(eu) > 1024 * fx_abs(er)){
      /* As good as level: it says which rows are inside. */
      if (eu > 0){
        at += eu >> 3;
        if (at < 0) return 0;
        row1 = fx_min(row1, row_base + at / (2 * eu) + 1);
      } else {
        at -= eu >> 3;
        if (at < 0) row0 = fx_max(row0, row_base + (-at - 2 * eu - 1) / (-2 * eu));
      }
      if (row0 >= row1) return 0;
      continue;
    }
    if (er == 0){
      if (at < 0) return 0;
      continue;
    }
    /* x where the line crosses the first row, and its way from row to row. */
    struct Line line;
    int x = quot12(at, 2 * er);
    line.slope = quot12(eu, er);
    if (x == X_LIMIT || x == -X_LIMIT){
      /* Never comes into the picture. */
      if (er > 0 ? x < 0 : x > 0) return 0;
      continue;
    }
    line.x = 159 * 4096 + 2048 - x;
    if (er > 0){
      line.x += 4095 - 256;          /* the first pixel inside is the next whole number */
      if (span_nleft < LINES_MAX) span_left[span_nleft++] = line;
    } else {
      line.x += 4096 + 256;          /* the one after the last inside */
      if (span_nright < LINES_MAX) span_right[span_nright++] = line;
    }
  }
  return 1;
}

/* A level edge may have cut some rows off the top since the lines were set up. */
static void lines_skip(void){
  int rows = row0 - row_base;
  if (rows <= 0) return;
  for (int i = 0; i < span_nleft; ++i) span_left[i].x += rows * span_left[i].slope;
  for (int i = 0; i < span_nright; ++i) span_right[i].x += rows * span_right[i].slope;
}

/* The next row of the polygon, cut to the window: pixels *x0 .. *x1 - 1. */
static void row_next(struct Window* w, int y, int* x0, int* x1){
  int lo = w->lo[y] * 4096;
  int hi = w->hi[y] * 4096;
  for (int i = 0; i < span_nleft; ++i){
    if (span_left[i].x > lo) lo = span_left[i].x;
    span_left[i].x += span_left[i].slope;
  }
  for (int i = 0; i < span_nright; ++i){
    if (span_right[i].x < hi) hi = span_right[i].x;
    span_right[i].x += span_right[i].slope;
  }
  *x0 = lo >> 12;
  *x1 = hi >> 12;
}

/* Take the free ones of pixels x0 .. x1 - 1 of a row: the runs go to out as pairs, and how
 * many there are is returned. */
static int take(int y, int x0, int x1, short* out){
  unsigned* c = &span_cover[y * COVER_WORDS];
  int n = 0;
  int x = x0;
  while (x < x1){
    unsigned bits = ~c[x >> 5] >> (x & 31);
    if (bits == 0){
      x = (x | 31) + 1;
      continue;
    }
    x += (int)CTZ(bits);
    if (x >= x1) break;
    int from = x;
    while (x < x1){
      bits = c[x >> 5] >> (x & 31);
      if (bits){
        x += (int)CTZ(bits);
        break;
      }
      x = (x | 31) + 1;
    }
    if (x > x1) x = x1;
    out[2 * n] = (short)from;
    out[2 * n + 1] = (short)x;
    span_free -= x - from;
    n += 1;
  }
  int w0 = x0 >> 5;
  int w1 = (x1 - 1) >> 5;
  unsigned first = 0xFFFFFFFFu << (x0 & 31);
  unsigned last = 0xFFFFFFFFu >> (31 - ((x1 - 1) & 31));
  if (w0 == w1) c[w0] |= first & last;
  else {
    c[w0] |= first;
    for (int i = w0 + 1; i < w1; ++i) c[i] = 0xFFFFFFFFu;
    c[w1] |= last;
  }
  return n;
}

/* Set up the three functions of a face, and what does not change with the row. Returns 0 if
 * the eye is behind it. */
static int paint_begin(struct Face* f, struct Paint* p, struct Eye* e, int* n, int* facing){
  struct Plane* pl = &g_region.planes[f->plane];
  int far = pl->nx * e->ux + pl->ny * e->uy + pl->nz * e->uz - pl->d + ((pl->nx * e->fx + pl->ny * e->fy + pl->nz * e->fz) >> 4);
  int front = !f->back;
  if (f->back) far = -far;
  if (far < 0 && (f->flags & FACE_BOTH)){
    far = -far;
    front = !front;
  }
  if (far < 65536) return 0;         /* four units */
  *facing = front;
  n[0] = front ? pl->nx : -pl->nx;
  n[1] = front ? pl->ny : -pl->ny;
  n[2] = front ? pl->nz : -pl->nz;
  int k = (int)CLZ(far);
  p->dist = (int)(((unsigned)far << k) >> 17);
  p->shift = 4 + k;
  return 1;
}

/* The steps of a face's functions, and their values at pixel 0 of row y. */
static void paint_rows(struct Face* f, struct Paint* p, struct Eye* e, int* n, int y){
  struct TexMap* m = &g_region.maps[f->map];
  int focal = scene->cam.focal;
  int r;
  int u;
  int w;
  r = (n[0] * e->rt[0] + n[1] * e->rt[1] + n[2] * e->rt[2]) >> 8;
  u = (n[0] * e->up[0] + n[1] * e->up[1] + n[2] * e->up[2]) >> 8;
  w = (n[0] * e->fw[0] + n[1] * e->fw[1] + n[2] * e->fw[2]) >> 8;
  p->ax = -r;
  p->ay = u;
  p->a = -(focal * w - (319 * r >> 1) + ((VIEW_H - 1 - 2 * y) * u >> 1));
  r = (m->ux * e->rt[0] + m->uy * e->rt[1] + m->uz * e->rt[2]) >> 8;
  u = (m->ux * e->up[0] + m->uy * e->up[1] + m->uz * e->up[2]) >> 8;
  w = (m->ux * e->fw[0] + m->uy * e->fw[1] + m->uz * e->fw[2]) >> 8;
  p->bx = r;
  p->by = -u;
  p->b = focal * w - (319 * r >> 1) + ((VIEW_H - 1 - 2 * y) * u >> 1);
  r = (m->vx * e->rt[0] + m->vy * e->rt[1] + m->vz * e->rt[2]) >> 8;
  u = (m->vx * e->up[0] + m->vy * e->up[1] + m->vz * e->up[2]) >> 8;
  w = (m->vx * e->fw[0] + m->vy * e->fw[1] + m->vz * e->fw[2]) >> 8;
  p->cx = r;
  p->cy = -u;
  p->c = focal * w - (319 * r >> 1) + ((VIEW_H - 1 - 2 * y) * u >> 1);
  p->u = ((m->ux * e->ux + m->uy * e->uy + m->uz * e->uz + ((m->ux * e->fx + m->uy * e->fy + m->uz * e->fz) >> 4)) >> 6) + m->u0 * 4;
  p->v = ((m->vx * e->ux + m->vy * e->uy + m->vz * e->uz + ((m->vx * e->fx + m->vy * e->fy + m->vz * e->fz) >> 4)) >> 6) + m->v0 * 4;
  /* Nearness is a, times 104857.6 * 2^22 / (focal * dist) >> 22 - 3 + k with k leading
   * zeros of the distance; shift is 4 + k. */
  int q = 1717986918 / ((focal * p->dist) >> 8);
  int s = 10 - p->shift;             /* right by so many after the high half of the product */
  if (s >= 0){
    p->deep = MULH(p->a, q << 13) >> s;
    p->deepx = MULH(p->ax, q << 13) >> s;
    p->deepy = MULH(p->ay, q << 13) >> s;
  } else {
    p->deep = MULH(p->a, q << 13) << -s;
    p->deepx = MULH(p->ax, q << 13) << -s;
    p->deepy = MULH(p->ay, q << 13) << -s;
  }
  struct Picture* t = &g_textures[f->tex];
  p->palette = t->palette;
  p->log2 = t->log2;
  for (int i = 0; i < 4; ++i) p->level[i] = t->level[i];
  int scale = map_scale[f->map];
  p->near0 = 1680 * scale >> 8;
  p->near1 = 840 * scale >> 8;
  p->near2 = 420 * scale >> 8;
}

/* From one row to the next. */
static void paint_step(struct Paint* p){
  p->a += p->ay;
  p->b += p->by;
  p->c += p->cy;
  p->deep += p->deepy;
}

#ifndef DELVE_HOST
/* These two sweeps in span.s use the same process-private edge and
 * coverage arrays as the C loops. A portal can reuse them after a sweep. */
void span_face_rows(struct Paint* p, struct Window* w, int start, int end, struct Face* f, struct Eye* e, int* n, int facing);
void span_piece_rows(struct Paint* p, struct Window* w, int start, int end, struct Face* f, struct Eye* e, int* n, int facing);

/* Called once by the sweep on finding the first visible run. Pieces
 * have already needed their plane coefficients to test depth. */
void span_prepare(struct Face* f, struct Paint* p, struct Eye* e, int* n, int facing, int y, int piece){
  g_count.shown += 1;
  if (!piece) paint_rows(f, p, e, n, y);
  net_make(f, p, e, n, facing);
}
#endif

/* Draw what is still free of a face of a zone. */
static void draw_face(struct Face* f, struct Window* w){
  struct Paint p;
  int n[3];
  int facing;
  short runs[330];
  int ready = 0;
  g_count.faces += 1;
  if (!paint_begin(f, &p, &g_eye, n, &facing)) return;
  if (!outline(&g_eye, &g_region.index[f->first], f->count, facing == f->back, w)) return;
  lines_skip();
#ifndef DELVE_HOST
  if (!draw_reference){
    span_face_rows(&p, w, row0, row1, f, &g_eye, n, facing);
    return;
  }
#endif
  for (int y = row0; y < row1; ++y){
    int x0;
    int x1;
    row_next(w, y, &x0, &x1);
    if (x0 < x1){
      int k = take(y, x0, x1, runs);
      if (k && !ready){
        ready = 1;
        g_count.shown += 1;
        paint_rows(f, &p, &g_eye, n, y);
        net_make(f, &p, &g_eye, n, facing);
      }
      g_count.rows += k > 0;
      g_count.runs += k;
      for (int i = 0; i < k; ++i) span_run(&p, y, runs[2 * i], runs[2 * i + 1]);
    }
    if (ready) paint_step(&p);
  }
}

#ifndef DELVE_HOST
int span_extra;                     /* piece area minus sky and uncovered pixels */
#endif

/* What one sees of the painted sky: far away, and taken like a wall. */
static void draw_sky(struct Face* f, struct Window* w){
  short runs[330];
  struct Plane* pl = &g_region.planes[f->plane];
  int far = pl->nx * g_eye.ux + pl->ny * g_eye.uy + pl->nz * g_eye.uz - pl->d;
  if (f->back) far = -far;
  if (far <= 0) return;
  if (!outline(&g_eye, &g_region.index[f->first], f->count, 0, w)) return;
  lines_skip();
  for (int y = row0; y < row1; ++y){
    int x0;
    int x1;
    row_next(w, y, &x0, &x1);
    if (x0 >= x1) continue;
    int k = take(y, x0, x1, runs);
    for (int i = 0; i < k; ++i){
#ifndef DELVE_HOST
      span_extra -= runs[2 * i + 1] - runs[2 * i];
#endif
      sky_run(f->tex, y, runs[2 * i], runs[2 * i + 1]);
    }
  }
}

static void draw_zone(int zone, int depth);

/* Go through an opening: make the window of what is seen of it, if any of it is still free. */
static void draw_portal(struct Face* f, int depth){
  struct Portal* o = &g_region.portals[f->tex];
  struct Window* w = &windows[depth];
  struct Window* in = &windows[depth + 1];
  if (depth + 1 >= DEPTH_MAX) return;
  if (o->door >= 0 && scene->shut[o->door]) return;
  struct Plane* pl = &g_region.planes[f->plane];
  int far = pl->nx * g_eye.ux + pl->ny * g_eye.uy + pl->nz * g_eye.uz - pl->d + ((pl->nx * g_eye.fx + pl->ny * g_eye.fy + pl->nz * g_eye.fz) >> 4);
  if (f->back) far = -far;
  if (far < 0) return;
  if (far < 262144){
    /* Within 16 units of the opening's plane its lines are no longer to be trusted. Whoever
     * stands in it sees everything behind it. */
    if (g_eye.ux >= o->lo[0] - 16 && g_eye.ux <= o->hi[0] + 16 && g_eye.uy >= o->lo[1] - 16 && g_eye.uy <= o->hi[1] + 16 &&
        g_eye.uz >= o->lo[2] - 16 && g_eye.uz <= o->hi[2] + 16){
      /* Both windows are word-aligned and disjoint. An aggregate
       * assignment makes bcc reserve a full Window in every recursive
       * call, exhausting the 16 KiB user stack before DEPTH_MAX. */
      copy_words((unsigned*)in, (unsigned*)w, sizeof(struct Window) / 4);
      draw_zone(o->zone, depth + 1);
      return;
    }
    if (far < 65536) return;
  }
  if (!outline(&g_eye, &g_region.index[f->first], f->count, 0, w)) return;
  lines_skip();
  in->top = row1;
  in->bottom = row0;
  in->left = VIEW_W;
  in->right = 0;
  int open = 0;
  for (int y = row0; y < row1; ++y){
    int x0;
    int x1;
    row_next(w, y, &x0, &x1);
    in->lo[y] = (short)x0;
    in->hi[y] = (short)fx_max(x0, x1);
    if (x0 >= x1) continue;
    in->top = fx_min(in->top, y);
    in->bottom = y + 1;
    in->left = fx_min(in->left, x0);
    in->right = fx_max(in->right, x1);
    if (!open){
      unsigned* c = &span_cover[y * COVER_WORDS];
      for (int x = x0; x < x1 && !open; x = (x | 31) + 1){
        unsigned bits = ~c[x >> 5] >> (x & 31);
        if (x1 - x < 32) bits &= (1u << (x1 - x)) - 1;
        open = bits != 0;
      }
    }
  }
  if (open) draw_zone(o->zone, depth + 1);
}

/* The four planes at the sides of a window's bounds, normals pointing inwards, 2.14 times
 * some length. */
static int side_n[12];
static int zone_at[DEPTH_MAX];       /* the zone being drawn at each depth */
static void sides_of(struct Window* w){
  int focal = scene->cam.focal;
  int l = 2 * w->left - 320;
  int r = 2 * w->right - 320;
  int t = VIEW_H - 2 * w->top;
  int b = VIEW_H - 2 * w->bottom;
  for (int i = 0; i < 3; ++i){
    side_n[i] = (2 * focal * g_eye.rt[i] - l * g_eye.fw[i]) >> 11;
    side_n[3 + i] = (r * g_eye.fw[i] - 2 * focal * g_eye.rt[i]) >> 11;
    side_n[6 + i] = (t * g_eye.fw[i] - 2 * focal * g_eye.up[i]) >> 11;
    side_n[9 + i] = (2 * focal * g_eye.up[i] - b * g_eye.fw[i]) >> 11;
  }
}

#ifndef DELVE_HOST
int span_outside(short* lo, short* hi, int* sides, struct Eye* eye);
#endif

/* Whether bounds are wholly beyond one of the four. Subpixel pieces
 * can still hit a sample, so distance alone cannot discard a piece. */
static int outside(short* lo, short* hi){
#ifndef DELVE_HOST
  if (!draw_reference) return span_outside(lo, hi, side_n, &g_eye);
#endif
  for (int i = 0; i < 12; i += 3){
    int x = (side_n[i] >= 0 ? hi[0] : lo[0]) - g_eye.ux;
    int y = (side_n[i + 1] >= 0 ? hi[1] : lo[1]) - g_eye.uy;
    int z = (side_n[i + 2] >= 0 ? hi[2] : lo[2]) - g_eye.uz;
    if (x * side_n[i] + y * side_n[i + 1] + z * side_n[i + 2] < -16384) return 1;
  }
  return 0;
}

#define BLENDED (FACE_WATER | FACE_ADD)

/* What lies under a node, nearest first. */
static void draw_node(int number, int depth){
  while (number >= 0){
    struct Node* node = &g_region.nodes[number];
    struct Plane* p = &g_region.planes[node->plane];
    g_count.nodes += 1;
    if (span_free == 0 || outside(node->lo, node->hi)) return;
    int side = p->nx * g_eye.ux + p->ny * g_eye.uy + p->nz * g_eye.uz - p->d;
    draw_node(node->child[side < 0], depth);
    for (int i = 0; i < node->nface; ++i){
      struct Face* f = &g_region.faces[node->face + i];
      if (f->back == (side >= 0) && !(f->flags & FACE_BOTH)) continue;
      if (f->flags & (BLENDED | FACE_CLEAR)){
        /* A sheet does not claim coverage. Revisit its zone only once,
         * even if it was seen through several openings. */
        seen[seen_at[zone_at[depth]] - 1].later |= f->flags;
        continue;
      }
      if (f->flags & FACE_PORTAL){
        draw_portal(f, depth);
        sides_of(&windows[depth]);
        glims_here = zone_glims[zone_at[depth]];
      } else if (f->flags & FACE_SKY) draw_sky(f, &windows[depth]);
      else draw_face(f, &windows[depth]);
    }
    number = node->child[side >= 0];
  }
}

/* Draw a zone through the window at this depth, and remember it for its pieces. */
static void draw_zone(int zone, int depth){
  struct Window* w = &windows[depth];
  struct Seen* s;
  g_count.zones += 1;
  if (zone < 1024 && seen_at[zone]) s = &seen[seen_at[zone] - 1];
  else {
    if (nseen == SEEN_MAX || zone >= 1024) return;
    s = &seen[nseen++];
    seen_at[zone] = (unsigned char)nseen;
    s->zone = (short)zone;
    s->later = 0;
    s->blend_first = s->blend_end = 0;
    s->left = VIEW_W;
    s->right = 0;
    s->top = VIEW_H;
    s->bottom = 0;
  }
  s->left = (short)fx_min(s->left, w->left);
  s->right = (short)fx_max(s->right, w->right);
  s->top = (short)fx_min(s->top, w->top);
  s->bottom = (short)fx_max(s->bottom, w->bottom);
  sides_of(w);
  glims_here = zone_glims[zone];
  zone_at[depth] = zone;
  draw_node(g_region.zones[zone].root, depth);
}

/* ---- Pieces ---- */

/* A piece or sheet wins ties against the opaque picture. */
static void draw_loose(struct Face* f, struct Window* w, struct Eye* e){
  struct Paint p;
  int n[3];
  int facing;
  short runs[330];
  int ready = 0;
  g_count.faces += 1;
  if (!paint_begin(f, &p, e, n, &facing)) return;
  if (!outline(e, &g_region.index[f->first], f->count, facing == f->back, w)) return;
  lines_skip();
  paint_rows(f, &p, e, n, row0);
#ifndef DELVE_HOST
  if (!draw_reference){
    span_piece_rows(&p, w, row0, row1, f, e, n, facing);
    return;
  }
#endif
  for (int y = row0; y < row1; ++y){
    int x0;
    int x1;
    row_next(w, y, &x0, &x1);
    if (x0 < x1){
      int k = span_nearer(&p, y, x0, x1, runs, 160);
      if (k && !ready){
        ready = 1;
        g_count.shown += 1;
        net_make(f, &p, e, n, facing);
      }
      g_count.runs += k;
      if (f->flags & BLENDED) for (int i = 0; i < k; ++i) span_blend(&p, y, runs[2 * i], runs[2 * i + 1], f->flags);
      else if (f->flags & FACE_CLEAR) for (int i = 0; i < k; ++i) span_run_holes(&p, y, runs[2 * i], runs[2 * i + 1]);
      else for (int i = 0; i < k; ++i) span_run(&p, y, runs[2 * i], runs[2 * i + 1]);
    }
    paint_step(&p);
  }
}

/* Turn a direction about an axis in 2.14: cos, sin of the angle. */
static void turn_about(int* v, int* axis, int c, int s){
  int x = v[0];
  int y = v[1];
  int z = v[2];
  int along = dot14(v, axis);
  int k = ((16384 - c) * along) >> 14;
  v[0] = (x * c + (axis[1] * z - axis[2] * y >> 14) * s + axis[0] * k) >> 14;
  v[1] = (y * c + (axis[2] * x - axis[0] * z >> 14) * s + axis[1] * k) >> 14;
  v[2] = (z * c + (axis[0] * y - axis[1] * x >> 14) * s + axis[2] * k) >> 14;
}

/* The eye as the piece sees it, that is, moved the opposite way. */
static void eye_for(struct Eye* e, struct Piece* p, struct PieceAt* at){
  int axis[3];
  int angle = 0;
  *e = g_eye;
  e->ux -= at->x;
  e->uy -= at->y;
  e->uz -= at->z;
  if (at->how == PIECE_TURNED){
    axis[0] = 0;
    axis[1] = 0;
    axis[2] = 16384;
    angle = -at->yaw;
  } else if (at->how == PIECE_TIPPED){
    axis[0] = fx_cos(at->yaw);
    axis[1] = fx_sin(at->yaw);
    axis[2] = 0;
    angle = -at->tip;
  }
  if (angle){
    int c = fx_cos(angle);
    int s = fx_sin(angle);
    int v[3];
    turn_about(e->rt, axis, c, s);
    turn_about(e->up, axis, c, s);
    turn_about(e->fw, axis, c, s);
    /* In 1/16 of units, so that nothing jumps; the way there is short. */
    v[0] = (e->ux - p->org[0]) * 16 + e->fx;
    v[1] = (e->uy - p->org[1]) * 16 + e->fy;
    v[2] = (e->uz - p->org[2]) * 16 + e->fz;
    int shift = 0;
    while (fx_abs(v[0]) > 32767 || fx_abs(v[1]) > 32767 || fx_abs(v[2]) > 32767){
      v[0] >>= 1;
      v[1] >>= 1;
      v[2] >>= 1;
      shift += 1;
    }
    turn_about(v, axis, c, s);
    v[0] <<= shift;
    v[1] <<= shift;
    v[2] <<= shift;
    e->ux = p->org[0] + (v[0] >> 4);
    e->uy = p->org[1] + (v[1] >> 4);
    e->uz = p->org[2] + (v[2] >> 4);
    e->fx = v[0] & 15;
    e->fy = v[1] & 15;
    e->fz = v[2] & 15;
  }
}

/* The moving lights in the frame of a piece that has moved, moved the opposite way as the eye
 * is; and back to where they are in the region (p NULL). */
static void glims_for(struct Piece* p, struct PieceAt* at){
  int axis[3];
  int angle = 0;
  int c = 0;
  int s = 0;
  if (p && at->how == PIECE_TURNED){
    axis[0] = 0;
    axis[1] = 0;
    axis[2] = 16384;
    angle = -at->yaw;
  } else if (p && at->how == PIECE_TIPPED){
    axis[0] = fx_cos(at->yaw);
    axis[1] = fx_sin(at->yaw);
    axis[2] = 0;
    angle = -at->tip;
  }
  if (angle){
    c = fx_cos(angle);
    s = fx_sin(angle);
  }
  for (unsigned todo = glims_here; todo; todo &= todo - 1){
    int g = CTZ(todo);
    struct Glim* l = &scene->glim[g];
    int v[3];
    v[0] = l->x >> 8;
    v[1] = l->y >> 8;
    v[2] = l->z >> 8;
    if (p){
      v[0] -= at->x;
      v[1] -= at->y;
      v[2] -= at->z;
    }
    if (angle){
      for (int k = 0; k < 3; ++k) v[k] = fx_clamp(v[k] - p->org[k], -32767, 32767);
      turn_about(v, axis, c, s);
      for (int k = 0; k < 3; ++k) v[k] += p->org[k];
    }
    for (int k = 0; k < 3; ++k) glim_at[g * 3 + k] = v[k];
  }
}

/* The whole band as a window, or the bounds in which a zone was seen. */
static void window_of(struct Window* w, struct Seen* s){
  w->left = s ? s->left : 0;
  w->right = s ? s->right : VIEW_W;
  w->top = fx_max(s ? s->top : 0, band0);
  w->bottom = fx_min(s ? s->bottom : VIEW_H, band1);
  for (int y = w->top; y < w->bottom; ++y){
    w->lo[y] = (short)w->left;
    w->hi[y] = (short)w->right;
  }
}

/* Whether a piece can be seen in the window whose sides are set. */
static int piece_out(struct Piece* p, struct PieceAt* at){
  short lo[3];
  short hi[3];
  if (at->how == PIECE_AT_HOME && !(at->x | at->y | at->z)) return outside(p->lo, p->hi);
  if (at->how <= PIECE_SHIFTED){
    lo[0] = (short)(p->lo[0] + at->x);
    lo[1] = (short)(p->lo[1] + at->y);
    lo[2] = (short)(p->lo[2] + at->z);
    hi[0] = (short)(p->hi[0] + at->x);
    hi[1] = (short)(p->hi[1] + at->y);
    hi[2] = (short)(p->hi[2] + at->z);
  } else {
    /* A ball round its org that holds it, however it is turned. */
    int r = 0;
    for (int k = 0; k < 3; ++k) r += fx_max(fx_abs(p->lo[k] - p->org[k]), fx_abs(p->hi[k] - p->org[k]));
    lo[0] = (short)(p->org[0] + at->x - r);
    lo[1] = (short)(p->org[1] + at->y - r);
    lo[2] = (short)(p->org[2] + at->z - r);
    hi[0] = (short)(p->org[0] + at->x + r);
    hi[1] = (short)(p->org[1] + at->y + r);
    hi[2] = (short)(p->org[2] + at->z + r);
  }
  return outside(lo, hi);
}

/* Mark the branches containing each kind of sheet once per region.
 * Nodes form trees. The draw still walks the selected branches far first. */
static int mark_sheets(int number){
  if (number < 0) return 0;
  struct Node* node = &g_region.nodes[number];
  int flags = mark_sheets(node->child[0]) | mark_sheets(node->child[1]);
  for (int i = 0; i < node->nface; ++i){
    int mode = g_region.faces[node->face + i].flags;
    flags |= mode & BLENDED ? BLENDED : mode & FACE_CLEAR;
  }
  sheet_modes[number] = (unsigned char)flags;
  return flags;
}

/* World sheets belong to the tree, not to any piece. Draw the far
 * side first for blending. Opaque walls and figures still mask each
 * sheet through the depth test. Cutouts precede figures and write depth. */
static void draw_sheets(int number, struct Window* w, int clear){
  while (number >= 0){
    if (!draw_reference && !(sheet_modes[number] & (clear ? BLENDED : FACE_CLEAR))) return;
    struct Node* node = &g_region.nodes[number];
    if (outside(node->lo, node->hi)) return;
    struct Plane* p = &g_region.planes[node->plane];
    int side = p->nx * g_eye.ux + p->ny * g_eye.uy + p->nz * g_eye.uz - p->d;
    draw_sheets(node->child[side >= 0], w, clear);
    for (int i = 0; i < node->nface; ++i){
      struct Face* f = &g_region.faces[node->face + i];
      if (clear ? (f->flags & BLENDED) : ((f->flags & (BLENDED | FACE_CLEAR)) == FACE_CLEAR))
        draw_loose(f, w, &g_eye);
    }
    number = node->child[side < 0];
  }
}

/* The pieces of the zones that were seen; clear: only those one sees through, else only the
 * others. */
static void draw_pieces(int clear){
  struct Window* w = &windows[0];
  if (!clear) nblend = 0;
  for (int j = 0; j < nseen; ++j){
    int i = clear ? nseen - 1 - j : j;
    int sheets = seen[i].later & (clear ? BLENDED : FACE_CLEAR);
    int first = seen[i].blend_first;
    int end = seen[i].blend_end;
    if (clear && !sheets && first == end) continue;
    struct Zone* z = &g_region.zones[seen[i].zone];
    window_of(w, &seen[i]);
    if (w->top >= w->bottom || w->left >= w->right) continue;
    if (!clear || sheets) sides_of(w);
    glims_here = zone_glims[seen[i].zone];
    if (sheets) draw_sheets(z->root, w, clear);
    if (!clear){
      seen[i].blend_first = (short)nblend;
      first = z->piece;
      end = fx_min(first + z->npiece, PIECES_MAX);
    }
    for (int k = first; k < end; ++k){
      int id = clear ? blends[k] : k;
      struct Piece* p = &g_region.pieces[id];
      struct PieceAt* at = &scene->piece[id];
      struct Eye moved;
      struct Eye* eye = &g_eye;
      if (!clear){
        if (at->how == PIECE_AWAY || piece_out(p, at)) continue;
        if (piece_modes[id] & BLENDED) blends[nblend++] = (short)id;
        if (!(piece_modes[id] & 1)) continue;
      }
      if (at->how != PIECE_AT_HOME){
        eye = &moved;
        eye_for(eye, p, at);
        glims_for(p, at);
      }
      g_count.pieces += 1;
      for (int j = 0; j < p->nface; ++j){
        struct Face* f = &g_region.faces[p->face + j];
        if (((f->flags & BLENDED) != 0) == clear) draw_loose(f, w, eye);
      }
      if (at->how != PIECE_AT_HOME) glims_for(NULL, at);
    }
    if (!clear) seen[i].blend_end = (short)nblend;
  }
}

#ifndef DELVE_HOST
/* An opaque run writes depth in the usual order. Long ones can leave a
 * marker in the colour buffer instead of shading pixels that another face
 * may replace. Revisit in reverse order so that equal depths and holes in
 * cutouts choose the very same winner. Never split the interpolation grid.
 * A full queue simply falls back to drawing immediately. */
#define RUNS_MAX 1024
#define PAINTS_MAX 96
#define LIGHTS_MAX 8192
/* One deferred opaque span run held for reverse-order replay after depth marking. */
struct Pending {
  struct Paint* paint;
  int a;
  int b;
  int c;
  int deep;
  int y;
  int left;
  int right;
};
static struct Pending pending[RUNS_MAX];
static struct Paint paints[PAINTS_MAX];
static unsigned lights[LIGHTS_MAX];
static int waiting;
static int npaint;
static int nlight;
int span_delay;
void span_mark(struct Paint* p, int y, int left, int right);
void span_replay(struct Paint* p, int y, int left, int right);

/* Save the light net once per face, then only the four changing equations
 * per row. span_prepare always installs net at the start of a new face.
 * The piece sweep has already marked every winning pixel. World spans
 * still need both stores here. Both fallbacks replace any markers. */
void span_hold(struct Paint* p, int y, int left, int right, int marked){
  if (waiting == RUNS_MAX){
    span_run(p, y, left, right);
    return;
  }
  if (p->net == net){
    int count = p->net_w * p->net_h;
    if (npaint == PAINTS_MAX || nlight + count > LIGHTS_MAX){
      span_run(p, y, left, right);
      return;
    }
    p->net = lights + nlight;
    copy_words(p->net, net, count);
    nlight += count;
    /* Both records are word-aligned and disjoint. A direct copy
     * avoids a second, full-size temporary on the user stack. */
    copy_words((unsigned*)&paints[npaint++], (unsigned*)p, sizeof(struct Paint) / 4);
  }
  struct Pending* r = &pending[waiting++];
  r->paint = &paints[npaint - 1];
  r->a = p->a;
  r->b = p->b;
  r->c = p->c;
  r->deep = p->deep;
  r->y = y;
  r->left = left;
  r->right = right;
  if (!marked) span_mark(p, y, left, right);
}

/* Restore the four equations of this row. The rest is shared by all
 * the saved runs of this face. */
static void finish_run(struct Pending* r){
  struct Paint* p = r->paint;
  p->a = r->a;
  p->b = r->b;
  p->c = r->c;
  p->deep = r->deep;
  span_replay(p, r->y, r->left, r->right);
}

/* A missed world pixel repeats its left neighbour before pieces appear.
 * Resolve just that neighbour's run. The world coverage mask guarantees
 * uniqueness. Rechecking the record later finds no markers left in it. */
static void finish_neighbour(int y, int x){
  for (int i = waiting - 1; i >= 0; --i){
    struct Pending* r = &pending[i];
    if (r->y == y && x >= r->left && x < r->right){
      finish_run(r);
      return;
    }
  }
}

/* Resolve all remaining colours before figures or translucent sheets. */
static void finish_runs(void){
  while (waiting) finish_run(&pending[--waiting]);
  npaint = 0;
  nlight = 0;
}
#endif

/* ---- The picture ---- */

/* Cache fixed mapping lengths and which passes each branch or piece needs. */
static void scales_make(void){
  map_scale_of = (int)g_region.head;
  for (int i = 0; i < g_region.head->nzone; ++i) mark_sheets(g_region.zones[i].root);
  for (int i = 0; i < g_region.head->npiece && i < PIECES_MAX; ++i){
    struct Piece* p = &g_region.pieces[i];
    int modes = 0;
    for (int j = 0; j < p->nface; ++j)
      modes |= g_region.faces[p->face + j].flags & BLENDED ? BLENDED : 1;
    piece_modes[i] = (unsigned char)modes;
  }
  for (int i = 0; i < g_region.head->nmap && i < 32768; ++i){
    struct TexMap* m = &g_region.maps[i];
    map_scale[i] = (short)fx_max(1, fx_hypot3(m->ux, m->uy, m->uz) >> 6);
  }
}

void draw_begin(struct Scene* s, int from, int to){
  scene = s;
  band0 = from;
  band1 = to;
  if (map_scale_of != (int)g_region.head) scales_make();
  eye_of(&g_eye, &s->cam);
  for (int i = from * COVER_WORDS; i < to * COVER_WORDS; ++i) span_cover[i] = 0;
  for (int i = 0; i < nseen; ++i) seen_at[seen[i].zone] = 0;
  nseen = 0;
  g_count.zones = 0;
  g_count.nodes = 0;
  g_count.faces = 0;
  g_count.shown = 0;
  g_count.rows = 0;
  g_count.runs = 0;
  g_count.luxels = 0;
  g_count.pieces = 0;
  g_count.holes = 0;
  span_free = (to - from) * VIEW_W;
  glims_begin();
  sky_begin(from, to, s->cam.focal, s->sky ? s->sky : 512);
}

void draw_world(void){
#ifndef DELVE_HOST
  /* The last band predicts whether there is enough overdraw to repay
   * the extra stores. With joint marking, a third of a screen of extra
   * piece coverage already paid off on the Sea. This only changes cost. */
  span_delay = span_extra > (band1 - band0) * (VIEW_W / 3);
  span_extra = 0;
#endif
  window_of(&windows[0], 0);
  if (scene->cam.zone >= 0) draw_zone(scene->cam.zone, 0);
  g_count.holes = span_free;
#ifndef DELVE_HOST
  span_extra -= span_free;
#endif
  /* What nobody drew: an opening behind a shut door, or a pixel lost between two faces, which
   * looks like the one beside it. */
  if (span_free) for (int y = band0; y < band1; ++y)
    for (int k = 0; k < COVER_WORDS; ++k){
      unsigned bits = ~span_cover[y * COVER_WORDS + k];
      while (bits){
        int x = k * 32 + (int)CTZ(bits);
        unsigned short* at = g_pic + y * VIEW_W + x;
        bits &= bits - 1;
#ifndef DELVE_HOST
        if (x && at[-1] == SKY_PENDING) sky_neighbour(y, x - 1);
        if (x && at[-1] == 65535 && waiting) finish_neighbour(y, x - 1);
#endif
        at[0] = x ? at[-1] : 0;
        g_deep[y * VIEW_W + x] = 0;
      }
    }
  draw_pieces(0);
#ifndef DELVE_HOST
  if (waiting) finish_runs();
  sky_finish();
#endif
}

void draw_clear(void){ draw_pieces(1); }

int draw_zone_seen(int zone){ return zone >= 0 && zone < 1024 && seen_at[zone]; }

int draw_sees(int x, int y, int z, int reach, int zone){
  if (!draw_zone_seen(zone)) return 0;
  short lo[3];
  short hi[3];
  struct Window w;
  w.left = 0;
  w.right = VIEW_W;
  w.top = band0;
  w.bottom = band1;
  sides_of(&w);
  lo[0] = (short)(x - reach);
  lo[1] = (short)(y - reach);
  lo[2] = (short)(z - reach);
  hi[0] = (short)(x + reach);
  hi[1] = (short)(y + reach);
  hi[2] = (short)(z + reach);
  return !outside(lo, hi);
}
