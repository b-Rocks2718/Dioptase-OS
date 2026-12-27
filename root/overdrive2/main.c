/* OVERDRIVE 2: program start and end. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "game.h"
#include "plat.h"
#include "crew.h"
#include "screen.h"
#include "texture.h"
#include "play.h"

/* overdrive2                      play
 * overdrive2 drive [REGION] [N]   somebody drives by himself for N times ten seconds; rates to drive.txt */
int main(int argc, char** argv){
  int drives = argc > 1 && streq(argv[1], "drive");
  int status = 0;
  /* Until the other processes run and can be told to leave. */
  plat_interrupt_hold();
  fx_init();
  glow_init();
  figures_load();
  int wrong = 0;
  if (pictures_load("/overdrive2/data/pictures.tex") || icons_load("/overdrive2/data/icons.dat")) wrong = 1;
  else if (draw_init() || picture_init()) wrong = 2;
  else if (crew_init()) wrong = 3;
  if (wrong){
    /* The shell wipes the screen when a program has ended, so what it says has to stand for a
     * while. */
    plat_log("overdrive2: cannot start (%d); are the files of /overdrive2/data there?\n", &wrong);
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
  if (drives) status = play_drive(argc > 2 ? argv[2] : NULL, argc > 3 ? (argv[3][0] - '0') * 10 : 60);
  else play_run();
  input_close();
  crew_stop();
  audio_stop();
  screen_close();
  return status;
}
