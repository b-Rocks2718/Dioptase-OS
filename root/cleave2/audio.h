#ifndef CLEAVE_AUDIO_H
#define CLEAVE_AUDIO_H

/* Sound is made by a process of its own, so that it never waits for a picture.
 * The game sends it short orders through shared memory; none of them waits. */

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

/* Speak line n of script.c, in the voice of its speaker; a line by the same
 * speaker that is still being said is broken off, the others go on. */
void audio_say(int line);
void audio_hush(void);

/* How loud one of the four is at the moment, 0..255: 0 IDLE, 1 YIELD, 2 SPIN,
 * 3 HALT (WHO_ of score.h), speaking, singing or humming. Call it for every
 * picture with 0: the process of the sound takes that as a sign that the game
 * is alive, and leaves if there is none for long. */
int audio_voice(int who);

/* An effect: a CUE_ number of world.h or one of these. loud is 0..255. size
 * is that of whoever makes it, -2..2 as in the game (a quarter to four times
 * as large): each step makes what a body does (steps, jumps, landings, doors,
 * boxes, buttons, pads, a bench) an octave lower and longer, or higher and
 * shorter; everything else stays as it is. */
#define SOUND_MOVE 40                /* in menus */
#define SOUND_PICK 41
#define SOUND_BACK 42
#define SOUND_CARD 43                /* the iris shuts */
#define SOUND_IRIS 44                /* and opens */
#define SOUND_WAKE 45                /* 45..48: IDLE, YIELD, SPIN or HALT wakes up */
#define SOUND_PENCIL 49              /* a pencil on paper, at the desk */
#define SOUND_LAMP 50                /* the switch of a lamp */
#define SOUND_LINE 51                /* a line of the log is found: a teletype, far away, and its bell */
#define SOUND_KEEP 52                /* a keepsake goes into a pocket: a clink, cloth, two notes of the tune */
#define SOUND_ARCH 53                /* somewhere a way is open now: an arch that the other one opened */
#define SOUND_TOO_SMALL 54           /* a plate gives a little under something too small: not enough */
#define SOUND_POST 55                /* 55..58: the first bar of IDLE's, YIELD's, SPIN's or HALT's part,
                                        plucked, very soft: its thread has reached its post */
#define SOUND_BELL_STILL 59          /* the station's bell rung while time stands: the clapper knocks,
                                        the bell does not sound, and the room has no echo of it */
#define SOUND_BELL 60                /* the same bell afterwards, rung for real: brass, two strokes, the hall around it */
void audio_effect(int sound, int loud, int size);

/* Music. Each piece has layers that come and go with audio_layers; a piece
 * begins with those marked "first", and each layer of a place can be heard
 * alone, but 0 sounds best as the ground of the others. A piece begins about
 * half a second after it is asked for, when the last one has died away; the
 * three climaxes begin at once, and their times are counted from the call. */
#define MUSIC_NONE 0
#define MUSIC_TITLE 1                /* IDLE's tune; first 0; 1: somebody hums along far away */
#define MUSIC_PROLOGUE 2             /* from IDLE's part; first 0; 1..3 grow with the realm, 4: a hum behind the crack */
#define MUSIC_HUB 3                  /* 0..3 the four parts (IDLE, YIELD, SPIN, HALT), 4..7 the four humming them; first 0 */
#define MUSIC_HOTEL 4                /* from YIELD's part; first 0, 1; 2..4 further in */
#define MUSIC_WHEEL 5                /* from SPIN's part; the same */
#define MUSIC_STATION 6              /* from HALT's part; the same */
#define MUSIC_BRIDGE 7               /* 0..3 one part each, 4..7 the same hummed; first none: turn on two */
#define MUSIC_KERNEL 8               /* fragments of all four, whistled; first 0; 1, 2 further in */
#define MUSIC_CLIMAX_YIELD 9         /* nearly silence, its first own note at 11.5 s, then a tune of its own */
#define MUSIC_CLIMAX_SPIN 10         /* faster and faster, dead stop at 8.0 s (give CUE_HUSH then), silent to 21 s, then slow */
#define MUSIC_CLIMAX_HALT 11         /* a held chord that breaks at 7.0 s as the snow falls; snow goes on */
#define MUSIC_DESK 12                /* almost nothing; four people humming far away, from 22 s on */
#define MUSIC_SONG 13                /* "Wait for me", once, 2:27, with the voices (subtitles in script.c) */
#define MUSIC_AFTER 14               /* the title after everything: four parts at rest */
#define MUSIC_TRAILER 15             /* only for the trailer (tools/trailer.py); the game does not play it */
void audio_music(int piece);

/* Layers of the piece to be heard, a bit for each (bit 0 = layer 0). They fade
 * in or out over about two seconds and keep time with the rest. A new piece
 * begins with its own; call this after audio_music to choose others. */
void audio_layers(int mask);

/* How much of the piece has been heard, 60 to the second; -1 if there is no
 * sound. */
int audio_music_time(void);

/* How often the device has run out of sound since audio_start: a sign that
 * the process did not get its turn in time (for tests). */
int audio_dry(void);

/* Machines that hum while they are on, by nearness: 0..255. */
#define HUM_BEAM 0                   /* the red beam */
#define HUM_BUS 1
#define HUM_FIELD 2                  /* the curtain of a flush */
#define HUM_STILL 3                  /* still light: high, glassy, motionless */
#define HUM_WHEEL 4                  /* the great wheel turning, deep and slow */
#define HUMS 5
void audio_hum(int which, int near);

/* The room everything is heard in, with what one hears there when nothing
 * else sounds. */
#define ROOM_HALLS 0                 /* IDLE's halls */
#define ROOM_HOTEL 1                 /* carpet, short; a clock far off, a floor that creaks */
#define ROOM_WHEEL 2                 /* metal and leaves; fans, bees, dripping */
#define ROOM_STATION 3               /* large and soft with snow; nothing at all */
#define ROOM_SNOW 4                  /* the station once the snow falls: wind */
#define ROOM_KERNEL 5                /* a small concrete room; mains, a fan, a car far away */
#define ROOM_HUB 6                   /* very large; a deep breath */
#define ROOMS 7
void audio_room(int kind);

#endif
