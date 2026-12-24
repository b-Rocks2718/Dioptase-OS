#ifndef FIREDAMP_CREW_H
#define FIREDAMP_CREW_H

/* The worker processes: they move matter, spread light and paint pictures, while
 * the main process plays the game. */

#define CREW_MAX 3

/* Reserve the shared memory and map the screen. Returns 0 or -1. */
int crew_init(void);

/* Fork the workers. They live as long as the game does, so call it after all shared
 * memory is set up and the files they paint from are mapped (plat.h): what is
 * mapped later they do not see. Without spare cores the main process does all the
 * work itself in crew_show. */
void crew_start(void);

/* Tell the workers to leave and collect them. */
void crew_stop(void);

/* Hand over the scene that has been filled (scene.h): it is carried out, painted
 * and shown at a refresh. Waits until the picture before it is painted, helping
 * along, and then begins the next scene. */
void crew_show(void);

/* Lend a hand while there is nothing else to do: returns soon. */
void crew_help(void);

/* Wait until every picture handed over is on the screen, and the workers do
 * nothing: then the world may be changed freely. */
void crew_rest(void);

/* Have piece(0) .. piece(count - 1) done by everybody, in any order, and wait
 * until they are finished. For building a world; crew_rest first. */
void crew_share(void (*piece)(int number), int count);

#endif
