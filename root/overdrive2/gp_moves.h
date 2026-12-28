#ifndef GP_MOVES_H
#define GP_MOVES_H
#include "gp.h"

/* Things that move on one track only (gp_moves.c). */
void moves_open(void);
void moves_beat(void);
void moves_draw(struct Frame* f);
/* What a track leaves of the hold of each car's wheels, 256: all of it. moves_open sets them back. */
extern short g_hold[RACERS];

/* Pieces that are drawn only from some places of the lap (gp_zone.c). */
void zones_open(void);
void zones_beat(void);
/* Whether a named group of faces is there. */
void chunk_show(int chunk, int there);

void corniche_open(void);
void corniche_beat(void);
void corniche_draw(struct Frame* f);
/* A handful of coloured paper, shot up at a place of the lap. */
void show_confetti(int at, int side);

void harbour_show_open(void);
void harbour_show_beat(void);
void harbour_show_draw(struct Frame* f);

void salt_show_open(void);
void salt_show_beat(void);
void salt_show_draw(struct Frame* f);

void eleven_open(void);
void eleven_beat(void);
void eleven_draw(struct Frame* f);

void spiral_open(void);
void spiral_beat(void);
void spiral_draw(struct Frame* f);

void drowned_open(void);
void drowned_beat(void);
void drowned_draw(struct Frame* f);

void hotel_open(void);
void hotel_beat(void);
void hotel_draw(struct Frame* f);

void gondola_open(void);
void gondola_beat(void);
void gondola_draw(struct Frame* f);
void signal_open(void);
void signal_beat(void);
void signal_draw(struct Frame* f);
void ferry_open(void);
void ferry_beat(void);
void ferry_draw(struct Frame* f);
void docks_open(void);
void docks_beat(void);
void docks_draw(struct Frame* f);
void rain_open(void);
void rain_beat(void);
void rain_draw(struct Frame* f);
void mile_open(void);
void mile_beat(void);
void mile_draw(struct Frame* f);
void ice_open(void);
void ice_beat(void);
void ice_draw(struct Frame* f);
/* Takes back the figure that was drawn last if the eye is in it: whoever has run into a tram wants to see the street, not
 * the tram from within. Half its length, half its width, its height, 16.16 m. 1: it is gone. */
int moves_round_eye(struct Frame* f, struct FigureDraw* d, int half, int wide, int high);
void pipes_open(void);
void pipes_beat(void);
void pipes_draw(struct Frame* f);
void night_lap_open(void);
void night_lap_beat(void);
void night_lap_draw(struct Frame* f);
#endif
