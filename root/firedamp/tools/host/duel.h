/* A player for fights, for the script word "duel" of play.c, which includes this
 * file. It has the keys and the pointer of a player and looks at what a player can
 * see; what is on its way it sees only after some ticks, and it makes up its mind
 * a few times a second. How careful it is can be chosen, to see how hard a fight is
 * for people who are not. */
#include "../../stratum6.h"

#define DUEL_THINKS 6                /* ticks between two decisions */
#define DUEL_HAND 30                 /* pixels the pointer moves in a tick */
#define DUEL_BUSY 12                 /* ticks that a leap or a dash takes it */
#define DUEL_DASHES 28               /* ticks from one dash to the next */
static int duel_hue = 16;            /* ticks after which it has understood which salt is wanted, and burns it */
static int duel_wide;                /* and so many cells beside its enemy it points at the most */
#define DUEL_AIMS 24                 /* ticks until it points a little elsewhere */

#define DUEL_DEEDS 8
/* What it can do next, as keys. */
struct Deed {
  int x;
  int leap;
  int dash;
};
static struct Deed duel_deeds[DUEL_DEEDS] = {{0, 0, 0}, {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 1, 0}, {1, 1, 0}, {-1, 0, 1}, {1, 0, 1}};

/* Whether a place (1/256 cells) is in the picture, or not further than `more` cells
 * outside. */
static int duel_on_screen(int x, int y, int more){
  return x >> 8 > scene->view.x - more && x >> 8 < scene->view.x + SCREEN_W + more && y >> 8 > scene->view.y - more && y >> 8 < scene->view.y + SCREEN_H + more;
}

/* The enemy to fire at: the nearest that can be seen. */
static struct Beast* duel_whom(void){
  struct Beast* best = NULL;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->life <= 0 || (b->kind->flags & KIND_CALM) || !duel_on_screen(b->x, b->y, 0)) continue;
    if ((b->kind->flags & KIND_HIDDEN) && !b->shown) continue;
    if (!b->sees && !(b->kind->flags & KIND_BOSS)) continue;
    if (!best || b->far < best->far) best = b;
  }
  return best;
}

/* How much it would hurt to do something, from now on. */
static int duel_cost(struct Deed* d){
  int cost = 0;
  int x = wick.x;
  int y = wick.y;
  int vx = wick.vx;
  int vy = wick.vy;
  int floor = land_floor(x >> 8, y >> 8) * 256 - 1100;
  int dash = d->dash ? 11 : 0;
  int free = num_max(d->leap || d->dash ? DUEL_BUSY + 2 : DUEL_THINKS + 2, d->dash ? DUEL_DASHES : wick.dash_rest);
  if (d->leap) vy = -1130;
  for (int t = 1; t <= 34; t++){
    if (dash){
      dash--;
      vx = d->x * 1500;
      vy = 0;
    } else {
      vx = num_toward(vx, d->x * 575, 60);
      vy += 50;
    }
    if (!grip_firm(x + vx * 3, y)) x += vx;
    y += vy;
    if (y > floor){
      y = floor;
      vy = 0;
    }
    /* A ring that comes only when he can dash again is no trouble: then he goes through it. And he leaps and it falls so fast
     * that it would pass between two looks that are further apart. */
    if (!dash && t < free) cost += foes_danger(x, y, t) * (50 - t) / 16;
    if (t % 3) continue;
    int hurt = choir_danger(x, y, t) + echo_danger(x, y, t);
    for (int i = 0; i < BEASTS; i++){
      struct Beast* b = &beasts[i];
      if (!b->kind || !b->kind->touch || !b->shown && (b->kind->flags & KIND_HIDDEN)) continue;
      int near = b->kind->radius + 2600;
      if (num_abs(b->x + b->vx * t - x) < near && num_abs(b->y + b->vy * t - y) < near) hurt += b->kind->touch;
    }
    /* What is far off may still turn out differently. */
    cost += hurt * (50 - t) / 8;
  }
  return cost;
}

/* Where the flame goes in a fight, 1/16 points: blows by what the enemy at the time was
 * doing, and everything that is taken little by little. */
#define DUEL_STATES 16
static int duel_blows[DUEL_STATES];
static int duel_seeps;

/* From here on it is counted anew. */
static void duel_forgets(void){
  for (int i = 0; i < DUEL_STATES; i++) duel_blows[i] = 0;
  duel_seeps = 0;
}

/* Note down what this tick has cost, if there was more flame before it. */
static void duel_count(int had, struct Beast* b){
  int lost = had - play.flame;
  if (lost >= 64) duel_blows[b ? b->state & (DUEL_STATES - 1) : 0] += lost;
  else if (lost > 0) duel_seeps += lost;
}

/* Fight for at most n ticks, or until nobody has been about for two seconds. care:
 * of 100 decisions, those for which it looks at what is coming. Returns the least
 * flame it has had. */
static int duel_for(int n, int care){
  int least = play.flame;
  int alone = 0;
  int wanted = -1;                   /* the salt it thinks of, */
  int since = 0;                     /* and for how long */
  int deed = 0;
  int busy = 0;                      /* ticks until it can do something else */
  int strafe = 1;
  unsigned dice = n * 7919 + care;
  for (int i = 0; i < n && alive && !play.died; i++){
    struct Beast* b = duel_whom();
    alone = b || play.arena[2] ? 0 : alone + 1;
    if (alone > 120) break;
    int hue = choir_yields(1);
    int only = b ? foes_yields(b) : -1;                    /* this salt or none */
    if (only >= 0) hue = only;
    else if (b && !(b->kind->flags & KIND_BOSS)){
      hue = HUE_CARBON;
      for (int h = 1; h < HUES; h++) if (saved.salts >> h & b->kind->weak >> h & 1) hue = h;
    }
    since = hue == wanted ? since + 1 : 0;
    wanted = hue;
    for (int h = 0; h < 8; h++) host_key('1' + h, hue == h && since > duel_hue && saved.hue != hue && i % 4 == 0);
    if (b){
      int lead = num_min(num_max(b->far, 1) * 256 / 1450, 40);
      unsigned off = (play.time / DUEL_AIMS + 1) * 2654435761u;
      int px = ((b->x + b->vx * lead / 2 >> 8) - scene->view.x + (int)(off >> 8 & 255) % (duel_wide * 2 + 1) - duel_wide) * 2;
      int py = ((b->y + b->vy * lead / 2 >> 8) - scene->view.y + (int)(off >> 20) % (duel_wide * 2 + 1) - duel_wide) * 2;
      input_x += num_clamp(px - input_x, -DUEL_HAND, DUEL_HAND);
      input_y += num_clamp(py - input_y, -DUEL_HAND, DUEL_HAND);
      input_moved = host_frames;
    }
    /* Not before the right salt is in: the wrong one comes back. */
    int boss = b && (b->kind->flags & KIND_BOSS || only >= 0);
    host_key(KEY_CLICK_LEFT, b != NULL && (!boss || (saved.hue == hue && since > duel_hue)));
    if (busy) busy--;
    if (busy == 0 && i % DUEL_THINKS == 0){
      int best = 1 << 30;
      dice = dice * 1103515245 + 12345;
      int looks = (int)(dice >> 16) % 100 < care;
      int away = b ? num_abs(b->x - wick.x) >> 8 : 0;
      int side = b && b->x < wick.x ? -1 : 1;
      if (i % 90 == 0) strafe = -strafe;
      for (int k = 0; k < DUEL_DEEDS; k++){
        struct Deed* d = &duel_deeds[k];
        int flies = wick.mode != HERO_HOLDS;
        if (d->dash && (wick.dash_rest || wick.dash)) continue;
        if (d->leap && flies && !wick.puffs_left) continue;
        int cost = looks ? duel_cost(d) : 0;
        /* If all is equal: some way off, on the move, on the ground. */
        int goes = away > 120 ? side : away < 60 ? -side : strafe;
        cost += (d->x != goes) * 3 + d->leap * 4 + d->dash * 6;
        if (grip_firm(wick.x + d->x * 9000, wick.y - 1000)) cost += 5;
        if (cost >= best) continue;
        best = cost;
        deed = k;
      }
      struct Deed* d = &duel_deeds[deed];
      host_key(' ', 0);
      if (d->leap) host_key(' ', 1);
      host_key('v', d->dash);
      if (d->leap || d->dash) busy = DUEL_BUSY;
    } else host_key('v', 0);
    host_key(KEY_LEFT, duel_deeds[deed].x < 0);
    host_key(KEY_RIGHT, duel_deeds[deed].x > 0);
    int had = play.flame;
    frame();
    duel_count(had, b);
    least = num_min(least, play.flame);
  }
  for (int i = 0; i < 256; i++) host_key(i, 0);
  return least;
}

/* The script word: fight, and print how it went. */
static void duel(int n, int care){
  int began = play.time;
  int had = play.flame;
  duel_forgets();
  int least = duel_for(n, care);
  printf("duel: %d ticks, flame %d to %d, at least %d%s; blows by its state:", play.time - began, had >> 4, play.flame >> 4, least >> 4, play.died ? ", LOST" : "");
  for (int i = 0; i < DUEL_STATES; i++) if (duel_blows[i]) printf(" %d:%d", i, duel_blows[i] >> 4);
  printf(", bit by bit %d\n", duel_seeps >> 4);
}

/* A part of the way to a place, cells. Returns 0 if there is none. */
static int approach(int x, int y){
  static struct Stroke way[60];
  int count;
  path_dash = HAS_GIFT(GIFT_DASH) != 0;
  if (path_plan(&wick, x, y, 70, way, 60, &count) == PATH_NONE || !count) return 0;
  for (int i = 0; i < count && i < 6 && alive; i++) play_stroke(&way[i]);
  let_go();
  return 1;
}

static int hunt_care = 90;

/* Go after all of a kind that are not far, or after everybody for the name "any", for
 * at most n ticks: until nobody has been there for two seconds, and until the fight is
 * won in a room that has shut its bars. */
static void hunt(char* name, int n, int care){
  int began = play.time;
  int had = play.flame;
  int least = had;
  int any = !strcmp(name, "any");
  int alone = 0;
  struct Beast* b = NULL;
  struct Beast* same = NULL;         /* whom it fought the last time, */
  int life = 0;                      /* what they had left, */
  int vain = 0;                      /* and how often that has not changed since */
  int unseen = 0;                    /* how often in a row it has gone after somebody it did not see */
  int lost = 0;
  duel_forgets();
  while (alive && !play.died && play.time - began < n && alone < 4){
    b = NULL;
    for (int i = 0; i < BEASTS; i++){
      struct Beast* o = &beasts[i];
      if (!o->kind || o->life <= 0 || o->far > (any && !thing_signal(SIGNAL_FIGHT) ? 260 : 400) || (b && o->far >= b->far)) continue;
      /* A lever can be hit as well, but it is nobody. */
      if (any ? o->kind->flags & (KIND_CALM | KIND_BOSS) || !strcmp(o->kind->name, "lever") : strcmp(o->kind->name, name)) continue;
      /* While a room has its bars down, those outside are for later. */
      if (any && thing_signal(SIGNAL_FIGHT) && (o->thing < 0 || strcmp(land->thing[o->thing].kind, "wave"))) continue;
      b = o;
    }
    /* Those in other rooms do not count, when it is over in this one. */
    if (any && b && !b->sees && !play.fight_near) b = NULL;
    /* Nor those behind a wall or below the floor to whom no way seems to lead. */
    unseen = b && !b->sees ? unseen + 1 : 0;
    if (any && unseen > 8 && !thing_signal(SIGNAL_FIGHT)) break;
    alone = b || (any && thing_signal(SIGNAL_FIGHT)) ? 0 : alone + 1;
    vain = b && b == same && b->life == life ? vain + 1 : 0;
    same = b;
    life = b ? b->life : 0;
    /* Something is in the way of its fire, or it only thinks it sees them: from another side. */
    if (vain > 3){
      int side = vain & 1 ? 56 : -56;
      if (!approach((b->x >> 8) + side, b->y >> 8)) approach((b->x >> 8) - side, b->y >> 8);
    }
    if (!b) frames(any ? 30 : 0);
    else if (b->sees && b->far < 130) least = num_min(least, duel_for(120, care));
    else if (!approach(b->x >> 8, b->y >> 8) && !approach(b->x >> 8, land_floor(b->x >> 8, b->y >> 8) - 6)) least = num_min(least, duel_for(40, care));
    if (!any && !b) break;
  }
  for (int i = 0; i < DUEL_STATES; i++) lost += duel_blows[i];
  printf("hunt %s: %d ticks, flame %d to %d, at least %d, blows took %d%s\n", name, play.time - began, had >> 4, play.flame >> 4, least >> 4, lost >> 4, play.died ? ", LOST" : b ? ", and it is still there" : "");
}
