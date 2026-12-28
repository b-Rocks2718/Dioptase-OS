/*
 * OVERDRIVE 2 deterministic simulation and renderer check on the Dioptase machine.
 *
 * Runs check_run() across all seven regions (1,500 beats each) without drawing
 * or audio, printing one checksum line per region to compare against the host
 * baseline in tests/overdrive2_guest.ok. Then the same for one lap of the Grand
 * Prix with all twelve cars on two tracks (check_prix): Cape Round, which has
 * ramps, a leap and a short cut, and Signal Street, where trams cross the road
 * and the drivers have to give way to them. Then renders three live region views
 * (coast, pass, ring) twice -- once through pure C span.c (draw_reference = 1)
 * and once through assembly span.s (draw_reference = 0) -- verifying bit-exact
 * pixel agreement on Dioptase.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/crt/string.h"
#include "../../../root/overdrive2/game.h"
#include "../../../root/overdrive2/check.h"
#include "../../../root/overdrive2/gp.h"
#include "../../../root/overdrive2/figure.h"
#include "../../../root/overdrive2/texture.h"
#include "../../../root/overdrive2/hud.h"
#include "../../../root/overdrive2/plat.h"
#include "../../../root/overdrive2/span.h"

#define CHECK_BEATS 1500
#define CHECK_REGIONS 7
#define RACE_BEATS 3100              /* the grid, the countdown, once round */
#define CHECK_TRACKS 2
#define VIEW_PIXELS 75520            /* VIEW_W * VIEW_H */
#define CHECK_VIEWS 3

static struct Frame frame;
static unsigned short pic_c[VIEW_PIXELS];
static unsigned short pic_s[VIEW_PIXELS];
static unsigned short depth_buf[VIEW_PIXELS];

/* Map a region file directly in single-process guest mode (no crew workers). */
int region_take(char* path){
  int bytes = 0;
  void* file = plat_map_file(path, &bytes);
  return region_take_over(file, bytes);
}

/* Hash a rendered frame buffer in row order. */
static unsigned hash_pic(unsigned short* p){
  unsigned sum = 0;
  for (int i = 0; i < VIEW_PIXELS; ++i) sum = sum * 31u + p[i];
  return sum;
}

/* Draw one live region view through pure C span.c (draw_reference = 1) and
 * through assembly span.s (draw_reference = 0), verifying bit-exact pixels. */
static int check_view(int region){
  if (game_enter(region, 0)) return 1;
  g_beats = 120;
  game_draw(&frame);

  fill_words((unsigned*)pic_c, 0, VIEW_PIXELS / 2);
  fill_words((unsigned*)depth_buf, 0, VIEW_PIXELS / 2);
  g_pic = pic_c;
  g_deep = depth_buf;
  draw_reference = 1;
  picture_draw(&frame, 0, VIEW_H);

  fill_words((unsigned*)pic_s, 0, VIEW_PIXELS / 2);
  fill_words((unsigned*)depth_buf, 0, VIEW_PIXELS / 2);
  g_pic = pic_s;
  g_deep = depth_buf;
  draw_reference = 0;
  picture_draw(&frame, 0, VIEW_H);

  unsigned sum_c = hash_pic(pic_c);
  unsigned sum_s = hash_pic(pic_s);
  int diff = -1;
  for (int i = 0; i < VIEW_PIXELS; ++i){
    if (pic_c[i] != pic_s[i]){
      diff = i;
      break;
    }
  }
  if (diff >= 0){
    int args[5];
    args[0] = (int)g_region_file[region];
    args[1] = diff % VIEW_W;
    args[2] = diff / VIEW_W;
    args[3] = (int)sum_c;
    args[4] = (int)sum_s;
    printf("***FAIL overdrive2 guest: view %s span.c vs span.s differ at (%d,%d) (%08x vs %08x)\n", args);
    return 1;
  }
  int args[2];
  args[0] = (int)g_region_file[region];
  args[1] = (int)sum_s;
  printf("overdrive2: view %s agrees (%08x)\n", args);
  return 0;
}

/* One lap of a race. The number of a track may change, its file does not. */
static int check_track(char* file){
  int track = 0;
  int args[3];
  args[0] = (int)file;
  while (track < TRACKS && !streq(g_tracks[track].file, file)) ++track;
  unsigned start = get_current_jiffies();
  unsigned sum = track < TRACKS ? check_prix(track, RACE_BEATS) : 0u;
  if (!sum){
    args[1] = (int)file;
    printf("***FAIL overdrive2 guest: cannot race on %s (is data/%s.road there, with a lap in it?)\n", args);
    return 1;
  }
  args[1] = RACE_BEATS;
  args[2] = (int)(get_current_jiffies() - start);
  printf("overdrive2: %s %d beats in %d jiffies\n", args);
  args[2] = (int)sum;
  printf("*** overdrive2: %s %d %08x\n", args);
  return 0;
}

int main(void){
  unsigned t0 = get_current_jiffies();
  fx_init();
  glow_init();
  if (figures_load() || pictures_load("/overdrive2/data/pictures.tex") ||
      draw_init() || picture_init() || icons_load("/overdrive2/data/icons.dat") ||
      game_new()){
    puts("***FAIL overdrive2 guest: cannot load assets or allocate buffers\n");
    return 1;
  }
  plat_shared_touch();
  plat_shared_forget();

  int failed = 0;
  for (int r = 0; r < CHECK_REGIONS; ++r){
    unsigned start = get_current_jiffies();
    unsigned sum = check_run(r, CHECK_BEATS);
    unsigned took = get_current_jiffies() - start;
    if (!sum){
      int args[1];
      args[0] = (int)g_region_file[r];
      printf("***FAIL overdrive2 guest: cannot run region %s\n", args);
      failed = 1;
      continue;
    }
    int targs[3];
    targs[0] = (int)g_region_file[r];
    targs[1] = CHECK_BEATS;
    targs[2] = (int)took;
    printf("overdrive2: %s %d beats in %d jiffies\n", targs);

    int args[3];
    args[0] = (int)g_region_file[r];
    args[1] = CHECK_BEATS;
    args[2] = (int)sum;
    printf("*** overdrive2: %s %d %08x\n", args);
  }

  static char* tracks[CHECK_TRACKS];
  tracks[0] = "gp_test";
  tracks[1] = "gp_signal";
  for (int t = 0; t < CHECK_TRACKS; ++t) failed |= check_track(tracks[t]);

  static int view_regions[CHECK_VIEWS] = {REGION_COAST, REGION_PASS, REGION_RING};
  unsigned vstart = get_current_jiffies();
  for (int v = 0; v < CHECK_VIEWS; ++v) failed |= check_view(view_regions[v]);
  int vargs[2];
  vargs[0] = (int)(get_current_jiffies() - vstart);
  vargs[1] = (int)(get_current_jiffies() - t0);
  printf("overdrive2: 3 views checked in %d jiffies (total %d jiffies)\n", vargs);

  if (!failed){
    puts("*** overdrive2: assembly and C draw the same views\n");
    puts("***PASS overdrive2 guest\n");
  }
  return failed;
}
