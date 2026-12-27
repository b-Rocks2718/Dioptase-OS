#ifndef SAVE_H
#define SAVE_H

/* What is remembered (save.c): struct State of game.h, in one of two files. */

/* Read the newer good one into st. 0, or -1: there is none. */
int save_read(void);
void save_write(void);
/* An empty night: st as it is at the very beginning. The files stay until the next save_write. */
void save_new(void);
#endif
