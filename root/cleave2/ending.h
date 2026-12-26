#ifndef CLEAVE_ENDING_H
#define CLEAVE_ENDING_H

/* The moments of the story in which the game does something else than being
 * played: before the title for somebody who has never seen it, and at the end. */

/* Events of the last rooms that bring the end about (their regions are in
 * tools/realms/, what is said there in tools/story_words.py). */
#define BEAT_PART 50                 /* in kernel_desk: gone out by the arch */
#define BEAT_SONG 51                 /* in hub_hall: up on the balcony, afterwards */
#define BEAT_LAST 52                 /* there, raised by the game when the song is over */

/* A desk, a lamp, an empty hand; then the picture parts and is gone. */
void ending_before(void);

/* Somebody has gone out by the arch, with a word in the slot. The iris is shut.
 * When this returns the player is the other one, in the same room, and it is
 * still shut. */
void ending_return(void);

/* The song: ending_song starts it; ending_sings is 1 until it is over, or broken
 * off by ending_stop. ending_tick is called for every picture meanwhile, `ticks`
 * after the last one. */
void ending_song(void);
int ending_sings(void);
void ending_tick(int ticks);
void ending_stop(void);

#endif
