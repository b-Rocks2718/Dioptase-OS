#ifndef OVERDRIVE2_MIX_H
#define OVERDRIVE2_MIX_H

/* Inner DSP loops, fixed-point trigonometry, music binary layout, and internal
 * synthesizer interface for OVERDRIVE 2. mix.s holds the Dioptase assembly DSP
 * loops; mix.c holds the trigonometry, filter coefficient builders, and
 * bit-identical C loop implementations for host builds and guest verification.
 *
 * Internal audio buffers use 32-bit signed ints with full scale at 2^27,
 * leaving four bits of headroom for polyphony, engine voices, and filters. */

#define RATE 25000                   /* output sample rate in Hz */
#define BLOCK 100                    /* full-rate samples per 4 ms block */
#define HALF_BLOCK 50                /* half-rate (12.5 kHz) samples per block */
#define WAVE_SIZE 1024               /* entries per wavetable, range +-32767 */

#define MIX_ANGLE_COUNT 4096
#define MIX_ANGLE_MASK 4095
#define MIX_ANGLE_QUARTER 1024

#ifdef OVERDRIVE_HOST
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

#define MUSIC_MAGIC 0x32564F4D       /* "MOV2" */
#define PIECES 32                    /* MUSIC_NONE..MUSIC_GP_RESULTS plus spare */
#define TRACKS 6                     /* max synced layers per piece */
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
  int bpm;                           /* nominal tempo in BPM (120 or even division) */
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

/* Header and note pool of /overdrive2/data/music.dat. */
struct MusicFile {
  int magic;
  int note_count;
  struct Piece piece[PIECES];
  struct Note note[NOTE_MAX];
};

/* OVERDRIVE 2 instrument palette: night road, warm analogue, drums, choir. */
#define INST_ANALOG_BASS 0           /* fat warm analogue synth bass */
#define INST_SUB_BASS 1              /* deep round electric/upright sub bass */
#define INST_WARM_PAD 2              /* lush detuned analogue string pad */
#define INST_RHODES 3                /* warm electric piano tines */
#define INST_NYLON 4                 /* plucked warm nylon/acoustic guitar */
#define INST_SYNTH_LEAD 5            /* singing analogue synthwave lead */
#define INST_ARP_PLUCK 6             /* crisp arpeggiator synth pluck */
#define INST_BRASS_LEAD 7            /* swelling poly-brass / overdrive lead */
#define INST_CHOIR_OSC 8             /* choir of warm detuned oscillators */
#define INST_GLASS_BELL 9            /* shimmering night-lamp FM chime */
#define INST_KICK 10                 /* punchy analogue kick drum */
#define INST_SNARE 11                /* gated/analogue snare drum */
#define INST_HAT 12                  /* crisp analogue hi-hat / brush */
#define INST_RIM_CLAVE 13            /* wooden rimshot / bossa clave */
#define INST_ACID_BASS 14            /* snappy resonant driving bass */
#define INST_ORGAN_SURF 15           /* warm transistor combo organ */
#define INST_COUNT 16

#define NOTE_FILTER_OPEN 1           /* stays bright even before overdrive */
#define NOTE_OCTAVE_OD 2             /* doubles up an octave when overdrive runs */

/* ---- Internal synthesizer entry points (synth.c) ----------------------- */

/* Initialize wavetables, pitch tables, and map /overdrive2/data/music.dat.
 * Returns 0 on success or -1 if music.dat is missing or invalid. */
int synth_init(void);

/* Mirror of audio.h controls, driven by audio.c on guest and listen.c on host. */
void synth_levels(int music, int effects);
void synth_engine(int speed, int gear, int throttle, int flags);
void synth_road(int speed, int phase);
void synth_surface(int ground, int drift_angle, int drift_charge, int scrape);
void synth_pass(int kind, int speed, int side);
void synth_other(int slot, int kind, int speed, int dist_m, int closing, int pan);
void synth_music(int piece);
void synth_tune(int piece);
void synth_layers(int mask);
void synth_last_lap(int on);
void synth_radio(int reception, int tunnel, int stall);
void synth_say(int who, char* text, int mood);
void synth_say_stop(void);
int synth_say_busy(void);
void synth_pace(int dir, int grade, int flags);
void synth_shout(int driver, int hit);
void synth_room(int kind);
void synth_hum(int which, int near);
void synth_effect(int sound, int loud);
void synth_bulb(int count);
void synth_blinker(int side, int rival);

/* Select engine prototype model (0..2) for listening comparisons; default 0. */
void synth_engine_model(int model);

/* Render the next BLOCK (100) mono 16-bit PCM samples. */
void synth_block(short* pcm);

/* Elapsed 4 ms blocks of the active music piece. */
int synth_music_blocks(void);

#endif
