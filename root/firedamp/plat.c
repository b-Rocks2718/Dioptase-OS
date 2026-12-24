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
#define SHARED_BYTES 41943040
#define SCRATCH_NAME ".firedamp-shared"

/* A file mapped for good: there is no call that takes a mapping back, so one
 * that is asked for again is handed out again. */
#define MAPS_MAX 40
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

/* Take bytes from the shared mapping, for good. Tells what is missing and returns NULL
 * if they do not fit. */
static void* shared_alloc(unsigned bytes){
  bytes = (bytes + 3) & ~3u;
  if (map_shared() < 0 || shared_used + bytes > SHARED_BYTES){
    int args[2];
    args[0] = bytes;
    args[1] = SHARED_BYTES - shared_used;
    plat_log("firedamp: no shared memory for %d bytes (%d left)\n", args);
    return 0;
  }
  void* out = shared_base + shared_used;
  shared_used += bytes;
  return out;
}

void* plat_shared_pages(unsigned bytes){
  shared_used = (shared_used + 4095) & ~4095u;
  return shared_alloc(bytes);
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

int plat_address(void* p){ return (int)p; }

/* ---- Ctrl-C ---- */

#define STUCK_TIME 9000              /* jiffies (3 s) after which the game should have ended */

volatile int plat_interrupted;
static int interrupted_at;           /* jiffy */

/* Handler of SIGNAL_TERMINATE, which the terminal sends to the program in the
 * foreground: the main process. It runs in user mode on a stack of its own
 * between any two instructions of the game, and system calls that wait are not
 * cut short by it (docs/signals.md), so all it does is raise the flag. Many people
 * press the keys twice: that must not cut short what is being written to the disk, or
 * leave the screen and the keyboard as they are. Only a game that hangs is ended here. */
static void interrupted(int signal){
  int now = get_current_jiffies();
  if (!plat_interrupted) interrupted_at = now;
  else if (now - interrupted_at > STUCK_TIME) exit(1);
  plat_interrupted = signal;
  sigreturn(0);
}

void plat_interrupt_hold(void){ mask_signal(SIGNAL_TERMINATE); }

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

/* ---- Tiles and sprites ---- */

#define SPRITES 16
#define TERMINAL_TIME 90             /* jiffies */

volatile unsigned short* plat_tiles;
volatile unsigned short* plat_cells;
volatile unsigned short* plat_sprites;

void plat_screen_open(void){
  /* Have the terminal clear its screen and stop its cursor from blinking, and
   * give it time to do so; it looks for output every few milliseconds. */
  puts("\x1b[2J\x1b[?25l");
  sleep(TERMINAL_TIME);
  set_tile_scale(0);
  set_hscroll(0);
  set_vscroll(0);
  set_pixel_scale(0);
  plat_tiles = (volatile unsigned short*)get_tilemap();
  plat_cells = (volatile unsigned short*)get_tile_fb();
  plat_sprites = (volatile unsigned short*)get_spritemap();
  for (int i = 0; i < SPRITES; i++){
    set_sprite_coords(i, PLAT_AWAY, PLAT_AWAY);
    set_sprite_scale(i, 0);
  }
}

void plat_screen_close(void){
  for (int i = 0; i < SPRITES; i++) set_sprite_coords(i, PLAT_AWAY, PLAT_AWAY);
  load_text_tiles();
  clear_screen();
  puts("\x1b[2J\x1b[H\x1b[?25h");
  sleep(TERMINAL_TIME);
}

void plat_sprite(int i, int x, int y){ set_sprite_coords(i, x, y); }

int plat_frames(void){ return get_vga_frame_counter(); }

void plat_log(char* fmt, int* args){
  int none[1];
  none[0] = 0;
  printf(fmt, args ? args : none);
}
