/* The world: blocks, the runs of every column, march words, and the file it all
 * comes from. */
#include "geo.h"
#include "plat.h"

unsigned char* g_vox;
unsigned* g_march;
unsigned* g_solid;
unsigned* g_present;
unsigned char* g_runs;
unsigned char g_look[256];
int g_cell_x[WORLD_W];
int g_cell_z[WORLD_W];
unsigned char* g_region;
struct Mark g_marks[MARKS_MAX];
int g_mark_count;
int* g_found;
int* g_found_count;
/* 1 for the blocks that world_rows looks for: what shines, parts of circuits, and the few
 * living ones that do something before anybody has touched them. */
static unsigned char special[256];

int world_init(void){
  g_vox = (unsigned char*)plat_shared_pages(MAP_RECORDS << COLUMN_SHIFT);
  g_runs = (unsigned char*)plat_shared_pages(MAP_RECORDS * RUN_BYTES);
  g_march = (unsigned*)plat_shared_pages(MAP_RECORDS * 4);
  g_solid = (unsigned*)plat_shared_pages(MAP_RECORDS * MASK_WORDS * 4);
  g_present = (unsigned*)plat_shared_pages(MAP_RECORDS * MASK_WORDS * 4);
  g_region = (unsigned char*)plat_shared_pages(WORLD_W * WORLD_W);
  g_found = (int*)plat_shared_pages(FOUND_PIECES * FOUND_MAX * 4);
  g_found_count = (int*)plat_shared_pages(4096);
  if (!g_vox || !g_runs || !g_march || !g_region || !g_solid || !g_present || !g_found || !g_found_count) return -1;
  for (int i = 0; i < 256; ++i){
    int flags = g_blocks[i].flags;
    special[i] = g_blocks[i].light || (flags & BF_PART) || i == BLOCK_SEED || i == BLOCK_GLOWCAP_OUT || i == BLOCK_EMBER || i == BLOCK_SPRING;
    g_look[i] = i == BLOCK_AIR ? LOOK_NONE : !(flags & BF_CLEAR) ? LOOK_SOLID : flags & BF_CUT ? LOOK_CUT : LOOK_BLEND;
  }
  for (int i = 0; i < WORLD_W; ++i){
    int tile = i / TILE_CELLS;
    int in = i % TILE_CELLS + 1;
    g_cell_x[i] = tile * TILE_RECORDS + in;
    g_cell_z[i] = (tile * WORLD_TILES * TILE_RECORDS) + in * TILE_STRIDE;
  }
  /* The borders: on to the next tile, or the end of the world. */
  for (int tz = 0; tz < WORLD_TILES; ++tz){
    for (int tx = 0; tx < WORLD_TILES; ++tx){
      unsigned* tile = g_march + (tz * WORLD_TILES + tx) * TILE_RECORDS;
      for (int i = 0; i < TILE_STRIDE; ++i){
        tile[i * TILE_STRIDE] = MARCH_SPECIAL | (tx == 0 ? MARCH_EDGE : MARCH_GUARD);
        tile[i * TILE_STRIDE + 31] = MARCH_SPECIAL | (tx == WORLD_TILES - 1 ? MARCH_EDGE : MARCH_GUARD);
      }
      for (int i = 1; i < TILE_STRIDE - 1; ++i){
        tile[i] = MARCH_SPECIAL | (tz == 0 ? MARCH_EDGE : MARCH_GUARD);
        tile[31 * TILE_STRIDE + i] = MARCH_SPECIAL | (tz == WORLD_TILES - 1 ? MARCH_EDGE : MARCH_GUARD);
      }
    }
  }
  return 0;
}

int world_get(int x, int y, int z){
  if (y >= WORLD_H) return BLOCK_AIR;
  if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_W || y < 0) return BLOCK_RIND_BLACK;
  return VOX(x, y, z);
}

/* Note a run [a, b) in a list of RUNS_MAX pairs that has `count` already. */
static void note_run(unsigned char* list, int count, int a, int b){
  if (count >= RUNS_MAX) return;
  list[count * 2] = (unsigned char)a;
  list[count * 2 + 1] = (unsigned char)b;
}

/* Mark [a, b) without ever shifting by an entire word. */
static void mark_span(unsigned* bits, int a, int b){
  for (int i = a >> 5; i <= (b - 1) >> 5; ++i){
    unsigned mask = ~0u;
    if (i == a >> 5) mask <<= a & 31;
    if (i == (b - 1) >> 5) mask &= ~0u >> ((32 - b) & 31);
    bits[i] |= mask;
  }
}

/* Publish the renderer's run lists and lighting masks from the same scan. */
void world_column(int x, int z){
  int cell = CELL(x, z);
  unsigned char* col = g_vox + (cell << COLUMN_SHIFT);
  unsigned char* runs = g_runs + cell * RUN_BYTES;
  int count = 0;                     /* solid runs, and see-through ones */
  int clear = 0;
  int floor = 0;
  int ceil = MARCH_SKY;
  int low = 127;                     /* of what is in between */
  int high = 0;
  int water = 1;                     /* everything see-through is water */
  int y = 0;
  unsigned* solid = g_solid + cell * MASK_WORDS;
  unsigned* present = g_present + cell * MASK_WORDS;
  for (int k = 0; k < MASK_WORDS; ++k){
    solid[k] = 0;
    present[k] = 0;
  }
  fill_words((unsigned*)runs, 0, RUN_BYTES / 4);
  while (y < WORLD_H){
    int look = g_look[col[y]];
    int a = y;
    if (look == LOOK_NONE){
      while (y < WORLD_H && col[y] == BLOCK_AIR) y += (y & 3) == 0 && *(unsigned*)(col + y) == 0 ? 4 : 1;
      continue;
    }
    if (look != LOOK_SOLID){
      while (y < WORLD_H && col[y] != BLOCK_AIR && !DRAWN(col[y])){
        if (col[y] != BLOCK_WATER) water = 0;
        y += 1;
      }
      mark_span(present, a, y);
      note_run(runs + RUNS_CLEAR, clear, a, y);
      clear += 1;
      if (a < low) low = a;
      high = y;
      continue;
    }
    while (y < WORLD_H && DRAWN(col[y])){
      y += 1;
      /* Rock goes on for long: four blocks like the last four are as solid as those. */
      if ((y & 3) == 0 && y - a >= 4) while (y < WORLD_H && *(unsigned*)(col + y) == *(unsigned*)(col + y - 4)) y += 4;
    }
    mark_span(solid, a, y);
    mark_span(present, a, y);
    note_run(runs, count, a, y);
    count += 1;
    if (a == 0) floor = y;
    if (y == WORLD_H) ceil = a;
    else if (a > 0){
      if (a < low) low = a;
      high = y;
      water = 0;
    }
  }
  if (count > RUNS_MAX) runs[0] = RUNS_MORE;
  if (floor == WORLD_H){
    floor = 126;
    ceil = 126;
  }
  if (floor > 126) floor = 126;
  unsigned word = (unsigned)floor << MARCH_FLOOR_SHIFT | (unsigned)ceil << MARCH_CEIL_SHIFT;
  if (clear == 1 && water && low == floor && high < WORLD_H) word |= MARCH_WATER | (unsigned)high << MARCH_LOW_SHIFT;
  else if (high) word |= MARCH_SPECIAL | (unsigned)low << MARCH_LOW_SHIFT | (unsigned)fx_min(high, 127) << MARCH_HIGH_SHIFT;
  g_march[cell] = word;
}

/* Note the special blocks of a column. Most of it is air or rock: four blocks at a time
 * are compared with four in which there was nothing. */
static void find_special(int x, int z){
  static unsigned dull[FOURS];
  int piece = z / FOUND_ROWS;
  unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
  for (int y = 0; y < WORLD_H; y += 4){
    unsigned four = *(unsigned*)(col + y);
    if (four == 0 || four == dull[FOUR_HASH(four)]) continue;
    int any = 0;
    for (int i = y; i < y + 4; ++i){
      if (!special[col[i]]) continue;
      any = 1;
      if (g_found_count[piece] == FOUND_MAX) continue;
      g_found[piece * FOUND_MAX + g_found_count[piece]] = x | z << 8 | i << 16;
      g_found_count[piece] += 1;
    }
    if (!any) dull[FOUR_HASH(four)] = four;
  }
}

/* Rebuild column run lists, visibility masks, and per-slice special-block lists for rows [z0, z1) during parallel world load. */
void world_rows(int z0, int z1){
  for (int z = z0; z < z1; ++z){
    if (z % FOUND_ROWS == 0) g_found_count[z / FOUND_ROWS] = 0;
    for (int x = 0; x < WORLD_W; ++x){
      world_column(x, z);
      find_special(x, z);
    }
  }
}

void world_put(int x, int y, int z, int type){
  if (x < 0 || z < 0 || y < 0 || x >= WORLD_W || z >= WORLD_W || y >= WORLD_H) return;
  VOX(x, y, z) = (unsigned char)type;
  world_column(x, z);
}

/* ---- the file ---- */

#define GEO_MAGIC 0x324F4547
#define GEO_HEAD 64

int world_read(char* path){
  int bytes = 0;
  unsigned char* file = (unsigned char*)plat_map_file(path, &bytes);
  unsigned* head = (unsigned*)file;
  if (!file || bytes < GEO_HEAD || head[0] != GEO_MAGIC || head[1] != 1){
    int args[1];
    args[0] = (int)path;
    plat_log("geode2: world file %s is missing or not a world\n", args);
    return -1;
  }
  unsigned char* p = file + GEO_HEAD;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
      int y = 0;
      while (y < WORLD_H){
        int type = p[0];
        int end = y + p[1];
        p += 2;
        if (p[-1] == 0 || end > WORLD_H){
          int args[3];
          args[0] = (int)path;
          args[1] = x;
          args[2] = z;
          plat_log("geode2: %s is damaged at column %d, %d\n", args);
          return -1;
        }
        unsigned four = (unsigned)type * 0x01010101u;
        while (y < end && (y & 3)) col[y++] = (unsigned char)type;
        for (; y + 4 <= end; y += 4) *(unsigned*)(col + y) = four;
        while (y < end) col[y++] = (unsigned char)type;
      }
    }
  }
  p = file + GEO_HEAD + head[3];
  for (int at = 0; at < WORLD_W * WORLD_W; p += 2){
    for (int n = p[1]; n > 0 && at < WORLD_W * WORLD_W; --n) g_region[at++] = p[0];
    if (p[1] == 0) return -1;
  }
  g_mark_count = head[2] > MARKS_MAX ? MARKS_MAX : (int)head[2];
  p = file + GEO_HEAD + head[3] + head[4];
  unsigned char* to = (unsigned char*)g_marks;
  for (int i = 0; i < g_mark_count * (int)sizeof(struct Mark); ++i) to[i] = p[i];
  return 0;
}
