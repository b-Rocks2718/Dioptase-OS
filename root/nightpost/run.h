#ifndef NIGHTPOST_RUN_H
#define NIGHTPOST_RUN_H

#include "rail.h"

#define RUN_CODE_COUNT 10000
#define RUN_LEGS 4
#define RUN_MAX_NODES 28
#define RUN_MAX_EDGES 32
#define RUN_PATH_NODES 20
#define RUN_MAX_WAYBILLS 11

/* A reserved route records the arrival at each node and a hold at its first signal. */
struct RunPath {
  int count;
  int nodes[RUN_PATH_NODES];
  int edges[RUN_PATH_NODES];
  int arrival[RUN_PATH_NODES];
  int hold;
};

/* A generated leg owns the storage referenced by its immutable shift. Keep it
 * in place while a dispatcher, its tape, or a forecast borrows the shift. */
struct RunRound {
  struct RailShift shift;
  struct RailNode nodes[RUN_MAX_NODES];
  struct RailEdge edges[RUN_MAX_EDGES];
  struct RailSwitch switches[RAIL_MAX_JUNCTIONS];
  struct RailJob jobs[RUN_MAX_WAYBILLS];
  struct RunPath paths[RUN_MAX_WAYBILLS];
  int district;
  unsigned terrain;
};

/* Generate one leg with a reserved solution. The optional foreground service
 * hook can refill audio during planning and may not modify the railway. */
int run_generate(struct RunRound *round, int code, int leg, void (*service)(void));

/* Return the title of a leg as printed on dispatch receipts. */
const char *run_leg_name(int leg);

/* Report the fixed mail quota for a leg, independent of the code. */
int run_leg_mail(int leg);

/* Apply the reserved points and signals for the next tick of a rehearsal. */
void run_reference(const struct RunRound *round, struct RailState *state);

#endif
