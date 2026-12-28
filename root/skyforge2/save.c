/* What is remembered.
 *
 * The state of the game is a whole struct State in each of two files that are written by turns. The last word is a sum over
 * all the others, so that one that was cut off is not taken; the other one is still there then.
 *
 * The land that we have changed is kept in blocks of 32 x 32 cells in a third file: two words, then a table with a half word for each
 * block of the land (its place in the file, plus one, 0: as it always was), then the blocks: ground, water, cover, whose
 * water. A block is written some time after it has changed, one with each beat, so nobody notices. */
#include "game.h"
#include "save.h"
#include "plat.h"
#include "water.h"
#include "shot.h"
#include "land_load.h"

#define SAVE_MAGIC 0x32464B53        /* "SKF2" */
#define SAVE_VERSION 2
#define LAND_FILE "/skyforge2/land0.dat"
#define LAND_FILE_MAGIC 0x444E4C32   /* "2LND" */
#define BLOCKS 4096
#define HEAD_BYTES 8
#define TABLE_BYTES 8192
#define RECORD_BYTES 6144            /* 1024 cells: two half words and two bytes each */
#define KEPT 3                       /* in g_dirty: it is in the file as it is now */
#define REST_BEATS 240               /* a block that is still being worked on waits, */
#define WAIT_BEATS 3600              /* but not for ever: at the banks of a river there is no rest */

/* A file: how often it has been written, the game, the sum. */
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
static int failed;                   /* 1: the disk has not taken what was last written */

static unsigned short where[BLOCKS]; /* the table */
static int records;                  /* in the file */
static int land_failed;              /* 1: the disk has not taken the last square */
static int table_good;               /* 1: the file has a head and a table of this land */
static unsigned record[1536];
static int walk;
static short since[BLOCKS];          /* rounds that a dirty block has been left alone, */
static short waits[BLOCKS];          /* and rounds that it has been dirty at all; a round is 16 beats */

static char* name_of(int which){ return which ? "/skyforge2/save1.dat" : "/skyforge2/save0.dat"; }

/* Over all words but the last one, which holds it. */
static unsigned sum_of(struct SaveFile* f){
  unsigned* w = (unsigned*)f;
  unsigned sum = 0x9E3779B9u;
  for (int i = 0; i < (int)(sizeof(struct SaveFile) / 4) - 1; ++i) sum = (sum << 5 | sum >> 27) ^ w[i];
  return sum;
}

/* Reads one of the two files; it is valid only if length, magic, version and sum are right. */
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
#ifndef HOST_BUILD
  if (valid[turn]) failed = plat_update_file(name_of(turn), (unsigned*)&slots[turn], (unsigned*)&next, sizeof(struct SaveFile) / 4);
  else
#endif
    failed = plat_write_file(name_of(turn), &next, sizeof(struct SaveFile));
  if (failed){
    valid[turn] = 0;                 /* the other file still holds the game as it was before */
    return;
  }
  copy_words((unsigned*)&slots[turn], (unsigned*)&next, sizeof(struct SaveFile) / 4);
  valid[turn] = 1;
  turn = 1 - turn;
}

void save_new(void){
  fill_words((unsigned*)&st, 0, sizeof(struct State) / 4);
  st.planes = 1;
  st.arms = 1 << ARM_MISSILES | 1 << ARM_BOMBS;
  st.arm[1] = ARM_BOMBS;
}

/* ---- The land ---- */

/* Two words before the table: that this is such a file, and over which land it was written (its sum). A later land has other
 * hills, and squares of the old one would stand in it like walls. */
static int land_head[2];

/* Read the table; a file that is not ours, broken or of another land counts as none. 1 if there is one. */
static int land_table(void){
  records = 0;
  table_good = 0;
  if (!plat_read_at(LAND_FILE, 0, land_head, HEAD_BYTES) && land_head[0] == LAND_FILE_MAGIC && land_head[1] == g_land->sum && !plat_read_at(LAND_FILE, HEAD_BYTES, where, TABLE_BYTES)) table_good = 1;
  for (int b = 0; b < BLOCKS; ++b){
    if (!table_good || where[b] > BLOCKS) where[b] = 0;
    if (where[b] > records) records = where[b];
  }
  return table_good;
}

/* The head and the whole table, for the first square of a file. 0, or -1. */
static int land_begin(void){
  land_head[0] = LAND_FILE_MAGIC;
  land_head[1] = g_land->sum;
  table_good = !plat_write_at(LAND_FILE, 0, land_head, HEAD_BYTES) && !plat_write_at(LAND_FILE, HEAD_BYTES, where, TABLE_BYTES);
  return table_good ? 0 : -1;
}

void save_land_look(void){ land_table(); }

void save_land_forget(void){
  for (int b = 0; b < BLOCKS; ++b) where[b] = 0;
  records = 0;
  land_failed = plat_exists(LAND_FILE) && land_begin();
}

void save_land_read(void){
  land_table();
  for (int b = 0; b < BLOCKS; ++b){
    g_dirty[b] = 0;
    since[b] = 0;
    waits[b] = 0;
    if (!where[b]) continue;
    if (plat_read_at(LAND_FILE, HEAD_BYTES + TABLE_BYTES + (where[b] - 1) * RECORD_BYTES, record, RECORD_BYTES)){
      where[b] = 0;
      continue;
    }
    int at = b << 10;
    /* Covers are numbers of a table: whatever a broken disk has made of them stays inside it. */
    for (int i = 1024; i < 1280; ++i) record[i] &= 0x1F1F1F1F;
    g_dirty[b] = KEPT;
    copy_words((unsigned*)(g_ground + at), record, 512);
    copy_words((unsigned*)(g_water + at), record + 512, 512);
    copy_words((unsigned*)(g_cover + at), record + 1024, 256);
    copy_words((unsigned*)(g_from + at), record + 1280, 256);
  }
}

/* The rivers of the land that has been read run on where they were: call it after water_open. */
void save_land_wake(void){
  for (int b = 0; b < BLOCKS; ++b) if (where[b]) water_wake((b & 63) << 5, (b >> 6) << 5, ((b & 63) << 5) + 31, ((b >> 6) << 5) + 31);
}

int save_land_kept(void){ return records; }
int save_failed(void){ return failed || land_failed; }

/* Write a block and, if it is new, its place. */
static void keep(int b){
  int fresh = !where[b];
  int at = b << 10;
  copy_words(record, (unsigned*)(g_ground + at), 512);
  copy_words(record + 512, (unsigned*)(g_water + at), 512);
  copy_words(record + 1024, (unsigned*)(g_cover + at), 256);
  copy_words(record + 1280, (unsigned*)(g_from + at), 256);
  g_dirty[b] = KEPT;
  since[b] = 0;
  waits[b] = 0;
  if (fresh && !table_good && land_begin()){
    land_failed = 1;
    return;
  }
  if (fresh) where[b] = (unsigned short)++records;
  /* First the square, then where it is: a file that was cut off knows nothing of it. */
  if (!plat_write_at(LAND_FILE, HEAD_BYTES + TABLE_BYTES + (where[b] - 1) * RECORD_BYTES, record, RECORD_BYTES) &&
      (!fresh || !plat_write_at(LAND_FILE, HEAD_BYTES + (b * 2 & ~3), where + (b & ~1), 4))){
    land_failed = 0;
    return;
  }
  land_failed = 1;
  if (!fresh) return;
  where[b] = 0;
  --records;
}

void save_land_beat(int all){
  if (all){
    for (int b = 0; b < BLOCKS; ++b) if (g_dirty[b] && g_dirty[b] != KEPT) keep(b);
    return;
  }
  /* A sixteenth of the blocks a beat; of those that have been left alone for a while, one. */
  for (int n = 0; n < BLOCKS / 16; ++n){
    int b = walk;
    walk = (walk + 1) & (BLOCKS - 1);
    if (!g_dirty[b] || g_dirty[b] == KEPT) continue;
    ++waits[b];
    if (g_dirty[b] == 1){
      g_dirty[b] = 2;                /* seen; whoever works on it sets it to 1 again */
      since[b] = 0;
    } else ++since[b];
    if (since[b] * 16 > REST_BEATS || waits[b] * 16 > WAIT_BEATS){
      keep(b);
      return;
    }
  }
}
