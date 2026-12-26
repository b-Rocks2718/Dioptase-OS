/* The process of the sound, and how orders get there; see audio.h.
 *
 * The game and the process share struct Desk. What is to be heard once goes
 * through a ring: the game fills in order[given % ORDERS] and then raises
 * `given`; the process carries out all orders below `given` and then stores
 * `taken`. Memory is sequentially consistent (docs/ISA.md), so an order that is
 * counted is complete. What lasts, like the music, its layers, the room and the
 * machines, is a single word each that the game sets and the process compares
 * with what it is doing. Every word of the desk is written by one side only and
 * read by the other whenever it likes.
 *
 * The device plays from a ring in the kernel. The process keeps AHEAD bytes in
 * it: more would let every step be heard after it was seen, and less would run
 * dry between two of its turns. For a thread that sleeps on a core is woken
 * only when the one running there waits for something, or at the end of its
 * time slice (docs/scheduling.md), and the game's main process is on the same
 * core; so once a picture it has to stand aside until the sound has had its turn
 * (audio_turn). If the ring does run dry more is kept in it from then on, and
 * for the song at the end, where nothing depends on a key, as much as ever.
 *
 * Everything here runs in user mode. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "fx.h"
#include "plat.h"
#include "mix.h"
#include "synth.h"
#include "audio.h"

#define ORDERS 32
#define ORDER_SAY 1
#define ORDER_HUSH 2
#define ORDER_EFFECT 3
/* Something to be done once. */
struct Order {
  int kind;
  int a;
  int b;
  int c;
};

#define CHUNK 4                      /* blocks made at a time: 16 ms */
#define CHUNK_SAMPLES 400            /* CHUNK * BLOCK */
#define CHUNK_BYTES 800              /* one system call takes 1024 */
#define AHEAD 3200                   /* bytes: 64 ms */
#define AHEAD_MOST 6400
#define NAP 6                        /* jiffies between two looks at the ring */
#define PATIENCE 12                  /* jiffies the game waits for such a look */
#define SILENT_FRAMES 1800           /* no sign of the game for 30 s: it is gone */

#define LOUDNESS(voice, music, effects) ((voice) | (music) << 4 | (effects) << 8)
#define PIECE_SHIFT 24               /* in Desk.heard: 18 hours of blocks fit below */

/* What the game and the process share. */
struct Desk {
  /* Written by the game. */
  int given;                         /* orders so far */
  struct Order order[ORDERS];
  int loudness;                      /* see above */
  int piece;                         /* the music it wants, MUSIC_ */
  int layers;                        /* its layers, for the piece in layers_for */
  int layers_for;                    /* -1 until the game chooses layers for `piece` */
  int hum[HUMS];
  int room;
  int alive;                         /* grows with every picture */
  int leave;                         /* the process is to end */
  /* Written by the process. */
  int taken;                         /* orders carried out */
  int loud[THROATS];
  int heard;                         /* the piece it plays << PIECE_SHIFT | blocks of it made */
  int ahead;                         /* bytes kept in the ring of the device */
  int running;                       /* it has the device */
  int turns;                         /* times it has filled the ring */
  int dry;                           /* times the ring had run out when it looked */
};

static struct Desk* desk;
static int child;                    /* the process, or 0 */

int audio_init(void){
  desk = (struct Desk*)plat_shared_alloc(sizeof(struct Desk));
  if (!desk) return -1;
  if (synth_init()){
    plat_log("cleave2: no sound; are voice.dat and music.dat in /cleave2/data?\n", 0);
    desk = 0;
    return -1;
  }
  desk->loudness = LOUDNESS(6, 6, 6);
  desk->layers_for = -1;
  return 0;
}

/* ---- The process ------------------------------------------------------- */

/* Do what the game has asked for since the last time. */
static void take_orders(void){
  static int loudness = -1;
  static int piece;
  static int layers = -1;
  static int room = -1;
  int given = __atomic_load_n(&desk->given);
  if (desk->loudness != loudness){
    loudness = desk->loudness;
    synth_levels(loudness & 15, loudness >> 4 & 15, loudness >> 8);
  }
  if (desk->piece != piece){
    piece = desk->piece;
    synth_music(piece);
    layers = -1;
    if (piece == MUSIC_SONG) desk->ahead = AHEAD_MOST;
  }
  if (desk->layers_for == piece && desk->layers != layers){
    layers = desk->layers;
    synth_layers(layers);
  }
  if (desk->room != room){
    room = desk->room;
    synth_room(room);
  }
  while (desk->taken != given){
    struct Order* o = &desk->order[desk->taken & (ORDERS - 1)];
    if (o->kind == ORDER_SAY) synth_say(o->a);
    else if (o->kind == ORDER_HUSH) synth_hush();
    else synth_effect(o->a, o->b, o->c);
    __atomic_store_n(&desk->taken, desk->taken + 1);
  }
  for (int i = 0; i < HUMS; i++) synth_hum(i, desk->hum[i]);
  __atomic_store_n(&desk->heard, piece << PIECE_SHIFT | synth_music_blocks());
}

/* Its life, from fork to exit. */
static void serve(void){
  short pcm[CHUNK_SAMPLES];
  int alive = 0;
  int since = get_vga_frame_counter();
  int began = 0;                     /* something was in the device's ring */
  pin_core(0);
  request_priority(2);
  desk->ahead = AHEAD;
  while (!__atomic_load_n(&desk->leave)){
    /* The device can belong to somebody else for a while, such as the sound of a
     * game that was killed. Until it is free all goes on as if it were ours,
     * but what is made is thrown away. */
    if (!desk->running && audio_open() == 0) desk->running = 1;
    int have = desk->running ? audio_buffered() : desk->ahead - CHUNK_BYTES;
    /* It ran dry: on this machine, or in this region, more is needed. */
    if (have == 0 && began){
      desk->dry++;
      if (desk->ahead < AHEAD_MOST) desk->ahead += CHUNK_BYTES;
    }
    while (have < desk->ahead){
      take_orders();
      for (int i = 0; i < CHUNK; i++) synth_block(pcm + i * BLOCK);
      if (desk->running) audio_write(pcm, CHUNK_BYTES);
      have += CHUNK_BYTES;
    }
    began = desk->running;
    for (int i = 0; i < THROATS; i++) desk->loud[i] = synth_loudness(i);
    __atomic_store_n(&desk->turns, desk->turns + 1);
    if (desk->alive != alive){
      alive = desk->alive;
      since = get_vga_frame_counter();
    } else if ((int)get_vga_frame_counter() - since > SILENT_FRAMES) break;
    sleep(desk->running ? NAP : NAP * 4);
  }
  if (!desk->running) exit(0);
  desk->running = 0;
  /* Fade out, and wait for the end of it: stopping cuts a click. */
  for (int i = 0; i < CHUNK; i++){
    synth_block(pcm);
    for (int k = 0; k < BLOCK; k++) pcm[k] = pcm[k] * (CHUNK_SAMPLES - i * BLOCK - k) / CHUNK_SAMPLES;
    audio_write(pcm, BLOCK * 2);
  }
  while (audio_buffered() > 0) sleep(NAP);
  audio_close();
  exit(0);
}

void audio_start(void){
  if (!desk) return;
  child = fork();
  if (child == 0) serve();
  if (child < 0){
    child = 0;
    plat_log("cleave2: no sound, because fork failed\n", 0);
  }
}

void audio_stop(void){
  if (!child) return;
  __atomic_store_n(&desk->leave, 1);
  wait_child(child);
  child = 0;
}

/* ---- The game's side --------------------------------------------------- */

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

void audio_turn(void){
  static int seen;
  if (!child || !desk->running){
    sleep(1);
    return;
  }
  for (int i = 0; i < PATIENCE && __atomic_load_n(&desk->turns) == seen; i++) sleep(1);
  seen = desk->turns;
}

void audio_say(int line){ give(ORDER_SAY, line, 0, 0); }
void audio_hush(void){ give(ORDER_HUSH, 0, 0, 0); }
void audio_effect(int sound, int loud, int size){ give(ORDER_EFFECT, sound, loud, size); }

void audio_levels(int voice, int music, int effects){
  if (child) desk->loudness = LOUDNESS(voice, music, effects);
}

void audio_music(int piece){
  if (!child || desk->piece == piece) return;
  /* Layers chosen for another piece do not count for this one. */
  desk->layers_for = -1;
  __atomic_store_n(&desk->piece, piece);
}

void audio_layers(int mask){
  if (!child) return;
  desk->layers = mask;
  __atomic_store_n(&desk->layers_for, desk->piece);
}

int audio_voice(int who){
  if (!child) return 0;
  if (!who) desk->alive++;
  return desk->loud[who & 3];
}

int audio_music_time(void){
  if (!child || !desk->running) return -1;
  int blocks = __atomic_load_n(&desk->heard) - (desk->piece << PIECE_SHIFT);
  /* The process has not got as far as this piece yet. */
  if (blocks >> PIECE_SHIFT) return 0;
  /* A block is 6/25 of a tick and 200 bytes, and what was made last is not
   * heard before the rest of the ring. */
  return fx_max((blocks - desk->ahead / 200) * 6 / 25, 0);
}

int audio_dry(void){ return child ? desk->dry : 0; }

void audio_hum(int which, int near){
  if (child && which >= 0 && which < HUMS) desk->hum[which] = near;
}

void audio_room(int kind){
  if (child) desk->room = kind;
}
