#ifndef CLEAVE_STORY_H
#define CLEAVE_STORY_H

/* What the machine's idle threads say: which line comes when, and its
 * subtitles. The lines are written in tools/script.py. */

#define WHO_IDLE 0
#define WHO_YIELD 1
#define WHO_SPIN 2
#define WHO_HALT 3
#define WHO_ALL 4                    /* only when they sing */

/* One thing that is said. text is the subtitle. */
struct Line {
  int where;                         /* number of a region, or WHERE_ANY, or WHERE_REALM minus REALM_* */
  int event;
  int who;
  int ticks;                         /* how long it takes to say, 60 to the second */
  char* text;
};
#define SCRIPT_MAX 520
#define WHERE_ANY -1
#define WHERE_REALM -10
extern struct Line script_lines[SCRIPT_MAX];           /* script.c */
extern int script_count;

/* The words of the song at the end: event is the tick at which a line begins. */
#define SONG_MAX 40
extern struct Line song_lines[SONG_MAX];
extern int song_count;

/* Events 1..63 belong to the regions; these the game raises itself. */
#define STORY_ENTER 64               /* the region is entered for the first time */
#define STORY_AGAIN 65               /* and later */
#define STORY_HINT 66                /* 66, 67, 68: asked for in the pause list */
#define HINTS 3
#define STORY_VOID 70
#define STORY_BURNT 71
#define STORY_WAITING 72             /* nobody has moved for a while */
#define STORY_BACK 73                /* somebody goes on with an earlier game */
#define STORY_WATCH 74               /* before showing how it is done */
#define STORY_NOW_YOU 75             /* and after */
#define STORY_PASS 76                /* somebody is let past a room */
#define STORY_BENCH 77               /* on a bench: a realm's lines one after the other */
#define STORY_BENCH_AFTER 78         /* the same, and BACK and WAITING, when the one who lives there has */
#define STORY_BACK_AFTER 79          /* been set free */
#define STORY_WAITING_AFTER 80
#define STORY_LATE 100               /* + n: the hint to be given once event n of the region has happened */

/* Fall silent and forget what was still to be said. */
void story_stop(void);

/* Say the lines of an event: after the one being spoken, instead of any that
 * have not begun. Returns whether there are any. */
int story_raise(int where, int event);

/* Say one of the lines for an event of a region, the n-th, counted round and
 * round. Returns whether there is one. */
int story_one(int where, int event, int n);

/* Say one of the remarks that fit a region for an event, unless something is
 * being said. */
void story_remark(int region, int event);

/* Say line n, from 0, of those that belong to an event in the realm of a region.
 * Returns whether there is one. */
int story_next(int region, int event, int n);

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
#define STORY_ALONG 0
#define STORY_NOW 1
#define STORY_ANEW 2
void story_draw(int how);

#define STORY_ROW 51                 /* cell row its text starts in */

/* Colours of the four on the tile layer (hud.h). */
extern int story_ink[5];

#endif
