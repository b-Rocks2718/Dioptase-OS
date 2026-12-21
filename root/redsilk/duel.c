/* RED SILK combat. The host proofs and Dioptase program run the same fixed-step
   rules, including freeze frames, hit detection, guard timing and AI. */
#include "duel.h"
#ifdef HOST
#include <string.h>
#else
#include "../crt/string.h"
#endif

/* Distances here are bounded by the width of the arena. */
int distance(int x, int y) {
    return x < y ? y-x : x-y;
}

/* Keep movement, gauges and animation keys within their playable ranges. */
int between(int x, int lo, int hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

/* Restart without retaining any buffered inputs, flashes or flying blades. */
void start_duel(struct Duel *d, int stage, int hard, int versus) {
    static const int health[STAGES] = { 166, 222, 206, 243, 304 };
    memset(d, 0, sizeof(struct Duel));
    d->stage = stage;
    d->hard = hard;
    d->versus = versus;
    d->rng = 3629 + stage;
    d->wait = 35;
    for (int i=0; i<2; i++) {
        struct Actor *a = &d->a[i];
        a->skin = i ? stage+1 : 0;
        a->face = i ? -1 : 1;
        a->x = -a->face * 86;
        a->hp = versus ? 100 : i ? health[stage]+hard*38 : 100;
        a->max_hp = a->hp;
    }
}

/* Changing action never discards the physical state of a jump or knockback. */
static void act(struct Actor *a, int action, int time) {
    a->action = action;
    a->duration = time;
    a->age = 0;
    a->walk = 0;
}

/* The same charged strike can be driven by either human in a local match. */
static void swing(struct Actor *a, int move, int wind, int recovery) {
    act(a, SWING, recovery);
    a->wind = wind;
    a->age = -wind;
    a->move = move;
    a->struck = 0;
}

/* A held attack must not overwrite a tapped defense during hit stop. */
static void queue_command(struct Actor *a, int keys) {
    int pressed=keys & (GUARD|JUMP|STEP|ART|CUT);
    if (pressed && ((pressed & ~CUT) || !a->buffer || a->queued==CUT)) {
        a->queued=pressed;
        a->buffer=7;
    }
}

/* A second press queues during recovery. A fresh defense can cancel a
   normal cut's recovery, even on a miss. A dash still has its own cooldown. */
static void controls(struct Duel *d, struct Actor *a, int keys) {
    int dir = ((keys & RIGHT)!=0) - ((keys & LEFT)!=0);
    queue_command(a,keys);
    int cancel = a->action==SWING && a->age>=3;
    int free = a->action==READY;
    if (a->buffer && (free || cancel)) {
        int key = a->queued;
        if ((key & ART) && a->silk==FULL) {
            act(a,BURST,28);
            a->silk=0;
            a->arts++;
            a->dodge=28;
            a->struck=0;
            d->sound |= 1<<THUNDER;
        } else if ((key & STEP) && !a->cool) {
            act(a,DASH,16);
            a->dx=(dir ? dir : a->face)*8;
            a->cool=33;
            a->dodge=14;
            d->sound |= 1<<WIND;
        } else if ((key & GUARD) && !a->lock) {
            act(a,DEFLECT,25);
            a->lock=23;
            d->sound |= 1<<DRAW;
        } else if ((key & JUMP) && !a->y) {
            act(a,READY,0);
            a->vy=11;
            a->jumps++;
            d->sound |= 1<<WIND;
        } else if ((key & CUT) && free) {
            a->combo = a->chain ? (a->combo+1)%3 : 0;
            a->chain=36;
            swing(a,a->combo,a->combo==2 ? 8 : 5,a->combo==2 ? 15 : 10);
        } else return;
        a->buffer=0;
    }
    if (a->action==READY) {
        a->walk=dir;
        a->x+=dir*(a->y ? 4 : 3);
    }
}

/* Story gives a third of a second to react. Master tightens the same cues. */
int signal_time(struct Duel *d) {
    return d->hard ? 14 : 20;
}

/* Include flight time before the cast so the player gets a full warning
   even when backed against a wall. Use the same bounds as the contact test.
   At long range the prompt waits until the projectile draws near. */
int incoming(struct Duel *d) {
    struct Actor *a=&d->a[1];
    struct Actor *b=&d->a[0];
    int distance_left;
    int lead=0;
    int speed=4+d->hard;
    if (d->blade.live && d->blade.owner) {
        if ((b->x-d->blade.x)*d->blade.dx<0) return 0;
        distance_left=distance(b->x,d->blade.x)-18;
    } else if (a->action==SWING && a->move==CAST && a->age<0) {
        lead=-a->age;
        distance_left=distance(a->x,b->x)-21-18-speed;
    } else return 0;
    if (distance_left>0) lead+=(distance_left+speed-1)/speed;
    return lead<=signal_time(d);
}

/* Lunge distances track the body travel plus the reach of each drawn weapon. */
static int reach(struct Duel *d, int who) {
    static const int blade[STAGES]={93,88,74,88,90};
    if (!who || d->versus) return CUT_REACH;
    return blade[d->stage];
}

/* Each school has its own phrase. Later masks change tempo mid-duel and
   sometimes link attacks. A clean parry always cancels the remaining phrase. */
static void enemy(struct Duel *d) {
    static const int forms[STAGES][8] = {
        {SLASH, RISE, SLASH, LOW, CRUSH, SLASH, RISE, LOW},
        {CRUSH, LOW, CRUSH, SLASH, LOW, CRUSH, LOW, RISE},
        {CAST, SLASH, RISE, LOW, CAST, RISE, SLASH, LOW},
        {CAST, LOW, CRUSH, CAST, CAST, SLASH, LOW, CRUSH},
        {SLASH, LOW, CAST, RISE, CRUSH, CAST, LOW, SLASH}
    };
    static const int winds[STAGES]={53,56,42,45,39};
    static const int waits[STAGES]={39,36,26,28,22};
    struct Actor *a=&d->a[1];
    int gap=distance(a->x,d->a[0].x);
    if (a->action!=READY || d->lesson) return;
    a->walk=0;
    if (!d->enrage && a->hp*2<=a->max_hp) {
        d->enrage=1;
        d->warning=65;
        d->sound |= 1<<GONG;
    }
    if (d->wait>0) {
        d->wait--;
        if (gap>110) a->walk=a->face;
        if (gap<52 && d->wait>7) a->walk=-a->face;
        a->x+=a->walk*2;
        return;
    }
    /* The monk waits out the return path instead of stacking a conflicting
       melee instruction on top of the second approach. */
    if (d->blade.live && d->blade.owner) return;
    int i=d->pattern%8;
    int move=forms[d->stage][i];
    if (move==CAST && d->blade.live) move=RISE;
    int need=reach(d,1)+(move==LOW ? 55 : 28);
    int quake=move==LOW && (d->stage==STAG || d->stage==EMPRESS);
    if (move!=CAST && !quake && gap>need) {
        a->walk=a->face;
        a->x+=a->face*(3+d->enrage+d->hard);
        return;
    }
    int wind=winds[d->stage]+(move==CRUSH ? 9 : move==LOW ? 5 : 0)-d->enrage*4-d->hard*5;
    if (d->follow) wind=signal_time(d)+5;
    d->rng=d->rng*1664525u+1013904223u;
    d->pattern++;
    d->follow=!d->follow && (d->stage>=2 || d->hard) && ((i%3)==1 || (d->enrage && i%2==0));
    d->wait=d->follow ? 0 : waits[d->stage]+(int)(d->rng>>29)-d->enrage*5-d->hard*5;
    /* Cross to the other side before the warning, never during it.
       An actor against the bank instead sees the regular frontal move. */
    if ((d->stage==FOX || (d->stage==EMPRESS && d->enrage)) &&
        move!=CAST && !quake && !d->blade.live) {
        int across=d->a[0].x+a->face*72;
        if (distance(across,0)<EDGE) {
            d->departure=a->x;
            a->x=across;
            a->face=-a->face;
            d->blink=18;
            d->sound |= 1<<WIND;
            if (wind<signal_time(d)+15) wind=signal_time(d)+15;
        }
    }
    swing(a,move,wind,d->follow ? 8 : move==CRUSH ? 26 : 19);
    d->sound |= 1<<DRAW;
}

/* Advance vertical motion and action clocks before accepting this tick's inputs. */
static void advance(struct Actor *a, struct Actor *b) {
    if (a->buffer) a->buffer--;
    if (a->chain) a->chain--;
    if (a->cool) a->cool--;
    if (a->lock) a->lock--;
    if (a->dodge) a->dodge--;
    if (a->hurt) a->hurt--;
    if (a->vy || a->y) {
        a->y+=a->vy;
        a->vy--;
        if (a->y<=0) { a->y=0; a->vy=0; }
    }
    if (++a->age>=a->duration && a->action!=READY) {
        act(a,READY,0);
        a->dx=0;
    }
    if (a->action==READY || a->action==DEFLECT || (a->action==SWING && a->age < -10)) {
        a->face=a->x<b->x ? 1 : -1;
    }
}

/* Move each weapon independently of the order in which hits are resolved. */
static void motion(struct Duel *d, int i) {
    struct Actor *a=&d->a[i];
    struct Actor *b=&d->a[1-i];
    int age=a->age;
    int gap=distance(a->x,b->x);
    if (a->action==DASH && age<12) a->x+=a->dx;
    if (a->action==HURT || a->action==BROKEN) {
        a->x+=a->dx;
        if (a->dx) a->dx+=a->dx>0 ? -1 : 1;
    }
    if (a->action==BURST && age>=4 && age<12) {
        a->x+=a->face*23;
    }
    if (a->action!=SWING) return;
    if (age==-signal_time(d) && a->move!=CAST) d->sound |= 1<<BELL;
    if (age==-2) d->sound |= 1<<WHOOSH;
    if (a->move==CAST) {
        if (age < -signal_time(d) && gap<146) a->x-=a->face*4;
        if (!age) {
            d->blade.live=1;
            d->blade.owner=i;
            d->blade.returning=d->stage==MONK || d->stage==EMPRESS;
            d->blade.x=a->x+a->face*21;
            d->blade.dx=a->face*(4+d->hard);
            d->blade.y=31;
        }
        return;
    }
    if (i && a->move==LOW && (d->stage==STAG || d->stage==EMPRESS)) {
        if (!age) {
            d->quake=17;
            d->sound |= 1<<THUNDER;
        }
        return;
    }
    if (age>=-4 && age<4 && gap>42 && (b->x-a->x)*a->face>0) {
        int lunge=(!i || d->versus) ? 3 : a->move==LOW ? 10 : 6;
        a->x+=a->face*lunge;
    }
}

/* Confine the pair to the platform and keep both centers inside camera range.
   Dashes, aerial cross-ups and the silk art may pass through a standing rival. */
static void constrain(struct Duel *d) {
    struct Actor *l=&d->a[0];
    struct Actor *r=&d->a[1];
    if (l->x>r->x) { l=&d->a[1]; r=&d->a[0]; }
    l->x=between(l->x,-EDGE,EDGE);
    r->x=between(r->x,-EDGE,EDGE);
    int gap=r->x-l->x;
    if (gap>SEPARATION) {
        l->x+=(gap-SEPARATION)/2;
        r->x=l->x+SEPARATION;
    }
    if (gap<41 && !l->dodge && !r->dodge && distance(l->y,r->y)<42) {
        l->x=between(l->x-(41-gap)/2,-EDGE,EDGE-41);
        r->x=l->x+41;
    }
    int target=between((l->x+r->x)/2,-PAN_LIMIT,PAN_LIMIT);
    if (d->camera!=target) {
        int speed=1+distance(target,d->camera)/5;
        d->camera+=between(target-d->camera,-speed,speed);
    }
    d->camera=between(d->camera,r->x-128,l->x+128);
}

/* Freeze both action clocks together. Effects are deterministic functions
   of the contact point, direction and remaining lifetime on the replay tape. */
static void impact(struct Duel *d, int event, int i, int freeze, int cue) {
    struct Actor *v=&d->a[1-i];
    d->ex=v->x;
    d->ey=v->y+32;
    d->effect=event;
    d->life=19;
    d->stop=freeze;
    d->sound |= 1<<cue;
}

/* A guard is committed for 25 ticks. Missing the active interval leaves
   the defender exposed, even if they hold the button down afterwards. */
static int guarding(struct Duel *d, struct Actor *a) {
    return a->action==DEFLECT && a->age<=signal_time(d)+2;
}

/* Contact resolves on a single active frame. Bolts reverse ownership on a
   parry and can hit their sender even if the sender has started a new swing. */
static void contact(struct Duel *d, int i, int shot) {
    struct Actor *a=&d->a[i];
    struct Actor *b=&d->a[1-i];
    int ai=i && !d->versus;
    int boss=!i && !d->versus;
    int super=!shot && a->action==BURST;
    int low=!shot && a->move==LOW;
    if (b->dodge || b->hurt>6) return;
    if (!shot) {
        int quake=low && ai && d->quake;
        if (!super && !quake && ((b->x-a->x)*a->face<0 || distance(b->x,a->x)>reach(d,i))) return;
        /* Once the low blade passes under airborne feet, its recovery
           cannot catch those feet again as they descend. */
        if (low && b->y>13) { a->struck=1; return; }
        if (!super && !low && distance(b->y,a->y)>48) return;
        a->struck=1;
    }
    if (!low && !super && guarding(d,b)) {
        b->silk=between(b->silk+4,0,FULL);
        b->guards++;
        b->lock=0;
        act(b,READY,0);
        if (shot) {
            d->blade.owner=1-i;
            d->blade.returning=0;
            int velocity=2*distance(d->blade.dx,0);
            d->blade.dx=a->x<d->blade.x ? -velocity : velocity;
        } else {
            act(a,BROKEN,ai ? 51 : 31);
            a->dx=-a->face*4;
            d->follow=0;
            d->wait=16;
        }
        impact(d,shot ? REFLECT : PARRY,i,7,RING);
        d->ex-=a->face*18;
        return;
    }
    if (shot) d->blade.live=0;
    /* An enemy winding up has armor. The player can chip at it but cannot
       cancel the warning by holding cut. Stun, recovery and reflected shots
       are the safe openings. A finishing art pierces armor. */
    if (boss && !super && !shot && (b->action==READY ||
        (b->action==SWING && (b->age<5 || d->follow)))) {
        b->hp=between(b->hp-1,1,b->max_hp);
        impact(d,BLOCK,i,2,STEEL);
        d->ex-=a->face*17;
        return;
    }
    int damage=super ? 37 : shot ? (boss ? 24 : 14) :
        ai ? (a->move==CRUSH ? 23 : low ? 16 : 13)+d->stage/2+d->hard*6 :
        a->move==CRUSH ? 16 : 10;
    if (b->action==BROKEN && !super) damage+=5;
    b->hp=between(b->hp-damage,0,b->max_hp);
    b->hurt=12;
    b->chain=0;
    b->silk=between(b->silk+2,0,FULL);
    if (!super) a->silk=between(a->silk+1,0,FULL);
    a->hits++;
    int stunned=b->action==BROKEN && b->duration-b->age>14;
    if (!stunned) {
        act(b,HURT,boss ? 12 : 15);
        if (boss) d->wait=5;
    }
    int knock=super ? 11 : !shot && a->move==CRUSH ? 7 : 3;
    b->dx=b->x<a->x ? -knock : knock;
    if (boss) d->follow=0;
    impact(d,super ? FINISHER : HIT,i,super ? 10 : 4,super ? CRACK : BLOW);
}

/* Clash simultaneous cuts symmetrically in local play instead of giving
   controller one the advantage from checking its hitbox first. */
static void resolve(struct Duel *d) {
    struct Actor *a=&d->a[0];
    struct Actor *b=&d->a[1];
    if (d->versus && a->action==SWING && b->action==SWING && !a->age && !b->age &&
        distance(a->x,b->x)<=CUT_REACH && distance(a->y,b->y)<=48) {
        for (int i=0;i<2;i++) {
            struct Actor *p=&d->a[i];
            act(p,HURT,9);
            p->dx=-p->face*6;
        }
        impact(d,CLASH,0,6,RING);
        d->ex=(a->x+b->x)/2;
    }
    for (int i=0;i<2;i++) {
        struct Actor *p=&d->a[i];
        if ((p->action==SWING && p->age>=0 && p->age<5 && !p->struck && p->move!=CAST)
            || (p->action==BURST && p->age==9)) contact(d,i,0);
    }
    struct Bolt *v=&d->blade;
    if (v->live) {
        struct Actor *target=&d->a[1-v->owner];
        v->x+=v->dx;
        if (distance(v->x,target->x)<=18 && target->y<=v->y)
            contact(d,v->owner,1);
        /* A missed monk blade reverses once. Even at Master speed
           the returning trip starts more than a guard window away,
           sometimes off the visible edge of the arena. */
        if (v->live && v->returning && (v->x-target->x)*(v->dx>0 ? 1 : -1)>134) {
            v->returning=0;
            v->dx=-v->dx;
            d->sound |= 1<<WHOOSH;
        }
        if (!v->returning && distance(v->x,0)>EDGE+150) v->live=0;
    }
    if (!a->hp || !b->hp) {
        d->result = !a->hp && !b->hp ? 3 : a->hp ? 1 : 2;
        if (!a->hp) act(a,FALL,FINISH);
        if (!b->hp) act(b,FALL,FINISH);
        d->sound |= 1<<CRACK;
        d->stop=11;
        d->blade.live=0;
    }
}

/* The lesson uses the actual collision rules. Each chapter starts with a
   single, repeatable attempt and has no effect on ranked duels. */
void begin_lesson(struct Duel *d, int chapter) {
    start_duel(d,0,0,0);
    d->lesson=chapter;
    d->a[0].x=-35;
    d->a[1].x=35;
    if (chapter==1 || chapter==3)
        swing(&d->a[1],chapter==1 ? SLASH : LOW,60,42);
    if (chapter==2) act(&d->a[1],BROKEN,110);
    if (chapter==4) {
        d->a[0].x=-80;
        d->a[1].x=80;
        swing(&d->a[1],CAST,26,50);
    }
    if (chapter==5) d->a[0].silk=FULL;
}

/* A nonzero command holds the lesson clock until that input arrives. */
int lesson_key(struct Duel *d) {
    struct Actor *a=&d->a[0];
    struct Actor *b=&d->a[1];
    if (d->lesson==2 && !a->hits && a->action==READY) return CUT;
    if (d->lesson==5 && !a->arts) return ART;
    if (d->lesson==4 && !a->guards && a->action==READY && d->blade.live &&
        distance(a->x,d->blade.x)<52) return GUARD;
    if (b->action==SWING && b->age==-11) {
        if (d->lesson==1) return GUARD;
        if (d->lesson==3) return JUMP;
    }
    return 0;
}

/* One 60 Hz tick including hit stop. Edge inputs made during freeze are
   buffered until the first live tick so a counter can be pressed on impact. */
void fight(struct Duel *d, int p1, int p2) {
    d->sound=0;
    if (d->stop) {
        d->stop--;
        queue_command(&d->a[0],p1);
        if (d->versus) queue_command(&d->a[1],p2);
        return;
    }
    if (d->life) d->life--;
    if (d->blink) d->blink--;
    if (d->quake) d->quake--;
    if (d->warning) d->warning--;
    if (d->result) {
        if (d->ending<FINISH) d->ending++;
        for (int i=0;i<2;i++) {
            struct Actor *a=&d->a[i];
            if (a->action==FALL) {
                a->age=d->ending;
                a->y=between(a->y-3,0,70);
                if (a->age<20) a->x=between(a->x-a->face*2,-EDGE,EDGE);
            } else if (d->ending==24) { act(a,READY,0); a->y=0; }
        }
        return;
    }
    d->tick++;
    int was_incoming=incoming(d);
    advance(&d->a[0],&d->a[1]);
    advance(&d->a[1],&d->a[0]);
    controls(d,&d->a[0],p1);
    if (d->versus) controls(d,&d->a[1],p2);
    else enemy(d);
    motion(d,0);
    motion(d,1);
    constrain(d);
    resolve(d);
    if (!was_incoming && incoming(d)) d->sound |= 1<<BELL;
}

/* A spectator performance uses the same directional and button inputs as a
   human player. It reads telegraphs and never changes damage or AI clocks. */
int swordsman(struct Duel *d) {
    struct Actor *a=&d->a[0];
    struct Actor *b=&d->a[1];
    int dist=distance(a->x,b->x);
    int toward=a->x<b->x ? RIGHT : LEFT;
    if (d->stop || d->result) return 0;
    if (a->silk==FULL && a->action==READY && !incoming(d)) return ART;
    if (incoming(d)) return a->action==DEFLECT ? 0 : GUARD;
    if (b->action==SWING && b->age<4) {
        if (b->move==CAST) return 0;
        if (b->age<=-11) return dist>78 ? toward : 0;
        if (b->move==LOW) {
            if (a->action==DASH || a->y || a->vy) return 0;
            return d->pattern%3 || a->cool ? JUMP : STEP;
        }
        return a->action==DEFLECT ? 0 : GUARD;
    }
    if (dist>65) return toward;
    if (b->action!=READY && a->y<44) return CUT;
    return 0;
}

/* Map action time into one of the baked poses. The final windup pose is
   held until contact regardless of the speed of the chosen opponent. */
int posture(struct Actor *a) {
    int t=a->age;
    if (a->action==FALL) return 20+between(t/6,0,3);
    if (a->action==HURT || a->action==BROKEN) return 16+between(t/3,0,3);
    if (a->action==DASH) return 28+(t/2)%4;
    if (a->action==DEFLECT) return 12+between(t/2,0,3);
    if (a->action==BURST) {
        if (t<8) return 28+(t/2)%4;
        return 32+between(t-3,5,11);
    }
    if (a->action==SWING) {
        int k=t<-2 ? 4*(a->wind+t)/(a->wind-2) : 6+between(t,-2,5);
        return 32+a->move*12+k;
    }
    if (a->y) return 24+between((12-a->vy)/6,0,3);
    if (a->walk) return 4+distance(a->x,-EDGE)/6%8;
    return (a->age/9)%4;
}

/* Save one to three petals per duel, reserving the third for a clean victory. */
int grade(struct Duel *d) {
    if (d->result!=1) return 0;
    if (d->a[0].hp==d->a[0].max_hp) return 3;
    return d->a[0].hp*2>=d->a[0].max_hp ? 2 : 1;
}
