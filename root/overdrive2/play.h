#ifndef PLAY_H
#define PLAY_H

/* The game on the machine: keys, beats, pictures, until it is left. */
void play_run(void);
/* Somebody who only follows the road drives through a region; how many pictures a second there were on
 * each piece of it goes to /overdrive2/drive.txt. */
int play_drive(char* region, int seconds);
/* The same for a race of the Grand Prix in which nobody plays: the track by its name; `less`: what is left out (Prix.less; 4: the
 * others). */
int play_prix(char* track, int seconds, int less);
/* One with three laps to the end, until the page of its results has stood for five seconds; then a line in drive.txt. */
int play_finish(char* track);
#endif
