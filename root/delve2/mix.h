#ifndef DELVE2_MIX_H
#define DELVE2_MIX_H

/* Inner audio DSP loops and fixed-point trigonometry for DELVE 2. mix.s holds
 * the Dioptase assembly implementations and tools/host/mix_ref.c holds bit-
 * identical C versions for host rendering and guest verification. Internal
 * signals use 32-bit signed ints with full scale at 2^27, leaving four bits of
 * headroom for polyphony and resonant filters. */

#define RATE 25000                   /* output sample rate in Hz */
#define BLOCK 100                    /* full-rate samples per 4 ms block */
#define HALF_BLOCK 50                /* half-rate (12.5 kHz) samples per block */
#define WAVE_SIZE 1024               /* entries per wavetable, range +-32767 */

#define MIX_ANGLE_COUNT 4096
#define MIX_ANGLE_MASK 4095
#define MIX_ANGLE_QUARTER 1024

#ifdef DELVE_HOST
#define MIX_MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#else
#define MIX_MULH(a, b) __builtin_mulh(a, b)
#endif

/* Second-order all-pole resonator: y = a*x + b*y1 + c*y2 with Q29 coefficients. */
struct Pole {
  int a;
  int b;
  int c;
  int y1;
  int y2;
};

/* Oscillator state for wavetable playback (mix_wave) or two-operator FM
 * synthesis (mix_tone). Phases span 2^32 per cycle; level is Q12 and ramps by
 * slope each sample. */
struct Tone {
  int phase;
  int step;
  int level;
  int slope;
  int mphase;
  int mstep;
  int depth;
};

#define ROOM_LINE 2048
/* Four-line Hadamard feedback delay network reverb running at half rate. */
struct Room {
  int at;
  int gain;                          /* feedback gain, Q15 */
  int damp;                          /* one-pole lowpass damping, Q15 */
  int delay[4];                      /* delay lengths in half-rate samples (< ROOM_LINE) */
  int low[4];
  short line[4][ROOM_LINE];
};

/* Initialize the internal 4096-angle integer sine table used by filters and LFOs. */
void mix_init_trig(void);

/* Deterministic 16.16 fixed-point sine and cosine over 4096 angles per turn. */
int mix_sin(int angle);
int mix_cos(int angle);

/* Run a resonator over n samples (n even). mix_pole overwrites out (aliasing
 * in is safe); mix_pole_add accumulates into out. */
void mix_pole(int* out, int* in, int n, struct Pole* p);
void mix_pole_add(int* out, int* in, int n, struct Pole* p);

/* Fill out with n samples of LCG white noise scaled by ramping Q12 level.
 * Returns the updated PRNG seed. */
int mix_noise(int* out, int n, int seed, int level, int slope);

/* Accumulate n samples of a wavetable (mix_wave) or phase-modulated sine
 * pair (mix_tone) into out. */
void mix_wave(int* out, int n, struct Tone* t, int* table);
void mix_tone(int* out, int n, struct Tone* t, int* table);

/* Accumulate in * gain (Q12) into out for n samples (n even). */
void mix_add(int* out, int* in, int n, int gain);

/* Accumulate n half-rate samples of room reverberation of in into out. */
void mix_room(int* out, int* in, int n, struct Room* r);

/* Upsample n half-rate samples from in to 2*n full-rate samples in out by
 * linear midpoint interpolation, overwriting out. Returns the last input sample
 * to carry into the next block. */
int mix_up_set(int* out, int* in, int n, int last);

/* Convert n Q27 samples to saturated 16-bit PCM. */
void mix_out(short* pcm, int* in, int n);

/* Zero n words in out (n even, at least 2). */
void mix_clear(int* out, int n);

/* Return the maximum absolute value across n samples (n even, at least 2). */
int mix_peak(int* in, int n);

/* Multiply a by Q29 fixed-point coefficient b. */
int mix_times29(int a, int b);

/* Configure a Pole resonator for center frequency f and bandwidth width (in Hz
 * at RATE; pass doubled values for half-rate signals). mix_tune preserves DC
 * gain; mix_band shapes a bandpass peak around f. */
void mix_tune(struct Pole* p, int f, int width);
void mix_band(struct Pole* p, int f, int width);

#endif
