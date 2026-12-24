/* Changes to the world; see edit.h. Runs in the simulation's process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "land.h"
#include "edit.h"

unsigned char edit_hard[MATS];
struct EditNews* edit_news;

/* Random numbers of this process, apart from the simulation's own. */
static unsigned dice = 99;

/* The next of them, 32 bits; the upper ones are the better ones. */
static unsigned roll(void){
  dice = dice * 1664525u + 1013904223u;
  return dice;
}

int edit_init(void){
  edit_news = (struct EditNews*)plat_shared_pages(sizeof(struct EditNews));
  if (!edit_news) return -1;
  for (int i = 0; i < MATS; i++) edit_hard[i] = i < LOOSE_END ? 1 : 60;
  edit_hard[AIR] = 255;
  edit_hard[HARDROCK] = 230;
  edit_hard[DIRT] = 28;
  edit_hard[BRICK] = 84;
  edit_hard[WOOD] = 40;
  edit_hard[COAL] = 46;
  edit_hard[ICE] = 34;
  edit_hard[METAL] = 150;
  edit_hard[CRYSTAL] = 110;
  edit_hard[GLASS] = 16;
  edit_hard[MOSS] = 8;
  edit_hard[VINE] = 10;
  edit_hard[FUNGUS] = 14;
  edit_hard[WEB] = 4;
  edit_hard[TALLOW] = 20;
  edit_hard[OBSIDIAN] = 120;
  edit_hard[BURNING] = 20;
  edit_hard[COKE] = 40;
  edit_hard[HOTMETAL] = 90;
  edit_hard[BEDROCK] = 255;
  edit_hard[FUSE] = 4;
  edit_hard[ROPE] = 10;
  edit_hard[BONE] = 36;
  edit_hard[SPIKE] = 50;
  edit_hard[WARD] = 255;
  return 0;
}

/* Write a cell and bring its block up to date, but let everything around sleep. */
static void put(int x, int y, int cell){
  unsigned short* p = world_cells + (y << WORLD_SHIFT) + x;
  world_blocks[(y >> BLOCK_SHIFT << BLOCKS_SHIFT) + (x >> BLOCK_SHIFT)] += world_gives[cell >> COL_SHIFT] - world_gives[*p >> COL_SHIFT];
  *p = cell;
}

/* Write a cell and wake its surroundings. */
static void set(int x, int y, int cell){
  if (x < WORLD_RIM || y < WORLD_RIM || x >= WORLD_W - WORLD_RIM || y >= world->height - WORLD_RIM) return;
  put(x, y, cell);
  world_touch(x, y);
}

/* A cell flies off, away from (from_x, from_y); see spark_debris. */
static void tear(int x, int y, int from_x, int from_y, int cell){
  int n = edit_news->debris_count;
  struct Rubbish* d = &edit_news->debris[n & (DEBRIS - 1)];
  d->x = x;
  d->y = y;
  d->from_x = from_x;
  d->from_y = from_y;
  d->cell = cell;
  edit_news->debris_count = n + 1;
}

/* Is there room for a material where another one is? See EDIT_LAY. */
static int gives_way(int mat, int to){
  if (mat == BEDROCK) return 0;
  if (to == AIR) return mat != AIR;
  if (to >= LOOSE_END) return mat < LOOSE_END;
  return mat < GAS_END && mat != to;
}

/* One cell of a round edit; d2 is its squared distance from the middle. */
static void one(struct Edit* e, int x, int y, int d2){
  unsigned r = roll();
  int c = world_cells[(y << WORLD_SHIFT) + x];
  int mat = CELL_MAT(c);
  if (e->kind == EDIT_POUR){
    if (mat == AIR && (int)(r >> 24) < e->b) set(x, y, sim_fresh(e->a, r << 8));
  } else if (e->kind == EDIT_LAY){
    /* What glows has no painted colours. */
    int glows = e->a >= BURNING && e->a <= HOTMETAL;
    if ((int)(r >> 24) < e->b && gives_way(mat, e->a)) set(x, y, glows ? sim_fresh(e->a, r << 8) : land_cell(e->a, x, y));
  } else if (e->kind == EDIT_FIRE){
    if ((int)(r >> 24) >= e->b) return;
    if (mat == AIR) set(x, y, CELL(FLAME, FLAME_COL(e->a, 3 + (r >> 13 & 3))));
    else sim_scorch(x, y, e->a, r << 8 | 0x1F0000);
  } else if (e->kind == EDIT_BLAST){
    if (mat == AIR){
      if ((r >> 24) < 60) set(x, y, CELL(FLAME, FLAME_COL(e->b, 3 + (r >> 13 & 3))));
      return;
    }
    int force = e->a - e->a * d2 / (e->r * e->r + 1);
    int hard = edit_hard[mat];
    if (hard > force || hard == 255){
      /* What does not break may catch fire. */
      if ((r >> 24) < 90) sim_scorch(x, y, e->b, r << 8 | 0x1F0000);
      return;
    }
    if (mat == POWDER || mat == FIREDAMP || mat == OIL || mat == COALDUST){
      set(x, y, CELL(FLAME, FLAME_COL(e->b, 7)));
      if (mat == POWDER) sim_powder(x, y, e->b, r);
      return;
    }
    if (mat == FUSE){
      /* A blast lights a fuse and does not cut it off. */
      set(x, y, CELL(BURNING, FLAME_COL(e->b, 7)));
      return;
    }
    if ((r >> 24) < 40 && mat >= GAS_END) tear(x, y, e->x, e->y, c);
    set(x, y, (r >> 14 & 7) == 0 ? CELL(FLAME, FLAME_COL(e->b, 5)) : 0);
  } else if (e->kind == EDIT_CLEAR){
    if (mat != AIR && mat < LOOSE_END) set(x, y, 0);
  } else if (e->kind == EDIT_DIG){
    if (mat < LIQUID_END) return;
    if (mat >= LOOSE_END && edit_hard[mat] > edit_hard[DIRT]) return;
    if ((r >> 24) < 90) tear(x, y, e->x + e->a, e->y + e->b, c);
    set(x, y, 0);
  } else if (e->kind == EDIT_TURN){
    if (mat == e->a) set(x, y, sim_fresh(e->b, r << 8));
  } else if (e->kind == EDIT_CRUMBLE){
    /* Splinters that have not caught fire yet hang on what glows beside them. */
    int above = CELL_MAT(world_at(x, y - 1));
    int holds = (mat == WOOD || mat == COAL) && (CELL_MAT(world_at(x - 1, y)) < LOOSE_END || CELL_MAT(world_at(x + 1, y)) < LOOSE_END || above == BURNING || above == COKE);
    int glows = mat == BURNING || mat == COKE;
    if (!glows && !holds) return;
    if ((r >> 24) < 50) tear(x, y, e->x, e->y, c);
    /* Only what glows has a hue to leave behind; the colours of wood are not those of fire. */
    set(x, y, glows && (r >> 14 & 3) == 0 ? CELL(FLAME, FLAME_COL(COL_HUE(CELL_COL(c)), 4)) : 0);
  } else if (e->kind == EDIT_KINDLE){
    if (sim_burns[mat] && mat >= LOOSE_END && (int)(r >> 24) < e->b) set(x, y, CELL(mat == COAL ? COKE : BURNING, FLAME_COL(e->a, 3)));
  } else if (e->kind == EDIT_SWEEP){
    if (mat < LIQUID_END || mat >= LOOSE_END) return;
    int tx = x + e->a;
    int ty = y + e->b;
    int t = world_at(tx, ty);
    if (CELL_MAT(t) < LIQUID_END){
      set(tx, ty, c);
      set(x, y, t);
    }
  }
}

/* Which row of a door's picture, h rows high, is row j of a door that is `high`. */
static int door_row(int j, int high, int h){
  if (j < DOOR_HEAD || high == h) return j;
  if (j >= high - DOOR_FOOT) return h - high + j;
  return DOOR_HEAD + (j - DOOR_HEAD) % (h - DOOR_HEAD - DOOR_FOOT);
}

/* A stamp that has sunk into the ground by some rows: a gate that opens. */
static void door(struct Edit* e){
  int w;
  int h;
  static short last[256];            /* by columns: the row of its lowest cell above */
  unsigned short* cells = land_cells_of(e->r, &w, &h);
  if (!cells || w > 256) return;
  int high = e->b >> 1 ? e->b >> 1 : h;
  for (int i = 0; i < w; i++) last[i] = -999;
  for (int j = 0; j < high; j++){
    unsigned short* here = cells + door_row(j, high, h) * w;
    unsigned short* sunk = j >= e->a ? cells + door_row(j - e->a, high, h) * w : NULL;
    for (int i = 0; i < w; i++){
      int x = e->x + i;
      int y = e->y - high + j;
      int at = e->b & 1 ? w - 1 - i : i;
      int c = sunk ? sunk[at] : 0;
      if (here[at] != STAMP_LEAVE) last[i] = j;
      /* Only where the gate itself has cells, or has been on its way down or up, two
       * rows at a time, does anything change. */
      if (c == STAMP_LEAVE && last[i] < j - e->a - 2) continue;
      if (c == STAMP_LEAVE || c == STAMP_CLEAR) c = 0;
      if (world_at(x, y) != c) set(x, y, c);
    }
  }
}

/* One stretch of a row of a bubble, between things that are firm; d2 is the squared
 * distance of the row from the middle. back is the liquid that returns there, in
 * the place of air, flames and steam, and falls asleep at once, or 0: then what is
 * left open is woken, for water from above to fall in. */
static void part(struct Edit* e, int y, int d2, int from, int to, int back){
  int near = e->r * e->r + e->r;
  int rim = near + 2 * e->r + 2;
  unsigned* wakes = world_wake[world->now] + (y << WAKE_SHIFT);
  for (int i = from; i < to; i++){
    int x = e->x + i;
    int d = d2 + i * i;
    int c = world_cells[(y << WORLD_SHIFT) + x];
    int mat = CELL_MAT(c);
    int wet = mat == WATER || mat == GLOW;
    if (d <= near){
      if (wet) put(x, y, 0);
      continue;
    }
    if (wet || back) wakes[x >> 5] &= ~(1u << (x & 31));
    /* Its rim catches the light. */
    if (wet){
      int shine = (CELL_COL(c) & 7) == 7;
      if (d <= rim && !shine) put(x, y, c | 7 << COL_SHIFT);
      else if (d > rim && shine && CELL_MAT(world_at(x, y - 1)) == mat) put(x, y, sim_fresh(mat, roll()));
    } else if (mat < GAS_END){
      if (back) put(x, y, sim_fresh(back, roll()) | (d <= rim ? 7 << COL_SHIFT : 0));
      else if (IS_LIQUID(CELL_MAT(world_at(x, y - 1)))) world_touch(x, y);
    }
  }
}

/* Hold water off, see EDIT_BUBBLE. In each row it comes back between whatever is
 * firm, if it stands at one end of that, outside, and there is no air at the
 * other. */
static void bubble(struct Edit* e){
  int most = e->a * e->a + e->a;
  for (int j = -e->a; j <= e->a; j++){
    int y = e->y + j;
    if (y < WORLD_RIM || y >= world->height - WORLD_RIM) continue;
    int half = e->a;
    while (half * half + j * j > most) half--;
    int left = num_max(-half, WORLD_RIM - e->x);
    int right = num_min(half, WORLD_W - WORLD_RIM - 1 - e->x);
    unsigned short* row = world_cells + (y << WORLD_SHIFT) + e->x;
    int i = left;
    while (i <= right){
      if (IS_FIRM(CELL_MAT(row[i]))){
        i++;
        continue;
      }
      int from = i;
      while (i <= right && !IS_FIRM(CELL_MAT(row[i]))) i++;
      int a = from == left ? CELL_MAT(row[left - 1]) : BEDROCK;
      int b = i > right ? CELL_MAT(row[right + 1]) : BEDROCK;
      int back = 0;
      if (a >= GAS_END && b >= GAS_END) back = IS_LIQUID(a) ? a : IS_LIQUID(b) ? b : 0;
      part(e, y, j * j, from, i, back);
    }
  }
}

/* Fill a box with a liquid that stays where it is, see EDIT_STILL. */
static void still(struct Edit* e){
  for (int y = e->y; y < e->y + e->a; y++){
    unsigned* wakes = world_wake[world->now] + (y << WAKE_SHIFT);
    for (int x = e->x; x < e->x + e->r; x++){
      int c = world_at(x, y);
      /* What was its surface once shines no longer. */
      int shone = CELL_MAT(c) == e->b && (CELL_COL(c) & 7) == 7 && CELL_MAT(world_at(x, y - 1)) == e->b;
      if (CELL_MAT(c) < GAS_END || shone) put(x, y, sim_fresh(e->b, roll()));
      wakes[x >> 5] &= ~(1u << (x & 31));
    }
  }
}

void edit_apply(struct Edit* list, int count){
  for (int i = 0; i < count; i++){
    struct Edit* e = &list[i];
    if (e->kind == EDIT_DOOR){
      door(e);
      continue;
    }
    if (e->kind == EDIT_BOX){
      for (int y = 0; y < e->a; y++) for (int x = 0; x < e->r; x++) if (world_at(e->x + x, e->y + y) != e->b) set(e->x + x, e->y + y, e->b);
      continue;
    }
    if (e->kind == EDIT_BUILD){
      for (int y = 0; y < e->a; y++) for (int x = 0; x < e->r; x++) set(e->x + x, e->y + y, land_cell(e->b, e->x + x, e->y + y));
      continue;
    }
    if (e->kind == EDIT_SWAP){
      for (int y = 0; y < e->a; y++)
        for (int x = 0; x < e->r; x++)
          if (CELL_MAT(world_at(e->x + x, e->y + y)) == (e->b & 63)) set(e->x + x, e->y + y, sim_fresh(e->b >> 6, roll()));
      continue;
    }
    if (e->kind == EDIT_BUBBLE){
      bubble(e);
      continue;
    }
    if (e->kind == EDIT_STILL){
      still(e);
      continue;
    }
    if (e->kind == EDIT_CELL || e->kind == EDIT_FORCE){
      int mat = CELL_MAT(world_at(e->x, e->y));
      if (mat != BEDROCK && (mat < GAS_END || e->kind == EDIT_FORCE)) set(e->x, e->y, e->a);
      continue;
    }
    int r = e->r;
    int most = r * r + r;
    for (int y = -r; y <= r; y++){
      if (e->y + y < WORLD_RIM || e->y + y >= world->height - WORLD_RIM) continue;
      for (int x = -r; x <= r; x++){
        int d2 = x * x + y * y;
        if (d2 <= most && e->x + x >= WORLD_RIM && e->x + x < WORLD_W - WORLD_RIM) one(e, e->x + x, e->y + y, d2);
      }
    }
  }
}
