/*
 * OVERDRIVE Persistent Records & 3D Ghost Replay Storage (/overdrive/records.dat).
 *
 * Dioptase-OS read()/write() traps transfer at most 1024 bytes per syscall
 * (docs/syscalls.md), so file I/O loops cleanly in 512-byte chunks.
 */

#include "overdrive.h"

#ifdef HOST_TEST
#include <stdio.h>
#else
#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#endif

struct SaveData g_save;
struct GhostFrame g_rec_ghost[MAX_GHOST_FRAMES];
int g_rec_ghost_len = 0;

static void records_seed_defaults(void) {
  int i;
  g_save.magic = REC_MAGIC;
  for (i = 0; i < NUM_BIOMES; ++i) {
    g_save.best_time_ticks[i] = 0;
    g_save.ghost_len[i] = 0;
  }
  /* Iconic arcade baseline leaderboard to chase! */
  {
    const char* tags[MAX_HIGHSCORES] = { "NEO", "APX", "SOL", "KIT", "VTX", "DIO" };
    const int scs[MAX_HIGHSCORES] = { 28500, 24000, 19500, 15200, 11800, 8500 };
    for (i = 0; i < MAX_HIGHSCORES; ++i) {
      g_save.scores[i].tag[0] = tags[i][0];
      g_save.scores[i].tag[1] = tags[i][1];
      g_save.scores[i].tag[2] = tags[i][2];
      g_save.scores[i].tag[3] = 0;
      g_save.scores[i].score = scs[i];
      g_save.scores[i].mode = (unsigned char)(i & 1);
      g_save.scores[i].car_class = (unsigned char)(i % 3);
      g_save.scores[i].biome = (unsigned char)(i % NUM_BIOMES);
      g_save.scores[i].grade = (unsigned char)(i < 2 ? 0 : (i < 4 ? 1 : 2));
    }
  }
}

void records_load(void) {
#ifdef HOST_TEST
  records_seed_defaults();
#else
  int fd = open_existing("/overdrive/records.dat");
  unsigned char* ptr = (unsigned char*)&g_save;
  int total = (int)sizeof(struct SaveData);
  int got = 0;
  if (fd < 0) {
    records_seed_defaults();
    return;
  }
  while (got < total) {
    int want = total - got;
    int n;
    if (want > 512) want = 512;
    n = read(fd, ptr + got, want);
    if (n <= 0) break;
    got += n;
  }
  close(fd);
  if (got != total || g_save.magic != REC_MAGIC) {
    records_seed_defaults();
  }
#endif
}

void records_save(void) {
#ifdef HOST_TEST
  /* Host tests keep records in memory. */
#else
  int fd;
  unsigned char* ptr = (unsigned char*)&g_save;
  int total = (int)sizeof(struct SaveData);
  int sent = 0;
  g_save.magic = REC_MAGIC;
  mkdir("/overdrive");
  unlink("/overdrive/records.dat");
  fd = open("/overdrive/records.dat");
  if (fd < 0) return;
  while (sent < total) {
    int want = total - sent;
    int n;
    if (want > 512) want = 512;
    n = write(fd, ptr + sent, want);
    if (n <= 0) break;
    sent += n;
  }
  close(fd);
#endif
}

int records_submit_score(int score, int mode, int car_class, int biome, int grade) {
  int i, slot = -1;
  for (i = 0; i < MAX_HIGHSCORES; ++i) {
    if (score > g_save.scores[i].score) {
      slot = i;
      break;
    }
  }
  if (slot < 0) return -1;
  for (i = MAX_HIGHSCORES - 1; i > slot; --i) {
    g_save.scores[i] = g_save.scores[i - 1];
  }
  g_save.scores[slot].tag[0] = 'Y';
  g_save.scores[slot].tag[1] = 'O';
  g_save.scores[slot].tag[2] = 'U';
  g_save.scores[slot].tag[3] = 0;
  g_save.scores[slot].score = score;
  g_save.scores[slot].mode = (unsigned char)mode;
  g_save.scores[slot].car_class = (unsigned char)car_class;
  g_save.scores[slot].biome = (unsigned char)biome;
  g_save.scores[slot].grade = (unsigned char)grade;
  records_save();
  return slot;
}

int records_submit_time(int biome, int ticks, struct GhostFrame* ghost, int len) {
  int b = clamp_i(biome, 0, NUM_BIOMES - 1);
  int i;
  if (g_save.best_time_ticks[b] == 0 || ticks < g_save.best_time_ticks[b]) {
    g_save.best_time_ticks[b] = ticks;
    if (len > MAX_GHOST_FRAMES) len = MAX_GHOST_FRAMES;
    g_save.ghost_len[b] = len;
    for (i = 0; i < len; ++i) {
      g_save.ghosts[b][i] = ghost[i];
    }
    records_save();
    return 1;
  }
  return 0;
}
