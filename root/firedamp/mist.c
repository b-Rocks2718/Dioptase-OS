/* The mist on heavy air; see mist.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "spark.h"
#include "shade.h"
#include "game.h"
#include "mist.h"

#define COLUMNS 88                   /* of four cells: the width of the picture and some more */
#define LOOKS 6                      /* columns in a tick */
#define THICK 3                      /* cells of it in a column below which it is only a trace */
static short whose[COLUMNS];         /* which column of the world that is, of all that would come here */
static short top[COLUMNS];           /* the row where heavy air begins in it, or 0 */
static int next;

/* How far above q the heavy air begins that is there, or -1 if it is only a trace. */
static int begins(unsigned short* q){
  int up = 0;
  int down = 0;
  while (up < THICK - 1 && CELL_MAT(q[-(up + 1) * WORLD_W]) == BLACKDAMP) up++;
  while (up + down < THICK - 1 && CELL_MAT(q[(down + 1) * WORLD_W]) == BLACKDAMP) down++;
  return up + down < THICK - 1 ? -1 : up;
}

/* A row of the world fills a page of memory, and there is room for the addresses of few pages at a time (16 on this
 * machine): whoever goes down a column pays more for the pages than for the looks. So the columns of a tick are looked at
 * side by side, and only every THICK-th row is: nothing that counts fits between two of those. */
void mist_tick(void){
  int cell[LOOKS];
  int place[LOOKS];
  int y = scene->view.y + THICK - 1;
  for (int i = 0; i < LOOKS; i++){
    next = next + 1 < COLUMNS ? next + 1 : 0;
    int column = (scene->view.x >> 2) + next;
    cell[i] = column * 4;
    place[i] = column % COLUMNS;
    whose[place[i]] = column;
    top[place[i]] = 0;
  }
  for (unsigned short* row = world_cells + (y << WORLD_SHIFT); y < scene->view.y + SCREEN_H; y += THICK){
    for (int i = 0; i < LOOKS; i++){
      if (CELL_MAT(row[cell[i]]) != BLACKDAMP || top[place[i]]) continue;
      int up = begins(row + cell[i]);
      if (up >= 0) top[place[i]] = y - up;
    }
    row += THICK * WORLD_W;
  }
}

void mist_draw(void){
  unsigned tone = skin_mix(118, 134, 100, 0);
  int time = play.time;
  for (int k = 0; k < COLUMNS; k++){
    if (!top[k]) continue;
    for (int i = 0; i < 4; i += 2){
      int x = whose[k] * 4 + i;
      /* Two waves that run against each other: where they meet it is thick, elsewhere it has gaps. */
      int much = num_sin(x * 6 + time * 2 & 1023) + num_sin(x * 14 - time * 3 & 1023) >> 7;       /* -64 .. 64 */
      if (much < -20) continue;
      int y = top[k] - 1 + (num_sin(x * 4 + time & 1023) >> 11);
      scene_speck(x << 8, y << 8, 2 + SPARK_ADD, shade_dimmed(tone, 64 - much));
      if (much > 10) scene_speck(x << 8, y + 2 << 8, 2 + SPARK_ADD, shade_dimmed(tone, 90 - much));
      if (much > 36) scene_speck(x << 8, y - 2 << 8, 2 + SPARK_ADD, shade_dimmed(tone, 110 - much));
    }
  }
}
