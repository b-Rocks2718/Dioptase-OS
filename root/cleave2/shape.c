/* Putting shapes together from blocks; see shape.h. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "models.h"
#include "shape.h"

#define FAR_OFF (10 * ONE_M)
#define TINY_OFF (24 * ONE_M)
#define CLOSE_UP (4 * ONE_M)
#define IN_HEAD CM(35)

/* Blocks that move as one. */
struct Group {
  struct Place at;
  int first;
  int count;
  int detail;
};

#define MAX_PARTS 120
#define MAX_GROUPS 40
static struct Part part[MAX_PARTS];
static struct Group group[MAX_GROUPS];
static int nparts;
static int ngroups;
static int detail;                   /* of the groups that follow */

void shape_new(void){
  nparts = 0;
  ngroups = 0;
  detail = DETAIL_ALL;
}

void shape_detail(int d){ detail = d; }

void shape_group(struct Place* at){
  if (ngroups == MAX_GROUPS) return;
  struct Group* g = &group[ngroups++];
  g->first = nparts;
  g->count = 0;
  g->detail = detail;
  g->at.scale = at->scale;
  g->at.turned = at->turned;
  for (int i = 0; i < 3; i++){
    g->at.pos[i] = at->pos[i];
    for (int k = 0; k < 3; k++) g->at.m[i][k] = at->m[i][k];
  }
}

struct Part* shape_part(int x0, int y0, int z0, int x1, int y1, int z1, int skin){
  struct Part* p = &part[nparts < MAX_PARTS ? nparts : MAX_PARTS - 1];
  if (nparts < MAX_PARTS){
    nparts++;
    group[ngroups-1].count++;
  }
  p->lo[0] = x0;
  p->lo[1] = y0;
  p->lo[2] = z0;
  p->hi[0] = x1;
  p->hi[1] = y1;
  p->hi[2] = z1;
  for (int i = 0; i < 6; i++) p->skin[i] = skin;
  return p;
}

/* The digits, three columns of five rows, the top row in bit 0; and a minus. */
static int digit[11][3] = {
  {31, 17, 31}, {0, 31, 0}, {29, 21, 23}, {21, 21, 31}, {7, 4, 31}, {23, 21, 29},
  {31, 21, 29}, {1, 1, 31}, {31, 21, 31}, {23, 21, 31}, {4, 4, 4}
};

void shape_number(int number, int unit, int deep, int skin){
  int figure[3];
  int n = 0;
  if (number < 0) figure[n++] = 10;
  number = fx_abs(number);
  if (number > 99) figure[n++] = number / 100 % 10;
  if (number > 9) figure[n++] = number / 10 % 10;
  figure[n++] = number % 10;
  int left = -(n * 4 - 1) * unit / 2;
  for (int k = 0; k < n; k++) for (int c = 0; c < 3; c++){
    int bits = digit[figure[k]][c];
    int y = left + (k * 4 + c) * unit;
    for (int r = 0; r < 5; r++){
      int run = 0;
      while ((bits >> (r + run)) & 1) run++;
      if (!run) continue;
      int z = unit * 5 / 2 - r * unit;
      shape_part(0, y, z - run * unit, deep, y + unit, z, skin);
      r += run;
    }
  }
}

int view_distance(int v, int* at){
  int far = 0;
  for (int i = 0; i < 3; i++) far = fx_max(far, fx_abs(seen_views[v].eye.pos[i] - at[i]));
  return far;
}

static int only = -1;                /* see shape_only */
void shape_only(int views){ only = views; }

/* The views (bits) in which each kind of detail belongs, all of them out of
 * mask. */
static int detail_views[5];
static void sort_views(int mask, int* lo, int* hi, int size, int* mid, int* eyes){
  int near = 0;
  int far = 0;
  int tiny = 0;
  int close = 0;
  mask &= only;
  for (int v = 0; (mask >> v) != 0; v++){
    int d = 0;
    if (!((mask >> v) & 1)) continue;
    if (eyes && view_distance(v, eyes) < sized(IN_HEAD, size)){
      mask &= ~(1 << v);
      continue;
    }
    if (mid) d = view_distance(v, mid);
    else for (int a = 0; a < 3; a++) d = fx_max(d, fx_max(lo[a] - seen_views[v].eye.pos[a], seen_views[v].eye.pos[a] - hi[a]));
    d = sized(d, -size) << (seen_views[v].small ? 2 : 0);
    if (d > TINY_OFF) tiny |= 1 << v;
    else if (d > FAR_OFF) far |= 1 << v;
    else {
      near |= 1 << v;
      if (d < CLOSE_UP) close |= 1 << v;
    }
  }
  detail_views[DETAIL_ALL] = mask;
  detail_views[DETAIL_NEAR] = near;
  detail_views[DETAIL_FAR] = far;
  detail_views[DETAIL_TINY] = tiny;
  detail_views[DETAIL_CLOSE] = close;
}

/* Draw all groups in the views that sort_views has found; as they are, or as
 * they come out of end `through`, unless that is -1. */
static void draw_groups(int light[][3], int through){
  for (int i = 0; i < ngroups; i++){
    struct Group* g = &group[i];
    int in = detail_views[g->detail];
    if (!in) continue;
    model_place(&g->at, light);
    if (through >= 0) model_warp(through);
    for (int v = 0; (in >> v) != 0; v++) if ((in >> v) & 1){
      model_enter(v);
      struct Part* p = &part[g->first];
      for (int n = g->count; n > 0; n--){
        model_block(p->lo, p->hi, p->skin);
        p++;
      }
    }
  }
}

void shape_draw(int* lo, int* hi, int more, int light[][3], int size, int* mid, int* eyes){
  int k = cleft_touch(lo, hi) - 1;
  model_clip(k);
  sort_views(model_seen(lo, hi, more), lo, hi, size, mid, eyes);
  draw_groups(light, -1);
  if (k >= 0){
    int far_light[6][3];
    int flo[3];
    int fhi[3];
    int fmid[3];
    int feyes[3];
    int at[3];
    int shift = cleft[k].warp.shift;
    struct Cleft* c = &cleft[cleft[k].mate];
    warp_extent(k, lo, hi, flo, fhi);
    if (mid) warp_point(&cleft[k].warp, mid, fmid);
    if (eyes) warp_point(&cleft[k].warp, eyes, feyes);
    /* Lit like the space before the other end. */
    for (int i = 0; i < 3; i++) at[i] = c->pos[i];
    step_along(at, c->dir ^ 1, 32768);
    model_probe(at, far_light);
    model_clip(cleft[k].mate);
    sort_views(model_seen(flo, fhi, sized(more, shift)), flo, fhi, size + shift, mid ? fmid : 0, eyes ? feyes : 0);
    draw_groups(far_light, k);
  }
  model_clip(-1);
}

void shape_draw_plain(int* lo, int* hi, int more, int light[][3]){
  model_clip(-1);
  sort_views(model_seen(lo, hi, more), lo, hi, 0, 0, 0);
  draw_groups(light, -1);
}

void shape_draw_first(int* lo, int* hi, int more, int light[][3]){
  model_clip(-1);
  sort_views(model_seen(lo, hi, more) & 1, lo, hi, 0, 0, 0);
  draw_groups(light, -1);
}

void shape_shadow(int* foot, int up, int size, int half){
  int c[3];
  int lo[3];
  int hi[3];
  int none[6][3];
  int skin[6];
  struct Place p;
  int u = up >> 1;
  int down = (up & 1) ? 1 : -1;
  int n = 0;
  for (int a = 0; a < 3; a++) c[a] = foot[a] >> 16;
  c[u] = (foot[u] + down * 64) >> 16;
  while (n < 4 && level_box(c[0], c[1], c[2])){
    c[u] += down;
    n++;
  }
  if (n == 4) return;
  int floor = (up & 1) ? c[u] << 16 : (c[u] + 1) << 16;
  int high = sized(fx_abs(foot[u] - floor), -size);
  if (high > 3*ONE_M) return;
  /* Not over an open cleft, where there is no floor. */
  for (int a = 0; a < 3; a++){
    lo[a] = foot[a] - sized(half, size);
    hi[a] = foot[a] + sized(half, size);
  }
  lo[u] = floor - 64;
  hi[u] = floor + 64;
  if (cleft_touch(lo, hi)) return;
  lo[u] = (up & 1) ? floor - 2000 : floor;
  hi[u] = (up & 1) ? floor : floor + 2000;
  int mask = model_seen(lo, hi, sized(CM(5), size)) & only;
  if (!mask) return;
  for (int a = 0; a < 3; a++) c[a] = foot[a];
  c[u] = floor;
  place_stand(&p, c, up, 0, size);
  for (int i = 0; i < 6; i++){
    skin[i] = SKIN_NONE;
    for (int k = 0; k < 3; k++) none[i][k] = 0;
  }
  skin[4] = SKIN_SHADOW;
  model_place(&p, none);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    int far = sized(view_distance(v, c), -size);
    int steps = far > TINY_OFF ? 0 : (far > FAR_OFF ? 1 : 3);
    for (int k = 0; k < steps; k++){
      if (high > (3 - k) * CM(50)) break;
      int r = half - CM(5) + k * CM(5);
      lo[0] = -r;
      lo[1] = -r;
      lo[2] = 0;
      hi[0] = r;
      hi[1] = r;
      hi[2] = 300 + k * 60;
      model_block(lo, hi, skin);
    }
  }
}

/* One shade of a colour less for every channel, `n` of 4 parts of it left. */
static int faint(int color, int n){
  int out = 0;
  for (int k = 0; k < 12; k += 4) out |= (((color >> k) & 15) * n / 4) << k;
  return out;
}

void shape_halo(int* pos, int radius, int color){
  int lo[3];
  int hi[3];
  int none[6][3];
  int pts[8][2];
  struct Place p;
  for (int a = 0; a < 3; a++){
    lo[a] = pos[a] - radius;
    hi[a] = pos[a] + radius;
  }
  if (!level_box_at(pos[0], pos[1], pos[2])) return;
  int mask = model_seen(lo, hi, 0);
  for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) none[i][k] = 0;
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    /* It always faces the viewer. In a mirror right is left, and its axes would
     * be left-handed without a turn. */
    struct Eye* e = &seen_views[v].eye;
    int far = view_distance(v, pos);
    int pixels = (radius >> 6) * FOCAL / fx_max(far >> 6, 1);
    if (far < radius / 2) continue;
    p.scale = 0;
    p.turned = 1;
    for (int a = 0; a < 3; a++){
      p.pos[a] = pos[a];
      p.m[0][a] = -e->m[2][a];
      p.m[1][a] = seen_views[v].flipped ? -e->m[0][a] : e->m[0][a];
      p.m[2][a] = -e->m[1][a];
    }
    model_place(&p, none);
    model_enter(v);
    int rings = pixels > 8 ? 3 : 2;
    for (int r = 0; r < rings; r++){
      int half = radius * (rings - r) / rings;
      int cut = half * 27 / 64;                  /* an octagon */
      int c = faint(color, r + 1);
      if (!c) continue;
      for (int i = 0; i < 4; i++){
        int y = i == 0 || i == 3 ? cut : half;
        int z = i == 1 || i == 2 ? cut : half;
        if (i < 2) z = -z;
        pts[i][0] = y;
        pts[i][1] = z;
        pts[i+4][0] = -y;
        pts[i+4][1] = -z;
      }
      model_flat(r * 64, pts, 8, SKIN_GLOW(c), 0);
    }
  }
}
