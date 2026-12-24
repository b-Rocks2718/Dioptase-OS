/*
 * FIREDAMP's own parts, checked on the machine they were written for.
 *
 * 1. Its inner loops exist twice: in assembly (loops.s) and in C
 *    (tools/host/loops_host.c), which the development machine runs. Both are
 *    called with the same random arguments, and must leave the same memory
 *    behind, also just outside the part they are to write.
 * 2. The first stratum is built from its map by the main process and its three
 *    workers, some of its matter moves, and four of its places are lit and
 *    painted. The numbers printed on the way depend on every cell and every
 *    pixel. They have to be the ones that the development machine gets, where
 *    another compiler, one process and the loops in C do the same
 *    (root/firedamp/tools/host/worlds.c, which is compiled for both). A new
 *    map or a new picture changes them: root/firedamp/tools/check.py worlds
 *    says whether the .ok file still has them, and with -write puts them there.
 *    Built with -DWORLDS_TO=7 this does it for all strata.
 *
 * It runs as init. The screen is mapped, but nothing is shown: without a display
 * the refreshes that crew.c waits for do not come. No sound or mouse is used.
 */
#include "../../../root/crt/print.h"
#include "../../../root/crt/sys.h"
#include "../../../root/firedamp/loops.h"
#include "../../../root/firedamp/plat.h"
#include "../../../root/firedamp/crew.h"
#include "../../../root/firedamp/game.h"
#include "../../../root/firedamp/tools/host/worlds.h"

#ifndef WORLDS_TO
#define WORLDS_TO 1
#endif

void ref_copy_picture(unsigned short* screen, unsigned short* src, int rows);
void ref_clear_words(void* dst, int n);
void ref_copy_words(void* dst, void* src, int n);
void ref_land_paint(unsigned short* out, unsigned char* pixels, unsigned short* colours);
void ref_shade_run(struct ShadeRow* row);
int ref_light_beam_right(struct Beam* b);
int ref_light_beam_left(struct Beam* b);
void ref_light_spread_right(struct Glim* glim, unsigned* block, int n);
void ref_light_spread_left(struct Glim* glim, unsigned* block, int n);
void ref_light_develop(struct Glim* glim, unsigned* block, unsigned* open, unsigned* tone, unsigned short* bright, int n, unsigned char* logs);
void ref_light_slants(unsigned short* bright, unsigned char* lean, unsigned char* slant, int n);
void ref_light_clear(struct Glim* glim, int n);
void ref_light_move_up(struct Glim* dst, struct Glim* src, int n);
void ref_light_move_down(struct Glim* dst, struct Glim* src, int n);
void ref_light_row(unsigned* out, unsigned* top, unsigned* low, int fy, int runs);
void ref_skin_ball_row(struct BallRow* b);
void ref_skin_part_row(struct PartRow* p);
void ref_skin_disc_rows(struct DiscRows* d);
void ref_skin_pool_row(struct PoolRow* p);
int ref_skin_row_span(unsigned* depth, int n, int* end);
void ref_skin_lay_row(struct LayRow* l);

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

/* What a loop writes goes to one of these, the assembly's result to the first. */
#define ROOM 6000
static unsigned mine[6000];
static unsigned yours[6000];

/* Fill both with the same random words under a mask. */
static void fill(unsigned mask){
  for (int i = 0; i < ROOM; i++){
    mine[i] = any() & mask;
    yours[i] = mine[i];
  }
}

/* Both must be the same now. */
static void compare(char* loop, int number){
  for (int i = 0; i < ROOM; i++){
    if (mine[i] == yours[i]) continue;
    if (failures++ < 12){
      int args[5];
      args[0] = (int)loop;
      args[1] = number;
      args[2] = i;
      args[3] = mine[i];
      args[4] = yours[i];
      printf("*** firedamp: %s, case %d: word %d is %X in assembly but %X in C\n", args);
    }
    return;
  }
}

/* The next words of the room, on both sides. */
#define AT(side, offset) ((side) + (offset))

static unsigned lines[1200];         /* arguments that are only read */
static unsigned blocks[600];
static unsigned tables[8192];        /* SHADE_FAR words before the table begins */
#define TABLE (tables + SHADE_FAR)
static unsigned palettes[25600];
static unsigned short cells[2048];
static unsigned char bytes[2048];
static unsigned char logs[131072];
static int numbers[1024];

static void check_pictures(void){
  struct ShadeRow r;
  for (int i = 0; i < 1024; i++){
    int v = i & 255;
    int n = (i >> 8) * 5;
    TABLE[i] = (v + n) >> 5 | (v + n) >> 5 << 12 | (v + n) >> 5 << 24;
  }
  for (int i = 0; i < SHADE_FAR; i++) tables[i] = any();
  for (int i = 0; i < 25600; i++) palettes[i] = any();
  for (int n = 0; n < CASES; n++){
    fill(-1);
    int rows = 1 + below(6);
    copy_picture((unsigned short*)AT(mine, 8), (unsigned short*)AT(mine, 1400), rows);
    ref_copy_picture((unsigned short*)AT(yours, 8), (unsigned short*)AT(yours, 1400), rows);
    compare("copy_picture", n);
    fill(-1);
    int words = 8 + below(300) * 8;
    clear_words(AT(mine, 9), words);
    ref_clear_words(AT(yours, 9), words);
    compare("clear_words", n);
    fill(-1);
    copy_words(AT(mine, 9), AT(mine, 3000), words);
    ref_copy_words(AT(yours, 9), AT(yours, 3000), words);
    compare("copy_words", n);
    fill(-1);
    for (int i = 0; i < 256; i++) cells[i] = any();
    int at = 9 + below(20);
    int from = 1000 + below(90);
    land_paint((unsigned short*)mine + at, (unsigned char*)mine + from, cells);
    ref_land_paint((unsigned short*)yours + at, (unsigned char*)yours + from, cells);
    compare("land_paint", n);

    fill(-1);
    for (int i = 0; i < 1200; i++) lines[i] = any() & 0x0FF3FCFF & (n % 3 ? 0x3FCFF3FC : 0);
    for (int i = 0; i < 2048; i++){
      cells[i] = below(3) ? any() : below(64);
      bytes[i] = below(25);
    }
    for (int i = 0; i < 1024; i++) numbers[i] = (int)TABLE + below(4) * 1024;
    /* Both begin at an address that is a word's. */
    r.cell = cells + below(4) * 2;
    r.wall = cells + 400 + below(4) * 2;
    r.wet = r.wall + below(5) - 2;
    /* A palette has 1024 colours: the walls' halfwords are colours. */
    for (int i = 400; i < 800; i++) cells[i] = below(4) ? cells[i] & 1023 : 0;
    /* In every other case there are long stretches with nothing but the far view. */
    if (n & 1) for (int i = 0; i < 800; i++) if (i % 400 / 23 % 3) cells[i] = 0;
    r.noise = numbers + below(64);
    r.top = lines + below(20);
    r.low = lines + 200;
    r.slants = bytes;
    r.tones = palettes;
    r.fy = below(4);
    r.runs = 1 + below(81);
    r.beyond = bytes + 100;
    r.far_at = below(3000) - 1000;
    r.far_tones = lines + 400;
    r.table = TABLE;
    r.base = (int)TABLE;
    int out = 40 + below(4);
    r.out = (unsigned short*)mine + out;
    shade_run(&r);
    r.out = (unsigned short*)yours + out;
    ref_shade_run(&r);
    compare("shade_run", n);
  }
}

static void check_light(void){
  struct Beam b;
  for (int i = 0; i < 131072; i++) logs[i] = below(129);
  for (int n = 0; n < CASES; n++){
    /* Grids of 9 rows, light below 0x4000. */
    int count = 1 + below(GRID_W - 2);
    int at = 4 * GRID_W * (1 + below(6));
    for (int i = 0; i < 600; i++) blocks[i] = below(3) ? (unsigned)below(17) << 27 : (unsigned)below(17) << 27 | (any() & 0x7FFFFFF);
    fill(0x3FFF3FFF);
    light_spread_right((struct Glim*)AT(mine, at + 4), blocks, count);
    ref_light_spread_right((struct Glim*)AT(yours, at + 4), blocks, count);
    compare("light_spread_right", n);
    light_spread_left((struct Glim*)AT(mine, at + 4 * count), blocks + 200, count);
    ref_light_spread_left((struct Glim*)AT(yours, at + 4 * count), blocks + 200, count);
    compare("light_spread_left", n);

    /* Green has a word of its own; the sum of three must be in the table. */
    for (int i = 0; i < 64; i++) lines[i] = any() & (i & 1 ? 0x7FF : 0x07FF07FF);
    for (int i = 1; i < ROOM; i += 2){
      mine[i] = any() & 0x7FFF;
      yours[i] = mine[i];
    }
    light_develop((struct Glim*)AT(mine, at), blocks, lines, AT(mine, 4000), (unsigned short*)AT(mine, 5000), count, logs);
    ref_light_develop((struct Glim*)AT(yours, at), blocks, lines, AT(yours, 4000), (unsigned short*)AT(yours, 5000), count, logs);
    compare("light_develop", n);
    for (int i = 0; i < 1024; i++) bytes[i] = below(5) * (i < 512 ? 1 : 5);
    for (int i = 0; i < ROOM; i++){
      mine[i] = any() & 0x00BF00BF;
      yours[i] = mine[i];
    }
    light_slants((unsigned short*)AT(mine, 200) + 1, bytes, (unsigned char*)AT(mine, 4000) + 1, count);
    ref_light_slants((unsigned short*)AT(yours, 200) + 1, bytes, (unsigned char*)AT(yours, 4000) + 1, count);
    compare("light_slants", n);

    fill(0x3FFF3FFF);
    int eights = (1 + below(14)) * 8;
    light_clear((struct Glim*)AT(mine, at), eights);
    ref_light_clear((struct Glim*)AT(yours, at), eights);
    compare("light_clear", n);
    int shift = below(9) * 4;
    light_move_up((struct Glim*)AT(mine, at), (struct Glim*)AT(mine, at + shift), count);
    ref_light_move_up((struct Glim*)AT(yours, at), (struct Glim*)AT(yours, at + shift), count);
    compare("light_move_up", n);
    light_move_down((struct Glim*)AT(mine, at + shift), (struct Glim*)AT(mine, at), count);
    ref_light_move_down((struct Glim*)AT(yours, at + shift), (struct Glim*)AT(yours, at), count);
    compare("light_move_down", n);

    /* A beam, in a row of the grid; shares are kept behind the grid. */
    for (int i = 0; i < ROOM; i++){
      mine[i] = i < 4000 ? any() & 0x0FFF0FFF : below(4097);
      yours[i] = mine[i];
    }
    for (int i = 0; i < 32; i++) numbers[i] = 256 - (i > 16 ? 16 : i) * 10;
    for (int i = 0; i < 2048; i++) bytes[i] = any();
    b.block = blocks + 300;
    b.slope = bytes + below(100);
    b.distance = bytes + 500 + below(100);
    b.fade = bytes + 1000;
    b.passes = numbers;
    b.near = below(40);
    b.far = below(60);
    b.behind = below(4097);
    b.share = below(4097);
    b.rb = below(79) << 16 | below(79);
    b.g = below(79);
    if (below(5) == 0){
      b.behind = 0;
      b.share = 0;
      for (int i = 4400; i < 4700; i++){
        mine[i] = 0;
        yours[i] = 0;
      }
    }
    for (int way = 0; way < 2; way++){
      b.before = (int*)AT(mine, 4550);
      b.row = (int*)AT(mine, 5000);
      b.glim = (struct Glim*)AT(mine, 1600);
      int a = way ? light_beam_left(&b) : light_beam_right(&b);
      b.before = (int*)AT(yours, 4550);
      b.row = (int*)AT(yours, 5000);
      b.glim = (struct Glim*)AT(yours, 1600);
      int c = way ? ref_light_beam_left(&b) : ref_light_beam_right(&b);
      mine[0] = a;
      yours[0] = c;
      compare(way ? "light_beam_left" : "light_beam_right", n);
    }

    fill(-1);
    for (int i = 0; i < 1200; i++) lines[i] = any() & 0x0FF3FCFF & 0x3FCFF3FC;
    int fy = below(4);
    int runs = 1 + below(81);
    light_row(AT(mine, 7), lines, lines + 300, fy, runs);
    ref_light_row(AT(yours, 7), lines, lines + 300, fy, runs);
    compare("light_row", n);
  }
}

/* Discs as bits, and the pools they make on a picture. */
static void check_pools(void){
  struct DiscRows d;
  struct PoolRow p;
  for (int n = 0; n < CASES * 2; n++){
    /* Rows that lie on the disc, above and below it; discs that stick out on both
     * sides, and some that are beside the picture. */
    fill(n & 1 ? any() : 0);
    int radius = 6 + below(n % 3 ? 500 : 60);
    int inverse = (1 << 24) / radius;
    int rows = 1 + below(16);
    int first = below(rows * 2 + (radius >> 3)) - rows - (radius >> 4);
    for (int i = 0; i < 256; i++) bytes[i] = 255 - (i * i >> 8);
    d.n = rows;
    d.r = radius;
    d.cx = below(320 * 16 + radius * 3) - radius * 3 / 2;
    d.at = (first * 16 + below(16)) * inverse;
    d.step = inverse << 4;
    d.half = bytes;
    d.bits = AT(mine, 20);
    skin_disc_rows(&d);
    d.bits = AT(yours, 20);
    ref_skin_disc_rows(&d);
    compare("skin_disc_rows", n);

    /* A row of three levels, 160 words apart, with long runs of the same bits; the
     * picture lies behind them. */
    fill(-1);
    for (int i = 0; i < 1000; i++){
      if (below(3)) mine[i] = below(2) ? 0 : -1;
      if (below(3) == 0) mine[i] = (unsigned)-1 << below(32) & (unsigned)-1 >> below(32);
      yours[i] = mine[i];
    }
    for (int i = 0; i < 1024; i++) numbers[i] = (int)TABLE + below(16) * 1024;
    for (int i = 0; i < 48; i++) cells[i] = any();
    p.n = 1 + below(DISC_WORDS);
    p.noise = numbers + below(100);
    p.base = (int)TABLE;
    p.colours = cells;
    p.pair = cells[16] << 16 | cells[16];
    p.even = below(2);
    p.bits = AT(mine, 20);
    p.out = (unsigned short*)AT(mine, 3000);
    skin_pool_row(&p);
    p.bits = AT(yours, 20);
    p.out = (unsigned short*)AT(yours, 3000);
    ref_skin_pool_row(&p);
    compare("skin_pool_row", n);

    /* Most of a row of the sheet is empty. */
    fill(-1);
    int from = below(300);
    int to = from + below(320 - from);
    for (int i = 0; i < 320; i++) mine[i] = i < from || i >= to || below(3) ? 0 : mine[i];
    for (int i = 0; i < 320; i++) yours[i] = mine[i];
    int words = 4 + below(80) * 4;
    mine[400] = skin_row_span(mine, words, (int*)mine + 401);
    yours[400] = ref_skin_row_span(yours, words, (int*)yours + 401);
    compare("skin_row_span", n);
  }
}

static int* reliefs[84];

static void check_creatures(void){
  struct BallRow b;
  struct PartRow p;
  struct LayRow l;
  for (int n = 0; n < CASES * 2; n++){
    /* Depth in the first half of the room, paint in the second. */
    fill(-1);
    for (int i = 0; i < 1000; i++){
      mine[i] = below(2) ? 0 : (unsigned)below(4) << 20 | below(200000);
      yours[i] = mine[i];
    }
    int radius = 6 + below(400);
    int half = (radius >> 4) + 2;
    if (half > 150) half = 150;
    int oy = below(radius);
    for (int i = 0; i < 256; i++) bytes[i] = i;
    b.colour = below(256);
    b.n = 1 + below(half * 2);
    b.over = below(4) << 20;
    b.rest = radius * radius - oy * oy;
    b.ox = -(half << 4) + below(16);
    b.inverse = (7 << 16) / radius;
    b.lean = ((oy * b.inverse >> 16) + 8) << 4 | 8;
    if (below(2)){
      int dy = below(513) - 256;
      int dx = below(2) ? 0 : 100;
      b.across = ((oy * dx - b.ox * dy) * b.inverse >> 8) + (8 << 16);
      b.across_step = -16 * dy * b.inverse >> 8;
      b.strip = bytes + 300;
      /* Where the ball is not, the place across is off the strip, but nothing is
       * read there. */
    } else {
      b.across = 0;
      b.across_step = 0;
      b.strip = 0;
    }
    b.depth = AT(mine, 20);
    b.paint = (unsigned short*)AT(mine, 3000) + 1;
    skin_ball_row(&b);
    b.depth = AT(yours, 20);
    b.paint = (unsigned short*)AT(yours, 3000) + 1;
    ref_skin_ball_row(&b);
    compare("skin_ball_row", n);

    /* A line through a picture of a few rows, turned or not, that begins and ends
     * beside it more often than not. Some of the picture is not painted. */
    fill(-1);
    for (int i = 0; i < 1000; i++){
      mine[i] = below(2) ? 0 : (unsigned)below(4) << 20 | below(2) << 19;
      yours[i] = mine[i];
    }
    for (int i = 0; i < 1024; i++) cells[i] = below(3) ? any() : 0;
    for (int i = 0; i < 256; i++) bytes[i] = any();
    p.w = 1 + below(60);
    p.h = 1 + below(17);
    p.from = cells;
    p.lean = bytes;
    p.n = 1 + below(120);
    p.over = below(4) << 20 | 0x80000;
    p.au = below(160000) - 80000;
    p.av = below(3) ? below(160000) - 80000 : 0;
    p.u = (below(p.w) << 16) + below(65536) - below(p.n) * p.au;
    p.v = (below(p.h) << 16) + below(65536) - below(p.n) * p.av;
    if (n % 7 == 0) p.v = -1 - below(100000);
    p.depth = AT(mine, 20);
    p.paint = (unsigned short*)AT(mine, 3000) + 1;
    skin_part_row(&p);
    p.depth = AT(yours, 20);
    p.paint = (unsigned short*)AT(yours, 3000) + 1;
    ref_skin_part_row(&p);
    compare("skin_part_row", n);

    fill(-1);
    for (int i = 0; i < 1000; i++){
      /* In every other case there are long stretches without anything. */
      if (below(2) || (n & 1 && i >> 4 & 1)) mine[i] = 0;
      yours[i] = mine[i];
    }
    for (int i = 0; i < 1200; i++) lines[i] = any() & 0x0FF3FCFF & 0x3FCFF3FC;
    for (int i = 0; i < 256; i++) palettes[i] = (any() & 0x03F0FC3F & 0x3FCFF3FC) + 0x01004010 | (any() & 1) << 30;
    for (int i = 0; i < 1024; i++) numbers[i] = (int)TABLE + below(4) * 1024;
    for (int i = 0; i < 84; i++) reliefs[i] = (int*)palettes + 2048 + below(8) * 256;
    for (int i = 2048; i < 4096; i++) palettes[i] = (below(32) - 16) * 0x00401004;
    l.light = lines;
    l.relief = reliefs;
    l.tones = palettes;
    l.noise = numbers;
    l.n = 1 + below(320);
    l.part = below(4);
    l.bright = below(10) * 0x00401004;
    l.table = TABLE;
    l.base = (int)TABLE;
    l.depth = AT(mine, 10);
    l.paint = (unsigned short*)AT(mine, 1000);
    l.out = (unsigned short*)AT(mine, 3000) + 3;
    skin_lay_row(&l);
    l.depth = AT(yours, 10);
    l.paint = (unsigned short*)AT(yours, 1000);
    l.out = (unsigned short*)AT(yours, 3000) + 3;
    ref_skin_lay_row(&l);
    compare("skin_lay_row", n);
  }
}

/* Set the game up as main.c does, without a player, and do its worlds. */
static void check_worlds(void){
  int none[1];
  none[0] = 0;
  if (game_init() || worlds_init()){
    printf("*** firedamp: not enough memory, or /firedamp/data is not complete\n", none);
    failures++;
    return;
  }
  plat_shared_touch();
  plat_shared_forget();
  crew_start();
  worlds_check(1, WORLDS_TO);
  crew_stop();
}

int main(void){
  int none[1];
  none[0] = 0;
  check_pictures();
  check_light();
  check_pools();
  check_creatures();
  if (!failures) printf("*** firedamp: assembly loops agree with the C ones\n", none);
  check_worlds();
  printf(failures ? "*** firedamp: something is wrong\n" : "***PASS firedamp guest\n", none);
  return 0;
}
