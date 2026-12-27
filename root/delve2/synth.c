/* Core audio synthesizer for DELVE 2; see synth.h and audio.h.
 *
 * All synthesis (sign strokes, spoken signs, deep calls, layered music,
 * immediate musical moments, effects, continuous hums, and FDN room reverb)
 * runs at half rate (12,500 Hz, 50 samples per 4 ms block) and upsamples to
 * 25,000 Hz at the end of synth_block(). Signals are 32-bit signed ints with
 * full scale at 2^27 (mix.h).
 *
 * While audio_slow(amount) is non-zero, non-clear voices, effects, and hums
 * are pulled down up to an octave, the music clock slows toward a third of
 * normal speed, and the world bus passes through a dulling lowpass filter,
 * leaving sign strokes and spoken signs crystal clear above the hushed world. */
#include "mix.h"
#include "audio.h"
#include "score.h"
#include "synth.h"

/* Provided by the game's platform layer (plat.c on guest, listen.c on host). */
void* plat_map_file(char* name, int* bytes);

#define NOTES 20                     /* concurrent music, moment, and sign voices */
#define RUNS 16                      /* concurrent effect parts */
#define CUES 24                      /* delayed note cues for signs and deep calls */
#define INDEX_ONE 20861              /* FM depth per radian of phase deviation */

/* Exponential decay factor per 4 ms block for a given half-life in ms (Q32). */
#define HALF_IN(ms) (2147483647 / (ms) / 1000 * 5545)

#define UNIT28 268435456             /* 1.0 for voice envelopes */
#define NOTE_QUIET 5000              /* voice culling floor (~-66 dB) */
#define LOUDEST 126000000            /* soft limiter threshold just under full scale */
#define FADE_BLOCKS 500              /* default layer fade time: 2.0 s */

/* Wave selector for struct Sound.wave_id. */
#define WAVE_FM 0                    /* two-operator FM using sine[] */
#define WAVE_HARMONIUM 1             /* reedy bellows harmonium */
#define WAVE_CHOIR 2                 /* closed-mouth vocal formant */
#define WAVE_ORGAN 3                 /* deep stone organ pipe */
#define WAVE_SAW_BOW 4               /* bowed saw and solo string */
#define WAVE_FLUTE 5                 /* hollow wooden flute */
#define WAVE_PIANO 6                 /* muffled old upright piano */

/* Basic integer helpers so synth.c compiles cleanly with no external math header. */
static int s_abs(int a){ return a < 0 ? -a : a; }
static int s_min(int a, int b){ return a < b ? a : b; }
static int s_max(int a, int b){ return a > b ? a : b; }
static int s_clamp(int a, int lo, int hi){ return a < lo ? lo : a > hi ? hi : a; }

/* Fixed-point 16.16 multiply matching fx_mul on both bcc and gcc. */
static int s_mul16(int a, int b){
  return (int)(((unsigned)MIX_MULH(a, b) << 16) | ((unsigned)(a * b) >> 16));
}

/* Deterministic xorshift32 PRNG for subtle pitch and event variation. */
static unsigned s_rand(unsigned* st){
  unsigned v = *st;
  if (v == 0) v = 2463534242u;
  v ^= v << 13;
  v ^= v >> 17;
  v ^= v << 5;
  *st = v;
  return v;
}

/* Parameters of a DELVE 2 musical instrument. */
struct Sound {
  int ratio;                         /* modulator/carrier ratio, 256 = 1:1 */
  int index0;                        /* initial FM index in 1/100 rad */
  int index1;                        /* sustained FM index in 1/100 rad */
  int dull;                          /* FM index decay rate (HALF_IN) */
  int attack;                        /* attack duration in 4 ms blocks */
  int decay;                         /* sustain-approach decay rate */
  int sustain;                       /* sustain level in Q28 */
  int release;                       /* post-note-off release rate */
  int level;                         /* base output level (4096 = full scale) */
  int twin;                          /* detune in 1/256 semitones for twin voice, or 0 */
  int wobble;                        /* delayed vibrato depth in 1/256 semitones */
  int top;                           /* MIDI note above which FM index rolls off */
  int wave_id;                       /* WAVE_* selector */
};

static struct Sound sounds[INST_COUNT] = {
  /* 0  INST_STAFF */        {256,  34,   6, HALF_IN(160),   5, HALF_IN(1400), 145000000, HALF_IN(360), 470,  5,  0, 96, WAVE_FM},
  /* 1  INST_STONE_CHOIR */  {256,   0,   0, HALF_IN(200),  16, HALF_IN(3400), 220000000, HALF_IN(420), 610,  0, 14, 96, WAVE_CHOIR},
  /* 2  INST_ORGAN_PIPE */   {256,   0,   0, HALF_IN(200),  20, HALF_IN(5000), 240000000, HALF_IN(480), 460,  5,  0, 86, WAVE_ORGAN},
  /* 3  INST_CAVE_HUM */     {256,   0,   0, HALF_IN(200),  44, HALF_IN(5500), 230000000, HALF_IN(760), 390,  8, 10, 90, WAVE_CHOIR},
  /* 4  INST_DUST_BOX */     {768,  98,   5, HALF_IN(75),    1, HALF_IN(460),          0, HALF_IN(280), 620,  0,  0, 84, WAVE_FM},
  /* 5  INST_HARMONIUM */    {256,   0,   0, HALF_IN(200),  28, HALF_IN(3800), 220000000, HALF_IN(300), 580,  0, 14, 92, WAVE_HARMONIUM},
  /* 6  INST_BOWED_SAW */    {256,   0,   0, HALF_IN(200),  54, HALF_IN(5000), 235000000, HALF_IN(520), 560,  0, 26, 88, WAVE_SAW_BOW},
  /* 7  INST_MEN_CHOIR */    {256,   0,   0, HALF_IN(200),  62, HALF_IN(6000), 235000000, HALF_IN(680), 390,  9, 12, 84, WAVE_CHOIR},
  /* 8  INST_CLAPPER_BELL */ {706, 130,  10, HALF_IN(420),  14, HALF_IN(1800),         0, HALF_IN(920), 660,  0,  0, 76, WAVE_FM},
  /* 9  INST_BARREL_ORGAN */ {512,  52,  20, HALF_IN(260),  12, HALF_IN(2400), 195000000, HALF_IN(240), 520,  0, 24, 86, WAVE_FM},
  /* 10 INST_WOOD_FLUTE */   {256,   0,   0, HALF_IN(200),  18, HALF_IN(3200), 215000000, HALF_IN(240), 590,  0, 16, 96, WAVE_FLUTE},
  /* 11 INST_UPRIGHT_PIANO */{256,   0,   0, HALF_IN(200),   1, HALF_IN(460),          0, HALF_IN(180), 670,  0,  0, 86, WAVE_PIANO},
  /* 12 INST_ONE_STRING */   {256,   0,   0, HALF_IN(200),  58, HALF_IN(5600), 230000000, HALF_IN(620), 540,  0, 12, 90, WAVE_SAW_BOW},
  /* 13 INST_SUN_BRASS */    {256,  42, 130, HALF_IN(900),  34, HALF_IN(3600), 215000000, HALF_IN(520), 420,  7,  8, 84, WAVE_FM},
  /* 14 INST_STONE_PERC */   {768, 120,   8, HALF_IN(45),    1, HALF_IN(160),          0, HALF_IN(95),  660,  0,  0, 86, WAVE_FM},
  /* 15 INST_BREATH_PAD */   {128,  24,  42, HALF_IN(1500),180, HALF_IN(5000), 215000000, HALF_IN(950), 270,  7,  4, 80, WAVE_FM}
};

/* Musical key (MIDI root and minor flag) for each MUSIC_* piece. */
static unsigned char piece_root[PIECES] = {
  60, /* 0  NONE -> C */
  60, /* 1  TITLE -> C major */
  57, /* 2  HOME -> A minor */
  62, /* 3  WORKINGS -> D minor */
  64, /* 4  HALLS -> E minor */
  60, /* 5  SEA -> C minor */
  65, /* 6  WOOD -> F minor (F major when layer 4 active) */
  57, /* 7  HOUSE -> A minor */
  60, /* 8  SMALL -> C major */
  62, /* 9  BOSS_DOG -> D minor */
  64, /* 10 BOSS_PRECENTOR -> E minor */
  60, /* 11 BOSS_FISH -> C minor */
  65, /* 12 BOSS_SUN -> F major */
  60, /* 13 BOSS_MOTHER -> C major */
  60, /* 14 END_GAME -> C major */
  60, /* 15 END_ASCENT -> C major */
  60, /* 16 CREDITS -> C major */
  60, 60, 60
};
static unsigned char piece_minor[PIECES] = {
  0, 0, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0
};

/* Fallback key per room when MUSIC_NONE is active. */
static unsigned char room_root[ROOM_COUNT] = {57, 57, 62, 62, 64, 64, 60, 65, 57, 60, 60, 60, 58};
static unsigned char room_minor[ROOM_COUNT] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1};

/* Stroke sequences for each SIGN_* (values are STROKE_D..STROKE_SIX, -1 = end). */
static signed char sign_strokes[SIGN_COUNT][4] = {
  {STROKE_U, STROKE_R, -1, -1},                /* SIGN_LIGHT:   8 5 */
  {STROKE_L, STROKE_D, -1, -1},                /* SIGN_DARK:    3 1 */
  {STROKE_R, STROKE_U, -1, -1},                /* SIGN_PUSH:    5 8 */
  {STROKE_D, STROKE_L, -1, -1},                /* SIGN_PULL:    1 3 */
  {STROKE_U, STROKE_R, STROKE_D, -1},          /* SIGN_OPEN:    8 5 1 */
  {STROKE_U, STROKE_L, STROKE_D, -1},          /* SIGN_CLOSE:   8 3 1 */
  {STROKE_U, STROKE_R, STROKE_U, -1},          /* SIGN_FIRE:    8 5 8 */
  {STROKE_D, STROKE_L, STROKE_D, -1},          /* SIGN_COLD:    1 3 1 */
  {STROKE_D, STROKE_R, STROKE_U, -1},          /* SIGN_WAKE:    1 5 8 */
  {STROKE_D, STROKE_L, STROKE_U, -1},          /* SIGN_SLEEP:   1 3 8 */
  {STROKE_R, STROKE_U, STROKE_L, -1},          /* SIGN_RISE:    5 8 3 */
  {STROKE_R, STROKE_D, STROKE_L, -1},          /* SIGN_FALL:    5 1 3 */
  {STROKE_R, STROKE_D, STROKE_L, STROKE_U},    /* SIGN_AFTER:   5 1 3 8 */
  {STROKE_D, STROKE_R, STROKE_U, STROKE_L},    /* SIGN_BEFORE:  1 5 8 3 */
  {STROKE_U, STROKE_SIX, -1, -1},              /* SIGN_HELLO:   8 6 */
  {STROKE_SIX, STROKE_D, -1, -1}               /* SIGN_GOODBYE: 6 1 */
};

/* Active voice for music, moments, strokes, signs, and calls. */
struct Voice {
  struct Sound* sound;               /* 0 when free */
  struct Tone tone;
  int* wave;                         /* wavetable pointer, or 0 for FM sine */
  int pitch;                         /* 1/256 semitones */
  int target;                        /* glide destination */
  int bend;                          /* pitch delta per block while gliding */
  int bending;                       /* blocks remaining in glide */
  int left;                          /* blocks until note-off */
  int rising;                        /* blocks remaining in attack */
  int level;                         /* envelope in Q28 */
  int loud;                          /* scaled voice amplitude */
  int bright;                        /* high-register FM scaling in Q12 */
  int layer;                         /* 0..TRACKS-1 music, -1 moment, -2 clear sign/call */
  int clear;                         /* 1 = unaffected by audio_slow() pitch/dulling */
  int age;                           /* blocks since note-on */
};

/* One delayed note scheduled by synth_sign() or synth_call(). */
struct Cue {
  int wait;                          /* 4 ms blocks until fire (-1 = free) */
  int inst;
  int pitch;                         /* 1/256 semitones */
  int loud;                          /* 1..255 */
  int time;                          /* hold blocks */
  int bend;                          /* 1/256 semitones */
  int layer;                         /* -1 or -2 */
  int clear;                         /* 1 = clear bus */
};

/* One synthesis component of a sound effect or ambient room event. */
struct Part {
  int sound;                         /* SFX_* or AMB_* id */
  int delay;                         /* start delay in 4 ms blocks */
  int time;                          /* duration in 4 ms blocks */
  int from;                          /* start pitch in MIDI semitones */
  int to;                            /* end pitch in MIDI semitones */
  int ratio;                         /* FM ratio (256 = 1:1), or 0 for bandpass noise */
  int index0;                        /* start FM index (1/100 rad) or noise BW % */
  int index1;                        /* end FM index (1/100 rad) or noise BW % */
  int level;                         /* peak amplitude (4096 = full scale) */
  int attack;                        /* attack duration in 4 ms blocks */
};

/* Internal room-ambience event IDs (well above SFX_COUNT). */
#define AMB_RAIN_DROP 200
#define AMB_THUNDER 201
#define AMB_TIMBER_CREAK 202
#define AMB_MINE_DRIP 203
#define AMB_SHAFT_DROP 204
#define AMB_HALL_STONE 205
#define AMB_SEA_SWELL 206
#define AMB_WOOD_CLAP 207
#define AMB_WOOD_RUSTLE 208
#define AMB_HOUSE_CREAK 209
#define AMB_HOUSE_TICK 210
#define AMB_SMALL_DRIP 211

/* Effect definitions: every SFX_* in audio.h plus AMB_* room events. */
static struct Part parts[] = {
  /* Footsteps (stone, wood, gravel, metal, water, carpet, dust) and movement. */
  {SFX_STEP_STONE, 0, 8, 84, 72, 0, 60, 75, 175, 1},
  {SFX_STEP_STONE, 0, 9, 52, 44, 256, 75, 10, 165, 1},
  {SFX_STEP_WOOD, 0, 12, 50, 44, 361, 100, 15, 185, 1},
  {SFX_STEP_WOOD, 0, 8, 76, 68, 0, 70, 75, 105, 1},
  {SFX_STEP_GRAVEL, 0, 15, 88, 76, 0, 85, 115, 195, 2},
  {SFX_STEP_GRAVEL, 4, 12, 80, 70, 0, 75, 95, 145, 2},
  {SFX_STEP_METAL, 0, 12, 78, 77, 706, 155, 22, 190, 1},
  {SFX_STEP_METAL, 0, 8, 54, 48, 256, 85, 10, 155, 1},
  {SFX_STEP_WATER, 0, 24, 80, 90, 0, 65, 85, 220, 2},
  {SFX_STEP_WATER, 4, 18, 70, 82, 256, 22, 5, 125, 1},
  {SFX_STEP_CARPET, 0, 10, 62, 54, 0, 100, 115, 120, 2},
  {SFX_STEP_CARPET, 0, 9, 38, 32, 256, 35, 5, 130, 2},
  {SFX_STEP_DUST, 0, 18, 94, 82, 0, 65, 95, 170, 3},
  {SFX_STEP_DUST, 2, 10, 64, 58, 256, 25, 5, 85, 2},
  {SFX_JUMP, 0, 18, 70, 84, 0, 85, 65, 145, 4},
  {SFX_JUMP, 0, 12, 46, 54, 256, 35, 10, 115, 2},
  {SFX_LAND, 0, 22, 44, 30, 256, 120, 12, 440, 1},
  {SFX_LAND, 0, 14, 74, 58, 0, 100, 115, 240, 1},
  {SFX_DASH, 0, 28, 78, 60, 0, 65, 95, 260, 3},
  {SFX_DASH, 2, 18, 56, 46, 256, 45, 10, 165, 2},
  {SFX_CLIMB, 0, 14, 74, 66, 0, 75, 90, 195, 2},
  {SFX_CLIMB, 12, 16, 52, 44, 256, 85, 12, 240, 1},
  {SFX_CLIMB, 14, 14, 78, 68, 0, 80, 95, 165, 2},

  /* Staff, sparks (soft, dry, never tiring), and sign world effects. */
  {SFX_SPARK, 0, 11, 86, 76, 0, 55, 75, 140, 1},
  {SFX_SPARK, 0, 9, 76, 72, 361, 48, 8, 120, 1},
  /* Blocked/stone spark: high brittle glassy tink, zero low end (did not count). */
  {SFX_SPARK_STONE, 0, 9, 95, 89, 0, 42, 55, 195, 1},
  {SFX_SPARK_STONE, 0, 14, 80, 76, 706, 130, 18, 210, 1},
  /* Accepted body hit: warm punchy low-mid stone-crack + firm thump (counted). */
  {SFX_SPARK_BODY, 0, 18, 54, 40, 256, 120, 18, 285, 1},
  {SFX_SPARK_BODY, 0, 14, 64, 50, 361, 95, 14, 215, 1},
  {SFX_SPARK_BODY, 0, 11, 78, 64, 0, 75, 95, 190, 1},
  {SFX_SIGN_DUST, 0, 26, 92, 74, 0, 70, 105, 190, 2},
  {SFX_SIGN_DUST, 6, 22, 82, 68, 0, 85, 110, 140, 3},
  {SFX_SIGN_SEND, 0, 24, 68, 82, 0, 60, 80, 180, 4},
  {SFX_SIGN_SEND, 0, 20, 62, 70, 256, 40, 10, 145, 3},
  {SFX_SIGN_SELF, 0, 36, 72, 60, 0, 60, 80, 165, 10},
  {SFX_SIGN_SELF, 0, 34, 58, 64, 256, 28, 6, 155, 8},
  {SFX_SIGN_SET, 0, 16, 84, 76, 0, 55, 70, 175, 1},
  {SFX_SIGN_SET, 4, 24, 64, 64, 361, 80, 12, 190, 2},
  {SFX_LIGHT_ON, 0, 12, 92, 86, 0, 60, 70, 180, 1},
  {SFX_LIGHT_ON, 2, 75, 72, 72, 256, 36, 6, 215, 5},
  {SFX_LIGHT_ON, 6, 60, 84, 84, 512, 18, 4, 130, 8},
  {SFX_DARK_OUT, 0, 70, 76, 54, 0, 65, 95, 210, 8},
  {SFX_DARK_OUT, 0, 85, 52, 38, 256, 35, 8, 235, 10},
  {SFX_PUSH_HIT, 0, 26, 52, 34, 256, 140, 20, 380, 1},
  {SFX_PUSH_HIT, 0, 22, 82, 60, 0, 80, 100, 310, 1},
  {SFX_PULL_DRAG, 0, 90, 46, 42, 181, 310, 260, 290, 12},
  {SFX_PULL_DRAG, 0, 85, 70, 62, 0, 65, 75, 250, 10},
  {SFX_OPEN_LOCK, 0, 14, 74, 78, 706, 170, 25, 260, 1},
  {SFX_OPEN_LOCK, 10, 38, 60, 67, 256, 42, 8, 220, 4},
  {SFX_CLOSE_BIND, 0, 18, 62, 48, 706, 210, 30, 320, 1},
  {SFX_CLOSE_BIND, 8, 40, 50, 40, 256, 120, 20, 280, 1},
  {SFX_FIRE_CATCH, 0, 85, 68, 82, 0, 80, 100, 310, 10},
  {SFX_FIRE_CATCH, 0, 50, 44, 34, 256, 120, 25, 250, 5},
  {SFX_FIRE_CATCH, 18, 55, 86, 76, 0, 65, 85, 190, 8},
  {SFX_COLD_FREEZE, 0, 80, 96, 88, 0, 45, 65, 220, 14},
  {SFX_COLD_FREEZE, 8, 65, 88, 92, 896, 120, 14, 210, 6},
  {SFX_COLD_FREEZE, 22, 55, 95, 98, 896, 110, 12, 175, 6},
  {SFX_ICE_SHATTER, 0, 68, 94, 90, 896, 170, 14, 290, 1},
  {SFX_ICE_SHATTER, 6, 56, 100, 96, 896, 160, 14, 240, 1},
  {SFX_ICE_SHATTER, 0, 30, 104, 84, 0, 55, 75, 300, 1},
  {SFX_RISE_PILLAR, 0, 150, 34, 46, 128, 270, 180, 380, 24},
  {SFX_RISE_PILLAR, 0, 140, 62, 74, 0, 75, 85, 290, 20},
  {SFX_RISE_PILLAR, 110, 26, 44, 38, 256, 130, 15, 310, 2},
  {SFX_FALL_SHOCK, 0, 110, 44, 22, 128, 360, 90, 520, 1},
  {SFX_FALL_SHOCK, 0, 85, 74, 48, 0, 100, 120, 410, 2},
  {SFX_WAKE_RING, 0, 160, 62, 62, 706, 130, 12, 230, 4},
  {SFX_WAKE_RING, 10, 180, 69, 69, 256, 30, 6, 190, 8},
  {SFX_WAKE_RING, 20, 170, 74, 74, 256, 20, 4, 150, 10},
  {SFX_SLEEP_HUSH, 0, 110, 72, 62, 0, 60, 85, 195, 28},
  {SFX_SLEEP_HUSH, 10, 130, 62, 57, 256, 20, 4, 165, 26},
  /* AFTER: fast-forward growth/aging (rapid climbing woody creaks + airy sweep). */
  {SFX_AFTER_GROW, 0, 34, 46, 55, 181, 300, 210, 260, 6},
  {SFX_AFTER_GROW, 16, 36, 53, 62, 181, 280, 190, 240, 6},
  {SFX_AFTER_GROW, 34, 42, 60, 70, 181, 260, 170, 220, 6},
  {SFX_AFTER_GROW, 10, 95, 72, 92, 0, 65, 80, 190, 24},
  /* BEFORE: rubble mending backwards (reverse-envelope rising swells ending in a lock). */
  {SFX_BEFORE_MEND, 0, 46, 56, 68, 0, 70, 55, 220, 42},
  {SFX_BEFORE_MEND, 24, 52, 62, 76, 0, 65, 50, 240, 48},
  {SFX_BEFORE_MEND, 40, 62, 48, 60, 256, 20, 90, 270, 56},
  {SFX_BEFORE_MEND, 98, 22, 48, 42, 256, 130, 15, 360, 1},

  /* The seven Great Words (sign + its opposite in one breath). */
  {SFX_GREAT_FLASH, 0, 18, 100, 86, 0, 50, 70, 420, 1},
  {SFX_GREAT_FLASH, 4, 180, 72, 72, 256, 48, 6, 310, 3},
  {SFX_GREAT_FLASH, 4, 160, 84, 84, 512, 26, 4, 210, 4},
  {SFX_GREAT_SHATTER, 0, 120, 46, 28, 128, 380, 110, 480, 1},
  {SFX_GREAT_SHATTER, 0, 95, 92, 76, 896, 190, 20, 320, 1},
  {SFX_GREAT_SHATTER, 8, 85, 84, 68, 0, 80, 100, 340, 2},
  {SFX_GREAT_BITE, 0, 32, 54, 34, 706, 290, 40, 460, 1},
  {SFX_GREAT_BITE, 10, 65, 38, 24, 128, 340, 80, 440, 1},
  {SFX_GREAT_BITE, 6, 42, 78, 56, 0, 80, 100, 330, 1},
  {SFX_GREAT_STEAM, 0, 210, 76, 96, 0, 70, 90, 360, 28},
  {SFX_GREAT_STEAM, 10, 180, 62, 78, 0, 85, 105, 270, 32},
  {SFX_GREAT_STEAM, 0, 60, 48, 36, 256, 110, 20, 240, 4},
  {SFX_GREAT_DREAM, 0, 240, 60, 60, 256, 24, 6, 240, 60},
  {SFX_GREAT_DREAM, 18, 230, 67, 67, 256, 18, 4, 200, 65},
  {SFX_GREAT_DREAM, 36, 220, 72, 72, 512, 14, 4, 160, 70},
  {SFX_GREAT_QUAKE, 0, 240, 38, 20, 128, 400, 110, 560, 4},
  {SFX_GREAT_QUAKE, 0, 210, 72, 42, 0, 105, 125, 450, 6},
  {SFX_GREAT_QUAKE, 30, 140, 58, 40, 181, 290, 120, 300, 12},
  {SFX_GREAT_STOP, 0, 14, 92, 92, 706, 240, 25, 340, 1},
  {SFX_GREAT_STOP, 8, 170, 64, 40, 256, 95, 10, 330, 6},
  {SFX_GREAT_STOP, 12, 150, 74, 50, 0, 60, 90, 220, 14},

  /* Doors, lifts, and physical things. */
  {SFX_DOOR_WOOD_OPEN, 0, 95, 52, 58, 181, 330, 250, 260, 14},
  {SFX_DOOR_WOOD_OPEN, 0, 60, 72, 64, 0, 75, 85, 180, 10},
  {SFX_DOOR_WOOD_CLOSE, 0, 26, 48, 36, 361, 180, 25, 390, 1},
  {SFX_DOOR_WOOD_CLOSE, 0, 18, 76, 62, 0, 85, 95, 250, 1},
  {SFX_DOOR_IRON_OPEN, 0, 120, 60, 68, 706, 260, 180, 290, 12},
  {SFX_DOOR_IRON_OPEN, 0, 100, 82, 76, 0, 65, 75, 220, 14},
  {SFX_DOOR_IRON_CLOSE, 0, 55, 58, 52, 706, 310, 45, 420, 1},
  {SFX_DOOR_IRON_CLOSE, 4, 28, 42, 32, 256, 150, 20, 350, 1},
  {SFX_DOOR_STONE_OPEN, 0, 150, 36, 43, 128, 280, 200, 350, 18},
  {SFX_DOOR_STONE_OPEN, 0, 145, 62, 68, 0, 70, 75, 280, 20},
  {SFX_DOOR_STONE_CLOSE, 0, 120, 42, 34, 128, 260, 180, 330, 12},
  {SFX_DOOR_STONE_CLOSE, 104, 30, 40, 28, 256, 180, 20, 460, 1},
  {SFX_DOOR_GREAT_OPEN, 0, 260, 30, 38, 128, 340, 220, 440, 40},
  {SFX_DOOR_GREAT_OPEN, 10, 240, 56, 62, 0, 75, 85, 330, 45},
  {SFX_DOOR_GREAT_CLOSE, 0, 210, 36, 26, 128, 320, 190, 420, 25},
  {SFX_DOOR_GREAT_CLOSE, 185, 50, 34, 22, 256, 210, 25, 520, 1},
  {SFX_LID_SHUT, 0, 18, 54, 44, 361, 165, 20, 340, 1},
  {SFX_LID_SHUT, 4, 14, 78, 66, 0, 75, 85, 210, 1},
  {SFX_BARREL, 0, 32, 48, 42, 361, 175, 35, 330, 2},
  {SFX_BARREL, 12, 26, 44, 38, 361, 155, 25, 260, 2},
  {SFX_BARREL, 0, 24, 76, 62, 0, 80, 95, 230, 2},
  {SFX_CART, 0, 55, 54, 48, 706, 240, 120, 310, 4},
  {SFX_CART, 0, 60, 68, 58, 0, 75, 90, 260, 6},
  {SFX_WHEEL_ROLL, 0, 70, 46, 44, 361, 160, 90, 235, 8},
  {SFX_WHEEL_ROLL, 16, 55, 64, 58, 0, 75, 85, 180, 10},
  {SFX_CHAIN, 0, 16, 86, 84, 706, 230, 35, 250, 1},
  {SFX_CHAIN, 10, 18, 82, 80, 706, 210, 30, 220, 1},
  {SFX_CHAIN, 22, 22, 88, 85, 706, 200, 25, 190, 1},
  {SFX_BELL, 0, 360, 69, 69, 706, 155, 14, 260, 1},
  {SFX_BELL, 0, 420, 57, 57, 256, 30, 6, 130, 2},
  {SFX_GLASS, 0, 65, 94, 92, 896, 150, 12, 245, 1},
  {SFX_GLASS, 7, 52, 99, 97, 896, 140, 12, 205, 1},
  {SFX_GLASS, 0, 20, 106, 92, 0, 50, 65, 210, 1},
  {SFX_BOWL, 0, 32, 84, 83, 706, 135, 16, 235, 1},
  {SFX_BOWL, 10, 22, 78, 77, 706, 110, 14, 160, 1},
  {SFX_LIFT_START, 0, 24, 62, 54, 706, 220, 40, 310, 1},
  {SFX_LIFT_START, 14, 130, 38, 46, 128, 220, 150, 320, 20},
  {SFX_LIFT_STOP, 0, 90, 46, 36, 128, 210, 120, 300, 10},
  {SFX_LIFT_STOP, 78, 26, 48, 36, 706, 220, 30, 360, 1},
  {SFX_LAMPLIGHTER_POLE, 0, 12, 82, 78, 706, 145, 20, 175, 1},
  {SFX_LAMPLIGHTER_POLE, 10, 38, 72, 80, 0, 65, 80, 185, 6},

  /* Dog & Gooddog: claws on stone, bark like two roof tiles struck together, crouch, bite, whine. */
  {SFX_DOG_CLAW, 0, 5, 82, 74, 0, 60, 75, 115, 1},
  {SFX_DOG_CLAW, 8, 5, 79, 71, 0, 60, 75, 95, 1},
  {SFX_DOG_BARK, 0, 11, 74, 71, 706, 200, 25, 280, 1},
  {SFX_DOG_BARK, 0, 8, 88, 80, 0, 55, 70, 185, 1},
  {SFX_DOG_BARK, 14, 12, 76, 72, 706, 190, 22, 255, 1},
  {SFX_DOG_CROUCH, 0, 65, 48, 52, 181, 260, 310, 210, 16},
  {SFX_DOG_CROUCH, 18, 48, 82, 88, 0, 55, 70, 150, 14},
  {SFX_DOG_BITE, 0, 14, 68, 52, 706, 240, 30, 360, 1},
  {SFX_DOG_BITE, 0, 16, 86, 68, 0, 65, 85, 270, 1},
  {SFX_DOG_WHINE, 0, 48, 76, 67, 256, 38, 10, 225, 6},
  {SFX_DOG_WHINE, 12, 36, 70, 64, 706, 65, 10, 120, 8},
  {SFX_DOG_END, 0, 26, 54, 42, 361, 160, 25, 280, 1},
  {SFX_DOG_END, 10, 24, 48, 38, 361, 140, 20, 230, 2},
  {SFX_DOG_END, 18, 22, 78, 62, 0, 80, 95, 210, 2},
  {SFX_GOODDOG_HOWL, 0, 85, 74, 74, 256, 26, 8, 215, 14},
  {SFX_GOODDOG_HOWL, 52, 110, 70, 69, 256, 22, 6, 195, 16},

  /* Big Dog: massive slab-and-timber dog with ore cart wheel collar. */
  {SFX_BIGDOG_STEP, 0, 28, 36, 26, 256, 155, 20, 510, 1},
  {SFX_BIGDOG_STEP, 0, 20, 66, 54, 0, 85, 100, 320, 1},
  {SFX_BIGDOG_BARK, 0, 26, 58, 52, 706, 265, 35, 520, 1},
  {SFX_BIGDOG_BARK, 0, 22, 42, 34, 256, 165, 25, 440, 1},
  {SFX_BIGDOG_BARK, 26, 28, 60, 53, 706, 245, 30, 490, 1},
  {SFX_BIGDOG_POUNCE, 0, 85, 42, 48, 181, 290, 340, 340, 22},
  {SFX_BIGDOG_POUNCE, 78, 44, 38, 24, 256, 185, 25, 530, 1},
  {SFX_BIGDOG_HURT, 0, 60, 60, 50, 181, 260, 80, 420, 4},
  {SFX_BIGDOG_HURT, 6, 44, 74, 62, 706, 180, 25, 290, 2},
  {SFX_BIGDOG_END, 0, 110, 44, 30, 256, 120, 20, 450, 8},
  {SFX_BIGDOG_END, 25, 95, 68, 52, 0, 85, 105, 330, 14},

  /* Folded slate bird: hinged wingbeat, sharp dry slate clap, dive, fold. */
  {SFX_BIRD_FLAP, 0, 22, 66, 58, 0, 75, 90, 180, 4},
  {SFX_BIRD_FLAP, 2, 12, 72, 66, 361, 110, 15, 130, 2},
  {SFX_BIRD_CLAP, 0, 6, 88, 82, 706, 230, 30, 280, 1},
  {SFX_BIRD_CLAP, 0, 6, 96, 86, 0, 55, 70, 240, 1},
  {SFX_BIRD_DIVE, 0, 62, 86, 68, 0, 55, 75, 265, 10},
  {SFX_BIRD_DIVE, 8, 52, 78, 62, 256, 40, 10, 160, 8},
  {SFX_BIRD_HURT, 0, 14, 84, 76, 706, 240, 35, 280, 1},
  {SFX_BIRD_HURT, 8, 16, 78, 70, 706, 200, 30, 220, 1},
  {SFX_BIRD_FOLD, 0, 12, 70, 62, 361, 140, 20, 230, 1},
  {SFX_BIRD_FOLD, 8, 10, 84, 74, 0, 60, 75, 145, 1},

  /* Moon: rising hum before beam (1 s), burning beam, sliding shell, hurt, break. */
  {SFX_MOON_HUM, 0, 240, 62, 69, 256, 24, 65, 250, 80},
  {SFX_MOON_HUM, 20, 220, 74, 81, 512, 16, 40, 165, 90},
  {SFX_MOON_BEAM, 0, 120, 74, 72, 256, 130, 80, 310, 6},
  {SFX_MOON_BEAM, 0, 110, 88, 82, 0, 55, 75, 235, 8},
  {SFX_MOON_SLIDE, 0, 65, 58, 52, 181, 220, 170, 210, 14},
  {SFX_MOON_SLIDE, 0, 60, 78, 70, 0, 55, 65, 175, 14},
  {SFX_MOON_HURT, 0, 36, 76, 72, 706, 190, 24, 310, 1},
  {SFX_MOON_BREAK, 0, 55, 72, 64, 706, 240, 30, 360, 1},
  {SFX_MOON_BREAK, 10, 48, 60, 48, 256, 140, 20, 310, 1},
  {SFX_MOON_BREAK, 0, 36, 86, 68, 0, 75, 95, 290, 1},

  /* Air-fish and Great Fish: stony swim, dry square stone teeth grinding, bite. */
  {SFX_FISH_SWIM, 0, 30, 68, 74, 0, 65, 80, 170, 8},
  {SFX_FISH_TEETH, 0, 26, 56, 51, 0, 44, 62, 235, 3},
  {SFX_FISH_TEETH, 4, 14, 58, 52, 361, 130, 22, 185, 1},
  {SFX_FISH_TEETH, 28, 28, 59, 53, 0, 46, 65, 225, 3},
  {SFX_FISH_TEETH, 32, 14, 61, 54, 361, 125, 20, 180, 1},
  {SFX_FISH_BITE, 0, 14, 66, 52, 706, 250, 35, 340, 1},
  {SFX_FISH_BITE, 0, 12, 84, 70, 0, 65, 80, 240, 1},
  {SFX_FISH_HURT, 0, 18, 74, 66, 706, 200, 25, 270, 1},
  {SFX_FISH_END, 0, 40, 66, 56, 0, 75, 95, 230, 4},
  {SFX_BIGFISH_RISE, 0, 220, 34, 42, 128, 280, 160, 490, 45},
  {SFX_BIGFISH_RISE, 0, 210, 60, 70, 0, 80, 95, 380, 50},
  {SFX_BIGFISH_OPEN, 0, 230, 42, 34, 181, 320, 260, 420, 50},
  {SFX_BIGFISH_OPEN, 20, 200, 62, 52, 0, 70, 85, 310, 60},
  {SFX_BIGFISH_BITE, 0, 55, 38, 22, 128, 380, 90, 560, 1},
  {SFX_BIGFISH_BITE, 0, 40, 64, 44, 706, 290, 40, 440, 1},
  {SFX_BIGFISH_HURT, 0, 150, 44, 34, 256, 110, 25, 460, 16},

  /* Stone soldier, Guard, and Verger: tilting plate march, raise, strike, salute, broom. */
  {SFX_SOLDIER_MARCH, 0, 14, 48, 42, 256, 110, 15, 230, 1},
  {SFX_SOLDIER_MARCH, 6, 12, 74, 68, 0, 65, 75, 165, 1},
  {SFX_SOLDIER_RAISE, 0, 160, 50, 56, 181, 260, 220, 225, 26},
  {SFX_SOLDIER_RAISE, 120, 32, 68, 72, 706, 150, 25, 195, 4},
  {SFX_SOLDIER_STRIKE, 0, 28, 52, 36, 256, 155, 20, 325, 1},
  {SFX_SOLDIER_STRIKE, 0, 26, 78, 60, 0, 75, 90, 240, 1},
  {SFX_SOLDIER_HURT, 0, 30, 70, 66, 706, 210, 25, 320, 1},
  {SFX_SOLDIER_SALUTE, 0, 24, 64, 64, 706, 140, 16, 240, 1},
  {SFX_SOLDIER_SALUTE, 22, 34, 71, 71, 706, 120, 14, 220, 1},
  {SFX_VERGER_SWEEP, 0, 48, 86, 76, 0, 70, 95, 165, 10},
  {SFX_VERGER_SWEEP, 24, 38, 82, 72, 0, 75, 95, 125, 8},

  /* Rocking horse: wooden rockers on stone, windup, galloping charge, end. */
  {SFX_HORSE_ROCK, 0, 24, 52, 48, 361, 130, 20, 230, 3},
  {SFX_HORSE_ROCK, 28, 22, 50, 46, 361, 120, 18, 200, 3},
  {SFX_HORSE_WINDUP, 0, 190, 48, 58, 181, 310, 260, 280, 45},
  {SFX_HORSE_WINDUP, 80, 110, 72, 80, 0, 65, 80, 195, 30},
  {SFX_HORSE_CHARGE, 0, 18, 54, 46, 361, 180, 25, 340, 1},
  {SFX_HORSE_CHARGE, 18, 18, 58, 50, 361, 180, 25, 320, 1},
  {SFX_HORSE_CHARGE, 36, 48, 76, 62, 0, 70, 90, 280, 4},
  {SFX_HORSE_HURT, 0, 24, 60, 50, 361, 210, 30, 340, 1},
  {SFX_HORSE_END, 0, 55, 52, 44, 361, 110, 18, 220, 10},

  /* Hand-tree: swaying bark, knuckles cracking (1 s), grab, hurt, wave. */
  {SFX_TREE_SWAY, 0, 110, 46, 50, 181, 260, 210, 195, 32},
  {SFX_TREE_KNUCKLE, 0, 12, 68, 62, 361, 230, 30, 290, 1},
  {SFX_TREE_KNUCKLE, 26, 12, 64, 58, 361, 220, 28, 275, 1},
  {SFX_TREE_KNUCKLE, 56, 14, 60, 54, 361, 240, 32, 305, 1},
  {SFX_TREE_KNUCKLE, 88, 16, 56, 50, 361, 250, 35, 320, 1},
  {SFX_TREE_GRAB, 0, 42, 44, 32, 361, 210, 35, 325, 2},
  {SFX_TREE_GRAB, 0, 36, 74, 58, 0, 80, 95, 230, 2},
  {SFX_TREE_HURT, 0, 34, 48, 38, 361, 200, 28, 350, 1},
  {SFX_TREE_WAVE, 0, 95, 82, 74, 0, 75, 95, 195, 24},
  {SFX_TREE_WAVE, 20, 75, 54, 58, 361, 90, 20, 145, 20},

  /* Guest: a cup set gently on a saucer behind you, unseen white stone slide. */
  {SFX_GUEST_SAUCER, 0, 20, 96, 95, 896, 130, 12, 230, 1},
  {SFX_GUEST_SAUCER, 7, 26, 87, 86, 706, 115, 10, 210, 1},
  {SFX_GUEST_SCRAPE, 0, 52, 54, 52, 181, 280, 250, 210, 8},
  {SFX_GUEST_SCRAPE, 0, 48, 76, 70, 0, 55, 65, 175, 8},
  {SFX_GUEST_REACH, 0, 38, 82, 74, 0, 55, 70, 175, 10},

  /* Porridge: thick warm blubber, boiling draw-up, wet heavy splash, crust. */
  {SFX_PORRIDGE_BLUB, 0, 22, 52, 70, 256, 45, 8, 260, 2},
  {SFX_PORRIDGE_BLUB, 6, 16, 68, 56, 0, 65, 80, 150, 2},
  {SFX_PORRIDGE_SWELL, 0, 140, 46, 56, 256, 80, 110, 270, 40},
  {SFX_PORRIDGE_SWELL, 30, 22, 54, 72, 256, 40, 8, 210, 2},
  {SFX_PORRIDGE_SWELL, 74, 24, 58, 76, 256, 45, 8, 230, 2},
  {SFX_PORRIDGE_SPLASH, 0, 38, 62, 42, 0, 95, 115, 360, 2},
  {SFX_PORRIDGE_SPLASH, 0, 30, 48, 32, 256, 120, 20, 310, 1},
  {SFX_PORRIDGE_CRUST, 0, 70, 84, 70, 0, 60, 85, 220, 10},
  {SFX_PORRIDGE_CRUST, 14, 48, 64, 56, 361, 95, 15, 175, 8},

  /* Gown: long empty sleeves brushing, arms wide, embrace, rocking hum, fall. */
  {SFX_GOWN_CLOTH, 0, 58, 76, 66, 0, 70, 90, 175, 16},
  {SFX_GOWN_OPEN, 0, 150, 70, 82, 0, 60, 80, 240, 45},
  {SFX_GOWN_OPEN, 12, 140, 57, 60, 256, 22, 10, 170, 42},
  {SFX_GOWN_GRAB, 0, 44, 64, 48, 0, 85, 100, 310, 4},
  {SFX_GOWN_GRAB, 0, 38, 46, 36, 256, 95, 20, 260, 3},
  {SFX_GOWN_HUM, 0, 170, 60, 60, 256, 16, 4, 175, 36},
  {SFX_GOWN_HUM, 90, 170, 57, 57, 256, 14, 4, 160, 38},
  {SFX_GOWN_FALL, 0, 65, 68, 52, 0, 80, 105, 210, 12},

  /* Answerer & Precentor: stiff indigo robe whisper, mute gasp, slate crack, halo break. */
  {SFX_ORDER_DRIFT, 0, 64, 72, 64, 0, 65, 85, 170, 18},
  {SFX_ORDER_MUTE, 0, 55, 64, 52, 0, 50, 75, 240, 6},
  {SFX_ORDER_MUTE, 0, 48, 60, 51, 256, 36, 8, 220, 4},
  {SFX_ORDER_HURT, 0, 28, 78, 68, 706, 210, 30, 310, 1},
  {SFX_ORDER_HURT, 0, 22, 88, 74, 0, 65, 85, 230, 1},
  {SFX_ORDER_FALL, 0, 80, 66, 48, 0, 80, 105, 250, 14},
  {SFX_PRECENTOR_SLATE, 0, 65, 82, 74, 706, 250, 30, 460, 1},
  {SFX_PRECENTOR_SLATE, 8, 55, 92, 84, 896, 170, 15, 350, 1},
  {SFX_PRECENTOR_SLATE, 0, 34, 96, 76, 0, 70, 90, 360, 1},

  /* Sun: crystal eye opening, spikes out, heavy rolling, hurt bell, setting to sleep. */
  {SFX_SUN_OPEN, 0, 180, 65, 65, 256, 35, 14, 380, 40},
  {SFX_SUN_OPEN, 16, 170, 72, 72, 512, 24, 8, 310, 45},
  {SFX_SUN_OPEN, 32, 160, 77, 77, 896, 80, 10, 250, 24},
  {SFX_SUN_SPIKES, 0, 45, 84, 94, 896, 160, 18, 390, 2},
  {SFX_SUN_SPIKES, 10, 45, 78, 88, 896, 150, 16, 340, 2},
  {SFX_SUN_ROLL, 0, 130, 40, 38, 128, 240, 180, 460, 22},
  {SFX_SUN_ROLL, 0, 120, 76, 72, 896, 95, 25, 250, 24},
  {SFX_SUN_HURT, 0, 120, 77, 75, 896, 180, 16, 430, 1},
  {SFX_SUN_HURT, 0, 95, 65, 63, 706, 200, 24, 380, 1},
  {SFX_SUN_SET, 0, 240, 69, 65, 256, 30, 6, 360, 40},
  {SFX_SUN_SET, 24, 230, 60, 53, 256, 24, 6, 330, 48},

  /* Mother: pale stone footfall, crystal hair folds, closing hands, broken hum, kneel. */
  {SFX_MOTHER_STEP, 0, 36, 38, 29, 256, 110, 18, 490, 3},
  {SFX_MOTHER_STEP, 0, 26, 64, 54, 0, 85, 100, 280, 4},
  {SFX_MOTHER_CLOTH, 0, 75, 78, 70, 0, 65, 85, 260, 20},
  {SFX_MOTHER_CLOTH, 10, 65, 92, 88, 896, 55, 8, 155, 14},
  {SFX_MOTHER_REACH, 0, 220, 60, 60, 256, 22, 8, 360, 65},
  {SFX_MOTHER_REACH, 20, 200, 64, 64, 256, 18, 6, 300, 70},
  {SFX_MOTHER_REACH, 0, 180, 68, 60, 0, 65, 85, 240, 60},
  /* Mother hums the lullaby and stops early, forgetting what follows WAKE. */
  {SFX_MOTHER_HUM, 0, 120, 72, 72, 256, 16, 4, 320, 28},
  {SFX_MOTHER_HUM, 95, 110, 67, 67, 256, 16, 4, 300, 26},
  {SFX_MOTHER_HUM, 185, 130, 64, 64, 256, 14, 4, 270, 28},
  {SFX_MOTHER_KNEEL, 0, 110, 46, 36, 256, 75, 14, 410, 16},
  {SFX_MOTHER_KNEEL, 16, 95, 70, 58, 0, 80, 100, 270, 20},

  /* Interface touches. */
  {SFX_MENU_MOVE, 0, 12, 72, 72, 768, 60, 6, 140, 1},
  {SFX_MENU_PICK, 0, 46, 67, 67, 768, 85, 6, 190, 1},
  {SFX_MENU_PICK, 12, 68, 72, 72, 768, 85, 6, 190, 1},
  {SFX_MENU_BACK, 0, 42, 67, 67, 768, 75, 6, 175, 1},
  {SFX_MENU_BACK, 12, 56, 60, 60, 768, 75, 6, 170, 1},

  /* Storm thunder: near overhead crack, mid break, far roll over the town (2.5 to 4.0 s). */
  {SFX_THUNDER_NEAR, 0, 32, 92, 62, 0, 85, 115, 420, 1},
  {SFX_THUNDER_NEAR, 8, 95, 68, 42, 0, 95, 120, 360, 3},
  {SFX_THUNDER_NEAR, 0, 180, 40, 22, 128, 390, 120, 410, 4},
  {SFX_THUNDER_NEAR, 65, 640, 46, 26, 0, 90, 115, 290, 45},
  {SFX_THUNDER_NEAR, 160, 590, 34, 20, 128, 220, 65, 235, 90},

  {SFX_THUNDER_MID, 0, 65, 76, 52, 0, 90, 115, 285, 8},
  {SFX_THUNDER_MID, 20, 260, 42, 24, 128, 310, 90, 325, 22},
  {SFX_THUNDER_MID, 95, 720, 44, 24, 0, 85, 110, 260, 85},
  {SFX_THUNDER_MID, 240, 610, 32, 19, 128, 180, 55, 210, 130},

  {SFX_THUNDER_FAR, 0, 380, 46, 30, 0, 80, 105, 220, 95},
  {SFX_THUNDER_FAR, 140, 860, 34, 20, 0, 85, 110, 245, 210},
  {SFX_THUNDER_FAR, 180, 740, 28, 18, 128, 160, 45, 190, 220},

  /* Book page turned: crisp dry leaf flick, soft parchment settle, subtle brass ring. */
  {SFX_PAGE_TURN, 0, 22, 98, 84, 0, 50, 75, 210, 3},
  {SFX_PAGE_TURN, 12, 36, 86, 72, 0, 65, 95, 160, 8},
  {SFX_PAGE_TURN, 4, 10, 78, 76, 706, 85, 14, 70, 1},

  /* Shaft rope tearing: individual taut hemp strands parting, then main snap + rising wind. */
  {SFX_ROPE_STRAND, 0, 36, 48, 62, 181, 310, 360, 240, 18},
  {SFX_ROPE_STRAND, 30, 18, 86, 66, 0, 55, 80, 430, 1},
  {SFX_ROPE_STRAND, 30, 26, 64, 44, 361, 240, 25, 380, 1},
  {SFX_ROPE_STRAND, 42, 42, 76, 58, 0, 65, 85, 210, 4},

  {SFX_ROPE_SNAP, 0, 26, 90, 58, 0, 65, 95, 520, 1},
  {SFX_ROPE_SNAP, 0, 36, 62, 38, 361, 280, 35, 480, 1},
  {SFX_ROPE_SNAP, 10, 48, 82, 68, 706, 260, 40, 380, 1},
  {SFX_ROPE_SNAP, 24, 460, 56, 82, 0, 60, 85, 340, 180},
  {SFX_ROPE_SNAP, 36, 440, 44, 62, 256, 55, 95, 240, 210},

  /* Crystal settling into the lantern: crisp glass seat click + warm C-major crystal bloom. */
  {SFX_CRYSTAL_SETTLE, 0, 16, 94, 91, 896, 130, 14, 240, 1},
  {SFX_CRYSTAL_SETTLE, 8, 220, 72, 72, 256, 24, 4, 245, 12},
  {SFX_CRYSTAL_SETTLE, 18, 250, 79, 79, 256, 18, 4, 200, 18},
  {SFX_CRYSTAL_SETTLE, 30, 240, 84, 84, 512, 12, 3, 140, 24},

  /* Distant morning birds outdoors: two distinct pure dawn calls spaced far apart. */
  {SFX_MORNING_BIRD, 0, 26, 92, 97, 256, 12, 4, 155, 4},
  {SFX_MORNING_BIRD, 34, 22, 95, 91, 256, 10, 3, 135, 4},
  {SFX_MORNING_BIRD, 64, 34, 97, 94, 256, 10, 2, 145, 5},

  {SFX_MORNING_BIRD_2, 0, 32, 98, 93, 256, 10, 3, 145, 6},
  {SFX_MORNING_BIRD_2, 44, 26, 93, 89, 256, 8, 2, 130, 5},
  {SFX_MORNING_BIRD_2, 82, 18, 96, 98, 256, 10, 3, 115, 3},

  /* Empty breath: short dry hollow exhale puff with a falling wooden-pipe sigh. */
  {SFX_BREATH_EMPTY, 0, 42, 74, 58, 0, 48, 72, 240, 4},
  {SFX_BREATH_EMPTY, 4, 34, 62, 54, 256, 22, 6, 155, 5},
  {SFX_BREATH_EMPTY, 16, 36, 66, 52, 0, 55, 80, 165, 8},

  /* Map page chalk: short crisp dry limestone scratch across slate (~180 ms). */
  {SFX_MAP_CHALK, 0, 16, 102, 96, 0, 34, 48, 235, 2},
  {SFX_MAP_CHALK, 3, 14, 91, 88, 706, 75, 12, 95, 2},
  {SFX_MAP_CHALK, 20, 22, 99, 92, 0, 38, 52, 215, 3},
  {SFX_MAP_CHALK, 24, 16, 87, 84, 706, 65, 10, 80, 2},

  /* Painted door knock: dry patient knuckles on thin hollow wood behind wallpaper. */
  {SFX_DOOR_KNOCK, 0, 15, 67, 58, 361, 135, 16, 275, 1},
  {SFX_DOOR_KNOCK, 0, 9, 85, 76, 0, 48, 62, 225, 1},
  {SFX_DOOR_KNOCK, 3, 18, 92, 82, 0, 58, 78, 125, 3},

  /* Real sign not yet met: two brief falling glass glints and a crystal-dust sigh. */
  {SFX_SIGN_ALMOST, 0, 26, 86, 86, 706, 72, 10, 185, 1},
  {SFX_SIGN_ALMOST, 14, 34, 81, 81, 706, 62, 8, 155, 2},
  {SFX_SIGN_ALMOST, 24, 42, 88, 76, 0, 42, 65, 125, 6},

  /* Dream mural chosen in bed list: familiar pick chime followed by a small wrong note. */
  {SFX_DREAM_CHOOSE, 0, 44, 67, 67, 768, 80, 6, 195, 1},
  {SFX_DREAM_CHOOSE, 14, 95, 73, 73, 768, 92, 10, 200, 1},
  {SFX_DREAM_CHOOSE, 22, 120, 61, 59, 256, 26, 8, 125, 18},

  /* Rooms heard through a shut wooden turning door: dull, muted, unmistakable near the leaf. */
  {SFX_BEHIND_KITCHEN, 0, 26, 44, 56, 256, 18, 4, 210, 4},
  {SFX_BEHIND_KITCHEN, 22, 22, 47, 54, 256, 14, 3, 155, 4},
  {SFX_BEHIND_DINING, 0, 18, 76, 75, 706, 48, 6, 165, 2},
  {SFX_BEHIND_DINING, 8, 22, 70, 69, 706, 42, 5, 145, 2},
  {SFX_BEHIND_PLAY, 0, 28, 42, 38, 361, 75, 12, 210, 5},
  {SFX_BEHIND_PLAY, 30, 24, 40, 36, 361, 65, 10, 180, 5},

  /* Stair candle catching flame after a clock stroke: crisp spark-catch and soft warm puff. */
  {SFX_CANDLE_LIGHT, 0, 10, 96, 86, 0, 36, 52, 240, 1},
  {SFX_CANDLE_LIGHT, 6, 42, 72, 62, 0, 58, 78, 220, 8},
  {SFX_CANDLE_LIGHT, 10, 34, 64, 60, 256, 18, 5, 120, 8},

  /* Knock at the sky: colossal hollow knuckle rap shaking the roof beams from outside. */
  {SFX_SKY_KNOCK, 0, 18, 54, 42, 361, 210, 28, 460, 1},
  {SFX_SKY_KNOCK, 0, 72, 31, 23, 128, 320, 70, 540, 1},
  {SFX_SKY_KNOCK, 2, 28, 72, 52, 0, 62, 85, 360, 1},
  {SFX_SKY_KNOCK, 18, 62, 46, 36, 0, 75, 95, 220, 8},

  /* Great eye filling the round window: heavy cloth shifting, wood giving under weight, held breath. */
  {SFX_EYE_LOOKS, 0, 115, 72, 62, 0, 60, 82, 240, 32},
  {SFX_EYE_LOOKS, 24, 155, 44, 39, 181, 290, 230, 235, 36},
  {SFX_EYE_LOOKS, 54, 130, 41, 38, 181, 260, 210, 185, 30},
  {SFX_EYE_LOOKS, 76, 185, 62, 65, 0, 36, 52, 195, 68},
  {SFX_EYE_LOOKS, 88, 210, 36, 35, 256, 22, 6, 235, 76},

  /* Ambient room events. */
  {AMB_RAIN_DROP, 0, 10, 88, 98, 256, 12, 0, 115, 1},
  {AMB_THUNDER, 0, 680, 34, 22, 0, 75, 95, 175, 160},
  {AMB_THUNDER, 40, 520, 28, 20, 128, 140, 60, 130, 180},
  {AMB_TIMBER_CREAK, 0, 125, 48, 52, 181, 360, 280, 115, 38},
  {AMB_TIMBER_CREAK, 48, 80, 53, 49, 181, 320, 240, 90, 24},
  {AMB_MINE_DRIP, 0, 14, 82, 95, 256, 10, 0, 150, 1},
  /* Shaft drop: tiny drip leaves the rim, then lands 2.2 s later far below. */
  {AMB_SHAFT_DROP, 0, 10, 90, 98, 256, 8, 0, 85, 1},
  {AMB_SHAFT_DROP, 550, 24, 70, 84, 256, 18, 2, 180, 1},
  {AMB_SHAFT_DROP, 554, 40, 64, 54, 0, 65, 85, 115, 4},
  {AMB_HALL_STONE, 0, 90, 44, 42, 181, 240, 180, 85, 28},
  {AMB_SEA_SWELL, 0, 760, 44, 38, 0, 60, 75, 135, 320},
  {AMB_WOOD_CLAP, 0, 6, 90, 84, 0, 55, 70, 145, 1},
  {AMB_WOOD_CLAP, 26, 6, 88, 82, 0, 55, 70, 115, 1},
  {AMB_WOOD_RUSTLE, 0, 360, 76, 68, 0, 70, 90, 105, 140},
  {AMB_HOUSE_CREAK, 0, 95, 52, 48, 181, 310, 250, 105, 28},
  {AMB_HOUSE_TICK, 0, 6, 91, 90, 361, 220, 80, 95, 1},
  {AMB_HOUSE_TICK, 195, 6, 89, 88, 361, 210, 80, 90, 1},
  {AMB_SMALL_DRIP, 0, 12, 84, 94, 256, 10, 0, 110, 1},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

/* Active effect part state. */
struct Run {
  struct Part* part;                 /* 0 when free */
  int age;
  int loud;                          /* 0..255 */
  int shift;                         /* pitch variation in 1/256 semitones */
  struct Tone tone;
  struct Pole band;
};

/* Acoustic properties and steady ambient noise of each room. */
struct RoomKind {
  int delay[4];                      /* half-rate FDN delay lengths (< 2048) */
  int gain;                          /* feedback Q15 */
  int damp;                          /* one-pole lowpass damping Q15 */
  int wet;                           /* echo return level Q12 */
  int bed;                           /* BED_* steady noise type */
  int bed_hz;                        /* center frequency of bed noise */
  int bed_level;                     /* steady bed amplitude (0..4096) */
};
#define BED_NONE 0
#define BED_RAIN 1                   /* steady outside night rain */
#define BED_CAVERN 2                 /* low quiet subterranean rock air */
#define BED_SHAFT 3                  /* deep hollow vertical shaft updraft */
#define BED_SEA 4                    /* slow stone-water swell */
#define BED_WOOD 5                   /* quiet damped forest air */
#define BED_BREATH 6                 /* slow intimate breathing in the small place */
#define BED_MORNING 7                /* light outdoor morning breeze */

static struct RoomKind rooms[ROOM_COUNT] = {
  /* 0 ROOM_RAIN */        {{389, 521, 673, 839},   20200, 14500, 2500, BED_RAIN,   1350, 52},
  /* 1 ROOM_SMALL */       {{181, 251, 331, 419},   18500, 10500, 2200, BED_NONE,      0,  0},
  /* 2 ROOM_MINE */        {{677, 887, 1151, 1453}, 25600, 14000, 3700, BED_CAVERN,  280, 26},
  /* 3 ROOM_SHAFT */       {{1237,1543,1801, 2027}, 30100, 17500, 4900, BED_SHAFT,   230, 38},
  /* 4 ROOM_HALL */        {{991, 1277,1559, 1877}, 28200, 19000, 4400, BED_CAVERN,  240, 18},
  /* 5 ROOM_CHOIR */       {{1297,1583,1847, 2039}, 30300, 20500, 5000, BED_NONE,      0,  0},
  /* 6 ROOM_SEA_CAVE */    {{1061,1361,1657, 1973}, 28600, 18500, 4500, BED_SEA,     340, 42},
  /* 7 ROOM_WOOD */        {{853, 1103,1381, 1699}, 25800, 13000, 3900, BED_WOOD,    440, 28},
  /* 8 ROOM_HOUSE */       {{163, 229, 307, 383},   15400,  7800, 1750, BED_NONE,      0,  0},
  /* 9 ROOM_SMALL_PLACE */ {{131, 179, 239, 293},   16800,  9800, 1900, BED_BREATH,  320, 24},
  /* 10 ROOM_MORNING */    {{367, 499, 641, 809},   18200, 15500, 2300, BED_MORNING, 540, 20},
  /* 11 ROOM_SILENT */     {{131, 179, 239, 293},   14000,  9000, 1400, BED_NONE,      0,  0},
  /* 12 ROOM_DREAM */      {{1367,1667,1933, 2039}, 31000, 16500, 5400, BED_BREATH,  210, 16}
};

/* Periodic random ambient events belonging to each room. */
struct RoomEvent {
  int room;
  int sound;
  int least;
  int most;
  int loud;
};
static struct RoomEvent room_events[] = {
  {ROOM_RAIN, AMB_RAIN_DROP, 1400, 3600, 105},
  {ROOM_RAIN, AMB_THUNDER, 7000, 16000, 145},
  {ROOM_SMALL, AMB_HOUSE_TICK, 2600, 5200, 75},
  {ROOM_MINE, AMB_MINE_DRIP, 1800, 4600, 120},
  {ROOM_MINE, AMB_TIMBER_CREAK, 4200, 10500, 125},
  {ROOM_SHAFT, AMB_SHAFT_DROP, 2600, 5800, 135},
  {ROOM_HALL, AMB_HALL_STONE, 5500, 13000, 105},
  {ROOM_SEA_CAVE, AMB_MINE_DRIP, 1800, 4400, 115},
  {ROOM_SEA_CAVE, AMB_SEA_SWELL, 5500, 12500, 135},
  {ROOM_WOOD, AMB_WOOD_CLAP, 4200, 9800, 105},
  {ROOM_WOOD, AMB_WOOD_RUSTLE, 3800, 9200, 120},
  {ROOM_HOUSE, AMB_HOUSE_CREAK, 4400, 10500, 110},
  {ROOM_HOUSE, AMB_HOUSE_TICK, 3000, 6400, 85},
  {ROOM_SMALL_PLACE, AMB_SMALL_DRIP, 6500, 16000, 75},
  {ROOM_MORNING, SFX_MORNING_BIRD, 950, 2300, 95},
  {ROOM_MORNING, SFX_MORNING_BIRD_2, 1350, 3100, 82},
  {-1, 0, 0, 0, 0}
};
#define ROOM_EVENTS 18

/* Precomputed wavetables and half-rate phase-step table (octave from MIDI 96). */
static int sine[WAVE_SIZE];
static int wave_harmonium[WAVE_SIZE];
static int wave_choir[WAVE_SIZE];
static int wave_organ[WAVE_SIZE];
static int wave_saw_bow[WAVE_SIZE];
static int wave_flute[WAVE_SIZE];
static int wave_piano[WAVE_SIZE];
static int pitch_table[49];

static struct Voice voices[NOTES];
static struct Cue cues[CUES];
static struct Run runs[RUNS];

/* Continuous hum state. */
static struct Tone hum_tone[HUM_COUNT][2];
static struct Pole hum_band[HUM_COUNT];
static int hum_near[HUM_COUNT];
static int hum_level[HUM_COUNT];
static int hum_last_hz[HUM_COUNT];
static int hum_last_bw[HUM_COUNT];

/* Room reverb and ambience state. */
static struct Room room;
static int room_kind = -1;
static int room_wet;
static int event_at[ROOM_EVENTS];
static struct Tone bed_tone;
static struct Pole bed_band;
static int bed_level;
static int bed_last_hz;
static int bed_last_bw;
static int ambience = AMBIENCE_BED | AMBIENCE_EVENTS;

static struct MusicFile* music;

/* Playback cursor for a single music track. */
struct Cursor {
  struct Note* next;
  int left;
  int now;
  int done;
};

/* Playback cursor for an immediate musical moment. */
struct MomentCursor {
  struct MomentScore* score;
  struct Note* next;
  int left;
  int now;
  int arg;
};

static struct Piece* piece;
static int piece_id;
static struct Cursor cursor[TRACKS];
static int layer_goal[TRACKS];
static int layer_gain[TRACKS];
static int layer_step;
static int wanted = -1;
static int now;
static int wait;
static int after;

static struct MomentCursor moment_long;
static struct MomentCursor moment_short;

/* Slow-time state (0..255 goal slewed into 0..4096 current). */
static int slow_goal;
static int slow_cur;
static int slow_lp;                  /* 1-pole lowpass state for dulling world bus */
static int dream_lp;                 /* 1-pole lowpass state for wall-muffled dream music */
static int dream_hush;               /* blocks of quiet beside the bed after waking from a dream */
static int clock_acc;                /* fractional music clock during slow-time */

static int music_gain;
static int effect_gain;
static int duck = 4096;              /* background music ducking during long moments */
static int press = 4096;             /* soft peak limiter gain (Q12) */
static int seed = 777;
static unsigned chance = 20261226;
static int last_half;
static int tick;

/* Half-rate phase step for pitch in 1/256 MIDI semitones. */
static int pitch_step(int p){
  p = s_clamp(p, 0, 127 * 256);
  int octave = p / 3072;
  int in = p - octave * 3072;
  int i = in >> 6;
  int v = pitch_table[i] + ((pitch_table[i + 1] - pitch_table[i]) >> 6) * (in & 63);
  return octave > 8 ? v << (octave - 8) : v >> (8 - octave);
}

/* Uniform integer in 0..n-1. */
static int pick(int n){ return (int)((s_rand(&chance) >> 8) % (unsigned)n); }

/* Scale a wavetable so its peak matches target amplitude (~32000). */
static void normalize_wave(int* w, int peak_target){
  int top = 1;
  for (int i = 0; i < WAVE_SIZE; i++){
    int v = s_abs(w[i]);
    if (v > top) top = v;
  }
  for (int i = 0; i < WAVE_SIZE; i++) w[i] = w[i] * peak_target / top;
}

/* Build all seven deterministic DELVE 2 wavetables from mix_sin(). */
static void init_waves(void){
  for (int i = 0; i < WAVE_SIZE; i++){
    int s1 = s_clamp(mix_sin(i * 4) >> 1, -32767, 32767);
    int s2 = s_clamp(mix_sin((i * 8) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s3 = s_clamp(mix_sin((i * 12) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s4 = s_clamp(mix_sin((i * 16) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s5 = s_clamp(mix_sin((i * 20) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s6 = s_clamp(mix_sin((i * 24) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    sine[i] = s1;
    /* Harmonium: warm wooden bellows reed with strong 1st, 2nd, 3rd, and 5th. */
    wave_harmonium[i] = s1 + (s2 * 30) / 100 + (s3 * 36) / 100 + (s4 * 12) / 100 + (s5 * 14) / 100;
    /* Choir: closed-mouth hollow vocal ("oo/mm"), mellow 2nd and 3rd, dark top. */
    wave_choir[i] = s1 + (s2 * 38) / 100 + (s3 * 16) / 100 + (s4 * 4) / 100;
    /* Organ pipe: deep stone principal pipe felt in the chest. */
    wave_organ[i] = s1 + (s2 * 52) / 100 + (s3 * 28) / 100 + (s4 * 18) / 100 + (s5 * 7) / 100 + (s6 * 5) / 100;
    /* Bowed saw / solo string: singing warm sawtooth with soft upper rolloff. */
    wave_saw_bow[i] = s1 + (s2 * 44) / 100 + (s3 * 26) / 100 + (s4 * 14) / 100 + (s5 * 8) / 100 + (s6 * 3) / 100;
    /* Wooden flute: pure hollow core with gentle 2nd and woody 3rd. */
    wave_flute[i] = s1 + (s2 * 22) / 100 + (s3 * 12) / 100 + (s4 * 3) / 100;
    /* Upright piano next door: woody felt hammer with warm 2nd, 3rd, and 5th partials. */
    wave_piano[i] = s1 + (s2 * 58) / 100 + (s3 * 36) / 100 + (s4 * 18) / 100 + (s5 * 14) / 100 + (s6 * 6) / 100;
  }
  normalize_wave(wave_harmonium, 32000);
  normalize_wave(wave_choir, 32000);
  normalize_wave(wave_organ, 32000);
  normalize_wave(wave_saw_bow, 32000);
  normalize_wave(wave_flute, 32000);
  normalize_wave(wave_piano, 32000);
}

int synth_init(void){
  int bytes = 0;
  mix_init_trig();
  music = (struct MusicFile*)plat_map_file("/delve2/data/music.dat", &bytes);
  if (!music || music->magic != MUSIC_MAGIC) return -1;
  init_waves();
  /* MIDI 96 (C7 = 2093.005 Hz) at 12.5 kHz, stepping by 1/48 octave. */
  int v = 719150878;
  for (int i = 0; i < 49; i++){
    pitch_table[i] = v;
    v += MIX_MULH(v, 62471733);
  }
  for (int i = 0; i < CUES; i++) cues[i].wait = -1;
  synth_room(ROOM_MINE);
  synth_levels(6, 6);
  return 0;
}

void synth_levels(int m, int effects){
  static int percent[9] = {0, 8, 18, 32, 50, 74, 100, 122, 142};
  m = s_clamp(m, 0, 8);
  effects = s_clamp(effects, 0, 8);
  music_gain = percent[m] * 11200 / 100;
  effect_gain = percent[effects] * 14500 / 100;
}

/* ---- Scale and key helpers --------------------------------------------- */

/* Resolve (root, minor) for piece `p` and layer mask `layers`. */
static void key_params(int p, int layers, int* root, int* is_minor){
  if (p > 0 && p < PIECES){
    *root = piece_root[p];
    *is_minor = piece_minor[p];
    /* In the Wood, layer 4 (the sun stands) turns F minor into F major. */
    if (p == MUSIC_WOOD && (layers & 16)) *is_minor = 0;
  } else {
    int rk = s_clamp(room_kind < 0 ? ROOM_MINE : room_kind, 0, ROOM_COUNT - 1);
    *root = room_root[rk];
    *is_minor = room_minor[rk];
  }
  /* Dreams sit a whole tone lower so strokes stay in key with the lowered music. */
  if (room_kind == ROOM_DREAM) *root -= 2;
}

int synth_key_for(int p, int layers, int stroke){
  int root = 60;
  int is_minor = 0;
  key_params(p, layers, &root, &is_minor);
  if (stroke == STROKE_D) return root;
  if (stroke == STROKE_L) return root + (is_minor ? 3 : 4);
  if (stroke == STROKE_R) return root + 7;
  if (stroke == STROKE_U) return root + 12;
  if (stroke == STROKE_SIX) return root + (is_minor ? 8 : 9);
  return root;
}

int synth_key(int stroke){
  int mask = 0;
  for (int k = 0; k < TRACKS; k++) if (layer_goal[k] > 0) mask |= (1 << k);
  return synth_key_for(piece_id, mask, stroke);
}

/* Transpose a C-major template MIDI note (60 = C4) into the active place's
 * major or natural-minor scale so moments always harmonize with the room. */
static int transpose_to_key(int template_midi){
  static signed char major_deg[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  static signed char minor_deg[12] = {0, 1, 2, 3, 3, 5, 6, 7, 8, 8, 10, 10};
  int root = 60;
  int is_minor = 0;
  int mask = 0;
  for (int k = 0; k < TRACKS; k++) if (layer_goal[k] > 0) mask |= (1 << k);
  key_params(piece_id, mask, &root, &is_minor);
  int rel = template_midi - 60;
  int oct = 0;
  while (rel < 0){ rel += 12; oct -= 12; }
  while (rel >= 12){ rel -= 12; oct += 12; }
  int off = is_minor ? minor_deg[rel] : major_deg[rel];
  return s_clamp(root + oct + off, 24, 108);
}

/* ---- Music, moment, and sign voices ------------------------------------ */

/* High-register FM brightness rolloff so sidebands stay under Nyquist (6.25 kHz). */
static int brightness(struct Sound* s, int pitch){
  int over = pitch / 256 - s->top;
  if (over <= 0) return 4096;
  if (over >= 36) return 512;
  return 4096 * 12 / (12 + over * 2);
}

/* Wavetable pointer for an instrument, or 0 for two-operator FM. */
static int* wave_for(struct Sound* s){
  if (s->wave_id == WAVE_HARMONIUM) return wave_harmonium;
  if (s->wave_id == WAVE_CHOIR) return wave_choir;
  if (s->wave_id == WAVE_ORGAN) return wave_organ;
  if (s->wave_id == WAVE_SAW_BOW) return wave_saw_bow;
  if (s->wave_id == WAVE_FLUTE) return wave_flute;
  if (s->wave_id == WAVE_PIANO) return wave_piano;
  return 0;
}

/* Allocate a voice (preferring free, then quietest released) and start a note. */
static struct Voice* strike(struct Sound* s, int pitch, int loud, int time, int bend, int layer, int clear){
  struct Voice* v = &voices[0];
  for (int i = 0; i < NOTES; i++){
    if (!voices[i].sound){
      v = &voices[i];
      break;
    }
    if (voices[i].left <= 0 && (v->left > 0 || voices[i].level < v->level)) v = &voices[i];
  }
  v->sound = s;
  v->wave = wave_for(s);
  v->pitch = pitch;
  v->target = pitch + bend;
  v->bend = 0;
  v->bending = 0;
  if (bend && time > 0){
    v->bend = bend / time;
    v->bending = time;
  }
  v->left = time;
  v->rising = s->attack;
  v->level = 0;
  v->loud = (s->level * loud / 255) << 16;
  v->bright = brightness(s, pitch);
  v->layer = layer;
  v->clear = clear;
  v->age = 0;
  v->tone.level = 0;
  v->tone.phase = 0;
  v->tone.mphase = 0;
  v->tone.step = pitch_step(pitch);
  v->tone.mstep = s_mul16(v->tone.step, s->ratio << 8);
  v->tone.depth = ((s->index0 * INDEX_ONE / 100 * (128 + (loud >> 1))) >> 8) * v->bright >> 12;
  return v;
}

/* Start an instrument note with optional twin detuning. */
static void start_inst(int inst, int pitch, int loud, int time, int bend, int layer, int clear){
  if (inst < 0 || inst >= INST_COUNT || loud <= 0) return;
  struct Sound* s = &sounds[inst];
  if (s->twin){
    strike(s, pitch - s->twin, loud, time, bend, layer, clear);
    strike(s, pitch + s->twin, loud, time, bend, layer, clear);
  } else strike(s, pitch, loud, time, bend, layer, clear);
}

/* Schedule a delayed note for a spoken sign or multi-note deep call. */
static void queue_cue(int wait_blocks, int inst, int pitch, int loud, int time, int bend, int clear){
  if (wait_blocks <= 0){
    start_inst(inst, pitch, loud, time, bend, -2, clear);
    return;
  }
  for (int i = 0; i < CUES; i++){
    if (cues[i].wait < 0){
      cues[i].wait = wait_blocks;
      cues[i].inst = inst;
      cues[i].pitch = pitch;
      cues[i].loud = loud;
      cues[i].time = time;
      cues[i].bend = bend;
      cues[i].layer = -2;
      cues[i].clear = clear;
      return;
    }
  }
}

/* Advance delayed cues and fire any whose wait counter reaches zero. */
static void step_cues(void){
  for (int i = 0; i < CUES; i++){
    if (cues[i].wait < 0) continue;
    if (--cues[i].wait <= 0){
      start_inst(cues[i].inst, cues[i].pitch, cues[i].loud, cues[i].time,
                 cues[i].bend, cues[i].layer, cues[i].clear);
      cues[i].wait = -1;
    }
  }
}

/* Render all active voices into music_out (layers >= 0), moment_out (layer -1),
 * and clear_out (clear == 1, unaffected by slow-time pitch drop or dulling).
 * Returns bitmask: bit 0 = music used, bit 1 = moment used, bit 2 = clear used. */
static int render_voices(int* music_out, int* moment_out, int* clear_out){
  int used = 0;
  int slow_drop = (slow_cur * 3072) >> 12;          /* up to 12 semitones down */
  int slow_dull = 4096 - ((slow_cur * 3072) >> 12); /* FM brightness down to 25% */
  for (int i = 0; i < NOTES; i++){
    struct Voice* v = &voices[i];
    struct Sound* s = v->sound;
    if (!s) continue;
    if (v->rising > 0){
      v->level += (UNIT28 - v->level) / v->rising;
      v->rising--;
    } else if (v->left > 0) v->level -= MIX_MULH(v->level - s->sustain, s->decay);
    if (v->left > 0) v->left--;
    else {
      v->rising = 0;
      int rel = (room_kind == ROOM_SILENT && v->layer >= 0) ? HALF_IN(120) : s->release;
      v->level -= MIX_MULH(v->level, rel);
    }
    if (v->level < UNIT28 / 700 && !v->rising){
      v->sound = 0;
      continue;
    }
    int goal = MIX_MULH(v->level, v->loud);
    if (v->layer >= 0) goal = (goal >> 12) * layer_gain[v->layer];
    if (goal < NOTE_QUIET && !v->rising && (v->left <= 0 || !s->sustain || (v->layer >= 0 && !layer_gain[v->layer]))){
      v->sound = 0;
      continue;
    }
    int moved = 0;
    if (v->bending > 0){
      v->pitch += v->bend;
      if (--v->bending == 0) v->pitch = v->target;
      moved = 1;
    }
    int p = v->pitch;
    if (s->wobble && v->age > 30){
      int ramp = s_min(v->age - 30, 80);
      int depth = s->wobble * ramp / 80;
      p += (mix_sin(v->age * 82) * depth) >> 16;
      moved = 1;
    }
    if (!v->clear && slow_drop > 0){
      p -= slow_drop;
      moved = 1;
    }
    if (room_kind == ROOM_DREAM && v->layer >= 0){
      /* Lower dream music by a whole tone with a faint slow memory drift. */
      p -= 512 + (mix_sin((tick * 2) & MIX_ANGLE_MASK) >> 12);
      moved = 1;
    }
    v->age++;
    if (moved){
      v->tone.step = pitch_step(p);
      v->tone.mstep = s_mul16(v->tone.step, s->ratio << 8);
    }
    int target_depth = s->index1 * INDEX_ONE / 100 * v->bright >> 12;
    if (!v->clear && slow_cur > 0) target_depth = (target_depth * slow_dull) >> 12;
    if (room_kind == ROOM_DREAM && v->layer >= 0) target_depth = (target_depth * 2600) >> 12;
    v->tone.depth -= MIX_MULH(v->tone.depth - target_depth, s->dull);
    v->tone.slope = (goal - v->tone.level) / HALF_BLOCK;
    int* dst;
    if (v->clear){ dst = clear_out; used |= 4; }
    else if (v->layer >= 0){ dst = music_out; used |= 1; }
    else { dst = moment_out; used |= 2; }
    if (v->wave) mix_wave(dst, HALF_BLOCK, &v->tone, v->wave);
    else mix_tone(dst, HALF_BLOCK, &v->tone, sine);
  }
  return used;
}

/* Trigger a score note in layer k (or -1 for a moment). */
static void play_note(struct Note* n, int k){
  int inst = n->sound;
  int base = n->pitch;
  if (n->spare & NOTE_KEY_DEG) base = transpose_to_key(base);
  if (inst < 0 || inst >= INST_COUNT) return;
  int pitch = base * 256 + ((int)n->shift - 128) * 4;
  int bend = ((int)n->bend - 128) * 256;
  int clear = (n->spare & NOTE_CLEAR) ? 1 : 0;
  start_inst(inst, pitch, n->loud, n->time, bend, k, clear);
}

/* ---- Strokes, signs, slow-time, and deep calls ------------------------- */

/* Play a single stroke immediately in `who`'s voice on the clear bus. */
static void voice_stroke_at(int delay, int who, int midi, int loud, int dur){
  int p = midi * 256;
  if (who == WHO_STAFF){
    /* Warm glass harmonica + gentle wooden mallet tap on attack. */
    queue_cue(delay, INST_STAFF, p, loud, dur, 0, 1);
    queue_cue(delay, INST_STONE_PERC, (midi - 12) * 256, loud * 38 / 100, 16, 0, 1);
  } else if (who == WHO_ORDER){
    /* Stone choirboy: clear hollow vocal tone + high ghost fifth/octave. */
    queue_cue(delay, INST_STONE_CHOIR, p, loud, dur + 20, 0, 1);
    queue_cue(delay + 2, INST_CLAPPER_BELL, (midi + 12) * 256, loud * 38 / 100, dur, 0, 1);
  } else if (who == WHO_GREAT){
    /* Great organ pipe felt in the chest: pedal octave below + principal. */
    queue_cue(delay, INST_ORGAN_PIPE, (midi - 12) * 256, loud, dur + 45, 0, 1);
    queue_cue(delay + 2, INST_ORGAN_PIPE, p, loud * 75 / 100, dur + 30, 0, 1);
  } else if (who == WHO_DEEP){
    /* The deep itself: enveloping warm humming cavern. */
    queue_cue(delay, INST_CAVE_HUM, (midi - 12) * 256, loud * 85 / 100, dur + 80, 0, 1);
    queue_cue(delay + 4, INST_CAVE_HUM, p, loud * 74 / 100, dur + 65, 0, 1);
  } else {
    /* Verger: chipped dusty stone chime that cuts clearly through stone halls. */
    queue_cue(delay, INST_DUST_BOX, p, loud, dur + 18, 0, 1);
    queue_cue(delay + 2, INST_STONE_CHOIR, p, loud * 58 / 100, dur, 0, 1);
  }
}

void synth_stroke(int who, int stroke){
  if (who < 0 || who >= WHO_COUNT || stroke < 0 || stroke > STROKE_SIX) return;
  int midi = synth_key(stroke);
  int loud = who == WHO_STAFF ? 160 : (who == WHO_GREAT ? 182 : (who == WHO_ORDER || who == WHO_VERGER ? 178 : 162));
  if (room_kind == ROOM_DREAM && (who == WHO_GREAT || who == WHO_VERGER)) loud = who == WHO_GREAT ? 215 : 208;
  int dur = who == WHO_GREAT ? 120 : (who == WHO_DEEP ? 145 : 80);
  voice_stroke_at(0, who, midi, loud, dur);
}

void synth_sign(int who, int sign){
  if (who < 0 || who >= WHO_COUNT || sign < 0 || sign >= SIGN_COUNT) return;
  int n = 0;
  int notes[4];
  for (int i = 0; i < 4; i++){
    if (sign_strokes[sign][i] >= 0) notes[n++] = synth_key(sign_strokes[sign][i]);
  }
  int loud = who == WHO_STAFF ? 124 : (who == WHO_GREAT ? 140 : 120);
  int stagger = (sign == SIGN_HELLO || sign == SIGN_GOODBYE) ? 55 : 10;
  int dur = (sign == SIGN_HELLO || sign == SIGN_GOODBYE) ? 145 : 135;
  for (int i = 0; i < n; i++){
    voice_stroke_at(i * stagger, who, notes[i], loud - i * 8, dur);
  }
  /* Subtle acoustic colour tying the spoken sign to what it does. */
  if (sign == SIGN_LIGHT) synth_effect(SFX_LIGHT_ON, 105);
  else if (sign == SIGN_DARK) synth_effect(SFX_DARK_OUT, 105);
  else if (sign == SIGN_FIRE) synth_effect(SFX_FIRE_CATCH, 100);
  else if (sign == SIGN_COLD) synth_effect(SFX_COLD_FREEZE, 100);
  else if (sign == SIGN_WAKE) synth_effect(SFX_WAKE_RING, 92);
  else if (sign == SIGN_SLEEP) synth_effect(SFX_SLEEP_HUSH, 100);
}

void synth_slow(int amount){
  slow_goal = s_clamp(amount, 0, 255);
}

void synth_call(int kind, int loud){
  if (kind < 0 || kind >= CALL_COUNT || loud <= 0) return;
  loud = s_clamp(loud, 1, 255);
  int n1 = synth_key(STROKE_D);
  int n3 = synth_key(STROKE_L);
  int n5 = synth_key(STROKE_R);
  int n6 = synth_key(STROKE_SIX);
  int n8 = synth_key(STROKE_U);

  if (kind == CALL_HELLO || kind == CALL_HELLO_ANSWER){
    /* Far away two-note child call (8 -> 6) with a distant answering echo. */
    int base = (kind == CALL_HELLO) ? loud * 66 / 100 : loud * 58 / 100;
    int lead = (kind == CALL_HELLO_ANSWER) ? 90 : 0;
    queue_cue(lead, INST_CAVE_HUM, n8 * 256, base, 145, 0, 1);
    queue_cue(lead + 6, INST_WOOD_FLUTE, n8 * 256, base * 42 / 100, 125, 0, 1);
    queue_cue(lead + 82, INST_CAVE_HUM, n6 * 256, base * 90 / 100, 200, 0, 1);
    queue_cue(lead + 88, INST_WOOD_FLUTE, n6 * 256, base * 38 / 100, 175, 0, 1);
    /* Far cavern echo reply. */
    queue_cue(lead + 275, INST_CAVE_HUM, n8 * 256, base * 42 / 100, 135, 0, 1);
    queue_cue(lead + 358, INST_CAVE_HUM, n6 * 256, base * 36 / 100, 190, 0, 1);
  } else if (kind == CALL_WAKE_BED){
    /* 1 5 8: whisper-soft, intimate, the most tender sound in the game (heard 50 times). */
    int base = loud * 40 / 100;
    queue_cue(0, INST_CAVE_HUM, n1 * 256, base, 190, 0, 1);
    queue_cue(125, INST_CAVE_HUM, n5 * 256, base * 94 / 100, 205, 0, 1);
    queue_cue(130, INST_ONE_STRING, n5 * 256, base * 38 / 100, 185, 0, 1);
    queue_cue(250, INST_CAVE_HUM, n8 * 256, base * 88 / 100, 280, 0, 1);
    queue_cue(256, INST_DUST_BOX, n8 * 256, base * 32 / 100, 210, 0, 1);
  } else if (kind == CALL_SLEEP_SAME){
    /* Quiet, echoing SLEEP (1 3 8) spoken in agreement for the first time. */
    int base = loud * 46 / 100;
    queue_cue(0, INST_CAVE_HUM, n1 * 256, base, 220, 0, 1);
    queue_cue(140, INST_CAVE_HUM, n3 * 256, base * 92 / 100, 230, 0, 1);
    queue_cue(275, INST_CAVE_HUM, n8 * 256, base * 86 / 100, 340, 0, 1);
    queue_cue(282, INST_ONE_STRING, n8 * 256, base * 45 / 100, 320, 0, 1);
  } else if (kind == CALL_GOODBYE_FAR){
    /* Final two notes rising from very far below after a long silence. */
    int base = loud * 54 / 100;
    queue_cue(40, INST_CAVE_HUM, n8 * 256, base, 200, 0, 1);
    queue_cue(46, INST_ONE_STRING, n8 * 256, base * 36 / 100, 175, 0, 1);
    queue_cue(150, INST_CAVE_HUM, n6 * 256, base * 88 / 100, 300, 0, 1);
    queue_cue(156, INST_ONE_STRING, n6 * 256, base * 32 / 100, 275, 0, 1);
  }
}

/* ---- Music sequencing -------------------------------------------------- */

/* Position a track cursor at block `from`. */
static void rewind_track(struct Cursor* c, struct Track* t, int from){
  c->next = music->note + t->first;
  c->left = t->count;
  c->now = from;
  c->done = 0;
  while (c->left > 0 && c->next->at < from){
    c->next++;
    c->left--;
  }
}

/* Start piece n immediately with either the requested mask or its default. */
static void begin_piece(int n){
  piece = 0;
  piece_id = 0;
  now = 0;
  if (n < 1 || n >= PIECES || !music->piece[n].tracks) return;
  piece = &music->piece[n];
  piece_id = n;
  int mask = wanted >= 0 ? wanted : piece->on;
  layer_step = 4096 / (piece->fade > 0 ? piece->fade : FADE_BLOCKS) + 1;
  for (int k = 0; k < TRACKS; k++){
    layer_goal[k] = (mask >> k) & 1 ? 4096 : 0;
    layer_gain[k] = layer_goal[k];
    if (k < piece->tracks) rewind_track(&cursor[k], &piece->track[k], 0);
  }
}

void synth_music(int n){
  for (int i = 0; i < NOTES; i++){
    if (voices[i].layer >= 0) voices[i].left = 0;
  }
  piece = 0;
  piece_id = n > 0 && n < PIECES ? n : 0;
  now = 0;
  after = n;
  wanted = -1;
  if (dream_hush > 0 && n >= 1 && n < PIECES && music->piece[n].tracks){
    wait = dream_hush;
    dream_hush = 0;
  } else {
    wait = n >= 1 && n < PIECES && music->piece[n].tracks ? music->piece[n].lead + 1 : 90;
  }
}

void synth_layers(int mask){
  wanted = mask;
  if (!piece) return;
  for (int k = 0; k < TRACKS; k++) layer_goal[k] = (mask >> k) & 1 ? 4096 : 0;
}

int synth_music_blocks(void){ return now; }

void synth_moment(int moment, int arg){
  if (!music || moment < 1 || moment >= MOMENTS) return;
  struct MomentScore* ms = &music->moment[moment];
  if (ms->blocks <= 0) return;
  int is_long = (moment == MOMENT_RING || moment == MOMENT_DOOR_FIRST ||
                 moment == MOMENT_SCENE || moment == MOMENT_FLAME);
  struct MomentCursor* mc = is_long ? &moment_long : &moment_short;
  mc->score = ms;
  mc->next = music->note + ms->first;
  mc->left = ms->count;
  mc->now = 0;
  mc->arg = arg;
  /* MOMENT_BREAK_SIGN and MOMENT_GREAT_WORD pair musical chords with crisp acoustic punch. */
  if (moment == MOMENT_BREAK_SIGN){
    synth_effect(SFX_GLASS, 210);
  } else if (moment == MOMENT_GREAT_WORD){
    int gw = s_clamp(arg, 0, 6);
    synth_effect(SFX_GREAT_FLASH + gw, 235);
  }
}

/* Advance one moment cursor by a block; returns whether it is still active. */
static int step_moment(struct MomentCursor* mc){
  if (!mc->score) return 0;
  while (mc->left > 0 && mc->next->at <= mc->now){
    struct Note* n = mc->next++;
    mc->left--;
    play_note(n, -1);
  }
  if (++mc->now >= mc->score->blocks){
    mc->score = 0;
    return 0;
  }
  return 1;
}

/* Advance active music, moment cursors, and delayed sign/call cues. */
static void conduct(void){
  step_cues();
  step_moment(&moment_long);
  step_moment(&moment_short);
  if (wait > 0){
    if (--wait == 0) begin_piece(after);
    return;
  }
  if (!piece) return;
  /* During slow-time, advance the music score at down to 1/3 speed; in a dream,
   * hold the music slightly slower (~7/8) while the creature itself moves faster. */
  int rate = 4096 - ((slow_cur * 2730) >> 12);
  if (room_kind == ROOM_DREAM) rate = (rate * 7) >> 3;
  clock_acc += rate;
  if (clock_acc < 4096) return;
  clock_acc -= 4096;

  int going = 0;
  for (int k = 0; k < piece->tracks; k++){
    struct Track* t = &piece->track[k];
    struct Cursor* c = &cursor[k];
    if (layer_gain[k] < layer_goal[k]) layer_gain[k] = s_min(layer_gain[k] + layer_step, layer_goal[k]);
    else if (layer_gain[k] > layer_goal[k]) layer_gain[k] = s_max(layer_gain[k] - layer_step, layer_goal[k]);
    if (c->done) continue;
    going = 1;
    int heard = layer_gain[k] > 0 || layer_goal[k] > 0;
    while (c->left > 0 && c->next->at <= c->now){
      struct Note* n = c->next++;
      c->left--;
      if (heard) play_note(n, k);
    }
    if (++c->now >= t->blocks){
      if (t->again < 0) c->done = 1;
      else rewind_track(c, t, t->again);
    }
  }
  if (going) now++;
}

/* ---- Effects ----------------------------------------------------------- */

/* Whether an effect should stay strictly in tune rather than vary in pitch. */
static int tuned_effect(int sound){
  return sound == SFX_BELL || sound == SFX_LIGHT_ON || sound == SFX_WAKE_RING ||
    sound == SFX_GOODDOG_HOWL || sound == SFX_MOON_HUM || sound == SFX_SUN_OPEN ||
    sound == SFX_SUN_SET || sound == SFX_MOTHER_HUM || sound == SFX_GOWN_HUM ||
    sound == SFX_GREAT_DREAM || sound == SFX_CRYSTAL_SETTLE || sound == SFX_SIGN_ALMOST ||
    sound == SFX_DREAM_CHOOSE ||
    (sound >= SFX_MENU_MOVE && sound <= SFX_MENU_BACK);
}

void synth_effect(int sound, int loud){
  if (loud <= 0) return;
  loud = s_clamp(loud, 0, 255);
  int shift = 0;
  if (!tuned_effect(sound)){
    shift = (int)(s_rand(&chance) & 255) - 128;
    if (sound >= SFX_STEP_STONE && sound <= SFX_STEP_DUST) shift = shift * 3 / 2;
  }
  for (struct Part* l = parts; l->sound; l++){
    if (l->sound != sound) continue;
    struct Run* r = 0;
    int oldest = -1;
    for (int i = 0; i < RUNS; i++){
      if (!runs[i].part){
        r = &runs[i];
        break;
      }
      int over = runs[i].age * 256 / (runs[i].part->delay + runs[i].part->time + 1);
      if (over > oldest){
        oldest = over;
        r = &runs[i];
      }
    }
    r->part = l;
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

/* Render all active effect parts into out (lowered in pitch during slow-time). */
static void render_effects(int* out){
  int buf[HALF_BLOCK];
  int slow_drop = (slow_cur * 3072) >> 12;
  int freq_scale = 4096 - (slow_cur >> 1);
  for (int i = 0; i < RUNS; i++){
    struct Run* r = &runs[i];
    struct Part* l = r->part;
    if (!l) continue;
    int time = s_max(l->time, 2);
    int t = r->age++ - l->delay;
    if (t < 0) continue;
    if (t > time){
      r->part = 0;
      continue;
    }
    int attack = s_max(l->attack, 1);
    int pitch = l->from * 256 + (l->to - l->from) * 256 * t / time + r->shift - slow_drop;
    int env = 4096;
    if (t < attack) env = 4096 * (t + 1) / attack;
    else {
      int k = (time - t) * 256 / (time - attack + 1);
      env = (k * k) >> 4;
    }
    int goal = ((l->level * r->loud) >> 8) * env;
    int slope = (goal - r->tone.level) / HALF_BLOCK;
    int step = pitch_step(pitch);
    int index = l->index0 + (l->index1 - l->index0) * t / time;
    if (l->ratio){
      r->tone.step = step;
      r->tone.mstep = s_mul16(step, l->ratio << 8);
      r->tone.depth = index * INDEX_ONE / 100;
      r->tone.slope = slope;
      mix_tone(out, HALF_BLOCK, &r->tone, sine);
    } else {
      int f = s_min(MIX_MULH(step, RATE / 2) * 2, 11500);
      f = s_max((f * freq_scale) >> 12, 120);
      mix_band(&r->band, f, s_max(f * index / 100, 60));
      seed = mix_noise(buf, HALF_BLOCK, seed, r->tone.level, slope);
      r->tone.level += slope * HALF_BLOCK;
      mix_pole_add(out, buf, HALF_BLOCK, &r->band);
    }
  }
}

/* ---- Continuous hums --------------------------------------------------- */

void synth_hum(int which, int near){
  if (which >= 0 && which < HUM_COUNT) hum_near[which] = s_clamp(near, 0, 255);
}

/* Render a two-tone continuous hum (FM oscillators at pitches p0 and p1). */
static void hum_pair(int* out, int i, int p0, int p1, int ratio, int depth, int goal){
  int drop = (slow_cur * 3072) >> 12;
  for (int k = 0; k < 2; k++){
    struct Tone* t = &hum_tone[i][k];
    t->step = pitch_step((k ? p1 : p0) - drop);
    t->mstep = s_mul16(t->step, ratio << 8);
    t->depth = depth;
    t->slope = (goal - t->level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, t, sine);
    if (!goal && !t->slope) t->level = 0;
  }
}

/* Render a filtered noise continuous hum centered at hz with bandwidth width. */
static void hum_noise(int* out, int i, int hz, int width, int goal){
  int buf[HALF_BLOCK];
  struct Tone* t = &hum_tone[i][0];
  int slope = (goal - t->level) / HALF_BLOCK;
  seed = mix_noise(buf, HALF_BLOCK, seed, t->level, slope);
  t->level += slope * HALF_BLOCK;
  if (!goal && !slope) t->level = 0;
  int scale = 4096 - (slow_cur >> 1);
  int f = s_clamp(((hz * 2) * scale) >> 12, 120, 11000);
  int bw = s_clamp(((width * 2) * scale) >> 12, 80, 9000);
  if (f != hum_last_hz[i] || bw != hum_last_bw[i]){
    hum_last_hz[i] = f;
    hum_last_bw[i] = bw;
    mix_band(&hum_band[i], f, bw);
  }
  mix_pole_add(out, buf, HALF_BLOCK, &hum_band[i]);
}

/* Distant lullaby fragment scale degrees cycled slowly by HUM_LULLABY_FAR. */
static unsigned char far_lullaby[8] = {
  STROKE_U, STROKE_R, STROKE_L, STROKE_D,
  STROKE_U, STROKE_R, STROKE_D, STROKE_L
};

/* Update and render all 10 continuous proximity hums. */
static void render_hums(int* out){
  int drop = (slow_cur * 3072) >> 12;
  for (int i = 0; i < HUM_COUNT; i++){
    int goal = (hum_near[i] * hum_near[i]) >> 4;
    if (goal > hum_level[i] + 14) hum_level[i] += 14;
    else if (goal < hum_level[i] - 14) hum_level[i] -= 14;
    else hum_level[i] = goal;
    if (!hum_level[i] && !hum_tone[i][0].level && !hum_tone[i][1].level) continue;
    int drift = mix_sin((tick * 3 + i * 517) & MIX_ANGLE_MASK) >> 6;
    int level = hum_level[i];
    if (i == HUM_WATER){
      hum_noise(out, i, 780 + drift / 4, 500, (level * (2500 + drift / 2) >> 12) << 8);
    } else if (i == HUM_SHAFT_WIND){
      int gust = mix_sin((tick * 2 + 700) & MIX_ANGLE_MASK) >> 6;
      hum_noise(out, i, 260 + gust / 8, 220, (level * s_clamp(2400 + gust, 700, 3800) >> 12) << 8);
    } else if (i == HUM_RAIN){
      hum_noise(out, i, 1550 + drift / 6, 1200, (level * (2600 + drift / 5) >> 12) << 8);
    } else if (i == HUM_FIRE){
      int crack = mix_sin((tick * 19) & MIX_ANGLE_MASK) >> 7;
      hum_noise(out, i, 310 + crack, 410, (level * s_clamp(2400 + crack, 1200, 3600) >> 12) << 8);
    } else if (i == HUM_WHEEL){
      int turn = mix_sin((tick * 5) & MIX_ANGLE_MASK) >> 4;
      int swell = (level * (5200 + turn)) >> 13;
      hum_pair(out, i, 32 * 256, 44 * 256 + 6, 256, 115 * INDEX_ONE / 100 + turn * 3, swell * 13 << 3);
    } else if (i == HUM_CLOCK){
      /* Uneven heavy pendulum pulse (~1.1 s with slight hitch). */
      int phase = (tick * 15 + (mix_sin((tick * 2) & MIX_ANGLE_MASK) >> 11)) & MIX_ANGLE_MASK;
      int pulse = phase < 220 ? (220 - phase) * 16 : 0;
      hum_pair(out, i, 45 * 256, 52 * 256, 706, 90 * INDEX_ONE / 100, ((level * (600 + pulse)) >> 12) * 20 << 3);
    } else if (i == HUM_CRYSTAL){
      int root = synth_key(STROKE_D);
      int fifth = synth_key(STROKE_R);
      int breath = 3300 + (drift >> 1);
      hum_pair(out, i, root * 256, fifth * 256 + 5, 256, INDEX_ONE / 24, ((level * breath) >> 12) * 22 << 3);
    } else if (i == HUM_PORRIDGE){
      int bub = mix_sin((tick * 13) & MIX_ANGLE_MASK) >> 6;
      hum_noise(out, i, 240 + bub / 10, 180, (level * s_clamp(2200 + bub / 2, 1000, 3400) >> 12) << 8);
    } else if (i == HUM_WRITING){
      int root = synth_key(STROKE_D);
      int tremor = mix_sin((tick * 27) & MIX_ANGLE_MASK) >> 7;
      hum_pair(out, i, (root - 12) * 256, root * 256 + (tremor >> 4), 256, 48 * INDEX_ONE / 100, ((level * (2600 + tremor)) >> 12) * 22 << 3);
    } else {
      /* HUM_LULLABY_FAR: faint closed-mouth lullaby drifting through stone walls. */
      int step_idx = (tick / 320) & 7;
      int in_step = tick % 320;
      int env = in_step < 240 ? 3200 : (320 - in_step) * 40;
      int midi = synth_key(far_lullaby[step_idx]);
      struct Tone* t = &hum_tone[i][0];
      t->step = pitch_step(midi * 256 + (drift >> 7) - drop);
      t->slope = (((level * env >> 12) * 20 << 3) - t->level) / HALF_BLOCK;
      mix_wave(out, HALF_BLOCK, t, wave_choir);
      if (!level && !t->slope) t->level = 0;
    }
  }
}

/* ---- Rooms and ambience ------------------------------------------------ */

/* Schedule initial random delays for all ambient room events. */
static void deal_events(void){
  for (int i = 0; room_events[i].room >= 0; i++){
    event_at[i] = tick + 250 + pick(room_events[i].most);
  }
}

void synth_room(int kind){
  if (kind < 0 || kind >= ROOM_COUNT || kind == room_kind) return;
  int leaving_dream = (room_kind == ROOM_DREAM);
  struct RoomKind* k = &rooms[kind];
  int same = room_kind >= 0 && k->delay[0] == rooms[room_kind].delay[0];
  room_kind = kind;
  room.gain = k->gain;
  room.damp = k->damp;
  if (!same){
    for (int i = 0; i < 4; i++) room.delay[i] = k->delay[i];
  }
  if (leaving_dream){
    /* Waking from a dream: everything cuts off at once into the quiet of the bed. */
    for (int i = 0; i < NOTES; i++) voices[i].sound = 0;
    for (int i = 0; i < RUNS; i++) runs[i].part = 0;
    for (int i = 0; i < CUES; i++) cues[i].wait = -1;
    moment_long.score = 0;
    moment_short.score = 0;
    for (int i = 0; i < 4; i++){
      room.low[i] = 0;
      for (int j = 0; j < ROOM_LINE; j++) room.line[i][j] = 0;
    }
    room_wet = 0;
    bed_level = 0;
    bed_tone.level = 0;
    dream_lp = 0;
    for (int i = 0; i < HUM_COUNT; i++){
      hum_near[i] = 0;
      hum_level[i] = 0;
      hum_tone[i][0].level = 0;
      hum_tone[i][1].level = 0;
    }
    dream_hush = 1150;               /* ~4.6 s of quiet beside the bed before waking music returns */
    if (after > 0){
      piece = 0;
      wait = dream_hush;
      dream_hush = 0;
    }
  } else if (kind == ROOM_SILENT){
    /* Drop reverb lines, ambient bed, hums, and random room noises cleanly for true stillness. */
    for (int i = 0; i < 4; i++){
      room.low[i] = 0;
      for (int j = 0; j < ROOM_LINE; j++) room.line[i][j] = 0;
    }
    room_wet = 0;
    bed_level = 0;
    bed_tone.level = 0;
    for (int i = 0; i < RUNS; i++){
      if (runs[i].part && runs[i].part->sound >= AMB_RAIN_DROP) runs[i].part = 0;
    }
    for (int i = 0; i < HUM_COUNT; i++){
      hum_near[i] = 0;
      hum_level[i] = 0;
      hum_tone[i][0].level = 0;
      hum_tone[i][1].level = 0;
    }
  }
  deal_events();
}

/* Enable or disable room ambient bed and random events by bitmask (AMBIENCE_*), rescheduling events when re-enabled. */
void synth_ambience(int mask){
  if (mask & ~ambience & AMBIENCE_EVENTS) deal_events();
  ambience = mask;
}

/* Fire any due random room events through the effect engine. */
static void events_due(void){
  if (!(ambience & AMBIENCE_EVENTS)) return;
  for (int i = 0; room_events[i].room >= 0; i++){
    struct RoomEvent* e = &room_events[i];
    if (e->room != room_kind || tick < event_at[i]) continue;
    int loud = (e->loud * (192 + pick(64))) >> 8;
    synth_effect(e->sound, loud);
    event_at[i] = tick + e->least + pick(e->most - e->least + 1);
  }
}

/* Target level for the current room's steady ambient bed. */
static int bed_goal(void){
  struct RoomKind* k = &rooms[room_kind];
  if (!(ambience & AMBIENCE_BED) || k->bed == BED_NONE) return 0;
  int goal = k->bed_level;
  if (k->bed == BED_SEA){
    int w = mix_sin((tick * 2) & MIX_ANGLE_MASK) >> 4;
    goal = (goal * s_clamp(2400 + w / 3, 900, 4096)) >> 12;
  } else if (k->bed == BED_SHAFT){
    int w = mix_sin((tick * 1 + 400) & MIX_ANGLE_MASK) >> 5;
    goal = (goal * s_clamp(2600 + w, 1000, 4096)) >> 12;
  } else if (k->bed == BED_BREATH){
    /* Slow quiet human breath (~4.4 s inhale/exhale cycle). */
    int w = mix_sin((tick * 4) & MIX_ANGLE_MASK) >> 4;
    goal = (goal * s_clamp(1600 + w / 2, 150, 4096)) >> 12;
  } else if (k->bed == BED_MORNING){
    /* Very light open morning breeze rising and falling gently (~6 s swell). */
    int w = mix_sin((tick * 2 + 120) & MIX_ANGLE_MASK) >> 4;
    goal = (goal * s_clamp(1900 + w / 2, 400, 3600)) >> 12;
  }
  return goal;
}

/* Render the current room's steady ambient bed into out. */
static void render_bed(int* out){
  struct RoomKind* k = &rooms[room_kind];
  int hz = k->bed_hz;
  if (k->bed == BED_SHAFT) hz += mix_sin((tick * 1 + 200) & MIX_ANGLE_MASK) >> 10;
  int buf[HALF_BLOCK];
  int level = bed_level << 12;
  int slope = (level - bed_tone.level) / HALF_BLOCK;
  seed = mix_noise(buf, HALF_BLOCK, seed, bed_tone.level, slope);
  bed_tone.level += slope * HALF_BLOCK;
  if (!level && !slope) bed_tone.level = 0;
  int scale = 4096 - (slow_cur >> 1);
  int f = s_clamp(((hz * 2) * scale) >> 12, 120, 11000);
  int bw = s_clamp(((hz * (k->bed == BED_RAIN ? 3 : 2)) * scale) >> 12, 80, 9000);
  if (f != bed_last_hz || bw != bed_last_bw){
    bed_last_hz = f;
    bed_last_bw = bw;
    mix_band(&bed_band, f, bw);
  }
  mix_pole_add(out, buf, HALF_BLOCK, &bed_band);
}

/* True if any effect, continuous hum, or ambient bed needs mixing this block. */
static int effects_busy(void){
  for (int i = 0; i < RUNS; i++) if (runs[i].part) return 1;
  for (int i = 0; i < HUM_COUNT; i++){
    if (hum_near[i] || hum_level[i] || hum_tone[i][0].level || hum_tone[i][1].level) return 1;
  }
  return bed_level > 0 || bed_tone.level;
}

/* ---- Master block synthesis -------------------------------------------- */

void synth_block(short* pcm){
  int full[BLOCK];
  int half[HALF_BLOCK];
  int send[HALF_BLOCK];
  int part[BLOCK];
  int mom[HALF_BLOCK];
  int clr[HALF_BLOCK];
  tick++;

  /* Smoothly slew slow-time amount (0..4096). */
  int s_target = slow_goal * 4096 / 255;
  if (s_target > slow_cur) slow_cur = s_min(slow_cur + 160, s_target);
  else if (s_target < slow_cur) slow_cur = s_max(slow_cur - 140, s_target);

  conduct();
  events_due();

  int bed_target = bed_goal();
  int bed_step = (bed_target - bed_level) >> 6;
  if (!bed_step) bed_step = (bed_target > bed_level) - (bed_target < bed_level);
  bed_level += bed_step;

  mix_clear(half, HALF_BLOCK);
  mix_clear(send, HALF_BLOCK);
  mix_clear(part, HALF_BLOCK);
  mix_clear(mom, HALF_BLOCK);
  mix_clear(clr, HALF_BLOCK);

  /* Music, moments, and clear strokes/signs/calls. */
  int duck_goal = moment_long.score ? moment_long.score->duck : 4096;
  duck += duck_goal < duck ? -s_min(duck - duck_goal, 18) : s_min(duck_goal - duck, 8);
  int used = render_voices(part, mom, clr);
  if (used & 1){
    if (room_kind == ROOM_DREAM){
      /* Filter only the music bus as if heard through a wall; blow cues stay bright. */
      int lp = dream_lp;
      for (int i = 0; i < HALF_BLOCK; i++){
        lp += ((part[i] - lp) >> 12) * 920;
        part[i] = lp;
      }
      dream_lp = lp;
    } else {
      dream_lp = part[HALF_BLOCK - 1];
    }
    int mgain = (music_gain * duck) >> 12;
    mix_add(half, part, HALF_BLOCK, mgain);
    mix_add(send, part, HALF_BLOCK, (mgain * (room_kind == ROOM_DREAM ? 7 : 5)) >> 3);
  }
  if (used & 2){
    mix_add(half, mom, HALF_BLOCK, music_gain);
    mix_add(send, mom, HALF_BLOCK, (music_gain * 6) >> 3);
  }

  /* Effects, continuous hums, and ambient room bed. */
  if (effects_busy()){
    mix_clear(part, HALF_BLOCK);
    if (bed_level > 0 || bed_tone.level) render_bed(part);
    render_effects(part);
    render_hums(part);
    mix_add(half, part, HALF_BLOCK, effect_gain);
    int esend = (room_kind == ROOM_CHOIR || room_kind == ROOM_SHAFT || room_kind == ROOM_DREAM)
      ? (effect_gain * 7) >> 3 : (effect_gain * 4) >> 3;
    mix_add(send, part, HALF_BLOCK, esend);
  }

  /* During slow-time, dull the world+music bus with a gentle 1-pole lowpass
   * before adding the bright clear bus (strokes, signs, calls) on top. */
  if (slow_cur > 0){
    int alpha = 4096 - ((slow_cur * 3400) >> 12);    /* 4096 -> ~696 */
    int lp = slow_lp;
    for (int i = 0; i < HALF_BLOCK; i++){
      lp += ((half[i] - lp) >> 12) * alpha;
      half[i] = lp;
    }
    slow_lp = lp;
  } else {
    slow_lp = half[HALF_BLOCK - 1];
  }

  /* Add clear strokes, signs, and calls on top of the dulled world. */
  if (used & 4){
    mix_add(half, clr, HALF_BLOCK, effect_gain);
    mix_add(send, clr, HALF_BLOCK, (effect_gain * 5) >> 3);
  }

  /* Room reverberation. */
  int wet_goal = rooms[room_kind].wet;
  room_wet += wet_goal < room_wet ? -s_min(room_wet - wet_goal, 64) : s_min(wet_goal - room_wet, 24);
  if (room_wet == 4096) mix_room(half, send, HALF_BLOCK, &room);
  else {
    mix_clear(part, HALF_BLOCK);
    mix_room(part, send, HALF_BLOCK, &room);
    mix_add(half, part, HALF_BLOCK, room_wet);
  }

  /* Upsample half-rate mix to 25 kHz and apply gentle peak protection. */
  last_half = mix_up_set(full, half, HALF_BLOCK, last_half);
  int top = mix_peak(full, BLOCK);
  if (top > LOUDEST){
    int need = LOUDEST / (top >> 12);
    if (need < press) press = need;
  }
  if (press < 4096){
    mix_clear(part, BLOCK);
    mix_add(part, full, BLOCK, press);
    mix_out(pcm, part, BLOCK);
    press += 4;
  } else mix_out(pcm, full, BLOCK);
}
