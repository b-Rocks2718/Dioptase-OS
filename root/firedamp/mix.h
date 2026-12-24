#ifndef FIREDAMP_MIX_H
#define FIREDAMP_MIX_H

/* The inner loops of the sound. mix.s has them in assembly for Dioptase,
 * tools/host/mix_host.c in C with the same results to the bit; the guest test
 * firedamp_sound compares the two.
 *
 * Signals are ints in which full scale (what the device can take) is 2^27;
 * that leaves room for sums and resonances. Almost everything runs at half the
 * rate of the device, in blocks of 8 ms: what the synthesizer does once a
 * block for every sound costs half as much as it would in blocks of 4 ms. */

#define RATE 25000                   /* samples per second of the device */
#define HALF_RATE 12500              /* of everything but the last step */
#define ROOM_RATE 6250               /* of the room's echo */
#define BLOCK 200                    /* samples made at a time: 8 ms */
#define HALF_BLOCK 100
#define BLOCKS_PER_SECOND 125
#define WAVE_SIZE 1024               /* entries of a waveform, +-32767 */
#define FULL_SCALE 134217728         /* 2^27 */

/* A recording that sounds: what mix_smooth and mix_rough read and advance.
 * Recordings are bytes with 128 for silence (bank.h), so that the difference
 * of two neighbours needs no sign extension. The position is a pointer to the
 * byte and a 32 bit fraction of the way to the next one; the step from one
 * sample to the next is split the same way. A sample is the byte less 128,
 * times 2^23, so that it spans +-2^30, and what goes into out is the high word
 * of its product with level (MULH): a level of LEVEL_FULL is full scale. slope
 * is added to level after every sample. A level this fine can glide in a
 * straight line however slowly it moves: with 4096 for full scale, as it once
 * was, a quiet note that decayed did so in steps. The rest of the struct is
 * the synthesizer's (synth.c); only these six words have a fixed place. */
#define LEVEL_FULL 536870912         /* 2^29 */
struct Reading {
  unsigned frac;                     /*  0 */
  unsigned char* at;                 /*  4 */
  int level;                         /*  8 */
  int slope;                         /* 12 */
  unsigned step_frac;                /* 16 */
  int step_int;                      /* 20 */
};

/* out += n samples of a recording: linearly interpolated, or the byte it is
 * at, which is the same when the fraction and the step's fraction are 0, and
 * which nobody can tell from it in noise. The reading must not get past the
 * last byte of the recording that may be read: mix_smooth reads the byte
 * after the one it is at as well. */
void mix_smooth(int* out, int n, struct Reading* r);
void mix_rough(int* out, int n, struct Reading* r);

/* A resonance: y = a*x + b*y1 + c*y2, coefficients with 29 fraction bits. */
struct Pole {
  int a;
  int b;
  int c;
  int y1;
  int y2;
};

/* A resonance and a gap next to it, for the nose:
 * y = k*(x + bz*x1 + cz*x2) + bp*y1 + cp*y2. */
struct Pair {
  int k;
  int bz;
  int cz;
  int bp;
  int cp;
  int x1;
  int x2;
  int y1;
  int y2;
};

/* A waveform going round. Its phase takes 32 bits a turn; level has 12
 * fraction bits and changes by slope with every sample. */
struct Tone {
  int phase;
  int step;
  int level;
  int slope;
};

/* The source of a throat (voice.c): a pulse of air through the vocal cords
 * every period, and breath. table holds WAVE_SIZE pairs of ints: the pulse at
 * that point of the period (+-32767), and how far the cords are open there
 * (0..4096). The pulses are read and their level moves as a Tone's. The breath
 * is white noise, first differenced (more of it high than low), times
 * steady + (openness * puff >> 12): puff is how much of it comes in puffs with
 * the pulses, steady how much flows all the time (both out of 4096; a voice
 * without buzz is breath that does not pulse), times breath >> 12, which
 * changes by breath_slope with every sample. steady + puff stays below 2^14. */
struct Glottis {
  int phase;                         /*  0: 32 bits a period */
  int step;                          /*  4 */
  int level;                         /*  8: of the pulses */
  int slope;                         /* 12 */
  int breath;                        /* 16 */
  int breath_slope;                  /* 20 */
  int seed;                          /* 24 */
  int last;                          /* 28: the noise of the sample before */
  int puff;                          /* 32 */
  int steady;                        /* 36 */
};

/* out = n samples of a throat's source (stored, not added). */
void mix_glottis(int* out, int n, struct Glottis* g, int* table);

/* out = in through a filter; the first may be given the same array twice, the
 * second adds its result. n is even. */
void mix_pole(int* out, int* in, int n, struct Pole* p);
void mix_pole_add(int* out, int* in, int n, struct Pole* p);
void mix_pair(int* buf, int n, struct Pair* p);

/* out = noise times a level that changes like a Tone's. Returns the seed. */
int mix_noise(int* out, int n, int seed, int level, int slope);

/* out += a waveform of WAVE_SIZE entries. */
void mix_wave(int* out, int n, struct Tone* t, int* table);

/* out += in * gain, 12 fraction bits. n is even. */
void mix_add(int* out, int* in, int n, int gain);

/* A short echo that feeds itself, in place: y = x + gain * (low-passed y of
 * `delay` samples ago). It is what makes a tube of brass ring. The line holds
 * COMB_LINE samples; gain and damp have 31 fraction bits. */
#define COMB_LINE 512
struct Comb {
  int at;
  int delay;
  int gain;
  int damp;                          /* how much of the treble is kept each time */
  int low;
  int line[COMB_LINE];
};
void mix_comb(int* buf, int n, struct Comb* c);

/* A room: four echoes of different length that feed each other. It runs at
 * ROOM_RATE, a quarter of the device's, for an echo has little treble. The
 * lines hold ROOM_LINE samples of 16 bits, in which full scale is 4096: 0.33 s
 * at that rate. */
#define ROOM_LINE 2048
struct Room {
  int at;
  int gain;                          /* what comes back each time, 16 fraction bits */
  int damp;                          /* how much treble is kept, 15 fraction bits */
  int wet;                           /* loudness of the echo: at 32768 each echo is as loud as what went in */
  int delay[4];                      /* in samples at ROOM_RATE */
  int low[4];
  int last;                          /* the echo of the step before */
  short line[4][2048];
};

/* out += the echo of in; both at half the rate, n samples, n even. Each pair
 * of samples of in is one step of the room, and its echo goes into the pair of
 * out with a sample half way between it and the one before. out and in may be
 * the same array: each pair is read before its echo is added. */
void mix_room(int* out, int* in, int n, struct Room* r);

/* out = in at twice the rate, 2n samples, two samples late: each sample of in
 * comes out as it was, and between two of them goes a point that the three on
 * either side of it make (the half-band (3, -25, 150, 150, -25, 3) / 256).
 * Straight lines between the samples left a mirror image of everything around
 * 12.5 kHz, as loud as -43 dB under Marl's vowels and heard as a metallic buzz;
 * this leaves a fifth of it, and of the images of the low harmonics a
 * twentieth. held keeps the last five samples of in from one call to the next
 * (in[-5] .. in[-1]; zeros at first); n > 0. Samples must stay within 2^28 so
 * that the sums of two do not overflow; the bus stays within 2^27 (synth.c). */
#define UP_HELD 5
void mix_up(int* out, int* in, int n, int* held);

/* Turn n samples into the device's 16 bits, clipped. */
void mix_out(short* pcm, int* in, int n);

/* n samples of silence; n is a multiple of 4. */
void mix_clear(int* out, int n);

/* The rest is C, in mix.c. */

/* Set a resonance to a frequency and a width in Hz at half the rate:
 * mix_tune for one that leaves low tones as they are (a low-pass when it is
 * wide), mix_band for one that lets only its own pass. */
void mix_tune(struct Pole* p, int f, int width);
void mix_band(struct Pole* p, int f, int width);


/* Sine of an angle of 65536 to the turn, 30 fraction bits. */
int mix_sin(int angle);

/* High half of a 64 bit product. */
#ifdef FIREDAMP_HOST
#define MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#else
#define MULH(a, b) __builtin_mulh(a, b)
#endif

#endif
