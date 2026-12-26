/* What lies over the picture of the world: sparks and halos, which things in the world
 * may hide, and flat pictures, letters and shades, which nothing hides. All of it is
 * drawn by rows of the picture, so that every process can take some. */
#include "geo.h"
#include "plat.h"
#include "assets.h"
#include "frame.h"

/* Blocks as small cubes, for the belt: CUBE_W x CUBE_H pixels each, SKY_BIT where
 * there is none. */
#define CUBE_W 14
#define CUBE_H 16
static unsigned short* cubes;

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
static void make_cube(int block){
  unsigned short* to = cubes + block * CUBE_W * CUBE_H;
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
  cubes = (unsigned short*)plat_shared_pages(BLOCK_COUNT * CUBE_W * CUBE_H * 2);
  placed = (struct Placed*)plat_alloc(SPOTS_MAX * sizeof(struct Placed));
  if (!cubes || !placed) return -1;
  for (int i = 0; i < BLOCK_COUNT; ++i) make_cube(i);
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
      if (p->over || g_depth[FAN_AT(at >> FIX_SHIFT, r)] >= depth){
        if (p->glow == 0) *to = (unsigned short)p->colour;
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
    if (p->left >= p->right || p->top >= p->bottom) continue;
    p->forward = forward;
    p->colour = s->colour;
    p->glow = fx_min(s->glow, 8);                          /* eighths */
    p->over = s->over;
    p->x2 = x2;
    p->y2 = y2;
    int reach = size2 >> 1;
    p->shrink = (64 << FIX_SHIFT) / (reach * reach + 1);
    placed_count += 1;
  }
}

/* ---- flat things ---- */

/* Between two pixels: fade 0 gives a, 8 gives b. */
static int fade_to(int a, int b, int fade){
  return part_of(a, 8 - fade) + part_of(b, fade);
}

/* Draw rows [row0, row1) of one 2D overlay element (icon, held sprite, book page, belt cube, box, or screen dim) into the framebuffer. */
static void flat_rows(struct Flat* f, unsigned short* pic, int row0, int row1){
  int w = f->w;
  int h = f->h;
  unsigned char* pixels = 0;
  unsigned short* cube = 0;
  int x0 = f->x;
  int y0 = f->y;
  if (f->kind == FLAT_ICON || f->kind == FLAT_ICON_DARK || f->kind == FLAT_HELD || f->kind == FLAT_PAGE){
    unsigned* all = f->kind == FLAT_HELD ? g_held : f->kind == FLAT_PAGE ? g_book : g_icons;
    if (!all) return;
    unsigned* icon = all + 2 + f->what * 3;
    w = (int)(icon[0] & 0xFFFF);
    h = (int)(icon[0] >> 16);
    pixels = (unsigned char*)all + icon[1];
    x0 -= (int)(icon[2] & 0xFFFF);
    y0 -= (int)(icon[2] >> 16);
  } else if (f->kind == FLAT_CUBE){
    w = CUBE_W;
    h = CUBE_H;
    cube = cubes + f->what * CUBE_W * CUBE_H;
  }
  int from = fx_max(x0, 0);
  int to = fx_min(x0 + w, VIEW_W);
  row0 = fx_max(row0, y0);
  row1 = fx_min(row1, y0 + h);
  for (int r = row0; r < row1; ++r){
    unsigned short* at = pic + r * VIEW_W + from;
    unsigned char* line = pixels ? pixels + (r - y0) * w - x0 : 0;
    unsigned short* side = cube ? cube + (r - y0) * w - x0 : 0;
    for (int x = from; x < to; ++x, ++at){
      int colour = f->colour;
      if (f->kind == FLAT_DIM){
        *at = (unsigned short)part_of(*at, f->fade);
        continue;
      }
      if (pixels){
        int k = line[x];
        if (k == 0) continue;
        if (f->kind == FLAT_ICON || f->kind == FLAT_PAGE) colour = g_palette[k];
        if (f->kind == FLAT_HELD){
          *at = (unsigned short)part_of(g_palette[k], 8 - f->fade);
          continue;
        }
      } else if (cube){
        colour = side[x];
        if (colour & SKY_BIT) continue;
      }
      *at = (unsigned short)(f->fade ? fade_to(colour, *at, f->fade) : colour);
    }
  }
}

void overlay_rows(struct Frame* f, unsigned short* pic, int row0, int row1){
  for (int i = 0; i < placed_count; ++i){
    if (placed[i].top < row1 && placed[i].bottom > row0) spot_rows(&placed[i], pic, row0, row1);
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
  for (int i = 0; i < f->flats; ++i) flat_rows(&f->flat[i], pic, row0, row1);
}
