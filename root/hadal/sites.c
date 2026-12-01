/* User-mode expedition rules. A site can only stamp cargo on a physical switch.
   While the ball is in the bell, the diver may choose a new plate without
   spending a numbered ball. A practice charter ends at its first recovery. */
#include "hadal.h"

const struct Layout layouts[DECKS]={
    {6, {
#include "shelf_rails.inc"
    }, {
#include "pops.inc"
    }},
    {12, {
#include "wreck_rails.inc"
    }, {
#include "wreck_pops.inc"
    }},
    {6, {
#include "garden_rails.inc"
    }, {
#include "garden_pops.inc"
    }},
    {6, {
#include "shelf_rails.inc"
    }, {
#include "deep_pops.inc"
    }},
};

/* The gauge reads the local seabed, including a shallower return across the fork. */
int dive_depth(struct Game *g){
    if (g->deck==WRECK) return 3200;
    if (g->deck==GARDEN) return 4800;
    if (g->deck==VAULT) return 6800;
    if (g->stage==SOUNDINGS) return g->bells ? 650 : 200;
    if (g->stage==VENTS) return g->vents ? 1350 : 1000;
    return 1800;
}

/* A log entry keeps the expedition's deepest visit even after a return up the slope. */
int logged_depth(struct Game *g){
    int depth=dive_depth(g);
    if ((g->cargo & GLASS_LENS) && depth<4800) return 4800;
    return depth;
}

/* On the first chart both prospecting sites are open. After one haul the left
   berth goes straight to the vault and the right berth risks the remaining site. */
int route_deck(struct Game *g, int choice){
    if (!g->cargo) return choice ? GARDEN : WRECK;
    if (!choice) return VAULT;
    return g->cargo & SHIP_BELL ? GARDEN : WRECK;
}

/* A pearl pays for every ball kept in play. The optical lens doubles that total. */
int jackpot_value(struct Game *g){
    int value=25000;
    int live=0;
    for (int i=0; i<BALLS; ++i) if (g->ball[i].state!=EMPTY) ++live;
    if (live>1) value+=(live-1)*10000;
    if (g->cargo & GLASS_LENS) value*=2;
    return value;
}

/* The price reel drops one hundred points every third of a second as the hold floods. */
int cargo_value(struct Game *g){ return 2000+100*(g->hurry/20); }

/* The signal lantern sweeps only standing targets, from port to starboard. */
int sweep_dog(struct Game *g){
    int dog=(g->clock/36)%DOGS;
    for (int i=0; i<DOGS; ++i){
        if (!(g->dogs & (1<<dog))) return dog;
        dog=(dog+1)%DOGS;
    }
    return -1;
}

/* The feeder and crown are centered on the same diverging flow used by the physics. */
int current_x(int side, int y){
    int left=LEFT_CROWN_X+(y-CROWN_Y)*(LEFT_ROOT_X-LEFT_CROWN_X)/(ROOT_Y-CROWN_Y);
    return side ? FIELD_MIRROR_X-left : left;
}

/* A broken dog stays down through drains. The last one starts the flooded-hold hurry-up. */
void hatch_hit(struct Game *g, int dog){
    if (g->tilt || (g->dogs & (1<<dog))) return;
    int lit=sweep_dog(g)==dog;
    g->dogs |= 1<<dog;
    award(g,lit ? 2500 : 700);
    if (g->dogs==ALL_DOGS){
        g->stage=CARGO_HOLD;
        g->hurry=HURRY_TICKS;
        announce(g,HATCH_OPEN,100);
    } else announce(g,lit ? SWEEP_HIT : DOG_DOWN,70);
}

/* Freeze the secured ball at its physical pickup while the winch takes the load. */
void secure_ball(struct Game *g, struct Ball *b, int x, int y, int event){
    b->state=LOCKED;
    b->x=x*UNIT;
    b->y=y*UNIT;
    b->vx=0;
    b->vy=0;
    g->cap_time=WINCH_TICKS;
    announce(g,event,WINCH_TICKS);
}

/* Harvest an upstroke through the crown only after this ball entered its root.
   A quick transfer between the two chimneys adds a cross-pollination bonus. */
static void collect_bloom(struct Game *g, struct Ball *b, int side){
    g->flowers |= 1<<side;
    g->flow_time=0;
    award(g,1800);
    if (g->flowers!=3){
        g->link_time=12*60;
        announce(g,BLOOM,80);
        return;
    }
    g->cargo |= GLASS_LENS;
    g->paid=g->link_time ? 8000 : 4000;
    award(g,g->paid);
    secure_ball(g,b,current_x(side,CROWN_Y),CROWN_Y,LENS_ABOARD);
}

/* The wreck pickup sits behind the hatch bank. At the garden, direction and
   entry order matter: a falling ball crossing a chimney scores neither switch. */
void site_switches(struct Game *g, struct Ball *b, int old_y){
    if (g->tilt) return;
    int x=b->x/UNIT;
    int y=b->y/UNIT;
    if (g->stage==CARGO_HOLD){
        int dx=x-HOLD_X;
        int dy=y-HOLD_Y;
        if (dx*dx+dy*dy<=13*13){
            g->cargo |= SHIP_BELL;
            g->bell_save=1;
            g->paid=cargo_value(g);
            award(g,g->paid);
            secure_ball(g,b,HOLD_X,HOLD_Y,BELL_ABOARD);
        }
        return;
    }
    if (g->stage!=CURRENTS) return;
    if (old_y>=ROOT_Y*UNIT && b->y<ROOT_Y*UNIT){
        int side=x>=92;
        int dx=x-current_x(side,ROOT_Y);
        if (!(g->flowers & (1<<side)) && dx>=-ROOT_WIDTH && dx<=ROOT_WIDTH){
            g->flow_side=side;
            g->flow_time=120;
            announce(g,FLOW_LIT,36);
        }
    }
    if (g->flow_time && old_y>=CROWN_Y*UNIT && b->y<CROWN_Y*UNIT){
        int dx=x-current_x(g->flow_side,CROWN_Y);
        if (dx>=-CROWN_WIDTH && dx<=CROWN_WIDTH) collect_bloom(g,b,g->flow_side);
    }
}

/* After crossing a root, its flipper works the bellows. The lift steers gently
   toward the moving centerline and can only act inside that column of water. */
void pump_current(struct Game *g, struct Ball *b, struct Controls *k){
    int y=b->y/UNIT;
    if (!g->flow_time || g->tilt || y<CROWN_Y-3 || y>ROOT_Y+6) return;
    if (!(g->flow_side ? k->right : k->left)) return;
    int dx=current_x(g->flow_side,y)*UNIT-b->x;
    if (dx < -28*UNIT || dx > 28*UNIT) return;
    b->vx+=dx/28-b->vx/5;
    b->vy-=64;
}

/* A new launch socket is fully initialized before the collision pass can see it. */
static void vault_ball(struct Ball *b, int socket){
    b->state=ROLLING;
    b->x=(VAULT_X+(socket-1)*35)*UNIT;
    b->y=(32+socket*4)*UNIT;
    b->vx=(socket-1)*120;
    b->vy=800+socket*110;
    b->skill=0;
    b->cooldown=5;
}

/* When multiball runs short, lighting both side banks spends one spare from the magazine. */
void relief_bank(struct Game *g, int side){
    if (g->relief_used) return;
    for (int i=0; i<BALLS; ++i){
        if (g->ball[i].state!=EMPTY) continue;
        g->vents |= 1<<side;
        if (g->vents==3){
            g->relief_used=1;
            vault_ball(&g->ball[i],i);
            announce(g,ADD_BALL,90);
        }
        return;
    }
}

/* Install fresh furniture with a clean shooter. The numbered credit,
   earned cargo and score travel with the bell. Only vault play
   releases three sockets; practice uses the same installation as an expedition. */
static void enter_deck(struct Game *g, int deck){
    g->deck=deck;
    g->chart_time=0;
    g->cap_time=0;
    g->charge=0;
    g->vents=0;
    g->skill_hits=0;
    g->saver=0;
    g->served=0;
    g->flow_time=0;
    g->link_time=0;
    for (int i=0; i<2; ++i){
        g->sling_light[i]=0;
        g->vent_light[i]=0;
        g->flip[i]=0;
        g->bot_hold[i]=0;
    }
    for (int i=0; i<POPS; ++i) g->pop_light[i]=0;
    for (int i=0; i<BALLS; ++i) g->ball[i].state=EMPTY;
    if (deck==VAULT){
        g->stage=PEARL;
        turn_vault_wheel(g);
        for (int i=0; i<BALLS; ++i) vault_ball(&g->ball[i],i);
        g->served=1;
        g->saver=SAVE_TICKS;
        announce(g,MULTIBALL,120);
    } else {
        g->stage=deck==SHELF ? SOUNDINGS : deck==WRECK ? HATCHES : CURRENTS;
        rack(g,&g->ball[0],1);
        g->notice=QUIET;
        g->notice_time=0;
    }
}

/* A practice ticket buys one complete site and has no access to the ranked log. */
void practice_deck(struct Game *g, int deck){
    new_dive(g,0);
    g->practice=1;
    enter_deck(g,deck);
}

/* The bell holds indefinitely for a human choice. The full-haul charter has
   only one destination left, and a single-site practice ends at the dock. */
void travel_tick(struct Game *g, struct Controls *k){
    if (g->cap_time){
        if (--g->cap_time) return;
        if (g->practice){ g->over=1; return; }
        if (g->cargo==(SHIP_BELL|GLASS_LENS)){ enter_deck(g,VAULT); return; }
        g->choice=0;
        g->chart_time=1;
        return;
    }
    if (g->chart_time<180) ++g->chart_time;
    if (k->left && !k->right) g->choice=0;
    if (k->right && !k->left) g->choice=1;
    if (k->release) enter_deck(g,route_deck(g,g->choice));
}
