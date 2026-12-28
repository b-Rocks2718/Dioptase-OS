/* The rays (view.h): for each direction round the eye, outwards over the land from window to window, in steps scaled
 * to the angular size of the ground. A place is seen if it stands higher, as an angle, than everything before it; then the rows between the
 * highest angle so far and its own get its colour. Water gets its colour last, when all that it mirrors is in the
 * column: the row as far above the horizon as it is below, moved a little by the waves. */
#include "land.h"
#include "stamp.h"
#include "land_load.h"
#include "view.h"
#include "cast.h"
#include "plat.h"

unsigned* g_ring;
int g_first_column;
int g_clouds;
int g_columns;
int g_paired;

/* Saved results of the two outer levels, including water but before
 * moving shadows. One owner per compass direction per picture, shared
 * across forks since the next owner may be a different hand. */
#define RIDGE_ROWS 64
struct Ridge {
  unsigned epoch;
  int x;
  int y;
  int z;
  int forward;
  int top;
  int end;
  int wet;
  unsigned pixels[RIDGE_ROWS];
};
static struct Ridge* ridges;
static unsigned tick;
static int reduction;
#define FAR_CELLS 240                /* to here, in its own cells */
#define SLOPE_ONE 4096               /* slopes: 1 is 45 degrees */
#define SLOPE_ROWS 8192

static unsigned short row_of[SLOPE_ROWS];      /* the ring's row, by slope / 4 + 4096 */
static short along_x[RING_TURN];
static short along_y[RING_TURN];
/* Shared layout with walk_level: 256 steps of 16 m, another 256 for
 * mist buildup with distance, then 128 bands of 8 m in altitude. */
#define BUILDUP 256
#define ALTITUDE 512
/* Black glass through hot coals to a white-hot current. */
static unsigned fire_colour[16] = {
  0x241421,0x35151d,0x59151a,0x8d1412,0xc71c06,0xee2c04,0xff4905,0xff6406,
  0xff780b,0xff9011,0xffa819,0xffbb22,0xffcd37,0xffe066,0xfff39c,0xfff7d1
};
static unsigned magma[16];
static int flash, strike;
static signed char fork_x[RING_HORIZON];    /* horizontal offsets of lightning */
static unsigned char lace[4096];               /* crossed fine light on the bottom */

static int remote_sea;               /* datum for the direct high view */
static unsigned remote_air, remote_blue;
#define CLOUD_CENTRE 1820            /* altitude over datum, metres */
#define CLOUD_HALF 210               /* the soft upper and lower edges */
static int cloud_height, cloud_edge, cloud_x, cloud_y;
static unsigned cloud_body;
static int plane[4][3];                        /* the edges of the screen, as directions that they must point to */

/* At most one deferred reflection per visible row. A full-size array
 * avoids dropping reflections on alternating strips of land and water. */
struct Wet {
  int first;
  int end;
  unsigned word;
  int distance;                      /* in 1/16 m */
};

/* One entry for each dry face at least five rows tall. */
struct Wall {
  int first;
  int end;
  int level;
  int distance;
};
#define FACES 103                    /* 512 rows, at least five per face */

/* The fields and word offsets match walk_level in terrain.s. The stack
 * record belongs to one column. Only the row, slope and output counts change. */
struct Ray {
  unsigned* out;
  unsigned short* rows;
  unsigned char* air_table;
  struct Wet* water;
  unsigned x;
  unsigned y;
  int dx;
  int dy;
  int height;
  int depth_a;
  int depth_b;
  unsigned air;
  int top;
  int row;
  int seen;
  int runs;
  struct Wall* walls;
  int count;
};

/* A ray under way. Four of them walk through one window together before any goes on to the next, since they cross the
 * same pages of it; what each has found so far waits here, on a page of its own as long as it is not mostly water. */
#define TOGETHER 4
struct Walk {
  struct Ray ray;
  int az;
  int pair;
  int cx;
  int cy;
  int low;
  int bottom;                        /* the row under the lowest one seen */
  int next;                          /* first sample of the next window, in its cells */
  int far_end;                       /* where the two outer windows began, 0: not walked */
  int saved;                         /* they came from an earlier picture */
  int waters;                        /* the farthest thing seen is water */
  struct Wall faces[FACES];
  struct Wet wet[RING_ROWS];
};
static struct Walk* walks;

/* What the rays want to know of a cell of the map whose face they see. Neighbouring rays see the same few cells, and
 * each of these answers lies on a page of its own. As the land may change, each is forgotten after sixteen pictures. UNKNOWN until
 * somebody has asked. */
#define UNKNOWN (-1)
struct Foot {
  int at;
  int cover;
  int above;                         /* the cell over it, if a wall begins here, else itself (cell_above): its cover, */
  int east;                          /* the way there, in cells, */
  int north;
  int top;                           /* and its height, 1/32 m; */
  int front;                         /* what lies lowest here is no rock, on which a house would only stand */
  int bottom;                        /* of what a stamp stands on, 1/16 m */
  int high;                          /* top of the roof whose light is known, 1/32 m, */
  int light;                         /* and that light */
};
#define FEET 64

/* What every ray reads, in four pages (terrain.s reserves them on a page boundary) instead of scattered over ten: there
 * are sixteen translations, and a missing one costs as much as a hundred and fifty instructions. Each hand has its own. */
struct View {
  /* The first page: byte offsets of x and y within a window. */
  int offset[1024];
  /* The second: the eye, the light, and what depends on them. */
  int slopes[RING_ROWS];             /* rise per 4096 units of run, by rows */
  unsigned char air[640];            /* layout shared with walk_level: see BUILDUP and ALTITUDE */
  unsigned inks[64];                 /* water by its depth in quarter metres: spread colours */
  unsigned beds[COVERS];             /* the lit bottom before water absorbs it */
  int strides[LEVELS];
  int reaches[LEVELS];               /* exclusive distances published by relief */
  int gaps[LEVELS];                  /* lower bound on clearance in each window, 1/256 m */
  int seas[LEVELS];                  /* every tile is flat sea with the same surface */
  struct Hour hour;
  struct Camera camera;
  int height;                        /* of the eye, 1/256 m */
  int beat;
  int sun_at;                        /* the ring's column, and the rows over the horizon */
  int sun_over;
  unsigned foams;
  unsigned fires;
  unsigned embers;
  unsigned lamps;
  unsigned darks;
  unsigned reds;
  unsigned blues;
  unsigned paints[16];               /* of the walls of stamps, from the land's file */
  int spare[178];                    /* to the edge of the page */
  /* The third and the fourth: the small forms of water. 64 x 64, how it leans, in rows. */
  signed char ripples[4096];
  short swells[256];                 /* long travelling ridges */
  unsigned char mirrors[RING_ROWS];  /* 0..32: how much water mirrors, by rows under the horizon */
  struct Foot foot[FEET];
};
#ifdef HOST_BUILD
static struct View g_view;
#else
extern struct View g_view;
#endif
#define offsets g_view.offset
#define slope g_view.slopes
#define hidden_by_air g_view.air
#define feet g_view.foot
#define water_ink g_view.inks
#define bed g_view.beds
#define stride g_view.strides
#define reach g_view.reaches
#define gap g_view.gaps
#define open_sea g_view.seas
#define now g_view.hour
#define eye g_view.camera
#define eye_height g_view.height
#define clock g_view.beat
#define sun_column g_view.sun_at
#define sun_row g_view.sun_over
#define foam g_view.foams
#define fire g_view.fires
#define ember g_view.embers
#define lamp g_view.lamps
#define wall_dark g_view.darks
#define wall_red g_view.reds
#define wall_blue g_view.blues
#define ripple g_view.ripples
#define swell g_view.swells
#define mirror g_view.mirrors

/* The parts of a colour spread over a word so that they can be multiplied together. */
#define SPREAD(c) (((c) | (c) << 16) & 0x07E0F81F)
#define BLEND(a,b,t) ((((a) * (unsigned)(32 - (t)) + (b) * (unsigned)(t)) >> 5) & 0x07E0F81F)
#define UNSPREAD(c) (((c) | (c) >> 16) & 0xFFFF)

/* Prepare a ceiling in angular rows. Below the critical angle the surface
 * reflects the depths. Above it a compressed disk of sky shows through.
 * Distance to the plane is in sixteenths of a metre. */
static int ceiling_range[RING_HORIZON];
static int ceiling_sky[RING_HORIZON];
static unsigned blue, light;
static int immersion;                /* private to each hand, 16.16 metres */

/* The light that the tables below were made for, and the sea; every hand has its own. A dive writes over the air. */
static struct Hour tabled;
static int tabled_sea = -1;

/* Buildup and altitude factors use 8 and 4 fractional bits. A quarter
 * of the maximum effect is reached halfway up and 384 m from the eye. */
#define HAZE(a,t,w) ((a)[(t) >> 8] + ((a)[BUILDUP + ((t) >> 8)] * (a)[ALTITUDE + ((w) >> 25)] >> 12))

#ifdef HOST_BUILD
/* Scalar oracle. Use WINDOW_AT directly instead of the offset tables. Exact division avoids overflow in the old close-range reciprocal
 * product. The rise is in 1/256 m, the run in quarter metres. */
static void walk_level(struct Ray* a, unsigned* window, int* address, int from, int to, int k, int step){
  (void)address;
  unsigned u = (a->x >> k) + (unsigned)(a->dx * from);
  unsigned v = (a->y >> k) + (unsigned)(a->dy * from);
  for (int i = from; i < to; i += step, u += (unsigned)(a->dx * step), v += (unsigned)(a->dy * step)){
    unsigned w = window[WINDOW_AT(u >> 16, v >> 16)];
    int up = (int)(w >> 18 << 4) - a->height;
    int s = up * 64 / (i << k);
    if (s <= a->seen) continue;
    if (s > 16383) s = 16383;
    a->seen = s;
    int r = a->rows[s >> 2];
    if (r >= a->row) continue;
    if (r < a->top) r = a->top;
    int t = i << (k + 2);
    int z = (t * a->depth_a + (up >> 4) * a->depth_b) >> 14;
    int near = z > 128 ? 8388608 / z : 65535;
    int kind = w >> 16 & 3;
    unsigned colour = w & 65535;
    if (kind == KIND_WATER || kind == KIND_SHEEN){
      if (kind == KIND_SHEEN && colour == BLACK_MIRROR) a->top = 0;
      struct Wet* run = &a->water[a->runs++];
      run->first = r;
      run->end = a->row;
      run->word = w;
      run->distance = t;
    } else {
      if (a->row - r >= 5){
        struct Wall* face = &a->walls[a->count++];
        face->first = r;
        face->end = a->row;
        face->level = k;
        face->distance = t;
      }
      int hz = HAZE(a->air_table, t, w);
      colour = (SPREAD(colour) * (unsigned)(32 - hz) + a->air * (unsigned)hz) >> 5 & 0x07E0F81F;
      colour = UNSPREAD(colour);
    }
    w = (unsigned)near << 16 | colour;
    while (a->row > r) a->out[--a->row] = w;
    if (a->row <= a->top) break;
  }
}
#else
void walk_level(struct Ray* a, unsigned* window, int* address, int from, int to, int k, int step);
#endif

/* How a face looks from the side. The first six are chosen by what the land is made of, the others by a stamp. */
#define FACE_EVEN 0
#define FACE_STRATA 1
#define FACE_DRIPS 2
#define FACE_WOOD 3
#define FACE_CLOTH 4
#define FACE_GLOSS 5
#define FACE_CRYSTAL 6
#define FACE_ROOMS 7
#define FACE_COURSES 8
#define FACE_PLANKS 9
#define FACE_SHELL 10
#define NO_SHADE (-1)
#define DARKEST 24

static void pass(struct Walk* w, int k);
static int reuse(struct Ridge* r, struct Ray* a, int az);
static int set_out(struct Walk* w, int az, int pair);
static int visible(int cx, int cy, int* low, int* high);
static void behind(struct Walk* w);
static void finish_ray(struct Walk* w);
static void wall(struct Ray* a, struct Wall* span);
static struct Foot* foot_of(int at);
static void cell_above(struct Foot* f, int x, int y);
static int side_above(struct Foot* f, struct Ray* a, int k, int x, int y);
static unsigned ink(unsigned c);
static unsigned facade(struct Foot* f, int side, int height, int mx, int my, unsigned air, int t);
static void rooms(unsigned* out, int first, int end, int t, int across, int bottom, int shops, unsigned base);
static void lightning(struct Ray* a, int az);
static void copy(struct Walk* w);
static void pool(void);
static void tables(struct Hour* h);
static unsigned lava(int x, int y, int bits, int distance);
static void fall(struct Ray* a, struct Wet* hit, int across);
static void reflect(struct Ray* a, unsigned short* sky, int az, int bottom_row);
static void submerged(struct Ray* a, unsigned short* sky, int az, int bottom);

/* ---- The next functions share a page of code: they run by turns for every ray or tile. ---- */

/* One ray through one window. */
static void pass(struct Walk* w, int k){
  struct Ray* a = &w->ray;
  if (a->row <= a->top || w->saved) return;
  if (k == 5 && reduction){
    if (reuse(ridges + w->az, a, w->az)){
      w->saved = 1;
      return;
    }
    w->far_end = a->row;
  }
  int cell = 4 << k;                 /* 1/16 m */
  /* Continue in the next level at the first unfinished distance. */
  int from = w->next, to = reach[k];
  w->next = fx_max(1, fx_max(from, to) >> 1);
  if (gap[k] > 0){
    if (w->low >= 0) return;
    int start = gap[k] * 256 / -w->low;
    if (start >= to * cell) return;
    if (start > from * cell) from = start / cell;
  }
  /* Sample the near grain at half metres. Farther away the ground
   * is foreshortened. Keep the stride anchored to the eye across a wrap. */
  if (from < to) walk_level(a, g_window[k], offsets, from, to, k, stride[k]);
}

/* Never expose old near terrain through a newly opened gap. The saved
 * slice must cover the whole uncovered interval and include the skyline.
 * Translation is limited to about one angular sample at the join, and a
 * turn that would noticeably distort forward depth also forces renewal. */
static int reuse(struct Ridge* r, struct Ray* a, int az){
  unsigned age = tick - r->epoch;
  int period = reduction == 1 ? 2 : reduction == 2 ? 4 : 6;
  if (!r->epoch || age >= (unsigned)period || (tick + az) % period == 0 ||
      a->row > r->end || a->row < r->top ||
      fx_abs(eye.z - r->z) > M(3) || fx_abs(eye.x - r->x) + fx_abs(eye.y - r->y) > M(5) ||
      fx_abs(a->depth_a - r->forward) > 384) return 0;
  int first = fx_max(a->top, r->top);
  for (int j = first; j < a->row; ++j) a->out[j] = r->pixels[j - r->top];
  a->row = first;
  return 1;
}

/* Jobs own disjoint directions even across the zero of the compass. */
void march_columns(int from, int to){
  int i = from;
  while (i < to){
    int n = 0;
    for (; i < to && n < TOGETHER; ++i){
      int az = g_first_column + i;
      if (az >= RING_TURN) az -= RING_TURN;
      /* The even ray owns both clip intervals. An odd start in a split
       * job skips its neighbour's pair. Only even addresses are written
       * and read in this mode, including at the wrap from 1151 to 0. They lie
       * side by side, so that a square of the screen needs half the pages. */
      if (g_paired){
        if (!(az & 1)) n += set_out(walks + n, az, 1);
        continue;
      }
      /* Partial duplication may never write past the job boundary. */
      int pair = reduction > 4 && !(az & 1) && i + 1 < to && ((az >> 1) * 3 & 3) < reduction - 4;
      n += set_out(walks + n, az, pair);
      if (pair) ++i;
    }
    if (!immersion){
      for (int k = 0; k < LEVELS; ++k) for (int j = 0; j < n; ++j) pass(walks + j, k);
      /* The faces of all of them from near to far, for neighbours see the same walls. */
      int most = 0;
      for (int j = 0; j < n; ++j){
        behind(walks + j);
        if (walks[j].ray.count > most) most = walks[j].ray.count;
      }
      for (int m = 0; m < most; ++m) for (int j = 0; j < n; ++j) if (m < walks[j].ray.count) wall(&walks[j].ray, walks[j].faces + m);
    }
    for (int j = 0; j < n; ++j){
      struct Walk* w = walks + j;
      if (immersion) submerged(&w->ray, g_sky + w->az * SKY_ROWS, w->az, w->bottom);
      else finish_ray(w);
      if (w->pair && !g_paired) copy(w);
    }
  }
  if (shadows && shadows->wide) cast_end();
}

/* Set out one ray. 0 if its direction is not on the screen. A paired
 * one widens its clip interval to cover both directions, including
 * their different top and bottom rows in a banked turn. */
static int set_out(struct Walk* w, int az, int pair){
  int cx = along_x[az], cy = along_y[az];
  int low, high;
  int outside = visible(cx, cy, &low, &high);
  if (pair){
    int l, h;
    if (!visible(along_x[az+1], along_y[az+1], &l, &h)){
      if (outside || l < low) low = l;
      if (outside || h > high) high = h;
      outside = 0;
    }
  }
  if (outside) return 0;
  struct Ray* a = &w->ray;
  a->out = g_ring + (g_paired ? az >> 1 : az) * RING_ROWS;
  a->rows = row_of + 4096;
  a->air_table = hidden_by_air;
  a->water = w->wet;
  a->walls = w->faces;
  a->count = 0;
  a->runs = 0;
  a->x = (unsigned)eye.x << 2;
  a->y = (unsigned)eye.y << 2;
  a->dx = cx * 4;
  a->dy = cy * 4;
  a->height = eye_height;
  a->depth_a = (eye.ahead[0] * cx + eye.ahead[1] * cy) >> 14;
  a->depth_b = eye.ahead[2];
  a->air = SPREAD((unsigned)g_sky[az * SKY_ROWS + RING_HORIZON + 4]);
  a->top = a->rows[high >> 2];
  a->row = a->rows[low >> 2] + 1;
  a->seen = low;
  w->az = az;
  w->pair = pair;
  w->cx = cx;
  w->cy = cy;
  w->low = low;
  w->bottom = a->row;
  w->next = 1;
  w->far_end = w->saved = 0;
  return 1;
}

/* The slopes between which a direction is on the screen. 0, or -1 if it is not. */
static int visible(int cx, int cy, int* low, int* high){
  int lo = -16000, hi = 16000;
  for (int i = 0; i < 4; ++i){
    int a = (plane[i][0] * (cx >> 2) + plane[i][1] * (cy >> 2)) >> 13;
    int b = plane[i][2] >> 1;        /* a + b * slope >= 0 */
    if (b > 0){
      int s = -a * 4096 / b;
      if (fx_abs(a) >= 500000) s = a > 0 ? -16000 : 16000;
      if (s > lo) lo = s;
    } else if (b < 0){
      int s = a * 4096 / -b;
      if (fx_abs(a) >= 500000) s = a > 0 ? 16000 : -16000;
      if (s < hi) hi = s;
    } else if (a < 0) return -1;
  }
  *low = lo;
  *high = hi;
  return lo < hi ? 0 : -1;
}

/* The sky over what the ray has found. */
static void behind(struct Walk* w){
  struct Ray* a = &w->ray;
  unsigned short* sky = g_sky + w->az * SKY_ROWS;
  int waters = a->runs && w->wet[a->runs - 1].first == a->row && (w->wet[a->runs - 1].word >> 16 & 3) == KIND_WATER;
  if (w->saved) waters = ridges[w->az].wet;
  w->waters = waters;
  int row = a->row, top = a->top;
  unsigned* out = a->out;
  while (row > top && row > RING_HORIZON){
    --row;
    /* At the far edge, carry the horizon haze across the last water
     * sample so the solar disk does not repeat above the glitter. */
    out[row] = waters && sun_row >= 50 ? sky[fx_max(0, RING_HORIZON * 2 - 1 - row)] : sky[RING_HORIZON + 4];
  }
  while (row >= top + 4){
    row -= 4;
    out[row] = sky[row];
    out[row + 1] = sky[row + 1];
    out[row + 2] = sky[row + 2];
    out[row + 3] = sky[row + 3];
  }
  while (row > top){
    --row;
    out[row] = sky[row];
  }
}

/* What needs the whole column with its faces: water, which mirrors it, and shadows. The far part is kept before those,
 * as they move. */
static void finish_ray(struct Walk* w){
  struct Ray* a = &w->ray;
  struct Ridge* ridge = ridges + w->az;
  unsigned* out = a->out;
  int top = a->top, bottom = w->bottom;
  if (flash) lightning(a, w->az);
  if (a->runs) reflect(a, g_sky + w->az * SKY_ROWS, w->az, bottom);
  if (w->far_end && a->row > top && w->far_end - a->row <= RIDGE_ROWS){
    ridge->epoch = tick;
    ridge->x = eye.x;
    ridge->y = eye.y;
    ridge->z = eye.z;
    ridge->forward = a->depth_a;
    ridge->top = a->row;
    ridge->end = w->far_end;
    ridge->wet = w->waters;
    for (int i = a->row; i < w->far_end; ++i) ridge->pixels[i - a->row] = out[i];
  }
  if (shadows && (shadows->count || shadows->wide) && a->row < bottom)
    cast_column(out, a->row, bottom, w->cx, w->cy, a->depth_a, a->depth_b, a->rows);
}

/* ---- The next functions share a page of code: they run by turns for every ray or tile. ---- */

/* A long vertical run gets its own material. Recover the exact cell
 * sampled by the ray, including the half-cell convention of stamp_row.
 * A world-space height keeps courses still as the eye climbs. All
 * modulation leaves the original depth, the same along the whole run,
 * for the figure and cast passes. */
static void wall(struct Ray* a, struct Wall* span){
  int first = span->first, end = span->end;
  int k = span->level, t = span->distance;
  /* Project the bottom at the preceding sample's distance. Using
   * the farther distance at both ends paints false cliff bands even
   * on a level field in a low banked turn. A gap can only move the
   * previous hit closer, so this subtracts at most one normal step. */
  int low = slope[end-1];
  int rise = ((slope[first] - low) * t) >> 12;
  if (low < 0) rise += low * (stride[k] << (k + 2)) >> 12;
  if (rise < 16) return;
  int i = t >> (k + 2);
  int x = (((int)a->x >> k) + a->dx * i) >> 16, y = (((int)a->y >> k) + a->dy * i) >> 16;
  int mx = (x * (1 << k) + ((1 << k) >> 1)) >> 2;
  int my = (y * (1 << k) + ((1 << k) >> 1)) >> 2;
  struct Foot* f = foot_of(land_at(mx >> 2, my >> 2));
  int cover = COVER_BUILT, side = NO_STAMP;
  if (k < 4 && g_sided[(k << 10) + ((y >> 4 & 31) << 5) + (x >> 4 & 31)]) side = g_side[k][WINDOW_AT(x, y)];
  int across = mx + my;
  unsigned* out = a->out;
  unsigned base;
  int face = FACE_EVEN;
  int seams = 0;
  if (side != NO_STAMP){
    int style = side & 15;
    if (style == WALL_LETTERS) return;
    int height = ((eye_height >> 4) + (slope[first] * t >> 12)) * 2;       /* 1/32 m */
    base = facade(f, side, height, mx, my, a->air, t);
    if (style == WALL_WINDOWS || style == WALL_SHOPS){
      if (f->bottom < 0) f->bottom = stamp_ground(f->at) >> 1;
      rooms(out, first, end, t, across, f->bottom, style == WALL_SHOPS, base);
      return;
    }
    if (style == WALL_COURSES) face = FACE_COURSES;
    else if (style == WALL_PLANKS) face = FACE_PLANKS;
    else if (style == WALL_SHELL) face = FACE_SHELL;
    else if (style == WALL_DRIPS) face = FACE_DRIPS;
    else {
      if (f->cover < 0) f->cover = g_cover[f->at];
      cover = f->cover;
    }
  } else {
    /* Ignore short steps across a nearly flat floor directly underneath.
     * Their length on screen can come from foreshortening alone. */
    if (rise < 20) return;
    if (f->above < 0) cell_above(f, mx >> 2, my >> 2);
    cover = f->above;
    /* A bank under grass or loose sand has no exposed masonry.
     * Reserve dark courses for a genuine cut at least six metres high. */
    if (rise < 96 && (cover == COVER_SAND || cover == COVER_GRASS ||
        cover == COVER_WEED || cover == COVER_WEED_GREEN)) return;
    base = SPREAD((out[first] & 65535));
    if (cover == COVER_BUILT && f->front && k < 4){
      /* Under a house at the edge its front goes down to the ground, whatever strip of land rises just before it. */
      int over = side_above(f, a, k, x, y);
      if (over != NO_STAMP){
        base = facade(f, over, f->top, mx, my, a->air, t);
        base = BLEND(base, wall_dark, 5);      /* as dark, with the four below, as rooms() makes what lies under the lowest storey */
        out[first] = (out[first] & 0xffff0000u) | UNSPREAD(base);
      }
    }
    if (rise >= 48 && (cover == COVER_ROCK || cover == COVER_OLD || cover <= COVER_WET)){
      /* Soil exposed on a cliff has less variation than the grain on top. */
      unsigned soil = BLEND(bed[cover], wall_dark, 12);
      base = BLEND(base, soil, 14);
    }
    seams = now.biome == BIOME_TAKEN;
    if (now.biome == BIOME_EMERALD && (cover == COVER_GLASS || cover == COVER_PEBBLES)) face = FACE_CRYSTAL;
  }
  if (face == FACE_EVEN){
    if (cover == COVER_DAMP || cover == COVER_MUD) face = FACE_DRIPS;
    else if (cover == COVER_ROCK || cover == COVER_OLD || cover == COVER_SAND || cover == COVER_CRUST) face = FACE_STRATA;
    else if (cover == COVER_WOOD) face = FACE_WOOD;
    else if (cover >= COVER_CLOTH_A && cover <= COVER_CLOTH_D) face = FACE_CLOTH;
    else if (cover >= COVER_HARD_WHITE && cover <= COVER_HARD_YELLOW) face = FACE_GLOSS;
  }
  unsigned depth = out[first] & 0xffff0000u;
  int* s = slope;
  int z0 = eye_height >> 4;
  if (face == FACE_CRYSTAL || face == FACE_GLOSS){
    for (int row = first + 1; row < end; ++row){
      unsigned c = base;
      int shine = 10 - fx_abs(row - RING_HORIZON + 12) / 2;
      if (face == FACE_CRYSTAL){
        int z = z0 + (s[row] * t >> 12);
        shine = row - first <= 2 ? 22 - 2 * k : ((z + across) & 31) < 4 ? 7 : 0;
      } else if (seams && ((z0 + (s[row] * t >> 12) + 6) & 127) < 9){
        c = BLEND(c, wall_red, 18 - 3 * k);
        out[row] = depth | UNSPREAD(c);
        continue;
      }
      if (shine > 0) c = BLEND(c, foam, shine);
      c = BLEND(c, wall_dark, 1);
      out[row] = depth | UNSPREAD(c);
    }
    return;
  }
  /* The rest is one colour and how dark it is, which seldom changes from a row to the next. */
  unsigned seam = 0, word = 0;
  if (seams){
    seam = BLEND(base, wall_red, 18 - 3 * k);
    seam = depth | UNSPREAD(seam);
  } else if (face == FACE_EVEN){
    base = BLEND(base, wall_dark, 4);
    word = depth | UNSPREAD(base);
    for (int row = first + 1; row < end; ++row) out[row] = word;
    return;
  }
  int bend = face == FACE_STRATA ? swell[(across >> 1) & 255] * 2 : 0;
  int grain = face == FACE_DRIPS ? ripple[(my & 63) * 64 + (mx & 63)] : 0;
  int last = NO_SHADE;
  for (int row = first + 1; row < end; ++row){
    int z = z0 + (s[row] * t >> 12);
    if (seams && ((z + 6) & 127) < 9){
      out[row] = seam;
      continue;
    }
    int shade = 4;
    if (face == FACE_STRATA){
      int layer = z + bend;
      shade = ((layer & 63) < 9 ? 10 : 2) + ((layer >> 6) & 3);
    } else if (face == FACE_COURSES){
      shade = (z & 31) < 5 || ((across + (z >> 5) * 3) & 7) == 0 ? 10 : 2;
    } else if (face != FACE_EVEN){
      if (face == FACE_DRIPS)
        shade = 6 + ((grain + ripple[((z >> 6) & 63) * 64 + (across & 63)]) >> 2) + ((z ^ across) & 1);
      else if (face == FACE_PLANKS) shade = (z & 15) < 3 ? 12 : 3 + ((across + (z >> 4)) & 3);
      else if (face == FACE_SHELL) shade = (across & 3) == 0 ? 11 : 2 + ((z >> 4) & 1);
      else if (face == FACE_WOOD) shade = 7 + (ripple[((z >> 5) & 63) * 64 + (across & 63)] >> 1);
      else if (face == FACE_CLOTH) shade = 6 + (swell[(across * 21 + (z >> 4)) & 255] >> 2);
      if (shade < 0) shade = 0;
      if (shade > DARKEST) shade = DARKEST;
    }
    if (shade != last){
      last = shade;
      word = BLEND(base, wall_dark, shade);
      word = depth | UNSPREAD(word);
    }
    out[row] = word;
  }
}

/* The cell's entry among the feet above, emptied if another one lay there. */
static struct Foot* foot_of(int at){
  struct Foot* f = feet + ((at & 7) | (at >> 2 & 56));
  if (f->at != at){
    f->at = at;
    f->cover = f->above = f->bottom = f->high = UNKNOWN;
  }
  return f;
}

/* What a wall is made of that begins in this cell of the map: its highest neighbour if that stands six metres over it,
 * for relief.c lets a wall rise from the middle of the cell at its foot; else the cell itself. */
static void cell_above(struct Foot* f, int x, int y){
  int at = land_at(x, y), low = g_ground[at], lowest = g_cover[at];
  f->top = g_ground[at] + 6 * HEIGHT_PER_M;
  f->above = g_cover[at];
  f->east = f->north = 0;
  for (int k = 0; k < 4; ++k){
    int east = k == 0 ? -1 : k == 1, north = k == 2 ? -1 : k == 3, over = land_at(x + east, y + north);
    if (g_ground[over] < low){
      low = g_ground[over];
      lowest = g_cover[over];
    }
    if (g_ground[over] > f->top){
      f->top = g_ground[over];
      f->above = g_cover[over];
      f->east = east;
      f->north = north;
    }
  }
  f->front = lowest != COVER_ROCK && lowest != COVER_OLD;
}

/* The front of the house that stands within six metres of this foot of a wall, towards the cell above or, if there is none,
 * where the ray goes; or NO_STAMP. x and y are cells of window k. */
static int side_above(struct Foot* f, struct Ray* a, int k, int x, int y){
  for (int m = 2; m <= 6; m += 2){
    int far = m * 4 >> k, u = x + f->east * far, v = y + f->north * far;
    if (!f->east && !f->north){
      u = x + (a->dx * far >> 16);
      v = y + (a->dy * far >> 16);
    }
    if (g_sided[(k << 10) + ((v >> 4 & 31) << 5) + (u >> 4 & 31)] && g_side[k][WINDOW_AT(u, v)] != NO_STAMP)
      return g_side[k][WINDOW_AT(u, v)];
  }
  return NO_STAMP;
}

/* Leave room for the dither added to both pixels together by warp_square. */
static unsigned ink(unsigned c){
  int r = fx_min(c >> 16 & 255, 247), g = fx_min(c >> 8 & 255, 243), b = fx_min(c & 255, 247);
  return (unsigned)(b >> 3 << 11 | g >> 2 << 5 | r >> 3);
}

/* ---- The next functions share a page of code: they run by turns for every ray or tile. ---- */

/* The painted side of a building under the light on its roof, and the air before it. */
static unsigned facade(struct Foot* f, int side, int height, int mx, int my, unsigned air, int t){
  if (f->high < 0 || fx_abs(height - f->high) > HEIGHT_PER_M / 2){
    f->high = height;
    f->light = relief_sun(M(mx), M(my), HEIGHT_TO_FIX(height)) * 3 >> 2;
  }
  unsigned rgb = g_view.paints[side >> 4];
  int l = f->light;
  int r = (rgb >> 16 & 255) * (now.sky.r + (l * now.sun.r >> 8)) >> 8;
  int g = (rgb >> 8 & 255) * (now.sky.g + (l * now.sun.g >> 8)) >> 8;
  int b = (rgb & 255) * (now.sky.b + (l * now.sun.b >> 8)) >> 8;
  unsigned c = SPREAD(ink((unsigned)(fx_min(r,247) << 16 | fx_min(g,243) << 8 | fx_min(b,247))));
  return BLEND(c, air, hidden_by_air[t >> 8]);
}

/* Windows, shop fronts and the lines between storeys. In the evening some of them are lit. */
static void rooms(unsigned* out, int first, int end, int t, int across, int bottom, int shops, unsigned base){
  int* s = slope;
  unsigned depth = out[first] & 0xffff0000u;
  int z0 = (eye_height >> 4) - bottom;
  int near = t < 12 * 256;            /* distant floors merge into a band */
  int window = (across & 3) < 2, glass = (across & 3) != 3;
  /* The sun reaches this bearing at stage four in day.c. */
  int dusk = now.sun_yaw <= DEGREES(-146);
  unsigned plain = BLEND(base, wall_dark, 4), line = BLEND(base, wall_dark, 9);
  unsigned pane = BLEND(base, wall_blue, 24), front = BLEND(base, wall_dark, 22);
  unsigned sign = across & 1 ? wall_red : foam;
  sign = BLEND(sign, wall_dark, 4);
  plain = UNSPREAD(plain) | depth;
  line = UNSPREAD(line) | depth;
  pane = UNSPREAD(pane) | depth;
  front = UNSPREAD(front) | depth;
  sign = UNSPREAD(sign) | depth;
  unsigned lit = UNSPREAD(lamp) | depth;
  for (int row = first + 1; row < end; ++row){
    int h = z0 + (s[row] * t >> 12);
    int storey = h < 0 ? 0 : h / 48;
    int part = h - storey * 48;
    unsigned w = plain;
    if (shops && !storey){
      if (part >= 34){
        if (part <= 42) w = sign;
      } else if (glass) w = front;
    } else if (window && near && part >= 10 && part < 33)
      w = dusk && (((across >> 2) * 5 + storey * 3) & 7) < 3 ? lit : pane;
    else if (part < 6) w = line;
    out[row] = w;
  }
}

/* Light only the sky interval, before wet surfaces read it back.
 * A shorter fork diverges from the descending leader near the cloud. */
static void lightning(struct Ray* a, int az){
  int delta = az - strike;
  if (delta > RING_TURN / 2) delta -= RING_TURN;
  if (delta < -RING_TURN / 2) delta += RING_TURN;
  int outside = fx_abs(delta);
  if (outside >= 106) return;
  int haze = (106 - outside) * flash >> 8;
  int end = fx_min(a->row, RING_HORIZON);
  for (int r = a->top; r < end; ++r){
    int bright = haze;
    if (r >= 54 && outside < 50){
      int d = fx_abs(delta - fork_x[r]);
      int strength = d == 0 ? 30 : d == 1 ? 13 : d < 5 ? 5 - d : 0;
      if (r > 98 && r < 142){
        int twig = fx_abs(delta - fork_x[r] + (r - 98) / 2);
        if (twig <= 1) strength = fx_max(strength, (142 - r) * (2 - twig) >> 2);
      }
      bright = fx_min(32, haze + (strength * flash >> 4));
    }
    unsigned c = SPREAD((a->out[r] & 65535));
    c = BLEND(c, foam, bright);
    a->out[r] = UNSPREAD(c);
  }
}

/* A second direction that shares its neighbour's ray but not its place in the ring. */
static void copy(struct Walk* w){
  unsigned* out = w->ray.out;
  for (int i = w->ray.top; i < w->bottom; ++i) out[i + RING_ROWS] = out[i];
  if (!immersion && shadows && shadows->wide && w->ray.row < w->bottom) cast_copy(out + RING_ROWS);
}

/* ---- The rest. ---- */

/* Tables are immutable after fork except for the per-process eye and hour. */
int march_init(void){
  g_ring = (unsigned*)plat_shared_pages(RING_TURN * RING_ROWS * 4);
  ridges = (struct Ridge*)plat_shared_pages(sizeof(struct Ridge) * RING_TURN);
  walks = (struct Walk*)plat_alloc(sizeof(struct Walk) * TOGETHER);
  if (!g_ring || !ridges || !walks) return -1;
  if (g_land){
    unsigned* paint = (unsigned*)((unsigned char*)g_land + g_land->at_colours);
    for (int i = 0; i < 16; ++i) g_view.paints[i] = paint[i];
  }
  warp_init();
  for (int i = 0; i < WINDOW_SIZE; ++i){
    offsets[i] = WINDOW_AT(i, 0) * 4;
    offsets[i + WINDOW_SIZE] = WINDOW_AT(0, i) * 4;
  }
  for (int i = 0; i < SLOPE_ROWS; ++i){
    int a = fx_atan2((i - 4096) * 4, SLOPE_ONE);
    if (a > 32767) a -= 65536;
    int r = RING_HORIZON - (a * RING_TURN + 32768 >> 16);
    row_of[i] = (unsigned short)fx_clamp(r, 0, RING_ROWS - 1);
  }
  for (int i = 0; i < RING_TURN; ++i){
    along_x[i] = (short)fx_cos(i * ANGLE_TURN / RING_TURN);
    along_y[i] = (short)fx_sin(i * ANGLE_TURN / RING_TURN);
  }
  for (int i = 0; i < 256; ++i) swell[i] = (short)(fx_sin(i << 8) >> 10);
  unsigned seed = 77;
  for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x){
    int a = fx_sin((x * 3 + y) * 1024) + fx_sin((x * 2 - y * 5) * 1024) / 2 + fx_sin((x * 7 + y * 6) * 1024) / 3 + (int)(fx_rand(&seed) & 8191) - 4096;
    ripple[y * 64 + x] = (signed char)(a >> 11);
    int knots = fx_sin((x * 4 + y) * 1024 + (a >> 1)) + fx_sin((y * 3 - x) * 1024);
    lace[y * 64 + x] = (unsigned char)fx_max(0, 12 - (fx_abs(knots) >> 10));
  }
  for (int i = 0; i < RING_ROWS; ++i){
    int up = (RING_HORIZON - i) * ANGLE_TURN / RING_TURN;
    slope[i] = up <= -ANGLE_QUARTER ? -16384 : fx_clamp(fx_sin(up) * 4096 / fx_cos(up), -16384, 16384);
    int s = 16384 - fx_sin(i * ANGLE_TURN / RING_TURN > ANGLE_QUARTER ? ANGLE_QUARTER : i * ANGLE_TURN / RING_TURN);
    int f = s * s >> 14;
    f = f * f >> 14;
    f = f * s >> 14;
    mirror[i] = (unsigned char)(1 + (f * 30 >> 14));
  }
  return 0;
}

/* Keep the current side of the surface through a small band of ripples.
 * A cut always chooses the actual side. Dry land ends a dive immediately. */
int march_dive(struct Camera* c, int depth, int reset){
  if (reset || depth > CM(14)) immersion = depth;
  else if (immersion){
    if (!depth && (c->z > land_surface(c->x,c->y) + CM(10) ||
                   !g_water[land_at(c->x >> CELL_SHIFT, c->y >> CELL_SHIFT)])) immersion = 0;
    else immersion = fx_max(depth, CM(6));
  }
  return immersion;
}

/* A clear first sixty metres, then a rapid fall into blue by 250 m. */
static void pool(void){
  int deep = fx_min(24, immersion >> 18);
  unsigned dark = SPREAD(ink(0x032037));
  blue = BLEND(SPREAD(ink(0x157887)), dark, deep);
  light = BLEND(SPREAD(ink(0x82ebe1)), dark, deep);
  for (int i = 0; i < BUILDUP; ++i){
    hidden_by_air[i] = (unsigned char)(5 + deep / 3 + fx_min(27 - deep / 3, fx_max(0, i - 3) * (27 - deep / 3) / 12));
    hidden_by_air[BUILDUP + i] = 0;
  }
  for (int r = 0; r < RING_HORIZON; ++r){
    int up = RING_HORIZON - r;
    int t = (immersion >> 4) / fx_max(1,slope[r]);
    ceiling_range[r] = fx_clamp(t, 1, 4000);
    /* Light from the horizon enters the water at about 41 degrees. */
    int above = fx_max(0, up - 131);
    ceiling_sky[r] = RING_HORIZON - 1 - (int)fx_isqrt(above * 310);
  }
}

/* Every worker snapshots the same order. The single-camera viewer
 * keeps the zero defaults, as do pinned pictures on the machine. */
void march_quality(int detail, unsigned epoch){
  reduction = detail;
  tick = epoch;
}

/* What the air hides by distance and by height over the sea, and the colours that depend on nothing but the hour. */
static void tables(struct Hour* h){
  int sea = relief_sea();
  int* a = (int*)&tabled;
  int* b = (int*)h;
  int same = sea == tabled_sea;
  for (int i = 0; same && i < (int)(sizeof(struct Hour) / 4); ++i) same = a[i] == b[i];
  if (same) return;
  tabled = *h;
  tabled_sea = sea;
  for (int i = 0; i < BUILDUP; ++i){
    /* Half after `haze` metres: 32 * (1 - 2^(-d / haze)), in small steps. */
    int d = i * 16 + 8, left = 8192;
    int whole = d / h->haze, part = (d - whole * h->haze) * 256 / h->haze;
    left >>= whole > 13 ? 13 : whole;
    left -= left * part >> 9;        /* a straight line between the halves */
    hidden_by_air[i] = (unsigned char)(32 - (left >> 8));
    /* Mist halves its effect within 384 m and cannot hide more than
     * half the remaining contrast, even at maximum density. */
    hidden_by_air[BUILDUP + i] = (unsigned char)((left >> 8) * i * 8 / (i + 24));
  }
  int ceiling = sea + 160;
  for (int i = 0; i < 128; ++i){
    int low = ceiling - (8 * i + 4);
    int density = (low < 0 ? 0 : low > 160 ? 160 : low) * h->mist / 10;
    hidden_by_air[ALTITUDE + i] = (unsigned char)(density > 255 ? 255 : density);
  }
  wall_dark = SPREAD(ink(0x272031));
  wall_blue = SPREAD(ink(0x1e425e));
  wall_red = SPREAD(ink(h->biome == BIOME_TAKEN ? 0xff36ed : 0xab4431));
  lamp = SPREAD(ink(0xffd381));
  foam = SPREAD(ink(h->night > 128 ? 0x7193bc : 0xdaf6f0));
  fire = SPREAD(ink(sun_row < 60 ? 0xffefa5 : 0xfff9df));
  ember = SPREAD(ink(0xff7032));
  if (h->night > 128) fire = SPREAD(ink(0xaeceef));
  /* Both in the light of this zone: a red path under a green sun is nobody's reflection. */
  unsigned glow = SPREAD(ink(h->glow));
  ember = BLEND(ember, glow, 18);
  fire = BLEND(fire, glow, 8);
  int sr = h->sun.r + h->sky.r, sg = h->sun.g + h->sky.g, sb = h->sun.b + h->sky.b;
  for (int i = 0; i < 64; ++i){
    int k = i * 300 / (i + 16);
    unsigned a = h->water_shoal, b = h->water_deep;
    int r = (int)(a >> 16 & 255) * (256 - k) + (int)(b >> 16 & 255) * k >> 8;
    int g = (int)(a >> 8 & 255) * (256 - k) + (int)(b >> 8 & 255) * k >> 8;
    int l = (int)(a & 255) * (256 - k) + (int)(b & 255) * k >> 8;
    r = fx_min(r * sr >> 8, 255);
    g = fx_min(g * sg >> 8, 243);
    l = fx_min(l * sb >> 8, 255);
    water_ink[i] = SPREAD(ink((unsigned)(r << 16 | g << 8 | l)));
  }
  for (int i = 0; i < COVERS; ++i){
    unsigned rgb = g_paint[i];
    int r = fx_min(239, (int)(rgb >> 16) * sr >> 8);
    int g = fx_min(243, (int)(rgb >> 8 & 255) * sg >> 8);
    int b = fx_min(247, (int)(rgb & 255) * sb >> 8);
    bed[i] = SPREAD(ink((unsigned)(r << 16 | g << 8 | b)));
  }
  if (h->biome == BIOME_CALDERA){
    for (int i = 0; i < 16; ++i) magma[i] = SPREAD(ink(fire_colour[i]));
    for (int i = 0; i < 64; ++i) water_ink[i] = magma[i < 6 ? 11 : 5];
  }
}

/* Build the view planes and bounds for an entire batch of rays. */
void march_begin(struct Camera* c, struct Hour* h, int time){
  for (int k = 0; k < LEVELS; ++k)
    reach[k] = fx_min(relief_reach(k), k == LEVELS - 1 ? 255 : FAR_CELLS);
  eye = *c;
  warp_spores(c, h->biome == BIOME_TAKEN && !immersion, time);
  now = *h;
  clock = time;
  eye_height = c->z >> 8;
  sun_row = h->sun_up * RING_TURN >> 16;
  if (!tick) for (int i = 0; i < FEET; ++i) feet[i].at = -1;
  for (int i = tick & 15; i < FEET; i += 16) feet[i].at = -1;
  tables(h);
  if (immersion){
    pool();
    tabled_sea = -1;
  }
  sun_column = ((h->sun_yaw & ANGLE_MASK) * RING_TURN + 32768) >> 16;
  flash = 0;
  if (h->rain >= 10){
    int cycle = time / 480;
    int age = time - cycle * 480 - 90;
    if ((unsigned)age < 9){
      /* A single strike with a dim return stroke. Every hand recreates
       * the same short path, stable throughout this flash. */
      flash = age < 4 ? 16 - 4 * age : age < 6 ? 0 : 9 - age;
      strike = (sun_column + (cycle % 7) * 167) % RING_TURN;
      unsigned seed = (unsigned)cycle + 191;
      int offset = 0;
      for (int r = 0; r < RING_HORIZON; ++r){
        int step = (int)(fx_rand(&seed) >> 30);
        offset += step == 0 ? -1 : step == 3 ? 1 : 0;
        fork_x[r] = (signed char)fx_clamp(offset, -21, 21);
      }
    }
  }
  remote_sea = relief_sea();
  g_clouds = h->clouds;
  /* Only a wide shadow needs the duplicate storage to apply its
   * postpass. Otherwise a full pair shares one angular address. */
  g_paired = reduction >= 8 && !(shadows && shadows->wide);
  int altitude = (eye.z >> 16) - remote_sea;
  if (!immersion && altitude >= 1100){
    /* The two-dimensional projection owns whole screen bands. No
     * direction in the ring is required for this picture. */
    g_first_column = g_columns = 0;
    remote_air = SPREAD(ink(h->sky_low));
    remote_blue = SPREAD(ink(h->sky_middle));
    cloud_height = CLOUD_CENTRE - (eye.z >> 16);
    cloud_body = BLEND(remote_air, remote_blue, 12);
    cloud_edge = 194 - 7 * h->clouds;
    cloud_x = fx_cos(h->sun_yaw) >> 7;
    cloud_y = fx_sin(h->sun_yaw) >> 7;
    return;
  }
  /* The four edges of the screen, a little outside. */
  for (int i = 0; i < 3; ++i){
    int w = (VIEW_W / 2 + 3) * c->ahead[i] >> 4, v = (VIEW_H / 2 + 3) * c->ahead[i] >> 4;
    int x = c->focal * c->right[i] >> 4, y = c->focal * c->up[i] >> 4;
    plane[0][i] = w - x;
    plane[1][i] = w + x;
    plane[2][i] = v - y;
    plane[3][i] = v + y;
  }
  /* The directions that the corners look in. */
  int middle = fx_atan2(c->ahead[1], c->ahead[0]);
  int least = 0, most = 0;
  for (int i = 0; i < 4; ++i){
    int x = i & 1 ? VIEW_W / 2 + 2 : -VIEW_W / 2 - 2, y = i & 2 ? VIEW_H / 2 + 2 : -VIEW_H / 2 - 2;
    int dx = x * c->right[0] + y * c->up[0] + c->focal * c->ahead[0];
    int dy = x * c->right[1] + y * c->up[1] + c->focal * c->ahead[1];
    int t = fx_turn(middle, fx_atan2(dy, dx));
    if (t < least) least = t;
    if (t > most) most = t;
  }
  g_first_column = ((middle + least) * RING_TURN >> 16) - 1;
  g_columns = ((most - least) * RING_TURN >> 16) + 4;
  if (g_first_column < 0) g_first_column += RING_TURN;
  /* The eight-column crew jobs must begin on the same compass parity
   * as their pairs, even when the visible interval crosses east. */
  if (reduction > 4){
    g_columns = (g_columns + (g_first_column & 1) + 1) & ~1;
    g_first_column &= ~1;
  }
  if (most - least >= ANGLE_HALF){
    g_columns = RING_TURN;
    g_first_column = 0;
  }
  for (int k = 0; k < LEVELS; ++k){
    int sea = 0;
    gap[k] = reach[k] && k < 4 ? eye_height - relief_high(k, &sea) : 0;
    open_sea[k] = sea;
    stride[k] = open_sea[k] ? 7 : k == 0 ? 2 : k < 2 ? 3 : k < 4 ? 4 : k < 5 ? 5 : 6;
    if (reduction >= 2 && k < 5) reach[k] = fx_min(reach[k], FAR_CELLS - 16 * fx_min(3, reduction - 1));
    if (reduction >= 3 && k >= 2) ++stride[k];
    if (reduction >= 4 && k < 2) ++stride[k];
    /* When the metre grid is the nearest active level, keep sampling
     * the foreground tightly enough to see a thin stamp or a fresh cut. */
    if (k == 2 && !reach[1] && !reach[0] && reach[2]) stride[k] = reduction >= 8 ? 3 : 2;
    else if (reduction >= 8 && k >= 3) ++stride[k];
  }
}

/* From several kilometres up a pixel covers metres of land, and there are no rays: each sample goes straight to the
 * land under a low plane, which has no singular direction and no missing cone at the pole, and what is found there tells
 * how near it is. Where the eye looks above the horizon it finds the sky. In front of both lies a bank of clouds.
 * Everything that needs a division is worked out at every eighth sample only and runs in straight lines between.
 * Directions are in 1/128 pixel. Depth remains along the forward axis. */
struct Knee {
  int dx;
  int dy;
  int dz;
  int x;                             /* the place on the plane, 1/16 m */
  int y;
  int far;                           /* the longer of its two distances from the eye, metres */
  int air;                           /* how much of the air's colour lies before it, 0..32, and seven bits more */
  int near;                          /* times the height over what is found there: nearness */
  int az;                            /* above the horizon: column and row of the sky, 16.16 */
  int row;
  int cx;                            /* the place in the clouds, 1/16 m */
  int cy;
  int thick;                         /* how much of them the ray goes through, 0..256 */
  int cloud_near;
};
#define BEND 8                       /* samples from one to the next */
#define CLOUD_STEP 272               /* metres of vapour before the eye if it is in the bank */
#define CLOUD_FAR 6000
#define PLANE_OVER_SEA 64

/* Where a ray through a knee of the picture hits the far plane under us, or which place of the ring of the horizon it
 * sees, and how thick the clouds are there. */
static void knee(struct Knee* a){
  int f = eye.focal * 128;
  if (a->dz < 0){
    int down = -a->dz;
    int height = (eye.z >> 16) - remote_sea - PLANE_OVER_SEA;
    int limit = fx_max(down, height * f / 16384);
    int u = a->dx * height / limit, v = a->dy * height / limit;
    int east = fx_abs(u), north = fx_abs(v);
    a->far = east > north ? east : north;
    a->x = (eye.x >> 12) + u * 16;
    a->y = (eye.y >> 12) + v * 16;
    a->air = fx_min(32 * 128, 5 * 128 + ((a->far + ((east + north - a->far) * 3 >> 3)) >> 1));
    a->near = down * 2048 / (f >> 8);
  } else {
    int length;
    a->az = warp_angle(a->dy, a->dx, &length) * RING_TURN;
    a->row = (RING_HORIZON << 16) + 32768 - warp_angle(a->dz, length, NULL) * RING_TURN;
  }
  a->thick = 0;
  if (!g_clouds) return;
  int h = cloud_height, forward = CLOUD_STEP;
  if ((h ^ a->dz) >= 0 && a->dz){
    int at = h * f / a->dz;
    if (at > forward) forward = at;
  }
  if (forward > CLOUD_FAR) forward = CLOUD_FAR;
  int miss = fx_abs(h - a->dz * forward / f);
  a->cx = (eye.x >> 12) + a->dx * (forward >> 1) / (f >> 5) + (clock << 2);
  a->cy = (eye.y >> 12) + a->dy * (forward >> 1) / (f >> 5) + clock;
  if (miss < CLOUD_HALF) a->thick = (CLOUD_HALF - miss) * 256 / CLOUD_HALF;
  if (forward > CLOUD_FAR - 2048) a->thick = a->thick * (CLOUD_FAR - forward) >> 11;
  a->cloud_near = DEEP_AT_1M / forward;
}

/* The land from one knee to the next. */
static void land_between(struct Knee* a, struct Knee* b, unsigned* out){
  int x = a->x, y = a->y, air = a->air, near = a->near;
  int ax = (b->x - x) / BEND, ay = (b->y - y) / BEND, aa = (b->air - air) / BEND, an = (b->near - near) / BEND;
  int far = a->far > b->far ? a->far : b->far;
  int z = eye.z >> 16;
  /* Continue the sky gradient below the geometric horizon. */
  unsigned haze = BLEND(remote_air, remote_blue, fx_min(18, -a->dz * 64 / (eye.focal * 128)));
  if (air >= 32 * 128 && b->air >= 32 * 128){
    haze = UNSPREAD(haze);
    for (int i = 0; i < BEND; ++i) out[i] = haze;
    return;
  }
  /* The finest window that reaches so far and is not finer than a pixel. */
  int k = z - remote_sea > 2400 ? 6 : 5;
  while (k < LEVELS && far >= reach[k] << (k - 2)) ++k;
  int wide_cast = shadows && shadows->wide;
  for (int i = 0; i < BEND; ++i, x += ax, y += ay, air += aa, near += an){
    unsigned c;
    int level, cx = x >> 4, cy = y >> 4;
    if (k < LEVELS){
      unsigned w = g_window[k][WINDOW_AT(cx >> (k - 2), cy >> (k - 2))];
      level = w >> 22;
      if ((w >> 16 & 3) == KIND_WATER) c = water_ink[w & WET_DEEP];
      else if ((w & 65535) == BLACK_MIRROR) c = wall_dark;
      else c = SPREAD((w & 65535));
    } else if ((unsigned)(cx | cy) < LAND_SIZE * CELL_M){
      /* Keep the coast beyond the resident square, blending the far map
       * into the same air as the sky. Beyond the map lies open ocean. */
      int at = LAND_AT(cx >> 2, cy >> 2);
      level = (g_ground[at] + g_water[at]) >> 5;
      c = g_water[at] ? water_ink[63] : bed[g_cover[at]];
    } else {
      level = remote_sea;
      c = water_ink[63];
    }
    if (wide_cast){
      unsigned colour = cast_remote(cx, cy, level, UNSPREAD(c));
      c = SPREAD(colour);
    }
    int hidden = air >> 7;
    c = BLEND(c, haze, hidden);
    int q = near / (z - level);
    if (q > 58254) q = 58254;        /* nine metres */
    out[i] = (unsigned)q << 16 | UNSPREAD(c);
  }
}

/* The clouds before it. Only the densest cores can hide distant aircraft. */
static void clouds_between(struct Knee* a, struct Knee* b, unsigned* out){
  int x = a->cx, y = a->cy, thick = a->thick, near = a->cloud_near;
  int ax = (b->cx - x) / BEND, ay = (b->cy - y) / BEND, at = (b->thick - thick) / BEND, an = (b->cloud_near - near) / BEND;
  int brighter = 16 - (cloud_height >> 7);
  for (int i = 0; i < BEND; ++i, x += ax, y += ay, thick += at, near += an){
    /* One texel of the deck is sixteen metres wide, one of its fine structure four. */
    int m = g_deck[(y >> 8 & 255) * 256 + (x >> 8 & 255)];
    int density = m + ((g_deck[(y >> 6 & 255) * 256 + (x >> 6 & 255)] - 128) >> 2) - cloud_edge;
    if (density <= 0) continue;
    int opacity = (density > 32 ? 32 : density) * thick >> 8;
    int rim = brighter + ((m - g_deck[((y >> 4) + cloud_y >> 4 & 255) * 256 + ((x >> 4) + cloud_x >> 4 & 255)]) >> 1);
    unsigned puff = BLEND(cloud_body, foam, (rim < 0 ? 0 : rim > 32 ? 32 : rim));
    unsigned w = out[i], c = SPREAD((w & 65535));
    int q = w >> 16;
    c = BLEND(c, puff, opacity);
    if (opacity >= 30 && near > q) q = near;
    out[i] = (unsigned)q << 16 | UNSPREAD(c);
  }
}

/* Every second pixel of one row. A piece that crosses the horizon, or comes near the zenith, goes sample by sample. */
void march_high(int y, unsigned* out){
  int d[3], step[3];
  struct Knee knees[2];
  for (int i = 0; i < 3; ++i){
    d[i] = (1 - VIEW_W / 2) * eye.right[i] + y * eye.up[i] + eye.focal * eye.ahead[i];
    step[i] = eye.right[i] * 2;
  }
  struct Knee* a = knees;
  struct Knee* b = knees + 1;
  a->dx = d[0] >> 7;
  a->dy = d[1] >> 7;
  a->dz = d[2] >> 7;
  knee(a);
  for (int n = 0; n < VIEW_W / 2; n += BEND, out += BEND){
    b->dx = (d[0] + step[0] * BEND) >> 7;
    b->dy = (d[1] + step[1] * BEND) >> 7;
    b->dz = (d[2] + step[2] * BEND) >> 7;
    knee(b);
    if (a->dz < 0 && b->dz < 0) land_between(a, b, out);
    else if (a->dz >= 0 && b->dz >= 0 && a->row > 0 && b->row > 0){
      int az = a->az, row = a->row, turn = b->az - az;
      if (turn > RING_TURN << 15) turn -= RING_TURN << 16;
      if (turn < -(RING_TURN << 15)) turn += RING_TURN << 16;
      turn /= BEND;
      int climb = (b->row - row) / BEND;
      for (int i = 0; i < BEND; ++i, az += turn, row += climb){
        int column = az >> 16;
        if (column < 0) column += RING_TURN;
        if (column >= RING_TURN) column -= RING_TURN;
        out[i] = g_sky[column * SKY_ROWS + (row >> 16)];
      }
    } else for (int i = 0; i < BEND; ++i){
      struct Knee one;
      one.dx = (d[0] + step[0] * i) >> 7;
      one.dy = (d[1] + step[1] * i) >> 7;
      one.dz = (d[2] + step[2] * i) >> 7;
      knee(&one);
      if (one.dz < 0){
        unsigned same[BEND];
        land_between(&one, &one, same);
        out[i] = same[0];
      } else {
        int column = (one.az >> 16) + (one.az < 0 ? RING_TURN : 0), r = one.row >> 16;
        if (column >= RING_TURN) column -= RING_TURN;
        out[i] = g_sky[column * SKY_ROWS + SKY_AT(r)];
      }
    }
    if (a->thick | b->thick) clouds_between(a, b, out);
    for (int i = 0; i < 3; ++i) d[i] += step[i] * BEND;
    struct Knee* t = a;
    a = b;
    b = t;
  }
}

/* Sample above the ring without stretching its first row to the pole.
 * Looking up through the surface, retain the ceiling's tint and depth. */
unsigned march_overhead(int az, int row){
  unsigned w = g_sky[az * SKY_ROWS + SKY_AT(row)];
  if (!immersion) return w;
  unsigned c = SPREAD(w);
  c = BLEND(light, c, 12);
  int near = 8388608 / fx_max(129, immersion >> 12);
  return (unsigned)near << 16 | UNSPREAD(c);
}

/* Molten stone advects the large plates with the measured current.
 * A second, finer fault network and slow pulses break up the crust.
 * The cached word carries speed, bearing and depth, so a flow never
 * needs another read of the simulation maps. Coordinates are 1/4 m. */
static unsigned lava(int x, int y, int bits, int distance){
  int deep = bits & WET_DEEP;
  int speed = bits & WET_SEA ? 0 : bits >> (WET_CURRENT + 2);
  if (speed){
    int dir = bits >> WET_CURRENT & 3;
    int drift = clock * speed >> 3;
    if (dir & 2) drift = -drift;
    if (dir & 1) y -= drift;
    else x -= drift;
  }
  int u = x + (y >> 2), v = y - (x >> 3);
  int i = ((v >> 2) & 255) * 256 + ((u >> 2) & 255);
  int j = ((x >> 1) & 255) * 256 + ((y >> 1) & 255);
  int edge = -(signed char)g_cracks[i], seam = -(signed char)g_cracks[j];
  int pulse = swell[((clock >> 1) + (u >> 2) + (v >> 3)) & 255];
  int heat = 2 + ((edge + (seam >> 2) + (pulse >> 1)) >> 3);
  if (seam > 39) heat += (seam - 39) >> 3;
  if (distance > 2400) heat = 4 + ((heat - 4) >> 1);
  if ((bits & WET_BEACH) == WET_BEACH) heat = 4 - (deep >> 3);
  else if (deep < 6) heat += 8 - deep;
  heat += speed * 4;
  return magma[fx_clamp(heat, 0, 15)];
}

/* The tangent table cannot reach the nadir. In the last fifteen
 * degrees the horizontal run is less than a third of the drop. Start
 * on the plane below the eye and correct it with the sampled height.
 * All lengths are sixteenths of a metre, as for walk_level. */
unsigned march_plumb(int x, int y){
  int dx = (x * eye.right[0] + y * eye.up[0] + eye.focal * eye.ahead[0]) >> 7;
  int dy = (x * eye.right[1] + y * eye.up[1] + eye.focal * eye.ahead[1]) >> 7;
  int down = -(x * eye.right[2] + y * eye.up[2] + eye.focal * eye.ahead[2]) >> 7;
  int h = eye_height >> 4;
  if (immersion && !reach[2]) return UNSPREAD(blue);
  int k = immersion ? 2 : 0;
  while (k < LEVELS - 1 && !reach[k]) ++k;
  int u = eye.x >> 12, v = eye.y >> 12;
  unsigned* surface = immersion ? g_floor : g_window[k];
  unsigned w = surface[WINDOW_AT(u >> (k+2), v >> (k+2))];
  int drop = fx_max(1, h - (int)(w >> 18));
  int run = 0, a = 0, b = 0;
  for (int pass = 0; pass < 2; ++pass){
    a = dx * drop / down;
    b = dy * drop / down;
    run = fx_max(fx_abs(a), fx_abs(b));
    if (immersion && run >= reach[2] * 16) return UNSPREAD(blue);
    while (k < LEVELS - 1 && run >= (reach[k] << (k+2))) surface = g_window[++k];
    w = surface[WINDOW_AT((u+a) >> (k+2), (v+b) >> (k+2))];
    int next = fx_max(1, h - (int)(w >> 18));
    int error = fx_abs(drop - next);
    drop = next;
    if (error < 4) break;
  }
  unsigned c = SPREAD((w & 65535));
  unsigned air = immersion ? blue : SPREAD((unsigned)g_sky[RING_HORIZON + 4]);
  if (immersion) c = BLEND(c, light, 5);
  else if (now.biome == BIOME_CALDERA && (w >> 16 & 3) == KIND_WATER)
    c = lava((u+a) >> 2, (v+b) >> 2, w & 65535, run);
  else if ((w >> 16 & 3) == KIND_WATER){
    int deep = w & WET_DEEP;
    if ((w & WET_BEACH) == WET_BEACH) c = bed[COVER_WET];
    else {
      c = water_ink[deep];
      if (deep < 16) c = BLEND(c, bed[w >> WET_COVER & 31], 16 - deep);
      unsigned sky = SPREAD((unsigned)g_sky[0]);
      c = BLEND(c, sky, w & WET_SEA ? 4 : 1);
    }
  } else if ((w & 65535) == BLACK_MIRROR){
    unsigned sky = SPREAD((unsigned)g_sky[0]);
    c = BLEND(wall_dark, sky, 26);
  }
  int haze = HAZE(hidden_by_air, run, w);
  c = BLEND(c, air, haze);
  int z = drop * (eye.focal * 128) / down;
  int near = z > 128 ? 8388608 / z : 65535;
  return (unsigned)near << 16 | UNSPREAD(c);
}

/* Water that comes down a cliff: white threads, each at its own pace, over the colour of the shallows. It mirrors
 * nothing, neither the sky nor the sun. `across` tells its threads apart. */
static void fall(struct Ray* a, struct Wet* hit, int across){
  int t = hit->distance;
  int hz = HAZE(hidden_by_air, t, hit->word);
  unsigned own = BLEND(water_ink[3], foam, 9);
  int thread = ripple[(across & 63) * 64 + 17] + 6;
  int down = clock * (5 + (across & 3));
  for (int r = hit->first; r < hit->end; ++r){
    int z = (eye_height >> 4) + (slope[r] * t >> 12) + down;
    int white = thread + ripple[(across & 63) * 64 + (z >> 4 & 63)];
    unsigned c = BLEND(own, foam, fx_clamp(white, 0, 22));
    c = BLEND(c, a->air, hz);
    a->out[r] = (a->out[r] & 0xffff0000u) | UNSPREAD(c);
  }
}

/* Resolve the reflected surface after the entire column is available. */
static void reflect(struct Ray* a, unsigned short* sky, int az, int bottom_row){
  int offset = fx_abs(az - sun_column);
  if (offset > RING_TURN / 2) offset = RING_TURN - offset;
  int glint = now.rain >= 8 ? 0 : fx_max(0, 44 - offset);
  int sunset = sun_row < 50;
  int phase = clock * 2;
  int molten = now.biome == BIOME_CALDERA;
  for (int n = 0; n < a->runs; ++n){
    struct Wet* hit = &a->water[n];
    int t = hit->distance;
    int x = (eye.x >> 14) + ((a->dx >> 2) * t >> 16);
    int y = (eye.y >> 14) + ((a->dy >> 2) * t >> 16);
    int water = (hit->word >> 16 & 3) == KIND_WATER;
    int bits = hit->word & 65535, deep = bits & WET_DEEP;
    if (molten && water){
      unsigned c = lava(x, y, bits, t);
      int hz = HAZE(hidden_by_air, t, hit->word);
      c = BLEND(c, a->air, hz);
      unsigned rgb = UNSPREAD(c);
      for (int r = hit->first; r < hit->end; ++r)
        a->out[r] = (a->out[r] & 0xffff0000u) | rgb;
      /* Distort just the air above the far lip once. Keep original
       * depths so a passing figure is not cut into rippling strips. */
      if (n == a->runs - 1 && t < 9600){
        int band = fx_min(hit->first - a->top, 14);
        int wave = (az * 3 + clock * 3) & 255;
        int strength = (swell[wave] + 32) >> 2;
        for (int j = 1; j < band; ++j){
          int r = hit->first - j;
          unsigned hot = SPREAD((a->out[r] & 65535));
          unsigned above = SPREAD((a->out[r-1] & 65535));
          hot = BLEND(hot, above, strength);
          hot = BLEND(hot, magma[8], (band - j) >> 1);
          a->out[r] = (a->out[r] & 0xffff0000u) | UNSPREAD(hot);
        }
      }
      continue;
    }
    /* Ice is tagged as a reflection, even where a broken edge exposes
     * the face. Its blue grows with depth below that edge. */
    /* A face of ice, or water that falls from a cliff: it stands higher than the eye, or by more than three metres and a
     * quarter of our own height over its foot, which a level surface does not from one sample to the next. */
    int foot = -slope[hit->end - 1] * t >> 12;
    int upright = hit->first < RING_HORIZON - 2 ||
      (hit->end - hit->first >= 5 && foot + (slope[hit->first] * t >> 12) > 48 + (foot > 0 ? foot >> 2 : 0));
    if (upright && water && !molten){
      fall(a, hit, x + y);
      continue;
    }
    int ice = !water && hit->end - hit->first >= 5 && g_cover[land_at(x >> 4, y >> 4)] == COVER_ICE;
    if (!water && bits == BLACK_MIRROR){
      /* The ray continued above the screen to capture the full skyline.
       * At this dark glass the reflected image stays sharp at any angle. */
      int haze = HAZE(hidden_by_air, t, hit->word);
      for (int r = hit->first; r < hit->end; ++r){
        int rr = fx_clamp(RING_HORIZON * 2 - r, 0, RING_HORIZON - 1);
        unsigned there = rr >= a->top && rr < bottom_row ? a->out[rr] & 65535 : sky[rr];
        unsigned c = BLEND(wall_dark, SPREAD(there), 26);
        c = BLEND(c, a->air, haze);
        a->out[r] = (a->out[r] & 0xffff0000u) | UNSPREAD(c);
      }
      continue;
    }
    int sea = water && (bits & WET_SEA);
    int beach = water && (bits & WET_BEACH) == WET_BEACH;
    int broad = (((y >> 2) - (clock >> 3)) & 63) * 64 + (((x >> 2) + (clock >> 4)) & 63);
    /* Bend the ripples with a slower field. Suppress subpixel foam in the
     * distance, where regular sampling would make parallel lines of dots. */
    int small = ((y + (clock >> 2) + (ripple[broad] >> 1)) & 63) * 64 +
                ((x + (clock >> 3) + (y >> 2)) & 63);
    int lean = ripple[small] + (ripple[broad] >> 1);
    /* Outside the glitter path, deep swell can share one reflection
     * between neighbours. Never cross a shore, a gap, or a shallow hit.
     * Keep every original depth for the figures and their shadows. */
    if (!glint && sea && !beach && deep >= 32){
      int end = hit->end, first = hit->first;
      while (n + 1 < a->runs && end - first < 3){
        struct Wet* next = &a->water[n + 1];
        if (next->end != first || (next->word & 0x3c020) != 0x18020) break;
        first = next->first;
        ++n;
      }
      int under = ((first + end - 1) >> 1) - RING_HORIZON;
      if (under < 0) under = 0;
      int line = y + (x >> 3) - phase + swell[(x >> 2) & 255];
      lean += swell[(line + 64) & 255] >> 1;
      int rr = RING_HORIZON - 1 - under + (lean * (under < 40 ? under + 4 : 44) >> 5);
      if (rr < 0) rr = 0;
      if (rr >= RING_HORIZON) rr = RING_HORIZON - 1;
      unsigned there = rr >= a->top && rr < bottom_row ? a->out[rr] & 65535 : sky[rr];
      int much = mirror[under] + 3;
      if (much > 32) much = 32;
      unsigned ocean = water_ink[deep];
      if (swell[line & 255] > 0) ocean = BLEND(ocean, water_ink[0], swell[line & 255] >> 2);
      unsigned c = BLEND(ocean, SPREAD(there), much);
      int hz = HAZE(hidden_by_air, t, hit->word);
      c = BLEND(c, a->air, hz);
      unsigned rgb = UNSPREAD(c);
      for (int r = first; r < end; ++r) a->out[r] = (a->out[r] & 0xffff0000u) | rgb;
      continue;
    }
    int froth = 0;
    unsigned own = SPREAD((unsigned)bits);
    if (water){
      own = water_ink[deep];
      if (deep < 16 || beach){
        unsigned bottom = bed[beach ? COVER_WET : (bits >> WET_COVER) & 31];
        int through = beach ? 32 : 16 - deep;
        own = BLEND(own, bottom, through);
        if (!beach){
          int shine = (lace[small] * (16 - deep)) >> 5;
          own = BLEND(own, foam, shine);
        }
      }
      if (sea){
        /* A train travels north. Perturb the fronts sideways so surf wraps
         * around shoals. Use height on the beach and depth offshore. */
        int line = y + (x >> 3) - phase + swell[(x >> 2) & 255];
        if (beach || deep < 32) line += swell[((x >> 1) + (y >> 2) + (clock >> 2)) & 255] >> 1;
        int wave = swell[line & 255];
        lean += (swell[(line + 64) & 255] >> 1);
        if (beach){
          int edge = wave + 14 - deep;
          froth = fx_max(0, 26 - 3 * fx_abs(edge));
          if (edge > 0) own = BLEND(own, water_ink[0], 12);
        } else {
          int crest = wave + (ripple[small] >> 1) + (ripple[broad] >> 2) - deep;
          if (crest > 7) froth = fx_min(30, (crest - 7) * 3);
          else if (wave > 0) own = BLEND(own, water_ink[0], wave >> 2);
        }
      } else {
        int speed = bits >> (WET_CURRENT + 2);
        if (speed){
          int dir = bits >> WET_CURRENT & 3;
          int along = dir & 1 ? y : x, across = dir & 1 ? x : y;
          along = (dir & 2 ? -along : along) - ((clock * speed) >> 2);
          int streak = ripple[(across & 63) * 64 + ((along >> 2) & 63)];
          froth = fx_clamp(streak * speed + speed * 3 - 6, 0, 29);
          lean += streak;
        }
      }
      if (!beach && deep < 3) froth = fx_max(froth, 16 - deep * 5 + ripple[small]);
      if (sea && !beach && t > 1280 && deep < 12)
        own = BLEND(own, foam, (12 - deep) * fx_min(t - 1280, 2560) >> 12);
      if (froth){
        froth = fx_min(froth, 32);
        /* Average the surf into a pale shoal before it falls below
         * the angular sampling rate. Do not leave moving white dots. */
        if (t > 1280) froth = froth * fx_max(0, 3840 - t) / 2560;
        own = BLEND(own, foam, froth);
      }
    }
    int hz = HAZE(hidden_by_air, t, hit->word);
    /* The sun lies on what is level. A face that stands up shows its own colour, and no path of light on it. */
    int shines = glint && !upright;
    for (int r = hit->first; r < hit->end; ++r){
      int under = r > RING_HORIZON ? r - RING_HORIZON : 0;
      int much = mirror[under];
      int wave = lean * (under < 40 ? under + 4 : 44) >> 5;
      if (!water || beach){
        much = upright ? 5 : 7 + (much >> 1);
        wave >>= 3;
      } else much = (much + 3) * (32 - froth) >> 5;
      if (much > 32) much = 32;
      if (t > 1920) wave = wave * 1920 / t;
      int rr = RING_HORIZON - 1 - under + wave;
      if (rr > RING_HORIZON - 1) rr = RING_HORIZON - 1;
      if (rr < 0) rr = 0;
      unsigned reflected = rr >= a->top && rr < bottom_row ? a->out[rr] : sky[rr];
      unsigned there = reflected & 65535;
      unsigned c = BLEND(own, SPREAD(there), much);
      if (ice) c = BLEND(c, wall_blue, fx_min(24, ((slope[hit->first] - slope[r]) * t) >> 16));
      /* A broken path, narrowing at the horizon. A reflected hill
       * occludes the light, even when a nearby wave leans toward it. */
      if (shines && !(reflected >> 16)){
        if (sunset){
          /* A warm skirt reaches farther down the beach than the bright
           * crests. Elongate the flecks across the path by advancing
           * their phase mostly with angular height. */
          int crest = ripple[((r * 5 - (clock >> 2)) & 63) * 64 + ((az >> 2) & 63)];
          int d = fx_abs(under - sun_row - wave);
          int skirt = glint - (d >> 2);
          if (skirt > 0) c = BLEND(c, ember, skirt >> 1);
          int hot = 35 - 2 * offset - (d >> 2) + crest + (lean >> 1);
          if (hot > 0) c = BLEND(c, fire, fx_min(32, hot));
        } else {
          int d = fx_abs(under - sun_row - wave * 2);
          int hot = glint - (d >> 1) - (fx_abs(ripple[small]) << 1);
          if (hot > 0) c = BLEND(c, fire, fx_min(32, hot));
        }
      }
      c = BLEND(c, a->air, hz);
      a->out[r] = (a->out[r] & 0xffff0000u) | UNSPREAD(c);
    }
  }
}

/* Underwater terrain uses the same occlusion and warp as the land. The
 * ceiling writes its real forward depth, hiding objects in the air while
 * leaving our plane and objects on this side of the surface visible. */
static void submerged(struct Ray* a, unsigned short* sky, int az, int bottom){
  int ray = (az - sun_column) * ANGLE_TURN / RING_TURN;
  int toward = fx_max(0, fx_cos(ray)) >> 9;
  int drift = clock >> 2;
  int shaft = swell[(az * 9 + drift) & 255] + swell[(az * 24 - drift) & 255];
  int beam = fx_max(0, shaft + 6) * (toward + 12) >> 7;
  a->air = BLEND(blue, light, beam);
  int limit = fx_min(250, relief_reach(2));
  if (limit > 1){
    walk_level(a, g_floor, offsets, 1, fx_min(limit, 64), 2, 1);
    if (a->row > a->top && limit > 64) walk_level(a, g_floor, offsets, 64, limit, 2, 3);
  }
  for (int i = 0; i < a->count; ++i) wall(a, a->walls + i);
  for (int r = a->top; r < bottom; ++r){
    unsigned w = r < a->row ? 0 : a->out[r];
    int q = w >> 16;
    if (r < RING_HORIZON){
      int t = ceiling_range[r];
      int z = (t * a->depth_a + (immersion >> 12) * a->depth_b) >> 14;
      if (z < 1 || !q || q * z <= 8388608){
        int broad = swell[(az + (r >> 1) - drift) & 255];
        int wave = ripple[((az + (clock >> 3) + (r >> 2)) & 63) * 64 + ((r + drift + broad) & 63)];
        int openness = fx_clamp(RING_HORIZON - r - 126 + (wave >> 1), 0, 12);
        int index = fx_clamp(ceiling_sky[r] + wave, 0, RING_HORIZON - 1);
        unsigned there = sky[index];
        int k = fx_clamp(11 + (toward >> 2) + (wave >> 1) + beam, 0, 26);
        k = k * (4000 - t) >> 12;
        if (r > RING_HORIZON - 30) k = k * (RING_HORIZON - r) / 30;
        unsigned c = BLEND(a->air, light, k);
        c = BLEND(c, SPREAD(there), openness);
        int near = z > 128 ? 8388608 / z : 65535;
        a->out[r] = (unsigned)near << 16 | UNSPREAD(c);
        continue;
      }
    }
    if (!q) a->out[r] = UNSPREAD(a->air);
    else {
      /* A pair of crossing waves makes a moving net on the bottom.
       * Convert forward depth to range with the same projection as casts. */
      int z = 8388608 / q;
      int scale = a->depth_a + (a->depth_b * slope[r] >> 12);
      int t = scale > 0 ? (z << 14) / scale : 4000;
      int x = (eye.x >> 15) + ((a->dx >> 3) * t >> 16);
      int y = (eye.y >> 15) + ((a->dy >> 3) * t >> 16);
      int glow = lace[((y + drift) & 63) * 64 + ((x + (clock >> 3)) & 63)];
      unsigned c = SPREAD((w & 65535));
      c = BLEND(c, light, 5);
      if (glow && t < 1600) c = BLEND(c, light, glow * (1600 - t) >> 10);
      a->out[r] = (w & 0xffff0000u) | UNSPREAD(c);
    }
  }
}
