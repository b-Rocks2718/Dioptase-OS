/* The outline of far land (far.h).
 *
 * The heights are looked up in two nets around the player, one block in 8 out to 256 and one
 * in 32 out to 1024. A net is a ring: the entry of a place is found by the low bits of its
 * number, and says itself which place it is for, so it is filled only where somebody looks and
 * nothing has to be moved when the player walks.
 *
 * For each of HEADINGS directions the outline keeps, for three layers one behind the other, the
 * highest point as one sees it: its height and one over its distance. How steep the view up to
 * it is, is worked out when a picture is drawn, so that it follows the eye when one jumps or
 * climbs. The renderer fills what no ray has hit below the nearest layer with the colour of the
 * fog, in which the last blocks have vanished, and between the layers with paler ones; from
 * the top of a ridge down mist makes them paler still. */
#include "game.h"
#include "sand.h"
#include "plat.h"
#include "air.h"
#include "far.h"

#define NET 64                       /* cells along each side of a net */
#define NET_CELLS 4096
#define HEADINGS 512
#define HEADING_SHIFT 3              /* angles to a heading */
#define LAYERS 3
#define ALL_HEADINGS 1536            /* LAYERS * HEADINGS */
#define TURNS 8                      /* headings looked at in a tick */
/* From where to where a layer goes, in blocks: the first begins BEHIND the last real ones, however
 * far one sees these. */
#define BEHIND 4
static short layer_from[LAYERS] = {104, 200, 448};
static short layer_to[LAYERS] = {192, 416, 992};
static unsigned char layer_net[LAYERS] = {0, 1, 1};

struct Net {
  int tag[NET_CELLS];                /* which place an entry is for */
  short high[NET_CELLS];
};
static unsigned char net_shift[2] = {3, 5};
/* What the workers read. */
struct Outline {
  int on;
  short high[ALL_HEADINGS];          /* [layer * HEADINGS + heading], in 16ths of a block */
  int part[ALL_HEADINGS];            /* 1 / distance, 16.16 */
};
static struct Outline* outline;
static struct Net* nets;             /* the two of them */
static int next;                     /* the heading whose turn it is */
static int left;                     /* so many are still to be looked at from the last place */
static int seen_X;                   /* that place, in blocks */
static int seen_y;
static int seen_Z;

int far_init(void){
  outline = (struct Outline*)plat_shared_pages(sizeof(struct Outline));
  nets = (struct Net*)plat_alloc(2 * sizeof(struct Net));
  return outline && nets && !deep_far_init() ? 0 : -1;
}

/* The height of the land in a cell of a net, 1 << shift blocks wide. */
static int cell_high(struct Net* n, int shift, int cx, int cz){
  int at = (cx & (NET - 1)) + (cz & (NET - 1)) * NET;
  int tag = (cx & 0x7FFF) | (cz & 0x7FFF) << 15 | 0x40000000;
  if (n->tag[at] != tag){
    int half = 1 << (shift - 1);
    n->high[at] = (short)terra_far((cx << shift) + half, (cz << shift) + half);
    n->tag[at] = tag;
  }
  return n->high[at];
}

/* The height at a place between the middles of four cells, 24.8. */
static int high_at(struct Net* n, int shift, int X, int Z){
  int half = 1 << (shift - 1);
  X -= half;
  Z -= half;
  int cx = X >> shift;
  int cz = Z >> shift;
  int fx = X - (cx << shift);
  int fz = Z - (cz << shift);
  int a = cell_high(n, shift, cx, cz);
  int b = cell_high(n, shift, cx + 1, cz);
  int c = cell_high(n, shift, cx, cz + 1);
  int d = cell_high(n, shift, cx + 1, cz + 1);
  int low = (a << shift) + (b - a) * fx;
  int high = (c << shift) + (d - c) * fx;
  int h = (low << shift) + (high - low) * fz;                            /* times 1 << 2 * shift */
  return shift < 4 ? h << (8 - 2 * shift) : h >> (2 * shift - 8);
}

/* The highest point of a layer in one direction, seen from where the player is. */
static void look_along(int layer, int i){
  struct Net* n = &nets[layer_net[layer]];
  int shift = net_shift[layer_net[layer]];
  int X = win_x + (pl.x >> FIX_SHIFT);
  int Z = win_z + (pl.z >> FIX_SHIFT);
  int eye = (pl.y >> 8) + 400;       /* 24.8 */
  int c = fx_cos(i << HEADING_SHIFT) >> 4;
  int s = fx_sin(i << HEADING_SHIFT) >> 4;
  int best = -0x7FFFFFFF;
  int step = 1 << (shift - (shift > 3 ? 1 : 0));
  int at = layer * HEADINGS + i;
  for (int far = layer_from[layer]; far <= layer_to[layer]; far += step){
    int h = fx_max(high_at(n, shift, X + (c * far >> 12), Z + (s * far >> 12)), TERRA_SEA << 8);
    int slope = (h - eye) * 256 / far;
    if (slope <= best) continue;
    best = slope;
    outline->high[at] = (short)(h >> 4);
    outline->part[at] = 65536 / far;
  }
}

/* One direction anew. */
static void heading(int i){ for (int layer = 0; layer < LAYERS; ++layer) look_along(layer, i); }

void far_open(void){
  far_again();
  if (outline->on == FAR_DEEP){
    deep_far_open();
    return;
  }
  /* Another land may stand under the same numbers. */
  for (int k = 0; k < 2; ++k) for (int i = 0; i < NET_CELLS; ++i) nets[k].tag[i] = 0;
  if (!outline->on) return;
  for (int i = 0; i < HEADINGS; ++i) heading(i);
}

void far_again(void){
  layer_from[0] = (short)(air_sees() + BEHIND);
  deep_far_from(layer_from[0]);
  left = 0;
  seen_y = -100;                     /* as if one had moved */
}

/* Which point of a layer stands highest changes only for somebody who moves: a round of all
 * headings for every two blocks at the most. */
void far_tick(void){
  if (!outline->on) return;
  if (outline->on == FAR_DEEP){
    deep_far_tick();
    return;
  }
  if (!left){
    int X = win_x + (pl.x >> FIX_SHIFT);
    int Z = win_z + (pl.z >> FIX_SHIFT);
    int y = pl.y >> FIX_SHIFT;
    if (fx_abs(X - seen_X) + fx_abs(Z - seen_Z) + fx_abs(y - seen_y) < 2) return;
    seen_X = X;
    seen_y = y;
    seen_Z = Z;
    left = HEADINGS;
  }
  for (int k = 0; k < TURNS; ++k){
    heading(next);
    next = (next + 1) & (HEADINGS - 1);
  }
  left -= TURNS;
}

void far_show(int on){ outline->on = on; }

/* How steep the outline of a layer stands over the eye in a direction, 16.16, between two
 * headings. */
static int steep(int layer, int eye, int angle){
  int i = layer * HEADINGS + (angle >> HEADING_SHIFT & (HEADINGS - 1));
  int j = layer * HEADINGS + ((angle >> HEADING_SHIFT) + 1 & (HEADINGS - 1));
  int t = angle & ((1 << HEADING_SHIFT) - 1);
  int a = ((outline->high[i] << 4) - eye) * (outline->part[i] >> 2) >> 6;
  int b = ((outline->high[j] << 4) - eye) * (outline->part[j] >> 2) >> 6;
  return a + ((b - a) * t >> HEADING_SHIFT);
}

/* The first row from which on rays climb less than `limit` (tau, but 16.16). */
static int row_under(struct View* v, int limit, int row0, int row1){
  while (row0 < row1){
    int middle = (row0 + row1) >> 1;
    if ((v->tau[middle] >> (TAU_SHIFT - FIX_SHIFT)) < limit) row1 = middle;
    else row0 = middle + 1;
  }
  return row0;
}

/* The first row of [r, row1) that no ray has filled, or row1. Four rows at a time, since
 * nearly all of them are filled where this is asked: only a free one has the SKY_BIT. */
#define FREE_ROWS 0x80008000u
static int next_free(unsigned short* out, int r, int row1){
  while (r < row1 && (r & 3)){
    if (out[r] == SKY_BIT) return r;
    r += 1;
  }
  while (r < row1){
    unsigned* two = (unsigned*)(out + r);
    if ((two[0] | two[1]) & FREE_ROWS) break;
    r += 4;
  }
  while (r < row1 && out[r] != SKY_BIT) r += 1;
  return fx_min(r, row1);
}

void far_column(struct View* v, int angle, int length, unsigned short* out, unsigned short* deep, int row0, int row1, int deep_as){
  if (!outline || !outline->on || v->sky_only) return;
  if (outline->on == FAR_DEEP){
    deep_far_column(v, angle, length, out, deep, row0, row1, deep_as);
    return;
  }
  int eye = v->eye_y >> 8;
  int near = row_under(v, FXMUL(steep(0, eye, angle), length), row0, row1);
  int middle = row_under(v, FXMUL(steep(1, eye, angle), length), row0, near);
  /* The farthest goes up to the horizon at least. */
  int far = row_under(v, FXMUL(fx_max(steep(2, eye, angle), 0), length), row0, middle);
  int top = far;
  unsigned short* mist = v->ridge + RIDGE_STEPS;
  for (int r = far; r < near; ++r){
    if (r == middle){
      top = r;
      mist = v->ridge;
    }
    if (out[r] != SKY_BIT) continue;
    out[r] = mist[fx_min((r - top) >> 1, RIDGE_STEPS - 1)];
    deep[r] = (unsigned short)deep_as;
  }
  int odd = (int)((unsigned)(int)out >> (FAN_COL_SHIFT + 1) & 1);       /* the renderer lets two columns share a ray */
  int r = near;
  while ((r = next_free(out, r, row1)) < row1){
    do {
      out[r] = (r ^ odd) & 1 ? v->haze_too[r] : v->haze[r];
      deep[r] = (unsigned short)deep_as;
      r += 1;
    } while (r < row1 && out[r] == SKY_BIT);
  }
}
