/* The loop of the game on the machine: input, as many beats as refreshes of the display have
 * passed, a picture; and the title and the menu around it. */
#include "../crt/sys.h"
#include "nightmare.h"
#include "../crt/string.h"
#include "realm.h"
#include "plat.h"
#include "crew.h"
#include "menu.h"
#include "book.h"
#include "evening.h"
#include "play.h"

#define BEATS_MOST 4                 /* for one picture: below 15 a second time goes slower */

int g_rate;
static int last_refresh;

int region_take(char* path, int dark){
  if (!plat_exists(path)) return -1;
  crew_region(path, dark);
  return g_region.head ? 0 : -1;
}

/* A number at the end of a text. */
static char* number(char* to, int n){
  char digits[12];
  int k = 0;
  if (n < 0){
    *to++ = '-';
    n = -n;
  }
  do {
    digits[k++] = (char)('0' + n % 10);
    n /= 10;
  } while (n);
  while (k) *to++ = digits[--k];
  return to;
}

/* Last second's rate, the time that drawing took, the rows of each process. */
static void show_rate(struct Frame* f){
  static int since;
  static int shown;
  static int busy;
  static char text[60];
  int now = get_vga_frame_counter();
  if (now - since >= 60){
    int n = crew_shown() - shown;
    char* t = number(text, n * 60 / (now - since));
    *t++ = ' ';
    t = number(t, (crew_busy() - busy) / fx_max(n, 1));
    for (int i = 0; i < 4; ++i){
      *t++ = ' ';
      t = number(t, crew_rows(i));
    }
    *t = 0;
    since = now;
    shown = crew_shown();
    busy = crew_busy();
  }
  hud_text(f, 200, 12, text, 0);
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

/* Play until the menu says that it is enough. */
static void play(void){
  struct Input in;
  input_calm();
  last_refresh = get_vga_frame_counter();
  while (!plat_interrupted){
    int n = elapsed();
    input_poll();
    for (int i = 0; i < n; ++i){
      input_tick(&in);
      if (in.pressed & (IN_MENU | IN_BOOK)){
        if (in.pressed & IN_BOOK){
          hud_beat(&in);
          book_show();
        } else if (menu_pause()) return;
        input_calm();
        last_refresh = get_vga_frame_counter();
        break;
      }
      game_beat(&in);
    }
    if (g_game_over){
      g_game_over = 0;
      return;
    }
    struct Frame* f = crew_frame();
    game_draw(f);
    if (g_rate) show_rate(f);
    crew_draw();
    audio_turn();
  }
}

void play_run(void){
  menu_settings_load();
  while (!plat_interrupted){
    int what = menu_title();
    if (what == MENU_QUIT) break;
    if (what == MENU_EVENING){
      if (evening_begin()) continue;
      play();
      evening_stop();
      crew_wait();
      continue;
    }
    if (what == MENU_GO_ON){
      if (game_go_on()) what = MENU_NEW;
    }
    if (what == MENU_NEW && game_new()) break;
    play();
    crew_wait();
    if (g_harder) nightmare_wake();
    save_write();
  }
}

/* ---- Measuring ---- */

static char report[6000];
static int length;
/* Append a string into the benchmark report buffer, truncating safely before its 6000-byte cap. */
static void say(char* s){ while (*s && length < 5900) report[length++] = *s++; }
/* Format an integer in decimal and append it to the benchmark report buffer. */
static void say_number(int n){
  char text[16];
  *number(text, n) = 0;
  say(text);
}

#define VISIT 90                     /* beats at a place */

/* Stay in each region through all its stops, even at an active exit. */
void play_visit(char* region){
  struct Input in;
  g_visiting = 1;
  files_ready();
  for (int r = 0; r < REGIONS; ++r){
    char* name = region_file[r];
    /* The name between the last stroke and the dot. */
    char* s = name + 13;
    if (region){
      int k = 0;
      while (region[k] && region[k] == s[k]) ++k;
      if (region[k] || s[k] != '.') continue;
    }
    save_new();
    st.flags = SAVED_STAFF | (r >= REGION_HOUSE ? SAVED_SEA | SAVED_WOOD : 0);
    st.known = 255;
    int began = get_current_jiffies();
    if (realm_enter(r, -1)) continue;
    say(name + 13);
    say(": up in ");
    say_number((get_current_jiffies() - began) / 3);
    say(" ms\n");
    for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX && !plat_interrupted; ++i){
      struct Thing* t = &g_region.things[i];
      if (t->kind != THING_BED && t->kind != THING_START && t->kind != THING_GOAL) continue;
      player_place(FROM_UNITS(t->x) + (t->kind == THING_BED ? 70000 : 0), FROM_UNITS(t->y), FROM_UNITS(t->z), 0);
      pl.flames = flames_most();
      pl.breath = breath_most();
      last_refresh = get_vga_frame_counter();
      int shown = 0;
      int busy = 0;
      int since = 0;
      for (int b = -20; b < VISIT;){
        int n = elapsed();
        if (b < 0){
          shown = crew_shown();
          busy = crew_busy();
          since = last_refresh;
        }
        in.held = 0;
        in.pressed = 0;
        in.turn = 65536 / VISIT;
        in.look = 0;
        in.hand_x = 0;
        in.hand_y = 0;
        in.scroll = 0;
        for (; n > 0; --n, ++b){
          pl.safe = 100;
          game_beat(&in);
        }
        struct Frame* f = crew_frame();
        game_draw(f);
        crew_draw();
        audio_turn();
      }
      int n = crew_shown() - shown;
      say("  ");
      say_number(i);
      say(t->kind == THING_BED ? " bed " : t->kind == THING_START ? " start " : " goal ");
      say_number(t->x / UNITS_PER_M);
      say(" ");
      say_number(t->y / UNITS_PER_M);
      say(" ");
      say_number(t->z / UNITS_PER_M);
      say(": ");
      say_number(n * 60 / fx_max(last_refresh - since, 1));
      say(" a second, ");
      say_number((crew_busy() - busy) / fx_max(n, 1));
      say(" jiffies\n");
    }
    plat_write_file("/delve2/visit.txt", report, length);
  }
  g_visiting = 0;
}
