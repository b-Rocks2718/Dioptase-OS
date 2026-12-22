/*
 * CLEAVE's own parts, checked on the machine they were written for.
 *
 * 1. Its inner loops exist twice: in assembly (span.s, mix.s) and in C
 *    (tools/host/*_ref.c), which the development machine runs. Both are
 *    called with the same random arguments, and must leave the same bytes
 *    behind, also just outside the part they are to write. walk.s, which
 *    draws a row from the list of what can be seen, has its turn in 3.
 * 2. Every chamber is played from its recorded solution. The game is integer
 *    arithmetic with no input but the recording, so it must reach the exit
 *    here as it did on the development machine; a chamber that is not solved
 *    means that the two compute something differently.
 * 3. On the way through some of them, pictures are drawn both by the
 *    renderer as it ships and by its C twin, and compared pixel by pixel.
 *    This covers what walk.s does, whose arguments are not easily made up.
 * 4. A player who does things at random (tools/restless.c) is let loose in
 *    every chamber, and may not get anywhere that nobody can be, such as into
 *    a wall. All that it does and causes is summed up. build/host/roam does the
 *    same on the development machine, so another sum than there means that the
 *    two compute something differently that no solution comes across.
 * 5. Everything that is said has a recording, unpacks to the end of it and
 *    not beyond, and takes as long as its subtitle is shown. The two come from
 *    different files that are generated together, and one that was left behind
 *    would make IDLE speak other words than are on the screen.
 *
 * It runs as init, and 1, 4 and the part of 2 that draws nothing in children of
 * it at the same time, one on each core, because this is a lot of arithmetic.
 * Each has private data and its own room for a chamber; no other memory is
 * written by more than one of them, and the parent waits for a child before it
 * looks at what that has found. No screen, sound or mouse is used.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/cleave/fx.h"
#include "../../../root/cleave/plat.h"
#include "../../../root/cleave/level.h"
#include "../../../root/cleave/surf.h"
#include "../../../root/cleave/render.h"
#include "../../../root/cleave/raster.h"
#include "../../../root/cleave/models.h"
#include "../../../root/cleave/world.h"
#include "../../../root/cleave/things.h"
#include "../../../root/cleave/tool.h"
#include "../../../root/cleave/hud.h"
#include "../../../root/cleave/mix.h"
#include "../../../root/cleave/voice.h"
#include "../../../root/cleave/score.h"
#include "../../../root/cleave/story.h"
#include "../../../root/cleave/tools/restless.h"

void ref_span_fill(unsigned short* dst, int n, int color);
void ref_span_add(unsigned short* dst, int n, int color);
void ref_span_add_row(unsigned short* dst, int n, unsigned short* src);
void ref_span_dark(unsigned short* dst, int n);
void ref_span_dim(unsigned short* dst, int n);
void ref_span_glaze(unsigned short* dst, int n, int phase);
void ref_span_copy(unsigned short* dst, unsigned short* src, int n);
void ref_copy_rows(void* to, void* from, int blocks);
void ref_list_add(unsigned short** at, int n, int entry, unsigned short* full);
void ref_span_mix(unsigned* out, unsigned* a, unsigned* b, int wa, int wb, int n);
void ref_span_lit(unsigned short* dst, unsigned* src, unsigned* light, int runs);
void ref_span_half(unsigned short* dst, unsigned short* row0, unsigned short* row1, int n, int odd);
void ref_span_column(unsigned short* dst, unsigned short* src, int n);
void ref_raster_rows(struct Frame* f, unsigned short* picture, int y0, int y1);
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
void ref_mix_out(short* pcm, int* in, int n);

#define CASES 400                    /* calls of each loop */
#define WORDS 512                    /* room each one gets */

static unsigned seed = 20261221;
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
  if (failures++ < 12) printf("*** cleave: %s (%d, %d)\n", args);
}

/* Two copies of the memory a loop works on: one for each version. */
static int mine[WORDS];
static int theirs[WORDS];
static int source[4096];

static void fill_both(int mask){
  for (int i = 0; i < WORDS; i++) mine[i] = theirs[i] = (int)fx_rand(&seed) & mask;
}

static void same(char* what, int test){
  for (int i = 0; i < WORDS; i++){
    if (mine[i] == theirs[i]) continue;
    fail(what, test, i);
    return;
  }
}

#define COLORS 0x0FFF0FFF            /* two pixels with nothing in the unused bits */

static void check_spans(void){
  unsigned short* a = (unsigned short*)mine;
  unsigned short* b = (unsigned short*)theirs;
  unsigned short* s = (unsigned short*)source;
  for (int t = 0; t < CASES; t++){
    int at = 8 + pick(9);
    int n = pick(300) + 1;
    int from = pick(9);
    int c = pick(4096);
    for (int i = 0; i < 1024; i++) source[i] = (int)fx_rand(&seed) & COLORS;

    fill_both(COLORS);
    span_fill(a + at, n, c);
    ref_span_fill(b + at, n, c);
    same("span_fill differs", t);
    span_add(a + at, n, c);
    ref_span_add(b + at, n, c);
    same("span_add differs", t);
    span_add_row(a + at, n, s + from);
    ref_span_add_row(b + at, n, s + from);
    same("span_add_row differs", t);
    span_dark(a + at, n);
    ref_span_dark(b + at, n);
    same("span_dark differs", t);
    fill_both(COLORS);
    span_dim(a + (at & ~1), n + 1 & ~1);
    ref_span_dim(b + (at & ~1), n + 1 & ~1);
    same("span_dim differs", t);
    int phase = pick(64);
    span_glaze(a + at, n, phase);
    ref_span_glaze(b + at, n, phase);
    same("span_glaze differs", t);
    span_copy(a + at, s + from, n);
    ref_span_copy(b + at, s + from, n);
    same("span_copy differs", t);
    copy_rows(mine + at, source + from, n / 20 + 1);
    ref_copy_rows(theirs + at, source + from, n / 20 + 1);
    same("copy_rows differs", t);

    /* Lists of up to four entries, of which some have only room for three. */
    unsigned short* next[40];
    unsigned short* ref_next[40];
    int rows = pick(40) + 1;
    for (int i = 0; i < rows; i++){
      int used = pick(4);
      next[i] = a + i + used * SCR_H;
      ref_next[i] = b + i + used * SCR_H;
    }
    list_add(next, rows, c, a + 3 * SCR_H + 20);
    ref_list_add(ref_next, rows, c, b + 3 * SCR_H + 20);
    same("list_add differs", t);
    for (int i = 0; i < rows; i++) if ((int)next[i] - (int)a != (int)ref_next[i] - (int)b) fail("list_add leaves another place", t, i);

    /* Painting the walls. */
    int runs = pick(20) + 1;
    unsigned light[64];
    for (int i = 0; i < 1024; i += 2){
      source[i] = pick(241) << 16 | pick(241);
      source[i+1] = pick(256) << 20 | pick(241);
    }
    for (int i = 0; i < 64; i += 2){
      light[i] = pick(200) << 24 | pick(200) << 8;
      light[i+1] = pick(200) << 24;
    }
    span_lit(a + at, (unsigned*)source, light, runs);
    ref_span_lit(b + at, (unsigned*)source, light, runs);
    same("span_lit differs", t);
    int w = pick(257);
    span_mix((unsigned*)mine + at, (unsigned*)source, (unsigned*)source + 300, w, 256 - w, runs * 2);
    ref_span_mix((unsigned*)theirs + at, (unsigned*)source, (unsigned*)source + 300, w, 256 - w, runs * 2);
    same("span_mix differs", t);
    for (int i = 0; i < 4096; i++) source[i] = source[i] & COLORS;
    int even = runs * 4;
    span_half(a + at, s, s + 600, even, t & 1);
    ref_span_half(b + at, s, s + 600, even, t & 1);
    same("span_half differs", t);
    span_column(a + at, s + from, (runs + 3 & ~3));
    ref_span_column(b + at, s + from, (runs + 3 & ~3));
    same("span_column differs", t);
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

static void check_mixes(void){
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
  my_room.gain = their_room.gain = 27000;
  my_room.damp = their_room.damp = 19000;
  for (int k = 0; k < 4; k++) my_room.delay[k] = their_room.delay[k] = 701 + 300 * k;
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
    /* Loud ones too, which have to be cut off. */
    for (int i = 0; i < 1024; i++) source[i] = some(t & 1 ? 27 : 31);
    mix_out((short*)mine + at, source, n);
    ref_mix_out((short*)theirs + at, source, n);
    same("mix_out differs", t);
  }
}

static struct Frame* frame;
static unsigned short* shipped;      /* the picture as the game draws it */
static unsigned short* reference;
static int pictures;

/* Draw what the player sees both ways. */
static void compare(int chamber){
  int pos[3];
  int yaw;
  int pitch;
  int roll;
  struct Eye eye;
  world_camera(pos, &yaw, &pitch, &roll);
  scene_eye(&eye, pos[0], pos[1], pos[2], yaw, pitch, roll);
  scene_build(frame, &eye);
  things_draw(frame, 1);
  tool_show(frame, 1);
  frame->nshades = 1;
  frame->shade[0][0] = 40;
  frame->shade[0][1] = 100;
  frame->shade[0][2] = 280;
  frame->shade[0][3] = 140;
  frame->shade[0][4] = 1;
  surf_signals(w.signal, 1000);
  raster_rows(frame, shipped, 0, SCR_H);
  ref_raster_rows(frame, reference, 0, SCR_H);
  pictures++;
  for (int i = 0; i < SCR_W * SCR_H; i++){
    if (shipped[i] == reference[i]) continue;
    fail("a picture differs: chamber, pixel", chamber, i);
    return;
  }
}

/* "/cleave/data/cNN" and an ending. */
static void path_of(char* out, int n, char* ending){
  hud_put(hud_put_int(hud_put(out, "/cleave/data/c"), n, 2), ending);
}

static int load(int n){
  char path[32];
  path_of(path, n, ".lvl");
  if (!level_load(path)) return 0;
  fail("cannot load a chamber", n, 0);
  return -1;
}

/* Play chamber n from its recording, with a picture every `every` ticks. */
static void replay(int n, int every){
  char path[32];
  int bytes = 0;
  if (load(n)) return;
  path_of(path, n, ".dem");
  int* tape = (int*)plat_map_file(path, &bytes);
  if (!tape || bytes != 4 + tape[0] * 8){
    fail("a recording has the wrong size: chamber, bytes", n, bytes);
    return;
  }
  if (every){
    int before;
    int jobs = surf_begin(&before);
    for (int i = 0; i < jobs; i++) surf_job(i);
  }
  world_reset();
  things_reset();
  tool_reset();
  int pairs = tape[0];
  tape++;
  while (pairs-- > 0){
    struct Input in;
    in.buttons = tape[0] & 65535;
    in.turn = tape[1] << 16 >> 16;
    in.look = tape[1] >> 16;
    for (int left = tape[0] >> 16; left > 0; left--){
      world_tick(&in);
      things_tick();
      tool_tick();
      if (every && w.time % every == 0) compare(n);
    }
    tape += 2;
  }
  if (!w.done) fail("the recorded solution does not solve chamber", n, w.time);
}

/* The chambers in which pictures are compared: the first with the tool in hand,
 * one with beams, and the last with its endless corridor. */
static int drawn(int n){ return n == 2 || n == 7 || n == 12; }

static void check_solutions(void){
  for (int n = 0; n < 13; n++) if (!drawn(n)) replay(n, 0);
}

static unsigned* roamed;             /* the sum of all random play, shared */

/* 1000 ticks of random play in each chamber. */
static void check_roaming(void){
  unsigned sum = 0;
  for (int n = 0; n < 13; n++){
    if (load(n)) return;
    restless_start(1, n < 2 ? 0 : 3);
    for (int t = 1; t <= 1000; t++){
      char* what = restless_tick();
      if (what) fail(what, n, t);
    }
    sum = sum * 31 + restless_sum;
  }
  *roamed = sum;
}

/* Bytes that the packed frame at this place takes; voice.c has the format. */
static int packed_bytes(unsigned char* at){
  int mask = at[0];
  int n = 1;
  if (mask & 128){
    mask = (mask & 127) | at[1] << 7 | at[2] << 15;
    n = 3;
  }
  for (; mask; mask >>= 1) n += mask & 1;
  return n;
}

static void check_lines(void){
  int bytes = 0;
  struct VoiceFile* file = (struct VoiceFile*)plat_map_file("/cleave/data/voice.dat", &bytes);
  if (!file || file->magic != VOICE_MAGIC || file->count <= script_count){
    fail("voice.dat is missing or too short: bytes, lines", bytes, script_count);
    return;
  }
  for (int i = 0; i < file->count; i++){
    struct Recording* r = &file->recording[i];
    int at = r->at;
    for (int k = 0; k < r->frames; k++) at += packed_bytes((unsigned char*)file + at);
    if (at != (i + 1 < file->count ? file->recording[i+1].at : bytes)) fail("a recording does not end where the next begins", i, at);
    /* 125 frames and 60 ticks to the second. */
    if (i < script_count && script_lines[i].ticks != r->frames * 60 / 125) fail("a line and its recording differ in length", i, r->frames);
  }
}

static void check_loops(void){
  check_spans();
  check_mixes();
}

/* Run a check in a child, which ends with the number of its failures. */
static int begin(void (*check)(void)){
  int child = fork();
  if (child == 0){
    check();
    exit(failures);
  }
  if (child < 0) fail("cannot fork a check", child, 0);
  return child;
}

/* The verdict on one check, once its child has ended. */
static void verdict(int child, char* good, char* bad){
  int found = wait_child(child);
  failures += found;
  if (found) puts(bad);
  else {
    int args[1];
    args[0] = (int)*roamed;
    printf(good, args);
  }
}

int main(void){
  int loops = begin(check_loops);
  int walls = level_init() ? -1 : surf_init();
  int things = models_init();
  int tools = tool_init();
  roamed = (unsigned*)plat_shared_alloc(4);
  frame = (struct Frame*)plat_shared_alloc(sizeof(struct Frame));
  shipped = (unsigned short*)plat_shared_alloc(SCR_W * SCR_H * 2);
  reference = (unsigned short*)plat_shared_alloc(SCR_W * SCR_H * 2);
  if (walls < 0 || things < 0 || tools < 0 || !reference){
    puts("***FAIL cleave: a file is missing from /cleave/data, or memory\n");
    return 1;
  }
  /* Whoever forks next takes this room for chambers along, and the next takes
   * another. */
  int solutions = begin(check_solutions);
  int more = level_init();
  int roaming = begin(check_roaming);
  if (more || level_init()){
    puts("***FAIL cleave: no memory for three chambers\n");
    return 1;
  }
  for (int i = 0; i < walls; i++) surf_prepare(i);
  for (int i = 0; i < things; i++) models_prepare(i);
  for (int i = 0; i < tools; i++) tool_prepare(i);
  int own = failures;
  for (int n = 0; n < 13; n++) if (drawn(n)) replay(n, 149);
  own = failures - own;
  verdict(loops, "*** cleave: assembly loops agree with the C ones\n", "***FAIL cleave: loops\n");
  verdict(solutions, "", "***FAIL cleave: chambers\n");
  if (own) puts("***FAIL cleave: chambers and pictures\n");
  else {
    int args[1];
    args[0] = pictures > 20;
    printf("*** cleave: 13 chambers solved from their recordings, pictures agree: %d\n", args);
  }
  verdict(roaming, "*** cleave: random play does no harm, sum %X\n", "***FAIL cleave: random play\n");
  own = failures;
  check_lines();
  puts(failures > own ? "***FAIL cleave: lines\n" : "*** cleave: every line has its recording\n");
  plat_shared_forget();
  puts(failures ? "***FAIL cleave guest\n" : "***PASS cleave guest\n");
  return failures != 0;
}
