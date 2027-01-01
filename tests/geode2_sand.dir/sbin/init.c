/*
 * GEODE 2's sandbox in user mode as init, with no video, sound or input session.
 * The endless land is a function of its seed and the place, worked out in integers by the same
 * files on the development machine and here. First its blocks and its light in five places of
 * all three worlds are added up: the sums stand in geode2_sand.ok, as the development machine
 * prints them (tools/sand_ok.sh writes the file anew when the land has changed on purpose).
 * Then a world with many changes is saved and read again, somebody runs about, digs, builds and
 * lights lamps while three workers bring up tiles, and the window has to be the same as one that
 * is brought up new. Finally both renderers draw the same views of the land.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/geode2/game.h"
#include "../../../root/geode2/sand.h"
#include "../../../root/geode2/plat.h"
#include "../../../root/geode2/assets.h"
#include "../../../root/geode2/frame.h"
#include "../../../root/geode2/crew.h"
#include "../../../root/geode2/body.h"
#include "../../../root/geode2/bench.h"
#include "../../../root/geode2/win.h"
#include "../../../root/geode2/far.h"

#define SEED 7
#define SAVE_SLOT 9                  /* no world of a player is kept there */
#define CHANGED_TILES 300
#define WINDOW_MOVES 4               /* each a tile of 30 blocks */

/* Name the first failed allocation or file before the workers start. */
static int check(char* part, int result){
  if (!result) return 0;
  int args[2];
  args[0] = (int)part;
  args[1] = result;
  printf("***FAIL geode2 sandbox: %s expected 0, got %d\n", args);
  return 1;
}

/* Keep the measured time in the raw log, separate from the stable verdict. */
static void elapsed(char* part, unsigned begin){
  int args[2];
  args[0] = (int)part;
  args[1] = get_current_jiffies() - begin;
  printf("geode2 sandbox %s: %d jiffies\n", args);
}

/* Print the sums over the land for the comparison with the expected file. */
static int print_sums(void){
  static unsigned sums[SUM_WORDS];
  int n = sand_check(SEED, sums);
  if (n != SUM_WORDS){
    int args[2];
    args[0] = SUM_WORDS;
    args[1] = n;
    printf("***FAIL geode2 sandbox: expected %d sums over the land, got %d\n", args);
    return 1;
  }
  for (int i = 0; i < n; i += 3) printf("*** geode2 sandbox: blocks %x light %x words %x\n", (int*)sums + i);
  return 0;
}

/* Stands in for the picture of each tick: without one the ticks would be over before the
 * workers have had time for the tiles. */
static void pace(void){ sleep(3); }

/* The workers finish what they have begun before init goes on alone with the renderers. */
int main(void){
  unsigned start = get_current_jiffies();
  fx_init();
  if (check("world", world_init()) || check("window", win_init()) ||
      check("far land", far_init()) || check("light", light_init()) ||
      check("tables", tables_init()) || check("render", render_init()) ||
      check("textures.dat", textures_load(SET_STORY, "/geode2/data/textures.dat")) ||
      check("sand.dat", textures_load(SET_SAND, "/geode2/data/sand.dat")) ||
      check("models.dat", models_load("/geode2/data/models.dat")) ||
      check("icons.dat", icons_load("/geode2/data/icons.dat")) ||
      check("sandicons.dat", sand_icons_load("/geode2/data/sandicons.dat")) ||
      check("held.dat", held_load("/geode2/data/held.dat")) ||
      check("overlay", overlay_init()) || check("body", body_init()) ||
      check("crew", crew_init())) return 1;
  plat_shared_touch();
  plat_shared_forget();
  crew_start();
  elapsed("startup", start);
  unsigned begin = get_current_jiffies();
  int failed = print_sums();
  elapsed("land", begin);
  begin = get_current_jiffies();
  int took[5];
  failed |= check("a world of 300 changed tiles read again", keep_test(SAVE_SLOT, CHANGED_TILES, took));
  keep_open(SAVE_SLOT, 1, NULL, 0);
  elapsed("saving", begin);
  if (!failed) puts("*** geode2 sandbox: a world comes back as it was saved\n");
  begin = get_current_jiffies();
  wander_picture = pace;
  int wandered = check("a new world", sand_new(SAVE_SLOT, "TEST", SEED, SB_CREATIVE, SB_NORMAL)) ||
    check("windows that differ from new ones after a run", wander(WINDOW_MOVES, SEED, 0));
  sand_leave();
  elapsed("window", begin);
  crew_stop();
  if (!wandered) puts("*** geode2 sandbox: a window that has moved is like a new one\n");
  begin = get_current_jiffies();
  int differs = check("land for the renderers", bench_land(SEED)) || check("renderer comparison", bench_selftest("8"));
  elapsed("views", begin);
  if (!differs) puts("*** geode2 sandbox: assembly and C draw the same views\n");
  elapsed("total", start);
  failed |= wandered | differs;
  if (!failed) puts("***PASS geode2 sandbox\n");
  return failed;
}
