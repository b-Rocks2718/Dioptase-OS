#ifndef CLEAVE_SAVE_H
#define CLEAVE_SAVE_H
#include "world.h"

/* What is kept between two evenings: where somebody was, what has changed for
 * good, and the settings. */

/* Controls that the player has used by themselves, and need not be shown. */
#define TAUGHT_LOOK 1
#define TAUGHT_WALK 2
#define TAUGHT_JUMP 4
#define TAUGHT_USE 8
#define TAUGHT_TEAL 16
#define TAUGHT_AMBER 32
#define TAUGHT_PAUSE 64
#define TAUGHT_SWAP 128
#define TAUGHT_TEAR 256              /* out of still light */

/* The file that a game is kept in. */
struct Save {
  int magic;
  int bytes;                         /* sizeof(struct Save), so that an older one is not misread */
  int regions;                       /* region_count when it was written; there may be more by now */
  int region;                        /* where to go on, or -1 before the beginning */
  int gate;                          /* the gate of it that they came by */
  int tools;                         /* as in world.h, */
  int number;                        /* last_number, */
  int memory[MAX_REGIONS];           /* and world_memory */
  int been[4];                       /* regions that have been entered, bits */
  int solved[4];                     /* and those whose end was reached */
  int heard[256];                    /* events of which has been spoken, bits: two words to a region */
  int taught;                        /* TAUGHT_* */
  int seat[8];                       /* how much has been told on the benches of each realm */
  int finished;                      /* times the end was seen */
  int sung;                          /* and times that the song after it was heard to its last note */
  int word;                          /* what was said there, */
  int ended;                         /* in which jiffy */
  int read[2];                       /* lines of the log that have been looked at in the hall, bits */
  int met;                           /* and the machine has been switched off and on since */
  int clock;                         /* jiffies since the machine was started, when this was written */
  int ticks;                         /* played, */
  int clefts;                        /* cut, */
  int deaths;                        /* and died, in this game */
  int mouse;                         /* 1..9 */
  int invert;
  int edge;                          /* keep turning at the edge of the window */
  int voice;                         /* loudness, 0..8 */
  int music;
  int effects;
  int subtitles;
  int rate;                          /* show pictures per second */
};

extern struct Save save;

/* Read the file, or start afresh. Afterwards save_rebooted tells whether the
 * machine has been started again since it was written. */
void save_load(void);
extern int save_rebooted;

/* Write it. A read-only disk is not worth a message. */
void save_store(void);

/* Forget the game, but not the settings. */
void save_begin(void);

/* Put a bit into been or solved, or ask for it. */
int save_bit(int* set, int region);
void save_mark(int* set, int region);

#endif
