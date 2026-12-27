/* The painted sky. Three pictures side by side go once round the horizon, and what a pixel shows
 * depends on nothing but the direction of its ray. The two angles of the rays are worked out
 * every 16 pixels each way, and only when some sky is seen; between those they go in straight
 * lines. A texel is about four pixels wide, so its edges are softened as those of near walls
 * are: each pixel of a square of 2 x 2 looks a part of a texel beside its place. */
#include "../crt/string.h"
#include "fx.h"
#include "draw.h"
#include "span.h"
#include "sky.h"
#include "plat.h"

#define ACROSS 21                    /* places where rays are worked out, 16 pixels apart */
#define DOWN 16
#define TEXELS 384                   /* round the horizon */
#define NORTH 14507                  /* column 85 of them lies north: 85 / 384 of a turn */
#define LEVEL 78                     /* the row that lies on the horizon; row 0 is overhead */
#define ROW_ANGLE 312                /* 78 rows for a quarter turn, in 1/65536 row */
#define ALL_FIELDS 0x200802          /* one in each of the three fields of a word of light */

static unsigned heading[336];        /* clockwise, the whole 32 bits to the turn */
static int height[336];              /* the row of the picture, 16.16 */
static int ready;
static int first;                    /* rows of this process */
static int end;
static int focal_now;
static unsigned light[4];            /* the step of light at the four places of the dither */
static struct Picture band[3];
static int band_name = -1;           /* what they were looked up for: the name's offset, and the region */
static struct RegionHeader* band_region;

#ifndef DELVE_HOST
/* Each pane has its own palette. Cache only colours actually used in this
 * band, separately for the four dither steps. sky.s uses these layouts. */
struct Pane {
  unsigned* palette;
  unsigned short colour[1024];
};

/* Column bases avoid a division and a pane lookup for each ray. */
struct Column {
  unsigned char* pixels;
  struct Pane* pane;
};

/* One entry per screen position in the repeating four by four pattern. */
struct Phase {
  unsigned du;
  int dv;
  int offset;                       /* bytes into the pane's colour array */
  unsigned light;
};

static struct Pane panes[3];
static struct Column columns[384];
static struct Phase phases[16];
static int prepared;
static int queued;                   /* texture of the deferred panorama, or -1 */
static short left[VIEW_H];
static short right[VIEW_H];
void sky_mark(unsigned short* pic, unsigned short* deep, int count);

void sky_pixels(unsigned* u, int* v, int x0, int x1, int y, struct Column* cols, struct Phase* row);
#endif

/* Start a band without doing any projection work until a sky face survives. */
void sky_begin(int row0, int row1, int focal, int bright){
  ready = 0;
#ifndef DELVE_HOST
  queued = -1;
  prepared = 0;
#endif
  first = row0;
  end = row1;
  focal_now = focal;
  for (int k = 0; k < 4; ++k) light[k] = ((unsigned)bright * ALL_FIELDS + g_grain[k]) & LIGHT_BITS;
}

/* The angles of the rays at the corners of all squares that this process's rows touch. */
static void rays(void){
  ready = 1;
  for (int j = first >> 4; j <= (end >> 4) + 1 && j < DOWN; ++j)
    for (int i = 0; i < ACROSS; ++i){
      int d[3];
      int side = 32 * i - 319;
      int up = VIEW_H - 1 - 32 * j;
      for (int k = 0; k < 3; ++k) d[k] = (g_eye.fw[k] * focal_now * 2 + g_eye.rt[k] * side + g_eye.up[k] * up) >> 6;
      heading[j * ACROSS + i] = (unsigned)(ANGLE_QUARTER - fx_atan2(d[1], d[0]) + NORTH) << 16;
      height[j * ACROSS + i] = LEVEL * 65536 - fx_turn(0, fx_atan2(d[2], fx_hypot(d[0], d[1]))) * ROW_ANGLE;
    }
}

/* The three pictures: that of the faces, and those with _2 and _3 after its name. */
static void find_band(int tex){
  char name[40];
  int n = 0;
  char* s = region_name(g_region.tex[tex]);
  band_name = g_region.tex[tex];
#ifndef DELVE_HOST
  prepared = 0;
#endif
  band_region = g_region.head;
  while (s[n] && n < 36){
    name[n] = s[n];
    ++n;
  }
  name[n] = '_';
  name[n + 2] = 0;
  band[0] = g_textures[tex];
  for (int i = 1; i < 3; ++i){
    name[n + 1] = (char)('1' + i);
    if (picture_named(name, &band[i])) band[i] = band[0];
  }
#ifndef DELVE_HOST
  for (int i = 0; i < TEXELS; ++i){
    columns[i].pixels = band[i >> 7].level[0] + (i & 127);
    columns[i].pane = &panes[i >> 7];
  }
#endif
}

/* A visible interval from the coverage test. Both paths use the same ray grid. */
static void paint_sky(int tex, int y, int x0, int x1){
  static unsigned beside[4] = {0, 5592405, 8388608, 2796202};      /* 0, 1/2, 3/4, 1/4 texel of a turn */
  static int below[4] = {0, 32768, 16384, 49152};
  if (band_name != g_region.tex[tex] || band_region != g_region.head) find_band(tex);
  if (!ready) rays();
#ifndef DELVE_HOST
  if (!draw_reference){
    if (!prepared){
      for (int i = 0; i < 3; ++i){
        panes[i].palette = band[i].palette;
        fill_words((unsigned*)panes[i].colour, 0xFFFFFFFFu, 512);
      }
      for (int i = 0; i < 16; ++i){
        int k = g_order[i >> 2][i & 3];
        int side = ((i >> 1) & 2) + (i & 1);
        phases[i].du = beside[side];
        phases[i].dv = below[side];
        phases[i].offset = k * 512;
        phases[i].light = light[k];
      }
      prepared = 1;
    }
    int row = (y >> 4) * ACROSS;
    sky_pixels(heading + row, height + row, x0, x1, y, columns, phases + (y & 3) * 4);
    return;
  }
#endif
  unsigned short* pic = g_pic + y * VIEW_W;
  unsigned short* deep = g_deep + y * VIEW_W;
  unsigned char* order = g_order[y & 3];
  int odd = (y & 1) * 2;
  int part = y & 15;
  int x = x0;
  while (x < x1){
    int i = x >> 4;
    int at = (y >> 4) * ACROSS + i;
    int stop = fx_min(x1, (i + 1) * 16);
    unsigned u0 = heading[at] + (unsigned)(((int)(heading[at + ACROSS] - heading[at]) >> 4) * part);
    unsigned u1 = heading[at + 1] + (unsigned)(((int)(heading[at + ACROSS + 1] - heading[at + 1]) >> 4) * part);
    int v0 = height[at] + ((height[at + ACROSS] - height[at]) >> 4) * part;
    int v1 = height[at + 1] + ((height[at + ACROSS + 1] - height[at + 1]) >> 4) * part;
    int du = (int)(u1 - u0) >> 4;
    int dv = (v1 - v0) >> 4;
    unsigned u = u0 + (unsigned)(du * (x & 15));
    int v = v0 + dv * (x & 15);
    for (; x < stop; ++x){
      int side = odd + (x & 1);
      int column = (int)MULHU(u + beside[side], TEXELS);
      int row = (v + below[side]) >> 16;
      if (row < 0) row = 0;
      if (row > 127) row = 127;
      struct Picture* p = &band[column >> 7];
      int k = order[x & 3];
      unsigned w = light[k] | p->palette[p->level[0][(row << 7) + (column & 127)]];
      unsigned short* t = g_shade + k * 3;
      pic[x] = (unsigned short)(t[((w >> 1) & 1023) << 4] | t[(((w >> 11) & 1023) << 4) + 1] | t[(((w >> 21) & 1023) << 4) + 2]);
      deep[x] = 0;
      u += (unsigned)du;
      v += dv;
    }
  }
}

/* Sky has zero depth. Leave a distinct marker until opaque pieces have
 * covered it. Every run uses the absolute ray grid, so it is safe to
 * merge intervals on one row and skip pixels between them. */
void sky_run(int tex, int y, int x0, int x1){
#ifndef DELVE_HOST
  if (!draw_reference){
    int start = y * VIEW_W + x0;
    sky_mark(g_pic + start, g_deep + start, x1 - x0);
    if (queued < 0){
      queued = tex;
      for (int i = first; i < end; ++i){
        left[i] = VIEW_W;
        right[i] = 0;
      }
    }
    if (tex == queued){
      if (x0 < left[y]) left[y] = (short)x0;
      if (x1 > right[y]) right[y] = (short)x1;
      return;
    }
    /* A different panorama on the same screen is painted immediately. */
  }
#endif
  paint_sky(tex, y, x0, x1);
}

#ifndef DELVE_HOST
/* As with a wall, a gap in the world takes the colour of its neighbour
 * before an opaque piece can cover that neighbour. */
void sky_neighbour(int y, int x){
  paint_sky(queued, y, x, x + 1);
}

/* By now all gaps are filled, and each winning opaque run has replaced
 * its marker. Only visible sky pixels can still carry SKY_PENDING. */
void sky_finish(void){
  if (queued < 0) return;
  for (int y = first; y < end; ++y) if (left[y] < right[y]) paint_sky(queued, y, left[y], right[y]);
}
#endif
