/* Loading a chamber and answering questions about its cells. */
#include "level.h"
#include "fx.h"
#include "plat.h"
#include "raster.h"

struct LevelHeader* lv;
unsigned char* lv_cells;
struct LevelBox* lv_boxes;
struct LevelOpening* lv_opens;
struct LevelSurface* lv_surfs;
unsigned char* lv_tiles;
unsigned char* lv_light;
unsigned char* lv_probes;
struct LevelEntity* lv_ents;
struct LevelDecal* lv_decals;

int level_init(void){
  lv = (struct LevelHeader*)plat_shared_pages(LEVEL_MAX_BYTES);
  return lv ? 0 : -1;
}

void level_bind(void){
  char* base = (char*)lv;
  lv_cells = (unsigned char*)(base + lv->off_cells);
  lv_boxes = (struct LevelBox*)(base + lv->off_boxes);
  lv_opens = (struct LevelOpening*)(base + lv->off_opens);
  lv_surfs = (struct LevelSurface*)(base + lv->off_surfs);
  lv_tiles = (unsigned char*)(base + lv->off_tiles);
  lv_light = (unsigned char*)(base + lv->off_light);
  lv_probes = (unsigned char*)(base + lv->off_probes);
  lv_ents = (struct LevelEntity*)(base + lv->off_ents);
  lv_decals = (struct LevelDecal*)(base + lv->off_decals);
}

int level_load(char* path){
  int n = 0;
  struct LevelHeader* file = (struct LevelHeader*)plat_map_file(path, &n);
  if (n < (int)sizeof(struct LevelHeader) || n > LEVEL_MAX_BYTES || file->magic != LEVEL_MAGIC || file->version != LEVEL_VERSION || file->bytes != n){
    int args[3];
    args[0] = (int)path;
    args[1] = n;
    args[2] = LEVEL_VERSION;
    plat_log("cleave: chamber file %s: read %d bytes, not a version %d chamber\n", args);
    return -1;
  }
  /* The workers cannot see the mapping, and doors change the cells. */
  copy_rows(lv, file, (n + 63) >> 6);
  level_bind();
  return 0;
}

int level_cell_box(int cx, int cy, int cz){
  if (cx < 0 || cy < 0 || cz < 0 || cx >= lv->nx || cy >= lv->ny || cz >= lv->nz) return -1;
  int c = lv_cells[(cz*lv->ny + cy)*lv->nx + cx];
  return c - 1;
}

int level_box_at(int x, int y, int z){
  return level_cell_box(x >> 16, y >> 16, z >> 16);
}

int level_wall_mat(int cx, int cy, int cz, int d){
  int c[3];
  int box = level_cell_box(cx, cy, cz);
  if (box < 0) return MAT_NONE;
  int si = lv_boxes[box].surf[d];
  if (si < 0) return MAT_NONE;
  int a = d >> 1;
  int edge = (d & 1) ? lv_boxes[box].lo[a] : lv_boxes[box].hi[a] - 1;
  c[0] = cx;
  c[1] = cy;
  c[2] = cz;
  if (c[a] != edge) return MAT_NONE;
  struct LevelSurface* s = &lv_surfs[si];
  int tb = c[s->b] - s->b0;
  int tc = c[s->c] - s->c0;
  if (tb < 0 || tc < 0 || tb >= s->w || tc >= s->h) return MAT_NONE;
  return lv_tiles[s->tiles + tc*s->w + tb];
}

unsigned char* level_probe(int x, int y, int z, int d){
  int cx = fx_clamp(x >> 16, 0, lv->nx - 1);
  int cy = fx_clamp(y >> 16, 0, lv->ny - 1);
  int cz = fx_clamp(z >> 16, 0, lv->nz - 1);
  return lv_probes + ((cz*lv->ny + cy)*lv->nx + cx)*18 + d*3;
}
