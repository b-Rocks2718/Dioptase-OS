#ifndef CLEAVE_VOICE_H
#define CLEAVE_VOICE_H
#include "mix.h"

/* A voice made the way a throat makes one: a buzz and some breath go through
 * a row of resonances that move. What moves how is worked out beforehand by
 * tools/gen_voice.py, as a list of frames, 125 to the second; everything is
 * computed from those 18 numbers a frame while it speaks. (How each throat
 * hums is worked out beforehand as well, by tools/hums.py; synth.c plays
 * that like an instrument.) */

#define VOICE_FRAME 18               /* numbers; see voice.c */
#define VOICE_BLOCKS 2               /* blocks to a frame */

/* One that can speak: what it is saying, the state of its filters, and what
 * makes it this one and no other (voice_shape). All zeros at the beginning,
 * then voice_shape once. */
struct Throat {
  int half;                          /* makes sound at half the rate */
  int left;                          /* blocks still to come */
  int part;                          /* block within the frame */
  int fading;
  unsigned char* at;                 /* recording after the next frame */
  int seed;
  int breath;                        /* levels at the end of the last block */
  int noise[3];
  struct Tone buzz;
  struct Pole formant[5];
  struct Pole hiss[2];
  struct Pair nose;
  unsigned char now[VOICE_FRAME];
  unsigned char next[VOICE_FRAME];
  /* Its own throat. */
  int* wave;                         /* the shape of its buzz */
  int f5;                            /* its fifth resonance, Hz */
};

/* Work out the shapes of the buzz. Call before anything else. */
void voice_init(void);

/* Make a throat the one of WHO_IDLE .. WHO_HALT (score.h). */
void voice_shape(struct Throat* t, int who);

/* Begin to say a recording of `count` frames, at half the rate if half, or
 * fall silent within a few. */
void voice_say(struct Throat* t, unsigned char* recording, int count, int half);
void voice_hush(struct Throat* t);

/* Whether it says anything at the moment. */
int voice_busy(struct Throat* t);

/* The next 4 ms, BLOCK samples or HALF_BLOCK, replacing what is in out; they
 * peak at about two and a half times full scale. Returns how loud they are,
 * 0..255. If there is nothing left to say it returns 0 and leaves out alone. */
int voice_block(struct Throat* t, int* out);

#endif
