/* Files of regions and pictures, and finding one's way in them. */
#include "../crt/string.h"
#include "fx.h"
#include "plat.h"
#include "region.h"

#define PICTURES_MAGIC 0x58455444    /* "DTEX" */

struct Region g_region;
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

int pictures_load(char* path){
  static struct RegionHeader nothing;
  int bytes;
  if (!g_region.head) g_region.head = &nothing;
  pictures = (struct PicturesHead*)plat_map_file(path, &bytes);
  if (!pictures || pictures->magic != PICTURES_MAGIC) return -1;
  return 0;
}

int picture_find(char* name){
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  for (int i = 0; i < pictures->count; ++i)
    if (!strcmp((char*)pictures + e[i].name, name)) return i;
  return -1;
}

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

int picture_named(char* name, struct Picture* p){
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  int k = picture_find(name);
  if (k < 0) return -1;
  picture_at(p, (unsigned char*)pictures + e[k].data, e[k].log2, e[k].flags);
  p->mean = e[k].mean;
  return 0;
}

/* Look up the region's textures among the pictures; what is missing is shown as the
 * first of all. */
static void find_textures(void){
  struct PictureEntry* e = (struct PictureEntry*)(pictures + 1);
  for (int i = 0; i < g_region.head->ntex && i < TEXTURES_MAX; ++i){
    int k = picture_find(g_region.names + g_region.tex[i]);
    if (k < 0){
      int args[1];
      args[0] = (int)(g_region.names + g_region.tex[i]);
      plat_log("delve2: there is no picture %s\n", args);
      k = 0;
    }
    picture_at(&g_textures[i], (unsigned char*)pictures + e[k].data, e[k].log2, e[k].flags);
    g_textures[i].mean = e[k].mean;
  }
}

int region_load(char* path){
  int bytes;
  char* at = (char*)plat_map_file(path, &bytes);
  struct RegionHeader* h = (struct RegionHeader*)at;
  if (!at || h->magic != REGION_MAGIC || h->version != REGION_VERSION || h->bytes != bytes) return -1;
  g_region.head = h;
  g_region.planes = (struct Plane*)(at + h->at_planes);
  g_region.verts = (struct Vert*)(at + h->at_verts);
  g_region.index = (unsigned short*)(at + h->at_index);
  g_region.maps = (struct TexMap*)(at + h->at_maps);
  g_region.faces = (struct Face*)(at + h->at_faces);
  g_region.nodes = (struct Node*)(at + h->at_nodes);
  g_region.zones = (struct Zone*)(at + h->at_zones);
  g_region.portals = (struct Portal*)(at + h->at_portals);
  g_region.pieces = (struct Piece*)(at + h->at_pieces);
  g_region.luxels = (unsigned*)(at + h->at_luxels);
  g_region.solids = (struct Solid*)(at + h->at_solids);
  g_region.sides = (unsigned short*)(at + h->at_sides);
  g_region.cells = (int*)(at + h->at_cells);
  g_region.grid = (unsigned short*)(at + h->at_grid);
  g_region.lights = (struct Light*)(at + h->at_lights);
  g_region.things = (struct Thing*)(at + h->at_things);
  g_region.nav = (struct Nav*)(at + h->at_nav);
  g_region.links = (struct NavLink*)(at + h->at_links);
  g_region.names = at + h->at_names;
  g_region.tex = (int*)(at + h->at_tex);
  if (pictures) find_textures();
  return 0;
}

char* region_name(int offset){ return offset < 0 ? "" : g_region.names + offset; }

int region_piece(char* name){
  for (int i = 0; i < g_region.head->npiece; ++i)
    if (g_region.pieces[i].name >= 0 && !strcmp(region_name(g_region.pieces[i].name), name)) return i;
  return -1;
}

int region_light(char* name){
  for (int i = 0; i < g_region.head->nlight; ++i)
    if (g_region.lights[i].name >= 0 && !strcmp(region_name(g_region.lights[i].name), name)) return i;
  return -1;
}

int region_thing(char* name){
  for (int i = 0; i < g_region.head->nthing; ++i)
    if (g_region.things[i].name >= 0 && !strcmp(region_name(g_region.things[i].name), name)) return i;
  return -1;
}

/* What the tree of a zone says about a point in units: LEAF_*. */
static int leaf_at(int zone, int ux, int uy, int uz){
  int n = g_region.zones[zone].root;
  while (n >= 0){
    struct Node* node = &g_region.nodes[n];
    struct Plane* p = &g_region.planes[node->plane];
    int side = p->nx * ux + p->ny * uy + p->nz * uz - p->d;
    n = node->child[side < 0];
  }
  return -1 - n;
}

/* Whether a point lies within the bounds of a zone. */
static int in_bounds(struct Zone* z, int ux, int uy, int uz){
  return ux >= z->lo[0] && ux <= z->hi[0] && uy >= z->lo[1] && uy <= z->hi[1] && uz >= z->lo[2] && uz <= z->hi[2];
}

/* Whether the point is in open space of this zone; the leaf's kind goes to *kind. */
static int in_zone(int zone, int ux, int uy, int uz, int* kind){
  if (!in_bounds(&g_region.zones[zone], ux, uy, uz)) return 0;
  *kind = leaf_at(zone, ux, uy, uz);
  return *kind != LEAF_SOLID;
}

int region_zone(int x, int y, int z, int hint, int* water){
  int ux = x >> 8;
  int uy = y >> 8;
  int uz = z >> 8;
  int kind = LEAF_OPEN;
  int found = -1;
  if (hint >= 0 && in_zone(hint, ux, uy, uz, &kind)) found = hint;
  if (found < 0 && hint >= 0){
    struct Zone* h = &g_region.zones[hint];
    for (int i = 0; i < h->nportal && found < 0; ++i){
      int to = g_region.portals[h->portal + i].zone;
      if (in_zone(to, ux, uy, uz, &kind)) found = to;
    }
  }
  for (int i = 0; i < g_region.head->nzone && found < 0; ++i) if (in_zone(i, ux, uy, uz, &kind)) found = i;
  if (water) *water = found >= 0 && kind == LEAF_WATER;
  return found;
}
