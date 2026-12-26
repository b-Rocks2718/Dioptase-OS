#ifndef GEODE2_SYNTH_H
#define GEODE2_SYNTH_H

/* Core audio synthesizer for GEODE 2: generates 4 ms blocks (100 samples at
 * 25 kHz) of layered music, immediate musical moments, distance-scaled effects,
 * continuous hums, and reverberant rooms. Knows nothing about OS processes or
 * audio hardware; audio.c drives it in a forked process on Dioptase-OS and
 * tools/host/listen.c drives it offline on the host. */

/* Initialize wavetables, pitch tables, and map /geode2/data/music.dat.
 * Returns 0 on success or -1 if music.dat is missing or invalid. */
int synth_init(void);

/* Mirror of the audio.h control interface. */
void synth_levels(int music, int effects);
void synth_effect(int sound, int loud);
void synth_moment(int moment, int world);
void synth_music(int piece);
void synth_layers(int mask);
void synth_hum(int which, int near);
void synth_room(int kind);

/* Render the next BLOCK (100) mono 16-bit PCM samples. */
void synth_block(short* pcm);

/* Elapsed 4 ms blocks of the active music piece (freezes at end of one-shot). */
int synth_music_blocks(void);

/* Enable/disable ambient room bed and random room events (both on by default). */
#define AMBIENCE_BED 1
#define AMBIENCE_EVENTS 2
void synth_ambience(int mask);

#endif
