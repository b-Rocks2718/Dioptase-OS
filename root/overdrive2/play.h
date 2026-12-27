#ifndef PLAY_H
#define PLAY_H

/* The game on the machine: keys, beats, pictures, until it is left. */
void play_run(void);
/* Somebody who only follows the road drives through a region; how many pictures a second there were on
 * each piece of it goes to /overdrive2/drive.txt. */
int play_drive(char* region, int seconds);
#endif
