#ifndef CLEAVE_SCORE_H
#define CLEAVE_SCORE_H

/* The files the sound is made from, as tools/gen_voice.py and
 * tools/gen_music.py write them. Both are read in place (plat_map_file), so
 * these structs are views of the bytes; the tools pack them with the same
 * layout, little-endian, without padding. */

/* data/voice.dat: everything the four throats say or sing. */
#define VOICE_MAGIC 0x32434F56       /* "VOC2" */
#define VOICE_MAX 1024               /* recordings the file may hold */
struct Recording {
  int at;                            /* where it is in the file */
  int frames;
  int who;                           /* the throat: WHO_IDLE .. WHO_HALT */
  int half;                          /* 1: made at half the rate, 0: at the full one */
};
/* The beginning of data/voice.dat. */
struct VoiceFile {
  int magic;
  int count;
  int lines;                         /* the first `lines` are script.c's, in its order */
  int hums;                          /* where struct Hums is in the file */
  struct Recording recording[VOICE_MAX];   /* `count` of them */
};

/* How each of the four hums with its mouth shut: one period of the sound, as
 * its own buzz and resonances make it, at HUM_TABLES pitches each; a note is
 * played from the table nearest to it. */
#define HUM_TABLES 3
#define HUM_WAVE 1024                /* entries of a period, +-32767 */
struct Hums {
  int pitch[16];                     /* [who * HUM_TABLES + k]: 1/256 semitones */
  int wave[12288];                   /* [(who * HUM_TABLES + k) * HUM_WAVE + i] */
};

/* The four that speak. */
#define WHO_IDLE 0
#define WHO_YIELD 1
#define WHO_SPIN 2
#define WHO_HALT 3

/* data/music.dat: pieces of up to TRACKS layers. A layer is a list of notes
 * that goes round by itself, from block `again` on after its end, so layers of
 * different lengths make a piece that takes long to repeat; all of a piece's
 * layers keep the same time. */
#define MUSIC_MAGIC 0x3253554D       /* "MUS2" */
#define PIECES 16
#define TRACKS 8
#define NOTE_MAX 32768
struct Track {
  int first;                         /* number of its first note */
  int count;
  int blocks;                        /* one round, 4 ms each */
  int again;                         /* block it goes on from after that, or -1: once */
};
/* One of the pieces of music, and where its layers are. */
struct Piece {
  int on;                            /* mask of the layers heard when it begins */
  int fade;                          /* blocks a layer takes to come or go */
  int tracks;                        /* layers it has */
  int duck;                          /* 1: steps back while somebody speaks */
  int lead;                          /* blocks of silence before it begins, after the last piece */
  int spare[3];
  struct Track track[TRACKS];
};

/* A note, or something a throat does. */
#define HUM 200                      /* 200 + who: hum the note with the mouth shut */
#define SING 210                     /* 210 + who: sing the song's recording pitch + 256 * shift */
#define SING_HALF 129                /* bend of a SING note that is to be sung at half the rate */
struct Note {
  int at;                            /* block it begins in, from the start of its track */
  unsigned short time;               /* blocks until it is let go */
  unsigned char sound;               /* instrument, or HUM/SING + who */
  unsigned char pitch;               /* 60 is the middle C */
  unsigned char loud;                /* 1..255 */
  unsigned char shift;               /* 1/64 semitones up, less 128 */
  unsigned char bend;                /* where it glides to: semitones up, less 128 */
  unsigned char spare;
};
/* The beginning of data/music.dat. */
struct MusicFile {
  int magic;
  int song_base;                     /* first recording of the song when it was written; the
                                        synthesizer counts from voice.dat's own `lines` */
  struct Piece piece[PIECES];
  struct Note note[NOTE_MAX];        /* as many as there are */
};

/* Instruments: pairs of sines of which one shakes the other (synth.c). */
#define SOUND_CELESTA 0              /* small struck bars over a box */
#define SOUND_PIZZ 1                 /* a string plucked with a finger */
#define SOUND_HARP 2                 /* a plucked string that rings */
#define SOUND_BOX 3                  /* a music box */
#define SOUND_PAD 4                  /* a soft choir of sines */
#define SOUND_WARM 5                 /* the same, deeper and slower */
#define SOUND_BASS 6                 /* round and soft */
#define SOUND_GLASS 7                /* a glass harmonica */
#define SOUND_WHISTLE 8              /* somebody whistling */
#define SOUND_CRYSTAL 9              /* struck crystal (gen_music.py calls it BELL) */
#define SOUND_AIR 10                 /* a pure high tone that swells */
#define SOUND_CELLO 11               /* a bowed string, slow */
#define SOUND_FLAKE 12               /* a tiny glint: snow */
#define SOUND_PIANO 13               /* felt on strings */
#define SOUND_PULSE 14               /* dull, short, low: a heartbeat */
#define SOUND_TICK 15                /* the tick of a clock */
#define SOUNDS 16

#endif
