/* Players for the Choir of stratum 6, for the script word "choir" of play.c, which includes this file after duel.h. They
 * have the keys and the pointer of a player, and they have understood the fight: they burn the salt that hangs above whoever
 * sings, and leap over what comes, run from it or dash through it. How late they see that, how often they do not see it at
 * all, how long their hand needs for another salt and how low their flame gets before they look for a candle is what makes
 * them careful or careless. The last of them stands still and never lets go of the button. */

#define CANDLE_L 840                 /* the candles in the corners of the hall, cells: their middles */
#define CANDLE_R 1241
#define CANDLE_NEAR 20               /* so close to one he stops, */
#define CANDLE_TICKS 480             /* and longer than that it does not wait there, nor comes back sooner */
#define CLIMBS_AT 2200               /* 1/256 cells to something firm */
#define STILL_NEAR 6                 /* so close to the middle of a place that no song reaches */

/* One way to play. */
struct Ear {
  char* name;
  int late;                          /* ticks until it does something about what it sees, and up to half as many more */
  int misses;                        /* of 100 times */
  int salt;                          /* ticks from the first note of a song until its salt burns, and up to a third as many more */
  int cold;                          /* percent of its flame below which it goes to a candle, 0: never */
  int holds;                         /* it spits whatever burns, right or wrong */
  int moves;
  int stays;                         /* it keeps the salt that burns when the face comes, whatever is asked for */
  int wide;                          /* cells: so far beside somebody small it points, see choir_ears */
};
#define CHOIR_FACE 4                 /* states of stratum6_choir.c: from here on it is one face, */
#define CHOIR_CALLS 10               /* here it calls the others, */
#define CHOIR_OVER 13                /* and here it is beaten */
#define EARS 6
static struct Ear ears[EARS] = {
  {"careful", 12, 8, 30, 50, 0, 1, 0, 8}, {"middling", 20, 30, 38, 35, 0, 1, 0, 14}, {"careless", 28, 60, 45, 0, 1, 1, 0, 22},
  {"perfect", 0, 0, 0, 50, 0, 1, 0, 0}, {"standing", 20, 30, 38, 0, 1, 0, 0, 14}, {"stubborn", 12, 8, 30, 50, 1, 1, 1, 8}
};

/* From now on "duel" and "hunt" have the eyes and the hands of one of them. */
static void choir_ears(int skill){
  struct Ear* e = &ears[num_clamp(skill, 0, EARS - 1)];
  foes_late = e->late;
  foes_misses = e->misses;
  duel_hue = e->salt;
  duel_wide = e->wide;
  hunt_care = 100 - e->misses;
}

/* Is there still a candle of which something is left at a place, cells? */
static int choir_candle(int x){
  int floor = land_floor(x, wick.y >> 8);
  int mat = CELL_MAT(world_at(x, floor - 5));
  return mat == TALLOW || mat == WAX || mat == BURNING;
}

/* Whether something firm, most likely a crystal, stands between him and a place, 1/256 cells. */
static int choir_hidden(int x, int y){
  int dx = num_clamp(x - wick.x, -90000, 90000);
  int dy = num_clamp(y - wick.y, -90000, 90000);
  int far = num_root(dx / 16 * (dx / 16) + dy / 16 * (dy / 16)) * 16 + 1;
  int free = grip_ray(wick.x, wick.y, dx * 256 / far, dy * 256 / far, far >> 8);
  return free >= 0 && free < far - (24 << 8);
}

/* Fight for at most n ticks, and print how it went. */
static void choir(int skill, int n){
  struct Ear* e = &ears[num_clamp(skill, 0, EARS - 1)];
  int began = pictures;
  int had = saved.deaths;
  int start = play.flame;
  int low = play.flame;
  int flame = play.flame;
  int wanted = -1;                   /* the salt it thinks of, */
  int since = 0;                     /* for how long, */
  int slow = 0;                      /* and how long it takes it this time */
  int deed = 0;
  int busy = 0;                      /* ticks until it can do something else */
  int strafe = 1;
  int warms = 0;
  int waits = 0;                     /* ticks it has been at a candle; below 0 until it wants to see one again */
  int gain = 0;
  int kept = -1;                     /* the salt that it does not change any more */
  int face_at = 0;                   /* the tick in which the face was there, */
  int called_at = 0;                 /* and that in which it called the others */
  int lost[DUEL_STATES] = {0};       /* flame, by what the Choir was doing */
  unsigned dice = num_random(1 << 20) + 1;
  int late = foes_late;
  int misses = foes_misses;
  foes_late = e->late;
  foes_misses = e->misses;
  for (int i = num_random(4000); i > 0; i--) foes_number();
  saved.aim = 1;
  while (alive && thing_boss >= 0 && saved.deaths == had && !play.died && pictures - began < n){
    struct Beast* b = &beasts[thing_boss];
    int i = pictures - began;
    if (play.held || play.stop){
      let_go();
      if (play.held) host_key(' ', 1);
      frame();
      continue;
    }
    if (!face_at && b->state >= CHOIR_FACE) face_at = i;
    if (!called_at && b->state == CHOIR_CALLS) called_at = i;
    low = num_min(low, play.flame);
    if (play.flame < flame - 48) lost[b->state & (DUEL_STATES - 1)] += flame - play.flame;
    gain += num_max(play.flame - flame, 0);
    flame = play.flame;
    /* The salt. */
    int hue = choir_yields(!e->salt);
    if (e->stays && face_at){
      if (kept < 0 && hue == saved.hue) kept = hue;
      if (kept >= 0) hue = kept;
    }
    if (hue != wanted){
      dice = dice * 1103515245 + 12345;
      slow = e->salt + (int)(dice >> 16) % (e->salt / 3 + 1);
      since = 0;
    } else since++;
    wanted = hue;
    int ready = hue >= 0 && since >= slow;
    for (int h = 0; h < HUES; h++) host_key('1' + h, ready && h == hue && saved.hue != hue && i % 4 == 0);
    /* The pointer, and the button. */
    int px = ((b->x >> 8) - scene->view.x) * 2;
    int py = ((b->y >> 8) - scene->view.y) * 2;
    input_x += num_clamp(px - input_x, -DUEL_HAND, DUEL_HAND);
    input_y += num_clamp(py - input_y, -DUEL_HAND, DUEL_HAND);
    input_moved = host_frames;
    host_key(KEY_CLICK_LEFT, e->holds || (ready && saved.hue == hue));
    /* To a candle, or some way off from whoever sings. */
    int x = wick.x >> 8;
    if (e->cold && waits >= 0 && play.flame * 100 < game_most() * e->cold) warms = 1;
    if (play.flame * 100 > game_most() * 85 || waits > CANDLE_TICKS) warms = 0;
    waits = warms ? waits + 1 : waits > 0 ? -CANDLE_TICKS : num_min(waits + 1, 0);
    int to = choir_candle(CANDLE_L) ? CANDLE_L : 0;
    if (choir_candle(CANDLE_R) && (!to || num_abs(CANDLE_R - x) < num_abs(to - x))) to = CANDLE_R;
    int away = num_abs(b->x - wick.x) >> 8;
    int side = b->x < wick.x ? -1 : 1;
    if (i % 90 == 0) strafe = -strafe;
    int goes = away > 120 ? side : away < 60 ? -side : strafe;
    if (away > 20 && choir_hidden(b->x, b->y)) goes = side;
    if (warms && to) goes = num_abs(to - x) < CANDLE_NEAR ? 0 : to < x ? -1 : 1;
    int still = arcade_still(x);
    if (still >= 0) goes = num_abs(still - x) < STILL_NEAR ? 0 : still < x ? -1 : 1;
    if (busy) busy--;
    if (e->moves && busy == 0 && i % DUEL_THINKS == 0){
      int best = 1 << 30;
      for (int k = 0; k < DUEL_DEEDS; k++){
        struct Deed* d = &duel_deeds[k];
        if (d->dash && (wick.dash_rest || wick.dash)) continue;
        if (d->leap && wick.mode != HERO_HOLDS && !wick.puffs_left) continue;
        int cost = duel_cost(d) + (d->x != goes) * 3 + d->leap * 4 + d->dash * 6;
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
    int ahead = e->moves ? duel_deeds[deed].x : 0;
    host_key(KEY_LEFT, ahead < 0);
    host_key(KEY_RIGHT, ahead > 0);
    /* What stands in its way it runs up, and over. */
    host_key(KEY_UP, ahead && ahead == goes && grip_firm(wick.x + ahead * CLIMBS_AT, wick.y));
    frame();
  }
  let_go();
  foes_late = late;
  foes_misses = misses;
  int over = thing_boss < 0 || beasts[thing_boss].state == CHOIR_OVER;
  printf("choir, %s: %s after %d ticks, the face after %d, its call after %d, flame %d to %d, at least %d, warmed by %d, its life %d; lost by its state", e->name,
         saved.deaths > had || play.died ? "LOST" : over ? "won" : "no end", pictures - began, face_at, called_at, start >> 4, play.flame >> 4, low >> 4, gain >> 4, thing_boss >= 0 ? boss_life() : 0);
  for (int i = 0; i < DUEL_STATES; i++) if (lost[i] >> 4) printf(" %d:%d", i, lost[i] >> 4);
  printf("\n");
}
