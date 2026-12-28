#ifndef VIEW_H_
#define VIEW_H_
#include "fx.h"
#include "cover.h"

/* The picture of the land. It is not made of triangles: for every direction round the eye (see RING_TURN) a
 * ray walks outwards over the land and finds, step by step, what rises above everything nearer (march.c). What
 * it finds goes into the *ring*: a picture in which the columns are directions and the rows are angles above
 * and below the horizon. From the ring the picture on the screen is taken, turned and tilted as the eye is
 * (warp.c). So the land can be changed anywhere at any time, and one can fly on one's back.
 *
 *   relief.c   the land as the rays see it: height and lit colour of every cell, in seven windows round the
 *              eye, each with cells twice as large as the one before
 *   sky.c      what is behind everything, all round, painted a little at a time
 *   march.c    the rays: land, water and what it mirrors, haze
 *   warp.c     ring to screen
 *
 * Several processes share the work (crew.h). */

#define VIEW_W 320
#define VIEW_H 236                   /* what a user program can reach of the 240 rows there are */
#define FOCAL 208                    /* pixels: 75 degrees from side to side, at rest */

/* The eye. Its axes are 2.14 and stand at right angles. */
struct Camera {
  int x;                             /* 16.16 m */
  int y;
  int z;
  short right[3];
  short up[3];
  short ahead[3];
  short focal;                       /* less, the faster one is */
};

/* A colour of light: 256 is "as painted". */
struct Tint {
  short r;
  short g;
  short b;
  short spare;
};

/* Same terrain and simulation, different light and surface treatments.
 * The parent chooses one at a cut. Each hand reads the published Hour. */
#define BIOME_EMERALD 0
#define BIOME_CITADEL 1
#define BIOME_SHALLOWS 2
#define BIOME_CALDERA 3
#define BIOME_CRYO 4
#define BIOME_TAKEN 5
#define BIOMES 6

/* The light of the hour. */
struct Hour {
  struct Tint sun;                   /* what the sun gives to a surface that faces it */
  struct Tint sky;                   /* what comes from everywhere else */
  short sun_yaw;                     /* where it stands, 65536 to the turn, */
  short sun_up;                      /* and how high */
  unsigned sky_top;                  /* 0xRRGGBB, from the zenith */
  unsigned sky_middle;
  unsigned sky_low;                  /* to the horizon */
  unsigned glow;                     /* round the sun */
  unsigned water_deep;               /* the colour of deep water, and of shallow */
  unsigned water_shoal;
  int haze;                          /* metres after which half of the colour is that of the air */
  short biome;                       /* BIOME_* */
  short clouds;                      /* 0..16 */
  short rain;                        /* 0..16, dry through thunderstorm */
  short night;                       /* 0..256 from sunset into moonlight */
  short mist;                        /* 0..16: what lies on low land */
};

/* ---- relief.c ---- */

#define LEVELS 7
#define WINDOW_SIZE 512              /* cells a side */
#define WINDOW_WORDS 262144
/* A word: the height in 1/64 m, its two lowest bits KIND_*, in the upper half; the lit colour, five bits of
 * blue, six of green, five of red, in the lower. Cell k's side is 2^k / 4 m. The windows lie in blocks of 32 x 32
 * words, a page each, and go round: cell x, y of the whole land is at WINDOW_AT(x, y) if it is in the window. */
#define WINDOW_AT(x, y) ((((y) & 480) << 9) | (((x) & 480) << 5) | (((y) & 31) << 5) | ((x) & 31))
#define KIND_LAND 0
#define KIND_WATER 1                 /* the lower half: depth, foam and flow instead of a colour */
#define KIND_SHEEN 2                 /* wet: mirrors a little */
/* White at full precision is reserved by the dither headroom. A sheen
 * with that value is a black mirror, with no material tint or ripples. */
#define BLACK_MIRROR 65535
#define KIND_LAMP 3                  /* shines by itself */
/* Wet words carry depth in quarter metres, five bits of bottom cover,
 * then a four-way current and speed or a sea flag. On dry beach reached
 * by the swash, the low six bits instead measure height in 1/32 m. */
#define WET_DEEP 63
#define WET_COVER 6
#define WET_CURRENT 11
#define WET_SEA 32768
#define WET_BEACH 49152
extern unsigned* g_cracks;            /* 256-square cracks, signed tone in low byte */
extern unsigned g_paint[COVERS];      /* white-light RGB per cover on this hand */
extern unsigned* g_window[LEVELS];
extern unsigned* g_floor;            /* one-metre ground without the water plane */
extern int* g_peak[LEVELS];          /* highest point per 16-square tile, 1/256 m */
/* What the sides of the stamps in window 0..3 look like (StampCell.wall), cell by cell as in the window, NO_STAMP where
 * there is none; and for each of their tiles, 32 x 32 a window, whether there is any. */
#define NO_STAMP 255
extern unsigned char* g_side[4];
extern unsigned char* g_sided;

int relief_init(void);
/* Direct sunlight at a world position (16.16 m), 0..256. */
int relief_sun(int x, int y, int z);
/* Orange light from nearby lava, 0..256 at a 16.16 world position. */
int relief_lava(int x, int y, int z);
/* The light has changed: shadows and all windows are to be made anew, little by little. */
void relief_hour(struct Hour* h);
/* Set the cloud clock in beats before publishing any tile jobs. */
void relief_time(int time);
/* 0 drains all edits, 1, 2 and 3 budget 72, 36 and 11 tiles per picture.
 * 4 keeps the same reduced grants with a one-metre near grid at speed.
 * RELIEF_HIDDEN: no rays are cast, all hands work on the land. */
#define RELIEF_HIDDEN 5
void relief_budget(int pressure);
/* Sea level in metres from the current shared plan. */
int relief_sea(void);
/* Move the windows with the eye and bring what is new or has changed up to date; `all`: everything at once. */
void relief_follow(struct Camera* c, int all);
/* The same in pieces for the crew: how many jobs there are, one of them, how far the rays may go in window k. If the
 * rays run `beside` the jobs, they do not reach the tiles that are only coming. `all`: */
#define RELIEF_ALL 1                 /* everything, in full size: for tests and stills */
#define RELIEF_CUT 2                 /* another place, to be seen at once: what is there serves, what is not begins small */
#define RELIEF_CUT_HIDDEN 3          /* another place behind closed shutters: whatever fits into the pictures */
int relief_prepare(struct Camera* c, int all, int beside);
int relief_settled(void);
void relief_forget(void);
void relief_job(int i);
int relief_reach(int k);
/* The crew writes one plan while the other is worked on: choose 0 or 1 in each process. */
void relief_bank(int slot);
/* Between the last job of a plan and the next rays; then the highest point of window 0..3 in 1/256 m is known. */
void relief_survey(int slot, int all);
int relief_high(int k, int* sea);

/* ---- sky.c ---- */

#define RING_TURN 1152               /* columns to the turn */
#define RING_ROWS 512
#define RING_HORIZON 180             /* the row of the horizon; rows above it look up */
/* Above the ring, take every second row up to vertical and store it
 * at the end of the same column. Haze occupies the intervening rows. */
extern unsigned short* g_sky;
#define SKY_CAP (RING_TURN / 4 - RING_HORIZON)
#define SKY_AT(r) ((r) < 0 ? SKY_ROWS + ((r) >> 1) : (r))
#define SKY_ROWS 256
int sky_init(void);
/* Cloud density at a point in metres, for the view from above. */
int sky_deck(int x, int y);
extern unsigned char* g_deck;       /* the same as a table: 256 x 256, 16 m apart */
/* Paint `columns` more directions of the sky; all of them if the number is RING_TURN. */
void sky_paint(struct Hour* h, int columns, int time);
void sky_range(struct Hour* h, int first, int columns, int time);

/* ---- march.c ---- */

extern unsigned* g_ring;             /* RING_TURN x RING_ROWS words: nearness << 16 | colour */
int march_init(void);
/* Per worker before march_begin. Zero means full detail. A cut advances
 * epoch by at least eight to drop every saved distant ridge. */
void march_quality(int reduction, unsigned epoch);
/* Resolve the side of the water before the game edits the map. Workers
 * adopt the returned depth with reset set, bypassing a second decision. */
int march_dive(struct Camera* c, int depth, int reset);
/* Set the eye, once for a picture; how many columns there are to do, and the first one. */
void march_begin(struct Camera* c, struct Hour* h, int time);
extern int g_first_column;
extern int g_paired;                 /* the ring has one column for each two directions, side by side */
extern int g_columns;                /* zero requests the direct high view */
/* Beneath the last reliable ring row, project straight into the near
 * windows. The slope table ends 76 degrees below the horizon. */
#define PLUMB_ROW (RING_HORIZON + RING_TURN * 75 / 360)
unsigned march_plumb(int x, int y);
/* Negative ring rows see the overhead sky or the surface from below. */
unsigned march_overhead(int az, int row);
extern int g_clouds;                 /* private snapshot for each warp worker */
/* From high up: ring-format samples for every second pixel of a row of the screen, y over its middle, without rays. */
void march_high(int y, unsigned* out);
void march_columns(int from, int to);

/* ---- warp.c ---- */

extern unsigned short* g_pic;        /* VIEW_W * VIEW_H pixels, 0x0BGR */
extern unsigned short* g_deep;       /* nearness of each pixel */
#define DEEP_AT_1M 524288            /* 65535 at 8 m and nearer */
void warp_init(void);
/* The direction of a vector, 65536 to the turn, and its length if wanted. */
int warp_angle(int y, int x, int* length);
/* Project the local spore field into private scratch on each hand. */
void warp_spores(struct Camera* c, int active, int time);
/* Rows row0..row1 - 1 of the screen from the ring. */
void warp_rows(struct Camera* c, int row0, int row1);

#endif
