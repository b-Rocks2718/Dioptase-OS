/*
 * Exercise the same fixed-step table on host and guest. The reference diver can
 * only press the five ordinary controls. To reach the black pearl it must launch,
 * catch and aim, survey both new sites, launch three real balls into the vault,
 * break each orbiting key and hit the pearl.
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

/* A slow return meets the raised face of either flipper. One press of the far
   button indexes exactly one bearing, and the supporting button fires on release. */
static char *catch_test(void){
    for (int side=0; side<2; ++side){
        struct Game g;
        struct Controls k={0};
        new_dive(&g,0);
        k.left=!side;
        k.right=side;
        g.flip[side]=FLIP_STEPS;
        struct Ball *b=&g.ball[0];
        b->x=(side ? RIGHT_PIVOT-12 : LEFT_PIVOT+12)*UNIT;
        b->y=(PIVOT_Y-15)*UNIT;
        b->vy=2*UNIT;
        b->state=ROLLING;
        for (int t=0; t<10 && b->state!=CRADLED; ++t) table_tick(&g,&k);
        if (b->state!=CRADLED || b->side!=side) return "a slow descending ball missed the raised catch rubber";
        k.left=1; k.right=1;
        for (int t=0; t<8; ++t) table_tick(&g,&k);
        if (b->sight!=3 || b->vy) return "holding the far flipper failed to index exactly one sight";
        k.left=side; k.right=!side;
        table_tick(&g,&k);
        if (b->state!=ROLLING || b->vy>=0) return "releasing the supporting bat failed to fire the aimed ball";
    }
    return 0;
}

/* Wrong-way and unprimed passages through the crown must leave both flowers
   closed. The twelve-second transfer clock starts only on a successful bloom. */
static char *garden_test(void){
    struct Game g;
    struct Controls k={0};
    practice_deck(&g,GARDEN);
    struct Ball *b=&g.ball[0];
    b->state=ROLLING;
    b->x=current_x(0,CROWN_Y)*UNIT;
    b->y=CROWN_Y*UNIT+20;
    b->vy=-2*UNIT;
    table_tick(&g,&k);
    if (g.flowers || g.score) return "unprimed garden crown paid without an upstream root crossing";
    b->x=current_x(0,ROOT_Y)*UNIT;
    b->y=ROOT_Y*UNIT-20;
    b->vy=2*UNIT;
    table_tick(&g,&k);
    if (g.flow_time) return "falling through the garden root wrongly primed its current";
    b->y=ROOT_Y*UNIT+20;
    b->vy=-2*UNIT;
    table_tick(&g,&k);
    if (!g.flow_time || g.flow_side) return "left root failed to prime its matching crown";
    b->x=current_x(1,CROWN_Y)*UNIT;
    b->y=CROWN_Y*UNIT+20;
    b->vy=-2*UNIT;
    table_tick(&g,&k);
    if (g.flowers) return "opposite crown cashed the left root's charge";
    return 0;
}

/* Holding at a fork freezes the allocation of balls. One artifact can charter
   Blackwater immediately, or pay for an excursion to the unvisited salvage site. */
static char *route_test(void){
    for (int cargo=0; cargo<3; ++cargo){
        for (int choice=0; choice<2; ++choice){
            struct Game g;
            struct Controls k={0};
            new_dive(&g,0);
            g.cargo=cargo;
            g.number=2;
            g.ball[0].state=LOCKED;
            g.cap_time=1;
            g.score=6400;
            table_tick(&g,&k);
            for (int t=0; t<190; ++t) table_tick(&g,&k);
            if (!g.chart_time || g.score!=6400 || g.ball[0].state!=LOCKED)
                return "a moored diving bell chose a route before the player confirmed";
            k.left=!choice; k.right=choice; k.release=1;
            table_tick(&g,&k);
            int wanted=!cargo ? (choice ? GARDEN : WRECK) : !choice ? VAULT : cargo==SHIP_BELL ? GARDEN : WRECK;
            if (g.chart_time || g.deck!=wanted || g.number!=2 || g.cargo!=cargo)
                return "chart confirmation lost a credit, cargo stamp or selected destination";
            if (cargo==GLASS_LENS && wanted==WRECK && logged_depth(&g)!=4800)
                return "returning to the shallower wreck erased the deepest logged visit";
        }
    }
    return 0;
}

/* A lit spring save takes priority over the ship's bell. The bell protects
   exactly one later unsaved drain and remains stamped on the manifest. */
static char *rescue_test(void){
    struct Game g;
    struct Controls k={0};
    new_dive(&g,0);
    g.bell_save=1; g.cargo=SHIP_BELL; g.saver=10;
    for (int pass=0; pass<3; ++pass){
        g.ball[0].state=ROLLING;
        g.ball[0].x=90*UNIT;
        g.ball[0].y=240*UNIT;
        table_tick(&g,&k);
        if (g.bell_save!=(pass==0) || g.number!=(pass==2 ? 2 : 1) || g.cargo!=SHIP_BELL)
            return "ship's bell and normal save were not spent on distinct drains";
    }
    return 0;
}

/* Both magazine switches require space for an extra ball. Revisiting either
   bank and closing both a second time must never vend a second spare. */
static char *vault_test(void){
    struct Game g;
    practice_deck(&g,VAULT);
    relief_bank(&g,0);
    if (g.vents || jackpot_value(&g)!=45000) return "full vault armed a relief switch or lost its three-ball payout";
    g.ball[1].state=EMPTY;
    g.cargo=GLASS_LENS;
    if (jackpot_value(&g)!=70000) return "glass lens failed to double the two-ball pearl";
    relief_bank(&g,1);
    relief_bank(&g,1);
    if (g.ball[1].state!=EMPTY) return "one bank hit twice vended a relief ball";
    relief_bank(&g,0);
    if (!g.relief_used || g.ball[1].state!=ROLLING || jackpot_value(&g)!=90000)
        return "second bank failed to restore three-ball multiball and its jackpot";
    g.ball[1].state=EMPTY;
    relief_bank(&g,0); relief_bank(&g,1);
    if (g.ball[1].state!=EMPTY) return "spent vault magazine vended a second relief ball";
    return 0;
}

/* Only a fresh downward crossing of the selected lane can skip the first survey. */
static char *skill_test(void){
    struct Game g;
    struct Controls k={0};
    new_dive(&g,0);
    struct Ball *b=&g.ball[0];
    b->state=ROLLING; b->x=90*UNIT; b->y=33*UNIT-15; b->vy=UNIT;
    table_tick(&g,&k);
    if (g.stage!=VENTS || g.score!=4900 || b->skill)
        return "lit skill lane failed to pay once and punch the sounding order";
    if (g.skill_hits!=2) return "scoring the center rollover failed to latch its lamp";
    b->y=33*UNIT-15;
    table_tick(&g,&k);
    if (g.score!=4900) return "a spent skill lane paid again on a repeat crossing";
    b->skill=1; b->x=48*UNIT; b->y=33*UNIT-15; b->vy=UNIT;
    table_tick(&g,&k);
    if (g.skill_hits!=2 || b->skill) return "crossing an unlit rollover incorrectly credited a skill lamp";
    g.chart_time=1; k.release=1;
    table_tick(&g,&k);
    if (g.deck!=WRECK || g.skill_hits) return "a rollover lamp from the shelf followed the ball to the wreck";
    return 0;
}

/* Return a diagnostic that identifies the first failed mechanical contract. */
char *prove_table(void){
    struct Game g;
    struct Controls k={0};
    new_dive(&g,1);
    int visited=0;
    int triple=0;
    int caught=0;
    int flip_left=0;
    int flip_right=0;
    for (int i=0; i<12000 && !g.over; ++i){
        autopilot(&g,&k);
        table_tick(&g,&k);
        visited |= 1<<g.stage;
        int live=0;
        for (int b=0; b<BALLS; ++b){
            if (g.ball[b].state==CRADLED) caught=1;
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
    if (!caught || g.dogs!=ALL_DOGS || g.flowers!=3 || g.cargo!=(SHIP_BELL|GLASS_LENS))
        return "reference diver failed to catch a return and recover both physical cargoes";
    if (visited!=(1<<(SALVAGED+1))-1 || !triple || !g.over || g.stage!=SALVAGED ||
        g.open_seals!=OPEN_SEALS || g.paid<50000 || g.score<g.paid)
        return "reference diver failed to collect the doubled pearl through the four playfields";
    char *result=tilt_test();
    if (result) return result;
    result=drain_test();
    if (result) return result;
    result=return_test();
    if (result) return result;
    result=catch_test();
    if (result) return result;
    result=garden_test();
    if (result) return result;
    result=route_test();
    if (result) return result;
    result=rescue_test();
    if (result) return result;
    result=vault_test();
    if (result) return result;
    return skill_test();
}
