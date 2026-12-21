/* The watch diver reads the playfield and returns the five player controls.
   There is no separate simulation, unlocked cargo or immunity to drains. */
#include "hadal.h"

/* Point the sight drum at a standing target or an unfinished current. */
static int bearing(struct Game *g){
    if (g->stage==VENTS) return (g->vents&1) ? 4 : 0;
    if (g->stage==HATCHES){
        if (!(g->dogs&2)) return 2;
        return (g->dogs&1) ? 3 : 1;
    }
    if (g->stage==CURRENTS) return (g->flowers&1) ? 3 : 1;
    if (g->stage==SOUNDINGS) return (g->bells&1) ? 3 : 1;
    return 2;
}

/* A late pulse volleys the ball. On the salvage decks the diver raises the
   near bat earlier to catch a slower return and aim through the hatch or root. */
void autopilot(struct Game *g, struct Controls *keys){
    keys->pull=0;
    keys->release=0;
    keys->nudge=0;
    if (g->chart_time){
        keys->left=!g->cargo;
        keys->right=g->cargo!=0;
        keys->release=g->chart_time>=130;
        return;
    }
    int buttons[2]={0,0};
    for (int s=0; s<2; ++s) if (g->bot_hold[s]) buttons[s]=--g->bot_hold[s]>0;
    for (int i=0; i<BALLS; ++i){
        struct Ball *b=&g->ball[i];
        if (b->state==READY){
            keys->pull=1;
            keys->release=g->charge>=24+(g->plunges*13)%35;
        }
        if (b->state!=ROLLING) continue;
        int x=b->x/UNIT;
        int y=b->y/UNIT;
        int side=x>=92;
        int reach=side ? RIGHT_PIVOT-x : x-LEFT_PIVOT;
        if (g->flow_time && y<ROOT_Y+5) buttons[g->flow_side]=1;
        if ((g->deck==WRECK || g->deck==GARDEN) && b->vy>0 && y>=165 && reach>=-7 && reach<=28)
            buttons[side]=1;
        if (y>=PIVOT_Y-5+reach/3 && y<PIVOT_Y+18 && reach>=-4 && reach<=34 &&
            b->vy>0 && !g->bot_hold[side] && !g->flip[side]){
            g->bot_hold[side]=5;
            buttons[side]=1;
        }
        if (x>=84 && x<=100 && y>=208 && y<215 && b->vy>0 && !g->stress)
            keys->nudge=x<92 ? -1 : 1;
    }
    for (int i=0; i<BALLS; ++i){
        struct Ball *b=&g->ball[i];
        if (b->state!=CRADLED) continue;
        int goal=bearing(g);
        buttons[b->side]=1;
        if (b->sight!=goal) buttons[1-b->side]=!(g->clock%8);
        else if (!(g->clock%44)) buttons[b->side]=0;
        break;
    }
    keys->left=buttons[0];
    keys->right=buttons[1];
}
