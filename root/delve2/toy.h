#ifndef TOY_H
#define TOY_H

struct Frame;

/* The house in the house, at the north wall of the playroom (toy.c). house_begin and the other
 * hooks of r_house.c call these. */
void toy_begin(void);
void toy_tick(void);
void toy_draw(struct Frame* f);
/* A sign has come to it, or was said aloud before it: 1 if it heard. */
int toy_sign(int sign, int x, int y, int z);
/* A spark has hit something here. */
void toy_struck(int x, int y, int z);

/* What the toy needs of the great house (r_house.c). */
/* Open the playroom's turning door, or slam it; one that is shut already turns its paper over. */
void house_play_door(int open);
/* Set a hanging lamp's brightness, 0..16, and show the shade that goes with it. */
void house_shade(char* name, int bright);
/* One of the chalk pictures: MARK_*. `at` is its middle, right and up are the directions it
 * lies in, 2.14, `unit` the length of one of its units, 16.16 m, `size` as in struct Stroke. */
void house_mark(struct Frame* f, int mark, int* at, int* right, int* up, int unit, int size, int colour);
#define MARK_BOWL 0
#define MARK_CUP 1
#define MARK_HORSE 2
#define MARK_CLOCK 3
#define MARK_BOOK 4
#define MARK_BED 5
#endif
