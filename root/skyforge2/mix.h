#ifndef SKYFORGE2_MIX_H
#define SKYFORGE2_MIX_H

/* Inner DSP loops, fixed-point trigonometry, binary data layouts (music.dat
 * and voice.dat), and internal synthesizer interface for SKYFORGE 2.
 *
 * mix.s holds the Dioptase assembly DSP loops; mix.c holds the trigonometry,
 * filter builders, and bit-identical C reference loops for host builds and
 * guest verification. Internal audio buffers use 32-bit signed integers with
 * full scale at 2^27, leaving four bits of headroom for polyphony and filters. */

#define RATE 25000                   /* output sample rate in Hz */
#define BLOCK 100                    /* full-rate samples per 4 ms block */
#define HALF_BLOCK 50                /* half-rate (12.5 kHz) samples per block */
#define WAVE_SIZE 1024               /* entries per wavetable, range +-32767 */

#define MIX_ANGLE_COUNT 4096
#define MIX_ANGLE_MASK 4095
#define MIX_ANGLE_QUARTER 1024

#ifdef SKYFORGE_HOST
#define MIX_MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#else
#ifdef HOST_BUILD
#define MIX_MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#else
#define MIX_MULH(a, b) __builtin_mulh(a, b)
#endif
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

/* ---- DSP loop primitives (mix.s on Dioptase, mix.c on host) ------------ */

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

/* ---- Binary music.dat layout ------------------------------------------- */

#define MUSIC_MAGIC 0x3246534D       /* "MSF2" */
#define PIECES 30                    /* MUSIC_NONE..MUSIC_LEVIATHAN */
#define TRACKS 7                     /* bitmask tracks 0..6 */
#define VILLAGES 8                   /* eight settlements, four bars each */
#define NOTE_MAX 65536               /* ceiling on notes in music.dat */

/* One synced looping or one-shot layer of a piece, timed in 4 ms blocks. */
struct Track {
  int first;                         /* index of first Note in MusicFile.note */
  int count;                         /* number of Notes in this track */
  int blocks;                        /* total length of one pass, in 4 ms blocks */
  int again;                         /* loop restart block, or -1 to play once */
};

/* One piece of music (up to TRACKS synced layers sharing a clock). */
struct Piece {
  int on;                            /* default layer bitmask when the piece starts */
  int fade;                          /* blocks a layer takes to fade in or out */
  int tracks;                        /* number of populated layers */
  int lead;                          /* blocks of release before starting, or 0 */
  int bpm;                           /* nominal tempo in BPM */
  struct Track track[TRACKS];
};

/* One musical note event in music.dat. */
struct Note {
  int at;                            /* start block from track start */
  unsigned short time;               /* hold duration in 4 ms blocks */
  unsigned char sound;               /* INST_* instrument index */
  unsigned char pitch;               /* MIDI note number (60 = C4) */
  unsigned char loud;                /* velocity 1..255 */
  unsigned char shift;               /* fine detune: 1/64 semitones + 128 */
  unsigned char bend;                /* glide target offset: semitones + 128 */
  unsigned char flags;               /* NOTE_* flags */
};

/* Header and note pool of /skyforge2/data/music.dat. */
struct MusicFile {
  int magic;
  int note_count;
  struct Piece piece[PIECES];
  struct Track village[VILLAGES];
  struct Note note[NOTE_MAX];
};

/* SKYFORGE 2 instrument palette: bowed/struck glass, wood marimba & bass,
 * brass/horn, wind flute, plucked string, choir voices, hand/snare drums,
 * and synth brass. */
#define INST_GLASS_BOW 0             /* bowed glass: luminous airy sustained pad */
#define INST_GLASS_STRUCK 1          /* struck crystal chime: crisp clear ring */
#define INST_WOOD_MARIMBA 2          /* hollow marimba: bright rhythmic patterns */
#define INST_WOOD_BASS 3             /* deep hollow resonator bass */
#define INST_SHELL_HORN 4            /* warm breathy horn theme voice */
#define INST_SHELL_FLUTE 5           /* windy high flute lead */
#define INST_BOX_STRING 6            /* taut plucked string */
#define INST_BOX_BASS 7              /* low plucked bass anchor */
#define INST_VOICES_FAR 8            /* distant wordless choir pad */
#define INST_VOICES_VILLAGE 9        /* settlement choir for the eight 4-bar songs */
#define INST_SAND_DRUM_LOW 10        /* deep low tom / bass drum */
#define INST_SAND_DRUM_MID 11        /* warm mid hand drum */
#define INST_WOOD_CLACK 12           /* dry clave / rim click */
#define INST_SAND_SHAKER 13          /* soft shaker brush */
#define INST_GLASS_HARP 14           /* delicate high crystal harmonic bell */
#define INST_CLOCK_SPRING 15         /* bright metallic tine (Watcher waltz) */
#define INST_BRASS 16                /* punchy arcade synth brass (war & races) */
#define INST_SNARE 17                /* snappy arcade snare drum (war & races) */
#define INST_COUNT 18

#define NOTE_OPEN_CLIMB 1            /* opens brighter / octaves when climbing */

/* ---- Binary voice.dat layout (9-character hash-indexed radio lines) ---- */

#define RADIO_MAGIC 0x32465352       /* "RSF2" */
#define RADIO_MAX 512                /* ceiling on hashed radio lines in voice.dat */

/* Directory entry for one radio-filtered 4-bit IMA ADPCM line at 12.5 kHz,
 * sorted by ascending FNV-1a hash of (who, text with '\n' normalized to ' '). */
struct RadioEntry {
  unsigned hash;                     /* FNV-1a 32-bit hash of (who, text) */
  int offset;                        /* byte offset from start of voice.dat */
  int samples;                       /* number of 12.5 kHz ADPCM samples */
  int speaker;                       /* speaker index 0..8 */
  int gain;                          /* playback gain in Q12 (4096 = 1.0) */
};

/* Header of /skyforge2/data/voice.dat, followed by ADPCM payloads. */
struct RadioFile {
  int magic;
  int count;
  struct RadioEntry entry[RADIO_MAX];
};

/* FNV-1a 32-bit hash of (who, text) with '\n' treated as ' ', matching tools/lines.py. */
unsigned mix_line_hash(int who, char* text);

/* ---- Internal synthesizer entry points (synth.c) ----------------------- */

/* Initialize tables and map music.dat and voice.dat. Returns 0 on success or
 * -1 on fatal corruption. */
int synth_init(void);

/* Mirror of audio.h controls, driven by audio.c on guest and listen.c on host. */
void synth_levels(int music, int effects);
void synth_air(int speed, int height_m, int updraft, int bank, int flags);
void synth_land(int cover, int slide);
void synth_drop(int kind, int mass, int speed);
void synth_water(int kind, int amount, int speed, int pan);
void synth_music(int piece);
void synth_layers(int mask);
void synth_village(int village, int near);
void synth_race_lap(int last_lap);
void synth_wave(int wave);
void synth_room(int kind);
void synth_hum(int which, int near);
void synth_spring(int tension, int winding, int near);
void synth_effect(int sound, int loud);
void synth_shot(int kind, int dist_m, int extra);
void synth_lock(int lock);
void synth_warn(int warn);
void synth_engine(int plane, int speed, int throttle, int flags);
void synth_other(int slot, int kind, int speed, int dist_m, int approach, int pan);
int synth_line_lookup(int who, char* text, int* beats_out);
void synth_line_index(int idx);

/* Guest test & host audition hooks (not called by the game). */
int synth_line(int who, char* text);
void synth_line_stop(void);
int synth_line_done(void);
int synth_music_blocks(void);

/* Render the next BLOCK (100) mono 16-bit PCM samples. */
void synth_block(short* pcm);

#endif
