#ifndef SKY_EFFORT_H
#define SKY_EFFORT_H
/* The parent samples finished drawing orders, excluding refresh waits. At
 * 3000 PIT ticks per second and 60 refreshes per second, leave five ticks
 * for the copy and simulation. Recovery needs an extra ten ticks in hand. */
#define SAMPLE_PICTURES 10
#define MAX_REDUCTION 8
#define LATE_DRAW 45
#define EARLY_DRAW 35

/* Private history. Only the selected reduction crosses the crew barrier. */
struct Effort {
  int reduction;
  int pictures;
  int cost;
  int spare;
};

/* Discard the large first fill after a cut. Take one step per ten sustained
 * overruns, but wait eighty quick pictures before trying more detail. */
static int adapt(struct Effort* e, int cost, int clear){
  if (clear){
    e->reduction = e->pictures = e->cost = e->spare = 0;
    return 0;
  }
  e->cost += cost > 100 ? 100 : cost;
  if (++e->pictures == SAMPLE_PICTURES){
    if (e->cost > LATE_DRAW * SAMPLE_PICTURES && e->reduction < MAX_REDUCTION) ++e->reduction;
    if (e->cost >= EARLY_DRAW * SAMPLE_PICTURES) e->spare = 0;
    else if (++e->spare == 8){
      if (e->reduction) --e->reduction;
      e->spare = 0;
    }
    e->pictures = e->cost = 0;
  }
  return e->reduction;
}
#endif
