/* What the test of the endless world (s_wander.c) can do on the development machine only: a
 * closer look at what differs between two windows; and a test of what is kept (keep.c). */
#include "host.h"
#include "../../game.h"
#include "../../sand.h"
#include "../../plat.h"
#include "../../body.h"
#include "../../glow.h"
#include "../../crew.h"

int abs(int a);
int memcmp(const void* a, const void* b, unsigned n);
static unsigned rng;

static int chance(int n){ return fx_random(&rng, n); }

/* Everything that a window consists of, by cell. */
static unsigned char* vox;
static unsigned char* runs;
static unsigned* march;
static unsigned short* lite;
static unsigned short* vert;
static unsigned short* far;
static unsigned* face;

static void keep_all(void){
  if (!vox){
    vox = malloc(MAP_RECORDS << COLUMN_SHIFT);
    runs = malloc(MAP_RECORDS * RUN_BYTES);
    march = malloc(MAP_RECORDS * 4);
    lite = malloc(MAP_RECORDS << COLUMN_SHIFT << 1);
    vert = malloc(MAP_RECORDS << COLUMN_SHIFT << 1);
    far = malloc(MAP_RECORDS << COLUMN_SHIFT << 1);
    face = malloc(MAP_RECORDS * FACE_WORDS * 4);
  }
  memcpy(vox, g_vox, MAP_RECORDS << COLUMN_SHIFT);
  memcpy(runs, g_runs, MAP_RECORDS * RUN_BYTES);
  memcpy(march, g_march, MAP_RECORDS * 4);
  memcpy(lite, g_lite, MAP_RECORDS << COLUMN_SHIFT << 1);
  memcpy(vert, g_vert, MAP_RECORDS << COLUMN_SHIFT << 1);
  memcpy(far, g_far, MAP_RECORDS << COLUMN_SHIFT << 1);
  memcpy(face, g_face, MAP_RECORDS * FACE_WORDS * 4);
}

/* Say the first few differences of a kind. */
static void differs(const char* what, int* count, int x, int y, int z, unsigned was, unsigned is){
  if ((*count)++ < 4) printf("  %s at %d %d %d (world %d, %d): %x, brought up new %x; block %d\n", what, x, y, z, win_x + x, win_z + z, was, is, world_get(x, y, z));
}

/* Is the corner (x, y, z) one of a face that can be seen? */
static int corner_seen(int x, int y, int z){
  int any = 0;
  int all = 1;
  int first = -1;
  int same = 1;
  for (int i = 0; i < 8; ++i){
    int type = world_get(x - (i & 1), y - (i >> 1 & 1), z - (i >> 2));
    int solid = g_look[type] == LOOK_SOLID;
    any |= solid;
    all &= solid;
    if (first < 0) first = type;
    same &= type == first;
  }
  return any && !all && !same;
}

/* Compare what was kept with the window as it is. Crops and bushes may have grown. Light within LIT_FROM of the window's sides
 * may come from beyond, or not, for a new one knows nothing of what lies there. */
#define LIT_FROM 33
static int compare(void){
  int counts[8] = {0};
  for (int z = 0; z < WORLD_W; ++z) for (int x = 0; x < WORLD_W; ++x){
    int c = CELL(x, z);
    int base = c << COLUMN_SHIFT;
    int inner = x >= LIT_FROM && z >= LIT_FROM && x < WORLD_W - LIT_FROM && z < WORLD_W - LIT_FROM;
    if (march[c] != g_march[c]) differs("march word", &counts[1], x, 0, z, march[c], g_march[c]);
    if (memcmp(runs + c * RUN_BYTES, g_runs + c * RUN_BYTES, RUN_BYTES)) differs("runs", &counts[2], x, 0, z, 0, 0);
    for (int y = 0; y < WORLD_H; ++y){
      if (vox[base + y] != g_vox[base + y] && !((g_blocks[vox[base + y]].flags & BF_SHAPE) && (g_blocks[g_vox[base + y]].flags & BF_SHAPE))) differs("block", &counts[0], x, y, z, vox[base + y], g_vox[base + y]);
      if (!inner) continue;
      if (lite[base + y] != g_lite[base + y]) differs("light", &counts[3], x, y, z, lite[base + y], g_lite[base + y]);
      if (y && vert[base + y] != g_vert[base + y] && corner_seen(x, y, z)) differs("corner", &counts[4], x, y, z, vert[base + y], g_vert[base + y]);
      if (far[base + y] != g_far[base + y]) differs("far colour", &counts[5], x, y, z, far[base + y], g_far[base + y]);
    }
    if (!inner) continue;
    int top = (int)MARCH_FLOOR(g_march[c]) > 0;
    int roof = MARCH_CEIL(g_march[c]) < MARCH_SKY;
    for (int k = 0; k < FACE_WORDS; ++k){
      if ((k == 0 && !top) || (k == 1 && !roof)) continue;
      if (face[(c << FACE_SHIFT) + k] != g_face[(c << FACE_SHIFT) + k]) differs("face", &counts[6], x, k, z, face[(c << FACE_SHIFT) + k], g_face[(c << FACE_SHIFT) + k]);
    }
  }
  int all = counts[0] + counts[1] + counts[2] + counts[3] + counts[4] + counts[5] + counts[6];
  if (all) printf("  %d blocks, %d march words, %d runs, %d lights, %d corners, %d far colours, %d faces are others\n", counts[0], counts[1], counts[2], counts[3], counts[4], counts[5], counts[6]);
  return all;
}

/* wintest N SEED [EVERY]: s_wander.c, with a closer look at what differs. */
static void look_closer(void){ compare(); }
int win_test(int shifts, unsigned seed, int every){
  wander_keep = keep_all;
  wander_compare = look_closer;
  return wander(shifts, seed, every);
}

extern int host_cut_after;
extern int host_full;                /* 1: what is cut off is told, as by a full disk */

/* So many changes at random places, some of them with a note. */
static void change_some(int changes){
  unsigned words[KEEP_WORDS];
  for (int i = 0; i < changes; ++i){
    int X = chance(3000) - 1500;
    int Z = chance(300) - 150;
    int y = chance(100);
    int type = chance(256);
    int high = chance(3) ? 1 : 1 + chance(20);
    keep_realm(chance(3));
    for (int k = 0; k < high; ++k) keep_put(X, y + k, Z, type);
    for (int k = 0; k < KEEP_WORDS; ++k) words[k] = fx_rand(&rng);
    if (chance(4) == 0) keep_note(chance(60), 5, chance(60), 1 + chance(5), words, chance(3) ? chance(KEEP_WORDS + 1) : 0);
  }
}

/* One bit of one of the files goes wrong. */
static void spoil(void){
  static char* names[2] = {"/geode2/keep8.dat", "/geode2/keep8.new"};
  unsigned word;
  int f = plat_file_open(names[chance(2)], 0);
  if (f < 0) return;
  int size = plat_file_size(f);
  if (size >= 4){
    int at = chance(size / 4) * 4;
    plat_file_read(f, at, &word, 4);
    word ^= 1u << chance(32);
    plat_file_write(f, at, &word, 4);
  }
  plat_file_close(f);
}

/* keepcut N SEED: a world is changed and saved N times, and often the power fails in the
 * middle of it. What is read then has to be what the last whole save has written, and that is the
 * world as it was when that save began, whatever has been changed while it was written. In other
 * saves the disk is full: then nothing may be lost once there is room again. And sometimes a bit goes
 * wrong anywhere in the file: then the world has to be all of one of the saves before. */
#define SAVES_MOST 1000
int keep_cut_test(int times, unsigned seed){
  static int body[64];
  int bad = 0;
  int cuts = 0;
  int fulls = 0;
  unsigned whole;
  int body_whole = 0;
  int spoilt = 0;
  static unsigned sums[SAVES_MOST];  /* of the world as save n has written it */
  rng = seed * 104729 + 7;
  if (keep_open(8, 1, body, 256)) return 1;
  keep_realm(0);
  whole = keep_sum();
  sums[0] = whole;
  for (int n = 1; n <= times && n < SAVES_MOST; ++n){
    change_some(1 + chance(chance(4) ? 200 : 6000));
    unsigned now = keep_sum();
    sums[n] = now;
    body[5] = n;
    int cut = chance(2);
    int full = chance(4) == 0;
    if (full){
      /* The same save twice: without room, and with. */
      host_full = 1;
      host_cut_after = chance(chance(3) ? 3000 : 400000);
      keep_write(body, 256);
      keep_flush();
      fulls += keep_failed();
      host_full = 0;
      host_cut_after = -1;
      cut = 0;
    }
    host_cut_after = cut ? chance(chance(3) ? 3000 : 400000) : -1;
    keep_write(body, 256);
    int goes_on = chance(3);         /* somebody goes on building meanwhile */
    while (keep_saving() && chance(5000)){
      keep_tick();
      if (goes_on) change_some(chance(12));
    }
    keep_flush();
    int failed = cut && host_cut_after == 0;
    host_cut_after = -1;
    if (cut && !failed) cut = 0;
    if (!cut){
      whole = now;
      body_whole = n;
    } else cuts += 1;
    if (chance(5) == 0){
      spoil();
      spoilt += 1;
      body[5] = 0;
      keep_open(8, 0, body, 256);
      if (keep_sum() != sums[body[5]]){
        printf("keepcut: with a wrong bit after save %d the world is none of those before\n", n);
        if (++bad == 3) break;
      }
      whole = keep_sum();
      body_whole = body[5];
      continue;
    }
    if (!cut && chance(3)) continue;
    /* Begin again from the file. */
    body[5] = 0;
    keep_open(8, 0, body, 256);
    if (keep_sum() != whole || body[5] != body_whole){
      /* A cut may have come after the very last byte. */
      if (cut && keep_sum() == now && body[5] == n){
        whole = now;
        body_whole = n;
        continue;
      }
      printf("keepcut: after save %d (%s) the world is another one\n", n, cut ? "cut off" : "whole");
      if (++bad == 3) break;
      whole = keep_sum();
      body_whole = body[5];
    }
  }
  printf("keepcut %u: %d saves, %d of them cut off, %d without room, %d times a wrong bit, %d times not as it was\n", seed, times, cuts, fulls, spoilt, bad);
  keep_open(8, 1, body, 256);
  return bad;
}
