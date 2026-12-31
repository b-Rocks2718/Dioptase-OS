/* The renderer's tables: views (the projection of a picture: its bands, the ray
 * table that takes the place of dividing, and how the fan becomes the picture), the
 * colours of light, fog and sky. They lie in shared memory and are written by the
 * game process alone.
 *
 * What may be written while others draw: of the two views the one that is not in
 * use; shade, fog and sky at any time, for every entry is one store of 16 bits, so
 * that a reader gets the old or the new value, and the two are a shade apart.
 *
 * Views, ray table and bands follow the first GEODE. */
#include "geo.h"
#include "plat.h"

struct View* g_view;
static struct View* views[2];
unsigned short* g_shades[2];
unsigned short* g_fogs[2];
unsigned short* g_shade;
unsigned short* g_fog;
unsigned short* g_sky_pix;

static void build_view(struct View* v, int eye_y, int pitch);

int tables_init(void){
  views[0] = (struct View*)plat_shared_pages(sizeof(struct View));
  views[1] = (struct View*)plat_shared_pages(sizeof(struct View));
  g_view = views[0];
  for (int i = 0; i < 2; ++i){
    g_shades[i] = (unsigned short*)plat_shared_pages(SHADE_BYTES);
    g_fogs[i] = (unsigned short*)plat_shared_pages(FOG_LEVELS * 8192);
    if (!g_shades[i] || !g_fogs[i]) return -1;
  }
  g_shade = g_shades[0];
  g_fog = g_fogs[0];
  g_sky_pix = views[0] ? views[0]->sky : NULL;
  if (!views[0] || !views[1] || !g_sky_pix) return -1;
  build_view(views[0], 0, 0);
  build_view(views[1], 0, 0);
  views[0]->built = 0;
  views[1]->built = 0;
  return 0;
}

/* ---- views ----
 *
 * Every pixel of row r has the forward part f2[r] / 2 and the upward part u2[r] / 2
 * (kept doubled, for a row's middle is half a pixel off a whole number), both linear
 * in r:
 *   f2 = FOCAL2 * cos(pitch) - y2 * sin(pitch)
 *   u2 = FOCAL2 * sin(pitch) + y2 * cos(pitch),   y2 = VIEW_H - 1 - 2r.
 * Their ratio is the row's slope. The divisions here are of values up to 2^25 and
 * want 16.16 quotients, so both operands drop their low RATIO_DROP bits first; what
 * remains is finer than a tenth of a pixel anywhere in the view. */
#define RATIO_DROP 10

/* The forward parts of a band's rows are within this ratio of one another, so that
 * a row of the picture takes between 0.75 and 1.5 columns of the fan for a pixel;
 * FAN_COLS is 320 times the larger figure. */
#define BAND_SPREAD 2

/* How far the evenly stepped slopes of a wall's segment may stray from the rows'
 * own: 1/512, as a slope << TAU_SHIFT. A slope is height per distance, as is a
 * row's share of the picture, so this is a third of a row at any distance. */
#define SEG_TOLERANCE 1048576

/* The slowest a row's ray may climb: a block in 320. Rows within a hair of the
 * horizon are taken to be this steep, which keeps their entries in the ray table
 * inside 32 bits: 127 blocks' worth of them are less than 2^32. */
#define SLOPE_MAX_DIST 20971520

static int row_f2[VIEW_H];
static int row_u2[VIEW_H];
static unsigned view_slope[VIEW_H];  /* the distance a row's ray covers per block of height */
static unsigned view_first[VIEW_H];  /* and to the first level between blocks that it meets */

/* a / b in 16.16 for 0 <= a < 2^26 and b > 0. */
static unsigned ratio(int a, int b){
  unsigned low = (unsigned)b >> RATIO_DROP;
  return (((unsigned)a >> RATIO_DROP) << FIX_SHIFT) / (low == 0 ? 1 : low);
}

/* Add the piece of work for `chunk` of a band whose rows start, or looking up end,
 * with the pair of rows of r. */
static void add_item(struct View* v, int band, int chunk, int r, int down){
  if (v->item_count >= ITEMS_MAX) return;
  struct Item* item = &v->item[v->item_count];
  v->item_count += 1;
  item->band = (unsigned char)band;
  item->chunk = (unsigned char)chunk;
  item->row0 = (unsigned char)(down ? r & ~1 : v->band[band].row0);
  item->row1 = (unsigned char)(down ? v->band[band].row1 : (r | 1) + 1);
}

/* Lay out rows [row0, row1) as band `index`, and its pieces of work. Looking down
 * its top row has the largest forward part and the bottom row needs the most columns
 * of the fan; looking up it is the other way round. */
static void build_band(struct View* v, int index, int row0, int row1, int down){
  struct Band* band = &v->band[index];
  int far_row = down ? row0 : row1 - 1;
  int steep_row = down ? row1 - 1 : row0;
  int middle = (row_f2[far_row] + row_f2[steep_row]) / 2;    /* 320 * forward */
  int forward = middle / FOCAL2;
  int inverse = fx_recip(forward);
  band->row0 = row0;
  band->row1 = row1;
  band->forward = forward;
  band->depth_scale = (unsigned)forward << 15;

  /* The fan is as wide as the steepest row needs: its outermost pixels are 159.5
   * pixels from the middle, times its columns for a pixel. */
  unsigned widest = ratio(middle, row_f2[steep_row]);
  int half = (int)((319 * widest) >> (FIX_SHIFT + 1)) + 1;
  int cols = (2 * half + 7) & ~7;
  if (cols > FAN_COLS) cols = FAN_COLS;
  band->cols = cols;
  /* The most columns for a pixel that stay inside those. */
  unsigned most = (((unsigned)(cols / 2) << (FIX_SHIFT + 1)) - 1) / 319;

  int eye_frac = v->eye_y & FIX_MASK;
  for (int r = row0; r < row1; ++r){
    unsigned step = ratio(middle, row_f2[r]);
    if (step > most) step = most;
    v->row_band[r] = (unsigned char)index;
    v->warp_step[r] = step;
    v->warp_start[r] = ((unsigned)(cols / 2) << FIX_SHIFT) - ((319 * step) >> 1);
    int up = row_u2[r];
    int rise = up < 0 ? -up : up;
    /* Forward distance per block of height, then in the band's units. */
    unsigned run = ratio(row_f2[r], rise);
    if (run > 2 * SLOPE_MAX_DIST) run = 2 * SLOPE_MAX_DIST;
    unsigned slope = (unsigned)fx_mul((int)run, inverse);
    if (slope > SLOPE_MAX_DIST) slope = SLOPE_MAX_DIST;
    view_slope[r] = slope;
    view_first[r] = (unsigned)fx_mul(r >= v->split ? eye_frac : FIX_ONE - eye_frac, (int)slope);
    int tau = fx_mul((int)ratio(rise, row_f2[r]), forward) << (TAU_SHIFT - FIX_SHIFT);
    v->tau[r] = up < 0 ? -tau : tau;
  }

  /* The walls' segments from the bottom row up, each as long as its evenly stepped
   * slopes stay within SEG_TOLERANCE of the rows' own. Slopes curve one way across a
   * band, so the middle is where the two differ most; the quarters are looked at in
   * case rounding puts the worst a little beside it. */
  for (int bottom = row1 - 1; bottom >= row0; ){
    int top = row0;
    int step = 0;
    for (;;){
      int span = bottom - top;
      step = span > 0 ? (v->tau[top] - v->tau[bottom]) / span : 0;
      int worst = 0;
      for (int quarter = 1; quarter <= 3; ++quarter){
        int up = span * quarter / 4;
        int error = fx_abs(v->tau[bottom - up] - (v->tau[bottom] + up * step));
        if (error > worst) worst = error;
      }
      if (worst <= SEG_TOLERANCE || span == 0) break;
      top = bottom - span / 2;
    }
    for (int r = top; r <= bottom; ++r){
      v->seg_bot[r] = (unsigned char)bottom;
      v->seg_top[r] = (unsigned char)top;
    }
    v->tau_step[bottom] = step;
    bottom = top - 1;
  }

  /* Pieces: a chunk's rows are those whose pixels reach it. The columns that a row
   * takes only get more towards the steep end, so walking the rows that way each
   * chunk joins at some row and stays. */
  int low_chunk = 0;
  int high_chunk = -1;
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

/* dst = src + add, word by word. */
static void add_words(unsigned* dst, unsigned* src, unsigned* add, int words){
  for (int i = 0; i < words; ++i) dst[i] = src[i] + add[i];
}

/* Fill the ray table: a row's entries are linear in the height, so the rows of one
 * height are those of its neighbour plus the rows' slopes. */
static void build_rays(struct View* v){
  unsigned* table = v->ray;
  int eye_block = v->eye_y >> FIX_SHIFT;
  int split = v->split;
  int descending = VIEW_H - split;
  if (descending > 0){
    int h = RAY_HEIGHTS - 1;
    for (; h > eye_block && h >= 0; --h) fill_words(&table[(h << RAY_ROWS_SHIFT) + split], 0, (unsigned)descending);
    if (h >= 0){
      /* The highest level they reach; `above` is not 0 only with the eye over the
       * top of the table. */
      unsigned above = (unsigned)(eye_block - h);
      unsigned* row = &table[(h << RAY_ROWS_SHIFT) + split];
      for (int i = 0; i < descending; ++i) row[i] = view_first[split + i] + above * view_slope[split + i];
      for (h -= 1; h >= 0; --h){
        add_words(&table[(h << RAY_ROWS_SHIFT) + split], &table[((h + 1) << RAY_ROWS_SHIFT) + split], &view_slope[split], descending);
      }
    }
  }
  if (split > 0){
    int h = 0;
    for (; h <= eye_block && h < RAY_HEIGHTS; ++h) fill_words(&table[h << RAY_ROWS_SHIFT], 0, (unsigned)split);
    if (h < RAY_HEIGHTS){
      unsigned below = (unsigned)(h - eye_block - 1);    /* not 0 only with the eye under the world */
      unsigned* row = &table[h << RAY_ROWS_SHIFT];
      for (int i = 0; i < split; ++i) row[i] = view_first[i] + below * view_slope[i];
      for (h += 1; h < RAY_HEIGHTS; ++h) add_words(&table[h << RAY_ROWS_SHIFT], &table[(h - 1) << RAY_ROWS_SHIFT], view_slope, split);
    }
  }
}

/* Fill a view for a height of the eye and a tilt. */
static void build_view(struct View* v, int eye_y, int pitch){
  int sin_pitch = g_sin[pitch & ANGLE_MASK];
  int cos_pitch = g_sin[(pitch & ANGLE_MASK) + ANGLE_QUARTER];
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
    /* The sky's gradient follows the slope, a step for 1 / FOCAL of it: 128 and
     * more above the horizon, 127 and less below. */
    int up = row_u2[r];
    int step = (int)((ratio(up < 0 ? -up : up, row_f2[r]) * FOCAL + 49152) >> FIX_SHIFT);
    if (step > 127) step = 127;
    v->sky_step[r] = (unsigned char)(up < 0 ? 127 - step : 128 + step);
  }

  /* Bands, from the rows with the largest forward part: the top when looking down,
   * the bottom when looking up. Rows are taken in pairs. */
  int down = sin_pitch < 0;
  int taken = 0;
  v->band_count = 0;
  v->item_count = 0;
  while (taken < VIEW_H){
    int far_row = down ? taken : VIEW_H - 1 - taken;
    int least = row_f2[far_row] / BAND_SPREAD;
    int rows = 2;
    while (taken + rows < VIEW_H){
      int next = down ? taken + rows + 1 : VIEW_H - 1 - (taken + rows + 1);
      if (row_f2[next] < least) break;
      rows += 2;
    }
    if (v->band_count == BANDS_MAX - 1) rows = VIEW_H - taken;
    int row0 = down ? taken : VIEW_H - taken - rows;
    build_band(v, v->band_count, row0, row0 + rows, down);
    v->band_count += 1;
    taken += rows;
  }
  build_rays(v);
  v->built = 1;
}

struct View* tables_view(int eye_y, int pitch){
  pitch = fx_clamp(pitch, -PITCH_MAX, PITCH_MAX);
  int current = g_view == views[1];
  /* The one in use first: with the same view in both, it must not change over. */
  struct View* v = views[current];
  if (v->built && v->eye_y == eye_y && v->pitch == pitch) return v;
  v = views[1 - current];
  if (!(v->built && v->eye_y == eye_y && v->pitch == pitch)) build_view(v, eye_y, pitch);
  return v;
}

/* ---- the colours of light ---- */

/* The hue of the player's lamp. */
#define LAMP_HUE HUE_WARM

/* For one colour of light, `light` (256 for full), what each of the sixteen steps of
 * a channel of a picture becomes on the screen. */
static void channel(unsigned char* out, int light){
  for (int c = 0; c < 16; ++c) out[c] = (unsigned char)fx_min((c * light + 128) >> 8, 15);
}

void tables_shade(int from, int to, int how){
  int shining = how & 1;
  int lift = how >> 1;
  static unsigned char red[16];
  static unsigned char green[16];
  static unsigned char blue[16];
  for (int all = from; all < to; ++all){
    int slot = all % SHADE_SLOTS;
    int mix = slot / HUES;
    int* hue = &g_lighting->hue[(slot % HUES) * 3];
    int* lamp = &g_lighting->hue[LAMP_HUE * 3];
    int r = (hue[0] * (3 - mix) + lamp[0] * mix) / 3;
    int g = (hue[1] * (3 - mix) + lamp[1] * mix) / 3;
    int b = (hue[2] * (3 - mix) + lamp[2] * mix) / 3;
    if (all >= SHADE_SLOTS){
      /* Water takes the red first, and less of what comes from close by: one sees what one is
       * about to touch. */
      r = r * (5 + mix * 4) >> 4;
      g = g * (11 + mix * 5) >> 4;
      b = fx_min(b * (17 + mix * 5) >> 4, 333);
    }
    for (int level = 0; level < SHADE_LEVELS; ++level){
      unsigned short* row = g_shades[all >= SHADE_SLOTS] + (slot * SHADE_LEVELS + level) * 256;
      /* The darker, the more it is lifted: full light stays what it is. */
      int bright = level * 8 + 6 + (SHADE_LEVELS - 1 - level) * lift / 3;
      channel(red, r * bright >> 8);
      channel(green, g * bright >> 8);
      channel(blue, b * bright >> 8);
      for (int i = 0; i < 256; ++i){
        int kind = g_kind[i];
        if (shining && kind == 0) continue;
        int c = g_palette[i];
        int cr = c & 15;
        int cg = (c >> 4) & 15;
        int cb = (c >> 8) & 15;
        int out_r = red[cr];
        int out_g = green[cg];
        int out_b = blue[cb];
        if (kind){
          int own = kind == 1 ? 256 : g_lighting->crystal[kind - 2];
          out_r = fx_max(out_r, (cr * own + 128) >> 8);
          out_g = fx_max(out_g, (cg * own + 128) >> 8);
          out_b = fx_max(out_b, (cb * own + 128) >> 8);
        }
        row[i] = (unsigned short)(out_r | out_g << 4 | out_b << 8);
      }
      row[0] = SKY_BIT;
    }
  }
  /* The distant palette uses the first HUES slots only (air without
   * the player's lamp). Refresh it after the last of those slots. */
  if (shining && from < HUES && to >= HUES) light_crystals();
}

/* ---- air: fog and sky ---- */

/* 0xRRGGBB at the bottom, level with the eye, and at the top. */
static int air_below;
static int air_level;
static int air_above;
static int air_water;
static int air_sea;                  /* the height of the sea beyond the world, 0 for none */
static int air_deep;                 /* and its colour */
static int air_glow = -1;            /* the sky over the horizon, where that is not air_level */

/* Between two colours 0xRRGGBB: t = 0 gives a, 256 gives b. */
static int mix_rgb(int a, int b, int t){
  int r = ((a >> 16) & 255) + ((((b >> 16) & 255) - ((a >> 16) & 255)) * t >> 8);
  int g = ((a >> 8) & 255) + ((((b >> 8) & 255) - ((a >> 8) & 255)) * t >> 8);
  int l = (a & 255) + (((b & 255) - (a & 255)) * t >> 8);
  return r << 16 | g << 8 | l;
}

void tables_air(int below, int level, int above, int water){
  air_water = water;
  air_below = below;
  air_level = level;
  air_above = above;
}

void tables_sea(int height, int colour){
  air_sea = height;
  air_deep = colour;
}

static int air_full = STORY_FOG_FULL;
static int air_reach = SAND_SEES;    /* so many blocks away nothing is left but the fog */
void tables_fog_full(int eighths, int blocks){
  air_full = eighths;
  air_reach = blocks;
}

void tables_glow(int colour){ air_glow = colour; }

/* 0xRRGGBB as one pixel, rounded as the fog's tables do. */
static int pixel_of(int rgb){
  return (((rgb >> 16 & 255) + 8) / 17) | (((rgb >> 8 & 255) + 8) / 17) << 4 | (((rgb & 255) + 8) / 17) << 8;
}

/* The land beyond the last blocks (far.h). Right behind them it has the colour of the fog, and
 * the farther it is the more that of the sky: of a plain below the eye each row is farther away
 * than the one under it. The two layers behind are paler, and in their valleys lies mist. */
#define PLAIN 52                     /* blocks: the height of most of the land */
static void haze_rows(struct View* v){
  v->sky_only = g_lighting->under || air_glow < 0;
  if (v->sky_only) return;
  int far = mix_rgb(air_level, air_glow, 90);
  int over = fx_max((v->eye_y >> FIX_SHIFT) - PLAIN, 5) * FOCAL;
  for (int r = 0; r < VIEW_H; ++r){
    int down = 127 - v->sky_step[r];
    /* `down` rows under the horizon a plain is over / down blocks away. */
    int near = down <= 0 ? 0 : down * 256 * air_reach / over;
    int rgb = down <= 0 ? air_level : mix_rgb(far, air_level, fx_min(near, 256));
    /* Between two colours that the screen has every second pixel takes the other one. */
    int off = down <= 0 || near >= 256 ? 0 : 0x040404;
    v->haze[r] = (unsigned short)pixel_of(rgb + off);
    v->haze_too[r] = (unsigned short)pixel_of(rgb - (off & (rgb >> 1 & 0x040404 | rgb >> 2 & 0x040404 | rgb >> 3 & 0x040404 | rgb >> 4 & 0x040404 | rgb >> 5 & 0x040404)));
  }
  for (int k = 0; k < RIDGE_STEPS; ++k){
    v->ridge[k] = (unsigned short)pixel_of(mix_rgb(air_level, air_glow, 64 + k * 9));
    v->ridge[RIDGE_STEPS + k] = (unsigned short)pixel_of(mix_rgb(air_level, air_glow, 138 + k * 9));
  }
}

/* How much of the air there is over something so many eighths of a fog level away, 0..256.
 * By the open sea the air is clearer: a coast across the bay keeps its colours. */
static int clear_air(int eighths){
  return eighths * (3 * 8 * FOG_LEVELS + 7 * eighths) / (10 * 8 * FOG_LEVELS) * 32 / FOG_LEVELS;
}

/* What is seen of the sea beyond the world where a ray goes down by so many blocks in FOCAL
 * blocks: as far away as it lies, it has faded into the air like everything else, but
 * never quite, so that there is a line between sea and sky. */
#define SEA_FADES 190                /* of 256 */
static int sea_at(int eye_y, int down){
  int high = fx_max((eye_y >> 8) - (air_sea << 8), 256);       /* the eye over it, 24.8 */
  int far = down ? high * FOCAL / down : 1 << 24;
  /* A level of the fog tables is 1 << AIR_FOG_SHIFT of distance; here in eighths of one. */
  int fog = fx_clamp((far - (AIR_TEX_DIST >> 8)) >> (AIR_FOG_SHIFT - 8 - 3), 0, FOG_LEVELS * 8);
  return mix_rgb(air_deep, air_level, fx_min(clear_air(fog), SEA_FADES));
}

void tables_fog(int from, int to){
  for (int all = from; all < to; ++all){
    int level = all % FOG_LEVELS;
    int air = all >= FOG_LEVELS ? air_water : air_level;
    int r = (air >> 16) & 255;
    int g = (air >> 8) & 255;
    int b = air & 255;
    static unsigned char red[16];
    static unsigned char green[16];
    static unsigned char blue[16];
    /* Level 0 is clear, the last one nearly all air. */
    int t = air_sea && all < FOG_LEVELS ? clear_air(level * 8) : all < FOG_LEVELS ? fx_min(level * 2048 / air_full, 256) : level * 256 / FOG_LEVELS;
    for (int c = 0; c < 16; ++c){
      red[c] = (unsigned char)((c * 17 * (256 - t) + r * t + 2176) / 4352);
      green[c] = (unsigned char)((c * 17 * (256 - t) + g * t + 2176) / 4352);
      blue[c] = (unsigned char)((c * 17 * (256 - t) + b * t + 2176) / 4352);
    }
    unsigned short* out = g_fogs[all >= FOG_LEVELS] + level * 4096;
    for (int c = 0; c < 4096; ++c) out[c] = (unsigned short)(red[c & 15] | green[(c >> 4) & 15] << 4 | blue[c >> 8] << 8);
  }
}

void tables_sky(struct View* v){
  int low = air_glow < 0 || g_lighting->under ? air_level : air_glow;
  haze_rows(v);
  static unsigned char dither[8] = {1, 9, 5, 13, 11, 3, 15, 7};
  v->sea = g_lighting->under || v->eye_y <= air_sea << FIX_SHIFT ? 0 : air_sea;
  for (int r = 0; r < VIEW_H; ++r){
    int step = v->sky_step[r];
    int rgb;
    if (g_lighting->under) rgb = air_water;
    else if (step >= 128) rgb = mix_rgb(low, air_above, (step - 128) * 2);
    else if (air_sea) rgb = sea_at(v->eye_y, -(v->tau[r] >> (TAU_SHIFT - FIX_SHIFT)) * FOCAL >> FIX_SHIFT);
    else rgb = mix_rgb(air_level, air_below, (127 - step) * 2);
    for (int i = 0; i < 4; ++i){
      /* Up or down to four bits by the threshold of this place. */
      int t = dither[(r & 1) * 4 + i];
      int red = fx_min((((rgb >> 16) & 255) + t) >> 4, 15);
      int green = fx_min((((rgb >> 8) & 255) + t) >> 4, 15);
      int blue = fx_min(((rgb & 255) + t) >> 4, 15);
      v->sky[r * 4 + i] = (unsigned short)(red | green << 4 | blue << 8);
    }
  }
}
