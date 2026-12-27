/* What shines by itself: glows, sparks, strokes of light in the air. Everything is added to
 * the picture (dust covers it), hidden by what is nearer. */
#include "fx.h"
#include "plat.h"
#include "frame.h"
#include "span.h"

/* How bright a glow is at 64 steps of the squared distance from its middle, 0..16. */
static unsigned char fall[64];

int glow_init(void){
  for (int k = 0; k < 64; ++k) fall[k] = (unsigned char)((64 - k) * (64 - k) * 16 / (16 + k) >> 8);
  return 0;
}

/* Add a colour to a pixel; a channel that is full stays full. */
static unsigned short added(unsigned pixel, unsigned colour){
  unsigned a = (pixel & 0xF0F) + (colour & 0xF0F);
  unsigned g = (pixel & 0xF0) + (colour & 0xF0);
  unsigned over = (a & 0x1010) | (g & 0x100);
  return (unsigned short)(((a & 0xF0F) | (g & 0xF0)) | (over - (over >> 4)));
}

/* A colour times k / 16. */
static unsigned dimmed(int colour, int k){
  return ((colour & 0xF0F) * k >> 4 & 0xF0F) | ((colour & 0xF0) * k >> 4 & 0xF0);
}

/* Transform a place (16.16 m) into the frame of the eye, in 1/16 units. */
static void to_eye(struct Frame* f, int px, int py, int pz, int over, int* cx, int* cy, int* cz){
  if (over == 2){
    *cx = -(py >> 4);
    *cy = pz >> 4;
    *cz = px >> 4;
  } else {
    int dx = (px - f->scene.cam.x) >> 4;
    int dy = (py - f->scene.cam.y) >> 4;
    int dz = (pz - f->scene.cam.z) >> 4;
    *cx = MULH(dx << 8, g_eye.rt[0] << 10) + MULH(dy << 8, g_eye.rt[1] << 10) + MULH(dz << 8, g_eye.rt[2] << 10);
    *cy = MULH(dx << 8, g_eye.up[0] << 10) + MULH(dy << 8, g_eye.up[1] << 10) + MULH(dz << 8, g_eye.up[2] << 10);
    *cz = MULH(dx << 8, g_eye.fw[0] << 10) + MULH(dy << 8, g_eye.fw[1] << 10) + MULH(dz << 8, g_eye.fw[2] << 10);
  }
}

/* Move point a (behind the near plane, *az < 256) onto the near plane along a -> b. */
static void clip_near(int* ax, int* ay, int* az, int bx, int by, int bz){
  int num = 256 - *az;
  int den = bz - *az;
  while (den > 32768){
    num >>= 1;
    den >>= 1;
  }
  if (den < 1) den = 1;
  int t = num * 16384 / den;
  *ax += MULH((bx - *ax) << 2, t << 16);
  *ay += MULH((by - *ay) << 2, t << 16);
  *az = 256;
}

/* Project a point already in eye space (cz >= 256) to 1/16 pixels, nearness, and unit scale. */
static void from_eye(struct Frame* f, int cx, int cy, int cz, int* x, int* y, int* near, int* unit){
  int focal = f->scene.cam.focal;
  int fx = cx * focal;
  int fy = cy * focal;
  *x = 160 * 16 + fx / cz * 16 + fx % cz * 16 / cz;
  *y = VIEW_H * 8 - fy / cz * 16 - fy % cz * 16 / cz;
  *near = fx_min(DEEP_AT_1M * 256 * 16 / cz, 65000);
  *unit = focal * 65536 / cz;
}

/* A place (16.16 m) in the picture: x, y in 1/16 pixels, *near its nearness, and how many
 * 1/16 pixels a unit is long there, times 256. 0 if it is behind the eye or far off screen. */
static int project(struct Frame* f, int px, int py, int pz, int over, int* x, int* y, int* near, int* unit){
  int cx;
  int cy;
  int cz;
  to_eye(f, px, py, pz, over, &cx, &cy, &cz);
  if (cz < 256) return 0;
  from_eye(f, cx, cy, cz, x, y, near, unit);
  return *x > -8000 && *x < 13000 && *y > -8000 && *y < 12000;
}

/* Clip one half-space p * t <= q against [t0, t1] (scale 16384); 0 if empty. */
static int clip_side(int p, int q, int* t0, int* t1){
  if (p == 0) return q >= 0;
  if (p < 0){
    if (q >= 0) return 1;
    int ap = -p;
    int aq = -q;
    if (aq > ap) return 0;
    while (ap > 65536){
      ap >>= 1;
      aq >>= 1;
    }
    int t = aq * 16384 / fx_max(ap, 1);
    if (t > *t1) return 0;
    if (t > *t0) *t0 = t;
  } else {
    if (q < 0) return 0;
    if (q >= p) return 1;
    int ap = p;
    int aq = q;
    while (ap > 65536){
      ap >>= 1;
      aq >>= 1;
    }
    int t = aq * 16384 / fx_max(ap, 1);
    if (t < *t0) return 0;
    if (t < *t1) *t1 = t;
  }
  return 1;
}

/* A round glow, or a ring. */
static void round_glow(struct Glow* g, int x, int y, int near, int r, int row0, int row1){
  unsigned shade[64];
  int y0 = fx_max(row0, (y - r + 7) >> 4);
  int y1 = fx_min(row1, ((y + r + 7) >> 4));
  int x0 = fx_max(0, (x - r + 7) >> 4);
  int x1 = fx_min(VIEW_W, (x + r + 7) >> 4);
  if (y0 >= y1 || x0 >= x1) return;
  int k2 = 16384 / r;                /* so that the squares of distances are 64 * 64 at the rim */
  for (int k = 0; k < 64; ++k) shade[k] = dimmed(g->colour, g->kind == GLOW_RING ? (k > 40 && k < 62 ? 16 - fx_abs(k - 52) : 0) : fall[k]);
  for (int row = y0; row < y1; ++row){
    int dy = (row * 16 + 8 - y) * k2 >> 8;
    unsigned short* pic = g_pic + row * VIEW_W;
    unsigned short* deep = g_deep + row * VIEW_W;
    for (int col = x0; col < x1; ++col){
      int dx = (col * 16 + 8 - x) * k2 >> 8;
      int k = (dx * dx + dy * dy) >> 6;
      if (k > 63 || (!g->over && deep[col] > near)) continue;
      if (shade[k]) pic[col] = added(pic[col], shade[k]);
    }
  }
}

/* A small square. */
static void square(struct Glow* g, int x, int y, int near, int r, int row0, int row1){
  int side = fx_max(1, (r + 4) >> 3);
  int x0 = (x >> 4) - (side >> 1);
  int y0 = (y >> 4) - (side >> 1);
  for (int row = fx_max(row0, y0); row < y0 + side && row < row1; ++row)
    for (int col = fx_max(0, x0); col < x0 + side && col < VIEW_W; ++col){
      int at = row * VIEW_W + col;
      if (!g->over && g_deep[at] > near) continue;
      g_pic[at] = g->kind == GLOW_DUST ? (unsigned short)g->colour : added(g_pic[at], (unsigned)g->colour);
    }
}

/* A stroke between two points of the picture, r wide to each side, brightest along its
 * middle, with nearness interpolated from near0 to near1. */
static void stroke(int x0, int y0, int near0, int x1, int y1, int near1, int r, int colour, int over, int row0, int row1){
  unsigned shade[64];
  int dx = x1 - x0;
  int dy = y1 - y0;
  int len = fx_hypot(dx, dy);
  int top = fx_max(row0, (fx_min(y0, y1) - r + 7) >> 4);
  int end = fx_min(row1, (fx_max(y0, y1) + r + 7) >> 4);
  int left = fx_max(0, (fx_min(x0, x1) - r + 7) >> 4);
  int right = fx_min(VIEW_W, (fx_max(x0, x1) + r + 7) >> 4);
  if (top >= end || left >= right) return;
  for (int k = 0; k < 64; ++k) shade[k] = dimmed(colour, k < 8 ? 16 : fall[k] + 2);
  int ux = len ? dx * 256 / len : 256;
  int uy = len ? dy * 256 / len : 0;
  int dn = len ? (near1 - near0) * 256 / len : 0;
  int k2 = 16384 / fx_max(r, 1);
  /* A surviving pixel must have |py*ux - px*uy| <= 256*r.
   * Solve this strip for x using the actual rounded direction, not
   * the original endpoints. Allow one subpixel for each division.
   * A horizontal or short stroke already has a useful bounding box. */
  int pad = !draw_reference && uy ? r * 256 / fx_abs(uy) + 2 : 0;
  if (pad >= (right - left) * 8) pad = 0;
  for (int row = top; row < end; ++row){
    int py = row * 16 + 8 - y0;
    int lo = left;
    int hi = right;
    if (pad){
      int centre = x0 - 8 + py * ux / uy;
      lo = fx_max(lo, (centre - pad) >> 4);
      hi = fx_min(hi, ((centre + pad) >> 4) + 1);
    }
    for (int col = lo; col < hi; ++col){
      int px = col * 16 + 8 - x0;
      int along = (px * ux + py * uy) >> 8;
      int off = (py * ux - px * uy) >> 8;
      int past = along < 0 ? -along : along > len ? along - len : 0;
      off = fx_abs(off) + past;
      if (off >= r) continue;
      off = off * k2 >> 8;
      int k = off * off >> 6;
      int at = row * VIEW_W + col;
      int clamp_a = along < 0 ? 0 : along > len ? len : along;
      int at_near = near0 + (clamp_a * dn >> 8);
      if (k > 63 || (!over && g_deep[at] > at_near)) continue;
      g_pic[at] = colour & STROKE_COVERS ? (unsigned short)(colour & 0xFFF) : added(g_pic[at], shade[k]);
    }
  }
}

/* Clip luminous strokes and point effects to this band of the picture. */
void glows_draw(struct Frame* f, int row0, int row1){
  int x;
  int y;
  int near;
  int unit;
  for (int i = 0; i < f->strokes; ++i){
    struct Stroke* s = &f->stroke[i];
    int ax;
    int ay;
    int az;
    int bx;
    int by;
    int bz;
    to_eye(f, s->x0, s->y0, s->z0, s->over, &ax, &ay, &az);
    to_eye(f, s->x1, s->y1, s->z1, s->over, &bx, &by, &bz);
    if (az < 256 && bz < 256) continue;
    if (az < 256) clip_near(&ax, &ay, &az, bx, by, bz);
    else if (bz < 256) clip_near(&bx, &by, &bz, ax, ay, az);
    int x1;
    int y1;
    int near1;
    int unit1;
    from_eye(f, ax, ay, az, &x, &y, &near, &unit);
    from_eye(f, bx, by, bz, &x1, &y1, &near1, &unit1);
    int r = fx_clamp(s->size * ((unit + unit1) >> 1) >> 8, 12, 320);
    int pad = r + 32;
    int t0 = 0;
    int t1 = 16384;
    int dx = x1 - x;
    int dy = y1 - y;
    if (!clip_side(-dx, x + pad, &t0, &t1) || !clip_side(dx, VIEW_W * 16 + pad - x, &t0, &t1)) continue;
    if (!clip_side(-dy, y - row0 * 16 + pad, &t0, &t1) || !clip_side(dy, row1 * 16 + pad - y, &t0, &t1)) continue;
    int nx0 = x + MULH(dx << 2, t0 << 16);
    int ny0 = y + MULH(dy << 2, t0 << 16);
    int nn0 = near + MULH((near1 - near) << 2, t0 << 16);
    int nx1 = x + MULH(dx << 2, t1 << 16);
    int ny1 = y + MULH(dy << 2, t1 << 16);
    int nn1 = near + MULH((near1 - near) << 2, t1 << 16);
    stroke(nx0, ny0, nn0 + (nn0 >> 5), nx1, ny1, nn1 + (nn1 >> 5), r, s->colour, s->over, row0, row1);
  }
  for (int i = 0; i < f->glows; ++i){
    struct Glow* g = &f->glow[i];
    if (!project(f, g->x, g->y, g->z, g->over, &x, &y, &near, &unit)) continue;
    int r = g->size * unit >> 8;
    if (g->kind == GLOW_ROUND || g->kind == GLOW_RING){
      if (r < 10) square(g, x, y, near, 8, row0, row1);
      else round_glow(g, x, y, near, r, row0, row1);
    } else square(g, x, y, near, r, row0, row1);
  }
}
