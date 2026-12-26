#ifndef INPUT_H
#define INPUT_H

/* Keyboard and mouse. Keys arrive as raw presses and releases from the terminal; the
 * mouse as relative motion of a pointer that is free to leave the emulator's window,
 * and is not heard of while it is outside. (From CLEAVE 2, whose hand it is.) */

/* What the player does in one tick. */
struct Input {
  int held;                          /* IN_*: controls that are down */
  int pressed;                       /* those that went down since the last tick */
  int turn;                          /* to look right and up, 65536 to the turn */
  int look;
  int slot;                          /* 1..9: a place of the belt was chosen, else 0 */
  int scroll;                        /* steps of the wheel, towards the user positive */
};
#define IN_FORWARD 1
#define IN_BACK 2
#define IN_LEFT 4
#define IN_RIGHT 8
#define IN_JUMP 16
#define IN_RUN 32
#define IN_USE 64
#define IN_DIG 128
#define IN_PUT 256
#define IN_DOWN 512                  /* sink, climb down */
#define IN_MENU 1024
#define IN_HOLD 2048                 /* look closer: the view narrows */
#define IN_FLY 4096                  /* free play: toggle flying (F) */
#define IN_PALETTE 8192              /* free play: toggle all-blocks picker (B) */
#define IN_TIME 16384                /* free play: jump time of day (T) */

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
/* Take in everything that has arrived. Once a picture. */
void input_poll(void);
/* The next key press, oldest first, or 0. For menus. */
int input_key(void);
/* Controls for one tick of play. */
void input_tick(struct Input* in);
/* Forget presses and motion from before now. A key that is still held, like the one
 * that has just closed a menu, does nothing until it is pressed again. */
void input_calm(void);

#endif
