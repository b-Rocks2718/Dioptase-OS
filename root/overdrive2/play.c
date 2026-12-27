/* The loop of the game on the machine: input, as many beats as refreshes of the display have
 * passed, a picture. */
#include "../crt/sys.h"
#include "../crt/string.h"
#include "game.h"
#include "plat.h"
#include "crew.h"
#include "play.h"
#include "menu.h"
#include "hud.h"
#include "course.h"
#include "photo.h"
#include "ending.h"
#include "map.h"
#include "texture.h"
#include "figure.h"

#define BEATS_MOST 4                 /* for one picture: below 15 a second time goes slower */

static int last_refresh;

int region_take(char* path){
  if (!plat_exists(path)) return -1;
  audio_pad();                       /* the disk is busy for a while, the music must not notice */
  crew_wait();
  crew_region(path, 0);
  return g_region.head ? 0 : -1;
}

/* Refreshes since the last call, at least one. */
static int elapsed(void){
  int now = get_vga_frame_counter();
  while (now == last_refresh){
    sleep(1);
    now = get_vga_frame_counter();
  }
  int n = now - last_refresh;
  last_refresh = now;
  return fx_clamp(n, 1, BEATS_MOST);
}

/* Draw what has been put together, and keep it if it is a photograph. */
static void show(void){
  crew_draw();
  if (photo_wanted()){
    crew_wait();
    photo_develop(crew_picture());
  }
  audio_turn();
  /* Only the main process, and only while driving has stopped. Read the
   * open road first (the Coast on a new game), then the models in use.
   * A fault cannot be cut short. Stop starting new reads at four jiffies
   * to leave room for the last one, and cap even cache hits per picture. */
  if (menu_page() || map_is_open() || ending_runs() || photo_runs()){
    unsigned start = get_current_jiffies();
    for (int i = 0; i < 6; ++i){
      if (!picture_warm(1) && !figure_warm() && !picture_warm(0)) break;
      if (get_current_jiffies() - start >= 4) break;
    }
  }
}

/* Play until somebody has had enough. */
static void play(void){
  struct Input in;
  int page = 0;
  input_clear();
  last_refresh = get_vga_frame_counter();
  while (!plat_interrupted){
    for (int n = elapsed(); n > 0; --n){
      input_beat(&in);
      if (!course_beat(&in)) return;
      /* What was pressed in a page is not meant for the road. */
      if (menu_page() != page){
        page = menu_page();
        input_clear();
      }
      /* A photograph is drawn before anything else happens. */
      if (photo_wanted()) break;
    }
    struct Frame* f = crew_frame();
    course_draw(f);
    show();
  }
}

void play_run(void){
  if (course_open()){
    plat_log("overdrive2: no roads or no lines.txt under /overdrive2/data\n", NULL);
    return;
  }
  play();
  course_shut();
  crew_wait();
}

/* ---- Measuring ---- */

static char report[8000];
static int length;
static void say(char* s){ while (*s && length < 7900) report[length++] = *s++; }
static void say_number(int n){
  char text[16];
  number_text(text, n);
  say(text);
}

int play_drive(char* region, int seconds){
  struct Drive d;
  struct Input in;
  int r = 0;
  if (game_new()) return 1;
  while (region && r < REGIONS && !streq(g_region_file[r], region)) ++r;
  if (r == REGIONS || game_enter(r, 0)) return 1;
  int since = get_vga_frame_counter();
  int began = since;
  int shown = crew_shown();
  int busy = crew_busy();
  int slowest = 99;
  int first = shown;
  last_refresh = since;
  while (!plat_interrupted && last_refresh - began < seconds * 60){
    for (int n = elapsed(); n > 0; --n){
      drive_follow(&me.car, &d, 0, CRUISE);
      in.held = (d.gas ? IN_GAS : 0) | (d.brake ? IN_BRAKE : 0);
      in.pressed = 0;
      in.turn = d.steer ? d.steer : 1;
      game_beat(&in);
    }
    struct Frame* f = crew_frame();
    game_draw(f);
    show();
    if (last_refresh - since >= 180){
      int n = crew_shown() - shown;
      int rate = n * 60 / (last_refresh - since);
      slowest = fx_min(slowest, rate);
      say(region_name(g_region.edges[me.car.at.edge].name));
      say(" ");
      say_number(me.car.at.along >> 16);
      say(": ");
      say_number(rate);
      say(" a second, ");
      say_number((crew_busy() - busy) / fx_max(n, 1));
      say(" jiffies\n");
      since = last_refresh;
      shown = crew_shown();
      busy = crew_busy();
    }
  }
  say("all: ");
  say_number((crew_shown() - first) * 60 / fx_max(last_refresh - began, 1));
  say(" a second, slowest three seconds ");
  say_number(slowest);
  say("\n");
  crew_wait();
  plat_write_file("/overdrive2/drive.txt", report, length);
  return 0;
}
