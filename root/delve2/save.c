/* What is remembered (game.h): a complete image in each slot. Its last word is a sum over all the
 * others, so that one that was cut off is not taken; and there are two of them, written by
 * turns, so that the other is still there then. */
#include "game.h"
#include "nightmare.h"
#include "plat.h"
#include "replay.h"
#include "chart.h"

#define SAVE_MAGIC 0x32564C44        /* "DLV2" */
static char* names[2];
static int turn;                     /* which is written next */

struct Saved st;

/* A file: what is remembered, where one has been, how often it has been written, the sum. */
struct SaveFile {
  struct Saved saved;
  struct Chart chart;
  int times;
  unsigned sum;
};
static struct SaveFile file;
/* Only the game process reads and writes the slots. Keep the last verified
 * or completely written image of each. A failed write invalidates that
 * copy and leaves the other slot as the recovery point. */
static struct SaveFile slots[2];
static int valid[2];
static int times;

/* Populate the two alternating save slot paths (bcc avoids pointer initializers in static arrays). */
static void names_set(void){
  names[0] = "/delve2/save0.dat";
  names[1] = "/delve2/save1.dat";
}

/* Compute the rotating XOR checksum over all words of a SaveFile preceding its trailing sum field. */
static unsigned sum_of(struct SaveFile* f){
  unsigned* w = (unsigned*)f;
  unsigned sum = 0x9E3779B9u;
  for (int i = 0; i < (int)(sizeof(struct SaveFile) / 4) - 1; ++i) sum = (sum << 5 | sum >> 27) ^ w[i];
  return sum;
}

/* Copy whole words. */
static void copy(struct Saved* to, struct Saved* from){
  int* a = (int*)to;
  int* b = (int*)from;
  for (int i = 0; i < (int)(sizeof(struct Saved) / 4); ++i) a[i] = b[i];
}

/* Start with empty progress, keeping the sequence and the next slot.
 * Otherwise a first write in a new process can look older than the
 * previous game's surviving file and be ignored on the next load. */
void save_new(void){
  if (!times) save_read();
  int* a = (int*)&st;
  for (int i = 0; i < (int)(sizeof(struct Saved) / 4); ++i) a[i] = 0;
  st.magic = SAVE_MAGIC;
  st.bed = -1;
  fill_words((unsigned*)&g_chart, 0, sizeof(struct Chart) / 4);
}

/* Read one of the two; whether it is good. */
static int take(int which){
  names_set();
  struct SaveFile* f = &slots[which];
  valid[which] = plat_read_file(names[which], f, sizeof(struct SaveFile)) == (int)sizeof(struct SaveFile) &&
                 f->saved.magic == SAVE_MAGIC && f->sum == sum_of(f);
  return valid[which];
}

/* Read each slot just once. Keep the newer verified image even when
 * the other slot is truncated or its checksum is wrong. */
int save_read(void){
  int best = -1;
  for (int k = 0; k < 2; ++k)
    if (take(k) && (best < 0 || slots[k].times > slots[best].times)) best = k;
  if (best < 0) return -1;
  copy(&st, &slots[best].saved);
  copy_words((unsigned*)&g_chart, (unsigned*)&slots[best].chart, sizeof(struct Chart) / 4);
  times = slots[best].times;
  turn = 1 - best;
  return 0;
}

/* Return 1 if either save slot holds a complete, checksum-valid SaveFile. */
int save_exists(void){ return take(0) || take(1); }

/* Publish progress to the older slot and rotate only after a complete write. */
void save_write(void){
  if (replay_playing || g_harder) return;
  names_set();
  copy(&file.saved, &st);
  chart_count();
  copy_words((unsigned*)&file.chart, (unsigned*)&g_chart, sizeof(struct Chart) / 4);
  times += 1;
  file.times = times;
  file.sum = sum_of(&file);
  int failed;
#ifndef DELVE_HOST
  if (valid[turn])
    failed = plat_update_file(names[turn], (unsigned*)&slots[turn], (unsigned*)&file, sizeof(struct SaveFile) / 4);
  else
#endif
    failed = plat_write_file(names[turn], &file, sizeof(struct SaveFile));
  if (failed){
    valid[turn] = 0;
    int args[1];
    args[0] = (int)names[turn];
    plat_log("delve2: saving %s failed, check free disk space\n", args);
    return;
  }
  copy_words((unsigned*)&slots[turn], (unsigned*)&file, sizeof(struct SaveFile) / 4);
  valid[turn] = 1;
  turn = 1 - turn;
}

int* region_own(void){ return &st.own[st.region * 16]; }
