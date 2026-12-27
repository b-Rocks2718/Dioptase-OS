/* DELVE 2: program start and end. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "game.h"
#include "plat.h"
#include "crew.h"
#include "screen.h"
#include "bench.h"
#include "play.h"
#include "replay.h"

#define PLAY 0
#define RATE 1
#define VISIT 2
#define BENCH 3

/* delve2                    play
 * delve2 rate               the same, with the pictures a second in a corner
 * delve2 visit [REGION]     how fast the game is at every bed and goal (play.c)
 * delve2 bench REGION ...   how fast the renderer is at a few places (bench.c)
 * delve2 replay FILE...    verify recorded beats without starting the workers
 * delve2 selftest REGION N  compare C and assembly over N views */
int main(int argc, char** argv){
  int what = argc < 2 ? PLAY : streq(argv[1], "rate") ? RATE : streq(argv[1], "visit") ? VISIT : streq(argv[1], "bench") ? BENCH : PLAY;
  int status = 0;
  g_rate = what == RATE;
  /* Until the other processes run and can be told to leave. */
  plat_interrupt_hold();
  fx_init();
  glow_init();
  figures_load();
  int wrong = 0;
  if (pictures_load("/delve2/data/pictures.tex")) wrong = 1;
  else if (draw_init() || clip_init() || picture_init()) wrong = 2;
  else if (crew_init()) wrong = 3;
  if (wrong){
    /* The shell wipes the screen when a program has ended, so what it says has to stand for a
     * while. */
    plat_log("delve2: cannot start (%d); are the files of /delve2/data there?\n", &wrong);
    plat_shared_forget();
    sleep(9000);
    return 1;
  }
  icons_load("/delve2/data/icons.dat");
  if (argc > 1 && streq(argv[1], "replay")){
    plat_shared_touch();
    plat_shared_forget();
    plat_interrupt_take();
    if (argc < 3){
      plat_log("delve2 replay expects at least one recording file\n", 0);
      return 1;
    }
    for (int i = 2; i < argc; ++i){
      int args[6] = {0};
      args[0] = (int)argv[i];
      int result = replay_play(argv[i]);
      if (result < 0) plat_log("delve2 replay %s: bad recording or region unavailable\n", args);
      if (!result) plat_log("delve2 replay %s: as recorded\n", args);
      else status = 1;
    }
    return status;
  }
  if (argc > 1 && streq(argv[1], "selftest")){
    plat_shared_touch();
    plat_shared_forget();
    plat_interrupt_take();
    return bench_selftest(argc - 2, argv + 2);
  }
  g_staff.loaded[0] = SIGN_NONE;
  g_staff.loaded[1] = SIGN_NONE;
  if (what != BENCH) audio_init();
  screen_open();
  /* Everything that is shared exists now; the processes may part. */
  plat_shared_touch();
  plat_shared_forget();
  if (what != BENCH) audio_start();
  crew_start();
  plat_interrupt_take();
  if (what == BENCH) status = bench_run(argc - 2, argv + 2);
  else {
    input_open();
    if (what == VISIT) play_visit(argc > 2 ? argv[2] : NULL);
    else play_run();
    input_close();
  }
  crew_stop();
  if (what != BENCH) audio_stop();
  screen_close();
  return status;
}
