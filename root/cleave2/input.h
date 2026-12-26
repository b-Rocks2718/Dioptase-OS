#ifndef CLEAVE_INPUT_H
#define CLEAVE_INPUT_H
#include "world.h"

/* Keyboard and mouse. Keys arrive as raw presses and releases from the
 * terminal; the mouse as relative motion of a pointer that is free to leave the
 * emulator's window, and is not heard of while it is outside. */

/* Presses of mouse buttons, reported like keys. */
#define KEY_CLICK_LEFT 240
#define KEY_CLICK_RIGHT 241
#define KEY_TAB 9

/* Settings, chosen in the menu. */
extern int input_speed;              /* mouse speed, 1..9 */
extern int input_invert;             /* pushing the mouse away looks down */
extern int input_edge;               /* keep turning while the pointer is held at the window's edge */

/* Switch the keyboard to raw records, and back. */
void input_open(void);
void input_close(void);

/* Take in everything that has arrived. Call once per picture. */
void input_poll(void);

/* The next key press, oldest first, or 0. For menus. */
int input_key(void);

/* Controls for one tick of play. */
void input_tick(struct Input* in);

/* Forget presses and motion that came before now. A key that is still held, like
 * the one that has just closed a menu, does not jump, use or shoot until it is
 * pressed again. */
void input_calm(void);

/* The pointer is known to be here (640 x 480): someone clicked on a thing
 * drawn there. */
void input_pointer(int x, int y);

/* Where the pointer probably is. Returns whether it has moved since the last
 * time this was asked. */
int input_point(int* x, int* y);

#endif
