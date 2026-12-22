#ifndef CLEAVE_SCORE_H
#define CLEAVE_SCORE_H

/* The files the sound is made from, as tools/gen_voice.py and
 * tools/gen_music.py write them. */

#define VOICE_MAGIC 0x43494F56       /* "VOIC" */
struct Recording {
  int at;                            /* where it is in the file */
  int frames;
};
struct VoiceFile {
  int magic;
  int count;
  struct Recording recording[256];   /* as many as there are */
};

#define MUSIC_MAGIC 0x4953554D       /* "MUSI" */
#define PIECES 16
struct Piece {
  int first;                         /* number of its first note */
  int count;
  int blocks;                        /* how long it is, 4 ms each */
  int again;                         /* block it goes on from after that, or -1 */
};

/* A note, or something to be sung. */
#define SING 200                     /* sounds from here on: a throat; the note is
                                        the number of the recording after SONG_BASE */
struct Note {
  unsigned short at;                 /* block it begins in */
  unsigned short time;               /* blocks until it is let go */
  unsigned char sound;               /* instrument */
  unsigned char pitch;               /* 60 is the middle C */
  unsigned char loud;
  unsigned char shift;               /* 1/64 semitones up, less 128 */
};
struct MusicFile {
  int magic;
  int song_base;                     /* first recording of the song */
  struct Piece piece[PIECES];
  struct Note note[4096];            /* as many as there are */
};

/* Instruments. */
#define SOUND_BELL 0                 /* struck crystal */
#define SOUND_GLASS 1                /* a small one, short */
#define SOUND_PAD 2                  /* a soft choir of sines */
#define SOUND_WARM 3                 /* the same, deeper and slower */
#define SOUND_BASS 4
#define SOUND_PLUCK 5                /* a music box */
#define SOUND_PULSE 6                /* dull, short, low: a heartbeat */
#define SOUND_AIR 7                  /* a pure high tone that swells */
#define SOUNDS 8

#endif
