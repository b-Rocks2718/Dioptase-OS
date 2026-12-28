/* SKYFORGE 2: program start and end. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "game.h"
#include "land_load.h"
#include "plat.h"
#include "crew.h"
#include "screen.h"
#include "loop.h"
#include "save.h"

/* skyforge2                  play
 * skyforge2 fly [N [kept]]   somebody flies over the land by himself for N times ten seconds; rates to fly.txt. "kept":
 *                            over the land of the game that is kept, with its rivers
 * skyforge2 look ...         the renderer's own flights (look.c) */
int look_main(int argc, char** argv);

/* `look` shows single places for tests, `fly` skips the title; anything else is the game. 1 if something could not be
 * loaded. */
int main(int argc, char** argv){
  if (argc > 1 && streq(argv[1], "look")) return look_main(argc, argv);
  int flies = argc > 1 && streq(argv[1], "fly");
  int status = 0;
  /* Until the other processes run and can be told to leave. */
  plat_interrupt_hold();
  fx_init();
  int wrong = 0;
  if (land_init()) wrong = 1;
  else if (land_open()) wrong = 2;
  else if (icons_load("/skyforge2/data/icons.dat")) wrong = 3;
  else if (game_open()) wrong = 4;
  else if (crew_init()) wrong = 5;
  if (wrong){
    /* The shell wipes the screen when a program has ended, so what it says has to stand for a while. */
    plat_log("skyforge2: cannot start (%d); are the files of /skyforge2/data there?\n", &wrong);
    plat_shared_forget();
    sleep(9000);
    return 1;
  }
  audio_init();
  screen_open();
  /* Everything that is shared exists now; the processes may part. */
  plat_shared_touch();
  plat_shared_forget();
  audio_start();
  crew_start();
  plat_interrupt_take();
  input_open();
  if (flies) status = loop_fly(argc > 2 ? (argv[2][0] - '0') * 10 : 60, argc > 3);
  else loop_run();
  input_close();
  crew_stop();
  audio_stop();
  screen_close();
  return status;
}
