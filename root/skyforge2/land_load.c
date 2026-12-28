/* The initial land is a trusted game asset. Check its size, version and word sum before
 * following offsets. The tables stay mapped in user mode. Only the maps need unpacking.
 * Every 32 x 32 block starts afresh so no worker ever waits for a neighbouring page. */
#include "land.h"
#include "land_load.h"
#include "stamp.h"
#include "plat.h"

struct LandHeader* g_land;
struct LandThing* g_things;
struct LandPlace* g_places;
static unsigned char* file;

/* Validate the build before giving the workers access to any of its tables. */
int land_open(void){
  int bytes = 0;
  file = (unsigned char*)plat_map_file("/skyforge2/data/land.dat", &bytes);
  struct LandHeader* h = (struct LandHeader*)file;
  if (!file || bytes < (int)sizeof(struct LandHeader) || (bytes & 3) ||
      h->magic != LAND_MAGIC || h->version != LAND_VERSION || h->bytes != bytes){
    plat_log("skyforge2: cannot load data/land.dat (%d bytes), rebuild with tools/world/compile.py\n", &bytes);
    return -1;
  }
  unsigned sum = 0;
  unsigned* words = (unsigned*)file;
  for (int j = 0; j < bytes / 4; ++j) sum += words[j];
  if (sum - (unsigned)h->sum != (unsigned)h->sum){
    plat_log("skyforge2: checksum mismatch in data/land.dat (%d bytes), rebuild the land\n", &bytes);
    return -1;
  }
  g_land = h;
  g_sea = h->sea;
  g_things = (struct LandThing*)(file + h->at_things);
  g_places = (struct LandPlace*)(file + h->at_places);
  return stamp_init();
}

/* Strings in the file have word-aligned starts and a trailing zero. */
char* land_name(int i){
  if (i < 0 || i >= g_land->nname) return "";
  int* offsets = (int*)(file + g_land->at_names);
  return (char*)(file + offsets[i]);
}

#define BLOCK_SIDE 32
#define BLOCK_AREA 1024
#define COVER_BITS 5

/* Each row holds 32 biased residuals at a fixed width, low bits first. The first
 * is padding: its height is in the west edge. Integrate eastward differences from
 * the previous row, using modulo 65536 arithmetic at the destination. */
static unsigned short* heights(unsigned char* block, unsigned short* out){
  unsigned short* west = (unsigned short*)block;
  unsigned char* widths = block + BLOCK_SIDE * 2;
  unsigned* src = (unsigned*)(widths + BLOCK_SIDE);
  for (int y = 0; y < BLOCK_SIDE; ++y){
    int bits = widths[y];
    int bias = 1 << (bits - 1);
    unsigned mask = (1u << bits) - 1;
    int delta = west[y];
    if (y) delta -= out[-BLOCK_SIDE];
    unsigned buf = 0;
    int remaining = 0;
    for (int x = 0; x < BLOCK_SIDE; ++x){
      unsigned value = buf;
      if (remaining < bits){
        unsigned word = *src++;
        value |= word << remaining;
        buf = word >> (bits - remaining);
        remaining += 32;
      } else buf >>= bits;
      remaining -= bits;
      delta += (int)(value & mask) - bias;
      out[x] = (unsigned short)(delta + (y ? out[x - BLOCK_SIDE] : 0));
    }
    out += BLOCK_SIDE;
  }
  return (unsigned short*)src;
}

/* Runs never cross a page. Level zero means dry, so water needs very few runs
 * even where the sea floor changes height at every step. */
void land_unpack(int from, int to){
  int* starts = (int*)(file + g_land->at_blocks);
  for (int i = from; i < to; ++i){
    int first = i * BLOCK_AREA, end = first + BLOCK_AREA;
    unsigned short* p = heights(file + starts[i], g_ground + first);
    int at = first;
    while (at < end){
      int run = *p++;
      int stop = at + (run >> COVER_BITS);
      int cover = run & ((1 << COVER_BITS) - 1);
      while (at < stop) g_cover[at++] = (unsigned char)cover;
    }
    at = first;
    while (at < end){
      int stop = at + *p++;
      int level = *p++;
      if (level){
        for (; at < stop; ++at) g_water[at] = (unsigned short)(level - g_ground[at]);
      } else while (at < stop) g_water[at++] = 0;
    }
    int n = *p++;
    for (int j = 0; j < n; ++j){
      stamp_lift(first + p[0], p[1]);
      p += 2;
    }
    stamp_bases(i);
  }
}
