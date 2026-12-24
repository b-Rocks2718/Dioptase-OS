/* Moves of painted creatures; see act.h. Main process. */
#include "plat.h"
#include "num.h"
#include "skin.h"
#include "act.h"

#define CHANGES 8
/* What the caller wants done to one part of the next creature. */
struct Change {
  int part;
  int other;                         /* drawn instead, or part itself */
  int more;                          /* turned by */
};
static struct Change changes[CHANGES];
static int change_count;
static int squash_wide = 256;
static int squash_tall = 256;

/* What act_draw and act_where work with: two poses and how far it is from one to
 * the other, 0..256. */
static struct Pinned* pose_a;
static struct Pinned* pose_b;
static int parts_a;
static int parts_b;
static int way;

/* A part as it is at this moment. */
static struct Pinned act_now;

int act_find(char* name){
  for (int which = 1; which >= 0; which--){
    struct Figures* f = skin_figures_of(which);
    if (!f) continue;
    struct Move* m = (struct Move*)((char*)f + f->move_list);
    for (int i = 0; i < f->moves; i++, m++){
      int k = 0;
      while (name[k] && name[k] == m->name[k]) k++;
      if (name[k] == m->name[k]) return which << 11 | i;
    }
  }
  return -1;
}

/* The move with a number as act_find gives it, or NULL. */
static struct Move* move_of(int n){
  struct Figures* f = n < 0 ? NULL : skin_figures_of(n >> 11);
  return f && (n & 2047) < f->moves ? (struct Move*)((char*)f + f->move_list) + (n & 2047) : NULL;
}

int act_length(int move){
  struct Move* m = move_of(move);
  return m ? m->ticks : 0;
}

int act_over(int move, int time){
  struct Move* m = move_of(move);
  return !m || (!m->loops && time >= m->ticks);
}

/* A share of the way, 0..256, as it is after EASE_ how: slower at one end, or beyond
 * the goal and back. */
static int eased(int t, int how){
  if (how == EASE_SMOOTH) return t * t * (768 - 2 * t) >> 16;
  if (how == EASE_IN) return t * t >> 8;
  if (how == EASE_OUT) return 256 - ((256 - t) * (256 - t) >> 8);
  /* 1 - (1 - t)^2 (1 - 5/2 t) */
  if (how == EASE_SNAP) return 256 - (((256 - t) * (256 - t) >> 8) * (256 - t * 5 / 2) >> 8);
  return how == EASE_HOLD ? 0 : t;
}

/* Find the two poses around a time. Returns 0 if there is no such move. */
static int find(int move, int time){
  struct Move* m = move_of(move);
  if (!m) return 0;
  struct Figures* f = skin_figures_of(move >> 11);
  struct Step* s = (struct Step*)((char*)f + m->list);
  struct Pose* poses = (struct Pose*)((char*)f + f->pose_list);
  int k = 0;
  if (time < 0) time = 0;
  if (m->loops) time %= num_max(m->ticks, 1);
  while (k < m->steps - 1 && time >= s[k].ticks){
    time -= s[k].ticks;
    k++;
  }
  /* A loop goes on from the last pose to the first one, another move stays. */
  int next = k + 1 < m->steps ? k + 1 : m->loops ? 0 : k;
  way = next == k || s[k].ticks <= 0 ? 0 : eased(num_min(time * 256 / s[k].ticks, 256), s[k].ease);
  struct Pose* a = poses + s[k].pose;
  struct Pose* b = poses + s[next].pose;
  pose_a = (struct Pinned*)((char*)f + a->list);
  pose_b = (struct Pinned*)((char*)f + b->list);
  parts_a = a->parts;
  parts_b = b->parts;
  return 1;
}

/* A value on its way from a to b, as far as `way` has come. */
static int between(int a, int b){ return a + ((b - a) * way >> 8); }

/* Part number i of what find has found, into act_now. Returns 0 if it is not to
 * be seen at this moment. */
static int part_now(int i){
  int late = way >= 128;
  struct Pinned* a = pose_a + i;
  struct Pinned* b = pose_b + i;
  if (i >= parts_a || i >= parts_b){
    if (i >= (late ? parts_b : parts_a)) return 0;
    if (late) a = b;
    else b = a;
  }
  act_now.part = late ? b->part : a->part;
  act_now.mirror = late ? b->mirror : a->mirror;
  act_now.x = between(a->x, b->x);
  act_now.y = between(a->y, b->y);
  act_now.angle = a->angle + (num_turn(a->angle, b->angle) * way >> 8);
  act_now.wide = between(a->wide, b->wide);
  act_now.tall = between(a->tall, b->tall);
  return 1;
}

/* Where act_now's joint comes to. */
static void place(int x, int y, int angle, int mirror, int size, int* px, int* py){
  int dx = act_now.x * size >> 4;
  int dy = act_now.y * size >> 4;
  if (squash_wide != 256) dx = dx * squash_wide >> 8;
  if (squash_tall != 256) dy = dy * squash_tall >> 8;
  if (mirror) dx = -dx;
  if (angle & (TURN - 1)){
    int c = num_cos(angle) >> 4;
    int s = num_sin(angle) >> 4;
    int tx = (dx * c - dy * s) >> 8;
    dy = (dx * s + dy * c) >> 8;
    dx = tx;
  }
  *px = x + dx;
  *py = y + dy;
}

void act_draw(int move, int time, int x, int y, int angle, int mirror, int size){
  if (!find(move, time)) skin_part(-1, x, y, 0, 0, 256, 256);
  else for (int i = 0; i < num_max(parts_a, parts_b); i++){
    int px;
    int py;
    if (!part_now(i)) continue;
    int part = act_now.part;
    int turned = act_now.angle;
    for (int k = 0; k < change_count; k++){
      if (changes[k].part != act_now.part) continue;
      part = changes[k].other;
      turned += changes[k].more;
    }
    if (part < 0) continue;
    place(x, y, angle, mirror, size, &px, &py);
    if (mirror) turned = -turned;
    skin_part(part, px, py, turned + angle, act_now.mirror ^ mirror, (act_now.wide * size >> 8) * squash_wide >> 8, (act_now.tall * size >> 8) * squash_tall >> 8);
  }
  change_count = 0;
  squash_wide = 256;
  squash_tall = 256;
}

/* The change asked for of a part; a new one that changes nothing if there was none. */
static struct Change* change(int part){
  for (int k = 0; k < change_count; k++) if (changes[k].part == part) return &changes[k];
  if (change_count >= CHANGES) return &changes[CHANGES - 1];
  struct Change* c = &changes[change_count++];
  c->part = part;
  c->other = part;
  c->more = 0;
  return c;
}

void act_turn(int part, int more){ change(part)->more = more; }
void act_swap(int part, int other){ change(part)->other = other; }

void act_squash(int wide, int tall){
  squash_wide = wide;
  squash_tall = tall;
}

static int nth;                      /* which of several appearances of a part act_where looks for */
void act_nth(int n){ nth = n; }

int act_where(int move, int time, int x, int y, int angle, int mirror, int size, int part, int* px, int* py, int* pa){
  int skip = nth;
  nth = 0;
  if (!find(move, time)) return 0;
  for (int i = 0; i < num_max(parts_a, parts_b); i++){
    if (!part_now(i) || act_now.part != part || skip-- > 0) continue;
    place(x, y, angle, mirror, size, px, py);
    *pa = (mirror ? -act_now.angle : act_now.angle) + angle;
    return 1;
  }
  return 0;
}
