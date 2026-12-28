/* The parent posts a prepared bank before the land jobs begin.
 * After the warp barrier each process owns both buffers in its band.
 * No drawing code changes the frame, calls the OS display or uses TLS. */
#include "span.h"
#include "blast.h"

/* Only the parent submits moving surfaces. Read the frozen frame and
 * shade heights only. The other bank may still be in use until crew_wait.
 * Surface spans have the same lifetime as the figures' spans. */
void (*g_surface_pass)(struct Frame* f);

/* Each user process selects its own set of pointers, with no TLS or
 * atomic update. The shared backing pages are fixed before fork. Crew
 * publication orders preparation before readers, and job completion
 * orders the last read before the parent may reuse that bank. */
void picture_bank(int slot){
  figure_bank(slot);
  shadow_bank(slot);
  span_bank(slot);
  glow_bank(slot);
  blast_bank(slot);
  overlay_bank(slot);
}

/* Run once after setting the hour and before casting the first ray. */
void picture_prepare(struct Frame* f){
  figures_prepare(f);
  if (g_surface_pass) g_surface_pass(f);
  glow_prepare(f);
  blast_prepare(f);
  overlay_prepare(f);
}

/* Reconstruct each near drop in a short flight through the lens.
 * Camera roll tilts the fall. Speed stretches the rays away from the
 * vanishing point. A worker clips to its own rows and never changes
 * depths or the instruments drawn later. */
static void rain(struct Frame* f, int first, int last){
  int cross = 3 - (f->cam.right[2] >> 11);
  int fall = f->cam.up[2] >> 11;
  int speed = 12 + (f->rush >> 4);
  for (int i = 0; i < f->hour.rain * 12; ++i){
    int t = f->time + i;
    unsigned a = (unsigned)i * 2654435761u + (unsigned)(t >> 3) * 90031u;
    a = (a ^ (a >> 13)) * 2246822519u;
    int x = (int)(a & 511) - 96;
    int y = (int)(a >> 9 & 255) - 10;
    int dx = cross + ((x - VIEW_W / 2) * speed >> 8);
    int dy = fall + ((y - VIEW_H / 2) * speed >> 8);
    x += (t & 7) * dx;
    y += (t & 7) * dy;
    if (y + 22 < first || y - 22 >= last) continue;
    int k = 2 + (a >> 28 & 3);
    for (int j = 0; j < 8; ++j){
      int u = x + (dx * j >> 3), v = y + (dy * j >> 3);
      if ((unsigned)u >= VIEW_W || v < first || v >= last) continue;
      int at = v * VIEW_W + u;
      g_pic[at] = (unsigned short)mix_ink(g_pic[at], 0xfed, k);
    }
  }
}

/* Rows first through last-1, in front-to-back depth coordinates. */
void picture_draw(struct Frame* f, int first, int last){
  figures_draw(f,first,last);
  glow_draw(first,last);
  blast_draw(first,last);
  if (f->hour.rain && !f->under) rain(f,first,last);
  overlay_draw(f,first,last);
}

/* Mix two display colours in sixteenths without carrying between channels. */
int mix_ink(int a, int b, int k){
  int rb = (a & 0xf0f)*(16-k)+(b & 0xf0f)*k+0x808;
  int g = (a & 0xf0)*(16-k)+(b & 0xf0)*k+0x80;
  return ((rb >> 4) & 0xf0f) | ((g >> 4) & 0xf0);
}
