/* seek: play a region without help, and find ways to its end, above all those
 * that its builder did not mean.
 *
 *   seek LEVEL [-t SECONDS] [-j PROCESSES] [-s SEED] [-o DIR] [-m MARKS]
 *        [-d] [-g X,Y,Z,R] [-e EVENT] [-M MEGABYTES] [-q] [-v]
 *
 * -t  how long to look (60); what follows, telling of it, takes a little more
 * -j  how many processes look, 1 to 4 (2); with -j 1 -n N it does the same again
 * -n  end after so many plays of each process instead
 * -s  the seed of all that is left to chance (1)
 * -o  write the ways it reports to DIR: NAME_1.dem ... and pictures of their moments
 * -m  the marks of a proper solution, such as 10,11,12: story events (ev=N on any
 *     thing) that lie on its way. By default those of 10 to 39 that the recorded
 *     solution raises, if there is one next to the level (NAME.dem), or if there
 *     are none all that it raises. A way without some
 *     of them is a shortcut; without -m also one that does not use something
 *     that the recorded solution uses (a box, a button, a box on a plate, a
 *     receiver, a pad). -m 0: there are no marks.
 * -d  start from every point of the recorded solution, too. That finds ways to
 *     leave it, also where nothing else gets that far; then "solved" means less.
 * -g  the end is within R metres of a point, instead of ENT_DONE. A region
 *     without ENT_DONE ends at its gates.
 * -M  memory for what it remembers (900)
 * -q  only the ways, not what else it noticed
 * -v  also the steps of each way as seek itself knows them
 * -e  the end is where story event N is raised, instead of ENT_DONE
 * -p FILE.dem  play and tell a recording instead
 * -test N      check N times that a kept situation goes on as the first time
 *
 * Exit status: 0 solved, and every way found has all marks; 2 there are
 * shortcuts; 1 never solved; 3 something else went wrong.
 *
 * How it works: it keeps an archive of situations, one for each "cell", a coarse
 * description: where everybody is to a metre, which way is up for them, their
 * size, what they hold, where the boxes are, which signals are on, where the
 * two ends are. Again and again it chooses one of them, the rarer the rather,
 * returns to it, makes a plan (seek_plan.c), carries it out and keeps whatever
 * cells come up on the way that are new, or that were reached faster than
 * before. Each remembers the situation it came from and what was done, so that
 * all of it can be played from the beginning.
 *
 * Several processes share the archive. Whatever is added to it is added under
 * one lock, which orders all accesses (the compiler's __sync functions, full
 * barriers; this program never runs on the guest). The counters by which a
 * situation is chosen are changed without it: a lost count does not matter. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../body.h"
#include "../../parts.h"
#include "../../render.h"
#include "../../surf.h"
#include "../restless.h"
#include "stage.h"
#include "seek.h"

/* A situation in the archive. */
struct Moment {
  int parent;                        /* -1: the beginning of the region */
  struct Step step;                  /* what led here from there */
  int state;                         /* where it is kept, words into `room`, or -1: only a step on the way */
  int cost;                          /* ticks since the beginning, and the burden of all deeds */
  int burden;                        /* that part of it */
  int kind;                          /* number in kinds */
  int spot;                          /* number in spots */
  int stale;                         /* the same cell was reached faster */
  int chosen;
  unsigned features[4];              /* numbers of counters, see score() */
};

/* Situations that are alike but for where the player stands. */
#define SAMPLE 48
struct Kind {
  unsigned hash;
  int chosen;
  int count;
  int sample[SAMPLE];                /* some of its nodes, by chance */
};

/* A situation without what can be done again anywhere (the ends) and what cannot
 * be undone (the events), for finding out from where the end can be reached. */
#define SPOT_BOXES 4
struct Spot {
  int where;                         /* cell of the first player, 10 bits each */
  int body;                          /* up | size + 2 << 4 | holding + 1 << 8 | nyou << 16 | standing << 20 */
  int box[SPOT_BOXES];               /* cells of the boxes; -1 none, -2 in the hands, -3 gone, -4 on the move */
  unsigned signals;                  /* hash */
  int tries;                         /* plans carried out from here */
  int deaths;                        /* so many of them ended with one */
  int node;                          /* an example */
};

/* A way to the end. */
struct Way {
  int node;                          /* the last situation before it, */
  struct Step step;                  /* and what was done there */
  int cost;
  unsigned marks[4];                 /* events raised on the way */
  unsigned used[4];                  /* the diary at its end */
  unsigned hash;                     /* what tells it from others */
};

/* Something that must not be. */
struct Trouble {
  char* what;
  int node;
  struct Step step;
  int at[3];
};

#define CELL_BITS 22
#define CELL_SLOTS (1 << CELL_BITS)
#define EDGE_SLOTS (1 << 22)
#define KIND_SLOTS 65536
#define COUNTERS (1 << 20)
#define MAX_SPOTS (1 << 19)
#define SPOT_SLOTS (1 << 20)
#define MAX_WAYS 512
#define MAX_TROUBLES 24
#define GLANCE 6                     /* ticks between two looks at where one has got to */

/* All that the processes have in common, apart from the nodes and their rooms.
 * Everything in it is written under the lock but for the counters. */
struct Shared {
  int lock;
  int nnodes;
  int max_nodes;
  int used;                          /* words of room */
  int room_words;
  int full;
  int plan_done;                     /* percent of the time that has passed */
  int nkinds;
  int nspots;
  int nedges;
  int nways;
  int found;                         /* ways, those not kept included */
  float first_way;                   /* seconds from the start to the first of them */
  double start;
  int ntroubles;
  int ticks;                         /* in thousands */
  int plays;
  unsigned cell_key[CELL_SLOTS];     /* 0 free */
  int cell_node[CELL_SLOTS];
  unsigned spot_key[SPOT_SLOTS];
  int spot_of[SPOT_SLOTS];
  unsigned edge_key[EDGE_SLOTS];     /* two numbers of spots mixed; the pair itself is in edge */
  int edge[EDGE_SLOTS][2];
  int hope_known;                    /* so many of the first spots were looked at by find_hope */
  char hope[MAX_SPOTS];
  int tried[COUNTERS];
  int seen[COUNTERS];
  struct Kind kind[KIND_SLOTS];
  struct Spot spot[MAX_SPOTS];
  struct Way way[MAX_WAYS];
  struct Trouble trouble[MAX_TROUBLES];
};
static struct Shared* all;
static struct Moment* node;
static int* room;

static char* level_path;
static char name[128];               /* of the level, without folder and ending */
static char* out_dir;
static int seconds = 60;
static int processes = 2;
static int plays_each;
static int first_seed = 1;
static int megabytes = 900;
static int quiet;
static int verbose;
static int follow;                   /* -d */
static unsigned marks[4];            /* of a proper solution */
static int right_order[16];          /* that of the marks in the recorded solution */
static unsigned needs[4];            /* the diary of the recorded solution, 0 without one */
static int given;                    /* the marks were given with -m */
static int nmarks = -1;              /* -1: not known */
static int tape_ticks = -1;

static int beginning[STATE_WORDS];   /* the first situation */
static int scratch[STATE_WORDS];

static double metres(int v){ return v / 65536.0; }

double now(void){
  int t[2] = {0, 0};
  clock_gettime(1, t);               /* CLOCK_MONOTONIC */
  return t[0] + t[1] * 1e-9;
}

/* Only one process at a time is between acquire() and release(). The first is a
 * read-modify-write that nothing after it can pass, the second a store that
 * nothing before it can pass. */
static void acquire(void){
  while (__sync_lock_test_and_set(&all->lock, 1)) while (*(volatile int*)&all->lock) ;
}
/* See acquire(). */
static void release(void){ __sync_lock_release(&all->lock); }

/* A hash that goes on from h with one more number. */
static unsigned mix(unsigned h, unsigned v){
  h = (h ^ v) * 0x9E3779B1u;
  return h ^ h >> 15;
}

/* ---- the diary ---- */

/* Besides the events, what somebody has made use of on the way: bit i of the
 * first two words for the thing in tale[i], taken or pressed by hand, stepped on
 * or set to work by light; of the last two for a plate that a box pressed. What
 * the recorded solution needs and another way does not is worth a word, even
 * where the builder has put no mark. */
unsigned diary[4];
#define TALE 64
static int tale[TALE];               /* the things that count */
static int ntale;
static int tale_of[MAX_THINGS];      /* and where they are in it, or -1 */

/* Whether a plate lies where the region ends anyway and opens the next door: who
 * jumps over it has cheated nobody. */
static int is_door_mat(struct Thing* t){
  if (t->type != ENT_PLATE || t->def->event) return 0;
  for (int i = 0; i < world->nthings; i++) if (world->thing[i].type == ENT_DONE && far_apart(world->thing[i].pos, t->pos) < 5 * ONE_M) return 1;
  return 0;
}

/* Number the things of the region that the diary can tell of. */
static void begin_diary(void){
  ntale = 0;
  for (int i = 0; i < MAX_THINGS; i++){
    int k = i < world->nthings ? world->thing[i].type : ENT_NONE;
    tale_of[i] = -1;
    if (k != ENT_BOX && k != ENT_PLATE && k != ENT_PEDESTAL && k != ENT_RECEIVER && k != ENT_PAD) continue;
    if (ntale == TALE || is_door_mat(&world->thing[i])) continue;
    tale_of[i] = ntale;
    tale[ntale++] = i;
  }
}

void write_diary(void){
  for (int k = 0; k < ncues; k++){
    int e = cues[k].what - CUE_EVENT;
    if (e > 0 && e < 128 && tell_events < 128) tell_order[tell_events++] = e;
  }
  for (int i = 0; i < nyou; i++){
    int n = you[i].holding >= 0 ? tale_of[you[i].holding] : -1;
    if (n >= 0) diary[n >> 5] |= 1u << (n & 31);
  }
  /* Whoever has stood on a plate that went down has used it, also if somebody
   * else was there first. */
  for (int j = 0; j < ntale; j++){
    int i = tale[j];
    struct Thing* t = &world->thing[i];
    if (t->type == ENT_PLATE && t->on) for (int n = 0; n < nyou; n++) if (you[n].ground == i) diary[j >> 5] |= 1u << (j & 31);
    if (t->type != ENT_BOX || t->ground < 0 || t->ground >= world->nthings) continue;
    int k = tale_of[t->ground];
    if (k >= 0 && world->thing[t->ground].type == ENT_PLATE && world->thing[t->ground].on) diary[2 + (k >> 5)] |= 1u << (k & 31);
  }
  for (int k = 0; k < ncues; k++){
    int c = cues[k].what;
    if (c != CUE_BUTTON_ON && c != CUE_LIT && c != CUE_PAD) continue;
    for (int j = 0; j < ntale; j++){
      struct Thing* t = &world->thing[tale[j]];
      if (t->type == ENT_BOX || t->type == ENT_PLATE || far_apart(t->pos, cues[k].at) > 100) continue;
      diary[j >> 5] |= 1u << (j & 31);
    }
  }
}

/* ---- descriptions of the situation at hand ---- */

/* What is at hand in a few numbers. */
struct Digest {
  unsigned cell;                     /* hash of all */
  unsigned kind;
  unsigned who;                      /* where the players are */
  unsigned boxes;
  unsigned state;                    /* signals and events */
  unsigned ends;
  struct Spot spot;
  unsigned spot_hash;
};

/* A cell as one number. */
static int packed(int* at){ return (at[0] >> 16 & 1023) | (at[1] >> 16 & 1023) << 10 | (at[2] >> 16 & 1023) << 20; }

/* A speed as 0, 1 (more than 8 m/s), 2 (16) or 3, and its sign. */
static int pace(int v){ return fx_clamp(v / 8738, -3, 3); }

/* Work out the cell, kind and spot of the situation at hand. */
static void digest(struct Digest* v){
  unsigned h = 1;
  struct Spot* s = &v->spot;
  unsigned bodies = 1;
  for (int i = 0; i < nyou; i++){
    struct Player* p = &you[i];
    h = mix(h, packed(p->pos));
    bodies = mix(bodies, p->up | (p->size + 2) << 4 | (p->holding + 1) << 8 | (p->held > 0) << 16);
    if (!p->grounded && !p->held) for (int a = 0; a < 3; a++) h = mix(h, 100 + pace(p->vel[a]));
    if (p->held) for (int a = 0; a < 3; a++) h = mix(h, 200 + pace(p->vel[a]));
  }
  v->who = mix(h, bodies);
  h = 2;
  int n = 0;
  for (int i = 0; i < SPOT_BOXES; i++) s->box[i] = -1;
  unsigned rough = 3;                /* the same to four metres */
  unsigned machines = 4;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type == ENT_BOX){
      int at = holder_of(i) >= 0 ? -2 : t->home ? -3 : packed(t->pos);
      h = mix(h, at);
      if (at >= 0) h = mix(h, t->up | (t->size + 2) << 4 | (t->held > 0) << 8 | (t->def->p[0] ? ((t->yaw + 8192) >> 14 & 3) << 9 | t->top << 11 : 0));
      if (at >= 0) for (int a = 0; a < 3; a++) rough = mix(rough, t->pos[a] >> 18);
      else rough = mix(rough, at);
      if (n < SPOT_BOXES) s->box[n++] = at >= 0 && (t->ground == ON_NOTHING || t->ground <= ON_BUS) && !t->held ? -4 : at;
    } else if (t->type == ENT_LIFT) machines = mix(machines, t->phase >> 14 | (t->held > 0) << 8);
    else if (t->type == ENT_PEDESTAL && t->on && t->def->p[0] < 3600) machines = mix(machines, t->timer >> 7);
    else if (t->type == ENT_TRIGGER || t->type == ENT_LOGIC) machines = mix(machines, t->on);
    else if (t->type == ENT_CALL && t->held) machines = mix(machines, packed(t->pos));
    else if (t->held) machines = mix(machines, i);
  }
  /* The way of the beams, their ends to four metres. */
  for (int i = 0; i < world->nbeams; i++){
    struct Beam* b = &world->beam[i];
    rough = mix(rough, b->source << 8 | b->dir << 4);
    if (i + 1 == world->nbeams || world->beam[i+1].source != b->source) for (int a = 0; a < 3; a++) rough = mix(rough, b->to[a] >> 18);
  }
  v->boxes = h;
  machines = mix(machines, world->hush >> 5);
  unsigned state = 5;
  for (int i = 1; i < MAX_SIGNALS; i++) if (world->signal[i]) state = mix(state, i * 16 + world->signal[i]);
  s->signals = state;
  state = mix(state, tools);
  for (int i = 0; i < 4; i++) state = mix(state, world->fired_events[i]);
  for (int i = 0; i < 4; i++) state = mix(state, diary[i] & needs[i]);
  v->state = state;
  unsigned ends = 6;
  for (int k = 0; k < END_PLAYER; k++){
    struct Cleft* c = &cleft[k];
    if (!c->open) ends = mix(ends, 0);
    else ends = mix(ends, (c->pos[0] >> 18) | (c->pos[1] >> 18) << 8 | (c->pos[2] >> 18) << 16 | c->dir << 24 | (c->size + 2) << 28);
  }
  v->ends = ends;
  v->kind = mix(mix(mix(state, bodies), rough), nyou * 2 + eyes);
  v->cell = mix(mix(mix(mix(v->who, v->boxes), machines), v->kind), ends);
  if (!v->cell) v->cell = 1;
  s->where = packed(you[0].pos);
  s->body = you[0].up | (you[0].size + 2) << 4 | (you[0].holding + 1) << 8 | nyou << 16 | ((you[0].grounded && you[0].ground > ON_BUS) || you[0].held) << 20;
  if (nyou == 2) s->signals = mix(s->signals, packed(you[1].pos));
  unsigned sh = mix(mix(7, s->where), s->body);
  for (int i = 0; i < SPOT_BOXES; i++) sh = mix(sh, s->box[i]);
  v->spot_hash = mix(sh, s->signals) | 1;
}

/* ---- the archive ---- */

static int base;                     /* the node from which the play at hand began, or its last one on the way */
static struct Step before[MAX_PLAN]; /* deeds done since, not yet in the archive */
static int nbefore;
static struct Deed doing;            /* the deed at hand */
static int last_spot;
static unsigned state_now;           /* of the situation the plan was made in */
static int glances;                  /* ticks to the next one */
static int searching;                /* between the first and the last play */
static int last_warps;

/* The number of the counter for somebody standing at a place, in a situation with
 * these signals and events or, if state is 0, in any. */
static unsigned place_counter(int* feet, int up, int size, unsigned state){
  int p[3] = {feet[0], feet[1], feet[2]};
  step_along(p, up, 1300);
  return mix(mix(mix(8, packed(p)), up | (size + 2) << 4), state) & (COUNTERS - 1);
}

int seen_at(int place, int up, int size, int here_too){
  int at[3];
  map_middle(place, up, size, at);
  return all->seen[place_counter(at, up, size, here_too ? state_now : 0)];
}

/* The number of the spot of a view, added if it is new; -1 if there is no room. */
static int spot_number(struct Digest* v){
  unsigned i = v->spot_hash & (SPOT_SLOTS - 1);
  for (;; i = (i + 1) & (SPOT_SLOTS - 1)){
    if (all->spot_key[i] == v->spot_hash) return all->spot_of[i];
    if (!all->spot_key[i]) break;
  }
  if (all->nspots >= MAX_SPOTS) return -1;
  int n = -1;
  acquire();
  for (;; i = (i + 1) & (SPOT_SLOTS - 1)){
    if (all->spot_key[i] == v->spot_hash){ n = all->spot_of[i]; break; }
    if (all->spot_key[i]) continue;
    if (all->nspots >= MAX_SPOTS) break;
    n = all->nspots++;
    all->spot[n] = v->spot;
    all->spot[n].tries = 0;
    all->spot[n].deaths = 0;
    all->spot[n].node = -1;
    all->spot_of[i] = n;
    __sync_synchronize();            /* whoever sees the key finds the number */
    all->spot_key[i] = v->spot_hash;
    break;
  }
  release();
  return n;
}

/* One can get from one spot to another. */
static void add_edge(int from, int to){
  if (from == to || from < 0 || to < 0) return;
  unsigned key = mix(mix(9, from), to) | 1;
  unsigned i = key & (EDGE_SLOTS - 1);
  for (;; i = (i + 1) & (EDGE_SLOTS - 1)){
    if (all->edge_key[i] == key) return;
    if (!all->edge_key[i]) break;
  }
  if (all->nedges > EDGE_SLOTS * 3 / 4) return;
  acquire();
  while (all->edge_key[i] && all->edge_key[i] != key) i = (i + 1) & (EDGE_SLOTS - 1);
  if (!all->edge_key[i]){
    all->edge[i][0] = from;
    all->edge[i][1] = to;
    all->nedges++;
    __sync_synchronize();
    all->edge_key[i] = key;
  }
  release();
}

/* A node without a place in the index, stale for the time being so that nobody
 * chooses it. The lock is held. Returns -1 if there is no room. */
static int new_node(int parent, struct Step* step, int state, int cost){
  if (all->nnodes >= all->max_nodes){ all->full = 1; return -1; }
  struct Moment* n = &node[all->nnodes];
  n->parent = parent;
  n->step = *step;
  n->state = state;
  n->cost = cost;
  n->stale = 1;
  n->burden = (parent < 0 ? 0 : node[parent].burden) + burden(&step->deed);
  n->chosen = 0;
  return all->nnodes++;
}

/* The number of a kind, added if it is new. The lock is held. */
static int kind_number(unsigned hash){
  for (int i = 0; i < 64; i++){
    int k = (hash + i) & (KIND_SLOTS - 1);
    if (all->kind[k].count && all->kind[k].hash == hash) return k;
    if (!all->kind[k].count){
      all->kind[k].hash = hash;
      all->nkinds++;
      return k;
    }
  }
  return hash & (KIND_SLOTS - 1);
}

/* How many situations of a kind are in the archive. */
static int kept_of(unsigned hash){
  for (int i = 0; i < 64; i++){
    struct Kind* k = &all->kind[(hash + i) & (KIND_SLOTS - 1)];
    if (!k->count || k->hash == hash) return k->count;
  }
  return 0;
}

/* The burden of all deeds that led to the situation at hand, and its cost. */
static int burden_now(void){
  int sum = (base < 0 ? 0 : node[base].burden) + burden(&doing);
  for (int i = 0; i < nbefore; i++) sum += burden(&before[i].deed);
  return sum;
}
/* What a node of the situation at hand costs: its time, and that. */
static int cost_now(void){ return worlds[0].time + burden_now(); }

/* The deeds done before the present one get nodes of their own, for only what
 * was done since a node can be the step to the next. The lock is held. */
static int file_steps(void){
  for (int i = 0; i < nbefore; i++){
    int n = new_node(base, &before[i], -1, 0);
    if (n < 0) return 0;
    base = n;
  }
  nbefore = 0;
  return 1;
}

/* Put the situation at hand into the archive if its cell is new or was reached
 * more slowly. */
static void file(struct Digest* v, int spot){
  unsigned i = v->cell & (CELL_SLOTS - 1);
  int cost = cost_now();
  int old = -1;
  for (; all->cell_key[i]; i = (i + 1) & (CELL_SLOTS - 1)) if (all->cell_key[i] == v->cell){
    old = all->cell_node[i];
    break;
  }
  if (old >= 0 && cost + 30 >= node[old].cost * 4 / 5) return;
  if (all->full) return;
  /* The fuller it is, the rarer must be what is kept: first of all it is kept
   * where a kind of situation has few, or at places seldom seen in such a one. */
  int part = fx_max(all->nnodes / (all->max_nodes / 100), all->used / (all->room_words / 100));
  if (part > 10){
    int kept = kept_of(v->kind);
    int seen = all->seen[place_counter(you[eyes].pos, you[eyes].up, you[eyes].size, v->state)];
    if (kept > 60 * (100 - part) && seen > (100 - part) / 3) return;
    /* It shall last until the end of the search. */
    if (part > 10 + 88 * all->plan_done / 100 && kept > 40 && seen > 2) return;
  }
  int words = state_save(scratch);
  acquire();
  for (; all->cell_key[i]; i = (i + 1) & (CELL_SLOTS - 1)) if (all->cell_key[i] == v->cell){
    old = all->cell_node[i];
    break;
  }
  if (all->used + words > all->room_words || all->nnodes > CELL_SLOTS * 3 / 4) all->full = 1;
  if (!all->full && file_steps()){
    struct Step step = {doing, act_ticks};
    int n = new_node(base, &step, all->used, cost);
    if (n >= 0){
      memcpy(room + all->used, scratch, words * 4);
      all->used += words;
      node[n].features[0] = v->who & (COUNTERS - 1);
      node[n].features[1] = mix(v->boxes, v->state) & (COUNTERS - 1);
      node[n].features[2] = mix(v->who, v->state) & (COUNTERS - 1);
      node[n].features[3] = v->ends & (COUNTERS - 1);
      int k = kind_number(v->kind);
      struct Kind* kind = &all->kind[k];
      node[n].kind = k;
      __sync_synchronize();          /* whoever finds it fresh finds all of it */
      node[n].stale = 0;
      if (kind->count < SAMPLE) kind->sample[kind->count] = n;
      else kind->sample[any(any(4) ? SAMPLE : kind->count) % SAMPLE] = n;
      kind->count++;
      if (old >= 0) node[old].stale = 1;
      if (spot >= 0) all->spot[spot].node = n;
      all->cell_node[i] = n;
      __sync_synchronize();          /* whoever sees the key finds all of the node */
      all->cell_key[i] = v->cell;
    }
  }
  release();
}

/* Look at where one has got to. */
static void glance(void){
  struct Digest v;
  digest(&v);
  if (you[eyes].grounded){
    all->seen[place_counter(you[eyes].pos, you[eyes].up, you[eyes].size, 0)]++;
    all->seen[place_counter(you[eyes].pos, you[eyes].up, you[eyes].size, v.state)]++;
  }
  int s = spot_number(&v);
  file(&v, s);
  add_edge(last_spot, s);
  last_spot = s;
  glances = GLANCE;
}

/* The end is reached. */
static void file_way(void){
  struct Way w;
  unsigned h = mix(10, opened);
  for (int i = 0; i < 4; i++){
    w.marks[i] = worlds[0].fired_events[i];
    w.used[i] = diary[i];
    h = mix(h, w.marks[i] & (nmarks > 0 ? marks[i] : ~0u));
    h = mix(h, w.used[i] & (needs[i] ? needs[i] : ~0u));
  }
  w.hash = h;
  w.cost = cost_now();
  w.step.deed = doing;
  w.step.ticks = act_ticks;
  add_edge(last_spot, 0);
  acquire();
  if (!all->found++) all->first_way = now() - all->start;
  int k = 0;
  while (k < all->nways && all->way[k].hash != h) k++;
  if (k < MAX_WAYS && (k == all->nways || all->way[k].cost > w.cost) && file_steps()){
    w.node = base;
    all->way[k] = w;
    if (k == all->nways) all->nways++;
  }
  release();
}

/* Note something wrong and how it came to that, at most three times each. */
static void file_trouble(char* what){
  acquire();
  int k = 0;
  int same = 0;
  for (; k < all->ntroubles; k++) if (all->trouble[k].what == what && (++same == 3 || far_apart(all->trouble[k].at, you[0].pos) < 2 * ONE_M)) break;
  if (k == all->ntroubles && k < MAX_TROUBLES && file_steps()){
    struct Trouble* t = &all->trouble[k];
    t->what = what;
    t->node = base;
    t->step.deed = doing;
    t->step.ticks = act_ticks;
    for (int a = 0; a < 3; a++) t->at[a] = you[0].pos[a];
    all->ntroubles++;
  }
  release();
}

static int were_at[MAX_YOU][3];      /* the eyes of the players a tick ago: who floats is
                                        curled up round them, and nothing is where the feet were */

/* For through_door in the next tick. */
static void note_places(void){
  for (int i = 0; i < nyou; i++) you_eye(&you[i], were_at[i]);
}

/* Whether somebody has got from one side of a closed door to the other. */
static int through_door(void){
  for (int k = 0; k < world->nthings; k++){
    struct Thing* t = &world->thing[k];
    if (t->type != ENT_DOOR || t->phase > 3000) continue;
    int thin = 0;
    for (int a = 1; a < 3; a++) if (t->hi[a] - t->lo[a] < t->hi[thin] - t->lo[thin]) thin = a;
    int mid = (t->lo[thin] + t->hi[thin]) / 2;
    for (int i = 0; i < nyou; i++){
      int p[3];
      you_eye(&you[i], p);
      if ((p[thin] < mid) == (were_at[i][thin] < mid) || far_apart(p, were_at[i]) > 2 * ONE_M) continue;
      int beside = 0;
      for (int a = 0; a < 3; a++) if (a != thin && (p[a] < t->lo[a] + 1000 || p[a] > t->hi[a] - 1000)) beside = 1;   /* or on top */
      if (!beside) return 1;
    }
  }
  return 0;
}

/* After every tick of the search. */
static void watch(void){
  if (you[0].dead) return;
  write_diary();
  char* what = restless_wrong();
  if (!what && warps == last_warps && through_door()) what = "a player got through a closed door";
  if (what) file_trouble(what);
  note_places();
  if (goal_reached()){
    file_way();
    return;
  }
  if (--glances <= 0 || warps != last_warps) glance();
  last_warps = warps;
}

/* ---- from where the end can be reached ---- */

/* Whether find_hope has had anything to go by. */
static int hope_known(void){ return all->hope_known; }

/* Find the spots from which a chain of what has been done leads to the end: all
 * others are without hope, as far as is known. */
static void find_hope(void){
  int n = all->nspots;
  int* start = calloc(n + 1, 4);     /* where the list of those begins that lead to a spot */
  int* queue = malloc(n * 4 + 4);
  char* hope = calloc(n + 1, 1);
  for (int i = 0; i < EDGE_SLOTS; i++) if (all->edge_key[i] && all->edge[i][1] < n && all->edge[i][0] < n) start[all->edge[i][1]]++;
  int sum = 0;
  for (int i = 0; i <= n; i++){
    int c = start[i];
    sum += c;
    start[i] = sum;                  /* the end of the list; filling moves it to its beginning */
  }
  /* While others add edges the lists may take some of them for those of a
   * neighbour; when the search is over they are exact. */
  int* from = malloc(sum * 4 + 4);
  for (int i = 0; i < EDGE_SLOTS; i++){
    if (!all->edge_key[i] || all->edge[i][1] >= n || all->edge[i][0] >= n) continue;
    int to = all->edge[i][1];
    if (start[to] > 0) from[--start[to]] = all->edge[i][0];
  }
  int head = 0;
  int tail = 0;
  queue[tail++] = 0;
  hope[0] = 1;
  while (head < tail){
    int to = queue[head++];
    int last = to + 1 <= n ? start[to + 1] : sum;
    for (int i = start[to]; i < last && i < sum; i++) if (!hope[from[i]]){
      hope[from[i]] = 1;
      queue[tail++] = from[i];
    }
  }
  memcpy(all->hope, hope, n);
  all->hope_known = all->nways > 0 ? n : 0;
  free(start);
  free(from);
  free(queue);
  free(hope);
}

/* A node from which nobody has found the end yet, one that was tried seldom. */
static int hopeless(void){
  int best = -1;
  int bestt = 1 << 30;
  for (int i = 0; i < 40; i++){
    int s = any(all->hope_known);
    struct Spot* p = &all->spot[s];
    if (all->hope[s] || p->node < 0 || node[p->node].stale || p->tries >= bestt) continue;
    bestt = p->tries;
    best = p->node;
  }
  return best;
}

/* ---- the search ---- */

#define ROOTS 4096
static float roots[ROOTS];           /* 1 / sqrt(n + 1) */

/* Fill the table for root_of. */
static void make_roots(void){
  for (int n = 0; n < ROOTS; n++) roots[n] = 4096.0f / fx_isqrt((unsigned)(n + 1) << 20) / 4;
}
/* 1 / sqrt(n + 1): how little is left of an interest after n visits. */
static float root_of(int n){ return roots[n < ROOTS ? n : ROOTS - 1]; }

/* How much a node is worth being tried once more. */
static float score(struct Moment* n){
  float s = 2 * root_of(n->chosen);
  for (int i = 0; i < 4; i++) s += root_of(all->tried[n->features[i]]);
  return s / (1 + n->cost / 8000.0f);
}

/* The best of some nodes drawn by chance. */
static int choose(void){
  int best = -1;
  float bests = -1;
  int nodes = all->nnodes;
  if (any(2)){
    /* First a kind, then one of it. */
    int k = -1;
    float ks = -1;
    for (int i = 0; i < 400 && (i < 60 || k < 0); i++){
      struct Kind* c = &all->kind[any(KIND_SLOTS)];
      if (!c->count) continue;
      float s = root_of(c->chosen) * (1000 + any(1000));
      if (s > ks){ ks = s; k = c - all->kind; }
    }
    if (k >= 0){
      struct Kind* c = &all->kind[k];
      c->chosen++;
      for (int i = 0; i < 8; i++){
        int n = c->sample[any(fx_min(c->count, SAMPLE))];
        if (node[n].stale) continue;
        float s = score(&node[n]);
        if (s > bests){ bests = s; best = n; }
      }
    }
  }
  if (best < 0 && hope_known() && any(6) == 0) best = hopeless();
  if (best < 0) for (int i = 0; i < 200 && (i < 16 || best < 0); i++){
    int n = any(4) ? any(nodes) : nodes - 1 - any(fx_min(nodes, 1 + nodes / 8));
    if (node[n].stale) continue;
    float s = score(&node[n]);
    if (s > bests){ bests = s; best = n; }
  }
  if (best < 0) best = 0;
  node[best].chosen++;
  for (int i = 0; i < 4; i++) all->tried[node[best].features[i]]++;
  return best;
}

/* Choose a situation, return to it, make a plan and carry it out. */
static int play(void){
  struct Deed deeds[MAX_PLAN];
  struct Digest v;
  int ticks = 0;
  int n = choose();
  state_load(room + node[n].state);
  restless_forget();
  base = n;
  nbefore = 0;
  digest(&v);
  state_now = v.state;
  int from = last_spot = spot_number(&v);
  if (from >= 0) all->spot[from].tries++;
  last_warps = warps;
  note_places();
  glances = GLANCE;
  act_ticks = 0;
  int todo = plan(deeds);
  for (int i = 0; i < todo; i++){
    doing = deeds[i];
    act(&doing, 1500);
    ticks += act_ticks;
    if (you[0].dead && from >= 0) all->spot[from].deaths++;
    if (goal_reached() || you[0].dead) break;
    glance();
    before[nbefore].deed = doing;
    before[nbefore++].ticks = act_ticks;
  }
  return ticks;
}

/* The simulation has done something the machine does not allow, such as dividing
 * by zero or reading where nothing is. Leave word of how it came to that. */
static void crashed(int number, void* info, int* context){
  (void)info;
  signal(number, 0);
  printf("seek: signal %d at address %x (addr2line -f -e build/host/seek tells where) during deed %d\n", number, context[19], doing.what);
  all->lock = 0;                     /* it may have been held; the parent stops the others */
  if (searching && all->ntroubles < MAX_TROUBLES) file_trouble(number == 8 ? "the program divided by zero or overflowed" : "the program crashed");
  fflush(0);
  _exit(9);
}

/* Have crashed() called for the signals of memory and arithmetic. */
static void catch_crashes(void){
  /* struct sigaction of the 32 bit C library: handler, 32 words of mask, flags
   * (4: with the context, in which word 19 is the address), restorer. */
  int act[35] = {0};
  act[0] = (int)crashed;
  act[33] = 4;
  sigaction(11, act, 0);
  sigaction(8, act, 0);
  sigaction(7, act, 0);
}

/* What each process does. */
static void work(int number, double until){
  rng = (unsigned)(first_seed * 64 + number) * 2654435769u | 1;
  searching = 1;
  catch_crashes();
  act_watch = watch;
  int ticks = 0;
  double next_hope = now() + seconds / 6;
  for (int i = 0; plays_each ? i < plays_each : now() < until; i++){
    ticks += play();
    if (number == 0) all->plan_done = plays_each ? i * 100 / plays_each : (int)(100 - 100 * (until - now()) / seconds);
    if (number == 0 && now() > next_hope){
      find_hope();
      next_hope = now() + (until - now()) / 8 + 1;
    }
    if (ticks > 100000){
      __sync_fetch_and_add(&all->ticks, ticks / 1000);
      ticks %= 1000;
    }
    __sync_fetch_and_add(&all->plays, 1);
  }
  act_watch = 0;
  searching = 0;
}

/* ---- what was found ---- */

#define MAX_STEPS 2000
#define MAX_REPORTS 24

/* A way as it will be told. */
struct Report {
  int n;                             /* 0: nothing came of it */
  int ticks;
  int cuts;
  int clumsy;                        /* of CLUMSY tries */
  unsigned marks[4];
  unsigned used[4];
  int order[16];                     /* the marks as they were passed, 0 at the end */
  struct Step steps[MAX_STEPS];
};
#define CLUMSY 40
static struct Report* report;        /* shared */
static int nreports;

/* The steps from the beginning to a node; returns how many, or -1. */
static int steps_to(int n, struct Step* steps){
  int count = 0;
  for (int k = n; node[k].parent >= 0; k = node[k].parent) count++;
  if (count > MAX_STEPS - 2) return -1;
  int i = count;
  for (int k = n; node[k].parent >= 0; k = node[k].parent) steps[--i] = node[k].step;
  return count;
}

/* How many of 128 bits are set. */
static int bits(unsigned* m){
  int n = 0;
  for (int i = 0; i < 128; i++) n += m[i >> 5] >> (i & 31) & 1;
  return n;
}

/* How many of the marks a way misses; without -m also what it does without that
 * the recorded solution uses, which counts a little less. */
static int missing(unsigned* m, unsigned* used){
  unsigned out[4];
  unsigned less[4];
  for (int i = 0; i < 4; i++){
    out[i] = nmarks > 0 ? marks[i] & ~m[i] : 0;
    less[i] = given ? 0 : needs[i] & ~used[i];
  }
  return bits(out) * 100 + bits(less);
}

/* Whether two ways are the same for whoever reads about them. */
static int alike(unsigned* a, unsigned* a_used, unsigned* b, unsigned* b_used){
  for (int i = 0; i < 4; i++){
    if ((a[i] ^ b[i]) & (nmarks > 0 ? marks[i] : ~0u)) return 0;
    if ((a_used[i] ^ b_used[i]) & (tape_ticks > 0 ? needs[i] : ~0u)) return 0;
  }
  return 1;
}

/* For qsort, numbers of ways: those that miss most first, then the cheapest. */
static int by_cost(const void* a, const void* b){
  struct Way* v = &all->way[*(int*)a];
  struct Way* w = &all->way[*(int*)b];
  int m = missing(w->marks, w->used) - missing(v->marks, v->used);
  return m ? m : v->cost - w->cost;
}

/* The first marks among the events of the last replay, in their order. */
static void note_order(int* order){
  int n = 0;
  for (int i = 0; i < tell_events; i++){
    int e = tell_order[i];
    int known = !(marks[e >> 5] >> (e & 31) & 1);
    for (int k = 0; k < n; k++) known |= order[k] == e;
    if (!known && n < 15) order[n++] = e;
  }
  order[n] = 0;
}

/* Whether two lists of marks that end with 0 are the same. */
static int same_order(int* a, int* b){
  for (int i = 0; i < 16; i++){
    if (a[i] != b[i]) return 0;
    if (!a[i]) return 1;
  }
  return 1;
}

/* Make report k from a way; free: marks may get lost on the way to a shorter one. */
static void prepare(int k, struct Way* w, int free_of_marks){
  struct Report* r = &report[k];
  int n = steps_to(w->node, r->steps);
  if (n < 0) return;
  r->steps[n++] = w->step;
  if (!tell_replay(r->steps, n)) return;
  for (int i = 0; i < 4; i++) {
    tell_keep[i] = nmarks > 0 && !free_of_marks ? marks[i] & w->marks[i] : 0;
    tell_need[i] = given || free_of_marks ? 0 : needs[i] & w->used[i];
  }
  /* All together shall take no longer than half of the search. */
  int time = fx_clamp(seconds * processes / (2 * nreports), 3, 20);
  n = tell_shorten(r->steps, n, time - time / 3);
  n = tell_steady(r->steps, n, MAX_STEPS, time / 3);
  if (!tell_replay(r->steps, n)) return;
  note_order(r->order);
  r->ticks = tell_ticks;
  r->cuts = tell_cuts;
  for (int i = 0; i < 4; i++){
    r->marks[i] = tell_marks[i];
    r->used[i] = tell_used[i];
  }
  r->clumsy = tell_clumsy(r->steps, n, CLUMSY);
  r->n = n;
}

/* Wait for children; returns 0 if all went well. */
static int collect(int* pid, int n){
  int bad = 0;
  for (int i = 0; i < n; i++){
    int status = 0;
    waitpid(pid[i], &status, 0);
    if (!status) continue;
    printf("seek: process %d of %d ended with status %x\n", i, n, status);
    bad = 1;
  }
  return bad;
}

/* Choose the ways worth telling and make them short, several at once. */
static void prepare_all(void){
  int order[MAX_WAYS];
  int chosen[MAX_REPORTS];
  int free_of[MAX_REPORTS];
  int pid[4];
  int n = 0;
  for (int i = 0; i < all->nways; i++) order[i] = i;
  qsort(order, all->nways, 4, by_cost);
  /* Of those that pass the same marks the cheapest three. */
  for (int i = 0; i < all->nways && n < MAX_REPORTS - 2; i++){
    int same = 0;
    for (int k = 0; k < n; k++) {
      struct Way* a = &all->way[order[i]];
      struct Way* b = &all->way[chosen[k]];
      same += alike(a->marks, a->used, b->marks, b->used);
    }
    if (same >= 3) continue;
    free_of[n] = missing(all->way[order[i]].marks, all->way[order[i]].used) > 0;
    chosen[n++] = order[i];
  }
  /* The best that has all marks may do without some. */
  for (int i = 0, more = 0; i < n && more < 2 && tape_ticks > 0; i++) if (!missing(all->way[chosen[i]].marks, all->way[chosen[i]].used) && !free_of[i]){
    free_of[n] = 1;
    chosen[n++] = chosen[i];
    more++;
    if (n == MAX_REPORTS) break;
  }
  nreports = n;
  fflush(0);
  for (int j = 0; j < processes; j++){
    pid[j] = fork();
    if (pid[j]) continue;
    rng = j * 77 + 5;
    for (int k = j; k < n; k += processes) prepare(k, &all->way[chosen[k]], free_of[k]);
    fflush(0);
    _exit(0);
  }
  collect(pid, processes);
}

/* The numbers of the events in m that are also in `among`. */
static void print_marks(unsigned* m, unsigned* among){
  int any_there = 0;
  for (int i = 1; i < 128; i++) if (m[i >> 5] >> (i & 31) & among[i >> 5] >> (i & 31) & 1){
    printf(any_there++ ? ",%d" : " %d", i);
  }
  if (!any_there) printf(" none");
}

/* What raises an event. */
static void print_mark(int e){
  static const char* types[] = {"nothing", "start", "end", "door", "plate", "button", "box", "curtain", "emitter", "receiver", "bus", "lift", "pad", "?", "trigger",
    "gift of an end", "tool", "prop", "?", "logic", "passage", "gate", "plumb", "still light", "fork", "join", "bench", "motes", "soul",
    "call", "keepsake", "panel", "hush"};
  printf("  mark %d:", e);
  int n = 0;
  for (int i = 0; i < slots[0].h->nent; i++){
    struct LevelEntity* d = &slots[0].ents[i];
    if (d->event == e && d->type > 0 && d->type <= ENT_HUSH) printf("%s %s at %.1f %.1f %.1f", n++ ? "," : "", types[d->type], metres(d->pos[0]), metres(d->pos[1]), metres(d->pos[2]));
  }
  printf(n ? "\n" : " nothing here raises it\n");
}

/* What the recorded solution uses and this way does not. */
static void print_spared(unsigned* used){
  int n = 0;
  for (int i = 0; i < 128; i++){
    if (!((needs[i >> 5] & ~used[i >> 5]) >> (i & 31) & 1)) continue;
    struct Thing* t = &worlds[0].thing[tale[i & 63]];
    int box = 0;
    for (int k = 0; k < tale[i & 63]; k++) box += worlds[0].thing[k].type == ENT_BOX;
    printf(n++ ? ", " : "; DOES WITHOUT ");
    if (t->type == ENT_BOX) printf("box %d", box);
    else printf("%s at %.1f %.1f %.1f", i > 63 ? "a box on the plate" : t->type == ENT_PLATE ? "stepping on the plate" : t->type == ENT_PEDESTAL ? "the button" : t->type == ENT_RECEIVER ? "the receiver" : "the pad",
      metres(t->def->pos[0]), metres(t->def->pos[1]), metres(t->def->pos[2]));
  }
}

/* Begin the region anew, also without what the game remembers of a visit: a
 * recorded solution may have left its end in there. */
static void load_again(void){
  for (int i = 0; i < MAX_REGIONS; i++) world_memory[i] = 0;
  stage_load(level_path);
  act_input.buttons = -1;
  act_over = 0;
  tell_events = 0;
  for (int i = 0; i < 4; i++) diary[i] = 0;
}

/* The deeds of a way as they are, for whoever mends seek. */
static void print_steps(struct Step* s, int n){
  static const char* names[DEEDS] = {"none", "wait", "until", "land", "steer", "walk", "push", "leap", "cut", "take", "put", "throw", "press", "enter", "tear", "swap", "noise", "tape", "look", "float"};
  for (int i = 0; i < n; i++) printf("      %2d %s %d at %.2f %.2f %.2f for %d ticks\n", i, names[s[i].deed.what], s[i].deed.a, metres(s[i].deed.at[0]), metres(s[i].deed.at[1]), metres(s[i].deed.at[2]), s[i].ticks);
}

/* What puts one way before another: time, cuts, and that hands can do it. */
static int report_cost(struct Report* r){
  int sum = r->ticks;
  for (int i = 0; i < r->n; i++) sum += burden(&r->steps[i].deed);
  return sum + (r->clumsy < CLUMSY / 4 ? 900 : 0);
}

/* Tell the ways, the shortcuts first. Returns how many of those there are. */
static int tell_all(void){
  int shortcuts = 0;
  int proper = 0;
  int told = 0;
  int done[MAX_REPORTS] = {0};
  for (int round = 0; round < nreports; round++){
    int best = -1;
    for (int i = 0; i < nreports; i++){
      if (done[i] || !report[i].n) continue;
      if (best < 0) best = i;
      else {
        int m = missing(report[best].marks, report[best].used) - missing(report[i].marks, report[i].used);
        if (m < 0 || (m == 0 && report_cost(&report[i]) < report_cost(&report[best]))) best = i;
      }
    }
    if (best < 0) break;
    done[best] = 1;
    struct Report* r = &report[best];
    /* Of those that pass and use the same only the first, and one with fewer cuts. */
    int same = 0;
    int fewer = 1;
    for (int i = 0; i < nreports; i++) if (done[i] == 2 && alike(report[i].marks, report[i].used, r->marks, r->used) && same_order(report[i].order, r->order)){
      same++;
      if (report[i].cuts <= r->cuts) fewer = 0;
    }
    if (same > 1 || (same && !fewer)) continue;
    done[best] = 2;
    int without = missing(r->marks, r->used);
    if (without) shortcuts++;
    else proper++;
    if (told >= 8) continue;
    char path[512];
    char* shown = 0;
    told++;
    if (out_dir){
      sprintf(path, "%s/%s_%d", out_dir, name, told);
      shown = path;
    }
    printf("\n  %s %d: %.1f s, %d cuts, %d of %d clumsy tries succeed", without ? "*** SHORTCUT" : nmarks > 0 ? "proper way" : "way", told, r->ticks / 60.0, r->cuts, r->clumsy, CLUMSY);
    if (nmarks > 0){
      if (without >= 100){
        unsigned gone[4];
        for (int i = 0; i < 4; i++) gone[i] = marks[i] & ~r->marks[i];
        printf("; MISSES marks");
        print_marks(gone, gone);
        printf(", passes");
        print_marks(r->marks, marks);
      }
      print_spared(r->used);
      if (!without && tape_ticks > 0 && !same_order(r->order, right_order)){
        printf("; passes the marks in ANOTHER ORDER:");
        for (int i = 0; i < 16 && r->order[i]; i++) printf(" %d", r->order[i]);
      }
    } else {
      unsigned every[4] = {~0u, ~0u, ~0u, ~0u};
      if (bits(r->marks)) printf("; events");
      if (bits(r->marks)) print_marks(r->marks, every);
      print_spared(r->used);
    }
    if (shown) printf("; %s.dem", shown);
    printf("\n");
    load_again();
    tell(r->steps, r->n, shown, out_dir != 0);
    if (verbose) print_steps(r->steps, r->n);
  }
  return shortcuts;
}

/* ---- dead ends ---- */

/* Everything that spots have in common which have the same value of something. */
struct Group {
  int what;                          /* 0 free, 1 the player's place, 2 + n: that of box n */
  int value;
  int body;                          /* up and size of the player if what is 1 */
  int spots;
  int tries;
  int deaths;
  int hope;                          /* spots from which the end was reached */
  int node;
  int told;
};
#define GROUPS 32768
#define ENOUGH_TRIES 60              /* plays without success before it is worth a word, and two for each spot */

/* The group with these values, begun if there is none; 0 if there is no room. */
static struct Group* group_of(struct Group* g, int what, int value, int body){
  unsigned i = mix(mix(what, value), body) & (GROUPS - 1);
  for (int k = 0; k < 200; k++, i = (i + 1) & (GROUPS - 1)){
    if (!g[i].what){
      g[i].what = what;
      g[i].value = value;
      g[i].body = body;
      g[i].node = -1;
      return &g[i];
    }
    if (g[i].what == what && g[i].value == value && g[i].body == body) return &g[i];
  }
  return 0;
}

/* Whether two packed cells touch. */
static int next_to(int a, int b){
  for (int s = 0; s < 30; s += 10) if (fx_abs((a >> s & 1023) - (b >> s & 1023)) > 1) return 0;
  return 1;
}

/* Tell where the player or a box was often and nobody got to the end from. */
static void tell_dead_ends(void){
  static struct Group g[GROUPS];
  int n = 0;
  if (!all->nways) return;
  find_hope();
  for (int i = 1; i < all->nspots; i++){
    struct Spot* s = &all->spot[i];
    for (int w = 1; w < 2 + SPOT_BOXES; w++){
      int value = w == 1 ? s->where : s->box[w-2];
      if (w > 1 ? value < 0 : !(s->body >> 20)) continue;
      struct Group* a = group_of(g, w, value, w == 1 ? s->body & 255 : 0);
      if (!a) continue;
      a->spots++;
      a->tries += s->tries;
      a->deaths += s->deaths;
      a->hope += all->hope[i];
      if (a->node < 0) a->node = s->node;
    }
  }
  int lost = 0;
  for (int i = 1; i < all->nspots; i++) lost += !all->hope[i];
  printf("\n  from %d of %d situations (the ends left aside) no way to the end is known\n", lost, all->nspots - 1);
  for (int i = 0; i < GROUPS && n < 12; i++){
    static int member[GROUPS];       /* neighbours are told together */
    int count = 0;
    if (!g[i].what || g[i].hope || g[i].told) continue;
    member[count++] = i;
    g[i].told = 1;
    for (int k = 0; k < count; k++) for (int j = 0; j < GROUPS; j++){
      if (g[j].told || g[j].hope || g[j].what != g[i].what || g[j].body != g[i].body || !next_to(g[j].value, g[member[k]].value)) continue;
      g[j].told = 1;
      member[count++] = j;
    }
    int tries = 0, deaths = 0, spots = 0, most = i;
    int lo[3] = {1023, 1023, 1023}, hi[3] = {0, 0, 0};
    for (int k = 0; k < count; k++){
      struct Group* m = &g[member[k]];
      tries += m->tries;
      deaths += m->deaths;
      spots += m->spots;
      if (m->tries > g[most].tries) most = member[k];
      for (int a = 0; a < 3; a++){
        lo[a] = fx_min(lo[a], m->value >> a * 10 & 1023);
        hi[a] = fx_max(hi[a], m->value >> a * 10 & 1023);
      }
    }
    if (tries < ENOUGH_TRIES || tries < 2 * spots) continue;
    n++;
    printf("  DEAD END? With ");
    if (g[i].what == 1) printf("the player (up %d, size %d)", g[i].body & 15, (g[i].body >> 4) - 2);
    else printf("box %d", g[i].what - 2);
    printf(" in the cells %d..%d %d..%d %d..%d nobody ever got to the end: %d tries, %d of them deadly, from %d situations in %d cells", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], tries, deaths, spots, count);
    if (out_dir && g[most].node >= 0){
      static struct Step steps[MAX_STEPS];
      char path[512];
      int k = steps_to(g[most].node, steps);
      sprintf(path, "%s/%s_dead%d", out_dir, name, n);
      if (k > 0){
        load_again();
        tell_quietly(steps, k, path);
        printf("; %s.dem and .png", path);
        sprintf(path, "%s/%s_dead%d.png", out_dir, name, n);
        stage_look();
        host_png(path, stage_picture, SCR_W, SCR_H, 2);
      }
    }
    printf("\n");
  }
}

/* Where everybody is, and what they are in. */
static void print_state(void){
  for (int i = 0; i < nyou; i++){
    int lo[3], hi[3], tlo[2][3], thi[2][3];
    you_extent(&you[i], lo, hi);
    printf("      player %d at %.3f %.3f %.3f, up %d, size %d%s%s", i, metres(you[i].pos[0]), metres(you[i].pos[1]), metres(you[i].pos[2]), you[i].up, you[i].size,
      you[i].grounded ? ", standing" : "", you[i].held ? ", held" : "");
    if (you[i].holding >= 0) printf(", carries thing %d", you[i].holding);
    for (int k = 0; k < world->nthings; k++){
      int n = thing_solids(k, tlo, thi);
      for (int j = 0; j < n; j++) if (touching(lo, hi, tlo[j], thi[j])) printf("; in thing %d (type %d) at %.3f %.3f %.3f%s", k, world->thing[k].type,
        metres(world->thing[k].pos[0]), metres(world->thing[k].pos[1]), metres(world->thing[k].pos[2]), world->thing[k].held ? ", which is held" : "");
    }
    printf("\n");
  }
}

/* Tell what went wrong, with a recording that ends in the tick it did. */
static void tell_troubles(void){
  static struct Step steps[MAX_STEPS];
  for (int i = 0; i < all->ntroubles; i++){
    struct Trouble* t = &all->trouble[i];
    printf("  TROUBLE: %s, at %.2f %.2f %.2f", t->what, metres(t->at[0]), metres(t->at[1]), metres(t->at[2]));
    int n = steps_to(t->node, steps);
    if (out_dir && n >= 0){
      char path[512];
      steps[n++] = t->step;
      sprintf(path, "%s/%s_trouble%d", out_dir, name, i + 1);
      load_again();
      tell_quietly(steps, n, path);
      printf("; %s.dem, its last tick", path);
    }
    printf("\n");
    if (out_dir && n >= 0) print_state();
  }
}

/* ---- the beginning ---- */

/* Situations along the recorded solution, for -d. */
static void follow_tape(void){
  load_again();
  base = 0;
  act_watch = write_diary;
  for (int t = 0; t < tape_ticks && !goal_reached() && !you[0].dead; ){
    struct Digest v;
    doing.what = DEED_TAPE;
    doing.a = t;
    act(&doing, 20);
    t += act_ticks;
    if (goal_reached() || you[0].dead) break;
    digest(&v);
    int was = all->nnodes;
    int s = spot_number(&v);
    add_edge(last_spot, s);
    last_spot = s;
    file(&v, s);
    if (all->nnodes == was){
      /* A cell that was there already: the way has to go on nevertheless. */
      struct Step step = {doing, act_ticks};
      base = new_node(base, &step, -1, 0);
    } else base = all->nnodes - 1;
  }
}

/* A region without an ENT_DONE ends at the gate that is furthest from its start. */
static void find_goal(void){
  int far = -1;
  for (int i = 0; i < world->nthings; i++) if (world->thing[i].type == ENT_DONE) return;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type != ENT_GATE || far_apart(t->pos, you[0].pos) <= far) continue;
    far = far_apart(t->pos, you[0].pos);
    for (int a = 0; a < 3; a++) goal_at[a] = t->pos[a];
    goal_near = 2 * ONE_M;
  }
  if (goal_near) printf("seek: %s has no ENT_DONE; its end is taken to be the gate at %.1f %.1f %.1f\n", name, metres(goal_at[0]), metres(goal_at[1]), metres(goal_at[2]));
  else printf("seek: %s has neither an ENT_DONE nor a gate: there is no end to be found, only trouble\n", name);
}

/* The marks of the solution that lies next to the level. */
static void load_solution(void){
  char path[512];
  int n = strlen(level_path);
  if (n < 5 || n > 500) return;
  sprintf(path, "%s", level_path);
  sprintf(path + n - 4, ".dem");
  tape_ticks = tape_load(path);
  if (tape_ticks < 0) return;
  struct Deed d = {DEED_TAPE, 0, {0, 0, 0}};
  load_again();
  act_watch = write_diary;
  act(&d, tape_ticks);
  act_watch = 0;
  int good = goal_reached();
  if (good) for (int i = 0; i < 4; i++) needs[i] = diary[i];
  if (!good){
    printf("seek: the recorded solution %s does not reach the end\n", path);
    tape_ticks = -1;
  } else if (nmarks < 0){
    for (int i = 0; i < 4; i++) marks[i] = world->fired_events[i];
    /* Those from 10 to 39 are there for this; without any, whatever is raised. */
    unsigned meant[4] = {marks[0] & 0xFFFFFC00u, marks[1] & 0xFFu, 0, 0};
    if (bits(meant)) for (int i = 0; i < 4; i++) marks[i] = meant[i];
    nmarks = bits(marks);
    printf("  marks of %s (%.1f s, %d cuts):", path, world->time / 60.0, opened);
    print_marks(marks, marks);
    printf("\n");
  }
  if (good) note_order(right_order);
  load_again();
}

/* Go on from kept situations as the first time, or say so. */
static int test_states(int times){
  static int kept[STATE_WORDS];
  int bad = 0;
  int most = 0;
  double took = 0;
  act_watch = 0;
  for (int i = 0; i < times; i++){
    struct Deed deeds[MAX_PLAN];
    if (i % 50 == 0 || you[0].dead || goal_reached()) state_load(beginning);
    int n = plan(deeds);
    for (int k = 0; k < n; k++) act(&deeds[k], 30 + any(200));
    if (you[0].dead) continue;
    int words = state_save(kept);
    most = fx_max(most, words);
    unsigned sum = state_sum();
    n = plan(deeds);
    int limit = 20 + any(400);
    for (int k = 0; k < n; k++) act(&deeds[k], limit);
    unsigned first = state_sum();
    /* Something else, to leave traces everywhere. */
    struct Deed other[MAX_PLAN];
    int m = plan(other);
    for (int k = 0; k < m; k++) act(&other[k], 300);
    double t = now();
    state_load(kept);
    took += now() - t;
    if (state_sum() != sum){ bad++; continue; }
    for (int k = 0; k < n; k++) act(&deeds[k], limit);
    if (state_sum() != first) bad++;
  }
  printf("%s: %d situations kept and returned to, %d went on in another way; at most %d words, %.1f us to return\n", name, times, bad, most, took * 1e6 / times);
  return bad ? 3 : 0;
}

/* How to call it; returns the exit status for that. */
static int usage(void){
  printf("usage: seek LEVEL [-t seconds] [-j processes] [-s seed] [-o dir] [-m marks] [-d] [-g x,y,z,r] [-e event] [-n plays] [-M megabytes] [-q] [-v] [-p file.dem] [-test n]\n"
    "tools/host/seek.c explains it\n");
  return 3;
}

/* Read the options, explore the region and report the ways to its end. */
int main(int argc, char** argv){
  const char* tape = 0;
  int tests = 0;
  for (int i = 1; i < argc; i++){
    char* more = i + 1 < argc ? argv[i+1] : 0;
    if (!strcmp(argv[i], "-d")) follow = 1;
    else if (!strcmp(argv[i], "-q")) quiet = 1;
    else if (!strcmp(argv[i], "-v")) verbose = 1;
    else if (argv[i][0] != '-'){ if (level_path) return usage(); level_path = argv[i]; }
    else if (!more) return usage();
    else {
      i++;
      if (!strcmp(argv[i-1], "-t")) seconds = fx_max(atoi(more), 1);
      else if (!strcmp(argv[i-1], "-j")) processes = fx_clamp(atoi(more), 1, 4);
      else if (!strcmp(argv[i-1], "-n")) plays_each = atoi(more);
      else if (!strcmp(argv[i-1], "-s")) first_seed = atoi(more);
      else if (!strcmp(argv[i-1], "-o")) out_dir = more;
      else if (!strcmp(argv[i-1], "-M")) megabytes = fx_clamp(atoi(more), 200, 1400);
      else if (!strcmp(argv[i-1], "-p")) tape = more;
      else if (!strcmp(argv[i-1], "-e")) goal_event = atoi(more);
      else if (!strcmp(argv[i-1], "-test")) tests = atoi(more);
      else if (!strcmp(argv[i-1], "-g")){
        float v[4] = {0, 0, 0, 1};
        if (sscanf(more, "%f,%f,%f,%f", v, v + 1, v + 2, v + 3) < 3) return usage();
        for (int a = 0; a < 3; a++) goal_at[a] = v[a] * 65536;
        goal_near = v[3] * 65536;
      } else if (!strcmp(argv[i-1], "-m")){
        nmarks = 0;
        given = 1;
        for (char* p = more; p; p = strchr(p, ',') ? strchr(p, ',') + 1 : 0){
          int e = atoi(p);
          if (e > 0 && e < 128){ marks[e >> 5] |= 1u << (e & 31); nmarks++; }
        }
      } else return usage();
    }
  }
  if (!level_path) return usage();
  char* from = level_path;
  for (char* p = level_path; *p; p++) if (*p == '/') from = p + 1;
  sprintf(name, "%.100s", from);
  if (strchr(name, '.')) *strchr(name, '.') = 0;
  if (stage_init(out_dir != 0) || stage_load(level_path)) return 3;
  act_input.buttons = -1;            /* as world_enter leaves it: what is held does not count */
  if (!goal_near && !goal_event) find_goal();
  if (tape){
    begin_diary();
    int ticks = tape_load(tape);
    if (ticks < 0){ printf("seek: cannot read the recording %s\n", tape); return 3; }
    char path[512];
    sprintf(path, "%s/%s", out_dir ? out_dir : ".", name);
    tell_tape(ticks, path, out_dir != 0);
    return goal_reached() ? 0 : 1;
  }
  printf("%s: %s\n", name, (char*)slots[0].h->title);
  begin_diary();
  state_begin();
  state_save(beginning);
  tell_begin(beginning);
  map_begin();
  plan_begin();
  make_roots();
  rng = first_seed * 2654435769u | 1;

  report = mmap(0, MAX_REPORTS * sizeof(struct Report), 3, 0x21, -1, 0);         /* readable and writable; shared, anonymous */
  all = mmap(0, sizeof(struct Shared), 3, 0x21, -1, 0);
  unsigned rest = (unsigned)megabytes * 1048576u - sizeof(struct Shared) - MAX_REPORTS * sizeof(struct Report);
  if ((int)all == -1 || (int)report == -1){ printf("seek: no memory for %d bytes\n", (int)sizeof(struct Shared)); return 3; }
  all->max_nodes = fx_min(rest / 6 / sizeof(struct Moment), CELL_SLOTS / 4 * 3);
  all->room_words = rest / 6 * 5 / 4;
  node = mmap(0, all->max_nodes * sizeof(struct Moment), 3, 0x21, -1, 0);
  room = mmap(0, all->room_words * 4u, 3, 0x21, -1, 0);
  if ((int)node == -1 || (int)room == -1){ printf("seek: no memory for an archive of %d MB; -M asks for less\n", megabytes); return 3; }
  all->nspots = 1;                   /* spot 0 is the end */
  if (tests){
    int status = test_states(tests);
    fflush(0);
    return status;
  }
  load_solution();
  if (nmarks > 0 && !quiet) for (int e = 1; e < 128; e++) if (marks[e >> 5] >> (e & 31) & 1) print_mark(e);

  /* The first node. */
  struct Digest v;
  struct Step none = {{DEED_NONE, 0, {0, 0, 0}}, 0};
  load_again();
  digest(&v);
  base = -1;
  doing = none.deed;
  last_spot = spot_number(&v);
  file(&v, last_spot);
  base = 0;
  if (follow && tape_ticks > 0) follow_tape();
  else if (follow) printf("seek: there is no recorded solution to follow\n");

  int pid[4];
  nice(15);                          /* others work on this machine, too */
  double start = now();
  all->start = start;
  fflush(0);
  for (int j = 0; j < processes; j++){
    pid[j] = fork();
    if (pid[j] == 0){
      work(j, start + seconds);
      fflush(0);
      _exit(0);
    }
    if (pid[j] < 0){ printf("seek: cannot start process %d\n", j); return 3; }
  }
  int bad = collect(pid, processes);
  double took = now() - start;
  printf("  %.0f s, %d plays, %.1f million ticks, %d nodes, %d kinds, %d MB kept%s\n", took, all->plays, all->ticks / 1000.0, all->nnodes, all->nkinds, all->used / 262144, all->full ? " (the archive was full: more memory or less time)" : "");
  if (bad){
    tell_troubles();
    return 3;
  }
  int status = 1;
  if (!all->nways) printf("  NOT SOLVED\n");
  else {
    prepare_all();
    printf("  reached the end %d times, first after %.0f s of looking\n", all->found, all->first_way);
    status = tell_all() ? 2 : 0;
  }
  if (!quiet){
    tell_dead_ends();
    tell_troubles();
  }
  printf("%s: %s\n", name, status == 0 ? "SOLVED, no shortcut found" : status == 2 ? "SOLVED, WITH SHORTCUTS" : "NOT SOLVED");
  return status;
}
