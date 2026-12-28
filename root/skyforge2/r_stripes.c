/* THE CRYO SPIRES: what only happens there: the hot spring on the tower of ice steams. */
#include "region.h"
#include "land_load.h"
#include "spark.h"

#define STEAM_X M(590)
#define STEAM_Y M(7400)
#define STEAM_TOP M(762)
#define POOL_X M(590)
#define POOL_Y M(7180)

/* Nothing to get ready here. */
void stripes_open(void){ }

/* The steam of the vent tower and the bubbles of the pool, only for whoever is near. */
void stripes_beat(void){
  int far = us_far(STEAM_X, STEAM_Y);
  audio_hum(HUM_STEAM, far < 950 ? 240 - far * 240 / 950 : 0);
  if (far > 1400 || g_ticks % 3) return;
  spark_new(STEAM_X + spark_about(M(28)), STEAM_Y + spark_about(M(28)), STEAM_TOP + M(4), BYDIR(g_wind.speed / 60, fx_cos(g_wind.yaw)) + spark_about(3000), BYDIR(g_wind.speed / 60, fx_sin(g_wind.yaw)) + spark_about(3000),
            PER_BEAT(1500) + spark_random(9000), 95 + spark_random(45), 1150, 0xEEF, SPARK_PUFF);
  if (g_ticks % 6 == 0) spark_new(POOL_X + spark_about(M(45)), POOL_Y + spark_about(M(45)), M(410), spark_about(2500), spark_about(2500), PER_BEAT(450), 70, 680, 0xDDE, SPARK_PUFF);
}

/* Both are sparks. */
void stripes_draw(struct Frame* f){ (void)f; }
