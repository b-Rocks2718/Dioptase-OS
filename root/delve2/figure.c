/* Figures: triangles with a skin, lit at their corners.
 *
 * A pose is the place of every corner; between two poses each corner goes in a straight
 * line. The corners are turned into the frame of the eye by one matrix that takes the packed
 * numbers of the file directly. A triangle is filled row by row; picture, light and nearness
 * change in straight lines across it (it is small enough for that), and each pixel is drawn
 * where the figure is at least as near as what is there. A foot on the floor wins a tie.
 *
 * Light: what falls on the place where the figure stands comes a little more from above, and
 * the moving lights that are near come from where they are. That is worked out once for each
 * of the 162 directions a normal can have. For two nearby figures, one
 * passing light is taken out of the table and evaluated at each corner. */
#include "fx.h"
#include "plat.h"
#include "frame.h"
#include "span.h"
#include "figure.h"
#include "figure_normals.h"

#define FIGURES_MAX 96
static struct FigHeader* files[FIGURES_MAX];
static struct Picture skins[FIGURES_MAX];
/* Only the gem (part 6 in tools/figures/staff.py) uses this palette.
 * Each drawing process builds it once from its own read-only skin. */
#define STAFF_GEM 6
static struct Picture golden;
static unsigned gold[256];
static short name_at[FIGURES_MAX];

int figures_load(void){
  int at = 0;
  for (int i = 0; i < FIG_COUNT && i < FIGURES_MAX; ++i){
    name_at[i] = (short)at;
    while (figure_names[at]) at += 1;
    at += 1;
  }
  return 0;
}

struct FigHeader* figure_file(int fig){
  if (fig < 0 || fig >= FIG_COUNT) return 0;
  if (!files[fig]){
    char path[64];
    char* from = "/delve2/data/";
    int n = 0;
    int bytes;
    while (*from) path[n++] = *from++;
    from = figure_names + name_at[fig];
    while (*from) path[n++] = *from++;
    path[n++] = '.';
    path[n++] = 'f';
    path[n++] = 'i';
    path[n++] = 'g';
    path[n] = 0;
    struct FigHeader* h = (struct FigHeader*)plat_map_file(path, &bytes);
    if (!h || h->magic != FIG_MAGIC || h->bytes != bytes) return 0;
    files[fig] = h;
    picture_at(&skins[fig], (unsigned char*)h + h->at_skin, h->skin_log2, 0);
    if (fig == FIG_STAFF){
      golden = skins[fig];
      golden.palette = gold;
      for (int i = 0; i < 256; ++i){
        int value = (skins[fig].palette[i] >> 11) & 31;
        gold[i] = fx_min(31, value + 8) << 1 | (value * 3 / 4) << 11 | (value / 5) << 21;
      }
    }
  }
  return files[fig];
}

struct FigAnim* figure_anim(int fig, int anim){
  struct FigHeader* h = figure_file(fig);
  if (!h || anim < 0 || anim >= h->nanim) return 0;
  return (struct FigAnim*)((char*)h + h->at_anims) + anim;
}

void figure_spot(int fig, int pose, int tag, int* at, int* dir){
  struct FigHeader* h = figure_file(fig);
  for (int i = 0; i < 3; ++i) at[i] = dir[i] = 0;
  if (!h || tag >= h->ntag) return;
  struct FigSpot* s = (struct FigSpot*)((char*)h + h->at_tags) + pose * h->ntag + tag;
  at[0] = s->x;
  at[1] = s->y;
  at[2] = s->z;
  dir[0] = s->dx;
  dir[1] = s->dy;
  dir[2] = s->dz;
}

/* ---- Corners ---- */

/* A corner in the picture: x, y in 1/16 pixels, nearness 16 bits, and its light. */
struct Corner {
  int x;
  int y;
  int deep;                          /* 0: before the picture or behind the eye */
  unsigned light;
};
static struct Corner corner[FIG_VERTS];
static unsigned shine[162];          /* the light on each direction, fields of ten bits */

/* ---- Rows of triangles ---- */

/* What changes from pixel to pixel in a triangle. */
struct Fill {
  unsigned uv;                       /* packed as in span.c */
  unsigned duv;
  unsigned light;
  unsigned dlight;
  int deep;                          /* 16.16 */
  int ddeep;
  unsigned char* texels;
  unsigned* palette;
  int size;                          /* log2 */
  int holes;
};

/* Fill n pixels from x on. */
static void fill_row(struct Fill* f, int y, int x, int n){
  unsigned short* pic = g_pic + y * VIEW_W + x;
  unsigned short* deep = g_deep + y * VIEW_W + x;
  unsigned char* order = g_order[y & 3];
  unsigned mask = (unsigned)((1 << f->size) - 1) << f->size;
  unsigned uv = f->uv;
  unsigned light = f->light;
  int at = f->deep;
  for (; n > 0; --n, ++x, ++pic, ++deep){
    if ((unsigned)at >> 16 >= *deep){
      int texel = f->texels[(uv & mask) + (uv >> (32 - f->size))];
      if (texel || !f->holes){
        int k = order[x & 3];
        unsigned w = ((light + g_grain[k]) & LIGHT_BITS) | f->palette[texel];
        unsigned short* t = g_shade + k * 3;
        *pic = (unsigned short)(t[((w >> 1) & 1023) << 4] | t[(((w >> 11) & 1023) << 4) + 1] | t[(((w >> 21) & 1023) << 4) + 2]);
        *deep = (unsigned short)((unsigned)at >> 16);
      }
    }
    uv += f->duv;
    light += f->dlight;
    at += f->ddeep;
  }
}

/* The same for pale light that is added to what is there: a third of it everywhere, all of it
 * where the figure turns away from the eye. */
static void ghost_row(int y, int x, int n, int at, int ddeep, int colour){
  unsigned short* pic = g_pic + y * VIEW_W + x;
  unsigned short* deep = g_deep + y * VIEW_W + x;
  for (; n > 0; --n, ++pic, ++deep){
    if ((unsigned)at >> 16 >= *deep){
      unsigned a = (*pic & 0xF0Fu) + (colour & 0xF0F);
      unsigned g = (*pic & 0xF0u) + (colour & 0xF0);
      unsigned over = (a & 0x1010) | (g & 0x100);
      *pic = (unsigned short)(((a & 0xF0F) | (g & 0xF0)) | (over - (over >> 4)));
    }
    at += ddeep;
  }
}

/* The fields of light as whole numbers. */
#define FIELD_R(l) ((int)((l) >> 1) & 1023)
#define FIELD_G(l) ((int)((l) >> 11) & 1023)
#define FIELD_B(l) ((int)((l) >> 21) & 1023)

static int view_top;                 /* rows of this process */
static int view_end;
static int ghost;                    /* the colour, or -1 */

/* One over the area of a triangle: 2^31 / m where area = m * 2^(16 - inv_up). */
static int inv;
static int inv_up;
/* Precompute the normalized reciprocal of a triangle's signed double area for slope() and slope_deep(). */
static void area_set(int area){
  inv_up = (int)CLZ(area);
  inv = (int)(0x80000000u / (((unsigned)area << inv_up) >> 16)) << 14;
}

/* v * 2^s, s of either sign. */
static int shifted(int v, int s){ return s >= 0 ? v << s : v >> -s; }

/* How something changes for one step along x (or y) over a triangle, times 2^up: d1 and d2 are
 * its differences to the first corner, s1 and s2 the sides across. */
static int slope(int d1, int d2, int s1, int s2, int up){
  return shifted(MULH((d1 * s2 - d2 * s1) << 5, inv), inv_up - 34 + up);
}
/* The same for nearness, whose differences are larger. */
static int slope_deep(int d1, int d2, int s1, int s2, int up){
  return shifted(MULH(d1 * s2 - d2 * s1, inv), inv_up - 29 + up);
}

#ifndef DELVE_HOST
/* The solid path handles both windings, interpolated light and cutouts.
 * Ghosts retain their additive C path even in an assembly frame. */
void span_triangle(struct Corner* a, struct Corner* b, struct Corner* c, struct FigTri* t, struct Picture* skin, int top, int end);
#endif

/* Draw one triangle. */
static void triangle(struct Corner* a, struct Corner* b, struct Corner* c, struct FigTri* t, struct Picture* skin){
  int x10 = b->x - a->x;
  int y10 = b->y - a->y;
  int x20 = c->x - a->x;
  int y20 = c->y - a->y;
  int area = x10 * y20 - x20 * y10;
  int top = fx_min(a->y, fx_min(b->y, c->y));
  int end = fx_max(a->y, fx_max(b->y, c->y));
  if (area <= 0){
    if (area == 0 || !(t->flags & TRI_BOTH)) return;
  }
  int y0 = fx_max((top + 7) >> 4, view_top);
  int y1 = fx_min((end + 7) >> 4, view_end);
  if (y0 >= y1) return;
  if (fx_max(a->x, fx_max(b->x, c->x)) < 0 || fx_min(a->x, fx_min(b->x, c->x)) > VIEW_W * 16) return;
  /* The three sides as straight lines: x at the middle of row y0, step for each row. */
  struct Corner* p[4];
  p[0] = a;
  p[1] = b;
  p[2] = c;
  p[3] = a;
  int line_x[3];
  int line_step[3];
  int line_from[3];
  int line_to[3];
  int line_left[3];
  int lines = 0;
  for (int i = 0; i < 3; ++i){
    struct Corner* q = p[i];
    struct Corner* r = p[i + 1];
    int left = area > 0 ? q->y > r->y : q->y < r->y;
    if (q->y == r->y) continue;
    if (q->y > r->y){
      struct Corner* s = q;
      q = r;
      r = s;
    }
    int from = (q->y + 7) >> 4;
    int to = (r->y + 7) >> 4;
    if (from >= to) continue;
    int step = (r->x - q->x) * 4096 / (r->y - q->y);   /* 1/65536 pixel for each row, over 16 */
    int start = fx_max(from, y0);
    line_step[lines] = step * 16;
    line_x[lines] = q->x * 4096 + step * (start * 16 + 8 - q->y) + (left ? 32767 : 32767);
    line_from[lines] = from;
    line_to[lines] = to;
    line_left[lines] = left;
    lines += 1;
  }
  struct Fill f;
  int size = skin->log2;
  int s = area < 0 ? -1 : 1;
  int whole = area * s;
  /* Changes for one pixel to the right and one down; the corners count sixteenths. */
  int du1 = (t->ub - t->ua) * s;
  int du2 = (t->uc - t->ua) * s;
  int dv1 = (t->vb - t->va) * s;
  int dv2 = (t->vc - t->va) * s;
  /* The copy of the skin: how many texels go to a pixel. */
  int texels = fx_abs(du1 * dv2 - du2 * dv1);
  int mip = 0;
  while (mip < size - 4 && texels * 128 > whole * 3 * (1 << (2 * mip)) / 2) mip += 1;
  size -= mip;
  f.size = size;
  f.texels = skin->level[mip];
  f.palette = skin->palette;
  f.holes = t->flags & TRI_CLEAR;
  /* For each pixel, in 1/1024 of a texel of the largest copy; nearness in 1/65536. */
  area_set(whole);
  int ux = slope(du1, du2, y10, y20, 14);
  int uy = -slope(du1, du2, x10, x20, 14);
  int vx = slope(dv1, dv2, y10, y20, 14);
  int vy = -slope(dv1, dv2, x10, x20, 14);
  int zx = slope_deep((b->deep - a->deep) * s, (c->deep - a->deep) * s, y10, y20, 20);
  int zy = -slope_deep((b->deep - a->deep) * s, (c->deep - a->deep) * s, x10, x20, 20);
  int rx = 0;
  int ry = 0;
  int gx = 0;
  int gy = 0;
  int bx = 0;
  int by = 0;
  if (a->light != b->light || a->light != c->light){
    int d1 = (FIELD_R(b->light) - FIELD_R(a->light)) * s;
    int d2 = (FIELD_R(c->light) - FIELD_R(a->light)) * s;
    rx = slope(d1, d2, y10, y20, 12);
    ry = -slope(d1, d2, x10, x20, 12);
    d1 = (FIELD_G(b->light) - FIELD_G(a->light)) * s;
    d2 = (FIELD_G(c->light) - FIELD_G(a->light)) * s;
    gx = slope(d1, d2, y10, y20, 12);
    gy = -slope(d1, d2, x10, x20, 12);
    d1 = (FIELD_B(b->light) - FIELD_B(a->light)) * s;
    d2 = (FIELD_B(c->light) - FIELD_B(a->light)) * s;
    bx = slope(d1, d2, y10, y20, 12);
    by = -slope(d1, d2, x10, x20, 12);
  }
  int vs = UV_FRAC + mip - size;
  f.duv = ((unsigned)ux << (22 - skin->log2)) + (unsigned)(vx >> vs);
  f.dlight = ((unsigned)(rx >> 8) << 1) + ((unsigned)(gx >> 8) << 11) + ((unsigned)(bx >> 8) << 21);
  f.ddeep = zx;
  for (int y = y0; y < y1; ++y){
    int x0 = 0;
    int x1 = VIEW_W;
    for (int i = 0; i < lines; ++i){
      if (y < line_from[i] || y >= line_to[i]) continue;
      int x = line_x[i] >> 16;
      line_x[i] += line_step[i];
      if (line_left[i]) x0 = fx_max(x0, x);
      else x1 = fx_min(x1, x);
    }
    if (x0 >= x1) continue;
    /* From the first corner to the middle of the first pixel. */
    int dx = x0 * 16 + 8 - a->x;
    int dy = y * 16 + 8 - a->y;
    f.deep = (int)((unsigned)a->deep << 16) + ((zx >> 4) * dx) + ((zy >> 4) * dy);
    if (ghost >= 0){
      ghost_row(y, x0, x1 - x0, f.deep, zx, ghost);
      continue;
    }
    int u = t->ua * 1024 + ((ux * dx + uy * dy) >> 4);
    int v = t->va * 1024 + ((vx * dx + vy * dy) >> 4);
    int r = fx_clamp(FIELD_R(a->light) + ((rx * dx + ry * dy) >> 12), 0, 990);
    int g = fx_clamp(FIELD_G(a->light) + ((gx * dx + gy * dy) >> 12), 0, 990);
    int l = fx_clamp(FIELD_B(a->light) + ((bx * dx + by * dy) >> 12), 0, 990);
    /* What the steps would carry out of its field is kept in it. */
    int last = x1 - x0 - 1;
    r = fx_clamp(r, fx_max(0, -(rx >> 8) * last), fx_max(0, 990 - fx_max(0, (rx >> 8) * last)));
    g = fx_clamp(g, fx_max(0, -(gx >> 8) * last), fx_max(0, 990 - fx_max(0, (gx >> 8) * last)));
    l = fx_clamp(l, fx_max(0, -(bx >> 8) * last), fx_max(0, 990 - fx_max(0, (bx >> 8) * last)));
    f.uv = ((unsigned)u << (22 - skin->log2)) + (((unsigned)v >> vs) & ((1 << (2 * size)) - 1));
    f.light = (unsigned)r << 1 | (unsigned)g << 11 | (unsigned)l << 21;
    fill_row(&f, y, x0, x1 - x0);
  }
}

/* ---- One figure ---- */

/* Rows of a matrix: right, up, forward of the picture, in 2.14, as the figure sees them. */
static int turned[9];
static int axes[9];                  /* same figure axes before turning into eye space */

/* Turn the axes of the eye into the frame of a figure that stands at yaw, tips forward and
 * leans to its right. */
static void turn_into(struct FigureDraw* d, struct Eye* e){
  int cy = fx_cos(d->yaw);
  int sy = fx_sin(d->yaw);
  int ct = fx_cos(d->tip);
  int st = fx_sin(d->tip);
  int cl = fx_cos(d->lean);
  int sl = fx_sin(d->lean);
  /* The figure's own axes in the world: ahead, left, up. */
  int* m = axes;
  m[0] = cy;
  m[1] = sy;
  m[2] = 0;
  m[3] = -sy;
  m[4] = cy;
  m[5] = 0;
  m[6] = 0;
  m[7] = 0;
  m[8] = 16384;
  if (d->tip) for (int i = 0; i < 3; ++i){
    int a = m[i];
    int u = m[6 + i];
    m[i] = (a * ct - u * st) >> 14;
    m[6 + i] = (u * ct + a * st) >> 14;
  }
  if (d->lean) for (int i = 0; i < 3; ++i){
    int l = m[3 + i];
    int u = m[6 + i];
    m[3 + i] = (l * cl + u * sl) >> 14;
    m[6 + i] = (u * cl - l * sl) >> 14;
  }
  for (int k = 0; k < 3; ++k){
    turned[k] = (m[k * 3] * e->rt[0] + m[k * 3 + 1] * e->rt[1] + m[k * 3 + 2] * e->rt[2]) >> 14;
    turned[3 + k] = (m[k * 3] * e->up[0] + m[k * 3 + 1] * e->up[1] + m[k * 3 + 2] * e->up[2]) >> 14;
    turned[6 + k] = (m[k * 3] * e->fw[0] + m[k * 3 + 1] * e->fw[1] + m[k * 3 + 2] * e->fw[2]) >> 14;
  }
}

/* A moving light and the figure whose corners are close enough for the
 * change across its skin to show. All bands rank the same frame, including
 * figures outside their rows. A band-local choice would leave a seam. */
struct Passing {
  struct FigureDraw* figure;
  struct Glim* lamp;
  int distance2;
};
static struct Passing closest[2];
static struct Glim* passing;
static int local[3];                 /* light in the figure's own axes, in units */
#define CLOSE_RANGE 2048            /* eight metres from the camera */
#define CLOSE_VERTS 600             /* at most 1200 extra light samples per band */

/* Keep the closest light per plain mesh, then the two closest pairs.
 * Ties stay in frame order. Held, ghost and tinted figures keep their
 * special lighting. Reject by axis before squaring a world distance. */
static void choose_lights(struct Frame* f){
  closest[0].figure = NULL;
  closest[1].figure = NULL;
  closest[0].distance2 = closest[1].distance2 = 0x7FFFFFFF;
  if (!f->scene.nglim) return;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = &f->figure[i];
    if (d->look != LOOK_PLAIN || d->burst) continue;
    if (fx_abs((d->x - f->scene.cam.x) >> 8) + fx_abs((d->y - f->scene.cam.y) >> 8) +
        fx_abs((d->z - f->scene.cam.z) >> 8) >= CLOSE_RANGE) continue;
    struct FigHeader* h = figure_file(d->fig);
    if (!h || h->nvert > CLOSE_VERTS) continue;
    int reach = h->reach * d->scale >> 7;
    int middle = d->z + (h->height * d->scale >> 1);
    int best = closest[1].distance2;
    struct Glim* lamp = NULL;
    for (int j = 0; j < f->scene.nglim; ++j){
      struct Glim* g = &f->scene.glim[j];
      int limit = fx_min(reach, g->radius >> 8);
      int x = (g->x - d->x) >> 8;
      int y = (g->y - d->y) >> 8;
      int z = (g->z - middle) >> 8;
      if (fx_abs(x) >= limit || fx_abs(y) >= limit || fx_abs(z) >= limit) continue;
      int d2 = x * x + y * y + z * z;
      if (d2 < limit * limit && d2 < best){
        best = d2;
        lamp = g;
      }
    }
    if (!lamp) continue;
    int slot = best < closest[0].distance2 ? 0 : 1;
    if (!slot) closest[1] = closest[0];
    closest[slot].figure = d;
    closest[slot].lamp = lamp;
    closest[slot].distance2 = best;
  }
}

/* Evaluate the same diffuse model at this corner in whole world units.
 * The radius test precedes the square root. */
static unsigned lit_corner(int x, int y, int z, int normal, unsigned light){
  int dx = local[0] - x;
  int dy = local[1] - y;
  int dz = local[2] - z;
  int r = passing->radius >> 8;
  if (fx_abs(dx) >= r || fx_abs(dy) >= r || fx_abs(dz) >= r) return light;
  int d2 = dx * dx + dy * dy + dz * dz;
  if (d2 >= r * r) return light;
  /* Start at the next power of two above the root. Its ratio to the
   * root is at most two. Four Newton steps reduce the relative error
   * below 2/(3^16 - 1), so for a radius of at most 3840 units the
   * integer result is the floor or one above it. At the centre the
   * diffuse term uses a minimum distance of 16 units anyway. */
  int far = 16;
  if (d2 > 256){
    far = 1 << ((33 - (int)CLZ(d2)) >> 1);
    for (int j = 0; j < 4; ++j) far = (far + d2 / far) >> 1;
    if (far * far > d2) --far;
  }
  int k = d2 * 64 / (r * r);
  int fall = (64 - k) * (64 - k) / (16 + k);
  int nx = fig_normal[normal][0] >> 6;
  int ny = fig_normal[normal][1] >> 6;
  int nz = fig_normal[normal][2] >> 6;
  int dot = (nx * dx + ny * dy + nz * dz) / far;
  int top = 205 + (nz * 7 >> 5) + (nx >> 4);
  int amount = (fall * ((top >> 2) + fx_max(0, (dot + 64) * 4 / 5))) >> 7;
  int red = fx_min(980, FIELD_R(light) + (amount * passing->r >> 8));
  int green = fx_min(980, FIELD_G(light) + (amount * passing->g >> 8));
  int blue = fx_min(980, FIELD_B(light) + (amount * passing->b >> 8));
  return (unsigned)red << 1 | (unsigned)green << 11 | (unsigned)blue << 21;
}

/* The light on each of the 162 directions, as fields of ten bits. */
static void shine_make(struct Frame* f, struct FigureDraw* d, struct FigHeader* h){
  int base[3];
  int dirs[9];
  int cols[9];
  int n = 0;
  int cy = fx_cos(d->yaw);
  int sy = fx_sin(d->yaw);
  base[0] = FIELD_R(d->light) & 511;
  base[1] = FIELD_G(d->light) & 511;
  base[2] = FIELD_B(d->light) & 511;
  /* The moving lights near it: a part from everywhere, the rest from their side. */
  int mz = d->z + h->height * 128;
  passing = NULL;
  for (int i = 0; i < 2; ++i) if (closest[i].figure == d) passing = closest[i].lamp;
  for (int i = 0; i < f->scene.nglim; ++i){
    struct Glim* g = &f->scene.glim[i];
    int x = (g->x - d->x) >> 8;
    int y = (g->y - d->y) >> 8;
    int z = (g->z - mz) >> 8;
    int r = g->radius >> 8;
    if (g == passing){
      z = (g->z - d->z) >> 8;
      for (int k = 0; k < 3; ++k) local[k] = (x * axes[k * 3] + y * axes[k * 3 + 1] + z * axes[k * 3 + 2]) >> 14;
      continue;
    }
    int far = fx_hypot3(x, y, z);
    if (far >= r) continue;
    int k = far * 8 / r * far * 8 / r;
    int fall = (64 - k) * (64 - k) / (16 + k);
    if (fall < 4) continue;
    int c0 = g->r * fall >> 8;
    int c1 = g->g * fall >> 8;
    int c2 = g->b * fall >> 8;
    base[0] += c0 >> 2;
    base[1] += c1 >> 2;
    base[2] += c2 >> 2;
    int slot = n;
    if (n == 3){
      /* Three at most have a side: the weakest gives way. */
      slot = 0;
      for (int k2 = 1; k2 < 3; ++k2) if (cols[k2 * 3] + cols[k2 * 3 + 1] + cols[k2 * 3 + 2] < cols[slot * 3] + cols[slot * 3 + 1] + cols[slot * 3 + 2]) slot = k2;
      if (cols[slot * 3] + cols[slot * 3 + 1] + cols[slot * 3 + 2] >= c0 + c1 + c2) continue;
    } else n += 1;
    if (far < 16) far = 16;
    dirs[slot * 3] = ((x * cy + y * sy) >> 14) * 256 / far;
    dirs[slot * 3 + 1] = ((y * cy - x * sy) >> 14) * 256 / far;
    dirs[slot * 3 + 2] = z * 256 / far;
    cols[slot * 3] = c0;
    cols[slot * 3 + 1] = c1;
    cols[slot * 3 + 2] = c2;
  }
  for (int i = 0; i < 162; ++i){
    int nx = fig_normal[i][0] >> 6;  /* 256 is one */
    int ny = fig_normal[i][1] >> 6;
    int nz = fig_normal[i][2] >> 6;
    int top = 205 + (nz * 7 >> 5) + (nx >> 4);   /* 0.6 below to 1.0 above */
    int r = base[0] * top >> 8;
    int g = base[1] * top >> 8;
    int b = base[2] * top >> 8;
    for (int k = 0; k < n; ++k){
      int dot = (nx * dirs[k * 3] + ny * dirs[k * 3 + 1] + nz * dirs[k * 3 + 2]) >> 8;
      if (dot <= -64) continue;
      dot = (dot + 64) * 4 / 5;      /* soft at the edge of the shadow */
      r += cols[k * 3] * dot >> 8;
      g += cols[k * 3 + 1] * dot >> 8;
      b += cols[k * 3 + 2] * dot >> 8;
    }
    if (d->look == LOOK_TINTED){
      int w = d->much;
      r += ((FIELD_R(d->tint) & 511) - r) * w >> 8;
      g += ((FIELD_G(d->tint) & 511) - g) * w >> 8;
      b += ((FIELD_B(d->tint) & 511) - b) * w >> 8;
    }
    shine[i] = (unsigned)fx_clamp(r * 2, 10, 980) << 1 | (unsigned)fx_clamp(g * 2, 10, 980) << 11 | (unsigned)fx_clamp(b * 2, 10, 980) << 21;
  }
}

/* Corners nearer than this are not drawn, units. */
#define NEAREST 24

/* Draw a figure as it stands. at: its foot from the eye, in units with four bits after the
 * point, in the frame of the picture. */
static void figure_draw(struct Frame* f, struct FigureDraw* d, struct FigHeader* h, int* at){
  unsigned* pa = (unsigned*)((char*)h + h->at_frames) + d->pose * h->nvert;
  unsigned* pb = (unsigned*)((char*)h + h->at_frames) + d->pose2 * h->nvert;
  unsigned char* normal = (unsigned char*)h + h->at_normals + d->pose * ((h->nvert + 3) & ~3);
  struct FigTri* tri = (struct FigTri*)((char*)h + h->at_tris);
  int focal = f->scene.cam.focal;
  int m[9];
  int org[3];
  int mix = d->mix;
  int size = d->scale;
  /* The matrix takes steps of the packed numbers to units with four more bits. */
  int step = FXMUL(h->step, size << 8);
  for (int i = 0; i < 9; ++i) m[i] = FXMUL(turned[i] << 2, step);        /* 16.16 units a step */
  for (int i = 0; i < 3; ++i)
    org[i] = at[i] * 4096 + (turned[i * 3] * (h->org[0] * size >> 8) + turned[i * 3 + 1] * (h->org[1] * size >> 8) + turned[i * 3 + 2] * (h->org[2] * size >> 8)) * 4;
  for (int i = 0; i < h->nvert; ++i){
    unsigned a = pa[i];
    int x = (int)(a & 1023);
    int y = (int)(a >> 10 & 1023);
    int z = (int)(a >> 20);
    if (mix){
      unsigned b = pb[i];
      x += ((int)(b & 1023) - x) * mix >> 8;
      y += ((int)(b >> 10 & 1023) - y) * mix >> 8;
      z += ((int)(b >> 20) - z) * mix >> 8;
    }
    struct Corner* c = &corner[i];
    int cz = (org[2] + m[6] * x + m[7] * y + m[8] * z) >> 12;            /* units and four bits */
    if (cz < NEAREST * 16){
      c->deep = 0;
      continue;
    }
    int cx = (org[0] + m[0] * x + m[1] * y + m[2] * z) >> 12;
    int cy = (org[1] + m[3] * x + m[4] * y + m[5] * z) >> 12;
    c->x = 160 * 16 + cx * focal / cz * 16 + cx * focal % cz * 16 / cz;
    c->y = VIEW_H * 8 - (cy * focal / cz * 16 + cy * focal % cz * 16 / cz);
    if (c->x < -16000 || c->x > 16000 || c->y < -16000 || c->y > 16000){
      c->deep = 0;
      continue;
    }
    c->deep = fx_min(DEEP_AT_1M * 256 * 16 / cz, 65000);
    c->light = shine[normal[i]];
    if (passing) c->light = lit_corner((h->org[0] * size >> 8) + (step * x >> 16),
      (h->org[1] * size >> 8) + (step * y >> 16), (h->org[2] * size >> 8) + (step * z >> 16), normal[i], c->light);
  }
  for (int i = 0; i < h->ntri; ++i, ++tri){
    struct Corner* a = &corner[tri->a];
    struct Corner* b = &corner[tri->b];
    struct Corner* c = &corner[tri->c];
    if (!a->deep || !b->deep || !c->deep) continue;
    struct Corner k[3];
    if (d->burst){
      /* In pieces: every triangle flies its own way, falls and gets smaller. */
      unsigned seed = (unsigned)(tri->part * 7919 + i / 3 * 104729 + 1);
      int t = d->burst;
      int near = a->deep;
      int gx = (fx_random(&seed, 512) - 256) * t * (near >> 5) >> 14;
      int gy = ((fx_random(&seed, 384) - 330) * t + t * t * 9) * (near >> 5) >> 14;
      int mx = (a->x + b->x + c->x) / 3;
      int my = (a->y + b->y + c->y) / 3;
      int left = fx_max(0, 256 - t * 4);
      k[0] = *a;
      k[1] = *b;
      k[2] = *c;
      for (int j = 0; j < 3; ++j){
        k[j].x = mx + gx + ((k[j].x - mx) * left >> 8);
        k[j].y = my + gy + ((k[j].y - my) * left >> 8);
      }
      a = &k[0];
      b = &k[1];
      c = &k[2];
    }
    struct Picture* skin = &skins[d->fig];
    if (d->fig == FIG_STAFF && d->look == LOOK_HELD && d->much && tri->part == STAFF_GEM) skin = &golden;
#ifndef DELVE_HOST
    if (!draw_reference && ghost < 0){
      span_triangle(a, b, c, tri, skin, view_top, view_end);
      continue;
    }
#endif
    triangle(a, b, c, tri, skin);
  }
}

/* ---- The shadow under a figure ---- */

/* What a shadow leaves of a pixel, in sixteenths, by the squared distance from its middle; and
 * the pattern that hides the steps. */
static unsigned char shade_left[16] = {8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 14, 14, 15, 15, 16};
static unsigned char shade_dots[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
#define SHADE_FAR 122880             /* 30 m, in 1/16 units */

#ifndef DELVE_HOST
/* One row of the footprint. The assembly leaf reads these seven words
 * synchronously from the drawing process's own stack. */
struct ShadeRow {
  int slope;
  int window;
  int off;
  int less;
  int part;
  unsigned char* dots;
  unsigned char* left;
};

/* Darken the inclusive interval where the depth buffer meets the floor.
 * dx and the lower bound on nearness start at the first sample, in 24.8. */
void span_shade(unsigned short* pic, unsigned short* there, int first, int last,
                int dx, int step, int low, struct ShadeRow* row);
#endif

/* A round patch of dark at the feet. at: where they are in the frame of the eye, 1/16 units;
 * radius in units. What the ground is made of is not known here, only how near a level floor
 * through the feet would be at every pixel: those that are as near as that belong to it. So
 * nothing gets dark under what hangs in the air, nor anything that stands before the shadow.
 * It is drawn before the figure, which covers its own share of it. */
static void shade(struct Frame* f, int* at, int radius, int row0, int row1){
  int focal = f->scene.cam.focal;
  int nx = g_eye.rt[2];              /* straight up, in the frame of the eye */
  int ny = g_eye.up[2];
  int nz = g_eye.fw[2];
  int deep = MULH(at[0] << 2, nx << 16) + MULH(at[1] << 2, ny << 16) + MULH(at[2] << 2, nz << 16);
  int square = radius * radius;
  int less = 0;
  if (deep > -400 || deep < -SHADE_FAR || at[2] < 1600 || at[2] > SHADE_FAR || radius < 16 || radius > 1200) return;
  while (square >> less > 1023) less += 1;
  int part = 1048576 / fx_max(square >> less, 1);
  /* How far up and down it can reach at most. */
  int nearest = fx_max(at[2] - radius * 16, 800);
  int middle = VIEW_H / 2 - at[1] * focal / at[2];
  int high = radius * 16 * focal / nearest + 2;
  int slope = 1638 * nx / focal * 256 / deep;
#ifndef DELVE_HOST
  struct ShadeRow patch;
  patch.slope = slope;
  patch.less = less;
  patch.part = part;
  patch.left = shade_left;
#endif
  for (int row = fx_max(row0, middle - high); row < fx_min(row1, middle + high); ++row){
    /* Where the ray through the row meets the floor. */
    int up = VIEW_H - 1 - row * 2;
    int down = (ny * up >> 1) + nz * focal;
    if (down > -1024) continue;
    int t = deep * focal * 16 / (down >> 10);
    if (t < 800 || t > SHADE_FAR) continue;
    int dy = (up * t / (2 * focal) - at[1]) >> 4;
    int dz = (t - at[2]) >> 4;
    if (fx_abs(dy) >= radius || fx_abs(dz) >= radius) continue;
    int off = dy * dy + dz * dz;
    if (off >= square) continue;
    int wide = (int)fx_isqrt((unsigned)(square - off)) * 16 * focal / t;
    int x = VIEW_W / 2 + at[0] * focal / t;
    int near = DEEP_AT_1M * 256 * 16 / t;
    int slack = (near >> 5) + 5;
    int step = t * 16 / focal;       /* 1/256 units to a pixel */
    unsigned short* pic = g_pic + row * VIEW_W;
    unsigned short* there = g_deep + row * VIEW_W;
    unsigned char* dots = shade_dots + (row & 3) * 4;
    int first = fx_max(0, x - wide);
    int last = fx_min(VIEW_W - 1, x + wide);
    if (first > last) continue;
#ifndef DELVE_HOST
    if (!draw_reference){
      patch.window = slack * 2;
      patch.off = off;
      patch.dots = dots;
      int low = (near - slack) * 256 + (first - VIEW_W / 2) * slope;
      span_shade(pic + first, there + first, first, last, (first - x) * step, step, low, &patch);
      continue;
    }
#endif
    for (int col = first; col <= last; ++col){
      int apart = there[col] - near - ((col - VIEW_W / 2) * slope >> 8);
      if (apart > slack || apart < -slack) continue;
      int dx = (col - x) * step >> 8;
      int k = ((off + dx * dx) >> less) * part >> 16;
      if (k > 14) continue;
      int left = shade_left[k];
      int dot = dots[col & 3];
      unsigned p = pic[col];
      pic[col] = (unsigned short)(((((p & 0xF0F) * left + dot * 0x101) >> 4) & 0xF0F) | ((((p & 0xF0) * left + (dot << 4)) >> 4) & 0xF0));
    }
  }
}

/* Rank lights before the world pass. The held pass always uses the table. */
void figures_draw(struct Frame* f, int row0, int row1, int held){
  if (!held) choose_lights(f);
  view_top = row0;
  view_end = row1;
  for (int i = 0; i < f->figures; ++i){
    struct FigureDraw* d = &f->figure[i];
    struct FigHeader* h = figure_file(d->fig);
    int at[3];
    if (!h || (d->look == LOOK_HELD) != held) continue;
    int reach = h->reach * d->scale >> 8;
    int up = h->height * d->scale >> 9;
    if (held){
      /* x ahead, y left, z up from the eye. */
      struct Eye own;
      for (int k = 0; k < 3; ++k) own.rt[k] = own.up[k] = own.fw[k] = 0;
      own.rt[1] = -16384;
      own.up[2] = 16384;
      own.fw[0] = 16384;
      at[0] = -(d->y >> 4);
      at[1] = d->z >> 4;
      at[2] = d->x >> 4;
      turn_into(d, &own);
      /* Light comes in the frame of the world: the hand is where the eye is. */
      struct FigureDraw lit = *d;
      lit.x = f->scene.cam.x;
      lit.y = f->scene.cam.y;
      lit.z = f->scene.cam.z;
      lit.yaw = f->scene.cam.yaw + d->yaw;
      shine_make(f, &lit, h);
    } else {
      if (!draw_sees(d->x >> 8, d->y >> 8, (d->z >> 8) + up, reach, d->zone)) continue;
      int x = (d->x - f->scene.cam.x) >> 4;
      int y = (d->y - f->scene.cam.y) >> 4;
      int z = (d->z - f->scene.cam.z) >> 4;
      at[0] = MULH(x << 8, g_eye.rt[0] << 10) + MULH(y << 8, g_eye.rt[1] << 10) + MULH(z << 8, g_eye.rt[2] << 10);
      at[1] = MULH(x << 8, g_eye.up[0] << 10) + MULH(y << 8, g_eye.up[1] << 10) + MULH(z << 8, g_eye.up[2] << 10);
      at[2] = MULH(x << 8, g_eye.fw[0] << 10) + MULH(y << 8, g_eye.fw[1] << 10) + MULH(z << 8, g_eye.fw[2] << 10);
      turn_into(d, &g_eye);
      shine_make(f, d, h);
      if (!d->burst && d->look != LOOK_GHOST) shade(f, at, h->radius * d->scale * 9 >> 11, row0, row1);
    }
    ghost = -1;
    if (d->look == LOOK_GHOST){
      int much = d->much;
      ghost = (FIELD_R(d->tint) & 511) * much >> 13 | ((FIELD_G(d->tint) & 511) * much >> 13) << 4 | ((FIELD_B(d->tint) & 511) * much >> 13) << 8;
    }
    figure_draw(f, d, h, at);
  }
}
