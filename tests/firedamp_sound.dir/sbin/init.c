/*
 * The sound of FIREDAMP, checked on the machine it was written for.
 *
 * 1. The inner loops of the sound exist twice: in assembly (mix.s) and in C
 *    (tools/host/mix_host.c), which the development machine runs when it
 *    renders sound to look at. Both are called with the same random arguments
 *    and must leave the same memory behind, also just outside the part they
 *    are to write.
 * 2. The process of the sound (sound.c) plays for some sixteen seconds beside
 *    a stand-in for the game's main process. Like a game that draws, the
 *    stand-in never lets go of core 0 by itself: it waits for the next picture
 *    in a loop, and only sound_turn, once a picture of 50 jiffies, lets the
 *    process of the sound have its turn. One picture in BUSY_EVERY takes 40 ms
 *    instead. The stand-in orders the title, the first stratum with danger
 *    coming and going, the machines and the hearth, three loops, effects that
 *    overlap, a sting, a muffle, and two of Marl's lines, one of them hushed.
 *    While it plays, the process must own the device (audio_open fails for
 *    anybody else), the ring of the device must never run dry (sound_dry),
 *    and Marl must be heard (sound_voice), and be silent after the hush.
 *    Then Marl's advice: the first piece of the first stratum's map is asked
 *    for by its text, as the map screen does, and must be said
 *    (sound_advising) without counting as a line of a tube (sound_voice); a
 *    text that has no recording must end it; asked again, it must make way
 *    for a line of a tube. The text is taken from data/1.map on the guest's
 *    disk, so that the sum of it is made here, by num_sum compiled with bcc.
 * 3. sound_stop gives the device back.
 * 4. A game that ends without sound_stop: its process of the sound has to
 *    notice by itself and give the device back within ORPHAN_PATIENCE.
 *
 * Besides, the stand-in counts the rounds of its waiting loop, first for a
 * second without sound and then while the sound plays. What the sound takes
 * from those rounds is its cost on core 0: system calls, switches and waits
 * included. It is printed on lines that the .ok file does not compare: the
 * average while music plays at full danger with a voice, effects and three
 * loops, the worst second, and every second.
 *
 * Two variants of the program only play, and check no more than that the ring
 * never ran dry. Built with -DSOUND_COST (root/firedamp/tools/sound/cost.sh),
 * it plays the heaviest load for the emulator's profile: COST_MUSIC (a piece
 * of sound.h, the first stratum unless the build says otherwise) at full
 * danger with Marl speaking, a fight and three loops. Built with
 * -DSOUND_MINUTE (root/firedamp/tools/sound/minute.sh), it plays the orders
 * of /firedamp/minute.txt, a minute of the game from the prologue to the dawn,
 * while the emulator records what the device gets.
 *
 * It runs as init, pinned to core 0 like the game's main process; no screen or
 * mouse is used. Without audio flags or a display the emulator drains the
 * device's ring on emulated time, the clock of the jiffies too, so whether the
 * ring runs dry does not depend on how fast the host is. The minute is run
 * headless with a recording instead, where both follow the host's clock, as
 * they do for a player; its costs are then partly the host's.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/crt/unistd.h"
#include "../../../root/firedamp/plat.h"
#include "../../../root/firedamp/mix.h"
#include "../../../root/firedamp/sound.h"
#include "../../../root/firedamp/script.h"

void ref_mix_smooth(int* out, int n, struct Reading* r);
void ref_mix_rough(int* out, int n, struct Reading* r);
void ref_mix_pole(int* out, int* in, int n, struct Pole* p);
void ref_mix_pole_add(int* out, int* in, int n, struct Pole* p);
void ref_mix_pair(int* buf, int n, struct Pair* p);
int ref_mix_noise(int* out, int n, int seed, int level, int slope);
void ref_mix_wave(int* out, int n, struct Tone* t, int* table);
void ref_mix_glottis(int* out, int n, struct Glottis* g, int* table);
void ref_mix_add(int* out, int* in, int n, int gain);
void ref_mix_comb(int* buf, int n, struct Comb* c);
void ref_mix_room(int* out, int* in, int n, struct Room* r);
void ref_mix_up(int* out, int* in, int n, int* held);
void ref_mix_out(short* pcm, int* in, int n);
void ref_mix_clear(int* out, int n);

#define CASES 60                     /* calls of each loop */

static unsigned seed = 20261222;
static int failures;

/* A random word. */
static unsigned any(void){
  seed = seed * 1664525u + 1013904223u;
  return seed ^ seed >> 15;
}

/* 0 .. n - 1. */
static int below(int n){ return (any() >> 4) % (unsigned)n; }

/* A random number of up to `bits` bits, with its sign. */
static int some(int bits){ return (int)any() >> (32 - bits); }

/* Print a line of the result, with its arguments. */
static void say_result(char* text, int a, int b){
  int args[2];
  args[0] = a;
  args[1] = b;
  printf(text, args);
}

/* ---- 1. The loops --------------------------------------------------------- */

/* Where a loop works: the assembly in the first array, the C in the second.
 * The struct that a loop is given lies at the start, the samples after it. */
#define ROOM 4600
static unsigned mine[4600];
static unsigned yours[4600];
#define SAMPLES 16                   /* where the samples begin after a small struct */
#define OTHER 300                    /* a second row of samples */
#define AFTER_ROOM 4200              /* samples after a struct Room, which takes 4109 words */

static unsigned char bytes[4096];    /* a recording: only read */
static int table[1024];              /* a waveform: only read */
/* One entry of a glottis's table (mix.h, mix_glottis): a pulse, then how open
 * the glottis is. A struct because bcc takes no product as an array's size. */
struct GlottisEntry {
  int pulse;
  int open;
};
static struct GlottisEntry pulses[WAVE_SIZE]; /* only read */

/* The first `words` of both, the same random words. */
static void fill(int words){
  for (int i = 0; i < words; i++){
    mine[i] = any();
    yours[i] = mine[i];
  }
}

/* The same word in both, at a place. */
static void put(int at, unsigned v){
  mine[at] = v;
  yours[at] = v;
}

/* The first `words` of both must be the same now. */
static void compare(char* loop, int number, int words){
  for (int i = 0; i < words; i++){
    if (mine[i] == yours[i]) continue;
    if (failures++ < 12){
      int args[5];
      args[0] = (int)loop;
      args[1] = number;
      args[2] = i;
      args[3] = mine[i];
      args[4] = yours[i];
      printf("*** firedamp sound: %s, case %d: word %d is %X in assembly but %X in C\n", args);
    }
    return;
  }
}

/* A row of samples in each array. */
#define MINE(at) ((int*)mine + (at))
#define YOURS(at) ((int*)yours + (at))

/* mix_smooth and mix_rough, which read recordings at any speed. A reading
 * moves at most 4 bytes a sample, so it stays inside `bytes`. */
static void check_readers(void){
  for (int n = 0; n < CASES; n++){
    for (int way = 0; way < 2; way++){
      fill(SAMPLES + 140);
      int count = 1 + below(120);
      put(0, any());                               /* frac */
      put(1, (unsigned)(bytes + below(2048)));     /* at */
      put(2, some(8 + below(24)));                 /* level */
      put(3, some(4 + below(16)));                 /* slope */
      put(4, any());                               /* step_frac */
      put(5, below(4));                            /* step_int */
      if (way){
        mix_rough(MINE(SAMPLES), count, (struct Reading*)mine);
        ref_mix_rough(YOURS(SAMPLES), count, (struct Reading*)yours);
      } else {
        mix_smooth(MINE(SAMPLES), count, (struct Reading*)mine);
        ref_mix_smooth(YOURS(SAMPLES), count, (struct Reading*)yours);
      }
      compare(way ? "mix_rough" : "mix_smooth", n, SAMPLES + 140);
    }
  }
}

/* The filters: mix_pole into another row, added to it, and in place; mix_pair;
 * mix_comb. Coefficients are random words, so sums overflow as they may. */
static void check_filters(void){
  for (int n = 0; n < CASES; n++){
    for (int way = 0; way < 3; way++){
      fill(OTHER + 140);
      int count = 2 + 2 * below(60);
      int out = way == 2 ? SAMPLES : OTHER;
      if (way == 1){
        mix_pole_add(MINE(out), MINE(SAMPLES), count, (struct Pole*)mine);
        ref_mix_pole_add(YOURS(out), YOURS(SAMPLES), count, (struct Pole*)yours);
      } else {
        mix_pole(MINE(out), MINE(SAMPLES), count, (struct Pole*)mine);
        ref_mix_pole(YOURS(out), YOURS(SAMPLES), count, (struct Pole*)yours);
      }
      compare(way == 1 ? "mix_pole_add" : way ? "mix_pole in place" : "mix_pole", n, OTHER + 140);
    }

    fill(SAMPLES + 140);
    int count = 2 + 2 * below(60);
    mix_pair(MINE(SAMPLES), count, (struct Pair*)mine);
    ref_mix_pair(YOURS(SAMPLES), count, (struct Pair*)yours);
    compare("mix_pair", n, SAMPLES + 140);

    /* struct Comb: at, delay, gain, damp, low, then its line; samples after. */
    fill(OTHER + 600);
    put(0, below(COMB_LINE));
    put(1, 1 + below(COMB_LINE - 1));
    count = 1 + below(120);
    mix_comb(MINE(600), count, (struct Comb*)mine);
    ref_mix_comb(YOURS(600), count, (struct Comb*)yours);
    compare("mix_comb", n, OTHER + 600);
  }
}


/* What makes sound out of nothing: mix_noise, mix_wave and mix_glottis;
 * mix_add, mix_up and mix_out, which carry it on; and mix_clear. */
static void check_sources(void){
  for (int i = 0; i < 1024; i++) table[i] = some(16);
  for (int i = 0; i < WAVE_SIZE; i++){
    pulses[i].pulse = some(16);
    pulses[i].open = below(4097);
  }
  for (int n = 0; n < CASES; n++){
    /* mix_noise returns its seed: it is kept in word 1 of each. */
    fill(SAMPLES + 140);
    int count = 1 + below(120);
    int start = any();
    int level = any();
    int slope = some(4 + below(24));
    mine[1] = mix_noise(MINE(SAMPLES), count, start, level, slope);
    yours[1] = ref_mix_noise(YOURS(SAMPLES), count, start, level, slope);
    compare("mix_noise", n, SAMPLES + 140);

    /* struct Tone: phase, step, level, slope. */
    fill(SAMPLES + 140);
    put(3, some(4 + below(24)));
    count = 1 + below(120);
    mix_wave(MINE(SAMPLES), count, (struct Tone*)mine, table);
    ref_mix_wave(YOURS(SAMPLES), count, (struct Tone*)yours, table);
    compare("mix_wave", n, SAMPLES + 140);

    /* struct Glottis: phase, step, level, slope, breath, breath_slope, seed,
     * last, then puff and steady, which mix.h keeps below 2^14 together. The
     * other words are random, so its products overflow, alike in both. */
    fill(SAMPLES + 140);
    put(8, below(8192));
    put(9, below(8192));
    count = 1 + below(120);
    mix_glottis(MINE(SAMPLES), count, (struct Glottis*)mine, (int*)pulses);
    ref_mix_glottis(YOURS(SAMPLES), count, (struct Glottis*)yours, (int*)pulses);
    compare("mix_glottis", n, SAMPLES + 140);

    fill(OTHER + 140);
    count = 2 + 2 * below(60);
    int gain = some(8 + below(24));
    mix_add(MINE(OTHER), MINE(SAMPLES), count, gain);
    ref_mix_add(YOURS(OTHER), YOURS(SAMPLES), count, gain);
    compare("mix_add", n, OTHER + 140);

    /* mix_up keeps the five samples before in[0] in words 0..4 of each, and
     * leaves the last five it read there. Random words overflow its sums,
     * which both must do alike. */
    fill(OTHER + 260);
    count = 1 + below(120);
    mix_up(MINE(OTHER), MINE(SAMPLES), count, MINE(0));
    ref_mix_up(YOURS(OTHER), YOURS(SAMPLES), count, YOURS(0));
    compare("mix_up", n, OTHER + 260);

    /* Samples near full scale, and beyond it so that they are clipped; the
     * 16 bit samples begin at any halfword. */
    fill(OTHER + 140);
    for (int i = SAMPLES; i < SAMPLES + 140; i++) put(i, some(29 + below(4)));
    count = 1 + below(120);
    int odd = below(2);
    mix_out((short*)MINE(OTHER) + odd, MINE(SAMPLES), count);
    ref_mix_out((short*)YOURS(OTHER) + odd, YOURS(SAMPLES), count);
    compare("mix_out", n, OTHER + 140);

    fill(SAMPLES + 140);
    count = 4 + 4 * below(30);
    mix_clear(MINE(SAMPLES), count);
    ref_mix_clear(YOURS(SAMPLES), count);
    compare("mix_clear", n, SAMPLES + 140);
  }
}

/* mix_room: struct Room with its four lines, then the samples, which go into
 * another row or are given the echo in place. A pair of samples is one step
 * of the room, so there are always an even number. */
static void check_room(void){
  for (int n = 0; n < CASES; n++){
    fill(ROOM);
    put(0, below(ROOM_LINE));                      /* at */
    put(2, below(32769));                          /* damp */
    for (int k = 0; k < 4; k++) put(4 + k, 1 + below(ROOM_LINE - 1));
    int count = 2 + 2 * below(60);
    int out = below(2) ? AFTER_ROOM : AFTER_ROOM + 200;
    mix_room(MINE(out), MINE(AFTER_ROOM), count, (struct Room*)mine);
    ref_mix_room(YOURS(out), YOURS(AFTER_ROOM), count, (struct Room*)yours);
    compare(out == AFTER_ROOM ? "mix_room in place" : "mix_room", n, ROOM);
  }
}

/* ---- 2. The process ------------------------------------------------------- */

#define PICTURE 50                   /* jiffies of a picture: 1/60 s */
#define BUSY 120                     /* jiffies of a picture that takes 40 ms */
#define BUSY_EVERY 23                /* one picture in so many takes that long */
#define SECOND 3000                  /* jiffies */
#ifdef SOUND_COST
#define ONLY_PLAYS 1
#define PICTURES 600                 /* ten seconds, all of them heavy */
#define HEAVY_FROM 60
#define HEAVY_TO 590
#endif
#ifdef SOUND_MINUTE
#define ONLY_PLAYS 1
#define PICTURES 3800                /* a minute, the busy pictures, and a little more */
#define HEAVY_FROM 60                /* the cost of the whole minute */
#define HEAVY_TO 3700
#endif
#ifndef ONLY_PLAYS
/* The first piece of advice in data/1.map, as the game asks for it: the first
 * sentence of its first line "say goal-N ...", from the first letter after the
 * name on. */
static char advice[200];

/* Find it; returns 0 if the map is not there or has no advice. */
static int find_advice(void){
  int bytes;
  char* map = (char*)plat_map_file("/firedamp/data/1.map", &bytes);
  char* prefix = "say goal-";
  if (!map) return 0;
  for (int i = 0; i < bytes; i++){
    if (i > 0 && map[i - 1] != '\n') continue;
    int k = 0;
    while (prefix[k] && i + k < bytes && map[i + k] == prefix[k]) k++;
    if (prefix[k]) continue;
    int at = i + k;
    while (at < bytes && map[at] != ' ' && map[at] != '\n') at++;
    while (at < bytes && map[at] == ' ') at++;
    int n = 0;
    while (at < bytes && map[at] != '\n' && map[at] != '\r' && n < 199){
      advice[n++] = map[at++];
      if (advice[n - 1] == '.' && at < bytes && map[at] == ' ') break;
    }
    advice[n] = 0;
    return n > 0;
  }
  return 0;
}

#define PICTURES 1020                /* of the stand-in's play: 17 s and the busy ones */
#define HEAVY_FROM 360               /* pictures with music at full danger, a voice, */
#define HEAVY_TO 690                 /* effects and three loops */
#endif
#define ORPHAN_PATIENCE 15000        /* jiffies for a process without its game to leave: 5 s */

/* Instructions of core 0 in a second, in thousandths: a jiffy is 33,333 ticks
 * of the PIT, and the emulator counts one tick for every instruction. */
#define PER_THOUSANDTH 99999

static volatile unsigned spins;      /* rounds of the waiting loop so far */

/* What the sound took second by second while it played, in thousandths of
 * core 0, printed after the worst so that a reader can see when it was. */
#define SECONDS_KEPT 100
static int second_cost[SECONDS_KEPT];
static int seconds_kept;

/* Wait for jiffy `until` without letting go of the core, as a game that draws
 * does, and count the rounds. Most of the time goes to the rounds themselves,
 * in user mode, and only a little to asking the kernel for the time. */
static void spin(unsigned until){
  while ((int)(get_current_jiffies() - until) < 0){
    for (int i = 0; i < 256; i++) spins++;
  }
}

/* Effects that overlap while danger is at its height: hits of every hue, and
 * louder things. */
#define BANG_KINDS 10
static int bangs[10];

/* Effects as they come in a fight: something loud four times a second,
 * steps, and spits of every hue. */
static void fight(int p){
  if (p % 15 == 0) sound_play(bangs[p / 15 % BANG_KINDS], 160 + below(96), 220 + below(72));
  if (p % 10 == 3) sound_play(SFX_STEP, 200, 256);
  if (p % 13 == 5) sound_play(SFX_SPIT + p % 8, 220, 256);
}

#ifdef SOUND_COST
#ifndef COST_MUSIC
#define COST_MUSIC MUSIC_STRATUM
#endif
/* Built with -DSOUND_COST (tools/sound/cost.sh), the program only plays, for
 * the emulator's profile: COST_MUSIC at full danger with Marl speaking all
 * the time, a fight, and three loops, from the first picture to the last. */
static void orders(int p){
  if (p == 0){
    sound_music(COST_MUSIC);
    sound_danger(256);
  }
  sound_loop(LOOP_FIRE, 200);
  sound_loop(LOOP_WATER, 150);
  sound_loop(LOOP_WIND, 120);
  if (p == 0) sound_say(SAY_PROLOGUE_1);
  if (p == say_ticks[SAY_PROLOGUE_1]) sound_say(SAY_CINDER_WAKE);
  fight(p);
}
#endif
#ifdef SOUND_MINUTE
/* Built with -DSOUND_MINUTE (tools/sound/minute.sh), the program plays the
 * orders of /firedamp/minute.txt (tools/sound/minute.txt, which the
 * development machine renders too): lines of "<second> <order> <numbers>",
 * the orders those of sound.h without "sound_", given when their second has
 * come by the clock of the jiffies, so that pictures that take 40 ms do not
 * move them. */
#define MINUTE_BYTES 16384
#define MINUTE_ORDERS 400
static char minute[MINUTE_BYTES];
static int order_ms[MINUTE_ORDERS];  /* when, in ms from the first picture */
static char* order_word[MINUTE_ORDERS]; /* the order, its word in minute[] */
static int order_number[MINUTE_ORDERS][3]; /* its numbers; play's loud and pitch are 256 when not given */
static int order_count;
static int order_next;
static unsigned minute_from;         /* the jiffy of the first picture */
static int minute_loop[LOOPS];       /* how near each loop is until the next order for it */

/* Spaces and tabs at s. */
static char* blanks(char* s){
  while (*s == ' ' || *s == '\t') s++;
  return s;
}

/* A number at *s, with its sign, moving *s past it; `point` digits after a
 * decimal point count too (12.5 with point 3 is 12500). Returns 0 and leaves
 * *s if there is no number there. */
static int read_number(char** s, int point, int* got){
  char* at = blanks(*s);
  int sign = 1;
  if (*at == '-'){
    sign = -1;
    at++;
  }
  if (*at < '0' || *at > '9'){
    *got = 0;
    return 0;
  }
  int v = 0;
  while (*at >= '0' && *at <= '9') v = v * 10 + *at++ - '0';
  int places = 0;
  if (point && *at == '.'){
    at++;
    while (*at >= '0' && *at <= '9'){
      if (places < point){
        v = v * 10 + *at - '0';
        places++;
      }
      at++;
    }
  }
  while (places++ < point) v *= 10;
  *s = at;
  *got = 1;
  return sign * v;
}

/* Whether the word at s is `name`, followed by a blank or the end of the line. */
static int word_is(char* s, char* name){
  while (*name && *s == *name){
    s++;
    name++;
  }
  return !*name && (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r' || *s == 0);
}

/* Read /firedamp/minute.txt into the orders; returns 0, or -1 with a message. */
static int read_minute(void){
  int bytes = plat_read_file("/firedamp/minute.txt", minute, MINUTE_BYTES - 1);
  if (bytes < 0){
    printf("*** firedamp sound: cannot read /firedamp/minute.txt, or it is over 16 KiB (MINUTE_BYTES): minute.sh puts it on the disk\n", 0);
    return -1;
  }
  minute[bytes] = 0;
  char* s = minute;
  int line = 0;
  while (*s){
    line++;
    char* end = s;
    while (*end && *end != '\n') end++;
    int got;
    int ms = read_number(&s, 3, &got);
    if (got && *blanks(s) != '#' && order_count < MINUTE_ORDERS){
      order_ms[order_count] = ms;
      order_word[order_count] = blanks(s);
      s = order_word[order_count];
      while (*s && *s != ' ' && *s != '\t' && *s != '\n') s++;
      order_number[order_count][1] = 256;
      order_number[order_count][2] = 256;
      for (int k = 0; k < 3 && s < end; k++){
        int v = read_number(&s, 0, &got);
        if (got) order_number[order_count][k] = v;
      }
      order_count++;
    } else if (got && order_count >= MINUTE_ORDERS){
      say_result("*** firedamp sound: minute.txt has more than %d orders, the first left over on line %d; nothing is played (raise MINUTE_ORDERS)\n", MINUTE_ORDERS, line);
      return -1;
    }
    s = *end ? end + 1 : end;
  }
  return 0;
}

/* Give order k. */
static void give(int k){
  char* w = order_word[k];
  int* n = order_number[k];
  if (word_is(w, "music")) sound_music(n[0]);
  else if (word_is(w, "danger")) sound_danger(n[0]);
  else if (word_is(w, "play")) sound_play(n[0], n[1], n[2]);
  else if (word_is(w, "loop") && n[0] >= 0 && n[0] < LOOPS) minute_loop[n[0]] = n[1];
  else if (word_is(w, "sting")) sound_sting(n[0]);
  else if (word_is(w, "say")) sound_say(n[0]);
  else if (word_is(w, "hush")) sound_hush();
  else if (word_is(w, "muffle")) sound_muffle(n[0]);
  else if (word_is(w, "levels")) sound_levels(n[0], n[1], n[2]);
  else if (!word_is(w, "end")){
    say_result("*** firedamp sound: minute.txt, order %d at %d ms: not an order of sound.h\n", k + 1, order_ms[k]);
    failures++;
  }
}

/* The orders whose time has come. */
static void orders(int p){
  if (p == 0) minute_from = get_current_jiffies();
  int ms = (get_current_jiffies() - minute_from) / (SECOND / 1000);
  while (order_next < order_count && order_ms[order_next] <= ms) give(order_next++);
  for (int i = 0; i < LOOPS; i++) sound_loop(i, minute_loop[i]);
}
#endif
#ifndef ONLY_PLAYS
/* What the stand-in for the game asks for at picture p. */
static void orders(int p){
  if (p == 0) sound_music(MUSIC_TITLE);
  if (p == 150) sound_music(MUSIC_STRATUM);
  if (p >= 150 && p < 900){
    sound_loop(LOOP_FIRE, 200);
    sound_loop(LOOP_WATER, 150);
    sound_loop(LOOP_WIND, 120);
  }
  /* Danger comes over two seconds, stays for six, and goes in one. */
  int danger = 0;
  if (p >= 210 && p < 330) danger = (p - 210) * 256 / 120;
  else if (p >= 330 && p < 690) danger = 256;
  else if (p >= 690 && p < 750) danger = (750 - p) * 256 / 60;
  sound_danger(danger);
  if (p == 300) sound_say(SAY_PROLOGUE_1);
  if (p >= 300 && p < 700) fight(p);
  if (p == 700) sound_sting(STING_FOUND);
  if (p == 740) sound_muffle(256);
  if (p == 800) sound_muffle(0);
  if (p == 760) sound_play(SFX_WARN, 256, 256);
  if (p == 780) sound_music(MUSIC_BOSS);
  if (p == 800) sound_say(SAY_CINDER_WAKE);
  if (p == 850) sound_hush();
  if (p == 870) sound_music(MUSIC_HEARTH);
  /* Advice, which play() watches: said, ended by a text that has no recording,
   * said again (once Marl has drawn breath: ADVICE_GAP in synth.c), and ended
   * by a line of a tube. */
  if (p == 880 || p == 930) sound_advise(1, advice);
  if (p == 905) sound_advise(1, "No map has this sentence, so nothing is said.");
  if (p == 960) sound_say(SAY_CINDER_WAKE);
}
#endif

/* Thousandths of core 0 that the sound took while the stand-in made `rounds`
 * rounds in `jiffies`, against `idle` rounds in a second without sound. A
 * second has some ten million rounds, so this divides before it multiplies. */
static int taken(unsigned rounds, unsigned jiffies, unsigned idle){
  unsigned per_second = rounds / jiffies * SECOND + rounds % jiffies * SECOND / jiffies;
  return 1000 - (int)(per_second / (idle / 1000));
}

/* Play, as a game would, check what can be seen of the process, and print
 * what the sound costs. */
static void play(void){
  bangs[0] = SFX_HIT;
  bangs[1] = SFX_BLAST;
  bangs[2] = SFX_CLANG;
  bangs[3] = SFX_HIT + 5;
  bangs[4] = SFX_CRUMBLE;
  bangs[5] = SFX_SPLASH;
  bangs[6] = SFX_HIT + 2;
  bangs[7] = SFX_ROAR;
  bangs[8] = SFX_GLASS;
  bangs[9] = SFX_BEAST_HURT;

  /* A second without sound: how many rounds the waiting loop makes when it
   * has the core to itself. */
  unsigned now = get_current_jiffies();
  spin(now + SECOND);
  unsigned idle = spins;

  sound_start();
  int owned = 0;
  int heard = 0;
  int quiet_after_hush = 0;
#ifndef ONLY_PLAYS
  int advised = 0;                   /* the advice was said, */
  int advice_voiced = 0;             /* and sound_voice counted it, */
  int unrecorded_ends = 0;           /* a text without a recording ended it, */
  int line_heard = 0;                /* and asked again it made way for a line */
  int line_wins = 0;
#endif
  unsigned at = get_current_jiffies();
  unsigned second_at = at;           /* the second being counted began here */
  unsigned second_spins = spins;
  int worst = 0;
  unsigned heavy_at = 0;
  unsigned heavy_spins = 0;
  int heavy = 0;
  for (int p = 0; p < PICTURES; p++){
    at += p % BUSY_EVERY == BUSY_EVERY - 1 ? BUSY : PICTURE;
    spin(at);
    orders(p);
    sound_turn();
    int voice = sound_voice();
    if (voice > heard) heard = voice;
    if (p == 899) quiet_after_hush = voice == 0;
#ifndef ONLY_PLAYS
    int advising = sound_advising();
    if (p >= 880 && p < 905 && advising) advised = 1;
    if (p >= 880 && p < 930 && voice) advice_voiced = 1;
    if (p == 925) unrecorded_ends = !advising;
    if (p > 960 && voice) line_heard = 1;
    if (p == PICTURES - 1) line_wins = !advising;
#endif
    if (p == 60){
      /* The process should have the device by now. */
      if (audio_open() == 0){
        audio_close();
        printf("*** firedamp sound: the device was free a second after sound_start: the process of the sound did not take it\n", 0);
        failures++;
      } else owned = 1;
    }
    unsigned jiffy = get_current_jiffies();
    if (p == HEAVY_FROM){
      heavy_at = jiffy;
      heavy_spins = spins;
    }
    if (p == HEAVY_TO) heavy = taken(spins - heavy_spins, jiffy - heavy_at, idle);
    if (jiffy - second_at >= SECOND){
      int cost = taken(spins - second_spins, jiffy - second_at, idle);
      if (cost > worst) worst = cost;
      if (seconds_kept < SECONDS_KEPT) second_cost[seconds_kept++] = cost;
      second_at = jiffy;
      second_spins = spins;
    }
  }
  int dry = sound_dry();
  sound_stop();

  if (owned) printf("*** firedamp sound: the process of the sound owns the device while it plays\n", 0);
  if (dry){
    say_result("*** firedamp sound: the ring of the device ran dry %d times though the game gave the process its turn at least every %d jiffies\n", dry, BUSY);
    failures++;
  } else printf("*** firedamp sound: the ring of the device never ran dry, also when a picture took 40 ms\n", 0);
#ifndef ONLY_PLAYS
  if (heard > 0 && quiet_after_hush) printf("*** firedamp sound: Marl was heard, and silent after sound_hush\n", 0);
  else {
    say_result("*** firedamp sound: Marl's loudest was %d, and after the hush he was %s\n", heard, (int)(quiet_after_hush ? "silent" : "still heard"));
    failures++;
  }
  if (advised && !advice_voiced) printf("*** firedamp sound: advice asked for by its text is said, and is not a line of a tube\n", 0);
  else {
    say_result("*** firedamp sound: advice asked for by its text was %s, and sound_voice %s it as a line of a tube\n",
               (int)(advised ? "said" : "not said: no recording has the sum that num_sum gives on this machine, or the process did not take the order"),
               (int)(advice_voiced ? "counted" : "did not count"));
    failures++;
  }
  if (unrecorded_ends) printf("*** firedamp sound: a text without a recording is not said, and ends the advice\n", 0);
  else {
    printf("*** firedamp sound: advice was still being said 20 pictures after a text without a recording was asked for\n", 0);
    failures++;
  }
  if (line_heard && line_wins) printf("*** firedamp sound: a line of a tube ends the advice and is heard\n", 0);
  else {
    say_result("*** firedamp sound: after a line of a tube was ordered during advice, the line was %s and the advice %s\n",
               (int)(line_heard ? "heard" : "not heard"), (int)(line_wins ? "had ended" : "was still being said"));
    failures++;
  }
#endif
#ifdef SOUND_MINUTE
  printf("firedamp sound: the jiffies follow the host's clock in this run, and so do the rounds below: the costs are the host's as much as the sound's (root/firedamp/tools/sound/cost.sh measures the sound)\n", 0);
#endif
  say_result("firedamp sound: %d rounds of waiting in a second without sound; %d thousandths of core 0 taken by the sound at full danger with a voice, effects and loops\n", idle, heavy);
  say_result("firedamp sound: that is %d.%d million instructions a second", heavy * PER_THOUSANDTH / 1000000, heavy * PER_THOUSANDTH / 100000 % 10);
  say_result("; the worst second took %d.%d million\n", worst * PER_THOUSANDTH / 1000000, worst * PER_THOUSANDTH / 100000 % 10);
  printf("firedamp sound: second by second from sound_start, in tenths of a million:", 0);
  for (int i = 0; i < seconds_kept; i++) say_result(" %d", second_cost[i] * PER_THOUSANDTH / 100000, 0);
  printf("\n", 0);
}

/* ---- 3. and 4. Giving the device back ------------------------------------- */

static void give_back(void){
  if (audio_open() == 0){
    audio_close();
    printf("*** firedamp sound: sound_stop gives the device back\n", 0);
  } else {
    printf("*** firedamp sound: the device is still taken after sound_stop returned\n", 0);
    failures++;
  }

  /* A game that ends without sound_stop. Its process of the sound is its
   * child; this one waits for the game alone, then for the device. */
  int game = fork();
  if (game == 0){
    sound_start();
    sound_music(MUSIC_HEARTH);
    unsigned at = get_current_jiffies();
    for (int p = 0; p < 30; p++){
      at += PICTURE;
      spin(at);
      sound_turn();
    }
    exit(0);
  }
  if (game < 0){
    printf("*** firedamp sound: fork failed, so a game that ends without sound_stop was not tried\n", 0);
    failures++;
    return;
  }
  wait_child(game);
  unsigned gone = get_current_jiffies();
  int released = 0;
  while (!released && get_current_jiffies() - gone < ORPHAN_PATIENCE){
    if (audio_open() == 0) released = 1;
    else sleep(30);
  }
  if (released){
    audio_close();
    printf("*** firedamp sound: when the game is gone, its process of the sound gives the device back by itself\n", 0);
    say_result("firedamp sound: that took %d jiffies (%d ms)\n", get_current_jiffies() - gone, (get_current_jiffies() - gone) / 3);
  } else {
    say_result("*** firedamp sound: the game has been gone for %d jiffies, and its process of the sound still has the device\n", ORPHAN_PATIENCE, 0);
    failures++;
  }
}

int main(void){
#ifndef ONLY_PLAYS
  check_readers();
  check_filters();
  check_sources();
  check_room();
  if (!failures) printf("*** firedamp sound: assembly loops agree with the C ones\n", 0);
#endif

  pin_core(0);
  if (sound_init()){
    printf("*** firedamp sound: sound_init failed: are /firedamp/data/sound.dat and voice.dat on the disk?\n", 0);
    failures++;
  } else {
    plat_shared_touch();
#ifdef SOUND_MINUTE
    if (read_minute()) failures++;
    else play();
#else
#ifndef ONLY_PLAYS
    if (!find_advice()){
      printf("*** firedamp sound: /firedamp/data/1.map has no line \"say goal-N ...\" to ask Marl about\n", 0);
      failures++;
    }
#endif
    play();
#endif
#ifndef ONLY_PLAYS
    give_back();
#endif
  }
  printf(failures ? "*** firedamp sound: something is wrong\n" : "***PASS firedamp sound\n", 0);
  return 0;
}
