#ifndef SAVE_H
#define SAVE_H

/* What is remembered (save.c). */
/* Read the game that is kept into st: 0, or -1 if there is none. */
int save_read(void);
void save_write(void);
/* st as at the very beginning. */
void save_new(void);
/* The land as we have changed it: read it after the land has been unpacked and before anything asks for it; forget it. */
void save_land_read(void);
void save_land_forget(void);
/* Only see whether there is anything (save_land_kept), without touching the land. */
void save_land_look(void);
void save_land_wake(void);
/* How many blocks the file holds. */
int save_land_kept(void);
/* 1 while the disk does not take what is written to it. */
int save_failed(void);
/* Keep one block that has changed; call it with every beat. `all`: everything that is left. */
void save_land_beat(int all);
#endif
