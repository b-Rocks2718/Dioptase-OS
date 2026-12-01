/*
 * An original D-minor score for Night Post. A distant bell carries the tune,
 * with soft organ bass, feedback echo and a short pulse for the rail joints.
 * This single-threaded user process owns only the PCM submitted via CRT calls.
 * The device contract is in docs/syscalls.md (Audio) and docs/mem_map.md
 * (the audio ring and control registers). Samples are 25 kHz signed mono PCM.
 */

#include "sound.h"
#include "../crt/sys.h"

#define CONTROL_SAMPLES 64
#define PCM_SAMPLES 256
#define PCM_REFILL_BYTES 4096
#define PCM_SCENE_BYTES 10240
#define PCM_MAX_BATCHES 8
#define PCM_SCENE_BATCHES 20
#define PCM_SAMPLE_BYTES 2
#define ECHO_SAMPLES 4096
#define WAVE_SAMPLES 64
#define WAVE_PHASE_SHIFT 26
#define WAVE_GAINS 16
#define BEAT_BLOCKS 128
#define BAR_BEATS 8
#define SCORE_BARS 8
#define SCORE_BEATS 64
#define SCORE_THEMES 3
#define WHEEL_STEPS_LOCAL 84
#define WHEEL_STEPS_EXPRESS 64
#define WHEEL_RAMP 15

/* 32-bit oscillator increments, calculated as frequency * 2^32 / 25000. */
#define NOTE_A1   9448928u
#define NOTE_BB1 10010791u
#define NOTE_D2  12612806u
#define NOTE_F2  14999238u
#define NOTE_G2  16836076u
#define NOTE_B2  21212126u
#define NOTE_D4  50451223u
#define NOTE_E4  56629583u
#define NOTE_F4  59996953u
#define NOTE_G4  67344303u
#define NOTE_A4  75591424u
#define NOTE_BB4 80086324u
#define NOTE_C5  89893860u
#define NOTE_D5 100902446u
#define NOTE_E5 113259166u
#define NOTE_F5 119993907u
#define NOTE_G5 134688606u
#define NOTE_A5 151182849u
#define NOTE_D6 201804892u

/* Fundamental, second and third harmonics, and a little inverted fifth harmonic. */
static const int wave[WAVE_SAMPLES] = {
      0,   31,   61,   92,  121,  150,  176,  198,
    215,  227,  232,  232,  228,  221,  212,  203,
    195,  189,  184,  181,  177,  173,  166,  156,
    143,  127,  109,   90,   70,   52,   34,   16,
      0,  -16,  -34,  -52,  -70,  -90, -109, -127,
   -143, -156, -166, -173, -177, -181, -184, -189,
   -195, -203, -212, -221, -228, -232, -232, -227,
   -215, -198, -176, -150, -121,  -92,  -61,  -31
};

/* Each row is one bar of eighth notes. Zero lets the last note decay. */
static const unsigned melody[SCORE_THEMES][SCORE_BEATS] = {{
  NOTE_D5, 0,       0,       NOTE_A4, NOTE_F4, 0,       NOTE_E4, 0,
  NOTE_F4, 0,       NOTE_A4, 0,       NOTE_C5, 0,       0,       0,
  NOTE_BB4, 0,      NOTE_G4, NOTE_A4, NOTE_D5, 0,       NOTE_F5, 0,
  NOTE_E5, 0,       0,       NOTE_C5, NOTE_A4, 0,       0,       0,
  NOTE_D5, 0,       NOTE_F5, 0,       NOTE_A5, 0,       NOTE_G5, 0,
  NOTE_F5, 0,       0,       NOTE_E5, NOTE_C5, 0,       NOTE_A4, 0,
  NOTE_BB4, 0,      NOTE_D5, NOTE_C5, NOTE_F4, 0,       0,       NOTE_G4,
  NOTE_E4, 0,       NOTE_A4, 0,       NOTE_D4, 0,       0,       0
}, {
  NOTE_G4, 0,       0,       NOTE_D5, NOTE_A4, 0,       NOTE_BB4, 0,
  NOTE_F4, NOTE_A4, 0,       0,       NOTE_C5, 0,       NOTE_E5, 0,
  NOTE_D5, 0,       NOTE_F5, 0,       NOTE_C5, 0,       NOTE_G4, 0,
  NOTE_BB4, 0,      0,       NOTE_A4, NOTE_G4, 0,       0,        0,
  NOTE_D5, 0,       NOTE_G5, 0,       NOTE_A5, 0,       NOTE_F5,  0,
  NOTE_E5, 0,       NOTE_A4, 0,       NOTE_C5, 0,       0,        0,
  NOTE_BB4, 0,      NOTE_F4, NOTE_G4, NOTE_D5, 0,       NOTE_C5,  0,
  NOTE_A4, 0,       0,       NOTE_F4, NOTE_E4, 0,       0,        0
}, {
  NOTE_F4, 0,       NOTE_C5, 0,       NOTE_A4, 0,       NOTE_D5, 0,
  NOTE_G4, 0,       NOTE_BB4, 0,      NOTE_F5, 0,       NOTE_D5, 0,
  NOTE_E5, 0,       0,       NOTE_G5, NOTE_C5, 0,       NOTE_A4, 0,
  NOTE_D5, NOTE_F5, 0,       NOTE_A5, NOTE_G5, 0,       0,       0,
  NOTE_A4, 0,       NOTE_C5, 0,       NOTE_F5, 0,       NOTE_D5, 0,
  NOTE_G5, 0,       NOTE_D5, 0,       NOTE_BB4, 0,      NOTE_A4, 0,
  NOTE_G4, 0,       NOTE_E4, 0,       NOTE_A4, 0,       NOTE_D5, 0,
  NOTE_F5, 0,       NOTE_E5, NOTE_C5, NOTE_F4, 0,       0,       0
}};

/* Organ pedal tone for each bar, from D minor through its dominant. */
static const unsigned bass[SCORE_THEMES][SCORE_BARS] = {
  {NOTE_D2, NOTE_BB1, NOTE_G2, NOTE_A1, NOTE_D2, NOTE_F2, NOTE_BB1, NOTE_A1},
  {NOTE_G2, NOTE_F2, NOTE_D2, NOTE_BB1, NOTE_G2, NOTE_A1, NOTE_BB1, NOTE_A1},
  {NOTE_F2, NOTE_BB1, NOTE_A1, NOTE_D2, NOTE_F2, NOTE_G2, NOTE_A1, NOTE_F2}
};

/* One cue segment has a fixed pitch, duration and unfiltered grit level. */
struct CuePart {
  unsigned pitch;
  int blocks;
  int gain;
  int grain;
};

/* Separate the switch clack, station bell, handoff, impact and completion. */
static const struct CuePart cues[7][7] = {
  {{NOTE_B2, 5, 12, 6000}, {NOTE_D2, 9, 7, 2300}},
  {{NOTE_A5, 16, 14, 0}, {0, 8, 0, 0}, {NOTE_E5, 26, 11, 0}},
  {{NOTE_D4, 39, 8, 900}, {NOTE_F4, 32, 5, 1100}},
  {{NOTE_G5, 23, 12, 0}, {NOTE_A5, 22, 13, 0}, {NOTE_D6, 53, 14, 0}},
  {{NOTE_B2, 19, 15, 10000}, {NOTE_F2, 31, 14, 7700},
   {NOTE_D2, 93, 12, 3300}},
  {{NOTE_A5, 12, 11, 1700}, {NOTE_F5, 17, 10, 1600}, {NOTE_D5, 34, 8, 1100}},
  {{NOTE_D4, 28, 10, 0}, {NOTE_A4, 28, 11, 0}, {NOTE_D5, 29, 12, 0},
   {NOTE_F5, 33, 12, 0}, {NOTE_A5, 46, 13, 0}, {NOTE_D6, 105, 14, 0}}
};

/* All state belongs to the main loop. The echo stores only the melody. */
static int device_owned;
static int waves_ready;
static int shaped[WAVE_GAINS][WAVE_SAMPLES];
static int echo[ECHO_SAMPLES];
static unsigned echo_position;
static short pcm[PCM_SAMPLES];
static int pcm_sent;
static unsigned lead_phase;
static unsigned lead_pitch;
static unsigned bass_phase;
static int lead_age;
static unsigned beat;
static int beat_block;
static unsigned noise_state;
static int noise_memory;
static int active_cue;
static const struct CuePart* cue_part;
static int cue_remaining;
static unsigned cue_phase;
static int theme;
static int next_theme;
static int wheel_pace;
static int wheel_level;
static int wheel_step;

/* Pre-shape all envelope levels so the sample loop uses no multiplication. */
static void prepare_waves(void) {
  for (int gain = 0; gain < WAVE_GAINS; gain++) {
    for (int index = 0; index < WAVE_SAMPLES; index++) {
      shaped[gain][index] = wave[index] * gain;
    }
  }
  waves_ready = 1;
}

/* Ramp the bell in over a few milliseconds and let its body fall away. */
static int lead_gain(int age) {
  if (age < 4) return age * 3;
  if (age < 24) return 12;
  if (age < 216) return 12 - ((age - 24) >> 4);
  return 0;
}

/* Advance the score at a fixed sample cadence independent of the VGA rate. */
static void advance_score(void) {
  if (++lead_age > 216) lead_age = 216;
  if (++beat_block != BEAT_BLOCKS) return;
  beat_block = 0;
  if (++beat == SCORE_BEATS) beat = 0;
  if (beat % BAR_BEATS == 0) theme = next_theme;
  if (melody[theme][beat] != 0) {
    lead_pitch = melody[theme][beat];
    lead_phase = 0;
    lead_age = 0;
  }
}

/* Fade the wheels in over control intervals and accent each axle joint. */
static int wheel_grit(void) {
  if (wheel_pace && wheel_level < WHEEL_RAMP) ++wheel_level;
  if (!wheel_pace && wheel_level > 0) --wheel_level;
  if (!wheel_level) return 0;
  int steps = wheel_pace == 2 ? WHEEL_STEPS_EXPRESS : WHEEL_STEPS_LOCAL;
  if (++wheel_step >= steps) wheel_step = 0;
  int phase = wheel_step % (steps / 2);
  int accent = phase < 9 ? 9 - phase : 0;
  return wheel_level * (16 + accent * 12);
}

/* Advance to the next cue part, with a zero-length part marking its end. */
static void advance_cue(void) {
  if (cue_remaining == 0 || --cue_remaining != 0) return;
  cue_part++;
  cue_remaining = cue_part->blocks;
  cue_phase = 0;
  if (cue_remaining == 0) active_cue = -1;
}

/* Render one control interval using fixed amplitude tables and unsigned DDS. */
static void mix_interval(short* output) {
  const int* lead_wave = shaped[lead_gain(lead_age)];
  int bass_gain = 4;
  if (beat_block < 48) bass_gain += (48 - beat_block) >> 4;
  const int* bass_wave = shaped[bass_gain];
  unsigned bass_pitch = bass[theme][beat / BAR_BEATS];
  unsigned chime_pitch = 0;
  int chime_gain = 0;
  int grain = wheel_grit();
  if (beat_block < 9) {
    grain += (9 - beat_block) << ((beat & 1) ? 5 : 7);
  }
  if (cue_remaining > 0) {
    int age = cue_part->blocks - cue_remaining;
    chime_pitch = cue_part->pitch;
    chime_gain = cue_part->gain;
    int cue_grain = cue_part->grain;
    if (age < 2) chime_gain = (chime_gain * age) >> 1;
    if (cue_remaining < 8) {
      chime_gain = (chime_gain * cue_remaining) >> 3;
      cue_grain = (cue_grain * cue_remaining) >> 3;
    }
    grain += cue_grain;
  }
  const int* chime_wave = shaped[chime_gain];

  /* Keep phases in locals through the inner loop for the guest register set. */
  unsigned bell = lead_phase;
  unsigned bell_pitch = lead_pitch;
  unsigned pedal = bass_phase;
  unsigned chime = cue_phase;
  unsigned delay = echo_position;
  unsigned noise = noise_state;
  int filtered = noise_memory;
  int end = CONTROL_SAMPLES;
  while (end-- > 0) {
    int dry = lead_wave[bell >> WAVE_PHASE_SHIFT];
    int wet = echo[delay] >> 1;
    echo[delay] = dry + wet;
    delay = (delay + 1) & (ECHO_SAMPLES - 1);

    noise ^= noise << 13;
    noise ^= noise >> 17;
    noise ^= noise << 5;
    int grit = (noise & 1) ? grain : -grain;
    filtered += (grit - filtered) >> 2;
    *output++ = (short)(dry + wet + bass_wave[pedal >> WAVE_PHASE_SHIFT] +
                       chime_wave[chime >> WAVE_PHASE_SHIFT] + filtered);

    bell += bell_pitch;
    pedal += bass_pitch;
    chime += chime_pitch;
  }
  lead_phase = bell;
  bass_phase = pedal;
  cue_phase = chime;
  echo_position = delay;
  noise_state = noise;
  noise_memory = filtered;
  advance_score();
  advance_cue();
}

/* Claim the shared device, leaving the rest of the game independent of it. */
void sound_start(void) {
  if (device_owned || audio_open() != 0) return;
  device_owned = 1;
  if (!waves_ready) prepare_waves();
  for (int sample = 0; sample < ECHO_SAMPLES; sample++) echo[sample] = 0;
  echo_position = 0;
  pcm_sent = PCM_SAMPLES;
  lead_phase = 0;
  theme = next_theme;
  lead_pitch = melody[theme][0];
  bass_phase = 0;
  lead_age = 0;
  beat = 0;
  beat_block = 0;
  noise_state = 0x5A17CAFEu;
  noise_memory = 0;
  active_cue = -1;
  cue_remaining = 0;
  cue_phase = 0;
  wheel_level = 0;
  wheel_step = 0;
}

/* Keep any unaccepted samples queued in user memory for the next refill. */
static void fill_score(int target_bytes, int batches) {
  if (!device_owned) return;
  int queued = audio_buffered();
  if (queued < 0) {
    sound_stop();
    return;
  }
  for (int batch = 0; batch < batches && queued < target_bytes;
       batch++) {
    if (pcm_sent == PCM_SAMPLES) {
      for (int start = 0; start < PCM_SAMPLES; start += CONTROL_SAMPLES) {
        mix_interval(pcm + start);
      }
      pcm_sent = 0;
    }
    unsigned bytes = (unsigned)(PCM_SAMPLES - pcm_sent) * PCM_SAMPLE_BYTES;
    unsigned room = (unsigned)(target_bytes - queued);
    if (bytes > room) bytes = room;
    int wrote = audio_write(pcm + pcm_sent, bytes);
    if (wrote < 0) {
      sound_stop();
      return;
    }
    if (wrote == 0) return;
    queued += wrote;
    pcm_sent += wrote / PCM_SAMPLE_BYTES;
  }
}

/* Keep the ordinary sound queue short enough for responsive lever cues. */
void sound_update(void) {
  fill_score(PCM_REFILL_BYTES, PCM_MAX_BATCHES);
}

/* Cover the one-time paint of a new scene without raising the running latency. */
void sound_prime(void) {
  fill_score(PCM_SCENE_BYTES, PCM_SCENE_BATCHES);
}

/* Move to another arrangement at the next bar and track the cab's motion. */
void sound_context(int district, int pace) {
  next_theme = district >= 4 ? 2 : district >= 1 ? 1 : 0;
  wheel_pace = pace;
}

/* Closing the device also discards the queued audio, so mute is immediate. */
void sound_stop(void) {
  if (!device_owned) return;
  audio_close();
  device_owned = 0;
}

/* A later claim can succeed if a previous audio owner has since exited. */
void sound_toggle(void) {
  if (device_owned) sound_stop();
  else sound_start();
}

/* The interface uses one silent status for explicit mute and device failure. */
int sound_muted(void) {
  return !device_owned;
}

/* Preserve higher-priority cues when several events happen in one update. */
void sound_cue(int cue) {
  if (!device_owned || cue < SOUND_SWITCH || cue > SOUND_CLEAR ||
      cue < active_cue) return;
  active_cue = cue;
  cue_part = cues[cue];
  cue_remaining = cue_part->blocks;
  cue_phase = 0;
}
