/* Run the shipping mechanical proof under the host compiler as a fast tuning check. */
#include <stdio.h>
#include "../cabinet.h"

/* Preserve the name of the failed contract on stderr for automated runs. */
int main(void){
    char *failure=prove_table();
    if (failure){ fprintf(stderr,"HADAL: %s\n",failure); return 1; }
    for (int deck=0; deck<DECKS; ++deck){
        struct Game g;
        struct Controls k={0};
        practice_deck(&g,deck);
        for (int t=0; t<12000 && !g.over; ++t){ autopilot(&g,&k); table_tick(&g,&k); }
        if (!g.over || g.deck!=deck || g.chart_time || !g.practice ||
            (g.ball[0].state!=LOCKED && g.stage!=SALVAGED)){
            fprintf(stderr,"HADAL: practice deck %d failed to end at its own recovery\n",deck);
            return 1;
        }
    }
    puts("HADAL mechanical proof passed");
    return 0;
}
