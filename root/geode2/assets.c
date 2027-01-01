/* What comes from files and is only looked at: pictures and colours
 * (tools/gen_textures.py), icons (tools/icons.py). */
#include "geo.h"
#include "plat.h"
#include "assets.h"
#include "held.h"
#include "book_data.h"
#include "sand_blocks.h"
#include "s_icons.h"
#include "s_held.h"

unsigned short g_palette[256];
unsigned char g_kind[256];
unsigned char* g_textures;
unsigned char* g_mips;
unsigned char* g_tile_mean;
unsigned char* g_tile_shine;
unsigned* g_icons;
unsigned* g_sand_icons;
unsigned* g_sand_held;
unsigned* g_held;
unsigned* g_book;

#define TEX_MAGIC 0x32584554
#define TEX_HEAD 776                 /* two words, 256 half words, 256 bytes */
#define ICON_MAGIC 0x324E4349

/* The ordinary colour nearest to a 12-bit one; asked for thousands of times when
 * the small pictures are made, so the answers are kept (0: not asked yet). */
static unsigned char* nearest;
/* Return the closest non-glowing palette index to a 12-bit BGR colour, caching each query. */
int nearest_colour(int bgr){
  if (nearest[bgr]) return nearest[bgr];
  int r = bgr & 15;
  int g = (bgr >> 4) & 15;
  int b = (bgr >> 8) & 15;
  int best = 0;
  int least = 10000;
  for (int i = 1; i < 256; ++i){
    if (g_kind[i]) continue;
    int c = g_palette[i];
    int dr = (c & 15) - r;
    int dg = ((c >> 4) & 15) - g;
    int db = ((c >> 8) & 15) - b;
    int off = dr * dr * 3 + dg * dg * 4 + db * db * 2;
    if (off < least){
      least = off;
      best = i;
    }
  }
  nearest[bgr] = (unsigned char)best;
  return best;
}

/* The pictures at half their size, for faces that are some way off: 64 texels a
 * tile. A texel is the mean of four; if two of the four shine, it shines; if three
 * are holes, it is one. */
static void make_mips(unsigned char* from, unsigned char* to, int tiles){
  for (int t = 0; t < tiles; ++t){
    for (int u = 0; u < 16; u += 2){
      for (int v = 0; v < 16; v += 2){
        int r = 0;
        int g = 0;
        int b = 0;
        int shine = 0;
        int many = 0;
        int holes = 0;
        for (int i = 0; i < 4; ++i){
          int k = from[(u + (i & 1)) * 16 + v + (i >> 1)];
          int c = g_palette[k];
          holes += k == 0;
          r += c & 15;
          g += (c >> 4) & 15;
          b += (c >> 8) & 15;
          if (g_kind[k]){
            many += 1;
            shine = k;
          }
        }
        int solid = holes == 4 ? 1 : 4 - holes;
        r = (r + solid / 2) / solid;
        g = (g + solid / 2) / solid;
        b = (b + solid / 2) / solid;
        *to++ = (unsigned char)(holes >= 3 ? 0 : many >= 2 ? shine : nearest_colour(r | g << 4 | b << 8));
      }
    }
    from += 256;
  }
}

/* The pictures of both sets of blocks, one after the other in one stretch of memory each. */
struct Pictures {
  unsigned char* texels;
  unsigned char* mips;
  unsigned char* mean;
  unsigned char* shine;
  int tiles;
};
static struct Pictures pictures[2];

int g_tiles;
struct Block* g_blocks;
int g_block_set = -1;
static int* set_wanted;              /* shared: what blocks_use was told last */

/* Point everything that hangs on the set of blocks to this one's. */
static void take_set(int set){
  struct Pictures* p = &pictures[set];
  g_block_set = set;
  g_blocks = set == SET_SAND ? sand_blocks : story_blocks;
  g_textures = p->texels;
  g_mips = p->mips;
  g_tile_mean = p->mean;
  g_tile_shine = p->shine;
  g_tiles = p->tiles;
  world_blocks();
  render_blocks();
}

void blocks_use(int set){
  if (!set_wanted) set_wanted = (int*)plat_shared_alloc(4);
  if (set_wanted) *set_wanted = set;
  take_set(set);
}

void blocks_follow(void){ if (*set_wanted != g_block_set) take_set(*set_wanted); }

int blocks_there(int set){ return pictures[set].texels != NULL; }

#define ALIKE 420                    /* less than two of the sixteen steps of a channel, times 256 */
/* A picture in four parts, two by two blocks. Far away each part is one colour, the nearest of the
 * palette's: parts that hardly differ may get a red one and an orange one, and a wall of bricks
 * becomes a draughtboard. So where the four are nearly alike they get the same. */
static void even_out(struct Pictures* p, int first){
  int part[4][3];
  int all[3];
  for (int c = 0; c < 3; ++c) all[c] = 0;
  for (int k = 0; k < 4; ++k){
    unsigned char* tile = p->texels + (first + k) * 256;
    for (int c = 0; c < 3; ++c) part[k][c] = 0;
    for (int i = 0; i < 256; ++i){
      int colour = g_palette[tile[i]];
      part[k][0] += colour & 15;
      part[k][1] += (colour >> 4) & 15;
      part[k][2] += (colour >> 8) & 15;
    }
    for (int c = 0; c < 3; ++c) all[c] += part[k][c];
  }
  for (int c = 0; c < 3; ++c) for (int k = 0; k < 4; ++k) if (fx_abs(part[k][c] * 4 - all[c]) > ALIKE * 4) return;
  int mean = nearest_colour(all[0] + 512 >> 10 | (all[1] + 512 >> 10) << 4 | (all[2] + 512 >> 10) << 8);
  for (int k = 0; k < 4; ++k) p->mean[first + k] = (unsigned char)mean;
}

int textures_load(int set, char* path){
  struct Pictures* p = &pictures[set];
  struct Block* blocks = set == SET_SAND ? sand_blocks : story_blocks;
  int tiles = set == SET_SAND ? SAND_TILES : TILE_COUNT;
  int bytes = 0;
  unsigned char* file = (unsigned char*)plat_map_file(path, &bytes);
  unsigned* head = (unsigned*)file;
  if (!file || bytes < TEX_HEAD || head[0] != TEX_MAGIC || (int)head[1] != tiles ||
      bytes < TEX_HEAD + tiles * 258){
    int args[2];
    args[0] = (int)path;
    args[1] = tiles;
    plat_log("geode2: %s is missing or does not hold %d tiles (run tools/gen_textures.py and gen_sand_textures.py)\n", args);
    return -1;
  }
  /* Both have the same palette. */
  unsigned short* colours = (unsigned short*)(file + 8);
  for (int i = 0; i < 256; ++i){
    g_palette[i] = colours[i];
    g_kind[i] = file[520 + i];
  }
  p->tiles = tiles;
  p->texels = (unsigned char*)plat_shared_pages(tiles * 256);
  p->mips = (unsigned char*)plat_shared_pages(tiles * 64);
  if (!nearest) nearest = (unsigned char*)plat_alloc(4096);
  if (!p->texels || !p->mips || !nearest) return -1;
  copy_words((unsigned*)p->texels, (unsigned*)(file + TEX_HEAD), tiles * 64);
  p->mean = (unsigned char*)plat_shared_alloc(tiles * 2);
  if (!p->mean) return -1;
  p->shine = p->mean + tiles;
  unsigned char* means = file + TEX_HEAD + tiles * 256;
  for (int i = 0; i < tiles * 2; ++i) p->mean[i] = means[i];
  /* Colour 0 is a hole; in the pictures of solid blocks, and as the mean of any, it
   * becomes the darkest of the others. */
  int dark = nearest_colour(0);
  for (int i = 0; i < tiles; ++i) if (p->mean[i] == 0) p->mean[i] = (unsigned char)dark;
  for (int b = 0; b < 256; ++b){
    if (blocks[b].flags & BF_CLEAR) continue;
    for (int f = 0; f < 3; ++f){
      unsigned char* tile = p->texels + blocks[b].tile[f] * 256;
      int many = (blocks[b].many >> f) & 1 ? 1024 : 256;
      for (int i = 0; i < many; ++i) if (tile[i] == 0) tile[i] = (unsigned char)dark;
      if (many > 256) even_out(p, blocks[b].tile[f]);
    }
  }
  make_mips(p->texels, p->mips, tiles);
  if (set == g_block_set) take_set(set);
  return 0;
}

/* A file of so many small pictures, or NULL if it is not one. */
static unsigned* icon_file(char* path, int count, char* tool){
  int bytes = 0;
  unsigned* file = (unsigned*)plat_map_file(path, &bytes);
  if (file && bytes >= 8 && file[0] == ICON_MAGIC && (int)file[1] == count) return file;
  int args[2];
  args[0] = (int)path;
  args[1] = (int)tool;
  plat_log("geode2: %s is missing or not up to date (run tools/%s)\n", args);
  return NULL;
}

int icons_load(char* path){
  g_icons = icon_file(path, ICON_COUNT, "icons.py");
  return g_icons ? 0 : -1;
}

int sand_icons_load(char* path){
  g_sand_icons = icon_file(path, SICON_COUNT, "sand_icons.py");
  if (!g_sand_icons) return -1;
  g_sand_held = icon_file("/geode2/data/sandheld.dat", SH_COUNT, "sand_held.py");
  return g_sand_held ? 0 : -1;
}

/* Map held.dat (first-person held tool sprites) after validating magic and count; 0 or -1. */
int held_load(char* path){
  int bytes = 0;
  unsigned* file = (unsigned*)plat_map_file(path, &bytes);
  if (!file || bytes < 8 || file[0] != HELD_MAGIC || (int)file[1] != HELD_COUNT){
    int args[1];
    args[0] = (int)path;
    plat_log("geode2: %s is missing or not up to date (run tools/held.py)\n", args);
    return -1;
  }
  g_held = file;
  return 0;
}

/* Map book.dat (picture-book plates) after validating magic and page count; 0 or -1. */
int book_load(char* path){
  int bytes = 0;
  unsigned* file = (unsigned*)plat_map_file(path, &bytes);
  if (!file || bytes < 8 || file[0] != BOOK_MAGIC || (int)file[1] != BOOK_PAGES){
    int args[1];
    args[0] = (int)path;
    plat_log("geode2: %s is missing or not up to date (run tools/book.py)\n", args);
    return -1;
  }
  g_book = file;
  return 0;
}
