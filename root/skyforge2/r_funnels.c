/* THE CALDERA: columns of ash turn in the hot air that carries. */
#include "region.h"
#include "spark.h"

/* The columns belong to the land (thing.c). */
void funnels_open(void){ }

/* Dust that goes round in the columns of rising air. */
void funnels_beat(void){
  for (int i = 0; i < g_columns_up; ++i){
    struct Column* c = &g_column[i];
    if ((g_ticks + i) % 5 || us_far(c->x, c->y) > 700) continue;
    int h = spark_random(c->top), yaw = g_ticks * 1300 + h * 700, r = M(4 + h / 9);
    spark_new(c->x + BYDIR(r, fx_cos(yaw)), c->y + BYDIR(r, fx_sin(yaw)), land_surface(c->x, c->y) + M(h), -BYDIR(PER_BEAT(900), fx_sin(yaw)), BYDIR(PER_BEAT(900), fx_cos(yaw)), PER_BEAT(700), 70,
              500 + h * 3, 0xBDE, SPARK_PUFF);
  }
}

/* Dust is sparks. */
void funnels_draw(struct Frame* f){ (void)f; }
