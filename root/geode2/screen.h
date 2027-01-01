#ifndef SCREEN_H
#define SCREEN_H

/* Taking the display from the terminal and giving it back. */

/* Clear the terminal, make the tile layer transparent but for the rows under the
 * pixel layer that a program cannot reach, hide the sprites. */
void screen_open(void);
void screen_close(void);

/* Text that the system has written over the picture goes away. */
void screen_wipe(void);

#endif
