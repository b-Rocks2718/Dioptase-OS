/* What might be sensible to do now; see seek.h. A plan is a few deeds in a row,
 * chosen at random among what the situation offers, with a liking for places
 * that nobody has seen often. Nothing here knows what a puzzle is about. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../body.h"
#include "../../parts.h"
#include "seek.h"

/* A tile of white stone. */
struct Face {
  int cell[3];                       /* the empty cell in front of it */
  int dir;                           /* the side of that cell it is on */
  int size;                          /* class of its ends */
};
static struct Face* face;
static int nfaces;

/* A tile in sight, with a point on it. */
struct Sight {
  struct Face* f;
  int at[3];
  int top;                           /* which way an end cut there points */
};
#define MAX_SIGHTS 40
static struct Sight sight[MAX_SIGHTS];
static int nsights;

static struct Deed* list;            /* the plan being written */
static int listed;

void plan_begin(void){
  struct LevelHeader* h = slots[0].h;
  face = malloc(h->nx * h->ny * h->nz * 6 * sizeof(struct Face) / 4 + 4096);
  int most = h->nx * h->ny * h->nz * 6 / 4;
  nfaces = 0;
  for (int z = 0; z < h->nz; z++) for (int y = 0; y < h->ny; y++) for (int x = 0; x < h->nx; x++){
    struct LevelBox* b = level_box(x, y, z);
    if (!b || b->cls != CELL_AIR) continue;
    for (int d = 0; d < 6 && nfaces < most; d++){
      struct LevelMat* m = level_wall(x, y, z, d);
      if (!m || !m->cut) continue;
      struct Face* f = &face[nfaces++];
      f->cell[0] = x;
      f->cell[1] = y;
      f->cell[2] = z;
      f->dir = d;
      f->size = m->cut - 8;
    }
  }
}

/* Append a deed to the plan, if it is not full. */
static void add(int what, int a, int* at){
  if (listed == MAX_PLAN) return;
  struct Deed* d = &list[listed++];
  d->what = what;
  d->a = a;
  for (int i = 0; i < 3; i++) d->at[i] = at ? at[i] : 0;
}

/* Copy a point. */
static void copy3(int* to, int* from){ for (int a = 0; a < 3; a++) to[a] = from[a]; }

/* Whether a shot from the player's eye towards a point ends there. */
static int in_sight(int* at, int dir){
  struct Player* p = &you[eyes];
  struct Trace t;
  int eye[3];
  int d[3];
  int u[3];
  you_eye(p, eye);
  for (int a = 0; a < 3; a++) d[a] = (at[a] - eye[a]) >> 7;
  if ((dir & 1) ? d[dir >> 1] >= 0 : d[dir >> 1] <= 0) return 0;
  int len = fx_isqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
  if (len < 8) return 0;
  for (int a = 0; a < 3; a++) u[a] = fx_div16(d[a], len) << 14;
  world_trace(eye, u, SHOT_RANGE, p->holding, SEEK_SHOT, &t);
  return t.hit == 1 && t.dir == dir && far_apart(t.pos, at) < 9000;
}

/* The way the top of an end would point that the player cuts at a point. */
static int top_there(int* at, int dir){
  struct Player* p = &you[eyes];
  int v[3];
  int d[3];
  if ((dir >> 1) != (p->up >> 1)) return p->up;
  for (int a = 0; a < 3; a++) d[a] = at[a] - p->pos[a];
  to_frame(p->up, d, v);
  int yaw = fx_atan2(v[1], v[0]);
  int q = ((yaw + 8192) & 65535) >> 14;
  return up_axes[p->up][q & 1] * 2 + (q >> 1);
}

/* A point on a tile: its middle, or anywhere. */
static void point_on(struct Face* f, int* at){
  int anywhere = any(2);
  for (int a = 0; a < 3; a++){
    if (a == f->dir >> 1) at[a] = (f->cell[a] + !(f->dir & 1)) << 16;
    else at[a] = (f->cell[a] << 16) + (anywhere ? 4096 + any(57344) : 32768);
  }
}

/* The tile that a point on a wall belongs to, or 0 if that is not white. */
static struct Face* face_at(int* at, int dir){
  static struct Face f;
  int a = dir >> 1;
  for (int k = 0; k < 3; k++) f.cell[k] = at[k] >> 16;
  f.cell[a] = ((at[a] + 32768) >> 16) - !(dir & 1);
  struct LevelMat* m = level_wall(f.cell[0], f.cell[1], f.cell[2], dir);
  if (!m || !m->cut) return 0;
  f.dir = dir;
  f.size = m->cut - 8;
  return &f;
}

/* The place in the list of a tile that face_at has found. */
static struct Face* listed_face(struct Face* f){
  static struct Face kept[8];
  static int next;
  next = (next + 1) & 7;
  kept[next] = *f;
  return &kept[next];
}

/* Where one of the beams, of any kind, meets a white wall: whoever wants to send
 * it elsewhere cuts there. Returns the tile or 0. */
static struct Face* beam_end(int* at){
  int n = 0;
  int call = -1;
  for (int i = 0; i < world->nthings; i++) if (world->thing[i].type == ENT_CALL && !world->thing[i].home && any(++n) == 0) call = i;
  if (call >= 0 && any(n + world->nbeams) < n){
    /* A call flies as straight as a beam. */
    struct Thing* c = &world->thing[call];
    struct Trace t;
    int v[3] = {0, 0, 0};
    int d = 0;
    for (int a = 1; a < 3; a++) if (fx_abs(c->vel[a]) > fx_abs(c->vel[d])) d = a;
    if (!c->vel[d]) return 0;
    v[d] = c->vel[d] > 0 ? UNIT30 : -UNIT30;
    world_trace(c->pos, v, SHOT_RANGE, call, SEEK_LIGHT, &t);
    if (t.hit != 1) return 0;
    copy3(at, t.pos);
    struct Face* f = face_at(at, t.dir);
    return f ? listed_face(f) : 0;
  }
  if (!world->nbeams) return 0;
  struct Beam* b = &world->beam[any(world->nbeams)];
  copy3(at, b->to);
  struct Face* f = face_at(at, b->dir);
  return f ? listed_face(f) : 0;
}

/* The white wall from which a beam would go straight to one of the machines: a
 * receiver, or for buses and still light anything else, from any side. */
static struct Face* facing_machine(int* at){
  struct Thing* found = 0;
  struct Trace t;
  int n = 0;
  int dir = 0;
  int v[3] = {0, 0, 0};
  for (int i = 0; i < world->nthings; i++){
    struct Thing* o = &world->thing[i];
    int k = o->type;
    if (k != ENT_RECEIVER && k != ENT_PLATE && k != ENT_BOX && k != ENT_DOOR && k != ENT_LIFT && k != ENT_PEDESTAL && k != ENT_PAD && !(k == ENT_TRIGGER && o->def->p[1])) continue;
    int weight = k == ENT_RECEIVER || k == ENT_TRIGGER ? 6 : 1;
    n += weight;
    if (any(n) < weight) found = o;
  }
  if (!found) return 0;
  dir = found->type == ENT_RECEIVER ? found->def->dir : any(6);
  v[dir >> 1] = (dir & 1) ? -UNIT30 : UNIT30;
  for (int a = 0; a < 3; a++) at[a] = (found->lo[a] + found->hi[a]) / 2;
  if (found->type == ENT_RECEIVER) copy3(at, found->pos);
  step_along(at, dir, 2000);
  world_trace(at, v, SHOT_RANGE, found - world->thing, SEEK_LIGHT, &t);
  if (t.hit != 1) return 0;
  copy3(at, t.pos);
  struct Face* f = face_at(at, t.dir);
  return f ? listed_face(f) : 0;
}

/* Look round for white stone: anywhere, and now and then where it matters. */
static void look_round(int tries){
  nsights = 0;
  for (int i = 0; i < tries && nfaces && nsights < MAX_SIGHTS; i++){
    struct Sight* s = &sight[nsights];
    int k = any(16);
    if (k == 0) s->f = beam_end(s->at);
    else if (k == 1) s->f = facing_machine(s->at);
    else {
      s->f = &face[any(nfaces)];
      point_on(s->f, s->at);
    }
    if (!s->f) continue;
    if (!in_sight(s->at, s->f->dir)) continue;
    s->top = top_there(s->at, s->f->dir);
    nsights++;
  }
}

/* What up becomes for somebody on the way through an end into dir with its top
 * at `top`, and out of another one. */
static int turned(int up, int dir, int top, int dir2, int top2){
  if ((up >> 1) == (dir >> 1)) return up == dir ? dir2 ^ 1 : dir2;
  if ((up >> 1) == (top >> 1)) return up == top ? top2 : top2 ^ 1;
  return up == dir_cross(dir, top) ? dir_cross(dir2, top2) ^ 1 : dir_cross(dir2, top2);
}

/* Where somebody comes to stand who leaves an end: a place, -1 if unknown, -2
 * for a pit. *up and *size are what they were before, and become what they are
 * then. */
static int comes_out(int dir, int top, int class_in, int* at, int dir2, int top2, int class_out, int* up, int* size){
  int p[3];
  *size += class_out - class_in;
  if (*size < SIZE_MIN || *size > SIZE_MAX) return -1;
  copy3(p, at);
  *up = turned(*up, dir, top, dir2, top2);
  step_along(p, dir2 ^ 1, sized(33000, fx_max(*size, 0)));
  *up = world_plumb(p, *up);
  int place = map_place(p, *up, *size);
  return place < 0 ? -1 : map_falls(place, *up, *size);
}

/* How interesting a place is: less the more often it has been seen. */
static int novelty(int place, int up, int size){
  if (place < 0) return 0;
  int n = seen_at(place, up, size, any(2));
  return 100000 / (n + 1) + any(30);
}

/* Where to stand to enter a tile: 1 if the player can get there. */
static int can_enter(struct Sight* s){
  struct Player* p = &you[eyes];
  int at[3];
  if (p->size > s->f->size) return 0;
  copy3(at, s->at);
  step_along(at, s->f->dir ^ 1, sized(33000, fx_max(p->size, 0)));
  int place = map_place(at, p->up, p->size);
  if (place < 0) return 0;
  if (s->f->dir == p->up) return 0;
  if (s->f->dir == (p->up ^ 1)) return map_reaches(place);
  for (int k = 0; k < 2 && place >= 0; k++, place = map_step(place, p->up ^ 1)) if (map_reaches(place)) return 1;
  return 0;
}

/* Which ends the player may cut now. */
static int may_cut(int k){ return (tools & (1 << k)) && !(cleft[k].open && cleft[k].fixed); }

/* Whether an end has room at a tile in sight. */
static int fits_there(int k, struct Sight* s){ return cleft_fits(k, s->at, s->f->dir, s->top); }

/* Whether end k is one that can be walked into from here. */
static int end_near(int k){
  struct Sight s;
  struct Face f;
  struct Cleft* c = &cleft[k];
  if (c->one_way || c->slot != 0 || !c->open) return 0;
  if (cleft_leads(k) && !cleft_lets(k, you[eyes].size)) return 0;
  copy3(s.at, c->pos);
  if ((c->dir >> 1) != (you[eyes].up >> 1)) step_along(s.at, you[eyes].up, -((c->up >> 1) == (you[eyes].up >> 1) ? c->half_h : c->half_w) + 2000);
  f.dir = c->dir;
  f.size = c->size;
  s.f = &f;
  s.top = c->up;
  return can_enter(&s);
}

/* Something near that one might want to land on or in: a box, a machine, an end in
 * the floor. */
static int landing(int* at){
  struct Player* p = &you[eyes];
  int far = sized(7 * ONE_M, fx_max(p->size, 0));
  int n = 0;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    int k = t->type;
    if ((k != ENT_BOX && k != ENT_LIFT && k != ENT_PLATE && k != ENT_PAD) || i == p->holding || t->home || far_apart(t->pos, p->pos) > far) continue;
    int weight = k == ENT_BOX ? 3 : 1;
    n += weight;
    if (any(n) < weight) copy3(at, t->pos);
  }
  for (int k = 0; k < nends; k++){
    if (cleft[k].dir != (p->up ^ 1) || !cleft_leads(k) || cleft[k].one_way || far_apart(cleft[k].pos, p->pos) > far) continue;
    if (any(++n) == 0) copy3(at, cleft[k].pos);
  }
  return n > 0;
}

/* Wait for the landing on the far side, or not. */
static void add_flight(void){
  int k = any(8);
  int at[3];
  if (k < 5) add(DEED_LAND, 240, 0);
  else if (k == 5 && landing(at)) add(DEED_STEER, 240, at);
  else if (k < 7 && nsights) add(DEED_STEER, 240, sight[any(nsights)].at);
  else add(DEED_WAIT, 5 + any(40), 0);
}

/* Cut two ends, or one more where there is one, and go through: into one of
 * those that can be reached and out of the most interesting one. */
static int plan_travel(void){
  int up = you[eyes].up;
  int in = -1;
  int k = any(2);                    /* the end to go in at */
  int old = 0;                       /* it is there already */
  look_round(120);
  for (int i = 0; i < 2 && !old; i++) if (end_near(i ^ k) && (any(3) == 0 || !may_cut(i ^ k)) && may_cut(1 ^ i ^ k)){
    k ^= i;
    old = 1;
  }
  if (!old && !may_cut(k)) k ^= 1;
  if (!old){
    if (!may_cut(k)) return 0;
    for (int i = 0; i < 12 && nsights && in < 0; i++){
      int j = any(nsights);
      if (can_enter(&sight[j]) && fits_there(k, &sight[j])) in = j;
    }
    if (in < 0) return 0;
  }
  int dir = old ? cleft[k].dir : sight[in].f->dir;
  int top = old ? cleft[k].up : sight[in].top;
  int class_in = old ? cleft[k].size : sight[in].f->size;
  int out = 1 - k;
  if (may_cut(out)){
    int best = -1;
    int bestv = -1;
    for (int i = 0; i < nsights; i++){
      struct Sight* s = &sight[i];
      int u = up;
      int size = you[eyes].size;
      if (i == in || (in >= 0 && s->f->dir == dir && far_apart(s->at, sight[in].at) < sized(60000, class_in))) continue;
      int place = comes_out(dir, top, class_in, s->at, s->f->dir, s->top, s->f->size, &u, &size);
      if (size < SIZE_MIN || size > SIZE_MAX) continue;
      int v = novelty(place, u, size) + any(500);
      if (v > bestv && fits_there(out, s)){ bestv = v; best = i; }
    }
    if (best < 0) return 0;
    add(DEED_CUT, out, sight[best].at);
  } else if (!cleft[out].open) return 0;
  if (!old) add(DEED_CUT, k, sight[in].at);
  add(DEED_ENTER, k, 0);
  add_flight();
  return 1;
}

/* Step off an edge into an end in the floor below. */
static int plan_plunge(void){
  struct Player* p = &you[eyes];
  struct Drop* best = 0;
  int up = p->up;
  int bestv = -1;
  int best_end = -1;
  if (!map_ndrops) return 0;
  for (int i = 0; i < 24; i++){
    struct Drop* d = &map_drops[any(map_ndrops)];
    int at[3];
    int end = -1;
    int v = d->high * 100 + any(400);
    map_middle(d->to, up, p->size, at);
    for (int k = 0; k < nends; k++) if (cleft[k].dir == (up ^ 1) && cleft_leads(k) && far_apart(at, cleft[k].pos) < sized(80000, cleft[k].size)) end = k;
    if (end >= 0) v += 1000;
    else {
      /* An end has to fit there. */
      int cell[3];
      for (int a = 0; a < 3; a++) cell[a] = at[a] >> 16;
      if (up & 1) cell[up >> 1]--;
      struct LevelMat* m = level_wall(cell[0], cell[1], cell[2], up ^ 1);
      if (!m || !m->cut || m->cut - 8 < p->size || d->high < 2) continue;
      if (!may_cut(0) && !may_cut(1)) continue;
    }
    if (v > bestv){ bestv = v; best = d; best_end = end; }
  }
  if (!best) return 0;
  int from[3];
  int to[3];
  map_middle(best->from, up, p->size, from);
  map_middle(best->to, up, p->size, to);
  if (best_end >= 0){
    add(DEED_WALK, 0, from);
    add(DEED_PUSH, 60, cleft[best_end].pos);
    add_flight();
    return 1;
  }
  int k = any(2);
  if (!may_cut(k)) k ^= 1;
  look_round(60);
  if (may_cut(1 - k) && (any(4) || !cleft[1-k].open)){
    int far = -1;
    for (int i = 0; i < 6 && nsights && far < 0; i++){
      int j = any(nsights);
      if (fits_there(1 - k, &sight[j])) far = j;
    }
    if (far < 0) return 0;
    add(DEED_CUT, 1 - k, sight[far].at);
  } else if (!cleft[1-k].open) return 0;
  /* From the edge one sees the floor. */
  int lip[3];
  for (int a = 0; a < 3; a++) lip[a] = from[a];
  for (int a = 0; a < 3; a++) if (a != up >> 1) lip[a] += fx_clamp(to[a] - from[a], -sized(26000, p->size), sized(26000, p->size));
  add(DEED_WALK, 0, from);
  add(DEED_PUSH, 30, lip);
  add(DEED_CUT, k, to);
  add(DEED_PUSH, 60, to);
  add_flight();
  return 1;
}

/* The reached place nearest to a point that is between `near` and `far` from
 * it (Q16, for size 0), or with `loose` one of them. */
static int place_by(int* at, int near, int far, int loose){
  struct Player* p = &you[eyes];
  int best = -1;
  int bestd = 1 << 30;
  int n = 0;
  for (int i = 0; i < map_count; i++){
    int m[3];
    int d[3];
    int v[3];
    map_middle(map_reached[i], p->up, p->size, m);
    for (int a = 0; a < 3; a++) d[a] = sized(at[a] - m[a], -p->size);
    to_frame(p->up, d, v);
    int flat = fx_max(fx_abs(v[0]), fx_abs(v[1]));
    if (flat < near || flat > far || v[2] < -ONE_M || v[2] > 5 * ONE_M / 2) continue;
    if (loose){
      if (any(++n) == 0) best = map_reached[i];
    } else if (flat < bestd){
      bestd = flat;
      best = map_reached[i];
    }
  }
  return best;
}

/* Walk to a place unless the player is there. */
static void add_walk(int place){
  struct Player* p = &you[eyes];
  int at[3];
  if (place < 0 || place == map_place(p->pos, p->up, p->size)) return;
  map_middle(place, p->up, p->size, at);
  add(DEED_WALK, 0, at);
}

/* Go where something at a point is within reach, at least `near` and at most `far`
 * away (Q16, for size 0). Returns whether there is such a place. For small people
 * the places of the map are too far apart: they go to the nearest and from there
 * straight on. */
static int add_approach(int* at, int near, int far, int loose){
  struct Player* p = &you[eyes];
  int place = place_by(at, near, far, loose);
  if (place >= 0){
    add_walk(place);
    return 1;
  }
  if (p->size >= 0) return 0;
  place = place_by(at, 0, 5 * ONE_M, 0);
  if (place < 0) return 0;
  add_walk(place);
  int to[3];
  int d[3];
  int v[3];
  map_middle(place, p->up, p->size, to);
  for (int a = 0; a < 3; a++) d[a] = to[a] - at[a];
  to_frame(p->up, d, v);
  /* From the side they come from, or from any if they are there already. */
  int angle = fx_abs(v[0]) + fx_abs(v[1]) < 4000 || any(3) == 0 ? any(65536) : fx_atan2(v[1], v[0]);
  int away = sized(near + (far - near) / 2, p->size);
  v[0] = fx_mul30(fx_cos(angle), away);
  v[1] = fx_mul30(fx_sin(angle), away);
  from_frame(p->up, v, d);
  for (int a = 0; a < 3; a++) if (a != p->up >> 1) to[a] = at[a] + d[a];
  add(DEED_PUSH, 100, to);
  return 1;
}

/* Take a box, or press a button, straight or through an end. */
static int plan_hand(int type){
  struct Player* p = &you[eyes];
  int i = -1;
  int n = 0;
  for (int k = 0; k < world->nthings; k++){
    struct Thing* t = &world->thing[k];
    if (t->type != type || (!t->solid && type != ENT_KEEP && type != ENT_TOOL) || k == p->holding || t->size > p->size) continue;
    if (any(++n) == 0) i = k;
  }
  if (i < 0) return 0;
  struct Thing* t = &world->thing[i];
  int at[3];
  for (int a = 0; a < 3; a++) at[a] = (t->lo[a] + t->hi[a]) / 2;
  int what = type == ENT_BOX ? DEED_TAKE : DEED_PRESS;
  if (type == ENT_BOX) for (int k = 0; k < nends; k++){
    /* As it seems to be behind an end. */
    int seen[3];
    if (!cleft_leads(k) || cleft[k].one_way || cleft[k].slot != 0 || any(2)) continue;
    warp_point(&cleft[cleft[k].mate].warp, at, seen);
    int behind = (cleft[k].dir & 1) ? cleft[k].pos[cleft[k].dir >> 1] - seen[cleft[k].dir >> 1] : seen[cleft[k].dir >> 1] - cleft[k].pos[cleft[k].dir >> 1];
    if (behind < 0 || behind > sized(2 * ONE_M, p->size)) continue;
    if (!add_approach(seen, 0, 3 * ONE_M / 2, 0)) continue;
    add(what, i, seen);
    return 1;
  }
  if (!add_approach(at, 40000, 100000, any(2))) return 0;
  add(what, i, 0);
  return 1;
}

/* A point on one of the beams of a kind: that part of it where somebody can get. */
static int point_on_beam(int kind, int* at){
  int n = 0;
  struct Beam* b = 0;
  for (int i = 0; i < world->nbeams; i++) if (world->beam[i].kind == kind && any(++n) == 0) b = &world->beam[i];
  if (!b) return 0;
  int a = b->dir >> 1;
  int len = b->to[a] - b->from[a];
  copy3(at, b->from);
  at[a] += (len >> 8) * any(257);
  return 1;
}

/* Put what one carries somewhere, or throw it. */
static int plan_put(void){
  struct Player* p = &you[eyes];
  int at[3];
  int n = 0;
  int found = 0;
  int kind = any(10);
  if (world->thing[p->holding].def->p[0] && any(2)) kind = 5;    /* glass wants to turn a beam */
  if (kind < 5) for (int i = 0; i < world->nthings; i++){
    /* On a plate, a pad, another box, a lift; or before a receiver. */
    struct Thing* t = &world->thing[i];
    if (i == p->holding) continue;
    if (t->type != ENT_PLATE && t->type != ENT_PAD && t->type != ENT_LIFT && !(t->type == ENT_BOX && t->solid && any(3) == 0)) continue;
    if (t->type == ENT_PLATE && any(2)) n++;
    if (any(++n) == 0){
      copy3(at, t->pos);
      step_along(at, t->up, sized(20000, t->size));
      found = 1;
    }
  } else if (kind == 5) found = point_on_beam(ENT_EMITTER, at) || point_on_beam(ENT_STILL, at) || point_on_beam(ENT_BUS, at);
  else if (kind == 6) for (int k = 0; k < nends; k++) if (cleft_leads(k) && !cleft[k].one_way && any(++n) == 0){
    /* Into an end, by arm's length. */
    copy3(at, cleft[k].pos);
    found = 1;
  }
  if (kind == 7 && map_ndrops){
    /* Down from an edge. */
    struct Drop* d = &map_drops[any(map_ndrops)];
    int from[3];
    map_middle(d->from, p->up, p->size, from);
    map_middle(d->to, p->up, p->size, at);
    add(DEED_WALK, 0, from);
    if (any(2)) add(DEED_PUT, 4, at);
    else add(DEED_THROW, any(12), at);
    if (any(2)) add(DEED_WAIT, 60, 0);
    return 1;
  }
  if (kind >= 5 && !found){
    if (!map_count) return 0;
    map_middle(map_reached[any(map_count)], p->up, p->size, at);
    step_along(at, p->up, sized(26000, p->size));
    found = 1;
  }
  if (!found) return 0;
  if (!(kind == 6 ? add_approach(at, 0, 60000, 0) : add_approach(at, 50000, 110000, 1))) return 0;
  if (any(8)) add(DEED_PUT, any(8), at);
  else add(DEED_THROW, 5 + any(20), at);
  if (any(3)) add(DEED_WAIT, 25 + any(40), 0);
  return 1;
}

/* Go where one of the machines is. */
static int plan_visit(void){
  int n = 0;
  int at[3];
  int wait = 0;
  int into = 0;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    int k = t->type;
    if (k != ENT_PLATE && k != ENT_LIFT && k != ENT_PAD && k != ENT_JOIN && k != ENT_TOOL && k != ENT_TRIGGER && k != ENT_BOX && k != ENT_GATE && k != ENT_DOOR) continue;
    if (any(++n)) continue;
    copy3(at, t->pos);
    wait = k == ENT_LIFT;
    into = k == ENT_PAD || k == ENT_GATE || k == ENT_BOX;
  }
  if (!n) return 0;
  int place = place_by(at, 0, 60000, 0);
  if (place < 0) return 0;
  add_walk(place);
  add(into && any(3) == 0 ? DEED_LEAP : DEED_PUSH, into ? 0 : 60, at);
  if (wait) add(DEED_WAIT, 60 + any(200), 0);
  else if (into) add_flight();
  return 1;
}

/* Walk to the end of the region, if there is a way. */
static int plan_finish(void){
  struct Player* p = &you[eyes];
  for (int i = -1; i < world->nthings; i++){
    int at[3];
    if (i < 0){
      if (!goal_near) continue;
      copy3(at, goal_at);
    } else {
      struct Thing* t = &world->thing[i];
      if (goal_near || t->type != ENT_DONE || t->def->p[0]) continue;
      for (int a = 0; a < 3; a++) at[a] = (t->lo[a] + t->hi[a]) / 2;
      int u = p->up >> 1;
      at[u] = (p->up & 1) ? t->hi[u] - 100 : t->lo[u] + 100;
    }
    int place = map_place(at, p->up, p->size);
    if (!map_reaches(place)) place = place_by(at, 0, ONE_M, 0);
    if (place < 0) continue;
    add_walk(place);
    add(DEED_PUSH, 90, at);
    return 1;
  }
  return 0;
}

/* Walk to a place that has not been seen often. */
static int plan_wander(void){
  struct Player* p = &you[eyes];
  int best = -1;
  int bestv = -1;
  if (map_count < 2) return 0;
  for (int i = 0; i < 8; i++){
    int c = map_reached[1 + any(map_count - 1)];
    int v = novelty(c, p->up, p->size);
    if (v > bestv){ bestv = v; best = c; }
  }
  add_walk(best);
  return listed;
}

/* Jump towards somewhere, or run off an edge. */
static int plan_leap(void){
  struct Player* p = &you[eyes];
  int at[3];
  int v[3];
  int d[3];
  if (map_ndrops && any(2)){
    struct Drop* s = &map_drops[any(map_ndrops)];
    if (s->deadly && any(3)) return 0;
    int from[3];
    int to[3];
    map_middle(s->from, p->up, p->size, from);
    map_middle(s->to, p->up, p->size, to);
    add(DEED_WALK, 0, from);
    for (int a = 0; a < 3; a++) at[a] = a == p->up >> 1 ? to[a] : from[a] + (to[a] - from[a]) * (1 + any(4));
    if (any(2)) add(DEED_LEAP, any(2) ? -1 : any(12), at);
    else add(DEED_PUSH, 90, at);
    add(DEED_STEER, 200, at);
    return 1;
  }
  int far = sized(ONE_M, p->size);
  v[0] = (any(9) - 4) * far;
  v[1] = (any(9) - 4) * far;
  v[2] = 0;
  from_frame(p->up, v, d);
  for (int a = 0; a < 3; a++) at[a] = p->pos[a] + d[a];
  add(DEED_LEAP, any(2) ? any(12) : -1, at);
  return 1;
}

/* Jump onto something, or into an end in the floor, from the nearest place. */
static int plan_hop(void){
  struct Player* p = &you[eyes];
  int at[3];
  int best = -1;
  int bestd = 1 << 30;
  if (!landing(at)) return 0;
  for (int i = 0; i < map_count; i++){
    int m[3];
    int d[3];
    int v[3];
    map_middle(map_reached[i], p->up, p->size, m);
    for (int a = 0; a < 3; a++) d[a] = sized(at[a] - m[a], -p->size);
    to_frame(p->up, d, v);
    int flat = fx_max(fx_abs(v[0]), fx_abs(v[1]));
    if (flat < 40000 || flat > 5 * ONE_M || v[2] > ONE_M) continue;
    flat += any(ONE_M);
    if (flat < bestd){ bestd = flat; best = map_reached[i]; }
  }
  if (best < 0) return 0;
  add_walk(best);
  add(DEED_LEAP, any(3) ? -1 : any(20), at);
  if (any(3) == 0) add(DEED_WAIT, 10 + any(50), 0);
  return 1;
}

/* Cut an end somewhere. */
static int plan_cut(void){
  int k = any(2);
  if (!may_cut(k)) k ^= 1;
  if (!may_cut(k)) return 0;
  look_round(16);
  for (int i = 0; i < nsights; i++){
    if (!fits_there(k, &sight[i])) continue;
    add(DEED_CUT, k, sight[i].at);
    return 1;
  }
  return 0;
}

/* Send a beam elsewhere: an end where it meets a wall, and one that faces a
 * machine, or any. */
static int plan_beam(void){
  struct Sight s[2];
  int k = any(2);
  if (!may_cut(k)) return 0;
  s[0].f = beam_end(s[0].at);
  for (int i = 0; i < 6 && (!s[0].f || !in_sight(s[0].at, s[0].f->dir)); i++) s[0].f = beam_end(s[0].at);
  if (!s[0].f || !in_sight(s[0].at, s[0].f->dir)) return 0;
  s[0].top = top_there(s[0].at, s[0].f->dir);
  if (!fits_there(k, &s[0])) return 0;
  if (may_cut(1 - k)) for (int i = 0; i < 12; i++){
    s[1].f = facing_machine(s[1].at);
    if (!s[1].f || !in_sight(s[1].at, s[1].f->dir)) continue;
    s[1].top = top_there(s[1].at, s[1].f->dir);
    if (!fits_there(1 - k, &s[1])) continue;
    add(DEED_CUT, 1 - k, s[1].at);
    break;
  }
  add(DEED_CUT, k, s[0].at);
  add(DEED_WAIT, 20 + any(60), 0);
  return 1;
}

/* Go through an end that is there. */
static int plan_enter(void){
  int k = -1;
  int n = 0;
  for (int i = 0; i < nends; i++) if (cleft_leads(i) && end_near(i) && any(++n) == 0) k = i;
  if (k < 0) return 0;
  add(DEED_ENTER, k, 0);
  add_flight();
  return 1;
}

/* Step into still light, and out of it again some time. */
static int plan_still(void){
  int at[3];
  if (!point_on_beam(ENT_STILL, at)) return 0;
  int place = place_by(at, 0, 80000, 1);
  if (place < 0) return 0;
  add_walk(place);
  add(any(2) ? DEED_PUSH : DEED_LEAP, any(2) ? 60 : 0, at);
  return 1;
}

/* Let the machines work. */
static int plan_wait(void){
  if (any(3)) add(DEED_UNTIL, 60 + any(600), 0);
  else add(DEED_WAIT, 10 + any(200), 0);
  return 1;
}

/* While in the air. */
static int plan_flight(void){
  int k = any(10);
  if (k < 3 && plan_cut()){
    if (any(2)) plan_cut();
    add_flight();
    return 1;
  }
  if (k < 8){
    add(DEED_LAND, 240, 0);
    return 1;
  }
  int at[3];
  if (any(2) && landing(at)){
    add(DEED_STEER, 240, at);
    return 1;
  }
  look_round(8);
  if (!nsights) return 0;
  add(DEED_STEER, 240, sight[any(nsights)].at);
  return 1;
}

/* While held by still light. */
static int plan_held(void){
  int k = any(10);
  if (k < 4) return plan_cut();
  if (k < 6){
    add(DEED_WAIT, 10 + any(150), 0);
    return 1;
  }
  add(DEED_TEAR, 0, 0);
  add_flight();
  return 1;
}

/* How often each kind of plan is tried. */
static struct { int weight; int (*make)(void); } kinds[] = {
  {16, plan_travel}, {9, plan_plunge}, {9, plan_wander}, {4, plan_visit}, {5, plan_enter}, {4, plan_leap}, {5, plan_hop},
  {4, plan_cut}, {3, plan_wait}, {3, plan_still}, {5, plan_beam}};
#define KINDS ((int)(sizeof(kinds) / sizeof(kinds[0])))

/* Without weight. */
static int plan_float(void){
  struct Player* p = &you[eyes];
  int k = any(10);
  if (k < 3 && plan_cut()) return 1;
  if (k == 3){
    add(DEED_WAIT, 10 + any(60), 0);
    return 1;
  }
  if (k < 7 && world->nthings){
    struct Thing* t = &world->thing[any(world->nthings)];
    if (t->type != ENT_LOGIC && t->type != ENT_PROP && t->type != ENT_NONE){
      add(DEED_FLOAT, 60 + any(500), t->pos);
      return 1;
    }
  }
  if (k == 7) for (int i = 0; i < 6; i++){
    int e = any(nends);
    if (!cleft_leads(e) || cleft[e].one_way) continue;
    add(DEED_FLOAT, 60 + any(500), cleft[e].pos);
    return 1;
  }
  int at[3];
  for (int a = 0; a < 3; a++) at[a] = p->pos[a] + (any(17) - 8) * ONE_M;
  add(DEED_FLOAT, 60 + any(500), at);
  return 1;
}

int plan(struct Deed* out){
  struct Player* p = &you[eyes];
  list = out;
  listed = 0;
  if (p->bench || any(40) == 0){
    add(DEED_NOISE, any(1 << 20), 0);
    return listed;
  }
  if (nyou == 2 && any(12) == 0){
    add(DEED_SWAP, 0, 0);
    return listed;
  }
  map_look();
  if (p->held){
    if (any(3) == 0 && plan_hand(ENT_BOX)) return listed;
    return plan_held() ? listed : 0;
  }
  if (FLOATING && (p->adrift || any(2))) return plan_float() ? listed : 0;
  if (!p->grounded) return plan_flight() ? listed : 0;
  if (any(3) == 0 && plan_finish()) return listed;
  int hands = any(100);
  if (p->holding >= 0){ if (hands < 25 && plan_put()) return listed; }
  else if (hands < 18 && plan_hand(ENT_BOX)) return listed;
  if (any(10) == 0 && plan_hand(ENT_PEDESTAL)) return listed;
  if (any(40) == 0 && plan_hand(any(2) ? ENT_KEEP : ENT_TOOL)) return listed;
  for (int tries = 0; tries < 6; tries++){
    int sum = 0;
    for (int i = 0; i < KINDS; i++) sum += kinds[i].weight;
    int k = 0;
    for (int r = any(sum) - kinds[0].weight; r >= 0; r -= kinds[k].weight) k++;
    listed = 0;
    if (kinds[k].make() && listed) return listed;
  }
  listed = 0;
  add(DEED_WAIT, 30, 0);
  return listed;
}
