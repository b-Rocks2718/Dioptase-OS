#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#include "game.h"
#include "plat.h"

/*
 * Settings: the preferences the player can change from the settings screen.
 * They are kept in a small text file beside the save, one "name value" line
 * each, so they outlast the game and can be read or edited by hand. A file
 * that is missing, or a line that makes no sense, leaves the default.
 */

#define SETTINGS_PATH "geode.cfg"
#define SETTINGS_FILE_BYTES 512     /* more than every line at its longest */

/* What kind of value a setting has. */
#define KIND_LEVEL 0                /* a number from `low` to `high`, shown as a bar */
#define KIND_CHOICE 1               /* one of a few named values, numbered from 0 */

static char* names[SET_COUNT] = {
  "sensitivity", "invert", "keylook", "music", "sound", "day", "fps", "coords", "marker"
};
static char* labels[SET_COUNT] = {
  "Mouse sensitivity", "Mouse up and down", "Arrow key look speed", "Music volume", "Sound volume",
  "Day length", "Frame rate", "Coordinates", "Geode marker"
};
static char* hints[SET_COUNT] = {
  "How far the view turns as the mouse moves.",
  "Which way the view tilts as the mouse moves away.",
  "How fast the arrow keys turn the view.",
  "The score that follows the time of day.",
  "Digging, building, footsteps, and blasts.",
  "How long the sun takes to come round again.",
  "Frames drawn each second, at the bar's right.",
  "Where you stand, under the clock.",
  "The gem that points to the nearest geode."
};
static unsigned char kinds[SET_COUNT] = {
  KIND_LEVEL, KIND_CHOICE, KIND_LEVEL, KIND_LEVEL, KIND_LEVEL, KIND_CHOICE, KIND_CHOICE, KIND_CHOICE, KIND_CHOICE
};
static unsigned char lows[SET_COUNT] = {1, 0, 1, 0, 0, 0, 0, 0, 0};
static unsigned char highs[SET_COUNT] = {SENSITIVITY_LEVELS, 1, 10, 10, 10, 3, 1, 1, 1};
static int values[SET_COUNT] = {SENSITIVITY_DEFAULT, 0, 5, 10, 10, 1, 1, 1, 1};

/* The names of each choice's values, first value first. */
static char* invert_words[2] = {"Normal", "Inverted"};
static char* day_words[4] = {"5 minutes", "10 minutes", "20 minutes", "40 minutes"};
static char* shown_words[2] = {"Hidden", "Shown"};

/* Eighths of an angle unit the view turns per pixel of mouse travel at each
 * sensitivity level. The mouse reports screen pixels (640 across the
 * window), and nothing holds the pointer inside the emulator's window, so a
 * sweep across it is all the turn one stroke gets: an eighth of a turn at the
 * lowest level, one turn at the default, and five at the highest. */
static short turn_eighths[SENSITIVITY_LEVELS] = {
  6, 8, 12, 16, 20, 26, 32, 38, 44, 52, 62, 74, 88, 104, 124, 146, 172, 200, 232, 270
};

static int changed;                 /* a value differs from what the file holds */

int setting(int id){
  return values[id];
}

int settings_turn_eighths(void){
  return turn_eighths[values[SET_SENSITIVITY] - 1];
}

int settings_step(int id, int step){
  int low = lows[id];
  int high = highs[id];
  int next = values[id] + step;
  if (kinds[id] == KIND_CHOICE){
    /* Choices go round. */
    if (next > high) next = low;
    if (next < low) next = high;
  } else {
    if (next > high) next = high;
    if (next < low) next = low;
  }
  if (next == values[id]) return 0;
  values[id] = next;
  changed = 1;
  return 1;
}

void settings_row(int id, struct HudSettingRow* row){
  row->label = labels[id];
  row->value = values[id] - lows[id];
  row->max = highs[id] - lows[id];
  row->number = values[id];
  row->text = NULL;
  row->kind = SETTING_SLIDER;
  if (kinds[id] == KIND_CHOICE){
    row->kind = SETTING_CHOICE;
    if (id == SET_INVERT) row->text = invert_words[values[id]];
    else if (id == SET_DAY) row->text = day_words[values[id]];
    else row->text = shown_words[values[id]];
  }
}

char* settings_hint(int id){
  return hints[id];
}

/* Whether the line at `text` starts with `name` and a space. Returns the
 * number of characters matched (the name and the space), or 0. */
static int line_names(char* text, char* name){
  int n = 0;
  while (name[n] != 0){
    if (text[n] != name[n]) return 0;
    n += 1;
  }
  return text[n] == ' ' ? n + 1 : 0;
}

void settings_load(void){
  static char file[SETTINGS_FILE_BYTES];
  int fd = open_existing(SETTINGS_PATH);
  if (fd < 0) return;
  int length = read(fd, file, SETTINGS_FILE_BYTES - 1);
  close(fd);
  if (length <= 0) return;
  file[length] = 0;
  int at = 0;
  while (at < length){
    for (int id = 0; id < SET_COUNT; ++id){
      int skip = line_names(&file[at], names[id]);
      if (skip == 0) continue;
      char* digits = &file[at + skip];
      if (*digits < '0' || *digits > '9') break;
      int value = 0;
      /* Stop at four digits: no setting is that large, and the sum cannot
       * overflow. */
      for (int i = 0; i < 4 && digits[i] >= '0' && digits[i] <= '9'; ++i) value = value * 10 + (digits[i] - '0');
      if (value >= lows[id] && value <= highs[id]) values[id] = value;
      break;
    }
    while (at < length && file[at] != '\n') at += 1;
    at += 1;
  }
  changed = 0;
}

int settings_changed(void){
  return changed;
}

int settings_save(void){
  static char file[SETTINGS_FILE_BYTES];
  char* end = file;
  for (int id = 0; id < SET_COUNT; ++id){
    end = ui_put(end, names[id]);
    end = ui_put(end, " ");
    end = ui_put_number(end, values[id], 1);
    end = ui_put(end, "\n");
  }
  int length = 0;
  while (file[length] != 0) length += 1;
  int fd = open(SETTINGS_PATH);
  if (fd < 0) return -1;
  int ok = truncate(fd, 0) >= 0 && write(fd, file, (unsigned)length) == length;
  close(fd);
  if (ok) changed = 0;
  return ok ? 0 : -1;
}
