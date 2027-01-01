/* The title and the pause as they run on the machine (menu.h): the pages are s_menu.c's. */
#include "../crt/sys.h"
#include "game.h"
#include "sand.h"
#include "plat.h"
#include "crew.h"
#include "menu.h"
#include "icons.h"

/* Where one looks at the island from behind the title. */
#define TITLE_X 7372800              /* 112.5 */
#define TITLE_Y 2490368              /* 38 */
#define TITLE_Z 8421376              /* 128.5 */

/* One tick of the pages, after a refresh. */
static int page_tick(void){
  static int last;
  struct Input in;
  while ((int)get_vga_frame_counter() == last) sleep(1);
  last = get_vga_frame_counter();
  input_poll();
  input_tick(&in);
  g_ticks += 1;
  if (sand_on) keep_tick();                                           /* whoever pauses has saved */
  return plat_interrupted ? PAGES_LEAVE : pages_tick(&in);
}

/* The picture behind a page: the game's, with nothing over it. */
static struct Frame* bare_picture(void){
  struct Frame* f = crew_frame();
  game_draw(f);
  f->flats = 0;
  f->box = 0;
  return f;
}

/* What has been found: as many stars as there are motes in this world, and the bow over
 * the lantern, which counts those of all worlds. */
static void draw_found(struct Frame* f){
  int all = 0;
  int have = 0;
  for (int i = 0; i < g_mark_count; ++i) all += g_marks[i].kind == MARK_MOTE;
  for (unsigned left = HERE->motes; left; left &= left - 1) have += 1;
  for (int i = 0; i < all; ++i) hud_icon(f, ICON_MOTE, 164 - all * 8 + i * 16, 168, i < have ? 0 : 6);
  hud_lantern(f);
}

int menu_pause(void){
  int what = PAGES_STAY;
  /* All keys of the game wait in the menus' queue. */
  input_calm();
  input_pages = 1;
  pages_open(PAGE_PAUSE, 0);
  while (what == PAGES_STAY){
    what = page_tick();
    struct Frame* f = bare_picture();
    hud_dim(f, 0, 0, VIEW_W, VIEW_H, 5);
    if (!st.free && pages_now() == PAGE_PAUSE) draw_found(f);
    pages_draw(f);
    crew_draw();
    audio_turn();
  }
  input_pages = 0;
  if (what == PAGES_GO_ON) return 0;
  if (sand_on){
    /* The place where one leaves is what one sees of this world in the list. */
    bare_picture();
    crew_draw();
    crew_wait();
    pages_shot(crew_picture());
  } else {
    crew_wait();
    save_write();
  }
  return 1;
}

/* The picture goes dark, for what takes a while. */
static void go_dark(void){
  for (int i = 1; i <= 16; i += 3){
    struct Frame* f = bare_picture();
    f->dark = i;
    crew_draw();
    audio_turn();
  }
  crew_wait();
}

/* Load the island behind the title camera and run the title until the player has chosen. */
int menu_title(void){
  int there = save_exists();
  /* Behind the title lies the island as it is in the game that waits: from the garden
   * over the house and the bay. */
  if (there) save_read();
  else save_new();
  st.free = 0;
  st.world = WORLD_ISLAND;
  if (realm_enter(WORLD_ISLAND, MARK_START, 0)) return MENU_QUIT;
  player_place(TITLE_X, TITLE_Y, TITLE_Z, 0);
  pl.pitch = 1100;
  game_title(NULL);
  audio_music(MUSIC_TITLE);
  int turn = 0;
  input_calm();
  input_pages = 1;
  pages_open(PAGE_TITLE, there);
  for (;;){
    int what = page_tick();
    if (what == PAGES_WORLD){
      go_dark();
      input_pages = 0;
      int how = pages_world();
      if (how <= 0) return how ? MENU_QUIT : MENU_SAND;
      input_pages = 1;                                                  /* the page asks something first */
      continue;
    }
    if (what != PAGES_STAY){
      input_pages = 0;
      if (what != PAGES_LEAVE) go_dark();
      return what == PAGES_LEAVE ? MENU_QUIT : what == PAGES_STORY ? MENU_GO_ON : there ? MENU_NEW : MENU_FIRST;
    }
    turn += 1;
    things_tick();
    sparks_tick();
    pl.yaw = 20000 + (fx_sin(turn * 2 & ANGLE_MASK) >> 4);
    struct Frame* f = bare_picture();
    pages_draw(f);
    if (pages_now() == PAGE_TITLE) hud_text(f, VIEW_W - hud_width("BY CLAUDE OPUS 5.6") - 6, 220, "BY CLAUDE OPUS 5.6", 3);
    crew_draw();
    audio_turn();
  }
}
