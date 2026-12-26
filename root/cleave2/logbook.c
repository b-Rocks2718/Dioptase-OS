/* The machine's log on the screen; see logbook.h. */
#include "../crt/sys.h"
#include "fx.h"
#include "audio.h"
#include "world.h"
#include "game.h"
#include "hud.h"
#include "input.h"
#include "menus.h"
#include "save.h"
#include "regions.h"
#include "logbook.h"

#define COL 5
#define PAUSE 1000                   /* jiffies between two lines that leave a row empty */
#define TEXT_COL 18                  /* behind the time in its brackets */
#define TYPE_TICKS 2                 /* before the next line appears */

/* Whether the player has found line i, or knew it anyway. */
static int known(int i){
  int r = log_lines[i].region;
  if (r == LOG_END) return save.finished > 0;
  if (r == LOG_HERE) return (world_memory[REGION_HUB_HERE] & MEMORY_SOLVED) != 0;
  if (r < 0) return 1;
  return (world_memory[r] & MEMORY_READ) != 0;
}

int log_found(void){
  int n = 0;
  for (int i = 0; i < LOG_LINES; i++) if (log_lines[i].region >= 0) n += known(i);
  return n;
}

/* "[   541200]" */
static void write_time(int row, int ink, int time){
  char digits[16];
  char text[16];
  int n = 0;
  hud_put_int(digits, time, 1);
  while (digits[n]) n++;
  char* p = hud_put(text, "[");
  for (int i = n; i < 9; i++) p = hud_put(p, " ");
  hud_put(hud_put(p, digits), "]");
  hud_text(COL, row, ink, text);
}

/* Whether a line is still being written: somebody waits, until that is over; or
 * they are together, which it never is. */
static int running(int i){ return log_lines[i].region == LOG_HERE || (log_lines[i].region == LOG_NOW && !save.finished); }

/* The row of a line when all of them stand in the middle of the screen. */
static int row_of(int i){
  int rows = 0;
  int here = 0;
  for (int k = 0; k < LOG_LINES; k++){
    if (k > 0 && (log_lines[k].region == LOG_NOW || log_lines[k].time - log_lines[k-1].time > PAUSE)) rows++;
    if (k == i) here = rows;
    rows++;
  }
  return (HUD_ROWS - rows) / 2 + here;
}

/* Write line i of the log in its row, and remember that it has been seen. */
static void write_line(int i){
  struct LogLine* l = &log_lines[i];
  int row = row_of(i);
  if (!known(i)){
    hud_text(COL, row, INK_DIM, "[         ]");
    return;
  }
  /* What was found since the last time stands out. */
  int fresh = l->region >= 0 && !save_bit(save.read, i);
  save_mark(save.read, i);
  if (!running(i)) write_time(row, INK_GREY, l->region == LOG_END ? save.ended : (l->region == LOG_NOW ? save.ended - 1 : l->time));
  char text[80];
  char* p = hud_put(text, l->text);
  if (l->region == LOG_END) hud_put_int(hud_put(p, " "), save.word, 1);
  hud_text(TEXT_COL, row, fresh ? INK_AMBER : INK_WHITE, text);
}

void log_show(void){
  int shown = 0;
  int wait = 0;
  int open = 1;
  int was[4];
  for (int i = 0; i < 4; i++) was[i] = menu_panel[i];
  menu_panel[0] = 0;
  menu_panel[1] = 0;
  menu_panel[2] = HUD_COLS;
  menu_panel[3] = HUD_ROWS;
  hud_wipe(0, HUD_ROWS);
  while (open){
    game_backdrop();
    if (shown < LOG_LINES && wait-- <= 0){
      if (known(shown)) audio_effect(SOUND_MOVE, 60, 0);
      write_line(shown++);
      wait = TYPE_TICKS;
    }
    for (int i = 0; i < shown; i++) if (running(i) && known(i)) write_time(row_of(i), INK_TEAL, get_current_jiffies());
    input_poll();
    while (input_key()) open = 0;
  }
  hud_wipe(0, HUD_ROWS);
  for (int i = 0; i < 4; i++) menu_panel[i] = was[i];
}
