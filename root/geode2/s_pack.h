#ifndef S_PACK_H
#define S_PACK_H

/* What the pages for one's things share among each other (s_pack.c, s_all.c, s_item.c). */

/* The name of an item at the left of a line, and at the right what it does. */
void item_line(struct Frame* f, int item, int x, int y, int right);
/* The same for a heart one has won. */
void heart_line(struct Frame* f, int heart, int x, int y, int right);
/* What eating it leaves behind for a while: bit BOON_*. */
int food_boons(int item);
/* In two or three words. */
char* charm_does(int charm);

/* s_map.c: what a land is called. */
char* land_name(int biome);

/* s_all.c: everything there is, for creative play. all_tick: 1 when it has been closed. */
void all_show(void);
int all_has(int item);               /* for tests: does it stand there? */
int all_tick(struct Input* in);
void all_draw(struct Frame* f);

/* s_will.c: the hour, the weather, where one is and who else is there, as one likes. The same
 * three. */
void will_show(void);
int will_tick(struct Input* in);
void will_draw(struct Frame* f);

#endif
