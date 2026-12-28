/* What lies over the picture of the world: sparks and halos, which things in the world
 * may hide, and flat pictures, letters and shades, which nothing hides. All of it is
 * drawn by rows of the picture, so that every process can take some. */
#include "geo.h"
#include "plat.h"
#include "assets.h"
#include "frame.h"
#include "held.h"
#include "sand_blocks.h"
#include "s_icons.h"
#include "s_held.h"

/* Blocks as small cubes, for the belt: CUBE_W x CUBE_H pixels each, SKY_BIT where
 * there is none. */
#define CUBE_W 14
#define CUBE_H 16
#define CUBE_WORDS 224               /* pixels of one */
static unsigned short* cubes;        /* those of the story, then those of the sandbox */
#define CUBES 452                    /* BLOCK_COUNT and 256 */
#define SAND_CUBES 196               /* BLOCK_COUNT: where the latter begin */

/* Pictures that are made while one plays: the map, small views of the saved worlds. */
unsigned short* g_canvas;
static unsigned short* kept;         /* the world behind a page (STILL_KEEP) */

/* Where a spot is on the screen in this picture. */
struct Placed {
  int left;                          /* pixels [left, right) of rows [top, bottom) */
  int right;
  int top;
  int bottom;
  int forward;                       /* how far before the camera, 16.16 */
  int colour;
  int glow;
  int over;
  int x2;                            /* twice the middle, in pixels */
  int y2;
  int shrink;                        /* from the square of twice the distance to it, to 0..63, << 16 */
};
static struct Placed* placed;
static int placed_count;
/* How bright a halo is by the square of the distance from its middle, 0..63: eighths. */
static unsigned char halo[64];

/* A block's colour at a texel of a face, with a share of light in sixteenths. What shines
 * by itself beside it, though a pixel of the cube is wider than a texel, is not lost: by
 * that one tells a bell from another. */
static int cube_texel(int block, int face, int u, int v, int light){
  struct Block* b = &g_blocks[block];
  unsigned char* tile = g_textures + b->tile[face] * 256;
  int texel = tile[(u & 15) * 16 + (v & 15)];
  if (texel == 0 && (b->flags & BF_CLEAR)){
    if (b->flags & BF_CUT || !tile[0]) return SKY_BIT;
    /* Glass: a breath of the colour of its frame. */
    texel = tile[0];
    light = light * 7 >> 4;
  }
  for (int k = 1; k < 6 && !g_kind[texel]; ++k){
    int near = tile[fx_min(u + k % 3, 15) * 16 + fx_min(v + k / 3, 15)];
    if (!g_kind[near]) continue;
    texel = near;
    light = 17;
  }
  int c = g_palette[texel];
  int r = (c & 15) * light + 8 >> 4;
  int g = ((c >> 4) & 15) * light + 8 >> 4;
  int l = ((c >> 8) & 15) * light + 8 >> 4;
  return fx_min(r, 15) | fx_min(g, 15) << 4 | fx_min(l, 15) << 8;
}

/* Draw the cube of a block, seen over an edge from above: a rhombus of 14 x 7 for the
 * top, two sides below it. */
static void make_cube(int block, int place){
  unsigned short* to = cubes + place * CUBE_WORDS;
  for (int y = 0; y < CUBE_H; ++y){
    for (int x = 0; x < CUBE_W; ++x){
      int right = x >= 7;
      int in = right ? 13 - x : x;               /* 0 at the outer edge, 6 at the middle */
      int edge = 3 - (in >> 1);                  /* the upper outline of the top */
      int hem = 4 + (in >> 1);                   /* where the side begins */
      int pixel = SKY_BIT;
      if (y >= edge && y < hem){
        /* Along the two axes of the top: down to the right, down to the left. */
        int a = (x + (y - 3) * 2) * 16 / 14;
        int b = (13 - x + (y - 3) * 2) * 16 / 14;
        pixel = cube_texel(block, 0, fx_clamp(a, 0, 15), fx_clamp(b, 0, 15), 17);
      } else if (y >= hem && y < hem + 8 + (in == 6 ? 1 : 0)){
        int u = right ? (x - 7) * 16 / 7 : x * 16 / 7;
        pixel = cube_texel(block, 1, u, (y - hem) * 2, right ? 9 : 13);
      }
      *to++ = (unsigned short)pixel;
    }
  }
}

int overlay_init(void){
  int set = g_block_set;
  cubes = (unsigned short*)plat_shared_pages(CUBES * CUBE_WORDS * 2);
  g_canvas = (unsigned short*)plat_shared_pages(CANVAS_PIXELS * 2);
  kept = (unsigned short*)plat_shared_pages(VIEW_W * VIEW_H * 2);
  placed = (struct Placed*)plat_alloc(SPOTS_MAX * sizeof(struct Placed));
  if (!cubes || !placed || !g_canvas || !kept) return -1;
  for (int i = 0; i < BLOCK_COUNT; ++i) make_cube(i, i);
  if (blocks_there(SET_SAND)){
    blocks_use(SET_SAND);
    for (int i = 0; i < 256; ++i) make_cube(i, SAND_CUBES + i);
    blocks_use(set);
  }
  for (int i = 0; i < 64; ++i) halo[i] = (unsigned char)((63 - i) * (63 - i) * 9 / 3969);
  return 0;
}

/* ---- spots ---- */

/* a + b in each channel, held at the full 15. */
static int add_light(int a, int b){
  int rb = (a & 0xF0F) + (b & 0xF0F);
  int g = (a & 0x0F0) + (b & 0x0F0);
  int over = rb & 0x1010;
  rb = (rb | (over - (over >> 4))) & 0xF0F;
  over = g & 0x100;
  g = (g | (over - (over >> 4))) & 0x0F0;
  return rb | g;
}

/* A colour times eighths, 0 to 8. */
static int part_of(int colour, int eighths){
  int rb = (colour & 0xF0F) * eighths >> 3 & 0xF0F;
  int g = (colour & 0x0F0) * eighths >> 3 & 0x0F0;
  return rb | g;
}

/* The rows [row0, row1) of one spot, where nothing is in front of it. */
static void spot_rows(struct Placed* p, unsigned short* pic, int row0, int row1){
  row0 = fx_max(row0, p->top);
  row1 = fx_min(row1, p->bottom);
  for (int r = row0; r < row1; ++r){
    int forward = g_view->band[g_view->row_band[r]].forward;
    int depth = fx_min(fx_div(p->forward, forward) >> DEPTH_SHIFT, DEPTH_FAR - 1);
    unsigned step = g_view->warp_step[r];
    unsigned at = g_view->warp_start[r] + step * (unsigned)p->left;
    unsigned short* to = pic + r * VIEW_W + p->left;
    int dy = 2 * r + 1 - p->y2;
    for (int x = p->left; x < p->right; ++x){
      if (p->over == 1 || g_depth[FAN_AT(at >> FIX_SHIFT, r)] >= depth){
        if (p->glow == 0) *to = (unsigned short)p->colour;
        else if (p->over == SPOT_STREAK) *to = (unsigned short)add_light(*to, part_of(p->colour, p->glow));
        else {
          int dx = 2 * x + 1 - p->x2;
          int far = (int)((unsigned)((dx * dx + dy * dy) * p->shrink) >> FIX_SHIFT);
          if (far < 64) *to = (unsigned short)add_light(*to, part_of(p->colour, halo[far] * p->glow >> 3));
        }
      }
      to += 1;
      at += step;
    }
  }
}

/* The pixel of a thing's small picture at (u, v) of 16 x 16, or SKY_BIT. */
static int thing_pixel(int item, int u, int v){
  if (item < 256 && !(g_blocks[item].flags & BF_SHAPE)) return u < 1 || u > CUBE_W ? SKY_BIT : cubes[(SAND_CUBES + item) * CUBE_WORDS + v * CUBE_W + u - 1];
  if (!g_sand_icons) return SKY_BIT;
  unsigned* icon = g_sand_icons + 2 + (item < 256 ? item - FIXTURE_FIRST + SICON_FIXTURES : item - 256 + SICON_ITEMS) * 3;
  int k = ((unsigned char*)g_sand_icons + icon[1])[v * (int)(icon[0] & 0xFFFF) + u];
  return k ? g_palette[k] : SKY_BIT;
}

/* The rows [row0, row1) of a thing that lies or flies about in the world. */
static void thing_rows(struct Placed* p, unsigned short* pic, int row0, int row1){
  int wide = fx_max(p->shrink, 1);                                      /* of all of it, in pixels */
  int x0 = (p->x2 - wide) >> 1;
  int y0 = (p->y2 - wide) >> 1;
  int part = (16 << FIX_SHIFT) / wide;
  row0 = fx_max(row0, p->top);
  row1 = fx_min(row1, p->bottom);
  for (int r = row0; r < row1; ++r){
    int depth = fx_min(fx_div(p->forward, g_view->band[g_view->row_band[r]].forward) >> DEPTH_SHIFT, DEPTH_FAR - 1);
    unsigned step = g_view->warp_step[r];
    unsigned at = g_view->warp_start[r] + step * (unsigned)p->left;
    int v = fx_clamp((r - y0) * part >> FIX_SHIFT, 0, 15);
    for (int x = p->left; x < p->right; ++x, at += step){
      if (g_depth[FAN_AT(at >> FIX_SHIFT, r)] < depth) continue;
      int pixel = thing_pixel(p->colour, fx_clamp((x - x0) * part >> FIX_SHIFT, 0, 15), v);
      if (pixel != SKY_BIT) pic[r * VIEW_W + x] = (unsigned short)part_of(pixel, p->glow);
    }
  }
}

/* ---- the block that is aimed at ---- */

/* The ends of the edges to draw in this picture, x and y of each. */
static int edges[36];
static int edge_thick[9];            /* does it belong to the side where a block would be put? */
static int edge_count;

/* Where a corner of a block is on the screen; 0 if it is too near. */
static int corner_on_screen(struct Frame* f, int x, int y, int z, int* out){
  int fx = fx_cos(f->cam.yaw);
  int fz = fx_sin(f->cam.yaw);
  int dx = (x << FIX_SHIFT) - f->cam.x;
  int dz = (z << FIX_SHIFT) - f->cam.z;
  int up = (y << FIX_SHIFT) - f->cam.y;
  int forward = FXMUL(dx, fx) + FXMUL(dz, fz);
  int right = FXMUL(dz, fx) - FXMUL(dx, fz);
  int cos_pitch = g_view->cos_pitch << SIN_TO_FIX;
  int sin_pitch = g_view->sin_pitch << SIN_TO_FIX;
  int depth = FXMUL(forward, cos_pitch) + FXMUL(up, sin_pitch);
  if (depth < FIX_ONE / 6) return 0;
  int height = FXMUL(up, cos_pitch) - FXMUL(forward, sin_pitch);
  out[0] = VIEW_W / 2 + (FXMUL(fx_div(right, depth), FOCAL << 4) >> 4);
  out[1] = VIEW_H / 2 - (FXMUL(fx_div(height, depth), FOCAL << 4) >> 4);
  return 1;
}

/* Work out the edges of the sides of a block that look to the eye. */
static void find_edges(struct Frame* f){
  edge_count = 0;
  if (!f->box) return;
  int low[3];
  int eye[3];
  low[0] = f->box_x;
  low[1] = f->box_y;
  low[2] = f->box_z;
  eye[0] = f->cam.x;
  eye[1] = f->cam.y;
  eye[2] = f->cam.z;
  for (int axis = 0; axis < 3; ++axis){
    for (int side = 0; side < 2; ++side){
      int plane = (low[axis] + side) << FIX_SHIFT;
      if (side ? eye[axis] <= plane : eye[axis] >= plane) continue;
      /* Directions go +x, -x, +z, -z, up, down. */
      int thick = f->box - 2 == (axis == 1 ? 5 - side : axis + 1 - side);
      /* The four corners of this side, going round. */
      int points[8];
      int seen = 1;
      for (int k = 0; k < 4; ++k){
        int c[3];
        int u = (axis + 1) % 3;
        int v = (axis + 2) % 3;
        c[axis] = low[axis] + side;
        c[u] = low[u] + (k == 1 || k == 2);
        c[v] = low[v] + (k >= 2);
        seen &= corner_on_screen(f, c[0], c[1], c[2], &points[k * 2]);
      }
      for (int k = 0; k < 4 && seen && edge_count < 9; ++k){
        int next = (k + 1) & 3;
        int* e = &edges[edge_count * 4];
        int same = 0;
        for (int i = 0; i < edge_count && !same; ++i){
          int* o = &edges[i * 4];
          same = (o[0] == points[next * 2] && o[1] == points[next * 2 + 1] && o[2] == points[k * 2] && o[3] == points[k * 2 + 1]) ||
                 (o[2] == points[next * 2] && o[3] == points[next * 2 + 1] && o[0] == points[k * 2] && o[1] == points[k * 2 + 1]);
          if (same) edge_thick[i] |= thick;
        }
        if (same) continue;
        edge_thick[edge_count] = thick;
        e[0] = points[k * 2];
        e[1] = points[k * 2 + 1];
        e[2] = points[next * 2];
        e[3] = points[next * 2 + 1];
        edge_count += 1;
      }
    }
  }
}

/* The part of the edges in rows [row0, row1): the picture is darker there. */
static void edge_rows(unsigned short* pic, int row0, int row1){
  for (int i = 0; i < edge_count; ++i){
    int* e = &edges[i * 4];
    int dx = e[2] - e[0];
    int dy = e[3] - e[1];
    int steps = fx_max(fx_max(fx_abs(dx), fx_abs(dy)), 1);
    if (steps > 700 || fx_max(e[1], e[3]) < row0 || fx_min(e[1], e[3]) >= row1) continue;
    int sx = (dx << FIX_SHIFT) / steps;
    int sy = (dy << FIX_SHIFT) / steps;
    int x = (e[0] << FIX_SHIFT) + FIX_HALF;
    int y = (e[1] << FIX_SHIFT) + FIX_HALF;
    /* A thick one is drawn a second time beside itself. */
    for (int again = edge_thick[i]; again >= 0; --again){
      int left = steps;
      for (int t = 0; t < left; ++t){
        int px = (x + sx * t >> FIX_SHIFT) + (again && fx_abs(dy) > fx_abs(dx));
        int py = (y + sy * t >> FIX_SHIFT) + (again && fx_abs(dy) <= fx_abs(dx));
        if (px < 0 || px >= VIEW_W || py < row0 || py >= row1) continue;
        unsigned short* at = pic + py * VIEW_W + px;
        int c = *at;
        /* Light lines in the dark, dark ones in the light. */
        *at = (unsigned short)((c & 0x888) ? part_of(c, 3) : add_light(c, 0x332));
      }
    }
  }
}

void overlay_begin(struct Frame* f){
  int fx = fx_cos(f->cam.yaw);
  int fz = fx_sin(f->cam.yaw);
  int cos_pitch = g_view->cos_pitch << SIN_TO_FIX;
  int sin_pitch = g_view->sin_pitch << SIN_TO_FIX;
  placed_count = 0;
  find_edges(f);
  for (int i = 0; i < f->spots; ++i){
    struct Spot* s = &f->spot[i];
    struct Placed* p = &placed[placed_count];
    int dx = s->x - f->cam.x;
    int dz = s->z - f->cam.z;
    int up = s->y - f->cam.y;
    int forward = FXMUL(dx, fx) + FXMUL(dz, fz);
    int right = FXMUL(dz, fx) - FXMUL(dx, fz);
    int depth = FXMUL(forward, cos_pitch) + FXMUL(up, sin_pitch);
    if (depth < FIX_ONE / 5 || forward < FIX_ONE / 8 || fx_abs(right) > depth + FIX_ONE * 4) continue;
    int height = FXMUL(up, cos_pitch) - FXMUL(forward, sin_pitch);
    int scale = fx_div(FOCAL << 8, depth);                 /* pixels to the block, 24.8 at 16.16 */
    int x2 = VIEW_W + (FXMUL(right, scale) >> 7);
    int y2 = VIEW_H - (FXMUL(height, scale) >> 7);
    int size2 = fx_max(FXMUL((int)s->size << 12, scale) >> 7, 2);    /* twice the width, in pixels */
    if (size2 > 400) size2 = 400;
    p->left = fx_max((x2 - (size2 >> 1) + 1) >> 1, 0);
    p->right = fx_min((x2 + (size2 >> 1) + 1) >> 1, VIEW_W);
    p->top = fx_max((y2 - (size2 >> 1) + 1) >> 1, 0);
    p->bottom = fx_min((y2 + (size2 >> 1) + 1) >> 1, VIEW_H);
    if (s->over == SPOT_STREAK){
      p->left = fx_clamp(x2 >> 1, 0, VIEW_W - 1);
      p->right = p->left + 1;
    }
    if (p->left >= p->right || p->top >= p->bottom) continue;
    p->forward = forward;
    p->colour = s->colour;
    p->glow = fx_min(s->glow, 8);                          /* eighths */
    p->over = s->over;
    p->x2 = x2;
    p->y2 = y2;
    int reach = size2 >> 1;
    p->shrink = s->over == SPOT_THING ? reach : (64 << FIX_SHIFT) / (reach * reach + 1);
    placed_count += 1;
  }
}

/* ---- flat things ---- */

/* Between two pixels: fade 0 gives a, 8 gives b. */
static int fade_to(int a, int b, int fade){
  return part_of(a, 8 - fade) + part_of(b, fade);
}

/* Rows [row0, row1) of a picture out of a file of icons, its corner at (x0, y0). `colour`
 * SKY_BIT: in its own colours; else all of it in that one. */
static void lay_icon(unsigned* all, int which, int x0, int y0, int fade, int colour, unsigned short* pic, int row0, int row1){
  if (!all) return;
  unsigned* icon = all + 2 + which * 3;
  int w = (int)(icon[0] & 0xFFFF);
  int h = (int)(icon[0] >> 16);
  unsigned char* pixels = (unsigned char*)all + icon[1];
  x0 -= (int)(icon[2] & 0xFFFF);
  y0 -= (int)(icon[2] >> 16);
  int from = fx_max(x0, 0);
  int to = fx_min(x0 + w, VIEW_W);
  row0 = fx_max(row0, y0);
  row1 = fx_min(row1, y0 + h);
  for (int r = row0; r < row1; ++r){
    unsigned short* at = pic + r * VIEW_W + from;
    unsigned char* line = pixels + (r - y0) * w + from - x0;
    for (int n = to - from; n > 0; --n, ++at){
      int k = *line++;
      if (k == 0) continue;
      int c = colour == SKY_BIT ? g_palette[k] : colour;
      *at = (unsigned short)(fade ? fade_to(c, *at, fade) : c);
    }
  }
}

/* The same for a rectangle of pixels as they are, or all in one colour if that is not 0; what
 * has SKY_BIT is left out. */
static void lay_pixels(unsigned short* from, int w, int h, int x0, int y0, int fade, int colour, unsigned short* pic, int row0, int row1){
  int left = fx_max(-x0, 0);
  int right = fx_min(w, VIEW_W - x0);
  row0 = fx_max(row0, y0);
  row1 = fx_min(row1, y0 + h);
  for (int r = row0; r < row1; ++r){
    unsigned short* at = pic + r * VIEW_W + x0 + left;
    unsigned short* line = from + (r - y0) * w + left;
    for (int n = right - left; n > 0; --n, ++at){
      int c = *line++;
      if (c & SKY_BIT) continue;
      if (colour) c = colour;
      *at = (unsigned short)(fade ? fade_to(c, *at, fade) : c);
    }
  }
}

/* A pane of dark glass: what is behind it is a shade in it; its rim catches the light above. */
#define GLASS_TINT 0x322
static void lay_glass(struct Flat* f, unsigned short* pic, int row0, int row1){
  int left = fx_max(f->x, 0);
  int right = fx_min(f->x + f->w, VIEW_W);
  int bottom = f->y + f->h - 1;
  row0 = fx_max(row0, f->y);
  row1 = fx_min(row1, bottom + 1);
  for (int r = row0; r < row1; ++r){
    int in = r == f->y || r == bottom;                 /* corners are cut */
    unsigned short* at = pic + r * VIEW_W + left + in;
    int rim = r == f->y ? 0x776 : r == bottom ? 0x322 : 0;
    for (int n = right - left - in * 2; n > 0; --n, ++at) *at = (unsigned short)(rim ? rim : (*at >> 3 & 0x111) + GLASS_TINT);
    if (!in){
      if (left == f->x) pic[r * VIEW_W + left] = 0x544;
      if (right == f->x + f->w) pic[r * VIEW_W + right - 1] = 0x433;
    }
  }
}

/* Places for things: hollows in the glass, darker at the top where the rim throws its shade. */
#define CELL_WIDE 18
static void lay_cells(struct Flat* f, unsigned short* pic, int row0, int row1){
  int pitch = f->what;
  row0 = fx_max(row0, f->y);
  row1 = fx_min(row1, f->y + f->h * pitch);
  for (int r = row0; r < row1; ++r){
    int deep = (r - f->y) % pitch;
    if (deep >= CELL_WIDE) continue;
    int end = deep == 0 || deep == CELL_WIDE - 1;
    int colour = deep == 0 ? 0x211 : deep == CELL_WIDE - 1 ? 0x766 : 0x544;
    for (int c = 0; c < f->w; ++c){
      unsigned short* at = pic + r * VIEW_W + f->x + c * pitch;
      if (!end) *at = 0x433;
      for (int n = 1; n < CELL_WIDE - 1; ++n) at[n] = (unsigned short)colour;
      if (!end) at[CELL_WIDE - 1] = 0x655;
    }
  }
}

/* One thing that somebody can have, with its number. */
static void lay_thing(struct Flat* f, unsigned short* pic, int row0, int row1){
  int item = f->what;
  if (item >= 256) lay_icon(g_sand_icons, item - 256 + SICON_ITEMS, f->x, f->y, f->fade, SKY_BIT, pic, row0, row1);
  else if (g_blocks[item].flags & BF_SHAPE) lay_icon(g_sand_icons, item - FIXTURE_FIRST + SICON_FIXTURES, f->x, f->y, f->fade, SKY_BIT, pic, row0, row1);
  else lay_pixels(cubes + (SAND_CUBES + item) * CUBE_WORDS, CUBE_W, CUBE_H, f->x + 1, f->y, f->fade, 0, pic, row0, row1);
  int x = f->x + 13;
  for (int n = f->colour; f->colour > 1 && n; n /= 10, x -= 4) lay_icon(g_sand_icons, SICON_NUM_0 + n % 10, x, f->y + 10, 0, SKY_BIT, pic, row0, row1);
}

/* The same cube or icon as on the belt, twice as large, centred on the palm. */
static void palm_rows(struct Flat* f, unsigned short* pic, int row0, int row1){
  int x = f->x - 16;
  int y = f->y - 16;
  int from = fx_max(x, 0);
  int to = fx_min(x + 32, VIEW_W);
  for (int r = fx_max(row0, y); r < fx_min(row1, y + 32); ++r){
    for (int u = from; u < to; ++u){
      int pixel = thing_pixel(f->what, (u - x) >> 1, (r - y) >> 1);
      if (pixel != SKY_BIT) pic[r * VIEW_W + u] = (unsigned short)part_of(pixel, 8 - f->fade);
    }
  }
}

/* A picture of what is in one's hands, darker by its fade. The five reserved
 * indices belong only to the sandbox pictures. Each worker reads the row for
 * this frame's grade without altering the shared palette. */
static void held_rows(struct Flat* f, unsigned short* pic, int row0, int row1){
  static unsigned char inks[HEAD_GRADES][HEAD_TONES] = {INKS_WOOD, INKS_STONE, INKS_COPPER, INKS_IRON, INKS_STAR};
  int sand = f->kind == FLAT_SAND_HELD;
  unsigned* sheet = sand ? g_sand_held : g_held;
  unsigned* icon = sheet + 2 + f->what * 3;
  int w = (int)(icon[0] & 0xFFFF);
  int h = (int)(icon[0] >> 16);
  int x0 = f->x - (int)(icon[2] & 0xFFFF);
  int y0 = f->y - (int)(icon[2] >> 16);
  int from = fx_max(x0, 0);
  int to = fx_min(x0 + w, VIEW_W);
  row0 = fx_max(row0, y0);
  row1 = fx_min(row1, y0 + h);
  for (int r = row0; r < row1; ++r){
    unsigned short* at = pic + r * VIEW_W + from;
    unsigned char* line = (unsigned char*)sheet + icon[1] + (r - y0) * w + from - x0;
    for (int n = to - from; n > 0; --n, ++at){
      int k = *line++;
      if (sand && k >= HEAD_INK) k = inks[f->colour - 1][k - HEAD_INK];
      if (k) *at = (unsigned short)part_of(g_palette[k], 8 - f->fade);
    }
  }
}

/* Draw rows [row0, row1) of one flat thing into the picture. */
static void flat_rows(struct Flat* f, unsigned short* pic, int row0, int row1){
  int kind = f->kind;
  if (kind == FLAT_ICON) lay_icon(g_icons, f->what, f->x, f->y, f->fade, SKY_BIT, pic, row0, row1);
  else if (kind == FLAT_ICON_DARK) lay_icon(g_icons, f->what, f->x, f->y, f->fade, f->colour, pic, row0, row1);
  else if (kind == FLAT_PAGE) lay_icon(g_book, f->what, f->x, f->y, f->fade, SKY_BIT, pic, row0, row1);
  else if (kind == FLAT_SIGN) lay_icon(g_sand_icons, f->what, f->x, f->y, f->fade, SKY_BIT, pic, row0, row1);
  else if (kind == FLAT_CUBE) lay_pixels(cubes + (g_block_set == SET_SAND ? SAND_CUBES + f->what : f->what) * CUBE_WORDS, CUBE_W, CUBE_H, f->x, f->y, f->fade, 0, pic, row0, row1);
  else if (kind == FLAT_THING) lay_thing(f, pic, row0, row1);
  else if (kind == FLAT_GLASS) lay_glass(f, pic, row0, row1);
  else if (kind == FLAT_CELLS) lay_cells(f, pic, row0, row1);
  else if (kind == FLAT_CANVAS) lay_pixels(g_canvas + f->what * f->w * f->h, f->w, f->h, f->x, f->y, f->fade, f->colour, pic, row0, row1);
  else if (kind == FLAT_IN_PALM) palm_rows(f, pic, row0, row1);
  else if (kind == FLAT_HELD || kind == FLAT_SAND_HELD) held_rows(f, pic, row0, row1);
  else {
    int left = fx_max(f->x, 0);
    int right = fx_min(f->x + f->w, VIEW_W);
    row0 = fx_max(row0, f->y);
    row1 = fx_min(row1, f->y + f->h);
    for (int r = row0; r < row1; ++r){
      unsigned short* at = pic + r * VIEW_W + left;
      for (int n = right - left; n > 0; --n, ++at)
        *at = (unsigned short)(kind == FLAT_DIM ? part_of(*at, f->fade) : f->fade ? fade_to(f->colour, *at, f->fade) : f->colour);
    }
  }
}

void overlay_rows(struct Frame* f, unsigned short* pic, int row0, int row1){
  for (int i = 0; i < placed_count; ++i){
    if (placed[i].top >= row1 || placed[i].bottom <= row0) continue;
    if (placed[i].over == SPOT_THING) thing_rows(&placed[i], pic, row0, row1);
    else spot_rows(&placed[i], pic, row0, row1);
  }
  if (edge_count) edge_rows(pic, row0, row1);
  if (f->dark || f->white){
    unsigned short* at = pic + row0 * VIEW_W;
    for (int n = (row1 - row0) * VIEW_W; n > 0; --n, ++at){
      int c = *at;
      if (f->dark) c = part_of(c, 8 - (f->dark >> 1));
      if (f->white) c = add_light(c, (f->white - 1) * 0x111);
      *at = (unsigned short)c;
    }
  }
  if (f->still == STILL_KEEP) copy_words((unsigned*)(kept + row0 * VIEW_W), (unsigned*)(pic + row0 * VIEW_W), (unsigned)((row1 - row0) * VIEW_W / 2));
  for (int i = 0; i < f->flats; ++i) flat_rows(&f->flat[i], pic, row0, row1);
}

void overlay_still(struct Frame* f, unsigned short* pic, int row0, int row1){
  copy_words((unsigned*)(pic + row0 * VIEW_W), (unsigned*)(kept + row0 * VIEW_W), (unsigned)((row1 - row0) * VIEW_W / 2));
  for (int i = 0; i < f->flats; ++i) flat_rows(&f->flat[i], pic, row0, row1);
}
