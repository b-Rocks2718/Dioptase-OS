/* What is behind everything: the sky, painted all round as a picture of directions and heights (view.h), so that it
 * costs one copy when it is seen. A gradient from the horizon to the zenith, brighter and warmer near the sun, the sun
 * itself, and clouds that lie on a plane high above, lit from the side of the sun. It is painted again a few columns at a
 * time, for ever: so clouds drift and the hour changes. */
#include "frame.h"
#include "plat.h"

unsigned short* g_sky;

#define CLOUD_SIZE 256
unsigned char* g_deck;
static unsigned char* cloud;         /* 256 x 256, how thick, going round at its edges */
static int next_column;

/* A vertical bearing is the same in every compass direction. Keep its
 * cloud intersection and colour weights on one page. Each process has
 * its own gradient cache, so updating it needs no shared stores. */
struct Latitude {
  short sine;
  short cosine;
  short run;
  short fade;
  unsigned clear;
};
static struct Latitude* latitude;
static unsigned top, middle, low;
static int painted;

/* A value of 0..255 for every knot of a grid that goes round after `turn` knots. */
static int knot(int x, int y, int turn, int seed){
  unsigned n = (unsigned)(x & turn - 1) * 374761393u + (unsigned)(y & turn - 1) * 668265263u + (unsigned)seed * 144665u;
  n = (n ^ n >> 13) * 1274126177u;
  return (int)((n ^ n >> 16) & 255);
}

/* Smooth between the knots; cell: how many texels from one to the next. */
static int smooth_noise(int x, int y, int cell, int seed){
  int turn = CLOUD_SIZE / cell;
  int i = x / cell, j = y / cell;
  int f = (x - i * cell) * 256 / cell, g = (y - j * cell) * 256 / cell;
  f = f * f * (768 - 2 * f) >> 16;
  g = g * g * (768 - 2 * g) >> 16;
  int a = knot(i, j, turn, seed) * (256 - f) + knot(i + 1, j, turn, seed) * f;
  int b = knot(i, j + 1, turn, seed) * (256 - f) + knot(i + 1, j + 1, turn, seed) * f;
  return (a * (256 - g) + b * g) >> 16;
}

/* Prepare immutable noise before fork. */
int sky_init(void){
  g_sky = (unsigned short*)plat_shared_pages(RING_TURN * SKY_ROWS * 2);
  g_deck = cloud = (unsigned char*)plat_shared_pages(CLOUD_SIZE * CLOUD_SIZE);
  latitude = (struct Latitude*)plat_alloc(SKY_ROWS * sizeof(struct Latitude));
  if (!g_sky || !cloud || !latitude) return -1;
  painted = 0;
  for (int r = -SKY_CAP; r < RING_HORIZON; r += r < 0 ? 2 : 1){
    struct Latitude* a = latitude + SKY_AT(r);
    int up = (RING_HORIZON - r) * ANGLE_TURN / RING_TURN;
    a->sine = fx_sin(up);
    a->cosine = fx_cos(up);
    /* Project slant range onto the cloud plane. At the zenith
     * every compass direction sees the same point. */
    int far = up > 300 ? 16384 * 256 / a->sine : 22 * 256;
    a->run = far < 22 * 256 ? far * a->cosine >> 14 : 0;
    a->fade = fx_clamp((22 * 256 - far) * 256 / (16 * 256), 0, 256);
  }
  for (int y = 0; y < CLOUD_SIZE; ++y) for (int x = 0; x < CLOUD_SIZE; ++x){
    int v = smooth_noise(x, y, 64, 1) * 8 + smooth_noise(x, y, 32, 2) * 5 + smooth_noise(x, y, 16, 3) * 3 + smooth_noise(x, y, 8, 4) * 2 + smooth_noise(x, y, 4, 5);
    cloud[y * CLOUD_SIZE + x] = (unsigned char)(v / 19);
  }
  return 0;
}

/* A mixture of two colours 0xRRGGBB, k of 256 of the second. */
static unsigned mixed(unsigned a, unsigned b, int k){
  return ((((a & 0xff00ff) * (unsigned)(256 - k) + (b & 0xff00ff) * (unsigned)k) >> 8) & 0xff00ff) |
         ((((a & 0xff00) * (unsigned)(256 - k) + (b & 0xff00) * (unsigned)k) >> 8) & 0xff00);
}

/* To the form of the ring, with a dither. */
static unsigned short packed(unsigned c, int noise){
  int r = (int)(c >> 16 & 255) + noise, g = (int)(c >> 8 & 255) + (noise >> 1), b = (int)(c & 255) + noise;
  if (r > 247) r = 247;
  if (g > 243) g = 243;
  if (b > 247) b = 247;
  return (unsigned short)(b >> 3 << 11 | g >> 2 << 5 | r >> 3);
}

/* How thick the clouds are at a place of their plane. */
static int cloud_at(int x, int y){ return cloud[(y >> 8 & 255) * CLOUD_SIZE + (x >> 8 & 255)]; }

/* Look down through the drifting deck. A noise texel spans sixteen
 * metres, and the field repeats over four kilometres. */
int sky_deck(int x, int y){ return cloud[(y >> 4 & 255) * CLOUD_SIZE + (x >> 4 & 255)]; }

/* A worker owns just this range of columns, including the horizon samples. */
void sky_range(struct Hour* h, int next_column, int columns, int time){
  int sun_c = fx_cos(h->sun_up), sun_s = fx_sin(h->sun_up);
  int sx = fx_cos(h->sun_yaw), sy = fx_sin(h->sun_yaw);
  if (!painted || top != h->sky_top || middle != h->sky_middle || low != h->sky_low){
    top = h->sky_top;
    middle = h->sky_middle;
    low = h->sky_low;
    for (int r = -SKY_CAP; r < RING_HORIZON; r += r < 0 ? 2 : 1){
      struct Latitude* a = latitude + SKY_AT(r);
      int k = a->sine >> 4;
      a->clear = k < 256 ? mixed(low, middle, k) : mixed(middle, top, fx_min((k - 256) * 256 / 500, 256));
    }
    painted = 1;
  }
  unsigned bright = mixed(0xffffff, h->glow, 70), body = mixed(h->sky_middle, h->sky_low, 150);
  if (h->biome == BIOME_CALDERA){
    bright = 0xffa360;
    body = 0x41182a;
  } else if (h->biome == BIOME_TAKEN){
    bright = 0x65b076;
    body = 0x0b1724;
  }
  if (h->rain){
    bright = mixed(bright, 0xa6bac9, h->rain * 16);
    body = mixed(body, 0x1e2a40, h->rain * 16);
  }
  if (h->night) bright = mixed(bright, 0x3d5277, h->night);
  while (columns-- > 0){
    int az = next_column;
    int yaw = az * ANGLE_TURN / RING_TURN;
    int cx = fx_cos(yaw), cy = fx_sin(yaw);
    int toward = (cx * sx + cy * sy) >> 14;                /* cosine of the turn from the sun, 2.14 */
    /* Two slowly folding curtains with a fine vertical comb. The
     * lower arc follows a compass bearing and lights the ice below. */
    int arc = 0, strand = 0;
    if (h->biome == BIOME_CRYO && h->night){
      int fold = fx_sin(3*yaw + time * 4) >> 10;
      arc = 43 + fold + (fx_sin(7*yaw - time * 6 + 600*fold) >> 11);
      strand = 155 + (fx_sin(yaw * 13 + time * 4) >> 8)
                   + (fx_sin(yaw * 91 + 879 * fold) >> 9) + (fx_sin(yaw * 189) >> 10);
    }
    unsigned short* out = g_sky + az * SKY_ROWS;
    next_column = az + 1 < RING_TURN ? az + 1 : 0;
    for (int r = -SKY_CAP; r < RING_HORIZON; r += r < 0 ? 2 : 1){
      struct Latitude* band = latitude + SKY_AT(r);
      int s = band->sine, c = band->cosine;
      int noise = (az * 5 ^ r * 3 ^ (az * r >> 2)) & 7;
      unsigned rgb = band->clear;
      int near = (toward * ((c * sun_c) >> 14) + s * sun_s) >> 14;          /* cosine of the way to the sun */
      /* At half strength the eighth power already rounds to zero
       * in the glow mix. Skip the whole back of the sky. */
      if (near > 8192){
        int g2 = near * near >> 14, g8 = g2 * g2 >> 14;
        g8 = g8 * g8 >> 14;
        int g32 = g8 * g8 >> 14;
        g32 = g32 * g32 >> 14;
        rgb = mixed(rgb, h->glow, (g8 * 90 + g32 * 120) >> 14);
      }
      if (h->night && r < RING_HORIZON - RING_TURN * 5 / 360){
        /* The stars belong to compass directions. Hash two coordinates
         * before painting the moving clouds so stars stay put behind them. */
        unsigned star = (unsigned)(az + r * RING_TURN) * 2654435761u;
        star = (star ^ (star >> 15)) * 2246822519u;
        if ((star >> 24) < 2){
          int k = h->night * (80 + ((star >> 12) & 175)) >> 8;
          rgb = mixed(rgb, star & 1 ? 0xc9e7ff : 0xffdf9f, k);
        }
      }
      if (arc){
        int v = RING_HORIZON - r - arc;
        if (v >= -5 && v < 84){
          int strength = v < 0 ? (v + 5) * 47 : 230 - v * 3;
          if (v >= 23 && v < 42) strength += 65 - 6 * fx_abs(32-v);
          int k = fx_clamp(strength * strand >> 8, 0, 238) * h->night >> 8;
          unsigned silk = v < 24 ? mixed(0x93ff98, 0x0cdabe, (v+5)*8)
                                 : mixed(0x0cdabe, 0xa371ff, (v-24)*4);
          rgb = mixed(rgb, silk, k);
        }
      }
      if (band->fade && h->clouds){
        int run = band->run;
        int px = (cx * run >> 10) * 3 + time * 3, py = (cy * run >> 10) * 3 + time;
        int t = cloud_at(px, py) + ((cloud_at(px * 4, py * 4) - 128) >> 2);
        int edge = 205 - h->clouds * 9;
        int thick = (t - edge) * 7;
        if (thick > 0){
          int t2 = cloud_at(px + (sx >> 3), py + (sy >> 3)) + ((cloud_at(px * 4 + (sx >> 2), py * 4 + (sy >> 2)) - 128) >> 2);
          int light = fx_clamp(150 + (t - t2) * 5, 40, 256);
          rgb = mixed(rgb, mixed(body, bright, light), fx_min(thick, 235) * band->fade >> 8);
        }
      }
      if (h->rain >= 8){
        /* The overcast has no exposed disk. */
        if (near > 16000) rgb = mixed(rgb, h->glow, (near - 16000) >> 2);
      } else if (h->night > 128){
        /* A cool disk with a few darker seas and a narrow white limb. */
        if (near > 16371){
          int patch = cloud_at(az * 2336, r * 2624);
          rgb = near < 16375 ? 0xfffbed : patch < 110 ? 0xabc4db : 0xe6f6ff;
        } else if (near > 16200) rgb = mixed(rgb, 0x91beee, (near - 16200) >> 1);
      } else if (near > 16372) rgb = 0xfffbe8;
      else if (near > 16340) rgb = mixed(rgb, 0xfffbe8, (near - 16340) * 8);
      out[SKY_AT(r)] = packed(rgb, noise);
    }
    /* Continue the same glow lobe below the horizon. Using a broader
     * lobe in the fog leaves a bright horizontal seam on a dark sky.
     * Sample outside the disk itself, even in the last sunset stage. */
    int horizontal = toward > 0 ? toward * sun_c >> 14 : 0;
    int square = horizontal * horizontal >> 14;
    int eighth = square * square >> 14;
    eighth = eighth * eighth >> 14;
    int core = eighth * eighth >> 14;
    core = core * core >> 14;
    unsigned haze = mixed(h->sky_low, h->glow, (eighth * 90 + core * 120) >> 14);
    unsigned short tint = packed(haze, (az * 5) & 7);
    for (int r = RING_HORIZON; r < SKY_ROWS - SKY_CAP / 2; ++r) out[r] = tint;
  }
}

/* The sequential viewer walks the same circle as the crew. */
void sky_paint(struct Hour* h, int columns, int time){
  sky_range(h, next_column, columns, time);
  next_column = (next_column + columns) % RING_TURN;
}

/* A soft additive cone opens towards the target. Its depth-tested
 * origin is a small incandescent spot, visible between buildings. */
void sky_searchlight(struct Frame* f, int x, int y, int z, int tx, int ty, int tz){
  if (f->strokes >= STROKES_MAX) return;
  int length = fx_hypot(fx_hypot((tx-x) >> 16, (ty-y) >> 16), (tz-z) >> 16);
  if (!length) return;
  struct Stroke* s = &f->stroke[f->strokes++];
  s->x0 = x; s->y0 = y; s->z0 = z;
  s->x1 = tx; s->y1 = ty; s->z1 = tz;
  s->size0 = 192;
  s->size1 = fx_clamp(length * 12, 256, 18000);
  s->colour = 0xedb;
  s->kind = STROKE_LIGHT;
  s->thin = 8;
  if (f->glows >= GLOWS_MAX) return;
  struct Glow* spot = &f->glow[f->glows++];
  spot->x = x; spot->y = y; spot->z = z;
  spot->kind = GLOW_ROUND;
  spot->colour = 0xbff;
  spot->size = 1408;
  spot->thin = 0;
  spot->over = 0;
}
