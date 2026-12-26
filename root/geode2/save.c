/* What is remembered (game.h). One file holds the state; the changed blocks of each
 * world have a file of their own, with the seeds and where they point. Every file ends
 * with a sum over its words, so that one that is cut off is not taken. */
#include "game.h"
#include "body.h"
#include "plat.h"

#define SAVE_MAGIC 0x32564547        /* "GEV2" */
#define SAVE_NAME "/geode2/save.dat"
#define FREE_SAVE_NAME "/geode2/free.dat"
#define FREE_EDITS_NAME "/geode2/free_world.dat"

struct State st;

/* The edits, seeds and bodies of a world: the count of words of each, then they
 * themselves, then the sum. */
#define SEEDS_MAX 512
#define BUFFER_WORDS (3 + EDITS_MAX + SEEDS_MAX + BODY_SAVE_WORDS + 1)
static unsigned* buffer;
static int bodies_at;                /* where in it the bodies that were read are, and how much */
static int bodies_words;
static char edits_name[] = "/geode2/world0.dat";

static void name_for(int world){ edits_name[13] = (char)(world < 10 ? '0' + world : 'a' + world - 10); }

/* Rotating XOR checksum appended to world edit files so truncated saves are ignored on load. */
static unsigned sum_of(unsigned* words, int count){
  unsigned sum = 0x9E3779B9u;
  for (int i = 0; i < count; ++i) sum = (sum << 5 | sum >> 27) ^ words[i];
  return sum;
}

/* Lazily allocate the scratch buffer used to serialize and load world edits; returns 0 on success or -1. */
static int get_buffer(void){
  if (!buffer) buffer = (unsigned*)plat_alloc(BUFFER_WORDS * 4);
  return buffer ? 0 : -1;
}

void save_edits_write(int world){
  if (get_buffer()) return;
  int seeds = sim_seeds_out(buffer + 3 + g_edit_count, SEEDS_MAX);
  int loose = body_save(buffer + 3 + g_edit_count + seeds, BODY_SAVE_WORDS);
  unsigned* list = edit_list();
  buffer[0] = (unsigned)g_edit_count;
  buffer[1] = (unsigned)seeds;
  buffer[2] = (unsigned)loose;
  for (int i = 0; i < g_edit_count; ++i) buffer[3 + i] = list[i];
  int words = 3 + g_edit_count + seeds + loose;
  buffer[words] = sum_of(buffer, words);
  if (st.free){
    plat_write_file(FREE_EDITS_NAME, buffer, (words + 1) * 4);
    return;
  }
  name_for(world);
  plat_write_file(edits_name, buffer, (words + 1) * 4);
}

void save_edits_read(int world){
  g_edit_count = 0;
  bodies_words = 0;
  sim_seeds_in(NULL, 0);
  if (get_buffer()) return;
  char* path = edits_name;
  if (st.free) path = FREE_EDITS_NAME;
  else name_for(world);
  int bytes = plat_read_file(path, buffer, BUFFER_WORDS * 4);
  int words = bytes / 4 - 1;
  if (words < 3 || buffer[0] > EDITS_MAX || buffer[1] > SEEDS_MAX || buffer[2] > BODY_SAVE_WORDS || words != (int)(buffer[0] + buffer[1] + buffer[2]) + 3) return;
  if (sum_of(buffer, words) != buffer[words]) return;
  unsigned* list = edit_list();
  g_edit_count = (int)buffer[0];
  for (int i = 0; i < g_edit_count; ++i) list[i] = buffer[3 + i];
  sim_seeds_in(buffer + 3 + g_edit_count, (int)buffer[1]);
  bodies_at = 3 + g_edit_count + (int)buffer[1];
  bodies_words = (int)buffer[2];
}

void save_bodies_back(void){
  if (bodies_words) body_load(buffer + bodies_at, bodies_words);
  bodies_words = 0;
}

int save_write(void){
  st.magic = SAVE_MAGIC;
  st.bytes = sizeof(struct State);
  st.x = pl.x;
  st.y = pl.y;
  st.z = pl.z;
  st.yaw = pl.yaw;
  st.pitch = pl.pitch;
  save_edits_write(st.world);
  return plat_write_file(st.free ? FREE_SAVE_NAME : SAVE_NAME, &st, sizeof(struct State));
}

int save_exists(void){
  static struct State other;
  return plat_read_file(SAVE_NAME, &other, sizeof(struct State)) == sizeof(struct State) && other.magic == SAVE_MAGIC && other.bytes == sizeof(struct State);
}

int save_read(void){
  if (!save_exists()) return -1;
  return plat_read_file(SAVE_NAME, &st, sizeof(struct State)) == sizeof(struct State) ? 0 : -1;
}

int save_free_exists(void){
  static struct State other;
  return plat_read_file(FREE_SAVE_NAME, &other, sizeof(struct State)) == sizeof(struct State) && other.magic == SAVE_MAGIC && other.bytes == sizeof(struct State) && other.free;
}

int save_free_read(void){
  if (!save_free_exists()) return -1;
  return plat_read_file(FREE_SAVE_NAME, &st, sizeof(struct State)) == sizeof(struct State) ? 0 : -1;
}

void save_free_new(int seed){
  unsigned none[1];
  none[0] = 0;
  if (plat_exists(FREE_EDITS_NAME)) plat_write_file(FREE_EDITS_NAME, none, 4);
  unsigned char* p = (unsigned char*)&st;
  for (int i = 0; i < (int)sizeof(struct State); ++i) p[i] = 0;
  st.free = 1;
  st.free_seed = seed;
}

void save_new(void){
  /* The files of an older game must not come back in a new one. */
  unsigned none[1];
  none[0] = 0;
  for (int w = 0; w < WORLD_COUNT; ++w){
    name_for(w);
    if (plat_exists(edits_name)) plat_write_file(edits_name, none, 4);
  }
  unsigned char* p = (unsigned char*)&st;
  for (int i = 0; i < (int)sizeof(struct State); ++i) p[i] = 0;
}
