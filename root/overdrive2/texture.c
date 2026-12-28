/* Finding pictures by their names (texture.h). */
#include "../crt/string.h"
#include "fx.h"
#include "plat.h"
#include "span.h"

#define PICTURES_MAGIC 0x58455444    /* "DTEX" */

struct Picture g_textures[TEXTURES_MAX];

/* The head of data/pictures.tex, and its table. */
struct PicturesHead {
  int magic;
  int version;
  int count;
  int spare;
};
/* One texture directory entry in data/pictures.tex: name offset, size log2, flags, mean colour, and data offset. */
struct PictureEntry {
  int name;
  int log2;
  int flags;
  int mean;
  int data;
  int spare[3];
};
static struct PicturesHead* pictures;

#ifndef HOST_BUILD
/* Page-aligned images in tools/pictures.py include all smaller levels. */
#define LARGE_PAGES 6
#define SMALL_PAGES 2

/* Each entry counts consecutive pages already read, starting with
 * the palette and the smallest mips. The parent retains this across
 * changes of region. Forked workers never update these counts. */
static unsigned char* warmed;
static int bound[TEXTURES_MAX];
static int material;
static int next_picture;
static int pass;

/* Give priority to all levels of the current region. For the rest of
 * the file, read the small views of every picture before the big ones. */
int picture_warm(int local){
  if (!warmed) return 0;
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  volatile unsigned char* file = (volatile unsigned char*)pictures;
  while (material < g_region.head->ntex){
    int i = bound[material];
    if (i >= 0 && warmed[i] < (e[i].log2 == 7 ? LARGE_PAGES : SMALL_PAGES)){
      file[e[i].data + warmed[i] * PICTURE_PAGE];
      ++warmed[i];
      return 1;
    }
    ++material;
  }
  if (local) return 0;
  while (pass < LARGE_PAGES){
    if (next_picture == pictures->count){
      next_picture = 0;
      ++pass;
      continue;
    }
    int i = next_picture++;
    if (warmed[i] != pass || (pass >= SMALL_PAGES && e[i].log2 != 7)) continue;
    file[e[i].data + pass * PICTURE_PAGE];
    ++warmed[i];
    return 1;
  }
  return 0;
}
#endif

/* Keep the mapped directory alive across region changes. */
int pictures_load(char* path){
  int bytes;
  pictures = (struct PicturesHead*)plat_map_file(path, &bytes);
  if (!pictures || pictures->magic != PICTURES_MAGIC) return -1;
#ifndef HOST_BUILD
  /* Private zeroed counts. A failed allocation only disables warming. */
  warmed = plat_alloc(pictures->count);
#endif
  return 0;
}

/* Search only the currently mapped catalogue. */
int picture_find(char* name){
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  for (int i = 0; i < pictures->count; ++i)
    if (!strcmp((char*)pictures + e[i].name, name)) return i;
  return -1;
}

/* Each largest mip starts on its own page after the smaller levels. */
void picture_at(struct Picture* p, unsigned char* at, int log2, int flags){
  p->palette = (unsigned*)at;
  p->log2 = log2;
  p->flags = flags;
  p->level[3] = at + 1024;           /* 16 x 16 */
  if (log2 == 7){
    p->level[2] = at + 1280;
    p->level[1] = at + 4096;
    p->level[0] = at + 8192;
  } else {
    p->level[2] = at + 1024;
    p->level[1] = at + 1280;
    p->level[0] = at + 4096;
  }
}

/* Bind an auxiliary texture outside the current road table. */
int picture_named(char* name, struct Picture* p){
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  int k = picture_find(name);
  if (k < 0) return -1;
  picture_at(p, (unsigned char*)pictures + e[k].data, e[k].log2, e[k].flags);
  p->mean = e[k].mean;
  return 0;
}

/* What textures_turn needs of the open region, and the state its pictures are in. */
static char* turn_names;
static int* turn_offsets;
static int turn_count;
static int turned;

void textures_turn(int state){
  if (state == turned) return;
  turned = state;
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  for (int i = 0; i < turn_count; ++i){
    char name[32];
    int n = 0;
    for (char* p = turn_names + turn_offsets[i]; *p && n < 31; ++p) name[n++] = *p;
    name[n] = 0;
    if (n < 3 || name[n - 1] != '0' || name[n - 2] != '_') continue;
    name[n - 1] = (char)('0' + state);
    int k = picture_find(name);
    if (k < 0) continue;
    picture_at(&g_textures[i], (unsigned char*)pictures + e[k].data, e[k].log2, e[k].flags);
    if (!strcmp(name, "tide_flat_2")) g_textures[i].flags |= PICTURE_SEA;
    g_textures[i].mean = e[k].mean;
  }
}

/* Resolve material-specific effects here to avoid string tests per face. */
void textures_for(char* names, int* offsets, int count){
#ifndef HOST_BUILD
  material = 0;
#endif
  turn_names = names;
  turn_offsets = offsets;
  turn_count = fx_min(count, TEXTURES_MAX);
  turned = 0;
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  for (int i = 0; i < count && i < TEXTURES_MAX; ++i){
    char* name = names+offsets[i];
    if (!strcmp(name,"film")){
      /* A projector uses the current shared film page, never a DTEX.
       * Give a wall without FACE_FILM a safe, black 16 by 16 backing
       * in case the author omitted the projection flag. */
      static unsigned char black[256];
      static unsigned ink[256];
      static struct Picture screen;
      screen.log2 = 4;
      screen.level[0] = black;
      screen.palette = ink;
#ifndef HOST_BUILD
      bound[i] = -1;
#endif
      g_textures[i] = screen;
      continue;
    }
    int k = picture_find(name);
    if (k < 0){
      int args[1];
      args[0] = (int)(names + offsets[i]);
      plat_log("overdrive2: there is no picture %s\n", args);
      k = 0;
    }
#ifndef HOST_BUILD
    bound[i] = k;
#endif
    picture_at(&g_textures[i], (unsigned char*)pictures + e[k].data, e[k].log2, e[k].flags);
    if (!strcmp(name,"sea")) g_textures[i].flags |= PICTURE_SEA;
    if (!strcmp(name,"salt") || !strcmp(name,"salt_wet") || !strcmp(name,"salt_dawn")) g_textures[i].flags |= PICTURE_MIRROR;
    if (!strcmp(name,"post") || !strcmp(name,"lamp_post") || !strcmp(name,"rail"))
      g_textures[i].flags |= PICTURE_POST;
    g_textures[i].mean = e[k].mean;
  }
}
