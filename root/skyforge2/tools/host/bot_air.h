#ifndef BOT_AIR_H
#define BOT_AIR_H
/* Keyboard pilot for the mission scripts. The caller supplies one beat's
 * press mask, passes the result as held, and advances the real game. */
#include "bot.h"
#include "../../mission.h"

/* Begin a first attempt using the chosen reaction and pointing errors. */
void bot_air_open(int skill, unsigned seed);
/* Fly the current mission for one beat, consulting any mission-specific hands. */
int bot_air_beat(int* pressed);
/* Attack a target slot, including ground units. NONE picks an opponent. */
int bot_air_attack(int t, int* pressed);
/* Fly towards an absolute 16.16 position with any extra keys held down. */
int bot_air_to(int x, int y, int z, int held);
/* Current BOT_* tier for mission-specific decisions. */
extern int bot_air_skill;
#endif
