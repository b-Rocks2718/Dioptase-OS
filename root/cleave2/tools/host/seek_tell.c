/* What becomes of a way to the end after it was found: it is played again from
 * the beginning, made shorter, tried with clumsy hands, told in words, drawn and
 * recorded; see seek.h. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../things.h"
#include "../../tool.h"
#include "stage.h"
#include "seek.h"

unsigned tell_marks[4];
unsigned tell_used[4];
int tell_order[128];
int tell_events;
int tell_ticks;
int tell_cuts;

static double metres(int v){ return v / 65536.0; }

/* ---- playing again ---- */

/* Do the steps from the situation at hand; returns whether that led to the end.
 * tell_marks and the like describe it afterwards. */
static int play_steps(struct Step* steps, int n){
  for (int i = 0; i < n && !goal_reached() && !you[0].dead; i++) act(&steps[i].deed, steps[i].ticks);
  for (int i = 0; i < 4; i++){
    tell_marks[i] = worlds[0].fired_events[i];
    tell_used[i] = diary[i];
  }
  tell_ticks = worlds[0].time;
  tell_cuts = opened;
  return goal_reached() && !you[0].dead;
}

static int* first_state;

void tell_begin(int* first){ first_state = first; }

int tell_replay(struct Step* steps, int n){
  act_watch = write_diary;
  tell_events = 0;
  state_load(first_state);
  return play_steps(steps, n);
}

/* What a way costs that was just played. */
static int price(struct Step* steps, int n){
  int sum = worlds[0].time;
  for (int i = 0; i < n; i++) sum += burden(&steps[i].deed);
  return sum;
}

#define MAX_STEPS 2000

unsigned tell_keep[4];
unsigned tell_need[4];

/* The situations before each step of the way that is being made shorter, so that
 * a change in its middle need not be tried from the beginning. */
static int* stop[MAX_STEPS + 1];

/* Keep the situation at hand as the one before step i. */
static void note_stop(int i){
  static int words[STATE_WORDS];
  int n = state_save(words);
  free(stop[i]);
  stop[i] = malloc(n * 4);
  memcpy(stop[i], words, n * 4);
}

/* Do the steps from number `from` on, noting the situations before each of them
 * in `stop` if `note`. Returns what the way costs then, or -1 if it does not
 * lead to the end past what must be kept, or costs `limit` or more. */
static int price_from(struct Step* steps, int n, int from, int note, int limit){
  act_watch = write_diary;
  state_load(stop[from]);
  for (int i = from; i < n; i++){
    if (note) note_stop(i);
    act(&steps[i].deed, steps[i].ticks);
    if (goal_reached() || you[0].dead) break;
    if (worlds[0].time >= limit) return -1;
  }
  if (!goal_reached() || you[0].dead) return -1;
  for (int i = 0; i < 4; i++) if ((tell_keep[i] & ~worlds[0].fired_events[i]) || (tell_need[i] & ~diary[i])) return -1;
  int cost = price(steps, n);
  return cost < limit ? cost : -1;
}

int tell_shorten(struct Step* steps, int n, int seconds){
  static struct Step trial[MAX_STEPS];
  double until = now() + seconds;
  free(stop[0]);
  stop[0] = malloc(STATE_WORDS * 4);
  memcpy(stop[0], first_state, STATE_WORDS * 4);
  int best = price_from(steps, n, 0, 1, 1 << 30);
  if (best < 0) return n;
  int better = 1;
  while (better && now() < until){
    better = 0;
    /* Runs of steps, long ones first. */
    for (int run = fx_max(n / 2, 1); run >= 1 && now() < until; run = run > 4 ? run * 2 / 3 : run - 1){
      for (int i = 0; i + run <= n && now() < until; ){
        for (int k = i + run; k < n; k++) trial[k - run] = steps[k];
        int cost = price_from(trial, n - run, i, 0, best);
        if (cost >= 0){
          n -= run;
          for (int k = i; k < n; k++) steps[k] = trial[k];
          best = price_from(steps, n, i, 1, 1 << 30);
          better = 1;
        } else i++;
      }
    }
    /* A step that was broken off may do better if it is finished, and one that
     * waits may be done earlier. */
    for (int i = 0; i < n && now() < until; i++){
      for (int k = 0; k < 3; k++){
        struct Step was = steps[i];
        if (k == 0) steps[i].ticks = 1500;
        else if (steps[i].deed.what == DEED_WAIT) steps[i].deed.a = k == 1 ? was.deed.a / 2 : was.deed.a * 7 / 8;
        else steps[i].ticks = k == 1 ? was.ticks / 2 : was.ticks * 7 / 8;
        if (price_from(steps, n, i, 0, best) >= 0){
          best = price_from(steps, n, i, 1, 1 << 30);
          better = 1;
        } else steps[i] = was;
      }
    }
  }
  return n;
}

int tell_steady(struct Step* steps, int n, int max, int seconds){
  enum { TRIES = 16 };
  static struct Step trial[MAX_STEPS];
  static struct Step pauses[2] = {{{DEED_LAND, 240, {0, 0, 0}}, 1500}, {{DEED_WAIT, 25, {0, 0, 0}}, 1500}};
  double until = now() + seconds;
  int good = tell_clumsy(steps, n, TRIES);
  if (!tell_replay(steps, n)) return n;
  int limit = price(steps, n) * 5 / 4 + 60;
  for (int i = n - 1; i >= 0 && good < TRIES && now() < until; i--) for (int k = 0; k < 3 && good < TRIES; k++){
    /* Finish the step, or wait after it. */
    int m = n;
    if (k && (n == max || i == n - 1)) continue;
    for (int j = 0; j < n; j++) trial[j] = steps[j];
    if (k == 0) trial[i].ticks = 1500;
    else {
      for (int j = n; j > i + 1; j--) trial[j] = trial[j-1];
      trial[i+1] = pauses[k-1];
      m++;
    }
    if (!tell_replay(trial, m) || price(trial, m) > limit) continue;
    int lacks = 0;
    for (int j = 0; j < 4; j++) if ((tell_keep[j] & ~tell_marks[j]) || (tell_need[j] & ~tell_used[j])) lacks = 1;
    if (lacks) continue;
    int now_good = tell_clumsy(trial, m, TRIES);
    if (now_good <= good) continue;
    good = now_good;
    n = m;
    for (int j = 0; j < n; j++) steps[j] = trial[j];
  }
  return n;
}

int tell_clumsy(struct Step* steps, int n, int tries){
  int good = 0;
  act_watch = 0;
  for (int t = 0; t < tries; t++){
    state_load(first_state);
    for (int i = 0; i < n && !goal_reached() && !you[0].dead; i++){
      struct Step s = steps[i];
      struct Deed pause = {DEED_WAIT, 2 + any(12), {0, 0, 0}};
      if (s.deed.what == DEED_CUT || s.deed.what == DEED_PUT || s.deed.what == DEED_LEAP) for (int a = 0; a < 3; a++) s.deed.at[a] += any(9000) - 4500;
      if (s.deed.what != DEED_LAND && s.deed.what != DEED_STEER) act(&pause, 100);
      act(&s.deed, s.ticks);
    }
    for (int i = 0; i < 120 && !goal_reached() && !you[0].dead; i++){
      struct Deed pause = {DEED_WAIT, 1, {0, 0, 0}};
      act(&pause, 1);
    }
    good += goal_reached() && !you[0].dead;
  }
  return good;
}

/* ---- words ---- */

static const char* title;            /* of the way: file names without ending */
static int pictures;
static int drawn;                    /* pictures so far */
static int draw_in;                  /* ticks until the next one, or 0 */
static int was_at[3];                /* where the player was a tick ago, */
static int was_warps;
static int was_grounded;
static int was_up;
static int said_at[3];               /* and when something was last said */
static int air_from[3];              /* where they left the ground, */
static int air_time;                 /* how long ago */
static int fast;                     /* and their greatest speed since */

#define MAX_RECORD 40000
static unsigned record[MAX_RECORD][2];
static int nrecord;
static unsigned way;                 /* the sum by which the guest test compares */

static const char* walls[6] = {"east wall", "west wall", "north wall", "south wall", "ceiling", "floor"};
static const char* ways_up[6] = {"east", "west", "north", "south", "up", "down"};

/* What to call an end. */
static const char* end_name(int k){
  static char text[24];
  if (k == 0) return "end A";
  if (k == 1) return "end B";
  sprintf(text, "the passage %d", cleft[k].number);
  return text;
}

/* The boxes have the numbers that play.c gives them. */
static int box_number(int thing){
  int n = 0;
  for (int i = 0; i < thing; i++) n += world->thing[i].type == ENT_BOX;
  return n;
}

/* A picture in so many ticks, unless one is due already. */
static void moment(int in){
  if (pictures && drawn < 40 && !draw_in) draw_in = in;
}

/* Begin a line with the time; tell first where they have walked to. */
static void line(void){
  static int last;                   /* tick of the last line */
  int more = last == worlds[0].time;
  last = worlds[0].time;
  if (!more && far_apart(was_at, said_at) > sized(3 * ONE_M / 2, fx_min(you[eyes].size, 0)) && was_grounded)
    printf("    %5.1f  walks to %.1f %.1f %.1f\n", worlds[0].time / 60.0, metres(was_at[0]), metres(was_at[1]), metres(was_at[2]));
  printf("    %5.1f  ", worlds[0].time / 60.0);
  for (int a = 0; a < 3; a++) said_at[a] = you[eyes].pos[a];
}

/* The thing of a type that is at a place, or -1. */
static int thing_at(int* at, int type){
  for (int i = 0; i < world->nthings; i++) if (world->thing[i].type == type && far_apart(world->thing[i].pos, at) < 100) return i;
  return -1;
}

/* A line about something that was heard, and a picture if it is worth one. */
static void tell_cue(struct Cue* c){
  double x = metres(c->at[0]), y = metres(c->at[1]), z = metres(c->at[2]);
  struct Player* p = &you[eyes];
  int i;
  switch (c->what){
  case CUE_OPEN:
    if (!shot_opened || far_apart(c->at, shot) > 10) return;
    line();
    i = p->last_fired;
    printf("cuts %s at %.1f %.1f %.1f in the %s", end_name(i), metres(cleft[i].pos[0]), metres(cleft[i].pos[1]), metres(cleft[i].pos[2]), walls[cleft[i].dir]);
    if (cleft[i].size) printf(" (class %d)", cleft[i].size);
    printf(", from %.1f %.1f %.1f%s\n", metres(p->pos[0]), metres(p->pos[1]), metres(p->pos[2]), p->grounded ? "" : p->held ? ", held by the light" : ", in the air");
    moment(12);
    return;
  case CUE_GRAB:
    line();
    i = -1;
    for (int k = 0; k < nyou; k++) if (you[k].holding >= 0 && far_apart(world->thing[you[k].holding].pos, c->at) < 2 * ONE_M) i = you[k].holding;
    printf("takes box %d at %.1f %.1f %.1f\n", i < 0 ? -1 : box_number(i), x, y, z);
    moment(10);
    return;
  case CUE_DROP: line(); printf("lets go of the box at %.1f %.1f %.1f\n", x, y, z); moment(30); return;
  case CUE_GONE: line(); printf("the box at %.1f %.1f %.1f dissolves\n", x, y, z); return;
  case CUE_BUTTON_ON:
    line();
    i = thing_at(c->at, ENT_PLATE);
    if (i >= 0) printf("the plate at %.1f %.1f %.1f goes down (signal %d)\n", x, y, z, world->thing[i].def->id);
    else if ((i = thing_at(c->at, ENT_PEDESTAL)) >= 0) printf("presses the button at %.1f %.1f %.1f (signal %d)\n", x, y, z, world->thing[i].def->id);
    else printf("something at %.1f %.1f %.1f is pressed\n", x, y, z);
    moment(10);
    return;
  case CUE_BUTTON_OFF: line(); printf("what was pressed at %.1f %.1f %.1f comes up again\n", x, y, z); return;
  case CUE_LIT: line(); printf("the beam reaches the receiver at %.1f %.1f %.1f\n", x, y, z); moment(5); return;
  case CUE_UNLIT: line(); printf("the receiver at %.1f %.1f %.1f goes dark\n", x, y, z); return;
  case CUE_FLUSH: line(); printf("the curtain at %.1f %.1f %.1f clears the ends or a box away\n", x, y, z); return;
  case CUE_PAD: line(); printf("the pad at %.1f %.1f %.1f throws\n", x, y, z); moment(20); return;
  case CUE_HELD: line(); printf("still light catches what is at %.1f %.1f %.1f\n", x, y, z); moment(5); return;
  case CUE_LET_GO: line(); printf("still light lets go of what is at %.1f %.1f %.1f\n", x, y, z); return;
  case CUE_FORK: line(); printf("walks through the fork: there are two now\n"); moment(20); return;
  case CUE_JOIN: line(); printf("the two are one again\n"); return;
  case CUE_SWAP: line(); printf("looks through the other one's eyes\n"); moment(5); return;
  case CUE_TOOL: line(); printf("finds a part of the cleaver at %.1f %.1f %.1f\n", x, y, z); return;
  case CUE_DIE: line(); printf("DIES\n"); return;
  case CUE_HUSH: line(); printf("everything loses its weight\n"); return;
  case CUE_WEIGHT: line(); printf("things have weight again\n"); return;
  case CUE_DONE: return;
  }
  if (c->what >= CUE_EVENT){
    line();
    printf("-- event %d --\n", c->what - CUE_EVENT);
    moment(1);
  }
}

/* The end that somebody has just gone into from a point near it. */
static int end_by(int* at){
  int best = 0;
  int bestd = 1 << 30;
  for (int k = 0; k < nends; k++){
    int d = far_apart(at, cleft[k].pos) - cleft[k].half_h;
    if (cleft_leads(k) && !cleft[k].one_way && d < bestd){ bestd = d; best = k; }
  }
  return best;
}

/* Records a tick without a word. */
static void after_quiet_tick(void){
  write_diary();
  unsigned a = act_input.buttons;
  unsigned b = (act_input.turn & 0xFFFF) | (unsigned)act_input.look << 16;
  if (nrecord && record[nrecord-1][1] == b && (record[nrecord-1][0] & 0xFFFF) == a && record[nrecord-1][0] >> 16 < 60000) record[nrecord-1][0] += 65536;
  else if (nrecord < MAX_RECORD){ record[nrecord][0] = a | 65536; record[nrecord++][1] = b; }
  for (int i = 0; i < nyou; i++) for (int k = 0; k < 3; k++) way = (way ^ (unsigned)you[i].pos[k]) * 16777619u;
}

/* Tells what has happened in a tick. */
static void after_tick(void){
  struct Player* p = &you[eyes];
  things_tick();
  tool_tick();
  after_quiet_tick();
  int forked = 0;                    /* shut behind them already; the cue tells it */
  for (int i = 0; i < ncues; i++) if (cues[i].what == CUE_FORK) forked = 1;
  if (warps != was_warps && !forked){
    int k = end_by(was_at);
    line();
    printf("goes into %s", end_name(k));
    printf(" and comes out of %s at %.1f %.1f %.1f", end_name(cleft[k].mate), metres(p->pos[0]), metres(p->pos[1]), metres(p->pos[2]));
    int v = fx_max(fx_max(fx_abs(p->vel[0]), fx_abs(p->vel[1])), fx_abs(p->vel[2]));
    if (v > 9000) printf(", at %.0f m/s", v * 60 / 65536.0);
    if (cleft[k].warp.shift) printf(", now of size %d", p->size);
    if (p->up != was_up) printf(", for them %s is up now", ways_up[p->up]);
    printf("\n");
    moment(6);
  }
  for (int i = 0; i < ncues; i++) tell_cue(&cues[i]);
  int v = fx_max(fx_max(fx_abs(p->vel[0]), fx_abs(p->vel[1])), fx_abs(p->vel[2]));
  if (p->grounded){
    if (air_time > 40 && !was_grounded){
      line();
      printf("lands at %.1f %.1f %.1f", metres(p->pos[0]), metres(p->pos[1]), metres(p->pos[2]));
      if (warps == was_warps && fast > 9000) printf(", after a flight of %.1f s at up to %.0f m/s", air_time / 60.0, fast * 60 / 65536.0);
      printf("\n");
    }
    air_time = 0;
    fast = 0;
  } else {
    if (was_grounded){
      for (int k = 0; k < 3; k++) air_from[k] = was_at[k];
    }
    air_time++;
    if (air_time == 41){
      int d[3];
      int l[3];
      for (int k = 0; k < 3; k++) d[k] = p->pos[k] - air_from[k];
      to_frame(p->up, d, l);
      if (l[2] < -ONE_M && warps == was_warps){ line(); printf("falls from %.1f %.1f %.1f\n", metres(air_from[0]), metres(air_from[1]), metres(air_from[2])); }
    }
    fast = fx_max(fast, v);
  }
  for (int k = 0; k < 3; k++) was_at[k] = p->pos[k];
  was_warps = warps;
  was_grounded = p->grounded;
  was_up = p->up;
  if (goal_reached()){
    line();
    printf("REACHES THE END at %.1f %.1f %.1f\n", metres(p->pos[0]), metres(p->pos[1]), metres(p->pos[2]));
    draw_in = pictures;
  }
  if (draw_in > 0 && --draw_in == 0){
    char path[512];
    sprintf(path, "%s_%02d.png", title, ++drawn);
    stage_look();
    host_png(path, stage_picture, SCR_W, SCR_H, 2);
    printf("           [%s]\n", path);
  }
}

/* The region from its beginning, for somebody who watches. */
static void begin(const char* name, int draw){
  title = name;
  pictures = draw;
  drawn = 0;
  draw_in = 0;
  nrecord = 0;
  way = 0;
  was_warps = 0;
  was_grounded = 1;
  was_up = you[0].up;
  air_time = 0;
  fast = 0;
  things_reset();
  tool_reset();
  for (int a = 0; a < 3; a++) was_at[a] = said_at[a] = you[0].pos[a];
  act_watch = after_tick;
}

/* Write the recording of what was played since begin(). */
static void finish(void){
  char path[512];
  act_watch = 0;
  if (!title) return;
  sprintf(path, "%s.dem", title);
  void* f = fopen(path, "wb");
  if (!f){ printf("seek: cannot write %s\n", path); return; }
  fwrite(&nrecord, 4, 1, f);
  fwrite(record, 8, nrecord, f);
  fwrite(&way, 4, 1, f);
  fclose(f);
  if (nrecord == MAX_RECORD) printf("seek: %s is cut off after %d changes of input\n", path, MAX_RECORD);
}

void tell(struct Step* steps, int n, const char* name, int draw){
  begin(name, draw);
  if (!play_steps(steps, n)) printf("    (the end was not reached: this way does not repeat, which is a bug of seek)\n");
  finish();
}

void tell_quietly(struct Step* steps, int n, const char* name){
  begin(name, 0);
  act_watch = after_quiet_tick;
  play_steps(steps, n);
  finish();
}

void tell_tape(int ticks, const char* name, int draw){
  struct Step all = {{DEED_TAPE, 0, {0, 0, 0}}, ticks};
  begin(name, draw);
  play_steps(&all, 1);
  act_watch = 0;
  printf("  %.1f s, %d cuts; the end was %sreached; the players went %s\n", worlds[0].time / 60.0, opened, goal_reached() ? "" : "NOT ",
    !tape_sum ? "their way" : tape_sum == way ? "exactly the way of the recording" : "ANOTHER WAY than when it was recorded");
}
