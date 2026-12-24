/* Wick, the salamander; see hero.h. Runs in the main process, once per tick. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "hero.h"
#include "wager.h"

/* Movement, in 1/256 cells per tick. */
#define RUN 560
#define RUN_GAIN 70
#define RIDE 1100                    /* height of the chest above the surface */
#define GRAVITY 50
#define FALL_FASTEST 1300
#define LEAP 1130                    /* off the ground */
#define LEAP_AWAY 700                /* off a wall: away from it, and up */
#define LEAP_UP 960
#define AIR_RUN 600
#define AIR_GAIN 44
#define DASH 1500
#define DASH_TICKS 11
#define DASH_REST 28
#define DASH_KEPT 6                  /* ticks for which a press of the key that came too soon is kept */
#define SWIM 460
#define SWIM_GAIN 36
#define SAIL_FALL 230                /* gliding */
#define SAIL_RISE 620                /* gliding above a fire */
#define LEAN 11                      /* ticks of leaning away until it lets go, */
#define LEAN_WET 4                   /* and under water */
#define ACROSS 8                     /* ticks for which it runs on although the keys do not point that way any more, */
#define ROUND 2                      /* and if they point away from the surface: then it lets go */
#define TOPPED 5                     /* ticks in which it can get from the top of a board, round its end, to below it */
#define EDGE_SEEN 34                 /* cells to an edge that ends a ceiling, up to which pushing on leads there, */
#define EDGE_THICK 48                /* and cells from there up to where it can stand again, at most */
#define PACE 3                       /* cells between the places at which a way up is looked for, */
#define PACES 100                    /* and how many of them such a way has at most */
#define PACES_AHEAD 16               /* by which the way ahead may be longer than the one behind it */
#define PACE_UP 40                   /* cells above here where a way along a wall counts as one that leads up */
#define WALL_SEEN 24                 /* cells to a wall, up to which it goes on over what it has climbed */
#define ON_TOP -235                  /* ny of what it stands on: 23 degrees from level */
#define PUSH_WET 8                   /* ticks of pushing until it holds on to something under water */
#define LEAPT 7                      /* ticks after a leap in which it does not hold on to what it leapt from, */
#define CLEAR 3                      /* and at first to nothing at all */
#define LIP 7                        /* cells to the side to which a leap gives way for an edge above */
#define SETTLED 12                   /* ticks at rest after which the back has turned as the ground lies */
#define SAME_GROUND 64500            /* 65536 times the cosine of 10 degrees */
#define IDLE 16                      /* ticks at rest after which keys that point along the surface count anew */
#define DOWN_HELD 14                 /* ticks of nothing but down after which it goes over an edge close by, */
#define DROP_DEEP 26                 /* cells that have to be free below that, */
#define PACES_DOWN 24                /* at most so many paces from where it is, */
#define RIM_HIGH 20                   /* and with nothing higher than this in the way, in cells; */
#define DROP_NEAR 6                  /* it is there when it is no farther than this from the column of that edge */
#define UNDER_NEAR 8                 /* paces down a wall to its lower end, up to which pushing on leads round that */
#define DIG_ASIDE 14                 /* cells to the side to which a dash gives way for ground that it can dig through */
#define CRUST 18                     /* and cells ahead of a dash that is over, up to which it still breaks out into the open, */
#define CRUST_TICKS 5                /* for which it goes on that much longer at most */
#define DIG_LASTS 3                  /* ticks after digging in which it still counts as that */
#define UPDRAFT 44                   /* cells below in which a fire is felt */
#define CRUMB 4                      /* firm cells of 5 x 5, up to which that is no wall */
#define CAUGHT 30                    /* ticks of trying to get out of a crack before it is helped */

int (*hero_slips)(int x, int y, int nx, int ny);

/* Does what it feels there refuse to bear it? Only what is steeper than
 * SLIP_FROM can: on ground it always stands. */
#define SLIP_FROM -100               /* ny of the steepest ground: 67 degrees */
static int slips(struct Hero* h, struct Grip* g){
  int (**at)(int x, int y, int nx, int ny) = &hero_slips;            /* by its address, see NUMBERLESS in the Makefile */
  int (*refuses)(int x, int y, int nx, int ny) = *at;
  if (!refuses || g->ny <= SLIP_FROM || !refuses(h->x, h->y, g->nx, g->ny)) return 0;
  h->did |= DID_SLIP;
  return 1;
}

void hero_place(struct Hero* h, int x, int y){
  h->x = x;
  h->y = y;
  h->vx = 0;
  h->vy = 0;
  h->nx = 0;
  h->ny = -256;
  h->mode = HERO_FLIES;
  h->run = 0;
  h->lean = 0;
  h->rest = 0;
  h->idle = 0;
  h->halts = 0;
  h->downs = 0;
  h->drops = 0;
  h->drop_x = 0;
  h->came = 0;
  h->across = 0;
  h->rounds = 0;
  h->topped = 0;
  h->pushed = 0;
  h->rest_nx = 0;
  h->rest_ny = -256;
  h->sense = 0;
  h->facing = 1;
  h->ignore = 0;
  h->want_leap = 0;
  h->may_leap = 0;
  h->want_dash = 0;
  h->dash = 0;
  h->dash_rest = 0;
  h->air_dash = 1;
  h->digs = 0;
  h->look = 0;
  h->mouth = 0;
  h->flame = 256;
  h->hurt = 0;
  h->puffs_left = 0;
  h->sailing = 0;
  h->updraft = 0;
  h->wet = 0;
  h->aim_time = 0;
  h->did = 0;
  h->buried = 0;
  h->caught = 0;
  h->caught_x = 0;
  h->caught_y = 0;
  h->trail_at = 0;
  for (int i = 0; i < TRAIL; i++){
    h->trail_x[i] = x - (((0 - i) & (TRAIL - 1)) << 8);
    h->trail_y[i] = y;
    h->trail_nx[i] = 0;
    h->trail_ny[i] = -256;
  }
  for (int i = 0; i < LEGS; i++){
    h->legs[i].x = x - (i & 1 ? 12 * 256 : 0);
    h->legs[i].y = y + 1000;
    h->legs[i].step = 0;
  }
}

/* Add the chest's place to the path when it is a cell from the last point. */
static void leave_trail(struct Hero* h){
  while (1){
    int dx = h->x - h->trail_x[h->trail_at];
    int dy = h->y - h->trail_y[h->trail_at];
    int l = num_length(num_clamp(dx, -30000, 30000), num_clamp(dy, -30000, 30000));
    if (l < 256) return;
    int px = h->trail_x[h->trail_at] + dx * 256 / l;
    int py = h->trail_y[h->trail_at] + dy * 256 / l;
    h->trail_at = (h->trail_at + 1) & (TRAIL - 1);
    h->trail_x[h->trail_at] = px;
    h->trail_y[h->trail_at] = py;
    h->trail_nx[h->trail_at] = h->nx;
    h->trail_ny[h->trail_at] = h->ny;
  }
}

void hero_spine(struct Hero* h, int back, int* x, int* y, int* nx, int* ny){
  int i = (h->trail_at - back) & (TRAIL - 1);
  *x = h->trail_x[i];
  *y = h->trail_y[i];
  *nx = h->trail_nx[i];
  *ny = h->trail_ny[i];
}

/* The body lies on the path of its chest. So after a leap straight down its hind end would stand up in the air for as
 * long as it rests there, and after a short way back its tail would lie before its head. When the chest is at rest, the
 * body is therefore put in order from the front to the tail, one cell from the next like the links of a chain: what no
 * surface bears sinks towards what the chest holds on to, and what lies ahead of the point before it slides back. Where
 * rock is in the way it stays as it is, so in a corner the tail goes on leaning on the wall. What hangs from a ceiling
 * may go on hanging. */
#define SPINE 33                     /* points of the path that the body covers */
#define SPINE_FEELS 12               /* cells from the spine to a surface, up to which it is looked for */
#define SPINE_OFF 300                /* 1/256 cells above or below RIDE at which it still lies on it */
#define SINKS 330                    /* 1/256 cells in a tick */
#define SLIDES 512
#define LINK 256                     /* 1/256 cells between two points, */
#define LINK_LEAST 200               /* and what is let pass */
#define LINK_MOST 280
static void lie_down(struct Hero* h){
  if (h->mode != HERO_HOLDS || h->run || h->ny > 100) return;
  int px = h->trail_x[h->trail_at];
  int py = h->trail_y[h->trail_at];
  for (int i = 1; i < SPINE; i++){
    int at = (h->trail_at - i) & (TRAIL - 1);
    int nx = h->trail_nx[at];
    int ny = h->trail_ny[at];
    int was_x = h->trail_x[at] - px;             /* as seen from the point before it */
    int was_y = h->trail_y[at] - py;
    int dx = was_x;
    int dy = was_y;
    int d = grip_ray(h->trail_x[at], h->trail_y[at], -nx, -ny, SPINE_FEELS);
    if (d < 0 || d > RIDE + SPINE_OFF){
      nx = h->nx;
      ny = h->ny;
      d = grip_ray(h->trail_x[at], h->trail_y[at], -nx, -ny, SPINE_FEELS);
    }
    int sinks = d < 0 ? SINKS : num_abs(d - RIDE) > SPINE_OFF ? num_clamp(d - RIDE, -SINKS, SINKS) : 0;
    int bx = ny * h->facing;                     /* backwards along the surface */
    int by = -nx * h->facing;
    if (sinks){
      int back = num_abs(sinks) / 2;
      dx += (bx * back >> 8) - (nx * sinks >> 8);
      dy += (by * back >> 8) - (ny * sinks >> 8);
    }
    int back = (dx * bx + dy * by) >> 8;
    int far = num_length(dx, dy);
    if (d >= 0 && (back < 0 || !sinks && (back < LINK / 4 || far < LINK_LEAST))){
      back = num_min(LINK - back, SLIDES);
      dx += bx * back >> 8;
      dy += by * back >> 8;
      far = num_length(dx, dy);
    }
    if (far > LINK_MOST || sinks && far > 16){
      dx = dx * LINK / far;
      dy = dy * LINK / far;
    }
    if (dx == was_x && dy == was_y || grip_firm(px + dx, py + dy)){
      /* It stays, but for being drawn along. */
      dx = was_x;
      dy = was_y;
      far = num_length(dx, dy);
      if (far > LINK_MOST && !grip_firm(px + dx * LINK / far, py + dy * LINK / far)){
        dx = dx * LINK / far;
        dy = dy * LINK / far;
      }
    } else {
      h->trail_nx[at] = nx;
      h->trail_ny[at] = ny;
    }
    px += dx;
    py += dy;
    h->trail_x[at] = px;
    h->trail_y[at] = py;
  }
}

/* Turn the back's direction a part of the way towards what the surface says. */
static void settle(struct Hero* h, struct Grip* g, int part){
  int nx = h->nx * (4 - part) + g->nx * part;
  int ny = h->ny * (4 - part) + g->ny * part;
  int l = num_length(nx, ny);
  if (l < 16){
    /* Exactly the other way round: turn over one side. */
    nx = -h->ny;
    ny = h->nx;
    l = 256;
  }
  h->nx = nx * 256 / l;
  h->ny = ny * 256 / l;
}

/* Take hold of the surface that was felt. */
static void take_hold(struct Hero* h, struct Grip* g){
  h->did |= DID_LAND;
  h->hit = num_abs(h->vx * g->nx + h->vy * g->ny) >> 8;
  h->sailing = 0;
  h->puffs_left = h->puffs;
  h->mode = HERO_HOLDS;
  h->nx = g->nx;
  h->ny = g->ny;
  h->run = (h->vx * -h->ny + h->vy * h->nx) >> 8;
  h->sense = h->run > 120 ? 1 : h->run < -120 ? -1 : 0;
  if (h->sense) h->facing = h->sense;
  h->air_dash = 1;
  h->came = 0;
  h->pad_x = 9;                      /* look at the keys afresh */
}

/* Off the ground, with that speed, and for so many ticks he does not take hold of the
 * surface he comes from. */
static void let_go(struct Hero* h, int vx, int vy, int ignore){
  h->mode = HERO_FLIES;
  h->vx = vx;
  h->vy = vy;
  h->ignore = ignore;
  h->leapt_nx = h->nx;
  h->leapt_ny = h->ny;
}

void hero_throw(struct Hero* h, int vx, int vy, int ticks){
  h->dash = 0;
  h->sailing = 0;
  let_go(h, vx, vy, ticks);
  h->leapt_nx = 0;                   /* no surface is another one: it is thrown clear */
  h->leapt_ny = 0;
}

void hero_afresh(struct Hero* h){
  h->pad_x = 9;                      /* no key gives that: choose_way takes whatever is held for a change */
}

/* Away from what he holds on to. Up from the ground, up and away from a wall, down
 * from a ceiling, and off a slope with a bit of both. */
static void leap(struct Hero* h, struct Pad* pad){
  int up = LEAP * (100 + h->lift) / 100;
  int tx = -h->ny;
  int ty = h->nx;
  int vx = tx * h->run >> 8;
  int vy = ty * h->run >> 8;
  if (h->ny < -100){                 /* from the ground */
    vx = vx + (h->nx * 300 >> 8);
    vy = num_min(vy, 0) / 2 - up;
  } else if (h->ny > 150){           /* from the ceiling: drop */
    vy = 250;
  } else {                           /* from a wall */
    vx = (h->nx > 0 ? 1 : -1) * (pad->x * h->nx < 0 ? LEAP_AWAY / 2 : LEAP_AWAY);
    vy = pad->y > 0 ? 200 : -LEAP_UP * (100 + h->lift) / 100;
  }
  let_go(h, vx, vy, LEAPT);
  h->did |= DID_LEAP;
  h->want_leap = 0;
  h->may_leap = 0;
}

/* Does a material give way to it? A dash goes through heaps of grains, and once it has learnt to burrow, whatever
 * is soft gives way. */
static int gives_way(struct Hero* h, int mat){
  if (mat < LOOSE_END) return mat < LIQUID_END || h->dash || h->burrows;
  return h->burrows && (mat == DIRT || mat == MOSS || mat == VINE || mat == FUNGUS || mat == WEB || mat == TALLOW);
}

/* Is a place inside something that it cannot get through? */
static int is_stuck(struct Hero* h, int x, int y){
  return !gives_way(h, CELL_MAT(world_at(x >> 8, y >> 8)));
}

/* Is what its chest is in only a crumb: a drop of wax that hangs in the air, a splinter? What carries something or
 * leads somewhere is none, however thin. */
static int is_crumb(struct Hero* h){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int mat = CELL_MAT(world_at(x, y));
  if (mat == ROPE || mat == FUSE || mat == METAL || mat == SPIKE || mat == WARD || mat == BEDROCK) return 0;
  int n = 0;
  for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (IS_FIRM(CELL_MAT(world_at(x + i, y + j)))) n++;
  return n <= CRUMB;
}

/* Loose ground on top of it hides the surface of a wall: then nothing keeps it out
 * of that but this. Back to where it came from; returns whether it had to. */
static int stay_out(struct Hero* h, int was_x, int was_y){
  if (!is_stuck(h, h->x, h->y) || is_stuck(h, was_x, was_y) || is_crumb(h)) return 0;
  h->x = was_x;
  h->y = was_y;
  return 1;
}

/* Does the ceiling it hangs from end close by on that side (-1 or 1), so that it can go
 * round the edge and stand on top of what it hung from? */
static int edge_near(struct Hero* h, int side){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int over = y - (RIDE >> 8) - 4;      /* a row in what it hangs from */
  for (int d = 2; d <= EDGE_SEEN; d += 2){
    if (IS_FIRM(CELL_MAT(world_at(x + side * d, y)))) return 0;
    if (IS_FIRM(CELL_MAT(world_at(x + side * d, over))) || IS_FIRM(CELL_MAT(world_at(x + side * d, over - 5)))) continue;
    for (int j = 0; j <= EDGE_THICK; j += 4) if (!IS_FIRM(CELL_MAT(world_at(x + side * (d - 6), over - j)))) return 1;
    return 0;
  }
  return 0;
}

/* Is there room for its chest around a place, so many cells to every side? */
#define ROOMY 3
#define TIGHT 2                      /* it still gets through there */
static int is_free(int x, int y, int around){
  for (int j = -around; j <= around; j += around) if (IS_FIRM(CELL_MAT(world_at(x - around, y + j))) || IS_FIRM(CELL_MAT(world_at(x + around, y + j)))) return 0;
  return !IS_FIRM(CELL_MAT(world_at(x, y)));
}

/* Is there enough of it for a body that does not squeeze? */
static int has_room(int x, int y){ return is_free(x, y, ROOMY); }

static int find_room(int* x, int* y);

/* It looks for ways along surfaces in paces of PACE cells, each in one of four directions: 0 right, 1 down, 2 left, 3 up.
 * What it holds on to is always the one that follows with the sense in which it goes. This is the direction in which
 * such a way begins, */
static int way_from(struct Hero* h, int sense){
  int tx = -h->ny * sense;
  int ty = h->nx * sense;
  return num_abs(tx) > num_abs(ty) ? (tx > 0 ? 0 : 2) : ty > 0 ? 1 : 3;
}

/* and this one pace of it, from a place in cells, close along whatever is there and through anything that it can squeeze
 * through. Returns its direction, or -1 if there is no room on any side. */
static int pace_on(int* x, int* y, int way, int sense){
  int next = (way + sense) & 3;
  int turns = 0;
  while (!is_free(*x + ((next == 0) - (next == 2)) * PACE, *y + ((next == 1) - (next == 3)) * PACE, TIGHT)){
    if (++turns == 4) return -1;
    next = (next - sense) & 3;
  }
  *x += ((next == 0) - (next == 2)) * PACE;
  *y += ((next == 1) - (next == 3)) * PACE;
  return next;
}

/* Where does the surface lead that it hangs from or climbs, if it only goes on with that sense: along the ceiling,
 * round what hangs down from it, and round the end? Returns after how many paces it stands on something higher than
 * here, or has a good piece of wall behind it, and 0 if that takes too many or it would stand on lower ground first. */
static int way_up(struct Hero* h, int sense){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int from = y;
  int way = way_from(h, sense);
  int stands = 0;
  for (int n = 1; n <= PACES; n++){
    way = pace_on(&x, &y, way, sense);
    if (way < 0) return 0;
    if (y <= from - PACE_UP) return n;
    stands = ((way + sense) & 3) == 1 ? stands + 1 : 0;
    if (stands == 2) return y < from - PACE ? n : 0;
  }
  return 0;
}

/* Does a wall that leads farther up begin close by on that side of what it stands on? */
static int wall_near(struct Hero* h, int side){
  int x = h->x >> 8;
  int y = h->y >> 8;
  for (int d = 2; d <= WALL_SEEN; d += 2)
    if (IS_FIRM(CELL_MAT(world_at(x + side * d, y - 8))) && IS_FIRM(CELL_MAT(world_at(x + side * d, y - 16)))) return 1;
  return 0;
}

/* Is there nothing firm in a column of cells, from its chest down over an edge? */
static int drops_off(int x, int y){
  for (int j = 0; j <= DROP_DEEP; j += 2) if (IS_FIRM(CELL_MAT(world_at(x, y + j)))) return 0;
  return 1;
}

/* And where does it lead down from what it stands on, if it goes on with that sense: over the edge, maybe out of a hollow
 * and over its rim first? Returns after how many paces there is a drop beside it or it is a good deal lower, and in which
 * column of cells that is; and 0 if something higher than a rim is in the way or it takes too many. */
static int way_down(struct Hero* h, int sense, int* column){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int from = y;
  int way = way_from(h, sense);
  if (!is_free(x, y, TIGHT) && !find_room(&x, &y)) return 0;           /* it sits in a crack */
  for (int n = 1; n <= PACES_DOWN; n++){
    way = pace_on(&x, &y, way, sense);
    if (way < 0 || y < from - RIM_HIGH) return 0;
    if (y > from + DROP_DEEP || (way == 1 && drops_off(x, y))) return n;
    *column = x;
  }
  return 0;
}

/* Off it goes, the shorter way down, and rather where it looks if both are as long. */
static void go_down(struct Hero* h){
  int beyond = 0;
  int ahead = way_down(h, h->facing, &h->drop_x);
  int behind = way_down(h, -h->facing, &beyond);
  int paces = ahead;
  if (behind && (!ahead || behind + 1 < ahead)){
    paces = behind;
    h->drop_x = beyond;
    h->sense = -h->facing;
  } else if (ahead) h->sense = h->facing;
  h->drops = paces ? paces * (PACE << 9) / RUN + 20 : 0;     /* twice as long as it takes, at most */
}

/* Does the wall that it has just come down end below it, so that pushing on against it leads round the end and on
 * along what is above it there? (side is where the wall is.) */
static int ends_below(struct Hero* h, int side){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int sense = h->nx > 0 ? 1 : -1;    /* down this wall */
  int way = 1;
  if (h->came <= 0) return 0;
  for (int n = 1; n <= UNDER_NEAR; n++){
    way = pace_on(&x, &y, way, sense);
    if (way < 0 || way == 3) return 0;
    if (way == (side > 0 ? 0 : 2)) return 1;
  }
  return 0;
}

/* Does what it stands on end just ahead on that side? */
#define BRINK 7                      /* cells */
static int brink(struct Hero* h, int side){
  int x = (h->x >> 8) + side * BRINK;
  int y = h->y >> 8;
  for (int j = -4; j <= 14; j += 3) if (IS_FIRM(CELL_MAT(world_at(x, y + j)))) return 0;
  return 1;
}

/* Is it a wall of wood on fire that stands in its way on that side? Whoever pushes against that means to go through as
 * soon as it falls, and not up on what is about to be gone. Moss that burns on the ground is no wall, ashes at its
 * foot do not count, and once there is a hole to go through nobody waits for what burns above it. */
#define PUSHES 8                     /* cells to what it pushes against */
#define WALL_FROM 8                  /* and so high it has to be at least */
static int burns_ahead(struct Hero* h, int side){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int burns = 0;                     /* 1 in its way, 2 higher up */
  for (int up = 0; up <= WALL_FROM + 4; up += 4){
    for (int d = 3; d <= PUSHES; d++){
      int mat = CELL_MAT(world_at(x + side * d, y - up));
      if (mat < LOOSE_END) continue;
      if (mat != BURNING) return 0;
      burns |= up >= WALL_FROM ? 2 : 1;
      break;
    }
  }
  return burns == 3;
}

/* Does it hang in the corner below a ceiling, with a wall close by on that side that is there to stay? One that burns
 * is pushed against, so that it falls. */
#define CORNER 20                    /* cells: so far from the wall it stops that has run up it and round the corner */
static int cornered(struct Hero* h, int side){
  if (h->ny <= 100 || !side) return 0;
  for (int d = 2; d <= CORNER; d++){
    int mat = CELL_MAT(world_at((h->x >> 8) + side * d, h->y >> 8));
    if (IS_FIRM(mat)) return mat != BURNING;
  }
  return 0;
}

/* On into the air where the keys point, as fast as it has been running. Returns 0, for choose_way. */
static int fly_off(struct Hero* h, struct Pad* pad){
  let_go(h, pad->x * num_abs(h->run), pad->y * num_abs(h->run), LEAPT);
  h->may_leap = 7;
  return 0;
}

/* Choose the way along the surface from the keys: a sense of rotation, + is (-ny, nx).
 * Holding the keys keeps it, so that who holds "right" on the floor runs up the wall it
 * comes to; and whoever pushes against a wall climbs it. As soon as the way does not lead
 * where the keys point any more, it depends on where it is. On top of something it stops:
 * "up" ends on top of a wall, unless another one close by leads on. An edge that it comes
 * to from below it climbs over (`rounds`), whichever of the keys that brought it there is
 * held, until it stands on top. "Up" alone finds the way there by itself, along ceilings
 * and round whatever hangs from them; pushing on against the wall below a ceiling leads
 * only to an end close by. At any other edge it goes where they point, into the air:
 * "right" runs off a ledge, and only with "down" does it go round it. The end of a board
 * is so thin that it is below it before its feet have noticed: there it flies off all
 * the same. "Down" alone, held for a moment on top of something, leads over an edge
 * close by, and from there down the wall, or off the end of a board (`drops`). Whoever
 * has come down a wall and pushes against it near its lower end goes round that. Where it
 * stops on purpose, on top of what it has climbed or before a wall that does not bear
 * it, it `halts`: only other keys move it again, and see hold for any other stop.
 * Returns 0 when it is off the surface. */
static int choose_way(struct Hero* h, struct Pad* pad){
  int tx = -h->ny;
  int ty = h->nx;
  int want = pad->x * tx + pad->y * ty;
  int away = pad->x * h->nx + pad->y * h->ny;
  int side = tx * h->sense > 0 ? 1 : -1;
  int up = h->nx < 0 ? 1 : -1;       /* the sense that leads up a wall */
  int climbs = h->ny > -150 && h->ny < 200 && away < -150;
  int changed = pad->x != h->pad_x || pad->y != h->pad_y;
  h->pad_x = pad->x;
  h->pad_y = pad->y;
  h->topped = h->ny < -150 ? TOPPED : num_max(h->topped - 1, 0);
  int waits = h->idle > IDLE;        /* it is at rest although the keys are held */
  h->downs = h->ny < SLIP_FROM && pad->y > 0 && !pad->x && !pad->fire && !pad->brace && !h->sense && !h->run && h->wet < 5 ? h->downs + 1 : 0;
  if (h->drops) h->drops--;
  if (changed || pad->fire || pad->brace || (h->ny > -150 && h->sense * ty > 90 && num_abs((h->x >> 8) - h->drop_x) <= DROP_NEAR)) h->drops = 0;
  if (h->downs == DOWN_HELD) go_down(h);
  if ((pad->x == 0 && pad->y == 0) || pad->brace){
    h->sense = 0;
    if (pad->brace) h->pad_x = 9;    /* who has aimed to one side and lets go of that key alone means to go there */
  } else if (changed){
    h->sense = want > 90 ? 1 : want < -90 ? -1 : climbs ? up : 0;
    h->rounds = 0;
    h->across = 0;
    h->halts = 0;
    if (climbs && want <= 90 && want >= -90 && pad->x && ends_below(h, pad->x)){
      h->sense = -up;
      h->rounds = 1;
    }
    if (pad->y < 0 && !pad->x && (h->sense == 0 && h->ny > 200 || waits && h->ny > -150)){
      /* Up, from under a ceiling: the shorter way, but rather the one it looks along. */
      int ahead = way_up(h, h->facing);
      int behind = way_up(h, -h->facing);
      if (ahead && (!behind || ahead <= behind + PACES_AHEAD)) h->sense = h->facing;
      else if (behind) h->sense = -h->facing;
      h->rounds = h->sense != 0;
    }
  } else if (h->sense == 0 || h->drops) return 1;
  else if (h->sense * want > 90 || (climbs && h->sense == up)){
    h->rounds = 0;
    h->across = 0;
  } else if (h->rounds){
    if (h->ny < ON_TOP || (h->ny < -100 && h->sense * ty > 0)){
      h->sense = 0;
      h->halts = 1;
    }
  } else if (h->ny < -150){
    if (pad->x || pad->y > 0 || !wall_near(h, side)){
      h->sense = 0;
      h->halts = !pad->x || pad->y < 0;
    }
  } else if (h->ny > 0 && h->topped && pad->x && pad->y <= 0) return fly_off(h, pad);
  else if (h->ny > 100 && pad->y <= 0 && (pad->y && !pad->x ? way_up(h, h->sense) : edge_near(h, side))) h->rounds = 1;
  else if (h->ny > -150 && h->sense * ty < -90 && away > 90) h->rounds = 1;
  else if (h->ny > -150 && away > num_abs(want)){
    if (++h->across > ROUND) return fly_off(h, pad);
  } else if (h->sense * want < -130 || (h->ny > 200 && away < -200) || ++h->across > ACROSS) h->sense = 0;
  return 1;
}

/* Running along a surface. */
static void hold(struct Hero* h, struct Pad* pad){
  struct Grip g;
  int away = pad->x * h->nx + pad->y * h->ny;
  int fastest = RUN * (100 - h->slow) / 100;
  if (h->ny > -150) fastest += fastest * h->quick / 100;
  if (h->wet > 4) fastest = fastest * 3 / 4;
  /* If the ground changes under it while it rests (a wall it leant on burns away), the
   * keys count anew. */
  h->rest = h->sense || h->run ? 0 : h->rest + 1;
  if (h->rest < SETTLED){
    h->rest_nx = h->nx;
    h->rest_ny = h->ny;
  } else if (h->nx * h->rest_nx + h->ny * h->rest_ny < SAME_GROUND){
    h->pad_x = 9;
    h->rest = 0;
  }
  /* Nor does a key that is held ever go dead: whoever slid down a wall he had leapt at, or was led astray by one that
   * was falling to ashes, sets out again where the key points, or up the wall that it pushes against. Only in a corner
   * it has nowhere to go while that wall stands. */
  int along = pad->y * h->nx - pad->x * h->ny;
  int under = pad->y < 0 && !pad->x && h->ny > -150;         /* up: wherever choose_way finds a way out from below it */
  int leads = num_abs(along) > 90 || (h->ny > -150 && h->ny < 200 && away < -150) || under;
  h->idle = h->sense || h->run || h->halts || pad->brace || !leads || cornered(h, pad->x) ? 0 : h->idle + 1;
  if (h->idle > IDLE) h->pad_x = 9;
  if (!choose_way(h, pad)) return;
  if (under && h->idle > IDLE) h->idle = 0;                  /* it is looked for only now and then */
  /* Who spits down from the edge of something with the keys means to stay up there. */
  if (h->sense && pad->aims && pad->y > 0 && h->ny < -200 && brink(h, h->sense)){
    h->sense = 0;
    h->run = 0;
  }
  /* Leaning away from a wall or a ceiling for a moment lets go of it, also where it
   * meets the ground and the back points up a little, and under water from the ground as
   * well: up swims up. Not while spitting, because the same keys aim. */
  int grounded = h->ny < -150 && (h->wet < 5 || pad->y >= 0);
  if (h->sense || h->run || pad->brace || pad->fire || grounded || away < 200) h->lean = 0;
  else if (++h->lean > (h->wet > 4 ? LEAN_WET : LEAN)){
    let_go(h, pad->x * 380, pad->y * 200, 8);
    h->may_leap = 7;
    h->lean = 0;
    return;
  }
  /* At rest it looks where the key points, also where that leads no farther. */
  if (h->sense) h->facing = h->sense;
  else if (!h->run && !pad->brace && num_abs(along) > 90) h->facing = along > 0 ? 1 : -1;
  h->run = num_toward(h->run, h->sense * fastest, h->sense ? RUN_GAIN : RUN_GAIN + 30);
  if (h->sense && h->ny < -200 && !pad->y && burns_ahead(h, h->sense)) h->run = 0;

  int steps = num_abs(h->run) > 300 ? 2 : 1;
  for (int i = 0; i < steps; i++){
    int was_x = h->x;
    int was_y = h->y;
    h->x += (-h->ny * h->run >> 8) / steps;
    h->y += (h->nx * h->run >> 8) / steps;
    if (stay_out(h, was_x, was_y)) h->run = 0;
    grip_feel(&g, h->x, h->y, h->nx, h->ny);
    if (g.near >= GRIP_NONE){
      let_go(h, -h->ny * h->run >> 8, h->nx * h->run >> 8, 0);
      h->may_leap = 7;
      return;
    }
    /* On the floor of a low tunnel the roof may be what it feels: that is
     * nothing it would have to hold on to. */
    int roof = h->ny <= SLIP_FROM && g.ny >= -SLIP_FROM;
    if (!roof && slips(h, &g)){
      /* Where it is, nothing holds it any more: it falls. Where it was going,
       * nothing would. Over an edge, whose far face looks the way it runs, it
       * runs on into the air, as it would let go of an edge that bears it;
       * down a wall it goes on as well, without a hold, because nobody climbs
       * down to stay above the place where the wall stops bearing;
       * before a wall it stays, until the keys say something else. */
      if (h->x == was_x && h->y == was_y){
        let_go(h, g.nx * 90 >> 8, 0, 3);
        return;
      }
      if ((g.ny * h->nx - g.nx * h->ny) * (h->run >> 4) > 0){
        let_go(h, -h->ny * h->run >> 8, h->nx * h->run >> 8, 0);
        h->may_leap = 7;
        return;
      }
      if (h->ny > SLIP_FROM && h->y > was_y){
        let_go(h, -h->ny * h->run >> 8, h->nx * h->run >> 8, 0);
        return;
      }
      h->x = was_x;
      h->y = was_y;
      h->run = 0;
      h->sense = 0;
      h->halts = 1;
      break;
    }
    settle(h, &g, 1);
    int lift = num_clamp(RIDE - g.near, -300, 500);
    int up_x = h->x + (h->nx * lift >> 9);
    int up_y = h->y + (h->ny * lift >> 9);
    /* Under something that hangs low it goes with its belly on the ground. */
    if (grip_firm(h->x, h->y) || !grip_firm(up_x, up_y)){
      h->x = up_x;
      h->y = up_y;
    }
  }
  h->vx = -h->ny * h->run >> 8;
  h->vy = h->nx * h->run >> 8;
  if (h->ny < -150) h->came = 0;
  else if (num_abs(h->vy) > 100) h->came = h->vy > 0 ? 1 : -1;
  if (h->want_leap) leap(h, pad);
}

/* Is there a fire below that warms the air? */
static int feel_updraft(struct Hero* h){
  int x = (h->x >> 8) - 4 + h->age % 3 * 4;
  int y = h->y >> 8;
  for (int i = 4; i < UPDRAFT; i += 2){
    int mat = CELL_MAT(world_at(x, y + i));
    if (mat == FLAME || mat == BURNING || mat == COKE || mat == LAVA || mat == HOTMETAL) return 1;
    if (mat >= GAS_END) return 0;
  }
  return 0;
}

/* Whoever leaps past the edge of something above and would only just catch it is
 * moved aside, the way it is going, instead of ending up below it. Returns whether
 * there is such an edge. */
static int past_lip(struct Hero* h, struct Pad* pad){
  int x = h->x >> 8;
  int y = h->y >> 8;
  for (int k = 1; k <= LIP; k++){
    for (int side = -1; side <= 1; side += 2){
      if (pad->x * side < 0) continue;
      int open = 1;
      for (int i = -4; i <= 4 && open; i += 2)
        for (int j = -2; j <= 14 && open; j += 2) if (IS_FIRM(CELL_MAT(world_at(x + side * k + i, y - j)))) open = 0;
      if (!open) continue;
      h->x += side * num_min(k, 2) << 8;
      return 1;
    }
  }
  return 0;
}

/* Through the air. */
static void fly(struct Hero* h, struct Pad* pad){
  struct Grip g;
  if (h->may_leap && h->want_leap){
    leap(h, pad);
    return;
  }
  if (h->want_leap == 7 && h->puffs_left > 0 && !h->ignore){
    /* Again, off nothing but steam. */
    h->puffs_left--;
    h->want_leap = 0;
    h->vy = -LEAP * (92 + h->lift) / 100;
    if (pad->x) h->vx = pad->x * num_max(num_abs(h->vx), AIR_RUN * 3 / 4);
    h->did |= DID_PUFF;
    h->sailing = 0;
  }
  if (h->may_leap) h->may_leap--;
  int fastest = AIR_RUN * (100 - h->slow) / 100;
  /* Whoever is faster than it could run keeps that for a while. */
  int gain = num_abs(h->vx) > fastest && h->vx * pad->x > 0 ? 10 : AIR_GAIN;
  if (pad->x) h->vx = num_toward(h->vx, pad->x * fastest, gain);
  else h->vx = num_toward(h->vx, 0, AIR_GAIN / 4);
  if (h->vy < 0 && !pad->jump_held && !h->ignore) h->vy += GRAVITY * 2;
  h->vy = num_min(h->vy + GRAVITY, FALL_FASTEST);
  if (h->updraft) h->updraft--;
  if (h->sails && pad->jump_held && (h->vy > SAIL_FALL || h->sailing)){
    if (h->age % 2 == 0 && feel_updraft(h)) h->updraft = 9;
    h->sailing++;
    if (h->updraft) h->vy = num_toward(h->vy, -SAIL_RISE, GRAVITY * 2 + 20);
    else if (h->vy > SAIL_FALL) h->vy = num_toward(h->vy, SAIL_FALL, GRAVITY * 3);
  } else h->sailing = 0;
  int speed = num_max(num_abs(h->vx), num_abs(h->vy));
  int steps = (speed >> 9) + 1;
  for (int i = 0; i < steps; i++){
    h->x += h->vx / steps;
    h->y += h->vy / steps;
    grip_feel(&g, h->x, h->y, 0, 0);
    if (g.near < GRIP_NONE){
      if (h->vy < -300 && g.ny > 100 && g.near < RIDE + 400 && past_lip(h, pad)) continue;
      int toward = h->vx * g.nx + h->vy * g.ny;
      int other = g.nx * h->leapt_nx + g.ny * h->leapt_ny < 32000 && h->ignore <= LEAPT - CLEAR;
      if (g.near < RIDE + 200 && toward < 0 && (!h->ignore || other) && !slips(h, &g)){
        take_hold(h, &g);
        return;
      }
      if (g.near < 700){
        /* Too close: pushed out, whatever it wants. */
        h->x += g.nx * (700 - g.near) >> 8;
        h->y += g.ny * (700 - g.near) >> 8;
      }
    }
  }
  /* The back turns up again in the air. */
  if (h->ny > -250){
    int nx = num_toward(h->nx, 0, 14);
    int ny = num_toward(h->ny, -256, 14);
    int l = num_length(nx, ny);
    if (l > 16){
      h->nx = nx * 256 / l;
      h->ny = ny * 256 / l;
    } else h->nx = 256;
  }
  if (h->vx) h->facing = h->vx * -h->ny + h->vy * h->nx > 0 ? 1 : -1;
}

/* In a liquid. */
static void swim(struct Hero* h, struct Pad* pad){
  struct Grip g;
  int fastest = SWIM * (100 - h->slow) / 100;
  if (h->in == LAVA || h->in == TAR) fastest /= 2;
  int diagonal = pad->x && pad->y ? 181 : 256;
  h->puffs_left = h->puffs;
  h->air_dash = 1;
  h->sailing = 0;
  h->vx = num_toward(h->vx, pad->x * fastest * diagonal >> 8, SWIM_GAIN);
  h->vy = num_toward(h->vy, pad->y ? pad->y * fastest * diagonal >> 8 : -50, SWIM_GAIN);
  if (h->want_leap){
    /* Out of it, if the surface is close; otherwise a stroke upwards. */
    int free = CELL_MAT(world_at(h->x >> 8, (h->y >> 8) - 9)) < GAS_END;
    h->vy = free ? -LEAP * (100 + h->lift) / 100 : -SWIM * 5 / 4;
    h->want_leap = 0;
    h->did |= DID_LEAP;
    if (free) h->ignore = 4;
  }
  h->x += h->vx;
  h->y += h->vy;
  grip_feel(&g, h->x, h->y, 0, 0);
  /* It swims along what it touches, and holds on to it only if it keeps pushing. */
  if (g.near < RIDE && (pad->x || pad->y) && pad->x * g.nx + pad->y * g.ny < -60 && !h->ignore) h->pushed++;
  else h->pushed = 0;
  if (h->pushed > PUSH_WET && !slips(h, &g)){
    h->pushed = 0;
    take_hold(h, &g);
    return;
  }
  if (g.near < 800){
    h->x += g.nx * (800 - g.near) >> 9;
    h->y += g.ny * (800 - g.near) >> 9;
  }
  /* The body lies along the way it swims, with the back up. */
  int l = num_length(h->vx, h->vy);
  if (l > 100){
    int s = h->vx < -40 || (h->vx <= 40 && h->facing < 0) ? -1 : 1;
    int nx = h->nx * 7 + h->vy * s * 256 / l;
    int ny = h->ny * 7 - h->vx * s * 256 / l;
    int k = num_length(nx, ny);
    h->facing = s;
    if (k > 100){
      h->nx = nx * 256 / k;
      h->ny = ny * 256 / k;
    }
  }
}

/* Is there nothing around it that would stop a dash? */
static int goes_through(struct Hero* h){
  for (int j = -3; j <= 3; j += 3)
    for (int i = -3; i <= 3; i += 3) if (!gives_way(h, CELL_MAT(world_at((h->x >> 8) + i, (h->y >> 8) + j)))) return 0;
  return 1;
}

/* Is something close by that a dash digs through? Then what has ended this one is only the edge of that. */
static int digs_beside(struct Hero* h){
  for (int j = -6; j <= 6; j += 3)
    for (int i = -6; i <= 6; i += 3){
      int mat = CELL_MAT(world_at((h->x >> 8) + i, (h->y >> 8) + j));
      if (IS_FIRM(mat) && gives_way(h, mat)) return 1;
    }
  return 0;
}

/* Would it get into soft ground with a dash from there, as wide as goes_through wants it? (dx, dy) is the way of the dash,
 * of length 256. */
static int digs_from(struct Hero* h, int x, int y, int dx, int dy){
  int firm = 0;
  if (is_stuck(h, x, y)) return 0;
  for (int i = -4; i <= 4; i += 2){
    int mat = CELL_MAT(world_at((x + dx * 8 - dy * i) >> 8, (y + dy * 8 + dx * i) >> 8));
    if (!gives_way(h, mat)) return 0;
    firm |= IS_FIRM(mat);
  }
  return firm;
}

/* It has dashed against something that does not give way. Does what it can dig through begin a little to one side? Moves
 * it there by a cell or a few, and returns whether it did. */
static int dig_aside(struct Hero* h){
  int l = num_length(h->dash_x, h->dash_y);
  if (!h->burrows || !l) return 0;
  int dx = h->dash_x * 256 / l;
  int dy = h->dash_y * 256 / l;
  for (int d = 1; d <= DIG_ASIDE; d++){
    for (int side = -1; side <= 1; side += 2){
      if (!digs_from(h, h->x - dy * side * d, h->y + dx * side * d, dx, dy)) continue;
      h->x -= dy * side * num_min(d, 3);
      h->y += dx * side * num_min(d, 3);
      return 1;
    }
  }
  return 0;
}

/* It has dashed against something that gives no hold. If the dash has only just begun and meets that surface at a
 * slant, it was not meant to go into it: whoever keeps close to a wall of ice holds the key towards it, and presses up
 * as well to dash up along it. Then the dash goes on along the surface with the speed it has. One that meets the
 * surface squarely, or only after a flight, ends there as it would on rock: so this reaches nothing that a dash
 * straight along the surface, begun at it, would not reach. Turns the dash and returns whether it did. */
#define GLANCE_FROM 230              /* of 256: a dash that goes into a surface more squarely than this does not glance */
#define GLANCE_TICKS 3               /* ticks from its beginning in which a dash still turns: about its own length of flight */
static int glances(struct Hero* h, struct Grip* g){
  int speed = num_length(h->dash_x, h->dash_y);
  if (h->dash < DASH_TICKS - GLANCE_TICKS || !speed) return 0;
  if (-(h->dash_x * g->nx + h->dash_y * g->ny) > speed * GLANCE_FROM || !slips(h, g)) return 0;
  int along = h->dash_y * g->nx - h->dash_x * g->ny < 0 ? -1 : 1;
  h->dash_x = -g->ny * along * speed >> 8;
  h->dash_y = g->nx * along * speed >> 8;
  return 1;
}

/* Is it digging, and is there nothing left ahead of it but a thin crust that it can dig through as well? A dash does not
 * end in that: it breaks out into the open. */
static int breaks_out(struct Hero* h){
  int l = num_length(h->dash_x, h->dash_y);
  if (!h->burrows || !h->digs || !l || h->dash_rest < DASH_REST - DASH_TICKS - CRUST_TICKS) return 0;
  int dx = h->dash_x * 256 / l;
  int dy = h->dash_y * 256 / l;
  for (int d = 4; d <= CRUST; d += 2){
    int open = 1;
    for (int i = -4; i <= 4; i += 4){
      int mat = CELL_MAT(world_at((h->x + dx * d - dy * i) >> 8, (h->y + dy * d + dx * i) >> 8));
      if (!gives_way(h, mat)) return 0;
      if (IS_FIRM(mat)) open = 0;
    }
    if (open) return 1;
  }
  return 0;
}

/* A tick of it, in four steps so that nothing thin is missed. It ends at what does not give way, unless it glances. */
static void dash(struct Hero* h){
  struct Grip g;
  h->dash--;
  for (int i = 0; i < 4; i++){
    int was_x = h->x;
    int was_y = h->y;
    h->x += h->dash_x / 4;
    h->y += h->dash_y / 4;
    grip_feel(&g, h->x, h->y, 0, 0);
    if (g.near >= 800){
      /* Grains on their way down are not felt, but keep_out counts them as
       * firm and would end a dash in the rubble it has just dug: it goes
       * through them as through earth. */
      if (grip_firm(h->x, h->y)) h->did |= DID_DIG;
      continue;
    }
    if (goes_through(h)){
      h->did |= DID_DIG;
      continue;
    }
    h->x += g.nx * (800 - g.near) >> 8;
    h->y += g.ny * (800 - g.near) >> 8;
    /* Straight into it: the dash is over. If it has only just begun, it was meant to go in there. */
    if (h->dash_x * g.nx + h->dash_y * g.ny < -DASH * 180 && !dig_aside(h) && !glances(h, &g)){
      if (h->burrows && h->dash >= DASH_TICKS - 3 && !digs_beside(h)) h->did |= DID_BUMP;
      h->dash = 0;
    }
    if (stay_out(h, was_x, was_y)) h->dash = 0;
  }
  h->vx = h->dash_x;
  h->vy = h->dash_y;
  if (h->did & DID_DIG) h->digs = DIG_LASTS;
  if (h->dash == 0 && breaks_out(h)) h->dash = 1;
  if (h->dash == 0){
    h->vx = h->dash_x / 3;
    h->vy = h->dash_y / 3;
    grip_feel(&g, h->x, h->y, 0, 0);
    if (g.near < RIDE + 400 && !slips(h, &g)){
      take_hold(h, &g);
      h->came = h->dash_y > 0;
    } else let_go(h, h->vx, h->vy, 0);
  }
}

/* In the direction of the keys, or along the ground where he looks. */
static void begin_dash(struct Hero* h, struct Pad* pad){
  int dx = pad->x;
  int dy = pad->y;
  if (dx == 0 && dy == 0){
    dx = -h->ny * h->facing;
    dy = h->nx * h->facing;
  }
  int l = num_length(dx * 128, dy * 128);
  int speed = DASH * (100 - h->slow / 2) / 100;
  h->dash_x = dx * 128 * speed / l;
  h->dash_y = dy * 128 * speed / l;
  h->did |= DID_DASH;
  h->sailing = 0;
  h->dash = DASH_TICKS;
  h->dash_rest = DASH_REST;
  h->air_dash--;
  h->digs = 0;
  h->facing = h->dash_x * -h->ny + h->dash_y * h->nx >= 0 ? 1 : -1;
  h->mode = HERO_FLIES;
}

/* Where a leg would like to stand: under its hip, ahead by half a stride. */
static void footing(struct Hero* h, int leg, int* x, int* y){
  int nx;
  int ny;
  hero_spine(h, leg & 1 ? 11 : 1, x, y, &nx, &ny);
  int ahead = h->facing * (leg & 2 ? 2 : 3) * 256 + h->run * 3;
  if (h->mode != HERO_HOLDS){
    /* In the air they trail a little. */
    *x += (-nx * 600 >> 8) - h->vx;
    *y += (-ny * 600 >> 8) - h->vy;
    return;
  }
  int tx = -ny * ahead >> 8;
  int ty = nx * ahead >> 8;
  int d = grip_ray(*x + tx, *y + ty, -nx, -ny, 10);
  if (d < 256) d = d < 0 ? RIDE : 256;
  *x += tx + (-nx * (d - 128) >> 8);
  *y += ty + (-ny * (d - 128) >> 8);
}

#define STEP_TICKS 5
#define STRIDE 1500

static void walk(struct Hero* h){
  /* Legs step in pairs, the near front one with the far hind one. */
  int stepping = 0;
  for (int i = 0; i < LEGS; i++) if (h->legs[i].step) stepping |= 1 << (i == 0 || i == 3);
  for (int i = 0; i < LEGS; i++){
    struct Leg* l = &h->legs[i];
    int x;
    int y;
    footing(h, i, &x, &y);
    if (h->mode != HERO_HOLDS){
      l->x += (x - l->x) / 3;
      l->y += (y - l->y) / 3;
      l->step = 0;
      continue;
    }
    int pair = i == 0 || i == 3;
    int off = num_max(num_abs(x - l->x), num_abs(y - l->y));
    if (l->step == 0 && (off > 2600 || (off > (h->run ? STRIDE : 700) && !(stepping & 1 << !pair)))){
      l->step = STEP_TICKS;
      l->from_x = l->x;
      l->from_y = l->y;
    }
    if (l->step){
      l->step--;
      if (l->step == 0) h->did |= DID_STEP;
      int k = STEP_TICKS - l->step;
      int lift = l->step * k * 120;
      l->x = l->from_x + (x - l->from_x) * k / STEP_TICKS + (h->nx * lift >> 8);
      l->y = l->from_y + (y - l->from_y) * k / STEP_TICKS + (h->ny * lift >> 8);
    }
  }
}

/* Feel how much of a liquid there is around the chest. */
static void soak(struct Hero* h){
  int x = h->x >> 8;
  int y = h->y >> 8;
  int was = h->wet;
  h->wet = 0;
  for (int i = -1; i <= 1; i++){
    for (int j = -1; j <= 1; j++){
      int mat = CELL_MAT(world_at(x + i * 3, y + j * 3));
      if (!IS_LIQUID(mat)) continue;
      h->wet++;
      h->in = mat;
    }
  }
  if ((was < 5) != (h->wet < 5)) h->did |= DID_SPLASH;
}

/* The closest place around (x, y) with room for a chest, in cells away from it.
 * Returns 0 if there is none within reach. */
#define WAY_OUT 40
static int way_out(int x, int y, int* dx, int* dy){
  for (int r = 1; r <= WAY_OUT; r++){
    for (int a = 0; a < 1024; a += 64){
      int ox = num_cos(a) * r >> 12;
      int oy = num_sin(a) * r >> 12;
      int px = x + (ox << 8);
      int py = y + (oy << 8);
      if (grip_firm(px, py) || grip_firm(px - 512, py) || grip_firm(px + 512, py) || grip_firm(px, py - 512) || grip_firm(px, py + 512)) continue;
      *dx = ox;
      *dy = oy;
      return 1;
    }
  }
  return 0;
}

/* In a narrow corner the wrong side of a wall may be felt, and things fall on
 * who stands below them. But the chest never goes into what is firm: (x, y) is
 * where it was before this tick, and there it stays, and feels afresh which way
 * is out. If that place is firm too by now, it works its way out of there. */
static void keep_out(struct Hero* h, int x, int y){
  struct Grip g;
  if (!grip_firm(h->x, h->y)){
    h->buried = 0;
    return;
  }
  if (h->did & DID_DIG) return;                            /* it opens a way for itself */
  if (is_crumb(h)){
    h->did |= DID_CRUMB;
    return;
  }
  if (!grip_firm(x, y)){
    h->x = x;
    h->y = y;
    h->run = 0;
    h->sense = 0;
    h->dash = 0;
    grip_feel(&g, x, y, 0, 0);
    if (g.near < RIDE + 400 && !slips(h, &g)){
      int did = h->did;
      int came = h->came;
      h->vx = 0;
      h->vy = 0;
      take_hold(h, &g);
      h->did = did;                                        /* that is no landing */
      h->came = came;
    } else let_go(h, 0, 0, 0);
    return;
  }
  /* What it has dug is only open in the next tick or two. */
  if (++h->buried < 4) return;
  int dx;
  int dy;
  if (!way_out(h->x, h->y, &dx, &dy)) return;
  int far = num_max(num_abs(dx), num_abs(dy));
  h->x += dx * 768 / far;
  h->y += dy * 768 / far;
  h->run = 0;
  h->dash = 0;
  let_go(h, 0, 0, 2);
}

/* The nearest place with room for its chest that open cells lead to from (x, y), in cells: into x and y. Returns 0 if
 * there is none within ROOM_REACH. */
#define ROOM_REACH 15
#define ROOM_SHIFT 5                 /* they are looked for in a square of 32 x 32 cells */
#define ROOM_W (1 << ROOM_SHIFT)
static int find_room(int* x, int* y){
  static unsigned char seen[1024];   /* ROOM_W x ROOM_W */
  static short reached[1024];        /* the cells reached, the nearest first */
  short* line = reached;             /* by its address, see NUMBERLESS in the Makefile */
  int left = *x - ROOM_REACH;
  int top = *y - ROOM_REACH;
  int count = 1;
  for (int i = 0; i < ROOM_W * ROOM_W; i++) seen[i] = 0;
  line[0] = (ROOM_REACH << ROOM_SHIFT) + ROOM_REACH;
  seen[line[0]] = 1;
  for (int n = 0; n < count; n++){
    int i = line[n] & (ROOM_W - 1);
    int j = line[n] >> ROOM_SHIFT;
    if (has_room(left + i, top + j)){
      *x = left + i;
      *y = top + j;
      return 1;
    }
    for (int b = num_max(j - 1, 0); b <= num_min(j + 1, ROOM_W - 1); b++){
      for (int a = num_max(i - 1, 0); a <= num_min(i + 1, ROOM_W - 1); a++){
        int to = (b << ROOM_SHIFT) + a;
        if (seen[to]) continue;
        seen[to] = 1;
        if (!IS_FIRM(CELL_MAT(world_at(left + a, top + b)))) line[count++] = to;
      }
    }
  }
  return 0;
}

/* Where a blast has left a crack, or iron has melted and set, there may be no room for it: what it holds on to and what
 * is in its way are so close together that every step is taken back. Whoever tries for some ticks to get out of there
 * is put into the nearest place with room that is open to it; and if there is none, what is around it has to break. */
static void work_free(struct Hero* h, struct Pad* pad){
  int x = h->x >> 8;
  int y = h->y >> 8;
  if (has_room(x, y) || num_abs(x - h->caught_x) > 2 || num_abs(y - h->caught_y) > 2){
    h->caught = 0;
    h->caught_x = x;
    h->caught_y = y;
    return;
  }
  if (!pad->x && !pad->y && !pad->jump_held && !pad->dash) return;
  if (++h->caught < CAUGHT) return;
  h->caught = 0;
  if (!find_room(&x, &y)){
    h->did |= DID_CAUGHT;
    return;
  }
  h->x = (x << 8) + 128;
  h->y = (y << 8) + 128;
  h->run = 0;
  h->dash = 0;
  let_go(h, 0, 0, 2);
}

void hero_mouth(struct Hero* h, int* x, int* y){
  int a = h->aim_time ? h->aim : h->look;
  int fx = num_cos(a) >> 4;
  int fy = num_sin(a) >> 4;
  *x = h->x + (num_cos(h->look) >> 4) * 4 + fy * h->facing + fx * 5;
  *y = h->y + (num_sin(h->look) >> 4) * 4 - fx * h->facing + fy * 5;
}

void hero_tick(struct Hero* h, struct Pad* pad){
  int was_x = h->x;
  int was_y = h->y;
  struct Pad wet_pad;
  h->age++;
  h->did = 0;
  soak(h);
  /* Under water the leap held means up as well: that is what one holds down who wants to get out of it. */
  if (h->wet > 4 && pad->jump_held && !pad->y){
    wet_pad = *pad;
    wet_pad.y = -1;
    pad = &wet_pad;
  }
  if (pad->jump) h->want_leap = 7;
  else if (h->want_leap) h->want_leap--;
  if (h->ignore) h->ignore--;
  if (h->digs) h->digs--;
  if (h->dash_rest) h->dash_rest--;
  if (pad->dash) h->want_dash = DASH_KEPT;
  if (h->want_dash && !h->dash_rest && (h->mode == HERO_HOLDS || h->air_dash > 0)){
    h->want_dash = 0;
    begin_dash(h, pad);
  } else if (h->want_dash && --h->want_dash == 0) h->did |= DID_FAIL;
  if (h->mode == HERO_FLIES && h->wet > 5) h->mode = HERO_SWIMS;
  if (h->mode == HERO_SWIMS && h->wet < 3) h->mode = HERO_FLIES;
  if (h->dash) dash(h);
  else if (h->mode == HERO_HOLDS) hold(h, pad);
  else if (h->mode == HERO_SWIMS) swim(h, pad);
  else fly(h, pad);
  keep_out(h, was_x, was_y);
  work_free(h, pad);
  leave_trail(h);
  lie_down(h);
  walk(h);
  /* The head looks where it goes, or wherever the keys point. */
  int tx = -h->ny * h->facing;
  int ty = h->nx * h->facing;
  int goal = num_angle(tx, ty);
  if (h->mode != HERO_HOLDS && (h->vx || h->vy)) goal = num_angle(h->vx, h->vy);
  else if ((pad->x || pad->y) && pad->x * tx + pad->y * ty > -60) goal += num_turn(goal, num_angle(pad->x, pad->y)) / 3;
  if (h->aim_time){
    h->aim_time--;
    goal = h->aim;
  }
  int turn = num_turn(h->look, goal);
  h->look = (h->look + num_clamp(h->aim_time ? turn / 2 : turn / 3, -120, 120)) & 1023;
  h->mouth = num_toward(h->mouth, pad->fire ? 256 : 0, 40);
  if (h->blink) h->blink--;
  else if (num_random(200) == 0) h->blink = 7;
}

void hero_follow(struct Hero* h, int x, int y, int nx, int ny){
  h->age++;
  h->did = 0;
  h->x = x;
  h->y = y;
  h->nx = nx;
  h->ny = ny;
  leave_trail(h);
  walk(h);
}

/* ---- Looks ---- */

/* Creature colours of its own: 0-7 skin from dark to light, 8-15 fire from
 * dull to white in the hue it burns with, 16 eye, 17 pupil, 18-23 throat. */
#define SKIN_BODY 0
#define SKIN_FIRE 8
#define SKIN_EYE 16
#define SKIN_PUPIL 17
#define SKIN_THROAT 18

static unsigned char fire_rgb[24] = {
  255, 116, 26,   50, 255, 116,   255, 34, 48,   255, 206, 34,
  186, 72, 255,   255, 246, 236,  120, 220, 255,  52, 84, 255
};

void hero_dress(int hue){
  int r = fire_rgb[hue * 3];
  int g = fire_rgb[hue * 3 + 1];
  int b = fire_rgb[hue * 3 + 2];
  unsigned** tones = &skin_tone;             /* by its address, see NUMBERLESS in the Makefile */
  unsigned* tone = *tones;
  for (int i = 0; i < 8; i++){
    int k = 40 + i * 32;                     /* .. 264 */
    int w = i > 4 ? (i - 4) * 50 : 0;        /* towards white */
    int k2 = num_min(k, 256);
    tone[SKIN_FIRE + i] = skin_mix(num_min(255, (r + (255 - r) * w / 256) * k2 >> 8), num_min(255, (g + (255 - g) * w / 256) * k2 >> 8),
                                   num_min(255, (b + (255 - b) * w / 256) * k2 >> 8), 1);
  }
  /* Black, or of gold if he has earned it. */
  int gold = wager_gold();
  for (int i = 0; i < 8; i++) tone[SKIN_BODY + i] = gold ? skin_mix(52 + i * 28, 30 + i * 21, 6 + i * 9, 0) : skin_mix(10 + i * 7, 10 + i * 6, 15 + i * 8, 0);
  tone[SKIN_EYE] = skin_mix(255, 236, 170, 1);
  tone[SKIN_PUPIL] = skin_mix(14, 8, 10, 0);
  for (int i = 0; i < 6; i++) tone[SKIN_THROAT + i] = skin_mix(90 + i * 26, 60 + i * 18, 44 + i * 12, 0);
}

/* Thickness along the body, 1/256 cells: from the shoulders to the tip of the
 * tail, one per cell. */
static short thick[SPINE] = {
  900, 930, 960, 980, 990, 1000, 1000, 990, 970, 950, 920, 890, 850, 800, 740, 680,
  630, 590, 550, 520, 490, 460, 430, 405, 380, 355, 330, 305, 280, 255, 230, 205, 180
};

/* Skin around the body, from the belly over the flank facing us to the back;
 * four rows that repeat along it: spots that glow, with dark between. */
static unsigned char pattern[8][8] = {
  {19, 18, 2, 1, 1, 2, 3, 2},
  {20, 18, 2, 10, 11, 2, 3, 2},
  {20, 19, 2, 11, 13, 10, 3, 2},
  {20, 19, 2, 10, 11, 2, 3, 2},
  {19, 18, 2, 1, 1, 2, 9, 3},
  {19, 18, 1, 1, 1, 9, 12, 9},
  {20, 18, 2, 1, 1, 2, 9, 3},
  {20, 19, 2, 1, 1, 2, 3, 2}
};

/* One of the colours above as h has it. */
static int tone_of(struct Hero* h, int c){
  if (!h->strips) return c;
  if (c >= SKIN_EYE) return h->body + c - 8;
  return c >= SKIN_FIRE ? h->fire + c - SKIN_FIRE : h->body + c;
}

/* Hip, knee and foot; the feet have been put down by hero_tick and stay where they are
 * while the body goes on. */
static void draw_leg(struct Hero* h, int leg){
  int hx;
  int hy;
  int nx;
  int ny;
  struct Leg* l = &h->legs[leg];
  hero_spine(h, leg & 1 ? 12 : 2, &hx, &hy, &nx, &ny);
  hx -= nx * 300 >> 8;
  hy -= ny * 300 >> 8;
  /* The knee sticks out backwards in front and forwards behind. */
  int bend = h->facing * (leg & 1 ? 420 : -420);
  int kx = (hx + l->x) / 2 + (-ny * bend >> 8) + (nx * 160 >> 8);
  int ky = (hy + l->y) / 2 + (nx * bend >> 8) + (ny * 160 >> 8);
  int colour = tone_of(h, SKIN_BODY + (leg & 2 ? 1 : 4));
  skin_limb(hx, hy, 380, kx, ky, 300, colour);
  skin_limb(kx, ky, 290, l->x, l->y, 220, colour);
  /* Toes. */
  int tx = -ny * h->facing;
  int ty = nx * h->facing;
  skin_limb(l->x, l->y, 200, l->x + tx * 2, l->y + ty * 2, 170, colour);
}

/* A thin edge of its own fire around all of it, so that something black is seen before
 * something black, and also where its light makes everything around it as bright as
 * itself. It is duller the less flame there is. */
#define RIM 270                      /* 1/256 cells: how far it shows */
static void rim(struct Hero* h, int* x, int* y){
  int colour = tone_of(h, SKIN_FIRE + num_clamp(h->flame * 3 >> 8, 2, 3));
  int fx = num_cos(h->look) >> 4;
  int fy = num_sin(h->look) >> 4;
  for (int i = 0; i < SPINE - 5; i += 2) skin_disc(DISC_EDGE, x[i], y[i], thick[i] + RIM, colour);
  int hx = x[0] + fx * 5 + fy * h->facing;
  int hy = y[0] + fy * 5 - fx * h->facing;
  skin_disc(DISC_EDGE, hx, hy, 880 + RIM, colour);
  skin_disc(DISC_EDGE, hx + fx * 5 / 2, hy + fy * 5 / 2, 640 + RIM, colour);
  skin_disc(DISC_EDGE, hx + fx * 5, hy + fy * 5, 470 + RIM, colour);
}

void hero_draw(struct Hero* h){
  int x[34];
  int y[34];
  int nx = 0;
  int ny = 0;
  int* layer = &skin_layer;                  /* by their addresses, see NUMBERLESS in the Makefile */
  int* most = &skin_most;
  skin_open();
  *most = 72;
  draw_leg(h, 2);
  draw_leg(h, 3);

  /* The spine, sunk towards the ground where it gets thinner. */
  for (int i = 0; i < SPINE; i++){
    hero_spine(h, i, &x[i], &y[i], &nx, &ny);
    int sway = num_sin(h->age * 14 - i * 40) * i >> 10;
    int sink = (h->mode == HERO_HOLDS && i > 6 ? (1000 - thick[i]) * num_min(i - 6, 8) / 8 : 0) - sway;
    x[i] -= nx * sink >> 8;
    y[i] -= ny * sink >> 8;
  }
  x[SPINE] = x[SPINE - 1];
  y[SPINE] = y[SPINE - 1];
  rim(h, x, y);
  *layer = 2;
  for (int i = SPINE - 1; i >= 0; i--){
    int a = num_max(i - 1, 0);
    int dx = x[a] - x[i + 1];
    int dy = y[a] - y[i + 1];
    if (!dx && !dy) continue;
    /* Rounded up: across a direction that is too long the slice would reach past its strip,
     * and where he is curled up tightly these places are next to each other. */
    int l = num_length(dx, dy) + 1;
    /* The strip begins at the belly: which side that is depends on the way it
     * faces. */
    int s = -h->facing;
    unsigned char* strip = pattern[(i + 5) & 7];
    if (h->strips) strip = h->strips + ((i + 5) & 7) * 8;
    skin_slice(x[i], y[i], thick[i], dx * 256 / l * s, dy * 256 / l * s, strip);
  }

  /* The head. */
  int fx = num_cos(h->look) >> 4;
  int fy = num_sin(h->look) >> 4;
  int ux = fy * h->facing;           /* up, seen from the head */
  int uy = -fx * h->facing;
  int hx = x[0] + fx * 5 + ux;
  int hy = y[0] + fy * 5 + uy;
  *layer = 3;
  skin_limb(x[0], y[0], 880, hx, hy, 860, tone_of(h, SKIN_BODY + 3));
  /* Gills: tongues of fire that stand up from the neck and lag behind. However little flame there is, they show
   * which end of him is the head; only an ember has none. */
  int power = h->flame;
  for (int g = 0; g < 3; g++){
    int swing = num_sin(h->age * 23 + g * 300) >> 6;
    int a = h->look + h->facing * (-430 + g * 95) + swing;
    int gx = hx - fx * (g - 1) + ux * 2;
    int gy = hy - fy * (g - 1) + uy * 2;
    int long_ = power < 40 ? 0 : 3 + ((5 - (g == 1 ? 0 : 1) + (num_sin(h->age * 41 + g * 211) >> 11)) * power >> 8);
    for (int i = 0; i <= long_; i++){
      int c = tone_of(h, SKIN_FIRE + 7 - i * 5 / (long_ + 1));
      skin_ball(gx, gy, 400 - i * 270 / (long_ + 1), c);
      gx += (num_cos(a) >> 4) - h->vx / 12;
      gy += (num_sin(a) >> 4) - h->vy / 12;
      a += h->facing * -14;
    }
  }
  *layer = 4;
  skin_ball(hx, hy, 880, tone_of(h, SKIN_BODY + 3));
  int open = h->mouth;
  skin_limb(hx + fx * 2, hy + fy * 2, 720, hx + fx * 5 + (ux * open >> 9), hy + fy * 5 + (uy * open >> 9), 470, tone_of(h, SKIN_BODY + 4));
  skin_limb(hx + fx - ux, hy + fy - uy, 560, hx + fx * 4 - ux - (ux * open >> 7), hy + fy * 4 - uy - (uy * open >> 7), 360, tone_of(h, SKIN_THROAT + 2));
  *layer = 5;
  if (h->blink < 3){
    skin_ball(hx + fx + ux * 3 / 2, hy + fy + uy * 3 / 2, 460, tone_of(h, SKIN_EYE));
    skin_dot(hx + fx * 2 + ux * 3 / 2, hy + fy * 2 + uy * 3 / 2, tone_of(h, SKIN_PUPIL));
  }
  *layer = 6;
  draw_leg(h, 0);
  draw_leg(h, 1);
  skin_close(h->hurt & 4 ? 14 : 0);
}

/* Everything about a body but its colours. A loop, because an assignment would be
 * two instructions for each of its 670 words, wherever this is used. */
static void copy_body(struct Hero* to, struct Hero* from){
  unsigned char* strips = to->strips;
  int body = to->body;
  int fire = to->fire;
  int* out = (int*)to;
  int* in = (int*)from;
  for (int i = 0; i < (int)sizeof(struct Hero) / 4; i++) out[i] = in[i];
  to->strips = strips;
  to->body = body;
  to->fire = fire;
}

void hero_mirror_down(struct Hero* to, struct Hero* from, int y){
  copy_body(to, from);
  to->y = 2 * y - from->y;
  to->vy = -from->vy;
  to->ny = -from->ny;
  to->facing = -from->facing;
  to->look = -from->look & (TURN - 1);
  to->aim = -from->aim & (TURN - 1);
  for (int i = 0; i < TRAIL; i++){
    to->trail_y[i] = 2 * y - from->trail_y[i];
    to->trail_ny[i] = -from->trail_ny[i];
  }
  for (int i = 0; i < LEGS; i++) to->legs[i].y = 2 * y - from->legs[i].y;
}

void hero_mirror_across(struct Hero* to, struct Hero* from, int x){
  copy_body(to, from);
  to->x = 2 * x - from->x;
  to->vx = -from->vx;
  to->nx = -from->nx;
  to->facing = -from->facing;
  to->look = TURN / 2 - from->look & (TURN - 1);
  to->aim = TURN / 2 - from->aim & (TURN - 1);
  for (int i = 0; i < TRAIL; i++){
    to->trail_x[i] = 2 * x - from->trail_x[i];
    to->trail_nx[i] = -from->trail_nx[i];
  }
  for (int i = 0; i < LEGS; i++) to->legs[i].x = 2 * x - from->legs[i].x;
}
