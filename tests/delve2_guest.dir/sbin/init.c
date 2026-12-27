/* DELVE 2 in user mode as init. Verify the host recordings without drawing,
 * then give both span implementations the same few views. Workers and sound
 * are never started. Timing goes only to the raw log. */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/delve2/game.h"
#include "../../../root/delve2/figure.h"
#include "../../../root/delve2/plat.h"
#include "../../../root/delve2/crew.h"
#include "../../../root/delve2/bench.h"
#include "../../../root/delve2/replay.h"

/* Keep checking other tours after a mismatch to expose regional differences. */
static int check(char* path){
  unsigned start = get_current_jiffies();
  int at = replay_play(path);
  int args[2];
  args[0] = (int)path;
  args[1] = at - 1;
  if (!at) args[1] = get_current_jiffies() - start;
  if (at < 0) printf("***FAIL delve2: cannot read %s or enter its region\n", args);
  else if (at) printf("***FAIL delve2: %s differs after %d beats\n", args);
  else printf("delve2: %s as recorded, %d jiffies\n", args);
  return at != 0;
}

/* Use the regular game loader and renderer initialization, without an input session. */
int main(void){
  fx_init();
  glow_init();
  figures_load();
  if (pictures_load("/delve2/data/pictures.tex") || draw_init() || clip_init() || picture_init() || crew_init()){
    puts("***FAIL delve2 guest: cannot load pictures or allocate renderer buffers\n");
    return 1;
  }
  icons_load("/delve2/data/icons.dat");
  plat_shared_touch();
  plat_shared_forget();
  int failed = check("/records/home.rep");
  failed |= check("/records/mine.rep");
#ifdef DELVE2_ALL
  failed |= check("/records/halls.rep");
#endif
  failed |= check("/records/sea.rep");
#ifdef DELVE2_ALL
  failed |= check("/records/wood.rep");
  failed |= check("/records/house.rep");
#endif
  failed |= check("/records/small.rep");
  if (!failed) puts("*** delve2: host recordings agree on the guest\n");
  char* views[2];
  views[0] = "mine";
  views[1] = "4";
  if (bench_selftest(2, views)){
    puts("***FAIL delve2 guest: mine selftest failed\n");
    return 1;
  }
  puts("*** delve2: assembly and C draw the same views\n");
  if (!failed) puts("***PASS delve2 guest\n");
  return failed;
}
