#ifndef CLEAVE_MIX_H
#define CLEAVE_MIX_H

/* The inner loops of the sound: mix.s has them in assembly, and
 * tools/host/mix_ref.c in C with the same results. Signals are ints in which
 * full scale is 2^27; that leaves room for sums and resonances. */

#define RATE 25000                   /* samples per second of the device */
#define BLOCK 100                    /* samples made at a time: 4 ms */
#define HALF_BLOCK 50                /* the same at half the rate, for music and echo */
#define WAVE_SIZE 1024               /* entries of a waveform, +-32767 */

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

/* A waveform going round, or two sine waves of which one shakes the other.
 * Phases take 32 bits a turn. level has 12 fraction bits and changes by slope
 * with every sample. */
struct Tone {
  int phase;
  int step;
  int level;
  int slope;
  int mphase;                        /* the shaking one */
  int mstep;
  int depth;                         /* phase units per unit of the waveform */
};

/* out = in through a filter; the first may be the same array twice, the second
 * adds its result. n is even everywhere. */
void mix_pole(int* out, int* in, int n, struct Pole* p);
void mix_pole_add(int* out, int* in, int n, struct Pole* p);
void mix_pair(int* buf, int n, struct Pair* p);

/* out = noise times a level that changes like a Tone's. Returns the seed. */
int mix_noise(int* out, int n, int seed, int level, int slope);

/* out += a waveform; out += two sines. */
void mix_wave(int* out, int n, struct Tone* t, int* table);
void mix_tone(int* out, int n, struct Tone* t, int* table);

/* out += in * gain, 12 fraction bits. */
void mix_add(int* out, int* in, int n, int gain);

/* A room: four echoes of different length that feed each other. */
#define ROOM_LINE 2048
struct Room {
  int at;
  int gain;                          /* what comes back each time, 15 fraction bits */
  int damp;                          /* and how much treble it loses, the same */
  int delay[4];                      /* in samples at half the rate */
  int low[4];
  short line[4][ROOM_LINE];
};

/* out += the echo of in; both at half the rate, n samples. */
void mix_room(int* out, int* in, int n, struct Room* r);

/* Average pairs of samples; and back: out += in, with samples in between. n
 * counts those at half the rate; last is kept from call to call. mix_up_set
 * writes out instead of adding to it. */
void mix_down(int* out, int* in, int n);
int mix_up(int* out, int* in, int n, int last);
int mix_up_set(int* out, int* in, int n, int last);

/* Turn n samples into the device's 16 bits. */
void mix_out(short* pcm, int* in, int n);

/* n samples of silence. */
void mix_clear(int* out, int n);

/* The largest size of n samples. */
int mix_peak(int* in, int n);

/* The rest is in mix.c. */

/* Product of a number with one that has 29 fraction bits. */
int mix_times29(int a, int b);

/* Set a resonance to a frequency and a width in Hz, for signals at the full
 * rate (at half the rate, give twice the numbers): mix_tune for one that
 * leaves low tones as they are, mix_band for one that lets only its own pass. */
void mix_tune(struct Pole* p, int f, int width);
void mix_band(struct Pole* p, int f, int width);

#endif
