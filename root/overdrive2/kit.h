#ifndef KIT_H
#define KIT_H
#include "game.h"

/* Somebody on foot in the long tunnel to the city, late, beside a moped whose lamp has gone out (kit.c).
 * Whoever stays behind them, slowly, gives them light to ride by. */
void kit_open(void);
void kit_beat(void);
void kit_draw(struct Frame* f);
#endif
