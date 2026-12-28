/* Core audio synthesizer for OVERDRIVE 2; see audio.h and mix.h.
 *
 * Generates 4 ms blocks (BLOCK = 100 samples at 25 kHz mono 16-bit PCM) by
 * synthesizing internally at half rate (12,500 Hz, 50 samples per block) and
 * upsampling via mix_up_set(). Combines:
 *   - Our car's 4-stroke engine (five gears, shift cut & exhaust pop, load,
 *     drift strain, overdrive siren, rough idle) plus up to four nearby
 *     vehicles with Doppler shift.
 *   - Continuous wind, 13 road surface textures, speed-locked concrete joints,
 *     non-shrill angle-pitched drift squeal, wall/rail scrape, and passing
 *     object whooshes.
 *   - Layered radio music locked to 120 BPM with smooth +-6% lamp-beat tempo
 *     and phase sync, overdrive filter opening, analogue station tuning,
 *     tunnel thinning, and stall tearing.
 *   - Real-time text-driven formant voice synthesis (Lou, rivals, open-air
 *     voices, and ear-readable road pacenotes).
 *   - 58 one-shot effects, 10 continuous ambient/set-piece hums, and 9 FDN
 *     acoustic room presets. */
#include "mix.h"
#include "audio.h"

/* Provided by the game's platform layer (plat.c on guest, listen.c on host). */
void* plat_map_file(char* name, int* bytes);

#define NOTES 20                     /* concurrent melodic/chord music voices */
#define DRUMS 6                      /* concurrent drum/percussion voices */
#define RUNS 24                      /* concurrent one-shot effect parts */
#define PASSES 4                     /* concurrent passing object whooshes */
#define INDEX_ONE 20861              /* FM depth per radian of phase deviation */
#define HALF_IN(ms) (2147483647 / (ms) / 1000 * 5545)
#define UNIT28 268435456             /* 1.0 for voice envelopes */
#define NOTE_QUIET 4500              /* voice culling floor */
#define LOUDEST 118000000            /* soft limiter ceiling (~-1.1 dBFS) */
#define FADE_BLOCKS 400              /* default layer fade time: 1.6 s */

/* Wave selector for musical instruments. */
#define WAVE_FM 0
#define WAVE_SAW_WARM 1
#define WAVE_PULSE_WARM 2
#define WAVE_BASS_FAT 3
#define WAVE_SUB_ROUND 4
#define WAVE_NYLON 5
#define WAVE_CHOIR 6
#define WAVE_ORGAN 7

/* Basic integer helpers for portability between bcc and host gcc. */
static int s_abs(int a){ return a < 0 ? -a : a; }
static int s_min(int a, int b){ return a < b ? a : b; }
static int s_max(int a, int b){ return a > b ? a : b; }
static int s_clamp(int a, int lo, int hi){ return a < lo ? lo : a > hi ? hi : a; }

/* Fixed-point 16.16 multiply matching fx_mul on both bcc and gcc. */
static int s_mul16(int a, int b){
  return (int)(((unsigned)MIX_MULH(a, b) << 16) | ((unsigned)(a * b) >> 16));
}

/* Deterministic xorshift32 PRNG for subtle pitch, idle, and crackle variation. */
static unsigned s_rand(unsigned* st){
  unsigned v = *st;
  if (v == 0) v = 2463534242u;
  v ^= v << 13;
  v ^= v >> 17;
  v ^= v << 5;
  *st = v;
  return v;
}

/* ---- Precomputed tables ------------------------------------------------ */

static int sine[WAVE_SIZE];
static int wave_saw_warm[WAVE_SIZE];
static int wave_pulse_warm[WAVE_SIZE];
static int wave_bass_fat[WAVE_SIZE];
static int wave_sub_round[WAVE_SIZE];
static int wave_nylon[WAVE_SIZE];
static int wave_choir[WAVE_SIZE];
static int wave_organ[WAVE_SIZE];
static int wave_eng_fire[WAVE_SIZE];   /* rounded 4-stroke combustion pulse */
static int wave_eng_sub[WAVE_SIZE];    /* half-order 4-stroke growl */
static int wave_eng_boxer[WAVE_SIZE];  /* dual-bank warm sports-car wave */
static int wave_glottis[WAVE_SIZE];    /* soft-closing vocal cord pulse */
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

/* Remove DC offset from a wavetable so oscillators never drift. */
static void center_wave(int* w){
  int sum = 0;
  for (int i = 0; i < WAVE_SIZE; i++) sum += w[i];
  int dc = sum / WAVE_SIZE;
  for (int i = 0; i < WAVE_SIZE; i++) w[i] -= dc;
}

/* Build all deterministic wavetables for music, engines, and voice synthesis. */
static void init_waves(void){
  for (int i = 0; i < WAVE_SIZE; i++){
    int s1 = s_clamp(mix_sin(i * 4) >> 1, -32767, 32767);
    int s2 = s_clamp(mix_sin((i * 8) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s3 = s_clamp(mix_sin((i * 12) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s4 = s_clamp(mix_sin((i * 16) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s5 = s_clamp(mix_sin((i * 20) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s6 = s_clamp(mix_sin((i * 24) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s7 = s_clamp(mix_sin((i * 28) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s8 = s_clamp(mix_sin((i * 32) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int c2 = s_clamp(mix_cos((i * 8) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    sine[i] = s1;

    /* Warm analogue saw: band-limited mellow rolloff. */
    wave_saw_warm[i] = s1 + (s2 * 48) / 100 + (s3 * 30) / 100 + (s4 * 20) / 100
      + (s5 * 13) / 100 + (s6 * 8) / 100 + (s7 * 5) / 100 + (s8 * 3) / 100;

    /* Warm hollow analogue pulse (~35% duty feel). */
    wave_pulse_warm[i] = s1 + (s2 * 36) / 100 + (s3 * 10) / 100 - (s4 * 16) / 100
      - (s5 * 14) / 100 - (s6 * 4) / 100 + (s7 * 7) / 100;

    /* Fat analogue synth bass: strong fundamental + octave + warm 3rd/4th. */
    wave_bass_fat[i] = s1 + (s2 * 62) / 100 + (s3 * 34) / 100 + (s4 * 18) / 100
      + (s5 * 9) / 100 + (s6 * 4) / 100;

    /* Round sub/electric bass: deep fundamental + soft 2nd & 3rd. */
    wave_sub_round[i] = s1 + (s2 * 28) / 100 + (s3 * 10) / 100 + (s4 * 3) / 100;

    /* Nylon plucked guitar: woody warm 1st..5th. */
    wave_nylon[i] = s1 + (s2 * 56) / 100 + (s3 * 22) / 100 + (s4 * 16) / 100 + (s5 * 8) / 100;

    /* Choir of warm oscillators: mellow vocal warmth, gentle top. */
    wave_choir[i] = s1 + (s2 * 42) / 100 + (s3 * 22) / 100 + (s4 * 10) / 100 + (s5 * 5) / 100;

    /* Transistor combo organ: clear odd-leaning harmonic chime. */
    wave_organ[i] = s1 + (s2 * 40) / 100 + (s3 * 32) / 100 + (s4 * 24) / 100 + (s6 * 12) / 100;

    /* Engine 4-stroke firing pulse: smooth asymmetric exhaust puff (no harsh step). */
    int p = 0;
    if (i < 420){
      int u = i * 2048 / 420;
      int w = mix_sin(u) >> 2;
      p = (w * w) >> 14;
    } else if (i < 660){
      int u = (i - 420) * 2048 / 240;
      p = -(mix_sin(u) >> 3);
    }
    wave_eng_fire[i] = p + (s1 >> 2);

    /* Engine half-order 4-stroke sub-growl: warm fundamental + uneven 2nd/3rd. */
    wave_eng_sub[i] = s1 + (s2 * 48) / 100 + (s3 * 24) / 100 + (c2 * 18) / 100 + (s4 * 12) / 100;

    /* Engine dual-bank GT/boxer wave: lush paired firing pulses with smooth lows. */
    int s1b = s_clamp(mix_sin(((i + 340) * 4) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    int s2b = s_clamp(mix_sin(((i + 170) * 8) & MIX_ANGLE_MASK) >> 1, -32767, 32767);
    wave_eng_boxer[i] = s1 + (s1b * 45) / 100 + (s2 * 52) / 100 + (s2b * 24) / 100
      + (s3 * 30) / 100 + (s4 * 16) / 100 + (s5 * 8) / 100;

    /* Glottal vocal cord derivative: slow rise while opening, crisp soft close. */
    int g = 0;
    if (i < 460){
      g = mix_sin(i * 2048 / 460) >> 3;
    } else if (i < 630){
      g = -(mix_sin((i - 460) * 2048 / 170) >> 2);
    }
    wave_glottis[i] = g;
  }
  center_wave(wave_eng_fire);
  center_wave(wave_glottis);
  /* Gently smooth glottal pulse so high voices do not fold metallic buzz. */
  for (int pass = 0; pass < 2; pass++){
    int prev = wave_glottis[WAVE_SIZE - 1];
    for (int i = 0; i < WAVE_SIZE; i++){
      int cur = wave_glottis[i];
      int nxt = wave_glottis[(i + 1) & (WAVE_SIZE - 1)];
      wave_glottis[i] = (prev + cur * 2 + nxt) >> 2;
      prev = cur;
    }
  }
  normalize_wave(wave_saw_warm, 32000);
  normalize_wave(wave_pulse_warm, 32000);
  normalize_wave(wave_bass_fat, 32000);
  normalize_wave(wave_sub_round, 32000);
  normalize_wave(wave_nylon, 32000);
  normalize_wave(wave_choir, 32000);
  normalize_wave(wave_organ, 32000);
  normalize_wave(wave_eng_fire, 32000);
  normalize_wave(wave_eng_sub, 32000);
  normalize_wave(wave_eng_boxer, 32000);
  normalize_wave(wave_glottis, 32000);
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
 * 2^32 / (12500 * 16) = 21474.83648 -> (hz16 * 21475). */
static int hz16_step(int hz16){
  hz16 = s_clamp(hz16, 16, 96000);   /* 1 Hz .. 6000 Hz */
  return hz16 * 21475;
}

/* ---- Music instruments and voice pool ---------------------------------- */

/* Parameters of an OVERDRIVE 2 melodic or chord instrument. */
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
  /* 0  INST_ANALOG_BASS */  {256,   0,   0, HALF_IN(160),   1, HALF_IN(360), 150000000, HALF_IN(110), 610,  4,  0, 72, WAVE_BASS_FAT},
  /* 1  INST_SUB_BASS */     {256,   0,   0, HALF_IN(200),   2, HALF_IN(520), 175000000, HALF_IN(160), 640,  0,  0, 68, WAVE_SUB_ROUND},
  /* 2  INST_WARM_PAD */     {256,   0,   0, HALF_IN(300),  46, HALF_IN(3200),220000000, HALF_IN(460), 270,  8,  8, 86, WAVE_SAW_WARM},
  /* 3  INST_RHODES */       {512,  58,   8, HALF_IN(240),   1, HALF_IN(760),  55000000, HALF_IN(260), 490,  4,  6, 92, WAVE_FM},
  /* 4  INST_NYLON */        {256,   0,   0, HALF_IN(180),   1, HALF_IN(320),         0, HALF_IN(140), 560,  0,  0, 92, WAVE_NYLON},
  /* 5  INST_SYNTH_LEAD */   {256,   0,   0, HALF_IN(200),   4, HALF_IN(1600),200000000, HALF_IN(240), 390,  7, 16, 96, WAVE_SAW_WARM},
  /* 6  INST_ARP_PLUCK */    {256,   0,   0, HALF_IN(120),   1, HALF_IN(190),         0, HALF_IN(95),  480,  4,  0, 96, WAVE_PULSE_WARM},
  /* 7  INST_BRASS_LEAD */   {256,  35,  92, HALF_IN(340),  16, HALF_IN(2200),205000000, HALF_IN(280), 350,  8, 10, 88, WAVE_FM},
  /* 8  INST_CHOIR_OSC */    {256,   0,   0, HALF_IN(300),  62, HALF_IN(4200),230000000, HALF_IN(560), 290,  9, 10, 90, WAVE_CHOIR},
  /* 9  INST_GLASS_BELL */   {768,  95,  10, HALF_IN(220),   1, HALF_IN(680),         0, HALF_IN(380), 420,  0,  0, 88, WAVE_FM},
  /* 10 INST_KICK */         {256,   0,   0, HALF_IN(80),    1, HALF_IN(120),         0, HALF_IN(80),  720,  0,  0, 96, WAVE_FM},
  /* 11 INST_SNARE */        {256,   0,   0, HALF_IN(80),    1, HALF_IN(100),         0, HALF_IN(80),  620,  0,  0, 96, WAVE_FM},
  /* 12 INST_HAT */          {256,   0,   0, HALF_IN(60),    1, HALF_IN(60),          0, HALF_IN(50),  460,  0,  0, 96, WAVE_FM},
  /* 13 INST_RIM_CLAVE */    {512, 110,  15, HALF_IN(40),    1, HALF_IN(65),          0, HALF_IN(50),  540,  0,  0, 96, WAVE_FM},
  /* 14 INST_ACID_BASS */    {256,  85,  22, HALF_IN(95),    1, HALF_IN(260), 115000000, HALF_IN(90),  590,  0,  0, 76, WAVE_FM},
  /* 15 INST_ORGAN_SURF */   {256,   0,   0, HALF_IN(200),   3, HALF_IN(2200),210000000, HALF_IN(180), 340,  6, 12, 92, WAVE_ORGAN}
};

/* Active melodic music voice. */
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
  int layer;
  int flags;
  int age;
};

/* Active drum/percussion synthesizer voice for INST_KICK..INST_RIM_CLAVE. */
struct Drum {
  int kind;                          /* 0 = free, else INST_KICK..INST_RIM_CLAVE */
  int age;
  int dur;
  int loud;
  int pitch;                         /* base MIDI note */
  int layer;
  struct Tone tone;
  struct Pole band;
};

/* Playback cursor for one synced music track. */
struct Cursor {
  struct Note* next;
  int left;
  int now;
  int done;
};

/* ---- One-shot effects and passing whooshes ----------------------------- */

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

struct Run {
  struct Part* part;
  int age;
  int loud;
  int shift;
  struct Tone tone;
  struct Pole band;
};

struct PassWhoosh {
  int active;
  int age;
  int dur;
  int speed;
  int side;
  int kind;
  struct Tone tone;
  struct Pole band;
};

/* ---- Effect recipes for all 58 SFX_* in audio.h ------------------------ */

static struct Part parts[] = {
  /* 1 SFX_STARTER: gritty electric starter cranks and coughs twice, then catches cleanly. */
  {SFX_STARTER,  0, 14, 38, 36, 128, 220, 180, 210, 2},
  {SFX_STARTER, 18, 16, 39, 37, 128, 220, 180, 220, 2},
  {SFX_STARTER,  0, 40, 74, 72,   0,  55,  70, 165, 3},
  {SFX_STARTER, 62, 14, 39, 37, 128, 220, 180, 220, 2},
  {SFX_STARTER, 80, 16, 40, 38, 128, 230, 180, 235, 2},
  {SFX_STARTER, 62, 42, 75, 73,   0,  55,  70, 175, 3},
  {SFX_STARTER,118, 95, 38, 49, 128, 150,  45, 260, 10},
  {SFX_STARTER,124,115, 48, 40, 256,  65,  18, 195, 16},
  {SFX_STARTER,120, 95, 62, 48,   0,  85, 110, 195, 10},

  /* 2 SFX_EXHAUST_POP: crisp deep backfire pop on gear shift or lift-off. */
  {SFX_EXHAUST_POP, 0, 18, 42, 26, 256, 190, 30, 370, 1},
  {SFX_EXHAUST_POP, 0, 16, 68, 48,   0,  85,110, 295, 1},
  {SFX_EXHAUST_POP,10, 14, 38, 25, 256, 150, 20, 210, 1},

  /* 3 SFX_SHUNT: wide punchy lateral air-cut whoosh, then a crisp metallic snap. */
  {SFX_SHUNT,  0, 30, 62, 74,   0,  95,125, 340, 2},
  {SFX_SHUNT,  2, 22, 46, 52, 256,  85, 20, 220, 1},
  {SFX_SHUNT, 16, 20, 78, 70, 706, 220, 30, 310, 1},
  {SFX_SHUNT, 17, 16, 46, 32, 256, 150, 20, 300, 1},

  /* 4 SFX_SHUNT_HIT: throwing another vehicle hard into the side. */
  {SFX_SHUNT_HIT, 0, 38, 44, 24, 256, 210, 35, 480, 1},
  {SFX_SHUNT_HIT, 0, 32, 74, 52, 706, 260, 45, 390, 1},
  {SFX_SHUNT_HIT, 2, 42, 84, 60,   0,  75,105, 380, 1},

  /* 5 SFX_HIT: heavy car collision (low chassis thump + metal crunch + glass). */
  {SFX_HIT, 0, 48, 40, 20, 128, 320, 60, 520, 1},
  {SFX_HIT, 0, 36, 70, 48, 706, 280, 50, 390, 1},
  {SFX_HIT, 0, 46, 82, 54,   0,  85,115, 410, 1},
  {SFX_HIT, 6, 30, 94, 82, 896, 160, 20, 210, 1},

  /* 6 SFX_HIT_LIGHT: cone, sign, or glancing bump (warm damped thud, never harsh static). */
  {SFX_HIT_LIGHT, 0, 18, 50, 36, 256, 110, 18, 250, 1},
  {SFX_HIT_LIGHT, 0, 14, 64, 48,   0,  65, 85, 145, 1},

  /* 7 SFX_LAMP_BREAK: glass headlamp bursting + filament dying pitch drop. */
  {SFX_LAMP_BREAK, 0, 22, 98, 86, 896, 210, 20, 340, 1},
  {SFX_LAMP_BREAK, 4, 28,104, 90, 896, 190, 16, 290, 1},
  {SFX_LAMP_BREAK, 0, 26,102, 78,   0,  55, 80, 330, 1},
  {SFX_LAMP_BREAK, 8, 55, 62, 43, 256,  65,  8, 270, 2},

  /* 8 SFX_LAMP_BACK: relay click + warm incandescent filament bloom. */
  {SFX_LAMP_BACK, 0,  8, 84, 80, 706, 120, 15, 210, 1},
  {SFX_LAMP_BACK, 4, 65, 64, 71, 256,  35,  6, 230, 10},
  {SFX_LAMP_BACK,10, 60, 76, 83, 512,  20,  4, 160, 12},

  /* 9..11 Drift charge tiers (blue, gold, violet): rising warm musical pulses. */
  {SFX_DRIFT_CHARGE_1, 0, 38, 64, 64, 256, 28, 6, 185, 3},
  {SFX_DRIFT_CHARGE_1, 4, 34, 71, 71, 512, 18, 4, 130, 4},
  {SFX_DRIFT_CHARGE_2, 0, 44, 69, 69, 256, 36, 8, 210, 3},
  {SFX_DRIFT_CHARGE_2, 4, 40, 76, 76, 512, 22, 5, 155, 4},
  {SFX_DRIFT_CHARGE_3, 0, 56, 72, 72, 256, 44, 8, 230, 3},
  {SFX_DRIFT_CHARGE_3, 4, 52, 79, 79, 512, 26, 6, 185, 4},
  {SFX_DRIFT_CHARGE_3, 8, 48, 84, 84, 768, 20, 4, 145, 5},

  /* 12 SFX_DRIFT_BOOST: warm punchy surge + exhaust bark on drift release. */
  {SFX_DRIFT_BOOST, 0, 54, 46, 62, 256, 125, 35, 340, 4},
  {SFX_DRIFT_BOOST, 0, 62, 68, 88,   0,  60, 85, 290, 5},

  /* 13..14 Overdrive engage / disengage. */
  {SFX_OVERDRIVE_ON,  0, 85, 52, 74, 256, 85, 35, 320, 12},
  {SFX_OVERDRIVE_ON,  6, 95, 64, 86, 512, 45, 18, 240, 16},
  {SFX_OVERDRIVE_ON,  0, 75, 70, 94,   0, 55, 80, 260, 10},
  {SFX_OVERDRIVE_OFF, 0, 65, 74, 50, 256, 50, 10, 240, 4},
  {SFX_OVERDRIVE_OFF, 0, 55, 84, 62,   0, 65, 90, 195, 6},

  /* 15 SFX_BRAKE_HARD: short pneumatic bite + rubber scrub. */
  {SFX_BRAKE_HARD, 0, 36, 78, 66,   0,  55, 80, 240, 3},
  {SFX_BRAKE_HARD, 0, 28, 56, 44, 256,  70, 15, 210, 2},

  /* 16 SFX_FLASH: tactile headlight stalk / relay click. */
  {SFX_FLASH, 0, 6, 88, 82, 706, 130, 15, 250, 1},
  {SFX_FLASH, 2, 5, 96, 88,   0,  50, 65, 185, 1},

  /* 17 SFX_FLASH_ANSWER: warm distant answering light/gate/house tone. */
  {SFX_FLASH_ANSWER, 10, 72, 71, 71, 256, 30, 5, 200, 6},
  {SFX_FLASH_ANSWER, 24, 88, 76, 76, 256, 24, 4, 215, 6},

  /* 18 SFX_STATION_BELL: classic petrol station rubber-hose twin brass ding-ding! */
  {SFX_STATION_BELL,  0,130, 86, 86, 706, 165, 14, 310, 1},
  {SFX_STATION_BELL,  0, 95, 74, 74, 256,  40,  5, 170, 1},
  {SFX_STATION_BELL, 42,165, 86, 86, 706, 165, 14, 330, 1},
  {SFX_STATION_BELL, 42,115, 74, 74, 256,  40,  5, 180, 1},

  /* 19 SFX_STATION_WAKE: fluorescent canopy buzzing/humming alive + bright relay. */
  {SFX_STATION_WAKE,  0, 12, 82, 78, 706, 160, 20, 250, 1},
  {SFX_STATION_WAKE, 12,140, 50, 52, 256,  65, 22, 230, 24},
  {SFX_STATION_WAKE, 24,130, 74, 74, 512,  26,  6, 175, 20},

  /* 20..22 Blinkers: warm mechanical relay clicks (never piercing across long duels). */
  {SFX_BLINKER_OURS,   0,  7, 72, 70, 361, 100, 14, 175, 1},
  {SFX_BLINKER_OURS,   0,  5, 82, 76,   0,  42, 55, 115, 1},
  {SFX_BLINKER_THEIRS, 0, 10, 68, 66, 361,  95, 14, 145, 1},
  {SFX_BLINKER_THEIRS, 0,  8, 61, 60, 256,  35,  6, 110, 1},
  {SFX_HAZARD_THEIRS,  0, 10, 66, 65, 361,  95, 14, 140, 1},
  {SFX_HAZARD_THEIRS, 16, 10, 70, 69, 361,  95, 14, 145, 1},

  /* 23 SFX_WOOD_BREAK: wooden barrier splintering apart in overdrive. */
  {SFX_WOOD_BREAK, 0, 24, 62, 46, 361, 220, 35, 380, 1},
  {SFX_WOOD_BREAK, 8, 26, 68, 52, 361, 210, 30, 340, 1},
  {SFX_WOOD_BREAK, 0, 32, 82, 60,   0,  75,100, 340, 1},

  /* 24 SFX_MESH_GIVE: rusted chain-link gate snapping and ringing open. */
  {SFX_MESH_GIVE, 0, 34, 82, 74, 706, 260, 40, 350, 1},
  {SFX_MESH_GIVE, 6, 42, 76, 66, 706, 240, 35, 310, 1},
  {SFX_MESH_GIVE, 0, 30, 92, 72,   0,  65, 90, 290, 1},

  /* 25..26 Magnet wheels locking onto steel and releasing. */
  {SFX_MAGNET_LOCK,    0, 22, 48, 36, 706, 230, 40, 390, 1},
  {SFX_MAGNET_LOCK,    6, 68, 45, 52, 256,  65, 25, 260, 8},
  {SFX_MAGNET_RELEASE, 0, 18, 58, 46, 706, 170, 25, 280, 1},
  {SFX_MAGNET_RELEASE, 4, 40, 52, 40, 256,  45, 10, 210, 4},

  /* 27 SFX_WATER_SPLASH: hitting shallow water / causeway surf. */
  {SFX_WATER_SPLASH, 0, 78, 76, 92,   0,  70, 95, 360, 4},
  {SFX_WATER_SPLASH, 6, 62, 54, 42,   0,  90,115, 290, 6},
  {SFX_WATER_SPLASH, 0, 36, 48, 34, 256,  80, 15, 240, 2},

  /* 28..29 Jump and landing. */
  {SFX_JUMP, 0, 48, 62, 82,   0,  65, 85, 250, 8},
  {SFX_JUMP, 0, 32, 44, 54, 256,  45, 10, 195, 5},
  {SFX_LAND, 0, 34, 42, 26, 256, 155, 20, 440, 1},
  {SFX_LAND, 0, 22, 76, 58,   0,  85,110, 310, 1},
  {SFX_LAND, 4, 16, 84, 78, 256,  40,  8, 170, 1},

  /* 30..31 Wing open / fold. */
  {SFX_WING_OPEN, 0, 28, 72, 88,   0,  50, 75, 290, 3},
  {SFX_WING_OPEN, 8, 22, 68, 74, 706, 140, 20, 230, 1},
  {SFX_WING_FOLD, 0, 24, 84, 66,   0,  55, 80, 230, 3},
  {SFX_WING_FOLD, 6, 18, 72, 64, 706, 120, 18, 195, 1},

  /* 32..38 Vehicle horns: each vehicle has its own distinct chord/timbre. */
  {SFX_HORN_CAR,    0, 95, 65, 65, 256, 95, 85, 240, 3},
  {SFX_HORN_CAR,    0, 95, 69, 69, 256, 95, 85, 220, 3},
  {SFX_HORN_CABRIO, 0, 78, 71, 71, 256, 85, 75, 240, 2},
  {SFX_HORN_CABRIO, 0, 78, 76, 76, 256, 85, 75, 225, 2},
  {SFX_HORN_PATROL, 0, 62, 55, 64, 256,125, 95, 290, 2},
  {SFX_HORN_PATROL, 0, 62, 62, 71, 256,110, 85, 250, 2},
  {SFX_HORN_HAUL,   0,175, 45, 45, 256,145,130, 350, 6},
  {SFX_HORN_HAUL,   0,175, 49, 49, 256,145,130, 310, 6},
  {SFX_HORN_HAUL,   0,175, 52, 52, 256,120,105, 260, 6},
  {SFX_HORN_MOTO,   0, 38, 79, 79, 256,120,100, 240, 1},
  {SFX_HORN_MOTO,  46, 38, 79, 79, 256,120,100, 235, 1},
  {SFX_HORN_RALLY,  0, 52, 74, 74, 256,115, 95, 245, 2},
  {SFX_HORN_RALLY,  0, 52, 78, 78, 256,115, 95, 225, 2},
  {SFX_HORN_BOAT,   0,150, 48, 47, 256,130,110, 320, 10},
  {SFX_HORN_BOAT,   0,150, 55, 54, 256,110, 90, 250, 10},

  /* 39 SFX_SHIP_HORN: huge distant ferry horn over dark water (~2.8 s). */
  {SFX_SHIP_HORN,  0,680, 36, 35, 256,125,105, 360, 55},
  {SFX_SHIP_HORN,  8,660, 43, 42, 256, 95, 75, 265, 65},
  {SFX_SHIP_HORN, 12,640, 48, 47, 256, 65, 45, 180, 70},

  /* 40 SFX_THUNDER: rolling night thunder (~3.2 s). */
  {SFX_THUNDER,  0, 55, 84, 52,   0,  85,115, 380, 2},
  {SFX_THUNDER, 14,240, 40, 22, 128, 340, 90, 410, 10},
  {SFX_THUNDER, 80,680, 44, 24,   0,  90,115, 300, 60},

  /* 41 SFX_GULL: distant airy coastal gull cry. */
  {SFX_GULL,  0, 54, 91, 84, 256, 28,  8, 125, 10},
  {SFX_GULL,  4, 48, 92, 84,   0, 32, 50,  85, 10},
  {SFX_GULL, 64, 44, 89, 81, 256, 24,  6, 110, 8},

  /* 42 SFX_CRANE_CLANK: heavy steel harbour crane latch and boom. */
  {SFX_CRANE_CLANK, 0, 48, 52, 46, 706, 260, 45, 370, 1},
  {SFX_CRANE_CLANK, 6, 70, 38, 28, 128, 220, 50, 350, 2},

  /* 43 SFX_BELL_UNDERWATER: deep muffled drowned church bell. */
  {SFX_BELL_UNDERWATER, 0,420, 52, 52, 706, 75, 8, 280, 14},
  {SFX_BELL_UNDERWATER, 0,480, 40, 40, 256, 24, 4, 220, 18},

  /* 44 SFX_AVALANCHE_CRACK: sharp snow shelf fracture. */
  {SFX_AVALANCHE_CRACK, 0, 24, 92, 64,   0,  60, 90, 420, 1},
  {SFX_AVALANCHE_CRACK, 8,160, 44, 26, 128, 320, 80, 440, 4},
  {SFX_AVALANCHE_CRACK,24,220, 64, 46,   0,  80,105, 330, 18},

  /* 45 SFX_GARAGE_DOOR: metal garage door rolling up on rails (~1.9 s). */
  {SFX_GARAGE_DOOR,  0,440, 48, 54, 181, 240,180, 230, 28},
  {SFX_GARAGE_DOOR, 10,420, 74, 78,   0,  65, 85, 195, 32},
  {SFX_GARAGE_DOOR,420, 24, 52, 42, 706, 190, 30, 260, 1},

  /* 46..49 Quiet intimate world touches: gravel step, seat slide, key turn, bonnet pat. */
  {SFX_GRAVEL_STEP, 0, 16, 86, 74,   0,  75,105, 190, 2},
  {SFX_GRAVEL_STEP, 5, 12, 78, 68,   0,  70, 95, 140, 2},
  {SFX_SEAT_SLIDE,  0,  8, 72, 62,   0,  70, 95, 220, 1},
  {SFX_SEAT_SLIDE,  4, 44, 78, 84,   0,  60, 85, 240, 5},
  {SFX_SEAT_SLIDE,  6, 40, 44, 48, 361, 140, 45, 130, 6},
  {SFX_SEAT_SLIDE, 42, 16, 48, 34, 361, 175, 25, 310, 1},
  {SFX_KEY_TURN,    0,  9, 90, 88, 706, 175, 22, 230, 1},
  {SFX_KEY_TURN,   14, 11, 86, 82, 706, 165, 20, 245, 1},
  {SFX_BONNET_PAT,  0, 18, 48, 38, 256,  65,  8, 215, 2},
  {SFX_BONNET_PAT,  0, 12, 70, 60,   0,  70, 90, 130, 2},

  /* 50..60 Paper map, cassette, collectibles, menu, and short musical cadences. */
  {SFX_MAP_OPEN,    0, 28, 92, 80,   0,  55, 80, 230, 4},
  {SFX_MAP_OPEN,   16, 32, 86, 74,   0,  65, 90, 195, 6},
  {SFX_MAP_CLOSE,   0, 24, 84, 72,   0,  60, 85, 210, 3},
  {SFX_CASSETTE_IN, 0, 10, 78, 70, 361, 150, 25, 250, 1},
  {SFX_CASSETTE_IN,16, 16, 56, 46, 361, 185, 25, 295, 1},
  {SFX_CASSETTE_IN,22, 12, 88, 82, 706, 130, 20, 195, 1},
  /* Part won: warm rising 4-note chordal flourish (E4 - B4 - D#5 - E5 + warm root). */
  {SFX_PART_GET,    0, 70, 64, 64, 256,  38,  8, 220, 3},
  {SFX_PART_GET,   24, 80, 71, 71, 256,  34,  7, 225, 3},
  {SFX_PART_GET,   48, 95, 75, 75, 256,  30,  6, 230, 3},
  {SFX_PART_GET,   76,180, 76, 76, 512,  26,  5, 245, 5},
  {SFX_PART_GET,   76,190, 52, 52, 256,  24,  5, 190, 6},
  {SFX_POSTCARD,    0, 18, 92, 82,   0,  55, 75, 175, 2},
  {SFX_POSTCARD,    8, 52, 76, 76, 768,  65,  8, 195, 1},
  {SFX_MENU_MOVE,   0,  8, 76, 74, 361,  85, 10, 160, 1},
  {SFX_MENU_PICK,   0, 24, 69, 69, 768,  70,  6, 205, 1},
  {SFX_MENU_PICK,  10, 36, 76, 76, 768,  65,  6, 210, 1},
  {SFX_MENU_BACK,   0, 22, 71, 71, 768,  65,  6, 185, 1},
  {SFX_MENU_BACK,  10, 30, 64, 64, 768,  65,  6, 175, 1},
  /* Rival beaten: short triumphant 5-note cadence resolving into a glowing major-9 chord. */
  {SFX_DUEL_WIN,    0, 75, 62, 62, 256,  42, 10, 220, 3},
  {SFX_DUEL_WIN,   28, 75, 66, 66, 256,  38,  8, 220, 3},
  {SFX_DUEL_WIN,   56, 85, 69, 69, 256,  35,  8, 225, 3},
  {SFX_DUEL_WIN,   86,105, 74, 74, 256,  30,  6, 235, 4},
  {SFX_DUEL_WIN,  118,220, 76, 76, 512,  26,  5, 240, 5},
  {SFX_DUEL_WIN,  118,230, 62, 62, 256,  24,  5, 195, 6},
  {SFX_DUEL_WIN,  118,230, 50, 50, 256,  20,  4, 185, 6},
  /* Cassette found: soft plastic click + warm nostalgic 4-note tape chime. */
  {SFX_CASSETTE_FOUND,  0, 12, 76, 68, 361, 145, 22, 210, 1},
  {SFX_CASSETTE_FOUND, 18, 75, 67, 67, 512,  28,  6, 210, 3},
  {SFX_CASSETTE_FOUND, 42, 85, 71, 71, 512,  26,  6, 215, 3},
  {SFX_CASSETTE_FOUND, 68, 95, 74, 74, 512,  24,  5, 220, 3},
  {SFX_CASSETTE_FOUND, 96,195, 79, 79, 512,  22,  4, 235, 5},
  {SFX_CASSETTE_FOUND, 96,195, 55, 55, 256,  18,  4, 170, 6},
  /* Arriving at a station: gentle driveway bell + warm amber evening chord. */
  {SFX_STATION_ARRIVE,  0,120, 79, 79, 706, 130, 12, 215, 1},
  {SFX_STATION_ARRIVE, 44,125, 83, 83, 706, 120, 12, 205, 1},
  {SFX_STATION_ARRIVE, 84,180, 62, 62, 256,  28,  6, 185, 10},
  {SFX_STATION_ARRIVE, 96,185, 66, 66, 256,  26,  6, 185, 10},
  {SFX_STATION_ARRIVE,108,210, 69, 69, 256,  24,  5, 195, 12},
  {SFX_STATION_ARRIVE,120,230, 74, 74, 512,  22,  4, 190, 12},

  /* 61..77 Round 3 meeting sounds (meetings.md). */
  /* Old large camera: mechanical leaf-shutter click-clack, flash bulb pop, tiny ring. */
  {SFX_SHUTTER,      0,  9, 64, 50, 706, 180, 25, 290, 1},
  {SFX_SHUTTER,      0,  8, 86, 74,   0,  60, 80, 210, 1},
  {SFX_SHUTTER,     10, 12, 48, 36, 256, 110, 15, 275, 1},
  {SFX_SHUTTER,     11, 16, 96, 82,   0,  45, 75, 250, 1},
  {SFX_SHUTTER,     12, 18, 56, 42, 256,  85, 10, 210, 1},
  {SFX_SHUTTER,     16,120,102,102, 256,  22,  4,  72, 4},
  /* Big crane disc magnet taking heavy hold and letting go. */
  {SFX_MAGNET_GRAB,  0, 44, 36, 26, 256, 160, 40, 340, 1},
  {SFX_MAGNET_GRAB,  2, 92, 60, 58, 706, 185, 35, 270, 1},
  {SFX_MAGNET_GRAB,  6, 75, 36, 36, 512, 120, 70, 220, 4},
  {SFX_MAGNET_DROP,  0, 14, 74, 60, 361, 150, 20, 240, 1},
  {SFX_MAGNET_DROP,  4, 52, 50, 34, 706, 160, 25, 290, 2},
  {SFX_MAGNET_DROP, 12, 34, 82, 70,   0,  65, 90, 185, 2},
  /* Big ship's long low double horn over water, and warm answering horn. */
  {SFX_SHIP_HELLO,   0,185, 33, 33, 256, 115, 80, 270, 18},
  {SFX_SHIP_HELLO,   0,185, 40, 40, 256,  85, 55, 195, 20},
  {SFX_SHIP_HELLO, 215,210, 33, 33, 256, 115, 75, 275, 18},
  {SFX_SHIP_HELLO, 215,210, 40, 40, 256,  85, 50, 200, 20},
  {SFX_SHIP_ANSWER,  0,245, 38, 38, 256, 105, 65, 265, 22},
  {SFX_SHIP_ANSWER,  0,245, 45, 45, 256,  80, 48, 205, 24},
  {SFX_SHIP_ANSWER,  4,220, 50, 50, 256,  55, 30, 125, 28},
  /* Alpine chapel bell in cold snow air, and the same bell muffled under water. */
  {SFX_CHAPEL,       0, 10, 86, 76,   0,  50, 75, 165, 1},
  {SFX_CHAPEL,       0,360, 74, 74, 706, 145, 16, 255, 1},
  {SFX_CHAPEL,       2,340, 62, 62, 256,  42,  6, 215, 2},
  {SFX_BELL_UNDER,   0, 85, 54, 44,   0,  80,105, 130, 8},
  {SFX_BELL_UNDER,   0,420, 62, 61, 706,  48, 10, 245, 12},
  {SFX_BELL_UNDER,   4,400, 50, 49, 256,  24,  4, 225, 16},
  /* Cold bus starter cranking, coughing twice, catching; two-tone horn; folding doors. */
  {SFX_BUS_COLD,     0, 46, 39, 42, 384, 165,130, 245, 4},
  {SFX_BUS_COLD,    42, 18, 56, 44,   0,  80,105, 210, 2},
  {SFX_BUS_COLD,    66, 44, 40, 44, 384, 170,135, 255, 4},
  {SFX_BUS_COLD,   110,155, 38, 46, 256, 155, 90, 275, 10},
  {SFX_BUS_COLD,   114, 48, 64, 52,   0,  75, 95, 185, 4},
  {SFX_BUS_HORN,     0, 66, 61, 61, 256, 118, 88, 235, 5},
  {SFX_BUS_HORN,     0, 66, 57, 57, 256,  90, 65, 175, 5},
  {SFX_BUS_HORN,    70, 86, 66, 66, 256, 115, 85, 240, 5},
  {SFX_BUS_HORN,    70, 86, 61, 61, 256,  88, 62, 175, 5},
  {SFX_BUS_HORN,   160,125, 69, 69, 256, 110, 78, 245, 6},
  {SFX_BUS_HORN,   160,125, 64, 64, 256,  85, 58, 180, 6},
  {SFX_BUS_DOOR,     0, 72, 96, 84,   0,  45, 70, 210, 6},
  {SFX_BUS_DOOR,    16, 56, 68, 60, 706, 120, 45, 150, 4},
  {SFX_BUS_DOOR,    72, 24, 44, 34, 256,  95, 20, 245, 2},
  /* Heavy electrical switch and fluorescent tubes flickering on in sequence. */
  {SFX_SWITCH,       0, 12, 78, 66, 706, 170, 25, 265, 1},
  {SFX_SWITCH,       3, 22, 48, 36, 256, 115, 18, 280, 1},
  {SFX_SWITCH,       2, 10, 98, 88,   0,  55, 75, 155, 1},
  {SFX_TUBES,        0, 14, 88, 82, 706, 145, 25, 195, 1},
  {SFX_TUBES,       14,150, 46, 46, 256,  90, 65, 155, 14},
  {SFX_TUBES,       42, 14, 90, 84, 706, 145, 25, 205, 1},
  {SFX_TUBES,       56,150, 58, 58, 256,  80, 55, 150, 14},
  {SFX_TUBES,       88, 14, 87, 81, 706, 140, 25, 210, 1},
  {SFX_TUBES,      102,155, 46, 46, 512,  75, 50, 165, 14},
  /* Startled alpine stag snort and bounding hooves on snow crust and ice. */
  {SFX_STAG,         0, 38, 76, 58,   0,  65,115, 265, 3},
  {SFX_STAG,         0, 28, 46, 38, 384, 130, 40, 185, 3},
  {SFX_HOOVES,       0, 14, 84, 72, 706, 165, 30, 235, 1},
  {SFX_HOOVES,       0, 12, 78, 68,   0,  65, 85, 165, 1},
  {SFX_HOOVES,      26, 14, 82, 70, 706, 160, 28, 205, 1},
  {SFX_HOOVES,      54, 14, 85, 73, 706, 155, 25, 170, 1},
  {SFX_HOOVES,      88, 14, 81, 69, 706, 150, 25, 130, 1},
  /* Friendly village dog double bark, cheeky moped horn, three people laughing far away. */
  {SFX_BARK,         0, 30, 58, 64, 384, 185, 55, 260, 3},
  {SFX_BARK,         2, 22, 72, 60,   0,  70, 95, 165, 2},
  {SFX_BARK,        46, 34, 60, 65, 384, 175, 50, 240, 3},
  {SFX_BARK,        48, 22, 74, 62,   0,  70, 95, 150, 2},
  {SFX_MOPED_HORN,   0, 30, 79, 79, 384, 155,140, 225, 2},
  {SFX_MOPED_HORN,  42, 40, 79, 79, 384, 155,140, 225, 2},
  {SFX_LAUGH_FAR,    0, 22, 66, 63, 256,  45, 20, 118, 4},
  {SFX_LAUGH_FAR,   30, 22, 64, 61, 256,  42, 18, 110, 4},
  {SFX_LAUGH_FAR,   62, 26, 62, 59, 256,  38, 16,  95, 4},
  {SFX_LAUGH_FAR,   18, 22, 71, 69, 256,  42, 18, 108, 4},
  {SFX_LAUGH_FAR,   50, 24, 69, 67, 256,  40, 16, 100, 4},
  {SFX_LAUGH_FAR,   36, 26, 57, 55, 256,  48, 20, 112, 4},
  {SFX_LAUGH_FAR,   74, 28, 55, 53, 256,  45, 18,  98, 4},

  /* 78..96 Grand Prix race effects. */
  /* Start gantry countdown beat: relay click + warm resonant amber lamp tone. */
  {SFX_GP_COUNT,     0,  8, 78, 70, 706, 130, 20, 175, 1},
  {SFX_GP_COUNT,     2, 68, 57, 57, 256,  52, 14, 245, 2},
  {SFX_GP_COUNT,     2, 58, 69, 69, 512,  26,  8, 120, 3},
  /* Green gantry go: bright warm brassy FM chord surge + crisp launch rush. */
  {SFX_GP_GO,        0,120, 62, 62, 256,  88, 28, 245, 2},
  {SFX_GP_GO,        0,125, 69, 69, 256,  72, 22, 220, 2},
  {SFX_GP_GO,        4,135, 74, 74, 512,  48, 14, 200, 3},
  {SFX_GP_GO,        0, 42, 86, 62,   0,  55, 85, 165, 2},
  /* Bulb pickup: gentle glass-marimba chime (shifted upward by synth_bulb(1..10)). */
  {SFX_GP_BULB,      0, 34, 72, 72, 256,  24,  4, 185, 1},
  {SFX_GP_BULB,      0, 22, 84, 84, 512,  18,  3,  88, 1},
  /* Cassette taken: tactile deck catch + bright warm harmonic glint. */
  {SFX_GP_TAPE_TAKE, 0, 10, 74, 66, 361, 145, 25, 210, 1},
  {SFX_GP_TAPE_TAKE, 6, 34, 71, 76, 256,  36,  8, 175, 2},
  {SFX_GP_TAPE_TAKE,14, 42, 78, 78, 512,  28,  6, 155, 2},
  /* Cassette rattling for ~0.92 s: brisk mechanical reel ticks tapering to lock. */
  {SFX_GP_TAPE_RATTLE,  0, 10, 72, 68, 361, 120, 25, 150, 1},
  {SFX_GP_TAPE_RATTLE, 22, 10, 75, 71, 361, 120, 25, 155, 1},
  {SFX_GP_TAPE_RATTLE, 42, 10, 78, 74, 361, 120, 25, 160, 1},
  {SFX_GP_TAPE_RATTLE, 60, 10, 74, 70, 361, 120, 25, 160, 1},
  {SFX_GP_TAPE_RATTLE, 80, 10, 79, 75, 361, 120, 25, 165, 1},
  {SFX_GP_TAPE_RATTLE,102, 10, 76, 72, 361, 120, 25, 165, 1},
  {SFX_GP_TAPE_RATTLE,128, 10, 81, 77, 361, 120, 25, 165, 1},
  {SFX_GP_TAPE_RATTLE,158, 12, 77, 73, 361, 115, 22, 160, 1},
  {SFX_GP_TAPE_RATTLE,194, 14, 80, 76, 361, 110, 20, 155, 1},
  /* Cassette lock click: decisive deck clunk + clean two-note ready glint. */
  {SFX_GP_TAPE_LOCK, 0, 12, 54, 44, 361, 170, 28, 255, 1},
  {SFX_GP_TAPE_LOCK, 6, 36, 74, 74, 512,  32,  6, 195, 1},
  {SFX_GP_TAPE_LOCK,14, 48, 81, 81, 512,  26,  5, 205, 1},
  /* Speed pad: electric upward shimmer + brisk floor air-rush. */
  {SFX_GP_PAD,       0, 54, 62, 76, 256,  72, 22, 215, 2},
  {SFX_GP_PAD,       6, 60, 69, 83, 512,  52, 14, 175, 3},
  {SFX_GP_PAD,       0, 52, 72, 94,   0,  50, 75, 170, 3},
  /* Hop: short, springy tactile suspension pop. */
  {SFX_GP_HOP,       0, 18, 46, 62, 256,  65, 12, 235, 1},
  {SFX_GP_HOP,       0, 14, 74, 84,   0,  60, 85, 120, 1},
  /* Trick in mid-air: airy upward acrobatic sweep + sparkling overtone. */
  {SFX_GP_TRICK,     0, 32, 67, 79, 256,  42, 10, 195, 2},
  {SFX_GP_TRICK,    14, 42, 74, 86, 512,  34,  8, 190, 2},
  {SFX_GP_TRICK,     0, 34, 82, 96,   0,  45, 70, 130, 3},
  /* Trick landing: solid suspension thump + bright boost snap. */
  {SFX_GP_TRICK_LAND, 0, 22, 44, 30, 256, 135, 25, 270, 1},
  {SFX_GP_TRICK_LAND, 4, 48, 69, 76, 256,  62, 16, 215, 1},
  {SFX_GP_TRICK_LAND, 8, 56, 76, 83, 512,  40, 10, 175, 2},
  /* Slingshot out of slipstream: air-pocket pop + rapid rushing chord lift. */
  {SFX_GP_SLINGSHOT,  0, 22, 56, 40,   0,  65, 95, 225, 1},
  {SFX_GP_SLINGSHOT,  6, 62, 60, 74, 256,  75, 24, 220, 3},
  {SFX_GP_SLINGSHOT, 12, 68, 67, 81, 512,  48, 12, 180, 4},
  /* Blow and spinning round: sharp thud + tyre-whirl descending spin. */
  {SFX_GP_SPIN,       0, 26, 46, 28, 361, 210, 40, 290, 1},
  {SFX_GP_SPIN,       4, 48, 86, 60,   0,  60, 95, 210, 2},
  {SFX_GP_SPIN,      16, 62, 66, 54, 256,  90, 35, 175, 4},
  {SFX_GP_SPIN,      74, 62, 60, 46, 256,  80, 28, 150, 4},
  {SFX_GP_SPIN,     130, 56, 54, 40, 256,  65, 20, 125, 4},
  /* Breakdown lorry winch: hook clank + rhythmic electric cable hoist + set-down. */
  {SFX_GP_WINCH,      0, 14, 68, 56, 706, 175, 30, 235, 1},
  {SFX_GP_WINCH,     20, 42, 52, 56, 384, 130, 95, 180, 3},
  {SFX_GP_WINCH,     66, 42, 56, 60, 384, 130, 95, 185, 3},
  {SFX_GP_WINCH,    112, 42, 60, 64, 384, 130, 95, 190, 3},
  {SFX_GP_WINCH,    162, 34, 64, 58, 384, 110, 60, 165, 3},
  {SFX_GP_WINCH,    204, 20, 44, 34, 256, 110, 20, 230, 1},
  /* Place won / lost: very short, light, non-intrusive 2-note glint / sigh. */
  {SFX_GP_PLACE_UP,   0, 16, 74, 74, 512,  24,  4, 150, 1},
  {SFX_GP_PLACE_UP,  10, 22, 81, 81, 512,  20,  4, 165, 1},
  {SFX_GP_PLACE_DOWN, 0, 16, 71, 71, 256,  24,  5, 135, 1},
  {SFX_GP_PLACE_DOWN,11, 24, 66, 66, 256,  20,  4, 125, 1},
  /* Lap line crossed: crisp uplifting fifth chime + brief air sweep. */
  {SFX_GP_LAP,        0, 44, 74, 74, 512,  34,  6, 210, 1},
  {SFX_GP_LAP,       18, 68, 81, 81, 512,  28,  5, 225, 1},
  {SFX_GP_LAP,        0, 28, 86, 72,   0,  50, 75, 135, 2},
  /* Last lap bell: unmistakable bright trackside brass bell rung twice briskly. */
  {SFX_GP_LAST_LAP_BELL,  0,130, 79, 79, 706, 150, 18, 260, 1},
  {SFX_GP_LAST_LAP_BELL,  0,110, 67, 67, 256,  45,  8, 195, 1},
  {SFX_GP_LAST_LAP_BELL, 46,165, 79, 79, 706, 155, 16, 275, 1},
  {SFX_GP_LAST_LAP_BELL, 46,145, 67, 67, 256,  45,  8, 205, 1},
  /* Checkered finish line: warm celebratory brass+bell chord swell. */
  {SFX_GP_FINISH,     0,140, 62, 62, 256,  60, 16, 230, 3},
  {SFX_GP_FINISH,     0,150, 69, 69, 256,  52, 14, 215, 3},
  {SFX_GP_FINISH,    12,175, 74, 74, 512,  38,  8, 225, 3},
  {SFX_GP_FINISH,    24,200, 78, 78, 512,  32,  6, 215, 4},
  {SFX_GP_FINISH,    24,210, 86, 86, 706,  65,  8, 165, 2},
  /* Incoming flare warning: tight, crisp double-chirp (~75 ms) safe for rapid repeats. */
  {SFX_GP_FLARE_WARN, 0,  9, 86, 88, 361,  68, 18, 215, 1},
  {SFX_GP_FLARE_WARN,10,  9, 91, 93, 361,  68, 18, 230, 1},

  /* 97..115 Grand Prix pickup effects. */
  /* Nitro: explosive ignition thump + roaring jet rush + rising turbine whine. */
  {SFX_GP_NITRO,       0, 26, 42, 26, 256, 170, 35, 290, 1},
  {SFX_GP_NITRO,       2,130, 62, 84,   0,  55, 85, 255, 4},
  {SFX_GP_NITRO,       4,140, 56, 72, 256,  90, 30, 200, 6},
  /* Flare launch, flyby past us, and hit. */
  {SFX_GP_FLARE_LAUNCH, 0, 14, 72, 56, 706, 170, 30, 240, 1},
  {SFX_GP_FLARE_LAUNCH, 4, 88, 78, 96,   0,  38, 65, 210, 2},
  {SFX_GP_FLARE_LAUNCH, 6, 76, 74, 89, 256,  42, 14, 175, 3},
  {SFX_GP_FLARE_PASS,   0, 58, 94, 70,   0,  35, 65, 245, 12},
  {SFX_GP_FLARE_PASS,   4, 52, 86, 66, 256,  30, 12, 180, 14},
  {SFX_GP_FLARE_HIT,    0, 28, 48, 24, 361, 230, 45, 310, 1},
  {SFX_GP_FLARE_HIT,    2, 62, 92, 64,   0,  50, 90, 245, 1},
  {SFX_GP_FLARE_HIT,   12, 54, 98, 84,   0,  42, 70, 165, 2},
  /* Oil can: liquid metallic glug-glug drop, and wet rubber slip-skid. */
  {SFX_GP_OIL_GLUG,     0, 24, 54, 66, 256,  65, 18, 225, 2},
  {SFX_GP_OIL_GLUG,    22, 26, 51, 63, 256,  65, 18, 215, 2},
  {SFX_GP_OIL_GLUG,    12, 46, 66, 56,   0,  70,100, 155, 4},
  {SFX_GP_OIL_SLIP,     0, 44, 80, 66,   0,  55, 85, 210, 2},
  {SFX_GP_OIL_SLIP,     8, 68, 76, 60, 256,  85, 25, 195, 4},
  {SFX_GP_OIL_SLIP,    52, 56, 68, 54, 256,  75, 20, 165, 4},
  /* Roadworks: hollow plastic-cone & steel barrier clatter down, and crash through. */
  {SFX_GP_WORKS_DROP,   0, 16, 64, 50, 706, 175, 28, 230, 1},
  {SFX_GP_WORKS_DROP,  18, 16, 58, 46, 706, 170, 26, 220, 1},
  {SFX_GP_WORKS_DROP,  36, 18, 68, 54, 361, 150, 24, 210, 1},
  {SFX_GP_WORKS_DROP,  52, 20, 82, 74,   0,  65, 90, 165, 1},
  {SFX_GP_WORKS_CRASH,  0, 32, 44, 26, 361, 240, 45, 310, 1},
  {SFX_GP_WORKS_CRASH,  4, 48, 84, 58,   0,  60,100, 265, 1},
  {SFX_GP_WORKS_CRASH, 18, 28, 68, 50, 706, 195, 35, 220, 1},
  {SFX_GP_WORKS_CRASH, 34, 26, 62, 46, 706, 185, 30, 190, 1},
  /* Tow rope: whip throw + latch, strained humming tension pull, snap release. */
  {SFX_GP_ROPE_THROW,   0, 34, 72, 92,   0,  42, 68, 205, 2},
  {SFX_GP_ROPE_THROW,  26, 18, 66, 52, 706, 195, 30, 255, 1},
  {SFX_GP_ROPE_TAUT,    0,165, 50, 62, 384, 130, 90, 195, 10},
  {SFX_GP_ROPE_TAUT,   20,150, 62, 74, 706,  95, 45, 130, 16},
  {SFX_GP_ROPE_RELEASE, 0, 18, 76, 56, 706, 180, 28, 250, 1},
  {SFX_GP_ROPE_RELEASE, 6, 62, 62, 78, 256,  65, 18, 215, 2},
  {SFX_GP_ROPE_RELEASE, 6, 46, 80, 94,   0,  50, 75, 185, 2},
  /* Mega horn: massive multi-voice shockwave chord + booming sub blast. */
  {SFX_GP_MEGA_HORN,    0,145, 40, 38, 256, 165,120, 285, 3},
  {SFX_GP_MEGA_HORN,    0,145, 47, 45, 256, 145,100, 265, 3},
  {SFX_GP_MEGA_HORN,    0,140, 52, 50, 256, 125, 85, 245, 3},
  {SFX_GP_MEGA_HORN,    4,135, 59, 57, 256, 105, 65, 210, 4},
  {SFX_GP_MEGA_HORN,    0, 75, 64, 34,   0,  70,110, 255, 2},
  /* Blackout: breaker cut + power-down whine, ~2.9 s choking sputter, power-up restore. */
  {SFX_GP_BLACKOUT_ON,  0, 16, 46, 30, 361, 195, 35, 280, 1},
  {SFX_GP_BLACKOUT_ON,  4,105, 76, 40, 256,  85, 22, 220, 2},
  {SFX_GP_BLACKOUT_ON,  6, 55, 86, 54,   0,  55, 85, 165, 2},
  {SFX_GP_BLACKOUT_SPUTTER,   0, 56, 44, 36, 384, 170,120, 225, 4},
  {SFX_GP_BLACKOUT_SPUTTER,  82, 26, 58, 42,   0,  80,105, 200, 1},
  {SFX_GP_BLACKOUT_SPUTTER, 120, 62, 42, 34, 384, 175,125, 230, 4},
  {SFX_GP_BLACKOUT_SPUTTER, 215, 28, 60, 44,   0,  80,105, 210, 1},
  {SFX_GP_BLACKOUT_SPUTTER, 260, 68, 43, 35, 384, 170,120, 225, 4},
  {SFX_GP_BLACKOUT_SPUTTER, 370, 24, 56, 40,   0,  78,100, 195, 1},
  {SFX_GP_BLACKOUT_SPUTTER, 425, 65, 41, 34, 384, 175,125, 225, 4},
  {SFX_GP_BLACKOUT_SPUTTER, 535, 26, 62, 44,   0,  82,105, 205, 1},
  {SFX_GP_BLACKOUT_SPUTTER, 585, 70, 44, 38, 384, 165,115, 220, 4},
  {SFX_GP_BLACKOUT_BACK, 0, 14, 72, 62, 706, 160, 25, 240, 1},
  {SFX_GP_BLACKOUT_BACK, 6, 95, 50, 74, 256,  65, 20, 215, 4},
  {SFX_GP_BLACKOUT_BACK,14, 90, 62, 81, 512,  36, 10, 175, 6},
  /* Ghost lamp: luminous ethereal lift on, soft solidifying settle off. */
  {SFX_GP_GHOST_ON,     0,110, 69, 81, 512,  26,  6, 205, 6},
  {SFX_GP_GHOST_ON,    10,125, 76, 88, 512,  22,  5, 190, 8},
  {SFX_GP_GHOST_ON,     0, 95, 86, 98,   0,  35, 55, 155, 8},
  {SFX_GP_GHOST_OFF,    0, 95, 81, 66, 512,  24,  6, 195, 4},
  {SFX_GP_GHOST_OFF,    8, 95, 74, 59, 256,  32,  8, 175, 4},
  /* Night bus: crisp pneumatic folding doors, big cheerful double blast horn. */
  {SFX_GP_BUS_DOOR,     0, 64, 96, 84,   0,  44, 68, 225, 4},
  {SFX_GP_BUS_DOOR,    14, 48, 66, 58, 706, 125, 40, 160, 3},
  {SFX_GP_BUS_DOOR,    64, 22, 44, 32, 256, 115, 20, 255, 1},
  {SFX_GP_BUS_HORN,     0, 76, 55, 55, 256, 130, 95, 260, 4},
  {SFX_GP_BUS_HORN,     0, 76, 62, 62, 256, 110, 80, 225, 4},
  {SFX_GP_BUS_HORN,    92,130, 55, 55, 256, 135, 95, 275, 4},
  {SFX_GP_BUS_HORN,    92,130, 62, 62, 256, 115, 80, 240, 4},
  {SFX_GP_BUS_HORN,    92,125, 67, 67, 256,  85, 55, 165, 6},
  /* 116..122 Grand Prix jingles (100% original, zero idle CPU cost). */
  /* 1st place race win (~2.6 s, D major brass + sparkle bell fanfare). */
  {SFX_GP_WIN,          0, 62, 62, 62, 256,  72, 20, 215, 2},
  {SFX_GP_WIN,         54, 48, 66, 66, 256,  72, 20, 215, 2},
  {SFX_GP_WIN,         96, 56, 69, 69, 256,  74, 20, 225, 2},
  {SFX_GP_WIN,        146, 78, 71, 71, 256,  76, 22, 230, 2},
  {SFX_GP_WIN,        216, 52, 69, 69, 256,  72, 20, 215, 2},
  {SFX_GP_WIN,        262,360, 74, 74, 256,  84, 24, 245, 3},
  {SFX_GP_WIN,          0,145, 50, 50, 256,  55, 18, 195, 3},
  {SFX_GP_WIN,        146,115, 55, 55, 256,  55, 18, 195, 3},
  {SFX_GP_WIN,        262,340, 50, 50, 256,  58, 18, 210, 3},
  {SFX_GP_WIN,        262,350, 66, 66, 256,  62, 16, 195, 4},
  {SFX_GP_WIN,        262,350, 69, 69, 256,  62, 16, 195, 4},
  {SFX_GP_WIN,        266,330, 78, 78, 512,  34,  6, 170, 2},
  {SFX_GP_WIN,        282,360, 86, 86, 706,  80, 10, 160, 2},
  /* 2nd / 3rd place podium (~2.1 s, F major warm upbeat cadence). */
  {SFX_GP_PODIUM,       0, 56, 60, 60, 256,  64, 16, 205, 2},
  {SFX_GP_PODIUM,      50, 56, 65, 65, 256,  66, 16, 215, 2},
  {SFX_GP_PODIUM,     100, 56, 67, 67, 256,  68, 18, 220, 2},
  {SFX_GP_PODIUM,     150, 66, 69, 69, 256,  70, 18, 225, 2},
  {SFX_GP_PODIUM,     210,300, 72, 72, 256,  74, 20, 235, 3},
  {SFX_GP_PODIUM,       0,205, 53, 53, 256,  48, 14, 185, 3},
  {SFX_GP_PODIUM,     210,290, 53, 53, 256,  52, 14, 195, 3},
  {SFX_GP_PODIUM,     210,295, 65, 65, 256,  56, 14, 185, 3},
  {SFX_GP_PODIUM,     210,295, 69, 69, 512,  30,  6, 170, 3},
  {SFX_GP_PODIUM,     222,300, 77, 77, 706,  65,  8, 145, 2},
  /* Further back (~1.9 s, kind jaunty smile cadence — playful, not sad). */
  {SFX_GP_BACK,         0, 56, 67, 67, 256,  54, 14, 195, 2},
  {SFX_GP_BACK,        52, 56, 64, 64, 256,  52, 14, 190, 2},
  {SFX_GP_BACK,       104, 72, 62, 62, 256,  52, 14, 190, 2},
  {SFX_GP_BACK,       184, 42, 62, 62, 512,  32,  8, 180, 1},
  {SFX_GP_BACK,       222, 42, 64, 64, 512,  32,  8, 185, 1},
  {SFX_GP_BACK,       260,210, 67, 67, 256,  56, 14, 210, 2},
  {SFX_GP_BACK,       260,200, 60, 60, 256,  48, 12, 185, 2},
  {SFX_GP_BACK,       260,200, 64, 64, 256,  48, 12, 180, 2},
  {SFX_GP_BACK,       270,190, 72, 72, 706,  50,  8, 135, 2},
  /* Cup won (~5.4 s, E major grand drive-of-honour fanfare, 21 parts). */
  {SFX_GP_CUP_WIN,      0, 74, 64, 64, 256,  74, 20, 220, 2},
  {SFX_GP_CUP_WIN,     68, 56, 68, 68, 256,  74, 20, 220, 2},
  {SFX_GP_CUP_WIN,    118, 64, 71, 71, 256,  78, 22, 230, 2},
  {SFX_GP_CUP_WIN,    176,165, 76, 76, 256,  84, 24, 240, 3},
  {SFX_GP_CUP_WIN,      0,330, 52, 52, 256,  58, 18, 205, 4},
  {SFX_GP_CUP_WIN,    176,155, 68, 68, 256,  62, 16, 190, 3},
  {SFX_GP_CUP_WIN,    346, 64, 78, 78, 256,  80, 22, 235, 2},
  {SFX_GP_CUP_WIN,    406, 56, 76, 76, 256,  76, 20, 225, 2},
  {SFX_GP_CUP_WIN,    458, 64, 75, 75, 256,  76, 20, 225, 2},
  {SFX_GP_CUP_WIN,    518, 64, 71, 71, 256,  74, 20, 220, 2},
  {SFX_GP_CUP_WIN,    578,125, 73, 73, 256,  78, 22, 230, 2},
  {SFX_GP_CUP_WIN,    346,230, 57, 57, 256,  56, 18, 200, 4},
  {SFX_GP_CUP_WIN,    578,165, 59, 59, 256,  58, 18, 205, 4},
  {SFX_GP_CUP_WIN,    710, 54, 71, 71, 256,  76, 20, 225, 2},
  {SFX_GP_CUP_WIN,    760, 54, 73, 73, 256,  78, 22, 230, 2},
  {SFX_GP_CUP_WIN,    810, 64, 75, 75, 256,  82, 22, 235, 2},
  {SFX_GP_CUP_WIN,    870,480, 76, 76, 256,  88, 26, 255, 4},
  {SFX_GP_CUP_WIN,    870,470, 52, 52, 256,  62, 20, 220, 4},
  {SFX_GP_CUP_WIN,    870,470, 68, 68, 256,  66, 18, 205, 4},
  {SFX_GP_CUP_WIN,    870,470, 71, 71, 256,  66, 18, 200, 4},
  {SFX_GP_CUP_WIN,    876,450, 80, 80, 512,  34,  6, 175, 2},
  {SFX_GP_CUP_WIN,    896,460, 88, 88, 706,  88, 10, 170, 2},
  /* New track record (~1.5 s, sparkling rapid ascending chime). */
  {SFX_GP_RECORD,       0, 44, 64, 64, 512,  30,  6, 195, 1},
  {SFX_GP_RECORD,      28, 48, 68, 68, 512,  30,  6, 200, 1},
  {SFX_GP_RECORD,      56, 52, 71, 71, 512,  30,  6, 205, 1},
  {SFX_GP_RECORD,      84, 62, 76, 76, 512,  32,  6, 215, 1},
  {SFX_GP_RECORD,     116,180, 80, 80, 512,  34,  6, 215, 2},
  {SFX_GP_RECORD,     148,220, 83, 83, 706,  75, 10, 205, 2},
  {SFX_GP_RECORD,     148,210, 76, 76, 256,  55, 14, 185, 2},
  /* Points counting tick (~44 ms, gentle crisp tuned marimba/bell pip). */
  {SFX_GP_POINT_TICK,   0, 11, 76, 78, 512,  26,  4, 165, 1},
  {SFX_GP_POINT_TICK,   0,  8, 88, 88, 706,  35,  6,  95, 1},
  /* Points finished tallying (~0.85 s, warm confirming chime chord). */
  {SFX_GP_POINTS_DONE,  0,165, 69, 69, 512,  30,  6, 195, 1},
  {SFX_GP_POINTS_DONE, 12,175, 73, 73, 512,  28,  6, 195, 1},
  {SFX_GP_POINTS_DONE, 24,195, 76, 76, 512,  28,  6, 205, 1},
  {SFX_GP_POINTS_DONE, 24,200, 81, 81, 706,  62,  8, 160, 2},
  /* Internal 1-bar Grand Prix last-lap brass & bell fanfare (triggered by audio_last_lap(1)). */
  {-1,   0, 56, 62, 62, 256,  72, 20, 235, 2},
  {-1,  52, 56, 67, 67, 256,  72, 20, 240, 2},
  {-1, 104, 56, 69, 69, 256,  75, 22, 245, 2},
  {-1, 156,168, 74, 74, 256,  82, 24, 260, 3},
  {-1, 156,168, 69, 69, 256,  64, 18, 220, 3},
  {-1, 156,175, 86, 86, 706, 120, 14, 195, 2},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

/* ---- Acoustic room presets --------------------------------------------- */

struct RoomKind {
  int delay[4];
  int gain;                          /* feedback Q15 */
  int damp;                          /* lowpass damping Q15 */
  int wet;                           /* echo return level Q12 */
  int music_send;                    /* Q12 send of music to room */
  int car_send;                      /* Q12 send of engine/road/effects to room */
};

static struct RoomKind rooms[ROOM_COUNT] = {
  /* 0 ROOM_OPEN */       {{311, 419, 541, 677},   13200, 12000,  780,  700,  420},
  /* 1 ROOM_STREET */     {{241, 353, 487, 613},   21500, 14500, 1950,  900, 1650},
  /* 2 ROOM_TUNNEL */     {{389, 521, 673, 839},   28800, 17500, 3950, 1100, 3400},
  /* 3 ROOM_HALL */       {{613, 821,1061,1327},   26200, 15500, 3100, 1300, 2600},
  /* 4 ROOM_SEA */        {{521, 701, 911,1151},   20500, 13000, 1650,  950, 1150},
  /* 5 ROOM_GARAGE */     {{149, 211, 281, 359},   23800, 13500, 2700, 1200, 2400},
  /* 6 ROOM_PIPE */       {{173, 257, 349, 449},   29600, 22500, 4100, 1400, 3600},
  /* 7 ROOM_UNDERWATER */ {{733, 977,1249,1543},   29400,  7800, 4200, 1900, 3200},
  /* 8 ROOM_SILENT */     {{131, 179, 239, 293},   12000,  8000,  350,  200,  200}
};

/* ---- Engine state (our car + 4 nearby vehicles) ------------------------ */

static int eng_model = 0;            /* 0, 1, or 2 during prototype comparison */
static int eng_speed;                /* cm/s */
static int eng_gear;                 /* -1, 0, 1..5 */
static int eng_last_gear;
static int eng_throttle;             /* 0..255 */
static int eng_flags;
static int eng_rpm = 850;            /* smoothed RPM * 1 (700..7800) */
static int eng_load;                 /* smoothed throttle load 0..4096 */
static int eng_on_gain;              /* smooth fade-in/out 0..4096 */
static int eng_shift_cut;            /* blocks remaining in shift torque cut */
static int eng_pop_cool;             /* cooldown blocks between auto shift pops */
static int eng_od_gain;              /* overdrive siren fade 0..4096 */
static int eng_od_pitch = 380 * 16;  /* overdrive siren Hz*16 */
static struct Tone eng_t[4];         /* main, sub, harmonic, siren/FM */
static struct Pole eng_body;         /* exhaust body resonator */
static struct Pole eng_exh_noise;    /* cylinder-gated exhaust puff filter */
static int eng_lp;                   /* gentle exhaust warmth 1-pole state */
static int eng_lp2;                  /* second warmth stage */
static unsigned eng_ph0;             /* firing phase accumulator */
static unsigned eng_ph1;             /* crank/bank-2 phase accumulator */
static unsigned eng_ph2;             /* upper mechanical harmonic phase */
static int eng_cyl_jit;              /* per-cylinder firing strength jitter */
static unsigned eng_last_top;        /* detect firing stroke wrap */
static int eng_cool_tick;            /* cooling metal ping envelope */
static struct Tone eng_cool_t;       /* cooling metal ping oscillator */

/* Nearby vehicle slot state. */
struct OtherCar {
  int kind;
  int speed;
  int dist_m;
  int closing;
  int pan;
  int level;                         /* smoothed gain 0..4096 */
  struct Tone t0;
  struct Tone t1;
  struct Pole body;
};
static struct OtherCar others[OTHER_COUNT];

/* ---- Road, wind, surface, drift, scrape -------------------------------- */

static int road_speed;               /* cm/s */
static int road_phase = -1;          /* 0..4095 between lamps, or -1 off-road */
static int road_prev_phase = -1;     /* previous phase for lamp-wrap detection */
static int road_lamp_cool;           /* suppresses double lamp breath if audio_pass called */
static int surf_ground = SURF_ASPHALT;
static int surf_drift;               /* 0..255 */
static int surf_charge;              /* 0..3 */
static int surf_scrape;              /* 0..255 + optional SCRAPE_RAIL */

static int wind_lvl;
static int tyre_lvl;
static int drift_lvl;
static int scrape_lvl;
static int joint_accum;              /* distance accumulator for concrete/wood joints */
static int joint_pulse;              /* blocks remaining in joint double-thump */
static struct Pole wind_low;
static struct Pole wind_hi;
static struct Pole tyre_band;
static struct Pole drift_res1;
static struct Pole drift_res2;
static struct Pole scrape_band;
static struct Tone steel_hum;
static struct Tone drift_tone;
static struct Tone scrape_tone;

/* ---- Music, radio, and lamp-beat sync ---------------------------------- */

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
static int now;                      /* elapsed 4 ms score blocks */
static int wait_blocks;
static int after_piece;
static int clock_acc;                /* fractional Q12 score clock for +-6% tempo sync */
static int od_open;                  /* 0..4096 smooth overdrive filter opening */
static int music_lp;                 /* 1-pole warmth filter on music bus */
static int music_xfade = 4096;       /* 0..4096 smooth music crossfade envelope */
static int music_xfade_dir;          /* -1 fading out to switch, 0 steady, +1 fading in */
static int music_xfade_step = 146;   /* Q12 step per 4 ms block */
static int sfx_last_tick[SFX_COUNT]; /* per-effect cooldown timestamp */
static int bulb_streak;              /* auto-rising step when SFX_GP_BULB is called directly */
static int bulb_last_tick;           /* block timestamp of previous bulb chime */
static int shout_last_tick;          /* block timestamp of previous GP driver shout */
static int last_lap;                 /* 1: GP last-lap mode (+2 semitones, +8% tempo) */
static int last_lap_hold;            /* blocks remaining in the 1-bar last-lap fanfare */
static int room_hold;                /* blocks to stabilize underwater room chatter */
static int bird_cd;                  /* blocks until next daytime songbird chirp */
static int bird_left;                /* blocks remaining in active bird phrase */
static int bird_hz;                  /* active bird pitch Hz */
static int bird_slide;               /* pitch glide per block */
static int child_cd;                 /* blocks until next distant daytime voice */
static int child_left;               /* blocks remaining in distant voice syllable */
static int child_hz;                 /* active distant voice formant pitch */
static struct Pole crowd_hi;         /* upper vocal-cheer formant band for HUM_CROWD */

/* Radio signal shaping and analogue tuning state. */
static int radio_rec = 255;          /* 0..255 reception */
static int radio_tun = 0;            /* 0..255 tunnel thinning */
static int radio_stall = 0;          /* 0..255 stall tearing */
static int tune_left = 0;            /* blocks remaining in station search */
static int tune_total = 115;         /* 0.46 s station search */
static int tune_target = 0;          /* destination piece */
static struct Tone tune_whistle;
static struct Pole tune_static;
static struct Pole radio_band;       /* narrow radio / tunnel bandpass */
static int stall_drop = 0;           /* countdown for stall signal dropout */

/* ---- Real-time text-driven voice synthesizer --------------------------- */

#define PHONES_MAX 120

struct Phone {
  unsigned short dur;                /* duration in 4 ms blocks */
  unsigned short f0_mul;             /* pitch multiplier in Q10 (1024 = 1.0) */
  unsigned short f0_end;             /* end pitch multiplier in Q10 */
  unsigned short f1;                 /* formant 1 Hz */
  unsigned short f2;                 /* formant 2 Hz */
  unsigned short f3;                 /* formant 3 Hz */
  unsigned char voiced;              /* glottal buzz 0..255 */
  unsigned char breath;              /* aspiration breath 0..255 */
  unsigned char fric;                /* fricative noise 0..255 */
  unsigned char fric_hz;             /* fricative center Hz / 40 */
};

struct SpeakerDef {
  int f0_hz;                         /* nominal fundamental Hz */
  int tract;                         /* vocal tract formant scale (1024 = adult male) */
  int rate;                          /* speaking tempo scale (1024 = normal) */
  int gravel;                        /* pitch/amp roughness 0..255 */
  int breath;                        /* baseline breathiness 0..255 */
  int on_radio;                      /* 1 = narrow radio band, 0 = direct/close */
  int gain;                          /* output trim (1024 = 1.0) */
};

#define SPEAKER_SEVEN 11
#define SPEAKER_OLE 12
#define SPEAKER_BELL 13
#define SPEAKER_REX 14
#define SPEAKER_TOTAL 15

static struct SpeakerDef speakers[SPEAKER_TOTAL] = {
  /* 0 WHO_LOU */       {108,  995, 1185, 118,  34, 1, 1020},
  /* 1 WHO_ODETTE */    {214, 1185,  990,  22,  30, 1,  960},
  /* 2 WHO_BRAM */      {102,  970, 1090,  85,  24, 1,  990},
  /* 3 WHO_INES */      {176, 1110, 1120,  38,  26, 1,  970},
  /* 4 WHO_PIM */       {172, 1125,  860,  18,  24, 1,  940},
  /* 5 WHO_PO */        {188, 1160,  850,  18,  26, 1,  940},
  /* 6 WHO_VEIT */      {148, 1050,  890,  32,  26, 1,  970},
  /* 7 WHO_SAL */       {124, 1015, 1180,  62,  42, 1,  940},
  /* 8 WHO_CLOSE */     {224, 1190, 1360,  16, 145, 0,  600},
  /* 9 WHO_NELL */      {204, 1170, 1020,  20,  32, 0,  920},
  /* 10 WHO_KIT */      {238, 1245,  910,  12,  26, 0,  920},
  /* 11 SPEAKER_SEVEN */{162, 1080,  940,  16,  24, 0,  950},
  /* 12 SPEAKER_OLE */  { 92,  945, 1080,  92,  34, 0, 1010},
  /* 13 SPEAKER_BELL */ {136, 1035,  980,  36,  28, 0,  960},
  /* 14 SPEAKER_REX */  {340, 1340,  820,  78,  44, 0,  780}
};

static struct Phone v_phones[PHONES_MAX];
static int v_count;
static int v_idx;
static int v_age;
static int v_who;
static int v_is_pace;                /* 1 while speaking a road pacenote (crisper mix) */
static int v_fading;
static int v_wobble;
static int v_shake;
static int v_duck = 4096;            /* smooth music duck while speaking */
static struct Tone v_glottis;
static struct Pole v_f1;
static struct Pole v_f2;
static struct Pole v_f3;
static struct Pole v_fric;
static struct Pole v_radio_bp;
static int v_breath_lvl;
static int v_fric_lvl;
static int v_lp;
static int v_f1_cur = 500;
static int v_f2_cur = 1400;
static int v_f3_cur = 2500;

/* ---- Continuous hums, room, master state ------------------------------- */

static struct Run runs[RUNS];
static struct PassWhoosh passes[PASSES];
static struct Tone hum_t[HUM_COUNT][2];
static struct Pole hum_band[HUM_COUNT];
static int hum_near[HUM_COUNT];
static int hum_level[HUM_COUNT];
static int hum_last_hz[HUM_COUNT];
static int hum_last_bw[HUM_COUNT];

/* Delayed muffled radio buffer for HUM_WALL_RADIO (hut record through a wall,
 * ~164 ms behind the live radio music). */
#define WALL_DELAY 2048
static short wall_ring[WALL_DELAY];
static int wall_pos;
static int wall_lp;

static struct Room room;
static int room_kind = -1;
static int room_wet;

static int music_gain;
static int effect_gain;
static int press = 4096;
static int seed = 1337;
static unsigned chance = 20261227u;
static int last_half;
static int tick;

/* ---- Initialization and level controls --------------------------------- */

int synth_init(void){
  int bytes = 0;
  mix_init_trig();
  init_waves();
  /* MIDI 96 (C7 = 2093.005 Hz) at 12.5 kHz, stepping by 1/48 octave. */
  int v = 719150878;
  for (int i = 0; i < 49; i++){
    pitch_table[i] = v;
    v += MIX_MULH(v, 62471733);
  }
  music = (struct MusicFile*)plat_map_file("/overdrive2/data/music.dat", &bytes);
  if (!music || music->magic != MUSIC_MAGIC) music = 0;
  synth_room(ROOM_OPEN);
  synth_levels(6, 6);
  return 0;
}

void synth_levels(int m, int effects){
  static int percent[9] = {0, 8, 18, 32, 50, 74, 100, 122, 142};
  m = s_clamp(m, 0, 8);
  effects = s_clamp(effects, 0, 8);
  music_gain = percent[m] * 6400 / 100;
  effect_gain = percent[effects] * 11200 / 100;
}

void synth_engine_model(int model){
  eng_model = s_clamp(model, 0, 2);
}

/* ---- Car engine synthesis (3 candidate models + 4 nearby vehicles) ----- */

void synth_engine(int speed, int gear, int throttle, int flags){
  int abs_spd = s_abs(speed);
  if (gear != eng_gear && (flags & ENG_RUNNING) && abs_spd > 600 && eng_gear > 0 && gear > 0){
    eng_shift_cut = 18;              /* 72 ms smooth shift torque cut */
    /* Only pop exhaust on spirited shifts, with a 1 s cooldown so gear hunting never spams. */
    if (eng_pop_cool <= 0 && (throttle > 180 || (gear < eng_gear && abs_spd > 3000))){
      synth_effect(SFX_EXHAUST_POP, 130 + (throttle >> 3));
      eng_pop_cool = 250;
    }
  }
  if ((flags & ENG_SHIFT_POP) && !(eng_flags & ENG_SHIFT_POP)){
    synth_effect(SFX_EXHAUST_POP, 175);
    eng_pop_cool = 120;
  }
  eng_last_gear = eng_gear;
  eng_speed = speed;
  eng_gear = gear;
  eng_throttle = s_clamp(throttle, 0, 255);
  eng_flags = flags;
}

/* Compute target RPM (750..7200) from forward speed (cm/s), gear, and load.
 * Matched to game.c's 5-speed shift points (15, 27, 39, 52 m/s), with gear 5
 * voiced as a relaxed GT cruising gear (~3500 RPM at 60 m/s, ~5000 at 88 m/s)
 * so long night drives never fatigue the ear. */
static int target_rpm(int speed_cms, int gear, int throttle, int flags){
  static int gear_top[6] = {1700, 1850, 3200, 4500, 6000, 10800};
  int spd = s_abs(speed_cms);
  if (gear == 0){
    return 820 + throttle * 14;
  }
  int g = gear < 0 ? 0 : s_clamp(gear, 1, 5);
  int top = gear_top[g];
  int span = (g == 5) ? 4500 : 5400;
  int rpm = 1000 + (spd * span) / top;
  if (flags & ENG_DRIFT) rpm += 360 + (throttle * 3 / 2);
  if (flags & ENG_AIRBORNE) rpm += throttle * 7;
  if (flags & ENG_OVERDRIVE) rpm += 420;
  return s_clamp(rpm, 820, 7200);
}

/* Render our car's 4-stroke engine into out according to eng_model (0..2).
 * All three models use physical cylinder-firing modulation of both harmonic
 * exhaust pulses and broadband combustion air so they read as warm mechanical
 * 4-stroke engines rather than synthetic organs, kept around -22..-25 LUFS. */
static void render_engine(int* out){
  int buf[HALF_BLOCK];
  int raw[HALF_BLOCK];
  int nbuf[HALF_BLOCK];
  int running = (eng_flags & ENG_RUNNING) ? 1 : 0;
  int goal_on = running ? 4096 : 0;
  if (eng_on_gain < goal_on) eng_on_gain = s_min(eng_on_gain + 160, goal_on);
  else if (eng_on_gain > goal_on) eng_on_gain = s_max(eng_on_gain - 130, goal_on);
  if (eng_on_gain <= 0){
    eng_t[3].level = 0;
    return;
  }

  if (eng_pop_cool > 0) eng_pop_cool--;
  int tgt_rpm = target_rpm(eng_speed, eng_gear, eng_throttle, eng_flags);
  if (eng_shift_cut > 0){
    eng_shift_cut--;
    tgt_rpm -= 480;
  }
  /* Rough organic idle lope when standing or crawling near idle RPM. */
  int idle_amt = s_clamp(1650 - eng_rpm, 0, 850);
  int idle_lope = 0;
  if (idle_amt > 0){
    int w1 = mix_sin((tick * 37) & MIX_ANGLE_MASK) >> 10;
    int w2 = mix_sin((tick * 97 + 700) & MIX_ANGLE_MASK) >> 11;
    int w3 = ((int)(s_rand(&chance) & 63) - 32);
    idle_lope = ((w1 + w2 + w3) * idle_amt) / 850;
  }
  int slewed = eng_rpm + ((tgt_rpm - eng_rpm) >> 4);
  if (slewed == eng_rpm) slewed += (tgt_rpm > eng_rpm) - (tgt_rpm < eng_rpm);
  eng_rpm = s_clamp(slewed, 680, 7800);

  /* Smooth flywheel/throttle inertia so rapid gas feathering breathes naturally instead of pulsing. */
  int load_tgt = (eng_shift_cut > 0) ? 900 : (eng_throttle * 16);
  if (eng_flags & ENG_DRIFT) load_tgt = s_min(load_tgt + 900, 4096);
  eng_load += (load_tgt - eng_load) >> 5;

  int rpm = s_max(eng_rpm + idle_lope, 650);
  int cut_gain = (eng_shift_cut > 0) ? 2000 : 4096;
  /* Calibrated warm & non-fatiguing (~-25 LUFS cruising) underneath night radio music. */
  int base_amp = (235 + ((eng_load * 115) >> 12) + (rpm / 48)) * eng_on_gain >> 12;
  base_amp = (base_amp * cut_gain) >> 12;
  if (rpm > 4000) base_amp = base_amp * (10800 - rpm) / 6800;

  /* Chosen winning engine (from 3 two-minute prototypes): Twin-Cam Inline-6 GT
   * with warm 4-stroke low-RPM sub-throb, cylinder-gated combustion air, smooth
   * torque-cut gear shifts, and a silky singing upper register that never tires. */
  {
    int fire_hz16 = (rpm * 4) / 5;
    unsigned step0 = (unsigned)hz16_step(fire_hz16);
    unsigned step1 = step0 >> 1;      /* 4-stroke half-order crank growl */
    unsigned step2 = step0 * 2;       /* singing upper mechanical harmonic */
    int jit_amt = s_clamp(210 - rpm / 36, 25, 190);
    int n_mix = 270 + ((eng_load * 300) >> 12) + (rpm < 1800 ? 90 : 0);
    int sub_mix = s_clamp(640 - rpm / 18, 340, 620);
    int h2_mix = s_clamp(100 + (rpm - 1800) / 16 + ((eng_load * 120) >> 12), 85, 410);
    unsigned ph0 = eng_ph0;
    unsigned ph1 = eng_ph1;
    unsigned ph2 = eng_ph2;
    unsigned s = (unsigned)seed;

    for (int i = 0; i < HALF_BLOCK; i++){
      unsigned top = ph0 >> 30;
      if (top < eng_last_top){
        s = s * 1664525u + 1013904223u;
        eng_cyl_jit = 1024 + ((((int)(s >> 22) & 511) - 256) * jit_amt >> 8);
      }
      eng_last_top = top;
      int i0 = (int)(ph0 >> 22);
      int i1 = (int)(ph1 >> 22);
      int i2 = (int)(ph2 >> 22);
      int env = 210 + ((sine[i0] + 32768) >> 7);
      s = s * 1664525u + 1013904223u;
      int wn = ((int)s >> 17);
      int exh_n = (wn * env >> 10) * n_mix >> 8;
      int tone = (wave_eng_fire[i0] * 600 >> 10)
               + (wave_eng_sub[i1] * sub_mix >> 10)
               + (wave_eng_sub[i2] * h2_mix >> 10);
      raw[i] = ((tone * eng_cyl_jit >> 10) * base_amp) >> 1;
      nbuf[i] = (exh_n * base_amp) >> 1;
      ph0 += step0;
      ph1 += step1;
      ph2 += step2;
    }
    eng_ph0 = ph0;
    eng_ph1 = ph1;
    eng_ph2 = ph2;
    seed = (int)s;

    int body_f = s_clamp(165 + rpm / 15 + ((eng_load * 85) >> 12), 150, 740);
    mix_tune(&eng_body, body_f * 2, (320 + rpm / 18) * 2);
    mix_pole(buf, raw, HALF_BLOCK, &eng_body);

    int nf = s_clamp(340 + rpm / 8 + ((eng_load * 210) >> 12), 290, 1550);
    mix_band(&eng_exh_noise, nf * 2, (nf + 420) * 2);
    mix_pole_add(buf, nbuf, HALF_BLOCK, &eng_exh_noise);

    int alpha = s_clamp(1080 + ((eng_load * 520) >> 12) + rpm / 9, 960, 2450);
    int lp1 = eng_lp;
    int lp2 = eng_lp2;
    for (int i = 0; i < HALF_BLOCK; i++){
      lp1 += ((buf[i] - lp1) >> 12) * alpha;
      lp2 += ((lp1 - lp2) >> 12) * 2150;
      out[i] += (lp2 * 12) >> 4;
    }
    eng_lp = lp1;
    eng_lp2 = lp2;
  }

  /* Overdrive second voice: silky distant rising siren hovering softly above the engine. */
  int od_tgt = (eng_flags & ENG_OVERDRIVE) ? 4096 : 0;
  if (eng_od_gain < od_tgt) eng_od_gain = s_min(eng_od_gain + 32, od_tgt);
  else if (eng_od_gain > od_tgt) eng_od_gain = s_max(eng_od_gain - 28, od_tgt);
  if (eng_od_gain > 0){
    int spd = s_clamp(s_abs(eng_speed), 2500, 9500);
    int siren_tgt = (420 + (spd - 2500) * 480 / 7000) * 16; /* 420..900 Hz */
    eng_od_pitch += (siren_tgt - eng_od_pitch) >> 5;
    int vib = mix_sin((tick * 19) & MIX_ANGLE_MASK) >> 12;
    eng_t[3].step = hz16_step(eng_od_pitch + vib);
    eng_t[3].mstep = hz16_step(eng_od_pitch * 2);
    eng_t[3].depth = (10 * INDEX_ONE) / 100;
    /* Deliberately quiet and ethereal: "like a siren far away". */
    int s_goal = ((eng_od_gain * 92) >> 12) << 12;
    eng_t[3].slope = (s_goal - eng_t[3].level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &eng_t[3], sine);
  } else {
    eng_t[3].level = 0;
  }
}

void synth_other(int slot, int kind, int speed, int dist_m, int closing, int pan){
  if (slot < 0 || slot >= OTHER_COUNT) return;
  struct OtherCar* c = &others[slot];
  c->kind = s_clamp(kind, 0, VEH_COUNT - 1);
  c->speed = s_abs(speed);
  c->dist_m = s_clamp(dist_m, 0, 255);
  c->closing = s_clamp(closing, -12000, 12000);
  c->pan = s_clamp(pan, -128, 127);
}

/* Render up to 4 nearby vehicles with acoustic Doppler shift. */
static void render_others(int* out){
  int buf[HALF_BLOCK];
  for (int i = 0; i < OTHER_COUNT; i++){
    struct OtherCar* c = &others[i];
    int goal = 0;
    if (c->kind != VEH_NONE && c->dist_m < 200){
      /* Smooth inverse-distance curve: loud close by, fades out by 200 m. */
      int d = c->dist_m + 10;
      goal = 4096 * 12 / d;
      if (c->dist_m > 130) goal = goal * (200 - c->dist_m) / 70;
      goal = s_clamp(goal, 0, 4096);
    }
    c->level += (goal - c->level) >> 3;
    if (c->level < 8 && c->t0.level == 0 && c->t1.level == 0) continue;

    /* Acoustic Doppler multiplier in Q10 (c_sound = 34000 cm/s). */
    int denom = s_clamp(34000 - c->closing, 24000, 48000);
    int doppler = (34000 << 10) / denom;   /* ~725 .. 1450 */
    int spd = s_clamp(c->speed, 500, 9500);
    int hz16 = 80 * 16;
    int* w0 = wave_eng_fire;
    int body_f = 240;
    int amp = 750;

    if (c->kind == VEH_HAUL){
      /* Deep diesel road train felt in the stomach (32..68 Hz + low turbo). */
      hz16 = (32 + spd * 36 / 7000) * 16;
      w0 = wave_eng_sub;
      body_f = 135;
      amp = 1350;
    } else if (c->kind == VEH_MOTO){
      /* High-revving twin motorcycles (150..420 Hz). */
      hz16 = (150 + spd * 260 / 9000) * 16;
      w0 = wave_saw_warm;
      body_f = 680;
      amp = 680;
    } else if (c->kind == VEH_CABRIO){
      /* Odette's crisp sporty cabriolet (85..240 Hz). */
      hz16 = (85 + spd * 155 / 9000) * 16;
      w0 = wave_eng_boxer;
      body_f = 420;
      amp = 820;
    } else if (c->kind == VEH_PATROL){
      /* Bram's heavy V8 patrol car (52..155 Hz). */
      hz16 = (52 + spd * 105 / 9000) * 16;
      w0 = wave_eng_sub;
      body_f = 210;
      amp = 950;
    } else if (c->kind == VEH_RALLY){
      /* Veit's snappy small rally car (105..290 Hz). */
      hz16 = (105 + spd * 185 / 8000) * 16;
      w0 = wave_eng_fire;
      body_f = 520;
      amp = 800;
    } else if (c->kind == VEH_BOAT){
      /* Sal's throaty amphibious marine engine (48..130 Hz). */
      hz16 = (48 + spd * 82 / 7000) * 16;
      w0 = wave_eng_sub;
      body_f = 180;
      amp = 950;
    } else {
      /* Ordinary road car (68..185 Hz). */
      hz16 = (68 + spd * 115 / 8000) * 16;
      w0 = wave_eng_fire;
      body_f = 260;
      amp = 660;
    }

    hz16 = (hz16 * doppler) >> 10;
    mix_clear(buf, HALF_BLOCK);
    int lvl = ((c->level * amp) >> 12) << 12;
    c->t0.step = hz16_step(hz16);
    c->t0.slope = (lvl - c->t0.level) / HALF_BLOCK;
    mix_wave(buf, HALF_BLOCK, &c->t0, w0);

    if (c->kind == VEH_HAUL){
      /* Heavy diesel second sub-throb + faint turbo whine. */
      c->t1.step = hz16_step(hz16 >> 1);
      c->t1.slope = ((lvl * 3 / 4) - c->t1.level) / HALF_BLOCK;
      mix_wave(buf, HALF_BLOCK, &c->t1, wave_sub_round);
    } else if (c->kind == VEH_RALLY || c->kind == VEH_BOAT){
      /* Snow chains rattle (Veit) or water churn (Sal). */
      int nbuf[HALF_BLOCK];
      int n_lvl = (lvl >> 2);
      seed = mix_noise(nbuf, HALF_BLOCK, seed, n_lvl, 0);
      mix_add(buf, nbuf, HALF_BLOCK, 2200);
    }

    int bf = s_clamp((body_f * doppler) >> 10, 120, 2200);
    mix_tune(&c->body, bf * 2, (bf + 180) * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &c->body);
  }
}

/* ---- Road, wind, surface textures, drift squeal, scrape, passing ------- */

void synth_road(int speed, int phase){
  int spd = s_abs(speed);
  /* Subtle rhythmic air-pulse when crossing a roadside lamp (phase wrap 4095 -> 0)
   * so the player feels road lamps landing on the musical beat at 60 m/s. */
  if (phase >= 0 && road_prev_phase > 2800 && phase < 1200 && spd >= 2600 && road_lamp_cool <= 0){
    synth_pass(PASS_LAMP, spd, (tick & 1) ? 45 : -45);
    road_lamp_cool = 45;
  }
  road_prev_phase = phase;
  road_speed = spd;
  road_phase = phase;
}

void synth_surface(int ground, int drift_angle, int drift_charge, int scrape){
  surf_ground = s_clamp(ground, 0, SURF_COUNT - 1);
  surf_drift = s_clamp(drift_angle, 0, 255);
  surf_charge = s_clamp(drift_charge, 0, 3);
  surf_scrape = scrape;
}

void synth_pass(int kind, int speed, int side){
  if (kind == PASS_LAMP) road_lamp_cool = 45;
  struct PassWhoosh* p = &passes[0];
  for (int i = 0; i < PASSES; i++){
    if (!passes[i].active){
      p = &passes[i];
      break;
    }
    if (passes[i].age > p->age) p = &passes[i];
  }
  p->active = 1;
  p->age = 0;
  p->kind = s_clamp(kind, 0, PASS_COUNT - 1);
  p->speed = s_clamp(s_abs(speed), 1000, 12000);
  p->side = s_clamp(side, -128, 127);
  /* Faster speeds make a crisper, shorter whoosh. */
  p->dur = s_clamp(62 - p->speed / 260, 18, 56);
  if (p->kind == PASS_TRUCK) p->dur += 24;
  else if (p->kind == PASS_CAR) p->dur += 10;
  p->tone.level = 0;
  p->band.y1 = p->band.y2 = 0;
}

/* Render wind, tyre surface texture, concrete joints, drift, scrape, and passing whooshes. */
static void render_road(int* out){
  int buf[HALF_BLOCK];
  int spd = s_clamp(road_speed, 0, 10500);
  int grounded = (surf_ground != SURF_NOTHING && !(eng_flags & ENG_AIRBORNE));

  /* 1. Wind rush: grows smoothly with speed^2, warm cabin air, louder when gliding. */
  int w_goal = (spd * spd) / 115000;  /* ~310 at 60 m/s, ~670 at 88 m/s */
  if (eng_flags & ENG_WING) w_goal = (w_goal * 3) >> 1;
  if (room_kind == ROOM_GARAGE || room_kind == ROOM_SILENT) w_goal >>= 2;
  w_goal = s_clamp(w_goal, 0, 980);
  wind_lvl += (w_goal - wind_lvl) >> 3;
  if (wind_lvl > 4){
    int wl = wind_lvl << 12;
    seed = mix_noise(buf, HALF_BLOCK, seed, wl, 0);
    int wf_lo = s_clamp(165 + spd / 34, 160, 480);
    mix_band(&wind_low, wf_lo * 2, 210 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &wind_low);

    int wh = (wind_lvl * 3 / 10) << 12;
    seed = mix_noise(buf, HALF_BLOCK, seed, wh, 0);
    int wf_hi = s_clamp(640 + spd / 10, 600, 1750);
    mix_band(&wind_hi, wf_hi * 2, 720 * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &wind_hi);
  }

  /* 2. Ground / tyre texture by surface type. */
  int t_goal = grounded ? s_clamp(spd / 13, 0, 560) : 0;
  tyre_lvl += (t_goal - tyre_lvl) >> 3;
  if (tyre_lvl > 4){
    int f = 320;
    int bw = 380;
    int amp = tyre_lvl;
    if (surf_ground == SURF_WET){
      f = 1350 + spd / 12; bw = 1200; amp = tyre_lvl * 5 / 4;
    } else if (surf_ground == SURF_CONCRETE){
      f = 420 + spd / 25; bw = 420;
      /* Rhythmic expansion joints every ~12 m (double tap for front/rear axles). */
      joint_accum += spd;
      if (joint_accum >= 300000){
        joint_accum -= 300000;
        joint_pulse = 10;
      }
    } else if (surf_ground == SURF_COBBLES){
      int mod = mix_sin((tick * (35 + spd / 40)) & MIX_ANGLE_MASK) >> 10;
      f = s_clamp(260 + mod * 2, 160, 520); bw = 320;
      amp = tyre_lvl * (10 + s_abs(mod) / 8) / 8;
    } else if (surf_ground == SURF_GRAVEL){
      int grit = (int)(s_rand(&chance) & 511);
      f = 950 + grit; bw = 1100; amp = tyre_lvl * (10 + (grit >> 7)) / 8;
    } else if (surf_ground == SURF_SAND || surf_ground == SURF_GRASS){
      f = 340; bw = 460; amp = tyre_lvl * 4 / 5;
    } else if (surf_ground == SURF_SALT){
      f = 1650 + spd / 16; bw = 1400; amp = tyre_lvl;
    } else if (surf_ground == SURF_SNOW){
      f = 280 + spd / 35; bw = 360; amp = tyre_lvl * 9 / 10;
    } else if (surf_ground == SURF_ICE){
      f = 1850; bw = 700; amp = tyre_lvl * 7 / 10;
    } else if (surf_ground == SURF_STEEL){
      f = 540 + spd / 20; bw = 320; amp = tyre_lvl * 8 / 10;
      /* Steel deck/bridge hums with a pitched resonance! */
      int hum_hz16 = (82 + spd * 110 / 8000) * 16;
      steel_hum.step = hz16_step(hum_hz16);
      int sh_lvl = ((tyre_lvl * ((eng_flags & ENG_MAGNET) ? 1400 : 750)) >> 12) << 12;
      steel_hum.slope = (sh_lvl - steel_hum.level) / HALF_BLOCK;
      mix_wave(out, HALF_BLOCK, &steel_hum, wave_choir);
    } else if (surf_ground == SURF_WATER){
      f = 1150 + spd / 10; bw = 1350;
      amp = (eng_flags & ENG_SKIRT) ? tyre_lvl * 11 / 8 : tyre_lvl * 3 / 2;
    } else if (surf_ground == SURF_WOOD){
      f = 310 + spd / 28; bw = 260; amp = tyre_lvl * 11 / 10;
      joint_accum += spd;
      if (joint_accum >= 85000){
        joint_accum -= 85000;
        joint_pulse = 4;
      }
    } else {
      /* SURF_ASPHALT: smooth warm road hiss. */
      f = 360 + spd / 24; bw = 480; amp = tyre_lvl * 8 / 10;
    }
    if (surf_ground != SURF_STEEL) steel_hum.level = 0;

    seed = mix_noise(buf, HALF_BLOCK, seed, amp << 11, 0);
    mix_band(&tyre_band, s_clamp(f, 140, 4200) * 2, s_clamp(bw, 120, 3200) * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &tyre_band);

    /* Expansion-joint thump (double tap on concrete, plank click on wood). */
    if (joint_pulse > 0){
      if (joint_pulse == 10 || joint_pulse == 6 || (surf_ground == SURF_WOOD && joint_pulse == 4)){
        int j_lvl = s_clamp(spd / 7, 140, 720) << 12;
        seed = mix_noise(buf, HALF_BLOCK, seed, j_lvl, -j_lvl / HALF_BLOCK);
        mix_band(&wind_low, (surf_ground == SURF_WOOD ? 280 : 190) * 2, 160 * 2);
        mix_pole_add(out, buf, HALF_BLOCK, &wind_low);
      }
      joint_pulse--;
    }
  } else {
    steel_hum.level = 0;
  }

  if (road_lamp_cool > 0) road_lamp_cool--;
  /* 3. Drift squeal: textured resonant rubber howl whose pitch tracks angle, never shrill.
   * Responds naturally both to degree inputs (game.c: 0..35 deg) and 0..255 inputs. */
  int d_scaled = surf_drift <= 45 ? (surf_drift * 5) : s_min(225 + ((surf_drift - 45) >> 3), 255);
  int d_goal = (grounded && spd > 1200 && surf_drift > 7) ? (d_scaled * 5) : 0;
  drift_lvl += (d_goal - drift_lvl) >> 2;
  if (drift_lvl > 6){
    int loose = (surf_ground == SURF_GRAVEL || surf_ground == SURF_SAND ||
                 surf_ground == SURF_SNOW || surf_ground == SURF_WATER || surf_ground == SURF_SALT);
    if (loose){
      /* Loose surfaces roar/spray when drifting instead of rubber squealing. */
      seed = mix_noise(buf, HALF_BLOCK, seed, (drift_lvl * 8 / 10) << 11, 0);
      int lf = surf_ground == SURF_WATER ? 1150 : (surf_ground == SURF_SNOW ? 390 : 820);
      mix_band(&drift_res1, lf * 2, 720 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &drift_res1);
      drift_tone.level = 0;
    } else {
      /* Asphalt / concrete / steel / wood: dual narrow-Q rubber noise bands (520..760 Hz). */
      int base_hz = 520 + (surf_drift * 220 / 255) + surf_charge * 16;
      int wob = mix_sin((tick * 43) & MIX_ANGLE_MASK) >> 11;
      int f1 = s_clamp(base_hz + wob, 490, 790);
      int f2 = s_clamp(f1 * 145 / 100, 700, 1150);
      seed = mix_noise(buf, HALF_BLOCK, seed, (drift_lvl * 10 / 10) << 11, 0);
      mix_band(&drift_res1, f1 * 2, 68 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &drift_res1);
      seed = mix_noise(buf, HALF_BLOCK, seed, (drift_lvl * 7 / 10) << 11, 0);
      mix_band(&drift_res2, f2 * 2, 130 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &drift_res2);
      /* Very subtle pitched lock underneath so rubber texture dominates. */
      drift_tone.step = hz16_step(f1 * 16);
      drift_tone.mstep = hz16_step(f1 * 24);
      drift_tone.depth = (12 * INDEX_ONE) / 100;
      int dt_goal = (drift_lvl * 42 / 1000) << 12;
      drift_tone.slope = (dt_goal - drift_tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &drift_tone, sine);
    }
  } else {
    drift_tone.level = 0;
  }

  /* 4. Wall or guard-rail scrape: gritty filtered abrasion + light metallic rasp on rails. */
  int sc_raw = surf_scrape & 255;
  int sc_rail = (surf_scrape & SCRAPE_RAIL) ? 1 : 0;
  int sc_goal = (spd > 400 && sc_raw > 0) ? (sc_raw * 5) : 0;
  scrape_lvl += (sc_goal - scrape_lvl) >> 2;
  if (scrape_lvl > 6){
    seed = mix_noise(buf, HALF_BLOCK, seed, (scrape_lvl * 9 / 10) << 11, 0);
    int sf = sc_rail ? (1550 + spd / 12) : (480 + spd / 24);
    mix_band(&scrape_band, s_clamp(sf, 380, 3200) * 2, (sc_rail ? 850 : 480) * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &scrape_band);
    if (sc_rail){
      int jitter = (int)(s_rand(&chance) & 255);
      scrape_tone.step = hz16_step((780 + jitter * 2 + spd / 18) * 16);
      scrape_tone.mstep = hz16_step((1950 + jitter * 3) * 16);
      scrape_tone.depth = (130 * INDEX_ONE) / 100;
      int st_goal = (scrape_lvl * 45 / 1000) << 12;
      scrape_tone.slope = (st_goal - scrape_tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &scrape_tone, sine);
    } else {
      scrape_tone.level = 0;
    }
  } else {
    scrape_tone.level = 0;
  }

  /* 5. One-shot passing whooshes (lamps, posts, pillars, cars, trucks). */
  for (int i = 0; i < PASSES; i++){
    struct PassWhoosh* p = &passes[i];
    if (!p->active) continue;
    int t = p->age++;
    if (t >= p->dur){
      p->active = 0;
      continue;
    }
    int half = p->dur >> 1;
    int env = t < half ? (t + 1) * 4096 / s_max(half, 1)
                       : (p->dur - t) * 4096 / s_max(p->dur - half, 1);
    int base_amp = (p->kind == PASS_TRUCK) ? 1450 : (p->kind == PASS_CAR ? 1150 : (p->kind == PASS_LAMP ? 460 : 680));
    base_amp = base_amp * s_clamp(p->speed, 1500, 9500) / 6000;
    /* Subtle left/right timbral tint (slightly darker left, slightly brighter right). */
    int tint = 1024 + p->side;
    int f_hi = (p->kind == PASS_TRUCK ? 480 : (p->kind == PASS_CAR ? 680 : 920)) * tint >> 10;
    int f_lo = f_hi >> 1;
    int f = f_hi - ((f_hi - f_lo) * t / p->dur);
    int goal = ((base_amp * env) >> 12) << 12;
    int slope = (goal - p->tone.level) / HALF_BLOCK;
    seed = mix_noise(buf, HALF_BLOCK, seed, p->tone.level, slope);
    p->tone.level += slope * HALF_BLOCK;
    mix_band(&p->band, s_clamp(f, 160, 2600) * 2, s_clamp(f * 3 / 4, 140, 1600) * 2);
    mix_pole_add(out, buf, HALF_BLOCK, &p->band);
  }
}

/* ---- Music engine (melodic voices, drums, lamp-beat sync) -------------- */

/* High-register FM brightness rolloff so sidebands stay under Nyquist. */
static int brightness(struct Sound* s, int pitch){
  int over = pitch / 256 - s->top;
  if (over <= 0) return 4096;
  if (over >= 36) return 512;
  return 4096 * 12 / (12 + over * 2);
}

/* Wavetable pointer for an instrument, or 0 for two-operator FM. */
static int* wave_for(struct Sound* s){
  if (s->wave_id == WAVE_SAW_WARM) return wave_saw_warm;
  if (s->wave_id == WAVE_PULSE_WARM) return wave_pulse_warm;
  if (s->wave_id == WAVE_BASS_FAT) return wave_bass_fat;
  if (s->wave_id == WAVE_SUB_ROUND) return wave_sub_round;
  if (s->wave_id == WAVE_NYLON) return wave_nylon;
  if (s->wave_id == WAVE_CHOIR) return wave_choir;
  if (s->wave_id == WAVE_ORGAN) return wave_organ;
  return 0;
}

/* Allocate a melodic voice and start a note. */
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

/* Trigger a synthesized drum/percussion hit (kick, snare, hat, rim/clave). */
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
  d->dur = s_clamp(time, 8, 90);
  d->loud = s_clamp(loud, 1, 255);
  d->pitch = pitch;
  d->layer = layer;
  d->tone.phase = 0;
  d->tone.mphase = 0;
  d->tone.level = 0;
  d->band.y1 = d->band.y2 = 0;
}

/* Trigger a score note in track k. */
static void play_note(struct Note* n, int k){
  int inst = n->sound;
  if (inst < 0 || inst >= INST_COUNT) return;
  if (inst >= INST_KICK && inst <= INST_RIM_CLAVE){
    strike_drum(inst, n->pitch, n->loud, n->time, k);
    return;
  }
  struct Sound* s = &sounds[inst];
  int pitch = n->pitch * 256 + ((int)n->shift - 128) * 4 + (last_lap ? 512 : 0);
  int bend = ((int)n->bend - 128) * 256;
  if (s->twin){
    strike(s, pitch - s->twin, n->loud, n->time, bend, k, n->flags);
    strike(s, pitch + s->twin, n->loud, n->time, bend, k, n->flags);
  } else {
    strike(s, pitch, n->loud, n->time, bend, k, n->flags);
  }
  /* Octave shimmer when Overdrive is open on flagged melody notes. */
  if ((n->flags & NOTE_OCTAVE_OD) && od_open > 1500){
    strike(s, pitch + 3072, (n->loud * od_open) >> 13, n->time, bend, k, n->flags);
  }
}

/* Render all active melodic music voices into out. Returns 1 if any active. */
static int render_music_voices(int* out){
  int used = 0;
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
      v->level -= MIX_MULH(v->level, s->release);
    }
    if (v->level < UNIT28 / 700 && !v->rising){
      v->sound = 0;
      continue;
    }
    int goal = MIX_MULH(v->level, v->loud);
    if (v->layer >= 0) goal = (goal >> 12) * layer_gain[v->layer];
    if (goal < NOTE_QUIET && !v->rising && (v->left <= 0 || !s->sustain || !layer_gain[v->layer])){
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
      p += (mix_sin(v->age * 88) * depth) >> 16;
      moved = 1;
    }
    v->age++;
    if (moved){
      v->tone.step = pitch_step(p);
      v->tone.mstep = s_mul16(v->tone.step, s->ratio << 8);
    }
    int target_depth = s->index1 * INDEX_ONE / 100 * v->bright >> 12;
    if (od_open > 0) target_depth += (target_depth * od_open) >> 13;
    v->tone.depth -= MIX_MULH(v->tone.depth - target_depth, s->dull);
    v->tone.slope = (goal - v->tone.level) / HALF_BLOCK;
    if (v->wave) mix_wave(out, HALF_BLOCK, &v->tone, v->wave);
    else mix_tone(out, HALF_BLOCK, &v->tone, sine);
    used = 1;
  }
  return used;
}

/* Render all active drum voices into out. Returns 1 if any active. */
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
    int lg = (d->layer >= 0 && d->layer < TRACKS) ? layer_gain[d->layer] : 4096;
    if (lg <= 0) continue;
    int k = (d->dur - t) * 256 / d->dur;
    int env = (k * k) >> 4;          /* 0..4096 crisp exponential-like decay */
    int amp = (((d->loud * lg) >> 12) * env) >> 8;

    if (d->kind == INST_KICK){
      /* Punchy analogue kick: fast drop from ~145 Hz down to ~48 Hz. */
      int drop = t < 10 ? (10 - t) * (10 - t) : 0;
      int hz16 = (46 + drop) * 16;
      d->tone.step = hz16_step(hz16);
      int goal = (amp * 380) << 5;
      d->tone.slope = (goal - d->tone.level) / HALF_BLOCK;
      mix_wave(out, HALF_BLOCK, &d->tone, wave_sub_round);
    } else if (d->kind == INST_SNARE){
      /* Warm analogue snare: 185 Hz body pop + crisp mid-high noise snap. */
      if (t < 18){
        int be = (18 - t) * 220;
        d->tone.step = hz16_step((170 + (18 - t) * 4) * 16);
        int bg = ((amp * be) >> 12) * 190 << 5;
        d->tone.slope = (bg - d->tone.level) / HALF_BLOCK;
        mix_wave(out, HALF_BLOCK, &d->tone, sine);
      }
      int ng = (amp * 280) << 5;
      seed = mix_noise(buf, HALF_BLOCK, seed, ng, 0);
      mix_band(&d->band, 1950 * 2, 1750 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &d->band);
    } else if (d->kind == INST_HAT){
      /* Crisp tight hi-hat or brushed shaker. */
      int f = d->pitch > 70 ? 4400 : 3500;
      int ng = (amp * 190) << 5;
      seed = mix_noise(buf, HALF_BLOCK, seed, ng, 0);
      mix_band(&d->band, f * 2, 1600 * 2);
      mix_pole_add(out, buf, HALF_BLOCK, &d->band);
    } else {
      /* INST_RIM_CLAVE: woody bossa clave / rimshot / tom. */
      int p = d->pitch * 256;
      d->tone.step = pitch_step(p);
      d->tone.mstep = s_mul16(d->tone.step, 512 << 8);
      d->tone.depth = (75 * INDEX_ONE) / 100;
      int goal = (amp * 240) << 5;
      d->tone.slope = (goal - d->tone.level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, &d->tone, sine);
    }
    used = 1;
  }
  return used;
}

/* Position a music track cursor at block `from`. */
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

/* Begin playing piece n immediately. */
static void begin_piece(int n){
  piece = 0;
  piece_id = 0;
  now = 0;
  clock_acc = 0;
  if (!music || n < 1 || n >= PIECES || !music->piece[n].tracks) return;
  piece = &music->piece[n];
  piece_id = n;
  int mask = wanted_layers >= 0 ? wanted_layers : piece->on;
  layer_step = 4096 / (piece->fade > 0 ? piece->fade : FADE_BLOCKS) + 1;
  for (int k = 0; k < TRACKS; k++){
    layer_goal[k] = (mask >> k) & 1 ? 4096 : 0;
    layer_gain[k] = layer_goal[k];
    if (k < piece->tracks) rewind_track(&cursor[k], &piece->track[k], 0);
  }
}

void synth_music(int n){
  if (n < 0 || n >= PIECES) n = 0;
  last_lap = 0;
  last_lap_hold = 0;
  if (piece && n != piece_id){
    /* Smoothly fade out the outgoing piece before switching (longer fade to silence). */
    after_piece = n;
    wanted_layers = -1;
    music_xfade_dir = -1;
    music_xfade_step = (n == 0) ? 52 : 146;
    return;
  }
  for (int i = 0; i < NOTES; i++) voices[i].left = 0;
  piece = 0;
  piece_id = n;
  now = 0;
  after_piece = n;
  wanted_layers = -1;
  music_xfade = 0;
  music_xfade_dir = 1;
  music_xfade_step = 128;
  wait_blocks = (music && n >= 1 && n < PIECES && music->piece[n].tracks) ? (music->piece[n].lead + 1) : 12;
}

void synth_tune(int n){
  for (int i = 0; i < NOTES; i++) voices[i].left = 0;
  piece = 0;
  last_lap = 0;
  last_lap_hold = 0;
  tune_target = n;
  tune_total = 115;                  /* 0.46 s analogue radio dial search */
  tune_left = tune_total;
  wanted_layers = -1;
  music_xfade = 4096;
  music_xfade_dir = 0;
  tune_whistle.level = 0;
  tune_static.y1 = tune_static.y2 = 0;
}

void synth_layers(int mask){
  wanted_layers = mask;
  if (!piece) return;
  for (int k = 0; k < TRACKS; k++) layer_goal[k] = (mask >> k) & 1 ? 4096 : 0;
}

static void start_effect_parts(int sound, int loud, int shift);

/* A bar of fanfare, then the piece goes on two semitones higher and faster, until another piece or 0. Asked for twice, nothing
 * happens. */
void synth_last_lap(int on){
  if (!on){
    last_lap = 0;
    last_lap_hold = 0;
    return;
  }
  if (last_lap) return;
  last_lap = 1;
  /* Release ringing chords from the old key and play a crisp 1-bar fanfare. */
  for (int i = 0; i < NOTES; i++) voices[i].left = 0;
  last_lap_hold = 335;               /* ~1.34 s 1-bar pickup before faster +2 st resume */
  start_effect_parts(-1, 245, 0);
}

void synth_radio(int reception, int tunnel, int stall){
  radio_rec = s_clamp(reception, 0, 255);
  radio_tun = s_clamp(tunnel, 0, 255);
  radio_stall = s_clamp(stall, 0, 255);
}

int synth_music_blocks(void){ return now; }

/* Advance music score with smooth +-6% lamp-beat tempo and phase alignment. */
static void conduct(void){
  /* Advance smooth music crossfade envelope before stepping score clock. */
  if (music_xfade_dir < 0){
    music_xfade = s_max(music_xfade - music_xfade_step, 0);
    if (music_xfade == 0){
      for (int i = 0; i < NOTES; i++) voices[i].left = 0;
      piece = 0;
      piece_id = after_piece;
      now = 0;
      music_xfade_dir = after_piece > 0 ? 1 : 0;
      music_xfade_step = 128;
      wait_blocks = (music && after_piece >= 1 && after_piece < PIECES && music->piece[after_piece].tracks)
                  ? (music->piece[after_piece].lead + 1) : 0;
    }
  } else if (music_xfade_dir > 0 && piece){
    music_xfade = s_min(music_xfade + music_xfade_step, 4096);
    if (music_xfade >= 4096) music_xfade_dir = 0;
  }

  if (tune_left > 0){
    if (--tune_left == 0) begin_piece(tune_target);
    return;
  }
  if (wait_blocks > 0){
    if (--wait_blocks == 0) begin_piece(after_piece);
    return;
  }
  if (last_lap_hold > 0){
    last_lap_hold--;
    return;
  }
  if (!piece) return;

  /* Lamp-beat tempo sync for night pieces (<=125 BPM). Grand Prix pieces run at
   * their own fast tempo (140..160 BPM), and last-lap mode boosts tempo by +8%. */
  int rate = last_lap ? 4424 : 4096;
  if (!last_lap && piece->bpm <= 125 && road_phase >= 0 && road_speed >= 3400 && road_speed <= 9200){
    int spd_rate = (road_speed * 4096) / 6000;
    rate = s_clamp(spd_rate, 3850, 4342);
    int bpb = (piece->bpm > 0) ? (15000 / piece->bpm) : 125;
    if (bpb < 60) bpb = 125;
    int m_phase = ((now % bpb) * 4096) / bpb;
    int err = (road_phase & 4095) - m_phase;
    if (err > 2048) err -= 4096;
    if (err < -2048) err += 4096;
    /* Gentle nudge (at most +-64/4096 = +-1.5%) so pitch/rhythm feels seamless. */
    rate += s_clamp(err >> 5, -64, 64);
    rate = s_clamp(rate, 3850, 4342);
  }

  clock_acc += rate;
  while (clock_acc >= 4096){
    clock_acc -= 4096;
    int going = 0;
    for (int k = 0; k < piece->tracks; k++){
      struct Track* t = &piece->track[k];
      struct Cursor* c = &cursor[k];
      if (layer_gain[k] < layer_goal[k]) layer_gain[k] = s_min(layer_gain[k] + layer_step, layer_goal[k]);
      else if (layer_gain[k] > layer_goal[k]) layer_gain[k] = s_max(layer_gain[k] - s_max(layer_step / 3, 1), layer_goal[k]);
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
}

/* ---- Text-driven voice synthesis & ear-readable pacenotes -------------- */

static int to_lower(int c){ return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int is_vowel(int c){
  return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}

/* Check whether ASCII word at s matches lowercase word w. */
static int match_word(const char* s, const char* w){
  while (*w){
    if (to_lower((unsigned char)*s) != *w) return 0;
    s++;
    w++;
  }
  int c = to_lower((unsigned char)*s);
  return !(c >= 'a' && c <= 'z');
}

/* Append one phonetic gesture to the active speech buffer. */
static void push_phone(int dur, int f0_m, int f0_e, int f1, int f2, int f3,
                       int voiced, int breath, int fric, int fric_hz){
  if (v_count >= PHONES_MAX) return;
  struct Phone* p = &v_phones[v_count++];
  p->dur = (unsigned short)s_clamp(dur, 4, 220);
  p->f0_mul = (unsigned short)s_clamp(f0_m, 512, 2048);
  p->f0_end = (unsigned short)s_clamp(f0_e, 512, 2048);
  p->f1 = (unsigned short)s_clamp(f1, 200, 1100);
  p->f2 = (unsigned short)s_clamp(f2, 650, 2700);
  p->f3 = (unsigned short)s_clamp(f3, 1800, 3600);
  p->voiced = (unsigned char)s_clamp(voiced, 0, 255);
  p->breath = (unsigned char)s_clamp(breath, 0, 255);
  p->fric = (unsigned char)s_clamp(fric, 0, 255);
  p->fric_hz = (unsigned char)s_clamp(fric_hz / 40, 20, 120);
}

/* Synthesize speech prosody and vowel/consonant formants directly from text. */
void synth_say(int who, char* text, int mood){
  if (!text || !text[0]) return;
  v_who = s_clamp(who, 0, WHO_COUNT - 1);
  v_is_pace = 0;
  mood = s_clamp(mood, 0, MOOD_COUNT - 1);
  v_count = 0;
  v_idx = 0;
  v_age = 0;
  v_fading = 0;
  v_glottis.level = 0;
  v_breath_lvl = 0;
  v_fric_lvl = 0;

  struct SpeakerDef* sp = &speakers[v_who];
  int rate = sp->rate;
  if (mood == MOOD_WARN) rate = rate * 88 / 100;
  else if (mood == MOOD_QUIET) rate = rate * 122 / 100;
  else if (mood == MOOD_DRY) rate = rate * 106 / 100;

  int len = 0;
  int has_q = 0;
  while (text[len] && len < SAY_MAX){
    if (text[len] == '?') has_q = 1;
    len++;
  }
  if (len == 0) return;

  /* Soft radio squelch click before radio speakers begin. */
  if (sp->on_radio) push_phone(4, 1024, 1024, 500, 1400, 2400, 0, 0, 62, 2100);

  /* Track pacenote modifiers when Lou reads the road (MOOD_PACE). */
  int pace_pitch = 1024;             /* left low (~840), crest mid (1024), right high (~1260) */
  int pace_stretch = 1024;           /* tightness by length */
  int word_idx = 0;
  int at_word_start = 1;

  for (int i = 0; i < len && v_count < PHONES_MAX - 3; i++){
    int c = to_lower((unsigned char)text[i]);
    int nxt = (i + 1 < len) ? to_lower((unsigned char)text[i + 1]) : 0;
    if (at_word_start && mood == MOOD_PACE){
      if (match_word(text + i, "left")) pace_pitch = 835;
      else if (match_word(text + i, "right")) pace_pitch = 1275;
      else if (match_word(text + i, "crest")) pace_pitch = 1040;
      else if (match_word(text + i, "one") || c == '1') pace_stretch = 1650;
      else if (match_word(text + i, "two") || c == '2') pace_stretch = 1450;
      else if (match_word(text + i, "three") || c == '3') pace_stretch = 1240;
      else if (match_word(text + i, "four") || c == '4') pace_stretch = 1040;
      else if (match_word(text + i, "five") || c == '5') pace_stretch = 860;
      else if (match_word(text + i, "six") || c == '6') pace_stretch = 700;
    }

    int rising_word = (mood == MOOD_PACE && at_word_start && match_word(text + i, "tightens"));
    if (rising_word){
      /* Rising unmistakable pitch contour for "tightens". */
      int d = (28 * rate) >> 10;
      push_phone(5, pace_pitch, pace_pitch, 450, 1750, 2600, 0, 26, 68, 3100);
      push_phone(d, pace_pitch, (pace_pitch * 138) / 100, 680, 1450, 2500, 200, sp->breath, 0, 2000);
      push_phone(d, (pace_pitch * 124) / 100, (pace_pitch * 148) / 100, 440, 1950, 2650, 175, sp->breath, 45, 3500);
      while (i + 1 < len && to_lower((unsigned char)text[i + 1]) >= 'a' &&
             to_lower((unsigned char)text[i + 1]) <= 'z') i++;
      at_word_start = 0;
      continue;
    }

    if (c == ' '){
      push_phone((14 * rate) >> 10, 1024, 1024, 480, 1300, 2400, 0, 0, 0, 2000);
      word_idx++;
      at_word_start = 1;
      continue;
    }
    if (c == ',' || c == ';'){
      push_phone((32 * rate) >> 10, 1024, 1024, 480, 1300, 2400, 0, 0, 0, 2000);
      at_word_start = 1;
      continue;
    }
    if (c == '.' || c == '!' || c == '?'){
      push_phone((36 * rate) >> 10, 1024, 1024, 480, 1300, 2400, 0, 0, 0, 2000);
      at_word_start = 1;
      continue;
    }

    /* Phrase pitch contour: unhurried natural declination + wry lift for Lou. */
    int prog = (i * 1024) / s_max(len, 1);
    int f0 = 1055 - (prog * 145 >> 10);
    if (mood == MOOD_WARM) f0 += (mix_sin(prog * 2) >> 11);
    else if (mood == MOOD_WARN) f0 += 110;
    else if (mood == MOOD_QUIET) f0 -= 45;
    else if (mood == MOOD_DRY) f0 = 995 - (prog * 125 >> 10) + ((word_idx & 1) ? 28 : -18);
    else if (mood == MOOD_PACE) f0 = pace_pitch;
    if (has_q && prog > 720) f0 += ((prog - 720) * 255) / 304;
    if (at_word_start && mood != MOOD_PACE) f0 += 48 - (word_idx & 1) * 26;

    int f0_end = f0 - 28;
    if (has_q && prog > 780) f0_end = f0 + 95;
    int v_amp = (mood == MOOD_QUIET || v_who == WHO_CLOSE) ? 132 : 200;

    /* Common English digraphs for noticeably clearer word shapes. */
    if (c == 't' && nxt == 'h'){
      int d = (13 * rate) >> 10;
      push_phone(d, f0, f0, 420, 1550, 2550, at_word_start ? 95 : 40, sp->breath + 25, 62, 2900);
      i++;
      at_word_start = 0;
      continue;
    }
    if (c == 's' && nxt == 'h'){
      int d = (15 * rate) >> 10;
      push_phone(d, f0, f0, 420, 1950, 2600, 0, 20, 78, 2550);
      i++;
      at_word_start = 0;
      continue;
    }
    if (c == 'c' && nxt == 'h'){
      push_phone(5, f0, f0, 420, 1600, 2500, 0, 0, 0, 2400);
      push_phone((12 * rate) >> 10, f0, f0, 420, 1950, 2600, 0, 25, 76, 2650);
      i++;
      at_word_start = 0;
      continue;
    }
    if (c == 'n' && nxt == 'g'){
      int d = (16 * rate) >> 10;
      push_phone(d, f0, f0 - 15, 290, 1080, 2300, v_amp * 7 / 10, sp->breath, 0, 2000);
      i++;
      at_word_start = 0;
      continue;
    }
    if (c == 'c' && nxt == 'k'){
      push_phone(6, f0, f0, 420, 1300, 2400, 0, 0, 0, 2400);
      push_phone((8 * rate) >> 10, f0, f0, 460, 1450, 2450, 0, 42, 62, 2550);
      i++;
      at_word_start = 0;
      continue;
    }

    if (is_vowel(c)){
      int f1 = 720, f2 = 1200, f3 = 2500;
      if (c == 'a'){ f1 = 740; f2 = 1180; f3 = 2500; }
      else if (c == 'e'){ f1 = 520; f2 = 1920; f3 = 2600; }
      else if (c == 'i' || c == 'y'){ f1 = 310; f2 = 2280; f3 = 2920; }
      else if (c == 'o'){ f1 = 480; f2 = 880; f3 = 2450; }
      else if (c == 'u'){ f1 = 340; f2 = 800; f3 = 2350; }
      /* Hold vowels longer so listeners reading along recognize each syllable. */
      int dur = 25;
      int glide = 0;
      int g1 = f1, g2 = f2, g3 = f3;
      if ((c == 'e' && (nxt == 'e' || nxt == 'a')) || (c == 'i' && nxt == 'e')){
        f1 = 310; f2 = 2280; f3 = 2900; dur = 34; i++;
      } else if (c == 'o' && nxt == 'o'){
        f1 = 340; f2 = 840; f3 = 2350; dur = 34; i++;
      } else if (c == 'o' && (nxt == 'a' || nxt == 'w')){
        f1 = 500; f2 = 900; g1 = 360; g2 = 820; glide = 1; dur = 34; i++;
      } else if ((c == 'o' && nxt == 'u') || (c == 'a' && nxt == 'u')){
        f1 = 700; f2 = 1160; g1 = 370; g2 = 840; glide = 1; dur = 34; i++;
      } else if ((c == 'a' && (nxt == 'i' || nxt == 'y')) || (c == 'e' && nxt == 'i')){
        f1 = 560; f2 = 1780; g1 = 330; g2 = 2220; glide = 1; dur = 34; i++;
      } else if (c == 'o' && (nxt == 'i' || nxt == 'y')){
        f1 = 500; f2 = 900; g1 = 340; g2 = 2150; glide = 1; dur = 34; i++;
      } else if (is_vowel(nxt)){
        dur = 32; i++;
      }
      dur = (((dur * rate) >> 10) * pace_stretch) >> 10;
      if (glide){
        int d1 = s_max(dur * 55 / 100, 8);
        int d2 = s_max(dur - d1, 8);
        int mid = (f0 + f0_end) >> 1;
        push_phone(d1, f0, mid, f1, f2, f3, v_amp, sp->breath, 0, 2200);
        push_phone(d2, mid, f0_end, g1, g2, g3, v_amp * 9 / 10, sp->breath, 0, 2200);
      } else {
        push_phone(dur, f0, f0_end, f1, f2, f3, v_amp, sp->breath, 0, 2200);
      }
    } else if (c == 's' || c == 'z' || c == 'f' || c == 'h' || c == 'x'){
      int d = (14 * rate) >> 10;
      int fh = (c == 's' || c == 'z') ? 3900 : (c == 'h' ? 1550 : 2850);
      int vd = (c == 'z') ? 115 : 0;
      int br = (c == 'h') ? 105 : sp->breath;
      push_phone(d, f0, f0, 420, 1550, 2550, vd, br, c == 'h' ? 32 : 76, fh);
    } else if (c == 't' || c == 'k' || c == 'p' || c == 'c'){
      /* Clear stop closure + controlled non-clipping burst at distinct place. */
      int bhz = (c == 'p') ? 1550 : (c == 't' ? 3350 : 2450);
      int bf2 = (c == 'p') ? 1050 : (c == 't' ? 1850 : 1450);
      push_phone(6, f0, f0, 420, bf2, 2400, 0, 0, 0, bhz);
      push_phone((8 * rate) >> 10, f0, f0, 450, bf2, 2550, 0, 42, 62, bhz);
    } else if (c == 'm' || c == 'n' || c == 'l' || c == 'r' || c == 'w'){
      int f1 = (c == 'm' || c == 'n') ? 290 : (c == 'w' ? 350 : 410);
      int f2 = (c == 'w') ? 760 : (c == 'r' ? 1180 : (c == 'm' ? 1050 : 1580));
      int f3 = (c == 'r') ? 1850 : 2400;
      int d = (15 * rate) >> 10;
      push_phone(d, f0, f0, f1, f2, f3, v_amp * 72 / 100, sp->breath, 0, 2000);
    } else if (c >= 'a' && c <= 'z'){
      /* Voiced consonants (b, d, g, v, j, q): brief closure + clear voiced release. */
      int bf2 = (c == 'b' || c == 'v') ? 1050 : (c == 'd' ? 1800 : 1480);
      int d = (11 * rate) >> 10;
      push_phone(4, f0 - 35, f0 - 20, 320, bf2, 2400, v_amp / 4, 0, 0, 2000);
      push_phone(d, f0 - 20, f0, 380, bf2, 2480, v_amp * 65 / 100, sp->breath + 15, c == 'v' ? 42 : 24, 2300);
    } else if (c >= '0' && c <= '9'){
      int d = (((26 * rate) >> 10) * pace_stretch) >> 10;
      push_phone(d, f0, f0_end, 440 + (c - '0') * 32, 1100 + (c - '0') * 120, 2500,
                 v_amp, sp->breath, 0, 2200);
    }
    at_word_start = 0;
  }

  /* Soft tail click off for radio voices. */
  if (sp->on_radio) push_phone(4, 1024, 1024, 500, 1400, 2400, 0, 0, 48, 1850);
}

/* Speak an unambiguous ear-readable road pacenote in Lou's voice:
 * left low, right high, tightness by length (1 longest .. 6 shortest),
 * tightens rising, opens falling, don't cut two clipped taps. */
void synth_pace(int dir, int grade, int flags){
  v_who = WHO_LOU;
  v_is_pace = 1;
  v_count = 0;
  v_idx = 0;
  v_age = 0;
  v_fading = 0;
  v_glottis.level = 0;
  v_breath_lvl = 0;
  v_fric_lvl = 0;

  grade = s_clamp(grade, 1, 6);
  int f0 = (dir < 0) ? 810 : (dir > 0 ? 1310 : 1040);
  /* Tightness by length: grade 1 = 44 blocks (176 ms), grade 6 = 14 blocks (56 ms). */
  int len_blocks = 50 - grade * 6;

  /* Radio key-on click (soft, non-clipping). */
  push_phone(3, f0, f0, 500, 1400, 2400, 0, 0, 58, 2100);

  /* Direction syllable: "left" (e/o low), "crest" (mid), "right" (ai high). */
  if (dir < 0){
    push_phone(10, f0, f0, 380, 1380, 2400, 155, 24, 0, 2000);
    push_phone(len_blocks, f0, f0 - 30, 520, 1780, 2550, 220, 34, 0, 2000);
    push_phone(7, f0, f0, 440, 1600, 2500, 0, 35, 95, 3100);
  } else if (dir > 0){
    push_phone(9, f0, f0, 420, 1180, 2350, 165, 24, 0, 2000);
    push_phone(len_blocks, f0, f0 + 40, 680, 1380, 2550, 225, 34, 0, 2000);
    push_phone(7, f0, f0, 450, 1850, 2600, 0, 35, 105, 3300);
  } else {
    push_phone(7, f0, f0, 440, 1600, 2500, 0, 40, 105, 3000);
    push_phone(len_blocks, f0, f0 + 60, 540, 1720, 2550, 215, 34, 0, 2000);
    push_phone(7, f0, f0, 440, 1600, 2500, 0, 25, 95, 3600);
  }

  /* Brief gap + grade syllable echoing the same directional pitch & tightness length. */
  push_phone(8, f0, f0, 460, 1300, 2400, 0, 0, 0, 2000);
  int g_f1 = 360 + (7 - grade) * 55;
  int g_f2 = 960 + grade * 185;
  push_phone(len_blocks, f0, f0 - 15, g_f1, g_f2, 2500, 215, 34, 0, 2000);

  if (flags & PACE_TIGHTENS){
    /* Unmistakable rising pitch sweep at end! */
    push_phone(8, f0, f0, 460, 1300, 2400, 0, 0, 0, 2000);
    push_phone(5, f0, f0, 440, 1750, 2600, 0, 35, 110, 3300);
    push_phone(24, f0, (f0 * 145) / 100, 640, 1520, 2550, 220, 36, 0, 2000);
    push_phone(20, (f0 * 130) / 100, (f0 * 155) / 100, 430, 1960, 2650, 195, 36, 55, 3600);
  } else if (flags & PACE_OPENS){
    /* Clear easing/falling sweep. */
    push_phone(8, f0, f0, 460, 1300, 2400, 0, 0, 0, 2000);
    push_phone(26, (f0 * 115) / 100, (f0 * 78) / 100, 520, 1020, 2450, 210, 36, 0, 2000);
  }
  if (flags & PACE_OVER_CREST){
    push_phone(8, f0, f0, 460, 1300, 2400, 0, 0, 0, 2000);
    push_phone(16, f0, (f0 * 120) / 100, 510, 1100, 2450, 200, 34, 0, 2000);
    push_phone(16, (f0 * 120) / 100, (f0 * 92) / 100, 490, 1700, 2550, 195, 34, 0, 2000);
  }
  if (flags & PACE_DONT_CUT){
    /* Two sharp clipped staccato warning syllables. */
    push_phone(10, f0, f0, 460, 1300, 2400, 0, 0, 0, 2000);
    push_phone(11, 1220, 1180, 480, 1020, 2450, 225, 30, 0, 2000);
    push_phone(7, 1220, 1220, 460, 1400, 2450, 0, 0, 0, 2000);
    push_phone(10, 1280, 1150, 620, 1260, 2500, 225, 30, 70, 3100);
  }
  if (flags & PACE_JUMP){
    push_phone(8, f0, f0, 460, 1300, 2400, 0, 0, 0, 2000);
    push_phone(18, f0, (f0 * 138) / 100, 620, 1250, 2500, 220, 34, 0, 2000);
  }

  push_phone(4, f0, f0, 500, 1400, 2400, 0, 0, 80, 1900);
}

/* Speak a brief character shout (< 0.36 s) for Grand Prix driver 0..11 when
 * passing us (hit=0) or when hit/spun (hit=1). Shares the formant engine so
 * idle CPU cost on core 0 is zero, and gently throttles multi-car spam. */
void synth_shout(int driver, int hit){
  static signed char map[SHOUT_COUNT] = {
    WHO_KIT, WHO_ODETTE, WHO_BRAM, WHO_INES, WHO_PIM, WHO_VEIT,
    WHO_SAL, SPEAKER_SEVEN, SPEAKER_OLE, SPEAKER_BELL, SPEAKER_REX, WHO_LOU
  };
  if (driver < 0 || driver >= SHOUT_COUNT) return;
  /* Do not step on active radio dialogue/pacenotes, and throttle pileup spam. */
  if (v_idx < v_count && v_is_pace != 2) return;
  if (shout_last_tick > 0 && tick - shout_last_tick < 110) return;
  shout_last_tick = tick;

  v_who = map[driver];
  v_is_pace = 2;                     /* brief race shout: lighter music duck */
  v_count = 0;
  v_idx = 0;
  v_age = 0;
  v_fading = 0;
  v_glottis.level = 0;
  v_breath_lvl = 0;
  v_fric_lvl = 0;

  if (!hit){
    /* Passing us / cheerful triumph shouts (12 distinct personalities). */
    if (driver == SHOUT_KIT){        /* "Ya-hoo!" bright rising cheer */
      push_phone(14,  980, 1140, 320, 2240, 2900, 210, 26, 0, 2200);
      push_phone(18, 1140, 1280, 740, 1220, 2520, 225, 28, 0, 2200);
      push_phone(6,  1280, 1280, 420, 1500, 2500, 0,  95, 28, 1600);
      push_phone(32, 1320, 1520, 350,  860, 2380, 230, 34, 0, 2200);
    } else if (driver == SHOUT_ODETTE){ /* "Ha-ha!" poised wry double laugh */
      push_phone(7,  1120, 1120, 440, 1500, 2500, 0,  95, 28, 1700);
      push_phone(18, 1180, 1020, 740, 1240, 2550, 220, 34, 0, 2200);
      push_phone(9,  1040, 1040, 460, 1400, 2500, 0,   0, 0, 2200);
      push_phone(7,  1240, 1240, 440, 1500, 2500, 0,  95, 28, 1700);
      push_phone(22, 1280, 1060, 720, 1280, 2550, 220, 36, 0, 2200);
    } else if (driver == SHOUT_BRAM){ /* "Hah!" deep gruff booming bark */
      push_phone(8,   980,  980, 420, 1400, 2400, 0, 100, 34, 1500);
      push_phone(32,  960, 1140, 740, 1140, 2450, 235, 34, 0, 2200);
      push_phone(12, 1140,  960, 720, 1120, 2450, 195, 48, 0, 2200);
    } else if (driver == SHOUT_INES){ /* "Ho!" steady low confident alto */
      push_phone(8,   980,  980, 420, 1350, 2400, 0,  90, 26, 1550);
      push_phone(40,  980, 1070, 470,  860, 2420, 230, 30, 0, 2200);
      push_phone(12, 1070,  960, 450,  840, 2400, 185, 36, 0, 2200);
    } else if (driver == SHOUT_TWINS){ /* "Ha-hee!" Pim low then Po bright high */
      push_phone(6,   960,  960, 420, 1500, 2500, 0,  90, 26, 1650);
      push_phone(18,  980, 1120, 730, 1220, 2500, 220, 26, 0, 2200);
      push_phone(6,  1200, 1200, 420, 1500, 2500, 0,   0, 0, 2200);
      push_phone(6,  1380, 1380, 420, 1750, 2600, 0,  90, 26, 1850);
      push_phone(28, 1400, 1560, 310, 2280, 2900, 230, 28, 0, 2200);
    } else if (driver == SHOUT_VEIT){ /* "Hup-ha!" brisk bouncy rally lilt */
      push_phone(6,  1060, 1060, 420, 1500, 2500, 0,  95, 28, 1600);
      push_phone(16, 1060, 1180, 520, 1080, 2450, 220, 28, 0, 2200);
      push_phone(7,  1180, 1180, 420, 1050, 2400, 0,  38, 52, 1600);
      push_phone(6,  1220, 1220, 440, 1500, 2500, 0,  90, 26, 1650);
      push_phone(24, 1240, 1390, 730, 1220, 2520, 225, 30, 0, 2200);
    } else if (driver == SHOUT_SAL){  /* "Ahoy!" dry weathered sea call */
      push_phone(14,  920,  980, 720, 1160, 2450, 200, 42, 0, 2200);
      push_phone(7,   980,  980, 420, 1450, 2450, 0, 100, 28, 1550);
      push_phone(22,  980, 1140, 490,  890, 2420, 220, 44, 0, 2200);
      push_phone(22, 1140, 1240, 330, 2160, 2850, 205, 44, 0, 2200);
    } else if (driver == SHOUT_SEVEN){ /* "Heh!" cool crisp minimal smirk */
      push_phone(7,  1060, 1060, 440, 1600, 2550, 0,  95, 32, 1750);
      push_phone(22, 1050, 1180, 520, 1900, 2600, 220, 28, 0, 2200);
      push_phone(10, 1180, 1040, 500, 1820, 2550, 165, 34, 0, 2200);
    } else if (driver == SHOUT_OLE){  /* "Ho-ho!" hearty deep ferryman laugh */
      push_phone(8,  1000, 1000, 420, 1350, 2400, 0, 100, 30, 1500);
      push_phone(22, 1020, 1140, 470,  860, 2400, 235, 36, 0, 2200);
      push_phone(8,  1080, 1080, 440, 1350, 2400, 0,   0, 0, 2200);
      push_phone(8,  1120, 1120, 420, 1350, 2400, 0, 100, 30, 1500);
      push_phone(26, 1140,  940, 460,  840, 2380, 230, 38, 0, 2200);
    } else if (driver == SHOUT_BELL){ /* "Ha-lo!" genial bright station call */
      push_phone(7,  1020, 1020, 440, 1500, 2500, 0,  90, 26, 1600);
      push_phone(18, 1020, 1140, 730, 1200, 2500, 215, 28, 0, 2200);
      push_phone(11, 1140, 1160, 410, 1580, 2450, 180, 26, 0, 2200);
      push_phone(28, 1160, 1320, 480,  890, 2450, 225, 30, 0, 2200);
    } else if (driver == SHOUT_REX){  /* "Arf-arf!" cheerful happy dog double yip */
      push_phone(14,  920, 1360, 720, 1320, 2600, 235, 48, 0, 2200);
      push_phone(8,  1360, 1180, 420, 1200, 2400, 120, 60, 58, 2800);
      push_phone(10, 1040, 1040, 460, 1300, 2400, 0,   0, 0, 2200);
      push_phone(16, 1040, 1480, 700, 1380, 2650, 240, 50, 0, 2200);
      push_phone(9,  1480, 1240, 420, 1200, 2400, 110, 62, 62, 2900);
    } else {                          /* SHOUT_LOU: "Aha!" dry warm radio chuckle */
      push_phone(12,  940, 1020, 700, 1180, 2480, 200, 34, 0, 2200);
      push_phone(7,  1060, 1060, 420, 1450, 2450, 0,  95, 28, 1550);
      push_phone(28, 1160,  960, 730, 1180, 2500, 225, 38, 0, 2200);
    }
  } else {
    /* Hit / spun shouts (brief surprised exclamations, never harsh). */
    if (driver == SHOUT_KIT){        /* "Whoa!" startled rising-falling */
      push_phone(12, 1260, 1340, 350,  780, 2380, 195, 28, 0, 2200);
      push_phone(28, 1340,  860, 520,  920, 2450, 225, 36, 0, 2200);
    } else if (driver == SHOUT_ODETTE){ /* "Hey!" crisp indignant snap */
      push_phone(7,  1340, 1340, 440, 1650, 2550, 0,  95, 30, 1750);
      push_phone(18, 1360, 1220, 540, 1860, 2600, 225, 32, 0, 2200);
      push_phone(16, 1220, 1040, 340, 2220, 2850, 200, 36, 0, 2200);
    } else if (driver == SHOUT_BRAM){ /* "Hey!" gruff heavy bark */
      push_phone(8,  1080, 1080, 420, 1450, 2450, 0, 105, 36, 1600);
      push_phone(32, 1080,  780, 540, 1760, 2500, 235, 38, 0, 2200);
    } else if (driver == SHOUT_INES){ /* "Ugh!" steady heavy grunt */
      push_phone(26,  960,  760, 620, 1100, 2400, 230, 42, 0, 2200);
      push_phone(12,  760,  720, 500,  980, 2350, 165, 58, 0, 2200);
    } else if (driver == SHOUT_TWINS){ /* "Oi-yo!" twin tumbling yelp */
      push_phone(18, 1160,  920, 500,  920, 2450, 220, 28, 0, 2200);
      push_phone(5,  1300, 1300, 440, 1450, 2500, 0,   0, 0, 2200);
      push_phone(10, 1420, 1380, 320, 2220, 2880, 205, 26, 0, 2200);
      push_phone(22, 1380, 1020, 490,  890, 2450, 225, 30, 0, 2200);
    } else if (driver == SHOUT_VEIT){ /* "Oof!" quick startled puff */
      push_phone(22, 1220,  840, 350,  840, 2380, 225, 36, 0, 2200);
      push_phone(12,  840,  840, 420, 1450, 2500, 0,  60, 72, 2850);
    } else if (driver == SHOUT_SAL){  /* "Whoa!" weathered low tumble */
      push_phone(12, 1080, 1120, 350,  760, 2350, 190, 42, 0, 2200);
      push_phone(30, 1120,  780, 490,  880, 2420, 220, 48, 0, 2200);
    } else if (driver == SHOUT_SEVEN){ /* "Tch!" clipped dry irritation */
      push_phone(5,  1120, 1120, 420, 1800, 2550, 0,  42, 68, 3300);
      push_phone(11, 1120, 1080, 440, 1950, 2650, 0,  55, 86, 2650);
      push_phone(18, 1100,  840, 560, 1320, 2480, 195, 32, 0, 2200);
    } else if (driver == SHOUT_OLE){  /* "Oy!" deep booming shout */
      push_phone(22, 1140,  960, 490,  880, 2400, 235, 36, 0, 2200);
      push_phone(20,  960,  780, 340, 2060, 2750, 210, 40, 0, 2200);
    } else if (driver == SHOUT_BELL){ /* "Oh-oh!" flustered double step down */
      push_phone(18, 1220, 1060, 480,  880, 2450, 215, 32, 0, 2200);
      push_phone(8,  1040, 1040, 460, 1300, 2400, 0,   0, 0, 2200);
      push_phone(22, 1020,  820, 470,  860, 2420, 220, 36, 0, 2200);
    } else if (driver == SHOUT_REX){  /* "Yip-ow!" comical startled dog yelp */
      push_phone(12, 1560, 1320, 320, 2260, 2900, 230, 42, 0, 2200);
      push_phone(5,  1320, 1320, 420, 1200, 2400, 0,  40, 52, 1650);
      push_phone(28, 1400,  720, 580, 1020, 2450, 235, 52, 0, 2200);
    } else {                          /* SHOUT_LOU: "Hey now!" dry deadpan */
      push_phone(7,  1120, 1120, 420, 1450, 2450, 0,  95, 28, 1600);
      push_phone(18, 1140,  980, 520, 1820, 2550, 215, 36, 0, 2200);
      push_phone(10,  980,  980, 290, 1060, 2350, 165, 30, 0, 2200);
      push_phone(24, 1020,  820, 680, 1120, 2450, 220, 38, 0, 2200);
    }
  }
}

void synth_say_stop(void){
  if (v_idx < v_count) v_fading = 6;
}

int synth_say_busy(void){
  return v_idx < v_count ? 1 : 0;
}

/* Render one 4 ms block of the active formant voice into out. Returns 1 if active. */
static int render_voice(int* out){
  if (v_idx >= v_count) return 0;
  struct SpeakerDef* sp = &speakers[v_who];
  struct Phone* p = &v_phones[v_idx];
  int fade = 256;
  if (v_fading > 0){
    fade = v_fading * 42;
    if (--v_fading == 0){
      v_idx = v_count;
      return 0;
    }
  }

  int dur = s_max((int)p->dur, 1);
  int t = v_age++;
  int f0_m = p->f0_mul + ((int)p->f0_end - (int)p->f0_mul) * t / dur;

  /* Natural voice gravel / jitter (Lou sounds old, dry, and human). */
  int r1 = (int)((s_rand(&chance) >> 20) & 4095) - 2048;
  int r2 = (int)((s_rand(&chance) >> 20) & 4095) - 2048;
  v_wobble = (v_wobble * 3 + (r1 * sp->gravel) / 256) >> 2;
  v_shake = (v_shake * 3 + (r2 * sp->gravel) / 256) >> 2;

  int hz16 = (sp->f0_hz * 16 * f0_m) >> 10;
  hz16 += (hz16 * v_wobble) / 52000;
  int voiced = (p->voiced * fade) >> 8;
  voiced = s_clamp(voiced + ((voiced * v_shake) / 10000), 0, 255);
  int breath = (p->breath * fade) >> 8;
  int fric = (p->fric * fade) >> 8;

  int src[HALF_BLOCK];
  int nbuf[HALF_BLOCK];
  /* Breath + glottal pulse source, scaled cleanly to leave headroom through 3 serial formants. */
  int b_goal = (breath * 28) << 10;
  int b_slope = (b_goal - v_breath_lvl) / HALF_BLOCK;
  seed = mix_noise(src, HALF_BLOCK, seed, v_breath_lvl, b_slope);
  v_breath_lvl += b_slope * HALF_BLOCK;

  v_glottis.step = hz16_step(hz16);
  int g_goal = (voiced * 44) << 10;
  v_glottis.slope = (g_goal - v_glottis.level) / HALF_BLOCK;
  mix_wave(src, HALF_BLOCK, &v_glottis, wave_glottis);

  /* Three serial vocal-tract formants smoothed smoothly across blocks so
   * vowels glide organically like a human throat instead of stepping crisply. */
  int f1_t = s_clamp((p->f1 * sp->tract) >> 10, 220, 1250);
  int f2_t = s_clamp((p->f2 * sp->tract) >> 10, 680, 3100);
  int f3_t = s_clamp((p->f3 * sp->tract) >> 10, 1900, 4200);
  v_f1_cur += (f1_t - v_f1_cur) >> 2;
  v_f2_cur += (f2_t - v_f2_cur) >> 2;
  v_f3_cur += (f3_t - v_f3_cur) >> 2;
  mix_tune(&v_f1, v_f1_cur * 2, 120 * 2);
  mix_tune(&v_f2, v_f2_cur * 2, 165 * 2);
  mix_tune(&v_f3, v_f3_cur * 2, 240 * 2);
  mix_pole(src, src, HALF_BLOCK, &v_f3);
  mix_pole(src, src, HALF_BLOCK, &v_f2);
  mix_pole(src, src, HALF_BLOCK, &v_f1);

  /* Bypass fricative / consonant noise (trimmed so plosives stay clear without clipping). */
  if (fric > 0 || v_fric_lvl > 0){
    int fr_goal = (fric * 24) << 10;
    int fr_slope = (fr_goal - v_fric_lvl) / HALF_BLOCK;
    seed = mix_noise(nbuf, HALF_BLOCK, seed, v_fric_lvl, fr_slope);
    v_fric_lvl += fr_slope * HALF_BLOCK;
    int fhz = s_clamp(p->fric_hz * 40, 900, 4800);
    mix_band(&v_fric, fhz * 2, 1150 * 2);
    mix_pole_add(src, nbuf, HALF_BLOCK, &v_fric);
  }

  /* Radio speakers pass through narrow-band radio shaping + warm smoothing;
   * close/open-air speakers bypass the radio band completely. */
  if (sp->on_radio){
    int rad_f = 1280 - (radio_tun * 2);
    int rad_bw = s_clamp(1550 - radio_tun * 4, 620, 1650);
    mix_band(&v_radio_bp, rad_f * 2, rad_bw * 2);
    mix_pole(src, src, HALF_BLOCK, &v_radio_bp);
    int lp = v_lp;
    for (int i = 0; i < HALF_BLOCK; i++){
      lp += ((src[i] - lp) >> 12) * 2100;
      src[i] = lp;
    }
    v_lp = lp;
  } else {
    /* Soft intimate air rolloff for WHO_CLOSE, WHO_NELL, WHO_KIT. */
    int lp = v_lp;
    for (int i = 0; i < HALF_BLOCK; i++){
      lp += ((src[i] - lp) >> 12) * 1950;
      src[i] = lp;
    }
    v_lp = lp;
  }

  /* Calibrated so speech sits around -19 LUFS with ~4 dB headroom below the limiter. */
  int gain = (sp->gain * 12) / 10;
  if (v_who == WHO_CLOSE) gain = (sp->gain * 7) / 10;
  if (v_is_pace == 2) gain = (gain * 82) / 100;
  if (sp->on_radio && radio_stall > 40 && stall_drop > 0) gain >>= 2;
  mix_add(out, src, HALF_BLOCK, gain);

  if (v_age >= dur){
    v_age = 0;
    v_idx++;
  }
  return 1;
}

/* ---- One-shot effects and blinkers ------------------------------------- */

static int tuned_effect(int sound){
  return sound == SFX_STATION_BELL || sound == SFX_BLINKER_THEIRS ||
    sound == SFX_HAZARD_THEIRS || sound == SFX_LAMP_BACK ||
    sound == SFX_FLASH_ANSWER || sound == SFX_PART_GET || sound == SFX_DUEL_WIN ||
    sound == SFX_CASSETTE_FOUND || sound == SFX_STATION_ARRIVE ||
    sound == SFX_SHUTTER || sound == SFX_CHAPEL || sound == SFX_BELL_UNDER ||
    sound == SFX_SHIP_HELLO || sound == SFX_SHIP_ANSWER ||
    sound == SFX_BUS_HORN || sound == SFX_MOPED_HORN ||
    (sound >= SFX_DRIFT_CHARGE_1 && sound <= SFX_DRIFT_CHARGE_3) ||
    (sound >= SFX_HORN_CAR && sound <= SFX_SHIP_HORN) ||
    (sound >= SFX_MENU_MOVE && sound <= SFX_MENU_BACK) ||
    (sound >= SFX_GP_COUNT && sound <= SFX_GP_POINTS_DONE);
}

/* Spawn one effect's Part list with an explicit pitch shift (256 = 1 semitone). */
static void start_effect_parts(int sound, int loud, int shift){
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
    r->band.y1 = r->band.y2 = 0;
  }
}

/* The more bulbs in hand the higher, along a scale without semitones. */
void synth_bulb(int count){
  static short scale[10] = {0, 2, 4, 7, 9, 12, 14, 16, 19, 21};
  int idx = s_clamp(count, 1, 10) - 1;
  int rapid = (bulb_last_tick > 0 && tick - bulb_last_tick < 60);
  bulb_last_tick = tick;
  /* Soften slightly on rapid 5-in-a-row bulb strings so they sparkle without tiring. */
  int loud = rapid ? 148 : 172;
  start_effect_parts(SFX_GP_BULB, loud, scale[idx] * 256);
}

/* Bulbs rise by themselves here too, for whoever does not say how many. Effects that come in volleys are thinned out. */
void synth_effect(int sound, int loud){
  if (loud <= 0 || sound <= 0 || sound >= SFX_COUNT) return;
  if (sound == SFX_GP_BULB){
    if (bulb_last_tick > 0 && tick - bulb_last_tick < 220) bulb_streak = s_min(bulb_streak + 1, 10);
    else bulb_streak = 1;
    synth_bulb(bulb_streak);
    return;
  }
  /* Prevent machine-gun spam on high-frequency UI/warning/tap cues. */
  int min_gap = 0;
  if (sound == SFX_BLINKER_THEIRS || sound == SFX_HAZARD_THEIRS) min_gap = 28;
  else if (sound == SFX_HIT_LIGHT) min_gap = 36;
  else if (sound == SFX_FLASH_ANSWER) min_gap = 48;
  if (min_gap > 0 && sfx_last_tick[sound] > 0 && tick - sfx_last_tick[sound] < min_gap) return;
  sfx_last_tick[sound] = tick;
  loud = s_clamp(loud, 1, 255);
  /* Duck rival warning ticks gently while Lou or a rival is speaking. */
  if ((sound == SFX_BLINKER_THEIRS || sound == SFX_HAZARD_THEIRS) && v_count > 0){
    loud = (loud * 140) >> 8;
  }
  int shift = 0;
  if (!tuned_effect(sound)){
    shift = (int)(s_rand(&chance) & 255) - 128;
  }
  start_effect_parts(sound, loud, shift);
}

/* Blinker tick with pitch encoding left (slightly lower) vs right (slightly higher). */
void synth_blinker(int side, int rival){
  int sfx = rival ? (side == 0 ? SFX_HAZARD_THEIRS : SFX_BLINKER_THEIRS) : SFX_BLINKER_OURS;
  int loud = rival ? 225 : 175;
  int shift = (side < 0) ? -320 : (side > 0 ? 320 : 0);
  for (struct Part* l = parts; l->sound; l++){
    if (l->sound != sfx) continue;
    struct Run* r = &runs[0];
    for (int i = 0; i < RUNS; i++){
      if (!runs[i].part){ r = &runs[i]; break; }
    }
    r->part = l;
    r->age = 0;
    r->loud = loud;
    r->shift = shift;
    r->tone.phase = 0;
    r->tone.mphase = 0;
    r->tone.level = 0;
    r->band.y1 = r->band.y2 = 0;
  }
}

/* Render all active one-shot effect parts into out. */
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
      int f = s_clamp(MIX_MULH(step, RATE / 2) * 2, 140, 11000);
      mix_band(&r->band, f, s_max(f * index / 100, 70));
      seed = mix_noise(buf, HALF_BLOCK, seed, r->tone.level, slope);
      r->tone.level += slope * HALF_BLOCK;
      mix_pole_add(out, buf, HALF_BLOCK, &r->band);
    }
  }
}

/* ---- Continuous ambient and set-piece hums ----------------------------- */

void synth_hum(int which, int near){
  if (which >= 0 && which < HUM_COUNT) hum_near[which] = s_clamp(near, 0, 255);
}

/* Helper for filtered-noise continuous hums. */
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

/* Render all 10 continuous environment and set-piece hums. */
static void render_hums(int* out){
  for (int i = 0; i < HUM_COUNT; i++){
    int goal = (hum_near[i] * hum_near[i]) >> 4;
    if (goal > hum_level[i] + 18) hum_level[i] += 18;
    else if (goal < hum_level[i] - 18) hum_level[i] -= 18;
    else hum_level[i] = goal;
    if (!hum_level[i] && !hum_t[i][0].level && !hum_t[i][1].level) continue;
    int lvl = hum_level[i];
    int drift = mix_sin((tick * 3 + i * 419) & MIX_ANGLE_MASK) >> 6;

    if (i == HUM_RAIN){
      /* Rain drumming on the roof and glass: steady shower bed plus soft roof patter drops. */
      hum_noise(out, i, 1450 + drift / 8, 1250, ((lvl * 2050) >> 12) << 8);
      if ((int)(s_rand(&chance) & 31) < 3 + (hum_near[i] >> 6)){
        struct Tone* dp = &hum_t[i][0];
        int f_hz = 320 + (int)(s_rand(&chance) & 255);
        dp->step = hz16_step(f_hz * 16);
        dp->mstep = hz16_step((f_hz * 3 / 2) * 16);
        dp->depth = (35 * INDEX_ONE) / 100;
        dp->level = ((lvl * 620) >> 12) << 4;
      }
      if (hum_t[i][0].level > 0){
        hum_t[i][0].slope = -hum_t[i][0].level / HALF_BLOCK;
        mix_tone(out, HALF_BLOCK, &hum_t[i][0], sine);
      }
    } else if (i == HUM_WIPERS){
      /* Rhythmic windscreen wipers (~1.2 s sweep). */
      int cyc = tick % 300;
      int swipe = (cyc < 35) ? (35 - cyc) * 90 : (cyc >= 150 && cyc < 185) ? (185 - cyc) * 80 : 0;
      hum_noise(out, i, 780 + (cyc < 150 ? 90 : -60), 540, ((lvl * swipe) >> 12) << 8);
    } else if (i == HUM_AVALANCHE){
      /* Massive roaring snow wall behind us. */
      hum_noise(out, i, 240 + drift / 10, 320, ((lvl * 3400) >> 12) << 8);
    } else if (i == HUM_TRAIN){
      /* Viaduct train rushing alongside us: rail clack cadence + steel rush. */
      int clack = ((tick % 52) < 6 || (tick % 52) == 12 || (tick % 52) == 13) ? 3800 : 1900;
      hum_noise(out, i, 520 + (clack > 2500 ? 180 : 0), 460, ((lvl * clack) >> 12) << 8);
    } else if (i == HUM_CRANE){
      /* Harbour container crane motor hum. */
      int swell = 2200 + (drift >> 1);
      struct Tone* t = &hum_t[i][0];
      t->step = hz16_step(62 * 16);
      t->mstep = hz16_step(124 * 16);
      t->depth = (90 * INDEX_ONE) / 100;
      t->slope = ((((lvl * swell) >> 12) * 18 << 3) - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
    } else if (i == HUM_BELLS_DEEP){
      /* Slow muffled underwater bells ringing occasionally. */
      if (lvl > 40 && (tick % 850) == 120) synth_effect(SFX_BELL_UNDERWATER, s_min(200, hum_near[i]));
    } else if (i == HUM_SIREN){
      /* Distant pursuit patrol siren rising and falling. */
      int s_mod = mix_sin((tick * 12) & MIX_ANGLE_MASK) >> 8; /* -256..256 */
      struct Tone* t = &hum_t[i][0];
      t->step = hz16_step((620 + s_mod) * 16);
      t->mstep = t->step;
      t->depth = (30 * INDEX_ONE) / 100;
      t->slope = (((lvl * 1500) >> 12) * 16 - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
    } else if (i == HUM_HELI){
      /* Helicopter rotor blade-slap overhead (~14 Hz thump). */
      int slap = mix_sin((tick * 115) & MIX_ANGLE_MASK) > 0 ? 3400 : 1100;
      hum_noise(out, i, 165, 160, ((lvl * slap) >> 12) << 8);
    } else if (i == HUM_GULLS){
      /* Coastal wind & sea air + occasional gull call. */
      hum_noise(out, i, 440 + drift / 10, 420, ((lvl * 1100) >> 12) << 8);
      if (lvl > 60 && (tick % 1100) == 310) synth_effect(SFX_GULL, s_min(170, hum_near[i]));
    } else if (i == HUM_COOLING){
      /* HUM_COOLING: delicate irregular metallic pings of hot exhaust cooling down. */
      if (lvl > 20 && eng_cool_tick <= 0 && (s_rand(&chance) & 511) == 0){
        int f = 2900 + (int)(s_rand(&chance) & 1023);
        eng_cool_t.step = hz16_step(f * 16);
        eng_cool_t.mstep = hz16_step((f * 23 / 10) * 16);
        eng_cool_t.depth = (110 * INDEX_ONE) / 100;
        eng_cool_t.level = ((24 + (hum_near[i] >> 4)) << 12);
        eng_cool_tick = 2;
      }
      if (eng_cool_tick > 0){
        eng_cool_tick--;
        eng_cool_t.slope = -eng_cool_t.level / HALF_BLOCK;
        mix_tone(out, HALF_BLOCK, &eng_cool_t, sine);
      }
    } else if (i == HUM_MOPED){
      /* Kit's small 2-stroke moped engine: pitch rises smoothly with near (1..255). */
      int f_hz = 54 + (hum_near[i] * 125) / 255;
      struct Tone* t = &hum_t[i][0];
      t->step = hz16_step(f_hz * 16);
      t->mstep = hz16_step(f_hz * 32);
      t->depth = (135 * INDEX_ONE) / 100;
      int g = (s_min(lvl, 2800) * 1650) >> 12;
      t->slope = ((g << 5) - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
      hum_noise(out, i, 380 + f_hz * 3, 280, ((s_min(lvl, 2800) * 420) >> 12) << 8);
    } else if (i == HUM_CLOCKWORK){
      /* Lighthouse: faint, warm deep Fresnel beam tone at low levels (1..110),
       * joined by resonant clockwork escapement ticks when close (> 110). */
      struct Tone* t = &hum_t[i][0];
      int slow = mix_sin((tick * 11) & MIX_ANGLE_MASK) >> 13;
      t->step = hz16_step((76 + slow) * 16);
      t->mstep = hz16_step(114 * 16);
      t->depth = (40 * INDEX_ONE) / 100;
      int g = (lvl * 980) >> 12;
      t->slope = ((g << 4) - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
      if (hum_near[i] > 110){
        int beat_c = tick % 90;
        if (beat_c == 0 || beat_c == 45){
          struct Tone* ck = &hum_t[i][1];
          ck->step = hz16_step((beat_c == 0 ? 1180 : 940) * 16);
          ck->mstep = hz16_step((beat_c == 0 ? 2950 : 2350) * 16);
          ck->depth = (110 * INDEX_ONE) / 100;
          ck->level = (((lvl - 1400) * 1350) >> 12) << 5;
        }
      }
      if (hum_t[i][1].level > 0){
        hum_t[i][1].slope = -hum_t[i][1].level / HALF_BLOCK;
        mix_tone(out, HALF_BLOCK, &hum_t[i][1], sine);
      }
    } else if (i == HUM_WALL_RADIO){
      /* Muffled hut record heard through a wall, ~164 ms behind live radio music. */
      int g = (lvl * 2800) >> 12;
      int lp = wall_lp;
      int pos = wall_pos;
      for (int k = 0; k < HALF_BLOCK; k++){
        int s = (int)wall_ring[(pos + k) & (WALL_DELAY - 1)] << 10;
        lp += ((s - lp) >> 12) * 340;
        out[k] += (lp >> 12) * g;
      }
      wall_lp = lp;
    } else if (i == HUM_BIRDS){
      /* Sunlit morning songbirds: gentle curved-pitch chirps & two-note warbles. */
      if (bird_left > 0){
        bird_left--;
        bird_hz = s_clamp(bird_hz + bird_slide, 1650, 3900);
        int vib = (mix_sin((tick * 190) & MIX_ANGLE_MASK) >> 10);
        struct Tone* t = &hum_t[i][0];
        t->step = hz16_step((bird_hz + vib) * 16);
        t->mstep = hz16_step(bird_hz * 32);
        t->depth = (24 * INDEX_ONE) / 100;
        int env = bird_left < 5 ? bird_left * 800 : 3800;
        int g = (((lvl * 780) >> 12) * env) >> 12;
        t->slope = ((g << 4) - t->level) / HALF_BLOCK;
        mix_tone(out, HALF_BLOCK, t, sine);
      } else {
        hum_t[i][0].level = 0;
        if (bird_cd > 0) bird_cd--;
        else {
          unsigned r = s_rand(&chance);
          bird_hz = 2150 + (int)(r & 1023);
          bird_slide = ((int)((r >> 10) & 63) - 30) * 2;
          bird_left = 10 + (int)((r >> 16) & 15);
          bird_cd = ((r >> 20) & 3) == 0 ? 14 : (90 + (int)((r >> 22) & 255));
        }
      }
    } else if (i == HUM_CICADAS){
      /* Warm sunlit summer cicada chorus: dual-rate shimmering high bandpass wave. */
      int swell = 2600 + (mix_sin((tick * 17) & MIX_ANGLE_MASK) >> 5);
      int pulse = 3100 + (mix_sin((tick * 145) & MIX_ANGLE_MASK) >> 5);
      int amp = (((lvl * 420) >> 12) * swell >> 12) * pulse >> 12;
      hum_noise(out, i, 3750, 1250, amp << 8);
    } else if (i == HUM_WIND_DAY){
      /* Light warm daytime breeze through grass and pines (brighter & softer than night). */
      int gust = 2500 + (mix_sin((tick * 9) & MIX_ANGLE_MASK) >> 5);
      int fc = 560 + (gust >> 4);
      int amp = (((lvl * 520) >> 12) * gust) >> 12;
      hum_noise(out, i, fc, 480, amp << 8);
    } else if (i == HUM_TRACTOR){
      /* Distant lazy 2-cylinder farm tractor chugging steadily across a valley field. */
      int chug = 2100 + (mix_sin((tick * 148) & MIX_ANGLE_MASK) >> 4);
      int chug2 = 2400 + (mix_sin((tick * 296 + 800) & MIX_ANGLE_MASK) >> 5);
      int env = (chug * chug2) >> 12;
      struct Tone* t = &hum_t[i][0];
      t->step = hz16_step(68 * 16);
      t->mstep = hz16_step(136 * 16);
      t->depth = (95 * INDEX_ONE) / 100;
      int g = (((lvl * 1050) >> 12) * env) >> 12;
      t->slope = ((g << 4) - t->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t, sine);
      hum_noise(out, i, 230, 180, (((lvl * 340) >> 12) * env >> 12) << 8);
    } else if (i == HUM_CHILDREN){
      /* Far-off sunlit village/playground voices and soft playful bursts. */
      if (child_left > 0){
        child_left--;
        int inflect = (mix_sin((tick * 85) & MIX_ANGLE_MASK) >> 11);
        struct Tone* t = &hum_t[i][0];
        t->step = hz16_step((child_hz + inflect) * 16);
        t->mstep = hz16_step((child_hz * 2 + 120) * 16);
        t->depth = (52 * INDEX_ONE) / 100;
        int env = child_left < 8 ? child_left * 480 : 3400;
        int g = (((lvl * 620) >> 12) * env) >> 12;
        t->slope = ((g << 4) - t->level) / HALF_BLOCK;
        mix_tone(out, HALF_BLOCK, t, sine);
        hum_noise(out, i, 1250, 620, (((lvl * 190) >> 12) * env >> 12) << 8);
      } else {
        hum_t[i][0].level = 0;
        if (child_cd > 0) child_cd--;
        else {
          unsigned r = s_rand(&chance);
          child_hz = 520 + (int)(r & 255);
          child_left = 18 + (int)((r >> 8) & 31);
          child_cd = ((r >> 14) & 3) == 0 ? 18 : (120 + (int)((r >> 16) & 383));
        }
      }
    } else if (i == HUM_CROWD){
      /* Stands of forty years ago: warm distant crowd roar with analogue tape wow & flutter,
       * brightening into a rising vocal cheer swell as level (cheer) climbs. */
      int wow = (mix_sin((tick * 11) & MIX_ANGLE_MASK) >> 10)
              + (mix_sin((tick * 67 + 500) & MIX_ANGLE_MASK) >> 12);
      int swell = 2950 + (mix_sin((tick * 7 + 1200) & MIX_ANGLE_MASK) >> 5);
      int fc = s_clamp(520 + ((lvl * 320) >> 12) + wow * 2, 380, 1050);
      int bw = 480 + ((lvl * 320) >> 12);
      int amp = (((lvl * 2650) >> 12) * swell) >> 12;
      hum_noise(out, i, fc, bw, amp << 8);
      /* Upper cheer formant band (1050..1650 Hz) that blossoms as cheer rises. */
      int hi_buf[HALF_BLOCK];
      int hi_amp = (((lvl * lvl) >> 12) * 2600 >> 12) * swell >> 12;
      if (hi_amp > 4){
        seed = mix_noise(hi_buf, HALF_BLOCK, seed, hi_amp << 8, 0);
        int hfc = s_clamp(1120 + ((lvl * 480) >> 12) + wow * 3, 900, 1850);
        mix_band(&crowd_hi, hfc * 2, 720 * 2);
        mix_pole_add(out, hi_buf, HALF_BLOCK, &crowd_hi);
      }
    } else if (i == HUM_GP_GHOST){
      /* GP ghost lamp: airy, luminous shimmer halo while the car is pure light. */
      int shimmer = 2900 + (mix_sin((tick * 41) & MIX_ANGLE_MASK) >> 5);
      struct Tone* t0 = &hum_t[i][0];
      struct Tone* t1 = &hum_t[i][1];
      int vib = mix_sin((tick * 29) & MIX_ANGLE_MASK) >> 10;
      t0->step = hz16_step((528 + vib) * 16);
      t0->mstep = hz16_step((1056 + vib * 2) * 16);
      t0->depth = (18 * INDEX_ONE) / 100;
      int g0 = (((lvl * 780) >> 12) * shimmer >> 12) << 8;
      t0->slope = (g0 - t0->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t0, sine);
      t1->step = hz16_step((792 - vib) * 16);
      t1->mstep = t1->step;
      t1->depth = (12 * INDEX_ONE) / 100;
      int g1 = (((lvl * 520) >> 12) * shimmer >> 12) << 8;
      t1->slope = (g1 - t1->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t1, sine);
    } else if (i == HUM_GP_BUS){
      /* GP night bus: deep unstoppable 6-cylinder diesel roar + turbo exhaust rush. */
      int rev = 54 + ((lvl * 28) >> 12) + (mix_sin((tick * 17) & MIX_ANGLE_MASK) >> 12);
      struct Tone* t1 = &hum_t[i][1];
      t1->step = hz16_step(rev * 16);
      t1->mstep = hz16_step((rev * 2) * 16);
      t1->depth = (125 * INDEX_ONE) / 100;
      int g1 = ((lvl * 1250) >> 12) << 8;
      t1->slope = (g1 - t1->level) / HALF_BLOCK;
      mix_tone(out, HALF_BLOCK, t1, sine);
      hum_noise(out, i, 240 + rev * 2, 240, ((lvl * 2600) >> 12) << 8);
    }
  }
}

/* ---- Acoustic room selection ------------------------------------------- */

void synth_room(int kind){
  if (kind < 0 || kind >= ROOM_COUNT || kind == room_kind) return;
  /* Hold ROOM_UNDERWATER briefly (~180 ms) so rapid Tide splash toggling
   * between ROOM_OPEN and ROOM_UNDERWATER never flutters delay taps. */
  if (room_kind == ROOM_UNDERWATER && kind == ROOM_OPEN && room_hold > 0) return;
  if (kind == ROOM_UNDERWATER) room_hold = 45;
  struct RoomKind* k = &rooms[kind];
  int same = room_kind >= 0 && k->delay[0] == rooms[room_kind].delay[0];
  room_kind = kind;
  room.gain = k->gain;
  room.damp = k->damp;
  if (!same){
    for (int i = 0; i < 4; i++) room.delay[i] = k->delay[i];
  }
  if (kind == ROOM_SILENT){
    for (int i = 0; i < 4; i++){
      room.low[i] = 0;
      for (int j = 0; j < ROOM_LINE; j++) room.line[i][j] = 0;
    }
    room_wet = 0;
  }
}

/* ---- Radio static, tuning sweep, tunnel thinning, and stall tear ------- */

static void apply_radio_and_tune(int* m_buf, int* has_music){
  int nbuf[HALF_BLOCK];

  /* Active analogue dial search (0.46 s): gentle static + tuning whistle. */
  if (tune_left > 0){
    int prog = tune_total - tune_left;
    int s_amp = 290;
    if (prog < 12) s_amp = prog * 24;
    else if (tune_left < 14) s_amp = tune_left * 20;
    seed = mix_noise(nbuf, HALF_BLOCK, seed, s_amp << 12, 0);
    int sf = 1550 + (mix_sin((prog * 64) & MIX_ANGLE_MASK) >> 7);
    mix_band(&tune_static, s_clamp(sf, 700, 3200) * 2, 1600 * 2);
    mix_pole_add(m_buf, nbuf, HALF_BLOCK, &tune_static);

    /* Brief heterodyne tuner whistle + scrap of another station in the middle. */
    if (prog > 24 && prog < 90){
      int wh_hz = 1900 - s_abs(prog - 55) * 28;
      tune_whistle.step = hz16_step(wh_hz * 16);
      tune_whistle.mstep = hz16_step((wh_hz >> 1) * 16);
      tune_whistle.depth = (35 * INDEX_ONE) / 100;
      int wg = (prog > 42 && prog < 68) ? (195 << 12) : (85 << 12);
      tune_whistle.slope = (wg - tune_whistle.level) / HALF_BLOCK;
      mix_tone(m_buf, HALF_BLOCK, &tune_whistle, sine);
    } else {
      tune_whistle.level = 0;
    }
    *has_music = 1;
    return;
  }

  /* Stall tearing when standing still too long outside a station. */
  if (radio_stall > 16){
    if (stall_drop > 0){
      stall_drop--;
    } else if ((int)(s_rand(&chance) & 255) < (radio_stall >> 2)){
      stall_drop = 6 + (int)(s_rand(&chance) & 31);
    }
    if (stall_drop > 0 && *has_music){
      /* Drop music sharply and replace with torn static crackle. */
      for (int i = 0; i < HALF_BLOCK; i++) m_buf[i] >>= 3;
      seed = mix_noise(nbuf, HALF_BLOCK, seed, (radio_stall * 2) << 12, 0);
      mix_band(&tune_static, 1650 * 2, 1800 * 2);
      mix_pole_add(m_buf, nbuf, HALF_BLOCK, &tune_static);
    }
  } else {
    stall_drop = 0;
  }

  /* Reception hiss when weak or inside a tunnel. */
  int hiss = (255 - radio_rec) + (radio_tun >> 1);
  if (hiss > 14){
    seed = mix_noise(nbuf, HALF_BLOCK, seed, (hiss * 3 / 2) << 12, 0);
    mix_band(&tune_static, 1900 * 2, 1900 * 2);
    mix_pole_add(m_buf, nbuf, HALF_BLOCK, &tune_static);
    *has_music = 1;
  }

  /* Tunnel thinning: narrows music into thin mid-band radio when inside tunnels. */
  if (*has_music && radio_tun > 12){
    int thin[HALF_BLOCK];
    int bw = s_clamp(2400 - radio_tun * 6, 750, 2400);
    mix_band(&radio_band, 1250 * 2, bw * 2);
    mix_pole(thin, m_buf, HALF_BLOCK, &radio_band);
    int mix_t = (radio_tun * 3600) >> 8;  /* 0..3600 Q12 */
    int dry_t = 4096 - mix_t;
    for (int i = 0; i < HALF_BLOCK; i++){
      m_buf[i] = ((m_buf[i] >> 12) * dry_t) + ((thin[i] >> 12) * mix_t);
    }
  }
}

/* ---- Master 4 ms block synthesis --------------------------------------- */

void synth_block(short* pcm){
  int full[BLOCK];
  int half[HALF_BLOCK];
  int send[HALF_BLOCK];
  int m_buf[HALF_BLOCK];
  int car_buf[HALF_BLOCK];
  int v_buf[HALF_BLOCK];
  int part[BLOCK];
  tick++;
  if (room_hold > 0) room_hold--;

  /* Smooth overdrive filter opening when LAYER_OVERDRIVE or ENG_OVERDRIVE runs. */
  int od_tgt = ((eng_flags & ENG_OVERDRIVE) || layer_goal[4] > 0) ? 4096 : 0;
  if (od_open < od_tgt) od_open = s_min(od_open + 36, od_tgt);
  else if (od_open > od_tgt) od_open = s_max(od_open - 24, od_tgt);

  conduct();

  mix_clear(half, HALF_BLOCK);
  mix_clear(send, HALF_BLOCK);
  mix_clear(m_buf, HALF_BLOCK);
  mix_clear(car_buf, HALF_BLOCK);
  mix_clear(v_buf, HALF_BLOCK);

  /* 1. Voice synthesis (ducks radio music smoothly while speaking; GP shouts duck gently). */
  int speaking = render_voice(v_buf);
  int duck_tgt = speaking ? (v_is_pace == 2 ? 3100 : (v_is_pace ? 1750 : 1850)) : 4096;
  v_duck += duck_tgt < v_duck ? -s_min(v_duck - duck_tgt, 110) : s_min(duck_tgt - v_duck, 36);

  /* 2. Layered music + drums + overdrive filter + radio shaping. */
  int has_music = render_music_voices(m_buf);
  if (render_drums(m_buf)) has_music = 1;
  if (has_music){
    /* Warm analogue filter that opens brightly during overdrive. */
    int alpha = 2150 + ((od_open * 1750) >> 12); /* 2150 -> 3900 */
    int lp = music_lp;
    for (int i = 0; i < HALF_BLOCK; i++){
      lp += ((m_buf[i] - lp) >> 12) * alpha;
      m_buf[i] = lp;
    }
    music_lp = lp;
  }
  apply_radio_and_tune(m_buf, &has_music);
  /* Feed circular wall-radio delay line so HUM_WALL_RADIO hears the live piece
   * ~164 ms behind, muffled through the hut wall. */
  for (int i = 0; i < HALF_BLOCK; i++){
    int v = has_music ? (m_buf[i] >> 10) : 0;
    wall_ring[wall_pos] = (short)s_clamp(v, -32000, 32000);
    wall_pos = (wall_pos + 1) & (WALL_DELAY - 1);
  }
  if (has_music){
    int mg = (((music_gain * v_duck) >> 12) * music_xfade) >> 12;
    mix_add(half, m_buf, HALF_BLOCK, mg);
    int msend = (mg * rooms[room_kind].music_send) >> 12;
    if (msend > 0) mix_add(send, m_buf, HALF_BLOCK, msend);
  }

  /* 3. Engine, nearby vehicles, road/wind/drift, effects, and hums. */
  render_engine(car_buf);
  render_others(car_buf);
  render_road(car_buf);
  render_effects(car_buf);
  render_hums(car_buf);
  int car_duck = 4096 - ((4096 - v_duck) >> 2);
  int cg = (effect_gain * car_duck) >> 12;
  mix_add(half, car_buf, HALF_BLOCK, cg);
  int csend = (cg * rooms[room_kind].car_send) >> 12;
  if (csend > 0) mix_add(send, car_buf, HALF_BLOCK, csend);

  /* 4. Voice bus seated warmly inside the cabin (pacenotes slightly crisper). */
  if (speaking){
    int vg = (effect_gain * (v_is_pace ? 3750 : 3050)) >> 12;
    mix_add(half, v_buf, HALF_BLOCK, vg);
    if (!speakers[v_who].on_radio){
      mix_add(send, v_buf, HALF_BLOCK, (vg * 500) >> 12);
    }
  }

  /* 5. Acoustic room reverberation (tunnels, streets, halls, garages, pipes). */
  int wet_goal = rooms[room_kind].wet;
  room_wet += wet_goal < room_wet ? -s_min(room_wet - wet_goal, 40) : s_min(wet_goal - room_wet, 32);
  if (room_wet > 16){
    mix_clear(part, HALF_BLOCK);
    mix_room(part, send, HALF_BLOCK, &room);
    mix_add(half, part, HALF_BLOCK, room_wet);
  }

  /* 6. Upsample half-rate mix to 25 kHz and protect peak ceiling (< -1 dBFS). */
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
    press = s_min(press + 5, 4096);
  } else {
    mix_out(pcm, full, BLOCK);
  }
}
