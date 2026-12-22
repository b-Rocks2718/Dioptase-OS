/* CLEAVE: program start and end. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "surf.h"
#include "models.h"
#include "tool.h"
#include "crew.h"
#include "input.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "menus.h"
#include "game.h"

/* What somebody wants who types more than the name. */
#define ALL -1
#define UNKNOWN -2

/* The chamber to be watched: its number, ALL or UNKNOWN. */
static int chamber_named(char* s){
  int n = 0;
  if (!strcmp(s, "all")) return ALL;
  if (!*s) return UNKNOWN;
  while (*s >= '0' && *s <= '9' && n < CHAMBERS) n = n * 10 + *s++ - '0';
  return *s || n >= CHAMBERS ? UNKNOWN : n;
}

/* Leave what was printed on the screen for a while: the shell clears it after a
 * program that has drawn. */
static void linger(int refreshes){
  int until = get_vga_frame_counter() + refreshes;
  while ((int)get_vga_frame_counter() < until && !plat_interrupted) sleep(30);
}

/* The program is over and nobody else wants to run. One core after the other
 * goes to sleep, this one last. */
static void good_night(void){
  static char* line[6] = {"> exit(0)\n", "\ncore 1: idle\n", "core 2: idle\n", "core 3: idle\n", "core 0: idle\n", ""};
  for (int i = 0; i < 6; i++){
    plat_log(line[i], 0);
    linger(i < 5 ? 45 : 120);
  }
}

int main(int argc, char** argv){
  int chamber = argc > 1 ? chamber_named(argv[1]) : 0;
  int failures = 0;
  int finished = 0;
  if (argc > 2 || chamber == UNKNOWN){
    int args[1];
    args[0] = CHAMBERS - 1;
    plat_log("cleave: a game about being in two places\n", 0);
    plat_log("  cleave       play it\n", 0);
    plat_log("  cleave N     watch how chamber N is solved, 0 to %d\n", args);
    plat_log("  cleave all   watch all of them, and how it ends\n", 0);
    return 1;
  }
  /* Until the other processes run and can be told to leave: a second. */
  plat_interrupt_hold();
  int walls = level_init() ? -1 : surf_init();
  int things = models_init();
  int tools = tool_init();
  if (walls < 0 || things < 0 || tools < 0 || crew_init()){
    plat_shared_forget();
    plat_log("cleave: cannot start; are the files of /cleave/data there?\n", 0);
    return 1;
  }
  audio_init();
  save_load();
  hud_logo_load();
  hud_open();
  hud_center(28, INK_DIM, "cleave");
  /* Everything that is shared exists now; the processes may part. */
  plat_shared_touch();
  plat_shared_forget();
  audio_start();
  crew_start();
  plat_interrupt_take();
  crew_prepare(walls, things, tools);
  crew_blank();
  menu_apply();
  input_open();
  if (argc > 1) game_watch(chamber);
  else finished = game_run();
  game_close();
  if (game_report(&failures)) linger(240);
  if (failures) return 1;
  if (finished) good_night();
  return 0;
}
