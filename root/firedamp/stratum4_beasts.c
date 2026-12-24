/* The creatures of the Rime Vaults: the rime owl, the snow drift, the ice ram and
 * the frost hounds. All of them are painted (data/4.fig) and move by the moves
 * of tools/parts/poses4.py. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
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
#include "thing.h"
#include "sound.h"
#include "stratum4.h"

static int owl_sleeps;
static int owl_looks;
static int owl_flies;
static int owl_dives;
static int drift_sleeps;
static int drift_rises;
static int drift_throws;
static int drift_sinks;
static int ram_slides;
static int ram_charges;
static int ram_stunned;
static int hound_stands;
static int hound_runs;
static int hound_leaps;
static int hound_bites;
static int hound_howls;

static char* name_owl = "rimeowl";
static char* name_drift = "snowdrift";
static char* name_ram = "iceram";
static char* name_hound = "frosthound";

/* Wick has spat or used its special a moment ago: light sleepers hear that.
 * It counts down from HEARD, a little longer than the core takes between two
 * looks for who sees Wick (SIGHT_EVERY, 8 ticks, in beast.c): a sleeper knows
 * of him only in the tick of such a look, see sleeps_on. */
#define HEARD 10
static int fired;
static int cool_was;
static int form_cool_was;

void rime_beasts_tick(void){
  if (play.cool > cool_was || play.form_cool > form_cool_was) fired = HEARD;
  else if (fired) fired--;
  cool_was = play.cool;
  form_cool_was = play.form_cool;
}

/* One that sleeps has not noticed Wick. To the core, though, whatever sees him
 * within 200 cells is a fight (beast_tick, after `think`), and in a fight the
 * guide sends no sparks, nothing can be looked at and the music is on edge:
 * under three owls asleep nobody would be led to the bells. So a sleeper that
 * stays asleep gives up what the core saw for it. The core looks again every
 * eighth tick, and in that tick the sleeper is asked whether it wakes. */
static void sleeps_on(struct Beast* b){ b->sees = 0; }

/* Has a bell rung since this one last listened, no more than `more` cells
 * beyond where its sound carries? */
static int hears_ring(struct Beast* b, int* heard, int more){
  if (*heard == rime_rang) return 0;
  *heard = rime_rang;
  int dx = (b->x >> 8) - rime_rang_x;
  int dy = (b->y >> 8) - rime_rang_y;
  int reach = rime_rang_reach + more;
  return num_abs(dx) < reach && num_abs(dy) < reach && dx * dx + dy * dy < reach * reach;
}

/* A step along the floor in the direction it faces, upright: 1 if it went, 0 if
 * a wall or a steep slope is in the way (then it stays where it was), -1 if
 * there is no ground under it any more. One that is fast can get into a low
 * step with its middle before it has felt it: beast_crawl puts it back and
 * turns it round. Here that is something in the way like any other, and which
 * way to go then is for the creature to say. */
static int walk(struct Beast* b, int ride, int speed){
  int x = b->x;
  int y = b->y;
  int facing = b->facing;
  if (!beast_crawl(b, ride, speed)) return -1;
  if (b->facing == facing && b->ny <= -180) return 1;
  b->facing = facing;
  b->x = x;
  b->y = y;
  b->nx = 0;
  b->ny = -256;
  return 0;
}

/* Has pale fire frozen it stiff? Then it neither thinks nor moves; beast.c draws
 * it white with rime, as it does every kind. */
static int frozen(struct Beast* b){
  return b->chill >= CHILL_FROZEN;
}

/* The pitch of its own voice around one that its kind has, the same for it
 * every time: two that give tongue in the same tick are heard as two then,
 * and not as one that is twice as loud. Which voice goes by its place among
 * the map's things, so that those of one wave, which stand there one after
 * the other, are far apart. */
static int voiced(struct Beast* b, int pitch){
  int own = (b->thing & 255) * 5 % 8 - 4;
  return pitch + own * pitch / 40;
}

/* ---- Room for each ---- */

/* Two creatures are never in the same place for long. The ram and the drift
 * leave that to the game (KIND_ROOM), which parts those that move. Hounds and
 * owls stand and circle in company, and the game leaves alone who stands
 * still: so a hound takes a small step away from the nearest other creature on
 * the ground that is within APART cells of it and at its height, and an owl is
 * pushed away from the nearest other one in the air. The step is smaller than
 * any of them runs, so that they can still pass each other. */
#define APART 34
#define APART_STEP 170               /* 1/256 cells a tick */
#define APART_AIR 40                 /* cells between two that fly */

/* The nearest other creature within `near` cells that is of the ground (flies
 * 0) or of the air (1), or NULL. A heap of snow that has not risen, the bells
 * and the braziers are nobody. */
static struct Beast* neighbour(struct Beast* b, int near, int flies){
  struct Beast* best = NULL;
  int least = near << 8;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || !o->kind || o->doomed || (o->kind->flags & (KIND_CALM | KIND_BOSS))) continue;
    if (!(o->kind->flags & KIND_FLIES) != !flies || ((o->kind->flags & KIND_HIDDEN) && !o->shown)) continue;
    int dy = num_abs(o->y - b->y);
    int far = num_abs(o->x - b->x) + (flies ? dy : 0);
    if (far >= least || (!flies && dy > near << 8)) continue;
    least = far;
    best = o;
  }
  return best;
}

/* A step aside for one that walks. Returns 1 if it took one. It stays where it
 * is if that would lead off an edge or against a wall. */
static int make_room(struct Beast* b, int ride){
  struct Beast* o = neighbour(b, APART, 0);
  if (!o) return 0;
  int x = b->x;
  int y = b->y;
  int nx = b->nx;
  int ny = b->ny;
  int facing = b->facing;
  /* Of two in exactly one place the one that comes first in the list goes left. */
  b->facing = o->x > b->x || (o->x == b->x && o > b) ? -1 : 1;
  int went = walk(b, ride, APART_STEP);
  b->facing = facing;
  if (went > 0) return 1;
  b->x = x;
  b->y = y;
  b->nx = nx;
  b->ny = ny;
  return 0;
}

/* ---- Rime owl: asleep on a beam until light or noise wakes it ---- */

#define OWL_SLEEPS 0
#define OWL_LOOKS 1                  /* awake on its perch, turning its head */
#define OWL_CIRCLES 2                /* high above Wick, now on this side, now on that */
#define OWL_POISES 3                 /* stands in the air with its wings wide: about to */
#define OWL_DIVES 4
#define OWL_CLIMBS 5
#define OWL_HOMES 6                  /* back to its beam */
#define OWL_RIDE 6400                /* from its shoulders to what its claws hold, as painted */
#define OWL_ROUND 2600               /* how close it comes to walls in flight */
#define OWL_POISE 19                 /* ticks of owl-dives before it folds its wings */
#define OWL_CLAWS 28                 /* its claws are out, as painted */
#define OWL_CLAW 3600                /* they are so far below its shoulders */
#define OWL_LIGHT 62                 /* cells at which Wick's glow wakes it, */
#define OWL_HEARS 170                /* and at which a spit does */
#define OWL_ASIDE 62                 /* cells beside and above Wick where it circles */
#define OWL_ABOVE 78
#define OWL_DIVE 1300
#define OWL_STUN 160                 /* ticks on the ground after a bell */
#define OWL_HARM 11
#define OWL_TIRES 210                /* ticks of circling after which it comes at Wick from the side */
#define OWL_WIDE 13                  /* cells from its middle to the side of its body, as painted, */
#define OWL_TALL 48                  /* from the top of its head to its tail, */
#define OWL_HEAD 28                  /* and from the top of its head to its shoulders */
#define OWL_BEAK 2000                /* how near its head has to come for that, 1/256 cells */

/* a: where in its circling it is; b: its claws have struck in this dive, or, on
 * its way home, the ticks until it asks for the way again; c: the rings it has
 * heard; d, e: where it dives to, or flies to next on its way home; f: ticks
 * without sight of Wick. */

/* It sits where the map put it, on whatever is below that place: found once,
 * and from then on its perch. Bells rung before it came do not count. */
static void owl_begin(struct Beast* b){
  /* Up as far as there is room, then down to what it sits on. */
  int y = b->home_y;
  for (int n = 0; n < 30 && !grip_firm(b->x, y - OWL_ROUND); n++) y -= 256;
  for (int n = 0; n < 90 && !grip_firm(b->x, y + OWL_RIDE); n++) y += 256;
  b->y = y;
  b->home_y = y;
  b->c = rime_rang;
}

/* One that came with a wave of a fight knows that Wick is there: nobody sleeps
 * through a fight behind bars, or waits in it to be found. */
static int hunts(struct Beast* b){ return b->hunts; }

/* ---- The way back to a perch ---- */

/* An owl that has lost Wick wants back to where it slept, and that is on top
 * of something: straight towards it, it ends under its own grating, or over
 * the floor above, and beats its wings there for good. So it looks for the
 * way through what is open: a flood over the map's characters in all four
 * directions from where it is, within a square of WAY_SPAN characters that
 * holds its perch too if that is not too far. The flood feels the matter as it
 * is in this tick (ice goes, a door shuts), and a character with anything firm
 * in it is shut as a whole, so that a grating or a plank, which are thinner
 * than a character, are in the way as they should be. Of the way that is found
 * the owl flies to the farthest place that it can reach in a straight line,
 * and asks again on the way. If no way leads to its perch, the highest place
 * to sit that the flood reached is its perch from then on. */
#define WAY_SPAN 24                  /* characters along a side of the square */
#define WAY_CELLS 576                /* characters in it */
#define WAY_BEGAN 5                  /* in way_from: here the flood began, */
#define WAY_SHUT -1                  /* and here something firm is */
#define WAY_EDGE 2                   /* a character is felt at three places along each side: so many cells from its edge, */
#define WAY_APART 6                  /* and so many from each other */
#define WAY_PACE 10                  /* a straight flight is felt every 1 << WAY_PACE 1/256 cells, */
#define WAY_WIDE 7                   /* and so many cells above, below and beside it have to be free */
#define WAY_EVERY 24                 /* ticks after which a homing owl asks for the way again; */
#define WAY_THERE 2048               /* within so many 1/256 cells of the place it flies to it asks sooner, */
#define WAY_SOONEST 6                /* but not before so many ticks have passed: a flood feels nine cells in up to WAY_CELLS characters */
#define PERCH_DROP 16                /* cells at most from the middle of a character down to where an owl sits in it */
#define PERCH_FROM_FIRE 48           /* cells from a brazier within which no owl sleeps, */
#define PERCH_FROM_OWL 30            /* and from the perch of another owl */

/* For each character of the square: 0 where the flood has not come, WAY_SHUT,
 * WAY_BEGAN, or 1 + the direction (way_step_x, way_step_y) of the step that
 * reached it. */
static signed char way_from[WAY_CELLS];
/* The characters the flood reached, nearest first. way_leg writes the way it
 * follows over them. */
static short way_queue[WAY_CELLS];
static int way_reached;
static int way_left;                 /* the square's first column and row in the map */
static int way_top;
static int way_step_x[4] = {1, 0, -1, 0};
static int way_step_y[4] = {0, 1, 0, -1};

/* The middle of a character of the square, 1/256 cells. */
static int way_x(int at){
  return ((way_left + at % WAY_SPAN) * TILE + TILE / 2) << 8;
}

/* The same, down the map. */
static int way_y(int at){
  return ((way_top + at / WAY_SPAN) * TILE + TILE / 2) << 8;
}

/* The character of the square that a place is in, or -1 if it is outside. */
static int way_at(int x, int y){
  int col = (x >> (8 + TILE_SHIFT)) - way_left;
  int row = (y >> (8 + TILE_SHIFT)) - way_top;
  if (col < 0 || col >= WAY_SPAN || row < 0 || row >= WAY_SPAN) return -1;
  return row * WAY_SPAN + col;
}

/* Nothing firm at nine places of a map character: an owl gets through it. */
static int way_open(int col, int row){
  for (int j = 0; j < 3; j++){
    for (int i = 0; i < 3; i++){
      if (grip_firm((col * TILE + WAY_EDGE + i * WAY_APART) << 8, (row * TILE + WAY_EDGE + j * WAY_APART) << 8)) return 0;
    }
  }
  return 1;
}

/* Whether an owl can fly straight from one place to another: nothing firm on
 * the line, nor WAY_WIDE cells above, below or beside it. */
static int way_clear(int x0, int y0, int x1, int y1){
  int dx = x1 - x0;
  int dy = y1 - y0;
  int n = (num_max(num_abs(dx), num_abs(dy)) >> WAY_PACE) + 1;
  int wide = WAY_WIDE << 8;
  for (int i = 1; i <= n; i++){
    int x = x0 + dx * i / n;
    int y = y0 + dy * i / n;
    if (grip_firm(x, y) || grip_firm(x - wide, y) || grip_firm(x + wide, y) || grip_firm(x, y - wide) || grip_firm(x, y + wide)) return 0;
  }
  return 1;
}

/* Floods the square from where an owl is, and returns the character from
 * which its perch is reached: the one its shoulders are in there, or the one
 * above, where its head is. It stops as soon as it has come to one of them.
 * Returns -1 if it does not get there; then all that can be reached is in
 * way_queue. */
static int way_search(struct Beast* b){
  int col = b->x >> (8 + TILE_SHIFT);
  int row = b->y >> (8 + TILE_SHIFT);
  int home_col = b->home_x >> (8 + TILE_SHIFT);
  int home_row = b->home_y >> (8 + TILE_SHIFT);
  int mid_col = col;
  int mid_row = row;
  /* Around both if they are not too far apart, else around the owl alone. */
  if (num_abs(home_col - col) < WAY_SPAN - 4 && num_abs(home_row - row) < WAY_SPAN - 4){
    mid_col = (col + home_col) / 2;
    mid_row = (row + home_row) / 2;
  }
  way_left = num_clamp(mid_col - WAY_SPAN / 2, 0, MAP_W - WAY_SPAN);
  way_top = num_clamp(mid_row - WAY_SPAN / 2, 0, MAP_H - WAY_SPAN);
  for (int i = 0; i < WAY_CELLS; i++) way_from[i] = 0;
  way_reached = 0;
  int start = way_at(b->x, b->y);
  if (start < 0) return -1;
  int home = way_at(b->home_x, b->home_y);
  int above = way_at(b->home_x, b->home_y - (TILE << 8));
  way_from[start] = WAY_BEGAN;
  way_queue[way_reached++] = start;
  for (int head = 0; head < way_reached; head++){
    int at = way_queue[head];
    if (at == home || at == above) return at;
    for (int d = 0; d < 4; d++){
      int c = at % WAY_SPAN + way_step_x[d];
      int r = at / WAY_SPAN + way_step_y[d];
      if (c < 0 || c >= WAY_SPAN || r < 0 || r >= WAY_SPAN) continue;
      int to = r * WAY_SPAN + c;
      if (way_from[to]) continue;
      if (!way_open(way_left + c, way_top + r)){
        way_from[to] = WAY_SHUT;
        continue;
      }
      /* The owl may be close under something thin that its own character
       * holds as well: its first step goes only where it can fly. A character
       * it cannot fly to stays open for the flood to come to another way. */
      if (head == 0 && !way_clear(b->x, b->y, way_x(to), way_y(to))) continue;
      way_from[to] = 1 + d;
      way_queue[way_reached++] = to;
    }
  }
  return -1;
}

/* Whether a place is close to one of the braziers: nobody sleeps over a fire,
 * or over where one may be lit. */
static int by_brazier(int x, int y){
  for (int n = 0; n < rime_braziers(); n++){
    int fire_x;
    int fire_y;
    rime_brazier_place(n, &fire_x, &fire_y);
    if (num_abs(fire_x - x) < PERCH_FROM_FIRE << 8 && num_abs(fire_y - y) < PERCH_FROM_FIRE << 8) return 1;
  }
  return 0;
}

/* Whether a place is where another owl has its perch, or beside it. */
static int by_owl(struct Beast* b, int x, int y){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || !o->kind || o->kind != b->kind) continue;
    if (num_abs(o->home_x - x) < PERCH_FROM_OWL << 8 && num_abs(o->home_y - y) < PERCH_FROM_OWL << 8) return 1;
  }
  return 0;
}

/* A new place to sleep for an owl that cannot get back to its own, because a
 * door has shut behind it or it has flown too far: in the highest character
 * the last flood reached that has something to sit on under it, room for the
 * owl's head, no brazier close by and no other owl's perch, and of several as
 * high in the nearest. That is the owl's perch from then on. Returns the
 * character it is reached from, or -1 if there is none; then its perch stays
 * what it was. */
static int way_perch(struct Beast* b){
  int best = -1;
  int top = WAY_SPAN;
  for (int i = 0; i < way_reached; i++){
    int at = way_queue[i];
    if (at / WAY_SPAN >= top) continue;
    int x = way_x(at);
    int y = way_y(at);
    /* Down to what its claws hold. Where they would be in something at once,
     * the character above is the one to sit in. */
    int down = 0;
    while (down <= PERCH_DROP && !grip_firm(x, y + OWL_RIDE)){
      y += 256;
      down++;
    }
    if (down == 0 || down > PERCH_DROP) continue;
    if (grip_firm(x, y - (OWL_HEAD << 8)) || grip_firm(x, y - (OWL_HEAD << 7)) || by_brazier(x, y) || by_owl(b, x, y)) continue;
    best = at;
    top = at / WAY_SPAN;
    b->home_x = x;
    b->home_y = y;
  }
  return best;
}

/* The place to fly to next for an owl on the way the last flood found to its
 * perch, which is reached from the character `goal`: the farthest character
 * along that way to which it can fly straight, or the perch itself. */
static void way_leg(struct Beast* b, int goal, int* x, int* y){
  /* The way, from its end back to the owl's first step. */
  int count = 0;
  int at = goal;
  while (way_from[at] != WAY_BEGAN){
    int d = way_from[at] - 1;
    way_queue[count++] = at;
    at -= way_step_y[d] * WAY_SPAN + way_step_x[d];
  }
  *x = b->home_x;
  *y = b->home_y;
  if (count == 0) return;
  /* Its first step it can fly, by the flood's own rule; from there on as far
   * as it has a straight flight. */
  int far = count - 1;
  while (far > 0 && way_clear(b->x, b->y, way_x(way_queue[far - 1]), way_y(way_queue[far - 1]))) far--;
  if (far == 0 && way_clear(b->x, b->y, b->home_x, b->home_y)) return;
  *x = way_x(way_queue[far]);
  *y = way_y(way_queue[far]);
}

/* Where a homing owl flies next (d, e): along the way to its perch, or to a
 * new perch if there is no way to its own. Where it is shut in altogether,
 * straight towards its perch as far as that goes. */
static void owl_way(struct Beast* b){
  int goal = way_search(b);
  if (goal < 0) goal = way_perch(b);
  b->d = b->home_x;
  b->e = b->home_y;
  if (goal >= 0) way_leg(b, goal, &b->d, &b->e);
}

/* A tick of one. Asleep until light, noise, harm or a bell wakes it; it looks
 * about, circles above Wick, stands in the air for OWL_POISE ticks as a
 * warning and stoops, climbs again and circles. A bell throws it to the
 * ground; when it has not seen Wick for a while it flies home to its perch. */
static void owl_think(struct Beast* b){
  int rang = hears_ring(b, &b->c, 50);
  int dx;
  int dy;
  int l;
  if (b->state == OWL_SLEEPS){
    b->vx = 0;
    b->vy = 0;
    if (rang || b->life < b->most || hunts(b) || (b->sees && (b->far < OWL_LIGHT || (fired && b->far < OWL_HEARS)))){
      sound_play(SFX_CHIRP, 170, voiced(b, 150));
      b->shown = 1;
      beast_go(b, OWL_LOOKS);
    } else sleeps_on(b);
    return;
  }
  if (b->state == OWL_LOOKS){
    b->vx = 0;
    b->vy = 0;
    b->facing = wick.x < b->x ? -1 : 1;
    if (((b->sees || hunts(b)) && b->timer > 50) || (b->life < b->most && b->timer > 16)){
      b->a = num_random(TURN);
      b->f = 0;
      b->y -= 512;
      beast_go(b, OWL_CIRCLES);
    } else if (b->timer > 300){
      b->shown = 0;
      beast_go(b, OWL_SLEEPS);
    }
    return;
  }
  if (rang){
    /* A bell throws it out of the air: it lies where it falls for a while. */
    b->stun = OWL_STUN;
    b->vx /= 2;
    sound_play(SFX_CHIRP, 220, voiced(b, 560));
    spark_burst(SPARK_DUST, b->x, b->y, 10, 600, 0, -100, 50, skin_tone[C_SNOW + 2], 2);
    beast_go(b, OWL_CLIMBS);
    return;
  }
  if (b->state == OWL_CIRCLES){
    b->f = b->sees ? 0 : b->f + 1;
    if (b->f > 260){
      b->b = 0;
      beast_go(b, OWL_HOMES);
      return;
    }
    /* Something is between them: it tries the other side. */
    if (b->f % 90 == 89) b->a += TURN / 2;
    int side = num_sin(b->age * 4 + b->a) > 0 ? 1 : -1;
    dx = num_clamp(wick.x + side * (OWL_ASIDE << 8) - b->x, -30000, 30000);
    dy = num_clamp(wick.y - (OWL_ABOVE << 8) - b->y, -30000, 30000);
    l = num_length(dx, dy) + 1;
    dx = dx * 256 / l;
    dy = dy * 256 / l;
    int wave = num_sin(b->age * 11 + b->a) >> 5;
    int vx = (dx * 540 >> 8) - (dy * wave >> 8);
    int vy = (dy * 480 >> 8) + (dx * wave >> 8);
    /* Two of them do not circle in the same air. */
    struct Beast* o = neighbour(b, APART_AIR, 1);
    if (o){
      vx += o->x > b->x || (o->x == b->x && o > b) ? -260 : 260;
      vy += o->y > b->y ? -160 : 160;
    }
    beast_fly(b, vx, vy, 20, OWL_ROUND);
    /* It stoops from above. Where it cannot get above Wick, who is under a
     * ceiling or high on a wall, it comes straight at it in the end. */
    int over = wick.y > b->y + (30 << 8);
    if (b->sees && b->far < 160 && ((over && b->timer > 90 + (b->a & 31)) || b->timer > OWL_TIRES + (b->a & 63))){
      sound_play(SFX_WARN, 140, 330);
      beast_go(b, OWL_POISES);
    }
  } else if (b->state == OWL_POISES){
    beast_fly(b, 0, -100, 50, OWL_ROUND);
    if (b->timer >= OWL_POISE){
      /* Its claws are below it: from above they are what it aims with, from
       * the side its head is. */
      b->d = wick.x + wick.vx * 8;
      b->e = wick.y + wick.vy * 4 - (wick.y > b->y + (30 << 8) ? OWL_CLAW : 0);
      b->b = 0;
      sound_play(SFX_WHOOSH, 60, 520);
      beast_go(b, OWL_DIVES);
    }
  } else if (b->state == OWL_DIVES){
    dx = num_clamp(b->d - b->x, -30000, 30000);
    dy = num_clamp(b->e - b->y, -30000, 30000);
    l = num_length(dx, dy) + 1;
    if (!b->b && b->timer >= OWL_CLAWS - OWL_POISE - 2 && (beast_strike(b->x, b->y + OWL_CLAW, 2400, OWL_HARM) || beast_strike(b->x, b->y - 600, OWL_BEAK, OWL_HARM))) b->b = 1;
    if (l < 2000 || b->timer > 44 || (b->timer > 8 && (dx >> 4) * (b->vx >> 4) + (dy >> 4) * (b->vy >> 4) < 0)){
      beast_go(b, OWL_CLIMBS);
      return;
    }
    beast_fly(b, dx * OWL_DIVE / l, dy * OWL_DIVE / l, 110, OWL_ROUND);
  } else if (b->state == OWL_CLIMBS){
    beast_fly(b, b->vx >= 0 ? 520 : -520, -540, 34, OWL_ROUND);
    if (b->timer > 46){
      b->a = num_random(TURN);
      beast_go(b, OWL_CIRCLES);
    }
  } else {
    /* OWL_HOMES. b counts the ticks down to when it asks for the way again; d
     * and e are the place on that way to which it flies. */
    dx = num_clamp(b->home_x - b->x, -30000, 30000);
    dy = num_clamp(b->home_y - b->y, -30000, 30000);
    if (num_length(dx, dy) < 1300){
      b->x = b->home_x;
      b->y = b->home_y;
      b->shown = 0;
      beast_go(b, OWL_SLEEPS);
      return;
    }
    if (b->sees && b->far < 120){
      b->f = 0;
      beast_go(b, OWL_CIRCLES);
      return;
    }
    /* An eighth of the distance: the way may be longer than num_length takes. */
    dx = (b->d - b->x) / 8;
    dy = (b->e - b->y) / 8;
    if (b->b <= 0 || (b->b <= WAY_EVERY - WAY_SOONEST && num_length(dx, dy) < WAY_THERE / 8)){
      owl_way(b);
      b->b = WAY_EVERY;
      dx = (b->d - b->x) / 8;
      dy = (b->e - b->y) / 8;
    } else b->b--;
    l = num_length(dx, dy) + 1;
    beast_fly(b, dx * 520 / l, dy * 520 / l, 30, OWL_ROUND);
  }
}

/* Its head and its body, one above the other, or side by side where it lies. Its
 * wings are feathers and air. */
static int owl_touches(struct Beast* b, int x, int y, int r){
  int dx = num_abs(x - b->x);
  int dy = y - b->y;
  if ((b->stun > 0 || frozen(b)) && grip_firm(b->x, b->y + OWL_ROUND + 400)) return dx < (OWL_TALL << 7) + r && num_abs(dy) < (OWL_WIDE << 8) + r;
  return dx < (OWL_WIDE << 8) + r && dy > -(OWL_HEAD << 8) - r && dy < ((OWL_TALL - OWL_HEAD) << 8) + r;
}

/* Three sparks go round over the head of one that has lost its senses, whose middle
 * is (x, y). */
#define DAZE_WIDE 11                 /* cells from the middle of their way, */
#define DAZE_FLAT 3                  /* and up and down on it */
#define DAZE_UP 15                   /* cells above the head */
static void draw_daze(int age, int x, int y){
  for (int i = 0; i < 3; i++){
    int a = age * 16 + i * TURN / 3;
    int sx = x + (num_cos(a) * DAZE_WIDE >> 4);
    int sy = y - (DAZE_UP << 8) + (num_sin(a) * DAZE_FLAT >> 4);
    skin_dot(sx, sy, SKIN_WHITE);
    if (num_sin(a) < 0) continue;                         /* small behind the head, a cross before it */
    skin_dot(sx - 256, sy, SKIN_WHITE);
    skin_dot(sx + 256, sy, SKIN_WHITE);
    skin_dot(sx, sy - 256, SKIN_WHITE);
    skin_dot(sx, sy + 256, SKIN_WHITE);
  }
}

/* Its painted move for what it does; stunned or frozen it tumbles with folded
 * wings and lies on its side, after a bell with its eyes shut. */
static void owl_draw(struct Beast* b){
  int left = b->state <= OWL_LOOKS ? b->facing < 0 : b->vx < 0;
  skin_open();
  if (b->stun > 0 || frozen(b)){
    /* Wings folded: it tumbles, and lies on its side. */
    int lies = frozen(b) || grip_firm(b->x, b->y + OWL_ROUND + 400);
    if (lies && !frozen(b)){
      act_draw(owl_sleeps, b->age, b->x, b->y, TURN / 4, left, 256);
      draw_daze(b->age, b->x + (OWL_HEAD << 7), b->y);
    } else act_draw(owl_dives, OWL_POISE + 3, b->x, b->y, lies ? TURN / 4 : b->age * 50, left, 256);
  } else if (b->state == OWL_SLEEPS) act_draw(owl_sleeps, b->age, b->x, b->y, 0, 0, 256);
  else if (b->state == OWL_LOOKS) act_draw(owl_looks, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == OWL_POISES) act_draw(owl_dives, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == OWL_DIVES) act_draw(owl_dives, OWL_POISE + b->timer, b->x, b->y, num_clamp(b->vx >> 4, -80, 80), left, 256);
  else act_draw(owl_flies, b->age, b->x, b->y, num_clamp(b->vx >> 4, -40, 40), left, 256);
  skin_close(b->flash);
  /* Two pale eyes in the dark. */
  if (b->state != OWL_SLEEPS && !frozen(b) && b->stun <= 0) fire_lamp(b->x, b->y - 1800, 5, HUE_CRYOLITE, 360);
}

/* Feathers and snow. */
static void owl_dies(struct Beast* b){
  spark_burst(SPARK_DUST, b->x, b->y, 22, 800, b->vx / 2, -160, 70, skin_tone[C_SNOW + 2], 2);
  spark_burst(SPARK_FLAKE, b->x, b->y, 12, 500, 0, -60, 130, skin_tone[C_SNOW + 1], 1);
  sound_play(SFX_FLUTTER, 200, 200);
  sound_play(SFX_BEAST_DIES, 190, 430);
}

/* ---- Snow drift: a heap of snow until somebody comes by ---- */

#define DRIFT_SLEEPS 0
#define DRIFT_RISES 1
#define DRIFT_SITS 2
#define DRIFT_THROWS 3
#define DRIFT_SINKS 4
#define DRIFT_RISE 45                /* ticks of drift-rises */
#define DRIFT_RELEASE 24             /* when the ball leaves its hand, as painted */
#define DRIFT_HAND_X 30              /* and where, in cells from its foot */
#define DRIFT_HAND_Y 24
#define DRIFT_NEAR 112               /* cells at which it gets up */
#define DRIFT_FAR 210                /* and as far as it throws */
#define DRIFT_MENDS 24               /* ticks between two looks for snow */
#define DRIFT_SNOW 2                 /* places with snow, of eight, that it needs to mend */
#define DRIFT_SINKS_MOST 2           /* times it goes back into the snow to mend */
#define DRIFT_HARM 9
#define DRIFT_TOUCH 6
#define DRIFT_TALL 38                /* cells from its foot to its shoulders when it has risen, as painted, */
#define DRIFT_TOP 53                 /* and to the rim of its pan */

/* a: unused; b: places with snow around it; d: ticks until it throws again;
 * f: times it has sunk to mend. */

/* How much snow lies around its foot: of eight places. */
static int drift_snow(struct Beast* b){
  int n = 0;
  int x = b->x >> 8;
  int y = b->y >> 8;
  for (int i = 0; i < 8; i++) n += CELL_MAT(world_at(x + (i - 4) * 7 + 3, y - 3 + (i & 1) * 7)) == SNOW;
  return n;
}

/* It is made of what it sits in: as long as snow lies around, its wounds close,
 * quickly while it is a heap. */
static void drift_mends(struct Beast* b){
  b->b = drift_snow(b);
  if (b->b < DRIFT_SNOW || b->life >= b->most) return;
  b->life = num_min(b->life + (b->state == DRIFT_SLEEPS ? 6 : 2), b->most);
  for (int i = 0; i < 4; i++){
    int a = num_random(TURN);
    spark_add(SPARK_FLAKE, b->x + (num_cos(a) * 26 >> 4), b->y - 4000 + (num_sin(a) * 26 >> 4), -num_cos(a) / 12, -num_sin(a) / 12, 24, skin_tone[C_SNOW + 2], 1);
  }
}

/* A ball of snow leaves its hand in a high arc at Wick. It is aimed from the
 * hand, so the creature is put there for the moment of the throw. */
static void drift_throw(struct Beast* b){
  int vx;
  int vy;
  int x = b->x;
  int y = b->y;
  b->x += b->facing * (DRIFT_HAND_X << 8);
  b->y -= DRIFT_HAND_Y << 8;
  beast_lob(b, 44, 44, &vx, &vy);
  struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, b->x, b->y, num_clamp(vx, -1100, 1100), num_clamp(vy, -1300, 200), DRIFT_HARM, 220);
  b->x = x;
  b->y = y;
  s->mat = SNOW;
  s->colour = C_SNOW + 2;
  s->size = 760;
  sound_play(SFX_SPAT, 170, 150);
}

/* A tick of one. A heap until somebody comes near or hurts it; then it rises,
 * sits and throws, with a pause of its own between two throws. Badly hurt, it
 * sinks back into the snow to mend, twice at most. Whoever touches it risen is
 * hurt a little. */
static void drift_think(struct Beast* b){
  if (!grip_firm(b->x, b->y + 700)){
    b->vx = 0;
    beast_fall(b, 500, 1);
  } else b->vy = 0;
  if (b->age % DRIFT_MENDS == 0) drift_mends(b);
  if (b->state == DRIFT_SLEEPS){
    int up;
    /* Untouched it waits for whoever comes by. Sunk to mend, it stays down
     * until that is done, or there is no snow left to mend with. */
    if (!b->f) up = b->life < b->most || hunts(b) || (b->sees && b->far < DRIFT_NEAR);
    else up = b->life * 4 >= b->most * 3 || b->b < DRIFT_SNOW || b->timer > 420 || b->far < 40;
    if (!up){
      /* One that has sunk to mend is still in its fight. */
      if (!b->f) sleeps_on(b);
      return;
    }
    b->shown = 1;
    b->facing = wick.x < b->x ? -1 : 1;
    sound_play(SFX_ICE, 150, 200);
    spark_burst(SPARK_DUST, b->x, b->y - 3000, 14, 600, 0, -200, 40, skin_tone[C_SNOW + 2], 2);
    beast_go(b, DRIFT_RISES);
  } else if (b->state == DRIFT_RISES){
    if (b->timer >= DRIFT_RISE){
      b->d = 30;
      beast_go(b, DRIFT_SITS);
    }
  } else if (b->state == DRIFT_SITS){
    b->facing = wick.x < b->x ? -1 : 1;
    if (b->life * 2 < b->most && b->b >= DRIFT_SNOW && b->f < DRIFT_SINKS_MOST){
      b->f++;
      sound_play(SFX_PUFF, 150, 200);
      beast_go(b, DRIFT_SINKS);
    } else if (b->sees && b->far < DRIFT_FAR && b->timer > b->d){
      sound_play(SFX_ICE, 110, 300);
      beast_go(b, DRIFT_THROWS);
    }
  } else if (b->state == DRIFT_THROWS){
    if (b->timer == DRIFT_RELEASE) drift_throw(b);
    if (b->timer >= 50){
      b->d = 24 + num_random(50);
      beast_go(b, DRIFT_SITS);
    }
  } else if (b->timer >= 29){
    b->shown = 0;
    beast_go(b, DRIFT_SLEEPS);
  }
  if (b->state != DRIFT_SLEEPS && b->far < 44) beast_strike(b->x, b->y - 4600, 3400, DRIFT_TOUCH);
}

/* A heap is low and wide; risen, it is as tall as it is wide, and its head with
 * the pan on it stands above that. */
static int drift_touches(struct Beast* b, int x, int y, int r){
  int risen = b->state != DRIFT_SLEEPS;
  int tall = risen ? DRIFT_TALL << 8 : DRIFT_TALL << 7;
  if (num_abs(x - b->x) < (19 << 8) + r && y > b->y - tall - r && y < b->y + r) return 1;
  return risen && num_abs(x - b->x) < (13 << 8) + r && y > b->y - (DRIFT_TOP << 8) - r && y < b->y - tall + r ? 2 : 0;
}

/* Snow swallows fire: as a heap it takes a quarter. */
static int drift_struck(struct Beast* b, int points, int hue, int x, int y){
  return b->state == DRIFT_SLEEPS && b->f ? (points + 3) / 4 : points;
}

/* Its painted move for what it does; sitting, it breathes. Two pale eyes when
 * it is up. */
static void drift_draw(struct Beast* b){
  int left = b->facing < 0;
  skin_open();
  if (b->state == DRIFT_RISES) act_draw(drift_rises, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == DRIFT_THROWS) act_draw(drift_throws, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == DRIFT_SINKS) act_draw(drift_sinks, b->timer, b->x, b->y, 0, left, 256);
  else if (b->state == DRIFT_SITS){
    /* It breathes. */
    act_squash(256 - (num_sin(b->age * 16) >> 9), 256 + (num_sin(b->age * 16) >> 8));
    act_draw(drift_throws, 0, b->x, b->y, 0, left, 256);
  } else act_draw(drift_sleeps, b->age, b->x, b->y, 0, left, 256);
  skin_close(b->flash);
  if (b->state != DRIFT_SLEEPS && b->state != DRIFT_SINKS) fire_lamp(b->x, b->y - 7000, 4, HUE_CRYOLITE, 300);
}

/* What is left of it is snow, in the air and on the floor, and a dented pan. */
#define DRIFT_POWDER 18              /* cells of snow in the air, see rime_puff */
static void drift_dies(struct Beast* b){
  for (int i = 0; i < 44; i++) spark_carry(b->x + num_spread(4000), b->y - num_random(9000), num_spread(600), -100 - num_random(600), CELL(SNOW, COL_SNOW + (i & 3)));
  spark_burst(SPARK_DUST, b->x, b->y - 4000, 16, 700, 0, -200, 50, skin_tone[C_SNOW + 2], 2);
  rime_puff(b->x, b->y - 5000, DRIFT_POWDER);
  spark_add(SPARK_SPARK, b->x, b->y - 9000, b->facing * -300, -900, 70, skin_tone[SKIN_IRON], 3);
  sound_play(SFX_CLANG, 150, 420);
  sound_play(SFX_BEAST_DIES, 200, 170);
}

/* ---- Ice ram: once it slides it cannot stop ---- */

#define RAM_SLIDES 0                 /* slowly back and forth */
#define RAM_CHARGES 1                /* digs in and rears: about to */
#define RAM_RUNS 2
#define RAM_STUNNED 3
#define RAM_FALLS 4
#define RAM_SIZE 360                 /* it is drawn larger than it was painted */
#define RAM_RIDE 700
#define RAM_BROW 36                  /* cells from its middle to its brow */
#define RAM_HALF 33                  /* and what of it can be hit: half its length, and its height */
#define RAM_TALL 36
#define RAM_WIND 30                  /* ticks of ram-charges before it goes */
#define RAM_FAST 1500
#define RAM_GAIN 60
#define RAM_BREAKS 480               /* how fast it must be for ice to give way: a few steps of run are enough */
#define RAM_STUN 150
#define RAM_SEES 150                 /* cells */
#define RAM_LEVEL 44                 /* cells above or below it within which Wick is on its level */
#define RAM_SHAKES 260               /* cells around a crash in which it shakes down whoever hangs or is up on something */
#define RAM_PERCH 30                 /* cells above it from which Wick is out of its reach */
#define RAM_SHARDS 3                 /* pieces of what it ran into that fly at one who has held on up there, */
#define SHARD_FLIES 34               /* ticks the first is on its way, */
#define SHARD_LATER 7                /* and each of the others so many more */
#define SHARD_HARM 7
#define RAM_HARM 16
#define RAM_TOUCH 9
#define RAM_FEELS_LOW 10             /* cells above its place at which its brow feels what is ahead: a kerb stops it, */
#define RAM_FEELS_HIGH 22            /* and so does what only reaches down to its horns */

/* c: when its brow last rang; d: how fast it slides. */

/* Splinters fly from a place (cells) up at Wick, one after the other, each on
 * its own bow. */
static void ram_shards(int x, int y){
  for (int i = 0; i < RAM_SHARDS; i++){
    int ticks = SHARD_FLIES + i * SHARD_LATER;
    int vx = (wick.x - (x << 8)) / ticks + (i - RAM_SHARDS / 2) * 90;
    int vy = (wick.y - (y << 8)) / ticks - LOB_WEIGHT * (ticks + 1) / 2;
    struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, x << 8, y << 8, vx, vy, SHARD_HARM, 200);
    s->colour = C_RIME + 2;
    s->size = 560;
  }
  sound_play(SFX_GLASS, 190, 330);
}

/* It has run into something. Ice gives way before its brow, if it was fast: it
 * turns to snow, and the snow flies. */
#define RAM_POWDER 14                /* cells of snow in the air where its brow has struck, see rime_puff; 8 more when it bursts */
static void ram_crash(struct Beast* b){
  int x = (b->x >> 8) + b->facing * RAM_BROW;
  int y = (b->y >> 8) - 18;
  game_shake(500 + b->d);
  sound_play(SFX_ICE, 256, 150);
  sound_play(SFX_CRUMBLE, 200, 200);
  spark_burst(SPARK_SPARK, x << 8, y << 8, 24, 1300, -b->facing * 500, -300, 34, skin_tone[C_RIME + 2], 1);
  rime_puff(x << 8, y << 8, RAM_POWDER);
  if (b->d >= RAM_BREAKS){
    scene_edit(EDIT_TURN, x + b->facing * 9, y, 18, ICE, SNOW);
    scene_edit(EDIT_DIG, x + b->facing * 9, y, 18, -b->facing * 14, 4);
  }
  /* The room shakes with it: nobody keeps its hold on a wall or under a
   * ceiling, or stays up on a shelf, who does not hold on. That is what it
   * charges for when Wick is out of its reach; and at one who did hold on,
   * what it has broken out of the wall flies. */
  if (b->far < RAM_SHAKES && !play.died && !rime_shaken(b->x, b->y + RAM_RIDE) && wick.mode == HERO_HOLDS && wick.y < b->y - (RAM_PERCH << 8))
    ram_shards(x, y);
  b->vx = 0;
  b->vy = 0;
  beast_go(b, RAM_STUNNED);
}

/* How many cells before its brow (a place) stands what stops it, within what it
 * covers in a tick, or -1. Loose matter does not stop it: through that it
 * goes. The whole stretch is felt, since at full speed a row of bars or the
 * round top of a kerb lies between where its brow is in one tick and where it
 * is in the next. */
static int ram_meets(struct Beast* b, int brow){
  int reach = (b->d >> 8) + 1;
  int y = b->y >> 8;
  for (int i = 0; i <= reach; i++){
    int x = (brow >> 8) + b->facing * i;
    if (CELL_MAT(world_at(x, y - RAM_FEELS_LOW)) >= LOOSE_END || CELL_MAT(world_at(x, y - RAM_FEELS_HIGH)) >= LOOSE_END) return i;
  }
  return -1;
}

/* A tick of one. It slides to and fro near where it lives; when it sees Wick it
 * digs in and rears as a warning (ram-charges), then runs, faster and
 * faster, through loose matter and over whoever is in the way, until
 * something firm stops it: that shakes the room and leaves it dazed, when it
 * takes double harm. Over an edge it falls and is dazed too. */
static void ram_think(struct Beast* b){
  if (b->state == RAM_FALLS){
    if ((beast_fall(b, RAM_RIDE, 1) && b->ny < -120) || b->timer > 400){
      b->nx = 0;
      b->ny = -256;
      b->vx = 0;
      b->vy = 0;
      game_shake(900);
      sound_play(SFX_LAND, 256, 120);
      beast_go(b, RAM_STUNNED);
      b->timer = RAM_STUN - 60;
    }
    return;
  }
  int brow = b->x + b->facing * (RAM_BROW << 8);
  if (b->state == RAM_SLIDES){
    /* Never far from where it lives, and not over an edge. */
    if (num_abs(b->x - b->home_x) > 70 << 8) b->facing = b->x > b->home_x ? -1 : 1;
    brow = b->x + b->facing * (RAM_BROW << 8);
    int went = 0;
    if (!grip_firm(brow, b->y - (12 << 8)) && grip_ray(brow, b->y, 0, 256, 22) >= 0) went = walk(b, RAM_RIDE, 130);
    if (went < 0){
      beast_go(b, RAM_FALLS);
      return;
    }
    if (!went){
      b->facing = -b->facing;
      b->home_x = b->x;
    }
    /* At Wick on its own level; under one who is up somewhere, to shake it down.
     * One that has come for him with a wave knows where he is: it goes at him
     * through whatever of ice stands between them, where another would slide to
     * and fro behind a block and never see him. */
    int level = num_abs(wick.y - b->y) < RAM_LEVEL << 8;
    if ((b->sees || hunts(b)) && b->far < RAM_SEES && (level || wick.y < b->y) && b->timer > 70){
      b->facing = wick.x < b->x ? -1 : 1;
      sound_play(SFX_ROAR, 190, 430);
      sound_play(SFX_WARN, 170, 200);
      beast_go(b, RAM_CHARGES);
    }
  } else if (b->state == RAM_CHARGES){
    if (b->timer >= RAM_WIND){
      b->d = 420;
      beast_go(b, RAM_RUNS);
    }
  } else if (b->state == RAM_RUNS){
    b->d = num_min(b->d + RAM_GAIN, RAM_FAST);
    int ahead = ram_meets(b, brow);
    if (ahead >= 0){
      /* Up to it first: it is seen to hit what stops it. */
      if (ahead > 0) walk(b, RAM_RIDE, ahead << 8);
      ram_crash(b);
      return;
    }
    int mat = CELL_MAT(world_at(brow >> 8, (b->y >> 8) - 12));
    if (mat >= LIQUID_END && mat < LOOSE_END) scene_edit(EDIT_DIG, brow >> 8, (b->y >> 8) - 14, 15, -b->facing * 10, 6);
    int went = walk(b, RAM_RIDE, b->d);
    if (went < 0){
      b->vx = b->facing * b->d;
      b->vy = 0;
      beast_go(b, RAM_FALLS);
      return;
    }
    if (went == 0){
      ram_crash(b);
      return;
    }
    beast_strike(brow - b->facing * 2000, b->y - (16 << 8), 3800, RAM_HARM);
    if (b->age % 3 == 0) spark_add(SPARK_DUST, b->x - b->facing * 7000, b->y + 400, -b->facing * 200 + num_spread(100), -100 - num_random(200), 30, skin_tone[C_SNOW + 2], 2);
    if (b->timer % 8 == 1) sound_play(SFX_ICE, num_max(20, 120 - b->far / 2), 180 + num_random(40));
    /* In the end even it comes to rest. */
    if (b->timer > 300) beast_go(b, RAM_SLIDES);
  } else if (b->timer >= RAM_STUN) beast_go(b, RAM_SLIDES);
  if (b->state != RAM_STUNNED && b->far < 70){
    beast_strike(b->x - (15 << 8), b->y - (17 << 8), 16 << 8, RAM_TOUCH);
    beast_strike(b->x + (15 << 8), b->y - (17 << 8), 16 << 8, RAM_TOUCH);
  }
}

/* A box as wide and as tall as it is painted. */
static int ram_touches(struct Beast* b, int x, int y, int r){
  return num_abs(x - b->x) < (RAM_HALF << 8) + r && y > b->y - (RAM_TALL << 8) - r && y < b->y + 512 + r;
}

/* Its brow turns away what comes from the front; dazed, it takes double. */
static int ram_struck(struct Beast* b, int points, int hue, int x, int y){
  if (x == b->x && y == b->y) return points;
  if (b->state == RAM_STUNNED || frozen(b)) return points * 2;
  if ((x - b->x) * b->facing <= 0 || y < b->y - (30 << 8)) return points;
  if (b->age - b->c > 8){
    b->c = b->age;
    sound_play(SFX_CLANG, 130, 420);
    spark_burst(SPARK_SPARK, x, y, 5, 600, b->facing * 300, -100, 16, skin_tone[C_RIME + 2], 1);
  }
  return (points + 2) / 3;
}

/* Its painted move for what it does, leaning with the slope it is on. */
static void ram_draw(struct Beast* b){
  int left = b->facing < 0;
  int y = b->y + RAM_RIDE;
  int lean = num_turn(TURN * 3 / 4, num_angle(b->nx, b->ny));
  skin_open();
  if (b->state == RAM_CHARGES) act_draw(ram_charges, b->timer, b->x, y, lean, left, RAM_SIZE);
  else if (b->state == RAM_RUNS) act_draw(ram_charges, RAM_WIND + 12, b->x, y, lean, left, RAM_SIZE);
  else if (b->state == RAM_STUNNED) act_draw(ram_stunned, b->timer, b->x, y, 0, left, RAM_SIZE);
  else if (b->state == RAM_FALLS) act_draw(ram_slides, 0, b->x, y, b->facing * 50, left, RAM_SIZE);
  else act_draw(ram_slides, b->age, b->x, y, lean, left, RAM_SIZE);
  skin_close(b->flash);
}

/* It bursts into the snow and ice it was made of. */
static void ram_dies(struct Beast* b){
  for (int i = 0; i < 60; i++) spark_carry(b->x + num_spread(8000), b->y - num_random(9000), num_spread(800), -200 - num_random(800), CELL(SNOW, COL_SNOW + (i & 3)));
  spark_burst(SPARK_SPARK, b->x, b->y - 4000, 40, 1400, 0, -300, 44, skin_tone[C_RIME + 2], 2);
  rime_puff(b->x, b->y - 4000, RAM_POWDER + 8);
  game_shake(1000);
  sound_play(SFX_GLASS, 256, 150);
  sound_play(SFX_BEAST_DIES, 256, 130);
}

/* ---- Frost hounds: one bays, the other comes from behind ---- */

#define HOUND_RESTS 0
#define HOUND_BAYS 1                 /* keeps its distance, and howls */
#define HOUND_STALKS 2               /* runs to where Wick is not looking */
#define HOUND_CROUCHES 3             /* about to leap */
#define HOUND_FLIES 4
#define HOUND_BITES 5
#define HOUND_FALLS 6
#define HOUND_RIDE 1536
#define HOUND_SPINE 6400             /* from the ground to its spine, as painted */
#define HOUND_TOP 36                 /* cells from where it is carried up over its back and its ears */
#define HOUND_SEES 190               /* cells */
#define HOUND_WALKS 330
#define HOUND_RUNS 660
#define HOUND_BEHIND 46              /* cells past Wick where the one that stalks wants to be */
#define HOUND_HOWL 71                /* ticks of hound-howls */
#define HOUND_HOWLS_EVERY 150
#define HOUND_CROUCH 28              /* ticks of hound-leaps before it is in the air */
#define HOUND_SNAP 27                /* and of hound-bites before the jaws shut */
#define HOUND_LEAP_HARM 12
#define HOUND_BITE_HARM 10
#define HOUND_BREATHER 70            /* ticks it keeps away after an attack, at least */
#define HOUND_SHY 104                /* cells they keep away from Wick beside a fire */
#define HOUND_PERCH 10               /* cells above it from which Wick counts as up on something */
#define HOUND_SEEKS 90               /* ticks of stalking without sight of Wick after which it goes to look for him */
#define HOUND_HOP 1150               /* how fast it goes up over what is in its way, */
#define HOUND_HOP_ON 600             /* and forwards */
#define HOUND_HOP_HIGH 42            /* cells: what is higher than this above its feet is a wall to it */

/* a: it moved in this tick; b: its leap has struck; c: ticks of howl left; d: it
 * is the one that bays; e: its mate's number + 1; f: it has had a mate. */

/* It has no mate yet; one is looked for as it goes (hound_mate). */
static void hound_begin(struct Beast* b){
  b->e = 0;
}

/* The other of the pair: the nearest of its kind, looked for now and then. */
static struct Beast* hound_mate(struct Beast* b){
  if (b->e > 0){
    struct Beast* m = &beasts[b->e - 1];
    if (m->kind == b->kind && m != b && !m->doomed) return m;
    b->e = 0;
  }
  if (b->age & 31) return NULL;
  int best = 320 << 8;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* m = &beasts[i];
    if (m == b || m->kind != b->kind) continue;
    int d = num_abs(m->x - b->x) + num_abs(m->y - b->y);
    if (d >= best) continue;
    best = d;
    b->e = i + 1;
  }
  return b->e ? &beasts[b->e - 1] : NULL;
}

/* Fire in its way: it will not go there. That is flames on the ground just
 * ahead of it, or a brazier that burns on its level within HOUND_FROM_PAN cells
 * ahead: it stops short of one and never passes it, which is how it is seen
 * what a hound thinks of fire. */
#define HOUND_FROM_PAN 46            /* cells: a little more than it is long */
#define HOUND_PAN_LEVEL 40           /* cells above or below its feet within which a brazier is on its level */
static int hound_fears(struct Beast* b){
  int x = (b->x >> 8) + b->facing * 14;
  int y = (b->y >> 8) + 3;
  for (int i = 0; i < 3; i++){
    int mat = CELL_MAT(world_at(x, y - i * 6));
    if (mat == FLAME || mat == BURNING || mat == COKE || mat == LAVA) return 1;
  }
  for (int n = 0; n < rime_braziers(); n++){
    int fire_x;
    int fire_y;
    if (!rime_brazier_lit(n)) continue;
    rime_brazier_place(n, &fire_x, &fire_y);
    int ahead = (fire_x - b->x) * b->facing;
    if (ahead > 0 && ahead < HOUND_FROM_PAN << 8 && num_abs(fire_y - b->y) < HOUND_PAN_LEVEL << 8) return 1;
  }
  return 0;
}

/* Something stands in its way: is there room above itself, and is the air free
 * over the thing as high as it leaps? A block of ice or a crate is; a wall is
 * not. */
static int hound_clears(struct Beast* b){
  int x = b->x >> 8;
  int y = (b->y >> 8) + (HOUND_RIDE >> 8);
  for (int k = 12; k <= HOUND_HOP_HIGH + 12; k += 6) if (IS_FIRM(CELL_MAT(world_at(x, y - k)))) return 0;
  for (int k = 14; k <= 30; k += 8) if (IS_FIRM(CELL_MAT(world_at(x + b->facing * k, y - HOUND_HOP_HIGH)))) return 0;
  return 1;
}

/* A step towards a place, or away from it. Returns what walk does; 0 also when
 * fire is in the way. What it runs into and can leap, it leaps. */
static int hound_steps(struct Beast* b, int to, int speed){
  b->facing = to < b->x ? -1 : 1;
  if (hound_fears(b)) return 0;
  int went = walk(b, HOUND_RIDE, speed);
  if (went < 0) beast_go(b, HOUND_FALLS);
  else if (went == 0 && speed >= HOUND_RUNS && b->state == HOUND_STALKS && hound_clears(b)){
    b->vx = b->facing * HOUND_HOP_ON;
    b->vy = -HOUND_HOP;
    b->y -= 500;
    sound_play(SFX_WHOOSH, 80, 470);
    beast_go(b, HOUND_FALLS);
  }
  b->a = went > 0;
  return went;
}

/* It has had its turn: it draws back, and if there are two the other one comes
 * while this one bays. */
static void hound_done(struct Beast* b, struct Beast* pal){
  b->d = pal != NULL;
  if (pal) pal->d = 0;
  beast_go(b, HOUND_BAYS);
}

/* A tick of one. It rests until it sees Wick; then, of two, one keeps its
 * distance and howls while the other runs round behind him, crouches as a
 * warning and leaps, or bites from close by; after its turn they change parts.
 * One alone does both in turn. Beside a fire they keep away. */
static void hound_think(struct Beast* b){
  struct Beast* mate = hound_mate(b);
  /* Only one that is up and near is of any use. */
  struct Beast* pal = mate && mate->state != HOUND_RESTS && mate->far < 300 ? mate : NULL;
  int side = wick.x < b->x ? -1 : 1;
  b->a = 0;
  if (b->state == HOUND_FLIES || b->state == HOUND_FALLS){
    if (b->state == HOUND_FLIES && !b->b && beast_strike(b->x + b->facing * 2600, b->y - 1500, 3000, HOUND_LEAP_HARM)) b->b = 1;
    if ((beast_fall(b, HOUND_RIDE, 1) && b->ny < -120) || b->timer > 200){
      b->nx = 0;
      b->ny = -256;
      b->vx = 0;
      b->vy = 0;
      if (b->state == HOUND_FLIES) hound_done(b, pal);
      else beast_go(b, b->d ? HOUND_BAYS : HOUND_STALKS);
    }
    return;
  }
  if (b->state == HOUND_RESTS){
    if ((b->sees && b->far < HOUND_SEES) || b->life < b->most || hunts(b)){
      /* The first of two bays first; the other is up at once. */
      b->d = mate && beast_number(b) < beast_number(mate);
      if (mate && mate->state == HOUND_RESTS){
        mate->d = !b->d;
        beast_go(mate, mate->d ? HOUND_BAYS : HOUND_STALKS);
      }
      sound_play(SFX_CROAK, 150, voiced(b, 330));
      beast_go(b, b->d ? HOUND_BAYS : HOUND_STALKS);
    }
    return;
  }
  if (mate && mate->state == HOUND_RESTS){
    mate->d = !b->d;
    beast_go(mate, mate->d ? HOUND_BAYS : HOUND_STALKS);
  }
  if (mate) b->f = 1;
  else if (b->f && (b->age & 31) == 0 && b->state <= HOUND_STALKS){
    /* It is alone now: it howls for the other one, once. */
    b->f = 0;
    b->d = 0;
    b->c = HOUND_HOWL;
    sound_play(SFX_ROAR, 190, voiced(b, 560));
    beast_go(b, HOUND_BAYS);
  }
  int shy = rime_by_fire() && b->far < HOUND_SHY;
  if (b->state == HOUND_BAYS){
    b->facing = side;
    if (b->c > 0){
      b->c--;
      return;
    }
    if ((!pal || !b->d) && b->timer > HOUND_BREATHER){
      beast_go(b, HOUND_STALKS);
      return;
    }
    if (b->far < 84 || shy){
      if (hound_steps(b, b->x - side * 4096, HOUND_WALKS) == 0) b->facing = side;
    } else if (b->far > 150) hound_steps(b, wick.x, HOUND_RUNS);
    else if (make_room(b, HOUND_RIDE)) b->a = 1;
    if (b->state == HOUND_BAYS && pal && b->d && b->timer % HOUND_HOWLS_EVERY == 30 && b->sees && !b->a){
      b->c = HOUND_HOWL;
      sound_play(SFX_ROAR, 160, voiced(b, 620));
    }
  } else if (b->state == HOUND_STALKS){
    /* To the far side from the one that bays; alone, to where it leaps from. One
     * that has not seen Wick for a while goes to where he is, over whatever
     * stands between them. */
    int goal = pal && pal->d ? wick.x + (wick.x >= pal->x ? 1 : -1) * (HOUND_BEHIND << 8) : wick.x - side * (HOUND_BEHIND << 8);
    if (!b->sees && b->timer > HOUND_SEEKS) goal = wick.x;
    int there = num_abs(goal - b->x) < 14 << 8;
    int went = 1;
    if (shy) went = hound_steps(b, b->x - side * 4096, HOUND_WALKS);
    else if (!there) went = hound_steps(b, goal, HOUND_RUNS);
    else if (make_room(b, HOUND_RIDE)) b->a = 1;
    if (b->state != HOUND_STALKS) return;
    if (there || shy) b->facing = side;
    /* It waits for the howl, but not for ever. */
    int called = !pal || !pal->d || (pal->state == HOUND_BAYS && pal->c > 0) || b->timer > 150;
    /* Somebody who has got up on something close by is leapt at even unseen:
     * what was in its way is what hides him. */
    int above = (there || went == 0) && wick.y < b->y - (HOUND_PERCH << 8);
    if (!shy && !rime_by_fire() && (b->sees || above) && called && b->timer > 40 && b->far < 112 && (there || went == 0 || b->far < 60)){
      b->facing = side;
      sound_play(SFX_WARN, 150, 260);
      beast_go(b, b->far < 30 ? HOUND_BITES : HOUND_CROUCHES);
    }
  } else if (b->state == HOUND_CROUCHES){
    if (b->timer >= HOUND_CROUCH){
      int vx;
      int vy;
      beast_lob(b, 46, 28, &vx, &vy);
      b->vx = num_clamp(vx, -1150, 1150);
      b->vy = num_clamp(vy, -1100, -380);
      b->y -= 500;
      b->b = 0;
      sound_play(SFX_WHOOSH, 110, 420);
      beast_go(b, HOUND_FLIES);
    }
  } else {
    /* It bites: a snap forward. */
    if (b->timer >= HOUND_SNAP && b->timer < HOUND_SNAP + 4){
      hound_steps(b, b->x + b->facing * 4096, 520);
      if (b->state != HOUND_BITES) return;
    }
    if (b->timer == HOUND_SNAP + 3){
      sound_play(SFX_CLANG, 90, 520);
      beast_strike(b->x + b->facing * (15 << 8), b->y - 1200, 14 << 8, HOUND_BITE_HARM);
    }
    if (b->timer >= 54) hound_done(b, pal);
  }
}

/* Its body, and its head before it. */
static int hound_touches(struct Beast* b, int x, int y, int r){
  int dx = (x - b->x) * b->facing;
  int dy = y - (b->y - (13 << 8));
  if (num_abs(dx) < (20 << 8) + r && num_abs(dy) < (10 << 8) + r) return 1;
  return num_abs(dx - (27 << 8)) < (9 << 8) + r && num_abs(dy + (5 << 8)) < (8 << 8) + r ? 2 : 0;
}

/* Its painted move for what it does; it runs only in ticks in which it moved. */
static void hound_draw(struct Beast* b){
  int left = b->facing < 0;
  int y = b->y + HOUND_RIDE - HOUND_SPINE;
  int move = hound_stands;
  int time = b->age;
  if (b->state == HOUND_BAYS && b->c > 0){
    move = hound_howls;
    time = HOUND_HOWL - b->c;
  } else if (b->state == HOUND_CROUCHES){
    move = hound_leaps;
    time = b->timer;
  } else if (b->state == HOUND_FLIES || b->state == HOUND_FALLS){
    move = hound_leaps;
    time = b->state == HOUND_FALLS ? 40 : num_min(HOUND_CROUCH + b->timer, 44);
  } else if (b->state == HOUND_BITES){
    move = hound_bites;
    time = b->timer;
  } else if (b->a) move = hound_runs;
  skin_open();
  act_draw(move, time, b->x, y, 0, left, 256);
  skin_close(b->flash);
}

/* It breaks like ice and leaves a little snow. */
static void hound_dies(struct Beast* b){
  spark_burst(SPARK_SPARK, b->x, b->y - 3000, 20, 1000, b->vx / 2, -200, 34, skin_tone[C_RIME + 2], 1);
  spark_burst(SPARK_DUST, b->x, b->y - 3000, 10, 500, 0, -100, 50, skin_tone[C_RIME + 1], 2);
  for (int i = 0; i < 10; i++) spark_carry(b->x + num_spread(4000), b->y - num_random(5000), num_spread(500), -num_random(600), CELL(SNOW, COL_SNOW + (i & 3)));
  sound_play(SFX_BEAST_DIES, 200, 380);
  sound_play(SFX_GLASS, 120, 300);
}

/* ---- */

int rime_block(struct Beast* b, int* x, int* y){
  char* name = b->kind->name;
  *x = b->x;
  *y = b->y;
  if (name == name_ram){
    *y = b->y - (17 << 8);
    return 18;
  }
  if (name == name_drift){
    *y = b->y - (14 << 8);
    return 15;
  }
  if (name == name_hound){
    *y = b->y - (9 << 8);
    return 13;
  }
  return num_clamp((b->kind->radius >> 8) - 1, 4, 14);
}

void rime_beasts_dress(void){
  owl_sleeps = act_find("owl-sleeps");
  owl_looks = act_find("owl-looks");
  owl_flies = act_find("owl-flies");
  owl_dives = act_find("owl-dives");
  drift_sleeps = act_find("drift-sleeps");
  drift_rises = act_find("drift-rises");
  drift_throws = act_find("drift-throws");
  drift_sinks = act_find("drift-sinks");
  ram_slides = act_find("ram-slides");
  ram_charges = act_find("ram-charges");
  ram_stunned = act_find("ram-stunned");
  hound_stands = act_find("hound-stands");
  hound_runs = act_find("hound-runs");
  hound_leaps = act_find("hound-leaps");
  hound_bites = act_find("hound-bites");
  hound_howls = act_find("hound-howls");
}

void rime_beasts_init(void){
  struct Kind* k;
  k = beast_kind(name_owl, 36, OWL_ROUND, 0, owl_think, owl_draw);
  k->begin = owl_begin;
  k->dies = owl_dies;
  k->touches = owl_touches;
  k->top = OWL_HEAD + 8;
  k->flags = KIND_FLIES | KIND_HIDDEN;
  k->weak = 1 << HUE_POTASSIUM;
  k->embers = 3;
  k->line = "A rime owl. When it stands in the air with its wings wide, it is about to stoop. A bell's ring throws it down.";
  k = beast_kind(name_drift, 90, 4400, 0, drift_think, drift_draw);
  k->dies = drift_dies;
  k->touches = drift_touches;
  k->struck = drift_struck;
  k->top = DRIFT_TOP + 6;
  k->flags = KIND_HIDDEN | KIND_ROOM;
  k->weak = 1 << HUE_STRONTIUM;
  k->proof = 1 << HUE_CRYOLITE;
  k->embers = 6;
  k->motes = 2;
  k->line = "A snow drift with a pan for a hat. Its arm goes back before it throws. It mends while snow lies round it: melt that.";
  k = beast_kind(name_ram, 260, 5000, 0, ram_think, ram_draw);
  k->dies = ram_dies;
  k->touches = ram_touches;
  k->struck = ram_struck;
  k->top = RAM_TALL + 10;
  k->flags = KIND_ROOM;
  k->weak = 1 << HUE_SODIUM;
  k->embers = 14;
  k->motes = 4;
  k->line = "An ice ram. It digs in and rears, then runs and cannot stop. Fire glances off its brow: let it hit a wall first.";
  k = beast_kind(name_hound, 34, 2800, 0, hound_think, hound_draw);
  k->begin = hound_begin;
  k->dies = hound_dies;
  k->touches = hound_touches;
  k->top = HOUND_TOP;
  k->weak = 1 << HUE_COPPER;
  k->embers = 3;
  k->line = "Frost hounds. One bays, the other comes from behind and crouches before it leaps. Neither goes near a brazier's fire.";
}
