/* Fine relief on the development machine and on Dioptase. The immutable pictures
 * are indexed by their centres. A half-picture margin suffices even for stamps
 * straddling four blocks. Only blocks under stamps need a second ground plane. */
#include "land.h"
#include "land_load.h"
#include "stamp.h"
#include "plat.h"

#define BLOCK_M 128
#define BLOCK_COLS 64
#define HALF_PICTURE 64
#define BLOCK_SHIFT 10
#define BLOCK_MASK 1023
#define EMPTY_PIXEL 255

static unsigned char* file;
static struct Stamp* stamps;
static struct StampImage* images;
static int* index_at;
static unsigned* palette;
static unsigned* gone;
static unsigned short* bases;
static unsigned short* lift[LAND_BLOCKS];
static unsigned char* touched[LAND_BLOCKS];      /* for each map cell of a block with stamps: 1 if one lies there */

/* Enter one stamp's map cells into the table above, clipped to the land. */
static void touch(int x0, int y0, int x1, int y1){
  x0 = fx_max(x0 / CELL_M, 0);
  y0 = fx_max(y0 / CELL_M, 0);
  x1 = fx_min(x1 / CELL_M, LAND_LAST);
  y1 = fx_min(y1 / CELL_M, LAND_LAST);
  for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x){
    int at = LAND_AT(x, y);
    if (touched[at >> BLOCK_SHIFT]) touched[at >> BLOCK_SHIFT][at & BLOCK_MASK] = 1;
  }
}

/* Allocate before fork so the same sparse pages are visible to every decoder.
 * Each worker writes only its assigned blocks. Visibility changes are single-writer. */
int stamp_init(void){
  if (!g_land->nstamp) return 0;
  file = (unsigned char*)g_land;
  stamps = (struct Stamp*)(file + g_land->at_stamps);
  images = (struct StampImage*)(file + g_land->at_images);
  palette = (unsigned*)(file + g_land->at_colours);
  index_at = (int*)(file + g_land->at_stamp_index);
  gone = (unsigned*)plat_shared_alloc(LAND_CELLS / 8);
  bases = (unsigned short*)plat_shared_alloc(g_land->nstamp * 2);
  if (!gone || !bases) return -1;
  for (int i = 0; i < g_land->nstamp; ++i){
    struct Stamp* s = stamps + i;
    struct StampImage* p = images + s->image;
    int x1 = s->x + (s->turn & 1 ? p->deep : p->wide) - 1;
    int y1 = s->y + (s->turn & 1 ? p->wide : p->deep) - 1;
    for (int y = s->y / BLOCK_M; y <= y1 / BLOCK_M; ++y){
      for (int x = s->x / BLOCK_M; x <= x1 / BLOCK_M; ++x){
        int b = y * BLOCK_COLS + x;
        if (!lift[b]) lift[b] = (unsigned short*)plat_shared_alloc((BLOCK_MASK + 1) * 2);
        if (!touched[b]) touched[b] = (unsigned char*)plat_shared_alloc(BLOCK_MASK + 1);
        if (!lift[b] || !touched[b]) return -1;
      }
    }
    touch(s->x, s->y, x1, y1);
  }
  return 0;
}

/* Record the mean rise above the original ground during loading. */
void stamp_lift(int at, int height){ lift[at >> BLOCK_SHIFT][at & BLOCK_MASK] = (unsigned short)height; }

/* Changes remove only the affected four-metre square, even on a long quay. */
void stamp_gone(int at){ if (gone) gone[at >> 5] |= 1u << (at & 31); }

/* A cut replaces the entire column, including the rise in its coarse height. */
int stamp_ground(int at){
  unsigned short* page = lift[at >> BLOCK_SHIFT];
  if (!page || (gone[at >> 5] & (1u << (at & 31)))) return g_ground[at];
  return g_ground[at] - page[at & BLOCK_MASK];
}

/* Centre indexing gives just one worker ownership of each level footing. */
void stamp_bases(int block){
  if (!stamps) return;
  for (int i = index_at[block]; i < index_at[block + 1]; ++i){
    struct Stamp* s = stamps + i;
    struct StampImage* p = images + s->image;
    int w = s->turn & 1 ? p->deep : p->wide, h = s->turn & 1 ? p->wide : p->deep;
    int at = LAND_AT((s->x + w / 2) / CELL_M, (s->y + h / 2) / CELL_M);
    bases[i] = (unsigned short)stamp_ground(at);
  }
}

/* Sample the centre of each fine pixel. Ties go to the later image in file order.
 * A level stamp keeps its original footing even if its middle has been cut. */
int stamp_row(int k, int x, int y, int n, struct StampCell* out){
  if (!stamps || n <= 0) return 0;
  int mx = (x * (1 << k) + (1 << k) / 2) >> 2;
  int my = (y * (1 << k) + (1 << k) / 2) >> 2;
  int end = ((x + n - 1) * (1 << k) + (1 << k) / 2) >> 2;
  if (my < 0 || my >= LAND_SIZE * CELL_M || end < 0 || mx >= LAND_SIZE * CELL_M) return 0;
  int left = fx_max(mx - HALF_PICTURE, 0) / BLOCK_M;
  int right = fx_min(end + HALF_PICTURE, LAND_SIZE * CELL_M - 1) / BLOCK_M;
  int first = fx_max(my - HALF_PICTURE, 0) / BLOCK_M;
  int last = fx_min(my + HALF_PICTURE, LAND_SIZE * CELL_M - 1) / BLOCK_M;
  int any = 0;
  for (int b = first; b <= last; ++b){
    int stop = index_at[b * BLOCK_COLS + right + 1];
    for (int i = index_at[b * BLOCK_COLS + left]; i < stop; ++i){
      struct Stamp* s = stamps + i;
      struct StampImage* p = images + s->image;
      int turn = s->turn;
      int w = turn & 1 ? p->deep : p->wide, h = turn & 1 ? p->wide : p->deep;
      int v = my - s->y;
      if (v < 0 || v >= h || mx >= s->x + w || end < s->x) continue;
      int start = fx_max(0, ((s->x * 4) >> k) - x);
      int limit = fx_min(n, (((s->x + w) * 4) >> k) - x);
      int base = bases[i];
      for (int j = start; j < limit; ++j){
        int px = ((x + j) * (1 << k) + (1 << k) / 2) >> 2;
        int u = px - s->x;
        int at = LAND_AT(px / CELL_M, my / CELL_M);
        if (gone[at >> 5] & (1u << (at & 31))) continue;
        int a = turn == 0 ? v * w + u : turn == 1 ? (w - 1 - u) * h + v :
                turn == 2 ? (h - 1 - v) * w + w - 1 - u : u * h + h - 1 - v;
        int rise = file[p->at_heights + a];
        if (rise == EMPTY_PIXEL) continue;
        int z = (s->flags & STAMP_LEVEL ? base : stamp_ground(at)) + rise * (HEIGHT_PER_M / 4);
        if (!any){
          for (int t = 0; t < n; ++t) out[t].height = 0;
          any = 1;
        }
        if (z >= out[j].height){
          out[j].height = z;
          out[j].colour = palette[file[p->at_colours + a]];
          out[j].wall = file[p->at_walls + a];
        }
      }
    }
  }
  return any;
}

/* Whether a stamp touches any of the map cells x0..x1, y0..y1. */
int stamp_near(int x0, int y0, int x1, int y1){
  if (!stamps) return 0;
  x0 = fx_clamp(x0, 0, LAND_LAST);
  y0 = fx_clamp(y0, 0, LAND_LAST);
  x1 = fx_clamp(x1, 0, LAND_LAST);
  y1 = fx_clamp(y1, 0, LAND_LAST);
  for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x){
    int at = LAND_AT(x, y);
    unsigned char* page = touched[at >> BLOCK_SHIFT];
    if (page && page[at & BLOCK_MASK]) return 1;
    if (!page) x |= 31;
  }
  return 0;
}
