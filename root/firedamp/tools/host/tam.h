/* Players for Tam of stratum 4, for the script word "tam" of play.c, which includes this file. They have the keys of a
 * player and no pointer: what they fire at is what the game bends the fire of the keys to. They keep to one side of him,
 * fire at the ice, go to a brazier when their flame is low, light the ones that are dark, and get out of the way of what
 * they see coming. How late they see it, how often not at all, and when they think of the braziers is what makes them
 * careful, middling or careless, or like somebody who is only just learning it, or who has practised it; two stand still,
 * and one never uses the lance. The fight is won when the last of his ice is gone. */
#include "../../stratum4.h"

#define TAM_KNEELS_NOW 10            /* states of stratum4_tam.c: his ice is gone, from this one */
#define TAM_ASLEEP 12                /* to this, */
#define TAM_DRAWS_BREATH 7           /* he draws breath or blows, */
#define TAM_LEAVES 180               /* and cells to either side of him that still are his hall */
#define TAM_STANDS_OFF 104           /* cells from his middle where these players like to be: his fists do not reach so far */
#define TAM_AHEAD 46                 /* ticks they look ahead: as long as a leap takes */
#define TAM_THINKS 6                 /* ticks between two decisions */
#define TAM_REST_MOST 700            /* ticks after which one gives up waiting for its flame to grow, */
#define TAM_REST_AGAIN 500           /* and until it thinks of that again */
#define TAM_BLIND_MOST 90            /* ticks without any ice in reach until it goes over to his other side */

/* One way to fight him. */
struct Carter {
  char* name;
  int late;                          /* ticks until it does something about what it sees, and up to half as many more */
  int misses;                        /* so many of 100 things that come it does not see */
  int low;                           /* percent of its flame below which it goes to a brazier, */
  int high;                          /* and above which it leaves that again */
  int lance;                         /* percent of its flame above which it fires the lance; over 100: never */
  int stops;                         /* so many of 100 breaths that he draws it answers with a lance, whatever flame is left */
  int lights;                        /* it goes to light braziers that are dark */
  int post;                          /* 1: it stands still where it began; 2: it stands still beside a brazier that burns */
};
#define CARTERS 8
static struct Carter carters[CARTERS] = {
  {"careful", 12, 8, 35, 90, 25, 80, 1, 0}, {"middling", 20, 30, 28, 80, 35, 40, 1, 0}, {"careless", 28, 60, 0, 50, 15, 10, 0, 0},
  {"stander", 0, 100, 0, 0, 101, 0, 0, 1}, {"camper", 0, 100, 40, 80, 45, 0, 0, 2}, {"without the lance", 16, 20, 30, 85, 101, 0, 1, 0},
  {"learning", 24, 45, 22, 70, 20, 20, 1, 0}, {"practised", 4, 0, 45, 95, 25, 100, 1, 0}
};

/* The lit or dark brazier of his hall that is nearest to Wick, by its number, or -1. */
static int tam_pan(int mid, int lit, int* x){
  int best = -1;
  for (int i = 0; i < rime_braziers(); i++){
    int px;
    int py;
    rime_brazier_place(i, &px, &py);
    px >>= 8;
    if (num_abs(px - mid) > TAM_LEAVES + 20 || num_abs((py >> 8) - (wick.y >> 8)) > 180 || rime_brazier_lit(i) != lit) continue;
    if (best >= 0 && num_abs(px - (wick.x >> 8)) >= num_abs(*x - (wick.x >> 8))) continue;
    best = i;
    *x = px;
  }
  return best;
}

/* What it would cost to do something from now on: what hurts of all it has seen, and how far that is from where it wants to
 * be, cells. After one blow he is safe for longer than it looks ahead. */
static int tam_cost(struct Deed* d, int* sees, int goal){
  int x = wick.x;
  int y = wick.y;
  int vx = wick.vx;
  int vy = wick.vy;
  int floor = land_floor(x >> 8, y >> 8) * 256 - 1100;
  int dash = d->dash ? 11 : 0;
  int cost = d->leap * 14 + d->dash * 18;
  if (d->leap) vy = -1130;
  for (int t = 1; t <= TAM_AHEAD; t++){
    int off = goal - (x >> 8);
    if (dash){
      dash--;
      vx = d->x * (dash ? 1500 : 500);
      vy = 0;
    } else {
      /* A step to the side or a leap is for as long as it helps; then it goes where it wants to be. */
      int to = t < 16 && (d->x || d->leap) ? d->x : num_abs(off) < 8 ? 0 : off < 0 ? -1 : 1;
      vx = num_toward(vx, to * 575, 60);
      vy += 50;
    }
    if (!grip_firm(x + vx * 3, y)) x += vx;
    y += vy;
    if (y > floor){
      y = floor;
      vy = 0;
    }
    if (dash) continue;
    int hurt = 0;
    for (int i = 0; i < TAM_DANGERS; i++) if (sees[i]) hurt = num_max(hurt, rime_tam_danger(i, x, y, t));
    cost += hurt * (hurt > 1 ? 40 : 12);
    if (hurt > 1) break;
  }
  return cost + num_abs(goal - (x >> 8));
}

/* The direction keys that send the fire at a place (1/256 cells), if he goes to one side meanwhile (-1, 1) or stands (0): the
 * game bends it by up to 37 degrees. Returns 0 if there are none. */
static int tam_keys(int x, int y, int goes, int* key_x, int* key_y){
  int dx = (x - wick.x) >> 8;
  int dy = (y - wick.y) >> 8;
  int far = num_length(dx, dy) + 1;
  int best = 205;
  if (far > 149) return 0;
  for (int kx = -1; kx <= 1; kx++) for (int ky = -1; ky <= 1; ky++){
    if (!(kx | ky) || (goes && kx != goes)) continue;
    int along = (dx * kx + dy * ky) * (kx && ky ? 181 : 256) / far;
    if (along <= best) continue;
    best = along;
    *key_x = kx;
    *key_y = ky;
  }
  return best > 205;
}

/* Fight for at most n ticks, and print how it went. */
static void tam_fight(int skill, int n){
  struct Carter* c = &carters[num_clamp(skill, 0, CARTERS - 1)];
  if (thing_boss < 0) return;
  int mid = beasts[thing_boss].home_x >> 8;
  int began = pictures;
  int had = saved.deaths;
  int start = play.flame;
  int low = play.flame;
  int flame = play.flame;
  int shown[TAM_DANGERS] = {0};
  int delay[TAM_DANGERS] = {0};      /* ticks until it does something about each, or -1: it has not seen it */
  int sees[TAM_DANGERS] = {0};
  int hits[TAM_DANGERS + 1] = {0};   /* blows, and the flame they took, by what it was; the last for all else */
  int lost[TAM_DANGERS + 1] = {0};
  int gain = 0;
  int embers = 0;
  int out = 0;
  int lances = 0;
  int cool = 0;
  int deed = 0;
  int busy = 0;
  int rests = 0;                     /* ticks that it has waited for its flame to grow, */
  int tired = 0;                     /* and until it will do so again */
  int drew = 0;                      /* he draws breath: it has made up its mind about that; */
  int stops = 0;                     /* a lance is to answer it */
  int blind = 0;                     /* ticks for which it has had no ice within reach, */
  int crosses = 0;                   /* and the side of him that it goes over to for that, or 0 */
  int won = 0;
  int saw_dark = 0;                  /* ticks in which a brazier was dark */
  int life = 0;                      /* what he had left when it was last seen */
  unsigned dice = saved.deaths * 7919 + num_random(1 << 20) + 1;
  saved.aim = 0;
  while (alive && thing_boss >= 0 && saved.deaths == had && pictures - began < n){
    struct Beast* b = &beasts[thing_boss];
    if (b->state >= TAM_KNEELS_NOW && b->state <= TAM_ASLEEP){
      won = 1;
      break;
    }
    if (play.held || play.stop){
      let_go();
      if (play.held) host_key(' ', 1);
      frame();
      continue;
    }
    life = b->life;
    int x = wick.x >> 8;
    int side = x < mid ? -1 : 1;
    int part = play.flame * 100 / game_most();
    for (int i = 0; i < TAM_DANGERS; i++){
      int shows = rime_tam_shows(i);
      if (shows && (!shown[i] || shows < shown[i])){
        dice = dice * 1103515245 + 12345;
        delay[i] = (int)(dice >> 16) % 100 < c->misses ? -1 : c->late + (int)(dice >> 24) % (c->late / 2 + 1);
        /* Whoever has seen his fists knows what runs from them. */
        if (i >= TAM_RIDGES && delay[i] >= 0 && delay[TAM_FISTS] >= 0) delay[i] = 0;
      }
      shown[i] = shows;
      sees[i] = shows && delay[i] >= 0 && shows > delay[i];
    }
    /* Where to? */
    int lit_x = mid + side * TAM_STANDS_OFF;
    int dark_x = lit_x;
    int lit = tam_pan(mid, 1, &lit_x);
    int dark = tam_pan(mid, 0, &dark_x);
    int all_dark = dark >= 0;
    saw_dark += all_dark;
    if (tired) tired--;
    if ((part < c->low && !tired) || play.ember) rests = num_max(rests, 1);
    if (rests){
      rests++;
      if ((part >= c->high && !play.ember) || (rests > TAM_REST_MOST && !play.ember)){
        if (part < c->high) tired = TAM_REST_AGAIN;
        rests = 0;
      }
    }
    int goal = mid + side * TAM_STANDS_OFF;
    if (rests) goal = lit >= 0 ? lit_x + (lit_x < mid ? -6 : 6) : dark >= 0 ? dark_x : goal;
    else if (c->lights && dark >= 0 && b->state != TAM_DRAWS_BREATH) goal = dark_x;
    /* What is left of his ice is on his far shoulder, out of reach from here: over to that side. */
    int unused;
    int sees_ice = b->state == 0 || rests || tam_keys(b->x, b->y, 0, &unused, &unused);
    blind = sees_ice ? 0 : blind + 1;
    if (blind > TAM_BLIND_MOST) crosses = -side;
    if (crosses == side) crosses = 0;
    if (crosses) goal = mid + crosses * TAM_STANDS_OFF;
    if (c->post == 1) goal = x;
    if (c->post == 2) goal = lit >= 0 ? lit_x + (lit_x < mid ? -6 : 6) : dark >= 0 ? dark_x : x;
    /* What to do? */
    if (busy) busy--;
    if (!busy && pictures % TAM_THINKS == 0){
      int best = 1 << 30;
      for (int k = 0; k < DUEL_DEEDS; k++){
        struct Deed* d = &duel_deeds[k];
        if (d->dash && (wick.dash_rest || wick.dash)) continue;
        if (d->leap && wick.mode != HERO_HOLDS && !wick.puffs_left) continue;
        if (c->post && (d->leap || d->dash)) continue;
        int cost = tam_cost(d, sees, goal);
        if (cost >= best) continue;
        best = cost;
        deed = k;
      }
      if (duel_deeds[deed].leap || duel_deeds[deed].dash) busy = 14;
    }
    struct Deed* d = &duel_deeds[deed];
    int goes = d->x;
    if (!goes && !busy && num_abs(goal - x) > 7) goes = goal < x ? -1 : 1;
    if (c->post == 1) goes = 0;
    /* And fire? */
    if (b->state != TAM_DRAWS_BREATH) drew = 0;
    else if (!drew){
      drew = 1;
      dice = dice * 1103515245 + 12345;
      stops = (int)(dice >> 16) % 100 < c->stops;
    }
    int key_x = 0;
    int key_y = 0;
    int answers = drew && stops && b->timer > c->late && play.flame > 30 << 4;
    int aims = b->state > 0 && (!rests || answers) && tam_keys(b->x, b->y, goes, &key_x, &key_y);
    int lance = aims && !play.ember && ((part > c->lance && !rests) || answers);
    let_go();
    host_key(KEY_LEFT, aims ? key_x < 0 : goes < 0);
    host_key(KEY_RIGHT, aims ? key_x > 0 : goes > 0);
    host_key(KEY_UP, aims && key_y < 0);
    host_key(KEY_DOWN, aims && key_y > 0);
    host_key(KEY_SHIFT, aims && !goes);
    host_key(' ', d->leap && busy);
    host_key('v', d->dash && busy > 11);
    host_key('x', aims);
    host_key('k', lance && play.form_cool == 0 && pictures & 1);
    /* What could hit him now, here or a step farther? A ridge that runs over a heap of snow reaches higher. */
    int came[TAM_DANGERS] = {0};
    for (int i = 0; i < TAM_DANGERS; i++)
      for (int k = 0; k < 9; k++) came[i] = num_max(came[i], rime_tam_danger(i, wick.x + (k % 3 - 1) * 1300, wick.y + (i >= TAM_RIDGES ? 1300 : 0), k / 3));
    frame();
    if (play.form_cool > cool){
      lances++;
      if (drew) stops = 0;
    }
    cool = play.form_cool;
    /* What has hit him? */
    int less = flame - play.flame;
    if (play.form_cool == 26 && less > 0) less -= flame_cost(saved.form) * 16;
    if (less >= 48){
      int by = TAM_DANGERS;
      int most = 0;
      for (int i = 0; i < TAM_DANGERS; i++){
        if (came[i] <= most) continue;
        most = came[i];
        by = i;
      }
      hits[by >= TAM_RIDGES && by < TAM_DANGERS ? TAM_RIDGES : by]++;
      lost[by >= TAM_RIDGES && by < TAM_DANGERS ? TAM_RIDGES : by] += less;
    } else if (less > 0) lost[TAM_BREATH] += less;
    gain += num_max(-less, 0);
    flame = play.flame;
    low = num_min(low, flame);
    if (!out && play.ember) embers++;
    out = play.ember > 0;
  }
  let_go();
  printf("tam, %s: %s after %d ticks, flame %d to %d, at least %d, his life %d; lances %d, fed by %d, an ember %d times, a brazier dark %d of 100;", c->name,
         saved.deaths > had ? "LOST" : won || thing_boss < 0 ? "won" : "no end", pictures - began, start >> 4, play.flame >> 4, low >> 4, won ? 0 : life,
         lances, gain >> 4, embers, saw_dark * 100 / num_max(pictures - began, 1));
  static char* names[TAM_DANGERS + 1] = {"fists", "hand", "breath and cold", "block", "icicles", "ridges", "", "", "", "else"};
  for (int i = 0; i <= TAM_DANGERS; i++) if (hits[i] || lost[i] >> 4) printf(" %s %d/%d", names[i], hits[i], lost[i] >> 4);
  printf("\n");
}
