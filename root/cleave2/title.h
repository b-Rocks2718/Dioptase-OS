#ifndef CLEAVE_TITLE_H
#define CLEAVE_TITLE_H

/* The title: a camera that wanders through a place of the game, the name, and a
 * list. Returns one of these. */
#define TITLE_LEAVE 0
#define TITLE_ON 1                   /* go on with the game that is saved */
#define TITLE_NEW 2
int title_run(void);

/* The next picture behind its menus. */
void title_backdrop(int ticks);

#endif
