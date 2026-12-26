/* The title and the menu (menu.h). */
#include "../crt/sys.h"
#include "../crt/ps2.h"
#include "game.h"
#include "air.h"
#include "plat.h"
#include "crew.h"
#include "menu.h"
#include "icons.h"
#include "assets.h"

/* Where one looks at the island from behind the title. */
#define TITLE_X 7372800              /* 112.5 */
#define TITLE_Y 2490368              /* 38 */
#define TITLE_Z 8421376              /* 128.5 */

/* Settings and their file: six numbers and a sum. */
#define SETTINGS_NAME "/geode2/settings.dat"
static int music_level = 6;
static int effect_level = 6;
static int light_level;              /* how much the dark is lifted: 0 as it is meant */
int menu_free_seed = 104729;

static void use_settings(void){
  audio_levels(music_level, effect_level);
  air_lift(light_level);
}

void menu_settings_load(void){
  int v[7];
  if (plat_read_file(SETTINGS_NAME, v, 28) == 28 && v[6] == v[0] + v[1] * 3 + v[2] * 5 + v[3] * 7 + v[4] * 11 + v[5] * 13 + 77){
    input_speed = fx_clamp(v[0], 1, 9);
    input_invert = v[1] & 1;
    input_edge = v[2] & 1;
    music_level = fx_clamp(v[3], 0, 8);
    effect_level = fx_clamp(v[4], 0, 8);
    light_level = fx_clamp(v[5], 0, 8);
  }
  use_settings();
}

/* Write the mouse and audio settings with their checksum to SETTINGS_NAME. */
static void settings_save(void){
  int v[7];
  v[0] = input_speed;
  v[1] = input_invert;
  v[2] = input_edge;
  v[3] = music_level;
  v[4] = effect_level;
  v[5] = light_level;
  v[6] = v[0] + v[1] * 3 + v[2] * 5 + v[3] * 7 + v[4] * 11 + v[5] * 13 + 77;
  plat_write_file(SETTINGS_NAME, v, 28);
}

/* The next key press for a menu, after a refresh; 0 if there is none. */
static int menu_key(void){
  sleep(6);
  input_poll();
  return input_key();
}

/* A line of a menu, the chosen one with a crystal before it. */
static void line_at(struct Frame* f, int x, int y, char* text, int chosen){
  hud_text(f, x, y, text, chosen ? 0 : 4);
  if (chosen) hud_icon(f, ICON_MOTE, x - 22 + (fx_sin(g_ticks * 60) >> 15), y - 2, 0);
}

static void line(struct Frame* f, int y, char* text, int chosen){ line_at(f, 112, y, text, chosen); }

/* The settings have two columns: what it is, and how it is set. */
#define WHAT_X 52
#define HOW_X 242

/* A row of small boxes for a level. */
static void level(struct Frame* f, int y, int n, int most){
  for (int i = 0; i < most; ++i) hud_box(f, HOW_X + i * 8, y + 3, 6, 7, i < n ? 0x7CF : 0x433, 0);
}

/* Run the modal settings menu over the live world frame until dismissed, then save any changes. */
static void settings_menu(void){
  int at = 0;
  for (;;){
    int key = menu_key();
    if (key == KEY_UP || key == 'w') at = (at + 6) % 7;
    if (key == KEY_DOWN || key == 's') at = (at + 1) % 7;
    int by = (key == KEY_RIGHT || key == 'd' || key == KEY_ENTER || key == 'e' || key == ' ') - (key == KEY_LEFT || key == 'a');
    if (key) audio_effect(by ? SFX_MENU_PICK : SFX_MENU_MOVE, 120);
    if (by){
      if (at == 0) input_speed = fx_clamp(input_speed + by, 1, 9);
      if (at == 1) input_invert ^= 1;
      if (at == 2) input_edge ^= 1;
      if (at == 3) light_level = fx_clamp(light_level + by, 0, 8);
      if (at == 4) music_level = fx_clamp(music_level + by, 0, 8);
      if (at == 5) effect_level = fx_clamp(effect_level + by, 0, 8);
      use_settings();
    }
    if (key == KEY_BACKSPACE || key == 'm' || (at == 6 && by > 0) || plat_interrupted) break;
    g_ticks += 1;
    struct Frame* f = crew_frame();
    game_draw(f);
    f->flats = 0;
    f->box = 0;
    hud_dim(f, 0, 0, VIEW_W, VIEW_H, 3);
    line_at(f, WHAT_X, 42, "MOUSE", at == 0);
    level(f, 42, input_speed, 9);
    line_at(f, WHAT_X, 60, "MOUSE UPSIDE DOWN", at == 1);
    hud_text(f, HOW_X, 60, input_invert ? "ON" : "OFF", 0);
    line_at(f, WHAT_X, 78, "TURN AT THE EDGE", at == 2);
    hud_text(f, HOW_X, 78, input_edge ? "ON" : "OFF", 0);
    line_at(f, WHAT_X, 96, "LIGHT IN THE DARK", at == 3);
    level(f, 96, light_level, 8);
    line_at(f, WHAT_X, 114, "MUSIC", at == 4);
    level(f, 114, music_level, 8);
    line_at(f, WHAT_X, 132, "SOUND", at == 5);
    level(f, 132, effect_level, 8);
    line_at(f, WHAT_X, 160, "BACK", at == 6);
    crew_draw();
    audio_turn();
  }
  settings_save();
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
  int at = 0;
  /* All keys of the game wait in the menus' queue. */
  input_calm();
  audio_effect(SFX_MENU_OPEN, 150);
  for (;;){
    int key = menu_key();
    if (key == KEY_UP || key == 'w') at = (at + 2) % 3;
    if (key == KEY_DOWN || key == 's') at = (at + 1) % 3;
    if (key) audio_effect(SFX_MENU_MOVE, 120);
    if (key == KEY_BACKSPACE || key == 'm' || key == 'p') return 0;
    if (key == KEY_ENTER || key == 'e' || key == ' ' || key == KEY_CLICK_LEFT){
      audio_effect(SFX_MENU_PICK, 150);
      if (at == 0) return 0;
      if (at == 1) settings_menu();
      if (at == 2){
        crew_wait();
        save_write();
        return 1;
      }
    }
    if (plat_interrupted) return 1;
    struct Frame* f = crew_frame();
    game_draw(f);
    f->flats = 0;
    f->box = 0;
    hud_dim(f, 0, 0, VIEW_W, VIEW_H, 3);
    line(f, 80, "GO ON", at == 0);
    line(f, 102, "SETTINGS", at == 1);
    line(f, 124, "SAVE AND LEAVE", at == 2);
    if (!st.free) draw_found(f);
    crew_draw();
    audio_turn();
  }
}

/* The picture goes dark, for what takes a while. */
static void go_dark(void){
  for (int i = 1; i <= 16; i += 3){
    struct Frame* f = crew_frame();
    game_draw(f);
    f->flats = 0;
    f->box = 0;
    f->dark = i;
    crew_draw();
    audio_turn();
  }
  crew_wait();
}

/* Format a non-negative integer of up to six digits into decimal text. */
static void fmt_seed(char* out, int n){
  char rev[8];
  int k = 0;
  if (n < 0) n = 0;
  if (n > 999999) n %= 1000000;
  do {
    rev[k++] = (char)('0' + n % 10);
    n /= 10;
  } while (n > 0 && k < 6);
  for (int i = 0; i < k; ++i) out[i] = rev[k - 1 - i];
  out[k] = 0;
}

/* Submenu for free play: continue a saved island, start a new one with an editable seed, or go back. */
static int free_menu(void){
  int has = save_free_exists();
  int lines = has ? 3 : 2;
  int at = 0;
  int typed = 0;
  for (;;){
    int key = menu_key();
    int is_new = at == has;
    if (key == KEY_UP || key == 'w'){
      at = (at + lines - 1) % lines;
      typed = 0;
      audio_effect(SFX_MENU_MOVE, 100);
    } else if (key == KEY_DOWN || key == 's'){
      at = (at + 1) % lines;
      typed = 0;
      audio_effect(SFX_MENU_MOVE, 100);
    } else if (is_new && key >= '0' && key <= '9'){
      int d = key - '0';
      menu_free_seed = typed ? (menu_free_seed * 10 + d) % 1000000 : d;
      typed = 1;
      audio_effect(SFX_MENU_MOVE, 100);
    } else if (is_new && (key == KEY_LEFT || key == 'a')){
      menu_free_seed = (menu_free_seed + 999999) % 1000000;
      typed = 0;
      audio_effect(SFX_MENU_MOVE, 100);
    } else if (is_new && (key == KEY_RIGHT || key == 'd')){
      menu_free_seed = (menu_free_seed + 1) % 1000000;
      typed = 0;
      audio_effect(SFX_MENU_MOVE, 100);
    } else if (key == KEY_BACKSPACE){
      if (is_new && typed && menu_free_seed > 0){
        menu_free_seed /= 10;
        audio_effect(SFX_MENU_MOVE, 100);
      } else {
        audio_effect(SFX_MENU_BACK, 120);
        return 0;
      }
    } else if (key == KEY_ENTER || key == 'e' || key == ' ' || key == KEY_CLICK_LEFT){
      audio_effect(SFX_MENU_PICK, 150);
      if (has && at == 0){
        go_dark();
        return MENU_FREE_GO_ON;
      }
      if (is_new){
        go_dark();
        return MENU_FREE_NEW;
      }
      return 0;
    }
    if (plat_interrupted) return MENU_QUIT;
    g_ticks += 1;
    things_tick();
    sparks_tick();
    pl.yaw = 20000 + (fx_sin(g_ticks * 2 & ANGLE_MASK) >> 4);
    struct Frame* f = crew_frame();
    game_draw(f);
    f->flats = 0;
    f->box = 0;
    hud_dim(f, 0, 0, VIEW_W, VIEW_H, 4);
    int y = 92;
    if (has){
      line(f, y, "GO ON", at == 0);
      y += 22;
    }
    line(f, y, "NEW ISLAND", is_new);
    char num[8];
    fmt_seed(num, menu_free_seed);
    hud_text(f, 224, y, num, is_new ? 0 : 4);
    line(f, y + 22, "BACK", at == has + 1);
    crew_draw();
    audio_turn();
  }
}

/* Load the island behind the title camera and run the main menu loop until the player picks a mode or quits. */
int menu_title(void){
  int at = 0;
  int there = save_exists();
  int lines = there ? 5 : 4;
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
  for (;;){
    int key = menu_key();
    if (key == KEY_UP || key == 'w') at = (at + lines - 1) % lines;
    if (key == KEY_DOWN || key == 's') at = (at + 1) % lines;
    if (key) audio_effect(SFX_MENU_MOVE, 100);
    if (key == KEY_ENTER || key == 'e' || key == ' ' || key == KEY_CLICK_LEFT){
      int what = there ? at : at + 1;
      audio_effect(SFX_MENU_PICK, 150);
      if (what < 2) go_dark();
      if (what == 0) return MENU_GO_ON;
      if (what == 1) return there ? MENU_NEW : MENU_FIRST;
      if (what == 2){
        int res = free_menu();
        if (res) return res;
      }
      if (what == 3) settings_menu();
      if (what == 4) return MENU_QUIT;
    }
    if (plat_interrupted) return MENU_QUIT;
    turn += 1;
    g_ticks += 1;
    things_tick();
    sparks_tick();
    pl.yaw = 20000 + (fx_sin(turn * 2 & ANGLE_MASK) >> 4);
    struct Frame* f = crew_frame();
    game_draw(f);
    f->flats = 0;
    f->box = 0;
    hud_icon(f, ICON_TITLE, (VIEW_W - (int)(ICON_AT(ICON_TITLE)[0] & 0xFFFF)) / 2, 22, 0);
    hud_icon(f, ICON_TITLE_NINTH, (VIEW_W - (int)(ICON_AT(ICON_TITLE_NINTH)[0] & 0xFFFF)) / 2, 80, 0);
    int y = there ? 110 : 118;
    if (there){
      line(f, y, "GO ON", at == 0);
      y += 18;
    }
    line(f, y, "NEW GAME", at == there);
    line(f, y + 18, "FREE PLAY", at == there + 1);
    line(f, y + 36, "SETTINGS", at == there + 2);
    line(f, y + 54, "LEAVE", at == there + 3);
    hud_text(f, VIEW_W - hud_width("BY CLAUDE OPUS 5.6") - 6, 220, "BY CLAUDE OPUS 5.6", 3);
    crew_draw();
    audio_turn();
  }
}
