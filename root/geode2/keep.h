#ifndef KEEP_H
#define KEEP_H

/* What somebody has changed in the endless world: blocks, and what belongs to a place and is
 * no block, for all realms of one saved world. By world place, whatever is in the window. */

/* The block at a place is this one from now on. (set_block does it.) */
void keep_put(int X, int y, int Z, int type);
/* Has somebody changed it since the land was made? */
int keep_made(int X, int y, int Z);
/* What has been changed in a tile: runs of blocks of one kind upwards in a column, a word
 * each, in the order cz, cx, y. They stay where they are until the next keep_put. */
unsigned* keep_tile(int tx, int tz, int* count);
#define KEPT_CZ(e) ((int)((e) >> 27))
#define KEPT_CX(e) ((int)((e) >> 22 & 31))
#define KEPT_Y(e) ((int)((e) >> 15 & 127))
#define KEPT_COUNT(e) ((int)((e) >> 8 & 127) + 1)
#define KEPT_TYPE(e) ((int)((e) & 255))

/* Notes: some words that belong to a place, by kind. keep_note replaces what was there, and
 * with a count of 0 forgets it: 0, or -1 if there is no room. keep_noted copies them out and
 * returns how many there are. */
#define KEEP_WORDS 28
#define NOTE_CHEST 1                 /* stacks: item | count << 16 */
#define NOTE_SEED 2                  /* where a seed points, how long its root is */
#define NOTE_PART 3                  /* where a mover, a drill, a fan looks */
#define NOTE_LEFT 4                  /* at (0, 0, 0) of a tile: the tick at which it was left */
#define NOTE_DONE 5                  /* something that happens once has happened here */
int keep_note(int X, int y, int Z, int kind, unsigned* words, int count);
int keep_noted(int X, int y, int Z, int kind, unsigned* words);

/* Lists of words that belong to a realm and to no place, by number: what is in one of them, `count` 0
 * if there is none; and room for a new one of so many words, 0 to forget it, NULL if there is none.
 * One that has as many words already keeps them, and may be changed from then until the next tick. */
#define LIST_SHIPS 0                 /* and the 63 after it: ships that wait outside the window */
#define LIST_DROPS 64                /* what lies about */
#define LIST_GRAVES 65               /* and the 7 after it: where one has died before the last time */
unsigned* keep_list(int n, int* count);
unsigned* keep_list_new(int n, int count);

/* Take over saved world `slot`, or begin an empty one there: 0, -1, or if there is no world one of
 * those below; then nothing is kept until one is begun. Slot -1: one that is never saved. The state is
 * whatever belongs to a save and is no place, a whole number of words: with the blocks and notes of
 * the last whole save comes the state of that moment. */
#define KEPT_NOTHING 1               /* no files */
#define KEPT_BROKEN 2                /* files, but no save in them is whole */
int keep_open(int slot, int fresh, void* state, int bytes);
/* The realm that places are in from now on. */
void keep_realm(int realm);
/* Begin to save: what has changed since the last time, and the state, which is copied now.
 * keep_tick goes on with it, a little in every tick; keep_flush does the rest at once. 0, or
 * -1 if there can be no file. */
int keep_write(void* state, int bytes);
void keep_tick(void);
void keep_flush(void);
int keep_saving(void);               /* 1 while there is something left to do */
/* 1: the last save did not come to its end, most likely because the disk is full. The one
 * before it is still there, and the next one tries to write everything again. */
int keep_failed(void);
/* The files of a saved world go for good. */
void keep_forget(int slot);
/* Ships that were under way when the world was saved are again, now that its window is there. */
void keep_ships(void);

/* For tests (keep.c, main.c, tools/host/wintest.c). */
unsigned keep_sum(void);
int keep_goods(int item);
int keep_test(int slot, int many, int* took);

#endif
