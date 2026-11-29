#ifndef GEODE_HUD_H
#define GEODE_HUD_H

#include "geode.h"
#include "ui.h"

/*
 * Layouts: what each screen draws over the 3D view and in the bar under it,
 * given the few values it shows. The view layouts append to the display list
 * begun with ui_begin; the bar is drawn at once, on the screen surface
 * (ui_set_screen). Like ui.c this is plain drawing code with no system
 * calls, and the host harness renders every screen from it.
 */

/* Block types the player carries. */
#define HOTBAR_SLOTS 9
/* Geodes buried in every island. */
#define GEODE_TOTAL 8

/* Where the view's waypoint marker points. */
#define WAY_NONE 0
#define WAY_HERE 1                  /* the spot is in view: a gem on it */
#define WAY_LEFT 2                  /* it is off that edge: an arrow there */
#define WAY_RIGHT 3
#define WAY_UP 4
#define WAY_DOWN 5

/* What the view shows while playing. */
struct HudPlay {
  unsigned char found[GEODE_TOTAL]; /* which geodes have been found */
  int waypoint;                     /* WAY_*: the marker for the nearest geode not found */
  int way_x;                        /* its place on the view */
  int way_y;
  int way_distance;                 /* blocks to the geode, level with the player */
  int way_below;                    /* blocks it lies below the player, shown when standing over it */
  int way_over;                     /* nonzero when standing over it */
  char* toast;                      /* a message across the top of the view, or NULL */
  int toast_color;
  char* block_name;                 /* the selected block's name over the hotbar, or NULL */
  char* prompt;                     /* what a right click on the block aimed at does, or NULL */
  int underwater;                   /* the eye is in water */
  /* The row the crosshair's middle is on: VIEW_H / 2, or the row the aim
   * shows on once the player aims past the view's tilt. */
  int aim_row;
};
/* Lay out the view while playing: crosshair, geode count, marker, and
 * whatever of the rest is set. */
void hud_play(struct HudPlay* h);

/* The block picker: every block the player can build with, in a grid. */
#define PICK_COLS 7
#define PICK_ROWS 6
struct HudPicker {
  unsigned char* blocks;            /* block types, `count` of them (at most PICK_COLS * PICK_ROWS) */
  int count;
  int cursor;                       /* the one the cursor is on */
  char* name;                       /* its name */
  int slot;                         /* the hotbar slot being filled, from 0 */
};
/* Lay out the block picker over a darkened view. */
void hud_picker(struct HudPicker* p);

/* The title screen's menu. */
#define TITLE_EXPLORE 0
#define TITLE_NEW 1
#define TITLE_LOAD 2
#define TITLE_SETTINGS 3
#define TITLE_QUIT 4
#define TITLE_ITEMS 5
struct HudTitle {
  int selected;                     /* TITLE_* */
  int has_save;                     /* TITLE_LOAD can be chosen */
  unsigned seed;                    /* the island's number */
  char* note;                       /* a line under the menu (a question to confirm), or NULL */
};
/* Lay out the title screen: the logo, the credit, and the menu. */
void hud_title(struct HudTitle* t);

/* The pause screen's menu. */
#define PAUSE_RESUME 0
#define PAUSE_SAVE 1
#define PAUSE_SETTINGS 2
#define PAUSE_TITLE 3
#define PAUSE_ITEMS 4
struct HudPause {
  int selected;                     /* PAUSE_* */
  char* note;                       /* a line under the menu (what saving did), or NULL */
  int note_color;
};
/* Lay out the pause screen over a darkened view: the menu, and the controls. */
void hud_pause(struct HudPause* p);

/* The settings screen: a list of rows, each a name and its value, with the
 * row to leave by last. */
#define SETTING_SLIDER 0            /* a level, drawn as a bar with its number */
#define SETTING_CHOICE 1            /* one of a few named values */
#define SETTING_ACTION 2            /* a row to choose, with no value */
#define SETTINGS_ROWS 10
/* One row of the settings screen, ready to draw. */
struct HudSettingRow {
  char* label;
  int kind;                         /* SETTING_* */
  int value;                        /* a slider's position, 0..max */
  int max;
  int number;                       /* the number shown beside a slider */
  char* text;                       /* a choice's value in words */
};
/* The whole settings screen: its rows and the sentence under them. */
struct HudSettings {
  int selected;                     /* the row the cursor is on */
  int count;
  struct HudSettingRow row[SETTINGS_ROWS];
  char* hint;                       /* a sentence about the selected row, or NULL */
  int hint_color;
};
/* Lay out the settings screen over a darkened view. */
void hud_settings(struct HudSettings* s);

/* The loading screen, drawn over whatever backdrop the view holds (the
 * game fills it with sky). `percent` is 0..100. */
void hud_loading(int percent, char* stage, char* tip);

/* ---- The bar under the view ---- */
/* What the bar shows while playing. */
struct BarPlay {
  unsigned char hotbar[HOTBAR_SLOTS];   /* block types */
  int selected;
  int minutes;                      /* time of day, minutes since midnight */
  int x;                            /* the player's block */
  int y;
  int z;
  int fps;
  int flying;
  int show_position;                /* 0 leaves the coordinates out */
  int show_fps;                     /* 0 leaves the frame rate out */
};
/* Show the playing bar. Only the parts whose values changed since the last
 * call are redrawn. */
void hud_bar_play(struct BarPlay* b);
/* Which keys the bar lists under a menu. */
#define BAR_KEYS_TITLE 0            /* choose and select */
#define BAR_KEYS_PAUSE 1            /* and P to resume */
#define BAR_KEYS_SETTINGS 2         /* choose, change, and BACKSPACE to go back */
/* Show the keys a menu answers to (BAR_KEYS_*). A negative `fps` leaves the
 * frame rate out. */
void hud_bar_menu(int keys, int fps);
/* Show an empty bar (while loading). */
void hud_bar_blank(void);

#endif
