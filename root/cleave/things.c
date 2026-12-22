/* The shapes of boxes, machinery, clefts and the player, built from blocks,
 * and the sparks that fly about. Nothing here affects the game. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "models.h"
#include "things.h"

#define CM(x) ((x) * 65536 / 100)

/* One block of a shape. */
struct Part {
  int lo[3];
  int hi[3];
  int skin[6];
};

/* Blocks that move as one. */
struct Group {
  struct Place at;
  int first;
  int count;
  int detail;                        /* for which views, below */
};

/* A shape of many parts has a second set of a few for views that are further
 * than FAR_OFF away, where it is less than 28 pixels high, and a third for
 * those further than TINY_OFF, where it is less than 12. */
#define DETAIL_ALL 0
#define DETAIL_NEAR 1
#define DETAIL_FAR 2
#define DETAIL_TINY 3
#define FAR_OFF (10 * ONE_M)
#define TINY_OFF (24 * ONE_M)

/* The shape being put together. */
#define MAX_PARTS 40
#define MAX_GROUPS 24
static struct Part part[MAX_PARTS];
static struct Group group[MAX_GROUPS];
static int nparts;
static int ngroups;
static int detail;                   /* of the groups that follow */

/* Light on each thing, following the chamber's with a little delay so that a
 * moving box does not flicker from cell to cell. */
static int thing_light[MAX_THINGS][6][3];
static int light_known[MAX_THINGS];

struct Spark {
  int pos[3];
  int vel[3];
  int life;                          /* ticks left, 0 free */
  int full;
  int color;
  int half;                          /* size */
  int heavy;                         /* falls */
};
#define MAX_SPARKS 120
static struct Spark sparks[MAX_SPARKS];
static int next_spark;
static unsigned seed = 77773;

static int rim_color[2] = {COLOR_TEAL, COLOR_AMBER};

void things_reset(void){
  for (int i = 0; i < MAX_THINGS; i++) light_known[i] = 0;
  for (int i = 0; i < MAX_SPARKS; i++) sparks[i].life = 0;
}

/* A random number in -n..n. */
static int jitter(int n){
  return (int)(fx_rand(&seed) % (unsigned)(2*n + 1)) - n;
}

static void spark(int x, int y, int z, int vx, int vy, int vz, int life, int half, int color, int heavy){
  struct Spark* s = &sparks[next_spark];
  next_spark = (next_spark + 1) % MAX_SPARKS;
  s->pos[0] = x;
  s->pos[1] = y;
  s->pos[2] = z;
  s->vel[0] = vx;
  s->vel[1] = vy;
  s->vel[2] = vz;
  s->life = life;
  s->full = life;
  s->half = half;
  s->color = color;
  s->heavy = heavy;
}

void sparks_burst(int* pos, int n, int dir, int color){
  while (n-- > 0){
    int v[3];
    for (int a = 0; a < 3; a++) v[a] = jitter(1800);
    if (dir >= 0) v[dir >> 1] = (dir & 1) ? -fx_abs(v[dir >> 1]) - 900 : fx_abs(v[dir >> 1]) + 900;
    spark(pos[0], pos[1], pos[2], v[0], v[1], v[2], 18 + jitter(10), CM(2), color, 60);
  }
}

/* Motes drifting along machinery that is running. */
static void emit_motes(void){
  for (int k = 0; k < 2; k++){
    struct Cleft* c = &cleft[k];
    if (!c->open || (w.time & 3)) continue;
    /* From the rim, along the wall and off it. */
    int p[3];
    int side = jitter(CLEFT_HALF_W);
    int high = jitter(CLEFT_HALF_H);
    if (fx_rand(&seed) & 1) side = side < 0 ? -CLEFT_HALF_W : CLEFT_HALF_W;
    else high = high < 0 ? -CLEFT_HALF_H : CLEFT_HALF_H;
    for (int a = 0; a < 3; a++) p[a] = c->pos[a];
    p[c->right >> 1] += side;
    p[c->up >> 1] += high;
    int v[3];
    for (int a = 0; a < 3; a++) v[a] = jitter(120);
    int out = c->dir >> 1;
    p[out] += (c->dir & 1) ? 1500 : -1500;
    v[out] = (c->dir & 1) ? 300 : -300;
    spark(p[0], p[1], p[2], v[0], v[1], v[2] + 60, 40, CM(1), rim_color[k], 0);
  }
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    if (t->type == ENT_EXIT && !t->def->p[0] && !(w.time & 1)){
      int x = t->pos[0] + jitter((t->hi[0] - t->lo[0]) >> 1);
      int y = t->pos[1] + jitter((t->hi[1] - t->lo[1]) >> 1);
      spark(x, y, t->pos[2] + 2000, 0, 0, 900 + jitter(400), 70, CM(1), 0xCD8, 0);
    }
    if (t->type == ENT_BOX && t->home > 20 && !t->solid && t->def->p[2] == 0){
      /* A dissolving box falls apart into bits. */
      for (int k = 0; k < 4; k++){
        spark(t->pos[0] + jitter(CUBE_HALF), t->pos[1] + jitter(CUBE_HALF), t->pos[2] + jitter(CUBE_HALF),
              jitter(300), jitter(300), jitter(300) + 250, 26, CM(3), (k & 1) ? 0xBE2 : 0xCCC, 0);
      }
    }
  }
  /* Where a beam ends. */
  for (int i = 0; i < w.nbeams; i++){
    struct Beam* b = &w.beam[i];
    if (b->kind != ENT_EMITTER || (i + 1 < w.nbeams && w.beam[i+1].kind == ENT_EMITTER)) continue;
    int back = (b->dir & 1) ? 900 : -900;
    int v[3];
    for (int a = 0; a < 3; a++) v[a] = jitter(700);
    v[b->dir >> 1] = back;
    spark(b->to[0], b->to[1], b->to[2], v[0], v[1], v[2], 12, CM(1), 0x48F, 80);
  }
}

void things_tick(void){
  for (int i = 0; i < MAX_SPARKS; i++){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    s->life--;
    for (int a = 0; a < 3; a++) s->pos[a] += s->vel[a];
    s->vel[2] -= s->heavy;
  }
  emit_motes();
  /* A shot throws sparks where it ends: many where nothing opened. */
  for (int i = 0; i < w.ncues; i++){
    int color = rim_color[w.me.last_fired];
    if (w.cue[i] == CUE_FIZZLE) sparks_burst(w.shot, 16, w.shot_dir, color);
    if (w.cue[i] == CUE_OPEN) sparks_burst(w.shot, 9, w.shot_dir, color);
    if (w.cue[i] == CUE_FLUSH) sparks_burst(w.me.pos, 12, 4, 0xFB8);
  }
}

static void new_shape(void){
  nparts = 0;
  ngroups = 0;
  detail = DETAIL_ALL;
}

/* The parts that follow are given in the axes of this place. */
static void new_group(struct Place* at){
  if (ngroups == MAX_GROUPS) return;
  struct Group* g = &group[ngroups++];
  g->first = nparts;
  g->count = 0;
  g->detail = detail;
  g->at.turned = at->turned;
  for (int i = 0; i < 3; i++){
    g->at.pos[i] = at->pos[i];
    for (int k = 0; k < 3; k++) g->at.m[i][k] = at->m[i][k];
  }
}

static struct Part* new_part(int x0, int y0, int z0, int x1, int y1, int z1, int skin){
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

/* Whether a prop's signals are all on; one without any is never driven. */
static int driven_prop(struct Thing* t){
  int any = 0;
  for (int i = 0; i < 4; i++){
    int s = t->def->in[i];
    if (!s) continue;
    if (s > 0 ? !w.signal[s] : w.signal[-s]) return 0;
    any = 1;
  }
  return any;
}

/* How far a view is from a place, along the axis where that is most. */
static int view_distance(int v, int* at){
  int far = 0;
  for (int i = 0; i < 3; i++) far = fx_max(far, fx_abs(seen_views[v].eye.pos[i] - at[i]));
  return far;
}

/* Draw the collected parts in every view that may see some of lo..hi of the
 * world. They reach at most `more` beyond that. If the box sticks into a cleft
 * they appear on both sides of it, each side cut off at the wall. When eyes,
 * the place of the player's eyes, are given, views from within 0.35 m of them
 * are left out: nobody sees the inside of their own head. How much detail a
 * view gets is also decided by the way to them. */
static void draw_parts(int* lo, int* hi, int more, int light[][3], int* eyes){
  int k = cleft_touch(lo, hi);
  int far_light[6][3];
  int flo[3];
  int fhi[3];
  int at[3];
  for (int copy = 0; copy < 2; copy++){
    if (copy && !k) break;
    if (copy){
      int a[3];
      int b[3];
      warp_point(&cleft_warp[k-1], lo, a);
      warp_point(&cleft_warp[k-1], hi, b);
      for (int i = 0; i < 3; i++){
        flo[i] = fx_min(a[i], b[i]);
        fhi[i] = fx_max(a[i], b[i]);
      }
      if (eyes) warp_point(&cleft_warp[k-1], eyes, at);
      /* Lit like the space before the other end. */
      struct Cleft* c = &cleft[2-k];
      for (int i = 0; i < 3; i++) a[i] = c->pos[i];
      a[c->dir >> 1] += (c->dir & 1) ? 32768 : -32768;
      model_probe(a, far_light);
      model_clip(2 - k);
    } else {
      for (int i = 0; i < 3; i++){
        flo[i] = lo[i];
        fhi[i] = hi[i];
        if (eyes) at[i] = eyes[i];
      }
      model_clip(k ? k - 1 : -1);
    }
    int mask = model_seen(flo, fhi, more);
    int far_views = 0;
    int tiny_views = 0;
    if (eyes) for (int v = 0; (mask >> v) != 0; v++){
      if (!(mask & (1 << v))) continue;
      int far = view_distance(v, at);
      if (far < CM(35)) mask &= ~(1 << v);
      if (far > TINY_OFF) tiny_views |= 1 << v;
      else if (far > FAR_OFF) far_views |= 1 << v;
    }
    for (int i = 0; i < ngroups; i++){
      struct Group* g = &group[i];
      int in = mask;
      if (g->detail == DETAIL_NEAR) in &= ~(far_views | tiny_views);
      if (g->detail == DETAIL_FAR) in &= far_views;
      if (g->detail == DETAIL_TINY) in &= tiny_views;
      if (!in) continue;
      model_place(&g->at, copy ? far_light : light);
      if (copy) model_warp(k - 1);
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
  model_clip(-1);
}

/* Soft shadow on whatever floor is below a thing. */
static void draw_shadow(int x, int y, int z, int half){
  int c = (z - 64) >> 16;
  int cx = x >> 16;
  int cy = y >> 16;
  int n = 0;
  while (n < 4 && level_cell_box(cx, cy, c) >= 0){
    c--;
    n++;
  }
  if (n == 4) return;
  int floor = (c + 1) << 16;
  int high = z - floor;
  if (high > 3*ONE_M) return;
  /* Not over an open cleft, where there is no floor. */
  int lo[3];
  int hi[3];
  lo[0] = x - half;
  lo[1] = y - half;
  lo[2] = floor - 64;
  hi[0] = x + half;
  hi[1] = y + half;
  hi[2] = floor + 64;
  if (cleft_touch(lo, hi)) return;
  struct Place p;
  int none[6][3];
  place_yaw(&p, x, y, floor, 0);
  lo[2] = floor;
  hi[2] = floor + 2000;
  int mask = model_seen(lo, hi, CM(5));
  for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) none[i][k] = 0;
  model_place(&p, none);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    int skin[6];
    int far = view_distance(v, p.pos);
    int steps = far > TINY_OFF ? 0 : (far > FAR_OFF ? 1 : 3);
    for (int i = 0; i < 6; i++) skin[i] = SKIN_NONE;
    skin[4] = SKIN_SHADOW;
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

static void draw_box(int i, struct Thing* t, int light[][3]){
  struct Place p;
  if (t->home) return;
  place_yaw(&p, t->pos[0], t->pos[1], t->pos[2], t->yaw);
  new_group(&p);
  int prism = t->def->p[0] == 1;
  int on = t->ground >= 0 && w.thing[t->ground].type == ENT_BUTTON;
  int skin = prism ? PIC_PRISM : (on || w.me.holding == i ? PIC_CUBE_ON : PIC_CUBE);
  if (prism && t->on) skin |= SKIN_SHINE;
  struct Part* q = new_part(-CUBE_HALF, -CUBE_HALF, -CUBE_HALF, CUBE_HALF, CUBE_HALF, CUBE_HALF, skin);
  if (prism) q->skin[0] = PIC_PRISM_FRONT | (t->on ? SKIN_SHINE : 0);
  /* Turned boxes reach a little further. */
  int lo[3];
  int hi[3];
  int more = (t->yaw & 16383) ? CM(16) : 0;
  for (int a = 0; a < 3; a++){
    lo[a] = t->lo[a] - (a < 2 ? more : 0);
    hi[a] = t->hi[a] + (a < 2 ? more : 0);
  }
  draw_parts(lo, hi, 0, light, 0);
  draw_shadow(t->pos[0], t->pos[1], t->pos[2] - CUBE_HALF, CUBE_HALF);
}

static void draw_door(struct Thing* t, int light[][3]){
  struct Place p;
  place_yaw(&p, 0, 0, 0, 0);
  new_group(&p);
  int a = t->hi[0] - t->lo[0] > t->hi[1] - t->lo[1] ? 0 : 1;
  int half = (t->hi[a] - t->lo[a]) >> 1;
  int gone = fx_mul16(half, t->phase);
  int mid = t->lo[a] + half;
  int o = 1 - a;
  int c = (t->lo[o] + t->hi[o]) >> 1;
  for (int k = 0; k < 2; k++){
    int lo[3];
    int hi[3];
    lo[a] = k ? mid + gone : t->lo[a] - gone;
    hi[a] = k ? t->hi[a] + gone : mid - gone;
    lo[o] = c - CM(11);
    hi[o] = c + CM(11);
    lo[2] = t->lo[2];
    hi[2] = t->hi[2];
    struct Part* q = new_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], PIC_DOOR_EDGE);
    /* The striped edge belongs in the middle: at the high end of the lower
     * leaf. Pictures run up the axis on sides -y and +x. */
    q->skin[o*2] = PIC_DOOR_EDGE | (((o == 1) != (k == 1)) ? SKIN_FLIP : 0);
    q->skin[o*2 + 1] = PIC_DOOR_EDGE | (((o == 0) != (k == 1)) ? SKIN_FLIP : 0);
    q->skin[a*2] = SKIN_FLAT(0x666);
    q->skin[a*2 + 1] = SKIN_FLAT(0x666);
    q->skin[4] = SKIN_NONE;
    q->skin[5] = SKIN_NONE;
  }
  /* A lamp over it: amber when locked. */
  int lo[3];
  int hi[3];
  lo[a] = mid - CM(40);
  hi[a] = mid + CM(40);
  lo[o] = c - CM(16);
  hi[o] = c + CM(16);
  lo[2] = t->hi[2] - CM(8);
  hi[2] = t->hi[2] - CM(2);
  new_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], SKIN_LAMP(t->on ? COLOR_TEAL : COLOR_AMBER));
  draw_parts(t->lo, t->hi, gone + CM(16), light, 0);
}

/* A flat machine on the floor that can be pressed. */
static void draw_button(struct Thing* t, int light[][3]){
  struct Place p;
  place_yaw(&p, t->pos[0], t->pos[1], t->pos[2], 0);
  new_group(&p);
  new_part(-CM(50), -CM(50), 0, CM(50), CM(50), CM(3), SKIN_FLAT(0x333));
  struct Part* q = new_part(-CM(45), -CM(45), CM(3), CM(45), CM(45), t->hi[2] - t->pos[2], SKIN_FLAT(0x777));
  q->skin[4] = (t->on ? PIC_BUTTON_ON : PIC_BUTTON) | (t->on ? SKIN_SHINE : 0);
  draw_parts(t->lo, t->hi, CM(6), light, 0);
}

static void draw_pedestal(struct Thing* t, int light[][3]){
  struct Place p;
  place_yaw(&p, t->pos[0], t->pos[1], t->pos[2], 0);
  new_group(&p);
  int c = t->on ? COLOR_TEAL : 0x23E;
  new_part(-CM(15), -CM(15), 0, CM(15), CM(15), CM(4), SKIN_FLAT(0x444));
  new_part(-CM(9), -CM(9), CM(4), CM(9), CM(9), CM(96), PIC_METAL);
  new_part(-CM(14), -CM(14), CM(96), CM(14), CM(14), CM(102), SKIN_FLAT(0xBBB));
  int high = CM(108) - fx_mul16(CM(4), t->phase);
  new_part(-CM(8), -CM(8), CM(102), CM(8), CM(8), high, SKIN_LAMP(c));
  int hi[3];
  hi[0] = t->hi[0];
  hi[1] = t->hi[1];
  hi[2] = t->pos[2] + CM(110);
  draw_parts(t->lo, hi, 0, light, 0);
}

/* The source or target of a beam on a wall, looking along dir. */
static void draw_eyepiece(struct Thing* t, int light[][3], int dir, int pic){
  struct Place p;
  place_axes(&p, t->pos, dir, (dir >> 1) == 2 ? 0 : 4);
  new_group(&p);
  new_part(0, -CM(42), -CM(42), CM(6), CM(42), CM(42), SKIN_FLAT(0x444));
  struct Part* q = new_part(CM(6), -CM(36), -CM(36), CM(16), CM(36), CM(36), SKIN_FLAT(0x888));
  q->skin[0] = pic;
  int lo[3];
  int hi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - CM(40);
    hi[a] = t->pos[a] + CM(40);
  }
  draw_parts(lo, hi, CM(3), light, 0);
}

static void draw_bus_source(struct Thing* t, int light[][3]){
  struct Place p;
  int dir = t->def->dir;
  place_axes(&p, t->pos, dir, (dir >> 1) == 2 ? 0 : 4);
  new_group(&p);
  new_part(0, -CM(62), -CM(16), CM(14), CM(62), CM(10), SKIN_FLAT(0x666));
  new_part(CM(14), -CM(50), -CM(6), CM(16), CM(50), 0, SKIN_LAMP(t->on ? 0xFD6 : 0x532));
  int lo[3];
  int hi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - CM(60);
    hi[a] = t->pos[a] + CM(60);
  }
  draw_parts(lo, hi, CM(3), light, 0);
}

static void draw_lift(struct Thing* t, int light[][3]){
  struct Place p;
  int hx = t->def->size[0] >> 1;
  int hy = t->def->size[1] >> 1;
  place_yaw(&p, t->pos[0], t->pos[1], t->pos[2], 0);
  new_group(&p);
  struct Part* q = new_part(-hx, -hy, -CM(20), hx, hy, 0, SKIN_FLAT(0x555));
  q->skin[4] = PIC_LIFT;
  new_part(-hx - 600, -hy - 600, -CM(9), hx + 600, hy + 600, -CM(5), SKIN_LAMP(t->phase == 65536 ? COLOR_TEAL : COLOR_AMBER));
  int lo[3];
  int hi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = t->lo[a];
    hi[a] = t->hi[a];
  }
  /* The column that carries it, if it goes straight up. */
  int low = fx_min(t->def->pos[2], t->def->p[2]);
  if (t->def->p[0] == t->def->pos[0] && t->def->p[1] == t->def->pos[1] && t->pos[2] - low > CM(4)){
    struct Part* c = new_part(-CM(18), -CM(18), low - t->pos[2] - CM(20), CM(18), CM(18), -CM(20), PIC_METAL);
    c->skin[4] = SKIN_NONE;
    c->skin[5] = SKIN_NONE;
    lo[2] = low - CM(20);
  }
  draw_parts(lo, hi, CM(1), light, 0);
}

static void draw_pad(struct Thing* t, int light[][3]){
  struct Place p;
  /* Its chevrons point where it throws. */
  int dx = t->def->p[0] - t->pos[0];
  int dy = t->def->p[1] - t->pos[1];
  int yaw = fx_abs(dx) > fx_abs(dy) ? (dx > 0 ? -16384 : 16384) : (dy > 0 ? 0 : 32768);
  place_yaw(&p, t->pos[0], t->pos[1], t->pos[2], yaw);
  new_group(&p);
  int up = t->timer > 0 ? t->timer * 600 : 0;
  struct Part* q = new_part(-CM(45), -CM(45), 0, CM(45), CM(45), CM(6) + up, SKIN_FLAT(0x555));
  q->skin[4] = (PIC_PAD + (t->on ? (w.time >> 3) % 3 : 3)) | SKIN_SHINE;
  draw_parts(t->lo, t->hi, CM(6) + up, light, 0);
}

/* The device, given a place whose x axis points forward, at `size` (Q16) of
 * its true size. open spreads the prongs. */
static void tool_parts(struct Place* p, int size, int color, int open){
  new_group(p);
  int c[13][7];
  int n = 0;
  int blocks[6];
  /* Forward, left, up; centimetres. */
#define TOOL_BLOCK(a, b, d, e, f, g, s) c[n][0] = a; c[n][1] = b; c[n][2] = d; c[n][3] = e; c[n][4] = f; c[n][5] = g; c[n][6] = s; n++
  TOOL_BLOCK(-10, -4, -5, 2, 4, 4, SKIN_FLAT(0x333));
  TOOL_BLOCK(2, -5, -4, 22, 5, 5, SKIN_FLAT(0xEEE));
  TOOL_BLOCK(4, -5, 5, 18, 5, 6, SKIN_FLAT(0x444));
  TOOL_BLOCK(22, -4, -3, 26, 4, 4, SKIN_FLAT(0x555));
  TOOL_BLOCK(26, -2, 4 + open, 40, 2, 7 + open, SKIN_FLAT(0xCCC));
  TOOL_BLOCK(26, -2, -6 - open, 40, 2, -3 - open, SKIN_FLAT(0xCCC));
  TOOL_BLOCK(40, -1, 3 + open, 46, 1, 6 + open, SKIN_FLAT(0x444));
  TOOL_BLOCK(40, -1, -5 - open, 46, 1, -2 - open, SKIN_FLAT(0x444));
  TOOL_BLOCK(26, -2, -1, 34, 2, 2, SKIN_LAMP(color));
  TOOL_BLOCK(7, -2, 6, 9, 2, 7, SKIN_LAMP(COLOR_TEAL));
  TOOL_BLOCK(12, -2, 6, 14, 2, 7, SKIN_LAMP(COLOR_AMBER));
  for (int i = 0; i < n; i++){
    for (int k = 0; k < 6; k++) blocks[k] = fx_mul16(CM(c[i][k]), size);
    new_part(blocks[0], blocks[1], blocks[2], blocks[3], blocks[4], blocks[5], c[i][6]);
  }
}

static void draw_pickup(struct Thing* t, int light[][3]){
  struct Place p;
  place_yaw(&p, t->pos[0], t->pos[1], t->pos[2] + CM(110) + fx_sin(w.time * 400) / 200000, w.time * 220);
  tool_parts(&p, CM(130), (w.time >> 5) & 1 ? COLOR_TEAL : COLOR_AMBER, 0);
  int lo[3];
  int hi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - (a == 2 ? 0 : CM(49));
    hi[a] = t->pos[a] + (a == 2 ? CM(180) : CM(49));
  }
  draw_parts(lo, hi, CM(12), light, 0);
}

/* One face of a crystal: a polygon standing at `at` + (c, s) * out, facing
 * (c, s) in the plane but tilted so that it rises by `lean` (Q30 sine) from
 * the horizontal. bright is its light, 0..255; glow a colour added to it. */
static void crystal_face(int* at, int c, int s, int out, int z, int lean, int flat, int pts[][2], int n,
                         int skin, int bright, int glow, int* frame, int mask){
  struct Place p;
  int light[6][3];
  p.turned = 1;
  p.pos[0] = at[0] + fx_mul30(out, c);
  p.pos[1] = at[1] + fx_mul30(out, s);
  p.pos[2] = at[2] + z;
  /* Its normal, the horizontal along it, and what is left. */
  p.m[0][0] = MULH(c, flat) << 2;
  p.m[0][1] = MULH(s, flat) << 2;
  p.m[0][2] = lean;
  p.m[1][0] = -s;
  p.m[1][1] = c;
  p.m[1][2] = 0;
  p.m[2][0] = -(MULH(c, lean) << 2);
  p.m[2][1] = -(MULH(s, lean) << 2);
  p.m[2][2] = flat;
  for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) light[i][k] = bright;
  model_place(&p, light);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    model_flat(0, pts, n, skin, frame);
    if (glow) model_flat(300, pts, n, SKIN_GLOW(glow), 0);
  }
}

int things_voices[4];

/* A crystal of dioptase: a hexagonal prism with a pyramid at either end,
 * turning about its axis. It is one of the machine's four idle threads, and
 * bright while that has nothing to do. The first is the one that speaks. */
static void draw_crystal(int i, struct Thing* t){
  int at[3];
  int lo[3];
  int hi[3];
  int pts[4][2];
  int frame[4];
  int r = t->def->size[0] >> 1;                  /* corner to axis */
  int apothem = fx_mul30(r, 929887697);          /* cos 30 */
  int half = (t->def->size[2] >> 1) - r;
  int slope = fx_isqrt((r >> 4)*(r >> 4) + (apothem >> 4)*(apothem >> 4)) << 4;
  int flat = fx_div16(r, slope) << 14;           /* of the pyramids' normals */
  int lean = fx_div16(apothem, slope) << 14;
  /* How awake it is follows its signal slowly. Of those that have one, only
   * number 0 is half awake from the beginning: it does the talking. */
  int goal = !t->def->in[0] || driven_prop(t) ? 65536 : (t->def->p[2] ? 9000 : 42000);
  t->phase += (goal - t->phase) / 40;
  int float_z = fx_sin(w.time * 160 + i * 20000) / 14000;
  for (int a = 0; a < 3; a++) at[a] = t->pos[a];
  at[2] += (t->def->size[2] >> 1) + float_z;
  for (int a = 0; a < 3; a++){
    int e = a == 2 ? half + r : r;
    lo[a] = at[a] - e;
    hi[a] = at[a] + e;
  }
  int mask = model_seen(lo, hi, CM(1));
  if (!mask) return;
  int spin = w.time * (t->def->p[1] ? t->def->p[1] : 90) + i * 9000;
  int* e = seen_views[0].eye.pos;
  int toward = fx_atan2(e[1] - at[1], e[0] - at[0]);
  int say = things_voices[t->def->p[2] & 3];
  int breath = (fx_sin(w.time * 300 + i * 16000) >> 25) + 32;            /* 0..64 */
  int base = 60 + fx_mul16(90 + breath, t->phase) + say / 3;
  int glow = fx_mul16(1 + (breath >> 5) + (say >> 5), t->phase);
  glow = (glow >> 1) | (glow << 4) | ((glow * 3 >> 2) << 8);
  for (int f = 0; f < 6; f++){
    int angle = spin + f * 10923;
    int c = fx_cos(angle);
    int s = fx_sin(angle);
    int off = (angle - toward) & 65535;
    if (off > 32768) off -= 65536;
    /* Lit from the left of the viewer; a face that mirrors the lamp flashes. */
    int b = base + (fx_cos(off + 9000) >> 24);
    int flash = 2600 - fx_abs(off + 5200);
    int fg = glow;
    if (flash > 0){
      b += flash / 14;
      fg |= flash > 1500 ? 0x343 : 0x121;
    }
    pts[0][0] = -(r >> 1);
    pts[0][1] = -half;
    pts[1][0] = r >> 1;
    pts[1][1] = -half;
    pts[2][0] = r >> 1;
    pts[2][1] = half;
    pts[3][0] = -(r >> 1);
    pts[3][1] = half;
    frame[0] = -(r >> 1);
    frame[1] = -half;
    frame[2] = r >> 1;
    frame[3] = half;
    crystal_face(at, c, s, apothem, 0, 0, UNIT30, pts, 4, PIC_GEM, fx_clamp(b, 20, 255), fg, frame, mask);
    pts[0][1] = 0;
    pts[1][1] = 0;
    pts[2][0] = 0;
    pts[2][1] = slope;
    frame[1] = 0;
    frame[3] = slope;
    crystal_face(at, c, s, apothem, half, lean, flat, pts, 3, PIC_GEM_TIP, fx_clamp(b + 45, 20, 255), fg, frame, mask);
    pts[1][0] = 0;
    pts[1][1] = -slope;
    pts[2][0] = r >> 1;
    pts[2][1] = 0;
    frame[1] = -slope;
    frame[3] = 0;
    crystal_face(at, c, s, apothem, -half, -lean, flat, pts, 3, PIC_GEM, fx_clamp(b - 50, 20, 255), glow, frame, mask);
  }
}

/* The way out: four posts of light that breathe. */
static void draw_exit(struct Thing* t, int light[][3]){
  struct Place p;
  place_yaw(&p, 0, 0, 0, 0);
  new_group(&p);
  int pulse = (fx_sin(w.time * 500) >> 28) + 5;              /* 1..9 */
  int glow = pulse | (pulse << 4) | ((pulse / 2 + 1) << 8);
  int r = CM(4);
  for (int k = 0; k < 4; k++){
    int x = (k & 1) ? t->hi[0] - CM(8) : t->lo[0] + CM(8);
    int y = (k & 2) ? t->hi[1] - CM(8) : t->lo[1] + CM(8);
    new_part(x - r, y - r, t->lo[2], x + r, y + r, t->hi[2], SKIN_LAMP(0xDFC));
    new_part(x - 3*r, y - 3*r, t->lo[2], x + 3*r, y + 3*r, t->hi[2], SKIN_GLOW(glow >> 1 & 0x777));
  }
  struct Part* q = new_part(t->lo[0], t->lo[1], t->lo[2], t->hi[0], t->hi[1], t->lo[2] + CM(2), SKIN_NONE);
  q->skin[4] = SKIN_GLOW(glow);
  draw_parts(t->lo, t->hi, CM(5), light, 0);
}

/* The flush field: a sheet of streaming bits. */
static void draw_field(struct Thing* t, int light[][3]){
  struct Place p;
  if (!t->on) return;
  place_yaw(&p, 0, 0, 0, 0);
  new_group(&p);
  int a = t->hi[0] - t->lo[0] < t->hi[1] - t->lo[1] ? 0 : 1;
  int lo[3];
  int hi[3];
  for (int i = 0; i < 3; i++){
    lo[i] = t->lo[i];
    hi[i] = t->hi[i];
  }
  int mid = (lo[a] + hi[a]) >> 1;
  lo[a] = mid - CM(6);
  hi[a] = mid + CM(6);
  /* Two sheets, a hand apart and out of step: the front of the near one and
   * the front of the far one. */
  struct Part* q = new_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], SKIN_NONE);
  int f = PIC_FIELD + ((w.time >> 2) & 7);
  q->skin[a*2] = f;
  q->skin[a*2 + 1] = f;
  lo[a] = mid;
  hi[a] = mid;
  q = new_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], SKIN_NONE);
  f = PIC_FIELD + ((w.time / 3 + 3) & 7);
  q->skin[a*2] = f | SKIN_FLIP;
  q->skin[a*2 + 1] = f | SKIN_FLIP;
  draw_parts(t->lo, t->hi, CM(6), light, 0);
}

static void draw_beam(struct Beam* b, int light[][3]){
  struct Place p;
  int lo[3];
  int hi[3];
  int len = 0;
  for (int a = 0; a < 3; a++){
    lo[a] = fx_min(b->from[a], b->to[a]);
    hi[a] = fx_max(b->from[a], b->to[a]);
    len += hi[a] - lo[a];
  }
  new_shape();
  if (b->kind == ENT_BUS){
    /* y runs along it and z is up from the side one walks on. */
    place_axes(&p, b->from, dir_cross(b->dir, b->flat), b->flat);
    new_group(&p);
    struct Part* q = new_part(-CM(50), 0, -CM(5), CM(50), len, 0, SKIN_GLOW(0x320));
    int f = PIC_BUS + ((w.time >> 2) & 7);       /* 1/8 m each: BUS_SPEED of world.c */
    q->skin[4] = f;
    q->skin[5] = f;
    q->skin[2] = SKIN_NONE;
    q->skin[3] = SKIN_NONE;
    for (int a = 0; a < 3; a++) if (a != (b->dir >> 1)){
      lo[a] -= CM(49);
      hi[a] += CM(49);
    }
  } else {
    place_axes(&p, b->from, b->dir, (b->dir >> 1) == 2 ? 0 : 4);
    new_group(&p);
    int thin = CM(1);
    int wide = CM(3) + (fx_sin(w.time * 3000) >> 22);
    new_part(0, -thin, -thin, len, thin, thin, SKIN_LAMP(0xBCF));
    new_part(0, -wide, -wide, len, wide, wide, SKIN_GLOW(0x02A));
    new_part(0, -3*wide, -3*wide, len, 3*wide, 3*wide, SKIN_GLOW(0x003));
    for (int a = 0; a < 3; a++) if (a != (b->dir >> 1)){
      lo[a] -= 640;
      hi[a] += 640;
    }
  }
  int mask = model_seen(lo, hi, CM(10));
  model_place(&p, light);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    for (int i = 0; i < nparts; i++) model_block(part[i].lo, part[i].hi, part[i].skin);
  }
}

/* The corners, counterclockwise, of a cleft's outline at `size` (Q16) of the
 * full one and then widened by `more` on every side. */
static void rim(int size, int more, int out[][2]){
  int half_w = CLEFT_HALF_W;
  int half_h = CLEFT_HALF_H;
  int cut_w = CLEFT_CUT_W;
  int cut_h = CLEFT_CUT_H;
  if (size < ONE_M){
    half_w = fx_mul16(half_w, size);
    half_h = fx_mul16(half_h, size);
    cut_w = fx_mul16(cut_w, size);
    cut_h = fx_mul16(cut_h, size);
  }
  int top = half_w - cut_w + ((more * 17) >> 5);
  int side = half_h - cut_h + ((more * 10) >> 5);
  half_w += more;
  half_h += more;
  for (int i = 0; i < 4; i++){
    int y = i == 0 || i == 3 ? top : half_w;
    int z = i == 1 || i == 2 ? side : half_h;
    if (i < 2) z = -z;
    out[i][0] = y;
    out[i][1] = z;
    out[i+4][0] = -y;
    out[i+4][1] = -z;
  }
}

static void draw_cleft(int k){
  struct Cleft* c = &cleft[k];
  struct Place p;
  int none[6][3];
  int lo[3];
  int hi[3];
  int frame[4];
  int rings[40][2];
  int skin[4];
  int other[4];
  if (!c->open) return;
  int size = cleft_iris(k);
  int hole = cleft_hole();
  if (hole < ONE_M / 16) hole = 0;
  place_axes(&p, c->pos, c->dir ^ 1, c->up);
  for (int i = 0; i < 6; i++) for (int j = 0; j < 3; j++) none[i][j] = 0;
  /* The cells before it decide which views it is in; its light reaches a
   * little further, but not past a corner of the wall. */
  for (int a = 0; a < 3; a++){
    lo[a] = c->pos[a] - 2000;
    hi[a] = c->pos[a] + 2000;
  }
  lo[c->right >> 1] -= CLEFT_HALF_W - 4000;
  hi[c->right >> 1] += CLEFT_HALF_W - 4000;
  lo[c->up >> 1] -= CLEFT_HALF_H - 4000;
  hi[c->up >> 1] += CLEFT_HALF_H - 4000;
  int mask = model_seen(lo, hi, CM(30));
  if (!mask) return;
  int bright = SKIN_LAMP(k ? 0x8EF : 0xEF9);
  /* Glints run along the rim. */
  int glint = 0;
  for (int i = 0; i < 8; i++) if (((w.time >> 2) + i * 3) % 11 < 4) glint |= 1 << i;
  rim(size, 0, rings);
  rim(size, CM(2), rings + 8);
  rim(size, CM(6), rings + 16);
  rim(size, CM(12), rings + 24);
  rim(size, CM(26), rings + 32);
  skin[0] = bright;
  skin[1] = SKIN_LAMP(rim_color[k]);
  skin[2] = SKIN_GLOW(k ? 0x037 : 0x561);
  skin[3] = SKIN_GLOW(k ? 0x013 : 0x230);
  other[0] = bright;
  other[1] = bright;
  other[2] = skin[2];
  other[3] = skin[3];
  model_place(&p, none);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    int far = view_distance(v, c->pos);
    if (hole < size){
      int film = PIC_MEMBRANE + k*4 + ((w.time >> 3) & 3);
      frame[0] = -CLEFT_HALF_W;
      frame[1] = -CLEFT_HALF_H;
      frame[2] = CLEFT_HALF_W;
      frame[3] = CLEFT_HALF_H;
      if (hole){
        /* Closed but for the middle: a ring of film. */
        int in[8][2];
        int q[4][2];
        rim(hole, 0, in);
        for (int i = 0; i < 8; i++){
          int j = (i + 1) & 7;
          for (int a = 0; a < 2; a++){
            q[0][a] = rings[i][a];
            q[1][a] = rings[j][a];
            q[2][a] = in[j][a];
            q[3][a] = in[i][a];
          }
          model_flat(400, q, 4, film, frame);
        }
      } else {
        model_flat(400, rings, 8, film, frame);
      }
    }
    if (far > 14*ONE_M){
      /* Too small for the finer bands: one from the rim's inside to its
       * outside. */
      int thin[16][2];
      for (int i = 0; i < 8; i++) for (int a = 0; a < 2; a++){
        thin[i][a] = rings[i][a];
        thin[i+8][a] = rings[i+16][a];
      }
      model_rings(600, thin, 8, 2, skin + 1, other + 1, 0);
    } else {
      model_rings(600, rings, 8, far < 8*ONE_M ? 5 : 4, skin, other, glint);
    }
  }
}

/* A limb hanging from (x, y, z) in the body's axes, swung forward by angle.
 * end receives where it stops. */
static void limb(struct Place* body, int x, int y, int z, int angle, int len, int thick, int skin, int* end){
  struct Place p;
  for (int i = 0; i < 3; i++){
    p.pos[i] = body->pos[i] + fx_mul30(x, body->m[0][i]) + fx_mul30(y, body->m[1][i]) + fx_mul30(z, body->m[2][i]);
    for (int k = 0; k < 3; k++) p.m[i][k] = body->m[i][k];
  }
  p.turned = 1;
  place_pitch(&p, -angle);
  new_group(&p);
  new_part(-thick, -thick, -len, thick, thick, thick, skin);
  end[0] = x + fx_mul30(len, fx_sin(angle));
  end[1] = y;
  end[2] = z - fx_mul30(len, fx_cos(angle));
}

/* The player, as seen through a cleft: a small robot in a white shell. */
static void draw_player(void){
  struct Place p;
  struct Player* m = &w.me;
  int light[6][3];
  int at[3];
  int end[3];
  int lo[3];
  int hi[3];
  if (m->dead) return;                           /* the falling view would be inside it */
  int z = m->pos[2] + m->sag[2];
  place_yaw(&p, m->pos[0] + m->sag[0], m->pos[1] + m->sag[1], z, m->yaw);
  p.turned = 1;
  for (int a = 0; a < 3; a++) at[a] = p.pos[a];
  at[2] += CM(100);
  model_probe(at, light);
  at[2] = z + EYE_HIGH;
  int speed = fx_max(fx_abs(m->vel[0]), fx_abs(m->vel[1]));
  int amount = fx_min(speed * 2, 7000);
  int phase = m->stride >> 2;                    /* a full cycle every 4 m */
  int swing = fx_mul30(amount, fx_sin(phase));
  if (!m->grounded) swing = 4500;
  int white = SKIN_FLAT(0xEEE);
  int grey = SKIN_FLAT(0x777);
  int dark = SKIN_FLAT(0x333);
  new_shape();
  detail = DETAIL_NEAR;
  /* Head, tilted halfway with the view, and its visor. */
  struct Place head;
  place_yaw(&head, p.pos[0], p.pos[1], z + CM(158), m->yaw);
  place_pitch(&head, -m->pitch / 2);
  new_group(&head);
  new_part(-CM(13), -CM(14), -CM(10), CM(13), CM(14), CM(17), white);
  new_part(CM(8), -CM(12), -CM(2), CM(15), CM(12), CM(9), SKIN_LAMP(0xCD4));
  new_group(&p);
  new_part(-CM(5), -CM(5), CM(140), CM(5), CM(5), CM(150), dark);
  /* Body, pack, hips. */
  struct Part* q = new_part(-CM(12), -CM(20), CM(98), CM(13), CM(20), CM(143), white);
  q->skin[0] = PIC_SHELL;
  new_part(-CM(22), -CM(14), CM(104), -CM(12), CM(14), CM(138), grey);
  new_part(-CM(23), -CM(3), CM(126), -CM(22), CM(3), CM(132), SKIN_LAMP(rim_color[m->last_fired]));
  new_part(-CM(10), -CM(14), CM(84), CM(10), CM(14), CM(98), dark);
  for (int k = 0; k < 2; k++){
    int y = k ? CM(10) : -CM(10);
    int s = k ? swing : -swing;
    limb(&p, 0, y, CM(86), s, CM(40), CM(7), white, end);
    /* The knee bends while the leg swings back. */
    int knee = s - fx_max(-s, 0) / 2 - amount / 6;
    limb(&p, end[0], end[1], end[2], knee, CM(38), CM(6), grey, end);
    new_group(&p);
    struct Part* foot = new_part(end[0] - CM(8), y - CM(7), end[2] - CM(8), end[0] + CM(16), y + CM(7), end[2] + CM(2), white);
    foot->skin[5] = dark;
  }
  limb(&p, 0, CM(26), CM(136), -swing, CM(30), CM(5), white, end);
  limb(&p, end[0], end[1], end[2], -swing + 3500, CM(28), CM(5), grey, end);
  /* The right arm holds the tool out ahead. */
  limb(&p, 0, -CM(26), CM(136), 5000, CM(28), CM(5), white, end);
  limb(&p, end[0], end[1], end[2], 14000 + m->pitch / 2, CM(26), CM(5), grey, end);
  if (m->tools){
    struct Place t;
    for (int i = 0; i < 3; i++) t.pos[i] = p.pos[i] + fx_mul30(end[0], p.m[0][i]) + fx_mul30(end[1], p.m[1][i]) + fx_mul30(end[2], p.m[2][i]);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) t.m[i][k] = p.m[i][k];
    t.turned = 1;
    place_pitch(&t, -m->pitch);
    new_group(&t);
    new_part(-CM(6), -CM(5), -CM(5), CM(20), CM(5), CM(5), white);
    new_part(CM(20), -CM(2), CM(2), CM(36), CM(2), CM(5), grey);
    new_part(CM(20), -CM(2), -CM(5), CM(36), CM(2), -CM(2), grey);
    new_part(CM(20), -CM(2), -CM(2), CM(27), CM(2), CM(2), SKIN_LAMP(rim_color[m->last_fired]));
  }
  /* The same figure in eight blocks. */
  detail = DETAIL_FAR;
  new_group(&head);
  q = new_part(-CM(13), -CM(14), -CM(14), CM(14), CM(14), CM(17), white);
  q->skin[0] = SKIN_LAMP(0xCD4);
  new_group(&p);
  new_part(-CM(12), -CM(20), CM(84), CM(13), CM(20), CM(143), white);
  new_part(-CM(22), -CM(14), CM(104), -CM(12), CM(14), CM(138), grey);
  limb(&p, 0, -CM(10), CM(86), -swing, CM(80), CM(7), white, end);
  limb(&p, 0, CM(10), CM(86), swing, CM(80), CM(7), white, end);
  limb(&p, 0, CM(26), CM(136), -swing, CM(56), CM(5), grey, end);
  limb(&p, 0, -CM(26), CM(136), 9000, CM(50), CM(5), grey, end);
  /* And in three. */
  detail = DETAIL_TINY;
  new_group(&p);
  q = new_part(-CM(13), -CM(14), CM(146), CM(14), CM(14), CM(175), white);
  q->skin[0] = SKIN_LAMP(0xCD4);
  q = new_part(-CM(22), -CM(26), CM(84), CM(13), CM(26), CM(143), white);
  q->skin[1] = grey;
  new_part(-CM(7), -CM(16), 0, CM(7), CM(16), CM(84), SKIN_FLAT(0xAAA));
  for (int a = 0; a < 3; a++){
    lo[a] = p.pos[a] - (a == 2 ? 0 : CM(34));
    hi[a] = p.pos[a] + (a == 2 ? CM(176) : CM(34));
  }
  draw_parts(lo, hi, CM(48), light, at);
  draw_shadow(m->pos[0], m->pos[1], m->pos[2] + 64, CM(28));
}

/* The flash of a shot: a line of light from the tool to where it ended, thinner
 * as it fades. */
static void draw_shot(void){
  struct Eye* e = &seen_views[0].eye;
  struct Place p;
  int none[6][3];
  int d[3];
  int lo[3];
  int hi[3];
  int age = w.me.recoil;
  if (age > 6 || w.me.dead) return;
  /* From the point of the tool in the picture, 0.6 m ahead of the eye. */
  for (int a = 0; a < 3; a++){
    p.pos[a] = e->pos[a] + fx_mul30(CM(60), e->m[2][a]) + fx_mul30(CM(17), e->m[0][a]) + fx_mul30(CM(14), e->m[1][a]);
    d[a] = w.shot[a] - p.pos[a];
    lo[a] = fx_min(p.pos[a], w.shot[a]) - CM(3);
    hi[a] = fx_max(p.pos[a], w.shot[a]) + CM(3);
  }
  int flat = fx_isqrt((d[0] >> 8)*(d[0] >> 8) + (d[1] >> 8)*(d[1] >> 8));
  int len = fx_isqrt(flat * flat + (d[2] >> 8)*(d[2] >> 8)) << 8;
  if (len < CM(20) || flat < 16) return;
  flat <<= 8;
  int c = fx_div16(d[0], flat) << 14;
  int s = fx_div16(d[1], flat) << 14;
  int up = fx_div16(d[2], len) << 14;
  int along = fx_div16(flat, len) << 14;
  p.turned = 1;
  p.m[0][0] = MULH(c, along) << 2;
  p.m[0][1] = MULH(s, along) << 2;
  p.m[0][2] = up;
  p.m[1][0] = -s;
  p.m[1][1] = c;
  p.m[1][2] = 0;
  p.m[2][0] = -(MULH(c, up) << 2);
  p.m[2][1] = -(MULH(s, up) << 2);
  p.m[2][2] = along;
  for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) none[i][k] = 0;
  model_clip(-1);
  int mask = model_seen(lo, hi, CM(2)) & 1;             /* only in the player's own view */
  if (!mask) return;
  new_shape();
  new_group(&p);
  int thin = CM(3) / 2 - age * CM(3) / 16;
  int from = age > 2 ? len * (age - 2) / 6 : 0;  /* then it leaves the tool behind */
  new_part(from, -thin, -thin, len, thin, thin, SKIN_GLOW(w.me.last_fired ? 0x05B : 0x9B2));
  new_part(from, -2*thin, -2*thin, len, 2*thin, 2*thin, SKIN_GLOW(w.me.last_fired ? 0x024 : 0x341));
  model_place(&p, none);
  model_enter(0);
  for (int i = 0; i < nparts; i++) model_block(part[i].lo, part[i].hi, part[i].skin);
}

void things_draw(struct Frame* f, int tool){
  int at[3];
  int target[6][3];
  models_begin(f);
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    int d = t->def->dir;
    if (t->type == ENT_NONE || t->type == ENT_TRIGGER || t->type == ENT_GATE) continue;
    for (int a = 0; a < 3; a++) at[a] = t->pos[a];
    /* Machines on walls are lit like the space before them, others like the
     * space a little above the floor they stand on. */
    if (t->type == ENT_EMITTER || t->type == ENT_RECEIVER || t->type == ENT_BUS) at[d >> 1] += (d & 1) ? -32768 : 32768;
    else if (t->type != ENT_BOX) at[2] += 32768;
    model_probe(at, target);
    for (int s = 0; s < 6; s++) for (int c = 0; c < 3; c++){
      if (light_known[i]) thing_light[i][s][c] += (target[s][c]*16 - thing_light[i][s][c]) / 8;
      else thing_light[i][s][c] = target[s][c]*16;
      target[s][c] = thing_light[i][s][c] >> 4;
    }
    light_known[i] = 1;
    new_shape();
    if (t->type == ENT_BOX) draw_box(i, t, target);
    else if (t->type == ENT_DOOR) draw_door(t, target);
    else if (t->type == ENT_BUTTON) draw_button(t, target);
    else if (t->type == ENT_PEDESTAL) draw_pedestal(t, target);
    else if (t->type == ENT_EMITTER) draw_eyepiece(t, target, d, PIC_EMITTER | (t->on ? SKIN_SHINE : 0));
    else if (t->type == ENT_RECEIVER) draw_eyepiece(t, target, d, t->on ? PIC_RECEIVER_ON | SKIN_SHINE : PIC_RECEIVER);
    else if (t->type == ENT_BUS) draw_bus_source(t, target);
    else if (t->type == ENT_LIFT) draw_lift(t, target);
    else if (t->type == ENT_PAD) draw_pad(t, target);
    else if (t->type == ENT_TOOL) draw_pickup(t, target);
    else if (t->type == ENT_EXIT && !t->def->p[0]) draw_exit(t, target);
    else if (t->type == ENT_FLUSH) draw_field(t, target);
    else if (t->type == ENT_PROP) draw_crystal(i, t);
  }
  for (int i = 0; i < w.nbeams; i++) draw_beam(&w.beam[i], target);
  for (int k = 0; k < 2; k++) draw_cleft(k);
  if (tool){
    draw_player();
    draw_shot();
  }
  for (int i = 0; i < MAX_SPARKS; i++){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    /* Fades by halves. */
    int c = s->color;
    if (s->life * 3 < s->full) c = (c >> 2) & 0x333;
    else if (s->life * 3 < s->full * 2) c = (c >> 1) & 0x777;
    model_spark(s->pos, s->half, c);
  }
  models_end();
}
