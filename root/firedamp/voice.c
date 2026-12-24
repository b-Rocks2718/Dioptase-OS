/* Marl's throat; see voice.h. Runs in user mode in the process of the sound.
 *
 * The source is the glottis (mix_glottis in mix.s): a puff of air each time
 * the vocal cords part, read from a table of one period, and breath, which
 * puffs with the cords while there is voice and flows evenly while there is
 * none (h, whispers, the breath after p, t and k). The cords close softly:
 * once they meet, what is left of the flow dies away within a fraction of a
 * millisecond instead of stopping at once (the "return" of the
 * Liljencrants-Fant model of the glottis). That takes the hard edge off the
 * higher harmonics, which is the buzz of the old machines that speak.
 *
 * Buzz and breath pass through four resonances in a row, the formants; for m,
 * n and ng a pair in front of them stands for the nose. The noise of s, f, t
 * and the like is made at the teeth and lips, so it bypasses them and has two
 * resonances of its own; when a stop is let go its noise begins at once,
 * where every other change of level glides over a step. All of it then goes
 * through the pipe that carries it from Marl's lamp room to the hero: a broad
 * resonance where the pipe's mouth lets sound out best, and an echo from one
 * end of the pipe to the other that loses its treble each time round.
 *
 * A frame:
 *   0  pitch, 1/64 Hz, two bytes
 *   2  buzz       3  breath
 *   4  formants 1..3 in units of 4, 12 and 16 Hz
 *   7  how wide they are, in units of 4 Hz
 *  10  gap of the nose, units of 4 Hz; NOSE or less while it is shut
 *  11  noise 1: frequency / 40, width / 16, level
 *  14  noise 2: frequency / 40, level
 *  16  level of plain noise
 *  17  formant 4 in units of 20 Hz
 *  18  roughness: how much pitch and loudness waver from one step to the next
 *  19  burst: if not 0, noise 1 starts the frame at once at this level (a stop
 *      let go), and from there goes where column 13 says
 *
 * In a recording only what changes from one frame to the next is written down:
 * a byte with a bit for each of the first seven of frame_order, and if its
 * highest bit is set two more bytes for the rest; then the new values. */
#include "plat.h"
#include "mix.h"
#include "voice.h"

#define NOSE 272                     /* Hz: the resonance of the nose */
#define NOSE_WIDE 100
#define RING 60                      /* steps the pipe may still ring after the last word */
#define UNIT29 536870912

/* One period of the cords, in WAVE_SIZE entries: they part over OPENING and
 * close over CLOSING; then what is left of the flow dies away by RETURN an
 * entry, 16 fraction bits: e^(-1/26), some 0.28 ms at Marl's 90 Hz. (A closing
 * of 154 and a return of e^(-1/18) were heard as a metallic buzz on long
 * vowels; 250 and e^(-1/36) as breathy and hoarse.) */
#define OPENING 471
#define CLOSING 200
#define RETURN 63063
#define DEEPEST 30000                /* the fastest fall of the flow, as the cords meet */
#define SMOOTH 6                     /* entries either way the pulse is rounded off by */

/* How the breath shares out (struct Glottis, out of 4096): while there is
 * voice, STEADY of it flows all the time and PUFF times the openness comes in
 * puffs; the cords are open by a third on average, so either way the breath is
 * as loud. From a buzz of VOICED (of 255) up there is voice enough for that;
 * below, the breath puffs less, and without buzz not at all. */
#define PUFF 8880
#define STEADY 1200
#define VOICED 48

/* The pipe, as voice.h has it: what passes straight through it (DIRECT, out
 * of 4096), and what its mouth lets out best on top of that (MOUTH Hz, how
 * wide, how much, out of 4096); a narrow pipe lets little of the lowest tones
 * out. What comes back from its far end each time (gain) with how much of its
 * treble (damp), both with 31 fraction bits. */
#define DIRECT 4096
#define MOUTH 2200
#define MOUTH_WIDE 1800
#define MOUTH_SHARE 4096
#define PIPE_GAIN 880000000          /* 0.41 */
#define NEAR_GAIN 640000000          /* 0.30: advice, said beside Wick (voice_near) */
#define PIPE_DAMP 1180000000         /* 0.55 */

static int* glottal;                 /* WAVE_SIZE pairs (mix.h, struct Glottis), in shared pages */

static unsigned char frame_order[20] = {0, 4, 5, 6, 2, 3, 13, 1, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19};

/* a / b with 29 fraction bits, for 0 < a and 0 < b < 2^30, a / b < 4. */
static int ratio29(int a, int b){
  int q = a / b;
  int r = a - q * b;
  for (int i = 0; i < 29; i++){
    r <<= 1;
    q <<= 1;
    if (r >= b){
      r -= b;
      q |= 1;
    }
  }
  return q;
}

/* Tune the pair of the nose to a gap of `gap` Hz. */
static void tune_nose(struct Pair* nose, int gap){
  struct Pole p;
  struct Pole z;
  mix_tune(&p, NOSE, NOSE_WIDE);
  mix_tune(&z, gap, NOSE_WIDE);
  nose->bz = -z.b;
  nose->cz = -z.c;
  nose->bp = p.b;
  nose->cp = p.c;
  nose->k = ratio29(p.a, z.a);
}

int voice_init(void){
  int raw[WAVE_SIZE];
  int closed = OPENING + CLOSING;
  int** at = &glottal;               /* by its address, see NUMBERLESS in the Makefile */
  if (*at) return 0;
  int* pairs = (int*)plat_shared_pages(2 * WAVE_SIZE * sizeof(int));
  *at = pairs;
  if (!pairs) return -1;
  /* The change of the flow: down while the cords close, deepest as they
   * meet, then back to nothing as the rest of the flow dies away. */
  int falling = 0;
  int last = -DEEPEST;
  for (int i = OPENING; i < WAVE_SIZE; i++){
    if (i < closed) raw[i] = -(mix_sin((i - OPENING) * 16384 / CLOSING) / (1073741824 / DEEPEST));
    else {
      raw[i] = last;
      last = last * RETURN >> 16;
    }
    falling -= raw[i];
  }
  /* Up while they part: a sine arch, as large in all as the fall, so that the
   * flow ends each period where it began. */
  int arch = 0;
  for (int i = 0; i < OPENING; i++){
    raw[i] = mix_sin(i * 32768 / OPENING) >> 16;
    arch += raw[i];
  }
  int k = (falling << 8) / arch;
  int sum = 0;
  for (int i = 0; i < OPENING; i++){
    raw[i] = raw[i] * k >> 8;
    sum += raw[i];
  }
  for (int i = OPENING; i < WAVE_SIZE; i++) sum += raw[i];
  /* Round it off a little, so that high voices do not read past its turns
   * (fewer harmonics fold back from above 6 kHz), and take out what is left
   * of its mean. Then the openness beside it: the flow, 0..4096. */
  for (int i = 0; i < WAVE_SIZE; i++){
    int v = 0;
    for (int j = -SMOOTH; j <= SMOOTH; j++)
      v += raw[(i + j) & (WAVE_SIZE - 1)] * (SMOOTH + 1 - (j < 0 ? -j : j));
    pairs[2 * i] = v / ((SMOOTH + 1) * (SMOOTH + 1)) - sum / WAVE_SIZE;
    int open = 0;
    if (i < OPENING) open = (4096 - (mix_sin(i * 32768 / OPENING + 16384) >> 18)) / 2;
    else if (i < closed) open = mix_sin((i - OPENING) * 16384 / CLOSING + 16384) >> 18;
    pairs[2 * i + 1] = open;
  }
  return 0;
}

void voice_open(struct Throat* t, int seed, int pipe){
  t->seed = seed;
  t->glottis.seed = seed * 69069 + 1;
  mix_band(&t->mouth, MOUTH, MOUTH_WIDE);
  t->mouth.a = (t->mouth.a >> 12) * MOUTH_SHARE;
  t->pipe.delay = pipe;
  t->pipe.gain = PIPE_GAIN;
  t->pipe.damp = PIPE_DAMP;
}

void voice_near(struct Throat* t, int near){ t->pipe.gain = near ? NEAR_GAIN : PIPE_GAIN; }

/* Go on to the next frame. */
static void unpack(struct Throat* t){
  unsigned char* at = t->at;
  for (int k = 0; k < VOICE_FRAME; k++) t->now[k] = t->next[k];
  int mask = *at++;
  if (mask & 128){
    mask = (mask & 127) | *at++ << 7;
    mask |= *at++ << 15;
  }
  for (int k = 0; mask; k++){
    if (mask & 1) t->next[frame_order[k]] = *at++;
    mask >>= 1;
  }
  t->at = at;
}

void voice_say(struct Throat* t, unsigned char* recording, int count){
  t->at = recording;
  for (int k = 0; k < VOICE_FRAME; k++) t->next[k] = 0;
  unpack(t);
  unpack(t);
  t->left = (count - 1) * VOICE_STEPS;
  t->part = 0;
  t->fading = 0;
}

void voice_hush(struct Throat* t){ voice_fade(t, 6); }

/* What is left is cut to `steps`, over which the loudness falls in a straight
 * line (voice_step); a fade already shorter stays as it is. */
void voice_fade(struct Throat* t, int steps){
  if (t->left <= 0 || (t->fading && t->left <= steps)) return;
  if (t->left > steps) t->left = steps;
  t->fading = t->left;
}

int voice_busy(struct Throat* t){ return t->left > 0 || t->ring > 0; }

/* Number k of the frames at the end of the current step. */
static int track(struct Throat* t, int k){
  return ((VOICE_STEPS - 1 - t->part) * t->now[k] + (t->part + 1) * t->next[k]) / VOICE_STEPS;
}

/* Levels go up to 255; this makes the changes and the end of a level ramp. */
static int slope(int* level, int goal, int n){
  int s = ((goal << 16) - *level) / n;
  *level += s * n;
  return s;
}

/* A stretch of noise whose level goes from where it was to `goal`. */
static void hiss(struct Throat* t, int* out, int n, int* level, int goal){
  int start = *level;
  int s = slope(level, goal, n);
  t->seed = mix_noise(out, n, t->seed, start, s);
}

/* A random number of -2048..2047. */
static int chance(struct Throat* t){
  t->seed = t->seed * 1664525u + 1013904223u;
  return (int)(t->seed >> 20) - 2048;
}

/* One step of the throat, VOICE_STEP samples, added to out before the pipe.
 * Returns how loud it was, 0..255. */
static int voice_step(struct Throat* t, int* out){
  int buf[VOICE_STEP];
  int n = VOICE_STEP;
  int said = 0;
  int fade = t->fading ? t->left * 256 / t->fading : 256;
  int pitch = (t->now[0] | t->now[1] << 8) * (VOICE_STEPS - 1 - t->part);
  pitch = (pitch + (t->next[0] | t->next[1] << 8) * (t->part + 1)) / VOICE_STEPS;
  /* An old voice wavers: pitch by up to 4 % and loudness by up to 30 % from
   * one step to the next, never quite at random. Each keeps three quarters of
   * where it was: halving it every step made a hoarse voice rattle. */
  int rough = track(t, 18);
  t->wobble = (3 * t->wobble + chance(t) * rough * 3 / 510) >> 2;
  t->shake = (3 * t->shake + chance(t) * rough * 3 / 510) >> 2;
  pitch += pitch * t->wobble / 51200;
  int loud = track(t, 2) * fade >> 8;
  loud += loud * t->shake / 6827;
  if (loud > 255) loud = 255;
  if (loud < 0) loud = 0;
  int air = track(t, 3) * fade >> 8;

  mix_tune(&t->formant[0], track(t, 4) * 4, track(t, 7) * 4);
  mix_tune(&t->formant[1], track(t, 5) * 12, track(t, 8) * 4);
  mix_tune(&t->formant[2], track(t, 6) * 16, track(t, 9) * 4);
  mix_tune(&t->formant[3], track(t, 17) * 20, 250);

  /* The source: the breath puffs with the cords as far as there is voice. */
  struct Glottis* g = &t->glottis;
  int voiced = loud < VOICED ? loud * 4096 / VOICED : 4096;
  g->puff = voiced * PUFF >> 12;
  g->steady = 4096 - (voiced * (4096 - STEADY) >> 12);
  g->step = pitch * 5369;                        /* 2^32 / HALF_RATE / 64 */
  int level = g->level;
  g->slope = slope(&level, loud, n);
  level = g->breath;
  g->breath_slope = slope(&level, air, n);
  int** pairs = &glottal;
  mix_glottis(buf, n, g, *pairs);
  int gap = track(t, 10) * 4;
  if (gap > NOSE + 8){
    tune_nose(&t->nose, gap);
    mix_pair(buf, n, &t->nose);
  } else {
    /* Resonance and gap cancel out; keep up with what goes past. */
    t->nose.x1 = buf[n - 1];
    t->nose.x2 = buf[n - 2];
    t->nose.y1 = t->nose.x1;
    t->nose.y2 = t->nose.x2;
  }
  for (int i = 3; i >= 0; i--) mix_pole(buf, buf, n, &t->formant[i]);
  mix_add(out, buf, n, 4096);

  /* A stop is let go at the beginning of the frame that has a burst: its
   * noise is there at once, and falls to where that frame wants it. */
  if (t->part == 0 && t->next[19]){
    t->noise[0] = (t->next[19] * fade >> 8) << 16;
    t->now[13] = t->next[13];
  }
  int l0 = track(t, 13) * fade >> 8;
  int l1 = track(t, 15) * fade >> 8;
  int l2 = track(t, 16) * fade >> 8;
  if (l0 | l1 | l2 | t->noise[0] | t->noise[1] | t->noise[2]){
    mix_tune(&t->hiss[0], track(t, 11) * 40, track(t, 12) * 16);
    mix_tune(&t->hiss[1], track(t, 14) * 40, 1100);
    int burst = t->noise[0] >> 16;
    hiss(t, buf, n, &t->noise[0], l0);
    mix_pole_add(out, buf, n, &t->hiss[0]);
    hiss(t, buf, n, &t->noise[1], l1);
    mix_pole_add(out, buf, n, &t->hiss[1]);
    hiss(t, buf, n, &t->noise[2], l2);
    mix_add(out, buf, n, 4096);
    if (burst > l0) l0 = burst;
  }
  said = loud + (l0 + l1 + l2) / 2;
  t->left--;
  if (++t->part == VOICE_STEPS){
    t->part = 0;
    if (t->left > 0) unpack(t);
  }
  return said;
}

int voice_block(struct Throat* t, int* out, int fed){
  int said = 0;
  for (int at = 0; at < HALF_BLOCK; at += VOICE_STEP){
    if (t->left > 0){
      int loud = voice_step(t, out + at);
      if (loud > said) said = loud;
      t->ring = RING;
    } else if (fed) t->ring = RING;
    else if (t->ring > 0) t->ring--;
  }
  /* The pipe: its mouth, then the echo from its far end. */
  int piped[HALF_BLOCK];
  mix_pole(piped, out, HALF_BLOCK, &t->mouth);
  mix_add(piped, out, HALF_BLOCK, DIRECT);
  mix_comb(piped, HALF_BLOCK, &t->pipe);
  /* What leaves the pipe loses a little of its treble, a sample late:
   * (x[-2] + 14 x[-1] + x) / 16 is -1.1 dB at 3 kHz, -1.7 at 4, -2.2 at 5
   * and -2.5 at 6. Under the flat top of the six-tap upsampler (mix_up) the
   * long vowels were heard with a metallic buzz that this takes away; the
   * music, heard both ways, is no better with it, so only throats have it.
   * 14/16 of x[-1] is taken as x[-1] - x[-1]/8, so that no sample is
   * multiplied (they stay well below 2^30, so the sum of the outer pair
   * cannot overflow either). */
  int a = t->last[0];
  int b = t->last[1];
  for (int i = 0; i < HALF_BLOCK; i++){
    int x = piped[i];
    out[i] = ((a + x) >> 4) + b - (b >> 3);
    a = b;
    b = x;
  }
  t->last[0] = a;
  t->last[1] = b;
  return said > 255 ? 255 : said;
}
