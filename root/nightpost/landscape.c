#include "landscape.h"

#define DISTRICT_COUNT 6
#define RAIL_RGB(r, g, b) ((r) | ((g) << 4) | ((b) << 8))

/* A set of low-contrast inks used to draw one district as a dispatch chart. */
struct DistrictInk {
  unsigned short land;
  unsigned short contour;
  unsigned short hill;
  unsigned short shore;
  unsigned short river;
  unsigned short ripple;
  unsigned short shadow;
  unsigned short roof;
  unsigned short window;
};

/* The chart keeps its terrain darker than the operating signals and routes. */
static const struct DistrictInk district_ink[DISTRICT_COUNT] = {
  {RAIL_RGB(2, 4, 4), RAIL_RGB(3, 5, 5), RAIL_RGB(2, 3, 4),
   RAIL_RGB(3, 5, 6), RAIL_RGB(1, 2, 4), RAIL_RGB(2, 4, 5),
   RAIL_RGB(1, 3, 3), RAIL_RGB(4, 5, 5), RAIL_RGB(7, 6, 4)},
  {RAIL_RGB(2, 4, 3), RAIL_RGB(3, 5, 4), RAIL_RGB(2, 3, 3),
   RAIL_RGB(4, 6, 4), RAIL_RGB(1, 3, 4), RAIL_RGB(2, 4, 5),
   RAIL_RGB(1, 2, 2), RAIL_RGB(4, 5, 3), RAIL_RGB(6, 6, 3)},
  {RAIL_RGB(4, 3, 5), RAIL_RGB(5, 4, 6), RAIL_RGB(3, 2, 4),
   RAIL_RGB(5, 4, 6), RAIL_RGB(2, 2, 5), RAIL_RGB(3, 3, 6),
   RAIL_RGB(2, 2, 4), RAIL_RGB(5, 4, 5), RAIL_RGB(7, 5, 3)},
  {RAIL_RGB(4, 5, 7), RAIL_RGB(5, 6, 8), RAIL_RGB(3, 4, 6),
   RAIL_RGB(5, 6, 8), RAIL_RGB(2, 4, 6), RAIL_RGB(3, 5, 7),
   RAIL_RGB(2, 3, 5), RAIL_RGB(5, 6, 8), RAIL_RGB(8, 7, 5)},
  {RAIL_RGB(3, 4, 5), RAIL_RGB(4, 5, 6), RAIL_RGB(2, 3, 4),
   RAIL_RGB(4, 5, 6), RAIL_RGB(2, 3, 5), RAIL_RGB(3, 4, 6),
   RAIL_RGB(2, 3, 4), RAIL_RGB(5, 5, 7), RAIL_RGB(8, 7, 4)},
  {RAIL_RGB(4, 3, 4), RAIL_RGB(6, 4, 5), RAIL_RGB(3, 3, 4),
   RAIL_RGB(5, 5, 6), RAIL_RGB(2, 3, 5), RAIL_RGB(3, 4, 6),
   RAIL_RGB(2, 2, 3), RAIL_RGB(6, 4, 5), RAIL_RGB(8, 6, 4)}
};

/* The ordered stipple lets adjacent RGB444 colors shade into each other. */
static const unsigned char stipple[16] = {
  0, 8, 2, 10, 12, 4, 14, 6,
  3, 11, 1, 9, 15, 7, 13, 5
};

/* Clip each horizontal run before forming its RAM address. */
static void span(unsigned short *pixels, int x0, int x1, int y, unsigned short color) {
  unsigned short *row;
  int x;

  if (y < 0 || y >= LANDSCAPE_HEIGHT || x1 < 0 || x0 >= LANDSCAPE_WIDTH) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= LANDSCAPE_WIDTH) x1 = LANDSCAPE_WIDTH - 1;
  row = pixels + y * LANDSCAPE_WIDTH;
  for (x = x0; x <= x1; ++x) row[x] = color;
}

/* Sparse detail can safely straddle the canvas edge. */
static void dot(unsigned short *pixels, int x, int y, unsigned short color) {
  if (x >= 0 && x < LANDSCAPE_WIDTH && y >= 0 && y < LANDSCAPE_HEIGHT) {
    pixels[y * LANDSCAPE_WIDTH + x] = color;
  }
}

/* Fill a bounded rectangle using the same clipping as a horizontal run. */
static void slab(unsigned short *pixels, int x, int y, int wide, int tall,
                 unsigned short color) {
  int end = y + tall;
  for (; y < end; ++y) span(pixels, x, x + wide - 1, y, color);
}

/* Use a per-scene deterministic scatter so the landscape stays put on retries. */
static unsigned int scatter(unsigned int *seed) {
  unsigned int word = *seed;
  word ^= word << 13;
  word ^= word >> 17;
  word ^= word << 5;
  *seed = word;
  return word;
}

/* Draw a branch silhouette in widened tiers and leave a little visible trunk. */
static void pine(unsigned short *pixels, int x, int y, int height,
                 unsigned short shade, unsigned short light) {
  int dy;

  for (dy = 0; dy < height - 1; ++dy) {
    int w = (dy + 2) >> 2;
    int jag = (dy & 3) == 3;
    span(pixels, x - w - jag, x + w, y + dy, shade);
    if (w >= 2 && (dy & 3) == 2) dot(pixels, x - w, y + dy, light);
  }
  span(pixels, x - (height >> 4), x + (height >> 4), y + height - 1, shade);
}

/* Paint lamplit cottages in small footprints to keep the railroad in scale. */
static void cottage(unsigned short *pixels, int x, int y, int size,
                    const struct DistrictInk *ink) {
  span(pixels, x + 1, x + size - 2, y, ink->roof);
  slab(pixels, x, y + 1, size, 2, ink->roof);
  slab(pixels, x + 1, y + 3, size, 2, ink->shadow);
  dot(pixels, x + 1, y + 3, ink->window);
}

/* Contour rings follow slightly offset parabolas so slopes show a lit edge. */
static void contour(unsigned short *pixels, int x, int y, int wide, int tall,
                    unsigned short rim, unsigned short inside) {
  int dy;
  int curve = tall * tall;

  for (dy = 1 - tall; dy < tall; ++dy) {
    int size = wide - (dy * dy * wide) / curve + ((dy & 3) == 0);
    span(pixels, x - size, x + size, y + dy, inside);
    dot(pixels, x - size, y + dy, rim);
    dot(pixels, x + size, y + dy, rim);
  }
}

/* Break up every flat field with sparse, two-ink grains that survive RGB444 quantization. */
static void paper(unsigned short *pixels, const struct DistrictInk *ink,
                  unsigned int *seed) {
  int i;

  slab(pixels, 0, 0, LANDSCAPE_WIDTH, LANDSCAPE_HEIGHT, ink->land);
  for (i = 0; i < 2400; ++i) {
    unsigned int word = scatter(seed);
    int x = word & 511;
    int y = (word >> 9) & 255;
    unsigned short color = ink->contour;
    if (word & (1u << 17)) color = ink->hill;
    dot(pixels, x, y, color);
  }
}

/* Sample a hand-drawn profile whose control points are sixteen pixels apart. */
static int sample_profile(const short *knots, int coordinate) {
  int i = coordinate >> 4;
  return knots[i] + ((knots[i + 1] - knots[i]) * (coordinate & 15)) / 16;
}

/* Reflect faint horizontal streaks in ground fog, river or open water. */
static void streaks(unsigned short *pixels, const short *knots, int half,
                    int from, int to, const struct DistrictInk *ink) {
  int y;

  for (y = from; y < to; ++y) {
    int x = sample_profile(knots, y);
    int w = half + ((y >> 2) & 3);
    span(pixels, x - w - 2, x + w + 2, y, ink->shore);
    span(pixels, x - w, x + w, y, ink->river);
    if ((y & 3) == 2) {
      int bend = ((y >> 1) & 7) - 4;
      span(pixels, x + bend - 3, x + bend + 2, y, ink->ripple);
    }
    if (half > 19 && (y & 7) == 5) span(pixels, x - 16, x - 11, y, ink->ripple);
  }
}

/* Scatter stylized conifers around one chosen stand instead of across water. */
static void woodland(unsigned short *pixels, int x, int y, int count,
                     unsigned int *seed, const struct DistrictInk *ink) {
  int i;
  for (i = 0; i < count; ++i) {
    unsigned int word = scatter(seed);
    int dx = (int)(word & 31) - 16;
    int dy = (int)((word >> 5) & 31) - 16;
    if (dx * dx + dy * dy <= 240) {
      pine(pixels, x + dx, y + dy, 4 + ((word >> 10) & 3), ink->shadow, ink->contour);
    }
  }
}

/* Lines of small roofs leave streets and alleys in the chart's existing ink. */
static void hamlet(unsigned short *pixels, int x, int y, int blocks,
                   unsigned int *seed, const struct DistrictInk *ink) {
  int i;
  for (i = 0; i < blocks; ++i) {
    unsigned int word = scatter(seed);
    int ux = x + (i & 3) * 8 + (word & 1);
    int uy = y + (i >> 2) * 9 + ((word >> 1) & 3);
    if (word & 16) cottage(pixels, ux, uy, 4 + ((word >> 5) & 1), ink);
  }
}

/* Pastures overlap a gentle stream, with village lights in the east. */
static void meadow(unsigned short *pixels, unsigned int *seed,
                   const struct DistrictInk *ink) {
  static const short brook[16] = {38, 42, 33, 28, 30, 26, 19, 16,
                                  20, 27, 29, 20, 7, 2, 10, 12};
  int y;

  contour(pixels, 138, 40, 75, 25, ink->contour, ink->hill);
  contour(pixels, 146, 35, 50, 15, ink->contour, ink->hill);
  contour(pixels, 95, 160, 72, 32, ink->contour, ink->hill);
  contour(pixels, 92, 165, 53, 21, ink->contour, ink->hill);
  for (y = 135; y < 180; y += 4) {
    int spread = 180 - y;
    span(pixels, 91 - spread, 91 + spread, y, ink->shadow);
  }
  streaks(pixels, brook, 5, 0, LANDSCAPE_HEIGHT, ink);
  hamlet(pixels, 171, 49, 16, seed, ink);
  hamlet(pixels, 171, 159, 12, seed, ink);
  woodland(pixels, 150, 105, 34, seed, ink);
  woodland(pixels, 64, 68, 38, seed, ink);
}

/* Channels split the fen into reed islands with raised paths between them. */
static void fen(unsigned short *pixels, unsigned int *seed,
                const struct DistrictInk *ink) {
  static const short reeds[16] = {90, 99, 111, 120, 126, 131, 131, 126,
                                 123, 124, 134, 140, 137, 124, 114, 110};
  static const short oxbow[16] = {168, 181, 189, 184, 163, 151, 135, 129,
                                 123, 125, 137, 154, 167, 181, 197, 211};
  int i;

  for (i = 0; i < 12; ++i) {
    unsigned int word = scatter(seed);
    contour(pixels, 20 + (word & 191), 33 + ((word >> 8) & 127),
            12 + ((word >> 15) & 15), 7 + ((word >> 19) & 7),
            ink->contour, ink->hill);
  }
  streaks(pixels, oxbow, 4, 0, LANDSCAPE_HEIGHT, ink);
  streaks(pixels, reeds, 12, 0, LANDSCAPE_HEIGHT, ink);
  woodland(pixels, 72, 126, 33, seed, ink);
  woodland(pixels, 42, 62, 36, seed, ink);
  hamlet(pixels, 171, 111, 12, seed, ink);
  for (i = 0; i < 80; ++i) {
    unsigned int word = scatter(seed);
    int y = 26 + (word & 159);
    int x = sample_profile(reeds, y) + 16 + ((word >> 8) & 3);
    dot(pixels, x, y, ink->contour);
    dot(pixels, x - 1, y - 1, ink->contour);
  }
}

/* The passing loop borrows its outline from a lake between two rocky shelves. */
static void lake(unsigned short *pixels, unsigned int *seed,
                 const struct DistrictInk *ink) {
  static const short creek[16] = {188, 184, 175, 158, 155, 147, 131, 116,
                                  100, 86, 71, 65, 64, 51, 47, 43};
  int i;

  for (i = 0; i < 4; ++i) {
    contour(pixels, 170, 41, 75 - i * 8, 31 - i * 5, ink->contour, ink->hill);
    contour(pixels, 78, 179, 80 - i * 9, 29 - i * 5, ink->contour, ink->hill);
  }
  streaks(pixels, creek, 4, 0, LANDSCAPE_HEIGHT, ink);
  contour(pixels, 131, 107, 46, 30, ink->shore, ink->river);
  contour(pixels, 138, 111, 14, 6, ink->shore, ink->hill);
  pine(pixels, 138, 106, 6, ink->shadow, ink->contour);
  pine(pixels, 144, 108, 5, ink->shadow, ink->contour);
  for (i = 0; i < 15; ++i) {
    unsigned int word = scatter(seed);
    int x = 96 + (word & 31);
    int y = 93 + ((word >> 8) & 31);
    span(pixels, x, x + ((word >> 16) & 3), y, ink->ripple);
  }
  woodland(pixels, 64, 78, 31, seed, ink);
  woodland(pixels, 170, 154, 34, seed, ink);
  hamlet(pixels, 36, 119, 8, seed, ink);
}

/* Draw a working harbor with docks extending from the industrial shore. */
static void quays(unsigned short *pixels, unsigned int *seed,
                  const struct DistrictInk *ink) {
  static const short harbor[21] = {
    136, 143, 147, 150, 139, 140, 151, 152, 166, 169, 154,
    155, 149, 160, 182, 187, 196, 194, 191, 187, 187
  };
  int x;
  int y;

  for (x = 0; x < LANDSCAPE_WIDTH; ++x) {
    int top = sample_profile(harbor, x);
    for (y = top; y < LANDSCAPE_HEIGHT; ++y) {
      pixels[y * LANDSCAPE_WIDTH + x] = ink->river;
    }
    dot(pixels, x, top, ink->shore);
  }
  for (y = 46; y < 133; y += 26) {
    for (x = 25; x < 224; x += 41) {
      slab(pixels, x - 2, y - 2, 35, 22, ink->hill);
      hamlet(pixels, x, y, 8, seed, ink);
    }
  }
  for (x = 26; x < 218; x += 27) {
    int start = sample_profile(harbor, x) - 2;
    int length = 11 + (x & 7);
    slab(pixels, x, start, 5, length, ink->shadow);
    slab(pixels, x + 1, start, 3, length, ink->roof);
    span(pixels, x, x + 10, start + length, ink->roof);
    dot(pixels, x + 10, start + length + 1, ink->window);
  }
  for (y = 162; y < LANDSCAPE_HEIGHT; y += 3) {
    unsigned int word = scatter(seed);
    int x0 = word & 255;
    if (sample_profile(harbor, x0) + 1 < y && sample_profile(harbor, x0 + 9) + 1 < y) {
      span(pixels, x0, x0 + 9, y, ink->ripple);
    }
  }
}

/* Draw snow terraces, frost in the lake and the dark needles of the treeline. */
static void snowfield(unsigned short *pixels, unsigned int *seed,
                      const struct DistrictInk *ink) {
  int i;

  for (i = 0; i < 5; ++i) {
    contour(pixels, 72, 57, 68 - i * 8, 32 - i * 5, ink->contour, ink->hill);
    contour(pixels, 194, 153, 58 - i * 8, 33 - i * 5, ink->contour, ink->hill);
  }
  contour(pixels, 116, 112, 55, 28, ink->shore, ink->river);
  contour(pixels, 117, 112, 46, 21, ink->ripple, ink->river);
  for (i = 0; i < 22; ++i) {
    unsigned int word = scatter(seed);
    int x = 90 + (word & 47);
    int y = 100 + ((word >> 8) & 23);
    span(pixels, x, x + ((word >> 16) & 7), y, ink->ripple);
  }
  woodland(pixels, 47, 118, 43, seed, ink);
  woodland(pixels, 66, 154, 39, seed, ink);
  woodland(pixels, 166, 79, 42, seed, ink);
  hamlet(pixels, 133, 149, 8, seed, ink);
}

/* The last district catches dawn on the ridges above a scattering of yards. */
static void sunrise(unsigned short *pixels, unsigned int *seed,
                    const struct DistrictInk *ink) {
  static const short creek[16] = {22, 36, 61, 95, 107, 94, 77, 50,
                                  35, 32, 43, 54, 58, 44, 33, 31};
  int i;

  for (i = 0; i < 5; ++i) {
    contour(pixels, 152, 42, 80 - i * 11, 36 - i * 5, ink->contour, ink->hill);
    contour(pixels, 88, 174, 97 - i * 12, 32 - i * 4, ink->contour, ink->hill);
  }
  streaks(pixels, creek, 6, 0, LANDSCAPE_HEIGHT, ink);
  hamlet(pixels, 169, 68, 16, seed, ink);
  hamlet(pixels, 158, 143, 12, seed, ink);
  hamlet(pixels, 70, 121, 8, seed, ink);
  woodland(pixels, 68, 70, 27, seed, ink);
  for (i = 0; i < 4; ++i) {
    int y = 106 + i * 6;
    slab(pixels, 159, y, 43, 4, ink->shadow);
    span(pixels, 161, 198, y + 1, ink->roof);
    span(pixels, 161, 198, y + 2, ink->roof);
    dot(pixels, 201, y + 2, ink->window);
  }
}

/* The first layer in the title is a slowly warming gradient over the valley. */
static void evening_sky(unsigned short *pixels) {
  static const unsigned short colors[9] = {
    RAIL_RGB(1, 1, 3), RAIL_RGB(1, 2, 4), RAIL_RGB(2, 2, 5),
    RAIL_RGB(3, 3, 6), RAIL_RGB(4, 3, 6), RAIL_RGB(5, 4, 7),
    RAIL_RGB(6, 4, 7), RAIL_RGB(7, 5, 7), RAIL_RGB(8, 5, 7)
  };
  unsigned int seed = 0x78159123u;
  int y;
  int i;

  for (y = 0; y < 128; ++y) {
    const unsigned char *pattern = stipple + (y & 3) * 4;
    unsigned short *row = pixels + y * LANDSCAPE_WIDTH;
    unsigned short low = colors[y >> 4];
    unsigned short high = colors[(y >> 4) + 1];
    int blend = y & 15;
    int x;

    for (x = 0; x < LANDSCAPE_WIDTH; ++x) {
      row[x] = low;
      if (pattern[x & 3] < blend) row[x] = high;
    }
  }
  for (i = 0; i < 65; ++i) {
    unsigned int word = scatter(&seed);
    int x = word & 255;
    int sy = 12 + ((word >> 8) & 63);
    if (x < 176 && (i & 7) != 0) continue;
    dot(pixels, x, sy, RAIL_RGB(6, 7, 9));
    if ((i & 15) == 8) {
      dot(pixels, x, sy - 1, RAIL_RGB(4, 5, 7));
      dot(pixels, x + 1, sy, RAIL_RGB(4, 5, 7));
    }
  }

  span(pixels, 23, 66, 99, RAIL_RGB(6, 4, 7));
  span(pixels, 34, 80, 100, RAIL_RGB(6, 4, 7));
  span(pixels, 96, 126, 103, RAIL_RGB(6, 4, 7));
  span(pixels, 70, 143, 106, RAIL_RGB(6, 5, 8));
  span(pixels, 199, 242, 103, RAIL_RGB(6, 5, 8));
  span(pixels, 196, 223, 105, RAIL_RGB(7, 5, 8));
  span(pixels, 228, 271, 109, RAIL_RGB(7, 5, 8));
  span(pixels, 244, 299, 112, RAIL_RGB(7, 5, 8));
}

/* The moon has irregular dark markings softened by two bands of evening cloud. */
static void moon(unsigned short *pixels) {
  static const unsigned char widths[13] = {4, 6, 8, 9, 10, 11, 11, 12, 12, 12,
                                          12, 12, 12};
  int x = 177;
  int y = 106;
  int dy;
  for (dy = -12; dy <= 12; ++dy) {
    int off = dy;
    int w;
    if (off < 0) off = -off;
    w = widths[12 - off];
    span(pixels, x - w, x + w, y + dy, RAIL_RGB(13, 10, 8));
    if (w > 5) span(pixels, x - w + 2, x + w - 1, y + dy, RAIL_RGB(15, 13, 10));
  }
  span(pixels, 171, 179, 98, RAIL_RGB(14, 11, 9));
  span(pixels, 170, 176, 99, RAIL_RGB(14, 11, 9));
  span(pixels, 175, 182, 100, RAIL_RGB(14, 12, 9));
  span(pixels, 178, 183, 102, RAIL_RGB(14, 12, 9));
  span(pixels, 170, 175, 106, RAIL_RGB(14, 12, 9));
  span(pixels, 165, 197, 111, RAIL_RGB(10, 7, 8));
  span(pixels, 153, 186, 113, RAIL_RGB(11, 8, 8));
  span(pixels, 165, 175, 114, RAIL_RGB(12, 9, 8));
}

/* Lay down a mountain profile sampled every sixteen columns, with thin lit ridges. */
static void range(unsigned short *pixels, const short *ridge, int base,
                  unsigned short rock, unsigned short rim) {
  int x;
  for (x = 0; x < LANDSCAPE_WIDTH; ++x) {
    int y = sample_profile(ridge, x);
    int tip = y + (x & 1);
    int index = tip * LANDSCAPE_WIDTH + x;
    for (; tip < base; ++tip) {
      pixels[index] = rock;
      index += LANDSCAPE_WIDTH;
    }
    if ((x & 3) != 1) dot(pixels, x, y, rim);
  }
}

/* Water shifts between cool bands and catches the moon in broken bars. */
static void evening_water(unsigned short *pixels, unsigned int *seed) {
  int y;
  for (y = 128; y < LANDSCAPE_HEIGHT; ++y) {
    unsigned short blue = RAIL_RGB(2, 4, 6);
    unsigned int word = scatter(seed);
    int x = 8 + (word & 255);
    int wide = ((word >> 8) & 15) + 5;

    if (y > 186) blue = RAIL_RGB(1, 3, 5);
    if ((y & 7) < 2) blue = RAIL_RGB(3, 4, 6);
    span(pixels, 0, LANDSCAPE_WIDTH - 1, y, blue);
    if ((y & 1) == 1) {
      span(pixels, x, x + wide, y, RAIL_RGB(4, 5, 7));
      span(pixels, 290 - x, 296 - x, y, RAIL_RGB(3, 5, 7));
    }
    if ((y & 3) == 0) {
      int half = 9 + ((y - 128) >> 2);
      int start = 177 - (word & 15);
      span(pixels, start, start + half, y, RAIL_RGB(7, 6, 8));
      span(pixels, start - 9, start - 5, y, RAIL_RGB(5, 5, 7));
    }
  }
}

/* Leave the lake visible between the arch stones instead of painting arch interiors. */
static void viaduct(unsigned short *pixels) {
  static const unsigned char arch[11] = {1, 4, 6, 7, 8, 9, 9, 10, 10, 10, 10};
  unsigned short stone = RAIL_RGB(4, 4, 6);
  unsigned short shade = RAIL_RGB(2, 2, 4);
  unsigned short light = RAIL_RGB(6, 5, 7);
  int center;
  int x;

  slab(pixels, 3, 150, 302, 8, stone);
  span(pixels, 3, 304, 150, light);
  span(pixels, 3, 304, 152, shade);
  span(pixels, 3, 304, 156, shade);
  for (x = 8; x < 301; x += 7) {
    span(pixels, x, x + 3, 154, light);
    dot(pixels, x + 4, 153, shade);
  }
  for (center = 18; center <= 288; center += 27) {
    int dy;
    for (dy = 0; dy < 28; ++dy) {
      int hole = 10;
      int y = 158 + dy;
      if (dy < 11) hole = arch[dy];
      span(pixels, center - 13, center - hole, y, stone);
      span(pixels, center + hole, center + 13, y, shade);
      dot(pixels, center - 13, y, light);
      if ((dy & 3) == 1) dot(pixels, center - 12, y, shade);
    }
    span(pixels, center - 14, center - 9, 186, RAIL_RGB(3, 4, 6));
    span(pixels, center + 9, center + 15, 187, RAIL_RGB(3, 4, 6));
  }
}

/* Stage a little silhouette in the clearing between the title and the viaduct. */
void paint_postcard_train(unsigned short *pixels) {
  unsigned short body = RAIL_RGB(5, 2, 3);
  unsigned short edge = RAIL_RGB(9, 4, 3);
  unsigned short axle = RAIL_RGB(1, 1, 3);
  unsigned short gold = RAIL_RGB(14, 10, 5);
  int car;
  int x;

  for (car = 0; car < 3; ++car) {
    x = 75 + car * 24;
    span(pixels, x + 1, x + 19, 139, axle);
    slab(pixels, x, 140, 21, 7, body);
    span(pixels, x + 1, x + 19, 141, edge);
    span(pixels, x + 4, x + 6, 143, gold);
    span(pixels, x + 10, x + 12, 143, gold);
    span(pixels, x + 15, x + 17, 143, RAIL_RGB(10, 6, 4));
    span(pixels, x + 3, x + 6, 147, axle);
    span(pixels, x + 14, x + 17, 147, axle);
    span(pixels, x, x + 23, 146, axle);
    dot(pixels, x + 4, 149, axle);
    dot(pixels, x + 15, 149, axle);
  }

  slab(pixels, 147, 135, 10, 11, body);
  span(pixels, 146, 158, 135, axle);
  slab(pixels, 150, 138, 4, 4, gold);
  slab(pixels, 157, 140, 15, 6, axle);
  span(pixels, 158, 170, 140, edge);
  slab(pixels, 166, 135, 4, 5, axle);
  span(pixels, 165, 170, 134, axle);
  span(pixels, 144, 175, 146, edge);
  span(pixels, 148, 151, 148, axle);
  span(pixels, 156, 159, 148, axle);
  span(pixels, 165, 168, 148, axle);
  slab(pixels, 172, 141, 3, 3, RAIL_RGB(15, 14, 9));

  span(pixels, 177, 190, 142, RAIL_RGB(8, 6, 7));
  span(pixels, 177, 201, 143, RAIL_RGB(9, 7, 7));
  span(pixels, 178, 196, 144, RAIL_RGB(10, 7, 7));
  span(pixels, 183, 209, 145, RAIL_RGB(8, 6, 7));
  span(pixels, 192, 221, 146, RAIL_RGB(7, 5, 7));

  span(pixels, 165, 168, 132, RAIL_RGB(9, 7, 8));
  span(pixels, 159, 167, 131, RAIL_RGB(8, 6, 8));
  span(pixels, 151, 161, 129, RAIL_RGB(8, 6, 8));
  span(pixels, 146, 156, 128, RAIL_RGB(7, 6, 8));
  span(pixels, 136, 148, 126, RAIL_RGB(7, 6, 8));
  span(pixels, 122, 139, 124, RAIL_RGB(6, 5, 8));
  span(pixels, 106, 122, 123, RAIL_RGB(5, 5, 7));
}

/* The foreground ledges frame the causeway and fall into darkness under the UI. */
static void near_bank(unsigned short *pixels, unsigned int *seed) {
  static const short bank[21] = {
    165, 159, 172, 190, 207, 211, 217, 220, 222, 223, 226,
    225, 222, 220, 208, 198, 191, 178, 172, 160, 166
  };
  int i;

  range(pixels, bank, LANDSCAPE_HEIGHT, RAIL_RGB(1, 2, 3), RAIL_RGB(3, 4, 5));
  for (i = 0; i < 28; ++i) {
    unsigned int word = scatter(seed);
    int x = word & 63;
    int h = 15 + ((word >> 9) & 15);
    if ((i & 1) == 0) x = 319 - x;
    pine(pixels, x, sample_profile(bank, x) - h + 4 + (i & 3), h,
         RAIL_RGB(1, 2, 3), RAIL_RGB(3, 4, 5));
  }
  span(pixels, 77, 98, 226, RAIL_RGB(2, 3, 4));
  span(pixels, 222, 241, 229, RAIL_RGB(2, 3, 4));
}

/* Compose the postcard in depth order so rails and windows sit above the distant fog. */
static void title_scene(unsigned short *pixels) {
  static const short far_ridge[21] = {
    106, 101, 93, 111, 106, 100, 113, 115, 124, 122, 128,
    129, 118, 108, 100, 108, 94, 106, 101, 98, 100
  };
  static const short near_ridge[21] = {
    107, 113, 115, 121, 127, 125, 131, 134, 135, 138, 140,
    139, 136, 138, 134, 130, 127, 123, 111, 114, 109
  };
  unsigned int seed = 0x0e49c123u;

  evening_sky(pixels);
  evening_water(pixels, &seed);
  moon(pixels);
  range(pixels, far_ridge, 141, RAIL_RGB(4, 4, 7), RAIL_RGB(6, 5, 8));
  range(pixels, near_ridge, 143, RAIL_RGB(3, 4, 6), RAIL_RGB(4, 5, 7));
  viaduct(pixels);
  near_bank(pixels, &seed);
}

/* The small chapter dispatch keeps scenery independent from simulation and input. */
void paint_landscape(unsigned short *pixels, int chapter, unsigned variation) {
  const struct DistrictInk *ink;
  unsigned int seed;

  if (chapter < 0) {
    title_scene(pixels);
    return;
  }
  if (chapter >= DISTRICT_COUNT) chapter = 0;

  ink = &district_ink[chapter];
  seed = (0xbda73611u + (unsigned int)chapter) ^ variation;
  paper(pixels, ink, &seed);
  switch (chapter) {
    case 0: meadow(pixels, &seed, ink); break;
    case 1: fen(pixels, &seed, ink); break;
    case 2: lake(pixels, &seed, ink); break;
    case 3: snowfield(pixels, &seed, ink); break;
    case 4: quays(pixels, &seed, ink); break;
    default: sunrise(pixels, &seed, ink); break;
  }
}
