/*
 * The sound of CLEAVE 2, checked on the machine it was written for.
 *
 * 1. The inner loops of the sound exist twice: in assembly (mix.s) and in C
 *    (tools/host/mix_ref.c), which the development machine runs when it
 *    renders sound to look at. Both are called with the same random arguments
 *    and must leave the same memory behind, also just outside the part they
 *    are to write.
 * 2. What the sound costs. The sound shares core 0 with the game's main
 *    process, so it may not take more of it than the first game's song did at
 *    its fullest, and the music of the places clearly less. /sbin/cleave1,
 *    built from root/cleave as it shipped, plays that song and reports its
 *    worst second (old.c); then every piece is played here with all its layers
 *    on, every speaker says a line, and a line is said over the busiest place.
 *    Each is made with synth_block alone and timed by the jiffies, which the
 *    test harness counts in emulated ticks of core 0 (3,000 to the second), so
 *    the numbers do not depend on how busy the host is. They are printed on
 *    lines that the .ok file does not compare; what is compared is that each
 *    stays within its share: the song and everything at once within the first
 *    song's worst second, the places within two thirds of it. While the song
 *    is measured, all four throats must sing in it (once they did not, when
 *    music.dat counted the song's recordings from the wrong place).
 *
 *    The climaxes are played once more to see that they keep the moments the
 *    game shows things at (check_moments).
 * 3. The process of the sound (audio.c) plays for some eighteen seconds beside
 *    a stand-in for the game's main process. Like a game that draws, the
 *    stand-in never lets go of core 0 by itself: it waits for the next picture
 *    in a loop, and only audio_turn, once a picture of 50 jiffies, lets the
 *    process of the sound have its turn; one picture in BUSY_EVERY takes 40 ms
 *    instead. It orders the hall with its four parts, then the wheel; a line of
 *    each of the four; a hush in the middle of one; effects of every size,
 *    machines, rooms. While it plays the process must own the device
 *    (audio_open fails for anybody else), the device must never run dry
 *    (audio_dry), each of the four must be heard (audio_voice) while it
 *    speaks, SPIN must be silent after the hush, and the music's clock
 *    (audio_music_time) must move. Then audio_stop must give the device back.
 *
 * It runs as init, pinned to core 0 like the game's sound process. No screen
 * or mouse is used. Without audio flags or a display the emulator drains the
 * device's ring on emulated time, the clock of the jiffies too, so whether the
 * ring runs dry does not depend on how fast the host is.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/crt/unistd.h"
#include "../../../root/cleave2/fx.h"
#include "../../../root/cleave2/plat.h"
#include "../../../root/cleave2/mix.h"
#include "../../../root/cleave2/synth.h"
#include "../../../root/cleave2/audio.h"
#include "../../../root/cleave2/world.h"
#include "../../../root/cleave2/score.h"

void ref_mix_pole(int* out, int* in, int n, struct Pole* p);
void ref_mix_pole_add(int* out, int* in, int n, struct Pole* p);
void ref_mix_pair(int* buf, int n, struct Pair* p);
int ref_mix_noise(int* out, int n, int seed, int level, int slope);
void ref_mix_wave(int* out, int n, struct Tone* t, int* table);
void ref_mix_tone(int* out, int n, struct Tone* t, int* table);
void ref_mix_add(int* out, int* in, int n, int gain);
void ref_mix_room(int* out, int* in, int n, struct Room* r);
void ref_mix_down(int* out, int* in, int n);
int ref_mix_up(int* out, int* in, int n, int last);
int ref_mix_up_set(int* out, int* in, int n, int last);
void ref_mix_out(short* pcm, int* in, int n);
void ref_mix_clear(int* out, int n);
int ref_mix_peak(int* in, int n);

#define CASES 300                    /* calls of each loop */
#define WORDS 512                    /* room each one gets */
#define BLOCKS_PER_SECOND 250
#define PLACE_SHARE 2                /* places may take this many thirds of the budget */

static unsigned seed = 20261225;
static int failures;

/* A random number of 0..n-1. */
static int pick(int n){ return (int)((fx_rand(&seed) >> 4) % (unsigned)n); }

/* Random signed numbers of up to `bits` bits. */
static int some(int bits){ return (int)fx_rand(&seed) >> (32 - bits); }

/* Say what went wrong, for the first few times. */
static void fail(char* what, int a, int b){
  int args[3];
  args[0] = (int)what;
  args[1] = a;
  args[2] = b;
  if (failures++ < 12) printf("*** cleave2 sound: %s (%d, %d)\n", args);
}

/* Two copies of the memory a loop works on: one for each version. */
static int mine[WORDS];
static int theirs[WORDS];
static int source[1024];

/* Fill both copies with the same random words. */
static void fill_both(int mask){
  for (int i = 0; i < WORDS; i++) mine[i] = theirs[i] = (int)fx_rand(&seed) & mask;
}

/* Complain if the two copies differ anywhere. */
static void same(char* what, int test){
  for (int i = 0; i < WORDS; i++){
    if (mine[i] == theirs[i]) continue;
    fail(what, test, i);
    return;
  }
}

/* Whether two rooms hold the same echoes, word by word. */
static int rooms_match(struct Room* a, struct Room* b){
  int* x = (int*)a;
  int* y = (int*)b;
  for (int i = 0; i < (int)(sizeof(struct Room) / 4); i++) if (x[i] != y[i]) return 0;
  return 1;
}

/* A resonance that does not run away: poles inside the unit circle. */
static void some_pole(int* b, int* c){
  *c = -(300000000 + pick(220000000));
  *b = some(30) / 2;
}

static struct Room my_room;
static struct Room their_room;

/* 1: every loop of mix.s against its C twin. */
static void check_loops(void){
  int table[WAVE_SIZE];
  struct Pole pa;
  struct Pole pb;
  struct Pair qa;
  struct Pair qb;
  struct Tone ta;
  struct Tone tb;
  int last_a = 0;
  int last_b = 0;
  for (int i = 0; i < WAVE_SIZE; i++) table[i] = fx_sin(i * 64) >> 15;
  my_room.gain = their_room.gain = 28000;
  my_room.damp = their_room.damp = 12000;
  for (int k = 0; k < 4; k++) my_room.delay[k] = their_room.delay[k] = 901 + 333 * k;
  for (int t = 0; t < CASES; t++){
    int at = 4 + pick(5);
    int n = 2 + pick(80) * 2;
    for (int i = 0; i < 1024; i++) source[i] = some(27);
    fill_both(0x3FFFFFF);

    pa.a = 1 + pick(100000000);
    some_pole(&pa.b, &pa.c);
    pa.y1 = some(26);
    pa.y2 = some(26);
    pb = pa;
    mix_pole(mine + at, source, n, &pa);
    ref_mix_pole(theirs + at, source, n, &pb);
    same("mix_pole differs", t);
    mix_pole_add(mine + at, source + 200, n, &pa);
    ref_mix_pole_add(theirs + at, source + 200, n, &pb);
    same("mix_pole_add differs", t);
    if (pa.y1 != pb.y1 || pa.y2 != pb.y2) fail("mix_pole leaves another state", pa.y1, pb.y1);

    qa.k = 400000000 + pick(100000000);
    some_pole(&qa.bz, &qa.cz);
    some_pole(&qa.bp, &qa.cp);
    qa.bz = -qa.bz;
    qa.cz = -qa.cz;
    qa.x1 = some(24);
    qa.x2 = some(24);
    qa.y1 = some(24);
    qa.y2 = some(24);
    qb = qa;
    for (int i = 0; i < WORDS; i++) mine[i] = theirs[i] = some(25);
    mix_pair(mine + at, n, &qa);
    ref_mix_pair(theirs + at, n, &qb);
    same("mix_pair differs", t);
    if (qa.x1 != qb.x1 || qa.x2 != qb.x2 || qa.y1 != qb.y1 || qa.y2 != qb.y2) fail("mix_pair leaves another state", qa.y1, qb.y1);

    int level = pick(255) << 16;
    int slope = some(16);
    int start = some(32);
    int x = mix_noise(mine + at, n, start, level, slope);
    int y = ref_mix_noise(theirs + at, n, start, level, slope);
    same("mix_noise differs", t);
    if (x != y) fail("mix_noise returns another seed", x, y);

    fill_both(0x3FFFFFF);
    ta.phase = some(32);
    ta.step = some(30);
    ta.level = level;
    ta.slope = slope;
    ta.mphase = some(32);
    ta.mstep = some(30);
    ta.depth = pick(60000);
    tb = ta;
    mix_wave(mine + at, n, &ta, table);
    ref_mix_wave(theirs + at, n, &tb, table);
    same("mix_wave differs", t);
    mix_tone(mine + at, n, &ta, table);
    ref_mix_tone(theirs + at, n, &tb, table);
    same("mix_tone differs", t);
    if (ta.phase != tb.phase || ta.mphase != tb.mphase || ta.level != tb.level) fail("mix_tone leaves another state", ta.phase, tb.phase);
    mix_add(mine + at, source, n, slope >> 2);
    ref_mix_add(theirs + at, source, n, slope >> 2);
    same("mix_add differs", t);
    mix_room(mine + at, source, n, &my_room);
    ref_mix_room(theirs + at, source, n, &their_room);
    same("mix_room differs", t);
    if (!rooms_match(&my_room, &their_room)) fail("mix_room leaves another state", t, n);
    mix_down(mine + at, source + 1, n);
    ref_mix_down(theirs + at, source + 1, n);
    same("mix_down differs", t);
    last_a = mix_up(mine + at, source, n, last_a);
    last_b = ref_mix_up(theirs + at, source, n, last_b);
    same("mix_up differs", t);
    if (last_a != last_b) fail("mix_up returns another sample", last_a, last_b);
    last_a = mix_up_set(mine + at, source + 300, n, last_a);
    last_b = ref_mix_up_set(theirs + at, source + 300, n, last_b);
    same("mix_up_set differs", t);
    if (last_a != last_b) fail("mix_up_set returns another sample", last_a, last_b);
    int from = pick(64);
    x = mix_peak(source + from, n);
    y = ref_mix_peak(source + from, n);
    if (x != y) fail("mix_peak finds another peak", x, y);
    mix_clear(mine + at, n);
    ref_mix_clear(theirs + at, n);
    same("mix_clear differs", t);
    /* Loud ones too, which have to be cut off. */
    for (int i = 0; i < 1024; i++) source[i] = some(t & 1 ? 27 : 31);
    mix_out((short*)mine + at, source, n);
    ref_mix_out((short*)theirs + at, source, n);
    same("mix_out differs", t);
  }
  if (!failures) printf("*** cleave2 sound: assembly loops agree with the C ones\n", 0);
}

static short pcm[BLOCK];

static int every_second;              /* print the cost of every second */
static int sang[4];                  /* the loudest each throat was while every_second */

/* Make `seconds` of sound and return the jiffies of the worst second; *sum
 * gets them all together. */
static int cost(int seconds, int* sum){
  int args[1];
  int worst = 0;
  *sum = 0;
  for (int s = 0; s < seconds; s++){
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++){
      synth_block(pcm);
      /* (Asked of the song only; four reads a block cost next to nothing.) */
      if (every_second) for (int w = 0; w < 4; w++) if (synth_loudness(w) > sang[w]) sang[w] = synth_loudness(w);
    }
    int took = (int)(get_current_jiffies() - before);
    *sum += took;
    if (took > worst) worst = took;
    args[0] = took;
    if (every_second) printf(" %d", args);
  }
  if (every_second) printf("\n", 0);
  return worst;
}

/* Run CLEAVE's song in /sbin/cleave1; returns the jiffies of its worst second. */
static int yardstick(void){
  char* argv[1];
  argv[0] = "/sbin/cleave1";
  int child = fork();
  if (child == 0){
    execv("/sbin/cleave1", 1, argv);
    printf("*** cleave2 sound: /sbin/cleave1 could not be started\n", 0);
    exit(0);
  }
  return wait_child(child);
}

/* Print a measurement: what, its worst second, its average in tenths. */
static void report(char* what, int n, int worst, int sum, int seconds){
  int args[4];
  args[0] = (int)what;
  args[1] = n;
  args[2] = worst;
  args[3] = sum * 10 / seconds;
  printf("cost %s %d: worst second %d jiffies, average %d tenths\n", args);
}

/* A line of the script of each of the four (WHO_ of score.h), or -1: the
 * first that voice.dat has, so that the test does not depend on the script. */
static int line_of[4];

static void find_lines(void){
  int bytes = 0;
  struct VoiceFile* f = (struct VoiceFile*)plat_map_file("/cleave2/data/voice.dat", &bytes);
  for (int w = 0; w < 4; w++) line_of[w] = -1;
  if (!f) return;
  for (int i = f->lines - 1; i >= 0; i--) line_of[f->recording[i].who & 3] = i;
}

/* The places, whose music has to be clearly cheaper than the song. */
static int is_place(int piece){
  return piece == MUSIC_PROLOGUE || piece == MUSIC_HUB || piece == MUSIC_HOTEL || piece == MUSIC_WHEEL ||
    piece == MUSIC_STATION || piece == MUSIC_BRIDGE || piece == MUSIC_KERNEL || piece == MUSIC_DESK;
}

/* The room each piece is heard in. */
static int room_of(int piece){
  static int rooms[15] = {ROOM_HALLS, ROOM_HALLS, ROOM_HALLS, ROOM_HUB, ROOM_HOTEL, ROOM_WHEEL, ROOM_STATION,
    ROOM_HUB, ROOM_KERNEL, ROOM_HOTEL, ROOM_WHEEL, ROOM_SNOW, ROOM_KERNEL, ROOM_HUB, ROOM_HALLS};
  return rooms[piece];
}

/* 2: what the sound costs. */
static void check_costs(void){
  int args[4];
  int budget = yardstick();
  int sum;
  int worst;
  int over = 0;
  int busiest = MUSIC_HUB;
  int most = 0;
  synth_music(0);
  worst = cost(4, &sum);
  report("silence", 0, worst, sum, 4);
  for (int piece = 1; piece <= 14; piece++){
    synth_room(room_of(piece));
    synth_music(piece);
    synth_layers(255);
    cost(1, &sum);                   /* the silence before a piece */
    int seconds = piece == MUSIC_SONG ? 150 : 40;
    if (piece == MUSIC_SONG) printf("the song, every second:", 0);
    every_second = piece == MUSIC_SONG;
    worst = cost(seconds, &sum);
    every_second = 0;
    report("piece", piece, worst, sum, seconds);
    if (worst > budget || (is_place(piece) && worst * 3 > budget * PLACE_SHARE)){
      args[0] = piece;
      args[1] = worst;
      args[2] = budget;
      printf("*** cleave2 sound: piece %d costs %d jiffies a second, more than its share of %d\n", args);
      over++;
      failures++;
    }
    if (is_place(piece) && worst > most){
      most = worst;
      busiest = piece;
    }
  }
  synth_music(0);
  synth_room(ROOM_HALLS);
  cost(2, &sum);
  /* A line of each of the four, alone, and over the busiest place. */
  for (int who = 0; who < 4; who++){
    synth_say(line_of[who]);
    worst = cost(4, &sum);
    report("voice", who, worst, sum, 4);
    synth_hush();
    cost(1, &sum);
  }
  synth_room(room_of(busiest));
  synth_music(busiest);
  synth_layers(255);
  cost(2, &sum);
  synth_say(line_of[WHO_IDLE]);
  synth_effect(CUE_STEP, 255, 0);
  synth_hum(HUM_STILL, 255);
  synth_hum(HUM_BEAM, 255);
  worst = cost(4, &sum);
  report("voice over the busiest place, with two machines", busiest, worst, sum, 4);
  synth_hum(HUM_STILL, 0);
  synth_hum(HUM_BEAM, 0);
  if (worst > budget){
    args[0] = worst;
    args[1] = budget;
    printf("*** cleave2 sound: a line over the busiest place costs %d jiffies, more than %d\n", args);
    over++;
    failures++;
  }
  synth_music(0);
  synth_hush();
  args[0] = budget;
  printf("budget: %d jiffies, the worst second of the first game's song\n", args);
  if (sang[0] && sang[1] && sang[2] && sang[3]) printf("*** cleave2 sound: all four sing in the song\n", 0);
  else {
    for (int w = 0; w < 4; w++) args[w] = sang[w];
    printf("*** cleave2 sound: in the song the four sang at most at %d %d %d %d: does music.dat begin the song where voice.dat has it?\n", args);
    failures++;
  }
  if (!over) printf("*** cleave2 sound: everything costs less than the first game's song, the places two thirds of it\n", 0);
}

/* The loudest sample made from second `from` to second `to` (in tenths of a
 * second), the piece having begun at 0. */
static int loudest(int from, int to, int* at){
  int top = 0;
  while (*at < to * BLOCKS_PER_SECOND / 10){
    synth_block(pcm);
    if (*at >= from * BLOCKS_PER_SECOND / 10){
      for (int i = 0; i < BLOCK; i++){
        int v = pcm[i] < 0 ? -pcm[i] : pcm[i];
        if (v > top) top = v;
      }
    }
    (*at)++;
  }
  return top;
}

/* 2b: the climaxes keep the times the game shows things at: YIELD's first
 * own note comes at 11.5 s after near silence, SPIN's run stops dead at 8.0 s
 * and is silent until 21 s. They begin when they are asked for, in a room
 * without noises of its own. */
static void check_moments(void){
  int args[4];
  int at = 0;
  int sum;
  /* What sounded before has to die away first. */
  synth_room(ROOM_HALLS);
  synth_music(0);
  cost(3, &sum);
  synth_music(MUSIC_CLIMAX_YIELD);
  int breath = loudest(0, 112, &at);
  int note = loudest(115, 125, &at);
  at = 0;
  synth_music(MUSIC_CLIMAX_SPIN);
  int run = loudest(70, 79, &at);
  int stop = loudest(100, 205, &at);
  int again = loudest(212, 240, &at);
  synth_music(0);
  args[0] = breath;
  args[1] = note;
  args[2] = run;
  printf("climaxes: YIELD before 11.2 s at most %d, its first note %d; SPIN's run %d", args);
  args[0] = stop;
  args[1] = again;
  printf(", after the stop %d, from 21.2 s %d\n", args);
  if (note > breath * 8 && run > stop * 30 && again > stop * 10) printf("*** cleave2 sound: the climaxes keep their moments\n", 0);
  else {
    printf("*** cleave2 sound: a climax does not keep its moment (see the line before)\n", 0);
    failures++;
  }
}

#define PICTURES 1100               /* eighteen seconds */
#define PICTURE 50                   /* jiffies to a picture, 60 to the second */
#define BUSY 120                     /* a picture that takes 40 ms */
#define BUSY_EVERY 25

static volatile unsigned spins;      /* rounds of the waiting loop so far */

/* Wait for jiffy `until` without letting go of the core, as a game that draws
 * does. */
static void spin(unsigned until){
  while ((int)(get_current_jiffies() - until) < 0){
    for (int i = 0; i < 64; i++) spins++;
  }
}

/* Orders as a game would give them, picture by picture. */
static void orders(int p){
  if (p == 0){
    /* The four parts, but not the four humming: audio_voice counts a hum too. */
    audio_room(ROOM_HUB);
    audio_music(MUSIC_HUB);
    audio_layers(0x0F);
  }
  if (p == 30) audio_say(line_of[WHO_IDLE]);
  if (p == 360) audio_say(line_of[WHO_YIELD]);
  if (p == 620) audio_say(line_of[WHO_SPIN]);
  if (p == 700) audio_hush();
  if (p == 760) audio_say(line_of[WHO_HALT]);
  if (p == 900){
    audio_room(ROOM_WHEEL);
    audio_music(MUSIC_WHEEL);
    audio_layers(0x1F);
  }
  if (p % 20 == 5) audio_effect(CUE_STEP, 200, p / 20 % 5 - 2);
  if (p == 100) audio_effect(CUE_GROW, 255, 0);
  if (p == 300) audio_effect(CUE_HELD, 255, 0);
  if (p == 330) audio_effect(CUE_LET_GO, 255, 0);
  if (p == 500) audio_effect(CUE_FORK, 255, 0);
  if (p == 530) audio_effect(CUE_JOIN, 255, 0);
  if (p == 800) audio_effect(CUE_LAND, 255, 2);
  audio_hum(HUM_STILL, p >= 100 && p < 450 ? 220 : 0);
  audio_hum(HUM_WHEEL, p >= 450 && p < 850 ? 255 : 0);
}

/* 3: the process of the sound beside a stand-in for the game. */
static void play(void){
  int args[4];
  int heard[4];
  int owned = 0;
  int quiet_after_hush = 0;
  int time_at_800 = -1;
  int time_at_880 = -1;
  for (int w = 0; w < 4; w++) heard[w] = 0;
  if (audio_init()){
    printf("*** cleave2 sound: audio_init failed\n", 0);
    failures++;
    return;
  }
  audio_start();
  unsigned at = get_current_jiffies();
  for (int p = 0; p < PICTURES; p++){
    at += p % BUSY_EVERY == BUSY_EVERY - 1 ? BUSY : PICTURE;
    spin(at);
    orders(p);
    audio_turn();
    for (int w = 0; w < 4; w++){
      int loud = audio_voice(w);
      /* Each one counts while its own line is said. */
      int mine = (w == WHO_IDLE && p < 360) || (w == WHO_YIELD && p >= 360 && p < 620) ||
        (w == WHO_SPIN && p >= 620 && p < 700) || (w == WHO_HALT && p >= 760);
      if (mine && loud > heard[w]) heard[w] = loud;
    }
    if (p == 750) quiet_after_hush = audio_voice(WHO_SPIN) == 0;
    if (p == 800) time_at_800 = audio_music_time();
    if (p == 880) time_at_880 = audio_music_time();
    if (p == 60){
      if (audio_open() == 0){
        audio_close();
        printf("*** cleave2 sound: the device was free a second after audio_start: the process of the sound did not take it\n", 0);
        failures++;
      } else owned = 1;
    }
  }
  int dry = audio_dry();
  audio_stop();
  if (owned) printf("*** cleave2 sound: the process of the sound owns the device while it plays\n", 0);
  if (dry){
    args[0] = dry;
    args[1] = BUSY;
    printf("*** cleave2 sound: the device ran dry %d times though the game gave the process its turn at least every %d jiffies\n", args);
    failures++;
  } else printf("*** cleave2 sound: the device never ran dry, also when a picture took 40 ms\n", 0);
  if (heard[0] && heard[1] && heard[2] && heard[3] && quiet_after_hush) printf("*** cleave2 sound: each of the four was heard, and SPIN was silent after audio_hush\n", 0);
  else {
    for (int w = 0; w < 4; w++) args[w] = heard[w];
    printf("*** cleave2 sound: the four were heard at most at %d %d %d %d", args);
    args[0] = (int)(quiet_after_hush ? "silent" : "still heard");
    printf(", and SPIN after the hush was %s\n", args);
    failures++;
  }
  if (time_at_800 > 0 && time_at_880 > time_at_800) printf("*** cleave2 sound: the music's clock moves\n", 0);
  else {
    args[0] = time_at_800;
    args[1] = time_at_880;
    printf("*** cleave2 sound: audio_music_time gave %d and 80 pictures later %d\n", args);
    failures++;
  }
  if (audio_open() == 0){
    audio_close();
    printf("*** cleave2 sound: audio_stop gives the device back\n", 0);
  } else {
    printf("*** cleave2 sound: the device is still taken after audio_stop returned\n", 0);
    failures++;
  }
}

/* The checks, in order; the sound is started only after the loops agree. */
int main(void){
  pin_core(0);
  check_loops();
  if (synth_init()){
    printf("*** cleave2 sound: the sound did not start: are voice.dat and music.dat in /cleave2/data?\n", 0);
    return 0;
  }
  find_lines();
  check_costs();
  check_moments();
  play();
  if (!failures) printf("***PASS cleave2 sound\n", 0);
  return 0;
}
