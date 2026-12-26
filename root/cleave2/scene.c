/* Finding out what can be seen: from the eye through openings, clefts, mirrors
 * and windows, box by box. Runs in the main process; see render.h for the idea. */
#include "level.h"
#include "fx.h"
#include "render.h"
#include "surf.h"
#include "scene.h"

#define MAX_SIDES 14                 /* of the cone a node is seen in */
#define MAX_CLEFT_DEPTH 7
#define MAX_NODE_DEPTH 32            /* each takes NODE_FRAME of walk.s, 328 bytes, of the 16 KiB of
                                        a worker's stack; no region needs more than 20 */
#define MIN_ROWS 1
#define MIN_AREA 100                 /* pixels a cleft within two others must cover to be looked through */

/* The cone of sight into a node: planes through the eye with inward normals,
 * in the node's view, scaled so that the largest component is near 2^29. */
struct Cone {
  int n;
  int p[MAX_SIDES][3];
};

/* A node whose box still has to be explored. */
struct Visit {
  struct Node* node;
  struct LevelBox* box;
  int depth;                         /* clefts passed on the way */
  int level;                         /* and nodes */
  int x0;                            /* columns it can reach */
  int x1;
  struct Cone cone;
};

struct SeenView seen_views[MAX_VIEWS];
struct Eye sky_turn[SLOTS];

/* For somebody for whom +x -x +y -y +z -z is up. */
int up_axes[6][2] = {{1, 2}, {2, 1}, {2, 0}, {0, 2}, {0, 1}, {1, 0}};

static struct Visit queue[MAX_NODES];
static int queue_len;
static struct Frame* fr;

/* What set_levels() worked out last for some distances: the floors of
 * neighbouring boxes are often one plane. */
#define LEVEL_MEMO 64
struct LevelMemo {
  int d;
  int far[6];
};
static struct LevelMemo level_memo[LEVEL_MEMO];

int sized(int length, int shift){
  return shift >= 0 ? length << shift : length >> -shift;
}

/* Where a passage takes a point. */
void warp_point(struct Warp* w, int* in, int* out){
  for (int i = 0; i < 3; i++){
    int v = in[w->axis[i]] - w->from[i];
    if (w->sign[i] < 0) v = -v;
    out[i] = (w->shift >= 0 ? v << w->shift : v >> -w->shift) + w->to[i];
  }
}

void warp_vector(struct Warp* w, int* in, int* out){
  for (int i = 0; i < 3; i++){
    int v = in[w->axis[i]];
    out[i] = w->sign[i] < 0 ? -v : v;
  }
}

void warp_scaled(struct Warp* w, int* in, int* out){
  warp_vector(w, in, out);
  for (int i = 0; i < 3; i++) out[i] = sized(out[i], w->shift);
}

void from_frame(int up, int* in, int* out){
  int* axes = up_axes[up];
  int z = in[2];
  int x = in[0];
  int y = in[1];
  out[axes[0]] = x;
  out[axes[1]] = y;
  out[up >> 1] = (up & 1) ? -z : z;
}

void to_frame(int up, int* in, int* out){
  int* axes = up_axes[up];
  int x = in[axes[0]];
  int y = in[axes[1]];
  int z = in[up >> 1];
  out[0] = x;
  out[1] = y;
  out[2] = (up & 1) ? -z : z;
}

void scene_eye(struct Eye* e, int* pos, int up, int yaw, int pitch, int roll){
  int sy = fx_sin(yaw);
  int cy = fx_cos(yaw);
  int sp = fx_sin(pitch);
  int cp = fx_cos(pitch);
  int right[3];
  int down[3];
  int forward[3];
  for (int a = 0; a < 3; a++) e->pos[a] = pos[a];
  forward[0] = fx_mul30(cy, cp);
  forward[1] = fx_mul30(sy, cp);
  forward[2] = sp;
  right[0] = sy;
  right[1] = -cy;
  right[2] = 0;
  down[0] = fx_mul30(cy, sp);
  down[1] = fx_mul30(sy, sp);
  down[2] = -cp;
  if (roll){
    int sr = fx_sin(roll);
    int cr = fx_cos(roll);
    for (int i = 0; i < 3; i++){
      int r = right[i];
      int d = down[i];
      right[i] = fx_mul30(r, cr) + fx_mul30(d, sr);
      down[i] = fx_mul30(d, cr) - fx_mul30(r, sr);
    }
  }
  from_frame(up, right, e->m[0]);
  from_frame(up, down, e->m[1]);
  from_frame(up, forward, e->m[2]);
}

void scene_sky(int time){
  for (int k = 0; k < SLOTS; k++){
    struct LevelHeader* h = slots[k].h;
    if (!slots[k].nx || !h->sky) continue;
    int angle = (time & 0xFFFFF) * (h->sky_speed >> 4) >> 4;
    if (h->sky_axis & 1) angle = -angle;
    int a = h->sky_axis >> 1;
    int b = a == 2 ? 0 : a + 1;
    int c = 3 - a - b;
    int (*m)[3] = sky_turn[k].m;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i][j] = 0;
    m[a][a] = UNIT30;
    m[b][b] = fx_cos(angle);
    m[b][c] = fx_sin(angle);
    m[c][b] = -fx_sin(angle);
    m[c][c] = fx_cos(angle);
  }
}

/* The vector v as the painted sky of a slot has it, which may be turning. */
static void turn_to_sky(int slot, int* v, int* out){
  int in[3];
  for (int i = 0; i < 3; i++) in[i] = v[i];
  for (int i = 0; i < 3; i++) out[i] = fx_mul30(in[0], sky_turn[slot].m[0][i]) + fx_mul30(in[1], sky_turn[slot].m[1][i]) + fx_mul30(in[2], sky_turn[slot].m[2][i]);
}

/* A direction on the other side of a link. */
static void link_vector(struct SightLink* l, int* in, int* out){
  warp_vector(l->warp, in, out);
  if (l->via == VIA_SKY) turn_to_sky(l->box->slot, out, out);
}

/* Dot product of two Q30 vectors, Q28. */
static int dot(int* a, int* b){
  return MULH(a[0], b[0]) + MULH(a[1], b[1]) + MULH(a[2], b[2]);
}

/* The plane through the eye and two points, normal towards a third, as a
 * normalised vector. Returns 0 if the two are closer together than a tenth of a
 * pixel. */
static int plane_through(int* p, int* q, int* side, int* e){
  int p0 = p[0];
  int p1 = p[1];
  int p2 = p[2];
  int q0 = q[0];
  int q1 = q[1];
  int q2 = q[2];
  int a = MULH(p1, q2) - MULH(p2, q1);
  int b = MULH(p2, q0) - MULH(p0, q2);
  int c = MULH(p0, q1) - MULH(p1, q0);
  int big = (a < 0 ? -a : a) | (b < 0 ? -b : b) | (c < 0 ? -c : c);
  if (big < 8192) return 0;
  int s = CLZ(big) - 3;
  if (s >= 0){
    a <<= s;
    b <<= s;
    c <<= s;
  } else {
    a >>= -s;
    b >>= -s;
    c >>= -s;
  }
  if (MULH(a, side[0]) + MULH(b, side[1]) + MULH(c, side[2]) < 0){
    a = -a;
    b = -b;
    c = -c;
  }
  e[0] = a;
  e[1] = b;
  e[2] = c;
  return 1;
}

/* Fill in a view's rays from its eye. Pixels are sampled at their centres. */
static void set_rays(struct View* v, struct Eye* e){
  for (int a = 0; a < 3; a++){
    v->dx[a] = e->m[0][a] / FOCAL;
    v->dy[a] = e->m[1][a] / FOCAL;
    v->d0[a] = e->m[2][a] - v->dx[a] * SCR_CX - v->dy[a] * SCR_CY + ((v->dx[a] + v->dy[a]) >> 1);
  }
}

/* Put a line among the left edges of a node. */
static void add_left(struct Node* c, int x0, int slope){
  for (int i = c->nleft + c->nright; i > c->nleft; i--){
    c->edge[i].x0 = c->edge[i-1].x0;
    c->edge[i].slope = c->edge[i-1].slope;
  }
  c->edge[c->nleft].x0 = x0;
  c->edge[c->nleft].slope = slope;
  c->nleft++;
}

/* Put a line among its right edges. */
static void add_right(struct Node* c, int x0, int slope){
  struct ScreenEdge* e = &c->edge[c->nleft + c->nright];
  e->x0 = x0;
  e->slope = slope;
  c->nright++;
}

/* An edge of node c: the screen line ex * x + ey * y + e0 = 0, which is where a
 * plane through the eye crosses the picture. Inside is where that is positive.
 * Nearly level lines become a limit on the node's rows. */
static void add_edge(struct Node* c, int ex, int ey, int e0){
  int wide = ex < 0 ? -ex : ex;
  int steep = ey < 0 ? -ey : ey;
  if (wide <= (steep >> 10) || ex == 0){
    /* Crosses the whole screen within a third of a row: level. */
    if (ey == 0){
      if (e0 < 0) c->y1 = 0;
      return;
    }
    int y = fx_ratio12(-(e0 + ex * SCR_CX), ey);
    y = (y + 4095) >> 12;
    if (ey > 0) c->y0 = fx_max(c->y0, y);
    else c->y1 = fx_min(c->y1, y);
    return;
  }
  int x0 = fx_ratio12(-e0, ex) + 4095;
  int slope = fx_ratio12(-ey, ex);
  if (c->nleft + c->nright == MAX_NODE_EDGES - 1) return;
  if (ex > 0) add_left(c, x0, slope);
  else add_right(c, x0, slope);
}

/* Which planes of a cone cut through a rectangle that lies across an axis: bit
 * i for plane i; -1 if one of them has all of it outside. rect is its distance
 * from the eye along that axis and its bounds along the other two, in order.
 * Each term of a corner's distance to a plane depends on one of its
 * coordinates, so the extremes are sums of extremes. */
static int cone_cuts(struct Cone* r, int* rect, int axis){
  int e = axis == 0 ? 1 : 0;
  int f = axis == 2 ? 1 : 2;
  int at = rect[0];
  int e0 = rect[1];
  int e1 = rect[2];
  int f0 = rect[3];
  int f1 = rect[4];
  int cuts = 0;
  int bit = 1;
  int* p = r->p[0];
  for (int i = r->n; i > 0; i--){
    int pe = p[e];
    int pf = p[f];
    int hi = MULH(p[axis], at);
    int lo = hi;
    int a = MULH(pe, e0);
    int b = MULH(pe, e1);
    if (pe < 0){
      lo += b;
      hi += a;
    } else {
      lo += a;
      hi += b;
    }
    a = MULH(pf, f0);
    b = MULH(pf, f1);
    if (pf < 0){
      lo += b;
      hi += a;
    } else {
      lo += a;
      hi += b;
    }
    if (hi < 0) return -1;
    if (lo < 0) cuts |= bit;
    bit += bit;
    p += 3;
  }
  return cuts;
}

#define MAX_SEEN 27                  /* LINK_VERTS, one more per side of the cone, and one */

/* Clip a polygon of n corners against one plane of a cone. Returns the new
 * number of corners, or -1 if it is all inside; out is not written then. The
 * first corner is repeated behind the last one. */
static int clip_side(int* plane, int* p, int n, int* out){
  int d[MAX_SEEN];
  int a = plane[0];
  int b = plane[1];
  int c = plane[2];
  int in = 0;
  int* from = p;
  int* to = d;
  for (int i = n; i > 0; i--){
    int k = MULH(from[0], a) + MULH(from[1], b) + MULH(from[2], c);
    from += 3;
    *to++ = k;
    if (k >= 0) in++;
  }
  if (in == 0) return 0;
  if (in == n) return -1;
  *to = d[0];
  from[0] = p[0];
  from[1] = p[1];
  from[2] = p[2];
  to = d;
  int m = 0;
  for (int i = n; i > 0 && m < MAX_SEEN - 2; i--){
    a = *to++;
    b = *to;
    if (a >= 0){
      out[0] = p[0];
      out[1] = p[1];
      out[2] = p[2];
      out += 3;
      m++;
    }
    if ((a ^ b) < 0){
      /* Fraction of the way from this corner to the next, Q31. */
      b = a - b;
      int s = 16 - CLZ(b < 0 ? -b : b);
      if (s > 0){
        a >>= s;
        b >>= s;
      }
      int t = b ? (a << 15) / b : 0;
      if (t > 32767) t = 32767;
      t <<= 16;
      out[0] = p[0] + (MULH(p[3] - p[0], t) << 1);
      out[1] = p[1] + (MULH(p[4] - p[1], t) << 1);
      out[2] = p[2] + (MULH(p[5] - p[2], t) << 1);
      out += 3;
      m++;
    }
    p += 3;
  }
  return m;
}

/* Corners of the opening being looked through, from the eye, scaled so that the
 * largest coordinate is near 2^29: all of it, and what the cone leaves. */
static int hole[13][3];              /* LINK_VERTS, and the first one again */
static int seen[2][MAX_SEEN][3];

/* Rows and columns that n corners of seen[at] cover: x0, x1, y0, y1. The cone
 * keeps them within the picture, so y / z is less than one, but for rounding. */
static void find_bounds(struct SeenView* sv, int at, int n, int* to){
  int* p = seen[at][0];
  int x0 = SCR_W;
  int x1 = 0;
  int y0 = SCR_H;
  int y1 = 0;
  for (int i = n; i > 0; i--){
    int z = dot(sv->eye.m[2], p) >> 11;
    if (z <= 8){
      x0 = 0;
      x1 = SCR_W;
      y0 = 0;
      y1 = SCR_H;
      break;
    }
    int col = ((dot(sv->eye.m[0], p) >> 11) * FOCAL) / z + SCR_CX;
    int row = ((dot(sv->eye.m[1], p) >> 11) * FOCAL) / z + SCR_CY;
    if (col < x0) x0 = col;
    if (col > x1) x1 = col;
    if (row < y0) y0 = row;
    if (row > y1) y1 = row;
    p += 3;
  }
  to[0] = x0;
  to[1] = x1;
  to[2] = y0;
  to[3] = y1;
}

/* The view through link l from view vi: one per end and outer view, however many
 * openings show it. Returns -1 if there is no room for another. */
static int view_through(int vi, struct SightLink* l, int* bounds){
  int x0 = bounds[0];
  int x1 = bounds[1];
  int y0 = bounds[2];
  int y1 = bounds[3];
  for (int i = 0; i < fr->nviews; i++){
    struct SeenView* in = &seen_views[i];
    if (in->parent != vi || in->via != l->via) continue;
    in->x0 = fx_min(in->x0, x0);
    in->x1 = fx_max(in->x1, x1);
    in->y0 = fx_min(in->y0, y0);
    in->y1 = fx_max(in->y1, y1);
    return i;
  }
  if (fr->nviews == MAX_VIEWS) return -1;
  int n = fr->nviews++;
  struct SeenView* sv = &seen_views[vi];
  struct SeenView* in = &seen_views[n];
  struct Warp* w = l->warp;
  int out_of[3];
  in->parent = vi;
  in->via = l->via;
  in->slot = l->to->slot;
  in->flipped = sv->flipped ^ (l->via >= VIA_MIRROR && l->via != VIA_SKY);
  in->small = sv->small;
  /* What enters the wall comes out along this direction. */
  for (int a = 0; a < 3; a++) out_of[a] = 0;
  out_of[l->dir >> 1] = (l->dir & 1) ? -1 : 1;
  for (int a = 0; a < 3; a++){
    int v = out_of[w->axis[a]] * w->sign[a];
    if (v) in->door = 2*a + (v < 0);
  }
  in->door_at = w->to[in->door >> 1];
  warp_point(w, sv->eye.pos, in->eye.pos);
  for (int r = 0; r < 3; r++) link_vector(l, sv->eye.m[r], in->eye.m[r]);
  for (int i = 0; i < 16; i++) in->box_bits[i] = 0;
  in->x0 = x0;
  in->x1 = x1;
  in->y0 = y0;
  in->y1 = y1;
  struct View* v = &fr->view[vi];
  struct View* out = &fr->view[n];
  link_vector(l, v->d0, out->d0);
  link_vector(l, v->dx, out->dx);
  link_vector(l, v->dy, out->dy);
  return n;
}

/* The sides of the opening as edges of node c. Those along an axis get their
 * plane from the wall's distance and the one coordinate they share, so
 * neighbours agree on it. */
static void add_sides(struct Node* c, struct View* v, int nvert, int axis, int* mid){
  for (int i = 0; i < nvert; i++){
    int* p = hole[i];
    int* q = p + 3;
    int same = -1;
    for (int k = 0; k < 3; k++) if (k != axis && p[k] == q[k]) same = k;
    if (same >= 0){
      /* The normal has two components: one along each of those axes. */
      int a = p[axis];
      int b = -p[same];
      int s = CLZ((a < 0 ? -a : a) | (b < 0 ? -b : b)) - 3;
      a <<= s;
      b <<= s;
      if (MULH(a, mid[same]) + MULH(b, mid[axis]) < 0){
        a = -a;
        b = -b;
      }
      add_edge(c, MULH(a, v->dx[same]) + MULH(b, v->dx[axis]),
               MULH(a, v->dy[same]) + MULH(b, v->dy[axis]),
               MULH(a, v->d0[same]) + MULH(b, v->d0[axis]));
    } else {
      int e[3];
      if (plane_through(p, q, mid, e)) add_edge(c, dot(e, v->dx), dot(e, v->dy), dot(e, v->d0));
    }
  }
}

/* The opening in hole[], of nvert corners, `dist` from the eye along `axis`: if
 * any of it shows through the cone around node `from`, whose planes `cuts` cut
 * it, make a node for box `to` behind it. l is the link it belongs to, if that
 * leads to another view. */
static void look_through(struct Visit* from, int cuts, int nvert, int axis, int dist, int kind, struct SightLink* l, struct LevelBox* to){
  int mid[3];
  int bounds[4];
  if (fr->nnodes == MAX_NODES || from->level == MAX_NODE_DEPTH) return;
  struct Node* parent = from->node;
  int vi = parent->view;
  int cur = 0;
  int n = nvert;
  int m0 = 0;
  int m1 = 0;
  int m2 = 0;
  int* p = hole[0];
  int* q = seen[0][0];
  for (int i = nvert; i > 0; i--){
    int a = p[0];
    int b = p[1];
    int c = p[2];
    p += 3;
    q[0] = a;
    q[1] = b;
    q[2] = c;
    q += 3;
    m0 += a / nvert;
    m1 += b / nvert;
    m2 += c / nvert;
  }
  p[0] = hole[0][0];
  p[1] = hole[0][1];
  p[2] = hole[0][2];
  mid[0] = m0;
  mid[1] = m1;
  mid[2] = m2;
  int* plane = from->cone.p[0];
  while (cuts){
    if (cuts & 1){
      int m = clip_side(plane, seen[cur][0], n, seen[1-cur][0]);
      if (m >= 0){
        if (m < 3) return;
        n = m;
        cur = 1 - cur;
      }
    }
    plane += 3;
    cuts >>= 1;
  }

  find_bounds(&seen_views[vi], cur, n, bounds);
  int x0 = fx_max(bounds[0] - 2, 0);
  int x1 = fx_min(bounds[1] + 3, SCR_W);
  int y0 = fx_max(bounds[2] - 2, parent->y0);
  int y1 = fx_min(bounds[3] + 3, parent->y1);
  if (y1 - y0 < MIN_ROWS) return;
  if (l && from->depth >= 2 && (x1 - x0) * (y1 - y0) < MIN_AREA) return;

  struct Node* c = &fr->node[fr->nnodes];
  c->child = 0;
  c->kind = kind;
  c->y0 = y0;
  c->y1 = y1;
  c->nleft = 0;
  c->nright = 0;
  c->view = vi;
  c->veil = 0;
  add_sides(c, &fr->view[vi], nvert, axis, mid);
  if (c->y1 - c->y0 < MIN_ROWS) return;
  /* One seen edge-on may have none but level edges on one side. */
  if (!c->nleft) add_left(c, x0 << 12, 0);
  if (!c->nright) add_right(c, x1 << 12, 0);

  p = seen[cur][0];
  if (l){
    bounds[0] = x0;
    bounds[1] = x1;
    bounds[2] = c->y0;
    bounds[3] = c->y1;
    c->view = view_through(vi, l, bounds);
    if (c->view < 0) return;
    c->veil = l->veil;
    c->door_axis = axis;
    /* 1/D of the cleft's plane, for its depth in the outer view. */
    if (fx_abs(dist) < 4100) dist = dist < 0 ? -4100 : 4100;
    c->door_inv = (2147483647 / (dist >> 4)) << 8;
    q = seen[1-cur][0];
    for (int i = 0; i < n; i++) link_vector(l, p + 3*i, q + 3*i);
    p = q;
  }

  /* The cone behind it, from the visible part of its outline. */
  struct Visit* next = &queue[queue_len++];
  struct Cone* r = &next->cone;
  int planes = 0;
  q = p;
  m0 = 0;
  m1 = 0;
  m2 = 0;
  for (int i = n; i > 0; i--){
    m0 += q[0] / n;
    m1 += q[1] / n;
    m2 += q[2] / n;
    q += 3;
  }
  mid[0] = m0;
  mid[1] = m1;
  mid[2] = m2;
  q[0] = p[0];
  q[1] = p[1];
  q[2] = p[2];
  for (int i = 0; i < n && planes < MAX_SIDES; i++){
    planes += plane_through(p, p + 3, mid, r->p[planes]);
    p += 3;
  }
  r->n = planes;
  c->sibling = parent->child;
  parent->child = c;
  fr->nnodes++;
  next->node = c;
  next->box = to;
  next->depth = from->depth + (l != 0);
  next->level = from->level + 1;
  next->x0 = x0;
  next->x1 = x1;
}

/* Distances at which the smaller texture levels take over for a wall d metres
 * (Q16) from the eye, as 1/z. The size of a pixel on the wall, taken as the
 * geometric mean of its two sides, grows with z^3 / d, so where the next level
 * begins is further away by the cube root of 4; and with twice the density all
 * of it happens one level earlier. */
static void set_levels(struct Plane* p, int d, int dens){
  int at = (d + (d >> 16)) & (LEVEL_MEMO - 1);
  int* far = level_memo[at].far;
  if (level_memo[at].d != d){
    int z = fx_icbrt((unsigned)fx_min(d, 4194304) * 56) * 1625;     /* Q16 */
    if (z < 65536) z = 65536;
    int s = (2147483647 / (z >> 8)) << 2;                           /* Q25 */
    level_memo[at].d = d;
    far[0] = s * 5 / 2;
    far[1] = s * 8 / 5;
    far[2] = s;
    far[3] = MULH(s, 1288490188) << 1;                              /* * 0.6 */
    far[4] = MULH(s, 858993459) << 1;                               /* * 0.4 */
    far[5] = s >> 2;
  }
  far += 2 - dens;
  p->far1 = far[0];
  p->far2 = far[1];
  p->far3 = far[2];
}

/* The wall on side d of box b, `dist` from the eye along its axis, for a node
 * seen in view v. */
static void add_wall(struct Node* n, struct LevelBox* b, struct View* v, int* eye, int d, int dist){
  struct Plane* p = &n->plane[d];
  int a = d >> 1;
  int far = dist < 0 ? -dist : dist;
  /* A plane the eye is about to pass through is held at 1/16 metre, so 1/D
   * fits. It is off the picture but for a sliver. */
  int use = far < 4100 ? 4100 : far;
  int lz = CLZ(use);
  int inv = (4294967295u / (((unsigned)use << lz) >> 15)) << (lz - 4);
  if (dist < 0) inv = -inv;
  n->inv[d] = inv;
  p->axis = a;
  p->inv = inv;
  p->ds = MULH(v->dx[a], inv);
  struct LevelSurface* s = BOX_SURF(b, d);
  p->textured = 0;
  if (!s) return;
  int dens = s->dens;
  int along = s->b;
  int up = s->c;
  int col = s->col;
  int row = s->row;
  int u = eye[along] - (s->b0 << 16);
  int w = eye[up] - (s->c0 << 16);
  p->textured = 11 + dens;
  if (s->tcol >= 0 && fx_abs(v->dx[up]) > fx_abs(v->dx[along])){
    int t = u;
    u = w;
    w = t;
    t = along;
    along = up;
    up = t;
    col = s->tcol;
    row = s->trow;
  }
  p->u_axis = along;
  p->v_axis = up;
  u <<= 5 + dens;
  w = (w << (dens + 1)) >> 2;
  int* to = p->u0;
  int* mip = surf_mip_col;
  for (int m = 0; m < MIP_COUNT; m++){
    *to++ = (u >> m) + (((col >> m) + *mip++) << 16);
  }
  to = p->v0;
  char** base = slots[b->slot].mip;
  for (int m = 0; m < MIP_COUNT; m++){
    *to++ = (w >> m) + ((row >> m) << 10) + (int)*base++;
  }
  /* A pixel of the inset covers four by four. set_levels makes three levels out
   * of the fourfold distance that its rays say, which is one too many. */
  set_levels(p, far, seen_views[n->view].small && dens > 0 ? dens - 1 : dens);
}

/* Shift the numbers of a rectangle (see cone_cuts) left until the largest is
 * near 2^29. Returns by how much. */
static int scale_up(int* rect){
  int a = rect[0];
  int b = rect[1];
  int c = rect[2];
  int d = rect[3];
  int e = rect[4];
  int up = CLZ((a < 0 ? -a : a) | (b < 0 ? -b : b) | (c < 0 ? -c : c) | (d < 0 ? -d : d) | (e < 0 ? -e : e)) - 3;
  rect[0] = a << up;
  rect[1] = b << up;
  rect[2] = c << up;
  rect[3] = d << up;
  rect[4] = e << up;
  return up;
}

/* Work out the walls of a node's box and look through its openings. */
static void explore(struct Visit* q){
  struct Node* n = q->node;
  struct LevelBox* b = q->box;
  struct SeenView* sv = &seen_views[n->view];
  struct View* v = &fr->view[n->view];
  int* eye = sv->eye.pos;
  sv->box_bits[b->id >> 5] |= 1 << (b->id & 31);
  for (int a = 0; a < 3; a++){
    int hi = (b->hi[a] << 16) - eye[a];
    int lo = (b->lo[a] << 16) - eye[a];
    n->inv[2*a] = 0;
    n->inv[2*a+1] = 0;
    /* Rays through the node's part of the screen: is there one that goes
     * towards this side at all? It would be at one of the corners. */
    int ray = v->d0[a] + v->dx[a] * q->x0 + v->dy[a] * n->y0;
    int right = v->dx[a] * (q->x1 - 1 - q->x0);
    int down = v->dy[a] * (n->y1 - 1 - n->y0);
    if (hi > 0 && ray + fx_max(right, 0) + fx_max(down, 0) > 0) add_wall(n, b, v, eye, 2*a, hi);
    if (lo < 0 && ray + fx_min(right, 0) + fx_min(down, 0) < 0) add_wall(n, b, v, eye, 2*a+1, lo);
  }
  int rect[5];
  struct LevelOpening* o = BOX_OPENS(b);
  for (int i = b->nopen; i > 0; i--){
    int a = o->dir >> 1;
    int dist = (o->lo[a] << 16) - eye[a];
    if ((o->dir & 1) ? dist < 0 : dist > 0){
      int e = a == 0 ? 1 : 0;
      int f = a == 2 ? 1 : 2;
      rect[0] = dist;
      rect[1] = (o->lo[e] << 16) - eye[e];
      rect[2] = (o->hi[e] << 16) - eye[e];
      rect[3] = (o->lo[f] << 16) - eye[f];
      rect[4] = (o->hi[f] << 16) - eye[f];
      scale_up(rect);
      int cuts = cone_cuts(&q->cone, rect, a);
      if (cuts >= 0){
        struct LevelBox* to = OPEN_TO(o);
        int* p = hole[0];
        for (int k = 0; k < 4; k++){
          p[a] = rect[0];
          p[e] = k == 1 || k == 2 ? rect[2] : rect[1];
          p[f] = k >= 2 ? rect[4] : rect[3];
          p += 3;
        }
        int kind = to->cls == CELL_GLASS && b->cls != CELL_GLASS ? NODE_GLASS : NODE_PLAIN;
        look_through(q, cuts, 4, a, dist, kind, 0, to);
      }
    }
    o++;
  }
  if (q->depth == MAX_CLEFT_DEPTH) return;
  for (struct SightLink* l = (struct SightLink*)b->links; l; l = l->next){
    int a = l->dir >> 1;
    int dist = l->vert[0][a] - eye[a];
    if ((l->dir & 1) ? dist >= 0 : dist <= 0) continue;
    int e = a == 0 ? 1 : 0;
    int f = a == 2 ? 1 : 2;
    rect[0] = dist;
    rect[1] = l->lo[e] - eye[e];
    rect[2] = l->hi[e] - eye[e];
    rect[3] = l->lo[f] - eye[f];
    rect[4] = l->hi[f] - eye[f];
    int up = scale_up(rect);
    int cuts = cone_cuts(&q->cone, rect, a);
    if (cuts < 0) continue;
    for (int k = 0; k < l->nvert; k++) for (int j = 0; j < 3; j++) hole[k][j] = (l->vert[k][j] - eye[j]) << up;
    look_through(q, cuts, l->nvert, a, dist, NODE_CLEFT, l, l->to);
  }
}

/* The box nearest to a point that is in none, in the same slot. */
static struct LevelBox* nearest_box(int* p){
  struct Slot* s = &slots[fx_clamp(SLOT_OF(p[0]), 0, SLOTS - 1)];
  struct LevelBox* best = s->boxes;
  int bestd = 2147483647;
  for (int i = 0; i < s->h->nbox; i++){
    struct LevelBox* b = &s->boxes[i];
    int d = 0;
    for (int a = 0; a < 3; a++) d += fx_max(fx_max((b->lo[a] << 16) - p[a], p[a] - (b->hi[a] << 16)), 0);
    if (d < bestd){
      bestd = d;
      best = b;
    }
  }
  return best;
}

/* Begin view and node n of the frame, which fill the columns x0..x1 and rows
 * y0..y1 of the picture with what e sees, and put them in the queue. Whoever
 * calls it fills in the matrix and the rays of the view. */
static void begin_view(struct Eye* e, int n, int x0, int y0, int x1, int y1){
  struct SeenView* sv = &seen_views[n];
  struct LevelBox* box = level_box_at(e->pos[0], e->pos[1], e->pos[2]);
  int outside = box == 0;
  if (outside) box = nearest_box(e->pos);
  for (int a = 0; a < 3; a++){
    int at = e->pos[a];
    if (outside) at = fx_clamp(at, box->lo[a] << 16, (box->hi[a] << 16) - 1);
    /* Boxes and clefts lie on whole metres of at least one axis. Keep the eye
     * 4 mm clear of those planes, so it is always on one side of each. */
    int in_cell = at & 65535;
    sv->eye.pos[a] = at - in_cell + fx_clamp(in_cell, 256, 65280);
  }
  sv->parent = -1;
  sv->via = -1;
  sv->slot = box->slot;
  sv->flipped = 0;
  sv->small = 0;
  sv->door = -1;
  sv->door_at = 0;
  sv->x0 = x0;
  sv->x1 = x1;
  sv->y0 = y0;
  sv->y1 = y1;
  for (int i = 0; i < 16; i++) sv->box_bits[i] = 0;
  struct Node* root = &fr->node[fr->nnodes++];
  root->sibling = 0;
  root->child = 0;
  root->kind = NODE_PLAIN;
  root->y0 = y0;
  root->y1 = y1;
  root->nleft = 0;
  root->nright = 0;
  root->view = n;
  root->veil = 0;
  struct Visit* q = &queue[0];
  q->node = root;
  q->box = box;
  q->depth = 0;
  q->level = 0;
  q->x0 = x0;
  q->x1 = x1;
  q->cone.n = 4;
  /* The picture's four sides: right +- forward, and down +- forward scaled by
   * the ratio of half height to focal length (118 / 160). */
  for (int a = 0; a < 3; a++){
    int fwd = e->m[2][a] >> 2;
    int tall = MULH(e->m[2][a], 791884595);
    q->cone.p[0][a] = fwd + (e->m[0][a] >> 2);
    q->cone.p[1][a] = fwd - (e->m[0][a] >> 2);
    q->cone.p[2][a] = tall + (e->m[1][a] >> 2);
    q->cone.p[3][a] = tall - (e->m[1][a] >> 2);
  }
  queue_len = 1;
}

/* Follow the queue until nothing more is to be seen. */
static void look_round(void){
  for (int i = 0; i < queue_len; i++) explore(&queue[i]);
}

void scene_build(struct Frame* f, struct Eye* e){
  fr = f;
  f->nnodes = 0;
  f->nviews = 1;
  f->npolys = 0;
  f->inset = 0;
  begin_view(e, 0, 0, 0, SCR_W, SCR_H);
  for (int r = 0; r < 3; r++) for (int a = 0; a < 3; a++) seen_views[0].eye.m[r][a] = e->m[r][a];
  set_rays(&f->view[0], e);
  look_round();
}

/* The inset shows the whole field of view, so its pixels lie four times as far
 * apart. Its rays are a quarter as long instead, which makes everything seem
 * four times as far away and leaves the steps between them what they are; that
 * way none of their numbers gets too large. No two views compare distances. */
void scene_inset(struct Frame* f, struct Eye* e){
  fr = f;
  if (f->nviews == MAX_VIEWS || f->nnodes == MAX_NODES) return;
  int n = f->nviews++;
  struct SeenView* sv = &seen_views[n];
  struct View* v = &f->view[n];
  f->inset = f->nnodes;
  begin_view(e, n, INSET_X, INSET_Y, INSET_X + INSET_W, INSET_Y + INSET_H);
  sv->small = 1;
  /* Its middle, in half pixels: SCR_CX / 4 and SCR_CY / 4 from its corner. */
  int cx = 2 * INSET_X + SCR_CX / 2;
  int cy = 2 * INSET_Y + SCR_CY / 2;
  for (int a = 0; a < 3; a++){
    int fwd = e->m[2][a];
    v->dx[a] = e->m[0][a] / FOCAL;
    v->dy[a] = e->m[1][a] / FOCAL;
    v->d0[a] = (fwd >> 2) - (v->dx[a] * (cx - 1) >> 1) - (v->dy[a] * (cy - 1) >> 1);
    sv->eye.m[0][a] = (e->m[0][a] >> 2) + fwd / (2 * FOCAL) * (cx - 2 * SCR_CX);
    sv->eye.m[1][a] = (e->m[1][a] >> 2) + fwd / (2 * FOCAL) * (cy - 2 * SCR_CY);
    sv->eye.m[2][a] = fwd;
  }
  look_round();
}
