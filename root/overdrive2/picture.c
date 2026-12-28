/* One worker owns a half-open band. It reads the same immutable Frame as
 * every other worker. Intermediate geometry and light lists are private,
 * so no synchronization is needed between passes. */
#include "span.h"
#include "plat.h"

/* The shared map sheet must exist before the workers fork. */
int picture_init(void){ return flats_init(); }

/* Reflections land on the world first. Glass then sees the lit road
 * through the car. Only the dashboard may ignore existing depth. */
void picture_draw(struct Frame* f, int row0, int row1){
  g_effort = EFFORT_FULL-f->reduction;
  draw_begin(&f->scene,row0,row1);
  draw_world();
  sky_draw(&f->scene,row0,row1);
  figure_lights(f);
  draw_shine();
  figures_draw(f,row0,row1,0);
  glows_draw(f,row0,row1);
  weather_draw(f);
  for (int i = 0; i < f->figures; ++i) if (f->figure[i].look == LOOK_NEAR){
    fill_words((unsigned*)(g_deep+row0*VIEW_W),0,(row1-row0)*VIEW_W/2);
    figures_draw(f,row0,row1,1);
    break;
  }
  figures_prepared(0);               /* the glass sees them from elsewhere */
  if (f->mirror.on && row0 < MIRROR_Y+MIRROR_H && row1 > MIRROR_Y) mirror_draw(f);
  flats_draw(f,row0,row1);
}
