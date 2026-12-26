/* The sound of the game on the development machine: plays a list of orders
 * through the same synthesizer as the guest (with tools/host/mix_ref.c for
 * the loops of mix.s, which give the same bits) and writes what comes out as
 * a WAV file, 16 bit mono at 25 kHz.
 *
 *   build/host/listen [-q] OUT.wav SECONDS [ORDER ...]
 *
 * An order is a time in seconds and what happens then, separated by colons:
 *   T:music:N    T:layers:MASK   T:say:LINE   T:hush
 *   T:effect:SOUND:LOUD:SIZE     T:hum:WHICH:NEAR   T:room:KIND
 *   T:levels:VOICE:MUSIC:EFFECTS T:ambience:MASK (1 the room's noise, 2 its chance sounds)
 * Orders must come in the order of their times. Run it in root/cleave2, where
 * data/ is. With OUT.wav "-" it writes nothing and only plays (to time it).
 * Unless -q, it prints the loudness of every throat each second, which tells
 * whether a line or a hum was heard. */
#include "host.h"
#include "../../mix.h"
#include "../../synth.h"
#include "../../audio.h"

#define BLOCKS_PER_SECOND 250

/* Little-endian numbers into a header. */
static void put16(unsigned char* p, int v){ p[0] = v; p[1] = v >> 8; }
static void put32le(unsigned char* p, int v){ p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* The header of a WAV file of n samples. */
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

/* Split an order at its colons into at most 6 fields; returns how many. */
static int fields(char* s, char** out){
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

/* Carry out one order. */
static void order(char** f, int n){
  char* what = f[1];
  int a = n > 2 ? atoi(f[2]) : 0;
  int b = n > 3 ? atoi(f[3]) : 0;
  int c = n > 4 ? atoi(f[4]) : 0;
  if (!strcmp(what, "music")) synth_music(a);
  else if (!strcmp(what, "layers")) synth_layers(a);
  else if (!strcmp(what, "say")) synth_say(a);
  else if (!strcmp(what, "hush")) synth_hush();
  else if (!strcmp(what, "effect")) synth_effect(a, n > 3 ? b : 255, c);
  else if (!strcmp(what, "hum")) synth_hum(a, b);
  else if (!strcmp(what, "room")) synth_room(a);
  else if (!strcmp(what, "levels")) synth_levels(a, b, c);
  else if (!strcmp(what, "ambience")) synth_ambience(a);
  else {
    printf("listen: no order called '%s'; expected music, layers, say, hush, effect, hum, room, levels or ambience\n", what);
    exit(2);
  }
}

/* Seconds as a number of blocks, from text such as "12.5". */
static int blocks_of(char* s){
  int whole = 0;
  int frac = 0;
  int scale = 1;
  while (*s >= '0' && *s <= '9') whole = whole * 10 + *s++ - '0';
  if (*s == '.'){
    s++;
    while (*s >= '0' && *s <= '9' && scale < 10000){
      frac = frac * 10 + *s++ - '0';
      scale *= 10;
    }
  }
  return whole * BLOCKS_PER_SECOND + frac * BLOCKS_PER_SECOND / scale;
}

/* Play the orders of the command line and write what is heard. */
int main(int argc, char** argv){
  int quiet = argc > 1 && !strcmp(argv[1], "-q");
  if (quiet){
    argv++;
    argc--;
  }
  if (argc < 3){
    printf("usage: listen [-q] OUT.wav SECONDS [T:ORDER:ARGS ...]\n");
    return 2;
  }
  if (synth_init()){
    printf("listen: cannot read data/voice.dat and data/music.dat here\n");
    return 1;
  }
  int total = blocks_of(argv[2]);
  short* pcm = malloc(total * BLOCK * 2 + 2);
  int next = 3;
  int peak[THROATS] = {0};
  for (int b = 0; b < total; b++){
    while (next < argc){
      char copy[256];
      char* f[6];
      int i = 0;
      while (argv[next][i] && i < 255){
        copy[i] = argv[next][i];
        i++;
      }
      copy[i] = 0;
      int n = fields(copy, f);
      if (n < 2){
        printf("listen: order '%s' is not TIME:WHAT[:ARGS]\n", argv[next]);
        return 2;
      }
      if (blocks_of(f[0]) > b) break;
      order(f, n);
      next++;
    }
    synth_block(pcm + b * BLOCK);
    for (int k = 0; k < THROATS; k++) if (synth_loudness(k) > peak[k]) peak[k] = synth_loudness(k);
    if ((b + 1) % BLOCKS_PER_SECOND == 0 && !quiet){
      printf("%3d s: voices %3d %3d %3d %3d\n", (b + 1) / BLOCKS_PER_SECOND, peak[0], peak[1], peak[2], peak[3]);
      for (int k = 0; k < THROATS; k++) peak[k] = 0;
    }
  }
  if (strcmp(argv[1], "-")){
    unsigned char h[44];
    wav_header(h, total * BLOCK);
    void* f = fopen(argv[1], "wb");
    if (!f){
      printf("listen: cannot write %s\n", argv[1]);
      return 1;
    }
    fwrite(h, 1, 44, f);
    fwrite(pcm, 2, total * BLOCK, f);
    fclose(f);
  }
  return 0;
}
