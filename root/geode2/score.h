#ifndef GEODE2_SCORE_H
#define GEODE2_SCORE_H

/* Binary layout of /geode2/data/music.dat, written by tools/gen_music.py and
 * mapped directly into memory by synth.c via plat_map_file(). Every struct is
 * packed little-endian with 4-byte alignment and no hidden padding so the same
 * binary works identically on Dioptase (bcc) and x86/x86_64 host tools. */

#define MUSIC_MAGIC 0x3247554D       /* "MUG2" */
#define PIECES 40                    /* story pieces + sandbox world and combat pieces */
#define MOMENTS 20                   /* story moments + sandbox milestone figures */
#define TRACKS 9                     /* max synced layers per piece (Island uses 9) */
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

/* One immediate musical moment (lamp catch, sun swell, heart, shard, etc.). */
struct MomentScore {
  int first;                         /* index of first Note in MusicFile.note */
  int count;                         /* number of Notes in this moment */
  int blocks;                        /* total duration in 4 ms blocks */
  int duck;                          /* music gain target (Q12, 4096 = no duck) while active */
};

/* One musical note event. pitch is MIDI (60 = C4); shift adds (shift - 128)/64
 * semitones; bend glides pitch by (bend - 128) semitones over `time` blocks. */
struct Note {
  int at;                            /* start block from track or moment start */
  unsigned short time;               /* hold duration in 4 ms blocks */
  unsigned char sound;               /* INST_* instrument index */
  unsigned char pitch;               /* MIDI note number */
  unsigned char loud;                /* velocity 1..255 */
  unsigned char shift;               /* fine detune: 1/64 semitones + 128 */
  unsigned char bend;                /* glide target offset: semitones + 128 */
  unsigned char spare;               /* reserved (0), or world-keyed flag in moments */
};

/* Header and note pool of /geode2/data/music.dat. */
struct MusicFile {
  int magic;
  int note_count;
  struct Piece piece[PIECES];
  struct MomentScore moment[MOMENTS];
  struct Note note[NOTE_MAX];
};

/* Instruments (0..7 are the eight signature voices of the game; 8..15 support
 * cathedral beds, swells, and textures). */
#define INST_REED 0                  /* 1 gardener: soft wood reed, slow */
#define INST_GLASS 1                 /* 2 diver: glass harmonica / water, long */
#define INST_WHISTLE 2               /* 3 kite flyer: high airy breath whistle */
#define INST_BOX 3                   /* 4 machinist: crystalline music box */
#define INST_HUM 4                   /* 5 singer: warm closed-mouth hummed voice */
#define INST_BRONZE 5                /* 6 smith: deep resonant bronze bell */
#define INST_PLUCK 6                 /* 7 grandmother: warm plucked lullaby string */
#define INST_BOW 7                   /* 8 eighth: low simple bowed string */
#define INST_SUB_PAD 8               /* deep dark-ground breathing pad */
#define INST_CHOIR_PAD 9             /* luminous sunlit swell pad */
#define INST_FELT 10                 /* soft felt-hammered keyboard */
#define INST_MARIMBA 11              /* hollow earthy wood / root tone */
#define INST_CHIME 12                /* delicate high crystal glint */
#define INST_WATER_HARP 13           /* liquid rolling plucked harmonic */
#define INST_BRASS_GEAR 14           /* muted warm brass / clockwork pulse */
#define INST_WIND_FLUTE 15           /* hollow distant airy flute */
#define INST_COUNT 16

/* Note.spare flags inside MomentScore:
 *   NOTE_WORLD_PITCH: replace note pitch with the calling world's note (0..7)
 *   NOTE_WORLD_INST:  replace instrument with the calling world's instrument */
#define NOTE_WORLD_PITCH 1
#define NOTE_WORLD_INST 2

#endif
