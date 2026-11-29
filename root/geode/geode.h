#ifndef GEODE_H
#define GEODE_H

/*
 * GEODE -- a first-person block-world sandbox for Dioptase.
 *
 * Modules:
 *   main.c    main loop, input, game states
 *   game.h    declarations of the game-side modules below
 *   player.c  movement, collision, and the block the player is aiming at
 *   circuit.c  switches, wire, inverters, lamps
 *   events.c  blast charges and geodes
 *   save.c    the save file
 *   settings.c  the player's preferences and their file
 *   audio.c   the synthesizer process
 *   sky.c     sun, moon, stars, and the outline of the aimed block
 *   display.c  taking the display from the terminal and giving it back
 *   parallel.c  render workers, the shared frame state, and the edit log
 *   ui.c      the interface's drawing layer: display lists
 *   hud.c     the layout of every screen and of the bar under the view
 *   world.c   block storage, column records
 *   gen.c     procedural island generator
 *   light.c   sky and block light propagation
 *   tables.c  render tables (views, shading, fog, sky)
 *   render.c  the column renderer and presenting (C versions and the
 *             reference renderer)
 *   gfx.s     the renderer's hot paths in assembly
 *   assets.s  generated palette, textures, sine table (tools/gen_assets.py)
 *   ui_data.c  generated fonts and icons (tools/gen_ui.py)
 *
 * The same C sources build for the host test harness (host/, -DGEODE_HOST),
 * which renders frames to image files so the renderer can be checked without
 * the emulator. They therefore avoid assuming a pointer fits in an int.
 *
 * Numbers: positions and distances are 16.16 fixed point with one block =
 * 1.0. x and z are horizontal, y is height. Angles are 12-bit (4096 per
 * turn): a yaw of 0 faces +x and 1024 faces +z; a positive pitch looks up.
 */

#include "assets_gen.h"

/* ---- Fixed point ---- */
#define FIX_SHIFT 16
#define FIX_ONE 65536
#define FIX_HALF 32768
#define FIX_MASK 65535
#define ANGLE_COUNT 4096
#define ANGLE_MASK 4095
#define ANGLE_QUARTER 1024
/* g_sin holds 2.14 fixed point; shift left by this to get 16.16. */
#define SIN_TO_FIX 2

/* ---- World layout ----
 *
 * The world is WORLD_W x WORLD_W columns of WORLD_H blocks. Columns are
 * stored in tiles of TILE_CELLS x TILE_CELLS, and each tile is padded with a
 * one-record border of guard cells to TILE_STRIDE x TILE_STRIDE records, which
 * is exactly TILE_RECORDS = 1024 records (one 4 KiB page of column records).
 *
 * Why tiles: a view ray visits about a hundred columns. With a plain
 * row-major map a ray running along z would touch a new page every few steps
 * and overflow the 16-entry TLB (docs/ISA.md); with tiles it touches four or
 * five pages. Why guard cells: the marching loop steps a record pointer by a
 * constant per axis and has no bounds or tile-edge test. Stepping off a tile
 * lands on a guard record, whose marker sends the loop to slow code that
 * moves the pointer to the matching cell of the neighboring tile (or stops
 * the ray at the world's edge).
 *
 * A column's cell index is g_cell_x[x] + g_cell_z[z]. Guard cells have
 * indices too, so every per-column array has MAP_RECORDS entries (guard
 * columns are unused).
 *
 * Blocks and light share one array, COLUMN_BYTES per cell: the column's
 * WORLD_H block types, then its WORLD_H light bytes. A face needs a block's
 * type and the light of the air beside it, which is the same column or the
 * neighboring one, so both usually come from one page (a tile row of 32
 * cells is exactly a page) where two separate arrays always cost two.
 */
#define TILE_CELLS 30
#define TILE_STRIDE 32
#define TILE_RECORDS 1024
#define WORLD_TILES 8
#define WORLD_W 240
#define WORLD_H 64
#define COLUMN_SHIFT 7
#define COLUMN_BYTES 128            /* 2 * WORLD_H */
#define MAP_RECORDS 65536
#define VOXEL_BYTES 8388608         /* MAP_RECORDS * COLUMN_BYTES */

/* ---- Column records ----
 *
 * One 32-bit record per column (little-endian bytes, so the renderer loads
 * all four with one word load):
 *   byte 0  type:    block type of the highest solid block
 *   byte 1  top * 4: `top` is the height of the column's highest solid block
 *                    plus one (0..WORLD_TOP_MAX). Sitting at bit 10, it is
 *                    the byte offset of that height's entries in the ray table,
 *                    so the renderer masks it out and adds.
 *   byte 2  light:   light byte of the air block just above it
 *   byte 3  gap:     0 if the column is solid from bedrock to `top`;
 *                    otherwise the bottom of the highest solid run, i.e. the
 *                    top of the highest air gap beneath it. COL_GUARD and
 *                    COL_EDGE mark guard records instead. In the top byte so
 *                    one shift both extracts and tests it.
 *
 * A ray that reaches the column above `gap` can only hit the top run, so the
 * renderer treats the column as solid from the ground up and never looks at
 * its lower runs (see render.c).
 */
#define COL_TOP(rec) (((rec) >> 10) & 0x3F)
#define COL_TYPE(rec) ((rec) & 0xFF)
#define COL_LIGHT(rec) (((rec) >> 16) & 0xFF)
#define COL_GAP(rec) ((rec) >> 24)
#define COL_PACK(top, gap, type, light) \
  ((unsigned)(type) | ((unsigned)(top) << 10) | ((unsigned)(light) << 16) | ((unsigned)(gap) << 24))
#define COL_GUARD 0xFF              /* gap byte: tile border, continue in the next tile */
#define COL_EDGE 0xFE               /* gap byte: world border, the ray ends */
#define COL_SPECIAL 0xFE            /* gap bytes >= this are markers, not heights */
/* Blocks may occupy heights 0..WORLD_TOP_MAX - 1, so that `top` fits six
 * bits and the ray table needs 64 heights. */
#define WORLD_TOP_MAX 63

/* A column's solid runs, lowest first: up to RUNS_MAX (bottom, top) byte
 * pairs, unused pairs zero. A column with more runs sets RUNS_OVERFLOW in
 * byte 0 and the renderer scans its blocks instead. */
#define RUNS_MAX 4
#define RUN_BYTES 8
#define RUNS_OVERFLOW 0xFF

/* ---- Blocks ---- */
#define BLOCK_AIR 0
#define BLOCK_GRASS 1
#define BLOCK_DIRT 2
#define BLOCK_STONE 3
#define BLOCK_SAND 4
#define BLOCK_GRAVEL 5
#define BLOCK_SNOW 6
#define BLOCK_ICE 7
#define BLOCK_WATER 8
#define BLOCK_LAVA 9
#define BLOCK_LOG 10
#define BLOCK_LEAVES 11
#define BLOCK_PINE_LEAVES 12
#define BLOCK_CACTUS 13
#define BLOCK_COAL_ORE 14
#define BLOCK_IRON_ORE 15
#define BLOCK_GOLD_ORE 16
#define BLOCK_DIOPTASE_ORE 17
#define BLOCK_DIOPTASE 18
#define BLOCK_BEDROCK 19
#define BLOCK_OBSIDIAN 20
#define BLOCK_SANDSTONE 21
#define BLOCK_MOSSY_STONE 22
#define BLOCK_CLAY 23
#define BLOCK_PLANKS 24
#define BLOCK_COBBLE 25
#define BLOCK_BRICK 26
#define BLOCK_STONE_BRICK 27
#define BLOCK_GLASS 28
#define BLOCK_BOOKSHELF 29
#define BLOCK_CRATE 30
#define BLOCK_LANTERN 31
#define BLOCK_WIRE 32
#define BLOCK_WIRE_ON 33
#define BLOCK_SWITCH 34
#define BLOCK_SWITCH_ON 35
#define BLOCK_LAMP 36
#define BLOCK_LAMP_ON 37
#define BLOCK_INVERTER 38
#define BLOCK_INVERTER_ON 39
#define BLOCK_BLAST 40
#define BLOCK_SNOWY_GRASS 41
#define BLOCK_WOOL 42               /* nine colors: BLOCK_WOOL .. BLOCK_WOOL + 8 */
#define BLOCK_COUNT 51

/* Faces of a block as the renderer shades them. */
#define FACE_TOP 0
#define FACE_SIDE_X 1               /* a face crossed by stepping in x */
#define FACE_SIDE_Z 2
#define FACE_BOTTOM 3
#define FACE_COUNT 4

/* Per-type properties. `light` is the block light the type emits (0..15). */
struct BlockInfo {
  unsigned char tex_top;
  unsigned char tex_side;
  unsigned char tex_bottom;
  unsigned char light;
};
extern struct BlockInfo g_blocks[BLOCK_COUNT];

/* ---- Light ----
 * One byte per block: sky light in the high nibble, block light in the low.
 * Solid blocks hold 0. */
#define LIGHT_MAX 15
/* Light a lit lamp emits. Lower than a lantern's so that a circuit blinking
 * its lamps has fewer columns to relight each time. */
#define LAMP_LIGHT 14
#define LIGHT_SKY(l) ((l) >> 4)
#define LIGHT_BLOCK(l) ((l) & 15)
#define LIGHT_PACK(sky, block) (((sky) << 4) | (block))
#define LIGHT_FULL_SKY 0xF0
/* Sky light in water that lies open to the sky: one level less for every
 * WATER_LIGHT_BLOCKS blocks under the surface, and never under
 * WATER_LIGHT_MIN, so that the bed of the deepest sea still shows its
 * texture through the blue of the view from under water. (At a level a
 * block, as in air, a bed ten blocks down came out black.) */
#define WATER_LIGHT_BLOCKS 2
#define WATER_LIGHT_MIN 8

/* ---- View ----
 * The 3D view is VIEW_W x VIEW_H pixels at the top of the 320x240 pixel
 * framebuffer (docs/mem_map.md), shown at 2x. FOCAL is the distance to the
 * projection plane in pixels; FOCAL = VIEW_W / 2 gives a 90 degree
 * horizontal field of view.
 *
 * The camera turns (yaw) and tilts (pitch) and the picture is a true
 * perspective one. For the pixel X to the right of the view's middle and Y
 * above it, the ray in the camera's upright frame (forward and right level,
 * up vertical) is
 *   forward  FOCAL * cos(pitch) - Y * sin(pitch)
 *   right    X
 *   up       FOCAL * sin(pitch) + Y * cos(pitch).
 * Two things follow that the renderer is built on:
 *   - every pixel of a view row has the same forward and upward components,
 *     so the row's rays all climb at one slope per unit of forward distance:
 *     a row is still one entry per height in the ray table below;
 *   - but the rays of a view column no longer share a heading (their forward
 *     component changes from row to row while `right` stays), so a column of
 *     the screen is not one march across the map.
 * So the column renderer draws into a "fan" instead of the screen: fan
 * column c is the set of rays with one heading, fan row r is view row r,
 * and pixel (c, r) is the color where that heading's ray at that row's slope
 * ends. Then each view row is the fan's row, stretched sideways about the
 * middle by the row's own factor (struct View's warp tables): render.c's
 * presenting step.
 *
 * A fan column's heading is `forward * F + right * (c + 0.5 - cols / 2) /
 * FOCAL` for a forward component F that a band of rows shares. A view row
 * whose own forward component (above, over FOCAL) is f samples the fan at
 * F / f columns per pixel, so rows with nearly the same f share a band (the
 * ratio stays near 1, and the fan has about as many pixels as the view) and
 * a steeply tilted view takes several bands, each a separate set of marches
 * drawing its own rows. Level, the whole view is one band with F = 1 and the
 * fan is the view; one band does for a tilt of up to 27 degrees.
 *
 * Tilt stops at PITCH_MAX, short of where the bottom (or top) row would look
 * straight down (up): there every ray's forward component is zero and no
 * heading is shared by a row at all. The player aims further than the view
 * tilts (game.h, AIM_MAX): the camera then stays at PITCH_MAX and the aim's
 * ray shows below (above) the view's middle.
 */
#define VIEW_W 320
#define VIEW_H 208
#define FOCAL 160
#define FOCAL2 320                  /* 2 * FOCAL: rows are measured in half pixels */
#define PITCH_MAX 600               /* angle units: 52.7 degrees up or down */

/* The fan: FAN_COLS columns of FAN_COL_BYTES bytes, of which the first
 * VIEW_H pixels are the column's rows from the top. Pixel (c, r) is the
 * short at byte offset c * FAN_COL_BYTES + r * 2, so a column is drawn with
 * a two-byte stride, and eight columns (a chunk) are exactly a page.
 * FAN_COLS is the widest a band gets: BAND_SPREAD (tables.c) bounds it. */
#define FAN_CHUNKS 60
#define FAN_COLS 480
#define FAN_COL_SHIFT 9
#define FAN_COL_BYTES 512
#define FAN_BYTES 245760
/* Address of fan pixel (c, r). */
#define FAN_PIXEL(c, r) (g_fan + ((c) << (FAN_COL_SHIFT - 1)) + (r))
/* A fan pixel no ray filled: presenting shows the sky there. Colors are
 * 0x0BGR, so no drawn pixel is this value. */
#define SKY_BIT 0x8000

/* ---- Render tables (tables.c) ----
 *
 * struct View holds everything about a frame's projection that depends only
 * on the eye's height and the pitch.
 *
 * Bands: view rows [row0, row1) whose rays share fan columns. `forward` is
 * F above. Distances along a band's rays are in units of the ray's own
 * parameter d: a point at parameter d is d * F forward of the eye. That
 * keeps a steep band's rays, whose forward component is small, at ordinary
 * lengths (and so keeps the precision of everything worked out from d); the
 * distance limits below are the forward distances VIEW_DISTANCE,
 * TEX_DISTANCE, and NEAR_SCAN in each band's units.
 *
 * The ray table: RAY_AT(r, h), for view row r and height h (0..63), is the
 * parameter d (16.16) at which row r's ray reaches height h, in the
 * direction that ray travels:
 *   rows from `split` down descend: the entry is (eye - h) / slope for h
 *     below the eye, and 0 for h at or above it;
 *   rows above `split` ascend: (h - eye) / slope for h above the eye, and 0
 *     for h at or below it,
 * where `slope` is how much height the row's ray changes per unit of d.
 * "Is the ray of row r below height h at parameter d?" is then one compare:
 *   descending: d > RAY_AT(r, h);  ascending: d < RAY_AT(r, h).
 * (0 makes the compare always true or always false as each case needs.)
 * A row belongs to one band, so its entries are in that band's units and
 * may only be compared with that band's rays.
 *
 * Layout: the entries of one height are contiguous, RAY_ROWS of them (VIEW_H
 * rounded up, so a height is 1 KiB and four heights share a page). What the
 * renderer does most is walk up the rows at one height, or test neighboring
 * columns' tops, a block or two apart, on one row; both stay on a page.
 */
#define RAY_HEIGHTS 64
#define RAY_ROWS 256
#define RAY_ROWS_SHIFT 8
#define RAY_TABLE_WORDS 16384       /* RAY_HEIGHTS * RAY_ROWS */
#define RAY_AT(r, h) (g_view->ray[((h) << RAY_ROWS_SHIFT) + (r)])

/* A run of view rows drawn with one set of headings (see the fan, above):
 * rows whose rays have nearly the same forward component. Distances along a
 * band's rays are in units of that component, so a band has its own limits. */
#define BANDS_MAX 12
struct Band {
  int row0;                         /* view rows [row0, row1); both even */
  int row1;
  int forward;                      /* F: the forward component of the band's rays, 16.16 */
  int cols;                         /* fan columns it uses, 0 .. cols - 1: a multiple of 8 */
  int max_dist;                     /* rays stop at this d */
  int tex_dist;                     /* faces entered beyond this d are flat-colored */
  int near_scan;                    /* cells entered nearer than this d find their rows by projection */
  unsigned depth_scale;             /* F << 15: forward distance = high word of (d << 1) * depth_scale */
};

/* One piece of a frame's rendering: a chunk of a band's fan columns, and the
 * rows [row0, row1) of it that the view samples (both even). Items do not
 * overlap, so each can be rendered by any process in any order. */
#define ITEMS_MAX 720               /* BANDS_MAX * FAN_CHUNKS */
struct Item {
  unsigned char band;
  unsigned char chunk;
  unsigned char row0;
  unsigned char row1;
};

/* Everything about a frame that depends only on the eye's height and tilt:
 * its bands and items, the tables that turn distances into rows and rows
 * into fan columns, and the sky's rows. Built by the game process once a
 * frame (tables_build_view) in shared memory, and read-only to every
 * renderer for the rest of the frame. */
struct View {
  /* For the walls: where the ray of each view row meets a wall at distance
   * d (render.c, wall_height). tau[r] is the height row r's ray gains per
   * unit of its band's d, as slope << TAU_SHIFT (negative for descending
   * rows). For textured walls, which can fill a column, rows are grouped
   * into segments, seg_top[r]..seg_bot[r] being row r's, and within a
   * segment the slope is taken to change evenly from row to row, by
   * tau_step[bottom row]: a wall's heights are then two multiplies for a
   * segment and an add for each row of it. A level view's slopes are
   * exactly even and a band is one segment; the more the view tilts, the
   * less even they are and the shorter the segments, each as long as keeps
   * its slopes within SEG_TOLERANCE of the true ones (tables.c). First in
   * the struct, in this order, and the struct at a page boundary: the wall
   * loops read these constantly, at offsets gfx_defs.h names. */
  int tau[VIEW_H];
  int tau_step[VIEW_H];
  unsigned char seg_bot[VIEW_H];
  unsigned char seg_top[VIEW_H];
  int eye_y;                        /* what the view was built for */
  int pitch;
  int built;
  int split;                        /* rows [0, split) ascend, rows [split, VIEW_H) descend */
  int cos_pitch;                    /* 2.14 */
  int sin_pitch;
  int band_count;
  int item_count;
  struct Band band[BANDS_MAX];
  struct Item item[ITEMS_MAX];
  /* Presenting: view pixel x of row r shows fan column
   * (warp_start[r] + x * warp_step[r]) >> 16. */
  unsigned warp_start[VIEW_H];
  unsigned warp_step[VIEW_H];
  /* How far up the sky's gradient each row is, 0 (the horizon and below)
   * to SKY_STEPS - 1. */
  unsigned char sky_step[VIEW_H];
  unsigned ray[RAY_TABLE_WORDS];
};
#define TAU_SHIFT 29                /* a slope times d << 3 is then a 16.16 height in the product's high word */

/* Shade rows: SHADE_LEVELS brightness levels of the 256-color palette, each
 * row 256 framebuffer pixels (0x0BGR shorts). */
#define SHADE_LEVELS 32
#define SHADE_ROW_BYTES 512

/* ---- Generated assets (assets.s) ---- */
extern unsigned short g_palette[256];     /* 0x0BGR color of each palette index */
extern unsigned short g_tex_avg[TEX_COUNT]; /* each texture's mean color, 0x0BGR */
extern short g_sin[5120];                 /* sin, 2.14, ANGLE_COUNT * 5 / 4 entries */
/* 16x16 textures of palette indices, column-major: texel (u, v) of texture t
 * is g_textures[t * 256 + u * 16 + v], with v = 0 at the top of the face. */
extern unsigned char g_textures[TEX_TOTAL_BYTES];
#define TEX_BYTES 256

/* Camera for one frame. */
struct Camera {
  int x;                            /* 16.16 */
  int y;                            /* eye height, 16.16 */
  int z;
  int yaw;                          /* 0..ANGLE_MASK */
  int pitch;                        /* -PITCH_MAX..PITCH_MAX, positive up */
};

/* ---- World storage (world.c) ---- */
extern unsigned char* g_vox;        /* block types, [(cell << COLUMN_SHIFT) + y] */
extern unsigned char* g_light;      /* light bytes, same indexing: g_vox + WORLD_H */
extern unsigned* g_cmap;            /* column records, [cell] */
extern unsigned char* g_runs;       /* solid runs, [cell * RUN_BYTES] */
/* The same two tables for the world with its water taken away: what an eye
 * under water looks through (render_set_dry). They are kept beside the
 * others, both rebuilt whenever a column changes, so that going under and
 * coming up again costs a frame nothing. A column without water has the same
 * entries in both, except that the dry record's light is whatever stands
 * above the dry top. */
extern unsigned* g_cmap_dry;
extern unsigned char* g_runs_dry;
/* No column's top is above this height (it only ever grows): an ascending
 * view ray that has risen past it can hit nothing more. */
extern int g_world_top;
/* The same for the columns near a place: no top among the columns within
 * `reach` * COARSE_CELLS - 1 of column (x, z), along either axis, is above
 * what this returns. (It is kept per COARSE_CELLS x COARSE_CELLS square of
 * columns, and like g_world_top only grows, so it may say more than is
 * there after digging.) */
int world_top_near(int x, int z, int reach);
#define COARSE_SHIFT 3
#define COARSE_CELLS 8
#define COARSE_W 30                 /* WORLD_W / COARSE_CELLS */
extern int g_cell_x[WORLD_W];       /* x part of a cell index */
extern int g_cell_z[WORLD_W];       /* z part of a cell index */

#define CELL(x, z) (g_cell_x[x] + g_cell_z[z])
#define VOX(x, y, z) (g_vox[(CELL(x, z) << COLUMN_SHIFT) + (y)])

/* Allocate and clear the world arrays and build the index tables. Returns 0,
 * or -1 if memory could not be mapped. */
int world_init(void);
/* Block type at (x, y, z); BLOCK_BEDROCK outside the world's sides (at any
 * height) or below it, BLOCK_AIR above it. */
int world_get(int x, int y, int z);
/* What a block taken away at (x, y, z) leaves behind: BLOCK_WATER if water
 * lies on the place or beside it, BLOCK_AIR otherwise. Water does not flow
 * in this world, and this is all the flowing there is: a hole dug under
 * water stands full of it and does not become a bubble of air. */
int world_hole(int x, int y, int z);
/* Rebuild the column record and run list of column (x, z) from its blocks
 * and light. */
void world_rebuild_column(int x, int z);
/* Rebuild every column record (after generation or loading). */
void world_rebuild_all(void);
/* Whether a block type fills its cube for rendering and light. */
#define BLOCK_SOLID(type) ((type) != BLOCK_AIR)
/* BLOCK_SOLID as a function. */
int block_is_solid(int type);
/* Whether a view ray stops at a block type when it passes through `clear`
 * as it does through air: BLOCK_AIR for the ordinary view, in which every
 * block stops it, BLOCK_WATER for the view from under water. */
#define BLOCK_STOPS(type, clear) ((type) != BLOCK_AIR && (type) != (clear))

/* ---- Generator (gen.c) ---- */
/* Fill the world from `seed`. `progress`, if not NULL, is called with 0..100. */
void gen_world(unsigned seed, void (*progress)(int percent));

/* Set block (x, y, z) and rebuild its column record. Light is not updated:
 * follow one or more of these with light_relight_box. */
void world_set(int x, int y, int z, int type);

/* ---- Light (light.c) ---- */
/* Compute sky and block light for the whole world from scratch. */
void light_init_world(void);
/* Recompute the light of the columns in [x0, x1] x [z0, z1] (clamped to the
 * world), taking the light just outside the box as given. To follow a
 * changed block, the box must reach LIGHT_MAX blocks past it on every side. */
void light_relight_box(int x0, int z0, int x1, int z1);

/* ---- Tables (tables.c) ---- */
extern struct View* g_view;         /* the view in use */
extern unsigned short* g_shade;     /* SHADE_LEVELS rows of 256 pixels */
extern unsigned char* g_lightmap;   /* 1024 bytes, [light byte * 4 + face] -> shade row */
/* Each texture's mean color at every shade row, for faces too distant to
 * texture, blended toward the fog color in FOG_LEVELS steps of distance:
 *   g_flat[((fog * 2 * SHADE_LEVELS + row) * FLAT_ROW_SHORTS) + texture].
 * Fog level 0 is the unfogged color; a face entered at forward distance d
 * uses level (d - FOG_START) >> FOG_SHIFT, clamped to 0..FOG_LEVELS - 1.
 * Rays end at FOG_START + (FOG_LEVELS << FOG_SHIFT), where the last level
 * has all but dissolved into the sky. */
extern unsigned short* g_flat;
#define FLAT_ROW_SHORTS 64
#define FOG_LEVELS 8
#define FOG_START 2097152           /* 32 blocks, 16.16 */
#define FOG_SHIFT 19                /* 8 blocks per level */
#define VIEW_DISTANCE 6291456       /* 96 blocks: FOG_START + (FOG_LEVELS << FOG_SHIFT) */
#define TEX_DISTANCE 1572864        /* 24 blocks: faces entered beyond this are flat-colored */
#define NEAR_SCAN 786432            /* 12 blocks: see struct Band */
/* The sky gradient: four pixels per view row, repeated across the row. The
 * four differ by an ordered dither, which hides the steps of 12-bit color.
 * Pixel (x, y) of the sky is g_sky_pix[y * 4 + (x & 3)]. */
extern unsigned short* g_sky_pix;

/* Allocate the tables and build the ones that never change. Returns 0 or -1. */
int tables_init(void);
/* The view for an eye height (16.16) and pitch. There are two buffers: this
 * builds into the one g_view does not point at and returns it, or returns
 * g_view itself if that already holds this view. So the game process can
 * prepare the next frame's view while the render workers still read the
 * current one, and switch (assign g_view) between frames. */
struct View* tables_build_view(int eye_y, int pitch);
/* Build the view and switch to it at once (when nothing else is rendering). */
void tables_set_view(int eye_y, int pitch);
/* Rebuild the shade rows, light map, and fogged flat colors for a time of
 * day (0..DAY_LENGTH-1; 0 is sunrise, DAY_LENGTH / 2 sunset). Costly: call it
 * when the light has changed noticeably, not every frame. */
void tables_set_time(int time_of_day);
/* The same, a few shade rows per call, so the cost is spread over frames:
 * the first call of a pass fixes the time it builds toward, and the call
 * that completes it returns 1. Rows built so far already show the new light;
 * between two nearby times the mixture is not visible. */
int tables_step_time(int time_of_day);
/* Set the sky gradient for the last time of day set and the rows of `view`.
 * Cheap (it copies rows of a prepared ramp), and free when nothing changed. */
void tables_set_sky(struct View* view);
#define DAY_LENGTH 24000
/* How bright the sky is at the last time set, 0..256. */
extern int g_daylight;

/* ---- Renderer (render.c) ---- */
extern unsigned short* g_fan;       /* the fan, FAN_BYTES bytes */
/* Allocate the fan. Returns 0, -1 for no memory, or -2 if gfx_defs.h does
 * not describe this file's structures. */
int render_init(void);
/* Choose the world the frames from here on are rendered from: with `dry`
 * set, the one without its water, for an eye that is under water (water
 * there is passed through like air, and faces that border it are lit by the
 * light standing in it); otherwise the ordinary one, which is also what is
 * used before the first call. Takes effect at the next render_begin; every
 * process rendering a frame must have made the same choice for it. */
void render_set_dry(int dry);
/* Start rendering a frame seen by `cam`: latch the camera, the view in use
 * (g_view, which must be the one for the camera's height and pitch), and
 * the tables' current contents. */
void render_begin(struct Camera* cam);
/* Render item `item` (0 .. g_view->item_count - 1) of the frame begun with
 * render_begin into the fan. Items are independent and can be rendered in
 * any order, by any process that has begun the frame. */
void render_item(int item);
/* Begin a frame and render all of it. */
void render_frame_all(struct Camera* cam);
/* Where the items this process has rendered since render_begin left the
 * fan unfilled: every fan pixel of theirs above row `from` is unfilled, and
 * none from row `until` down is. */
void render_unfilled(int* from, int* until);
/* Presenting: once every item is rendered, write view rows [row0, row1) of
 * the picture into `out`, VIEW_W pixels a row with row 0 first (`out` is
 * the whole view's buffer, not the first row asked for; it may be the
 * screen). `sky_from` and `sky_until` are render_unfilled's rows for the
 * whole frame: the least `from` and the greatest `until` of the processes
 * that rendered it (0 and VIEW_H if unknown). Rows above sky_from are
 * filled with sky without a look at the fan; in the other rows a fan pixel
 * set since rendering (sky.c) shows as it was set. */
void render_present(unsigned short* out, int row0, int row1, int sky_from, int sky_until);
/* Fill `out`, a whole view as above, with the sky gradient last set
 * (tables_set_sky): a backdrop for screens that show no world. */
void render_sky(unsigned short* out);
/* Debug switches: draw every face in a color that identifies it instead of
 * its texture, and use the C versions of the gfx.s routines. */
extern int g_render_face_ids;
extern int g_render_c_only;
/* Cells the assembly item loop has handed to the C renderer: those of
 * columns with more runs than a run list holds. Only ever added to; the
 * self-test clears it to see that its views reach that path. */
extern int g_render_overflow_cells;
/* The color g_render_face_ids gives face `face` (FACE_*) of the block at
 * height y in cell `cell`. */
int render_face_id(int cell, int y, int face);
/* The straightforward per-pixel renderer the optimized one is checked
 * against (host harness and guest self-test only): renders every item. */
void render_frame_reference(struct Camera* cam);

/* ---- gfx.s ---- */
/* Copy `words` (> 0) 32-bit words between word-aligned buffers. */
void copy_words(void* dst, void* src, unsigned words);
/* dst[i] = src[i] + add[i] for `words` (> 0) 32-bit words. */
void add_words(unsigned* dst, unsigned* src, unsigned* add, unsigned words);
/* Set `words` (> 0) 32-bit words to `value`. */
void fill_words(unsigned* dst, unsigned value, unsigned words);
/* Darken `count` (> 0) words of pixels: each becomes ((word >> shift) &
 * mask) + add. */
void dim_words(unsigned* words, unsigned count, unsigned shift, unsigned mask, unsigned add);
/* Set `count` (> 0) runs of pixels in the buffer at `base`. A run is two
 * words: its first pixel's byte offset from `base`, and its length in
 * pixels (> 0) << 16 | its 16-bit pixel value. */
void gfx_spans(unsigned short* base, unsigned* runs, unsigned count);

/* ---- Fixed-point helpers ----
 * Defined here so each caller gets them inline. bcc reaches the high half of
 * a product through __builtin_mulh; the host harness uses 64-bit arithmetic.
 * Both give exactly the same results. */
#define FX_RECIP_MAX 0x3FFFFFFF
#ifdef GEODE_HOST
#define FX_FN static inline
/* (a * b) >> 16 for signed 16.16 operands: bits 47..16 of the 64-bit product. */
FX_FN int fx_mul(int a, int b){
  return (int)(((long long)a * (long long)b) >> 16);
}
/* The high word of the signed 64-bit product a * b (rounded down). */
FX_FN int fx_mulh(int a, int b){
  return (int)(((long long)a * (long long)b) >> 32);
}
/* The high word of the unsigned 64-bit product a * b. */
FX_FN unsigned fx_mulhu(unsigned a, unsigned b){
  return (unsigned)(((unsigned long long)a * (unsigned long long)b) >> 32);
}
/* floor(2^32 / a) for a > 0 (the reciprocal of a 16.16 value), saturating at
 * FX_RECIP_MAX. */
FX_FN int fx_recip(int a){
  long long r = ((long long)1 << 32) / a;
  return r > FX_RECIP_MAX ? FX_RECIP_MAX : (int)r;
}
#else
#define FX_FN static
/* The same four for bcc, described above. a * b is the low word of the
 * product, which is all C gives; the builtin supplies the high word. */
FX_FN int fx_mul(int a, int b){
  return (int)(((unsigned)__builtin_mulh(a, b) << 16) | ((unsigned)(a * b) >> 16));
}
FX_FN int fx_mulh(int a, int b){
  return __builtin_mulh(a, b);
}
FX_FN unsigned fx_mulhu(unsigned a, unsigned b){
  return __builtin_mulhu(a, b);
}
FX_FN int fx_recip(int a){
  if (a < 4) return FX_RECIP_MAX;
  /* 2^32 does not fit a register: divide 2^32 - 1 instead, which gives the
   * same quotient unless a divides 2^32, i.e. is a power of two. */
  unsigned q = 0xFFFFFFFFu / (unsigned)a;
  if ((a & (a - 1)) == 0) q += 1;
  return q > FX_RECIP_MAX ? FX_RECIP_MAX : (int)q;
}
#endif

#endif
