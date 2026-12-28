/* From the ring to the screen (view.h). Where a pixel looks, as a direction and an angle, is calculated at the
 * corners of squares of 16 x 16 pixels and in straight lines between them. Error increases near the poles.
 * The five and six bits of each colour become four with a dither of 4 x 4. */
#include "view.h"

unsigned short* g_pic;
unsigned short* g_deep;

#define SQUARE 16

/* The dither, ready to be added to a colour of the ring: 0..1 of the last bit of blue and red, 0..3 of green. */
static unsigned dither[8] = {
  0x08410000, 0x08610020,
  0x00200861, 0x00000841,
  0x08610020, 0x08410000,
  0x00000841, 0x00200861,
};

#ifndef HOST_BUILD
/* All four corners are in bounds and on the same side of the seam.
 * The first four pairs give left and right starts, then edge increments.
 * Each ray occupies 512 words, eleven bits of an address. With paired
 * rays there is one for two directions. */
void warp_square(unsigned* ring, unsigned short* pic, unsigned short* deep, int* edges, unsigned* noise, int h, int y, int paired);
/* The same for a ring with a column for each direction, in an order that spares its pages. */
void warp_halves(unsigned* ring, unsigned short* pic, unsigned short* deep, int* edges, unsigned* noise, int h, int y);
#endif

/* One octant of directions. At 2048 intervals the nearest entry is
 * within 1/16 ring pixel. Initialize once in march_init before fork. */
/* Direction and length lie side by side: whoever wants the one mostly wants the other. */
struct Octant {
  unsigned short angle;
  unsigned short length;
};
static struct Octant octant[2049];

/* Radius factor in 2.14, for a vector with the greater component 1. */
void warp_init(void){
  for (int i = 0; i <= 2048; ++i){
    /* fx_atan2 returns a wrapped turn. Near zero a small negative
     * rounding error would otherwise become almost a full turn. */
    octant[i].angle = (unsigned short)fx_max(0, (short)fx_atan2(i * 7, 14336));
    octant[i].length = (unsigned short)fx_isqrt(16384 * 16384 + i * i * 64);
  }
}

/* The ratio of the smaller to the larger absolute component specifies
 * both direction and length. Corner magnitudes fit in 17 bits. */
int warp_angle(int y, int x, int* length){
  int a = x < 0 ? -x : x, b = y < 0 ? -y : y;
  int large = a > b ? a : b, small = a > b ? b : a;
  int index = large ? (small * 2048 + (large >> 1)) / large : 0;
  struct Octant* o = octant + index;
  if (length) *length = (int)((unsigned)large * o->length >> 14);
  int angle = o->angle;
  if (a < b) angle = ANGLE_QUARTER - angle;
  if (x < 0) angle = ANGLE_HALF - angle;
  return y < 0 ? -angle : angle;
}

/* Where a pixel looks: the ring's column from the middle one, and its row, 16.16. */
static void look(struct Camera* c, int middle, int x, int y, int* out){
  int dx = (x * c->right[0] + y * c->up[0] + c->focal * c->ahead[0]) >> 6;
  int dy = (x * c->right[1] + y * c->up[1] + c->focal * c->ahead[1]) >> 6;
  int dz = (x * c->right[2] + y * c->up[2] + c->focal * c->ahead[2]) >> 6;
  int length;
  int az = warp_angle(dy, dx, &length);
  int up = warp_angle(dz, length, NULL);
  out[0] = fx_turn(middle, az) * RING_TURN;
  out[1] = (RING_HORIZON << 16) + 32768 - up * RING_TURN;
}

#define HALF_WIDE 160                /* samples in a row of the high view */
/* One sample per two-by-two patch (march_high). Keep different dither thresholds on
 * the four pixels. Partial bands own only their own rows, even when the
 * band starts in the second half of a patch. */
static void remote_rows(int row0, int row1){
  unsigned words[HALF_WIDE];
  for (int row = row0 & ~1; row < row1; row += 2){
    march_high(VIEW_H / 2 - row - 1, words);
    for (int j = row; j < row + 2; ++j){
      if (j < row0 || j >= row1) continue;
      unsigned* pic = (unsigned*)(g_pic + j * VIEW_W);
      unsigned* deep = (unsigned*)(g_deep + j * VIEW_W);
      unsigned* noise = dither + (j & 3) * 2;
      for (int x = 0; x < HALF_WIDE; ++x){
        unsigned w = words[x], near = w >> 16, colour = w & 65535;
        unsigned k = (colour | colour << 16) + noise[x & 1];
        pic[x] = (k >> 4 & 0x0f000f00u) | (k >> 3 & 0x00f000f0u) | (k >> 1 & 0x000f000fu);
        deep[x] = near | near << 16;
      }
    }
  }
}

/* Airborne points in the Taken land. Each hand projects the same
 * drifting world-space field before the march. Only the few visible
 * points need a record. Blending is confined to the owned warp band. */
#define SEEDS 168
struct Spore {
  short x;
  short y;
  unsigned short near;
  unsigned short colour;
};
static struct Spore spores[SEEDS];
static int visible_spores;

/* Wrap around the eye in a 128 m box, measured in sixteenths.
 * The light rises independently of camera roll and bank. */
void warp_spores(struct Camera* c, int active, int time){
  visible_spores = 0;
  if (!active) return;
  unsigned seed = 9711;
  for (int i = 0; i < SEEDS; ++i){
    seed = seed * 1664525u + 1013904223u;
    int x = (((int)(seed >> 21) + (time >> 1) - (c->x >> 12)) & 2047) - 1024;
    int y = (((int)(seed >> 10) - (c->y >> 12)) & 2047) - 1024;
    int z = (((int)(seed & 1023) * 2 + (time >> (i & 1)) - (c->z >> 12)) & 2047) - 1024;
    int d = (x*c->ahead[0] + y*c->ahead[1] + z*c->ahead[2]) >> 14;
    if (d < 96 || d > 1120) continue;
    int u = (x*c->right[0] + y*c->right[1] + z*c->right[2]) >> 14;
    int a = VIEW_W/2 + u*c->focal/d;
    if ((unsigned)a >= VIEW_W) continue;
    int v = (x*c->up[0] + y*c->up[1] + z*c->up[2]) >> 14;
    int b = VIEW_H/2 - v*c->focal/d;
    if ((unsigned)b >= VIEW_H) continue;
    struct Spore* m = &spores[visible_spores++];
    m->x = (short)a;
    m->y = (short)b;
    m->near = (unsigned short)(d > 128 ? 8388608 / d : 65535);
    m->colour = i & 1 ? 0xe8f : 0x9fe;
  }
}

/* Draw a soft halo only on the closer spores. Test against terrain
 * depth without obscuring the aircraft and instruments drawn later. */
static void pollen(int first, int end){
  for (int n = 0; n < visible_spores; ++n){
    struct Spore* m = spores + n;
    if (m->y < first-1 || m->y > end) continue;
    int size = m->near > 10800;
    for (int y = m->y-size; y <= m->y+size; ++y){
      if (y < first || y >= end) continue;
      for (int x = m->x-size; x <= m->x+size; ++x){
        if ((unsigned)x >= VIEW_W) continue;
        int i = y*VIEW_W+x;
        if (g_deep[i] >= m->near) continue;
        unsigned k = x == m->x && y == m->y ? size ? 13 : 8 : 3;
        unsigned a = g_pic[i], b = m->colour;
        g_pic[i] = (unsigned short)((((a & 0xf0f)*(16-k) + (b & 0xf0f)*k) >> 4 & 0xf0f) |
          (((a & 0xf0)*(16-k) + (b & 0xf0)*k) >> 4 & 0xf0));
      }
    }
  }
}

/* Reuse the two right corners as the next square's left corners. The
 * seam and the poles use scalar sampling to wrap or clamp every pixel. */
void warp_rows(struct Camera* c, int row0, int row1){
  if (!g_columns){ remote_rows(row0, row1); return; }
  /* The table of the dither lies beside the corners, to spare a page. */
  unsigned noise[8];
  for (int i = 0; i < 8; ++i) noise[i] = dither[i];
  int middle = warp_angle(c->ahead[1], c->ahead[0], NULL) & ANGLE_MASK;
  int base = (middle * RING_TURN + 32768) >> 16;    /* the middle column */
  int rest = middle * RING_TURN + 32768 & 65535;
  int p[4][2];
  /* Keep the interpolation grid anchored to the screen even when
   * the requested band starts inside a square. The scalar first
   * fragment skips the preceding hand's rows without changing slopes. */
  for (int y0 = row0 & ~(SQUARE - 1); y0 < row1; y0 += SQUARE) for (int x0 = 0; x0 < VIEW_W; x0 += SQUARE){
    int h = row1 - y0 < SQUARE ? row1 - y0 : SQUARE;
    /* In half pixels from the middle of the screen would be finer; a whole one is not seen. */
    for (int i = 0; i < 4; i += 2){
      int y = VIEW_H / 2 - (y0 + (i >> 1) * SQUARE);
      if (!x0) look(c, middle, -VIEW_W / 2, y, p[i]);
      else {
        p[i][0] = p[i+1][0];
        p[i][1] = p[i+1][1];
      }
      look(c, middle, x0 + SQUARE - VIEW_W / 2, y, p[i+1]);
    }
    int lu = (p[2][0] - p[0][0]) / SQUARE, ru = (p[3][0] - p[1][0]) / SQUARE;
    int lv = (p[2][1] - p[0][1]) / SQUARE, rv = (p[3][1] - p[1][1]) / SQUARE;
#ifndef HOST_BUILD
    int edges[8];
    int shift = (base << 16) + rest;
    if (p[0][0] + shift < 0) shift += RING_TURN << 16;
    if (p[0][0] + shift >= RING_TURN << 16) shift -= RING_TURN << 16;
    int inside = 1;
    for (int i = 0; i < 4; ++i)
      if ((unsigned)(p[i][0] + shift) >= RING_TURN << 16 || (unsigned)p[i][1] >= PLUMB_ROW << 16) inside = 0;
    if (inside && y0 >= row0){
      int at = y0 * VIEW_W + x0;
      edges[0] = p[0][0] + shift;
      edges[1] = p[0][1];
      edges[2] = p[1][0] + shift;
      edges[3] = p[1][1];
      edges[4] = lu; edges[5] = lv; edges[6] = ru; edges[7] = rv;
      if (g_paired) warp_square(g_ring, g_pic + at, g_deep + at, edges, noise, h, y0, 1);
      else warp_halves(g_ring, g_pic + at, g_deep + at, edges, noise, h, y0);
      continue;
    }
#endif
    /* Cache each two-by-two patch only inside this square and band.
     * An odd first row computes the same sample as its neighbour. */
    unsigned plumb[8];              /* SQUARE / 2 horizontal pairs */
    int have = 0;
    for (int j = y0 < row0 ? row0 - y0 : 0; j < h; ++j){
      int u0 = p[0][0] + lu * j, u1 = p[1][0] + ru * j;
      int v0 = p[0][1] + lv * j, v1 = p[1][1] + rv * j;
      /* Columns of the ring, one or two directions wide, with eleven bits of fraction, as in warp_square. */
      int u = (u0 + rest + (base << 16)) >> (5 + g_paired), v = v0, du = (u1 - u0) / SQUARE >> (5 + g_paired), dv = (v1 - v0) / SQUARE;
      int y = y0 + j;
      if (!(j & 1)) have = 0;
      for (int i = 0; i < SQUARE; ++i, u += du, v += dv){
        int column = u >> 11, r = v >> 16;
        if (column < 0) column += RING_TURN >> g_paired;
        if (column >= RING_TURN >> g_paired) column -= RING_TURN >> g_paired;
        unsigned w;
        if (r >= PLUMB_ROW){
          int n = i >> 1;
          if (!(have & (1 << n))){
            plumb[n] = march_plumb(x0 + 2*n + 1 - VIEW_W / 2, VIEW_H / 2 - (y | 1));
            have |= 1 << n;
          }
          w = plumb[n];
        } else if (r < 0) w = march_overhead(column << g_paired, r);
        else w = g_ring[column * RING_ROWS + r];
        unsigned k = (w & 0xFFFF) + ((noise[(y & 3) * 2 + ((i >> 1) & 1)] >> ((i & 1) * 16)) & 65535);
        g_pic[y * VIEW_W + x0 + i] = (unsigned short)((k >> 4 & 0xF00) | (k >> 3 & 0xF0) | (k >> 1 & 15));
        g_deep[y * VIEW_W + x0 + i] = (unsigned short)(w >> 16);
      }
    }
  }
  if (visible_spores) pollen(row0, row1);
}
