#ifndef RIBBON_H
#define RIBBON_H
#include "game.h"

/* The trails of light that our wings leave (ribbon.c), and the smoke when little is left of the hull. */

void ribbons_open(void);
void ribbons_beat(void);
void ribbons_draw(struct Frame* f);
/* A third of the hull has gone. */
void ribbon_torn(void);
/* The eight colours of flags, lamps, streamers: 0x0BGR. */
int ribbon_colour(int i);

/* What one sees of the wind: thin lines that go with it (they rise where it rises). */
void streaks_beat(void);
void streaks_draw(struct Frame* f);

#endif
