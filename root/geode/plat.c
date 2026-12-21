#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#include "../crt/string.h"
#include "plat.h"

/* Dioptase-OS implementation of the platform layer (plat.h). */

void* plat_alloc(unsigned bytes){
  /* Anonymous private pages arrive zero-filled (docs/vmem.md). */
  void* mem = mmap(bytes, MMAP_ANON, 0, MMAP_READ | MMAP_WRITE);
  if ((int)mem == -1) return NULL;
  return mem;
}

/* The shared region: one file-backed MMAP_SHARED mapping, handed out from the
 * front. Dioptase-OS has no anonymous shared memory, but shared mappings of
 * one file alias the same page-cache pages in every process and stay shared
 * across fork (docs/vmem.md, "Shared File-Backed Mappings"). The scratch file
 * is unlinked at once; its inode lives until the last mapping goes away. */
static char* shared_base;
static unsigned shared_used;

void* plat_shared_alloc(unsigned bytes){
  if (shared_base == NULL){
    int fd = open(".geode-shared");
    if (fd < 0) return NULL;
    /* The file is unlinked a few lines down, so one is found here only if a
     * run was killed between the two. Its contents would be this run's
     * "zero-filled" memory: empty it. */
    if (truncate(fd, 0) < 0){
      close(fd);
      return NULL;
    }
    void* mem = mmap(PLAT_SHARED_BYTES, fd, 0, MMAP_SHARED | MMAP_READ | MMAP_WRITE);
    close(fd);
    unlink(".geode-shared");
    if ((int)mem == -1) return NULL;
    shared_base = (char*)mem;
    shared_used = 0;
  }
  bytes = (bytes + 3) & ~3u;
  if (shared_used + bytes > PLAT_SHARED_BYTES) return NULL;
  void* out = shared_base + shared_used;
  shared_used += bytes;
  return out;
}

void* plat_shared_pages(unsigned bytes){
  /* The region itself starts on a page, so rounding what is used so far up
   * to one is enough. Nothing is allocated if the region cannot be mapped. */
  if (shared_base == NULL && plat_shared_alloc(0) == NULL) return NULL;
  shared_used = (shared_used + 4095) & ~4095u;
  return plat_shared_alloc(bytes);
}

void plat_fill(void* dst, int value, unsigned bytes){
  memset(dst, value, bytes);
}
