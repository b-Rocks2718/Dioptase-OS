#ifndef CLEAVE_STORY_H
#define CLEAVE_STORY_H

/* The voice of the machine's idle thread: which line comes when, and its
 * subtitles. The lines are written in tools/script.py. */

/* One thing it says. text is the subtitle. */
struct Line {
  int chamber;                       /* -1: a remark that fits anywhere */
  int event;
  int ticks;                         /* how long it takes to say, 60 to the second */
  char* text;
};
#define SCRIPT_MAX 128
extern struct Line script_lines[SCRIPT_MAX];           /* script.c */
extern int script_count;

/* The words of the song at the end: event is the tick at which a line begins,
 * and chamber is 1 where all four voices sing. */
#define SONG_MAX 24
extern struct Line song_lines[SONG_MAX];
extern int song_count;

/* Events the game raises itself; the others come from the chambers. */
#define STORY_START 0
#define STORY_AFTER 9                /* the song is over */
#define STORY_DONE 20
#define STORY_VOID 21
#define STORY_BURNT 22
#define STORY_WAITING 24
#define STORY_BACK 26                /* somebody goes on with an earlier game */
#define STORY_WATCH 27               /* before showing how it is done */
#define STORY_NOW_YOU 28             /* and after */
#define STORY_SKIP 29
#define STORY_HINT 30
#define STORY_HINT_CAVERN 31         /* the last chamber's, once its loop is broken */

/* Fall silent and forget what was still to be said. */
void story_stop(void);

/* Say the lines of an event: after the one being spoken, instead of any that
 * have not begun. */
void story_raise(int chamber, int event);

/* Say one of the remarks for an event, unless something is being said. */
void story_remark(int event);

void story_tick(int ticks);

/* Whether anything is being said or waiting to be. */
int story_busy(void);

/* The subtitle has this many rows of text, 0 to 2, and is this many letters
 * wide. */
int story_rows(void);
int story_width(void);

/* Write the subtitle if it has changed: along with the next picture, or at
 * once where no pictures are drawn; or write it once more, at once, after the
 * screen was wiped. */
#define STORY_LATE 0
#define STORY_NOW 1
#define STORY_AGAIN 2
void story_draw(int how);

#define STORY_ROW 51                 /* cell row its text starts in */

#endif
