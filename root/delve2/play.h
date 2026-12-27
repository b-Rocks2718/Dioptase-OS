#ifndef PLAY_H
#define PLAY_H

/* The loop of the game on the machine. */
extern int g_rate;                   /* 1: show how many pictures a second there are */
void play_run(void);
/* How fast the game itself is: at every bed and entry of a region, turning round. The numbers go
 * to /delve2/visit.txt. */
void play_visit(char* region);

#endif
