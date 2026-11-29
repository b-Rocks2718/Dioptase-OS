#include "geode.h"
#include "plat.h"

/*
 * Lookup tables for the renderer: the views (the projection of a frame: its
 * bands, the ray-distance table that replaces perspective division, and how
 * the fan maps to the screen), the shade rows that turn a palette index and
 * a light level into a pixel, the fogged flat colors of distant faces, and
 * the sky gradient. All of them live in memory shared with the render
 * workers (plat_shared_alloc) and are written only by the game process.
 *
 * When they may be written while workers render (parallel.c):
 *   - there are two views, and only the one not in use is written;
 *   - the sky gradient is written between frames only;
 *   - the shade rows, flat colors, and light map follow the time of day in
 *     small steps (tables_step_time) and may be written at any time. Every
 *     entry is one aligned store of 16 bits or fewer, so a reader gets an
 *     old or a new value, never a torn one, and the two differ by a shade
 *     too small to see: a frame drawn across a step mixes them just as the
 *     frames of a pass already do.
 */

struct View* g_view;
static struct View* views[2];
unsigned short* g_shade;
unsigned char* g_lightmap;
unsigned short* g_flat;
unsigned short* g_sky_pix;
int g_daylight;

/* Sky colors for the time of day last set, 0xRRGGBB. */
static int sky_zenith;
static int sky_low;

/* The sky gradient reaches the zenith color SKY_STEPS - 1 steps up: a step
 * is a view row at the horizon of a level view. */
#define SKY_STEPS 161

/* Brightness of a light level 0..15 as 0..256: each step down keeps 80%. */
static short level_brightness[16] = {
  9, 11, 14, 18, 22, 27, 34, 43, 54, 67, 84, 105, 131, 164, 205, 256
};

/* How much of the light each face orientation reflects, 0..256. Distinct
 * values per orientation are what make block edges readable. */
static short face_brightness[FACE_COUNT] = {256, 204, 160, 128};

static void build_view(struct View* v, int eye_y, int pitch);

int tables_init(void){
  views[0] = (struct View*)plat_shared_pages(sizeof(struct View));
  views[1] = (struct View*)plat_shared_pages(sizeof(struct View));
  g_view = views[0];
  g_shade = (unsigned short*)plat_shared_alloc(2 * SHADE_LEVELS * SHADE_ROW_BYTES);
  g_flat = (unsigned short*)plat_shared_alloc(FOG_LEVELS * 2 * SHADE_LEVELS * FLAT_ROW_SHORTS * 2);
  g_lightmap = (unsigned char*)plat_shared_alloc(1024);
  g_sky_pix = (unsigned short*)plat_shared_alloc(VIEW_H * 8);
  if (views[0] == NULL || views[1] == NULL || g_shade == NULL || g_flat == NULL || g_lightmap == NULL || g_sky_pix == NULL){
    return -1;
  }
  /* Shared memory is a file's pages, each read in when first touched:
   * building a view in each buffer does that now, not in the first frames. */
  build_view(views[0], 0, 0);
  build_view(views[1], 0, 0);
  views[0]->built = 0;
  views[1]->built = 0;
  return 0;
}

#ifdef GEODE_HOST
/* gfx.s provides these on Dioptase. */
void add_words(unsigned* dst, unsigned* src, unsigned* add, unsigned words){
  for (unsigned i = 0; i < words; ++i) dst[i] = src[i] + add[i];
}
void fill_words(unsigned* dst, unsigned value, unsigned words){
  for (unsigned i = 0; i < words; ++i) dst[i] = value;
}
#endif

/* ---- Views ----
 *
 * build_view works in the camera's upright frame (geode.h, "View"). Every
 * pixel of view row r has the forward component f2[r] / 2 and the upward
 * component u2[r] / 2 (kept doubled, because a row's middle is half a pixel
 * off a whole number), both linear in r:
 *   f2 = FOCAL2 * cos(pitch) - y2 * sin(pitch)
 *   u2 = FOCAL2 * sin(pitch) + y2 * cos(pitch),   y2 = VIEW_H - 1 - 2r.
 * Their ratio is the row's slope per unit of forward distance. Divisions
 * here are of values up to 2^25 and want 16.16 quotients, so both operands
 * drop their low RATIO_DROP bits first; the eleven or more that remain are
 * finer than a tenth of a pixel anywhere in the view.
 */
#define RATIO_DROP 10

/* Rows of a band have forward components within this ratio of each other
 * (BAND_SPREAD_NUM / BAND_SPREAD_DEN), so with the band's F in the middle a
 * view row samples the fan at between 0.75 and 1.5 columns a pixel, and
 * FAN_COLS is 320 times the larger figure. A smaller spread keeps the
 * sampling nearer one column a pixel, but means more bands, and every band
 * is another march over the same ground. This one was chosen by eye and by
 * the clock: at 1.6 a view tilted 25 to 50 degrees took a twentieth to a
 * tenth longer to draw, and neither a side-by-side look nor the host
 * harness's `truth` check (the same for spreads from 1.2 to 2) told the
 * pictures apart. BANDS_MAX must cover the steepest pitch, where the
 * forward components span a ratio of about 12: four bands of this spread.
 * A pitch of up to 27 degrees either way is one band. */
#define BAND_SPREAD_NUM 20
#define BAND_SPREAD_DEN 10

/* How far a wall segment's evenly stepped slopes may stray from the rows'
 * own (struct View), as a slope << TAU_SHIFT: 1 / 512. A slope is height
 * per unit of distance, as is a view row's share of the picture (1 / FOCAL
 * at the view's middle), so whatever the distance, this puts a wall's
 * texels at most a third of a row from where they belong. */
#define SEG_TOLERANCE 1048576

/* The slowest a row's ray may climb: 1 / SLOPE_MAX_DIST blocks per unit of
 * its parameter. A row within a hair of the horizon is treated as this
 * steep, so that its ray-table entries (up to 63 blocks' worth) stay well
 * inside 32 bits. Level, the rows nearest the horizon are exactly this. */
#define SLOPE_MAX_DIST 20971520     /* 320 blocks, 16.16 */

/* Per view row of the view being built. */
static int row_f2[VIEW_H];
static int row_u2[VIEW_H];
static unsigned view_slope[VIEW_H]; /* the parameter a row's ray covers per block of height */
static unsigned view_first[VIEW_H]; /* and to the first block boundary it meets */

/* a / b as 16.16 for 0 <= a < 2^26 and b > 0 (see RATIO_DROP). */
static unsigned ratio(int a, int b){
  unsigned low = (unsigned)b >> RATIO_DROP;
  return (((unsigned)a >> RATIO_DROP) << FIX_SHIFT) / (low == 0 ? 1 : low);
}

/* Append the item for `chunk` of band `band` of `v`, whose rows start (or,
 * looking up, end) with row r's pair. */
static void add_item(struct View* v, int band, int chunk, int r, int down){
  if (v->item_count >= ITEMS_MAX) return;
  struct Item* item = &v->item[v->item_count];
  v->item_count += 1;
  item->band = (unsigned char)band;
  item->chunk = (unsigned char)chunk;
  /* Whole pairs of rows: a pair is one word of a fan column. */
  item->row0 = (unsigned char)(down ? r & ~1 : v->band[band].row0);
  item->row1 = (unsigned char)(down ? v->band[band].row1 : (r | 1) + 1);
}

/* Lay out the rows of band `index` of `v`, rows [row0, row1), and append
 * its items. `down` says the camera looks down: the band's top row is then
 * the one with the largest forward component, and its bottom row needs the
 * most fan columns; looking up it is the other way round. */
static void build_band(struct View* v, int index, int row0, int row1, int down){
  struct Band* band = &v->band[index];
  int far_row = down ? row0 : row1 - 1;
  int steep_row = down ? row1 - 1 : row0;
  /* 320 F: the middle of the band's forward components. */
  int middle = (row_f2[far_row] + row_f2[steep_row]) / 2;
  int forward = middle / FOCAL2;
  int inverse = fx_recip(forward);
  band->row0 = row0;
  band->row1 = row1;
  band->forward = forward;
  band->max_dist = fx_mul(VIEW_DISTANCE, inverse);
  band->tex_dist = fx_mul(TEX_DISTANCE, inverse);
  band->near_scan = fx_mul(NEAR_SCAN, inverse);
  band->depth_scale = (unsigned)forward << 15;

  /* The fan is as wide as the steepest row needs: its outermost pixels are
   * 159.5 pixels from the middle, times its columns per pixel. */
  unsigned widest = ratio(middle, row_f2[steep_row]);
  int half = (int)((319 * widest) >> (FIX_SHIFT + 1)) + 1;
  int cols = (2 * half + 7) & ~7;
  if (cols > FAN_COLS) cols = FAN_COLS;
  band->cols = cols;
  /* The most columns per pixel that keeps every sample inside those. Only a
   * pitch past PITCH_MAX, or more bands than BANDS_MAX, asks for more. */
  unsigned most = (((unsigned)(cols / 2) << (FIX_SHIFT + 1)) - 1) / 319;

  int eye_frac = v->eye_y & FIX_MASK;
  for (int r = row0; r < row1; ++r){
    unsigned step = ratio(middle, row_f2[r]);
    if (step > most) step = most;
    v->warp_step[r] = step;
    v->warp_start[r] = ((unsigned)(cols / 2) << FIX_SHIFT) - ((319 * step) >> 1);

    int up = row_u2[r];
    int rise = up < 0 ? -up : up;
    /* Forward distance per block of height, then the band's parameter. */
    unsigned run = ratio(row_f2[r], rise);
    if (run > 2 * SLOPE_MAX_DIST) run = 2 * SLOPE_MAX_DIST;
    unsigned slope = (unsigned)fx_mul((int)run, inverse);
    if (slope > SLOPE_MAX_DIST) slope = SLOPE_MAX_DIST;
    view_slope[r] = slope;
    view_first[r] = (unsigned)fx_mul(r >= v->split ? eye_frac : FIX_ONE - eye_frac, (int)slope);
    /* Height per unit of the parameter, for the walls. */
    int tau = fx_mul((int)ratio(rise, row_f2[r]), forward) << (TAU_SHIFT - FIX_SHIFT);
    v->tau[r] = up < 0 ? -tau : tau;
  }

  /* The walls' segments, from the band's bottom row up: each as long as it
   * can be with its evenly stepped slopes within SEG_TOLERANCE of the rows'
   * own. The slopes curve one way across a band, so the middle of a
   * segment is where the two differ most; the quarters are looked at too,
   * in case rounding puts the worst a little off the middle. */
  for (int bottom = row1 - 1; bottom >= row0; ){
    int top = row0;
    int step = 0;
    for (;;){
      int span = bottom - top;
      step = span > 0 ? (v->tau[top] - v->tau[bottom]) / span : 0;
      int worst = 0;
      for (int quarter = 1; quarter <= 3; ++quarter){
        int up = span * quarter / 4;
        int error = v->tau[bottom - up] - (v->tau[bottom] + up * step);
        if (error < 0) error = -error;
        if (error > worst) worst = error;
      }
      if (worst <= SEG_TOLERANCE || span == 0) break;
      /* Too long: try the lower half. */
      top = bottom - span / 2;
    }
    for (int r = top; r <= bottom; ++r){
      v->seg_bot[r] = (unsigned char)bottom;
      v->seg_top[r] = (unsigned char)top;
    }
    v->tau_step[bottom] = step;
    bottom = top - 1;
  }

  /* Items: a chunk's rows are those whose samples reach it. The range of
   * fan columns a row samples only widens toward the steep end, so walking
   * the rows that way, each chunk joins at some row and stays. */
  int low_chunk = 0;
  int high_chunk = -1;              /* chunks [low_chunk, high_chunk] have joined */
  for (int i = 0; i < row1 - row0; ++i){
    int r = down ? row0 + i : row1 - 1 - i;
    int low = (int)(v->warp_start[r] >> FIX_SHIFT) >> 3;
    int high = (int)((v->warp_start[r] + 319 * v->warp_step[r]) >> FIX_SHIFT) >> 3;
    if (high_chunk < 0){
      for (int chunk = low; chunk <= high; ++chunk) add_item(v, index, chunk, r, down);
      low_chunk = low;
      high_chunk = high;
      continue;
    }
    for (int chunk = low; chunk < low_chunk; ++chunk) add_item(v, index, chunk, r, down);
    for (int chunk = high_chunk + 1; chunk <= high; ++chunk) add_item(v, index, chunk, r, down);
    if (low < low_chunk) low_chunk = low;
    if (high > high_chunk) high_chunk = high;
  }
}

/* Fill `v` for an eye height and pitch. */
static void build_view(struct View* v, int eye_y, int pitch){
  int sin_pitch = g_sin[pitch & ANGLE_MASK];
  int cos_pitch = g_sin[(pitch + ANGLE_QUARTER) & ANGLE_MASK];
  v->eye_y = eye_y;
  v->pitch = pitch;
  v->sin_pitch = sin_pitch;
  v->cos_pitch = cos_pitch;
  v->split = VIEW_H;
  for (int r = 0; r < VIEW_H; ++r){
    int y2 = VIEW_H - 1 - 2 * r;
    row_f2[r] = (FOCAL2 * cos_pitch - y2 * sin_pitch) << SIN_TO_FIX;
    row_u2[r] = (FOCAL2 * sin_pitch + y2 * cos_pitch) << SIN_TO_FIX;
    if (row_u2[r] <= 0 && v->split == VIEW_H) v->split = r;
    /* The sky's gradient follows the slope: a step is 1 / FOCAL of it. */
    int step = row_u2[r] <= 0 ? 0 : (int)((ratio(row_u2[r], row_f2[r]) * FOCAL + 49152) >> FIX_SHIFT);
    v->sky_step[r] = (unsigned char)(step > SKY_STEPS - 1 ? SKY_STEPS - 1 : step);
  }

  /* Bands, from the rows with the largest forward component: the top when
   * looking down, the bottom when looking up. Rows are taken in pairs. */
  int down = sin_pitch < 0;
  int taken = 0;                    /* rows in bands so far, from the far end */
  v->band_count = 0;
  v->item_count = 0;
  while (taken < VIEW_H){
    int far_row = down ? taken : VIEW_H - 1 - taken;
    int floor_f2 = row_f2[far_row] / BAND_SPREAD_NUM * BAND_SPREAD_DEN;
    int rows = 2;
    while (taken + rows < VIEW_H){
      /* The next pair's steeper row must still be within the spread. */
      int next = down ? taken + rows + 1 : VIEW_H - 1 - (taken + rows + 1);
      if (row_f2[next] < floor_f2) break;
      rows += 2;
    }
    /* The last band takes whatever is left (see build_band on its width). */
    if (v->band_count == BANDS_MAX - 1) rows = VIEW_H - taken;
    int row0 = down ? taken : VIEW_H - taken - rows;
    build_band(v, v->band_count, row0, row0 + rows, down);
    v->band_count += 1;
    taken += rows;
  }

  /* The ray table. A row's entries are linear in the height, so each
   * height's rows are the neighboring height's plus the rows' slopes: one
   * pass of adds over contiguous words per height. */
  unsigned* table = v->ray;
  int eye_block = eye_y >> FIX_SHIFT;
  int split = v->split;
  int descending = VIEW_H - split;
  if (descending > 0){
    /* Descending rows reach the heights at or below the eye's block. */
    int h = RAY_HEIGHTS - 1;
    for (; h > eye_block && h >= 0; --h) fill_words(&table[(h << RAY_ROWS_SHIFT) + split], 0, (unsigned)descending);
    if (h >= 0){
      /* The highest height they reach; `above` is nonzero only when the eye
       * is over the table's top height. */
      unsigned above = (unsigned)(eye_block - h);
      unsigned* row = &table[(h << RAY_ROWS_SHIFT) + split];
      for (int i = 0; i < descending; ++i) row[i] = view_first[split + i] + above * view_slope[split + i];
      for (h -= 1; h >= 0; --h){
        add_words(&table[(h << RAY_ROWS_SHIFT) + split], &table[((h + 1) << RAY_ROWS_SHIFT) + split],
                  &view_slope[split], (unsigned)descending);
      }
    }
  }
  if (split > 0){
    /* Ascending rows reach the heights above the eye's block. */
    int h = 0;
    for (; h <= eye_block && h < RAY_HEIGHTS; ++h) fill_words(&table[h << RAY_ROWS_SHIFT], 0, (unsigned)split);
    if (h < RAY_HEIGHTS){
      unsigned below = (unsigned)(h - eye_block - 1);   /* nonzero only when the eye is under height 0 */
      unsigned* row = &table[h << RAY_ROWS_SHIFT];
      for (int i = 0; i < split; ++i) row[i] = view_first[i] + below * view_slope[i];
      for (h += 1; h < RAY_HEIGHTS; ++h){
        add_words(&table[h << RAY_ROWS_SHIFT], &table[(h - 1) << RAY_ROWS_SHIFT], view_slope, (unsigned)split);
      }
    }
  }
  v->built = 1;
}

struct View* tables_build_view(int eye_y, int pitch){
  /* Past PITCH_MAX a row's rays would have no forward component to share. */
  if (pitch > PITCH_MAX) pitch = PITCH_MAX;
  if (pitch < -PITCH_MAX) pitch = -PITCH_MAX;
  int current = g_view == views[1];
  int spare = 1 - current;
  for (int b = 0; b < 2; ++b){
    /* The view in use first: with the same view in both, it must not flip. */
    struct View* v = views[b == 0 ? current : spare];
    if (v->built && v->eye_y == eye_y && v->pitch == pitch) return v;
  }
  build_view(views[spare], eye_y, pitch);
  return views[spare];
}

void tables_set_view(int eye_y, int pitch){
  g_view = tables_build_view(eye_y, pitch);
}

/* Blend two 0xRRGGBB colors: t = 0 gives a, 256 gives b. */
static int mix_rgb(int a, int b, int t){
  int r = ((a >> 16) & 255) + (((((b >> 16) & 255) - ((a >> 16) & 255)) * t) >> 8);
  int g = ((a >> 8) & 255) + (((((b >> 8) & 255) - ((a >> 8) & 255)) * t) >> 8);
  int bl = (a & 255) + ((((b & 255) - (a & 255)) * t) >> 8);
  return (r << 16) | (g << 8) | bl;
}

/* 0xRRGGBB -> the framebuffer's 0x0BGR with 4 bits per channel. */
static int to_pixel(int rgb){
  return ((rgb >> 20) & 15) | (((rgb >> 12) & 15) << 4) | (((rgb >> 4) & 15) << 8);
}

/* A 0x0BGR color with its channels scaled by r, g, b factors of 0..256, as
 * 0xRRGGBB (kept at 8 bits so fog blending does not round twice). */
static int lit_rgb(int color, int r, int g, int b){
  int cr = ((color & 15) * 17 * r) >> 8;
  int cg = (((color >> 4) & 15) * 17 * g) >> 8;
  int cb = (((color >> 8) & 15) * 17 * b) >> 8;
  return (cr << 16) | (cg << 8) | cb;
}

/* Keyframes of the day: time, daylight (0..256), sky-light tint, and the
 * zenith and horizon sky colors. The cycle is piecewise linear between them
 * and wraps from the last to the first. */
#define DAY_KEYS 8
struct DayKey {
  int time;
  int daylight;
  int tint;                         /* 0xRRGGBB multiplier of sky-lit faces */
  int zenith;
  int low;
};
static struct DayKey day_keys[DAY_KEYS] = {
  {0,     170, 0xFFC090, 0x35508F, 0xFF9A58},   /* sunrise */
  {1200,  256, 0xFFF4E0, 0x3A78E6, 0xB8D8FF},
  {6000,  256, 0xFFFFFF, 0x2F6FE0, 0xA8D0FF},   /* noon */
  {10800, 256, 0xFFF0D8, 0x3A78E6, 0xC0D8F8},
  {12000, 170, 0xFFB080, 0x2A3A7A, 0xFF8848},   /* sunset */
  /* Night stays bright enough to see by: with four bits a channel, anything
   * much darker than this is simply black. */
  {13200, 112, 0x90A8FF, 0x10184A, 0x384878},
  {18000, 100, 0x88A0FF, 0x0A1038, 0x283460},   /* midnight */
  {22800, 112, 0x90A8FF, 0x10184A, 0x384878},
};

/* The light of one moment of the day, worked out from the keyframes. */
struct DayLight {
  int daylight;                     /* 0..256 */
  int tint;                         /* 0xRRGGBB multiplier of sky-lit faces */
  int zenith;                       /* sky colors, 0xRRGGBB */
  int low;
};

/* Interpolate the light of `time_of_day` between its two keyframes. */
static void day_light(int time_of_day, struct DayLight* out){
  /* Find the keyframes around this time and how far between them it is. */
  int next = 0;
  while (next < DAY_KEYS && day_keys[next].time <= time_of_day) next += 1;
  struct DayKey* a = &day_keys[(next + DAY_KEYS - 1) % DAY_KEYS];
  struct DayKey* b = &day_keys[next % DAY_KEYS];
  int span = b->time - a->time;
  if (span <= 0) span += DAY_LENGTH;
  int into = time_of_day - a->time;
  if (into < 0) into += DAY_LENGTH;
  int t = (into * 256) / span;
  out->daylight = a->daylight + (((b->daylight - a->daylight) * t) >> 8);
  out->tint = mix_rgb(a->tint, b->tint, t);
  out->zenith = mix_rgb(a->zenith, b->zenith, t);
  out->low = mix_rgb(a->low, b->low, t);
}

/* Build shade rows [row0, row1) and their fogged flat colors for `light`.
 * Rows 0..SHADE_LEVELS-1 are sky-lit (tinted by the time of day), the next
 * SHADE_LEVELS are lit by glowing blocks (always warm). Row brightness rises
 * linearly. The flat colors repeat each row for every fog level, blended
 * toward the fog color, which is the sky's color at the horizon. */
static void build_rows(struct DayLight* light, int row0, int row1){
  int fog_r = (light->low >> 16) & 255;
  int fog_g = (light->low >> 8) & 255;
  int fog_b = light->low & 255;
  for (int row_index = row0; row_index < row1; ++row_index){
    int set = row_index / SHADE_LEVELS;
    int level = row_index % SHADE_LEVELS;
    int r = set == 0 ? (light->tint >> 16) & 255 : 256;
    int g = set == 0 ? (light->tint >> 8) & 255 : 232;
    int b = set == 0 ? light->tint & 255 : 184;
    int bright = (level + 1) * 8;
    int lr = (r * bright) >> 8;
    int lg = (g * bright) >> 8;
    int lb = (b * bright) >> 8;
    unsigned short* row = g_shade + row_index * 256;
    for (int c = 0; c < 256; ++c){
      row[c] = (unsigned short)to_pixel(lit_rgb(g_palette[c], lr, lg, lb));
    }
    for (int tex = 0; tex < TEX_COUNT; ++tex){
      int color = lit_rgb(g_tex_avg[tex], lr, lg, lb);
      int cr = (color >> 16) & 255;
      int cg = (color >> 8) & 255;
      int cb = color & 255;
      for (int fog = 0; fog < FOG_LEVELS; ++fog){
        /* Level 0 is clear; the last level is 7/9 fog. */
        int blend = (fog * 256) / (FOG_LEVELS + 1);
        int fr = cr + (((fog_r - cr) * blend) >> 8);
        int fg = cg + (((fog_g - cg) * blend) >> 8);
        int fb = cb + (((fog_b - cb) * blend) >> 8);
        g_flat[((fog * 2 * SHADE_LEVELS + row_index) * FLAT_ROW_SHORTS) + tex] =
          (unsigned short)((fr >> 4) | ((fg >> 4) << 4) | ((fb >> 4) << 8));
      }
    }
  }
}

/* Ordered-dither thresholds for a 4 x 2 patch of pixels, 0..15. */
static unsigned char dither[8] = {1, 9, 5, 13, 11, 3, 15, 7};

/* The sky gradient by steps above the horizon, for the two dither phases
 * (even and odd view rows): four pixels at
 *   sky_ramp[(phase * SKY_STEPS + step) * 4].
 * Private to the game process; tables_set_sky copies rows of it into
 * g_sky_pix. */
static unsigned short sky_ramp[1288];       /* 2 * SKY_STEPS * 4 */
static int ramp_built;
static int ramp_fresh;                      /* rebuilt since tables_set_sky last copied it */
static int sky_pitch;                       /* the pitch g_sky_pix was last set for */
static int sky_set;

/* Rebuild sky_ramp from the sky colors. */
static void build_sky_ramp(void){
  for (int above = 0; above < SKY_STEPS; ++above){
    int rgb = mix_rgb(sky_low, sky_zenith, (above * 256) / (SKY_STEPS - 1));
    int red = (rgb >> 16) & 255;
    int green = (rgb >> 8) & 255;
    int blue = rgb & 255;
    for (int i = 0; i < 8; ++i){
      /* Round each channel up or down to four bits against this position's
       * threshold; over a 4 x 2 patch the average keeps the lost bits. */
      int threshold = dither[i];
      int r4 = (red >> 4) + ((red & 15) > threshold && red < 240 ? 1 : 0);
      int g4 = (green >> 4) + ((green & 15) > threshold && green < 240 ? 1 : 0);
      int b4 = (blue >> 4) + ((blue & 15) > threshold && blue < 240 ? 1 : 0);
      sky_ramp[((i >> 2) * SKY_STEPS + above) * 4 + (i & 3)] = (unsigned short)(r4 | (g4 << 4) | (b4 << 8));
    }
  }
  ramp_built = 1;
  ramp_fresh = 1;
}

/* Switch the light map and the sky to `light`, once its rows are built. */
static void finish_light(struct DayLight* light){
  g_daylight = light->daylight;
  if (!ramp_built || light->zenith != sky_zenith || light->low != sky_low){
    sky_zenith = light->zenith;
    sky_low = light->low;
    build_sky_ramp();
  }
  for (int value = 0; value < 256; ++value){
    int sky = (level_brightness[LIGHT_SKY(value)] * g_daylight) >> 8;
    int block = level_brightness[LIGHT_BLOCK(value)];
    int set = block > sky ? 1 : 0;
    int bright = block > sky ? block : sky;
    for (int face = 0; face < FACE_COUNT; ++face){
      int level = ((bright * face_brightness[face]) >> 8) * (SHADE_LEVELS - 1) >> 8;
      g_lightmap[value * 4 + face] = (unsigned char)(set * SHADE_LEVELS + level);
    }
  }
}

/* A pass of tables_step_time in progress: the light it is building toward
 * and the next row to build (-1: no pass). */
static struct DayLight pass_light;
static int pass_row = -1;
#define PASS_ROWS_PER_STEP 4

void tables_set_time(int time_of_day){
  struct DayLight light;
  day_light(time_of_day, &light);
  build_rows(&light, 0, 2 * SHADE_LEVELS);
  finish_light(&light);
  /* Every row is now of this time. A pass that was under way was building
   * toward an older one: carried on later, it would put that light back. */
  pass_row = -1;
}

int tables_step_time(int time_of_day){
  if (pass_row < 0){
    day_light(time_of_day, &pass_light);
    pass_row = 0;
  }
  build_rows(&pass_light, pass_row, pass_row + PASS_ROWS_PER_STEP);
  pass_row += PASS_ROWS_PER_STEP;
  if (pass_row < 2 * SHADE_LEVELS) return 0;
  finish_light(&pass_light);
  pass_row = -1;
  return 1;
}

void tables_set_sky(struct View* view){
  if (sky_set && !ramp_fresh && view->pitch == sky_pitch) return;
  for (int r = 0; r < VIEW_H; ++r){
    unsigned short* src = &sky_ramp[((r & 1) * SKY_STEPS + view->sky_step[r]) * 4];
    unsigned short* dst = &g_sky_pix[r * 4];
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
  }
  sky_set = 1;
  ramp_fresh = 0;
  sky_pitch = view->pitch;
}
