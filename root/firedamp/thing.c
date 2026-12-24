/* Props, switches, pick-ups and where enemies come from; see thing.h. Main
 * process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "light.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "script.h"
#include "strata.h"
#include "words.h"
#include "deep.h"
#include "sight.h"
#include "grip.h"
#include "draught.h"
#include "teach.h"
#include "thing.h"

/* Kinds of props. */
#define PROP_LAMP 1
#define PROP_GATE 2
#define PROP_HEARTH 3
#define PROP_TUBE 4
#define PROP_TABLET 5
#define PROP_CACHE 6
#define PROP_TALLY 7
#define PROP_ALTAR 8
#define PROP_SHRINE 9
#define PROP_GIFT 10
#define PROP_HEART 11
#define PROP_HINT 12
#define PROP_LIGHT 13
#define PROP_VENT 14
#define PROP_DOOR 15
#define PROP_WAY 16
#define PROP_ARENA 17
#define PROP_BOSS 18
#define PROP_NEST 19
#define PROP_BRAWL 20                /* state 0 nobody there yet, 1 on, 2 won; a: the wave */
#define PROP_BARS 21                 /* more: its brawl's place in props; a: rows that are down */
#define PROP_ZONE 22
#define PROP_DRAIN 23
#define PROP_FRAME 24
#define PROP_HUM 25
#define PROP_NICHE 26                /* state 0: it burns */
#define PROP_SIGN 27

/* What a gate waits for. */
#define GATE_IN 0                    /* three lamps */
#define GATE_ON 1                    /* the end of the boss */
#define GATE_DOWN 2                  /* the hearth */
#define GATE_BEHIND 3                /* nothing: it stands open, and shuts when the boss appears */

#define CACHE_NEAR 22                /* cells from the middle of a chest to Wick's, for whom it opens by itself */
#define LIES_FOR 40                  /* ticks for which a warm stone that somebody has let go of lies where it fell, */
#define ROLLS_FROM 90                /* and from how far away it then rolls to Wick, cells */

#define PROPS 160
/* A thing of the map that does something but is not a creature. What a and more are for
 * depends on its kind. */
struct Prop {
  int kind;                          /* 0: a free place */
  int thing;                         /* number on the map */
  int x;                             /* cells: the middle of its foot */
  int y;                             /* the row below it */
  int state;
  int timer;
  int value;
  int more;
  int w;                             /* its size, cells; for a brawl a place, see thing_outside */
  int h;
  int stamp;                         /* number in the look, or -1 */
  int a;
  int glows;                         /* for a door: green fire has been running through it, see mend */
};
static struct Prop props[PROPS];
static int prop_count;

static int signals[SIGNALS];
static int fallen[16];               /* a bit for each thing: gone until the next rest */
static int alive[16];                /* a bit for each thing: its enemy is about */
static int look_at;                  /* next thing to look at for enemies */

/* What the picture has gone to look at, see thing_show. */
static int show_time;                /* ticks since it began; 0: nothing is shown */
static int hearth_calls;             /* ticks until the picture shows the hearth that waits; 0: it does not call */
static int show_calls;               /* the picture is on its way to that hearth, which rings when it is there */
static int show_left;                /* ticks it stays there; 0: it is on its way back */
static int show_there;               /* it has arrived */
static int show_x;                   /* cells */
static int show_y;
static int show_flame;               /* what Wick had when it began */
static int show_prop = -1;           /* the prop that waits until it is looked at */
static int looked[2];                /* a bit for each signal: that has been shown, once is enough */

#define HAS(set, n) ((set)[(n) >> 5] >> ((n) & 31) & 1)
#define SET(set, n) ((set)[(n) >> 5] |= 1 << ((n) & 31))
#define UNSET(set, n) ((set)[(n) >> 5] &= ~(1 << ((n) & 31)))

int thing_same(char* a, char* b){
  int i = 0;
  while (a[i] && a[i] == b[i]) i++;
  return a[i] == b[i];
}

/* Read a signal of the map; those that do not exist are off. */
int thing_signal(int id){ return id > 0 && id < SIGNALS ? signals[id] : 0; }

/* A signal goes on or off, for whatever waits for it. */
void thing_send(int id, int on){
  if (id > 0 && id < SIGNALS) signals[id] = on;
}

int thing_find(char* kind, int value, int* x, int* y){
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, kind) || (value >= 0 && t->value != value)) continue;
    *x = t->x;
    *y = t->y;
    return i;
  }
  return -1;
}

void thing_moves(int thing, int x, int y){
  for (int i = 0; i < prop_count; i++){
    if (props[i].thing != thing) continue;
    props[i].x = x;
    props[i].y = y;
  }
}

/* ---- The painted parts of things, data/all.fig ---- */

#define PART_LANTERN 0
#define PART_LINK 1
#define PART_KEG 2
#define PART_BARREL 3
#define PART_LEVER_BASE 4
#define PART_LEVER_ARM 5
#define PART_BOWL 6
#define PART_COIL 7
#define PART_COIL_ON 8
#define PART_EYE_SHUT 9
#define PART_EYE_OPEN 10
#define PART_TALLY 11
#define PART_HEART 12
#define PART_SALT 13
#define PART_GIFT 14
#define PART_BELL 15
static char* part_names[16] = {
  "lantern", "link", "keg", "barrel", "lever-base", "lever-arm", "bowl", "coil", "coil-on", "eye-shut", "eye-open", "tally", "heart", "salt", "gift",
  "bell"
};
static int parts[16];

/* Enamel plates with a picture, by which a switch and its door belong together. The third
 * one shows a bell and is not used: there are real ones, and they open nothing. */
#define SIGNS 12
#define SIGN_BELL 3
static int signs[SIGNS];
static int plates[SIGNALS];          /* by signal: which of them, from 1; 0 for none */

/* One of them at its own size. */
static void put(int part, int x, int y, int angle){
  skin_part(parts[part], x, y, angle, 0, 256, 256);
}

/* Painted signs are parts like those of the creatures. */
static void put_sign(int n, int x, int y){
  skin_part(signs[n], x, y, 0, 0, 256, 256);
}

/* ---- Building ---- */

/* Its number among the painted pieces of this stratum, or -1. */
static int stamp_number(char* name){ return look_stamp_number(game_look, name); }

/* The ground below a place, looked for from a character above it. */
static int ground(int x, int y){
  return land_floor(x, num_max(y - 16, WORLD_RIM));
}

/* The first free row under the ceiling above a place. */
static int ceiling(int x, int y){
  int at = y + 8;
  while (at > WORLD_RIM && IS_FIRM(CELL_MAT(world_at(x, at)))) at--;
  while (at > WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(x, at - 1)))) at--;
  return at;
}

/* Rough ground would leave gaps under a prop: fill them. */
static void bed(int x, int y, int w){
  for (int i = x; i < x + w; i++)
    for (int j = 0; j < 14 && !IS_SOLID(CELL_MAT(world_at(i, y + j))); j++) world_put(i, y + j, land_cell(BRICK, i, y + j));
}

/* Chains and hooks of metal, unlike ropes and roots, would only be in the way. */
static int all_metal(struct Stamp* s){
  if (!s->cells) return 0;
  unsigned short* cells = (unsigned short*)((char*)game_look + s->cells);
  for (int i = 0; i < s->w * s->h; i++) if (cells[i] != STAMP_LEAVE && cells[i] != STAMP_CLEAR && CELL_MAT(cells[i]) != METAL) return 0;
  return 1;
}

/* Stand a stamp on the ground. Returns the row below it. */
static int stand(char* name, int x, int y, int mirror){
  int n = stamp_number(name);
  int floor = ground(x, y);
  if (n < 0) return floor;
  struct Stamp* s = LOOK_STAMP(game_look, n);
  /* On the lowest of three places, but not in a hole. */
  floor = num_min(num_max(floor, num_max(ground(x - s->w / 3, y), ground(x + s->w / 3, y))), floor + 5);
  if (s->cells) bed(x - s->w / 2, floor, s->w);
  land_stamp(s, x - s->w / 2, floor, mirror | (thing_same(name, "lamp") || thing_same(name, "clutter-f") ? STAMP_FLAT : 0));
  return floor;
}

/* A painted piece hangs from the ceiling above that place. */
static void hang(char* name, int x, int y){
  int n = stamp_number(name);
  if (n < 0) return;
  struct Stamp* s = LOOK_STAMP(game_look, n);
  land_stamp(s, x - s->w / 2, ceiling(x, y) + s->h, all_metal(s) ? STAMP_FLAT : 0);
}

/* A new entry in the list of props for a thing of the map. If there is no room for it,
 * the last one is used again: a map with that many is an error that shows. */
static struct Prop* prop(int kind, int thing, char* stamp){
  struct Thing* t = &land->thing[thing];
  if (prop_count >= PROPS) return &props[PROPS - 1];
  struct Prop* p = &props[prop_count++];
  p->kind = kind;
  p->thing = thing;
  p->x = t->x;
  p->y = t->y;
  p->state = 0;
  p->timer = 0;
  p->value = t->value;
  p->more = t->more;
  p->w = 0;
  p->h = 0;
  p->a = 0;
  p->glows = 0;
  p->stamp = stamp ? stamp_number(stamp) : -1;
  if (p->stamp >= 0){
    struct Stamp* s = LOOK_STAMP(game_look, p->stamp);
    p->w = s->w;
    p->h = s->h;
  }
  return p;
}

/* Show a door as far as it has sunk, in the cells of the world. */
static void put_door(struct Prop* p, int sunk){
  if (p->stamp >= 0){
    scene_edit(EDIT_DOOR, p->x - p->w / 2, p->y, p->stamp, sunk, p->h << 1);
    return;
  }
  /* A plain slab of metal: the row at its top goes when it sinks, and comes back
   * when it rises. */
  scene_edit(EDIT_BOX, p->x - p->w / 2, p->y - p->h, p->w, num_min(sunk, p->h), 0);
  if (sunk < p->h) scene_edit(EDIT_BOX, p->x - p->w / 2, p->y - p->h + sunk, p->w, p->h - sunk, CELL(METAL, CELL_COL(land_cell(METAL, p->x, p->y - 8))));
}

/* Green fire leaves plain metal behind where a door was painted: when the last of it is gone the picture is put back.
 * The glow behind its front is eight cells long, so that the rows looked at do not miss it. */
#define MEND_EVERY 8                 /* ticks */
#define MEND_CELLS 6
static void mend(struct Prop* p, int sunk){
  if (p->timer % MEND_EVERY) return;
  for (int y = p->y - p->h + sunk; y < p->y; y += MEND_CELLS)
    if (CELL_MAT(world_at(p->x, y)) == HOTMETAL) p->glows = 3;
  if (p->glows && --p->glows == 0) put_door(p, sunk);
}

/* The lid of a chest, all of it that is matter, is gone once that has been opened: nobody shall think that something
 * is in it still. */
#define LID_HIGH 6
static void lose_lid(struct Prop* p){ scene_edit(EDIT_BOX, p->x - p->w / 2, p->y - p->h, p->w, LID_HIGH, 0); }

/* A chest whose ground has burnt away or been dug out falls, with all its cells, until something bears it again. */
#define CHEST_BORNE 3                /* cells of its foot that have to stand on something */
#define CHEST_FAST 5                 /* rows in a tick at the most */
static void chest_falls(struct Prop* p){
  int left = p->x - p->w / 2;
  int most = num_min(p->a / 4 + 1, CHEST_FAST);
  int down = 0;
  for (; down < most; down++){
    int borne = 0;
    for (int i = 0; i < p->w; i++) borne += IS_FIRM(CELL_MAT(world_at(left + i, p->y + down)));
    if (borne >= CHEST_BORNE) break;
  }
  if (!down){
    if (p->a > 8 && game_near(p->x << 8, p->y << 8, 0)){
      sound_play(SFX_LAND, 220, 190);
      for (int side = -1; side <= 1; side += 2) spark_burst(SPARK_DUST, (p->x + side * p->w / 2) << 8, (p->y - 1) << 8, 5, 260, side * 200, -60, 26, skin_mix(120, 112, 104, 0), 1);
    }
    p->a = 0;
    return;
  }
  p->a++;
  scene_edit(EDIT_BOX, left, p->y - p->h, p->w, p->h, AIR);
  p->y += down;
  scene_edit(EDIT_DOOR, left, p->y, p->stamp, 0, 0);
}

/* The height of the opening above a place on the floor. */
static int opening(int x, int y){
  int h = 0;
  while (h < 120 && !IS_FIRM(CELL_MAT(world_at(x, y - 1 - h)))) h++;
  return h;
}

/* Bars that come down from above, with gaps that light and shots go through but
 * Wick does not. */
#define BARS_W 10
#define BARS_FAST 4                  /* rows in a tick */
static void put_bars(struct Prop* p, int from, int to){
  int cell = CELL(METAL, CELL_COL(land_cell(METAL, p->x, p->y - 8)));
  int top = p->y - p->h;
  for (int i = 0; i < BARS_W; i += 4) scene_edit(EDIT_BOX, p->x - BARS_W / 2 + i, top + from, 2, to - from, cell);
}

/* Is a place on the map in the room of a brawl or a frame, or at most `more` cells outside? */
static int in_room(struct Prop* p, int x, int y, int more){
  return x >= p->x - more && x < p->x + (p->value << TILE_SHIFT) + more && y >= p->y - more && y < p->y + (p->more << TILE_SHIFT) + more;
}

#define WAVE_BITES 128               /* in the last number of a foe: it comes only where a fight may ask for more */
/* Is that a foe who comes with a wave of a brawl, on this level? */
static int is_wave(struct Thing* t){ return thing_same(t->kind, "wave") && (!(t->more & WAVE_BITES) || game_bites()); }

/* What a line of the map stands for, put into the world. */
static void build(struct Thing* t, int n){
  char* k = t->kind;
  struct Prop* p;
  if (thing_same(k, "stamp")) stand(t->word, t->x, t->y, 0);
  else if (thing_same(k, "stampm")) stand(t->word, t->x, t->y, 1);
  else if (thing_same(k, "hang")) hang(t->word, t->x, t->y);
  else if (thing_same(k, "wall")){
    int s = stamp_number(t->word);
    if (s >= 0) land_stamp(LOOK_STAMP(game_look, s), t->x - LOOK_STAMP(game_look, s)->w / 2, t->y + LOOK_STAMP(game_look, s)->h / 2, 0);
  } else if (thing_same(k, "lamp")){
    p = prop(PROP_LAMP, n, "lamp");
    p->y = stand("lamp", t->x, t->y, 0);
  } else if (thing_same(k, "gate")){
    p = prop(PROP_GATE, n, "gate");
    p->y = stand("gate", t->x, t->y, 0);
  } else if (thing_same(k, "hearth")){
    p = prop(PROP_HEARTH, n, "hearth");
    p->y = stand("hearth", t->x, t->y, 0);
  } else if (thing_same(k, "tube")){
    p = prop(PROP_TUBE, n, "tube");
    p->y = stand("tube", t->x, t->y, 0);
    p->value = -1;
    for (int i = 0; i < SAYS; i++) if (thing_same(script_name[i], t->word)) p->value = i;
  } else if (thing_same(k, "tablet")){
    p = prop(PROP_TABLET, n, "tablet");
    p->y = stand("tablet", t->x, t->y, 0);
  } else if (thing_same(k, "cache")){
    p = prop(PROP_CACHE, n, "cache");
    p->y = stand("cache", t->x, t->y, 0);
  } else if (thing_same(k, "altar")){
    p = prop(PROP_ALTAR, n, "altar");
    p->y = stand("altar", t->x, t->y, 0);
  } else if (thing_same(k, "shrine")){
    p = prop(PROP_SHRINE, n, "altar");
    p->y = stand("altar", t->x, t->y, 0);
  } else if (thing_same(k, "gift")){
    p = prop(PROP_GIFT, n, "altar");
    p->y = stand("altar", t->x, t->y, 0);
  } else if (thing_same(k, "tally")) prop(PROP_TALLY, n, NULL);
  else if (thing_same(k, "heart")) prop(PROP_HEART, n, NULL);
  else if (thing_same(k, "hint")) prop(PROP_HINT, n, NULL);
  else if (thing_same(k, "light")) prop(PROP_LIGHT, n, NULL);
  else if (thing_same(k, "niche")) prop(PROP_NICHE, n, NULL);
  else if (thing_same(k, "way")) prop(PROP_WAY, n, NULL);
  else if (thing_same(k, "arena")) prop(PROP_ARENA, n, NULL);
  else if (thing_same(k, "boss")) prop(PROP_BOSS, n, NULL);
  else if (thing_same(k, "nest")) prop(PROP_NEST, n, NULL);
  else if (thing_same(k, "vent")){
    p = prop(PROP_VENT, n, NULL);
    p->a = land_material(t->word);
  } else if (thing_same(k, "door")){
    p = prop(PROP_DOOR, n, "door");
    p->y = ground(t->x, t->y);
    if (p->stamp < 0) p->w = 10;
    p->h = opening(t->x, p->y);
    for (int j = 0; j < p->h; j++) for (int i = 0; i < p->w; i++) world_put(p->x - p->w / 2 + i, p->y - 1 - j, land_cell(METAL, p->x + i, p->y - j));
  } else if (thing_same(k, "brawl")) prop(PROP_BRAWL, n, NULL);
  else if (thing_same(k, "zone")) prop(PROP_ZONE, n, NULL);
  else if (thing_same(k, "drain")) prop(PROP_DRAIN, n, NULL);
  else if (thing_same(k, "frame")) prop(PROP_FRAME, n, NULL);
  else if (thing_same(k, "hum")) prop(PROP_HUM, n, NULL);
  else if (thing_same(k, "sign")) prop(PROP_SIGN, n, NULL);
  else if (thing_same(k, "bars")){
    p = prop(PROP_BARS, n, NULL);
    p->y = ground(t->x, t->y);
    p->h = opening(t->x, p->y);
  } else if (!deep_thing(t, n) && strata[play.stratum].thing) strata[play.stratum].thing(t, n);
}

/* The number in props of what a signal works, or -1. */
static int worked_by(int id){
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind == PROP_DOOR && id >= p->value && id < p->value + num_max(p->more, 1)) return i;
    if ((p->kind == PROP_VENT && p->more == id) || (p->kind == PROP_DRAIN && p->value == id)) return i;
  }
  return -1;
}

/* Does it switch a signal when somebody works it? */
static int is_switch(struct Thing* t){
  return thing_same(t->kind, "lever") || thing_same(t->kind, "bowl") || thing_same(t->kind, "coil") || thing_same(t->kind, "eye");
}

/* Hand out the plates: first those the map asks for by their number, then the others, in the order of the map. */
static void hang_plates(void){
  int n = 0;
  int given = 1 << SIGN_BELL;
  for (int i = 0; i < SIGNALS; i++) plates[i] = 0;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_SIGN || !p->more) continue;
    plates[p->value & 63] = p->more;
    given |= 1 << p->more;
  }
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!is_switch(t) || t->value < 1 || t->value >= SIGNALS || plates[t->value]) continue;
    int w = worked_by(t->value);
    if (w < 0 || props[w].kind != PROP_DOOR) continue;
    /* When the map has asked for all of them some are used twice. */
    for (int tries = 0; tries <= SIGNS; tries++){
      n = n % SIGNS + 1;
      if (!(given >> n & 1)) break;
    }
    plates[t->value] = n;
  }
}

#define PLATE_RIM 2350               /* the light behind a plate, 1/256 cells */
#define KNOCK_NEAR 60                /* cells: a great one's hall answers only to somebody who wants to get out */
#define KNOCK_SHOWS 200              /* ticks for which a door shows its plates after a knock */
#define KNOCK_PEACE 100              /* ticks since somebody was hit, or since the bars of a fight went up: nothing answers
                                      * the stray shots of a fight, whose own words would be lost */
static int knocked;                  /* the number in props of the door that was hit last, */
static int knocked_time;             /* and how much longer it answers */
static int asked;                    /* the number of the one that he has asked last what opens it, and 1; OWN_DOOR for one that
                                      * only this stratum has; 0 for none: the map shows it */
#define OWN_DOOR (PROPS + 1)
static int asked_id;                 /* the first signal that it waits for, */
static int asked_n;                  /* and how many there are */

/* The plate of a signal, if it has one, with its middle at a place (1/256 cells). While the signal is on a green light burns
 * behind it, so that a door with two of them shows which one is still missing; `calls`: that one calls for it. */
static void draw_plate(int id, int x, int y, int calls){
  if (id < 1 || id >= SIGNALS || !plates[id]) return;
  int on = signals[id];
  skin_open();
  if (on) skin_ball(x, y, PLATE_RIM, SKIN_FIRE(HUE_COPPER, 4));
  else if (calls && play.time & 16) skin_ball(x, y, PLATE_RIM, SKIN_FIRE(HUE_SODIUM, 5));
  skin_layer = 2;
  put_sign(plates[id] - 1, x, y);
  skin_close(0);
  if (on) fire_lamp(x, y, 11, HUE_COPPER, 330);
}

void thing_plate(int id, int x, int y){ draw_plate(id, x << 8, y << 8, 0); }

void thing_build(void){
  char name[8];
  for (int i = 0; i < 16; i++) parts[i] = skin_figure(part_names[i]);
  for (int i = 0; i < 5; i++) name[i] = "sign-"[i];
  for (int i = 0; i < SIGNS; i++){
    int at = 5;
    if (i > 8) name[at++] = '1';
    name[at++] = '0' + (i + 1) % 10;
    name[at] = 0;
    signs[i] = skin_figure(name);
  }
  prop_count = 0;
  for (int i = 0; i < land->things; i++) build(&land->thing[i], i);
  hang_plates();
  /* Bars belong to the room they stand in or beside. */
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_BARS) continue;
    p->more = -1;
    for (int k = 0; k < prop_count; k++) if (props[k].kind == PROP_BRAWL && in_room(&props[k], p->x, p->y - 8, 40)) p->more = k;
  }
  /* Whatever can be used stands before every picture on the wall, also before those that
   * come after it on the map. */
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->stamp < 0 || p->kind == PROP_GATE || p->kind == PROP_DOOR) continue;
    land_stamp(LOOK_STAMP(game_look, p->stamp), p->x - p->w / 2, p->y, p->kind == PROP_LAMP ? STAMP_FLAT : 0);
  }
}

int thing_outside(int* x, int* y){
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_BRAWL || p->state != 1 || !p->w) continue;
    *x = p->w;
    *y = p->h;
    return 1;
  }
  return 0;
}

void thing_rest(void){
  for (int i = 0; i < 16; i++){
    fallen[i] = 0;
    alive[i] = 0;
  }
  /* A fight that was not won begins anew. */
  for (int i = 0; i < prop_count; i++)
    if (props[i].kind == PROP_ARENA || (props[i].kind == PROP_BRAWL && props[i].state == 1)) props[i].state = 0;
  if (strata[play.stratum].rest) strata[play.stratum].rest();
}

/* A heart with a signal is not there until that signal is on. */
static int kept_back(struct Prop* p){
  return p->kind == PROP_HEART && p->value > 0 && !signals[p->value & 63];
}

/* How many of the three lamps burn. */
static int lamps_lit(void){
  int l = saved.lamps[play.stratum] & LIT_LAMPS;
  return (l & 1) + (l >> 1 & 1) + (l >> 2 & 1);
}

void thing_enter(void){
  thing_rest();
  knocked_time = 0;
  asked = 0;
  look_at = 0;
  show_time = 0;
  hearth_calls = 0;
  show_calls = 0;
  show_prop = -1;
  looked[0] = 0;
  looked[1] = 0;
  thing_boss = -1;
  for (int i = 0; i < SIGNALS; i++) signals[i] = 0;
  /* What was switched on for good is still on. */
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (game_done(i) && is_switch(t)) signals[t->value & 63] = 1;
  }
  play.lamps_left = 3 - lamps_lit();
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind == PROP_LAMP && (saved.lamps[play.stratum] >> p->value & 1)) p->state = 2;
    if (p->kind == PROP_DOOR && p->stamp >= 0) put_door(p, p->a);
    if (p->kind == PROP_BRAWL && game_done(p->thing)) p->state = 2;
    if (p->kind == PROP_ZONE && game_done(p->thing)) thing_send(p->value, 1);
    /* What has opened a door for good stays on. */
    if (p->kind == PROP_DOOR && game_done(p->thing)) for (int k = 0; k < num_max(p->more, 1); k++) signals[p->value + k & 63] = 1;
    if (p->kind == PROP_HEARTH && (saved.lamps[play.stratum] & LIT_HEARTH)) p->state = 2;
    if (p->kind == PROP_GATE && (p->value == GATE_BEHIND || (saved.lamps[play.stratum] & (p->value == GATE_DOWN ? LIT_HEARTH : LIT_BOSS)))){
      p->state = 2;
      p->timer = p->h;
      put_door(p, p->h);
    }
  }
}

/* ---- What it is like to be near ---- */

/* Has the line of a speaking tube been heard in this story? */
static int heard(int line){ return saved.tubes[line >> 5] >> (line & 31) & 1; }

/* Cells from the hero to a place. */
static int away(int x, int y){
  int dx = num_clamp((wick.x >> 8) - x, -2000, 2000);
  int dy = num_clamp((wick.y >> 8) - y, -2000, 2000);
  return num_length(dx, dy);
}

/* ---- What happened elsewhere ---- */

#define SHOW_BEGINS 26               /* ticks in which one still sees what one has done */
#define SHOW_LOOK 80                 /* ticks a door is looked at */
#define SHOW_PAN 2900                /* the way there and back, 1/256 cells in a tick */
#define SHOW_FAR 300                 /* ticks after which it counts as being there in any case */
#define SHOW_BACK 200                /* and as being back */

int thing_shows(void){ return show_time != 0; }

int thing_show(int x, int y, int ticks){
  if (show_time || play.held || play.died || play.arena[2] || thing_signal(SIGNAL_FIGHT)) return 0;
  /* As close as the picture can get to it. */
  show_x = num_clamp(x, WORLD_RIM + SCREEN_W / 2, (land->width << TILE_SHIFT) - WORLD_RIM - SCREEN_W / 2);
  show_y = num_clamp(y, WORLD_RIM + SCREEN_H / 2, world->height - WORLD_RIM - SCREEN_H / 2);
  show_time = 1;
  show_there = 0;
  show_calls = 0;
  show_left = ticks;
  show_flame = play.flame;
  return 1;
}

/* After the end of a great one the picture shows the hearth that waits for its fire, if that is not in sight already:
 * whoever has just run up and down a hall for his life does not know any more which way he was going. */
#define CALL_WAITS 50                /* ticks he has for himself between that end and this */
#define CALL_LOOK 110                /* and ticks it is looked at */
/* When the picture has come to it, a bell of the Stokers rings once, soft and low: the music is silent after a great one
 * falls, and the bell is the call. Its pitch is a fourth below the bell's own D. */
#define CALL_LOUD 130
#define CALL_PITCH 192

/* Some time after the great one is gone the picture shows where the hearth is. */
static void tick_call(void){
  if (!hearth_calls || play.held || play.died || --hearth_calls) return;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_HEARTH || p->state || game_near(p->x << 8, (p->y - 20) << 8, -30)) continue;
    if (thing_show(p->x, p->y - 30, CALL_LOOK)) show_calls = 1;
    else hearth_calls = 1;
  }
}

/* Is a place about in the middle of the picture? */
static int centred(int x, int y){
  return num_abs(scene->view.x + SCREEN_W / 2 - x) < 24 && num_abs(scene->view.y + SCREEN_H / 2 - y) < 34;
}

#define RESTS 3                      /* ticks */
/* Has the picture come back? In the middle of it or, where a room is seen as a whole
 * and he stands at its side, at least in it, and it hardly moves any more. */
static int is_back(void){
  static int x;
  static int y;
  static int rests;
  int moved = num_abs(scene->view.x - x) + num_abs(scene->view.y - y);
  x = scene->view.x;
  y = scene->view.y;
  rests = moved < 3 && game_near(wick.x, wick.y, -30) ? rests + 1 : 0;
  return rests > RESTS || centred(wick.x >> 8, wick.y >> 8);
}

/* The picture leaves Wick, shows what he has just set going, and comes back. Nothing
 * can happen to him meanwhile. */
static void tick_show(void){
  if (!show_time) return;
  show_time++;
  play.held = 1;
  play.safe = num_max(play.safe, 30);
  play.flame = num_max(play.flame, show_flame);
  if (show_time < SHOW_BEGINS) return;
  play.pan = SHOW_PAN;
  if (show_left > 0){
    play.look[0] = show_x;
    play.look[1] = show_y;
    if (centred(show_x, show_y) || show_time > SHOW_FAR) show_there = 1;
    if (show_there && show_calls){
      show_calls = 0;
      sound_play(SFX_BELL, CALL_LOUD, CALL_PITCH);
    }
    if (show_there && --show_left == 0) show_time = SHOW_FAR;
    return;
  }
  play.look[0] = 0;
  if (!is_back() && show_time < SHOW_FAR + SHOW_BACK) return;
  show_time = 0;
  show_prop = -1;
  play.held = 0;
  play.pan = 0;
}

void thing_show_work(int id){
  int w = worked_by(id);
  if (w < 0 || HAS(looked, id)) return;
  struct Prop* p = &props[w];
  if (game_near(p->x << 8, (p->y - p->h / 2) << 8, -20)) return;
  if (!thing_show(p->x, p->y - p->h / 2, SHOW_LOOK)) return;
  show_prop = w;
  SET(looked, id);
}

#define GLINT_EVERY 170              /* ticks */
void thing_glint(int x, int y, int seed){
  if ((play.time + seed * 53) % GLINT_EVERY || !game_near(x, y, 0)) return;
  unsigned t = fire_tone(HUE_MAGNESIUM, 6);
  spark_add(SPARK_GLINT, x, y, 0, 0, 22, t, 2 + SPARK_ADD);
  for (int i = -1; i <= 1; i += 2){
    spark_add(SPARK_GLINT, x + i * 256, y, i * 60, 0, 18, t, 1 + SPARK_ADD);
    spark_add(SPARK_GLINT, x, y + i * 256, 0, i * 60, 18, t, 1 + SPARK_ADD);
  }
}

#define MARK_BEATS 34                /* ticks from one closing to the next, */
#define MARK_CLOSES 22               /* in the first of which they come nearer */
#define MARK_LONG 5                  /* cells */
void thing_mark(int x, int y, int r){
  int left = num_max(MARK_CLOSES - play.time % MARK_BEATS, 0);
  int from = (r << 8) + (r << 8) * left * left / (MARK_CLOSES * MARK_CLOSES);
  int to = from + (MARK_LONG << 8);
  for (int i = 0; i < 8; i++){
    int c = num_cos(i * TURN / 8 + TURN / 16);
    int s = num_sin(i * TURN / 8 + TURN / 16);
    int x0 = x + (c * (from >> 4) >> 8);
    int y0 = y + (s * (from >> 4) >> 8);
    int x1 = x + (c * (to >> 4) >> 8);
    int y1 = y + (s * (to >> 4) >> 8);
    skin_open();
    skin_limb(x0, y0, 360, x1, y1, 560, SKIN_GLOOM);
    skin_layer = 2;
    skin_limb(x0, y0, 130, x1, y1, 330, SKIN_FIRE(saved.hue, left ? 5 : 7));
    skin_close(0);
  }
}

/* Something new: a pause, a sound, its name, and the key for it (KEYS_ of teach.h), or -1. What it is good for is his to find
 * out, and written down on the page of what he has (Tab). The key goes on hanging over him until he has tried it. */
#define FOUND_KEYS 420               /* ticks, at most */
static void found(char* title, char* text, int keys){
  sound_sting(STING_FOUND);
  game_show(title, text);
  game_keys(keys);
  teach_keys(keys, FOUND_KEYS);
}

static short gift_keys[4] = {KEYS_DASH, KEYS_PUFF, KEYS_DASH, KEYS_SAIL};

/* The name of an icon that ends in a digit, "salt-3". */
static char* icon_name(char* first, int n){
  static char name[16];
  int i = 0;
  for (; first[i]; i++) name[i] = first[i];
  name[i] = '0' + n;
  name[i + 1] = 0;
  return name;
}

/* A lamp burns from now on. The saved game begins here, and the third one opens the
 * gate. */
#define MAP_SHOWN 420                /* ticks for which the key of the map hangs over him after his first */
static void light_lamp(struct Prop* p){
  int n;
  p->state = 2;
  saved.lamps[play.stratum] |= 1 << p->value;
  saved.rest = p->value;
  n = lamps_lit();
  play.lamps_left = 3 - n;
  sound_sting(STING_LAMP);
  game_announce("lamp-lit");
  /* The three in the corner of the picture and those on the gate say how many burn, unless this gate wants more than that. */
  char* own = strata[play.stratum].errand ? strata[play.stratum].errand(-1) : NULL;
  if (own) game_note(own);
  teach_keys(KEYS_MAP, MAP_SHOWN);
  spark_fire(SPARK_SPARK, p->x << 8, (p->y - p->h + 8) << 8, 50, 1500, 0, -400, HUE_CARBON);
  spark_fire(SPARK_EMBER, p->x << 8, (p->y - p->h + 8) << 8, 40, 700, 0, -200, HUE_CARBON);
  game_flash(40);
  game_line(SAY_CINDER_LAMP_1, n);
  flame_gain(100);
  game_save();
}

void thing_flame(int x, int y, int size, int hue, int seed){
  int t = play.time + seed * 37;
  skin_open();
  for (int k = 6; k >= 0; k--){
    int sway = num_sin(t * 29 + k * 190) * k >> 8;
    int lick = num_sin(t * 43 + k * 77 + seed * 200) >> 6;
    skin_ball(x + sway, y - k * (size * 5 / 8 + lick), size - k * size / 9, SKIN_FIRE(hue, num_clamp(6 - k + (k == 0), 1, 7)));
  }
  skin_layer = 2;
  skin_ball(x, y - size / 4, size * 5 / 8, SKIN_FIRE(hue, 7));
  skin_close(0);
}

/* The fire in a hearth: tongues that wander, in three flat colours like the one in the emblem above it, on a bed of
 * coals. (x, y) is the middle of the stone it burns on. Its bowl is 44 cells wide and 34 high. */
#define TONGUES 5
#define TONGUE_PARTS 7               /* discs one above the other */
#define COALS 9
#define HEARTH_STONE 6               /* cells from the ground up to the stone */
static short tongue_at[TONGUES] = {-3400, 3300, -1800, 1900, 0};     /* 1/256 cells beside the middle */
static short tongue_size[TONGUES] = {1100, 1250, 1750, 1600, 2300};  /* radius at its foot */
static void draw_hearth_fire(int x, int y){
  int t = play.time;
  skin_open();
  for (int i = 0; i < TONGUES; i++){
    int size = tongue_size[i];
    int step = size / 2 + (num_sin(t * (19 + i * 4) + i * 300) >> 5);
    for (int k = 0; k < TONGUE_PARTS; k++){
      int cx = x + tongue_at[i] + (num_sin(t * 15 - k * 110 + i * 250) * k >> 6);
      int cy = y - size * 7 / 8 - k * step;
      int r = size * (TONGUE_PARTS - k) / TONGUE_PARTS;
      skin_disc(DISC_EDGE, cx, cy, r, SKIN_HEARTH);
      skin_disc(DISC_INSIDE, cx, cy + size / 3, r * 3 / 4, SKIN_HEARTH + 1);
      if (k < TONGUE_PARTS - 3) skin_disc(DISC_GLITTER, cx, cy + size / 2, r * 3 / 8, SKIN_HEARTH + 2);
    }
  }
  for (int i = 0; i < COALS; i++){
    int glows = num_sin(t * 7 + i * 370) > 0 && i % 3;
    skin_ball(x + (i - COALS / 2) * 1130, y - 200 - (i & 1) * 300, 800, glows ? SKIN_HEARTH : SKIN_COAL);
  }
  skin_close(0);
}

/* Three lamps burn, so it goes up. */
static void open_gate(struct Prop* p){
  p->state = 1;
  p->a = 3;
  p->timer = 0;
  sound_play(SFX_GATE, 256, 256);
}

/* A creature of the map is not about any more: whatever it hung from is free again, and it may come once more. */
static void send_off(struct Beast* b){
  if (b->thing >= 0) UNSET(alive, b->thing);
  if (b->chain >= 0) chains[b->chain].used = 0;
  b->kind = NULL;
}

/* A creature of a wave that has got out of the room (some crawl out through any gap,
 * past the bars as well) would leave a fight behind that never ends: one that strays
 * too far dies out there. */
#define WAVE_STRAYS 24               /* cells outside the room */
static void end_strays(struct Prop* p){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->life <= 0 || b->thing < 0) continue;
    struct Thing* t = &land->thing[b->thing];
    if (!thing_same(t->kind, "wave") || !in_room(p, t->x, t->y, 0) || in_room(p, b->x >> 8, b->y >> 8, WAVE_STRAYS)) continue;
    beast_harm(b, 9999, HUES, b->x, b->y, 0, 0);
  }
}

/* One of a wave that has not noticed Wick for so long is given a push, so that nobody has to
 * look for a sleeper behind bars; most sleepers wake when they lose anything of their life. */
#define ROUSE_AFTER 300              /* ticks */
#define ROUSE_EVERY 120
static void rouse(struct Prop* p){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->thing < 0 || b->age < ROUSE_AFTER || b->sees || (b->age + i * 7) % ROUSE_EVERY) continue;
    struct Thing* t = &land->thing[b->thing];
    if (thing_same(t->kind, "wave") && in_room(p, t->x, t->y, 0)) b->life = num_clamp(b->most - 1, 1, b->life);
  }
}

/* A room that is shut for a fight frames the picture, in place of any PROP_FRAME: all of it is seen where it fits, and of
 * what is outside, where nothing comes from, only as much as its bars may take. */
#define BARS_OUT 32                  /* cells */
static void frame_room(struct Prop* p){
  int w = p->value << TILE_SHIFT;
  int h = p->more << TILE_SHIFT;
  int beside = w > SCREEN_W ? BARS_OUT : 0;
  int above = h > SCREEN_H ? BARS_OUT : 0;
  play.frame[0] = p->x - beside;
  play.frame[1] = p->y - above;
  play.frame[2] = p->x + w + beside;
  play.frame[3] = p->y + h + above;
}

/* Whoever leaps back out of a room before its bars are down has them between himself and the fight, and nobody in there
 * can get at him, nor he at them. Is Wick at such a place, or has he left the room by another way and is far from it? */
#define BRAWL_BEYOND 160             /* cells behind the bars, at their height */
#define BRAWL_FAR 120                /* cells from the room */
static int is_shut_out(struct Prop* p, int x, int y){
  if (!in_room(p, x, y, BRAWL_FAR)) return 1;
  int middle = p->x + (p->value << TILE_SHIFT) / 2;
  for (int i = 0; i < prop_count; i++){
    struct Prop* q = &props[i];
    if (q->kind != PROP_BARS || &props[q->more] != p || q->value || q->a < q->h) continue;
    if (y > q->y - q->h && y < q->y && (x < q->x) != (middle < q->x) && num_abs(x - q->x) < BRAWL_BEYOND) return 1;
  }
  return 0;
}

/* That fight is called off: whoever has come for it is gone, and all of them come again when he does. */
static void call_off(struct Prop* p){
  p->state = 0;
  p->timer = 0;
  for (int i = 0; i < land->things; i++)
    if (thing_same(land->thing[i].kind, "wave") && in_room(p, land->thing[i].x, land->thing[i].y, 0)) UNSET(fallen, i);
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->thing < 0 || !thing_same(land->thing[b->thing].kind, "wave") || !in_room(p, land->thing[b->thing].x, land->thing[b->thing].y, 0)) continue;
    spark_burst(SPARK_DUST, b->x, b->y, 16, 700, 0, -80, 34, skin_mix(40, 32, 60, 0), 2);
    send_off(b);
  }
}

/* A fight in a room: when it begins, whose turn it is, and when it is over. */
#define WAVE_WAIT 50                 /* ticks from the first sign of a foe until it is there */
#define BRAWL_CLEAR 16               /* cells from the room */
#define BRAWL_INSIDE 20              /* and so far in from its sides and its ceiling it begins */
#define BRAWL_OUT 40                 /* ticks for which Wick is shut out of it until it is called off */
static int brawl_out;                /* for how many he has been */
static int brawl_all;                /* all the foes of the one that goes on, */
static int brawl_left;               /* and those that Wick still has to do with there, the ones of later waves too */
static void tick_brawl(struct Prop* p){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  if (p->state == 0){
    /* Where he stands before he goes in, clear of the bars: there he is to wake if it goes wrong. */
    if (wick.mode == HERO_HOLDS && !in_room(p, x, y, BRAWL_CLEAR)){
      p->w = x;
      p->h = y;
    }
    /* Well inside; but the floor he walks on may be the lower edge of the room. */
    if (play.died || x < p->x + BRAWL_INSIDE || x >= p->x + (p->value << TILE_SHIFT) - BRAWL_INSIDE
        || y < p->y + BRAWL_INSIDE || y >= p->y + (p->more << TILE_SHIFT)) return;
    for (int i = 0; i < prop_count; i++)
      if (props[i].kind == PROP_BARS && &props[props[i].more] == p && num_abs(x - props[i].x) < 26) return;
    p->state = 1;
    p->a = 1;
    p->timer = 0;
    brawl_out = 0;
    sound_play(SFX_CLANG, 256, 170);
    sound_play(SFX_WARN, 180, 170);
    game_shake(900);
    return;
  }
  if (p->state != 1 || play.died) return;
  brawl_out = is_shut_out(p, x, y) ? brawl_out + 1 : 0;
  if (brawl_out > BRAWL_OUT){
    call_off(p);
    return;
  }
  game_alarm();
  thing_send(SIGNAL_FIGHT, 1);
  /* Whoever has climbed out of it by a shaft in its ceiling wants to see himself. */
  if (in_room(p, x, y, BRAWL_CLEAR)) frame_room(p);
  if (p->timer % 8 == 0) end_strays(p);
  rouse(p);
  int waves = 0;
  int left = 0;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!in_room(p, t->x, t->y, 0) || !is_wave(t)) continue;
    waves = num_max(waves, t->value);
    brawl_all++;
    if (HAS(fallen, i)) continue;
    if (t->value >= p->a) brawl_left++;
    if (t->value != p->a) continue;
    left++;
    if (HAS(alive, i)) continue;
    /* The dark gathers where it will come out. */
    if (p->timer < WAVE_WAIT){
      if (p->timer == 1) sound_play(SFX_SLURP, 150, 200 + num_random(60));
      int a = num_random(TURN);
      int d = 1500 - p->timer * 20;
      spark_add(SPARK_DUST, (t->x << 8) + num_cos(a) * d / 1024, (t->y << 8) + num_sin(a) * d / 1024, -num_cos(a) / 28, -num_sin(a) / 28, 22, skin_mix(34, 26, 52, 0), 2);
      if (p->timer % 3 == 0) spark_add(SPARK_GLINT, (t->x << 8) + num_spread(900), (t->y << 8) + num_spread(900), 0, 0, 14, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
      continue;
    }
    struct Beast* b = beast_spawn(t->word, t->x << 8, t->y << 8);
    if (!b) continue;
    b->thing = i;
    b->hunts = 1;
    deep_came(b);
    SET(alive, i);
    spark_burst(SPARK_DUST, b->x, b->y, 16, 700, 0, -80, 34, skin_mix(40, 32, 60, 0), 2);
  }
  if (left) return;
  p->a++;
  p->timer = 0;
  if (p->a <= waves) return;
  p->state = 2;
  game_do(p->thing);
  thing_send(SIGNAL_FIGHT, 0);
  /* A way that this has opened, if it is not in sight: go and look. */
  for (int i = 0; i < prop_count; i++){
    struct Prop* q = &props[i];
    if (q->kind == PROP_BARS && q->value && &props[q->more] == p && !game_near(q->x << 8, (q->y - q->h / 2) << 8, -20) && thing_show(q->x, q->y - q->h / 2, SHOW_LOOK)) show_prop = i;
  }
  sound_sting(STING_LAMP);
  mote_add(MOTE_FLAME, wick.x, wick.y - (24 << 8), 6);
  mote_embers(wick.x, wick.y - (24 << 8), 20 + 15 * waves);
  game_save();
}

/* The bars of a brawl go down when it begins and up when it is over; those with a
 * value the other way round, for a way that is shut until then. */
static void tick_bars(struct Prop* p){
  int state = p->more >= 0 ? props[p->more].state : 2;
  int goal = p->value ? (state == 2 ? 0 : p->h) : (state == 1 ? p->h : 0);
  if (p->a && !goal) draught_opens(p->x - BARS_W / 2, p->y - p->h, BARS_W, p->h);
  if (p->a == goal || (show_prop >= 0 && p == &props[show_prop] && !show_there)) return;
  /* Out of sight they are where they should be. */
  int fast = game_near(p->x << 8, p->y << 8, 100) ? BARS_FAST : 400;
  int was = p->a;
  if (was == 0 || was == p->h) sound_play(SFX_CLANG, fast == 400 ? 0 : 200, 200);
  p->a = num_toward(p->a, goal, fast);
  if (p->a > was) put_bars(p, was, p->a);
  else scene_edit(EDIT_BOX, p->x - BARS_W / 2, p->y - p->h + p->a, BARS_W, was - p->a, 0);
  if (goal && p->a == goal) draught_anew();
}

/* Is Wick in that doorway? */
static int in_doorway(struct Prop* p){
  int x = (wick.x >> 8) - p->x;
  int y = p->y - (wick.y >> 8);
  return num_abs(x) <= p->w >> 1 && y > 0 && y < p->h;
}

#define HINT_WORDS 20                /* a hint with a lower number shows keys, KEYS_ of teach.h, */
#define HINT_KEYS 56                 /* from so many cells away, */
#define HINT_KEYS_STAY 20            /* and for so many ticks longer */
#define HINT_AROUND 170              /* words come only to somebody who has been as close as that */
#define HINT_PATIENCE 4500           /* for so many ticks in all: whoever finds it out before never reads them */
/* Does something that is shut stand between Wick and a place at his height? */
static int is_shut_off(int x){
  int from = num_min(x, wick.x >> 8);
  int to = num_max(x, wick.x >> 8);
  int y = wick.y >> 8;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    int shut = p->kind == PROP_DOOR ? p->a < p->h / 2 : p->kind == PROP_GATE && (p->state == 0 || p->state == 4);
    if (shut && p->x > from && p->x < to && y < p->y + 8 && y > p->y - p->h - 8) return 1;
  }
  return 0;
}

/* A small fire that somebody keeps in a niche goes over to Wick when he needs it, but not through a wall. */
#define NICHE_NEAR 52                /* cells */
#define NICHE_GIVES 10               /* bits of flame */
#define NICHE_BACK 1500              /* ticks until it burns again */
static void tick_niche(struct Prop* p, int far){
  int x = p->x << 8;
  int y = p->y << 8;
  int part = num_max(far, 1);
  if (p->state == 0 && far < NICHE_NEAR && !play.died && play.flame < game_most() * 7 / 8 && grip_ray(x, y, (wick.x - x) / part, (wick.y - y) / part, far) < 0){
    p->state = 1;
    p->timer = 0;
    mote_add(MOTE_FLAME, x, y, NICHE_GIVES);
    spark_fire(SPARK_EMBER, x, y, 16, 600, 0, -200, HUE_CARBON);
    sound_play(SFX_WHOOSH, 200, 330);
  } else if (p->state == 1 && p->timer > NICHE_BACK){
    p->state = 0;
    sound_play(SFX_WHOOSH, 80, 380);
  }
}

/* Is Wick shut in with somebody, and this place (cells) outside of it? */
static int shut_out(int x, int y){
  if (play.arena[2]) return x < play.arena[0] || x >= play.arena[2] || y < play.arena[1] || y >= play.arena[3];
  for (int i = 0; i < prop_count; i++)
    if (props[i].kind == PROP_BRAWL && props[i].state == 1 && !in_room(&props[i], x, y, 0)) return 1;
  return 0;
}

/* A lamp that burns is a haven: beside it Wick's flame grows again, and nothing hurts him. Where he is shut in with
 * others it is neither lit nor gives him anything until it is over, or the best way to fight would be to stand still
 * beside it; only an ember finds help there all the same. */
#define LAMP_NEAR 52                 /* cells; from there he can also rest */
#define LAMP_GIVES 5                 /* 1/16 points in a tick */

/* A way out of the stratum is a place at the bottom of something, so many cells wide to each side: whoever gets there goes
 * on, and light in the colour of what is below shines up from it. */
#define WAY_HALF 34
static unsigned char way_hue[8] = {HUE_CARBON, HUE_CARBON, HUE_STRONTIUM, HUE_SODIUM, HUE_CRYOLITE, HUE_MAGNESIUM, HUE_SULPHUR, HUE_POTASSIUM};

/* What each kind of prop does by itself when Wick is about. */
#define HUM_LOUD 210                 /* right beside a machine, out of 256 */
static void tick_prop(struct Prop* p){
  int far = away(p->x, p->y - p->h / 2);
  p->timer++;
  if (p->kind == PROP_LAMP){
    int fx = p->x << 8;
    int fy = (p->y - p->h + 8) << 8;
    int fight = play.arena[2] || thing_signal(SIGNAL_FIGHT);
    if (play.ember && !shut_out(p->x, p->y - 8)) flame_offer(fx >> 8, fy >> 8);
    if (p->state == 0){
      if (far < 44 && !play.died && (!fight || play.ember)){
        p->state = 1;
        p->timer = 0;
        sound_play(SFX_WHOOSH, 130, 300);
        /* An ember is enough for a wick that has been soaked in oil, and gets its own flame back from it. */
        if (play.ember) play.ember = num_max(play.ember, 90);
      }
    } else if (p->state == 1){
      /* The fire goes over in an arc. */
      for (int i = 0; i < 2; i++){
        int k = (p->timer * 7 + i * 40) & 127;
        spark_add(SPARK_GLINT, wick.x + (fx - wick.x) * k / 128, wick.y + (fy - wick.y) * k / 128 - k * (128 - k), num_spread(60), num_spread(60), 18, fire_tone(saved.hue, 5), 2 + SPARK_ADD);
      }
      if (p->timer > 46) light_lamp(p);
    } else {
      if (far < LAMP_NEAR && !play.died){
        if (play.ember) flame_gain(20);
        if (!fight){
          play.flame = num_min(play.flame + LAMP_GIVES, game_most());
          play.safe = num_max(play.safe, 2);
        }
      }
      if (p->timer % 5 == 0 && game_near(fx, fy, 0)) spark_fire(SPARK_EMBER, fx + num_spread(900), fy - 500, 1, 130, 0, -170, HUE_CARBON);
    }
  } else if (p->kind == PROP_GATE){
    if (p->state == 0 || p->state == 4) mend(p, 0);
    if (p->state == 0){
      /* Where only the great one is fought there is nothing behind the gate that he came through in the story. */
      int lit = p->value == GATE_IN && !deep_boss ? 3 - play.lamps_left : 0;
      /* Its lights go on when Wick is near, even if the picture stands elsewhere, and when the picture visits it without him. */
      if (p->a < lit && (far < 150 || game_near(p->x << 8, p->y << 8, 0)) && p->timer > 26){
        p->a++;
        p->timer = 0;
        sound_play(SFX_SOCKET, 230, 200 + p->a * 56);
        spark_fire(SPARK_SPARK, p->x << 8, (p->y - p->h + p->a * 21) << 8, 16, 700, 0, 0, HUE_CARBON);
      }
      if (p->a == 3 && p->timer > 50) open_gate(p);
    } else if (p->state == 1 || p->state == 3){
      /* It sinks into the ground, or comes up again behind him: at once if nobody sees it, for each step of it is work. */
      if (!game_near(p->x << 8, p->y << 8, 100)) p->timer = num_max(p->timer, p->h);
      int sunk = p->state == 1 ? p->timer : p->h - p->timer * 2;
      put_door(p, num_clamp(sunk, 0, p->h));
      if (p->state == 1) draught_opens(p->x - p->w / 2, p->y - p->h, p->w, p->h);
      if (p->timer % 6 == 0) game_shake(300);
      if (p->timer % 3 == 0) spark_burst(SPARK_DUST, (p->x + num_spread(p->w / 2)) << 8, p->y << 8, 2, 260, 0, -60, 40, skin_mix(120, 108, 92, 0), 1);
      if (p->state == 1 && p->timer >= p->h){
        p->state = 2;
        game_do(p->thing);
      }
      if (p->state == 3 && p->timer * 2 >= p->h){
        p->state = 4;
        draught_anew();
      }
    }
  } else if (p->kind == PROP_DOOR){
    mend(p, p->a);
    int open = 1;
    for (int i = 0; i < num_max(p->more, 1); i++) if (!thing_signal(p->value + i)) open = 0;
    /* It sinks slowly, and he does not need all of it: whoever has gone through is not shut in behind it. */
    if (p->a && in_doorway(p)) game_do(p->thing);
    if (game_done(p->thing)) open = 1;
    int goal = open ? p->h : 0;
    if (p->a < goal) draught_opens(p->x - p->w / 2, p->y - p->h, p->w, p->h);
    if (show_prop >= 0 && p == &props[show_prop] && !show_there) goal = p->a;
    if (p->a != goal){
      if (p->a == 0 || p->a == p->h) sound_play(SFX_GATE, 200, 330);
      p->a = num_toward(p->a, goal, game_near(p->x << 8, p->y << 8, 100) ? 1 : 200);
      put_door(p, p->a);
      if (p->timer % 8 == 0) spark_burst(SPARK_DUST, (p->x + num_spread(5)) << 8, p->y << 8, 2, 200, 0, -40, 30, skin_mix(120, 108, 92, 0), 1);
      if (open && p->a == p->h) game_do(p->thing);
      if (!open && p->a == 0) draught_anew();
    }
  } else if (p->kind == PROP_HEARTH){
    if (p->state == 0 && (saved.lamps[play.stratum] & LIT_BOSS) && !deep_boss && far < 44 && !play.died && !play.held){
      p->state = 1;
      p->timer = 0;
      play.held = 1;
      if (play.ember) play.ember = num_max(play.ember, 200);
      sound_music(MUSIC_NONE);
      sound_play(SFX_WHOOSH, 200, 200);
    }
    int fx = p->x << 8;
    int fy = (p->y - 10) << 8;
    if (p->state == 1){
      play.held = 1;
      for (int i = 0; i < 4; i++){
        int k = (p->timer * 5 + i * 31) & 127;
        spark_add(SPARK_GLINT, wick.x + (fx - wick.x) * k / 128, wick.y + (fy - wick.y) * k / 128 - k * (128 - k), num_spread(80), num_spread(80), 20, fire_tone((k + i) & 7 ? saved.hue : num_random(8), 5), 2 + SPARK_ADD);
      }
      if (p->timer > 90){
        p->state = 2;
        p->timer = 0;
        saved.lamps[play.stratum] |= LIT_HEARTH;
        saved.rest = 3;
        play.held = 0;
        game_flash(110);
        game_shake(2600);
        spark_fire(SPARK_SPARK, fx, fy, 120, 2200, 0, -600, HUE_CARBON);
        sound_play(SFX_BLAST_BIG, 230, 160);
        flame_gain(1000);
        for (int i = 0; i < prop_count; i++) if (props[i].kind == PROP_GATE && props[i].value == GATE_DOWN) open_gate(&props[i]);
        game_hearth();
      }
    }
    if (p->state == 2){
      flame_offer(p->x, p->y - 10);
      if (game_near(fx, fy, 20)){
        scene_edit(EDIT_POUR, p->x + num_spread(17), p->y - HEARTH_STONE - 3, 3, FLAME, 60);
        if (p->timer % 3 == 0) spark_fire(SPARK_EMBER, fx + num_spread(5000), fy, 1, 200, 0, -260, HUE_CARBON);
      }
      if (far < 60){
        if (play.ember) flame_gain(20);
        play.flame = num_min(play.flame + 8, game_most());
        sound_loop(LOOP_FIRE, 200);
      }
    }
  } else if (p->kind == PROP_TUBE){
    if (p->value < 0) return;
    if (p->state == 0 && far < 44 && !play.held && !sound_voice() && !play.fight_near && !game_reading()){
      p->state = 1;
      p->timer = 0;
      game_say(p->value, 0);
    }
    if (p->state == 0 && !heard(p->value)) thing_glint(p->x << 8, (p->y - p->h + 8) << 8, p->thing);
    if (p->state == 1 && p->timer % 9 == 0 && sound_voice() > 40)
      spark_add(SPARK_EMBER, (p->x << 8) + num_spread(700), (p->y - p->h + 6) << 8, num_spread(100), -80, 40, fire_tone(HUE_CARBON, 5), 1 + SPARK_ADD);
  } else if (p->kind == PROP_HINT){
    /* Nobody wants to hear of what is behind a door before he is through. */
    if (p->state || far > HINT_AROUND || play.held || is_shut_off(p->x) || game_done(p->thing)) return;
    if (p->value < HINT_WORDS){
      if (far < HINT_KEYS) teach_keys(p->value, HINT_KEYS_STAY);
      return;
    }
    if (play.fight_near || thing_signal(SIGNAL_FIGHT) || (p->more && saved.lamps[play.stratum] >> (p->more - 1) & 1)) return;
    if (++p->a < HINT_PATIENCE || game_speaks()) return;
    struct Stratum* own = &strata[play.stratum];
    char* s = own->hints && p->value - HINT_WORDS < own->hint_count ? own->hints[p->value - HINT_WORDS] : NULL;
    if (!s) return;
    p->state = 1;
    game_do(p->thing);
    game_teach(s);
  } else if (p->kind == PROP_TABLET){
    if (!game_done(p->thing)) thing_glint(p->x << 8, (p->y - 13) << 8, p->thing);
  } else if (p->kind == PROP_CACHE){
    if (p->state == 0 && game_done(p->thing)){
      p->state = 2;
      lose_lid(p);
    }
    if (p->state == 0) thing_glint(p->x << 8, (p->y - 10) << 8, p->thing);
    if (p->state == 0 && p->stamp >= 0 && (p->a || p->timer % 8 == 0) && game_near(p->x << 8, p->y << 8, 100)) chest_falls(p);
    if (p->state == 0 && far < CACHE_NEAR){
      p->state = 2;
      game_do(p->thing);
      spark_burst(SPARK_DUST, p->x << 8, (p->y - p->h) << 8, 16, 700, 0, -400, 50, shade_tone[CELL_COL(world_at(p->x, p->y - p->h + 2))] & TONE_WHOLE, 2);
      lose_lid(p);
      sound_play(SFX_BUY, 200, 200);
      mote_embers(p->x << 8, (p->y - 12) << 8, p->value ? p->value : 20);
      spark_fire(SPARK_SPARK, p->x << 8, (p->y - 12) << 8, 24, 900, 0, -300, HUE_CARBON);
    }
  } else if (p->kind == PROP_TALLY || p->kind == PROP_HEART){
    if (p->state == 0 && game_done(p->thing)) p->state = 2;
    /* A warm stone that somebody lets go of can be seen for a moment, and then rolls to whoever sits by him. */
    int given = p->kind == PROP_HEART && p->value > 0;
    if (kept_back(p)) p->timer = 0;
    int lies = given && p->timer < LIES_FOR;
    if (p->state == 0 && given && !lies && far < ROLLS_FROM) p->x += wick.x >> 8 < p->x ? -1 : 1;
    /* Not in the middle of a fight that has closed its gates; but who gives him a stone fights no more. */
    if (p->state == 0 && far < 16 && (!play.arena[2] || given) && !lies){
      p->state = 2;
      game_do(p->thing);
      spark_fire(SPARK_SPARK, p->x << 8, p->y << 8, 40, 1200, 0, -100, HUE_SODIUM);
      if (p->kind == PROP_TALLY){
        saved.tallies |= 1 << p->value;
        if (saved.ring == 0) saved.ring = 2;
        game_show_tally(p->value);
      } else {
        saved.most += 10;
        flame_gain(1000);
        found("A warm stone", "Your flame grows larger.", -1);
      }
      game_save();
    }
  } else if (p->kind == PROP_ALTAR || p->kind == PROP_SHRINE || p->kind == PROP_GIFT){
    int fx = p->x << 8;
    int fy = (p->y - p->h - 9) << 8;
    int hue = p->kind == PROP_ALTAR ? p->value & 7 : HUE_CARBON;
    if (p->state == 0 && game_done(p->thing)) p->state = 2;
    if (p->state != 0) return;
    if (p->timer % 4 == 0 && game_near(fx, fy, 0)) spark_fire(SPARK_EMBER, fx + num_spread(1500), fy + num_spread(800), 1, 90, 0, -60, hue);
    /* Whoever touches the altar has it. */
    if (num_abs((wick.x >> 8) - p->x) > p->w / 2 || num_abs((wick.y >> 8) - (p->y - p->h / 2 - 8)) > p->h / 2 + 16 || play.held || play.ember) return;
    p->state = 2;
    game_do(p->thing);
    game_flash(60);
    spark_fire(SPARK_SPARK, fx, fy, 70, 1600, 0, -200, hue);
    if (p->kind == PROP_ALTAR){
      saved.salts |= 1 << hue;
      flame_hue(hue);
      found(word_hue[hue], word_hue_found[hue], KEYS_SALT);
      game_picture(icon_name("salt-", hue));
    } else if (p->kind == PROP_SHRINE){
      if (!saved.forms) saved.form = p->value;
      saved.forms |= 1 << p->value;
      saved.form = p->value;
      found(word_form[p->value], word_form_found[p->value], KEYS_SPECIAL);
      game_picture(game_form_icons[p->value]);
    } else {
      saved.gifts |= 1 << p->value;
      found(word_gift[p->value & 3], word_gift_found[p->value & 3], gift_keys[p->value & 3]);
    }
    flame_gain(1000);
    game_save();
  } else if (p->kind == PROP_VENT){
    if (p->more && !thing_signal(p->more)) return;
    if (p->a > 0 && p->timer % 4 == 0 && game_near(p->x << 8, p->y << 8, 90)) scene_edit(EDIT_POUR, p->x, p->y, num_clamp(p->value, 1, 8), p->a, 110);
  } else if (p->kind == PROP_ARENA){
    if (p->state != 0 || (saved.lamps[play.stratum] & LIT_BOSS) || play.died) return;
    int x = wick.x >> 8;
    int y = wick.y >> 8;
    int w = p->value << TILE_SHIFT;
    int h = p->more << TILE_SHIFT;
    if (x < p->x + 24 || x > p->x + w - 24 || y < p->y + 8 || y > p->y + h) return;
    /* A gate must not come up under Wick. */
    for (int i = 0; i < prop_count; i++){
      struct Prop* q = &props[i];
      if (q->kind == PROP_GATE && q->value == GATE_BEHIND && num_abs(x - q->x) < q->w / 2 + 18 && y > q->y - q->h - 12 && y < q->y + 12) return;
    }
    p->state = 1;
    play.arena[0] = p->x;
    play.arena[1] = p->y;
    play.arena[2] = p->x + w;
    play.arena[3] = p->y + h;
    play.rim = 0;
    for (int i = 0; i < prop_count; i++){
      struct Prop* q = &props[i];
      if (q->kind == PROP_GATE && q->value == GATE_BEHIND){
        q->state = 3;
        q->timer = 0;
        sound_play(SFX_GATE, 256, 300);
      }
      if (q->kind != PROP_BOSS) continue;
      struct Beast* b = beast_spawn(land->thing[q->thing].word, q->x << 8, q->y << 8);
      if (!b) continue;
      thing_boss = beast_number(b);
      deep_came(b);
      game_boss();
    }
  } else if (p->kind == PROP_NEST){
    if (game_done(p->thing) || play.died) return;
    if (p->timer < 150 || far > 190 || far < 36) return;
    p->timer = num_random(60);
    if (HAS(fallen, p->thing)) return;
    int n = 0;
    for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && beasts[i].f == p->thing + 1000) n++;
    if (n >= num_max(p->more, num_max(p->value, 1))) return;
    struct Beast* b = beast_spawn(land->thing[p->thing].word, p->x << 8, p->y << 8);
    if (b){
      deep_came(b);
      b->f = p->thing + 1000;
    }
  } else if (p->kind == PROP_NICHE) tick_niche(p, far);
  else if (p->kind == PROP_BRAWL) tick_brawl(p);
  else if (p->kind == PROP_BARS) tick_bars(p);
  else if (p->kind == PROP_ZONE){
    if (thing_signal(p->value) || play.died || far > num_max(p->more, 2) << TILE_SHIFT) return;
    thing_send(p->value, 1);
    game_do(p->thing);
  } else if (p->kind == PROP_DRAIN){
    if (thing_signal(p->value) && p->timer % 3 == 0 && game_near(p->x << 8, p->y << 8, 300)) scene_edit(EDIT_CLEAR, p->x, p->y, num_clamp(p->more, 2, 16), 0, 0);
  } else if (p->kind == PROP_FRAME){
    if (thing_signal(SIGNAL_FIGHT) || !in_room(p, wick.x >> 8, wick.y >> 8, 0)) return;
    play.frame[0] = p->x;
    play.frame[1] = p->y;
    play.frame[2] = p->x + (p->value << TILE_SHIFT);
    play.frame[3] = p->y + (p->more << TILE_SHIFT);
  } else if (p->kind == PROP_HUM){
    int reach = num_max(p->more, 1) << TILE_SHIFT;
    if (far < reach) sound_loop(p->value, HUM_LOUD * (reach - far) / reach);
  } else if (p->kind == PROP_WAY){
    int dx = num_abs((wick.x >> 8) - p->x);
    if (dx < WAY_HALF && num_abs((wick.y >> 8) - p->y) < 20 && !play.held && !play.died && play.time > 60) game_go(p->value);
    /* The draught goes down there, and takes sparks along. */
    if (p->timer % 3 == 0 && game_near(p->x << 8, p->y << 8, 60)){
      int from = num_spread(WAY_HALF - 4) << 8;
      spark_add(SPARK_GLINT, (p->x << 8) + from, (p->y - 40 - num_random(50)) << 8, -from / 60, 420 + num_random(200), 26, fire_tone(way_hue[p->value & 7], 4 + num_random(3)), 1 + num_random(2) + SPARK_ADD);
    }
  }
}

void thing_boss_dies(void){
  thing_boss = -1;
  saved.lamps[play.stratum] |= LIT_BOSS;
  mote_call();
  if (deep_boss) return;                                   /* this is not the story: the way to the hearth stays shut */
  play.arena[2] = 0;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_GATE || p->value == GATE_DOWN) continue;
    open_gate(p);
    if (p->value == GATE_ON) hearth_calls = CALL_WAITS;
  }
}

/* ---- Enemies come and go ---- */

/* Is it a thing that is a creature, and which? NULL if not. */
static char* creature_of(struct Thing* t){
  if (thing_same(t->kind, "foe")) return t->word;
  if (thing_same(t->kind, "lantern") || thing_same(t->kind, "keg") || thing_same(t->kind, "barrel") || thing_same(t->kind, "lever")
      || thing_same(t->kind, "bowl") || thing_same(t->kind, "coil") || thing_same(t->kind, "eye") || thing_same(t->kind, "callbell")) return t->kind;
  return NULL;
}

/* Is it a lamp of a hall in which none was ever lit? The floors of the deep shaft are made without them, but the hall of a
 * great one is that of the story. */
static int is_unlit(struct Thing* t){ return deep_boss && deep_mood == MOOD_DARK && thing_same(t->kind, "lantern"); }

#define COMES 150                    /* cells outside the picture at which a creature appears */
#define GOES 330                     /* and at which it is forgotten */

/* Creatures come into being where he is going, and are forgotten behind him. A few
 * things of the map are looked at in each tick. */
static void stream(void){
  char* name;
  for (int k = 0; k < 24 && land->things; k++){
    look_at = look_at + 1 < land->things ? look_at + 1 : 0;
    struct Thing* t = &land->thing[look_at];
    name = creature_of(t);
    if (!name || HAS(alive, look_at) || HAS(fallen, look_at) || is_unlit(t)) continue;
    if (!game_near(t->x << 8, t->y << 8, COMES)) continue;
    /* Not before the eyes of the player, unless everything is just beginning. */
    if (play.time > 30 && name == t->word && game_near(t->x << 8, t->y << 8, 12)) continue;
    struct Beast* b = beast_spawn(name, t->x << 8, t->y << 8);
    if (!b) continue;
    b->thing = look_at;
    deep_came(b);
    b->e = t->value;
    b->f = t->more;
    SET(alive, look_at);
    if (b->kind->begin) b->kind->begin(b);
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    /* Those around Wick stay when the picture leaves him to look at something else. */
    if (!b->kind || (b->kind->flags & KIND_BOSS) || b->far < GOES || game_near(b->x, b->y, GOES)) continue;
    send_off(b);
  }
}

void thing_fell(int thing){
  UNSET(alive, thing);
  SET(fallen, thing);
}

int thing_again(char* kind, int from, int to){
  int n = 0;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (!HAS(fallen, i) || t->x < from || t->x > to || !thing_same(t->kind, kind)) continue;
    UNSET(fallen, i);
    n++;
  }
  return n;
}

/* Everything of the map that is close enough lives on by a tick. */
void thing_tick(void){
  stream();
  tick_call();
  tick_show();
  /* Before any of them lives on, so that a lamp knows it, too, that comes before the brawl on the map. */
  int fight = 0;
  for (int i = 0; i < prop_count; i++) fight |= props[i].kind == PROP_BRAWL && props[i].state == 1 && !play.died;
  thing_send(SIGNAL_FIGHT, fight);
  brawl_all = 0;
  brawl_left = 0;
  if (knocked_time) knocked_time--;
  play.frame[2] = 0;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind == PROP_ARENA || p->kind == PROP_DOOR || p->kind == PROP_BRAWL || p->kind == PROP_BARS || p->kind == PROP_DRAIN || p->kind == PROP_FRAME || game_near(p->x << 8, p->y << 8, 160)) tick_prop(p);
  }
}

int thing_left(void){ return brawl_left; }

/* ---- Using ---- */

#define NOWHERE 999                  /* cells: farther than whatever can be used */
#define OLD_NEWS 100                 /* cells that something seems farther away when he has had all of it already */
#define READS_AFTER 140              /* ticks of play.fight, which is 120 at the most while an enemy sees him */
static int offer_far;                /* how far away that is */
static int offer_waits;              /* it cannot be used for as long as somebody fights here */
static int offer_hides;              /* it is a tablet, and an enemy sees him: hardly anybody reads then, and no key hangs over it
                                      * unless he stands still beside it. It is read all the same if the key is pressed, or a
                                      * lamp beside it would take that */
/* Has he heard or read it already? */
static int is_old_news(struct Prop* p){ return (p->kind == PROP_TUBE && heard(p->value)) || (p->kind == PROP_TABLET && game_done(p->thing)); }

/* What stands beside Wick and has a use, the nearest of them, or NULL. */
static struct Prop* offered(void){
  struct Prop* best = NULL;
  int least = NOWHERE;
  offer_far = NOWHERE;
  offer_waits = play.arena[2] || thing_signal(SIGNAL_FIGHT);
  if (play.held || play.died || play.ember) return NULL;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    int high;                        /* the height it is used at, above its foot */
    int reach;
    if (p->kind == PROP_LAMP && p->state == 2){
      high = 12;
      reach = LAMP_NEAR;
    } else if (p->kind == PROP_HEARTH && p->state == 2){
      high = 20;
      reach = 50;
    } else if (p->kind == PROP_TABLET){
      high = 10;
      reach = 40;
    } else if (p->kind == PROP_TUBE && p->value >= 0 && game_speaks() != p->value + 1){
      high = 14;
      reach = 40;
    } else continue;
    int far = away(p->x, p->y - high);
    if (far >= reach) continue;
    /* A tube that has been listened to, or a tablet that has been read, must not hide the lever beside it. */
    if (is_old_news(p)) far += OLD_NEWS;
    if (far >= least) continue;
    best = p;
    least = far;
  }
  offer_far = least;
  offer_hides = best && best->kind == PROP_TABLET && play.fight < READS_AFTER && play.still < THING_PONDERS;
  return best;
}

/* The same for the nearest creature or device beside Wick that offers something, if it is nearer
 * than that. Puts down where it stands. */
#define USE_REACH 44                 /* cells: also through the bars and thin walls behind which some of them stand */
static char* use_beast(int now, int* x, int* y){
  struct Beast* best = NULL;
  int least = num_min(USE_REACH, offer_far);
  if (play.held || play.died) return NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || !b->kind->use || b->far >= least || !b->kind->use(b, 0)) continue;
    best = b;
    least = b->far;
  }
  if (!best) return NULL;
  *x = best->x;
  *y = best->y - (best->kind->top ? best->kind->top << 8 : best->kind->radius);
  return best->kind->use(best, now);
}

/* What is done with offers nothing any more, but it still has an answer for whoever asks, and the nearest gives it. That
 * must not come before anything that does offer something: the key E does what the words beside it say. Returns 0 if
 * nothing answers. */
static int ask_beast(void){
  int from = -1;                     /* those up to so far away have had nothing to say */
  while (1){
    struct Beast* next = NULL;
    for (int i = 0; i < BEASTS; i++){
      struct Beast* b = &beasts[i];
      if (b->kind && b->kind->use && b->far > from && b->far < (next ? next->far : USE_REACH)) next = b;
    }
    if (!next) return 0;
    if (next->kind->use(next, 1)) return 1;
    from = next->far;
  }
}

/* The way out of the stratum that Wick is beside or above and can see: where it leads, or NULL. */
#define WAY_BESIDE 60                /* cells */
#define WAY_BELOW 230
static char* way_told(int* x, int* y){
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_WAY || play.held || play.died) continue;
    int dx = (wick.x >> 8) - p->x;
    int dy = (wick.y >> 8) - p->y;
    if (num_abs(dx) > WAY_BESIDE || dy > 20 || dy < -WAY_BELOW) continue;
    int far = num_length(dx, dy) + 1;
    if (grip_ray(p->x << 8, p->y << 8, dx * 256 / far, dy * 256 / far, far - 10) >= 0) continue;
    *x = p->x << 8;
    *y = (p->y - 60) << 8;
    return word_way[p->value];
  }
  return NULL;
}

static int hushed = -9;              /* the last tick in which thing_hush was called */
void thing_hush(void){ hushed = play.time; }

char* thing_offer(int* x, int* y){
  if (play.time >= hushed && play.time - hushed < 2) return NULL;
  char* s = deep_can(x, y);
  if (s) return s;
  struct Prop* p = offered();
  s = use_beast(0, x, y);
  if (s) return s;
  if (!p){
    s = strata[play.stratum].riddle ? strata[play.stratum].riddle(0, x, y) : NULL;
    if (!s) s = sight_offer(x, y);
    return s ? s : way_told(x, y);
  }
  *x = p->x << 8;
  *y = (p->y - p->h) << 8;
  /* Nobody rests in the middle of a fight. */
  return offer_waits || offer_hides || (is_old_news(p) && play.still < THING_PONDERS) ? NULL : "E";
}

/* Is this door or gate shut, and not about to open? */
static int is_shut(struct Prop* p){ return p->kind == PROP_DOOR ? !p->a && !game_done(p->thing) : p->state == 0 || p->state == 3 || p->state == 4; }

/* What a door says to whoever asks it with E, if it is not to be seen on it: the plates it bears shine up, and those of a
 * gate's three lamps that do not burn. A line that the stratum knows of, or one of the map's ("say door-N", N its signal);
 * or NULL. */
static char* told_of(struct Prop* p){
  if (p->kind != PROP_DOOR) return NULL;
  char* own = strata[play.stratum].shut ? strata[play.stratum].shut(p->value) : NULL;
  return own ? own : land_says(word_with("door-#", p->value), 0);
}

int thing_opener(int n, int* x, int* y){
  if (!asked || (asked < OWN_DOOR && !is_shut(&props[asked - 1]))) return 0;
  for (int k = 0; k < asked_n; k++){
    int id = asked_id + k & 63;
    int found = 0;
    if (thing_signal(id)) continue;
    for (int own = 0; strata[play.stratum].opener && strata[play.stratum].opener(id, own, x, y); own++){
      found = 1;
      if (n-- == 0) return 1;
    }
    if (found) continue;
    for (int i = 0; i < land->things; i++){
      struct Thing* t = &land->thing[i];
      /* The Cathedral has flowers and plates in its floor besides (stratum6.h). */
      if (t->value != id || (!is_switch(t) && !thing_same(t->kind, "iris") && !thing_same(t->kind, "plate"))) continue;
      found = 1;
      if (n-- > 0) continue;
      *x = t->x;
      *y = t->y;
      return 1;
    }
    /* What switches it is something that only this stratum has: then there is a goal about it, or its plate hangs above it. */
    if (!found && (draught_place(id, x, y) || thing_find("sign", id, x, y) >= 0) && n-- == 0) return 1;
  }
  return 0;
}

int thing_answers(int id, int n){
  struct Prop* p = &props[knocked];
  return knocked_time && knocked < PROPS && p->kind == PROP_DOOR && p->value == id && num_max(p->more, 1) == n ? knocked_time : 0;
}

void thing_asked(int id, int n){
  if (!n && asked != OWN_DOOR) return;
  asked = n ? OWN_DOOR : 0;
  asked_id = id;
  asked_n = n;
}

/* Number n of the props answers, or with PROPS something that only this stratum has: with a sound, and with words, if it has
 * any, for whoever has asked it (key) and not only hit it. */
static void answer(int n, char* text, int sound, int key){
  if (n < PROPS && props[n].kind == PROP_DOOR){
    asked = n + 1;
    asked_id = props[n].value;
    asked_n = num_max(props[n].more, 1);
  }
  knocked = n;
  knocked_time = KNOCK_SHOWS;
  sound_play(sound, 150, 170);
  if (text && key) game_note(text);
  /* The map shows what opens it. */
  int x;
  int y;
  if (key && !text && thing_opener(0, &x, &y)) teach_keys(KEYS_MAP, MAP_SHOWN);
}

/* The door or gate that Wick stands before and that is shut, or -1. Of two behind each other it is the nearer one. */
#define DOOR_NEAR 40                 /* cells from its side */
#define DOOR_OVER 24                 /* and above it or below it: some stand on a step */
static int shut_beside(void){
  int y = wick.y >> 8;
  int best = -1;
  int least = DOOR_NEAR + 1;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    int far = num_abs((wick.x >> 8) - p->x) - p->w / 2;
    if ((p->kind != PROP_DOOR && p->kind != PROP_GATE) || far >= least) continue;
    if (y > p->y + DOOR_OVER || y < p->y - p->h - DOOR_OVER || !is_shut(p)) continue;
    best = i;
    least = far;
  }
  return best;
}

void thing_use(void){
  int x;
  int y;
  if (deep_use()) return;
  struct Prop* p = offered();
  if (use_beast(1, &x, &y)) return;
  if (!p){
    if (play.held || play.died) return;
    if (strata[play.stratum].riddle && strata[play.stratum].riddle(1, &x, &y)) return;
    int looks = sight_offer(&x, &y) != NULL;
    if (!looks && ask_beast()) return;
    int door = looks ? -1 : shut_beside();
    char* own = looks || door >= 0 || !strata[play.stratum].ask ? NULL : strata[play.stratum].ask();
    if (door >= 0) answer(door, told_of(&props[door]), SFX_CLANG, 1);
    else if (own) answer(PROPS, own, SFX_MENU_MOVE, 1);
    /* Even where there is nothing he hears that the key has been heard. */
    else if (!sight_use()) sound_play(SFX_NO, 80, 330);
    return;
  }
  if (offer_waits) sound_play(SFX_NO, 160, 256);
  else if (p->kind == PROP_TABLET){
    char* s = word_tablet(play.stratum, p->value);
    if (s) game_read(s);
    game_do(p->thing);
  } else if (p->kind == PROP_TUBE) game_say(p->value, 1);
  else {
    saved.rest = p->kind == PROP_LAMP ? p->value : 3;
    game_rest();
  }
}

void thing_knock(int x, int y, int mat, int hue){
  if (knocked_time > KNOCK_SHOWS / 2 || play.fight < KNOCK_PEACE) return;      /* it has just answered, or was not asked */
  /* A shot that has flown on out of the picture must not be answered: nobody would know what is meant. */
  if (!game_near(x << 8, y << 8, 0)) return;
  int own = strata[play.stratum].knock && strata[play.stratum].knock(x, y, mat, hue);
  if (own) answer(PROPS, NULL, mat == METAL ? SFX_CLANG : SFX_SPAT, 0);
  if (own || mat != METAL) return;
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind != PROP_DOOR && p->kind != PROP_GATE) continue;
    if (num_abs(x - p->x) > p->w / 2 + 3 || y > p->y + 2 || y < p->y - p->h - 2) continue;
    /* In the middle of a fight nobody asks for the way out, and there is none where only the great one is fought. */
    if (thing_boss >= 0 && (deep_boss || num_abs((wick.x >> 8) - p->x) > KNOCK_NEAR)) return;
    if (!is_shut(p)) continue;
    answer(i, NULL, SFX_CLANG, 0);
    return;
  }
}

/* ---- Looks ---- */

/* An eye of the dark, as those who fight for it have them: it looks at Wick, and blinks now and then. */
static void draw_eye(int x, int y, int r, int seed){
  int dx = num_clamp(wick.x - x, -30000, 30000);
  int dy = num_clamp(wick.y - y, -30000, 30000);
  int l = num_length(dx, dy) + 1;
  if ((play.time + seed * 31) % 97 < 6){
    skin_limb(x - r * 3 / 4, y, r * 2 / 7, x + r * 3 / 4, y, r * 2 / 7, SKIN_COAL);
    return;
  }
  skin_ball(x, y, r, SKIN_COAL);
  skin_layer++;
  skin_ball(x, y, r * 5 / 7, SKIN_FIRE(HUE_STRONTIUM, 4));
  skin_layer++;
  skin_ball(x + dx * (r * 2 / 7) / l, y + dy * (r * 2 / 7) / l, r / 3, SKIN_FIRE(HUE_STRONTIUM, 7));
}

/* That eye in a ring of black iron, on whatever is shut for as long as a fight goes on: its size out of 256, and whether it
 * is awake. */
static void draw_lock(int x, int y, int size, int wakes, int seed){
  skin_layer = 4;
  skin_ball(x, y, 2400 * size >> 8, SKIN_GLOOM);
  skin_layer = 5;
  skin_ball(x - 70, y - 70, 2050 * size >> 8, SKIN_IRON);
  skin_layer = 6;
  skin_ball(x, y, 1850 * size >> 8, SKIN_GLOOM);
  skin_layer = 7;
  if (wakes) draw_eye(x, y, 1700 * size >> 8, seed);
  else skin_limb(x - 1100, y, 170, x + 1100, y, 170, SKIN_IRON);
}

void thing_lock(int x, int y, int seed){
  int wakes = thing_signal(SIGNAL_FIGHT);
  skin_open();
  draw_lock(x, y, 190, wakes, seed);
  skin_close(0);
  if (wakes) fire_lamp(x, y, 12, HUE_STRONTIUM, 420);
}

/* The bars that have come down: three rods of black iron with points, thorns on both sides, so that nobody takes them for
 * a ladder, and an eye in the middle of them, which is awake for as long as the fight goes on. The cells behind them have
 * the colour of the place, which is hard to see. */
#define BARS_POINT 2600              /* 1/256 cells: the length of their points */
#define THORNS_APART 9               /* cells from one to the next, which is on the other side */
#define BARS_EYE 24                  /* cells from the lower end of the bars to the eye */
static void draw_bars(struct Prop* p){
  int x = p->x << 8;
  int top = (p->y - p->h) << 8;
  int foot = top + (p->a << 8);
  int neck = num_max(foot - BARS_POINT, top);
  int wakes = p->more >= 0 && props[p->more].state == 1;
  int eye = foot - (BARS_EYE << 8);
  skin_open();
  for (int i = -1; i <= 1; i++){
    int at = x + i * 1024;
    skin_layer = 1;
    skin_limb(at, top, 580, at, neck, 580, SKIN_GLOOM);
    skin_limb(at, neck, 580, at, foot, 60, SKIN_GLOOM);
    skin_layer = 2;
    skin_limb(at - 190, top, 110, at - 190, neck, 110, SKIN_IRON);
  }
  skin_layer = 3;
  for (int k = 1; k * THORNS_APART < p->a - 4; k++){
    int side = k & 1 ? 1 : -1;
    int y = foot - (k * THORNS_APART << 8);
    int root = x + side * 1100;
    skin_limb(root, y, 700, root + side * 1900, y + 1300, 60, SKIN_GLOOM);
    skin_limb(root + side * 250, y - 260, 170, root + side * 1900, y + 1200, 70, SKIN_IRON);
  }
  if (eye > top) draw_lock(x, eye, 256, wakes, p->x);
  skin_close(0);
  if (wakes) fire_lamp(x, eye, 16, HUE_STRONTIUM, 520 + (num_sin(play.time * 22) >> 4));
}

/* Those with whom Wick is shut in but who are out of the picture: at its edge, on their side, a red eye like that of
 * the bars looks their way. */
#define EYE_IN 8                     /* cells from the edge to its middle */
#define EYE_OUT 3                    /* and so far outside somebody has to be */
static void draw_eyes(struct Prop* p){
  int x0 = scene->view.x;
  int y0 = scene->view.y;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->thing < 0 || game_near(b->x, b->y, EYE_OUT)) continue;
    struct Thing* t = &land->thing[b->thing];
    if (!thing_same(t->kind, "wave") || !in_room(p, t->x, t->y, 0)) continue;
    int x = num_clamp(b->x, x0 + EYE_IN << 8, x0 + SCREEN_W - EYE_IN << 8);
    int y = num_clamp(b->y, y0 + EYE_IN << 8, y0 + SCREEN_H - EYE_IN << 8);
    int dx = num_clamp(b->x - x, -30000, 30000);
    int dy = num_clamp(b->y - y, -30000, 30000);
    int l = num_length(dx, dy) + 1;
    skin_open();
    if ((play.time + i * 31) % 97 < 6) skin_limb(x - 800, y, 330, x + 800, y, 330, SKIN_COAL);           /* it blinks */
    else {
      skin_ball(x, y, 1150, SKIN_COAL);
      skin_layer = 2;
      skin_ball(x, y, 820, SKIN_FIRE(HUE_STRONTIUM, 4));
      skin_layer = 3;
      skin_ball(x + dx * 330 / l, y + dy * 330 / l, 380, SKIN_FIRE(HUE_STRONTIUM, 7));
    }
    skin_close(0);
  }
}

/* How long it goes on: at the lower edge of the picture, where a great one has its life, there is an eye for each of them,
 * and it shuts when he falls. */
#define COUNT_APART 9                /* cells from one to the next, */
#define COUNT_UP 8                   /* and up from the edge */
static void draw_count(void){
  int x = ((scene->view.x + SCREEN_W / 2) << 8) - (brawl_all - 1) * COUNT_APART * 128;
  int y = (scene->view.y + SCREEN_H - COUNT_UP) << 8;
  skin_open();
  for (int i = 0; i < brawl_all; i++, x += COUNT_APART << 8){
    skin_layer = 1;
    skin_limb(x - 700, y, 420, x + 700, y, 420, SKIN_COAL);
    if (i < brawl_left){
      for (int side = -1; side <= 1; side += 2){
        skin_limb(x, y, 800, x + side * 900, y, 260, SKIN_COAL);
        skin_layer = 2;
        skin_limb(x, y, 520, x + side * 880, y, 60, SKIN_FIRE(HUE_STRONTIUM, 4));
        skin_layer = 1;
      }
      skin_layer = 3;
      skin_ball(x, y, 250, SKIN_FIRE(HUE_STRONTIUM, 7));
    } else {
      skin_layer = 2;
      skin_limb(x - 800, y, 120, x + 800, y, 120, SKIN_IRON);
    }
  }
  skin_close(0);
}

/* Where somebody is about to come out of the dark a pair of such eyes opens first. */
static void draw_coming(struct Prop* p){
  int open = num_min(p->timer * 10, 300);
  for (int i = 0; i < land->things && p->timer < WAVE_WAIT; i++){
    struct Thing* t = &land->thing[i];
    int x = t->x << 8;
    int y = t->y << 8;
    if (t->value != p->a || !is_wave(t) || HAS(fallen, i) || !in_room(p, t->x, t->y, 0) || !game_near(x, y, 9)) continue;
    skin_open();
    skin_ball(x, y, open * 6, SKIN_COAL);
    skin_layer = 2;
    skin_limb(x - 1150, y - open, open, x - 450, y, open, SKIN_FIRE(HUE_STRONTIUM, 4));
    skin_limb(x + 1150, y - open, open, x + 450, y, open, SKIN_FIRE(HUE_STRONTIUM, 4));
    skin_close(0);
    fire_lamp(x, y, 14, HUE_STRONTIUM, open);
  }
}

/* Only its outline, like the empty flames in the corner of the picture: a pale flame with a bright middle would look
 * like one that burns already. */
#define GHOST_PARTS 5                /* balls one above the other */
#define GHOST_LINE 270               /* 1/256 cells: how thick the outline is */
void thing_ghost(int x, int y, int seed){
  int t = play.time + seed * 37;
  int breath = num_sin(t * 7) >> 5;
  skin_open();
  for (int inside = 0; inside < 2; inside++){
    skin_layer = 1 + inside;
    for (int k = 0; k < GHOST_PARTS; k++){
      int sway = num_sin(t * 13 + k * 190) * k >> 8;
      int r = 1060 - k * 190 + (breath >> 1) - inside * GHOST_LINE;
      if (r > 0) skin_ball(x + sway, y - k * 640 + inside * 60, r, inside ? SKIN_GLOOM : SKIN_FIRE(HUE_CRYOLITE, breath > 60 ? 4 : 3));
    }
  }
  skin_close(0);
  fire_lamp(x, y - 1200, 22, HUE_CRYOLITE, 330 + breath * 2);
  if (t % 26 == 0) spark_add(SPARK_GLINT, x + num_spread(1100), y - 1400, num_spread(50), -130, 60, fire_tone(HUE_CRYOLITE, 4), 1 + SPARK_ADD);
}

/* A chest that has been opened: the lid is thrown back, below it is the dark in which nothing is left, and the lock is
 * gone from the front, where it is painted on the wall. */
static void draw_opened(struct Prop* p){
  int x = p->x << 8;
  int edge = (p->y - p->h + LID_HIGH) << 8;
  skin_open();
  skin_limb(x - 2900, edge - 2100, 520, x + 2650, edge - 2100, 520, SKIN_WOOD);
  skin_ball(x - 250, edge + 650, 760, SKIN_WOOD);
  skin_layer = 2;
  skin_limb(x - 2900, edge - 2560, 210, x + 2650, edge - 2560, 210, SKIN_BRASS);
  skin_limb(x - 2450, edge - 1100, 620, x + 2200, edge - 1100, 620, SKIN_COAL);
  skin_limb(x - 2450, edge - 350, 520, x + 2200, edge - 350, 520, SKIN_COAL);
  skin_close(0);
}

/* The part of a prop that is not cells of the world: flames, plates, painted pieces
 * that move. */
static void draw_prop(struct Prop* p){
  int x = p->x << 8;
  int y = p->y << 8;
  int waver = (num_sin(play.time * 27 + p->thing * 100) + num_sin(play.time * 41 + p->thing * 60)) >> 8;
  if (p->kind == PROP_LAMP){
    int fy = y - ((p->h - 10) << 8);
    if (p->state != 2){
      if (!thing_signal(SIGNAL_FIGHT) || play.ember) thing_ghost(x, fy, p->thing);
      else {
        /* As long as he is shut in with somebody the lamp is not to be had either: the eye of the bars sits on it, too. */
        skin_open();
        draw_lock(x, fy - 500, 190, 1, p->thing);
        skin_close(0);
        fire_lamp(x, fy - 500, 12, HUE_STRONTIUM, 420 + waver * 2);
      }
      return;
    }
    thing_flame(x, fy, 1250, HUE_CARBON, p->thing);
    fire_lamp(x, fy - 1200, 40, HUE_CARBON, 1500 + waver * 5);
  } else if (p->kind == PROP_GATE){
    if (p->state != 0) return;
    int answers = knocked_time && p == &props[knocked] && p->value == GATE_IN;
    for (int i = 0; i < (answers ? 3 : p->a); i++){
      int sy = y - ((p->h - 20 - i * 21) << 8);
      if (i >= p->a){
        thing_ghost(x, sy + 700, p->thing + i);
        continue;
      }
      skin_open();
      skin_ball(x, sy, 900, SKIN_FIRE(HUE_CARBON, 5));
      skin_layer = 2;
      skin_ball(x, sy, 560, SKIN_FIRE(HUE_CARBON, 7));
      skin_close(0);
      fire_lamp(x, sy, 13, HUE_CARBON, 700 + waver * 4);
    }
  } else if (p->kind == PROP_DOOR){
    int top = p->y - p->h + p->a;
    if (p->y - top < 18) return;
    if (p->stamp >= 0){
      /* The lens in its head: amber while it waits, green as soon as it moves. */
      int hue = p->a ? HUE_COPPER : HUE_SODIUM;
      int ly = (top + 7) << 8;
      skin_open();
      skin_ball(x, ly, 700, SKIN_FIRE(hue, 3));
      skin_layer = 2;
      skin_ball(x - 120, ly - 120, 380, SKIN_FIRE(hue, 6));
      skin_close(0);
      fire_lamp(x, ly, 9, hue, 360 + waver * 2);
    }
    for (int i = 0; i < num_max(p->more, 1); i++){
      int py = p->y - 24 - i * 17 + p->a;
      if (py <= top + 20 || py >= p->y - 7) continue;
      if (plates[p->value + i & 63]) draw_plate(p->value + i, x, py << 8, knocked_time && p == &props[knocked]);
      else if (strata[play.stratum].plate) strata[play.stratum].plate(p->value + i, x, py << 8);
    }
  } else if (p->kind == PROP_SIGN) draw_plate(p->value, x, y, 0);
  else if (p->kind == PROP_CACHE && p->state == 2) draw_opened(p);
  else if (p->kind == PROP_BARS){
    if (p->a > 12) draw_bars(p);
  } else if (p->kind == PROP_HEARTH){
    if (p->state != 2) return;
    draw_hearth_fire(x, y - (HEARTH_STONE << 8));
    fire_lamp(x, y - 5000, 48, HUE_CARBON, 1900 + waver * 6);
    fire_lamp(x, y - 14000, 40, HUE_CARBON, 700 + waver * 3);
  } else if (p->kind == PROP_TUBE){
    int loud = p->state ? sound_voice() : 0;
    int warm = p->state ? 180 + loud * 3 : 90;
    fire_lamp(x, y - ((p->h - 8) << 8), 9, HUE_SODIUM, warm);
  } else if (p->kind == PROP_TALLY || p->kind == PROP_HEART){
    if (p->state != 0 || kept_back(p)) return;
    int bob = num_sin(play.time * 11 + p->thing * 200) >> 5;
    int hue = p->kind == PROP_TALLY ? HUE_SODIUM : HUE_STRONTIUM;
    skin_open();
    if (p->kind == PROP_TALLY){
      /* It turns on its wire: seen from the side it is thin. */
      int turn = num_cos(play.time * 13 + p->thing * 90) >> 4;
      skin_part(parts[PART_TALLY], x, y + bob - 1800, 0, turn < 0, num_max(num_abs(turn), 40), 256);
    } else skin_part(parts[PART_HEART], x, y + bob, num_sin(play.time * 7) >> 7, 0, 256 + waver / 2, 256 + waver / 2);
    skin_close(0);
    if (play.time % 9 == 0) spark_add(SPARK_GLINT, x + num_spread(1300), y + bob + num_spread(1300), 0, -30, 20, fire_tone(hue, 6), 1 + SPARK_ADD);
    fire_lamp(x, y + bob, 11, hue, 520 + waver * 3);
  } else if (p->kind == PROP_ALTAR || p->kind == PROP_SHRINE || p->kind == PROP_GIFT){
    if (p->state != 0) return;
    int hue = p->kind == PROP_ALTAR ? p->value & 7 : HUE_CARBON;
    int bob = num_sin(play.time * 9) >> 5;
    int cy = y - ((p->h + 9) << 8) + bob;
    skin_open();
    if (p->kind == PROP_ALTAR){
      skin_part(parts[PART_SALT], x, cy, num_sin(play.time * 6) >> 7, 0, 256, 256);
      skin_tint = fire_tint(hue);
    } else if (p->kind == PROP_GIFT) put(PART_GIFT, x, cy, play.time * 3 & (TURN - 1));
    else {
      /* A form is a small sun with a ring of sparks around it. */
      for (int i = 0; i < 12; i++){
        int a = play.time * 7 + i * TURN / 12;
        skin_ball(x + (num_cos(a) * 7 >> 4), cy + (num_sin(a) * 3 >> 4), 230, SKIN_FIRE(i & 1 ? HUE_SODIUM : hue, 5));
      }
      skin_layer = 2;
      skin_ball(x, cy, 820, SKIN_FIRE(hue, 6));
      skin_ball(x - 200, cy - 200, 420, SKIN_FIRE(hue, 7));
    }
    skin_close(0);
    fire_lamp(x, cy, 30, hue, 1250 + waver * 5);
  } else if (p->kind == PROP_LIGHT){
    if (deep_mood != MOOD_DARK) fire_lamp(x, y, p->more ? p->more : 20, p->value & 7, 800 + waver * 2);
  } else if (p->kind == PROP_WAY){
    fire_lamp(x, y + 1500, 46, way_hue[p->value & 7], 1500 + waver * 4);
    fire_lamp(x, y - 13000, 34, way_hue[p->value & 7], 600 + waver * 3);
  } else if (p->kind == PROP_NICHE && p->state == 0){
    thing_flame(x, y + 1500, 850, HUE_CARBON, p->thing);
    fire_lamp(x, y, 20, HUE_CARBON, 900 + waver * 4);
  }
}

/* What of the map can be seen, and the light it gives. */
void thing_draw(void){
  /* What is shown shall be seen, however dark it is there. */
  if (show_time && show_left > 0) fire_lamp(show_x << 8, show_y << 8, 34, HUE_CARBON, num_clamp((show_time - SHOW_BEGINS) * 12, 0, 700));
  for (int i = 0; i < prop_count; i++){
    struct Prop* p = &props[i];
    if (p->kind == PROP_BRAWL && p->state == 1){
      draw_eyes(p);
      draw_coming(p);
      draw_count();
    }
    if (p->kind == PROP_HEART && p->value > 0) continue;
    if (game_near(p->x << 8, p->y << 8, 130)) draw_prop(p);
  }
}

void thing_draw_stones(void){
  for (int i = 0; i < prop_count; i++) if (props[i].kind == PROP_HEART && props[i].value > 0) draw_prop(&props[i]);
}

/* ---- Props that can be hit ---- */

/* They count as creatures of a calm kind that no aim is taken at, but do not
 * think much. Their numbers from the map are in e and f. */
#define FOOT(b) ((b)->y + (b)->kind->radius)

/* Stand on the ground, and fall when it is gone. */
static void rest_on_ground(struct Beast* b){
  int x = b->x >> 8;
  int y = FOOT(b) >> 8;
  if (IS_FIRM(CELL_MAT(world_at(x, y))) || IS_FIRM(CELL_MAT(world_at(x - 3, y))) || IS_FIRM(CELL_MAT(world_at(x + 3, y)))){
    if (b->vy > 700) beast_harm(b, 60, HUES, b->x, b->y, 0, 0);
    b->vy = 0;
    b->vx = 0;
    return;
  }
  b->vy = num_min(b->vy + 46, 1300);
  b->y += b->vy;
}

/* They are put on the ground, wherever the map has them exactly. */
static void keg_begin(struct Beast* b){
  if (b->thing >= 0) b->y = ground(b->x >> 8, b->y >> 8) * 256 - b->kind->radius;
}

/* A keg falls when what it stands on is gone, and otherwise waits. */
static void keg_think(struct Beast* b){
  rest_on_ground(b);
}

/* A barrel of oil, or a keg of powder. */
static void keg_draw(struct Beast* b){
  skin_open();
  put(b->kind->name[0] == 'b' ? PART_BARREL : PART_KEG, b->x, FOOT(b), 0);
  skin_close(b->flash);
}

/* A keg stands where a way has fallen in: whatever rubble lies within KEG_CLEARS cells goes up with it, and some of its
 * stones fly. */
#define KEG_CLEARS 58
#define KEG_STONES 46                /* places that are looked at for one */
static void keg_clears(int x, int y){
  for (int i = 0; i < KEG_STONES; i++){
    int dx = num_spread(KEG_CLEARS * 2 / 3);
    int dy = num_spread(KEG_CLEARS * 2 / 3);
    int cell = world_at(x + dx, y + dy);
    if (CELL_MAT(cell) == RUBBLE) spark_carry(x + dx << 8, y + dy << 8, dx * 14 + num_spread(200), dy * 10 - 500 - num_random(500), cell);
  }
  scene_edit(EDIT_TURN, x, y, KEG_CLEARS, RUBBLE, AIR);
}

/* Oil runs out of a barrel and burns; powder goes off, in the colour of what has set
 * fire to it. */
static void keg_dies(struct Beast* b){
  int x = b->x >> 8;
  int y = b->y >> 8;
  if (b->thing >= 0) thing_fell(b->thing);
  if (b->kind->name[0] == 'b'){
    scene_edit(EDIT_POUR, x, y, 9, OIL, 230);
    scene_edit(EDIT_FIRE, x, y, 4, b->burning ? b->burn_hue : HUE_CARBON, 90);
    sound_play(SFX_CRUMBLE, 220, 300);
  } else {
    spit_blast(b->x, b->y, 17, 92, b->burning ? b->burn_hue : HUE_CARBON, 46);
    keg_clears(x, y);
  }
  spark_burst(SPARK_SPARK, b->x, b->y, 14, 1100, 0, -300, 40, skin_mix(130, 84, 44, 0), 2);
}

/* A lantern on its chain: its place is the middle of the lantern, which is
 * LANTERN_LONG below the ring it hangs by. a is how far it hangs aslant. */
#define LANTERN_LONG 3072
#define LINK_LONG 1536               /* from link to link, as painted */
#define CHAIN_STEP 1024              /* from point to point of the chain that swings */

/* It hangs from the ceiling above its place, on as many links as the map says. */
static void lantern_begin(struct Beast* b){
  if (b->thing < 0) return;
  b->home_x = b->x;
  b->home_y = ceiling(b->x >> 8, b->y >> 8) << 8;
  b->chain = chain_new(num_clamp(b->e ? b->e : 5, 2, LINKS), b->home_x, b->home_y);
}

/* It swings on its chain, which is simulated, or falls when that has been cut. */
static void lantern_think(struct Beast* b){
  if (b->state == 1){
    /* It falls, and spills what it burns. */
    b->vy = num_min(b->vy + 46, 1300);
    b->y += b->vy;
    b->x += b->vx;
    b->a += b->vx / 6;
    if (IS_FIRM(CELL_MAT(world_at(b->x >> 8, (b->y >> 8) + 9)))) beast_harm(b, 999, HUES, b->x, b->y, 0, 0);
    return;
  }
  if (b->chain < 0) return;
  struct Chain* c = &chains[b->chain];
  int n = c->n - 1;
  /* A draught, and whoever passes by, set it swinging. */
  c->x[n] += num_sin(play.time * 3 + b->home_x) >> 9;
  if (b->far < 14) c->x[n] += wick.vx / 6;
  chain_hang(b->chain, b->home_x, b->home_y, CHAIN_STEP, 40);
  int dx = c->x[n] - c->x[n - 1];
  int dy = c->y[n] - c->y[n - 1];
  /* It follows the last piece of its chain, not all at once. */
  b->a += num_turn(b->a, num_angle(dx, dy) - TURN / 4) / 4;
  b->x = c->x[n] - (num_sin(b->a) * (LANTERN_LONG >> 6) >> 6);
  b->y = c->y[n] + (num_cos(b->a) * (LANTERN_LONG >> 6) >> 6);
}

/* The chain link by link, and the lantern at its end, turned as it hangs. */
static void lantern_draw(struct Beast* b){
  int waver = num_sin(play.time * 33 + b->home_x) + num_sin(play.time * 51 + b->home_x) >> 8;
  skin_open();
  if (b->chain >= 0){
    struct Chain* c = &chains[b->chain];
    for (int along = 0; along < (c->n - 1) * CHAIN_STEP; along += LINK_LONG){
      int k = along / CHAIN_STEP;
      int f = along % CHAIN_STEP;
      int dx = c->x[k + 1] - c->x[k];
      int dy = c->y[k + 1] - c->y[k];
      put(PART_LINK, c->x[k] + dx * f / CHAIN_STEP, c->y[k] + dy * f / CHAIN_STEP, num_angle(dx, dy) - TURN / 4);
    }
  }
  skin_layer = 2;
  put(PART_LANTERN, b->x + (num_sin(b->a) * (LANTERN_LONG >> 6) >> 6), b->y - (num_cos(b->a) * (LANTERN_LONG >> 6) >> 6), b->a);
  /* Its flame moves behind the glass. */
  skin_layer = 3;
  skin_ball(b->x + waver * 5, b->y + 400, 420, SKIN_FIRE(HUE_CARBON, 6));
  skin_ball(b->x + waver * 9, b->y - 200 - waver * 6, 230, SKIN_FIRE(HUE_CARBON, 5));
  skin_close(b->flash);
  fire_lamp(b->x, b->y, 34, HUE_CARBON, 1350 + waver * 12);
}

/* The first hit only cuts it down. It breaks where it lands. */
static int lantern_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == 1) return points > 100 ? points : 0;
  b->state = 1;
  b->vx = num_spread(120);
  b->vy = 0;
  if (b->chain >= 0) chains[b->chain].used = 0;
  b->chain = -1;
  sound_play(SFX_CLANG, 180, 330);
  return 0;
}

/* Burning oil, wherever it has come down. */
static void lantern_dies(struct Beast* b){
  if (b->thing >= 0) thing_fell(b->thing);
  scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 5, OIL, 200);
  scene_edit(EDIT_FIRE, b->x >> 8, b->y >> 8, 7, HUE_CARBON, 200);
  spark_fire(SPARK_SPARK, b->x, b->y, 26, 1100, 0, -300, HUE_CARBON);
  sound_play(SFX_GLASS, 220, 230);
}

/* A bell of a shaft's landings. It hangs from the ceiling on two links, and all of it swings
 * as one: a is how far it has turned, in 1/16 of an angle, b how fast, c the ticks until
 * another stroke is heard. The map says which of five notes it has.
 * What its strokes mean stands on the board beside the first of them (tools/map1.py). Nobody
 * has answered for years. But whoever strikes a signal that there is, and then waits, sees
 * the bell strike as many times by itself, and what he has asked for is done. */
#define BELL_HOOK 2800               /* 1/256 cells from the ceiling to where it hangs */
#define BELL_LONG 6656               /* and to its middle */
#define BELL_REST 14
#define BELL_PUSH 90                 /* how fast a blow sets it going */
static short bell_pitch[5] = {192, 216, 243, 288, 324};

/* The signals: as many strokes as their number. In d the strokes are counted, in state is what is answered, and timer
 * counts the ticks since the last stroke, or since the answer began. */
#define SIGNAL_STOP 1
#define SIGNAL_UP 2
#define SIGNAL_DOWN 3
#define SIGNAL_OVER 80               /* ticks without a stroke after which a signal is complete */
#define ANSWER_BEAT 32               /* ticks from one stroke of the answer to the next */
#define ANSWER_PUSH 34
#define SHAFT_APART 44               /* cells from a bell to the middle of what is sent past it */
#define SENT_ABOVE 126               /* cells over Wick, or under him, that are out of the picture */
#define SENT_DOWN 25                 /* embers, once from each bell */
#define SENT_UP 4                    /* bits of flame */

/* It hangs from the ceiling above its place. */
static void bell_begin(struct Beast* b){
  b->home_x = b->x;
  b->home_y = ceiling(b->x >> 8, b->y >> 8) << 8;
}

/* It swings, and is heard. */
static void bell_rings(struct Beast* b, int push, int loud, int pitch){
  b->b = num_clamp(b->b + push, -170, 170);
  sound_play(SFX_BELL, loud, pitch);
  spark_fire(SPARK_GLINT, b->x, b->y + 2600, 7, 500, 0, 0, HUE_SODIUM);
}

/* Something has hit it from a side. */
static int bell_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->c) return 0;
  b->c = BELL_REST;
  b->d++;
  b->state = 0;
  b->timer = 0;
  bell_rings(b, x < b->x ? -BELL_PUSH : BELL_PUSH, num_clamp(280 - b->far, 50, 220), bell_pitch[num_clamp(b->e, 0, 4)]);
  return 0;
}

/* Does what a signal asks for. The shaft is on that side of the bell where there is no roof. */
static void bell_obeyed(struct Beast* b, int signal){
  int x = b->home_x >> 8;
  int y = b->y >> 8;
  int left = ceiling(x - SHAFT_APART, y);
  int right = ceiling(x + SHAFT_APART, y);
  x += left < right ? -SHAFT_APART : SHAFT_APART;
  if (signal == SIGNAL_STOP){
    b->a = 0;
    b->b = 0;
  } else if (signal == SIGNAL_UP) mote_add(MOTE_FLAME, x << 8, num_min(ground(x, y), (wick.y >> 8) + SENT_ABOVE) - 8 << 8, SENT_UP);
  else if (b->thing >= 0 && !game_done(b->thing)){
    game_do(b->thing);
    mote_embers(x << 8, num_max(num_min(left, right), (wick.y >> 8) - SENT_ABOVE) + 8 << 8, SENT_DOWN);
    mote_call();
  }
}

/* It swings less and less. Wick sets it going as well when he flies past. */
static void bell_think(struct Beast* b){
  if (b->c) b->c--;
  else if (b->far < 15 && num_abs(wick.vx) + num_abs(wick.vy) > 400) bell_struck(b, 1, HUES, b->x - wick.vx, b->y);
  if (b->d && b->timer >= SIGNAL_OVER){
    b->state = b->d <= SIGNAL_DOWN ? b->d : 0;
    b->d = 0;
    b->timer = 0;
  } else if (b->state && b->timer % ANSWER_BEAT == 0){
    if (b->timer <= b->state * ANSWER_BEAT) bell_rings(b, b->b < 0 ? -ANSWER_PUSH : ANSWER_PUSH, 70, bell_pitch[num_clamp(b->e, 0, 4)] / 2);
    else {
      bell_obeyed(b, b->state);
      b->state = 0;
    }
  }
  b->b -= b->a / 230 + b->b / 110;
  b->a += b->b;
  b->x = b->home_x - (num_sin(b->a >> 4) * (BELL_LONG >> 6) >> 6);
  b->y = b->home_y + (num_cos(b->a >> 4) * (BELL_LONG >> 6) >> 6);
}

/* A bell with its link, leaning as far as it swings. */
static void bell_draw(struct Beast* b){
  int angle = b->a >> 4;
  int dx = num_sin(angle);
  int dy = num_cos(angle);
  skin_open();
  put(PART_LINK, b->home_x, b->home_y, angle);
  put(PART_LINK, b->home_x - (dx * (LINK_LONG >> 6) >> 6), b->home_y + (dy * (LINK_LONG >> 6) >> 6), angle);
  skin_layer = 2;
  put(PART_BELL, b->home_x - (dx * (BELL_HOOK >> 6) >> 6), b->home_y + (dy * (BELL_HOOK >> 6) >> 6), angle);
  skin_close(b->flash);
}

/* Switches. They are never destroyed. */
static void switch_on(struct Beast* b, int on, int for_good){
  if (thing_signal(b->e) == on) return;
  thing_send(b->e, on);
  b->flash = 14;
  sound_play(on ? SFX_SOCKET : SFX_LEVER, 220, 256);
  if (on && for_good){
    b->spent = 1;
    if (b->thing >= 0) game_do(b->thing);
  }
  if (on) thing_show_work(b->e);
}

/* It stands on the ground, unless it is an eye, and is as its signal is: after a rest
 * a lever is still pulled. Fire goes past a lever with a spring: whoever stands at one in
 * a fight, and fires, does not mean to set its machine going. */
static void switch_begin(struct Beast* b){
  if (b->thing < 0) return;
  if (b->kind->name[0] != 'e') b->y = ground(b->x >> 8, b->y >> 8) * 256 - b->kind->radius;
  b->state = thing_signal(b->e);
  b->spent = b->f && b->kind->name[0] == 'l' ? 1 : b->state && b->kind->name[0] != 'e';
}

/* Its plate hangs beside it, on the side where there is room. */
static void beside(struct Beast* b){
  int x = b->x >> 8;
  int y = (FOOT(b) >> 8) - 22;
  draw_plate(b->e, (IS_FIRM(CELL_MAT(world_at(x + 26, y))) ? x - 24 : x + 24) << 8, y << 8, 0);
}

/* A spit moves it as well as a hand does, if it has no spring. */
static int lever_struck(struct Beast* b, int points, int hue, int x, int y){
  if (!b->state){
    b->state = 1;
    sound_play(SFX_LEVER, 256, 256);
    switch_on(b, 1, !b->f);
  }
  return 0;
}

/* It is only for whoever ponders over it, while it waits, and not in the middle of a fight. */
static int is_pondered(struct Beast* b){ return !b->state && !offer_waits && play.still >= THING_PONDERS; }

char* thing_tells(struct Beast* b, int now, char* waits, char* done){
  char* s = b->state ? done : waits;
  if (now && s){
    sound_play(SFX_MENU_MOVE, 160, 200);
    game_tell(s);
  }
  return s && (now || is_pondered(b)) ? "E" : NULL;
}

char* thing_wants(struct Beast* b, int now, int hue){
  if (now && !b->state){
    game_struck(b->x, b->y);
    game_wants(hue);
  }
  return !b->state && (now || is_pondered(b)) ? "E" : NULL;
}

/* E does what a blow does. */
static char* lever_use(struct Beast* b, int now){
  if (b->state) return NULL;
  if (now) lever_struck(b, 1, HUES, b->x, b->y);
  return "E";
}

/* One with a spring (f) goes back as soon as what it works has done its stroke. Whoever comes running, and is a bit up the
 * wall beside it when he presses E, still reaches it, if nothing else is closer. */
#define LEVER_SIDE 40                /* cells */
#define LEVER_UP 90
static void lever_think(struct Beast* b){
  int up = b->y - wick.y;
  if (b->far >= USE_REACH && num_abs(wick.x - b->x) < LEVER_SIDE << 8 && up > 0 && up < LEVER_UP << 8 && b->sees) b->far = USE_REACH - 1;
  if (b->state && b->f && !thing_signal(b->e)){
    b->state = 0;
    sound_play(SFX_LEVER, 170, 330);
  }
  if (!b->state) thing_glint(b->x - 1600, FOOT(b) - 22 * 256, b->thing);
  b->a = num_toward(b->a, b->state ? 100 : -100, 12);
}

/* The arm goes from one side to the other. */
static void lever_draw(struct Beast* b){
  beside(b);
  skin_open();
  put(PART_LEVER_BASE, b->x, FOOT(b), 0);
  put(PART_LEVER_ARM, b->x, FOOT(b) - 5 * 256, b->a);
  skin_close(b->flash);
}

/* Does fire of the hue wanted by a bowl (f: 0 any, 8 carbon, else the hue) burn
 * in it? */
static int hue_fits(int want, int hue){
  return want == 0 || (want & 7) == hue;
}

/* Something that fire of the wrong colour has hit shows which it wants; but not while a fight behind bars goes on, in which
 * every other spit hits something, and nobody has to do with bowls before it is over. */
static void ask_for(int hue){
  if (!thing_left()) game_wants(hue & 7);
}

/* It takes fire if that is of the colour it wants. */
static int bowl_struck(struct Beast* b, int points, int hue, int x, int y){
  if (!b->state && hue < HUES && hue_fits(b->f, hue)){
    b->state = 1;
    b->a = hue;
    sound_play(SFX_WHOOSH, 220, 330);
    spark_fire(SPARK_EMBER, b->x, b->y - 800, 30, 700, 0, -300, hue);
    switch_on(b, 1, 1);
  } else if (!b->state && hue < HUES) ask_for(b->f);
  return 0;
}

/* Whatever burns will do for one without a gem, and that of carbon stands for it. */
static char* bowl_use(struct Beast* b, int now){ return thing_wants(b, now, b->f & 7); }

/* Fire that has come to it some other way counts as well: along a fuse, or from
 * burning oil. A fuse that brings fire of another colour is answered as a spit of
 * it is, while the bowl is in the picture: whoever lit the fuse learns why nothing
 * happened. (Only what burns there, not loose flames, which spits answer for.) */
#define BOWL_WARMS 6000              /* 1/256 cells to each side */
static void bowl_think(struct Beast* b){
  rest_on_ground(b);
  /* An ember is told to touch what burns: this does. */
  if (b->state){
    flame_offer(b->x >> 8, (FOOT(b) >> 8) - 19);
    if (play.ember && num_abs(wick.x - b->x) < BOWL_WARMS && num_abs(wick.y - b->y) < BOWL_WARMS) flame_gain(12);
    return;
  }
  thing_glint(b->x - 2600, FOOT(b) - 17 * 256, b->thing);
  if (b->age % 6) return;
  for (int i = -5; i <= 5; i++){
    int c = world_at((b->x >> 8) + i, (b->y >> 8) - 5);
    int mat = CELL_MAT(c);
    int hue = COL_HUE(CELL_COL(c));
    if ((mat == FLAME || mat == BURNING) && hue_fits(b->f, hue)) bowl_struck(b, 1, hue, 0, 0);
    else if (mat == BURNING && game_near(b->x, b->y, 0)) bowl_struck(b, 1, hue, 0, 0);
  }
}

/* A flame of the colour it has got, or a gem of the colour it is waiting for. */
static void bowl_draw(struct Beast* b){
  int hue = b->state ? b->a : b->f ? b->f & 7 : HUE_CARBON;
  beside(b);
  skin_open();
  put(PART_BOWL, b->x, FOOT(b), 0);
  /* A gem says which colour it wants. */
  skin_layer = 2;
  if (b->f) skin_ball(b->x, FOOT(b) - 10 * 256, 560, SKIN_FIRE(hue, 3));
  if (b->f) skin_ball(b->x - 100, FOOT(b) - 10 * 256 - 100, 330, SKIN_FIRE(hue, 6));
  skin_close(b->flash);
  if (b->state){
    thing_flame(b->x, FOOT(b) - 19 * 256, 1250, hue, b->thing);
    fire_lamp(b->x, FOOT(b) - 24 * 256, 28, hue, 1000 + (num_sin(play.time * 31) >> 5));
  } else if (b->f) fire_lamp(b->x, FOOT(b) - 10 * 256, 6, hue, 300);
}

/* An eye does not care for what is spat at it, but says what light it wants. */
static int eye_struck(struct Beast* b, int points, int hue, int x, int y){
  if (!b->state && b->f && hue < HUES && !hue_fits(b->f, hue)) ask_for(b->f);
  return 0;
}

/* One that opens to any light has nothing to ask for: it looks at him. */
static char* eye_use(struct Beast* b, int now){ return b->f ? thing_wants(b, now, b->f & 7) : NULL; }

/* Green fire has reached it, through metal or straight from a mouth. */
static void coil_wakes(struct Beast* b){
  b->state = 1;
  sound_play(SFX_ZAP, 256, 220);
  spark_fire(SPARK_SPARK, b->x, b->y, 40, 1200, 0, 0, HUE_COPPER);
  switch_on(b, 1, 1);
}

/* Green fire straight from a mouth. */
static int coil_struck(struct Beast* b, int points, int hue, int x, int y){
  if (!b->state && hue == HUE_COPPER) coil_wakes(b);
  else if (!b->state && hue < HUES) ask_for(HUE_COPPER);
  return 0;
}

/* Green fire wakes it, also through metal. */
static char* coil_use(struct Beast* b, int now){ return thing_wants(b, now, HUE_COPPER); }

/* Or green fire that has run here through metal, at its side or under its foot. */
static void coil_think(struct Beast* b){
  if (b->state) return;
  thing_glint(b->x, FOOT(b) - 27 * 256, b->thing);
  if (b->age % 2) return;
  int x = b->x >> 8;
  int y = b->y >> 8;
  /* Include the rail below the coil's foot as well as a conductor at its side. Row by row: each is a page of memory. */
  for (int j = -7; j <= 12; j += 3){
    for (int i = -9; i <= 9; i += 3){
      int c = world_at(x + i, y + j);
      if (CELL_MAT(c) != HOTMETAL || FIRE_HUE(CELL_COL(c)) != HUE_COPPER) continue;
      coil_wakes(b);
      return;
    }
  }
}

/* Once it is awake a spark leaps between its ends. */
static void coil_draw(struct Beast* b){
  int top = FOOT(b) - 29 * 256;
  beside(b);
  skin_open();
  put(b->state ? PART_COIL_ON : PART_COIL, b->x, FOOT(b), 0);
  if (b->state){
    /* A spark leaps between its terminals. */
    int from = b->x - 1500;
    int y = top;
    skin_layer = 2;
    for (int i = 0; i < 4; i++){
      int to = i == 3 ? top : top - 300 + num_spread(500);
      skin_limb(from + i * 750, y, 110, from + i * 750 + 750, to, 110, SKIN_FIRE(HUE_COPPER, 7));
      y = to;
    }
  }
  skin_close(b->flash);
  if (!b->state) return;
  fire_lamp(b->x, top + 1500, 22, HUE_COPPER, 900 + num_random(200));
  if (play.time % 5 == 0) spark_fire(SPARK_SPARK, b->x, top, 1, 700, 0, 0, HUE_COPPER);
}

/* An eye of crystal: light in it opens what it guards. */
static void eye_think(struct Beast* b){
  if (!b->state) thing_glint(b->x, b->y, b->thing);
  if (b->age % 5) return;
  int bright = light_at(b->x >> 8, b->y >> 8) > 84 && hue_fits(b->f, saved.hue);
  b->a = num_clamp(b->a + (bright ? 24 : -6), 0, 256);
  if (b->a == 256) b->state = 1;
  if (b->a == 0) b->state = 0;
  switch_on(b, b->state, 0);
}

/* It opens as far as it has been given light, and looks at him. */
static void eye_draw(struct Beast* b){
  int hue = b->f ? b->f & 7 : HUE_CRYOLITE;
  beside(b);
  skin_open();
  put(b->a > 24 ? PART_EYE_OPEN : PART_EYE_SHUT, b->x, b->y, 0);
  skin_layer = 2;
  if (b->a > 24){
    /* The pupil follows him, and gets wider as it takes in light. */
    int x = b->x + num_clamp((wick.x - b->x) >> 5, -500, 500);
    int y = b->y + num_clamp((wick.y - b->y) >> 5, -300, 300);
    skin_ball(x, y, 500 + b->a, SKIN_FIRE(hue, 2 + (b->a >> 6)));
    skin_ball(x, y, 260, SKIN_GLOOM);
  } else if (b->f) skin_ball(b->x, b->y - 9 * 256, 330, SKIN_FIRE(hue, 4));
  skin_close(b->flash);
  if (b->a > 24) fire_lamp(b->x, b->y, 18, hue, b->a * 3);
}

static struct Kind* calm(char* name, int life, int radius, void (*begin)(struct Beast* b), void (*think)(struct Beast* b), void (*draw)(struct Beast* b),
                         int (*struck)(struct Beast* b, int points, int hue, int x, int y), void (*dies)(struct Beast* b)){
  struct Kind* k = beast_kind(name, life, radius, 0, think, draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->begin = begin;
  k->struck = struck;
  k->dies = dies;
  k->embers = 0;
  k->motes = 0;
  return k;
}

void thing_init(void){
  struct Kind* k;
  k = calm("keg", 4, 2700, keg_begin, keg_think, keg_draw, NULL, keg_dies);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k = calm("barrel", 6, 2700, keg_begin, keg_think, keg_draw, NULL, keg_dies);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k = calm("lantern", 1, 2000, lantern_begin, lantern_think, lantern_draw, lantern_struck, lantern_dies);
  k->flags = KIND_CALM | KIND_HIDDEN;
  calm("callbell", 99, 3300, bell_begin, bell_think, bell_draw, bell_struck, NULL);
  k = calm("lever", 99, 2100, switch_begin, lever_think, lever_draw, lever_struck, NULL);
  k->use = lever_use;
  k = calm("bowl", 99, 2100, switch_begin, bowl_think, bowl_draw, bowl_struck, NULL);
  k->use = bowl_use;
  k = calm("coil", 99, 2600, switch_begin, coil_think, coil_draw, coil_struck, NULL);
  k->use = coil_use;
  k = calm("eye", 99, 2600, switch_begin, eye_think, eye_draw, eye_struck, NULL);
  k->use = eye_use;
}
