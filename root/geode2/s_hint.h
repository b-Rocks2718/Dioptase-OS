#ifndef S_HINT_H
#define S_HINT_H

/* Keys as small pictures, when they are first of use (s_hint.c). */

extern int hints_wanted;             /* a setting */
/* Once a tick with what the player does, also while a page is open. */
void hint_tick(struct Input* in);
void hint_draw(struct Frame* f);
int hint_shown(void);
/* Another world has been entered. */
void hint_clear(void);
/* Has nothing been made yet, so that the list should say what a click does? */
int hint_make(void);

#endif
