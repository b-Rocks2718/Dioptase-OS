#ifndef BOT_H
#define BOT_H
#include "../../input.h"

/* A player made of rules (bot.c). */
struct Bot {
  int late;                          /* beats from what is seen to what is done */
  int overlooks;                     /* percent of warnings */
  int pace;                          /* percent of the speed that would be possible */
  int spare;
};
extern struct Bot g_bot;
/* careful, middling, careless, blind; a seed for its chance. 0, or -1. */
int bot_skill(char* name, int seed);
void bot_beat(struct Input* in);
void seven_bot(struct Input* in);
#endif
