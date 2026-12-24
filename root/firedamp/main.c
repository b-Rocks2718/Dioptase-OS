/* FIREDAMP: program start, pace and end. The game itself begins in game.c. */
#include "../crt/sys.h"
#include "plat.h"
#include "num.h"
#include "game.h"
#include "crew.h"

#define TICKS_MOST 4                 /* per picture: a slow machine slows the game down rather than let it stutter */

/* Set up, then a step of the game for every refresh that has gone by, until somebody
 * leaves. */
int main(int argc, char** argv){
  int first = 0;
  plat_interrupt_hold();
  /* firedamp 3 visits the third stratum, 8 is the crucible, 9 the deep shaft. */
  if (argc > 1 && argv[1][0] >= '1' && argv[1][0] <= '9' && !argv[1][1]) first = argv[1][0] - '0';
  if (game_init()){
    plat_shared_forget();
    plat_log("firedamp: cannot start: not enough memory, or /firedamp/data is not complete\n", 0);
    return 1;
  }
  plat_shared_touch();
  plat_shared_forget();
  game_begin(first);
  plat_interrupt_take();
  int last = plat_frames();
  while (!plat_interrupted){
    int now = plat_frames();
    if (now == last){
      crew_help();
      continue;
    }
    int ticks = num_min(now - last, TICKS_MOST);
    last = now;
    if (!game_frame(ticks)) break;
  }
  game_end();
  return 0;
}
