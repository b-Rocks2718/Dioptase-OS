/* The process of the sound, and how orders get there; see sound.h. Everything
 * here runs in user mode; the process of the sound is pinned to core 0, which
 * it shares with the main process.
 *
 * The two share struct Desk. What is to be heard once goes through a ring: the
 * game fills in order[given % ORDERS] and then raises `given`; the process
 * carries out all orders below `given` and then stores `taken`. Memory is
 * sequentially consistent (docs/ISA.md), so an order that is counted is
 * complete. What lasts, like the music or how near the loops are, is a single
 * word that the game sets and the process reads when it likes. Every word of
 * the desk is written by one side only.
 *
 * The device plays from a ring in the kernel, and the process keeps about
 * AHEAD bytes in it (80 ms). A thread that sleeps is woken only when its core
 * has nothing else to run, and the main process never waits for anything, so
 * once a picture it has to stand aside until the sound has had its turn
 * (sound_turn): if the process of the sound is due, the main process sleeps a
 * jiffy at a time, at most PATIENCE times, until `turns` moves. The process
 * wakes up at most every NAP jiffies, so that waking (some 11,000 instructions
 * of the kernel's) stays rare, and it is due again NAP jiffies after a turn.
 * Between two turns the ring loses one picture's worth, and more if a picture
 * takes long: with 80 ms in it a picture may take 60 ms before anything is
 * missed. If the ring does run dry all the same, more is kept in it from then
 * on.
 *
 * The process ends when the game says so (sound_stop), and by itself if the
 * game is gone: when it has had no sign of life (sound_turn) for ASK_TURNS of
 * its turns, it writes a byte into a pipe whose only reader is the main
 * process, and that fails once the main process has ended (processes forked
 * later give the reading end back, sound_forked); and after SILENT_TURNS it
 * gives up in any case. It counts its own turns rather than pictures, because the
 * picture counter of the VGA device does not move where there is no display. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "plat.h"
#include "mix.h"
#include "num.h"
#include "synth.h"
#include "sound.h"

#define ORDERS 64
#define ORDER_PLAY 1
#define ORDER_STING 2
#define ORDER_SAY 3
#define ORDER_HUSH 4
#define ORDER_ADVISE 5                 /* a: the stratum, b: num_sum of the text */
#define ORDER_UNADVISE 6

/* Something to be heard once. */
struct Order {
  int kind;
  int a;
  int b;
  int c;
};

#define CHUNK 2                      /* blocks made at a time: 16 ms */
#define CHUNK_SAMPLES 400            /* CHUNK * BLOCK */
#define CHUNK_BYTES 800              /* one system call takes at most 1024 */
#define AHEAD 4000                   /* bytes kept in the ring: 80 ms */
#define AHEAD_MOST 9600              /* never more than 192 ms */
#define NAP 30                       /* jiffies between two turns: 10 ms, 15 when the core is busy */
#define PATIENCE 12                  /* jiffies the game waits for a turn that is due */
#define ASK_TURNS 100                /* no sign of the game for about 1 s: is it still there? */
#define SILENT_TURNS 3000            /* none for about 30 s: it is gone */
#define DRAIN_FRAMES 1024            /* the game empties the pipe this often */
#define GOODBYE 10                   /* blocks of the fade at the end: 80 ms */

#define LEVELS(voice, music, effects) ((voice) | (music) << 4 | (effects) << 8)

/* How the game talks to the process of the sound. Shared memory: each side writes only
 * its own part. */
struct Desk {
  /* Written by the game. */
  int given;                         /* orders so far */
  struct Order order[ORDERS];
  int levels;                        /* LEVELS() */
  int music;
  int danger;
  int muffle;
  int loop[LOOPS];
  int alive;                         /* grows with every picture */
  int leave;                         /* the process is to end */
  /* Written by the process. */
  int taken;                         /* orders carried out */
  int voice;                         /* sound_voice */
  int advising;                      /* sound_advising */
  int due;                           /* jiffy from which it wants its turn */
  int turns;                         /* times it has filled the ring */
  int running;                       /* it has the device */
  int dry;                           /* times the ring ran dry */
};

static struct Desk* desk;
static int asked[LOOPS];             /* the most each loop was asked for since the last picture */
static int child;                    /* the process, or 0 */
static int lifeline[2];              /* the pipe: the game reads [0], the process writes [1] */

int sound_init(void){
  desk = (struct Desk*)plat_shared_pages(sizeof(struct Desk));
  if (!desk) return -1;
  if (synth_init()){
    plat_log("firedamp: no sound, for want of data/sound.dat and data/voice.dat\n", 0);
    desk = 0;
    return -1;
  }
  desk->levels = LEVELS(8, 8, 8);
  return 0;
}

/* ---- The process ---------------------------------------------------------- */

/* Do what the game has asked for since the last time. */
static void take_orders(void){
  static int levels = -1;
  int given = __atomic_load_n(&desk->given);
  if (desk->levels != levels){
    levels = desk->levels;
    synth_levels(levels & 15, levels >> 4 & 15, levels >> 8 & 15);
  }
  synth_music(desk->music);
  synth_danger(desk->danger);
  synth_muffle(desk->muffle);
  for (int i = 0; i < LOOPS; i++) synth_loop(i, desk->loop[i]);
  while (desk->taken != given){
    struct Order* o = &desk->order[desk->taken & (ORDERS - 1)];
    if (o->kind == ORDER_PLAY) synth_play(o->a, o->b, o->c);
    else if (o->kind == ORDER_STING) synth_sting(o->a);
    else if (o->kind == ORDER_SAY) synth_say(o->a);
    else if (o->kind == ORDER_HUSH) synth_hush();
    else if (o->kind == ORDER_ADVISE) synth_advise(o->a, o->b);
    else if (o->kind == ORDER_UNADVISE) synth_unadvise();
    __atomic_store_n(&desk->taken, desk->taken + 1);
  }
}

/* Whether the main process is still there: a byte for the pipe it reads. A
 * write fails at once when nobody can read any more, and never waits as long
 * as the pipe is far from full. */
static int game_is_there(void){
  char sign = 1;
  if (lifeline[1] < 0) return 1;
  if (fd_bytes_available(lifeline[1]) >= 512) return 1;
  return write(lifeline[1], &sign, 1) == 1;
}

/* Its life, from fork to exit. */
static void serve(void){
  short pcm[CHUNK_SAMPLES];
  int alive = 0;
  int quiet = 0;                     /* turns without a sign of the game */
  int ahead = AHEAD;
  int began = 0;                     /* something was in the device's ring */
  pin_core(0);
  request_priority(DIOPTASE_PRIORITY_HIGH);
  synth_ready();
  while (!__atomic_load_n(&desk->leave)){
    /* The device can belong to somebody else for a while, such as the sound of
     * a game that was killed. Until it is free all goes on as if it were
     * ours, a chunk a turn, but what is made is thrown away. */
    if (!desk->running && audio_open() == 0) desk->running = 1;
    int have = desk->running ? audio_buffered() : ahead - CHUNK_BYTES;
    if (have == 0 && began){
      desk->dry++;
      if (ahead < AHEAD_MOST) ahead += CHUNK_BYTES;
    }
    while (have < ahead){
      take_orders();
      for (int i = 0; i < CHUNK; i++) synth_block(pcm + i * BLOCK);
      if (desk->running) audio_write(pcm, CHUNK_BYTES);
      have += CHUNK_BYTES;
    }
    began = desk->running;
    desk->voice = synth_voice();
    desk->advising = synth_advising();
    desk->due = get_current_jiffies() + NAP;
    __atomic_store_n(&desk->turns, desk->turns + 1);
    if (desk->alive != alive){
      alive = desk->alive;
      quiet = 0;
    } else if (++quiet > SILENT_TURNS) break;
    else if (quiet % ASK_TURNS == 0 && !game_is_there()) break;
    sleep(NAP);
  }
  if (!desk->running) exit(0);
  /* Fade out, and wait until it has been heard: stopping cuts a click. */
  for (int i = 0; i < GOODBYE; i += CHUNK){
    for (int k = 0; k < CHUNK; k++) synth_block(pcm + k * BLOCK);
    for (int k = 0; k < CHUNK_SAMPLES; k++)
      pcm[k] = pcm[k] * (GOODBYE * BLOCK - i * BLOCK - k) / (GOODBYE * BLOCK);
    while (audio_buffered() > AHEAD_MOST) sleep(NAP);
    audio_write(pcm, CHUNK_BYTES);
  }
  while (audio_buffered() > 0) sleep(NAP);
  desk->running = 0;
  audio_close();
  exit(0);
}

void sound_start(void){
  if (!desk || child) return;
  desk->leave = 0;
  if (pipe(lifeline) < 0){
    lifeline[0] = -1;
    lifeline[1] = -1;
  }
  child = fork();
  if (child == 0){
    if (lifeline[0] >= 0) close(lifeline[0]);
    lifeline[0] = -1;
    serve();
  }
  if (lifeline[1] >= 0) close(lifeline[1]);
  lifeline[1] = -1;
  if (child < 0){
    child = 0;
    plat_log("firedamp: no sound, because fork failed\n", 0);
  }
}

void sound_forked(void){
  if (!child) return;                /* there is no pipe yet, and 0 is not its number */
  if (lifeline[0] >= 0) close(lifeline[0]);
  lifeline[0] = -1;
}

void sound_stop(void){
  if (!child) return;
  __atomic_store_n(&desk->leave, 1);
  wait_child(child);
  child = 0;
  if (lifeline[0] >= 0) close(lifeline[0]);
  lifeline[0] = -1;
}

/* ---- The game's side ------------------------------------------------------ */

/* Put an order into the ring. */
static void give(int kind, int a, int b, int c){
  if (!child) return;
  /* Full: the process is starved, and sounds are not worth waiting for. */
  if (desk->given - __atomic_load_n(&desk->taken) >= ORDERS) return;
  struct Order* o = &desk->order[desk->given & (ORDERS - 1)];
  o->kind = kind;
  o->a = a;
  o->b = b;
  o->c = c;
  __atomic_store_n(&desk->given, desk->given + 1);
}

void sound_turn(void){
  if (!child) return;
  for (int i = 0; i < LOOPS; i++){
    desk->loop[i] = asked[i];
    asked[i] = 0;
  }
  desk->alive++;
  /* Empty the pipe of the questions now and then (see the top). */
  if ((desk->alive & (DRAIN_FRAMES - 1)) == 0 && lifeline[0] >= 0){
    char answers[64];
    int n = fd_bytes_available(lifeline[0]);
    if (n > 0) read(lifeline[0], answers, n > 64 ? 64 : n);
  }
  if (!desk->running || (int)(get_current_jiffies() - desk->due) < 0) return;
  int turns = __atomic_load_n(&desk->turns);
  for (int i = 0; i < PATIENCE && __atomic_load_n(&desk->turns) == turns; i++) sleep(1);
}

void sound_levels(int voice, int music, int effects){
  if (desk) desk->levels = LEVELS(voice & 15, music & 15, effects & 15);
}

void sound_play(int effect, int loud, int pitch){ give(ORDER_PLAY, effect, loud, pitch); }

void sound_loop(int loop, int loud){
  if (loop >= 0 && loop < LOOPS && loud > asked[loop]) asked[loop] = loud;
}

void sound_music(int piece){
  if (desk) desk->music = piece;
}

void sound_danger(int danger){
  if (desk) desk->danger = danger;
}

void sound_sting(int which){ give(ORDER_STING, which, 0, 0); }

void sound_say(int line){ give(ORDER_SAY, line, 0, 0); }

void sound_hush(void){ give(ORDER_HUSH, 0, 0, 0); }

int sound_voice(void){ return child ? desk->voice : 0; }

void sound_advise(int stratum, char* text){
  if (text) give(ORDER_ADVISE, stratum, num_sum(text), 0);
}

void sound_unadvise(void){ give(ORDER_UNADVISE, 0, 0, 0); }

int sound_advising(void){ return child ? desk->advising : 0; }

void sound_muffle(int amount){
  if (desk) desk->muffle = amount;
}

int sound_dry(void){ return desk ? desk->dry : 0; }
