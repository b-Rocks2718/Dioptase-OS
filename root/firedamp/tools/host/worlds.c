/* The same worlds on two machines.
 *
 * This is compiled for the development machine (tools/check.py worlds), where one
 * process does everything, and into tests/firedamp_guest.dir, where four of them
 * build a stratum together, move its matter, light it and paint it, with other loops
 * and another compiler. Both have to come to the same numbers: what was tried with
 * tools/play.py is then also true on the machine the game is for.
 *
 * Nobody is in these worlds. The creatures and Wick read them while matter moves,
 * and on the guest nobody can tell how far it has got just then. */
#include "../../plat.h"
#include "../../num.h"
#include "../../world.h"
#include "../../land.h"
#include "../../light.h"
#include "../../look.h"
#include "../../scene.h"
#include "../../skin.h"
#include "../../crew.h"
#include "../../loops.h"
#include "../../thing.h"
#include "../../game.h"
#include "worlds.h"

#define PICTURES 6                   /* at each place, */
#define STEPS 8                      /* with so many steps of matter for each */

/* What everybody who works on a picture has to know. Shared memory: it is written
 * before crew_share gives the work out. */
struct Studio {
  int which;                         /* of the scenes, and of the lights */
  unsigned short picture[92160];     /* PICTURE_W * 240 */
};
static struct Studio* studio;

int worlds_init(void){
  studio = (struct Studio*)plat_shared_pages(sizeof(struct Studio));
  return studio ? 0 : -1;
}

/* A piece of the light. */
static void finish_light(int piece){
  light_use(studio->which);
  light_finish(piece);
}

/* A band of rows of the picture. */
static void paint_band(int band){
  int from = band * SKIN_BAND;
  light_use(studio->which);
  scene_paint(scene_numbered(studio->which), studio->picture, from, num_min(from + SKIN_BAND, SCREEN_H));
}

/* A number in which every one of these words counts. */
static unsigned sum_words(void* at, int words, unsigned h){
  unsigned* w = (unsigned*)at;
  for (int i = 0; i < words; i++) h = (h ^ w[i]) * 16777619u;
  return h ^ h >> 15;
}

/* The same for all cells, walls, wake bits and blocks. */
static unsigned sum_world(void){
  int cells = world->height << WORLD_SHIFT;
  int blocks = cells >> 2 * BLOCK_SHIFT;
  unsigned h = sum_words(world_cells, cells >> 1, 2166136261u);
  h = sum_words(world_wall, cells >> 1, h);
  h = sum_words(world_wake[world->now], cells >> 5, h);
  h = sum_words(world_blocks, blocks, h);
  return sum_words(world_base, blocks, h);
}

/* Look at a place until something has happened there: what crew.c does for a picture,
 * without a screen. Returns the sum of the last one. */
static unsigned visit(char* kind, int value){
  int x = 0;
  int y = 0;
  thing_find(kind, value, &x, &y);
  scene->forget = 1;
  for (int i = 0; i < PICTURES; i++){
    struct Scene* s = scene;
    s->steps = STEPS;
    s->view.x = num_clamp(x - SCREEN_W / 2, WORLD_RIM, (land->width << TILE_SHIFT) - WORLD_RIM - SCREEN_W);
    s->view.y = num_clamp(y - SCREEN_H / 2, WORLD_RIM, world->height - WORLD_RIM - SCREEN_H);
    s->view.far_x = s->view.x / 4;
    s->view.far_y = 0;
    for (int k = 0; k < 3; k++) s->ambient[k] = game_look->ambient[k];
    studio->which = 0;
    while (scene_numbered(studio->which) != s) studio->which++;
    light_use(studio->which);
    scene_move(s);
    if (s->forget) light_forget();
    light_solve(s->view.x, s->view.y, s->lamp, s->lamps, s->ambient);
    crew_share(finish_light, LIGHT_PIECES);
    crew_share(paint_band, (SCREEN_H + SKIN_BAND - 1) / SKIN_BAND);
    scene_turn();
  }
  unsigned h = 2166136261u;
  for (int row = 0; row < SCREEN_H; row++) h = sum_words(studio->picture + row * PICTURE_W + PICTURE_X, SCREEN_W / 2, h);
  return h;
}

void worlds_check(int from, int to){
  int args[7];
  for (int s = from; s <= to; s++){
    args[0] = s;
    if (!game_build(s)){
      plat_log("*** world %d cannot be built\n", args);
      continue;
    }
    args[1] = sum_world();
    args[2] = visit("start", -1);
    for (int i = 0; i < 3; i++) args[3 + i] = visit("lamp", i);
    args[6] = sum_world();
    plat_log("*** world %d: %x, seen from its entrance %x and its lamps %x %x %x, left as %x\n", args);
  }
}
