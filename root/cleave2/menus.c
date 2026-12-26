/* Lists of lines to choose from; see menus.h. */
#include "../crt/ps2.h"
#include "fx.h"
#include "audio.h"
#include "game.h"
#include "hud.h"
#include "input.h"
#include "regions.h"
#include "save.h"
#include "view.h"
#include "menus.h"

#define LINE 64

int menu_panel[4];

static char lines[MENU_MAX][LINE];
static int is_open[MENU_MAX];
static int top;
static int pitch;
static int count;
static int marked;

static int pointing;                 /* the mouse is used and not the keys */
static int from_x;                   /* where the pointer was when it was not */
static int from_y;
#define NUDGE 8                      /* pixels it may move by accident */

/* Darken a rectangle of the picture, in cells, behind the next list. */
static void panel(int col, int row, int cols, int rows){
  menu_panel[0] = col;
  menu_panel[1] = row;
  menu_panel[2] = cols;
  menu_panel[3] = rows;
}

/* Write one line of the list. */
static void draw(int i){
  int row = top + i * pitch;
  int n = 0;
  while (lines[i][n]) n++;
  int col = (HUD_COLS - n) >> 1;
  int ink = !is_open[i] ? INK_DIM : (i == marked ? INK_WHITE : INK_GREY);
  hud_wipe(row, row + 2);
  hud_text(col, row, ink, lines[i]);
  if (i != marked || !is_open[i]) return;
  hud_fill(col - 3, row + 1, 1, 1, TILE_GEM + 1, INK_TEAL);
  hud_fill(col + n + 2, row + 1, 1, 1, TILE_GEM + 1, INK_AMBER);
}

void menu_begin(int row, int step, int n, int sel){
  top = row;
  pitch = step;
  count = fx_min(n, MENU_MAX);
  panel(24, row - 2, 32, n * step + 3);
  marked = sel;
  for (int i = 0; i < count; i++){
    lines[i][0] = 0;
    is_open[i] = 1;
  }
}

void menu_line(int i, int open, char* text){
  int n = 0;
  while (text[n] && n < LINE - 1){
    lines[i][n] = text[n];
    n++;
  }
  lines[i][n] = 0;
  is_open[i] = open;
  draw(i);
}

/* Move the mark to line i. */
static void mark(int i){
  if (i == marked) return;
  int was = marked;
  marked = i;
  draw(was);
  draw(i);
  audio_effect(SOUND_MOVE, 160, 0);
}

/* Move the mark to the next open line in a direction, around the end. */
static void step(int by){
  int i = marked;
  for (int k = 0; k < count; k++){
    i = (i + by + count) % count;
    if (is_open[i]) break;
  }
  mark(i);
}

void menu_let_go(void){
  pointing = 0;
  input_point(&from_x, &from_y);
  hud_pointer(0, 0, 0);
}

/* Mark the line the pointer is on, if it has moved. */
static void point(void){
  int x;
  int y;
  if (!input_point(&x, &y)) return;
  if (!pointing && fx_abs(x - from_x) + fx_abs(y - from_y) < NUDGE) return;
  pointing = 1;
  hud_pointer(1, x, y);
  int i = (y - top * 8 + pitch * 4 - 8) / (pitch * 8);
  if (y < top * 8 - 24 || i >= count) return;
  if (is_open[fx_max(i, 0)]) mark(fx_max(i, 0));
}

int menu_choose(int* change){
  input_calm();
  if (!pointing) menu_let_go();
  while (1){
    int key;
    game_backdrop();
    input_poll();
    point();
    while ((key = input_key()) != 0){
      if (key != KEY_CLICK_LEFT && key != KEY_CLICK_RIGHT) menu_let_go();
      if (key == KEY_UP || key == 'w') step(-1);
      else if (key == KEY_DOWN || key == 's') step(1);
      else if (key == KEY_BACKSPACE || key == 'p' || key == KEY_CLICK_RIGHT){
        audio_effect(SOUND_BACK, 200, 0);
        return MENU_BACK;
      } else if (change && (key == KEY_LEFT || key == 'a' || key == KEY_RIGHT || key == 'd')){
        *change = key == KEY_LEFT || key == 'a' ? -1 : 1;
        audio_effect(SOUND_MOVE, 200, 0);
        return marked;
      } else if ((key == KEY_ENTER || key == ' ' || key == 'e' || key == KEY_CLICK_LEFT) && is_open[marked]){
        if (change) *change = 0;
        audio_effect(SOUND_PICK, 200, 0);
        return marked;
      }
    }
  }
}

void menu_end(void){ hud_wipe(top, fx_min(top + count * pitch, HUD_ROWS)); }

void menu_apply(void){
  input_speed = save.mouse;
  input_invert = save.invert;
  input_edge = save.edge;
  audio_levels(save.voice, save.music, save.effects);
}

char* menu_time(char* to, int ticks){
  int s = ticks / 60;
  to = hud_put_int(to, s / 60, 1);
  to = hud_put(to, ":");
  return hud_put_int(to, s % 60, 2);
}

/* A settings line: its name, padded, and a value. A level is drawn as marks. */
static void setting(int i, char* name, int value, int most){
  char text[LINE];
  char* p = hud_put(text, name);
  while (p < text + 22) *p++ = ' ';
  *p = 0;
  if (most == 1) p = hud_put(p, value ? "on" : "off");
  else {
    for (int k = 1; k <= most; k++) *p++ = k <= value ? '|' : '.';
    *p = 0;
  }
  while (p < text + 32) *p++ = ' ';
  *p = 0;
  menu_line(i, 1, text);
}

#define SETTINGS 10

/* Write line i of the settings with its present value. */
static void show_setting(int i){
  if (i == 0) setting(i, "mouse speed", save.mouse, 9);
  else if (i == 1) setting(i, "mouse upside down", save.invert, 1);
  else if (i == 2) setting(i, "turn at window edge", save.edge, 1);
  else if (i == 3) setting(i, "voice", save.voice, 8);
  else if (i == 4) setting(i, "music", save.music, 8);
  else if (i == 5) setting(i, "effects", save.effects, 8);
  else if (i == 6) setting(i, "subtitles", save.subtitles, 1);
  else if (i == 7) setting(i, "pictures per second", save.rate, 1);
  else menu_line(i, i == SETTINGS - 1, i == SETTINGS - 1 ? "done" : "");
}

/* The value after `by` steps from v: Enter goes around, the arrows stop. */
static int stepped(int v, int by, int lo, int hi){
  if (by) return fx_clamp(v + by, lo, hi);
  return v == hi ? lo : v + 1;
}

void menu_settings(void){
  int sel = 0;
  int by = 0;
  menu_begin(18, 3, SETTINGS, 0);
  panel(18, 10, 44, 42);
  hud_spaced(12, INK_TEAL, "SETTINGS");
  for (int i = 0; i < SETTINGS; i++) show_setting(i);
  while (1){
    sel = menu_choose(&by);
    if (sel == MENU_BACK || (sel == SETTINGS - 1 && !by)) break;
    if (sel == 0) save.mouse = stepped(save.mouse, by, 1, 9);
    else if (sel == 1) save.invert = !save.invert;
    else if (sel == 2) save.edge = !save.edge;
    else if (sel == 3) save.voice = stepped(save.voice, by, 0, 8);
    else if (sel == 4) save.music = stepped(save.music, by, 0, 8);
    else if (sel == 5) save.effects = stepped(save.effects, by, 0, 8);
    else if (sel == 6) save.subtitles = !save.subtitles;
    else if (sel == 7) save.rate = !save.rate;
    show_setting(sel);
    menu_apply();
  }
  save_store();
  menu_end();
  hud_wipe(12, 14);
}

/* What the realms are called: what one says to somebody who has to wait. */
static char* realm_name[REALMS] = {"BE RIGHT WITH YOU", "AFTER YOU", "ANY MOMENT NOW", "ONE MOMENT", "BACK IN FIVE", "COMMON GROUND", "NO, AFTER YOU"};
#define PLACES 23                    /* rooms to a page, at most */

/* The rooms of a realm that somebody has been to, in the order one meets them.
 * Returns their number. */
static int places_of(int realm, int* out){
  int n = 0;
  for (int i = 0; i < region_count && n < PLACES; i++){
    int r = region_order[i];
    if (region_list[r].realm == realm && region_list[r].title[0] && save_bit(save.been, r)) out[n++] = r;
  }
  return n;
}

/* Whether there is still something to find in a room. */
static int something_left(int region){
  int finds = region_list[region].finds;
  return (world_memory[region] & finds) != finds;
}

int menu_places(int here){
  int rooms[PLACES];
  int page = region_list[here].realm;
  int first = 1;
  int out = -2;
  while (out == -2){
    int by = 0;
    int n = places_of(page, rooms);
    int sel = n;
    for (int i = 0; i < n; i++) if (first && rooms[i] == here) sel = i;
    first = 0;
    hud_spaced(7, INK_TEAL, realm_name[page]);
    hud_text(12, 7, INK_AMBER, "<");
    hud_text(67, 7, INK_AMBER, ">");
    menu_begin(11, 2, n + 1, sel);
    panel(8, 5, 64, 48);
    for (int i = 0; i < n; i++){
      char text[LINE];
      char* p = hud_put(text, region_list[rooms[i]].title);
      if (something_left(rooms[i])) hud_put(p, "  ?");
      menu_line(i, 1, text);
    }
    menu_line(n, 1, "stay here");
    sel = menu_choose(&by);
    if (sel == MENU_BACK || (!by && sel == n)) out = -1;
    else if (!by) out = rooms[sel];
    else do page = (page + by + REALMS) % REALMS; while (!places_of(page, rooms));
    menu_end();
    hud_wipe(7, 9);
  }
  return out;
}

/* Pairs of a key and what it does, for the page of the controls. */
static char* control_text[20] = {
  "W A S D", "walk",
  "mouse", "look; at the window's edge it keeps turning",
  "arrow keys", "look, without a mouse",
  "left button, Q, 1", "open the teal end of the cleft",
  "right button, R, 2", "open the amber end",
  "E, F or Enter", "pick up a box, put it down, press a button",
  "Space", "jump; tear loose",
  "Tab or C", "look through the other one's eyes",
  "P or Backspace", "pause: settings, a hint, start again",
  "Esc", "closes the emulator; progress is not kept"
};

void menu_controls(void){
  hud_spaced(12, INK_TEAL, "CONTROLS");
  for (int i = 0; i < 10; i++){
    char* key = control_text[i*2];
    int n = 0;
    while (key[n]) n++;
    hud_text(24 - n, 16 + i * 3, INK_AMBER, key);
    hud_text(27, 16 + i * 3, INK_WHITE, control_text[i*2+1]);
  }
  menu_begin(47, 3, 1, 0);
  panel(3, 10, 74, 41);
  menu_line(0, 1, "done");
  menu_choose(0);
  hud_wipe(12, 50);
}
