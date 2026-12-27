/* What is remembered: a whole struct State in each of two files that are written by turns. The last word
 * is a sum over all the others, so that one that was cut off is not taken; the other one is still there
 * then. */
#include "game.h"
#include "save.h"
#include "plat.h"

#define SAVE_MAGIC 0x3253444F        /* "ODS2" */
#define SAVE_VERSION 1

/* A file: how often it has been written, the night, the sum. */
struct SaveFile {
  int magic;
  int version;
  int times;
  struct State state;
  unsigned sum;
};
static struct SaveFile slots[2];     /* the last good image of each */
static struct SaveFile next;
static int valid[2];
static int turn;                     /* the one that is written next */
static int times;

static char* name_of(int which){ return which ? "/overdrive2/save1.dat" : "/overdrive2/save0.dat"; }

static unsigned sum_of(struct SaveFile* f){
  unsigned* w = (unsigned*)f;
  unsigned sum = 0x9E3779B9u;
  for (int i = 0; i < (int)(sizeof(struct SaveFile) / 4) - 1; ++i) sum = (sum << 5 | sum >> 27) ^ w[i];
  return sum;
}

static int take(int which){
  struct SaveFile* f = &slots[which];
  valid[which] = plat_read_file(name_of(which), f, sizeof(struct SaveFile)) == (int)sizeof(struct SaveFile) && f->magic == SAVE_MAGIC &&
                 f->version == SAVE_VERSION && f->sum == sum_of(f);
  return valid[which];
}

int save_read(void){
  int best = -1;
  for (int k = 0; k < 2; ++k) if (take(k) && (best < 0 || slots[k].times > slots[best].times)) best = k;
  if (best < 0) return -1;
  copy_words((unsigned*)&st, (unsigned*)&slots[best].state, sizeof(struct State) / 4);
  times = slots[best].times;
  turn = 1 - best;
  return 0;
}

void save_write(void){
  next.magic = SAVE_MAGIC;
  next.version = SAVE_VERSION;
  next.times = ++times;
  copy_words((unsigned*)&next.state, (unsigned*)&st, sizeof(struct State) / 4);
  next.sum = sum_of(&next);
  int failed;
#ifndef HOST_BUILD
  if (valid[turn]) failed = plat_update_file(name_of(turn), (unsigned*)&slots[turn], (unsigned*)&next, sizeof(struct SaveFile) / 4);
  else
#endif
    failed = plat_write_file(name_of(turn), &next, sizeof(struct SaveFile));
  if (failed){
    int args[1];
    valid[turn] = 0;
    args[0] = (int)name_of(turn);
    plat_log("overdrive2: saving to %s failed; is the disk full?\n", args);
    return;
  }
  copy_words((unsigned*)&slots[turn], (unsigned*)&next, sizeof(struct SaveFile) / 4);
  valid[turn] = 1;
  turn = 1 - turn;
}

void save_new(void){
  fill_words((unsigned*)&st, 0, sizeof(struct State) / 4);
  st.lamps = 4;
  st.radio = 0;                      /* the station */
  st.cassettes = 1 << MUSIC_CORNICHE;
}
