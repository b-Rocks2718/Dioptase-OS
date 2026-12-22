/* Where the two clefts are, where they may be opened, and what they do to
 * space: the quarter-turn motion between them (cleft_warp) and the openings
 * they give to sight (sight_links). */
#include "level.h"
#include "fx.h"
#include "render.h"
#include "clefts.h"

#define OPEN_TICKS 16                /* until an end is fully open */
#define BESIDE 32768                 /* a shot may miss a place by 0.5 m */

struct Cleft cleft[2];

/* A part of a cleft that lies in the wall of one box, in the cleft's own
 * coordinates: right and up from its centre. */
struct Piece {
  int box;
  int r0;
  int u0;
  int r1;
  int u1;
};

static struct Piece pieces[2][6];
static int npieces[2];

/* A part of a wall or floor that no end may cover, because a machine is there. */
struct Taken {
  int dir;                           /* side of the wall, 0..5 */
  int lo[3];
  int hi[3];
};
#define MAX_TAKEN 12
static struct Taken taken[MAX_TAKEN];
static int ntaken;

/* What the end that is about to open must keep clear of on the plane of its
 * wall, the machines there and the other end: from and to along the axis across
 * it, then the same along the axis of its top. */
#define MAX_BLOCKS 13                /* MAX_TAKEN + 1 */
static int block[MAX_BLOCKS][4];
static int nblocks;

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

int cleft_linked(void){ return cleft[0].open && cleft[1].open; }

int cleft_iris(int which){
  if (!cleft[which].open) return 0;
  int left = fx_max(OPEN_TICKS - cleft[which].age, 0);
  return ONE_M - left * left * (ONE_M / (OPEN_TICKS * OPEN_TICKS));
}

int cleft_hole(void){
  return fx_min(cleft_iris(0), cleft_iris(1));
}

int cleft_turn(int which, int dir){
  struct Cleft* a = &cleft[which];
  struct Cleft* b = &cleft[1-which];
  if ((dir >> 1) == (a->dir >> 1)) return dir == a->dir ? b->dir ^ 1 : b->dir;
  if ((dir >> 1) == (a->up >> 1)) return dir == a->up ? b->up : b->up ^ 1;
  return dir == a->right ? b->right ^ 1 : b->right;
}

/* The motion that carries what enters end `which` to the other end. */
static void make_warp(int which){
  struct Warp* w = &cleft_warp[which];
  struct Cleft* a = &cleft[which];
  struct Cleft* b = &cleft[1-which];
  for (int d = 0; d < 6; d += 2){
    int t = cleft_turn(which, d);
    int i = t >> 1;
    w->axis[i] = d >> 1;
    w->sign[i] = dir_sign(t);
    w->off[i] = b->pos[i] - w->sign[i] * a->pos[d >> 1];
  }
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
  int r0 = (c->pos[r] - CLEFT_HALF_W + 64) >> 16;
  int r1 = (c->pos[r] + CLEFT_HALF_W - 64) >> 16;
  int u0 = (c->pos[u] - CLEFT_HALF_H + 64) >> 16;
  int u1 = (c->pos[u] + CLEFT_HALF_H - 64) >> 16;
  for (cell[u] = u0; cell[u] <= u1; cell[u]++){
    for (cell[r] = r0; cell[r] <= r1; cell[r]++){
      int box = level_cell_box(cell[0], cell[1], cell[2]);
      if (box < 0) continue;
      int known = 0;
      for (int i = 0; i < npieces[which]; i++) if (pieces[which][i].box == box) known = 1;
      if (known || npieces[which] == 6) continue;
      struct Piece* p = &pieces[which][npieces[which]++];
      struct LevelBox* b = &lv_boxes[box];
      int lo = (b->lo[r] << 16) - c->pos[r];
      int hi = (b->hi[r] << 16) - c->pos[r];
      p->box = box;
      p->r0 = (c->right & 1) ? -hi : lo;
      p->r1 = (c->right & 1) ? -lo : hi;
      lo = (b->lo[u] << 16) - c->pos[u];
      hi = (b->hi[u] << 16) - c->pos[u];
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

/* List the openings between the boxes on both sides. */
static void make_links(void){
  int shape[8][2];
  int poly[2][16][2];
  int size = cleft_hole();
  sight_nlinks = 0;
  if (size < ONE_M / 16) return;
  shape[0][0] = CLEFT_CUT_W - CLEFT_HALF_W;  shape[0][1] = CLEFT_HALF_H;
  shape[1][0] = CLEFT_HALF_W - CLEFT_CUT_W;  shape[1][1] = CLEFT_HALF_H;
  shape[2][0] = CLEFT_HALF_W;                shape[2][1] = CLEFT_HALF_H - CLEFT_CUT_H;
  shape[3][0] = CLEFT_HALF_W;                shape[3][1] = CLEFT_CUT_H - CLEFT_HALF_H;
  shape[4][0] = CLEFT_HALF_W - CLEFT_CUT_W;  shape[4][1] = -CLEFT_HALF_H;
  shape[5][0] = CLEFT_CUT_W - CLEFT_HALF_W;  shape[5][1] = -CLEFT_HALF_H;
  shape[6][0] = -CLEFT_HALF_W;               shape[6][1] = CLEFT_CUT_H - CLEFT_HALF_H;
  shape[7][0] = -CLEFT_HALF_W;               shape[7][1] = CLEFT_HALF_H - CLEFT_CUT_H;
  for (int which = 0; which < 2; which++){
    struct Cleft* c = &cleft[which];
    for (int i = 0; i < npieces[which]; i++){
      for (int j = 0; j < npieces[1-which]; j++){
        struct Piece* a = &pieces[which][i];
        struct Piece* b = &pieces[1-which][j];
        /* Right becomes left on the way through. */
        int r0 = fx_max(a->r0, -b->r1);
        int r1 = fx_min(a->r1, -b->r0);
        int u0 = fx_max(a->u0, b->u0);
        int u1 = fx_min(a->u1, b->u1);
        if (r1 - r0 < 64 || u1 - u0 < 64 || sight_nlinks == MAX_LINKS) continue;
        for (int k = 0; k < 8; k++){
          poly[0][k][0] = fx_mul16(shape[k][0], size);
          poly[0][k][1] = fx_mul16(shape[k][1], size);
        }
        int n = clip_flat(poly[0], 8, 0, r0, 1, poly[1]);
        n = clip_flat(poly[1], n, 0, r1, -1, poly[0]);
        n = clip_flat(poly[0], n, 1, u0, 1, poly[1]);
        n = clip_flat(poly[1], n, 1, u1, -1, poly[0]);
        if (n < 3 || n > LINK_VERTS) continue;
        struct SightLink* l = &sight_links[sight_nlinks++];
        l->box = a->box;
        l->dir = c->dir;
        l->to = b->box;
        l->which = which;
        l->nvert = n;
        for (int k = 0; k < n; k++){
          int* v = l->vert[k];
          on_plane(c, poly[0][k][0], poly[0][k][1], v);
          for (int j = 0; j < 3; j++){
            l->lo[j] = k ? fx_min(l->lo[j], v[j]) : v[j];
            l->hi[j] = k ? fx_max(l->hi[j], v[j]) : v[j];
          }
        }
      }
    }
  }
}

static void refresh(void){
  if (cleft_linked()){
    make_warp(0);
    make_warp(1);
  }
  make_links();
}

void cleft_tick(void){
  int growing = cleft_hole();
  cleft[0].age++;
  cleft[1].age++;
  if (cleft_hole() != growing) make_links();
}

int cleft_touch(int* lo, int* hi){
  if (!cleft_linked()) return 0;
  for (int k = 0; k < 2; k++){
    struct Cleft* c = &cleft[k];
    int a = c->dir >> 1;
    int r = c->right >> 1;
    int u = c->up >> 1;
    if (lo[a] >= c->pos[a] || hi[a] <= c->pos[a]) continue;
    if (lo[r] >= c->pos[r] + CLEFT_HALF_W || hi[r] <= c->pos[r] - CLEFT_HALF_W) continue;
    if (lo[u] >= c->pos[u] + CLEFT_HALF_H || hi[u] <= c->pos[u] - CLEFT_HALF_H) continue;
    return k + 1;
  }
  return 0;
}

void cleft_reset(void){
  for (int i = 0; i < 2; i++){
    cleft[i].open = 0;
    cleft[i].fixed = 0;
    npieces[i] = 0;
  }
  ntaken = 0;
  refresh();
}

void cleft_close(int which){
  cleft[which].open = 0;
  npieces[which] = 0;
  refresh();
}

void cleft_force(int which, int* pos, int dir, int up){
  struct Cleft* c = &cleft[which];
  c->open = 1;
  c->fixed = 0;
  c->age = 0;
  c->pos[0] = pos[0];
  c->pos[1] = pos[1];
  c->pos[2] = pos[2];
  c->dir = dir;
  c->up = up;
  c->right = dir_cross(dir, up);
  find_pieces(which);
  int box = npieces[which] ? pieces[which][0].box : 0;
  c->surf = lv_boxes[box].surf[dir];
  refresh();
}

void cleft_recall(struct Cleft* was){
  for (int i = 0; i < 2; i++){
    cleft_close(i);
    if (!was[i].open) continue;
    cleft_force(i, was[i].pos, was[i].dir, was[i].up);
    cleft[i].fixed = was[i].fixed;
    cleft[i].age = OPEN_TICKS;
  }
  refresh();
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
  struct Cleft* o = &cleft[1-which];
  nblocks = 0;
  if (o->open && o->dir == dir && o->pos[a] == pos[a]){
    int same = (o->up >> 1) == u;
    int half_r = same ? CLEFT_HALF_W : CLEFT_HALF_H;
    int half_u = same ? CLEFT_HALF_H : CLEFT_HALF_W;
    int* b = block[nblocks++];
    b[0] = o->pos[r] - half_r;
    b[1] = o->pos[r] + half_r;
    b[2] = o->pos[u] - half_u;
    b[3] = o->pos[u] + half_u;
  }
  for (int i = 0; i < ntaken; i++){
    struct Taken* t = &taken[i];
    if (t->dir != dir || pos[a] < t->lo[a] || pos[a] > t->hi[a]) continue;
    int* b = block[nblocks++];
    b[0] = t->lo[r];
    b[1] = t->hi[r];
    b[2] = t->lo[u];
    b[3] = t->hi[u];
  }
}

/* Whether an end may lie at p: every wall tile it touches takes clefts, and it
 * keeps clear of the blocks. */
static int fits(int* p, int dir, int r, int u){
  int a = dir >> 1;
  int cell[3];
  int r0 = p[r] - CLEFT_HALF_W;
  int r1 = p[r] + CLEFT_HALF_W;
  int u0 = p[u] - CLEFT_HALF_H;
  int u1 = p[u] + CLEFT_HALF_H;
  for (int i = 0; i < nblocks; i++){
    int* b = block[i];
    if (r0 < b[1] && r1 > b[0] && u0 < b[3] && u1 > b[2]) return 0;
  }
  cell[a] = (p[a] >> 16) - ((dir & 1) ? 0 : 1);
  for (cell[u] = u0 >> 16; cell[u] <= (u1 - 1) >> 16; cell[u]++){
    for (cell[r] = r0 >> 16; cell[r] <= (r1 - 1) >> 16; cell[r]++){
      int m = level_wall_mat(cell[0], cell[1], cell[2], dir);
      if (m != MAT_CERAMIC && m != MAT_FLOOR) return 0;
    }
  }
  return 1;
}

/* Along one axis of the wall, list where the middle of an end can be that
 * reaches `half` to either side and is wanted at `at`: right there, or moved
 * just so far that it ends at the edge of a tile or of a block. side is where
 * a block has its extent along this axis. Returns how many. */
#define MAX_TRIES 31                 /* 1, 4 tiles, and 2 for each block */
static int list_tries(int* out, int at, int half, int side){
  int far = half + BESIDE;
  int n = 0;
  out[n++] = at;
  /* Tiles are 1 m, and half is 0.5 or 1 m: both edges fall on tiles' at once. */
  int v = at - far;
  v += (half - v) & 65535;
  for (; v <= at + far; v += ONE_M) out[n++] = v;
  for (int i = 0; i < nblocks; i++){
    int before = block[i][side] - half;
    int after = block[i][side+1] + half;
    if (fx_abs(before - at) <= far) out[n++] = before;
    if (fx_abs(after - at) <= far) out[n++] = after;
  }
  return n;
}

/* The place nearest to pos where end `which` fits on side dir of the wall, or
 * with `any` the first one found. pos may lie up to BESIDE outside of the end.
 * Where an end fits is bounded by the edges that list_tries knows, so the
 * nearest place is always among the combinations of what it lists. Returns 0 if
 * there is none. */
static int find_place(int which, int* pos, int dir, int up, int any, int* out){
  int a = dir >> 1;
  int u = up >> 1;
  int r = 3 - a - u;
  int across[MAX_TRIES];
  int along[MAX_TRIES];
  int p[3];
  int best = 2147483647;
  find_blocks(which, pos, dir, r, u);
  int nr = list_tries(across, pos[r], CLEFT_HALF_W, 0);
  int nu = list_tries(along, pos[u], CLEFT_HALF_H, 2);
  p[a] = pos[a];
  for (int i = 0; i < nu; i++){
    for (int j = 0; j < nr; j++){
      int du = (along[i] - pos[u]) >> 8;
      int dr = (across[j] - pos[r]) >> 8;
      int d = du*du + dr*dr;
      if (d >= best) continue;
      p[u] = along[i];
      p[r] = across[j];
      if (!fits(p, dir, r, u)) continue;
      best = d;
      for (int k = 0; k < 3; k++) out[k] = p[k];
      if (any) return 1;
    }
  }
  return best != 2147483647;
}

int cleft_fits(int which, int* pos, int dir, int up){
  int spot[3];
  return find_place(which, pos, dir, up, 1, spot);
}

int cleft_place(int which, int* pos, int dir, int up){
  int a = dir >> 1;
  int at[3];
  if (!find_place(which, pos, dir, up, 0, at)) return 0;
  if (up == 4){
    /* Sit on the floor if there is one less than a metre below, so that one can
     * walk in. */
    int cell[3];
    int p[3];
    int low = at[2] - CLEFT_HALF_H;
    cell[0] = at[0] >> 16;
    cell[1] = at[1] >> 16;
    cell[a] = (at[a] >> 16) - ((dir & 1) ? 0 : 1);
    cell[2] = low >> 16;
    if (level_cell_box(cell[0], cell[1], cell[2] - 1) < 0){
      p[0] = at[0];
      p[1] = at[1];
      p[2] = at[2] - (low & 65535);
      if (fits(p, dir, 1 - a, 2)) at[2] = p[2];
    }
  }
  cleft_force(which, at, dir, up);
  return 1;
}
