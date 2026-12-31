/* A test for the window on the endless world (win.c, glow.c, keep.c): somebody runs about in
 * it at random, digs, builds, lights lamps, lets water run and leaves ships behind, while the
 * tiles come up. Every now and then everything that is on its way is let arrive, and the
 * window is compared with one that is brought up new at the same place: they have to be the
 * same, block for block and light for light.
 *
 * On the development machine (wintest N SEED) one process does everything, and the tiles
 * come as slowly as the test wants. On this one (geode2 wintest N SEED) three workers make
 * tiles and light and draw pictures at the same time, and it shows whether they get into one
 * another's way. */
#include "game.h"
#include "sand.h"
#include "body.h"
#include "glow.h"
#include "crew.h"
#include "plat.h"

static unsigned rng;
static int chance(int n){ return fx_random(&rng, n); }

void (*wander_picture)(void);        /* draws one, where there is a screen */
void (*wander_keep)(void);           /* for a closer look at what differs: before the new window comes up */
void (*wander_compare)(void);        /* and after */

/* Sums over what makes up each column of the window. */
#define SUMS 5
#define SUMS_ALL 288000              /* WORLD_W * WORLD_W * SUMS */
#define FNV 16777619u
static unsigned* sums[2];
static char* sum_names[SUMS] = {"blocks", "march words", "light", "corners", "faces"};

/* Light within LIT_FROM of the window's sides may come from beyond, or not, for a new window
 * knows nothing of what lies there. */
#define LIT_FROM 33

/* The corners in a column of them that belong to faces one can see: a bit for each height, of
 * the 32 from k * 32 on. */
static unsigned corners_seen(int x, int z, int k){
  unsigned any = 0;
  unsigned rock = ~0u;
  unsigned all = ~0u;
  unsigned some = 0;
  for (int i = 0; i < 4; ++i){
    int cell = CELL(x - (i & 1), z - (i >> 1)) * MASK_WORDS + k;
    any |= g_present[cell];
    all &= g_present[cell];
    rock &= g_solid[cell];
    some |= g_solid[cell];
  }
  unsigned clear = all & ~some;                                       /* water, glass: of one kind or not */
  return (any | any << 1) & ~(rock & rock << 1) & ~(clear & clear << 1) & ~1u;
}

/* The sums of the window as it is now. */
static void sum_up(unsigned* out){
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x, out += SUMS){
      int cell = CELL(x, z);
      int base = cell << COLUMN_SHIFT;
      unsigned* words = (unsigned*)(g_vox + base);
      for (int i = 0; i < SUMS; ++i) out[i] = 1;
      for (int y = 0; y < WORLD_H; ++y){
        /* Bushes and crops may have grown. */
        if ((y & 3) == 0 && words[y >> 2] == 0) y += 3;
        else if (!(g_blocks[g_vox[base + y]].flags & BF_SHAPE)) out[0] = (out[0] ^ (unsigned)(g_vox[base + y] | y << 8)) * FNV;
      }
      out[1] = g_march[cell];
      words = (unsigned*)(g_runs + cell * RUN_BYTES);
      for (int i = 0; i < RUN_BYTES / 4; ++i) out[1] = (out[1] ^ words[i]) * FNV;
      if (x < LIT_FROM || z < LIT_FROM || x >= WORLD_W - LIT_FROM || z >= WORLD_W - LIT_FROM) continue;
      words = (unsigned*)(g_lite + base);
      for (int i = 0; i < WORLD_H / 2; ++i) out[2] = (out[2] ^ words[i]) * FNV;
      for (int k = 0; k < MASK_WORDS; ++k){
        unsigned bits = corners_seen(x, z, k);
        while (bits){
          int y = k * 32 + __builtin_ctz(bits);
          bits &= bits - 1;
          out[3] = (out[3] ^ g_vert[base + y]) * FNV;
        }
      }
      words = (unsigned*)(g_far + base);
      for (int i = 0; i < WORLD_H / 2; ++i) out[4] = (out[4] ^ words[i]) * FNV;
      words = g_face + (cell << FACE_SHIFT);
      if (MARCH_FLOOR(g_march[cell]) > 0) out[4] = (out[4] ^ words[0]) * FNV;
      if (MARCH_CEIL(g_march[cell]) < MARCH_SKY) out[4] = (out[4] ^ words[1]) * FNV;
      out[4] = ((out[4] ^ words[2]) * FNV ^ words[3]) * FNV;
    }
  }
}

/* Let everything arrive: tiles, light, current, water that runs, and roots whose seed is gone.
 * What has run into the window from a tile that is gone would go on; so all of it is asked
 * whether it still has a spring. */
static void arrive(void){
  int pieces = win_pieces;
  win_pieces = 100000;
  sim_settle();
  for (int round = 0; round < 2; ++round){
    if (round) water_again(0, 0, WORLD_W - 1, WORLD_W - 1);
    int i = 0;
    for (; i < 6000 && (win_waiting() || glow_waiting() || i < 40 || !water_rests()); ++i){
      g_ticks += 1;
      water_tick();
      circuit_tick();
      win_tick();
      if (wander_picture) wander_picture();
    }
    if (i == 6000) plat_log("  wander: it never comes to rest\n", NULL);
  }
  win_pieces = pieces;
  crew_wait();
  crew_settle();
  /* The colours of far faces are those of the hour in which they were made. */
  crew_job(JOB_FACES, 0, WORLD_W / 2);
}

/* The highest solid block of a column; in the Hollow the one under the open cavern. */
static int ground(int x, int z){
  int y = win_realm == SB_HOLLOW ? 76 : WORLD_H - 4;
  while (y > 2 && !(g_blocks[world_get(x, y, z)].flags & BF_SOLID)) y -= 1;
  return y;
}

static int builds;
/* Somebody does something to the world near the player. */
static void meddle(void){
  static unsigned char kinds[24] = {BLOCK_STONE, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR, BLOCK_PLANKS, BLOCK_GLASS, BLOCK_TORCH, BLOCK_LAMP_GREEN, BLOCK_LAMP_RED, BLOCK_LAMP_POST, BLOCK_WATER,
    BLOCK_LAVA, BLOCK_CRYSTAL_BLUE, BLOCK_CRYSTAL_RED, BLOCK_GLOWMOSS, BLOCK_LEAVES, BLOCK_SPRING, BLOCK_GLOW_LEAVES, BLOCK_SEED, BLOCK_LUMEN_ORE, BLOCK_WATER, BLOCK_AIR, BLOCK_STONE};
  int x = (pl.x >> FIX_SHIFT) + chance(17) - 8;
  int z = (pl.z >> FIX_SHIFT) + chance(17) - 8;
  int y = ground(x, z) + chance(8) - 5;
  int what = chance(12);
  if (y < 3 || y > 118) return;
  builds += 1;
  if (what < 7){
    /* One block after another, as by hand. */
    int type = kinds[chance(24)];
    for (int i = 0; i < 1 + chance(5); ++i) set_block(x + chance(3), y + chance(3), z + chance(3), type);
  } else if (what < 9){
    /* A hole, or a heap. */
    int type = what == 7 ? BLOCK_AIR : kinds[chance(24)];
    int r = 1 + chance(4);
    edit_begin();
    for (int dy = -r; dy <= r; ++dy) for (int dz = -r; dz <= r; ++dz) for (int dx = -r; dx <= r; ++dx) if (dx * dx + dy * dy + dz * dz <= r * r + 1 && y + dy > 2) set_block(x + dx, y + dy, z + dz, type);
    edit_end();
  } else if (what == 9){
    /* A shaft into the dark, with a light in it. */
    for (int k = 0; k < 12 && y - k > 3; ++k) set_block(x, y - k, z, BLOCK_AIR);
    if (y > 14) set_block(x, y - 11, z, BLOCK_LAMP_YELLOW);
  } else if (what == 10){
    /* A house without a door, with a lamp in it, and then with one. */
    for (int dy = 0; dy < 4; ++dy) for (int dz = -2; dz <= 2; ++dz) for (int dx = -2; dx <= 2; ++dx) set_block(x + dx, y + dy + 2, z + dz, fx_abs(dx) == 2 || fx_abs(dz) == 2 || dy == 3 ? BLOCK_PLANKS : BLOCK_AIR);
    set_block(x, y + 3, z, BLOCK_TORCH);
    if (chance(2)) set_block(x + 2, y + 3, z, BLOCK_AIR);
  } else {
    /* A ship at anchor in the air: it comes loose when its last hold goes. */
    int free = 0;
    for (int i = 0; i < BODIES_MAX; ++i) free += !bodies[i].used;
    if (!free) return;
    y = fx_min(ground(x, z) + 8, 110);
    for (int dz = -2; dz <= 2; ++dz) for (int dx = -3; dx <= 3; ++dx) if (world_get(x + dx, y, z + dz) == BLOCK_AIR) set_block(x + dx, y, z + dz, fx_abs(dx) == 3 ? BLOCK_FLOAT : BLOCK_PLANKS);
    set_block(x, y + 1, z, BLOCK_HELM);
    set_block(x + 1, y + 1, z, BLOCK_TORCH);
    set_block(x, y + 2, z, BLOCK_STONE);
    set_block(x, y + 2, z, BLOCK_AIR);
    body_check(x, y + 2, z);
  }
}

/* Until the window has moved so many times, with a look after every so many moves, or after 6
 * to 10. How many windows were not as new ones. */
int wander(int shifts, unsigned seed, int every){
  static struct Input none;
  int args[6];
  int moved = 0;
  int looked = 0;
  int looks = 0;
  int heading = 0;
  int pace = 0;
  int left = 0;
  int back = 0;
  int bad = 0;
  for (int i = 0; i < 2; ++i) if (!sums[i]) sums[i] = (unsigned*)plat_alloc(SUMS_ALL * 4);
  if (!sums[0] || !sums[1]) return -1;
  rng = seed * 7919 + 1;
  builds = 0;
  pl.flying = 1;
  while (moved < shifts && !plat_interrupted){
    if (left <= 0){
      /* Another way to go: on foot, running, flying, by leaps; along a diagonal; there and
       * back over the same border; or nowhere for a while. */
      static int paces[6] = {4915, 7645, 13107, 19660, 65536, 0};
      pace = paces[chance(6)];
      heading = chance(4) ? chance(ANGLE_COUNT) : chance(8) * 512;
      back = chance(4) == 0;
      left = 40 + chance(400);
      win_pieces = chance(3) ? 1 + chance(60) : 1 + chance(4);
    }
    left -= 1;
    if (back && left % 90 == 0) heading = (heading + 2048) & ANGLE_MASK;
    int x = win_x;
    int z = win_z;
    pl.x += fx_mul(fx_cos(heading), pace);
    pl.z += fx_mul(fx_sin(heading), pace);
    pl.y = 122 << FIX_SHIFT;
    pl.vx = 0;
    pl.vy = 0;
    pl.vz = 0;
    if (chance(20) == 0 && win_ready(pl.x >> FIX_SHIFT, pl.z >> FIX_SHIFT)) meddle();
    sand_tick(&none);
    if (wander_picture) wander_picture();
    moved += (x != win_x) + (z != win_z);
    if (moved - looked < (every ? every : 6 + (int)(seed % 5)) && moved < shifts) continue;
    looked = moved;
    /* Nobody else may do anything while this is looked at. */
    int px = pl.x;
    int pz = pl.z;
    x = win_x;
    z = win_z;
    arrive();
    sum_up(sums[0]);
    if (wander_keep) wander_keep();
    args[4] = g_lighting->sources;
    win_open(win_realm, sb.seed, win_x + 105, win_z + 105);
    arrive();
    sum_up(sums[1]);
    pl.x = px;
    pl.z = pz;
    looks += 1;
    int wrong = 0;
    for (int k = 0; k < SUMS; ++k){
      int n = 0;
      for (int i = k; i < SUMS_ALL; i += SUMS){
        if (sums[0][i] == sums[1][i]) continue;
        if (n++) continue;
        args[0] = (int)sum_names[k];
        args[1] = i / SUMS % WORLD_W;
        args[2] = i / SUMS / WORLD_W;
      }
      if (!n) continue;
      args[3] = n;
      plat_log("  wander: %s: others from column %d, %d on, %d columns\n", args);
      wrong = 1;
    }
    if (args[4] != g_lighting->sources){
      args[0] = args[4];
      args[1] = g_lighting->sources;
      plat_log("  wander: %d lamps, brought up new %d\n", args);
      wrong = 1;
    }
    if (!wrong && x == win_x && z == win_z) continue;
    if (wander_compare) wander_compare();
    args[0] = moved;
    args[1] = g_ticks;
    args[2] = win_x;
    args[3] = win_z;
    plat_log("  wander: not the same after %d moves, tick %d, window at %d, %d\n", args);
    if (++bad >= 3) break;
  }
  args[0] = (int)seed;
  args[1] = moved;
  args[2] = builds;
  args[3] = looks;
  args[4] = bad;
  plat_log("wander %d: %d moves, %d changes, %d windows compared, %d not the same\n", args);
  win_pieces = 100000;
  return bad;
}

/* How smooth the game is while one runs: straight on over the ground, through whatever is in
 * the way, for so many ticks, looking a little to either side by turns; and then as long round
 * in circles in the place where that has led, where no more tiles come. After each part the
 * pictures by the refreshes they took (crew_late) go to `out`, six numbers. */
void stroll(int ticks, int* out){
  static struct Input none;
  int before[6];
  int heading = 300;
  rng = 1;
  for (int part = 0; part < 2; ++part){
    for (int i = 0; i < 6; ++i) before[i] = crew_late()[i];
    for (int t = 0; t < ticks && !plat_interrupted; ++t){
      int x = pl.x >> FIX_SHIFT;
      int z = pl.z >> FIX_SHIFT;
      if (part) heading = (heading + 24) & ANGLE_MASK;
      pl.x += fx_mul(fx_cos(heading), 7645);                          /* seven blocks a second */
      pl.z += fx_mul(fx_sin(heading), 7645);
      /* Never into a wall or a trunk: over the highest ground or water of the next blocks, and
       * over what stands on it. */
      int high = 0;
      for (int k = 0; k < 4; ++k){
        int ax = x + (fx_cos(heading) * k * 2 >> FIX_SHIFT);
        int az = z + (fx_sin(heading) * k * 2 >> FIX_SHIFT);
        if (!win_ready(ax, az)) continue;
        int y = terra_height(win_x + ax, win_z + az);
        while (y < WORLD_H - 3 && (world_get(ax, y, az) != BLOCK_AIR || world_get(ax, y + 1, az) != BLOCK_AIR)) y += 1;
        high = fx_max(high, y);
      }
      if (high) pl.y += fx_clamp(((high << FIX_SHIFT) - pl.y) >> 2, -9000, 30000);
      pl.vy = 0;
      pl.flying = 1;
      pl.yaw = ((heading + (fx_sin(t * 8 & ANGLE_MASK) >> 7)) << 4) & 65535;
      pl.pitch = 0;
      sand_tick(&none);
      if (wander_picture) wander_picture();
    }
    for (int i = 0; i < 6; ++i) out[part * 6 + i] = crew_late()[i] - before[i];
  }
}
