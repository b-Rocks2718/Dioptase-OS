#ifndef FILMS_H
#define FILMS_H
#include "game.h"

/* The films on the walls (film.c, data/film1.flm ...): one at a time, silent, twelve pictures a second,
 * put into the small picture that faces with FACE_FILM show. */

void film_open(void);
/* Every beat for each wall of the region: it runs while we are near. */
void film_near(int thing);
/* Run it now, wherever we are. */
void film_start(int thing);
void film_beat(void);
/* Before a frame is drawn: bring the small picture up to date. */
void film_draw(void);
/* The film that runs, 0: none; and how far it is, 0..256. */
int film_runs(void);
int film_how_far(void);
#endif
