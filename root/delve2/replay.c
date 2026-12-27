/* DELVE 2 input recordings. A header of six 32-bit words (magic, beat count,
 * run words, Saved words, start mode, entry) precedes the initial Saved, the
 * runs and the checksums. Compare before beat one, after each 600 and at EOF.
 * The last partial interval counts once, as does a game with no input. */
#include "replay.h"
#include "body.h"
#include "plat.h"

#define MAGIC 0x32524c44u            /* DLR2 */
#define HEADER 6
#define SAVED_WORDS (sizeof(struct Saved) / 4)
#define FIRST (HEADER + SAVED_WORDS)
#define CAPACITY 25000               /* 100000 bytes, including checks */
#define CHECKS 1024
/* Low twelve bits count identical beats. Next eighteen hold the controls.
 * Turn and look, when present, share the next word as signed halves.
 * With both flags set the keys stay down and three ten-bit fields
 * give the count, signed turn and signed look, all in this word.
 * A literal run preserves all seven fields for mouse and unusual presses.
 * A zero word is the script player's save and immediate reload. */
#define COUNT 4095
#define MOTION 0x40000000u
#define LITERAL 0x80000000u
#define STEER (MOTION | LITERAL)
#define TEN_BITS 1023
#define INPUT_WORDS (sizeof(struct Input) / 4)

int replay_playing;
static unsigned* tape;

/* Use unsigned arithmetic throughout so wraparound agrees on both machines. */
static unsigned mix(unsigned s, unsigned x){
  return ((s << 5 | s >> 27) ^ x) * 2654435761u;
}

/* Only word-aligned game records with no pointers go into the comparison. */
static unsigned block(unsigned s, void* data, int size){
  unsigned* p = (unsigned*)data;
  for (int i = 0; i < size / 4; ++i) s = mix(s, p[i]);
  return s;
}

/* Include slot identity, but skip stale bytes of objects that no longer exist.
 * Particle pools and their separate random stream depend on drawing frequency. */
static unsigned checksum(void){
  unsigned s = block(0x9e3779b9u, &st, sizeof(struct Saved));
  s = block(s, &pl, sizeof(struct Player));
  s = block(s, &g_staff, sizeof(struct Staff));
  s = mix(mix(mix(s, g_seed), g_ticks), g_stop);
  int things = fx_min(g_region.head->nthing, THINGS_MAX);
  s = block(mix(s, things), items, things * sizeof(struct Item));
  for (int i = 0; i < BEASTS_MAX; ++i)
    if (beasts[i].kind) s = block(mix(s, i), &beasts[i], sizeof(struct Beast));
  for (int i = 0; i < SHOTS_MAX; ++i)
    if (shots[i].kind) s = block(mix(s, i), &shots[i], sizeof(struct Shot));
  for (int i = 0; i < LOOSE_MAX; ++i)
    if (loose[i].kind) s = block(mix(s, i), &loose[i], sizeof(struct Loose));
  for (int i = 0; i < RUNES_MAX; ++i)
    if (runes[i].left) s = block(mix(s, i), &runes[i], sizeof(struct Rune));
  for (int i = 0; i < PATCHES_MAX; ++i)
    if (patches[i].kind) s = block(mix(s, i), &patches[i], sizeof(struct Patch));
  return s;
}

/* plat_read_file on the host probes one byte beyond the limit. */
static int buffer(void){
  if (!tape) tape = (unsigned*)plat_alloc(CAPACITY * 4 + 4);
  return tape ? 0 : -1;
}

/* Steering with unchanged keys leaves ten bits for the run length. */
static int length_of(unsigned code){
  return code & ((code & STEER) == STEER ? TEN_BITS : COUNT);
}

/* Validate all extents before replacing the game. No count may cross the
 * advertised end or consume even one word of the checksums. */
static int valid(int bytes){
  if (bytes < (int)FIRST * 4 || bytes % 4 || tape[0] != MAGIC ||
      tape[1] > (CHECKS - 1) * REPLAY_EVERY || tape[2] > CAPACITY ||
      tape[3] != SAVED_WORDS || tape[4] > REPLAY_RESUME) return 0;
  if ((int)tape[5] < -1 || (int)tape[5] >= THINGS_MAX ||
      (tape[4] != REPLAY_RESUME && (int)tape[5] != -1)) return 0;
  int left = tape[1];
  int end = FIRST + tape[2];
  if (end + 1 + (left + REPLAY_EVERY - 1) / REPLAY_EVERY != bytes / 4) return 0;
  int p = FIRST;
  while (p < end){
    unsigned code = tape[p++];
    if (!code) continue;
    int count = length_of(code);
    int since = (tape[1] - left) % REPLAY_EVERY;
    if (!count || count > left || count > REPLAY_EVERY - since) return 0;
    left -= count;
    if ((code & STEER) == LITERAL) p += INPUT_WORDS;
    if ((code & STEER) == MOTION) p += 1;
  }
  return p == end && !left;
}

/* Match the host player's three ways of starting, before any region-specific
 * random choices or changes to progress. */
static int start(void){
  game_replay_reset();
  copy_words((unsigned*)&st, tape + HEADER, SAVED_WORDS);
  if (st.region < 0 || st.region >= REGIONS) return -1;
  if (tape[4] == REPLAY_NEW) return game_from_start();
  if (tape[4] == REPLAY_RESUME) return st.bed == (int)tape[5] ? game_go_on() : -1;
  pl.flames = flames_most();
  pl.breath = breath_most();
  return realm_enter(st.region, -1);
}

/* Restore every input field for each beat, even within a run. A fade can
 * swallow keys, and slow time can defer one press to a later tick. */
static int play_runs(char* path){
  if (start()) return -1;
  int end = FIRST + tape[2];
  int p = FIRST;
  int beat = 0;
  int held = 0;
  int check = end;
  for (;;){
    while (p < end && !tape[p]){
      if (game_go_on()) return -1;
      p += 1;
    }
    if (p == end || beat % REPLAY_EVERY == 0){
      unsigned got = checksum();
      unsigned wanted = tape[check++];
      if (got != wanted){
        int args[6] = {0};
        args[0] = (int)path;
        args[1] = beat;
        args[2] = wanted;
        args[3] = got;
        plat_log("delve2 replay %s after %d beats: expected %x, got %x\n", args);
        return beat + 1;
      }
    }
    if (p == end) return 0;
    unsigned code = tape[p++];
    int count = length_of(code);
    int data = p;
    if ((code & STEER) == LITERAL) p += INPUT_WORDS;
    if ((code & STEER) == MOTION) p += 1;
    for (int i = 0; i < count; ++i){
      struct Input in;
      if ((code & STEER) == LITERAL) copy_words((unsigned*)&in, tape + data, INPUT_WORDS);
      else {
        unsigned turn = (code & STEER) == MOTION ? tape[data] : 0;
        in.held = (code & (MOTION - 1)) >> 12;
        in.turn = (int)turn >> 16;
        in.look = (int)(turn << 16) >> 16;
        if ((code & STEER) == STEER){
          in.held = held;
          in.turn = (int)(code << 12) >> 22;
          in.look = (int)(code << 2) >> 22;
        }
        in.pressed = in.held & ~held;
        in.hand_x = 0;
        in.hand_y = 0;
        in.scroll = 0;
      }
      held = in.held;
      game_beat(&in);
      beat += 1;
    }
  }
}

/* Leave normal saving enabled even on a mismatch. */
int replay_play(char* path){
  if (buffer() || !valid(plat_read_file(path, tape, CAPACITY * 4))) return -1;
  replay_playing = 1;
  int result = play_runs(path);
  replay_playing = 0;
  return result;
}

#ifdef DELVE_HOST
static unsigned sums[CHECKS];
static int used, beats, checks, last, previous, failed;

/* Copy the start before entering, since entry itself can change st. */
void replay_begin(int mode, int entry){
  failed = buffer();
  if (failed) return;
  tape[0] = MAGIC;
  tape[3] = SAVED_WORDS;
  tape[4] = mode;
  tape[5] = entry;
  copy_words(tape + HEADER, (unsigned*)&st, SAVED_WORDS);
  used = FIRST;
  beats = checks = last = previous = 0;
}

/* A reload has no duration. Keep it on the same side of a checkpoint as
 * the next beat, including when the script ends with the reload. */
void replay_reload(void){
  if (failed || used >= CAPACITY){ failed = 1; return; }
  tape[used++] = 0;
  last = 0;
}

/* Cut a run at every checkpoint, so the player checks between whole runs. */
void replay_note(struct Input* in){
  if (failed) return;
  if (beats % REPLAY_EVERY == 0){
    if (checks >= CHECKS - 1){ failed = 1; return; }
    sums[checks++] = checksum();
    last = 0;
  }
  beats += 1;
  unsigned code = (unsigned)in->held << 12;
  unsigned turn = (unsigned)in->turn << 16 | ((unsigned)in->look & 65535);
  if (turn) code |= MOTION;
  if ((unsigned)in->held >= (1u << 18) || in->pressed != (in->held & ~previous) ||
      in->hand_x || in->hand_y || in->scroll || in->turn != (short)in->turn ||
      in->look != (short)in->look) code = LITERAL;
  if (code != LITERAL && turn && in->held == previous &&
      in->turn >= -512 && in->turn < 512 && in->look >= -512 && in->look < 512){
    code = STEER | ((in->turn & TEN_BITS) << 10) | ((in->look & TEN_BITS) << 20);
    turn = 0;
  }
  previous = in->held;
  unsigned mask = (code & STEER) == STEER ? TEN_BITS : COUNT;
  if (code != LITERAL && last && (tape[last] & ~mask) == code &&
      (!turn || tape[last + 1] == turn)){
    tape[last] += 1;
    return;
  }
  int extra = code == LITERAL ? INPUT_WORDS : turn != 0;
  if (used + 1 + extra > CAPACITY){ failed = 1; return; }
  last = used;
  tape[used++] = code | 1;
  if (code == LITERAL) copy_words(tape + used, (unsigned*)in, INPUT_WORDS);
  else if (turn) tape[used] = turn;
  used += extra;
}

/* Do not publish a prefix if either buffer ran out. */
int replay_end(char* path){
  if (failed || used + checks + 1 > CAPACITY) return -1;
  tape[1] = beats;
  tape[2] = used - FIRST;
  copy_words(tape + used, sums, checks);
  tape[used + checks] = checksum();
  return plat_write_file(path, tape, (used + checks + 1) * 4);
}
#endif
