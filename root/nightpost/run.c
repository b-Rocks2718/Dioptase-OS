/* Build a railway and book space on it before publishing the timetable. The
 * reservation model uses the same inclusive block and crossing ticks as rail.c.
 * A rehearsal applies those reservations through the normal point and signal APIs. */
#include "run.h"

#define RUN_WAVES 3
#define ROUTE_CHOICES 4
#define CLEARANCE_TICKS 7
#define LEVER_LEAD_TICKS 4
#define HOLD_STEP 6
#define HOLD_MAX 48
#define DEPARTURE_SLIP 18
#define DEPARTURE_STEP 3
#define FIRST_DEPARTURE 28

/* The between-yard railway can offer parallel routes or two consecutive meets. */
enum RunLayout { RUN_LOOP, RUN_DOUBLE, RUN_TRIPLE };

/* A bounded depth-first walk records alternate paths through facing points. */
struct RouteSearch {
  const struct RunRound *round;
  int count;
  int target;
  struct RunPath walk;
  struct RunPath choices[ROUTE_CHOICES];
};

static const char *const leg_names[RUN_LEGS] = {
  "CINDER REACH", "SILVER MARSH", "WINTER DIVIDE", "MOON TERMINAL"
};
static const char *const leg_briefs[RUN_LEGS] = {
  "Divide the opposing trains between the two sides of the reach.",
  "Two meets share a short trunk. Leave its ends clear.",
  "Express mail runs faster. Check the deadlines on the waybills.",
  "Use all three paths to keep the rush clear of the terminal throats."
};
static const int leg_districts[RUN_LEGS] = {0, 1, 3, 4};

/* Use an unsigned 32-bit stream so a run code reproduces the same railway. */
static unsigned draw(unsigned *state) {
  unsigned value = *state;
  value ^= value << 13;
  value ^= value >> 17;
  value ^= value << 5;
  *state = value;
  return value;
}

/* Choose a bounded variation without changing the generator's sequence on retry. */
static int pick(unsigned *state, unsigned limit) {
  return (int)(draw(state) % limit);
}

/* Keep the leg's title consistent between its board and the receipt. */
const char *run_leg_name(int leg) {
  return leg >= 0 && leg < RUN_LEGS ? leg_names[leg] : "";
}

/* The early departures are pairs. Later waves send followers through the meets. */
static int wave_mail(int leg, int wave) {
  if (leg == 0 || (leg == 1 && wave == 0)) return 2;
  if (leg == RUN_LEGS - 1 && wave > 0) return 4;
  return 3;
}

/* Count the whole leg so the receipt can show future quotas as well. */
int run_leg_mail(int leg) {
  if (leg < 0 || leg >= RUN_LEGS) return 0;
  int mail = 0;
  for (int wave = 0; wave < RUN_WAVES; ++wave) mail += wave_mail(leg, wave);
  return mail;
}

/* Add one of the bounded layout's nodes. Its control assignment follows later. */
static int add_node(struct RunRound *round, int x, int y, int yard, int signal) {
  int index = round->shift.node_count++;
  struct RailNode node = {x, y, yard, -1, signal};
  round->nodes[index] = node;
  return index;
}

/* Approximate block length by its dominant axis, with some variation in grade. */
static void add_block(struct RunRound *round, unsigned *seed, int a, int b) {
  int dx = round->nodes[a].x - round->nodes[b].x;
  int dy = round->nodes[a].y - round->nodes[b].y;
  if (dx < 0) dx = -dx;
  if (dy < 0) dy = -dy;
  int span = dx > dy ? dx : dy;
  struct RailEdge edge = {a, b, 5 + span / 2 + pick(seed, 6)};
  round->edges[round->shift.edge_count++] = edge;
}

/* Assign the stem and the two legal facing routes at a turnout. */
static void turnout(struct RunRound *round, int node, int stem, int a, int b) {
  int index = round->shift.junction_count++;
  struct RailSwitch sw = {stem, a, b};
  round->nodes[node].junction = index;
  round->switches[index] = sw;
}

/* Place the terminal fans first so the node number also identifies the yard. */
static void build_yards(struct RunRound *round, unsigned *seed, int center) {
  int flip = pick(seed, 2);
  for (int yard = 0; yard < RAIL_YARDS; ++yard) {
    int y = center + (((yard ^ flip) & 1) ? 51 : -51) + pick(seed, 11) - 5;
    add_node(round, yard < TEAL ? 17 : 217, y, yard, -1);
  }
  for (int yard = 0; yard < RAIL_YARDS; ++yard) {
    int y = (round->nodes[yard].y * 3 + center) / 4;
    int signal = add_node(round, yard < TEAL ? 35 : 200, y, -1, yard);
    add_block(round, seed, yard, signal);
  }
  int west = add_node(round, 53, center, -1, -1);
  int east = add_node(round, 183, center, -1, -1);
  for (int yard = 0; yard < RAIL_YARDS; ++yard) {
    add_block(round, seed, RAIL_YARDS + yard, yard < TEAL ? west : east);
  }
}

/* The outer nodes of a loop connect through two distinct waypoints. */
static void build_loop(struct RunRound *round, unsigned *seed, int left, int right,
                       int in, int out, int spread) {
  int spacing = round->nodes[right].x - round->nodes[left].x;
  int mid = round->nodes[left].x + spacing / 2;
  int y = round->nodes[left].y;
  int shoulder = spacing > 70 ? spacing / 4 : 0;
  int high = add_node(round, mid - shoulder - pick(seed, 7), y - spread - pick(seed, 8), -1, -1);
  int low = add_node(round, mid - shoulder + pick(seed, 7), y + spread + pick(seed, 8), -1, -1);
  int high_end = high;
  int low_end = low;
  if (shoulder) {
    high_end = add_node(round, mid + shoulder + pick(seed, 6), round->nodes[high].y + pick(seed, 9) - 4, -1, -1);
    low_end = add_node(round, mid + shoulder - pick(seed, 6), round->nodes[low].y + pick(seed, 9) - 4, -1, -1);
    add_block(round, seed, high, high_end);
    add_block(round, seed, low, low_end);
  }
  add_block(round, seed, left, high);
  add_block(round, seed, high_end, right);
  add_block(round, seed, left, low);
  add_block(round, seed, low_end, right);
  turnout(round, left, in, high, low);
  turnout(round, right, out, high_end, low_end);
}

/* Divide the lower route again, leaving a through line above both branches. */
static void build_three(struct RunRound *round, unsigned *seed, int left, int right,
                        int in, int out) {
  int center = round->nodes[left].y;
  int high_a = add_node(round, 91, center - 49 - pick(seed, 6), -1, -1);
  int high_b = add_node(round, 149, center - 45 - pick(seed, 7), -1, -1);
  int fork_a = add_node(round, 94, center + 7, -1, -1);
  int fork_b = add_node(round, 147, center + 7, -1, -1);
  int low_a = add_node(round, 106, center + 45 + pick(seed, 7), -1, -1);
  int low_b = add_node(round, 137, center + 45 + pick(seed, 7), -1, -1);
  add_block(round, seed, left, high_a);
  add_block(round, seed, high_a, high_b);
  add_block(round, seed, high_b, right);
  add_block(round, seed, left, fork_a);
  add_block(round, seed, fork_a, fork_b);
  add_block(round, seed, fork_a, low_a);
  add_block(round, seed, low_a, low_b);
  add_block(round, seed, low_b, fork_b);
  add_block(round, seed, fork_b, right);
  turnout(round, left, in, high_a, fork_a);
  turnout(round, fork_a, left, fork_b, low_a);
  turnout(round, fork_b, right, fork_a, low_b);
  turnout(round, right, out, high_b, fork_b);
}

/* Join two terminal fans through one of the bounded sets of passing tracks. */
static void build_railway(struct RunRound *round, unsigned *seed, int layout) {
  int center = 110 + pick(seed, 13) - 6;
  build_yards(round, seed, center);
  int west = round->shift.node_count - 2;
  int east = west + 1;
  int left = add_node(round, 73, center, -1, -1);
  int right = add_node(round, 165, center, -1, -1);
  add_block(round, seed, west, left);
  add_block(round, seed, right, east);
  turnout(round, west, left, RAIL_YARDS + SCARLET, RAIL_YARDS + AMBER);
  if (layout == RUN_DOUBLE) {
    int meet_a = add_node(round, 110, center, -1, -1);
    int meet_b = add_node(round, 129, center, -1, -1);
    add_block(round, seed, meet_a, meet_b);
    build_loop(round, seed, left, meet_a, west, meet_b, 34 + pick(seed, 6));
    build_loop(round, seed, meet_b, right, meet_a, east, 34 + pick(seed, 10));
  } else if (layout == RUN_TRIPLE) {
    build_three(round, seed, left, right, west, east);
  } else {
    build_loop(round, seed, left, right, west, east, 34 + pick(seed, 14));
  }
  turnout(round, east, right, RAIL_YARDS + TEAL, RAIL_YARDS + LILAC);
}

/* A facing train may take either branch. A trailing train goes to the stem. */
static int legal_exit(const struct RunRound *round, int from, int node, int next) {
  int junction = round->nodes[node].junction;
  if (junction < 0 || from < 0) return 1;
  const struct RailSwitch *sw = round->switches + junction;
  if (from == sw->stem) return next == sw->branch_a || next == sw->branch_b;
  return next == sw->stem;
}

/* Collect simple routes in a stable order. An ordinary yard is a dead end. */
static void find_routes(struct RouteSearch *search, int from, int here,
                        unsigned seen, int depth) {
  if (depth >= RUN_PATH_NODES || search->count == ROUTE_CHOICES) return;
  search->walk.nodes[depth] = here;
  if (here == search->target) {
    search->walk.count = depth + 1;
    search->choices[search->count++] = search->walk;
    return;
  }
  if (from >= 0 && search->round->nodes[here].terminal >= 0) return;
  seen |= 1u << here;
  for (int i = 0; i < search->round->shift.edge_count; ++i) {
    const struct RailEdge *edge = search->round->edges + i;
    int next = edge->a == here ? edge->b : edge->b == here ? edge->a : -1;
    if (next < 0 || (seen & (1u << next)) || !legal_exit(search->round, from, here, next)) continue;
    search->walk.edges[depth] = i;
    find_routes(search, here, next, seen, depth + 1);
  }
}

/* Only the signal immediately out of the yard is used as timed storage. */
static int hold_at(const struct RunPath *path, int node_index) {
  return node_index == 1 ? path->hold : 0;
}

/* Compute arrivals with the same travel time and hold semantics as rail_step. */
static void time_path(const struct RunRound *round, struct RunPath *path,
                      int departure, int hold, int express) {
  path->hold = hold;
  path->arrival[0] = departure;
  for (int i = 1; i < path->count; ++i) {
    int travel = rail_block_ticks(round->edges + path->edges[i - 1], express);
    path->arrival[i] = path->arrival[i - 1] + hold_at(path, i - 1) + travel;
  }
}

/* Keep a human-sized gap between reservations on the same physical resource. */
static int overlaps(int first, int last, int other_first, int other_last) {
  return first <= other_last + CLEARANCE_TICKS && other_first <= last + CLEARANCE_TICKS;
}

/* Arrival and release both reserve the node. Each edge is held through its
 * arrival and any stop at the next signal, including when approaching in reverse. */
static int conflicts(const struct RunPath *a, const struct RunPath *b) {
  if (!overlaps(a->arrival[0], a->arrival[a->count - 1],
                b->arrival[0], b->arrival[b->count - 1])) return 0;
  for (int i = 0; i < a->count; ++i) {
    int first = a->arrival[i];
    int leaving = first + hold_at(a, i) + (i > 0 && i + 1 < a->count);
    for (int j = 0; j < b->count; ++j) {
      int same_node = a->nodes[i] == b->nodes[j];
      int same_edge = i + 1 < a->count && j + 1 < b->count && a->edges[i] == b->edges[j];
      if (!same_node && !same_edge) continue;
      int other_first = b->arrival[j];
      int other_leaving = other_first + hold_at(b, j) + (j > 0 && j + 1 < b->count);
      if (same_node && overlaps(first, leaving, other_first, other_leaving)) return 1;
      if (!same_edge) continue;
      int edge_start = i ? leaving : first;
      int edge_end = a->arrival[i + 1] + hold_at(a, i + 1);
      int other_start = j ? other_leaving : other_first;
      int other_end = b->arrival[j + 1] + hold_at(b, j + 1);
      if (overlaps(edge_start, edge_end, other_start, other_end)) return 1;
    }
  }
  return 0;
}

/* Earlier trains keep their reservations when a follower searches for a slot. */
static int path_clear(const struct RunRound *round, const struct RunPath *path) {
  for (int i = 0; i < round->shift.job_count; ++i) {
    if (conflicts(path, round->paths + i)) return 0;
  }
  return 1;
}

/* Record the first usable route and its fair due tick, then expose the waybill. */
static void post(struct RunRound *round, struct RunPath *path, int start,
                 int target, int express, int grace) {
  int index = round->shift.job_count++;
  struct RailJob job = {path->arrival[0], start, target,
                        path->arrival[path->count - 1] + grace, express};
  round->jobs[index] = job;
  round->paths[index] = *path;
}

/* Find the last booking's completion before starting another busy period. */
static int last_arrival(const struct RunRound *round) {
  int result = 0;
  for (int i = 0; i < round->shift.job_count; ++i) {
    const struct RunPath *path = round->paths + i;
    int end = path->arrival[path->count - 1];
    if (end > result) result = end;
  }
  return result;
}

/* Search alternates and short red-signal holds before delaying a departure.
 * If the busy window is full, book the train after every existing reservation. */
static int book(struct RunRound *round, unsigned *seed, int start, int target,
                int wish, int express, int grace, void (*service)(void)) {
  struct RouteSearch search = {0};
  search.round = round;
  search.target = target;
  find_routes(&search, -1, start, 0, 0);
  if (!search.count) return 0;
  int preferred = pick(seed, (unsigned)search.count);
  int size = round->shift.job_count;
  if (size && wish < round->jobs[size - 1].tick) wish = round->jobs[size - 1].tick;
  for (int slip = 0; slip <= DEPARTURE_SLIP; slip += DEPARTURE_STEP) {
    if (service) service();
    for (int hold = 0; hold <= HOLD_MAX; hold += HOLD_STEP) {
      for (int i = 0; i < search.count; ++i) {
        int choice = (preferred + i) % search.count;
        struct RunPath *path = search.choices + choice;
        time_path(round, path, wish + slip, hold, express);
        if (path_clear(round, path)) {
          post(round, path, start, target, express, grace);
          return 1;
        }
      }
    }
  }
  int after = last_arrival(round) + CLEARANCE_TICKS + 1;
  if (after < wish) after = wish;
  time_path(round, search.choices + preferred, after, 0, express);
  post(round, search.choices + preferred, start, target, express, grace);
  return 1;
}

/* Pair opposite departures from distinct yards, then add the optional followers. */
static int schedule(struct RunRound *round, unsigned *seed, int leg, void (*service)(void)) {
  int first = FIRST_DEPARTURE;
  for (int wave = 0; wave < RUN_WAVES; ++wave) {
    int target = 0;
    int origin = 0;
    int eastbound = pick(seed, 2);
    for (int order = 0; order < wave_mail(leg, wave); ++order) {
      int start = (eastbound ? SCARLET : TEAL) + pick(seed, 2);
      int end = (eastbound ? TEAL : SCARLET) + pick(seed, 2);
      int tick = first;
      if (order == 0) {
        origin = start;
        target = end;
      } else if (order == 1) {
        start = target ^ 1;
        end = origin ^ 1;
        tick += pick(seed, 7);
      } else {
        tick += order * 15 + pick(seed, 9);
      }
      int express = leg >= 2 && (order == 1 || order == 3);
      int grace = 44 - leg * 5 + pick(seed, 11) - express * 5;
      if (!book(round, seed, start, end, tick, express, grace, service)) return 0;
      eastbound ^= 1;
    }
    first = last_arrival(round) + 16 + pick(seed, 20);
  }
  return 1;
}

/* Each code is generated independently for each leg so replaying is stable. */
int run_generate(struct RunRound *round, int code, int leg, void (*service)(void)) {
  if (code < 0 || code >= RUN_CODE_COUNT || leg < 0 || leg >= RUN_LEGS) return 0;
  unsigned seed = 0x93E72A59u ^ ((unsigned)code * 0x9E3779B1u) ^ ((unsigned)leg * 0x45D9F3Bu);
  if (!seed) seed = 1;
  struct RailShift shift = {leg_names[leg], leg_briefs[leg], 0, 0, 0, RAIL_YARDS, 0,
                            round->nodes, round->edges, round->jobs, round->switches};
  round->shift = shift;
  round->district = leg_districts[leg];
  round->terrain = draw(&seed);
  int layout = leg == 0 ? RUN_LOOP : leg == 3 ? RUN_TRIPLE : RUN_DOUBLE;
  if (leg == 2 && pick(&seed, 2)) layout = RUN_TRIPLE;
  build_railway(round, &seed, layout);
  return schedule(round, &seed, leg, service);
}

/* Set the aspects shortly before the planned arrival and release on its exact
 * tick. The reservation gap gives the points time to settle between trains. */
void run_reference(const struct RunRound *round, struct RailState *state) {
  int next_tick = state->ticks + 1;
  unsigned reds = 0;
  for (int i = 0; i < round->shift.job_count; ++i) {
    const struct RunPath *path = round->paths + i;
    if (path->hold && next_tick >= path->arrival[1] - LEVER_LEAD_TICKS &&
        next_tick <= path->arrival[1] + path->hold) {
      int signal = round->nodes[path->nodes[1]].signal;
      reds |= 1u << signal;
    }
    for (int j = 1; j + 1 < path->count; ++j) {
      if (next_tick != path->arrival[j] + hold_at(path, j) + 1 - LEVER_LEAD_TICKS) continue;
      int index = round->nodes[path->nodes[j]].junction;
      if (index < 0) continue;
      const struct RailSwitch *sw = round->switches + index;
      if (path->nodes[j - 1] != sw->stem) continue;
      int want = path->nodes[j + 1] == sw->branch_b;
      if (state->junctions[index] != want) rail_switch(state, index);
    }
  }
  for (int i = 0; i < round->shift.signal_count; ++i) {
    int green = !(reds & (1u << i));
    if (state->signals[i] != green) rail_signal(state, i);
  }
}
