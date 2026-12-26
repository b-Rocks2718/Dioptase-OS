/* The voice; see voice.h.
 *
 * Buzz and breath pass through five resonances in a row, the formants, of
 * which the first three move; for m, n and ng a pair in front of them stands
 * for the nose. The noise of s, f, t and the like is made at the teeth and
 * lips, so it bypasses them and has two resonances of its own.
 *
 * A frame:
 *   0  pitch, 1/64 Hz, two bytes
 *   2  buzz       3  breath
 *   4  formants 1..3 in units of 4, 12 and 16 Hz
 *   7  how wide they are, in units of 4 Hz
 *  10  gap of the nose, units of 4 Hz; NOSE while it is shut
 *  11  noise 1: frequency / 40, width / 16, level
 *  14  noise 2: frequency / 40, level
 *  16  level of plain noise
 *  17  formant 4 in units of 20 Hz
 *
 * In a recording only what changes from one frame to the next is written down:
 * a byte with a bit for each of the first seven of frame_order, and if its
 * highest bit is set two more bytes for the rest; then the new values.
 *
 * At half the rate the numbers for the filters are twice as large, and there
 * is no room for the fourth and fifth formant; the noise of the teeth is kept
 * below 5 kHz, which makes an s duller, as if heard through a wall.
 *
 * The four throats differ in what the tools put into their frames (how long
 * the throat is, how fast and how high it speaks) and in what voice_shape
 * gives them here: the shape of the buzz, which for a breathy voice opens
 * long and closes softly and for a bright one snaps shut, and the fifth
 * resonance. tools/hums.py makes the same buzz in Python, for the hums: keep
 * the two alike. */
#include "fx.h"
#include "mix.h"
#include "score.h"
#include "voice.h"

#define NOSE 272                     /* Hz: the resonance of the nose */
#define NOSE_WIDE 100
#define SHAPES 4                     /* one buzz for each throat */
#define HALF_NOISE_MOST 5000         /* Hz: highest noise at half the rate */

static int buzz_wave[SHAPES][WAVE_SIZE];

static unsigned char frame_order[VOICE_FRAME] = {0, 4, 5, 6, 2, 3, 13, 1, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17};

/* Tune the pair of the nose. */
static void tune_nose(struct Pair* nose, int gap, int half){
  struct Pole p;
  struct Pole z;
  mix_tune(&p, NOSE << half, NOSE_WIDE << half);
  mix_tune(&z, gap << half, NOSE_WIDE << half);
  nose->bz = -z.b;
  nose->cz = -z.c;
  nose->bp = p.b;
  nose->cp = p.c;
  nose->k = fx_div16(p.a, z.a) << 13;
}

/* The flow of air through the vocal cords rises slowly and stops suddenly;
 * the wave is its change: a sine arch while they open, then a deeper and
 * shorter one that breaks off as they shut, then nothing while they are
 * closed. open and shut are percent of a period; soft is how far it is
 * rounded off, which takes the edge off the closing and with it the treble. */
static void make_buzz(int* wave, int open_percent, int shut_percent, int soft){
  int raw[WAVE_SIZE];
  int open = WAVE_SIZE * open_percent / 100;
  int shut = WAVE_SIZE * shut_percent / 100;
  for (int i = 0; i < WAVE_SIZE; i++){
    raw[i] = 0;
    if (i < open) raw[i] = fx_sin(i * 32768 / open) / 104000;
    else if (i < open + shut) raw[i] = -(fx_sin((i - open) * 16384 / shut) / 32768);
  }
  int weight = (soft + 1) * (soft + 1);
  int sum = 0;
  for (int i = 0; i < WAVE_SIZE; i++){
    int v = 0;
    for (int k = -soft; k <= soft; k++) v += raw[(i + k) & (WAVE_SIZE - 1)] * (soft + 1 - fx_abs(k));
    wave[i] = v / weight;
    sum += wave[i];
  }
  for (int i = 0; i < WAVE_SIZE; i++) wave[i] -= sum / WAVE_SIZE;
}

/* How strong a wave is: the sum of its sizes. */
static int strength(int* wave){
  int sum = 0;
  for (int i = 0; i < WAVE_SIZE; i++) sum += fx_abs(wave[i]);
  return sum;
}

void voice_init(void){
  /* IDLE's as in the first game; YIELD's breathy, SPIN's pressed and bright,
   * HALT's soft. All as strong as IDLE's, so that the levels in the frames
   * mean the same for each. */
  static int open[SHAPES] = {42, 58, 34, 46};
  static int shut[SHAPES] = {16, 26, 10, 19};
  static int soft[SHAPES] = {7, 15, 4, 10};
  for (int s = 0; s < SHAPES; s++) make_buzz(buzz_wave[s], open[s], shut[s], soft[s]);
  int goal = strength(buzz_wave[WHO_IDLE]);
  for (int s = 1; s < SHAPES; s++){
    int k = fx_ratio12(goal, strength(buzz_wave[s]));
    for (int i = 0; i < WAVE_SIZE; i++) buzz_wave[s][i] = buzz_wave[s][i] * k >> 12;
  }
}

void voice_shape(struct Throat* t, int who){
  /* The other resonances come with the frames, made for the length of each
   * throat (tools/speech.py): YIELD's is the shortest, HALT's the longest. */
  static int fifths[SHAPES] = {3850, 4700, 4200, 3300};
  who &= 3;
  t->wave = buzz_wave[who];
  t->f5 = fifths[who];
}

/* Go on to the next frame of a recording. */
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

void voice_say(struct Throat* t, unsigned char* recording, int count, int half){
  t->half = half;
  t->at = recording;
  for (int k = 0; k < VOICE_FRAME; k++) t->next[k] = 0;
  unpack(t);
  unpack(t);
  t->left = (count - 1) * VOICE_BLOCKS;
  t->part = 0;
  t->fading = 0;
}

void voice_hush(struct Throat* t){
  if (t->left > 6) t->left = 6;
  t->fading = 1;
}

int voice_busy(struct Throat* t){ return t->left > 0; }

/* Number k of the frames at the end of the current block. */
static int track(struct Throat* t, int k){
  return ((VOICE_BLOCKS - 1 - t->part) * t->now[k] + (t->part + 1) * t->next[k]) / VOICE_BLOCKS;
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

/* A frequency of the noise of the teeth, as a filter at this rate wants it. */
static int noise_hz(struct Throat* t, int hz){
  if (t->half) return fx_min(hz, HALF_NOISE_MOST) << 1;
  return hz;
}

int voice_block(struct Throat* t, int* out){
  int buf[BLOCK];
  if (t->left <= 0) return 0;
  int half = t->half;
  int n = BLOCK >> half;
  int fade = t->fading ? t->left * 42 : 256;
  int pitch = (t->now[0] | t->now[1] << 8) * (VOICE_BLOCKS - 1 - t->part);
  pitch = (pitch + (t->next[0] | t->next[1] << 8) * (t->part + 1)) / VOICE_BLOCKS;
  int loud = track(t, 2) * fade >> 8;
  int air = track(t, 3) * fade >> 8;
  int last = 2;

  mix_tune(&t->formant[0], track(t, 4) * 4 << half, track(t, 7) * 4 << half);
  mix_tune(&t->formant[1], track(t, 5) * 12 << half, track(t, 8) * 4 << half);
  mix_tune(&t->formant[2], track(t, 6) * 16 << half, track(t, 9) * 4 << half);
  if (!half){
    last = 4;
    mix_tune(&t->formant[3], track(t, 17) * 20, 200);
    mix_tune(&t->formant[4], t->f5, 220);
  }

  hiss(t, out, n, &t->breath, air);
  t->buzz.step = pitch * 2684 << half;           /* 2^32 / RATE / 64 */
  int level = t->buzz.level;
  t->buzz.slope = slope(&level, loud, n);
  mix_wave(out, n, &t->buzz, t->wave);
  int gap = track(t, 10) * 4;
  if (gap > NOSE + 8){
    tune_nose(&t->nose, gap, half);
    mix_pair(out, n, &t->nose);
  } else {
    /* Resonance and gap cancel out; keep up with what goes past. */
    t->nose.x1 = out[n - 1];
    t->nose.x2 = out[n - 2];
    t->nose.y1 = t->nose.x1;
    t->nose.y2 = t->nose.x2;
  }
  for (int i = last; i >= 0; i--) mix_pole(out, out, n, &t->formant[i]);

  int l0 = track(t, 13) * fade >> 8;
  int l1 = track(t, 15) * fade >> 8;
  int l2 = track(t, 16) * fade >> 8;
  if (l0 | l1 | l2 | t->noise[0] | t->noise[1] | t->noise[2]){
    mix_tune(&t->hiss[0], noise_hz(t, track(t, 11) * 40), track(t, 12) * 16 << half);
    mix_tune(&t->hiss[1], noise_hz(t, track(t, 14) * 40), 1100 << half);
    hiss(t, buf, n, &t->noise[0], l0);
    mix_pole_add(out, buf, n, &t->hiss[0]);
    hiss(t, buf, n, &t->noise[1], l1);
    mix_pole_add(out, buf, n, &t->hiss[1]);
    if (!half){
      hiss(t, buf, n, &t->noise[2], l2);
      mix_add(out, buf, n, 4096);
    }
  }
  t->left--;
  if (++t->part == VOICE_BLOCKS){
    t->part = 0;
    if (t->left > 0) unpack(t);
  }
  return fx_min(loud + (l0 + l1 + l2) / 2, 255);
}
