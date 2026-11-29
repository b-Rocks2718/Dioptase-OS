#ifndef GEODE_GFX_DEFS_H
#define GEODE_GFX_DEFS_H

/*
 * Constants shared by the C renderer and gfx.s. The Makefile turns every
 * `#define NAME <number>` line of this file into a -DNAME=<number> flag for
 * the assembler, which has no #include, so keep each definition on one line
 * with a plain decimal or hex literal.
 *
 * CS_* are byte offsets into struct Hot (render.c), the one page of state
 * the assembly works from: struct Col's fields first, then copies of the
 * pointers and small tables the hot loops use. render_init() checks them
 * against the structs at startup.
 */

#define CS_CAM_X 0
#define CS_CAM_Y 4
#define CS_CAM_Z 8
#define CS_SPLIT 12
#define CS_MAX_DIST 16
#define CS_TEX_DIST 20
#define CS_JUMP_X 24
#define CS_JUMP_Z 28
#define CS_SIDE_X 32
#define CS_SIDE_Z 36
#define CS_DELTA_X 40
#define CS_DELTA_Z 44
#define CS_RX 48
#define CS_RZ 52
#define CS_STEP_X 56
#define CS_STEP_Z 60
#define CS_CELL 64
#define CS_D_ENTRY 68
#define CS_ENTERED 72
#define CS_RX8 76
#define CS_RZ8 80
#define CS_FLAT_SCALE 84
#define CS_YBOT 88
#define CS_YTOP 92
#define CS_IV_COUNT 96
#define CS_COL 100
#define CS_COL_OFF 104
#define CS_IV_TOP 108
#define CS_IV_BOT 156
#define CS_ROW_LO 204
#define CS_ROW_HI 208
#define CS_NEAR_SCAN 212
#define CS_DEPTH_SCALE 216
#define CS_COS_PITCH 220
#define CS_SIN_PITCH 224
#define CS_BYTES 228

/* struct Hot, after its struct Col. */
#define CS_FAN 228
#define CS_CMAP 232
#define CS_VOX 236
#define CS_LIGHT 240
#define CS_RUNS 244
#define CS_RAY 248
#define CS_SHADE 252
#define CS_FLAT 256
#define CS_WORLD_TOP 260
#define CS_TAU 264
/* The march in gfx_item: the row being worked on and its ray-table entry,
 * kept across calls to the drawing routines. */
#define CS_CURSOR 268
#define CS_CURSOR_ENTRY 272
/* gfx_general's working state: see its header comment in gfx.s. */
#define CS_GEN_CURSOR 276
#define CS_GEN_WALL_TOP 280
#define CS_GEN_RETURN 284
#define CS_GEN_INDEX 288
#define CS_GEN_UNDER 292
#define CS_GEN_OVER 308
#define CS_GEN_A_IN 324
#define CS_GEN_B_IN 340
#define CS_GEN_NEW_TOP 356
#define CS_GEN_NEW_BOT 412
/* gfx_wall: the run's bottom and its highest height, 16.16. */
#define CS_WALL_LO 468
#define CS_WALL_TOP 472
/* Set when a column gave up rows it could not keep track of (keep_free in
 * render.c): they stay unfilled without being counted as such. */
#define CS_DROPPED 476
/* gfx_row_below: the height and distance it was last asked about (a
 * distance of 0 for none), and the row it answered. */
#define CS_ASKED_H 480
#define CS_ASKED_D 484
#define CS_ASKED_ROW 488
/* gfx_wall: the top row of the segment being drawn, and the top (16.16)
 * of the block whose texture and light are set up. */
#define CS_WALL_SEG_TOP 492
#define CS_WALL_BLOCK_TOP 496
/* The block type, besides air, that this frame's rays pass through
 * (render_set_dry): BLOCK_AIR itself for none, BLOCK_WATER for the view from
 * under water. gfx_wall asks it whether the block in front of a wall covers
 * it. */
#define CS_CLEAR_BLOCK 500
/* Tables. A byte load reaches an offset under 2048 directly, which the
 * block and light tables need for their odd offsets; the clamp tables are
 * reached through CS_SAT_*_MID, the address of their entry for coordinate 0
 * (CS_SAT_* + GD_SAT_BIAS). */
#define CS_BLOCKS 512
#define CS_LIGHTMAP 768
/* struct ItemWork (render.c): what gfx_item needs besides the struct Col,
 * kept under offset 2048 so a word load reaches each directly. The item
 * being rendered: its rows [row0, row1) and what item_skip chose for it. */
#define CS_IT_ROW0 1792
#define CS_IT_ROW1 1796
#define CS_IT_SKIP_UNTIL 1800
#define CS_IT_SKIP_REACH 1804
/* The frame: how the ray changes from one fan column to the next, the eye's
 * cell and column, and how far (16.16 blocks) the eye is from the next
 * column boundary going up (POS) or down (NEG) each axis. */
#define CS_IT_RAY_STEP_X 1808
#define CS_IT_RAY_STEP_Z 1812
#define CS_IT_EYE_CELL 1816
#define CS_IT_EYE_X 1820
#define CS_IT_EYE_Z 1824
#define CS_IT_NEAR_X_POS 1828
#define CS_IT_NEAR_X_NEG 1832
#define CS_IT_NEAR_Z_POS 1836
#define CS_IT_NEAR_Z_NEG 1840
/* The rows this process has left unfilled in the frame so far
 * (render_unfilled). */
#define CS_IT_SKY_FROM 1844
#define CS_IT_SKY_UNTIL 1848
#define CS_SAT_U 2048
#define CS_SAT_V 3072
#define CS_SAT_U_MID 2560
#define CS_SAT_V_MID 3584
#define CS_HOT_BYTES 4096

/* View and table geometry (geode.h). */
#define GD_VIEW_W 320
#define GD_VIEW_H 208
#define GD_FOCAL 160
/* VIEW_H / 2, VIEW_W * 2 (a view row's bytes), and VIEW_W / 8. */
#define GD_VIEW_MID 104
#define GD_VIEW_ROW_BYTES 640
#define GD_VIEW_QUADS 40
/* From a row's warp_start entry, plus one word, to its warp_step entry
 * (struct View keeps the two tables side by side): VIEW_H * 4 - 4. */
#define GD_WARP_STEP_NEXT 828
/* log2 of a fan column's bytes, and the mark of an unfilled fan pixel. */
#define GD_FAN_COL_SHIFT 9
#define GD_FAN_COL_BYTES 512
#define GD_SKY_BIT 0x8000
/* A row's slope is kept shifted left by this (struct View's tau), and the
 * view's other wall tables are at these bytes from its tau: tau_step,
 * seg_bot, and seg_top. */
#define GD_TAU_SHIFT 29
#define GD_TAU_STEP 832
#define GD_SEG_BOT 1664
#define GD_SEG_TOP 1872
/* log2 of the bytes one height's entries take in the ray table (RAY_ROWS words). */
#define GD_RAY_HEIGHT_SHIFT 10
#define GD_SHADE_ROW_SHIFT 9
#define GD_FLAT_ROW_SHIFT 7
#define GD_FOG_START 2097152
#define GD_FOG_SHIFT 19
#define GD_FOG_MAX 7
#define GD_FOG_LEVEL_SHIFT 13
#define GD_SAT_BIAS 512

/* log2 of a cell's bytes in the block and light arrays (COLUMN_SHIFT), and
 * how far a cell's light bytes are past its blocks (WORLD_H: world.c keeps
 * each column's light right after its blocks). */
#define GD_COLUMN_SHIFT 7
#define GD_COLUMN_LIGHT 64

/* Column record markers and tile geometry (geode.h). */
#define GD_COL_EDGE 254
#define GD_TILE_STRIDE 32
/* For gfx_item's column setup (column_setup in render.c). The cell-index
 * steps from the last cell of a tile to the first of the next along x
 * (TILE_RECORDS - TILE_CELLS) and along z (WORLD_TILES * TILE_RECORDS -
 * TILE_CELLS * TILE_STRIDE); the parts of a cell index (world.c's
 * g_cell_x, g_cell_z): a tile is TILE_CELLS columns across and holds
 * 1 << GD_TILE_RECORDS_SHIFT records, a row of tiles 1 << GD_TILE_ROW_SHIFT,
 * and a row of a tile's cells 1 << GD_TILE_STRIDE_SHIFT. */
#define GD_TILE_JUMP_X 994
#define GD_TILE_JUMP_Z 7232
#define GD_TILE_CELLS 30
#define GD_TILE_RECORDS_SHIFT 10
#define GD_TILE_ROW_SHIFT 13
#define GD_TILE_STRIDE_SHIFT 5
#define GD_WORLD_W 240
/* A ray component smaller than this (16.16) is taken never to cross that
 * axis's boundaries (RAY_AXIS_MIN); the distance used then (FX_RECIP_MAX);
 * and log2 of the least skip worth making, in columns (SKIP_LEAST). */
#define GD_RAY_AXIS_MIN 64
#define GD_FX_RECIP_MAX 0x3FFFFFFF
#define GD_SKIP_LEAST_SHIFT 2

/* Events col_run returns. */
#define EV_DONE 0
#define EV_GENERAL 1

#endif
