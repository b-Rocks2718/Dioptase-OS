/* Where the ends of passages are, where the player's may be opened, and what
 * they do to space: the motion between two of them (struct Warp) and the
 * openings they give to sight (struct SightLink), which mirrors and windows to
 * the sky give as well. */
#include "level.h"
#include "fx.h"
#include "render.h"
#include "clefts.h"

#define OPEN_TICKS 16                /* until an end is fully open */

/* An end of class 0; the corners are cut off by 0.14 by 0.20 m. */
#define PLAIN_W 32768
#define PLAIN_H 65536
#define PLAIN_CUT_W 9175
#define PLAIN_CUT_H 13107

struct Cleft cleft[MAX_ENDS];
int nends = END_PLAYER;

/* A part of an end that lies in the wall of one box, in the end's own
 * coordinates: right and up from its centre. */
struct Piece {
  struct LevelBox* box;
  int r0;
  int u0;
  int r1;
  int u1;
};
#define MAX_PIECES 8
static struct Piece pieces[MAX_ENDS][MAX_PIECES];
static int npieces[MAX_ENDS];

/* All openings for sight. They are made anew whenever anything changes. */
#define MAX_LINKS 160
static struct SightLink links[MAX_LINKS];
static int nlinks;
static struct Warp fork_warp[MAX_ENDS];         /* of each second way out of a fork: from the way in to it */

/* Windows to the sky and mirrors, as the regions bring them. */
#define MAX_WINDOWS 128
struct Window {
  struct LevelLink* def;
  struct Warp warp;
  int slot;
  int via;
};
static struct Window windows[MAX_WINDOWS];
static int nwindows;

/* A part of a wall or floor that no end may cover, because a machine is there. */
struct Taken {
  int dir;                           /* side of the wall, 0..5 */
  int lo[3];
  int hi[3];
};
#define MAX_TAKEN 128
static struct Taken taken[MAX_TAKEN];
static int ntaken;

/* What the end that is about to open must keep clear of on the plane of its
 * wall, the machines there and other ends: from and to along the axis across
 * it, then the same along the axis of its top. */
#define MAX_BLOCKS 16
static int block[MAX_BLOCKS][4];
static int nblocks;

/* Directions 0..5 are +x -x +y -y +z -z: which way along its axis one goes. */
static int dir_sign(int d){ return (d & 1) ? -1 : 1; }

int dir_cross(int a, int b){
  int s = dir_sign(a) * dir_sign(b);
  int x = a >> 1;
  int y = b >> 1;
  if ((x + 1) % 3 != y) s = -s;
  return (3 - x - y)*2 + (s < 0);
}

void cleft_local(struct Cleft* c, int* p, int* front, int* right, int* up){
  int a = c->dir >> 1;
  int r = c->right >> 1;
  int u = c->up >> 1;
  int v = p[a] - c->pos[a];
  *front = (c->dir & 1) ? v : -v;
  v = p[r] - c->pos[r];
  *right = (c->right & 1) ? -v : v;
  v = p[u] - c->pos[u];
  *up = (c->up & 1) ? -v : v;
}

/* World position of a point on the cleft's plane. */
static void on_plane(struct Cleft* c, int r, int u, int* out){
  out[c->dir >> 1] = c->pos[c->dir >> 1];
  out[c->right >> 1] = c->pos[c->right >> 1] + ((c->right & 1) ? -r : r);
  out[c->up >> 1] = c->pos[c->up >> 1] + ((c->up & 1) ? -u : u);
}

int cleft_leads(int which){
  struct Cleft* c = &cleft[which];
  return c->open && c->mate >= 0 && cleft[c->mate].open;
}

int cleft_linked(void){ return cleft[0].open && cleft[1].open; }

int cleft_lets(int which, int size){
  size += cleft[which].warp.shift;
  return size >= SIZE_MIN && size <= SIZE_MAX;
}

int cleft_iris(int which){
  if (!cleft[which].open) return 0;
  int left = fx_max(OPEN_TICKS - cleft[which].age, 0);
  return ONE_M - left * left * (ONE_M / (OPEN_TICKS * OPEN_TICKS));
}

int cleft_hole(int which){
  if (!cleft_leads(which)) return 0;
  return fx_min(cleft_iris(which), cleft_iris(cleft[which].mate));
}

/* What becomes of a direction on the way in at a and out at b. */
static int turned(struct Cleft* a, struct Cleft* b, int dir){
  if ((dir >> 1) == (a->dir >> 1)) return dir == a->dir ? b->dir ^ 1 : b->dir;
  if ((dir >> 1) == (a->up >> 1)) return dir == a->up ? b->up : b->up ^ 1;
  return dir == a->right ? b->right ^ 1 : b->right;
}

int cleft_turn(int which, int dir){ return turned(&cleft[which], &cleft[cleft[which].mate], dir); }

/* The motion that carries what enters end `which` to `mate`. */
static void make_warp(int which, int mate, struct Warp* w){
  struct Cleft* a = &cleft[which];
  struct Cleft* b = &cleft[mate];
  for (int d = 0; d < 6; d += 2){
    int t = turned(a, b, d);
    int i = t >> 1;
    w->axis[i] = d >> 1;
    w->sign[i] = dir_sign(t);
    w->from[i] = a->pos[d >> 1];
    w->to[i] = b->pos[i];
  }
  w->shift = b->size - a->size;
}

void cleft_across(int a, int b, struct Warp* go){
  struct Cleft* from = &cleft[a];
  struct Cleft* to = &cleft[b];
  int is[3];
  int gets[3];
  is[0] = from->dir;
  is[1] = from->up;
  is[2] = from->right;
  gets[0] = to->dir;
  gets[1] = to->up;
  gets[2] = to->right;
  for (int k = 0; k < 3; k++){
    int i = gets[k] >> 1;
    go->axis[i] = is[k] >> 1;
    go->sign[i] = dir_sign(is[k]) * dir_sign(gets[k]);
    go->from[i] = from->pos[is[k] >> 1];
    go->to[i] = to->pos[i];
  }
  go->shift = to->size - from->size;
}

int warp_dir(struct Warp* go, int dir){
  for (int i = 0; i < 3; i++) if (go->axis[i] == dir >> 1) return i*2 + ((dir & 1) ^ (go->sign[i] < 0));
  return dir;
}

/* Whether a cell is room to stand in, for whoever wants to walk into an end. */
static int is_air(int* cell){
  struct LevelBox* box = level_box(cell[0], cell[1], cell[2]);
  return box != 0 && box->cls == CELL_AIR;
}

/* Find the boxes in front of an end. */
static void find_pieces(int which){
  struct Cleft* c = &cleft[which];
  int a = c->dir >> 1;
  int r = c->right >> 1;
  int u = c->up >> 1;
  int cell[3];
  npieces[which] = 0;
  cell[a] = (c->pos[a] >> 16) - ((c->dir & 1) ? 0 : 1);
  int r0 = (c->pos[r] - c->half_w + 64) >> 16;
  int r1 = (c->pos[r] + c->half_w - 64) >> 16;
  int u0 = (c->pos[u] - c->half_h + 64) >> 16;
  int u1 = (c->pos[u] + c->half_h - 64) >> 16;
  for (cell[u] = u0; cell[u] <= u1; cell[u]++){
    for (cell[r] = r0; cell[r] <= r1; cell[r]++){
      struct LevelBox* box = level_box(cell[0], cell[1], cell[2]);
      if (!box) continue;
      int known = 0;
      for (int i = 0; i < npieces[which]; i++) if (pieces[which][i].box == box) known = 1;
      if (known || npieces[which] == MAX_PIECES) continue;
      struct Piece* p = &pieces[which][npieces[which]++];
      int lo = (box->lo[r] << 16) - c->pos[r];
      int hi = (box->hi[r] << 16) - c->pos[r];
      p->box = box;
      p->r0 = (c->right & 1) ? -hi : lo;
      p->r1 = (c->right & 1) ? -lo : hi;
      lo = (box->lo[u] << 16) - c->pos[u];
      hi = (box->hi[u] << 16) - c->pos[u];
      p->u0 = (c->up & 1) ? -hi : lo;
      p->u1 = (c->up & 1) ? -lo : hi;
    }
  }
}

/* Clip a polygon in the plane to p[k] >= at (sign 1) or <= at (sign -1). */
static int clip_flat(int p[][2], int n, int k, int at, int sign, int out[][2]){
  int m = 0;
  for (int i = 0; i < n; i++){
    int j = i + 1 == n ? 0 : i + 1;
    int a = (p[i][k] - at) * sign;
    int b = (p[j][k] - at) * sign;
    if (a >= 0){
      out[m][0] = p[i][0];
      out[m][1] = p[i][1];
      m++;
    }
    if ((a > 0 && b < 0) || (a < 0 && b > 0)){
      int t = fx_div16(a, a - b);
      out[m][k] = at;
      out[m][1-k] = p[i][1-k] + fx_mul16(p[j][1-k] - p[i][1-k], t);
      m++;
    }
  }
  return m;
}

/* A new opening in a wall of a box, at the end of the list. */
static struct SightLink* add_link(struct LevelBox* box, int dir, struct LevelBox* to, int via, struct Warp* warp){
  if (nlinks == MAX_LINKS) return 0;
  struct SightLink* l = &links[nlinks++];
  l->box = box;
  l->dir = dir;
  l->to = to;
  l->via = via;
  l->warp = warp;
  l->veil = 0;
  l->nvert = 0;
  l->next = (struct SightLink*)box->links;
  box->links = (int)l;
  return l;
}

/* Another corner of an opening. */
static void add_vertex(struct SightLink* l, int* v){
  int* to = l->vert[l->nvert];
  for (int a = 0; a < 3; a++){
    to[a] = v[a];
    l->lo[a] = l->nvert ? fx_min(l->lo[a], v[a]) : v[a];
    l->hi[a] = l->nvert ? fx_max(l->hi[a], v[a]) : v[a];
  }
  l->nvert++;
}

/* What of the opening of end `which` lies between from and to, right of its
 * middle, gives sight of what is behind end `mate`: an opening from each box of
 * the one to each box of the other. warp is the way there and size how far it
 * has opened, Q16. */
static void link_end(int which, int mate, struct Warp* warp, int via, int from, int to, int size){
  int shape[8][2];
  int poly[2][16][2];
  struct Cleft* c = &cleft[which];
  int w = c->half_w;
  int h = c->half_h;
  int cw = w - c->cut_w;
  int ch = h - c->cut_h;
  int n0 = 0;
  shape[0][0] = -cw;  shape[0][1] = h;
  shape[1][0] = cw;   shape[1][1] = h;
  if (c->cut_w){
    shape[2][0] = w;    shape[2][1] = ch;
    shape[3][0] = w;    shape[3][1] = -ch;
    shape[4][0] = cw;   shape[4][1] = -h;
    shape[5][0] = -cw;  shape[5][1] = -h;
    shape[6][0] = -w;   shape[6][1] = -ch;
    shape[7][0] = -w;   shape[7][1] = ch;
    n0 = 8;
  } else {
    shape[2][0] = w;    shape[2][1] = -h;
    shape[3][0] = -w;   shape[3][1] = -h;
    n0 = 4;
  }
  int back = -warp->shift;
  for (int i = 0; i < npieces[which]; i++){
    for (int j = 0; j < npieces[mate]; j++){
      struct Piece* a = &pieces[which][i];
      struct Piece* b = &pieces[mate][j];
      /* Right becomes left on the way through. */
      int r0 = fx_max(fx_max(a->r0, from), sized(-b->r1, back));
      int r1 = fx_min(fx_min(a->r1, to), sized(-b->r0, back));
      int u0 = fx_max(a->u0, sized(b->u0, back));
      int u1 = fx_min(a->u1, sized(b->u1, back));
      if (r1 - r0 < 64 || u1 - u0 < 64) continue;
      for (int k = 0; k < n0; k++){
        poly[0][k][0] = fx_mul16(shape[k][0], size);
        poly[0][k][1] = fx_mul16(shape[k][1], size);
      }
      int n = clip_flat(poly[0], n0, 0, r0, 1, poly[1]);
      n = clip_flat(poly[1], n, 0, r1, -1, poly[0]);
      n = clip_flat(poly[0], n, 1, u0, 1, poly[1]);
      n = clip_flat(poly[1], n, 1, u1, -1, poly[0]);
      if (n < 3 || n > LINK_VERTS) continue;
      struct SightLink* l = add_link(a->box, c->dir, b->box, via, warp);
      if (!l) return;
      for (int k = 0; k < n; k++){
        int v[3];
        on_plane(c, poly[0][k][0], poly[0][k][1], v);
        add_vertex(l, v);
      }
    }
  }
}

/* List all openings anew. */
static void make_links(void){
  for (int i = 0; i < nlinks; i++) links[i].box->links = 0;
  nlinks = 0;
  for (int i = 0; i < nwindows; i++){
    struct Window* w = &windows[i];
    struct LevelLink* d = w->def;
    struct SightLink* l = add_link((struct LevelBox*)d->box, d->dir, (struct LevelBox*)d->to, w->via, &w->warp);
    if (!l) break;
    if (d->kind == MATK_MIRROR) l->veil = d->veil;
    int a = d->dir >> 1;
    int e = a == 0 ? 1 : 0;
    int f = a == 2 ? 1 : 2;
    for (int k = 0; k < 4; k++){
      int v[3];
      v[a] = d->lo[a] << 16;
      v[e] = (k == 1 || k == 2 ? d->hi[e] : d->lo[e]) << 16;
      v[f] = (k >= 2 ? d->hi[f] : d->lo[f]) << 16;
      add_vertex(l, v);
    }
  }
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    int size = cleft_hole(k);
    /* The way out of a fork shows nothing: there is no way back. */
    if (size < ONE_M / 16 || c->one_way) continue;
    if (c->fork < 0) link_end(k, c->mate, &c->warp, k, -c->half_w, c->half_w, size);
    else {
      /* What is ahead of the one, and of the other. The second way out has the
       * warp and the number of that half: nothing is ever seen through it, so
       * that they are not used for anything else. */
      struct Warp* other = &fork_warp[c->fork];
      make_warp(k, c->fork, other);
      link_end(k, c->mate, &c->warp, k, -c->half_w, 0, size);
      link_end(k, c->fork, other, c->fork, 0, c->half_w, size);
    }
  }
}

/* After anything has changed about an end. */
static void refresh(int which){
  struct Cleft* c = &cleft[which];
  if (c->open && c->mate >= 0){
    make_warp(which, c->mate, &c->warp);
    make_warp(c->mate, which, &cleft[c->mate].warp);
  }
  make_links();
}

void cleft_tick(void){
  int grown = 0;
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    c->age++;
    if (c->age <= OPEN_TICKS && cleft_leads(k)) grown = 1;
  }
  if (grown) make_links();
}

int cleft_touch(int* lo, int* hi){
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    if (!cleft_leads(k)) continue;
    int a = c->dir >> 1;
    int r = c->right >> 1;
    int u = c->up >> 1;
    if (lo[a] >= c->pos[a] || hi[a] <= c->pos[a]) continue;
    if (lo[r] >= c->pos[r] + c->half_w || hi[r] <= c->pos[r] - c->half_w) continue;
    if (lo[u] >= c->pos[u] + c->half_h || hi[u] <= c->pos[u] - c->half_h) continue;
    return k + 1;
  }
  return 0;
}

int cleft_at(int* p, int dir){
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    int f;
    int r;
    int u;
    if (c->dir != dir || !cleft_leads(k)) continue;
    cleft_local(c, p, &f, &r, &u);
    if (fx_abs(f) <= 64 && fx_abs(r) <= c->half_w && fx_abs(u) <= c->half_h) return k + 1;
  }
  return 0;
}

/* The shape of an end: `wide` by `tall` at scale 2^size, with or without its
 * corners. */
static void set_shape(struct Cleft* c, int size, int wide, int tall, int cut){
  c->size = size;
  c->half_w = sized(wide >> 1, size);
  c->half_h = sized(tall >> 1, size);
  c->cut_w = cut ? sized(PLAIN_CUT_W, size) : 0;
  c->cut_h = cut ? sized(PLAIN_CUT_H, size) : 0;
}

/* Put an end on a wall that faces along dir, with its top towards `up`. */
static void set_place(struct Cleft* c, int* pos, int dir, int up){
  for (int a = 0; a < 3; a++) c->pos[a] = pos[a];
  c->dir = dir;
  c->up = up;
  c->right = dir_cross(dir, up);
  c->slot = SLOT_OF(pos[0]);
}

/* An end is gone. The player's two are each other's mates again and may be
 * moved. */
static void shut(int which){
  cleft[which].open = 0;
  if (which < END_PLAYER){
    cleft[which].mate = 1 - which;
    cleft[which].fixed = 0;
  }
  npieces[which] = 0;
}

void cleft_forget(int slot){
  for (int i = 0; i < nlinks; i++) links[i].box->links = 0;
  nlinks = 0;
  for (int k = 0; k < nends; k++){
    if (k < END_PLAYER){
      if (!cleft[k].open || cleft[k].slot == slot) shut(k);
    } else if (cleft[k].slot == slot){
      if (cleft[k].mate >= 0) cleft[cleft[k].mate].mate = -1;
      cleft[k].mate = -1;
      cleft[k].slot = -1;
      shut(k);
    }
  }
  while (nends > END_PLAYER && cleft[nends-1].slot < 0) nends--;
  int n = 0;
  for (int i = 0; i < ntaken; i++){
    if (SLOT_OF(taken[i].lo[0]) == slot) continue;
    taken[n].dir = taken[i].dir;
    for (int a = 0; a < 3; a++){
      taken[n].lo[a] = taken[i].lo[a];
      taken[n].hi[a] = taken[i].hi[a];
    }
    n++;
  }
  ntaken = n;
  n = 0;
  for (int i = 0; i < nwindows; i++){
    if (windows[i].slot == slot) continue;
    windows[n].def = windows[i].def;
    windows[n].slot = windows[i].slot;
    windows[n].via = windows[i].via;
    for (int a = 0; a < 3; a++){
      windows[n].warp.axis[a] = windows[i].warp.axis[a];
      windows[n].warp.sign[a] = windows[i].warp.sign[a];
      windows[n].warp.from[a] = windows[i].warp.from[a];
      windows[n].warp.to[a] = windows[i].warp.to[a];
    }
    windows[n].warp.shift = windows[i].warp.shift;
    n++;
  }
  nwindows = n;
  make_links();
}

/* The first mirror of a region that lies in the same plane as mirror i and looks
 * the same way. All of them show one view, so that it is made only once. */
static int same_mirror(struct Slot* s, int i){
  struct LevelLink* d = &s->links[i];
  int a = d->dir >> 1;
  int k = 0;
  while (s->links[k].kind != d->kind || s->links[k].dir != d->dir || s->links[k].lo[a] != d->lo[a]) k++;
  return k;
}

void cleft_windows(int slot){
  struct Slot* s = &slots[slot];
  for (int i = 0; i < s->h->nlink && nwindows < MAX_WINDOWS; i++){
    struct LevelLink* d = &s->links[i];
    struct LevelBox* to = (struct LevelBox*)d->to;
    struct Window* w = &windows[nwindows++];
    w->def = d;
    w->slot = slot;
    w->via = d->kind == MATK_SKY ? VIA_SKY : VIA_MIRROR + same_mirror(s, i);
    for (int a = 0; a < 3; a++){
      w->warp.axis[a] = a;
      w->warp.sign[a] = 1;
      w->warp.from[a] = 0;
      /* The sky is seen from the middle of its box, wherever the eye is. */
      w->warp.to[a] = d->kind == MATK_SKY ? (to->lo[a] + to->hi[a]) << 15 : 0;
    }
    w->warp.shift = d->kind == MATK_SKY ? -31 : 0;
    if (d->kind == MATK_MIRROR){
      int a = d->dir >> 1;
      w->warp.sign[a] = -1;
      w->warp.from[a] = d->lo[a] << 16;
      w->warp.to[a] = d->lo[a] << 16;
    }
  }
  make_links();
}

int cleft_add(int* pos, int dir, int up, int size, int wide, int tall, int bare){
  int k = END_PLAYER;
  while (k < nends && cleft[k].slot >= 0) k++;
  if (k == MAX_ENDS) return -1;
  if (k == nends) nends++;
  struct Cleft* c = &cleft[k];
  c->open = 0;
  c->fixed = 1;
  c->age = 0;
  c->mate = -1;
  c->bare = bare;
  c->one_way = 0;
  c->fork = -1;
  c->number = 0;
  set_shape(c, size, wide, tall, !bare);
  set_place(c, pos, dir, up);
  find_pieces(k);
  return k;
}

void cleft_join(int a, int b){
  struct Cleft* p = &cleft[a];
  struct Cleft* q = &cleft[b];
  int shift = q->size - p->size;
  p->mate = b;
  q->mate = a;
  /* Both are as large as the smaller one. */
  p->half_w = fx_min(p->half_w, sized(q->half_w, -shift));
  p->half_h = fx_min(p->half_h, sized(q->half_h, -shift));
  q->half_w = sized(p->half_w, shift);
  q->half_h = sized(p->half_h, shift);
  make_warp(a, b, &p->warp);
  make_warp(b, a, &q->warp);
  make_links();
}

void cleft_show(int which, int open){
  if (cleft[which].open == open) return;
  cleft[which].open = open;
  cleft[which].age = 0;
  make_links();
}

/* Close an end, and everything that was seen through it. */
void cleft_close(int which){
  shut(which);
  make_links();
}

void cleft_force(int which, int* pos, int dir, int up, int size){
  struct Cleft* c = &cleft[which];
  c->open = 1;
  c->fixed = 0;
  c->age = 0;
  c->bare = 0;
  c->one_way = 0;
  c->fork = -1;
  c->mate = 1 - which;
  set_shape(c, size, 2*PLAIN_W, 2*PLAIN_H, 1);
  set_place(c, pos, dir, up);
  find_pieces(which);
  refresh(which);
}

void cleft_recall(struct Cleft* was){
  for (int i = 0; i < END_PLAYER; i++){
    cleft_close(i);
    if (!was[i].open) continue;
    cleft_force(i, was[i].pos, was[i].dir, was[i].up, was[i].size);
    cleft[i].fixed = was[i].fixed;
    cleft[i].age = OPEN_TICKS;
  }
  make_links();
}

void cleft_avoid(int dir, int* lo, int* hi){
  if (ntaken == MAX_TAKEN) return;
  struct Taken* t = &taken[ntaken++];
  t->dir = dir;
  for (int a = 0; a < 3; a++){
    t->lo[a] = lo[a];
    t->hi[a] = hi[a];
  }
}

/* List the blocks for end `which` on side dir of the wall at pos. r is the axis
 * across it, u that of its top. */
static void find_blocks(int which, int* pos, int dir, int r, int u){
  int a = dir >> 1;
  int near = 1048576;                /* nothing further away than 16 m can matter */
  nblocks = 0;
  for (int k = 0; k < nends && nblocks < MAX_BLOCKS; k++){
    struct Cleft* o = &cleft[k];
    if (k == which || o->dir != dir || o->pos[a] != pos[a]) continue;
    if (k < END_PLAYER ? !o->open : o->slot < 0) continue;
    if (fx_abs(o->pos[r] - pos[r]) > near || fx_abs(o->pos[u] - pos[u]) > near) continue;
    int same = (o->up >> 1) == u;
    int half_r = same ? o->half_w : o->half_h;
    int half_u = same ? o->half_h : o->half_w;
    int* b = block[nblocks++];
    b[0] = o->pos[r] - half_r;
    b[1] = o->pos[r] + half_r;
    b[2] = o->pos[u] - half_u;
    b[3] = o->pos[u] + half_u;
  }
  for (int i = 0; i < ntaken && nblocks < MAX_BLOCKS; i++){
    struct Taken* t = &taken[i];
    if (t->dir != dir || pos[a] < t->lo[a] || pos[a] > t->hi[a]) continue;
    if (pos[r] < t->lo[r] - near || pos[r] > t->hi[r] + near || pos[u] < t->lo[u] - near || pos[u] > t->hi[u] + near) continue;
    int* b = block[nblocks++];
    b[0] = t->lo[r];
    b[1] = t->hi[r];
    b[2] = t->lo[u];
    b[3] = t->hi[u];
  }
}

/* The class of end that opens in the wall on side dir at a point, or -8 if none
 * does. */
#define NO_CLASS -8
static int class_at(int* p, int dir){
  int cell[3];
  for (int k = 0; k < 3; k++) cell[k] = p[k] >> 16;
  int a = dir >> 1;
  cell[a] = (p[a] >> 16) - ((dir & 1) ? 0 : 1);
  struct LevelMat* m = level_wall(cell[0], cell[1], cell[2], dir);
  return m && m->cut && is_air(cell) ? m->cut - 8 : NO_CLASS;
}

/* Whether an end of a class may lie at p: every wall tile it touches takes
 * such and has nothing in front of it, and it keeps clear of the blocks. */
static int fits(int* p, int dir, int r, int u, int size){
  int a = dir >> 1;
  int cell[3];
  int r0 = p[r] - sized(PLAIN_W, size);
  int r1 = p[r] + sized(PLAIN_W, size);
  int u0 = p[u] - sized(PLAIN_H, size);
  int u1 = p[u] + sized(PLAIN_H, size);
  for (int i = 0; i < nblocks; i++){
    int* b = block[i];
    if (r0 < b[1] && r1 > b[0] && u0 < b[3] && u1 > b[2]) return 0;
  }
  cell[a] = (p[a] >> 16) - ((dir & 1) ? 0 : 1);
  for (cell[u] = u0 >> 16; cell[u] <= (u1 - 1) >> 16; cell[u]++){
    for (cell[r] = r0 >> 16; cell[r] <= (r1 - 1) >> 16; cell[r]++){
      struct LevelMat* m = level_wall(cell[0], cell[1], cell[2], dir);
      if (!m || m->cut != 8 + size || !is_air(cell)) return 0;
    }
  }
  return 1;
}

/* Along one axis of the wall, list where the middle of an end can be that
 * reaches `half` to either side and is wanted at `at`: right there, or moved
 * just so far that it ends at the edge of a tile or of a block. side is where
 * a block has its extent along this axis, and `off` how far a shot may miss.
 * Returns how many. */
#define MAX_TRIES 52                 /* 1, 9 tiles at both edges, and 2 for each block */
static int list_tries(int* out, int at, int half, int side, int off){
  int far = half + off;
  int n = 0;
  out[n++] = at;
  /* Tiles are 1 m. An end that is no whole number of them wide has each of its
   * edges at one in different places. */
  for (int k = 0; k < 2; k++){
    int v = at - far;
    v += ((k ? -half : half) - v) & 65535;
    if (k && !((2 * half) & 65535)) break;
    for (; v <= at + far && n < MAX_TRIES - 2 * MAX_BLOCKS; v += ONE_M) out[n++] = v;
  }
  for (int i = 0; i < nblocks; i++){
    int before = block[i][side] - half;
    int after = block[i][side+1] + half;
    if (fx_abs(before - at) <= far) out[n++] = before;
    if (fx_abs(after - at) <= far) out[n++] = after;
  }
  return n;
}

/* The place nearest to pos where end `which` fits on side dir of the wall, or
 * with `any` the first one found. A shot may miss it by half the width of its
 * tiles. Where an end fits is bounded by the edges that list_tries knows, so the
 * nearest place is always among the combinations of what it lists. Returns 0 if
 * there is none. */
static int find_place(int which, int* pos, int dir, int up, int size, int any, int* out){
  int a = dir >> 1;
  int u = up >> 1;
  int r = 3 - a - u;
  int across[MAX_TRIES];
  int along[MAX_TRIES];
  int p[3];
  int best = 2147483647;
  int off = sized(PLAIN_W, size);
  find_blocks(which, pos, dir, r, u);
  int nr = list_tries(across, pos[r], sized(PLAIN_W, size), 0, off);
  int nu = list_tries(along, pos[u], sized(PLAIN_H, size), 2, off);
  p[a] = pos[a];
  for (int i = 0; i < nu; i++){
    for (int j = 0; j < nr; j++){
      int du = (along[i] - pos[u]) >> 8;
      int dr = (across[j] - pos[r]) >> 8;
      int d = du*du + dr*dr;
      if (d >= best) continue;
      p[u] = along[i];
      p[r] = across[j];
      if (!fits(p, dir, r, u, size)) continue;
      best = d;
      for (int k = 0; k < 3; k++) out[k] = p[k];
      if (any) return 1;
    }
  }
  return best != 2147483647;
}

/* The class of the end that a shot at pos would open. One that hits dark stone
 * just beside white is still meant for the white. */
static int class_near(int* pos, int dir, int up){
  int size = class_at(pos, dir);
  if (size != NO_CLASS) return size;
  int u = up >> 1;
  int r = 3 - (dir >> 1) - u;
  int best = NO_CLASS;
  for (int d = 16384; d <= 49152 && best == NO_CLASS; d += 16384){
    for (int k = 0; k < 4 && best == NO_CLASS; k++){
      int p[3];
      for (int a = 0; a < 3; a++) p[a] = pos[a];
      p[k < 2 ? r : u] += (k & 1) ? -d : d;
      best = class_at(p, dir);
    }
  }
  return best;
}

int cleft_class(int* pos, int dir, int up){
  int size = class_near(pos, dir, up);
  return size == NO_CLASS ? 0 : size;
}

int cleft_fits(int which, int* pos, int dir, int up){
  int spot[3];
  int size = class_near(pos, dir, up);
  return size != NO_CLASS && find_place(which, pos, dir, up, size, 1, spot);
}

int cleft_place(int which, int* pos, int dir, int up){
  int a = dir >> 1;
  int at[3];
  int size = class_near(pos, dir, up);
  if (size == NO_CLASS || !find_place(which, pos, dir, up, size, 0, at)) return 0;
  if ((up >> 1) != a){
    /* Sit on the floor, or what is one to whoever cuts it, if there is any less
     * than half its height below, so that one can walk in. */
    int u = up >> 1;
    int down = (up & 1) ? 1 : -1;
    int low = at[u] + down * sized(PLAIN_H, size);
    int cell[3];
    int p[3];
    for (int k = 0; k < 3; k++){
      cell[k] = at[k] >> 16;
      p[k] = at[k];
    }
    cell[a] = (at[a] >> 16) - ((dir & 1) ? 0 : 1);
    /* The gap to the next whole metre below, and on from there. */
    int gap = down < 0 ? low & 65535 : -low & 65535;
    for (; gap < sized(PLAIN_H, size); gap += ONE_M){
      int edge = (low + down * gap) >> 16;
      cell[u] = down < 0 ? edge - 1 : edge;
      if (is_air(cell)) continue;
      p[u] = at[u] + down * gap;
      if (fits(p, dir, 3 - a - u, u, size)) at[u] = p[u];
      break;
    }
  }
  cleft_force(which, at, dir, up, size);
  return 1;
}
