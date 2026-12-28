/* Core audio synthesizer for SKYFORGE 2; see audio.h and mix.h.
 *
 * Generates 4 ms blocks (BLOCK = 100 samples at 25 kHz mono 16-bit PCM).
 * Flight slipstream, music, water, slope slides, effects, jet engines, and
 * Doppler craft run at half rate (12.5 kHz, 50 samples/block) and upsample via
 * mix_up_set(); radio lines from voice.dat decode at 12.5 kHz, upsample 2x,
 * and filter directly at 25 kHz.
 *
 * Designed for low CPU load on Dioptase core 0 (<= 1/4 core at peak combat)
 * and clean dynamics (hard ceiling below -1 dBFS). */
#include "mix.h"
#include "audio.h"
#include "cover.h"

/* Provided by the platform layer (plat.c on guest, listen.c on host). */
void* plat_map_file(char* name, int* bytes);
void plat_log(char* fmt, int* args);

#define NOTES 24                     /* concurrent melodic/chord music voices */
#define DRUMS 6                      /* concurrent hand-drum / percussion voices */
#define RUNS 24                      /* concurrent one-shot effect parts */
#define BUBBLES 8                    /* concurrent liquid water bubble/drop voices */
#define INDEX_ONE 20861              /* FM depth per radian of phase deviation */
#define HALF_IN(ms) (2147483647 / (ms) / 1000 * 5545)
#define UNIT28 268435456             /* 1.0 for voice envelopes */
#define NOTE_QUIET 4200              /* voice culling floor */
#define LOUDEST 116000000            /* soft limiter ceiling (~-1.2 dBFS) */
#define FADE_BLOCKS 400              /* default layer fade time: 1.6 s */

/* Wave selector for SKYFORGE 2 musical instruments. */
#define WAVE_FM 0
#define WAVE_GLASS_BOW 1
#define WAVE_WOOD 2
#define WAVE_SHELL 3
#define WAVE_BOX_STR 4
#define WAVE_BOX_BASS 5
#define WAVE_VOICES 6
#define WAVE_VILLAGE 7
#define WAVE_SPRING 8
#define WAVE_BRASS 9

/* Basic integer helpers portable across bcc and host gcc. */
static int s_abs(int a){ return a < 0 ? -a : a; }
static int s_min(int a, int b){ return a < b ? a : b; }
static int s_max(int a, int b){ return a > b ? a : b; }
static int s_clamp(int a, int lo, int hi){ return a < lo ? lo : a > hi ? hi : a; }

/* Fixed-point 16.16 multiply matching fx_mul on both bcc and gcc. */
static int s_mul16(int a, int b){
  return (int)(((unsigned)MIX_MULH(a, b) << 16) | ((unsigned)(a * b) >> 16));
}

/* Deterministic xorshift32 PRNG for organic grains, bubbles, and bells. */
static unsigned s_rand(unsigned* st){
  unsigned v = *st;
  if (v == 0) v = 2463534242u;
  v ^= v << 13;
  v ^= v >> 17;
  v ^= v << 5;
  *st = v;
  return v;
}

/* ---- Precomputed wavetables and pitch table ---------------------------- */

static int sine[WAVE_SIZE];
static int wave_glass_bow[WAVE_SIZE];
static int wave_wood[WAVE_SIZE];
static int wave_shell[WAVE_SIZE];
static int wave_box_str[WAVE_SIZE];
static int wave_box_bass[WAVE_SIZE];
static int wave_voices[WAVE_SIZE];
static int wave_village[WAVE_SIZE];
static int wave_spring[WAVE_SIZE];
static int wave_brass[WAVE_SIZE];
static int pitch_table[49];

/* Scale a wavetable so its peak matches peak_target. */
static void normalize_wave(int* w, int peak_target){
  int top = 1;
  for (int i = 0; i < WAVE_SIZE; i++){
    int v = s_abs(w[i]);
    if (v > top) top = v;
  }
  for (int i = 0; i < WAVE_SIZE; i++) w[i] = w[i] * peak_target / top;
}

/* Build deterministic wavetables for glass, wood, shell, box string, voices, and spring. */
static void init_waves(void){
  for (int i = 0; i < WAVE_SIZE; i++){
    int s1 = s_clamp(mix_sin(i * 4) >> 1, -32767, 32767);
    int s2 = s_clamp(mix_sin((i * 8) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s3 = s_clamp(mix_sin((i * 12) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s4 = s_clamp(mix_sin((i * 16) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s5 = s_clamp(mix_sin((i * 20) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s6 = s_clamp(mix_sin((i * 24) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s7 = s_clamp(mix_sin((i * 28) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    sine[i] = s1;

    /* Bowed glass: pure crystal fundamental + delicate airy 3rd and 5th sheen. */
    wave_glass_bow[i] = s1 + (s2 * 10) / 100 + (s3 * 16) / 100 + (s5 * 6) / 100;

    /* Hollow wood resonator: warm round fundamental + woody 3rd/4th knock. */
    wave_wood[i] = s1 + (s2 * 18) / 100 + (s3 * 22) / 100 + (s4 * 12) / 100;

    /* Blown shell / conch: warm hollow odd-leaning reed-brass bloom. */
    wave_shell[i] = s1 + (s2 * 26) / 100 + (s3 * 44) / 100 + (s4 * 16) / 100
      + (s5 * 14) / 100 + (s6 * 5) / 100;

    /* String stretched over a wooden box: taut bright twang with rich mid-overtones. */
    wave_box_str[i] = s1 + (s2 * 58) / 100 + (s3 * 42) / 100 + (s4 * 26) / 100
      + (s5 * 18) / 100 + (s6 * 10) / 100 + (s7 * 6) / 100;

    /* Low plucked box bass: warm deep fundamental + woody 2nd/3rd. */
    wave_box_bass[i] = s1 + (s2 * 44) / 100 + (s3 * 22) / 100 + (s4 * 9) / 100;

    /* Distant small voices ("oo/ah" airy far-off choir): mellow smooth rolloff. */
    wave_voices[i] = s1 + (s2 * 36) / 100 + (s3 * 24) / 100 + (s4 * 11) / 100 + (s5 * 4) / 100;

    /* Village small choir ("ah/la"): slightly brighter modal vocal presence. */
    wave_village[i] = s1 + (s2 * 48) / 100 + (s3 * 30) / 100 + (s4 * 16) / 100 + (s5 * 7) / 100;

    /* Clockwork tine / plucked spring: bright metallic harmonic chime. */
    wave_spring[i] = s1 + (s2 * 24) / 100 + (s3 * 34) / 100 + (s5 * 22) / 100 + (s7 * 14) / 100;

    /* Arcade brass synth: punchy bright saw-horn harmonic stack for war & race themes. */
    wave_brass[i] = s1 + (s2 * 70) / 100 + (s3 * 54) / 100 + (s4 * 38) / 100
      + (s5 * 26) / 100 + (s6 * 16) / 100 + (s7 * 9) / 100;
  }
  normalize_wave(wave_glass_bow, 32000);
  normalize_wave(wave_wood, 32000);
  normalize_wave(wave_shell, 32000);
  normalize_wave(wave_box_str, 32000);
  normalize_wave(wave_box_bass, 32000);
  normalize_wave(wave_voices, 32000);
  normalize_wave(wave_village, 32000);
  normalize_wave(wave_spring, 32000);
  normalize_wave(wave_brass, 32000);
}

/* Half-rate phase step for pitch in 1/256 MIDI semitones. */
static int pitch_step(int p){
  p = s_clamp(p, 0, 127 * 256);
  int octave = p / 3072;
  int in = p - octave * 3072;
  int i = in >> 6;
  int v = pitch_table[i] + ((pitch_table[i + 1] - pitch_table[i]) >> 6) * (in & 63);
  return octave > 8 ? v << (octave - 8) : v >> (8 - octave);
}

/* Half-rate phase step for frequency in 1/16 Hz (hz16 = Hz * 16).
 * 2^32 / (12500 * 16) = 21474.83648 -> hz16 * 21475. */
static int hz16_step(int hz16){
  hz16 = s_clamp(hz16, 16, 96000);
  return hz16 * 21475;
}

/* ---- Music instruments, voices, drums, and cursors --------------------- */

struct Sound {
  int ratio;                         /* FM ratio (256 = 1:1) */
  int index0;                        /* initial FM index in 1/100 rad */
  int index1;                        /* sustained FM index in 1/100 rad */
  int dull;                          /* FM decay rate */
  int attack;                        /* attack blocks (4 ms) */
  int decay;                         /* sustain approach rate */
  int sustain;                       /* sustain level in Q28 */
  int release;                       /* release rate */
  int level;                         /* base level (4096 = full scale) */
  int twin;                          /* twin detune in 1/256 semitones */
  int wobble;                        /* delayed vibrato depth */
  int top;                           /* MIDI note for brightness rolloff */
  int wave_id;                       /* WAVE_* */
};

static struct Sound sounds[INST_COUNT] = {
  /* 0  INST_GLASS_BOW */     {256,   0,   0, HALF_IN(320),  38, HALF_IN(2800),220000000, HALF_IN(480), 300,  7, 10, 96, WAVE_GLASS_BOW},
  /* 1  INST_GLASS_STRUCK */  {706, 115,   8, HALF_IN(140),   1, HALF_IN(560),         0, HALF_IN(340), 470,  0,  0, 92, WAVE_FM},
  /* 2  INST_WOOD_MARIMBA */  {1024, 52,   4, HALF_IN(55),    1, HALF_IN(190),         0, HALF_IN(110), 560,  0,  0, 94, WAVE_FM},
  /* 3  INST_WOOD_BASS */     {256,   0,   0, HALF_IN(180),   2, HALF_IN(460), 145000000, HALF_IN(180), 610,  0,  0, 74, WAVE_WOOD},
  /* 4  INST_SHELL_HORN */    {256,   0,   0, HALF_IN(240),  16, HALF_IN(1800),205000000, HALF_IN(280), 390,  6, 14, 88, WAVE_SHELL},
  /* 5  INST_SHELL_FLUTE */   {256,  42,  14, HALF_IN(140),   8, HALF_IN(1400),195000000, HALF_IN(220), 420,  5, 16, 96, WAVE_FM},
  /* 6  INST_BOX_STRING */    {256,   0,   0, HALF_IN(160),   1, HALF_IN(290),         0, HALF_IN(130), 520,  3,  0, 94, WAVE_BOX_STR},
  /* 7  INST_BOX_BASS */      {256,   0,   0, HALF_IN(180),   1, HALF_IN(360),  95000000, HALF_IN(150), 600,  0,  0, 72, WAVE_BOX_BASS},
  /* 8  INST_VOICES_FAR */    {256,   0,   0, HALF_IN(320),  48, HALF_IN(3600),225000000, HALF_IN(520), 275, 11, 14, 90, WAVE_VOICES},
  /* 9  INST_VOICES_VILLAGE */{256,   0,   0, HALF_IN(280),  26, HALF_IN(2400),215000000, HALF_IN(380), 310,  9, 14, 92, WAVE_VILLAGE},
  /* 10 INST_SAND_DRUM_LOW */ {256,   0,   0, HALF_IN(70),    1, HALF_IN(120),         0, HALF_IN(80),  720,  0,  0, 96, WAVE_FM},
  /* 11 INST_SAND_DRUM_MID */ {256,   0,   0, HALF_IN(65),    1, HALF_IN(100),         0, HALF_IN(70),  620,  0,  0, 96, WAVE_FM},
  /* 12 INST_WOOD_CLACK */    {640, 120,  12, HALF_IN(30),    1, HALF_IN(55),          0, HALF_IN(40),  520,  0,  0, 96, WAVE_FM},
  /* 13 INST_SAND_SHAKER */   {256,   0,   0, HALF_IN(50),    1, HALF_IN(55),          0, HALF_IN(45),  430,  0,  0, 96, WAVE_FM},
  /* 14 INST_GLASS_HARP */    {512,  70,   6, HALF_IN(180),   1, HALF_IN(760),         0, HALF_IN(420), 410,  4,  0, 98, WAVE_FM},
  /* 15 INST_CLOCK_SPRING */  {256,   0,   0, HALF_IN(140),   1, HALF_IN(240),         0, HALF_IN(160), 470,  0,  0, 96, WAVE_SPRING},
  /* 16 INST_BRASS */         {256,   0,   0, HALF_IN(140),   3, HALF_IN(900), 210000000, HALF_IN(140), 415,  5,  8, 92, WAVE_BRASS},
  /* 17 INST_SNARE */         {256,   0,   0, HALF_IN(40),    1, HALF_IN(65),          0, HALF_IN(45),  650,  0,  0, 96, WAVE_FM}
};

/* A note of the music that sounds. Pitches in 1/256 semitones, times in blocks of 4 ms, level with 2^28 as full scale.
 * The voice is free while sound is NULL. */
struct Voice {
  struct Sound* sound;
  struct Tone tone;
  int* wave;
  int pitch;
  int target;
  int bend;
  int bending;
  int left;
  int rising;
  int level;
  int loud;
  int bright;
  int layer;                         /* 0..TRACKS-1 for piece layer, -1..-8 for village 0..7 */
  int flags;
  int age;
};

/* A stroke on a drum or shaker; dur and age in blocks. */
struct Drum {
  int kind;                          /* 0 = free, else INST_SAND_DRUM_LOW..INST_SAND_SHAKER */
  int age;
  int dur;
  int loud;
  int pitch;
  int layer;
  struct Tone tone;
  struct Pole band;
};

/* Where a track is being read: the next note, how many are left, the block of the track that comes now. */
struct Cursor {
  struct Note* next;
  int left;
  int now;
  int done;
};

/* ---- One-shot effects and water bubbles -------------------------------- */

/* One layer of an effect; an effect is made of all rows with its number. It glides from one MIDI pitch to another (for
 * noise: the middle of the band) while its index goes from index0 to index1. Times in blocks of 4 ms. */
struct Part {
  int sound;
  int delay;
  int time;
  int from;
  int to;
  int ratio;                         /* 0 = bandpass noise, else FM ratio */
  int index0;
  int index1;
  int level;
  int attack;
};

/* A layer that sounds now; age counts from the call, so the layer's delay is still in it. Free while part is NULL. */
struct Run {
  struct Part* part;
  int age;
  int loud;
  int shift;
  struct Tone tone;
  struct Pole band;
};

/* Upward-chirping liquid bubble / droplet oscillator for organic water sound. */
struct DropBubble {
  int active;
  int age;
  int dur;
  int f_start;                       /* Hz */
  int f_end;                         /* Hz */
  int amp;                           /* peak Q12 */
  struct Tone tone;
};

/* Internal-only SFX IDs triggered inside synth.c (by DROP_CLAW, high-sky chime,
 * and ENG_BOOST onset), kept out of public audio.h while preserving identical sound. */
#define SFX_INT_CLAW_CRACK 72
#define SFX_INT_SKY_BELL 73
#define SFX_INT_BOOST_CRACK 74
#define SFX_TOTAL 75

/* ---- Effect recipes for active SFX_* and internal accents -------------- */

static struct Part parts[] = {
  /* 1 SFX_BREATH: boost air impulse. */
  {SFX_BREATH,  0,105, 40, 52,   0,  80,105, 420, 14},
  {SFX_BREATH,  4, 95, 58, 70,   0,  65, 95, 295, 16},
  {SFX_BREATH,  0, 72, 42, 48, 256,  16,  4, 165, 12},

  /* 2 SFX_ROLL: quick air slice + wingtip whip. */
  {SFX_ROLL,  0, 44, 60, 76,   0,  55, 85, 360, 5},
  {SFX_ROLL, 14, 52, 76, 54,   0,  65, 95, 290, 6},
  {SFX_ROLL,  6, 36, 72, 78, 256,  14,  4, 110, 8},

  /* 3 SFX_DROP_FALL: airy falling rush. */
  {SFX_DROP_FALL, 0,130, 74, 56,   0,  42, 68, 290, 14},
  {SFX_DROP_FALL, 4,120, 72, 54, 256,   8,  2,  95, 18},

  /* 4 SFX_DROP_SAND: heavy earth thud + cascading rain of grit. */
  {SFX_DROP_SAND,  0, 44, 38, 20, 128, 175, 25, 620, 1},
  {SFX_DROP_SAND,  0, 48, 56, 38,   0,  90,115, 480, 2},
  {SFX_DROP_SAND, 14,165, 84, 74,   0,  75,110, 320, 14},
  {SFX_DROP_SAND, 36,155, 90, 80,   0,  70,100, 260, 22},

  /* 5 SFX_DROP_WATER: heavy plunge + wide splash spray. */
  {SFX_DROP_WATER,  0, 38, 42, 24, 256, 130, 18, 520, 1},
  {SFX_DROP_WATER,  4,115, 76, 90,   0,  72,105, 560, 3},
  {SFX_DROP_WATER, 16,135, 86, 72,   0,  78,112, 390, 10},
  {SFX_DROP_WATER,  6, 22, 56, 63, 256,  14,  3, 220, 2},

  /* 6 SFX_DROP_SHELL: sharp brittle mineral/carapace clack + hollow ring. */
  {SFX_DROP_SHELL,  0, 22, 80, 72, 706, 230, 28, 520, 1},
  {SFX_DROP_SHELL,  0, 65, 64, 63, 361,  85, 10, 380, 1},
  {SFX_DROP_SHELL,  2, 40, 88, 74,   0,  58, 84, 340, 1},

  /* Internal (DROP_CLAW): deep seismic fracture crack + massive sub punch. */
  {SFX_INT_CLAW_CRACK,  0, 18, 92, 66, 706, 340, 50, 740, 1},
  {SFX_INT_CLAW_CRACK,  0, 68, 40, 17, 128, 300, 45, 860, 1},
  {SFX_INT_CLAW_CRACK,  0, 56, 84, 50,   0,  78,112, 680, 1},
  {SFX_INT_CLAW_CRACK,  8, 82, 66, 46, 706, 240, 35, 480, 1},
  {SFX_INT_CLAW_CRACK, 18,125, 74, 54,   0,  82,108, 360, 6},

  /* 7 SFX_WALL_BREAK: earthen dam or barrier giving way. */
  {SFX_WALL_BREAK,  0, 68, 40, 22, 128, 240, 50, 440, 2},
  {SFX_WALL_BREAK,  6,120, 68, 52,   0,  85,115, 340, 8},
  {SFX_WALL_BREAK, 24,155, 78, 86,   0,  70,100, 270, 18},

  /* 8 SFX_LAND_SLIDE: sudden slope breaking loose and tumbling. */
  {SFX_LAND_SLIDE,  0, 95, 48, 34,   0,  90,115, 300, 10},
  {SFX_LAND_SLIDE, 12,150, 82, 68,   0,  75,105, 245, 18},

  /* 9 SFX_WATER_ARRIVE: arrival of water into a settlement or basin. */
  {SFX_WATER_ARRIVE,  0,140, 74, 84,   0,  65, 95, 260, 16},
  {SFX_WATER_ARRIVE, 12,130, 62, 62, 512,  35,  6, 220, 8},
  {SFX_WATER_ARRIVE, 36,155, 69, 69, 512,  30,  5, 230, 8},
  {SFX_WATER_ARRIVE, 62,210, 74, 74, 706,  45,  6, 250, 10},

  /* 10..11 SFX_SPLASH_IN / SFX_SPLASH_OUT. */
  {SFX_SPLASH_IN,   0, 56, 76, 52,   0,  75,105, 340, 3},
  {SFX_SPLASH_IN,   4, 48, 44, 28, 256,  95, 18, 290, 2},
  {SFX_SPLASH_OUT,  0, 68, 58, 86,   0,  70,100, 320, 4},
  {SFX_SPLASH_OUT,  6, 40, 62, 76, 256,  24,  5, 195, 4},

  /* Internal (high altitude > 1600 m): far resonant sky chime. */
  {SFX_INT_SKY_BELL,  0,480, 86, 86, 706,  85,  8, 175, 4},
  {SFX_INT_SKY_BELL,  0,420, 74, 74, 256,  22,  3, 145, 6},

  /* 12..13 SFX_RIBBON_TEAR / SFX_RIBBON_TIE: damage tear vs repair chime. */
  {SFX_RIBBON_TEAR,  0, 28, 86, 68,   0,  55, 85, 350, 1},
  {SFX_RIBBON_TEAR,  4, 42, 74, 52,   0,  65, 95, 270, 2},
  {SFX_RIBBON_TEAR,  0, 38, 66, 54, 361,  85, 12, 230, 1},
  {SFX_RIBBON_TIE,   0, 24, 80, 88,   0,  55, 80, 185, 4},
  {SFX_RIBBON_TIE,   8, 85, 69, 69, 512,  26,  4, 200, 4},
  {SFX_RIBBON_TIE,  28,110, 76, 76, 512,  24,  4, 215, 5},

  /* 14 SFX_FLAG_BELL: bright beacon bell when passing a marker. */
  {SFX_FLAG_BELL,  0,190, 81, 81, 706, 130, 12, 295, 1},
  {SFX_FLAG_BELL,  0,160, 69, 69, 256,  32,  5, 195, 1},
  {SFX_FLAG_BELL, 46,230, 86, 86, 706, 120, 10, 280, 1},
  {SFX_FLAG_BELL, 46,190, 74, 74, 256,  28,  4, 185, 1},

  /* 15 SFX_CHEER: colony crowd cheering below. */
  {SFX_CHEER,  0,145, 76, 82,   0,  52, 78, 225, 22},
  {SFX_CHEER,  8,160, 84, 88,   0,  46, 72, 195, 26},
  {SFX_CHEER,  6,120, 74, 78, 256,  26,  8, 125, 24},
  {SFX_CHEER, 22,130, 79, 83, 256,  24,  8, 120, 26},
  {SFX_CHEER, 36,120, 81, 85, 256,  22,  6, 110, 24},

  /* 16..17 SFX_STONE_TICK / SFX_GLYPH_DONE: marker tick and objective complete. */
  {SFX_STONE_TICK,  0, 11, 84, 78, 706, 155, 18, 235, 1},
  {SFX_STONE_TICK,  0,  9, 74, 68,   0,  55, 75, 145, 1},
  {SFX_GLYPH_DONE,  0, 85, 62, 62, 512,  32,  6, 200, 3},
  {SFX_GLYPH_DONE, 24, 95, 69, 69, 512,  28,  5, 210, 3},
  {SFX_GLYPH_DONE, 48,145, 74, 74, 706,  55,  8, 235, 4},
  {SFX_GLYPH_DONE, 48,155, 78, 78, 512,  24,  4, 190, 5},

  /* 18 SFX_BOAT_FLOAT: colony barge lifting onto water. */
  {SFX_BOAT_FLOAT,  0, 58, 52, 57, 256,  65, 12, 260, 6},
  {SFX_BOAT_FLOAT, 14, 48, 60, 67, 256,  22,  5, 210, 4},
  {SFX_BOAT_FLOAT,  8, 85, 76, 84,   0,  65, 95, 220, 10},

  /* 19..20 SFX_RATCHET & SFX_FALL_DARK: launch rail clicks & jet power-down. */
  {SFX_RATCHET,   0,  9, 86, 80, 706, 210, 25, 290, 1},
  {SFX_RATCHET,   0,  7, 94, 86,   0,  45, 65, 185, 1},
  {SFX_RATCHET,  28,  9, 87, 81, 706, 210, 25, 295, 1},
  {SFX_RATCHET,  28,  7, 95, 87,   0,  45, 65, 190, 1},
  {SFX_RATCHET,  56,  9, 88, 82, 706, 215, 25, 305, 1},
  {SFX_RATCHET,  56,  7, 96, 88,   0,  45, 65, 195, 1},
  {SFX_RATCHET,  86, 13, 82, 74, 706, 190, 22, 325, 1},
  {SFX_RATCHET,  86, 16, 56, 46, 256,  90, 14, 240, 1},
  {SFX_FALL_DARK,  0,220, 50, 36, 256,  45,  8, 280, 32},
  {SFX_FALL_DARK, 12,240, 62, 48,   0,  85,110, 245, 40},

  /* 21..23 Discoveries: upgrade find, small pickup, colony song remembered. */
  {SFX_FOUND_RELIC,  0, 95, 62, 62, 512,  36,  8, 225, 4},
  {SFX_FOUND_RELIC, 28,105, 69, 69, 512,  32,  6, 230, 4},
  {SFX_FOUND_RELIC, 56,115, 73, 73, 512,  28,  6, 235, 4},
  {SFX_FOUND_RELIC, 86,230, 74, 74, 706,  65,  8, 250, 6},
  {SFX_FOUND_RELIC, 86,240, 81, 81, 512,  26,  4, 215, 8},
  {SFX_FOUND_RELIC, 86,240, 50, 50, 256,  24,  4, 200, 10},
  {SFX_FOUND_SMALL,  0, 75, 74, 74, 706,  65,  8, 210, 2},
  {SFX_FOUND_SMALL, 24,115, 81, 81, 706,  55,  6, 225, 2},
  {SFX_FOUND_SONG,   0,110, 66, 66, 256,  26,  6, 200, 12},
  {SFX_FOUND_SONG,  32,120, 69, 69, 256,  24,  5, 210, 12},
  {SFX_FOUND_SONG,  64,175, 74, 74, 512,  22,  4, 225, 14},

  /* 24..26 Race gates, start, finish. */
  {SFX_RACE_GATE,   0, 56, 78, 81, 706,  65,  8, 225, 1},
  {SFX_RACE_GATE,   4, 48, 86, 86, 512,  28,  5, 165, 2},
  {SFX_RACE_START,  0, 36, 46, 36, 256,  95, 15, 320, 1},
  {SFX_RACE_START,  4,145, 62, 69, 256,  85, 55, 265, 14},
  {SFX_RACE_WIN,    0, 70, 62, 62, 512,  35,  6, 220, 2},
  {SFX_RACE_WIN,   24, 75, 66, 66, 512,  32,  6, 220, 2},
  {SFX_RACE_WIN,   48, 85, 69, 69, 512,  30,  6, 225, 2},
  {SFX_RACE_WIN,   74,195, 74, 74, 706,  55,  8, 250, 4},
  {SFX_RACE_WIN,   74,200, 81, 81, 512,  26,  4, 205, 6},

  /* 27..29 Menu clicks. */
  {SFX_MENU_MOVE,   0,  8, 76, 74, 361,  80, 10, 160, 1},
  {SFX_MENU_PICK,   0, 28, 74, 74, 706,  65,  6, 205, 1},
  {SFX_MENU_PICK,  10, 42, 81, 81, 706,  55,  6, 210, 1},
  {SFX_MENU_BACK,   0, 24, 74, 74, 706,  58,  6, 185, 1},
  {SFX_MENU_BACK,  10, 34, 67, 67, 706,  55,  6, 175, 1},

  /* 30..38 Bosses: steps, breath, mandibles, carapace scrape, wings, crystal note, hurt, calm, spring snap. */
  {SFX_GIANT_STEP,   0, 68, 34, 18, 128, 220, 40, 490, 2},
  {SFX_GIANT_STEP,   0, 58, 58, 38,   0,  90,115, 340, 3},
  {SFX_GIANT_STEP,  10, 80, 74, 60,   0,  80,105, 195, 10},
  {SFX_GIANT_BREATH, 0,240, 48, 42,   0,  75,105, 275, 48},
  {SFX_GIANT_BREATH, 8,220, 38, 34, 256,  50, 18, 190, 52},
  {SFX_GIANT_JAWS,   0, 22, 66, 42, 706, 280, 45, 420, 1},
  {SFX_GIANT_JAWS,   2, 30, 44, 26, 256, 180, 25, 410, 1},
  {SFX_GIANT_JAWS,   0, 28, 84, 64,   0,  65, 95, 320, 1},
  {SFX_GIANT_SCRAPE, 0,140, 56, 48, 706, 240,140, 275, 14},
  {SFX_GIANT_SCRAPE, 4,145, 74, 66,   0,  65, 90, 295, 12},
  {SFX_GIANT_WINGS,  0, 88, 52, 64,   0,  75,105, 320, 12},
  {SFX_GIANT_WINGS, 28, 95, 64, 50,   0,  75,105, 290, 14},
  {SFX_GIANT_WINGS,  6, 65, 42, 48, 256,  35, 10, 195, 10},
  {SFX_GIANT_GLASS_NOTE, 0,340, 74, 74, 512,  24,  4, 240, 28},
  {SFX_GIANT_GLASS_NOTE, 8,360, 81, 81, 256,  14,  2, 185, 36},
  {SFX_GIANT_HURT,   0, 52, 46, 28, 128, 260, 50, 470, 1},
  {SFX_GIANT_HURT,   4, 95, 66, 52, 361, 165, 30, 320, 2},
  {SFX_GIANT_HURT,   2, 68, 82, 58,   0,  75,105, 330, 2},
  {SFX_GIANT_CALM,   0,160, 57, 62, 256,  32,  6, 230, 20},
  {SFX_GIANT_CALM,  36,195, 66, 69, 512,  24,  4, 230, 24},
  {SFX_GIANT_CALM,  76,280, 74, 74, 706,  45,  6, 245, 28},
  {SFX_SPRING_SNAP,  0, 16, 84, 70, 706, 250, 35, 340, 1},
  {SFX_SPRING_SNAP,  6, 48, 62, 74, 361, 140, 20, 245, 2},

  /* 39..43 Boss attack warnings (~0.8..0.9 s before impact). */
  {SFX_WARN_MOUTH,   0,120, 46, 58,   0,  75, 95, 310, 20},
  {SFX_WARN_MOUTH,  40, 18, 78, 74, 706, 220, 35, 320, 1},
  {SFX_WARN_MOUTH,  80, 22, 82, 76, 706, 230, 35, 360, 1},
  {SFX_WARN_MOUTH,  85,115, 42, 36, 128, 200, 60, 350, 8},
  {SFX_WARN_TOWER,   0,175, 40, 52, 361, 195, 95, 350, 18},
  {SFX_WARN_TOWER,  30, 26, 70, 66, 706, 240, 40, 330, 1},
  {SFX_WARN_TOWER,  95, 32, 74, 70, 706, 250, 40, 370, 1},
  {SFX_WARN_QUEEN,   0, 95, 68, 80, 384, 210,165, 310, 10},
  {SFX_WARN_QUEEN,  95,105, 80, 87, 384, 230,180, 350, 6},
  {SFX_WARN_QUEEN,  20,160, 88, 96,   0,  45, 65, 235, 16},
  {SFX_WARN_TIN_KING,  0, 14, 86, 84, 706, 210, 30, 290, 1},
  {SFX_WARN_TIN_KING, 26, 14, 89, 87, 706, 210, 30, 305, 1},
  {SFX_WARN_TIN_KING, 52, 14, 92, 90, 706, 220, 30, 320, 1},
  {SFX_WARN_TIN_KING, 74,135, 79, 86, 706, 175, 25, 340, 6},
  {SFX_WARN_WAVE,    0,260, 34, 46,   0,  85,115, 380, 65},
  {SFX_WARN_WAVE,   40,240, 60, 76,   0,  75,105, 290, 70},

  /* 44..45 Strider step in surf; tall structure collapsing into the sea. */
  {SFX_RUNNER_STEP,  0, 22, 68, 56, 361, 130, 20, 235, 1},
  {SFX_RUNNER_STEP,  2, 34, 80, 88,   0,  65, 95, 210, 2},
  {SFX_TOWER_FALL,   0,260, 44, 22, 128, 220, 50, 420, 28},
  {SFX_TOWER_FALL,  20,300, 64, 44,   0,  85,115, 350, 42},
  {SFX_TOWER_FALL,  80,260, 78, 86,   0,  70,100, 290, 45},

  /* ---- War combat effects (46..71) ---- */
  {SFX_GUN_OURS,     0, 11, 56, 34, 256, 175, 22, 430, 1},
  {SFX_GUN_OURS,     1, 17, 78, 64,   0,  62, 92, 340, 1},
  {SFX_GUN_OURS,     0,  8, 66, 52, 361, 120, 18, 250, 1},

  {SFX_GUN_THEIRS,   0, 12, 90, 74,   0,  48, 72, 390, 1},
  {SFX_GUN_THEIRS,   0, 18, 84, 46, 384, 210, 32, 360, 1},
  {SFX_GUN_THEIRS,   1, 14, 70, 42, 256, 130, 18, 220, 1},

  {SFX_HIT_TIN,      0,  7, 96, 84, 706, 250, 35, 510, 1},
  {SFX_HIT_TIN,      0, 10, 92, 82,   0,  45, 70, 340, 1},
  {SFX_HIT_TIN,      0, 32, 87, 85, 512, 115,  8, 520, 1},
  {SFX_HIT_TIN,      2, 26, 95, 94, 512,  65,  5, 345, 1},

  {SFX_HIT_ARMOUR,   0, 46, 86, 77, 706, 195, 22, 440, 1},
  {SFX_HIT_ARMOUR,   0, 12, 94, 85, 512, 160, 20, 330, 1},

  {SFX_KILL,         0, 28, 94, 78, 706, 240, 35, 490, 1},
  {SFX_KILL,         4, 34, 88, 72, 706, 215, 28, 430, 1},
  {SFX_KILL,         1, 44, 91, 74,   0,  62, 92, 440, 1},
  {SFX_KILL,         0, 15, 26, 40, 128, 165, 90, 480, 6},
  {SFX_KILL,        11, 56, 36, 14, 128, 300, 45, 860, 1},

  {SFX_BLAST_SMALL,  0, 48, 40, 18, 128, 265, 42, 710, 1},
  {SFX_BLAST_SMALL,  2, 76, 76, 52,   0,  78,108, 560, 2},

  {SFX_BLAST_MED,    0, 78, 38, 16, 128, 295, 46, 840, 1},
  {SFX_BLAST_MED,    2,120, 70, 46,   0,  82,112, 680, 2},
  {SFX_BLAST_MED,   10, 94, 84, 62,   0,  72,102, 440, 6},

  {SFX_BLAST_LARGE,  0,134, 35, 14, 128, 320, 52, 940, 2},
  {SFX_BLAST_LARGE,  2,198, 64, 40,   0,  85,115, 780, 3},
  {SFX_BLAST_LARGE, 26,114, 39, 18, 128, 270, 44, 690, 4},
  {SFX_BLAST_LARGE, 36,188, 80, 54,   0,  78,108, 520, 12},

  {SFX_FLAK,         0, 16, 64, 42, 361, 240, 35, 480, 1},
  {SFX_FLAK,         1, 44, 82, 58,   0,  68, 98, 420, 1},
  {SFX_FLAK,         0, 28, 42, 24, 128, 190, 30, 370, 1},

  {SFX_BULLET_PASS,  0, 20, 88, 62,   0,  48, 74, 340, 2},
  {SFX_BULLET_PASS,  0, 16, 84, 65, 256,  35,  8, 230, 2},

  {SFX_HULL_HIT,     0, 32, 38, 22, 128, 220, 35, 580, 1},
  {SFX_HULL_HIT,     0, 36, 56, 40,   0,  88,112, 440, 1},
  {SFX_HULL_HIT,     2, 18, 52, 38, 361, 130, 25, 310, 1},

  {SFX_MISSILE_LAUNCH,  0, 14, 76, 68, 361, 185, 25, 460, 1},
  {SFX_MISSILE_LAUNCH,  0, 52, 46, 64,   0,  75,105, 620, 3},
  {SFX_MISSILE_LAUNCH,  6,105, 76, 92,   0,  64, 94, 540, 6},

  {SFX_MISSILE_PASS,  0, 56, 82, 56, 384, 215,120, 460, 8},
  {SFX_MISSILE_PASS,  0, 62, 86, 60,   0,  65, 95, 510, 6},

  {SFX_RELOAD,       0, 10, 76, 76, 512, 110, 15, 260, 1},
  {SFX_RELOAD,      12, 14, 83, 83, 512,  95, 12, 310, 1},
  {SFX_EMPTY,        0, 12, 60, 52,   0,  55, 80, 260, 1},
  {SFX_EMPTY,        0,  8, 54, 48, 256,  90, 15, 230, 1},

  {SFX_WALL_CRASH,   0, 44, 40, 18, 128, 280, 45, 650, 1},
  {SFX_WALL_CRASH,   2, 50, 76, 54, 706, 240, 35, 460, 1},
  {SFX_WALL_CRASH,   4, 72, 82, 66,   0,  75,105, 410, 2},

  /* 62..71 Mission & race jingles. */
  {SFX_JINGLE_BRONZE,  0, 36, 74, 74, 256,  95, 25, 340, 2},
  {SFX_JINGLE_BRONZE, 32, 36, 78, 78, 256,  95, 25, 350, 2},
  {SFX_JINGLE_BRONZE, 64, 95, 81, 81, 256, 110, 22, 390, 2},
  {SFX_JINGLE_BRONZE, 64, 95, 62, 62, 256,  80, 18, 280, 2},
  {SFX_JINGLE_SILVER,  0, 30, 74, 74, 256, 105, 25, 350, 2},
  {SFX_JINGLE_SILVER, 26, 30, 78, 78, 256, 105, 25, 360, 2},
  {SFX_JINGLE_SILVER, 52, 30, 81, 81, 256, 110, 25, 380, 2},
  {SFX_JINGLE_SILVER, 78,125, 86, 86, 256, 125, 25, 420, 2},
  {SFX_JINGLE_SILVER, 78,125, 74, 74, 512,  60, 10, 290, 2},
  {SFX_JINGLE_GOLD,    0, 26, 74, 74, 256, 115, 28, 360, 2},
  {SFX_JINGLE_GOLD,   22, 26, 78, 78, 256, 115, 28, 370, 2},
  {SFX_JINGLE_GOLD,   44, 26, 81, 81, 256, 120, 28, 390, 2},
  {SFX_JINGLE_GOLD,   66, 26, 86, 86, 256, 125, 28, 410, 2},
  {SFX_JINGLE_GOLD,   92,165, 90, 90, 256, 130, 24, 440, 2},
  {SFX_JINGLE_GOLD,   92,165, 86, 86, 512,  75, 12, 330, 2},
  {SFX_JINGLE_GOLD,   92,165, 62, 62, 256,  90, 20, 310, 2},
  {SFX_JINGLE_LOST,    0, 48, 74, 74, 256,  80, 20, 330, 3},
  {SFX_JINGLE_LOST,   44, 48, 72, 72, 256,  75, 20, 315, 3},
  {SFX_JINGLE_LOST,   88, 52, 70, 70, 256,  70, 18, 305, 3},
  {SFX_JINGLE_LOST,  136,130, 69, 68, 256,  65, 16, 320, 4},
  {SFX_JINGLE_UNLOCK,  0, 50, 81, 81, 512,  80, 10, 320, 1},
  {SFX_JINGLE_UNLOCK, 22, 55, 85, 85, 512,  80, 10, 335, 1},
  {SFX_JINGLE_UNLOCK, 44, 65, 88, 88, 512,  80, 10, 355, 1},
  {SFX_JINGLE_UNLOCK, 66,115, 93, 93, 512,  90, 10, 380, 1},
  {SFX_JINGLE_CHECKPOINT,  0, 38, 81, 81, 512,  75, 12, 340, 1},
  {SFX_JINGLE_CHECKPOINT, 26, 76, 86, 86, 512,  80, 12, 390, 1},
  {SFX_COUNT_321,      0, 42, 74, 74, 256,  85, 20, 390, 1},
  {SFX_COUNT_GO,       0, 95, 86, 86, 256, 125, 25, 460, 1},
  {SFX_COUNT_GO,       0, 95, 74, 74, 512,  70, 12, 340, 1},
  {SFX_LAST_LAP,       0, 28, 88, 88, 512,  90, 14, 360, 1},
  {SFX_LAST_LAP,      24, 28, 92, 92, 512,  90, 14, 380, 1},
  {SFX_LAST_LAP,      48, 88, 95, 95, 512,  95, 14, 420, 1},
  {SFX_FIRST_PLACE,    0, 24, 79, 79, 256, 115, 28, 360, 2},
  {SFX_FIRST_PLACE,   20, 24, 83, 83, 256, 115, 28, 380, 2},
  {SFX_FIRST_PLACE,   40, 24, 86, 86, 256, 120, 28, 400, 2},
  {SFX_FIRST_PLACE,   64,140, 91, 91, 256, 130, 24, 450, 2},
  {SFX_FIRST_PLACE,   64,140, 79, 79, 512,  75, 12, 330, 2},
  /* Internal (ENG_BOOST onset): supersonic afterburner crack & ignition punch. */
  {SFX_INT_BOOST_CRACK,    0, 14, 88, 60,   0,  78,108, 640, 1},
  {SFX_INT_BOOST_CRACK,    0, 34, 42, 18, 128, 265, 45, 720, 1},
  {SFX_INT_BOOST_CRACK,    3, 52, 64, 82,   0,  65, 95, 480, 4},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

/* ---- Acoustic room presets --------------------------------------------- */

struct RoomKind {
  int delay[4];
  int gain;                          /* feedback Q15 */
  int damp;                          /* lowpass damping Q15 */
  int wet;                           /* echo return level Q12 */
  int music_send;                    /* Q12 send of music to room */
  int world_send;                    /* Q12 send of world/effects to room */
};

static struct RoomKind rooms[ROOM_COUNT] = {
  /* 0 ROOM_OPEN */       {{349, 467, 607, 757},   14200, 13000,  920,  850,  460},
  /* 1 ROOM_CANYON */     {{431, 587, 751, 947},   24800, 14500, 2750, 1100, 2250},
  /* 2 ROOM_HALL */       {{613, 821,1061,1327},   27600, 19500, 3350, 1450, 2800}
};

/* ---- Continuous state: air, land, water, hums, spring ------------------ */

static int air_speed = 4500;
static int air_height = 40;
static int air_updraft;
static int air_bank;
static int air_flags;

static int air_lo_lvl;
static int air_hi_lvl;
static int air_sand_lvl;
static int air_ribbon_lvl;
static int air_up_lvl;
static int air_dn_lvl;
static int air_breath_lvl;
static int air_under_lvl;
static int air_prev_flags;
static int sky_bell_cd = 1200;

static struct Pole air_lo_p;
static struct Pole air_hi_p;
static struct Pole air_sand_p;
static struct Pole air_rib_p;
static struct Pole air_dn_p;
static struct Pole air_breath_p;
static struct Tone air_rib_t;
static struct Tone air_up_t[4];      /* warm 4-voice rising-air chord */
static struct Tone air_dn_t;         /* hollow sinking-air sigh */

static int land_cover;
static int land_slide;
static int slide_lvl;
static struct Pole slide_p;

static int water_kind;
static int water_amount;
static int water_speed;
static int water_pan;
static int water_lvl[WATER_COUNT];   /* smooth crossfade level 0..4096 per water kind */
static int water_pan_s;
static int surf_phase;
static struct Pole water_lo_p;
static struct Pole water_hi_p;
static struct Pole water_surf_p;
static struct DropBubble bubbles[BUBBLES];

static int hum_near[HUM_COUNT];
static int hum_level[HUM_COUNT];
static struct Tone hum_t[HUM_COUNT][2];
static struct Pole hum_band[HUM_COUNT];
static int hum_last_hz[HUM_COUNT];
static int hum_last_bw[HUM_COUNT];

static int spring_tension;
static int spring_winding;
static int spring_near;
static int spring_lvl;
static int spring_tick_acc;
static int spring_tock;
static struct Tone spring_t;
static struct Tone spring_hum_t;

/* ---- Music, layers, and settlement songs ------------------------------- */

static struct MusicFile* music;
static struct Voice voices[NOTES];
static struct Drum drums[DRUMS];
static struct Piece* piece;
static int piece_id;
static struct Cursor cursor[TRACKS];
static int layer_goal[TRACKS];
static int layer_gain[TRACKS];
static int layer_step = 10;
static int wanted_layers = -1;
static int now;
static int after_piece;
static int climb_open;               /* 0..4096 brightness opening in rising air */
static int music_lp;
static int music_xfade = 4096;
static int music_xfade_dir;
static int music_xfade_step = 146;

static int village_near[VILLAGES];   /* 0..255 proximity per settlement */
static int village_gain[VILLAGES];   /* 0..4096 smoothed active singing level */
static struct Cursor v_cursor[VILLAGES];
static int race_lap_on;              /* 1 on final lap: +1 semitone & faster tempo */
static int race_lap_acc;             /* fractional speed-up counter */
static int wave_lvl;                 /* 0..20 wave count for MUSIC_LONG_DAY */

/* ---- War combat state: lock, warning, engines, Doppler others, radio --- */

static int lock_val;                 /* 0..256 missile lock progress */
static int lock_acc;
static struct Tone lock_t;
static struct Tone lock_t2;

static int warn_val;                 /* 0..256 incoming missile warning behind us */
static int warn_acc;
static int warn_tog;
static struct Tone warn_t;

/* Kill chain climbing bell (8 steps: D5..F#6). */
static struct Tone chain_t;
static int chain_age;
static int chain_dur;
static int chain_amp;

/* Our aircraft engine (8 distinct plane characters). */
static int eng_plane;
static int eng_speed;
static int eng_throttle;
static int eng_flags;
static int eng_prev_flags;
static int eng_lvl;
static int eng_speed_s;
static int eng_boost_lvl;
static int eng_brake_lvl;
static int eng_lance_lvl;
static int eng_drift_lvl;
static int eng_alarm_acc;
static struct Tone eng_t0;
static struct Tone eng_t1;
static struct Tone eng_whistle_t;
static struct Tone eng_alarm_t;
static struct Tone eng_lance_t;
static struct Pole eng_noise_p;
static struct Pole eng_boost_p;
static struct Pole eng_drift_p;

/* 4 nearest other aircraft with Doppler shift. */
struct OtherEng {
  int kind;
  int speed;
  int dist;
  int approach;
  int pan;
  int lvl;
  struct Tone t;
  struct Tone t2;
};
static struct OtherEng others[OTHER_SLOTS];

/* Radio voice playback (data/radio.dat: 9 characters with radio bandpass & clicks). */
static struct RadioFile* radio_file;
static int radio_active;
static int radio_phase;              /* 0 idle, 1 click-in, 2 speech, 3 click-out */
static int radio_click_left;
static int radio_gain = 4096;
static unsigned char* radio_data;
static int radio_total;
static int radio_pos;
static int radio_pred;
static int radio_idx;
static int radio_duck = 4096;
static struct Pole radio_bp;
static struct Pole radio_lp;

/* Standard IMA ADPCM tables (bit-exact match with tools/lines.py). */
static int ima_index_tab[16] = {
  -1, -1, -1, -1, 2, 4, 6, 8,
  -1, -1, -1, -1, 2, 4, 6, 8
};

static int ima_step_tab[89] = {
      7,     8,     9,    10,    11,    12,    13,    14,    16,    17,
     19,    21,    23,    25,    28,    31,    34,    37,    41,    45,
     50,    55,    60,    66,    73,    80,    88,    97,   107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,
    337,   371,   408,   449,   494,   544,   598,   658,   724,   796,
    876,   963,  1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
   2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
   5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899,
  15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

/* ---- Global mixer state ------------------------------------------------ */

static struct Run runs[RUNS];
static struct Room room;
static int room_kind = -1;
static int room_wet;
static int sfx_last_tick[SFX_TOTAL];
static int music_gain = 3072;
static int effect_gain = 3072;
static int press = 4096;
static int last_half;
static int seed = 0x53463201;
static unsigned chance = 0x4C414E44u;
static int tick;

/* ---- Initialization ---------------------------------------------------- */

static void init_pitch_table(void){
  /* Half-rate phase step for MIDI 96..108 in 1/4-semitone steps (2^(i/48)). */
  static int semi[49] = {
     719002016,  729459667,  740069412,  750833460,  761754055,  772833475,
     784074031,  795478069,  807047967,  818786139,  830695035,  842777139,
     855034969,  867471083,  880088071,  892888563,  905875222,  919050749,
     932417884,  945979403,  959738120,  973696886,  987858591, 1002226165,
    1016802575, 1031590829, 1046593974, 1061815100, 1077257337, 1092923856,
    1108817872, 1124942641, 1141301461, 1157897674, 1174734666, 1191815866,
    1209144748, 1226724833, 1244559684, 1262652915, 1281008184, 1299629195,
    1318519701, 1337683503, 1357124449, 1376846438, 1396853418, 1417149386,
    1437738391
  };
  for (int i = 0; i < 49; i++) pitch_table[i] = semi[i];
}

int synth_init(void){
  int bytes = 0;
  mix_init_trig();
  init_waves();
  init_pitch_table();
  synth_room(ROOM_OPEN);
  synth_levels(6, 6);

  /* Map /skyforge2/data/music.dat if present. */
  music = (struct MusicFile*)plat_map_file("/skyforge2/data/music.dat", &bytes);
  if (music){
    if (bytes < (int)(sizeof(struct MusicFile) - sizeof(music->note)) || music->magic != MUSIC_MAGIC){
      plat_log("skyforge2: invalid /skyforge2/data/music.dat header\n", 0);
      music = 0;
      return -1;
    }
  }

  /* Map /skyforge2/data/voice.dat if present (9-character hashed radio lines). */
  bytes = 0;
  radio_file = (struct RadioFile*)plat_map_file("/skyforge2/data/voice.dat", &bytes);
  if (radio_file){
    if (bytes < (int)sizeof(struct RadioFile) || radio_file->magic != RADIO_MAGIC){
      plat_log("skyforge2: invalid /skyforge2/data/voice.dat header\n", 0);
      radio_file = 0;
      return -1;
    }
  }
  return 0;
}

void synth_levels(int mus, int sfx){
  static int curve[9] = {0, 512, 820, 1280, 1850, 2450, 3072, 3600, 4096};
  music_gain = curve[s_clamp(mus, 0, 8)];
  effect_gain = curve[s_clamp(sfx, 0, 8)];
}

int synth_music_blocks(void){ return now; }

/* ---- 1. The Air (continuous flight sound) ------------------------------ */

void synth_air(int speed, int height_m, int updraft, int bank, int flags){
  /* Edge-trigger breath or roll accents when flags transition 0 -> 1. */
  if ((flags & AIR_BREATH) && !(air_prev_flags & AIR_BREATH)){
    synth_effect(SFX_BREATH, 190);
  }
  if ((flags & AIR_ROLL) && !(air_prev_flags & AIR_ROLL)){
    synth_effect(SFX_ROLL, 210);
  }
  air_prev_flags = flags;
  air_speed = s_clamp(speed, 0, 20000);
  air_height = s_clamp(height_m, -200, 4000);
  air_updraft = s_clamp(updraft, -255, 255);
  air_bank = s_clamp(bank, 0, 255);
  air_flags = flags;
}

/* Render flight slipstream: speed, altitude, low ground-skim hiss, dive
 * buffeting, wingtip turn whistle, rising-air warm chord, sinking-air sigh,
 * boost wash, underwater flow, and high-sky far chime. */
static void render_air(int* out){
  int buf[HALF_BLOCK];
  int spd = s_clamp(air_speed, 0, 13000);
  int under = (air_flags & AIR_UNDERWATER) || (air_height < 0);
  int h = s_max(air_height, 0);

  /* High-altitude stillness factor: full up to 1000 m, thins toward 2600 m. */
  int high_k = 4096;
  if (h > 1000) high_k = s_clamp(4096 - ((h - 1000) * 3200) / 1600, 650, 4096);
  /* Very high thinness: low body fades first, thin whisper remains, far chime tolls. */
  int low_thick = h < 80 ? (4096 + (80 - h) * 20) : s_clamp(4096 - ((h - 80) * 2800) / 1400, 900, 4096);

  /* Slow organic coastal gusts so continuous air breathes and never tires. */
  int gust = 3580 + (mix_sin((tick * 7) & MIX_ANGLE_MASK) >> 7)
                  + (mix_sin((tick * 13 + 1100) & MIX_ANGLE_MASK) >> 8);

  /* 1. Underwater flow vs open-sky wind. */
  int u_goal = under ? s_clamp(480 + spd / 12, 380, 1450) : 0;
  air_under_lvl += (u_goal - air_under_lvl) >> 3;
  if (air_under_lvl > 4){
    seed = mix_noise(buf, HALF_BLOCK, seed, air_under_lvl << 12, 0);
    int uf = s_clamp(115 + spd / 55, 105, 280);
    mix_band(&air_lo_p, uf * 2, 135 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_lo_p);
  }

  /* Open-sky air: gentle velvety cruise (~-29 LUFS), swells richly in dives. */
  int lo_goal = under ? 0 : (((spd * spd) / 68000 + spd / 16) * low_thick >> 12);
  lo_goal = (lo_goal * gust) >> 12;
  lo_goal = (lo_goal * high_k) >> 12;
  lo_goal = s_clamp(lo_goal, 0, 1600);

  /* Dive buffeting: low rhythmic 16..20 Hz wing flutter when diving fast. */
  if (!under && ((air_flags & AIR_DIVE) || spd > 7200)){
    int dive_amt = (air_flags & AIR_DIVE) ? 255 : s_clamp((spd - 7200) * 255 / 3800, 0, 255);
    int flut = 3100 + (mix_sin((tick * 165) & MIX_ANGLE_MASK) >> 5);
    lo_goal += (((dive_amt * 620) >> 8) * flut) >> 12;
  }
  air_lo_lvl += (lo_goal - air_lo_lvl) >> 3;
  if (air_lo_lvl > 4 && !under){
    seed = mix_noise(buf, HALF_BLOCK, seed, air_lo_lvl << 12, 0);
    int wf_lo = s_clamp(145 + spd / 40 + (h > 400 ? 65 : 0), 135, 430);
    mix_band(&air_lo_p, wf_lo * 2, 200 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_lo_p);
  }

  /* Upper airy whisper: stays soft and velvety, slightly wider/thinner at altitude. */
  int hi_goal = under ? 0 : (((spd * 240) / 4500) * gust >> 12);
  if (h > 300 && h < 1800) hi_goal = (hi_goal * 5) >> 2;
  hi_goal = (hi_goal * high_k) >> 12;
  hi_goal = s_clamp(hi_goal, 0, 760);
  air_hi_lvl += (hi_goal - air_hi_lvl) >> 3;
  if (air_hi_lvl > 4){
    seed = mix_noise(buf, HALF_BLOCK, seed, air_hi_lvl << 12, 0);
    int wf_hi = s_clamp(580 + spd / 16 + (h > 600 ? 220 : 0), 500, 1450);
    mix_band(&air_hi_p, wf_hi * 2, 540 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_hi_p);
  }

  /* 2. Ground-skim hiss at wingtips near the terrain (height < 18 m). */
  int sand_goal = 0;
  if (!under && h < 18 && spd > 1600){
    int prox = (18 - h) * 255 / 18;
    sand_goal = (prox * s_clamp(spd, 0, 9000)) / 4200;
    sand_goal = (sand_goal * gust) >> 12;
  }
  air_sand_lvl += (sand_goal - air_sand_lvl) >> 2;
  if (air_sand_lvl > 4){
    int sf = 1850 + spd / 15;
    int sbw = 1150;
    if (land_cover == COVER_WET || land_cover == COVER_MUD){ sf = 1450; sbw = 1300; }
    else if (land_cover == COVER_GRASS || (land_cover >= COVER_CLOTH_A && land_cover <= COVER_CLOTH_D)){ sf = 1250; sbw = 900; }
    else if (land_cover == COVER_ICE || land_cover == COVER_GLASS){ sf = 2350; sbw = 750; }
    seed = mix_noise(buf, HALF_BLOCK, seed, air_sand_lvl << 12, 0);
    mix_band(&air_sand_p, s_clamp(sf, 900, 3400) * 2, sbw * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_sand_p);
  }

  /* 3. Soft wingtip air whistle during a tight banked turn. */
  int rib_goal = (!under && air_bank > 24 && spd > 1800)
    ? ((air_bank - 24) * s_clamp(spd, 0, 9500)) / 5200 : 0;
  air_ribbon_lvl += (rib_goal - air_ribbon_lvl) >> 3;
  if (air_ribbon_lvl > 4){
    int flutter = mix_sin((tick * 85) & MIX_ANGLE_MASK) >> 10;
    int rf = s_clamp(640 + (air_bank * 2) + (spd / 30) + flutter, 600, 1180);
    seed = mix_noise(buf, HALF_BLOCK, seed, air_ribbon_lvl << 12, 0);
    mix_band(&air_rib_p, rf * 2, 165 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_rib_p);
    /* Delicate wind-whistle overtone tucked inside the turn flutter noise. */
    air_rib_t.step = hz16_step(rf * 16);
    int rt_g = (air_ribbon_lvl * 52) << 4;
    air_rib_t.slope = (rt_g - air_rib_t.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &air_rib_t, sine);
  } else {
    air_rib_t.level = 0;
  }

  /* 4. Rising air: warm translucent D-add9 chord (D4, A4, E5, F#5) swelling in thermals. */
  int up_goal = (!under && air_updraft > 14) ? s_clamp((air_updraft - 14) * 16, 0, 4096) : 0;
  air_up_lvl += (up_goal - air_up_lvl) >> 4;
  if (air_up_lvl > 16){
    static int chord_midi[4] = {62, 69, 76, 78};
    static int chord_w[4] = {125, 115, 86, 68};
    int lift = (air_updraft * 34) / 255;
    int shimmer = 3300 + (mix_sin((tick * 11) & MIX_ANGLE_MASK) >> 5);
    for (int k = 0; k < 4; k++){
      int vib = mix_sin((tick * (17 + k * 5) + k * 900) & MIX_ANGLE_MASK) >> 12;
      int p = chord_midi[k] * 256 + lift + vib * 2;
      air_up_t[k].step = pitch_step(p);
      int g = ((((air_up_lvl * chord_w[k]) >> 12) * shimmer) >> 12) << 12;
      air_up_t[k].slope = (g - air_up_t[k].level) / HALF_BLOCK;
      mix_wave(out, HALF_BLOCK, &air_up_t[k], sine);
    }
  } else {
    for (int k = 0; k < 4; k++) air_up_t[k].level = 0;
  }

  /* 5. Sinking air: hollow cool downward sigh. */
  int dn_goal = (!under && air_updraft < -14) ? s_clamp((-air_updraft - 14) * 16, 0, 4096) : 0;
  air_dn_lvl += (dn_goal - air_dn_lvl) >> 4;
  if (air_dn_lvl > 16){
    int df = s_clamp(260 - ((-air_updraft) * 75 / 255), 165, 265);
    seed = mix_noise(buf, HALF_BLOCK, seed, (air_dn_lvl * 720 >> 12) << 12, 0);
    mix_band(&air_dn_p, df * 2, 130 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_dn_p);
    air_dn_t.step = hz16_step((df * 3 / 4) * 16);
    int dg = ((air_dn_lvl * 98) >> 12) << 12;
    air_dn_t.slope = (dg - air_dn_t.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &air_dn_t, sine);
  } else {
    air_dn_t.level = 0;
  }

  /* 6. Boost held: continuous slipstream swell. */
  int br_goal = (!under && (air_flags & AIR_BREATH)) ? 980 : 0;
  air_breath_lvl += (br_goal - air_breath_lvl) >> 3;
  if (air_breath_lvl > 4){
    seed = mix_noise(buf, HALF_BLOCK, seed, air_breath_lvl << 12, 0);
    mix_band(&air_breath_p, 225 * 2, 230 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &air_breath_p);
  }

  /* 7. Very top of the sky (> 1600 m): quiet thin air with one far chime. */
  if (!under && h >= 1600){
    if (sky_bell_cd > 0) sky_bell_cd--;
    else {
      synth_effect(SFX_INT_SKY_BELL, s_clamp(90 + (h - 1600) / 12, 90, 175));
      sky_bell_cd = 1750 + (int)(s_rand(&chance) & 1023);
    }
  } else if (sky_bell_cd > 800){
    sky_bell_cd = 600;
  }
}

/* ---- 2. The Land (surface cover, slope slides, drops) ------------------ */

void synth_land(int cover, int slide){
  land_cover = s_clamp(cover, 0, COVERS - 1);
  land_slide = s_clamp(slide, 0, 255);
}

/* Render nearby slope-avalanche sand cascade. */
static void render_land(int* out){
  int buf[HALF_BLOCK];
  int s_goal = land_slide > 6 ? (land_slide * 5) : 0;
  slide_lvl += (s_goal - slide_lvl) >> 3;
  if (slide_lvl > 5){
    int wave = 3650 + (mix_sin((tick * 17) & MIX_ANGLE_MASK) >> 6);
    seed = mix_noise(buf, HALF_BLOCK, seed, ((slide_lvl * wave) >> 12) << 12, 0);
    mix_band(&slide_p, 760 * 2, 740 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &slide_p);
  }
}

/* Trigger a mass- and speed-scaled drop rush or impact. */
void synth_drop(int kind, int mass, int speed){
  int loud = s_clamp(115 + (mass >> 1) + (speed / 120), 90, 255);
  int sfx = SFX_DROP_SAND;
  if (kind == DROP_FALL) sfx = SFX_DROP_FALL;
  else if (kind == DROP_WATER) sfx = SFX_DROP_WATER;
  else if (kind == DROP_SHELL) sfx = SFX_DROP_SHELL;
  else if (kind == DROP_CLAW) sfx = SFX_INT_CLAW_CRACK;
  synth_effect(sfx, loud);
}

/* ---- 3. Water (drops, trickle, rush, lake, overflow, fall, surf, under) - */

void synth_water(int kind, int amount, int speed, int pan){
  water_kind = s_clamp(kind, 0, WATER_COUNT - 1);
  water_amount = s_clamp(amount, 0, 255);
  water_speed = s_clamp(speed, 0, 255);
  water_pan = s_clamp(pan, -128, 127);
}

/* Spawn one brief, delicate upward-chirping water bubble/droplet (Minnaert physics). */
static void spawn_bubble(int f0, int f1, int dur, int amp){
  struct DropBubble* b = &bubbles[0];
  for (int i = 0; i < BUBBLES; i++){
    if (!bubbles[i].active){
      b = &bubbles[i];
      break;
    }
    if (bubbles[i].age > b->age) b = &bubbles[i];
  }
  b->active = 1;
  b->age = 0;
  b->dur = s_clamp(dur, 2, 7);
  b->f_start = s_clamp(f0, 160, 3200);
  b->f_end = s_clamp(f1, 180, 3600);
  b->amp = s_clamp(amp, 12, 340);
  b->tone.phase = 0;
  b->tone.level = 0;
}

/* Render all active water kinds with smooth crossfades, surging flow, and delicate liquid droplets. */
static void render_water(int* out){
  int buf[HALF_BLOCK];
  for (int k = 1; k < WATER_COUNT; k++){
    int goal = (k == water_kind && water_amount > 0) ? (water_amount * 16) : 0;
    int step = goal > water_lvl[k] ? 64 : 44;
    if (water_lvl[k] < goal) water_lvl[k] = s_min(water_lvl[k] + step, goal);
    else if (water_lvl[k] > goal) water_lvl[k] = s_max(water_lvl[k] - step, goal);
  }
  water_pan_s += (water_pan - water_pan_s) >> 3;
  int pan_tint = 1024 + (water_pan_s * 3) / 4;
  int spd = water_speed;

  int lo_amp = 0;
  int lo_f = 260;
  int lo_bw = 260;
  int hi_amp = 0;
  int hi_f = 1350;
  int hi_bw = 1100;

  /* 1. WATER_DROPS: sparse, clear individual droplets landing on wet sand/stone. */
  if (water_lvl[WATER_DROPS] > 12){
    int lv = water_lvl[WATER_DROPS];
    int rate = 5 + (spd >> 6);
    if ((int)(s_rand(&chance) & 511) < rate){
      int f0 = 780 + (int)(s_rand(&chance) & 1023);
      int f1 = f0 + (f0 / 5) + 60;
      spawn_bubble(f0, f1, 3 + (int)(s_rand(&chance) & 1), (lv * 310) >> 12);
    }
    hi_amp += (lv * 210) >> 12;
    hi_f = 1550;
    hi_bw = 1150;
  }

  /* 2. WATER_TRICKLE: continuous lively babbling stream finding its way down a ditch. */
  if (water_lvl[WATER_TRICKLE] > 12){
    int lv = water_lvl[WATER_TRICKLE];
    int babble = 3550 + (mix_sin((tick * 13) & MIX_ANGLE_MASK) >> 6)
                      + (mix_sin((tick * 29 + 500) & MIX_ANGLE_MASK) >> 7);
    int lvb = (lv * babble) >> 12;
    if ((int)(s_rand(&chance) & 255) < 34 + (spd >> 3)){
      int f0 = 680 + (int)(s_rand(&chance) & 1023);
      spawn_bubble(f0, f0 + (f0 / 6), 2 + (int)(s_rand(&chance) & 1), (lvb * 145) >> 12);
    }
    lo_amp += (lvb * 340) >> 12;
    lo_f = 420 + (spd >> 1);
    lo_bw = 380;
    hi_amp += (lvb * 680) >> 12;
    hi_f = 1720 + spd * 3;
    hi_bw = 1350;
  }

  /* 3. WATER_RUSH: continuous surging channel torrent chasing behind us. */
  if (water_lvl[WATER_RUSH] > 12){
    int lv = water_lvl[WATER_RUSH];
    int surge = 3600 + (mix_sin((tick * 9) & MIX_ANGLE_MASK) >> 6)
                     + (mix_sin((tick * 17 + 700) & MIX_ANGLE_MASK) >> 7);
    int lvs = (lv * surge) >> 12;
    lo_amp += (lvs * 1020) >> 12;
    lo_f = 290 + (spd >> 1);
    lo_bw = 340;
    hi_amp += (lvs * 1120) >> 12;
    hi_f = 1420 + spd * 3;
    hi_bw = 1450;
    if ((int)(s_rand(&chance) & 255) < 42 + (spd >> 3)){
      int f0 = 420 + (int)(s_rand(&chance) & 767);
      spawn_bubble(f0, f0 + (f0 / 7), 2 + (int)(s_rand(&chance) & 1), (lvs * 125) >> 12);
    }
  }

  /* 4. WATER_LAKE: calm resonant basin filling and gentle lapping. */
  if (water_lvl[WATER_LAKE] > 12){
    int lv = water_lvl[WATER_LAKE];
    int lap = 3050 + (mix_sin((tick * 5) & MIX_ANGLE_MASK) >> 5)
                   + (mix_sin((tick * 11 + 1200) & MIX_ANGLE_MASK) >> 6);
    int lvlap = (lv * lap) >> 12;
    lo_amp += (lvlap * 640) >> 12;
    lo_f = 220 + (spd >> 2);
    lo_bw = 230;
    hi_amp += (lvlap * 540) >> 12;
    hi_f = 860 + spd;
    hi_bw = 740;
    if ((int)(s_rand(&chance) & 255) < 16 + (spd >> 4)){
      int f0 = 420 + (int)(s_rand(&chance) & 511);
      spawn_bubble(f0, f0 + (f0 / 6), 3 + (int)(s_rand(&chance) & 1), (lvlap * 115) >> 12);
    }
  }

  /* 5. WATER_OVERFLOW: continuous bright cresting spill over a rim or dam. */
  if (water_lvl[WATER_OVERFLOW] > 12){
    int lv = water_lvl[WATER_OVERFLOW];
    int crest = 3650 + (mix_sin((tick * 11) & MIX_ANGLE_MASK) >> 6);
    int lvc = (lv * crest) >> 12;
    lo_amp += (lvc * 860) >> 12;
    lo_f = 340 + (spd >> 1);
    lo_bw = 380;
    hi_amp += (lvc * 1080) >> 12;
    hi_f = 1580 + spd * 2;
    hi_bw = 1400;
    if ((int)(s_rand(&chance) & 255) < 48){
      int f0 = 560 + (int)(s_rand(&chance) & 1023);
      spawn_bubble(f0, f0 + (f0 / 6), 2 + (int)(s_rand(&chance) & 1), (lvc * 135) >> 12);
    }
  }

  /* 6. WATER_FALL: deep roaring curtain + plunging froth. */
  if (water_lvl[WATER_FALL] > 12){
    int lv = water_lvl[WATER_FALL];
    int roar = 3750 + (mix_sin((tick * 13) & MIX_ANGLE_MASK) >> 7);
    int lvf = (lv * roar) >> 12;
    lo_amp += (lvf * 1380) >> 12;
    lo_f = 195 + (spd >> 2);
    lo_bw = 280;
    hi_amp += (lvf * 1240) >> 12;
    hi_f = 1180 + spd * 2;
    hi_bw = 1550;
    if ((int)(s_rand(&chance) & 255) < 32){
      int f0 = 320 + (int)(s_rand(&chance) & 511);
      spawn_bubble(f0, f0 + (f0 / 7), 3, (lvf * 95) >> 12);
    }
  }

  /* 7. WATER_SURF: majestic ocean breakers (far warm roar vs near crash & receding foam). */
  if (water_lvl[WATER_SURF] > 12){
    int lv = water_lvl[WATER_SURF];
    surf_phase = (surf_phase + 2 + (spd >> 6)) & MIX_ANGLE_MASK;
    int s_wave = mix_sin(surf_phase) >> 4;
    int crest = s_max(0, s_wave);
    int retreat = s_max(0, -s_wave);
    int near_k = s_clamp(lv, 0, 4096);
    int surf_lo = ((lv * (440 + (crest * 780 >> 12))) >> 12);
    int surf_f = 155 + ((near_k * 115) >> 12) + ((crest * 165) >> 12);
    seed = mix_noise(buf, HALF_BLOCK, seed, surf_lo << 12, 0);
    mix_band(&water_surf_p, s_clamp((surf_f * pan_tint) >> 10, 110, 620) * 2, 240 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &water_surf_p);
    int foam = ((lv * near_k) >> 12) * (290 + (crest * 660 >> 12) + (retreat * 460 >> 12)) >> 12;
    hi_amp += foam;
    hi_f = 1120 + ((crest * 880 + retreat * 580) >> 12);
    hi_bw = 1450;
  }

  /* 8. WATER_UNDER: quiet, close, dark underwater pressure & rare slow deep bubbles. */
  if (water_lvl[WATER_UNDER] > 12){
    int lv = water_lvl[WATER_UNDER];
    int pulse = 3500 + (mix_sin((tick * 7) & MIX_ANGLE_MASK) >> 6);
    lo_amp += ((lv * 560 >> 12) * pulse) >> 12;
    lo_f = 120;
    lo_bw = 115;
    if ((int)(s_rand(&chance) & 511) < 6 + (spd >> 6)){
      int f0 = 210 + (int)(s_rand(&chance) & 127);
      spawn_bubble(f0, f0 + 48, 5 + (int)(s_rand(&chance) & 1), (lv * 105) >> 12);
    }
  }

  /* Apply blended flow noise beds with directional spectral tint. */
  if (lo_amp > 4){
    seed = mix_noise(buf, HALF_BLOCK, seed, s_min(lo_amp, 1750) << 12, 0);
    int f = s_clamp((lo_f * pan_tint) >> 10, 100, 950);
    mix_band(&water_lo_p, f * 2, s_clamp(lo_bw, 90, 800) * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &water_lo_p);
  }
  if (hi_amp > 4){
    seed = mix_noise(buf, HALF_BLOCK, seed, s_min(hi_amp, 1650) << 12, 0);
    int f = s_clamp((hi_f * pan_tint) >> 10, 480, 3400);
    mix_band(&water_hi_p, f * 2, s_clamp(hi_bw, 360, 2600) * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &water_hi_p);
  }

  /* Render all active delicate liquid droplet/bubble chirps. */
  for (int i = 0; i < BUBBLES; i++){
    struct DropBubble* b = &bubbles[i];
    if (!b->active) continue;
    int t = b->age++;
    if (t >= b->dur){
      b->active = 0;
      continue;
    }
    int hz = b->f_start + (b->f_end - b->f_start) * t / b->dur;
    int env = (t == 0) ? 3200 : ((b->dur - t) * 4096 / b->dur);
    env = (env * env) >> 12;
    int goal = ((b->amp * env) >> 12) << 12;
    b->tone.step = hz16_step(hz * 16);
    b->tone.slope = (goal - b->tone.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &b->tone, sine);
  }
}

/* ---- 4. Music engine, harbour stages, and eight villages' song --------- */

static int brightness(struct Sound* s, int pitch){
  int over = pitch / 256 - s->top;
  if (over <= 0) return 4096;
  if (over >= 36) return 512;
  return 4096 * 12 / (12 + over * 2);
}

/* The table that an instrument reads; NULL for the ones made by frequency modulation. */
static int* wave_for(struct Sound* s){
  if (s->wave_id == WAVE_GLASS_BOW) return wave_glass_bow;
  if (s->wave_id == WAVE_WOOD) return wave_wood;
  if (s->wave_id == WAVE_SHELL) return wave_shell;
  if (s->wave_id == WAVE_BOX_STR) return wave_box_str;
  if (s->wave_id == WAVE_BOX_BASS) return wave_box_bass;
  if (s->wave_id == WAVE_VOICES) return wave_voices;
  if (s->wave_id == WAVE_VILLAGE) return wave_village;
  if (s->wave_id == WAVE_SPRING) return wave_spring;
  if (s->wave_id == WAVE_BRASS) return wave_brass;
  return 0;
}

/* How loud a layer is at the moment, 0..4096; the villages' songs have layers below zero. */
static int gain_for_layer(int layer){
  if (layer >= 0 && layer < TRACKS) return layer_gain[layer];
  int v = -1 - layer;
  if (v >= 0 && v < VILLAGES) return village_gain[v];
  return 4096;
}

/* Begins a note, in a free voice or else in the quietest of those whose note is over (failing that the first). bend:
 * 1/256 semitones that it slides within its time. */
static void strike(struct Sound* s, int pitch, int loud, int time, int bend, int layer, int flags){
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
  v->flags = flags;
  v->age = 0;
  v->tone.level = 0;
  v->tone.phase = 0;
  v->tone.mphase = 0;
  v->tone.step = pitch_step(pitch);
  v->tone.mstep = s_mul16(v->tone.step, s->ratio << 8);
  v->tone.depth = ((s->index0 * INDEX_ONE / 100 * (128 + (loud >> 1))) >> 8) * v->bright >> 12;
}

/* Begins a stroke, in a free voice or else in the oldest one. */
static void strike_drum(int kind, int pitch, int loud, int time, int layer){
  struct Drum* d = &drums[0];
  for (int i = 0; i < DRUMS; i++){
    if (!drums[i].kind){
      d = &drums[i];
      break;
    }
    if (drums[i].age > d->age) d = &drums[i];
  }
  d->kind = kind;
  d->age = 0;
  d->dur = s_clamp(time, 8, 80);
  d->loud = s_clamp(loud, 1, 255);
  d->pitch = pitch;
  d->layer = layer;
  d->tone.phase = 0;
  d->tone.mphase = 0;
  d->tone.level = 0;
  d->band.y1 = d->band.y2 = 0;
}

/* A note of the score: a drum, one voice, or two that are a little out of tune against each other. */
static void play_note(struct Note* n, int layer){
  int inst = n->sound;
  if (inst < 0 || inst >= INST_COUNT) return;
  if ((inst >= INST_SAND_DRUM_LOW && inst <= INST_SAND_SHAKER) || inst == INST_SNARE){
    strike_drum(inst, n->pitch, n->loud, n->time, layer);
    return;
  }
  struct Sound* s = &sounds[inst];
  int pitch = n->pitch * 256 + ((int)n->shift - 128) * 4;
  /* Race final lap shifts up by one semitone (+256) for instant adrenaline! */
  if (race_lap_on && piece_id >= MUSIC_RACE_1 && piece_id <= MUSIC_RACE_4) pitch += 256;
  int bend = ((int)n->bend - 128) * 256;
  if (s->twin){
    strike(s, pitch - s->twin, n->loud, n->time, bend, layer, n->flags);
    strike(s, pitch + s->twin, n->loud, n->time, bend, layer, n->flags);
  } else {
    strike(s, pitch, n->loud, n->time, bend, layer, n->flags);
  }
  /* When climbing in rising air, flagged notes open upwards with an octave sheen. */
  if ((n->flags & NOTE_OPEN_CLIMB) && climb_open > 1400){
    strike(&sounds[INST_GLASS_BOW], pitch + 3072, (n->loud * climb_open) >> 14, n->time, bend, layer, 0);
  }
}

/* Half a block of all notes. Those that nobody can hear any more give their voice back. 0 if there was nothing to add.
 * */
static int render_music_voices(int* out){
  int used = 0;
  for (int i = 0; i < NOTES; i++){
    struct Voice* v = &voices[i];
    struct Sound* s = v->sound;
    if (!s) continue;
    if (v->rising > 0){
      v->level += (UNIT28 - v->level) / v->rising;
      v->rising--;
    } else if (v->left > 0){
      v->level -= MIX_MULH(v->level - s->sustain, s->decay);
    }
    if (v->left > 0) v->left--;
    else {
      v->rising = 0;
      v->level -= MIX_MULH(v->level, s->release);
    }
    if (v->level < UNIT28 / 700 && !v->rising){
      v->sound = 0;
      continue;
    }
    int lg = gain_for_layer(v->layer);
    int goal = (MIX_MULH(v->level, v->loud) >> 12) * lg;
    if (goal < NOTE_QUIET && !v->rising && (v->left <= 0 || !s->sustain || !lg)){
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
    if (s->wobble && v->age > 24){
      int ramp = s_min(v->age - 24, 64);
      int depth = s->wobble * ramp / 64;
      p += (mix_sin(v->age * 84) * depth) >> 16;
      moved = 1;
    }
    v->age++;
    if (moved){
      v->tone.step = pitch_step(p);
      v->tone.mstep = s_mul16(v->tone.step, s->ratio << 8);
    }
    int target_depth = s->index1 * INDEX_ONE / 100 * v->bright >> 12;
    if (climb_open > 0) target_depth += (target_depth * climb_open) >> 14;
    v->tone.depth -= MIX_MULH(v->tone.depth - target_depth, s->dull);
    v->tone.slope = (goal - v->tone.level) / HALF_BLOCK;
    if (v->wave) mix_wave(out, HALF_BLOCK, &v->tone, v->wave);
    else mix_tone(out, HALF_BLOCK, &v->tone, sine);
    used = 1;
  }
  return used;
}

/* Render hand drums on damp sand, driftwood clave, and shell-sand shaker. */
static int render_drums(int* out){
  int buf[HALF_BLOCK];
  int used = 0;
  for (int i = 0; i < DRUMS; i++){
    struct Drum* d = &drums[i];
    if (!d->kind) continue;
    int t = d->age++;
    if (t >= d->dur){
      d->kind = 0;
      continue;
    }
    int lg = gain_for_layer(d->layer);
    if (lg <= 0) continue;
    int k = (d->dur - t) * 256 / d->dur;
    int env = (k * k) >> 4;
    int amp = (((d->loud * lg) >> 12) * env) >> 8;

    if (d->kind == INST_SAND_DRUM_LOW){
      /* Deep palm thump on damp sand: warm pitch drop + soft sandy skin tap. */
      int f = s_clamp(118 - t * 6, 56, 125);
      d->tone.step = hz16_step(f * 16);
      d->tone.mstep = hz16_step((f * 2) * 16);
      d->tone.depth = ((t < 3 ? 65 : 14) * INDEX_ONE) / 100;
      int goal = (amp * 360) << 4;
      d->tone.slope = (goal - d->tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &d->tone, sine);
      if (t < 6){
        seed = mix_noise(buf, HALF_BLOCK, seed, (amp * 140 >> 8) << 12, 0);
        mix_band(&d->band, 520 * 2, 480 * 2);
        mix_pole_add(out, buf, HALF_BLOCK, &d->band);
      }
    } else if (d->kind == INST_SAND_DRUM_MID){
      /* Open hand-drum slap / woody finger tone on damp sand. */
      int f = s_clamp(225 - t * 5 + (d->pitch - 60) * 6, 140, 380);
      d->tone.step = hz16_step(f * 16);
      d->tone.mstep = hz16_step((f * 16 / 10) * 16);
      d->tone.depth = ((t < 4 ? 85 : 18) * INDEX_ONE) / 100;
      int goal = (amp * 290) << 4;
      d->tone.slope = (goal - d->tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &d->tone, sine);
      if (t < 8){
        seed = mix_noise(buf, HALF_BLOCK, seed, (amp * 160 >> 8) << 12, 0);
        mix_band(&d->band, 1250 * 2, 900 * 2);
        mix_pole_add(out, buf, HALF_BLOCK, &d->band);
      }
    } else if (d->kind == INST_WOOD_CLACK){
      /* Crisp hollow driftwood clave / shell click / clockwork tick. */
      int f = s_clamp(880 + (d->pitch - 60) * 24, 520, 1950);
      d->tone.step = hz16_step(f * 16);
      d->tone.mstep = hz16_step((f * 25 / 10) * 16);
      d->tone.depth = ((t < 3 ? 120 : 16) * INDEX_ONE) / 100;
      int goal = (amp * 245) << 4;
      d->tone.slope = (goal - d->tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &d->tone, sine);
    } else if (d->kind == INST_SAND_SHAKER){
      /* Light dry sand-in-shell shaker brush. */
      int f = s_clamp(2600 + (d->pitch - 60) * 35, 1800, 4200);
      seed = mix_noise(buf, HALF_BLOCK, seed, (amp * 175 >> 8) << 12, 0);
      mix_band(&d->band, f * 2, 1600 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &d->band);
    } else if (d->kind == INST_SNARE){
      /* Tight snappy arcade snare drum: crisp shell pop + bright snare wires. */
      int f = s_clamp(205 - t * 6, 130, 215);
      d->tone.step = hz16_step(f * 16);
      d->tone.mstep = hz16_step((f * 23 / 10) * 16);
      d->tone.depth = ((t < 3 ? 110 : 18) * INDEX_ONE) / 100;
      int goal = (t < 8) ? ((amp * 270) << 4) : 0;
      d->tone.slope = (goal - d->tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &d->tone, sine);
      seed = mix_noise(buf, HALF_BLOCK, seed, (amp * 310 >> 8) << 12, 0);
      mix_band(&d->band, 2150 * 2, 1700 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &d->band);
    }
    used = 1;
  }
  return used;
}

/* To the beginning of a track; one without notes counts as done. */
static void start_track(struct Cursor* c, struct Track* t){
  c->next = (music && t->count > 0) ? &music->note[t->first] : 0;
  c->left = t->count;
  c->now = 0;
  c->done = (t->count <= 0 || t->blocks <= 0);
}

/* One block further: strikes what is due, unless the layer is silent. At its end the track goes back to `again` or is
 * done. */
static void step_track(struct Cursor* c, struct Track* t, int layer, int active){
  if (c->done || !t->blocks) return;
  while (c->left > 0 && c->next->at <= c->now){
    if (active) play_note(c->next, layer);
    c->next++;
    c->left--;
  }
  c->now++;
  if (c->now >= t->blocks){
    if (t->again >= 0){
      c->now = t->again;
      c->next = &music->note[t->first];
      c->left = t->count;
      while (c->left > 0 && c->next->at < c->now){
        c->next++;
        c->left--;
      }
    } else {
      c->done = 1;
    }
  }
}

/* Another piece from its first bar, with its layers at once where they belong. What still sounds of the last one may
 * ring out. */
static void begin_piece(int id){
  for (int i = 0; i < NOTES; i++){
    if (voices[i].layer >= 0) voices[i].left = 0;
  }
  for (int i = 0; i < DRUMS; i++) drums[i].kind = 0;
  piece_id = id;
  piece = 0;
  now = 0;
  if (!music || id <= 0 || id >= PIECES) return;
  struct Piece* p = &music->piece[id];
  if (p->tracks <= 0) return;
  piece = p;
  int fade = p->fade > 0 ? p->fade : FADE_BLOCKS;
  layer_step = s_max(1, 4096 / fade);
  int mask = wanted_layers >= 0 ? wanted_layers : p->on;
  for (int k = 0; k < TRACKS; k++){
    start_track(&cursor[k], &p->track[k]);
    layer_goal[k] = (k < p->tracks && (mask & (1 << k))) ? 4096 : 0;
    layer_gain[k] = layer_goal[k];
  }
  /* Align village cursors to the bar start when entering the Harbour. */
  if (id == MUSIC_HARBOUR){
    for (int v = 0; v < VILLAGES; v++) start_track(&v_cursor[v], &music->village[v]);
  }
}

/* The piece that plays fades out first; asked for again while it plays, nothing happens. */
void synth_music(int id){
  id = s_clamp(id, 0, PIECES - 1);
  if (id == piece_id && music_xfade_dir >= 0) return;
  after_piece = id;
  wanted_layers = -1;
  if (piece && id != piece_id){
    music_xfade_dir = -1;
  } else {
    begin_piece(id);
    music_xfade = 0;
    music_xfade_dir = 1;
  }
}

/* Which layers of the piece are to be heard, a bit for each; they fade there. */
void synth_layers(int mask){
  wanted_layers = mask;
  if (!piece) return;
  for (int k = 0; k < TRACKS; k++){
    layer_goal[k] = (k < piece->tracks && (mask & (1 << k))) ? 4096 : 0;
  }
}

/* How near a settlement is, 0..255: so loud is its song. */
void synth_village(int village, int near){
  if (village >= 0 && village < VILLAGES){
    village_near[village] = s_clamp(near, 0, 255);
  }
}

/* In the last lap the races' pieces are a semitone higher and a tenth faster. */
void synth_race_lap(int last_lap){
  race_lap_on = last_lap ? 1 : 0;
}

/* The longer the day lasts the more layers its piece has. */
void synth_wave(int wave){
  wave_lvl = s_clamp(wave, 0, 20);
  if (piece_id == MUSIC_LONG_DAY){
    int m = 1;
    if (wave_lvl >= 1) m |= 2;
    if (wave_lvl >= 3) m |= 4;
    if (wave_lvl >= 5) m |= 8;
    if (wave_lvl >= 8) m |= 16;
    if (wave_lvl >= 12) m |= 32;
    if (wave_lvl >= 15) m |= 64;
    synth_layers(m);
  }
}

/* Once a block: fades between pieces and layers, and a step of every track. */
static void conduct(void){
  /* Smooth piece crossfade. */
  if (music_xfade_dir < 0){
    music_xfade -= music_xfade_step;
    if (music_xfade <= 0){
      music_xfade = 0;
      begin_piece(after_piece);
      music_xfade_dir = 1;
    }
  } else if (music_xfade_dir > 0){
    music_xfade += music_xfade_step;
    if (music_xfade >= 4096){
      music_xfade = 4096;
      music_xfade_dir = 0;
    }
  }

  /* Smooth layer fades (equally gentle going down as up). */
  if (piece){
    int steps = 1;
    /* Race final lap runs ~9.5% faster by taking an extra tick every 11 blocks. */
    if (race_lap_on && piece_id >= MUSIC_RACE_1 && piece_id <= MUSIC_RACE_4){
      if (++race_lap_acc >= 11){
        race_lap_acc = 0;
        steps = 2;
      }
    }
    for (int st = 0; st < steps; st++){
      for (int k = 0; k < piece->tracks; k++){
        if (layer_gain[k] < layer_goal[k]) layer_gain[k] = s_min(layer_gain[k] + layer_step, layer_goal[k]);
        else if (layer_gain[k] > layer_goal[k]) layer_gain[k] = s_max(layer_gain[k] - layer_step, layer_goal[k]);
        step_track(&cursor[k], &piece->track[k], k, layer_gain[k] > 0 || layer_goal[k] > 0);
      }
      now++;
    }
  }

  /* Eight settlements' 4-bar songs: active when flying near each settlement. */
  if (music){
    for (int v = 0; v < VILLAGES; v++){
      int g = s_clamp(village_near[v] * 22, 0, 4096);
      if (village_gain[v] < g) village_gain[v] = s_min(village_gain[v] + 10, g);
      else if (village_gain[v] > g) village_gain[v] = s_max(village_gain[v] - 10, g);
      if (music->village[v].blocks > 0){
        if (v_cursor[v].next == 0 && !v_cursor[v].done) start_track(&v_cursor[v], &music->village[v]);
        step_track(&v_cursor[v], &music->village[v], -1 - v, village_gain[v] > 16);
      }
    }
  }
}

/* ---- 5. Effects, Hums, and Mechanical Spring --------------------------- */

static void spawn_effect_shifted(int sound, int loud, int shift){
  if (sound <= 0 || sound >= SFX_TOTAL || loud <= 0) return;
  loud = s_clamp(loud, 1, 255);
  int min_gap = 8;
  if (sound == SFX_STONE_TICK || sound == SFX_HIT_TIN || sound == SFX_HIT_ARMOUR) min_gap = 5;
  else if (sound == SFX_GUN_OURS) min_gap = 12;
  else if (sound == SFX_GUN_THEIRS || sound == SFX_FLAK || sound == SFX_BULLET_PASS) min_gap = 6;
  if (tick - sfx_last_tick[sound] < min_gap) return;
  sfx_last_tick[sound] = tick;

  for (int i = 0; parts[i].sound; i++){
    if (parts[i].sound != sound) continue;
    struct Run* r = &runs[0];
    for (int k = 0; k < RUNS; k++){
      if (!runs[k].part){
        r = &runs[k];
        break;
      }
      if (runs[k].age > r->age) r = &runs[k];
    }
    r->part = &parts[i];
    r->age = 0;
    r->loud = loud;
    r->shift = shift;
    r->tone.phase = 0;
    r->tone.mphase = 0;
    r->tone.level = 0;
    r->band.y1 = r->band.y2 = 0;
  }
}

/* An effect without a place, loud 0..255. Those that come often get another pitch every time. */
void synth_effect(int sound, int loud){
  if (sound <= 0 || sound >= SFX_TOTAL || loud <= 0) return;
  int shift = 0;
  if (sound == SFX_STONE_TICK){
    shift = ((int)(s_rand(&chance) & 7) - 3) * 140;
  } else if (sound == SFX_GUN_OURS || sound == SFX_GUN_THEIRS){
    /* Organic wandering pitch so 12/s sustained fire never sounds mechanical. */
    shift = ((int)(s_rand(&chance) % 11) - 5) * 28;
  } else if (sound == SFX_DROP_SAND || sound == SFX_GIANT_STEP || sound == SFX_RUNNER_STEP ||
             sound == SFX_FLAK || sound == SFX_BLAST_SMALL || sound == SFX_BLAST_MED){
    shift = ((int)(s_rand(&chance) & 7) - 3) * 48;
  }
  spawn_effect_shifted(sound, loud, shift);
}

/* An effect at a distance: quieter and lower from there, silent beyond 600 m. extra: hits or victories in a row, which
 * make it ring higher. */
void synth_shot(int kind, int dist_m, int extra){
  if (kind <= 0 || kind >= SFX_COUNT) return;
  int d = s_clamp(dist_m, 0, 1000);
  if (d >= 600) return;
  int loud = (d <= 20) ? 235 : (235 * (600 - d) / 580);
  if (d > 120) loud = (loud * (660 - d)) / 540;
  loud = s_clamp(loud, 18, 245);

  int shift = 0;
  if (kind == SFX_GUN_OURS || kind == SFX_GUN_THEIRS){
    shift = ((int)(s_rand(&chance) % 11) - 5) * 28;
    if (d > 80) shift -= d / 2;
  } else if (kind == SFX_HIT_TIN){
    /* Subtle uplifting pitch nudge on rapid hits + tiny natural variation. */
    int c = s_clamp(extra, 0, 8);
    shift = c * 36 + ((int)(s_rand(&chance) & 3) - 1) * 18;
  } else if (kind == SFX_BLAST_SMALL || kind == SFX_BLAST_MED || kind == SFX_BLAST_LARGE || kind == SFX_FLAK){
    /* Far explosions drop slightly darker/lower across the distance. */
    shift = ((int)(s_rand(&chance) & 7) - 3) * 42 - (d > 70 ? (d - 70) * 2 : 0);
  }
  spawn_effect_shifted(kind, loud, shift);

  /* Kill chain bell: 8 joyful ascending steps (D5..F#6) climbing with the chain! */
  if (kind == SFX_KILL){
    static int chain_midi[8] = {74, 76, 78, 81, 83, 86, 88, 90};
    int step = s_clamp(extra > 0 ? extra : 1, 1, 8) - 1;
    int p = chain_midi[step] * 256;
    chain_t.phase = 0;
    chain_t.mphase = 0;
    chain_t.step = pitch_step(p);
    chain_t.mstep = s_mul16(chain_t.step, 512 << 8);
    chain_t.depth = (75 * INDEX_ONE) / 100;
    chain_t.level = 0;
    chain_age = 0;
    chain_dur = 68 + step * 6;
    chain_amp = 420 + step * 18;
  }
}

/* 0..256: how near a lock is; it ticks faster and faster, then sounds steadily. */
void synth_lock(int lock){ lock_val = s_clamp(lock, 0, 256); }
/* 0..256: how near a seeker of theirs is. */
void synth_warn(int warn){ warn_val = s_clamp(warn, 0, 256); }

/* Our own engine from now on. A roll and the begin of a boost have a sound of their own. */
void synth_engine(int plane, int speed, int throttle, int flags){
  if ((flags & ENG_ROLL) && !(eng_prev_flags & ENG_ROLL)){
    synth_effect(SFX_ROLL, 215);
  }
  if ((flags & ENG_BOOST) && !(eng_prev_flags & ENG_BOOST)){
    synth_effect(SFX_INT_BOOST_CRACK, 235);
  }
  eng_prev_flags = flags;
  eng_plane = s_clamp(plane, 0, PLANE_COUNT - 1);
  eng_speed = s_clamp(speed, 0, 24000);
  eng_throttle = s_clamp(throttle, 0, 255);
  eng_flags = flags;
}

/* Somebody else's engine in one of a few slots; approach and speed in the units of audio_other. */
void synth_other(int slot, int kind, int speed, int dist_m, int approach, int pan){
  if (slot < 0 || slot >= OTHER_SLOTS) return;
  others[slot].kind = s_clamp(kind, 0, OTHER_COUNT - 1);
  others[slot].speed = s_clamp(speed, 0, 24000);
  others[slot].dist = s_clamp(dist_m, 0, 1000);
  others[slot].approach = s_clamp(approach, -20000, 20000);
  others[slot].pan = s_clamp(pan, -128, 127);
}

/* Render kill chain bell, missile lock ticks/tone, and incoming missile warning. */
static void render_lock_warn(int* out){
  /* 1. Kill chain climbing bell (1..8). */
  if (chain_dur > 0){
    int t = chain_age++;
    if (t >= chain_dur){
      chain_dur = 0;
      chain_t.level = 0;
    } else {
      int k = (chain_dur - t) * 256 / chain_dur;
      int env = (k * k) >> 4;
      int goal = ((chain_amp * env) >> 12) << 11;
      chain_t.depth = (((75 - t * 65 / chain_dur) * INDEX_ONE) / 100);
      chain_t.slope = (goal - chain_t.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &chain_t, sine);
    }
  }

  /* 2. Missile lock closing (1..255 accelerating ticks) -> locked (256 steady tone). */
  if (lock_val >= 256){
    int shim = 3550 + (mix_sin((tick * 150) & MIX_ANGLE_MASK) >> 5);
    lock_t.step = hz16_step(1760 * 16);
    lock_t2.step = hz16_step(2640 * 16);
    int g1 = ((310 * shim) >> 12) << 11;
    int g2 = ((135 * shim) >> 12) << 11;
    lock_t.slope = (g1 - lock_t.level) / HALF_BLOCK;
    lock_t2.slope = (g2 - lock_t2.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &lock_t, sine);
    mix_wave(out, HALF_BLOCK, &lock_t2, sine);
  } else if (lock_val > 0){
    int period = 52 - (lock_val * 41 / 255);
    if (++lock_acc >= period){
      lock_acc = 0;
      int hz = 1140 + (lock_val * 540 / 255);
      lock_t.step = hz16_step(hz * 16);
      lock_t.level = 420 << 11;
    }
    if (lock_t.level > 0){
      lock_t.slope = -lock_t.level / (HALF_BLOCK * 3);
      mix_wave(out, HALF_BLOCK, &lock_t, sine);
      if (lock_t.level < 4096) lock_t.level = 0;
    }
    lock_t2.level = 0;
  } else {
    lock_acc = 0;
    lock_t.level = 0;
    lock_t2.level = 0;
  }

  /* 3. Enemy missile behind us: urgent alternating warning pips accelerating with nearness. */
  if (warn_val > 0){
    int period = 76 - (warn_val * 63 / 256);
    if (period < 12) period = 12;
    if (++warn_acc >= period){
      warn_acc = 0;
      warn_tog = !warn_tog;
      int hz = (warn_tog ? 1320 : 980) + (warn_val >> 1);
      warn_t.step = hz16_step(hz * 16);
      warn_t.level = (440 + (warn_val >> 1)) << 11;
    }
    if (warn_t.level > 0){
      warn_t.slope = -warn_t.level / (HALF_BLOCK * 4);
      mix_wave(out, HALF_BLOCK, &warn_t, sine);
      if (warn_t.level < 4096) warn_t.level = 0;
    }
  } else {
    warn_acc = 0;
    warn_t.level = 0;
  }
}

/* Eight futuristic sci-fi jet & racer engine profiles:
 * turbine, pulse jet, ion drive, ramjet, plasma twin, sky-league racer,
 * heavy fusion, and crystal core flagship. */
struct PlaneEng {
  int core_hz;                       /* deep jet core hum Hz */
  int whine_hz;                      /* turbine compressor whine base Hz */
  int whine_span;                    /* whine Hz climb across speed */
  int ratio;                         /* core FM ratio (256 = 1:1) */
  int fm_idx;                        /* harmonic texture depth */
  int pulse_rate;                    /* pulse/flutter rate (ticks) */
  int pulse_depth;                   /* modulation depth (0..1100) */
  int body_hz;                       /* deep turbulent jet body noise Hz */
  int body_amt;                      /* jet exhaust body noise gain */
};

static struct PlaneEng plane_eng[PLANE_COUNT] = {
  /* 0 MARTIN (turbine jet) */   { 84,  680, 620, 256,  55,  45,  140, 230, 340},
  /* 1 PULSE JET */              { 64,  520, 460, 384, 145, 115,  960, 260, 360},
  /* 2 ION DRIVE */              {142,  940, 740, 512,  35,  32,  180, 420, 175},
  /* 3 RAMJET */                 { 76,  840, 820, 256,  75,  60,  120, 340, 460},
  /* 4 PLASMA TWIN */            {108,  740, 640, 640, 150,  88,  420, 290, 310},
  /* 5 SKY-LEAGUE RACER */       {116,  920, 860, 512,  85,  72,  210, 310, 350},
  /* 6 HEAVY FUSION */           { 52,  440, 380, 256, 130,  38,  480, 170, 430},
  /* 7 CRYSTAL CORE */           { 92,  810, 690, 512,  65,  54,  240, 250, 320}
};

/* Render our futuristic jet engine: turbine whine + deep jet exhaust body,
 * supersonic crack & roar on boost, pneumatic brake hiss, dive strain,
 * low-hull cockpit alarm, sunlight lance, and race wing drift. */
static void render_engine(int* out){
  int buf[HALF_BLOCK];
  int run = (eng_flags & ENG_RUNNING) ? 1 : 0;
  int goal = run ? s_clamp(1500 + eng_throttle * 10, 1300, 4096) : 0;
  eng_lvl += (goal - eng_lvl) >> 3;
  if (eng_lvl <= 8 && eng_boost_lvl <= 8 && eng_brake_lvl <= 8 &&
      eng_lance_lvl <= 8 && eng_drift_lvl <= 8 && !(eng_flags & ENG_LOW_HULL)){
    eng_t0.level = 0;
    eng_t1.level = 0;
    eng_whistle_t.level = 0;
    eng_alarm_t.level = 0;
    eng_lance_t.level = 0;
    return;
  }

  eng_speed_s += (eng_speed - eng_speed_s) >> 3;
  struct PlaneEng* pe = &plane_eng[eng_plane];
  int spd_k = s_clamp((eng_speed_s - 3500) * 256 / 14500, 0, 320);
  if (eng_flags & ENG_DIVE) spd_k += 46;
  if (eng_flags & ENG_BRAKE) spd_k = s_max(0, spd_k - 55);
  int pulse = 3520 + (((mix_sin((tick * pe->pulse_rate) & MIX_ANGLE_MASK) >> 6) * pe->pulse_depth) >> 10);

  if (eng_lvl > 8){
    /* 1. Deep jet core hum (low resonant engine body). */
    int core_hz = pe->core_hz + (pe->core_hz * spd_k) / 380;
    eng_t0.step = hz16_step(core_hz * 16);
    eng_t0.mstep = s_mul16(eng_t0.step, pe->ratio << 8);
    eng_t0.depth = ((pe->fm_idx + (spd_k >> 3)) * INDEX_ONE) / 100;
    int g0 = (((eng_lvl * 215) >> 12) * pulse) >> 12;
    eng_t0.slope = ((g0 << 11) - eng_t0.level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &eng_t0, sine);

    /* 2. Singing jet turbine whine (clean compressor spool tracking speed). */
    int wh_hz = pe->whine_hz + (pe->whine_span * spd_k) / 256;
    eng_t1.step = hz16_step(wh_hz * 16);
    int g1 = ((eng_lvl * (92 + (spd_k >> 2))) >> 12);
    eng_t1.slope = ((g1 << 11) - eng_t1.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &eng_t1, eng_plane == 2 || eng_plane == 7 ? wave_glass_bow : sine);

    /* 3. Deep turbulent jet exhaust roar body. */
    int bg = (((eng_lvl * pe->body_amt) >> 12) * pulse) >> 12;
    if (bg > 8){
      seed = mix_noise(buf, HALF_BLOCK, seed, bg << 11, 0);
      mix_band(&eng_noise_p, s_clamp((pe->body_hz + (spd_k >> 1)) * 2, 220, 4200), 340 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &eng_noise_p);
    }
  } else {
    eng_t0.level = 0;
    eng_t1.level = 0;
  }

  /* Boost: thunderous afterburner roar + surging high turbine shriek (onset crack via SFX_BOOST_CRACK). */
  int b_goal = (run && (eng_flags & ENG_BOOST)) ? 4096 : 0;
  eng_boost_lvl += (b_goal - eng_boost_lvl) >> 2;
  if (eng_boost_lvl > 16){
    seed = mix_noise(buf, HALF_BLOCK, seed, ((eng_boost_lvl * 980) >> 12) << 12, 0);
    mix_band(&eng_boost_p, (240 + spd_k) * 2, 460 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &eng_boost_p);
    int whz = 1280 + spd_k * 2;
    eng_whistle_t.step = hz16_step(whz * 16);
    int wg = ((eng_boost_lvl * 145) >> 12) << 11;
    eng_whistle_t.slope = (wg - eng_whistle_t.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &eng_whistle_t, sine);
  } else {
    eng_whistle_t.level = 0;
  }

  /* Brake: crisp pneumatic airbrake hiss (high airy drag venting). */
  int br_goal = (run && (eng_flags & ENG_BRAKE)) ? 4096 : 0;
  eng_brake_lvl += (br_goal - eng_brake_lvl) >> 2;
  if (eng_brake_lvl > 16){
    seed = mix_noise(buf, HALF_BLOCK, seed, ((eng_brake_lvl * 620) >> 12) << 12, 0);
    mix_band(&eng_noise_p, 2250 * 2, 1450 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &eng_noise_p);
  }

  /* Sunlight lance beam: searing crystalline ray hum. */
  int ln_goal = (eng_flags & ENG_LANCE) ? 4096 : 0;
  eng_lance_lvl += (ln_goal - eng_lance_lvl) >> 2;
  if (eng_lance_lvl > 16){
    int vib = mix_sin((tick * 75) & MIX_ANGLE_MASK) >> 12;
    eng_lance_t.step = hz16_step((620 + vib) * 16);
    eng_lance_t.mstep = hz16_step((1860 - vib) * 16);
    eng_lance_t.depth = (125 * INDEX_ONE) / 100;
    int lg = ((eng_lance_lvl * 250) >> 12) << 11;
    eng_lance_t.slope = (lg - eng_lance_t.level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &eng_lance_t, sine);
  } else {
    eng_lance_t.level = 0;
  }

  /* Wing drift sparks (races): crisp continuous electric sizzle + bright crackles. */
  int dr_goal = (run && (eng_flags & ENG_DRIFT)) ? 4096 : 0;
  eng_drift_lvl += (dr_goal - eng_drift_lvl) >> 2;
  if (eng_drift_lvl > 16){
    int spark = ((s_rand(&chance) & 3) == 0) ? 4200 : 2500;
    seed = mix_noise(buf, HALF_BLOCK, seed, ((((eng_drift_lvl * 440) >> 12) * spark) >> 12) << 12, 0);
    mix_band(&eng_drift_p, (2750 + (int)(s_rand(&chance) & 511)) * 2, 1800 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &eng_drift_p);
  }

  /* Last third of hull: slow understated cockpit alarm tucked under everything (~1.1 Hz). */
  if (eng_flags & ENG_LOW_HULL){
    eng_alarm_acc = (eng_alarm_acc + 1) % 220;
    int on = (eng_alarm_acc < 22) || (eng_alarm_acc >= 36 && eng_alarm_acc < 58);
    int ahz = (eng_alarm_acc < 30) ? 520 : 440;
    eng_alarm_t.step = hz16_step(ahz * 16);
    int ag = on ? (165 << 11) : 0;
    eng_alarm_t.slope = (ag - eng_alarm_t.level) / HALF_BLOCK;
    mix_wave(out, HALF_BLOCK, &eng_alarm_t, sine);
  } else {
    eng_alarm_acc = 0;
    eng_alarm_t.level = 0;
  }
}

/* Render up to 4 nearest other aircraft with Doppler shift: alien craft emit a
 * dark ominous throbbing hum with beating; race rivals emit bright turbine hum. */
static void render_others(int* out){
  static int base_hz[OTHER_COUNT] = {0, 68, 98, 48, 128, 34, 140};
  static int beat_hz[OTHER_COUNT] = {0,  6,  9,  4,  13,  3,   0};
  static int mod_idx[OTHER_COUNT] = {0, 115, 130, 145, 165, 135, 65};
  for (int i = 0; i < OTHER_SLOTS; i++){
    struct OtherEng* o = &others[i];
    int goal = 0;
    if (o->kind > OTHER_NONE && o->kind < OTHER_COUNT && o->dist < 500){
      int inv = 500 - o->dist;
      goal = (inv * inv) / 70;
      if (goal > 4096) goal = 4096;
    }
    o->lvl += (goal - o->lvl) >> 3;
    if (o->lvl <= 12){
      o->t.level = 0;
      o->t2.level = 0;
      continue;
    }
    /* Acoustic Doppler factor (256 = 1.0x; c_sound ~ 34000 cm/s). */
    int denom = s_clamp(34000 - o->approach, 19000, 54000);
    int dop = s_clamp((34000 * 256) / denom, 160, 440);
    int spd_add = s_clamp(o->speed / 220, 0, 95);
    int hz = ((base_hz[o->kind] + spd_add) * dop) >> 8;
    hz = s_clamp(hz, 28, 680);
    int throb = beat_hz[o->kind] > 0
      ? (3100 + (mix_sin((tick * (beat_hz[o->kind] * 14)) & MIX_ANGLE_MASK) >> 5))
      : 3800;
    o->t.step = hz16_step(hz * 16);
    o->t.mstep = s_mul16(o->t.step, (o->kind == OTHER_RACER ? 512 : 384) << 8);
    o->t.depth = (mod_idx[o->kind] * INDEX_ONE) / 100;
    int g = ((((o->lvl * 215) >> 12) * throb) >> 12) << 11;
    o->t.slope = (g - o->t.level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &o->t, sine);

    /* Detuned dark companion oscillator creates real physical beating on alien fly-bys! */
    if (beat_hz[o->kind] > 0){
      int hz2 = hz + beat_hz[o->kind];
      o->t2.step = hz16_step(hz2 * 16);
      int g2 = ((o->lvl * 145) >> 12) << 11;
      o->t2.slope = (g2 - o->t2.level) / HALF_BLOCK;
      mix_wave(out, HALF_BLOCK, &o->t2, sine);
    } else {
      o->t2.level = 0;
    }
  }
}

/* Half a block of all effects, tones and noise. */
static void render_effects(int* out){
  int buf[HALF_BLOCK];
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
    int pitch = l->from * 256 + (l->to - l->from) * 256 * t / time + r->shift;
    int env = 4096;
    if (t < attack) env = 4096 * (t + 1) / attack;
    else {
      int k = (time - t) * 256 / (time - attack + 1);
      env = (k * k) >> 4;
    }
    int goal = (((l->level * r->loud) >> 8) * env) * 7 / 4;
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
      int f = s_clamp(MIX_MULH(step, RATE / 2) * 2, 140, 11000);
      mix_band(&r->band, f, s_max(f * index / 100, 70));
      seed = mix_noise(buf, HALF_BLOCK, seed, r->tone.level, slope);
      r->tone.level += slope * HALF_BLOCK;
      mix_pole_add(out, buf, HALF_BLOCK, &r->band);
    }
  }
}

/* How near, 0..255, a thing is that always makes a noise (HUM_*). */
void synth_hum(int which, int near){
  if (which >= 0 && which < HUM_COUNT) hum_near[which] = s_clamp(near, 0, 255);
}

/* A band of noise for the hum i that reaches the loudness `goal` at the end of this half block. The filter is only
 * computed when its band has moved. */
static void hum_noise(int* out, int i, int hz, int width, int goal){
  int buf[HALF_BLOCK];
  struct Tone* t = &hum_t[i][0];
  int slope = (goal - t->level) / HALF_BLOCK;
  seed = mix_noise(buf, HALF_BLOCK, seed, t->level, slope);
  t->level += slope * HALF_BLOCK;
  if (!goal && !slope) t->level = 0;
  int f = s_clamp(hz * 2, 120, 11000);
  int bw = s_clamp(width * 2, 80, 9000);
  if (f != hum_last_hz[i] || bw != hum_last_bw[i]){
    hum_last_hz[i] = f;
    hum_last_bw[i] = bw;
    mix_band(&hum_band[i], f, bw);
  }
  mix_pole_add(out, buf, HALF_BLOCK, &hum_band[i]);
}

/* All humming things, each with a slow wave of its own; the runners step instead. */
static void render_hums(int* out){
  /* Original phase offsets preserved for bit-identical LFO drift. */
  static int hum_phase[HUM_COUNT] = {5 * 389, 6 * 389, 7 * 389, 8 * 389, 10 * 389, 11 * 389};
  for (int i = 0; i < HUM_COUNT; i++){
    int goal = (hum_near[i] * hum_near[i]) >> 4;
    if (goal > hum_level[i] + 20) hum_level[i] += 20;
    else if (goal < hum_level[i] - 20) hum_level[i] -= 20;
    else hum_level[i] = goal;
    if (!hum_level[i] && !hum_t[i][0].level && !hum_t[i][1].level) continue;
    int lvl = hum_level[i];
    int drift = mix_sin((tick * 5 + hum_phase[i]) & MIX_ANGLE_MASK) >> 6;

    if (i == HUM_QUEEN_SWARM){
      /* Buzzing alien swarm around the Brood Queen. */
      int buzz = mix_sin((tick * 29) & MIX_ANGLE_MASK) >> 9;
      struct Tone* t = &hum_t[i][0];
      t->step = hz16_step((172 + buzz) * 16);
      t->mstep = hz16_step((344 + buzz * 2) * 16);
      t->depth = (165 * INDEX_ONE) / 100;
      int g = ((lvl * 1250) >> 12) << 4;
      t->slope = (g - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
      hum_noise(out, i, 960 + buzz * 4, 620, ((lvl * 620) >> 12) << 8);
    } else if (i == HUM_MOUTH_SAND){
      /* Dry loose sand streaming continuously into the Maw's funnel. */
      int flow = 3100 + (mix_sin((tick * 21) & MIX_ANGLE_MASK) >> 5);
      hum_noise(out, i, 1320 + drift / 5, 1150, (((lvl * 1650) >> 12) * flow >> 12) << 8);
    } else if (i == HUM_TOWER_CREAK){
      /* Strider: heavy carapace grinding on sand + structural groaning. */
      int grind = 2300 + (mix_sin((tick * 11) & MIX_ANGLE_MASK) >> 4);
      hum_noise(out, i, 440 + (grind >> 4), 380, (((lvl * 1750) >> 12) * grind >> 12) << 8);
    } else if (i == HUM_STEAM){
      /* Geothermal vent tower: warm steady high hiss. */
      hum_noise(out, i, 2150 + drift / 8, 1550, ((lvl * 1250) >> 12) << 8);
    } else if (i == HUM_RUNNERS){
      /* Tall striders stepping along the surf edge. */
      if (lvl > 40 && (tick % 110) == 20) synth_effect(SFX_RUNNER_STEP, s_min(175, hum_near[i]));
    } else if (i == HUM_THREAD){
      /* Wind humming along the tall tether rising into the sky. */
      int sw = 2800 + (mix_sin((tick * 13) & MIX_ANGLE_MASK) >> 5);
      struct Tone* t = &hum_t[i][0];
      t->step = hz16_step((294 + (drift >> 5)) * 16);
      t->mstep = hz16_step(588 * 16);
      t->depth = (35 * INDEX_ONE) / 100;
      int g = (((lvl * 1150) >> 12) * sw >> 12) << 4;
      t->slope = (g - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
    }
  }
}

/* The great spring: tension 0..255 decides how fast it ticks, winding that it is being wound up. */
void synth_spring(int tension, int winding, int near){
  spring_tension = s_clamp(tension, 0, 255);
  spring_winding = s_clamp(winding, 0, 255);
  spring_near = s_clamp(near, 0, 255);
}

/* The Warden's rotor as a great spring: its ticks get slower and lower as the tension runs out, and clicks climb while
 * the wind winds it up. */
static void render_spring(int* out){
  int goal = (spring_near * spring_near) >> 4;
  if (spring_lvl < goal) spring_lvl = s_min(spring_lvl + 32, goal);
  else if (spring_lvl > goal) spring_lvl = s_max(spring_lvl - 32, goal);
  if (spring_lvl <= 8 && spring_t.level <= 0 && spring_hum_t.level <= 0) return;

  if (spring_winding > 0){
    /* Wind ratcheting the spring back up: crisp rising clicks. */
    int period = s_clamp(28 - (spring_winding >> 4), 9, 26);
    spring_tick_acc++;
    if (spring_tick_acc >= period){
      spring_tick_acc = 0;
      int f = 680 + spring_tension * 4;
      spring_t.step = hz16_step(f * 16);
      spring_t.mstep = hz16_step((f * 27 / 10) * 16);
      spring_t.depth = (165 * INDEX_ONE) / 100;
      spring_t.level = ((spring_lvl * 3400) >> 12) << 7;
    }
  } else if (spring_tension > 2){
    /* Running down: tick interval slows from ~42 blocks (6 Hz) at full wind
     * down to ~175 blocks (1.4 Hz) when nearly spent, and pitch sags too! */
    int period = 175 - (spring_tension * 133 / 255);
    spring_tick_acc++;
    if (spring_tick_acc >= period){
      spring_tick_acc = 0;
      spring_tock = !spring_tock;
      int base_f = 540 + (spring_tension * 540 / 255);
      int f = spring_tock ? base_f : (base_f * 84 / 100);
      spring_t.step = hz16_step(f * 16);
      spring_t.mstep = hz16_step((f * 24 / 10) * 16);
      spring_t.depth = (135 * INDEX_ONE) / 100;
      spring_t.level = ((spring_lvl * 3200) >> 12) << 7;
    }
  }
  if (spring_t.level > 0){
    spring_t.slope = -spring_t.level / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &spring_t, sine);
  }
  /* Subtle metallic coil tension hum tracking remaining tension. */
  int coil_f = 135 + (spring_tension * 210 / 255);
  spring_hum_t.step = hz16_step(coil_f * 16);
  int cg = (spring_tension > 2 ? ((spring_lvl * (280 + spring_tension * 3)) >> 12) : 0) << 5;
  spring_hum_t.slope = (cg - spring_hum_t.level) / HALF_BLOCK;
  mix_wave(out, HALF_BLOCK, &spring_hum_t, wave_spring);
}

/* ---- 6. Radio voices (9 characters, radio bandpass + clicks at both ends) - */

/* Decode one 4-bit IMA ADPCM sample from the active radio line. */
static int radio_next_sample(void){
  if (radio_pos >= radio_total) return 0;
  int byte = radio_data[radio_pos >> 1];
  int nib = (radio_pos & 1) ? (byte >> 4) : (byte & 15);
  radio_pos++;
  int step = ima_step_tab[radio_idx];
  int diff = step >> 3;
  if (nib & 1) diff += step >> 2;
  if (nib & 2) diff += step >> 1;
  if (nib & 4) diff += step;
  if (nib & 8) radio_pred -= diff;
  else radio_pred += diff;
  radio_pred = s_clamp(radio_pred, -32768, 32767);
  radio_idx = s_clamp(radio_idx + ima_index_tab[nib], 0, 88);
  return radio_pred;
}

/* Look up (who, text) in voice.dat by binary search on FNV-1a hash.
 * Returns entry index >= 0 (setting *beats_out to duration in 60 Hz beats), or -1. */
int synth_line_lookup(int who, char* text, int* beats_out){
  if (!radio_file || radio_file->count <= 0 || !text) return -1;
  unsigned h = mix_line_hash(who, text);
  int lo = 0;
  int hi = radio_file->count - 1;
  while (lo <= hi){
    int mid = lo + ((hi - lo) >> 1);
    unsigned mh = radio_file->entry[mid].hash;
    if (mh == h){
      if (beats_out){
        /* 12.5 kHz ADPCM samples -> 60 Hz beats, plus 8 beats for radio click-in/click-out. */
        int smp = radio_file->entry[mid].samples;
        *beats_out = (smp / 125) * 3 / 5 + 8;
      }
      return mid;
    }
    if (mh < h) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

void synth_line_index(int idx){
  if (!radio_file || idx < 0 || idx >= radio_file->count){
    radio_active = 0;
    radio_phase = 0;
    return;
  }
  struct RadioEntry* e = &radio_file->entry[idx];
  if (e->samples <= 0){
    radio_active = 0;
    radio_phase = 0;
    return;
  }
  radio_data = ((unsigned char*)radio_file) + e->offset;
  radio_total = e->samples;
  radio_gain = e->gain > 0 ? e->gain : 4096;
  radio_pos = 0;
  radio_pred = 0;
  radio_idx = 0;
  radio_phase = 1;                   /* squelch click-in */
  radio_click_left = 7;              /* 28 ms crisp radio open click */
  radio_bp.y1 = radio_bp.y2 = 0;
  radio_lp.y1 = radio_lp.y2 = 0;
  radio_active = 1;
}

int synth_line(int who, char* text){
  int beats = 0;
  int idx = synth_line_lookup(who, text, &beats);
  if (idx < 0) return 0;
  synth_line_index(idx);
  return beats;
}

/* Ends the line over the radio with the click that every line ends with. */
void synth_line_stop(void){
  if (radio_active && radio_phase < 3){
    radio_phase = 3;
    radio_click_left = 7;
  } else {
    radio_active = 0;
    radio_phase = 0;
  }
}

/* 1 if nobody speaks. */
int synth_line_done(void){ return radio_active ? 0 : 1; }

/* Render full-rate 25 kHz radio voice with click-in, crisp radio bandpass, and click-out. */
static void render_radio(int* full){
  if (!radio_active) return;
  int buf[BLOCK];
  int filt[BLOCK];
  int g = (radio_gain * effect_gain) >> 12;

  if (radio_phase == 1 || radio_phase == 3){
    /* Crisp squelch key click + brief static burst at both ends of transmission. */
    int amp = (radio_click_left > 4) ? 580 : 280;
    seed = mix_noise(buf, BLOCK, seed, amp << 11, 0);
    mix_band(&radio_bp, 1850, 1400);
    mix_pole(filt, buf, BLOCK, &radio_bp);
    mix_add(full, filt, BLOCK, g);
    if (--radio_click_left <= 0){
      if (radio_phase == 1) radio_phase = 2;
      else {
        radio_phase = 0;
        radio_active = 0;
      }
    }
    return;
  }

  /* Phase 2: decode 50 samples of 12.5 kHz ADPCM speech, linearly upsample 2x
   * to 100 full-rate samples, and apply crisp cockpit radio bandpass coloration. */
  int prev_s = radio_pred;
  for (int i = 0; i < HALF_BLOCK; i++){
    int s = (radio_pos < radio_total) ? radio_next_sample() : 0;
    buf[i * 2] = ((prev_s + s) >> 1) << 11;
    buf[i * 2 + 1] = s << 11;
    prev_s = s;
  }
  /* Classic cockpit radio clarity: bandpass ~1350 Hz (keeps 350..3200 Hz intelligible)
   * blended lightly with direct body so voices stay effortless to understand. */
  mix_band(&radio_bp, 1380, 1550);
  mix_pole(filt, buf, BLOCK, &radio_bp);
  mix_add(full, filt, BLOCK, (g * 3050) >> 12);
  mix_add(full, buf, BLOCK, (g * 1250) >> 12);

  /* Faint background radio carrier hiss underneath voice. */
  seed = mix_noise(buf, BLOCK, seed, 55 << 11, 0);
  mix_band(&radio_lp, 2200, 1600);
  mix_pole(filt, buf, BLOCK, &radio_lp);
  mix_add(full, filt, BLOCK, g);

  if (radio_pos >= radio_total){
    radio_phase = 3;                 /* squelch click-out */
    radio_click_left = 7;
  }
}

/* ---- Acoustic room selection ------------------------------------------- */

void synth_room(int kind){
  if (kind < 0 || kind >= ROOM_COUNT || kind == room_kind) return;
  struct RoomKind* k = &rooms[kind];
  int same = room_kind >= 0 && k->delay[0] == rooms[room_kind].delay[0];
  room_kind = kind;
  room.gain = k->gain;
  room.damp = k->damp;
  if (!same){
    for (int i = 0; i < 4; i++) room.delay[i] = k->delay[i];
  }
}

/* ---- Master 4 ms block synthesis --------------------------------------- */

void synth_block(short* pcm){
  int full[BLOCK];
  int half[HALF_BLOCK];
  int send[HALF_BLOCK];
  int m_buf[HALF_BLOCK];
  int w_buf[HALF_BLOCK];
  int part[BLOCK];
  tick++;

  /* Smooth climb brilliance opening when rising in an updraft or LAYER_CLIMB. */
  int c_tgt = (air_updraft > 24 || layer_goal[3] > 0) ? 4096 : 0;
  if (climb_open < c_tgt) climb_open = s_min(climb_open + 28, c_tgt);
  else if (climb_open > c_tgt) climb_open = s_max(climb_open - 20, c_tgt);

  /* Smooth world ducking while radio voices speak. */
  int r_tgt = radio_active ? 2250 : 4096;
  radio_duck += r_tgt < radio_duck ? -s_min(radio_duck - r_tgt, 140)
                                   : s_min(r_tgt - radio_duck, 60);
  int total_duck = radio_duck;

  conduct();

  mix_clear(half, HALF_BLOCK);
  mix_clear(send, HALF_BLOCK);
  mix_clear(m_buf, HALF_BLOCK);
  mix_clear(w_buf, HALF_BLOCK);

  /* 1. Layered music, hand/snare drums, and eight settlements' songs. */
  int has_music = render_music_voices(m_buf);
  if (render_drums(m_buf)) has_music = 1;
  if (has_music){
    int alpha = (air_flags & AIR_UNDERWATER) ? 950 : (2450 + ((climb_open * 1350) >> 12));
    int lp = music_lp;
    for (int i = 0; i < HALF_BLOCK; i++){
      lp += ((m_buf[i] - lp) >> 12) * alpha;
      m_buf[i] = lp;
    }
    music_lp = lp;
    int mg = (((music_gain * total_duck) >> 12) * music_xfade) >> 12;
    mix_add(half, m_buf, HALF_BLOCK, mg);
    int msend = (mg * rooms[room_kind].music_send) >> 12;
    if (msend > 0) mix_add(send, m_buf, HALF_BLOCK, msend);
  }

  /* 2. Air, slope slides, water, effects, jet engines/lock/warn/Doppler, hums, spring. */
  render_air(w_buf);
  render_land(w_buf);
  render_water(w_buf);
  render_effects(w_buf);
  render_lock_warn(w_buf);
  render_engine(w_buf);
  render_others(w_buf);
  render_hums(w_buf);
  render_spring(w_buf);
  int wg = (effect_gain * total_duck) >> 12;
  mix_add(half, w_buf, HALF_BLOCK, wg);
  int wsend = (wg * rooms[room_kind].world_send) >> 12;
  if (wsend > 0) mix_add(send, w_buf, HALF_BLOCK, wsend);

  /* 3. Acoustic room reverberation. */
  int wet_goal = rooms[room_kind].wet;
  room_wet += wet_goal < room_wet ? -s_min(room_wet - wet_goal, 40) : s_min(wet_goal - room_wet, 32);
  if (room_wet > 16){
    mix_clear(part, HALF_BLOCK);
    mix_room(part, send, HALF_BLOCK, &room);
    mix_add(half, part, HALF_BLOCK, room_wet);
  }

  /* 4. Upsample half-rate mix to 25 kHz, mix radio speech, and limit < -1 dBFS. */
  last_half = mix_up_set(full, half, HALF_BLOCK, last_half);
  render_radio(full);

  int top = mix_peak(full, BLOCK);
  if (top > LOUDEST){
    int need = LOUDEST / (top >> 12);
    if (need < press) press = need;
  }
  if (press < 4096){
    mix_clear(part, BLOCK);
    mix_add(part, full, BLOCK, press);
    mix_out(pcm, part, BLOCK);
    press = s_min(press + 6, 4096);
  } else {
    mix_out(pcm, full, BLOCK);
  }
}
