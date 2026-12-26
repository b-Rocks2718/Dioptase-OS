#ifndef CLEAVE_GAME_H
#define CLEAVE_GAME_H

/* The game, from its title and back to it, until the player leaves it there. */
void game_run(void);

/* Play one region by itself, from where it begins, with both ends of the cleft
 * in hand if it gives them: for whoever builds it. With a tape the
 * recording of that name in data/ moves the player at first. */
void game_visit(int region, char* tape);

/* Play the recorded solution of a region without a player, or with a negative
 * number of all that have one. */
void game_watch(int region);

/* Give the keyboard, the screen and the sound back, and end the other processes.
 * After any of these, or out of the middle of them when Ctrl-C was pressed. */
void game_close(void);

/* What there is to say once the terminal has its screen back: a line for a file
 * that could not be used, and one for each region that game_watch has played to
 * its end. Returns their number, and how many of them are failures. */
int game_report(int* failures);

/* One picture of whatever is going on behind a menu, and the passing of time
 * with it. */
void game_backdrop(void);

/* What goes on in every picture, whatever it shows: words, and the lights of
 * those who say them. */
void game_pass(int ticks);

/* The iris between two places: 0 shut .. IRIS_OPEN (hud.h). iris_go sets where it
 * is to go and the colour of its rim, iris_move takes it n ticks on and returns 1
 * when it has just arrived. */
extern int iris;
void iris_go(int goal, int ink);
int iris_move(int n);
void iris_shut(void);

/* Darken what is behind the subtitle in the next picture. */
void game_subtitle(void);

/* Music and sounds of a region, from the beginning. */
void game_music(int region);

#endif
