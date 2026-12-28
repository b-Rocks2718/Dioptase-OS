/* Water that runs and sand that slides.
 *
 * Water: between every two neighbouring cells lies a gate, and what runs through it has a weight of its own: a
 * difference of level speeds it up, friction slows it down, and more than half of what stands in a cell cannot leave
 * it in one step. That is all there is; that a ditch becomes a river, that a lake finds the lowest place of its rim,
 * that a flood runs ahead with a steep front and sloshes back in a basin follows from it. A cell keeps the gates on
 * its eastern and its northern side (g_flow).
 *
 * Only cells that are awake are looked at: a bit for each, in blocks of 32 x 32 like the maps, so that whoever works
 * through a block stays on a few pages. A cell from which nothing runs falls asleep at once; whoever moves water wakes the
 * neighbours. When nothing has changed anywhere for some seconds, because every river has found its bed, all of it rests as
 * it is, and what is seen of it goes on running.
 *
 * Sand: a cell that stands higher over a neighbour than its cover can hold gives a part of the difference away.
 *
 * Heights are counted in 1/32 m; so little water that it would be less than one unit a step gets through by turns
 * (`drip`), so that the thinnest rivulet runs. */
#include "water.h"
#include "day.h"
#include "plat.h"

unsigned char* g_from;
unsigned* g_flow;
struct Spring g_spring[SPRINGS_MAX];
int g_springs;
int g_springs_stage;
int g_arrived[16];
int g_sea_goal;
int g_lava;
static int slow;                     /* omit one physics beat out of three in the Caldera */
int g_wet_cells;
int g_sliding_cells;

/* The blocks with cells that are awake, and a word for each row of them: this step's and the next one's. */
static unsigned* bits[2];
static unsigned short* list[2];
static int lists[2];
static unsigned char* listed;        /* by block: it stands in the next step's list */
static int third;                    /* how many beats this step has taken, */
static int done;                     /* and how many blocks of the list have had their turn, first with their gates, */
static int ran;                      /* then with what runs through them */
static int tide;                     /* 1: the sea has had its turn in this step */
static int calm;                     /* steps since anything has been seen to change */
static int rests;                    /* 1: nothing is worked out at all */
#define CALM_MOST 50
#define WORK_MOST 2600               /* cells a beat: with more of them the water's clock goes slower */

#define LIST_MAX 65536
static unsigned* loose[2];
static int nloose;
/* A byte for each cell with two bits: it stands in the list of the sand; it is coming up (forge.c). */
static unsigned char* state;
unsigned short* g_loose;
unsigned char* g_rising;
#define IN_LOOSE 2
/* How each cell's water stands in the picture: 128 if there is any, with the last seven bits of its depth. */
static unsigned char* shown;
#define SHOWN(w) ((w) ? (w) & 127 | 128 : 0)

static int steps;
/* 0..15 in an order that spreads small amounts evenly over the steps. */
static unsigned char drips[16] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};

/* Where something has moved the picture changes: gathered in rectangles within blocks of 8 x 8 cells, those in which the
 * ground has moved apart from those in which only water has. */
#define SEEN_MAX 1500
/* A block of 8 by 8 cells in which something has moved since the last time it was shown, and the part of it that has.
 * */
struct Seen {
  int block;
  unsigned char x0;                  /* in the block, inclusive */
  unsigned char y0;
  unsigned char x1;
  unsigned char y1;
  int ground;                        /* 1: not only water has moved */
};
static struct Seen seen[SEEN_MAX];
static unsigned short* block_seen;   /* by block: its place in the list, plus one */
static int nseen;

/* Tell the picture. */
static void show(void){
  for (int k = 0; k < nseen; ++k){
    struct Seen* s = &seen[k];
    int x = (s->block & 255) << 3, y = (s->block >> 8) << 3;
    if (s->ground) land_changed(x + s->x0, y + s->y0, x + s->x1, y + s->y1);
    else water_changed(x + s->x0, y + s->y0, x + s->x1, y + s->y1);
    block_seen[s->block] = 0;
  }
  nseen = 0;
}

/* A cell has changed; `ground`: not only its water. The block is told once, by show. */
static void see(int x, int y, int ground){
  int b = (y >> 3) << 8 | x >> 3;
  struct Seen* s;
  x &= 7;
  y &= 7;
  if (!block_seen[b]){
    if (nseen == SEEN_MAX) show();
    s = &seen[nseen++];
    block_seen[b] = (unsigned short)nseen;
    s->block = b;
    s->x0 = s->x1 = (unsigned char)x;
    s->y0 = s->y1 = (unsigned char)y;
    s->ground = ground;
    return;
  }
  s = &seen[block_seen[b] - 1];
  if (x < s->x0) s->x0 = (unsigned char)x;
  if (x > s->x1) s->x1 = (unsigned char)x;
  if (y < s->y0) s->y0 = (unsigned char)y;
  if (y > s->y1) s->y1 = (unsigned char)y;
  s->ground |= ground;
}

int water_init(void){
  g_from = (unsigned char*)plat_shared_pages(LAND_CELLS);
  g_flow = (unsigned*)plat_shared_pages(LAND_CELLS * 4);
  state = (unsigned char*)plat_shared_pages(LAND_CELLS);
  g_rising = state;
  shown = (unsigned char*)plat_shared_pages(LAND_CELLS);
  block_seen = (unsigned short*)plat_shared_pages(65536 * 2);
  g_loose = (unsigned short*)plat_shared_pages(LAND_CELLS * 2);
  listed = (unsigned char*)plat_shared_pages(4096);
  for (int i = 0; i < 2; ++i){
    bits[i] = (unsigned*)plat_shared_pages(4096 * 32 * 4);
    list[i] = (unsigned short*)plat_shared_pages(4096 * 2);
    loose[i] = (unsigned*)plat_shared_pages(LIST_MAX * 4);
  }
  return g_from && g_flow && state && g_loose && shown && block_seen && listed && bits[1] && list[1] && loose[1] ? 0 : -1;
}

static unsigned char sea_in[4096];   /* by block: 1 if there is sea in it */
void water_open(void){
  slow = 0;
  g_lava = g_biome == BIOME_CALDERA;
  /* Nobody is awake from the land that was here before. */
  for (int i = 0; i < 2; ++i){
    for (int k = 0; k < lists[i]; ++k) for (int r = 0; r < 32; ++r) bits[i][(list[i][k] << 5) + r] = 0;
    lists[i] = 0;
  }
  for (int b = 0; b < 4096; ++b) listed[b] = 0;
  for (int k = 0; k < nloose; ++k) state[LAND_AT(loose[0][k] & 65535, loose[0][k] >> 16)] = 0;
  third = 0;
  done = 0;
  ran = 0;
  tide = 0;
  nloose = 0;
  calm = 0;
  rests = 0;
  g_sea_goal = g_sea;
  for (int b = 0; b < 4096; ++b){
    sea_in[b] = 0;
    for (int i = b << 10; i < (b + 1) << 10; ++i){
      int w = g_water[i];
      if (!w){
        shown[i] = 0;
        continue;
      }
      if (!g_from[i]) g_from[i] = g_ground[i] + w <= g_sea + 2 ? FROM_SEA : FROM_POND;
      if (g_from[i] == FROM_SEA) sea_in[b] = 1;
      shown[i] = (unsigned char)SHOWN(w);
    }
  }
}

/* A cell is awake in the next step. */
static void rouse(int x, int y){
  if ((unsigned)x > LAND_LAST || (unsigned)y > LAND_LAST) return;
  int b = (y >> 5) * 64 + (x >> 5);
  if (!listed[b]){
    listed[b] = 1;
    list[1][lists[1]++] = (unsigned short)b;
  }
  bits[1][(b << 5) + (y & 31)] |= 1u << (x & 31);
}

/* A cell and those whose gates lead to it. */
static void rouse_round(int x, int y){
  rouse(x, y);
  rouse(x - 1, y);
  rouse(x, y - 1);
}

void water_wake(int x0, int y0, int x1, int y1){
  x0 = fx_clamp(x0 - 1, 0, LAND_LAST);
  y0 = fx_clamp(y0 - 1, 0, LAND_LAST);
  x1 = fx_clamp(x1 + 1, 0, LAND_LAST);
  y1 = fx_clamp(y1 + 1, 0, LAND_LAST);
  int any = 0;
  for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) if (g_water[LAND_AT(x, y)]){
    rouse_round(x, y);
    any = 1;
  }
  if (any) calm = rests = 0;
}

/* What runs through a gate in this step. `a`, `b`: the two cells, a west or south of b; `f`: what ran before. */
static int gate(int a, int b, int f){
  int wa = g_water[a], wb = g_water[b];
  if (!(wa | wb) || (g_from[a] >= FROM_HELD && g_from[b] >= FROM_HELD)) return 0;
  int ga = g_ground[a], gb = g_ground[b];
  int d = ga + wa - gb - wb;
  /* Friction: a thirty-second, more in shallow water. */
  int shallow = f > 0 ? wa : wb;
  f -= shallow > 24 ? f >> 5 : f >> 3;
  f += d * 4;
  if (d < 2 && d > -2 && f < 24 && f > -24) return 0;
  if (f > 0){
    if (ga + wa <= gb) return 0;     /* lower than the sill */
    return f > wa * 8 ? wa * 8 : f;
  }
  if (gb + wb <= ga) return 0;
  return f < -wb * 8 ? -wb * 8 : f;
}

/* Whose water it is when `from` runs into a cell where `there` has stood. */
static int mixed(int there, int from){
  if (from >= FROM_HELD) from = FROM_POND;     /* what runs out of the sea or the harbour is nobody's */
  if (!from || there >= FROM_HELD) return there;
  if (!there) return from;
  if (there < FROM_POND && from < FROM_POND) return there | from;
  return there < from ? there : from;          /* one of the five is still in it */
}

/* Let t units run from cell a to cell b; how many it were. */
static int run(int a, int b, int t){
  int from = g_from[a];
  if (from < FROM_HELD){
    if (t > g_water[a]) t = g_water[a];
    if (t <= 0) return 0;
    g_water[a] = (unsigned short)(g_water[a] - t);
  }
  if (g_from[b] >= FROM_HELD){       /* the sea takes everything */
    if (g_from[b] == FROM_HELD && from < FROM_POND) for (int n = 1; n <= 5; ++n) if (from & FROM_WATER(n)) g_arrived[n] = fx_min(g_arrived[n] + t, 1 << 28);
    return t;
  }
  int into = t;
  if (g_damp[b] < 240){
    /* Dry sand drinks first. */
    int drink = into > 3 ? 1 + (into >> 5) : 0;
    g_damp[b] = (unsigned char)fx_min(255, g_damp[b] + 12 + drink * 6);
    into -= drink;
  }
  /* What a dry cell once held does not count. */
  if (!g_water[b]) g_dirty[b >> 10] = 1;
  g_from[b] = (unsigned char)mixed(g_water[b] ? g_from[b] : FROM_NOBODY, from);
  g_water[b] = (unsigned short)(g_water[b] + into);
  return t;
}

/* The sea comes nearer to its goal: every cell of it stands higher, and where it meets lower land the land wakes. Blocks
 * with sea in them are visited by turns, some a step; after each round the level goes on by SEA_RISE. That the picture
 * learns of the new height of open water a little later (with the light, relief.c) is not seen. */
#define SEA_BLOCKS 14                /* a step */
#define SEA_RISE 12
static int sea_block;
static int sea_rounds;               /* to go after the level has arrived, so that all of it stands even */

/* Whether the sea stands in a cell beside this one. */
static int by_the_sea(int x, int y){
  return (x && g_from[LAND_AT(x - 1, y)] == FROM_SEA) || (x < LAND_LAST && g_from[LAND_AT(x + 1, y)] == FROM_SEA) ||
         (y && g_from[LAND_AT(x, y - 1)] == FROM_SEA) || (y < LAND_LAST && g_from[LAND_AT(x, y + 1)] == FROM_SEA);
}

/* One block of 32 by 32 cells: the sea's cells get its height, and lower land beside them becomes sea. */
static void sea_visit(int block){
  int x0 = (block & 63) << 5, y0 = (block >> 6) << 5;
  int edge = 0;
  for (int y = y0; y < y0 + 32; ++y) for (int x = x0; x < x0 + 32; ++x){
    int i = LAND_AT(x, y);
    int g = g_ground[i];
    if (g_from[i] == FROM_SEA){
      if (g < g_sea) g_water[i] = (unsigned short)(g_sea - g);
      else {
        g_water[i] = 0;
        g_from[i] = FROM_NOBODY;
        see(x, y, 0);
      }
      edge = 1;
      continue;
    }
    if (g >= g_sea || g_from[i] == FROM_HELD) continue;
    if (!by_the_sea(x, y)) continue;
    /* Lower than the sea and beside it. Ground up to four metres under it the sea simply takes; into anything deeper it runs,
     * and once it stands as high there that is the sea, too. */
    if (g >= g_sea - 128 || g + g_water[i] >= g_sea - 6){
      g_from[i] = FROM_SEA;
      g_water[i] = (unsigned short)(g_sea - g);
      g_flow[i] = 0;
      g_damp[i] = 255;
      edge = 1;
      see(x, y, 0);
    } else {
      rouse_round(x, y);
      calm = rests = 0;
    }
  }
  if (!edge) return;
  sea_in[block] = 1;
  if (x0) sea_in[block - 1] |= 1;
  if (x0 < 2016) sea_in[block + 1] |= 1;
  if (y0) sea_in[block - 64] |= 1;
  if (y0 < 2016) sea_in[block + 64] |= 1;
}

/* Some blocks a beat. When all have had their turn the sea rises or falls by a step, and after the last one it goes
 * round for a while longer, until everything stands level. */
static void sea_step(void){
  if (g_sea == g_sea_goal && !sea_rounds) return;
  calm = 0;
  for (int n = 0; n < SEA_BLOCKS;){
    if (sea_in[sea_block]){
      sea_visit(sea_block);
      ++n;
    }
    if (++sea_block == 4096){
      sea_block = 0;
      if (g_sea == g_sea_goal) --sea_rounds;
      else {
        g_sea = fx_toward(g_sea, g_sea_goal, SEA_RISE);
        sea_rounds = 24;
      }
      return;
    }
  }
}

/* Whether a spring gives water now. */
static int gives(struct Spring* s){
  int middle = land_at(s->x, s->y);
  return s->stage <= g_springs_stage && !(s->level && g_ground[middle] + g_water[middle] >= s->level);
}

/* Whether one of them has something to do although everything rests: a lake whose level has fallen. */
static int springs_open(void){
  for (int k = 0; k < g_springs; ++k) if (g_spring[k].level && gives(&g_spring[k])) return 1;
  return 0;
}

/* Water comes out of the ground. */
static void springs(void){
  for (int k = 0; k < g_springs; ++k){
    struct Spring* s = &g_spring[k];
    if (!gives(s)) continue;
    for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i){
      int at = land_at(s->x + i, s->y + j);
      g_water[at] = (unsigned short)(g_water[at] + s->rate);
      g_from[at] = (unsigned char)mixed(g_from[at], s->from <= 5 ? FROM_WATER(s->from) : FROM_POND);
      rouse_round(s->x + i, s->y + j);
    }
  }
}

/* A cell's water stands otherwise than in the picture: that is told at once if one could see it, else the blocks have their
 * turns. A river that has found its bed trembles a little, and costs nothing by that. */
static void tell(int x, int y, int i){
  int was = shown[i], is = SHOWN(g_water[i]);
  if (was && is){
    int d = ((is - was) << 25) >> 25;
    if (d < 3 && d > -3){
      if ((x >> 3) + (y >> 3) * 3 + steps & 15) return;
    } else calm = 0;
  } else if ((was | is) & 120) calm = 0;     /* films at the banks come and go for ever */
  shown[i] = (unsigned char)is;
  g_dirty[i >> 10] = 1;
  see(x, y, 0);
}

/* What will run through the gates of the cells of a block that are awake, from the levels as they are now. How many. */
static int gates(int b){
  int base = b << 10, x0 = (b & 63) << 5, y0 = (b >> 6) << 5, n = 0;
  for (int r = 0; r < 32; ++r){
    unsigned row = bits[0][(b << 5) + r];
    int i = base + (r << 5);
    for (int c = 0; row; ++c, ++i, row >>= 1){
      if (!(row & 1)) continue;
      ++n;
      int w = g_water[i];
      if (SHOWN(w) != shown[i]) tell(x0 + c, y0 + r, i);
      int e = c != 31 ? i + 1 : x0 == LAND_SIZE - 32 ? i : i + 1024 - 31;
      int u = r != 31 ? i + 32 : y0 == LAND_SIZE - 32 ? i : i + 65536 - 992;
      unsigned f = g_flow[i];
      if (!w && !g_water[e] && !g_water[u]){
        g_flow[i] = 0;
        continue;
      }
      int fe = gate(i, e, (int)f >> 16), fn = gate(i, u, (int)(f << 16) >> 16);
      g_flow[i] = (unsigned)fe << 16 | (unsigned)(fn & 65535);
    }
  }
  return n;
}

/* Let it run in a block. */
static int runs(int b, int drip){
  int base = b << 10, x0 = (b & 63) << 5, y0 = (b >> 6) << 5, n = 0;
  int up = steps & 1;                /* by turns from below and from above, so that no side is served first for ever */
  for (int k = 0; k < 32; ++k){
    int r = up ? 31 - k : k;
    unsigned row = bits[0][(b << 5) + r];
    bits[0][(b << 5) + r] = 0;
    int i = base + (r << 5);
    for (int c = 0; row; ++c, ++i, row >>= 1){
      if (!(row & 1)) continue;
      ++n;
      unsigned f = g_flow[i];
      int x = x0 + c, y = y0 + r;
      if (!f){
        /* Nothing runs. A film of water dries up; anything else may sleep. */
        int w = g_water[i];
        if (w && w < 6 && g_from[i] < FROM_HELD){
          if (!(steps & 7)) g_water[i] = (unsigned short)(w - 1);
          if (w == 1 && !g_water[i]) g_from[i] = FROM_NOBODY;
          rouse(x, y);
        }
        continue;
      }
      int fe = (int)f >> 16, fn = (int)(f << 16) >> 16, te = 0, tn = 0;
      if (fe){
        int e = c != 31 ? i + 1 : i + 1024 - 31;
        te = fe > 0 ? run(i, e, (fe + drip) >> 4) : run(e, i, (drip - fe) >> 4);
      }
      if (fn){
        int u = r != 31 ? i + 32 : i + 65536 - 992;
        tn = fn > 0 ? run(i, u, (fn + drip) >> 4) : run(u, i, (drip - fn) >> 4);
      }
      if (c && c < 31 && r && r < 31 && listed[b]){
        unsigned* to = bits[1] + (b << 5) + r;
        to[0] |= (te ? 7u : 3u) << (c - 1);
        to[-1] |= (te ? 3u : 1u) << c;
        if (tn) to[1] |= 3u << (c - 1);
        continue;
      }
      rouse_round(x, y);
      if (te) rouse_round(x + 1, y);
      if (tn) rouse_round(x, y + 1);
    }
  }
  return n;
}

/* First all gates, from levels that do not change meanwhile; then the water runs. That takes three beats, or more if there is
 * very much of it. */
void water_beat(void){
  g_lava = g_biome == BIOME_CALDERA;
  if (g_lava && ++slow == 3){ slow = 0; return; }
  if (rests && !lists[1]){
    if (g_sea != g_sea_goal || sea_rounds) rests = 0;
    if (nseen) show();
    if (!springs_open()) return;
    rests = 0;
  }
  int work = 0;
  ++third;
  /* An even share of the work for each of the three beats: running counts half as much again. */
  int share = fx_min(g_wet_cells * 5 / 6 + 64, WORK_MOST);
  while (done < lists[0] && work < share) work += gates(list[0][done++]);
  if (done == lists[0] && work < share){
    int drip = drips[steps & 15];
    if (!tide) sea_step();
    tide = 1;
    while (ran < lists[0] && work < share) work += runs(list[0][ran++], drip) * 3 >> 1;
    if (ran == lists[0] && third >= 3){
      springs();
      int cells = 0;
      for (int k = 0; k < lists[1]; ++k){
        int b = list[1][k];
        listed[b] = 0;
        for (int r = b << 5; r < (b << 5) + 32; ++r) for (unsigned w = bits[1][r]; w; w &= w - 1) ++cells;
      }
      g_wet_cells = cells;
      unsigned* p = bits[0];
      bits[0] = bits[1];
      bits[1] = p;
      unsigned short* q = list[0];
      list[0] = list[1];
      list[1] = q;
      lists[0] = lists[1];
      lists[1] = 0;
      done = 0;
      ran = 0;
      tide = 0;
      third = 0;
      ++steps;
      if (++calm > CALM_MOST){
        /* Every river has found its bed. */
        rests = 1;
        for (int k = 0; k < lists[0]; ++k) for (int r = 0; r < 32; ++r) bits[0][(list[0][k] << 5) + r] = 0;
        lists[0] = 0;
        g_wet_cells = 0;
      }
    }
  }
  if (nseen) show();
}

/* ---- Sand ---- */

static void loosen(int x, int y, unsigned* list, int* n){
  if ((unsigned)x > LAND_LAST || (unsigned)y > LAND_LAST) return;
  int i = LAND_AT(x, y);
  if (state[i] & IN_LOOSE || *n >= LIST_MAX) return;
  state[i] |= IN_LOOSE;
  list[(*n)++] = (unsigned)(y << 16 | x);
}

void sand_wake(int x0, int y0, int x1, int y1){
  for (int y = y0 - 1; y <= y1 + 1; ++y) for (int x = x0 - 1; x <= x1 + 1; ++x) loosen(x, y, loose[0], &nloose);
}

void sand_step(void){
  unsigned* now = loose[0];
  unsigned* next = loose[1];
  int n = 0;
  for (int k = 0; k < nloose; ++k){
    int x = (int)(now[k] & 65535), y = (int)(now[k] >> 16);
    int i = LAND_AT(x, y);
    int cover = g_cover[i];
    int steep = g_covers[cover].steep;
    int moved = 0;
    state[i] &= ~IN_LOOSE;
    if (steep == 255 || !g_loose[i]) continue;
    /* 1/64 of a rise over 4 m, in 1/32 m: twice the number; wet sand holds better. */
    int most = steep * 2;
    if (g_damp[i] > 128 && !g_water[i]) most += most >> 1;
    for (int d = 0; d < 4; ++d){
      int xx = x + (d == 0) - (d == 1), yy = y + (d == 2) - (d == 3);
      if ((unsigned)xx > LAND_LAST || (unsigned)yy > LAND_LAST) continue;
      int j = LAND_AT(xx, yy);
      int over = g_ground[i] - g_ground[j] - most;
      if (over <= 0) continue;
      int m = (over >> 2) + 1;
      if (m > 48) m = 48;
      if (m > g_loose[i]) m = g_loose[i];
      if (!m) break;
      g_ground[i] = (unsigned short)(g_ground[i] - m);
      g_ground[j] = (unsigned short)(g_ground[j] + m);
      if (g_covers[g_cover[j]].ways & CUTS) g_cover[j] = (unsigned char)cover;
      g_loose[i] = (unsigned short)(g_loose[i] - m);
      g_loose[j] = (unsigned short)fx_min(g_loose[j] + m, 65000);
      moved = 1;
      g_dirty[j >> 10] = 1;
      see(xx, yy, 1);
      loosen(xx, yy, next, &n);
      if (g_water[j]) rouse_round(xx, yy), calm = rests = 0;
    }
    if (moved){
      see(x, y, 1);
      g_dirty[i >> 10] = 1;
      loosen(x, y, next, &n);
      loosen(x + 1, y, next, &n);
      loosen(x - 1, y, next, &n);
      loosen(x, y + 1, next, &n);
      loosen(x, y - 1, next, &n);
      if (g_water[i]) rouse_round(x, y), calm = rests = 0;
    }
  }
  g_sliding_cells = nloose;
  nloose = n;
  loose[0] = next;
  loose[1] = now;
  show();
}

void water_near(int x, int y, struct Rush* r){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int sum = 0, best = 0, bx = cx, by = cy;
  for (int j = -24; j <= 24; j += 3) for (int i = -24; i <= 24; i += 3){
    int at = land_at(cx + i, cy + j);
    unsigned f = g_flow[at];
    if (!f || !g_water[at]) continue;
    int run = fx_abs((int)f >> 16) + fx_abs((int)(f << 16) >> 16);
    int near = 64 - fx_abs(i) - fx_abs(j);
    int fast = run * 4 / (g_water[at] + 8);
    sum += (run >> 3) * near >> 6;
    if (fast * near > best){
      best = fast * near;
      bx = cx + i;
      by = cy + j;
    }
  }
  r->much = fx_min(sum >> 4, 255);
  r->fast = fx_min(best >> 5, 255);
  r->x = (bx << CELL_SHIFT) + M(2);
  r->y = (by << CELL_SHIFT) + M(2);
}
