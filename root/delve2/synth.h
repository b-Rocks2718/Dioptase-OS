#ifndef DELVE2_SYNTH_H
#define DELVE2_SYNTH_H

/* Core audio synthesizer for DELVE 2: generates 4 ms blocks (100 samples at
 * 25 kHz) of strokes and signs in the active key, layered music, immediate
 * musical moments, slow-time bending, deep calls, distance-scaled effects,
 * continuous hums, and reverberant rooms. Knows nothing about OS processes or
 * audio hardware; audio.c drives it in a forked process on Dioptase-OS and
 * tools/host/listen.c drives it offline on the host. */

/* Initialize wavetables, pitch tables, and map /delve2/data/music.dat.
 * Returns 0 on success or -1 if music.dat is missing or invalid. */
int synth_init(void);

/* Mirror of the audio.h control interface. */
void synth_levels(int music, int effects);
void synth_effect(int sound, int loud);
void synth_moment(int moment, int arg);
void synth_music(int piece);
void synth_layers(int mask);
void synth_hum(int which, int near);
void synth_room(int kind);
void synth_stroke(int who, int stroke);
void synth_sign(int who, int sign);
void synth_slow(int amount);
void synth_call(int kind, int loud);

/* Return the MIDI note for stroke (STROKE_D..STROKE_SIX) for a given piece and
 * layer mask, or for the synthesizer's current piece and layers. */
int synth_key_for(int piece, int layers, int stroke);
int synth_key(int stroke);

/* Render the next BLOCK (100) mono 16-bit PCM samples. */
void synth_block(short* pcm);

/* Elapsed 4 ms blocks of the active music piece (freezes at end of one-shot). */
int synth_music_blocks(void);

/* Enable/disable ambient room bed and random room events (both on by default). */
#define AMBIENCE_BED 1
#define AMBIENCE_EVENTS 2
void synth_ambience(int mask);

#endif
