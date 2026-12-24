#ifndef FIREDAMP_BANK_H
#define FIREDAMP_BANK_H

/* What data/sound.dat holds: everything that can be heard except Marl's voice
 * (voice.h). tools/sound/bank.py writes it; synth.c reads it where it lies,
 * mapped by plat_map_file. All numbers are little-endian ints unless a struct
 * says otherwise; offsets count bytes from the beginning of the file.
 *
 * Recordings are bytes at the rate they were made, 128 for silence. After the
 * last byte that is played come two more, so that interpolation may look one
 * ahead: silence after a recording that is played once, and the first bytes of
 * its loop after one that loops. */

#define BANK_MAGIC 0x32534446        /* "FDS2": times in blocks of 8 ms, rooms at ROOM_RATE */

/* The beginning of data/sound.dat: how many there are of everything, and where. */
struct BankHead {
  int magic;
  int recordings;
  int instruments;
  int pieces;
  int effects;
  int loops;
  int events;
  int recording_at;                  /* struct Recording[recordings] */
  int instrument_at;                 /* struct Instrument[instruments] */
  int piece_at;                      /* struct Piece[pieces] */
  int effect_at;                     /* struct Effect[effects] */
  int loop_at;                       /* struct Texture[loops] */
  int event_at;                      /* struct Event[events] */
};

/* A recording. */
struct Recording {
  int at;                            /* its first byte */
  int length;                        /* bytes that are played */
  int loop;                          /* byte where it goes on after the last, or -1 */
  int rate;                          /* samples per second it was made at */
  int pitch;                         /* the note it sounds at that rate, 1/256 semitones (60 * 256: middle C) */
};

/* An instrument: up to three recordings for parts of its range, and how its
 * loudness moves. Envelopes count in blocks of 8 ms; "what is left after a
 * block" is a factor with 16 fraction bits. */
#define ZONES 3
struct Instrument {
  int recording[3];                  /* for notes up to top[k]; -1 where there is none */
  int top[3];
  int attack;                        /* blocks to full loudness */
  int decay;                         /* what is left after a block of the part above sustain */
  int sustain;                       /* level it holds while the note lasts, 16 fraction bits */
  int release;                       /* what is left after a block once the note is over */
  int level;                         /* loudness at full velocity: 4096 is full scale */
  int smooth;                        /* 1: interpolate between samples; 0: take the nearest */
  int vibrato;                       /* depth in 1/256 semitones; 0 for none */
  int speed;                         /* of the vibrato: 65536 is one cycle a block */
};

/* A note of a piece. at and time count blocks from the beginning of the piece
 * and of the note. */
struct Event {
  unsigned short at;
  unsigned short time;
  unsigned char instrument;
  unsigned char pitch;               /* 60 is middle C */
  unsigned char loud;                /* 1..255 */
  unsigned char flags;               /* layer in bits 0-1; bits 2-7: detune, signed, 1/32 semitone */
};
#define EVENT_LAYER 3
#define EVENT_TUNE_SHIFT 2
#define SUNG 255

/* Music, or a sting (played once, over music): pieces 0..MUSICS-1 are those
 * of sound.h by number (0, MUSIC_NONE, has no events), MUSICS + k is sting k.
 * Layer k sounds with gain near[k] (out of 256) when danger is 0 and far[k]
 * when it is 256, in a straight line between; if from[k] is not 0 it is
 * silent below danger from[k] and comes in over the next 32. An event of
 * instrument SUNG is a line of voice.dat that a throat sings: number pitch
 * among the sung ones, throat 1 + layer. */
#define LAYERS 4
struct Piece {
  int first;                         /* its first event */
  int count;
  int blocks;                        /* length */
  int again;                         /* block where it goes on after its end; -1: it ends */
  int level;                         /* loudness of the whole: 4096 */
  int key;                           /* semitones above D; stings move by the difference */
  int near[4];
  int far[4];
  int from[4];
  int room_delay[4];                 /* the room it sounds in: samples at ROOM_RATE (mix.h) */
  int room_gain;                     /* 16 fraction bits */
  int room_damp;                     /* 15 fraction bits */
  int room_wet;                      /* how loud the echo is: at 32768 each echo is as loud as what went in */
};

/* An effect of sound.h: some recordings that are alike, of which one is
 * chosen at random each time. Effects 0..SFXS-1 are those of sound.h by
 * number; effect CRACKLE is the brass warming up before Marl speaks. */
#define EFFECT_WARN 1                /* above everything: never ducked or muffled, at the full rate */
#define EFFECT_CLEAR 2               /* not muffled: menus */
#define EFFECT_READY 4               /* read from the disk before the first block (synth_ready);
                                        bank.py lays these first, together */
#define EFFECT_CROWD 8               /* it comes again and again: one that begins soon after the
                                        last of its kind is softer than that one (synth_play) */
#define EFFECT_STAY 16               /* it does not step back while Marl speaks: SFX_HURT */
#define EFFECT_BIG 32                /* the loops make room for it a moment: blasts, bosses' cries */
#define EFFECT_STEEP 64              /* its loudness goes as the square of `loud`: a soft landing is
                                        much softer than a hard one, the hardest as loud as ever */
#define CRACKLE SFXS                 /* the one after those of sound.h, as bank.py lays them */
struct Effect {
  int recording;                     /* the first of them */
  int count;
  int level;                         /* at loud 256: 4096 is full scale */
  int spread;                        /* random change of pitch, +- 1/256 semitones */
  int wobble;                        /* random change of loudness, +- 1/256 of it */
  int flags;
  int smooth;                        /* 1: interpolate between samples; 0: take the nearest */
  int room;                          /* 1: it is heard in the room of the music too; 0: dry */
};

/* Something that goes on by itself (LOOP_ in sound.h): a long recording played
 * in grains from places at random that fade into each other, so that it never
 * repeats; or, if grain is 0, round and round from the beginning. */
struct Texture {
  int recording;                     /* it loops from its end to its beginning */
  int more;                          /* a second one that comes in from half nearness on, or -1 */
  int level;                         /* at near 256: 4096 is full scale */
  int grain;                         /* blocks a grain lasts, without its fades */
  int fade;                          /* blocks of a fade */
  int glide;                         /* how fast loudness follows: out of 256 per block */
  int bend;                          /* how much the pitch rises with nearness, 1/256 semitones */
  int room;                          /* 1: it is heard in the room of the music too; 0: dry */
  int smooth;                        /* 1: interpolate between samples; 0: take the nearest */
};

#endif
