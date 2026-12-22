#ifndef CLEAVE_VIEW_H
#define CLEAVE_VIEW_H

/* Putting pictures together, and the time between them. */

/* Refreshes of the display since the last call, at least 1 and at most 4: how
 * many ticks to simulate for the next picture. */
int view_ticks(void);

/* The same after waiting for the next refresh, while no picture is drawn. */
int view_wait(void);

/* Do not count the time that has passed until now. */
void view_rest(void);

/* Darken part of the next picture, for text to stand on; in cells of hud.h.
 * times is how often the light is halved. */
void view_shade(int col, int row, int cols, int rows, int times);

/* Send off the picture that the player sees, or that a camera somewhere sees
 * (Q16 metres, 65536 to the turn), with the shades asked for before. */
void view_player(void);
void view_camera(int* pos, int yaw, int pitch, int roll);

#endif
