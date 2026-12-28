/* Check every decoded byte against the source maps, including page boundaries.
 * Decode quarter ranges in reverse order to expose any cross-page dependency. */
#include "../host/host.h"
#include "../../land.h"
#include "../../stamp.h"
#include "../../land_load.h"

/* Read one reference stream in small pieces and report the first differing byte. */
static int compare(char* folder, char* name, unsigned char* map, int size){
  char path[512];
  unsigned char buf[4096];
  sprintf(path, "%s/%s.raw", folder, name);
  void* f = fopen(path, "rb");
  if (!f){ printf("land_check: cannot open %s\n", path); return 1; }
  for (int at = 0; at < size; at += sizeof buf){
    if (fread(buf, 1, sizeof buf, f) != sizeof buf){
      printf("land_check: short read from %s at byte %d\n", path, at);
      return 1;
    }
    for (int j = 0; j < (int)sizeof buf; ++j){
      if (map[at+j] != buf[j]){
        printf("land_check: %s byte %d expected %d, got %d\n", name, at+j, buf[j], map[at+j]);
        return 1;
      }
    }
  }
  fclose(f);
  return 0;
}

/* Use the guest loader and the host's usual file mapping. */
int main(int argc, char** argv){
  if (argc != 3){ printf("usage: land_check GAME RAW_DIR\n"); return 1; }
  host_root = argv[1];
  if (land_init() || land_open()) return 1;
  for (int i = 4; i > 0; --i) land_unpack((i-1)*LAND_BLOCKS/4, i*LAND_BLOCKS/4);
  if (compare(argv[2], "ground", (unsigned char*)g_ground, LAND_CELLS*2) ||
      compare(argv[2], "water", (unsigned char*)g_water, LAND_CELLS*2) ||
      compare(argv[2], "cover", g_cover, LAND_CELLS)) return 1;
  for (int i = 0; i < LAND_CELLS; ++i) g_water[i] = (unsigned short)(g_ground[i] - stamp_ground(i));
  if (compare(argv[2], "lift", (unsigned char*)g_water, LAND_CELLS*2)) return 1;
  printf("land_check: all %d cells match\n", LAND_CELLS);
  return 0;
}
