/* Recordings of play (replay.h). */
#include "game.h"
#include "body.h"
#include "plat.h"
#include "replay.h"

static unsigned* words;              /* the recording: its head, the state, the runs */
static unsigned* sums;               /* those that belong to the one that is being written */
static int used;
static int ticks;
static int sum_count;
#define SUMS_MAX 1024

/* Rotate each word into the running checksum before the next multiply. */
static unsigned mix(unsigned sum, unsigned v){ return ((sum << 5 | sum >> 27) ^ v) * 2654435761u; }

/* A piece of memory, word by word. */
static unsigned mix_words(unsigned sum, unsigned* p, int n){
  for (; n > 0; --n) sum = mix(sum, *p++);
  return sum;
}

/* Compare gameplay, leaving presentation and device timing out of the sum. */
unsigned replay_sum(void){
  unsigned sum = 0x9E3779B9u;
  sum = mix_words(sum, (unsigned*)&st, sizeof(struct State) / 4);
  sum = mix(sum, (unsigned)pl.x);
  sum = mix(sum, (unsigned)pl.y);
  sum = mix(sum, (unsigned)pl.z);
  sum = mix(sum, (unsigned)pl.vx);
  sum = mix(sum, (unsigned)pl.vy);
  sum = mix(sum, (unsigned)pl.vz);
  sum = mix(sum, (unsigned)pl.yaw);
  sum = mix(sum, (unsigned)pl.pitch);
  sum = mix(sum, (unsigned)pl.lamp);
  sum = mix(sum, g_seed);
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (!t->kind) continue;
    sum = mix(sum, (unsigned)(t->kind | t->state << 16));
    sum = mix(sum, (unsigned)t->x);
    sum = mix(sum, (unsigned)t->y);
    sum = mix(sum, (unsigned)t->z);
  }
  for (int i = 0; i < BODIES_MAX; ++i){
    struct Body* b = &bodies[i];
    if (!b->used) continue;
    sum = mix(sum, (unsigned)b->x);
    sum = mix(sum, (unsigned)b->y);
    sum = mix(sum, (unsigned)b->z);
    sum = mix(sum, (unsigned)b->yaw);
    sum = mix(sum, (unsigned)b->blocks);
  }
  return mix_words(mix(sum, (unsigned)g_edit_count), edit_list(), g_edit_count);
}

/* Reuse the run and checkpoint buffers across successive recordings. */
static int get_memory(void){
  if (!words) words = (unsigned*)plat_alloc(REPLAY_WORDS * 4);
  if (!sums) sums = (unsigned*)plat_alloc(SUMS_MAX * 4);
  return words && sums ? 0 : -1;
}

/* ---- playing ---- */

/* Report the values as well as the tick, including the final checkpoint. */
static int differs(char* path, int tick, unsigned expected){
  unsigned actual = replay_sum();
  if (actual == expected) return 0;
  int args[6] = {0};
  args[0] = (int)path;
  args[1] = tick;
  args[2] = (int)expected;
  args[3] = (int)actual;
  plat_log("geode2 replay %s after %d ticks: expected %x, got %x\n", args);
  return 1;
}

/* Check the run and sum extents before entering a world. A truncated run
 * stream must not make the loop read past the last checkpoint. */
int replay_play(char* path){
  struct Input in;
  if (get_memory()) return -1;
  int bytes = plat_read_file(path, words, REPLAY_WORDS * 4);
  int state = sizeof(struct State) / 4;
  if (bytes < (REPLAY_HEAD + state) * 4 || bytes % 4 || words[0] != REPLAY_MAGIC ||
      words[3] != (unsigned)state || words[2] > REPLAY_WORDS || words[2] % 3 ||
      words[1] > (SUMS_MAX - 1) * REPLAY_EVERY) return -1;
  int most = (int)words[1];
  int checks = (most + REPLAY_EVERY - 1) / REPLAY_EVERY + 1;
  if (REPLAY_HEAD + state + (int)words[2] + checks != bytes / 4) return -1;
  unsigned* run = words + REPLAY_HEAD + state;
  unsigned* sum = run + words[2];
  int remaining = most;
  for (unsigned* p = run; p != sum; p += 3){
    int count = (int)(p[0] & 0xFFFF);
    if (!count || count > remaining) return -1;
    remaining -= count;
  }
  if (remaining) return -1;
  save_new();
  unsigned* to = (unsigned*)&st;
  for (int i = 0; i < state; ++i) to[i] = words[REPLAY_HEAD + i];
  if (st.world < 0 || st.world >= WORLD_COUNT) return -1;
  g_ticks = 0;
  g_seed = 1;
  /* A recording begins in a fresh process on the host. In a batch the
   * previous player's stride would change when a footstep alerts a creature. */
  fill_words((unsigned*)&pl, 0, sizeof(struct Player) / 4);
  pl.lamp = lamp_full();
  if (realm_enter(st.world, MARK_START, 0)) return -1;
  /* The recording was begun inside; what entering changes has been counted already. */
  for (int i = 0; i < state; ++i) to[i] = words[REPLAY_HEAD + i];
  /* Original door recordings have no saved position. A placed start
   * uses the normal save coordinates and needs no new replay format. */
  if (st.x || st.y || st.z){
    player_place(st.x, st.y, st.z, st.yaw);
    pl.pitch = st.pitch;
  }
  int before = 0;
  int t = 0;
  while (t < most){
    int n = (int)(run[0] & 0xFFFF);
    in.held = (int)(run[0] >> 16);
    in.turn = (int)run[1] >> 16;
    in.look = (int)(run[1] << 16) >> 16;
    in.slot = (int)(run[2] & 255);
    in.scroll = (int)(run[2] << 16) >> 24;
    run += 3;
    for (; n > 0; --n){
      int held = in.held;
      in.pressed = held & ~before;
      before = held;
      if (t % REPLAY_EVERY == 0 && differs(path, t, *sum++)) return t + 1;
      game_tick(&in);
      in.held = held;
      t += 1;
    }
  }
  return differs(path, t, *sum) ? t + 1 : 0;
}

/* ---- writing ---- */

void replay_begin(void){
  if (get_memory()) return;
  int state = sizeof(struct State) / 4;
  /* A tour may place the player before its first input, for example on
   * a moving deck. Include that position in the initial state and its sum. */
  st.x = pl.x;
  st.y = pl.y;
  st.z = pl.z;
  st.yaw = pl.yaw;
  st.pitch = pl.pitch;
  unsigned* from = (unsigned*)&st;
  words[0] = REPLAY_MAGIC;
  words[3] = (unsigned)state;
  for (int i = 0; i < state; ++i) words[REPLAY_HEAD + i] = from[i];
  used = REPLAY_HEAD + state;
  ticks = 0;
  sum_count = 0;
}

/* Count equal consecutive input samples as a single run, retaining checkpoint timing. */
void replay_note(struct Input* in){
  int first = REPLAY_HEAD + sizeof(struct State) / 4;
  unsigned turn = (unsigned)in->turn << 16 | ((unsigned)in->look & 0xFFFF);
  unsigned other = (unsigned)(in->slot & 255) | ((unsigned)in->scroll & 255) << 8;
  if (ticks % REPLAY_EVERY == 0 && sum_count < SUMS_MAX) sums[sum_count++] = replay_sum();
  ticks += 1;
  if (used > first){
    unsigned* last = words + used - 3;
    if (last[0] >> 16 == (unsigned)in->held && last[1] == turn && last[2] == other && (last[0] & 0xFFFF) < 0xFFFF){
      last[0] += 1;
      return;
    }
  }
  if (used + 3 + SUMS_MAX > REPLAY_WORDS) return;
  words[used] = 1 | (unsigned)in->held << 16;
  words[used + 1] = turn;
  words[used + 2] = other;
  used += 3;
}

/* Close the last run with the final checksum and lend the caller the output buffer. */
int replay_end(unsigned** out){
  int first = REPLAY_HEAD + sizeof(struct State) / 4;
  words[1] = (unsigned)ticks;
  words[2] = (unsigned)(used - first);
  if (sum_count < SUMS_MAX) sums[sum_count++] = replay_sum();
  for (int i = 0; i < sum_count; ++i) words[used + i] = sums[i];
  *out = words;
  return used + sum_count;
}
