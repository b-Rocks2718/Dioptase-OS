/* Core audio synthesizer for GEODE 2; see synth.h.
 *
 * All synthesis (music, moments, effects, continuous hums, and FDN room
 * reverberation) runs at half rate (12,500 Hz, 50 samples per 4 ms block) and
 * upsamples to 25,000 Hz at the end of synth_block(). Signals are 32-bit
 * signed ints with full scale at 2^27 (mix.h).
 *
 * Music is organized into up to TRACKS (9) synchronized layers per piece; the
 * game turns layers on and off via synth_layers() and each fades smoothly
 * while staying locked to the piece's clock. Musical moments (lamp catch, sun
 * swell, heart wake, shard glass, etc.) play immediately on dedicated long and
 * short moment cursors without stopping the world music. */
#include "fx.h"
#include "plat.h"
#include "mix.h"
#include "audio.h"
#include "score.h"
#include "synth.h"

#define NOTES 20                     /* concurrent music and moment voices */
#define RUNS 16                      /* concurrent effect parts */
#define INDEX_ONE 20861              /* FM depth per radian of phase deviation */

/* Exponential decay factor per 4 ms block for a given half-life in ms (Q32). */
#define HALF_IN(ms) (2147483647 / (ms) / 1000 * 5545)

#define UNIT28 268435456             /* 1.0 for voice envelopes */
#define NOTE_QUIET 5000              /* voice culling floor (~-66 dB) */
#define LOUDEST 126000000            /* soft limiter threshold just under full scale */
#define FADE_BLOCKS 500              /* default layer fade time: 2.0 s */

/* Wave selector for struct Sound.wave_id. */
#define WAVE_FM 0                    /* two-operator FM using sine[] */
#define WAVE_REED 1                  /* Gardener: warm wood reed table */
#define WAVE_HUM 2                   /* Singer: closed-mouth hummed voice table */
#define WAVE_BOW 3                   /* Eighth: simple low bowed string table */

/* Parameters of a musical instrument. */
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
  /* 0  INST_REED */       {256,   0,   0, HALF_IN(200),  34, HALF_IN(3200), 215000000, HALF_IN(280), 640,  0, 14, 96, WAVE_REED},
  /* 1  INST_GLASS */      {256,  14,   5, HALF_IN(450),  46, HALF_IN(3600), 210000000, HALF_IN(680), 390,  7,  0, 99, WAVE_FM},
  /* 2  INST_WHISTLE */    {256,   6,   2, HALF_IN(200),  14, HALF_IN(2800), 220000000, HALF_IN(120), 430,  0, 20, 99, WAVE_FM},
  /* 3  INST_BOX */        {1024, 155,  8, HALF_IN(110),   1, HALF_IN(520),          0, HALF_IN(320), 620,  0,  0, 82, WAVE_FM},
  /* 4  INST_HUM */        {256,   0,   0, HALF_IN(200),  28, HALF_IN(5000), 225000000, HALF_IN(220), 660,  0, 24, 96, WAVE_HUM},
  /* 5  INST_BRONZE */     {706, 145,  10, HALF_IN(280),   2, HALF_IN(1400),         0, HALF_IN(720), 700,  0,  0, 74, WAVE_FM},
  /* 6  INST_PLUCK */      {256, 165,  16, HALF_IN(130),   1, HALF_IN(420),          0, HALF_IN(240), 660,  0,  0, 84, WAVE_FM},
  /* 7  INST_BOW */        {256,   0,   0, HALF_IN(200),  68, HALF_IN(6000), 235000000, HALF_IN(460), 680,  0, 10, 84, WAVE_BOW},
  /* 8  INST_SUB_PAD */    {128,  45,  75, HALF_IN(1600),220, HALF_IN(4500), 205000000, HALF_IN(900), 260,  8,  4, 84, WAVE_FM},
  /* 9  INST_CHOIR_PAD */  {256,  24,  48, HALF_IN(1100),170, HALF_IN(3800), 210000000, HALF_IN(780), 230, 10,  8, 92, WAVE_FM},
  /* 10 INST_FELT */       {256,  80,   8, HALF_IN(300),   3, HALF_IN(1200),         0, HALF_IN(320), 650,  0,  0, 78, WAVE_FM},
  /* 11 INST_MARIMBA */    {1024,  95,  4, HALF_IN(35),    1, HALF_IN(240),          0, HALF_IN(120), 680,  0,  0, 84, WAVE_FM},
  /* 12 INST_CHIME */      {896, 110,   5, HALF_IN(180),   1, HALF_IN(800),          0, HALF_IN(480), 530,  0,  0, 86, WAVE_FM},
  /* 13 INST_WATER_HARP */ {512, 125,  14, HALF_IN(140),   2, HALF_IN(560),          0, HALF_IN(280), 400,  4,  0, 86, WAVE_FM},
  /* 14 INST_BRASS_GEAR */ {256, 115,  42, HALF_IN(200),   6, HALF_IN(650),   85000000, HALF_IN(180), 580,  0,  0, 76, WAVE_FM},
  /* 15 INST_WIND_FLUTE */ {512,  22,  10, HALF_IN(400),  22, HALF_IN(3200), 210000000, HALF_IN(260), 450,  0, 16, 92, WAVE_FM}
};

/* World signature notes and instruments (index 0 = Island, 1..8 = the eight). */
static int world_note[9] = {66, 69, 73, 78, 76, 71, 54, 66, 50};
static int world_inst[9] = {
  INST_FELT, INST_REED, INST_GLASS, INST_WHISTLE,
  INST_BOX, INST_HUM, INST_BRONZE, INST_PLUCK, INST_BOW
};

/* Active voice for music or moments. */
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
  int layer;                         /* track index 0..TRACKS-1, or -1 for moments */
  int age;                           /* blocks since note-on (for delayed vibrato) */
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
#define AMB_CRICKET 200
#define AMB_WAVE 201
#define AMB_DRIP 202
#define AMB_WOOD_CREAK 203
#define AMB_CAVE_DRIP 204
#define AMB_DEEP_SWELL 205
#define AMB_GUST 206
#define AMB_ROPE_CREAK 207
#define AMB_CLOCK_TICK 208
#define AMB_RELAY 209
#define AMB_PIPE_HISS 210
#define AMB_CRYSTAL_PING 211

/* Effect definitions: every SFX_* in audio.h plus AMB_* room events. */
static struct Part parts[] = {
  /* Digging hits (soft, wood, stone, old stone, crystal, metal, sand, snow). */
  {SFX_DIG_SOFT, 0, 12, 44, 38, 256, 55, 10, 310, 1},
  {SFX_DIG_SOFT, 0, 16, 74, 64, 0, 95, 110, 290, 1},
  {SFX_DIG_WOOD, 0, 11, 56, 53, 361, 130, 20, 360, 1},
  {SFX_DIG_WOOD, 0, 8, 86, 78, 0, 70, 80, 220, 1},
  {SFX_DIG_STONE, 0, 6, 80, 78, 361, 180, 40, 260, 1},
  {SFX_DIG_STONE, 0, 11, 94, 82, 0, 65, 80, 380, 1},
  {SFX_DIG_STONE, 0, 9, 46, 42, 256, 90, 10, 260, 1},
  {SFX_DIG_OLD_STONE, 0, 9, 64, 62, 361, 160, 30, 280, 1},
  {SFX_DIG_OLD_STONE, 0, 13, 84, 74, 0, 60, 75, 340, 1},
  {SFX_DIG_OLD_STONE, 0, 13, 39, 36, 256, 110, 15, 330, 1},
  {SFX_DIG_CRYSTAL, 0, 44, 91, 91, 896, 120, 8, 240, 1},
  {SFX_DIG_CRYSTAL, 0, 7, 106, 98, 0, 40, 40, 180, 1},
  {SFX_DIG_METAL, 0, 26, 84, 84, 706, 210, 25, 290, 1},
  {SFX_DIG_METAL, 0, 8, 100, 92, 0, 45, 50, 230, 1},
  {SFX_DIG_SAND, 0, 20, 90, 78, 0, 90, 120, 280, 3},
  {SFX_DIG_SAND, 4, 15, 82, 74, 0, 70, 90, 200, 2},
  {SFX_DIG_SNOW, 0, 18, 96, 86, 0, 65, 95, 290, 2},
  {SFX_DIG_SNOW, 2, 10, 66, 62, 256, 35, 10, 120, 1},

  /* Block breaking (richer multi-part crumble / snap / shatter). */
  {SFX_BREAK_SOFT, 0, 20, 42, 34, 256, 95, 15, 390, 1},
  {SFX_BREAK_SOFT, 0, 28, 72, 58, 0, 110, 120, 380, 2},
  {SFX_BREAK_SOFT, 9, 18, 66, 56, 0, 90, 100, 240, 2},
  {SFX_BREAK_WOOD, 0, 16, 60, 54, 361, 180, 30, 410, 1},
  {SFX_BREAK_WOOD, 6, 14, 52, 48, 361, 150, 25, 320, 1},
  {SFX_BREAK_WOOD, 0, 15, 88, 74, 0, 80, 90, 310, 1},
  {SFX_BREAK_STONE, 0, 16, 44, 36, 256, 140, 20, 420, 1},
  {SFX_BREAK_STONE, 0, 28, 88, 68, 0, 85, 105, 450, 1},
  {SFX_BREAK_STONE, 8, 22, 76, 66, 0, 75, 95, 320, 2},
  {SFX_BREAK_OLD_STONE, 0, 22, 37, 30, 256, 160, 25, 460, 1},
  {SFX_BREAK_OLD_STONE, 0, 34, 80, 60, 0, 90, 110, 440, 1},
  {SFX_BREAK_OLD_STONE, 10, 24, 68, 56, 0, 80, 100, 330, 2},
  {SFX_BREAK_CRYSTAL, 0, 75, 93, 93, 896, 150, 10, 260, 1},
  {SFX_BREAK_CRYSTAL, 7, 65, 98, 97, 896, 140, 10, 220, 1},
  {SFX_BREAK_CRYSTAL, 14, 55, 86, 85, 896, 130, 10, 210, 1},
  {SFX_BREAK_CRYSTAL, 0, 24, 108, 92, 0, 50, 65, 240, 1},
  {SFX_BREAK_METAL, 0, 55, 80, 78, 706, 280, 35, 370, 1},
  {SFX_BREAK_METAL, 8, 45, 68, 66, 706, 220, 30, 310, 1},
  {SFX_BREAK_METAL, 0, 18, 98, 84, 0, 55, 70, 260, 1},
  {SFX_BREAK_SAND, 0, 36, 88, 70, 0, 100, 130, 340, 3},
  {SFX_BREAK_SAND, 8, 28, 78, 64, 0, 95, 115, 250, 3},
  {SFX_BREAK_SNOW, 0, 30, 98, 82, 0, 75, 105, 340, 2},
  {SFX_BREAK_SNOW, 6, 22, 88, 76, 0, 70, 95, 230, 2},

  /* Placing blocks (solid grounded settle, distinct from digging). */
  {SFX_PLACE_SOFT, 0, 16, 42, 34, 256, 70, 10, 360, 1},
  {SFX_PLACE_SOFT, 0, 14, 68, 58, 0, 95, 100, 210, 2},
  {SFX_PLACE_WOOD, 0, 18, 54, 48, 361, 130, 15, 400, 1},
  {SFX_PLACE_WOOD, 0, 8, 78, 70, 0, 70, 70, 160, 1},
  {SFX_PLACE_STONE, 0, 18, 44, 34, 256, 140, 10, 440, 1},
  {SFX_PLACE_STONE, 0, 10, 84, 72, 0, 75, 85, 240, 1},
  {SFX_PLACE_OLD_STONE, 0, 22, 38, 30, 256, 150, 15, 480, 1},
  {SFX_PLACE_OLD_STONE, 0, 14, 64, 58, 707, 130, 20, 230, 1},
  {SFX_PLACE_CRYSTAL, 0, 55, 86, 86, 896, 95, 6, 230, 1},
  {SFX_PLACE_CRYSTAL, 0, 12, 50, 44, 256, 80, 10, 220, 1},
  {SFX_PLACE_METAL, 0, 28, 74, 73, 706, 200, 20, 320, 1},
  {SFX_PLACE_METAL, 0, 14, 46, 38, 256, 120, 10, 300, 1},
  {SFX_PLACE_SAND, 0, 20, 84, 72, 0, 95, 110, 250, 3},
  {SFX_PLACE_SNOW, 0, 18, 92, 82, 0, 70, 95, 250, 2},

  /* Footsteps (9 surfaces) and movement. */
  {SFX_STEP_GRASS, 0, 12, 84, 74, 0, 90, 110, 150, 2},
  {SFX_STEP_GRASS, 0, 8, 44, 38, 256, 40, 0, 130, 1},
  {SFX_STEP_SOIL, 0, 11, 70, 60, 0, 95, 105, 165, 1},
  {SFX_STEP_SOIL, 0, 10, 42, 34, 256, 60, 0, 190, 1},
  {SFX_STEP_STONE, 0, 8, 86, 76, 0, 65, 80, 185, 1},
  {SFX_STEP_STONE, 0, 9, 54, 46, 256, 75, 0, 185, 1},
  {SFX_STEP_WOOD, 0, 12, 52, 46, 361, 105, 15, 230, 1},
  {SFX_STEP_WOOD, 0, 7, 78, 70, 0, 70, 75, 115, 1},
  {SFX_STEP_METAL, 0, 11, 80, 80, 706, 150, 20, 185, 1},
  {SFX_STEP_METAL, 0, 7, 56, 50, 256, 80, 10, 150, 1},
  {SFX_STEP_SAND, 0, 16, 88, 78, 0, 85, 115, 175, 3},
  {SFX_STEP_SNOW, 0, 16, 96, 88, 0, 60, 90, 195, 2},
  {SFX_STEP_LEAVES, 0, 18, 94, 82, 0, 75, 115, 185, 2},
  {SFX_STEP_LEAVES, 5, 14, 90, 78, 0, 70, 100, 120, 2},
  {SFX_STEP_WATER, 0, 22, 82, 92, 0, 65, 85, 220, 2},
  {SFX_STEP_WATER, 4, 18, 72, 84, 256, 20, 5, 130, 1},
  {SFX_JUMP, 0, 18, 74, 86, 0, 85, 65, 140, 4},
  {SFX_LAND, 0, 22, 44, 30, 256, 115, 10, 480, 1},
  {SFX_LAND, 0, 14, 74, 60, 0, 100, 115, 250, 1},
  {SFX_SWIM, 0, 48, 72, 82, 0, 70, 90, 210, 14},
  {SFX_SWIM, 10, 36, 62, 68, 256, 30, 10, 110, 10},
  {SFX_DIVE_IN, 0, 70, 84, 58, 0, 85, 110, 420, 4},
  {SFX_DIVE_IN, 0, 45, 52, 34, 256, 130, 20, 360, 2},
  {SFX_DIVE_IN, 16, 55, 76, 94, 256, 25, 5, 160, 4},
  {SFX_SURFACE, 0, 50, 64, 88, 0, 70, 80, 300, 12},
  {SFX_SURFACE, 12, 32, 80, 94, 256, 15, 5, 140, 4},

  /* Lamps and roots. */
  {SFX_LAMP_ON, 0, 10, 96, 88, 0, 65, 70, 210, 1},
  {SFX_LAMP_ON, 2, 70, 78, 78, 896, 85, 8, 210, 2},
  {SFX_LAMP_ON, 2, 55, 66, 66, 256, 40, 8, 170, 6},
  {SFX_LAMP_FADE, 0, 95, 74, 62, 256, 30, 6, 190, 6},
  {SFX_LAMP_FADE, 0, 60, 88, 70, 0, 60, 80, 160, 10},
  /* Root grows: climbing organic woody creak (8 blocks/s cadence). */
  {SFX_ROOT_GROW, 0, 34, 46, 53, 181, 310, 220, 250, 6},
  {SFX_ROOT_GROW, 18, 36, 52, 59, 181, 290, 200, 230, 6},
  {SFX_ROOT_GROW, 38, 40, 58, 66, 181, 270, 180, 210, 6},
  {SFX_ROOT_GROW, 6, 68, 74, 86, 0, 65, 75, 150, 18},
  /* Root retracts: descending woody sigh and pull-back. */
  {SFX_ROOT_RETRACT, 0, 42, 62, 50, 181, 280, 220, 240, 8},
  {SFX_ROOT_RETRACT, 22, 46, 52, 42, 181, 260, 180, 210, 8},
  {SFX_ROOT_RETRACT, 0, 60, 82, 66, 0, 70, 85, 140, 12},

  /* Dimling: curious questioning chirp, soft pulsing suck, airy pop. */
  {SFX_DIMLING_CHIRP, 0, 22, 81, 88, 256, 32, 8, 230, 3},
  {SFX_DIMLING_CHIRP, 20, 30, 86, 95, 256, 26, 6, 210, 4},
  {SFX_DIMLING_SUCK, 0, 48, 76, 64, 256, 45, 12, 190, 12},
  {SFX_DIMLING_SUCK, 12, 42, 88, 74, 0, 45, 55, 150, 14},
  {SFX_QUEEN_DRINK, 0, 120, 47, 34, 256, 80, 20, 330, 26},
  {SFX_QUEEN_DRINK, 24, 104, 66, 50, 0, 60, 75, 190, 30},
  {SFX_DIMLING_POP, 0, 14, 72, 92, 256, 65, 5, 310, 1},
  {SFX_DIMLING_POP, 2, 16, 90, 74, 0, 75, 95, 220, 1},

  /* Gnawer: subterranean earth rumble (far, near) and wall breakthrough. */
  {SFX_GNAWER_FAR, 0, 120, 36, 32, 128, 220, 160, 280, 30},
  {SFX_GNAWER_FAR, 20, 95, 56, 52, 0, 85, 95, 210, 25},
  {SFX_GNAWER_NEAR, 0, 85, 42, 36, 128, 280, 190, 380, 12},
  {SFX_GNAWER_NEAR, 10, 65, 72, 62, 0, 80, 95, 340, 8},
  {SFX_GNAWER_NEAR, 36, 45, 68, 56, 0, 85, 100, 290, 6},
  {SFX_GNAWER_BREAK, 0, 130, 40, 24, 128, 360, 140, 560, 2},
  {SFX_GNAWER_BREAK, 0, 110, 82, 54, 0, 95, 120, 480, 2},
  {SFX_GNAWER_BREAK, 16, 85, 64, 48, 707, 220, 40, 320, 2},
  {SFX_GNAWER_BREAK, 38, 75, 74, 58, 0, 90, 110, 310, 6},

  /* Still one: heavy dry stone scraping on stone, stopping abruptly. */
  {SFX_STILL_MOVE, 0, 62, 50, 48, 181, 340, 320, 270, 6},
  {SFX_STILL_MOVE, 0, 58, 74, 68, 0, 55, 60, 260, 6},
  {SFX_STILL_MOVE, 52, 12, 42, 36, 256, 110, 10, 240, 1},

  /* Moth queen: slow velvet wingbeat, haunting ancient call, shimmering dust. */
  {SFX_MOTH_WING, 0, 95, 42, 32, 256, 80, 20, 360, 28},
  {SFX_MOTH_WING, 10, 105, 62, 50, 0, 85, 95, 310, 34},
  {SFX_MOTH_CALL, 0, 280, 69, 73, 256, 42, 16, 260, 65},
  {SFX_MOTH_CALL, 30, 260, 81, 78, 512, 18, 6, 170, 75},
  {SFX_MOTH_CALL, 0, 220, 84, 78, 0, 30, 35, 95, 80},
  {SFX_MOTH_DUST, 0, 110, 100, 92, 896, 80, 6, 155, 4},
  {SFX_MOTH_DUST, 20, 110, 95, 88, 896, 80, 6, 145, 4},
  {SFX_MOTH_DUST, 42, 120, 90, 84, 896, 80, 6, 135, 4},
  {SFX_MOTH_DUST, 0, 130, 104, 88, 0, 45, 55, 140, 30},

  /* Eel, great whale, clerk, listener. */
  {SFX_EEL_GLIDE, 0, 65, 58, 44, 0, 70, 80, 250, 14},
  {SFX_EEL_GLIDE, 0, 55, 46, 36, 256, 70, 15, 220, 12},
  {SFX_EEL_ZAP, 0, 24, 96, 78, 707, 420, 60, 340, 1},
  {SFX_EEL_ZAP, 0, 20, 104, 86, 0, 50, 70, 280, 1},
  {SFX_WHALE_CALL, 0, 680, 38, 43, 256, 55, 22, 340, 180},
  {SFX_WHALE_CALL, 60, 600, 50, 49, 256, 30, 12, 220, 200},
  {SFX_WHALE_CALL, 0, 500, 56, 52, 0, 45, 55, 110, 180},
  {SFX_WHALE_BREACH, 0, 360, 40, 26, 256, 110, 30, 460, 70},
  {SFX_WHALE_BREACH, 20, 380, 66, 48, 0, 95, 110, 380, 90},
  {SFX_CLERK_STEP, 0, 6, 94, 90, 706, 180, 30, 190, 1},
  {SFX_CLERK_STEP, 10, 6, 91, 88, 706, 180, 30, 165, 1},
  {SFX_CLERK_CHIRP, 0, 24, 88, 88, 1024, 130, 10, 190, 1},
  {SFX_CLERK_CHIRP, 14, 34, 93, 93, 1024, 120, 10, 175, 1},
  {SFX_LISTENER_TURN, 0, 140, 47, 50, 256, 75, 25, 270, 35},
  {SFX_LISTENER_TURN, 0, 110, 64, 60, 0, 45, 50, 130, 30},
  {SFX_LISTENER_ECHO, 0, 260, 71, 71, 256, 18, 6, 210, 45},
  {SFX_LISTENER_ECHO, 18, 240, 78, 78, 256, 12, 4, 150, 55},

  /* The eight bells: exact notes of the eight (A4, C#5, F#5, E5, B4, F#3, F#4, D3). */
  {SFX_BELL_0, 0, 440, 69, 69, 706, 160, 14, 235, 1},
  {SFX_BELL_0, 0, 520, 57, 57, 256, 30, 6, 115, 2},
  {SFX_BELL_0, 0, 6, 98, 94, 0, 40, 40, 110, 1},
  {SFX_BELL_1, 0, 440, 73, 73, 706, 155, 12, 230, 1},
  {SFX_BELL_1, 0, 520, 61, 61, 256, 28, 6, 110, 2},
  {SFX_BELL_1, 0, 6, 100, 96, 0, 40, 40, 105, 1},
  {SFX_BELL_2, 0, 440, 78, 78, 706, 140, 10, 220, 1},
  {SFX_BELL_2, 0, 520, 66, 66, 256, 26, 6, 105, 2},
  {SFX_BELL_2, 0, 6, 102, 98, 0, 40, 40, 100, 1},
  {SFX_BELL_3, 0, 440, 76, 76, 706, 145, 10, 225, 1},
  {SFX_BELL_3, 0, 520, 64, 64, 256, 26, 6, 105, 2},
  {SFX_BELL_3, 0, 6, 101, 97, 0, 40, 40, 100, 1},
  {SFX_BELL_4, 0, 460, 71, 71, 706, 155, 12, 235, 1},
  {SFX_BELL_4, 0, 540, 59, 59, 256, 30, 6, 115, 2},
  {SFX_BELL_4, 0, 6, 99, 95, 0, 40, 40, 105, 1},
  {SFX_BELL_5, 0, 560, 54, 54, 706, 175, 16, 245, 2},
  {SFX_BELL_5, 0, 640, 42, 42, 256, 35, 8, 120, 3},
  {SFX_BELL_5, 0, 8, 92, 88, 0, 45, 45, 115, 1},
  {SFX_BELL_6, 0, 480, 66, 66, 706, 160, 14, 235, 1},
  {SFX_BELL_6, 0, 560, 54, 54, 256, 30, 6, 115, 2},
  {SFX_BELL_6, 0, 6, 96, 92, 0, 40, 40, 110, 1},
  {SFX_BELL_7, 0, 620, 50, 50, 706, 170, 16, 250, 2},
  {SFX_BELL_7, 0, 700, 38, 38, 256, 35, 8, 125, 3},
  {SFX_BELL_7, 0, 8, 90, 86, 0, 45, 45, 115, 1},

  /* Brittle crystal singing (4 pitches) and shattering. */
  {SFX_BRITTLE_SING_0, 0, 220, 69, 69, 256, 16, 4, 240, 30},
  {SFX_BRITTLE_SING_0, 0, 220, 81, 81, 256, 8, 3, 130, 40},
  {SFX_BRITTLE_SING_1, 0, 220, 73, 73, 256, 16, 4, 235, 30},
  {SFX_BRITTLE_SING_1, 0, 220, 85, 85, 256, 8, 3, 125, 40},
  {SFX_BRITTLE_SING_2, 0, 220, 76, 76, 256, 16, 4, 230, 30},
  {SFX_BRITTLE_SING_2, 0, 220, 88, 88, 256, 8, 3, 120, 40},
  {SFX_BRITTLE_SING_3, 0, 220, 78, 78, 256, 16, 4, 225, 30},
  {SFX_BRITTLE_SING_3, 0, 220, 90, 90, 256, 8, 3, 120, 40},
  {SFX_BRITTLE_BREAK, 0, 90, 95, 93, 896, 160, 12, 270, 1},
  {SFX_BRITTLE_BREAK, 6, 80, 102, 99, 896, 150, 12, 240, 1},
  {SFX_BRITTLE_BREAK, 13, 70, 88, 86, 896, 140, 12, 220, 1},
  {SFX_BRITTLE_BREAK, 0, 28, 108, 90, 0, 45, 65, 260, 1},

  /* Mechanisms and circuits. */
  {SFX_GATE_OPEN, 0, 140, 36, 44, 128, 260, 180, 320, 16},
  {SFX_GATE_OPEN, 0, 135, 60, 68, 0, 65, 70, 260, 20},
  {SFX_GATE_OPEN, 128, 24, 48, 38, 256, 140, 15, 360, 1},
  {SFX_GATE_CLOSE, 0, 110, 44, 35, 128, 250, 170, 310, 10},
  {SFX_GATE_CLOSE, 0, 105, 66, 56, 0, 65, 75, 240, 14},
  {SFX_GATE_CLOSE, 98, 28, 42, 30, 256, 170, 15, 440, 1},
  {SFX_SWITCH, 0, 10, 82, 74, 706, 210, 30, 280, 1},
  {SFX_SWITCH, 6, 14, 62, 56, 256, 130, 15, 260, 1},
  {SFX_PLATE_DOWN, 0, 18, 52, 44, 256, 140, 15, 360, 1},
  {SFX_PLATE_DOWN, 6, 28, 76, 74, 706, 120, 15, 190, 1},
  {SFX_PLATE_UP, 0, 16, 48, 54, 256, 120, 15, 300, 1},
  {SFX_PLATE_UP, 6, 24, 74, 78, 706, 110, 15, 170, 1},
  {SFX_MOVER, 0, 44, 48, 58, 128, 230, 120, 380, 3},
  {SFX_MOVER, 0, 36, 76, 66, 0, 75, 85, 280, 4},
  {SFX_DRILL, 0, 48, 54, 52, 181, 340, 300, 320, 3},
  {SFX_DRILL, 0, 44, 86, 80, 0, 70, 80, 300, 4},
  {SFX_WHEEL_TURN, 0, 28, 50, 46, 361, 180, 40, 250, 4},
  {SFX_WHEEL_TURN, 10, 20, 68, 62, 0, 80, 90, 170, 4},
  {SFX_WIRE_PULSE, 0, 14, 86, 94, 512, 110, 20, 180, 1},
  {SFX_SPARK, 0, 20, 98, 82, 707, 380, 50, 300, 1},
  {SFX_SPARK, 0, 16, 106, 92, 0, 50, 75, 270, 1},

  /* Elements. */
  {SFX_EMBER_HISS, 0, 85, 96, 82, 0, 60, 80, 280, 4},
  {SFX_EMBER_HISS, 10, 60, 86, 74, 0, 75, 95, 200, 8},
  {SFX_STEAM, 0, 180, 78, 96, 0, 70, 85, 320, 35},
  {SFX_STEAM, 20, 150, 66, 78, 0, 85, 100, 220, 40},
  {SFX_FIRE_IGNITE, 0, 75, 68, 80, 0, 85, 100, 310, 10},
  {SFX_FIRE_IGNITE, 0, 40, 44, 34, 256, 110, 20, 260, 4},
  {SFX_ICE_MELT, 0, 65, 98, 88, 0, 50, 65, 180, 10},
  {SFX_ICE_MELT, 22, 16, 86, 94, 256, 12, 0, 160, 1},
  {SFX_ICE_CRACK, 0, 18, 96, 84, 707, 260, 30, 310, 1},
  {SFX_ICE_CRACK, 4, 38, 88, 86, 896, 130, 10, 230, 1},
  {SFX_ICE_CRACK, 0, 12, 106, 96, 0, 45, 55, 220, 1},
  {SFX_BLAST, 0, 220, 42, 20, 128, 420, 90, 620, 1},
  {SFX_BLAST, 0, 200, 78, 44, 0, 110, 130, 520, 2},
  {SFX_BLAST, 24, 120, 66, 48, 0, 95, 120, 320, 8},

  /* Menus: delicate wooden/glass touches in the game's chord. */
  {SFX_MENU_MOVE, 0, 12, 81, 81, 1024, 70, 5, 145, 1},
  {SFX_MENU_PICK, 0, 50, 73, 73, 1024, 95, 6, 195, 1},
  {SFX_MENU_PICK, 14, 75, 78, 78, 1024, 95, 6, 195, 1},
  {SFX_MENU_BACK, 0, 48, 76, 76, 1024, 85, 6, 180, 1},
  {SFX_MENU_BACK, 14, 65, 71, 71, 1024, 85, 6, 175, 1},
  {SFX_MENU_OPEN, 0, 70, 69, 73, 256, 20, 5, 170, 24},
  {SFX_MENU_OPEN, 0, 55, 80, 90, 0, 55, 65, 120, 24},

  /* The Hush: dry handclap (ROOM_HUSH supplies the hall tail) and choir reset chord. */
  {SFX_CLAP, 0, 4, 93, 88, 0, 55, 65, 420, 1},
  {SFX_CLAP, 2, 5, 98, 90, 0, 70, 85, 340, 1},
  {SFX_CLAP, 0, 5, 68, 64, 256, 35, 8, 150, 1},
  {SFX_CHOIR_FAIL, 0, 140, 71, 69, 256, 22, 6, 170, 14},
  {SFX_CHOIR_FAIL, 18, 160, 66, 64, 256, 18, 4, 155, 18},
  {SFX_CHOIR_FAIL, 36, 180, 57, 54, 256, 14, 4, 140, 22},

  /* Falling through a hole into another world: airy downward rush + resonant drop + crystal glint. */
  {SFX_TRAVEL, 0, 260, 76, 52, 0, 65, 95, 290, 40},
  {SFX_TRAVEL, 12, 290, 54, 42, 256, 28, 6, 230, 36},
  {SFX_TRAVEL, 18, 220, 78, 66, 256, 18, 4, 145, 28},

  /* Free play time-lapse: gentle glassy sky-wheel turn as the hours fly by. */
  {SFX_TIME_TURN, 0, 120, 69, 73, 256, 16, 4, 155, 24},
  {SFX_TIME_TURN, 16, 140, 73, 78, 256, 18, 4, 145, 28},
  {SFX_TIME_TURN, 0, 150, 70, 82, 0, 50, 70, 140, 45},

  /* Drops of light landing: four soft, round glass drops in the home chord (F#m11). */
  {SFX_DROP_0, 0, 82, 69, 69, 256, 14, 2, 130, 5},
  {SFX_DROP_0, 3, 46, 81, 81, 256, 6, 0, 48, 3},
  {SFX_DROP_1, 0, 86, 73, 73, 256, 14, 2, 125, 5},
  {SFX_DROP_1, 3, 48, 85, 85, 256, 6, 0, 44, 3},
  {SFX_DROP_2, 0, 90, 66, 66, 256, 14, 2, 132, 5},
  {SFX_DROP_2, 3, 48, 78, 78, 256, 6, 0, 48, 3},
  {SFX_DROP_3, 0, 80, 76, 76, 256, 12, 2, 120, 5},
  {SFX_DROP_3, 3, 44, 88, 88, 256, 5, 0, 40, 3},

  /* Underwood: light rising back up like a quiet question (0.7 s, softer than drop). */
  {SFX_DROP_RISE, 0, 68, 66, 66, 256, 10, 2, 74, 10},
  {SFX_DROP_RISE, 26, 72, 69, 69, 256, 10, 2, 78, 10},
  {SFX_DROP_RISE, 54, 78, 73, 73, 256, 10, 2, 82, 12},
  {SFX_DROP_RISE, 84, 92, 76, 76, 256, 8, 2, 76, 14},

  /* Great light setting out over the world: slow, large luminous swell overhead. */
  {SFX_CALL_OUT, 0, 340, 54, 54, 256, 36, 10, 210, 62},
  {SFX_CALL_OUT, 18, 360, 61, 61, 256, 26, 8, 175, 70},
  {SFX_CALL_OUT, 42, 340, 69, 73, 256, 16, 4, 145, 75},
  {SFX_CALL_OUT, 0, 260, 66, 76, 0, 55, 75, 130, 80},

  /* Great light arriving: far, soft door of light opening in Dmaj9. */
  {SFX_CALL_LAND, 0, 310, 62, 62, 256, 14, 3, 150, 48},
  {SFX_CALL_LAND, 14, 320, 66, 66, 256, 14, 3, 145, 54},
  {SFX_CALL_LAND, 28, 330, 69, 69, 256, 12, 2, 138, 58},
  {SFX_CALL_LAND, 44, 280, 73, 73, 256, 10, 2, 110, 60},

  /* Sleeping sun asked: crisp crystal touch, then rising luminous answer flying off. */
  {SFX_SUN_ASK, 0, 42, 78, 78, 896, 95, 10, 175, 2},
  {SFX_SUN_ASK, 26, 170, 69, 73, 256, 22, 4, 155, 24},
  {SFX_SUN_ASK, 44, 190, 73, 78, 256, 18, 4, 145, 28},
  {SFX_SUN_ASK, 30, 140, 78, 86, 0, 45, 65, 95, 36},

  /* Lamp-to-lamp: world steps back (quiet inward pull) and short white rush (not a fall). */
  {SFX_LAMP_STEP_BACK, 0, 105, 76, 62, 0, 60, 80, 145, 34},
  {SFX_LAMP_STEP_BACK, 4, 115, 66, 69, 256, 18, 4, 135, 32},
  {SFX_LAMP_RUSH, 0, 128, 70, 88, 0, 50, 70, 210, 18},
  {SFX_LAMP_RUSH, 6, 132, 73, 76, 256, 24, 5, 165, 16},
  {SFX_LAMP_RUSH, 14, 130, 78, 81, 256, 20, 4, 145, 18},

  /* The Listener: calm giant stone-and-breath double heart; 0.43 s closing breath;
   * high hard pick glance; brittle Choir panes chord. */
  {SFX_LISTENER_HEART, 0, 44, 38, 33, 256, 75, 18, 275, 6},
  {SFX_LISTENER_HEART, 2, 40, 54, 48, 0, 75, 90, 145, 10},
  {SFX_LISTENER_HEART, 42, 50, 35, 31, 256, 65, 15, 225, 7},
  {SFX_LISTENER_HEART, 44, 42, 51, 46, 0, 75, 90, 115, 10},
  {SFX_LISTENER_CLOSE, 0, 106, 56, 82, 0, 45, 75, 310, 92},
  {SFX_LISTENER_CLOSE, 0, 106, 41, 49, 256, 85, 140, 245, 94},
  {SFX_LISTENER_GLANCE, 0, 10, 96, 88, 0, 45, 55, 310, 1},
  {SFX_LISTENER_GLANCE, 0, 265, 82, 82, 706, 220, 18, 270, 1},
  {SFX_LISTENER_GLANCE, 2, 220, 91, 91, 896, 140, 10, 185, 1},
  {SFX_PANES_FALL, 0, 130, 78, 78, 896, 145, 10, 210, 1},
  {SFX_PANES_FALL, 11, 135, 76, 76, 896, 140, 10, 195, 1},
  {SFX_PANES_FALL, 22, 145, 73, 73, 896, 135, 10, 190, 1},
  {SFX_PANES_FALL, 34, 160, 69, 69, 896, 130, 10, 185, 1},
  {SFX_PANES_FALL, 0, 55, 102, 84, 0, 55, 75, 220, 2},

  /* The iron hand in the Works: grip, letting go, and hall-wide winding down. */
  {SFX_HAND_GRIP, 0, 22, 42, 36, 256, 145, 25, 360, 1},
  {SFX_HAND_GRIP, 0, 38, 68, 63, 706, 220, 30, 290, 1},
  {SFX_HAND_GRIP, 4, 18, 88, 76, 0, 55, 70, 220, 1},
  {SFX_HAND_RELEASE, 0, 28, 76, 70, 706, 195, 25, 260, 1},
  {SFX_HAND_RELEASE, 10, 42, 52, 57, 361, 120, 20, 240, 2},
  {SFX_HAND_RELEASE, 6, 22, 82, 72, 0, 60, 75, 170, 2},
  {SFX_HAND_WIND_DOWN, 0, 440, 54, 30, 256, 145, 22, 320, 18},
  {SFX_HAND_WIND_DOWN, 0, 390, 66, 42, 706, 160, 18, 215, 22},
  {SFX_HAND_WIND_DOWN, 20, 360, 70, 46, 0, 65, 95, 195, 45},

  /* Piece of the world coming free and floats rising toward lift. */
  {SFX_BODY_FREE, 0, 95, 42, 48, 256, 125, 20, 340, 6},
  {SFX_BODY_FREE, 0, 34, 82, 66, 0, 80, 100, 290, 2},
  {SFX_BODY_FREE, 14, 140, 73, 73, 256, 26, 4, 150, 16},
  {SFX_FLOAT_0, 0, 110, 69, 69, 256, 36, 4, 175, 4},
  {SFX_FLOAT_1, 0, 115, 71, 71, 256, 38, 4, 180, 4},
  {SFX_FLOAT_2, 0, 120, 73, 73, 256, 40, 4, 185, 4},
  {SFX_FLOAT_3, 0, 125, 76, 76, 256, 42, 4, 190, 4},
  {SFX_FLOAT_CARRIES, 0, 190, 66, 66, 256, 26, 4, 165, 8},
  {SFX_FLOAT_CARRIES, 8, 195, 69, 69, 256, 24, 4, 165, 8},
  {SFX_FLOAT_CARRIES, 16, 205, 73, 73, 256, 22, 4, 170, 8},
  {SFX_FLOAT_CARRIES, 24, 220, 78, 78, 256, 20, 4, 175, 10},

  /* Fights in the sandbox. A blow is a gust and then a thud with a crack on it; a glance only
   * rings. */
  {SFX_SWISH, 0, 24, 70, 92, 0, 50, 70, 430, 9},
  {SFX_SWISH, 14, 18, 90, 74, 0, 60, 80, 290, 2},
  {SFX_SWISH_HEAVY, 0, 46, 54, 78, 0, 60, 80, 380, 20},
  {SFX_SWISH_HEAVY, 0, 44, 38, 46, 256, 50, 20, 200, 18},
  {SFX_HIT, 0, 14, 52, 32, 256, 170, 15, 560, 1},
  {SFX_HIT, 0, 10, 88, 66, 0, 90, 110, 420, 1},
  {SFX_HIT, 3, 16, 64, 48, 0, 80, 90, 240, 1},
  {SFX_HIT_HARD, 0, 13, 60, 40, 361, 230, 25, 480, 1},
  {SFX_HIT_HARD, 0, 9, 98, 80, 0, 70, 90, 440, 1},
  {SFX_HIT_HARD, 0, 18, 40, 30, 256, 130, 10, 420, 1},
  {SFX_GLANCE, 0, 60, 96, 95, 706, 260, 20, 300, 1},
  {SFX_GLANCE, 0, 44, 101, 101, 896, 180, 10, 190, 1},
  {SFX_GLANCE, 0, 8, 106, 90, 0, 40, 60, 330, 1},
  {SFX_COUNTER, 0, 150, 85, 85, 706, 240, 14, 330, 1},
  {SFX_COUNTER, 3, 130, 92, 92, 706, 200, 12, 250, 1},
  {SFX_COUNTER, 0, 20, 46, 28, 256, 190, 10, 560, 1},
  {SFX_DODGE, 0, 34, 86, 62, 0, 60, 90, 470, 6},
  {SFX_GATHERED, 0, 50, 85, 85, 896, 100, 8, 200, 1},
  {SFX_GATHERED, 9, 60, 90, 90, 896, 90, 6, 200, 1},
  {SFX_BOW_DRAW, 0, 72, 48, 61, 181, 260, 190, 230, 14},
  {SFX_BOW_DRAW, 0, 66, 78, 89, 0, 42, 44, 140, 20},
  {SFX_BOW_LOOSE, 0, 22, 55, 51, 256, 210, 30, 430, 1},
  {SFX_BOW_LOOSE, 1, 26, 94, 76, 0, 60, 80, 260, 2},
  {SFX_ARROW_HIT, 0, 11, 62, 52, 361, 170, 20, 380, 1},
  {SFX_ARROW_HIT, 3, 26, 74, 74, 361, 90, 10, 130, 1},
  {SFX_THUMP, 0, 60, 40, 22, 128, 260, 40, 640, 1},
  {SFX_THUMP, 0, 50, 72, 46, 0, 110, 130, 460, 1},
  {SFX_THUMP, 12, 60, 60, 50, 0, 90, 110, 240, 6},

  /* Skitter: clicks that come faster until it leaps. */
  {SFX_SKITTER_SIGN, 0, 7, 84, 82, 361, 170, 30, 260, 1},
  {SFX_SKITTER_SIGN, 34, 7, 87, 85, 361, 170, 30, 280, 1},
  {SFX_SKITTER_SIGN, 60, 7, 90, 88, 361, 180, 30, 300, 1},
  {SFX_SKITTER_SIGN, 80, 7, 93, 91, 361, 190, 30, 320, 1},
  {SFX_SKITTER_SIGN, 95, 24, 96, 103, 361, 210, 90, 320, 2},
  {SFX_SKITTER_LEAP, 0, 26, 100, 84, 0, 60, 90, 330, 2},
  {SFX_SKITTER_LEAP, 0, 10, 90, 78, 361, 180, 20, 260, 1},
  /* Gloomling: like a finger on a glass that is empty. */
  {SFX_GLOOM_SIGN, 0, 134, 50, 69, 256, 60, 20, 330, 40},
  {SFX_GLOOM_SIGN, 20, 114, 57, 76, 512, 40, 60, 180, 60},
  {SFX_GLOOM_DART, 0, 52, 60, 88, 0, 70, 90, 420, 6},
  {SFX_GLOOM_DART, 0, 44, 69, 45, 256, 80, 20, 260, 3},
  /* Puffcap: small, round and offended. */
  {SFX_PUFF_CROSS, 0, 20, 62, 55, 256, 130, 60, 330, 2},
  {SFX_PUFF_CROSS, 30, 26, 64, 52, 256, 150, 60, 350, 2},
  {SFX_PUFF_CROSS, 0, 16, 84, 76, 0, 60, 70, 150, 3},
  {SFX_PUFF_AIR, 0, 40, 60, 88, 256, 50, 10, 360, 3},
  {SFX_PUFF_AIR, 10, 90, 92, 80, 0, 40, 60, 210, 8},
  {SFX_PUFF_BURST, 0, 14, 80, 40, 256, 160, 10, 520, 1},
  {SFX_PUFF_BURST, 0, 60, 88, 60, 0, 110, 130, 520, 1},
  {SFX_PUFF_BURST, 10, 50, 74, 58, 0, 80, 100, 250, 5},
  /* Nightwing: lower, rounder rising cry one looks up for, without piercing highs. */
  {SFX_WING_CRY, 0, 175, 57, 69, 256, 38, 12, 310, 34},
  {SFX_WING_CRY, 8, 165, 64, 76, 256, 18, 6, 150, 48},
  {SFX_WING_CRY, 90, 85, 72, 79, 0, 55, 65, 110, 35},
  {SFX_WING_DIVE, 0, 200, 62, 92, 0, 60, 60, 400, 120},
  {SFX_WING_DIVE, 0, 190, 57, 74, 256, 40, 80, 170, 110},
  /* Spindle: glass. */
  {SFX_SPINDLE_EYE, 0, 156, 74, 98, 896, 14, 34, 260, 60},
  {SFX_SPINDLE_EYE, 0, 156, 62, 86, 256, 20, 10, 200, 70},
  {SFX_SPINDLE_BOLT, 0, 60, 98, 74, 896, 120, 20, 330, 1},
  {SFX_SPINDLE_BOLT, 0, 30, 100, 78, 0, 50, 70, 200, 2},
  /* Clodder: heavy felt subterranean rumble and shifting earth/stone as it rises. */
  {SFX_CLOD_RISE, 0, 310, 28, 34, 256, 85, 50, 640, 48},
  {SFX_CLOD_RISE, 0, 300, 42, 48, 0, 95, 110, 580, 44},
  {SFX_CLOD_RISE, 80, 75, 38, 30, 181, 210, 50, 480, 6},
  {SFX_CLOD_RISE, 175, 95, 35, 26, 181, 230, 45, 520, 6},
  {SFX_CLOD_RISE, 140, 130, 56, 46, 0, 85, 105, 360, 18},
  {SFX_CLOD_ARMS, 0, 150, 38, 55, 181, 330, 260, 400, 30},
  {SFX_CLOD_ARMS, 0, 150, 58, 76, 0, 50, 60, 260, 40},
  {SFX_CLOD_SLAM, 0, 110, 38, 20, 128, 340, 60, 590, 1},
  {SFX_CLOD_SLAM, 0, 90, 76, 46, 0, 110, 130, 480, 1},
  {SFX_CLOD_SLAM, 20, 160, 62, 72, 0, 80, 90, 240, 30},
  /* Thornback. */
  {SFX_THORN_SNORT, 0, 60, 44, 33, 128, 300, 160, 440, 5},
  {SFX_THORN_SNORT, 0, 56, 72, 60, 0, 90, 110, 360, 5},
  {SFX_THORN_SNORT, 84, 80, 47, 32, 128, 340, 160, 480, 5},
  {SFX_THORN_SNORT, 84, 74, 76, 60, 0, 90, 110, 400, 5},
  {SFX_THORN_CRASH, 0, 100, 42, 22, 128, 360, 60, 600, 1},
  {SFX_THORN_CRASH, 0, 40, 74, 60, 361, 240, 40, 410, 1},
  {SFX_THORN_CRASH, 0, 90, 86, 56, 0, 100, 130, 480, 1},
  {SFX_THORN_CRASH, 30, 40, 66, 58, 361, 210, 40, 280, 1},
  /* Gnawer: three short notes behind its teeth. */
  {SFX_GNAW_LAUGH, 0, 14, 74, 78, 256, 160, 60, 260, 2},
  {SFX_GNAW_LAUGH, 20, 14, 77, 81, 256, 160, 60, 260, 2},
  {SFX_GNAW_LAUGH, 40, 24, 81, 74, 256, 170, 60, 270, 2},
  {SFX_MOB_BURSTS, 0, 14, 58, 82, 256, 90, 5, 330, 1},
  {SFX_MOB_BURSTS, 0, 40, 92, 66, 0, 90, 120, 380, 1},
  {SFX_MOB_BURSTS, 8, 60, 90, 78, 896, 70, 6, 120, 2},
  /* A nest: something turns over in something wet, twice. */
  {SFX_NEST, 0, 60, 40, 50, 128, 200, 90, 380, 16},
  {SFX_NEST, 0, 60, 62, 54, 0, 80, 100, 260, 18},
  {SFX_NEST, 88, 80, 43, 56, 128, 230, 90, 440, 18},
  {SFX_NEST, 88, 80, 66, 52, 0, 80, 100, 300, 20},
  {SFX_WHISTLE, 0, 46, 88, 95, 256, 12, 4, 330, 5},
  {SFX_WHISTLE, 0, 46, 100, 104, 0, 24, 24, 110, 5},
  {SFX_WHISTLE, 56, 96, 95, 90, 256, 12, 4, 330, 5},
  {SFX_WHISTLE, 56, 90, 104, 102, 0, 24, 24, 100, 5},
  /* Those of one land each. */
  {SFX_STILL_RAISE, 0, 200, 40, 59, 181, 330, 320, 420, 20},
  {SFX_STILL_RAISE, 0, 200, 66, 80, 0, 50, 60, 330, 30},
  {SFX_FURROW_RUNS, 0, 190, 52, 58, 0, 90, 110, 430, 50},
  {SFX_FURROW_RUNS, 0, 180, 31, 35, 128, 260, 200, 280, 50},
  {SFX_FURROW_TURNS, 0, 190, 58, 84, 0, 90, 110, 430, 70},
  {SFX_FURROW_TURNS, 0, 190, 32, 45, 128, 280, 220, 380, 60},
  {SFX_FURROW_BREAKS, 0, 110, 88, 60, 0, 110, 130, 600, 2},
  {SFX_FURROW_BREAKS, 0, 100, 42, 26, 128, 340, 120, 560, 2},
  {SFX_FURROW_BREAKS, 6, 110, 58, 47, 256, 210, 90, 300, 14},
  {SFX_SHARD_CURLS, 0, 170, 74, 91, 896, 90, 180, 240, 40},
  {SFX_SHARD_CURLS, 0, 170, 46, 58, 181, 300, 240, 300, 30},
  {SFX_SHARD_SHOTS, 0, 60, 98, 88, 896, 180, 20, 400, 1},
  {SFX_SHARD_SHOTS, 3, 60, 91, 82, 896, 160, 20, 330, 1},
  {SFX_SHARD_SHOTS, 0, 40, 104, 84, 0, 60, 90, 430, 1},
  {SFX_ICE_SNORT, 0, 80, 96, 80, 0, 70, 100, 420, 6},
  {SFX_ICE_SNORT, 0, 90, 62, 50, 256, 150, 60, 320, 8},
  {SFX_ICE_SNORT, 20, 90, 90, 86, 896, 60, 10, 140, 8},
  {SFX_ICE_RUN, 0, 14, 74, 60, 361, 170, 30, 380, 1},
  {SFX_ICE_RUN, 26, 14, 76, 62, 361, 170, 30, 380, 1},
  {SFX_ICE_RUN, 52, 14, 75, 61, 361, 170, 30, 380, 1},
  {SFX_ICE_RUN, 78, 14, 77, 63, 361, 170, 30, 380, 1},
  {SFX_ICE_STAMP, 0, 70, 44, 26, 128, 300, 60, 640, 1},
  {SFX_ICE_STAMP, 0, 110, 102, 80, 0, 60, 90, 430, 2},
  {SFX_ICE_STAMP, 14, 130, 93, 84, 896, 170, 20, 300, 2},
  {SFX_BOG_CURLS, 0, 120, 48, 60, 256, 180, 120, 340, 24},
  {SFX_BOG_CURLS, 0, 120, 74, 86, 0, 80, 100, 220, 40},
  {SFX_BOG_SNAP, 0, 24, 56, 34, 256, 200, 20, 600, 1},
  {SFX_BOG_SNAP, 0, 50, 82, 56, 0, 110, 130, 460, 1},
  /* Those of the Hollow. */
  {SFX_HOUND_BARK, 0, 20, 62, 48, 256, 260, 90, 460, 1},
  {SFX_HOUND_BARK, 0, 18, 80, 62, 0, 90, 110, 320, 1},
  {SFX_HOUND_BARK, 30, 22, 60, 46, 256, 260, 90, 430, 1},
  {SFX_HOUND_SIGN, 0, 126, 36, 58, 256, 300, 260, 400, 14},
  {SFX_HOUND_SIGN, 0, 126, 62, 84, 0, 50, 60, 230, 30},
  {SFX_HOUND_BITE, 0, 40, 66, 50, 256, 280, 60, 460, 2},
  {SFX_HOUND_BITE, 0, 40, 92, 70, 0, 80, 100, 380, 3},
  {SFX_SLAG_LADLE, 0, 60, 70, 82, 706, 230, 90, 300, 12},
  {SFX_SLAG_LADLE, 0, 180, 40, 52, 128, 280, 220, 360, 40},
  {SFX_SLAG_LADLE, 60, 120, 76, 92, 0, 60, 80, 260, 30},
  {SFX_SLAG_THROWS, 0, 90, 60, 44, 706, 260, 30, 460, 1},
  {SFX_SLAG_THROWS, 0, 100, 66, 88, 0, 80, 100, 430, 14},
  {SFX_SLAG_LIFTS, 0, 160, 42, 58, 706, 200, 120, 400, 24},
  {SFX_SLAG_LIFTS, 0, 160, 34, 40, 128, 320, 260, 380, 24},
  /* Wisp-mother and wisps: slow, low, breathy luminous presence without sweeping warbles. */
  {SFX_WISP_TOLL, 0, 290, 47, 48, 256, 22, 8, 240, 110},
  {SFX_WISP_TOLL, 20, 270, 54, 54, 256, 14, 5, 185, 120},
  {SFX_WISP_TOLL, 10, 280, 62, 65, 0, 65, 75, 175, 120},
  {SFX_WISP_BORN, 0, 110, 61, 61, 896, 42, 6, 190, 16},
  {SFX_WISP_BORN, 30, 120, 66, 66, 896, 38, 6, 185, 18},
  {SFX_WISP_BORN, 62, 140, 69, 69, 896, 34, 6, 180, 20},
  {SFX_WISP_BORN, 0, 150, 60, 56, 0, 65, 75, 140, 45},
  {SFX_WISP_DIMS, 0, 280, 52, 49, 256, 24, 6, 235, 36},
  {SFX_WISP_DIMS, 16, 280, 45, 42, 256, 20, 5, 220, 48},
  {SFX_WISP_DIMS, 0, 260, 62, 50, 0, 70, 85, 170, 40},
  {SFX_WISP_SIGN, 0, 115, 73, 74, 896, 36, 14, 210, 34},
  {SFX_WISP_SIGN, 10, 105, 66, 66, 256, 18, 8, 150, 38},
  {SFX_CHOIR_LOW, 0, 260, 45, 45, 256, 60, 90, 380, 60},
  {SFX_CHOIR_LOW, 0, 260, 52, 52, 256, 50, 80, 300, 70},
  {SFX_CHOIR_LOW, 0, 260, 33, 33, 128, 90, 60, 300, 60},
  {SFX_CHOIR_HIGH, 0, 260, 76, 76, 256, 30, 50, 330, 60},
  {SFX_CHOIR_HIGH, 0, 260, 81, 81, 256, 26, 44, 280, 70},
  {SFX_CHOIR_HIGH, 0, 260, 88, 88, 256, 16, 24, 190, 80},
  {SFX_SAIL_CREAKS, 0, 70, 56, 68, 181, 300, 220, 330, 8},
  {SFX_SAIL_CREAKS, 72, 60, 60, 73, 181, 300, 220, 350, 8},
  {SFX_SAIL_CREAKS, 0, 150, 78, 92, 0, 70, 90, 260, 60},
  {SFX_ECHO_FORMS, 0, 220, 74, 50, 256, 40, 120, 300, 90},
  {SFX_ECHO_FORMS, 0, 220, 92, 70, 0, 40, 50, 170, 100},
  {SFX_ECHO_LIFTS, 0, 116, 57, 74, 256, 50, 120, 330, 70},
  {SFX_ECHO_LIFTS, 0, 116, 64, 80, 0, 40, 40, 200, 80},
  /* Additional sandbox combat, body, and creature voices. */
  {SFX_SPEAR_THRUST, 0, 16, 86, 104, 0, 34, 48, 390, 3},
  {SFX_SPEAR_THRUST, 2, 14, 72, 60, 361, 130, 20, 280, 1},
  {SFX_HIT_STONE, 0, 12, 42, 32, 256, 160, 15, 480, 1},
  {SFX_HIT_STONE, 0, 14, 90, 72, 0, 60, 85, 470, 1},
  {SFX_HIT_STONE, 2, 24, 76, 72, 706, 210, 25, 280, 1},
  {SFX_PLAYER_HURT, 0, 24, 48, 28, 256, 200, 20, 560, 1},
  {SFX_PLAYER_HURT, 0, 18, 82, 58, 0, 95, 115, 420, 1},
  {SFX_PLAYER_HURT, 4, 26, 62, 50, 181, 140, 30, 240, 2},
  {SFX_HEARTBEAT, 0, 36, 36, 28, 256, 65, 12, 420, 4},
  {SFX_HEARTBEAT, 2, 28, 52, 44, 0, 85, 100, 140, 6},
  {SFX_HEARTBEAT, 46, 40, 34, 26, 256, 55, 10, 320, 5},
  {SFX_HEARTBEAT, 48, 28, 48, 42, 0, 85, 100, 110, 6},
  {SFX_LANTERN_SIGN, 0, 55, 86, 78, 896, 80, 15, 240, 8},
  {SFX_LANTERN_SIGN, 42, 65, 80, 92, 896, 95, 20, 270, 12},
  {SFX_LANTERN_SIGN, 10, 120, 52, 76, 0, 65, 85, 310, 70},
  /* Sandbox fixtures, crafting, food, and weather. */
  {SFX_DOOR_OPEN, 0, 48, 52, 61, 181, 300, 220, 250, 8},
  {SFX_DOOR_OPEN, 0, 14, 78, 72, 361, 140, 20, 240, 1},
  {SFX_DOOR_OPEN, 12, 32, 70, 78, 0, 60, 75, 130, 8},
  {SFX_DOOR_CLOSE, 0, 34, 60, 50, 181, 260, 180, 200, 6},
  {SFX_DOOR_CLOSE, 22, 18, 46, 34, 256, 150, 15, 420, 1},
  {SFX_DOOR_CLOSE, 24, 14, 76, 64, 0, 75, 90, 260, 1},
  {SFX_CHEST_OPEN, 0, 12, 82, 86, 706, 200, 30, 220, 1},
  {SFX_CHEST_OPEN, 6, 46, 50, 62, 181, 280, 190, 270, 10},
  {SFX_CHEST_OPEN, 14, 24, 68, 76, 0, 65, 80, 140, 6},
  {SFX_CHEST_CLOSE, 0, 26, 58, 46, 361, 170, 25, 340, 2},
  {SFX_CHEST_CLOSE, 14, 18, 42, 32, 256, 160, 15, 440, 1},
  {SFX_CHEST_CLOSE, 18, 16, 80, 72, 706, 190, 25, 220, 1},
  {SFX_KILN_USE, 0, 95, 58, 76, 0, 80, 105, 320, 18},
  {SFX_KILN_USE, 10, 70, 42, 34, 256, 120, 30, 240, 12},
  {SFX_KILN_USE, 36, 40, 92, 84, 0, 50, 70, 190, 4},
  {SFX_CRAFT, 0, 14, 58, 50, 361, 150, 20, 320, 1},
  {SFX_CRAFT, 18, 16, 64, 58, 361, 140, 18, 340, 1},
  {SFX_CRAFT, 20, 28, 76, 76, 1024, 80, 8, 180, 1},
  {SFX_CRAFT_FORGE, 0, 95, 81, 80, 706, 240, 18, 310, 1},
  {SFX_CRAFT_FORGE, 0, 18, 48, 36, 256, 140, 15, 340, 1},
  {SFX_CRAFT_FORGE, 16, 75, 96, 82, 0, 55, 75, 220, 4},
  {SFX_EAT, 0, 18, 86, 74, 0, 75, 100, 310, 2},
  {SFX_EAT, 0, 12, 54, 46, 361, 130, 20, 210, 1},
  {SFX_EAT, 34, 20, 84, 70, 0, 80, 105, 320, 2},
  {SFX_EAT, 34, 12, 52, 44, 361, 120, 20, 200, 1},
  {SFX_EAT, 66, 22, 48, 36, 256, 45, 5, 190, 4},
  {SFX_DRINK, 0, 30, 62, 74, 256, 30, 8, 220, 6},
  {SFX_DRINK, 26, 34, 65, 79, 256, 28, 6, 230, 6},
  {SFX_DRINK, 44, 95, 81, 86, 896, 65, 6, 175, 10},
  {SFX_DRINK, 10, 55, 84, 94, 0, 55, 70, 140, 12},
  {SFX_THUNDER, 0, 90, 72, 46, 0, 90, 120, 440, 6},
  {SFX_THUNDER, 12, 340, 38, 22, 128, 320, 110, 540, 24},
  {SFX_THUNDER, 40, 460, 52, 34, 0, 95, 125, 420, 45},
  {SFX_THUNDER, 210, 480, 34, 20, 128, 260, 90, 380, 60},
  /* Dedicated sandbox voices: nightwing idle, skitter clicks/rasp, Dynamo stepped machine. */
  {SFX_WING_VOICE, 0, 95, 62, 67, 256, 24, 8, 250, 26},
  {SFX_WING_VOICE, 68, 110, 67, 60, 256, 20, 6, 210, 24},
  {SFX_WING_VOICE, 0, 115, 72, 68, 0, 50, 60, 85, 35},
  {SFX_SKITTER_VOICE, 0, 7, 74, 70, 361, 160, 25, 250, 1},
  {SFX_SKITTER_VOICE, 16, 6, 71, 68, 361, 150, 25, 210, 1},
  {SFX_SKITTER_VOICE, 28, 8, 73, 69, 361, 165, 25, 230, 1},
  {SFX_SKITTER_VOICE, 4, 34, 82, 74, 0, 70, 85, 195, 4},
  {SFX_DYNAMO_DOWN, 0, 105, 45, 44, 128, 140, 90, 320, 12},
  {SFX_DYNAMO_DOWN, 0, 16, 64, 58, 706, 180, 25, 220, 1},
  {SFX_DYNAMO_DOWN, 96, 114, 40, 39, 128, 130, 85, 300, 10},
  {SFX_DYNAMO_DOWN, 96, 18, 60, 54, 706, 190, 25, 240, 1},
  {SFX_DYNAMO_DOWN, 200, 130, 35, 34, 128, 120, 70, 280, 10},
  {SFX_DYNAMO_DOWN, 200, 24, 54, 46, 706, 200, 30, 260, 1},
  {SFX_DYNAMO_DOWN, 316, 145, 30, 29, 128, 90, 30, 250, 14},
  {SFX_DYNAMO_DOWN, 316, 36, 48, 40, 706, 210, 30, 280, 1},
  {SFX_DYNAMO_DOWN, 320, 120, 68, 52, 0, 65, 85, 170, 12},
  {SFX_DYNAMO_SHIFT, 0, 85, 38, 38, 128, 160, 100, 320, 8},
  {SFX_DYNAMO_SHIFT, 0, 20, 58, 52, 706, 220, 30, 280, 1},
  {SFX_DYNAMO_SHIFT, 78, 110, 43, 43, 128, 170, 90, 340, 8},
  {SFX_DYNAMO_SHIFT, 78, 24, 65, 62, 706, 210, 30, 270, 1},
  {SFX_DYNAMO_SHIFT, 120, 70, 60, 50, 0, 70, 90, 190, 10},
  {SFX_DYNAMO_CHARGE, 0, 64, 50, 50, 128, 150, 110, 250, 10},
  {SFX_DYNAMO_CHARGE, 56, 72, 57, 57, 128, 160, 120, 270, 8},
  {SFX_DYNAMO_CHARGE, 18, 95, 76, 80, 0, 45, 55, 160, 20},

  /* Ambient room events. */
  {AMB_CRICKET, 0, 8, 105, 105, 256, 30, 10, 75, 1},
  {AMB_CRICKET, 14, 8, 105, 105, 256, 30, 10, 75, 1},
  {AMB_CRICKET, 28, 8, 105, 105, 256, 30, 10, 65, 1},
  {AMB_WAVE, 0, 650, 64, 54, 0, 85, 95, 140, 260},
  {AMB_DRIP, 0, 12, 84, 96, 256, 10, 0, 160, 1},
  {AMB_DRIP, 20, 20, 93, 99, 256, 5, 0, 65, 1},
  {AMB_WOOD_CREAK, 0, 120, 49, 52, 181, 380, 290, 110, 40},
  {AMB_WOOD_CREAK, 45, 75, 53, 50, 181, 340, 260, 85, 22},
  {AMB_CAVE_DRIP, 0, 16, 80, 94, 256, 14, 0, 180, 1},
  {AMB_CAVE_DRIP, 26, 26, 90, 98, 256, 6, 0, 75, 1},
  {AMB_DEEP_SWELL, 0, 700, 46, 40, 0, 60, 70, 125, 300},
  {AMB_GUST, 0, 850, 64, 72, 0, 60, 85, 155, 380},
  {AMB_ROPE_CREAK, 0, 95, 56, 60, 181, 320, 260, 95, 30},
  {AMB_CLOCK_TICK, 0, 6, 93, 92, 361, 240, 90, 120, 1},
  {AMB_RELAY, 0, 8, 88, 86, 706, 220, 30, 110, 1},
  {AMB_RELAY, 18, 6, 84, 82, 706, 190, 25, 90, 1},
  {AMB_PIPE_HISS, 0, 260, 92, 84, 0, 50, 65, 105, 80},
  {AMB_CRYSTAL_PING, 0, 240, 90, 90, 896, 60, 4, 85, 2},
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

/* Acoustic properties and steady ambient noise of a room. */
struct RoomKind {
  int delay[4];                      /* half-rate FDN delay lengths (< 2048) */
  int gain;                          /* feedback Q15 */
  int damp;                          /* lowpass damping Q15 */
  int wet;                           /* echo return level Q12 */
  int bed;                           /* BED_* steady noise type */
  int bed_hz;                        /* center frequency of bed noise */
  int bed_level;                     /* steady bed amplitude (0..4096) */
};
#define BED_NONE 0
#define BED_SEA 1                    /* slow ocean wash swelling in and out */
#define BED_CAVERN 2                 /* very low quiet underground air */
#define BED_WIND 3                   /* wandering open-air wind */
#define BED_HALL 4                   /* subtle machine hall air + distant hum */
#define BED_COLD 5                   /* thin high cold crystal air */

static struct RoomKind rooms[ROOMS] = {
  /* ROOM_ISLAND */    {{467, 619, 773, 941},   22500, 13000, 2900, BED_SEA,    460,  58},
  /* ROOM_UNDERWOOD */ {{887, 1129, 1423, 1759}, 26400, 14500, 4096, BED_CAVERN, 280,  26},
  /* ROOM_SEA_CAVE */  {{1033, 1327, 1609, 1931},27600, 18500, 4400, BED_SEA,    360,  44},
  /* ROOM_DRIFT */     {{757, 1013, 1303, 1621}, 25000, 21000, 3800, BED_WIND,   620,  54},
  /* ROOM_WORKS */     {{613, 829, 1063, 1319},  24800, 19500, 3700, BED_HALL,   500,  36},
  /* ROOM_HUSH */      {{1277, 1559, 1811, 2029},29600, 20500, 4800, BED_NONE,     0,   0},
  /* ROOM_RIND */      {{1187, 1483, 1747, 1999},28400, 23000, 4400, BED_COLD,  1100,  24},
  /* ROOM_SMALL */     {{197, 263, 353, 439},    19800, 11000, 2600, BED_NONE,     0,   0}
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
  {ROOM_ISLAND, AMB_CRICKET, 1600, 4400, 115},
  {ROOM_ISLAND, AMB_WAVE, 3800, 7800, 145},
  {ROOM_UNDERWOOD, AMB_DRIP, 1600, 4200, 125},
  {ROOM_UNDERWOOD, AMB_WOOD_CREAK, 4500, 11000, 130},
  {ROOM_SEA_CAVE, AMB_CAVE_DRIP, 1600, 4000, 118},
  {ROOM_SEA_CAVE, AMB_DEEP_SWELL, 6000, 14000, 140},
  {ROOM_DRIFT, AMB_GUST, 2600, 6500, 160},
  {ROOM_DRIFT, AMB_ROPE_CREAK, 5500, 13000, 125},
  {ROOM_WORKS, AMB_CLOCK_TICK, 1600, 4200, 65},
  {ROOM_WORKS, AMB_RELAY, 4500, 10500, 125},
  {ROOM_WORKS, AMB_PIPE_HISS, 7000, 16000, 115},
  {ROOM_RIND, AMB_CRYSTAL_PING, 5000, 14000, 115},
  {ROOM_SMALL, AMB_WOOD_CREAK, 7000, 18000, 90},
  {-1, 0, 0, 0, 0}
};
#define ROOM_EVENTS 16

/* Precomputed wavetables and half-rate phase-step table (octave from MIDI 96). */
static int sine[WAVE_SIZE];
static int wave_reed[WAVE_SIZE];
static int wave_hum[WAVE_SIZE];
static int wave_bow[WAVE_SIZE];
static int pitch_table[49];

static struct Voice voices[NOTES];
static struct Run runs[RUNS];

/* Continuous hum state. */
static struct Tone hum_tone[HUMS][2];
static struct Pole hum_band[HUMS];
static int hum_near[HUMS];
static int hum_level[HUMS];
static int hum_last_hz[HUMS];
static int hum_last_bw[HUMS];

/* Room reverb and ambience state. */
static struct Room room;
static int room_kind = -1;
static int room_wet;
static int event_at[ROOM_EVENTS];
static struct Tone bed_tone;
static struct Pole bed_band;
static int bed_level;
static int bed_hum;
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
  int world;
};

static struct Piece* piece;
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
  p = fx_clamp(p, 0, 127 * 256);
  int octave = p / 3072;
  int in = p - octave * 3072;
  int i = in >> 6;
  int v = pitch_table[i] + ((pitch_table[i + 1] - pitch_table[i]) >> 6) * (in & 63);
  return octave > 8 ? v << (octave - 8) : v >> (8 - octave);
}

/* Uniform integer in 0..n-1. */
static int pick(int n){ return (int)((fx_rand(&chance) >> 8) % (unsigned)n); }

/* Scale a wavetable so its peak matches target amplitude (~32000). */
static void normalize_wave(int* w, int peak_target){
  int top = 1;
  for (int i = 0; i < WAVE_SIZE; i++){
    int v = fx_abs(w[i]);
    if (v > top) top = v;
  }
  for (int i = 0; i < WAVE_SIZE; i++) w[i] = w[i] * peak_target / top;
}

/* Build the four deterministic wavetables from fx_sin(). */
static void init_waves(void){
  for (int i = 0; i < WAVE_SIZE; i++){
    int s1 = fx_clamp(fx_sin(i * 4) >> 1, -32767, 32767);
    int s2 = fx_clamp(fx_sin((i * 8) & ANGLE_MASK) >> 1, -32767, 32767);
    int s3 = fx_clamp(fx_sin((i * 12) & ANGLE_MASK) >> 1, -32767, 32767);
    int s4 = fx_clamp(fx_sin((i * 16) & ANGLE_MASK) >> 1, -32767, 32767);
    int s5 = fx_clamp(fx_sin((i * 20) & ANGLE_MASK) >> 1, -32767, 32767);
    int s6 = fx_clamp(fx_sin((i * 24) & ANGLE_MASK) >> 1, -32767, 32767);
    sine[i] = s1;
    /* Wood reed: odd-harmonic warm clarinet/pipe color. */
    wave_reed[i] = s1 + (s2 * 14) / 100 + (s3 * 28) / 100 + (s4 * 5) / 100 + (s5 * 8) / 100;
    /* Closed-mouth hum: warm vocal fundamental + mellow 2nd/3rd formants. */
    wave_hum[i] = s1 + (s2 * 42) / 100 + (s3 * 15) / 100 + (s4 * 4) / 100;
    /* Low bowed string: smooth saw-like warm string spectrum. */
    wave_bow[i] = s1 + (s2 * 48) / 100 + (s3 * 26) / 100 + (s4 * 13) / 100 + (s5 * 6) / 100 + (s6 * 2) / 100;
  }
  normalize_wave(wave_reed, 32000);
  normalize_wave(wave_hum, 32000);
  normalize_wave(wave_bow, 32000);
}

int synth_init(void){
  int bytes = 0;
  if (g_sin[ANGLE_QUARTER] == 0) fx_init();
  music = (struct MusicFile*)plat_map_file("/geode2/data/music.dat", &bytes);
  if (!music || music->magic != MUSIC_MAGIC) return -1;
  init_waves();
  /* MIDI 96 (C7 = 2093.005 Hz) at 12.5 kHz, stepping by 1/48 octave. */
  int v = 719150878;
  for (int i = 0; i < 49; i++){
    pitch_table[i] = v;
    v += MULH(v, 62471733);
  }
  synth_room(ROOM_UNDERWOOD);
  synth_levels(6, 6);
  return 0;
}

void synth_levels(int m, int effects){
  static int percent[9] = {0, 8, 18, 32, 50, 74, 100, 122, 142};
  m = fx_clamp(m, 0, 8);
  effects = fx_clamp(effects, 0, 8);
  music_gain = percent[m] * 11200 / 100;
  effect_gain = percent[effects] * 14500 / 100;
}

/* ---- Music and moment voices ------------------------------------------- */

/* High-register FM brightness rolloff so sidebands stay under Nyquist (6.25 kHz). */
static int brightness(struct Sound* s, int pitch){
  int over = pitch / 256 - s->top;
  if (over <= 0) return 4096;
  if (over >= 36) return 512;
  return 4096 * 12 / (12 + over * 2);
}

/* Wavetable pointer for an instrument, or 0 for two-operator FM. */
static int* wave_for(struct Sound* s){
  if (s->wave_id == WAVE_REED) return wave_reed;
  if (s->wave_id == WAVE_HUM) return wave_hum;
  if (s->wave_id == WAVE_BOW) return wave_bow;
  return 0;
}

/* Allocate a voice (or steal the quietest released voice) and start a note. */
static struct Voice* strike(struct Sound* s, int pitch, int loud, int time, int bend, int layer){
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
  v->age = 0;
  v->tone.level = 0;
  v->tone.phase = 0;
  v->tone.mphase = 0;
  v->tone.step = pitch_step(pitch);
  v->tone.mstep = fx_mul(v->tone.step, s->ratio << 8);
  v->tone.depth = ((s->index0 * INDEX_ONE / 100 * (128 + (loud >> 1))) >> 8) * v->bright >> 12;
  return v;
}

/* Render all active music and moment voices into music_out (layers >= 0) and
 * moment_out (layer < 0) so moments stay unducked while music steps back. */
static void render_voices(int* music_out, int* moment_out){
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
    int goal = MULH(v->level, v->loud);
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
    if (s->wobble && v->age > 35){
      int ramp = fx_min(v->age - 35, 90);
      int depth = s->wobble * ramp / 90;
      p += (fx_sin(v->age * 82) * depth) >> 16;
      moved = 1;
    }
    v->age++;
    if (moved){
      v->tone.step = pitch_step(p);
      v->tone.mstep = fx_mul(v->tone.step, s->ratio << 8);
    }
    v->tone.depth -= MULH(v->tone.depth - (s->index1 * INDEX_ONE / 100 * v->bright >> 12), s->dull);
    v->tone.slope = (goal - v->tone.level) / HALF_BLOCK;
    int* dst = v->layer >= 0 ? music_out : moment_out;
    if (v->wave) mix_wave(dst, HALF_BLOCK, &v->tone, v->wave);
    else mix_tone(dst, HALF_BLOCK, &v->tone, sine);
  }
}

/* Trigger a score note in layer k (or -1 for a moment, resolving world flags). */
static void play_note(struct Note* n, int k, int world){
  int inst = n->sound;
  int base = n->pitch;
  if (k < 0 && world >= 0 && world <= 8){
    if (n->spare & NOTE_WORLD_INST) inst = world_inst[world];
    if (n->spare & NOTE_WORLD_PITCH) base = world_note[world] + (base - 60);
  }
  if (inst < 0 || inst >= INST_COUNT) return;
  int pitch = base * 256 + ((int)n->shift - 128) * 4;
  int bend = ((int)n->bend - 128) * 256;
  struct Sound* s = &sounds[inst];
  if (s->twin){
    strike(s, pitch - s->twin, n->loud, n->time, bend, k);
    strike(s, pitch + s->twin, n->loud, n->time, bend, k);
  } else strike(s, pitch, n->loud, n->time, bend, k);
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
  now = 0;
  if (n < 1 || n >= PIECES || !music->piece[n].tracks) return;
  piece = &music->piece[n];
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
  now = 0;
  after = n;
  wanted = -1;
  wait = n >= 1 && n < PIECES && music->piece[n].tracks ? music->piece[n].lead + 1 : 90;
}

void synth_layers(int mask){
  wanted = mask;
  if (!piece) return;
  for (int k = 0; k < TRACKS; k++) layer_goal[k] = (mask >> k) & 1 ? 4096 : 0;
}

int synth_music_blocks(void){ return now; }

void synth_moment(int moment, int world){
  if (!music || moment < 1 || moment >= MOMENTS) return;
  struct MomentScore* ms = &music->moment[moment];
  if (ms->blocks <= 0) return;
  int is_long = moment == MOMENT_SUN || moment == MOMENT_HEART ||
    moment == MOMENT_SAND_HEART || moment == MOMENT_SAND_GATE || moment == MOMENT_SAND_STAR;
  struct MomentCursor* mc = is_long ? &moment_long : &moment_short;
  mc->score = ms;
  mc->next = music->note + ms->first;
  mc->left = ms->count;
  mc->now = 0;
  mc->world = fx_clamp(world, 0, 8);
}

/* Advance one moment cursor by a block; returns whether it is still active. */
static int step_moment(struct MomentCursor* mc){
  if (!mc->score) return 0;
  while (mc->left > 0 && mc->next->at <= mc->now){
    struct Note* n = mc->next++;
    mc->left--;
    play_note(n, -1, mc->world);
  }
  if (++mc->now >= mc->score->blocks){
    mc->score = 0;
    return 0;
  }
  return 1;
}

/* Advance the active piece and both moment cursors by one 4 ms block. */
static void conduct(void){
  step_moment(&moment_long);
  step_moment(&moment_short);
  if (wait > 0){
    if (--wait == 0) begin_piece(after);
    return;
  }
  if (!piece) return;
  int going = 0;
  for (int k = 0; k < piece->tracks; k++){
    struct Track* t = &piece->track[k];
    struct Cursor* c = &cursor[k];
    if (layer_gain[k] < layer_goal[k]) layer_gain[k] = fx_min(layer_gain[k] + layer_step, layer_goal[k]);
    else if (layer_gain[k] > layer_goal[k]) layer_gain[k] = fx_max(layer_gain[k] - layer_step, layer_goal[k]);
    if (c->done) continue;
    going = 1;
    int heard = layer_gain[k] > 0 || layer_goal[k] > 0;
    while (c->left > 0 && c->next->at <= c->now){
      struct Note* n = c->next++;
      c->left--;
      if (heard) play_note(n, k, 0);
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
  return (sound >= SFX_BELL_0 && sound <= SFX_BRITTLE_SING_3) ||
    (sound >= SFX_MENU_MOVE && sound <= SFX_MENU_OPEN) ||
    (sound >= SFX_DROP_0 && sound <= SFX_LAMP_RUSH) ||
    (sound >= SFX_FLOAT_0 && sound <= SFX_FLOAT_CARRIES) ||
    sound == SFX_CHOIR_FAIL || sound == SFX_TRAVEL || sound == SFX_TIME_TURN ||
    sound == SFX_LISTENER_GLANCE || sound == SFX_PANES_FALL ||
    sound == AMB_CRYSTAL_PING;
}

void synth_effect(int sound, int loud){
  if (loud <= 0) return;
  loud = fx_clamp(loud, 0, 255);
  int shift = 0;
  if (!tuned_effect(sound)){
    shift = (int)(fx_rand(&chance) & 255) - 128;
    if (sound >= SFX_STEP_GRASS && sound <= SFX_STEP_WATER) shift = shift * 3 / 2;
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

/* Render all active effect parts into out. */
static void render_effects(int* out){
  int buf[HALF_BLOCK];
  for (int i = 0; i < RUNS; i++){
    struct Run* r = &runs[i];
    struct Part* l = r->part;
    if (!l) continue;
    int time = fx_max(l->time, 2);
    int t = r->age++ - l->delay;
    if (t < 0) continue;
    if (t > time){
      r->part = 0;
      continue;
    }
    int attack = fx_max(l->attack, 1);
    int pitch = l->from * 256 + (l->to - l->from) * 256 * t / time + r->shift;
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
      r->tone.mstep = fx_mul(step, l->ratio << 8);
      r->tone.depth = index * INDEX_ONE / 100;
      r->tone.slope = slope;
      mix_tone(out, HALF_BLOCK, &r->tone, sine);
    } else {
      int f = fx_min(MULH(step, RATE / 2) * 2, 11500);
      mix_band(&r->band, f, fx_max(f * index / 100, 60));
      seed = mix_noise(buf, HALF_BLOCK, seed, r->tone.level, slope);
      r->tone.level += slope * HALF_BLOCK;
      mix_pole_add(out, buf, HALF_BLOCK, &r->band);
    }
  }
}

/* ---- Continuous hums --------------------------------------------------- */

void synth_hum(int which, int near){
  if (which >= 0 && which < HUMS) hum_near[which] = fx_clamp(near, 0, 255);
}

/* Render a two-tone continuous hum (FM oscillators at pitches p0 and p1). */
static void hum_pair(int* out, int i, int p0, int p1, int ratio, int depth, int goal){
  for (int k = 0; k < 2; k++){
    struct Tone* t = &hum_tone[i][k];
    t->step = pitch_step(k ? p1 : p0);
    t->mstep = fx_mul(t->step, ratio << 8);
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
  int f = fx_clamp(hz * 2, 120, 11000);
  int bw = fx_clamp(width * 2, 80, 9000);
  if (f != hum_last_hz[i] || bw != hum_last_bw[i]){
    hum_last_hz[i] = f;
    hum_last_bw[i] = bw;
    mix_band(&hum_band[i], f, bw);
  }
  mix_pole_add(out, buf, HALF_BLOCK, &hum_band[i]);
}

/* Exact MIDI pitches of the eight bell hums (A4, C#5, F#5, E5, B4, F#3, F#4, D3). */
static short bell_hum_midi[8] = {69, 73, 78, 76, 71, 54, 66, 50};

/* Update and render all continuous proximity and pitched hums. */
static void render_hums(int* out){
  for (int i = 0; i < HUMS; i++){
    int goal = (hum_near[i] * hum_near[i]) >> 4;
    int step = i == HUM_FAN ? 30 : 14;
    if (goal > hum_level[i] + step) hum_level[i] += step;
    else if (goal < hum_level[i] - step) hum_level[i] -= step;
    else hum_level[i] = goal;
    if (!hum_level[i] && !hum_tone[i][0].level && !hum_tone[i][1].level) continue;
    /* Gentle slow modulation using geode2's 4096-angle Q16 fx_sin(). */
    int drift = fx_sin((tick * 3 + i * 517) & ANGLE_MASK) >> 6;   /* +-1024 */
    int level = hum_level[i];
    if (i == HUM_WATER){
      hum_noise(out, i, 960 + drift / 4, 520, (level * (2600 + drift / 2) >> 12) << 8);
    } else if (i == HUM_FALL){
      hum_noise(out, i, 520 + drift / 8, 680, (level * (3200 + drift / 4) >> 12) << 8);
    } else if (i == HUM_WIND){
      int gust = fx_sin((tick * 2 + 700) & ANGLE_MASK) >> 6;
      hum_noise(out, i, 460 + gust / 5, 360, (level * fx_clamp(2400 + gust, 500, 3800) >> 12) << 8);
    } else if (i == HUM_FIRE){
      int crack = fx_sin((tick * 19) & ANGLE_MASK) >> 7;
      hum_noise(out, i, 320 + crack, 420, (level * fx_clamp(2400 + crack, 1200, 3600) >> 12) << 8);
    } else if (i == HUM_FAN){
      /* HUM_FAN: soft, low, slowly-beating ship whirr with negligible energy
       * above 2 kHz; rises gently in pitch and fullness with ship speed. */
      int beat = fx_sin((tick * 11 + 210) & ANGLE_MASK) >> 6;     /* +-1024, ~4.2 Hz */
      int base = 35 * 256 + (level >> 2);                         /* ~62..78 Hz by speed */
      int amp = ((level * (3400 + (beat >> 1))) >> 12) * 14 << 3;
      hum_pair(out, i, base, base + 12 * 256 + 22, 256, 22 * INDEX_ONE / 100, amp);
    } else if (i == HUM_WHEEL){
      int turn = fx_sin((tick * 5) & ANGLE_MASK) >> 4;            /* +-4096, ~3.3 s */
      int swell = (level * (5400 + turn)) >> 13;
      hum_pair(out, i, 30 * 256, 42 * 256 + 6, 256, 110 * INDEX_ONE / 100 + turn * 3, swell * 28 << 3);
    } else if (i == HUM_ENGINE){
      int chug = fx_sin((tick * 16) & ANGLE_MASK) >> 5;           /* +-2048 */
      hum_pair(out, i, 37 * 256 - 6, 44 * 256 + 6, 128, 130 * INDEX_ONE / 100 + chug * 3, ((level * (3200 + chug)) >> 12) * 30 << 3);
    } else if (i == HUM_SUN){
      /* HUM_SUN: sleeping crystal sun overhead, warm breathing glassy fifth
       * (F#4 and C#5 slightly detuned) beating slowly in the dark. */
      int breath = 3400 + (drift >> 1);
      hum_pair(out, i, 66 * 256, 73 * 256 + 5, 256, INDEX_ONE / 22, ((level * breath) >> 12) * 24 << 3);
    } else if (i >= HUM_BELL_0 && i <= HUM_BELL_7){
      /* Soft closed-mouth pitched hum for sleeping suns and lit Choir bells. */
      int bi = i - HUM_BELL_0;
      int midi = bell_hum_midi[bi];
      int weight = midi < 60 ? 34 : 24;
      struct Tone* t = &hum_tone[i][0];
      t->step = pitch_step(midi * 256 + (drift >> 7));
      t->slope = (((level * (3600 + drift / 4) >> 12) * weight << 3) - t->level) / HALF_BLOCK;
      mix_wave(out, HALF_BLOCK, t, wave_hum);
      if (!level && !t->slope) t->level = 0;
    } else if (i == HUM_MOTE){
      /* HUM_MOTE: delicate high crystalline shimmer when standing near a mote. */
      hum_pair(out, i, 81 * 256, 88 * 256 + 3, 256, INDEX_ONE / 36, level * 13 << 3);
    } else if (i == HUM_RAIN){
      /* HUM_RAIN: crisp high pattering rain overhead, distinct from deep waterfall. */
      int patter = fx_sin((tick * 23 + 310) & ANGLE_MASK) >> 7;
      hum_noise(out, i, 1650 + patter, 1100, (level * fx_clamp(2500 + patter * 2, 1400, 3600) >> 12) << 8);
    } else if (i == HUM_EMBER_SEA){
      /* HUM_EMBER_SEA: deep slow molten rumble (noise on slot 0, low pulse on slot 1). */
      int boil = fx_sin((tick * 7 + 190) & ANGLE_MASK) >> 6;
      hum_noise(out, i, 185 + boil / 6, 160, (level * fx_clamp(3000 + boil, 1600, 4096) >> 12) << 8);
      struct Tone* t = &hum_tone[i][1];
      int goal1 = ((level * (2600 + boil / 2)) >> 12) * 24 << 3;
      t->step = pitch_step(33 * 256 + (boil >> 5));
      t->mstep = fx_mul(t->step, 128 << 8);
      t->depth = 110 * INDEX_ONE / 100;
      t->slope = (goal1 - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
      if (!goal1 && !t->slope) t->level = 0;
    } else {
      /* HUM_GLOW_VINE: quiet luminous harmonic shimmer in Hollow glow forests. */
      int sway = 2800 + (drift >> 1);
      hum_pair(out, i, 76 * 256, 83 * 256 + 4, 256, INDEX_ONE / 28, ((level * sway) >> 12) * 14 << 3);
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
  if (kind < 0 || kind >= ROOMS || kind == room_kind) return;
  struct RoomKind* k = &rooms[kind];
  int same = room_kind >= 0 && k->delay[0] == rooms[room_kind].delay[0];
  room_kind = kind;
  room.gain = k->gain;
  room.damp = k->damp;
  if (!same){
    for (int i = 0; i < 4; i++){
      room.delay[i] = k->delay[i];
      room.low[i] = 0;
      for (int j = 0; j < ROOM_LINE; j++) room.line[i][j] = 0;
    }
    room_wet = 0;
  }
  deal_events();
}

/* Set the active ambience mask (AMBIENCE_*), rescheduling random room events whenever AMBIENCE_EVENTS is re-enabled. */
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
    int w = fx_sin((tick * 2) & ANGLE_MASK) >> 4;                 /* ~8.2 s wave */
    goal = (goal * fx_clamp(2400 + w / 3, 900, 4096)) >> 12;
  } else if (k->bed == BED_WIND){
    int w = (fx_sin((tick * 2) & ANGLE_MASK) >> 5) + (fx_sin((tick * 5 + 900) & ANGLE_MASK) >> 6);
    goal = (goal * fx_clamp(2500 + w, 500, 4096)) >> 12;
  }
  return goal;
}

/* Render the current room's steady ambient bed into out. */
static void render_bed(int* out){
  struct RoomKind* k = &rooms[room_kind];
  int hz = k->bed_hz;
  if (k->bed == BED_WIND) hz += fx_sin((tick * 1 + 400) & ANGLE_MASK) >> 9;
  int buf[HALF_BLOCK];
  int level = bed_level << 12;
  int slope = (level - bed_tone.level) / HALF_BLOCK;
  seed = mix_noise(buf, HALF_BLOCK, seed, bed_tone.level, slope);
  bed_tone.level += slope * HALF_BLOCK;
  if (!level && !slope) bed_tone.level = 0;
  int f = fx_clamp(hz * 2, 120, 11000);
  int bw = fx_clamp(hz * (k->bed == BED_WIND ? 3 : 2), 80, 9000);
  if (f != bed_last_hz || bw != bed_last_bw){
    bed_last_hz = f;
    bed_last_bw = bw;
    mix_band(&bed_band, f, bw);
  }
  mix_pole_add(out, buf, HALF_BLOCK, &bed_band);
  if (k->bed == BED_HALL){
    /* Quiet distant mechanical drone in the machine hall. */
    bed_tone.step = pitch_step(42 * 256);
    bed_tone.mstep = bed_tone.step;
    bed_tone.depth = 120 * INDEX_ONE / 100;
    int hum_goal = bed_level * 48 << 3;
    int was = bed_hum;
    bed_hum += (hum_goal - bed_hum) >> 4;
    struct Tone t = bed_tone;
    t.level = was;
    t.slope = (bed_hum - was) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &t, sine);
    bed_tone.phase = t.phase;
    bed_tone.mphase = t.mphase + 5;
  }
}

/* True if any effect, continuous hum, or ambient bed needs mixing this block. */
static int effects_busy(void){
  for (int i = 0; i < RUNS; i++) if (runs[i].part) return 1;
  for (int i = 0; i < HUMS; i++){
    if (hum_near[i] || hum_level[i] || hum_tone[i][0].level || hum_tone[i][1].level) return 1;
  }
  return bed_level > 0 || bed_tone.level || bed_hum > 0;
}

/* ---- Master block synthesis -------------------------------------------- */

void synth_block(short* pcm){
  int full[BLOCK];
  int half[HALF_BLOCK];
  int send[HALF_BLOCK];
  int part[BLOCK];
  int mom[HALF_BLOCK];
  tick++;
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

  /* Music and moments; long moments gently duck background music. */
  int duck_goal = moment_long.score ? moment_long.score->duck : 4096;
  duck += duck_goal < duck ? -fx_min(duck - duck_goal, 18) : fx_min(duck_goal - duck, 8);
  render_voices(part, mom);
  int mgain = (music_gain * duck) >> 12;
  mix_add(half, part, HALF_BLOCK, mgain);
  mix_add(send, part, HALF_BLOCK, (mgain * 5) >> 3);
  /* Moments play at full music level with lush cathedral reverb send. */
  mix_add(half, mom, HALF_BLOCK, music_gain);
  mix_add(send, mom, HALF_BLOCK, (music_gain * 6) >> 3);

  /* Effects, continuous hums, and ambient room bed. */
  if (effects_busy()){
    mix_clear(part, HALF_BLOCK);
    if (bed_level > 0 || bed_tone.level || bed_hum > 0) render_bed(part);
    render_effects(part);
    render_hums(part);
    mix_add(half, part, HALF_BLOCK, effect_gain);
    /* In The Hush, effects feed deeply into the cathedral echo so sound maps the room. */
    int esend = room_kind == ROOM_HUSH ? (effect_gain * 7) >> 3 : (effect_gain * 4) >> 3;
    mix_add(send, part, HALF_BLOCK, esend);
  }

  /* Room reverberation. */
  int wet_goal = rooms[room_kind].wet;
  room_wet += wet_goal < room_wet ? -fx_min(room_wet - wet_goal, 64) : fx_min(wet_goal - room_wet, 24);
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
