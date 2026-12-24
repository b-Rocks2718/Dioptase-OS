/* Light as a key: flowers of crystal that open in light of their own colour,
 * crystals that pass it on or can be turned to send it somewhere, candles, and the
 * doors, plates and the breaking window of the Salt Cathedral; stratum6.h has the
 * list. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "beast.h"
#include "sound.h"
#include "thing.h"
#include "words.h"
#include "draught.h"
#include "stratum6.h"

#define AWAKE 700                    /* cells from Wick within which devices work */
#define FLAME_FAR 96                 /* cells: no flame opens an iris from further away */
#define RAY_FAR 480                  /* and so far does a ray get */
#define RAY_WIDE 9                   /* cells beside its middle that are still in it */
#define STATIONS 8                   /* it goes through no more crystals than this */

#define GLASS_IRIS 1
#define GLASS_SOURCE 2
#define GLASS_TURNER 3
#define GLASSES 32
/* A device of glass: an iris opens in light of its hue; a source sends out a ray; and a
 * turner sends on the ray that falls on it, in another direction. */
struct Glass {
  int kind;
  int x;                             /* cells */
  int y;
  int id;                            /* the signal an iris sends; or a turner's number on the map */
  int hue;                           /* wanted, given, or passed on at the moment */
  int level;                         /* of a ray: how many crystals it has come through and one more, 0 for no light */
  int lit;                           /* 0..256: how far open, or how bright */
  int on;
  int keep;                          /* ticks for which an iris stays open without light */
  int quick;                         /* it does not stay open at all */
  int any;                           /* it opens in whatever fire Wick carries, and takes its hue */
  int sore;                          /* ticks for which an iris still feels light of a wrong hue */
  int angle;                         /* of its ray: now, */
  int goal;                          /* and when it has turned round */
  int meant;                         /* a turner's: that in which its ray is wanted; an iris's: its number on the map */
  int far;                           /* cells that its ray gets */
  int hold;                          /* a turner's: cells down to the ground it stands on, or up to the ceiling it hangs from */
  int from;                          /* 0 no light, 1 from a flame, 2 from a ray */
  int from_x;                        /* and the flame's place */
  int from_y;
};
static struct Glass glass[GLASSES];
static int glasses;
#define KEEPS 90
#define EIGHTH 128                   /* of a turn: that far does a touch turn it */
#define TURNS 8                      /* so much of it in a tick */
#define TURN_AGAIN 14                /* ticks from one touch to the next */
#define TURN_FAR 150                 /* cells from Wick: farther away nothing turns it that he has not meant for it */
#define LINGERS 4                    /* points: what burns on is no touch */
#define SORE_NEAR 46                 /* cells: light of a wrong hue that comes so close hurts an iris */
#define SORE_LIGHT 680               /* if it burns: no candle that only smoulders, and no tally */
#define SORE_FOR 60                  /* ticks after that light is gone */
#define WINCES 20                    /* of them are to be seen */

/* The lamps of the last picture by hue, for everything that asks what light it
 * is in. */
struct Shine {
  int x;                             /* cells */
  int y;
  int far;                           /* how far it counts */
  int hue;
  int strong;                        /* 1024: full light close by */
};
#define SHINES 24
static struct Shine shines[SHINES];
static int shine_count;

#define SLABS 24
#define SLAB_THICK 10
#define SLAB_NEAR 60                 /* cells around it within which it notices on which side of it Wick is */
#define SLAB_WAITS 150
/* A door of crystal that parts in the middle. */
struct Slab {
  int flat;                          /* it lies in a floor */
  int clear;                         /* one sees through it */
  int x;                             /* cells: upper left corner */
  int y;
  int long_;                         /* cells from end to end */
  int id;
  int n;                             /* so many signals; 0: open until Wick has gone through, then shut until id is on */
  int thing;
  int gap;                           /* cells that are open, 0 .. long_ */
  int side;                          /* where Wick is: -1 left or above, 1, or 0 not known */
  int passed;
  int shown;                         /* it has opened before, and if that was far away Wick has seen it */
  int wait;                          /* ticks it stays shut at most, until the picture has come to it */
  int lag;                           /* and until the light of its flower has, where nobody has to hurry */
  int struck;                        /* ticks for which its beads still blink, because it has been asked or hit */
};
static struct Slab slabs[SLABS];
static int slab_count;
static struct Slab* asked;           /* the one that has been asked last, while it was shut; NULL for none */
static struct Glass* other;          /* a flower that is to be shown next, or NULL, */
static int other_time;               /* and for how many ticks the picture has been free for that */
/* By signal: the hue of what sends it, plus one, or 0 if that has none. Doors wear beads of these. */
static char beads[64];

#define PRESSES 12
#define PRESS_LAG 40                 /* ticks for which a plate stays down */
#define PLATE_FEELS 23               /* cells from its middle: hands count too, not only the chest */
/* A plate in the floor that goes down under Wick or his echo. */
struct Press {
  int x;                             /* cells: the middle of its upper side */
  int y;
  int id;
  int down;                          /* ticks left */
  int thing;                         /* its number: done once somebody has stood on it */
};
static struct Press presses[PRESSES];
static int press_count;

#define CRACKS_RUN 34                /* ticks */
#define FALLS 7                      /* cells to either side in a tick */
#define EDGE_BEARS 14                /* cells from either end that hold him */
#define STANDS_ON 14                 /* cells above it: whoever is lower than that stands on it */
/* A window in the floor. It does not bear Wick: cracks run from where he steps on it, and a moment
 * later all of it falls. */
struct Sheet {
  int x;                             /* cells: upper left corner */
  int y;
  int w;
  int h;
  int thing;                         /* number on the map, or -1: there is none */
  int hole;                          /* where it began: cells from its left end */
  int time;                          /* ticks since then, 0 as long as it is whole */
};
static struct Sheet sheet;

#define CANDLES 12
#define ROW_BURNS 7                  /* ticks for each row of its wax */
#define COOLS 240                    /* ticks after which one that has burned down stands there anew */
#define FRESH 40                     /* and for which a flame keeps its hue before other fire can change it */
/* A candle as thick as a trunk. Fire that touches it anywhere lights its wick, in its own
 * hue, and from then on it burns down. */
struct Candle {
  int x;                             /* cells: its middle */
  int foot;                          /* the first row below it */
  int w;
  int h;
  int thing;
  int again;                         /* it stands there anew after a while */
  int top;                           /* its first row now */
  int hue;                           /* of its flame, or -1 */
  int fresh;                         /* ticks for which that has just been lit */
  int time;                          /* ticks for which it has burned, or has been burned down */
};
static struct Candle candles[CANDLES];
#define ROOM 14                      /* cells to either side of it that are cleared before it stands there anew */
static int candle_count;

/* Nothing of glass, no slab, no press and no candle: before a world is dressed. */
void glass_clear(void){
  glasses = 0;
  slab_count = 0;
  asked = NULL;
  other = NULL;
  press_count = 0;
  sheet.thing = -1;
  candle_count = 0;
  shine_count = 0;
}

/* ---- Building ---- */

/* Add a device. A source gives light from the start, the others wait for some. */
static struct Glass* add_glass(int kind, int x, int y, int id, int hue){
  struct Glass* g = &glass[glasses < GLASSES ? glasses++ : GLASSES - 1];
  g->kind = kind;
  g->x = x;
  g->y = y;
  g->id = id;
  g->hue = hue;
  g->level = kind == GLASS_SOURCE;
  g->lit = kind == GLASS_SOURCE ? 256 : 0;
  g->on = 0;
  g->keep = 0;
  g->quick = 0;
  g->any = 0;
  g->sore = 0;
  g->angle = 0;
  g->goal = 0;
  g->far = 0;
  g->from = 0;
  return g;
}

/* Whether there is nothing firm in a cell. */
static int is_open(int x, int y){ return !IS_FIRM(CELL_MAT(world_at(x, y))); }

/* A slab's cells `deep` below the side that is up or left: a bright edge, then
 * darker; and in one that is clear nothing but glass between its sides. */
static int slab_cell(struct Slab* s, int deep){
  static int part[5] = {SALT_LIGHT, SALT_EDGE, SALT_LIGHT, SALT_MAIN, SALT_DARK};
  int row = num_clamp(deep / 2, 0, 4);
  if (s->clear && row > 0 && row < 4) return CELL(CRYSTAL, COL_FIREDAMP + (row & 1));
  return salt_cell(SALT_LILAC, part[row]);
}

/* Build a door around its place in the map: from the floor to the ceiling, or a flat one
 * from wall to wall. If Wick has gone through it before it is built open. */
static void add_slab(struct Thing* t, int number, int flat){
  if (slab_count >= SLABS) return;
  struct Slab* s = &slabs[slab_count++];
  s->flat = flat;
  s->clear = thing_same(t->word, "clear");
  s->id = t->value;
  s->n = t->more;
  s->thing = number;
  s->side = 0;
  s->passed = 0;
  s->gap = 0;
  s->shown = 0;
  s->wait = 0;
  s->lag = 0;
  s->struck = 0;
  /* Bowls burn with blue fire, and the core builds them. */
  if (thing_same(t->word, "bowls")) for (int i = num_max(s->n, 1) - 1; i >= 0; i--) beads[s->id + i] = HUE_SULPHUR + 1;
  if (flat){
    int x0 = t->x;
    int x1 = t->x;
    while (is_open(x0 - 1, t->y) && t->x - x0 < 100) x0--;
    while (is_open(x1, t->y) && x1 - t->x < 100) x1++;
    s->x = x0;
    s->y = t->y - SLAB_THICK / 2;
    s->long_ = x1 - x0;
  } else {
    int floor = land_floor(t->x, t->y - 16);
    int top = floor;
    while (is_open(t->x, top - 1) && floor - top < 130) top--;
    s->x = t->x - SLAB_THICK / 2;
    s->y = top;
    s->long_ = floor - top;
  }
  if (s->n == 0 || game_done(number)){
    s->gap = s->long_;
    s->passed = game_done(number);
    return;
  }
  for (int i = 0; i < s->long_; i++)
    for (int k = 0; k < SLAB_THICK; k++) salt_put(s->x + (flat ? i : k), s->y + (flat ? k : i), slab_cell(s, k));
}

/* Lay the window, if it has not been broken yet. */
static void add_sheet(struct Thing* t, int number){
  if (game_done(number)) return;
  struct Sheet* s = &sheet;
  s->x = t->x;
  s->y = t->y;
  s->w = t->value;
  s->h = t->more;
  s->thing = number;
  s->time = 0;
  salt_window(s->x, s->y, s->w, s->h, GLASS);
  nave_shrugs(number, s->x, s->y, s->w, s->h);
}

/* A cell of wax, `in` cells from the candle's left side and `down` from its top. It is
 * round, and in strips it has run down and stands out a little. */
static int wax_cell(struct Candle* c, int in, int down){
  static int colour[6];
  static int known;
  if (known != land->built){
    known = land->built;
    static short tone[18] = {384, 376, 356,  378, 356, 330,  358, 326, 308,  324, 288, 282,  280, 236, 246,  216, 172, 204};
    for (int i = 0; i < 6; i++) colour[i] = salt_closest(TONE(tone[i * 3], tone[i * 3 + 1], tone[i * 3 + 2]), i < 2 ? -3 : i > 3 ? 4 : 0, 0);
  }
  int at = in * 16 / c->w;
  int shade = at < 1 ? 2 : at < 5 ? 0 : at < 9 ? 1 : at < 12 ? 2 : at < 14 ? 3 : 4;
  int strip = (in + c->x) / 5;
  int end = 6 + strip * strip * 13 % (c->h * 3 / 4);
  if (down < end && (in + c->x) % 5 < 2) shade = num_max(shade - 1, 0);
  if (down == end || down == end + 1) shade++;
  if (down > c->h - 5) shade++;
  return CELL(TALLOW, colour[num_min(shade, 5)]);
}

/* Put it there, whole. Its rim is highest at the sides, where the wax has not
 * melted yet. */
static void build_candle(struct Candle* c, int live){
  c->top = c->foot - c->h;
  c->hue = -1;
  c->fresh = 0;
  c->time = 0;
  /* What is left of the old one may still be burning. */
  if (live) scene_edit(EDIT_BOX, c->x - c->w / 2 - ROOM, c->top - 6, c->w + ROOM * 2, c->h + 6, 0);
  for (int i = 0; i < c->w; i++){
    int side = num_min(i, c->w - 1 - i);
    int from = side < 2 ? 3 - side : side < 6 ? 0 : 3;
    if (live){
      scene_edit(EDIT_BOX, c->x - c->w / 2 + i, c->top + from, 1, c->h - from, wax_cell(c, i, c->h / 2));
      continue;
    }
    for (int j = from; j < c->h; j++) salt_put(c->x - c->w / 2 + i, c->top + j, wax_cell(c, i, j));
  }
  for (int j = 0; j < 7; j++){
    if (live) scene_edit(EDIT_FORCE, c->x, c->top + 2 - j, 0, CELL(ROPE, CELL_COL(land_cell(ROPE, c->x, j))), 0);
    else salt_put(c->x, c->top + 2 - j, CELL(ROPE, CELL_COL(land_cell(ROPE, c->x, j))));
  }
}

/* Build a candle on the ground below its place, if it has not burned down for good. */
static void add_candle(struct Thing* t, int number){
  if (candle_count >= CANDLES) return;
  struct Candle* c = &candles[candle_count++];
  c->again = thing_same(t->word, "again");
  c->x = t->x;
  c->foot = land_floor(t->x, t->y - 16);
  c->w = t->value;
  c->h = t->more;
  c->thing = number;
  if (game_done(number)){
    c->top = c->foot;
    c->hue = -1;
    return;
  }
  build_candle(c, 0);
}

#define LOTUS_BEHIND 30              /* cells around a source in which what flies through it meets a wall or the ground */
#define PLATE_DEEP 3                 /* cells of the floor that count as a plate */
int glass_thing(struct Thing* t, int number){
  char* k = t->kind;
  if (thing_same(k, "iris")){
    struct Glass* g = add_glass(GLASS_IRIS, t->x, t->y, t->value, t->more & 7);
    g->quick = thing_same(t->word, "quick");
    g->any = thing_same(t->word, "any");
    g->meant = number;
    beads[t->value] = (t->more & 7) + 1;
  }
  else if (thing_same(k, "source")){
    struct Glass* g = add_glass(GLASS_SOURCE, t->x, t->y, 0, t->value & 7);
    g->angle = t->more * EIGHTH;
    nave_shrugs(-1, t->x - LOTUS_BEHIND, t->y - LOTUS_BEHIND, LOTUS_BEHIND * 2, LOTUS_BEHIND * 2);
  }
  else if (thing_same(k, "foe") && thing_same(t->word, "turner")){
    struct Glass* g = add_glass(GLASS_TURNER, t->x, t->y, number, 0);
    g->meant = t->more * EIGHTH;
    g->goal = game_done(number) ? g->meant : t->value * EIGHTH;
    g->angle = g->goal;
    g->hold = 0;
    while (is_open(t->x, t->y + g->hold) && is_open(t->x, t->y - g->hold) && g->hold < 200) g->hold++;
    if (is_open(t->x, t->y + g->hold)) g->hold = -g->hold;
  }
  else if (thing_same(k, "slab")) add_slab(t, number, 0);
  else if (thing_same(k, "hatch")) add_slab(t, number, 1);
  else if (thing_same(k, "glass")) add_sheet(t, number);
  else if (thing_same(k, "candle")) add_candle(t, number);
  else if (thing_same(k, "plate")){
    if (press_count >= PRESSES) return 1;
    struct Press* p = &presses[press_count++];
    p->x = t->x;
    p->y = land_floor(t->x, t->y - 16);
    p->id = t->value;
    p->down = 0;
    p->thing = number;
    beads[t->value] = HUE_SODIUM + 1;                      /* it glows like that */
    nave_shrugs(-1, p->x - PLATE_FEELS, p->y, PLATE_FEELS * 2, PLATE_DEEP);
  } else return 0;
  return 1;
}

/* ---- Light ---- */

/* How far light gets along a way, in steps of a block, up to n of them; it may be a little dim all the way, but the
 * first ones do not count: whatever shines or is lit stands close to something. */
static int free_steps(int x, int y, int dx, int dy, int n){
  int dark = 0;
  x += dx * 2;
  y += dy * 2;
  for (int i = 3; i < n; i++){
    x += dx;
    y += dy;
    int solid = BLOCK_SOLIDITY(world_blocks[(y >> 8 + BLOCK_SHIFT << BLOCKS_SHIFT) + (x >> 8 + BLOCK_SHIFT)]);
    dark += solid;
    if (solid > 13 || dark > 39) return i;
  }
  return n;
}

int glass_clear_way(int x0, int y0, int x1, int y1){
  int n = num_max(num_abs(x1 - x0), num_abs(y1 - y0)) >> BLOCK_SHIFT;
  return n < 4 || free_steps(x0 << 8, y0 << 8, (x1 - x0) * 256 / n, (y1 - y0) * 256 / n, n - 1) == n - 1;
}

/* The hue that a lamp's light has, or -1 if it is too weak to count. */
static int hue_of(struct Lamp* l){
  int most = num_max(l->red, num_max(l->green, l->blue));
  int best = -1;
  int least = 60;
  if (most < 150) return -1;
  int r = l->red * 256 / most;
  int g = l->green * 256 / most;
  int b = l->blue * 256 / most;
  for (int h = 0; h < HUES; h++){
    int off = num_abs(r - fire_part(h, 0)) + num_abs(g - fire_part(h, 1)) + num_abs(b - fire_part(h, 2));
    if (off >= least) continue;
    least = off;
    best = h;
  }
  return best;
}

/* What burns, by the lamps of the last picture. The devices' own light is not in it: how that goes on from one to the next
 * they work out for themselves. Nor are the sparks that show the way, and those who sing: a flower that opens because one
 * of them happens to float by has taught nobody anything. */
static void read_lamps(void){
  struct Scene* last = scene_last();
  shine_count = 0;
  for (int i = 0; i < last->lamps && shine_count < SHINES; i++){
    struct Lamp* l = &last->lamp[i];
    int x = l->x >> 8;
    int y = l->y >> 8;
    int own = 0;
    for (int k = 0; k < glasses; k++) if (num_abs(glass[k].x - x) < 4 && num_abs(glass[k].y - y) < 4) own = 1;
    int hue = own || draught_shines(l->x, l->y) || foes_shines(l->x, l->y) ? -1 : hue_of(l);
    if (hue < 0) continue;
    struct Shine* s = &shines[shine_count++];
    s->x = x;
    s->y = y;
    s->hue = hue;
    s->far = num_min(l->reach * 7 / 2, FLAME_FAR);
    s->strong = num_max(l->red, num_max(l->green, l->blue));
  }
}

/* The distance between two places, in cells. */
static int away(int x0, int y0, int x1, int y1){
  return num_length(num_clamp(x1 - x0, -4000, 4000), num_clamp(y1 - y0, -4000, 4000));
}

/* The nearest flame of a hue (or any for -1), and at least so strong, whose light falls on a
 * place: its number in shines, or -1. */
static int flame_near(int x, int y, int want, int least){
  int best = -1;
  int near = 9999;
  for (int i = 0; i < shine_count; i++){
    struct Shine* s = &shines[i];
    if (want >= 0 && s->hue != want || s->strong < least) continue;
    int d = away(x, y, s->x, s->y);
    if (d >= s->far || d >= near || !glass_clear_way(s->x, s->y, x, y)) continue;
    near = d;
    best = i;
  }
  return best;
}

/* Is a place (cells) in the ray that a device sends out? */
static int in_ray(struct Glass* o, int x, int y){
  int dx = x - o->x;
  int dy = y - o->y;
  int c = num_cos(o->angle);
  int s = num_sin(o->angle);
  int along = dx * c + dy * s >> 12;
  return along > 0 && along <= o->far + 2 && num_abs(dx * s - dy * c) < RAY_WIDE << 12;
}

/* How far does its ray get, until something firm, another crystal or a flower that is shut stands in the way? */
static void measure(struct Glass* g){
  g->far = free_steps(g->x << 8, g->y << 8, num_cos(g->angle) >> 2, num_sin(g->angle) >> 2, RAY_FAR / BLOCK) * BLOCK;
  for (int i = 0; i < glasses; i++){
    struct Glass* o = &glass[i];
    if (o != g && (o->kind != GLASS_IRIS || !o->on) && in_ray(g, o->x, o->y)) g->far = num_min(g->far, away(g->x, g->y, o->x, o->y));
  }
}

#define ANY_NEAR 90                  /* cells: so close has Wick to be to a flower that opens in any fire */
/* Where does its light come from now? A ray counts before flames, or whoever walks past would break it, and a
 * turner passes on nothing else. */
static void look_around(struct Glass* g){
  int level = STATIONS;
  g->from = 0;
  if (g->any){
    if (play.ember || play.died || away(g->x, g->y, wick.x >> 8, wick.y >> 8) > ANY_NEAR || !glass_clear_way(wick.x >> 8, wick.y >> 8, g->x, g->y)) return;
    g->from = 1;
    g->from_x = wick.x >> 8;
    g->from_y = wick.y >> 8;
    g->hue = saved.hue;
    beads[g->id] = g->hue + 1;
    return;
  }
  for (int i = 0; i < glasses; i++){
    struct Glass* o = &glass[i];
    if (o == g || o->kind == GLASS_IRIS || !o->level || o->level >= level || o->lit < 150 || !in_ray(o, g->x, g->y)) continue;
    if (g->kind == GLASS_IRIS && o->hue != g->hue) continue;
    level = o->level;
    g->from = 2;
    g->hue = o->hue;
  }
  if (g->kind == GLASS_TURNER) g->level = g->from ? level + 1 : 0;
  else if (!g->from){
    int i = flame_near(g->x, g->y, g->hue, 0);
    if (i < 0) return;
    g->from = 1;
    g->from_x = shines[i].x;
    g->from_y = shines[i].y;
  }
}

#define BEAD_APART 9                 /* cells */
/* Where bead i of a door is, 1/256 cells. They hang beside each other, one for each flower that opens it. */
static void bead_place(struct Slab* s, int i, int* x, int* y){
  int along = s->long_ - (num_max(s->n, 1) - 1 - i * 2) * BEAD_APART << 7;
  *x = (s->x << 8) + (s->flat ? along : SLAB_THICK << 7);
  *y = (s->y << 8) + (s->flat ? SLAB_THICK << 7 : along);
}

/* The door that waits for the flower with that signal, or NULL. */
static struct Slab* door_of(int id){
  for (int i = 0; i < slab_count; i++) if (id >= slabs[i].id && id < slabs[i].id + num_max(slabs[i].n, 1)) return &slabs[i];
  return NULL;
}

/* Does a door still wait for the flower with that signal? */
static int is_wanted(int id){
  struct Slab* s = door_of(id);
  return s && !s->passed;
}

/* An iris without light that is any good to it: if there is some of another hue close by it draws its petals together. */
static void mind(struct Glass* g){
  if (g->any || g->from) return;
  int i = flame_near(g->x, g->y, -1, SORE_LIGHT);
  if (i < 0 || away(g->x, g->y, shines[i].x, shines[i].y) > SORE_NEAR) return;
  if (!g->sore) sound_play(SFX_CHOIR, 150, foes_note(g->hue) * 15 / 16);
  g->sore = SORE_FOR;
}

/* The place, 1/256 cells, of what waits for a signal: its bead on a door of crystal, or the middle of an iron one of the map.
 * Returns 0 if that signal opens neither. */
static int waits_at(int id, int* x, int* y){
  struct Slab* s = door_of(id);
  if (s){
    bead_place(s, id - s->id, x, y);
    return 1;
  }
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "door") || id < t->value || id >= t->value + num_max(t->more, 1)) continue;
    *x = t->x << 8;
    *y = (t->y - TILE) << 8;
    return 1;
  }
  return 0;
}

#define FLIES 44                     /* ticks in which light gets from a flower or a plate to its door */
/* A flower has opened, or a plate has gone down, at a place (cells): light of its hue flies from there to what waits for its
 * signal, so that one sees what belongs together. */
static void send_light(int from_x, int from_y, int id, int hue){
  int x;
  int y;
  if (!waits_at(id, &x, &y)) return;
  for (int i = 0; i < 16; i++){
    int at_x = (from_x << 8) + num_spread(1600);
    int at_y = (from_y << 8) + num_spread(1600);
    int time = FLIES - 8 + i;
    spark_add(SPARK_GLINT, at_x, at_y, (x - at_x) / time, (y - at_y) / time, time, fire_tone(hue, 4 + (i & 3)), 1 + (i & 1) + SPARK_ADD);
  }
}

#define IN_LINE 14                   /* of a TURN: a ray gets there from the crystal */
/* A crystal has sent the old light to a flower. Is there another of that hue which it could reach, and which is still
 * wanted? */
static struct Glass* other_one(struct Glass* g){
  for (int i = 0; i < glasses; i++){
    struct Glass* t = &glass[i];
    if (t->kind != GLASS_TURNER || !t->level || t->hue != g->hue || !in_ray(t, g->x, g->y)) continue;
    for (int k = 0; k < glasses; k++){
      struct Glass* o = &glass[k];
      if (o == g || o->kind != GLASS_IRIS || o->hue != g->hue || o->on || !is_wanted(o->id)) continue;
      int off = num_angle(num_clamp(o->x - t->x, -4000, 4000), num_clamp(o->y - t->y, -4000, 4000)) + IN_LINE & EIGHTH - 1;
      if (off <= IN_LINE * 2 && glass_clear_way(t->x, t->y, o->x, o->y)) return o;
    }
  }
  return NULL;
}

#define SIGNAL_SHUT 32               /* added to its signal: that it is shut, and wanted */
#define SHOWN_FOR 80                 /* ticks the picture looks at what has opened far away */
/* It opens in light and sends its signal once it is open. One that has never been open shuts slowly, so that several
 * touches of light add up; and once its door is open for good it stays so itself. */
static void tick_iris(struct Glass* g){
  struct Slab* s = door_of(g->id);
  int kept = s && s->n && s->passed;
  int first = !game_done(g->meant);
  if (g->sore) g->sore--;
  if (g->from || kept){
    g->keep = g->quick ? 0 : KEEPS;
    if (g->lit == 0 && !kept) sound_play(SFX_CHOIR, 90, foes_note(g->hue));
    g->lit = num_toward(g->lit, 256, 14);
  } else if (g->on && g->keep) g->keep--;
  else {
    g->keep = 0;
    g->lit = num_toward(g->lit, 0, first && !g->on ? 3 : 9);
  }
  int on = g->lit == 256 || (g->on && g->lit > 120);
  if (on && !g->on && !kept){
    /* A ray may come from far away: whoever has sent it is shown once where it has got to, and then what else it could
     * reach. And the draught has to know of it (draught.h). */
    if (first && !game_near(g->x << 8, g->y << 8, -8)) thing_show(g->x, g->y, SHOWN_FOR);
    if (first && g->from == 2){
      other = other_one(g);
      other_time = 0;
    }
    game_do(g->meant);
    sound_play(SFX_SOCKET, 200, 300);
    sound_play(SFX_CHOIR, 200, foes_note(g->hue));
    spark_fire(SPARK_GLINT, g->x << 8, g->y << 8, 22, 500, 0, 0, g->hue);
    send_light(g->x, g->y, g->id, g->hue);
    if (s && g->any) s->lag = FLIES;
  }
  if (!on && g->on) sound_play(SFX_LEVER, 130, 200);
  g->on = on;
  thing_send(g->id, on);
  thing_send(g->id + SIGNAL_SHUT, !on && is_wanted(g->id));
}

#define OTHER_WAITS 70               /* ticks for which the picture has been free before it goes on to that, */
#define OTHER_FOR 110                /* for which it stays there, */
#define OTHER_LATE 700               /* and after which nobody would know why it goes there */
/* The picture goes to the flower that a crystal could reach as well, when it is back from the first. */
static void show_other(void){
  if (other->on || !is_wanted(other->id) || other_time > OTHER_LATE) other = NULL;
  else if (thing_shows() || play.look[0] || !game_quiet()) other_time = num_min(other_time, 0);
  else if (++other_time > OTHER_WAITS && thing_show(other->x, other->y, OTHER_FOR)) other = NULL;
}

/* One tick of a device. What light it gets and how far its own reaches is found out every
 * fourth tick, or at once while it turns. */
static void tick_glass(struct Glass* g, int number){
  /* While the picture is away to show what an iris has opened no time is lost. */
  if (g->on && play.look[0]) return;
  int now = (play.time + number & 3) == 0;
  if (now && g->kind != GLASS_SOURCE) look_around(g);
  if (g->kind == GLASS_IRIS){
    if (now && is_wanted(g->id)) mind(g);
    tick_iris(g);
    return;
  }
  if (now || g->angle != g->goal) measure(g);
  if (g->kind == GLASS_SOURCE) return;
  g->lit = num_toward(g->lit, g->level ? 256 : 0, 16);
  g->angle = num_toward(g->angle, g->goal, TURNS);
  if (g->lit == 256 && g->angle == g->goal && (g->angle & TURN - 1) == g->meant) game_do(g->id);
}

/* ---- What a hand can do to a crystal ----
 *
 * As far as the rest of the game is concerned a turner is a creature that nothing hurts, like the
 * strings of the harp: so a spit moves it as well as a hand does. */

/* Find the crystal that belongs to it. */
static void turner_begin(struct Beast* b){
  for (int i = 0; i < glasses; i++) if (glass[i].kind == GLASS_TURNER && glass[i].id == b->thing) b->a = i;
  b->timer = TURN_AGAIN;
}

/* It is worth an aim as long as light falls on it. */
static void turner_think(struct Beast* b){ b->shown = glass[b->a].level > 0; }

/* Its light is what one sees of it, and glass_draw draws that. */
static void turner_draw(struct Beast* b){ }

/* A touch turns it by an eighth, always the same way round. What falls through the lid from a fight in the hall above is
 * none, or the light would be gone and nobody would know why. */
static int turner_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points <= LINGERS || b->timer < TURN_AGAIN || b->far > TURN_FAR) return 0;
  b->timer = 0;
  glass[b->a].goal += EIGHTH;
  sound_play(SFX_LEVER, 220, 330);
  sound_play(SFX_CHOIR, 110, foes_note(foes_rainbow((glass[b->a].goal >> 7) % 7)));
  return 0;
}

/* What key E says and does there. */
static char* turner_use(struct Beast* b, int now){
  if (now) turner_struck(b, LINGERS + 1, 0, 0, 0);
  return "E";
}

/* Make what turns, stands and burns here known as kinds of creatures. */
void glass_init(void){
  struct Kind* k = beast_kind("turner", 99, 11 << 8, 0, turner_think, turner_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->begin = turner_begin;
  k->struck = turner_struck;
  k->use = turner_use;
}

/* ---- Doors and plates ---- */

/* Fill or clear a part of a slab, from `a` to `b` along it. */
static void change_slab(struct Slab* s, int a, int b, int fill){
  if (b <= a) return;
  for (int k = 0; k < (fill ? 5 : 1); k++){
    int cell = fill ? slab_cell(s, k * 2) : 0;
    int thick = fill ? 2 : SLAB_THICK;
    if (s->flat) scene_edit(EDIT_BOX, s->x + a, s->y + k * 2, b - a, thick, cell);
    else scene_edit(EDIT_BOX, s->x + k * 2, s->y + a, thick, b - a, cell);
  }
}

/* The gap grows from the middle, or closes to it. */
static void move_slab(struct Slab* s, int gap){
  int was = s->long_ - s->gap >> 1;
  int now = s->long_ - gap >> 1;
  int end = s->long_;
  if (gap > s->gap){
    change_slab(s, now, was, 0);
    change_slab(s, end - was, end - now, 0);
    if (s->gap == 0) change_slab(s, was, end - was, 0);
  } else {
    change_slab(s, was, now, 1);
    change_slab(s, end - now, end - was, 1);
    if (gap == 0) change_slab(s, now, end - now, 1);
  }
  s->gap = gap;
}

#define BESIDE 90                    /* cells: somebody who is closer to a door sees it open, */
#define IN_SIGHT 50                  /* and so does he if it is so far from the edges of the picture */
/* A door is about to open. The first time the picture goes there, unless he sees it anyway, and the door waits for that. One
 * that takes several flowers is shown in any case: that is what all the work was for. Returns 1 as long as it waits. */
static int is_awaited(struct Slab* s){
  int x = (s->x + (s->flat ? s->long_ : SLAB_THICK) / 2) << 8;
  int y = (s->y + (s->flat ? SLAB_THICK : s->long_) / 2) << 8;
  int seen = game_near(x, y, -IN_SIGHT);
  if (s->lag){
    s->lag--;
    return 1;
  }
  if (!s->shown){
    s->shown = 1;
    if ((s->n > 1 || (!seen && away(x >> 8, y >> 8, wick.x >> 8, wick.y >> 8) > BESIDE)) && thing_show(x >> 8, y >> 8, SHOWN_FOR)) s->wait = SLAB_WAITS;
  }
  if (seen) s->wait = 0;
  if (s->wait) s->wait--;
  return s->wait > 0;
}

/* What a door that is shut says: nothing about what opens it, for its beads show that. */
static char* slab_says(struct Slab* s){
  char* own = land_says(word_with(s->flat ? "hatch-#" : "slab-#", s->id), 0);
  return own ? own : s->n > 1 ? "Shut. The beads in it are cold." : "Shut. The bead in it is as large as a fist, and cold.";
}

#define BLINKS 70                    /* ticks for which its beads answer */
/* It has been asked, or hit: its beads blink, and the map shows what opens it, for as long as it is shut. */
static void ask_slab(struct Slab* s){
  s->struck = BLINKS;
  asked = s;
  thing_asked(s->id, num_max(s->n, 1));
}

/* A door opens and closes as its signals say, but not on Wick, and remembers when he has
 * gone through. */
static void tick_slab(struct Slab* s){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  if (s->struck) s->struck--;
  int across = s->flat ? y - s->y - SLAB_THICK / 2 : x - s->x - SLAB_THICK / 2;
  int along = s->flat ? x - s->x : y - s->y;
  int in_it = along > -14 && along < s->long_ + 14;
  /* One that shuts behind him lets him turn back as long as it has not: else he would stand before it, shut out. */
  int turns = s->n == 0 && s->passed && s->gap;
  if (!s->passed || turns){
    /* Through it is through it: from then on it stays as it is good for him. He may have
     * clung to it or to the wall above it while it opened, so all of its surroundings
     * count, and not only the doorway. In its middle he can only be while it is open: who
     * leans against it while it is shut is on a side as well. */
    int middle = s->gap ? 14 : 0;
    int side = across < -middle ? -1 : across > middle ? 1 : 0;
    if (num_abs(across) >= SLAB_NEAR || along <= -SLAB_NEAR || along >= s->long_ + SLAB_NEAR) s->side = 0;
    else if (side){
      if (s->side && s->side != side && (turns || s->gap > s->long_ / 2)) s->passed = !turns;
      s->side = side;
    }
    if (s->passed && s->n) game_do(s->thing);
  }
  int open = 1;
  for (int i = 0; i < num_max(s->n, 1); i++) if (!thing_signal(s->id + i)) open = 0;
  if (s->n == 0){
    if (s->passed && open) game_do(s->thing);
    open = !s->passed || open;
  } else open |= s->passed;
  int goal = open ? s->long_ : 0;
  /* Where several flowers have to be open at once that is all of the riddle, if only for a moment: nobody has to run as
   * well. */
  if (open && s->n > 1 && !s->passed){
    s->passed = 1;
    game_do(s->thing);
  }
  if (s->gap < goal) draught_opens(s->x, s->y, s->flat ? s->long_ : SLAB_THICK, s->flat ? SLAB_THICK : s->long_);
  if (goal == s->gap || (!open && in_it && num_abs(across) < 22)) return;
  if (open && is_awaited(s)) return;
  if (open && s == asked){
    thing_asked(0, 0);
    asked = NULL;
  }
  if (s->gap == 0 || s->gap == s->long_) sound_play(open ? SFX_GATE : SFX_CLANG, 180, 380);
  move_slab(s, num_toward(s->gap, goal, game_near(s->x << 8, s->y << 8, 150) ? open ? 4 : 6 : 400));
  if (!open && s->gap == 0) draught_anew();
  int k = num_random(2) ? s->long_ - s->gap >> 1 : s->long_ + s->gap >> 1;
  spark_burst(SPARK_FLAKE, (s->x + (s->flat ? k : 5)) << 8, (s->y + (s->flat ? 5 : k)) << 8, 3, 300, 0, 0, 40, skin_mix(236, 214, 255, 0), 1);
}

int glass_solved(int id){
  /* A flower shuts again: what counts is that he is through its door. */
  struct Slab* s = door_of(id);
  for (int i = 0; i < glasses && s; i++) if (glass[i].kind == GLASS_IRIS && glass[i].id == id) return s->passed;
  return thing_signal(id);
}

/* Whether somebody whose chest is at a place (1/256 cells) stands on a plate. */
static int stands_on(struct Press* p, int x, int y){
  return num_abs((x >> 8) - p->x) < PLATE_FEELS && (y >> 8) < p->y && (y >> 8) > p->y - 13;
}

/* A plate sends its signal while it is down, and that is a little longer than anybody
 * stands on it. */
static void tick_press(struct Press* p){
  int x;
  int y;
  int on = stands_on(p, wick.x, wick.y);
  if (!on && echo_at(&x, &y) && stands_on(p, x, y)){
    echo_helps();
    on = 1;
  }
  if (!game_done(p->thing)) thing_glint(p->x << 8, (p->y - 3) << 8, p->thing);
  if (on){
    if (!p->down){
      sound_play(SFX_LEVER, 220, 180);
      send_light(p->x, p->y - 4, p->id, HUE_SODIUM);
    }
    p->down = PRESS_LAG;
    game_do(p->thing);
  } else if (p->down && --p->down == 0) sound_play(SFX_LEVER, 160, 280);
  thing_send(p->id, p->down > 0);
}

/* Cracks run to both ends; and then it falls, first where it began. */
static void break_sheet(struct Sheet* s){
  int far = (++s->time - CRACKS_RUN) * FALLS;
  if (far < 0){
    for (int way = -1; way <= 1; way += 2){
      int k = s->hole + way * s->time * 2 + num_spread(3);
      if (k >= 0 && k < s->w - 3) scene_edit(EDIT_BOX, s->x + k, s->y + num_random(s->h), 3, 1, salt_cell(SALT_WHITE, SALT_EDGE));
    }
    if (s->time % 5 == 1) sound_play(SFX_GLASS, 110, 480 + num_random(200));
    return;
  }
  if (far == 0){
    sound_play(SFX_GLASS, 256, 200);
    sound_play(SFX_GLASS, 200, 140);
    game_shake(500);
  }
  for (int way = -1; way <= 1; way += 2){
    int a = num_max(way < 0 ? s->hole - far - FALLS : s->hole + far, 0);
    int b = num_min(way < 0 ? s->hole - far : s->hole + far + FALLS, s->w);
    if (b <= a) continue;
    scene_edit(EDIT_BOX, s->x + a, s->y, b - a, s->h, 0);
    foes_shatter((s->x + a) << 8, (s->y + 4) << 8, 3, 420, num_random(3));
  }
  if (far > s->w) game_do(s->thing);
}

/* It gives way where Wick stands on it. */
static void tick_sheet(struct Sheet* s){
  int in = (wick.x >> 8) - s->x;
  int above = s->y - (wick.y >> 8);
  if (s->thing < 0 || game_done(s->thing)) return;
  if (s->time) break_sheet(s);
  else if (in > EDGE_BEARS && in < s->w - EDGE_BEARS && above > 0 && above < STANDS_ON){
    s->hole = in;
    s->time = 1;
  }
}

#define TOUCHES 8                    /* cells from its side to Wick's chest */
/* What fire has got to it? A few places around it and in it are looked at in every tick; and Wick is fire
 * himself, wherever he touches it. Returns a hue other than that of its own flame, or -1. */
static int feels_fire(struct Candle* c){
  int down = (wick.y >> 8) - c->top;
  if (c->hue < 0 && !play.ember && !play.died && num_abs((wick.x >> 8) - c->x) < c->w / 2 + TOUCHES && down > -TOUCHES * 2 && down < c->foot - c->top) return saved.hue;
  for (int i = 0; i < 6; i++){
    int cell = world_at(c->x - c->w / 2 - 2 + num_random(c->w + 4), c->top - 6 + num_random(c->foot - c->top + 6));
    int mat = CELL_MAT(cell);
    if ((mat == FLAME || mat == BURNING) && COL_HUE(CELL_COL(cell)) != c->hue) return COL_HUE(CELL_COL(cell));
  }
  return -1;
}

#define WARMTH 34                    /* cells */
#define SIPS 6                       /* ticks for each point */
/* Whoever is close to its flame gets some of it. */
static void warm(struct Candle* c){
  int x = c->x << 8;
  int y = (c->top - 8) << 8;
  if (away(c->x, c->top - 8, wick.x >> 8, wick.y >> 8) > WARMTH || play.flame >= game_most()) return;
  if (c->time % SIPS == 0) flame_gain(1);
  if (c->time % 4 == 0) spark_add(SPARK_GLINT, x + num_spread(500), y + num_spread(1200), (wick.x - x) / 18, (wick.y - y) / 18, 18, fire_tone(c->hue, 5 + num_random(3)), 1 + (c->time >> 2 & 1) + SPARK_ADD);
}

/* It burns down row by row, and its wax runs. The last fire that got to it is the one whose hue it has. */
static void tick_candle(struct Candle* c){
  if (c->top >= c->foot){
    /* What is needed again is there again: but not under Wick, nor while a great one fights. */
    if (c->again && ++c->time > COOLS && !play.arena[2] && away(c->x, c->foot, wick.x >> 8, wick.y >> 8) > c->h){
      build_candle(c, 1);
      sound_play(SFX_PUFF, 90, 420);
      spark_fire(SPARK_GLINT, c->x << 8, c->top << 8, 12, 300, 0, 0, HUE_CARBON);
    }
    return;
  }
  if (c->fresh) c->fresh--;
  else {
    int hue = feels_fire(c);
    if (hue >= 0){
      c->hue = hue < HUES ? hue : HUE_CARBON;
      c->fresh = FRESH;
      scene_edit(EDIT_CLEAR, c->x, c->top - 6, 8, 0, 0);
      sound_play(SFX_WHOOSH, 130, 340);
      spark_fire(SPARK_SPARK, c->x << 8, (c->top - 4) << 8, 14, 500, 0, -300, c->hue);
    }
  }
  if (c->hue < 0) return;
  c->time++;
  warm(c);
  if (c->time % 3 == 0) scene_edit(EDIT_FIRE, c->x + num_spread(2), c->top - 5, 2, c->hue, 200);
  if (c->time % ROW_BURNS == 1) for (int i = -1; i <= 1; i++) scene_edit(EDIT_FORCE, c->x + i, c->top - (i ? 1 : 2), 0, CELL(BURNING, FLAME_COL(c->hue, 4)), 0);
  if (c->time % ROW_BURNS) return;
  /* The next row, and what glows above it, which is all of the wick at first: nobody can hold on
   * to where a candle was. */
  int above = c->time == ROW_BURNS ? 5 : 2;
  scene_edit(EDIT_BOX, c->x - c->w / 2, c->top - above, c->w, above + 1, 0);
  c->top++;
  if (c->top % 5 == 0){
    int side = c->top % 10 ? 1 : -1;
    scene_edit(EDIT_POUR, c->x + side * (c->w / 2 + 1), c->top + 3, 1, WAX, 200);
  }
  if (c->top < c->foot) return;
  c->time = 0;
  if (!c->again) game_do(c->thing);
  spark_burst(SPARK_DUST, c->x << 8, (c->foot - 3) << 8, 10, 200, 0, -120, 60, skin_mix(110, 104, 108, 0), 1);
  sound_play(SFX_PUFF, 110, 300);
}

void glass_blow_out(int x, int y, int far){
  for (int i = 0; i < candle_count; i++){
    struct Candle* c = &candles[i];
    if (c->hue < 0 || c->top >= c->foot || away(c->x, c->top, x >> 8, y >> 8) > far) continue;
    int dx = num_clamp(x - (c->x << 8), -90000, 90000);
    int dy = num_clamp(y - (c->top << 8), -90000, 90000);
    for (int k = 0; k < 14; k++){
      int time = 30 + num_random(20);
      spark_add(SPARK_GLINT, (c->x << 8) + num_spread(1200), (c->top - 4) << 8, dx / time + num_spread(80), dy / time + num_spread(80), time, fire_tone(c->hue, 3 + num_random(4)), 1 + (k & 1) + SPARK_ADD);
    }
    sound_play(SFX_PUFF, 200, 240);
    scene_edit(EDIT_CLEAR, c->x, c->top - 6, 8, 0, 0);
    for (int k = -1; k <= 1; k++) scene_edit(EDIT_FORCE, c->x + k, c->top - (k ? 1 : 2), 0, CELL(ROPE, CELL_COL(land_cell(ROPE, c->x, 0))), 0);
    c->hue = -1;
    c->fresh = FRESH;
  }
}

void glass_enter(void){ glass_rest(); }

/* What was opened for a while is shut again. */
void glass_rest(void){
  other = NULL;
  for (int i = 0; i < glasses; i++){
    struct Glass* g = &glass[i];
    if (g->kind == GLASS_SOURCE) continue;
    struct Slab* s = g->kind == GLASS_IRIS ? door_of(g->id) : NULL;
    g->on = s && s->n && game_done(s->thing);
    g->lit = g->on ? 256 : 0;
    g->keep = 0;
    g->from = 0;
    g->level = 0;
    g->sore = 0;
  }
  for (int i = 0; i < slab_count; i++){
    struct Slab* s = &slabs[i];
    s->side = 0;
    if (game_done(s->thing)) continue;
    s->passed = 0;
    /* One that has shut itself behind him lets him in once more, and the draught knows it from anywhere. */
    if (s->n == 0) move_slab(s, s->long_);
  }
  for (int i = 0; i < press_count; i++) presses[i].down = 0;
  for (int i = 0; i < candle_count; i++) if (candles[i].again && (candles[i].time || candles[i].top >= candles[i].foot)) build_candle(&candles[i], 1);
}

#define ASK_NEAR 40                  /* cells from its side */
char* glass_ask(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  struct Slab* best = NULL;
  int least = ASK_NEAR + 1;
  for (int i = 0; i < slab_count; i++){
    struct Slab* s = &slabs[i];
    int w = s->flat ? s->long_ : SLAB_THICK;
    int h = s->flat ? SLAB_THICK : s->long_;
    int far = num_max(num_max(s->x - x, x - s->x - w), 0) + num_max(num_max(s->y - y, y - s->y - h), 0);
    if (s->gap || far >= least) continue;
    best = s;
    least = far;
  }
  if (!best) return NULL;
  ask_slab(best);
  return slab_says(best);
}

int glass_knock(int x, int y){
  for (int i = 0; i < slab_count; i++){
    struct Slab* s = &slabs[i];
    if (s->gap || x < s->x || y < s->y || x >= s->x + (s->flat ? s->long_ : SLAB_THICK) || y >= s->y + (s->flat ? SLAB_THICK : s->long_)) continue;
    ask_slab(s);
    sound_play(SFX_GLASS, 130, 150);
    return 1;
  }
  return 0;
}

void glass_tick(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  read_lamps();
  for (int i = 0; i < glasses; i++) if (away(x, y, glass[i].x, glass[i].y) < AWAKE) tick_glass(&glass[i], i);
  for (int i = 0; i < press_count; i++) if (away(x, y, presses[i].x, presses[i].y) < AWAKE) tick_press(&presses[i]);
  for (int i = 0; i < slab_count; i++) if (away(x, y, slabs[i].x, slabs[i].y) < AWAKE) tick_slab(&slabs[i]);
  tick_sheet(&sheet);
  if (other) show_other();
  if (play.look[0]) return;
  for (int i = 0; i < candle_count; i++) if (away(x, y, candles[i].x, candles[i].foot) < AWAKE) tick_candle(&candles[i]);
}

/* ---- Looks ---- */

void glass_ray(int x0, int y0, int x1, int y1, int hue, int strong){
  int n = num_max(num_abs(x1 - x0), num_abs(y1 - y0)) / (strong > 200 ? 2 : 3);
  if (n < 2) return;
  int dx = ((x1 - x0) << 8) / n;
  int dy = ((y1 - y0) << 8) / n;
  for (int i = 1; i < n; i++){
    int x = (x0 << 8) + dx * i;
    int y = (y0 << 8) + dy * i;
    if (!game_near(x, y, 0)) continue;
    /* Dust drifts through it: it is never the same everywhere. */
    int w = num_sin(i * 57 + play.time * 9) + num_sin(i * 23 - play.time * 5) >> 11;
    int heat = num_clamp(2 + w + (strong >> 8), 0, 6);
    scene_speck(x, y, 256 + (w > 1 ? 2 : 1), fire_tone(hue, heat));
    if ((i * 7 + (play.time >> 2)) % 29 == 0) scene_speck(x - dy + (w << 7), y + dx, 257, fire_tone(hue, heat + 1));
  }
}

#define IRIS_SIGN 30                 /* cells from its middle up to the salt that it wants */
/* Does it want fire of a salt that he has, and has never got it? One that is as blue as the old light says nothing to
 * somebody who has not found the blue salt yet: he would think that he has to look for that first. */
static int is_untried(struct Glass* g){ return is_wanted(g->id) && !game_done(g->meant) && saved.salts >> g->hue & 1; }

/* Eight petals around a pupil. Shut they lie over it and leave only a bead of its colour free; open they
 * stand around a light, and go out one after another when they are about to close. In light of a wrong colour they shrink,
 * and the salt that they yield to hangs above them for a while. */
static void draw_iris(struct Glass* g){
  int x = g->x << 8;
  int y = g->y << 8;
  int open = g->lit;
  int turn = open * 90 >> 8;
  int lively = num_sin(play.time * 8 + g->id * 150) >> 6;
  int winces = g->sore > SORE_FOR - WINCES;
  /* Half open and without light it flutters: it would like to have more. */
  int half = open && !g->on && !g->from;
  if (winces || half) x += num_spread(160);
  skin_open();
  for (int i = 0; i < 16; i++) skin_ball(x + (num_cos(i * 64) * 9 >> 4), y + (num_sin(i * 64) * 9 >> 4), 420, i & 1 ? SKIN_BRASS : SKIN_LEATHER);
  skin_ball(x, y, 1900, SKIN_COAL);
  skin_layer = 2;
  if (open > 30) skin_ball(x, y, 200 + open * 4, SKIN_FIRE(g->hue, 7));
  skin_layer = 3;
  for (int i = 0; i < 8; i++){
    int a = i * 128 + turn;
    int c = num_cos(a);
    int s = num_sin(a);
    int in = 200 + open * 5;
    int out = winces ? 1050 : 1500 + open * 4 + (i & 1 ? 300 : 0) + lively;
    int counts = g->from || g->keep * 8 > i * KEEPS;
    int heat = half ? 1 + (i + (play.time >> 3) & 3) : open < 60 ? 1 + (i & 1) : counts ? 4 + (i & 1) : 1;
    skin_limb(x + (c * in >> 12), y + (s * in >> 12), 330, x + (c * out >> 12), y + (s * out >> 12), 130, SKIN_FIRE(g->hue, heat));
  }
  if (open <= 30) skin_ball(x, y, 480 + lively, SKIN_FIRE(g->hue, 5));
  skin_close(0);
  fire_lamp(x, y, open > 60 ? 14 : 8, g->hue, 330 + open * 2);
  if (g->sore && is_untried(g)) sign_show(g->x << 8, y - (IRIS_SIGN << 8), g->hue);
}

/* A crystal in a ring of brass, longer to the side to which it sends the light, and what holds the ring. */
static void draw_turner(struct Glass* g){
  int x = g->x << 8;
  int y = g->y << 8;
  int c = num_cos(g->angle);
  int s = num_sin(g->angle);
  int colour = g->lit > 40 ? SKIN_FIRE(g->hue, 4 + (g->lit >> 7)) : SKIN_ICE;
  skin_open();
  skin_limb(x, y + (g->hold > 0 ? 2300 : -2300), 380, x, y + (g->hold << 8), 380, SKIN_LEATHER);
  skin_layer = 1;
  for (int i = 0; i < 16; i++) skin_ball(x + (num_cos(i * 64) * 9 >> 4), y + (num_sin(i * 64) * 9 >> 4), i & 1 ? 330 : 520, SKIN_BRASS);
  skin_layer = 2;
  skin_limb(x, y, 900, x - (c * 5 >> 4), y - (s * 5 >> 4), 200, colour);
  skin_limb(x, y, 900, x + (c * 11 >> 4), y + (s * 11 >> 4), 160, colour);
  skin_layer = 3;
  skin_ball(x, y, 420, g->lit > 40 ? SKIN_FIRE(g->hue, 7) : SKIN_SPORE);
  skin_close(0);
  if (g->lit > 40) fire_lamp(x, y, 30, g->hue, g->lit * 4);
}

/* A window that has kept its light. */
static void draw_source(struct Glass* g){
  int x = g->x << 8;
  int y = g->y << 8;
  int waver = num_sin(play.time * 9) >> 7;
  skin_open();
  for (int i = 0; i < 7; i++){
    int a = 512 + 256 + (i - 3) * 95;
    int long_ = 3600 - num_abs(i - 3) * 500 + waver * 4;
    skin_layer = 1 + (i & 1);
    skin_limb(x, y + 1800, 620, x + (num_cos(a) * long_ >> 12), y + 1800 + (num_sin(a) * long_ >> 12), 150, SKIN_FIRE(g->hue, 4 + (i & 1) * 2));
  }
  skin_layer = 3;
  skin_ball(x, y, 900 + waver * 3, SKIN_FIRE(g->hue, 7));
  skin_close(0);
  fire_lamp(x, y, 48, g->hue, 1900 + waver * 4);
}

#define GLOWS 44                     /* cells from one place where a ray lights what is around it to the next */
/* The ray of a device, and the spot of light where it ends. */
static void draw_ray(struct Glass* g){
  int c = num_cos(g->angle);
  int s = num_sin(g->angle);
  int x = g->x + (c * g->far >> 12);
  int y = g->y + (s * g->far >> 12);
  if (g->level == 0 || g->lit < 60) return;
  glass_ray(g->x + (c * 11 >> 12), g->y + (s * 11 >> 12), x, y, g->hue, 256);
  for (int i = GLOWS / 2; i < g->far; i += GLOWS)
    if (game_near(g->x * 256 + c * i / 16, g->y * 256 + s * i / 16, 16)) fire_lamp(g->x * 256 + c * i / 16, g->y * 256 + s * i / 16, 13, g->hue, 330);
  if (g->far == RAY_FAR || !game_near(x << 8, y << 8, 20)) return;
  fire_lamp(x << 8, y << 8, 16, g->hue, 800);
  if (play.time % 5 == 0) spark_add(SPARK_GLINT, x << 8, y << 8, num_spread(200) - c / 24, num_spread(200) - s / 24, 16, fire_tone(g->hue, 6), 1 + SPARK_ADD);
}

#define STUDS 5
/* A plank of brass on a frame, with studs: they smoulder, one after the other, and all of them glow while somebody stands on
 * it. When he has gone they go out one by one, and when the last one does it comes up. */
static void draw_press(struct Press* p){
  int x = p->x << 8;
  int y = (p->y << 8) - (p->down ? 400 : 1100);
  skin_open();
  for (int i = -1; i <= 1; i += 2) skin_limb(x + i * 4300, (p->y << 8) - 1300, 480, x + i * 4300, (p->y << 8) + 200, 560, SKIN_LEATHER);
  skin_layer = 1;
  skin_limb(x - 3700, y, 620, x + 3700, y, 620, SKIN_BRASS);
  skin_layer = 2;
  for (int i = 0; i < STUDS; i++){
    int glows = p->down ? p->down * STUDS > i * PRESS_LAG ? 6 : 1 : 2 + ((play.time >> 3) % 9 == i) * 2;
    skin_ball(x + (i * 2 + 1 - STUDS) * 750, y - 200, 400, SKIN_FIRE(HUE_SODIUM, glows));
  }
  skin_close(p->down ? 3 : 0);
  fire_lamp(x, y - 900, 14, HUE_SODIUM, p->down ? 800 : 260);
}

void glass_bead(int x, int y, int hue, int lit, int size){
  skin_open();
  skin_ball(x, y, 1200 * size >> 8, lit ? SKIN_FIRE(hue, 3) : SKIN_BRASS);
  skin_layer = 2;
  skin_ball(x, y, 900 * size >> 8, lit ? SKIN_FIRE(hue, 5) : SKIN_COAL);
  skin_layer = 3;
  if (hue >= 0) skin_ball(x, y, (lit ? 460 : 640) * size >> 8, SKIN_FIRE(hue, lit ? 7 : 4));
  skin_close(0);
}

/* The beads on a door, dull until their flower is open. They hang there until the last of the door is gone. No lamp is lit
 * for them, or a flower beside a door would open in the light of its own bead. */
static void draw_beads(struct Slab* s){
  for (int i = 0; i < num_max(s->n, 1); i++){
    int hue = beads[s->id + i] - 1;
    int x;
    int y;
    if (hue < 0) continue;
    bead_place(s, i, &x, &y);
    glass_bead(x, y, hue, thing_signal(s->id + i) || (s->struck >> 3 & 1), 256);
  }
}

/* The flame of a candle: a drop of light that leans and stretches. */
static void draw_flame(struct Candle* c){
  int x = c->x << 8;
  int y = (c->top - 3) << 8;
  if (!game_near(x, y, 60)) return;
  int size = num_min(c->time * 8, 256);
  int waver = num_sin(play.time * 23 + c->x) >> 5;
  int lean = num_sin(play.time * 7 + c->x * 3) >> 3;
  skin_open();
  skin_limb(x, y, 5 * size, x + lean, y - (14 + (waver >> 6)) * size, size, SKIN_FIRE(c->hue, 4));
  skin_layer = 2;
  skin_limb(x, y, 3 * size, x + lean / 2, y - 9 * size, size / 2, SKIN_FIRE(c->hue, 6));
  skin_close(0);
  fire_lamp(x, y - 2000, 32, c->hue, size * 5 + (waver * size >> 8));
  if (play.time % 9 == 0) spark_add(SPARK_SPARK, x + lean, y - 3000, num_spread(60), -120 - num_random(120), 30, fire_tone(c->hue, 5), 1 + SPARK_ADD);
}

/* A wick that still glimmers, so that one sees also in the dark that there is something
 * which would like to burn. */
static void draw_glimmer(struct Candle* c){
  int x = c->x << 8;
  int y = (c->top - 4) << 8;
  int beats = num_sin(play.time * 9 + c->x * 5) + 4096 >> 5;
  if (!game_near(x, y, 20)) return;
  scene_speck(x, y, 2, fire_tone(HUE_CARBON, 3 + (beats >> 6)));
  fire_lamp(x, y - 600, 16, HUE_CARBON, 330 + beats);
  if (play.time % 50 == 0) spark_add(SPARK_DUST, x, y - 300, num_spread(20), -70, 50, skin_tone[SKIN_STONE], 1);
}

void glass_draw(void){
  for (int i = 0; i < glasses; i++){
    struct Glass* g = &glass[i];
    if (g->kind != GLASS_IRIS) draw_ray(g);
    else if (g->from == 1 && g->lit > 60) glass_ray(g->from_x, g->from_y, g->x, g->y, g->hue, 0);
    if (!game_near(g->x << 8, g->y << 8, g->kind == GLASS_IRIS ? 40 : 180)) continue;
    if (g->kind == GLASS_IRIS) draw_iris(g);
    else if (g->kind == GLASS_TURNER) draw_turner(g);
    else draw_source(g);
  }
  for (int i = 0; i < press_count; i++) if (game_near(presses[i].x << 8, presses[i].y << 8, 40)) draw_press(&presses[i]);
  for (int i = 0; i < slab_count; i++) if (slabs[i].gap < slabs[i].long_ && game_near(slabs[i].x << 8, slabs[i].y << 8, 140)) draw_beads(&slabs[i]);
  for (int i = 0; i < candle_count; i++){
    struct Candle* c = &candles[i];
    if (c->top >= c->foot) continue;
    if (c->hue >= 0) draw_flame(c);
    else draw_glimmer(c);
  }
}
