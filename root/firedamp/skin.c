/* Bodies made of balls; see skin.h.
 *
 * A painter carries out the orders of a scene for the band of rows it paints: it
 * puts a creature's balls together on a sheet of its own, the size of the band,
 * and lays that over the picture before the next creature begins. */
#include "plat.h"
#include "num.h"
#include "cell.h"
#include "world.h"
#include "light.h"
#include "skin.h"
#include "scene.h"

unsigned* skin_tone;
int skin_layer;
int skin_most;
unsigned skin_tint;
static int* relief;                  /* SLANTS x 256: what a lean does to a tone */
static struct Figures* figures[2];   /* painted parts: of all strata, and of this one; or NULL */
#define PART_FILE 2048               /* in the number of a part: it is the stratum's */

/* The description of a painted part, or NULL if there is none with that number. */
static struct Figure* figure(int n){
  struct Figures* f = figures[n >= PART_FILE];
  n &= PART_FILE - 1;
  return f && n < f->count ? (struct Figure*)((char*)f + f->list) + n : NULL;
}

/* What becomes of a lean when a part is turned by a sixteenth of a turn at a time,
 * and once more the same for mirrored ones. */
#define WAYS 32
static unsigned char* turned;        /* WAYS x 256 */

/* Orders, by the number in the lowest 4 bits of their first word, which also
 * holds the layer from bit 4 and a colour from bit 20. */
#define ORDER_OPEN 0                 /* words to the next creature, left, top, right, bottom in cells */
#define ORDER_BALL 1                 /* x, y, r */
#define ORDER_SLICE 2                /* x, y, r, dx, dy, strip */
#define ORDER_LIMB 3                 /* x0, y0, r0, x1, y1, r1 */
#define ORDER_DOT 4                  /* x, y */
#define ORDER_CLOSE 5                /* what every tone gains, most light */
#define ORDER_PART 6                 /* x, y, and from a pixel of the sheet to one of the part in 1/65536: */
                                     /* across per column, down per column, across per row, down per row; way it is turned */
#define ORDER_DISC 7                 /* x, y, r; its level takes the place of the layer */
#define CLOSE_WORDS 3

/* Words of a slice: the strip's address takes as many as this machine needs. */
#define SLICE_WORDS (6 + (int)sizeof(unsigned char*) / 4)

static unsigned char half_width[256]; /* of a disc of radius 256, by the distance from its middle */

int skin_init(void){
  relief = (int*)plat_shared_pages(SLANTS * 1024);
  skin_tone = (unsigned*)plat_shared_pages(SKIN_COLOURS * 4);
  turned = (unsigned char*)plat_shared_pages(WAYS * 256);
  if (!relief || !skin_tone || !turned) return -1;
  for (int i = 0; i < 256; i++) half_width[i] = num_min(num_root(65536 - i * i), 255);
  for (int way = 0; way < WAYS; way++){
    int c = num_cos((way & 15) * TURN / 16);
    int n = num_sin((way & 15) * TURN / 16);
    for (int i = 0; i < 256; i++){
      int x = (i & 15) - 8;
      int y = (i >> 4) - 8;
      if (way & 16) x = -x;
      int tx = num_clamp((x * c - y * n + 2048) >> 12, -7, 7);
      int ty = num_clamp((x * n + y * c + 2048) >> 12, -7, 7);
      turned[way * 256 + i] = (ty + 8) << 4 | (tx + 8);
    }
  }
  for (int s = 0; s < SLANTS; s++){
    int dx = s % 5 - 2;
    int dy = s / 5 - 2;
    for (int i = 0; i < 256; i++){
      int d = (((i & 15) - 8) * dx + ((i >> 4) - 8) * dy) * 7 >> 3;
      d = num_clamp(d, -16, 14);
      relief[s * 256 + i] = d * 0x00401004;
    }
  }
  return 0;
}

/* The logarithm field of a brightness 1..255 out of 255, 1/16 octave steps. */
static int skin_field(int v){
  if (v < 8) v = 8;
  int n = 31 - __builtin_clz(v);
  int l = (n << 4) + (((v << 4) >> n) & 15);  /* 0..128 */
  return (l - 128 + 96) << 2;
}

unsigned skin_mix(int red, int green, int blue, int glow){
  unsigned t = TONE(skin_field(red), skin_field(green), skin_field(blue));
  if (glow) t = (t + TONE(384, 384, 384)) | SKIN_GLOWS;
  return t;
}

/* ---- Writing orders ---- */

static int* opened;                  /* the creature being written, or NULL */
static int opened_at;                /* its place in the list */

/* Room for an order of n words, or NULL; there is always room left to close. */
static int* order(int kind, int colour, int n){
  if (scene->bodies + n + CLOSE_WORDS > SCENE_BODIES || (!opened && kind != ORDER_OPEN)) return NULL;
  int* w = scene->body + scene->bodies;
  scene->bodies += n;
  w[0] = kind | skin_layer << 4 | colour << 20;
  return w;
}

/* Make the creature's outline include a ball. */
static void reach(int x, int y, int r){
  int* o = opened;
  if (x - r < o[2]) o[2] = x - r;
  if (y - r < o[3]) o[3] = y - r;
  if (x + r > o[4]) o[4] = x + r;
  if (y + r > o[5]) o[5] = y + r;
}

void skin_open(void){
  skin_layer = 1;
  skin_most = SKIN_ANY;
  opened = NULL;
  int* w = order(ORDER_OPEN, 0, 6);
  if (!w) return;
  opened = w;
  opened_at = scene->bodies - 6;
  w[2] = 0x7FFFFFFF;
  w[3] = 0x7FFFFFFF;
  w[4] = -0x7FFFFFFF;
  w[5] = -0x7FFFFFFF;
}

void skin_ball(int x, int y, int r, int colour){
  int* w = order(ORDER_BALL, colour, 4);
  if (!w) return;
  w[1] = x;
  w[2] = y;
  w[3] = r;
  reach(x, y, r);
}

void skin_slice(int x, int y, int r, int dx, int dy, unsigned char* strip){
  int* w = order(ORDER_SLICE, 0, SLICE_WORDS);
  if (!w) return;
  w[1] = x;
  w[2] = y;
  w[3] = r;
  w[4] = dx;
  w[5] = dy;
  *(unsigned char**)&w[6] = strip;
  reach(x, y, r);
}

void skin_limb(int x0, int y0, int r0, int x1, int y1, int r1, int colour){
  int* w = order(ORDER_LIMB, colour, 7);
  if (!w) return;
  w[1] = x0;
  w[2] = y0;
  w[3] = r0;
  w[4] = x1;
  w[5] = y1;
  w[6] = r1;
  reach(x0, y0, r0);
  reach(x1, y1, r1);
}

void skin_dot(int x, int y, int colour){
  int* w = order(ORDER_DOT, colour, 3);
  if (!w) return;
  w[1] = x;
  w[2] = y;
  reach(x, y, 256);
}

void skin_disc(int level, int x, int y, int r, int colour){
  int* w = order(ORDER_DISC, colour, 4);
  if (!w) return;
  w[0] = ORDER_DISC | level << 4 | colour << 20;
  w[1] = x;
  w[2] = y;
  w[3] = r;
  reach(x, y, r);
}

void skin_figures(int which, struct Figures* f){
  figures[which] = f;
  if (f) for (int i = 0; i < f->colours; i++) skin_tone[f->first + i] = f->tone[i];
}

struct Figures* skin_figures_of(int which){ return figures[which]; }

int skin_figure(char* name){
  for (int which = 1; which >= 0; which--){
    if (!figures[which]) continue;
    for (int i = 0; i < figures[which]->count; i++){
      struct Figure* f = figure(which * PART_FILE + i);
      int k = 0;
      while (name[k] && name[k] == f->name[k]) k++;
      if (name[k] == f->name[k]) return which * PART_FILE + i;
    }
  }
  return -1;
}

void skin_part(int n, int x, int y, int angle, int mirror, int wide, int tall){
  struct Figure* f = n < 0 ? NULL : figure(n);
  if (!f){
    skin_ball(x, y, 700, SKIN_SPORE);
    return;
  }
  int* w = order(ORDER_PART, n, 8);
  if (!w) return;
  wide = num_max(wide, 40);
  tall = num_max(tall, 40);
  int c = num_cos(angle);
  int s = num_sin(angle);
  w[1] = x;
  w[2] = y;
  /* A pixel of the sheet (dx, dy) from the joint shows the part's pixel
   * (dx c + dy s) / wide, (dy c - dx s) / tall from it. num_cos is out of 4096. */
  w[3] = c * 4096 / wide;
  w[4] = -s * 4096 / tall;
  w[5] = s * 4096 / wide;
  w[6] = c * 4096 / tall;
  w[7] = ((angle + TURN / 32) * 16 / TURN) & 15;
  if (mirror){
    w[3] = -w[3];
    w[5] = -w[5];
    w[7] |= 16;
  }
  /* The corner that is farthest from the joint, whichever way it is turned. */
  int far_x = num_max(f->x, f->w - f->x) * wide >> 8;
  int far_y = num_max(f->y, f->h - f->y) * tall >> 8;
  if ((angle & (TURN / 2 - 1)) == 0){
    reach(x - (far_x << 8), y - (far_y << 8), 256);
    reach(x + (far_x << 8), y + (far_y << 8), 256);
  } else reach(x, y, (num_length(far_x, far_y) + 1) << 8);
}

void skin_bone(int n, int x0, int y0, int x1, int y1, int flip, int long_){
  int dx = num_clamp(x1 - x0, -120000, 120000);
  int dy = num_clamp(y1 - y0, -120000, 120000);
  int angle = num_angle(dx >> 2, dy >> 2);
  int wide = 256;
  if (long_ > 0) wide = num_length(dx >> 2, dy >> 2) * 4 / long_;
  /* Turned over along its length: mirrored, and half a turn further. */
  if (flip) skin_part(n, x0, y0, angle + TURN / 2, 1, wide, 256);
  else skin_part(n, x0, y0, angle, 0, wide, 256);
}

void skin_elbow(int x0, int y0, int x1, int y1, int a, int b, int bend, int* ex, int* ey){
  /* In 1/16 cells, so that squares fit a word. */
  int dx = num_clamp((x1 - x0) >> 4, -8000, 8000);
  int dy = num_clamp((y1 - y0) >> 4, -8000, 8000);
  int d = num_max(num_length(dx, dy), 1);
  a <<= 4;
  b <<= 4;
  /* Along the line to the foot of the elbow, and from there up to it. */
  int along = d >= a + b ? a * d / (a + b) : num_clamp((d + (a - b) * (a + b) / d) / 2, -a, a);
  int up = num_root(num_max(a * a - along * along, 0));
  if (d >= a + b) up = 0;
  *ex = x0 + ((dx * along - bend * dy * up) / d << 4);
  *ey = y0 + ((dy * along + bend * dx * up) / d << 4);
}

void skin_close(int flash){
  if (!opened) return;
  int* w = scene->body + scene->bodies;
  scene->bodies += CLOSE_WORDS;
  w[0] = ORDER_CLOSE;
  w[1] = (TONE(flash, flash, flash) << 2) + skin_tint;
  w[2] = skin_most;
  skin_tint = 0;
  opened[1] = scene->bodies - opened_at;
  for (int i = 2; i < 6; i++) opened[i] >>= 8;
  opened = NULL;
}

/* ---- Painting: all that follows is each painter's own ---- */

static unsigned depth[5120];         /* SCREEN_W x SKIN_BAND: layer << 20 | how far the ball bulges out, squared, in 1/16 cells */
static unsigned short paint[5120];   /* lean << 8 | colour; a lean is (y + 8) << 4 | (x + 8), -7 .. 7 */
static int layer;
static int corner_x;                 /* the sheet's corner in 1/16 cells */
static int corner_y;
static int height;                   /* its rows */
static int left;                     /* touched part of the sheet */
static int top;
static int right;
static int bottom;

/* A ball, or a slice if strip is not NULL. */
static void stamp(int x, int y, int r, int colour, int dx, int dy, unsigned char* strip){
  struct BallRow b;
  /* Work in 1/16 cells from the sheet's corner. */
  int cx = (x >> 4) - corner_x;
  int cy = (y >> 4) - corner_y;
  int rr = r >> 4;
  if (rr < 6) rr = 6;                /* smaller would slip between the pixels */
  int y0 = (cy - rr + 7) >> 4;
  int y1 = (cy + rr + 8) >> 4;
  if (y0 < 0) y0 = 0;
  if (y1 > height) y1 = height;
  if (y0 >= y1) return;
  int x0 = (cx - rr + 7) >> 4;
  int x1 = (cx + rr + 8) >> 4;
  if (x0 < 0) x0 = 0;
  if (x1 > SCREEN_W) x1 = SCREEN_W;
  if (x0 >= x1) return;
  if (x0 < left) left = x0;
  if (y0 < top) top = y0;
  if (x1 > right) right = x1;
  if (y1 > bottom) bottom = y1;
  int inverse = (7 << 16) / rr;
  int square = rr * rr;
  b.n = x1 - x0;
  b.over = layer << 20;
  b.ox = (x0 << 4) + 8 - cx;
  b.inverse = inverse;
  b.across = 0;
  b.across_step = strip ? -16 * dy * inverse >> 8 : 0;
  b.strip = strip;
  b.colour = colour;
  for (int j = y0; j < y1; j++){
    int oy = (j << 4) + 8 - cy;
    b.rest = square - oy * oy;
    if (b.rest <= 0) continue;
    b.depth = depth + j * SCREEN_W + x0;
    b.paint = paint + j * SCREEN_W + x0;
    b.lean = ((oy * inverse >> 16) + 8) << 4 | 8;
    if (strip) b.across = ((oy * dx - b.ox * dy) * inverse >> 8) + (8 << 16);
    skin_ball_row(&b);
  }
}

#define ROD_LEAST 2048               /* 1/256 cells: a limb that is shorter is a few balls, however it stands */
/* What is between the two ends of an upright limb: in every row a ball that has its
 * middle there. That is a fifth of the work of balls along the line, which bars and
 * chains would need hundreds of. y0 is above y1. */
static void rod(int x, int y0, int r0, int y1, int r1, int colour){
  struct BallRow b;
  int cx = (x >> 4) - corner_x;
  int from = num_max((y0 >> 4) - corner_y + 7 >> 4, 0);
  int to = num_min((y1 >> 4) - corner_y + 7 >> 4, height);
  if (from >= to) return;
  /* The radius goes from the one to the other in 1/65536 cells. */
  int step = (r1 - r0 << 8) / num_max(y1 - y0 >> 8, 1);
  int r = (r0 << 8) + step * (from - ((y0 >> 4) - corner_y >> 4));
  int now = -1;
  int x0 = 0;
  b.n = 0;
  b.over = layer << 20;
  b.lean = 8 << 4 | 8;
  b.across = 0;
  b.across_step = 0;
  b.strip = NULL;
  b.colour = colour;
  for (int j = from; j < to; j++, r += step){
    int rr = num_max(r >> 12, 6);
    if (rr != now){
      now = rr;
      x0 = num_max(cx - rr + 7 >> 4, 0);
      b.n = num_min(cx + rr + 8 >> 4, SCREEN_W) - x0;
      b.rest = rr * rr;
      b.ox = (x0 << 4) + 8 - cx;
      b.inverse = (7 << 16) / rr;
      if (b.n > 0){
        left = num_min(left, x0);
        right = num_max(right, x0 + b.n);
      }
    }
    if (b.n <= 0) continue;
    b.depth = depth + j * SCREEN_W + x0;
    b.paint = paint + j * SCREEN_W + x0;
    skin_ball_row(&b);
  }
  if (from < top) top = from;
  if (to > bottom) bottom = to;
}

/* Balls along a line, each half a radius from the one before: where it is thick
 * there are fewer. */
static void limb(int x0, int y0, int r0, int x1, int y1, int r1, int colour){
  int long_ = num_max(num_abs(x1 - x0), num_abs(y1 - y0));
  if (x0 == x1 && y1 - y0 > ROD_LEAST){
    stamp(x0, y0, r0, colour, 0, 0, NULL);
    rod(x0, y0, r0, y1, r1, colour);
    stamp(x1, y1, r1, colour, 0, 0, NULL);
    return;
  }
  int n = (long_ >> 4) + 1;
  int at = 0;
  while (1){
    int i = at >> 4;
    int r = r0 + (r1 - r0) * i / n;
    if (at >= long_) break;
    stamp(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, r, colour, 0, 0, NULL);
    at += num_max(r / 2, 200);
  }
  stamp(x1, y1, r1, colour, 0, 0, NULL);
}

/* One pixel on top of everything else in the creature. */
static void dot(int x, int y, int colour){
  int i = ((x >> 4) - corner_x) >> 4;
  int j = ((y >> 4) - corner_y) >> 4;
  if (i < 0 || j < 0 || i >= SCREEN_W || j >= height) return;
  int at = j * SCREEN_W + i;
  depth[at] = 0x7FFFFFFF;
  paint[at] = 0x8800 | colour;
  if (i < left) left = i;
  if (j < top) top = j;
  if (i >= right) right = i + 1;
  if (j >= bottom) bottom = j + 1;
}

/* The discs of the creature, as bits: DISC_WORDS words for a row of the screen, and
 * SKIN_BAND rows for each level. */
#define LEVELS 3
static unsigned discs[480];
static int disc_colour[3];
static unsigned short disc_shades[48]; /* what those are on the screen: 16 levels of noise each */
static int disc_left;                /* touched part, in words and rows */
static int disc_top;
static int disc_right;
static int disc_bottom;

/* Put a disc into the bits of its level; what it costs hardly depends on how large it
 * is. */
static void disc(int level, int x, int y, int r, int colour){
  struct DiscRows d;
  int cx = (x >> 4) - corner_x;
  int cy = (y >> 4) - corner_y;
  int rr = num_max(r >> 4, 6);
  int y0 = num_max(cy - rr + 7 >> 4, 0);
  int y1 = num_min(cy + rr + 8 >> 4, height);
  int x0 = num_max(cx - rr + 7 >> 4, 0);
  int x1 = num_min(cx + rr + 8 >> 4, SCREEN_W);
  if (y0 >= y1 || x0 >= x1) return;
  disc_colour[level] = colour;
  disc_left = num_min(disc_left, x0 >> 5);
  disc_right = num_max(disc_right, (x1 - 1 >> 5) + 1);
  disc_top = num_min(disc_top, y0);
  disc_bottom = num_max(disc_bottom, y1);
  int inverse = (1 << 24) / rr;
  d.bits = discs + (level * SKIN_BAND + y0) * DISC_WORDS;
  d.n = y1 - y0;
  d.cx = cx;
  d.r = rr;
  d.at = ((y0 << 4) + 8 - cy) * inverse;
  d.step = inverse << 4;
  d.half = half_width;
  skin_disc_rows(&d);
}

/* Put all discs on the picture at once. */
static void pour(struct View* view, unsigned short* picture, int from, unsigned gain){
  struct PoolRow p;
  p.even = 1;
  for (int k = 0; k < LEVELS; k++){
    unsigned short* shades = disc_shades + k * NOISE_LEVELS;
    for (int i = 0; i < NOISE_LEVELS; i++){
      shades[i] = shade_colour(skin_tone[disc_colour[k]] + gain, shade_base + i * NOISE_STEP);
      if (k == DISC_INSIDE && shades[i] != shades[0]) p.even = 0;
    }
  }
  p.pair = disc_shades[DISC_INSIDE * NOISE_LEVELS];
  p.pair |= p.pair << 16;
  p.n = disc_right - disc_left;
  p.base = shade_base;
  p.colours = disc_shades;
  for (int j = disc_top; j < disc_bottom; j++){
    int y = from + j;
    p.bits = discs + j * DISC_WORDS + disc_left;
    p.out = picture + y * PICTURE_W + PICTURE_X + disc_left * 32;
    p.noise = shade_noise_row(view->frame, y) + disc_left * 32;
    skin_pool_row(&p);
  }
}

/* A painted part. Every row of the sheet that it can touch is followed through
 * the part's picture; upright ones go straight through. */
static void part(int* w, int n){
  struct Figure* f = figure(n);
  unsigned short* from = (unsigned short*)((char*)figures[n >= PART_FILE] + f->pixels);
  unsigned char* lean = turned + (w[7] << 8);
  /* The joint in pixels of the sheet, and where the corners of the part come to. */
  int jx = ((w[1] >> 4) - corner_x) >> 4;
  int jy = ((w[2] >> 4) - corner_y) >> 4;
  int au = w[3];
  int av = w[4];
  int bu = w[5];
  int bv = w[6];
  /* The other way round: how far a step in the part goes on the sheet. The
   * determinant is found in 1/4096 to stay within a word. */
  int det = ((au >> 4) * (bv >> 4) - (av >> 4) * (bu >> 4)) >> 12;
  if (det == 0) return;
  int x0 = 9999;
  int x1 = -9999;
  int y0 = 9999;
  int y1 = -9999;
  for (int i = 0; i < 4; i++){
    int u = (i & 1 ? f->w : 0) - f->x;
    int v = (i & 2 ? f->h : 0) - f->y;
    int x = ((bv >> 4) * u - (bu >> 4) * v) / det;
    int y = ((au >> 4) * v - (av >> 4) * u) / det;
    x0 = num_min(x0, x);
    x1 = num_max(x1, x);
    y0 = num_min(y0, y);
    y1 = num_max(y1, y);
  }
  x0 = num_max(jx + x0 - 1, 0);
  x1 = num_min(jx + x1 + 2, SCREEN_W);
  y0 = num_max(jy + y0 - 1, 0);
  y1 = num_min(jy + y1 + 2, height);
  if (x0 >= x1 || y0 >= y1) return;
  if (x0 < left) left = x0;
  if (y0 < top) top = y0;
  if (x1 > right) right = x1;
  if (y1 > bottom) bottom = y1;
  struct PartRow r;
  r.n = x1 - x0;
  r.over = layer << 20 | 0x80000;
  r.from = from;
  r.w = f->w;
  r.h = f->h;
  r.au = au;
  r.av = av;
  r.lean = lean;
  /* The corner of the first pixel, and from there on row by row. */
  r.u = (f->x << 16) + 0x8000 + (x0 - jx) * au + (y0 - jy) * bu;
  r.v = (f->y << 16) + 0x8000 + (x0 - jx) * av + (y0 - jy) * bv;
  int at = y0 * SCREEN_W + x0;
  for (int y = y0; y < y1; y++, at += SCREEN_W){
    r.depth = depth + at;
    r.paint = paint + at;
    skin_part_row(&r);
    r.u += bu;
    r.v += bv;
  }
}

/* Take every channel of a light down to most (a tone field). */
static unsigned capped(unsigned l, unsigned most){
  unsigned r = l >> 20 & 1023;
  unsigned g = l >> 10 & 1023;
  unsigned b = l & 1023;
  if (r > most) r = most;
  if (g > most) g = most;
  if (b > most) b = most;
  return TONE(r, g, b);
}

/* A row of the light grid between two columns, no brighter than most. The last
 * two rows asked for are kept in caps; caps_row says which they are. */
static unsigned caps[224];
static int caps_row[2];
static unsigned* light_capped(int row, int c0, int c1, int most){
  unsigned* from = light_tone + row * GRID_W;
  if (most >= SKIN_ANY) return from;
  unsigned* to = caps + (row & 1) * GRID_W;
  if (caps_row[row & 1] != row){
    caps_row[row & 1] = row;
    for (int i = c0; i <= c1; i++) to[i] = capped(from[i], most << 2);
  }
  return to;
}

/* Lay the sheet over the picture; from is the picture's row at its top. Of every row
 * only what lies between its first and its last pixel is worked on. */
static void lay_sheet(struct View* view, unsigned short* picture, int from, unsigned gain, int most){
  struct LayRow l;
  unsigned lit[336];
  int* reliefs[84];
  left &= ~3;
  right = right + 3 & ~3;
  int gx = view->x + left - (light->x << BLOCK_SHIFT);
  int out = (gx - 2) & 3;            /* pixels from a block's middle to the first one */
  int col = (gx - 2) >> 2;
  int cols = (right - left + out + 3) >> 2;
  int slants_row = -1;
  caps_row[0] = -1;
  caps_row[1] = -1;
  l.tones = skin_tone;
  l.table = shade_table;
  l.base = shade_base;
  l.bright = gain;
  l.part = gx & 3;
  for (int j = top; j < bottom; j++){
    int at = j * SCREEN_W + left;
    int end;
    int begin = skin_row_span(depth + at, right - left, &end);
    if (!end) continue;
    int y = from + j;
    int wy = view->y + y - (light->y << BLOCK_SHIFT);
    int row = (wy - 2) >> 2;
    if (wy >> 2 != slants_row){
      slants_row = wy >> 2;
      unsigned char* s = light_slant + slants_row * GRID_W + (gx >> 2);
      for (int i = 0; i <= (l.part + right - left) >> 2; i++) reliefs[i] = relief + (s[i] << 8);
    }
    at += begin;
    l.n = end - begin;
    int first = begin >> 2;          /* block */
    light_row(lit, light_capped(row, col, col + cols, most) + col + first, light_capped(row + 1, col, col + cols, most) + col + first, (wy - 2) & 3, (l.n + out + 3) >> 2);
    l.light = lit + out;
    l.relief = reliefs + first;
    l.depth = depth + at;
    l.paint = paint + at;
    l.out = picture + y * PICTURE_W + PICTURE_X + left + begin;
    l.noise = shade_noise_row(view->frame, y) + left + begin;
    skin_lay_row(&l);
  }
}

void skin_play(int* w, int count, struct View* view, unsigned short* picture, int from, int to){
  int* end = w + count;
  if (!count) return;
  corner_x = view->x << 4;
  corner_y = (view->y + from) << 4;
  height = to - from;
  /* Most of a large creature's balls are in other bands. The smallest are drawn a
   * little larger than they are. */
  int above = (view->y + from << 8) - 128;
  int below = (view->y + to << 8) + 128;
  while (w < end){
    int what = w[0];
    int colour = (unsigned)what >> 20;
    int kind = what & 15;
    layer = what >> 4 & 0xFFFF;
    if (kind == ORDER_BALL){
      if (w[2] + w[3] > above && w[2] - w[3] < below) stamp(w[1], w[2], w[3], colour, 0, 0, NULL);
      w += 4;
    } else if (kind == ORDER_DISC){
      if (w[2] + w[3] > above && w[2] - w[3] < below) disc(layer & 15, w[1], w[2], w[3], colour);
      w += 4;
    } else if (kind == ORDER_SLICE){
      if (w[2] + w[3] > above && w[2] - w[3] < below) stamp(w[1], w[2], w[3], 0, w[4], w[5], *(unsigned char**)&w[6]);
      w += SLICE_WORDS;
    } else if (kind == ORDER_LIMB){
      if ((w[2] + w[3] > above || w[5] + w[6] > above) && (w[2] - w[3] < below || w[5] - w[6] < below)) limb(w[1], w[2], w[3], w[4], w[5], w[6], colour);
      w += 7;
    } else if (kind == ORDER_PART){
      part(w, colour);
      w += 8;
    } else if (kind == ORDER_DOT){
      if (w[2] > above && w[2] < below) dot(w[1], w[2], colour);
      w += 3;
    } else if (kind == ORDER_OPEN){
      /* Is any of it here? */
      if (w[5] < view->y + from || w[3] >= view->y + to || w[4] < view->x || w[2] >= view->x + SCREEN_W){
        w += w[1];
        continue;
      }
      left = SCREEN_W;
      top = height;
      right = 0;
      bottom = 0;
      disc_left = DISC_WORDS;
      disc_top = height;
      disc_right = 0;
      disc_bottom = 0;
      w += 6;
    } else {
      if (disc_top < disc_bottom) pour(view, picture, from, w[1]);
      if (left < right) lay_sheet(view, picture, from, w[1], w[2]);
      w += CLOSE_WORDS;
    }
  }
}
