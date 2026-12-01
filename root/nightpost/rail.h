#ifndef NIGHTPOST_RAIL_H
#define NIGHTPOST_RAIL_H

#define RAIL_HZ 10
#define RAIL_SHIFTS 6
#define RAIL_MAX_JUNCTIONS 8
#define RAIL_MAX_SIGNALS 8
#define RAIL_MAX_TRAINS 12
#define RAIL_MAX_JOBS 16
#define RAIL_YARDS 4
#define RAIL_POINT_BITS 2

/* Each terminal accepts the mail whose waybill names its color. */
enum DepotColor { SCARLET, AMBER, TEAL, LILAC };

/* Every delivery clears the shift. An incident stops the timetable. */
enum RailStatus {
  RAIL_RUNNING,
  RAIL_CLEAR,
  RAIL_FAULT
};

/* Incidents identify simulator outcomes independently of their display text. */
enum RailIncidentKind {
  RAIL_INCIDENT_NONE,
  RAIL_INCIDENT_SWITCH,
  RAIL_INCIDENT_DISPATCH,
  RAIL_INCIDENT_CAPACITY,
  RAIL_INCIDENT_JUNCTION,
  RAIL_INCIDENT_BLOCK,
  RAIL_INCIDENT_DEPOT
};

/* Facing branches can be encoded in an order. Through moves need no instruction. */
enum RailTurn { RAIL_THROUGH, RAIL_BRANCH_A, RAIL_BRANCH_B, RAIL_BLOCKED };

/* Events let the dispatcher play cues without depending on presentation timing. */
enum RailEvent {
  RAIL_EVENT_INCOMING = 1,
  RAIL_EVENT_DELIVERY = 2,
  RAIL_EVENT_FAULT = 4,
  RAIL_EVENT_CLEAR = 8
};

/* A point in the diagram. Terminal, junction, and signal use -1 if absent. */
struct RailNode {
  int x;
  int y;
  int terminal;
  int junction;
  int signal;
};

/* A bidirectional single-train block with a travel time in 10 Hz ticks. */
struct RailEdge {
  int a;
  int b;
  int ticks;
};

/* A departure and its waybill. A zero due tick gives the mail no deadline. */
struct RailJob {
  int tick;
  int start;
  int color;
  int due;
  int express;
};

/* A facing train chooses a branch. A trailing train takes the common stem. */
struct RailSwitch {
  int stem;
  int branch_a;
  int branch_b;
};

/* A complete timetable and the ordered diagram that goes with it. */
struct RailShift {
  const char *name;
  const char *brief;
  int node_count;
  int edge_count;
  int junction_count;
  int signal_count;
  int job_count;
  const struct RailNode *nodes;
  const struct RailEdge *edges;
  const struct RailJob *jobs;
  const struct RailSwitch *switches;
};

/*
 * Progress divided by duration interpolates from source to destination. A
 * train held red remains at its 'to' node and keeps its approach block.
 */
struct RailTrain {
  int active;
  int from;
  int to;
  int progress;
  int duration;
  int color;
  int waiting;
  int edge;
  int job;
  int motion;
};

/* A stopped or predicted incident names its trains and the affected track.
 * A negative edge marks a node incident. A negative second means one train. */
struct RailIncident {
  const char *reason;
  int tick;
  int node;
  int edge;
  int first;
  int second;
  int kind;
};

/* A single dispatcher's simulation. Each tick considers all trains together. */
struct RailState {
  const struct RailShift *shift;
  int ticks;
  int delivered;
  int on_time;
  unsigned delivered_jobs;
  unsigned late_jobs;
  int arrival_ticks[RAIL_MAX_JOBS];
  int status;
  int junctions[RAIL_MAX_JUNCTIONS];
  int signals[RAIL_MAX_SIGNALS];
  /* Each facing point uses two bits. Zero delegates to the manual lever. */
  unsigned orders[RAIL_MAX_JOBS];
  struct RailTrain trains[RAIL_MAX_TRAINS];
  int next_job;
  struct RailIncident incident;
};

/* Look up an immutable shift by its zero-based chapter, or return null. */
const struct RailShift *rail_shift(int chapter);

/* Read the currently selected facing branch at a junction node. */
int rail_branch(const struct RailState *state, int node);

/* Reset the timetable with all junctions on branch A and signals green. */
void rail_start(struct RailState *state, int chapter);

/* Borrow a generated shift until the dispatcher and its snapshots are reset. */
void rail_begin(struct RailState *state, const struct RailShift *shift);

/* Express services cover a block in three quarters of the usual time. */
int rail_block_ticks(const struct RailEdge *edge, int express);

/* Read the opposite block endpoint, or return -1 when it misses the node. */
int rail_neighbor(const struct RailEdge *edge, int node);

/* Check if a move obeys the point geometry and name its facing branch. */
int rail_turn(const struct RailShift *shift, int from, int node, int to);

/* Resolve the ordered branch or the manual lever for these points. */
int rail_points(const struct RailState *state, int job, int junction);

/* Read the next block for a service, or use the manual points if job is -1. */
int rail_job_exit(const struct RailState *state, int job, int from, int node);

/* Advance all trains one tick and report the events that occurred. */
int rail_step(struct RailState *state);

/* Throw a valid junction during a running shift. */
int rail_switch(struct RailState *state, int index);

/* Change a valid signal during a running shift. Green is 1 and red is 0. */
int rail_signal(struct RailState *state, int index);

#endif
