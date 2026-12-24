/* crew.h on the development machine: one process does everything, each picture
 * completely before the next. */
#include "../../plat.h"
#include "../../num.h"
#include "../../world.h"
#include "../../scene.h"
#include "../../skin.h"
#include "../../loops.h"
#include "../../crew.h"
#include "host.h"

int host_paint = 1;
struct Scene* host_scene;
static int shown;

int crew_init(void){
  host_picture = plat_shared_pages(PICTURE_W * 240 * 2);
  return host_picture ? 0 : -1;
}

void crew_start(void){}
void crew_stop(void){}
void crew_rest(void){}
void crew_help(void){}

void crew_show(void){
  int number = ++shown;
  struct Scene* s = scene_numbered(number % SCENES);
  host_scene = s;
  light_use(number % SCENES);
  scene_move(s);
  if (s->forget) light_forget();
  light_solve(s->view.x, s->view.y, s->lamp, s->lamps, s->ambient);
  for (int i = 0; i < LIGHT_PIECES; i++) light_finish(i);
  if (host_paint){
    for (int y = 0; y < SCREEN_H; y += SKIN_BAND) scene_paint(s, host_picture, y, num_min(y + SKIN_BAND, SCREEN_H));
    scene_draw_specks(s, host_picture);
  }
  scene_turn();
}

void crew_share(void (*piece)(int number), int count){
  for (int i = 0; i < count; i++) piece(i);
}
