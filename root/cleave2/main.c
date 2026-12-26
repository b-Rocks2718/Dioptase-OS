/* CLEAVE 2: program start and end. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "models.h"
#include "tool.h"
#include "things.h"
#include "crew.h"
#include "input.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "menus.h"
#include "regions.h"
#include "game.h"

#define ALL -1
#define UNKNOWN -2

/* The number of a region by its name, ALL or UNKNOWN. */
static int region_named(char* s){
  if (!strcmp(s, "all")) return ALL;
  for (int i = 0; i < region_count; i++) if (!strcmp(s, region_list[i].name)) return i;
  return UNKNOWN;
}

/* Leave what was printed on the screen for a while: the shell clears it after a
 * program that has drawn. */
static void linger(int refreshes){
  int until = get_vga_frame_counter() + refreshes;
  while ((int)get_vga_frame_counter() < until && !plat_interrupted) sleep(30);
}

/* Say in the terminal how the program is used. */
static void explain(void){
  plat_log("cleave2: a game about waiting for each other\n", 0);
  plat_log("  cleave2               play it\n", 0);
  plat_log("  cleave2 watch NAME    watch how a room is solved, or all of them\n", 0);
  plat_log("  cleave2 NAME          begin in a room, for whoever builds it; nothing is saved\n", 0);
  plat_log("  cleave2 act NAME TAPE the same, but first somebody moves as in data/TAPE.dem\n", 0);
}

/* Start the machine room (memory, pictures, sound, the other processes), then
 * the game or a single region, and close everything again. Returns 1 if a
 * recording did not get to the end of its region. */
int main(int argc, char** argv){
  int watch = argc == 3 && !strcmp(argv[1], "watch");
  int act = argc == 4 && !strcmp(argv[1], "act");
  int region = argc > 1 ? region_named(argv[act ? 2 : argc - 1]) : 0;
  int failures = 0;
  if (argc > 4 || region == UNKNOWN || (argc == 3 && !watch) || (argc == 4 && !act) || (region == ALL && !watch)){
    explain();
    return 1;
  }
  /* Until the other processes run and can be told to leave: a second. */
  plat_interrupt_hold();
  int walls = level_init() ? -1 : surf_init();
  int things = models_init();
  int hands = tool_init();
  if (walls < 0 || things < 0 || hands < 0 || props_load() || crew_init()){
    plat_shared_forget();
    plat_log("cleave2: cannot start; are the files of /cleave2/data there?\n", 0);
    return 1;
  }
  audio_init();
  save_load();
  hud_logo_load();
  hud_open();
  /* Everything that is shared exists now; the processes may part. */
  plat_shared_touch();
  plat_shared_forget();
  audio_start();
  crew_start();
  plat_interrupt_take();
  crew_prepare(things, hands);
  crew_blank();
  menu_apply();
  input_open();
  if (watch) game_watch(region);
  else if (argc > 1) game_visit(region, act ? argv[3] : 0);
  else game_run();
  game_close();
  if (game_report(&failures)) linger(240);
  return failures != 0;
}
