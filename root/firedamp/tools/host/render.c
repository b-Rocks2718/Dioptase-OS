/* FIREDAMP's sound on the development machine: renders a piece, a line of
 * Marl's, an effect, a loop, or a timeline of orders to a WAV file (25 kHz, 16
 * bits, mono), with the same synthesizer that runs in the game (synth.c,
 * voice.c, mix.c, and tools/host/mix_host.c for mix.s). Built and run by
 * tools/sound/render.py; see there for the commands. Prints the peak, the
 * samples that hit full scale, how many sounds were mixed, on average and at most,
 * and how often and how far the limiter had to hold the bus down. If the
 * environment names a file in RENDER_ONSETS, the second at which each block
 * that began a sound starts goes into it, a line each (synth_onsets). If
 * RENDER_SECONDS is set, the sounds mixed are printed second by second too. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../../plat.h"
#include "../../mix.h"
#include "../../synth.h"
#include "../../sound.h"

extern char* host_root;

static FILE* out;
static FILE* onsets_file;            /* or 0 */
static int onsets_seen;
static int samples;
static int peak;
static int clipped;
static int most;
static long long sounds;             /* sounds mixed, summed over the blocks */
static int blocks_made;
static int limited;                  /* blocks in which the limiter held the bus down */
static int deepest = 4096;           /* the least gain it had */
static double energy;
static int by_second;                /* RENDER_SECONDS: print each second's sounds */
static int second_sounds;            /* summed over the blocks of this second */
static int second_most;
static int loop_asked[LOOPS];        /* what the orders last asked of each loop */

/* A loop asked for: the process of the sound (sound.c) hands the game's
 * requests to the synthesizer again before every CHUNK of two blocks, and so
 * does block(), so that synth_loop sees them as it does in the game. */
static void ask_loop(int loop, int near){
  if (loop >= 0 && loop < LOOPS) loop_asked[loop] = near;
  synth_loop(loop, near);
}

/* A little endian word. */
static void put32(FILE* f, int v){
  fputc(v & 255, f);
  fputc(v >> 8 & 255, f);
  fputc(v >> 16 & 255, f);
  fputc(v >> 24 & 255, f);
}

/* What stands in front of n samples in a WAV file: 16 bits, one channel, at the rate
 * of the machine. */
static void header(FILE* f, int n){
  fwrite("RIFF", 1, 4, f);
  put32(f, 36 + 2 * n);
  fwrite("WAVEfmt ", 1, 8, f);
  put32(f, 16);
  fputc(1, f); fputc(0, f);          /* PCM */
  fputc(1, f); fputc(0, f);          /* mono */
  put32(f, RATE);
  put32(f, RATE * 2);
  fputc(2, f); fputc(0, f);
  fputc(16, f); fputc(0, f);
  fwrite("data", 1, 4, f);
  put32(f, 2 * n);
}

/* Make one block and write it. */
static void block(void){
  short pcm[BLOCK];
  if (blocks_made % 2 == 0)
    for (int i = 0; i < LOOPS; i++) synth_loop(i, loop_asked[i]);
  synth_block(pcm);
  for (int i = 0; i < BLOCK; i++){
    int x = pcm[i] < 0 ? -pcm[i] : pcm[i];
    if (x > peak) peak = x;
    if (x >= 32767) clipped++;
    energy += (double)pcm[i] * pcm[i];
  }
  if (synth_sounding() > most) most = synth_sounding();
  sounds += synth_sounding();
  blocks_made++;
  second_sounds += synth_sounding();
  if (synth_sounding() > second_most) second_most = synth_sounding();
  if (by_second && blocks_made % BLOCKS_PER_SECOND == 0){
    printf("render: second %d: %.1f sounds on average, at most %d\n", blocks_made / BLOCKS_PER_SECOND - 1,
           second_sounds / (double)BLOCKS_PER_SECOND, second_most);
    second_sounds = 0;
    second_most = 0;
  }
  if (synth_limit() < 4096) limited++;
  if (synth_limit() < deepest) deepest = synth_limit();
  if (onsets_file && synth_onsets() != onsets_seen){
    onsets_seen = synth_onsets();
    fprintf(onsets_file, "%.4f\n", samples / (double)RATE);
  }
  fwrite(pcm, 2, BLOCK, out);
  samples += BLOCK;
}

/* Let the synthesizer run, block by block. */
static void run_seconds(double s){
  int n = (int)(s * BLOCKS_PER_SECOND + 0.5);
  for (int i = 0; i < n; i++) block();
}

/* A timeline: lines of "<second> <order> <numbers>", in order of time; orders
 * as in sound.h without "sound_": music, danger, play, loop, sting, say, hush,
 * advise (the stratum and num_sum of the text), unadvise, muffle, levels, and
 * end. # begins a remark. */
static int timeline(char* name){
  FILE* f = fopen(name, "r");
  if (!f){
    fprintf(stderr, "render: cannot open timeline %s\n", name);
    return -1;
  }
  char line[256];
  int number = 0;
  while (fgets(line, sizeof line, f)){
    number++;
    char* hash = strchr(line, '#');
    if (hash) *hash = 0;
    double at;
    char order[32];
    int a = 0, b = 0, c = 0;
    int got = sscanf(line, "%lf %31s %d %d %d", &at, order, &a, &b, &c);
    if (got < 2) continue;
    while (samples < (int)(at * RATE)) block();
    if (!strcmp(order, "music")) synth_music(a);
    else if (!strcmp(order, "danger")) synth_danger(a);
    else if (!strcmp(order, "play")) synth_play(a, got > 3 ? b : 256, got > 4 ? c : 256);
    else if (!strcmp(order, "loop")) ask_loop(a, b);
    else if (!strcmp(order, "sting")) synth_sting(a);
    else if (!strcmp(order, "say")) synth_say(a);
    else if (!strcmp(order, "hush")) synth_hush();
    else if (!strcmp(order, "advise")) synth_advise(a, b);
    else if (!strcmp(order, "unadvise")) synth_unadvise();
    else if (!strcmp(order, "muffle")) synth_muffle(a);
    else if (!strcmp(order, "levels")) synth_levels(a, b, c);
    else if (!strcmp(order, "end")) break;
    else {
      fprintf(stderr, "render: %s:%d: expected an order of sound.h, found \"%s\"\n", name, number, order);
      fclose(f);
      return -1;
    }
  }
  fclose(f);
  return 0;
}

/* How it is called, for somebody who called it otherwise. */
static int usage(void){
  fprintf(stderr,
    "usage: render <root> <out.wav> piece <n> <seconds> [danger]\n"
    "       render <root> <out.wav> say <line>\n"
    "       render <root> <out.wav> advise <map> <sum>\n"
    "       render <root> <out.wav> play <effect> [loud] [pitch]\n"
    "       render <root> <out.wav> loop <n> <near> <seconds>\n"
    "       render <root> <out.wav> sting <n> [piece]\n"
    "       render <root> <out.wav> timeline <file>\n");
  return 2;
}

/* One sound, or a whole timeline of them, into a WAV file. */
int main(int argc, char** argv){
  if (argc < 4) return usage();
  host_root = argv[1];
  if (synth_init()) return 1;
  out = fopen(argv[2], "wb");
  if (!out){
    fprintf(stderr, "render: cannot write %s\n", argv[2]);
    return 1;
  }
  header(out, 0);
  char* onsets_name = getenv("RENDER_ONSETS");
  if (onsets_name && *onsets_name){
    onsets_file = fopen(onsets_name, "w");
    if (!onsets_file){
      fprintf(stderr, "render: cannot write the beginnings to %s (RENDER_ONSETS)\n", onsets_name);
      return 1;
    }
  }
  by_second = getenv("RENDER_SECONDS") != 0;
  char* what = argv[3];
  int status = 0;
  if (!strcmp(what, "piece") && argc >= 6){
    synth_danger(argc > 6 ? atoi(argv[6]) : 0);
    synth_music(atoi(argv[4]));
    run_seconds(atof(argv[5]));
  } else if (!strcmp(what, "say") && argc >= 5){
    synth_say(atoi(argv[4]));
    run_seconds(0.1);
    while (synth_speaking()) run_seconds(0.1);
    run_seconds(0.4);
  } else if (!strcmp(what, "advise") && argc >= 6){
    synth_advise(atoi(argv[4]), (int)strtoul(argv[5], 0, 0));
    run_seconds(0.1);
    while (synth_advising()) run_seconds(0.1);
    run_seconds(0.4);
  } else if (!strcmp(what, "play") && argc >= 5){
    synth_play(atoi(argv[4]), argc > 5 ? atoi(argv[5]) : 256, argc > 6 ? atoi(argv[6]) : 256);
    run_seconds(0.02);
    while (synth_sounding() > 0) run_seconds(0.02);
    run_seconds(0.2);
  } else if (!strcmp(what, "loop") && argc >= 7){
    ask_loop(atoi(argv[4]), atoi(argv[5]));
    run_seconds(atof(argv[6]));
  } else if (!strcmp(what, "sting") && argc >= 5){
    if (argc > 5){
      synth_music(atoi(argv[5]));
      run_seconds(4);
    }
    synth_sting(atoi(argv[4]));
    run_seconds(6);
  } else if (!strcmp(what, "timeline") && argc >= 5){
    status = timeline(argv[4]);
  } else return usage();
  fseek(out, 0, SEEK_SET);
  header(out, samples);
  fclose(out);
  if (onsets_file) fclose(onsets_file);
  printf("render: %.2f s, peak %d (%.1f dBFS), %d clipped, rms %.1f dBFS, %.1f sounds on average, at most %d\n",
         samples / (double)RATE, peak, peak > 0 ? 20 * log10(peak / 32767.0) : -99.0,
         clipped, energy > 0 ? 10 * log10(energy / samples / (32767.0 * 32767.0)) : -99.0,
         blocks_made ? sounds / (double)blocks_made : 0.0, most);
  printf("render: the limiter held the bus down in %.1f %% of the blocks, by %.1f dB at the most\n",
         blocks_made ? 100.0 * limited / blocks_made : 0.0, deepest > 0 ? 20 * log10(4096.0 / deepest) : 99.0);
  return status;
}
