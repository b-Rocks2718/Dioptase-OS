/* The loop of the game on the machine: input, as many ticks as refreshes of the display
 * have passed, a picture; the title and the menu (menu.c) around it. */
#include "../crt/sys.h"
#include "game.h"
#include "plat.h"
#include "crew.h"
#include "menu.h"

#define TICKS_MOST 4                 /* ticks for one picture: below 15 a second time goes slower */

static int last_refresh;
int game_rate;

/* Last second's rate and busy time, then the last submitted sharing step. */
static void show_rate(struct Frame* f){
  static int since;
  static int shown;
  static int busy;
  static char text[12];
  int now = get_vga_frame_counter();
  if (now - since >= 60){
    int n = crew_shown() - shown;
    int each = (crew_busy() - busy) / fx_max(n, 1);
    n = n * 60 / (now - since);
    text[0] = (char)('0' + n / 10 % 10);
    text[1] = (char)('0' + n % 10);
    text[2] = ' ';
    text[3] = (char)('0' + each / 100 % 10);
    text[4] = (char)('0' + each / 10 % 10);
    text[5] = (char)('0' + each % 10);
    text[6] = 0;
    since = now;
    shown = crew_shown();
    busy = crew_busy();
  }
  text[6] = ' ';
  text[7] = (char)('0' + crew_detail());
  text[8] = 0;
  hud_text(f, 238, 4, text, 0);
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
  return fx_clamp(n, 1, TICKS_MOST);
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
      if ((in.pressed & IN_MENU) && !free_palette_open() && !book_open() && !home_spy_open()){
        if (menu_pause()) return;
        input_calm();
        last_refresh = get_vga_frame_counter();
        break;
      }
      game_tick(&in);
    }
    struct Frame* f = crew_frame();
    game_draw(f);
    if (game_rate) show_rate(f);
    crew_draw();
    audio_turn();
  }
}

/* How fast the whole game is: every world, asleep and awake, a while before each of its
 * lamps, turning round. The numbers go to a file: world, awake, lamp, pictures a second,
 * jiffies that drawing one took. A parallel detail.dat has the same
 * records. The last two words give the final and highest sharing step
 * submitted at that lamp. Non-lamp records keep both fields zero. */
#define VISIT 100                    /* ticks at a lamp */
#define VISITS_MAX 2000              /* five numbers each */
void game_visit(int only){
  static int numbers[VISITS_MAX];
  static int detail[VISITS_MAX];
  int count = 0;
  struct Input in;
  in.held = 0;
  in.pressed = 0;
  in.turn = 65536 / VISIT;
  in.look = 0;
  in.slot = 0;
  in.scroll = 0;
  for (int w = 0; w < WORLD_COUNT; ++w){
    if (w == WORLD_SAMPLER || (only >= 0 && w != only)) continue;
    for (int awake = 0; awake < 2; ++awake){
      save_new();
      st.pick = 3;
      st.world = w;
      st.worlds[w].suns = awake ? 15 : 0;
      st.worlds[w].lamps = ~0u;
      if (only >= 0) test_syscall(0);                                 /* a profile can begin here */
      int since = get_current_jiffies();
      if (realm_enter(w, MARK_START, 0)) continue;
      if (count + 5 <= VISITS_MAX){
        /* Lamp 0: how long it took to enter. */
        numbers[count] = w;
        numbers[count + 1] = awake;
        numbers[count + 2] = 0;
        numbers[count + 3] = 0;
        numbers[count + 4] = get_current_jiffies() - since;
        count += 5;
        /* And its parts, as lamps -1, -2 ... */
        for (int i = 0; i < REALM_PARTS && count + 5 <= VISITS_MAX; ++i, count += 5){
          numbers[count] = w;
          numbers[count + 1] = awake;
          numbers[count + 2] = -1 - i;
          numbers[count + 3] = 0;
          numbers[count + 4] = realm_took[i];
        }
      }
      for (int i = 0; i < g_mark_count && !plat_interrupted; ++i){
        struct Mark* m = &g_marks[i];
        if (m->kind != MARK_LAMP) continue;
        player_place(m->x + FIX_ONE, m->y, m->z, 0);
        pl.lamp = lamp_full();
        int shown = 0;
        int busy = 0;
        int peak = 0;
        for (int t = -30; t < VISIT;){
          if (t < 0){
            shown = crew_shown();
            busy = crew_busy();
          }
          int n = elapsed();
          for (; n > 0; --n, ++t) game_tick(&in);
          struct Frame* f = crew_frame();
          game_draw(f);
          crew_draw();
          if (t >= 0 && f->detail > peak) peak = f->detail;
        }
        if (count + 5 > VISITS_MAX) break;
        numbers[count] = w;
        numbers[count + 1] = awake;
        numbers[count + 2] = m->p[0];
        detail[count + 3] = crew_detail();
        detail[count + 4] = peak;
        numbers[count + 3] = (crew_shown() - shown) * 60 / VISIT;
        numbers[count + 4] = (crew_busy() - busy) / fx_max(crew_shown() - shown, 1);
        count += 5;
      }
    }
    for (int j = 0; j < count; j += 5){
      detail[j] = numbers[j];
      detail[j + 1] = numbers[j + 1];
      detail[j + 2] = numbers[j + 2];
    }
    if (plat_write_file("/geode2/visit.dat", numbers, count * 4))
      plat_log("geode2 visit cannot write /geode2/visit.dat, check disk space\n", NULL);
    if (plat_write_file("/geode2/detail.dat", detail, count * 4))
      plat_log("geode2 visit cannot write /geode2/detail.dat, check disk space\n", NULL);
  }
}

/* For tests: a game in which everything shines, at the end of it. */
void game_end(int which){
  save_new();
  st.pick = 3;
  st.gifts = 31;
  for (int w = 1; w < WORLD_COUNT; ++w) st.worlds[w].suns = 15;
  st.world = WORLD_RIND;
  pl.lamp = lamp_full();
  if (realm_enter(WORLD_RIND, MARK_START, 0)) return;
  game_ending(which);
  play();
}

void game_run(void){
  while (!plat_interrupted){
    int what = menu_title();
    if (what == MENU_QUIT) break;
    if (what == MENU_FREE_NEW) free_new(menu_free_seed);
    else if (what == MENU_FREE_GO_ON){
      if (free_load()) free_new(menu_free_seed);
    } else if (what == MENU_NEW) game_new(0);
    else if (what == MENU_FIRST) game_new(1);
    else if (save_read() == 0){
      int x = st.x;
      int y = st.y;
      int z = st.z;
      int yaw = st.yaw;
      int pitch = st.pitch;
      if (realm_enter(st.world, MARK_LAMP, HERE->lamp)) game_new(0);
      else {
        player_place(x, y, z, yaw);
        pl.pitch = pitch;
        pl.lamp = lamp_full();
      }
    } else game_new(0);
    play();
    crew_wait();
    save_write();
  }
}
