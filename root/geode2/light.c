/* Light in the air and on the corners of blocks (geo.h says how it is stored).
 *
 * Sun. A column of air whose roof is crystal or rind, or that is open to the sky,
 * is lit from the top down to the ground. From there the light creeps sideways, one
 * level less with every block, by a flood of cells in a queue. A block that is put
 * into the light takes it from all cells that had it from there: those are found by
 * the same flood in the other direction, and what is lit around them flows back.
 *
 * Glow. Every source floods the air around it as far as it reaches; a cell gets
 * what the straight distance leaves, or, where the light had to go round something,
 * the longer way. Of several lights a cell keeps the strongest. If something is put
 * in the way, the cells of the box that could have changed are cleared and all
 * sources near do their flood once more. The lights that reach farthest go first: then a
 * flood can end wherever it finds a stronger light, because that one stays the stronger
 * behind that place, too. Many lights side by side cost little more than one that way.
 *
 * Corners and faces follow the cells: light_corners works out the corners of a box,
 * light_face what the renderer keeps for the floor and the ceiling of a column. */
#include "geo.h"
#include "plat.h"
#include "crew.h"
#include "glow.h"

unsigned short* g_lite;
unsigned short* g_vert;
unsigned short* g_far;
unsigned char* g_day;
unsigned* g_face;
struct Lighting* g_lighting;

/* What passes through the queues: x | z << 8 | y << 16. */
int* light_queue;                    /* [QUEUE_MAX], glow.h */
#define queue light_queue
static int queue_in;
static int queue_out;
/* And through the one that takes light away, with the light each cell had. */
#define GONE_MAX 65536
#define GONE_MASK 65535
static int* gone;
static unsigned char* gone_light;

/* Everything that gives light: blocks that do, and lamp posts. */
#define SOURCES_MAX 4096
struct Source {
  unsigned char x;
  unsigned char y;
  unsigned char z;
  unsigned char reach;               /* 0: free place */
  unsigned char hue;
  unsigned char post;                /* not a block (light_add) */
  unsigned char spare[2];
};
static struct Source* sources;       /* g_lighting->sources places of it are used */
/* While a world is made, for every column: the cells that have more than one level of sun,
 * and those that light can enter and that do not have all of it. Light goes over from one
 * column to the next only where a cell of the first kind is beside one of the second. */
unsigned* light_sunny;               /* [cell * MASK_WORDS + (y >> 5)], bit y & 31 */
unsigned* light_shady;
#define sunny light_sunny
#define shady light_shady

/* Distances of the flood around a source, in eighths of a block, by the square of
 * the distance; and what is left of a light by 1/32 of its reach. */
unsigned char* light_roots;
#define roots light_roots
#define fall light_fall
unsigned char light_fall[33] = {
  31, 31, 31, 30, 30, 29, 28, 27, 26, 25, 24, 23, 22, 20, 19, 18, 17,
  16, 14, 13, 12, 11, 10, 9, 8, 6, 5, 4, 3, 2, 2, 1, 0};
/* Which cells of the box of 64 x 64 x 64 around it the flood has seen: the ones
 * that hold the number of this flood. */
unsigned char* light_seen;
int light_seen_now;
#define seen light_seen
#define seen_now light_seen_now

/* Boxes in which the glow is to be worked out anew; see "changes" below. */
#define LATER_MAX 64
struct Later {
  unsigned char x0;                  /* the cells whose glow is worked out anew */
  unsigned char y0;
  unsigned char z0;
  unsigned char x1;
  unsigned char y1;
  unsigned char z1;
  unsigned char all;                 /* the sun as well: many blocks have changed at once */
  unsigned char spare;
};
struct LaterList {
  int in;                            /* entries noted and entries done, both only grow */
  int out;
  struct Later entry[LATER_MAX];
};
static struct LaterList* later;

/* How much each region counts in each column: four bytes, 255 in all. */
static unsigned char* weights;

/* 1 while a world is made: only the list of sources is kept up to date then. */
static int held;

/* Brightness by glow and sun; see mixed_for. */
#define DAY_LEVELS 17
#define MIXED 1024                   /* 64 of glow, 16 of sun */
#define MIXED_ALL 17408
#define BY_SUN 256
static unsigned short* mixed;       /* [MIXED_ALL], allocated: a program reaches its own numbers for 1 MiB only (far.mk) */

int light_init(void){
  g_lite = (unsigned short*)plat_shared_pages((MAP_RECORDS << COLUMN_SHIFT) * 2);
  g_vert = (unsigned short*)plat_shared_pages((MAP_RECORDS << COLUMN_SHIFT) * 2);
  g_far = (unsigned short*)plat_shared_pages((MAP_RECORDS << COLUMN_SHIFT) * 2);
  g_face = (unsigned*)plat_shared_pages(MAP_RECORDS * FACE_WORDS * 4);
  g_day = (unsigned char*)plat_shared_pages(MAP_RECORDS);
  weights = (unsigned char*)plat_shared_pages(WORLD_W * WORLD_W * 4);
  sources = (struct Source*)plat_shared_pages(SOURCES_MAX * sizeof(struct Source));
  g_lighting = (struct Lighting*)plat_shared_pages(sizeof(struct Lighting));
  sunny = (unsigned*)plat_shared_pages(MAP_RECORDS * MASK_WORDS * 4);
  shady = (unsigned*)plat_shared_pages(MAP_RECORDS * MASK_WORDS * 4);
  queue = (int*)plat_alloc(QUEUE_MAX * 4);
  seen = (unsigned char*)plat_alloc(262144);
  roots = (unsigned char*)plat_alloc(1024);
  gone = (int*)plat_alloc(GONE_MAX * 4);
  gone_light = (unsigned char*)plat_alloc(GONE_MAX);
  later = (struct LaterList*)plat_shared_pages(sizeof(struct LaterList));
  if (!g_lite || !g_far || !g_vert || !g_face || !g_day || !weights || !sources || !g_lighting) return -1;
  if (!queue || !seen || !roots || !gone || !gone_light || !later || !sunny || !shady) return -1;
  mixed = (unsigned short*)plat_alloc(MIXED_ALL * 2);
  if (!mixed) return -1;
  for (int i = 0; i < 1024; ++i) roots[i] = (unsigned char)fx_min((int)fx_isqrt((unsigned)i * 64), 255);
  return glow_init();
}

/* The light in the air at a place; none outside the world. */
static int lite_at(int x, int y, int z){
  if (x < 0 || z < 0 || y < 0 || x >= WORLD_W || z >= WORLD_W || y >= WORLD_H) return LITE_BLOCKED;
  return g_lite[(CELL(x, z) << COLUMN_SHIFT) + y];
}

/* ---- the box that has changed ---- */

static int box_x0;
static int box_x1;
static int box_y0;
static int box_y1;
static int box_z0;
static int box_z1;

/* Nothing has changed yet. */
static void box_empty(void){
  box_x0 = WORLD_W;
  box_y0 = WORLD_H;
  box_z0 = WORLD_W;
  box_x1 = -1;
  box_y1 = -1;
  box_z1 = -1;
}

/* This cell has. */
static void box_add(int x, int y, int z){
  if (x < box_x0) box_x0 = x;
  if (x > box_x1) box_x1 = x;
  if (y < box_y0) box_y0 = y;
  if (y > box_y1) box_y1 = y;
  if (z < box_z0) box_z0 = z;
  if (z > box_z1) box_z1 = z;
}

/* ---- sun ---- */

/* What a light of this level is one block further on in this direction: straight
 * down in air the full light does not fade. */
static int sun_next(int level, int down, int type){
  if (down && level == SUN_MAX && type != BLOCK_WATER) return level;
  return level - 1;
}

/* The straight light of one column, and its marks for blocks that stop light. The glow in
 * it stays. */
static void sun_column(int x, int z){
  int cell = CELL(x, z);
  unsigned char* vox = g_vox + (cell << COLUMN_SHIFT);
  unsigned short* lite = g_lite + (cell << COLUMN_SHIFT);
  int level = SUN_MAX;
  int wet = 0;
  for (int y = WORLD_H - 1; y >= 0; --y){
    int type = vox[y];
    int glow = lite[y] & LITE_BLOCKED ? 0 : lite[y] & 0x1FF;
    if (type == 0){
      lite[y] = (unsigned short)(glow | level << 9);
      continue;
    }
    int flags = g_blocks[type].flags;
    if (flags & BF_OPAQUE){
      lite[y] = LITE_BLOCKED | LITE_SEEN;
      level = flags & BF_SKY ? SUN_MAX : 0;
      wet = 0;
    } else {
      /* Every second block of water takes a level. */
      if (type == BLOCK_WATER && level > 0){
        wet += 1;
        if ((wet & 1) == 0) level -= 1;
      }
      lite[y] = (unsigned short)(glow | level << 9 | LITE_SEEN);
    }
  }
}

/* The same for a world that comes up, where there is no glow yet, with the masks for
 * sun_borders. Air is filled in four cells at a time, and so are any four blocks that have
 * been found to stop light before: those are kept in a table (geo.h, FOUR_HASH). */
void light_sun_first(int cell){
  static unsigned rocks[FOURS];
  static unsigned char below[FOURS]; /* the sun under each of them */
  static int rocks_set = -1;
  if (rocks_set != g_block_set) for (int i = 0; i < FOURS; ++i) rocks[i] = 0;
  rocks_set = g_block_set;
  unsigned char* vox = g_vox + (cell << COLUMN_SHIFT);
  unsigned short* lite = g_lite + (cell << COLUMN_SHIFT);
  int level = SUN_MAX;
  int wet = 0;
  for (int k = MASK_WORDS - 1; k >= 0; --k){
    unsigned lit = 0;
    unsigned dim = 0;
    for (int four = k * 32 + 28; four >= k * 32; four -= 4){
      unsigned blocks = *(unsigned*)(vox + four);
      unsigned* out = (unsigned*)(lite + four);
      if (blocks == 0){
        unsigned both = (unsigned)level * 0x02000200u;
        out[0] = both;
        out[1] = both;
        if (level > 1) lit |= 15u << (four & 31);
        if (level < SUN_MAX) dim |= 15u << (four & 31);
        continue;
      }
      unsigned hash = FOUR_HASH(blocks);
      if (blocks == rocks[hash]){
        out[0] = 0xC000C000u;
        out[1] = 0xC000C000u;
        level = below[hash];
        wet = 0;
        continue;
      }
      int stops = 0;
      for (int y = four + 3; y >= four; --y){
        int type = vox[y];
        int seen = 0;
        if (type){
          int flags = g_blocks[type].flags;
          if (flags & BF_OPAQUE){
            lite[y] = LITE_BLOCKED | LITE_SEEN;
            level = flags & BF_SKY ? SUN_MAX : 0;
            stops += 1;
            wet = 0;
            continue;
          }
          if (type == BLOCK_WATER && level > 0){
            wet += 1;
            if ((wet & 1) == 0) level -= 1;
          }
          seen = LITE_SEEN;
        }
        lite[y] = (unsigned short)(level << 9 | seen);
        if (level > 1) lit |= 1u << (y & 31);
        if (level < SUN_MAX) dim |= 1u << (y & 31);
      }
      if (stops == 4){
        rocks[hash] = blocks;
        below[hash] = (unsigned char)level;
      }
    }
    sunny[cell * MASK_WORDS + k] = lit;
    shady[cell * MASK_WORDS + k] = dim;
  }
}

/* Put a cell that has a new light into the queue. */
static void enqueue(int x, int y, int z){
  queue[queue_in] = PLACE_WORD(x, y, z);
  queue_in = (queue_in + 1) & QUEUE_MASK;
}

static int side_x[6] = {1, -1, 0, 0, 0, 0};
static int side_y[6] = {0, 0, 0, 0, -1, 1};
static int side_z[6] = {0, 0, 1, -1, 0, 0};

/* Only these rows are touched: several processes let the sun flow at the same time, each
 * in rows of its own. */
static int flow_z0;
static int flow_z1 = WORLD_W;

/* Let the sun flow on from all cells in the queue. `track`: note what changes. */
static void sun_flow(int track){
  while (queue_out != queue_in){
    int at = queue[queue_out];
    queue_out = (queue_out + 1) & QUEUE_MASK;
    int x = at & 255;
    int z = (at >> 8) & 255;
    int y = at >> 16;
    int level = LITE_SUN(g_lite[(CELL(x, z) << COLUMN_SHIFT) + y]);
    if (level < 2) continue;
    for (int i = 0; i < 6; ++i){
      int nx = x + side_x[i];
      int ny = y + side_y[i];
      int nz = z + side_z[i];
      if (nx < 0 || nz < flow_z0 || ny < 0 || nx >= WORLD_W || nz >= flow_z1 || ny >= WORLD_H) continue;
      int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
      int lite = g_lite[index];
      /* Most often it is as bright there: that is the straight way out of here. */
      if (LITE_SUN(lite) >= level || (lite & LITE_BLOCKED)) continue;
      int next = sun_next(level, i == 4, g_vox[index]);
      if (LITE_SUN(lite) >= next) continue;
      g_lite[index] = (unsigned short)((lite & 0x41FF) | next << 9);
      if (track) box_add(nx, ny, nz);
      enqueue(nx, ny, nz);
    }
  }
}

/* Every lit cell of these rows beside a darker one in the next column that is not blocked
 * begins to flow, while the light is still as sun_first has left it. */
static void sun_borders(int z0, int z1){
  for (int z = z0; z < z1; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned* lit = sunny + CELL(x, z) * MASK_WORDS;
      if ((lit[0] | lit[1] | lit[2] | lit[3]) == 0) continue;
      unsigned* dim[4];
      dim[0] = shady + CELL(x < WORLD_W - 1 ? x + 1 : x, z) * MASK_WORDS;
      dim[1] = shady + CELL(x > 0 ? x - 1 : x, z) * MASK_WORDS;
      dim[2] = shady + CELL(x, z < flow_z1 - 1 ? z + 1 : z) * MASK_WORDS;
      dim[3] = shady + CELL(x, z > flow_z0 ? z - 1 : z) * MASK_WORDS;
      for (int k = 0; k < MASK_WORDS; ++k){
        unsigned bits = lit[k] & (dim[0][k] | dim[1][k] | dim[2][k] | dim[3][k]);
        while (bits){
          int y = k * 32 + __builtin_ctz(bits);
          bits &= bits - 1;
          /* What is darker there by one level only takes nothing: sun_flow sees that. */
          enqueue(x, y, z);
        }
      }
      if (((queue_in - queue_out) & QUEUE_MASK) > QUEUE_MAX / 2) sun_flow(0);
    }
  }
  sun_flow(0);
}

/* The same when light has flowed already. Two cells at a time are compared; most of the
 * world is all rock or all light. */
static void sun_edges(int z0, int z1){
  for (int z = z0; z < z1; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned short* here = g_lite + (CELL(x, z) << COLUMN_SHIFT);
      for (int i = 0; i < 4; ++i){
        int nx = x + side_x[i];
        int nz = z + side_z[i];
        if (nx < 0 || nz < flow_z0 || nx >= WORLD_W || nz >= flow_z1) continue;
        unsigned short* there = g_lite + (CELL(nx, nz) << COLUMN_SHIFT);
        unsigned* a = (unsigned*)here;
        unsigned* b = (unsigned*)there;
        for (int y = 0; y < WORLD_H; y += 2, ++a, ++b){
          if (*a == *b || (*a & 0x1E001E00) == 0) continue;
          for (int k = y; k < y + 2; ++k){
            int mine = here[k];
            int other = there[k];
            if ((other & LITE_BLOCKED) || LITE_SUN(mine) < LITE_SUN(other) + 2) continue;
            enqueue(x, k, z);
          }
        }
      }
      /* The queue is a ring: do not let it run over. */
      if (((queue_in - queue_out) & QUEUE_MASK) > QUEUE_MAX / 2) sun_flow(0);
    }
  }
  sun_flow(0);
}

/* A block that lets light through is where one was that did not. */
static void sun_open(int x, int y, int z){
  int index = (CELL(x, z) << COLUMN_SHIFT) + y;
  int best = 0;
  for (int i = 0; i < 6; ++i){
    int nx = x + side_x[i];
    int ny = y + side_y[i];
    int nz = z + side_z[i];
    /* Light from above comes in the direction down: side 5 looks up. */
    int lite = ny >= WORLD_H ? LITE_PACK(0, 0, SUN_MAX) : lite_at(nx, ny, nz);
    int level = 0;
    if (!(lite & LITE_BLOCKED)) level = sun_next(LITE_SUN(lite), i == 5, g_vox[index]);
    else if (i == 5 && (g_blocks[world_get(nx, ny, nz)].flags & BF_SKY)) level = SUN_MAX;
    if (level > best) best = level;
  }
  g_lite[index] = (unsigned short)((g_lite[index] & 0x41FF) | best << 9);
  box_add(x, y, z);
  if (best > 1) enqueue(x, y, z);
  sun_flow(1);
}

/* A cell that had this much sun has none any more: take it from all that had it
 * from there, then let what is lit around flow back in. */
static void sun_close(int x, int y, int z, int had){
  int in = 1;
  int out = 0;
  gone[0] = PLACE_WORD(x, y, z);
  gone_light[0] = (unsigned char)had;
  while (out != in){
    int at = gone[out];
    int level = gone_light[out];
    out = (out + 1) & GONE_MASK;
    x = at & 255;
    z = (at >> 8) & 255;
    y = at >> 16;
    for (int i = 0; i < 6; ++i){
      int nx = x + side_x[i];
      int ny = y + side_y[i];
      int nz = z + side_z[i];
      int lite = lite_at(nx, ny, nz);
      if (lite & LITE_BLOCKED) continue;
      int index = (CELL(nx, nz) << COLUMN_SHIFT) + ny;
      int sun = LITE_SUN(lite);
      if (sun == 0) continue;
      if (sun == sun_next(level, i == 4, g_vox[index]) && ((in + 1) & GONE_MASK) != out){
        g_lite[index] = (unsigned short)(lite & 0x41FF);
        box_add(nx, ny, nz);
        gone[in] = PLACE_WORD(nx, ny, nz);
        gone_light[in] = (unsigned char)sun;
        in = (in + 1) & GONE_MASK;
      } else enqueue(nx, ny, nz);
    }
  }
  sun_flow(1);
}

/* ---- glow ---- */

/* The same six steps in the box around a source, where x, z and y have six bits each. */
static int side_local[6] = {1, -1, 64, -64, -4096, 4096};

/* The box whose glow is all from sources that have shone since it was cleared, the ones
 * with the longest reach first. */
static int fresh_x0;
static int fresh_x1;
static int fresh_y0;
static int fresh_y1;
static int fresh_z0;
static int fresh_z1;

/* Let one source shine: into every cell that the flood reaches and that has less
 * light yet. */
static void glow_flood(struct Source* s){
  int reach = s->reach;
  if (reach == 0) return;
  int limit = reach * reach;
  int hue = s->hue << 5;
  /* 1/32 of the reach per eighth of a block, << 8. */
  int scale = 1024 / reach;
  int ox = s->x - 32;
  int oy = s->y - 32;
  int oz = s->z - 32;
  /* Far from the sides of the world there is no need to look for them. */
  int inside = s->x >= reach && s->z >= reach && s->y >= reach && s->x + reach < WORLD_W && s->z + reach < WORLD_W && s->y + reach < WORLD_H;
  int in = 1;
  int out = 0;
  unsigned short* own = &g_lite[(CELL(s->x, s->z) << COLUMN_SHIFT) + s->y];
  if (!(*own & LITE_BLOCKED)) *own = (unsigned short)((*own & 0xFE00) | hue | 31);
  seen_now += 1;
  if (seen_now > 255){
    fill_words((unsigned*)seen, 0, 65536);
    seen_now = 1;
  }
  /* An entry: x, z, y in the box, six bits each, then the blocks gone so far. */
  int* ring = queue;
  ring[0] = 32 | 32 << 6 | 32 << 12;
  seen[ring[0]] = (unsigned char)seen_now;
  while (out < in){
    int from = ring[out++];
    int steps = (from >> 18) + 1;
    /* A way of n blocks is as good as a straight line of n / 1.73. */
    int way = (steps * 37) >> 3;
    from &= 0x3FFFF;
    for (int i = 0; i < 6; ++i){
      int local = from + side_local[i];
      if (seen[local] == seen_now) continue;
      seen[local] = (unsigned char)seen_now;
      int x = local & 63;
      int z = local >> 6 & 63;
      int y = local >> 12;
      int far = (x - 32) * (x - 32) + (y - 32) * (y - 32) + (z - 32) * (z - 32);
      if (far >= limit) continue;
      x += ox;
      y += oy;
      z += oz;
      if (!inside && (x < 0 || z < 0 || y < 0 || x >= WORLD_W || z >= WORLD_W || y >= WORLD_H)) continue;
      int index = (CELL(x, z) << COLUMN_SHIFT) + y;
      int lite = g_lite[index];
      if (lite & LITE_BLOCKED) continue;
      int d = roots[far];
      if (way > d) d = way;
      int part = (d * scale) >> 8;
      if (part >= 32) continue;
      int glow = fall[part];
      if (glow > LITE_GLOW(lite)) g_lite[index] = (unsigned short)((lite & 0xFE00) | hue | glow);
      else if (glow < LITE_GLOW(lite) && x >= fresh_x0 && x <= fresh_x1 && y >= fresh_y0 && y <= fresh_y1 && z >= fresh_z0 && z <= fresh_z1) continue;
      ring[in++] = local | steps << 18;
    }
  }
}

/* The light in a box anew from all sources whose light can get there. */
static void glow_box(int x0, int y0, int z0, int x1, int y1, int z1){
  x0 = fx_max(x0, 0);
  y0 = fx_max(y0, 0);
  z0 = fx_max(z0, 0);
  x1 = fx_min(x1, WORLD_W - 1);
  y1 = fx_min(y1, WORLD_H - 1);
  z1 = fx_min(z1, WORLD_W - 1);
  for (int z = z0; z <= z1; ++z){
    for (int x = x0; x <= x1; ++x){
      unsigned short* lite = g_lite + (CELL(x, z) << COLUMN_SHIFT);
      for (int y = y0; y <= y1; ++y) lite[y] = (unsigned short)(lite[y] & 0xFE00);
    }
  }
  fresh_x0 = x0;
  fresh_x1 = x1;
  fresh_y0 = y0;
  fresh_y1 = y1;
  fresh_z0 = z0;
  fresh_z1 = z1;
  /* Which there are, as numbers, and which reaches occur among them. */
  static short near[SOURCES_MAX];
  int count = 0;
  unsigned reaches = 0;
  for (int i = 0; i < g_lighting->sources; ++i){
    struct Source* s = &sources[i];
    int r = s->reach;
    if (r == 0 || s->x + r < x0 || s->x - r > x1 || s->y + r < y0 || s->y - r > y1 || s->z + r < z0 || s->z - r > z1) continue;
    near[count++] = (short)i;
    reaches |= 1u << r;
  }
  for (int r = 31; r > 0; --r){
    if (!(reaches >> r & 1)) continue;
    for (int i = 0; i < count; ++i) if (sources[near[i]].reach == r) glow_flood(&sources[near[i]]);
  }
  box_add(x0, y0, z0);
  box_add(x1, y1, z1);
}

/* The source at a place, or NULL. */
static struct Source* source_at(int x, int y, int z){
  for (int i = 0; i < g_lighting->sources; ++i){
    struct Source* s = &sources[i];
    if (s->reach && s->x == x && s->y == y && s->z == z) return s;
  }
  return NULL;
}

int light_nearest(int type, int x, int y, int z, int reach, int* out){
  if (glow_on) return glow_nearest(type, x, y, z, reach, out);
  int least = reach * reach + 1;
  for (int i = 0; i < g_lighting->sources; ++i){
    struct Source* s = &sources[i];
    if (s->reach == 0) continue;
    int dx = s->x - x;
    int dy = s->y - y;
    int dz = s->z - z;
    int far = dx * dx + dy * dy + dz * dz;
    if (far >= least || (type >= 0 && VOX(s->x, s->y, s->z) != type)) continue;
    least = far;
    out[0] = s->x;
    out[1] = s->y;
    out[2] = s->z;
  }
  return least <= reach * reach;
}

/* Note a new source: a free place, or NULL if there are too many. */
static struct Source* source_new(int x, int y, int z, int reach, int hue){
  int i = 0;
  while (i < g_lighting->sources && sources[i].reach) i += 1;
  if (i == SOURCES_MAX) return NULL;
  if (i == g_lighting->sources) g_lighting->sources += 1;
  struct Source* s = &sources[i];
  s->x = (unsigned char)x;
  s->y = (unsigned char)y;
  s->z = (unsigned char)z;
  s->reach = (unsigned char)fx_min(reach, 31);
  s->hue = (unsigned char)hue;
  s->post = 0;
  return s;
}

/* Is there something that light cannot go through? */
static int stops_light(int x, int y, int z){ return g_blocks[world_get(x, y, z)].flags & BF_OPAQUE; }

/* How far the light of the block at a place reaches; 0 if it gives none. Of a pool of lava
 * one block in every square of two by two shines for the others, unless it is covered and
 * they are not. */
static int block_shines(int x, int y, int z){
  int type = world_get(x, y, z);
  if (type == BLOCK_LAVA && ((x | z) & 1) && world_get(x & ~1, y, z & ~1) == BLOCK_LAVA && (!stops_light(x & ~1, y + 1, z & ~1) || stops_light(x, y + 1, z))) return 0;
  return g_blocks[type].light;
}

/* ---- corners and faces ---- */

/* 65536 / n, rounded up: small numbers are divided by 1 to 8 with it. */
static int parts_of[9] = {0, 65536, 32768, 21846, 16384, 13108, 10923, 9363, 8192};

#define WATER_4 0x01010101u          /* BLOCK_WATER four times */

/* Of the 32 layers that begin at y, those that are water in all four columns: by fours,
 * the odd ones at the ends are left out. */
static unsigned water_layers(int a, int b, int c, int d, int y){
  unsigned out = 0;
  for (int i = 0; i < 32; i += 4){
    int at = y + i;
    if (((*(unsigned*)(g_vox + a + at) ^ WATER_4) | (*(unsigned*)(g_vox + b + at) ^ WATER_4) |
         (*(unsigned*)(g_vox + c + at) ^ WATER_4) | (*(unsigned*)(g_vox + d + at) ^ WATER_4)) == 0) out |= 15u << i;
  }
  return out;
}

/* The corners [y0, y1] of one column of corners, (x, z), from the four columns of
 * blocks that meet there. Only corners of faces that can be seen are worked out: there is
 * none between layers in which all is air, or all rock, or all water. */
void light_corners(int x, int z, int y0, int y1){
  if (x < 1 || z < 1 || x >= WORLD_W || z >= WORLD_W) return;
  int ca = CELL(x - 1, z - 1);
  int cb = CELL(x, z - 1);
  int cc = CELL(x - 1, z);
  int cd = CELL(x, z);
  unsigned short* a = g_lite + (ca << COLUMN_SHIFT);
  unsigned short* b = g_lite + (cb << COLUMN_SHIFT);
  unsigned short* c = g_lite + (cc << COLUMN_SHIFT);
  unsigned short* d = g_lite + (cd << COLUMN_SHIFT);
  unsigned short* to = g_vert + (cd << COLUMN_SHIFT);
  /* Where else this column of corners is kept (geo.h). */
  int seam_x = x % TILE_CELLS == 0;
  int seam_z = z % TILE_CELLS == 0;
  if (y0 < 1) y0 = 1;
  if (y1 > WORLD_H - 1) y1 = WORLD_H - 1;
  /* The highest layer of the word below, in bit 0. */
  unsigned any_low = 0;
  unsigned rock_low = 0;
  unsigned wet_low = 0;
  for (int k = 0; k <= y1 >> 5; ++k){
    unsigned any = g_present[ca * MASK_WORDS + k] | g_present[cb * MASK_WORDS + k] | g_present[cc * MASK_WORDS + k] | g_present[cd * MASK_WORDS + k];
    unsigned rock = g_solid[ca * MASK_WORDS + k] & g_solid[cb * MASK_WORDS + k] & g_solid[cc * MASK_WORDS + k] & g_solid[cd * MASK_WORDS + k];
    unsigned wet = g_present[ca * MASK_WORDS + k] & g_present[cb * MASK_WORDS + k] & g_present[cc * MASK_WORDS + k] & g_present[cd * MASK_WORDS + k] &
                   ~(g_solid[ca * MASK_WORDS + k] | g_solid[cb * MASK_WORDS + k] | g_solid[cc * MASK_WORDS + k] | g_solid[cd * MASK_WORDS + k]);
    if (wet) wet = water_layers(ca << COLUMN_SHIFT, cb << COLUMN_SHIFT, cc << COLUMN_SHIFT, cd << COLUMN_SHIFT, k * 32);
    /* Bit y: the corner between the layers y - 1 and y. */
    unsigned need = (any | any << 1 | any_low) & ~(rock & (rock << 1 | rock_low)) & ~(wet & (wet << 1 | wet_low));
    any_low = any >> 31;
    rock_low = rock >> 31;
    wet_low = wet >> 31;
    if (k < y0 >> 5) continue;
    if (k == y0 >> 5) need &= ~0u << (y0 & 31);
    if (k == y1 >> 5) need &= ~0u >> (31 - (y1 & 31));
    while (need){
      int y = k * 32 + __builtin_ctz(need);
      need &= need - 1;
      int l0 = a[y - 1];
      int l1 = b[y - 1];
      int l2 = c[y - 1];
      int l3 = d[y - 1];
      int l4 = a[y];
      int l5 = b[y];
      int l6 = c[y];
      int l7 = d[y];
      int solid = (l0 >> 15) + (l1 >> 15) + (l2 >> 15) + (l3 >> 15) + (l4 >> 15) + (l5 >> 15) + (l6 >> 15) + (l7 >> 15);
      if (solid == 8) continue;
      /* What stops light has none: the sums of all eight, glow in the low byte and sun
       * from bit 9 on, need not leave it out. */
      int sum = (l0 & 0x1E1F) + (l1 & 0x1E1F) + (l2 & 0x1E1F) + (l3 & 0x1E1F) + (l4 & 0x1E1F) + (l5 & 0x1E1F) + (l6 & 0x1E1F) + (l7 & 0x1E1F);
      int air = 8 - solid;
      int open = solid <= 4 ? 3 : 7 - solid;
      int part = parts_of[air];
      int v = ((sum >> 9) + (air >> 1)) * part >> 16 << 10 | open << 14;
      if (sum & 511){
        /* The hue of the strongest. */
        int best = l0;
        if (LITE_GLOW(l1) > LITE_GLOW(best)) best = l1;
        if (LITE_GLOW(l2) > LITE_GLOW(best)) best = l2;
        if (LITE_GLOW(l3) > LITE_GLOW(best)) best = l3;
        if (LITE_GLOW(l4) > LITE_GLOW(best)) best = l4;
        if (LITE_GLOW(l5) > LITE_GLOW(best)) best = l5;
        if (LITE_GLOW(l6) > LITE_GLOW(best)) best = l6;
        if (LITE_GLOW(l7) > LITE_GLOW(best)) best = l7;
        v |= (sum & 511) * 2 * part >> 16 | LITE_HUE(best) << 6;
      }
      to[y] = (unsigned short)v;
      if (seam_x) g_vert[((CELL(x - 1, z) + 1) << COLUMN_SHIFT) + y] = (unsigned short)v;
      if (seam_z) g_vert[((CELL(x, z - 1) + TILE_STRIDE) << COLUMN_SHIFT) + y] = (unsigned short)v;
      if (seam_x && seam_z) g_vert[((CELL(x - 1, z - 1) + TILE_STRIDE + 1) << COLUMN_SHIFT) + y] = (unsigned short)v;
    }
  }
}

/* The brightness of glow and sun together, without the player's lamp: for 17 amounts of
 * day a table by glow (VERT_GLOW) and sun, bit 8 set where the sun is the stronger. Each
 * process makes the ones it needs, and anew when the curves have changed
 * (Lighting.curves). */
static unsigned char mixed_made[DAY_LEVELS];
static int mixed_curves = -1;

/* Return the per-process sun-and-glow table for a daylight level, building it lazily and invalidating cached levels when Lighting.curves changes. */
static unsigned short* mixed_for(int day){
  int level = (day + 8) >> 4;
  unsigned short* table = mixed + level * MIXED;
  if (mixed_curves != g_lighting->curves){
    mixed_curves = g_lighting->curves;
    for (int i = 0; i < DAY_LEVELS; ++i) mixed_made[i] = 0;
  }
  if (mixed_made[level]) return table;
  mixed_made[level] = 1;
  for (int n = 0; n < 16; ++n){
    int sun = g_lighting->sun[n] * fx_min(level << 4, 255) >> 8;
    unsigned short* to = table + (n << 6);
    for (int g = 0; g < 64; ++g){
      int glow = g_lighting->glow[g];
      to[g] = (unsigned short)(sun > glow ? fx_min(sun + (glow >> 1), 255) | BY_SUN : fx_min(glow + (sun >> 1), 255));
    }
  }
  return table;
}

/* The entry for a corner, and for the air of a cell. */
#define OF_VERT(v) (((v) & 63) | ((v) >> 4 & 0x3C0))
#define OF_LITE(l) (((l) << 1 & 62) | ((l) >> 3 & 0x3C0))

/* The byte of a corner in g_face. */
static unsigned corner_byte(int v, unsigned short* table){
  return (unsigned)((table[OF_VERT(v)] & 0xFC) | v >> 14);
}

/* The hue of the light in a cell. */
static int cell_hue(int lite, unsigned short* table){
  return table[OF_LITE(lite)] & BY_SUN ? g_lighting->sun_hue : LITE_HUE(lite);
}

/* One sample per block, stable as the eye turns. Choose a shining texel
 * occasionally so veins are still recognisable beyond the texture range.
 * The shared cache is always in air colours, independent of which worker
 * last drew under water. Only the fog is applied at draw time. */
static int distant(int index, int tile, int bright, int hue, unsigned* info){
  unsigned h = (unsigned)index * 2654435761u;
  h = (h ^ (h >> 15)) * 2246822519u;
  int chance = (int)(h >> 24);
  int level = fx_min((bright + (chance & 7)) >> 3, SHADE_LEVELS - 1);
  int texel = g_tile_mean[tile];
  if (g_tile_shine[tile] && !(chance & 48)) texel = g_tile_shine[tile];
  if (g_kind[texel] >= 2) *info |= FACE_CRYSTAL;
  return g_shades[0][((hue * SHADE_LEVELS + level) << 8) + texel] & 4095;
}

/* Only the solid mask of a neighbour matters to visibility. An absent
 * neighbour is the sealed outside of the world, modelled by the column
 * itself for solids and by a column that light does not enter for the air. */
static unsigned short outside[WORLD_H];
/* Precompute distant wall colours in g_far for exposed blocks in one column from neighbouring air light, updating FACE_CRYSTAL and FACE_COLOUR in info. */
static void far_sides(int x, int z, int cell, unsigned short* table, unsigned* info){
  int left = x ? CELL(x - 1, z) : cell;
  int right = x < WORLD_W - 1 ? CELL(x + 1, z) : cell;
  int back = z ? CELL(x, z - 1) : cell;
  int front = z < WORLD_W - 1 ? CELL(x, z + 1) : cell;
  unsigned short* air[4];
  int base = cell << COLUMN_SHIFT;
  /* One side colour for both orientations, midway between their unoccluded gains. */
  int gain = (g_lighting->open[FACE_X * 4 + 3] + g_lighting->open[FACE_Z * 4 + 3]) >> 1;
  if (!outside[0]) for (int y = 0; y < WORLD_H; ++y) outside[y] = LITE_BLOCKED;
  air[0] = left == cell ? outside : g_lite + (left << COLUMN_SHIFT);
  air[1] = right == cell ? outside : g_lite + (right << COLUMN_SHIFT);
  air[2] = back == cell ? outside : g_lite + (back << COLUMN_SHIFT);
  air[3] = front == cell ? outside : g_lite + (front << COLUMN_SHIFT);
  for (int k = 0; k < MASK_WORDS; ++k){
    unsigned bits = g_present[cell * MASK_WORDS + k];
    if (!bits) continue;
    bits &= ~(g_solid[left * MASK_WORDS + k] & g_solid[right * MASK_WORDS + k] & g_solid[back * MASK_WORDS + k] & g_solid[front * MASK_WORDS + k]);
    while (bits){
      int y = k * 32 + __builtin_ctz(bits);
      bits &= bits - 1;
      int sum = 0;
      int count = 0;
      int best = 0;
      int hue = 0;
      for (int i = 0; i < 4; ++i){
        int l = air[i][y];
        if (l & LITE_BLOCKED) continue;
        int bright = table[OF_LITE(l)];
        count += 1;
        if ((bright & 255) > best){
          best = bright & 255;
          hue = bright & BY_SUN ? g_lighting->sun_hue : LITE_HUE(l);
        }
        sum += bright & 255;
      }
      struct Block* b = &g_blocks[g_vox[base + y]];
      int tile = b->tile[1] + (b->many & 2 ? ((x ^ z) & 1) + ((y & 1) ^ 1) * 2 : 0);
      /* A light-blocking transparent neighbour may leave no air sample, but a shining
       * tile still lights itself. */
      int mean = count == 1 ? sum : count == 2 ? sum >> 1 : count == 4 ? sum >> 2 : count == 3 ? sum * 341 >> 10 : 0;
      int pixel = distant(base + y, tile, mean * gain >> 8, hue, info);
      if (pixel) *info |= FACE_COLOUR;
      g_far[base + y] = (unsigned short)pixel;
    }
  }
}

/* Rebuild one column after the corner and air data are ready. The
 * changed box includes adjacent columns so exposed sides stay current. */
void light_face(int x, int z){
  int cell = CELL(x, z);
  unsigned w = g_march[cell];
  unsigned* face = g_face + (cell << FACE_SHIFT);
  int base = cell << COLUMN_SHIFT;
  int floor = MARCH_FLOOR(w);
  int ceil = MARCH_CEIL(w);
  unsigned short* day = mixed_for(g_day[cell]);
  unsigned info = 0;
  unsigned far = 0;
  int part = (x & 1) + (z & 1) * 2;
  unsigned short* v = g_vert + base;
  if (floor > 0){
    struct Block* b = &g_blocks[g_vox[base + floor - 1]];
    face[0] = corner_byte(v[floor], day) | corner_byte(v[floor + 128], day) << 8 |
              corner_byte(v[floor + 4096], day) << 16 | corner_byte(v[floor + 4224], day) << 24;
    info = (unsigned)(b->tile[0] + (b->many & 1 ? part : 0)) | (unsigned)cell_hue(g_lite[base + floor], day) << 20;
    int seen = (int)(face[0] & 252) * g_lighting->open[FACE_TOP * 4 + (face[0] & 3)] >> 8;
    far = (unsigned)distant(base + floor, (int)(info & 1023), seen, (int)(info >> 20) & 15, &info);
  }
  if (ceil < MARCH_SKY){
    struct Block* b = &g_blocks[g_vox[base + ceil]];
    face[1] = corner_byte(v[ceil], day) | corner_byte(v[ceil + 128], day) << 8 |
              corner_byte(v[ceil + 4096], day) << 16 | corner_byte(v[ceil + 4224], day) << 24;
    info |= (unsigned)(b->tile[2] + (b->many & 4 ? part : 0)) << 10 | (unsigned)cell_hue(g_lite[base + ceil - 1], day) << 24;
    int seen = (int)(face[1] & 252) * g_lighting->open[FACE_BOTTOM * 4 + (face[1] & 3)] >> 8;
    far |= (unsigned)distant(base + ceil, (int)(info >> 10) & 1023, seen, (int)(info >> 24) & 15, &info) << 16;
  }
  far_sides(x, z, cell, day, &info);
  face[3] = far;
  face[2] = info;
}

/* The game can change crystal strengths after loading a world or
 * between pieces of dawn. Only columns sampling such a texel depend on
 * this palette change. As in light_faces, publish whole colour words.
 * Concurrent readers can see either shade during the transition. */
void light_crystals(void){
  if (!g_face) return;
  for (int z = 0; z < WORLD_W; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      if (g_face[(CELL(x, z) << FACE_SHIFT) + 2] & FACE_CRYSTAL) light_face(x, z);
    }
  }
}

/* A pass over all rows takes some seconds, and the window may move meanwhile: so row n is
 * always the one with the world place n, modulo the ring, wherever it is in the window. */
static int ring_row(int n){
  int z = (n - win_z) % WORLD_W;
  return z < 0 ? z + WORLD_W : z;
}

/* Refresh the rows assigned to one worker after updating their daylight. */
void light_faces(int z0, int z1){
  for (int z = z0; z < z1; ++z) for (int x = 0; x < WORLD_W; ++x) light_face(x, ring_row(z));
}

void light_near(int x, int z, int reach, int every, int turn){
  int x0 = fx_max(x - reach, 0);
  int x1 = fx_min(x + reach, WORLD_W - 1);
  int z0 = fx_max(z - reach, 0);
  int z1 = fx_min(z + reach, WORLD_W - 1);
  while (z0 % every != turn) z0 += 1;
  for (z = z0; z <= z1; z += every) for (x = x0; x <= x1; ++x) light_face(x, z);
}

int light_way(int glow){
  int i = 0;
  while (i < 32 && fall[i] * 2 > glow) i += 1;
  return i;
}

/* A rounded strip endpoint can land one pixel inside a closed side.
 * Give such a hit the colour of an unlit wall, never a sample from a
 * previous world or before an edit. Only loads and geometry changes
 * need this reset. Daylight and palette changes preserve exposure. */
void light_face_anew(int x, int z){
  fill_words((unsigned*)(g_far + (CELL(x, z) << COLUMN_SHIFT)), 0, WORLD_H / 2);
  light_face(x, z);
}

/* Corners and faces of everything in the box that has changed. */
static void box_finish(void){
  if (box_x1 < box_x0) return;
  for (int z = box_z0; z <= box_z1 + 1; ++z){
    for (int x = box_x0; x <= box_x1 + 1; ++x) light_corners(x, z, box_y0, box_y1 + 1);
  }
  int x0 = fx_max(box_x0 - 1, 0);
  int z0 = fx_max(box_z0 - 1, 0);
  for (int z = z0; z <= fx_min(box_z1 + 1, WORLD_W - 1); ++z){
    for (int x = x0; x <= fx_min(box_x1 + 1, WORLD_W - 1); ++x) light_face_anew(x, z);
  }
}

/* ---- the day ---- */

/* How much each region counts in each column: 1 inside, blurred over BLUR columns to
 * both sides of a border, first along x, then along z. */
#define BLUR 6
/* Compute per-column weights for the four regions by box-blurring g_region over BLUR columns along x and then z. */
static void region_weights(void){
  static int line[WORLD_W];
  for (int r = 0; r < 4; ++r){
    for (int z = 0; z < WORLD_W; ++z){
      unsigned char* row = g_region + z * WORLD_W;
      int sum = 0;
      for (int x = -BLUR; x < WORLD_W; ++x){
        if (x + BLUR < WORLD_W) sum += row[x + BLUR] == r;
        else sum += row[WORLD_W - 1] == r;
        if (x < 0){
          sum += row[0] == r;
          continue;
        }
        /* The window has 2 * BLUR + 1 columns, those outside being like the edge. */
        weights[(z * WORLD_W + x) * 4 + r] = (unsigned char)(fx_min(sum, 2 * BLUR + 1) * 255 / (2 * BLUR + 1));
        sum -= x - BLUR >= 0 ? row[x - BLUR] == r : row[0] == r;
      }
    }
    for (int x = 0; x < WORLD_W; ++x){
      for (int z = 0; z < WORLD_W; ++z) line[z] = weights[(z * WORLD_W + x) * 4 + r];
      int sum = 0;
      for (int k = -BLUR; k <= BLUR; ++k) sum += line[fx_clamp(k, 0, WORLD_W - 1)];
      for (int z = 0; z < WORLD_W; ++z){
        weights[(z * WORLD_W + x) * 4 + r] = (unsigned char)(sum / (2 * BLUR + 1));
        sum += line[fx_min(z + BLUR + 1, WORLD_W - 1)] - line[fx_max(z - BLUR, 0)];
      }
    }
  }
}

void light_day(int z0, int z1){
  int* awake = g_lighting->awake;
  for (int n = z0; n < z1; ++n){
    int z = ring_row(n);
    unsigned char* w = weights + z * WORLD_W * 4;
    for (int x = 0; x < WORLD_W; ++x){
      int day = (w[0] * awake[0] + w[1] * awake[1] + w[2] * awake[2] + w[3] * awake[3]) >> 8;
      g_day[CELL(x, z)] = (unsigned char)fx_min(day, 255);
      w += 4;
    }
  }
}

/* ---- the whole world ---- */

#define PIECE_ROWS 8
#define PIECES 30                    /* WORLD_W / PIECE_ROWS */
#define SLAB_ROWS 30                 /* twice as far as the sun creeps sideways, and more */
#define SLABS 8
#define GLOW_ROWS 40                 /* a source reaches GLOW_NEAR to each side of its slab at most: */
#define GLOW_NEAR 19                 /* two slabs with one in between do not touch the same cells */
#define STEP_SUN 0
#define STEP_FLOW 1                  /* the sun creeps on within slabs */
#define STEP_SEAMS 2                 /* and over the seams between them */
#define STEP_GLOW_FAR 3              /* sources that reach too far for slabs */
#define STEP_GLOW 4                  /* those of three classes, the longest reach first: */
#define STEP_GLOW_END 10             /* first the ones in every second slab, then the others */
#define STEP_CORNERS 10
#define STEP_FACES 11
/* The least reach of each class. */
static int class_from[4] = {GLOW_NEAR + 1, 12, 8, 1};

/* Number of parallel work pieces to schedule for a world-lighting pass (STEP_*). */
int light_pieces(int step){
  if (step == STEP_FLOW) return SLABS + 1;
  if (step == STEP_SEAMS) return SLABS - 1;
  if (step == STEP_GLOW_FAR) return 1;
  if (step >= STEP_GLOW && step < STEP_GLOW_END) return WORLD_W / GLOW_ROWS / 2;
  return PIECES;
}

/* The sources among the blocks that world_rows has found. */
void light_begin(void){
  int n = 0;
  held = 1;
  later->in = 0;
  later->out = 0;
  for (int p = 0; p < FOUND_PIECES; ++p){
    for (int i = 0; i < g_found_count[p]; ++i){
      int at = g_found[p * FOUND_MAX + i];
      int x = at & 255;
      int z = at >> 8 & 255;
      int y = at >> 16;
      int reach = block_shines(x, y, z);
      if (!reach || n == SOURCES_MAX) continue;
      struct Source* s = &sources[n];
      s->x = (unsigned char)x;
      s->y = (unsigned char)y;
      s->z = (unsigned char)z;
      s->reach = (unsigned char)reach;
      s->hue = g_blocks[VOX(x, y, z)].hue;
      s->post = 0;
      n += 1;
    }
  }
  g_lighting->sources = n;
}

/* Let the sources of a class shine that stand in the rows [z0, z1). */
static void glow_class(int class, int z0, int z1){
  int from = class_from[class];
  int to = class ? class_from[class - 1] - 1 : 31;
  fresh_x0 = 0;
  fresh_y0 = 0;
  fresh_z0 = 0;
  fresh_x1 = WORLD_W - 1;
  fresh_y1 = WORLD_H - 1;
  fresh_z1 = WORLD_W - 1;
  for (int r = to; r >= from; --r){
    for (int i = 0; i < g_lighting->sources; ++i){
      struct Source* s = &sources[i];
      if (s->reach == r && s->z >= z0 && s->z < z1) glow_flood(s);
    }
  }
}

/* Run one parallel slice of a world-lighting pass: sun columns, sideways flow, seam crossing, glow classes, corners, or cached faces. */
void light_piece(int step, int piece){
  int z0 = piece * PIECE_ROWS;
  int z1 = z0 + PIECE_ROWS;
  if (step == STEP_FLOW){
    /* This piece takes longest, so it comes first. */
    if (piece == 0){
      region_weights();
      return;
    }
    piece -= 1;
  }
  if (step == STEP_FLOW || step == STEP_SEAMS){
    queue_in = 0;
    queue_out = 0;
    if (step == STEP_FLOW){
      flow_z0 = piece * SLAB_ROWS;
      flow_z1 = flow_z0 + SLAB_ROWS;
      sun_borders(flow_z0, flow_z1);
    } else {
      /* Whatever crosses a seam ends within half a slab of it. */
      int seam = (piece + 1) * SLAB_ROWS;
      flow_z0 = seam - SLAB_ROWS / 2;
      flow_z1 = seam + SLAB_ROWS / 2;
      sun_edges(seam - 1, seam + 1);
    }
    flow_z0 = 0;
    flow_z1 = WORLD_W;
    return;
  }
  if (step == STEP_GLOW_FAR){
    glow_class(0, 0, WORLD_W);
    return;
  }
  if (step >= STEP_GLOW && step < STEP_GLOW_END){
    int slab = piece * 2 + (step - STEP_GLOW) % 2;
    glow_class(1 + (step - STEP_GLOW) / 2, slab * GLOW_ROWS, (slab + 1) * GLOW_ROWS);
    return;
  }
  if (step == STEP_FACES) light_day(z0, z1);
  for (int z = z0; z < z1; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      if (step == STEP_SUN) light_sun_first(CELL(x, z));
      else if (step == STEP_CORNERS) light_corners(x, z, 1, WORLD_H - 1);
      else light_face_anew(x, z);
    }
  }
}

void light_world(void){
  for (int step = 0; step < LIGHT_STEPS; ++step) crew_job(JOB_LIGHT, step, light_pieces(step));
  held = 0;
}

/* The two halves of it that a window of the endless world needs, whose glow glow.c works out:
 * the sun when light_sun_first has been everywhere, and corners and faces. */
void light_sun_all(void){
  crew_job(JOB_LIGHT, STEP_FLOW, light_pieces(STEP_FLOW));
  crew_job(JOB_LIGHT, STEP_SEAMS, light_pieces(STEP_SEAMS));
}

void light_faces_all(void){
  crew_job(JOB_LIGHT, STEP_CORNERS, PIECES);
  crew_job(JOB_LIGHT, STEP_FACES, PIECES);
}

/* ---- changes ----
 *
 * What a change does to the sun is worked out at once: it is seldom much. Glow is
 * another matter, a lamp lights ten thousand cells; so that is noted, and somebody who
 * has time does it (light_work): one entry after the other, in the order in which they
 * came, always by one process alone. What has become free of a block gets its glow at
 * once from its neighbours, so that nothing is black in the meantime. */
#define BOX_MOST 200000              /* cells; a larger one keeps a process too long */

/* Would two boxes be hardly more work as one? */
static int belong_together(struct Later* e, int x0, int y0, int z0, int x1, int y1, int z1){
  int own = (e->x1 - e->x0 + 1) * (e->y1 - e->y0 + 1) * (e->z1 - e->z0 + 1);
  int new = (x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1);
  int both = (fx_max(e->x1, x1) - fx_min(e->x0, x0) + 1) * (fx_max(e->y1, y1) - fx_min(e->y0, y0) + 1) * (fx_max(e->z1, z1) - fx_min(e->z0, z0) + 1);
  return both < BOX_MOST && both <= fx_max(own, new) + (fx_max(own, new) >> 1);
}

/* Let an entry cover another box as well. */
static void widen(struct Later* e, int x0, int y0, int z0, int x1, int y1, int z1, int all){
  e->x0 = (unsigned char)fx_min(e->x0, x0);
  e->y0 = (unsigned char)fx_min(e->y0, y0);
  e->z0 = (unsigned char)fx_min(e->z0, z0);
  e->x1 = (unsigned char)fx_max(e->x1, x1);
  e->y1 = (unsigned char)fx_max(e->y1, y1);
  e->z1 = (unsigned char)fx_max(e->z1, z1);
  e->all |= all;
}

/* Note a box. A gate that moves changes many blocks beside each other: boxes that are much
 * the same wait as one. The first entry may be in somebody's hands and is left alone; the
 * others are only begun when the game says so between two ticks. If the list is full, the
 * last box grows by the new one. */
static void note_box(int x0, int y0, int z0, int x1, int y1, int z1, int all){
  if (held) return;
  x0 = fx_max(x0, 0);
  y0 = fx_max(y0, 0);
  z0 = fx_max(z0, 0);
  x1 = fx_min(x1, WORLD_W - 1);
  y1 = fx_min(y1, WORLD_H - 1);
  z1 = fx_min(z1, WORLD_W - 1);
  for (int i = later->in - 1; i > later->out; --i){
    struct Later* e = &later->entry[i & (LATER_MAX - 1)];
    if (e->all != all || !belong_together(e, x0, y0, z0, x1, y1, z1)) continue;
    widen(e, x0, y0, z0, x1, y1, z1, all);
    return;
  }
  if (later->in - later->out >= LATER_MAX - 1){
    widen(&later->entry[(later->in - 1) & (LATER_MAX - 1)], x0, y0, z0, x1, y1, z1, all);
    return;
  }
  struct Later* e = &later->entry[later->in & (LATER_MAX - 1)];
  e->x0 = (unsigned char)x0;
  e->y0 = (unsigned char)y0;
  e->z0 = (unsigned char)z0;
  e->x1 = (unsigned char)x1;
  e->y1 = (unsigned char)y1;
  e->z1 = (unsigned char)z1;
  e->all = (unsigned char)all;
  later->in += 1;
}

int light_waiting(void){ return glow_on ? 0 : later->in - later->out; }

/* The straight sun of a box's columns, and what flows into and out of them. */
static void sun_box(struct Later* e){
  queue_in = 0;
  queue_out = 0;
  for (int z = e->z0; z <= e->z1; ++z) for (int x = e->x0; x <= e->x1; ++x) sun_column(x, z);
  for (int z = fx_max(e->z0 - 1, 0); z <= fx_min(e->z1 + 1, WORLD_W - 1); ++z){
    for (int x = fx_max(e->x0 - 1, 0); x <= fx_min(e->x1 + 1, WORLD_W - 1); ++x){
      unsigned short* lite = g_lite + (CELL(x, z) << COLUMN_SHIFT);
      for (int y = 0; y < WORLD_H; ++y) if (LITE_SUN(lite[y]) > 1 && !(lite[y] & LITE_BLOCKED)) enqueue(x, y, z);
      if (((queue_in - queue_out) & QUEUE_MASK) > QUEUE_MAX / 2) sun_flow(1);
    }
  }
  sun_flow(1);
}

void light_work(void){
  if (later->in == later->out) return;
  struct Later* e = &later->entry[later->out & (LATER_MAX - 1)];
  box_empty();
  if (e->all) sun_box(e);
  glow_box(e->x0, e->y0, e->z0, e->x1, e->y1, e->z1);
  box_finish();
  later->out += 1;
}

void light_add(int x, int y, int z, int reach, int hue){
  if (glow_on){
    glow_add(x, y, z, reach, hue);
    return;
  }
  struct Source* s = source_new(x, y, z, reach, hue);
  if (!s) return;
  s->post = 1;
  note_box(x - reach, y - reach, z - reach, x + reach, y + reach, z + reach, 0);
}

void light_remove(int x, int y, int z){
  if (glow_on){
    glow_remove(x, y, z);
    return;
  }
  struct Source* s = source_at(x, y, z);
  if (!s) return;
  int r = s->reach;
  s->reach = 0;
  note_box(x - r, y - r, z - r, x + r, y + r, z + r, 0);
}

/* How far around a place light can change if something is put there or taken away:
 * the reach of the farthest-reaching source whose light gets there. */
static int glow_span(int x, int y, int z){
  int span = 0;
  for (int i = 0; i < g_lighting->sources; ++i){
    struct Source* s = &sources[i];
    int r = s->reach;
    int dx = s->x - x;
    int dy = s->y - y;
    int dz = s->z - z;
    if (r > span && dx * dx + dy * dy + dz * dz < r * r) span = r;
  }
  return span;
}

/* A cell that light can enter again takes glow from its neighbours, two levels less,
 * and hands it on. */
static void glow_open(int x, int y, int z){
  int head = 0;
  int tail = 1;
  queue[0] = PLACE_WORD(x, y, z);
  while (head < tail && tail < 4000){
    int at = queue[head++];
    x = at & 255;
    z = (at >> 8) & 255;
    y = at >> 16;
    int index = (CELL(x, z) << COLUMN_SHIFT) + y;
    int best = 0;
    for (int i = 0; i < 6; ++i){
      int lite = lite_at(x + side_x[i], y + side_y[i], z + side_z[i]);
      if (!(lite & LITE_BLOCKED) && LITE_GLOW(lite) > LITE_GLOW(best)) best = lite;
    }
    if (LITE_GLOW(best) < LITE_GLOW(g_lite[index]) + 3) continue;
    g_lite[index] = (unsigned short)((g_lite[index] & 0xFE00) | (best & 0x1E0) | (LITE_GLOW(best) - 2));
    box_add(x, y, z);
    for (int i = 0; i < 6; ++i){
      int nx = x + side_x[i];
      int ny = y + side_y[i];
      int nz = z + side_z[i];
      int lite = lite_at(nx, ny, nz);
      if (!(lite & LITE_BLOCKED) && LITE_GLOW(lite) + 4 < LITE_GLOW(best)) queue[tail++] = PLACE_WORD(nx, ny, nz);
    }
  }
}

/* The list of sources after a change of the block at a place; returns how far around it the
 * glow of the block that was there or of the new one goes. */
static int change_source(int x, int y, int z, int before, int now){
  int span = 0;
  int shines = g_blocks[now].light;
  if (before == BLOCK_LAVA){
    /* The others of its square may have to shine for themselves now. */
    for (int i = 0; i < 4; ++i){
      int nx = (x & ~1) + (i & 1);
      int nz = (z & ~1) + (i >> 1);
      if (world_get(nx, y, nz) == BLOCK_LAVA && block_shines(nx, y, nz) && !source_at(nx, y, nz)) source_new(nx, y, nz, g_blocks[before].light, g_blocks[before].hue);
    }
  }
  if (shines == g_blocks[before].light && (!shines || g_blocks[now].hue == g_blocks[before].hue)) return 0;
  struct Source* s = source_at(x, y, z);
  if (s){
    span = s->reach;
    s->reach = 0;
  }
  if (shines){
    source_new(x, y, z, shines, g_blocks[now].hue);
    span = fx_max(span, shines);
  }
  return span;
}

void light_change(int x, int y, int z, int before){
  if (glow_on){
    glow_change(x, y, z, before);
    return;
  }
  int index = (CELL(x, z) << COLUMN_SHIFT) + y;
  int now = g_vox[index];
  int was = g_lite[index];
  int stops = g_blocks[now].flags & BF_OPAQUE;
  int stopped = g_blocks[before].flags & BF_OPAQUE;
  int span = 0;
  if (held){
    change_source(x, y, z, before, now);
    return;
  }
  box_empty();
  box_add(x, y, z);
  queue_in = 0;
  queue_out = 0;
  if (stops && !stopped){
    g_lite[index] = LITE_BLOCKED | LITE_SEEN;
    if (LITE_SUN(was)) sun_close(x, y, z, LITE_SUN(was));
    if (LITE_GLOW(was)) span = glow_span(x, y, z);
  } else if (!stops && stopped){
    g_lite[index] = (unsigned short)(now == BLOCK_AIR ? 0 : LITE_SEEN);
    sun_open(x, y, z);
    glow_open(x, y, z);
  } else if (!stops) g_lite[index] = (unsigned short)((was & ~LITE_SEEN) | (now == BLOCK_AIR ? 0 : LITE_SEEN));
  span = fx_max(span, change_source(x, y, z, before, now));
  if (span) note_box(x - span, y - span, z - span, x + span, y + span, z + span, 0);
  box_finish();
}

void light_box(int x0, int y0, int z0, int x1, int y1, int z1){
  if (glow_on){
    glow_box_changed(x0, y0, z0, x1, y1, z1);
    return;
  }
  /* Sources that are gone, and new ones. */
  for (int i = 0; i < g_lighting->sources; ++i){
    struct Source* s = &sources[i];
    if (s->reach == 0 || s->x < x0 || s->x > x1 || s->y < y0 || s->y > y1 || s->z < z0 || s->z > z1) continue;
    if (!s->post && block_shines(s->x, s->y, s->z) != s->reach) s->reach = 0;
  }
  for (int z = fx_max(z0, 0); z <= fx_min(z1, WORLD_W - 1); ++z){
    for (int x = fx_max(x0, 0); x <= fx_min(x1, WORLD_W - 1); ++x){
      unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
      for (int y = fx_max(y0, 0); y <= fx_min(y1, WORLD_H - 1); ++y){
        struct Block* b = &g_blocks[col[y]];
        if (b->light && block_shines(x, y, z) && !source_at(x, y, z)) source_new(x, y, z, b->light, b->hue);
      }
    }
  }
  note_box(x0 - 4, y0 - 4, z0 - 4, x1 + 4, y1 + 4, z1 + 4, 1);
}
