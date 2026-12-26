/* Solid shapes into screen polygons; see models.h. */
#include "level.h"
#include "fx.h"
#include "plat.h"
#include "surf.h"
#include "render.h"
#include "raster.h"
#include "clefts.h"
#include "models.h"

#define NEAR 4096                    /* 1/16 m, the closest that is drawn */
#define MAX_CORNERS 20
#define CENTRE_X 655360              /* middle of the picture, Q12 pixels */
#define CENTRE_Y 483328
#define MAX_CUTS 72                  /* repeating pictures are no longer than 64 m */
#define SHADES 16                    /* steps of light each picture is kept in */
#define PIC_SIDE 32
#define PICS_AT (8 + 4 * PIC_COUNT)  /* where the pictures begin in data/things.dat */
#define STRIP_BYTES 49152            /* 32 rows of 1 KiB, and 16 for the smaller sizes */
#define STRIPS (PIC_SHINING + ((PIC_COUNT - PIC_SHINING + 15) >> 4))   /* one per lit picture, 16 others to a strip */

/* World distance (below 2^29) times a Q30 factor. */
#define M30(a, b) MULH((a) << 2, b)

static struct Frame* fr;
static int solid_head[MAX_VIEWS];    /* chains of polygons, by number, -1 at the end */
static int glow_head[MAX_VIEWS];
static unsigned short* row_next[SCR_H];      /* where each row's list goes on */

static unsigned char* raw_things;    /* data/things.dat */
static char* strips;
static int mip_row[4];
static int mip_col[4];
/* Texels a picture is stretched over a whole side with, or 0 if it repeats
 * every metre. */
static int fit_texels[PIC_COUNT];

static struct Place* here;           /* the shape being drawn */
static struct Place warped;          /* its image behind a cleft */
static int (*lamp)[3];               /* light from each side of the world, 0..255 */
static int lit[6][3];                /* light on each side of the shape, see lit_side() */
static int lit_known;                /* sides (bit d) it has been worked out for */
static int clip_to;                  /* cleft it is cut off at, or -1 */
static int tame;                     /* views (bit v) in which all of it can be projected */
static int ahead;                    /* and in which it lies before the cleft they look through */

/* The current view in the shape's axes, and in its measure: from here on a metre
 * is one of the shape's, which is 2^scale metres of the world. */
static int cur;
static int easy;                     /* this view is one of the tame ones */
static int cur_scale;
static int near;                     /* NEAR */
static int eye[3];
static int axes[3][3];               /* right, down, forward */
static int ray0[3];
static int rayx[3];
static int rayy[3];
static int nplanes;                  /* cutting planes a x + b y + c z >= d in view axes */
static int plane[2][4];

/* Corners of the shape: in view coordinates, and in Q12 pixels. A block has
 * eight, numbered by bits: 1 for high x, 2 for high y, 4 for high z. Sides
 * share them, so no cracks open between sides. */
static int vert[8][3];
static int pix[8][2];
static int side_corner[24] = {
  1, 3, 7, 5,   2, 0, 4, 6,   3, 2, 6, 7,
  0, 1, 5, 4,   4, 5, 7, 6,   1, 0, 2, 3
};                                   /* counterclockwise from outside */
static int side_uses[6] = {170, 85, 204, 51, 240, 15};      /* the same as bits */

/* A polygon on the screen, Q12 pixels, and one being clipped, in view
 * coordinates. The arrays have room for the first corner again after the last. */
static int loop[MAX_CORNERS][2];
static int corner[2][MAX_CORNERS][3];
static int off[MAX_CORNERS];

/* Coordinates a block with a repeating picture is cut at along each axis, and
 * what each contributes to the view coordinates of a corner. */
static int cuts[3];
static int cut_at[3][MAX_CUTS];
static int cut_view[3][MAX_CUTS][3];

/* Bake one picture: every shade of light at every size, dithered to 12 bits. */
static void bake(unsigned char* src, int pic){
  unsigned rgb[1024];
  int shades = pic < PIC_SHINING ? SHADES : 1;
  int strip = pic < PIC_SHINING ? pic : PIC_SHINING + ((pic - PIC_SHINING) >> 4);
  int first = pic < PIC_SHINING ? 0 : (pic - PIC_SHINING) & 15;
  char* base = strips + strip * STRIP_BYTES;
  for (int i = 0; i < PIC_SIDE * PIC_SIDE; i++){
    unsigned c = src[2*i] | (src[2*i+1] << 8);
    rgb[i] = (((c & 31) * 240) / 31) | ((((c >> 5) & 63) * 240 / 63) << 8) | (((c >> 11) * 240 / 31) << 16);
  }
  int side = PIC_SIDE;
  for (int m = 0; m < MIP_COUNT; m++){
    if (m){
      side >>= 1;
      for (int y = 0; y < side; y++) for (int x = 0; x < side; x++){
        unsigned* p = rgb + 2*y*2*side + 2*x;
        unsigned rb = (p[0] & 0xFF00FF) + (p[1] & 0xFF00FF) + (p[2*side] & 0xFF00FF) + (p[2*side+1] & 0xFF00FF);
        unsigned g = (p[0] & 0xFF00) + (p[1] & 0xFF00) + (p[2*side] & 0xFF00) + (p[2*side+1] & 0xFF00);
        rgb[y*side + x] = ((rb >> 2) & 0xFF00FF) | ((g >> 2) & 0xFF00);
      }
    }
    for (int s = 0; s < shades; s++){
      int light = shades == 1 ? 255 : s*16 + 15;
      for (int y = 0; y < side; y++){
        unsigned short* dst = (unsigned short*)(base + (mip_row[m] + y) * ATLAS_PITCH) + mip_col[m] + (first + s) * side;
        for (int x = 0; x < side; x++){
          unsigned a = rgb[y*side + x];
          int n = surf_noise[(y << 6) + x + 7*s] << 4;
          int r = ((a & 255) * light + n) >> 12;
          int g = (((a >> 8) & 255) * light + n) >> 12;
          int b = ((a >> 16) * light + n) >> 12;
          *dst++ = r | (g << 4) | (b << 8);
        }
      }
    }
  }
}

int models_init(void){
  int n = 0;
  strips = (char*)plat_shared_pages(STRIPS * STRIP_BYTES);
  if (!strips) return -1;
  raw_things = (unsigned char*)plat_map_file("/cleave2/data/things.dat", &n);
  int* head = (int*)raw_things;      /* count, lit, fit of each picture */
  if (n != PICS_AT + PIC_COUNT * PIC_SIDE * PIC_SIDE * 2 || head[0] != PIC_COUNT || head[1] != PIC_SHINING){
    int args[2];
    args[0] = n;
    args[1] = PIC_COUNT;
    plat_log("cleave2: /cleave2/data/things.dat: %d bytes, which are not the %d pictures of pics.h\n", args);
    return -1;
  }
  for (int i = 0; i < PIC_COUNT; i++) fit_texels[i] = head[2 + i];
  mip_row[0] = 0;
  mip_row[1] = 32;
  mip_row[2] = 32;
  mip_row[3] = 32;
  mip_col[0] = 0;
  mip_col[1] = 0;
  mip_col[2] = 256;
  mip_col[3] = 384;
  return PIC_COUNT;
}

void models_prepare(int job){
  bake(raw_things + PICS_AT + job * PIC_SIDE * PIC_SIDE * 2, job);
}

void models_begin(struct Frame* f){
  fr = f;
  clip_to = -1;
  for (int i = 0; i < f->nviews; i++){
    solid_head[i] = -1;
    glow_head[i] = -1;
  }
}

/* Write the polygons into the lists of the rows they reach. In each view the
 * solid ones come first, then those that add light. */
void models_end(void){
  unsigned short* full = fr->thing[ROW_THINGS - 1];
  unsigned short* start = fr->thing[0];
  unsigned short** row = row_next;
  for (int y = SCR_H; y > 0; y--) *row++ = start++;
  for (int v = 0; v < fr->nviews; v++){
    int* reach = fr->reach[0][v];
    for (int b = 0; b < REACH_BANDS; b++){
      reach[0] = SCR_W;
      reach[1] = 0;
      reach += 2 * MAX_VIEWS;
    }
    for (int glows = 0; glows < 2; glows++){
      int i = glows ? glow_head[v] : solid_head[v];
      while (i >= 0){
        struct Poly* p = &fr->poly[i];
        int entry = v * THING_VIEW + i;
        list_add(&row_next[p->y0], p->y1 - p->y0, entry, full);
        int x0 = p->x0;
        int x1 = p->x1;
        int band = p->y0 / REACH_ROWS;
        reach = fr->reach[band][v];
        for (int k = (p->y1 - 1) / REACH_ROWS - band; k >= 0; k--){
          if (x0 < reach[0]) reach[0] = x0;
          if (x1 > reach[1]) reach[1] = x1;
          reach += 2 * MAX_VIEWS;
        }
        i = p->next;
      }
    }
  }
  row = row_next;
  for (int y = SCR_H; y > 0; y--) **row++ = THINGS_END;
}

void place_stand(struct Place* p, int* pos, int up, int yaw, int scale){
  int v[3];
  for (int i = 0; i < 3; i++) p->pos[i] = pos[i];
  p->scale = scale;
  p->turned = up != 4 || (yaw & 65535) != 0;
  v[0] = fx_cos(yaw);
  v[1] = fx_sin(yaw);
  v[2] = 0;
  from_frame(up, v, p->m[0]);
  int c = v[0];
  v[0] = -v[1];
  v[1] = c;
  from_frame(up, v, p->m[1]);
  v[0] = 0;
  v[1] = 0;
  v[2] = UNIT30;
  from_frame(up, v, p->m[2]);
}

void place_point(struct Place* p, int x, int y, int z, int* out){
  for (int i = 0; i < 3; i++) out[i] = p->pos[i] + sized(fx_mul30(x, p->m[0][i]) + fx_mul30(y, p->m[1][i]) + fx_mul30(z, p->m[2][i]), p->scale);
}

void place_axes(struct Place* p, int* pos, int xdir, int zdir, int scale){
  int ydir = dir_cross(zdir, xdir);
  p->scale = scale;
  for (int i = 0; i < 3; i++){
    p->pos[i] = pos[i];
    for (int k = 0; k < 3; k++) p->m[i][k] = 0;
  }
  p->turned = 1;
  p->m[0][xdir >> 1] = (xdir & 1) ? -UNIT30 : UNIT30;
  p->m[1][ydir >> 1] = (ydir & 1) ? -UNIT30 : UNIT30;
  p->m[2][zdir >> 1] = (zdir & 1) ? -UNIT30 : UNIT30;
}

void place_pitch(struct Place* p, int angle){
  int s = fx_sin(angle);
  int c = fx_cos(angle);
  p->turned = 1;
  for (int k = 0; k < 3; k++){
    int x = p->m[0][k];
    int z = p->m[2][k];
    p->m[0][k] = fx_mul30(x, c) - fx_mul30(z, s);
    p->m[2][k] = fx_mul30(z, c) + fx_mul30(x, s);
  }
}

/* How much light falls on side d of the shape: r, g and b. */
static int* lit_side(int d){
  if (!here->turned) return lamp[d];
  int* to = lit[d];
  if ((lit_known >> d) & 1) return to;
  lit_known |= 1 << d;
  int* n = here->m[d >> 1];
  int r = 0;
  int g = 0;
  int b = 0;
  for (int a = 0; a < 3; a++){
    int part = MULH(n[a], n[a]) >> 18;                     /* square, Q10 */
    if (!part) continue;
    int* from = lamp[a*2 + ((n[a] < 0) != (d & 1))];
    r += part * from[0];
    g += part * from[1];
    b += part * from[2];
  }
  r >>= 10;
  g >>= 10;
  b >>= 10;
  to[0] = r > 255 ? 255 : r;
  to[1] = g > 255 ? 255 : g;
  to[2] = b > 255 ? 255 : b;
  return to;
}

void model_probe(int* at, int light[][3]){
  for (int d = 0; d < 6; d++){
    unsigned char* l = level_probe(at[0], at[1], at[2], d);
    /* Never quite black, or a shape in a dark corner becomes a hole. */
    for (int c = 0; c < 3; c++) light[d][c] = fx_max(l[c], 36);
  }
}

void model_place(struct Place* p, int light[][3]){
  here = p;
  lamp = light;
  lit_known = 0;
}

void model_warp(int which){
  struct Warp* w = &cleft[which].warp;
  warp_point(w, here->pos, warped.pos);
  for (int r = 0; r < 3; r++) warp_vector(w, here->m[r], warped.m[r]);
  warped.scale = here->scale + w->shift;
  warped.turned = 1;
  here = &warped;
  lit_known = 0;
}

void model_clip(int which){ clip_to = which; }

/* Whether a box of space lies before the plane with the normal dir, 0..5, at
 * coordinate `at` of its axis: 0 no, 1 in part, 2 all of it and of what is up to
 * `more` around it. */
static int before(int dir, int at, int* lo, int* hi, int more){
  int a = dir >> 1;
  if (dir & 1) return hi[a] + more <= at ? 2 : (lo[a] < at ? 1 : 0);
  return lo[a] - more >= at ? 2 : (hi[a] > at ? 1 : 0);
}

/* Whether a box of space, given by its middle and half its size, shows in the
 * window of a view: 0 no, 1 perhaps or in part, 2 well inside the picture,
 * together with everything up to `more` around it. */
static int in_window(struct SeenView* sv, int* mid, int* half, int more){
  int p[3];
  int e[3];
  int around[3];
  int a = mid[0] - sv->eye.pos[0];
  int b = mid[1] - sv->eye.pos[1];
  int c = mid[2] - sv->eye.pos[2];
  for (int r = 0; r < 3; r++){
    int* m = sv->eye.m[r];
    int m0 = m[0];
    int m1 = m[1];
    int m2 = m[2];
    p[r] = M30(a, m0) + M30(b, m1) + M30(c, m2);
    if (m0 < 0) m0 = -m0;
    if (m1 < 0) m1 = -m1;
    if (m2 < 0) m2 = -m2;
    e[r] = M30(half[0], m0) + M30(half[1], m1) + M30(half[2], m2) + 16;
    around[r] = M30(more, m0 + m1 + m2);                   /* a sum of less than 2 */
  }
  int close = p[2] - e[2];
  int far = p[2] + e[2];
  if (far < NEAR) return 0;
  /* Each side of the window is a plane through the eye. */
  int left = (p[0] - e[0]) * FOCAL;
  int right = (p[0] + e[0]) * FOCAL;
  int top = (p[1] - e[1]) * FOCAL;
  int bottom = (p[1] + e[1]) * FOCAL;
  int k = sv->x0 - SCR_CX;
  if (right < k * (k < 0 ? far : close)) return 0;
  k = sv->x1 - SCR_CX;
  if (left > k * (k < 0 ? close : far)) return 0;
  k = sv->y0 - SCR_CY;
  if (bottom < k * (k < 0 ? far : close)) return 0;
  k = sv->y1 - SCR_CY;
  if (top > k * (k < 0 ? close : far)) return 0;
  close -= around[2];
  if (close < NEAR) return 1;
  k = close * 4 * FOCAL;
  if (close > 2*ONE_M) k = close * 2 * FOCAL;
  k -= around[0] * FOCAL;
  if (left < -k || right > k) return 1;
  k = (close + (close >> 1) - around[1]) * FOCAL;
  return top >= -k && bottom <= k ? 2 : 1;
}

int model_seen(int* lo, int* hi, int more){
  int bits[16];
  int mid[3];
  int half[3];
  int mask = 0;
  int cx1 = (hi[0] - 1) >> 16;
  int cy1 = (hi[1] - 1) >> 16;
  int cz1 = (hi[2] - 1) >> 16;
  int slot = SLOT_OF(lo[0]);
  tame = 0;
  ahead = 0;
  for (int i = 0; i < 16; i++) bits[i] = 0;
  for (int z = lo[2] >> 16; z <= cz1; z++){
    for (int y = lo[1] >> 16; y <= cy1; y++){
      for (int x = lo[0] >> 16; x <= cx1; x++){
        struct LevelBox* b = level_box(x, y, z);
        if (!b) continue;
        bits[b->id >> 5] |= 1 << (b->id & 31);
        if (b->hi[0] <= cx1) x = b->hi[0] - 1;
        else break;
      }
    }
  }
  for (int i = 0; i < 3; i++){
    half[i] = (hi[i] - lo[i] + 1) >> 1;
    mid[i] = lo[i] + half[i];
  }
  for (int v = 0; v < fr->nviews; v++){
    struct SeenView* sv = &seen_views[v];
    int any = 0;
    if (sv->slot != slot) continue;
    for (int i = 0; i < 16; i++) any |= sv->box_bits[i] & bits[i];
    if (!any) continue;
    /* What is seen through a cleft begins at the plane of its other end. */
    int front = sv->door >= 0 ? before(sv->door, sv->door_at, lo, hi, more) : 2;
    if (!front) continue;
    int inside = in_window(sv, mid, half, more);
    if (!inside) continue;
    mask |= 1 << v;
    if (inside == 2) tame |= 1 << v;
    if (front == 2) ahead |= 1 << v;
  }
  return mask;
}

/* A world vector (Q30) in the axes of the shape. */
static void turn(int* v, int* to){
  int a = v[0];
  int b = v[1];
  int c = v[2];
  int* m = here->m[0];
  to[0] = (MULH(a, m[0]) + MULH(b, m[1]) + MULH(c, m[2])) << 2;
  to[1] = (MULH(a, m[3]) + MULH(b, m[4]) + MULH(c, m[5])) << 2;
  to[2] = (MULH(a, m[6]) + MULH(b, m[7]) + MULH(c, m[8])) << 2;
}

/* Three words, as of a vector. */
static void copy3(int* from, int* to){
  to[0] = from[0];
  to[1] = from[1];
  to[2] = from[2];
}

/* Two words, as of a point of the picture. */
static void copy2(int* from, int* to){
  to[0] = from[0];
  to[1] = from[1];
}

/* Cut off everything behind a plane, given as to before(). */
static void add_plane(struct SeenView* sv, int dir, int at){
  int a = dir >> 1;
  int s = (dir & 1) ? -1 : 1;
  int* p = plane[nplanes++];
  for (int r = 0; r < 3; r++) p[r] = s * sv->eye.m[r][a];
  p[3] = sized(s * (at - sv->eye.pos[a]), -cur_scale);
}

void model_enter(int view){
  struct SeenView* sv = &seen_views[view];
  struct View* v = &fr->view[view];
  int* m = here->pos;
  int a = sv->eye.pos[0] - m[0];
  int b = sv->eye.pos[1] - m[1];
  int c = sv->eye.pos[2] - m[2];
  cur = view;
  easy = (tame >> view) & 1;
  cur_scale = here->scale;
  near = sized(NEAR, -cur_scale);
  if (here->turned){
    m = here->m[0];
    a <<= 2;
    b <<= 2;
    c <<= 2;
    eye[0] = MULH(a, m[0]) + MULH(b, m[1]) + MULH(c, m[2]);
    eye[1] = MULH(a, m[3]) + MULH(b, m[4]) + MULH(c, m[5]);
    eye[2] = MULH(a, m[6]) + MULH(b, m[7]) + MULH(c, m[8]);
    turn(sv->eye.m[0], axes[0]);
    turn(sv->eye.m[1], axes[1]);
    turn(sv->eye.m[2], axes[2]);
    turn(v->d0, ray0);
    turn(v->dx, rayx);
    turn(v->dy, rayy);
  } else {
    eye[0] = a;
    eye[1] = b;
    eye[2] = c;
    copy3(sv->eye.m[0], axes[0]);
    copy3(sv->eye.m[1], axes[1]);
    copy3(sv->eye.m[2], axes[2]);
    copy3(v->d0, ray0);
    copy3(v->dx, rayx);
    copy3(v->dy, rayy);
  }
  if (cur_scale) for (int i = 0; i < 3; i++) eye[i] = sized(eye[i], -cur_scale);
  nplanes = 0;
  if (!((ahead >> view) & 1)) add_plane(sv, sv->door, sv->door_at);
  if (clip_to >= 0) add_plane(sv, cleft[clip_to].dir ^ 1, cleft[clip_to].pos[cleft[clip_to].dir >> 1]);
}

/* The polygon loop[] of n corners, counterclockwise as seen (in a mirror: the
 * other way round), as a new entry of the display list. Returns 0 if no pixel of
 * the view is in it. */
static struct Poly* screen_poly(int n){
  struct Frame* f = fr;
  struct SeenView* sv = &seen_views[cur];
  int x0 = 1073741824;
  int x1 = -1073741824;
  int y0 = 1073741824;
  int y1 = -1073741824;
  int xa = 0;
  int ya = 0;
  int* p = loop[0];
  for (int i = n; i > 0; i--){
    xa = p[0];
    ya = p[1];
    p += 2;
    if (xa < x0) x0 = xa;
    if (xa > x1) x1 = xa;
    if (ya < y0) y0 = ya;
    if (ya > y1) y1 = ya;
  }
  /* A pixel belongs to the polygon if its centre does. */
  y0 = (y0 + 2047) >> 12;
  y1 = (y1 + 2047) >> 12;
  x0 >>= 12;
  x1 = (x1 >> 12) + 1;
  if (y0 < sv->y0) y0 = sv->y0;
  if (y1 > sv->y1) y1 = sv->y1;
  if (x0 < sv->x0) x0 = sv->x0;
  if (x1 > sv->x1) x1 = sv->x1;
  if (y0 >= y1 || x0 >= x1 || f->npolys == MAX_POLYS) return 0;
  struct Poly* out = &f->poly[f->npolys];
  struct ScreenEdge* left = out->edge;
  struct ScreenEdge right[MAX_POLY_EDGES];
  struct ScreenEdge* r = right;
  int nleft = 0;
  int nright = 0;
  /* Side by side, beginning with the one from the last corner to the first. */
  p = loop[0];
  for (int i = n; i > 0; i--){
    int x = xa;
    int y = ya;
    xa = p[0];
    ya = p[1];
    p += 2;
    int dx = xa - x;
    int dy = ya - y;
    int down = dy > 0;
    if (!down){
      dy = -dy;
      dx = -dx;
      x = xa;
      y = ya;
    }
    /* Level edges only bound the rows, which y0 and y1 do already. */
    if (dy < 16) continue;
    int wide = dx < 0 ? -dx : dx;
    if ((wide >> 10) >= dy || nleft + nright == MAX_POLY_EDGES - 1) continue;
    int slope;
    if (wide < 524288){
      slope = (dx << 12) / dy;
    } else {
      int q = dx / dy;
      int rest = dx - q * dy;
      slope = (q << 12) + (dy < 524288 ? (rest << 12) / dy : (rest << 8) / (dy >> 4));
    }
    /* Move it from the corner to the middle of row 0. */
    y = 2048 - y;
    x += ((MULH(slope, y) << 20) | ((unsigned)(slope * y) >> 12)) + 2047;
    if (down != sv->flipped){
      left->x0 = x;
      left->slope = slope;
      left++;
      nleft++;
    } else {
      r->x0 = x;
      r->slope = slope;
      r++;
      nright++;
    }
  }
  /* A sliver may have none but level edges on one side. */
  if (nleft == 0){
    left->x0 = x0 << 12;
    left->slope = 0;
    left++;
    nleft++;
  }
  r = right;
  if (nright == 0){
    r->x0 = x1 << 12;
    r->slope = 0;
    nright++;
  }
  out->nleft = nleft;
  out->nright = nright;
  for (int i = nright; i > 0; i--){
    left->x0 = r->x0;
    left->slope = r->slope;
    left++;
    r++;
  }
  out->x0 = x0;
  out->x1 = x1;
  out->y0 = y0;
  out->y1 = y1;
  f->npolys++;
  return out;
}

/* a / b as a Q30 fraction; 0 <= a <= b, b > 0. */
static int fraction(int a, int b){
  int s = CLZ(b) - 1;
  a <<= s;
  b <<= s;
  int d = b >> 15;
  int q = a / d;
  /* One more step for the low half: what is left over after q * b / 2^15, no
   * more than 2^16 + 4. */
  int rest = a - (MULH(q << 15, b) << 2);
  return (q << 15) + (((rest << 14) / d) << 1);
}

/* Keep the part of corner[from] where off[] is not negative. */
static int cut_poly(int from, int n){
  int* p = corner[from][0];
  int* out = corner[1 - from][0];
  int* d = off;
  int m = 0;
  d[n] = d[0];
  copy3(p, p + 3*n);
  for (int i = n; i > 0; i--){
    int a = d[0];
    int b = d[1];
    if (a >= 0){
      out[0] = p[0];
      out[1] = p[1];
      out[2] = p[2];
      out += 3;
      m++;
    }
    if ((a ^ b) < 0 && m < MAX_CORNERS - 2){
      /* Always from the inside out, so both sides of an edge agree. */
      int* in = p + 3;
      int* to = p;
      int t;
      if (a >= 0){
        in = p;
        to = p + 3;
        t = fraction(a, a - b);
      } else {
        t = fraction(b, b - a);
      }
      out[0] = in[0] + M30(to[0] - in[0], t);
      out[1] = in[1] + M30(to[1] - in[1], t);
      out[2] = in[2] + M30(to[2] - in[2], t);
      out += 3;
      m++;
    }
    p += 3;
    d++;
  }
  return m;
}

#define OUT_NEAR 1
#define OUT_FAR_OFF 31               /* 1, 2, 4, 8, 16: cannot be projected as it is */

/* Which limits a corner is beyond. The last four are the edges of the screen. */
static int outcode(int x, int y, int z){
  int code = z < near ? OUT_NEAR : 0;
  int wide = z << 2;
  int tall = z + (z >> 1);
  if (x > wide) code |= 2;
  if (x < -wide) code |= 4;
  if (y > tall) code |= 8;
  if (y < -tall) code |= 16;
  if (x > z) code |= 32;
  if (x < -z) code |= 64;
  tall = z - (z >> 2);
  if (y > tall) code |= 128;
  if (y < -tall) code |= 256;
  return code;
}

/* Where a point before the eye, within the limits that outcode() checks, is on
 * the screen. */
static void project(int* p, int* to){
  int z = p[2];
  int s = CLZ(z) - 3;
  /* 2^46 / z, z scaled to 31 bits; then x * FOCAL / z in Q12. */
  int k = (2147483647 / ((z << (s + 2)) >> 15)) * FOCAL;
  to[0] = MULH(p[0] << s, k) + CENTRE_X;
  to[1] = MULH(p[1] << s, k) + CENTRE_Y;
}

/* How far each of n corners is before a plane, into off[]. Returns 0 if none
 * is behind it. */
static int measure(int* q, int* p, int n){
  int a = q[0];
  int b = q[1];
  int c = q[2];
  int d = q[3];
  int* to = off;
  int neg = 0;
  for (int i = n; i > 0; i--){
    int o = M30(p[0], a) + M30(p[1], b) + M30(p[2], c) - d;
    p += 3;
    *to++ = o;
    neg |= o;
  }
  return neg < 0;
}

/* Turn the polygon in corner[0], n corners counterclockwise as seen, into a
 * new screen polygon. Returns 0 if none of it shows. */
static struct Poly* outline(int n){
  int any = 0;
  int at = 0;
  if (!easy){
    int all = 511;
    int* p = corner[0][0];
    for (int i = n; i > 0; i--){
      int c = outcode(p[0], p[1], p[2]);
      p += 3;
      all &= c;
      any |= c;
    }
    if (all) return 0;
  }
  for (int k = 0; k < nplanes; k++){
    if (!measure(plane[k], corner[at][0], n)) continue;
    n = cut_poly(at, n);
    at = 1 - at;
    if (n < 3) return 0;
  }
  if (any & OUT_FAR_OFF) for (int k = 0; k < 5; k++){
    if (!(any & (1 << k))) continue;
    int* p = corner[at][0];
    for (int i = 0; i < n; i++){
      int z = p[2];
      if (k == 0) off[i] = z - near;
      else if (k == 1) off[i] = (z << 2) - p[0];
      else if (k == 2) off[i] = (z << 2) + p[0];
      else if (k == 3) off[i] = z + (z >> 1) - p[1];
      else off[i] = z + (z >> 1) + p[1];
      p += 3;
    }
    n = cut_poly(at, n);
    at = 1 - at;
    if (n < 3) return 0;
  }
  int* p = corner[at][0];
  int* to = loop[0];
  for (int i = n; i > 0; i--){
    if (p[2] < near) p[2] = near;
    project(p, to);
    p += 3;
    to += 2;
  }
  return screen_poly(n);
}

/* The plane of a flat piece: rays along its normal and 1/distance, this in
 * metres of the world. Far less than 1/16 m from the eye both are scaled up, to
 * keep 1/distance in range. */
static int norm0;
static int normx;
static int normy;
static int norm_inv;
static int norm_dist;                /* in the shape's measure */

/* Set those for the plane at coordinate `at` along an axis of the shape.
 * Returns 0 if the eye is too close to it to see any of it. */
static int face_plane(int axis, int at){
  int d = at - eye[axis];
  int use = d < 0 ? -d : d;
  if (use < 64) return 0;
  norm_dist = use;
  int lz = CLZ(use);
  int up = lz - 19 - cur_scale;
  if (up < 0) up = 0;
  int s = lz - 4 - cur_scale - up;
  unsigned inv = 4294967295u / (((unsigned)use << lz) >> 15);
  inv = s >= 0 ? inv << s : inv >> -s;
  norm_inv = d < 0 ? -(int)inv : (int)inv;
  norm0 = ray0[axis] << up;
  normx = rayx[axis] << up;
  normy = rayy[axis] << up;
  return 1;
}

/* Smaller sizes of a picture for pieces further away: a pixel covers
 * z^3 / (25 distance) texels. z_mid is the depth of the piece. */
static int pick_mip(int z_mid){
  int z = (z_mid < near ? near : z_mid) >> 10;
  int t = z * z / ((norm_dist >> 10) + 1);
  if (t > 300000) return 3;
  t *= z;
  return t < 229000 ? 0 : (t < 1060000 ? 1 : (t < 3600000 ? 2 : 3));
}

/* Channel by channel: colour (4 bits) times light (0..255). */
static int lit_color(int c, int* l){
  int r = ((c & 15) * (l[0] + 1)) >> 8;
  int g = (((c >> 4) & 15) * (l[1] + 1)) >> 8;
  int b = ((c >> 8) * (l[2] + 1)) >> 8;
  return r | (g << 4) | (b << 8);
}

/* Give the newest polygon to the current view: one that adds light, or one
 * that hides what is behind it. */
static void add_glow(struct Poly* p){
  p->next = glow_head[cur];
  glow_head[cur] = fr->npolys - 1;
}

/* Put the newest polygon in front of the current view's solid ones. */
static void add_solid(struct Poly* p){
  p->next = solid_head[cur];
  solid_head[cur] = fr->npolys - 1;
}

/* Give a polygon the plane face_plane() found and, for a skin that is not a
 * picture, its colour. */
static void paint_flat(struct Poly* p, int skin, int side){
  int kind = (skin >> 16) & 7;
  int c = skin & 4095;
  p->r0[0] = norm0;
  p->rx[0] = normx;
  p->ry[0] = normy;
  p->plane.inv = norm_inv;
  p->plane.ds = MULH(normx, norm_inv);
  if (kind == 0) return;
  if (kind >= 3){
    p->fill = kind == 3 ? FILL_GLOW : FILL_DARK;
    p->color = c;
    add_glow(p);
  } else {
    p->fill = FILL_FLAT;
    p->color = kind == 1 ? lit_color(c, lit_side(side)) : c;
    add_solid(p);
  }
}

/* The same for a picture. ua and va are the axes it runs along; ku, kv (Q30,
 * signed) texels per 1/32 m; ou, ov the coordinates of its lower left corner. */
static void paint_picture(struct Poly* p, int skin, int side, int z_mid, int ua, int va, int ku, int kv, int ou, int ov){
  int pic = skin & 255;
  int mip = pick_mip(z_mid);
  int strip = pic;
  int shade = 15;
  paint_flat(p, 0, side);
  if (pic >= PIC_SHINING){
    strip = PIC_SHINING + ((pic - PIC_SHINING) >> 4);
    shade = (pic - PIC_SHINING) & 15;
  } else if (!(skin & SKIN_SHINE)){
    int* l = lit_side(side);
    shade = (l[0]*3 + l[1]*6 + l[2]) / 160;
    if (shade > 15) shade = 15;
  }
  p->mip = mip;
  p->r0[1] = MULH(ray0[ua], ku) << 2;
  p->rx[1] = MULH(rayx[ua], ku) << 2;
  p->ry[1] = MULH(rayy[ua], ku) << 2;
  p->r0[2] = MULH(ray0[va], kv) << 2;
  p->rx[2] = MULH(rayx[va], kv) << 2;
  p->ry[2] = MULH(rayy[va], kv) << 2;
  /* A quarter of a texel is kept clear along the border of the picture, so
   * that rounding cannot reach what lies beside it. */
  int u = (M30(eye[ua] - ou, ku) << 5) + 16384;
  int v = (M30(eye[va] - ov, kv) >> 1) + 256;
  p->plane.axis = 0;
  p->plane.u_axis = 1;
  p->plane.v_axis = 2;
  p->plane.textured = 11 - cur_scale;
  p->plane.u0[mip] = (u >> mip) + ((mip_col[mip] + shade * (PIC_SIDE >> mip)) << 16);
  p->plane.v0[mip] = (v >> mip) + (int)(strips + strip * STRIP_BYTES + mip_row[mip] * ATLAS_PITCH);
  if (pic >= PIC_FIELD && pic < PIC_FILM_TEAL){
    p->fill = FILL_TEXGLOW;
    add_glow(p);
  } else {
    p->fill = FILL_TEX;
    add_solid(p);
  }
}

/* 63/64 of `fit` texels over `size`, in the unit of paint_picture(); not more
 * than 64 texels to the metre. */
static int stretch(int fit, int size){
  unsigned k = ((unsigned)fit << 26) / (unsigned)size;
  if (k > 66000) k = 66000;
  return (k - (k >> 6)) << 15;
}

#define TEXEL_PER_TEXEL 1056964608   /* the same for a picture at its own size */

/* Cut the shape across `axis` at a place, and work out what that adds to a
 * corner's coordinates in the current view. */
static void add_cut(int axis, int at){
  int i = cuts[axis]++;
  int d = at - eye[axis];
  cut_at[axis][i] = at;
  cut_view[axis][i][0] = M30(d, axes[0][axis]);
  cut_view[axis][i][1] = M30(d, axes[1][axis]);
  cut_view[axis][i][2] = M30(d, axes[2][axis]);
}

/* Set corner i of the polygon from its place among the cuts along each axis. */
static void set_corner(int i, int* a, int* b, int* c){
  int* p = corner[0][i];
  p[0] = a[0] + b[0] + c[0];
  p[1] = a[1] + b[1] + c[1];
  p[2] = a[2] + b[2] + c[2];
}

/* Side d of a block with a picture that repeats every metre, counted from the
 * low end, and is cut there. */
static void tiled_side(int d, int* lo, int* hi, int skin){
  int a = d >> 1;
  int ua = a == 0 ? 1 : 0;
  int va = a == 2 ? 1 : 2;
  int mirrored = d == 1 || d == 2 || d == 5;       /* the picture's u runs down the axis */
  int flip = mirrored != ((skin & SKIN_FLIP) != 0);
  cuts[a] = 0;
  add_cut(a, (d & 1) ? lo[a] : hi[a]);
  for (int k = 0; k < 2; k++){
    int b = k ? va : ua;
    cuts[b] = 0;
    for (int at = lo[b]; at < hi[b] && cuts[b] < MAX_CUTS - 1; at += ONE_M) add_cut(b, at);
    add_cut(b, hi[b]);
  }
  for (int j = 0; j < cuts[va] - 1; j++){
    for (int i = 0; i < cuts[ua] - 1; i++){
      int first = mirrored ? i + 1 : i;
      int second = mirrored ? i : i + 1;
      set_corner(0, cut_view[a][0], cut_view[ua][first], cut_view[va][j]);
      set_corner(1, cut_view[a][0], cut_view[ua][second], cut_view[va][j]);
      set_corner(2, cut_view[a][0], cut_view[ua][second], cut_view[va][j+1]);
      set_corner(3, cut_view[a][0], cut_view[ua][first], cut_view[va][j+1]);
      int z_mid = (corner[0][0][2] + corner[0][2][2]) >> 1;
      struct Poly* p = outline(4);
      if (!p) continue;
      /* The far end of a mirrored picture that was cut short lies beyond the
       * block. */
      int ou = cut_at[ua][i] + (flip ? ONE_M : 0);
      paint_picture(p, skin, d, z_mid, ua, va, flip ? -TEXEL_PER_TEXEL : TEXEL_PER_TEXEL, TEXEL_PER_TEXEL, ou, cut_at[va][j]);
    }
  }
}

/* Work out the eight corners of a block, and whether it is cut by one of the
 * planes or a limit of projection: 0 no, 1 yes, -1 if none of it shows. */
static int block_corners(int* lo, int* hi){
  int edge[3][3];
  int a = (lo[0] - eye[0]) << 2;
  int b = (lo[1] - eye[1]) << 2;
  int c = (lo[2] - eye[2]) << 2;
  int xs = (hi[0] - lo[0]) << 2;
  int ys = (hi[1] - lo[1]) << 2;
  int zs = (hi[2] - lo[2]) << 2;
  int* m = axes[0];
  int* v = vert[0];
  int* e = edge[0];
  for (int r = 3; r > 0; r--){
    int m0 = m[0];
    int m1 = m[1];
    int m2 = m[2];
    /* The low corner, and what each edge adds. */
    int at = MULH(a, m0) + MULH(b, m1) + MULH(c, m2);
    int dx = MULH(xs, m0);
    int dy = MULH(ys, m1);
    int dz = MULH(zs, m2);
    e[0] = dx;
    e[3] = dy;
    e[6] = dz;
    v[0] = at;
    v[3] = at + dx;
    at += dy;
    v[6] = at;
    v[9] = at + dx;
    at += dz;
    v[18] = at;
    v[21] = at + dx;
    at -= dy;
    v[12] = at;
    v[15] = at + dx;
    m += 3;
    v++;
    e++;
  }
  int clip = 0;
  if (!easy){
    int all = 511;
    int any = 0;
    v = vert[0];
    for (int i = 8; i > 0; i--){
      int o = outcode(v[0], v[1], v[2]);
      v += 3;
      all &= o;
      any |= o;
    }
    if (all) return -1;
    if (any & OUT_FAR_OFF) clip = 1;
  }
  for (int k = 0; k < nplanes; k++){
    int* q = plane[k];
    int q0 = q[0];
    int q1 = q[1];
    int q2 = q[2];
    v = vert[0];
    /* How far the last and the first corner are before it. */
    int low = M30(v[0], q0) + M30(v[1], q1) + M30(v[2], q2) - q[3];
    int high = low;
    e = edge[0];
    for (int i = 3; i > 0; i--){
      int s = M30(e[0], q0) + M30(e[1], q1) + M30(e[2], q2);
      e += 3;
      if (s < 0) low += s;
      else high += s;
    }
    if (high < 0) return -1;
    if (low < 0) clip = 1;
  }
  return clip;
}

void model_block(int* lo, int* hi, int* skin){
  /* Sides that face the eye: at most one along each axis. */
  int face[3];
  int nfaces = 0;
  int need = 0;
  for (int a = 0; a < 3; a++){
    int d = a*2;
    int at = eye[a];
    if (at < lo[a]) d++;
    else if (at <= hi[a]) continue;
    if (skin[d] == SKIN_NONE) continue;
    face[nfaces++] = d;
    need |= side_uses[d];
  }
  if (!nfaces) return;
  int clip = block_corners(lo, hi);
  if (clip < 0) return;
  if (!clip){
    int* v = vert[0];
    int* to = pix[0];
    for (; need; need >>= 1){
      if (need & 1) project(v, to);
      v += 3;
      to += 2;
    }
  }

  for (int f = 0; f < nfaces; f++){
    int d = face[f];
    int axis = d >> 1;
    int s = skin[d];
    if (!face_plane(axis, (d & 1) ? lo[axis] : hi[axis])) continue;
    int ua = axis == 0 ? 1 : 0;
    int va = axis == 2 ? 1 : 2;
    int is_pic = (s & 458752) == 0;
    int fit = is_pic ? fit_texels[s & 255] : 0;
    if (is_pic && !fit && (hi[ua] - lo[ua] > ONE_M || hi[va] - lo[va] > ONE_M)){
      tiled_side(d, lo, hi, s);
      continue;
    }
    int* use = side_corner + d*4;
    struct Poly* p;
    if (clip){
      copy3(vert[use[0]], corner[0][0]);
      copy3(vert[use[1]], corner[0][1]);
      copy3(vert[use[2]], corner[0][2]);
      copy3(vert[use[3]], corner[0][3]);
      p = outline(4);
    } else {
      copy2(pix[use[0]], loop[0]);
      copy2(pix[use[1]], loop[1]);
      copy2(pix[use[2]], loop[2]);
      copy2(pix[use[3]], loop[3]);
      p = screen_poly(4);
    }
    if (!p) continue;
    if (!is_pic){
      paint_flat(p, s, d);
      continue;
    }
    int ku = TEXEL_PER_TEXEL;
    int kv = TEXEL_PER_TEXEL;
    if (fit){
      ku = stretch(fit, hi[ua] - lo[ua]);
      kv = stretch(fit, hi[va] - lo[va]);
    }
    int ou = lo[ua];
    if ((d == 1 || d == 2 || d == 5) != ((s & SKIN_FLIP) != 0)){
      ku = -ku;
      ou = fit ? hi[ua] : ou + ONE_M;
    }
    paint_picture(p, s, d, (vert[use[0]][2] + vert[use[2]][2]) >> 1, ua, va, ku, kv, ou, lo[va]);
  }
}

void model_flat(int at, int pts[][2], int n, int skin, int* frame){
  if (eye[0] <= at || !face_plane(0, at)) return;
  int z_mid = 0;
  int d = at - eye[0];
  int x = M30(d, axes[0][0]);
  int y = M30(d, axes[1][0]);
  int z = M30(d, axes[2][0]);
  for (int i = 0; i < n; i++){
    int b = pts[i][0] - eye[1];
    int c = pts[i][1] - eye[2];
    int* p = corner[0][i];
    p[0] = x + M30(b, axes[0][1]) + M30(c, axes[0][2]);
    p[1] = y + M30(b, axes[1][1]) + M30(c, axes[1][2]);
    p[2] = z + M30(b, axes[2][1]) + M30(c, axes[2][2]);
    z_mid += p[2];
  }
  struct Poly* p = outline(n);
  if (!p) return;
  if (!frame){
    paint_flat(p, skin, 0);
    return;
  }
  int fit = fit_texels[skin & 255];
  paint_picture(p, skin, 0, z_mid / n, 1, 2, stretch(fit, frame[2] - frame[0]), stretch(fit, frame[3] - frame[1]), frame[0], frame[1]);
}

/* A polygon in the current view whose corners, all easy to project, are
 * already on the screen, in the plane x = at of the shape. */
static void ring_piece(int skin){
  struct Poly* p = screen_poly(4);
  if (p) paint_flat(p, skin, 0);
}

void model_rings(int at, int pts[][2], int n, int nrings, int* skin, int* other, int which){
  int s[MAX_RING_POINTS][2];
  if (eye[0] <= at) return;
  if (!easy || nplanes){
    /* Piece by piece, clipped. */
    int q[4][2];
    for (int r = 0; r + 1 < nrings; r++) for (int i = 0; i < n; i++){
      int j = i + 1 == n ? 0 : i + 1;
      for (int k = 0; k < 2; k++){
        q[0][k] = pts[(r+1)*n + i][k];
        q[1][k] = pts[(r+1)*n + j][k];
        q[2][k] = pts[r*n + j][k];
        q[3][k] = pts[r*n + i][k];
      }
      model_flat(at, q, 4, ((which >> i) & 1) ? other[r] : skin[r], 0);
    }
    return;
  }
  if (!face_plane(0, at)) return;
  int d = at - eye[0];
  int x = M30(d, axes[0][0]);
  int y = M30(d, axes[1][0]);
  int z = M30(d, axes[2][0]);
  for (int i = 0; i < n * nrings; i++){
    int b = pts[i][0] - eye[1];
    int c = pts[i][1] - eye[2];
    int v[3];
    v[0] = x + M30(b, axes[0][1]) + M30(c, axes[0][2]);
    v[1] = y + M30(b, axes[1][1]) + M30(c, axes[1][2]);
    v[2] = z + M30(b, axes[2][1]) + M30(c, axes[2][2]);
    project(v, s[i]);
  }
  for (int r = 0; r + 1 < nrings; r++){
    int* in = s[r*n];
    int* out = s[(r+1)*n];
    for (int i = 0; i < n; i++){
      int j = i + 1 == n ? 0 : i + 1;
      copy2(out + 2*i, loop[0]);
      copy2(out + 2*j, loop[1]);
      copy2(in + 2*j, loop[2]);
      copy2(in + 2*i, loop[3]);
      ring_piece(((which >> i) & 1) ? other[r] : skin[r]);
    }
  }
}

#define SPARK_FAR (16 * ONE_M)       /* where a spark is but a tenth of a pixel wide */

void model_spark(int* pos, int half, int color){
  struct LevelBox* box = level_box_at(pos[0], pos[1], pos[2]);
  if (!box) return;
  for (int v = 0; v < fr->nviews; v++){
    struct SeenView* sv = &seen_views[v];
    int seen[3];
    int spot[2];
    if (sv->slot != box->slot || !(sv->box_bits[box->id >> 5] & (1 << (box->id & 31))) || fr->npolys == MAX_POLYS) continue;
    int a = (pos[0] - sv->eye.pos[0]) << 2;
    int b = (pos[1] - sv->eye.pos[1]) << 2;
    int c = (pos[2] - sv->eye.pos[2]) << 2;
    int* m = sv->eye.m[0];
    int z = MULH(a, m[6]) + MULH(b, m[7]) + MULH(c, m[8]);
    if (z < 8192 || z > (sv->small ? SPARK_FAR / 4 : SPARK_FAR)) continue;
    int x = MULH(a, m[0]) + MULH(b, m[1]) + MULH(c, m[2]);
    if (x > z || x < -z) continue;
    int y = MULH(a, m[3]) + MULH(b, m[4]) + MULH(c, m[5]);
    if (y > z || y < -z) continue;
    /* Not one between the eye and the cleft it looks out of. */
    if (sv->door >= 0 && !before(sv->door, sv->door_at, pos, pos, 0)) continue;
    seen[0] = x;
    seen[1] = y;
    seen[2] = z;
    project(seen, spot);
    int size = fx_clamp(((half * FOCAL) / (z >> 6)) << (sv->small ? 4 : 6), 2048, 10240);
    int y0 = fx_max((spot[1] - size + 2047) >> 12, sv->y0);
    int y1 = fx_min((spot[1] + size + 2047) >> 12, sv->y1);
    int x0 = fx_max((spot[0] - size + 2047) >> 12, sv->x0);
    int x1 = fx_min((spot[0] + size + 2047) >> 12, sv->x1);
    if (x0 >= x1 || y0 >= y1) continue;
    struct Poly* p = &fr->poly[fr->npolys++];
    p->nleft = 1;
    p->nright = 1;
    p->edge[0].x0 = x0 << 12;
    p->edge[0].slope = 0;
    p->edge[1].x0 = x1 << 12;
    p->edge[1].slope = 0;
    p->x0 = x0;
    p->x1 = x1;
    p->y0 = y0;
    p->y1 = y1;
    /* A plane square to the line of sight: 1/z is the same all over. */
    p->r0[0] = sv->small ? UNIT30 / 4 : UNIT30;
    p->rx[0] = 0;
    p->ry[0] = 0;
    p->plane.inv = (2147483647 / (z >> 4)) << 8;
    p->plane.ds = 0;
    p->fill = FILL_GLOW;
    p->color = color;
    p->next = glow_head[v];
    glow_head[v] = fr->npolys - 1;
  }
}
