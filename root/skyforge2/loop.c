/* The loop of the game on the machine: input, as many beats as refreshes of the display have passed, a picture. */
#include "../crt/sys.h"
#include "game.h"
#include "plat.h"
#include "crew.h"
#include "loop.h"
#include "course.h"
#include "menu.h"
#include "hud.h"
#include "save.h"

#define BEATS_MOST 4                 /* for one picture: below 15 a second time goes slower */

static int last_refresh;

/* The untouched land, unpacked by all processes together. */
void course_land(void){
  audio_pad();
  crew_unpack();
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

/* Beats and submission use the free bank. A page transition drains any
 * previous gameplay or menu order before producing a new page. */
void loop_run(void){
  struct Input in;
  int page = 0;
  if (course_open()){
    plat_log("skyforge2: no land under /skyforge2/data\n", NULL);
    return;
  }
  input_clear();
  last_refresh = get_vga_frame_counter();
  while (!plat_interrupted){
    for (int n = elapsed(); n > 0; --n){
      if (g_slow && g_slow-- % 3) continue;
      input_beat(&in);
      /* A menu action may unpack dirty map blocks or replace a map
       * photograph inside course_beat, before we see the new page. */
      if (menu_page() && in.pressed) crew_wait();
      if (!course_beat(&in)){
        crew_wait();
        course_shut();
        return;
      }
      /* What was pressed in a page is not meant for the wings. */
      if (menu_page() != page){
        crew_wait();
        page = menu_page();
        input_clear();
      }
    }
    course_draw(crew_frame());
    crew_draw();
    audio_turn();
  }
  crew_wait();
  course_shut();
}

/* ---- Measuring ---- */

static char report[8000];
static int length;
/* Text for the report at the end; what does not fit is left out. */
static void say(char* s){ while (*s && length < 7900) report[length++] = *s++; }
/* The same for a number. */
static void say_number(int n){
  char text[16];
  number_text(text, n);
  say(text);
}

/* Eight places all over the land, one after the other, with some work on the way. */
static short round[8][3] = {{1700, 4000, 40}, {2600, 4000, 14}, {3700, 4000, 60}, {4400, 2300, 20}, {6900, 3500, 50}, {5400, 6300, 60}, {3000, 5900, 30}, {1500, 7000, 60}};

int loop_fly(int seconds, int kept){
  struct Input in;
  save_new();
  if (kept) save_read();
  course_land();
  if (kept) save_land_read();
  game_begin();
  if (kept){
    save_land_wake();
    say("squares of the land that have been changed: ");
    say_number(save_land_kept());
    say("\n");
  }
  game_place(M(1250), M(3420), M(90), DEGREES(48));
  int since = get_vga_frame_counter(), began = since;
  int shown = crew_shown(), first = shown, slowest = 99, goal = 0;
  last_refresh = since;
  while (!plat_interrupted && last_refresh - began < seconds * 60){
    for (int n = elapsed(); n > 0; --n){
      struct Bird* b = &me.bird;
      int dx = M(round[goal][0]) - b->x, dy = M(round[goal][1]) - b->y;
      if (fx_hypot(dx, dy) < M(80)) goal = (goal + 1) & 7;
      int off = fx_turn(b->yaw, fx_atan2(dy, dx));
      int rise = land_surface(b->x + BYDIR(M(60), fx_cos(b->yaw)), b->y + BYDIR(M(60), fx_sin(b->yaw))) + M(round[goal][2]) - b->z - b->climb * 90;
      in.pressed = 0;
      in.held = (off > DEGREES(3) - b->bank / 6 ? IN_LEFT : off < -DEGREES(3) - b->bank / 6 ? IN_RIGHT : 0) | (rise > M(1) ? IN_UP : rise < -M(1) ? IN_DOWN : 0);
      game_beat(&in);
    }
    game_draw(crew_frame());
    crew_draw();
    audio_turn();
    if (last_refresh - since >= 180){
      int rate = (crew_shown() - shown) * 60 / (last_refresh - since);
      slowest = fx_min(slowest, rate);
      say_number(me.bird.x >> 16);
      say(" ");
      say_number(me.bird.y >> 16);
      say(" ");
      say_number(me.bird.above >> 16);
      say(" m up: ");
      say_number(rate);
      say(" a second; wet ");
      say_number(g_wet_cells);
      say("\n");
      since = last_refresh;
      shown = crew_shown();
    }
  }
  say("all: ");
  say_number((crew_shown() - first) * 60 / fx_max(last_refresh - began, 1));
  say(" a second, slowest three seconds ");
  say_number(slowest);
  say("\n");
  crew_wait();
  plat_write_file("/skyforge2/fly.txt", report, length);
  return 0;
}
