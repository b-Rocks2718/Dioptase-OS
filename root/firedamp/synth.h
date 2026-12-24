#ifndef FIREDAMP_SYNTH_H
#define FIREDAMP_SYNTH_H

/* Everything that sounds, 8 ms at a time: music in layers, stings over it,
 * effects, the loops of the world, Marl's voice through its tube, the echo of
 * the stratum, and a muffle over all but the voice. It knows nothing of
 * processes and devices: sound.c runs it in a process of its own, and
 * tools/host/render.c on the development machine. Numbers are those of
 * sound.h. */

#define THROATS 4                    /* 0 speaks; 1..3 sing at the end (bank.h, SUNG) */

/* Read data/sound.dat and data/voice.dat (bank.h, voice.h). Returns 0 or -1. */
int synth_init(void);

/* Bring the recordings of the effects that must sound at once (EFFECT_READY in
 * bank.h) in from the disk now, in the process that will play them, so that
 * none of them waits for the disk in the middle of a block. synth_init first. */
void synth_ready(void);

void synth_levels(int voice, int music, int effects);
void synth_play(int effect, int loud, int pitch);
void synth_loop(int loop, int near);
void synth_music(int piece);
void synth_danger(int danger);
void synth_sting(int which);
void synth_say(int line);
void synth_hush(void);
void synth_muffle(int amount);

/* Marl's advice: the recording of map `map`'s advice made from the text whose
 * num_sum is `sum`, if there is one (synth.c, ADVICE_FADE, says who steps back
 * for whom); synth_unadvise ends it softly, or forgets it if it waits; and
 * synth_advising says whether advice is being said or waits to be. */
void synth_advise(int map, int sum);
void synth_unadvise(void);
int synth_advising(void);

/* The next BLOCK samples for the device. */
void synth_block(short* pcm);

/* How loud the loudest throat was in the last block, 0..255, but for advice. */
int synth_voice(void);

/* Whether Marl is still to say something of the line he was given (the
 * crackle before it, the words, and the pauses between them). */
int synth_speaking(void);

/* Voices that sounded in the last block, for tests and measurements. */
int synth_sounding(void);

/* How many sounds have begun so far: notes of music and stings, effects, and
 * the crackle of the tube. A beginning may be as sudden as a click; the
 * renderer writes down when they were, so that the clicks that are not
 * beginnings can be told from those that are (tools/sound/look.py). */
int synth_onsets(void);

/* The limiter's gain in the last block, UNIT (4096) when it let the bus be:
 * for tools that look at the sound (tools/host/render.c). */
int synth_limit(void);

#endif
