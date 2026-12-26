#ifndef CLEAVE_STAGE_H
#define CLEAVE_STAGE_H

/* What the test programs of the development machine have in common: a region by
 * itself in slot 0, and pictures of it. */

/* Read the pictures of the game; with `pictures` get them ready for drawing.
 * Returns 0 or -1. Call from root/cleave2 or set host_root. */
int stage_init(int pictures);

/* Read a region and put the player at its beginning. Returns 0 or -1. */
int stage_load(char* path);

/* Paint the walls of a region that has been read into a slot, and its sky.
 * Returns 0 or -1; does nothing without pictures. */
int stage_paint(int slot);

/* Draw what a camera sees, with the player if there is one, into
 * stage_picture. */
void stage_draw(int* pos, int up, int yaw, int pitch, int roll, int player);

/* The same as the player sees it. */
void stage_look(void);

/* How far the picture has come apart (Frame.split). */
extern int stage_split;
extern struct Frame* stage_frame;
extern unsigned short* stage_picture;

#endif
