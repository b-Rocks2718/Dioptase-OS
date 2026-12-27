/* A band of one picture, in the order in which its parts lie over one another; and which zones
 * were seen in it, so that the game need not think of figures in others. */
#include "fx.h"
#include "plat.h"
#include "frame.h"

#define ZONES_MAX 1024
int* g_zone_seen;                    /* by zone: the number of the last picture it was in */

int picture_init(void){
  g_zone_seen = (int*)plat_shared_pages(ZONES_MAX * 4);
  return g_zone_seen && !flats_init() ? 0 : -1;
}

void picture_draw(struct Frame* f, int row0, int row1){
  draw_begin(&f->scene, row0, row1);
  draw_world();
  int zones = g_region.head->nzone < ZONES_MAX ? g_region.head->nzone : ZONES_MAX;
  for (int i = 0; i < zones; ++i) if (draw_zone_seen(i)) g_zone_seen[i] = f->number;
  figures_draw(f, row0, row1, 0);
  draw_clear();
  glows_draw(f, row0, row1);
  /* What is in one's hand is before everything: it forgets how near the walls are. */
  unsigned* deep = (unsigned*)(g_deep + row0 * VIEW_W);
  for (int n = (row1 - row0) * VIEW_W / 2; n > 0; --n) *deep++ = 0;
  figures_draw(f, row0, row1, 1);
  flats_draw(f, row0, row1);
}
