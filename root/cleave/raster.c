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
static int glow[161];                /* pairs of pixels; one pixel to spare */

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

/* Darken what lies behind text. */
static void shade_row(struct Frame* f, int y){
  for (int i = 0; i < f->nshades; i++){
    int* s = f->shade[i];
    if (y < s[1] || y >= s[3]) continue;
    for (int k = 0; k < s[4]; k++) span_dim(row.out + s[0], s[2] - s[0]);
  }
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
    for (int a = 0; a < 3; a++){
      row.ray[a][0] = v->d0[a] + v->dy[a] * y;
      row.ray[a][1] = v->dx[a];
    }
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
    if (first > 0) walk_row(&row, f->node, 0, first);
    if (end < SCR_W) walk_row(&row, f->node, end, SCR_W);
    if (line >= 0) tool_row(f, line);
    if (f->nshades) shade_row(f, y);
  }
}
