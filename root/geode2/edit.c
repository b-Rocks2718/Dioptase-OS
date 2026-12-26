/* Changing blocks, and remembering what has been changed (game.h). */
#include "game.h"
#include "plat.h"

int g_edit_count;
int g_edit_floats;
static unsigned* edits;
/* Where in the list a place is: a table of 65536 entries, number + 1, looked through
 * from the place's hash on; 0 ends the search. Nothing is ever taken out of it. */
static unsigned short* finder;
#define FINDER_MASK 65535
#define PLACE_BITS 0x00FFFFFF

/* Between edit_begin and edit_end: the box of all that has changed. */
static int gathering;
static int lo[3];
static int hi[3];

static unsigned hash_of(unsigned place){ return (place * 2654435761u) >> 16; }

/* Allocate the edit log and hash index on first use and empty all recorded block changes. */
void edit_clear(void){
  if (!edits){
    edits = (unsigned*)plat_alloc(EDITS_MAX * 4);
    finder = (unsigned short*)plat_alloc((FINDER_MASK + 1) * 2);
  }
  g_edit_count = 0;
  g_edit_floats = 0;
  fill_words((unsigned*)finder, 0, (FINDER_MASK + 1) / 2);
}

unsigned* edit_list(void){ return edits; }

int edit_made(int x, int y, int z){
  unsigned place = (unsigned)(x | z << 8 | y << 16);
  for (unsigned h = hash_of(place); finder[h]; h = (h + 1) & FINDER_MASK) if ((edits[finder[h] - 1] & PLACE_BITS) == place) return 1;
  return 0;
}

/* Remember what a block is now. When the list is full, further places are not. */
static void remember(int x, int y, int z, int type){
  if (type == BLOCK_FLOAT || type == BLOCK_HELM) g_edit_floats = 1;
  unsigned place = (unsigned)(x | z << 8 | y << 16);
  unsigned h = hash_of(place);
  while (finder[h]){
    unsigned* e = &edits[finder[h] - 1];
    if ((*e & PLACE_BITS) == place){
      *e = place | (unsigned)type << 24;
      return;
    }
    h = (h + 1) & FINDER_MASK;
  }
  if (g_edit_count == EDITS_MAX) return;
  edits[g_edit_count] = place | (unsigned)type << 24;
  g_edit_count += 1;
  finder[h] = (unsigned short)g_edit_count;
}

void edit_place(int x, int y, int z, int type){
  VOX(x, y, z) = (unsigned char)type;
  remember(x, y, z, type);
}

/* Replay all loaded edits into the world voxel grid and rebuild the edit hash table. */
void edit_apply(void){
  int count = g_edit_count;
  g_edit_count = 0;
  fill_words((unsigned*)finder, 0, (FINDER_MASK + 1) / 2);
  for (int i = 0; i < count; ++i){
    unsigned e = edits[i];
    int x = (int)(e & 255);
    int z = (int)(e >> 8) & 255;
    int y = (int)(e >> 16) & 127;
    if (x >= WORLD_W || z >= WORLD_W) continue;
    VOX(x, y, z) = (unsigned char)(e >> 24);
    remember(x, y, z, (int)(e >> 24));
  }
}

/* What set_block and set_passing have in common. */
static void change(int x, int y, int z, int type, int keep){
  if (x < 0 || y < 0 || z < 0 || x >= WORLD_W || y >= WORLD_H || z >= WORLD_W) return;
  int before = VOX(x, y, z);
  if (before == type) return;
  world_put(x, y, z, type);
  if (keep) remember(x, y, z, type);
  if (gathering){
    lo[0] = fx_min(lo[0], x);
    lo[1] = fx_min(lo[1], y);
    lo[2] = fx_min(lo[2], z);
    hi[0] = fx_max(hi[0], x);
    hi[1] = fx_max(hi[1], y);
    hi[2] = fx_max(hi[2], z);
  } else light_change(x, y, z, before);
  sim_changed(x, y, z, before);
}

void set_block(int x, int y, int z, int type){ change(x, y, z, type, 1); }
void set_passing(int x, int y, int z, int type){ change(x, y, z, type, 0); }

void edit_begin(void){
  gathering = 1;
  for (int i = 0; i < 3; ++i){
    lo[i] = 1000;
    hi[i] = -1;
  }
}

void edit_end(void){
  gathering = 0;
  if (hi[0] >= 0) light_box(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
}
