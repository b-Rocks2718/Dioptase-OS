#include "rail.h"
/* Distinguish an intermediate track node from a depot or neutral entry. */
#define NOT_A_TERMINUS (-2)

/* Campaign diagrams use pixel coordinates and carry mail without deadlines. */
#define POST(tick, start, color) {tick, start, color, 0, 0}

static const struct RailNode meadow_nodes[6] = {
  {18, 113, -1, -1, -1}, {100, 113, -1, 0, -1},
  {153, 76, -1, -1, -1}, {211, 76, SCARLET, -1, -1},
  {153, 151, -1, -1, -1}, {211, 151, TEAL, -1, -1}
};
static const struct RailEdge meadow_edges[5] = {
  {0, 1, 40}, {1, 2, 27}, {2, 3, 32}, {1, 4, 27}, {4, 5, 32}
};
static const struct RailSwitch meadow_switches[1] = {{0, 2, 4}};
static const struct RailJob meadow_jobs[4] = {
  POST(8, 0, SCARLET), POST(62, 0, TEAL), POST(116, 0, TEAL), POST(170, 0, SCARLET)
};

static const struct RailNode gloam_nodes[8] = {
  {18, 56, -1, -1, -1}, {62, 64, -1, -1, 0}, {106, 108, -1, 0, -1},
  {18, 156, -1, -1, -1}, {62, 151, -1, -1, 1}, {148, 108, -1, 1, -1},
  {214, 60, SCARLET, -1, -1}, {214, 155, TEAL, -1, -1}
};
static const struct RailEdge gloam_edges[7] = {
  {0, 1, 24}, {1, 2, 30}, {3, 4, 24}, {4, 2, 30},
  {2, 5, 25}, {5, 6, 40}, {5, 7, 40}
};
static const struct RailSwitch gloam_switches[2] = {{5, 1, 4}, {2, 6, 7}};
/* Each held service has room to wait for the bridge and still bring its mail in on time. */
static const struct RailJob gloam_jobs[4] = {
  {8, 0, SCARLET, 145, 0}, {8, 3, TEAL, 177, 0},
  {104, 0, SCARLET, 244, 0}, {104, 3, TEAL, 272, 0}
};

static const struct RailNode heron_nodes[9] = {
  {19, 110, SCARLET, -1, -1}, {46, 110, -1, -1, 0},
  {77, 109, -1, 0, -1}, {109, 62, -1, -1, -1}, {156, 63, -1, -1, -1},
  {110, 153, -1, -1, -1}, {157, 151, -1, -1, -1},
  {188, 110, -1, 1, -1}, {218, 110, TEAL, -1, -1}
};
static const struct RailEdge heron_edges[9] = {
  {0, 1, 17}, {1, 2, 19}, {2, 3, 29}, {3, 4, 28}, {4, 7, 29},
  {2, 5, 28}, {5, 6, 28}, {6, 7, 28}, {7, 8, 18}
};
static const struct RailSwitch heron_switches[2] = {{1, 3, 5}, {8, 4, 6}};
static const struct RailJob heron_jobs[6] = {
  POST(9, 0, TEAL), POST(9, 8, SCARLET), POST(163, 8, SCARLET), POST(173, 0, TEAL),
  POST(319, 0, TEAL), POST(319, 8, SCARLET)
};

static const struct RailNode frost_nodes[10] = {
  {19, 110, -1, -1, -1}, {64, 110, -1, 0, -1},
  {93, 63, -1, -1, 0}, {137, 63, -1, 1, -1},
  {211, 43, SCARLET, -1, -1}, {93, 154, -1, -1, 1},
  {211, 86, AMBER, -1, -1}, {137, 154, -1, 2, -1},
  {211, 132, TEAL, -1, -1}, {211, 176, LILAC, -1, -1}
};
static const struct RailEdge frost_edges[9] = {
  {0, 1, 32}, {1, 2, 29}, {2, 3, 25}, {3, 4, 45}, {3, 6, 45},
  {1, 5, 33}, {5, 7, 25}, {7, 8, 45}, {7, 9, 45}
};
static const struct RailSwitch frost_switches[3] = {{0, 2, 5}, {2, 4, 6}, {5, 8, 9}};
static const struct RailJob frost_jobs[8] = {
  POST(10, 0, SCARLET), POST(47, 0, LILAC), POST(83, 0, AMBER), POST(120, 0, TEAL),
  POST(156, 0, SCARLET), POST(193, 0, AMBER), POST(229, 0, LILAC), POST(266, 0, TEAL)
};

static const struct RailNode harbor_nodes[16] = {
  {18, 57, SCARLET, -1, -1}, {45, 63, -1, -1, 0},
  {18, 153, AMBER, -1, -1}, {45, 150, -1, -1, 1},
  {72, 108, -1, 0, -1}, {104, 108, -1, 1, -1},
  {120, 68, -1, -1, -1}, {153, 68, -1, -1, -1},
  {120, 151, -1, -1, -1}, {153, 151, -1, -1, -1},
  {170, 108, -1, 2, -1}, {191, 108, -1, 3, -1},
  {217, 53, TEAL, -1, -1}, {217, 163, LILAC, -1, -1},
  {204, 78, -1, -1, 2}, {204, 138, -1, -1, 3}
};
static const struct RailEdge harbor_edges[16] = {
  {0, 1, 16}, {1, 4, 29}, {2, 3, 16}, {3, 4, 29}, {4, 5, 20},
  {5, 6, 24}, {6, 7, 21}, {7, 10, 24}, {5, 8, 25}, {8, 9, 21}, {9, 10, 25},
  {10, 11, 17}, {11, 14, 20}, {14, 12, 17}, {11, 15, 20}, {15, 13, 17}
};
static const struct RailSwitch harbor_switches[4] = {
  {5, 1, 3}, {4, 6, 8}, {11, 7, 9}, {10, 14, 15}
};
static const struct RailJob harbor_jobs[6] = {
  POST(8, 0, LILAC), POST(8, 12, AMBER), POST(29, 2, TEAL),
  POST(241, 13, SCARLET), POST(245, 2, LILAC), POST(258, 12, AMBER)
};

static const struct RailNode dawn_nodes[18] = {
  {18, 58, SCARLET, -1, -1}, {31, 79, -1, -1, 0},
  {18, 162, AMBER, -1, -1}, {31, 143, -1, -1, 1},
  {48, 110, -1, 0, -1}, {75, 109, -1, 1, -1},
  {102, 52, -1, -1, -1}, {151, 52, -1, -1, -1},
  {102, 110, -1, 2, -1}, {150, 110, -1, 3, -1},
  {173, 109, -1, 4, -1}, {196, 109, -1, 5, -1},
  {217, 57, TEAL, -1, -1}, {217, 162, LILAC, -1, -1},
  {109, 166, -1, -1, -1}, {146, 166, -1, -1, -1},
  {206, 79, -1, -1, 2}, {206, 139, -1, -1, 3}
};
static const struct RailEdge dawn_edges[19] = {
  {0, 1, 16}, {1, 4, 22}, {2, 3, 16}, {3, 4, 22}, {4, 5, 18},
  {5, 6, 39}, {6, 7, 27}, {7, 10, 39},
  {5, 8, 18}, {8, 9, 26}, {9, 10, 19},
  {8, 14, 38}, {14, 15, 21}, {15, 9, 38},
  {10, 11, 16}, {11, 16, 23}, {16, 12, 16}, {11, 17, 23}, {17, 13, 16}
};
static const struct RailSwitch dawn_switches[6] = {
  {5, 1, 3}, {4, 6, 8}, {5, 9, 14}, {10, 8, 15}, {11, 7, 9}, {10, 16, 17}
};
static const struct RailJob dawn_jobs[10] = {
  POST(8, 0, TEAL), POST(8, 13, AMBER), POST(22, 2, LILAC),
  POST(271, 2, LILAC), POST(271, 12, SCARLET), POST(289, 0, TEAL),
  POST(530, 0, LILAC), POST(532, 13, SCARLET), POST(548, 2, TEAL), POST(552, 12, AMBER)
};

#define SIZE(array) (sizeof(array) / sizeof((array)[0]))
#define SHIFT(index, name, brief, map, signal_count) \
  { \
    struct RailShift plan = {name, brief, SIZE(map##_nodes), SIZE(map##_edges), \
      SIZE(map##_switches), signal_count, SIZE(map##_jobs), \
      map##_nodes, map##_edges, map##_jobs, map##_switches}; \
    shifts[index] = plan; \
  }

static struct RailShift shifts[RAIL_SHIFTS];
/* Indexed by RailIncidentKind so all views report the same fault. */
static const char *const incident_names[7] = {
  "", "NO ROUTE FROM SWITCH", "NO TRACK AT DISPATCH", "TOO MANY TRAINS ON TRACK",
  "TWO TRAINS AT ONE JUNCTION", "TWO TRAINS ON ONE BLOCK", "MAIL AT THE WRONG DEPOT"
};

/* Bind map pointers on first use, since bcc requires literal static initializers. */
const struct RailShift *rail_shift(int chapter) {
  if (chapter < 0 || chapter >= RAIL_SHIFTS) return 0;
  if (!shifts[0].nodes) {
    SHIFT(0, "LOW MEADOW", "Match each engine to its own color depot.", meadow, 0)
    SHIFT(1, "GLOAM BRIDGE", "Hold one train while the other clears the bridge.", gloam, 2)
    SHIFT(2, "HERON LOOP", "Put opposing trains on opposite sides of the lake.", heron, 1)
    SHIFT(3, "FROST RELAY", "Set the first fork, then follow the train east.", frost, 2)
    SHIFT(4, "LANTERN HARBOR", "Hold new departures to space trains on the loop.", harbor, 4)
    SHIFT(5, "DAWN EXPRESS", "Three routes through the yard. Watch the throats.", dawn, 4)
  }
  return &shifts[chapter];
}

/* Reset all live state, including trains left on the previous diagram. */
void rail_start(struct RailState *state, int chapter) {
  rail_begin(state, rail_shift(chapter));
}

/* Reset the live controls and waybills for an immutable timetable. */
void rail_begin(struct RailState *state, const struct RailShift *shift) {
  if (shift && (shift->job_count < 1 || shift->job_count > RAIL_MAX_JOBS)) shift = 0;
  state->shift = shift;
  state->ticks = 0;
  state->delivered = 0;
  state->on_time = 0;
  state->delivered_jobs = 0;
  state->late_jobs = 0;
  state->next_job = 0;
  struct RailIncident empty_incident = {0, -1, -1, -1, -1, -1, RAIL_INCIDENT_NONE};
  state->incident = empty_incident;
  state->status = RAIL_RUNNING;
  for (int i = 0; i < RAIL_MAX_JUNCTIONS; ++i) state->junctions[i] = 0;
  for (int i = 0; i < RAIL_MAX_SIGNALS; ++i) state->signals[i] = 1;
  for (int i = 0; i < RAIL_MAX_JOBS; ++i) {
    state->orders[i] = 0;
    state->arrival_ticks[i] = 0;
  }
  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
    struct RailTrain empty = {0};
    state->trains[i] = empty;
  }
}

/* Resolve a facing route without moving a train or toggling a switch. */
int rail_branch(const struct RailState *state, int node) {
  if (!state->shift || node < 0 || node >= state->shift->node_count) return -1;
  int junction = state->shift->nodes[node].junction;
  if (junction < 0) return -1;
  const struct RailSwitch *points = &state->shift->switches[junction];
  return state->junctions[junction] ? points->branch_b : points->branch_a;
}

/* Toggle the facing branch if the control exists on the active shift. */
int rail_switch(struct RailState *state, int index) {
  if (!state->shift || state->status != RAIL_RUNNING ||
      index < 0 || index >= state->shift->junction_count) return 0;
  state->junctions[index] ^= 1;
  return 1;
}

/* Set the opposite aspect without changing a train until the next tick. */
int rail_signal(struct RailState *state, int index) {
  if (!state->shift || state->status != RAIL_RUNNING ||
      index < 0 || index >= state->shift->signal_count) return 0;
  state->signals[index] ^= 1;
  return 1;
}

/* Resolve a neighbor, or -1 if the given block does not touch this node. */
int rail_neighbor(const struct RailEdge *edge, int node) {
  if (edge->a == node) return edge->b;
  if (edge->b == node) return edge->a;
  return -1;
}

/* Facing trains choose a branch, and trailing trains merge onto the stem. */
int rail_turn(const struct RailShift *shift, int from, int node, int to) {
  int junction = shift->nodes[node].junction;
  if (junction < 0 || from < 0) return RAIL_THROUGH;
  const struct RailSwitch *points = shift->switches + junction;
  if (from != points->stem) return to == points->stem ? RAIL_THROUGH : RAIL_BLOCKED;
  if (to == points->branch_a) return RAIL_BRANCH_A;
  return to == points->branch_b ? RAIL_BRANCH_B : RAIL_BLOCKED;
}

/* A waybill may reserve a facing branch without changing the manual lever. */
int rail_points(const struct RailState *state, int job, int junction) {
  if (job >= 0) {
    unsigned order = state->orders[job] >> (junction * RAIL_POINT_BITS);
    int branch = order & ((1u << RAIL_POINT_BITS) - 1u);
    if (branch) return branch;
  }
  return state->junctions[junction] ? RAIL_BRANCH_B : RAIL_BRANCH_A;
}

/* Try every adjacent block to find the one on the chosen route. */
int rail_job_exit(const struct RailState *state, int job, int from, int node) {
  const struct RailShift *shift = state->shift;
  int junction = shift->nodes[node].junction;
  int neighbor = -1;
  if (from >= 0 && junction >= 0) {
    const struct RailSwitch *points = &shift->switches[junction];
    neighbor = points->stem;
    if (from == points->stem) {
      neighbor = rail_points(state, job, junction) == RAIL_BRANCH_A
          ? points->branch_a : points->branch_b;
    }
  }
  for (int i = 0; i < shift->edge_count; ++i) {
    int end = rail_neighbor(&shift->edges[i], node);
    if (end >= 0 && end != from && (neighbor < 0 || end == neighbor)) return i;
  }
  return -1;
}

/* Round up the faster travel time so every nonempty block takes a tick. */
int rail_block_ticks(const struct RailEdge *edge, int express) {
  return express ? (edge->ticks * 3 + 3) / 4 : edge->ticks;
}

/* Claim a block and place an engine at its entrance. */
static void enter(const struct RailShift *shift, struct RailTrain *train, int edge, int node) {
  train->from = node;
  train->to = rail_neighbor(&shift->edges[edge], node);
  train->edge = edge;
  train->progress = 0;
  train->duration = rail_block_ticks(shift->edges + edge, shift->jobs[train->job].express);
  train->waiting = 0;
}

/* Preserve the incident on the board until the dispatcher retries. */
static int halt(struct RailState *state, int kind, int node, int edge,
                int first, int second) {
  struct RailIncident incident = {incident_names[kind], state->ticks, node, edge, first, second, kind};
  state->status = RAIL_FAULT;
  state->incident = incident;
  return RAIL_EVENT_FAULT;
}

/* Read the signal at the leading end of a train's approach block. */
static int red_ahead(const struct RailState *state, const struct RailTrain *train) {
  int signal = state->shift->nodes[train->to].signal;
  return signal >= 0 && !state->signals[signal];
}

/* An outer gate, including a neutral gate, is the end of a mail route. */
static int at_end(const struct RailShift *shift, const struct RailTrain *train) {
  int adjacent = 0;
  for (int i = 0; i < shift->edge_count; ++i) {
    if (rail_neighbor(&shift->edges[i], train->to) >= 0) ++adjacent;
  }
  return adjacent == 1;
}

/*
 * Propose all departures and arrivals before checking reservations. A train
 * standing at a signal reserves both its approach block and the signal node.
 * A train vacating a node still occupies that crossing during this tick, so
 * arrival and departure at the same node cannot pass through one another.
 */
int rail_step(struct RailState *state) {
  if (!state->shift || state->status != RAIL_RUNNING) return 0;
  const struct RailShift *shift = state->shift;
  struct RailTrain proposed[RAIL_MAX_TRAINS];
  int crossing[RAIL_MAX_TRAINS];
  int endpoint[RAIL_MAX_TRAINS];
  int events = 0;
  ++state->ticks;

  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
    proposed[i] = state->trains[i];
    crossing[i] = -1;
    endpoint[i] = NOT_A_TERMINUS;
    struct RailTrain *train = &proposed[i];
    if (!train->active) continue;
    if (train->progress == train->duration) {
      crossing[i] = train->to;
      if (red_ahead(state, train)) {
        train->waiting = 1;
        continue;
      }
      int edge = rail_job_exit(state, train->job, train->from, train->to);
      if (edge < 0) return halt(state, RAIL_INCIDENT_SWITCH, train->to, -1, train->job, -1);
      enter(shift, train, edge, train->to);
    }
    ++train->progress;
    ++train->motion;
    if (train->progress == train->duration) {
      crossing[i] = train->to;
      train->waiting = red_ahead(state, train);
      if (at_end(shift, train)) endpoint[i] = shift->nodes[train->to].terminal;
    }
  }

  int job_index = state->next_job;
  for (int i = 0; i < RAIL_MAX_TRAINS && job_index < shift->job_count; ++i) {
    const struct RailJob *job = &shift->jobs[job_index];
    if (job->tick > state->ticks) break;
    if (proposed[i].active) continue;
    int edge = rail_job_exit(state, job_index, -1, job->start);
    if (edge < 0) return halt(state, RAIL_INCIDENT_DISPATCH, job->start, -1, job_index, -1);
    proposed[i].active = 1;
    proposed[i].color = job->color;
    proposed[i].job = job_index;
    proposed[i].motion = 0;
    enter(shift, &proposed[i], edge, job->start);
    crossing[i] = job->start;
    ++job_index;
    events |= RAIL_EVENT_INCOMING;
  }
  if (job_index < shift->job_count && shift->jobs[job_index].tick <= state->ticks) {
    return halt(state, RAIL_INCIDENT_CAPACITY, shift->jobs[job_index].start, -1, job_index, -1);
  }

  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) state->trains[i] = proposed[i];
  state->next_job = job_index;
  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
    if (!proposed[i].active) continue;
    for (int j = i + 1; j < RAIL_MAX_TRAINS; ++j) {
      if (!proposed[j].active) continue;
      if (crossing[i] >= 0 && crossing[i] == crossing[j]) {
        return halt(state, RAIL_INCIDENT_JUNCTION, crossing[i], -1,
                    proposed[i].job, proposed[j].job);
      }
      if (proposed[i].edge == proposed[j].edge) {
        int node = crossing[i] >= 0 ? crossing[i] : crossing[j];
        if (node < 0) node = proposed[j].from;
        return halt(state, RAIL_INCIDENT_BLOCK, node, proposed[i].edge,
                    proposed[i].job, proposed[j].job);
      }
    }
    if (endpoint[i] != NOT_A_TERMINUS && endpoint[i] != proposed[i].color) {
      return halt(state, RAIL_INCIDENT_DEPOT, proposed[i].to, -1, proposed[i].job, -1);
    }
  }

  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
    if (endpoint[i] < 0) continue;
    int job = state->trains[i].job;
    int due = shift->jobs[job].due;
    state->trains[i].active = 0;
    state->arrival_ticks[job] = state->ticks;
    ++state->delivered;
    state->delivered_jobs |= 1u << job;
    if (!due || state->ticks <= due) ++state->on_time;
    else state->late_jobs |= 1u << job;
    events |= RAIL_EVENT_DELIVERY;
  }
  if (state->delivered == shift->job_count) {
    state->status = RAIL_CLEAR;
    events |= RAIL_EVENT_CLEAR;
  }
  return events;
}
