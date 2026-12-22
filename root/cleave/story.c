/* What IDLE says; see story.h. */
#include "fx.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "story.h"

#define QUEUE 12
#define GAP 24                       /* ticks of silence between two lines */
#define WRAP 60                      /* letters to a row */
#define NAME "IDLE: "
#define NAME_LETTERS 6

static int queue[QUEUE];             /* numbers of lines, the one being said first */
static int queued;
static int left;                     /* ticks until the first one is over */
static int started;
static int remarks;                  /* made so far, so that they take turns */

static char rows[2][80];             /* the subtitle, wrapped */
static int nrows;
static int shown = -1;               /* line whose subtitle is on the screen, -1 none */

void story_stop(void){
  if (started) audio_hush();
  queued = 0;
  started = 0;
}

static void add(int line){
  if (queued < QUEUE) queue[queued++] = line;
}

void story_raise(int chamber, int event){
  int first = 1;
  for (int i = 0; i < script_count; i++){
    if (script_lines[i].chamber != chamber || script_lines[i].event != event) continue;
    if (first) queued = started ? 1 : 0;
    first = 0;
    add(i);
  }
}

void story_remark(int event){
  int n = 0;
  if (queued) return;
  for (int i = 0; i < script_count; i++) if (script_lines[i].chamber < 0 && script_lines[i].event == event) n++;
  if (!n) return;
  n = remarks++ % n;
  for (int i = 0; i < script_count; i++){
    if (script_lines[i].chamber >= 0 || script_lines[i].event != event) continue;
    if (n-- == 0) add(i);
  }
}

void story_tick(int ticks){
  if (!queued) return;
  if (!started){
    started = 1;
    left = script_lines[queue[0]].ticks + GAP;
    audio_say(queue[0]);
    return;
  }
  left -= ticks;
  if (left > 0) return;
  queued--;
  started = 0;
  for (int i = 0; i < queued; i++) queue[i] = queue[i+1];
}

int story_busy(void){ return queued > 0; }

static int length(char* s){
  int n = 0;
  while (s[n]) n++;
  return n;
}

/* Break a line that is too long for one row at the space that makes two of
 * about the same length; the first one also has the name in it. */
static void wrap(char* text){
  int n = length(text);
  int cut = n;
  if (n + NAME_LETTERS > WRAP){
    int best = n;
    for (int i = 0; i < n; i++){
      int off = fx_abs(i + NAME_LETTERS - (n - i - 1));
      if (text[i] == ' ' && off < best){
        best = off;
        cut = i;
      }
    }
  }
  nrows = 1;
  for (int i = 0; i < cut; i++) rows[0][i] = text[i];
  rows[0][cut] = 0;
  if (cut == n) return;
  nrows = 2;
  for (int i = cut + 1; i <= n; i++) rows[1][i - cut - 1] = text[i];
}

int story_rows(void){ return shown < 0 ? 0 : nrows; }

int story_width(void){
  int n = length(rows[0]) + NAME_LETTERS;
  return nrows > 1 ? fx_max(n, length(rows[1])) : n;
}

void story_draw(int how){
  /* The text stays until shortly before the next line. */
  int now = queued && started && left > 8 && save.subtitles ? queue[0] : -1;
  if (now == shown && how != STORY_AGAIN) return;
  shown = now;
  hud_late(how == STORY_LATE);
  hud_wipe(STORY_ROW, STORY_ROW + 5);
  if (now >= 0){
    wrap(script_lines[now].text);
    int col = (HUD_COLS - length(rows[0]) - NAME_LETTERS) >> 1;
    hud_text(col, STORY_ROW, INK_TEAL, NAME);
    hud_text(col + NAME_LETTERS, STORY_ROW, INK_WHITE, rows[0]);
    if (nrows > 1) hud_center(STORY_ROW + 2, INK_WHITE, rows[1]);
  }
  hud_late(0);
}
