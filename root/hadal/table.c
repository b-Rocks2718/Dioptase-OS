/* HADAL's single-threaded, user-mode pinball machine. A 60 Hz tick is
   divided into three sweeps so that a rolling ball cannot skip a thin wire.
   All dimensions here describe the game, independent of device timing. */
#include "hadal.h"

static const struct Rail common_rails[27] = {
#include "rails.inc"
};

/* Sampled centerline of a 32-pixel flipper from rest to full stroke. */
const int flip_dx[FLIP_POSES] = {28,29,30,30,31,32,32,32,31,31,30,29,28};
const int flip_dy[FLIP_POSES] = {15,13,11,8,5,3,0,-3,-6,-9,-12,-14,-16};

#define STEPS 3
#define MAX_SPEED (10 * UNIT)
#define MAX_CHARGE 60

/* Keep both contact projection and bounded machine counters inside their ranges. */
static int clamp(int value, int low, int high){
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

/* With a starting estimate within sqrt(2), two Newton steps are subpixel accurate. */
static int magnitude(int x, int y){
    int a = x < 0 ? -x : x;
    int b = y < 0 ? -y : y;
    int estimate = a > b ? a : b;
    if (!estimate) return 0;
    int square = x*x + y*y;
    estimate = (estimate + square / estimate) / 2;
    return (estimate + square / estimate) / 2;
}

/* Major events keep the telegraph long enough to read through subsequent hits. */
void announce(struct Game *g, int event, int duration){
    g->sound = event;
    if (duration >= 60 || g->notice_time < 30){
        g->notice = event;
        g->notice_time = duration;
    }
}

/* A tilted machine still resolves contact but its score reels are disconnected. */
void award(struct Game *g, int value){
    if (!g->tilt) g->score = clamp(g->score + value, 0, SCORE_LIMIT);
}

/* Only a fresh serve arms the skill switch. A return to the same alley cannot cash it twice. */
void rack(struct Game *g, struct Ball *ball, int new_serve){
    ball->state = READY;
    ball->x = SHOOT_X * UNIT;
    ball->y = SHOOT_Y * UNIT;
    ball->vx = 0;
    ball->vy = 0;
    ball->cooldown = 0;
    ball->skill = new_serve;
    g->charge = 0;
}

/* Start a fresh dive with a deterministic first lit lane and three ball credits. */
void new_dive(struct Game *g, int watch){
    unsigned char *bytes = (unsigned char *)g;
    for (unsigned i = 0; i < sizeof(struct Game); ++i) bytes[i] = 0;
    g->watch = watch;
    g->number = 1;
    g->skill_lane = 1;
    rack(g, &g->ball[0], 1);
}

/* Expand a completed order, with a knock that cuts through the ordinary bells. */
static void advance(struct Game *g, int stage){
    g->stage = stage;
    award(g, 2500);
    announce(g, ORDER_UP, 95);
}

/* Reporting a pop after separation avoids counting the same rubber compression twice. */
static void pop_hit(struct Game *g, int index){
    g->pop_light[index] = 15;
    g->sound_pitch = index;
    if (g->tilt) return;
    award(g, g->stage == PEARL ? 900 : 300);
    announce(g, PING, 24);
    if (g->stage == SOUNDINGS){
        g->bells |= 1<<index;
        if (g->bells & (g->bells-1)) advance(g, VENTS);
    }
}

/* Both sample banks must close before the pool opens. In Blackwater they can vend a relief ball. */
static void vent_hit(struct Game *g, int side){
    g->vent_light[side] = 20;
    if (g->tilt) return;
    award(g, 450);
    announce(g, VENT_HIT, 32);
    if (g->stage==PEARL) relief_bank(g,side);
    if (g->stage == VENTS){
        int mask = 1 << side;
        if (!(g->vents & mask)) award(g, 1200);
        g->vents |= mask;
        if (g->vents == 3) advance(g, MOON_POOL);
    }
}

/* Project the center out of a contact circle and reflect relative to the
   moving surface. dx/dy and the radius are in Q8. Surface velocity and
   restitution share that scale. The caller has culled distant candidates. */
static int bounce(struct Ball *b, int dx, int dy, int radius, int sx, int sy, int restitution){
    if (dx*dx + dy*dy >= radius*radius) return 0;
    int distance = magnitude(dx, dy);
    if (!distance){
        dy = -1;
        distance = 1;
    }
    int nx = dx*UNIT / distance;
    int ny = dy*UNIT / distance;
    int push = radius - distance + 2;
    b->x += nx*push / UNIT;
    b->y += ny*push / UNIT;
    int incoming = ((b->vx - sx)*nx + (b->vy - sy)*ny) / UNIT;
    if (incoming >= 0) return 0;
    int impulse = -incoming * (UNIT + restitution) / UNIT;
    b->vx += impulse*nx / UNIT;
    b->vy += impulse*ny / UNIT;
    return 1;
}

/* Find the nearest point on the wire. A rotating flipper lends ball speed
   in proportion to distance from the fixed pivot, so cradles and tip shots
   work with the same collision law as an ordinary rail. */
static int segment(struct Ball *b, int ax, int ay, int bx, int by, int radius,
                   int tip_vx, int tip_vy, int restitution, int taper){
    int dx = bx - ax;
    int dy = by - ay;
    int x = b->x - ax*UNIT;
    int y = b->y - ay*UNIT;
    int t = clamp((x*dx + y*dy) / (dx*dx + dy*dy), 0, UNIT);
    /* Return guides widen flush with the pivot rubber. An abrupt two-pixel
       lip here can trap a slow ball even with both flippers fully down. */
    return bounce(b, x - dx*t, y - dy*t, radius+t*taper, tip_vx*t / UNIT, tip_vy*t / UNIT, restitution);
}

/* The integer bounding box is expanded one extra pixel for the fractional center. */
static int in_span(int pos, int a, int b, int margin){
    if (a < b) return pos >= a - margin && pos <= b + margin;
    return pos >= b - margin && pos <= a + margin;
}

/* Resolve static metal and rubber. Slings kick diagonally off their live face. */
static void rails_hit(struct Game *g, struct Ball *b, const struct Rail *rails, int count){
    int x = b->x / UNIT;
    int y = b->y / UNIT;
    for (int i = 0; i < count; ++i){
        const struct Rail *r = &rails[i];
        if (!in_span(y, r->ay, r->by, 6) || !in_span(x, r->ax, r->bx, 6)) continue;
        int dog=r->material-DOG_PORT;
        if (dog>=0 && (g->dogs & (1<<dog))) continue;
        int taper=r->material==RETURN_LEFT ? -2 : r->material==RETURN_RIGHT ? 2 : 0;
        int radius=BALL_RADIUS+(taper<0 ? 3 : 1);
        if (!segment(b,r->ax,r->ay,r->bx,r->by,radius*UNIT,0,0,170,taper)) continue;
        if (dog>=0){
            hatch_hit(g,dog);
            continue;
        }
        if (b->cooldown) continue;
        if (r->material == SLING){
            int side = r->ax > POOL_X;
            if (!g->tilt){
                b->vx += side ? -420 : 420;
                b->vy -= 310;
                g->sling_light[side] = 12;
                award(g, 75);
                g->sound = SHOVE;
            }
            b->cooldown = 6;
        } else if (r->material == PORT || r->material == STARBOARD){
            vent_hit(g, r->material == STARBOARD);
            b->cooldown = 8;
        }
    }
}

/* Kicker coils push radially away from the cap, with a small alternating tangential
   component to break otherwise perfectly vertical repeats. */
static void bumpers_hit(struct Game *g, struct Ball *b){
    const struct Pop *caps = layouts[g->deck].pops;
    for (int i = 0; i < POPS; ++i){
        int dx = b->x - caps[i].x*UNIT;
        int dy = b->y - caps[i].y*UNIT;
        int radius = (caps[i].radius + BALL_RADIUS)*UNIT;
        if (dx <= -radius || dx >= radius || dy <= -radius || dy >= radius) continue;
        if (!bounce(b, dx,dy,radius, 0,0,180) || b->cooldown) continue;
        b->cooldown = 5;
        if (!g->tilt){
            b->vx += dx * 870 / radius + (g->kick_side ? 96 : -96);
            b->vy += dy * 870 / radius;
            g->kick_side ^= 1;
        }
        pop_hit(g, i);
    }
}

/* Moving contact uses the tip displacement of this substep, in velocity-per-tick units. */
static void flipper_hit(struct Game *g, struct Ball *b, int side, int previous){
    int pivot = side ? RIGHT_PIVOT : LEFT_PIVOT;
    if (!in_span(b->x / UNIT, pivot, pivot + (side ? -33 : 33), 7)) return;
    int sign = side ? -1 : 1;
    int step = g->flip[side];
    int dx = flip_dx[step] * sign;
    int dy = flip_dy[step];
    int vx = (dx - flip_dx[previous]*sign)*STEPS*UNIT;
    int vy = (dy - flip_dy[previous])*STEPS*UNIT;
    int descending=b->vy>0;
    int slow=b->vx*b->vx+b->vy*b->vy <= (8*UNIT)*(8*UNIT);
    int above=(b->y-PIVOT_Y*UNIT)*flip_dx[step] < (b->x-pivot*UNIT)*sign*dy;
    if (!segment(b,pivot,PIVOT_Y,pivot+dx,PIVOT_Y+dy,(BALL_RADIUS+3)*UNIT,vx,vy,105,0)) return;
    if (g->tilt || step!=FLIP_STEPS || previous!=step || !descending || !above || !slow) return;
    for (int i=0; i<BALLS; ++i){
        if (g->ball[i].state==CRADLED && g->ball[i].side==side) return;
    }
    b->state=CRADLED;
    b->side=side;
    b->sight=SIGHTS/2;
    b->x=(pivot+sign*12)*UNIT;
    b->y=(PIVOT_Y-14)*UNIT;
    b->vx=0;
    b->vy=0;
    announce(g,CAUGHT,35);
}

/* Share normal velocity between equal masses while leaving tangential motion alone. */
static void ball_pair(struct Ball *a, struct Ball *b){
    int dx = a->x - b->x;
    int dy = a->y - b->y;
    int diameter = 2*BALL_RADIUS*UNIT;
    if (dx <= -diameter || dx >= diameter || dy <= -diameter || dy >= diameter) return;
    int d = magnitude(dx, dy);
    if (d >= diameter) return;
    if (!d){ dx = 1; d = 1; }
    int nx = dx*UNIT / d;
    int ny = dy*UNIT / d;
    int move = (diameter-d+2)/2;
    a->x += nx*move / UNIT;
    a->y += ny*move / UNIT;
    b->x -= nx*move / UNIT;
    b->y -= ny*move / UNIT;
    int v = ((a->vx-b->vx)*nx + (a->vy-b->vy)*ny) / UNIT;
    if (v >= 0) return;
    a->vx -= nx*v / UNIT;
    a->vy -= ny*v / UNIT;
    b->vx += nx*v / UNIT;
    b->vy += ny*v / UNIT;
}

/* The lower deck's three key lamps travel one revolution in 192 frames.
   Interpolation avoids jumping a collider a whole lamp width between poses. */
static int wheel_wave(int tick){
    static const int sine[49]={0,33,66,98,128,156,181,203,222,237,247,254,256,
        254,247,237,222,203,181,156,128,98,66,33,0,-33,-66,-98,-128,-156,-181,
        -203,-222,-237,-247,-254,-256,-254,-247,-237,-222,-203,-181,-156,-128,-98,-66,-33,0};
    int pos=tick%192;
    int i=pos/4;
    return sine[i]+(sine[i+1]-sine[i])*(pos%4)/4;
}

/* Place the keys at the current clock phase on entry and on each live vault tick.
   The contact solver and the lamps both use these centers, including at the first frame. */
void turn_vault_wheel(struct Game *g){
    for (int i=0; i<KEYS; ++i){
        int phase=g->clock+i*64+192;
        struct Seal *k=&g->seals[i];
        int dx=wheel_wave(phase+48);
        int dy=wheel_wave(phase);
        k->x=VAULT_X*UNIT+25*dx;
        k->y=VAULT_Y*UNIT+25*dy;
        k->vx=25*(dx-wheel_wave(phase+47));
        k->vy=25*(dy-wheel_wave(phase-1));
        if (k->flash) --k->flash;
    }
}

/* The sight drum is graduated against the current bank. Its endpoints on the
   survey deck can address the outboard vents, beyond the ordinary pop bumpers. */
int sight_x(struct Game *g, int sight){
    if (g->stage==VENTS){
        if (!sight) return 16;
        if (sight==SIGHTS-1) return 169;
    }
    return 26+33*sight;
}

/* Each graduation marks a point on the glass. Intervening metal stays solid. */
int sight_y(struct Game *g){
    if (g->stage==MOON_POOL) return POOL_Y;
    if (g->stage==VENTS) return 112;
    if (g->stage==HATCHES) return 79;
    if (g->stage==CARGO_HOLD) return HOLD_Y;
    if (g->stage==CURRENTS) return ROOT_Y;
    if (g->stage==PEARL) return VAULT_Y;
    return 59;
}

/* Tap the far bat to index the sight; release the supporting bat to shoot.
   The spring compensates for twenty ticks of gravity. Wires, current and
   other balls can interrupt the sight line before the marked distance. */
static void cradle_tick(struct Game *g, struct Ball *b, struct Controls *k){
    int hold=b->side ? k->right : k->left;
    int index=b->side ? k->left : k->right;
    if (hold && !g->tilt){
        if (index && !g->pressed[1-b->side]) b->sight=(b->sight+1)%SIGHTS;
        return;
    }
    b->state=ROLLING;
    if (g->tilt) return;
    b->vx=(sight_x(g,b->sight)*UNIT-b->x)/SIGHT_FLIGHT;
    b->vy=(sight_y(g)*UNIT-b->y)/SIGHT_FLIGHT-GRAVITY*(SIGHT_FLIGHT-1)/2;
    g->sound=LAUNCH;
}

/* Hit separate orbiting contacts to retract the dome, then shoot the exposed pearl.
   The core and each lit contact are solid. Broken contacts become pass-through. */
static void vault_hit(struct Game *g, struct Ball *b){
    int dx=b->x-VAULT_X*UNIT;
    int dy=b->y-VAULT_Y*UNIT;
    if (dx < -36*UNIT || dx > 36*UNIT || dy < -36*UNIT || dy > 36*UNIT) return;
    for (int i=0; i<KEYS; ++i){
        if (g->open_seals & (1<<i)) continue;
        struct Seal *k=&g->seals[i];
        int sx=b->x-k->x;
        int sy=b->y-k->y;
        if (sx < -9*UNIT || sx > 9*UNIT || sy < -9*UNIT || sy > 9*UNIT) continue;
        if (bounce(b,sx,sy,8*UNIT,k->vx,k->vy,200) && !g->tilt){
            g->open_seals |= 1<<i;
            k->flash=24;
            award(g,1800);
            announce(g,g->open_seals==OPEN_SEALS ? IRIS_OPEN : KEY_STRIKE,80);
        }
    }
    if (g->open_seals!=OPEN_SEALS || g->tilt){
        bounce(b,dx,dy,14*UNIT,0,0,208);
    } else if (dx*dx+dy*dy < (9*UNIT)*(9*UNIT)){
        g->paid=jackpot_value(g);
        award(g,g->paid);
        b->state=LOCKED;
        b->x=VAULT_X*UNIT;
        b->y=VAULT_Y*UNIT;
        g->stage=SALVAGED;
        g->finish=105;
        announce(g,JACKPOT,105);
    }
}

/* Detect crossings in physical coordinates, including the one-shot lane switch and scoop. */
static void switches(struct Game *g, struct Ball *b, int old_y){
    int x = b->x / UNIT;
    int y = b->y / UNIT;
    if (b->skill && old_y < 33*UNIT && b->y >= 33*UNIT && x < 166){
        int lane = x < 69 ? 0 : x < 112 ? 1 : 2;
        b->skill = 0;
        if (lane == g->skill_lane && !g->tilt){
            g->skill_hits |= 1<<lane;
            if (g->stage==SOUNDINGS) advance(g,VENTS);
            award(g, 2400);
            announce(g, SKILL, 75);
        }
    }
    if (g->stage == MOON_POOL && !g->tilt){
        int dx = x - POOL_X;
        int dy = y - POOL_Y;
        if (dx*dx + dy*dy <= POOL_RADIUS*POOL_RADIUS){
            award(g, 5000);
            secure_ball(g,b,POOL_X,POOL_Y,LOCK_BALL);
            return;
        }
    }
    if (g->deck==WRECK || g->deck==GARDEN) site_switches(g,b,old_y);
    if (y > SHOOT_Y && x > 178 && b->vy > 0){
        /* Only one ball fits against the spring. Its rollover switch auto-fires
           a second arrival, preserving both the waiting ball and its charge. */
        for (int i=0; i<BALLS; ++i){
            if (g->ball[i].state==READY){
                b->vx=0;
                b->vy=-8*UNIT;
                return;
            }
        }
        rack(g,b,0);
    }
    else if (y > GLASS_H + BALL_RADIUS) b->state = EMPTY;
}

/* Scale the whole velocity vector at the speed limit, preserving its heading. */
static void limit_speed(struct Ball *b){
    if (b->vx*b->vx + b->vy*b->vy <= MAX_SPEED*MAX_SPEED) return;
    int d = magnitude(b->vx,b->vy);
    b->vx = b->vx * MAX_SPEED / d;
    b->vy = b->vy * MAX_SPEED / d;
}

/* Change flipper pose and roll each free ball by at most one ball radius plus a fraction. */
static void substep(struct Game *g, struct Controls *k){
    int prev_left = g->flip[0];
    int prev_right = g->flip[1];
    g->flip[0] = clamp(prev_left + (k->left && !g->tilt ? 1 : -1), 0, FLIP_STEPS);
    g->flip[1] = clamp(prev_right + (k->right && !g->tilt ? 1 : -1), 0, FLIP_STEPS);
    for (int i = 0; i < BALLS; ++i){
        struct Ball *b = &g->ball[i];
        if (b->state != ROLLING) continue;
        int old_y = b->y;
        b->x += b->vx / STEPS;
        b->y += b->vy / STEPS;
        rails_hit(g,b,common_rails,sizeof(common_rails)/sizeof(common_rails[0]));
        const struct Layout *layout=&layouts[g->deck];
        rails_hit(g,b,layout->rails,layout->rail_count);
        bumpers_hit(g,b);
        if (g->stage==PEARL){
            vault_hit(g,b);
            if (g->finish) return;
        }
        if (b->y > (PIVOT_Y-24)*UNIT && b->y < (PIVOT_Y+23)*UNIT){
            flipper_hit(g,b,0,prev_left);
            if (b->state==ROLLING) flipper_hit(g,b,1,prev_right);
            if (b->state==CRADLED) continue;
        }
        limit_speed(b);
        switches(g,b,old_y);
    }
    for (int i = 0; i < BALLS; ++i){
        if (g->ball[i].state != ROLLING) continue;
        for (int j=0; j<BALLS; ++j){
            struct Ball *other=&g->ball[j];
            if (other->state==ROLLING && j>i) ball_pair(&g->ball[i],other);
            if (other->state!=CRADLED) continue;
            int dx=g->ball[i].x-other->x;
            int dy=g->ball[i].y-other->y;
            int diameter=2*BALL_RADIUS*UNIT;
            if (dx>-diameter && dx<diameter && dy>-diameter && dy<diameter)
                bounce(&g->ball[i],dx,dy,diameter,0,0,180);
        }
    }
}

/* The first two firm shoves are legal. A third before the pendulum settles drops the coils. */
static void nudge(struct Game *g, int direction){
    if (g->tilt) return;
    int active = 0;
    for (int i = 0; i < BALLS; ++i){
        struct Ball *b = &g->ball[i];
        if (b->state != ROLLING) continue;
        active = 1;
        b->vx += direction * 320;
        b->vy -= 320;
    }
    if (!active) return;
    g->stress += 120;
    if (g->stress > 275){
        g->tilt = 1;
        g->saver = 0;
        announce(g, TILTED, 120);
    } else announce(g, TILT_WARN, 62);
}

/* A saver replaces the last drained ball only. It never consumes a second credit. */
static void drain(struct Game *g){
    if (g->saver > 0 && !g->tilt){
        g->saver = 0;
        announce(g, BALL_SAVED, 85);
    } else if (g->bell_save && !g->tilt){
        g->bell_save=0;
        announce(g,BELL_RESCUE,100);
    } else {
        if (g->number == 3){
            g->finish = 65;
            announce(g, BALL_LOST, 65);
            return;
        }
        ++g->number;
        g->served = 0;
        announce(g, BALL_LOST, 90);
    }
    g->tilt = 0;
    g->stress = 0;
    g->flow_time = 0;
    rack(g,&g->ball[0],1);
}

/* Advance one vblank of machine time. No device reads or random host state enter the physics. */
void table_tick(struct Game *g, struct Controls *keys){
    g->sound = QUIET;
    if (g->over) return;
    g->clock = (g->clock + 1) % 360000;
    if (g->finish){
        if (!--g->finish) g->over = 1;
        return;
    }
    if (g->cap_time || g->chart_time){ travel_tick(g,keys); return; }
    if (g->saver) --g->saver;
    if (g->hurry) --g->hurry;
    if (g->flow_time) --g->flow_time;
    if (g->link_time) --g->link_time;
    if (g->stress) --g->stress;
    if (g->notice_time) --g->notice_time;
    for (int i = 0; i < POPS; ++i) if (g->pop_light[i]) --g->pop_light[i];
    for (int i = 0; i < 2; ++i){
        if (g->vent_light[i]) --g->vent_light[i];
        if (g->sling_light[i]) --g->sling_light[i];
    }
    if (g->stage==PEARL) turn_vault_wheel(g);
    if (keys->nudge) nudge(g, keys->nudge);
    for (int i = 0; i < BALLS; ++i){
        struct Ball *b = &g->ball[i];
        if (b->cooldown) --b->cooldown;
        if (b->state == READY){
            if (keys->left && !keys->right && !g->flip[0]) g->skill_lane=(g->skill_lane+2)%3;
            if (keys->right && !keys->left && !g->flip[1]) g->skill_lane=(g->skill_lane+1)%3;
            if (keys->pull && g->charge < MAX_CHARGE) ++g->charge;
            b->y = (SHOOT_Y + g->charge / 12)*UNIT;
            if (keys->release){
                b->state = ROLLING;
                b->vx = 0;
                b->vy = -(1650 + g->charge * 14);
                ++g->plunges;
                g->charge = 0;
                if (!g->served) g->saver = SAVE_TICKS;
                g->served = 1;
                announce(g, LAUNCH, 30);
            }
        } else if (b->state==CRADLED){
            cradle_tick(g,b,keys);
        } else if (b->state == ROLLING){
            b->vy += GRAVITY;
            if (g->stage==CURRENTS) pump_current(g,b,keys);
            b->vx -= b->vx / 600;
        }
    }
    g->pressed[0]=keys->left!=0;
    g->pressed[1]=keys->right!=0;
    for (int s = 0; s < STEPS; ++s){
        substep(g,keys);
        if (g->finish || g->cap_time) return;
    }
    for (int i = 0; i < BALLS; ++i) if (g->ball[i].state != EMPTY) return;
    drain(g);
}
