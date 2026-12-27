/* Offline WAV renderer for DELVE 2 sound on the development host. Drives the
 * exact same synth.c and mix.c as Dioptase-OS (paired with tools/host/mix_ref.c
 * for bit-identical DSP loops) and writes 16-bit mono 25 kHz WAV files.
 *
 * Usage (run from root/delve2 so data/music.dat is found):
 *   listen [-q] OUT.wav SECONDS [TIME:ORDER[:ARGS] ...]
 *
 * Supported orders (sorted by TIME in seconds):
 *   T:music:PIECE          T:layers:MASK         T:moment:MOMENT:ARG
 *   T:effect:SFX:LOUD      T:hum:WHICH:NEAR      T:room:KIND
 *   T:stroke:WHO:STROKE    T:sign:WHO:SIGN       T:slow:AMOUNT
 *   T:call:KIND:LOUD       T:levels:MUSIC:EFFECTS T:ambience:MASK
 * Pass "-" as OUT.wav to benchmark without writing a file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../mix.h"
#include "../../synth.h"
#include "../../audio.h"

#define BLOCKS_PER_SECOND 250

/* Map /delve2/... paths to the current root/delve2 working directory. */
static void host_path(char* out, int cap, char* name){
  if (!strncmp(name, "/delve2/", 8)) snprintf(out, (size_t)cap, "%s", name + 8);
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

/* Pack little-endian integers for the RIFF/WAVE header. */
static void put16(unsigned char* p, int v){
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
}

/* Write a 32-bit integer in little-endian byte order for RIFF/WAVE headers. */
static void put32le(unsigned char* p, int v){
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
  p[2] = (unsigned char)(v >> 16);
  p[3] = (unsigned char)(v >> 24);
}

/* Build a 44-byte PCM WAV header for n mono 16-bit samples at RATE Hz. */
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

/* Split a colon-separated order string in place into up to 6 fields. */
static int split_fields(char* s, char** out){
  int n = 0;
  out[n++] = s;
  for (char* p = s; *p && n < 6; p++){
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

/* Dispatch a single parsed order into synth.c. */
static void run_order(char** f, int n){
  char* what = f[1];
  int a = n > 2 ? (int)strtol(f[2], 0, 0) : 0;
  int b = n > 3 ? (int)strtol(f[3], 0, 0) : 0;
  if (!strcmp(what, "music")) synth_music(a);
  else if (!strcmp(what, "layers")) synth_layers(a);
  else if (!strcmp(what, "moment")) synth_moment(a, b);
  else if (!strcmp(what, "effect")) synth_effect(a, n > 3 ? b : 255);
  else if (!strcmp(what, "hum")) synth_hum(a, b);
  else if (!strcmp(what, "room")) synth_room(a);
  else if (!strcmp(what, "stroke")) synth_stroke(a, b);
  else if (!strcmp(what, "sign")) synth_sign(a, b);
  else if (!strcmp(what, "slow")) synth_slow(a);
  else if (!strcmp(what, "call")) synth_call(a, n > 3 ? b : 220);
  else if (!strcmp(what, "levels")) synth_levels(a, b);
  else if (!strcmp(what, "ambience")) synth_ambience(a);
  else {
    fprintf(stderr, "listen: unknown order '%s'\n", what);
    exit(2);
  }
}

/* Parse CLI orders, synthesize all blocks, and emit WAV output. */
int main(int argc, char** argv){
  int quiet = argc > 1 && !strcmp(argv[1], "-q");
  if (quiet){
    argv++;
    argc--;
  }
  if (argc < 3){
    fprintf(stderr, "usage: listen [-q] OUT.wav SECONDS [T:ORDER[:ARGS] ...]\n");
    return 2;
  }
  if (synth_init()){
    fprintf(stderr, "listen: failed to load data/music.dat (run from root/delve2)\n");
    return 1;
  }
  int total = blocks_of(argv[2]);
  if (total <= 0) total = BLOCKS_PER_SECOND;
  short* pcm = (short*)malloc((size_t)total * BLOCK * 2 + 2);
  if (!pcm){
    fprintf(stderr, "listen: out of memory for %d blocks\n", total);
    return 1;
  }
  /* Stable insertion sort of orders by timestamp so out-of-order CLI args fire on time. */
  for (int i = 4; i < argc; i++){
    char* key = argv[i];
    int kt = blocks_of(key);
    int j = i - 1;
    while (j >= 3 && blocks_of(argv[j]) > kt){
      argv[j + 1] = argv[j];
      j--;
    }
    argv[j + 1] = key;
  }
  int next = 3;
  int peak = 0;
  for (int b = 0; b < total; b++){
    while (next < argc){
      char copy[256];
      char* f[6];
      strncpy(copy, argv[next], sizeof(copy) - 1);
      copy[sizeof(copy) - 1] = 0;
      int n = split_fields(copy, f);
      if (n < 2){
        fprintf(stderr, "listen: malformed order '%s' (expected TIME:ORDER[:ARGS])\n", argv[next]);
        free(pcm);
        return 2;
      }
      if (blocks_of(f[0]) > b) break;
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
  if (strcmp(argv[1], "-")){
    unsigned char h[44];
    wav_header(h, total * BLOCK);
    FILE* f = fopen(argv[1], "wb");
    if (!f){
      fprintf(stderr, "listen: cannot open '%s' for writing\n", argv[1]);
      free(pcm);
      return 1;
    }
    fwrite(h, 1, 44, f);
    fwrite(pcm, 2, (size_t)total * BLOCK, f);
    fclose(f);
  }
  free(pcm);
  return 0;
}
