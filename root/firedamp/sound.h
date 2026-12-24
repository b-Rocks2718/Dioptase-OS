#ifndef FIREDAMP_SOUND_H
#define FIREDAMP_SOUND_H

/* Everything that can be heard. A process of its own makes the sound, on the
 * same core as the main process, which sends it short orders through shared
 * memory. All of this may be called without sound, too: then it does nothing. */

/* Reserve shared memory and read what sounds are made from, before
 * plat_shared_touch. Returns 0 or -1; the game works without sound. */
int sound_init(void);

/* Fork the process; tell it to leave, and wait until it has. */
void sound_start(void);
void sound_stop(void);

/* To be called in every process that is forked after sound_start: it lets go of the
 * pipe by which the process of the sound notices that the game has died. */
void sound_forked(void);

/* Once a picture, from the main process, after everything has said what is to be
 * heard: let the process of the sound have its turn on this core. It also takes
 * this as a sign that the game is alive. */
void sound_turn(void);

/* Loudness of voice, music and effects, 0..8 each. */
void sound_levels(int voice, int music, int effects);

/* An effect. loud is 0..256; pitch is 256 as it was made, 512 an octave up. */
void sound_play(int effect, int loud, int pitch);

/* Everything that goes on by itself, by how much of it is near: 0..256. Asked
 * for anew with every picture, by whoever likes, before sound_turn: the loudest
 * counts, and what nobody asks for falls silent. It glides, so jumps do no harm. */
#define LOOP_FIRE 0                  /* crackle: from an ember to a blaze */
#define LOOP_WATER 1                 /* running and dripping */
#define LOOP_LAVA 2                  /* slow bubbling, very low */
#define LOOP_HISS 3                  /* steam, acid, water on hot stone */
#define LOOP_GRAIN 4                 /* sand and rubble on the move */
#define LOOP_WIND 5                  /* a draught in a shaft */
#define LOOP_MACHINE 6               /* wheels and hammers, far away or close */
#define LOOP_GLOOM 7                 /* the Damp: a cold hum with something like breath in it */
#define LOOP_JET 8                   /* the hero's own jet of flame */
#define LOOP_ENGINE 9                /* a big thing that rolls */
#define LOOPS 10
void sound_loop(int loop, int loud);

/* Music. A piece starts from the beginning, after the one before has faded.
 * Pieces for the strata are made of layers: danger 0..256 brings in what is for
 * fights, and takes it away again. */
#define MUSIC_NONE 0
#define MUSIC_TITLE 1
#define MUSIC_STRATUM 2              /* 2..8, by stratum */
#define MUSIC_HEARTH 9               /* resting beside a hearth that burns */
#define MUSIC_BOSS 10                /* 10..12: machines (1, 5), beasts (2, 3), sorrow (4, 6) */
#define MUSIC_DAMP 13                /* the last fight */
#define MUSIC_DAWN 14                /* the end, and the names */
#define MUSIC_DEEP 15                /* the endless run */
#define MUSIC_PROLOGUE 16
#define MUSICS 17
void sound_music(int piece);
void sound_danger(int danger);

/* A few bars over whatever is playing, which steps back for it. */
#define STING_LAMP 0                 /* a lamp of the Stokers burns again */
#define STING_HEARTH 1               /* a hearth does: the reward of an hour */
#define STING_FOUND 2                /* a new salt, a form, a charm */
#define STING_OUT 3                  /* the fire goes out */
#define STING_BOSS 4                 /* its name appears */
#define STINGS 5
void sound_sting(int which);

/* Marl speaks a line of tools/script.py (SAY_ numbers of script.h), breaking off
 * the one before. sound_voice says how loud the voice is at the moment, 0..255. */
void sound_say(int line);
void sound_hush(void);
int sound_voice(void);

/* Marl says a piece of advice: `text` is the first sentence of a line "say
 * goal-N" of the map of that stratum, as draught_advice gives it, or all that
 * comes after that. It is said only if data/voice.dat has a
 * recording made from exactly that text for that stratum; otherwise nothing is
 * heard, and advice that was being said ends, since it was about something
 * else. A line of a tube is never cut off by it: it waits until the line is
 * over, and a line that begins ends it. sound_unadvise ends it softly (when the
 * map is shut, or it is asked again), and sound_advising says whether it is
 * being said or waits to be, as of the last turn of the process of the sound.
 * sound_voice does not count it. */
void sound_advise(int stratum, char* text);
void sound_unadvise(void);
int sound_advising(void);

/* Everything but the voice sounds as if from under water or behind a wall: 0 not
 * at all .. 256. */
void sound_muffle(int amount);

/* Times the sound has run dry since it started, because its process did not
 * get its turn in time (sound_turn); for the tests. */
int sound_dry(void);

/* Effects. */
#define SFX_SPIT 0                   /* 0..7: the hero spits, by hue (cell.h) */
#define SFX_HIT 8                    /* 8..15: and it strikes something, by hue */
#define SFX_LEAP 16
#define SFX_LAND 17                  /* loud says how hard */
#define SFX_DASH 18
#define SFX_STEP 19                  /* tiny claws on stone; several a second */
#define SFX_HURT 20
#define SFX_LAST_EMBER 21            /* the fire is nearly out: a held breath */
#define SFX_REVIVE 22
#define SFX_MOTE 23                  /* a bit of warmth is picked up; pitch climbs with many */
#define SFX_EMBER 24                 /* money */
#define SFX_NO 25                    /* not enough flame, or not possible */
#define SFX_MENU_MOVE 26
#define SFX_MENU_PICK 27
#define SFX_MENU_BACK 28
#define SFX_BUY 29
#define SFX_BLAST_SMALL 30
#define SFX_BLAST 31
#define SFX_BLAST_BIG 32
#define SFX_CRUMBLE 33               /* stone gives way */
#define SFX_CLANG 34                 /* metal is struck */
#define SFX_GLASS 35                 /* glass or crystal breaks */
#define SFX_ICE 36                   /* ice cracks */
#define SFX_FREEZE 37                /* water turns to ice */
#define SFX_ZAP 38                   /* green fire runs along metal */
#define SFX_SPLASH 39
#define SFX_WHOOSH 40                /* something big catches fire at once */
#define SFX_GATE 41                  /* a heavy gate slides open */
#define SFX_SOCKET 42                /* one of its three lights comes on */
#define SFX_LEVER 43
#define SFX_VALVE 44                 /* and water begins to run */
#define SFX_BELL 45                  /* pitch says which */
#define SFX_CHIRP 46                 /* a small enemy notices the hero */
#define SFX_CROAK 47                 /* a heavy one does */
#define SFX_FLUTTER 48               /* wings close by */
#define SFX_SKITTER 49               /* many hard legs */
#define SFX_SQUISH 50                /* something soft is hit */
#define SFX_BEAST_HURT 51
#define SFX_BEAST_DIES 52
#define SFX_SPAT 53                  /* an enemy spits something cold */
#define SFX_WARN 54                  /* a blow is about to fall: short, unmistakable */
#define SFX_ROAR 55                  /* a boss, pitch by size */
#define SFX_BOSS_HURT 56
#define SFX_BOSS_DIES 57
#define SFX_MAP 58                   /* paper unfolds */
#define SFX_SLURP 59                 /* the Damp drinks light */
#define SFX_CHOIR 60                 /* a single voice of the Cathedral; pitch says which */
#define SFX_WHISTLE 61               /* the train */
#define SFX_PUFF 62                  /* a second leap in the air: a puff of steam */
#define SFX_BURROW 63                /* through loose ground */
/* The cries of the seven bosses, one for each stratum's: SFX_CRY + 0 Old
 * Hundredweight, + 1 the Mother of Moths, + 2 the Weir, + 3 Tam Who Sat Down,
 * + 4 the Foreman, + 5 the Choir, + 6 Its Own Shape. Each lasts some seconds;
 * played when the boss appears and when it grows angrier, with pitch and loud
 * as for SFX_ROAR, which stays for the other large beasts. */
#define SFX_CRY 64                   /* 64..70 */
#define SFX_FIZZLE 71                /* a dash that cannot be: the flame chokes and sputters */
#define SFX_SMALL_DIES 72            /* a small beast, 0.5 s: a wet pop, a last breath, embers;
                                        pitched by its size (SFX_BEAST_DIES: large ones) */
#define SFX_BOILER 73                /* Old Hundredweight's end, 3.4 s: the whistle sticks and
                                        climbs, rivets fly, the plates shudder, then nothing
                                        (SFX_BLAST_BIG) */
#define SFX_WRECK 74                 /* after the bang, 4 s: plates and a wheel come down,
                                        steam, ticking */
#define SFX_BRAKES 75                /* the train locks its wheels and slides to a halt, 1.45 s:
                                        loud and unlike SFX_WARN, it says get off the rails */
#define SFXS 76

#endif
