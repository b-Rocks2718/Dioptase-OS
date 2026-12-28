/* User-mode sound process and shared-memory order queue for SKYFORGE 2; see
 * audio.h for the public interface.
 *
 * The game process updates continuous telemetry slots (air, land cover/slide,
 * water, music, layers, village proximity, room, hums, mechanical spring,
 * engines, Doppler aircraft, missile lock/warning) and posts one-shot orders
 * (effects, drops, shots, radio lines) into a single-producer ring buffer in
 * shared struct Desk. Under Dioptase's sequentially consistent memory model
 * (docs/ISA.md), publishing `given` makes the ring entry visible to the sound
 * process before it reads it.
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
#define ORDER_DROP 2
#define ORDER_SHOT 3
#define ORDER_LINE 4

/* A one-shot order queued from the game process to the sound process. */
struct Order {
  int kind;
  int a;
  int b;
  int c;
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
  int village[VILLAGE_COUNT];
  int room;
  int air_speed;
  int air_height;
  int air_updraft;
  int air_bank;
  int air_flags;
  int land_cover;
  int land_slide;
  int water_kind;
  int water_amount;
  int water_speed;
  int water_pan;
  int hum[HUM_COUNT];
  int spring_tension;
  int spring_winding;
  int spring_near;
  int race_lap;
  int wave;
  int lock_val;
  int warn_val;
  int eng_plane;
  int eng_speed;
  int eng_throttle;
  int eng_flags;
  int oth_kind[OTHER_SLOTS];
  int oth_speed[OTHER_SLOTS];
  int oth_dist[OTHER_SLOTS];
  int oth_approach[OTHER_SLOTS];
  int oth_pan[OTHER_SLOTS];
  int pad;
  int alive;
  int leave;
  /* Status written by the sound process. */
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
    plat_log("skyforge2: audio_init failed; check /skyforge2/data/music.dat\n", 0);
    desk = 0;
    return -1;
  }
  desk->loudness = LOUDNESS(6, 6);
  desk->layers_for = -1;
  desk->room = ROOM_OPEN;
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
  for (int i = 0; i < VILLAGE_COUNT; i++) synth_village(i, desk->village[i]);
  synth_race_lap(desk->race_lap);
  synth_wave(desk->wave);
  synth_air(desk->air_speed, desk->air_height, desk->air_updraft, desk->air_bank, desk->air_flags);
  synth_land(desk->land_cover, desk->land_slide);
  synth_water(desk->water_kind, desk->water_amount, desk->water_speed, desk->water_pan);
  for (int i = 0; i < HUM_COUNT; i++) synth_hum(i, desk->hum[i]);
  synth_spring(desk->spring_tension, desk->spring_winding, desk->spring_near);
  synth_lock(desk->lock_val);
  synth_warn(desk->warn_val);
  synth_engine(desk->eng_plane, desk->eng_speed, desk->eng_throttle, desk->eng_flags);
  for (int i = 0; i < OTHER_SLOTS; i++){
    synth_other(i, desk->oth_kind[i], desk->oth_speed[i], desk->oth_dist[i],
                desk->oth_approach[i], desk->oth_pan[i]);
  }
  while (desk->taken != given){
    struct Order* o = &desk->order[desk->taken & (ORDERS - 1)];
    if (o->kind == ORDER_EFFECT) synth_effect(o->a, o->b);
    else if (o->kind == ORDER_DROP) synth_drop(o->a, o->b, o->c);
    else if (o->kind == ORDER_SHOT) synth_shot(o->a, o->b, o->c);
    else if (o->kind == ORDER_LINE) synth_line_index(o->a);
    __atomic_store_n(&desk->taken, desk->taken + 1);
  }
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
    plat_log("skyforge2: audio_start failed (fork error)\n", 0);
  }
}

void audio_stop(void){
  if (!child) return;
  __atomic_store_n(&desk->leave, 1);
  wait_child(child);
  child = 0;
}

/* Enqueue one order into the shared ring, dropping silently if starved. */
static void give(int kind, int a, int b, int c){
  if (!child) return;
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

void audio_air(int speed, int height_m, int updraft, int bank, int flags){
  if (!child) return;
  desk->air_speed = a_clamp(speed, 0, 20000);
  desk->air_height = a_clamp(height_m, -200, 4000);
  desk->air_updraft = a_clamp(updraft, -255, 255);
  desk->air_bank = a_clamp(bank, 0, 255);
  desk->air_flags = flags;
}

void audio_land(int cover, int slide){
  if (!child) return;
  desk->land_cover = a_clamp(cover, 0, 31);
  desk->land_slide = a_clamp(slide, 0, 255);
}

void audio_drop(int kind, int mass, int speed){
  if (!child) return;
  give(ORDER_DROP, a_clamp(kind, 0, DROP_COUNT - 1), a_clamp(mass, 0, 255), a_clamp(speed, 0, 20000));
}

void audio_water(int kind, int amount, int speed, int pan){
  if (!child) return;
  desk->water_kind = a_clamp(kind, 0, WATER_COUNT - 1);
  desk->water_amount = a_clamp(amount, 0, 255);
  desk->water_speed = a_clamp(speed, 0, 255);
  desk->water_pan = a_clamp(pan, -128, 127);
}

void audio_music(int piece){
  if (!child) return;
  desk->layers_for = -1;
  desk->piece = a_clamp(piece, 0, MUSIC_COUNT - 1);
  __atomic_store_n(&desk->piece_seq, desk->piece_seq + 1);
}

void audio_layers(int mask){
  if (!child) return;
  desk->layers = mask;
  __atomic_store_n(&desk->layers_for, desk->piece);
}

void audio_village(int village, int near){
  if (child && village >= 0 && village < VILLAGE_COUNT){
    desk->village[village] = a_clamp(near, 0, 255);
  }
}

void audio_race_lap(int last_lap){
  if (child) desk->race_lap = last_lap ? 1 : 0;
}

void audio_wave(int wave){
  if (child) desk->wave = a_clamp(wave, 0, 20);
}

void audio_room(int kind){
  if (child && kind >= 0 && kind < ROOM_COUNT) desk->room = kind;
}

void audio_hum(int which, int near){
  if (child && which >= 0 && which < HUM_COUNT) desk->hum[which] = a_clamp(near, 0, 255);
}

void audio_spring(int tension, int winding, int near){
  if (!child) return;
  desk->spring_tension = a_clamp(tension, 0, 255);
  desk->spring_winding = a_clamp(winding, 0, 255);
  desk->spring_near = a_clamp(near, 0, 255);
}

void audio_effect(int sound, int loud){
  if (loud <= 0) return;
  give(ORDER_EFFECT, sound, a_clamp(loud, 0, 255), 0);
}

void audio_shot(int kind, int dist_m, int extra){
  if (!child) return;
  give(ORDER_SHOT, kind, a_clamp(dist_m, 0, 1000), a_clamp(extra, -128, 255));
}

void audio_lock(int lock){
  if (child) desk->lock_val = a_clamp(lock, 0, 256);
}

void audio_warn(int warn){
  if (child) desk->warn_val = a_clamp(warn, 0, 256);
}

void audio_engine(int plane, int speed, int throttle, int flags){
  if (!child) return;
  desk->eng_plane = a_clamp(plane, 0, PLANE_COUNT - 1);
  desk->eng_speed = a_clamp(speed, 0, 24000);
  desk->eng_throttle = a_clamp(throttle, 0, 255);
  desk->eng_flags = flags;
}

void audio_other(int slot, int kind, int speed, int dist_m, int approach, int pan){
  if (!child || slot < 0 || slot >= OTHER_SLOTS) return;
  desk->oth_kind[slot] = a_clamp(kind, 0, OTHER_COUNT - 1);
  desk->oth_speed[slot] = a_clamp(speed, 0, 24000);
  desk->oth_dist[slot] = a_clamp(dist_m, 0, 1000);
  desk->oth_approach[slot] = a_clamp(approach, -20000, 20000);
  desk->oth_pan[slot] = a_clamp(pan, -128, 127);
}

int audio_line(int who, char* text){
  if (!child || !text) return 0;
  int beats = 0;
  int idx = synth_line_lookup(who, text, &beats);
  if (idx < 0) return 0;
  give(ORDER_LINE, idx, 0, 0);
  return beats;
}
