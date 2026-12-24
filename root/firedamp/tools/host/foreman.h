/* Players for the Foreman of stratum 5, for the script word "foreman" of play.c, which includes this file. They have the
 * keys and the pointer of a player. Three of them have understood him: they go to a lever that is ready, pull it when he
 * stands under its machine, and spit into his door while it is open. How late they see what comes, how often they do not
 * see it at all, and how low their flame gets before they warm themselves is what makes them careful or careless. The
 * others stay at one lever, pull it whenever they can, and spit at him all the time. */
#include "../../stratum5.h"

#define FOREMAN_EXHALES 6            /* states of stratum5_foreman.c: his door stands open, */
#define FOREMAN_INSIDE 5             /* Wick is behind it, */
#define FOREMAN_REELS 11             /* he has been hit, */
#define FOREMAN_ENDS 9               /* all is over but the bell, */
#define FOREMAN_WORKS 13             /* and he does his piecework */
#define FOREMAN_POURS 7              /* water comes, */
#define FOREMAN_RUNS 575             /* 1/256 cells that Wick runs in a tick, */
#define FOREMAN_LEAPS 13             /* and ticks before something is here at which he leaps over it */
#define FOREMAN_DOOR 48              /* cells from the rails up to the middle of his door */
#define FOREMAN_BATH_L 792           /* the middles of the two baths, cells */
#define FOREMAN_BATH_R 1224
#define FOREMAN_BATH 30              /* and how far they reach to each side, with a step to spare */

/* One way to play. */
struct Shift {
  char* name;
  int late;                          /* ticks until he does something about what he sees, and up to half as many more */
  int misses;                        /* of 100 times */
  int cold;                          /* percent of his flame below which he looks for a bath, if he does not wait until he is an ember */
  int finds;                         /* of 100 times that he is an ember he remembers the baths */
  int looks;                         /* he pulls when the Foreman stands under the machine, and not before, and remembers that he can dash */
  int post;                          /* the lever that he does not leave, or -1 */
};
#define SHIFTS 6
static struct Shift shifts[SHIFTS] = {
  {"careful", 12, 8, 50, 95, 1, -1}, {"middling", 20, 30, 35, 80, 1, -1}, {"careless", 28, 60, 0, 50, 0, -1},
  {"corner, right", 18, 30, 0, 0, 0, S5_LADLE}, {"corner, left", 18, 30, 0, 0, 0, S5_PRESS},
  {"perfect", 0, 0, 50, 100, 1, -1}
};

/* What such a player knows of all that comes: he sees each thing `delay` ticks after somebody could have seen it, or, if that
 * is -1, not at all. */
struct Notice {
  int kind;
  int age;
  int delay;
};
static struct Notice notices[S5_DANGERS];
static int notices_count;
static unsigned foreman_dice;
/* A roll of dice of his own, 0..n - 1: those of the game must not know that he is there. */
static int foreman_rolls(int n){
  foreman_dice = foreman_dice * 1103515245 + 12345;
  return (int)(foreman_dice >> 16 & 0x7fff) % n;
}

/* Take note of what comes now. What was there in the tick before is known by its age. */
static void foreman_looks(struct Shift* s, struct Danger5* d, int count){
  struct Notice now[S5_DANGERS];
  for (int i = 0; i < count; i++){
    int k = 0;
    while (k < notices_count && (notices[k].kind != d[i].kind || d[i].age < notices[k].age || d[i].age > notices[k].age + 2)) k++;
    now[i].kind = d[i].kind;
    now[i].age = d[i].age;
    now[i].delay = k < notices_count ? notices[k].delay : foreman_rolls(100) < s->misses ? -1 : s->late + foreman_rolls(s->late / 2 + 1);
  }
  for (int i = 0; i < count; i++) notices[i] = now[i];
  notices_count = count;
}

/* Point at a place, 1/256 cells, as fast as a hand does. */
static void foreman_aim(int x, int y){
  input_x += num_clamp(((x >> 8) - scene->view.x) * 2 - input_x, -DUEL_HAND, DUEL_HAND);
  input_y += num_clamp(((y >> 8) - scene->view.y) * 2 - input_y, -DUEL_HAND, DUEL_HAND);
  input_moved = host_frames;
}

/* Fight for at most n ticks, and print how it went. */
static void foreman(int skill, int n){
  struct Shift* s = &shifts[num_clamp(skill, 0, SHIFTS - 1)];
  int began = pictures;
  int had = saved.deaths;
  int low = play.flame;
  int start = play.flame;
  int known = -1;                    /* the machine that has hit him last, as far as this one has seen, */
  int pulled = -1;                   /* the one that he has set going, */
  int pulled_at = 0;                 /* and when */
  int life = boss_life();
  int under = 0;                     /* ticks for which the machine of the lever he wants would have hit him */
  int covers = 0;                    /* ticks for which he has held a hand over himself, under the one that this one waits for */
  int warms = 0;
  int hits[4] = {0};                 /* by the press, the ladle, what was spat into him, and pulls for nothing */
  int lost[16] = {0};                /* flame, by what he was doing */
  int flame = play.flame;
  int gain = 0;
  int embers = 0;                    /* times that it has gone out */
  int out = 0;
  int finds = 0;
  int by_work = 0;                   /* flame that piecework has cost, and what runs along the floor */
  foreman_dice = (saved.deaths * 7919 + num_random(1 << 15) * 32768 + num_random(1 << 15)) * 2654435761u;
  foreman_dice ^= foreman_dice >> 15;
  notices_count = 0;
  saved.aim = 1;
  while (alive && thing_boss >= 0 && saved.deaths == had && pictures - began < n){
    struct Beast* b = &beasts[thing_boss];
    int x = wick.x >> 8;
    int bx = b->x >> 8;
    int strikes[2];
    int lever[2];
    int ready[2];
    if (play.held || play.stop || b->state == FOREMAN_ENDS){
      let_go();
      if (play.held) host_key(' ', 1);
      frame();
      continue;
    }
    for (int i = 0; i < 2; i++) ready[i] = s5_machine(i, &strikes[i], &lever[i]) > 0;
    low = num_min(low, play.flame);
    if (!out && play.ember){
      embers++;
      finds = foreman_rolls(100) < s->finds;
    }
    out = play.ember > 0;
    if (play.flame < flame - 48){
      lost[b->state & 15] += flame - play.flame;
      if (b->state == FOREMAN_WORKS) by_work += flame - play.flame;
    }
    gain += num_max(play.flame - flame, 0);
    flame = play.flame;
    /* What has hit him? */
    if (life - boss_life() > 60){
      int by = b->state == FOREMAN_REELS && pulled >= 0 && pictures - pulled_at < 120 ? pulled : 2;
      hits[by]++;
      if (by < 2) known = by;
      pulled = -1;
    } else if (pulled >= 0 && pictures - pulled_at > 130){
      hits[3]++;
      if (num_abs(bx - strikes[pulled]) < 52) known = pulled;
      pulled = -1;
    }
    life = boss_life();
    /* Where to? */
    int to = s->post;
    for (int i = 0; i < 2; i++) if (i != known && ready[i] && num_abs(bx - strikes[i]) < 52 && num_abs(lever[i] - x) < 40 && !s5_fore_under(i)) covers += 2;
    if (covers) covers--;
    if (covers > 60 + s->late * 3){
      known = num_abs(lever[0] - x) < 40 ? S5_PRESS : S5_LADLE;
      covers = 0;
    }
    if (to < 0){
      for (int i = 0; i < 2; i++) if (ready[i] && i != known && (to < 0 || num_abs(lever[i] - x) < num_abs(lever[to] - x))) to = i;
      if (to < 0) to = known == S5_PRESS ? S5_LADLE : known == S5_LADLE ? S5_PRESS : num_abs(lever[0] - x) < num_abs(lever[1] - x) ? S5_PRESS : S5_LADLE;
    }
    int goal = lever[to];
    if (play.flame * 100 < game_most() * s->cold || (play.ember && finds)) warms = 1;
    if (play.flame * 100 > game_most() * 85 || (b->state == FOREMAN_POURS && !play.ember) || (play.ember && !finds)) warms = 0;
    if (warms) goal = num_abs(FOREMAN_BATH_L - x) < num_abs(FOREMAN_BATH_R - x) ? FOREMAN_BATH_L : FOREMAN_BATH_R;
    /* What comes? */
    struct Danger5 dangers[S5_DANGERS];
    int count = s5_fore_dangers(dangers);
    foreman_looks(s, dangers, count);
    int go = num_abs(goal - x) > 3 ? goal < x ? -1 : 1 : 0;
    int leap = 0;
    int dash = 0;
    for (int i = 0; i < count; i++){
      struct Danger5* d = &dangers[i];
      if (notices[i].delay < 0 || d->age < notices[i].delay) continue;
      int off = num_abs(x - d->x) - d->half;
      if (d->kind == S5_RUNS){
        /* It comes this way, and is here in so many ticks: over it. */
        if ((x - d->x) * d->way >= -d->half && d->left + num_max(off, 0) * 256 / d->fast < FOREMAN_LEAPS) leap = 1;
        continue;
      }
      /* Is he under it, or would he be when it comes down, if he goes on? Then he gets out of there, or stops. */
      int left = d->kind == S5_STAYS ? num_max(d->left, 30) : d->left;
      int will = x + go * left * FOREMAN_RUNS / 256;
      if (off < 8){
        go = s->post >= 0 ? 0 : x < d->x ? -1 : 1;
        if (x > play.arena[2] - 40 || x < play.arena[0] + 40) go = x < d->x ? 1 : -1;
        if (go && s->looks && d->kind == S5_FALLS && (d->half - go * (x - d->x)) * 256 > left * FOREMAN_RUNS) dash = 1;
        leap |= s->post >= 0;
      } else if (num_abs(will - d->x) < d->half + 8 || (x < d->x) != (will < d->x)) go = 0;
    }
    /* Over a bath, unless that is where he wants to be, and not between the Foreman's feet for long. */
    if (go && !warms) for (int i = 0; i < 2; i++){
      int bath = i ? FOREMAN_BATH_R : FOREMAN_BATH_L;
      if (num_abs(x - bath) < FOREMAN_BATH + 14 && (bath - x) * go > 0) leap = 1;
    }
    let_go();
    if (b->state == FOREMAN_INSIDE){
      /* Whoever is careful gets out; the others go on spitting. */
      int out = s->late < 15 ? b->timer > 20 : s->post < 0 && play.flame * 100 < game_most() * s->cold + 20;
      host_key(' ', out && b->timer & 1);
      host_key(KEY_CLICK_LEFT, 1);
      frame();
      continue;
    }
    host_key(KEY_LEFT, go < 0);
    host_key(KEY_RIGHT, go > 0);
    host_key(' ', leap || (wick.mode != HERO_HOLDS && wick.vy < 0));
    host_key('v', dash);
    under = s5_fore_under(to) ? under + 1 : 0;
    int pulls = ready[to] && num_abs(x - lever[to]) < 14 && wick.mode == HERO_HOLDS && wick.ny < -150 && !warms && (!s->looks || under > s->late);
    host_key('e', pulls && pictures % 8 < 3);
    int open = (b->state == FOREMAN_EXHALES || b->state == FOREMAN_REELS) && b->timer > s->late;
    foreman_aim(b->x, b->y);
    host_key(KEY_CLICK_LEFT, (s->post >= 0 || open) && in_picture(b->x, b->y, -8));
    frame();
    if (pulls && s5_machine(to, &strikes[to], &lever[to]) == 0){
      pulled = to;
      pulled_at = pictures;
    }
  }
  let_go();
  printf("foreman, %s: %s after %d ticks, flame %d to %d, at least %d, his life %d; press %d, ladle %d, lining %d, for nothing %d; warmed by %d, an ember %d times; piecework %d; lost by his state", s->name,
         saved.deaths > had ? "LOST" : thing_boss < 0 ? "won" : "no end", pictures - began, start >> 4, play.flame >> 4, low >> 4, thing_boss >= 0 ? boss_life() : 0,
         hits[0], hits[1], hits[2], hits[3], gain >> 4, embers, by_work >> 4);
  for (int i = 0; i < 16; i++) if (lost[i] >> 4) printf(" %d:%d", i, lost[i] >> 4);
  printf("\n");
}
