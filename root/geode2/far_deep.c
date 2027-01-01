/* How the Hollow goes on beyond the last blocks one sees (far.h).
 *
 * A cavern without end is a slit between floor and roof that gets narrower with every step
 * away. Three layers of it are kept, one behind the other, each a paler colour: for each of
 * HEADINGS directions the highest point of the floor and the lowest of the roof, and for every
 * angle whether a pillar stands there. Behind the last layer is light, strongest over the
 * floor. It has something of the colour of the lands that lie in that direction, so from a dark
 * plain one sees where the lava is and where the woods shine; and as something burns or grows
 * in all of them, there are points of light, too.
 *
 * Heights are looked up in two nets of cells as in far.c. Pillars are gone through some at a
 * time, and all of them take the places of those before at once. */
#include "game.h"
#include "sand.h"
#include "plat.h"
#include "far.h"
#include "terra_in.h"

#define NET 64
#define NET_CELLS 4096
#define HEADINGS 256
#define HEADING_SHIFT 4
#define LAYERS 3
#define ALL_HEADINGS 768             /* LAYERS * HEADINGS */
#define TURNS 4                      /* headings looked at in a tick */
static short layer_from[LAYERS] = {104, 176, 336};       /* the first by how far one sees: deep_far_from */
static short layer_to[LAYERS] = {168, 320, 720};
static short layer_step[LAYERS] = {8, 16, 48};
static short layer_mid[LAYERS] = {136, 250, 460};      /* where the land is asked for */
static unsigned char layer_shift[LAYERS] = {3, 3, 5};
static unsigned char layer_low[LAYERS] = {1, 1, 2};    /* points of light stand lower the farther they are */

struct Net {
  int tag[NET_CELLS];
  int what[NET_CELLS];               /* the floor, the roof << 8, the land (0 .. 5) << 16 */
};
static struct Net* nets;             /* [2] */

#define ANGLE_WORDS 128              /* a bit for each angle */
#define ALL_ANGLES 384               /* LAYERS * ANGLE_WORDS */
#define LANDS 6
#define FADE_STEPS 16                /* from the horizon down, and as many up */
#define FADE_ROWS 8                  /* of View.sky_step to a step */
#define FADES 96                     /* for the second layer, the third, and what is behind */
#define ALL_FADES 24576              /* HEADINGS * FADES */
/* What the workers read. */
struct Depths {
  int floor[ALL_HEADINGS];           /* heights, 24.8 */
  int roof[ALL_HEADINGS];
  int part[ALL_HEADINGS];            /* 1 / distance of the floor's point, 16.16, */
  int part_roof[ALL_HEADINGS];       /* and of the roof's */
  unsigned char land[ALL_HEADINGS];
  int shown;                         /* which of the two sets of pillars is the whole one */
  unsigned pillar[2][ALL_ANGLES];
  unsigned short level;              /* the colour of the nearest layer */
  unsigned short spark[LANDS];
  unsigned fade[ALL_FADES];          /* two pixels each, for every other place one; 16 down, 16 up */
};
static struct Depths* all;
static int next;
static int left;                     /* headings to go until this round is done, */
static int seen_X;                   /* and where one was when it began */
static int seen_Z;
static int row;                      /* of the cells of pillars, the next to be gone through */

int deep_far_init(void){
  all = (struct Depths*)plat_shared_pages(sizeof(struct Depths));
  nets = (struct Net*)plat_alloc(2 * sizeof(struct Net));
  return all && nets ? 0 : -1;
}

/* ---- floor and roof ---- */

static int cell_what(struct Net* n, int shift, int cx, int cz){
  int at = (cx & (NET - 1)) + (cz & (NET - 1)) * NET;
  int tag = (cx & 0x7FFF) | (cz & 0x7FFF) << 15 | 0x40000000;
  if (n->tag[at] != tag){
    n->what[at] = hollow_far((cx << shift) + (1 << shift >> 1), (cz << shift) + (1 << shift >> 1));
    n->tag[at] = tag;
  }
  return n->what[at];
}

static void look_along(int layer, int i){
  int shift = layer_shift[layer];
  struct Net* n = &nets[shift > 3];
  int X = win_x + (pl.x >> FIX_SHIFT);
  int Z = win_z + (pl.z >> FIX_SHIFT);
  int eye = (pl.y >> 8) + 400;
  int c = fx_cos(i << HEADING_SHIFT) >> 4;
  int s = fx_sin(i << HEADING_SHIFT) >> 4;
  int at = layer * HEADINGS + i;
  int floor = -0x7FFFFFF;
  int roof = 0x7FFFFFF;
  for (int far = layer_from[layer]; far <= layer_to[layer]; far += layer_step[layer]){
    int what = cell_what(n, shift, X + (c * far >> 12) >> shift, Z + (s * far >> 12) >> shift);
    int a = (((what & 255) << 8) - eye) * 256 / far;
    int b = ((what & 0xFF00) - eye) * 256 / far;
    if (a > floor){
      floor = a;
      all->floor[at] = (what & 255) << 8;
      all->part[at] = 65536 / far;
    }
    if (b < roof){
      roof = b;
      all->roof[at] = what & 0xFF00;
      all->part_roof[at] = 65536 / far;
    }
  }
  all->land[at] = (unsigned char)(cell_what(n, shift, X + (c * layer_mid[layer] >> 12) >> shift, Z + (s * layer_mid[layer] >> 12) >> shift) >> 16);
}

/* The colours of the air here, 0xRRGGBB: level with the eye, above, below, the light; and the
 * light of each land. */
static int air_level;
static int air_above;
static int air_below;
static int air_glow;
static int land_glow[LANDS];

static int mixed(int a, int b, int t){
  int r = ((a >> 16) & 255) + ((((b >> 16) & 255) - ((a >> 16) & 255)) * t >> 8);
  int g = ((a >> 8) & 255) + ((((b >> 8) & 255) - ((a >> 8) & 255)) * t >> 8);
  int l = (a & 255) + (((b & 255) - (a & 255)) * t >> 8);
  return r << 16 | g << 8 | l;
}

/* The pixel for a colour, rounded up from so many 255ths of a step on. */
static unsigned pixel_of(int rgb, int up){
  return (unsigned)(((rgb >> 16 & 255) * 15 + up) / 255 | ((rgb >> 8 & 255) * 15 + up) / 255 << 4 | ((rgb & 255) * 15 + up) / 255 << 8);
}

#define BLUR 11                      /* headings to each side whose lands have a share in a colour */
/* The colours in one direction. */
static void colour_heading(int i){
  int red = 0;
  int green = 0;
  int blue = 0;
  for (int k = -BLUR; k <= BLUR; ++k) for (int layer = 1; layer < LAYERS; ++layer){
    int c = land_glow[all->land[layer * HEADINGS + ((i + k) & (HEADINGS - 1))]];
    red += c >> 16;
    green += c >> 8 & 255;
    blue += c & 255;
  }
  int count = (BLUR * 2 + 1) * 2;
  int light = mixed(air_glow, red / count << 16 | green / count << 8 | blue / count, 116);
  unsigned* to = all->fade + i * FADES;
  for (int side = 0; side < 2; ++side) for (int k = 0; k < FADE_STEPS; ++k){
    int c = mixed(light, side ? air_above : air_below, fx_min(k * 22, 256));
    for (int layer = 0; layer < 3; ++layer){
      int own = layer == 2 ? c : mixed(air_level, c, layer ? 160 : 84);
      to[layer * FADE_STEPS * 2 + side * FADE_STEPS + k] = pixel_of(own, 70) | pixel_of(own, 190) << 16;
    }
  }
}

static void heading(int i){
  for (int layer = 0; layer < LAYERS; ++layer) look_along(layer, i);
  colour_heading(i);
}

/* ---- pillars ---- */

#define POST_ROWS 11                 /* cells each way, the player's in the middle */
#define POSTS 256                    /* 16 x 16 of them, by the low bits of their cell */
struct Post {
  int tag;
  int X;
  int Z;
  int r;                             /* 0: there is none */
};
static struct Post posts[POSTS];

static struct Post* post_at(int cx, int cz){
  struct Post* p = &posts[(cx & 15) | (cz & 15) << 4];
  int tag = (cx & 0x7FFF) | (cz & 0x7FFF) << 15 | 0x40000000;
  if (p->tag == tag) return p;
  struct Pillar* q = pillar_at(cx, cz);
  p->tag = tag;
  p->X = q->X;
  p->Z = q->Z;
  p->r = q->there ? q->r : 0;
  return p;
}

/* Go through a row of cells; after the last one the new set is shown. */
static void post_row(void){
  unsigned* to = all->pillar[1 - all->shown];
  int X = win_x + (pl.x >> FIX_SHIFT);
  int Z = win_z + (pl.z >> FIX_SHIFT);
  if (row == 0) for (int i = 0; i < ALL_ANGLES; ++i) to[i] = 0;
  int cx0 = floor_div(X, PILLAR_NET) - POST_ROWS / 2;
  int cz = floor_div(Z, PILLAR_NET) - POST_ROWS / 2 + row;
  for (int cx = cx0; cx < cx0 + POST_ROWS; ++cx){
    struct Post* p = post_at(cx, cz);
    if (!p->r) continue;
    int far = fx_hypot(p->X - X << 8, p->Z - Z << 8) >> 8;
    if (far < layer_from[0] || far > layer_to[1] + 100) continue;
    int layer = far < layer_from[1] ? 0 : far < layer_from[2] ? 1 : 2;
    int wide = p->r * 652 / far;                                        /* angles to each side */
    int a = fx_atan2(p->Z - Z, p->X - X);
    for (int k = a - wide; k <= a + wide; ++k) to[layer * ANGLE_WORDS + (k >> 5 & (ANGLE_WORDS - 1))] |= 1u << (k & 31);
  }
  row += 1;
  if (row < POST_ROWS) return;
  row = 0;
  all->shown = 1 - all->shown;
}

/* ---- the course of it ---- */

void deep_far_from(int blocks){
  if (layer_from[0] == blocks) return;
  layer_from[0] = (short)blocks;
  left = HEADINGS;                   /* all of it anew, also for somebody who stands still */
}

void deep_far_open(void){
  for (int k = 0; k < 2; ++k) for (int i = 0; i < NET_CELLS; ++i) nets[k].tag[i] = 0;
  for (int i = 0; i < POSTS; ++i) posts[i].tag = 0;
  row = 0;
  for (int i = 0; i < POST_ROWS; ++i) post_row();
  for (int layer = 0; layer < LAYERS; ++layer) for (int i = 0; i < HEADINGS; ++i) look_along(layer, i);
  for (int i = 0; i < HEADINGS; ++i) colour_heading(i);
}

void deep_far_tick(void){
  /* For somebody who stands still all stays as it is. */
  if (left <= 0){
    int X = win_x + (pl.x >> FIX_SHIFT);
    int Z = win_z + (pl.z >> FIX_SHIFT);
    if (row) post_row();
    if (fx_abs(X - seen_X) + fx_abs(Z - seen_Z) < 1) return;
    seen_X = X;
    seen_Z = Z;
    left = HEADINGS;
  }
  for (int k = 0; k < TURNS; ++k){
    heading(next);
    next = (next + 1) & (HEADINGS - 1);
  }
  left -= TURNS;
  post_row();
}

void deep_far_colours(int level, int above, int below, int glow, int* lands, int* spark){
  if (fx_abs((glow >> 16) - (air_glow >> 16)) + fx_abs((glow >> 8 & 255) - (air_glow >> 8 & 255)) + fx_abs((glow & 255) - (air_glow & 255)) > 5 && !left) left = HEADINGS;
  air_level = level;
  air_above = above;
  air_below = below;
  air_glow = glow;
  all->level = (unsigned short)pixel_of(level, 127);
  for (int l = 0; l < LANDS; ++l){
    land_glow[l] = lands[l];
    all->spark[l] = (unsigned short)pixel_of(spark[l], 127);
  }
}

/* ---- for the renderer ---- */

/* The first row from which on rays climb less than `limit` (tau, but 16.16). */
static int row_under(struct View* v, int limit, int row0, int row1){
  while (row0 < row1){
    int middle = (row0 + row1) >> 1;
    if ((v->tau[middle] >> (TAU_SHIFT - FIX_SHIFT)) < limit) row1 = middle;
    else row0 = middle + 1;
  }
  return row0;
}

/* How steep the way up to a layer's edge is, 16.16, between two headings. */
static int steep(int* high, int* part, int layer, int angle, int eye){
  int i = layer * HEADINGS + (angle >> HEADING_SHIFT & (HEADINGS - 1));
  int j = layer * HEADINGS + ((angle >> HEADING_SHIFT) + 1 & (HEADINGS - 1));
  int t = angle & ((1 << HEADING_SHIFT) - 1);
  int a = (high[i] - eye) * (part[i] >> 2) >> 6;
  int b = (high[j] - eye) * (part[j] >> 2) >> 6;
  return a + ((b - a) * t >> HEADING_SHIFT);
}

/* Give the free rows [row0, row1) of a column the colours of a layer: 0 the nearest, 3 what is
 * behind them all. */
static void paint(struct View* v, unsigned short* out, unsigned short* deep, int row0, int row1, int layer, unsigned* fade, int odd, int deep_as){
  unsigned level = all->level;
  if (layer) fade += (layer - 1) * FADE_STEPS * 2;
  for (int r = row0; r < row1; ++r){
    if (out[r] != SKY_BIT){
      /* Most rows are filled where this is asked: four of them at a time. */
      if (!(r & 3)) while (r + 8 <= row1 && !((*(unsigned*)(out + r + 4) | *(unsigned*)(out + r + 6) | *(unsigned*)(out + r) | *(unsigned*)(out + r + 2)) & 0x80008000u)) r += 8;
      if (r >= row1) return;
      if (out[r] != SKY_BIT) continue;
    }
    if (!layer) out[r] = (unsigned short)level;
    else {
      int step = v->sky_step[r];
      unsigned two = step >= 128 ? fade[FADE_STEPS + ((step - 128) / FADE_ROWS)] : fade[(127 - step) / FADE_ROWS];
      out[r] = (unsigned short)((r ^ odd) & 1 ? two >> 16 : two & 0xFFFF);
    }
    deep[r] = (unsigned short)deep_as;
  }
}

void deep_far_column(struct View* v, int angle, int length, unsigned short* out, unsigned short* deep, int row0, int row1, int deep_as){
  int eye = v->eye_y >> 8;
  unsigned* pillar = all->pillar[all->shown];
  int word = angle >> 5 & (ANGLE_WORDS - 1);
  unsigned bit = 1u << (angle & 31);
  int odd = (int)((unsigned)(int)out >> (FAN_COL_SHIFT + 1) & 1);       /* the renderer lets two columns share a ray */
  int near = (angle + 8 >> HEADING_SHIFT) & (HEADINGS - 1);
  unsigned* fade = all->fade + near * FADES;
  int from = row0;
  int to = row1;
  for (int layer = 0; layer < LAYERS; ++layer){
    int a = row_under(v, FXMUL(steep(all->roof, all->part_roof, layer, angle, eye), length), from, to);
    int b = row_under(v, FXMUL(steep(all->floor, all->part, layer, angle, eye), length), a, to);
    paint(v, out, deep, from, a, layer, fade, odd, deep_as);
    /* Something shines there, on the far floor most of all. */
    unsigned h = (unsigned)((angle >> 2) + layer * 4001) * 2654435761u;
    h = (h ^ h >> 15) * 2246822519u;
    int at = b - 1 - (int)(h >> 8 & 7) / layer_low[layer];
    if (layer && (h >> 24) < 34 && at > a && at >= row0 && at < row1 && out[at] == SKY_BIT){
      out[at] = all->spark[all->land[layer * HEADINGS + near]];
      deep[at] = (unsigned short)deep_as;
    }
    paint(v, out, deep, b, to, layer, fade, odd, deep_as);
    from = a;
    to = b;
    if (!(pillar[layer * ANGLE_WORDS + word] & bit)) continue;
    paint(v, out, deep, from, to, layer, fade, odd, deep_as);
    return;
  }
  paint(v, out, deep, from, to, LAYERS, fade, odd, deep_as);
}
