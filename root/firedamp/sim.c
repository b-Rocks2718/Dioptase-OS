/* The simulation of matter; see sim.h.
 *
 * One process runs it. It works through the rows from the bottom up, so that a
 * falling column moves as one, and through each row from alternate ends, so that
 * nothing drifts to one side. A cell's halfword is read once, the action of its
 * kind either swaps it with another cell, changes it, or leaves it, and whoever
 * changes something wakes the places around for the next step. A cell that moves
 * up would be met again in the same step and race to the ceiling, so it takes
 * the wake bit of the place it goes to with it. */
#include "plat.h"
#include "land.h"
#include "sim.h"

unsigned char sim_does[MATS];
unsigned char sim_weight[MATS];
unsigned char sim_burns[MATS];
unsigned char sim_soft[MATS];
struct SimNews* sim_news;

/* What a burning thing turns into when a flame takes hold of it. */
static unsigned char catches[MATS];
/* The bit of SimNews.seen for that, or 0. */
static int catch_seen[MATS];
/* Loose matter: chance out of 256 to slide off a slope it could stay on. */
static unsigned char slides[MATS];
/* Fading gases: chance out of 256 per step to become one shade thinner. */
static unsigned char fades[MATS];
/* How fast a flame of each hue uses up its life, out of 256 per step. */
static unsigned char spends[HUES];

#define FALL_MAX 4                   /* cells a free fall covers in a step */
#define REACH 8                      /* cells a liquid looks to the side for a way down */
#define LEVEL_REACH 160              /* cells the edge of its topmost layer looks for a lower place in its surface */
#define WAY (8 << COL_SHIFT)         /* the bit of whatever flows that says it goes left */

/* Set the wake bits of a place and its neighbours in a map. */
#define WAKE(map, x, y) do { \
    int from_ = (x) - 1; \
    unsigned* row_ = (map) + (((y) - 1) << WAKE_SHIFT) + (from_ >> 5); \
    int bit_ = from_ & 31; \
    unsigned mask_ = 7u << bit_; \
    row_[0] |= mask_; \
    row_[WAKE_W] |= mask_; \
    row_[2 * WAKE_W] |= mask_; \
    if (bit_ > 29){ \
      mask_ = 7u >> (32 - bit_); \
      row_[1] |= mask_; \
      row_[1 + WAKE_W] |= mask_; \
      row_[1 + 2 * WAKE_W] |= mask_; \
    } \
  } while (0)

/* Keep a single cell awake. */
#define STAY(map, x, y) (map)[((y) << WAKE_SHIFT) + ((x) >> 5)] |= 1u << ((x) & 31)

/* Whether there is nothing but air around the cell at p. */
#define ALONE(p) (!((p)[1] | (p)[-1] | (p)[-WORLD_W] | (p)[WORLD_W]) \
    && !((p)[-WORLD_W - 1] | (p)[-WORLD_W + 1] | (p)[WORLD_W - 1] | (p)[WORLD_W + 1]))

/* A new random number. Only bits 12 and up are any good. */
#define ROLL(r) ((r) = (r) * 1664525u + 1013904223u)
/* The life coal catches fire with: mottled, and none of it at full flame. */
#define EMBER(r) (2 + ((r) >> 13 & 3))

/* Set down how a material behaves: what it does, its weight, whether it catches fire
 * and what it is then, and whether acid eats it. */
static void material(int mat, int does, int weight, int burns, int into, int soft){
  sim_does[mat] = does;
  sim_weight[mat] = weight;
  sim_burns[mat] = burns;
  catches[mat] = into;
  sim_soft[mat] = soft;
}

/* A material that catches fire is one of the things to be discovered. */
static void shows(int mat, int seen){ catch_seen[mat] = 1 << seen; }

int sim_init(void){
  sim_news = (struct SimNews*)plat_shared_pages(sizeof(struct SimNews));
  if (!sim_news) return -1;
  for (int i = 0; i < MATS; i++){
    material(i, DOES_NOTHING, 255, 0, FLAME, 40);
    slides[i] = 255;
    fades[i] = 20;
  }
  for (int i = 0; i < HUES; i++) spends[i] = 120;
  spends[HUE_STRONTIUM] = 40;
  spends[HUE_SODIUM] = 200;
  /*        material   does          weight burns into     soft */
  material(AIR,       DOES_NOTHING,  20,   0, FLAME,     0);
  material(SMOKE,     DOES_DRIFT,     8,   0, FLAME,     0);
  material(STEAM,     DOES_DRIFT,     6,   0, FLAME,     0);
  material(FIREDAMP,  DOES_RISE,     10, 250, FLAME,     0);
  material(BLACKDAMP, DOES_RUN,      30,   0, FLAME,     0);
  material(MIASMA,    DOES_RUN,      28,  60, FLAME,     0);
  material(FLAME,     DOES_FLAME,    18,   0, FLAME,     0);
  material(WATER,     DOES_RUN,      70,   0, FLAME,     0);
  material(OIL,       DOES_RUN,      60,  70, FLAME,     0);
  material(TAR,       DOES_RUN,      74,  30, FLAME,     0);
  material(ACID,      DOES_EAT,      72,   0, FLAME,     0);
  material(LAVA,      DOES_LAVA,    120,   0, FLAME,     0);
  material(GLOW,      DOES_RUN,      70,   0, FLAME,     0);
  material(WAX,       DOES_RUN,      64,  24, FLAME,     0);
  material(GLOOM,     DOES_RUN,      26,  90, SMOKE,     0);
  material(SAND,      DOES_FALL,     90,   0, FLAME,    20);
  material(RUBBLE,    DOES_FALL,    100,   0, FLAME,    50);
  material(ASH,       DOES_FALL,     66,   0, FLAME,   200);
  material(COALDUST,  DOES_FALL,     80, 120, FLAME,    90);
  material(SNOW,      DOES_FALL,     62,  90, WATER,    90);
  material(POWDER,    DOES_FALL,     85, 230, FLAME,   120);
  material(SALT,      DOES_FALL,     88,   0, FLAME,    60);
  material(SODIUM,    DOES_FIZZ,     50, 160, FLAME,   200);
  material(SPORE,     DOES_FALL,     22, 200, FLAME,   200);
  material(CINDER,    DOES_GLOWER,   84,   0, FLAME,    90);
  material(ROCK,      DOES_NOTHING, 255,   0, FLAME,    18);
  material(HARDROCK,  DOES_NOTHING, 255,   0, FLAME,     0);
  material(DIRT,      DOES_NOTHING, 255,   0, FLAME,    60);
  material(BRICK,     DOES_NOTHING, 255,   0, FLAME,    14);
  material(WOOD,      DOES_NOTHING, 255,  26, BURNING,  40);
  material(COAL,      DOES_NOTHING, 255,   8, COKE,     20);
  material(ICE,       DOES_NOTHING, 255,  40, WATER,    30);
  material(METAL,     DOES_NOTHING, 255,   0, FLAME,    70);
  material(CRYSTAL,   DOES_NOTHING, 255,   0, FLAME,     6);
  material(GLASS,     DOES_NOTHING, 255,   0, FLAME,     0);
  material(MOSS,      DOES_NOTHING, 255,  70, FLAME,   140);
  material(VINE,      DOES_NOTHING, 255,  90, BURNING, 140);
  material(FUNGUS,    DOES_NOTHING, 255,  40, BURNING, 140);
  material(WEB,       DOES_NOTHING, 255, 240, FLAME,   200);
  material(TALLOW,    DOES_NOTHING, 255,  50, WAX,      60);
  material(OBSIDIAN,  DOES_NOTHING, 255,   0, FLAME,     0);
  material(BURNING,   DOES_BURN,    255,   0, FLAME,   100);
  material(COKE,      DOES_BURN,    255,   0, FLAME,    40);
  material(HOTMETAL,  DOES_CARRY,   255,   0, FLAME,    70);
  material(BEDROCK,   DOES_NOTHING, 255,   0, FLAME,     0);
  material(FUSE,      DOES_NOTHING, 255, 255, BURNING, 200);
  material(ROPE,      DOES_NOTHING, 255,  80, BURNING, 200);
  material(BONE,      DOES_NOTHING, 255,   0, FLAME,    50);
  material(SPIKE,     DOES_NOTHING, 255,   0, FLAME,    20);
  material(WARD,      DOES_NOTHING, 255,   0, FLAME,     0);
  shows(FIREDAMP, SEEN_DAMP);
  shows(POWDER, SEEN_POWDER);
  shows(SNOW, SEEN_THAW);
  shows(ICE, SEEN_THAW);
  shows(COAL, SEEN_COKE);
  shows(TALLOW, SEEN_WAX);
  shows(GLOOM, SEEN_GLOOM);
  shows(MIASMA, SEEN_SWAMP);
  slides[RUBBLE] = 70;
  slides[ASH] = 120;
  slides[SNOW] = 40;
  slides[COALDUST] = 160;
  slides[SALT] = 140;
  fades[SMOKE] = 12;
  fades[STEAM] = 10;
  return 0;
}

int sim_fresh(int mat, unsigned random){
  int r = random >> 16;
  if (mat == AIR) return 0;
  if (mat >= WATER && mat < LIQUID_END) return CELL(mat, COL_LIQUID + ((mat - WATER) << 4) + (r & 8) + r % 7);
  if (mat == FIREDAMP) return CELL(FIREDAMP, COL_FIREDAMP + (r & 1));
  if (mat == SMOKE) return CELL(SMOKE, COL_SMOKE);
  if (mat == STEAM) return CELL(STEAM, COL_STEAM);
  if (mat == BLACKDAMP) return CELL(BLACKDAMP, COL_BLACKDAMP + (r & 15));
  if (mat == MIASMA) return CELL(MIASMA, COL_MIASMA + (r & 15));
  if (mat == SAND) return CELL(SAND, COL_SAND + (r & 7));
  if (mat == RUBBLE) return CELL(RUBBLE, COL_RUBBLE + (r & 7));
  if (mat == ASH) return CELL(ASH, COL_ASH + (r & 3));
  if (mat == COALDUST) return CELL(COALDUST, COL_COALDUST + (r & 3));
  if (mat == SNOW) return CELL(SNOW, COL_SNOW + (r & 3));
  if (mat == POWDER) return CELL(POWDER, COL_POWDER + (r & 3));
  if (mat == SALT) return CELL(SALT, COL_SALT + (r & 3));
  if (mat == SODIUM) return CELL(SODIUM, COL_SODIUM + (r & 3));
  if (mat == SPORE) return CELL(SPORE, COL_SPORE + (r & 3));
  if (mat == OBSIDIAN) return CELL(OBSIDIAN, COL_OBSIDIAN + (r & 7));
  if (mat == COKE) return CELL(COKE, FLAME_COL(HUE_CARBON, EMBER(random)));
  if (mat == FLAME || mat == CINDER || mat == BURNING || mat == HOTMETAL) return CELL(mat, FLAME_COL(HUE_CARBON, 7));
  if (mat == BEDROCK) return CELL(BEDROCK, COL_EDGE);
  if (mat == ICE) return CELL(ICE, COL_SNOW + (r & 3));
  return CELL(mat, COL_CHAR + (r & 7));
}

/* Offsets of the eight neighbours, by number. */
static int side_x[8] = {0, 1, 0, -1, 1, -1, 1, -1};
static int side_y[8] = {-1, 0, 1, 0, -1, -1, 1, 1};

/* The surface of a liquid is a stair of layers, one cell high each. Only the edge of a layer can move, and if it went no
 * farther than REACH, a lake would come to rest as a hill. So it goes down the whole stair at once: along the surface
 * for as long as that does not rise, on a liquid all the way, to the nearest of the lowest places. What falls deeper than
 * two cells is no stair but a waterfall, and is left to fall. */
static int level_drop;               /* how much lower the place is that find_level has found, cells */
static int find_level(unsigned short* p, int s, int weight){
  int far = 0;
  int drop = 0;
  for (int i = 1; i <= LEVEL_REACH; i++){
    p += s;
    if (sim_weight[CELL_MAT(*p)] >= weight) break;
    int below = CELL_MAT(p[WORLD_W]);
    if (sim_weight[below] < weight){
      p += WORLD_W;
      drop++;
      below = CELL_MAT(p[WORLD_W]);
      if (sim_weight[below] < weight){
        p += WORLD_W;
        drop++;
        below = CELL_MAT(p[WORLD_W]);
      }
      if (below < WATER || below >= LIQUID_END) break;
      far = i;
      level_drop = drop;
    } else if (below >= LIQUID_END) break;
  }
  return far;
}

/* The topmost cell of a liquid has left (x, y) for the other side than s. The layer above it may have its edge farther
 * off than what WAKE reaches: that is asked again, as there may be a way down for it now. */
static void wake_edge(unsigned* later, unsigned short* p, int x, int y, int s, int weight){
  p -= WORLD_W;
  for (int i = 2; i <= LEVEL_REACH; i++){
    int mat = CELL_MAT(p[s * i]);
    if (sim_weight[mat] < weight) continue;
    if (mat < LIQUID_END) STAY(later, x + s * i, y - 1);
    return;
  }
}

/* Tell the game that something went off; it does the rest. */
static void report_blast(int x, int y, int force, int hue){
  int n = sim_news->blast_count;
  struct Blast* b = &sim_news->blasts[n & (BLASTS - 1)];
  b->x = x;
  b->y = y;
  b->force = force;
  b->hue = hue;
  sim_news->blast_count = n + 1;
}

/* Gas and powder go up together: one in so many cells that catch fire makes a blow. */
#define BLOWS(random) (((random) & 0x1F0000) == 0)

void sim_powder(int x, int y, int hue, unsigned random){ if (BLOWS(random)) report_blast(x, y, 2, hue); }

/* The cold fire of cryolite: it stills what is wet or hot. */
static int chill(unsigned* later, unsigned short* q, int mat, int x, int y, unsigned random){
  int into = 0;
  int what = 0;
  if (mat == WATER || mat == GLOW){
    into = ICE;
    what = SEEN_FREEZE;
  } else if (mat == LAVA){
    into = OBSIDIAN;
    what = SEEN_STILL;
  } else if (mat == STEAM){
    into = SNOW;
    what = SEEN_SNOW;
  } else if (mat == FLAME) into = AIR;
  else return 0;
  if ((random >> 24) >= 60) return 0;
  if (into != AIR) SAW(what);
  *q = into == ICE ? CELL(ICE, COL_SNOW + (random >> 14 & 3)) : sim_fresh(into, random);
  WAKE(later, x, y);
  return into != AIR;
}

/* In gas a fire does not creep from cell to cell: from each one that catches it leaps on
 * to another, up to so many cells away, with nothing but gases and other flames between.
 * So a gallery full of it goes up within a few steps, and is soon burnt out: such a flame
 * has about half its life behind it from the start. */
#define GAS_LIFE(random) (2 + ((random) >> 18 & 3))
#define LEAP 24                      /* cells */
#define LEAPS 2                      /* from each cell that catches */
static void leap(unsigned* later, int x, int y, int hue, unsigned random){
  ROLL(random);
  int n = random >> 13 & 7;
  int far = 0;
  unsigned short* q = world_cells + (y << WORLD_SHIFT) + x;
  int way = side_x[n] + side_y[n] * WORLD_W;
  if (x < LEAP || y < LEAP || x >= WORLD_W - LEAP || y >= world->height - LEAP) return;
  for (int i = 1; i <= LEAP; i++){
    int mat = CELL_MAT(q[way * i]);
    if (mat >= GAS_END) break;
    if (mat == FIREDAMP) far = i;
  }
  if (!far) return;
  q[way * far] = CELL(FLAME, FLAME_COL(hue, GAS_LIFE(random)));
  WAKE(later, x + side_x[n] * far, y + side_y[n] * far);
  if (BLOWS(random)) report_blast(x, y, 1, hue);
}

/* Fire of a hue touches the cell at (x, y), which holds t: it may catch, melt or
 * boil. Returns 1 if the fire is put out by it. */
static int scorch(unsigned* later, unsigned short* q, int t, int x, int y, int hue, unsigned random){
  int mat = CELL_MAT(t);
  int chance = random >> 24;
  /* Once it is lit in its own hue, be that the cold one, the crust burns on by itself, like paper. */
  if (mat == WARD){
    if (WARD_HUE(CELL_COL(t)) == hue && chance < 150){
      *q = CELL(FLAME, FLAME_COL(hue, 7));
      WAKE(later, x, y);
    }
    return 0;
  }
  if (hue == HUE_CRYOLITE) return chill(later, q, mat, x, y, random);
  if (mat == WATER || mat == GLOW){
    if (hue == HUE_SODIUM && chance < 50){
      report_blast(x, y, 3, hue);
      SAW(SEEN_YELLOW);
    }
    if (hue == HUE_POTASSIUM) SAW(SEEN_UNDER);
    if (chance < (hue == HUE_MAGNESIUM ? 120 : 40)){
      *q = CELL(STEAM, COL_STEAM);
      WAKE(later, x, y);
      sim_news->tally[TALLY_HISS]++;
      SAW(SEEN_STEAM);
    }
    return hue != HUE_POTASSIUM;
  }
  if (mat == BLACKDAMP){
    if (hue != HUE_POTASSIUM) SAW(SEEN_SMOTHER);
    if (chance >= 24) return hue != HUE_POTASSIUM;
    *q = CELL(SMOKE, COL_SMOKE + 2);
    WAKE(later, x, y);
    return 0;
  }
  if (mat == METAL){
    if (hue == HUE_COPPER || (hue == HUE_MAGNESIUM && chance < 40)){
      *q = CELL(HOTMETAL, FLAME_COL(hue, 7));
      WAKE(later, x, y);
      SAW(hue == HUE_COPPER ? SEEN_GREEN : SEEN_MELT);
    }
    return 0;
  }
  if (chance >= sim_burns[mat]) return 0;
  int into = catches[mat];
  if (mat == FIREDAMP) *q = CELL(FLAME, FLAME_COL(hue, GAS_LIFE(random)));
  else if (into == COKE) *q = CELL(COKE, FLAME_COL(hue, EMBER(random)));
  else if (into == FLAME || into == BURNING) *q = CELL(into, FLAME_COL(hue, 7));
  else *q = sim_fresh(into, random);
  WAKE(later, x, y);
  if (catch_seen[mat]) sim_news->seen |= catch_seen[mat];
  if ((mat == FIREDAMP || mat == POWDER) && BLOWS(random)) report_blast(x, y, mat == POWDER ? 2 : 1, hue);
  if (mat == FIREDAMP) for (int i = 0; i < LEAPS; i++) leap(later, x, y, hue, random + i * 0x5000000);
  return 0;
}

int sim_scorch(int x, int y, int hue, unsigned random){
  unsigned short* q = world_cells + (y << WORLD_SHIFT) + x;
  int t = *q;
  return t ? scorch(world_wake[world->now], q, t, x, y, hue, random) : 0;
}

/* Sum up the blocks around everything that will be awake in the next step, which
 * includes all that has changed in this one. */
static void sum_awake(unsigned* map, int x0, int y0, int x1, int y1){
  int words = (x1 - x0) >> 5;
  for (int y = y0 & -BLOCK; y < y1; y += BLOCK){
    unsigned* row = map + (y << WAKE_SHIFT) + (x0 >> 5);
    for (int w = 0; w < words; w++){
      unsigned any = row[w] | row[w + WAKE_W] | row[w + 2 * WAKE_W] | row[w + 3 * WAKE_W];
      int x = x0 + (w << 5);
      while (any){
        int skip = __builtin_ctz(any) & -BLOCK;
        world_sum(x + skip, y, x + skip + BLOCK, y + BLOCK);
        any &= ~(15u << skip);
      }
    }
  }
}

/* What sim_listen has set: words of 32 cells from the left, and rows. */
static int ear_x;
static int ear_y;
#define EAR_WORDS 12                 /* the width of the picture and 32 cells more on either side */
#define EAR_ROWS 300                 /* its height and as much */

void sim_listen(int x, int y){
  ear_x = (x >> 5) - 1;
  ear_y = y - 32;
}

/* A green fire that stays beside metal sends a wave through it now and then, not another
 * as soon as there is room for one: PULSES of 256 times that it touches it. What Wick
 * spits at metal lights it at once (edit.c). */
#define PULSES 6
#define WAITS(cell, hue, random) (CELL_MAT(cell) == METAL && (hue) == HUE_COPPER && ((random) >> 24) >= PULSES)

void sim_step(int x0, int y0, int x1, int y1){
  unsigned* now = world_wake[world->now];
  unsigned* later = world_wake[1 - world->now];
  unsigned random = world->random;
  int tick = world->tick;
  int words = (x1 - x0) >> 5;

  for (int y = y1 - 1; y >= y0; y--){
    int heard = (unsigned)(y - ear_y) < EAR_ROWS;
    unsigned* bits = now + (y << WAKE_SHIFT) + (x0 >> 5);
    int from_left = (y ^ tick) & 1;
    for (int k = 0; k < words; k++){
      int w = from_left ? k : words - 1 - k;
      unsigned awake = bits[w];
      if (!awake) continue;
      int* tally = heard && (unsigned)((x0 >> 5) + w - ear_x) < EAR_WORDS ? sim_news->tally : sim_news->far;
      bits[w] = 0;
      while (awake){
        int bit = from_left ? __builtin_ctz(awake) : 31 - __builtin_clz(awake);
        awake &= ~(1u << bit);
        int x = x0 + (w << 5) + bit;
        unsigned short* p = world_cells + (y << WORLD_SHIFT) + x;
        int c = *p;
        if (!c) continue;
        int mat = CELL_MAT(c);
        int does = sim_does[mat];
        if (does == DOES_NOTHING) continue;
        int weight = sim_weight[mat];
        int dx = 0;                  /* where it goes, if it does */
        int dy = 0;
        int t;                       /* a cell in the way */
        ROLL(random);

        if (does == DOES_FALL || does == DOES_FIZZ || does == DOES_GLOWER){
          if (mat == SPORE && (random & 0x30000)){
            /* Spores float down, and sideways. */
            STAY(later, x, y);
            int s = random & 0x4000 ? 1 : -1;
            if ((random & 0xC0000) == 0 && p[s] == 0 && p[WORLD_W] == 0) dx = s;
          } else {
            if (does == DOES_FIZZ){
              /* Sodium: any water beside it sets it off. */
              int n;
              for (n = 0; n < 4; n++){
                t = CELL_MAT(p[side_x[n] + side_y[n] * WORLD_W]);
                if (t == WATER || t == GLOW) break;
              }
              if (n < 4){
                *p = CELL(FLAME, FLAME_COL(HUE_SODIUM, 7));
                p[side_x[n] + side_y[n] * WORLD_W] = CELL(STEAM, COL_STEAM);
                WAKE(later, x, y);
                SAW(SEEN_FIZZ);
                if ((random >> 24) < 60) report_blast(x, y, 3, HUE_SODIUM);
                continue;
              }
            }
            if (does == DOES_GLOWER){
              /* A cinder loses its glow and sets on fire what it lies on. */
              STAY(later, x, y);
              if ((random >> 24) < 12){
                if ((CELL_COL(c) & 7) == 0){
                  *p = sim_fresh(ASH, random);
                  WAKE(later, x, y);
                  continue;
                }
                c -= 1 << COL_SHIFT;
                *p = c;
              }
              t = p[WORLD_W];
              if (t && scorch(later, p + WORLD_W, t, x, y + 1, COL_HUE(CELL_COL(c)), random)){
                *p = sim_fresh(ASH, random);
                WAKE(later, x, y);
                continue;
              }
            }
            t = p[WORLD_W];
            if (t == 0){
              dy = 1;
              while (dy < FALL_MAX && p[(dy + 1) * WORLD_W] == 0) dy++;
              if (mat == SPORE) dy = 1;
            } else if (sim_weight[CELL_MAT(t)] < weight){
              /* Sinking through a liquid takes its time. */
              if (CELL_MAT(t) >= GAS_END && (random & 0x30000)){
                STAY(later, x, y);
                continue;
              }
              dy = 1;
            } else if ((random >> 24) < slides[mat]){
              int s = random & 0x8000 ? 1 : -1;
              if (sim_weight[CELL_MAT(p[s])] < weight && sim_weight[CELL_MAT(p[WORLD_W + s])] < weight){
                dx = s;
                dy = 1;
              } else if (sim_weight[CELL_MAT(p[-s])] < weight && sim_weight[CELL_MAT(p[WORLD_W - s])] < weight){
                dx = -s;
                dy = 1;
              }
            }
            if (dy) tally[TALLY_GRAIN]++;
          }
        } else if (does == DOES_RUN || does == DOES_EAT || does == DOES_LAVA){
          if (does == DOES_LAVA){
            /* Lava is slow, and does something to whatever it touches. */
            int n;
            int busy = 0;
            for (n = 0; n < 4; n++){
              int nx = x + side_x[n];
              int ny = y + side_y[n];
              unsigned short* q = world_cells + (ny << WORLD_SHIFT) + nx;
              t = *q;
              int tm = CELL_MAT(t);
              if (tm == LAVA || tm == AIR) continue;
              if (tm == WATER || tm == GLOW || tm == SNOW || tm == ICE){
                *q = CELL(STEAM, COL_STEAM);
                *p = sim_fresh(OBSIDIAN, random);
                WAKE(later, nx, ny);
                WAKE(later, x, y);
                tally[TALLY_HISS]++;
                SAW(SEEN_OBSIDIAN);
                busy = 2;
                break;
              }
              if (sim_burns[tm]){
                busy = 1;
                scorch(later, q, t, nx, ny, HUE_CARBON, random);
              }
            }
            if (busy == 2) continue;
            if (random & 0x70000){
              if (busy || p[WORLD_W] == 0 || p[1] == 0 || p[-1] == 0) STAY(later, x, y);
              /* It may not be asked again: what was the topmost cell gives its shine back. */
              if ((CELL_COL(c) & 7) == 7 && CELL_MAT(p[-WORLD_W]) == LAVA) *p = c & ~(7 << COL_SHIFT) | land_vein(x, y) << COL_SHIFT;
              continue;
            }
            tally[TALLY_LAVA]++;
          } else if (does == DOES_EAT){
            int n = (random >> 20) & 3;
            unsigned short* q = p + side_x[n] + side_y[n] * WORLD_W;
            t = *q;
            int soft = sim_soft[CELL_MAT(t)];
            if (soft){
              STAY(later, x, y);
              if ((random >> 24) < soft){
                tally[TALLY_ACID]++;
                SAW(SEEN_ACID);
                *q = random & 0x40000 ? 0 : sim_fresh(MIASMA, random);
                WAKE(later, x + side_x[n], y + side_y[n]);
                if (random & 0x80000){
                  *p = 0;
                  WAKE(later, x, y);
                  continue;
                }
              }
            }
          }
          t = p[WORLD_W];
          if (t == 0){
            dy = 1;
            while (dy < FALL_MAX && p[(dy + 1) * WORLD_W] == 0) dy++;
          } else if (sim_weight[CELL_MAT(t)] < weight){
            dy = 1;
          } else {
            int s = c & WAY ? -1 : 1;
            if (sim_weight[CELL_MAT(p[s])] < weight && sim_weight[CELL_MAT(p[WORLD_W + s])] < weight){
              dx = s;
              dy = 1;
            } else if (sim_weight[CELL_MAT(p[-s])] < weight && sim_weight[CELL_MAT(p[WORLD_W - s])] < weight){
              dx = -s;
              dy = 1;
            } else {
              /* Look along the way it flows for a place to go down. Under
               * pressure from above it goes along even without one. */
              int i;
              int far = 0;
              int pressed = CELL_MAT(p[-WORLD_W]) == mat;
              int levels = !pressed && mat >= WATER && does != DOES_LAVA && CELL_MAT(t) < LIQUID_END;
              if (levels) far = find_level(p, s, weight);
              if (far){
                dx = s * far;
                dy = level_drop;
              } else {
                for (i = 1; i <= REACH; i++){
                  t = p[s * i];
                  if (t != 0 && sim_weight[CELL_MAT(t)] >= weight) break;
                  far = i;
                  if (sim_weight[CELL_MAT(p[WORLD_W + s * i])] < weight) break;
                }
                if (far && ((i <= REACH && far == i) || pressed)) dx = s * far;
              }
              if (!dx){
                /* Try the other way once more before coming to rest. */
                t = p[-s];
                if ((t == 0 || sim_weight[CELL_MAT(t)] < weight) && (pressed || (levels && !far) || (random & 0x70000) == 0)){
                  *p = c ^ WAY;
                  STAY(later, x, y);
                }
              }
            }
          }
          if (mat >= WATER){
            /* The topmost cell of a liquid catches the light. */
            int shade = CELL_COL(c) & 7;
            if (CELL_MAT(p[-WORLD_W]) != mat){
              if (shade != 7){
                c |= 7 << COL_SHIFT;
                *p = c;
              }
            } else if (shade == 7){
              c = (c & ~(7 << COL_SHIFT)) | (mat == LAVA ? land_vein(x, y) : (random >> 18) % 7) << COL_SHIFT;
              *p = c;
            }
            if (dx | dy) tally[TALLY_WATER]++;
            if (dx && does != DOES_LAVA && CELL_MAT(p[-WORLD_W]) < GAS_END) wake_edge(later, p, x, y, dx < 0 ? 1 : -1, weight);
          }
        } else if (does == DOES_RISE){
          t = CELL_MAT(p[-WORLD_W]);
          if (sim_weight[t] > weight && t < LIQUID_END){
            dy = -1;
          } else {
            int s = random & 0x8000 ? 1 : -1;
            int i;
            int far = 0;
            for (i = 1; i <= 4; i++){
              t = CELL_MAT(p[s * i]);
              if (t >= LIQUID_END || sim_weight[t] <= weight) break;
              far = i;
              t = CELL_MAT(p[s * i - WORLD_W]);
              if (t < LIQUID_END && sim_weight[t] > weight) break;
            }
            if (far && (far == i || CELL_MAT(p[WORLD_W]) == mat)) dx = s * far;
          }
        } else if (does == DOES_DRIFT){
          STAY(later, x, y);
          if ((random >> 24) < fades[mat]){
            if ((CELL_COL(c) & 7) == 7){
              int rain = mat == STEAM && (random & 0x30000) == 0;
              *p = rain ? sim_fresh(WATER, random) : 0;
              if (rain) SAW(SEEN_RAIN);
              WAKE(later, x, y);
              continue;
            }
            c += 1 << COL_SHIFT;
            *p = c;
          }
          int s = (int)((random >> 20) & 3) - 1;
          if (s == 2) s = 0;
          t = CELL_MAT(p[s - WORLD_W]);
          if (t < LIQUID_END && sim_weight[t] > weight){
            dx = s;
            dy = -1;
          } else if (s && p[s] == 0){
            dx = s;
          }
        } else if (does == DOES_FLAME){
          int hue = COL_HUE(CELL_COL(c));
          int n = (random >> 20) & 7;
          int nx = x + side_x[n];
          int ny = y + side_y[n];
          unsigned short* q = world_cells + (ny << WORLD_SHIFT) + nx;
          tally[TALLY_FLAME]++;
          STAY(later, x, y);
          t = *q;
          /* In a great fire most neighbours are flames themselves, and those only the cold one touches. */
          if (t && (CELL_MAT(t) != FLAME || hue == HUE_CRYOLITE) && !WAITS(t, hue, random) && scorch(later, q, t, nx, ny, hue, random)){
            *p = 0;
            WAKE(later, x, y);
            continue;
          }
          if ((random >> 12 & 255) < spends[hue]){
            if ((CELL_COL(c) & 7) == 0){
              if (random & 0xE0000) *p = 0;
              else if (hue == HUE_SULPHUR){
                *p = sim_fresh(MIASMA, random);
                SAW(SEEN_SULPHUR);
              }
              else *p = hue == HUE_CRYOLITE ? 0 : CELL(SMOKE, COL_SMOKE);
              WAKE(later, x, y);
              continue;
            }
            c -= 1 << COL_SHIFT;
            *p = c;
          }
          int s = (int)((random >> 17) & 3) - 1;
          if (s == 2) s = 0;
          t = CELL_MAT(p[s - WORLD_W]);
          if (t == AIR || t == SMOKE || t == STEAM){
            dx = s;
            dy = -1;
          }
        } else if (does == DOES_BURN){
          int hue = COL_HUE(CELL_COL(c));
          int n = (random >> 20) & 7;
          int nx = x + side_x[n];
          int ny = y + side_y[n];
          unsigned short* q = world_cells + (ny << WORLD_SHIFT) + nx;
          tally[TALLY_FLAME]++;
          STAY(later, x, y);
          t = *q;
          if (t == 0){
            if (random & 0x18000){
              *q = CELL(FLAME, FLAME_COL(hue, 4 + (random >> 13 & 3)));
              WAKE(later, nx, ny);
            }
          } else if (!WAITS(t, hue, random) && scorch(later, q, t, nx, ny, hue, random)){
            *p = CELL(mat == COKE ? COAL : WOOD, COL_CHAR + (random >> 13 & 7));
            WAKE(later, x, y);
            continue;
          }
          if ((random >> 12 & 1023) < (mat == COKE ? 4 : 14)){
            if ((CELL_COL(c) & 7) == 0){
              *p = random & 0x7000 ? 0 : sim_fresh(ASH, random);
              if (*p) SAW(SEEN_ASH);
              WAKE(later, x, y);
              continue;
            }
            *p = c - (1 << COL_SHIFT);
          }
          continue;
        } else {
          /* Hot metal. Green fire runs along it: whoever has just been lit
           * lights the metal beside it, and glows out behind the wave. */
          int hue = COL_HUE(CELL_COL(c));
          int life = CELL_COL(c) & 7;
          STAY(later, x, y);
          if (hue == HUE_COPPER || CELL_COL(c) < COL_FLAME){
            if (life >= 6){
              for (int n = 0; n < 4; n++){
                unsigned short* q = p + side_x[n] + side_y[n] * WORLD_W;
                t = *q;
                if (CELL_MAT(t) == METAL){
                  *q = CELL(HOTMETAL, FLAME_COL(HUE_COPPER, 7));
                  WAKE(later, x + side_x[n], y + side_y[n]);
                } else if (t && life == 6){
                  scorch(later, q, t, x + side_x[n], y + side_y[n], HUE_COPPER, random);
                }
              }
            }
            /* It does the metal no harm. Behind the front only here and there a spark goes on
             * to glow; the rest is as dark as char, and all of it cannot be lit again before
             * its eight steps are over. This time must be the same everywhere: where a wave
             * finds some metal rested and some not, its end curls up, and it runs in circles
             * for ever. */
            if (life == 0) *p = land_cell(METAL, x, y);
            else if (life == 6 && random & 0x700000) *p = CELL(HOTMETAL, COL_CHAR + 5);
            else *p = c - (1 << COL_SHIFT);
            WAKE(later, x, y);
            continue;
          }
          int n = (random >> 20) & 3;
          unsigned short* q = p + side_x[n] + side_y[n] * WORLD_W;
          t = *q;
          if (t) scorch(later, q, t, x + side_x[n], y + side_y[n], HUE_CARBON, random);
          if ((random >> 12 & 255) < 10){
            if (life == 0){
              *p = CELL(METAL, COL_CHAR + 4 + (random >> 13 & 3));
              SAW(SEEN_CAST);
              WAKE(later, x, y);
              continue;
            }
            c -= 1 << COL_SHIFT;
            *p = c;
          }
          /* Soft metal drips. */
          if (life >= 4 && p[WORLD_W] == 0) dy = 1;
        }

        if (dx | dy){
          unsigned short* q = p + dx + dy * WORLD_W;
          int nx = x + dx;
          int ny = y + dy;
          t = *q;
          *p = t;
          /* The veins of molten metal hang on places: a cell that carried its shade
           * along would be a grain of sand in them. */
          if (does == DOES_LAVA) c = c & ~(7 << COL_SHIFT) | land_vein(nx, ny) << COL_SHIFT;
          if (dy < 0) now[(ny << WAKE_SHIFT) + (nx >> 5)] &= ~(1u << (nx & 31));
          if (t == 0){
            /* What flies through air by itself need not wake that. */
            *q = 0;
            if (ALONE(p)) STAY(later, x, y);
            else WAKE(later, x, y);
            if (ALONE(q)) STAY(later, nx, ny);
            else WAKE(later, nx, ny);
            *q = c;
            continue;
          }
          *q = c;
          WAKE(later, x, y);
          WAKE(later, nx, ny);
        }
      }
    }
  }
  world->random = random;
  world->tick = tick + 1;
  world->now = 1 - world->now;
  sum_awake(later, x0, y0, x1, y1);
}
