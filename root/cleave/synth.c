/* All sound; see synth.h.
 *
 * Signals are ints in which full scale is 2^27 (mix.h). The voice of IDLE is
 * made at the full rate, because its s and t need it; everything else at half
 * of it. Notes and effects are pairs of sine waves of which one shakes the
 * other, which with few numbers gives anything from a flute to a bell. */
#include "fx.h"
#include "plat.h"
#include "mix.h"
#include "voice.h"
#include "audio.h"
#include "world.h"
#include "score.h"
#include "synth.h"

#define NOTES 20                     /* that can sound at a time */
#define RUNS 12                      /* layers of effects, the same */
#define HUMS 3

#define INDEX_ONE 20861              /* depth of a Tone that shakes by one radian */

/* What is left after a block when a sound halves in so many ms: the part that
 * goes, 32 fraction bits. */
#define HALF_IN(ms) (2147483647 / (ms) / 1000 * 5545)

#define UNIT28 268435456             /* 1 for envelopes */
#define LOUDEST 130000000            /* a little below full scale */

/* An instrument. */
struct Sound {
  int ratio;                         /* pitch of the shaking tone, 256 = the same */
  int index0;                        /* how much it shakes, 1/100 radian: when */
  int index1;                        /* struck, and later */
  int dull;                          /* how fast it gets from one to the other */
  int attack;                        /* blocks */
  int decay;
  int sustain;                       /* 28 fraction bits */
  int release;
  int level;                         /* 4096 is full scale */
  int twin;                          /* 1/256 semitones between two of it, or 0 */
  int wobble;                        /* depth of its trembling, 1/256 semitones */
};

static struct Sound sounds[SOUNDS] = {
  {896, 130, 6, HALF_IN(260), 1, HALF_IN(900), 0, HALF_IN(500), 330, 0, 0},
  {1288, 110, 4, HALF_IN(90), 1, HALF_IN(330), 0, HALF_IN(200), 300, 0, 0},
  {256, 35, 60, HALF_IN(900), 150, HALF_IN(3000), 190000000, HALF_IN(420), 110, 11, 7},
  {128, 60, 90, HALF_IN(1500), 260, HALF_IN(4000), 200000000, HALF_IN(800), 130, 9, 5},
  {256, 170, 40, HALF_IN(160), 2, HALF_IN(1100), 40000000, HALF_IN(120), 520, 0, 0},
  {1024, 160, 10, HALF_IN(120), 1, HALF_IN(520), 0, HALF_IN(300), 330, 0, 0},
  {128, 260, 20, HALF_IN(50), 1, HALF_IN(140), 0, HALF_IN(80), 560, 0, 0},
  {512, 4, 14, HALF_IN(900), 220, HALF_IN(3000), 200000000, HALF_IN(700), 80, 6, 10}
};

/* A note that sounds. */
struct Voice {
  struct Sound* sound;               /* NULL while it is free */
  struct Tone tone;
  int pitch;                         /* 1/256 semitones */
  int left;                          /* blocks until it is let go */
  int rising;                        /* blocks of its attack still to come */
  int level;                         /* envelope, 28 fraction bits */
  int loud;                          /* what that is multiplied with, Q28 of a Tone's level */
  int age;
};

/* A part of an effect. Pitches in semitones, 60 is the middle C. */
struct Layer {
  int sound;                         /* CUE_ or SOUND_ number */
  int delay;                         /* blocks */
  int time;
  int from;                          /* its pitch at both ends */
  int to;
  int ratio;                         /* as in struct Sound; 0: noise */
  int index0;                        /* 1/100 radian at both ends; of noise, how */
  int index1;                        /* wide it is, in percent of its frequency */
  int level;                         /* 4096 is full scale */
  int attack;                        /* blocks */
};

static struct Layer layers[] = {
  {CUE_JUMP, 0, 22, 76, 88, 0, 90, 60, 150, 4},
  {CUE_LAND, 0, 26, 45, 31, 256, 120, 0, 700, 1},
  {CUE_LAND, 0, 14, 74, 60, 0, 120, 120, 330, 1},
  {CUE_STEP, 0, 9, 80, 70, 0, 80, 100, 170, 1},
  {CUE_STEP, 0, 9, 50, 40, 256, 60, 0, 170, 1},
  {CUE_FIRE0, 0, 60, 91, 67, 363, 300, 20, 330, 1},
  {CUE_FIRE0, 0, 40, 110, 84, 0, 60, 60, 300, 1},
  {CUE_FIRE0, 0, 20, 55, 38, 256, 200, 0, 420, 1},
  {CUE_FIRE1, 0, 64, 86, 60, 363, 320, 20, 330, 1},
  {CUE_FIRE1, 0, 40, 105, 79, 0, 60, 60, 300, 1},
  {CUE_FIRE1, 0, 22, 50, 33, 256, 200, 0, 420, 1},
  {CUE_OPEN, 0, 170, 69, 69, 896, 120, 0, 260, 2},
  {CUE_OPEN, 10, 170, 76, 76, 896, 110, 0, 220, 2},
  {CUE_OPEN, 20, 200, 81, 81, 896, 100, 0, 180, 2},
  {CUE_OPEN, 0, 90, 66, 96, 0, 40, 25, 170, 40},
  {CUE_FIZZLE, 0, 60, 100, 60, 0, 90, 90, 420, 1},
  {CUE_FIZZLE, 0, 50, 62, 40, 707, 500, 100, 260, 1},
  {CUE_WARP, 0, 100, 58, 82, 0, 70, 40, 520, 45},
  {CUE_WARP, 0, 110, 38, 52, 256, 200, 40, 420, 40},
  {CUE_WARP, 30, 90, 81, 88, 896, 60, 0, 120, 20},
  {CUE_BUTTON_ON, 0, 18, 52, 45, 256, 160, 0, 560, 1},
  {CUE_BUTTON_ON, 14, 80, 72, 72, 1024, 120, 0, 260, 1},
  {CUE_BUTTON_ON, 26, 110, 79, 79, 1024, 120, 0, 260, 1},
  {CUE_BUTTON_OFF, 0, 16, 48, 43, 256, 160, 0, 460, 1},
  {CUE_BUTTON_OFF, 10, 90, 67, 65, 1024, 110, 0, 230, 1},
  {CUE_DOOR, 0, 130, 57, 64, 0, 60, 60, 260, 20},
  {CUE_DOOR, 0, 130, 33, 40, 128, 300, 200, 240, 12},
  {CUE_DOOR, 122, 30, 43, 31, 256, 160, 0, 520, 1},
  {CUE_GRAB, 0, 34, 67, 79, 512, 80, 20, 230, 3},
  {CUE_GRAB, 0, 12, 60, 50, 256, 120, 0, 260, 1},
  {CUE_DROP, 0, 34, 76, 64, 512, 80, 20, 210, 3},
  {CUE_THUD, 0, 30, 47, 34, 256, 160, 0, 700, 1},
  {CUE_THUD, 0, 12, 78, 66, 0, 100, 100, 300, 1},
  {CUE_FLUSH, 0, 90, 88, 76, 896, 90, 0, 170, 1},
  {CUE_FLUSH, 14, 90, 83, 71, 896, 90, 0, 170, 1},
  {CUE_FLUSH, 28, 110, 79, 67, 896, 90, 0, 170, 1},
  {CUE_FLUSH, 0, 130, 108, 90, 0, 40, 40, 130, 30},
  {CUE_DIE, 0, 330, 64, 21, 128, 520, 80, 460, 4},
  {CUE_DIE, 0, 300, 74, 40, 0, 120, 120, 300, 12},
  {CUE_DIE, 0, 60, 40, 24, 256, 200, 0, 700, 1},
  {CUE_PAD, 0, 80, 45, 72, 256, 220, 40, 480, 2},
  {CUE_PAD, 0, 90, 66, 94, 0, 50, 40, 380, 24},
  {CUE_TICK, 0, 10, 93, 90, 512, 120, 0, 190, 1},
  {CUE_TICK, 0, 5, 104, 104, 0, 60, 60, 160, 1},
  {CUE_LIT, 0, 120, 76, 76, 1024, 130, 0, 260, 1},
  {CUE_LIT, 22, 160, 83, 83, 1024, 130, 0, 260, 1},
  {CUE_UNLIT, 0, 90, 83, 83, 1024, 90, 0, 170, 1},
  {CUE_UNLIT, 22, 120, 74, 74, 1024, 90, 0, 170, 1},
  {CUE_DONE, 0, 260, 65, 65, 896, 130, 0, 280, 1},
  {CUE_DONE, 28, 260, 69, 69, 896, 130, 0, 260, 1},
  {CUE_DONE, 56, 260, 72, 72, 896, 130, 0, 260, 1},
  {CUE_DONE, 84, 420, 77, 77, 896, 130, 0, 260, 1},
  {CUE_TOOL, 0, 170, 69, 69, 1024, 120, 0, 240, 1},
  {CUE_TOOL, 24, 170, 74, 74, 1024, 120, 0, 240, 1},
  {CUE_TOOL, 48, 170, 76, 76, 1024, 120, 0, 240, 1},
  {CUE_TOOL, 72, 330, 81, 81, 1024, 120, 0, 260, 1},
  {CUE_GONE, 0, 140, 91, 106, 0, 30, 30, 260, 20},
  {CUE_GONE, 0, 120, 74, 88, 707, 120, 10, 170, 10},
  {CUE_DENIED, 0, 24, 45, 45, 256, 320, 300, 250, 1},
  {CUE_DENIED, 32, 30, 42, 42, 256, 320, 300, 250, 1},
  {SOUND_MOVE, 0, 12, 86, 86, 1024, 80, 0, 150, 1},
  {SOUND_PICK, 0, 60, 81, 81, 1024, 110, 0, 220, 1},
  {SOUND_PICK, 16, 90, 88, 88, 1024, 110, 0, 220, 1},
  {SOUND_BACK, 0, 60, 81, 81, 1024, 90, 0, 190, 1},
  {SOUND_BACK, 16, 80, 74, 74, 1024, 90, 0, 190, 1},
  {SOUND_CARD, 0, 90, 90, 58, 0, 50, 60, 300, 30},
  {SOUND_CARD, 0, 110, 57, 38, 256, 120, 20, 300, 10},
  {SOUND_IRIS, 0, 100, 58, 90, 0, 60, 40, 260, 60},
  {SOUND_IRIS, 0, 120, 45, 57, 256, 60, 20, 240, 40},
  {SOUND_WAKE, 0, 700, 65, 65, 896, 90, 0, 300, 2},
  {SOUND_WAKE, 0, 800, 53, 53, 256, 40, 60, 300, 120},
  {SOUND_WAKE + 1, 0, 700, 69, 69, 896, 90, 0, 300, 2},
  {SOUND_WAKE + 1, 0, 800, 57, 57, 256, 40, 60, 300, 120},
  {SOUND_WAKE + 2, 0, 700, 72, 72, 896, 90, 0, 300, 2},
  {SOUND_WAKE + 2, 0, 800, 60, 60, 256, 40, 60, 300, 120},
  {SOUND_WAKE + 3, 0, 800, 77, 77, 896, 90, 0, 300, 2},
  {SOUND_WAKE + 3, 0, 900, 65, 65, 256, 40, 60, 300, 120},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

/* A layer that sounds. */
struct Run {
  struct Layer* layer;               /* NULL while it is free */
  int age;
  int loud;                          /* 0..255 */
  int shift;                         /* 1/256 semitones, so that no two are alike */
  struct Tone tone;
  struct Pole band;
};

static int sine[WAVE_SIZE];
static int pitch_table[49];          /* steps of an octave, from note 96 on */

static struct Voice voices[NOTES];
static struct Run runs[RUNS];
static struct Tone hum_tone[HUMS][2];
static struct Pole hum_band;
static int hum_near[HUMS];
static int hum_level[HUMS];
static struct Room room;
static struct Throat throat[THROATS];
static int loudness[THROATS];

static struct VoiceFile* recordings;
static struct MusicFile* music;
static struct Piece* piece;          /* being played, or NULL */
static struct Note* next_note;
static int notes_left;
static int now;                      /* blocks since the piece began */
static int wait;                     /* blocks of silence before it */
static int after;                    /* piece number that follows then */

static int voice_gain;               /* 12 fraction bits */
static int music_gain;
static int effect_gain;
static int duck = 4096;              /* music steps back while IDLE speaks */
static int press = 4096;             /* everything does when it is too loud */
static int seed = 777;
static unsigned chance = 20261221;
static int last_half;
static int tick;                     /* blocks made */

/* Phase step at half the rate for a pitch in 1/256 semitones. */
static int pitch_step(int p){
  p = fx_clamp(p, 0, 127 * 256);
  int octave = p / 3072;
  int in = p - octave * 3072;
  int i = in >> 6;
  int v = pitch_table[i] + ((pitch_table[i+1] - pitch_table[i]) >> 6) * (in & 63);
  return octave > 8 ? v << (octave - 8) : v >> (8 - octave);
}

int synth_init(void){
  int bytes = 0;
  recordings = (struct VoiceFile*)plat_map_file("/cleave/data/voice.dat", &bytes);
  if (!recordings || recordings->magic != VOICE_MAGIC) return -1;
  music = (struct MusicFile*)plat_map_file("/cleave/data/music.dat", &bytes);
  if (!music || music->magic != MUSIC_MAGIC) return -1;
  voice_init();
  for (int i = 0; i < WAVE_SIZE; i++) sine[i] = fx_sin(i * 64) / 32769;
  /* 2093 Hz at half the rate, then up by 48ths of an octave. */
  int v = 719150878;
  for (int i = 0; i < 49; i++){
    pitch_table[i] = v;
    v += MULH(v, 62471733);
  }
  for (int i = 1; i < THROATS; i++) throat[i].half = 1;
  /* Lengths without a common divisor, about 30 to 60 ms. */
  room.delay[0] = 787;
  room.delay[1] = 1031;
  room.delay[2] = 1361;
  room.delay[3] = 1777;
  room.gain = 26500;
  room.damp = 17000;
  synth_levels(6, 6, 6);
  return 0;
}

void synth_levels(int voice, int m, int effects){
  /* In percent of what everything was balanced at. */
  static int percent[9] = {0, 6, 16, 30, 48, 72, 100, 120, 140};
  voice_gain = percent[voice] * 1950 / 100;
  music_gain = percent[m] * 7300 / 100;
  effect_gain = percent[effects] * 7600 / 100;
}

/* Let a throat sing or say recording n. */
static void utter(int who, int n){
  if (n < 0 || n >= recordings->count) return;
  struct Recording* r = &recordings->recording[n];
  throat[who].seed = 12345 + n;
  voice_say(&throat[who], (unsigned char*)recordings + r->at, r->frames);
}

void synth_say(int line){ utter(0, line); }

void synth_hush(void){
  for (int i = 0; i < THROATS; i++) voice_hush(&throat[i]);
}

int synth_loudness(int who){ return loudness[who]; }

/* ---- Notes ------------------------------------------------------------- */

static void strike(struct Sound* s, int pitch, int loud, int time){
  struct Voice* v = &voices[0];
  for (int i = 0; i < NOTES; i++){
    if (!voices[i].sound){
      v = &voices[i];
      break;
    }
    /* None free: the one that is missed least. */
    if (voices[i].left <= 0 && (v->left > 0 || voices[i].level < v->level)) v = &voices[i];
  }
  v->sound = s;
  v->pitch = pitch;
  v->left = time;
  v->rising = s->attack;
  v->level = 0;
  v->loud = s->level * loud / 255 << 16;
  v->age = fx_rand(&chance) & 255;
  v->tone.level = 0;
  v->tone.phase = 0;
  v->tone.mphase = 0;
  v->tone.depth = s->index0 * INDEX_ONE / 100 * (128 + (loud >> 1)) >> 8;
}

/* Add all notes to out. */
static void notes(int* out){
  for (int i = 0; i < NOTES; i++){
    struct Voice* v = &voices[i];
    struct Sound* s = v->sound;
    if (!s) continue;
    if (v->rising > 0){
      v->level += (UNIT28 - v->level) / v->rising;
      v->rising--;
    } else if (v->left > 0) v->level -= MULH(v->level - s->sustain, s->decay);
    if (v->left > 0) v->left--;
    else {
      v->rising = 0;
      v->level -= MULH(v->level, s->release);
    }
    if (v->level < UNIT28 / 700 && !v->rising){
      v->sound = 0;
      continue;
    }
    int p = v->pitch;
    if (s->wobble) p += MULH(fx_sin(v->age * 1376), s->wobble << 2);
    v->age++;
    v->tone.step = pitch_step(p);
    v->tone.mstep = fx_mul16(v->tone.step, s->ratio << 8);
    v->tone.depth -= MULH(v->tone.depth - s->index1 * INDEX_ONE / 100, s->dull);
    int goal = MULH(v->level, v->loud);
    v->tone.slope = (goal - v->tone.level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &v->tone, sine);
  }
}

static void begin_piece(int n){
  piece = 0;
  now = 0;
  if (n < 1 || n >= PIECES || !music->piece[n].count) return;
  piece = &music->piece[n];
  next_note = music->note + piece->first;
  notes_left = piece->count;
}

void synth_music(int n){
  /* Let go of everything; the new piece begins when it has died away. */
  for (int i = 0; i < NOTES; i++) voices[i].left = 0;
  piece = 0;
  now = 0;
  after = n;
  wait = 110;
}

int synth_music_blocks(void){ return now; }

/* Go on with the piece by one block. */
static void conduct(void){
  if (wait > 0){
    if (--wait == 0) begin_piece(after);
    return;
  }
  if (!piece) return;
  while (notes_left > 0 && next_note->at <= now){
    struct Note* n = next_note++;
    notes_left--;
    if (n->sound >= SING){
      utter(n->sound - SING, music->song_base + n->pitch);
      continue;
    }
    struct Sound* s = &sounds[n->sound];
    int pitch = n->pitch * 256 + (n->shift - 128) * 4;
    if (s->twin){
      strike(s, pitch - s->twin, n->loud, n->time);
      strike(s, pitch + s->twin, n->loud, n->time);
    } else strike(s, pitch, n->loud, n->time);
  }
  if (now < piece->blocks){
    now++;
    return;
  }
  if (piece->again < 0) return;
  /* From the top, or wherever it goes on. */
  now = piece->again;
  next_note = music->note + piece->first;
  notes_left = piece->count;
  while (notes_left > 0 && next_note->at < now){
    next_note++;
    notes_left--;
  }
}

/* ---- Effects ----------------------------------------------------------- */

void synth_effect(int sound, int loud){
  int shift = (int)(fx_rand(&chance) & 127) - 64;
  if (sound == CUE_STEP) shift *= 4;
  /* Only what is struck varies; tunes stay in tune. */
  else if (sound != CUE_LAND && sound != CUE_THUD && sound != CUE_JUMP) shift = 0;
  for (struct Layer* l = layers; l->sound; l++){
    if (l->sound != sound) continue;
    struct Run* r = 0;
    int oldest = -1;
    for (int i = 0; i < RUNS; i++){
      if (!runs[i].layer){
        r = &runs[i];
        break;
      }
      int over = runs[i].age * 256 / (runs[i].layer->delay + runs[i].layer->time);
      if (over > oldest){
        oldest = over;
        r = &runs[i];
      }
    }
    r->layer = l;
    r->age = 0;
    r->loud = loud;
    r->shift = shift;
    r->tone.phase = 0;
    r->tone.mphase = 0;
    r->tone.level = 0;
    r->band.y1 = 0;
    r->band.y2 = 0;
  }
}

/* Add all effects to out. */
static void effects(int* out){
  int buf[HALF_BLOCK];
  for (int i = 0; i < RUNS; i++){
    struct Run* r = &runs[i];
    struct Layer* l = r->layer;
    if (!l) continue;
    int t = r->age++ - l->delay;
    if (t < 0) continue;
    if (t > l->time){
      r->layer = 0;
      continue;
    }
    int pitch = l->from * 256 + (l->to - l->from) * 256 * t / l->time + r->shift;
    int env = 4096;
    if (t < l->attack) env = 4096 * (t + 1) / l->attack;
    else {
      int k = (l->time - t) * 256 / (l->time - l->attack + 1);
      env = k * k >> 4;
    }
    int goal = (l->level * r->loud >> 8) * env;
    int slope = (goal - r->tone.level) / HALF_BLOCK;
    int step = pitch_step(pitch);
    int index = l->index0 + (l->index1 - l->index0) * t / l->time;
    if (l->ratio){
      r->tone.step = step;
      r->tone.mstep = fx_mul16(step, l->ratio << 8);
      r->tone.depth = index * INDEX_ONE / 100;
      r->tone.slope = slope;
      mix_tone(out, HALF_BLOCK, &r->tone, sine);
    } else {
      /* At half the rate a filter wants twice the frequency. */
      int f = fx_min(MULH(step, RATE / 2) * 2, 11500);
      mix_band(&r->band, f, fx_max(f * index / 100, 60));
      seed = mix_noise(buf, HALF_BLOCK, seed, r->tone.level, slope);
      r->tone.level += slope * HALF_BLOCK;
      mix_pole_add(out, buf, HALF_BLOCK, &r->band);
    }
  }
}

void synth_hum(int which, int near){ hum_near[which] = near; }

/* Machines: 0 a beam, 1 a bus, 2 the curtain of a flush. */
static void hums(int* out){
  int buf[HALF_BLOCK];
  static int hum_pitch[4] = {43, 55, 50, 57};
  for (int i = 0; i < HUMS; i++){
    int goal = hum_near[i] * hum_near[i] >> 4;             /* 0..4064 */
    if (goal > hum_level[i] + 12) hum_level[i] += 12;
    else if (goal < hum_level[i] - 12) hum_level[i] -= 12;
    else hum_level[i] = goal;
    if (!hum_level[i] && !hum_tone[i][0].level) continue;
    int drift = fx_sin(tick * 37 + i * 20000) >> 20;       /* +-1024 */
    if (i == 2){
      goal = hum_level[i] * (3000 + drift) >> 12 << 8;
      int slope = (goal - hum_tone[i][0].level) / HALF_BLOCK;
      seed = mix_noise(buf, HALF_BLOCK, seed, hum_tone[i][0].level, slope);
      hum_tone[i][0].level += slope * HALF_BLOCK;
      mix_band(&hum_band, 3000 + drift, 1100);
      mix_pole_add(out, buf, HALF_BLOCK, &hum_band);
      continue;
    }
    for (int k = 0; k < 2; k++){
      struct Tone* t = &hum_tone[i][k];
      goal = hum_level[i] * (i ? 44 : 36) * (k ? 3000 + drift : 3000 - drift) >> 12 << 3;
      t->step = pitch_step(hum_pitch[i * 2 + k] * 256 + (k ? 9 : -9));
      t->mstep = i ? t->step >> 1 : t->step * 2;
      t->depth = (i ? 90 : 170) * INDEX_ONE / 100 + drift * 6;
      t->slope = (goal - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
    }
  }
}

/* ---- All of it --------------------------------------------------------- */

void synth_block(short* pcm){
  int full[BLOCK];
  int half[HALF_BLOCK];              /* what is heard, at half the rate */
  int send[HALF_BLOCK];              /* what the room hears */
  int part[BLOCK];
  tick++;
  conduct();
  mix_clear(full, BLOCK);
  mix_clear(half, HALF_BLOCK);
  mix_clear(send, HALF_BLOCK);

  loudness[0] = voice_block(&throat[0], part);
  if (loudness[0] || throat[0].left > 0){
    mix_add(full, part, BLOCK, voice_gain);
    mix_down(part, part, HALF_BLOCK);
    mix_add(send, part, HALF_BLOCK, voice_gain * 3 >> 3);
  }
  for (int i = 1; i < THROATS; i++){
    loudness[i] = voice_block(&throat[i], part);
    if (!loudness[i] && throat[i].left <= 0) continue;
    mix_add(half, part, HALF_BLOCK, voice_gain * 5 >> 3);
    mix_add(send, part, HALF_BLOCK, voice_gain >> 1);
  }

  /* While IDLE speaks (not while it sings) the music is lower. */
  int goal = loudness[0] && !(piece && piece->again < 0) ? 2300 : 4096;
  duck += goal < duck ? -fx_min(duck - goal, 24) : fx_min(goal - duck, 8);
  mix_clear(part, HALF_BLOCK);
  notes(part);
  int gain = music_gain * duck >> 12;
  mix_add(half, part, HALF_BLOCK, gain);
  mix_add(send, part, HALF_BLOCK, gain * 5 >> 3);

  mix_clear(part, HALF_BLOCK);
  effects(part);
  hums(part);
  mix_add(half, part, HALF_BLOCK, effect_gain);
  mix_add(send, part, HALF_BLOCK, effect_gain * 3 >> 3);

  mix_room(half, send, HALF_BLOCK, &room);
  last_half = mix_up(full, half, HALF_BLOCK, last_half);

  /* Four voices and the music can be more than the device takes: then all of
   * it steps back at once, and returns slowly. */
  int top = 0;
  for (int i = 0; i < BLOCK; i++){
    int v = full[i];
    if (v < 0) v = -v;
    if (v > top) top = v;
  }
  if (top > LOUDEST) press = fx_min(press, fx_ratio12(LOUDEST, top));
  if (press < 4096){
    mix_clear(part, BLOCK);
    mix_add(part, full, BLOCK, press);
    mix_out(pcm, part, BLOCK);
    press += 4;
  } else mix_out(pcm, full, BLOCK);
}
