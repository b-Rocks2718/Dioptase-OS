#ifndef GEO_H
#define GEO_H

/* GEODE 2: the world as it is stored, lit and drawn.
 *
 * The renderer goes back to the one that Claude Fable 5.2 wrote for the first
 * GEODE: rays marched over a map of columns, a "fan" that makes tilting the view
 * possible, tiles of 30 x 30 columns that fit a page. New are worlds twice as high
 * with a ceiling as well as a floor; smooth, coloured light; pictures that cover
 * two blocks; a depth for every pixel, so that figures can stand in the world;
 * water one sees into. All processes work on one copy of the world, in shared
 * memory.
 *
 * Everything is integer arithmetic. Lengths are 16.16 fixed point, 1 block is
 * 65536. x goes east, z south, y up. */

#include "fx.h"
#include "blocks.h"

/* ---- the world ----
 *
 * WORLD_W x WORLD_W columns of WORLD_H blocks, kept in tiles of TILE_CELLS x
 * TILE_CELLS columns with a border one column wide, which makes TILE_STRIDE x
 * TILE_STRIDE = 1024 entries: a page of march words. A ray visits about a hundred
 * columns; in tiles it touches a few pages where rows of the whole map would cost
 * one page a step, and the TLB has 16 entries (docs/ISA.md). The border entries
 * send the marching loop on to the next tile, so that it needs no test for the
 * edge of anything.
 *
 * A column's number ("cell") is cell_x[x] + cell_z[z]; all arrays that hold
 * something for each column are indexed with it. */
#define TILE_CELLS 30
#define TILE_STRIDE 32
#define TILE_RECORDS 1024
#define WORLD_TILES 8
#define WORLD_W 240
#define WORLD_H 128
#define COLUMN_SHIFT 7
#define MAP_RECORDS 65536

/* The world of the sandbox has no end, and what is in memory is a window on it that follows
 * the player (win.h). Its tiles lie in a ring: the world's tile (tx, tz) is always in slot
 * TILE_SLOT(tx, tz), and only the two tables say which column of the window is which. So
 * nothing is copied when the window moves. In the story they stand still. */
#define TILE_OF(X) (((X) >= 0 ? (X) : (X) - (TILE_CELLS - 1)) / TILE_CELLS)
#define TILE_SLOT(tx, tz) (((tx) & 7) + ((tz) & 7) * 8)
#define SLOT_SHIFT 10                /* cell >> this is its slot */
#define TILE_CELL(slot, cx, cz) ((slot) * TILE_RECORDS + (cx) + 1 + ((cz) + 1) * TILE_STRIDE)
#define SLOTS_X 7168                 /* the bits of a cell's number that say which tile along x, */
#define SLOTS_Z 57344                /* and which along z */
/* The number on the other side of a border: x and z each go round. */
#define JUMP_X(cell, jump) ((cell) ^ (((cell) ^ ((cell) + (jump))) & 8191))
#define JUMP_Z(cell, jump) (((cell) + (jump)) & 65535)
/* How far each tile has come, by slot. Only one that is there is seen and can be entered. */
extern unsigned char* g_there;
#define TILE_GONE 0
#define TILE_COMES 1                 /* it is being made; nothing goes into it */
#define TILE_OPEN 2                  /* light goes in and out */
#define TILE_LIT 3                   /* its corners and faces are being made */
#define TILE_THERE 4
/* The world place of the window's column (0, 0): multiples of TILE_CELLS, 0 in the story. */
extern int win_x;
extern int win_z;

extern unsigned char* g_vox;         /* the blocks: [(cell << COLUMN_SHIFT) + y] */
extern int g_cell_x[WORLD_W];
extern int g_cell_z[WORLD_W];
#define CELL(x, z) (g_cell_x[x] + g_cell_z[z])
#define VOX(x, y, z) g_vox[(CELL(x, z) << COLUMN_SHIFT) + (y)]
/* How a block looks: not at all (air), see-through half and half (water, glass), as a
 * picture with holes (a grating), or solid. The renderer keeps the first three apart
 * from solid ones: they are drawn when everything behind them is there. */
#define LOOK_NONE 0
#define LOOK_BLEND 1
#define LOOK_CUT 2
#define LOOK_SOLID 3
extern unsigned char g_look[256];
#define DRAWN(type) (g_look[type] == LOOK_SOLID)

/* What the game knows of a kind of block. Pictures are given as the number of
 * their first tile; `many` has bit f set if the picture of face f (top, side,
 * bottom) covers two blocks each way, in four tiles. */
struct Block {
  unsigned short tile[3];
  unsigned char many;
  unsigned char light;               /* how far its light reaches in blocks, 0..31 */
  unsigned char hue;
  unsigned char dig;                 /* DIG_* */
  unsigned short flags;              /* BF_* */
  unsigned char gives;               /* what one has in the pocket after digging it */
  unsigned char spare[3];            /* of the sandbox: tool, grade, toughness (sand_blocks.h) */
};
/* There are two sets of blocks, each with pictures of its own: that of the story
 * (tools/blocks.py) and that of the sandbox (tools/sand_blocks.py). A number that both
 * have means the same in both. g_blocks and all that hangs on it (the pictures below,
 * g_look) belong to the set in use, in every process for itself. */
#define SET_STORY 0
#define SET_SAND 1
extern struct Block* g_blocks;       /* [256] */
extern struct Block story_blocks[256];
extern struct Block sand_blocks[256];
extern int g_block_set;
/* Use one of them from now on. The other processes follow with blocks_follow, before they
 * do anything for a picture or a job. */
void blocks_use(int set);
int blocks_there(int set);           /* have its pictures been loaded? */
void blocks_follow(void);

/* ---- march words ----
 *
 * One word for each column says all that the marching loop has to know:
 *   bits 10..16  the top of the floor: the height of the first block above the
 *                solid ground that begins at y = 0; 0 where there is none, over
 *                the deep. In this place it is the byte offset of that height's
 *                rows in the ray table.
 *   bits 24..30  the ceiling: the height at which the rock begins that goes on to
 *                the top of the world; MARCH_SKY for open sky.
 *   bit 31       special: something is between floor and ceiling (a bridge, a tree,
 *                a cave, a window), or this is a border entry: MARCH_GUARD, go on in
 *                the next tile, or MARCH_EDGE, the world ends.
 *   bits 17..23  for special columns, the bottom of the lowest and
 *   bits 3..9    the top of the highest thing in between: rays that stay under the
 *                one or over the other need not know of them.
 *   bit 2        water stands on the floor and there is nothing else in between; its
 *                surface is at the height in bits 17..23.
 * A column without any air has floor and ceiling at 126. */
#define MARCH_FLOOR_SHIFT 10
#define MARCH_CEIL_SHIFT 24
#define MARCH_LOW_SHIFT 17
#define MARCH_HIGH_SHIFT 3
#define MARCH_GUARD 1
#define MARCH_EDGE 2
#define MARCH_WATER 4
#define MARCH_SPECIAL 0x80000000
#define MARCH_FLOOR(w) (((w) >> MARCH_FLOOR_SHIFT) & 127)
#define MARCH_CEIL(w) (((w) >> MARCH_CEIL_SHIFT) & 127)
#define MARCH_LOW(w) (((w) >> MARCH_LOW_SHIFT) & 127)
#define MARCH_HIGH(w) (((w) >> MARCH_HIGH_SHIFT) & 127)
#define MARCH_SKY 127
extern unsigned* g_march;
/* Four 32-bit slices per column. Bit y%32 of slice y/32 marks a
 * non-air block in g_present and a solid one in g_solid. Updated with
 * the runs, before light_faces reads the four adjacent columns. */
#define MASK_WORDS 4
extern unsigned* g_present;
extern unsigned* g_solid;

/* A column's solid runs, lowest first, as pairs of bytes (bottom, top), unused pairs
 * 0; then in the same way its runs of see-through blocks. A column with more solid
 * ones than RUNS_MAX has RUNS_MORE in byte 0, and whoever wants its runs looks at its
 * blocks; see-through ones beyond that are not drawn. */
#define RUNS_MAX 8
#define RUN_BYTES 32
#define RUNS_CLEAR 16
#define RUNS_MORE 0xFF
extern unsigned char* g_runs;

/* ---- light ----
 *
 * Two kinds of light stand in the air. *Sun*: what falls from the crystals of the
 * ceiling, or from the sky of the island, straight down and then a little to the
 * sides; it is worked out as if it shone, and how much it does shine is a number
 * for each column (g_day), so that a region of the world can dawn without a block
 * being lit anew. *Glow*: what lamps and such give, in the colour (hue) of the
 * strongest near enough, falling off with the true distance and stopped by what
 * stands in the way.
 *
 * g_lite holds both for every block of air, one half word: glow in bits 0..4
 * (0..31), hue in 5..8, sun in 9..12; LITE_BLOCKED for a block that light does not
 * go through, LITE_SEEN for one that can be seen, so that it has faces to be lit. Faces are not lit from that but from g_vert, which has the light at
 * every corner between blocks: the mean of the eight blocks that meet there, and
 * how many of them are solid, so that light is smooth over a wall and shadow
 * gathers in corners. Bits 0..5 glow, 6..9 hue, 10..13 sun, 14..15 how open the
 * corner is. Corner (x, y, z) is the one with the smallest coordinates of block
 * (x, y, z); the borders of the tiles hold copies, so that all four corners of a
 * column stand at cell, cell + 1, cell + 32 and cell + 33. */
#define GLOW_MAX 31
#define SUN_MAX 15
#define LITE_BLOCKED 0x8000
#define LITE_SEEN 0x4000
#define LITE_GLOW(l) ((l) & 31)
#define LITE_HUE(l) (((l) >> 5) & 15)
#define LITE_SUN(l) (((l) >> 9) & 15)
#define LITE_PACK(glow, hue, sun) ((glow) | (hue) << 5 | (sun) << 9)
#define VERT_GLOW(v) ((v) & 63)
#define VERT_HUE(v) (((v) >> 6) & 15)
#define VERT_SUN(v) (((v) >> 10) & 15)
#define VERT_OPEN(v) (((v) >> 14) & 3)
extern unsigned short* g_lite;       /* [(cell << COLUMN_SHIFT) + y] */
extern unsigned short* g_vert;
/* Unfogged air colour of a side with an open neighbour, same index as
 * g_vox. Hidden entries are black for rounded strip endpoints. Each
 * light job owns its rows. During dawn rendering sees whole half words,
 * old or new. */
extern unsigned short* g_far;
/* How much the sun shines on a column, 0..255: a region that is awake counts in
 * full inside and less and less over its border. */
extern unsigned char* g_day;

/* The floor and the ceiling of every column, ready for drawing: four words.
 *   0, 1  the light at the four corners of the floor, of the ceiling: a byte each,
 *         (x, z), (x+1, z), (x, z+1), (x+1, z+1) from the lowest up; bits 2..7
 *         brightness, 0..1 how open the corner is
 *   2     bits 0..9 the tile of the floor, 10..19 of the ceiling, 20..23 and 24..27
 *         the hue of their light. FACE_CRYSTAL marks columns needing
 *         a palette refresh. FACE_COLOUR means at least one exposed side
 *         has a non-black distant colour.
 *   3     unfogged floor and ceiling colours, low and high half words */
#define FACE_CRYSTAL 0x10000000
#define FACE_COLOUR 0x80000000
#define FACE_WORDS 4
#define FACE_SHIFT 2
extern unsigned* g_face;

/* ---- the view ----
 *
 * VIEW_W x VIEW_H pixels: all of the pixel layer that a user program can reach (the
 * system maps 236 of its 240 rows; docs/mem_map.md). FOCAL is the distance to the
 * plane of projection in pixels: 90 degrees across.
 *
 * For the pixel X to the right of the middle and Y above it the ray, in the
 * camera's upright frame, is
 *   forward  FOCAL * cos(pitch) - Y * sin(pitch)
 *   right    X
 *   up       FOCAL * sin(pitch) + Y * cos(pitch).
 * All pixels of a row climb at one slope, but the rays of a column of pixels do not
 * have the same heading once the view is tilted. So the renderer draws a *fan*:
 * column c of the fan is one heading, row r is row r of the view; and a row of the
 * picture is that row of the fan, stretched about the middle by a factor of its own
 * (render_present). Rows whose forward parts are within a factor of two of each
 * other make a *band* with headings of its own. A view tilted up to 27 degrees is
 * one band, the steepest four. At PITCH_MAX it stops, before the last row would
 * look straight down and have no heading at all. */
#define VIEW_W 320
#define VIEW_H 236
#define FOCAL 160
#define FOCAL2 320                   /* rows are measured in half pixels */
#define PITCH_MAX 560                /* 49 degrees up or down */
#define FAN_COLS 480
#define FAN_CHUNKS 60
#define FAN_COL_SHIFT 9              /* a column of the fan: 256 pixels, 512 bytes */
#define FAN_BYTES 245760
#define FAN_AT(c, r) (((c) << (FAN_COL_SHIFT - 1)) + (r))
#define SKY_BIT 0x8000               /* a pixel of the fan that no ray filled */

/* How far one sees, in 16.16 blocks. Faces entered beyond `tex_dist` of struct Lighting
 * have the mean colour of their picture and fade from there on, a level every
 * 1 << fog_shift, until nothing is left at `view_dist`. In air that is 28 blocks, 8 for
 * a level and 116; under water it is less. */
#define FOG_LEVELS 11
#define AIR_TEX_DIST 1835008
#define AIR_FOG_SHIFT 19
#define AIR_VIEW_DIST 7602176
#define SAND_SEES 100                /* blocks in the sandbox, at the most: its window ends a little farther out (win.c) */
#define WATER_TEX_DIST 917504        /* 14 */
#define WATER_FOG_SHIFT 18           /* 4 blocks a level */
#define WATER_VIEW_DIST 3801088      /* 58 */

/* The ray table: RAY_AT(r, h) is the distance, in the units of the row's band, at
 * which the ray of row r reaches height h:
 *   rows from `split` down descend: (eye - h) / slope below the eye, else 0;
 *   rows above it ascend: (h - eye) / slope above the eye, else 0.
 * "Is the ray of row r below height h at distance d?" is then one compare:
 * descending d > RAY_AT, ascending d < RAY_AT. The rows of one height stand
 * together, RAY_ROWS of them, a KiB. */
#define RAY_HEIGHTS 128
#define RAY_ROWS 256
#define RAY_ROWS_SHIFT 8
#define RAY_TABLE_WORDS 32768
#define RAY_AT(r, h) (g_view->ray[((h) << RAY_ROWS_SHIFT) + (r)])

#define BANDS_MAX 12
struct Band {
  int row0;                          /* rows [row0, row1), both even */
  int row1;
  int forward;                       /* the forward component its rays share, 16.16 */
  int cols;                          /* columns of the fan it uses, a multiple of 8 */
  unsigned depth_scale;              /* forward << 15: forward distance = high word of (d << 1) * this */
  int spare[3];
};

/* A piece of work: eight columns of a band's fan, and the rows of them that the
 * picture needs. Pieces do not overlap, so any process can draw any. */
#define ITEMS_MAX 720
struct Item {
  unsigned char band;
  unsigned char chunk;
  unsigned char row0;
  unsigned char row1;
};

/* Everything about a picture that depends on the height of the eye and the tilt
 * alone. The game makes one ready while the last picture is still being drawn from
 * the other. */
struct View {
  /* For walls: tau[r] is the height that the ray of row r gains per unit of
   * distance, << TAU_SHIFT, negative going down. Rows are grouped into segments
   * [seg_top[r], seg_bot[r]] within which the slope changes evenly from row to
   * row, by tau_step[bottom row]. */
  int tau[VIEW_H];
  int tau_step[VIEW_H];
  unsigned char seg_bot[VIEW_H];
  unsigned char seg_top[VIEW_H];
  int eye_y;
  int pitch;
  int built;
  int split;                         /* rows from here on descend */
  int cos_pitch;                     /* 2.14 */
  int sin_pitch;
  int band_count;
  int item_count;
  struct Band band[BANDS_MAX];
  struct Item item[ITEMS_MAX];
  unsigned warp_start[VIEW_H];       /* pixel x of row r shows column (start + x * step) >> 16 of the fan */
  unsigned warp_step[VIEW_H];
  unsigned char row_band[VIEW_H];
  unsigned char sky_step[VIEW_H];    /* how far up the sky's gradient a row is */
  unsigned short sky[944];           /* VIEW_H * 4: what stands behind everything, four pixels a row */
  unsigned ray[RAY_TABLE_WORDS];
  int sea;                           /* the height of the sea that goes on beyond the world, or 0 */
  int sky_only;                      /* 1: no far land in this picture (far.h) */
  unsigned short haze[VIEW_H];       /* else the colours of its nearest layer, by row, */
  unsigned short haze_too[VIEW_H];   /* for every second pixel these, */
  unsigned short ridge[16];          /* and of the two behind it: RIDGE_STEPS each, paler */
                                     /* from the top of a ridge down */
};
#define RIDGE_STEPS 8
#define TAU_SHIFT 29                 /* a slope times d << 3 is then a 16.16 height in the high word */
extern struct View* g_view;

struct Camera {
  int x;
  int y;
  int z;
  int yaw;                           /* 0 looks along +x, a quarter turn along +z */
  int pitch;                         /* up is positive */
};

/* ---- shading ----
 *
 * A pixel is g_shade[(((mix * HUES + hue) * SHADE_LEVELS) + level) * 256 + texel].
 * `mix` says how much of the light is the player's own lamp, in thirds: 0 none of
 * it, 3 all. Brightness is reckoned in 0..255 and brought to one of 32 levels with
 * a threshold that changes from pixel to pixel, so that four bits a channel do not
 * show as steps. Texel 0 is a hole: its pixel is SKY_BIT, for whoever draws a picture
 * with holes to leave out; no picture of a solid block has it. */
#define HUES 16
#define MIXES 4
#define SHADE_LEVELS 32
#define SHADE_SLOTS 64               /* HUES * MIXES */
#define SHADE_BYTES 1048576
/* There are two of both tables, [0] for air and [1] for an eye under water, and slots
 * 64 to 127 are those of the second. The renderer points g_shade and g_fog to the ones
 * that are in use, in every process for itself. */
extern unsigned short* g_shades[2];
extern unsigned short* g_fogs[2];
extern unsigned short* g_shade;
extern unsigned short* g_fog;        /* [level * 4096 + colour] -> colour, FOG_LEVELS levels */
extern unsigned short* g_sky_pix;    /* View.sky of the view in use, in every process for itself */

/* From textures.dat (tools/gen_textures.py says what is in it). */
extern unsigned short g_palette[256];
extern unsigned char g_kind[256];    /* 0 an ordinary colour, 1 shines, 2 + h shines with crystal hue h */
extern unsigned char* g_textures;    /* 256 texels a tile, column by column */
extern unsigned char* g_tile_mean;   /* the palette entry nearest to a tile's mean colour */
extern unsigned char* g_tile_shine;  /* one that shines, for a tile that does, else 0 */
extern int g_tiles;                  /* how many tiles there are */
/* The pictures of a set of blocks: 0, or -1. */
int textures_load(int set, char* path);

/* The light of a world as the renderer needs it. The game writes it; the renderer
 * takes a copy with every picture. */
struct Lighting {
  int sun_hue;
  int lamp_scale;                    /* the player's lamp: quarter blocks of `lamp` per 256ths of a block */
  int water_time;                    /* moves the water, 60 to the second */
  int awake[4];                      /* how far each region is awake, 0..256: for light_day */
  int crystal[8];                    /* the same for the crystals of each hue (green blue white
                                        yellow violet red opal black): for tables_shade */
  int hue[48];                       /* the hues of light, red green blue, 256 for full: the same */
  int sources;                       /* places in use in light.c's list of sources */
  int under;                         /* 1: the eye is under water */
  int view_dist;                     /* see AIR_VIEW_DIST */
  int tex_dist;
  int fog_shift;
  int curves;                        /* counted up whenever `sun` or `glow` change */
  unsigned char sun[16];             /* sun in the air -> brightness at full day */
  unsigned char glow[64];            /* glow at a corner -> brightness */
  unsigned char open[16];            /* [face * 4 + how open the corner] -> what of the light is left */
  unsigned char lamp[256];           /* distance -> brightness of the player's lamp, 0 from some place on */
};
extern struct Lighting* g_lighting;
#define FACE_TOP 0
#define FACE_X 1                     /* crossed by going along x */
#define FACE_Z 2
#define FACE_BOTTOM 3

/* ---- world.c ---- */
/* Find memory for the world. 0, or -1. */
int world_init(void);
/* The set of blocks is another one: what is worked out from it. */
void world_blocks(void);
/* The block at a place: beyond the world's sides and under it rind, over it air. */
int world_get(int x, int y, int z);
/* Put a block there and bring the column's march word and runs up to date. Light
 * is not (light_change). */
void world_put(int x, int y, int z, int type);
/* March word and runs of a column from its blocks; the same by its number. */
void world_column(int x, int z);
void world_cell(int cell);
/* Let the window begin at this place of the world: the tables of cells, in this process. */
void world_place(int X, int Z);
/* All 64 tiles are there and none moves, as in the story. */
void world_whole(void);
/* The borders of all tiles from what is there. */
void world_borders(void);
/* All columns of the rows [from, to) of a tile, a multiple of TILE_FOUND_ROWS. What
 * world_rows looks for is noted in a list for each part of the tile: cx | cz << 8 | y << 16. */
#define TILE_FOUND_ROWS 5
#define TILE_FOUND_PARTS 6
#define TILE_FOUND_MAX 640
#define TILE_FOUND(slot, part) (g_found + ((slot) * TILE_FOUND_PARTS + (part)) * TILE_FOUND_MAX)
void world_tile_rows(int slot, int from, int to);
/* The same for all columns of rows [z0, z1) of a world that comes up, both multiples of
 * FOUND_ROWS. The blocks that shine, belong to a circuit or do something by themselves
 * (seeds, embers, springs) are noted on the way, x | z << 8 | y << 16, in the order z, x,
 * y, so that light and simulation need not look for them; every FOUND_ROWS rows have a
 * list of their own. */
#define FOUND_ROWS 8
#define FOUND_PIECES 30              /* WORLD_W / FOUND_ROWS */
#define FOUND_MAX 8192               /* in one list; more are left out */
extern int* g_found;                 /* [piece * FOUND_MAX + n] */
extern int* g_found_count;
void world_rows(int z0, int z1);
/* Whoever goes through all blocks takes four at a time and keeps those of which nothing is
 * to be known but what has been seen before in a small table: the place of a word in it. */
#define FOURS 64
#define FOUR_HASH(blocks) ((blocks) * 2654435761u >> 26)
/* Read a world file (worldkit/canvas.py writes it): blocks and regions. 0, or -1. */
int world_read(char* path);
extern unsigned char* g_region;      /* [z * WORLD_W + x] */
/* What the file says stands where. */
struct Mark {
  unsigned short kind;               /* MARK_* (worlds.h) */
  unsigned short name;
  int x;
  int y;
  int z;
  unsigned short yaw;
  unsigned short flags;
  unsigned short p[6];
  int spare[2];
};
#define MARKS_MAX 1024
extern struct Mark g_marks[MARKS_MAX];
extern int g_mark_count;

/* ---- light.c ---- */
int light_init(void);
/* All light of a world that has been read. light_begin comes after world_rows: from then on
 * changes of blocks and light_add only change the list of what shines, and light_world works
 * everything out from that, the crew doing the pieces of each step at the same time. */
void light_begin(void);
void light_world(void);
#define LIGHT_STEPS 12
int light_pieces(int step);
void light_piece(int step, int piece);
/* A block has changed from `before` to what it is now: light around it. A part of that
 * is only noted and done by light_work, a box with each call, by any process, but by
 * one at a time; light_waiting says how many there are. */
void light_change(int x, int y, int z, int before);
int light_waiting(void);
/* Lighting.glow has changed: the floors, ceilings and far sides of the columns around one
 * once more. One row of so many is done at a time, and `turn` says which. */
void light_near(int x, int z, int reach, int every, int turn);
/* How far from its source a light is that has the strength VERT_GLOW, in 32nds of its reach. */
int light_way(int glow);
void light_work(void);
/* Many blocks have changed in a box. */
void light_box(int x0, int y0, int z0, int x1, int y1, int z1);
/* Something that shines without being a block: a lamp post. */
void light_add(int x, int y, int z, int reach, int hue);
void light_remove(int x, int y, int z);
/* The nearest block of a kind that gives light within `reach` blocks: 1, and its place
 * in out[0..2]. */
int light_nearest(int type, int x, int y, int z, int reach, int* out);
/* Work out g_day from Lighting.awake for rows [z0, z1); then g_face. */
void light_day(int z0, int z1);
void light_faces(int z0, int z1);
void light_face(int x, int z);
/* Refresh distant samples that use the changing crystal palette. */
void light_crystals(void);

/* ---- tables.c ---- */
int tables_init(void);
/* The view for an eye at that height (16.16) and that tilt, built in the buffer
 * that g_view does not point to. */
struct View* tables_view(int eye_y, int pitch);
/* Work out the slots [from, to) of g_shade from Lighting.hue and Lighting.crystal, for
 * all 256 colours, or when `how` is odd only for those that shine. The rest of `how`, 0..8,
 * is how much the darkest steps of light are lifted. */
void tables_shade(int from, int to, int how);
/* What far things fade into, 0xRRGGBB, at the bottom, level with the eye and at the
 * top of the sky, and under water. tables_fog does levels [from, to); those from
 * FOG_LEVELS on are those under water. */
void tables_air(int below, int level, int above, int water);
/* From the edge of the world to the horizon there is sea: the height of its surface in
 * blocks, and its colour close by, 0xRRGGBB. A height of 0 takes it away. */
void tables_sea(int height, int colour);
/* The sky just over the horizon has a colour of its own, 0xRRGGBB, paler than what far things
 * fade into, so that far land stands out against it (far.h). -1: it has not. */
void tables_glow(int colour);
void tables_fog(int from, int to);
/* After how many eighths of a fog level there is nothing but air, and how many blocks away: 11
 * levels in the story; in the sandbox the last that one sees is all but the colour of what lies
 * beyond. */
void tables_fog_full(int eighths, int blocks);
#define STORY_FOG_FULL 88
#define SAND_FOG_LESS 33             /* in the sandbox: so many eighths less than blocks one sees */
void tables_sky(struct View* v);

/* ---- render.c, gfx.s ---- */
extern unsigned short* g_fan;
/* For each pixel of the fan the distance along its ray, in 1/64 of the band's unit. */
extern unsigned short* g_depth;
#define DEPTH_SHIFT 10
#define DEPTH_FAR 0xFFFF
int render_init(void);
/* The set of blocks is another one. */
void render_blocks(void);
/* Begin a picture seen by a camera, with g_view the view for its height and tilt.
 * Every process that draws calls it. */
void render_begin(struct Camera* cam);
void render_item(int item);
/* Rows [row0, row1) of the finished picture into `out`, the whole picture's
 * buffer: the fan, stretched, and the sky where it is unfilled. */
void render_present(unsigned short* out, int row0, int row1);
/* 1: draw without gfx.s. 2: every face in a colour of its own, for tests. */
extern int g_render_plain;

/* Distance sharing only. Each worker copies the frame's setting here
 * before render_begin. Zero is the usual stationary picture, including
 * host views. Face diagnostics trace every ray regardless of the step. */
#define DETAIL_STEPS 4
extern int g_render_step;

#endif
