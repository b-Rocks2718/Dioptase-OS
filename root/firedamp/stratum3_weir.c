/* The Weir, an eel older than the Cistern, and the hall that it fills: the fight
 * at the end of the stratum. Main process.
 *
 * Its neck swims along a path that is remembered, and every link of its body is
 * where the neck was some time before; so it winds through the hall as one long
 * thing. "He" is Wick.
 *
 * One rule holds for all of it: what glows can be hurt. Its scales turn every fire,
 * but there are none on its belly, and in its open mouth one sees the fire that it
 * lives on. While it swims its belly is a thin strip that seldom points at him. When
 * the hall runs empty it lies on the floor in coils with all of it turned up, and a
 * few hits in its mouth make it roll over on the water for a while.
 *
 * The fight has three parts. At first the water stands below the galleries, and
 * it leaps at him and spits; a sluice lever empties the hall for a while. When it has
 * lost enough it breaks a lever, comes with waves, and lets the water rise to the
 * ceiling, where only the cupola and the vaults keep their air. At last the hall stays
 * full. He stands on a ledge in the cupola, and it comes up out of the pool there with
 * its mouth open, again and again, until it does so once more with nothing left but the
 * fire in its throat. It ends with that, and with the drain.
 *
 * Unless he wants it gentle it strikes with the water, too. A lever can be pulled only when
 * he has held out for a while, and then it leaps at him before it lies down. A wave that it
 * pushes through the hall is thrown back by the wall. When the hall is full the water draws
 * back before it comes up over the ledges, as the sea does before a great wave: then it is
 * dry only under the ceiling. And once, when little more than a quarter of its life is left,
 * the pool in the cupola does that three times on end, each time higher, until there is air
 * only under the dome. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "teach.h"
#include "words.h"
#include "deep.h"
#include "stratum3.h"

#define CELLS(n) ((n) << 8)          /* as places are counted */

/* What a blow costs him: nearly a third more when it fights with all it has (game_bites), as the water runs off the ledges and
 * takes no flame from whoever stands there. When it does not it takes its time, and leaves the water in the cupola alone. */
#define TEETH_HARD 130               /* percent */
static int hard(int points){ return game_bites() ? (points * TEETH_HARD + 50) / 100 : points; }

/* ---- The hall ---- */

/* The parts of the water named "weir", in the order of the map, */
#define PART_HALL 0
#define PART_CUPOLA 1                /* 1 .. 4 are above the ceiling: the cupola in two steps, and the vaults */
#define PART_VAULT 3                 /* the first of them, */
#define PART_DRAIN 5
#define PART_LEDGE 6                 /* 6 and 7 are the niches of the ledges in the vaults, which stay dry */
/* and its levels. */
#define FULL 0                       /* below the galleries */
#define EMPTY 1                      /* at the floor */
#define DROWNED 2                    /* at the ceiling */
#define GONE 3                       /* the drain is broken */
#define FALLS 420                    /* 1/256 rows in a tick */
#define COMES_BACK 350               /* as fast as he can climb */
#define GOES_BACK 1200               /* when nobody fights there any more: who has lost stands at the well again at once */

static struct Water* pool;
static struct Beast* weir;           /* NULL: it is not there */
static int hall_left;                /* 1/256 cells, like all that follows */
static int hall_right;
static int hall_roof;
static int hall_floor;
static int middle;

/* On both sides of each opening in the ceiling there is a ledge in air. Those in the cupola are LEDGE_DEEP cells below its
 * top, and in the last third the water in it ends a little below them. */
#define LEDGE_WIDE 48
#define LEDGE_DEEP 48                /* and its niche is as high as that */
#define LEDGE_DRY 7
static int pool_row(void){ return pool->y[PART_CUPOLA] + LEDGE_DEEP + LEDGE_DRY; }

/* How high it is open above a place: up to the ceiling, or into a vault. */
static int roof_at(int x){
  int roof = pool->y[PART_HALL];
  for (int i = PART_CUPOLA; i < PART_DRAIN; i++)
    if (x > CELLS(pool->x[i] + 8) && x < CELLS(pool->x[i] + pool->w[i] - 8)) roof = num_min(roof, pool->y[i]);
  return CELLS(roof);
}

/* A piece of masonry that it has broken off, and that falls to the floor. */
struct Block {
  int x;
  int y;
  int vx;
  int vy;
  int size;                          /* 1/256 cells */
  int turn;                          /* how it lies, and how fast that changes */
  int turns;
  int life;                          /* ticks */
};
#define BLOCKS 28
#define BLOCK_LIFE 150
#define BLOCK_LAST 16                /* ticks in which it falls to pieces */
#define BLOCK_SINKS 460
static struct Block blocks[BLOCKS];
static int block_next;

/* One flies off from there with that velocity; the oldest one makes room for it. */
static void throw_block(int x, int y, int vx, int vy, int size){
  struct Block* k = &blocks[block_next++ % BLOCKS];
  k->x = x;
  k->y = y;
  k->vx = vx;
  k->vy = vy;
  k->size = size;
  k->turn = num_random(TURN);
  k->turns = num_spread(26);
  k->life = BLOCK_LIFE;
}

/* They fall, splash, sink slowly, and go to pieces on the floor. */
static void tick_blocks(void){
  for (int i = 0; i < BLOCKS; i++){
    struct Block* k = &blocks[i];
    if (!k->life) continue;
    k->life--;
    int was = k->y;
    int top = CELLS(pool->level);
    if (k->y > top){
      k->vx -= k->vx >> 4;
      k->vy = num_toward(k->vy, BLOCK_SINKS, 60);
      if (k->life % 5 == 0) spark_add(SPARK_FLAKE, k->x, k->y - k->size, num_spread(90), -260, 26, skin_mix(170, 226, 232, 0), 1 + (i & 1));
    } else k->vy += 44;
    k->x += k->vx;
    k->y += k->vy;
    k->turn += k->turns;
    if (was <= top && k->y > top){
      splash_at(k->x, top, 9, 700 + k->size / 3);
      if (i % 3 == 0) sound_play(SFX_SPLASH, 160, 190 + num_random(60));
      k->turns /= 3;
    }
    if (k->y < hall_floor - k->size) continue;
    k->y = hall_floor - k->size;
    k->vx = 0;
    k->vy = 0;
    k->turns = 0;
    k->life = num_min(k->life, BLOCK_LAST);
  }
}

/* Those that can be seen, smaller and smaller at the end. */
static void draw_blocks(void){
  for (int i = 0; i < BLOCKS; i++){
    struct Block* k = &blocks[i];
    if (!k->life || !game_near(k->x, k->y, 12)) continue;
    int r = k->life < BLOCK_LAST ? k->size * k->life / BLOCK_LAST : k->size;
    int c = num_cos(k->turn) * (r >> 4) >> 8;
    int s = num_sin(k->turn) * (r >> 4) >> 8;
    /* A few bricks on top of one another, each a bit to the side of the last. */
    skin_open();
    for (int j = -1; j <= 1; j++){
      int x = k->x - j * s * 3 / 4 + (i * 7 + j * 5) % 3 * c / 5;
      int y = k->y + j * c * 3 / 4 + (i * 7 + j * 5) % 3 * s / 5;
      skin_layer = 1;
      skin_limb(x - c, y - s, r / 2 + 200, x + c, y + s, r / 2 + 200, SKIN_COAL);
      skin_layer = 2;
      skin_limb(x - c, y - s, r / 3, x + c, y + s, r / 3, C_BLOCK + (i + j & 1));
    }
    skin_close(0);
  }
}

/* The bricks and planks of the galleries give way to its head. The hall itself
 * does not. */
static int smash(int x, int y, int r){
  int hit = 0;
  if (x < hall_left + CELLS(r) || x > hall_right - CELLS(r) || y < hall_roof + CELLS(r) || y > hall_floor - CELLS(r)) return 0;
  for (int i = 0; i < 9; i++){
    int mat = CELL_MAT(world_at((x >> 8) + (i % 3 - 1) * r * 2 / 3, (y >> 8) + (i / 3 - 1) * r * 2 / 3));
    if (mat == BRICK || mat == WOOD || mat == BURNING) hit++;
  }
  if (!hit) return 0;
  scene_edit(EDIT_TURN, x >> 8, y >> 8, r, BRICK, RUBBLE);
  scene_edit(EDIT_TURN, x >> 8, y >> 8, r, WOOD, AIR);
  scene_edit(EDIT_TURN, x >> 8, y >> 8, r, BURNING, AIR);
  for (int i = 0; i < 16; i++) spark_add(SPARK_DUST, x + num_spread(CELLS(r)), y + num_spread(CELLS(r)), num_spread(900), -num_random(900), 40 + num_random(30), i & 1 ? skin_mix(120, 84, 50, 0) : skin_mix(60, 90, 80, 0), 1 + i % 3);
  for (int i = 0; i < 3; i++) throw_block(x + num_spread(CELLS(r)), y, num_spread(700), -num_random(1200), 600 + num_random(500));
  sound_play(SFX_CRUMBLE, 256, 220);
  game_shake(1500);
  return 1;
}

/* ---- Its body ---- */

#define LINKS_ALL 24                 /* the last one is the tail */
#define LINKS_LARGE 14
#define WAY 256                      /* points of the path, */
#define WAY_STEP 1024                /* which are this far apart */
#define HEAD_LONG 62                 /* cells from the neck to the teeth */

/* A place where its neck has been, and how it was rolled there. */
struct Way {
  int x;
  int y;
  int roll;
};
static struct Way* way;              /* WAY */
static int way_at;                   /* the newest */
static int neck_x;
static int neck_y;
static int heading;                  /* where it swims, 0 .. TURN - 1 */
static int speed;
static int pitch;                    /* where its head points */
static int roll;                     /* 256: its back is up when it swims to the right, -256: when it swims to the left */
static int head_roll;                /* the same for its head, which turns over with its belly */
static int link_x[LINKS_ALL];
static int link_y[LINKS_ALL];
static int link_a[LINKS_ALL];
static int link_roll[24];
static int link_back[LINKS_ALL];     /* how far each is behind the neck */
static int bare;                     /* 0 .. 256: how far it has turned its belly up, beginning at the neck */
static int glow;                     /* 0 .. 256: the fire in its belly */
static int glare;                    /* ticks for which its eyes burn, before it strikes */
static int jaws;                     /* the move of its head, */
static int jaws_time;                /* and since when */

/* It lies in coils: how much of that is reached, where its neck is then, which way
 * it lies, how far its head is stretched out of that place, how high it has thrown
 * itself up, and where it was when that began. */
static int lies;
static int coil_x;
static int coil_y;
static int coil_way;
static int coil_time;
static int reach_x;
static int reach_y;
static int hop;
static int from_x[LINKS_ALL];
static int from_y[LINKS_ALL];

static int part_link;
static int part_thin;
static int part_fin;
static int part_tail;
static int weir_looks;
static int weir_gapes;
static int weir_bites;

void cistern_weir_dress(void){
  part_link = skin_figure("weir-link");
  part_thin = skin_figure("weir-thin");
  part_fin = skin_figure("weir-fin");
  part_tail = skin_figure("weir-tail");
  weir_looks = act_find("weir-looks");
  weir_gapes = act_find("weir-gapes");
  weir_bites = act_find("weir-bites");
  weir = NULL;
  pool = NULL;
}

/* Is it one of the thick links in front? */
static int is_large(int k){ return k < LINKS_LARGE; }

/* How far it is from one place to another. Beyond 117 cells to a side it is cut off,
 * or its square would be too large. */
static int apart(int x0, int y0, int x1, int y1){
  return num_length(num_clamp(x1 - x0, -30000, 30000), num_clamp(y1 - y0, -30000, 30000));
}

/* In which direction that is, 0 .. TURN - 1. */
static int toward(int x0, int y0, int x1, int y1){
  return num_angle(num_clamp(x1 - x0, -30000, 30000), num_clamp(y1 - y0, -30000, 30000));
}

/* Remember where the neck has got to. */
static void trace(void){
  struct Way* was = &way[way_at];
  int l = apart(was->x, was->y, neck_x, neck_y);
  while (l >= WAY_STEP){
    way_at = (way_at + 1) & (WAY - 1);
    struct Way* w = &way[way_at];
    w->x = was->x + num_clamp(neck_x - was->x, -30000, 30000) * WAY_STEP / l;
    w->y = was->y + num_clamp(neck_y - was->y, -30000, 30000) * WAY_STEP / l;
    w->roll = roll;
    l = apart(w->x, w->y, neck_x, neck_y);
    was = w;
  }
}

/* The links along the path. */
static void follow(void){
  int past = apart(way[way_at].x, way[way_at].y, neck_x, neck_y);
  for (int k = 0; k < LINKS_ALL; k++){
    int back = link_back[k] - past;
    int part = back % WAY_STEP;
    int a = (way_at - back / WAY_STEP) & (WAY - 1);
    struct Way* near = &way[a];
    struct Way* far = &way[(a - 1) & (WAY - 1)];
    link_x[k] = near->x + (far->x - near->x) * part / WAY_STEP;
    link_y[k] = near->y + (far->y - near->y) * part / WAY_STEP;
    link_roll[k] = near->roll;
  }
}

/* A path through the links as they are now, to swim on from there. */
static void retrace(void){
  int x = neck_x;
  int y = neck_y;
  for (int i = 0; i < WAY; i++){
    way[i].x = link_x[LINKS_ALL - 1];
    way[i].y = link_y[LINKS_ALL - 1];
    way[i].roll = roll;
  }
  way_at = 0;
  for (int k = LINKS_ALL - 2; k >= 0; k--){
    neck_x = link_x[k];
    neck_y = link_y[k];
    trace();
  }
  neck_x = x;
  neck_y = y;
  trace();
  heading = toward(link_x[0], link_y[0], neck_x, neck_y);
}

/* Its neck goes back the way it came, and all of it with that. */
static void back_up(int points){
  way_at = (way_at - points) & (WAY - 1);
  neck_x = way[way_at].x;
  neck_y = way[way_at].y;
}

/* The links on the floor, in a wave that runs through them; its neck comes last,
 * and those next to it are drawn along when the head strikes. */
#define COIL_STEP 150                /* how much further in that wave each link is */
#define COIL_WIDE 330                /* cells that it takes */
#define COIL_NECK 6                  /* links that stretch */
static void coil(int lean){
  int x = coil_x;
  int y = 0;
  int low = 0;
  for (int k = 0; k < LINKS_ALL; k++){
    int a = num_sin(k * COIL_STEP + coil_time) * lean >> 12;
    int d = link_back[k] - (k ? link_back[k - 1] : 0);
    x -= coil_way * (num_cos(a) * d >> 12);
    y -= num_sin(a) * d >> 12;
    link_x[k] = x;
    link_y[k] = y;
    link_roll[k] = coil_way * 256;
    low = num_max(low, y);
  }
  coil_y = hall_floor - CELLS(21) - low - hop;
  for (int k = 0; k < LINKS_ALL; k++){
    int part = k < COIL_NECK ? (COIL_NECK - k) * 256 / (COIL_NECK + 1) : 0;
    link_x[k] += reach_x * part >> 8;
    link_y[k] += coil_y + (reach_y * part >> 8);
    if (lies == 256) continue;
    link_x[k] = from_x[k] + ((link_x[k] - from_x[k]) * lies >> 8);
    link_y[k] = from_y[k] + ((link_y[k] - from_y[k]) * lies >> 8);
  }
  int x1 = coil_x + reach_x;
  int y1 = coil_y + reach_y;
  neck_x += (x1 - neck_x) * num_max(lies, 40) >> 8;
  neck_y += (y1 - neck_y) * num_max(lies, 40) >> 8;
}

/* How far link k has rolled over, -256 .. 256: its back is up if that is not negative. When
 * the belly turns up that begins at the neck. */
static int rolled(int k){
  int over = num_clamp(bare * 2 - k * 11, 0, 256);
  return link_roll[k] * (128 - over) / 128;
}

/* A place dx, dy cells from the joint of link k, as if the link lay there pointing right
 * with its back up. */
#define THINNEST 160                 /* of 256: it is round, and hardly gets thinner when it turns over */
static void spot(int k, int dx, int dy, int* x, int* y){
  int r = rolled(k);
  int c = num_cos(link_a[k]);
  int s = num_sin(link_a[k]);
  dy = dy * (r >= 0 ? 1 : -1) * num_max(num_abs(r), THINNEST) >> 8;
  *x = link_x[k] + (dx * c - dy * s >> 4);
  *y = link_y[k] + (dx * s + dy * c >> 4);
}

/* Is a place at link k on the side of its belly? */
static int at_belly(int k, int x, int y){
  int bx;
  int by;
  spot(k, 0, 8, &bx, &by);
  return ((x - link_x[k]) >> 4) * ((bx - link_x[k]) >> 4) + ((y - link_y[k]) >> 4) * ((by - link_y[k]) >> 4) > 0;
}

/* How each link leans, after they have been put somewhere. */
static void lean_links(void){
  for (int k = 0; k < LINKS_ALL; k++){
    int x0 = k ? link_x[k - 1] : neck_x;
    int y0 = k ? link_y[k - 1] : neck_y;
    int next = num_min(k + 1, LINKS_ALL - 1);
    link_a[k] = toward(link_x[next], link_y[next], x0, y0);
  }
}

/* Swim towards a place, turning by at most `turn` in a tick. Unless it leaps it
 * stays in the water. */
static void swim(int x, int y, int fast, int turn){
  int want = toward(neck_x, neck_y, x, y);
  heading = (heading + num_clamp(num_turn(heading, want), -turn, turn)) & (TURN - 1);
  speed = num_toward(speed, fast, 40);
  neck_x = num_clamp(neck_x + (num_cos(heading) * speed >> 12), hall_left + CELLS(24), hall_right - CELLS(24));
  neck_y = num_clamp(neck_y + (num_sin(heading) * speed >> 12), CELLS(pool->level + 16), hall_floor - CELLS(24));
}

/* Its head turns towards a place, but only so far away from where it swims. */
static void look(int x, int y, int most){
  int goal = heading + num_clamp(num_turn(heading, toward(neck_x, neck_y, x, y)), -most, most);
  pitch = (pitch + num_clamp(num_turn(pitch, goal), -34, 34)) & (TURN - 1);
}

/* A place on the line of its head, so many cells in front of the neck. */
static void head_at(int ahead, int* x, int* y){
  *x = neck_x + (num_cos(pitch) * ahead >> 4);
  *y = neck_y + (num_sin(pitch) * ahead >> 4);
}

/* The same between its open jaws: they part towards its back. */
#define JAWS_LEAN 44                 /* around the neck, of TURN */
static void mouth_at(int ahead, int* x, int* y){
  int a = pitch + (head_roll < 0 ? JAWS_LEAN : -JAWS_LEAN);
  *x = neck_x + (num_cos(a) * ahead >> 4);
  *y = neck_y + (num_sin(a) * ahead >> 4);
}

/* Its teeth close. Returns 1 if they got him. */
static int bite(int points, int r){
  int x;
  int y;
  head_at(HEAD_LONG - 12, &x, &y);
  return beast_strike(x, y, CELLS(r), hard(points));
}

/* Its states: what it does. */
#define WEIR_COMES 0                 /* it winds around the pillar he stands on, and breaks it */
#define WEIR_ROAMS 1
#define WEIR_DIVES 2                 /* to a place below him; */
#define WEIR_LURKS 3                 /* there it waits, and the water boils */
#define WEIR_LEAPS 4
#define WEIR_RISES 5                 /* it puts its head out of the water, */
#define WEIR_SPITS 6
#define WEIR_NEARS 7                 /* it swims to the end of the hall, */
#define WEIR_RACES 8                 /* and comes back with a wave before it */
#define WEIR_HUNTS 9                 /* he is in the water */
#define WEIR_LIES 10                 /* the water has gone away under it */
#define WEIR_REARS 11                /* and it makes it come back */
#define WEIR_FLOODS 12               /* all of the hall, for good */
#define WEIR_REELS 13                /* belly up on the water: fire in its mouth, or a ring of fire, has stunned it */
#define WEIR_SINKS 14                /* out of sight, */
#define WEIR_RETURNS 15              /* and up again for the last time */
#define WEIR_ENDS 16
#define WEIR_RAGES 17                /* it has lost enough while it was in the water, and calls for more of that */
#define WEIR_HEAVES 18               /* the great tide: the pool in the cupola comes up three times on end, and then so does it */

/* Where it can be hit: circles, two for its head and one for each link. */
#define SKULL_R 23                   /* cells */
#define SNOUT_R 15
#define LARGE_R 20
#define THIN_R 13
#define MOUTH_FAR 54                 /* from its neck to the middle of its open mouth */
#define MOUTH_R 23
/* Do two circles touch? The radius of the second one is in cells. */
static int in_circle(int x, int y, int r, int cx, int cy, int cr){
  int all = r + CELLS(cr);
  int dx = num_abs(x - cx);
  int dy = num_abs(y - cy);
  return dx < all && dy < all && num_length(dx, dy) < all;
}

/* Is that circle in its open mouth? */
static int in_mouth(int x, int y, int r){
  int hx;
  int hy;
  mouth_at(MOUTH_FAR, &hx, &hy);
  return jaws == weir_gapes && in_circle(x, y, r, hx, hy, MOUTH_R);
}

/* Which part of it a circle touches: 1 its head or its open mouth, 2 .. its links, 0
 * nothing. */
static int weir_touches(struct Beast* b, int x, int y, int r){
  int hx;
  int hy;
  if (in_mouth(x, y, r)) return 1;
  head_at(28, &hx, &hy);
  if (in_circle(x, y, r, hx, hy, SKULL_R)) return 1;
  head_at(54, &hx, &hy);
  if (in_circle(x, y, r, hx, hy, SNOUT_R)) return 1;
  for (int k = 0; k < LINKS_ALL; k++) if (in_circle(x, y, r, link_x[k], link_y[k], is_large(k) ? LARGE_R : THIN_R)) return 2 + k;
  return 0;
}

/* ---- What it does ---- */

static int third;                    /* of the fight: 1 .. 3 */
static int stands;                   /* where the water stands or goes to: one of its levels, or */
#define BELL 4                       /* in the cupola, as high as `bell` says */
static int bell;                     /* 1/256 rows */
static int surge;                    /* ticks for which it still stands at the ceiling */
static int centre_x;                 /* what it roams around, */
static int turn_at;                  /* and to which corner of that way it swims */
static int aim_x;                    /* where it will come up */
static int boils;                    /* 0 .. 256: how much the water there does */
static int crest_x;                  /* the wave before it: where, */
static int crest_high;               /* how many cells high, 0 for none, */
static int crest_way;                /* and where it runs */
static int blood;                    /* harm since it last left some of its fire */
static int sodium_next;              /* its age from which on sodium hurts it again */
static int ring_was;                 /* play.form_cool in the last tick: tells when he sends out a ring of fire */
static int knocks;                   /* points that have lately met its open mouth */
static int spent;                    /* it has lost what this third is there for */
#define WOUNDS 25
static int wounds[WOUNDS];           /* harm that each link, and at last its head, has taken, up to WOUND_MOST: it stays to be seen */
#define WOUND_HEAD 24
static int finale;                   /* it comes up for the last time, */
static int throat;                   /* and fire has gone into its throat then */
static int again;                    /* what it does next it will do twice */
static int hurried;                  /* and this is the second time */
static int answers;                  /* he has pulled a lever, and it leaps at him for that: 1 it is about to, 2 it does */
static int echo;                     /* the wave runs by itself: the wall has thrown it back */
static int tide;                     /* the pool in the cupola: 0 at rest, -1 it draws back, above that ticks since it has come up */
static int tide_top;                 /* the highest row it has filled in the niches of the ledges */
static int tide_strikes;             /* it can still sweep him off a ledge */
static int tide_far;                 /* 1: it is meant for the vaults, 0: for the cupola */
static int tides;                    /* so often that has happened since it has let the water in */
static int great;                    /* the great tide: 1 it is on, 2 it is over */
static int stuck;                    /* its teeth are in the stone beside him */
static int lunges;                   /* so many times more it strikes before that */
static int spared;                   /* his flame when something began that shall not cost any */

/* What he has been told; once is enough. */
#define TELL_LEVER 1
#define TELL_BELLY 2
#define TELL_VAULT 4
#define TELL_MOUTH 8
#define TELL_OTHER 16
#define SEEN_BELLY 32                /* it has lain on its back before */
static int told;
/* These two are about something that passes. */
static char* mouth_hint = "It comes up with its mouth open. Fire into that, and it rolls over.";
static char* belly_hint = "It lies on its back. No scales on its belly: everything you have into that.";

/* A hint, unless he has had it before; it waits until he has lost to it often enough (game_hint). */
static void tell(int what, char* text){
  if (!(told & what) && game_hint(text)) told |= what;
}

/* When there is something to see that he cannot see from where he is, the picture leaves him for it, and comes back. He is
 * held and cannot be hurt all the while, and waiting under water costs nothing. */
#define SIGHT_BACK 100               /* ticks for the way back, at most */
static int sight;                    /* ticks that are left of that */
static int sight_x;                  /* cells: what it looks at, */
static int sight_y;
static int sight_flame;              /* and what he had when it began */
static void show(int x, int y, int ticks){
  sight = ticks + SIGHT_BACK;
  sight_x = x >> 8;
  sight_y = y >> 8;
  sight_flame = play.flame;
}

/* While he looks at what she does nothing can happen to him. */
static void tick_sight(void){
  if (!sight) return;
  sight--;
  play.held = sight > 0;
  play.safe = num_max(play.safe, 30);
  play.flame = num_max(play.flame, sight_flame);
  play.look[0] = sight > SIGHT_BACK ? sight_x : 0;
  play.look[1] = sight_y;
  if (sight < SIGHT_BACK - 10 && game_near(wick.x, wick.y, -120)) sight = num_min(sight, 1);
}

#define SHARE_FIRST 66               /* percent of its life that it still has when the second third begins, */
#define SHARE_LAST 36                /* the last one, */
#define SHARE_THROAT 8               /* and what only fire in its throat can take */
#define TEETH_FIRST 76               /* with all it has the last one is longer, */
#define TEETH_LAST 55
#define TEETH_GREAT 28               /* and there is the great tide in it */

/* What it can still lose before that. */
static int left_of(struct Beast* b){
  int teeth = game_bites();
  int share = third == 1 ? (teeth ? TEETH_FIRST : SHARE_FIRST) : third == 2 ? (teeth ? TEETH_LAST : SHARE_LAST) : teeth && !great ? TEETH_GREAT : SHARE_THROAT;
  return b->life - b->most * share / 100;
}

/* Send the water somewhere, with noise. */
static void send(int where, int pace){
  if (stands == where) return;
  stands = where;
  if (where != BELL) water_go(pool, pool->rows[where], pace);
  sound_play(SFX_VALVE, 256, 170);
  sound_play(SFX_SPLASH, 256, 120);
}

/* Where the surface of the water is. */
static int surface(void){ return CELLS(pool->level); }

/* Is there water up to the ceiling? The tide may draw it back a little. */
static int is_drowned(void){ return tide || pool->level <= hall_roof >> 8; }

/* A place it can come up at, close to x: not where a wall is, and when the hall is
 * full and he is above the ceiling only in the opening beside him, wherever he runs to.
 * In the last third it comes up nowhere else. */
#define HEAD_WIDE 26                 /* cells to both sides: what its open mouth takes */
static int open_at(int x){
  if (is_drowned()){
    int above = wick.y < hall_roof;
    int best = 0;
    int least = CELLS(HEAD_WIDE + LEDGE_WIDE);
    for (int i = PART_CUPOLA; i < PART_DRAIN; i++){
      if (i == PART_CUPOLA + 1) continue;
      int from = CELLS(pool->x[i] + HEAD_WIDE);
      int to = CELLS(pool->x[i] + pool->w[i] - HEAD_WIDE);
      int far = num_abs(num_clamp(above ? wick.x : x, from, to) - (above ? wick.x : x));
      if (third == 3) return num_clamp(x, from, to);
      if (far > least) continue;
      least = far;
      best = num_clamp(x, from, to);
    }
    if (best) return best;
  }
  return num_clamp(x, hall_left + CELLS(HEAD_WIDE), hall_right - CELLS(HEAD_WIDE));
}

/* Ticks until its next attack. */
static int pause(void){
  if (game_bites()) return (third == 1 ? 60 : 36) + num_random(30);
  return (third == 1 ? 110 : third == 2 ? 80 : 70) + num_random(50);
}

/* Around him in a figure of eight, or in the last third below the cupola, and deeper while it stirs up the great tide. */
#define ROAM_WIDE 160                /* cells to both sides */
#define ROAM_LOW 26                  /* below the ceiling */
static void roam(int fast){
  int top = num_max(surface(), hall_roof);
  int half = num_max((hall_floor - top >> 1) - CELLS(36), 0);
  int y = hall_floor + top >> 1;
  int x = num_clamp(wick.x, hall_left + CELLS(ROAM_WIDE + 45), hall_right - CELLS(ROAM_WIDE + 45));
  if (third == 3){
    x = middle;
    half = great == 1 ? CELLS(30) : CELLS(46);
    y = hall_roof + (great == 1 ? CELLS(125) : CELLS(90));
  }
  centre_x = num_toward(centre_x, x, 260);
  int a = turn_at * TURN / 8;
  x = centre_x + num_sin(a) * ROAM_WIDE / 16;
  y += num_sin(a * 2) * (half >> 8) >> 4;
  if (apart(neck_x, neck_y, x, y) < CELLS(60)) turn_at = (turn_at + 1) & 7;
  swim(x, y, fast, 15);
  look(wick.x, wick.y, 0);
  if (third == 3 && neck_y < hall_roof + CELLS(ROAM_LOW)) neck_y += 500;       /* not through the ceiling */
}

/* Its head begins another of its moves. */
static void set_jaws(int move){
  jaws = move;
  jaws_time = 0;
}

/* It swims around, for so many ticks until its next attack. */
static void rest(struct Beast* b, int ticks){
  b->b = ticks;
  set_jaws(weir_looks);
  beast_go(b, WEIR_ROAMS);
}

/* Water that something huge goes through. */
static void burst(int x, int y, int strong){
  splash_at(x, y, strong * 14, 700 + strong * 260);
  splash_at(x - CELLS(12), y, strong * 5, 900);
  splash_at(x + CELLS(12), y, strong * 5, 900);
  for (int i = 0; i < strong * 6; i++) spark_carry(x + num_spread(CELLS(20)), y - 512, num_spread(500), -300 - num_random(700 + strong * 120), sim_fresh(WATER, num_random(1 << 30)));
  sound_play(SFX_SPLASH, 256, 150 - strong * 8);
  game_shake(500 + strong * 260);
}

/* The water begins to boil where it will come up. */
static void boil(int strong){
  int top = surface();
  boils = strong;
  for (int i = 0; i <= strong >> 6; i++){
    int x = aim_x + num_spread(CELLS(22));
    spark_add(SPARK_DUST, x, top, num_spread(160), -num_random(240 + strong * 2), 14 + num_random(16), skin_mix(176, 226, 224, 0), 1 + (i & 1));
    spark_add(SPARK_FLAKE, x, top + CELLS(20) + num_random(CELLS(70)), num_spread(60), -300 - num_random(200), 26, skin_mix(170, 226, 232, 0), 1 + (i == 0));
  }
}

/* Its flanks are rough, but they hurt him only while it strikes: not while it swims around him, lies in wait, falls down, gets
 * up or backs into the water. */
#define LEAP_SPENT 900               /* 1/256 cells in a tick: so fast it falls when a leap is over */
#define HUNT_LOOKS 32                /* ticks for which it looks at him before it shoots off through the water */
static int may_graze(struct Beast* b){
  if (lies) return 0;
  if (b->state == WEIR_LEAPS) return b->vy < LEAP_SPENT;
  if (b->state == WEIR_HUNTS) return b->timer >= HUNT_LOOKS;
  return b->state == WEIR_RACES || (b->state == WEIR_RETURNS && !b->f);
}

static void reel(struct Beast* b);

/* Which attack comes next. */
static void choose(struct Beast* b){
  if (third == 3 || is_drowned()){
    beast_go(b, WEIR_DIVES);
    return;
  }
  int kinds = third == 1 ? 2 : 3;
  int next = num_random(kinds);
  if (next == b->d) next = num_random(kinds);
  if (b->d < 0) next = 1;                                  /* the first thing he sees of it is its open mouth */
  b->d = next;
  b->e = wick.x > middle ? -1 : 1;
  again = third == 2 && game_bites();
  hurried = 0;
  answers = 0;
  beast_go(b, next == 0 ? WEIR_DIVES : next == 1 ? WEIR_RISES : WEIR_NEARS);
}

/* It gets below him. */
#define DIVE_DEEP 170                /* cells below the surface, if there is that much water */
static void dives(struct Beast* b){
  aim_x = open_at(wick.x + wick.vx * 6);
  int y = num_min(num_max(surface(), hall_roof) + CELLS(DIVE_DEEP), hall_floor - CELLS(44));
  swim(aim_x, y, 1500, 30);
  look(aim_x, y, 0);
  if ((b->timer > 16 && num_abs(neck_x - aim_x) < CELLS(36) && neck_y > y - CELLS(44)) || b->timer > 90) beast_go(b, WEIR_LURKS);
}

/* ---- The tide ---- */

/* When the hall is full it strikes with all of the water. That shows itself long before: the surface falls, and trembles.
 * Then it comes up at once and sweeps whoever stands on a ledge off his feet. */
#define DRAWS_TICKS 50               /* from the first sign to the surge, */
#define DRAWS_DEEP 30                /* and so many rows it falls until then */
#define DRAWS_PACE 200               /* 1/256 rows in a tick */
#define SURGE_OVER 26                /* rows above the ledges: under the ceiling of their niches it stays dry */
#define SURGE_PACE 1500
#define SURGE_STAYS 18               /* ticks until it falls again */
#define SURGE_FALLS 420
#define SURGE_HARM 14
#define SURGE_DRIPS 8                /* rows that run off the ledges by themselves */

/* The pool goes to a row, as fast as that from the first tick on. */
static void rush(int row, int pace){
  water_go(pool, row, pace);
  pool->speed = row < pool->level ? -pace : pace;
}

/* Where the water stands when it is at rest: at the ceiling, or in the last third in the cupola. */
static int rest_row(void){ return third == 3 ? pool_row() : pool->rows[DROWNED]; }

/* On what one stands on the ledges where he is. */
static int ledge_row(void){ return pool->y[tide_far ? PART_LEDGE : PART_CUPOLA] + LEDGE_DEEP; }

/* A row of the niches of those ledges becomes water, or air again: they are no part of the pool. */
static void fill_niches(int row, int how){
  int x = pool->x[PART_CUPOLA];
  scene_edit(EDIT_SWAP, tide_far ? pool->x[PART_LEDGE] : x - LEDGE_WIDE, row, LEDGE_WIDE, 1, how);
  scene_edit(EDIT_SWAP, tide_far ? pool->x[PART_LEDGE + 1] : x + pool->w[PART_CUPOLA], row, LEDGE_WIDE, 1, how);
}
#define INTO_WATER (AIR | WATER << 6)
#define INTO_AIR (WATER | AIR << 6)

/* The water draws back. deep: rows. */
static void draw_back(int deep){
  tide = -1;
  tide_far = third < 3 && num_abs(wick.x - middle) > CELLS(pool->w[PART_CUPOLA] / 2 + LEDGE_WIDE);
  rush(rest_row() + deep, DRAWS_PACE);
  sound_play(SFX_WARN, 230, 120);
  sound_play(SFX_SLURP, 256, 70);
}

/* The opening in the ceiling beside him: its middle, and how far it is to its edge. */
static int opening(int* half){
  int part = !tide_far ? PART_CUPOLA : wick.x < middle ? PART_VAULT : PART_VAULT + 1;
  *half = CELLS(pool->w[part] / 2);
  return CELLS(pool->x[part]) + *half;
}

/* What is to be seen meanwhile: dust from the vault, and foam that runs together in the middle. */
static void trembles(int t){
  int half;
  int at = opening(&half);
  int x = at + num_spread(half);
  if (t % 3 == 0) spark_add(SPARK_DUST, at + num_spread(half), roof_at(at) + CELLS(2), num_spread(60), 200 + num_random(200), 40, skin_mix(130, 150, 140, 0), 1 + (t & 1));
  spark_add(SPARK_DUST, x, surface() - 200, (at - x) / 40, -num_random(120), 26, skin_mix(176, 226, 224, 0), 1 + (t & 1));
  if (t % 8 == 0) game_shake(300 + t * 14);
  if (t % 20 == 10) sound_play(SFX_LAND, 170, 80);
}

/* It comes up, so many rows over the ledges. Whoever is in the water already is only lifted by it. */
static void surges(int over){
  int half;
  int at = opening(&half);
  tide = 1;
  tides++;
  tide_top = ledge_row();
  tide_strikes = wick.wet < 4;
  rush(tide_top - over, SURGE_PACE);
  for (int i = -1; i <= 1; i++) burst(at + i * half * 2 / 3, surface(), 4);
  sound_play(SFX_SPLASH, 256, 70);
  sound_play(SFX_DASH, 256, 90);
  game_shake(2200);
}

/* The niches fill and empty with it, and its front throws him about, once. */
static void tick_tide(void){
  if (tide <= 0) return;
  int floor = ledge_row();
  tide++;
  while (tide_top > pool->level) fill_niches(--tide_top, INTO_WATER);
  if (pool->speed > 0) while (tide_top < pool->level && tide_top < floor - SURGE_DRIPS) fill_niches(tide_top++, INTO_AIR);
  if (tide_strikes && wick.wet > 4 && wick.y < hall_roof){
    int half;
    tide_strikes = 0;
    if (beast_strike(wick.x, wick.y + CELLS(12), CELLS(20), hard(SURGE_HARM))) hero_throw(&wick, wick.x < opening(&half) ? 700 : -700, -500, 14);
  }
  if (tide == SURGE_STAYS){
    tide_strikes = 0;
    rush(rest_row(), SURGE_FALLS);
  }
  if (tide > SURGE_STAYS && pool->level >= rest_row()) tide = 0;
}

/* ---- Up out of the water ---- */

#define RETURN_FAST 1250             /* 1/256 cells in a tick, when it comes up in the cupola */
#define LURK_TICKS 46
#define LURK_SHORTER 38              /* if it has teeth, */
#define LURK_HURRIED 32              /* and when it leaps again right behind another leap */
#define LURK_LOCKS 18                /* so long before the end it does not follow him any more */
#define LURK_LEADS 24                /* ticks: it goes for where he will be then, if he runs on like that */
#define LURK_LATEST 110              /* it comes up now, wherever it is: before that it waits until it is below the place */
#define UP (TURN * 3 / 4)

/* It stands upright under him while the water boils above it, and follows him until LURK_LOCKS before the end: that long he
 * can lead it astray. */
static void stands_under(int t, int ticks){
  if (t < ticks - LURK_LOCKS) aim_x += num_clamp(open_at(wick.x + wick.vx * (game_bites() ? LURK_LEADS : 0)) - aim_x, -800, 800);
  heading = (heading + num_clamp(num_turn(heading, UP), -34, 34)) & (TURN - 1);
  pitch = heading;
  neck_x += num_clamp(aim_x - neck_x, -800, 800);
  if (t < ticks) neck_y -= 100;
  glare = 2;
  boil(num_min(t * 256 / ticks, 256));
  if (t % 9 == 0) game_shake(200 + t * 12);
}

/* So it waits, and when the hall is full the water draws back in the meantime. */
static void lurks(struct Beast* b){
  int t = b->timer;
  int surge_comes = game_bites() && (stands == BELL || (stands == DROWNED && is_drowned()));
  int ticks = surge_comes ? DRAWS_TICKS : hurried ? LURK_HURRIED : game_bites() ? LURK_SHORTER : LURK_TICKS;
  if (t == 1 && third == 3) tell(TELL_MOUTH, mouth_hint);
  if (t == 1){
    if (surge_comes) draw_back(DRAWS_DEEP);
    sound_play(SFX_WARN, 220, 170);
    sound_play(SFX_ROAR, 90, 110);
    set_jaws(surge_comes ? weir_looks : weir_gapes);
  }
  if (surge_comes) trembles(t);
  stands_under(t, ticks);
  if (t < ticks || (num_abs(aim_x - neck_x) > CELLS(8) && t < LURK_LATEST)) return;
  b->vx = 0;
  b->c = 0;
  b->f = 0;
  sound_play(SFX_ROAR, 256, 190);
  if (surge_comes){
    set_jaws(weir_gapes);
    surges(SURGE_OVER);
  }
  if (third == 3){
    b->vy = -RETURN_FAST / 2;
    stuck = 0;
    lunges = surge_comes;
    beast_go(b, WEIR_RETURNS);
    return;
  }
  b->vy = -1300;
  beast_go(b, WEIR_LEAPS);
}

/* Its skull has hit the dome: stones come down, and it knows nothing any more. */
static void skull_cracks(int x, int y){
  sound_play(SFX_BLAST, 256, 130);
  sound_play(SFX_CRUMBLE, 256, 120);
  game_stop(8);
  game_shake(2800);
  for (int i = 0; i < 7; i++) throw_block(x + num_spread(CELLS(40)), y + CELLS(6), num_spread(700), -num_random(300), 700 + num_random(900));
  for (int i = 0; i < 30; i++) spark_add(SPARK_DUST, x + num_spread(CELLS(50)), y, num_spread(900), num_random(500), 40 + num_random(40), skin_mix(130, 150, 140, 0), 1 + i % 3);
}

/* Up through the surface, as high as he is, and down again to one side. */
#define LEAP_GAINS 200               /* under water, 1/256 cells per tick and tick */
#define LEAP_FASTEST 2600
#define LEAP_FALLS 48                /* in the air */
#define LEAP_LANDS 30                /* cells above the floor, if there is no water left by then */
static void leaps(struct Beast* b){
  int x;
  int y;
  head_at(HEAD_LONG, &x, &y);
  if (b->c == 0){
    b->vy = num_toward(b->vy, -LEAP_FASTEST, LEAP_GAINS);
    neck_x += num_clamp(aim_x - neck_x, -700, 700);
    if (y < surface()){
      int highest = great == 1 ? roof_at(neck_x) + CELLS(HEAD_LONG) : num_max(wick.y + CELLS(30), roof_at(neck_x) + CELLS(HEAD_LONG + 10));
      b->c = 1;
      b->vy = -num_root(2 * LEAP_FALLS * num_max(neck_y - highest, CELLS(24)));
      b->vx = is_drowned() ? 0 : neck_x < middle ? 340 : -340;
      burst(x, surface(), 4);
    }
  } else {
    b->vy += LEAP_FALLS;
    if (great == 1 && b->vy >= 0){
      skull_cracks(x, y);
      reel(b);
      return;
    }
    if (b->vy > -900) neck_x = num_clamp(neck_x + b->vx, hall_left + CELLS(24), hall_right - CELLS(24));
  }
  neck_y += b->vy;
  /* Out of an opening in the ceiling it slides back the way it came. */
  int way = b->vx ? num_angle(b->vx, b->vy) : UP;
  heading = (heading + num_clamp(num_turn(heading, way), -38, 38)) & (TURN - 1);
  pitch = heading;
  if (b->vy < 600 && bite(16, 22) && jaws != weir_bites){
    set_jaws(weir_bites);
    jaws_time = 17;
  }
  smash(x, y, 25);
  if (may_graze(b)) for (int k = 0; k < 8; k++) if (link_y[k] < surface()) beast_strike(link_x[k], link_y[k], CELLS(14), hard(8));
  if (b->c == 0 || b->vy < 0 || neck_y < num_min(surface() + CELLS(14), hall_floor - CELLS(LEAP_LANDS))) return;
  burst(neck_x, surface(), 3);
  if (answers) sound_play(SFX_LAND, 256, 90);
  answers = 0;
  speed = 1300;
  if (again && !is_drowned() && !play.died){
    again--;
    hurried = 1;
    beast_go(b, WEIR_DIVES);
  } else rest(b, pause());
}

/* Its head comes out of the water where he is not, and spits. */
#define SPIT_AWAY 130                /* cells from him */
#define SPIT_HIGH 68                 /* cells: how far its neck is out of the water, so that it sees over the galleries */
#define SPIT_FIRST 50                /* ticks until the first one */
#define SPIT_EVERY 11
#define SPIT_GAPES 30                /* ticks that its mouth stays open after the last one, */
#define SPIT_STAYS 54                /* and that it stays up */
static void rises(struct Beast* b){
  if (b->timer == 1) b->a = num_clamp(wick.x + b->e * CELLS(SPIT_AWAY), hall_left + CELLS(64), hall_right - CELLS(64));
  int x = b->a + b->e * CELLS(26);
  int y = surface() + CELLS(48);
  swim(x, y, 1300, 26);
  look(wick.x, wick.y, 80);
  if (apart(neck_x, neck_y, x, y) > CELLS(38) && b->timer < 100) return;
  b->f = 0;
  burst(b->a, surface(), 2);
  beast_go(b, WEIR_SPITS);
}

/* It sinks back into the water the way it came out of it, and looks at him all the
 * while. */
static void withdraws(struct Beast* b, int points){
  back_up(points);
  look(wick.x, wick.y, 230);
  if (neck_y < surface() + CELLS(24)) return;
  heading = b->e > 0 ? 0 : TURN / 2;
  speed = 700;
  rest(b, pause());
}

/* One ball of water out of its mouth at him, the nth of a row: they spread a little. */
static void spit(struct Beast* b, int n){
  int x;
  int y;
  int vx;
  int vy;
  mouth_at(HEAD_LONG - 16, &x, &y);
  beast_lob(b, 44, 38, &vx, &vy);
  struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, x, y, vx + (n % 3 - 1) * 170, vy - (n & 1) * 90, hard(9), 200);
  s->mat = WATER;
  s->size = 1800;
  s->colour = C_WATER;
  sound_play(SFX_SPAT, 230, 190);
  splash_at(x, y, 9, 700);
}

/* It spits three times, or five later on, its mouth open all the while, looks at him
 * for a while longer, and backs into the water. */
static void spews(struct Beast* b){
  int t = b->timer;
  if (b->f){
    withdraws(b, b->f);
    return;
  }
  int shots = third == 1 ? 3 : 5;
  int last = SPIT_FIRST + shots * SPIT_EVERY;
  int x = b->a;
  int y = surface() - CELLS(SPIT_HIGH) + (num_sin(t * 9) >> 2);
  neck_x += num_clamp((x - neck_x) / 9, -900, 900);
  neck_y += num_clamp((y - neck_y) / 9, -900, 900);
  heading = (b->e > 0 ? TURN / 2 : 0) & (TURN - 1);
  look(wick.x, wick.y, 230);
  if (t == 16){
    set_jaws(weir_gapes);
    sound_play(SFX_WARN, 220, 200);
    sound_play(SFX_SLURP, 230, 110);
  }
  if (t > 16 && t < SPIT_FIRST) glare = 2;
  if (t >= SPIT_FIRST && t < last && (t - SPIT_FIRST) % SPIT_EVERY == 0) spit(b, (t - SPIT_FIRST) / SPIT_EVERY);
  if (t == last + SPIT_GAPES) set_jaws(weir_looks);
  if (t < last + SPIT_STAYS) return;
  burst(neck_x, surface(), 2);
  b->f = 1;
}

/* It races through the hall just below the surface, and pushes a wave before it. The wall throws that back; and when it has
 * thrown itself down on the floor the last of the water runs away from there in a low one. */
#define CREST_HIGH 66                /* cells: it washes over the stones, but not over the planks */
#define CREST_AHEAD 76               /* cells before its neck */
#define CREST_HARM 11
#define RACE_WARNS 46
#define ECHO_PILES 26                /* ticks for which the water piles up at the wall before that throws it back, */
#define ECHO_PILED 26                /* cells: so high, which is below the lever there. On its way it grows to */
#define ECHO_HIGH 50                 /* and hurts nobody before that: whoever stands at the wall is behind it */
#define ECHO_FAST 1350               /* 1/256 cells in a tick */
#define ECHO_TICKS 144               /* that all this takes, to the other end: it is alone in the hall until then */
#define LOW_HIGH 18                  /* cells: what it stirs up on the floor when it throws itself down there */
#define LOW_FAST 1900
#define LOW_HARM 8

/* What a wave does on its way: it splashes, and carries along whoever is as low as that, if it does any harm. */
static void crest_runs(int t, int harm){
  if (t % 5 == 0) splash_at(crest_x, surface() - CELLS(crest_high), 6, 700);
  if (t % 3 == 0 && stands == FULL) scene_edit(EDIT_POUR, crest_x >> 8, (surface() >> 8) - crest_high + 8, 4, WATER, 120);
  if (t % 16 == 0) sound_play(SFX_SPLASH, 180, 120);
  if (harm && num_abs(wick.x - crest_x) < CELLS(20) && wick.y > surface() - CELLS(crest_high + 4) && wick.y < surface() + CELLS(16) && beast_strike(crest_x, wick.y, CELLS(24), hard(harm)))
    hero_throw(&wick, crest_way * 1000, -500, 12);
}

/* Has it come to the end of the hall? */
static int crest_ends(void){ return crest_x <= hall_left + CELLS(16) || crest_x >= hall_right - CELLS(16); }

/* From now on a wave runs that way by itself. */
static void let_run(int x, int high, int way){
  crest_x = x;
  crest_high = high;
  crest_way = way;
  echo = 1;
}

/* It does so until it gets to a wall, or the water goes away under it or comes back. The one that a wall throws back piles
 * up there first. */
static void tick_echo(void){
  static int stood;                  /* the water, when it began */
  if (!echo || !crest_high){
    echo = 0;
    return;
  }
  if (echo == 1) stood = stands;
  int harm = LOW_HARM;
  if (stands != FULL) crest_x += crest_way * LOW_FAST;
  else if (echo < ECHO_PILES){
    crest_high = num_max(ECHO_PILED * echo / ECHO_PILES, 1);
    harm = 0;
  } else {
    if (echo == ECHO_PILES) sound_play(SFX_DASH, 190, 110);
    crest_high = num_min(crest_high + 2, ECHO_HIGH);
    crest_x += crest_way * ECHO_FAST;
    harm = crest_high < ECHO_HIGH ? 0 : CREST_HARM;
  }
  crest_runs(echo++, harm);
  if (!crest_ends() && stands == stood) return;
  burst(num_clamp(crest_x, hall_left + CELLS(12), hall_right - CELLS(12)), surface(), 2);
  crest_high = 0;
}

/* First it swims to the end of the hall, on the side he is not. */
static void nears(struct Beast* b){
  int x = b->e > 0 ? hall_right - CELLS(56) : hall_left + CELLS(56);
  swim(x, surface() + CELLS(30), 1600, 26);
  look(x, neck_y, 0);
  if (apart(neck_x, neck_y, x, surface() + CELLS(30)) > CELLS(44) && b->timer < 110) return;
  crest_way = -b->e;
  beast_go(b, WEIR_RACES);
}

/* It shows itself at the end of the hall, and then comes with the wave, which carries
 * him along if he is as low as that. */
static void races(struct Beast* b){
  int t = b->timer;
  int y = surface() + CELLS(22);
  if (t < RACE_WARNS){
    if (t == 1){
      sound_play(SFX_WARN, 230, 220);
      sound_play(SFX_ROAR, 230, 220);
    }
    glare = 2;
    swim(b->e > 0 ? hall_right - CELLS(80) : hall_left + CELLS(80), y, 260, 44);
    crest_high = t / 4;
    crest_x = neck_x + crest_way * CELLS(CREST_AHEAD / 2 + t / 2);
    look(neck_x + crest_way * CELLS(100), neck_y, 300);
    return;
  }
  if (t == RACE_WARNS) sound_play(SFX_DASH, 256, 110);
  swim(neck_x + crest_way * CELLS(120), y, 1560, 30);
  look(neck_x + crest_way * CELLS(100), neck_y, 0);
  crest_high = num_min(crest_high + 2, CREST_HIGH);
  crest_x = neck_x + crest_way * CELLS(CREST_AHEAD);
  crest_runs(t, CREST_HARM);
  if (!crest_ends() && t < 200) return;
  burst(num_clamp(crest_x, hall_left + CELLS(12), hall_right - CELLS(12)), surface(), 4);
  crest_high = 0;
  if (!game_bites()){
    rest(b, pause());
    return;
  }
  let_run(num_clamp(crest_x, hall_left + CELLS(17), hall_right - CELLS(17)), 1, -crest_way);
  rest(b, ECHO_TICKS);
}

/* Through the water at him: it slows down, looks, and shoots forward. */
#define HUNT_LOCKS 12                /* so long before that it does not turn any more: whoever swims across its way gets off it */
#define HUNT_LEADS 3                 /* ticks of his way that it reckons with */
#define HUNT_RUSH 26
static void hunts(struct Beast* b){
  int t = b->timer;
  if (t < HUNT_LOOKS){
    if (t == 1){
      sound_play(SFX_WARN, 220, 200);
      set_jaws(weir_gapes);
    }
    glare = 2;
    if (t < HUNT_LOOKS - HUNT_LOCKS){
      swim(wick.x, wick.y, 480, 30);
      look(wick.x, wick.y, 150);
      return;
    }
    if (t == HUNT_LOOKS - HUNT_LOCKS) b->a = toward(neck_x, neck_y, wick.x + wick.vx * HUNT_LEADS, wick.y + wick.vy * HUNT_LEADS);
    heading = (heading + num_clamp(num_turn(heading, b->a), -40, 40)) & (TURN - 1);
    pitch = (pitch + num_clamp(num_turn(pitch, b->a), -40, 40)) & (TURN - 1);
    speed = num_toward(speed, 120, 40);
    neck_x += num_cos(heading) * speed >> 12;
    neck_y += num_sin(heading) * speed >> 12;
    return;
  }
  if (t == HUNT_LOOKS){
    heading = b->a;
    pitch = heading;
    speed = 1500;
    sound_play(SFX_DASH, 230, 130);
    sound_play(SFX_ROAR, 200, 230);
  }
  swim(neck_x + num_cos(heading) * 8, neck_y + num_sin(heading) * 8, 2300, 0);
  look(neck_x, neck_y, 0);
  if (bite(14, 22) || t == HUNT_LOOKS + HUNT_RUSH){
    set_jaws(weir_bites);
    jaws_time = 17;
    b->b = 60;
    beast_go(b, WEIR_ROAMS);
  }
}

/* ---- On the floor ---- */

#define STRANDS 86                   /* cells: with less water than that it lies on the floor */
#define LIES_TICKS 440
#define LIES_LONGER 160              /* on "gentle" */
#define LIES_SEEN 90                 /* the first time the picture goes down to it for so many ticks */
#define LIES_STILL 60                /* and it keeps still for so many afterwards */
#define SNAP_LOCKS 24
#define SNAP_TICKS 78
#define BUCK_WARNS 34
#define BUCK_HURRIES 4               /* ticks less when it does so again at once */
#define BUCK_HIGH 34                 /* cells */

/* There is too little water left to swim in: it falls to the floor, and from where its
 * links are now they move into coils. */
static void strand(struct Beast* b){
  for (int k = 0; k < LINKS_ALL; k++){
    from_x[k] = link_x[k];
    from_y[k] = link_y[k];
  }
  coil_way = neck_x > link_x[LINKS_ALL / 2] ? 1 : -1;
  coil_x = coil_way > 0 ? num_clamp(neck_x, hall_left + CELLS(COIL_WIDE + 14), hall_right - CELLS(96)) : num_clamp(neck_x, hall_left + CELLS(96), hall_right - CELLS(COIL_WIDE + 14));
  coil_time = 0;
  lies = 0;
  reach_x = 0;
  reach_y = 0;
  hop = 0;
  crest_high = 0;
  boils = 0;
  answers = 0;
  b->b = 0;
  b->c = 0;
  if (!(told & SEEN_BELLY)){
    told |= SEEN_BELLY;
    b->b = LIES_STILL;
    if (wick.y < hall_floor - CELLS(SCREEN_H - 40)) show(coil_x - coil_way * CELLS(COIL_WIDE / 3), hall_floor - CELLS(100), LIES_SEEN);
  }
  set_jaws(weir_looks);
  sound_play(SFX_CRY + 2, 240, 290);
  beast_go(b, WEIR_LIES);
}

/* Its head draws back, and strikes at where he was. */
static void snap(struct Beast* b){
  int t = ++b->d;
  if (t == 1){
    sound_play(SFX_WARN, 220, 230);
    set_jaws(weir_bites);
  }
  if (t < SNAP_LOCKS + 6) glare = 2;
  if (t < SNAP_LOCKS){
    reach_x += (-coil_way * CELLS(24) - reach_x) / 7;
    reach_y += (-CELLS(44) - reach_y) / 7;
    /* As far as its neck lets it. */
    int dx = num_clamp(wick.x - coil_x, -30000, 30000);
    int dy = num_clamp(wick.y - coil_y, -30000, 30000);
    int l = num_length(dx, dy) + 1;
    int go = num_clamp(l - CELLS(40), 0, CELLS(105));
    b->vx = dx * (go >> 4) / l << 4;
    b->vy = dy * (go >> 4) / l << 4;
    if (t == SNAP_LOCKS - 8) jaws_time = 8;
    return;
  }
  if (t < SNAP_LOCKS + 14){
    if (t == SNAP_LOCKS) sound_play(SFX_DASH, 230, 150);
    reach_x += (b->vx - reach_x) / 3;
    reach_y += (b->vy - reach_y) / 3;
    bite(13, 21);
    if (t == SNAP_LOCKS + 8) sound_play(SFX_CLANG, 230, 130);
    return;
  }
  reach_x -= reach_x / 14;
  reach_y -= reach_y / 14;
  if (t > SNAP_TICKS) b->c = 0;
}

/* What is heard before it throws itself up. */
static void growls(void){
  sound_play(SFX_WARN, 220, 140);
  sound_play(SFX_ROAR, 160, 170);
}

/* It throws itself up, and comes down with all its weight: whoever is on the
 * floor beside it feels that. In the second third what is left of the water runs away
 * from there in a low wave, towards him: one leap that is late enough is over both. */
static void buck(struct Beast* b){
  int t = ++b->d;
  if (t == 1) growls();
  if (t < BUCK_WARNS){
    glare = 2;
    if (t % 4 == 0) spark_burst(SPARK_DUST, coil_x - coil_way * num_random(CELLS(COIL_WIDE)), hall_floor - CELLS(4), 3, 500, 0, -300, 24, skin_mix(120, 180, 180, 0), 1);
    return;
  }
  int up = t - BUCK_WARNS;
  hop = num_sin(up * 26) * BUCK_HIGH >> 4;
  if (up < 20) return;
  hop = 0;
  b->c = 0;
  if (again){
    /* And once more, right away. */
    again = 0;
    b->c = 2;
    b->d = BUCK_HURRIES;
    growls();
  }
  game_shake(1900);
  if (flame_shaken()) teach_keys(KEYS_HOLD, HOLD_SHOWN);
  sound_play(SFX_LAND, 256, 90);
  sound_play(SFX_CRUMBLE, 220, 130);
  int from = coil_way > 0 ? coil_x - CELLS(COIL_WIDE) : coil_x;
  for (int i = 0; i < 26; i++) spark_add(SPARK_DUST, from + num_random(CELLS(COIL_WIDE)), hall_floor - CELLS(3), num_spread(500), -num_random(700), 30 + num_random(20), skin_mix(130, 170, 166, 0), 1 + i % 3);
  if (wick.x > from - CELLS(36) && wick.x < from + CELLS(COIL_WIDE + 36) && wick.y > hall_floor - CELLS(22)) beast_strike(wick.x, hall_floor, CELLS(24), hard(10));
  if (third == 2 && game_bites()) let_run(coil_x, LOW_HIGH, wick.x < coil_x ? -1 : 1);
}

/* It writhes, belly up, until it has had enough of that, or lost enough. */
static void lies_there(struct Beast* b){
  if (sight) b->timer = num_min(b->timer, 70);             /* his time begins when he can see it */
  int t = b->timer;
  lies = num_min(lies + 6, 256);
  if (lies > 130) bare = num_min(bare + 6, 256);
  coil_time += b->c == 2 ? 22 : 6;
  if (b->c == 0){
    reach_x -= reach_x / 12;
    reach_y += ((num_sin(t * 13) >> 1) - reach_y) / 12;
    if (t > 80 && --b->b <= 0){
      int ahead = (wick.x - coil_x) * coil_way;
      b->b = third == 2 && game_bites() ? 32 + num_random(28) : 46 + num_random(40);
      again = third == 2 && game_bites();
      b->c = ahead > -CELLS(20) && ahead < CELLS(170) && wick.y > hall_floor - CELLS(120) ? 1 : 2;
      b->d = 0;
    }
  } else if (b->c == 1) snap(b);
  else buck(b);
  heading = coil_way > 0 ? 0 : TURN / 2;
  look(wick.x, wick.y, 210);
  if (t == 40) tell(TELL_BELLY, belly_hint);
  if (!spent && (b->c || t <= LIES_TICKS + (saved.level == 0) * LIES_LONGER)) return;
  game_past(belly_hint);
  hop = 0;
  set_jaws(weir_gapes);
  beast_go(b, WEIR_REARS);
}

#define REARS_CALLS 42               /* ticks until the water hears it */
#define RISE_TICKS 230               /* that it takes to the galleries, */
#define EBB_TICKS 126                /* and from the ceiling back to them */
#define LEVER_WAITS 170              /* if it has teeth: that long he has to hold out there before a lever can be pulled */
#define LEVER_NEVER 100000
#define FLOOD_TICKS 330              /* that it stands at the ceiling, unless the tide comes before that */
#define MIDDLE_WIDE 64               /* cells to either side of the middle: there was the pillar, which does not come back */
/* It calls for the water, which comes and brings back what is broken of the galleries. When it has lost all that this
 * third is there for the next one begins: it tears out what he has pulled, and the water rises higher. */
static void call_water(struct Beast* b){
  if (spent && third < 3){
    third++;
    sluice_break(SLUICE_WEIR, third - 1);
    spared = play.flame;
  }
  spent = 0;
  answers = 0;
  sluice_shut(SLUICE_WEIR);
  if (game_bites()) sluice_waits(SLUICE_WEIR, third == 1 ? RISE_TICKS + LEVER_WAITS : LEVER_NEVER);
  cistern_mend(hall_left >> 8, (middle >> 8) - MIDDLE_WIDE);
  cistern_mend((middle >> 8) + MIDDLE_WIDE, hall_right >> 8);
  surge = FLOOD_TICKS;
  tides = 0;
  send(third == 1 ? FULL : DROWNED, third == 3 ? FALLS : COMES_BACK);
  if (third == 2) tell(TELL_VAULT, "It lets all the water in. Hold up: over the ceiling there is air, and a fire.");
}

/* Then it swims again. In the last third nothing shall be in his way up to the cupola. */
static void swims_on(struct Beast* b){
  speed = 500;
  rest(b, game_bites() ? 90 : 130);
  if (third < 3) return;
  for (int y = 0; y < 5; y++) for (int x = -2; x <= 2; x++) scene_edit(EDIT_TURN, (middle >> 8) + x * 32, pool->rows[FULL] - 40 + y * 28, 22, BRICK, WATER);
  beast_go(b, WEIR_FLOODS);
}

/* It raises its head and roars until there is water again. Then it swims on from where
 * it lies. */
static void rears(struct Beast* b){
  int t = b->timer;
  bare = num_max(bare - 7, 0);
  coil_time += 4;
  heading = coil_way > 0 ? 0 : TURN / 2;
  look(neck_x + coil_way * CELLS(60), neck_y - CELLS(90), 200);
  if (t < 70){
    reach_x += (coil_way * CELLS(16) - reach_x) / 9;
    reach_y += (-CELLS(74) - reach_y) / 9;
    glare = 2;
    if (t == 10) sound_play(SFX_CRY + 2, 256, 230);
    if (t > 10 && t % 6 == 0) game_shake(1200);
  } else {
    reach_x -= reach_x / 12;
    reach_y -= reach_y / 12;
  }
  if (t == 70) set_jaws(weir_looks);
  if (t == REARS_CALLS) call_water(b);
  if (t < 70 || surface() > hall_floor - CELLS(STRANDS + 8)) return;
  roll = coil_way * 256;
  retrace();
  lies = 0;
  swims_on(b);
}

/* If it is out of the water it falls into it. Returns 1 as long as it does. */
static int falls_back(struct Beast* b){
  if (neck_y >= surface()) return 0;
  b->vy += LEAP_FALLS;
  neck_y += b->vy;
  if (neck_y >= surface()) burst(neck_x, surface(), 3);
  return 1;
}

/* The same when it was in the water that it has lost enough: it comes round, roars, and
 * goes down. */
static void rages(struct Beast* b){
  int t = b->timer;
  bare = num_max(bare - 14, 0);
  glare = 2;
  if (t == 1) b->vy = 0;
  if (!falls_back(b)) swim(neck_x + num_cos(heading) * 8, surface() + CELLS(24), 300, 10);
  look(neck_x + num_cos(heading) * 8, neck_y - CELLS(90), 200);
  if (t == 1) set_jaws(weir_gapes);
  if (t == 10) sound_play(SFX_CRY + 2, 256, 230);
  if (t > 10 && t % 6 == 0) game_shake(1200);
  if (t < REARS_CALLS) return;
  call_water(b);
  swims_on(b);
}

/* ---- The last third ---- */

/* Is he where air is left? */
static int in_cupola(void){
  return wick.y < hall_roof && num_abs(wick.x - middle) < CELLS(pool->w[PART_CUPOLA] / 2 + LEDGE_WIDE);
}

/* Whatever stands or lies in the way of the water when it carries him, at a place in the hall, is gone. */
#define WAY_R 14                     /* cells */
static void make_way(int x, int y){
  x = num_clamp(x, hall_left + CELLS(WAY_R), hall_right - CELLS(WAY_R)) >> 8;
  y = num_clamp(y, hall_roof + CELLS(WAY_R), hall_floor - CELLS(WAY_R)) >> 8;
  scene_edit(EDIT_TURN, x, y, WAY_R, BRICK, WATER);
  scene_edit(EDIT_TURN, x, y, WAY_R, WOOD, WATER);
  scene_edit(EDIT_TURN, x, y, WAY_R, RUBBLE, WATER);
}

/* The water carries him along, out of a vault that fills up, or from below up into
 * the cupola. */
#define CARRIES 640                  /* 1/256 cells in a tick */
#define CARRY_FEELS 2600
static void carry_him(void){
  if (wick.wet < 4 || play.died || in_cupola()) return;
  if (wick.mode == HERO_HOLDS) hero_throw(&wick, 0, 0, 10);
  int beside = num_abs(wick.x - middle) > CELLS(pool->w[PART_CUPOLA] / 2 - 14);
  int dx = num_clamp(middle - wick.x, -CARRIES, CARRIES);
  int dy = beside && wick.y < hall_roof + CELLS(14) ? CARRIES : beside && wick.y < hall_roof + CELLS(30) ? 0 : -CARRIES;
  int x = wick.x + (dx > 0 ? CARRY_FEELS : -CARRY_FEELS);
  int y = wick.y + (dy > 0 ? CARRY_FEELS : -CARRY_FEELS);
  if (!grip_firm(x, wick.y)) wick.x += dx;
  if (!grip_firm(wick.x, y)) wick.y += dy;
  if (play.time % 6 || wick.y < hall_roof) return;
  if (grip_firm(x, wick.y)) make_way(x, wick.y);
  if (grip_firm(wick.x, y)) make_way(wick.x, y);
}

/* Everything fills up, and he is let alone until he has got to the cupola. */
static void floods(struct Beast* b){
  roam(900);
  play.flame = num_max(play.flame, spared);
  play.safe = num_max(play.safe, 30);
  carry_him();
  if (!is_drowned()) return;
  if (stands != BELL) bell = pool->y[PART_HALL] << 8;
  stands = BELL;
  if (bell >> 8 <= pool_row() && (in_cupola() || b->timer > 900)) rest(b, 100);
}

/* The water goes on rising in the cupola, up to the ledges. */
static void fill_cupola(void){
  if (tide) return;
  bell = num_max(bell - 300, pool_row() << 8);
  if (pool->goal != bell >> 8) water_go(pool, bell >> 8, 340);
}

/* Fire has got into its mouth, or a ring of fire has struck its head: for a while it
 * knows nothing. */
#define REEL_TICKS 180
#define REEL_SHORTER 40              /* as long as there are levers, */
#define REEL_LONGER 100              /* and after the great tide */
#define REEL_HIGH 6                  /* cells that its neck is out of the water then: nobody shall shoot at the edge of his own ledge */
#define REEL_R 86                    /* cells from him to its head */
static void reel(struct Beast* b){
  sound_play(SFX_CRY + 2, 256, 320);
  game_stop(6);
  game_shake(1700);
  spark_fire(SPARK_SPARK, b->x, b->y, 50, 1500, 0, 0, saved.hue);
  knocks = 0;
  crest_high = 0;
  boils = 0;
  b->vy = 0;
  b->c = 0;
  tide = num_max(tide, 0);
  answers = 0;
  game_learnt(mouth_hint);
  set_jaws(weir_gapes);
  beast_go(b, WEIR_REELS);
  if (great != 1) return;
  great = 2;
  b->timer = -REEL_LONGER;
}

/* It falls back into the water, and then lies on it with its belly up until it comes round or has lost enough. */
static void reels(struct Beast* b){
  int t = b->timer;
  if (t < REEL_TICKS - (third < 3) * REEL_SHORTER && !spent){
    bare = num_min(bare + 14, 256);
    if (!b->c) b->c = !falls_back(b);
    else neck_y += num_clamp((surface() - CELLS(REEL_HIGH) + (num_sin(t * 12) >> 3) - neck_y) / 12, -700, 700);
    neck_x += num_clamp((open_at(neck_x) - neck_x) / 16, -300, 300);
    heading = (heading + (num_cos(heading) > 0 ? 3 : -3)) & (TURN - 1);
    pitch = (pitch + num_clamp(num_turn(pitch, num_cos(heading) > 0 ? -60 : TURN / 2 + 60), -8, 8)) & (TURN - 1);
    if (t % 3 == 0) spark_add(SPARK_FLAKE, b->x + num_spread(4000), b->y, num_spread(100), -400 - num_random(200), 40, skin_mix(180, 236, 240, 0), 1 + (t % 2));
    return;
  }
  bare = num_max(bare - 14, 0);
  if (bare) return;
  set_jaws(weir_looks);
  speed = 400;
  rest(b, 70);
}

/* It goes down into the dark, and does not come up again before that many ticks. */
#define SINK_TICKS 250
#define SINK_AGAIN 120               /* it is quicker after it has missed */
static void sink(struct Beast* b, int ticks){
  crest_high = 0;
  boils = 0;
  tide = num_max(tide, 0);
  set_jaws(weir_looks);
  beast_go(b, WEIR_SINKS);
  b->timer = SINK_TICKS - ticks;
}

/* Nothing happens; then there are two eyes. */
static void sinks(struct Beast* b){
  int t = b->timer;
  if (t == 1) sound_music(MUSIC_NONE);
  if (t == 90) game_hint("It comes once more. Into its throat, with whatever still burns.");
  bare = num_max(bare - 10, 0);
  glow = num_max(glow - 4, 0);
  swim(middle + num_sin(t * 6) * 10, hall_floor - CELLS(40), 900, 20);
  look(neck_x, neck_y, 0);
  if (t > 110 && t % 36 == 0) sound_play(SFX_LAND, 200, 70);
  if (t < SINK_TICKS) return;
  aim_x = open_at(wick.x);
  b->vy = 0;
  b->c = 0;
  b->f = 0;
  throat = 0;
  set_jaws(weir_gapes);
  sound_play(SFX_ROAR, 256, 120);
  beast_go(b, WEIR_RETURNS);
}

/* The last fire goes down its throat. From now on it cannot do anything to him, and if
 * he was an ember he is one no more. */
#define THROAT_OUT 18                /* cells that its mouth is above the water when all that begins to end */
#define KINDLES 8                    /* points */
static int swallows(struct Beast* b){
  if (throat) return 1;
  int x;
  int y;
  throat = 1;
  if (play.ember) flame_gain(KINDLES);
  mouth_at(MOUTH_FAR, &x, &y);
  sound_play(SFX_BLAST_BIG, 256, 200);
  sound_play(SFX_ROAR, 256, 90);
  spark_fire(SPARK_SPARK, x, y, 60, 2100, 0, 400, saved.hue);
  spark_fire(SPARK_SPARK, x, y, 40, 900, 0, -1200, HUE_CARBON);
  game_flash(150);
  game_stop(16);
  game_taught();
  return 1;
}

/* ---- The great tide ---- */

/* The pool draws back and comes up three times on end, each time higher: the last one leaves air only under the dome. It is
 * the eel that stirs it up, and then it shoots up itself where he hangs, right into the stone. */
#define HEAVES 3
static int heave_deep[3] = {30, 30, 44};
static int heave_over[3] = {26, 34, 47};
#define HEAVE_ROARS 44               /* ticks, before all that */
#define HEAVE_DRAWS 48               /* from the first sign to each surge, */
#define HEAVE_EBBS 50                /* and from there to the next sign */
#define HEAVE_BOILS 58               /* before it shoots up */
static void heaves(struct Beast* b){
  int t = b->timer;
  bare = num_max(bare - 14, 0);
  if (b->c == 0){
    glare = 2;
    if (t == 1){
      b->vy = 0;
      set_jaws(weir_gapes);
    }
    if (!falls_back(b)) swim(neck_x + num_cos(heading) * 8, surface() + CELLS(24), 300, 10);
    look(neck_x + num_cos(heading) * 8, neck_y - CELLS(90), 200);
    if (t == 8) sound_play(SFX_CRY + 2, 256, 200);
    if (t > 8 && t % 6 == 0) game_shake(1300);
    if (t < HEAVE_ROARS) return;
    set_jaws(weir_looks);
    b->c = 1;
    b->timer = 0;
  } else if (b->c <= HEAVES){
    roam(1100 + b->c * 150);
    glare = 2;
    if (t == 1) draw_back(heave_deep[b->c - 1]);
    if (t < HEAVE_DRAWS) trembles(t);
    if (t == HEAVE_DRAWS) surges(heave_over[b->c - 1]);
    if (t < HEAVE_DRAWS + HEAVE_EBBS) return;
    b->c++;
    b->timer = 0;
  } else {
    if (t == 1){
      aim_x = open_at(wick.x);
      sound_play(SFX_WARN, 240, 150);
      sound_play(SFX_ROAR, 200, 90);
      set_jaws(weir_gapes);
    }
    stands_under(t, HEAVE_BOILS);
    if (t < HEAVE_BOILS || (num_abs(aim_x - neck_x) > CELLS(8) && t < LURK_LATEST)) return;
    b->vx = 0;
    b->c = 0;
    b->f = 0;
    b->vy = -1300;
    sound_play(SFX_ROAR, 256, 190);
    beast_go(b, WEIR_LEAPS);
  }
}

/* Straight up at him out of the pool, its mouth wide open. Above the water it has to
 * stretch, and its head turns to where he is: that is the time to throw fire into it. If
 * nothing gets there it draws back a little and strikes where he was a moment ago. Then its teeth are in the stone for a
 * while, and its mouth is open. After the last time it goes down only to come again. */
#define RETURN_STRETCHES 150         /* 1/256 cells in a tick, above the water */
#define RETURN_GAPES 84              /* ticks that its mouth hangs open there, */
#define RETURN_LONGER 50             /* so many more the last time, and on "gentle" */
#define RETURN_SPITS 40              /* ticks until it begins to spit from there, except the last time */
#define RETURN_EVERY 16
#define RETURN_LEANS 150             /* how far its head turns to one side */
#define RETURN_FINDS 72              /* cells from its teeth: an ember that near is swallowed */
#define RETURN_LUNGES 9              /* ticks for which it shoots forward */
#define RETURN_LUNGE 1100
#define RETURN_WIDE 30               /* cells around its teeth */
/* With all it has: */
#define TEETH_GAPES 96
#define TEETH_SPITS 24
#define TEETH_EVERY 11
#define TEETH_AIMS 36                /* ticks before it strikes its head draws back, */
#define TEETH_BACK 14                /* for so many, */
#define TEETH_LOCKS 18               /* and so long before that it does not turn any more */
#define TEETH_LEANS 230              /* it reaches all of both niches */
#define TEETH_WIDE 18                 /* so that he is safe under the ceiling when it strikes at the floor, and the other way round */
#define TEETH_NEXT 32                /* when it strikes twice: ticks between that */
#define TEETH_STUCK 54               /* that it hangs there after it has missed */
static void returns(struct Beast* b){
  int x;
  int y;
  int teeth = game_bites() && !finale;
  int gapes = teeth ? TEETH_GAPES : RETURN_GAPES + (finale || saved.level == 0) * RETURN_LONGER;
  int aims = teeth ? gapes - TEETH_AIMS : gapes;
  int first = teeth ? TEETH_SPITS : RETURN_SPITS;
  int every = teeth ? TEETH_EVERY : RETURN_EVERY;
  if (b->f){
    withdraws(b, b->f);
    return;
  }
  if (finale) glow = num_min(glow + 8, 256);
  glare = 2;
  head_at(HEAD_LONG, &x, &y);
  if (!b->c){
    aim_x += num_clamp(open_at(wick.x) - aim_x, -300, 300);
    heading = (heading + num_clamp(num_turn(heading, UP), -30, 30)) & (TURN - 1);
    pitch = heading;
    b->vy = num_toward(b->vy, -RETURN_FAST, 16);
    if (y <= surface()){
      b->c = 1;
      burst(x, surface(), 4);
      sound_play(SFX_CRY + 2, 256, 256);
    }
  } else {
    int most = teeth ? TEETH_LEANS : RETURN_LEANS;
    int lean = num_clamp(num_turn(UP, toward(neck_x, neck_y, wick.x, wick.y)), -most, most);
    b->c++;
    b->vy = num_toward(b->vy, !teeth || b->c <= aims ? -RETURN_STRETCHES : b->c < aims + TEETH_BACK ? RETURN_STRETCHES * 2 : 0, 260);
    if (!teeth || b->c < gapes - TEETH_LOCKS) pitch = (pitch + num_clamp(num_turn(pitch, UP + lean), -5, 5)) & (TURN - 1);
    if (teeth && b->c == aims){
      sound_play(SFX_WARN, 240, 240);
      sound_play(SFX_ROAR, 230, 260);
    }
  }
  if (b->c <= gapes) boil(num_min(b->timer * 3, 256));
  if (b->timer % 5 == 0) game_shake(300 + num_min(b->timer, 100) * 10);
  if (!finale && b->c >= first && b->c <= aims && (b->c - first) % every == 0) spit(b, b->c / every);
  if (b->c <= gapes || throat){
    neck_x += num_clamp(aim_x - neck_x, -500, 500);
    if (b->c > gapes - TEETH_NEXT && b->c < gapes - TEETH_LOCKS) neck_y += num_clamp((roof_at(aim_x) + CELLS(HEAD_LONG + 22) - neck_y) / 6, -600, 600);
    neck_y = num_max(neck_y + b->vy, roof_at(aim_x) + CELLS(HEAD_LONG + 6));
    if (!throat || y > surface() - CELLS(THROAT_OUT)) return;
    boils = 0;
    glare = 0;
    spared = play.flame;
    beast_go(b, WEIR_ENDS);
    return;
  }
  /* It strikes. An ember that it gets hold of is the fire that was missing. */
  int n = b->c - gapes;
  if (n == 1){
    sound_play(SFX_DASH, 256, 110);
    if (finale && play.ember && apart(x, y, wick.x, wick.y) < CELLS(RETURN_FINDS)){
      swallows(b);
      b->life = 1;
      return;
    }
    set_jaws(weir_bites);
    jaws_time = 10;
  }
  if (n <= RETURN_LUNGES){
    neck_x += num_cos(pitch) * (RETURN_LUNGE >> 4) >> 8;
    neck_y += num_sin(pitch) * (RETURN_LUNGE >> 4) >> 8;
    bite(16, teeth ? TEETH_WIDE : RETURN_WIDE);
    if (n < RETURN_LUNGES) return;
    sound_play(SFX_CLANG, 256, 110);
    boils = 0;
    if (teeth && lunges > 0){
      /* Not yet: it draws back, and strikes once more. */
      lunges--;
      b->c = gapes - TEETH_NEXT;
      set_jaws(weir_gapes);
      sound_play(SFX_WARN, 240, 260);
      return;
    }
    if (finale){
      burst(x, surface(), 3);
      sink(b, SINK_AGAIN);
      return;
    }
  }
  if (teeth && n < RETURN_LUNGES + TEETH_STUCK){
    if (n == RETURN_LUNGES + 4) set_jaws(weir_gapes);
    stuck = 1;
    glare = 0;
    return;
  }
  b->e = pitch > UP ? 1 : -1;
  b->f = 2;
}

/* The drain cannot hold what comes down on it. The water goes, and takes the eel
 * with it: its head first, and link after link. */
#define END_BURNS 56                 /* ticks: that long there is fire in its throat, */
#define END_BREAKS 80                /* and then the floor gives way */
#define END_MOUTH 230                /* its head is at the hole */
#define END_WIDE 120                 /* cells: how far it is swung around above that */
#define END_FALL 1900                /* 1/256 cells in a tick */
#define END_BELOW 34                 /* ticks after its last fin: it is heard from far below, */
#define END_QUIET 100                /* and the picture leaves the empty hall */
#define END_INSIDE 18                /* until he is so many cells inside its edge, */
#define END_LONGEST 260              /* or this has gone by */
static void ends(struct Beast* b){
  int t = b->timer;
  int drain = PART_DRAIN;
  play.held = 1;
  play.safe = num_max(play.safe, 30);
  play.flame = num_max(play.flame, spared);
  glow = num_max(glow - 3, 0);
  if (t < END_BREAKS){
    int x;
    int y;
    mouth_at(MOUTH_FAR, &x, &y);
    if (t < END_BURNS) for (int i = 0; i < 3; i++) spark_add(SPARK_EMBER, x + num_spread(CELLS(9)), y, num_spread(260), -300 - num_random(900), 20 + num_random(18), fire_tone(HUE_CARBON, 4 + num_random(3)), 1 + (i < 2));
    bare = num_min(bare + 6, 256);
    neck_y = num_min(neck_y + num_min(t * 12, 400), hall_floor - CELLS(120));
    neck_x += (middle + CELLS(40) - neck_x) / 40;
    if (t == 40) set_jaws(weir_looks);
    return;
  }
  play.look[0] = middle >> 8;
  play.look[1] = num_max((neck_y >> 8) - 40, (wick.y >> 8) + 10);
  if (t == END_BREAKS){
    scene_edit(EDIT_BOX, pool->x[drain], pool->y[drain], pool->w[drain], TILE, 0);
    send(GONE, 900);
    game_shake(2800);
    sound_play(SFX_BLAST_BIG, 256, 130);
    sound_play(SFX_CRUMBLE, 256, 110);
    for (int i = 0; i < 50; i++) spark_add(SPARK_SPARK, middle + num_spread(CELLS(40)), hall_floor, num_spread(900), -num_random(1500), 40 + num_random(40), fire_tone(HUE_CARBON, 5), 1 + i % 2);
    b->e = neck_y;
    b->f = 0;
    b->c = 0;
  }
  if (t < END_MOUTH){
    int part = (t - END_BREAKS) * 256 / (END_MOUTH - END_BREAKS);
    int wide = END_WIDE * (256 - part) >> 8;
    b->f += 9 + part / 14;                               /* it goes round faster and faster */
    neck_x += (middle + (num_cos(b->f) * wide >> 4) - neck_x) / 5;
    neck_y = b->e + (hall_floor - CELLS(8) - b->e >> 8) * part;
    struct Way* was = &way[(way_at - 4) & (WAY - 1)];
    pitch = (pitch + num_clamp(num_turn(pitch, toward(was->x, was->y, neck_x, neck_y)), -50, 50)) & (TURN - 1);
  } else {
    neck_x += (middle - neck_x) / 4;
    neck_y += END_FALL;
    pitch = TURN / 4;
    if (t % 9 == 0) sound_play(SFX_SLURP, 200, 150 - (t - END_MOUTH));
    if (t % 7 == 0) game_shake(700);
  }
  /* What is left of the water goes round the hole. */
  for (int i = 0; i < 5; i++){
    int off = num_spread(CELLS(150));
    int y = num_max(surface(), hall_floor - CELLS(130)) + num_random(CELLS(60));
    if (y < hall_floor) spark_add(SPARK_DUST, middle + off, y, -off / 30, 200, 22, skin_mix(150, 214, 220, 0), 1 + (i & 1));
  }
  if (link_y[LINKS_ALL - 1] < hall_floor + CELLS(24) || t < END_MOUTH + 20) return;
  /* The last fin has slipped through. For a moment there is only the empty hall. */
  b->c++;
  if (b->c == END_BELOW){
    sound_play(SFX_BOSS_DIES, 190, 120);
    game_shake(1300);
    mote_embers(middle, hall_floor - CELLS(40), 190);
    mote_add(MOTE_FLAME, middle, hall_floor - CELLS(30), 16);
    splash_at(middle, hall_floor, 40, 1500);
  }
  if (b->c < END_QUIET) return;
  play.look[0] = 0;
  if (game_near(wick.x, wick.y, -END_INSIDE) || b->c > END_LONGEST) b->doomed = 1;
}

/* He can move again. */
static void weir_dies(struct Beast* b){
  game_note(word_boss_end[play.stratum]);
  play.held = 0;
  play.look[0] = 0;
}

/* ---- All of it ---- */

/* What is said to him at the beginning of a try when he has lost to it often enough, one line each time: first what most
 * have not found out yet. */
#define ADVICE 5
static char* advice[ADVICE] = {
  "A green lamp: that lever can be pulled. Any fire does it, from afar as well.",
  "Its scales turn every fire. What glows can be hurt: its belly, and its open mouth.",
  "When the hall fills up, hold up. Over the ceiling there is air, and a fire.",
  "It bleeds fire while it lies on its back. Stand close, and that is yours.",
  "At the very end any fire will do. Wait for the mouth."
};

/* The water of the map says how large its hall is. It begins on the floor, stretched
 * out to its full length. The picture may show some of the stone above the cupola, or what is
 * said up there would stand on top of him. */
#define SHOWS_ABOVE 32               /* cells */
static void weir_begin(struct Beast* b){
  int back = CELLS(18);
  pool = water_named("weir");
  if (!pool || pool->parts <= PART_DRAIN) return;
  play.arena[1] -= SHOWS_ABOVE;
  hall_left = CELLS(pool->x[PART_HALL]);
  hall_right = hall_left + CELLS(pool->w[PART_HALL]);
  hall_roof = CELLS(pool->y[PART_HALL]);
  hall_floor = hall_roof + CELLS(pool->h[PART_HALL]);
  middle = (hall_left + hall_right) / 2;
  for (int k = 0; k < LINKS_ALL; k++){
    link_back[k] = back;
    back += is_large(k + 1) ? CELLS(23) : CELLS(19);
  }
  /* It comes along the floor. */
  neck_x = hall_left + CELLS(90);
  neck_y = hall_floor - CELLS(50);
  roll = -256;
  head_roll = -256;
  for (int k = 0; k < LINKS_ALL; k++){
    link_x[k] = neck_x + link_back[k];
    link_y[k] = neck_y;
  }
  retrace();
  weir = b;
  third = 1;
  stands = FULL;
  surge = 0;
  speed = 600;
  pitch = heading;
  bare = 0;
  lies = 0;
  glow = 256;
  glare = 0;
  boils = 0;
  crest_high = 0;
  blood = 0;
  spent = 0;
  sodium_next = 0;
  knocks = 0;
  sight = 0;
  finale = 0;
  throat = 0;
  again = 0;
  hurried = 0;
  answers = 0;
  echo = 0;
  tide = 0;
  tides = 0;
  great = 0;
  stuck = 0;
  lunges = 0;
  for (int k = 0; k < WOUNDS; k++) wounds[k] = 0;
  b->d = -1;
  if (game_tries() >= TRIES_SILENT) game_teach(advice[(game_tries() - TRIES_SILENT) % ADVICE]);
  turn_at = 5;
  centre_x = middle;
  ring_was = play.form_cool;
  set_jaws(weir_looks);
  b->shown = 1;
}

/* It winds around the pillar on which he has landed, goes back to a wall, and
 * strikes. */
#define COME_TURNS 180               /* ticks, */
#define COME_TURNS_AGAIN 90          /* and when he has seen it before */
#define COME_AIMS 44                 /* before it strikes */
#define COME_PIECES 13               /* in which the pillar falls, up and down from there, */
#define COME_PIECE 22                /* cells each, */
#define COME_WIDE 26                 /* beside one another, */
#define COME_NEXT 3                  /* ticks after one another */
#define COME_CHIPS 5
#define COME_FLASH 14                /* ticks */
static int struck_y;                 /* where its skull hit the pillar */

/* A part of the pillar is gone, far rows of parts below that place: blocks, chips
 * and dust, or bubbles where it stood in water. */
static void shatter(int y, int far){
  int wet = CELLS(y) > surface();
  int wide = 0;
  for (int i = -2; i <= 2; i++){
    int x = (middle >> 8) + i * COME_WIDE;
    int firm = 0;
    for (int k = 0; k < 12; k++) if (CELL_MAT(world_at(x + (k % 3 - 1) * COME_WIDE / 2, y + k / 3 * 8 - 8)) == BRICK) firm = 1;
    if (!firm) continue;
    wide++;
    scene_edit(EDIT_TURN, x, y, COME_PIECE, BRICK, wet ? WATER : AIR);
    for (int k = 0; k < COME_CHIPS; k++){
      int cx = CELLS(x + num_spread(14));
      int cy = CELLS(y + num_spread(12));
      int vx = num_spread(1100) + 300;
      if (wet) spark_add(SPARK_FLAKE, cx, cy, vx, num_spread(500), 40 + num_random(30), skin_mix(170, 226, 232, 0), 1 + (k & 1));
      else {
        spark_carry(cx, cy, vx, -num_random(1500), sim_fresh(RUBBLE, num_random(1 << 30)));
        spark_add(SPARK_DUST, cx, cy, vx / 2, -num_random(300), 40 + num_random(50), k & 1 ? skin_mix(150, 166, 154, 0) : skin_mix(96, 118, 108, 0), 1 + k % 3);
        spark_add(SPARK_DUST, cx, cy, num_spread(500), -num_random(900), 60 + num_random(60), skin_mix(120, 138, 126, 0), 2);
      }
    }
  }
  if (wide) for (int i = 0; i < 1 + wide; i++) throw_block(middle + num_spread(CELLS(wide * COME_WIDE / 2)), CELLS(y), num_spread(700) + 260, num_spread(200) - (wet ? 0 : 500), 900 + num_random(1000));
}

/* Its first appearance in three steps, counted in b->c: around the pillar, back to a
 * wall to take aim, and through the pillar, which falls to pieces after it. The first time
 * the picture shows it from the floor of the hall; whoever has seen that waits less. */
#define COME_SEEN 130                /* ticks */
static void comes(struct Beast* b){
  int t = b->timer;
  int y = surface() + CELLS(36);
  if (t == 1 && b->c == 0){
    if (cistern_works(SEEN_WEIR)) b->timer = COME_TURNS - COME_TURNS_AGAIN;
    else {
      cistern_make(SEEN_WEIR);
      show(middle, hall_floor - CELLS(150), COME_SEEN);
    }
  }
  if (b->c == 0){
    if (t < COME_TURNS){
      roam(900);
      return;
    }
    swim(hall_left + CELLS(80), y, 1500, 34);
    look(neck_x, neck_y, 0);
    if (apart(neck_x, neck_y, hall_left + CELLS(80), y) > CELLS(52) && t < COME_TURNS + 100) return;
    b->c = 1;
    b->timer = 0;
    sound_play(SFX_CRY + 2, 256, 256);
    set_jaws(weir_gapes);
    return;
  }
  if (b->c == 1){
    /* It takes aim. The bricks know. */
    glare = 2;
    neck_y += num_clamp((y - neck_y) / 10, -700, 700);
    swim(neck_x + CELLS(100), neck_y, t < COME_AIMS ? 200 : 2500, 34);
    look(neck_x, neck_y, 0);
    if (t % 5 == 0) spark_burst(SPARK_DUST, middle + num_spread(CELLS(40)), CELLS(pool->rows[FULL] - 30), 3, 300, 0, 60, 40, skin_mix(110, 130, 120, 0), 1 + (t & 1));
    if (t % 7 == 0) game_shake(300 + t * 12);
    if (neck_x + CELLS(HEAD_LONG) < middle) return;
    b->c = 2;
    b->timer = 0;
    game_stop(7);
    game_shake(2800);
    sound_play(SFX_CRUMBLE, 256, 110);
    sound_play(SFX_BLAST, 256, 130);
    set_jaws(weir_bites);
    jaws_time = 17;
    return;
  }
  int n = (t - 1) / COME_NEXT;
  if ((t - 1) % COME_NEXT == 0 && n <= COME_PIECES){
    if (n == 0) struck_y = y;
    for (int up = n == 0; up <= 1; up++){
      int at = (struck_y >> 8) + (up ? -n : n) * COME_PIECE;
      if (at < (hall_floor >> 8) && at > (hall_roof >> 8) + 60) shatter(at, up ? -n : n);
    }
    sound_play(SFX_CRUMBLE, 200, 200 + num_random(60));
    game_shake(1400);
  }
  swim(hall_right - CELLS(70), y + CELLS(40), 1500, 14);
  look(neck_x, neck_y, 0);
  if (t < 40) return;
  rest(b, game_bites() ? 90 : 130);
  if (game_bites()) sluice_waits(SLUICE_WEIR, 90 + LEVER_WAITS);
}

/* Its back cuts the surface. */
static void foam(void){
  if (speed < 600 || is_drowned()) return;
  for (int k = play.time % 3; k < LINKS_LARGE; k += 3){
    if (num_abs(link_y[k] - surface() - CELLS(14)) > CELLS(16) || !game_near(link_x[k], surface(), 10)) continue;
    spark_add(SPARK_DUST, link_x[k] + num_spread(2400), surface(), num_spread(260) - num_cos(link_a[k]) / 16, -num_random(speed / 3), 16 + num_random(14), skin_mix(176, 228, 226, 0), 1 + (k == 0));
  }
}

/* What it does now. */
#define LEVER_TELLS 40               /* ticks after its first appearance */
#define ANSWER_DEEP 150              /* cells of water that it takes for a leap at whoever has emptied the hall */
static void act(struct Beast* b){
  int state = b->state;
  if (state == WEIR_COMES) comes(b);
  else if (state == WEIR_ROAMS){
    roam(800 + third * 70);
    if (third == 1 && b->timer == LEVER_TELLS && stands == FULL) tell(TELL_LEVER, "Follow the green lights to a lever. Pull it, with E or any fire, and this hall runs empty.");
    if (third == 2 && b->timer >= LEVER_TELLS && stands == FULL && pool->level == pool->goal) tell(TELL_OTHER, "It has torn out one of the levers. The green lights run to the other one.");
    if (answers && !play.died && surface() < hall_floor - CELLS(ANSWER_DEEP)){
      answers = 2;
      again = 0;
      hurried = 0;
      beast_go(b, WEIR_DIVES);
    } else if (b->b > 0) b->b--;
    else if (stands != EMPTY && !play.died){
      if (wick.wet > 4 && wick.y > num_max(surface(), hall_roof) + CELLS(10) && third < 3) beast_go(b, WEIR_HUNTS);
      else if (pool->level == pool->goal || third == 3) choose(b);
    }
  }
  else if (state == WEIR_DIVES) dives(b);
  else if (state == WEIR_LURKS) lurks(b);
  else if (state == WEIR_LEAPS) leaps(b);
  else if (state == WEIR_RISES) rises(b);
  else if (state == WEIR_SPITS) spews(b);
  else if (state == WEIR_NEARS) nears(b);
  else if (state == WEIR_RACES) races(b);
  else if (state == WEIR_HUNTS) hunts(b);
  else if (state == WEIR_LIES) lies_there(b);
  else if (state == WEIR_REARS) rears(b);
  else if (state == WEIR_FLOODS) floods(b);
  else if (state == WEIR_REELS) reels(b);
  else if (state == WEIR_SINKS) sinks(b);
  else if (state == WEIR_RETURNS) returns(b);
  else if (state == WEIR_RAGES) rages(b);
  else if (state == WEIR_HEAVES) heaves(b);
  else ends(b);
}

/* May the falling water strand it now, or does it have something to finish? */
static int may_strand(int state){
  return answers < 2 && (state == WEIR_ROAMS || (state >= WEIR_DIVES && state <= WEIR_HUNTS && state != WEIR_LEAPS) || state == WEIR_REELS);
}

/* Is it doing something that a blow into its mouth can end? */
static int may_reel(int state){
  return state == WEIR_LEAPS || state == WEIR_HUNTS || state == WEIR_LURKS || state == WEIR_DIVES || state == WEIR_ROAMS || state == WEIR_SPITS || (state == WEIR_RETURNS && !finale);
}

/* He holds out his fire in all directions at once. */
static int ring_strikes(struct Beast* b){
  int now = saved.form == FORM_NOVA && play.form_cool > ring_was;
  ring_was = play.form_cool;
  return now && apart(b->x, b->y, wick.x, wick.y) < CELLS(REEL_R);
}

/* It has lost what this third was there for, wherever that happened. */
static void has_enough(struct Beast* b){
  int state = b->state;
  if (third == 3 && game_bites() && !great){
    spent = 0;
    great = 1;
    boils = 0;
    tide = num_max(tide, 0);
    b->c = 0;
    beast_go(b, WEIR_HEAVES);
  } else if (third == 3){
    spent = 0;
    finale = 1;
    sink(b, SINK_TICKS);
  } else if (state != WEIR_LIES && state != WEIR_REARS && state != WEIR_RAGES) beast_go(b, WEIR_RAGES);
}

/* Its tick: his ring of fire, what it is doing, what the water does about it, and then
 * where its body has to be. */
#define KNOCK_LASTS 10               /* ticks after which a point of `knocks` is forgotten */
#define DOUSES 30                    /* and after which the water puts out what still burns in it */
static void weir_think(struct Beast* b){
  if (!pool || pool->parts <= PART_DRAIN) return;
  if (glare) glare--;
  tick_blocks();
  jaws_time++;
  boils = num_max(boils - 12, 0);
  if (ring_strikes(b)){
    if (b->state == WEIR_RETURNS && finale){
      swallows(b);
      b->life = 1;
    } else if (may_reel(b->state)) reel(b);
  }
  if (knocks && b->age % KNOCK_LASTS == 0) knocks--;
  if (spent) has_enough(b);
  act(b);
  if (third < 3){
    if (stands == FULL && b->state != WEIR_COMES && sluice_open(SLUICE_WEIR)){
      send(EMPTY, FALLS);
      game_taught();
      answers = game_bites();
    }
    if (stands == DROWNED && is_drowned() && (--surge <= 0 || tides) && !tide){
      send(FULL, 260);
      if (game_bites()) sluice_waits(SLUICE_WEIR, EBB_TICKS + LEVER_WAITS);
    }
    if (stands == EMPTY && surface() > hall_floor - CELLS(STRANDS) && may_strand(b->state)) strand(b);
  } else if (stands == BELL) fill_cupola();
  tick_echo();
  tick_tide();
  if ((stands == DROWNED || stands == BELL) && b->age % DOUSES == 0) cistern_douse(pool->level);
  if (b->state == WEIR_LIES || (b->state == WEIR_REARS && lies)) coil(205 + (num_sin(b->timer * 11) >> 8));
  else {
    int side = num_cos(heading);
    if (b->state != WEIR_REELS && b->state != WEIR_ENDS) roll = num_toward(roll, side > 900 ? 256 : side < -900 ? -256 : roll < 0 ? -256 : 256, 22);
    if (b->state == WEIR_ROAMS || b->state == WEIR_DIVES) bare = num_max(bare - 10, 0);
    trace();
    follow();
    foam();
  }
  int side = lies ? coil_way * 256 : roll;
  head_roll = num_toward(head_roll, bare < 128 ? side : -side, 24);
  lean_links();
  head_at(28, &b->x, &b->y);
  b->facing = num_cos(pitch) < 0 ? -1 : 1;
  if (wick.wet > 3 && may_graze(b) && b->age % 4 == 0){
    int k = weir_touches(b, wick.x, wick.y, 600) - 2;
    if (k >= 0) beast_strike(link_x[k], link_y[k], CELLS(24), hard(7));
  }
}

/* Fire in its open mouth stuns it when there is enough of that at a time. */
#define KNOCKS 9                     /* points into its mouth that make it roll over, */
#define KNOCKS_LAST 24               /* and in the last third; */
#define KNOCKS_TEETH 24              /* or, if it has teeth, */
#define KNOCKS_GAPES 150             /* and in the last third as long as they are not in the stone */
static int knocks_for(int state){
  if (!game_bites()) return third < 3 ? KNOCKS : KNOCKS_LAST;
  if (third < 3) return KNOCKS_TEETH;
  return state == WEIR_RETURNS && stuck ? KNOCKS : KNOCKS_GAPES;
}

/* What it loses by a blow at a place: nothing where there are scales, all of it on the side of its belly and in its open
 * mouth. When it has turned over it is belly wherever one looks. The last time it comes up there is nothing left but to
 * swallow what is thrown at it, whatever that is. */
#define STRUCK_MOST 40               /* points of one blow */
#define SODIUM_HARM 21               /* of the first of five pieces of sodium; the others do one point each, */
#define SODIUM_EVERY 16              /* if they come within so many ticks */
#define BLOOD_MOTE 68                /* points of harm for a bit of its fire, */
#define BLOOD_DEAR 225               /* or, if it has teeth */
#define WOUND_MOST 90
static int weir_struck(struct Beast* b, int points, int hue, int x, int y){
  int state = b->state;
  if (throat || state == WEIR_COMES || state == WEIR_ENDS || state == WEIR_FLOODS || state == WEIR_SINKS || state == WEIR_HEAVES) return 0;
  int mouth = in_mouth(x, y, CELLS(6));
  int part = weir_touches(b, x, y, CELLS(6));              /* 2 for its first link */
  if (finale) return mouth ? b->life : 0;
  if (spent || (!mouth && bare < 128 && (part < 2 || !at_belly(part - 2, x, y)))){
    if (points > 2) sound_play(SFX_CLANG, 130, 170);
    return 0;
  }
  points = num_min(points, STRUCK_MOST);
  if (hue == HUE_SODIUM && points > 1){
    points = b->age < sodium_next ? 1 : SODIUM_HARM;
    if (points > 1) sodium_next = b->age + SODIUM_EVERY;
  }
  if (mouth && may_reel(state)){
    knocks += points;
    if (knocks >= knocks_for(state)) reel(b);
  }
  /* Each third ends where it shall. */
  int left = left_of(b);
  if (points >= left){
    points = num_max(left, 0);
    spent = 1;
  }
  int k = part < 2 ? WOUND_HEAD : part - 2;
  wounds[k] = num_min(wounds[k] + points, WOUND_MOST);
  blood += points;
  int mote = game_bites() ? BLOOD_DEAR : BLOOD_MOTE;
  while (blood >= mote){
    blood -= mote;
    mote_add(MOTE_FLAME, x, num_min(y, hall_floor - CELLS(10)), 2);
  }
  return points;
}

/* ---- Its picture ---- */

/* Draw a part with its joint there. back: the part is painted the other way round. A link
 * that turns over shows its side for a moment. */
static void fit(int part, int k, int dx, int dy, int back, int more, int size){
  int r = rolled(k);
  int tall = size * num_max(num_abs(r), THINNEST) >> 8;
  int a = link_a[k];
  int x;
  int y;
  spot(k, dx, dy, &x, &y);
  if (r >= 0) skin_part(part, x, y, a + more, back, size, tall);
  else skin_part(part, x, y, a - more - TURN / 2, !back, size, tall);
}

/* A gash in the belly of link k or in its jaw, burnt at its edges, with fire in it: the more harm was done there the longer
 * and the wider. */
#define WOUND_SHOWS 8                /* points */
static void draw_wound(struct Beast* b, int k){
  int w = wounds[k];
  int x;
  int y;
  int a;
  if (w < WOUND_SHOWS) return;
  if (k == WOUND_HEAD){
    a = pitch + (head_roll < 0 ? -JAWS_LEAN : JAWS_LEAN);
    x = neck_x + num_cos(a) * 20 / 16;
    y = neck_y + num_sin(a) * 20 / 16;
  } else {
    a = link_a[k] + k * 41 % 90 - 45;
    spot(k, k % 3 * 4 - 4, is_large(k) ? 11 : 7, &x, &y);
  }
  int l = 900 + w * 18;
  int dx = num_cos(a) * l >> 12;
  int dy = num_sin(a) * l >> 12;
  skin_layer++;
  skin_limb(x - dx, y - dy, 300, x + dx / 3, y + dy / 3, 560 + w * 7, SKIN_GLOOM);
  skin_limb(x + dx / 3, y + dy / 3, 560 + w * 7, x + dx, y + dy, 260, SKIN_GLOOM);
  skin_layer++;
  int heat = 3 + (num_sin(b->age * 11 + k * 200) > 0) + (w > WOUND_MOST / 2);
  skin_limb(x - dx * 2 / 3, y - dy * 2 / 3, 130, x + dx / 3, y + dy / 3, 280 + w * 4, SKIN_FIRE(HUE_STRONTIUM, heat));
  skin_limb(x + dx / 3, y + dy / 3, 280 + w * 4, x + dx * 3 / 4, y + dy * 3 / 4, 130, SKIN_FIRE(HUE_STRONTIUM, heat));
  skin_layer++;
}

/* The fire in its throat, behind its teeth: tongues that begin deep between its jaws, and brighter and shorter ones on
 * them. far: cells that they reach out. */
#define THROAT_DEEP 30               /* cells from its neck */
static void draw_throat(struct Beast* b, int hue, int far){
  int x;
  int y;
  mouth_at(THROAT_DEEP, &x, &y);
  skin_open();
  for (int i = 0; i < 7; i++){
    int shell = i / 3;                                     /* three outside, three in those, and one within */
    int a = pitch + (head_roll < 0 ? JAWS_LEAN : -JAWS_LEAN) + (shell < 2 ? (i % 3 - 1) * 62 : 0) + (num_sin(b->age * 31 + i * 340) >> 7);
    int l = far * (3 - shell) / 3 + (num_sin(b->age * 47 + i * 271) * far >> 14);
    if (i % 3 == 0) skin_layer++;
    skin_limb(x, y, 2300 - shell * 520, x + (num_cos(a) * l >> 4), y + (num_sin(a) * l >> 4), 260, SKIN_FIRE(hue, 2 + shell * 2));
  }
  skin_close(0);
}

/* Can it be seen? Not what has gone down the drain. */
static int is_seen(int k){
  return link_y[k] < hall_floor + CELLS(16) && game_near(link_x[k], link_y[k], 36);
}

/* Between the walls? */
static int in_hall(int x){ return x > hall_left && x < hall_right; }

/* The water stands up before it: a long back, and a front that curls over. */
#define CREST_SLICES 15
#define CREST_SLICE 5                /* cells */
static void draw_crest(void){
  int y = surface();
  skin_open();
  for (int i = CREST_SLICES - 1; i >= 0; i--){
    int far = CREST_SLICES - i;
    int h = crest_high * (far * far + 60) / (CREST_SLICES * CREST_SLICES + 60) + (num_sin(play.time * 26 + i * 170) >> 11);
    int x = crest_x - crest_way * CELLS(i * CREST_SLICE);
    int lean = i < 5 ? crest_way * CELLS(h) * (5 - i) / 20 : 0;
    if (in_hall(x)) skin_limb(x, y + CELLS(5), 2300, x + lean, y - CELLS(h - 9), 2300, C_WATER);
  }
  int h = crest_high;
  int tip = crest_x + crest_way * CELLS(h) / 4;
  skin_limb(tip, y - CELLS(h - 7), 1900, tip + crest_way * CELLS(h) / 5, y - CELLS(h * 7 / 8), 900, C_WATER);
  skin_layer = 2;
  for (int i = 0; i < 9; i++){
    int back = CELLS(h) / 5 - CELLS(i * 7);
    int up = i == 0 ? h * 3 / 4 : h * (30 - i * 2) / 30;
    if (in_hall(tip + crest_way * back)) skin_ball(tip + crest_way * back, y - CELLS(up) + (num_sin(play.time * 50 + i * 330) >> 3), 760 - i * 50, C_FOAM);
  }
  skin_close(0);
  fire_lamp(crest_x, y - CELLS(crest_high / 2), 18, HUE_CRYOLITE, 560);
}

/* From the tail to the head, so that what is in front lies on top, and then what
 * glows. */
static void weir_draw(struct Beast* b){
  if (!pool || pool->parts <= PART_DRAIN) return;
  int c = num_cos(pitch);
  int s = num_sin(pitch);
  int back = head_roll < 0 ? 1 : -1;                       /* on which side of its head its eye is, as seen along it */
  int on_floor = stands != FULL;                           /* that wave runs before it, not behind */
  if (crest_high > 2 && !on_floor) draw_crest();
  draw_blocks();
  int lit = 160 + (glow * (180 + (num_sin(b->age * 9) >> 6)) >> 8);
  int burns = throat && (b->state != WEIR_ENDS || b->timer < END_BURNS);      /* his fire is in its throat, */
  int gapes = jaws == weir_gapes && jaws_time > 6 && !spent && b->state != WEIR_COMES;      /* or its own can be seen there */
  int left = b->state == WEIR_ENDS ? 256 - b->timer * 256 / END_BURNS : 256;
  for (int g = 3; g >= 0; g--){
    if (g == 0 && (burns || gapes)) draw_throat(b, burns ? HUE_CARBON : HUE_STRONTIUM, burns ? 10 + (left >> 3) + (left >> 4) : 26);
    skin_open();
    for (int k = g * 6 + 5; k >= g * 6; k--){
      if (k == LINKS_ALL - 1 || !is_seen(k)) continue;
      int sway = 34 * num_sin(b->age * 14 + k * 163) / 4096;
      fit(part_fin, k, 7, is_large(k) ? -19 : -12, 1, sway, (is_large(k) ? 256 : 172) * (k & 1 ? 200 : 256) >> 8);
    }
    for (int k = g * 6 + 5; k >= g * 6; k--){
      if (!is_seen(k)) continue;
      if (k == LINKS_ALL - 1) fit(part_tail, k, 0, 0, 1, 0, 256);
      else fit(is_large(k) ? part_link : part_thin, k, 0, 0, 0, 0, 256);
      draw_wound(b, k);
    }
    if (g == 0 && neck_y < hall_floor + CELLS(10)){
      act_squash(256, num_max(num_abs(head_roll), THINNEST));
      act_draw(jaws, jaws == weir_looks ? b->age : jaws_time, neck_x, neck_y, pitch - (back > 0 ? TURN / 2 : 0), back > 0, 256);
      draw_wound(b, WOUND_HEAD);
    }
    skin_close(b->flash / 2);
  }
  if (crest_high > 2 && on_floor) draw_crest();
  /* The fire in its belly, and its eye. */
  if (glow > 40) for (int k = 1; k < LINKS_ALL - 1; k += 4) if (is_seen(k)) fire_lamp(link_x[k], link_y[k], bare > 128 ? 15 : 9, HUE_STRONTIUM, (bare > 128 ? 5 : 3) * lit / 2);
  int x = neck_x + (27 * c - back * 14 * s >> 4);
  int y = neck_y + (27 * s + back * 14 * c >> 4);
  if (neck_y > hall_floor) return;
  int hx;
  int hy;
  mouth_at(MOUTH_FAR - 8, &hx, &hy);
  if (burns) fire_lamp(hx, hy, 38, HUE_CARBON, 400 + left * 9);
  else if (gapes) fire_lamp(hx, hy, 26, HUE_STRONTIUM, 1100 + (num_sin(b->age * 24) >> 4));
  if (glare){
    skin_open();
    skin_ball(x, y, 900 + (num_sin(b->age * 90) >> 5), SKIN_FIRE(HUE_STRONTIUM, 6));
    skin_layer = 2;
    skin_ball(x, y, 480, SKIN_WHITE);
    skin_close(0);
    fire_lamp(x, y, 20, HUE_STRONTIUM, 1500);
  } else fire_lamp(x, y, 12, HUE_CRYOLITE, 200 + glow * 2);
  if (b->state == WEIR_COMES && b->c == 2 && b->timer < COME_FLASH) fire_lamp(middle, struck_y, 60, HUE_SODIUM, (COME_FLASH - b->timer) * 400);
  if (boils > 30) fire_lamp(aim_x, surface() + CELLS(20), 8 + boils / 20, HUE_STRONTIUM, boils * 5);
}

/* ---- For stratum3.c ---- */

static struct Kind* kind_weir;

/* What belongs to the fight and is not the eel: the lights along the wall. */
void cistern_weir_draw(void){
  if (weir && third < 3) sluice_rows(SLUICE_WEIR, middle);
}

/* While it is not there the hall fills up to the galleries again, or is empty for good.
 * Then what still runs to the broken drain is gone there, too: a puddle in the funnel
 * that the pillar has torn into the floor would put out whoever comes to look. */
#define DRAIN_TICKS 8
#define DRAIN_NEAR 120               /* cells from the edge of the picture */
#define DRAIN_TORN 32                /* cells of floor on either side */
void cistern_weir_tick(void){
  tick_sight();
  if (weir && weir->kind != kind_weir) weir = NULL;
  if (weir) return;
  pool = water_named("weir");
  if (!pool || pool->parts <= PART_DRAIN) return;
  if (tide > 0) for (int row = tide_top; row < ledge_row(); row++) fill_niches(row, INTO_AIR);
  tide = 0;
  if (saved.lamps[play.stratum] & LIT_BOSS){
    if (play.time % DRAIN_TICKS == 0 && game_near(CELLS(pool->x[PART_DRAIN]), CELLS(pool->y[PART_DRAIN]), DRAIN_NEAR))
      scene_edit(EDIT_SWAP, pool->x[PART_DRAIN] - DRAIN_TORN, pool->y[PART_DRAIN], pool->w[PART_DRAIN] + DRAIN_TORN * 2, pool->h[PART_DRAIN], WATER | AIR << COL_SHIFT);
    return;
  }
  if (pool->goal == pool->rows[FULL]) return;
  water_go(pool, pool->rows[FULL], GOES_BACK);
  pool->speed = pool->goal > pool->level ? GOES_BACK : -GOES_BACK;
}

int cistern_wave(int* x, int* way){
  int high = weir && !(echo && echo < ECHO_PILES && stands == FULL) ? crest_high : 0;
  if (x) *x = crest_x >> 8;
  if (way) *way = high ? crest_way : 0;
  return high;
}

void cistern_weir(void){
  way = (struct Way*)plat_shared_pages(WAY * sizeof(struct Way));
  kind_weir = beast_kind("weir", 1750, CELLS(SKULL_R), 0, weir_think, weir_draw);
  kind_weir->flags = KIND_BOSS | KIND_WET | KIND_SWIMS | KIND_PACED;
  kind_weir->begin = weir_begin;
  kind_weir->touches = weir_touches;
  kind_weir->struck = weir_struck;
  kind_weir->ends = swallows;
  kind_weir->dies = weir_dies;
  kind_weir->line = "Its scales turn every fire. What glows can be hurt: its belly, and its open mouth.";
}
