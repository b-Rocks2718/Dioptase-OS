#ifndef CLEAVE_AUDIO_H
#define CLEAVE_AUDIO_H

/* Sound is made by a process of its own, so that it never waits for a picture.
 * The game sends it short orders through shared memory. */

/* Reserve shared memory and read what sounds are made from. Before
 * audio_start; returns 0 or -1. The game works without sound. */
int audio_init(void);

/* Fork the process; tell it to leave, and wait until it has. */
void audio_start(void);
void audio_stop(void);

/* Once a picture: sleep until the process, which has the same core, has had its
 * turn since the last call. If it already had there is no wait. Whoever else
 * sleeps on this core, like the terminal that passes the keys on, gets a turn
 * too. */
void audio_turn(void);

/* Loudness of voice, music and effects, 0..8 each. */
void audio_levels(int voice, int music, int effects);

/* Speak a line of the script, breaking off the one before. */
void audio_say(int line);
void audio_hush(void);

/* How loud IDLE is at the moment, 0..255, or one of the other three idle
 * threads, 1..3. Call this for every picture: the process of the sound takes
 * it as a sign that the game is alive, and leaves if there is none for long. */
int audio_voice(int who);

/* An effect: a CUE_ number of world.h or one of these. loud is 0..255. */
#define SOUND_MOVE 40                /* in menus */
#define SOUND_PICK 41
#define SOUND_BACK 42
#define SOUND_CARD 43                /* the iris shuts */
#define SOUND_IRIS 44                /* and opens */
#define SOUND_WAKE 45                /* 45..48: one of the idle threads wakes up */
void audio_effect(int sound, int loud);

/* Music. */
#define MUSIC_NONE 0
#define MUSIC_TITLE 1
#define MUSIC_CHAMBERS 2             /* 2..5: three chambers each */
#define MUSIC_LOOP 6                 /* the last chamber */
#define MUSIC_CAVERN 7
#define MUSIC_SONG 9
void audio_music(int piece);

/* How much of the piece has been heard, 60 to the second; -1 if there is no
 * sound. */
int audio_music_time(void);

/* Machines that hum while they are on, by nearness: 0..255. */
void audio_hum(int beam, int bus, int field);

#endif
