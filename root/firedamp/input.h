#ifndef FIREDAMP_INPUT_H
#define FIREDAMP_INPUT_H

/* Keyboard and mouse. Keys arrive as raw presses and releases from the
 * terminal; the mouse as relative motion, from which a pointer of our own is
 * kept, in the 640 x 480 pixels of the screen. */

/* Mouse buttons, reported like keys. */
#define KEY_CLICK_LEFT 240
#define KEY_CLICK_RIGHT 241

/* Keys that are not characters, as docs/mem_map.md numbers them. Letters come
 * in lower case, with or without shift. */
#ifndef KEY_ENTER
#define KEY_ENTER 13
#endif
#ifndef KEY_BACKSPACE
#define KEY_BACKSPACE 8
#define KEY_RIGHT 133
#define KEY_LEFT 134
#define KEY_DOWN 135
#define KEY_UP 136
#endif
#define KEY_TAB 9
#define KEY_SHIFT 225
#define KEY_SHIFT_RIGHT 229

extern unsigned char input_held[256];  /* by key: 1 while it is down */
extern int input_x;
extern int input_y;
extern int input_moved;              /* refresh of the last motion of the mouse, or a long time ago */
extern int input_wheel;              /* notches it was turned towards the player since somebody set this to 0 */

/* Switch the keyboard to raw records, and back. */
void input_open(void);
void input_close(void);

/* Take in everything that has arrived. Call once per picture. */
void input_poll(void);

/* The next key press, oldest first, or 0. */
int input_key(void);

/* Forget the presses that came before now. */
void input_calm(void);

#endif
