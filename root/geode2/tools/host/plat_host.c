/* plat.h on the development machine, and a few helpers for test programs. */
#include "host.h"
#include "../../plat.h"

char* host_root = ".";
char* host_saves = 0;                /* where files are written, if not there */
volatile int plat_interrupted;

int main(int argc, char** argv);

/* Program entry, normally supplied by the C library's crt1.o. */
void host_start(int* sp){
  exit(main(sp[0], (char**)(sp + 1)));
}
__attribute__((naked)) void _start(void){
  __asm__("xorl %ebp,%ebp; movl %esp,%eax; andl $-16,%esp; subl $8,%esp; pushl %eax; pushl %eax; call host_start");
}

/* One block for all, as in plat.c. */
#define SHARED_BYTES 92274688
static char shared[SHARED_BYTES] __attribute__((aligned(4096)));
static unsigned shared_used;

void* plat_shared_alloc(unsigned bytes){
  if (shared_used + bytes > SHARED_BYTES) return 0;
  void* out = shared + shared_used;
  shared_used = (shared_used + bytes + 3) & ~3u;
  return out;
}

void* plat_shared_pages(unsigned bytes){
  shared_used = (shared_used + 4095) & ~4095u;
  return plat_shared_alloc(bytes);
}

void* plat_alloc(unsigned bytes){
  char* at = calloc(1, bytes + 4096);
  return at ? (void*)(((unsigned)at + 4095) & ~4095u) : 0;
}

void plat_shared_touch(void){
}

void plat_shared_forget(void){
}

void fill_words(unsigned* dst, unsigned value, unsigned words){
  while (words--) *dst++ = value;
}

void copy_words(unsigned* dst, unsigned* src, unsigned words){
  while (words--) *dst++ = *src++;
}

/* /geode2/x on the guest is host_root/x here. */
static void host_path(char* out, char* name){
  if (!strncmp(name, "/geode2/", 8)) sprintf(out, "%s/%s", host_saves && strncmp(name, "/geode2/data/", 13) ? host_saves : host_root, name + 8);
  else sprintf(out, "%s", name);
}

int plat_read_file(char* name, void* dst, int max){
  char path[512];
  host_path(path, name);
  void* f = fopen(path, "rb");
  if (!f) return -1;
  int n = fread(dst, 1, max + 1, f);
  fclose(f);
  return n > max ? -1 : n;
}

void* plat_map_file(char* name, int* bytes){
  char path[512];
  host_path(path, name);
  void* f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, 2);
  *bytes = ftell(f);
  fseek(f, 0, 0);
  void* at = malloc(*bytes + 64);
  if (fread(at, 1, *bytes, f) != (unsigned)*bytes) *bytes = 0;
  fclose(f);
  return *bytes ? at : 0;
}

int plat_exists(char* name){
  char path[512];
  host_path(path, name);
  void* f = fopen(path, "rb");
  if (!f) return 0;
  fclose(f);
  return 1;
}

int plat_read_part(char* name, int at, void* dst, int bytes){
  char path[512];
  host_path(path, name);
  void* f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, at, 0);
  int n = fread(dst, 1, bytes, f);
  fclose(f);
  return n;
}

int plat_write_part(char* name, int at, void* src, int bytes){
  char path[512];
  host_path(path, name);
  void* f = fopen(path, "r+b");
  if (!f) f = fopen(path, "wb");
  if (!f) return -1;
  fseek(f, at, 0);
  int n = fwrite(src, 1, bytes, f);
  fclose(f);
  return n == bytes ? 0 : -1;
}

int unlink(const char* path);
void plat_remove(char* name){
  char path[512];
  host_path(path, name);
  unlink(path);
}

int plat_write_file(char* name, void* src, int bytes){
  char path[512];
  host_path(path, name);
  void* f = fopen(path, "wb");
  if (!f) return -1;
  int n = fwrite(src, 1, bytes, f);
  fclose(f);
  return n == bytes ? 0 : -1;
}

int open(const char* path, int flags, ...);
int close(int fd);
int pread(int fd, void* buf, unsigned n, int at);
int pwrite(int fd, const void* buf, unsigned n, int at);
int lseek(int fd, int at, int whence);
int ftruncate(int fd, int bytes);
int host_full;
int host_cut_after = -1;             /* for a test: the power fails after so many bytes */
int plat_file_open(char* name, int make){
  char path[512];
  host_path(path, name);
  return open(path, make ? 0102 : 2, 0644);
}
void plat_file_close(int file){ close(file); }
int plat_file_size(int file){ return lseek(file, 0, 2); }
int plat_file_cut(int file, int bytes){ return ftruncate(file, bytes); }
int plat_file_read(int file, int at, void* dst, int bytes){ return pread(file, dst, bytes, at) == bytes ? 0 : -1; }
int plat_file_write(int file, int at, void* src, int bytes){
  int whole = bytes;
  if (host_cut_after >= 0){
    if (bytes > host_cut_after) bytes = host_cut_after;
    host_cut_after -= bytes;
    if (!bytes) return host_full ? -1 : 0;
  }
  return pwrite(file, src, bytes, at) == bytes && (bytes == whole || !host_full) ? 0 : -1;
}

void plat_text_wipe(void){ }
int plat_clock(void){ return 0; }

void plat_log(char* fmt, int* args){
  int none[6] = {0};
  if (!args) args = none;
  printf(fmt, args[0], args[1], args[2], args[3], args[4], args[5]);
}

static unsigned crc_table[256];
/* The checksum of PNG files, continued over n bytes. */
static unsigned crc_run(unsigned c, unsigned char* p, int n){
  if (!crc_table[1]) for (int i = 0; i < 256; i++){
    unsigned v = i;
    for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
    crc_table[i] = v;
  }
  while (n-- > 0) c = crc_table[(c ^ *p++) & 255] ^ (c >> 8);
  return c;
}
/* A number as PNG files have it, the highest byte first. */
static void put32(unsigned char* p, unsigned v){ p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
/* Write one piece of a PNG file with its length, name and checksum. */
static void chunk(void* f, const char* type, unsigned char* data, int n){
  unsigned char h[8], t[4];
  put32(h, n); memcpy(h + 4, type, 4);
  fwrite(h, 1, 8, f); fwrite(data, 1, n, f);
  unsigned c = crc_run(0xFFFFFFFFu, h + 4, 4);
  put32(t, crc_run(c, data, n) ^ 0xFFFFFFFFu);
  fwrite(t, 1, 4, f);
}

void host_png(const char* path, unsigned short* pixels, int w, int h, int zoom){
  void* f = fopen(path, "wb");
  if (!f){ printf("cannot write %s\n", path); return; }
  int W = w*zoom, H = h*zoom, line = W*3 + 1;
  /* Stored deflate blocks, one per line. */
  unsigned char* z = malloc(2 + H*(line + 5) + 4); int n = 0;
  unsigned a = 1, b = 0;
  z[n++] = 0x78; z[n++] = 1;
  for (int y = 0; y < H; y++){
    z[n++] = y == H-1; z[n++] = line; z[n++] = line >> 8; z[n++] = ~line; z[n++] = (~line) >> 8;
    unsigned char* s = z + n;
    z[n++] = 0;
    for (int x = 0; x < W; x++){
      int c = pixels[(y/zoom)*w + x/zoom];
      z[n++] = (c & 15)*17; z[n++] = (c >> 4 & 15)*17; z[n++] = (c >> 8 & 15)*17;
    }
    for (int i = 0; i < line; i++){ a = (a + s[i]) % 65521; b = (b + a) % 65521; }
  }
  put32(z + n, b << 16 | a); n += 4;
  unsigned char ihdr[13] = {0};
  put32(ihdr, W); put32(ihdr + 4, H); ihdr[8] = 8; ihdr[9] = 2;
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
  chunk(f, "IHDR", ihdr, 13); chunk(f, "IDAT", z, n); chunk(f, "IEND", z, 0);
  fclose(f); free(z);
}
