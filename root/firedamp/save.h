#ifndef FIREDAMP_SAVE_H
#define FIREDAMP_SAVE_H

/* The state of a game (struct Saved in game.h) on the disk. */

/* A file that is written again and again and must not get lost. The system writes over
 * a file in its place, so one that is cut short in the middle, by a second Ctrl-C or a
 * lost machine, is worth nothing. There are therefore two of them, written by turns: the
 * one from the time before is still whole then. */
struct Pair {
  char* name;
  char* other;
  int times;                         /* how often it has been written, by the newer of the two */
};

/* What is in the newer one that is whole, and to write over the older one. The last two
 * of the words belong to these functions. Read before you write: only then it is known
 * which one is the older. Both return -1 if nothing comes of it. */
int pair_read(struct Pair* p, int* data, int words);
int pair_write(struct Pair* p, int* data, int words);

/* Room for a file; -1 if there is none. */
int save_init(void);

/* Copy a whole state. An assignment would do the same, but bcc writes out every
 * word of it, 30 KB of code each time. */
struct Saved;
void save_copy(struct Saved* to, struct Saved* from);

/* What the options say goes from one state to another. */
void save_settings(struct Saved* to, struct Saved* from);

/* Begin a new game. The settings stay as they are, and what was done before in the
 * deep shaft, for the shift's wagers and against the great ones. */
void save_fresh(void);

/* Read the last game. Returns 0, or -1 if there is none. */
int save_read(void);
void save_write(void);
void save_write_of(struct Saved* state);   /* one that is not in `saved` now */

/* A visit to a stratum that was asked for on the command line: nothing is written
 * down until it is over. */
void save_visit(int on);
int save_visits(void);

/* What Wick would have by the time it comes to a stratum, for beginning there. */
void save_equip(int stratum);

/* What comes next costs, embers; 0 if there is no more of it. */
int save_price_heat(void);
int save_price_flame(void);
int save_price_ring(void);

#endif
