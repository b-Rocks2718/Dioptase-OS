#ifndef CLEAVE_SYNTH_H
#define CLEAVE_SYNTH_H

/* Everything that sounds, four milliseconds at a time: voices, music, effects,
 * machines that hum, and the room they are in with its own small noises. It
 * knows nothing of processes and devices; audio.c runs it in a process of its
 * own, tools/host/listen.c on the development machine. */

#define THROATS 4                    /* IDLE, YIELD, SPIN, HALT: WHO_ of score.h */

/* Read the recordings and the notes. Returns 0 or -1. */
int synth_init(void);

/* These are the orders of audio.h. */
void synth_levels(int voice, int music, int effects);
void synth_say(int line);
void synth_hush(void);
void synth_effect(int sound, int loud, int size);
void synth_music(int piece);
void synth_layers(int mask);
void synth_hum(int which, int near);
void synth_room(int kind);

/* The next BLOCK samples for the device. */
void synth_block(short* pcm);

/* How loud a throat was in the last block, 0..255. */
int synth_loudness(int who);

/* Blocks since the piece began; it stays at the end when the piece is over. */
int synth_music_blocks(void);

/* What of a room is heard besides its echo: its steady noise, its sounds that
 * come now and then by chance, both (the default, and all the game uses) or
 * neither. Films made of the game's sounds (tools/trailer.py) turn both off so
 * that every sound is one they placed. Turning the chance sounds on again
 * deals out their waits anew, as entering a room does. */
#define AMBIENCE_BED 1
#define AMBIENCE_EVENTS 2
void synth_ambience(int mask);

#endif
