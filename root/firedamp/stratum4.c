/* The Rime Vaults: the cold that gets into Wick wherever nothing burns, the frost
 * it draws on the picture, and ice that does not put up with a warm body: thin
 * floors of it give way, and its walls and ceilings offer no hold. The bells,
 * the creatures and Tam are in stratum4_ice.c, stratum4_beasts.c and
 * stratum4_tam.c. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "thing.h"
#include "sound.h"
#include "strata.h"
#include "deep.h"
#include "draught.h"
#include "teach.h"
#include "stratum4.h"

/* ---- The cold ---- */

/* Where a wall is built behind Wick it is out of the draught; in the caves the
 * cold comes slowly, in the open, where the glacier shows, twice as fast. It
 * counts up to COLD_MOST. Frost shows from the beginning, but the flame only
 * dwindles from COLD_BITES on, so that there is time to see it coming. None of
 * it begins before Wick has been in a room: the pipe he arrives at stands in the
 * open, and whoever listens there has not yet been shown a brazier. */
#define COLD_MOST 1400
#define COLD_BITES 560
#define THAWS 9                      /* it goes back by so much a tick beside a fire, */
#define SHELTERS 3                   /* and by so much in a room */
#define DRAIN_CAVE 6                 /* ticks for a sixteenth of a point: a point in a second and a half */
#define DRAIN_OPEN 4
#define DRAIN_GUST 3                 /* in cold that is blown at Wick */
#define FROST_CREEPS 40              /* the frost on the picture keeps up with the cold by so much a tick */
#define FIRE_NEAR 72                 /* cells around Wick in which a fire warms */
#define FIRE_LOOKS 16                /* cells looked at for it in a tick */
#define GLOW_MOST 200                /* how long warmth lingers, ticks */
#define LAMP_WARMS 70                /* cells around a lamp that burns */
#define HEARTH_WARMS 100

static int cold;
static int sheltered;                /* Wick has been out of the draught since he came down: until then the cold waits */
static int glow;                     /* above 8: something burns near by */
static int draught;                  /* 0 in a room, 1 in a cave, 2 in the open */
static int gust;                     /* cold that comes at Wick in this tick, whatever burns near by */
static int blown;                    /* something makes the place at least so draughty in this tick */
static int sides = 3;                /* see rime_frost_from */
static int grown[2];                 /* how far the frost has come on the left and on the right of the picture, as `cold` counts */
static int warm_x[4];                /* the three lamps and the hearth, cells; x 0 if the map has none */
static int warm_y[4];

void rime_warms(void){
  glow = num_max(glow, 60);
}

void rime_chill(int more){
  gust += more;
}

void rime_draught(int much){
  blown = num_max(blown, much);
}

void rime_frost_from(int from){
  sides = from;
}

int rime_cold(void){
  return cold * 256 / COLD_MOST;
}

/* A cloud for every PUFF_EACH cells of r, two at least and PUFF_MOST at most. They
 * begin close together around the place, as one mass, and go apart from there:
 * each out at an angle of its own, of a size and for a time of its own, and the
 * ring is turned by where it is. So no two puffs are alike and none looks laid out. */
#define PUFF_EACH 5
#define PUFF_MOST 6
void rime_puff(int x, int y, int r){
  int n = num_clamp(r / PUFF_EACH, 2, PUFF_MOST);
  int turned = (x >> 9) + (y >> 7);
  for (int i = 0; i < n; i++){
    int a = i * TURN / n + turned + i * 37;
    int far = r * (20 + i * 53 % 50);
    spark_cloud(x + (num_cos(a) * far >> 12), y + (num_sin(a) * far >> 12), num_cos(a) * r >> 9, (num_sin(a) * r >> 10) - 110 - i * 47 % 90,
                r * (90 + i * 61 % 90), 34 + r + i * 29 % 30, SKIN_STEAM);
  }
}

int rime_by_fire(void){
  return play.warm || glow > 8;
}

/* A few cells somewhere around Wick: is anything on fire there? What burns in
 * earnest counts at once; loose flames, of which every spit leaves some, only
 * where they are many. Over what burns in earnest the heat rises: flames stand
 * above it, ice melts, and what can burn catches fire. */
#define HEAT_RISES 24                /* cells above a fire that its heat reaches */
static void look_for_fire(void){
  int cx = wick.x >> 8;
  int cy = wick.y >> 8;
  if (glow > 0) glow--;
  for (int i = 0; i < FIRE_LOOKS; i++){
    int x = cx + num_spread(FIRE_NEAR);
    int y = cy + num_spread(FIRE_NEAR);
    int c = world_at(x, y);
    int mat = CELL_MAT(c);
    if (mat == BURNING || mat == COKE){
      glow += 12;
      scene_edit(EDIT_FIRE, x + num_spread(7), y - 5 - num_random(HEAT_RISES), 4, COL_HUE(CELL_COL(c)), 150);
    } else if (mat == LAVA || mat == HOTMETAL) glow += 12;
    else if (mat == FLAME) glow += 2;
  }
  int lit = saved.lamps[play.stratum];
  for (int i = 0; i < 4; i++){
    if (!warm_x[i] || !(i < 3 ? lit >> i & 1 : lit & LIT_HEARTH)) continue;
    int reach = i < 3 ? LAMP_WARMS : HEARTH_WARMS;
    if (num_abs(cx - warm_x[i]) < reach && num_abs(cy - warm_y[i]) < reach) glow += 12;
  }
  glow = num_min(glow, GLOW_MOST);
}

/* A tick of the cold: how draughty the place is, whether anything warms Wick
 * there, and what that does to the count and to his flame. */
static void feel_cold(void){
  int back = land->plan[(wick.y >> 12) * MAP_W + (wick.x >> 12)] >> 8;
  /* A floor of the deep shaft that only has the vaults' look has none of their
   * braziers to light against the cold: there it comes from nothing but what
   * blows it at Wick. Tam's own hall down there is the real one. */
  int lent = deep_floor && !deep_boss;
  draught = num_max(lent ? 0 : back == ' ' ? 2 : back == '.' ? 1 : 0, blown);
  blown = 0;
  if (!draught) sheltered = 1;
  look_for_fire();
  /* No fire helps against a gust. */
  int warm = (play.warm || glow > 8) && !gust;
  if (warm) cold = num_max(cold - THAWS, 0);
  else if (!draught && !gust) cold = num_max(cold - SHELTERS, 0);
  else if (sheltered && !play.died && !play.held) cold = num_min(cold + draught + gust, COLD_MOST);
  int every = gust ? DRAIN_GUST : draught == 2 ? DRAIN_OPEN : DRAIN_CAVE;
  if (cold > COLD_BITES && (draught || gust) && !warm && !play.ember && !play.died && !play.held && play.time % every == 0) flame_drain(1);
  gust = 0;
  /* On a side from which no cold comes the frost draws back. */
  for (int i = 0; i < 2; i++) grown[i] = num_toward(grown[i], sides >> i & 1 ? cold : 0, FROST_CREEPS);
  sides = 3;
}

/* ---- Frost on the picture ---- */

/* Ferns of ice that grow in from the corners and edges of the picture as the
 * cold gets into Wick, and draw back when it is warm: points on the screen, each
 * with how cold it has to be for it to show, in the order in which they appear.
 * They are worked out once. */
#define FROST 704
#define FROST_GROWS 7                /* cold it takes for a frond to grow by a cell */
#define FERN_LONG 72                 /* cells of the longest stems, in the lower corners */
#define BARB_EVERY 4                 /* cells of stem between two barbs */
static short* frost_x;               /* FROST of each, in one block that init reserves; NULL if there */
static short* frost_y;               /* was no room for it: then no frost shows */
static short* frost_at;
static int frost_count;
static unsigned frost_seed;

/* A number below n from the frost's own generator: the ferns are the same in
 * every game and take nothing from the game's dice. */
static int frost_roll(int n){
  frost_seed = frost_seed * 1664525u + 1013904223u;
  return (int)((frost_seed >> 12) % (unsigned)n);
}

/* Add a point, kept in order of `at`. */
static void frost_point(int x, int y, int at){
  if (!frost_x || frost_count >= FROST || x < 1 || y < 1 || x >= SCREEN_W - 1 || y >= SCREEN_H - 1 || at >= COLD_MOST) return;
  int i = frost_count++;
  while (i > 0 && frost_at[i - 1] > at){
    frost_x[i] = frost_x[i - 1];
    frost_y[i] = frost_y[i - 1];
    frost_at[i] = frost_at[i - 1];
    i--;
  }
  frost_x[i] = x;
  frost_y[i] = y;
  frost_at[i] = at;
}

/* A frond from a place (1/256 cells of the screen) in a direction, so many cells
 * long and bending by `bend` a cell; it shows from `at` on. It bears barbs on
 * both sides in turn, a seventh of a turn off its own direction, up to `barb`
 * cells long near its root and shorter towards its tip; of a barb only every
 * other cell is ice, which makes it glitter. `flip` mirrors bend and sides, so
 * that both sides of the picture get the same ferns. */
static void frond(int x, int y, int angle, int cells, int at, int bend, int flip, int barb){
  for (int i = 0; i < cells; i++){
    x += num_cos(angle) >> 4;
    y += num_sin(angle) >> 4;
    angle += flip * bend;
    frost_point(x >> 8, y >> 8, at + i * FROST_GROWS);
    if (i % BARB_EVERY != BARB_EVERY / 2) continue;
    int n = barb * (cells - i) / cells + 2;
    int out = angle + (i / BARB_EVERY & 1 ? 1 : -1) * flip * (TURN / 7);
    int bx = x;
    int by = y;
    for (int k = 0; k < n; k++){
      bx += num_cos(out) >> 4;
      by += num_sin(out) >> 4;
      if ((k & 1) == 0 || k == n - 1) frost_point(bx >> 8, by >> 8, at + (i + 1 + k) * FROST_GROWS);
    }
  }
}

/* Work out all the points: the ferns of both lower corners first, then small
 * ones from the upper corners, and single crystals along the edges last. */
static void grow_frost(void){
  frost_count = 0;
  frost_seed = 4;
  for (int side = 0; side < 2; side++){
    int flip = side ? -1 : 1;
    int x = (side ? SCREEN_W - 2 : 1) << 8;
    int low = (SCREEN_H - 2) << 8;
    /* Two large ferns out of each lower corner, */
    frond(x, low, side ? TURN / 2 + 190 : -190, FERN_LONG, 0, 1, flip, 12);
    frond(x, low, side ? TURN / 2 + 70 : -70, FERN_LONG * 3 / 4, 120, -1, flip, 9);
    /* and a small one from each upper corner, where the lantern and the lamps are. */
    frond(x, 256, side ? TURN / 2 - 150 : 150, 28, 330, -2, flip, 6);
  }
  /* Crystals along the edges come later. */
  for (int k = 0; k < 4; k++){
    int low = k >= 2;
    int x = k == 0 ? 1 : k == 1 ? SCREEN_W - 2 : 90 + frost_roll(SCREEN_W - 180);
    int y = low ? SCREEN_H - 2 : 70 + frost_roll(SCREEN_H - 150);
    int in = k == 0 ? 0 : k == 1 ? TURN / 2 : TURN * 3 / 4;
    frond(x << 8, y << 8, in + frost_roll(160) - 80, 14 + frost_roll(8), 420 + frost_roll(500), frost_roll(5) - 2, 1, 5);
  }
}

/* Every point whose time has come, at its place on the screen wherever the
 * picture is in the world. */
static void draw_frost(void){
  unsigned tone = skin_mix(150, 196, 255, 1);
  unsigned young = shade_dimmed(tone, 30);
  int x0 = scene->view.x << 8;
  int y0 = scene->view.y << 8;
  int most = num_max(grown[0], grown[1]);
  for (int i = 0; i < frost_count && frost_at[i] < most; i++){
    int old = grown[frost_x[i] >= SCREEN_W / 2] - frost_at[i];
    if (old <= 0) continue;
    /* The newest cells of every frond are faint, and now and then one glints. */
    int size = old > 200 && ((i * 7 + (play.time >> 3)) & 63) == 0 ? 2 : 1;
    scene_speck(x0 + (frost_x[i] << 8), y0 + (frost_y[i] << 8), size + SPARK_ADD, old < 50 ? young : tone);
  }
}

/* ---- Breath, and snow in the air ---- */

#define BREATH_EVERY 130             /* ticks, when it is not very cold yet */

/* Wick's breath shows wherever there is a draught, twice as often once the cold
 * bites; not under water. */
static void breathe(void){
  if (!draught || play.died || wick.wet > 4) return;
  int every = cold > COLD_BITES ? BREATH_EVERY / 2 : BREATH_EVERY;
  int beat = play.time % every;
  if (beat < 9 && beat % 3 == 0){
    int x;
    int y;
    hero_mouth(&wick, &x, &y);
    spark_add(SPARK_DUST, x, y, wick.facing * (130 - beat * 10) + wick.vx / 2 + num_spread(30), -50 - num_random(40), 26 + num_random(14), skin_mix(176, 190, 214, 0), 2);
  }
  /* Where the glacier shows, snow drifts through the light. */
  if (draught == 2 && play.time % 5 == 0){
    int x = scene->view.x + num_random(SCREEN_W);
    int y = scene->view.y + num_random(SCREEN_H);
    if (!world_at(x, y) && !world_wall[(y << WORLD_SHIFT) + x])
      spark_add(SPARK_FLAKE, x << 8, y << 8, -40 - num_random(60), 30 + num_random(40), 150 + num_random(90), skin_mix(190, 210, 240, 0), 1);
  }
}

/* ---- Thin ice ---- */

/* A sheet of ice with nothing firm behind it does not bear a salamander for
 * long: where Wick holds on to it the ice turns white, and a moment later that
 * place melts through. Who keeps running gets across; behind it the sheet opens.
 * Pale fire is cold, and whoever burns it can stand on thin ice as long as it
 * likes. */
#define THIN 7                       /* cells of ice that still count as a sheet */
#define CRACKS 12
#define CRACK_TICKS 26               /* from the first crack until it gives way */
#define CRACK_APART 5                /* cells between two of them */
struct Crack {
  int x;                             /* cells */
  int y;
  int left;                          /* ticks; 0: a free place */
};
static struct Crack cracks[CRACKS];

/* Begins a crack in a cell if that is ice, with nothing firm THIN cells behind
 * it against a direction (length 256), and no crack is near it yet. */
static void crack(int x, int y, int nx, int ny){
  if (CELL_MAT(world_at(x, y)) != ICE) return;
  if (IS_FIRM(CELL_MAT(world_at(x - (nx * THIN >> 8), y - (ny * THIN >> 8))))) return;
  struct Crack* free = NULL;
  for (int i = 0; i < CRACKS; i++){
    struct Crack* c = &cracks[i];
    if (!c->left) free = c;
    else if (num_abs(c->x - x) < CRACK_APART && num_abs(c->y - y) < CRACK_APART) return;
  }
  if (!free) return;
  free->x = x;
  free->y = y;
  free->left = CRACK_TICKS;
  scene_edit(EDIT_TURN, x, y, 3, ICE, ICE);
  sound_play(SFX_ICE, 70, 420 + num_random(80));
  spark_add(SPARK_GLINT, wick.x - wick.nx * 4, wick.y - wick.ny * 4, num_spread(200), num_spread(200), 14, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
}

/* A tick of thin ice: cracks whose time is up turn to water, and where a warm
 * Wick holds on to a sheet a new one begins: under its belly, and to both sides
 * of it. The hole that one crack leaves is narrower than Wick is long, and
 * whoever stands still sinks into it and hangs there by the rims: those are as
 * thin, and go the same way. */
#define RIM 8                        /* cells from its chest to where its feet find the rim of a hole */
static void melt_ice(void){
  for (int i = 0; i < CRACKS; i++){
    struct Crack* c = &cracks[i];
    if (!c->left || --c->left) continue;
    scene_edit(EDIT_TURN, c->x, c->y, 5, ICE, WATER);
    sound_play(SFX_ICE, 150, 300 + num_random(60));
    spark_burst(SPARK_SPARK, c->x << 8, c->y << 8, 8, 600, 0, -100, 24, skin_mix(170, 210, 240, 0), 1);
  }
  if (wick.mode != HERO_HOLDS || play.died || play.time % 3 || saved.hue == HUE_CRYOLITE) return;
  crack(wick.x - wick.nx * 6 >> 8, wick.y - wick.ny * 6 >> 8, wick.nx, wick.ny);
  for (int side = -1; side <= 1; side += 2){
    int far = grip_ray(wick.x, wick.y, -wick.ny * side, wick.nx * side, RIM);
    if (far >= 0) crack(wick.x - wick.ny * side * (far + 256 >> 8) >> 8, wick.y + wick.nx * side * (far + 256 >> 8) >> 8, wick.nx, wick.ny);
  }
}

/* ---- Ice that shows what it is ---- */

/* Lit by a warm flame, ice is as dark as rock, and it matters which is which:
 * rock holds a salamander and ice does not. So the face of ice bears rime: pale
 * points along it that glint, most of them where Wick is. They are found a few
 * at a time: in every tick rays go out from places around him, each in a
 * direction of its own, and one straight down from somewhere in the picture for
 * ice that is far off. Where a ray ends on ice, that cell takes the place of the
 * oldest point. Where they go is chosen by a generator of their own: what is
 * only looked at does not move the game's dice. */
#define RIME 192                     /* points that are kept */
#define RIME_RAYS 3                  /* in a tick, */
#define RIME_ROUND 44                /* cells around Wick in which they begin, */
#define RIME_FAR 80                  /* and how far they go */
#define RIME_NEAR 90                 /* cells from Wick within which the points are bright */
static short* rime_x;                /* RIME of each, cells, behind the frost's block; NULL if there was no room */
static short* rime_y;
static int rime_next;                /* which point is replaced next */
static unsigned rime_dice = 1;

/* A number below n. */
static int rime_roll(int n){
  rime_dice = rime_dice * 1103515245 + 12345;
  return (rime_dice >> 16) % n;
}

/* A ray from a place (1/256 cells) in a direction of length 256: where it ends
 * is kept, if that is ice, or a cell or two inside it, so that the points make a
 * band and not a line. */
static void rime_ray(int x, int y, int dx, int dy){
  int far = grip_ray(x, y, dx, dy, RIME_FAR) >> 8;
  if (far <= 0) return;
  far += rime_roll(3);
  x = x + dx * far >> 8;
  y = y + dy * far >> 8;
  if (CELL_MAT(world_at(x, y)) != ICE) return;
  rime_x[rime_next] = x;
  rime_y[rime_next] = y;
  rime_next = (rime_next + 1) % RIME;
}

/* A tick of looking for ice. */
static void find_rime(void){
  if (!rime_x) return;
  for (int i = 0; i < RIME_RAYS; i++){
    int angle = rime_roll(TURN);
    rime_ray(wick.x + (rime_roll(RIME_ROUND * 2) - RIME_ROUND << 8), wick.y + (rime_roll(RIME_ROUND * 2) - RIME_ROUND << 8), num_cos(angle) >> 4, num_sin(angle) >> 4);
  }
  rime_ray(scene->view.x + rime_roll(SCREEN_W) << 8, scene->view.y + rime_roll(SCREEN_H) << 8, 0, 256);
}

/* The points that are still ice: bright near Wick, faint further off, and now and then one of them glints. */
static void draw_rime(void){
  unsigned tone = skin_mix(190, 226, 255, 1);
  unsigned faint = shade_dimmed(tone, 45);
  if (!rime_x) return;
  for (int i = 0; i < RIME; i++){
    int x = rime_x[i];
    int y = rime_y[i];
    if (CELL_MAT(world_at(x, y)) != ICE) continue;
    int near = num_abs(x - (wick.x >> 8)) < RIME_NEAR && num_abs(y - (wick.y >> 8)) < RIME_NEAR;
    int size = ((i * 11 + (play.time >> 2)) & 31) == 0 ? 2 : 1;
    scene_speck((x << 8) + 128, (y << 8) + 128, size + SPARK_ADD, near && i & 3 ? tone : faint);
  }
}

/* ---- No hold on ice ---- */

/* Ice melts under a salamander's feet. On the ground that does not matter, but
 * on a wall or under a ceiling of ice there is nothing left to hold on to: Wick
 * cannot climb them, and slides down what it leaps at. Pale fire is cold: who
 * burns it holds on to ice like to anything else. */
#define SLIP_HISS 16                 /* ticks between two hisses while it slides */
#define SLIP_ANEW 10                 /* ticks without sliding after which the next slide is another one: it has stood between them */
#define SLIP_COUNTS 8                /* ticks a slide has to last to be a try: brushing a wall of ice in passing is none */
#define SLIP_PLACE 150               /* cells from the first try within which the next ones are at the same wall */
#define SLIP_SIGN 2                  /* tries at one wall from which on the pale salt's crystal hangs there, for whoever has it */
#define SLIP_TRIES 3                 /* and after which words come, for whoever has not */
static int slid;                     /* when it last hissed, play.time, */
static int slipped;                  /* and when it last slid */
static int slip_long;                /* for how many ticks this slide has lasted */
static int slip_x;                   /* where the tries at this wall began, cells */
static int slip_y;
static int slip_tries;
static int told_slip;                /* it has been said why there is no hold */

/* Is what lies from a place (1/256 cells) in a direction (length 256) ice: 1,
 * something else: 0, or nothing that is near enough to be held on to: -1? A
 * crust of anything else on it, up to SLIP_CRUST cells thick, is no better: a
 * little snow, or a chip of stone frozen into its face. What decides is the cell
 * that the feeling ray stops at, and after it those behind: where a warm body
 * has been at a wall for a while its ice is a skin one cell thick with meltwater
 * and steam behind it, and that is ice. */
#define SLIP_CRUST 3
static int icy_that_way(int x, int y, int dx, int dy){
  int far = grip_ray(x, y, dx, dy, GRIP_REACH + 2);
  if (far < 0) return -1;
  for (int k = 0; k <= SLIP_CRUST; k++){
    int at = far + (k << 8);
    if (CELL_MAT(world_at(x + (dx * at >> 8) >> 8, y + (dy * at >> 8) >> 8)) == ICE) return 1;
  }
  return 0;
}

/* Is the surface that a back pointing along (nx, ny) lies against ice? Where a
 * wall ends above the open, as at the mouth of a shaft, a warm body eats the
 * corner hollow, and straight ahead there is a gap with ice above it and lone
 * chips of it all around: they are no better to hold on to than a whole wall.
 * So there it feels to both sides of the gap too, half as far as ahead. */
static int icy(int x, int y, int nx, int ny){
  int ahead = icy_that_way(x, y, -nx, -ny);
  if (ahead >= 0 || ny <= 0) return ahead > 0;
  int one = icy_that_way(x, y, -nx - (ny >> 1), -ny + (nx >> 1));
  int other = icy_that_way(x, y, -nx + (ny >> 1), -ny - (nx >> 1));
  return one && other && (one > 0 || other > 0);
}

/* Ice gives nothing to climb by, but the upper edge of a wall is another
 * matter: Wick gets a foot on top of it, of whatever it is. So a wall of ice
 * throws it off only where the wall goes on above it for more than its own
 * length. Without this it would run up a ledge of rock, come to a rim of ice a
 * hand high, and stay there with its nose at the edge.
 * Is the wall that lies from a place (1/256 cells) against the direction nx
 * such a one: firm behind its face at that height, with its upper edge at most
 * EDGE_REACH cells higher, and open over that edge and behind it? What is
 * thinner than EDGE_IN cells, an icicle, is no wall to get on top of, and a
 * ceiling has no upper edge. Nor is the rim of a hole in thin ice a wall: there
 * is nothing under it to set a foot against, and whoever has melted through a
 * sheet has to fall through it. So the wall has to go on for EDGE_FOOT cells
 * below the place as well. A hollow there does not count against it, if the
 * wall begins again within EDGE_HOLLOW cells further down: at the rim of a low
 * step Wick's own warmth melts one out of the ice under the edge, and a step
 * with the floor right under it is no sheet over nothing. */
#define EDGE_REACH 20                /* cells: about as long as Wick is */
#define EDGE_IN 2                    /* cells behind the wall's face where its top is looked for */
#define EDGE_ROOM 6                  /* cells of air that there must be over the edge, slanting back from it */
#define EDGE_FOOT 8                  /* cells below the chest where its hind feet are: more than a sheet is thick (THIN) */
#define EDGE_HOLLOW 12               /* cells below that in which they find the wall again: what a crack melts away is 10 across */
#define WALL_FROM 180                /* of 256: how far a surface must face sideways to be a wall */
static int below_edge(int x, int y, int nx){
  if (num_abs(nx) < WALL_FROM) return 0;
  int side = nx < 0 ? 1 : -1;        /* towards the wall */
  int far = grip_ray(x, y, side * 256, 0, GRIP_REACH + 2);
  if (far < 0) return 0;
  int col = (x >> 8) + side * ((far >> 8) + EDGE_IN);
  int row = y >> 8;
  if (!IS_FIRM(CELL_MAT(world_at(col, row)))) return 0;
  int foot = 0;
  for (int k = EDGE_FOOT; k <= EDGE_FOOT + EDGE_HOLLOW && !foot; k++) foot = IS_FIRM(CELL_MAT(world_at(col, row + k)));
  if (!foot) return 0;
  for (int k = 1; k <= EDGE_REACH; k++){
    if (IS_FIRM(CELL_MAT(world_at(col, row - k)))) continue;
    for (int i = 0; i < EDGE_ROOM; i += 2) if (IS_FIRM(CELL_MAT(world_at(col + side * i, row - k - i)))) return 0;
    return 1;
  }
  return 0;
}

/* The hook of hero.h. It only looks, since heroes that are tried out ask it
 * too. */
static int no_hold(int x, int y, int nx, int ny){
  return saved.hue != HUE_CRYOLITE && icy(x, y, nx, ny) && !below_edge(x, y, nx);
}

/* What is heard and seen when Wick slips on ice: a hiss, and the steam of what
 * has melted under its feet. That is all, as long as it is not plain that he
 * does not get on: nobody is told what a wall of ice is who has slid down one
 * once. Whoever comes back to the same wall and has the pale salt with him sees
 * its crystal hang there, as over everything that wants another fire
 * (game_wants); whoever has not is told why it gives no hold, at his third try
 * and once in a visit. */
static void slide(void){
  if (play.died || !(wick.did & DID_SLIP)) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  if (play.time - slipped >= SLIP_ANEW) slip_long = 0;
  slipped = play.time;
  if (++slip_long == SLIP_COUNTS){
    if (!slip_tries || num_abs(x - slip_x) > SLIP_PLACE || num_abs(y - slip_y) > SLIP_PLACE){
      slip_tries = 0;
      slip_x = x;
      slip_y = y;
    }
    slip_tries++;
    if (saved.salts >> HUE_CRYOLITE & 1){
      if (slip_tries >= SLIP_SIGN) game_wants(HUE_CRYOLITE);
    } else if (slip_tries >= SLIP_TRIES && !told_slip) told_slip = game_hint("Ice melts under warm feet. A wall of it gives no hold.");
  }
  if (play.time - slid < SLIP_HISS) return;
  slid = play.time;
  sound_play(SFX_PUFF, 60, 380 + num_random(60));
  for (int i = 0; i < 3; i++)
    spark_add(SPARK_DUST, wick.x - wick.nx * 3 + num_spread(900), wick.y + num_spread(900), num_spread(120), -60 - num_random(90), 22 + num_random(10), skin_mix(190, 206, 226, 0), 2);
}

/* ---- What shakes ---- */

#define PERCH 30                     /* cells above a floor from which standing counts as being up on something */

int rime_shaken(int x, int floor){
  int fell = flame_shaken();
  if (!fell && !play.brace && !play.held && !play.died && wick.mode == HERO_HOLDS && floor - wick.y > PERCH << 8){
    hero_throw(&wick, wick.x < x ? -160 : 160, 120, 22);
    fell = 1;
  }
  if (!fell) return 0;
  sound_play(SFX_LAND, 200, 256);
  /* The key that holds on hangs over whoever has been thrown off, until he has used it once. */
  teach_keys(KEYS_HOLD, HOLD_SHOWN);
  return 1;
}

/* ---- Water under pale fire ---- */

/* Water stands still under pale fire: where Wick comes down on it or runs out
 * on it, it freezes under its feet, and the ice stays. A salamander that is in
 * the water already would only wall itself in, so nothing freezes then until it
 * is out again. */
#define FLOE 9                       /* cells around the place that freeze */
#define FLOE_DEEP 3                  /* cells under the surface where that place is */
#define FLOE_AHEAD 12                /* cells below Wick in which water is looked for; more when it falls */
#define FLOE_CREAKS 14               /* ticks between two sounds of it */
static int creaked;                  /* when the ice last made a sound, play.time */

/* Freeze the water that lies under a column of cells, if any does within
 * `far` cells below a place. Returns 1 if it did. */
static int freeze_below(int x, int y, int far){
  for (int k = 1; k <= far; k++){
    int mat = CELL_MAT(world_at(x, y + k));
    if (mat == AIR) continue;
    if (mat != WATER) return 0;
    scene_edit(EDIT_TURN, x, y + k + FLOE_DEEP, FLOE, WATER, ICE);
    return 1;
  }
  return 0;
}

/* A tick of that: the water under Wick and just ahead of it freezes, with a
 * glint and a creak now and then. Nothing is said about it: whoever runs out on
 * water with pale fire sees what it does. */
static void stand_on_water(void){
  if (saved.hue != HUE_CRYOLITE || play.died || play.ember || wick.wet > 4) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int far = FLOE_AHEAD + (wick.vy > 0 ? wick.vy >> 8 : 0);
  /* Under it, and under where it will be in two ticks. */
  int froze = freeze_below(x, y, far);
  froze |= freeze_below(x + num_clamp(wick.vx >> 7, -8, 8), y, far);
  if (!froze) return;
  if (play.time % 3 == 0) spark_add(SPARK_GLINT, wick.x + num_spread(2600), wick.y + (6 << 8), num_spread(120), -40, 16, fire_tone(HUE_CRYOLITE, 5), 1 + SPARK_ADD);
  if (play.time - creaked < FLOE_CREAKS) return;
  creaked = play.time;
  sound_play(SFX_FREEZE, 90, 300 + num_random(80));
}

/* ---- */

/* What the map's "hint" things from number 20 on say, in the order in which
 * tools/map4.py numbers them. The game writes one only for somebody who has
 * been about its place for more than a minute without getting on (thing.c), so
 * these are the last resort and say how it is done. A hint that is NULL waits:
 * open_hints keeps each of them so while it would not be true or of no use,
 * which is before Wick has what it speaks of and after he has done it. */
#define HINT_FROST 0                 /* the loading yard, where the cold first bites */
#define HINT_BRAZIER 1               /* the weigh house, with the first brazier */
#define HINT_ROPE 2                  /* the ringers' room */
#define HINT_LIFT 3                  /* the foot of the ice lift */
#define HINT_BELLS 4                 /* the belfry */
#define HINT_VAULT 5                 /* the vault where the lance lies */
#define HINT_NOOK 6                  /* the nook over pale fire */
#define HINT_LAKE 7                  /* the shore of the lake */
#define HINTS 8
static char* hints[HINTS];

/* What the map tells of that has been done: its signals, and the number of
 * the lamp beyond the lake (tools/map4.py). */
#define DONE_BELLS 2                 /* the belfry's top door is open */
#define DONE_ROPE 4                  /* the ringers' bell has rung, and so the door to the belfry is open */
#define DONE_VAULT 7                 /* the lance has burnt a way out of the vault, */
#define DONE_NOOK 9                  /* and one down to pale fire */
#define LAMP_LAKE 2

/* The belfry's riddle stays one for whoever works on it: every stroke is
 * answered by the lights at the top door, and that is all. Three wrong strokes
 * are the most that somebody needs who learns from each of them. Its hint is
 * only there for whoever has struck more in this visit; and then the game
 * still waits as it does with every hint. */
#define BELLS_WRONG 4
static char* bells_hint = "Lights by the top door, left to right: the larger the light, the larger its bell.";
static int bells_wrong;              /* wrong strokes in this visit */

void rime_bells_wrong(void){
  bells_wrong++;
}

/* Which of the hints may be written in this tick. */
static void open_hints(void){
  int lance = saved.forms >> FORM_LANCE & 1;
  int pale = saved.salts >> HUE_CRYOLITE & 1;
  int burns = 0;
  for (int i = 0; i < rime_braziers(); i++) burns |= rime_brazier_lit(i);
  hints[HINT_FROST] = rime_cold() >= RIME_BITES ? "Frost on the glass: the cold is getting in. Anything that burns drives it out." : NULL;
  hints[HINT_BRAZIER] = burns ? NULL : "A brazier. Fire wakes it for good; beside one a flame grows again.";
  hints[HINT_ROPE] = thing_signal(DONE_ROPE) ? NULL : "The bell rope ends in ice. A brazier stands right under it.";
  /* Whoever has no second leap does not get up there, whatever he is told. And
   * whoever has it and stays below has let go of the key too soon: leaps that
   * are only tapped never get up, held ones do with almost any timing (the
   * note on the lift in tools/map4.py has the numbers). That the bell up there
   * has rung is no sign that he has been there: a spit that bounces lights the
   * brazier under its rope from below. */
  hints[HINT_LIFT] = HAS_GIFT(GIFT_PUFF) && !thing_signal(DONE_BELLS)
    ? "Ten blocks of smooth ice. Hold the leap against the wall, leap again at its top, then dash straight up." : NULL;
  hints[HINT_BELLS] = bells_wrong >= BELLS_WRONG && !thing_signal(DONE_BELLS) ? bells_hint : NULL;
  hints[HINT_VAULT] = lance && !thing_signal(DONE_VAULT) ? "Ice on every side, too thick to melt. A lance of fire goes through." : NULL;
  hints[HINT_NOOK] = lance && !thing_signal(DONE_NOOK) ? "Something glows in the ice below. A lance points down, too." : NULL;
  hints[HINT_LAKE] = pale && !(saved.lamps[play.stratum] >> LAMP_LAKE & 1)
    ? "Pale fire makes water stand. It freezes under whoever runs out on it." : NULL;
}

/* The belfry's top door in the map's order of goals; tools/map4.py checks the number. */
#define GOAL_BELLS "goal-3"
static char* bells_told;             /* what whoever is among the belfry's bells is told: set when the map is entered */

/* Whoever is among the belfry's bells has something to work out there, and the
 * sparks do not lead him away from it. What Marl says about it to whoever asks
 * on the map is the map's own sentence about that goal: there is a recording of
 * that one, and Marl says nothing for a text that has none. */
void rime_at_bells(void){
  draught_stays(bells_told);
}

/* The stratum's colours for what is drawn from balls (stratum4.h), and the
 * painted parts of its three other files. */
static void dress(void){
  skin_tone[C_BRONZE] = skin_mix(70, 46, 28, 0);
  skin_tone[C_BRONZE + 1] = skin_mix(138, 92, 44, 0);
  skin_tone[C_BRONZE + 2] = skin_mix(206, 150, 70, 0);
  skin_tone[C_BRONZE + 3] = skin_mix(244, 206, 120, 0);
  skin_tone[C_RIME] = skin_mix(70, 104, 150, 0);
  skin_tone[C_RIME + 1] = skin_mix(140, 180, 220, 0);
  skin_tone[C_RIME + 2] = skin_mix(226, 240, 255, 0);
  skin_tone[C_BOWL] = skin_mix(34, 36, 44, 0);
  skin_tone[C_BOWL + 1] = skin_mix(74, 78, 92, 0);
  skin_tone[C_BOWL + 2] = skin_mix(190, 110, 60, 0);
  skin_tone[C_SNOW] = skin_mix(120, 140, 176, 0);
  skin_tone[C_SNOW + 1] = skin_mix(190, 204, 226, 0);
  skin_tone[C_SNOW + 2] = skin_mix(240, 246, 255, 0);
  rime_ice_dress();
  rime_beasts_dress();
  rime_tam_dress();
}

/* Wick has rested, or wakes up where it rested last: the world is as it was
 * left, the cold begins anew. */
static void rest(void){
  cold = 0;
  glow = 0;
  for (int i = 0; i < CRACKS; i++) cracks[i].left = 0;
  rime_ice_rest();
  rime_tam_rest();
}

/* A map of the vaults has been loaded: where its lamps and hearth warm, the
 * frost if it has not been worked out yet, and ice that gives no hold. */
static void enter(void){
  sheltered = 0;
  slip_tries = 0;
  told_slip = 0;
  slid = 0;
  slipped = 0;
  slip_long = 0;
  for (int i = 0; i < 4; i++){
    warm_x[i] = 0;
    if (i < 3 ? thing_find("lamp", i, &warm_x[i], &warm_y[i]) < 0 : thing_find("hearth", -1, &warm_x[i], &warm_y[i]) < 0) warm_x[i] = 0;
  }
  if (!frost_count) grow_frost();
  hero_slips = no_hold;
  /* A map that says nothing about that goal: the hint by the belfry's door. */
  bells_told = land_says(GOAL_BELLS, 0);
  if (!bells_told) bells_told = bells_hint;
  bells_wrong = 0;
  rime_ice_enter();
  rime_tam_enter();
  open_hints();
}

/* A tick of the stratum, in the main process: the cold and what it shows first,
 * then what ice does under Wick, then the three other files. */
static void tick(void){
  feel_cold();
  breathe();
  find_rime();
  melt_ice();
  slide();
  stand_on_water();
  open_hints();
  rime_ice_tick();
  rime_beasts_tick();
  rime_tam_tick();
}

/* What the stratum draws over the world; rime and frost last, so that they lie
 * on top of everything else of it. */
static void draw(void){
  rime_ice_draw();
  rime_tam_draw();
  draw_rime();
  draw_frost();
}

/* Once, when the game starts: memory for frost and rime, and the kinds of the
 * three other files. */
static void init(void){
  /* Kept out of the program's own words, which have to stay within reach of its
   * instructions; reserved here because this runs before the processes part. */
  frost_x = (short*)plat_shared_pages((FROST * 3 + RIME * 2) * sizeof(short));
  if (frost_x){
    frost_y = frost_x + FROST;
    frost_at = frost_y + FROST;
    rime_x = frost_at + FROST;
    rime_y = rime_x + RIME;
  }
  rime_ice_init();
  rime_beasts_init();
  rime_tam_init();
}

/* What the game calls of the Rime Vaults (strata.h). Tam does not die: the
 * stratum has a quiet end. */
void stratum4(struct Stratum* s){
  s->boss_music = MUSIC_BOSS + 2;
  s->quiet_end = 1;
  s->init = init;
  s->dress = dress;
  s->enter = enter;
  s->tick = tick;
  s->draw = draw;
  s->thing = rime_ice_thing;
  s->rest = rest;
  s->hints = hints;
  s->hint_count = HINTS;
  s->shut = rime_shut;
}
