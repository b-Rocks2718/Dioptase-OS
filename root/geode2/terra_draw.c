/* What trees, rocks and ruins are drawn with: lumps, lines, discs and stems on a canvas
 * (terra_in.h). A canvas is a tile of the world, or a small box of its own for a tree that
 * grows while one plays. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define BOX_WIDE 28
#define BOX_HALF 14
#define BOX_COLUMNS 784
#define BOX_HIGH 32
#define BOX_SHIFT 5
#define BOX_BYTES 25088
static unsigned char box[BOX_BYTES];

static unsigned char* canvas;
static int canvas_x;                 /* the place of its first column */
static int canvas_z;
static int canvas_wide;
static int canvas_row;               /* columns from one row to the next */
static int canvas_shift;             /* a column is 1 << this high */
static int canvas_high;
static int in_box;
static unsigned rolls;
/* The square root of n 64ths, 256ths of 1. */
static unsigned char root[65];

void draw_on_tile(int tx, int tz){
  canvas = win_column(tx, tz, 0, 0);
  canvas_x = tx * TILE_CELLS;
  canvas_z = tz * TILE_CELLS;
  canvas_wide = TILE_CELLS;
  canvas_row = TILE_STRIDE;          /* the columns of a tile lie so (geo.h) */
  canvas_shift = COLUMN_SHIFT;
  canvas_high = WORLD_H - 1;
  in_box = 0;
}

void draw_on_box(void){
  for (int i = 0; i < BOX_BYTES / 4; ++i) ((unsigned*)box)[i] = 0;
  canvas = box;
  canvas_x = -BOX_HALF;
  canvas_z = -BOX_HALF;
  canvas_wide = BOX_WIDE;
  canvas_row = BOX_WIDE;
  canvas_shift = BOX_SHIFT;
  canvas_high = BOX_HIGH;
  in_box = 1;
}

int draw_list(int* out, int most){
  int n = 0;
  for (int y = 0; y < BOX_HIGH; ++y) for (int i = 0; i < BOX_COLUMNS; ++i){
    int type = box[(i << BOX_SHIFT) + y];
    if (type && n < most) out[n++] = (i % BOX_WIDE - BOX_HALF + 32) | (i / BOX_WIDE - BOX_HALF + 32) << 6 | y << 12 | type << 20;
  }
  return n;
}

int draws_near(int X, int Z, int reach){
  return X + reach >= canvas_x && Z + reach >= canvas_z && X - reach < canvas_x + canvas_wide && Z - reach < canvas_z + canvas_wide;
}

static int level = -1;
void draw_level(int y){ level = y; }
int ground_at(int X, int Z){ return in_box ? 0 : level >= 0 ? level : map_height(X, Z); }

int wet_at(int X, int Z){
  if (in_box || level >= 0) return 0;
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  int at = (X & 7) + (Z & 7) * 8;
  return q->high[at] < sea_top || q->what[at] == ON_PADDY || q->what[at] == ON_LAVA;
}

unsigned char* draw_column(int X, int Z){
  int x = X - canvas_x;
  int z = Z - canvas_z;
  if (x < 0 || z < 0 || x >= canvas_wide || z >= canvas_wide) return 0;
  return canvas + ((x + z * canvas_row) << canvas_shift);
}

/* May leaves take the place of this? Air, and what only stands about. */
#define ROOM(type) ((type) == BLOCK_AIR || (type) >= BLOCK_FLOWERS && (type) <= BLOCK_TOADSTOOL || (type) == BLOCK_FERN)
/* And wood that of this? */
#define GIVES_WAY(type) (ROOM(type) || (g_blocks[type].flags & BF_CLIMB))

void draw_leaf(int X, int y, int Z, int type){
  unsigned char* col = draw_column(X, Z);
  if (col && y >= 0 && y < canvas_high && ROOM(col[y])) col[y] = (unsigned char)type;
}

void draw_wood(int X, int y, int Z, int type){
  unsigned char* col = draw_column(X, Z);
  if (col && y >= 0 && y < canvas_high && GIVES_WAY(col[y])) col[y] = (unsigned char)type;
}

void draw_set(int X, int y, int Z, int type){
  unsigned char* col = draw_column(X, Z);
  if (col && y > 1 && y < canvas_high) col[y] = (unsigned char)type;
}

/* The rocks that ore can be in. */
static int is_rock(int type){
  return type == BLOCK_STONE || type == BLOCK_DEEPSTONE || type >= BLOCK_SANDSTONE && type <= BLOCK_DRIPSTONE || type == BLOCK_CLIFF || type == BLOCK_SLATE ||
         type == BLOCK_MUDSTONE || type == BLOCK_MOSSROCK || type == BLOCK_CHALK || type == BLOCK_BASALT || type == BLOCK_VIOLETROCK || type == BLOCK_TIDESTONE || type == BLOCK_GRAVEL || type == BLOCK_CLOUDSTONE ||
         type == BLOCK_HOLLOWROCK || type == BLOCK_BELLSTONE || type == BLOCK_BLUE_ICE;
}

void draw_ore(int X, int y, int Z, int type){
  unsigned char* col = draw_column(X, Z);
  if (col && y > 1 && y < canvas_high && is_rock(col[y])) col[y] = (unsigned char)type;
}

void draw_run(int X, int Z, int y0, int y1, int type){
  unsigned char* col = draw_column(X, Z);
  if (!col) return;
  if (y0 < 0) y0 = 0;
  if (y1 > canvas_high) y1 = canvas_high;
  for (int y = y0; y < y1; ++y) if (ROOM(col[y])) col[y] = (unsigned char)type;
}

void draw_clump(int X, int y, int Z, int r, int up, int down, int type){
  if (!draws_near(X, Z, r)) return;
  if (!root[64]) for (int i = 1; i <= 64; ++i) root[i] = (unsigned char)fx_min(fx_isqrt((unsigned)(i * 1024)), 255);
  int most = r * r + r;
  int per = 16384 / most;
  int x0 = fx_max(X - r, canvas_x);
  int x1 = fx_min(X + r, canvas_x + canvas_wide - 1);
  int z0 = fx_max(Z - r, canvas_z);
  int z1 = fx_min(Z + r, canvas_z + canvas_wide - 1);
  for (int z = z0; z <= z1; ++z) for (int x = x0; x <= x1; ++x){
    int dx = x - X;
    int dz = z - Z;
    int rest = most - dx * dx - dz * dz;
    if (rest < 0) continue;
    int rough = (x * 5 + z * 11 + y * 3 + (x * z)) & 7;
    if (rest < r && rough < 4) continue;
    int s = root[rest * per >> 8];
    int top = (up * s + 128) >> 8;
    int low = (down * s + 128) >> 8;
    if (rough == 7) low += 1;
    draw_run(x, z, y - low, y + top + 1, type);
  }
}

void draw_limb(int X, int y, int Z, int to_X, int to_y, int to_Z, int type){
  int dx = to_X - X;
  int dy = to_y - y;
  int dz = to_Z - Z;
  int n = fx_max(fx_max(fx_abs(dx), fx_abs(dy)), fx_max(fx_abs(dz), 1));
  for (int i = 0; i <= n; ++i)
    draw_wood(X + (dx * i * 2 + (dx < 0 ? -n : n)) / (n * 2), y + (dy * i * 2 + (dy < 0 ? -n : n)) / (n * 2), Z + (dz * i * 2 + (dz < 0 ? -n : n)) / (n * 2), type);
}

void draw_disc(int X, int y, int Z, int r, int type){
  int most = r * r + (r >> 1) + 1;
  if (!draws_near(X, Z, r)) return;
  for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x) if (x * x + z * z <= most) draw_leaf(X + x, y, Z + z, type);
}

void draw_trunk(int X, int y, int Z, int high, int wide, int type){
  for (int z = 0; z < wide; ++z) for (int x = 0; x < wide; ++x){
    if (!draws_near(X + x, Z + z, 0)) continue;
    for (int k = fx_min(ground_at(X + x, Z + z), y); k < y + high; ++k) draw_wood(X + x, k, Z + z, type);
  }
}

void roll_from(unsigned dice){ rolls = dice | 1; }
int roll(int n){ return fx_random(&rolls, n); }
