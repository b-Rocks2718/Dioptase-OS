/* Running into things; see clip.h.
 *
 * A solid is a set of planes. A cylinder touches one of them when its axis is as far from it
 * as the cylinder reaches in that direction, so each plane is moved out by that much and
 * the cylinder becomes a point. The point's way enters some planes and leaves others; if it
 * has entered all before it leaves the first, it runs into the solid where it enters the
 * last.
 *
 * All is worked out from the whole units nearest to the beginning of the way: the numbers
 * stay small, and nothing gets coarser far from the middle of the region. */
#include "fx.h"
#include "plat.h"
#include "game.h"
#include "body.h"

#define GAP 4096                     /* a quarter of a unit: what is kept between two bodies, 2^-14 units */
#define SLACK 1536                   /* what rounding can take of it on a way along a face */
#define SEEN_SOLIDS 8192
#define MOVING_MAX 160
#define FLOOR 11000                  /* a face whose normal points up at least so far is a floor */

static short* lean;                  /* by plane: how level its normal is, 2.14 */
static int moving[MOVING_MAX];       /* pieces with solids that the game moves */
static int nmoving;
/* A sweep visits several grid cells but tests each solid only once.
 * Tags are local to the game process. Clear them before a tag is reused. */
static unsigned short seen[SEEN_SOLIDS];
static int sweep_tag;

/* A sweep in the frame of what it is tested against. */
struct Way {
  int o[3];                          /* whole units */
  int a[3];                          /* from there, in 1/16 units: beginning, */
  int b[3];                          /* and end */
  int lo[3];                         /* bounds of the whole cylinder on its way, units */
  int hi[3];
  int radius;
  int low;
  int high;
  int mind;
  int part;                          /* the nearest hit so far */
  int n[3];
  int found;
  int within;                        /* it began in one of them */
};

int clip_init(void){
  lean = (short*)plat_alloc(65536);
  return lean ? 0 : -1;
}

void clip_region(void){
  for (int i = 0; i < g_region.head->nplane && i < 32768; ++i){
    struct Plane* p = &g_region.planes[i];
    lean[i] = (short)fx_hypot(p->nx, p->ny);
  }
  nmoving = 0;
  for (int i = 0; i < g_region.head->npiece; ++i)
    if (g_region.pieces[i].nsolid && (g_region.pieces[i].flags & (PIECE_MOVES | PIECE_HIDDEN)) && nmoving < MOVING_MAX) moving[nmoving++] = i;
}

/* Test one solid. */
static void against(struct Way* w, struct Solid* s){
  int enter = -1;
  int leave = 65536;
  int by = 0;
  int flip = 0;
  if (w->mind == CLIP_SHOT && (s->flags & (SOLID_SHOTS | SOLID_BODIES))) return;
  if (w->mind == CLIP_SIGHT && (s->flags & (SOLID_SHOTS | SOLID_BODIES | SOLID_GLASS))) return;
  if (s->lo[0] > w->hi[0] || s->hi[0] < w->lo[0] || s->lo[1] > w->hi[1] || s->hi[1] < w->lo[1] || s->lo[2] > w->hi[2] || s->hi[2] < w->lo[2]) return;
  unsigned short* side = &g_region.sides[s->side];
  int inside = 1;
  for (int i = 0; i < s->nside; ++i){
    struct Plane* p = &g_region.planes[side[i] & 0x7FFF];
    int back = side[i] & SIDE_BACK;
    int nx = back ? -p->nx : p->nx;
    int ny = back ? -p->ny : p->ny;
    int nz = back ? -p->nz : p->nz;
    int d = back ? -p->d : p->d;
    /* How far the cylinder reaches towards the plane. */
    int out = w->radius * lean[side[i] & 0x7FFF] + (nz > 0 ? nz * w->low : -nz * w->high);
    int away = nx * w->o[0] + ny * w->o[1] + nz * w->o[2] - d - out;
    int d1 = away + ((nx * w->a[0] + ny * w->a[1] + nz * w->a[2]) >> 4);
    int d2 = away + ((nx * w->b[0] + ny * w->b[1] + nz * w->b[2]) >> 4);
    if (d1 > 0) inside = 0;
    /* Whoever goes along a face comes nearer to it by a rounding error, and that is no blow. */
    if (d1 > 0 && (d2 >= GAP || d2 >= d1 || (d2 > SLACK && d2 >= d1 - SLACK))) return;
    if (d1 <= 0 && d2 <= 0) continue;
    if (d1 > d2){
      int f = d1 <= GAP ? 0 : fx_div((d1 - GAP) >> 4, (d1 - d2) >> 4);
      if (f > enter){
        enter = f;
        by = side[i] & 0x7FFF;
        flip = back;
      }
    } else {
      int f = fx_div((d1 - GAP) >> 4, (d1 - d2) >> 4);
      if (f < leave) leave = f;
    }
  }
  if (inside) w->within = 1;
  if (inside || enter < 0 || enter >= leave || enter >= w->part) return;
  struct Plane* p = &g_region.planes[by];
  w->part = enter;
  w->n[0] = flip ? -p->nx : p->nx;
  w->n[1] = flip ? -p->ny : p->ny;
  w->n[2] = flip ? -p->nz : p->nz;
  w->found = 1;
}

/* Bounds of the way, a little wider. */
static void bounds(struct Way* w){
  for (int k = 0; k < 3; ++k){
    int a = w->o[k] + (w->a[k] >> 4);
    int b = w->o[k] + (w->b[k] >> 4);
    int r0 = k < 2 ? w->radius : w->low;
    int r1 = k < 2 ? w->radius : w->high;
    w->lo[k] = fx_min(a, b) - r0 - 2;
    w->hi[k] = fx_max(a, b) + r1 + 2;
  }
}

/* Turn a direction or a short way about the upright axis by minus an angle. */
static void turn_back(int* v, int c, int s){
  int x = v[0];
  v[0] = (x * c + v[1] * s) >> 14;
  v[1] = (v[1] * c - x * s) >> 14;
}

/* Only overlapping upright pieces reach this transform. Tipped pieces
 * are excluded by clip_sweep along with pieces that are away. */
static void against_piece(struct Way* w, struct Piece* p, struct PieceAt* at){
  struct Way own;
  int c = 16384;
  int s = 0;
  own = *w;
  own.found = 0;
  own.within = 0;
  own.o[0] -= at->x;
  own.o[1] -= at->y;
  own.o[2] -= at->z;
  if (at->how == PIECE_TURNED && at->yaw){
    c = fx_cos(at->yaw);
    s = fx_sin(at->yaw);
    /* The beginning from the axis, in 1/16 units, turned; the way likewise. */
    int o[3];
    o[0] = (own.o[0] - p->org[0]) * 16 + own.a[0];
    o[1] = (own.o[1] - p->org[1]) * 16 + own.a[1];
    int way[3];
    way[0] = own.b[0] - own.a[0];
    way[1] = own.b[1] - own.a[1];
    turn_back(o, c, s);
    turn_back(way, c, s);
    own.o[0] = p->org[0] + (o[0] >> 4);
    own.o[1] = p->org[1] + (o[1] >> 4);
    own.a[0] = o[0] & 15;
    own.a[1] = o[1] & 15;
    own.b[0] = own.a[0] + way[0];
    own.b[1] = own.a[1] + way[1];
  }
  bounds(&own);
  for (int i = 0; i < p->nsolid; ++i) against(&own, &g_region.solids[p->solid + i]);
  w->within |= own.within;
  if (!own.found) return;
  w->part = own.part;
  w->n[0] = (own.n[0] * c - own.n[1] * s) >> 14;
  w->n[1] = (own.n[1] * c + own.n[0] * s) >> 14;
  w->n[2] = own.n[2];
  w->found = 1;
}

/* Set up a way from two places. */
static void way_set(struct Way* w, int* from, int* to, int radius, int low, int high, int mind){
  for (int k = 0; k < 3; ++k){
    w->o[k] = from[k] >> 8;
    w->a[k] = (from[k] >> 4) & 15;
    w->b[k] = (to[k] - (w->o[k] << 8)) >> 4;
  }
  w->radius = radius;
  w->low = low;
  w->high = high;
  w->mind = mind & 3;
  w->part = 65536;
  w->found = 0;
  w->within = 0;
  bounds(w);
}

/* The solids of the region that touch the bounds. */
static void against_world(struct Way* w){
  struct RegionHeader* h = g_region.head;
  int cx0 = fx_max((w->lo[0] - h->grid_x) >> 10, 0);
  int cy0 = fx_max((w->lo[1] - h->grid_y) >> 10, 0);
  int cx1 = fx_min((w->hi[0] - h->grid_x) >> 10, h->grid_nx - 1);
  int cy1 = fx_min((w->hi[1] - h->grid_y) >> 10, h->grid_ny - 1);
  int many = cx1 > cx0 || cy1 > cy0;
  if (many && ++sweep_tag > 65535){
    for (int i = 0; i < SEEN_SOLIDS; ++i) seen[i] = 0;
    sweep_tag = 1;
  }
  for (int cy = cy0; cy <= cy1; ++cy)
    for (int cx = cx0; cx <= cx1; ++cx){
      int c = cy * h->grid_nx + cx;
      for (int i = g_region.cells[c]; i < g_region.cells[c + 1]; ++i){
        int n = g_region.grid[i];
        if (many && n < SEEN_SOLIDS){
          if (seen[n] == sweep_tag) continue;
          seen[n] = (unsigned short)sweep_tag;
        }
        against(w, &g_region.solids[n]);
      }
    }
}

/* Test the world first, then moving pieces in region order, keeping the
 * first contact on ties. Reject distant pieces before copying a Way. */
static void against_all(struct Way* w, struct Sweep* s){
  s->hit = HIT_NOTHING;
  s->what = -1;
  against_world(w);
  if (w->found) s->hit = HIT_WORLD;
  for (int i = 0; i < nmoving; ++i){
    int number = moving[i];
    struct PieceAt* at = &g_piece[number];
    if (at->how == PIECE_AWAY || at->how == PIECE_TIPPED) continue;
    struct Piece* p = &g_region.pieces[number];
    int reach = at->how == PIECE_TURNED ? fx_max(p->hi[0] - p->lo[0], p->hi[1] - p->lo[1]) : 0;
    if (p->lo[0] + at->x - reach > w->hi[0] || p->hi[0] + at->x + reach < w->lo[0] ||
        p->lo[1] + at->y - reach > w->hi[1] || p->hi[1] + at->y + reach < w->lo[1] ||
        p->lo[2] + at->z > w->hi[2] || p->hi[2] + at->z < w->lo[2]) continue;
    int before = w->part;
    against_piece(w, p, at);
    if (w->part < before){
      s->hit = HIT_PIECE;
      s->what = number;
    }
  }
}

void clip_sweep(struct Sweep* s, int* from, int* to, int radius, int low, int high, int mind){
  struct Way w;
  way_set(&w, from, to, radius, low, high, mind);
  against_all(&w, s);
  s->n[0] = w.n[0];
  s->n[1] = w.n[1];
  s->n[2] = w.n[2];
  if (!(mind & CLIP_WORLD)){
    int part = w.part;
    int which = bodies_sweep(from, to, radius, low, high, &part, s->n);
    if (which >= 0){
      w.part = part;
      s->hit = HIT_LOOSE;
      s->what = which;
    }
  }
  s->part = w.part;
  s->x = from[0] + fx_mul(to[0] - from[0], w.part);
  s->y = from[1] + fx_mul(to[1] - from[1], w.part);
  s->z = from[2] + fx_mul(to[2] - from[2], w.part);
}

#define RAY_MOST 786432              /* 12 m */

void clip_ray(struct Sweep* s, int* from, int* to, int mind){
  int far = fx_hypot3(to[0] - from[0], to[1] - from[1], to[2] - from[2]);
  int steps = far / RAY_MOST + 1;
  int a[3];
  int b[3];
  for (int k = 0; k < 3; ++k) a[k] = from[k];
  for (int i = 1; i <= steps; ++i){
    for (int k = 0; k < 3; ++k) b[k] = i == steps ? to[k] : from[k] + (to[k] - from[k]) / steps * i;
    clip_sweep(s, a, b, 0, 0, 0, mind);
    if (s->hit) break;
    for (int k = 0; k < 3; ++k) a[k] = b[k];
  }
  /* The part of the whole way. */
  int went = fx_hypot3(s->x - from[0], s->y - from[1], s->z - from[2]);
  s->part = !s->hit || far == 0 ? 65536 : fx_min(fx_div(went, far), 65535);
}

int clip_sees(int* from, int* to){
  struct Sweep s;
  clip_ray(&s, from, to, CLIP_SIGHT);
  return !s.hit;
}

/* Exactly what a sweep takes for being inside: a body that begins its way in a solid goes
 * through it. So whoever is put somewhere, or becomes higher, must ask here first, and with
 * their full size. Loose bodies are met by short ways to all sides. */
int clip_free(int x, int y, int z, int radius, int height, int mind){
  int from[3];
  int to[3];
  struct Sweep s;
  struct Way w;
  from[0] = x;
  from[1] = y;
  from[2] = z;
  way_set(&w, from, from, radius, 0, height, mind);
  against_all(&w, &s);
  if (w.within) return 0;
  if (mind & CLIP_WORLD) return 1;
  for (int k = 0; k < 4; ++k){
    int dx = k == 0 ? radius : k == 1 ? -radius : 0;
    int dy = k == 2 ? radius : k == 3 ? -radius : 0;
    int n[3];
    int part = 65536;
    to[0] = x + FROM_UNITS(dx);
    to[1] = y + FROM_UNITS(dy);
    to[2] = z;
    if (bodies_sweep(from, to, 1, 0, height, &part, n) >= 0) return 0;
  }
  return 1;
}

int clip_floor(int x, int y, int z, int most){
  int from[3];
  int to[3];
  struct Sweep s;
  from[0] = x;
  from[1] = y;
  from[2] = z;
  to[0] = x;
  to[1] = y;
  to[2] = z - FROM_UNITS(most);
  clip_ray(&s, from, to, CLIP_BODY);
  return s.hit ? s.z : CLIP_NONE;
}

/* ---- Walking ---- */

/* Take away of a speed what goes into a plane. */
static void slide(int* v, int* n){
  int into = BYDIR(v[0], n[0]) + BYDIR(v[1], n[1]) + BYDIR(v[2], n[2]);
  if (into >= 0) return;
  into -= 24;                        /* and a trifle more than rounding can take, so that it does not touch again */
  v[0] -= BYDIR(into, n[0]);
  v[1] -= BYDIR(into, n[1]);
  v[2] -= BYDIR(into, n[2]);
}

void mover_sweep(struct Mover* m, struct Sweep* s, int* from, int* to, int radius, int low, int high, int mind){
  int a[3];
  int b[3];
  if (!m->over){
    clip_sweep(s, from, to, radius, low, high, mind);
    return;
  }
  a[0] = from[0];
  a[1] = from[1];
  a[2] = -from[2];
  b[0] = to[0];
  b[1] = to[1];
  b[2] = -to[2];
  clip_sweep(s, a, b, radius, high, low, mind);
  s->z = -s->z;
  s->n[2] = -s->n[2];
}

/* Go along v from p, sliding along up to four things. p and v are changed. Says whether
 * something upright was in the way. */
static int glide(struct Mover* m, int* p, int* v, int note){
  int left = 65536;
  int upright = 0;
  int first[3] = {0, 0, 0};
  int hits = 0;
  for (int turn = 0; turn < 4; ++turn){
    int to[3];
    struct Sweep s;
    if (v[0] == 0 && v[1] == 0 && v[2] == 0) break;
    for (int k = 0; k < 3; ++k) to[k] = p[k] + fx_mul(v[k], left);
    mover_sweep(m, &s, p, to, m->radius, 0, m->height, m->mind);
    p[0] = s.x;
    p[1] = s.y;
    p[2] = s.z;
    if (!s.hit) break;
    left = fx_mul(left, 65536 - s.part);
    if (s.n[2] < FLOOR){
      upright = 1;
      if (note){
        m->wall = 1;
        m->wall_what = (short)(s.hit | s.what << 2);
        for (int k = 0; k < 3; ++k) m->wall_n[k] = s.n[k];
      }
    } else if (note){
      m->ground = 1;
      m->on = (short)s.hit;
      m->on_what = (short)s.what;
      for (int k = 0; k < 3; ++k) m->floor_n[k] = s.n[k];
    }
    slide(v, s.n);
    if (hits){
      /* In a corner: along the edge that two planes make. */
      int into = BYDIR(v[0], first[0]) + BYDIR(v[1], first[1]) + BYDIR(v[2], first[2]);
      if (into < 0){
        int e[3];
        e[0] = (first[1] * s.n[2] - first[2] * s.n[1]) >> 14;
        e[1] = (first[2] * s.n[0] - first[0] * s.n[2]) >> 14;
        e[2] = (first[0] * s.n[1] - first[1] * s.n[0]) >> 14;
        int len = fx_hypot3(e[0], e[1], e[2]);
        /* The same face twice is no corner. */
        if (len >= 512){
          for (int k = 0; k < 3; ++k) e[k] = e[k] * 16384 / len;
          int along = BYDIR(v[0], e[0]) + BYDIR(v[1], e[1]) + BYDIR(v[2], e[2]);
          for (int k = 0; k < 3; ++k) v[k] = BYDIR(along, e[k]);
        }
      }
    }
    for (int k = 0; k < 3; ++k) first[k] = s.n[k];
    hits += 1;
  }
  return upright;
}

/* How far two places are from each other on the level, roughly. */
static int level_way(int* a, int* b){ return fx_near_hypot(a[0] - b[0], a[1] - b[1]); }

void mover_tick(struct Mover* m){
  int p[3];
  int v[3];
  int was = m->ground;
  struct Sweep s;
  p[0] = m->x;
  p[1] = m->y;
  p[2] = m->over ? -m->z : m->z;
  v[0] = m->vx;
  v[1] = m->vy;
  v[2] = m->vz;
  m->wall = 0;
  m->stepped = 0;
  if (!was || v[2] > 0){
    /* In the air. */
    m->ground = 0;
    glide(m, p, v, 1);
    if (m->vz > 0) m->ground = 0;
  } else {
    int begin[3];
    int plain[3];
    int way[3];
    int up[3];
    for (int k = 0; k < 3; ++k) begin[k] = plain[k] = p[k];
    way[0] = v[0];
    way[1] = v[1];
    way[2] = 0;
    int blocked = glide(m, plain, way, 1);
    for (int k = 0; k < 3; ++k) p[k] = plain[k];
    /* Ground that rises has turned the way upwards; that is no reason to go slower next time. */
    if (blocked){
      v[0] = way[0];
      v[1] = way[1];
    }
    if (blocked && m->step){
      /* Once more, one step higher; whichever gets farther. */
      int high[3];
      int way2[3];
      int to[3];
      for (int k = 0; k < 3; ++k) high[k] = up[k] = begin[k];
      up[2] += FROM_UNITS(m->step);
      mover_sweep(m, &s, high, up, m->radius, 0, m->height, m->mind);
      high[2] = s.z;
      way2[0] = m->vx;
      way2[1] = m->vy;
      way2[2] = 0;
      glide(m, high, way2, 0);
      to[0] = high[0];
      to[1] = high[1];
      to[2] = begin[2] - FROM_UNITS(8);
      mover_sweep(m, &s, high, to, m->radius, 0, m->height, m->mind);
      if (s.hit && s.n[2] >= FLOOR && level_way(begin, high) > level_way(begin, plain) + 64){
        p[0] = s.x;
        p[1] = s.y;
        p[2] = s.z;
        v[0] = way2[0];
        v[1] = way2[1];
        m->wall = 0;
      }
    }
    /* Keep to the ground going down. */
    int to[3];
    to[0] = p[0];
    to[1] = p[1];
    to[2] = p[2] - FROM_UNITS(m->step ? m->step : 16);
    mover_sweep(m, &s, p, to, m->radius, 0, m->height, m->mind);
    m->ground = 0;
    if (s.hit && s.n[2] >= FLOOR){
      p[2] = s.z;
      m->ground = 1;
      m->on = (short)s.hit;
      m->on_what = (short)s.what;
      for (int k = 0; k < 3; ++k) m->floor_n[k] = s.n[k];
      v[2] = 0;
    }
    m->stepped = p[2] - begin[2];
  }
  m->x = p[0];
  m->y = p[1];
  m->z = m->over ? -p[2] : p[2];
  m->vx = v[0];
  m->vy = v[1];
  m->vz = v[2];
}
