#ifndef FIREDAMP_VOICE_H
#define FIREDAMP_VOICE_H
#include "mix.h"

/* A voice made the way a throat makes one: puffs of air through the vocal
 * cords and some breath go through a row of resonances that move, and then
 * through a pipe. What moves how is worked out beforehand by tools/speech.py,
 * as a list of frames, 125 to the second; everything is computed from those 20
 * numbers a frame while it speaks. It runs at half the rate of the device: the
 * pipe lets little higher through anyway.
 *
 * data/voice.dat (written by tools/sound/voice.py): struct VoiceFile, then the
 * frames, packed as voice.c describes. Recordings are the lines of
 * tools/script.py in their order (SAY_ of script.h), then the lines that are
 * sung (tools/sound/song.py), then the advice of the maps (the lines
 * "say goal-N ..." of data/0.map .. data/7.map), map by map, each in the
 * order of its goals, and in two parts: the first sentence, and the rest
 * (word_sentence). Beside each recording is num_sum of the text it was made
 * from, so that a piece of advice is found by its map and its text, and a text
 * that has changed since finds none (tools/check.py voice). */

#define VOICE_MAGIC 0x3452414D       /* "MAR4": frames of 20 numbers, sums, advice by map */
#define VOICE_FRAME 20               /* numbers in a frame; see voice.c */
#define VOICE_STEP 50                /* samples in which the throat holds still: 4 ms */
#define VOICE_STEPS 2                /* steps to a frame */
#define VOICE_MAPS 8                 /* data/0.map .. data/7.map */
#define VOICE_FIELDS 3               /* ints in VoiceFile.at for each recording */
#define VOICE_HEAD 80                /* bytes of VoiceFile before at: four ints and advice */

/* The beginning of data/voice.dat. */
struct VoiceFile {
  int magic;
  int count;                         /* recordings in all */
  int spoken;                        /* the lines of the tubes, first */
  int sung;                          /* then those that are sung */
  int advice[16];                    /* [2 * VOICE_MAPS]: of each map, its first piece of advice and how many */
  int at[1];                         /* really [VOICE_FIELDS * count]: offset, frames and num_sum of the text */
};

/* One that can speak: what it is saying, and the state of its filters. All
 * zeros at the beginning, then voice_open. */
struct Throat {
  int left;                          /* steps still to come */
  int ring;                          /* steps the pipe still rings */
  int part;                          /* step within the frame */
  int fading;                        /* 0, or the steps over which it falls silent (voice_fade) */
  unsigned char* at;                 /* recording after the next frame */
  unsigned seed;
  int noise[3];                      /* levels at the end of the last step */
  int wobble;                        /* pitch and loudness of this step, out of 4096 */
  int shake;
  struct Glottis glottis;
  struct Pole formant[4];
  struct Pole hiss[2];
  struct Pair nose;
  struct Pole mouth;                 /* the pipe: where its mouth lets sound out best, */
  struct Comb pipe;                  /* and its echo from end to end */
  int last[2];                       /* the last two samples out of the pipe, for the droop (voice_block) */
  unsigned char now[20];
  unsigned char next[20];
};

/* Work out the shape of the puffs, in pages shared with the processes forked
 * later. Call before anything else. Returns 0, or -1 if there is no memory. */
int voice_init(void);

/* Set up a throat and its pipe: `pipe` is the time sound takes from one end
 * of the pipe to the other and back, in samples at the half rate. */
void voice_open(struct Throat* t, int seed, int pipe);

/* What comes next is said near, beside the hero, through a pipe that echoes
 * less (advice), or far, down a tube (1 or 0). It takes effect at once, also
 * on what still rings, which only changes how fast that dies away. */
void voice_near(struct Throat* t, int near);

/* Begin to say a recording of `count` frames, or fall silent within a few
 * steps (24 ms), or within `steps` of 4 ms. */
void voice_say(struct Throat* t, unsigned char* recording, int count);
void voice_hush(struct Throat* t);
void voice_fade(struct Throat* t, int steps);

/* The next HALF_BLOCK samples: out holds what is to go into the pipe with
 * them (fed: a crackle; otherwise silence) and gets the voice added, all
 * through the pipe. Returns how loud the voice is, 0..255. While nothing is
 * said the pipe only rings out what is in it. */
int voice_block(struct Throat* t, int* out, int fed);

/* Whether there is anything left to say, or ringing in the pipe. */
int voice_busy(struct Throat* t);

#endif
