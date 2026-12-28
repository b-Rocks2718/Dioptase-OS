#ifndef FLEET_H
#define FLEET_H
/* The boats and shore lights of the harbour. All distances are 16.16 metres.
 * Call fleet_beat after waves_beat, once a beat, even during cutaways. */
#include "game.h"
#define FLEET_SIZE 120

/* Forget the last crossing when beginning or restoring the game. */
void fleet_open(void);
/* Bring the lamps of the quays down to the boats. */
void fleet_board(void);
/* Marshal the front rank at the ditch for the first sortie. */
void fleet_ready(void);
/* Start the crossing through a particular opening in the Wall. */
void fleet_go(int x, int y);
/* Move the boats and settle any wet towers. */
void fleet_beat(void);
/* Include wakes, reflections and the nearest hulls in the picture. */
void fleet_draw(struct Frame* f);
/* Number of boats through the present wave, out of FLEET_SIZE. */
int fleet_safe(void);
/* A point on the water in the middle of the company, x, y, z. */
void fleet_middle(int* p);
/* Start settling one tower, 0 through 4 around the harbour, 5 for Drips. */
void towers_fall(int k);
#endif
