#ifndef RADIO_H
#define RADIO_H
#include "game.h"

/* The radio (radio.c): which piece plays and how much of it, who speaks, and what the display shows. */

/* Read data/lines.txt. 0, or -1. */
int radio_load(void);
void radio_beat(void);
void radio_draw(struct Frame* f);

/* Say the lines of this name in data/lines.txt, one after the other. Those whose name begins with a
 * star may be said again, all others only once in a night. 0 if there is nothing (more) to say. */
int radio_tell(char* name);
/* The same with a name of two parts: "odette", "_first". */
int radio_tell_about(char* what, char* which);
/* As if these lines had been said already. */
void radio_skip(char* name);
/* Forget what is still to be said. */
void radio_hush(void);
/* Whether somebody speaks or is about to. */
int radio_busy(void);

/* A cassette goes in, or comes out again; the next one of those that have been found, or the station. */
void radio_tape(int number);
void radio_next(void);
/* One has been found: it plays until we come to another place. */
void radio_found(int number);
void radio_arrive(void);
/* No music for so many beats: for places where one should hear something else, or nothing. Call it again
 * and again as long as that is so. */
void radio_still(int beats);
/* A rival's piece with its LAYER_STAGE_* instead; 0: the cassette again. */
void radio_piece(int piece, int layers);
/* What the display shows when nobody speaks: a line of its own for some beats. */
void radio_note(char* text, int beats);
/* The words on the back of a postcard, in handwriting, from this corner on. */
void radio_card(struct Frame* f, int card, int x, int y);
#endif
