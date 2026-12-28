/* The land as the rays see it (view.h): seven windows of 512 x 512 cells round the eye, the first with cells of
 * 25 cm, each following with cells twice as large. A word holds the height and the colour of a cell, already lit
 * by the sun and the sky of the hour, with shadows and with the small forms of what it is made of: ripples,
 * pebbles, cracks. So the rays have nothing to do but to look.
 *
 * The four fine windows are worked out from the map of the land, whose cells are 4 m: heights by a quadratic spline,
 * which has no edges, plus the grain of the cover. The coarse ones are averages of the map. When the eye moves on,
 * only the strips that come in at the edge are filled; when the land has changed, only the cells there.
 *
 * Shadows: for every cell of 8 m g_shade keeps the height below which a thing there stands in the shadow of
 * something nearer to the sun. One walk over the land away from the sun finds them all. */
#include "land.h"
#include "view.h"
#include "plat.h"
#include "stamp.h"
#include "water.h"
#include "finish.h"

unsigned g_paint[COVERS];

unsigned* g_window[LEVELS];
unsigned* g_floor;
unsigned char* g_side[4];
unsigned char* g_sided;
int* g_peak[LEVELS];

static unsigned short* half;         /* average heights of 2 x 2 cells: 1024 x 1024 */
static unsigned short* quarter;      /* of 4 x 4: 512 x 512 */
static unsigned short* wide;         /* of 16 x 16: 128 x 128, for what lies in a hollow */
static unsigned short* shade;        /* 1024 x 1024 */
unsigned* g_cracks;                  /* immutable 256-square plate texture */
static unsigned* grain;              /* for each kind four pictures, 256, 128, 64 and 32 cells wide: rise to the
                                        east, to the north, height, tone, a signed byte each */
#define GRAIN_WORDS 87040
/* A job owns a 16-square tile. There is one slot per physical tile, even
 * when a cut overlaps an incoming strip and a change of light. */
#define TILE 16
#define SIDE 32
#define TILES 1024
#define JOBS 7168
#define FINE 4                       /* levels made from single cells of the map */
#define CHANGES 2048
#define WALL_RISE 512                /* steeper than 63 degrees it is a wall (256: 45 degrees) */
/* The slow sweep of the shadows goes on by one patch a picture: so many rows away from the sun, a quarter or an eighth
 * of their width. All of the land takes 256 pictures, under pressure 512. */
#define SHADE_ROWS 16
#define SHADE_LANES 256
#define RELIGHT 7                     /* 1024 tiles per level in 147 pictures */

/* Signed tile coordinates stay small even beyond the positive map edge. */
struct Tile {
  short x;
  short y;
  int k;
};

/* Inclusive bounds in map cells. Production edits come from the game alone
 * between pictures. Overflow coalesces into the last rectangle. */
struct Change {
  int water;
  int x0;
  int y0;
  int x1;
  int y1;
};
#define SWEEP LEVELS                 /* in place of a level: a patch of the shadow sweep, x its first row, y its lane */

/* The parent publishes jobs and safe radii together. The rays of the same
 * picture run beside the jobs. So tiles that come in count as missing until the
 * next plan, and one that is painted anew shows either state for one picture. */
struct Plan {
  struct Tile jobs[JOBS];
  int count;
  int reach[LEVELS];
  int lanes;                         /* how wide the patch of the sweep is */
  struct Change near;                /* where the near shadows are cast in pieces: a patch with a lane below zero */
  int time;                          /* cloud drift, 60 beats a second */
  int sea;                           /* g_sea belongs to the parent after fork */
};
/* One is worked on while the parent writes the other. Each process has its own choice of them. */
static struct Plan* plans;
static struct Plan* plan;
/* The highest points of the windows, of all tiles that have been painted. Parent, between two orders. */
struct Survey {
  int high[FINE];                    /* 1/256 m */
  int sea[FINE];                     /* all of it is open sea of one height */
};
static struct Survey* survey;

/* Parent-private queue of missing tiles in a toroidal window. An origin is
 * moved only after the previous strips have drained. */
struct Window {
  int x;
  int y;
  int side;                          /* live square inside the physical torus */
  int active;
  int warming;
  /* A deque of physical slots. Recompute their current world positions
   * when removed so an old edit never writes back across a moving wrap. */
  int front;
  int waiting;
  unsigned short queue[TILES];
  unsigned char queued[TILES];
  int next;
  int end;
  int repaint;
  int left;
  struct Tile pending[TILES];
  unsigned marked[TILES];
  unsigned char cloud[TILES];        /* darkness at the last refresh */
  unsigned char lit[TILES];          /* light_now at that time */
  int behind;                        /* tiles in an old light have been left out, since they are not in view; */
  int everywhere;                    /* now it is their turn */
};
static struct Window* windows;
static unsigned serial;
static int swept, swept_lane;
static int light_changed;
/* The light goes on in steps: a number for each, and when the last one was. All tiles are painted anew for a step, those
 * before the eye first. While the sun moves there is none more often than so many plans. */
static unsigned char light_now;
static unsigned light_since;
#define LIGHT_STEP 16
#define RELIGHT_LEAST 3              /* tiles a window and plan while there are any in an old light */
#define PROBES 128                   /* slots of a window that a plan looks at for old light */
static int edit_pressure;            /* parent only, zero in a pinned view */
static int warming;                  /* a window has not even begun to serve */
static int relit;                    /* this plan begins a new step of the light */
/* Fine windows have the most new cells in a blade sweep. These grants
 * total 36 tiles at high load and double with headroom. */
static int grants[LEVELS] = {12, 8, 5, 4, 3, 2, 2};
static int lean_grants[LEVELS] = {3, 2, 2, 1, 1, 1, 1};
static int lean_side[LEVELS] = {10, 12, 16, 20, 24, 28, 32};
/* Metre-scale terrain is the near layer at racing speed. Keep enough
 * strip slots per level for 155 m/s diagonal motion, including a missed
 * refresh. Far and near use the same immutable job plan as normal. */
static int rush_side[LEVELS] = {0, 0, 12, 14, 16, 20, 32};
static int rush_strip[LEVELS] = {0, 0, 5, 4, 3, 2, 2};
static int shadow_dirty;
/* After a cut the windows begin this small, all but the horizon's, and grow a border at a time until they have their full
 * size again: together two fifths of the tiles, so that the first picture need not wait for the rest. */
static int cut_side[LEVELS] = {12, 14, 16, 18, 20, 22, 32};
#define GROWS 8                      /* tiles a picture for a window that has not its full size yet */
#define HIDDEN_TILES 96              /* a picture for all windows together, behind closed shutters */
#define NEAR_SHADOWS 560             /* cells of the map, 2.2 km: whose shadows are cast at once after a cut into another light */
#define NEAR_PIECES 4                /* and in so many pictures the near shadows of a new light, before the tiles */
static int hidden_left;              /* of those tiles, in this plan */
static int strange = 1;              /* the parent has never seen this land: all averages, all shadows */
static int resweep;                  /* pieces of those that are still to be cast: the windows wait for them */
static struct Change nearby;         /* and where */
static struct Hour shown;            /* the light of the last plan */

static struct Change* changes;
static int nchange;

#define MARGIN_CELLS 10              /* eight coarse cells plus both neighbours */
/* Across a fine row, samples of the vertically interpolated
 * spline are shared by many pixels. Reuse the knots throughout the row.
 * Four words per knot and five per output, as in terrain.s. */
struct Knot {
  int h;
  int rise;
  int level;
  int dark;
};
/* One sample of a row, from the spline to the light. The offsets are known to spline_row and light_row in terrain.s. */
struct Ground {
  int height;
  int east;
  int north;
  int water;
  int shade;
  int cover;                         /* what is to be lit, or NOT_LAND: somebody else has said how it looks */
  int tone;                          /* 256: as it is */
  int hollow;                        /* how much higher the land round it is */
  int ink;                           /* before light_row the noise that hides the steps between colours, then the colour */
};
#define NOT_LAND (-1)
#define ACROSS 18                    /* a tile and one cell on either side */

/* A three-row stencil is constant across the fine rows of a map
 * cell. The two halves of the cell use different adjacent water levels. */
struct Stencil {
  int south; int middle; int north;
  int low; int high;
};

/* All that a tile is painted with, in one page of its own (terrain.s), private to each hand: tables, light and the
 * scratch of a row. The maps, the grain and the windows need the other translations. */
struct Palette {
  /* The first fields lie where light_row looks for them. */
  unsigned char tilts[1024];         /* 256 / sqrt(1 + s * s), by s * s in 1/64 */
  unsigned char brights[260];        /* how bright light of that strength looks: the eye opens in the evening */
  /* The covers under the sun and under the sky, ready to be multiplied: red and blue, and green. */
  unsigned sun_red_blue[COVERS];
  unsigned sun_green[COVERS];
  unsigned sky_red_blue[COVERS];
  unsigned sky_green[COVERS];
  struct Finish covers[COVERS];      /* how they look on this front */
  int towards[3];                    /* the direction to the sun, 2.14 */
  int dark_from; int dark_by;        /* cloud shade along the row, */
  int heat_from; int heat_by;        /* the glow of lava, */
  int canopy;                        /* flat canopy light, or -1 in the close window, */
  int veins;                         /* damp subpixel contours in coarse levels, */
  int front;                         /* the biome, */
  int foothills;                     /* and from where on the Citadel's plain turns to sandstone */
  struct Hour light;
  int known;                         /* the light has been set */
  struct Knot knot[MARGIN_CELLS];
  struct Ground ground[TILE];
  struct Stencil stencil[MARGIN_CELLS];
  struct StampCell stamped[TILE];
  short rows[54];                    /* heights of a coarse tile: three rows of ACROSS */
  /* Cloud shade and the glow of lava at the corners of the tile, interpolated across all of it, coarse ones 256 m
   * wide. One pair of slopes serves a row. */
  int dark_sw; int dark_se; int dark_nw; int dark_ne;
  int heat_sw; int heat_se; int heat_nw; int heat_ne;
};
#ifdef HOST_BUILD
static struct Palette g_palette;
#else
extern struct Palette g_palette;
#endif
#define tilt g_palette.tilts
#define bright g_palette.brights
#define sun_rb g_palette.sun_red_blue
#define sun_g g_palette.sun_green
#define sky_rb g_palette.sky_red_blue
#define sky_g g_palette.sky_green
#define finish g_palette.covers
#define hour g_palette.light
#define to_sun g_palette.towards
#define knots g_palette.knot
#define line g_palette.ground
#define source g_palette.stencil
#define stamp g_palette.stamped
#define sw_dark g_palette.dark_sw
#define se_dark g_palette.dark_se
#define nw_dark g_palette.dark_nw
#define ne_dark g_palette.dark_ne
#define dark_start g_palette.dark_from
#define dark_step g_palette.dark_by
#define sw_heat g_palette.heat_sw
#define se_heat g_palette.heat_se
#define nw_heat g_palette.heat_nw
#define ne_heat g_palette.heat_ne
#define heat_start g_palette.heat_from
#define heat_step g_palette.heat_by
#define forest_light g_palette.canopy
#define vein_fade g_palette.veins
#define foothill g_palette.foothills

#define SMALL_AT(x, y, n) ((y) * (n) + (x))

#ifdef HOST_BUILD
/* Apply the same quadratic weights to height and the north derivative.
 * The east derivative uses the first differences of the height spline. */
static void spline_row(struct Knot* q, struct Ground* out, int sub){
  for (int i = 0; i < TILE; ++i){
    int g = ((2 * (i & ((1 << sub) - 1)) + 1) << 7) >> sub;
    int um = (256 - g) * (256 - g) >> 7, up = g * g >> 7, u0 = 1024 - um - up;
    struct Knot* b = q + (i >> sub) + 1;
    struct Knot* side = g < 128 ? b - 1 : b + 1;
    out[i].height = ((unsigned)um * b[-1].h + (unsigned)u0 * b->h + (unsigned)up * b[1].h) >> 16;
    out[i].east = ((g - 256) * b[-1].h + (256 - 2 * g) * b->h + g * b[1].h) >> 13;
    out[i].north = (um * b[-1].rise + u0 * b->rise + up * b[1].rise) >> 13;
    out[i].water = fx_max(b->level, side->level);
    out[i].shade = (3 * b->dark + side->dark) >> 2;
  }
}
#else
void spline_row(struct Knot* q, struct Ground* out, int sub);
/* Light the sixteen samples of a row, as lit() does one. */
void light_row(struct Ground* row, struct Palette* p);
unsigned tile_peak(unsigned* words, unsigned* changed);
#endif

static void fill_fine(int k, int x0, int y0, int x1, int y1);
#ifdef HOST_BUILD
static void light_row(struct Ground* row, struct Palette* p);
#endif
static unsigned lit(int height, int east, int north, int cover, int tone, int dark, int hollow, int noise, int x);
static void fill_coarse(int k, int x0, int y0);
static int coarse(int k, int x, int y);
static int cloud_dark(int x, int y);
static void cloud_row(int y);
static int smooth_height(unsigned short* map, int size, int x, int y);
static unsigned water_word(int at, int surface, int bottom);
static int surface_of(int at);
static int speck(int x, int y);
static void source_row(int x0, int x1, int by);
static unsigned roof(struct StampCell* cell, int shadow, int x);
static void averages(int x0, int y0, int x1, int y1);
static void shadows(int first, int stop, struct Change* local, int lane0, int lane1);
static void changed(int x0, int y0, int x1, int y1, int water);
static void schedule(int k, int x, int y);
static void strip(struct Window* w, int x0, int y0, int x1, int y1);
static void edit(int k, struct Window* w, struct Change* a);
static void drain(int k, struct Window* w);
static void move(int k, struct Camera* c, int above, int all, int fresh, int beside);
static int jumped(struct Hour* h);
static void sweep(void);
static int bank_heat(int x, int y);
static void survey_level(int k);

/* ---- The next functions share a page of code: they run by turns for every ray or tile. ---- */

/* Cells x0..x1 - 1, y0..y1 - 1 of one of the fine windows. */
static void fill_fine(int k, int x0, int y0, int x1, int y1){
  int sub = 4 - k;
  int in = (1 << sub) - 1;
  int gsize = 256 >> k;
  int gat = k == 0 ? 0 : k == 1 ? 65536 : k == 2 ? 81920 : 86016;
  int bx0 = (x0 >> sub) - 1, by0 = (y0 >> sub) - 1;
  int bx1 = ((x1 - 1) >> sub) + 1;
  unsigned* out = g_window[k];
  /* Away from the edge of the map nothing needs a clamp, not even where a cover bends. */
  int inland = bx0 > 0 && by0 > 0 && bx1 < LAND_LAST && ((y1 - 1) >> sub) + 1 < LAND_LAST;
  /* No fine tile crosses a 64 m grid centre. Interpolate its four corners
   * instead of fetching the same four broad heights for every sample. */
  int xw = x0 * (1 << k), yw = y0 * (1 << k), width = TILE << k;
  int sw = smooth_height(wide, 128, xw, yw);
  int se = smooth_height(wide, 128, xw + width, yw);
  int nw = smooth_height(wide, 128, xw, yw + width);
  int ne = smooth_height(wide, 128, xw + width, yw + width);
  int stamps = stamp_near(bx0 + 1, by0 + 1, bx1 - 1, (y1 - 1) >> sub);
  g_sided[(k << 10) + (y0 >> 4 & 31) * SIDE + (x0 >> 4 & 31)] = (unsigned char)stamps;
  int sea = plan->sea;
  for (int y = y0; y < y1; ++y){
    cloud_row(y);
    int offset = 2 * (y - y0) + 1;
    int left = sw * 32 + (nw - sw) * offset;
    int right = se * 32 + (ne - se) * offset;
    int stamped = stamps && stamp_row(k, x0, y, x1 - x0, stamp);
    int by = y >> sub;
    int f = ((2 * (y & in) + 1) << 8) >> (sub + 1);
    int wm = (256 - f) * (256 - f) >> 7, wp = f * f >> 7, w0 = 1024 - wm - wp;
    if (!(y & in)) source_row(bx0, bx1, by);
    for (int i = 0; i <= bx1 - bx0; ++i){
      int hm = source[i].south, h0 = source[i].middle, hp = source[i].north;
      knots[i].h = (wm * hm + w0 * h0 + wp * hp) >> 4;
      knots[i].rise = ((f - 256) * hm + (256 - 2 * f) * h0 + f * hp) >> 4;
      knots[i].level = f < 128 ? source[i].low : source[i].high;
    }
    spline_row(knots, line, sub);
    unsigned* row = out + WINDOW_AT(x0, y);
    unsigned* texture = grain + gat + (y & (gsize - 1)) * gsize + (x0 & (gsize - 1));
    if (stamps){
      unsigned char* side = g_side[k] + WINDOW_AT(x0, y);
      for (int i = 0; i < TILE; ++i) side[i] = (unsigned char)(stamped && stamp[i].height ? stamp[i].wall : NO_STAMP);
    }
    int hollow = left * 32 + right - left, slant = (right - left) * 2;
    for (int i = 0; i < TILE; ++i, hollow += slant){
      struct Ground* sample = line + i;
      int x = x0 + i;
      int height = sample->height, w = sample->water;
      if (stamped && stamp[i].height){
        struct StampCell* cell = stamp + i;
        unsigned shade = roof(cell, sample->shade, x);
        sample->cover = NOT_LAND;
        row[i] = w > cell->height ? water_word(land_at(x >> sub, by), w, cell->height) : shade;
        if (k == 2) g_floor[WINDOW_AT(x, y)] = shade & 0xfffcffffu;
        continue;
      }
      if (w > height){
        int at = land_at(x >> sub, by);
        sample->cover = NOT_LAND;
        row[i] = water_word(at, w, height);
        if (k == 2) g_floor[WINDOW_AT(x, y)] = (unsigned)(height * 2 & 0xfffc) << 16 |
          lit(height, sample->east, sample->north, g_cover[at], 256, sample->shade, 0, speck(x, y), x);
        continue;
      }
      /* Covers do not end along the lines of the map: where one looks is a little off. On a wall that would draw
       * the grass at its foot halfway up, in spikes: there it is the cell half a step higher that counts. */
      int cx = x, cy = y, east = sample->east, north = sample->north;
      if ((unsigned)(east + WALL_RISE) > 2 * WALL_RISE || (unsigned)(north + WALL_RISE) > 2 * WALL_RISE){
        int step = (in + 1) >> 1;
        if (east > WALL_RISE) cx += step;
        else if (east < -WALL_RISE) cx -= step;
        if (north > WALL_RISE) cy += step;
        else if (north < -WALL_RISE) cy -= step;
      } else {
        int bend = (int)(texture[GRAIN_ROCK * GRAIN_WORDS + i] << 24) >> 24;
        cx += bend >> 3 >> k;
        cy += ((bend * 5 & 63) - 32) >> 1 >> k;
      }
      cx = cx >> sub;
      cy = cy >> sub;
      int at = inland ? LAND_AT(cx, cy) : land_at(cx, cy);
      int cover = g_cover[at], tone = 256;
      struct Finish* v = finish + cover;
      if (v->grain){
        int e = (int)texture[v->grain * GRAIN_WORDS + i];
        /* Filter grain beyond the quarter-metre level. A single
         * distant fleck can be as large as an aircraft's lamp. */
        int rough = k ? v->rough >> 1 : v->rough;
        sample->east += (e >> 24) * rough >> 7;
        sample->north += (e << 8 >> 24) * rough >> 7;
        height += (e << 16 >> 24) * rough >> 11;
        tone += (e << 24 >> 24) * rough >> 8;
      }
      int d = g_damp[at];
      if (d) tone -= tone * d >> 10;
      sample->height = height;
      sample->cover = cover;
      sample->tone = tone;
      sample->hollow = (hollow >> 10) - height;
      sample->ink = speck(x, y);
      /* Swash is visual only. Preserve the beach's actual elevation for
       * occlusion. The edge dries out above the reach of the highest crest. */
      int beach = height - sea;
      if ((unsigned)beach < HEIGHT(1) && (w == sea || d || cover == COVER_WET)
          && (cover == COVER_SAND || cover == COVER_DAMP || cover == COVER_WET || cover == COVER_FOAM)){
        sample->cover = NOT_LAND;
        row[i] = (unsigned)((height * 2 & 0xfffc) | KIND_WATER) << 16 | (unsigned)(WET_BEACH | beach);
        if (k == 2) g_floor[WINDOW_AT(x, y)] = (unsigned)(height * 2 & 0xfffc) << 16 |
          lit(height, sample->east, sample->north, cover, tone, sample->shade, sample->hollow, sample->ink, x);
      }
    }
    light_row(line, &g_palette);
    for (int i = 0; i < TILE; ++i){
      struct Ground* sample = line + i;
      int cover = sample->cover;
      if (cover < 0) continue;
      unsigned word = (unsigned)(sample->height * 2 & 0xFFFC | (finish[cover].reflects ? KIND_SHEEN : KIND_LAND)) << 16 | (unsigned)sample->ink;
      if (cover == COVER_MIRROR) word |= BLACK_MIRROR;
      row[i] = word;
      /* The same job owns the metre-deep companion window. Keep it
       * ready above water to avoid a cold refill on every crossing.
       * Stamps below the surface keep their colour and their true height. */
      if (k == 2) g_floor[WINDOW_AT(x0, y) + i] = word & 0xfffcffffu;
    }
  }
}

/* Light and colour of a cell: height in 1/32 m, rise (256: 45 degrees), cover, tone (256: as it is), the height
 * of the shadow there, and how much higher the land round it is. */
static unsigned lit(int height, int east, int north, int cover, int tone, int dark, int hollow, int noise, int x){
  /* A near-vertical cut may overflow the sum of squared slopes.
   * Either component alone can already saturate the tilt table. */
  int s = (unsigned)(east + 1023) > 2046 || (unsigned)(north + 1023) > 2046
    ? 1023 : (east * east + north * north) >> 10;
  int t = tilt[s > 1023 ? 1023 : s];
  int l = ((to_sun[2] * 256 - east * to_sun[0] - north * to_sun[1]) >> 14) * t >> 8;
  int into = dark - height;          /* how deep it is in the shadow */
  l = l < 0 ? 0 : l > 256 ? 255 : bright[l];
  /* At a distance only the crown of the canopy catches the light.
   * Average with a level patch before shadows to keep the broad shade. */
  if (forest_light >= 0 && finish[cover].grain == GRAIN_WEED) l = (l + forest_light) >> 1;
  if (into > 0){
    into = 256 - into * 8;           /* a soft edge of a metre */
    l = into > 0 ? l * into >> 8 : 0;
  }
  l = l * (dark_start + dark_step * (x & 15)) >> 18;
  int a = (256 + t) >> 1;
  hollow = 256 - (hollow >> 2);
  a = a * (hollow < 150 ? 150 : hollow > 290 ? 290 : hollow) >> 8;
  /* Seven bits of light times eight of colour, two sums side by side in a word. */
  l = l * tone >> 9;
  a = a * tone >> 9;
  if (l > 127) l = 127;
  if (a > 144) a = 144;
  unsigned rb = sun_rb[cover] * (unsigned)l + sky_rb[cover] * (unsigned)a;
  unsigned g = sun_g[cover] * (unsigned)l + sky_g[cover] * (unsigned)a;
  int r8 = (int)(rb >> 23) + noise, b8 = (int)(rb >> 7 & 511) + noise, g8 = (int)(g >> 7) + (noise >> 1);
  if (hour.biome == BIOME_CALDERA){
    /* Reflected fire on the bank and incandescent seams between plates. */
    int heat = (heat_start + heat_step * (x & 15)) >> 11;
    r8 += heat;
    g8 += heat >> 2;
    if (tone < 222 && finish[cover].grain == GRAIN_CRACKS){
      int seam = 222 - tone;
      r8 += seam * 7;
      g8 += seam * 2;
    }
  } else if (hour.biome == BIOME_TAKEN){
    /* The growth follows a stratum every eight metres. The grain
     * breaks its edge in the near windows without moving its centre. */
    int layer = (height + 13) & 255;
    int shine = layer < 22 ? 22 - layer : layer > 244 ? (layer - 244) * 2 : 0;
    shine = shine * vein_fade >> 5;
    r8 += shine * 10;
    g8 += shine * 2;
    b8 += shine * 12;
  } else if (hour.biome == BIOME_EMERALD && (cover == COVER_GLASS || cover == COVER_PEBBLES)){
    /* Crystal facets flash along their lips even in the shade. */
    int edge = ((256 - t) >> 1) + (tone > 272 ? 40 : 0);
    r8 += edge >> 1;
    g8 += edge;
    b8 += edge;
  } else if (hour.biome == BIOME_CITADEL && (cover == COVER_SAND || cover == COVER_OLD)){
    /* Concrete on the plain, sandstone high on the surrounding hills. */
    int rise = (height - foothill) >> 6;
    if (rise > 0){
      if (rise > 32) rise = 32;
      r8 += rise;
      b8 -= b8 * rise >> 7;
    }
  }
  if (r8 > 247) r8 = 247;
  if (g8 > 243) g8 = 243;               /* room for the dither */
  if (b8 > 247) b8 = 247;
  return (unsigned)(b8 >> 3 << 11 | g8 >> 2 << 5 | r8 >> 3);
}

#ifdef HOST_BUILD
/* The host's stand-in for terrain.s: a row of a tile, one point after the other. */
static void light_row(struct Ground* row, struct Palette* p){
  (void)p;
  for (int i = 0; i < TILE; ++i){
    struct Ground* g = row + i;
    if (g->cover >= 0) g->ink = (int)lit(g->height, g->east, g->north, g->cover, g->tone, g->shade, g->hollow, g->ink, i);
  }
}
#endif

/* ---- The next functions share a page of code: they run by turns for every ray or tile. ---- */

/* The same for the windows whose cells are those of the map or larger. */
static void fill_coarse(int k, int x0, int y0){
  int up = k - 4;
  unsigned* out = g_window[k];
  short* rows = g_palette.rows;      /* three rows of heights with a cell on either side, going round */
  for (int j = 0; j < 2; ++j) for (int i = 0; i < ACROSS; ++i)
    rows[j * ACROSS + i] = (short)coarse(k, x0 + i - 1, y0 + j - 1);
  /* How high the land round it is changes slowly: at every fourth cell, and straight lines between. */
  int wide_now[5];
  int wide_next[5];
  int half_cell = 1 << (k - 1);
  for (int i = 0; i <= TILE / 4; ++i) wide_next[i] = smooth_height(wide, 128, (2 * (x0 + 4 * i) + 1) * half_cell, (2 * y0 + 1) * half_cell);
  for (int y = y0; y < y0 + TILE; ++y){
    int n = y - y0;
    short* below = rows + n % 3 * ACROSS + 1;
    short* here = rows + (n + 1) % 3 * ACROSS + 1;
    short* above = rows + (n + 2) % 3 * ACROSS + 1;
    for (int i = -1; i <= TILE; ++i) above[i] = (short)coarse(k, x0 + i, y + 1);
    if (!(n & 3)) for (int i = 0; i <= TILE / 4; ++i){
      wide_now[i] = wide_next[i];
      wide_next[i] = smooth_height(wide, 128, (2 * (x0 + 4 * i) + 1) * half_cell, (2 * (y + 4) + 1) * half_cell);
    }
    cloud_row(y);
    unsigned* row = out + WINDOW_AT(x0, y);
    int by = (y << up) + (1 << up >> 1);
    for (int i = 0; i < TILE; ++i){
      struct Ground* sample = line + i;
      int bx = ((x0 + i) << up) + (1 << up >> 1);
      int at = land_at(bx, by);
      int height = here[i], water = g_water[at];
      if (water){
        sample->cover = NOT_LAND;
        row[i] = water_word(at, height, height - water);
        continue;
      }
      int g = i >> 2, f = i & 3, e = n & 3;
      int south = wide_now[g] * (4 - f) + wide_now[g + 1] * f, north = wide_next[g] * (4 - f) + wide_next[g + 1] * f;
      sample->height = height;
      /* 2^k / 4 m a cell, two cells apart, 1/32 m: a rise of 256 for 45 degrees. */
      sample->east = (here[i + 1] - here[i - 1]) >> up;
      sample->north = (above[i] - below[i]) >> up;
      sample->shade = shade[SMALL_AT(fx_clamp(bx >> 1, 0, 1023), fx_clamp(by >> 1, 0, 1023), 1024)];
      sample->cover = g_cover[at];
      sample->tone = 256 - (g_damp[at] >> 2);
      sample->hollow = ((south * (4 - e) + north * e) >> 4) - height;
      sample->ink = speck(x0 + i, y);
    }
    light_row(line, &g_palette);
    for (int i = 0; i < TILE; ++i){
      struct Ground* sample = line + i;
      int cover = sample->cover;
      if (cover < 0) continue;
      row[i] = (unsigned)(sample->height * 2 & 0xFFFC | (finish[cover].reflects ? KIND_SHEEN : KIND_LAND)) << 16 | (unsigned)sample->ink;
      if (cover == COVER_MIRROR) row[i] |= BLACK_MIRROR;
    }
  }
}

/* The height of a coarse cell, with water. */
static int coarse(int k, int x, int y){
  if (k == 4){
    int at = land_at(x, y);
    return g_ground[at] + g_water[at];
  }
  if (k == 5) return half[SMALL_AT(fx_clamp(x, 0, 1023), fx_clamp(y, 0, 1023), 1024)];
  return quarter[SMALL_AT(fx_clamp(x, 0, 511), fx_clamp(y, 0, 511), 512)];
}

/* One hand owns all 256 outputs. Row scratch is private across fork. */
void relief_job(int i){
  struct Tile* t = &plan->jobs[i];
  if (t->k == SWEEP){
    if (t->y < 0) shadows(t->x, NEAR_PIECES, &plan->near, 0, 0);
    else shadows(t->x, t->x + SHADE_ROWS, NULL, t->y, fx_min(t->y + plan->lanes, 1024));
    return;
  }
  int x = t->x * TILE, y = t->y * TILE;
  int span = 4 << t->k, mx = t->x * span, my = t->y * span;
  foothill = plan->sea + HEIGHT(46);
  forest_light = t->k && hour.biome == BIOME_EMERALD ? bright[fx_clamp(to_sun[2] >> 6, 0, 256)] : -1;
  vein_fade = 26 - 4 * t->k;
  sw_dark = cloud_dark(mx, my);
  se_dark = cloud_dark(mx + span, my);
  nw_dark = cloud_dark(mx, my + span);
  ne_dark = cloud_dark(mx + span, my + span);
  if (hour.biome == BIOME_CALDERA){
    sw_heat = bank_heat(mx, my);
    se_heat = bank_heat(mx + span, my);
    nw_heat = bank_heat(mx, my + span);
    ne_heat = bank_heat(mx + span, my + span);
  }
  if (t->k < 4) fill_fine(t->k, x, y, x + TILE, y + TILE);
  else fill_coarse(t->k, x, y);
  unsigned* at = g_window[t->k] + WINDOW_AT(x, y);
#ifdef HOST_BUILD
  unsigned highest = 0, changed = 0;
  for (int row = 0; row < TILE; ++row) for (int col = 0; col < TILE; ++col){
    unsigned w = at[row * 32 + col];
    changed |= w ^ at[0];
    if (w > highest) highest = w;
  }
#else
  unsigned changed;
  unsigned highest = tile_peak(at, &changed);
#endif
  /* The low bit adds a conservative 1/256 m and marks a tile where
   * every sample has exactly the same surface, water tag and sea flags. */
  int ocean = !(changed & 0xffffc000u) && (highest & 0x3c000) == 0x18000;
  g_peak[t->k][(t->y & 31) * SIDE + (t->x & 31)] = (highest >> 18 << 4) | ocean;
}

/* Broad overlapping banks drifting west and south. The arguments are
 * metres in the world, so neither the camera nor the level can move them.
 * No cloud takes more than a third of the direct light. */
static int cloud_dark(int x, int y){
  if (!hour.clouds) return 0;
  int t = plan->time;
  int a = fx_sin(x * 29 + y * 13 + t * 3);
  int b = fx_sin(y * 37 - x * 21 - t);
  int c = fx_sin(x * 17 + y * 53 + t * 3);
  int thick = ((a + b + (c >> 1)) >> 9) + hour.clouds * 5 - 25;
  return fx_clamp(thick, 0, 85);
}

/* Linear interpolation at cell centres in units of 1/1024. */
static void cloud_row(int y){
  int f = 2 * (y & 15) + 1;
  int west = sw_dark * 32 + (nw_dark - sw_dark) * f;
  int east = se_dark * 32 + (ne_dark - se_dark) * f;
  dark_start = 256 * 1024 - west * 32 - (east - west);
  dark_step = (west - east) * 2;
  if (hour.biome == BIOME_CALDERA){
    west = sw_heat * 32 + (nw_heat - sw_heat) * f;
    east = se_heat * 32 + (ne_heat - se_heat) * f;
    heat_start = west * 32 + east - west;
    heat_step = (east - west) * 2;
  }
}

/* Bilinear at the centres of a square height field. Coordinates are in
 * 1/256 cells, with the first centre at 128. Extend the edge heights. */
static int smooth_height(unsigned short* map, int size, int x, int y){
  x = fx_clamp(x - 128, 0, (size - 1) * 256);
  y = fx_clamp(y - 128, 0, (size - 1) * 256);
  int i = x >> 8, j = y >> 8;
  int dx = i + 1 < size, dy = j + 1 < size ? size : 0;
  unsigned short* row = map + j * size + i;
  int a = row[0] + ((row[dx] - row[0]) * (x & 255) >> 8);
  int b = row[dy] + ((row[dy + dx] - row[dy]) * (x & 255) >> 8);
  return a + ((b - a) * (y & 255) >> 8);
}

/* Cache material and motion with depth, so that the rays never touch
 * the large simulation maps. Flow is signed volume per step (water.h).
 * The still viewer has no simulation and identifies sea by its level. */
static unsigned water_word(int at, int surface, int bottom){
  int deep = (surface - bottom) >> 3;
  int bits = (g_cover[at] << WET_COVER) | (deep > WET_DEEP ? WET_DEEP : deep);
  if (g_from ? g_from[at] == FROM_SEA : surface == plan->sea) bits |= WET_SEA;
  else if (g_flow && g_flow[at]){
    int dx = (int)g_flow[at] >> 16, dy = (short)g_flow[at];
    int ax = fx_abs(dx), ay = fx_abs(dy);
    int speed = (ax + ay) * 4 / (g_water[at] + 8);
    int dir = ax >= ay ? (dx < 0 ? 2 : 0) : (dy < 0 ? 3 : 1);
    if (speed) bits |= ((fx_min(speed, 3) << 2) | dir) << WET_CURRENT;
  }
  return (unsigned)((surface * 2 & 0xfffc) | KIND_WATER) << 16 | (unsigned)bits;
}

/* The surface of the water in a cell of the map, 0 if it is dry. */
static int surface_of(int at){ return g_water[at] ? g_ground[at] + g_water[at] : 0; }

/* Noise of 0..7 that hides the steps between colours. */
static int speck(int x, int y){ return (x * 5 ^ y * 3 ^ (x * y >> 2)) & 7; }

/* ---- The next functions share a page of code: they run by turns for every ray or tile. ---- */

/* Only the worker's private scratch changes. A tile starts at a map
 * cell boundary, so its first fine row always populates the stencil. */
static void source_row(int x0, int x1, int by){
  int s0 = fx_clamp(by >> 1, 0, 1023);
  int s1 = fx_clamp((by >> 1) + (by & 1 ? 1 : -1), 0, 1023);
  for (int x = x0; x <= x1; ++x){
    int i = x - x0;
    int im = land_at(x, by - 1), i0 = land_at(x, by), ip = land_at(x, by + 1);
    source[i].south = stamp_ground(im);
    source[i].middle = stamp_ground(i0);
    source[i].north = stamp_ground(ip);
    int a = surface_of(i0), b = surface_of(im), c = surface_of(ip);
    source[i].low = a > b ? a : b;
    source[i].high = a > c ? a : c;
    int sx = fx_clamp(x >> 1, 0, 1023);
    knots[i].dark = (3 * shade[SMALL_AT(sx, s0, 1024)] + shade[SMALL_AT(sx, s1, 1024)]) >> 2;
  }
}

/* A lamp retains its painted colour. Flat roofs receive the same two lights
 * as horizontal bare land, including the local horizon shadow. */
static unsigned roof(struct StampCell* cell, int shadow, int x){
  unsigned c = cell->colour;
  int lamp = (c >> 24) == 255;
  int l = cell->height >= shadow ? bright[fx_clamp(to_sun[2] >> 6, 0, 256)] : 0;
  int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
  if (!lamp){
    l = l * (dark_start + dark_step * (x & 15)) >> 18;
    r = r * (hour.sky.r + (hour.sun.r * l >> 8)) >> 8;
    g = g * (hour.sky.g + (hour.sun.g * l >> 8)) >> 8;
    b = b * (hour.sky.b + (hour.sun.b * l >> 8)) >> 8;
  }
  return (unsigned)((cell->height * 2 & 0xfffc) | (lamp ? KIND_LAMP : KIND_LAND)) << 16 |
    (unsigned)(fx_min(b,247) >> 3 << 11 | fx_min(g,243) >> 2 << 5 | fx_min(r,247) >> 3);
}

/* ---- The rest. ---- */

/* Allocate every worker-visible table before fork. */
int relief_init(void){
  /* Keep the large queues outside the 21-bit direct addressing range
   * needed by static game data. Only the parent uses these zeroed
   * private pages. Children read the separate published plan. */
  windows = (struct Window*)plat_alloc(sizeof(struct Window) * LEVELS);
  changes = (struct Change*)plat_alloc(sizeof(struct Change) * CHANGES);
  if (!windows || !changes) return -1;
  plan = plans = (struct Plan*)plat_shared_pages(sizeof(struct Plan) * 2);
  survey = (struct Survey*)plat_shared_pages(sizeof(struct Survey));
  g_floor = (unsigned*)plat_shared_pages(WINDOW_WORDS * 4);
  g_sided = (unsigned char*)plat_shared_pages(4 * TILES);
  if (!plan || !survey || !g_floor || !g_sided) return -1;
  for (int k = 0; k < FINE; ++k){
    g_side[k] = (unsigned char*)plat_shared_pages(WINDOW_WORDS);
    if (!g_side[k]) return -1;
  }
  int bytes = 0;
  for (int k = 0; k < LEVELS; ++k){
    g_window[k] = (unsigned*)plat_shared_pages(WINDOW_WORDS * 4);
    g_peak[k] = (int*)plat_shared_pages(TILES * 4);
    if (!g_window[k] || !g_peak[k]) return -1;
  }
  half = (unsigned short*)plat_shared_pages(1024 * 1024 * 2);
  quarter = (unsigned short*)plat_shared_pages(512 * 512 * 2);
  wide = (unsigned short*)plat_shared_pages(128 * 128 * 2);
  shade = (unsigned short*)plat_shared_pages(1024 * 1024 * 2);
  grain = (unsigned*)plat_map_file("/skyforge2/data/grain.dat", &bytes);
  if (!half || !quarter || !wide || !shade || bytes != GRAINS * GRAIN_WORDS * 4) return -1;
  /* Read all of it now. Else each process would fetch each page by itself when it first paints with it, in flight. */
  volatile unsigned* page = grain;
  for (int i = 0; i < GRAINS * GRAIN_WORDS; i += 1024) page[i];
  g_cracks = grain + GRAIN_CRACKS * GRAIN_WORDS;
  for (int i = 0; i < 1024; ++i){
    int t = 256 * 256 / (int)fx_isqrt((unsigned)(65536 + i * 1024));
    tilt[i] = (unsigned char)(t > 255 ? 255 : t);
  }
  for (int i = 0; i <= 256; ++i) bright[i] = (unsigned char)fx_min(i * 384 / (i + 128), 255);
  return 0;
}

/* Averages of all heights; the surface of water counts as ground. */
static void averages(int x0, int y0, int x1, int y1){
  for (int y = y0 >> 1; y <= (y1 >> 1); ++y) for (int x = x0 >> 1; x <= (x1 >> 1); ++x){
    int a = LAND_AT(x * 2, y * 2);
    half[SMALL_AT(x, y, 1024)] = (unsigned short)((g_ground[a] + g_ground[a + 1] + g_ground[a + 32] + g_ground[a + 33] + g_water[a] + g_water[a + 1] + g_water[a + 32] + g_water[a + 33]) >> 2);
  }
  for (int y = y0 >> 2; y <= (y1 >> 2); ++y) for (int x = x0 >> 2; x <= (x1 >> 2); ++x){
    int a = SMALL_AT(x * 2, y * 2, 1024);
    quarter[SMALL_AT(x, y, 512)] = (unsigned short)((half[a] + half[a + 1] + half[a + 1024] + half[a + 1025]) >> 2);
  }
  for (int y = y0 >> 4; y <= (y1 >> 4); ++y) for (int x = x0 >> 4; x <= (x1 >> 4); ++x){
    int s = 0;
    for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) s += quarter[SMALL_AT(x * 4 + i, y * 4 + j, 512)];
    wide[SMALL_AT(x, y, 128)] = (unsigned short)(s >> 4);
  }
}

/* The shadows of the whole land. Cells are visited from the side of the sun; each looks at the place one cell
 * nearer to it, which lies between two cells that have been done. Lanes run away from the sun; lane0 to lane1 - 1 of
 * them, counted from the side that the others lean on. A local change is done whole, or one of `stop` pieces of it,
 * `first`, which must follow each other. */
static void shadows(int first, int stop, struct Change* local, int lane0, int lane1){
  int ax = fx_abs(to_sun[0]), ay = fx_abs(to_sun[1]);
  int swap = ay > ax;                /* the sun is rather in the north or south: rows take the part of columns */
  int major = swap ? to_sun[1] : to_sun[0], minor = swap ? to_sun[0] : to_sun[1];
  int step = major > 0 ? 1 : -1;
  int slant = major ? minor * 256 / fx_abs(major) : 0;      /* how far aside for one cell, 1/256 */
  /* How much lower the light passes one cell farther: 8 m, longer aslant, times the tangent of its height. */
  int drop = to_sun[2] * 256 / fx_max(fx_abs(major), 1);
  int from = step > 0 ? 1023 : 0;
  int aside = slant >> 8, part = slant & 255;
  int left = 0, right = 1024;
  if (local){
    int lo = fx_max(0, ((swap ? local->y0 : local->x0) >> 1) - 4);
    int hi = fx_min(1023, ((swap ? local->y1 : local->x1) >> 1) + 4);
    int piece = first, pieces = stop > 1 ? stop : 1, begin = step > 0 ? 1023 - hi : lo, rows = hi - lo + 1;
    first = begin + rows * piece / pieces;
    stop = begin + rows * (piece + 1) / pieces;
    left = fx_max(0, ((swap ? local->x0 : local->y0) >> 1) - 4);
    right = fx_min(1024, ((swap ? local->x1 : local->y1) >> 1) + 5);
  }
  /* The previous sunward sample is in this lane and its upwind
   * neighbour. Finish that neighbour first. For an east or west sun
   * the inner loop now walks contiguous memory instead of pages. */
  int pitch = swap ? 1024 : 1, lane = swap ? 1 : 1024;
  int jump = pitch * step;
  /* The slant spans at most one lane either way. Only the two map
   * boundaries require extension. Hoist both offsets out of the 1024
   * lanes, especially for incremental sweeps only two samples deep. */
  int near = jump + aside * lane, far = part ? near + lane : near;
  if (local){
    lane0 = left;
    lane1 = right;
  }
  for (int i = lane0; i < lane1; ++i){
    int b = slant > 0 ? right - 1 - (i - left) : i;
    int here = (from - first * step) * pitch + b * lane;
    int dp = near, dq = far;
    if (b == 0 && aside < 0) dp = dq = jump;
    if (b == 1023 && aside >= 0) dp = dq = jump;
    int n = first;
    if (!n){
      shade[here] = 0;
      here -= jump;
      ++n;
    }
    for (; n < stop; ++n, here -= jump){
      int p = here + dp, q = here + dq;
      int hp = half[p] > shade[p] ? half[p] : shade[p];
      int hq = half[q] > shade[q] ? half[q] : shade[q];
      int s = ((hp * (256 - part) + hq * part) >> 8) - drop;
      shade[here] = (unsigned short)(s > 0 ? s : 0);
    }
  }
}

/* The same private light tables are derived on every hand. Only the parent
 * acts on the dirty flags, before publishing a plan. */
void relief_hour(struct Hour* h){
  if (hour.clouds != h->clouds) light_changed = 1;
  hour.clouds = h->clouds;
  if (!g_palette.known || hour.biome != h->biome || hour.sun_yaw != h->sun_yaw || hour.sun_up != h->sun_up ||
      hour.sun.r != h->sun.r || hour.sun.g != h->sun.g || hour.sun.b != h->sun.b ||
      hour.sky.r != h->sky.r || hour.sky.g != h->sky.g || hour.sky.b != h->sky.b){
    light_changed = 1;
    shadow_dirty = 1;
  } else return;
  hour = *h;
  g_palette.front = h->biome;
  g_palette.known = 1;
  for (int i = 0; i < COVERS; ++i) finish[i] = finishes[h->biome][i];
  int c = fx_cos(h->sun_up);
  to_sun[0] = fx_cos(h->sun_yaw) * c >> 14;
  to_sun[1] = fx_sin(h->sun_yaw) * c >> 14;
  to_sun[2] = fx_sin(h->sun_up);
  for (int i = 0; i < COVERS; ++i){
    struct Finish* v = finish + i;
    unsigned rgb = v->rgb;
    g_paint[i] = rgb;
    int r = rgb >> 16, g = rgb >> 8 & 255, b = rgb & 255;
    int glow = v->glow;
    /* 8 bits each; light times colour, 256 being all of it. */
    sun_rb[i] = (unsigned)(r * h->sun.r >> 8) << 16 | (unsigned)(b * h->sun.b >> 8);
    sun_g[i] = (unsigned)(g * h->sun.g >> 8);
    sky_rb[i] = (unsigned)(r * fx_min(255, h->sky.r + glow) >> 8) << 16 | (unsigned)(b * fx_min(255, h->sky.b + glow) >> 8);
    sky_g[i] = (unsigned)(g * fx_min(255, h->sky.g + glow) >> 8);
  }

}

/* Only the parent writes the clock, between the crew barriers. */
void relief_time(int time){ plan->time = time; }

/* Tide and low mist use the same datum on every hand. */
int relief_sea(void){ return plan->sea >> 5; }

/* Direct sunlight on figures, 0..256, with the same metre of penumbra as
 * the relief. From relief_prepare until the frame ends, the parent
 * and tile jobs only read shade, the cloud clock and their private hour.
 * No window or tile scratch participates in this lookup. */
int relief_sun(int x, int y, int z){
  int dark = smooth_height(shade, 1024, x >> 11, y >> 11);
  int direct = fx_clamp(256 + (FIX_TO_HEIGHT(z) - dark) * 8, 0, 256);
  return direct * (256 - cloud_dark(x >> 16, y >> 16)) >> 8;
}

/* Read the unchanged map during picture preparation, independently of
 * worker tiles. A neighbouring lake can light a figure over dry ground.
 * Lose eight units per metre of separation, horizontally or vertically. */
int relief_lava(int x, int y, int z){
  if (!g_palette.known || hour.biome != BIOME_CALDERA) return 0;
  x >>= CELL_SHIFT;
  y >>= CELL_SHIFT;
  int best = 0;
  for (int d = 0; d <= 4; d += 2){
    for (int i = 0; i < (d ? 4 : 1); ++i){
      int a = land_at(x + (i == 0 ? d : i == 1 ? -d : 0),
                      y + (i == 2 ? d : i == 3 ? -d : 0));
      if (!g_water[a]) continue;
      int gap = fx_abs(FIX_TO_HEIGHT(z) - g_ground[a] - g_water[a]);
      int light = 256 - d * CELL_M * 8 - (gap >> 2);
      if (light > best) best = light;
    }
    if (best >= 256 - (d + 2) * CELL_M * 8) break;
  }
  return best;
}

/* Parent-only edit queue. Workers may sample part of a map update into
 * the current tile. No worker consumes this queue or modifies a window's
 * schedule. The parent finishes both write and mark before relief_prepare
 * advances serial, so even a mark after a tile was sampled forces a new
 * read in the next plan or its bounded backlog. Re-entry from outside an
 * active window always reads the live map. */
static void changed(int x0, int y0, int x1, int y1, int water){
  /* A script may simulate before its first picture. Its first full
   * fill will read the edited map directly, with no queue to drain. */
  if (!changes) return;
  x0 = fx_max(x0, 0);
  y0 = fx_max(y0, 0);
  x1 = fx_min(x1, LAND_LAST);
  y1 = fx_min(y1, LAND_LAST);
  if (x1 < x0 || y1 < y0) return;
  if (nchange){
    struct Change* last = &changes[nchange - 1];
    if (nchange == CHANGES || (last->water == water && x0 <= last->x1 && x1 >= last->x0 && y0 <= last->y1 && y1 >= last->y0)){
      last->water &= water;
      last->x0 = fx_min(last->x0, x0);
      last->y0 = fx_min(last->y0, y0);
      last->x1 = fx_max(last->x1, x1);
      last->y1 = fx_max(last->y1, y1);
      return;
    }
  }
  struct Change* a = &changes[nchange++];
  a->water = water;
  a->x0 = x0;
  a->y0 = y0;
  a->x1 = x1;
  a->y1 = y1;
}

/* Sand, stamps and other solid changes may alter a shadow. */
void land_changed(int x0, int y0, int x1, int y1){ changed(x0, y0, x1, y1, 0); }

/* Update visible surfaces and averages, leaving the shadow sweep alone. */
void water_changed(int x0, int y0, int x1, int y1){ changed(x0, y0, x1, y1, 1); }

/* A tile is a single writer even if more than one change reaches it. */
static void schedule(int k, int x, int y){
  int at = (y & 31) * SIDE + (x & 31);
  if (windows[k].marked[at] == serial) return;
  windows[k].marked[at] = serial;
  windows[k].cloud[at] = (unsigned char)cloud_dark((4 * x + 2) * (1 << k), (4 * y + 2) * (1 << k));
  windows[k].lit[at] = light_now;
  struct Tile* t = &plan->jobs[plan->count++];
  t->x = (short)x;
  t->y = (short)y;
  t->k = k;
}

/* Append a half-open rectangle of entering tiles, disjoint from prior ones. */
static void strip(struct Window* w, int x0, int y0, int x1, int y1){
  for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x){
    struct Tile* t = &w->pending[w->end++];
    t->x = (short)x;
    t->y = (short)y;
  }
}

/* Intersect a change with the window, expanding for the spline, the bent
 * cover sample and coarse central differences. Edge cells extend forever. */
static void edit(int k, struct Window* w, struct Change* a){
  int border = k < 5 ? 1 : 1 << (k - 4);
  /* Most moving rivers miss the fine windows. Reject them before
   * clipping, preserving the constant extension of map edge cells. */
  if ((a->x0 && a->x0 - border >= (w->x + w->side) * (1 << k)) ||
      (a->y0 && a->y0 - border >= (w->y + w->side) * (1 << k)) ||
      (a->x1 < LAND_LAST && a->x1 + border < w->x * (1 << k)) ||
      (a->y1 < LAND_LAST && a->y1 + border < w->y * (1 << k))) return;
  int x0 = a->x0 ? fx_max(w->x, (a->x0 - border) >> k) : w->x;
  int y0 = a->y0 ? fx_max(w->y, (a->y0 - border) >> k) : w->y;
  int x1 = w->x + w->side - 1, y1 = w->y + w->side - 1;
  if (a->x1 != LAND_LAST) x1 = fx_min(x1, (a->x1 + border) >> k);
  if (a->y1 != LAND_LAST) y1 = fx_min(y1, (a->y1 + border) >> k);
  if (x0 > x1) return;
  int urgent = k < 2 && !a->water;
  for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x){
    int at = (y & 31) * SIDE + (x & 31);
    if (w->queued[at] || w->marked[at] == serial) continue;
    w->queued[at] = 1;
    int slot = (w->front + w->waiting) & (TILES - 1);
    if (urgent){
      w->front = (w->front - 1) & (TILES - 1);
      slot = w->front;
    }
    w->queue[slot] = (unsigned short)at;
    ++w->waiting;
  }
}

/* New blade cells go first in the closest levels. Reserve one slot for
 * the other end so sliding sand is not starved by a continuous cut. */
static void drain(int k, struct Window* w){
  int limit = edit_pressure && edit_pressure != RELIEF_HIDDEN ? grants[k] * (edit_pressure == 1 ? 2 : 1) : TILES;
  if (edit_pressure == 3 || edit_pressure == 4) limit = lean_grants[k];
  for (int n = 0; n < limit && w->waiting; ++n){
    int slot = w->front;
    --w->waiting;
    if (n == 0 && k < 2) slot = (slot + w->waiting) & (TILES - 1);
    else w->front = (slot + 1) & (TILES - 1);
    int at = w->queue[slot];
    w->queued[at] = 0;
    int dx = (at - w->x) & 31, dy = ((at >> 5) - w->y) & 31;
    if (dx < w->side && dy < w->side) schedule(k, w->x + dx, w->y + dy);
  }
}

/* No backlog is allowed for a still viewer or a pinned full-detail order. */
void relief_budget(int pressure){ edit_pressure = pressure; }

/* The part of the compass that the rays of the next picture take: its middle, and how far to either side it goes with
 * some room to turn, as a tangent in 1/16. ALL_ROUND if that is a half turn or nearly. */
#define ALL_ROUND 255
#define TURNS DEGREES(14)
static int view_x, view_y, view_wide;

/* From the four corners of the screen, as in march_begin. */
static void look_ahead(struct Camera* c){
  int middle = fx_atan2(c->ahead[1], c->ahead[0]), most = 0;
  if (!c->focal) most = ANGLE_HALF;   /* the tests have no eye, only a place */
  for (int i = 0; i < 4; ++i){
    int x = i & 1 ? VIEW_W / 2 + 2 : -VIEW_W / 2 - 2, y = i & 2 ? VIEW_H / 2 + 2 : -VIEW_H / 2 - 2;
    int dx = x * c->right[0] + y * c->up[0] + c->focal * c->ahead[0];
    int dy = x * c->right[1] + y * c->up[1] + c->focal * c->ahead[1];
    most = fx_max(most, fx_abs(fx_turn(middle, fx_atan2(dy, dx))));
  }
  most += TURNS;
  view_x = fx_cos(middle);
  view_y = fx_sin(middle);
  view_wide = most > DEGREES(80) ? ALL_ROUND : (fx_sin(most) << 4) / fx_cos(most) + 1;
}

/* Whether any of a tile may be seen; u and v from the eye to its middle in cells. */
static int in_view(int u, int v){
  if (view_wide == ALL_ROUND) return 1;
  int along = (u * view_x + v * view_y) >> 14, across = fx_abs(v * view_x - u * view_y) >> 14;
  return (across - TILE) * 16 <= (along + TILE) * view_wide;
}

/* What is before the eye goes first among the tiles that are still to come. How many those are. */
static int sort_view(struct Window* w, int cx, int cy){
  int first = w->next;
  for (int i = w->next; i < w->end; ++i){
    struct Tile* t = &w->pending[i];
    if (!in_view(t->x * TILE + TILE / 2 - cx, t->y * TILE + TILE / 2 - cy)) continue;
    struct Tile keep = *t;
    *t = w->pending[first];
    w->pending[first++] = keep;
  }
  return first - w->next;
}

/* Only the intersection with the previous square is safe until the last
 * strip lands. Shorten the march by exactly the missing margin. In a dive
 * 24 tiles per beat rebuild a level in 43 beats (under 80 m at 110 m/s).
 * A discontinuity larger than half a window is treated as a camera cut.
 * `beside`: the rays do not wait for the tiles of this plan. A cut within the
 * window only moves it, unless the light is `fresh`. Tiles that are not in
 * view may be missing: the rays do not go there. */
static void move(int k, struct Camera* c, int above, int all, int fresh, int beside){
  struct Window* w = &windows[k];
  int cx = c->x >> (14 + k), cy = c->y >> (14 + k);
  int side = edit_pressure == 4 ? rush_side[k] : edit_pressure == 3 ? lean_side[k] : SIDE;
  int cut = all >= RELIEF_CUT;
  /* Behind shutters it is the first sight that counts. */
  if (edit_pressure == RELIEF_HIDDEN) side = fx_min(side, w->active ? w->side : cut_side[k]);
  if (cut){
    int dx = ((cx + 8) >> 4) - w->x - w->side / 2, dy = ((cy + 8) >> 4) - w->y - w->side / 2;
    if (!w->active || fresh || fx_abs(dx) >= w->side / 2 || fx_abs(dy) >= w->side / 2){
      w->active = 0;
      side = fx_min(side, cut_side[k]);
    }
  }
  int whole = side;
  /* Restore one border at a time, keeping the old centre valid. */
  if (w->active && all != RELIEF_ALL && side > w->side + 2) side = w->side + 2;
  int x = ((cx + 8) >> 4) - side / 2, y = ((cy + 8) >> 4) - side / 2;
  int limit = 128 << k;
  if (!side || (k < 3 && above > limit + (w->active ? 20 : 0))){
    w->active = 0;
    plan->reach[k] = 0;
    return;
  }
  int dx = x - w->x, dy = y - w->y;
  if (w->active && (fx_abs(dx) >= SIDE / 2 || fx_abs(dy) >= SIDE / 2)) {
    w->active = 0;
    if (!beside && !cut) all = RELIEF_ALL;
  }
  if (all == RELIEF_ALL || !w->active){
    w->next = w->end = 0;
    /* A complete refill supersedes pending material changes. */
    while (w->waiting) w->queued[w->queue[(w->front + --w->waiting) & (TILES - 1)]] = 0;
    w->active = 1;
    w->warming = 1;
    w->x = x;
    w->y = y;
    w->side = side;
    strip(w, x, y, x + side, y + side);
  } else if (w->next == w->end && (dx || dy || w->side != side)){
    /* Take the set difference of the two squares, also on a resize.
     * The four strips cannot overlap or exceed the physical square. */
    w->next = w->end = 0;
    int left = fx_clamp(w->x, x, x + side);
    int right = fx_clamp(w->x + w->side, x, x + side);
    strip(w, x, y, left, y + side);
    strip(w, right, y, x + side, y + side);
    strip(w, left, y, right, fx_clamp(w->y, y, y + side));
    strip(w, left, fx_clamp(w->y + w->side, y, y + side), right, y + side);
    w->x = x;
    w->y = y;
    w->side = side;
  }
  int quota = (10 >> k) + 1;
  if (edit_pressure >= 3) quota = (4 >> k) + 1;
  if (edit_pressure == 4) quota = rush_strip[k];
  if (w->side < whole) quota = fx_max(quota, GROWS);
  if (w->warming) quota = 24;
  if (edit_pressure == RELIEF_HIDDEN) quota = hidden_left;
  if (all == RELIEF_ALL) quota = TILES;
  int seen = w->next;                /* so far those go that are in view */
  if (w->next < w->end){
    seen += sort_view(w, cx, cy);
    if (all == RELIEF_CUT) quota = seen - w->next;
    if (edit_pressure == RELIEF_HIDDEN) quota = fx_min(quota, seen - w->next);
  }
  int stop = fx_min(w->end, w->next + quota), missing = w->next;
  hidden_left -= stop - w->next;
  while (w->next < stop){
    struct Tile* t = &w->pending[w->next++];
    schedule(k, t->x, t->y);
  }
  if (w->next == w->end) w->warming = 0;
  if (w->next < seen) warming = 1;
  int radius = w->side * TILE / 2;
  int reach = radius - fx_max(fx_abs(cx - w->x * TILE - radius), fx_abs(cy - w->y * TILE - radius));
  if (!beside) missing = w->next;
  for (int i = missing; i < w->end; ++i){
    struct Tile* t = &w->pending[i];
    int u = cx - t->x * TILE, v = cy - t->y * TILE;
    if (!in_view(TILE / 2 - u, TILE / 2 - v)) continue;
    int away = fx_max(u < 0 ? -u : u - TILE + 1, v < 0 ? -v : v - TILE + 1);
    reach = fx_min(reach, away);
  }
  plan->reach[k] = fx_max(0, reach);
  if (all == RELIEF_ALL || w->warming) w->left = 0;
  else {
    for (int i = 0; i < nchange; ++i) edit(k, w, &changes[i]);
    if (w->waiting) drain(k, w);
    if (relit){
      w->left = TILES;
      w->behind = w->everywhere = 0;
    }
    /* Odd stride visits every physical tile exactly once, even while moving. */
    int refresh = edit_pressure >= 3 ? 1 : edit_pressure == 2 ? 3 : RELIGHT;
    if (w->left) refresh = fx_max(refresh, RELIGHT_LEAST);
    int probes = w->left ? PROBES : hour.clouds ? refresh : 0;
    while (probes-- > 0 && refresh){
      int a = w->repaint;
      w->repaint = (a + 397) & (TILES - 1);
      if (w->left && !--w->left && w->behind && !w->everywhere){
        w->left = TILES;
        w->everywhere = 1;
      }
      int tx = w->x + ((a - w->x) & 31), ty = w->y + (((a >> 5) - w->y) & 31);
      if (tx >= w->x + w->side || ty >= w->y + w->side) continue;
      int old = w->lit[a] != light_now;
      if (old && !w->everywhere && !in_view(tx * TILE + TILE / 2 - cx, ty * TILE + TILE / 2 - cy)){
        w->behind = 1;
        continue;
      }
      /* Unchanged open sky costs only a probe. Small differences wait for
       * the next sweep, so slight motion rarely needs a full tile. */
      if (!old && fx_abs(cloud_dark((4 * tx + 2) * (1 << k), (4 * ty + 2) * (1 << k)) - w->cloud[a]) < 4) continue;
      schedule(k, tx, ty);
      --refresh;
    }
  }
}

/* Whether the light has jumped since the last plan, so that tiles in the old light would not do beside new ones. */
static int jumped(struct Hour* h){
  return shown.biome != h->biome || fx_abs(fx_turn(shown.sun_yaw & ANGLE_MASK, h->sun_yaw & ANGLE_MASK)) > DEGREES(4) || fx_abs(shown.sun_up - h->sun_up) > DEGREES(2) ||
    fx_abs(shown.sun.r - h->sun.r) + fx_abs(shown.sun.g - h->sun.g) + fx_abs(shown.sun.b - h->sun.b) > 24 ||
    fx_abs(shown.sky.r - h->sky.r) + fx_abs(shown.sky.g - h->sky.g) + fx_abs(shown.sky.b - h->sky.b) > 24;
}

/* The next patch of the slow sweep as a job. */
static void sweep(void){
  if (!swept && !swept_lane) shadow_dirty = 0;
  struct Tile* t = &plan->jobs[plan->count++];
  t->x = (short)swept;
  t->y = (short)swept_lane;
  t->k = SWEEP;
  plan->lanes = edit_pressure >= 3 ? SHADE_LANES / 2 : SHADE_LANES;
  swept_lane += plan->lanes;
  if (swept_lane < 1024) return;
  swept_lane = 0;
  swept = (swept + SHADE_ROWS) & 1023;
  /* The last patch is done before the next plan's tiles are. */
  if (!swept) light_changed = 1;
}

/* The land round the eye whose shadows are cast first after a cut into another light. */
static void neighbourhood(struct Camera* c){
  int x = c->x >> CELL_SHIFT, y = c->y >> CELL_SHIFT;
  nearby.x0 = fx_clamp(x - NEAR_SHADOWS, 0, LAND_LAST);
  nearby.y0 = fx_clamp(y - NEAR_SHADOWS, 0, LAND_LAST);
  nearby.x1 = fx_clamp(x + NEAR_SHADOWS, 0, LAND_LAST);
  nearby.y1 = fx_clamp(y + NEAR_SHADOWS, 0, LAND_LAST);
}

/* The map is another one than before, not just changed in places. */
void relief_forget(void){ strange = 1; }

/* Parent only. Publish the new averages before updating shadows, and publish
 * both before any tile can read them. A new light during a sweep queues
 * another pass without starving the far end of the current one. */
int relief_prepare(struct Camera* c, int all, int beside){
  plan->count = 0;
  plan->sea = g_sea;
  ++serial;
  int fresh = all && (strange || jumped(&hour)), waits = 0;
  if (all == RELIEF_ALL || strange){
    averages(0, 0, LAND_LAST, LAND_LAST);
    shadows(0, 1024, NULL, 0, 1024);
    swept = swept_lane = 0;
    shadow_dirty = strange = resweep = 0;
    fresh = 1;
  } else {
    for (int i = 0; i < nchange; ++i){
      struct Change* a = &changes[i];
      averages(a->x0, a->y0, a->x1, a->y1);
    }
    if (all == RELIEF_CUT && fresh){
      /* The shadows round the eye now, the others by the slow sweep. Those lie in the haze. */
      neighbourhood(c);
      shadows(0, 0, &nearby, 0, 0);
      swept = swept_lane = resweep = 0;
      shadow_dirty = 1;
    } else {
      for (int i = 0; i < nchange; ++i){
        struct Change* a = &changes[i];
        if (a->water) continue;
        shadow_dirty = 1;
        /* The slow sweep reaches remote cuts. Reserve immediate work for
         * shadows within 256 metres of the current eye. */
        int x = c->x >> CELL_SHIFT, y = c->y >> CELL_SHIFT;
        if (a->x0 <= x + 64 && a->x1 >= x - 64 && a->y0 <= y + 64 && a->y1 >= y - 64)
          shadows(0, 0, a, 0, 0);
      }
      if (all && fresh){
        /* Behind shutters the same in pieces. */
        neighbourhood(c);
        resweep = NEAR_PIECES;
        swept = swept_lane = 0;
        shadow_dirty = 1;
      }
      if (resweep){
        struct Tile* t = &plan->jobs[plan->count++];
        t->k = SWEEP;
        t->x = (short)(NEAR_PIECES - resweep);
        t->y = -1;
        plan->near = nearby;
        waits = 1;
        --resweep;
      } else if (swept || swept_lane || shadow_dirty) sweep();
    }
  }
  /* What begins anew is painted in the new light at once. */
  if (fresh && all != RELIEF_CUT_HIDDEN) light_changed = 0;
  relit = light_changed && (serial - light_since >= LIGHT_STEP || all);
  if (relit){
    light_changed = 0;
    light_since = serial;
    ++light_now;
  }
  int above = (c->z - land_surface(c->x, c->y)) >> 16;
  warming = waits;
  hidden_left = HIDDEN_TILES;
  look_ahead(c);
  for (int k = 0; k < LEVELS; ++k){
    if (waits){
      windows[k].active = 0;
      plan->reach[k] = 0;
    } else move(k, c, above, all, fresh, beside);
  }
  nchange = 0;
  shown = hour;
  return plan->count;
}

/* Whether there is land in all windows, in the light of the hour, if not in their full size: that and what changes
 * little by little may be seen to come. */
int relief_settled(void){ return !strange && !warming && !resweep; }

/* A corner on a high cliff receives less reflected light than a bank. */
static int bank_heat(int x, int y){
  int at = land_at(x >> 2, y >> 2);
  return relief_lava(M(x), M(y), HEIGHT_TO_FIX(g_ground[at] + g_water[at]));
}

/* The largest safe exclusive ray distance in this level's cells. */
int relief_reach(int k){ return plan->reach[k]; }

/* The highest point of one of the fine windows, and whether nothing but one level sea is in it. */
int relief_high(int k, int* sea){
  *sea = survey->sea[k];
  return survey->high[k];
}

/* Look at one window as a whole. */
static void survey_level(int k){
  int* peak = g_peak[k];
  int first = peak[0], same = first & 1, high = 0;
  for (int i = 0; i < TILES; ++i){
    int value = peak[i];
    if (value != first) same = 0;
    if (value > high) high = value;
  }
  survey->high[k] = high;
  survey->sea[k] = same;
}

/* After the jobs of the plan in `slot` and before the next rays: what they have raised counts at once. What has gone
 * is forgotten when it is the turn of its window, one a picture, or at once if `all`. */
void relief_survey(int slot, int all){
  struct Plan* p = plans + slot;
  if (!all) for (int i = 0; i < p->count; ++i){
    struct Tile* t = &p->jobs[i];
    if (t->k >= FINE) continue;
    int value = g_peak[t->k][(t->y & 31) * SIDE + (t->x & 31)];
    if (value > survey->high[t->k]) survey->high[t->k] = value;
    if (value != survey->high[t->k] || !(value & 1)) survey->sea[t->k] = 0;
  }
  for (int k = 0; k < FINE; ++k) if (all || k == (int)(serial & 3)) survey_level(k);
}

/* Which of the two plans this process writes or reads. */
void relief_bank(int slot){ plan = plans + slot; }

/* Single-hand equivalent used by the still viewer and reference tests. */
void relief_follow(struct Camera* c, int all){
  int jobs = relief_prepare(c, all, 0);
  for (int i = 0; i < jobs; ++i) relief_job(i);
  relief_survey(plan == plans ? 0 : 1, 1);
}
