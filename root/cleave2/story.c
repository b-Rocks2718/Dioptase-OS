/* What the four say; see story.h. */
#include "fx.h"
#include "audio.h"
#include "hud.h"
#include "save.h"
#include "regions.h"
#include "story.h"

#define QUEUE 12
#define GAP 24                       /* ticks of silence between two lines */
#define WRAP 60                      /* letters to a row */
#define PAGE 104                     /* and at once, if there are more sentences */
#define ROW 77                       /* no row is longer, whatever it says: the screen has 80 */
#define EARLY 10                     /* letters that the text is ahead of the voice */

static char* names[5] = {"IDLE: ", "YIELD: ", "SPIN: ", "HALT: ", ""};
int story_ink[5] = {INK_TEAL, INK_ROSE, INK_GREEN, INK_ICE, INK_WHITE};

static int queue[QUEUE];             /* numbers of lines, the one being said first */
static int queued;
static int left;                     /* ticks until the first one is over */
static int started;
static int remarks;                  /* made so far, so that they take turns */

static char rows[2][80];             /* the subtitle, wrapped */
static int nrows;
static int shown = -1;               /* line whose subtitle is on the screen, -1 none, */
static int shown_from;               /* and its first letter there */
static int name_letters;             /* of who says it */

void story_stop(void){
  if (started) audio_hush();
  queued = 0;
  started = 0;
}

/* Queue a line of the script; one too many is left out. */
static void add(int line){
  if (queued < QUEUE) queue[queued++] = line;
}

int story_raise(int where, int event){
  int first = 1;
  for (int i = 0; i < script_count; i++){
    if (script_lines[i].where != where || script_lines[i].event != event) continue;
    if (first) queued = started ? 1 : 0;
    first = 0;
    add(i);
  }
  return !first;
}

int story_one(int where, int event, int n){
  int count = 0;
  for (int i = 0; i < script_count; i++) count += script_lines[i].where == where && script_lines[i].event == event;
  if (!count) return 0;
  n %= count;
  for (int i = 0; i < script_count; i++){
    if (script_lines[i].where != where || script_lines[i].event != event || n-- != 0) continue;
    queued = started ? 1 : 0;
    add(i);
  }
  return 1;
}

/* Whether line i is a remark for an event that fits a realm. */
static int fits(int i, int event, int realm){
  struct Line* l = &script_lines[i];
  return l->event == event && (l->where == WHERE_ANY || l->where == WHERE_REALM - realm);
}

void story_remark(int region, int event){
  int n = 0;
  int realm = region_list[region].realm;
  if (queued) return;
  for (int i = 0; i < script_count; i++) n += fits(i, event, realm);
  if (!n) return;
  n = remarks++ % n;
  for (int i = 0; i < script_count; i++) if (fits(i, event, realm) && n-- == 0) add(i);
}

int story_next(int region, int event, int n){
  int realm = region_list[region].realm;
  for (int i = 0; i < script_count; i++){
    if (!fits(i, event, realm) || n-- != 0) continue;
    if (!queued) add(i);
    return 1;
  }
  return 0;
}

/* Begin the next line in the queue when the last one has been spoken. */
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

/* Letters of a string. */
static int length(char* s){
  int n = 0;
  while (s[n]) n++;
  return n;
}

/* Where the sentence ends that letter i belongs to: behind its last stop. */
static int sentence_end(char* text, int i){
  while (text[i]){
    char c = text[i++];
    if ((c == '.' || c == '!' || c == '?') && (text[i] == ' ' || !text[i])) return i;
  }
  return i;
}

/* A long line is shown in parts, of whole sentences, as many as fit into PAGE
 * letters but at least one. Returns where the part begins that is shown while
 * letter `now` is spoken, and in *end where it ends. */
static int part_at(char* text, int now, int* end){
  int from = 0;
  while (1){
    int to = sentence_end(text, from);
    while (text[to]){
      int next = sentence_end(text, to);
      if (next - from > PAGE) break;
      to = next;
    }
    *end = to;
    if (!text[to] || now < to) return from;
    from = to + 1;                   /* without the space between them */
  }
}

/* Break the n letters of a text that are too long for one row at the space that
 * makes two of about the same length; the first one also has the name in it. */
static void wrap(char* text, int n){
  int cut = n;
  if (n + name_letters > WRAP){
    int best = n;
    for (int i = 0; i < n; i++){
      int off = fx_abs(i + name_letters - (n - i - 1));
      if (text[i] == ' ' && off < best){
        best = off;
        cut = i;
      }
    }
  }
  nrows = cut == n ? 1 : 2;
  int first = fx_min(cut, ROW - name_letters);
  int second = fx_clamp(n - cut - 1, 0, ROW);
  for (int i = 0; i < first; i++) rows[0][i] = text[i];
  for (int i = 0; i < second; i++) rows[1][i] = text[cut+1+i];
  rows[0][first] = 0;
  rows[1][second] = 0;
}

int story_rows(void){ return shown < 0 ? 0 : nrows; }

int story_width(void){
  int n = length(rows[0]) + name_letters;
  return nrows > 1 ? fx_max(n, length(rows[1])) : n;
}

void story_draw(int how){
  /* The text stays until shortly before the next line. */
  int now = queued && started && left > 8 && save.subtitles ? queue[0] : -1;
  int from = 0;
  int to = 0;
  char* text = "";
  if (now >= 0){
    int ticks = script_lines[now].ticks;
    text = script_lines[now].text;
    from = part_at(text, (ticks + GAP - left) * length(text) / fx_max(ticks, 1) + EARLY, &to);
  }
  if (now == shown && from == shown_from && how != STORY_ANEW) return;
  shown = now;
  shown_from = from;
  hud_late(how == STORY_ALONG);
  hud_wipe(STORY_ROW, STORY_ROW + 5);
  if (now >= 0){
    int who = script_lines[now].who;
    name_letters = length(names[who]);
    wrap(text + from, to - from);
    int col = (HUD_COLS - length(rows[0]) - name_letters) >> 1;
    hud_text(col, STORY_ROW, story_ink[who], names[who]);
    hud_text(col + name_letters, STORY_ROW, INK_WHITE, rows[0]);
    if (nrows > 1) hud_center(STORY_ROW + 2, INK_WHITE, rows[1]);
  }
  hud_late(0);
}
