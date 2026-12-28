/* User-mode sound process and shared-memory order queue for OVERDRIVE 2; see
 * audio.h for the public interface.
 *
 * The game process updates continuous telemetry slots (engine, road, surface,
 * nearby vehicles, radio, music, room, hums) and posts one-shot orders
 * (effects, blinkers, passing whooshes, radio speech, pacenotes, station
 * tuning) into a single-producer ring buffer in shared struct Desk. Under
 * Dioptase's sequentially consistent memory model (docs/ISA.md), publishing
 * `given` makes the ring entry visible to the sound process before it reads it.
 *
 * Both processes run on core 0. Once per 60 Hz frame the game calls
 * audio_turn(), refreshing the heartbeat and yielding briefly so the sound
 * process keeps AHEAD bytes buffered in the kernel audio ring. */
#include "../crt/sys.h"
#include "../crt/atomic.h"
#include "../crt/unistd.h"
#include "plat.h"
#include "mix.h"
#include "audio.h"

#define ORDERS 64
#define ORDER_EFFECT 1
#define ORDER_BLINKER 2
#define ORDER_PASS 3
#define ORDER_SAY 4
#define ORDER_SAY_STOP 5
#define ORDER_PACE 6
#define ORDER_TUNE 7
#define ORDER_BULB 8
#define ORDER_LAST_LAP 9
#define ORDER_SHOUT 10

#define SAY_BUF 48                   /* SAY_MAX + 3; NUL-terminated buffer */

/* A one-shot order queued from the game process to the sound process. */
struct Order {
  int kind;
  int a;
  int b;
  int c;
  char text[SAY_BUF];                /* NUL-terminated text for ORDER_SAY */
};

/* Continuous state of one nearby vehicle slot in shared memory. */
struct OtherSlot {
  int kind;
  int speed;
  int dist_m;
  int closing;
  int pan;
};

#define CHUNK 4                      /* 4 blocks = 16 ms synthesized per write */
#define CHUNK_SAMPLES 400            /* CHUNK * BLOCK */
#define CHUNK_BYTES 800              /* <= 1024 byte audio_write syscall limit */
#define AHEAD 4000                   /* target buffered bytes: 80 ms */
#define AHEAD_MOST 12000             /* maximum adaptive / pre-load buffer: 240 ms */
#define NAP 6                        /* jiffies between ring refills (2 ms) */
#define PATIENCE 12                  /* max jiffies audio_turn waits per frame */
#define SILENT_FRAMES 1800           /* 30 s without audio_turn: game exited */

#define LOUDNESS(music, effects) (((music) & 15) | (((effects) & 15) << 4))
#define PIECE_SHIFT 24

/* Clamp an integer into [lo, hi]. */
static int a_clamp(int v, int lo, int hi){ return v < lo ? lo : v > hi ? hi : v; }

/* Shared control block between the game (writer of requests) and the sound
 * process (writer of status). */
struct Desk {
  /* One-shot ring buffer. */
  int given;
  struct Order order[ORDERS];
  /* Continuous controls written by the game. */
  int loudness;
  int piece;
  int piece_seq;
  int layers;
  int layers_for;
  int room;
  int eng_speed;
  int eng_gear;
  int eng_throttle;
  int eng_flags;
  int road_speed;
  int road_phase;
  int surf_ground;
  int surf_drift;
  int surf_charge;
  int surf_scrape;
  int radio_rec;
  int radio_tun;
  int radio_stall;
  int hum[HUM_COUNT];
  struct OtherSlot other[OTHER_COUNT];
  int pad;
  int alive;
  int leave;
  /* Status written by the sound process. */
  int taken;
  int heard;
  int say_busy;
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
    plat_log("overdrive2: audio_init failed; is /overdrive2/data/music.dat present?\n", 0);
    desk = 0;
    return -1;
  }
  desk->loudness = LOUDNESS(6, 6);
  desk->layers_for = -1;
  desk->room = ROOM_OPEN;
  desk->road_phase = -1;
  desk->radio_rec = 255;
  return 0;
}

/* Drain pending shared-memory orders and continuous telemetry into synth.c. */
static void take_orders(void){
  static int loudness = -1;
  static int piece_seq = -1;
  static int layers = -1;
  static int room = -1;
  int given = __atomic_load_n(&desk->given);
  if (desk->loudness != loudness){
    loudness = desk->loudness;
    synth_levels(loudness & 15, (loudness >> 4) & 15);
  }
  if (desk->piece_seq != piece_seq){
    piece_seq = desk->piece_seq;
    synth_music(desk->piece);
    layers = -1;
  }
  if (desk->layers_for == desk->piece && desk->layers != layers){
    layers = desk->layers;
    synth_layers(layers);
  }
  if (desk->room != room){
    room = desk->room;
    synth_room(room);
  }
  synth_engine(desk->eng_speed, desk->eng_gear, desk->eng_throttle, desk->eng_flags);
  synth_road(desk->road_speed, desk->road_phase);
  synth_surface(desk->surf_ground, desk->surf_drift, desk->surf_charge, desk->surf_scrape);
  synth_radio(desk->radio_rec, desk->radio_tun, desk->radio_stall);
  for (int i = 0; i < OTHER_COUNT; i++){
    struct OtherSlot* o = &desk->other[i];
    synth_other(i, o->kind, o->speed, o->dist_m, o->closing, o->pan);
  }
  for (int i = 0; i < HUM_COUNT; i++) synth_hum(i, desk->hum[i]);
  while (desk->taken != given){
    struct Order* o = &desk->order[desk->taken & (ORDERS - 1)];
    if (o->kind == ORDER_EFFECT) synth_effect(o->a, o->b);
    else if (o->kind == ORDER_BLINKER) synth_blinker(o->a, o->b);
    else if (o->kind == ORDER_PASS) synth_pass(o->a, o->b, o->c);
    else if (o->kind == ORDER_SAY) synth_say(o->a, o->text, o->b);
    else if (o->kind == ORDER_SAY_STOP) synth_say_stop();
    else if (o->kind == ORDER_PACE) synth_pace(o->a, o->b, o->c);
    else if (o->kind == ORDER_TUNE){
      synth_tune(o->a);
      layers = -1;
    } else if (o->kind == ORDER_BULB) synth_bulb(o->a);
    else if (o->kind == ORDER_LAST_LAP) synth_last_lap(o->a);
    else if (o->kind == ORDER_SHOUT) synth_shout(o->a, o->b);
    __atomic_store_n(&desk->taken, desk->taken + 1);
  }
  __atomic_store_n(&desk->say_busy, synth_say_busy());
  __atomic_store_n(&desk->heard, (desk->piece << PIECE_SHIFT) | (synth_music_blocks() & ((1 << PIECE_SHIFT) - 1)));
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
    int want = __atomic_load_n(&desk->pad) ? AHEAD_MOST : desk->ahead;
    while (have < want){
      take_orders();
      for (int i = 0; i < CHUNK; i++) synth_block(pcm + i * BLOCK);
      if (desk->running) audio_write(pcm, CHUNK_BYTES);
      have += CHUNK_BYTES;
    }
    if (__atomic_load_n(&desk->pad)) __atomic_store_n(&desk->pad, 0);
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
    plat_log("overdrive2: audio_start failed (fork error)\n", 0);
  }
}

void audio_stop(void){
  if (!child) return;
  __atomic_store_n(&desk->leave, 1);
  wait_child(child);
  child = 0;
}

/* Enqueue one order into the shared ring, dropping silently if starved. */
static void give(int kind, int a, int b, int c, char* text){
  if (!child) return;
  if (desk->given - __atomic_load_n(&desk->taken) >= ORDERS) return;
  struct Order* o = &desk->order[desk->given & (ORDERS - 1)];
  o->kind = kind;
  o->a = a;
  o->b = b;
  o->c = c;
  int i = 0;
  if (text){
    while (text[i] && i < SAY_MAX){
      o->text[i] = text[i];
      i++;
    }
  }
  o->text[i] = 0;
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

void audio_pad(void){
  if (!child || !desk->running) return;
  desk->alive++;
  __atomic_store_n(&desk->pad, 1);
  for (int i = 0; i < PATIENCE * 4 && __atomic_load_n(&desk->pad); i++) sleep(1);
}

void audio_levels(int music, int effects){
  if (child) desk->loudness = LOUDNESS(a_clamp(music, 0, 8), a_clamp(effects, 0, 8));
}

int audio_music_time(void){
  if (!child || !desk->running) return -1;
  int blocks = __atomic_load_n(&desk->heard) - (desk->piece << PIECE_SHIFT);
  if (blocks >> PIECE_SHIFT) return 0;
  int ticks = (blocks - desk->ahead / 200) * 6 / 25;
  return ticks > 0 ? ticks : 0;
}

int audio_dry(void){ return child ? desk->dry : 0; }

void audio_engine(int speed, int gear, int throttle, int flags){
  if (!child) return;
  desk->eng_speed = speed;
  desk->eng_gear = gear;
  desk->eng_throttle = a_clamp(throttle, 0, 255);
  desk->eng_flags = flags;
}

void audio_road(int speed, int phase){
  if (!child) return;
  desk->road_speed = speed;
  desk->road_phase = phase;
}

void audio_surface(int ground, int drift_angle, int drift_charge, int scrape){
  if (!child) return;
  desk->surf_ground = a_clamp(ground, 0, SURF_COUNT - 1);
  desk->surf_drift = a_clamp(drift_angle, 0, 255);
  desk->surf_charge = a_clamp(drift_charge, 0, 3);
  desk->surf_scrape = scrape;
}

void audio_pass(int kind, int speed, int side){
  give(ORDER_PASS, kind, speed, a_clamp(side, -128, 127), 0);
}

void audio_other(int slot, int kind, int speed, int dist_m, int closing, int pan){
  if (!child || slot < 0 || slot >= OTHER_COUNT) return;
  struct OtherSlot* o = &desk->other[slot];
  o->kind = kind;
  o->speed = speed;
  o->dist_m = a_clamp(dist_m, 0, 255);
  o->closing = a_clamp(closing, -12000, 12000);
  o->pan = a_clamp(pan, -128, 127);
}

void audio_music(int piece){
  if (!child) return;
  desk->layers_for = -1;
  desk->piece = piece;
  __atomic_store_n(&desk->piece_seq, desk->piece_seq + 1);
}

void audio_tune(int piece){
  if (!child) return;
  desk->layers_for = -1;
  desk->piece = piece;
  give(ORDER_TUNE, piece, 0, 0, 0);
}

void audio_layers(int mask){
  if (!child) return;
  desk->layers = mask;
  __atomic_store_n(&desk->layers_for, desk->piece);
}

void audio_last_lap(int on){
  give(ORDER_LAST_LAP, on ? 1 : 0, 0, 0, 0);
}

void audio_radio(int reception, int tunnel, int stall){
  if (!child) return;
  desk->radio_rec = a_clamp(reception, 0, 255);
  desk->radio_tun = a_clamp(tunnel, 0, 255);
  desk->radio_stall = a_clamp(stall, 0, 255);
}

void audio_say(int who, char* text, int mood){
  if (!child || !text || !text[0]) return;
  give(ORDER_SAY, who, mood, 0, text);
}

void audio_say_stop(void){
  give(ORDER_SAY_STOP, 0, 0, 0, 0);
}

int audio_say_busy(void){
  return child ? __atomic_load_n(&desk->say_busy) : 0;
}

void audio_pace(int dir, int grade, int flags){
  give(ORDER_PACE, dir, grade, flags, 0);
}

void audio_shout(int driver, int hit){
  give(ORDER_SHOUT, driver, hit ? 1 : 0, 0, 0);
}

void audio_room(int kind){
  if (child && kind >= 0 && kind < ROOM_COUNT) desk->room = kind;
}

void audio_hum(int which, int near){
  if (child && which >= 0 && which < HUM_COUNT) desk->hum[which] = a_clamp(near, 0, 255);
}

void audio_effect(int sound, int loud){
  if (loud <= 0) return;
  give(ORDER_EFFECT, sound, a_clamp(loud, 0, 255), 0, 0);
}

void audio_bulb(int count){
  give(ORDER_BULB, count, 0, 0, 0);
}

void audio_blinker(int side, int rival){
  give(ORDER_BLINKER, side, rival ? 1 : 0, 0, 0);
}
