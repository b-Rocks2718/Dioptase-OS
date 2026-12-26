/* Loading regions and answering questions about their cells. */
#include "level.h"
#include "fx.h"
#include "plat.h"
#include "raster.h"

struct Slot* slots;

int level_init(void){
  slots = (struct Slot*)plat_shared_alloc(SLOTS * sizeof(struct Slot));
  if (!slots) return -1;
  for (int k = 0; k < SLOTS; k++){
    struct Slot* s = &slots[k];
    s->region = -1;
    s->x0 = k * SLOT_CELLS;
    s->nx = 0;
    s->h = (struct LevelHeader*)plat_shared_pages(LEVEL_MAX_BYTES);
    if (!s->h) return -1;
  }
  return 0;
}

void level_drop(int k){
  slots[k].region = -1;
  slots[k].nx = 0;
}

/* Turn the numbers and offsets of a region into addresses, and shift it to its
 * place in the world. */
static void settle_in(struct Slot* s, int k){
  struct LevelHeader* h = s->h;
  char* base = (char*)h;
  struct LevelOpening* opens = (struct LevelOpening*)(base + h->off_opens);
  s->cells = (unsigned short*)(base + h->off_cells);
  s->probe_at = (unsigned short*)(base + h->off_probe_at);
  s->boxes = (struct LevelBox*)(base + h->off_boxes);
  s->surfs = (struct LevelSurface*)(base + h->off_surfs);
  s->probes = (unsigned char*)(base + h->off_probes);
  s->ents = (struct LevelEntity*)(base + h->off_ents);
  s->decals = (struct LevelDecal*)(base + h->off_decals);
  s->links = (struct LevelLink*)(base + h->off_links);
  for (int i = 0; i < h->nbox; i++){
    struct LevelBox* b = &s->boxes[i];
    b->lo[0] += s->x0;
    b->hi[0] += s->x0;
    b->open0 = (int)(opens + b->open0);
    for (int d = 0; d < 6; d++) b->surf[d] = b->surf[d] < 0 ? 0 : (int)(s->surfs + b->surf[d]);
    b->id = i;
    b->slot = k;
    b->links = 0;
  }
  for (int i = 0; i < h->nopen; i++){
    opens[i].to = (int)(s->boxes + opens[i].to);
    opens[i].lo[0] += s->x0;
    opens[i].hi[0] += s->x0;
  }
  for (int i = 0; i < h->nsurf; i++){
    struct LevelSurface* f = &s->surfs[i];
    f->box = (int)(s->boxes + f->box);
    if (f->b == 0) f->b0 += s->x0;
    f->tiles += (int)(base + h->off_tiles);
    f->light += (int)(base + h->off_light);
    if (f->light2) f->light2 += (int)(base + h->off_light);
  }
  for (int i = 0; i < h->ndecal; i++) s->decals[i].surf = (int)(s->surfs + s->decals[i].surf);
  for (int i = 0; i < h->nlink; i++){
    struct LevelLink* l = &s->links[i];
    l->box = (int)(s->boxes + l->box);
    l->to = (int)(s->boxes + l->to);
    l->lo[0] += s->x0;
    l->hi[0] += s->x0;
  }
  for (int i = 0; i < h->nent; i++){
    struct LevelEntity* e = &s->ents[i];
    e->pos[0] += SLOT_X0(k);
    /* A second place that some of them have. */
    if (e->type == ENT_LIFT || e->type == ENT_PAD || e->type == ENT_SOUL || e->type == ENT_HUSH) e->p[0] += SLOT_X0(k);
  }
}

int level_read(int k, int region, char* path){
  int n = 0;
  struct Slot* s = &slots[k];
  struct LevelHeader* file = (struct LevelHeader*)plat_map_file(path, &n);
  level_drop(k);
  if (n < (int)sizeof(struct LevelHeader) || n > LEVEL_MAX_BYTES || file->magic != LEVEL_MAGIC || file->version != LEVEL_VERSION || file->bytes != n){
    int args[4];
    args[0] = (int)path;
    args[1] = n;
    args[2] = LEVEL_VERSION;
    args[3] = LEVEL_MAX_BYTES;
    plat_log("cleave2: region file %s: read %d bytes, not a version %d region of at most %d bytes\n", args);
    return -1;
  }
  copy_rows(s->h, file, (n + 63) >> 6);
  settle_in(s, k);
  s->ny = s->h->ny;
  s->nz = s->h->nz;
  s->nx = s->h->nx;
  s->region = region;
  return 0;
}

struct LevelBox* level_box(int cx, int cy, int cz){
  unsigned k = (unsigned)(cx >> 8);
  if (k >= SLOTS) return 0;
  struct Slot* s = &slots[k];
  cx &= SLOT_CELLS - 1;
  if (cx >= s->nx || (unsigned)cy >= (unsigned)s->ny || (unsigned)cz >= (unsigned)s->nz) return 0;
  int c = s->cells[(cz * s->ny + cy) * s->nx + cx];
  return c ? s->boxes + (c - 1) : 0;
}

struct LevelBox* level_box_at(int x, int y, int z){
  return level_box(x >> 16, y >> 16, z >> 16);
}

struct LevelMat* level_wall(int cx, int cy, int cz, int d){
  int c[3];
  struct LevelBox* box = level_box(cx, cy, cz);
  if (!box) return 0;
  struct LevelSurface* s = BOX_SURF(box, d);
  if (!s) return 0;
  int a = d >> 1;
  c[0] = cx;
  c[1] = cy;
  c[2] = cz;
  if (c[a] != ((d & 1) ? box->lo[a] : box->hi[a] - 1)) return 0;
  int tb = c[s->b] - s->b0;
  int tc = c[s->c] - s->c0;
  if (tb < 0 || tc < 0 || tb >= s->w || tc >= s->h) return 0;
  int m = ((unsigned char*)s->tiles)[tc * s->w + tb];
  return m == MAT_NONE ? 0 : &slots[box->slot].h->mat[m];
}

unsigned char* level_probe(int x, int y, int z, int d){
  struct Slot* s = &slots[fx_clamp(SLOT_OF(x), 0, SLOTS - 1)];
  int cx = fx_clamp((x >> 16) - s->x0, 0, s->nx - 1);
  int cy = fx_clamp(y >> 16, 0, s->ny - 1);
  int cz = fx_clamp(z >> 16, 0, s->nz - 1);
  return s->probes + s->probe_at[(cz * s->ny + cy) * s->nx + cx] * 18 + d * 3;
}
