/* Situations of the whole simulation, kept and returned to; see seek.h.
 *
 * Kept is what the next tick depends on: the world of slot 0, the players, the
 * ends in cleft[] and a few counters. What clefts.c derives from cleft[] for the
 * renderer (pieces, sight links) is not, so there must be no drawing after
 * state_load; ways are drawn by playing them from the beginning.
 *
 * world.c remembers the buttons of the last tick in a variable of its own. That
 * is put right by a tick with these buttons before everything else is
 * overwritten. */
#include "host.h"
#include "../../level.h"
#include "../../clefts.h"
#include "../../world.h"
#include "seek.h"

/* A stretch of memory that belongs to a situation. */
struct Part {
  int* at;
  int words;
};
#define MAX_PARTS 12
static struct Part part[MAX_PARTS];
static int nparts;
static int total;                    /* words of all of them */
static int first[STATE_WORDS];       /* their contents after state_begin */

/* Something more belongs to a situation. */
static void add_part(void* at, int bytes){
  part[nparts].at = at;
  part[nparts++].words = bytes / 4;
  total += bytes / 4;
}

void state_begin(void){
  nparts = 0;
  total = 0;
  add_part(worlds[0].thing, worlds[0].nthings * sizeof(struct Thing));
  add_part(&worlds[0].nthings, sizeof(struct World) - ((char*)&worlds[0].nthings - (char*)&worlds[0]));
  add_part(you, sizeof(you));
  add_part(&nyou, 4);
  add_part(&eyes, 4);
  add_part(&tools, 4);
  add_part(&opened, 4);
  add_part(&warps, 4);
  add_part(&last_number, 4);
  add_part(cleft, nends * sizeof(struct Cleft));
  add_part(world_memory, sizeof(world_memory));
  add_part(diary, sizeof(diary));
  if (total > STATE_WORDS - 64){
    printf("seek: a situation of this region has %d words, more than STATE_WORDS %d allows\n", total, STATE_WORDS);
    exit(3);
  }
  int n = 0;
  for (int i = 0; i < nparts; i++){
    memcpy(first + n, part[i].at, part[i].words * 4);
    n += part[i].words;
  }
}

/* The buttons of the last tick, then for every stretch of words that differ
 * from `first`: where | how many << 16, and the words. A lone -1 ends it. At worst
 * every second word differs, which takes as much room as all of them. */
int state_save(int* to){
  int n = 0;
  int base = 0;
  to[n++] = act_input.buttons;
  for (int i = 0; i < nparts; i++){
    int* is = part[i].at;
    int* was = first + base;
    int words = part[i].words;
    int k = 0;
    while (k < words){
      if (is[k] == was[k]){ k++; continue; }
      int head = n++;
      int from = k;
      while (k < words && is[k] != was[k]) to[n++] = is[k++];
      to[head] = (base + from) | (k - from) << 16;
    }
    base += words;
  }
  to[n++] = -1;
  return n;
}

void state_load(int* from){
  if (act_input.buttons != from[0]){
    struct Input in = {from[0], 0, 0};
    world_tick(&in);
  }
  act_input.buttons = from[0];
  act_input.turn = act_input.look = 0;
  int n = 0;
  int i = 0;
  int base = 0;
  for (int k = 0; k < nparts; k++){
    memcpy(part[k].at, first + n, part[k].words * 4);
    n += part[k].words;
  }
  for (from++; *from != -1; ){
    int at = *from & 65535;
    int words = *from >> 16;
    while (at >= base + part[i].words) base += part[i++].words;
    memcpy(part[i].at + (at - base), from + 1, words * 4);
    from += 1 + words;
  }
  world = &worlds[0];
}

unsigned state_sum(void){
  unsigned sum = act_input.buttons + 1;
  for (int i = 0; i < nparts; i++) for (int k = 0; k < part[i].words; k++) sum = (sum ^ (unsigned)part[i].at[k]) * 16777619u + (sum >> 15);
  return sum;
}
