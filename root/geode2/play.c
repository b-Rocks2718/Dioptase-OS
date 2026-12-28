/* The loop of the game on the machine: input, as many ticks as refreshes of the display
 * have passed, a picture; the title and the menu (menu.c) around it. */
#include "../crt/sys.h"
#include "game.h"
#include "sand.h"
#include "s_mob.h"
#include "plat.h"
#include "crew.h"
#include "menu.h"
#include "s_lore.h"

#define TICKS_MOST 4                 /* ticks for one picture: below 15 a second time goes slower */

static int last_refresh;
int game_rate;                       /* 1: show pictures a second; 2: and what the window does */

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
  if (sand_on && game_rate > 1) for (int i = 0; i < 3; ++i) hud_text(f, 4, 16 + i * 10, win_news(i), 0);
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
      if ((in.pressed & IN_MENU) && !free_palette_open() && !book_open() && !home_spy_open() && !pack_open() && !map_open() && !lore_open()){
        if (menu_pause() && sand_may_leave()) return;
        input_calm();
        last_refresh = get_vga_frame_counter();
        break;
      }
      game_tick(&in);
      if (game_rate && in.key == 'o') test_syscall(0);                 /* a profile can begin here */
    }
    struct Frame* f = crew_frame();
    game_draw(f);
    if (game_rate) show_rate(f);
    crew_draw();
    if (sand_on && lore_wants()) lore_shot(crew_before());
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

void game_sand(int seed, int X, int Z, int foes){
  if (sand_new(SAND_SLOTS, "TEST", (unsigned)seed, foes ? SB_SURVIVAL : SB_CREATIVE, SB_NORMAL)) return;
  if (foes >= 100){
    game_rate = 1;
    guard_try((foes - 100) / 10, foes % 10);
  } else if (foes) mob_many(foes);
  if (X || Z) sand_travel(SB_SURFACE, X, 0, Z);
  play();
  crew_wait();
  sand_leave();
}

/* The picture that the test of the endless world draws in every tick. */
static void wander_draw(void){
  struct Frame* f = crew_frame();
  elapsed();
  game_draw(f);
  if (game_rate) show_rate(f);
  crew_draw();
}

/* For tests: s_wander.c, with the workers and pictures of a real game. */
int game_wander(int shifts, int seed){
  if (sand_new(SAND_SLOTS, "TEST", (unsigned)seed, SB_CREATIVE, SB_NORMAL)) return -1;
  wander_picture = wander_draw;
  int bad = wander(shifts, (unsigned)seed, 0);
  crew_wait();
  sand_leave();
  return bad;
}

void game_stroll(int seed, int X, int Z, int* out){
  if (sand_new(SAND_SLOTS, "TEST", (unsigned)seed, SB_CREATIVE, SB_NORMAL)) return;
  sand_travel(SB_SURFACE, X, 0, Z);
  wander_picture = wander_draw;
  static struct Input none;
  for (int i = 0; i < 60; ++i) game_tick(&none);
  stroll(600, out);
  /* So that somebody can read it. */
  for (int i = 0; i < 90 && !plat_interrupted; ++i) wander_draw();
  crew_wait();
  sand_leave();
}

void game_run(void){
  while (!plat_interrupted){
    int what = menu_title();
    if (what == MENU_QUIT) break;
    if (what == MENU_SAND){
      play();
      crew_wait();
      sand_leave();
      continue;
    }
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
