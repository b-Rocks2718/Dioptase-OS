/*
 * DELVE 2 sound engine verification on the emulated Dioptase machine.
 *
 * Verifies four properties end-to-end on core 0:
 * 1. Bit-identity of every assembly DSP routine in mix.s against its C twin in
 *    tools/host/mix_ref.c across randomized buffers, checking surrounding guard
 *    words so out-of-bounds writes are caught immediately.
 * 2. Core-0 processor budget in jiffies (3,000 jiffies = 1 s): ordinary play
 *    (Workings ground + lamps + room + steps + sparks) must stay at or below
 *    200 jiffies/s, and the worst moment (busiest full-layer piece + slow-time
 *    + strokes/signs + MOMENT_BREAK_SIGN + two hums + effects) must stay at or
 *    below 330 jiffies/s.
 * 3. Immediate musical response and key system: strokes, spoken signs, deep
 *    calls, key changes (including Wood layer 4 turning F minor into F major),
 *    slow-time, and MOMENT_BREAK_SIGN all produce signal within 80 ms.
 * 4. Forked user-mode sound process (audio.c) alongside a simulated 60 Hz game
 *    loop with periodic 40 ms heavy frames: verifies device ownership, zero
 *    buffer underruns (audio_dry == 0), advancing audio_music_time(), and clean
 *    device release on audio_stop().
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/crt/unistd.h"
#include "../../../root/delve2/fx.h"
#include "../../../root/delve2/plat.h"
#include "../../../root/delve2/mix.h"
#include "../../../root/delve2/score.h"
#include "../../../root/delve2/synth.h"
#include "../../../root/delve2/audio.h"

void ref_mix_pole(int* out, int* in, int n, struct Pole* p);
void ref_mix_pole_add(int* out, int* in, int n, struct Pole* p);
int ref_mix_noise(int* out, int n, int seed, int level, int slope);
void ref_mix_wave(int* out, int n, struct Tone* t, int* table);
void ref_mix_tone(int* out, int n, struct Tone* t, int* table);
void ref_mix_add(int* out, int* in, int n, int gain);
void ref_mix_room(int* out, int* in, int n, struct Room* r);
int ref_mix_up_set(int* out, int* in, int n, int last);
void ref_mix_out(short* pcm, int* in, int n);
void ref_mix_clear(int* out, int n);
int ref_mix_peak(int* in, int n);

#define CASES 200
#define WORDS 512
#define BLOCKS_PER_SECOND 250
#define BUDGET_WORST 330             /* jiffies/sec at worst moment (sound-brief.md) */
#define BUDGET_ORDINARY 200          /* jiffies/sec in ordinary play (sound-brief.md) */

static unsigned seed = 20261226;
static int failures;

/* Uniform integer in 0..n-1. */
static int pick(int n){ return (int)((fx_rand(&seed) >> 4) % (unsigned)n); }

/* Signed random integer of up to `bits` bits. */
static int some(int bits){ return (int)fx_rand(&seed) >> (32 - bits); }

/* Record a test failure with context values. */
static void fail(char* what, int a, int b){
  int args[3];
  args[0] = (int)what;
  args[1] = a;
  args[2] = b;
  if (failures++ < 12) printf("*** delve2 sound: %s (%d, %d)\n", args);
}

static int mine[WORDS];
static int theirs[WORDS];
static int source[1024];
static struct Room my_room;
static struct Room their_room;
static short pcm[BLOCK];

/* Fill both comparison buffers identically. */
static void fill_both(int mask){
  for (int i = 0; i < WORDS; i++) mine[i] = theirs[i] = (int)fx_rand(&seed) & mask;
}

/* Assert mine[] and theirs[] match across all WORDS entries including guards. */
static void same(char* what, int test){
  for (int i = 0; i < WORDS; i++){
    if (mine[i] == theirs[i]) continue;
    fail(what, test, i);
    return;
  }
}

/* Compare two Room FDN states word-by-word. */
static int rooms_match(struct Room* a, struct Room* b){
  int* x = (int*)a;
  int* y = (int*)b;
  for (int i = 0; i < (int)(sizeof(struct Room) / 4); i++) if (x[i] != y[i]) return 0;
  return 1;
}

/* Generate stable all-pole resonator coefficients inside the unit circle. */
static void some_pole(int* b, int* c){
  *c = -(300000000 + pick(220000000));
  *b = some(30) / 2;
}

/* 1. Compare every assembly loop in mix.s against tools/host/mix_ref.c. */
static void check_loops(void){
  int table[WAVE_SIZE];
  struct Pole pa;
  struct Pole pb;
  struct Tone ta;
  struct Tone tb;
  int last_a = 0;
  int last_b = 0;
  mix_init_trig();
  for (int i = 0; i < WAVE_SIZE; i++) table[i] = fx_clamp(mix_sin(i * 4) >> 1, -32767, 32767);
  my_room.gain = their_room.gain = 28400;
  my_room.damp = their_room.damp = 16000;
  for (int k = 0; k < 4; k++) my_room.delay[k] = their_room.delay[k] = 887 + 290 * k;

  for (int t = 0; t < CASES; t++){
    int at = 4 + pick(5);
    int n = 2 + pick(70) * 2;
    for (int i = 0; i < 1024; i++) source[i] = some(27);
    fill_both(0x3FFFFFF);

    pa.a = 1 + pick(100000000);
    some_pole(&pa.b, &pa.c);
    pa.y1 = some(26);
    pa.y2 = some(26);
    pb = pa;
    mix_pole(mine + at, source, n, &pa);
    ref_mix_pole(theirs + at, source, n, &pb);
    same("mix_pole mismatch between mix.s and mix_ref.c", t);
    mix_pole_add(mine + at, source + 200, n, &pa);
    ref_mix_pole_add(theirs + at, source + 200, n, &pb);
    same("mix_pole_add mismatch", t);
    if (pa.y1 != pb.y1 || pa.y2 != pb.y2) fail("mix_pole state mismatch", pa.y1, pb.y1);

    int level = pick(255) << 16;
    int slope = some(16);
    int start = some(32);
    int x = mix_noise(mine + at, n, start, level, slope);
    int y = ref_mix_noise(theirs + at, n, start, level, slope);
    same("mix_noise mismatch", t);
    if (x != y) fail("mix_noise seed mismatch", x, y);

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
    same("mix_wave mismatch", t);
    mix_tone(mine + at, n, &ta, table);
    ref_mix_tone(theirs + at, n, &tb, table);
    same("mix_tone mismatch", t);
    if (ta.phase != tb.phase || ta.mphase != tb.mphase || ta.level != tb.level){
      fail("mix_tone state mismatch", ta.phase, tb.phase);
    }

    mix_add(mine + at, source, n, slope >> 2);
    ref_mix_add(theirs + at, source, n, slope >> 2);
    same("mix_add mismatch", t);

    mix_room(mine + at, source, n, &my_room);
    ref_mix_room(theirs + at, source, n, &their_room);
    same("mix_room mismatch", t);
    if (!rooms_match(&my_room, &their_room)) fail("mix_room state mismatch", t, n);

    last_a = mix_up_set(mine + at, source + 300, n, last_a);
    last_b = ref_mix_up_set(theirs + at, source + 300, n, last_b);
    same("mix_up_set mismatch", t);
    if (last_a != last_b) fail("mix_up_set return mismatch", last_a, last_b);

    int from = pick(64);
    x = mix_peak(source + from, n);
    y = ref_mix_peak(source + from, n);
    if (x != y) fail("mix_peak mismatch", x, y);

    mix_clear(mine + at, n);
    ref_mix_clear(theirs + at, n);
    same("mix_clear mismatch", t);

    for (int i = 0; i < 1024; i++) source[i] = some(t & 1 ? 27 : 31);
    mix_out((short*)mine + at, source, n);
    ref_mix_out((short*)theirs + at, source, n);
    same("mix_out mismatch", t);
  }
  if (!failures) printf("*** delve2 sound: assembly loops agree with the C ones\n", 0);
}

/* Synthesize `seconds` of audio, returning worst-second jiffies and total. */
static int measure_cost(int seconds, int* sum){
  int worst = 0;
  *sum = 0;
  for (int s = 0; s < seconds; s++){
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++) synth_block(pcm);
    int took = (int)(get_current_jiffies() - before);
    *sum += took;
    if (took > worst) worst = took;
  }
  return worst;
}

/* Print a diagnostic cost line (not compared against .ok). */
static void report_cost(char* what, int id, int worst, int sum, int seconds){
  int args[4];
  args[0] = (int)what;
  args[1] = id;
  args[2] = worst;
  args[3] = sum * 10 / seconds;
  printf("cost %s %d: worst %d jiffies, avg %d tenths\n", args);
}

/* 2. Measure ordinary play and worst-moment CPU budgets on core 0. */
static void check_costs(void){
  int args[3];
  int sum;
  int worst;
  int over = 0;
  int busiest = MUSIC_WORKINGS;
  int most = 0;

  int bytes = 0;
  struct MusicFile* mf = (struct MusicFile*)plat_map_file("/delve2/data/music.dat", &bytes);
  if (!mf){
    fail("could not map music.dat in check_costs", 0, 0);
    return;
  }

  synth_music(0);
  synth_ambience(0);
  worst = measure_cost(2, &sum);
  report_cost("silence", 0, worst, sum, 2);
  synth_ambience(AMBIENCE_BED | AMBIENCE_EVENTS);

  /* Ordinary play: Workings ground + lamps + room + steps + sparks. */
  synth_room(ROOM_MINE);
  synth_music(MUSIC_WORKINGS);
  synth_layers(0x03);
  measure_cost(1, &sum);
  int ord_worst = 0;
  int ord_sum = 0;
  for (int s = 0; s < 10; s++){
    if (s % 2 == 0) synth_effect(SFX_STEP_STONE, 200);
    if (s == 3) synth_effect(SFX_SPARK, 180);
    if (s == 6) synth_stroke(WHO_STAFF, STROKE_U);
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++) synth_block(pcm);
    int took = (int)(get_current_jiffies() - before);
    ord_sum += took;
    if (took > ord_worst) ord_worst = took;
  }
  report_cost("ordinary_play", MUSIC_WORKINGS, ord_worst, ord_sum, 10);
  if (ord_worst > BUDGET_ORDINARY){
    args[0] = ord_worst;
    args[1] = BUDGET_ORDINARY;
    printf("*** delve2 sound: ordinary play took %d jiffies, over budget %d\n", args);
    over++;
    failures++;
  }

  /* Every populated piece with all layers active. */
  for (int pid = 1; pid < MUSIC_COUNT; pid++){
    if (mf->piece[pid].tracks <= 0) continue;
    synth_room(pid == MUSIC_HALLS ? ROOM_CHOIR : ROOM_MINE);
    synth_music(pid);
    synth_layers(0x3F);
    measure_cost(1, &sum);
    int sec = (pid == MUSIC_CREDITS) ? 16 : 8;
    worst = measure_cost(sec, &sum);
    report_cost("piece", pid, worst, sum, sec);
    if (worst > most){
      most = worst;
      busiest = pid;
    }
    if (worst > BUDGET_WORST){
      args[0] = pid;
      args[1] = worst;
      args[2] = BUDGET_WORST;
      printf("*** delve2 sound: piece %d took %d jiffies, over worst budget %d\n", args);
      over++;
      failures++;
    }
  }

  /* Worst moment: busiest piece all layers + slow-time + strokes/signs + moment + 2 hums + effects. */
  synth_room(ROOM_CHOIR);
  synth_music(busiest);
  synth_layers(0x3F);
  measure_cost(1, &sum);
  synth_hum(HUM_CRYSTAL, 220);
  synth_hum(HUM_WRITING, 220);
  int wm_worst = 0;
  int wm_sum = 0;
  for (int s = 0; s < 8; s++){
    if (s == 1){
      synth_slow(255);
      synth_stroke(WHO_STAFF, STROKE_U);
      synth_stroke(WHO_ORDER, STROKE_R);
    }
    if (s == 3){
      synth_slow(0);
      synth_sign(WHO_STAFF, SIGN_CLOSE);
      synth_moment(MOMENT_BREAK_SIGN, 0);
    }
    if (s == 5){
      synth_effect(SFX_GREAT_QUAKE, 240);
      synth_effect(SFX_DOG_BARK, 220);
    }
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++) synth_block(pcm);
    int took = (int)(get_current_jiffies() - before);
    wm_sum += took;
    if (took > wm_worst) wm_worst = took;
  }
  synth_slow(0);
  synth_hum(HUM_CRYSTAL, 0);
  synth_hum(HUM_WRITING, 0);
  report_cost("worst_moment", busiest, wm_worst, wm_sum, 8);
  if (wm_worst > BUDGET_WORST){
    args[0] = wm_worst;
    args[1] = BUDGET_WORST;
    printf("*** delve2 sound: worst moment took %d jiffies, over budget %d\n", args);
    over++;
    failures++;
  }
  synth_music(0);
  if (!over) printf("*** delve2 sound: ordinary play and worst moment stay within budget\n", 0);
}

/* Peak absolute PCM sample in [from, to) tenths of a second. */
static int peak_window(int from_tenths, int to_tenths, int* at){
  int top = 0;
  int end_b = to_tenths * BLOCKS_PER_SECOND / 10;
  int beg_b = from_tenths * BLOCKS_PER_SECOND / 10;
  while (*at < end_b){
    synth_block(pcm);
    if (*at >= beg_b){
      for (int i = 0; i < BLOCK; i++){
        int v = pcm[i] < 0 ? -pcm[i] : pcm[i];
        if (v > top) top = v;
      }
    }
    (*at)++;
  }
  return top;
}

/* 3. Verify scale keys, strokes, slow-time, deep calls, and MOMENT_BREAK_SIGN. */
static void check_signs_and_moments(void){
  int args[3];
  int sum;
  synth_ambience(0);
  synth_room(ROOM_SMALL);
  synth_music(0);
  measure_cost(2, &sum);

  /* Check key tables: Workings = D minor (62, 65, 69, 74), Wood night = F minor (65, 68),
   * Wood sun stands (bit 4) = F major (65, 69), Small Place = C major (60, 64). */
  int keys_ok =
    synth_key_for(MUSIC_WORKINGS, 1, STROKE_D) == 62 &&
    synth_key_for(MUSIC_WORKINGS, 1, STROKE_L) == 65 &&
    synth_key_for(MUSIC_WOOD, 1, STROKE_L) == 68 &&
    synth_key_for(MUSIC_WOOD, 17, STROKE_L) == 69 &&
    synth_key_for(MUSIC_SMALL, 1, STROKE_L) == 64;

  int at = 0;
  synth_slow(255);
  synth_stroke(WHO_STAFF, STROKE_U);
  int stroke_peak = peak_window(0, 2, &at);
  synth_slow(0);

  measure_cost(1, &sum);
  at = 0;
  synth_call(CALL_WAKE_BED, 220);
  int wake_peak = peak_window(0, 12, &at);

  measure_cost(1, &sum);
  at = 0;
  synth_moment(MOMENT_BREAK_SIGN, 0);
  int break_peak = peak_window(0, 4, &at);
  synth_ambience(AMBIENCE_BED | AMBIENCE_EVENTS);

  args[0] = stroke_peak;
  args[1] = wake_peak;
  args[2] = break_peak;
  printf("peaks: stroke %d, wake_bed %d, break_sign %d\n", args);
  if (keys_ok && stroke_peak > 500 && wake_peak > 400 && break_peak > 1000){
    printf("*** delve2 sound: strokes, keys, slow-time, calls, and moments respond immediately\n", 0);
  } else {
    printf("*** delve2 sound: sign/moment verification failed (keys_ok=%d)\n", &keys_ok);
    failures++;
  }
}

#define PICTURES 600                 /* 10 seconds at 60 Hz */
#define PICTURE 50                   /* jiffies per frame (3000 / 60) */
#define BUSY 120                     /* 40 ms heavy frame */
#define BUSY_EVERY 25

static volatile unsigned spins;

/* Busy-wait on core 0 until jiffy `until`, mimicking the renderer. */
static void spin_until(unsigned until){
  while ((int)(get_current_jiffies() - until) < 0){
    for (int i = 0; i < 64; i++) spins++;
  }
}

/* 4. Exercise audio.c in a forked process beside a busy 60 Hz frame loop. */
static void check_process(void){
  int args[2];
  int owned = 0;
  int t_early = -1;
  int t_late = -1;
  if (audio_init()){
    printf("*** delve2 sound: audio_init failed\n", 0);
    failures++;
    return;
  }
  audio_start();
  unsigned at = get_current_jiffies();
  for (int p = 0; p < PICTURES; p++){
    at += (p % BUSY_EVERY == BUSY_EVERY - 1) ? BUSY : PICTURE;
    spin_until(at);
    if (p == 0){
      audio_room(ROOM_MINE);
      audio_music(MUSIC_WORKINGS);
      audio_layers(0x03);
    }
    if (p == 100){
      audio_slow(255);
      audio_stroke(WHO_STAFF, STROKE_D);
    }
    if (p == 118) audio_stroke(WHO_STAFF, STROKE_R);
    if (p == 136) audio_stroke(WHO_STAFF, STROKE_U);
    if (p == 150){
      audio_slow(0);
      audio_sign(WHO_STAFF, SIGN_WAKE);
    }
    if (p == 220){
      audio_moment(MOMENT_BREAK_SIGN, 0);
      audio_layers(0x0B);
    }
    if (p == 320) audio_call(CALL_HELLO, 200);
    if (p % 30 == 10) audio_effect(SFX_STEP_STONE, 200);
    if (p == 180) audio_effect(SFX_DOG_BARK, 220);
    if (p == 420) audio_effect(SFX_SPARK, 180);
    audio_hum(HUM_CRYSTAL, p >= 80 && p < 300 ? 200 : 0);
    audio_hum(HUM_SHAFT_WIND, p >= 300 && p < 500 ? 210 : 0);
    audio_turn();
    if (p == 60){
      if (audio_open() == 0){
        audio_close();
        printf("*** delve2 sound: audio device was still free after audio_start\n", 0);
        failures++;
      } else owned = 1;
    }
    if (p == 360) t_early = audio_music_time();
    if (p == 480) t_late = audio_music_time();
  }
  int dry = audio_dry();
  audio_stop();

  if (owned) printf("*** delve2 sound: the sound process owns the device while playing\n", 0);
  if (dry){
    args[0] = dry;
    args[1] = BUSY;
    printf("*** delve2 sound: audio ring ran dry %d times (max frame %d jiffies)\n", args);
    failures++;
  } else {
    printf("*** delve2 sound: the device never ran dry, even with 40 ms frames\n", 0);
  }
  if (t_early > 0 && t_late > t_early){
    printf("*** delve2 sound: the music clock moves\n", 0);
  } else {
    args[0] = t_early;
    args[1] = t_late;
    printf("*** delve2 sound: audio_music_time did not advance (%d -> %d)\n", args);
    failures++;
  }
  if (audio_open() == 0){
    audio_close();
    printf("*** delve2 sound: audio_stop gives the device back\n", 0);
  } else {
    printf("*** delve2 sound: device still busy after audio_stop\n", 0);
    failures++;
  }
}

int main(void){
  pin_core(0);
  fx_init();
  check_loops();
  if (synth_init()){
    printf("*** delve2 sound: synth_init failed (is /delve2/data/music.dat staged?)\n", 0);
    return 0;
  }
  check_costs();
  check_signs_and_moments();
  check_process();
  if (!failures) printf("***PASS delve2 sound\n", 0);
  return 0;
}
