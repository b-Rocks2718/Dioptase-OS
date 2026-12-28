/* What shines by itself: glows, sparks, strokes of light in the air. Everything is added to
 * the picture (dust covers it), hidden by what is nearer. */
#include "fx.h"
#include "plat.h"
#include "frame.h"
#include "span.h"

/* How bright a glow is at 64 steps of the squared distance from its middle, 0..16. */
static unsigned char fall[64];

/* Sample the softened inverse-square falloff once at startup. */
int glow_init(void){
  for (int k = 0; k < 64; ++k) fall[k] = (unsigned char)((64 - k) * (64 - k) * 16 / (16 + k) >> 8);
  return 0;
}

/* Add a colour to a pixel; a channel that is full stays full. */
unsigned short light_add(unsigned pixel, unsigned colour){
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
static void to_eye(int px, int py, int pz, int over, int* cx, int* cy, int* cz){
  if (over == 2){
    *cx = -(py >> 4);
    *cy = pz >> 4;
    *cz = px >> 4;
  } else {
    struct Vertex v;
    eye_point(&v,px,py,pz);
    *cx = v.x*16;
    *cy = -v.y*16;
    *cz = v.z*16;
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
  to_eye(px, py, pz, over, &cx, &cy, &cz);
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
  int deep_in = g->kind == GLOW_RING ? 40 * 64 : 0;      /* nearer the middle than the root of this a ring shows nothing */
  int y0 = fx_max(row0, (y - r + 7) >> 4);
  int y1 = fx_min(row1, ((y + r + 7) >> 4));
  int x0 = fx_max(0, (x - r + 7) >> 4);
  int x1 = fx_min(VIEW_W, (x + r + 7) >> 4);
  if (y0 >= y1 || x0 >= x1) return;
  int k2 = 16384 / r;                /* so that the squares of distances are 64 * 64 at the rim */
  /* Distant points touch fewer pixels than the cost of a shade table. */
  int small = r <= 64 && g->kind == GLOW_ROUND;
  if (!small && g->kind != GLOW_SMOKE)
    for (int k = 0; k < 64; ++k) shade[k] = dimmed(g->colour, g->kind == GLOW_RING ? (k > 40 && k < 62 ? 16 - fx_abs(k - 52) : 0) : fall[k]);
  for (int row = y0; row < y1; ++row){
    int dy = (row * 16 + 8 - y) * k2 >> 8;
    unsigned short* pic = g_pic + row * VIEW_W;
    unsigned short* deep = g_deep + row * VIEW_W;
    int lo = x0, hi = x1, gap = x1, on = x1;
    if (r > 400){
      /* Of a large one take only the columns between its rims, and leave out the inside of a ring: the horn's rings may
       * be wider than the picture. All bounds are a step too wide; what a pixel gets is still decided below. */
      int left = 4096 - dy * dy;
      if (left <= 0) continue;
      int reach = (fx_isqrt(left) + 2) * 256 / k2;
      lo = fx_max(x0, (x - reach) >> 4);
      hi = fx_min(x1, ((x + reach) >> 4) + 1);
      left = deep_in - dy * dy;
      if (left > 9){
        reach = (fx_isqrt(left) - 2) * 256 / k2;
        gap = fx_max(lo, ((x - reach) >> 4) + 1);
        on = fx_min(hi, (x + reach) >> 4);
      }
    }
    for (int col = lo; col < hi; ++col){
      if (col == gap && on > gap) col = on;
      if (col >= hi) break;
      int dx = (col * 16 + 8 - x) * k2 >> 8;
      int k = (dx * dx + dy * dy) >> 6;
      if (k > 63 || (!g->over && deep[col] > near)) continue;
      if (g->kind == GLOW_SMOKE){
        /* A puff covers the background most at its centre. The game
         * supplies the colour of the smoke, including its age. */
        int alpha = (64-k)*(16-g->thin)*11 >> 10;
        int c = pic[col];
        int a = g->colour;
        pic[col] = ((((c & 0xf0f)*(16-alpha)+(a & 0xf0f)*alpha) >> 4) & 0xf0f)
          | ((((c & 0xf0)*(16-alpha)+(a & 0xf0)*alpha) >> 4) & 0xf0);
      } else if (small){
        if (fall[k]) pic[col] = light_add(pic[col],dimmed(g->colour,fall[k]));
      } else if (shade[k]) pic[col] = light_add(pic[col], shade[k]);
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
      g_pic[at] = g->kind == GLOW_DUST ? (unsigned short)g->colour : light_add(g_pic[at], (unsigned)g->colour);
    }
}

/* A stroke between two points of the picture, r wide to each side, brightest along its
 * middle, with nearness interpolated from near0 to near1. */
static void stroke(int x0, int y0, int near0, int x1, int y1, int near1, int r, int colour, int over, int row0, int row1){
  static unsigned shade[64];
  static int shaded = -1;            /* the colour of that table */
  int dx = x1 - x0;
  int dy = y1 - y0;
  int len = fx_hypot(dx, dy);
  int top = fx_max(row0, (fx_min(y0, y1) - r + 7) >> 4);
  int end = fx_min(row1, (fx_max(y0, y1) + r + 7) >> 4);
  int left = fx_max(0, (fx_min(x0, x1) - r + 7) >> 4);
  int right = fx_min(VIEW_W, (fx_max(x0, x1) + r + 7) >> 4);
  if (top >= end || left >= right) return;
  /* What covers has one colour. Sparks of one kind come one after the other. */
  if (!(colour & STROKE_COVERS) && colour != shaded){
    for (int k = 0; k < 64; ++k) shade[k] = dimmed(colour, k < 8 ? 16 : fall[k] + 2);
    shaded = colour;
  }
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
      g_pic[at] = colour & STROKE_COVERS ? (unsigned short)(colour & 0xFFF) : light_add(g_pic[at], shade[k]);
    }
  }
}


struct Glow lights[LIGHT_SLOTS];

/* This pool belongs to the worker, never to the shared Frame. */
void light_put(int x, int y, int z, int size, int colour, int mirrors){
  if (light_count == LIGHT_SLOTS || !colour || size <= 0) return;
  struct Glow* g = lights+light_count++;
  g->x = x; g->y = y; g->z = z;
  g->size = size;
  g->colour = colour;
  g->mirrors = mirrors;
}

/* The beam texture is an envelope along the road times the overlapping
 * lobes of the working lamps. A broken lamp leaves a notch in that edge. */
static unsigned char cone[2][4096];
static unsigned beam_col[16];        /* the channels a byte apart, as facet.s wants them */
static struct Picture beam_tex;
static int pattern[2];
static int burning[2];

/* The common two-lamp traffic pattern occupies its own slot, so the
 * player's lights do not evict it every frame. Compute the two axes
 * separately. The longitudinal envelope is independent of lamp count. */
static void focus(struct Beam* b){
  int colour = display_colour(b->colour,1,0);
  for (int k = 0; k < 16; ++k) beam_col[k] = (dimmed(colour,k)*0x1001) & 0xf0f0f;
  int slot = b->lamps == 2 && !b->left_out;
  beam_tex.palette = beam_col;
  beam_tex.level[0] = cone[slot];
  beam_tex.log2 = 6;
  if (burning[slot] == b->lamps && pattern[slot] == b->left_out) return;
  pattern[slot] = b->left_out;
  burning[slot] = b->lamps;
  int count = b->lamps;
  for (int i = 0; i < 8; ++i) if (b->left_out & (1 << i)) ++count;
  count = fx_min(count,8);
  int across[64];
  for (int x = 0; x < 64; ++x){
    int value = 0;
    for (int i = 0; i < count; ++i){
      if (b->left_out & (1 << i)) continue;
      int dx = x-12-(i*2+1)*20/count;
      value += fx_max(0,225-dx*dx);
    }
    across[x] = value;
  }
  unsigned char* out = cone[slot];
  for (int y = 0; y < 64; ++y){
    int env = fx_min(32,fx_min((y+1)*5,64-y));
    env += fx_max(0,20-fx_abs(y-16));
    for (int x = 0; x < 64; ++x){
      int k = across[x]*env/2700;
      *out++ = k > 14 ? 14 : k;
    }
  }
}

/* Where a beam lies in the picture: its left and its right edge at every
 * road sample, and how far along the texture each of these is. */
#define STRIP_NODES 64               /* 250 m, more than any lamp reaches */
struct Strip {
  int count;
  struct Vertex v[128];              /* two a node */
  int uv[STRIP_NODES];
};
static struct Strip strip;           /* for whoever draws without a crew */
/* One for each beam of the picture, for all bands. A job of the crew's
 * preparation fills it in; its writes precede the count of finished jobs,
 * and nobody draws before that is complete. NULL without a crew. */
static struct Strip* strips;

/* A stroke of the frame in the picture, cut to what can be seen, and a glow.
 * They cover rows top to end; none if that is not more. */
struct Line { int x0; int y0; int near0; int x1; int y1; int near1; int r; int top; int end; };
struct Point { int x; int y; int near; int unit; int top; int end; };
/* For all bands like the strips, filled in by the crew's preparation. */
struct Sparks {
  struct Line line[STROKES_MAX];
  struct Point point[GLOWS_MAX];
};
static struct Sparks* sparks;

/* Reserve them before the workers are forked. */
int beam_pool(void){
  strips = (struct Strip*)plat_shared_pages(BEAMS_MAX*sizeof(struct Strip));
  sparks = (struct Sparks*)plat_shared_pages(sizeof(struct Sparks));
  return strips && sparks ? 0 : -1;
}

/* Sample a strip one road interval at a time, crossing ordinary junctions
 * in either direction. Follow curvature even when the road stands on end. */
static void beam_nodes(struct Beam* b, struct Strip* to){
  to->count = 0;
  if (!b->lamps || b->reach <= 0 || (unsigned)b->edge >= (unsigned)g_region.head->nedge) return;
  int wide = g_region.edges[b->edge].flags & EDGE_WIDE;
  struct Vertex* v = to->v;
  struct Spot s;
  s.edge = b->edge;
  s.along = b->along;
  s.across = b->across;
  s.over = 0;
  s.yaw = b->way < 0 ? ANGLE_HALF : 0;
  int way = b->way;
  struct Lie l;
  int ahead[3], right[3], origin[3];
  if (wide){
    /* Recover the car centre from beam_add's sample advance, then turn
     * both the nose and the beam with the car. Keep short sections to
     * approximate the non-linear UVs of a widening beam. */
    s.along -= way*M(2);
    road_lie(&l,&s);
    lie_axes(&l,way < 0 ? ANGLE_HALF-b->yaw : b->yaw,ahead,right);
    origin[0] = l.x; origin[1] = l.y; origin[2] = l.z;
    for (int k = 0; k < 3; ++k) l.right[k] = right[k];
    way = 1;
  }
  for (int dist = 0; to->count < STRIP_NODES; dist = fx_min(b->reach,dist+SAMPLE_M)){
    if (wide){
      l.x = origin[0]+BYDIR(M(2+dist),ahead[0]);
      l.y = origin[1]+BYDIR(M(2+dist),ahead[1]);
      l.z = origin[2]+BYDIR(M(2+dist),ahead[2]);
    } else {
      if (road_cross(&s) < 0) break;
      way = fx_cos(s.yaw) < 0 ? -1 : 1;
      road_lie(&l,&s);
    }
    int width = M(1) + M(b->wide)/b->reach*dist;
    int slide = wide ? 0 : BYDIR(M(dist),fx_sin(b->yaw));
    for (int side = 0; side < 2; ++side, ++v){
      int dx = way*(slide+(side ? width : -width));
      eye_point(v,l.x+BYDIR(dx,l.right[0]),l.y+BYDIR(dx,l.right[1]),l.z+BYDIR(dx,l.right[2]));
      v->r = v->g = v->b = 0;
      project_point(v);
    }
    to->uv[to->count++] = dist*(63*32)/b->reach;
    if (dist == b->reach) break;
    s.along += way*M(fx_min(SAMPLE_M,b->reach-dist));
  }
}

/* The job of the crew's preparation for beam i, with the scene selected. */
void beam_prepare(int i){ beam_nodes(drawing->beam+i,strips+i); }

/* Lay what is seen of a beam in this band over the road. */
static void beam(struct Beam* b, struct Strip* at){
  int ready = 0;
  struct Face f;
  f.flags = FACE_BOTH | CAST_BEAM;
  f.u[0] = f.u[1] = 0;
  f.u[2] = f.u[3] = 63*32;
  f.corner[0] = 0; f.corner[1] = 2; f.corner[2] = 3; f.corner[3] = 1;
  for (int i = 0; i+1 < at->count; ++i){
    struct Vertex* v = at->v+2*i;
    if (!((v[0].outside | v[1].outside | v[2].outside | v[3].outside) & BEHIND)){
      int top = top_row*16;
      int end = end_row*16;
      if (v[0].sy < top && v[1].sy < top && v[2].sy < top && v[3].sy < top) continue;
      if (v[0].sy >= end && v[1].sy >= end && v[2].sy >= end && v[3].sy >= end) continue;
    }
    if (!ready) focus(b);
    ready = 1;
    f.v[0] = f.v[3] = at->uv[i];
    f.v[1] = f.v[2] = at->uv[i+1];
    paint_face(v,&f,&beam_tex);
  }
}

#ifndef HOST_BUILD
/* A strip already clipped to the current band. Word layout shared
 * with span_wet, including signed slope in 1/256 pixels per row. */
struct Streak {
  int first; int last;
  int slope; int len; int rad;
  int x; int y;
  int minimum; int colour;
};
/* Vertical streaks on ordinary wet ground keep their state in registers. */
void span_wet(unsigned short* pic, unsigned short* depth, unsigned char* flags, struct Streak* strip);
#endif

/* The reflected light sits in the local tangent plane of the road. The
 * long, broken streak around that point only touches wet pixels between
 * the viewer and the lamp. No cross-band depth reads are needed. */
static void reflection(struct Glow* g, struct Lie* road){
  struct Camera* c = &drawing->cam;
  int dx = g->x-road->x;
  int dy = g->y-road->y;
  int dz = g->z-road->z;
  int height = BYDIR(dx,road->up[0])+BYDIR(dy,road->up[1])+BYDIR(dz,road->up[2]);
  if (height < 0 || height > M(32)) return;
  struct Vertex v;
  eye_point(&v,g->x-BYDIR(2*height,road->up[0]),g->y-BYDIR(2*height,road->up[1]),g->z-BYDIR(2*height,road->up[2]));
  if (v.z < UNITS_PER_M) return;
  /* Keep nearby lenses even in a street full of lamps. A range limit
   * is stable across group boundaries and independent of band order. */
  if (g_effort <= 5 && v.z > (30+18*g_effort)*UNITS_PER_M) return;
  project_point(&v);
  int rad = fx_clamp(g->size*c->focal/v.z,2,24);
  int len = fx_clamp((TO_UNITS(height)+g->size)*c->focal/v.z,rad*2,96);
  if (g_effort <= 2 && len > 12) len = 12+((len-12)*(5+g_effort) >> 3);
  int x = v.sx >> 4;
  int y = v.sy >> 4;
  if (x+len+rad < 0 || x-len-rad >= VIEW_W || y+len+rad < top_row || y-len-rad >= end_row) return;
  int min_depth = v.q >> 8;
  if (min_depth < snow_limit) return;
  int colour = dimmed(g->colour,drawing->hour.wet);
  /* On a rolled camera the road normal moves across the screen. Trace
   * along that projected axis, swapping the dominant axis for steep rolls. */
  int nx = 0;
  int ny = 0;
  for (int i = 0; i < 3; ++i){
    nx += road->up[i]*c->right[i] >> 14;
    ny -= road->up[i]*c->up[i] >> 14;
  }
  int across = fx_abs(nx) > fx_abs(ny);
  int major = across ? nx : ny;
  int slope = major ? (across ? ny : nx)*256/major : 0;
  /* Only the major coordinate advances exactly one pixel per step.
   * Clip that coordinate once and intersect the thin cross-section
   * before reading material. This saves the other bands' entire streak. */
  int first = fx_max(-len,across ? -x : top_row-y);
  int last = fx_min(len,across ? VIEW_W-x : end_row-y);
  if (first >= last || (!colour && !drawing->hour.mirror)) return;
#ifndef HOST_BUILD
  if (!draw_reference && !across && !drawing->hour.mirror){
    struct Streak strip;
    strip.first = first; strip.last = last;
    strip.slope = slope; strip.len = len; strip.rad = rad;
    strip.x = x; strip.y = y;
    strip.minimum = min_depth-3; strip.colour = colour;
    span_wet(g_pic,g_deep,surface,&strip);
    return;
  }
#endif
  int stride = across ? VIEW_W : 1;
  for (int t = first; t < last; ++t){
    int falloff = 16-fx_abs(t)*16/len;
    int cx = x + (across ? t : (t*slope >> 8));
    int cy = y + (across ? (t*slope >> 8) : t);
    int lo = across ? top_row-cy : -cx;
    int hi = across ? end_row-cy : VIEW_W-cx;
    if (lo < 1-rad) lo = 1-rad;
    if (hi > rad) hi = rad;
    int i = cy*VIEW_W+cx+lo*stride;
    int step = across ? 151 : 31;
    int phase = cy*151+cx*31+lo*step;
    for (int off = lo; off < hi; ++off, i += stride, phase += step){
      if (!(surface[i] & FACE_WET) || g_deep[i]+3 < min_depth) continue;
      /* Still salt returns a point at the reflected source. Ease the
       * old broken streak away as the water settles. */
      int lake = surface[i] & MIRROR_PIXEL ? drawing->hour.mirror : 0;
      if (lake && !t && !off){
        g_pic[i] = light_add(g_pic[i],dimmed(g->colour,lake));
        continue;
      }
      if (lake == 16) continue;
      unsigned rough = (unsigned)(g_pic[i]+phase)*2654435761u;
      int noise = rough >> 28;
      int amount = (rad-fx_abs(off))*falloff*(6+noise)/(rad*24);
      if (lake) amount = amount*(16-lake) >> 4;
      g_pic[i] = light_add(g_pic[i],dimmed(colour,amount));
    }
  }
}

/* Beams and reflections light the ground before foreground figures. */
void draw_shine(void){
  if (!g_region.head || (unsigned)drawing->cam.edge >= (unsigned)g_region.head->nedge) return;
  if (band_materials & FACE_ROAD)
    for (int i = 0; i < drawing->nbeam; ++i){
      struct Strip* at = strips+i;
      if (!bands_prepared()){
        at = &strip;
        beam_nodes(drawing->beam+i,at);
      }
      beam(drawing->beam+i,at);
    }
  if (!drawing->hour.wet || !(band_materials & FACE_WET)) return;
  struct Spot s;
  struct Lie l;
  s.edge = drawing->cam.edge;
  s.along = drawing->cam.along;
  s.across = s.over = s.yaw = 0;
  road_lie(&l,&s);
  for (int i = 0; i < light_count; ++i) if (lights[i].mirrors) reflection(lights+i,&l);
}
/* Find a stroke in the picture. */
static void line_find(struct Frame* f, struct Stroke* s, struct Line* o){
  int ax;
  int ay;
  int az;
  int bx;
  int by;
  int bz;
  o->top = o->end = 0;
  to_eye(s->x0, s->y0, s->z0, s->over, &ax, &ay, &az);
  to_eye(s->x1, s->y1, s->z1, s->over, &bx, &by, &bz);
  if (az < 256 && bz < 256) return;
  if (az < 256) clip_near(&ax, &ay, &az, bx, by, bz);
  else if (bz < 256) clip_near(&bx, &by, &bz, ax, ay, az);
  int x;
  int y;
  int near;
  int unit;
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
  if (!clip_side(-dx, x + pad, &t0, &t1) || !clip_side(dx, VIEW_W * 16 + pad - x, &t0, &t1)) return;
  if (!clip_side(-dy, y + pad, &t0, &t1) || !clip_side(dy, VIEW_H * 16 + pad - y, &t0, &t1)) return;
  o->x0 = x + MULH(dx << 2, t0 << 16);
  o->y0 = y + MULH(dy << 2, t0 << 16);
  int n = near + MULH((near1 - near) << 2, t0 << 16);
  o->near0 = n + (n >> 5);
  o->x1 = x + MULH(dx << 2, t1 << 16);
  o->y1 = y + MULH(dy << 2, t1 << 16);
  n = near + MULH((near1 - near) << 2, t1 << 16);
  o->near1 = n + (n >> 5);
  o->r = r;
  o->top = (fx_min(o->y0,o->y1) - r + 7) >> 4;
  o->end = (fx_max(o->y0,o->y1) + r + 7) >> 4;
}

/* Find a glow in the picture. At speed a round one is drawn out by up to a
 * quarter of its way from the middle, up to 64 sixteenths wide. */
static void point_find(struct Frame* f, struct Glow* g, struct Point* o){
  o->top = o->end = 0;
  if (!project(f, g->x, g->y, g->z, g->over, &o->x, &o->y, &o->near, &o->unit)) return;
  int r = fx_clamp(g->size * o->unit >> 8, 64, 8192);
  int y = o->y+((o->y-VIEW_H*8)*drawing->rush >> 10);
  o->top = (fx_min(o->y,y) - r - 9) >> 4;
  o->end = (fx_max(o->y,y) + r + 23) >> 4;
}

/* The jobs of the crew's preparation: up to sixteen strokes or glows each. */
#define BUNCH 16
int glow_jobs(struct Frame* f){ return (f->strokes+BUNCH-1)/BUNCH+(f->glows+BUNCH-1)/BUNCH; }
void glow_prepare(struct Frame* f, int i){
  int lines = (f->strokes+BUNCH-1)/BUNCH;
  if (i < lines){
    for (int k = i*BUNCH; k < f->strokes && k < (i+1)*BUNCH; ++k) line_find(f,f->stroke+k,sparks->line+k);
    return;
  }
  i -= lines;
  for (int k = i*BUNCH; k < f->glows && k < (i+1)*BUNCH; ++k) point_find(f,f->glow+k,sparks->point+k);
}

/* Clip luminous strokes and point effects to this band of the picture. */
void glows_draw(struct Frame* f, int row0, int row1){
  if ((band_materials & FACE_WET) && drawing->hour.wet && g_region.head && (unsigned)drawing->cam.edge < (unsigned)g_region.head->nedge){
    struct Spot s;
    struct Lie l;
    s.edge = drawing->cam.edge;
    s.along = drawing->cam.along;
    s.across = s.over = s.yaw = 0;
    road_lie(&l,&s);
    for (int i = 0; i < f->glows; ++i) if (f->glow[i].mirrors) reflection(f->glow+i,&l);
  }
  int ready = bands_prepared();
  for (int i = 0; i < f->strokes; ++i){
    struct Stroke* s = &f->stroke[i];
    struct Line own;
    struct Line* at = &own;
    if (ready) at = sparks->line+i;
    else line_find(f,s,&own);
    if (at->top >= row1 || at->end <= row0) continue;
    stroke(at->x0,at->y0,at->near0,at->x1,at->y1,at->near1,at->r,s->colour,s->over,row0,row1);
  }
  for (int i = 0; i < f->glows + light_count; ++i){
    struct Glow* g = i < f->glows ? f->glow+i : lights+(i-f->glows);
    struct Point own;
    struct Point* at = &own;
    if (ready && i < f->glows) at = sparks->point+i;
    else point_find(f,g,&own);
    if (at->top >= row1 || at->end <= row0) continue;
    int x = at->x;
    int y = at->y;
    int near = at->near;
    if (!g->over && near < snow_limit) continue;
    int r = g->size * at->unit >> 8;
    if (i >= f->glows && g_effort <= 6 && near < DEEP_AT_1M/(60+15*g_effort) && r < 24) continue;
    if (g->kind == GLOW_ROUND && drawing->rush > 0 && (g_effort > 3 || near >= DEEP_AT_1M/22)){
      int k = drawing->rush;
      stroke(x,y,near,x+((x-VIEW_W*8)*k >> 10),y+((y-VIEW_H*8)*k >> 10),near,fx_clamp(r/4,10,64),g->colour,g->over,row0,row1);
    }
    if (g->kind == GLOW_ROUND || g->kind == GLOW_RING || g->kind == GLOW_SMOKE){
      if (r < 10 && g->kind != GLOW_SMOKE) square(g, x, y, near, 8, row0, row1);
      else round_glow(g, x, y, near, fx_clamp(r,10,8192), row0, row1);
    } else square(g, x, y, near, r, row0, row1);
  }
}
