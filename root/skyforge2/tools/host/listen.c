/* Offline WAV renderer for SKYFORGE 2 sound on the development host. Drives
 * the exact same synth.c and mix.c as Dioptase-OS and writes 16-bit mono
 * 25 kHz WAV files so every flight texture, water sound, piece of music,
 * settlement song, boss, effect, engine, and radio line can be audited.
 *
 * Usage (run from root/skyforge2 so data/music.dat and data/voice.dat are found):
 *   listen [-q] [-f SCRIPT] OUT.wav SECONDS [TIME:ORDER[:ARGS] ...]
 *
 * Orders (sorted by TIME in seconds):
 *   T:air:SPEED:HEIGHT:UPDRAFT:BANK:FLAGS
 *   T:land:COVER:SLIDE    T:drop:KIND:MASS:SPEED
 *   T:water:KIND:AMOUNT:SPEED:PAN
 *   T:music:PIECE         T:layers:MASK
 *   T:village:VID:NEAR    T:race_lap:ON        T:wave:N
 *   T:room:KIND           T:hum:WHICH:NEAR
 *   T:spring:TENSION:WINDING:NEAR
 *   T:effect:SFX:LOUD     T:shot:KIND:DIST:EXTRA
 *   T:lock:VAL            T:warn:VAL
 *   T:engine:PLANE:SPEED:THROTTLE:FLAGS
 *   T:other:SLOT:KIND:SPEED:DIST:APPROACH:PAN
 *   T:line:WHO:TEXT       T:levels:MUSIC:EFFECTS
 * Pass "-" as OUT.wav to benchmark without writing a file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../mix.h"
#include "../../audio.h"

#define BLOCKS_PER_SECOND 250

/* Map /skyforge2/... paths to the current root/skyforge2 working directory. */
static void host_path(char* out, int cap, char* name){
  if (!strncmp(name, "/skyforge2/", 11)) snprintf(out, (size_t)cap, "%s", name + 11);
  else snprintf(out, (size_t)cap, "%s", name);
}

void* plat_map_file(char* name, int* bytes){
  char path[512];
  host_path(path, (int)sizeof(path), name);
  FILE* f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n <= 0){
    fclose(f);
    return 0;
  }
  void* buf = malloc((size_t)n + 64);
  if (!buf){
    fclose(f);
    return 0;
  }
  if (fread(buf, 1, (size_t)n, f) != (size_t)n){
    free(buf);
    fclose(f);
    return 0;
  }
  fclose(f);
  *bytes = (int)n;
  return buf;
}

void plat_log(char* fmt, int* args){
  int none[4] = {0, 0, 0, 0};
  if (!args) args = none;
  fprintf(stderr, fmt, args[0], args[1], args[2], args[3]);
}

/* The numbers of a WAV file, lowest byte first. */
static void put16(unsigned char* p, int v){
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
}

/* The same with four. */
static void put32le(unsigned char* p, int v){
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
  p[2] = (unsigned char)(v >> 16);
  p[3] = (unsigned char)(v >> 24);
}

/* Write a 44-byte mono 16-bit PCM WAV header at RATE Hz. */
static void wav_header(unsigned char* h, int n){
  memcpy(h, "RIFF", 4);
  put32le(h + 4, 36 + n * 2);
  memcpy(h + 8, "WAVEfmt ", 8);
  put32le(h + 16, 16);
  put16(h + 20, 1);
  put16(h + 22, 1);
  put32le(h + 24, RATE);
  put32le(h + 28, RATE * 2);
  put16(h + 32, 2);
  put16(h + 34, 16);
  memcpy(h + 36, "data", 4);
  put32le(h + 40, n * 2);
}

/* Split a colon-separated order string in place into up to 8 fields. */
static int split_fields(char* s, char** out){
  int n = 0;
  out[n++] = s;
  for (char* p = s; *p && n < 8; p++){
    if (*p == ':'){
      *p = 0;
      out[n++] = p + 1;
    }
  }
  return n;
}

/* Convert a decimal seconds string (e.g. "12.5") into 4 ms blocks. */
static int blocks_of(const char* s){
  int whole = 0;
  int frac = 0;
  int scale = 1;
  while (*s >= '0' && *s <= '9') whole = whole * 10 + (*s++ - '0');
  if (*s == '.'){
    s++;
    while (*s >= '0' && *s <= '9' && scale < 10000){
      frac = frac * 10 + (*s++ - '0');
      scale *= 10;
    }
  }
  return whole * BLOCKS_PER_SECOND + frac * BLOCKS_PER_SECOND / scale;
}

/* Dispatch one parsed order into synth.c. */
static void run_order(char** f, int n){
  char* what = f[1];
  int a = n > 2 ? (int)strtol(f[2], 0, 0) : 0;
  int b = n > 3 ? (int)strtol(f[3], 0, 0) : 0;
  int c = n > 4 ? (int)strtol(f[4], 0, 0) : 0;
  int d = n > 5 ? (int)strtol(f[5], 0, 0) : 0;
  int e = n > 6 ? (int)strtol(f[6], 0, 0) : 0;
  int g = n > 7 ? (int)strtol(f[7], 0, 0) : 0;
  if (!strcmp(what, "air")) synth_air(a, b, c, d, e);
  else if (!strcmp(what, "land")) synth_land(a, b);
  else if (!strcmp(what, "drop")) synth_drop(a, b, c);
  else if (!strcmp(what, "water")) synth_water(a, b, c, d);
  else if (!strcmp(what, "music")) synth_music(a);
  else if (!strcmp(what, "layers")) synth_layers(a);
  else if (!strcmp(what, "village")) synth_village(a, b);
  else if (!strcmp(what, "race_lap")) synth_race_lap(a);
  else if (!strcmp(what, "wave")) synth_wave(a);
  else if (!strcmp(what, "room")) synth_room(a);
  else if (!strcmp(what, "hum")) synth_hum(a, b);
  else if (!strcmp(what, "spring")) synth_spring(a, b, c);
  else if (!strcmp(what, "effect")) synth_effect(a, n > 3 ? b : 255);
  else if (!strcmp(what, "shot")) synth_shot(a, b, c);
  else if (!strcmp(what, "lock")) synth_lock(a);
  else if (!strcmp(what, "warn")) synth_warn(a);
  else if (!strcmp(what, "engine")) synth_engine(a, b, c, d);
  else if (!strcmp(what, "other")) synth_other(a, b, c, d, e, g);
  else if (!strcmp(what, "line")) synth_line(a, n > 3 ? f[3] : "");
  else if (!strcmp(what, "line_idx")) synth_line_index(a);
  else if (!strcmp(what, "line_stop")) synth_line_stop();
  else if (!strcmp(what, "levels")) synth_levels(a, b);
  else {
    fprintf(stderr, "listen: unknown order '%s'\n", what);
    exit(2);
  }
}

/* An order to the synthesizer, the block at which it is due, and its place among those of the same block. */
struct OrderEntry {
  int block;
  int seq;
  char* text;
};

/* For qsort: by time, then in the order in which they were given. */
static int cmp_order(const void* a, const void* b){
  const struct OrderEntry* x = (const struct OrderEntry*)a;
  const struct OrderEntry* y = (const struct OrderEntry*)b;
  if (x->block != y->block) return x->block < y->block ? -1 : 1;
  return x->seq < y->seq ? -1 : (x->seq > y->seq ? 1 : 0);
}

/* Plays orders to the synthesizer and writes what it says into a WAV file, with its loudness on the screen. */
int main(int argc, char** argv){
  int quiet = 0;
  char* script_path = 0;
  int argi = 1;
  while (argi < argc){
    if (!strcmp(argv[argi], "-q")){ quiet = 1; argi++; }
    else if (!strcmp(argv[argi], "-f") && argi + 1 < argc){ script_path = argv[argi + 1]; argi += 2; }
    else break;
  }
  if (argc - argi < 2){
    fprintf(stderr, "usage: listen [-q] [-f SCRIPT] OUT.wav SECONDS [T:ORDER[:ARGS] ...]\n");
    return 2;
  }
  char* out_path = argv[argi++];
  int total = blocks_of(argv[argi++]);
  if (total <= 0) total = BLOCKS_PER_SECOND;

  if (synth_init()){
    fprintf(stderr, "listen: synth_init failed\n");
    return 1;
  }

  int cap = 256;
  int norders = 0;
  struct OrderEntry* orders = (struct OrderEntry*)malloc((size_t)cap * sizeof(*orders));
  if (script_path){
    FILE* sf = fopen(script_path, "r");
    if (!sf){
      fprintf(stderr, "listen: cannot open script '%s'\n", script_path);
      return 1;
    }
    char line[256];
    while (fgets(line, sizeof(line), sf)){
      size_t l = strlen(line);
      while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
      if (l == 0 || line[0] == '#') continue;
      if (norders >= cap){
        cap *= 2;
        orders = (struct OrderEntry*)realloc(orders, (size_t)cap * sizeof(*orders));
      }
      orders[norders].block = blocks_of(line);
      orders[norders].seq = norders;
      orders[norders].text = strdup(line);
      norders++;
    }
    fclose(sf);
  }
  while (argi < argc){
    if (norders >= cap){
      cap *= 2;
      orders = (struct OrderEntry*)realloc(orders, (size_t)cap * sizeof(*orders));
    }
    orders[norders].block = blocks_of(argv[argi]);
    orders[norders].seq = norders;
    orders[norders].text = strdup(argv[argi]);
    norders++;
    argi++;
  }

  qsort(orders, (size_t)norders, sizeof(*orders), cmp_order);

  short* pcm = (short*)malloc((size_t)total * BLOCK * 2 + 2);
  if (!pcm){
    fprintf(stderr, "listen: out of memory for %d blocks\n", total);
    return 1;
  }

  int next = 0;
  int peak = 0;
  for (int b = 0; b < total; b++){
    while (next < norders && orders[next].block <= b){
      char copy[256];
      char* f[8];
      strncpy(copy, orders[next].text, sizeof(copy) - 1);
      copy[sizeof(copy) - 1] = 0;
      int n = split_fields(copy, f);
      if (n < 2){
        fprintf(stderr, "listen: malformed order '%s'\n", orders[next].text);
        return 2;
      }
      run_order(f, n);
      next++;
    }
    synth_block(pcm + b * BLOCK);
    for (int k = 0; k < BLOCK; k++){
      int v = pcm[b * BLOCK + k];
      if (v < 0) v = -v;
      if (v > peak) peak = v;
    }
    if ((b + 1) % BLOCKS_PER_SECOND == 0 && !quiet){
      printf("%3d s: peak %5d\n", (b + 1) / BLOCKS_PER_SECOND, peak);
      peak = 0;
    }
  }

  if (strcmp(out_path, "-")){
    unsigned char h[44];
    wav_header(h, total * BLOCK);
    FILE* f = fopen(out_path, "wb");
    if (!f){
      fprintf(stderr, "listen: cannot open '%s' for writing\n", out_path);
      return 1;
    }
    fwrite(h, 1, 44, f);
    fwrite(pcm, 2, (size_t)total * BLOCK, f);
    fclose(f);
  }
  free(pcm);
  for (int i = 0; i < norders; i++) free(orders[i].text);
  free(orders);
  return 0;
}
