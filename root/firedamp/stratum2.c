/* Rootwell: the stratum's hooks, what grows and burns in it, and the lights that
 * moths fly to. Its creatures are in stratum2_beasts.c, the Mother of Moths in
 * stratum2_mother.c. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "strata.h"
#include "words.h"
#include "stratum2.h"

int mv_moth_flies;
int mv_moth_sits;
int mv_moth_feeds;
int mv_grub_spits;
int mv_snap_waits;
int mv_snap_opens;
int mv_snap_bites;
int mv_weevil_walks;
int mv_weevil_charges;
int mv_weevil_lies;
int mv_weevil_turns;
int mv_puff_walks;
int mv_puff_puffs;
int mv_puff_sleeps;
int mv_mother_flies;
int mv_mother_feeds;
int mv_mother_gusts;
int mv_mother_rages;
int mv_mother_falls;
int pt_grub_head;
int pt_grub_link;
int pt_grub_tail;
int pt_cocoon;
int pt_snap_upper;
int pt_moth_body;

int webbed;
struct Glow glows[GLOWS];
int glow_count;

/* ---- Strands: roots, fuses, vines and moss drawn into the world ---- */

/* "root X Y kind EX EY" on the map: a strand of something that burns from (X, Y)
 * characters to the cell (EX, EY), drawn where there is space while the world is
 * built (the end is a cell because a map has no negative numbers). Roots are
 * rope under bark and catch slowly; fuses catch at once; vines and moss are green
 * and somewhere between. Whatever has caught stays solid while it burns, for
 * some seconds, so a strand must not hang across a way that its fire opens. A
 * strand sags and wavers a little, so that one drawn in several pieces looks
 * grown. "grow" draws one that grows back after it has burnt, slowly and from
 * where it begins, once no fire is on it. */
#define STRANDS 32
#define REGROW_QUIET 200             /* ticks without fire on it before it grows back */
#define REGROW_STEPS 3               /* points of its path poured each tick while it grows */
#define BOWL_NEAR 128                /* cells, each way, from the start of any piece of a fuse to the bowl it feeds (the crown's last begins 115 from it) */
struct Strand {
  int x;                             /* cells */
  int y;
  int dx;
  int dy;
  int mat;
  int thick;
  int quiet;                         /* ticks since fire was last seen on it */
  int grow;                          /* the point it has grown back to, or -1 while it is whole */
  int bowl;                          /* the thing of the bowl it feeds, or -1 */
};
static struct Strand strands[STRANDS];
static int strand_count;

/* What a word of the map makes a strand of. */
static void strand_kind(struct Strand* s, char* word){
  s->mat = ROPE;
  s->thick = 6;
  if (thing_same(word, "fuse")){
    s->mat = FUSE;
    s->thick = 3;
  } else if (thing_same(word, "vine")){
    s->mat = VINE;
    s->thick = 4;
  } else if (thing_same(word, "moss")){
    s->mat = MOSS;
    s->thick = 5;
  } else if (thing_same(word, "thin")) s->thick = 4;
}

/* How many steps a strand has from its beginning to its end: its points are 0 .. this. */
static int strand_points(struct Strand* s){
  return num_max(num_abs(s->dx), num_abs(s->dy));
}

/* Point i of a strand, cells; returns the radius there. */
static int strand_point(struct Strand* s, int i, int* x, int* y){
  int n = num_max(strand_points(s), 1);
  int flat = num_abs(s->dx) > num_abs(s->dy);
  *x = s->x + s->dx * i / n;
  *y = s->y + s->dy * i / n;
  /* Sag in the middle of a long piece, and a slow wave along it. */
  int sag = flat ? (i * (n - i) / n) / 10 : 0;
  int wave = num_sin(i * 23 + s->x * 7) * 3 >> 12;
  if (flat) *y += sag + wave;
  else *x += wave;
  return s->thick / 2 + (num_sin(i * 61 + s->y * 5) > 2600);
}

/* Draw it into the world while it is built: only into space and liquid. */
static void strand_draw(struct Strand* s){
  int n = strand_points(s);
  for (int i = 0; i <= n; i++){
    int x;
    int y;
    int r = strand_point(s, i, &x, &y);
    for (int j = -r; j <= r; j++)
      for (int k = -r; k <= r; k++){
        if (j * j + k * k > r * r + 1) continue;
        int c = CELL_MAT(world_at(x + k, y + j));
        if (c == AIR || (c >= GAS_END && c < LIQUID_END)) world_put(x + k, y + j, land_cell(s->mat, x + k, y + j));
      }
  }
}

/* Fire is on a strand that grows back: no piece of the same fuse grows until the
 * fire has been out for a while, since it runs from one piece into the next. A fuse
 * lit with the wrong fire, whose pieces grew back one by one beside the embers of
 * the others, caught again each time and burnt on for good. */
static void strand_burns(struct Strand* s){
  for (int i = 0; i < strand_count; i++){
    struct Strand* t = &strands[i];
    if (t != s && (s->bowl < 0 || t->bowl != s->bowl)) continue;
    t->quiet = 0;
    t->grow = -1;
  }
}

/* Look along one strand that grows back: is it burning, is it whole? A fuse
 * whose bowl has been lit stays burnt: it has done its work, and it must not bar
 * the way to the door that the bowl opened. Only open air along it counts as
 * missing, since that is all a pour fills again: where it goes through a wall or
 * glass (a hole is only a few cells high, and the strand wavers) it never was,
 * and counting that made two pieces grow back every few ticks, for ever. */
static void strand_check(struct Strand* s, int ticks){
  int n = strand_points(s);
  int missing = 0;
  if (s->bowl >= 0 && game_done(s->bowl)) return;
  for (int i = 0; i <= n; i += 6){
    int x;
    int y;
    strand_point(s, i, &x, &y);
    int mat = CELL_MAT(world_at(x, y));
    if (mat == FLAME || mat == BURNING){
      strand_burns(s);
      return;
    }
    if (mat == AIR) missing++;
  }
  s->quiet += ticks;
  if (missing && s->grow < 0 && s->quiet > REGROW_QUIET) s->grow = 0;
}

/* It grows back a little, from its beginning on; not where Wick is. What still
 * burns where it grows goes out first, or the new fuse would only feed it: a
 * burnt fuse leaves embers along its way for a long time, and to wait for the
 * last of them kept its bowl from being lit for half a minute after the wrong
 * fire (now its fuse is back after 1200 to 1500 ticks). */
#define REGROW_CLEAR 3               /* cells beyond its thickness in which fire goes out */
static void strand_regrow(struct Strand* s){
  int n = strand_points(s);
  for (int k = 0; k < REGROW_STEPS && s->grow >= 0; k++){
    int x;
    int y;
    int r = strand_point(s, s->grow, &x, &y);
    int dx = num_abs(x - (wick.x >> 8));
    int dy = num_abs(y - (wick.y >> 8));
    if (dx > 12 || dy > 12){
      if (CELL_MAT(world_at(x, y)) != s->mat){
        scene_edit(EDIT_TURN, x, y, r + REGROW_CLEAR, BURNING, AIR);
        scene_edit(EDIT_TURN, x, y, r + REGROW_CLEAR, FLAME, AIR);
        scene_edit(EDIT_POUR, x, y, r, s->mat, 256);
      }
      if (s->grow % 8 == 0 && game_near(x << 8, y << 8, 0)) spark_add(SPARK_GLINT, x << 8, y << 8, 0, -20, 18, fire_tone(HUE_COPPER, 3), 1 + SPARK_ADD);
    }
    s->grow += 2;
    if (s->grow > n) s->grow = -1;
  }
}

/* ---- Orange trees ---- */

/* "tree X Y H": a tree of roots H characters high on the ground below (X, Y),
 * with a crown of vines. Its fruit is drawn while the leaves around it last. */
#define TREES 8
#define FRUIT 7
struct Tree {
  int x;                             /* cells: the foot of the trunk */
  int y;
  int h;
};
static struct Tree trees[TREES];
static int tree_count;

/* A ragged ball of something in the world, where there is space. */
static void blob(int x, int y, int r, int mat){
  for (int j = -r; j <= r; j++)
    for (int k = -r; k <= r; k++){
      int edge = r * r - (num_sin((k * 40 + j * 70 + x * 13) & 1023) * r >> 13);
      if (j * j + k * k > edge) continue;
      if (CELL_MAT(world_at(x + k, y + j)) == AIR) world_put(x + k, y + j, land_cell(mat, x + k, y + j));
    }
}

/* Where fruit k of a tree hangs, cells. */
static void fruit_at(struct Tree* t, int k, int* x, int* y){
  int a = k * 157 + t->x * 3;
  *x = t->x + 4 + (num_cos(a) * (10 + k * 3) >> 12);
  *y = t->y - t->h + 8 + (num_sin(a) * 8 >> 12) + (k & 1) * 4;
}

/* Grow a tree into the world while it is built: a trunk of root, three boughs, and
 * balls of vine and moss for the crown. Fire takes it like any other growth. */
static void tree_build(struct Thing* t){
  if (tree_count >= TREES) return;
  struct Tree* tr = &trees[tree_count++];
  struct Strand s;
  tr->x = t->x;
  tr->y = land_floor(t->x, num_max(t->y - 16, WORLD_RIM));
  tr->h = (t->value ? t->value : 5) << TILE_SHIFT;
  /* The trunk leans a little, and forks into three boughs. */
  s.mat = ROPE;
  s.thick = 7;
  s.x = tr->x;
  s.y = tr->y + 2;
  s.dx = 4;
  s.dy = -tr->h * 2 / 3;
  strand_draw(&s);
  int top_x = s.x + s.dx;
  int top_y = s.y + s.dy;
  s.thick = 4;
  for (int b = -1; b <= 1; b++){
    s.x = top_x;
    s.y = top_y;
    s.dx = b * 22;
    s.dy = -tr->h / 3 + num_abs(b) * 10;
    strand_draw(&s);
    blob(top_x + s.dx, top_y + s.dy, 11 + (b == 0) * 3, VINE);
  }
  blob(top_x, top_y - 6, 13, VINE);
  blob(top_x - 12, top_y + 2, 8, MOSS);
  blob(top_x + 14, top_y + 1, 7, MOSS);
}

/* The oranges of a tree. Each hangs from the leaf above it, and is gone when that has
 * burnt. */
static void tree_draw(struct Tree* t){
  if (!game_near(t->x << 8, (t->y - t->h) << 8, 40)) return;
  skin_open();
  for (int k = 0; k < FRUIT; k++){
    int x;
    int y;
    fruit_at(t, k, &x, &y);
    int mat = CELL_MAT(world_at(x, y - 3));
    if (mat != VINE && mat != MOSS) continue;
    int sway = num_sin(play.time * 5 + k * 200) >> 10;
    skin_layer = 0;
    skin_limb(x << 8, (y - 3) << 8, 60, (x << 8) + sway, (y << 8) - 200, 60, C_GREEN);
    skin_ball((x << 8) + sway, (y << 8) + 300, 420, C_ORANGE);
    skin_layer = 2;
    skin_ball((x << 8) + sway - 120, (y << 8) + 160, 160, C_ORANGE + 1);
  }
  skin_close(0);
}

/* ---- Breaths: sparks that the air carries up out of cracks (not the
 * draught of draught.c, which leads to what comes next) ---- */

/* "breath X Y R" is also a bed of embers, a disc of glowing coal of radius R
 * cells that is set into the floor below (X, Y) with its top at the floor: it
 * keeps Wick warm, and what of it burns away is laid again, so that it never
 * runs out. It lies beside what takes a bomb, for the flame a bomb costs. */
#define BREATHS 8
#define BED_AGAIN 150                /* ticks between two layings of a bed, while it is near the picture */
static int breath_x[BREATHS];
static int breath_y[BREATHS];
static int breath_r[BREATHS];
static int breath_count;

/* One spark every six ticks from a crack in the ground, if it is in the picture;
 * now and then a bed of embers gets back the coal that has burnt away (COKE takes
 * the place only of what is not solid, so the rock around it stays). */
static void breath_tick(int k){
  int x = breath_x[k];
  int y = breath_y[k];
  int r = breath_r[k];
  if (!game_near(x, y, 20)) return;
  if (r && (play.time + k * 37) % BED_AGAIN == 0) scene_edit(EDIT_LAY, x >> 8, (y >> 8) + r, r, COKE, 256);
  if ((play.time + k * 5) % 6) return;
  spark_add(SPARK_EMBER, x + num_spread(2400), y, num_spread(60), -240 - num_random(160), 50 + num_random(30), fire_tone(HUE_CARBON, 3 + num_random(4)), 1 + SPARK_ADD);
}

/* ---- What comes down when something is taken ---- */

/* "sandfall X Y W H": sand runs into that box when the burrow is taken, and Wick
 * burrows out. (The roof that came down in the bomb's room when it was taken shut
 * in whoever came back there with little flame.) */
#define FALLS 4
#define FALL_TICKS 48                /* from the first stone to the last */
struct Fall {
  int x;                             /* cells */
  int y;
  int w;
  int h;
  int time;                          /* ticks since it began, or -1 */
};
static struct Fall falls[FALLS];
static int fall_count;
/* Panes of glass ("pane" on the map). Glass would break a cell or two at a
 * time under spits, and a dash would stop on it; a pane instead shatters whole
 * when fire or Wick's dash comes to it: the lid of the second heart's case is
 * one. */
#define PANES 4
#define PANE_REACH 10                /* cells around a pane in which a dash breaks it */
#define PANE_TOUCH 4                 /* cells around it in which fire does */
struct Pane {
  int x0;                            /* cells */
  int y0;
  int w;
  int h;
  int whole;
  int thing;                         /* its number on the map: once broken it is done, and stays so */
};
static struct Pane panes[PANES];
static int pane_count;
/* Plugs of earth ("seal" on the map), in the same boxes: round stones packed into
 * the way (stone_cell), so that it is plain which earth gives way, and that it is
 * no crust waiting for a colour. A bomb's own blast breaks
 * earth only within about twelve cells, so that one at the foot of a bank dug a
 * pit, or nothing when it lay a little too far off; instead a bomb that bursts
 * anywhere within SEAL_REACH of a plug brings all of it down at once
 * (seals_tick). */
#define SEALS 6
#define SEAL_REACH 40                /* cells from a plug within which a bomb brings it down */
static struct Pane seals[SEALS];
static int seal_count;
/* Crust ("crust X Y W H" on the map, a box of cells in the same way): what Wick's
 * fire has burnt of it stays burnt. Once less than half of it is left it is done,
 * and a world that is built again from the map (after a journey from lamp to lamp,
 * or a game taken up again) leaves all of it out: until then the crust east of the
 * crystal stood whole again after such a journey, and a way that had been opened
 * looked shut (playtests). cells is how much there was, every other cell of every
 * other row counted; 0 once it is done. */
#define CRUSTS 2
#define CRUST_LOOKS 32               /* ticks between two looks at a crust */
struct Crust {
  int x0;
  int y0;
  int w;
  int h;
  int cells;
  int thing;
};
static struct Crust crusts[CRUSTS];
static int crust_count;
/* Wick's bombs in flight, and where each was a tick ago. */
#define BOMBS 4
static struct Spit* bomb_spit[BOMBS];
static int bomb_x[4];
static int bomb_y[4];
static int had_gifts;                /* the gifts Wick had a tick ago */

/* Move a fall of sand on by a tick; the first one makes the noise. */
static void fall_tick(struct Fall* f){
  if (f->time < 0) return;
  int t = f->time++;
  if (t > FALL_TICKS){
    f->time = -1;
    return;
  }
  if (t == 0){
    sound_play(SFX_CRUMBLE, 256, 160);
    game_shake(1800);
  }
  /* The box fills from the top down, a row of pours a tick. */
  int rows = f->h * t / FALL_TICKS;
  int r = 5;
  for (int x = f->x + r; x < f->x + f->w + r; x += r * 2) scene_edit(EDIT_POUR, x, f->y + rows, r + 1, SAND, 256);
  if (t % 3 == 0) spark_burst(SPARK_DUST, (f->x + num_random(f->w)) << 8, (f->y + rows) << 8, 4, 500, 0, 400, 30, skin_mix(120, 112, 96, 0), 2);
  if (t % 9 == 0) sound_play(SFX_CRUMBLE, 140, 200 + num_random(80));
}

/* ---- Fungus lamps ---- */

/* "glow X Y HUE N": a light of fungus that reaches N blocks. Moths drink it, and
 * it comes back by itself. */
static void glow_draw(struct Glow* g){
  if (!game_near(g->x, g->y, g->reach * 4) || g->bright < 8) return;
  int waver = (num_sin(play.time * 9 + g->x) + num_sin(play.time * 23 + g->y)) >> 8;
  fire_lamp(g->x, g->y, num_max(4, g->reach * g->bright >> 8), g->hue, (520 + waver * 3) * g->bright >> 8);
}

/* ---- Lights that moths fly to ---- */

#define FIRES 8
#define FIRE_LIFE 120                /* ticks for which a fire that was seen is remembered */
static int fire_x[FIRES];
static int fire_y[FIRES];
static int fire_life[FIRES];

void lure_fire(int x, int y){
  int oldest = 0;
  for (int i = 0; i < FIRES; i++){
    if (fire_life[i] > 0 && num_abs(fire_x[i] - x) < 6000 && num_abs(fire_y[i] - y) < 6000){
      fire_life[i] = FIRE_LIFE;
      return;
    }
    if (fire_life[i] < fire_life[oldest]) oldest = i;
  }
  fire_x[oldest] = x;
  fire_y[oldest] = y;
  fire_life[oldest] = FIRE_LIFE;
}

/* Nothing firm between two places? Looked at every three cells. */
static int in_sight(int x0, int y0, int x1, int y1){
  int dx = num_clamp(x1 - x0, -120000, 120000);
  int dy = num_clamp(y1 - y0, -120000, 120000);
  int n = num_max(num_abs(dx), num_abs(dy)) / 768 + 1;
  for (int i = 1; i < n; i++) if (grip_firm(x0 + dx / n * i, y0 + dy / n * i)) return 0;
  return 1;
}

/* The best light found so far by lure_find. */
static int best_score;
static int best_kind;
static int best_which;
static int best_x;
static int best_y;

/* A light of some strength at (x, y): does it pull harder than the best so far?
 * It pulls less the further it is, and not at all through walls. */
static void consider(int x0, int y0, int range, int kind, int which, int x, int y, int strength){
  int dx = num_abs(num_clamp(x - x0, -200000, 200000)) >> 8;
  int dy = num_abs(num_clamp(y - y0, -200000, 200000)) >> 8;
  if (dx > range || dy > range) return;
  int d = num_max(dx, dy) + num_min(dx, dy) / 2;
  int score = strength * 128 / (128 + d);
  if (score <= best_score || (d > 20 && !in_sight(x0, y0, x, y))) return;
  best_score = score;
  best_kind = kind;
  best_which = which;
  best_x = x;
  best_y = y;
}

/* Is a place in the arena of the boss that is being fought? */
static int in_hall(int x, int y){
  int cx = x >> 8;
  int cy = y >> 8;
  return play.arena[2] && cx >= play.arena[0] && cx <= play.arena[2] && cy >= play.arena[1] && cy <= play.arena[3];
}

int lure_find(int x, int y, int range, int hall, int* lx, int* ly, int* which){
  best_score = 0;
  best_kind = LURE_NONE;
  best_which = -1;
  best_x = x;
  best_y = y;
  /* Red fire stuck to a wall: brighter than Wick and all else outside the
   * hall, a little less than a lantern just bared in it. */
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side == SPIT_OURS && s->way == FLY_STICK && s->beast < 0 && (!hall || in_hall(s->x, s->y))) consider(x, y, range, LURE_FLARE, i, s->x, s->y, 200);
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || !(b->kind->flags & KIND_CALM)) continue;
    char* name = b->kind->name;
    /* The Mother's lanterns are bright once the silk around them has burnt. */
    if (name[0] == 'h' && name[1] == 'a' && b->a > 0) consider(x, y, range, LURE_HALL, i, b->x, b->y, 40 + (b->state ? 0 : 200) * b->a / 256);
    else if (hall) continue;
    else if (name[0] == 'l' && name[1] == 'a' && b->state == 0) consider(x, y, range, LURE_LAMP, i, b->x, b->y + 1500, 150);
    else if (name[0] == 'b' && name[1] == 'o' && b->state == 1) consider(x, y, range, LURE_LAMP, i, b->x, b->y - 900, 130);
  }
  if (!hall){
    for (int i = 0; i < glow_count; i++)
      if (glows[i].bright > 24) consider(x, y, range, LURE_LAMP, 100 + i, glows[i].x, glows[i].y, 50 + glows[i].bright * 80 / 256);
    for (int i = 0; i < FIRES; i++)
      if (fire_life[i] > 0) consider(x, y, range, LURE_FIRE, i, fire_x[i], fire_y[i], 160);
  }
  /* Wick himself: the more fire, the stronger. In the hall he has to outshine
   * the lanterns before she comes for him. */
  if (!play.died && !play.held){
    int part = play.flame * 90 / num_max(game_most(), 1);
    consider(x, y, range, LURE_WICK, -1, wick.x, wick.y, (hall ? 70 : 90) + part);
  }
  *lx = best_x;
  *ly = best_y;
  *which = best_which;
  return best_kind;
}

void lure_drink(int kind, int which, int amount){
  if (kind == LURE_WICK) flame_drain(amount);
  else if (kind == LURE_FLARE && which >= 0 && which < SPITS && spits[which].side && spits[which].life > amount) spits[which].life -= amount;
  else if (kind == LURE_LAMP && which >= 100 && which - 100 < glow_count){
    struct Glow* g = &glows[which - 100];
    g->bright = num_max(0, g->bright - amount);
  } else if (kind == LURE_HALL && which >= 0 && which < BEASTS && beasts[which].kind) beasts[which].a = num_max(0, beasts[which].a - amount);
}

/* ---- Spore clouds ---- */

/* What a puffcap lets out: harmless, until fire comes to it; then the whole cloud
 * goes up at once. Wick is fire himself. */
#define CLOUDS 8
#define CLOUD_LIFE 420               /* ticks before the spores have settled */
#define CLOUD_SINKS 22               /* 1/256 cells a tick */
struct Cloud {
  int x;                             /* 1/256 cells */
  int y;
  int r;                             /* cells */
  int life;
  int fuse;                          /* ticks until it goes up, once lit; 0 while it is not */
  int hue;
};
static struct Cloud clouds[CLOUDS];

void spores_add(int x, int y, int r, int lit){
  int k = 0;
  for (int i = 0; i < CLOUDS; i++) if (clouds[i].life < clouds[k].life) k = i;
  struct Cloud* c = &clouds[k];
  c->x = x;
  c->y = y;
  c->r = r;
  c->life = CLOUD_LIFE;
  c->fuse = lit >= 0 ? 8 : 0;
  c->hue = lit;
  scene_edit(EDIT_POUR, x >> 8, y >> 8, r, SPORE, 120);
}

/* A cloud of spores sinks until it has settled. A flame in it, or Wick, lights it, and
 * a few ticks later it goes up as a whole. */
static void cloud_tick(struct Cloud* c){
  if (c->life <= 0) return;
  c->life--;
  c->y += CLOUD_SINKS;
  if (c->fuse){
    if (--c->fuse) return;
    /* It goes up. */
    int x = c->x;
    int y = c->y;
    /* The spores themselves burn as well: the fire set here is less than the
     * cloud, which keeps the flash within what a picture can afford. */
    spit_blast(x, y, c->r * 2 / 3, 24, c->hue, 22);
    scene_edit(EDIT_FIRE, x >> 8, y >> 8, c->r * 2 / 3, c->hue, 200);
    spark_fire(SPARK_SPARK, x, y, 18, 1400, 0, -200, c->hue);
    if (num_abs(wick.x - x) < (c->r + 6) << 8 && num_abs(wick.y - y) < (c->r + 6) << 8) flame_hurt(7, x, y);
    c->life = 0;
    return;
  }
  /* Fire in it, or Wick? Three cells a tick are looked at. */
  for (int k = 0; k < 3; k++){
    int cx = (c->x >> 8) + num_spread(c->r);
    int cy = (c->y >> 8) + num_spread(c->r);
    int cell = world_at(cx, cy);
    int mat = CELL_MAT(cell);
    if (mat == FLAME || mat == BURNING || mat == LAVA){
      c->fuse = 6;
      c->hue = mat == LAVA ? HUE_CARBON : COL_HUE(CELL_COL(cell));
      sound_play(SFX_WHOOSH, 200, 330);
      return;
    }
  }
  if (num_abs(wick.x - c->x) < c->r << 8 && num_abs(wick.y - c->y) < c->r << 8 && !play.ember){
    c->fuse = 12;
    c->hue = saved.hue;
    sound_play(SFX_WHOOSH, 160, 380);
  }
}

/* ---- The stratum ---- */

#define HOLE_HALF 10                 /* half the length of a hole through a wall: a character and a little */
#define SEAL_MOST 160                /* cells: the largest plug of earth */
#define STONE_W 8                    /* cells along a row of a plug's stones from one to the next, */
#define STONE_H 6                    /* and from one row to the next */

/* A cell of a plug of earth at (x, y), cells: in one of the round stones packed into it, or in the dark earth between
 * them. The stones lie in rows, every other one half a stone along, each a little off its place, of its own size and
 * shade, pale as sandstone, paler at its top and grey at its rim and foot. Nothing in a plug glows: crust has cracks
 * that glow in the colour of the fire it waits for, and newcomers took the old plugs, whose cracks glowed ember
 * orange, for a crust. The place alone decides the pattern, so that a plug looks the same at every visit. */
static int stone_cell(int x, int y){
  int least = 1 << 30;
  int cell = CELL(DIRT, COL_CHAR + ((x + y) & 1));
  int r0 = y / STONE_H;
  for (int r = r0 - 1; r <= r0 + 1; r++){
    int shift = (r & 1) * STONE_W / 2;
    int i0 = (x + shift) / STONE_W;
    for (int i = i0 - 1; i <= i0 + 1; i++){
      unsigned h = ((unsigned)i * 0x9E3779B1u ^ (unsigned)r * 0x85EBCA6Bu) * 0xC2B2AE35u;
      h ^= h >> 15;
      int a = 7 + (int)(h & 1) * 2;            /* its width and height in half cells */
      int b = 5 + (int)(h >> 1 & 1) * 2;
      int dx = 2 * (x - (i * STONE_W - shift + STONE_W / 2 + (int)(h >> 2 & 3) - 1));
      int dy = 2 * (y - (r * STONE_H + STONE_H / 2 + (int)(h >> 4 & 1)));
      int far = (dx * dx * b * b + dy * dy * a * a) * 16 / (a * a * b * b);   /* 16 at its rim */
      if (far > 16 || far >= least) continue;
      least = far;
      int tone = (int)(h >> 5 & 3);
      cell = CELL(DIRT, far > 11 ? COL_SAND + (tone & 1) : dy < -b / 2 ? COL_SALT + (tone & 1) : dy > b / 2 ? COL_SAND + 3 + (tone & 1) : COL_SAND + 6 + (tone & 1));
    }
  }
  return cell;
}

/* A thing of the map that only this stratum knows. */
static int thing(struct Thing* t, int number){
  if (thing_same(t->kind, "root") || thing_same(t->kind, "grow")){
    struct Strand s;
    struct Strand* into = &s;
    if (thing_same(t->kind, "grow") && strand_count < STRANDS) into = &strands[strand_count++];
    strand_kind(into, t->word);
    into->x = t->x;
    into->y = t->y;
    into->dx = t->value - t->x;
    into->dy = t->more - t->y;
    into->quiet = 0;
    into->grow = -1;
    into->bowl = -1;
    for (int i = 0; i < land->things; i++){
      struct Thing* b = &land->thing[i];
      if (thing_same(b->kind, "bowl") && num_abs(b->x - t->x) < BOWL_NEAR && num_abs(b->y - t->y) < BOWL_NEAR) into->bowl = i;
    }
    strand_draw(into);
    return 1;
  }
  if (thing_same(t->kind, "tree")){
    tree_build(t);
    return 1;
  }
  if (thing_same(t->kind, "breath")){
    if (breath_count < BREATHS){
      /* A bed lies in the floor below the place on the map. */
      int r = num_clamp(t->value, 0, 12);
      int y = r ? land_floor(t->x, t->y) : t->y;
      breath_x[breath_count] = t->x << 8;
      breath_y[breath_count] = y << 8;
      breath_r[breath_count] = r;
      breath_count++;
      for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
          if (i * i + j * j <= r * r && CELL_MAT(world_at(t->x + i, y + r + j)) != BEDROCK) world_put(t->x + i, y + r + j, sim_fresh(COKE, num_random(1 << 24) << 8));
    }
    return 1;
  }
  if (thing_same(t->kind, "sandfall")){
    if (fall_count < FALLS){
      struct Fall* f = &falls[fall_count++];
      f->x = t->x - 8;
      f->y = t->y - 8;
      f->w = t->value << TILE_SHIFT;
      f->h = t->more << TILE_SHIFT;
      f->time = -1;
    }
    return 1;
  }
  if (thing_same(t->kind, "hole")){
    /* "hole X Y R": a slot 2R + 1 cells high, straight through a wall one
     * character thick, for a fuse (or a well aimed spit) to pass and too low for
     * Wick. Hardrock stays. */
    int r = num_clamp(t->value, 1, 6);
    for (int j = -r; j <= r; j++)
      for (int k = -HOLE_HALF; k <= HOLE_HALF; k++){
        int mat = CELL_MAT(world_at(t->x + k, t->y + j));
        if (mat != HARDROCK && mat != BEDROCK) world_put(t->x + k, t->y + j, 0);
      }
    return 1;
  }
  if (thing_same(t->kind, "seal") || thing_same(t->kind, "pane")){
    /* "seal X Y W H": a plug of earth W cells wide and H high, its top at Y and
     * its middle at X, across a way that the bomb opens: one bomb anywhere
     * near brings all of it down (seal_open), where a character of rock would
     * take three. (Later the burrow goes through earth as well.) "pane" is the
     * same in glass, which shatters whole when Wick's fire or his dash comes
     * to it (panes_tick). */
    int w = num_clamp(t->value, 1, SEAL_MOST);
    int h = num_clamp(t->more, 1, SEAL_MOST);
    int mat = thing_same(t->kind, "pane") ? GLASS : DIRT;
    struct Pane* p = mat == GLASS ? (pane_count < PANES ? &panes[pane_count++] : NULL) : seal_count < SEALS ? &seals[seal_count++] : NULL;
    /* One that has been broken stays so, after a death or a rest. */
    if (!p || game_done(number)) return 1;
    p->x0 = t->x - w / 2;
    p->y0 = t->y;
    p->w = w;
    p->h = h;
    p->whole = 1;
    p->thing = number;
    /* It fills what is open in its box and leaves the rock around it: what
     * comes down later is only the plug, packed stones (stone_cell). */
    for (int y = p->y0; y < p->y0 + h; y++)
      for (int x = p->x0; x < p->x0 + w; x++)
        if (!IS_SOLID(CELL_MAT(world_at(x, y)))) world_put(x, y, mat == GLASS ? land_cell(GLASS, x, y) : stone_cell(x, y));
    return 1;
  }
  if (thing_same(t->kind, "crust")){
    if (crust_count >= CRUSTS) return 1;
    struct Crust* c = &crusts[crust_count++];
    c->w = num_clamp(t->value, 1, SEAL_MOST);
    c->h = num_clamp(t->more, 1, SEAL_MOST);
    c->x0 = t->x - c->w / 2;
    c->y0 = t->y;
    c->thing = number;
    c->cells = 0;
    for (int y = c->y0; y < c->y0 + c->h; y++)
      for (int x = c->x0; x < c->x0 + c->w; x++){
        if (CELL_MAT(world_at(x, y)) != WARD) continue;
        if (game_done(number)) world_put(x, y, 0);
        else c->cells += !(x & 1) && !(y & 1);
      }
    return 1;
  }
  if (thing_same(t->kind, "glow")){
    if (glow_count < GLOWS){
      struct Glow* g = &glows[glow_count++];
      g->x = t->x << 8;
      g->y = t->y << 8;
      g->hue = t->value & 7;
      g->reach = t->more ? t->more : 12;
      g->bright = 256;
    }
    return 1;
  }
  return 0;
}

/* The map is about to be built into the world: forget the last one's things, and
 * find the moves and parts of the painted creatures. */
static void dress(void){
  strand_count = 0;
  tree_count = 0;
  breath_count = 0;
  fall_count = 0;
  glow_count = 0;
  pane_count = 0;
  crust_count = 0;
  seal_count = 0;
  mv_moth_flies = act_find("moth-flies");
  mv_moth_sits = act_find("moth-sits");
  mv_moth_feeds = act_find("moth-feeds");
  mv_grub_spits = act_find("grub-spits");
  mv_snap_waits = act_find("snap-waits");
  mv_snap_opens = act_find("snap-opens");
  mv_snap_bites = act_find("snap-bites");
  mv_weevil_walks = act_find("weevil-walks");
  mv_weevil_charges = act_find("weevil-charges");
  mv_weevil_lies = act_find("weevil-lies");
  mv_weevil_turns = act_find("weevil-turns");
  mv_puff_walks = act_find("puff-walks");
  mv_puff_puffs = act_find("puff-puffs");
  mv_puff_sleeps = act_find("puff-sleeps");
  mv_mother_flies = act_find("mother-flies");
  mv_mother_feeds = act_find("mother-feeds");
  mv_mother_gusts = act_find("mother-gusts");
  mv_mother_rages = act_find("mother-rages");
  mv_mother_falls = act_find("mother-falls");
  pt_grub_head = skin_figure("grub-head");
  pt_grub_link = skin_figure("grub-link");
  pt_grub_tail = skin_figure("grub-tail");
  pt_cocoon = skin_figure("cocoon");
  pt_snap_upper = skin_figure("snap-upper");
  pt_moth_body = skin_figure("moth-body");
  skin_tone[C_SILK] = skin_mix(120, 116, 104, 0);
  skin_tone[C_SILK + 1] = skin_mix(190, 186, 170, 0);
  skin_tone[C_SILK + 2] = skin_mix(236, 232, 216, 0);
  skin_tone[C_ORANGE] = skin_mix(230, 110, 24, 0);
  skin_tone[C_ORANGE + 1] = skin_mix(255, 190, 90, 0);
  skin_tone[C_GREEN] = skin_mix(40, 70, 36, 0);
  skin_tone[C_GREEN + 1] = skin_mix(70, 120, 52, 0);
  skin_tone[C_GREEN + 2] = skin_mix(130, 180, 80, 0);
  skin_tone[C_PALE] = skin_mix(200, 196, 180, 0);
  skin_tone[C_PALE + 1] = skin_mix(240, 236, 220, 0);
  skin_tone[C_PALE + 2] = skin_mix(200, 240, 255, 1);
  skin_tone[C_GLASS] = skin_mix(150, 200, 190, 0);
  skin_tone[C_GLASS + 1] = skin_mix(170, 130, 60, 0);
}

/* Begin a visit: nothing hangs in the air, and what Wick has now does not count as
 * just taken. */
static void enter(void){
  had_gifts = saved.gifts;
  webbed = 0;
  for (int i = 0; i < BOMBS; i++) bomb_spit[i] = NULL;
  for (int i = 0; i < FIRES; i++) fire_life[i] = 0;
  for (int i = 0; i < CLOUDS; i++) clouds[i].life = 0;
  for (int i = 0; i < fall_count; i++) falls[i].time = -1;
  hall_enter();
}

/* Wick has sat down at a hearth or lost his fire: silk, spores and the fight in the
 * hall are over, and the fungus lamps are full again. */
static void rest(void){
  webbed = 0;
  for (int i = 0; i < BOMBS; i++) bomb_spit[i] = NULL;
  for (int i = 0; i < CLOUDS; i++) clouds[i].life = 0;
  for (int i = 0; i < glow_count; i++) glows[i].bright = 256;
  hall_enter();
}

/* Silk on Wick makes him slow; a dash tears it. */
static void steer(struct Pad* pad){
  if (webbed <= 0) return;
  webbed--;
  wick.slow = num_max(wick.slow, 45);
}

/* Is (x, y), in 1/256 cells, within `reach` cells of the pane? */
static int near_pane(struct Pane* p, int x, int y, int reach){
  x >>= 8;
  y >>= 8;
  return x >= p->x0 - reach && x < p->x0 + p->w + reach && y >= p->y0 - reach && y < p->y0 + p->h + reach;
}

/* A pane breaks when Wick dashes at it or any fire of his comes to it: a
 * burrowing dash down onto the heart's case goes on into it. Runs before the
 * spits move, so that one which would hit the pane flies on through. */
static void panes_tick(void){
  for (int i = 0; i < pane_count; i++){
    struct Pane* p = &panes[i];
    if (!p->whole) continue;
    int struck = wick.dash && near_pane(p, wick.x, wick.y, PANE_REACH);
    for (int k = 0; k < SPITS && !struck; k++){
      struct Spit* f = &spits[k];
      if (f->side == SPIT_OURS && f->life > 0 && near_pane(p, f->x, f->y, PANE_TOUCH)) struck = 1;
    }
    if (!struck) continue;
    p->whole = 0;
    game_do(p->thing);
    int cx = p->x0 + p->w / 2;
    int cy = p->y0 + p->h / 2;
    scene_edit(EDIT_TURN, cx, cy, num_max(p->w, p->h) / 2 + 2, GLASS, AIR);
    for (int k = 0; k < p->w; k += 6)
      spark_burst(SPARK_SPARK, (p->x0 + k) << 8, cy << 8, 2, 600, 0, 200, 40, skin_tone[C_GLASS], 1);
    sound_play(SFX_GLASS, 230, 256);
  }
}

/* A bomb has burst at (x, y), in cells: every whole plug of earth within
 * SEAL_REACH of it comes down at once, all of it, and the fire that was behind
 * it flies out. */
static void seal_open(int x, int y){
  for (int i = 0; i < seal_count; i++){
    struct Pane* p = &seals[i];
    int dx = num_max(0, num_max(p->x0 - x, x - (p->x0 + p->w)));
    int dy = num_max(0, num_max(p->y0 - y, y - (p->y0 + p->h)));
    if (!p->whole || num_length(dx, dy) > SEAL_REACH) continue;
    p->whole = 0;
    game_do(p->thing);
    scene_edit(EDIT_SWAP, p->x0, p->y0, p->w, p->h, DIRT);
    int tall = p->h > p->w;
    for (int k = 0; k < (tall ? p->h : p->w); k += 8){
      int sx = (p->x0 + (tall ? p->w / 2 : k)) << 8;
      int sy = (p->y0 + (tall ? k : p->h / 2)) << 8;
      spark_burst(SPARK_DUST, sx, sy, 4, 700, 0, 300, 40, skin_mix(120, 96, 70, 0), 2);
      spark_fire(SPARK_EMBER, sx, sy, 3, 600, 0, -200, HUE_CARBON);
    }
    sound_play(SFX_CRUMBLE, 256, 170);
    game_shake(1500);
  }
}

/* Follows Wick's bombs to where they burst, for the plugs of earth. Runs before
 * the spits move, so a bomb that is gone since the tick before burst where it
 * was then, give or take its last step, which a bomb at rest hardly makes. */
static void seals_tick(void){
  for (int i = 0; i < BOMBS; i++){
    struct Spit* s = bomb_spit[i];
    if (!s) continue;
    if (s->side == SPIT_OURS && s->way == FLY_BOMB && s->life > 0){
      bomb_x[i] = s->x;
      bomb_y[i] = s->y;
      continue;
    }
    bomb_spit[i] = NULL;
    seal_open(bomb_x[i] >> 8, bomb_y[i] >> 8);
  }
  for (int k = 0; k < SPITS; k++){
    struct Spit* s = &spits[k];
    if (s->side != SPIT_OURS || s->way != FLY_BOMB || s->life <= 0) continue;
    int known = 0;
    int slot = -1;
    for (int i = 0; i < BOMBS; i++){
      if (bomb_spit[i] == s) known = 1;
      else if (!bomb_spit[i]) slot = i;
    }
    if (known || slot < 0) continue;
    bomb_spit[slot] = s;
    bomb_x[slot] = s->x;
    bomb_y[slot] = s->y;
  }
}

/* ---- What the riddles answer ---- */

/* The fuses that grow back, each with its bowl behind glass, the plugs of earth and the crust answer a spit that does
 * nothing to them, and E beside them: with the crystal of the salt that they wait for, with sparks that run the way the
 * fire has to take, or with the dust that comes out of a plug. */
#define ASK_BESIDE 24                /* cells from what is asked about to each side, */
#define ASK_UNDER 64                 /* and how far below it Wick may stand: the fuses end above his head */
#define FUSE_HIT 6                   /* cells from a fuse within which a spit has hit it */
#define GLASS_NEAR 40                /* cells from such a fuse within which glass is that before its bowl */
#define CRUST_ABOVE 32               /* cells above Wick's middle to which a crust is beside him (it is a character thick) */

/* The plug of earth that is still whole and within `reach` cells of (x, y), cells: its number, or -1. */
static int seal_near(int x, int y, int reach){
  for (int i = 0; i < seal_count; i++){
    struct Pane* p = &seals[i];
    if (p->whole && x >= p->x0 - reach && x < p->x0 + p->w + reach && y >= p->y0 - reach && y < p->y0 + p->h + reach) return i;
  }
  return -1;
}

/* The fuse whose bowl is not lit yet and that has a point within `side` cells of (x, y), cells, to either side, at
 * most `under` cells above it and `over` cells below it; NULL if there is none. The point goes to *px, *py. Each piece
 * is looked at point by point only if (x, y) is near its box. */
static struct Strand* fuse_near(int x, int y, int side, int under, int over, int* px, int* py){
  for (int i = 0; i < strand_count; i++){
    struct Strand* s = &strands[i];
    if (s->mat != FUSE || s->bowl < 0 || game_done(s->bowl)) continue;
    if (x < num_min(s->x, s->x + s->dx) - side - 4 || x > num_max(s->x, s->x + s->dx) + side + 4) continue;
    if (y < num_min(s->y, s->y + s->dy) - over - 4 || y > num_max(s->y, s->y + s->dy) + under + 4) continue;
    for (int k = 0; k <= strand_points(s); k += 2){
      strand_point(s, k, px, py);
      if (num_abs(*px - x) <= side && *py >= y - under && *py <= y + over) return s;
    }
  }
  return NULL;
}

/* A cell of crust beside Wick, at (x, y) cells, from ASK_BESIDE to either side and from CRUST_ABOVE above his middle
 * to his feet: the colour it yields to, or -1. Its place goes to *cx, *cy. Every eighth cell is enough: the crusts
 * of the map are whole characters. */
static int crust_near(int x, int y, int* cx, int* cy){
  for (int j = -CRUST_ABOVE; j <= 8; j += 8)
    for (int i = -ASK_BESIDE; i <= ASK_BESIDE; i += 8){
      int c = world_at(x + i, y + j);
      if (CELL_MAT(c) != WARD) continue;
      *cx = x + i;
      *cy = y + j;
      return WARD_HUE(CELL_COL(c));
    }
  return -1;
}

/* Is one of Wick's bombs within r cells of (x, y)? What it hits bursts in a moment, and need not be told about. All
 * spits are looked at: a bomb thrown at what he stands on hits it in the tick it was thrown, before seals_tick knows it. */
static int bomb_near(int x, int y, int r){
  for (int k = 0; k < SPITS; k++){
    struct Spit* s = &spits[k];
    if (s->side == SPIT_OURS && s->way == FLY_BOMB && s->life > 0 && num_abs((s->x >> 8) - x) <= r && num_abs((s->y >> 8) - y) <= r) return 1;
  }
  return 0;
}

/* A spark runs along a fuse, from its lower end up to the bowl behind the glass: the way that fire has to take. */
#define SPARK_EVERY 3                /* points of the fuse */
#define SPARKS_LAST 50               /* ticks until the last of them, beside the bowl, goes out */
static void fuse_shows(struct Strand* s){
  int n = strand_points(s);
  int x;
  int y;
  int far = 1 << 30;
  int from = 0;
  /* It has been laid from one end or from the other. */
  for (int end = 0; end < 2; end++){
    strand_point(s, end ? n : 0, &x, &y);
    int away = num_length(x - land->thing[s->bowl].x, y - land->thing[s->bowl].y);
    if (away < far) from = !end;
    far = num_min(far, away);
  }
  for (int k = 0; k <= n; k += SPARK_EVERY){
    int after = 6 + (from ? n - k : k) * SPARKS_LAST / num_max(n, 1);
    strand_point(s, k, &x, &y);
    spark_add(SPARK_GLINT, x << 8, y << 8, 0, 0, after, fire_tone(HUE_CARBON, 6), 1 + SPARK_ADD);
  }
}

/* A spit has hit (x, y), cells, of that material (strata.h): dust and small stones come out of a plug of earth, and the bomb
 * hangs over it, which alone brings it down; from the glass before a bowl that a fuse feeds sparks show the way along the fuse; and one hit with fire
 * of a colour that its bowl does not want shows that way and the crystal that it does want. A green spit bounces on, and what
 * it hits next waits a moment (thing_knock). */
static int knock(int x, int y, int mat, int hue){
  int px;
  int py;
  struct Strand* s = NULL;
  if (thing_boss >= 0) return 0;
  if (mat == DIRT){
    if (seal_near(x, y, 3) < 0 || bomb_near(x, y, 24)) return 0;
    spark_burst(SPARK_DUST, x << 8, y << 8, 14, 420, 0, 120, 46, skin_mix(150, 128, 96, 0), 2);
    sound_play(SFX_CRUMBLE, 110, 330);
    game_wants(WANTS_FORM + FORM_BOMB);
    return 1;
  }
  if (mat == GLASS) s = fuse_near(x, y, GLASS_NEAR, GLASS_NEAR, GLASS_NEAR, &px, &py);
  if (s){
    fuse_shows(s);
    return 1;
  }
  if (mat == FUSE) s = fuse_near(x, y, FUSE_HIT, FUSE_HIT, FUSE_HIT, &px, &py);
  int want = s ? land->thing[s->bowl].more : 0;
  if (!want || (want & 7) == hue) return 0;
  fuse_shows(s);
  game_wants(want & 7);
  return 1;
}

/* E below a fuse whose bowl is not lit yet or beside the crust (strata.h): what they show to a spit. Not while anybody is
 * about to fight, and offered only once he has pondered over it for a moment. */
#define ASK_PEACE 200                /* ticks since the last enemy noticed him */
static char* riddle(int now, int* x, int* y){
  int wx = wick.x >> 8;
  int wy = wick.y >> 8;
  int px;
  int py;
  if (play.fight < ASK_PEACE || play.held || play.died || play.ember || thing_boss >= 0) return NULL;
  if (!now && play.still < THING_PONDERS) return NULL;
  struct Strand* s = fuse_near(wx, wy, ASK_BESIDE, ASK_UNDER, ASK_BESIDE, &px, &py);
  int hue = s ? land->thing[s->bowl].more & 7 : crust_near(wx, wy, &px, &py);
  if (hue < 0) return NULL;
  *x = px << 8;
  *y = py << 8;
  if (now){
    if (s) fuse_shows(s);
    game_struck(*x, *y);
    game_wants(hue);
  }
  return "E";
}

/* Is less than half of a crust left? Then it is done. */
static void crusts_tick(void){
  for (int i = 0; i < crust_count; i++){
    struct Crust* c = &crusts[i];
    if (!c->cells || (play.time + i * CRUST_LOOKS / 2) % CRUST_LOOKS) continue;
    int left = 0;
    for (int y = (c->y0 + 1) & ~1; y < c->y0 + c->h; y += 2)
      for (int x = (c->x0 + 1) & ~1; x < c->x0 + c->w; x += 2) left += CELL_MAT(world_at(x, y)) == WARD;
    if (left * 2 >= c->cells) continue;
    game_do(c->thing);
    c->cells = 0;
  }
}

/* One tick of everything that only Rootwell has. The strands are looked at one a tick,
 * since that means reading the world along them. */
static void tick(void){
  panes_tick();
  crusts_tick();
  if (seal_count) seals_tick();
  if (strand_count){
    struct Strand* s = &strands[play.time % strand_count];
    strand_check(s, strand_count);
  }
  for (int i = 0; i < strand_count; i++) if (strands[i].grow >= 0) strand_regrow(&strands[i]);
  for (int i = 0; i < breath_count; i++) breath_tick(i);
  /* What was just taken brings something down. */
  int gifts = saved.gifts & ~had_gifts;
  had_gifts = saved.gifts;
  for (int i = 0; i < fall_count; i++){
    struct Fall* f = &falls[i];
    int near = game_near(f->x << 8, f->y << 8, 200);
    if (near && (gifts & 4)) f->time = 0;
    fall_tick(f);
  }
  for (int i = 0; i < glow_count; i++) if (glows[i].bright < 256 && play.time % 6 == 0) glows[i].bright++;
  for (int i = 0; i < FIRES; i++) if (fire_life[i] > 0) fire_life[i]--;
  for (int i = 0; i < CLOUDS; i++) cloud_tick(&clouds[i]);
  webs_tick();
  if (webbed && (wick.did & DID_DASH)) webbed = 0;
  hall_tick();
}

/* Fruit, fungus lamps, the silk on Wick, and what the hall of the Mother adds. (The plugs of earth no longer shine
 * orange: that was the colour of a crust for carbon.) */
static void draw(void){
  for (int i = 0; i < tree_count; i++) tree_draw(&trees[i]);
  for (int i = 0; i < glow_count; i++) glow_draw(&glows[i]);
  if (webbed > 0){
    /* Threads of silk around him. */
    skin_open();
    for (int k = 0; k < 4; k++){
      int a = k * 260 + (webbed & 63);
      skin_limb(wick.x + (num_cos(a) >> 4), wick.y + (num_sin(a) >> 5), 90, wick.x - (num_cos(a) >> 4), wick.y - (num_sin(a) >> 5), 90, C_SILK + 2);
    }
    skin_close(0);
  }
  hall_draw();
}

/* Tell beast.c the kinds that live here, before any world is built. */
static void init(void){
  root_beasts();
  root_mother();
}

/* Fill in the hooks by which the game reaches this stratum. */
void stratum2(struct Stratum* s){
  s->boss_music = MUSIC_BOSS + 1;
  s->init = init;
  s->dress = dress;
  s->enter = enter;
  s->steer = steer;
  s->tick = tick;
  s->draw = draw;
  s->thing = thing;
  s->rest = rest;
  s->knock = knock;
  s->riddle = riddle;
}
