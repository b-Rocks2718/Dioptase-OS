#include "hud.h"
#include "plat.h"

/*
 * Screen layouts (hud.h). Positions are framebuffer pixels: the view is
 * 320 x 208, and the bar is the BAR_ROWS rows of the screen under it.
 */

#define MID_X 160                   /* VIEW_W / 2 */
#define LINE 10                     /* rows from one line of main-font text to the next */

/* ---- Over the view ---- */

/* A row of a menu inside a panel whose left edge is `px` and width `pw`:
 * a bar behind the chosen row, the cursor, and the label. */
static void menu_row(int px, int pw, int y, char* label, int chosen, int enabled){
  if (chosen){
    ui_fill(px + 3, y - 2, pw - 6, 12, 0x0431);
    ui_icon(px + 9, y, ICON_CURSOR);
  }
  ui_text(px + 20, y, label, chosen ? UI_GOLD : (enabled ? UI_TEXT : UI_FAINT));
}

/* How far the crosshair reaches from its middle, in pixels. */
#define CROSS_REACH 7

/* The crosshair, with its middle on row `cy`: a thin white plus, open in the
 * middle so the block aimed at shows through, edged in black so it reads
 * against snow as well as night. */
static void crosshair(int cy){
  int cx = MID_X;
  ui_fill(cx - 7, cy - 1, 6, 3, UI_BLACK);
  ui_fill(cx + 2, cy - 1, 6, 3, UI_BLACK);
  ui_fill(cx - 1, cy - 7, 3, 6, UI_BLACK);
  ui_fill(cx - 1, cy + 2, 3, 6, UI_BLACK);
  ui_fill(cx - 6, cy, 4, 1, UI_WHITE);
  ui_fill(cx + 3, cy, 4, 1, UI_WHITE);
  ui_fill(cx, cy - 6, 1, 4, UI_WHITE);
  ui_fill(cx, cy + 3, 1, 4, UI_WHITE);
}

/* The marker for the nearest geode not yet found, with how far it is; or,
 * standing over it, how far down. */
static void waypoint(struct HudPlay* h){
  static unsigned char icons[6] = {0, ICON_WAYPOINT, ICON_ARROW_LEFT, ICON_ARROW_RIGHT, ICON_ARROW_UP,
                                   ICON_ARROW_DOWN};
  int id = icons[h->waypoint];
  int w = g_ui_icon_width[id];
  int height = g_ui_icon_height[id];
  ui_icon(h->way_x - w / 2, h->way_y - height / 2, id);
  char label[16];
  int color = UI_WHITE;
  if (h->way_over){
    char* p = ui_put(label, h->way_below >= 0 ? "\x02" : "\x01");
    ui_put_number(p, h->way_below >= 0 ? h->way_below : -h->way_below, 1);
    color = UI_GOLD;
  } else {
    ui_put_number(label, h->way_distance, 1);
  }
  int tw = ui_small_width(label);
  int tx = h->way_x - tw / 2;
  if (tx < 2) tx = 2;
  if (tx > VIEW_W - tw - 2) tx = VIEW_W - tw - 2;
  /* Under the marker, or over it when the marker sits on the view's lower edge. */
  int ty = h->way_y + height / 2 + 3;
  if (ty > VIEW_H - 8) ty = h->way_y - height / 2 - 8;
  ui_small_outlined(tx, ty, label, color);
}

/* Where the message and the selected block's name are drawn, and how tall
 * their boxes are. */
#define TOAST_Y 24
#define TOAST_ROWS 17
#define NAME_Y 190                  /* VIEW_H - 18 */
#define NAME_ROWS 14

void hud_play(struct HudPlay* h){
  /* The crosshair leaves the middle of the view when the player aims past
   * the view's tilt, and then it can be on any row of the view's middle
   * columns, where the message, the block's name, and the prompt are too.
   * The message and the name make way when the crosshair comes within two
   * rows of them: the message moves down, clear of every row the crosshair
   * can then be on, and the name moves to the crosshair's left. The prompt
   * belongs to the crosshair and goes with it: under it in the middle of
   * the view, and to its right anywhere else. */
  int aim = h->aim_row;
  if (h->underwater) ui_dim(0, 0, VIEW_W, VIEW_H, UI_DIM_WATER);
  if (h->waypoint != WAY_NONE) waypoint(h);
  /* The geodes: one gem each, lit when found. */
  ui_panel(8, 4, GEODE_TOTAL * 9 + 8, 13);
  for (int i = 0; i < GEODE_TOTAL; ++i){
    ui_icon(13 + i * 9, 7, h->found[i] ? ICON_GEM : ICON_GEM_EMPTY);
  }
  if (h->toast != NULL){
    int w = ui_text_width(h->toast);
    /* From row `near` up the crosshair is in the way, and reaches down no
     * further than CROSS_REACH rows below it. */
    int near = TOAST_Y + TOAST_ROWS + 2 + CROSS_REACH;
    int y = aim < near ? near + CROSS_REACH + 3 : TOAST_Y;
    ui_panel(MID_X - w / 2 - 8, y, w + 16, TOAST_ROWS);
    ui_text_centered(MID_X, y + 5, h->toast, h->toast_color);
  }
  if (h->block_name != NULL){
    int w = ui_text_width(h->block_name);
    /* Its middle: the view's, or far enough left for its box to end short
     * of the crosshair. */
    int cx = MID_X;
    if (aim + CROSS_REACH > NAME_Y - 3) cx = MID_X - CROSS_REACH - 13 - w / 2;
    ui_dim(cx - w / 2 - 6, NAME_Y, w + 12, NAME_ROWS, UI_DIM_GLASS);
    ui_text_centered(cx, NAME_Y + 3, h->block_name, UI_TEXT);
  }
  if (h->prompt != NULL){
    if (aim == VIEW_H / 2) ui_text_outlined_centered(MID_X, aim + 14, h->prompt, UI_TEXT);
    else ui_text_outlined(MID_X + CROSS_REACH + 7, aim - 3, h->prompt, UI_TEXT);
  }
  /* Last, over the geode's marker when it is aimed at. */
  crosshair(aim);
}

/* The block picker's grid: PICK_COLS x PICK_ROWS cells of PICK_CELL pixels. */
#define PICK_CELL 22
#define PICK_X 83                   /* (VIEW_W - PICK_COLS * PICK_CELL) / 2 */
#define PICK_Y 38

void hud_picker(struct HudPicker* p){
  int px = 64;
  int py = 14;
  int pw = 192;
  int foot = py + 180 - 14;
  ui_dim(0, 0, VIEW_W, VIEW_H, UI_DIM_HALF);
  ui_panel(px, py, pw, 180);
  /* The heading, and beside it the name of the block the cursor is on. */
  ui_text(px + 12, py + 8, "Blocks", UI_TEAL);
  ui_text(px + pw - 12 - ui_text_width(p->name), py + 8, p->name, UI_WHITE);
  for (int i = 0; i < p->count; ++i){
    int x = PICK_X + (i % PICK_COLS) * PICK_CELL;
    int y = PICK_Y + (i / PICK_COLS) * PICK_CELL;
    if (i == p->cursor){
      ui_fill(x, y, PICK_CELL, PICK_CELL, 0x0543);
      ui_frame(x, y, PICK_CELL, PICK_CELL, UI_GOLD);
    }
    ui_cube(x + 2, y + 2, p->blocks[i]);
  }
  /* Along the foot: the keys, and which hotbar slot the choice goes to. */
  int x = ui_keycap(px + 12, foot, "ENTER");
  x = ui_small(x + 3, foot + 2, "TAKE", UI_GREY);
  x = ui_keycap(x + 8, foot, "E");
  ui_small(x + 3, foot + 2, "CLOSE", UI_GREY);
  char slot[16];
  char* end = ui_put(slot, "SLOT ");
  ui_put_number(end, p->slot + 1, 1);
  int w = ui_small_width(slot);
  ui_small(px + pw - 12 - w, foot + 2, slot, UI_GOLD);
  x = px + pw - 12 - w - 8 - (ui_small_width("1-9") + 6);
  ui_keycap(x, foot, "1-9");
}

/* The logo, centered, with its top at `y`. */
static void logo(int y){
  ui_blocks((VIEW_W - ui_blocks_width("GEODE", 5)) / 2, y, "GEODE", 5);
}

void hud_title(struct HudTitle* t){
  static char* items[TITLE_ITEMS] = {
    "Explore this island", "Raise a new island", "Return to the saved island", "Settings", "Quit"
  };
  int px = 72;
  int py = 88;
  int pw = 176;
  int ph = 14 + TITLE_ITEMS * 13;
  logo(14);
  ui_text_outlined_centered(MID_X, 58, "an island of blocks, on Dioptase", UI_WHITE);
  ui_text_outlined_centered(MID_X, 70, "by Claude Fable 5.2", UI_GOLD);
  ui_panel(px, py, pw, ph);
  for (int i = 0; i < TITLE_ITEMS; ++i){
    menu_row(px, pw, py + 8 + i * 13, items[i], i == t->selected, i != TITLE_LOAD || t->has_save);
  }
  if (t->note != NULL) ui_text_outlined_centered(MID_X, py + ph + 6, t->note, UI_GOLD);
  char line[64];
  char* p = ui_put(line, "Island ");
  p = ui_put_number(p, (int)t->seed, 1);
  ui_put(p, "  \x05  eight geodes lie beneath it");
  ui_text_outlined_centered(MID_X, VIEW_H - 18, line, UI_TEXT);
}

void hud_pause(struct HudPause* p){
  static char* items[PAUSE_ITEMS] = {"Resume", "Save game", "Settings", "Quit to title"};
  /* Keys and what they do, in pairs. */
  static char* controls[24] = {
    "W A S D", "Walk",
    "Mouse", "Look (or arrow keys)",
    "Space", "Jump, swim, fly up",
    "Shift", "Fly down, dive",
    "Ctrl", "Run",
    "F", "Fly on and off",
    "Click", "Left digs, right builds",
    "Z  X", "Dig and build by key",
    "1 - 9", "Pick a slot",
    "E", "Pick its block",
    "[  ]", "Step through blocks",
    "T", "Skip an hour"
  };
  static char* notes[6] = {
    "Right click flips a",
    "switch or lights a",
    "charge; SHIFT builds.",
    "An inverter is on",
    "unless the block",
    "under it has power."
  };
  int px = 24;
  int py = 12;
  int pw = 272;
  ui_dim(0, 0, VIEW_W, VIEW_H, UI_DIM_HALF);
  ui_panel(px, py, pw, 184);
  ui_heading(px + 14, py + 8, "Paused", UI_TEAL);
  ui_fill(px + 14, py + 28, pw - 28, 1, UI_EDGE);
  for (int i = 0; i < PAUSE_ITEMS; ++i){
    menu_row(px + 2, 112, py + 38 + i * 13, items[i], i == p->selected, 1);
  }
  if (p->note != NULL) ui_text(px + 14, py + 94, p->note, p->note_color);
  /* Two notes of three lines, with a gap between them. */
  for (int i = 0; i < 6; ++i) ui_text(px + 14, py + 110 + i * LINE + (i >= 3 ? 6 : 0), notes[i], UI_GREY);
  for (int i = 0; i < 12; ++i){
    int y = py + 38 + i * 12;
    ui_text(px + 122, y, controls[i * 2], UI_GOLD);
    ui_text(px + 166, y, controls[i * 2 + 1], UI_TEXT);
  }
}

/* A slider's track: SLIDER_W pixels, filled as far as the value. */
#define SLIDER_W 70

void hud_settings(struct HudSettings* s){
  int px = 40;
  int py = 12;
  int pw = 240;
  int right = px + pw - 14;         /* values end here */
  ui_dim(0, 0, VIEW_W, VIEW_H, UI_DIM_HALF);
  ui_panel(px, py, pw, 184);
  ui_heading(px + 14, py + 8, "Settings", UI_TEAL);
  ui_fill(px + 14, py + 28, pw - 28, 1, UI_EDGE);
  for (int i = 0; i < s->count; ++i){
    struct HudSettingRow* row = &s->row[i];
    /* The row to leave by stands a little apart from the settings. */
    int y = py + 36 + i * 13 + (row->kind == SETTING_ACTION ? 3 : 0);
    int chosen = i == s->selected;
    int color = chosen ? UI_WHITE : UI_GREY;
    menu_row(px + 2, pw - 4, y, row->label, chosen, 1);
    if (row->kind == SETTING_SLIDER){
      char number[12];
      int track = right - 18 - SLIDER_W;
      int filled = row->max > 0 ? (SLIDER_W - 2) * row->value / row->max : 0;
      ui_frame(track, y + 1, SLIDER_W, 7, chosen ? UI_GOLD : UI_EDGE);
      if (filled > 0) ui_fill(track + 1, y + 2, filled, 5, chosen ? UI_TEAL : 0x0681);
      ui_put_number(number, row->number, 1);
      ui_text(right - ui_text_width(number), y, number, color);
    } else if (row->kind == SETTING_CHOICE && row->text != NULL){
      int x = right - ui_text_width(row->text);
      if (chosen){
        /* Arrows either side: left and right change it. */
        ui_text(right - 6, y, "\x04", UI_GOLD);
        x -= 10;
        ui_text(x - 10, y, "\x03", UI_GOLD);
      }
      ui_text(x, y, row->text, color);
    }
  }
  if (s->hint != NULL) ui_text(px + 14, py + 170, s->hint, s->hint_color);
}

void hud_loading(int percent, char* stage, char* tip){
  logo(30);
  ui_panel(60, 84, 200, 42);
  ui_text_centered(MID_X, 92, stage, UI_TEXT);
  ui_frame(80, 108, 160, 9, UI_EDGE);
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  ui_fill(82, 110, (156 * percent) / 100, 5, UI_TEAL);
  if (tip != NULL) ui_text_outlined_centered(MID_X, 150, tip, UI_TEXT);
}

/* ---- The bar ---- */

#define BAR_Y VIEW_H
#define BAR_ROWS 28
/* The bar's three parts while playing: left, hotbar, right. */
#define LEFT_W 60
#define HOTBAR_X 60
#define HOTBAR_W 200
#define RIGHT_X 260
#define SLOT 22                     /* a hotbar slot's width and height */
#define SLOT_X 61                   /* the first slot's left edge */
#define SLOT_Y 212

#define KIND_NONE 0
#define KIND_PLAY 1
#define KIND_MENU 2
#define KIND_BLANK 3
static int bar_kind;
static struct BarPlay shown;        /* what the playing bar last drew */
static int shown_keys;              /* the BAR_KEYS_* the menu bar last drew */
static int shown_menu_fps;
static struct UiList bar;

/* Start a list for the bar. */
static void bar_begin(void){
  ui_begin(&bar, 0);
}

/* Draw the list built since bar_begin. */
static void bar_show(void){
  ui_draw(&bar, UI_SCREEN, BAR_Y, BAR_Y + BAR_ROWS);
}

/* Clear a stretch of the bar: its color, with a lighter line along the top. */
static void bar_clear(int x, int w){
  ui_fill(x, BAR_Y, w, BAR_ROWS, UI_BAR);
  ui_fill(x, BAR_Y, w, 1, 0x0433);
}

/* The nine slots, each with its block and its number. */
static void draw_hotbar(struct BarPlay* b){
  bar_begin();
  bar_clear(HOTBAR_X, HOTBAR_W);
  for (int i = 0; i < HOTBAR_SLOTS; ++i){
    int x = SLOT_X + i * SLOT;
    int chosen = i == b->selected;
    ui_fill(x, SLOT_Y, SLOT, SLOT, chosen ? 0x0543 : 0x0322);
    ui_frame(x, SLOT_Y, SLOT, SLOT, chosen ? UI_GOLD : 0x0544);
    if (chosen) ui_fill(x + 6, BAR_Y + 2, SLOT - 12, 1, UI_GOLD);
    ui_cube(x + 2, SLOT_Y + 2, b->hotbar[i]);
    /* The slot's number, over the corner the cube leaves empty. */
    char digit[2];
    digit[0] = (char)('1' + i);
    digit[1] = 0;
    ui_small_outlined(x + 2, SLOT_Y + 2, digit, chosen ? UI_GOLD : UI_GREY);
  }
  bar_show();
}

/* The clock, with the sun or the moon, and where the player stands. */
static void draw_left(struct BarPlay* b){
  char line[32];
  bar_begin();
  bar_clear(0, LEFT_W);
  ui_icon(5, BAR_Y + 4, b->minutes >= 360 && b->minutes < 1080 ? ICON_SUN : ICON_MOON);
  char* p = ui_put_number(line, (b->minutes / 60) % 24, 2);
  p = ui_put(p, ":");
  ui_put_number(p, b->minutes % 60, 2);
  ui_text(18, BAR_Y + 5, line, UI_WHITE);
  if (b->show_position){
    p = ui_put(line, "X");
    p = ui_put_number(p, b->x, 1);
    p = ui_put(p, " Y");
    p = ui_put_number(p, b->y, 1);
    p = ui_put(p, " Z");
    ui_put_number(p, b->z, 1);
    ui_small(5, BAR_Y + 19, line, UI_GREY);
  }
  bar_show();
}

/* The frame rate (the label and the number), at the bar's right; nothing
 * for a negative rate. */
static void frame_rate(int fps){
  char number[12];
  if (fps < 0) return;
  ui_put_number(number, fps, 1);
  ui_small(RIGHT_X + 8, BAR_Y + 7, "FPS", UI_GREY);
  ui_text(RIGHT_X + 24, BAR_Y + 5, number, UI_WHITE);
}

/* The frame rate, and whether the player is flying. */
static void draw_right(struct BarPlay* b){
  bar_begin();
  bar_clear(RIGHT_X, VIEW_W - RIGHT_X);
  frame_rate(b->show_fps ? b->fps : -1);
  if (b->flying) ui_small(RIGHT_X + 8, BAR_Y + 19, "FLYING", UI_TEAL);
  bar_show();
}

void hud_bar_play(struct BarPlay* b){
  int all = bar_kind != KIND_PLAY;
  int slots = all || b->selected != shown.selected;
  for (int i = 0; i < HOTBAR_SLOTS; ++i){
    if (b->hotbar[i] != shown.hotbar[i]) slots = 1;
  }
  if (slots) draw_hotbar(b);
  if (all || b->minutes != shown.minutes || b->x != shown.x || b->y != shown.y || b->z != shown.z ||
      b->show_position != shown.show_position){
    draw_left(b);
  }
  if (all || b->fps != shown.fps || b->flying != shown.flying || b->show_fps != shown.show_fps) draw_right(b);
  shown = *b;
  bar_kind = KIND_PLAY;
}

/* One of the bar's hints: up to two key caps and what they do. */
struct Hint {
  char* cap0;
  char* cap1;                       /* NULL for a single key */
  char* does;
};

/* The width of a hint as hint_draw lays it out. */
static int hint_width(struct Hint* h){
  int w = ui_small_width(h->cap0) + 6 + 4 + ui_text_width(h->does);
  if (h->cap1 != NULL) w += 2 + ui_small_width(h->cap1) + 6;
  return w;
}

/* Draw a hint with its left edge at (x, y). Returns the x just past it. */
static int hint_draw(int x, int y, struct Hint* h){
  x = ui_keycap(x, y, h->cap0);
  if (h->cap1 != NULL) x = ui_keycap(x + 2, y, h->cap1);
  return ui_text(x + 4, y + 1, h->does, UI_GREY);
}

void hud_bar_menu(int keys, int fps){
  if (bar_kind == KIND_MENU && keys == shown_keys && fps == shown_menu_fps) return;
  struct Hint hints[3];
  int count = 2;
  hints[0].cap0 = "\x01";
  hints[0].cap1 = "\x02";
  hints[0].does = "Choose";
  hints[1].cap0 = "ENTER";
  hints[1].cap1 = NULL;
  hints[1].does = "Select";
  if (keys == BAR_KEYS_PAUSE){
    hints[2].cap0 = "P";
    hints[2].cap1 = NULL;
    hints[2].does = "Resume";
    count = 3;
  } else if (keys == BAR_KEYS_SETTINGS){
    hints[1].cap0 = "\x03";
    hints[1].cap1 = "\x04";
    hints[1].does = "Change";
    hints[2].cap0 = "BACKSPACE";
    hints[2].cap1 = NULL;
    hints[2].does = "Back";
    count = 3;
  }
  bar_begin();
  bar_clear(0, VIEW_W);
  /* The hints, centered: their width first, then the drawing. */
  int width = (count - 1) * 12;
  for (int i = 0; i < count; ++i) width += hint_width(&hints[i]);
  int x = (VIEW_W - width) / 2;
  for (int i = 0; i < count; ++i) x = hint_draw(x, BAR_Y + 10, &hints[i]) + 12;
  frame_rate(fps);
  bar_show();
  bar_kind = KIND_MENU;
  shown_keys = keys;
  shown_menu_fps = fps;
}

void hud_bar_blank(void){
  if (bar_kind == KIND_BLANK) return;
  bar_begin();
  bar_clear(0, VIEW_W);
  bar_show();
  bar_kind = KIND_BLANK;
}
