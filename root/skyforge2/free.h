#ifndef FREE_H
#define FREE_H
#include "game.h"

/* Free flight (free.c): the whole land without orders. The zones follow each other as one crosses it; the Centipede runs its
 * round, mantas lie off the coast, a column is on its road, and now and then a swarm takes an interest in us. */
void free_open(void);
void free_beat(void);
/* 0..16: how much of the picture is light while one zone turns into another. */
int free_flash(void);

#endif
