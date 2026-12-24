/* The table of strata; see strata.h. */
#include "plat.h"
#include "sound.h"
#include "strata.h"

struct Stratum strata[STRATA];

void strata_init(void){
  for (int i = 0; i < 9; i++) strata[i].boss_music = MUSIC_BOSS;
  stratum0(&strata[0]);
  stratum1(&strata[1]);
  stratum2(&strata[2]);
  stratum3(&strata[3]);
  stratum4(&strata[4]);
  stratum5(&strata[5]);
  stratum6(&strata[6]);
  stratum7(&strata[7]);
  for (int i = 0; i < 9; i++) if (strata[i].init) strata[i].init();
}
