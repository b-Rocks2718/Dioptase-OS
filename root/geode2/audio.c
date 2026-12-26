/* User-mode sound process and shared-memory order queue for GEODE 2; see
 * audio.h for the public interface.
 *
 * The game process writes one-shot orders (effects, moments) into a single-
 * producer ring buffer in shared struct Desk and updates single-word state
 * slots (piece, layers, room, levels, hums). Under Dioptase's sequentially
 * consistent memory model (docs/ISA.md), publishing `given` makes the ring
 * entry visible to the sound process before it reads it.
 *
 * Both processes run on core 0. Once per frame the game calls audio_turn(),
 * which increments the heartbeat counter and sleeps briefly so the scheduler
 * wakes the sound process to keep AHEAD bytes buffered in the kernel audio
 * ring. If an underrun occurs, AHEAD grows automatically up to AHEAD_MOST. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "fx.h"
#include "plat.h"
#include "mix.h"
#include "synth.h"
#include "audio.h"

#define ORDERS 32
#define ORDER_EFFECT 1
#define ORDER_MOMENT 2

/* A one-shot order queued from the game to the sound process. */
struct Order {
  int kind;
  int a;
  int b;
};

#define CHUNK 4                      /* 4 blocks = 16 ms synthesized per write */
#define CHUNK_SAMPLES 400            /* CHUNK * BLOCK */
#define CHUNK_BYTES 800              /* <= 1024 byte audio_write syscall limit */
#define AHEAD 3200                   /* target buffered bytes: 64 ms */
#define AHEAD_MOST 8000              /* maximum adaptive buffer: 160 ms */
#define NAP 6                        /* jiffies between ring refills (2 ms) */
#define PATIENCE 12                  /* max jiffies audio_turn waits per frame */
#define SILENT_FRAMES 1800           /* 30 s without audio_turn: game exited */

#define LOUDNESS(music, effects) (((music) & 15) | (((effects) & 15) << 4))
#define PIECE_SHIFT 24

/* Shared control block between the game (writer of requests) and the sound
 * process (writer of status). */
struct Desk {
  /* Written by the game process. */
  int given;
  struct Order order[ORDERS];
  int loudness;
  int piece;
  int layers;
  int layers_for;
  int hum[HUMS];
  int room;
  int alive;
  int leave;
  /* Written by the sound process. */
  int taken;
  int heard;
  int ahead;
  int running;
  int turns;
  int dry;
};

static struct Desk* desk;
static int child;

int audio_init(void){
  desk = (struct Desk*)plat_shared_alloc(sizeof(struct Desk));
  if (!desk) return -1;
  if (synth_init()){
    plat_log("geode2: audio_init failed; is /geode2/data/music.dat present?\n", 0);
    desk = 0;
    return -1;
  }
  desk->loudness = LOUDNESS(6, 6);
  desk->layers_for = -1;
  return 0;
}

/* Drain pending shared-memory orders and state changes into synth.c. */
static void take_orders(void){
  static int loudness = -1;
  static int piece;
  static int layers = -1;
  static int room = -1;
  int given = __atomic_load_n(&desk->given);
  if (desk->loudness != loudness){
    loudness = desk->loudness;
    synth_levels(loudness & 15, (loudness >> 4) & 15);
  }
  if (desk->piece != piece){
    piece = desk->piece;
    synth_music(piece);
    layers = -1;
    if (piece == MUSIC_END_ONE || piece == MUSIC_END_ALL) desk->ahead = AHEAD_MOST;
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
    if (o->kind == ORDER_MOMENT) synth_moment(o->a, o->b);
    else synth_effect(o->a, o->b);
    __atomic_store_n(&desk->taken, desk->taken + 1);
  }
  for (int i = 0; i < HUMS; i++) synth_hum(i, desk->hum[i]);
  __atomic_store_n(&desk->heard, (piece << PIECE_SHIFT) | (synth_music_blocks() & ((1 << PIECE_SHIFT) - 1)));
}

/* Main loop of the forked sound process, pinned to core 0 at elevated priority. */
static void serve(void){
  short pcm[CHUNK_SAMPLES];
  int alive = 0;
  int since = get_vga_frame_counter();
  int began = 0;
  pin_core(0);
  request_priority(2);
  desk->ahead = AHEAD;
  while (!__atomic_load_n(&desk->leave)){
    if (!desk->running && audio_open() == 0) desk->running = 1;
    int have = desk->running ? audio_buffered() : desk->ahead - CHUNK_BYTES;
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
    __atomic_store_n(&desk->turns, desk->turns + 1);
    if (desk->alive != alive){
      alive = desk->alive;
      since = get_vga_frame_counter();
    } else if ((int)get_vga_frame_counter() - since > SILENT_FRAMES) break;
    sleep(desk->running ? NAP : NAP * 4);
  }
  if (!desk->running) exit(0);
  desk->running = 0;
  /* Fade out cleanly over 16 ms before closing the audio device. */
  for (int i = 0; i < CHUNK; i++){
    synth_block(pcm);
    for (int k = 0; k < BLOCK; k++){
      pcm[k] = (short)(pcm[k] * (CHUNK_SAMPLES - i * BLOCK - k) / CHUNK_SAMPLES);
    }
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
    plat_log("geode2: audio_start failed (fork error)\n", 0);
  }
}

void audio_stop(void){
  if (!child) return;
  __atomic_store_n(&desk->leave, 1);
  wait_child(child);
  child = 0;
}

/* Enqueue one order into the shared ring, dropping silently if starved. */
static void give(int kind, int a, int b){
  if (!child) return;
  if (desk->given - __atomic_load_n(&desk->taken) >= ORDERS) return;
  struct Order* o = &desk->order[desk->given & (ORDERS - 1)];
  o->kind = kind;
  o->a = a;
  o->b = b;
  __atomic_store_n(&desk->given, desk->given + 1);
}

void audio_turn(void){
  static int seen;
  if (!child) return;
  desk->alive++;
  if (!desk->running){
    sleep(1);
    return;
  }
  for (int i = 0; i < PATIENCE && __atomic_load_n(&desk->turns) == seen; i++) sleep(1);
  seen = desk->turns;
}

void audio_levels(int music, int effects){
  if (child) desk->loudness = LOUDNESS(fx_clamp(music, 0, 8), fx_clamp(effects, 0, 8));
}

/* Queue a one-shot sound effect for the audio worker at loudness 1..255. */
void audio_effect(int sound, int loud){
  if (loud <= 0) return;
  give(ORDER_EFFECT, sound, fx_clamp(loud, 0, 255));
}

/* Queue a musical stinger cue tied to a world for the audio worker. */
void audio_moment(int moment, int world){
  give(ORDER_MOMENT, moment, world);
}

/* Switch the active score to `piece`, resetting layer overrides until audio_layers is called. */
void audio_music(int piece){
  if (!child || desk->piece == piece) return;
  desk->layers_for = -1;
  __atomic_store_n(&desk->piece, piece);
}

void audio_layers(int mask){
  if (!child) return;
  desk->layers = mask;
  __atomic_store_n(&desk->layers_for, desk->piece);
}

int audio_music_time(void){
  if (!child || !desk->running) return -1;
  int blocks = __atomic_load_n(&desk->heard) - (desk->piece << PIECE_SHIFT);
  if (blocks >> PIECE_SHIFT) return 0;
  return fx_max((blocks - desk->ahead / 200) * 6 / 25, 0);
}

int audio_dry(void){ return child ? desk->dry : 0; }

/* Update the continuous ambient hum level (0..255) read directly by the audio worker. */
void audio_hum(int which, int near){
  if (child && which >= 0 && which < HUMS) desk->hum[which] = fx_clamp(near, 0, 255);
}

/* Select the room acoustics profile used by the audio worker for reverb and ambience. */
void audio_room(int kind){
  if (child) desk->room = kind;
}
