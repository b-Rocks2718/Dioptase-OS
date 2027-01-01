#ifndef S_LORE_H
#define S_LORE_H

/* The book of what one has found out about the world (s_lore.c). (The story has a book of its
 * own, book.c.) */

int lore_open(void);
void lore_toggle(void);
void lore_tick(struct Input* in);
void lore_draw(struct Frame* f);
/* Once a tick while one plays: who is in sight, which land this is. */
void lore_look(void);
/* A new page is told of at the edge of the picture. */
void lore_news(struct Frame* f);
void lore_clear(void);
void lore_home(void);                /* told in the same place: from now on one wakes here */
/* A creature (MOB_*) has left an item; it has been hurt in a way (HOW_*). */
void lore_left(int kind, int item);
void lore_hurt(int kind, int how);
/* Is this moment wanted as the view of a land? Then lore_shot takes it, VIEW_W x VIEW_H. */
int lore_wants(void);
void lore_shot(unsigned short* picture);
/* The files of a world's book go with it. */
void lore_forget(int slot);

/* The figures of the creatures for another page: `step` 0 .. FIGURE_STEPS - 1 draws a third of one each into
 * the canvas; the kind (MOB_*) and the name of the i-th, 0 after the last; and one on a page,
 * 46 x 38. */
#define FIGURE_STEPS 78
void figure_make(int step);
int figure_kind(int i, char** name);
void figure_draw(struct Frame* f, int i, int x, int y);

/* The item that stands for a land: what it is made of (s_will.c). */
int land_sign(int biome);

#endif
