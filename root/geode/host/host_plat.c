/* Host implementation of GEODE's platform layer, for the test harness only.
 * The Dioptase version is plat.c. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../geode.h"
#include "../plat.h"

void* plat_alloc(unsigned bytes){
  void* mem = NULL;
  if (posix_memalign(&mem, 4096, (bytes + 4095) & ~4095u) != 0) return NULL;
  memset(mem, 0, bytes);
  return mem;
}

void* plat_shared_alloc(unsigned bytes){
  return plat_alloc(bytes);
}

void* plat_shared_pages(unsigned bytes){
  return plat_alloc(bytes);
}

void plat_fill(void* dst, int value, unsigned bytes){
  memset(dst, value, bytes);
}
