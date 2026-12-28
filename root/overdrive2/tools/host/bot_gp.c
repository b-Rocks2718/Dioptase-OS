/* Somebody who plays the Grand Prix by a script: hands that know the road as a driver does, but press keys, wander about
 * the line, begin and end their drifts late, and now and then do nothing at all for a moment.
 *
 *   gp TRACK [CLASS] [GRID] [alone]    a race begins: the number of the track or its file without gp_
 *   gp drive SKILL [SECONDS]           somebody plays it: good, middling, beginner; to the end, or so long
 *   gp hands MILLISECONDS LANE HELD TAP for somebody who plays by turns (playtest/gpx.py): gas, brake and wheel follow the road like
 *                                      a middling driver's, all else is what he says. LANE: line, left, middle, right; HELD and
 *                                      TAP (once, at the beginning): keys as the player's numbers of input.h, 0 none
 *   gp many SKILL CLASS TIMES          so many races one after the other: a table of places, laps, what has happened
 *   gp tours SKILL CLASS TIMES         so many tours of the last lamp on each of the two rows of tracks: at which pump it ends
 *   gp car N                           which of g_drivers we are from the next race on
 *   gp best TIMES                      against the clock on this track: the best of so many runs by the best driver there is goes
 *                                      to gp_NAME.gho among the pictures (from there to data/)
 *   gp give ITEM [WHO]                 somebody plays that at once
 *   gp take ITEM                       we have just picked that up, it still rattles
 *   gp order                           who is where
 *   gp expect WHAT N                   place at most N | bulbs at least N | phase N | laps N | page N (PRIX_*) | leg N |
 *                                      cars N | home N (have finished) | trick 0/1 | item N | track N | run | trophy N
 */
#include "host.h"
#include "../../gp.h"
#include "../../gp_page.h"
#include "../../course.h"
#include "bot.h"

/* How well somebody plays: what goes wrong between the eye and the keys, and the driver who tells these hands what to do. */
struct Hands {
  int late;                          /* beats, for a drift */
  int wander;                        /* centimetres beside the line */
  int slips;                         /* of a thousand, a beat: does nothing for a while */
  int drifts;                        /* of a hundred bends that ask for one */
  struct Driver how;
};
static struct Hands g_hands;
static unsigned dice;
static struct Drive seen[32];
static int seen_at;
static int lapse;
static int owed;                     /* what the wheel still has to be turned, as a key cannot be half pressed */

/* Sets the hands to good, middling or beginner; the same seed plays the same race. -1: there is no such player. */
static int skill(char* name, int seed){
  g_hands.how = g_drivers[0];
  dice = seed * 7919 + 5;
  lapse = owed = seen_at = 0;
  memset(seen, 0, sizeof seen);
  if (!strcmp(name, "good")) g_hands.late = 2, g_hands.wander = 60, g_hands.slips = 1, g_hands.drifts = 95, g_hands.how.clean = 92, g_hands.how.lines = 90, g_hands.how.keen = 90;
  else if (!strcmp(name, "middling")) g_hands.late = 7, g_hands.wander = 170, g_hands.slips = 3, g_hands.drifts = 60, g_hands.how.clean = 60, g_hands.how.lines = 60, g_hands.how.keen = 60;
  else if (!strcmp(name, "beginner")) g_hands.late = 12, g_hands.wander = 300, g_hands.slips = 7, g_hands.drifts = 12, g_hands.how.clean = 10, g_hands.how.lines = 25, g_hands.how.keen = 30;
  else return -1;
  g_hands.how.rough = 0;
  g_hands.how.drifts = 90;
  return 0;
}

/* Whether now is a good moment for what he holds: somebody who plays well keeps it for that, all others press as soon as
 * they think of it. */
static int worth_it(struct Racer* r, int item){
  int before = r->place > 1 ? gp_ahead(r, g_order[r->place - 2]) : M(400);
  int behind = r->place < g_prix.many ? gp_ahead(g_order[r->place], r) : M(400);
  int bend = fx_abs(lap_step(r->at + M(40))->bend);
  if (item == ITEM_NITRO) return !r->car->slide && !r->push_beats && bend < 60;
  if (item == ITEM_FLARE) return before > M(10) && before < M(110);
  if (item == ITEM_ROPE) return before > M(18) && before < M(150);
  if (item == ITEM_OIL || item == ITEM_WORKS) return behind > M(4) && behind < M(26);
  if (item == ITEM_HORN) return behind < M(11) || before < M(11);
  return 1;
}

/* The keys of a beat. */
static void keys(struct Input* in){
  struct Racer* r = g_racers;
  struct Drive d;
  struct Driver was = g_drivers[0];
  memset(in, 0, sizeof *in);
  if (g_prix.phase == GP_COUNT){
    int from = COUNT_LONG - (g_hands.late < 4 ? 36 : g_hands.late < 9 ? 60 + (int)(dice % 40) : 240);
    in->held = g_prix.beats > from ? IN_GAS : 0;
    return;
  }
  if (g_prix.phase != GP_RACE) return;
  memset(&d, 0, sizeof d);
  g_drivers[0] = g_hands.how;
  int item = r->item, waits = r->waits, quick = r->quick;
  r->item = 0;
  driver_drive(r, &d);
  r->item = item;
  r->waits = waits;
  r->quick = quick;
  g_drivers[0] = was;
  /* A bend that asks for a drift: does he think of it? And then he begins and ends it a little late. */
  static int thought, thinks_of_it;
  if (d.drift && !thought) thinks_of_it = fx_random(&dice, 100) < g_hands.drifts;
  thought = d.drift ? 40 : thought ? thought - 1 : 0;
  if (!thinks_of_it) d.drift = 0;
  seen[seen_at % 32] = d;
  d.drift = seen[(seen_at + 32 - g_hands.late) % 32].drift;
  d.steer = seen[(seen_at + 31) % 32].steer;
  ++seen_at;
  static int goal;
  if (seen_at % 50 == 0) goal = CM(fx_random(&dice, 2 * g_hands.wander + 1) - g_hands.wander);
  r->lane = fx_toward(r->lane, goal, CM(6));
  if (lapse) --lapse;
  else if (fx_random(&dice, 1000) < g_hands.slips) lapse = 10 + fx_random(&dice, 25);
  if (lapse) d.steer = 0;
  if (d.drift && !r->car->charge && (owed > 0) != (d.steer > 0)) owed = 0;       /* nobody still presses the key of the last bend */
  owed += d.steer;
  if (owed > 128){ in->held |= IN_RIGHT; owed -= 256; }
  else if (owed < -128){ in->held |= IN_LEFT; owed += 256; }
  owed = fx_clamp(owed, -600, 600);
  if (d.gas) in->held |= IN_GAS;
  if (d.brake) in->held |= IN_BRAKE;
  static int drifted;
  if (d.drift || (r->wants && r->car->air && g_hands.late < 9)) in->held |= IN_DRIFT;
  if (in->held & IN_DRIFT && !drifted) in->pressed |= IN_DRIFT;
  drifted = in->held & IN_DRIFT;
  if (d.rush && g_hands.late < 12) in->held |= IN_RUSH;
  static int thinks, dodges;
  /* The sign that a flare comes: a good player holds something behind the car, or jumps aside at the last moment; one who
   * is not as good does so now and then. */
  int near = flare_near(r);
  if (!near) dodges = 0;
  else if (!dodges) dodges = fx_random(&dice, 100) < (g_hands.late < 4 ? 75 : g_hands.late < 9 ? 30 : 5) ? 1 : 2;
  if (item && !r->rattles && (item == ITEM_OIL || item == ITEM_WORKS || item == ITEM_FLARE) && dodges == 1) in->held |= IN_FLASH, in->pressed |= r->drags ? 0 : IN_FLASH;
  else if (dodges == 1 && near < M(16) + g_hands.late * M(1)) in->pressed |= r->side > 0 ? IN_SHUNT_L : IN_SHUNT_R;
  else if (item && !r->rattles){
    if (++thinks > 60 + g_hands.late * 12 && (g_hands.late > 3 || thinks > 60 * 9 || worth_it(r, item))){ in->pressed |= IN_FLASH; in->held |= IN_FLASH; thinks = 0; }
  }
}

/* What somebody's own hands do who says only where on the road he wants to be: -1, 0, 1 a third of it, 2 the line of a good
 * driver. `asks` are the keys that he holds himself. Short cuts he takes by keeping to their side. */
static void follow(struct Input* in, int lane, int asks){
  struct Racer* r = g_racers;
  struct Drive d;
  struct Driver was = g_drivers[0];
  static int ready;
  if (!ready || g_prix.phase == GP_COUNT) skill("middling", 1);
  ready = 1;
  memset(&d, 0, sizeof d);
  struct Step* s = lap_step(r->at + fx_max(r->car->v, SPEED(6)) * 30);
  g_drivers[0] = g_hands.how;
  g_drivers[0].drifts = asks & IN_DRIFT ? 90 : 0;
  int item = r->item, waits = r->waits, quick = r->quick, bus = r->bus, wants = r->wants;
  r->item = 0;
  r->bus = 1;                        /* he goes for nothing by himself */
  r->slips = 0;
  if (fx_abs(lane) < 2) r->lane = lane * CM(lane < 0 ? s->left : s->right) * 58 / 100 - CM(s->line) / 100 * (40 + g_hands.how.lines * 6 / 10);
  else r->lane = 0;
  if (!r->branch){
    r->cut = 0;
    for (int i = 0; i < g_lap.cuts; ++i)
      if (lap_wrap(g_lap.cut[i].from - r->at) < M(130) && (lane == -1 || lane == 1) && lane * g_lap.cut[i].side > 0) r->cut = i + 1;
    r->asked = r->cut;
  }
  int cut = r->cut;
  driver_drive(r, &d);
  if (!r->branch) r->cut = cut;
  r->item = item;
  r->waits = waits;
  r->quick = quick;
  r->bus = bus;
  r->wants = wants;                  /* tricks are his, too */
  g_drivers[0] = was;
  /* A drift begins to the side to which the road turns, and goes on for as long as he wants it. */
  if (asks & IN_DRIFT && !r->car->slide && !r->car->air){
    int bend = 0;
    for (int k = 0; k < 5; ++k) bend += lap_step(r->at + M(k * STEP_M * 2))->bend;
    if (bend) d.steer = bend > 0 ? 256 : -256;
  }
  if (d.drift && !r->car->charge && (owed > 0) != (d.steer > 0)) owed = 0;       /* nobody still presses the key of the last bend */
  owed += d.steer;
  if (owed > 128){ in->held |= IN_RIGHT; owed -= 256; }
  else if (owed < -128){ in->held |= IN_LEFT; owed += 256; }
  owed = fx_clamp(owed, -600, 600);
  if (d.gas) in->held |= IN_GAS;
  if (d.brake) in->held |= IN_BRAKE;
}

static int hits, falls, walls;       /* what has happened to us */

/* So many beats of the race with these hands, or until it is over; `after` is called after each. */
static void beats(int many, void (*after)(void)){
  while (many-- > 0 && g_prix.phase != GP_OFF){
    struct Input in;
    int hit = g_racers[0].hit, fall = me.car.fall;
    keys(&in);
    game_beat(&in);
    if (after) after();
    hits += g_racers[0].hit > hit;
    falls += me.car.fall && !fall;
    walls += (me.car.did & (DID_HIT | DID_SCRAPE)) != 0;
    if (g_prix.phase == GP_OVER && many > 100000) break;
  }
}

/* Everybody by place, a line each. */
static void order(void){
  for (int i = 0; i < g_prix.many; ++i){
    struct Racer* r = g_order[i];
    printf("  %2d %-7s lap %d at %4d m, %3d m/s, side %5d cm, best lap %d.%02d, gap %d m, bulbs %d, bar %d%s%s\n", i + 1, g_drivers[r->who].name, r->laps + 1, r->at >> 16, r->car->v * 60 >> 16, r->side / 655,
           r->lap_best / 60, r->lap_best % 60 * 100 / 60, gp_ahead(g_racers, r) >> 16, r->bulbs, r->car->bar * 100 >> 16, r->branch ? " short cut" : "", r->done ? " done" : "");
  }
}

/* Its number, by number or by name; -1. */
static int track_number(char* s){
  if (*s >= '0' && *s <= '9') return atoi(s);
  for (int i = 0; i < TRACKS; ++i) if (!strcmp(g_tracks[i].file + 3, s)) return i;
  return -1;
}

static int now_track, now_grid = 10, now_who;

/* A line of a script; 0, or what is not so. */
char* gp_command(char w[6][100], int n, void (*after)(void)){
  if (!strcmp(w[1], "drive")){
    if (skill(w[2], 1)) return "no such player";
    beats(n > 3 ? atoi(w[3]) * 60 : 1 << 30, after);
    return 0;
  }
  if (!strcmp(w[1], "hands")){
    int many = (atoi(w[2]) + 8) / 17, held = atoi(w[4]), tap = atoi(w[5]);
    int lane = !strcmp(w[3], "left") ? -1 : !strcmp(w[3], "right") ? 1 : !strcmp(w[3], "middle") ? 0 : 2;
    for (int i = 0; i < many; ++i){
      struct Input in;
      memset(&in, 0, sizeof in);
      if (g_prix.phase == GP_RACE && !me.scene && !prix_page()) follow(&in, lane, held);
      in.held |= held | (i < 4 ? tap : 0);
      if (!i) in.pressed = held | tap;
      course_beat(&in);
      if (after) after();
    }
    return 0;
  }
  if (!strcmp(w[1], "best")){
    int least = 0, times = atoi(w[2]);
    for (int k = 0; k < times; ++k){
      g_seed = 77 + k * 7919;
      if (gp_start(now_track, 1, 1, 1, 0)) return "no such track";
      skill("good", k);
      g_hands.how.clean = 100;
      g_hands.slips = 0;
      g_hands.wander = k * 13 % 160;
      g_hands.late = k % 4;
      g_hands.how.lines = 60 + k * 7 % 41;
      for (int i = 0; i < 60 * 240 && g_prix.phase != GP_OVER; ++i){
        beats(1, 0);
        ghosts_beat();
      }
      int took = g_racers[0].done;
      if (!took || (least && took >= least)) continue;
      least = took;
      ghosts_done(took, 1);
    }
    printf("%s: best of %d runs %d:%02d.%02d\n", g_tracks[now_track].name, times, least / 3600, least / 60 % 60, least % 60 * 100 / 60);
    return least ? 0 : "nobody has come in";
  }
  if (!strcmp(w[1], "order")){ order(); return 0; }
  if (!strcmp(w[1], "car")){ now_who = atoi(w[2]) % DRIVERS; return 0; }
  if (!strcmp(w[1], "give")){        /* gp give ITEM [WHO]: into the hand of us or of another one, played at once */
    struct Racer* r = &g_racers[n > 3 ? atoi(w[3]) : 0];
    r->item = atoi(w[2]);
    r->many = 1;
    r->rattles = r->safe = 0;
    item_play(r, 0);
    return 0;
  }
  if (!strcmp(w[1], "take")){        /* gp take ITEM: a cassette of ours that has just been picked up and still rattles */
    g_racers[0].item = atoi(w[2]);
    g_racers[0].many = 1;
    g_racers[0].rattles = 55;
    return 0;
  }
  if (!strcmp(w[1], "bare")){ g_prix.less |= 8; return 0; }
  if (!strcmp(w[1], "watch")){
    /* What every driver does in so many seconds: how much of the time he drifts, how his drifts end, what he touches. */
    static int drift[RACERS], kick[RACERS][4], wall[RACERS], hit[RACERS], fall[RACERS], trick[RACERS], brake[RACERS], speed[RACERS], stage[RACERS];
    int many = atoi(w[2]) * 60;
    skill(w[3][0] ? w[3] : "good", 1);
    for (int i = 0; i < many; ++i){
      for (int k = 0; k < g_prix.many; ++k) stage[k] = g_racers[k].car->slide ? car_stage(g_racers[k].car) : 0;
      beats(1, after);
      for (int k = 0; k < g_prix.many; ++k){
        struct Car* c = g_racers[k].car;
        drift[k] += c->slide != 0;
        if (!c->slide && c->did & DID_KICK) kick[k][stage[k]]++;
        wall[k] += (c->did & (DID_SCRAPE | DID_HIT)) != 0;
        hit[k] += (c->did & DID_HIT) != 0;
        fall[k] += c->fall == 1;
        trick[k] += g_racers[k].trick && g_racers[k].trick_beats == 1;
        brake[k] += c->dive > 200;
        speed[k] += c->v >> 8;
      }
    }
    for (int k = 0; k < g_prix.many; ++k) printf("  %-7s drifts %2d%%, pushes %d %d %d, %d beats at walls, %d into them, %d falls, %d tricks, brakes %d%%, %d m/s\n", g_drivers[k].name, drift[k] * 100 / many, kick[k][1], kick[k][2], kick[k][3], wall[k], hit[k], fall[k], trick[k], brake[k] * 100 / many, speed[k] / many * 60 / 256);
    return 0;
  }
  if (!strcmp(w[1], "trace")){       /* gp trace WHO BEATS EVERY: how one of them drives, line by line */
    struct Racer* r = &g_racers[atoi(w[2])];
    for (int i = 0; i < atoi(w[3]); ++i){
      beats(1, after);
      struct Car* c = r->car;
      if (i % fx_max(atoi(w[4]), 1) && !(c->did & (DID_HIT | DID_KICK | DID_DRIFT))) continue;
      int back = lap_back(&c->at);
      struct Step* s = lap_step(r->at);
      printf("  %4d m side %5d line %5d (%d %d) off %4d bend %4d %3d m/s wheel %4d %s slip %3d charge %3d%s%s%s%s\n", r->at >> 16, r->side / 655, s->line, -s->left, s->right, fx_turn(back ? ANGLE_HALF : 0, c->course) * 360 / 65536, s->bend, c->v * 60 >> 16,
             c->wheel, c->slide ? c->slide > 0 ? "R" : "L" : "-", c->slip * 360 / 65536, c->charge, c->did & DID_HIT ? " HIT" : "", c->did & DID_SCRAPE ? " scrape" : "", c->did & DID_KICK ? " kick" : "", c->air ? " air" : "");
    }
    return 0;
  }
  if (!strcmp(w[1], "place")){       /* gp place AT SIDE SPEED: our car there, metres and metres a second, the race going on */
    struct Spot t;
    struct Racer* r = g_racers;
    int by = M(atoi(w[2])) - r->at;
    lap_spot(&t, lap_wrap(M(atoi(w[2]))), M(atoi(w[3])));
    car_place(&me.car, t.edge, t.along, t.across, lap_back(&t));
    me.car.v = SPEED(atoi(w[4]));
    r->at += by;
    r->gone += by >> 8;
    if (g_prix.phase < GP_RACE){ g_prix.phase = GP_RACE; me.scene = 0; }
    game_eye(1);
    return 0;
  }
  if (!strcmp(w[1], "wait")){
    struct Input in;
    for (int i = atoi(w[2]) * 60; i > 0; --i){ memset(&in, 0, sizeof in); game_beat(&in); if (after) after(); }
    return 0;
  }
  if (!strcmp(w[1], "expect")){
    int k = atoi(w[3]);
    if (!strcmp(w[2], "place")) return g_racers[0].place <= k ? 0 : "a worse place";
    if (!strcmp(w[2], "bulbs")) return g_racers[0].bulbs >= k ? 0 : "fewer bulbs";
    if (!strcmp(w[2], "phase")) return g_prix.phase == k ? 0 : "another phase";
    if (!strcmp(w[2], "laps")) return g_racers[0].laps == k ? 0 : "other laps";
    if (!strcmp(w[2], "page")) return prix_page() == k ? 0 : "another page";
    if (!strcmp(w[2], "leg")) return g_prix.leg == k ? 0 : "another leg";
    if (!strcmp(w[2], "trick")) return (g_racers[0].trick != 0) == k ? 0 : "a trick, or none";
    if (!strcmp(w[2], "item")) return g_racers[0].item == k ? 0 : "something else in hand";
    if (!strcmp(w[2], "home")) return g_prix.home == k ? 0 : "not all have come in";
    if (!strcmp(w[2], "cars")) return g_prix.many == k ? 0 : "more or fewer cars";
    if (!strcmp(w[2], "track")) return g_lap.track == k ? 0 : "another track";
    if (!strcmp(w[2], "run")) return g_prix_save.total[g_lap.track] ? 0 : "no best run";
    if (!strcmp(w[2], "trophy")) return g_prix_save.trophy[k] ? 0 : "no trophy";
    return "expect what?";
  }
  if (!strcmp(w[1], "tours")){
    for (int t = 0; t < 2; ++t){
      int times = atoi(w[4]), ends[6] = {0}, sum = 0;
      for (int k = 0; k < times; ++k){
        g_seed = 1000 + k * 7717;
        if (gp_start(g_tours[t][0], atoi(w[3]), 10, 0, now_who)) return "no such track";
        gp_tour(g_tours[t], 5);
        skill(w[2], k);
        for (int i = 0; i < 60 * 900 && g_prix.phase != GP_OVER; ++i) beats(1, after);
        ends[g_prix.place == 1 ? 5 : g_prix.leg] += 1;
        sum += g_prix.place;
      }
      printf("%-8s class %s, tour %d: out at the pumps 1 to 5 [ %d %d %d %d %d ], won %d of %d, place %d.%d\n", w[2], w[3], t + 1, ends[0], ends[1], ends[2], ends[3], ends[4], ends[5], times, sum / times, sum * 10 / times % 10);
    }
    return 0;
  }
  if (!strcmp(w[1], "many")){
    int times = atoi(w[4]), places[RACERS + 1] = {0}, sum = 0, best = 0, time = 0, first = 0, spread = 0, changes = 0, lonely = 0, four = 0, missing = 0, threw = 0, races = 0;
    int far = 0;
    hits = falls = walls = 0;
    for (int k = 0; k < times; ++k){
      g_seed = 1000 + k * 7717;
      if (gp_start(now_track, atoi(w[3]), now_grid, 0, now_who)) return "no such track";
      skill(w[2], k);
      int was = 0;
      for (int i = 0; i < 60 * 400 && g_prix.phase != GP_OVER; ++i){
        beats(1, after);
        if (g_racers[0].place != was && was) ++changes;
        was = g_racers[0].place;
        int near = 0;                /* somebody within sixty metres, before us or behind us */
        for (int j = 1; j < g_prix.many; ++j) near |= fx_abs(gp_ahead(g_racers, &g_racers[j])) < M(60);
        if (g_prix.phase == GP_RACE){
          int least = M(400);
          for (int j = 1; j < g_prix.many; ++j) least = fx_min(least, fx_abs(gp_ahead(g_racers, &g_racers[j])));
          lonely += !near;
          far += least / 256 * 100 / fx_max(g_racers[0].car->v * 60 >> 8, 256 * 15);
          ++races;
          if (g_blame[0].beats == BLAME_LONG && g_blame[0].what && g_blame[0].who != NONE && g_blame[0].what != ITEM_OIL && g_blame[0].what != ITEM_WORKS && g_blame[0].what != ITEM_BLACKOUT && g_blame[0].what != ITEM_ROPE) ++threw;
        }
      }
      struct Racer* r = g_racers;
      places[r->place] += 1;
      sum += r->place;
      best += r->lap_best;
      time += g_prix.time;
      for (int i = 0; i < 60 * 90 && g_prix.home < RACERS; ++i) beats(1, 0);
      first += g_order[0]->done;
      if (g_order[RACERS - 1]->done){
        spread += (g_order[RACERS - 1]->done - g_order[0]->done) / 6;
        four += (g_order[3]->done - g_order[0]->done) / 6;
      } else ++missing;
    }
    printf("%-8s class %s: place %d.%d of 12 [", w[2], w[3], sum / times, sum * 10 / times % 10);
    for (int i = 1; i <= RACERS; ++i) printf(" %d", places[i]);
    printf(" ], best lap %d.%d s, race %d s (first %d s), %d.%d changes of place a minute, alone %d%%, a race: %d.%d hits, %d.%d falls, %d beats at walls; blows by rivals %d.%02d, first to last %d.%d s, first four %d.%d s, nearest %d.%02d s, %d not in\n", best / times / 60, best / times % 60 / 6, time / times / 60, first / times / 60,
           changes * 36000 / fx_max(time, 1) / 10, changes * 36000 / fx_max(time, 1) % 10, lonely * 100 / fx_max(time, 1), hits / times, hits * 10 / times % 10, falls / times, falls * 10 / times % 10, walls / times, threw / times, threw * 100 / times % 100, spread / times / 10, spread / times % 10, four / times / 10, four / times % 10, far / fx_max(races, 1) / 100, far / fx_max(races, 1) % 100, missing);
    return 0;
  }
  now_track = track_number(w[1]);
  if (now_track < 0) return "no such track";
  if (n > 3 && atoi(w[3])) now_grid = atoi(w[3]);
  return gp_start(now_track, n > 2 ? atoi(w[2]) : 1, now_grid, !strcmp(w[4], "alone"), now_who) ? "no file of this track" : 0;
}
