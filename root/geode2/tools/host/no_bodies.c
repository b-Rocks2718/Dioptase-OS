/* For programs that show a world without the game: there are no bodies made of blocks, and
 * a job of the crew is done at once. */
#include "../../body.h"
#include "../../geo.h"
#include "../../crew.h"

struct Body* bodies;
int body_init(void){ return 0; }

void crew_job(int job, int step, int pieces){
  for (int i = 0; i < pieces; ++i){
    if (job == JOB_LIGHT) light_piece(step, i);
    else if (job == JOB_COLUMNS) world_rows(i * FOUND_ROWS, (i + 1) * FOUND_ROWS);
    else if (job == JOB_SHADE) tables_shade(i * 4, i * 4 + 4, step);
  }
}

/* Nor is there any far land. */
void far_column(struct View* v, int heading, int length, unsigned short* out, unsigned short* deep, int row0, int row1, int deep_as){
  if (v && heading == length && out && deep && row0 == row1 && deep_as) return;
}
