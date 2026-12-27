#ifndef DELVE2_SCORE_H
#define DELVE2_SCORE_H

/* Binary layout of /delve2/data/music.dat, written by tools/gen_music.py and
 * mapped directly into memory by synth.c via plat_map_file(). Every struct is
 * packed little-endian with 4-byte alignment and no hidden padding so the same
 * binary works identically on Dioptase (bcc) and x86/x86_64 host tools. */

#define MUSIC_MAGIC 0x3244554D       /* "MUD2" */
#define PIECES 20                    /* MUSIC_NONE..MUSIC_CREDITS plus spares */
#define MOMENTS 20                   /* MOMENT_CRYSTAL_0..MOMENT_SCENE plus spares */
#define TRACKS 6                     /* max synced layers per piece (Wood/EndGame use 5) */
#define NOTE_MAX 65536               /* ceiling on notes in music.dat */

/* One synced looping or one-shot layer of a piece, timed in 4 ms blocks. */
struct Track {
  int first;                         /* index of first Note in MusicFile.note */
  int count;                         /* number of Notes in this track */
  int blocks;                        /* total length of one pass, in 4 ms blocks */
  int again;                         /* loop restart block, or -1 to play once */
};

/* One piece of music (up to TRACKS layers sharing a clock). */
struct Piece {
  int on;                            /* default layer bitmask when the piece starts */
  int fade;                          /* blocks a layer takes to fade in or out */
  int tracks;                        /* number of populated layers */
  int lead;                          /* blocks of release before starting, or 0 for immediate */
  struct Track track[TRACKS];
};

/* One immediate musical moment (crystal, break sign, flame, bed, etc.). */
struct MomentScore {
  int first;                         /* index of first Note in MusicFile.note */
  int count;                         /* number of Notes in this moment */
  int blocks;                        /* total duration in 4 ms blocks */
  int duck;                          /* music gain target (Q12, 4096 = no duck) while active */
};

/* One musical note event. pitch is MIDI (60 = C4) or a C-major template pitch
 * when NOTE_KEY_DEG is set; shift adds (shift - 128)/64 semitones; bend glides
 * pitch by (bend - 128) semitones over `time` blocks. */
struct Note {
  int at;                            /* start block from track or moment start */
  unsigned short time;               /* hold duration in 4 ms blocks */
  unsigned char sound;               /* INST_* instrument index */
  unsigned char pitch;               /* MIDI note number (or C-major degree template) */
  unsigned char loud;                /* velocity 1..255 */
  unsigned char shift;               /* fine detune: 1/64 semitones + 128 */
  unsigned char bend;                /* glide target offset: semitones + 128 */
  unsigned char spare;               /* NOTE_* flags */
};

/* Header and note pool of /delve2/data/music.dat. */
struct MusicFile {
  int magic;
  int note_count;
  struct Piece piece[PIECES];
  struct MomentScore moment[MOMENTS];
  struct Note note[NOTE_MAX];
};

/* DELVE 2 instrument palette: stone, breath, wood, voices, and large rooms. */
#define INST_STAFF 0                 /* player staff: warm glass harmonica and wood */
#define INST_STONE_CHOIR 1           /* stone choirboy: hollow clear vocal formant */
#define INST_ORGAN_PIPE 2            /* great organ pipe: deep stone resonance */
#define INST_CAVE_HUM 3              /* the deep: warm enveloping humming cavern */
#define INST_DUST_BOX 4              /* music box with stone dust in its comb */
#define INST_HARMONIUM 5             /* old bellows harmonium missing keys */
#define INST_BOWED_SAW 6             /* eerie singing bowed musical saw */
#define INST_MEN_CHOIR 7             /* men's closed-mouth low fifths */
#define INST_CLAPPER_BELL 8          /* hollow bell without a sharp clapper */
#define INST_BARREL_ORGAN 9          /* submerged wheezing barrel organ */
#define INST_WOOD_FLUTE 10           /* hollow breathy wooden flute */
#define INST_UPRIGHT_PIANO 11        /* old muffled upright piano next door */
#define INST_ONE_STRING 12           /* fragile solo bowed string */
#define INST_SUN_BRASS 13            /* radiant brass and crystal bloom */
#define INST_STONE_PERC 14           /* wooden knock, bouncing ball, wrong-time clap */
#define INST_BREATH_PAD 15           /* deep cave breath foundation */
#define INST_COUNT 16

/* Note.spare flags:
 *   NOTE_KEY_DEG: transpose a C-major template pitch (C=0, D=2, E=4, F=5, G=7,
 *                 A=9, B=11) into the active place's major or minor scale.
 *   NOTE_CLEAR:   keep full pitch and brightness even during audio_slow(). */
#define NOTE_KEY_DEG 1
#define NOTE_CLEAR 2

#endif
