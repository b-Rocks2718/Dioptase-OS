/*
 * OVERDRIVE 2 sound engine verification on the emulated Dioptase machine.
 *
 * Verifies four properties end-to-end on core 0:
 * 1. Bit-identity of every assembly DSP routine in mix.s against its C twin in
 *    mix.c (compiled under ref_* names via refs.c) across randomized buffers,
 *    checking surrounding guard words to catch any out-of-bounds writes.
 * 2. Core-0 processor budget in jiffies (3,000 jiffies = 1 s; brief ceiling is
 *    one third of a core = 1,000 jiffies/s): ordinary night cruise and the
 *    worst simultaneous moment (overdrive engine + 4 Doppler vehicles + drift +
 *    scrape + tunnel + busiest music + Lou speaking + hums + effects) both stay
 *    within budget.
 * 3. Immediate acoustic response of the engine, analogue station search, Lou's
 *    voice and pacenotes, and key driving effects (shunt, hit, lamp, bell,
 *    blinker).
 * 4. Forked user-mode sound process (audio.c) alongside a simulated 60 Hz frame
 *    loop with periodic 40 ms heavy frames: verifies device ownership, zero
 *    buffer underruns (audio_dry == 0), advancing audio_music_time(), and clean
 *    device release on audio_stop().
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/crt/unistd.h"
#include "../../../root/overdrive2/fx.h"
#include "../../../root/overdrive2/plat.h"
#include "../../../root/overdrive2/mix.h"
#include "../../../root/overdrive2/audio.h"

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
#define BUDGET_WORST 700             /* <= 23% of one core (brief ceiling 1000 = 1/3) */
#define BUDGET_ORDINARY 450          /* <= 15% of one core in ordinary cruise */

static unsigned seed = 20261227;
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
  if (failures++ < 12) printf("*** overdrive2 sound: %s (%d, %d)\n", args);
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

/* 1. Compare every assembly loop in mix.s against its C reference in mix.c. */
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
  my_room.gain = their_room.gain = 27800;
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
    same("mix_pole mismatch between mix.s and mix.c", t);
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
  if (!failures) printf("*** overdrive2 sound: assembly loops agree with the C ones\n", 0);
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

/* Clear continuous vehicle/hum state between scenarios. */
static void quiet_world(void){
  synth_engine(0, 0, 0, 0);
  synth_road(0, -1);
  synth_surface(SURF_ASPHALT, 0, 0, 0);
  for (int i = 0; i < OTHER_COUNT; i++) synth_other(i, VEH_NONE, 0, 255, 0, 0);
  for (int i = 0; i < HUM_COUNT; i++) synth_hum(i, 0);
  synth_radio(255, 0, 0);
  synth_say_stop();
  synth_music(MUSIC_NONE);
}

/* 2. Measure ordinary cruise, all 21 pieces, and worst-moment CPU on core 0. */
static void check_costs(void){
  int args[3];
  int sum;
  int worst;
  int over = 0;
  int busiest = MUSIC_COAST;
  int most = 0;

  int bytes = 0;
  struct MusicFile* mf = (struct MusicFile*)plat_map_file("/overdrive2/data/music.dat", &bytes);
  if (!mf){
    fail("could not map music.dat in check_costs", 0, 0);
    return;
  }

  quiet_world();
  synth_room(ROOM_OPEN);
  worst = measure_cost(2, &sum);
  report_cost("silence", 0, worst, sum, 2);

  /* Ordinary night cruise: 60 m/s gear 4, Coast waltz 4 layers, lamps, sea room. */
  synth_room(ROOM_SEA);
  synth_engine(6000, 4, 170, ENG_RUNNING);
  synth_road(6000, 0);
  synth_surface(SURF_ASPHALT, 0, 0, 0);
  synth_music(MUSIC_COAST);
  synth_layers(LAYER_STAND | LAYER_ROLL | LAYER_CRUISE | LAYER_FAST);
  measure_cost(1, &sum);
  int ord_worst = 0;
  int ord_sum = 0;
  for (int s = 0; s < 8; s++){
    synth_road(6000, (s * 1024) & 4095);
    if (s % 2 == 0) synth_pass(PASS_LAMP, 6000, 60);
    if (s == 3) synth_blinker(1, 0);
    if (s == 5) synth_effect(SFX_EXHAUST_POP, 180);
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++) synth_block(pcm);
    int took = (int)(get_current_jiffies() - before);
    ord_sum += took;
    if (took > ord_worst) ord_worst = took;
  }
  report_cost("ordinary_cruise", MUSIC_COAST, ord_worst, ord_sum, 8);
  if (ord_worst > BUDGET_ORDINARY){
    args[0] = ord_worst;
    args[1] = BUDGET_ORDINARY;
    printf("*** overdrive2 sound: ordinary cruise took %d jiffies, over budget %d\n", args);
    over++;
    failures++;
  }

  /* Every populated piece with all layers active alongside cruising engine. */
  for (int pid = 1; pid < MUSIC_COUNT; pid++){
    if (mf->piece[pid].tracks <= 0) continue;
    synth_room(pid == MUSIC_UNDERPASS ? ROOM_TUNNEL : ROOM_SEA);
    synth_music(pid);
    synth_layers(0x1F);
    measure_cost(1, &sum);
    worst = measure_cost(4, &sum);
    report_cost("piece", pid, worst, sum, 4);
    if (worst > most){
      most = worst;
      busiest = pid;
    }
    if (worst > BUDGET_WORST){
      args[0] = pid;
      args[1] = worst;
      args[2] = BUDGET_WORST;
      printf("*** overdrive2 sound: piece %d took %d jiffies, over worst budget %d\n", args);
      over++;
      failures++;
    }
  }

  /* Worst moment: overdrive + 4 Doppler vehicles + drift + rail scrape + tunnel
   * + busiest piece all layers + Lou speaking + 2 hums + effects. */
  synth_room(ROOM_TUNNEL);
  synth_engine(8600, 5, 255, ENG_RUNNING | ENG_OVERDRIVE | ENG_DRIFT);
  synth_road(8600, 2048);
  synth_surface(SURF_CONCRETE, 220, 3, 200 | SCRAPE_RAIL);
  synth_other(0, VEH_CABRIO, 8400, 12, 400, -40);
  synth_other(1, VEH_PATROL, 8200, 22, -300, 60);
  synth_other(2, VEH_HAUL, 5000, 35, 3600, -90);
  synth_other(3, VEH_MOTO, 9000, 18, 800, 80);
  synth_radio(190, 160, 0);
  synth_music(busiest);
  synth_layers(0x1F);
  synth_hum(HUM_RAIN, 220);
  synth_hum(HUM_SIREN, 210);
  measure_cost(1, &sum);

  int wm_worst = 0;
  int wm_sum = 0;
  for (int s = 0; s < 6; s++){
    if (s == 1){
      synth_say(WHO_LOU, "hairpin right, do not cut.", MOOD_WARN);
      synth_effect(SFX_SHUNT, 240);
    }
    if (s == 3){
      synth_effect(SFX_HIT, 250);
      synth_effect(SFX_HORN_HAUL, 220);
      synth_pass(PASS_TRUCK, 9000, -80);
    }
    if (s == 5){
      synth_pace(PACE_LEFT, 2, PACE_TIGHTENS | PACE_DONT_CUT);
      synth_effect(SFX_THUNDER, 230);
    }
    unsigned before = get_current_jiffies();
    for (int i = 0; i < BLOCKS_PER_SECOND; i++) synth_block(pcm);
    int took = (int)(get_current_jiffies() - before);
    wm_sum += took;
    if (took > wm_worst) wm_worst = took;
  }
  quiet_world();
  report_cost("worst_moment", busiest, wm_worst, wm_sum, 6);
  if (wm_worst > BUDGET_WORST){
    args[0] = wm_worst;
    args[1] = BUDGET_WORST;
    printf("*** overdrive2 sound: worst moment took %d jiffies, over budget %d\n", args);
    over++;
    failures++;
  }
  if (!over) printf("*** overdrive2 sound: ordinary cruise and worst moment stay within budget\n", 0);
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

/* 3. Verify immediate response of engine, tuning, Lou's voice, pacenotes, and SFX. */
static void check_response(void){
  int args[5];
  int sum;
  quiet_world();
  synth_room(ROOM_OPEN);
  measure_cost(1, &sum);

  int at = 0;
  synth_engine(4500, 3, 210, ENG_RUNNING);
  int eng_peak = peak_window(0, 3, &at);
  synth_engine(0, 0, 0, 0);
  measure_cost(1, &sum);

  at = 0;
  synth_tune(MUSIC_COAST);
  int tune_peak = peak_window(0, 3, &at);
  synth_music(MUSIC_NONE);
  measure_cost(1, &sum);

  at = 0;
  synth_say(WHO_LOU, "coast road is clear.", MOOD_CALM);
  int busy_start = synth_say_busy();
  int say_peak = peak_window(0, 6, &at);
  measure_cost(3, &sum);
  int busy_end = synth_say_busy();

  at = 0;
  synth_pace(PACE_LEFT, 2, PACE_TIGHTENS);
  int pace_peak = peak_window(0, 5, &at);
  measure_cost(2, &sum);

  at = 0;
  synth_effect(SFX_SHUNT, 240);
  int sfx_peak = peak_window(0, 2, &at);

  args[0] = eng_peak;
  args[1] = tune_peak;
  args[2] = say_peak;
  args[3] = pace_peak;
  args[4] = sfx_peak;
  printf("peaks: engine %d, tune %d, say %d, pace %d, shunt %d\n", args);
  if (eng_peak > 400 && tune_peak > 300 && say_peak > 400 && pace_peak > 400 &&
      sfx_peak > 800 && busy_start && !busy_end){
    printf("*** overdrive2 sound: engine, radio, voices, pacenotes, and effects respond immediately\n", 0);
  } else {
    args[0] = busy_start;
    args[1] = busy_end;
    printf("*** overdrive2 sound: response check failed (busy %d -> %d)\n", args);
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
    printf("*** overdrive2 sound: audio_init failed\n", 0);
    failures++;
    return;
  }
  audio_start();
  unsigned at = get_current_jiffies();
  for (int p = 0; p < PICTURES; p++){
    at += (p % BUSY_EVERY == BUSY_EVERY - 1) ? BUSY : PICTURE;
    spin_until(at);
    int spd = 2500 + p * 8;
    int gear = spd < 3500 ? 2 : (spd < 5500 ? 3 : 4);
    audio_engine(spd, gear, 185, ENG_RUNNING);
    audio_road(spd, (p * 136) & 4095);
    audio_surface(SURF_ASPHALT, p > 200 && p < 280 ? 150 : 0, p > 240 && p < 280 ? 2 : 0, 0);
    audio_other(0, VEH_CABRIO, 6200, 18 + (p % 40), 200, -30);
    if (p == 0){
      audio_room(ROOM_SEA);
      audio_music(MUSIC_COAST);
      audio_layers(LAYER_STAND | LAYER_ROLL | LAYER_CRUISE | LAYER_FAST);
    }
    if (p == 120) audio_say(WHO_LOU, "coast lamps on the beat.", MOOD_CALM);
    if (p == 220) audio_effect(SFX_SHUNT, 220);
    if (p == 290) audio_tune(MUSIC_CORNICHE);
    if (p == 350) audio_pace(PACE_RIGHT, 3, PACE_TIGHTENS);
    if (p == 420) audio_effect(SFX_STATION_BELL, 220);
    if (p % 30 == 10) audio_pass(PASS_LAMP, spd, 64);
    if (p == 180) audio_blinker(-1, 0);
    if (p == 450) audio_blinker(1, 1);
    audio_hum(HUM_RAIN, p >= 300 && p < 480 ? 180 : 0);
    audio_turn();
    if (p == 60){
      if (audio_open() == 0){
        audio_close();
        printf("*** overdrive2 sound: audio device was still free after audio_start\n", 0);
        failures++;
      } else owned = 1;
    }
    if (p == 360) t_early = audio_music_time();
    if (p == 480) t_late = audio_music_time();
  }
  int dry = audio_dry();
  audio_stop();

  if (owned) printf("*** overdrive2 sound: the sound process owns the device while playing\n", 0);
  if (dry){
    args[0] = dry;
    args[1] = BUSY;
    printf("*** overdrive2 sound: audio ring ran dry %d times (max frame %d jiffies)\n", args);
    failures++;
  } else {
    printf("*** overdrive2 sound: the device never ran dry, even with 40 ms frames\n", 0);
  }
  if (t_early > 0 && t_late > t_early){
    printf("*** overdrive2 sound: the music clock moves\n", 0);
  } else {
    args[0] = t_early;
    args[1] = t_late;
    printf("*** overdrive2 sound: audio_music_time did not advance (%d -> %d)\n", args);
    failures++;
  }
  if (audio_open() == 0){
    audio_close();
    printf("*** overdrive2 sound: audio_stop gives the device back\n", 0);
  } else {
    printf("*** overdrive2 sound: device still busy after audio_stop\n", 0);
    failures++;
  }
}

int main(void){
  pin_core(0);
  fx_init();
  check_loops();
  if (synth_init()){
    printf("*** overdrive2 sound: synth_init failed (is /overdrive2/data/music.dat staged?)\n", 0);
    return 0;
  }
  check_costs();
  check_response();
  check_process();
  if (!failures) printf("***PASS overdrive2 sound\n", 0);
  return 0;
}
