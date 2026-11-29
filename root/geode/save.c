#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#include "game.h"
#include "plat.h"

/*
 * Saving: the world is a pure function of its seed, so a save holds the seed
 * and the blocks the player has changed since. Changes are kept in an
 * open-addressed table keyed by position; a block changed twice keeps only
 * its latest type.
 *
 * File layout (little-endian words): SAVE_HEADER_WORDS words of header, then
 * one word per changed block (see the entry format below).
 */

#define SAVE_PATH "geode.sav"
#define SAVE_MAGIC 0x444F4547       /* "GEOD" */
#define SAVE_VERSION 1
#define SAVE_HEADER_WORDS 32

/* A table entry: x in bits 0-7, z in 8-15, y in 16-21, CHANGE_USED in bit
 * 22, the block type in bits 24-31. */
#define CHANGE_SLOTS 131072
#define CHANGE_MASK 131071
/* The table is kept under three-quarters full: 98304 changed blocks, about
 * five hundred blasts' worth. */
#define CHANGE_LIMIT 98304
#define CHANGE_USED 0x00400000u
#define CHANGE_KEY_MASK 0x003FFFFFu
#define CHANGE_KEY(x, y, z) ((unsigned)(x) | ((unsigned)(z) << 8) | ((unsigned)(y) << 16))

static unsigned* changes;
static int change_count;
static int changes_dropped;         /* a change found the table at its limit */
static int unsaved;                 /* the player has changed something since the last save or load */

/* The table slot of position `key`: the entry that holds it, or the free
 * slot where it would go. */
static int change_slot(unsigned key){
  unsigned slot = (key * 2654435761u) >> 15;      /* 17 bits: CHANGE_SLOTS */
  while ((changes[slot] & CHANGE_USED) != 0 && (changes[slot] & CHANGE_KEY_MASK) != key){
    slot = (slot + 1) & CHANGE_MASK;
  }
  return (int)slot;
}

void save_note(int x, int y, int z, int type){
  if (changes == NULL){
    changes = (unsigned*)plat_alloc(CHANGE_SLOTS * 4);
    if (changes == NULL) return;
  }
  unsigned key = CHANGE_KEY(x, y, z);
  int slot = change_slot(key);
  if ((changes[slot] & CHANGE_USED) == 0){
    if (change_count >= CHANGE_LIMIT){
      /* The world keeps the change; a save will not have it. */
      changes_dropped = 1;
      return;
    }
    change_count += 1;
  }
  changes[slot] = key | CHANGE_USED | ((unsigned)type << 24);
}

void save_reset(void){
  if (changes != NULL) plat_fill(changes, 0, CHANGE_SLOTS * 4);
  change_count = 0;
  changes_dropped = 0;
  unsaved = 0;
}

int save_incomplete(void){
  return changes_dropped;
}

void save_touch(void){
  unsaved = 1;
}

int save_unsaved(void){
  return unsaved;
}

void save_mark_clean(void){
  unsaved = 0;
}

int save_exists(void){
  int fd = open_existing(SAVE_PATH);
  if (fd < 0) return 0;
  close(fd);
  return 1;
}

int save_write(struct SaveState* state){
  unsigned header[SAVE_HEADER_WORDS];
  for (int i = 0; i < SAVE_HEADER_WORDS; ++i) header[i] = 0;
  header[0] = SAVE_MAGIC;
  header[1] = SAVE_VERSION;
  header[2] = state->seed;
  header[3] = (unsigned)state->time_of_day;
  header[4] = (unsigned)state->player.x;
  header[5] = (unsigned)state->player.y;
  header[6] = (unsigned)state->player.z;
  header[7] = (unsigned)state->player.yaw;
  header[8] = (unsigned)state->player.pitch;
  header[9] = (unsigned)state->player.flying;
  header[10] = (unsigned)state->selected;
  header[11] = (unsigned)change_count;
  for (int i = 0; i < HOTBAR_SLOTS; ++i) header[12 + i] = state->hotbar[i];
  for (int i = 0; i < GEODE_TOTAL; ++i) header[22 + i] = state->found[i];

  int fd = open(SAVE_PATH);
  if (fd < 0) return -1;
  int ok = truncate(fd, 0) >= 0;
  ok = ok && write(fd, header, SAVE_HEADER_WORDS * 4) == SAVE_HEADER_WORDS * 4;
  /* The used entries, gathered into blocks so each write is a decent size. */
  unsigned block[256];
  int filled = 0;
  for (int slot = 0; ok && changes != NULL && slot < CHANGE_SLOTS; ++slot){
    if ((changes[slot] & CHANGE_USED) == 0) continue;
    block[filled] = changes[slot];
    filled += 1;
    if (filled == 256){
      ok = write(fd, block, 1024) == 1024;
      filled = 0;
    }
  }
  if (ok && filled > 0) ok = write(fd, block, (unsigned)filled * 4) == filled * 4;
  close(fd);
  if (ok) unsaved = 0;
  return ok ? 0 : -1;
}

/* Open the save file and read its header into `header`, checking that it is
 * one of ours. Returns the file, ready to read the list of changes from, or
 * -1. */
static int open_save(unsigned* header){
  int fd = open_existing(SAVE_PATH);
  if (fd < 0) return -1;
  if (read(fd, header, SAVE_HEADER_WORDS * 4) != SAVE_HEADER_WORDS * 4 ||
      header[0] != SAVE_MAGIC || header[1] != SAVE_VERSION || header[11] > CHANGE_LIMIT){
    close(fd);
    return -1;
  }
  return fd;
}

int save_read(struct SaveState* state){
  unsigned header[SAVE_HEADER_WORDS];
  int fd = open_save(header);
  if (fd < 0) return -1;
  /* The list of changes must all be there before the game gives up the
   * island it has for this one: read it through, keeping nothing. */
  unsigned block[256];
  int count = (int)header[11];
  int ok = 1;
  while (ok && count > 0){
    int n = count < 256 ? count : 256;
    ok = read(fd, block, (unsigned)n * 4) == n * 4;
    count -= n;
  }
  close(fd);
  if (!ok) return -1;

  state->seed = header[2];
  /* Reduced as an unsigned number: as a signed one, a damaged word could
   * leave a negative time. */
  state->time_of_day = (int)(header[3] % DAY_LENGTH);
  /* A damaged file must not put the player outside the world's arrays. */
  int limit = (WORLD_W << FIX_SHIFT) - FIX_HALF;
  int x = (int)header[4];
  int y = (int)header[5];
  int z = (int)header[6];
  int pitch = (int)header[8];
  state->player.x = x < FIX_HALF ? FIX_HALF : (x > limit ? limit : x);
  state->player.y = y < FIX_ONE ? FIX_ONE : (y > FLY_CEILING ? FLY_CEILING : y);
  state->player.z = z < FIX_HALF ? FIX_HALF : (z > limit ? limit : z);
  state->player.yaw = (int)header[7] & ANGLE_MASK;
  state->player.pitch = pitch < -AIM_MAX ? -AIM_MAX : (pitch > AIM_MAX ? AIM_MAX : pitch);
  state->player.flying = header[9] != 0;
  state->player.vx = 0;
  state->player.vy = 0;
  state->player.vz = 0;
  state->player.on_ground = 0;
  state->selected = (int)(header[10] % HOTBAR_SLOTS);
  for (int i = 0; i < HOTBAR_SLOTS; ++i){
    state->hotbar[i] = (unsigned char)(header[12 + i] < BLOCK_COUNT ? header[12 + i] : BLOCK_STONE);
  }
  for (int i = 0; i < GEODE_TOTAL; ++i) state->found[i] = header[22 + i] != 0;
  return 0;
}

int save_load_changes(void){
  unsigned header[SAVE_HEADER_WORDS];
  int fd = open_save(header);
  save_reset();
  if (fd < 0){
    changes_dropped = 1;
    return -1;
  }
  int count = (int)header[11];
  unsigned block[256];
  int ok = 1;
  while (ok && count > 0){
    int n = count < 256 ? count : 256;
    ok = read(fd, block, (unsigned)n * 4) == n * 4;
    for (int i = 0; ok && i < n; ++i){
      unsigned e = block[i];
      int type = (int)(e >> 24);
      if (type >= BLOCK_COUNT) continue;
      save_note((int)(e & 255), (int)((e >> 16) & 63), (int)((e >> 8) & 255), type);
    }
    count -= n;
  }
  close(fd);
  /* save_read found the whole list a moment ago, so this is a file that
   * changed or failed in between. The island is built from what was read. */
  if (!ok) changes_dropped = 1;
  return ok ? 0 : -1;
}

void save_apply(void){
  if (changes == NULL) return;
  for (int slot = 0; slot < CHANGE_SLOTS; ++slot){
    unsigned e = changes[slot];
    if ((e & CHANGE_USED) == 0) continue;
    int x = (int)(e & 255);
    int z = (int)((e >> 8) & 255);
    int y = (int)((e >> 16) & 63);
    if (x < WORLD_W && z < WORLD_W && y < WORLD_TOP_MAX) VOX(x, y, z) = (unsigned char)(e >> 24);
  }
}
