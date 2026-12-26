#ifndef CLEAVE_STREAM_H
#define CLEAVE_STREAM_H

/* Which regions are in memory. The one the player is in is, always, and the two
 * behind the gates nearest to them follow while they play: read by one process,
 * painted by the workers between two pictures, and joined to their neighbours
 * when they are complete. Until then a gate leads nowhere, and what depends on
 * that keeps its door shut. */

/* Begin in a region, at one of its gates (or a negative number: where it begins),
 * with nothing else in memory. Returns 0, or -1 if it cannot be read. Takes a
 * second or two; `meanwhile` is called for every refresh of the display. */
int stream_begin(int region, int gate, void (*meanwhile)(void));

/* Once a picture while somebody plays. stream_lamps, which is a part of it, paints
 * anew what looks different in a region whose lamps have been switched; it is for
 * recordings, which stay where they are. */
void stream_tick(void);
void stream_lamps(void);

/* The region the player is in, and the gate they came by, or -1. */
int stream_region(void);
int stream_gate(void);

/* Whether they have come into another region since this was last asked. */
int stream_arrived(void);

/* The region the player is in from its beginning, and them back at the gate they
 * came by. */
void stream_again(void);

/* A region that could not be read, or -1. */
int stream_broken(void);

#endif
