#ifndef CLEAVE_SYNTH_H
#define CLEAVE_SYNTH_H

/* Everything that sounds, four milliseconds at a time: voices, music, effects,
 * machines that hum, and the echo of the room they are in. It knows nothing
 * of processes and devices; audio.c runs it in a process of its own. */

#define THROATS 4                    /* IDLE, and the idle threads of the other cores */

/* Read the recordings and the notes. Returns 0 or -1. */
int synth_init(void);

/* These are the orders of audio.h. */
void synth_levels(int voice, int music, int effects);
void synth_say(int line);
void synth_hush(void);
void synth_effect(int sound, int loud);
void synth_music(int piece);
void synth_hum(int which, int near);

/* The next BLOCK samples for the device. */
void synth_block(short* pcm);

/* How loud a voice was in the last block, 0..255. */
int synth_loudness(int throat);

/* Blocks since the piece began; it stays at the end when the piece is over. */
int synth_music_blocks(void);

#endif
