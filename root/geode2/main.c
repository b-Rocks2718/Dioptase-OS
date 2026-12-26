/* GEODE 2: program start and end. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "geo.h"
#include "plat.h"
#include "assets.h"
#include "air.h"
#include "frame.h"
#include "crew.h"
#include "screen.h"
#include "worlds.h"
#include "bench.h"
#include "game.h"
#include "menu.h"
#include "body.h"
#include "replay.h"

#define PLAY 0
#define BENCH 1
#define SELFTEST 2
#define RATE 3
#define VISIT 4
#define END 5
#define REPLAY 6

/* The sampler world, all of it lit, for measuring the renderer or for comparing its two
 * versions; the times of the steps go to `times`. */
static int light_sampler(int* times){
  times[0] = get_current_jiffies();
  if (world_read("/geode2/data/sampler.geo")) return -1;
  times[1] = get_current_jiffies();
  crew_job(JOB_COLUMNS, 0, WORLD_W / FOUND_ROWS);
  times[2] = get_current_jiffies();
  air_world(WORLD_SAMPLER);
  times[3] = get_current_jiffies();
  for (int k = 0; k < 4; ++k) g_lighting->awake[k] = 256;
  while (air_day(256));
  for (int k = 0; k < 8; ++k) air_crystal(k, 256);
  while (air_step());
  times[4] = get_current_jiffies();
  light_begin();
  light_world();
  times[5] = get_current_jiffies();
  for (int i = 0; i < 5; ++i) times[i] = times[i + 1] - times[i];
  return 0;
}

/* A number of the command line, without a sign. */
static int number_of(char* s){
  int n = 0;
  while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
  return n;
}

/* geode2            play
 * geode2 rate       the same, with the number of pictures a second in a corner
 * geode2 replay FILE...  whether recordings of play come out the same here (replay.h)
 * geode2 end N      one of the two ends, for tests
 * geode2 visit N    how fast the game is before every lamp of world N, or of all
 * geode2 bench      how fast the renderer is
 * geode2 selftest N whether its two versions draw the same, N views (bench.c) */
int main(int argc, char** argv){
  int times[6];
  int what = argc < 2 ? PLAY : streq(argv[1], "rate") ? RATE : streq(argv[1], "visit") ? VISIT : streq(argv[1], "end") ? END : streq(argv[1], "replay") ? REPLAY : streq(argv[1], "bench") ? BENCH : streq(argv[1], "selftest") ? SELFTEST : -1;
  int status = 0;
  if (what < 0){
    plat_log("geode2: a game about light, in blocks\n  geode2              play it\n  geode2 rate         play it, with the pictures a second in a corner\n  geode2 bench        how fast it draws\n  geode2 selftest N   compare both renderers in N views\n", 0);
    return 1;
  }
  int end = what == END ? (argc > 2 && argv[2][0] == '1' ? 1 : 2) : 0;
  if (what == RATE || what == END){
    game_rate = what == RATE;
    what = PLAY;
  }
  /* Until the other processes run and can be told to leave. */
  plat_interrupt_hold();
  fx_init();
  if (world_init() || light_init() || tables_init() || render_init() || textures_load("/geode2/data/textures.dat") ||
      models_load("/geode2/data/models.dat") || icons_load("/geode2/data/icons.dat") || held_load("/geode2/data/held.dat") || book_load("/geode2/data/book.dat") || overlay_init() || body_init() || (what != SELFTEST && crew_init())){
    plat_shared_forget();
    plat_log("geode2: cannot start; are the files of /geode2/data there?\n", 0);
    return 1;
  }
  if (what == PLAY) audio_init();
  if (what != SELFTEST && what != REPLAY) screen_open();
  /* Everything that is shared exists now; the processes may part. */
  plat_shared_touch();
  plat_shared_forget();
  if (what == PLAY) audio_start();
  if (what != SELFTEST) crew_start();
  plat_interrupt_take();
  if (what == PLAY){
    menu_settings_load();
    input_open();
    if (end) game_end(end);
    else game_run();
    input_close();
  } else if (what == REPLAY){
    crew_prompt = 1;
    for (int i = 2; i < argc; ++i){
      int args[3];
      int since = get_current_jiffies();
      args[0] = (int)argv[i];
      args[1] = replay_play(argv[i]);
      args[2] = get_current_jiffies() - since;
      plat_log(args[1] ? "geode2: %s: another game before tick %d (-1: cannot be read), %d jiffies\n" : "geode2: %s: as recorded, %d, %d jiffies\n", args);
      if (args[1]) status = 1;
      /* The shell wipes the screen when a program has ended. A script reads this instead. */
      plat_write_file("/geode2/replay.dat", args + 1, 8);
    }
  } else if (what == VISIT) game_visit(argc > 2 ? number_of(argv[2]) : -1);
  else {
    if (light_sampler(times)) return 1;
    if (what == BENCH) bench(times, 5);
    else status = bench_selftest(argc > 2 ? argv[2] : NULL);
  }
  if (what != SELFTEST) crew_stop();
  if (what == PLAY) audio_stop();
  if (what != SELFTEST && what != REPLAY) screen_close();
  return status;
}
