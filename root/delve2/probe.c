/* The light that falls on somebody: what the floor under them has, from its net of light. */
#include "game.h"

static int px;                       /* the point, units */
static int py;

/* Look down from height z1 to z0 through the tree for a floor that faces up. Returns its
 * light, or 0 if there is none. */
static unsigned down(int number, int z1, int z0, int* found){
  while (number >= 0){
    struct Node* n = &g_region.nodes[number];
    struct Plane* p = &g_region.planes[n->plane];
    int base = p->nx * px + p->ny * py - p->d;
    int s1 = base + p->nz * z1;
    int s0 = base + p->nz * z0;
    if (s1 >= 0 && s0 >= 0){
      number = n->child[0];
      continue;
    }
    if (s1 < 0 && s0 < 0){
      number = n->child[1];
      continue;
    }
    /* The way crosses the plane: the upper part first. */
    int mid = p->nz ? -(base / p->nz) : z1;
    int first = s1 < 0;
    unsigned l = down(n->child[first], z1, mid, found);
    if (*found) return l;
    for (int i = 0; i < n->nface; ++i){
      struct Face* f = &g_region.faces[n->face + i];
      if (f->back != first || f->lux < 0 || (f->flags & (FACE_PORTAL | FACE_SKY | FACE_WATER))) continue;
      struct TexMap* m = &g_region.maps[f->map];
      int shift = 10 + f->lux_shift;
      int u = ((m->ux * px + m->uy * py + m->uz * mid) >> 6) + m->u0 * 4;
      int v = ((m->vx * px + m->vy * py + m->vz * mid) >> 6) + m->v0 * 4;
      int a = ((u + (1 << (shift - 1))) >> shift) - f->s0;
      int b = ((v + (1 << (shift - 1))) >> shift) - f->t0;
      if (a < 0 || b < 0 || a >= f->w || b >= f->h) continue;
      if (fx_near_hypot(px - f->cx, py - f->cy) > f->reach + 8) continue;
      int r = 0;
      int g = 0;
      int c = 0;
      unsigned* layer = g_region.luxels + f->lux + b * f->w + a;
      for (int k = 0; k < 4 && f->style[k] != STYLE_NONE; ++k, layer += f->w * f->h){
        int s = g_style[f->style[k]];
        r += (int)((*layer >> 1) & 511) * s;
        g += (int)((*layer >> 11) & 511) * s;
        c += (int)((*layer >> 21) & 511) * s;
      }
      *found = 1;
      return (unsigned)fx_min(r >> 4, 511) << 1 | (unsigned)fx_min(g >> 4, 511) << 11 | (unsigned)fx_min(c >> 4, 511) << 21;
    }
    z1 = mid;
    number = n->child[1 - first];
  }
  if (-1 - number == LEAF_SOLID) *found = *found;
  return 0;
}

unsigned draw_light_at(int x, int y, int z, int zone){
  int found = 0;
  if (zone < 0 || zone >= g_region.head->nzone) return 0x02805014u;
  px = x >> 8;
  py = y >> 8;
  unsigned l = down(g_region.zones[zone].root, (z >> 8) + 40, (z >> 8) - 2600, &found);
  /* On a table over an opening, on a bridge: what falls on the floor beside it. */
  for (int k = 0; k < 8 && !found; ++k){
    int off = k < 4 ? 310 : 700;
    px = (x >> 8) + ((k & 3) == 0 ? off : (k & 3) == 1 ? -off : 0);
    py = (y >> 8) + ((k & 3) == 2 ? off : (k & 3) == 3 ? -off : 0);
    l = down(g_region.zones[zone].root, (z >> 8) + 40, (z >> 8) - 2600, &found);
  }
  return found ? l : 0x03806030u;
}
