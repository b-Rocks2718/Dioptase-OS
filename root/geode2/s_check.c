/* Sums over a piece of the sandbox's land, for a comparison of machines (sand.h): the same
 * program on the development machine and on this one has to make the same land and the same
 * light of the same seed. Where arithmetic, the order of arguments or the sharing out of work
 * among processes makes a difference, it shows here before it shows in a picture. */
#include "game.h"
#include "sand.h"
#include "air.h"
#include "plat.h"

#define FNV 16777619u

void sand_sums(unsigned* out){
  unsigned blocks = 1;
  unsigned light = 1;
  unsigned words = 1;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      int cell = CELL(x, z);
      unsigned* vox = (unsigned*)(g_vox + (cell << COLUMN_SHIFT));
      unsigned* lite = (unsigned*)(g_lite + (cell << COLUMN_SHIFT));
      for (int i = 0; i < WORLD_H / 4; ++i) blocks = (blocks ^ vox[i]) * FNV;
      for (int i = 0; i < WORLD_H / 2; ++i) light = (light ^ lite[i]) * FNV;
      words = (words ^ g_march[cell]) * FNV;
    }
  }
  out[0] = blocks;
  out[1] = light;
  out[2] = words;
}

/* Some places that have nothing in common, in every realm. */
#define PLACES 5
static int places[15] = {SB_SURFACE, 0, 0, SB_SURFACE, 1500, -300, SB_SURFACE, -4210, 7777, SB_HOLLOW, 300, 80, SB_EDGE, 0, 0};

int sand_check(unsigned seed, unsigned* out){
  edit_clear();
  sand_on = 1;
  if (keep_open(-1, 1, NULL, 0)) return 0;
  blocks_use(SET_SAND);
  air_world(0);
  for (int i = 0; i < PLACES; ++i){
    if (win_open(places[i * 3], seed, places[i * 3 + 1], places[i * 3 + 2])) return i * 3;
    sand_sums(out + i * 3);
  }
  win_leave();
  sand_on = 0;
  blocks_use(SET_STORY);
  return PLACES * 3;
}
