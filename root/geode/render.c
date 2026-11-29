#include "geode.h"
#include "gfx_defs.h"
#include "plat.h"

/*
 * The column renderer.
 *
 * Each fan column (geode.h, "View") is one ray across the (x, z) grid,
 * stepped cell by cell with a DDA so every block edge is crossed exactly. In
 * a cell the ray's vertical fan of view rows meets that column's solid runs;
 * the rows that hit a run are drawn and never touched again, so the fan is
 * filled front to back with no overdraw. Which rows hit is decided with the
 * ray table (geode.h, "Render tables") instead of projecting heights to the
 * screen: the whole renderer runs on compares, adds, and table lookups, with
 * a handful of multiplies per column and one per wall pixel.
 *
 * For a run [a, b) of solid blocks in a cell entered at distance d_in and
 * left at d_out, a descending row r (below the horizon) hits the run when
 *   its ray is below b at d_out, and not below a at d_in;
 * it hits the run's front wall if it is already below b at d_in, and its top
 * face otherwise. An ascending row (above the horizon) hits when
 *   its ray is below b at d_in, and not below a at d_out;
 * the front wall if it is not below a at d_in, the bottom face otherwise.
 * ("Distance" throughout is the ray's parameter d in its band's units.)
 *
 * A frame is rendered an item at a time (struct Item): eight fan columns of
 * one band, over the rows of them the view samples. Presenting then writes
 * each view row from the fan (render_present).
 *
 * Three implementations draw the same fan:
 *   - the reference renderer tests every free row of every cell one by one;
 *   - the C renderer (c_run and friends) keeps free rows as intervals and
 *     skips cells with one compare;
 *   - gfx.s reimplements the C renderer's hot paths with identical
 *     arithmetic. `geode selftest` compares it against C pixel for pixel.
 * The host harness also checks the finished picture against a ray tracer
 * that shares none of this (host/truth.c).
 */

unsigned short* g_fan;
int g_render_face_ids;
int g_render_c_only;
int g_render_overflow_cells;

/* Free intervals a column tracks besides the lowest. If a cell would split
 * more, the lowest sliver is given up (see keep_free). */
#define IV_MAX 12
/* A ray whose component along an axis is smaller than this (16.16) is taken
 * never to cross that axis's column boundaries: its reciprocal would not fit. */
#define RAY_AXIS_MIN 64
/* A march may start away from the eye (see "Starting a march away from the
 * eye"); a start fewer columns out than this is not worth setting up. */
#define SKIP_LEAST 4

/*
 * Rendering state: the frame's constants and one view column's ray and free
 * rows. Every member is an int at the offset gfx_defs.h names, because gfx.s
 * reads and writes this block directly. Cells are record indices (geode.h,
 * "World layout"), never pointers, so the C renderer also runs on the host.
 */
struct Col {
  /* Frame and band constants. */
  int cam_x;                        /* eye position, 16.16 */
  int cam_y;
  int cam_z;
  int split;                        /* rows from here down descend (struct View) */
  int max_dist;                     /* the band's: rays stop here, 16.16 */
  int tex_dist;                     /* faces entered beyond this are flat-colored */
  int jump_x;                       /* cell-index distance between tiles along x: see c_run */
  int jump_z;
  /* The ray. Its direction has the band's forward component, so distances
   * along it are in the band's units (struct Band). */
  int side_x;                       /* distance to the next x / z cell boundary */
  int side_z;
  int delta_x;                      /* distance between successive x / z boundaries */
  int delta_z;
  int rx;                           /* ray direction, 16.16 */
  int rz;
  int step_x;                       /* cell-index step along x: -1 or +1 */
  int step_z;                       /* along z: -TILE_STRIDE or +TILE_STRIDE */
  int cell;                         /* current cell */
  int d_entry;                      /* distance at which the ray entered `cell` */
  int entered;                      /* -1 start cell, 0 through an x face, 1 through a z face */
  /* For texturing horizontal faces (c_flat). A band's rays can be much
   * shorter than their parameter, so travel inside a cell is measured along
   * the axis the ray moves faster on, where a cell is one block across
   * whatever the band: rx8 and rz8 are the direction over its larger
   * component, in 1/128ths (one of them is 128 either way), and flat_scale
   * is that larger component times 128, so that the high word of a distance
   * times flat_scale is the travel along that axis in 1/128 blocks. */
  int rx8;
  int rz8;
  int flat_scale;
  /* Free rows. */
  int ybot;                         /* lowest free interval is rows [ytop, ybot) */
  int ytop;
  int iv_count;                     /* further free intervals above it */
  int col;                          /* fan column */
  int col_off;                      /* byte offset of this column's row 0 in g_fan */
  int iv_top[IV_MAX];               /* highest first; the last entry is the next lowest */
  int iv_bot[IV_MAX];
  /* More of the band. */
  int row_lo;                       /* its rows are [row_lo, row_hi) */
  int row_hi;
  int near_scan;                    /* struct Band */
  unsigned depth_scale;
  int cos_pitch;                    /* 2.14: for row_below */
  int sin_pitch;
};

/*
 * The page gfx.s works from: the column state, then copies of every pointer
 * and small table its loops read. A view ray's lookups already spread over
 * the ray table, a map tile, the block and light columns, and the shade
 * tables, and the TLB has 16 entries, replaced oldest first (docs/ISA.md;
 * the emulator's tlb.rs). Globals scattered over a dozen more pages kept
 * being evicted by those lookups and refilled, which cost a fifth of the
 * frame; on one page they are one entry. For the same reason an item's
 * columns are set up and marched without leaving gfx.s (gfx_item).
 *
 * One per process, allocated at a page boundary and never shared: fork
 * copies it, so each render process has its own. The members after `col`
 * are read by gfx.s alone, at the CS_* offsets of gfx_defs.h, and only the
 * Dioptase build lays them out as those offsets say (a host pointer is
 * wider); the C renderer uses the globals they are copied from.
 */
/* What rendering an item needs besides the column state: a block of ints
 * in struct Hot at the offsets gfx_defs.h names (CS_IT_*), written by C and
 * read by gfx_item, which also keeps the last two up to date. */
struct ItemWork {
  /* The item being rendered. */
  int row0;                         /* its rows are [row0, row1) */
  int row1;
  /* What item_skip chose for it: the distance its lowest row reaches the
   * chosen square's top at (0: no skipping), and that square's reach. */
  int skip_until;
  int skip_reach;
  /* The frame begun. From one fan column to the next the ray changes by
   * right / FOCAL, whatever the band (16.16). */
  int ray_step_x;
  int ray_step_z;
  int eye_cell;                     /* the cell the eye is in */
  int eye_x;                        /* and its column */
  int eye_z;
  /* How far the eye is from the next column boundary going up each axis
   * (pos) or down it (neg), 16.16 blocks. */
  int near_x_pos;
  int near_x_neg;
  int near_z_pos;
  int near_z_neg;
  /* Where this process's columns left the fan unfilled, in the frame so
   * far. Presenting uses the two rows to skip work: above sky_from every
   * pixel it rendered is unfilled, and from sky_until down none is (except
   * rows a column dropped: CS_DROPPED). */
  int sky_from;
  int sky_until;
  int spare[49];                    /* up to 256 bytes, where the clamp tables start */
};

struct Hot {
  struct Col col;
  unsigned short* fan;              /* g_fan, and likewise below */
  unsigned* cmap;
  unsigned char* vox;
  unsigned char* light;
  unsigned char* runs;
  unsigned* ray;                    /* g_view->ray */
  unsigned short* shade;
  unsigned short* flat;
  int world_top;
  int* tau;                         /* g_view->tau */
  int work[61];                     /* CS_CURSOR up to CS_BLOCKS: gfx.s's own working state */
  struct BlockInfo blocks[64];      /* g_blocks, padded to 256 bytes */
  unsigned char lightmap[1024];     /* g_lightmap */
  struct ItemWork item;
  /* Clamp tables for texture coordinates in 1/128 blocks, biased by
   * GD_SAT_BIAS: sat_u gives the texel column times 16, sat_v the row. */
  unsigned char sat_u[1024];
  unsigned char sat_v[1024];
};
static struct Hot* hot;
/* A word of gfx.s's working state, by its CS_* offset. */
#define HOT_WORK(offset) (hot->work[((offset) - CS_CURSOR) / 4])

/* The world as the frame being rendered sees it (render_set_dry): the column
 * records and run lists to march through, and the block type, besides air,
 * that a ray passes through (BLOCK_STOPS). The ordinary view has g_cmap,
 * g_runs and BLOCK_AIR; the view from under water has the dry tables and
 * BLOCK_WATER. Every renderer here, the reference one included, reads the
 * world through these three, and gfx.s through their copies in struct Hot. */
static unsigned* view_cmap;
static unsigned char* view_runs;
static int view_clear;

/* Hot paths in gfx.s (Dioptase build only); the C versions below are their
 * specification. Each takes the struct Col at the start of a struct Hot. */
void gfx_item(struct Col* c, int col, int rx, int rz);
void gfx_wall(struct Col* c, int r0, int n, int cell, int lo, int hi);
void gfx_flat(struct Col* c, int r0, int n, int cell, int plane, int top);
void gfx_fill(struct Col* c, int r0, int n, int color);
void gfx_sky_rows(unsigned short* out, unsigned short* sky, int rows);
void gfx_warp(unsigned short* out, unsigned short* fan, unsigned* warp, unsigned short* sky, int row0, int rows);

/* Whether a member of the structure at `base` is not at the offset
 * gfx_defs.h gives it. bcc has no pointer difference, and the host cannot
 * cast a pointer to int. */
static int layout_differs(void* base, void* member, int expected){
#ifdef GEODE_HOST
  return (int)((char*)member - (char*)base) != expected;
#else
  return (int)member - (int)base != expected;
#endif
}

/* Whether struct Hot's members for gfx.s are not where gfx_defs.h says. */
static int hot_layout_differs(void){
#ifdef GEODE_HOST
  return 0;
#else
  struct Hot* h = hot;
  int bad = sizeof(struct Hot) != CS_HOT_BYTES;
  bad |= layout_differs(h, &h->fan, CS_FAN) | layout_differs(h, &h->cmap, CS_CMAP);
  bad |= layout_differs(h, &h->vox, CS_VOX) | layout_differs(h, &h->light, CS_LIGHT);
  bad |= layout_differs(h, &h->runs, CS_RUNS) | layout_differs(h, &h->ray, CS_RAY);
  bad |= layout_differs(h, &h->shade, CS_SHADE) | layout_differs(h, &h->flat, CS_FLAT);
  bad |= layout_differs(h, &h->world_top, CS_WORLD_TOP) | layout_differs(h, &h->tau, CS_TAU);
  bad |= layout_differs(h, h->work, CS_CURSOR);
  bad |= layout_differs(h, h->blocks, CS_BLOCKS) | layout_differs(h, h->lightmap, CS_LIGHTMAP);
  bad |= layout_differs(h, h->sat_u, CS_SAT_U) | layout_differs(h, h->sat_v, CS_SAT_V);
  struct ItemWork* item = &h->item;
  bad |= layout_differs(h, &item->row0, CS_IT_ROW0) | layout_differs(h, &item->row1, CS_IT_ROW1);
  bad |= layout_differs(h, &item->skip_until, CS_IT_SKIP_UNTIL) | layout_differs(h, &item->skip_reach, CS_IT_SKIP_REACH);
  bad |= layout_differs(h, &item->ray_step_x, CS_IT_RAY_STEP_X) | layout_differs(h, &item->ray_step_z, CS_IT_RAY_STEP_Z);
  bad |= layout_differs(h, &item->eye_cell, CS_IT_EYE_CELL) | layout_differs(h, &item->eye_x, CS_IT_EYE_X);
  bad |= layout_differs(h, &item->eye_z, CS_IT_EYE_Z) | layout_differs(h, &item->near_x_pos, CS_IT_NEAR_X_POS);
  bad |= layout_differs(h, &item->near_x_neg, CS_IT_NEAR_X_NEG) | layout_differs(h, &item->near_z_pos, CS_IT_NEAR_Z_POS);
  bad |= layout_differs(h, &item->near_z_neg, CS_IT_NEAR_Z_NEG) | layout_differs(h, &item->sky_from, CS_IT_SKY_FROM);
  bad |= layout_differs(h, &item->sky_until, CS_IT_SKY_UNTIL);
  /* Column setup in gfx_item is written around these (geode.h, world.c). */
  bad |= TILE_RECORDS - TILE_CELLS != GD_TILE_JUMP_X || TILE_CELLS != GD_TILE_CELLS || WORLD_W != GD_WORLD_W;
  bad |= WORLD_TILES * TILE_RECORDS - TILE_CELLS * TILE_STRIDE != GD_TILE_JUMP_Z || TILE_STRIDE != GD_TILE_STRIDE;
  bad |= TILE_RECORDS != 1 << GD_TILE_RECORDS_SHIFT || WORLD_TILES * TILE_RECORDS != 1 << GD_TILE_ROW_SHIFT;
  bad |= TILE_STRIDE != 1 << GD_TILE_STRIDE_SHIFT || RAY_AXIS_MIN != GD_RAY_AXIS_MIN;
  bad |= FX_RECIP_MAX != GD_FX_RECIP_MAX || SKIP_LEAST != 1 << GD_SKIP_LEAST_SHIFT;
  bad |= CS_SAT_U + GD_SAT_BIAS != CS_SAT_U_MID || CS_SAT_V + GD_SAT_BIAS != CS_SAT_V_MID;
  bad |= CS_GEN_NEW_BOT + 56 > CS_WALL_LO || CS_WALL_BLOCK_TOP + 4 > CS_CLEAR_BLOCK;
  bad |= CS_CLEAR_BLOCK + 4 > CS_BLOCKS || BLOCK_COUNT > 64;
  /* gfx_wall reaches a column's light from its blocks, and takes air for 0. */
  bad |= WORLD_H != GD_COLUMN_LIGHT || g_light != g_vox + WORLD_H || BLOCK_AIR != 0;
  return bad;
#endif
}

int render_init(void){
  struct Col c;
  int bad = 0;
  bad |= layout_differs(&c, &c.cam_x, CS_CAM_X) | layout_differs(&c, &c.cam_y, CS_CAM_Y);
  bad |= layout_differs(&c, &c.cam_z, CS_CAM_Z) | layout_differs(&c, &c.split, CS_SPLIT);
  bad |= layout_differs(&c, &c.max_dist, CS_MAX_DIST) | layout_differs(&c, &c.tex_dist, CS_TEX_DIST);
  bad |= layout_differs(&c, &c.jump_x, CS_JUMP_X) | layout_differs(&c, &c.jump_z, CS_JUMP_Z);
  bad |= layout_differs(&c, &c.side_x, CS_SIDE_X) | layout_differs(&c, &c.side_z, CS_SIDE_Z);
  bad |= layout_differs(&c, &c.delta_x, CS_DELTA_X) | layout_differs(&c, &c.delta_z, CS_DELTA_Z);
  bad |= layout_differs(&c, &c.rx, CS_RX) | layout_differs(&c, &c.rz, CS_RZ);
  bad |= layout_differs(&c, &c.step_x, CS_STEP_X) | layout_differs(&c, &c.step_z, CS_STEP_Z);
  bad |= layout_differs(&c, &c.cell, CS_CELL) | layout_differs(&c, &c.d_entry, CS_D_ENTRY);
  bad |= layout_differs(&c, &c.entered, CS_ENTERED) | layout_differs(&c, &c.rx8, CS_RX8);
  bad |= layout_differs(&c, &c.rz8, CS_RZ8) | layout_differs(&c, &c.ybot, CS_YBOT);
  bad |= layout_differs(&c, &c.flat_scale, CS_FLAT_SCALE);
  bad |= layout_differs(&c, &c.ytop, CS_YTOP) | layout_differs(&c, &c.iv_count, CS_IV_COUNT);
  bad |= layout_differs(&c, &c.col, CS_COL) | layout_differs(&c, &c.col_off, CS_COL_OFF);
  bad |= layout_differs(&c, c.iv_top, CS_IV_TOP);
  bad |= layout_differs(&c, c.iv_bot, CS_IV_BOT);
  bad |= layout_differs(&c, &c.row_lo, CS_ROW_LO) | layout_differs(&c, &c.row_hi, CS_ROW_HI);
  bad |= layout_differs(&c, &c.near_scan, CS_NEAR_SCAN) | layout_differs(&c, &c.depth_scale, CS_DEPTH_SCALE);
  bad |= layout_differs(&c, &c.cos_pitch, CS_COS_PITCH) | layout_differs(&c, &c.sin_pitch, CS_SIN_PITCH);
  if (bad || sizeof(struct Col) != CS_BYTES || VIEW_H != GD_VIEW_H || VIEW_W != GD_VIEW_W ||
      RAY_ROWS * 4 != 1 << GD_RAY_HEIGHT_SHIFT || COLUMN_SHIFT != GD_COLUMN_SHIFT ||
      FOCAL != GD_FOCAL || FOG_START != GD_FOG_START || FOG_SHIFT != GD_FOG_SHIFT ||
      FOG_LEVELS - 1 != GD_FOG_MAX || IV_MAX != 12 || RUNS_MAX != 4 || FAN_COL_SHIFT != GD_FAN_COL_SHIFT ||
      FAN_COL_BYTES != GD_FAN_COL_BYTES || TAU_SHIFT != GD_TAU_SHIFT || SKY_BIT != GD_SKY_BIT ||
      VIEW_H / 2 != GD_VIEW_MID || VIEW_W * 2 != GD_VIEW_ROW_BYTES || VIEW_W / 8 != GD_VIEW_QUADS ||
      VIEW_H * 4 - 4 != GD_WARP_STEP_NEXT){
    return -2;
  }

  /* One page on Dioptase (CS_HOT_BYTES, checked below); the host's pointers
   * are wider and its struct a little larger. */
  hot = (struct Hot*)plat_alloc(sizeof(struct Hot));
  if (hot == NULL) return -1;
  if (hot_layout_differs()) return -2;
  /* gfx_wall reaches the view's other wall tables from its tau. */
  struct View* v = g_view;
  if (layout_differs(v->tau, v->tau_step, GD_TAU_STEP) || layout_differs(v->tau, v->seg_bot, GD_SEG_BOT) ||
      layout_differs(v->tau, v->seg_top, GD_SEG_TOP)){
    return -2;
  }
  for (int i = 0; i < 1024; ++i){
    int texel = (i - GD_SAT_BIAS) >> 3;
    if (texel < 0) texel = 0;
    if (texel > 15) texel = 15;
    hot->sat_u[i] = (unsigned char)(texel << 4);
    hot->sat_v[i] = (unsigned char)texel;
  }
  g_fan = (unsigned short*)plat_shared_pages(FAN_BYTES);
  if (g_fan == NULL) return -1;
  /* Shared memory is a file's pages, each read in when first touched: do
   * that now, not in the first frames. */
  fill_words((unsigned*)g_fan, SKY_BIT * 0x00010001u, FAN_BYTES / 4);
  return 0;
}

/* Bring the hot page's copies of the globals up to date. The light map and
 * the block table (animated textures) change between frames, and the view
 * alternates between two buffers. */
static void hot_refresh(void){
  if (view_cmap == NULL) render_set_dry(0);
  hot->fan = g_fan;
  hot->cmap = view_cmap;
  hot->vox = g_vox;
  hot->light = g_light;
  hot->runs = view_runs;
  HOT_WORK(CS_CLEAR_BLOCK) = view_clear;
  hot->ray = g_view->ray;
  hot->tau = g_view->tau;
  hot->shade = g_shade;
  hot->flat = g_flat;
  hot->world_top = g_world_top;
  for (int i = 0; i < BLOCK_COUNT; ++i) hot->blocks[i] = g_blocks[i];
#ifdef GEODE_HOST
  for (int i = 0; i < 1024; ++i) hot->lightmap[i] = g_lightmap[i];
#else
  copy_words(hot->lightmap, g_lightmap, 256);
#endif
}

/* The ray-table entry of view row r at height h, as a pointer: the entry of
 * the row above is the word before it. */
#define RAY_PTR(r, h) (&RAY_AT(r, h))

/* Where along the face it entered through the ray crossed into the current
 * cell: the world z coordinate for an x face, x for a z face (16.16). */
static int entry_hit(struct Col* c){
  return c->entered == 0 ? c->cam_z + fx_mul(c->d_entry, c->rz) : c->cam_x + fx_mul(c->d_entry, c->rx);
}

/* The cell the ray was in before `cell`. Stepping back from the first cell
 * of a tile lands on that tile's border record, and the cell before it is
 * the last one of the neighboring tile (see c_run). */
static int prev_cell_of(struct Col* c, int cell){
  int back = cell - (c->entered == 0 ? c->step_x : c->step_z);
  if (COL_GAP(view_cmap[back]) == COL_GUARD) back -= c->entered == 0 ? c->jump_x : c->jump_z;
  return back;
}

/* A color that identifies face `face` of the block at height y in `cell`
 * (g_render_face_ids). */
int render_face_id(int cell, int y, int face){
  unsigned h = (unsigned)cell * 2654435761u + (unsigned)y * 40503u + (unsigned)face * 9176u;
  return (int)((h >> 12) & 0x0FFF);
}

#ifdef GEODE_HOST
#include <stdio.h>
int g_trace_col = -1;
int g_trace_row = -1;
#endif

/* ------------------------------------------------------------------------
 * Frame and column setup
 * ---------------------------------------------------------------------- */

/* The camera's level axes for the frame begun, and the ray direction of the
 * current band's fan column 0. A fan column's ray is
 *   forward * F + right * (column + 0.5 - cols / 2) / FOCAL,
 * so from one column to the next it changes by right / FOCAL (struct
 * ItemWork's ray_step_*) whatever the band. All 16.16. */
static int forward_x;
static int forward_z;
static int ray0_x;
static int ray0_z;
static int band_set;                /* the band `c` and ray0 are set up for, or -1 */

/* Starting a march away from the eye.
 *
 * Seen from above (flying, or from a cliff), the ground near the eye is far
 * below, and a ray crosses a good many columns before any of its rows is
 * low enough to touch one. A tilted view marches that stretch once for
 * every band. So where it is certain that nothing can be seen, the march
 * starts further out (column_setup): in the state the stepping would have
 * reached there, having drawn nothing on the way.
 *
 * It is certain within SKIP_LEVELS squares of columns around the eye, of
 * growing size, when every column top in a square is below the eye
 * (world_top_near): until the lowest of an item's rows has come down to
 * that height, none of its rows can meet anything in the square. So in a
 * square a ray may skip to where that row reaches the square's highest top
 * (from the ray table) or to where the ray leaves the square, whichever is
 * nearer. An item picks the square that lets a typical ray skip farthest
 * (item_skip), and each of its rays skips as far as that square allows it. */
#define SKIP_LEVELS 4
static int skip_top[SKIP_LEVELS];   /* the highest top in each square, or WORLD_H if none helps */
static int skip_blocks[SKIP_LEVELS];    /* how far, in columns along either axis, each square surely reaches */
static int skip_frame;              /* some square's tops are all below the eye */

/* Fill the frame constants of `c` from `cam`. */
static void frame_setup(struct Col* c, struct Camera* cam){
  int sin_yaw = g_sin[cam->yaw & ANGLE_MASK] << SIN_TO_FIX;
  int cos_yaw = g_sin[(cam->yaw + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
  c->cam_x = cam->x;
  c->cam_y = cam->y;
  c->cam_z = cam->z;
  c->split = g_view->split;
  c->cos_pitch = g_view->cos_pitch;
  c->sin_pitch = g_view->sin_pitch;
  forward_x = cos_yaw;
  forward_z = sin_yaw;
  /* right = (-sin, cos): +z is to the right when facing +x */
  struct ItemWork* item = &hot->item;
  item->ray_step_x = -sin_yaw / FOCAL;
  item->ray_step_z = cos_yaw / FOCAL;
  int eye_x = cam->x >> FIX_SHIFT;
  int eye_z = cam->z >> FIX_SHIFT;
  item->eye_x = eye_x;
  item->eye_z = eye_z;
  item->eye_cell = CELL(eye_x, eye_z);
  item->near_x_neg = cam->x & FIX_MASK;
  item->near_x_pos = FIX_ONE - item->near_x_neg;
  item->near_z_neg = cam->z & FIX_MASK;
  item->near_z_pos = FIX_ONE - item->near_z_neg;
  band_set = -1;
  /* The squares of 1, 2, 4, and 8 coarse squares each way. */
  skip_frame = 0;
  for (int level = 0; level < SKIP_LEVELS; ++level){
    int reach = 1 << level;
    int top = world_top_near(cam->x >> FIX_SHIFT, cam->z >> FIX_SHIFT, reach);
    skip_blocks[level] = reach * COARSE_CELLS - 1;
    skip_top[level] = top <= (cam->y >> FIX_SHIFT) && top < RAY_HEIGHTS ? top : WORLD_H;
    if (skip_top[level] < WORLD_H) skip_frame = 1;
  }
}

/* Choose the square for an item whose lowest row is `row`: the one in
 * which a ray that crosses a column per unit of distance skips farthest.
 * Only a row that descends says anything about the rows above it. */
static void item_skip(struct Col* c, int row){
  struct ItemWork* item = &hot->item;
  item->skip_until = 0;
  if (!skip_frame || row < c->split) return;
  int best = 0;
  for (int level = 0; level < SKIP_LEVELS; ++level){
    if (skip_top[level] >= WORLD_H) continue;
    int until = (int)RAY_AT(row, skip_top[level]);
    int inside = skip_blocks[level] << FIX_SHIFT;
    int far = until < inside ? until : inside;
    if (far > best){
      best = far;
      item->skip_until = until;
      item->skip_reach = skip_blocks[level];
    }
  }
}

/* Set `c` and the ray directions up for band `index` of the view. */
static void band_setup(struct Col* c, int index){
  struct Band* band = &g_view->band[index];
  c->max_dist = band->max_dist;
  c->tex_dist = band->tex_dist;
  c->near_scan = band->near_scan;
  c->depth_scale = band->depth_scale;
  c->row_lo = band->row0;
  c->row_hi = band->row1;
  int step_x = hot->item.ray_step_x;
  int step_z = hot->item.ray_step_z;
  ray0_x = fx_mul(forward_x, band->forward) - step_x * (band->cols / 2 - 1) - step_x / 2;
  ray0_z = fx_mul(forward_z, band->forward) - step_z * (band->cols / 2 - 1) - step_z / 2;
  band_set = index;
  /* What gfx_row_below remembers was for another band's rows. */
  HOT_WORK(CS_ASKED_D) = 0;
}

/* Start fan column `col` with ray direction (rx, rz) at the eye, its rows
 * [row0, row1) free. */
static void column_setup(struct Col* c, int col, int rx, int rz, int row0, int row1){
  int ax = rx < 0 ? -rx : rx;
  int az = rz < 0 ? -rz : rz;
  int frac_x = c->cam_x & FIX_MASK;
  int frac_z = c->cam_z & FIX_MASK;
  c->col = col;
  c->col_off = col << FAN_COL_SHIFT;
  c->step_x = rx < 0 ? -1 : 1;
  c->step_z = rz < 0 ? -TILE_STRIDE : TILE_STRIDE;
  /* Stepping onto a tile's border record continues in the next tile: over the
   * two border records and the rest of the tile's index range. */
  c->jump_x = rx < 0 ? -(TILE_RECORDS - TILE_CELLS) : TILE_RECORDS - TILE_CELLS;
  c->jump_z = rz < 0 ? -(WORLD_TILES * TILE_RECORDS - TILE_CELLS * TILE_STRIDE)
                     : WORLD_TILES * TILE_RECORDS - TILE_CELLS * TILE_STRIDE;
  /* A ray nearly parallel to an axis never crosses that axis's boundaries. */
  c->delta_x = ax < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_recip(ax);
  c->delta_z = az < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_recip(az);
  c->side_x = ax < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_mul(rx < 0 ? frac_x : FIX_ONE - frac_x, c->delta_x);
  c->side_z = az < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_mul(rz < 0 ? frac_z : FIX_ONE - frac_z, c->delta_z);
  c->rx = rx;
  c->rz = rz;
  /* See struct Col. The larger component is at least the band's forward
   * component over root two, so it is far from zero. */
  int fast = ax > az ? ax : az;
  c->rx8 = (rx << 7) / fast;
  c->rz8 = (rz << 7) / fast;
  c->flat_scale = fast << 7;
  c->cell = CELL(c->cam_x >> FIX_SHIFT, c->cam_z >> FIX_SHIFT);
  c->d_entry = 1;
  c->entered = -1;
  c->ytop = row0;
  c->ybot = row1;
  c->iv_count = 0;
  int skip_until = hot->item.skip_until;
  if (skip_until == 0) return;

  /* How far this ray may skip (see "Starting a march away from the eye").
   * It leaves the square after skip_reach columns along the axis it
   * crosses columns fastest on, which takes that many of that axis's
   * delta. */
  int fastest = c->delta_x < c->delta_z ? c->delta_x : c->delta_z;
  int skip = hot->item.skip_reach * fastest;
  if (skip_until < skip) skip = skip_until;
  if (skip < SKIP_LEAST * fastest) return;
  /* Cross every boundary up to `skip`: the sides and the cell are what
   * stepping one boundary at a time arrives at. */
  int steps_x = c->side_x <= skip ? (skip - c->side_x) / c->delta_x + 1 : 0;
  int steps_z = c->side_z <= skip ? (skip - c->side_z) / c->delta_z + 1 : 0;
  if (steps_x == 0 && steps_z == 0) return;
  int x = (c->cam_x >> FIX_SHIFT) + (rx < 0 ? -steps_x : steps_x);
  int z = (c->cam_z >> FIX_SHIFT) + (rz < 0 ? -steps_z : steps_z);
  /* A ray that leaves the world inside the skip is left to march there. */
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W) return;
  c->cell = CELL(x, z);
  c->side_x += steps_x * c->delta_x;
  c->side_z += steps_z * c->delta_z;
  /* The boundary crossed last is the cell's entry. Crossing both at one
   * distance, the stepping takes z first and so enters through x. */
  int last_x = steps_x > 0 ? c->side_x - c->delta_x : -1;
  int last_z = steps_z > 0 ? c->side_z - c->delta_z : -1;
  c->entered = last_x >= last_z ? 0 : 1;
  c->d_entry = last_x >= last_z ? last_x : last_z;
}

/* ------------------------------------------------------------------------
 * Drawing rows (C versions; gfx.s has the same routines)
 * ---------------------------------------------------------------------- */

/* The flat color of texture `tex` at shade row `row` for a face of the
 * current cell, fogged by how far forward of the eye the cell was entered. */
static int far_color(struct Col* c, int row, int tex){
  int depth = (int)fx_mulhu((unsigned)c->d_entry << 1, c->depth_scale);
  int fog = (depth - FOG_START) >> FOG_SHIFT;
  if (fog < 0) fog = 0;
  if (fog > FOG_LEVELS - 1) fog = FOG_LEVELS - 1;
  return g_flat[(fog * 2 * SHADE_LEVELS + row) * FLAT_ROW_SHORTS + tex];
}

/* The height (16.16) at which the ray of view row r meets a wall at
 * distance d, for an eye at height cam_y. `d3` is d << 3, which with a slope
 * << TAU_SHIFT leaves a 16.16 product in the high word. A wall too far to
 * be textured (`far`) is a few rows tall, and each row's height is worked
 * out from its own slope. A textured wall's height is exact at the bottom
 * row of r's segment and steps evenly up from there (struct View): gfx_wall
 * computes it once a segment and adds once a row, and this is the same
 * sum. */
static int wall_height(int cam_y, int d3, int r, int far){
  if (far) return cam_y + fx_mulh(d3, g_view->tau[r]);
  int bottom = g_view->seg_bot[r];
  return cam_y + fx_mulh(d3, g_view->tau[bottom]) + (bottom - r) * fx_mulh(d3, g_view->tau_step[bottom]);
}

#ifdef GEODE_HOST
/* For the host harness's `truth` check: the wall pixels wall_seen moved off
 * a covered face, the ones it had to leave on one, and the furthest any of
 * their heights was from the end of the covered block it was moved past
 * (16.16 blocks). */
long long g_wall_moved;
long long g_wall_covered;
int g_wall_deepest;
#endif

/* The height to draw a row of a wall at. `h` is what wall_height gives the
 * row, held inside the wall's run (lo_fix to top_fix, 16.16), and `front`
 * the blocks of the column the ray came through, in front of the wall.
 *
 * A ray reaches a wall through air. So if the block in front of the one h is
 * in is solid, that block's face is covered, and it is not what the row
 * sees: wall_height is a fraction of a row off (struct View's segments, and
 * rounding), while which rows reach the wall at all is settled exactly, by
 * the ray table. The ray really meets the wall just past the nearer end of
 * that block, and the height is moved there: to the bottom of the block
 * above from the block's upper half, to the top of the block below from its
 * lower half, as long as that stays inside the run.
 *
 * "The nearer end" is the right one only while wall_height and the table
 * differ by less than half a block. They do, from three causes. A textured
 * wall's height is off by at most d / 512 for a distance d in its band's
 * units (tables.c, SEG_TOLERANCE), and d stays under about 140 even in the
 * steepest band, whose rays must drop the whole height of the world to get
 * that far: a quarter of a block. A far wall's row uses its own slope, but
 * the table treats a row within a hair of the horizon as climbing one block
 * in SLOPE_MAX_DIST (320) and wall_height does not, which at the 96 blocks
 * rays go is 0.3 of a block. Rounding adds a few 65536ths. `geode_host
 * truth` measures the worst case it meets (g_wall_deepest) and fails well
 * short of a half.
 *
 * Without this the row where a step's wall meets the ground in front of it
 * could come out as the side of the block under the step, a face buried in
 * the ground and lit by the solid block in front of it, which is to say
 * black: a dark line along the foot of the step. The same happens where a
 * wall meets a ceiling. */
static int wall_seen(int h, unsigned char* front, int lo_fix, int top_fix){
  int y = h >> FIX_SHIFT;
  int seen = h;
  if (!BLOCK_STOPS(front[y], view_clear)) return h;
  if (h & FIX_HALF){
    if (((y + 1) << FIX_SHIFT) <= top_fix) seen = (y + 1) << FIX_SHIFT;
  } else if ((y << FIX_SHIFT) > lo_fix){
    seen = (y << FIX_SHIFT) - 1;
  }
#ifdef GEODE_HOST
  if (seen != h){
    int depth = seen > h ? seen - h : h - seen;
    g_wall_moved += 1;
    if (depth > g_wall_deepest) g_wall_deepest = depth;
  }
  if (BLOCK_STOPS(front[seen >> FIX_SHIFT], view_clear)) g_wall_covered += 1;
#endif
  return seen;
}

/* Draw the front wall of `cell` into rows r0, r0 - 1, ... (n rows, going up).
 * The wall belongs to a run spanning heights [lo, hi). Each row's ray meets
 * the wall at its own height (wall_height, then wall_seen), which gives the
 * block and the texel row. */
static void c_wall(struct Col* c, int r0, int n, int cell, int lo, int hi){
  int d3 = c->d_entry << 3;
  int top_fix = (hi << FIX_SHIFT) - 1;
  int lo_fix = lo << FIX_SHIFT;
  int face = c->entered == 0 ? FACE_SIDE_X : FACE_SIDE_Z;
  int u = (entry_hit(c) >> 12) & 15;
  /* Keep u increasing toward the viewer's right on every face. */
  if (c->entered == 0 ? c->step_x < 0 : c->step_z > 0) u = 15 - u;
  unsigned char* vox = g_vox + (cell << COLUMN_SHIFT);
  /* The column the ray came through: its blocks, and its light, which is
   * the wall's. */
  unsigned char* front = g_vox + (prev_cell_of(c, cell) << COLUMN_SHIFT);
  unsigned char* light = front + WORLD_H;
  unsigned short* dst = FAN_PIXEL(c->col, r0);
  int far = c->d_entry >= c->tex_dist;
  for (int i = 0; i < n; ++i){
    /* Rounding can put the first or last row's height just outside the run. */
    int h = wall_height(c->cam_y, d3, r0 - i, far);
    if (h < lo_fix) h = lo_fix;
    if (h > top_fix) h = top_fix;
    h = wall_seen(h, front, lo_fix, top_fix);
    int y = h >> FIX_SHIFT;
    int tex = g_blocks[vox[y]].tex_side;
    int row = g_lightmap[light[y] * 4 + face];
    if (g_render_face_ids){
      *dst = (unsigned short)render_face_id(cell, y, face);
    } else if (far){
      *dst = (unsigned short)far_color(c, row, tex);
    } else {
      int v = 15 - ((h >> 12) & 15);
      *dst = g_shade[row * 256 + g_textures[tex * TEX_BYTES + u * 16 + v]];
    }
    dst -= 1;
  }
}

#ifdef GEODE_HOST
/* For the host harness's `texels` check: the textured pixels c_flat has
 * drawn, how many took a texel other than the exact one, and how many of
 * those were more than one texel from it on either axis. */
long long g_texel_checked;
long long g_texel_inexact;
long long g_texel_wrong;

/* Count one of c_flat's pixels. `reach` is the distance at which its ray
 * meets the plane and (u, v) the texel c_flat took for it. The exact texel
 * is worked out here from the ray itself in 64 bits, with none of c_flat's
 * short products, and held inside the cell as c_flat's clamp tables do. */
static void texel_check(struct Col* c, unsigned reach, int u, int v){
  long long hit_x = (long long)c->cam_x + (((long long)reach * c->rx) >> FIX_SHIFT);
  long long hit_z = (long long)c->cam_z + (((long long)reach * c->rz) >> FIX_SHIFT);
  long long in_x = (long long)c->cam_x + (((long long)c->d_entry * c->rx) >> FIX_SHIFT);
  long long in_z = (long long)c->cam_z + (((long long)c->d_entry * c->rz) >> FIX_SHIFT);
  /* The cell's corner: the ray came in through one of its faces, which is
   * on a whole number, or started inside it. */
  long long cell_x = in_x >> FIX_SHIFT;
  long long cell_z = in_z >> FIX_SHIFT;
  if (c->entered == 0){
    long long face = (in_x + FIX_HALF) >> FIX_SHIFT;
    cell_x = c->step_x > 0 ? face : face - 1;
  } else if (c->entered == 1){
    long long face = (in_z + FIX_HALF) >> FIX_SHIFT;
    cell_z = c->step_z > 0 ? face : face - 1;
  }
  long long exact_u = (hit_x - (cell_x << FIX_SHIFT)) >> 12;
  long long exact_v = (hit_z - (cell_z << FIX_SHIFT)) >> 12;
  if (exact_u < 0) exact_u = 0;
  if (exact_u > 15) exact_u = 15;
  if (exact_v < 0) exact_v = 0;
  if (exact_v > 15) exact_v = 15;
  int off_u = u - (int)exact_u;
  int off_v = v - (int)exact_v;
  g_texel_checked += 1;
  if (off_u != 0 || off_v != 0) g_texel_inexact += 1;
  if (off_u > 1 || off_u < -1 || off_v > 1 || off_v < -1) g_texel_wrong += 1;
}
#endif

/* Draw a horizontal face of `cell` at height `plane` into rows r0, r0 - 1,
 * ... (n rows): the top of the block below `plane` when `top` is set, else
 * the bottom of the block above it. A texel is found from where the row's
 * ray meets the plane: the entry point into the cell plus the ray's
 * direction times its travel inside the cell, both taken along the axis the
 * ray moves faster on (struct Col). That travel is at most a block, so an
 * 8 x 8 bit product is enough in every band. */
static void c_flat(struct Col* c, int r0, int n, int cell, int plane, int top){
  int base = cell << COLUMN_SHIFT;
  int y = top ? plane - 1 : plane;
  int lit = g_light[base + (top ? plane : plane - 1)];
  int face = top ? FACE_TOP : FACE_BOTTOM;
  int tex = top ? g_blocks[g_vox[base + y]].tex_top : g_blocks[g_vox[base + y]].tex_bottom;
  int row = g_lightmap[lit * 4 + face];
  unsigned short* dst = FAN_PIXEL(c->col, r0);
  if (g_render_face_ids || c->d_entry >= c->tex_dist){
    int color = g_render_face_ids ? render_face_id(cell, y, face) : far_color(c, row, tex);
    for (int i = 0; i < n; ++i){
      *dst = (unsigned short)color;
      dst -= 1;
    }
    return;
  }
  /* Entry point inside the cell in 1/128 blocks. */
  int ex;
  int ez;
  if (c->entered == 0){
    ex = c->step_x > 0 ? 0 : 128;
    ez = (entry_hit(c) & FIX_MASK) >> 9;
  } else if (c->entered == 1){
    ex = (entry_hit(c) & FIX_MASK) >> 9;
    ez = c->step_z > 0 ? 0 : 128;
  } else {
    ex = (c->cam_x & FIX_MASK) >> 9;
    ez = (c->cam_z & FIX_MASK) >> 9;
  }
  unsigned short* shade = g_shade + row * 256;
  unsigned char* texels = g_textures + tex * TEX_BYTES;
  unsigned* reach = RAY_PTR(r0, plane);
  for (int i = 0; i < n; ++i){
    /* Travel inside the cell along the ray's faster axis, 1/128 blocks. */
    int s8 = (int)fx_mulhu(*reach - (unsigned)c->d_entry, (unsigned)c->flat_scale) & 255;
    int tu = ex + ((s8 * c->rx8) >> 7);
    int tv = ez + ((s8 * c->rz8) >> 7);
#ifdef GEODE_HOST
    texel_check(c, *reach, hot->sat_u[tu + GD_SAT_BIAS] >> 4, hot->sat_v[tv + GD_SAT_BIAS]);
#endif
    *dst = shade[texels[hot->sat_u[tu + GD_SAT_BIAS] + hot->sat_v[tv + GD_SAT_BIAS]]];
    dst -= 1;
    reach -= 1;
  }
}

/* Paint rows r0, r0 - 1, ... (n rows) one color. */
static void c_fill(struct Col* c, int r0, int n, int color){
  unsigned short* dst = FAN_PIXEL(c->col, r0);
  for (int i = 0; i < n; ++i){
    *dst = (unsigned short)color;
    dst -= 1;
  }
}

/* GEODE_C_RENDER builds the Dioptase program without the gfx.s hot paths
 * (for bring-up and for timing the C renderer). */
#ifdef GEODE_HOST
#define GEODE_C_RENDER
#endif
#ifdef GEODE_C_RENDER
#define USE_ASM 0
#else
#define USE_ASM (!g_render_c_only && !g_render_face_ids)
#endif

/* Draw a vertical face with whichever version is in use: the assembly one,
 * or the C one that defines what it must draw (always, on the host and when
 * face ids are wanted instead of colors). */
static void wall(struct Col* c, int r0, int n, int cell, int lo, int hi){
#ifdef GEODE_HOST
  if (c->col == g_trace_col && g_trace_row <= r0 && g_trace_row > r0 - n){
    printf("opt: cell %d wall [%d,%d) rows %d..%d d_entry=%d entered=%d\n", cell, lo, hi,
           r0 - n + 1, r0, c->d_entry, c->entered);
  }
#endif
#ifdef GEODE_C_RENDER
  c_wall(c, r0, n, cell, lo, hi);
#else
  if (USE_ASM) gfx_wall(c, r0, n, cell, lo, hi); else c_wall(c, r0, n, cell, lo, hi);
#endif
}

/* Draw a horizontal face with whichever version is in use (see wall). */
static void flat(struct Col* c, int r0, int n, int cell, int plane, int top){
#ifdef GEODE_HOST
  if (c->col == g_trace_col && g_trace_row <= r0 && g_trace_row > r0 - n){
    printf("opt: cell %d %s plane %d rows %d..%d d_entry=%d entered=%d\n", cell,
           top ? "top" : "bottom", plane, r0 - n + 1, r0, c->d_entry, c->entered);
  }
#endif
#ifdef GEODE_C_RENDER
  c_flat(c, r0, n, cell, plane, top);
#else
  if (USE_ASM) gfx_flat(c, r0, n, cell, plane, top); else c_flat(c, r0, n, cell, plane, top);
#endif
}

/* Rows where the eye is inside a block are black. */
static void black(struct Col* c, int r0, int n){
#ifdef GEODE_C_RENDER
  c_fill(c, r0, n, 0);
#else
  if (USE_ASM) gfx_fill(c, r0, n, 0); else c_fill(c, r0, n, 0);
#endif
}

/* ------------------------------------------------------------------------
 * Marching and simple cells (C version of the march in gfx_item)
 *
 * Free rows of a view column are kept as a short list of intervals instead
 * of a flag per row. Solid ground eats into the lowest interval from below,
 * so the common case tracks just that interval [ytop, ybot) and tests a cell
 * with a single table compare on row ybot - 1.
 *
 * A column record's `gap` (geode.h) says where its highest solid run begins.
 * If the lowest free ray is not below that height when it enters the cell,
 * no free ray can get under the run, and the cell is "simple": solid from
 * `gap` (or the ground) to its top. Otherwise the cell takes the general
 * path, which walks every run against every free interval.
 * ---------------------------------------------------------------------- */

/* Make the next interval up the lowest one. Returns 0 if none is left. */
static int pop_interval(struct Col* c){
  if (c->iv_count == 0) return 0;
  c->iv_count -= 1;
  c->ytop = c->iv_top[c->iv_count];
  c->ybot = c->iv_bot[c->iv_count];
  return 1;
}

/* A cell that is solid from height `lo` up to `top`, seen by the lowest free
 * interval. Draws the rows that hit its front wall and its top face and
 * removes them from the interval. Rows below the horizon descend, rows above
 * it ascend, and a wall can span both. */
static void simple_cell(struct Col* c, int top, int lo, int d_exit){
  int horizon = c->split;
  int r = c->ybot - 1;
  int ytop = c->ytop;
  unsigned d_in = (unsigned)c->d_entry;
  unsigned* reach = RAY_PTR(r, top);        /* this cell's top on the row being tested */
  int r0 = r;
  if (r >= horizon){
    if (!(*reach < (unsigned)d_exit)) return;
    while (r >= ytop && r >= horizon && *reach < d_in){
      r -= 1;
      reach -= 1;
    }
  }
  if (r < horizon){
    /* A wall that reaches the horizon continues into the ascending rows. */
    while (r >= ytop && *reach > d_in){
      r -= 1;
      reach -= 1;
    }
  }
  if (r0 > r){
    if (c->entered >= 0) wall(c, r0, r0 - r, c->cell, lo, top);
    else black(c, r0, r0 - r);
  }
  r0 = r;
  while (r >= ytop && r >= horizon && *reach < (unsigned)d_exit){
    r -= 1;
    reach -= 1;
  }
  if (r0 > r) flat(c, r0, r0 - r, c->cell, top, 1);
  c->ybot = r + 1;
}

/* The distance beyond which the lowest free row can meet nothing. A
 * descending ray can always reach the ground, so that is max_dist; an
 * ascending ray has cleared every column once it is above the highest block
 * in the world. */
static int ray_limit(struct Col* c){
  int r = c->ybot - 1;
  if (r >= c->split) return c->max_dist;
  unsigned clear = RAY_AT(r, g_world_top);
  return clear < (unsigned)c->max_dist ? (int)clear : c->max_dist;
}

/* March the ray from the current cell. With `resume` set the current cell
 * has already been dealt with (by the general path) and the ray moves on
 * first. Returns EV_GENERAL when the current cell needs the general path,
 * with the state as it stands on entering that cell, or EV_DONE when the
 * column is finished: every row is drawn (ybot == ytop and no intervals),
 * or the ray passed max_dist or left the world. */
static int c_run(struct Col* c, int resume){
  for (;;){
    int exit_x = c->side_x < c->side_z;
    int d_exit = exit_x ? c->side_x : c->side_z;
    if (!resume){
      unsigned rec = view_cmap[c->cell];
      int gap = COL_GAP(rec);
      if (gap >= COL_SPECIAL){
        if (gap == COL_EDGE) return EV_DONE;
        /* A tile's border record: the same position in the next tile. */
        c->cell += c->entered == 0 ? c->jump_x : c->jump_z;
        continue;
      }
      if (gap != 0){
        unsigned reach = RAY_AT(c->ybot - 1, gap);
        int under = c->ybot - 1 >= c->split ? (unsigned)c->d_entry > reach : (unsigned)c->d_entry < reach;
        if (under) return EV_GENERAL;
      }
      /* Ground that fills the lowest interval goes on into the next one up. */
      for (;;){
        simple_cell(c, COL_TOP(rec), gap, d_exit);
        if (c->ybot > c->ytop) break;
        if (!pop_interval(c)) return EV_DONE;
      }
    }
    resume = 0;
    if (d_exit >= ray_limit(c)) return EV_DONE;
    c->d_entry = d_exit;
    if (exit_x){
      c->cell += c->step_x;
      c->side_x += c->delta_x;
      c->entered = 0;
    } else {
      c->cell += c->step_z;
      c->side_z += c->delta_z;
      c->entered = 1;
    }
  }
}

/* ------------------------------------------------------------------------
 * The general path: a cell whose lower runs may be visible
 * ---------------------------------------------------------------------- */

/* Collect the solid runs of a column into (bottom, top) pairs, lowest first.
 * Returns the number of runs. */
static int column_runs(int cell, unsigned char* out){
  unsigned char* runs = view_runs + cell * RUN_BYTES;
  int count = 0;
  if (runs[0] != RUNS_OVERFLOW){
    while (count < RUNS_MAX && runs[count * 2 + 1] != 0){
      out[count * 2] = runs[count * 2];
      out[count * 2 + 1] = runs[count * 2 + 1];
      count += 1;
    }
    return count;
  }
  unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
  int y = 0;
  while (y < WORLD_H){
    while (y < WORLD_H && !BLOCK_STOPS(col[y], view_clear)) y += 1;
    if (y >= WORLD_H) break;
    out[count * 2] = (unsigned char)y;
    while (y < WORLD_H && BLOCK_STOPS(col[y], view_clear)) y += 1;
    out[count * 2 + 1] = (unsigned char)y;
    count += 1;
  }
  return count;
}

/* Whether the ray of view row r is below height h at distance d. */
static int ray_below(struct Col* c, int h, int r, int d){
  unsigned reach = RAY_AT(r, h);
  return r >= c->split ? (unsigned)d > reach : (unsigned)d < reach;
}

/* The first row of the band whose ray is below height h at distance d: the
 * smallest r in row_lo..row_hi with ray_below(h, r, d) (row_hi if no row
 * is). Rays get lower from one row to the next, so every row of the band
 * from there down is below h too.
 *
 * The row is estimated by projecting the point (geode.h, "View", turned
 * around): with `rise` its height above the eye and `depth` its forward
 * distance, it shows `FOCAL * (rise cos - depth sin) / (depth cos + rise
 * sin)` pixels above the view's middle. The table then settles it exactly,
 * so the result is defined by the same compares the rest of the renderer
 * uses and does not depend on how good the estimate is. */
static int row_below(struct Col* c, int h, int d){
  /* In 1/512 blocks, so the products with 2.14 sines stay in 32 bits. */
  int rise = ((h << FIX_SHIFT) - c->cam_y) >> 7;
  int depth = (int)(fx_mulhu((unsigned)d << 1, c->depth_scale) >> 7);
  int over = depth * c->cos_pitch + rise * c->sin_pitch;
  int r;
  if (over <= 0){
    /* Beyond what the view's plane can show: above every row when looking
     * down, below every row when looking up. */
    r = c->sin_pitch < 0 ? c->row_lo : c->row_hi;
  } else {
    int scale = over / FOCAL;
    r = VIEW_H / 2 - (rise * c->cos_pitch - depth * c->sin_pitch) / (scale == 0 ? 1 : scale);
  }
  if (r < c->row_lo) r = c->row_lo;
  if (r > c->row_hi) r = c->row_hi;
  while (r > c->row_lo && ray_below(c, h, r - 1, d)) r -= 1;
  while (r < c->row_hi && !ray_below(c, h, r, d)) r += 1;
  return r;
}

/* Free intervals being rebuilt by general_cell, lowest first. */
#define IV_LIST 14                  /* IV_MAX + 2; bcc wants literal array bounds */
static int new_top[IV_LIST];
static int new_bot[IV_LIST];
static int new_count;

/* Record that rows [top, bot) stay free. When the list is full the sliver is
 * dropped: those rows stay unfilled, and show sky. It takes a column seen through a dozen
 * separate gaps to get here. */
static void keep_free(int top, int bot){
  if (top >= bot) return;
  if (new_count >= IV_MAX + 1){
    HOT_WORK(CS_DROPPED) = 1;
    return;
  }
  new_top[new_count] = top;
  new_bot[new_count] = bot;
  new_count += 1;
}

/* Where each run of the current cell meets the view column, as rows:
 *   under  rows from here down pass under the run without touching it
 *   over   rows above this one pass over it (or are stopped first by the
 *          run above)
 * so the rows that hit the run are [over, under); and within those
 *   a_in   rows from here down are below the run's bottom on entering the
 *          cell: ascending ones hit its bottom face
 *   b_in   rows from here down are below its top on entering: they hit its
 *          front wall, and descending rows above this one its top face. */
#define RUNS_LIST 32                /* WORLD_H / 2: runs a column can have */
static int run_under[RUNS_LIST];
static int run_over[RUNS_LIST];
static int run_a_in[RUNS_LIST];
static int run_b_in[RUNS_LIST];

/* Meet one free interval [yt, yb) with every run of the cell, lowest run
 * first. Rows under a run stay free (the runs above are higher still), rows
 * into it are drawn, and rows over it are tried against the next run. */
static void general_interval(struct Col* c, int yt, int yb, unsigned char* runs, int count){
  int lo = yb;                      /* rows [yt, lo) are not classified yet */
  for (int k = 0; k < count && lo > yt; ++k){
    if (run_over[k] >= lo) continue;                /* every row clears this run */
    if (run_under[k] <= yt) break;                  /* every row is under it */
    int hit_bot = run_under[k] < lo ? run_under[k] : lo;
    int hit_top = run_over[k] > yt ? run_over[k] : yt;
    keep_free(hit_bot, lo);
    if (hit_top >= hit_bot){
      /* The run is thinner than a row here: rows go from under it straight to over it. */
      lo = hit_bot;
      continue;
    }
    int a = runs[k * 2];
    int b = runs[k * 2 + 1];
    /* Rows [hit_top, hit_bot) hit the run: bottom face, then wall, then top
     * face, going up. */
    int r = hit_bot;
    int face_top = run_a_in[k] > hit_top ? run_a_in[k] : hit_top;
    int face_bot = hit_bot < c->split ? hit_bot : c->split;
    if (face_top < face_bot){
      flat(c, face_bot - 1, face_bot - face_top, c->cell, a, 0);
      r = face_top;
    }
    int wall_top = run_b_in[k] < r ? run_b_in[k] : r;
    if (wall_top < hit_top) wall_top = hit_top;
    if (wall_top < r){
      if (c->entered >= 0) wall(c, r - 1, r - wall_top, c->cell, a, b);
      else black(c, r - 1, r - wall_top);
    }
    if (hit_top < wall_top) flat(c, wall_top - 1, wall_top - hit_top, c->cell, b, 1);
    lo = hit_top;
  }
  keep_free(yt, lo);
}

/* Run the general path on the current cell and rebuild the interval list.
 * Afterwards ybot == ytop with no intervals means every row is drawn.
 * gfx_item calls this too, for the one kind of cell gfx.s leaves to C: a
 * column with more runs than its list holds. */
void render_general_cell(struct Col* c){
  unsigned char runs[WORLD_H];
  if (!g_render_c_only) g_render_overflow_cells += 1;
  int count = column_runs(c->cell, runs);
  int d_in = c->d_entry;
  int d_out = c->side_x < c->side_z ? c->side_x : c->side_z;
  int eye_block = c->cam_y >> FIX_SHIFT;
  for (int k = 0; k < count; ++k){
    /* Nothing passes under a run that stands on the world's floor. */
    run_a_in[k] = runs[k * 2] == 0 ? c->row_hi : row_below(c, runs[k * 2], d_in);
    run_b_in[k] = row_below(c, runs[k * 2 + 1], d_in);
  }
  for (int k = 0; k < count; ++k){
    int a = runs[k * 2];
    int b = runs[k * 2 + 1];
    /* A descending ray under the bottom on entering stays under it; an
     * ascending one must still be under it on leaving. */
    run_under[k] = a == 0 ? c->row_hi : (a > eye_block ? row_below(c, a, d_out) : run_a_in[k]);
    if (b > eye_block){
      /* Only ascending rays can pass over a top above the eye: those that
       * are already above it on entering. */
      run_over[k] = run_b_in[k];
    } else {
      /* A descending ray passes over the top if it is still above it on
       * leaving, or if it enters at or above the next run up, which stops
       * it instead. */
      run_over[k] = row_below(c, b, d_out);
      if (k + 1 < count && run_a_in[k + 1] > run_over[k]) run_over[k] = run_a_in[k + 1];
    }
  }
  new_count = 0;
  general_interval(c, c->ytop, c->ybot, runs, count);
  for (int j = c->iv_count - 1; j >= 0; --j){
    general_interval(c, c->iv_top[j], c->iv_bot[j], runs, count);
  }
  /* Store the rebuilt list: the lowest interval in ytop/ybot, the rest in
   * the stack with the next lowest last. */
  if (new_count == 0){
    c->ybot = c->ytop;
    c->iv_count = 0;
    return;
  }
  c->ytop = new_top[0];
  c->ybot = new_bot[0];
  c->iv_count = new_count - 1;
  for (int j = 1; j < new_count; ++j){
    c->iv_top[new_count - 1 - j] = new_top[j];
    c->iv_bot[new_count - 1 - j] = new_bot[j];
  }
}

void render_set_dry(int dry){
  view_cmap = dry ? g_cmap_dry : g_cmap;
  view_runs = dry ? g_runs_dry : g_runs;
  view_clear = dry ? BLOCK_WATER : BLOCK_AIR;
}

void render_begin(struct Camera* cam){
  hot_refresh();
  frame_setup(&hot->col, cam);
  hot->item.sky_from = VIEW_H;
  hot->item.sky_until = 0;
  HOT_WORK(CS_DROPPED) = 0;
}

void render_unfilled(int* from, int* until){
  *from = hot->item.sky_from;
  *until = HOT_WORK(CS_DROPPED) ? VIEW_H : hot->item.sky_until;
}

/* Mark rows [row0, row1) of the eight fan columns of `chunk` unfilled, a
 * pair of rows (one word) at a time. Terrain is drawn over the marks, and
 * what is left of them shows sky. */
static void clear_item(int chunk, int row0, int row1){
  for (int col = chunk * 8; col < chunk * 8 + 8; ++col){
    fill_words((unsigned*)FAN_PIXEL(col, row0), SKY_BIT * 0x00010001u, (unsigned)(row1 - row0) / 2);
  }
}

/* Render the eight columns of an item whose rows and skip are in struct
 * ItemWork, the first with ray direction (rx, rz). This is what gfx_item
 * does without leaving gfx.s and the hot page: a march whose every column
 * came back here, through the stack, this file's code, and its statics, lost
 * about ten TLB entries a column to pages the next march had to fault back
 * in (docs/ISA.md: sixteen entries, replaced oldest first). */
static void c_item(struct Col* c, int x0, int rx, int rz){
  struct ItemWork* work = &hot->item;
  for (int col = x0; col < x0 + 8; ++col){
    column_setup(c, col, rx, rz, work->row0, work->row1);
    int resume = 0;
    while (c_run(c, resume) != EV_DONE){
      render_general_cell(c);
      if (c->ybot <= c->ytop) break;
      resume = 1;
    }
    /* What is still free stays unfilled: note how far that reaches. The
     * lowest free interval is [ytop, ybot), the highest the first stacked. */
    int filled_from = work->row0;
    if (c->ybot > c->ytop){
      if (c->ybot > work->sky_until) work->sky_until = c->ybot;
      int top = c->iv_count > 0 ? c->iv_top[0] : c->ytop;
      if (top == work->row0) filled_from = c->iv_count > 0 ? c->iv_bot[0] : c->ybot;
    }
    if (filled_from < work->sky_from) work->sky_from = filled_from;
    rx += work->ray_step_x;
    rz += work->ray_step_z;
  }
}

void render_item(int index){
  struct Col* c = &hot->col;
  struct Item* item = &g_view->item[index];
  if (item->band != band_set) band_setup(c, item->band);
  int x0 = item->chunk * 8;
  int rx = ray0_x + hot->item.ray_step_x * x0;
  int rz = ray0_z + hot->item.ray_step_z * x0;
  clear_item(item->chunk, item->row0, item->row1);
  hot->item.row0 = item->row0;
  hot->item.row1 = item->row1;
  item_skip(c, item->row1 - 1);
#ifdef GEODE_C_RENDER
  c_item(c, x0, rx, rz);
#else
  if (USE_ASM) gfx_item(c, x0, rx, rz); else c_item(c, x0, rx, rz);
#endif
}

void render_frame_all(struct Camera* cam){
  render_begin(cam);
  for (int item = 0; item < g_view->item_count; ++item) render_item(item);
}

/* ------------------------------------------------------------------------
 * Presenting: from the fan to the picture
 * ---------------------------------------------------------------------- */

/* View rows [row0, row0 + rows) into `out`, the first of those rows'
 * pixels. View pixel x of row r shows the fan column its row's warp entries
 * give (struct View), or, where the fan is unfilled, the sky's pixel for
 * that place on the screen. gfx.s does the same in three kinds of loop
 * (see render_present); this is what they must add up to. */
static void c_present(unsigned short* out, int row0, int rows, int sky_from){
  for (int r = row0; r < row0 + rows; ++r){
    unsigned at = g_view->warp_start[r];
    unsigned step = g_view->warp_step[r];
    unsigned short* sky = &g_sky_pix[r * 4];
    for (int x = 0; x < VIEW_W; ++x){
      /* A row above sky_from is sky whatever the fan holds. */
      unsigned pixel = r < sky_from ? SKY_BIT : *FAN_PIXEL(at >> FIX_SHIFT, r);
      *out = (unsigned short)(pixel == SKY_BIT ? sky[x & 3] : pixel);
      out += 1;
      at += step;
    }
  }
}

void render_present(unsigned short* out, int row0, int row1, int sky_from, int sky_until){
  if (row1 <= row0) return;
#ifdef GEODE_C_RENDER
  c_present(out + row0 * VIEW_W, row0, row1 - row0, sky_from);
#else
  if (!USE_ASM){
    c_present(out + row0 * VIEW_W, row0, row1 - row0, sky_from);
    return;
  }
  /* Rows above sky_from are all sky, rows from sky_until down have none,
   * and only the rows between need each pixel looked at. */
  int mixed = sky_from < row0 ? row0 : (sky_from > row1 ? row1 : sky_from);
  int solid = sky_until < mixed ? mixed : (sky_until > row1 ? row1 : sky_until);
  if (mixed > row0) gfx_sky_rows(out + row0 * VIEW_W, &g_sky_pix[row0 * 4], mixed - row0);
  if (solid > mixed){
    gfx_warp(out + mixed * VIEW_W, g_fan, &g_view->warp_start[mixed], &g_sky_pix[mixed * 4], mixed, solid - mixed);
  }
  if (row1 > solid) gfx_warp(out + solid * VIEW_W, g_fan, &g_view->warp_start[solid], NULL, solid, row1 - solid);
#endif
}

void render_sky(unsigned short* out){
  for (int r = 0; r < VIEW_H; ++r){
    for (int x = 0; x < VIEW_W; ++x) out[r * VIEW_W + x] = g_sky_pix[r * 4 + (x & 3)];
  }
}

/* ------------------------------------------------------------------------
 * Reference renderer: every free row of every cell is tested one by one,
 * with world coordinates and exact arithmetic. Slow and simple; in
 * g_render_face_ids mode the optimized renderer must match it exactly.
 * ---------------------------------------------------------------------- */

/* Render rows [row0, row1) of one fan column the slow way. (rx, rz) is its
 * ray direction. */
static void reference_column(struct Col* f, int col, int rx, int rz, int row0, int row1){
  unsigned char filled[VIEW_H];
  unsigned char runs[WORLD_H];
  int remaining = row1 - row0;
  int split = f->split;
  for (int r = 0; r < VIEW_H; ++r) filled[r] = 0;

  int mx = f->cam_x >> FIX_SHIFT;
  int mz = f->cam_z >> FIX_SHIFT;
  int ax = rx < 0 ? -rx : rx;
  int az = rz < 0 ? -rz : rz;
  int step_x = rx < 0 ? -1 : 1;
  int step_z = rz < 0 ? -1 : 1;
  int frac_x = f->cam_x & FIX_MASK;
  int frac_z = f->cam_z & FIX_MASK;
  int delta_x = ax < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_recip(ax);
  int delta_z = az < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_recip(az);
  int side_x = ax < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_mul(rx < 0 ? frac_x : FIX_ONE - frac_x, delta_x);
  int side_z = az < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_mul(rz < 0 ? frac_z : FIX_ONE - frac_z, delta_z);

  int d_entry = 1;
  int entered = -1;                 /* -1 start cell, 0 through an x face, 1 a z face */
  int hit = 0;                      /* world coordinate along the entered face, 16.16 */
  int prev_cell = 0;

  while (mx >= 0 && mz >= 0 && mx < WORLD_W && mz < WORLD_W){
    int cell = CELL(mx, mz);
    int exit_x = side_x < side_z;
    int d_exit = exit_x ? side_x : side_z;
    int count = column_runs(cell, runs);
    unsigned char* vox = g_vox + (cell << COLUMN_SHIFT);

    for (int r = row0; r < row1 && count > 0; ++r){
      if (filled[r]) continue;
      int desc = r >= split;
      int found = 0;
      int is_wall = 0;
      int a = 0;
      int b = 0;
      for (int k = 0; k < count && !found; ++k){
        /* A descending ray meets the highest run first, an ascending one the lowest. */
        int index = desc ? count - 1 - k : k;
        a = runs[index * 2];
        b = runs[index * 2 + 1];
        unsigned dist_a = RAY_AT(r, a);
        unsigned dist_b = RAY_AT(r, b);
        if (desc){
          if ((unsigned)d_exit > dist_b && !((unsigned)d_entry > dist_a)){
            found = 1;
            is_wall = (unsigned)d_entry > dist_b;
          }
        } else {
          if ((unsigned)d_entry < dist_b && !((unsigned)d_exit < dist_a)){
            found = 1;
            is_wall = !((unsigned)d_entry < dist_a);
          }
        }
      }
      if (!found) continue;
      if (is_wall && entered < 0){
        /* The eye is inside this run: there is nothing to see. */
        *FAN_PIXEL(col, r) = 0;
        filled[r] = 1;
        remaining -= 1;
        continue;
      }

      int texel;
      int row;
      int face;
      int y;
      if (is_wall){
        int h = wall_height(f->cam_y, d_entry << 3, r, d_entry >= f->tex_dist);
        if (h < (a << FIX_SHIFT)) h = a << FIX_SHIFT;
        if (h > (b << FIX_SHIFT) - 1) h = (b << FIX_SHIFT) - 1;
        h = wall_seen(h, g_vox + (prev_cell << COLUMN_SHIFT), a << FIX_SHIFT, (b << FIX_SHIFT) - 1);
        y = h >> FIX_SHIFT;
        int v = 15 - ((h >> 12) & 15);
        int u = (hit >> 12) & 15;
        if (entered == 0 ? step_x < 0 : step_z > 0) u = 15 - u;
        face = entered == 0 ? FACE_SIDE_X : FACE_SIDE_Z;
        texel = g_textures[g_blocks[vox[y]].tex_side * TEX_BYTES + u * 16 + v];
        row = g_lightmap[g_light[(prev_cell << COLUMN_SHIFT) + y] * 4 + face];
      } else {
        int plane = desc ? b : a;
        int dist = (int)RAY_AT(r, plane);
        int px = f->cam_x + fx_mul(dist, rx);
        int pz = f->cam_z + fx_mul(dist, rz);
        int u = (px >> 12) & 15;
        int v = (pz >> 12) & 15;
        if ((px >> FIX_SHIFT) < mx) u = 0;
        if ((px >> FIX_SHIFT) > mx) u = 15;
        if ((pz >> FIX_SHIFT) < mz) v = 0;
        if ((pz >> FIX_SHIFT) > mz) v = 15;
        y = desc ? b - 1 : a;
        face = desc ? FACE_TOP : FACE_BOTTOM;
        int tex = desc ? g_blocks[vox[y]].tex_top : g_blocks[vox[y]].tex_bottom;
        texel = g_textures[tex * TEX_BYTES + u * 16 + v];
        row = g_lightmap[g_light[(cell << COLUMN_SHIFT) + (desc ? b : a - 1)] * 4 + face];
      }
#ifdef GEODE_HOST
      if (col == g_trace_col && r == g_trace_row){
        printf("ref: cell %d (%d,%d) run [%d,%d) %s d_entry=%d d_exit=%d entered=%d\n", cell, mx, mz, a, b,
               is_wall ? "wall" : (desc ? "top" : "bottom"), d_entry, d_exit, entered);
      }
#endif
      if (g_render_face_ids) *FAN_PIXEL(col, r) = (unsigned short)render_face_id(cell, y, face);
      else *FAN_PIXEL(col, r) = g_shade[row * 256 + texel];
      filled[r] = 1;
      remaining -= 1;
    }

    if (remaining == 0 || d_exit >= f->max_dist) break;
    prev_cell = cell;
    if (exit_x){
      hit = f->cam_z + fx_mul(side_x, rz);
      mx += step_x;
      side_x += delta_x;
      entered = 0;
    } else {
      hit = f->cam_x + fx_mul(side_z, rx);
      mz += step_z;
      side_z += delta_z;
      entered = 1;
    }
    d_entry = d_exit;
  }

  for (int r = row0; r < row1; ++r){
    if (!filled[r]) *FAN_PIXEL(col, r) = SKY_BIT;
  }
}

void render_frame_reference(struct Camera* cam){
  struct Col c;
  frame_setup(&c, cam);
  for (int index = 0; index < g_view->item_count; ++index){
    struct Item* item = &g_view->item[index];
    if (item->band != band_set) band_setup(&c, item->band);
    for (int col = item->chunk * 8; col < item->chunk * 8 + 8; ++col){
      reference_column(&c, col, ray0_x + hot->item.ray_step_x * col, ray0_z + hot->item.ray_step_z * col, item->row0,
                       item->row1);
    }
  }
  /* The optimized renderer must set its band up afresh. */
  band_set = -1;
}
