#ifndef BOOK_H
#define BOOK_H
#include "frame.h"

/* Bookmark the most recent picture encountered in the world. */
void book_found(int bit);
/* A reader has a place in the book, but no part of a saved game changes
 * while reading. Entry 0..7 selects a shape, 8..19 a pair of pictures, 20 the map. */
#define BOOK_MAP 20
void book_choose(int entry, int beat);
/* Make one independent picture. Beat zero is the first frame of opening. */
void book_draw(struct Frame* f, int beat);
/* Read until dismissed. The machine loop leaves the simulation clock alone. */
void book_show(void);
/* Open it at the map the next time. */
void book_at_map(void);
#endif
