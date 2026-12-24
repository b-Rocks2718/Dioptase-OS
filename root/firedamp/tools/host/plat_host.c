/* plat.h on the development machine. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "../../plat.h"
#include "../../loops.h"
#include "host.h"

char* host_root = ".";
char* host_save;
int host_apart;
int host_cut = -1;
int host_frames;
unsigned short* host_picture;

void* plat_shared_pages(unsigned bytes){
  void* p = aligned_alloc(4096, (bytes + 4095) & ~4095u);
  if (p) memset(p, 0, (bytes + 4095) & ~4095u);
  return p;
}

void plat_shared_touch(void){}
void plat_shared_forget(void){}
int plat_address(void* p){ (void)p; return 0; }

/* What the game writes is kept apart from its data: beside the file for saved games
 * that was asked for, or nowhere. Of the files it writes by turns (save.h) there is only
 * one here unless host_apart is set, so that whoever wants the newest need not look which
 * it is. */
static void host_path(char* out, char* name){
  static char* written[] = {"save", "shaft", "save-2", "shaft-2", "notes", "vessel", "vessel1", "vessel2", "vessel3"};
  for (int i = 0; i < 9; i++){
    if (strncmp(name, "/firedamp/", 10) || strcmp(name + 10, written[i])) continue;
    if ((i == 2 || i == 3) && !host_apart) i -= 2;
    if (host_save) sprintf(out, "%s%s%s", host_save, i ? "-" : "", i ? written[i] : "");
    else strcpy(out, "/dev/null");
    return;
  }
  if (!strncmp(name, "/firedamp/", 10)) sprintf(out, "%s/%s", host_root, name + 10);
  else sprintf(out, "%s", name);
}

int plat_read_file(char* name, void* dst, int max){
  char path[512];
  host_path(path, name);
  FILE* f = fopen(path, "rb");
  if (!f) return -1;
  int n = fread(dst, 1, max, f);
  int more = fgetc(f) != EOF;
  fclose(f);
  return more ? -1 : n;
}

void* plat_map_file(char* name, int* bytes){
  static struct { char name[64]; void* at; int bytes; } known[40];
  static int count;
  char path[512];
  for (int i = 0; i < count; i++){
    if (strcmp(known[i].name, name)) continue;
    *bytes = known[i].bytes;
    return known[i].at;
  }
  host_path(path, name);
  FILE* f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  *bytes = ftell(f);
  rewind(f);
  void* p = malloc(*bytes + 32);      /* copies are rounded up */
  if (fread(p, 1, *bytes, f) != (size_t)*bytes) *bytes = 0;
  fclose(f);
  if (count < 40){
    snprintf(known[count].name, sizeof known[count].name, "%s", name);
    known[count].at = p;
    known[count++].bytes = *bytes;
  }
  return p;
}

/* In its place, as the guest does it, not by way of an empty file. */
int plat_write_file(char* name, void* src, int bytes){
  char path[512];
  host_path(path, name);
  if (!strcmp(path, "/dev/null")) return 0;
  int fd = open(path, O_WRONLY | O_CREAT, 0644);
  if (fd < 0) return -1;
  int cut = host_cut >= 0 && host_cut < bytes;
  int n = write(fd, src, cut ? host_cut : bytes);
  if (cut) _exit(0);
  if (n == bytes && ftruncate(fd, bytes)) n = -1;
  close(fd);
  return n == bytes ? 0 : -1;
}

/* The game's diagnostics pass only the integer arguments named by the format. */
void plat_log(char* fmt, int* args){
  for (; *fmt; fmt++){
    if (fmt[0] == '%' && (fmt[1] == 'd' || fmt[1] == 'x')){
      printf(fmt[1] == 'd' ? "%d" : "%x", args ? *args++ : 0);
      fmt++;
    } else {
      if (fmt[0] == '%' && fmt[1] == '%') fmt++;
      putchar(*fmt);
    }
  }
}

/* ---- Interrupts, tiles and sprites ---- */

volatile int plat_interrupted;
void plat_interrupt_hold(void){}
void plat_interrupt_take(void){}

static volatile unsigned short tiles[256 * 64];
static volatile unsigned short cells[80 * 60];
static volatile unsigned short sprites[16 * 1024];
static int sprite_x[16];
static int sprite_y[16];
volatile unsigned short* plat_tiles = tiles;
volatile unsigned short* plat_cells = cells;
volatile unsigned short* plat_sprites = sprites;

void plat_screen_open(void){ for (int i = 0; i < 16; i++) plat_sprite(i, PLAT_AWAY, PLAT_AWAY); }
void plat_screen_close(void){}

void plat_sprite(int i, int x, int y){
  sprite_x[i] = x;
  sprite_y[i] = y;
}

int plat_frames(void){ return host_frames; }

/* As docs/mem_map.md puts the layers together: a tile's pixel 0xFxxx lets the
 * picture through, 0xCxxx takes the colour of its cell, RGB332; the sprite with
 * the highest number is in front. */
void host_screen(unsigned short* out){
  for (int y = 0; y < 480; y++){
    for (int x = 0; x < 640; x++){
      int p = y / 2 < 236 ? host_picture[y / 2 * PICTURE_W + PICTURE_X + x / 2] & 0xFFF : 0;
      int cell = cells[(y >> 3) * 80 + (x >> 3)];
      int t = tiles[(cell & 255) * 64 + (y & 7) * 8 + (x & 7)];
      if (t >> 12 == 0xC){
        int c = cell >> 8;
        int r = c >> 5;
        int g = c >> 2 & 7;
        int b = c & 3;
        p = (r << 1 | r >> 2) | (g << 1 | g >> 2) << 4 | (b << 2 | b) << 8;
      } else if (t >> 12 != 0xF) p = t & 0xFFF;
      for (int i = 15; i >= 0; i--){
        int sx = x - sprite_x[i];
        int sy = y - sprite_y[i];
        if (sx < 0 || sy < 0 || sx > 31 || sy > 31) continue;
        int s = sprites[i * 1024 + sy * 32 + sx];
        if (s >> 12 == 0xF) continue;
        p = s & 0xFFF;
        break;
      }
      out[y * 640 + x] = p;
    }
  }
}

void host_shot_to(FILE* f){
  static unsigned short screen[640 * 480];
  static unsigned char rgb[640 * 480 * 3];
  host_screen(screen);
  for (int i = 0; i < 640 * 480; i++){
    rgb[i * 3] = (screen[i] & 15) * 17;
    rgb[i * 3 + 1] = (screen[i] >> 4 & 15) * 17;
    rgb[i * 3 + 2] = (screen[i] >> 8 & 15) * 17;
  }
  fprintf(f, "P6 640 480 255\n");
  fwrite(rgb, 1, sizeof rgb, f);
}

void host_shot(char* path){
  FILE* f = fopen(path, "wb");
  if (!f){
    fprintf(stderr, "cannot write %s\n", path);
    return;
  }
  host_shot_to(f);
  fclose(f);
}
