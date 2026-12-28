/* What grows, hangs and stands in the Hollow (terra_in.h). */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

void deep_begin(void){ }

void deep_grow(int tx, int tz, int piece){
  draw_on_tile(tx, tz);
  if (piece == 0) ore_grow(tx, tz);
}
