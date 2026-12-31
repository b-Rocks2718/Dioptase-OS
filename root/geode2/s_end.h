#ifndef S_END_H
#define S_END_H
#include "s_guard.h"

/* The end of the endless world (s_end.c): what comes after the Eclipse has been brought down, and
 * the page with everything somebody has done until then. */

#define LIGHTS_FALLEN 256            /* in sb.lights: it lies there and waits for a hand */

void end_begin(void);
void end_tick(void);
void end_draw(struct Frame* f);
void end_hud(struct Frame* f);
/* E before what lies there: 1 if that was it. */
int end_use(void);
/* Has the hand been laid on it, so that nothing can take the end away any more? */
int end_given(void);
/* The star over the disc: 0 it is dark, 1 it is not up there, 2 it shines. */
int end_star(void);
/* How white the picture is just now, as Frame.white has it. */
int end_white(void);
/* The page: show it, is it there, a tick of it, and its picture. */
void end_page(void);
int end_shown(void);
void end_page_tick(struct Input* in);
void end_page_draw(struct Frame* f);

/* s_guard_eclipse.c: how it is drawn, and its row of hearts. lights, beats: bit HEART_*. */
void eclipse_ball(struct Frame* f, int pose, int y);
void eclipse_ring(struct Frame* f, int y, int lights, int lit);
void eclipse_row(struct Frame* f, int lights, int beats, int way_down);
void eclipse_pillars(int lit);
int eclipse_tone(int heart);
int eclipse_height(void);
void eclipse_turns(int by);
int eclipse_flash(void);

#endif
