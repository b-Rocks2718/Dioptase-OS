/* The shapes of boxes, machinery and passages, and the sparks that fly about.
 * Nothing here affects the game. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "parts.h"
#include "models.h"
#include "shape.h"
#include "things.h"
#include "props.h"

/* Light on each thing, following the room's with a little delay so that a moving
 * box does not flicker from cell to cell; sixteenths. */
static int thing_light[SLOTS][MAX_THINGS][6][3];
static int light_known[SLOTS][MAX_THINGS];

/* How far each thing has come to what its signals ask for, 0..65536, where the
 * game itself does not care: hanging weights, lights, props. For snow, how far
 * it has fallen. */
static int mood[SLOTS][MAX_THINGS];

/* A speck of light that flies and fades. */
struct Spark {
  int pos[3];
  int vel[3];
  int life;                          /* ticks left, 0 free */
  int full;
  int color;
  int half;                          /* size */
  int heavy;                         /* falls, the other way than `up` */
  int up;
};
#define MAX_SPARKS 160
static struct Spark sparks[MAX_SPARKS];
static int next_spark;
static unsigned seed = 77773;

/* The player's two ends, the building's, and forks: what their rims shine like,
 * the innermost line of them, and two steps of the light around. */
#define RIMS 4
static int rim_color[RIMS] = {COLOR_TEAL, COLOR_AMBER, COLOR_PALE, COLOR_ROSE};
static int rim_bright[RIMS] = {0xEF9, 0x8EF, 0xFFF, 0xDCF};
static int rim_glow[RIMS] = {0x561, 0x037, 0x432, 0x427};
static int rim_faint[RIMS] = {0x230, 0x013, 0x211, 0x213};

int things_voices[4];
int soul_color[SOULS] = {COLOR_TEAL, 0x6AF, 0x4E6, 0xFDA, 0x5DF};

/* What a door is made of, by p0: the picture of a leaf and of its edge. */
#define DOORS 5
static int door_pic[DOORS] = {PIC_DOOR, PIC_HOTEL_DOOR, PIC_WHEEL_DOOR, PIC_STATION_DOOR, PIC_KERNEL_DOOR};
static int door_side[DOORS] = {0x666, 0x247, 0xCCC, 0x454, 0x666};

void things_forget(int slot){
  for (int i = 0; i < MAX_THINGS; i++){
    light_known[slot][i] = 0;
    mood[slot][i] = 0;
  }
  for (int i = 0; i < MAX_SPARKS; i++) if (SLOT_OF(sparks[i].pos[0]) == slot) sparks[i].life = 0;
}

void things_reset(void){
  for (int k = 0; k < SLOTS; k++) things_forget(k);
  for (int i = 0; i < MAX_SPARKS; i++) sparks[i].life = 0;
}

/* A random number in -n..n. */
static int jitter(int n){
  return (int)(fx_rand(&seed) % (unsigned)(2*n + 1)) - n;
}

/* A new spark at p with a speed; the oldest one goes. */
static struct Spark* spark(int* p, int* v, int life, int half, int color, int heavy, int up){
  struct Spark* s = &sparks[next_spark];
  next_spark = (next_spark + 1) % MAX_SPARKS;
  for (int a = 0; a < 3; a++){
    s->pos[a] = p[a];
    s->vel[a] = v[a];
  }
  s->life = life;
  s->full = life;
  s->half = half;
  s->color = color;
  s->heavy = heavy;
  s->up = up;
  return s;
}

void sparks_burst(int* pos, int n, int dir, int color){
  while (n-- > 0){
    int v[3];
    for (int a = 0; a < 3; a++) v[a] = jitter(1800);
    if (dir >= 0) v[dir >> 1] = (dir & 1) ? -fx_abs(v[dir >> 1]) - 900 : fx_abs(v[dir >> 1]) + 900;
    spark(pos, v, 18 + jitter(10), CM(2), color, 60, you[eyes].up);
  }
}

/* Whether a thing is one of the small ones that a draught takes along: p3 seconds
 * long, p2 (metres) towards dir. */
static int goes(struct Thing* t){ return t->type == ENT_PROP && t->def->p[0] && t->def->p[3]; }

/* Where such a thing is, if its journey has come as far as `mood`: it hovers as long
 * as nothing has any weight, and falls p4 deep when that comes back. */
static void go_along(struct Thing* t, int mood, int* at){
  int m2 = fx_mul16(mood, mood);
  int way = fx_mul16(t->def->p[2], 3*m2 - 2*fx_mul16(m2, mood));
  int bob = fx_sin(world->time * 170 + t->def->pos[2]) >> 17;        /* 12 cm */
  for (int a = 0; a < 3; a++) at[a] = t->def->pos[a];
  step_along(at, t->def->dir, way + (CM(35) + bob) * world->hush / HUSH_FULL);
  if (mood == 65536) at[2] -= t->def->p[4] * (HUSH_FULL - world->hush) / HUSH_FULL;
}

/* A place somewhere in the space of a thing. */
static void somewhere(struct Thing* t, int* p){
  for (int a = 0; a < 3; a++) p[a] = ((t->lo[a] + t->hi[a]) >> 1) + jitter((t->hi[a] - t->lo[a]) >> 1);
}

/* Motes drifting along machinery that is running, where the player is. */
static void emit_motes(void){
  int p[3];
  int v[3];
  for (int k = 0; k < END_PLAYER; k++){
    struct Cleft* c = &cleft[k];
    if (!c->open || (world->time & 3)) continue;
    /* From the rim, along the wall and off it. */
    int side = jitter(c->half_w);
    int high = jitter(c->half_h);
    if (fx_rand(&seed) & 1) side = side < 0 ? -c->half_w : c->half_w;
    else high = high < 0 ? -c->half_h : c->half_h;
    for (int a = 0; a < 3; a++){
      p[a] = c->pos[a];
      v[a] = sized(jitter(120), c->size);
    }
    step_along(p, c->right, side);
    step_along(p, c->up, high);
    step_along(p, c->dir ^ 1, sized(1500, c->size));
    v[c->dir >> 1] = 0;
    step_along(v, c->dir ^ 1, sized(300, c->size));
    spark(p, v, 40, sized(CM(1), c->size), rim_color[k], 0, 4);
  }
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    for (int a = 0; a < 3; a++) v[a] = 0;
    if (t->type == ENT_DONE && !t->def->p[0] && !t->def->p[1] && !(world->time & 1)){
      somewhere(t, p);
      p[2] = t->pos[2] + 2000;
      v[2] = 900 + jitter(400);
      spark(p, v, 70, CM(1), 0xCD8, 0, 4);
    }
    if (t->type == ENT_BOX && t->home > 20 && !t->solid && !t->def->p[2]){
      /* A dissolving box falls apart into bits. */
      for (int k = 0; k < 4; k++){
        for (int a = 0; a < 3; a++) v[a] = jitter(300);
        somewhere(t, p);
        step_along(v, t->up, 250);
        spark(p, v, 26, sized(CM(3), t->size), (k & 1) ? 0xBE2 : 0xCCC, 0, 4);
      }
    }
    if (((t->type == ENT_SOUL && present(t->def)) || (t->type == ENT_CALL && !t->home)) && !t->held && !(world->time % 5)){
      for (int a = 0; a < 3; a++){
        p[a] = t->pos[a] + jitter(CM(10));
        v[a] = jitter(260);
      }
      spark(p, v, 50, CM(1), soul_color[t->type == ENT_CALL ? 4 : t->def->p[5] % SOULS], 0, 4);
    }
    if (t->type == ENT_CALL && !t->held){
      /* It is fast: while it flies it leaves its way behind it for two seconds. When
       * it is lost, a trail runs back from there to where it comes from. */
      int back = t->home > 1 ? fx_div16(BOX_RETURN - t->home, BOX_RETURN) : 0;
      if (!t->home || t->home > 1){
        for (int a = 0; a < 3; a++){
          v[a] = 0;
          p[a] = t->pos[a] + fx_mul16(t->def->pos[a] - t->pos[a], back) + (back ? jitter(CM(3)) : 0);
        }
        spark(p, v, back ? 40 : 120, CM(2), soul_color[4], 0, 4);
      }
    }
    if (t->type == ENT_JOIN && t->on){
      somewhere(t, p);
      step_along(v, t->up, 600);
      spark(p, v, 40, CM(1), COLOR_ROSE, 0, 4);
    }
  }
  /* Where a beam ends. */
  for (int i = 0; i < world->nbeams; i++){
    struct Beam* b = &world->beam[i];
    if (b->kind != ENT_EMITTER || (i + 1 < world->nbeams && world->beam[i+1].source == b->source)) continue;
    for (int a = 0; a < 3; a++) v[a] = jitter(700);
    v[b->dir >> 1] = (b->dir & 1) ? 900 : -900;
    spark(b->to, v, 12, CM(1), world->thing[b->source].def->p[1] ? 0x7DA : 0x48F, 80, 4);
  }
}

/* Snow and dust fall by this much a tick. */
#define SNOW_SPEED 900

/* What has happened in the last tick, in sparks. */
static void answer_cues(void){
  for (int i = 0; i < ncues; i++){
    struct Cue* c = &cues[i];
    int color = rim_color[you[eyes].last_fired];
    /* A shot throws sparks where it ends: many where nothing opened. */
    if (c->what == CUE_FIZZLE) sparks_burst(shot, 16, shot_dir, color);
    else if (c->what == CUE_OPEN) sparks_burst(shot, 9, shot_dir, color);
    else if (c->what == CUE_DENIED) sparks_burst(c->at, 14, -1, 0xCCC);
    else if (c->what == CUE_FLUSH) sparks_burst(c->at, 12, you[eyes].up, 0xFB8);
    else if (c->what == CUE_FORK || c->what == CUE_JOIN) sparks_burst(c->at, 24, -1, COLOR_ROSE);
    else if (c->what == CUE_LET_GO || c->what == CUE_HELD) sparks_burst(c->at, 8, -1, 0xFEC);
  }
}

void things_tick(void){
  struct World* was = world;
  for (int i = 0; i < MAX_SPARKS; i++){
    struct Spark* s = &sparks[i];
    if (!s->life) continue;
    s->life--;
    for (int a = 0; a < 3; a++) s->pos[a] += s->vel[a];
    if (s->heavy) step_along(s->vel, s->up, -s->heavy);
  }
  emit_motes();
  answer_cues();
  for (int k = 0; k < SLOTS; k++){
    if (!slots[k].nx) continue;
    world = &worlds[k];
    for (int i = 0; i < world->nthings; i++){
      struct Thing* t = &world->thing[i];
      int* m = &mood[k][i];
      if (t->type == ENT_MOTES){
        if (driven(t->def)) *m = (*m + SNOW_SPEED) & 0xFFFFFFF;
      } else if (t->type == ENT_PROP || t->type == ENT_PLUMB || t->type == ENT_SOUL || t->type == ENT_CALL){
        /* Lights that wait for their signal to move are seen waiting only if
         * the level says while what. */
        int seen = t->type == ENT_SOUL && t->def->p[6] > 1 ? present(t->def) : driven(t->def);
        int goal = seen ? 65536 : 0;
        /* A crystal that has nothing to do still has a little life; the first
         * of them, which does the talking, more. */
        if (t->type == ENT_PROP && t->def->p[0] == 0 && !goal) goal = t->def->p[2] ? 9000 : 42000;
        /* What nobody has seen yet need not change slowly. */
        int step = light_known[k][i] ? (goal - *m) / 40 : 0;
        if (step && goes(t)) step = fx_clamp(goal - *m, -65536, 65536 / 60 / t->def->p[3]);
        *m = step ? *m + step : goal;
      }
    }
  }
  world = was;
}

/* ---- machinery ---- */

/* What the machines of the region that is being drawn look like: 0 for those of
 * IDLE, otherwise the number of a realm. */
static int style;

static struct Place origin;          /* the world's own axes, metres and middle */

/* The extent of a thing, which its shape does not leave by more than `more`. */
static void draw_within(struct Thing* t, int more, int light[][3]){
  shape_draw(t->lo, t->hi, more, light, t->size, 0, 0);
}

/* What somebody carries is in their way: it takes up half of what they see. To
 * themselves the light of the tool shows only its edges. */
static void draw_edges(struct Thing* t, int light[][3], int* lo, int* hi, struct Place* p){
  int half = CUBE_HALF;
  int w = CM(2);
  shape_new();
  shape_group(p);
  int lamp = SKIN_LAMP(you[eyes].last_fired ? COLOR_AMBER : COLOR_TEAL);
  for (int a = 0; a < 3; a++) for (int k = 0; k < 4; k++){
    int from[3];
    int to[3];
    int e = (a + 1) % 3;
    int f = (a + 2) % 3;
    from[a] = w - half;
    to[a] = half - w;
    from[e] = k & 1 ? half - w : -half;
    from[f] = k & 2 ? half - w : -half;
    to[e] = from[e] + w;
    to[f] = from[f] + w;
    shape_part(from[0], from[1], from[2], to[0], to[1], to[2], lamp);
  }
  shape_part(-half, -half, -half, half, half, half, SKIN_GLOW(0x111));
  if (t->def->p[0] == 1){
    /* A prism has a front. */
    struct Part* q = shape_part(half - w, -half / 2, -half / 2, half, half / 2, half / 2, SKIN_FLAT(0x565));
    q->skin[0] = PIC_PRISM_FRONT | (t->on ? SKIN_SHINE : 0);
  }
  shape_draw_first(lo, hi, 0, light);
}

/* Something to be carried, with its shadow: a crate in the style of the place,
 * a prism, or a cube with a word on it. */
static void draw_box(int i, struct Thing* t, int light[][3]){
  struct Place p;
  int lo[3];
  int hi[3];
  int foot[3];
  int half = CUBE_HALF;
  if (t->home) return;
  place_stand(&p, t->pos, t->top, t->yaw, t->size);
  shape_group(&p);
  int prism = t->def->p[0] == 1;
  int on = t->ground >= 0 && t->ground < ON_YOU && world->thing[t->ground].type == ENT_PLATE && world->thing[t->ground].on;
  int skin = prism ? PIC_PRISM : (style ? PIC_BOX_HOTEL + (style - 1) * 2 : PIC_CUBE) + (on || holder_of(i) >= 0);
  /* One with a number on it. */
  if (t->def->p[3]) skin = PIC_WORD_0 + (t->def->p[3] - 1) * 2 + (on || holder_of(i) >= 0 ? 1 | SKIN_SHINE : 0);
  if (prism && t->on) skin |= SKIN_SHINE;
  struct Part* q = shape_part(-half, -half, -half, half, half, half, skin);
  if (prism) q->skin[0] = PIC_PRISM_FRONT | (t->on ? SKIN_SHINE : 0);
  /* Turned boxes reach a little further. */
  int more = (t->yaw & 16383) ? sized(CM(16), t->size) : 0;
  for (int a = 0; a < 3; a++){
    lo[a] = t->lo[a] - (a == (t->top >> 1) ? 0 : more);
    hi[a] = t->hi[a] + (a == (t->top >> 1) ? 0 : more);
    foot[a] = t->pos[a];
  }
  /* A small one is in nobody's way, and its number may matter. */
  int through = holder_of(i) == eyes && t->size >= you[eyes].size && !t->def->p[3];
  if (through) shape_only(~1);
  shape_draw(lo, hi, 0, light, t->size, 0, 0);
  shape_only(-1);
  if (through) draw_edges(t, light, lo, hi, &p);
  step_along(foot, t->up, -sized(half, t->size));
  shape_shadow(foot, t->up, t->size, half);
}

/* Two leaves that draw apart, and a lamp over them: amber when locked. */
static void draw_door(int i, struct Thing* t, int light[][3]){
  struct Place p;
  int at[3];
  int a = door_axis(i);
  /* It is as thick as the thinner of the other two, and as high as the last. */
  int o = a == 0 ? 1 : 0;
  int h = 3 - a - o;
  if (t->hi[o] - t->lo[o] > t->hi[h] - t->lo[h]){
    o = h;
    h = 3 - a - o;
  }
  int up = h == (t->up >> 1) ? t->up : h * 2;
  for (int k = 0; k < 3; k++) at[k] = (t->lo[k] + t->hi[k]) >> 1;
  at[h] = (up & 1) ? t->hi[h] : t->lo[h];
  place_axes(&p, at, a * 2, up, 0);
  shape_group(&p);
  int half = (t->hi[a] - t->lo[a]) >> 1;
  int high = t->hi[h] - t->lo[h];
  int gone = fx_mul16(half, t->phase);
  int kind = t->def->p[0] > 0 && t->def->p[0] < DOORS ? t->def->p[0] : style;
  int pic = door_pic[kind] + 1;                  /* that of its edge comes next */
  int thick = fx_min((t->hi[o] - t->lo[o]) >> 1, CM(11));
  /* Quite open, their edges would lie in the walls they have gone into. */
  if (gone < half) for (int k = 0; k < 2; k++){
    struct Part* q = shape_part(k ? gone : -half - gone, -thick, 0, k ? half + gone : -gone, thick, high, pic);
    /* The edge belongs in the middle: at the high end of the lower leaf. */
    q->skin[2] = pic | (k ? 0 : SKIN_FLIP);
    q->skin[3] = pic | (k ? SKIN_FLIP : 0);
    q->skin[0] = SKIN_FLAT(door_side[kind]);
    q->skin[1] = q->skin[0];
    q->skin[4] = q->skin[0];
    q->skin[5] = q->skin[0];
  }
  int lamp = fx_min(half / 5, CM(8));            /* small doors have small ones */
  shape_part(-lamp * 5, -thick - lamp / 2, high - lamp, lamp * 5, thick + lamp / 2, high - lamp / 4, SKIN_LAMP(t->on ? COLOR_TEAL : COLOR_AMBER));
  draw_within(t, gone + CM(16), light);
}

/* A flat machine on the floor that can be pressed. */
static void draw_plate(struct Thing* t, int light[][3]){
  struct Place p;
  int u = t->up >> 1;
  place_stand(&p, t->pos, t->up, 0, t->size);
  shape_group(&p);
  shape_part(-CM(50), -CM(50), 0, CM(50), CM(50), CM(3), SKIN_FLAT(0x333));
  int high = sized((t->up & 1) ? t->pos[u] - t->lo[u] : t->hi[u] - t->pos[u], -t->size);
  struct Part* q = shape_part(-CM(45), -CM(45), CM(3), CM(45), CM(45), high, SKIN_FLAT(0x777));
  q->skin[4] = ((style ? PIC_PLATE_HOTEL + (style - 1) * 2 : PIC_PLATE) + t->on) | (t->on ? SKIN_SHINE : 0);
  draw_within(t, sized(CM(6), t->size), light);
}

static int pedestal[4] = {PROP_PEDESTAL_HOTEL, PROP_PEDESTAL_WHEEL, PROP_PEDESTAL_STATION, PROP_PEDESTAL_KERNEL};

/* A button on a post, or what serves for one in the other places. */
static void draw_pedestal(struct Thing* t, int light[][3]){
  struct Place p;
  if (style){
    prop_show(pedestal[style-1], t, t->def->p[1] * 182, light, t->phase);
    return;
  }
  place_stand(&p, t->pos, t->up, 0, t->size);
  shape_group(&p);
  shape_part(-CM(15), -CM(15), 0, CM(15), CM(15), CM(4), SKIN_FLAT(0x444));
  shape_part(-CM(9), -CM(9), CM(4), CM(9), CM(9), CM(96), PIC_METAL);
  shape_part(-CM(14), -CM(14), CM(96), CM(14), CM(14), CM(102), SKIN_FLAT(0xBBB));
  int high = CM(108) - fx_mul16(CM(4), t->phase);
  shape_part(-CM(8), -CM(8), CM(102), CM(8), CM(8), high, SKIN_LAMP(t->on ? COLOR_TEAL : 0x23E));
  draw_within(t, sized(CM(5), t->size), light);
}

/* Room of `more` around a machine that is fixed to a wall. */
static void draw_around(struct Thing* t, int more, int light[][3]){
  int lo[3];
  int hi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - more;
    hi[a] = t->pos[a] + more;
  }
  shape_draw(lo, hi, CM(3), light, 0, 0, 0);
}

/* The source or target of a beam on a wall. */
static void draw_eyepiece(struct Thing* t, int light[][3], int pic){
  struct Place p;
  int dir = t->def->dir;
  place_axes(&p, t->pos, dir, (dir >> 1) == 2 ? 0 : 4, 0);
  shape_group(&p);
  shape_part(0, -CM(42), -CM(42), CM(6), CM(42), CM(42), SKIN_FLAT(0x444));
  struct Part* q = shape_part(CM(6), -CM(36), -CM(36), CM(16), CM(36), CM(36), SKIN_FLAT(0x888));
  q->skin[0] = pic;
  draw_around(t, CM(40), light);
}

/* The slot that a bridge of light comes out of. */
static void draw_bus_source(struct Thing* t, int light[][3]){
  struct Place p;
  place_axes(&p, t->pos, t->def->dir, t->up, 0);
  shape_group(&p);
  shape_part(0, -CM(62), -CM(16), CM(14), CM(62), CM(10), SKIN_FLAT(0x666));
  shape_part(CM(14), -CM(50), -CM(6), CM(16), CM(50), 0, SKIN_LAMP(t->on ? 0xFD6 : 0x532));
  draw_around(t, CM(60), light);
}

/* A platform that moves between two places, with arrows for where it goes. */
static void draw_lift(struct Thing* t, int light[][3]){
  struct Place p;
  int lo[3];
  int hi[3];
  int* axes = up_axes[t->up];
  int hx = t->def->size[axes[0]] >> 1;
  int hy = t->def->size[axes[1]] >> 1;
  int u = t->up >> 1;
  place_stand(&p, t->pos, t->up, 0, 0);
  shape_group(&p);
  struct Part* q = shape_part(-hx, -hy, -CM(20), hx, hy, 0, SKIN_FLAT(0x555));
  q->skin[4] = style ? PIC_LIFT_HOTEL + style - 1 : PIC_LIFT;
  shape_part(-hx - 600, -hy - 600, -CM(9), hx + 600, hy + 600, -CM(5), SKIN_LAMP(t->phase == 65536 ? COLOR_TEAL : COLOR_AMBER));
  for (int a = 0; a < 3; a++){
    lo[a] = t->lo[a];
    hi[a] = t->hi[a];
  }
  /* The column that carries it, if it goes straight up. */
  int s = (t->up & 1) ? -1 : 1;
  int high = s * t->pos[u] - fx_min(s * t->def->pos[u], s * t->def->p[u]);
  if (t->def->p[axes[0]] == t->def->pos[axes[0]] && t->def->p[axes[1]] == t->def->pos[axes[1]] && high > CM(4)){
    struct Part* c = shape_part(-CM(18), -CM(18), -high - CM(20), CM(18), CM(18), -CM(20), PIC_METAL);
    c->skin[4] = SKIN_NONE;
    c->skin[5] = SKIN_NONE;
    if (s > 0) lo[u] -= high;
    else hi[u] += high;
  }
  shape_draw(lo, hi, CM(1), light, 0, 0, 0);
}

/* A plate in the floor that throws whoever steps on it. */
static void draw_pad(struct Thing* t, int light[][3]){
  struct Place p;
  int d[3];
  int to[3];
  /* Its chevrons point where it throws. */
  for (int a = 0; a < 3; a++) d[a] = t->def->p[a] - t->pos[a];
  to_frame(t->up, d, to);
  int yaw = fx_abs(to[0]) > fx_abs(to[1]) ? (to[0] > 0 ? -16384 : 16384) : (to[1] > 0 ? 0 : 32768);
  place_stand(&p, t->pos, t->up, yaw, t->size);
  shape_group(&p);
  int up = t->timer > 0 ? t->timer * 600 : 0;
  struct Part* q = shape_part(-CM(45), -CM(45), 0, CM(45), CM(45), CM(6) + up, SKIN_FLAT(0x555));
  q->skin[4] = (PIC_PAD + (t->on ? (world->time >> 3) % 3 : 3)) | SKIN_SHINE;
  draw_within(t, sized(CM(6) + up, t->size), light);
}

/* The cleaver, waiting to be picked up; or, with p0 of 1 or 2, one of its two
 * stones. */
static void draw_pickup(struct Thing* t, int light[][3]){
  struct Place p;
  int at[3];
  int lo[3];
  int hi[3];
  int bits = t->def->p[0] ? t->def->p[0] : 3;
  int color = bits == 1 || (bits == 3 && ((world->time >> 5) & 1)) ? COLOR_TEAL : COLOR_AMBER;
  if (bits > 3) return;                          /* a keepsake: a prop stands for it */
  for (int a = 0; a < 3; a++) at[a] = t->pos[a];
  step_along(at, t->up, CM(110) + fx_sin(world->time * 400) / 200000);
  place_stand(&p, at, t->up, world->time * 220, 0);
  shape_group(&p);
  if (bits == 3){
    /* Forward, left, up. */
    shape_part(-CM(13), -CM(5), -CM(6), CM(3), CM(5), CM(5), SKIN_FLAT(0x333));
    shape_part(CM(3), -CM(6), -CM(5), CM(29), CM(6), CM(6), SKIN_FLAT(0xEEE));
    shape_part(CM(5), -CM(6), CM(6), CM(23), CM(6), CM(8), SKIN_FLAT(0x444));
    shape_part(CM(29), -CM(5), -CM(4), CM(34), CM(5), CM(5), SKIN_FLAT(0x555));
    shape_part(CM(34), -CM(3), CM(5), CM(52), CM(3), CM(9), SKIN_FLAT(0xCCC));
    shape_part(CM(34), -CM(3), -CM(8), CM(52), CM(3), -CM(4), SKIN_FLAT(0xCCC));
    shape_part(CM(34), -CM(3), -CM(1), CM(44), CM(3), CM(3), SKIN_LAMP(color));
    shape_part(CM(9), -CM(3), CM(8), CM(12), CM(3), CM(9), SKIN_LAMP(COLOR_TEAL));
    shape_part(CM(16), -CM(3), CM(8), CM(19), CM(3), CM(9), SKIN_LAMP(COLOR_AMBER));
  } else {
    shape_part(-CM(6), -CM(6), -CM(10), CM(6), CM(6), CM(10), SKIN_LAMP(color));
    shape_part(-CM(4), -CM(4), -CM(14), CM(4), CM(4), CM(14), SKIN_LAMP(color));
    shape_halo(at, CM(45), color >> 1 & 0x777);
  }
  for (int a = 0; a < 3; a++){
    lo[a] = at[a] - CM(49);
    hi[a] = at[a] + CM(49);
  }
  shape_draw(lo, hi, CM(12), light, 0, 0, 0);
}

/* What one sits on, by p7: a slab, and the furniture of the four other places. */
#define BENCHES 5
static int bench_seat[BENCHES] = {SKIN_FLAT(0xCCB), PIC_RED_CLOTH, PIC_ORANGE_CLOTH, PIC_WOOD, PIC_PALE_WOOD};
static int bench_legs[BENCHES] = {SKIN_FLAT(0x555), SKIN_FLAT(0x59D), SKIN_FLAT(0xCCC), SKIN_FLAT(0x333), SKIN_FLAT(0x444)};

/* A seat in the style of the place, unless the level has put a chair there. */
static void draw_bench(struct Thing* t, int light[][3]){
  struct Place p;
  if (t->def->p[6]) return;
  int n = t->size;
  int kind = t->def->p[7] > 0 && t->def->p[7] < BENCHES ? t->def->p[7] : style;
  int dir = t->def->dir;
  int across = 3 - (dir >> 1) - (t->up >> 1);
  int x = sized(t->hi[dir >> 1] - t->lo[dir >> 1], -n) >> 1;
  int y = sized(t->hi[across] - t->lo[across], -n) >> 1;
  int z = sized(t->hi[t->up >> 1] - t->lo[t->up >> 1], -n);
  int legs = bench_legs[kind];
  place_axes(&p, t->pos, dir, t->up, n);
  shape_group(&p);
  shape_part(-x, -y, CM(36), x, y, CM(45), bench_seat[kind]);
  if (z > CM(50)) shape_part(-x, -y, CM(50), -x + CM(7), y, z, bench_seat[kind]);
  for (int k = 0; k < 2; k++){
    int at = k ? y - CM(12) : -y + CM(6);
    shape_part(-x, at, 0, -x + CM(6), at + CM(6), fx_max(z - CM(4), CM(36)), legs);
    shape_part(x - CM(6), at, 0, x, at + CM(6), CM(36), legs);
  }
  draw_within(t, 0, light);
}

/* A weight on a wire that says which way is down in its space: p0 is how much
 * wire there is, none if 0. */
static void draw_plumb(int k, int i, struct Thing* t, int light[][3]){
  struct Place p;
  int lo[3];
  int hi[3];
  int at[3];
  int len = fx_mul16(t->def->p[0], mood[k][i]);
  int u = t->up >> 1;
  if (!t->def->p[0]) return;
  for (int a = 0; a < 3; a++) at[a] = (t->lo[a] + t->hi[a]) >> 1;
  at[u] = (t->up & 1) ? t->lo[u] : t->hi[u];
  place_stand(&p, at, t->up, world->time * 40, t->size);
  len = sized(len, -t->size);
  shape_group(&p);
  int steel = SKIN_FLAT(0x799);
  int brass = SKIN_FLAT(0x4AD);
  shape_part(-CM(20), -CM(20), -CM(8), CM(20), CM(20), 0, SKIN_FLAT(0x333));
  if (len > CM(8)) shape_part(-CM(1), -CM(1), -len, CM(1), CM(1), -CM(8), steel);
  shape_part(-CM(5), -CM(5), -len - CM(14), CM(5), CM(5), -len, steel);
  shape_part(-CM(16), -CM(16), -len - CM(38), CM(16), CM(16), -len - CM(14), brass);
  shape_part(-CM(11), -CM(11), -len - CM(52), CM(11), CM(11), -len - CM(38), brass);
  shape_part(-CM(6), -CM(6), -len - CM(64), CM(6), CM(6), -len - CM(52), brass);
  shape_part(-CM(2), -CM(2), -len - CM(74), CM(2), CM(2), -len - CM(64), steel);
  for (int a = 0; a < 3; a++){
    lo[a] = at[a] - sized(CM(23), t->size);
    hi[a] = at[a] + sized(CM(23), t->size);
  }
  if (t->up & 1){
    lo[u] = at[u];
    hi[u] = at[u] + sized(len + CM(74), t->size);
  } else {
    lo[u] = at[u] - sized(len + CM(74), t->size);
    hi[u] = at[u];
  }
  shape_draw(lo, hi, 0, light, t->size, 0, 0);
}

/* The light of a thread: a small bright body that turns, in a halo that breathes
 * with its voice. */
static void draw_soul(int k, int i, struct Thing* t){
  int none[6][3];
  int lo[3];
  int hi[3];
  int who = t->type == ENT_CALL ? 4 : t->def->p[5] % SOULS;
  int color = soul_color[who];
  int time = t->held ? 0 : world->time;
  int r = t->def->size[0] ? t->def->size[0] >> 1 : CM(9);
  int say = who < 4 ? things_voices[who] : 0;
  int breath = fx_sin(time * 220 + i * 9000) >> 25;        /* -32..32 */
  struct Place p;
  if (mood[k][i] < 2000) return;
  r = fx_mul16(r, mood[k][i]);
  place_stand(&p, t->pos, t->up, time * 300, t->size);
  shape_group(&p);
  shape_part(-r, -r, -r, r, r, r, SKIN_LAMP(color));
  shape_part(-r * 5 / 8, -r * 5 / 8, -r * 13 / 8, r * 5 / 8, r * 5 / 8, r * 13 / 8, SKIN_LAMP(color));
  shape_part(-r * 5 / 4, -r / 3, -r / 3, r * 5 / 4, r / 3, r / 3, SKIN_LAMP(0xFFF));
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - 2*r;
    hi[a] = t->pos[a] + 2*r;
    for (int d = 0; d < 6; d++) none[d][a] = 0;
  }
  shape_draw(lo, hi, 0, none, t->size, 0, 0);
  shape_halo(t->pos, r * (170 + breath + say / 2) / 32, color >> 1 & 0x777);
}

/* Specks in the air of a space, by p1: dust that wanders, or snow, which hangs
 * still unless it is driven. p2 is their colour, p3 their size in tenths of a
 * millimetre. */
static void draw_motes(int k, int i, struct Thing* t){
  int size[3];
  int color = t->def->p[2] ? t->def->p[2] : 0x888;
  int half = (t->def->p[3] ? t->def->p[3] : 80) * 65536 / 10000;
  int seen = 0;
  unsigned h = 12345 + i * 7919;
  for (int v = 0; v < MAX_VIEWS && !seen; v++) seen = seen_views[v].slot == k;
  for (int a = 0; a < 3; a++) size[a] = t->hi[a] - t->lo[a];
  for (int n = t->def->p[0]; n > 0; n--){
    int p[3];
    for (int a = 0; a < 3; a++){
      h = h * 1103515245 + 12345;
      p[a] = t->lo[a] + fx_mul16(size[a], (h >> 13) & 65535);
    }
    if (t->def->p[1] == 0){
      int far = world->time * 37 + n * 5000;
      p[0] += fx_sin(far) >> 17;
      p[1] += fx_cos(far * 3 / 4) >> 17;
      p[2] += fx_sin(far / 2) >> 16;
    } else if (t->def->p[1] == 2){
      /* Blown towards dir, and comes back in at the other side. */
      int a = t->def->dir >> 1;
      int way = (mood[k][i] / (6 + (n & 3)) * 8 + (p[a] - t->lo[a])) % size[a];
      if (!mood[k][i]) continue;
      p[a] = (t->def->dir & 1) ? t->hi[a] - 1 - way : t->lo[a] + way;
    } else {
      /* Falls, and comes back in at the top. */
      int fall = (mood[k][i] / (8 + (n & 3)) * 8 + (p[2] - t->lo[2])) % size[2];
      if (mood[k][i]) p[0] += fx_sin(world->time * 90 + n * 7000) >> 16;
      p[2] = t->hi[2] - 1 - fall;
    }
    model_spark(p, half, color);
  }
}

/* The way out: four posts of light that breathe. */
static void draw_done(struct Thing* t, int light[][3]){
  shape_group(&origin);
  int pulse = (fx_sin(world->time * 500) >> 28) + 5;         /* 1..9 */
  int glow = pulse | (pulse << 4) | ((pulse / 2 + 1) << 8);
  int r = CM(4);
  for (int k = 0; k < 4; k++){
    int x = (k & 1) ? t->hi[0] - CM(8) : t->lo[0] + CM(8);
    int y = (k & 2) ? t->hi[1] - CM(8) : t->lo[1] + CM(8);
    shape_part(x - r, y - r, t->lo[2], x + r, y + r, t->hi[2], SKIN_LAMP(0xDFC));
    shape_part(x - 3*r, y - 3*r, t->lo[2], x + 3*r, y + 3*r, t->hi[2], SKIN_GLOW(glow >> 1 & 0x777));
  }
  struct Part* q = shape_part(t->lo[0], t->lo[1], t->lo[2], t->hi[0], t->hi[1], t->lo[2] + CM(2), SKIN_NONE);
  q->skin[4] = SKIN_GLOW(glow);
  draw_within(t, CM(5), light);
}

static struct Frame* filled;         /* the picture that things_draw is at */

/* How far something in a slot is from the nearest eye that may see it, along one
 * axis, Q16; what is far away is drawn with fewer pieces. b: the box of the level
 * that it is, or 0 for a thing. In the inset everything is a quarter as large. */
#define NOT_SEEN 2147483647
static int distance_to(int slot, int* lo, int* hi, struct LevelBox* b){
  int best = NOT_SEEN;
  for (int v = 0; v < filled->nviews; v++){
    struct SeenView* sv = &seen_views[v];
    int d = 0;
    if (sv->slot != slot || (b && !(sv->box_bits[b->id >> 5] & (1 << (b->id & 31))))) continue;
    for (int a = 0; a < 3; a++) d = fx_max(d, fx_max(lo[a] - sv->eye.pos[a], sv->eye.pos[a] - hi[a]));
    best = fx_min(best, sv->small ? d * 4 : d);
  }
  return best;
}

/* From here on a thing is drawn with fewer pieces. */
#define THING_FAR (11 * ONE_M)
static int far_away(struct Thing* t){ return distance_to(SLOT_OF(t->pos[0]), t->lo, t->hi, 0) > THING_FAR; }

/* Where one of two waits for the other: a frame of light on the floor. And
 * where the other goes back: an arch, dark until somebody waits. */
static void draw_join(struct Thing* t, int light[][3]){
  struct Place p;
  int* axes = up_axes[t->up];
  int hx = (t->hi[axes[0]] - t->lo[axes[0]]) >> 1;
  int hy = (t->hi[axes[1]] - t->lo[axes[1]]) >> 1;
  int high = t->hi[t->up >> 1] - t->lo[t->up >> 1];
  int two = nyou > 1 || t->def->p[1];
  int arch = t->def->p[0];
  int open = arch ? two && driven(t->def) : t->on;
  int lamp = SKIN_LAMP(two && (open || !arch) ? COLOR_ROSE : 0x425);
  int glow = open ? 0x537 : (two ? 0x213 : 0x101);
  int w = CM(6);
  int far = arch && far_away(t);
  place_stand(&p, t->pos, t->up, 0, 0);
  shape_group(&p);
  if (!arch){
    shape_part(-hx, -hy, 0, hx, -hy + w, CM(2), lamp);
    shape_part(-hx, hy - w, 0, hx, hy, CM(2), lamp);
    shape_part(-hx, -hy + w, 0, -hx + w, hy - w, CM(2), lamp);
    shape_part(hx - w, -hy + w, 0, hx, hy - w, CM(2), lamp);
    struct Part* q = shape_part(-hx + w, -hy + w, 0, hx - w, hy - w, t->on ? CM(60) : CM(1), SKIN_GLOW(glow >> 1 & 0x777));
    q->skin[4] = SKIN_GLOW(glow);
    /* The number it waits for, to be read by whoever looks along dir. */
    struct Place on_floor;
    int dir = (t->def->dir >> 1) == (t->up >> 1) ? up_axes[t->up][1] * 2 : t->def->dir;
    place_axes(&on_floor, t->pos, t->up, dir, 0);
    shape_group(&on_floor);
    shape_number(two ? you[0].number : last_number + 1, fx_min(hx, hy) / 6, CM(2), t->on ? SKIN_LAMP(0xFFF) : lamp);
  } else {
    /* Its posts stand at the ends of the longer side. */
    int along = hx >= hy;
    for (int k = 0; k < 2; k++){
      int s = k ? 1 : -1;
      int cx = along ? s * (hx + w) : 0;
      int cy = along ? 0 : s * (hy + w);
      shape_part(cx - w, cy - w, 0, cx + w, cy + w, high + 2*w, far ? lamp : SKIN_FLAT(0xAAA));
      if (!far) shape_part(cx - w - 600, cy - w - 600, CM(20), cx + w + 600, cy + w + 600, high - CM(10), lamp);
    }
    shape_part(along ? -hx : -w, along ? -w : -hy, high, along ? hx : w, along ? w : hy, high + 2*w, SKIN_FLAT(0xAAA));
    if (open){
      /* A curtain of light, and brighter bands that rise in it. */
      shape_part(along ? -hx : -w / 2, along ? -w / 2 : -hy, 0, along ? hx : w / 2, along ? w / 2 : hy, high, SKIN_GLOW(glow));
      for (int k = 0; k < (far ? 1 : 3); k++){
        int up = ((world->time & 0xFFF) * CM(1) + k * high / 3) % (high - CM(8));
        shape_part(along ? -hx : -w, along ? -w : -hy, up, along ? hx : w, along ? w : hy, up + CM(8), SKIN_GLOW(0x426));
      }
    }
    /* And who leaves by it, on both sides. */
    for (int k = 0; k < 2; k++){
      struct Place sign;
      int at[3];
      int out = along ? up_axes[t->up][1] * 2 + k : up_axes[t->up][0] * 2 + k;
      for (int a = 0; a < 3; a++) at[a] = t->pos[a];
      step_along(at, t->up, high + 2*w + CM(16));
      place_axes(&sign, at, out, t->up, 0);
      shape_group(&sign);
      shape_number(0, CM(5), CM(3), open ? SKIN_LAMP(0xFFF) : lamp);
    }
  }
  draw_within(t, 3*w + CM(30), light);
}

#define WALL_BARS 6
/* The flush field: a sheet of streaming bits. One that is a wall for two has bars
 * of their colour in it while there are two. */
static void draw_field(struct Thing* t, int light[][3]){
  int lo[3];
  int hi[3];
  int a = 0;
  if (!t->on) return;
  shape_group(&origin);
  for (int i = 0; i < 3; i++){
    lo[i] = t->lo[i];
    hi[i] = t->hi[i];
    if (hi[i] - lo[i] < hi[a] - lo[a]) a = i;
  }
  int mid = (lo[a] + hi[a]) >> 1;
  int far = far_away(t);
  lo[a] = mid - CM(6);
  hi[a] = mid + CM(6);
  /* Two sheets, a hand apart and out of step: the front of the near one and
   * the front of the far one. */
  struct Part* q = shape_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], SKIN_NONE);
  int f = PIC_FIELD + ((world->time >> 2) & 7);
  q->skin[a*2] = f;
  q->skin[a*2 + 1] = f;
  lo[a] = mid;
  hi[a] = mid;
  if (!far){
    q = shape_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], SKIN_NONE);
    f = PIC_FIELD + ((world->time / 3 + 3) & 7);
    q->skin[a*2] = f | SKIN_FLIP;
    q->skin[a*2 + 1] = f | SKIN_FLIP;
  }
  if (t->def->p[0] && nyou > 1){
    int e = a == 0;                              /* the bars stand side by side along this axis */
    int from = lo[e] + CM(3);
    int span = hi[e] - lo[e] - CM(6);
    lo[a] = mid - CM(8);
    hi[a] = mid + CM(8);
    for (int i = 0; i <= WALL_BARS; i += far ? 3 : 1){
      lo[e] = from + span / WALL_BARS * i - CM(3);
      hi[e] = lo[e] + CM(6);
      q = shape_part(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], SKIN_NONE);
      q->skin[a*2] = SKIN_LAMP(COLOR_ROSE);
      q->skin[a*2 + 1] = q->skin[a*2];
    }
  }
  draw_within(t, CM(9), light);
}

/* ---- beams ---- */

#define BESIDE_EYE CM(150)           /* a gaze is not drawn so close to an eye that is in it */

/* A stretch of a thread's gaze: x0..x1 along it. */
static void gaze_part(int x0, int x1, int wide){
  if (x1 <= x0) return;
  shape_part(x0, -CM(2), -CM(2), x1, CM(2), CM(2), SKIN_LAMP(0xDFC));
  shape_part(x0, -2*wide, -2*wide, x1, 2*wide, 2*wide, SKIN_GLOW(0x261));
  shape_part(x0, -5*wide, -5*wide, x1, 5*wide, 5*wide, SKIN_GLOW(0x130));
}

/* How far along a beam of this length there is an eye in it, the player's own or
 * its image behind a cleft; -1 if there is none. From inside, a beam would fill
 * the whole picture with its light. */
static int eye_in(struct Beam* b, int len){
  int along = b->dir >> 1;
  for (int v = 0; v < filled->nviews; v++){
    int* eye = seen_views[v].eye.pos;
    int off = 0;
    for (int a = 0; a < 3; a++) if (a != along) off = fx_max(off, fx_abs(eye[a] - b->from[a]));
    int at = (b->dir & 1) ? b->from[along] - eye[along] : eye[along] - b->from[along];
    if (off < CM(35) && at >= 0 && at <= len) return at;
  }
  return -1;
}

/* A straight piece of light: a red gaze, still light, or a bridge that one can
 * walk on. */
static void draw_beam(struct Beam* b){
  struct Place p;
  int none[6][3];
  int lo[3];
  int hi[3];
  int len = 0;
  int wide = CM(3) + (fx_sin(world->time * 3000) >> 22);
  int reach = 640;
  for (int a = 0; a < 3; a++){
    lo[a] = fx_min(b->from[a], b->to[a]);
    hi[a] = fx_max(b->from[a], b->to[a]);
    len += hi[a] - lo[a];
    for (int d = 0; d < 6; d++) none[d][a] = 0;
  }
  if (len < 64) return;
  shape_new();
  if (b->kind == ENT_BUS){
    /* y runs along it and z is up from the side one walks on. */
    place_axes(&p, b->from, dir_cross(b->dir, b->flat), b->flat, 0);
    shape_group(&p);
    struct Part* q = shape_part(-CM(50), 0, -CM(5), CM(50), len, 0, SKIN_GLOW(0x320));
    int f = PIC_BUS + ((world->time >> 2) & 7);  /* 1/8 m each: BUS_SPEED of player.c */
    q->skin[4] = f;
    q->skin[5] = f;
    q->skin[2] = SKIN_NONE;
    q->skin[3] = SKIN_NONE;
    reach = CM(49);
  } else {
    place_axes(&p, b->from, b->dir, (b->dir >> 1) == 2 ? 0 : 4, 0);
    shape_group(&p);
    if (b->kind == ENT_STILL){
      /* Nothing moves in it, not even the light. */
      shape_part(0, -CM(8), -CM(8), len, CM(8), CM(8), SKIN_GLOW(0x332));
      shape_part(0, -CM(16), -CM(16), len, CM(16), CM(16), SKIN_GLOW(0x221));
      shape_part(0, -CM(25), -CM(25), len, CM(25), CM(25), SKIN_GLOW(0x211));
      reach = CM(24);
      unsigned h = 991 + b->source * 131;
      for (int n = fx_min(len / CM(55), 24); n > 0; n--){
        int at[3];
        for (int a = 0; a < 3; a++){
          h = h * 1103515245 + 12345;
          at[a] = b->from[a] + (int)((h >> 14) % CM(36)) - CM(18);
        }
        at[b->dir >> 1] = b->from[b->dir >> 1];
        h = h * 1103515245 + 12345;
        step_along(at, b->dir, fx_mul16(len, (h >> 13) & 65535));
        model_spark(at, CM(1), 0xFED);
      }
    } else if (world->thing[b->source].def->p[1]){
      int at = eye_in(b, len);
      if (at < 0) gaze_part(0, len, wide);
      else {
        gaze_part(0, at - BESIDE_EYE, wide);
        gaze_part(at + BESIDE_EYE, len, wide);
      }
      reach = CM(20);
    } else {
      int thin = CM(1);
      shape_part(0, -thin, -thin, len, thin, thin, SKIN_LAMP(0xBCF));
      shape_part(0, -wide, -wide, len, wide, wide, SKIN_GLOW(0x02A));
      shape_part(0, -3*wide, -3*wide, len, 3*wide, 3*wide, SKIN_GLOW(0x003));
    }
  }
  for (int a = 0; a < 3; a++) if (a != (b->dir >> 1)){
    lo[a] -= reach;
    hi[a] += reach;
  }
  shape_draw_plain(lo, hi, CM(10), none);
}

/* Something that still light holds, in a shell of it. */
static void draw_frost(int* lo, int* hi, int light[][3]){
  int more = CM(2);
  shape_new();
  shape_group(&origin);
  shape_part(lo[0] - more, lo[1] - more, lo[2] - more, hi[0] + more, hi[1] + more, hi[2] + more, SKIN_GLOW(0x432));
  shape_draw(lo, hi, 2*more, light, 0, 0, 0);
}

/* ---- passages ---- */

/* The corners, counterclockwise, of an end's outline at `size` (Q16) of the
 * full one and then widened by `more` on every side, in its own measure. */
static void rim(struct Cleft* c, int size, int more, int out[][2]){
  int half_w = sized(c->half_w, -c->size);
  int half_h = sized(c->half_h, -c->size);
  int cut_w = sized(c->cut_w, -c->size);
  int cut_h = sized(c->cut_h, -c->size);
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

/* The rim of an end and the film in it, where it leads nowhere or does not let
 * the player pass. */
static void draw_end(int k){
  struct Cleft* c = &cleft[k];
  struct Place p;
  int none[6][3];
  int lo[3];
  int hi[3];
  int frame[4];
  int rings[40][2];
  int gable[2][4][2];
  int skin[4];
  int other[4];
  int kind = k < END_PLAYER ? k : (c->one_way || c->fork >= 0 ? 3 : 2);
  if ((!c->open && k < END_PLAYER) || c->bare || c->slot < 0) return;
  int size = c->open ? cleft_iris(k) : ONE_M;
  int hole = c->one_way ? 0 : cleft_hole(k);
  if (c->open && hole && !cleft_lets(k, you[eyes].size)) hole = fx_min(hole, ONE_M * 9 / 16);
  if (hole < ONE_M / 16) hole = 0;
  place_axes(&p, c->pos, c->dir ^ 1, c->up, c->size);
  for (int i = 0; i < 6; i++) for (int j = 0; j < 3; j++) none[i][j] = 0;
  /* The cells before it decide which views it is in; its light reaches a
   * little further, but not past a corner of the wall. */
  int thin = sized(2000, c->size);
  for (int a = 0; a < 3; a++){
    lo[a] = c->pos[a] - thin;
    hi[a] = c->pos[a] + thin;
  }
  lo[c->right >> 1] -= c->half_w - 2*thin;
  hi[c->right >> 1] += c->half_w - 2*thin;
  lo[c->up >> 1] -= c->half_h - 2*thin;
  hi[c->up >> 1] += c->half_h - 2*thin;
  int lies = (c->dir >> 1) == (you[eyes].up >> 1);
  int mask = model_seen(lo, hi, sized(lies ? CM(54) : CM(32), c->size));
  if (!mask) return;
  /* Glints run along the rim. */
  int glint = 0;
  for (int i = 0; i < 8; i++) if (((world->time >> 2) + i * 3) % 11 < 4) glint |= 1 << i;
  rim(c, size, 0, rings);
  rim(c, size, CM(2), rings + 8);
  rim(c, size, CM(6), rings + 16);
  rim(c, size, CM(12), rings + 24);
  rim(c, size, CM(26), rings + 32);
  /* A gable over its top, as over the door of a house: how an end stands decides
   * where the head of whoever walks out of it will be. It is higher where one sees
   * it foreshortened, on a floor or a ceiling. Corners counterclockwise like those
   * of the rim. */
  int side = rings[18][0];
  int eaves = rings[18][1];
  int ridge = rings[19][1] + (lies ? CM(46) : CM(24));
  for (int k = 0; k < 2; k++){
    int* outer = gable[k][k ? 3 : 0];
    int* inner = gable[k][k ? 0 : 3];
    outer[0] = k ? -side : side;
    inner[0] = k ? CM(8) - side : side - CM(8);
    outer[1] = eaves;
    inner[1] = eaves;
    gable[k][1][0] = 0;
    gable[k][2][0] = 0;
    gable[k][k ? 2 : 1][1] = ridge;
    gable[k][k ? 1 : 2][1] = ridge - CM(9);
  }
  skin[0] = SKIN_LAMP(rim_bright[kind]);
  skin[1] = SKIN_LAMP(rim_color[kind]);
  skin[2] = SKIN_GLOW(rim_glow[kind]);
  skin[3] = SKIN_GLOW(rim_faint[kind]);
  other[0] = skin[0];
  other[1] = skin[0];
  other[2] = skin[2];
  other[3] = skin[3];
  if (!c->open){
    /* One of the building's that is not driven: a dark frame. */
    skin[0] = SKIN_LAMP(0x444);
    skin[1] = SKIN_LAMP(0x222);
    glint = 0;
  }
  model_place(&p, none);
  for (int v = 0; (mask >> v) != 0; v++) if ((mask >> v) & 1){
    model_enter(v);
    int far = sized(view_distance(v, c->pos), -c->size);
    if (hole < size && c->open){
      int film = (k < END_PLAYER ? PIC_FILM_TEAL + k*4 : PIC_FILM) + ((world->time >> 3) & 3);
      frame[0] = -sized(c->half_w, -c->size);
      frame[1] = -sized(c->half_h, -c->size);
      frame[2] = -frame[0];
      frame[3] = -frame[1];
      if (hole){
        /* Closed but for the middle: a ring of film. */
        int in[8][2];
        int q[4][2];
        rim(c, hole, 0, in);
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
    if (!c->open) model_rings(600, rings, 8, 3, skin, other, 0);
    else if (far > 14*ONE_M){
      /* Too small for the finer bands: one from the rim's inside to its
       * outside. */
      int band[16][2];
      for (int i = 0; i < 8; i++) for (int a = 0; a < 2; a++){
        band[i][a] = rings[i][a];
        band[i+8][a] = rings[i+16][a];
      }
      model_rings(600, band, 8, 2, skin + 1, other + 1, 0);
    } else {
      model_rings(600, rings, 8, far < 8*ONE_M ? 5 : 4, skin, other, glint);
    }
    if (c->open){
      model_flat(700, gable[0], 4, skin[1], 0);
      model_flat(700, gable[1], 4, skin[1], 0);
    }
  }
}

/* The flash of a shot: a line of light from the tool to where it ended, thinner
 * as it fades. */
static void draw_shot(void){
  struct Eye* e = &seen_views[0].eye;
  struct Player* m = &you[eyes];
  struct Place p;
  int none[6][3];
  int d[3];
  int lo[3];
  int hi[3];
  int age = m->recoil;
  if (age > 6 || m->dead || SLOT_OF(shot[0]) != SLOT_OF(e->pos[0])) return;
  /* From the point of the tool in the picture, 0.6 m ahead of the eye. */
  p.scale = 0;
  for (int a = 0; a < 3; a++){
    p.pos[a] = e->pos[a] + sized(fx_mul30(CM(60), e->m[2][a]) + fx_mul30(CM(17), e->m[0][a]) + fx_mul30(CM(14), e->m[1][a]), m->size);
    d[a] = shot[a] - p.pos[a];
    lo[a] = fx_min(p.pos[a], shot[a]) - CM(3);
    hi[a] = fx_max(p.pos[a], shot[a]) + CM(3);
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
  shape_new();
  shape_group(&p);
  int thin = sized(CM(3) / 2 - age * CM(3) / 16, m->size);
  int from = age > 2 ? len * (age - 2) / 6 : 0;  /* then it leaves the tool behind */
  shape_part(from, -thin, -thin, len, thin, thin, SKIN_GLOW(m->last_fired ? 0x05B : 0x9B2));
  shape_part(from, -2*thin, -2*thin, len, 2*thin, 2*thin, SKIN_GLOW(m->last_fired ? 0x024 : 0x341));
  shape_draw_first(lo, hi, CM(2), none);
}

/* ---- all of it ---- */

/* The light on thing i of slot k, in 255ths. */
static void light_of(int k, int i, struct Thing* t, int light[][3]){
  int at[3];
  int target[6][3];
  int wall = t->type == ENT_EMITTER || t->type == ENT_RECEIVER || t->type == ENT_BUS || t->type == ENT_STILL;
  for (int a = 0; a < 3; a++) at[a] = t->pos[a];
  /* Machines on walls are lit like the space before them, others like the space
   * a little above the floor they stand on. */
  if (wall) step_along(at, t->def->dir, 32768);
  else if (t->type != ENT_BOX) step_along(at, t->up, 32768);
  model_probe(at, target);
  for (int s = 0; s < 6; s++) for (int c = 0; c < 3; c++){
    int* now = &thing_light[k][i][s][c];
    if (light_known[k][i]) *now += (target[s][c]*16 - *now) / 8;
    else *now = target[s][c]*16;
    light[s][c] = *now >> 4;
  }
  light_known[k][i] = 1;
}

/* What hangs in still light, or in somebody's hands, has kept its weight: a thread
 * of light and a frame show where it would come down. */
#define DROP_REACH (12*ONE_M)
static void draw_drop(int i, struct Thing* t, int light[][3]){
  struct Trace end;
  int dir[3];
  int lo[3];
  int hi[3];
  int u = t->up >> 1;
  int half = sized(CUBE_HALF, t->size);
  int thin = CM(1);
  for (int a = 0; a < 3; a++) dir[a] = 0;
  dir[u] = (t->up & 1) ? UNIT30 : -UNIT30;
  world_trace(t->pos, dir, DROP_REACH, i, SEEK_HAND, &end);
  /* Just over the ground its shadow is enough. */
  if (!end.hit || end.dist < 2*half) return;
  /* Above a plate, if there is one. */
  int rise = (t->up & 1) ? -CM(9) : CM(9);
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - half;
    hi[a] = t->pos[a] + half;
  }
  int floor = end.pos[u] + rise;
  shape_new();
  shape_group(&origin);
  if (t->up & 1) hi[u] = floor;
  else lo[u] = floor;
  int e = up_axes[t->up][0];
  int f = up_axes[t->up][1];
  int from[3];
  int to[3];
  for (int n = 0; n < 5; n++){
    /* The four sides of the frame, and the thread in the middle. */
    int along = n < 2 ? e : f;
    int aside = n < 2 ? f : e;
    from[u] = floor - thin;
    to[u] = floor + thin;
    if (n < 4){
      from[along] = lo[along];
      to[along] = hi[along];
      from[aside] = (n & 1 ? hi[aside] : lo[aside]) - thin;
      to[aside] = (n & 1 ? hi[aside] : lo[aside]) + thin;
    } else {
      from[e] = t->pos[e] - thin / 2;
      to[e] = t->pos[e] + thin / 2;
      from[f] = t->pos[f] - thin / 2;
      to[f] = t->pos[f] + thin / 2;
      from[u] = fx_min(floor, t->pos[u]);
      to[u] = fx_max(floor, t->pos[u]);
    }
    shape_part(from[0], from[1], from[2], to[0], to[1], to[2], SKIN_GLOW(n < 4 ? 0x654 : 0x321));
  }
  shape_draw(lo, hi, 2*thin, light, 0, 0, 0);
}

/* Draw thing i of slot k, whatever it is, in every view that sees it. */
static void draw_thing(int k, int i){
  struct Thing* t = &world->thing[i];
  int light[6][3];
  int type = t->type;
  if (type == ENT_NONE || type == ENT_TRIGGER || type == ENT_LOGIC || type == ENT_CLEFT || type == ENT_PAIR || type == ENT_GATE || type == ENT_FORK || type == ENT_PANEL || type == ENT_HUSH || (type == ENT_CALL && t->home)) return;
  if ((type == ENT_PROP || type == ENT_SOUL) && !present(t->def)) return;
  shape_new();
  if (type == ENT_MOTES){
    draw_motes(k, i, t);
    return;
  }
  if (type == ENT_SOUL || (type == ENT_CALL && !t->home)){
    draw_soul(k, i, t);
    return;
  }
  light_of(k, i, t, light);
  if (type == ENT_BOX) draw_box(i, t, light);
  else if (type == ENT_DOOR) draw_door(i, t, light);
  else if (type == ENT_PLATE) draw_plate(t, light);
  else if (type == ENT_PEDESTAL) draw_pedestal(t, light);
  else if ((type == ENT_EMITTER || type == ENT_RECEIVER) && t->def->p[1]) return;   /* no machine */
  else if (type == ENT_EMITTER) draw_eyepiece(t, light, PIC_EMITTER | (t->on ? SKIN_SHINE : 0));
  else if (type == ENT_RECEIVER) draw_eyepiece(t, light, t->on ? PIC_RECEIVER_ON | SKIN_SHINE : PIC_RECEIVER);
  else if (type == ENT_STILL) draw_eyepiece(t, light, t->on ? PIC_LAMP_ON | SKIN_SHINE : PIC_LAMP);
  else if (type == ENT_BUS) draw_bus_source(t, light);
  else if (type == ENT_LIFT) draw_lift(t, light);
  else if (type == ENT_PAD) draw_pad(t, light);
  else if (type == ENT_TOOL) draw_pickup(t, light);
  else if (type == ENT_DONE && !t->def->p[0] && !t->def->p[1]) draw_done(t, light);
  else if (type == ENT_FLUSH) draw_field(t, light);
  else if (type == ENT_BENCH) draw_bench(t, light);
  else if (type == ENT_PLUMB) draw_plumb(k, i, t, light);
  else if (type == ENT_JOIN) draw_join(t, light);
  else if (goes(t)){
    go_along(t, mood[k][i], t->pos);
    prop_draw(t, light, 0);
  } else if (type == ENT_PROP || type == ENT_KEEP) prop_draw(t, light, mood[k][i]);
  if (t->held && t->solid) draw_frost(t->lo, t->hi, light);
  if (type == ENT_BOX && !t->home){
    int mine = holder_of(i) == eyes;
    if (mine) shape_only(1);
    if (t->held || mine) draw_drop(i, t, light);
    shape_only(-1);
  }
}

/* The iron bars that fill a box of the level: too close together for people and
 * boxes, half a metre apart, in the middle of its thinnest axis, with a rail at
 * both ends and one every other metre. Those that lie flat are a grid. */
#define BAR CM(2)                    /* half as thick as they are */
#define BAR_APART CM(50)
/* From here on one sees only the front of them, */
#define BARS_FLAT (6 * ONE_M)
/* and from here on, where one is half a pixel wide, every other one stands for two. */
#define BARS_FAR (13 * ONE_M)

static void draw_bars(struct LevelBox* b){
  int lo[3];
  int hi[3];
  int at[3];
  int p[3];
  int q[3];
  int light[6][3];
  int thin = 0;
  for (int a = 0; a < 3; a++){
    lo[a] = b->lo[a] << 16;
    hi[a] = b->hi[a] << 16;
    at[a] = (lo[a] + hi[a]) >> 1;
    if (hi[a] - lo[a] < hi[thin] - lo[thin]) thin = a;
  }
  int far = distance_to(b->slot, lo, hi, b);
  if (far == NOT_SEEN) return;
  int step = far < BARS_FAR ? BAR_APART : 2 * BAR_APART;
  int half = far < BARS_FAR ? BAR : 2 * BAR;
  int up = thin == 2 ? 1 : 2;                    /* the way the bars run */
  int along = 3 - thin - up;
  int rails = fx_max((hi[up] - lo[up]) >> 17, 1);
  model_probe(at, light);
  shape_new();
  shape_group(&origin);
  p[thin] = at[thin] - BAR;
  q[thin] = at[thin] + BAR;
  p[up] = lo[up];
  q[up] = hi[up];
  for (int k = lo[along] + step / 2; k < hi[along]; k += step){
    p[along] = k - half;
    q[along] = k + half;
    struct Part* bar = shape_part(p[0], p[1], p[2], q[0], q[1], q[2], SKIN_FLAT(0x565));
    if (far < BARS_FLAT) continue;
    for (int d = 0; d < 6; d++) if ((d >> 1) != thin) bar->skin[d] = SKIN_NONE;
  }
  p[along] = lo[along];
  q[along] = hi[along];
  for (int k = 0; k <= rails; k++){
    int middle = lo[up] + 2*BAR + (hi[up] - lo[up] - 4*BAR) / rails * k;
    p[up] = middle - 2*BAR;
    q[up] = middle + 2*BAR;
    shape_part(p[0], p[1], p[2], q[0], q[1], q[2], SKIN_FLAT(0x454));
  }
  lo[thin] = p[thin];
  hi[thin] = q[thin];
  shape_draw(lo, hi, 0, light, 0, 0, 0);
}

void things_draw(struct Frame* f, int player){
  int seen = 0;
  struct World* was = world;
  filled = f;
  models_begin(f);
  origin.pos[0] = 0;
  origin.pos[1] = 0;
  origin.pos[2] = 0;
  place_stand(&origin, origin.pos, 4, 0, 0);
  for (int v = 0; v < f->nviews; v++) seen |= 1 << seen_views[v].slot;
  for (int k = 0; k < SLOTS; k++){
    if (!((seen >> k) & 1)) continue;
    world = &worlds[k];
    style = fx_clamp(slots[k].h->style, 0, DOORS - 1);
    for (int i = 0; i < world->nthings; i++) draw_thing(k, i);
    for (int i = 0; i < world->nbeams; i++) draw_beam(&world->beam[i]);
    struct LevelBox* b = slots[k].boxes;
    for (int i = slots[k].h->nbox; i > 0; i--){
      if (b->cls == CELL_BARS) draw_bars(b);
      b++;
    }
  }
  world = was;
  for (int k = 0; k < nends; k++) if (cleft[k].slot >= 0 && ((seen >> cleft[k].slot) & 1)) draw_end(k);
  if (player){
    for (int i = 0; i < nyou; i++) figure_draw(&you[i]);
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
