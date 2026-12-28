#ifndef S_DAWN_H
#define S_DAWN_H
#include "game.h"

/* The picture between two days (s_dawn.c). */

/* A world has been entered, or a morning has come: from here on it is counted. */
void dawn_mark(void);
void dawn_begin(void);
/* Once a tick: 1 while it is shown, and the world stays dark. */
int dawn_tick(struct Input* in);
int dawn_shown(void);
void dawn_draw(struct Frame* f);

#endif
