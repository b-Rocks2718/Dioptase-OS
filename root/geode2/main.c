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
#include "sand.h"
#include "far.h"
#include "body.h"
#include "replay.h"
#include "sand.h"

#define PLAY 0
#define BENCH 1
#define SELFTEST 2
#define RATE 3
#define VISIT 4
#define END 5
#define REPLAY 6
#define KEEPTEST 9
#define WINTEST 10
#define STROLL 11
#define SAND 7
#define SUMS 8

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

/* A piece of the endless world instead: there the tiles lie in a ring, and rays go round. */
static int light_sand(int seed){
  sand_on = 1;
  blocks_use(SET_SAND);
  air_world(WORLD_ISLAND);
  for (int k = 0; k < 4; ++k) g_lighting->awake[k] = 256;
  while (air_day(256));
  return win_open(SB_SURFACE, (unsigned)seed, 175 + seed * 1000, -91 - seed * 700);
}

/* A number of the command line. */
static int number_of(char* s){
  int n = 0;
  int less = *s == '-';
  if (less) s += 1;
  while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
  return less ? -n : n;
}

/* geode2            play
 * geode2 rate       the same, with the number of pictures a second in a corner
 * geode2 sand SEED [X Z [FOES]]  a creative world of that seed at once, with the pictures a
 *                   second and the numbers of its window (win_news); with FOES a night in
 *                   survival among so many creatures
 * geode2 sandsum SEED    sums over some places of that land, to compare machines
 * geode2 replay FILE...  whether recordings of play come out the same here (replay.h)
 * geode2 end N      one of the two ends, for tests
 * geode2 visit N    how fast the game is before every lamp of world N, or of all
 * geode2 wintest N SEED
 *                   somebody runs about in the endless world until its window has moved N times,
 *                   and it is compared with new ones (s_wander.c)
 * geode2 stroll SEED X Z  runs from there for ten seconds, then as long in circles, and counts
 *                   how many pictures took one refresh, two, or more, and the same while
 *                   tiles were missing; the numbers go to stroll.dat
 * geode2 keeptest N how long it takes to save a world with N changed tiles, and to read it
 * geode2 bench      how fast the renderer is
 * geode2 selftest N [SEED]
 *                   whether its two versions draw the same, N views (bench.c); with a seed
 *                   in the land of the sandbox */
int main(int argc, char** argv){
  int times[6];
  int what = argc < 2 ? PLAY : streq(argv[1], "rate") ? RATE : streq(argv[1], "visit") ? VISIT : streq(argv[1], "end") ? END : streq(argv[1], "sand") ? SAND : streq(argv[1], "sandsum") ? SUMS : streq(argv[1], "replay") ? REPLAY : streq(argv[1], "bench") ? BENCH : streq(argv[1], "selftest") ? SELFTEST : streq(argv[1], "keeptest") ? KEEPTEST : streq(argv[1], "wintest") ? WINTEST : streq(argv[1], "stroll") ? STROLL : -1;
  int status = 0;
  if (what < 0){
    plat_log("geode2: a game about light, in blocks\n  geode2              play it\n  geode2 rate         play it, with the pictures a second in a corner\n  geode2 bench        how fast it draws\n  geode2 selftest N   compare both renderers in N views\n", 0);
    return 1;
  }
  int end = what == END ? (argc > 2 && argv[2][0] == '1' ? 1 : 2) : 0;
  int land = what == SAND;
  if (what == RATE || what == END || what == SAND){
    game_rate = what == END ? 0 : what == SAND ? 2 : 1;
    what = PLAY;
  }
  if (what == KEEPTEST){
    int args[6];
    args[0] = argc > 2 ? number_of(argv[2]) : 2000;
    args[5] = body_init() ? -1 : keep_test(9, args[0], args + 1);
    plat_log("geode2 keeptest: %d tiles, jiffies: all %d, a little %d, reading %d; %d KiB; %d (0: the same again)\n", args);
    keep_open(9, 1, NULL, 0);
    return args[5] != 0;
  }
  /* Until the other processes run and can be told to leave. */
  plat_interrupt_hold();
  fx_init();
  if (world_init() || win_init() || far_init() || light_init() || tables_init() || render_init() || textures_load(SET_STORY, "/geode2/data/textures.dat") || textures_load(SET_SAND, "/geode2/data/sand.dat") ||
      models_load("/geode2/data/models.dat") || icons_load("/geode2/data/icons.dat") || sand_icons_load("/geode2/data/sandicons.dat") || held_load("/geode2/data/held.dat") || book_load("/geode2/data/book.dat") || overlay_init() || body_init() || (what != SELFTEST && crew_init())){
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
    else if (land) game_sand(argc > 2 ? number_of(argv[2]) : 7, argc > 4 ? number_of(argv[3]) : 0, argc > 4 ? number_of(argv[4]) : 0, argc > 5 ? number_of(argv[5]) : 0);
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
  } else if (what == STROLL){
    static int late[32];
    game_rate = 2;
    if (argc > 4) game_stroll(number_of(argv[2]), number_of(argv[3]), number_of(argv[4]), late);
    /* And what the tiles have cost that came up meanwhile: tenths of a jiffy for each step. */
    late[24] = win_tiles();
    for (int i = 0; i < TILE_STEPS; ++i) late[12 + i] = win_spent(i) * 10 / fx_max(late[24], 1);
    plat_write_file("/geode2/stroll.dat", late, 128);
  } else if (what == WINTEST){
    game_rate = 1;
    status = game_wander(argc > 2 ? number_of(argv[2]) : 20, argc > 3 ? number_of(argv[3]) : 1) != 0;
    plat_write_file("/geode2/wintest.dat", &status, 4);
  } else if (what == SUMS){
    unsigned sums[SUM_WORDS];
    int n = sand_check(argc > 2 ? (unsigned)number_of(argv[2]) : 7u, sums);
    plat_write_file("/geode2/sums.dat", sums, n * 4);
    for (int i = 0; i < n; i += 3) plat_log("geode2 sandsum: %x %x %x\n", (int*)sums + i);
  } else if (what == VISIT) game_visit(argc > 2 ? number_of(argv[2]) : -1);
  else {
    if (what == SELFTEST && argc > 3 ? light_sand(number_of(argv[3])) : light_sampler(times)) return 1;
    if (what == BENCH) bench(times, 5);
    else status = bench_selftest(argc > 2 ? argv[2] : NULL);
  }
  if (what != SELFTEST) crew_stop();
  if (what == PLAY) audio_stop();
  if (what != SELFTEST && what != REPLAY) screen_close();
  return status;
}
