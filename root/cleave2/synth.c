/* All sound; see synth.h.
 *
 * Signals are ints in which full scale is 2^27 (mix.h). A throat that speaks
 * is made at the full rate, because its s and t need it; everything else at
 * half of it: notes, effects, machines, the room and what one hears in it.
 * Notes and effects are pairs of sine waves of which one shakes the other,
 * which with few numbers gives anything from a flute to a bell.
 *
 * Music is a piece of up to eight layers (score.h). Each layer goes round by
 * itself; the game says which are heard (synth_layers), and each one fades in
 * or out on the piece's own clock, so that one that comes back is in time. A
 * layer that is silent strikes no notes and costs nothing. The four play in
 * the music too: they hum the notes of a layer, from the tables of
 * tools/hums.py, and in the song their throats sing recordings. The music
 * steps back while somebody speaks. */
#include "fx.h"
#include "plat.h"
#include "mix.h"
#include "voice.h"
#include "audio.h"
#include "world.h"
#include "score.h"
#include "synth.h"

#define NOTES 24                     /* that can sound at a time */
#define RUNS 16                      /* parts of effects, the same */
#define FULL_THROATS 2               /* throats that may speak at the full rate at once */

#define INDEX_ONE 20861              /* depth of a Tone that shakes by one radian */

/* What is left after a block when a sound halves in so many ms: the part that
 * goes, 32 fraction bits. */
#define HALF_IN(ms) (2147483647 / (ms) / 1000 * 5545)

#define UNIT28 268435456             /* 1 for envelopes */
#define NOTE_QUIET 5000              /* a Tone's level below which a dying note is let go: -66 dB */
#define LOUDEST 130000000            /* a little below full scale */
#define FADE_BLOCKS 500              /* a layer comes or goes in 2 s, unless the piece says */

/* An instrument. */
struct Sound {
  int ratio;                         /* pitch of the shaking tone, 256 = the same */
  int index0;                        /* how much it shakes, 1/100 radian: when */
  int index1;                        /* struck, and later */
  int dull;                          /* how fast it gets from one to the other */
  int attack;                        /* blocks */
  int decay;
  int sustain;                       /* 28 fraction bits */
  int release;
  int level;                         /* 4096 is full scale */
  int twin;                          /* 1/256 semitones between two of it, or 0 */
  int wobble;                        /* depth of its trembling, 1/256 semitones */
  int top;                           /* note above which it shakes less, an octave halving it */
};

static struct Sound sounds[SOUNDS] = {
  /* celesta */ {1024, 150, 6, HALF_IN(60), 1, HALF_IN(650), 0, HALF_IN(260), 300, 0, 0, 72},
  /* pizz */    {256, 240, 30, HALF_IN(40), 1, HALF_IN(150), 0, HALF_IN(80), 430, 0, 0, 79},
  /* harp */    {256, 170, 22, HALF_IN(160), 1, HALF_IN(380), 0, HALF_IN(200), 360, 0, 0, 84},
  /* box */     {1024, 160, 10, HALF_IN(120), 1, HALF_IN(520), 0, HALF_IN(300), 330, 0, 0, 79},
  /* pad */     {256, 35, 60, HALF_IN(900), 150, HALF_IN(3000), 190000000, HALF_IN(420), 110, 11, 7, 90},
  /* warm */    {128, 60, 90, HALF_IN(1500), 260, HALF_IN(4000), 200000000, HALF_IN(800), 130, 9, 5, 90},
  /* bass */    {256, 120, 28, HALF_IN(200), 2, HALF_IN(1300), 40000000, HALF_IN(140), 520, 0, 0, 60},
  /* glass */   {256, 10, 5, HALF_IN(400), 40, HALF_IN(3000), 210000000, HALF_IN(600), 210, 6, 0, 99},
  /* whistle */ {256, 5, 3, HALF_IN(200), 9, HALF_IN(2500), 220000000, HALF_IN(70), 230, 0, 22, 99},
  /* bell */    {896, 130, 6, HALF_IN(260), 1, HALF_IN(900), 0, HALF_IN(500), 330, 0, 0, 80},
  /* air */     {512, 4, 14, HALF_IN(900), 220, HALF_IN(3000), 200000000, HALF_IN(700), 80, 6, 10, 99},
  /* cello */   {256, 70, 130, HALF_IN(350), 70, HALF_IN(2500), 230000000, HALF_IN(350), 250, 0, 14, 72},
  /* flake */   {707, 90, 5, HALF_IN(30), 1, HALF_IN(140), 0, HALF_IN(100), 170, 0, 0, 90},
  /* piano */   {256, 110, 12, HALF_IN(400), 2, HALF_IN(1100), 0, HALF_IN(220), 340, 0, 0, 76},
  /* pulse */   {128, 260, 20, HALF_IN(50), 1, HALF_IN(140), 0, HALF_IN(80), 560, 0, 0, 60},
  /* tick */    {361, 200, 50, HALF_IN(10), 1, HALF_IN(25), 0, HALF_IN(20), 300, 0, 0, 99}
};

/* A note that sounds. */
struct Voice {
  struct Sound* sound;               /* 0 while it is free */
  struct Tone tone;
  int* wave;                         /* a wave of its own (a hum), or 0: two sines */
  int pitch;                         /* 1/256 semitones */
  int target;                        /* where it glides to */
  int bend;                          /* change of pitch per block while it glides */
  int bending;                       /* blocks of gliding still to come */
  int left;                          /* blocks until it is let go */
  int rising;                        /* blocks of its attack still to come */
  int level;                         /* envelope, 28 fraction bits */
  int loud;                          /* what that is multiplied with, Q28 of a Tone's level */
  int bright;                        /* how much it shakes against its instrument, Q12 */
  int layer;                         /* of the piece, whose loudness it follows */
  int age;
};

/* How the four hum, with the tables of tools/hums.py: they swell slowly, and
 * tremble, HALT hardly at all. */
#define HUM_GLIDE 14                 /* blocks a hum takes to glide to its next note */
static struct Sound hum_sounds[4] = {
  {256, 0, 0, HALF_IN(100), 18, HALF_IN(6000), 230000000, HALF_IN(140), 420, 0, 34, 99},
  {256, 0, 0, HALF_IN(100), 14, HALF_IN(4000), 220000000, HALF_IN(110), 400, 0, 26, 99},
  {256, 0, 0, HALF_IN(100), 8, HALF_IN(6000), 230000000, HALF_IN(90), 380, 0, 30, 99},
  {256, 0, 0, HALF_IN(100), 30, HALF_IN(9000), 240000000, HALF_IN(220), 460, 0, 8, 99}
};

/* A part of an effect. Pitches in semitones, 60 is the middle C. */
struct Part {
  int sound;                         /* CUE_, SOUND_ or AMB_ number */
  int delay;                         /* blocks */
  int time;
  int from;                          /* its pitch at both ends */
  int to;
  int ratio;                         /* as in struct Sound; 0: noise */
  int index0;                        /* 1/100 radian at both ends; of noise, how */
  int index1;                        /* wide it is, in percent of its frequency */
  int level;                         /* 4096 is full scale */
  int attack;                        /* blocks */
};

/* What is heard in a room when nothing happens: sounds of their own, which
 * an ambience plays now and then. */
#define AMB_TICK 100                 /* a clock far off */
#define AMB_TOCK 101
#define AMB_CREAK 102                /* a floor */
#define AMB_DRIP 103
#define AMB_BEE 104
#define AMB_CAR 105                  /* far away, passing */
#define AMB_GUST 106                 /* wind, in the snow */
#define AMB_LIFT 107                 /* a lift stops on another floor */
#define AMB_AHEM 108                 /* somebody clears their throat behind a door */
#define AMB_PAN 109                  /* a pan falls in somebody's kitchen */
#define AMB_KEY 110                  /* a key is pressed three rooms away */
#define AMB_CHAIR 111                /* a chair is moved */

static struct Part parts[] = {
  {CUE_JUMP, 0, 22, 76, 88, 0, 90, 60, 150, 4},
  {CUE_LAND, 0, 26, 45, 31, 256, 120, 0, 700, 1},
  {CUE_LAND, 0, 14, 74, 60, 0, 120, 120, 330, 1},
  {CUE_STEP, 0, 9, 80, 70, 0, 80, 100, 170, 1},
  {CUE_STEP, 0, 9, 50, 40, 256, 60, 0, 170, 1},
  {CUE_FIRE0, 0, 60, 91, 67, 363, 300, 20, 330, 1},
  {CUE_FIRE0, 0, 40, 110, 84, 0, 60, 60, 300, 1},
  {CUE_FIRE0, 0, 20, 55, 38, 256, 200, 0, 420, 1},
  {CUE_FIRE1, 0, 64, 86, 60, 363, 320, 20, 330, 1},
  {CUE_FIRE1, 0, 40, 105, 79, 0, 60, 60, 300, 1},
  {CUE_FIRE1, 0, 22, 50, 33, 256, 200, 0, 420, 1},
  {CUE_OPEN, 0, 170, 69, 69, 896, 120, 0, 260, 2},
  {CUE_OPEN, 10, 170, 76, 76, 896, 110, 0, 220, 2},
  {CUE_OPEN, 20, 200, 81, 81, 896, 100, 0, 180, 2},
  {CUE_OPEN, 0, 90, 66, 96, 0, 40, 25, 170, 40},
  {CUE_FIZZLE, 0, 60, 100, 60, 0, 90, 90, 420, 1},
  {CUE_FIZZLE, 0, 50, 62, 40, 707, 500, 100, 260, 1},
  {CUE_WARP, 0, 100, 58, 82, 0, 70, 40, 520, 45},
  {CUE_WARP, 0, 110, 38, 52, 256, 200, 40, 420, 40},
  {CUE_WARP, 30, 90, 81, 88, 896, 60, 0, 120, 20},
  {CUE_BUTTON_ON, 0, 18, 52, 45, 256, 160, 0, 560, 1},
  {CUE_BUTTON_ON, 14, 80, 72, 72, 1024, 120, 0, 260, 1},
  {CUE_BUTTON_ON, 26, 110, 79, 79, 1024, 120, 0, 260, 1},
  {CUE_BUTTON_OFF, 0, 16, 48, 43, 256, 160, 0, 460, 1},
  {CUE_BUTTON_OFF, 10, 90, 67, 65, 1024, 110, 0, 230, 1},
  {CUE_DOOR, 0, 130, 57, 64, 0, 60, 60, 260, 20},
  {CUE_DOOR, 0, 130, 33, 40, 128, 300, 200, 240, 12},
  {CUE_DOOR, 122, 30, 43, 31, 256, 160, 0, 520, 1},
  {CUE_GRAB, 0, 34, 67, 79, 512, 80, 20, 230, 3},
  {CUE_GRAB, 0, 12, 60, 50, 256, 120, 0, 260, 1},
  {CUE_DROP, 0, 34, 76, 64, 512, 80, 20, 210, 3},
  {CUE_THUD, 0, 30, 47, 34, 256, 160, 0, 700, 1},
  {CUE_THUD, 0, 12, 78, 66, 0, 100, 100, 300, 1},
  {CUE_FLUSH, 0, 90, 88, 76, 896, 90, 0, 170, 1},
  {CUE_FLUSH, 14, 90, 83, 71, 896, 90, 0, 170, 1},
  {CUE_FLUSH, 28, 110, 79, 67, 896, 90, 0, 170, 1},
  {CUE_FLUSH, 0, 130, 108, 90, 0, 40, 40, 130, 30},
  {CUE_DIE, 0, 330, 64, 21, 128, 520, 80, 460, 4},
  {CUE_DIE, 0, 300, 74, 40, 0, 120, 120, 300, 12},
  {CUE_DIE, 0, 60, 40, 24, 256, 200, 0, 700, 1},
  {CUE_PAD, 0, 80, 45, 72, 256, 220, 40, 480, 2},
  {CUE_PAD, 0, 90, 66, 94, 0, 50, 40, 380, 24},
  {CUE_TICK, 0, 10, 93, 90, 512, 120, 0, 190, 1},
  {CUE_TICK, 0, 5, 104, 104, 0, 60, 60, 160, 1},
  {CUE_LIT, 0, 120, 76, 76, 1024, 130, 0, 260, 1},
  {CUE_LIT, 22, 160, 83, 83, 1024, 130, 0, 260, 1},
  {CUE_UNLIT, 0, 90, 83, 83, 1024, 90, 0, 170, 1},
  {CUE_UNLIT, 22, 120, 74, 74, 1024, 90, 0, 170, 1},
  {CUE_DONE, 0, 260, 65, 65, 896, 130, 0, 280, 1},
  {CUE_DONE, 28, 260, 69, 69, 896, 130, 0, 260, 1},
  {CUE_DONE, 56, 260, 72, 72, 896, 130, 0, 260, 1},
  {CUE_DONE, 84, 420, 77, 77, 896, 130, 0, 260, 1},
  {CUE_TOOL, 0, 170, 69, 69, 1024, 120, 0, 240, 1},
  {CUE_TOOL, 24, 170, 74, 74, 1024, 120, 0, 240, 1},
  {CUE_TOOL, 48, 170, 76, 76, 1024, 120, 0, 240, 1},
  {CUE_TOOL, 72, 330, 81, 81, 1024, 120, 0, 260, 1},
  {CUE_GONE, 0, 140, 91, 106, 0, 30, 30, 260, 20},
  {CUE_GONE, 0, 120, 74, 88, 707, 120, 10, 170, 10},
  {CUE_DENIED, 0, 24, 45, 45, 256, 320, 300, 250, 1},
  {CUE_DENIED, 32, 30, 42, 42, 256, 320, 300, 250, 1},
  /* Growing and shrinking: one gesture, down or up, deep enough to be felt. */
  {CUE_GROW, 0, 130, 52, 28, 256, 170, 40, 560, 30},
  {CUE_GROW, 10, 150, 40, 26, 256, 60, 20, 520, 50},
  {CUE_GROW, 0, 120, 86, 60, 0, 60, 40, 240, 25},
  {CUE_SHRINK, 0, 130, 28, 52, 256, 40, 170, 560, 30},
  {CUE_SHRINK, 10, 150, 26, 40, 256, 20, 60, 520, 50},
  {CUE_SHRINK, 0, 120, 60, 86, 0, 40, 60, 240, 25},
  /* The world tips: a swell of air that turns over, and a low groan. */
  {CUE_TURN, 0, 150, 58, 72, 0, 50, 70, 300, 70},
  {CUE_TURN, 60, 110, 72, 58, 0, 40, 50, 230, 20},
  {CUE_TURN, 0, 170, 38, 31, 128, 220, 80, 400, 60},
  /* Time stops: the room goes dry (synth_effect), a glass harmonica. */
  {CUE_HELD, 0, 420, 79, 79, 256, 8, 4, 330, 30},
  {CUE_HELD, 6, 420, 86, 86, 256, 6, 3, 210, 40},
  {CUE_HELD, 0, 360, 67, 67, 256, 10, 4, 150, 50},
  {CUE_LET_GO, 0, 170, 86, 79, 256, 8, 4, 250, 4},
  {CUE_LET_GO, 8, 190, 79, 74, 256, 8, 4, 210, 4},
  {CUE_LET_GO, 0, 70, 92, 72, 0, 40, 60, 130, 10},
  /* One becomes two, which part in pitch and in time; and the other way. */
  {CUE_FORK, 0, 70, 72, 72, 1024, 110, 10, 260, 1},
  {CUE_FORK, 28, 130, 72, 76, 1024, 100, 10, 230, 1},
  {CUE_FORK, 46, 130, 72, 67, 1024, 100, 10, 230, 1},
  {CUE_JOIN, 0, 90, 76, 72, 1024, 100, 10, 220, 1},
  {CUE_JOIN, 16, 74, 67, 72, 1024, 100, 10, 220, 1},
  {CUE_JOIN, 90, 180, 72, 72, 1024, 120, 8, 280, 1},
  /* Through the other one's eyes: two that cross. */
  {CUE_SWAP, 0, 80, 67, 79, 512, 90, 20, 220, 10},
  {CUE_SWAP, 0, 80, 79, 67, 512, 90, 20, 220, 10},
  {CUE_SWAP, 0, 80, 70, 90, 0, 40, 40, 170, 30},
  /* A bench, a breath. */
  {CUE_SIT, 0, 30, 48, 44, 361, 260, 80, 300, 2},
  {CUE_SIT, 10, 60, 55, 51, 361, 220, 160, 150, 6},
  {CUE_SIT, 40, 260, 76, 64, 0, 70, 70, 150, 90},
  /* Everything loses its weight: a great machine runs down and stops, and the
   * air it moved settles. Then it comes back, softly: the same, going up. */
  {CUE_HUSH, 0, 700, 41, 24, 256, 140, 30, 520, 6},
  {CUE_HUSH, 0, 600, 53, 36, 512, 60, 10, 220, 6},
  {CUE_HUSH, 0, 500, 72, 53, 0, 50, 40, 200, 30},
  {CUE_HUSH, 150, 600, 96, 89, 256, 6, 2, 60, 200},
  {CUE_WEIGHT, 0, 650, 24, 41, 256, 30, 120, 420, 420},
  {CUE_WEIGHT, 40, 600, 36, 53, 512, 10, 50, 180, 420},
  {CUE_WEIGHT, 100, 400, 55, 67, 0, 40, 50, 120, 300},
  {SOUND_MOVE, 0, 12, 86, 86, 1024, 80, 0, 150, 1},
  {SOUND_PICK, 0, 60, 81, 81, 1024, 110, 0, 220, 1},
  {SOUND_PICK, 16, 90, 88, 88, 1024, 110, 0, 220, 1},
  {SOUND_BACK, 0, 60, 81, 81, 1024, 90, 0, 190, 1},
  {SOUND_BACK, 16, 80, 74, 74, 1024, 90, 0, 190, 1},
  {SOUND_CARD, 0, 90, 90, 58, 0, 50, 60, 300, 30},
  {SOUND_CARD, 0, 110, 57, 38, 256, 120, 20, 300, 10},
  {SOUND_IRIS, 0, 100, 58, 90, 0, 60, 40, 260, 60},
  {SOUND_IRIS, 0, 120, 45, 57, 256, 60, 20, 240, 40},
  {SOUND_WAKE, 0, 700, 65, 65, 896, 90, 0, 300, 2},
  {SOUND_WAKE, 0, 800, 53, 53, 256, 40, 60, 300, 120},
  {SOUND_WAKE + 1, 0, 700, 69, 69, 896, 90, 0, 300, 2},
  {SOUND_WAKE + 1, 0, 800, 57, 57, 256, 40, 60, 300, 120},
  {SOUND_WAKE + 2, 0, 700, 72, 72, 896, 90, 0, 300, 2},
  {SOUND_WAKE + 2, 0, 800, 60, 60, 256, 40, 60, 300, 120},
  {SOUND_WAKE + 3, 0, 800, 77, 77, 896, 90, 0, 300, 2},
  {SOUND_WAKE + 3, 0, 900, 65, 65, 256, 40, 60, 300, 120},
  {SOUND_PENCIL, 0, 24, 106, 104, 0, 30, 30, 150, 4},
  {SOUND_PENCIL, 34, 18, 107, 105, 0, 30, 30, 120, 3},
  {SOUND_PENCIL, 62, 36, 105, 103, 0, 30, 30, 140, 6},
  {SOUND_LAMP, 0, 6, 96, 90, 0, 80, 80, 260, 1},
  {SOUND_LAMP, 0, 12, 60, 55, 361, 220, 40, 220, 1},
  /* A line of the log is found: far away, a teletype types three letters,
   * and its bell says that the line is whole. */
  {SOUND_LINE, 0, 4, 98, 96, 0, 60, 60, 110, 1},
  {SOUND_LINE, 0, 6, 86, 84, 361, 300, 60, 70, 1},
  {SOUND_LINE, 24, 4, 99, 97, 0, 60, 60, 100, 1},
  {SOUND_LINE, 24, 6, 87, 85, 361, 300, 60, 64, 1},
  {SOUND_LINE, 41, 4, 97, 95, 0, 60, 60, 110, 1},
  {SOUND_LINE, 41, 6, 85, 83, 361, 300, 60, 70, 1},
  {SOUND_LINE, 70, 300, 88, 88, 896, 70, 3, 60, 1},
  /* A keepsake goes into a pocket: a tiny clink, cloth, and the first two
   * notes of the tune of the four, high and soft, as one remembers a thing. */
  {SOUND_KEEP, 0, 5, 100, 98, 707, 90, 10, 90, 1},
  {SOUND_KEEP, 6, 18, 69, 62, 0, 80, 80, 230, 3},
  {SOUND_KEEP, 6, 14, 50, 46, 256, 90, 10, 160, 2},
  {SOUND_KEEP, 40, 200, 81, 81, 1024, 110, 6, 70, 2},
  {SOUND_KEEP, 90, 300, 86, 86, 1024, 110, 6, 64, 2},
  /* Somewhere a way is open now: three soft notes that rise, and air. */
  {SOUND_ARCH, 0, 160, 72, 72, 256, 8, 4, 120, 30},
  {SOUND_ARCH, 25, 180, 77, 77, 256, 8, 4, 110, 35},
  {SOUND_ARCH, 50, 260, 81, 81, 256, 8, 4, 100, 45},
  {SOUND_ARCH, 0, 220, 70, 86, 0, 40, 40, 50, 150},
  /* Not enough: the plate gives a little, a dull thud and a wooden "no" that
   * falls, politely. */
  {SOUND_TOO_SMALL, 0, 12, 50, 47, 256, 140, 30, 220, 1},
  {SOUND_TOO_SMALL, 14, 32, 64, 64, 361, 90, 20, 80, 2},
  {SOUND_TOO_SMALL, 40, 44, 60, 59, 361, 90, 20, 70, 2},
  /* A thread at its post: the first bar of its part, plucked, very soft
   * (beats of 600 ms). IDLE: the upbeat and D C Bb; YIELD: its first answer;
   * SPIN: its wheel's first turn; HALT: one deep note. */
  {SOUND_POST, 0, 140, 69, 69, 256, 150, 20, 120, 1},
  {SOUND_POST, 150, 140, 74, 74, 256, 150, 20, 130, 1},
  {SOUND_POST, 300, 140, 72, 72, 256, 150, 20, 120, 1},
  {SOUND_POST, 450, 280, 70, 70, 256, 150, 20, 120, 1},
  {SOUND_POST + 1, 0, 140, 79, 79, 256, 150, 20, 110, 1},
  {SOUND_POST + 1, 150, 260, 76, 76, 256, 150, 20, 100, 1},
  {SOUND_POST + 2, 0, 70, 65, 65, 256, 150, 20, 110, 1},
  {SOUND_POST + 2, 75, 70, 70, 70, 256, 150, 20, 100, 1},
  {SOUND_POST + 2, 150, 70, 74, 74, 256, 150, 20, 110, 1},
  {SOUND_POST + 2, 225, 70, 72, 72, 256, 150, 20, 100, 1},
  {SOUND_POST + 2, 300, 70, 70, 70, 256, 150, 20, 105, 1},
  {SOUND_POST + 2, 375, 120, 69, 69, 256, 150, 20, 100, 1},
  {SOUND_POST + 3, 0, 500, 46, 46, 256, 180, 30, 170, 1},
  {SOUND_POST + 3, 0, 420, 58, 58, 256, 120, 20, 90, 1},
  /* The station's bell while time stands: the clapper knocks, a small dry
   * thud, and of the bell only the ghost of its pitch, gone at once; the
   * room never hears it (effects() keeps it apart from the echo). */
  {SOUND_BELL_STILL, 0, 5, 88, 84, 0, 60, 60, 420, 1},
  {SOUND_BELL_STILL, 0, 9, 52, 47, 256, 160, 0, 320, 1},
  {SOUND_BELL_STILL, 1, 14, 81, 81, 362, 80, 20, 90, 1},
  /* Rung for real: two strokes of a brass bell (A, with the sidebands of a
   * ratio of 1.41 that no string has), the clapper's clank, and the octave
   * below that a bell's body hums; the hall gives it its echo. */
  {SOUND_BELL, 0, 450, 81, 81, 362, 260, 30, 260, 1},
  {SOUND_BELL, 0, 550, 69, 69, 256, 40, 10, 140, 2},
  {SOUND_BELL, 0, 8, 100, 96, 0, 40, 40, 160, 1},
  {SOUND_BELL, 110, 450, 81, 81, 362, 240, 30, 225, 1},
  {SOUND_BELL, 110, 550, 69, 69, 256, 40, 10, 120, 2},
  {SOUND_BELL, 110, 8, 100, 96, 0, 40, 40, 140, 1},
  {AMB_TICK, 0, 7, 92, 91, 361, 260, 120, 150, 1},
  {AMB_TOCK, 0, 8, 88, 87, 361, 260, 120, 150, 1},
  {AMB_CREAK, 0, 110, 51, 53, 181, 420, 330, 120, 40},
  {AMB_CREAK, 40, 70, 54, 52, 181, 380, 300, 90, 20},
  {AMB_DRIP, 0, 12, 84, 96, 256, 10, 0, 170, 1},
  {AMB_DRIP, 22, 22, 93, 99, 256, 5, 0, 60, 1},
  {AMB_BEE, 0, 520, 57, 55, 256, 260, 230, 70, 220},
  {AMB_CAR, 0, 1600, 52, 47, 0, 60, 60, 150, 760},
  {AMB_CAR, 0, 1600, 34, 30, 256, 120, 80, 90, 760},
  {AMB_GUST, 0, 900, 62, 69, 0, 60, 80, 170, 420},
  /* A lift two floors away: the cabin settles with a thud, the bell, the doors. */
  {AMB_LIFT, 0, 40, 38, 33, 256, 140, 20, 150, 4},
  {AMB_LIFT, 30, 260, 88, 88, 896, 70, 4, 70, 1},
  {AMB_LIFT, 70, 300, 84, 84, 896, 70, 4, 60, 1},
  {AMB_LIFT, 160, 220, 57, 60, 0, 40, 30, 45, 60},
  /* Behind a door, somebody clears their throat: breath, then a low hm, hm. */
  {AMB_AHEM, 0, 14, 62, 60, 0, 70, 70, 70, 3},
  {AMB_AHEM, 8, 24, 47, 45, 256, 230, 120, 120, 4},
  {AMB_AHEM, 46, 30, 46, 43, 256, 230, 120, 110, 4},
  /* A pan on a stone floor, far off: the clang, a bounce, the ring. */
  {AMB_PAN, 0, 90, 74, 73, 707, 260, 30, 150, 1},
  {AMB_PAN, 0, 6, 96, 94, 0, 60, 60, 120, 1},
  {AMB_PAN, 38, 60, 75, 74, 707, 200, 20, 90, 1},
  {AMB_PAN, 70, 160, 86, 85, 917, 90, 6, 40, 1},
  /* One key, three rooms away: down and up. */
  {AMB_KEY, 0, 3, 99, 97, 0, 50, 50, 90, 1},
  {AMB_KEY, 18, 3, 96, 94, 0, 50, 50, 60, 1},
  /* A chair: a creak, and its feet on concrete. */
  {AMB_CHAIR, 0, 60, 53, 56, 181, 380, 300, 60, 15},
  {AMB_CHAIR, 30, 110, 55, 52, 0, 60, 60, 70, 40},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

/* A part that sounds. */
struct Run {
  struct Part* part;                 /* 0 while it is free */
  int age;
  int loud;                          /* 0..255 */
  int shift;                         /* 1/256 semitones, so that no two are alike */
  int size;                          /* -2..2: an octave down and twice as long per step */
  struct Tone tone;
  struct Pole band;
};

/* A room: its echo, and what one hears in it. */
struct RoomKind {
  int delay[4];                      /* samples at half the rate */
  int gain;                          /* 15 fraction bits */
  int damp;
  int wet;                           /* how loud the echo is heard, 12 fraction bits */
  int bed;                           /* a steady noise: BED_ */
  int bed_hz;                        /* where it sits */
  int bed_level;                     /* 0..4096 */
};
#define BED_NONE 0
#define BED_FAN 1                    /* steady, with a hum of its blades */
#define BED_WIND 2                   /* wanders in pitch and strength */
#define BED_BREATH 3                 /* swells and sinks, slowly */
#define BED_MAINS 4                  /* a fan and the hum of the mains */

static struct RoomKind rooms[ROOMS] = {
  /* halls */   {{787, 1031, 1361, 1777}, 26500, 17000, 4096, BED_NONE, 0, 0},
  /* hotel */   {{331, 467, 593, 701}, 21000, 9000, 3000, BED_NONE, 0, 0},
  /* wheel */   {{613, 829, 1061, 1301}, 24500, 23000, 3600, BED_FAN, 520, 46},
  /* station */ {{1103, 1409, 1693, 2011}, 28700, 9500, 4600, BED_NONE, 0, 0},
  /* snow */    {{1103, 1409, 1693, 2011}, 28000, 8500, 4300, BED_WIND, 620, 60},
  /* kernel */  {{193, 257, 349, 431}, 20500, 25000, 3300, BED_MAINS, 900, 36},
  /* hub */     {{1291, 1567, 1823, 2039}, 30200, 15500, 5200, BED_BREATH, 330, 140}
};

/* Sounds of a room that come now and then, by chance: each between `least`
 * and `most` blocks after the last one. They say that somebody is there. */
struct Event {
  int room;
  int sound;
  int least;
  int most;
  int loud;
};
static struct Event events[] = {
  {ROOM_HOTEL, AMB_TICK, 250, 250, 70},
  {ROOM_HOTEL, AMB_CREAK, 4000, 11000, 120},
  {ROOM_HOTEL, AMB_LIFT, 15000, 45000, 150},
  {ROOM_HOTEL, AMB_AHEM, 22000, 60000, 140},
  {ROOM_WHEEL, AMB_DRIP, 700, 2600, 150},
  {ROOM_WHEEL, AMB_BEE, 3000, 9000, 160},
  {ROOM_WHEEL, AMB_PAN, 30000, 75000, 170},
  {ROOM_STATION, AMB_DRIP, 60000, 90000, 110},
  {ROOM_KERNEL, AMB_CAR, 10000, 22000, 170},
  {ROOM_KERNEL, AMB_KEY, 7500, 30000, 120},
  {ROOM_KERNEL, AMB_CHAIR, 25000, 60000, 140},
  {ROOM_SNOW, AMB_GUST, 1500, 4000, 200},
  {-1, 0, 0, 0, 0}
};
#define EVENTS 16

static int sine[WAVE_SIZE];
static int pitch_table[49];          /* steps of an octave, from note 96 on */

static struct Voice voices[NOTES];
static struct Run runs[RUNS];

/* Machines. */
static struct Tone hum_tone[HUMS][2];
static struct Pole hum_band[HUMS];
static int hum_near[HUMS];
static int hum_level[HUMS];

/* The room. */
static struct Room room;
static int room_kind = -1;
static int room_wet;                 /* where the loudness of the echo is, 12 fraction bits */
static int dry;                      /* blocks left during which the room is not heard */
static int event_at[EVENTS];         /* block of each event's next turn */
static struct Tone bed_tone;         /* its level is that of the noise; the rest is the mains */
static struct Pole bed_band;
static int bed_level;
static int bed_mains;                /* loudness of the hum of the mains */
static int ambience = AMBIENCE_BED | AMBIENCE_EVENTS;

/* The four throats. */
static struct Throat throat[THROATS];
static int loudness[THROATS];
static int speaking[THROATS];        /* says a line of the script */
static int throat_layer[THROATS];    /* layer of the piece it sings in, or -1 */
static int throat_loud[THROATS];     /* how loud it sings, 256 = as it speaks */

static struct VoiceFile* recordings;
static struct MusicFile* music;
static struct Hums* hum_file;        /* in voice.dat, or 0 */
static struct Voice* humming[THROATS];   /* the note each one hums, if it still does */
static int hum_loudness[THROATS];

/* The piece. */
struct Cursor {
  struct Note* next;                 /* the next note of its layer */
  int left;                          /* notes after that in this round */
  int now;                           /* blocks into the round */
  int done;                          /* it played once and does not go round */
};
static struct Piece* piece;          /* being played, or 0 */
static struct Cursor cursor[TRACKS];
static int layer_goal[TRACKS];       /* 0 or 4096 */
static int layer_gain[TRACKS];       /* where each layer's loudness is */
static int layer_step;               /* by how much that moves in a block */
static int wanted = -1;              /* layers the game asked for, -1: the piece's own */
static int now;                      /* blocks since the piece began */
static int wait;                     /* blocks of silence before it */
static int after;                    /* piece number that follows then */

static int voice_gain;               /* 12 fraction bits */
static int music_gain;
static int effect_gain;
static int duck = 4096;              /* music steps back while somebody speaks */
static int press = 4096;             /* everything does when it is too loud */
static int seed = 777;
static unsigned chance = 20261225;
static int last_half;
static int tick;                     /* blocks made */

/* Phase step at half the rate for a pitch in 1/256 semitones. */
static int pitch_step(int p){
  p = fx_clamp(p, 0, 127 * 256);
  int octave = p / 3072;
  int in = p - octave * 3072;
  int i = in >> 6;
  int v = pitch_table[i] + ((pitch_table[i+1] - pitch_table[i]) >> 6) * (in & 63);
  return octave > 8 ? v << (octave - 8) : v >> (8 - octave);
}

/* A random number of 0..n-1. */
static int pick(int n){ return (int)((fx_rand(&chance) >> 8) % (unsigned)n); }

int synth_init(void){
  int bytes = 0;
  recordings = (struct VoiceFile*)plat_map_file("/cleave2/data/voice.dat", &bytes);
  if (!recordings || recordings->magic != VOICE_MAGIC) return -1;
  music = (struct MusicFile*)plat_map_file("/cleave2/data/music.dat", &bytes);
  if (!music || music->magic != MUSIC_MAGIC) return -1;
  if (recordings->hums) hum_file = (struct Hums*)((char*)recordings + recordings->hums);
  voice_init();
  for (int i = 0; i < WAVE_SIZE; i++) sine[i] = fx_sin(i * 64) / 32769;
  /* 2093 Hz at half the rate, then up by 48ths of an octave. */
  int v = 719150878;
  for (int i = 0; i < 49; i++){
    pitch_table[i] = v;
    v += MULH(v, 62471733);
  }
  for (int i = 0; i < THROATS; i++){
    voice_shape(&throat[i], i);
    throat[i].seed = 4321 * (i + 1);
    throat_layer[i] = -1;
  }
  synth_room(ROOM_HALLS);
  synth_levels(6, 6, 6);
  return 0;
}

void synth_levels(int voice, int m, int effects){
  /* In percent of what everything was balanced at. */
  static int percent[9] = {0, 6, 16, 30, 48, 72, 100, 120, 140};
  voice_gain = percent[voice] * 1950 / 100;
  music_gain = percent[m] * 7300 / 100;
  effect_gain = percent[effects] * 7600 / 100;
}

/* ---- Throats ----------------------------------------------------------- */

/* How loud each throat is against IDLE's, 12 fraction bits, and how much of it
 * the room hears. HALT, whose words come slowly with gaps between them, gets
 * least: the echo of one word hid the first sound of the next (a speech
 * recogniser heard "us" for "just" and "who" for "to"), and so did a low pass
 * that was to make it sound as if through ice. Its distance is in its pace and
 * in the large room it speaks in. */
static int throat_gain[THROATS] = {4096, 4300, 3900, 4600};
static int throat_send[THROATS] = {900, 1100, 900, 450};


/* Let a throat say or sing recording n; layer is that of the music it sings
 * in, or -1 for a line of the script; half makes it sing at half the rate
 * whatever the recording says. A throat that does not speak at the full rate
 * where FULL_THROATS already do makes it at half. */
static void utter(int n, int layer, int half, int loud){
  if (n < 0 || n >= recordings->count) return;
  struct Recording* r = &recordings->recording[n];
  int who = r->who & 3;
  half |= r->half;
  int full = 0;
  for (int i = 0; i < THROATS; i++) if (i != who && voice_busy(&throat[i]) && !throat[i].half) full++;
  if (full >= FULL_THROATS) half = 1;
  throat[who].seed = 12345 + n;
  voice_say(&throat[who], (unsigned char*)recordings + r->at, r->frames, half);
  speaking[who] = layer < 0;
  throat_layer[who] = layer;
  throat_loud[who] = loud;
}

void synth_say(int line){
  if (line < 0 || line >= recordings->lines) return;
  utter(line, -1, 0, 256);
}

void synth_hush(void){
  for (int i = 0; i < THROATS; i++) if (speaking[i]) voice_hush(&throat[i]);
}

int synth_loudness(int who){ return fx_max(loudness[who & 3], hum_loudness[who & 3]); }

/* ---- Notes ------------------------------------------------------------- */

/* How much less a note shakes the higher it is above its instrument's top,
 * so that nothing it makes goes past what the half rate can hold. */
static int brightness(struct Sound* s, int pitch){
  int over = pitch / 256 - s->top;
  if (over <= 0) return 4096;
  if (over >= 36) return 512;
  return 4096 * 12 / (12 + over * 2);
}

/* Give a note to a free voice, or to the one that would be missed least: one
 * that has been let go and is quietest. bend is how far it glides over its
 * time, wave its own wave or 0 for the instrument's two sines. */
static struct Voice* strike(struct Sound* s, int pitch, int loud, int time, int bend, int layer, int* wave){
  struct Voice* v = &voices[0];
  for (int i = 0; i < NOTES; i++){
    if (!voices[i].sound){
      v = &voices[i];
      break;
    }
    /* None free: the one that is missed least. */
    if (voices[i].left <= 0 && (v->left > 0 || voices[i].level < v->level)) v = &voices[i];
  }
  v->sound = s;
  v->wave = wave;
  v->pitch = pitch;
  v->target = pitch + bend;
  v->bend = 0;
  v->bending = 0;
  if (bend && time > 0){
    v->bend = bend / time;
    v->bending = time;
  }
  v->left = time;
  v->rising = s->attack;
  v->level = 0;
  v->loud = s->level * loud / 255 << 16;
  v->bright = brightness(s, pitch);
  v->layer = layer;
  v->age = fx_rand(&chance) & 255;
  v->tone.level = 0;
  v->tone.phase = 0;
  v->tone.mphase = 0;
  v->tone.depth = (s->index0 * INDEX_ONE / 100 * (128 + (loud >> 1)) >> 8) * v->bright >> 12;
  return v;
}

/* The table of a throat's hum nearest to a pitch. */
static int* hum_table(int who, int pitch){
  int best = 0;
  for (int k = 1; k < HUM_TABLES; k++){
    if (fx_abs(hum_file->pitch[who * HUM_TABLES + k] - pitch) < fx_abs(hum_file->pitch[who * HUM_TABLES + best] - pitch)) best = k;
  }
  return hum_file->wave + (who * HUM_TABLES + best) * HUM_WAVE;
}

/* One of the four hums a note of a layer. A hum that still sounds glides to
 * it, as a voice would, instead of beginning again. */
static void hum(int who, int pitch, int loud, int time, int layer){
  if (!hum_file) return;
  struct Sound* s = &hum_sounds[who];
  struct Voice* v = humming[who];
  if (v && v->sound == s && v->level > UNIT28 / 8){
    v->target = pitch;
    v->bend = (pitch - v->pitch) / HUM_GLIDE;
    v->bending = HUM_GLIDE;
    v->left = time;
    v->wave = hum_table(who, pitch);
    v->layer = layer;
    v->loud = s->level * loud / 255 << 16;
    return;
  }
  humming[who] = strike(s, pitch, loud, time, 0, layer, hum_table(who, pitch));
}

/* Add all notes to out. */
static void notes(int* out){
  for (int i = 0; i < NOTES; i++){
    struct Voice* v = &voices[i];
    struct Sound* s = v->sound;
    if (!s) continue;
    if (v->rising > 0){
      v->level += (UNIT28 - v->level) / v->rising;
      v->rising--;
    } else if (v->left > 0) v->level -= MULH(v->level - s->sustain, s->decay);
    if (v->left > 0) v->left--;
    else {
      v->rising = 0;
      v->level -= MULH(v->level, s->release);
    }
    if (v->level < UNIT28 / 700 && !v->rising){
      v->sound = 0;
      continue;
    }
    int goal = MULH(v->level, v->loud);
    if (v->layer >= 0) goal = (goal >> 12) * layer_gain[v->layer];
    /* Dying away or faded out, and too quiet to be missed. */
    if (goal < NOTE_QUIET && !v->rising && (v->left <= 0 || !s->sustain || (v->layer >= 0 && !layer_gain[v->layer]))){
      v->sound = 0;
      continue;
    }
    if (v->bending > 0){
      v->pitch += v->bend;
      if (--v->bending == 0) v->pitch = v->target;
    }
    int p = v->pitch;
    if (s->wobble) p += MULH(fx_sin(v->age * 1376), s->wobble << 2);
    v->age++;
    v->tone.step = pitch_step(p);
    v->tone.mstep = fx_mul16(v->tone.step, s->ratio << 8);
    v->tone.depth -= MULH(v->tone.depth - (s->index1 * INDEX_ONE / 100 * v->bright >> 12), s->dull);
    v->tone.slope = (goal - v->tone.level) / HALF_BLOCK;
    if (v->wave){
      mix_wave(out, HALF_BLOCK, &v->tone, v->wave);
      for (int who = 0; who < THROATS; who++) if (s == &hum_sounds[who]) hum_loudness[who] = fx_min(goal >> 13, 255);
    } else mix_tone(out, HALF_BLOCK, &v->tone, sine);
  }
}

/* A note of the score, in layer k. */
static void play(struct Note* n, int k){
  int pitch = n->pitch * 256 + (n->shift - 128) * 4;
  if (n->sound >= SING){
    /* The song's recordings follow the lines of the script in voice.dat, so
     * that file alone says where they begin, however often it is made again. */
    utter(recordings->lines + n->pitch + 256 * n->shift, k, n->bend == SING_HALF, n->loud);
    return;
  }
  if (n->sound >= HUM){
    hum((n->sound - HUM) & 3, pitch, n->loud, n->time, k);
    return;
  }
  if (n->sound >= SOUNDS) return;
  struct Sound* s = &sounds[n->sound];
  int bend = (n->bend - 128) * 256;
  if (s->twin){
    strike(s, pitch - s->twin, n->loud, n->time, bend, k, 0);
    strike(s, pitch + s->twin, n->loud, n->time, bend, k, 0);
  } else strike(s, pitch, n->loud, n->time, bend, k, 0);
}

/* Set a cursor to the beginning of its layer, or to block `from` of it. */
static void rewind(struct Cursor* c, struct Track* t, int from){
  c->next = music->note + t->first;
  c->left = t->count;
  c->now = from;
  c->done = 0;
  while (c->left > 0 && c->next->at < from){
    c->next++;
    c->left--;
  }
}

/* Begin piece n with the layers the game asked for, or else its own. */
static void begin_piece(int n){
  piece = 0;
  now = 0;
  if (n < 1 || n >= PIECES || !music->piece[n].tracks) return;
  piece = &music->piece[n];
  int mask = wanted >= 0 ? wanted : piece->on;
  layer_step = 4096 / (piece->fade > 0 ? piece->fade : FADE_BLOCKS) + 1;
  for (int k = 0; k < TRACKS; k++){
    layer_goal[k] = mask >> k & 1 ? 4096 : 0;
    layer_gain[k] = layer_goal[k];
    if (k < piece->tracks) rewind(&cursor[k], &piece->track[k], 0);
  }
}

void synth_music(int n){
  /* Let go of everything; the new piece begins when it has died away, or at
   * once if it has to keep time with what is seen (its lead is 0). */
  for (int i = 0; i < NOTES; i++) voices[i].left = 0;
  for (int i = 0; i < THROATS; i++){
    if (throat_layer[i] >= 0 && !speaking[i]) voice_hush(&throat[i]);
    throat_layer[i] = -1;
    humming[i] = 0;
  }
  piece = 0;
  now = 0;
  after = n;
  wanted = -1;
  wait = n >= 1 && n < PIECES && music->piece[n].tracks ? music->piece[n].lead + 1 : 110;
}

void synth_layers(int mask){
  wanted = mask;
  if (!piece) return;
  for (int k = 0; k < TRACKS; k++) layer_goal[k] = mask >> k & 1 ? 4096 : 0;
}

int synth_music_blocks(void){ return now; }

/* Go on with the piece by one block. */
static void conduct(void){
  if (wait > 0){
    if (--wait == 0) begin_piece(after);
    return;
  }
  if (!piece) return;
  int going = 0;
  for (int k = 0; k < piece->tracks; k++){
    struct Track* t = &piece->track[k];
    struct Cursor* c = &cursor[k];
    if (layer_gain[k] < layer_goal[k]) layer_gain[k] = fx_min(layer_gain[k] + layer_step, layer_goal[k]);
    else if (layer_gain[k] > layer_goal[k]) layer_gain[k] = fx_max(layer_gain[k] - layer_step, layer_goal[k]);
    if (c->done) continue;
    going = 1;
    int heard = layer_gain[k] > 0 || layer_goal[k] > 0;
    while (c->left > 0 && c->next->at <= c->now){
      struct Note* n = c->next++;
      c->left--;
      if (heard) play(n, k);
    }
    if (++c->now >= t->blocks){
      if (t->again < 0) c->done = 1;
      else rewind(c, t, t->again);
    }
  }
  if (going) now++;
}

/* ---- Effects ----------------------------------------------------------- */

/* Whether a sound is made by a body, and so follows its size. */
static int bodily(int sound){
  return sound == CUE_JUMP || sound == CUE_LAND || sound == CUE_STEP || sound == CUE_DOOR || sound == CUE_GRAB ||
    sound == CUE_DROP || sound == CUE_THUD || sound == CUE_BUTTON_ON || sound == CUE_BUTTON_OFF || sound == CUE_PAD ||
    sound == CUE_SIT;
}

void synth_effect(int sound, int loud, int size){
  int shift = (int)(fx_rand(&chance) & 127) - 64;
  /* Tunes and signs stay as they are, whoever hears them. */
  if (!bodily(sound)) size = 0;
  if (sound == CUE_STEP) shift *= 4;
  /* Only what is struck varies; tunes stay in tune. */
  else if (sound != CUE_LAND && sound != CUE_THUD && sound != CUE_JUMP) shift = 0;
  if (sound == CUE_HELD) dry = 90;
  size = fx_clamp(size, -2, 2);
  for (struct Part* l = parts; l->sound; l++){
    if (l->sound != sound) continue;
    struct Run* r = 0;
    int oldest = -1;
    for (int i = 0; i < RUNS; i++){
      if (!runs[i].part){
        r = &runs[i];
        break;
      }
      int over = runs[i].age * 256 / (runs[i].part->delay + runs[i].part->time);
      if (over > oldest){
        oldest = over;
        r = &runs[i];
      }
    }
    r->part = l;
    r->age = 0;
    r->loud = loud;
    r->shift = shift;
    r->size = size;
    r->tone.phase = 0;
    r->tone.mphase = 0;
    r->tone.level = 0;
    r->band.y1 = 0;
    r->band.y2 = 0;
  }
}

/* A length of an effect for somebody of this size. */
static int sized(int blocks, int size){
  return size >= 0 ? blocks << size : blocks >> -size;
}

/* Add all effects to out, except what the room must not hear (the bell
 * that does not sound while time stands), which goes to apart; returns
 * whether anything did. apart is cleared here, when the first of it comes. */
static int effects(int* out, int* apart){
  int buf[HALF_BLOCK];
  int used = 0;
  for (int i = 0; i < RUNS; i++){
    struct Run* r = &runs[i];
    struct Part* l = r->part;
    if (!l) continue;
    int time = fx_max(sized(l->time, r->size), 2);
    int t = r->age++ - sized(l->delay, r->size);
    if (t < 0) continue;
    if (t > time){
      r->part = 0;
      continue;
    }
    int* to = out;
    if (l->sound == SOUND_BELL_STILL){
      if (!used) mix_clear(apart, HALF_BLOCK);
      used = 1;
      to = apart;
    }
    int attack = fx_max(sized(l->attack, r->size), 1);
    int pitch = l->from * 256 + (l->to - l->from) * 256 * t / time + r->shift - r->size * 3072;
    int env = 4096;
    if (t < attack) env = 4096 * (t + 1) / attack;
    else {
      int k = (time - t) * 256 / (time - attack + 1);
      env = k * k >> 4;
    }
    int goal = (l->level * r->loud >> 8) * env;
    int slope = (goal - r->tone.level) / HALF_BLOCK;
    int step = pitch_step(pitch);
    int index = l->index0 + (l->index1 - l->index0) * t / time;
    if (l->ratio){
      r->tone.step = step;
      r->tone.mstep = fx_mul16(step, l->ratio << 8);
      r->tone.depth = index * INDEX_ONE / 100;
      r->tone.slope = slope;
      mix_tone(to, HALF_BLOCK, &r->tone, sine);
    } else {
      /* At half the rate a filter wants twice the frequency. */
      int f = fx_min(MULH(step, RATE / 2) * 2, 11500);
      mix_band(&r->band, f, fx_max(f * index / 100, 60));
      seed = mix_noise(buf, HALF_BLOCK, seed, r->tone.level, slope);
      r->tone.level += slope * HALF_BLOCK;
      mix_pole_add(to, buf, HALF_BLOCK, &r->band);
    }
  }
  return used;
}

/* ---- Machines ---------------------------------------------------------- */

void synth_hum(int which, int near){
  if (which >= 0 && which < HUMS) hum_near[which] = fx_clamp(near, 0, 255);
}

/* Two tones of a machine: pitches in semitones, their shaking, loudness. */
static void hum_pair(int* out, int i, int p0, int p1, int ratio, int depth, int goal){
  for (int k = 0; k < 2; k++){
    struct Tone* t = &hum_tone[i][k];
    t->step = pitch_step(k ? p1 : p0);
    t->mstep = fx_mul16(t->step, ratio << 8);
    t->depth = depth;
    t->slope = (goal - t->level) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, t, sine);
    if (!goal && !t->slope) t->level = 0;
  }
}

/* Noise of a machine in a band around hz, so wide in Hz, to a level. */
static void hum_noise(int* out, int i, int hz, int width, int goal){
  int buf[HALF_BLOCK];
  struct Tone* t = &hum_tone[i][0];
  int slope = (goal - t->level) / HALF_BLOCK;
  seed = mix_noise(buf, HALF_BLOCK, seed, t->level, slope);
  t->level += slope * HALF_BLOCK;
  if (!goal && !slope) t->level = 0;
  mix_band(&hum_band[i], hz * 2, width * 2);
  mix_pole_add(out, buf, HALF_BLOCK, &hum_band[i]);
}

/* Machines: a beam, a bus, the curtain of a flush, still light, the wheel. */
static void hums(int* out){
  for (int i = 0; i < HUMS; i++){
    int goal = hum_near[i] * hum_near[i] >> 4;             /* 0..4064 */
    if (goal > hum_level[i] + 12) hum_level[i] += 12;
    else if (goal < hum_level[i] - 12) hum_level[i] -= 12;
    else hum_level[i] = goal;
    if (!hum_level[i] && !hum_tone[i][0].level && !hum_tone[i][1].level) continue;
    int drift = fx_sin(tick * 37 + i * 20000) >> 20;       /* +-1024 */
    int level = hum_level[i];
    if (i == HUM_BEAM) hum_pair(out, i, 43 * 256 - 9, 55 * 256 + 9, 512, 170 * INDEX_ONE / 100 + drift * 6, level * 36 * (3000 - drift) >> 9);
    else if (i == HUM_BUS) hum_pair(out, i, 50 * 256 - 9, 57 * 256 + 9, 128, 90 * INDEX_ONE / 100 + drift * 6, level * 44 * (3000 + drift) >> 9);
    else if (i == HUM_FIELD) hum_noise(out, i, 1500 + drift / 2, 550, level * (3000 + drift) >> 12 << 8);
    else if (i == HUM_STILL){
      /* Two glassy tones a fifth apart that beat ever so slowly: nothing in it moves. */
      hum_pair(out, i, 91 * 256, 98 * 256 + 3, 256, INDEX_ONE / 25, level * 18 << 3);
    } else {
      /* The wheel: a deep tone that swells once a turn, three seconds. */
      int turn = fx_sin(tick * 87) >> 18;                  /* +-4096 */
      int swell = level * (6000 + turn) >> 13;
      hum_pair(out, i, 28 * 256, 40 * 256 + 5, 256, 120 * INDEX_ONE / 100 + turn * 4, swell * 60 << 3);
    }
  }
}

/* ---- Rooms ------------------------------------------------------------- */

/* When each sound of the room that comes by chance comes first: at any time
 * within its longest wait, so that what is rare is not heard the moment one
 * enters. */
static void deal_events(void){
  for (int i = 0; events[i].room >= 0; i++) event_at[i] = tick + 200 + pick(events[i].most);
}

void synth_room(int kind){
  if (kind < 0 || kind >= ROOMS || kind == room_kind) return;
  struct RoomKind* k = &rooms[kind];
  int same = room_kind >= 0 && k->delay[0] == rooms[room_kind].delay[0];
  room_kind = kind;
  room.gain = k->gain;
  room.damp = k->damp;
  if (!same){
    /* Other lengths would read old echoes at the wrong places: start the echo
     * anew, quietly. */
    for (int i = 0; i < 4; i++){
      room.delay[i] = k->delay[i];
      room.low[i] = 0;
      for (int j = 0; j < ROOM_LINE; j++) room.line[i][j] = 0;
    }
    room_wet = 0;
  }
  deal_events();
}

void synth_ambience(int mask){
  if (mask & ~ambience & AMBIENCE_EVENTS) deal_events();
  ambience = mask;
}

/* The sounds of the room that come now and then: they are played as effects. */
static void events_due(void){
  if (!(ambience & AMBIENCE_EVENTS)) return;
  for (int i = 0; events[i].room >= 0; i++){
    struct Event* e = &events[i];
    if (e->room != room_kind || tick < event_at[i]) continue;
    int loud = e->loud * (192 + pick(64)) >> 8;
    if (e->sound == AMB_TICK) synth_effect(tick / 250 & 1 ? AMB_TOCK : AMB_TICK, loud, 0);
    else synth_effect(e->sound, loud, 0);
    event_at[i] = tick + e->least + pick(e->most - e->least + 1);
  }
}

/* The room's steady noise, if it has one, by the level it should have now. */
static int bed_goal(void){
  struct RoomKind* k = &rooms[room_kind];
  if (!(ambience & AMBIENCE_BED)) return 0;
  int goal = k->bed_level;
  if (k->bed == BED_BREATH){
    /* A breath of eleven seconds, in and out. */
    int b = fx_sin(tick * 24) >> 18;
    goal = goal * (b > 0 ? b : -b / 3) >> 12;
  } else if (k->bed == BED_WIND){
    int w = (fx_sin(tick * 19) >> 19) + (fx_sin(tick * 53 + 9000) >> 20);
    goal = goal * fx_clamp(2600 + w, 400, 4096) >> 12;
  }
  return goal;
}

/* Add the room's steady noise to out. */
static void bed(int* out){
  struct RoomKind* k = &rooms[room_kind];
  int hz = k->bed_hz;
  if (k->bed == BED_WIND) hz += fx_sin(tick * 11 + 3000) >> 22;
  int buf[HALF_BLOCK];
  int level = bed_level << 12;
  int slope = (level - bed_tone.level) / HALF_BLOCK;
  seed = mix_noise(buf, HALF_BLOCK, seed, bed_tone.level, slope);
  bed_tone.level += slope * HALF_BLOCK;
  /* What is left when the slope rounds to nothing would never go away. */
  if (!level && !slope) bed_tone.level = 0;
  mix_band(&bed_band, hz * 2, hz * (k->bed == BED_WIND ? 3 : 2));
  mix_pole_add(out, buf, HALF_BLOCK, &bed_band);
  if (k->bed == BED_MAINS){
    /* 100 Hz with the harmonics of a transformer, beating slowly against itself. */
    bed_tone.step = pitch_step(43 * 256 + 34);
    bed_tone.mstep = bed_tone.step;
    bed_tone.depth = 150 * INDEX_ONE / 100;
    bed_tone.mphase += 7;
    int hum_goal = bed_level * 70 << 3;
    int was = bed_mains;
    bed_mains += (hum_goal - bed_mains) >> 4;
    struct Tone t = bed_tone;
    t.level = was;
    t.slope = (bed_mains - was) / HALF_BLOCK;
    mix_tone(out, HALF_BLOCK, &t, sine);
    bed_tone.phase = t.phase;
  }
}

/* ---- All of it --------------------------------------------------------- */

/* Whether any effect, machine or noise of the room sounds, or is about to. */
static int effects_busy(void){
  for (int i = 0; i < RUNS; i++) if (runs[i].part) return 1;
  for (int i = 0; i < HUMS; i++) if (hum_near[i] || hum_level[i] || hum_tone[i][0].level || hum_tone[i][1].level) return 1;
  return bed_level > 0 || bed_tone.level;
}

void synth_block(short* pcm){
  int full[BLOCK];                   /* what is heard, at the full rate */
  int half[HALF_BLOCK];              /* the same, at half the rate */
  int send[HALF_BLOCK];              /* what the room hears */
  int part[BLOCK];
  tick++;
  conduct();
  events_due();
  /* A 64th of the way to its level each block, and at least one step: a level
   * under 64 was once never reached from silence, and the wheel's fans and the
   * kernel's mains were never heard. */
  int bed_target = bed_goal();
  int bed_step = (bed_target - bed_level) >> 6;
  if (!bed_step) bed_step = (bed_target > bed_level) - (bed_target < bed_level);
  bed_level += bed_step;
  mix_clear(half, HALF_BLOCK);
  mix_clear(send, HALF_BLOCK);

  /* The throats: those at the full rate go straight into `full`, which is
   * only cleared when one of them speaks. */
  int talk = 0;
  int fast = 0;
  for (int i = 0; i < THROATS; i++){
    loudness[i] = voice_block(&throat[i], part);
    if (!loudness[i] && !voice_busy(&throat[i])) continue;
    int gain = (voice_gain * throat_gain[i] >> 12) * throat_loud[i] >> 8;
    if (throat_layer[i] >= 0 && piece) gain = gain * layer_gain[throat_layer[i]] >> 12;
    if (speaking[i]) talk = 1;
    if (!throat[i].half){
      if (!fast) mix_clear(full, BLOCK);
      fast = 1;
      mix_add(full, part, BLOCK, gain);
      mix_down(part, part, HALF_BLOCK);
    } else mix_add(half, part, HALF_BLOCK, gain);
    mix_add(send, part, HALF_BLOCK, gain * throat_send[i] >> 12);
  }

  /* While somebody speaks (not while they sing) the music is lower. */
  int goal = talk && piece && piece->duck ? 2300 : 4096;
  duck += goal < duck ? -fx_min(duck - goal, 24) : fx_min(goal - duck, 8);
  mix_clear(part, HALF_BLOCK);
  for (int i = 0; i < THROATS; i++) hum_loudness[i] = 0;
  notes(part);
  int gain = music_gain * duck >> 12;
  mix_add(half, part, HALF_BLOCK, gain);
  mix_add(send, part, HALF_BLOCK, gain * 5 >> 3);

  if (effects_busy()){
    int apart[HALF_BLOCK];
    mix_clear(part, HALF_BLOCK);
    if (bed_level > 0 || bed_tone.level) bed(part);
    int unheard = effects(part, apart);
    hums(part);
    mix_add(half, part, HALF_BLOCK, effect_gain);
    mix_add(send, part, HALF_BLOCK, effect_gain * 3 >> 3);
    if (unheard) mix_add(half, apart, HALF_BLOCK, effect_gain);
  }

  /* The echo; for a moment none when time stands still. */
  int wet_goal = dry > 0 ? 0 : rooms[room_kind].wet;
  if (dry > 0) dry--;
  room_wet += wet_goal < room_wet ? -fx_min(room_wet - wet_goal, 400) : fx_min(wet_goal - room_wet, 24);
  if (room_wet == 4096) mix_room(half, send, HALF_BLOCK, &room);
  else {
    mix_clear(part, HALF_BLOCK);
    mix_room(part, send, HALF_BLOCK, &room);
    mix_add(half, part, HALF_BLOCK, room_wet);
  }
  if (fast) last_half = mix_up(full, half, HALF_BLOCK, last_half);
  else last_half = mix_up_set(full, half, HALF_BLOCK, last_half);

  /* Four voices and the music can be more than the device takes: then all of
   * it steps back at once, and returns slowly. */
  int top = mix_peak(full, BLOCK);
  if (top > LOUDEST) press = fx_min(press, fx_ratio12(LOUDEST, top));
  if (press < 4096){
    mix_clear(part, BLOCK);
    mix_add(part, full, BLOCK, press);
    mix_out(pcm, part, BLOCK);
    press += 4;
  } else mix_out(pcm, full, BLOCK);
}
