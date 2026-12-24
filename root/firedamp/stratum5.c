/* The machines of the Slag Foundry: its presses, belts, flues, the mould of the great key, and what they are switched
 * with. Only the main process changes their state. Matter is changed by the simulation, through the scene's list of
 * edits. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "land.h"
#include "thing.h"
#include "strata.h"
#include "stratum5.h"
#include "game.h"
#include "fire.h"
#include "flame.h"
#include "skin.h"
#include "scene.h"
#include "sound.h"
#include "spark.h"
#include "draught.h"

/* Signals of the map (tools/map5.py). */
#define SIGNAL_EYE 1                 /* what opens the sorting line, */
#define SIGNAL_GALLERY 2             /* the gallery, */
#define SIGNAL_STAND 5               /* and the press line */
#define SIGNAL_POST 9                /* the stand before the door of the quench walk */
#define SIGNAL_KEY 12                /* the door behind the mould */
#define SIGNAL_WALKED 16             /* the lever beside the last lamp, for the short way back */
#define SIGNAL_VALVE 17              /* the lever for the water of the mould; it has a spring until that is of use */
#define SIGNAL_BOTH 18               /* that door of the quench walk has been opened */
#define SIGNAL_SHORT 19              /* that short way is of use */
#define SIGNAL_PRESS 20              /* the levers in the Foreman's hall */
#define SIGNAL_LADLE 21

/* A press. The one in the last hall hangs from its roof, comes down on whoever is as large as the hall, and is drawn up slowly. */
#define DIE_W 40
#define DIE_H 10
#define DIE_GAP 4                    /* cells that stay free under it */
#define DIE_WARN 36
#define DIE_FALL 12
#define DIE_DWELL 20
#define DIE_RETURN 30
#define DIE_HARM 130
#define GREAT_W 64
#define GREAT_H 14
#define GREAT_DWELL 28
#define GREAT_RETURN 80
#define LADLE_HARM 100
#define LADLE_SETS 22                /* ticks until it rolls, */
#define LADLE_TRAVEL 67              /* until it tips, */
#define LADLE_TIP 44                 /* for which it pours, */
#define LADLE_RETURN 70              /* and until it is back */
/* What works once for each pull of its lever is wound up again before the next one: molten metal rushes through a pipe from
 * the lever to the machine, and comes back slowly. */
#define DIE_AGAIN 110                /* ticks from one pull to the next, */
#define GREAT_AGAIN 540              /* and in the last hall, where nobody shall do all with one lever */
#define PIPE_RUNS 22                 /* ticks until the metal is out of the pipe, */
#define PIPE_WAITS 40                /* and until it comes back */
#define ARRIVAL_PAD 100
#define BELT_SLOW 165                /* 1/256 cells in a tick */
#define BELT_HOME 300                /* the belts that start when a lamp burns */
#define TREAD_W 20
#define UNDER_RAILS_X (63 * 16)      /* cells: a place in the middle of the low space between the two baths of the last hall */
#define UNDER_RAILS_Y (90 * 16)
#define FLUES_X (99 * 16)            /* the rooms of the two flues and of the last lamp are to the right of here, */
#define FLUES_Y (37 * 16)            /* and below this */

#define FAB_BELT 1
#define FAB_RAM 2
#define FAB_CAST 3
#define FAB_DRAFT 4
#define FAB_FURNACE 5
#define FAB_LADLE 6
#define FAB_TREAD 7
#define FAB_PANE 8
static char* fixture_names[9] = {"", "belt", "ram", "cast", "draft", "furnace", "ladlerail", "tread", "pane"};

/* What becomes of the mould: metal runs in once its coil is awake, until three lights burn; then it waits for water, and
 * what is in it turns to iron. */
#define CAST_IDLE 0
#define CAST_FILLS 1
#define CAST_READY 2
#define CAST_COOLS 3
#define CAST_DONE 4

/* A machine that stands in its place on the map; what value, more, state and part mean is up to its kind. For a press they are
 * its signal, how high its upper edge is over the floor while it rests, how far it falls this time, and how far it has; for
 * the ladle its signal, tiles of its rail, the floor on which it pours, and how far it has rolled. */
#define MACHINES 40
struct Fixture {
  int kind;
  int thing;
  int x;                             /* cells */
  int y;
  int value;
  int more;
  int age;                           /* ticks of its present stroke; 0 while it rests */
  int state;
  int part;
  int direction;
};
static struct Fixture fixtures[40];
static int fixtures_count;

/* The levers of the machines that work once for each pull, and which of the fixtures that is. */
#define LEVERS 4
struct Lever {
  int x;                             /* cells: its foot */
  int y;
  int works;
};
static struct Lever levers[LEVERS];
static int levers_count;
static int ladle_part;
static int ram_part;
static int post_door;                /* the door for which a stand and a tread are needed at once, a number on the map */
static int coil_slept;               /* the coil of the mould was still asleep in the last tick */
static int cold_shown;               /* when somebody was shown last why a cold flue does not carry him, or 0 */
static int mould_refuses;            /* ticks for which the lights of the mould that do not burn blink */

/* The words for whoever has been at one of the riddles for long. The map says where each is told, as 20 and its number. See
 * s5_hint_over. */
#define HINT_WHITE 2
#define HINT_GREEN 3
#define HINT_STAND 6
#define HINT_BOTH 8
#define HINT_MOULD 10
#define HINT_FLUE 11
#define HINT_COLD 12
static char* foundry_hints[16];
static int flue_carried;             /* ticks that the air of a flue has carried him */

/* The colours of the enamel from S5_RED on, red, green and blue. */
#define ENAMELS 8
static unsigned char enamel[24] = {
  209, 80, 51,   107, 58, 54,   255, 212, 131,   75, 66, 81,   172, 153, 153,   117, 191, 241,   73, 155, 139,   228, 166, 77
};

/* Those, and whatever is painted for this stratum. */
static void dress(void){
  for (int i = 0; i < ENAMELS; i++) skin_tone[S5_RED + i] = skin_mix(enamel[i * 3], enamel[i * 3 + 1], enamel[i * 3 + 2], 0);
  ladle_part = skin_figure("ladle");
  ram_part = skin_figure("press-ram");
  s5_look_dress();
  s5_workers_dress();
  s5_fore_dress();
}

/* Which of these machines a thing of the map is; 0 for none. */
static int fixture_kind(char* name){
  int kind = FAB_PANE;
  while (kind && !thing_same(name, fixture_names[kind])) kind--;
  return kind;
}

/* Where the stand is whose fire heats a flue, its column in cells; 0 if it has none. */
static int stand_below(struct Thing* flue){
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (thing_same(t->word, "trivet") && t->x >= flue->x && t->x < flue->x + flue->value * TILE && num_abs(t->y - flue->y - flue->more * TILE) < TILE * 2) return t->x;
  }
  return 0;
}

/* Note where the levers of a press or a ladle stand. */
static void find_levers(int works){
  for (int i = 0; i < land->things && levers_count < LEVERS; i++){
    struct Thing* t = &land->thing[i];
    if (!thing_same(t->kind, "lever") || t->value != fixtures[works].value) continue;
    levers[levers_count].x = t->x;
    levers[levers_count].y = land_floor(t->x, t->y - 4);
    levers[levers_count++].works = works;
  }
}

/* How far the ladle rolls, cells, and the column in which it pours then. */
#define LADLE_LIP 10                 /* cells from its middle */
static int ladle_far(struct Fixture* f){ return f->more * TILE / 2; }
static int ladle_strikes(struct Fixture* f){ return f->x - ladle_far(f) - LADLE_LIP; }

/* All that is taught here is still to be learnt. */
static void hints_begin(void){
  foundry_hints[S5_HINT_KETTLE] = "Fire makes a kettle boil. It runs from you, and bursts. No wood stands up to that.";
  foundry_hints[HINT_WHITE] = "Something looks out from behind iron, over the door. White fire goes through iron.";
  foundry_hints[HINT_GREEN] = "The floor is iron, and the coil stands on it. Green fire runs along iron.";
  foundry_hints[HINT_STAND] = "The stand wants a fire that stays when you go.";
  foundry_hints[HINT_BOTH] = "The door wants both at once: a fire on the stand, and somebody on the plate in the floor.";
  foundry_hints[HINT_MOULD] = "Three lights show how full the mould is. Water makes iron of what is in it.";
  foundry_hints[HINT_FLUE] = "Hot air rises, and a sail rises with it.";
  foundry_hints[HINT_COLD] = "No fire, no draught. Nothing burns on the stand below the flue.";
}

void s5_hint_over(int n){
  if (!foundry_hints[n]) return;
  game_learnt(foundry_hints[n]);
  foundry_hints[n] = NULL;
}

/* What some of them ask for has been done once a signal is on. */
static void hints_tick(void){
  static unsigned char ends[8] = {HINT_WHITE, SIGNAL_EYE, HINT_GREEN, SIGNAL_GALLERY, HINT_STAND, SIGNAL_STAND, HINT_BOTH, SIGNAL_BOTH};
  for (int i = 0; i < 8; i += 2) if (thing_signal(ends[i + 1])) s5_hint_over(ends[i]);
}

/* Fixed rails are measured from the floor under them, before any of the cells in the room begin to move. The mould's
 * place is the bottom of its shank. */
static void enter(void){
  int x;
  int y;
  if (thing_find("boss", -1, &x, &y) >= 0) s5_fore_home(x, y);
  levers_count = 0;
  s5_look_enter();
  post_door = thing_find("door", SIGNAL_POST, &x, &y);
  coil_slept = 0;
  cold_shown = 0;
  flue_carried = 0;
  mould_refuses = 0;
  hints_begin();
  fixtures_count = 0;
  for (int i = 0; i < land->things && fixtures_count < MACHINES; i++){
    struct Thing* t = &land->thing[i];
    int kind = fixture_kind(t->kind);
    if (!kind) continue;
    struct Fixture* f = &fixtures[fixtures_count++];
    f->kind = kind;
    f->thing = i;
    f->x = t->x;
    f->y = kind == FAB_DRAFT || kind == FAB_LADLE || kind == FAB_FURNACE || kind == FAB_PANE ? t->y : land_floor(t->x, t->y - 4);
    f->value = t->value;
    f->more = t->more;
    f->age = 0;
    f->state = 0;
    f->part = kind == FAB_RAM ? -1 : kind == FAB_DRAFT ? stand_below(t) : 0;
    f->direction = thing_same(t->word, "left") ? -1 : 1;
    if (kind == FAB_LADLE) f->state = land_floor(ladle_strikes(f), f->y + 60);
    if (kind == FAB_RAM || kind == FAB_LADLE) find_levers(fixtures_count - 1);
    if (kind == FAB_CAST && game_done(i)){
      f->state = CAST_DONE;
      f->part = 1;
      thing_send(f->value, 1);
    }
  }
}

/* Something has been given the wrong thing. That is heard, but not with every drop that hits. */
#define NO_AGAIN 100                 /* ticks */
static void refuses(void){
  static int last;
  if (num_abs(play.time - last) < NO_AGAIN) return;
  last = play.time;
  sound_play(SFX_NO, 160, 256);
}

/* The nearest furnace to which a warden standing at a place can carry somebody: not the one at which he stands, and
 * not in another room. Returns its column, or 0. */
int s5_furnace(int x, int y){
  int best = ARRIVAL_PAD + 1;
  int to = 0;
  for (int i = 0; i < fixtures_count; i++){
    struct Fixture* f = &fixtures[i];
    if (f->kind != FAB_FURNACE) continue;
    int dx = num_abs(x - f->x);
    int dy = num_abs(y - f->y);
    int dist = dx + dy;
    if (dx < 28 || dy > 70 || dist >= best) continue;
    best = dist;
    to = f->x;
  }
  return to;
}

/* Nobody is held any more when the creatures come back. */
static void rest(void){
  s5_workers_reset();
  s5_fore_reset();
}

/* The blow counts at the anvil, once per stroke, for all but the Foreman, who has his own way with it (s5_fore_blow). */
void s5_crush(int x, int y, int half_width, int height, int points, struct Beast* skip){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b == skip || b->kind->flags & (KIND_CALM | KIND_BOSS)) continue;
    int bx = b->x >> S5_SHIFT;
    int by = b->y >> S5_SHIFT;
    if (num_abs(bx - x) > half_width + 10 || by > y + 12 || by < y - height) continue;
    beast_harm(b, points, HUES, x * S5_CELL, (y - 12) * S5_CELL, (bx < x ? -1 : 1) * 750, -420);
  }
}

/* ---- What a lever works ---- */

/* How much of the metal is out of its pipe, 0..256, so many ticks after a pull that can be repeated after `again`. */
static int pipe_out(int age, int again){
  if (!age) return 0;
  if (age < PIPE_WAITS) return num_min(256 * age / PIPE_RUNS, 256);
  return 256 * (again - age) / (again - PIPE_WAITS);
}

/* A pull of its lever has set it going, or it is still at it: another tick of that. Once it is wound up again the lever goes
 * back, and this returns 0, as for one that waits. */
static int works(struct Fixture* f, int again){
  if (!f->age && !thing_signal(f->value)) return 0;
  if (++f->age >= again){
    f->age = 0;
    thing_send(f->value, 0);
  }
  s5_look_lever(f->value, pipe_out(f->age, again));
  return f->age;
}

/* ---- Belts ---- */

/* Carry riders and loose matter horizontally. The force stops at the end of
 * the strip and does not press a rider into a solid face. */
static void belt_tick(struct Fixture* f){
  int x = f->x;
  int y = f->y;
  int right = x + f->value * TILE;
  int wx = wick.x >> S5_SHIFT;
  int wy = wick.y >> S5_SHIFT;
  int shove = f->direction * (f->more >= S5_LINE ? BELT_HOME : BELT_SLOW);
  f->age++;
  if (wx >= x && wx < right && wy > y - 10 && wy < y && wick.mode == HERO_HOLDS && wick.ny < -150 &&
      !IS_FIRM(CELL_MAT(world_at(wx + f->direction * 5, wy)))) wick.x += shove;
  if (f->age % 4) return;
  int at = x + 5 + (f->age / 4 * 13) % num_max(1, right - x - 10);
  scene_edit(EDIT_SWEEP, at, y - 3, 5, f->direction * 4, 0);
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->kind->flags & KIND_CALM) continue;
    int bx = b->x >> S5_SHIFT;
    int by = b->y >> S5_SHIFT;
    if (b->kind->flags & KIND_BOSS) by += 54;
    if (bx >= x && bx < right && by > y - 26 && by < y + 2 &&
        !IS_FIRM(CELL_MAT(world_at(bx + f->direction * 8, b->y >> S5_SHIFT)))) b->x += shove * 3;
  }
}

/* Visible rollers repeat at constant spacing and arrows move with the belt. They are dark for as long as it stands still. */
static void belt_draw(struct Fixture* f){
  int tone = thing_signal(f->more) ? S5_BRASS : S5_RUBBER;
  int x = f->x * S5_CELL;
  int y = f->y * S5_CELL - 380;
  int phase = f->age * (f->more >= S5_LINE ? 3 : 1) / 2 % TILE;
  skin_open();
  for (int i = 0; i < f->value; i++){
    int cx = x + (i * TILE + (f->direction > 0 ? phase : TILE - 1 - phase)) * S5_CELL;
    if (game_near(cx, y, 6)) skin_limb(cx - f->direction * 770, y, 250, cx + f->direction * 490, y - 280, 190, tone);
  }
  skin_close(0);
}

/* ---- Presses ---- */

/* Is it the one that can fell the Foreman? And how wide and how high the die is, cells. */
static int great(struct Fixture* f){ return f->value == SIGNAL_PRESS; }
static int die_w(struct Fixture* f){ return great(f) ? GREAT_W : DIE_W; }
static int die_h(struct Fixture* f){ return great(f) ? GREAT_H : DIE_H; }

/* A swept jaw dislodges a rider before replacing its previous rows. An edge
 * caught during the descent gets thrown clear even during damage immunity. */
static void ram_set(struct Fixture* f, int drop){
  if (drop == f->part) return;
  int wide = die_w(f);
  int high = die_h(f);
  int top = f->y - f->more;
  int left = f->x - wide / 2;
  int wx = wick.x >> S5_SHIFT;
  int wy = wick.y >> S5_SHIFT;
  if (num_abs(wx - f->x) <= wide / 2 + 5 && wy > top + num_max(f->part, 0) - 5 && wy < top + drop + high + 5){
    int side = wx < f->x ? -1 : 1;
    if (!play.held && !play.died) flame_hurt(14, f->x * S5_CELL, (wy - 5) * S5_CELL);
    wick.x = (f->x + side * (wide / 2 + 8)) * S5_CELL;
    hero_throw(&wick, side * 730, -350, 8);
  }
  int old = f->part;
  int metal = land_cell(METAL, f->x, top);
  if (old < 0 || num_abs(drop - old) >= high){
    if (old >= 0) scene_edit(EDIT_BOX, left, top + old, wide, high, AIR);
    scene_edit(EDIT_BOX, left, top + drop, wide, high, metal);
  } else if (drop > old){
    scene_edit(EDIT_BOX, left, top + old, wide, drop - old, AIR);
    scene_edit(EDIT_BOX, left, top + old + high, wide, drop - old, metal);
  } else {
    scene_edit(EDIT_BOX, left, top + drop + high, wide, old - drop, AIR);
    scene_edit(EDIT_BOX, left, top + drop, wide, old - drop, metal);
  }
  f->part = drop;
}

/* Does somebody stand right under a press or the ladle, whom it would hit now? */
static int is_under(struct Fixture* f){
  if (f->value == SIGNAL_PRESS || f->value == SIGNAL_LADLE) return s5_fore_under(f->value == SIGNAL_PRESS ? S5_PRESS : S5_LADLE);
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && !(b->kind->flags & KIND_CALM) && num_abs((b->x >> S5_SHIFT) - f->x) < DIE_W / 2 && num_abs((b->y >> S5_SHIFT) - f->y + 16) < 20) return 1;
  }
  return 0;
}

/* It has come down: on the Foreman, if he is there, or on the floor and whoever is on it. */
static void ram_hits(struct Fixture* f, int met){
  int x = f->x * S5_CELL;
  int y = (f->y - met) * S5_CELL;
  if (great(f)) s5_fore_blow(S5_PRESS, f->x, die_w(f) / 2);
  else if (is_under(f)) game_do(f->thing);
  if (!met) s5_crush(f->x, f->y, die_w(f) / 2, die_h(f) + 12, DIE_HARM, NULL);
  spark_fire(SPARK_SPARK, x, y - 7 * S5_CELL, 22, 1040, 0, -420, HUE_SODIUM);
  game_shake(great(f) ? 1900 : 950);
  sound_play(SFX_CLANG, 250, great(f) ? 120 : 156);
}

/* One stroke for each pull of its lever: a warning, the fall, a moment on the anvil, and up again. The great one stops on top
 * of the Foreman and gives way as he does. */
static void ram_tick(struct Fixture* f){
  if (f->part < 0) ram_set(f, 0);
  int t = works(f, great(f) ? GREAT_AGAIN : DIE_AGAIN);
  if (!t) return;
  int hits = DIE_WARN + DIE_FALL;
  int rises = hits + (great(f) ? GREAT_DWELL : DIE_DWELL);
  int back = rises + (great(f) ? GREAT_RETURN : DIE_RETURN);
  if (t == 1){
    if (game_near(f->x * S5_CELL, f->y * S5_CELL, 30)) sound_play(SFX_WARN, 220, 182);
    if (great(f)) s5_fore_sees(S5_PRESS, f->x);
  }
  if (t <= DIE_WARN || t > back) return;
  int met = great(f) && t <= rises ? s5_fore_top(f->x, die_w(f) / 2) : 0;
  if (t <= rises) f->state = f->more - die_h(f) - num_max(met, DIE_GAP);
  if (t <= hits){
    int p = t - DIE_WARN;
    ram_set(f, f->state * p * p / (DIE_FALL * DIE_FALL));
    if (t == hits) ram_hits(f, met);
  } else if (t <= rises) ram_set(f, f->state);
  else ram_set(f, f->state * (back - t) / (back - rises));
}

/* The floor on which one of them strikes has stripes, which shine as the lamp over its lever does. */
#define ZONE_STEP 8                  /* cells from one stripe to the next, */
#define ZONE_LADLE 24                /* and from the middle of what the ladle hits to its edge */
static void zone_draw(struct Fixture* f, int x, int y, int half){
  int now = !f->age && is_under(f);
  if (!game_near(x * S5_CELL, y * S5_CELL, half)) return;
  skin_open();
  skin_limb((x - half) * S5_CELL, y * S5_CELL + 560, 620, (x + half) * S5_CELL, y * S5_CELL + 560, 620, S5_RUBBER);
  skin_layer = 2;
  for (int at = x - half + ZONE_STEP / 2; at < x + half; at += ZONE_STEP)
    skin_limb((at - 2) * S5_CELL, y * S5_CELL + 980, 330, (at + 2) * S5_CELL, y * S5_CELL + 140, 330, now ? SKIN_FIRE(HUE_COPPER, play.time & 8 ? 6 : 4) : f->age ? S5_OXIDE : S5_BRASS);
  skin_close(0);
  if (now) fire_lamp(x * S5_CELL, (y - 4) * S5_CELL, half / 2, HUE_COPPER, 700);
}

/* The painted ram on the actual solid die, with the plate of its lever, on two rods: the great one is let down from the roof,
 * the other from the beam of the press that is painted on the wall. Before it falls it shivers, dust comes down, and a light
 * blinks under it. */
#define RAM_PAINTED 38               /* cells from its joint down to the edge that strikes, */
#define RAM_RODS 9                   /* and from its middle to a rod, as it was painted */
#define GREAT_SIZE 400               /* 1/256 of that */
#define GREAT_HANGS 440              /* cells from the floor up to where its rods end, out of the picture, */
#define DIE_HANGS 108                /* and for the other one */
static void ram_draw(struct Fixture* f){
  int size = great(f) ? GREAT_SIZE : 256;
  int shivers = f->age && f->age <= DIE_WARN;
  int x = f->x * S5_CELL + (shivers ? num_sin(f->age * 400) >> 3 : 0);
  int edge = (f->y - f->more + num_max(f->part, 0) + die_h(f)) * S5_CELL + (shivers ? f->age * 24 : 0);
  int joint = edge - RAM_PAINTED * size;
  int hangs = num_min((f->y - (great(f) ? GREAT_HANGS : DIE_HANGS)) * S5_CELL, joint);
  skin_open();
  for (int i = -1; i <= 1; i += 2) skin_limb(x + i * RAM_RODS * size, hangs, size * 9 / 4, x + i * RAM_RODS * size, joint + size * 5, size * 9 / 4, S5_STEEL);
  skin_layer = 2;
  skin_part(ram_part, x, joint, 0, 0, size, size);
  skin_close(0);
  if (shivers && f->age % 3 == 0) spark_burst(SPARK_DUST, x + num_spread(die_w(f) / 2 * S5_CELL), edge, 2, 200, 0, 300, 40, skin_mix(120, 106, 96, 0), 2);
  if (shivers && f->age & 8) fire_lamp(x, edge + 400, 15, HUE_SODIUM, 1200);
  if (great(f)) thing_plate(f->value, x >> S5_SHIFT, (edge >> S5_SHIFT) - 16);
}

/* ---- The mould ---- */

#define MOULD_HEAD 48                /* cells */
#define MOULD_STEM 16
#define MOULD_DEPTH 48
#define MOULD_SPOUT 118              /* from the bottom of the shank up to where it comes from */
#define MOULD_TAP 30                 /* and from its rim up to the pipe with the water */
#define MOULD_WALL 86                /* from its middle to the wall out of which that comes */
#define MOULD_WETS 60                /* ticks for which the water runs, */
#define MOULD_SETS 84                /* and until all of it is hard */
#define MOULD_LOOK 130               /* ticks for which the picture shows it when its coil wakes, which is in the next room */

/* Fill all of it with one kind of cell. */
static void mould_shape(struct Fixture* f, int cell){
  scene_edit(EDIT_BOX, f->x - MOULD_HEAD / 2, f->y - MOULD_DEPTH, MOULD_HEAD, MOULD_DEPTH - MOULD_STEM, cell);
  scene_edit(EDIT_BOX, f->x - MOULD_STEM / 2, f->y - MOULD_STEM, MOULD_STEM, MOULD_STEM, cell);
}

/* How much of a short strip across it is a material: at 0 on the left, 1 at the bottom, 2 on the right. */
static int mould_strip(struct Fixture* f, int pin, int mat){
  int x = f->x + (pin - 1) * 17;
  int y = f->y - (pin == 1 ? 7 : MOULD_STEM + 3);
  int n = 0;
  for (int i = -3; i <= 3; i++) n += CELL_MAT(world_at(x + i, y + (i & 1))) == mat;
  return n;
}

/* The mould takes its next step, and its clock starts again. */
static void cast_go(struct Fixture* f, int state){
  f->state = state;
  f->age = 0;
}

/* The key is ready, and flies to the door it belongs to. All of its shape is iron then, unless Wick is in there. */
static void cast_ends(struct Fixture* f){
  int x;
  int y;
  int from = f->x * S5_CELL;
  int high = (f->y - 40) * S5_CELL;
  int left = f->x - MOULD_HEAD / 2;
  scene_edit(EDIT_SWAP, left, f->y - MOULD_DEPTH - MOULD_TAP, MOULD_HEAD, MOULD_DEPTH + MOULD_TAP, WATER | STEAM << COL_SHIFT);
  if (num_abs(wick.x - from) < (MOULD_HEAD / 2 + 9) * S5_CELL && wick.y > (f->y - MOULD_DEPTH - 6) * S5_CELL)
    scene_edit(EDIT_SWAP, left, f->y - MOULD_DEPTH, MOULD_HEAD, MOULD_DEPTH, LAVA | OBSIDIAN << COL_SHIFT);
  else mould_shape(f, CELL(OBSIDIAN, COL_OBSIDIAN + 3));
  game_do(f->thing);
  thing_send(f->value, 1);
  cast_go(f, CAST_DONE);
  f->part = 0;
  sound_play(SFX_BELL, 255, 286);
  game_flash(68);
  for (int i = 0; i < 9; i++) spark_cloud(from + num_spread(22 * S5_CELL), high, num_spread(120), -200 - num_random(260), 5200, 70, SKIN_STEAM);
  if (thing_find("door", f->value, &x, &y) >= 0)
    for (int i = 0; i < 40; i++)
      spark_add(SPARK_GLINT, from + (x * S5_CELL - from) * i / 40, high + ((y - 40) * S5_CELL - high) * i / 40 - i * (40 - i) * 14, 0, -20, 16 + i * 2,
                fire_tone(HUE_CARBON, 6), 2 + SPARK_ADD);
  game_save();
}

/* Water out of the three taps, and steam where it meets the metal. */
static void cast_wets(struct Fixture* f, int t){
  int y = f->y - MOULD_DEPTH - MOULD_TAP + 8;
  for (int i = -1; i <= 1; i++){
    int x = f->x + i * 16;
    if (t % 4 == 0) scene_edit(EDIT_POUR, x, y, 4, WATER, 190);
    spark_add(SPARK_SPARK, x * S5_CELL + num_spread(500), y * S5_CELL, num_spread(60), 900, 26, fire_tone(HUE_CRYOLITE, 4 + num_random(3)), 2);
  }
  if (t % 5 == 0) spark_cloud(f->x * S5_CELL + num_spread(20 * S5_CELL), (f->y - 26) * S5_CELL, num_spread(90), -420, 4200, 60, SKIN_STEAM);
}

/* Real metal runs into it and is looked at in three places. A lever lets water in; pulled too early it goes back, and the
 * lights that do not burn yet blink. Cold fire does the same as the water. */
#define MOULD_BLINKS 90              /* ticks */
static void cast_tick(struct Fixture* f){
  if (f->state == CAST_DONE){
    if (f->part) mould_shape(f, CELL(OBSIDIAN, COL_OBSIDIAN + 3));
    f->part = 0;
    return;
  }
  int slept = coil_slept;
  coil_slept = !thing_signal(f->more);
  if (slept && !coil_slept && !game_near(f->x * S5_CELL, (f->y - MOULD_DEPTH) * S5_CELL, -30)) thing_show(f->x, f->y - MOULD_DEPTH, MOULD_LOOK);
  /* Off the picture nothing falls, so that nothing may go on there. */
  if (!game_near(f->x * S5_CELL, (f->y - MOULD_DEPTH) * S5_CELL, 24)) return;
  if (thing_signal(SIGNAL_VALVE) && f->state != CAST_COOLS){
    if (f->state != CAST_READY){
      thing_send(SIGNAL_VALVE, 0);
      refuses();
      mould_refuses = MOULD_BLINKS;
    } else {
      cast_go(f, CAST_COOLS);
      s5_hint_over(HINT_MOULD);
      sound_play(SFX_VALVE, 240, 295);
    }
  }
  int t = ++f->age;
  if (mould_refuses) mould_refuses--;
  if (f->state == CAST_IDLE && thing_signal(f->more)){
    cast_go(f, CAST_FILLS);
    sound_play(SFX_VALVE, 240, 190);
  } else if (f->state == CAST_FILLS){
    /* Its front comes down faster than matter falls, and the column stays dense. */
    if (t % 3 == 0) scene_edit(EDIT_POUR, f->x + (t / 3 % 3 - 1) * 9, f->y - MOULD_SPOUT + t * 29 % num_min(t * 3 / 2, MOULD_SPOUT - MOULD_DEPTH), 5, LAVA, 220);
    if (t % 5) return;
    f->part = 0;
    for (int i = 0; i < 3; i++) if (mould_strip(f, i, LAVA) + mould_strip(f, i, OBSIDIAN) >= 4) f->part |= 1 << i;
    if (f->part != 7) return;
    cast_go(f, CAST_READY);
    sound_play(SFX_BELL, 235, 337);
  } else if (f->state == CAST_READY){
    /* The hopper has shut, and the end of the column comes down. */
    if (t * 2 < MOULD_SPOUT - MOULD_DEPTH) scene_edit(EDIT_SWAP, f->x - 20, f->y - MOULD_SPOUT + t * 2 - 9, 40, 12, LAVA | AIR << COL_SHIFT);
    if (t % 6 == 0 && mould_strip(f, 0, OBSIDIAN) + mould_strip(f, 2, OBSIDIAN) > 3) cast_ends(f);
  } else if (f->state == CAST_COOLS){
    if (t < MOULD_WETS) cast_wets(f, t);
    if (t >= MOULD_SETS) cast_ends(f);
  }
}

/* One enamel housing with a ring and a point of light in it, whose heat is 0 for a dark one up to 7. */
static void jewel(int x, int y, int hue, int heat){
  skin_ball(x, y, 1580, S5_OXIDE);
  skin_layer++;
  skin_ball(x, y, 1150, S5_BRASS);
  skin_layer++;
  skin_ball(x, y, 800, S5_RUBBER);
  skin_layer++;
  skin_ball(x, y, 560, SKIN_FIRE(hue, heat));
}

/* The blue pipe for the water over it, and its three lights: yellow while it fills, pale blue when it wants water, and red
 * if that was let in too early. */
static void cast_draw(struct Fixture* f){
  int x = f->x * S5_CELL;
  int y = (f->y - MOULD_DEPTH - 12) * S5_CELL;
  int tap = (f->y - MOULD_DEPTH - MOULD_TAP) * S5_CELL;
  int full = f->state >= CAST_READY;
  skin_open();
  for (int i = -1; i <= 1; i++) skin_limb(x + i * 16 * S5_CELL, tap, 1000, x + i * 16 * S5_CELL, tap + 1300, 760, S5_STEEL);
  skin_limb(x - 18 * S5_CELL, tap, 760, x + MOULD_WALL * S5_CELL, tap, 760, S5_STEEL);
  skin_layer = 2;
  skin_limb(x - 18 * S5_CELL, tap, 330, x + MOULD_WALL * S5_CELL, tap, 330, SKIN_FIRE(HUE_CRYOLITE, 4));
  skin_layer = 1;
  skin_limb(x - 18 * S5_CELL, y, 1300, x + 18 * S5_CELL, y, 1300, S5_OXIDE);
  for (int i = 0; i < 3; i++){
    int lit = full || (f->part >> i & 1);
    jewel(x + (i - 1) * 15 * S5_CELL, y, full ? HUE_CRYOLITE : lit ? HUE_SODIUM : HUE_STRONTIUM, lit ? 7 : mould_refuses & 8 ? 6 : 0);
  }
  skin_close(0);
  if (f->state == CAST_READY) fire_lamp(x, y, 16, HUE_CRYOLITE, 760 + (num_sin(play.time * 20) >> 3));
}

/* ---- The Foreman's ladle ---- */

/* Is it pouring? */
static int ladle_pours(struct Fixture* f){ return (unsigned)(f->age - LADLE_TRAVEL) < LADLE_TIP; }

/* It rolls out, tips while the bell rings and brings its empty bowl home, once for each
 * pull of the lever. */
static void ladle_tick(struct Fixture* f){
  int t = works(f, GREAT_AGAIN);
  int far = ladle_far(f);
  int lip = ladle_strikes(f);
  if (!t) return;
  if (t == 1){
    sound_play(SFX_WARN, 220, 270);
    s5_fore_sees(S5_LADLE, lip);
  }
  if (t <= LADLE_TRAVEL) f->part = far * num_max(t - LADLE_SETS, 0) / (LADLE_TRAVEL - LADLE_SETS);
  if (ladle_pours(f)){
    int met = s5_fore_top(lip, 0);
    if (t % 6 == 0) scene_edit(EDIT_POUR, lip, f->y + 23, 3, LAVA, 160);
    if (t % 2 == 0) spark_fire(SPARK_SPARK, lip * S5_CELL, (f->state - met - 3) * S5_CELL, 2, 760, 0, -420, HUE_CARBON);
    if (t == LADLE_TRAVEL){
      sound_play(SFX_VALVE, 240, 180);
      s5_fore_blow(S5_LADLE, lip, 0);
      if (!met) s5_crush(lip, f->y + 180, 24, 80, LADLE_HARM, NULL);
    }
  } else if (t >= LADLE_TRAVEL + LADLE_TIP) f->part = num_max(far * (LADLE_TRAVEL + LADLE_TIP + LADLE_RETURN - t) / LADLE_RETURN, 0);
}

/* What comes out of it, as one sees it from here: a thick stream down to the floor, or to whoever stands under it, and drops
 * that jump off his helmet or his hand. */
#define STREAM_FALLS 7               /* ticks until it is there, */
#define DROP_FLIES 36                /* and 1/3 ticks for which such a drop is seen */
static void ladle_stream(struct Fixture* f){
  int t = f->age - LADLE_TRAVEL;
  int lip = ladle_strikes(f);
  int met = s5_fore_top(lip, 0);
  int x = lip * S5_CELL;
  int from = (f->y + 22) * S5_CELL;
  int to = (f->state - met) * S5_CELL;
  int y = from + (to - from) * num_min(t, STREAM_FALLS) / STREAM_FALLS;
  if (t > LADLE_TIP - STREAM_FALLS) from += (to - from) * (t - LADLE_TIP + STREAM_FALLS) / STREAM_FALLS;
  int sway = num_sin(t * 90) >> 5;
  skin_open();
  skin_limb(x, from, 1100, x + sway, y, 1700, SKIN_HEARTH + 1);
  skin_layer = 3;
  skin_limb(x, from, 500, x + sway, y, 900, SKIN_HEARTH + 2);
  if (met && t > STREAM_FALLS) for (int side = -1; side <= 1; side += 2) for (int i = 0; i < 3; i++){
    int at = (t * 3 + i * DROP_FLIES / 3) % DROP_FLIES;
    if (at < (t - STREAM_FALLS) * 3) skin_ball(x + side * at * (i + 4) * 80, y - at * (420 - at * 24), 1060 - at * 20, SKIN_HEARTH + 1 + (at < DROP_FLIES / 2));
  }
  skin_close(0);
  fire_lamp(x, y - 1500, 30, HUE_CARBON, 2000);
}

/* Short chains keep the rocking ladle visibly attached to its travelling rail. */
static void ladle_draw(struct Fixture* f){
  int x = (f->x - f->part) * S5_CELL;
  int y = f->y * S5_CELL;
  int tip = ladle_pours(f) ? 100 : 0;
  skin_open();
  skin_limb((f->x - f->more * TILE / 2) * S5_CELL, y - 2000, 420, f->x * S5_CELL, y - 2000, 420, S5_STEEL);
  skin_layer = 2;
  skin_limb(x, y - 2000, 280, x, y + 1400, 280, S5_BRASS);
  skin_ball(x, y - 2000, 870, S5_OXIDE);
  skin_layer = 3;
  skin_part(ladle_part, x, y + 1300, tip, 0, 340, 340);
  skin_close(0);
  if (!tip) thing_plate(f->value, x >> S5_SHIFT, f->y + 30);
  if (tip) fire_lamp(x - 2100, y + 3700, 17, HUE_CARBON, 1350);
}

/* What strikes from above is in front of the Foreman. */
void s5_machines_over(void){
  for (int i = 0; i < fixtures_count; i++){
    struct Fixture* f = &fixtures[i];
    if (f->kind == FAB_RAM && f->age) ram_draw(f);
    else if (f->kind == FAB_LADLE && ladle_pours(f)){
      ladle_draw(f);
      ladle_stream(f);
    }
  }
}

int s5_machine(int which, int* strikes, int* lever){
  for (int i = 0; i < levers_count; i++){
    struct Fixture* f = &fixtures[levers[i].works];
    if (f->value != (which == S5_PRESS ? SIGNAL_PRESS : SIGNAL_LADLE)) continue;
    *strikes = which == S5_PRESS ? f->x : ladle_strikes(f);
    *lever = levers[i].x;
    return !f->age;
  }
  return -1;
}

int s5_machine_falls(int which){ return which == S5_PRESS ? DIE_WARN + DIE_FALL : LADLE_TRAVEL; }

/* A lamp over each of these levers: dark until its machine is wound up, then yellow, and green, and brighter by turns, for as
 * long as somebody stands right under that. */
#define LEVER_LAMP 42                /* cells above the floor */
static void lever_lamps(void){
  for (int i = 0; i < levers_count; i++){
    struct Fixture* f = &fixtures[levers[i].works];
    int x = levers[i].x * S5_CELL;
    int y = (levers[i].y - LEVER_LAMP) * S5_CELL;
    if (!game_near(x, y, 30)) continue;
    int now = !f->age && is_under(f);
    skin_open();
    skin_ball(x, y, 1580, S5_OXIDE);
    skin_layer = 2;
    skin_ball(x, y, 1200, f->age ? S5_RUBBER : SKIN_FIRE(now ? HUE_COPPER : HUE_SODIUM, now && play.time & 8 ? 6 : 4));
    skin_close(0);
    if (!f->age) fire_lamp(x, y, now ? 16 : 9, now ? HUE_COPPER : HUE_SODIUM, now ? 1100 + (num_sin(play.time * 60) << 1) : 620);
  }
}

/* ---- Flues ---- */

/* The air in a flue rises for as long as something hot is at its foot: a bath, or a brazier. */
#define FLUE_WARMS 60                /* cells from the middle of its foot to a brazier */
static int hot_flue(struct Fixture* f){
  int x = f->x + f->value * TILE / 2;
  int y = f->y + f->more * TILE + 4;
  for (int i = -12; i <= 12; i += 12) if (CELL_MAT(world_at(x + i, y)) == LAVA) return 1;
  return flame_brazier_near(x, y - 10, FLUE_WARMS);
}

/* Whoever comes into a cold flue, or stands beside its upper end, sees where a fire is missing; and if he hangs under his
 * sail there, waiting to be carried, strokes close on the stand on which it should burn. */
#define COLD_BESIDE 84               /* cells to the left of it, for the way in */
#define COLD_LOW 48                  /* and so close to its floor the stand is in the picture anyway */
#define COLD_GLIDE 24                /* ticks under the sail until they do, */
#define COLD_MARK 300                /* and for how many */
static void flue_cold(struct Fixture* f){
  int x = wick.x >> S5_SHIFT;
  int y = wick.y >> S5_SHIFT;
  int foot = f->y + f->more * TILE;
  if (x < f->x - COLD_BESIDE || x >= f->x + f->value * TILE || y < f->y || y > foot) return;
  if (y < foot - COLD_LOW) game_watch((x + f->part) / 2 << S5_SHIFT, (y + foot) / 2 << S5_SHIFT);
  if (wick.sailing == COLD_GLIDE && !wick.updraft) cold_shown = play.time;
}

/* What the air in a flue does is to be seen: over a fire embers and wavering lines of heat climb in it, and bands of light
 * climb the walls with them; in a cold one soot sinks. */
#define FLUE_SOOT 3                  /* ticks from one flake to the next */
static void flue_tick(struct Fixture* f){
  int hot = hot_flue(f);
  int wide = f->value * TILE;
  if (hot && !f->state && game_near((f->x + wide / 2) * S5_CELL, (f->y + f->more * TILE) * S5_CELL, 40)) sound_play(SFX_WHOOSH, 220, 190);
  f->state = hot;
  if (!hot && f->part) flue_cold(f);
  else if (f->part) s5_hint_over(HINT_COLD);
  for (int i = 0; i < f->value; i += 2){
    int x = (f->x + num_random(wide)) * S5_CELL;
    int y = (f->y + num_random(f->more * TILE)) * S5_CELL;
    if (!game_near(x, y, 0)) continue;
    if (hot) spark_add(SPARK_EMBER, x, y, num_spread(50), -700 - num_random(500), 30, fire_tone(HUE_CARBON, 4 + i % 3), 1 + i % 2 + SPARK_ADD);
    else if ((play.time + i) % FLUE_SOOT == 0) spark_add(SPARK_DUST, x, y, num_spread(40), 150 + num_random(90), 80, skin_mix(108, 116, 132, 0), 1 + (i >> 1 & 1));
  }
}

#define FLUE_BAND 72                 /* cells from one band of light to the next */
#define FLUE_RISES 3                 /* and so many it climbs in a tick */
#define HEAT_LONG 9                  /* cells: each of the three pieces of a line */
/* The bands and the lines grow weaker on their way up. */
static void flue_draw(struct Fixture* f){
  if (!f->state){
    if (f->part && cold_shown && play.time - cold_shown < COLD_MARK) thing_mark(f->part * S5_CELL, (f->y + f->more * TILE - 14) * S5_CELL, 11);
    return;
  }
  int high = f->more * TILE;
  int wide = f->value * TILE;
  int lines = f->value * 3 / 2;
  for (int up = play.time * FLUE_RISES % FLUE_BAND; up < high; up += FLUE_BAND)
    fire_lamp((f->x + wide / 2) * S5_CELL, (f->y + high - up) * S5_CELL, 5 + f->value * 2, HUE_CARBON, 1150 - up * 700 / high);
  for (int i = 0; i < lines; i++){
    int up = (play.time * (FLUE_RISES + (i & 1)) + i * 101) % (high - HEAT_LONG * 3);
    int x = (f->x + wide * (i * 2 + 1) / (lines * 2)) * S5_CELL;
    int y = (f->y + high - up) * S5_CELL;
    if (!game_near(x, y - HEAT_LONG * 3 / 2 * S5_CELL, HEAT_LONG * 2)) continue;
    int from = x + (num_sin(up * 9 + i * 77) >> 3);
    skin_open();
    for (int k = 1; k <= 3; k++){
      int to = x + (num_sin((up + k * HEAT_LONG) * 9 + i * 77) >> 3);
      skin_limb(from, y - (k - 1) * HEAT_LONG * S5_CELL, 150, to, y - k * HEAT_LONG * S5_CELL, k < 3 ? 150 : 90, SKIN_FIRE(HUE_CARBON, 5 - up * 3 / high));
      from = to;
    }
    skin_close(0);
  }
}

#define FLUE_LEARNT 40               /* ticks in the air of a flue after which nobody has to say how that is done */
/* Carrying poses own movement first. An open flue extends the range of the
 * usual sail lift without granting a jump or changing Wick's normal controls. */
static void steer(struct Pad* pad){
  s5_workers_steer(pad);
  s5_fore_steer(pad);
  if (!HAS_GIFT(GIFT_SAIL) || !pad->jump_held || wick.mode != HERO_FLIES) return;
  int x = wick.x >> S5_SHIFT;
  int y = wick.y >> S5_SHIFT;
  for (int i = 0; i < fixtures_count; i++){
    struct Fixture* f = &fixtures[i];
    if (f->kind == FAB_DRAFT && x >= f->x && x < f->x + f->value * TILE && y >= f->y && y <= f->y + f->more * TILE && hot_flue(f)){
      wick.updraft = 9;
      if (++flue_carried > FLUE_LEARNT) s5_hint_over(HINT_FLUE);
      return;
    }
  }
}

/* Follow a carrier without resetting the character's flight resources. */
void s5_carry(int x, int y){
  wick.x = x;
  wick.y = y;
  wick.mode = HERO_FLIES;
  wick.nx = 0;
  wick.ny = -256;
  wick.vx = 0;
  wick.vy = 0;
  wick.sailing = 0;
  wick.dash = 0;
  wick.want_leap = 0;
}

/* ---- The pane ---- */

/* A row of glass in the floor. The first hole in it breaks all of it. */
static void pane_tick(struct Fixture* f){
  int wide = f->value * TILE;
  int gone = 0;
  if (f->state || play.time % 4) return;
  for (int j = 0; j < TILE; j += 2)
    for (int i = 0; i < wide; i += 2) gone |= CELL_MAT(world_at(f->x + i, f->y + j)) != GLASS;
  if (!gone) return;
  f->state = 1;
  scene_edit(EDIT_SWAP, f->x, f->y, wide, TILE, GLASS | AIR << COL_SHIFT);
  for (int i = 4; i < wide; i += 5) spark_burst(SPARK_SPARK, (f->x + i) * S5_CELL, (f->y + 8) * S5_CELL, 4, 700, 0, 250, 50, skin_mix(190, 215, 205, 0), 2);
  sound_play(SFX_GLASS, 240, 250);
}

/* What one sees of glass is the light on it. */
static void pane_draw(struct Fixture* f){
  if (f->state) return;
  skin_open();
  for (int i = 0; i < f->value * 2; i++){
    int x = (f->x + i * TILE / 2 + (i & 1 ? 2 : 6)) * S5_CELL;
    int y = f->y * S5_CELL + 700;
    skin_limb(x + 1000, y, i & 1 ? 150 : 330, x - 700, y + 1900, i & 1 ? 100 : 200, S5_BLUE);
  }
  skin_close(0);
}

/* ---- The tread ---- */

/* A plate in the floor that is on while Wick stands on it. When the door that needs it has been opened together with a
 * stand, `more` tells the draught that this is done. */
static void tread_tick(struct Fixture* f){
  int high = f->y - (wick.y >> S5_SHIFT);
  int on = wick.mode == HERO_HOLDS && num_abs((wick.x >> S5_SHIFT) - f->x) < TREAD_W && high > 0 && high < 14;
  if (post_door >= 0 && game_done(post_door)) thing_send(f->more, 1);
  if (on == f->state) return;
  f->state = on;
  thing_send(f->value, on);
  sound_play(SFX_SOCKET, 210, on ? 304 : 190);
}

/* It stands out of the floor on its springs, striped like all that moves here, with a light at each end, and goes down flat
 * under him: then the lights are green. */
#define TREAD_HIGH 6                 /* cells */
static void tread_draw(struct Fixture* f){
  int x = f->x * S5_CELL;
  int foot = f->y * S5_CELL;
  int y = foot - (f->state ? 2 : TREAD_HIGH) * S5_CELL;
  int wide = (TREAD_W - 2) * S5_CELL;
  int hue = f->state ? HUE_COPPER : HUE_SODIUM;
  if (!game_near(x, foot, 40)) return;
  skin_open();
  for (int i = -1; i <= 1; i++) skin_limb(x + i * 13 * S5_CELL, foot, 500, x + i * 13 * S5_CELL, y, 500, S5_STEEL);
  skin_limb(x - wide - 900, foot + 300, 420, x + wide + 900, foot + 300, 420, SKIN_COAL);
  skin_layer = 2;
  skin_limb(x - wide, y + 260, 700, x + wide, y + 260, 700, SKIN_COAL);
  skin_layer = 3;
  for (int at = -14; at <= 14; at += 7) skin_limb(x + (at - 2) * S5_CELL, y + 640, 300, x + (at + 2) * S5_CELL, y - 60, 300, f->state ? SKIN_FIRE(HUE_COPPER, 5) : S5_BRASS);
  for (int side = -1; side <= 1; side += 2){
    skin_ball(x + side * (wide + 1500), foot - 700, 1050, S5_OXIDE);
    skin_layer = 4;
    skin_ball(x + side * (wide + 1500), foot - 700, 640, SKIN_FIRE(hue, 4));
    skin_layer = 3;
  }
  skin_close(0);
  for (int side = -1; side <= 1; side += 2) fire_lamp(x + side * (wide + 1500), foot - 900, 10, hue, 420);
}

/* ---- For the stratum ---- */

/* Keep latched results even when returning from another stratum. Machinery
 * with a live occupant is always within activation range of the camera. */
static void tick(void){
  s5_look_tick();
  hints_tick();
  /* The way through the Foreman's hall is over his rails, not under them. */
  draught_bar(UNDER_RAILS_X, UNDER_RAILS_Y, TILE, TILE);
  /* The gate at the foot of the well is open as soon as the last lamp burns, but the lever comes first for as long as he is
   * in the rooms behind its door. */
  thing_send(SIGNAL_SHORT, !thing_signal(SIGNAL_WALKED) && wick.x >> S5_SHIFT > FLUES_X && wick.y >> S5_SHIFT > FLUES_Y);
  for (int i = 0; i < fixtures_count; i++){
    struct Fixture* f = &fixtures[i];
    if (f->kind == FAB_BELT){
      int x = num_clamp(wick.x >> S5_SHIFT, f->x, f->x + f->value * TILE);
      if (game_near(x * S5_CELL, f->y * S5_CELL, 100) && thing_signal(f->more)) belt_tick(f);
      continue;
    }
    if (!game_near(f->x * S5_CELL, f->y * S5_CELL, 360)) continue;
    if (f->kind == FAB_RAM) ram_tick(f);
    else if (f->kind == FAB_CAST) cast_tick(f);
    else if (f->kind == FAB_LADLE) ladle_tick(f);
    else if (f->kind == FAB_TREAD) tread_tick(f);
    else if (f->kind == FAB_DRAFT) flue_tick(f);
    else if (f->kind == FAB_PANE) pane_tick(f);
  }
}

/* The machines are drawn before the creatures. */
static void draw(void){
  for (int i = 0; i < fixtures_count; i++){
    struct Fixture* f = &fixtures[i];
    if (f->kind == FAB_BELT) belt_draw(f);
    else if (f->kind == FAB_RAM) zone_draw(f, f->x, f->y, die_w(f) / 2);
    else if (f->kind == FAB_LADLE) zone_draw(f, ladle_strikes(f), f->state, ZONE_LADLE);
    if (!game_near(f->x * S5_CELL, f->y * S5_CELL, 150)) continue;
    if (f->kind == FAB_CAST) cast_draw(f);
    else if (f->kind == FAB_RAM) ram_draw(f);
    else if (f->kind == FAB_LADLE) ladle_draw(f);
    else if (f->kind == FAB_TREAD) tread_draw(f);
    else if (f->kind == FAB_PANE) pane_draw(f);
  }
  for (int i = 0; i < fixtures_count; i++) if (fixtures[i].kind == FAB_DRAFT && game_near(fixtures[i].x * S5_CELL, fixtures[i].y * S5_CELL, 360)) flue_draw(&fixtures[i]);
  lever_lamps();
  s5_fore_after();
}

/* ---- What fire is given to ---- */

/* The eye behind its iron lids: white fire goes through them, and it opens for good. Any other fire makes them rattle. */
static int white_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state || hue >= HUES) return 0;
  if (hue != HUE_MAGNESIUM){
    b->a = 14;
    sound_play(SFX_CLANG, 130, 300);
    game_wants(HUE_MAGNESIUM);
    return 0;
  }
  b->state = 1;
  thing_send(b->e, 1);
  if (b->thing >= 0) game_do(b->thing);
  spark_fire(SPARK_SPARK, b->x, b->y, 38, 1300, 0, 0, hue);
  sound_play(SFX_SOCKET, 245, 335);
  game_save();
  return 0;
}

/* One that has seen white fire before the last rest is open from the start, and what bears its sign has moved. */
static void white_think(struct Beast* b){
  if (b->a) b->a--;
  if (b->state || b->thing < 0 || !game_done(b->thing)) return;
  b->state = 1;
  thing_send(b->e, 1);
}

/* What it shows somebody who has climbed up to it. */
static char* white_use(struct Beast* b, int now){ return thing_wants(b, now, HUE_MAGNESIUM); }

/* White shines out between the lids. */
static void white_draw(struct Beast* b){
  int open = b->state ? 2500 : 900;
  int x = b->x + (b->a & 2 ? 200 : 0);
  skin_open();
  skin_ball(b->x, b->y, 2500, S5_RUBBER);
  skin_layer = 2;
  skin_ball(b->x, b->y, b->state ? 1900 : 1500, SKIN_FIRE(HUE_MAGNESIUM, b->state ? 7 : 5));
  if (b->state) skin_ball(b->x, b->y, 700, SKIN_GLOOM);
  skin_layer = 3;
  for (int side = -1; side <= 1; side += 2){
    skin_limb(x - 2100, b->y + side * (open + 1100), 1150, x + 2100, b->y + side * (open + 1100), 1150, S5_STEEL);
    skin_limb(x - 2400, b->y + side * open, 330, x + 2400, b->y + side * open, 330, S5_OXIDE);
  }
  skin_close(b->flash);
  fire_lamp(b->x, b->y, b->state ? 20 : 9, HUE_MAGNESIUM, b->state ? 1000 : 420);
}

/* An iron stand for a fire that stays: for as long as a brazier burns beside it so does the stand, in the same colour,
 * and its signal is on. */
#define STAND_REACH 40               /* cells */
static void trivet_begin(struct Beast* b){
  b->y = land_floor(b->x >> S5_SHIFT, b->y >> S5_SHIFT) * S5_CELL - b->kind->radius;
}

/* Takes the colour of a brazier within reach, and tells whatever bears its sign when one has come or gone. */
static void trivet_think(struct Beast* b){
  int on = 0;
  if (b->a) b->a--;
  for (int i = 0; i < BRAZIERS; i++){
    int x;
    int y;
    int hue;
    if (!flame_brazier(i, &x, &y, &hue) || num_length(x - b->x >> S5_SHIFT, y - b->y >> S5_SHIFT) > STAND_REACH) continue;
    b->f = hue;
    on = 1;
  }
  if (on == b->state) return;
  b->state = on;
  thing_send(b->e, on);
  sound_play(SFX_SOCKET, 210, on ? 304 : 190);
  if (on) spark_fire(SPARK_GLINT, b->x, b->y, 14, 700, 0, -320, b->f);
}

/* What flies past does not stay: the outline of what is missing shines up. */
#define STAND_SHINES 60              /* ticks */
#define STAND_SHAKES 14              /* in the first of which it rattles */
static int trivet_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state || hue >= HUES) return 0;
  b->a = STAND_SHINES;
  sound_play(SFX_CLANG, 110, 340);
  refuses();
  return 0;
}

/* What is to be read about it as long as it waits. */
static char* trivet_use(struct Beast* b, int now){ return thing_tells(b, now, "An iron stand, with a ring of soot on it.", NULL); }

/* A brazier on a stand, as in its icon: a bowl on a foot, and three flames in it. `less` makes all of it thinner. */
static void bowl(int x, int y, int less, int tone, int fire){
  skin_limb(x - 1000, y - 200, 330 - less, x + 1000, y - 200, 330 - less, tone);
  skin_limb(x, y - 200, 420 - less, x, y - 900, 420 - less, tone);
  skin_limb(x - 1000, y - 1300, 760 - less, x + 1000, y - 1300, 760 - less, tone);
  skin_limb(x - 1900, y - 1750, 400 - less, x + 1900, y - 1750, 400 - less, tone);
  for (int i = -1; i <= 1; i++){
    int sway = num_sin(play.time * 13 + i * 190) >> 4;
    skin_limb(x + i * 1150, y - 2300, 620 - less, x + i * 1150 + sway, y - 3300 - (i ? 0 : 700), 330 - less, fire);
  }
}

/* An iron table for a brazier, which stands there or is missing: then it is a mere outline. */
#define BOWL_LINE 250                /* 1/256 cells: how thick that is */
static void trivet_draw(struct Beast* b){
  int foot = b->y + b->kind->radius;
  int x = b->x + (b->a > STAND_SHINES - STAND_SHAKES && b->a & 2 ? 200 : 0);
  int top = foot - 11 * S5_CELL;
  int breath = num_sin(play.time * 7 + b->thing * 200) >> 5;
  int line = SKIN_FIRE(HUE_CRYOLITE, b->a ? 7 : breath > 60 ? 4 : 3);
  if (!game_near(b->x, b->y, 40)) return;
  skin_open();
  for (int i = -1; i <= 1; i += 2) skin_limb(x + i * 1700, top, 400, x + i * 2500, foot, 350, SKIN_COAL);
  skin_limb(x - 1900, foot - 1100, 220, x + 1900, foot - 1100, 220, SKIN_COAL);
  skin_layer = 2;
  skin_limb(x - 2700, top, 520, x + 2700, top, 520, S5_RUBBER);
  skin_layer = 3;
  bowl(x, top - 500, 0, b->state ? S5_OXIDE : line, b->state ? SKIN_FIRE(b->f, 5) : line);
  skin_layer = 4;
  bowl(x, top - 500, BOWL_LINE, b->state ? S5_RED : SKIN_GLOOM, b->state ? SKIN_FIRE(b->f, 7) : SKIN_GLOOM);
  skin_close(0);
  if (b->state) fire_lamp(x, top - 2600, 28, b->f, 1200 + (num_sin(play.time * 31) >> 5));
  else fire_lamp(x, top - 1800, 22, HUE_CRYOLITE, 330 + breath * 2 + b->a * 8);
}

/* What fire is given to counts as no enemy, and nothing hurts it. */
static struct Kind* socket(char* name, int radius, void (*think)(struct Beast* b), void (*draw)(struct Beast* b),
                           int (*struck)(struct Beast* b, int points, int hue, int x, int y)){
  struct Kind* k = beast_kind(name, 10, radius, 0, think, draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->struck = struck;
  return k;
}

/* Tell beast.c the kinds that live here: two sockets, those who work the line, and the Foreman. */
static void init(void){
  struct Kind* k;
  k = socket("white", 19 * S5_CELL, white_think, white_draw, white_struck);
  k->use = white_use;
  k = socket("trivet", 10 * S5_CELL, trivet_think, trivet_draw, trivet_struck);
  k->begin = trivet_begin;
  k->use = trivet_use;
  k->top = 18;
  s5_workers_init();
  s5_fore_init();
}

/* A door says where its lever is, if that is on the other side of it. The two that wait for something else say for what. */
static char* shut(int signal){
  int door;
  int lever;
  int y;
  if (signal == SIGNAL_KEY) return "Shut. Its key does not exist yet.";
  if (signal == SIGNAL_POST) return "Shut. It wants two at once.";
  if (thing_find("lever", signal, &lever, &y) < 0 || thing_find("door", signal, &door, &y) < 0) return NULL;
  return lever > door == wick.x >> S5_SHIFT > door ? NULL : "Shut. It opens from the other side.";
}

/* What the game calls of the Slag Foundry (strata.h). */
void stratum5(struct Stratum* s){
  s->boss_music = MUSIC_BOSS;
  s->init = init;
  s->dress = dress;
  s->enter = enter;
  s->rest = rest;
  s->steer = steer;
  s->tick = tick;
  s->draw = draw;
  s->shut = shut;
  s->riddle = s5_fore_bell;
  s->hints = foundry_hints;
  s->hint_count = 16;
}
