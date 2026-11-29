/*
 * Exercise the same fixed-step table on host and guest. The reference diver can
 * only press the five ordinary controls. To reach the black pearl it must launch,
 * flip, hit both vents, enter the scoop and release three distinct physical balls, break each orbiting seal, and hit the vault core.
 * Isolated drain and tilt fixtures cover the accountancy a winning dive can miss.
 */
#include "../cabinet.h"

/* A thermal trip must inhibit both flippers and cancel a still-lit ball saver. */
static char *tilt_test(void){
    struct Game g;
    struct Controls k={0};
    new_dive(&g,0);
    k.release=1;
    table_tick(&g,&k);
    k.release=0;
    k.nudge=1;
    for (int i=0; i<3; ++i) table_tick(&g,&k);
    if (!g.tilt || g.saver) return "three quick nudges failed to trip the tilt relay and ball saver";
    k.nudge=0; k.left=1; k.right=1;
    table_tick(&g,&k);
    if (g.flip[0] || g.flip[1]) return "tilted flipper coil remained powered";
    return 0;
}

/* A ball crossing the drain opto consumes its save once, then exactly one numbered credit. */
static char *drain_test(void){
    struct Game g;
    struct Controls k={0};
    new_dive(&g,0);
    for (int pass=0; pass<4; ++pass){
        k.release=1;
        table_tick(&g,&k);
        k.release=0;
        if (pass) g.saver=0;
        g.ball[0].x=92*UNIT;
        g.ball[0].y=240*UNIT;
        g.ball[0].vy=2*UNIT;
        table_tick(&g,&k);
        if (!pass && (g.number!=1 || g.saver || g.ball[0].state!=READY))
            return "the first saved drain failed to return the same ball credit";
        if (pass==1 && g.number!=2) return "a spent save prevented the second ball from being served";
        if (pass==2 && g.number!=3) return "third ball credit missing after the second unsaved drain";
    }
    for (int i=0; i<70; ++i) table_tick(&g,&k);
    if (!g.over) return "the third unsaved drain failed to close the dive";
    return 0;
}

/* Without the tapered return guides a still ball wedges against the two-pixel
   step at either pivot. With both bats down, gravity must carry it to the drain. */
static char *return_test(void){
    for (int side=0; side<2; ++side){
        struct Game g;
        struct Controls k={0};
        new_dive(&g,0);
        g.ball[0].state=ROLLING;
        g.ball[0].x=(side ? 134 : 50)*UNIT;
        g.ball[0].y=196*UNIT;
        for (int t=0; t<120; ++t) table_tick(&g,&k);
        if (g.number!=2 || g.ball[0].state!=READY)
            return "a slow ball remained wedged against an unpowered flipper pivot";
    }
    struct Game g;
    struct Controls k={0};
    new_dive(&g,0);
    g.ball[0].state=ROLLING;
    g.ball[0].y=211*UNIT;
    g.ball[0].vy=UNIT;
    table_tick(&g,&k);
    if (g.ball[0].state!=READY) return "a ball returning down the launch alley missed the spring";
    k.release=1;
    table_tick(&g,&k);
    if (g.ball[0].skill) return "returning to the same alley rearmed a spent skill shot";
    return 0;
}

/* Return a diagnostic that identifies the first failed mechanical contract. */
char *prove_table(void){
    struct Game g;
    struct Controls k={0};
    new_dive(&g,1);
    int visited=0;
    int triple=0;
    int flip_left=0;
    int flip_right=0;
    for (int i=0; i<4200 && !g.over; ++i){
        autopilot(&g,&k);
        table_tick(&g,&k);
        visited |= 1<<g.stage;
        int live=0;
        for (int b=0; b<BALLS; ++b){
            if (g.ball[b].state!=ROLLING) continue;
            ++live;
            if (g.ball[b].x<0 || g.ball[b].x>=200*UNIT || g.ball[b].y<0)
                return "a rolling ball escaped the outer steel band";
        }
        if (live==BALLS) triple=1;
        if (g.flip[0]==FLIP_STEPS) flip_left=1;
        if (g.flip[1]==FLIP_STEPS) flip_right=1;
    }
    if (!flip_left || !flip_right) return "reference diver failed to stroke both flippers";
    if (visited!=31 || !triple || !g.over || g.stage!=SALVAGED || g.open_seals!=OPEN_SEALS || g.score<25000)
        return "reference diver failed to collect the pearl through the live switches";
    char *result=tilt_test();
    if (result) return result;
    result=drain_test();
    if (result) return result;
    return return_test();
}
