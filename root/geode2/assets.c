/* What comes from files and is only looked at: pictures and colours
 * (tools/gen_textures.py), icons (tools/icons.py). */
#include "geo.h"
#include "plat.h"
#include "assets.h"
#include "held.h"
#include "book_data.h"

unsigned short g_palette[256];
unsigned char g_kind[256];
unsigned char* g_textures;
unsigned char* g_mips;
unsigned char* g_tile_mean;
unsigned char* g_tile_shine;
unsigned* g_icons;
unsigned* g_held;
unsigned* g_book;

#define TEX_MAGIC 0x32584554
#define TEX_HEAD 776                 /* two words, 256 half words, 256 bytes */
#define ICON_MAGIC 0x324E4349

/* The ordinary colour nearest to a 12-bit one; asked for thousands of times when
 * the small pictures are made, so the answers are kept (0: not asked yet). */
static unsigned char* nearest;
/* Return the closest non-glowing palette index to a 12-bit BGR colour, caching each query. */
static int nearest_colour(int bgr){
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
static void make_mips(int tiles){
  unsigned char* from = g_textures;
  unsigned char* to = g_mips;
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

int textures_load(char* path){
  int bytes = 0;
  unsigned char* file = (unsigned char*)plat_map_file(path, &bytes);
  unsigned* head = (unsigned*)file;
  if (!file || bytes < TEX_HEAD || head[0] != TEX_MAGIC || (int)head[1] != TILE_COUNT ||
      bytes < TEX_HEAD + TILE_COUNT * 258){
    int args[2];
    args[0] = (int)path;
    args[1] = TILE_COUNT;
    plat_log("geode2: %s is missing or does not hold %d tiles (run tools/gen_textures.py)\n", args);
    return -1;
  }
  unsigned short* colours = (unsigned short*)(file + 8);
  for (int i = 0; i < 256; ++i){
    g_palette[i] = colours[i];
    g_kind[i] = file[520 + i];
  }
  g_textures = (unsigned char*)plat_shared_pages(TILE_COUNT * 256);
  g_mips = (unsigned char*)plat_shared_pages(TILE_COUNT * 64);
  nearest = (unsigned char*)plat_alloc(4096);
  if (!g_textures || !g_mips || !nearest) return -1;
  copy_words((unsigned*)g_textures, (unsigned*)(file + TEX_HEAD), TILE_COUNT * 64);
  g_tile_mean = (unsigned char*)plat_shared_alloc(TILE_COUNT * 2);
  if (!g_tile_mean) return -1;
  g_tile_shine = g_tile_mean + TILE_COUNT;
  unsigned char* means = file + TEX_HEAD + TILE_COUNT * 256;
  for (int i = 0; i < TILE_COUNT * 2; ++i) g_tile_mean[i] = means[i];
  /* Colour 0 is a hole; in the pictures of solid blocks, and as the mean of any, it
   * becomes the darkest of the others. */
  int dark = nearest_colour(0);
  for (int i = 0; i < TILE_COUNT; ++i) if (g_tile_mean[i] == 0) g_tile_mean[i] = (unsigned char)dark;
  for (int b = 0; b < 256; ++b){
    if (g_blocks[b].flags & BF_CLEAR) continue;
    for (int f = 0; f < 3; ++f){
      unsigned char* tile = g_textures + g_blocks[b].tile[f] * 256;
      int many = (g_blocks[b].many >> f) & 1 ? 1024 : 256;
      for (int i = 0; i < many; ++i) if (tile[i] == 0) tile[i] = (unsigned char)dark;
    }
  }
  make_mips(TILE_COUNT);
  return 0;
}

/* Map icons.dat into memory after checking its header magic and icon count; 0 or -1. */
int icons_load(char* path){
  int bytes = 0;
  unsigned* file = (unsigned*)plat_map_file(path, &bytes);
  if (!file || bytes < 8 || file[0] != ICON_MAGIC || (int)file[1] != ICON_COUNT){
    int args[1];
    args[0] = (int)path;
    plat_log("geode2: %s is missing or not up to date (run tools/icons.py)\n", args);
    return -1;
  }
  g_icons = file;
  return 0;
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
