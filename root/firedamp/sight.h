#ifndef FIREDAMP_SIGHT_H
#define FIREDAMP_SIGHT_H

/* What hangs on the walls and stands about without being of any use: coats, clocks, engines. Whoever
 * stays beside one of them for a moment is offered to look at it, and is told a line about whose it was
 * or what became of it. The lines go by the names of the stamps and are with each stratum's map (land.h).
 * In the same way the map can tell what the parts of a riddle do that are neither stamps nor have a word
 * for the key E themselves: about a creature by its name, about other things by their kind, and with
 * "spot x y name w h" about any place, w x h cells around it (28 x 76 without these numbers). A spot by the name of
 * "after" is at the place where the great one of the stratum fell, and there is nothing to it before that. */

/* A world is ready: find what there is in it to look at. */
void sight_enter(void);

/* From now on that thing of the map, for whose kind there is a line, tells something else, or nothing (NULL), whether it
 * is done or not: for a stratum in which it has changed. */
void sight_says(int thing, char* text);

/* The spots of that name are around that place from now on, cells: for what does not stay where the map has it. */
void sight_stands(char* name, int x, int y);

/* What key E would do beside one of them, as text for the screen, and its place, 1/256 cells; NULL if
 * there is none, if it has been looked at already, or while there is something better to do. */
char* sight_offer(int* x, int* y);

/* Tell about the one beside Wick, however often. Returns 0 if there is none. */
int sight_use(void);

#endif
