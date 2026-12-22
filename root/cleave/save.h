#ifndef CLEAVE_SAVE_H
#define CLEAVE_SAVE_H

/* What is kept between two evenings: how far somebody got, their best runs,
 * and the settings. */

#define CHAMBERS 13                  /* data/c00.lvl .. c12.lvl */

struct Save {
  int magic;
  int bytes;                         /* sizeof(struct Save), so that an older one is not misread */
  int reached;                       /* furthest chamber that may be entered */
  int next;                          /* chamber to go on with */
  int finished;                      /* times the last one was left */
  int best_ticks[16];                /* by chamber, 0 if it was never solved */
  int best_clefts[16];
  int deaths;
  int mouse;                         /* 1..9 */
  int invert;
  int edge;                          /* keep turning at the edge of the window */
  int voice;                         /* loudness, 0..8 */
  int music;
  int effects;
  int subtitles;
  int clock;                         /* show the time spent in a chamber */
  int rate;                          /* show pictures per second */
};

extern struct Save save;

/* Read the file, or start afresh. */
void save_load(void);

/* Write it. A read-only disk is not worth a message. */
void save_store(void);

#endif
