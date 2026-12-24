/* Cells, wall and light to pixels; see shade.h, look.h and shade_run in loops.h.
 *
 * For every pixel: look up the cell's tone in the palette for the direction the
 * light comes from here; if the cell is not opaque add the wall's tone, or where
 * the wall has a hole take the far view instead; add the light, interpolated
 * between the centres of blocks; and turn the sum of logarithms into 4 bits per
 * channel, rounding by a pattern of noise so that steps in brightness do not
 * show. Where there is nothing at all before the far view, its colours are taken
 * from a table as they come out in the end. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "look.h"
#include "light.h"
#include "shade.h"

static unsigned* tones;              /* SLANTS x COLOURS: the palette by direction of light */
static int* noises;
static struct Look** shown;          /* the look, once there is one */
static unsigned char nothing[512];   /* a row of the far view, for a look without one */
static unsigned far_known[256];      /* the far view's palette when shade_far last looked at it */
unsigned* shade_tone;
unsigned* shade_table;
int shade_base;

/* How far the wall is shifted behind water, by row. */
static signed char waver[32] = {0, 0, 1, 1, 1, 1, 0, 0, -1, -1, -1, 0, 0, 0, 1, 1, 2, 1, 1, 0, 0, -1, -1, -2, -1, -1, 0, 0, 1, 0, -1, -1};

int shade_init(unsigned char* noise){
  tones = (unsigned*)plat_shared_pages(SLANTS * COLOURS * 4);
  shade_table = (unsigned*)plat_shared_pages(NOISE_LEVELS * NOISE_STEP + SHADE_FAR * 4);
  shade_tone = (unsigned*)plat_shared_pages(COLOURS * 4);
  noises = (int*)plat_shared_pages(64 * NOISE_W * 4);
  shown = (struct Look**)plat_shared_pages(sizeof(struct Look*));
  if (!tones || !shade_table || !shade_tone || !noises || !shown || !noise) return -1;
  shade_table += SHADE_FAR;
  shade_base = plat_address(shade_table);
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < NOISE_W; x++) noises[y * NOISE_W + x] = shade_base + noise[y * 64 + (x & 63)] * NOISE_STEP;
  return 0;
}

int* shade_noise_row(int frame, int y){
  /* Steps of the golden ratio visit the pattern evenly. */
  int nx = frame * 40 & 63;
  int ny = frame * 25 & 63;
  return noises + ((y + ny) & 63) * NOISE_W + nx + 8;
}

/* A tone made lighter or darker by relief, up to an octave. */
static unsigned relief(unsigned tone, int lx, int ly, int slant){
  int dx = slant % 5 - 2;
  int dy = slant / 5 - 2;
  int d = (lx * dx + ly * dy) * 7 >> 3;
  if (d > 16) d = 16;
  if (d < -16) d = -16;
  return (tone + d * 0x00401004) & 0x3FFFFFFF | tone & 0xC0000000;
}

void shade_retone(int from, int to){
  signed char* lean_x = (*shown)->lean_x;
  signed char* lean_y = (*shown)->lean_y;
  for (int s = 0; s < SLANTS; s++){
    unsigned* out = tones + s * COLOURS;
    for (int i = from; i < to; i++){
      if (lean_x[i] | lean_y[i]) out[i] = relief(shade_tone[i], lean_x[i], lean_y[i], s);
      else out[i] = shade_tone[i];
    }
  }
}

/* Work out what the colours of the far view are on the screen, for every level of
 * noise: those that have changed since the last time, or all. */
static void shade_far(int all){
  for (int i = 0; i < 256; i++){
    unsigned t = (*shown)->vista_tone[i];
    if (t == far_known[i] && !all) continue;
    far_known[i] = t;
    for (int n = 0; n < NOISE_LEVELS; n++) shade_table[n * NOISE_STEP / 4 + i - SHADE_FAR] = shade_colour(t, shade_base + n * NOISE_STEP);
  }
}

/* A tone on the way from one to another, part of 256. */
static unsigned between(unsigned a, unsigned b, int part){
  int rest = 256 - part;
  return TONE(((a >> 20 & 1023) * rest + (b >> 20 & 1023) * part >> 8),
              ((a >> 10 & 1023) * rest + (b >> 10 & 1023) * part >> 8), ((a & 1023) * rest + (b & 1023) * part >> 8));
}

void shade_shimmer(int time){
  shade_far(0);
  /* Its two colours take turns at being the brighter one. */
  int a = num_sin(time * 23) + num_sin(time * 37) >> 9;                  /* -16 .. 16 */
  for (int i = 0; i < 2; i++){
    int d = i ? -a : a;
    unsigned t = shade_tone[COL_FIREDAMP + i] + (d & -4) * 0x00000401;
    for (int s = 0; s < SLANTS; s++) tones[s * COLOURS + COL_FIREDAMP + i] = t & 0x3FFFFFFF;
  }
  /* The seven shades of molten metal stand for seven places on a wave between its
   * darkest and its brightest; the wave runs through them. */
  unsigned dark = shade_tone[COL_LAVA] & 0x3FFFFFFF;
  unsigned bright = shade_tone[COL_LAVA + 6] & 0x3FFFFFFF;
  for (int i = 0; i < 7; i++){
    int v = num_sin(i * TURN / 7 - time * 2) + 4096 >> 5;                /* 0 .. 256 */
    unsigned t = between(dark, bright, (v * v >> 8) * v >> 8) | TONE_OPAQUE;
    for (int s = 0; s < SLANTS; s++) tones[s * COLOURS + COL_LAVA + i] = tones[s * COLOURS + COL_LAVA + 8 + i] = t;
  }
}

/* A field of a tone, less dim. */
static unsigned dimmed(unsigned field, int dim){
  int v = (int)(field >> 2 & 255) - dim;
  return v < 0 ? 0 : v > 255 ? 1020 : v << 2;
}

unsigned shade_dimmed(unsigned tone, int dim){
  return TONE(dimmed(tone >> 20, dim), dimmed(tone >> 10, dim), dimmed(tone, dim)) | (tone & 0xC0000000);
}

int shade_lift;
#define ALL_DARK 128                 /* a dim at which nothing is left */

/* From sums of tones to screen colours, moved along by dim: a sum counts as if it
 * were that much smaller. */
void shade_fade(int dim){
  unsigned char* curve = (*shown)->curve;
  int less = dim - shade_lift * num_max(ALL_DARK - dim, 0) / ALL_DARK;
  for (int i = 0; i < 256; i++){
    int from = num_clamp(i - less, 0, 255);
    int r = curve[from];
    int g = curve[256 + from];
    int b = curve[512 + from];
    for (int n = 0; n < NOISE_LEVELS; n++) shade_table[n * 256 + i] = (r + n) >> 4 | (g + n) >> 4 << 12 | (b + n) >> 4 << 24;
  }
  shade_far(1);
}

void shade_look(struct Look* look){
  *shown = look;
  for (int i = 0; i < COLOURS; i++){
    unsigned t = look->tone[i];
    if ((t & (TONE_OPAQUE | TONE_WET)) == TONE_WET) t = t - TONE_WET + 1;   /* see struct ShadeRow */
    shade_tone[i] = t;
    world_gives[i] = look->gives[i];
  }
  shade_fade(0);
  shade_retone(0, COLOURS);
}

int shade_colour(unsigned tone, int noise){
  unsigned char* t = (unsigned char*)shade_table + (noise - shade_base);
  unsigned short* blue = (unsigned short*)(t + (tone & 0x3FC));
  return t[tone >> 20 & 0x3FC] | t[(tone >> 10 & 0x3FC) + 1] | blue[1];
}

void shade_rows(struct View* view, unsigned short* picture, int from, int to){
  struct ShadeRow r;
  struct Look* look = *shown;
  unsigned char* vista = look->vista ? (unsigned char*)look + look->vista : nothing;
  int vista_rows = look->vista ? VISTA_H : 1;
  /* The grid's values stand for the centres of blocks, 2 cells in. Runs begin
   * there: up to 3 pixels left of the screen. */
  int gx = view->x - 2 - (light->x << BLOCK_SHIFT);
  int out = gx & 3;
  int col = gx >> 2;
  r.tones = tones;
  r.far_tones = look->vista_tone;
  r.table = shade_table;
  r.base = shade_base;
  r.far_at = view->far_x - out;
  for (int y = from; y < to; y++){
    int wy = view->y + y;
    int gy = wy - 2 - (light->y << BLOCK_SHIFT);
    int at = (wy << WORLD_SHIFT) + view->x - out;
    r.fy = gy & 3;
    r.top = light_tone + (gy >> 2) * GRID_W + col;
    r.low = r.top + GRID_W;
    r.slants = light_slant + ((gy + 2) >> 2) * GRID_W + col;
    r.cell = world_cells + at;
    r.wall = world_wall + at;
    r.wet = r.wall + waver[(wy + (view->frame >> 2)) & 31];
    r.beyond = vista + ((view->far_y + y) % vista_rows) * VISTA_W;
    r.noise = shade_noise_row(view->frame, y) - out;
    r.out = picture + y * PICTURE_W + PICTURE_X - out;
    r.runs = (SCREEN_W + out + 3) >> 2;
    shade_run(&r);
  }
}
