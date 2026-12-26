/* Drawing the display list, one row at a time. Runs in several processes at
 * once, each on rows of its own: everything static here is private to one
 * process, and the frame is only read. What happens along a row is in walk.s
 * and span.s. */
#include "level_format.h"
#include "fx.h"
#include "plat.h"
#include "render.h"
#include "raster.h"
#include "surf.h"
#include "tool.h"

#define WORTH_SPLITTING 40           /* covered columns, to draw a row in two parts */

static struct Row row;
static int depth[321];               /* SCR_W + 1 */
static int glow[161];                /* pairs of pixels; a pair to spare */

/* The device in the player's hands: one row of its picture. */
static void tool_row(struct Frame* f, int line){
  unsigned short* pic = tool_picture(f->tool) + line * TOOL_W;
  unsigned char* run = tool_runs(f->tool) + line * TOOL_RUNS * 2;
  int left = f->tool_x;
  for (int k = 0; k < TOOL_RUNS; k++){
    int a = run[0];
    int b = run[1];
    if (a == b) return;
    if (left + a < 0) a = -left;
    if (left + b > SCR_W) b = SCR_W - left;
    if (a < b) span_copy(row.out + left + a, pic + a, b - a);
    run += 2;
  }
}

/* A row of the number on the wrist. */
static void wrist_row(struct Frame* f, int line){
  int bits = tool_wrist(f->number, line);
  int x = f->tool_x + WRIST_X;
  for (int i = WRIST_W - 1; i >= 0; i--){
    if (((bits >> i) & 1) && x >= 0 && x < SCR_W) row.out[x] = 0x9E5;
    x++;
  }
}

/* Darken what lies behind text. */
static void shade_row(struct Frame* f, int y){
  for (int i = 0; i < f->nshades; i++){
    int* s = f->shade[i];
    if (y < s[1] || y >= s[3]) continue;
    for (int k = 0; k < s[4]; k++) span_dim(row.out + s[0], s[2] - s[0]);
  }
}

/* Cut a row in two along a slanting line and draw the halves apart: one has a
 * teal edge, the other an amber one, as the two ends of a cleft. */
static void split_row(int y, int by){
  unsigned short* out = row.out;
  int cut = SCR_CX + ((SCR_CY - y) >> 1);
  int left = cut - by;
  int right = cut + by;
  for (int x = 0; x < left; x++) out[x] = out[x + by];
  for (int x = SCR_W - 1; x >= right; x--) out[x] = out[x - by];
  for (int x = left; x < right; x++) if (x >= 0 && x < SCR_W) out[x] = x < left + 2 ? 0xBE2 : (x >= right - 2 ? 0x29F : 0);
}

/* Let the row's rays be those of a view. */
static void rays_of(struct View* v){
  for (int a = 0; a < 3; a++){
    row.ray[a][0] = v->d0[a] + v->dy[a] * row.y;
    row.ray[a][1] = v->dx[a];
  }
}

/* What the other one sees, in its frame, with their number in a corner. */
#define FRAME_COLOR 0x93E            /* rose, as all that has to do with two */
#define NUMBER_X (INSET_X + INSET_W - WRIST_W - 3)
#define NUMBER_Y (INSET_Y + INSET_H - WRIST_H - 3)
static void inset_row(struct Frame* f, int y){
  struct Node* n = &f->node[f->inset];
  if (y < INSET_Y || y >= INSET_Y + INSET_H){
    span_fill(row.out + INSET_X - 1, INSET_W + 2, FRAME_COLOR);
    return;
  }
  rays_of(&f->view[n->view]);
  walk_row(&row, n, INSET_X, INSET_X + INSET_W);
  row.out[INSET_X - 1] = FRAME_COLOR;
  row.out[INSET_X + INSET_W] = FRAME_COLOR;
  int line = y - NUMBER_Y;
  if (line < -1 || line > WRIST_H) return;
  span_dim(row.out + (NUMBER_X & ~1) - 2, WRIST_W + 4);
  if (line < 0 || line == WRIST_H) return;
  int bits = tool_wrist(f->other, line);
  for (int i = 0; i < WRIST_W; i++) if ((bits >> (WRIST_W - 1 - i)) & 1) row.out[NUMBER_X + i] = 0x9E5;
}

void raster_rows(struct Frame* f, unsigned short* picture, int y0, int y1){
  struct View* v = &f->view[0];
  if (!row.tex_lo){
    /* A row to spare at both ends: the way from one place on a texture to the
     * next is made of steps that are rounded down. */
    plat_shared_range(&row.tex_lo, &row.tex_hi);
    row.tex_lo += ATLAS_PITCH;
    row.tex_hi -= 2 * ATLAS_PITCH;
  }
  row.view = v;
  row.poly = f->poly;
  row.depth = depth;
  row.glow = (unsigned short*)glow;
  for (int y = y0; y < y1; y++){
    int line = f->tool >= 0 ? y - f->tool_y : -1;
    int first = SCR_W;
    int end = SCR_W;
    row.y = y;
    row.out = picture + y * SCR_W;
    row.thing = &f->thing[0][y];
    row.reach = f->reach[y / REACH_ROWS][0];
    rays_of(v);
    int beside = f->inset && y >= INSET_Y - 1 && y <= INSET_Y + INSET_H;
    if (line >= TOOL_H) line = -1;
    if (line >= 0){
      /* No need to draw what the device will cover. */
      unsigned char* run = tool_runs(f->tool) + line * TOOL_RUNS * 2;
      int a = run[0] + f->tool_x;
      int b = run[1] + f->tool_x;
      if (a < SCR_W && (b >= SCR_W || b - a >= WORTH_SPLITTING)){
        first = a;
        end = b;
      }
    }
    if (beside){
      /* The device is never as high up as the inset. */
      walk_row(&row, f->node, 0, INSET_X - 1);
      walk_row(&row, f->node, INSET_X + INSET_W + 1, SCR_W);
      inset_row(f, y);
    } else {
      if (first > 0) walk_row(&row, f->node, 0, first);
      if (end < SCR_W) walk_row(&row, f->node, end, SCR_W);
    }
    if (line >= 0) tool_row(f, line);
    if (line >= WRIST_Y && line < WRIST_Y + WRIST_H) wrist_row(f, line - WRIST_Y);
    if (f->split) split_row(y, f->split);
    if (f->nshades) shade_row(f, y);
  }
}
