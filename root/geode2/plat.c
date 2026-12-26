/* plat.h on Dioptase-OS. */
#include "../crt/sys.h"
#include "../crt/fcntl.h"
#include "../crt/unistd.h"
#include "../crt/print.h"
#include "../crt/string.h"
#include "plat.h"

/* One mapping holds everything the processes share. It is backed by a scratch
 * file, because the kernel shares only file mappings; the file is empty, so
 * pages read as zero, and unlinked at once, so nothing is left behind. Memory
 * is used only where it is touched. */
#define SHARED_BYTES 92274688        /* 88 MiB including distant colours and masks */
#define SCRATCH_NAME ".geode2-shared"

/* A file mapped for good: there is no call that takes a mapping back, so one
 * that is asked for again is handed out again. */
#define MAPS_MAX 128
#define MAP_NAME 48
struct MappedFile {
  char name[MAP_NAME];
  void* at;
  int bytes;
};

static struct MappedFile maps[MAPS_MAX];
static int maps_used;

static char* shared_base;
static unsigned shared_used;
static int shared_fd;

/* Reserve the mapping on first use. Returns 0 or -1. */
static int map_shared(void){
  if (shared_base) return 0;
  int fd = open(SCRATCH_NAME);
  if (fd < 0) return -1;
  /* Left over from a run that was killed between the next two steps? */
  truncate(fd, 0);
  void* mem = mmap(SHARED_BYTES, fd, 0, MMAP_SHARED | MMAP_READ | MMAP_WRITE);
  unlink(SCRATCH_NAME);
  if ((int)mem == -1){
    close(fd);
    return -1;
  }
  shared_base = (char*)mem;
  shared_fd = fd;
  return 0;
}

void* plat_shared_alloc(unsigned bytes){
  bytes = (bytes + 3) & ~3u;
  if (map_shared() < 0 || shared_used + bytes > SHARED_BYTES){
    int args[2];
    args[0] = bytes;
    args[1] = SHARED_BYTES - shared_used;
    plat_log("geode2: no shared memory for %d bytes (%d left)\n", args);
    return 0;
  }
  void* out = shared_base + shared_used;
  shared_used += bytes;
  return out;
}

void* plat_shared_pages(unsigned bytes){
  shared_used = (shared_used + 4095) & ~4095u;
  return plat_shared_alloc(bytes);
}

void* plat_alloc(unsigned bytes){
  /* Anonymous private pages arrive zeroed (docs/vmem.md). */
  void* mem = mmap(bytes, MMAP_ANON, 0, MMAP_READ | MMAP_WRITE);
  return (int)mem == -1 ? 0 : mem;
}

void plat_shared_touch(void){
  volatile char* page = shared_base;
  for (unsigned at = 0; at < shared_used; at += 4096) page[at];
}

/* The kernel would write the shared pages to the (unlinked) scratch file when
 * the last mapping goes. Shrinking the file tells it not to bother with those
 * that have been touched by then (docs/vmem.md); what is in them stays. */
void plat_shared_forget(void){
  if (shared_base) truncate(shared_fd, 0);
}

/* ---- Ctrl-C ---- */

volatile int plat_interrupted;

/* Handler of SIGNAL_TERMINATE, which the terminal sends to the program in the
 * foreground: the main process. It runs in user mode on a stack of its own
 * between any two instructions of the game, and system calls that wait are not
 * cut short by it (docs/signals.md), so all it does is raise the flag. */
static void interrupted(int signal){
  if (plat_interrupted) exit(1);
  plat_interrupted = signal;
  sigreturn(0);
}

void plat_interrupt_hold(void){ mask_signal(SIGNAL_TERMINATE); }

/* Register the termination handler and unmask SIGNAL_TERMINATE so Ctrl-C sets plat_interrupted instead of aborting immediately. */
void plat_interrupt_take(void){
  register_handler(SIGNAL_TERMINATE, (void*)interrupted);
  unmask_signal(SIGNAL_TERMINATE);
}

void* plat_map_file(char* name, int* bytes){
  for (int i = 0; i < maps_used; i++){
    if (strcmp(maps[i].name, name)) continue;
    *bytes = maps[i].bytes;
    return maps[i].at;
  }
  int fd = open_existing(name);
  if (fd < 0) return 0;
  int n = seek(fd, 0, SEEK_END);
  void* at = n > 0 ? mmap(n, fd, 0, MMAP_SHARED | MMAP_READ) : (void*)-1;
  close(fd);
  if ((int)at == -1) return 0;
  volatile char* page = (char*)at;
  for (int i = 0; i < n; i += 4096) page[i];
  if (maps_used < MAPS_MAX && strlen(name) < MAP_NAME){
    for (int i = 0; i <= (int)strlen(name); i++) maps[maps_used].name[i] = name[i];
    maps[maps_used].at = at;
    maps[maps_used++].bytes = n;
  }
  *bytes = n;
  return at;
}

int plat_read_file(char* name, void* dst, int max){
  int fd = open_existing(name);
  if (fd < 0) return -1;
  int n = 0;
  while (n < max){
    int k = read(fd, (char*)dst + n, max - n > 1024 ? 1024 : max - n);
    if (k <= 0) break;
    n += k;
  }
  char more;
  if (n == max && read(fd, &more, 1) == 1) n = -1;
  close(fd);
  return n;
}

int plat_exists(char* name){
  int fd = open_existing(name);
  if (fd < 0) return 0;
  close(fd);
  return 1;
}

int plat_write_file(char* name, void* src, int bytes){
  int fd = open(name);
  if (fd < 0) return -1;
  int n = 0;
  while (n < bytes){
    int k = write(fd, (char*)src + n, bytes - n > 1024 ? 1024 : bytes - n);
    if (k <= 0) break;
    n += k;
  }
  if (n == bytes) truncate(fd, bytes);
  close(fd);
  return n == bytes ? 0 : -1;
}

int plat_clock(void){ return (int)get_current_jiffies(); }

void plat_log(char* fmt, int* args){
  int none[1];
  none[0] = 0;
  printf(fmt, args ? args : none);
}

/* In C until gfx.s has them. */
void fill_words(unsigned* dst, unsigned value, unsigned words){
  for (; words >= 4; words -= 4){
    dst[0] = value;
    dst[1] = value;
    dst[2] = value;
    dst[3] = value;
    dst += 4;
  }
  for (; words > 0; --words) *dst++ = value;
}

void copy_words(unsigned* dst, unsigned* src, unsigned words){
  for (; words >= 4; words -= 4){
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    dst += 4;
    src += 4;
  }
  for (; words > 0; --words) *dst++ = *src++;
}
