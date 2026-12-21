/*
 * Run inside the production --selftest binary and the hosted proof. The
 * guest fixture uses a disposable volume. This code needs neither VGA nor
 * audio hardware and never submits a score from the player's own volume.
 */
#include "game.h"
#include "video.h"
#include "music.h"
#include "atlas.h"
#ifdef HOST
#include <stdio.h>
#else
#include "../crt/print.h"
#endif

/* Store the failing encounter for the console without requiring formatted
   output or a host-specific printf calling convention. */
static char *mask_names[STAGES]={"Heron", "Stag", "Fox", "Monk", "Empress"};
static char *encounter;
static int master;

/* Compare complete frames against reference captures from the portable
   painters in video.c. A flipped cel, bad unaligned span or missing last
   row changes the sum even if the affected frame is hard to see at speed. */
static unsigned ink_sum(void) {
    unsigned sum=0;
    for (int i=0;i<WIDTH*HEIGHT;i++) sum=sum*33u+pixels[i];
    return sum;
}

/* Check the entire file, overlapping sound effects and one live exchange
   per stage. The cover also exercises the larger straight row copy. */
static char *media(void) {
    static const unsigned reference[STAGES]={
        0x9f53c230u,0xeac6b796u,0x3d376d2du,0x3faca4e4u,0x6b256828u
    };
    unsigned sum=0;
    for (int j=0;j<ATLAS_SIZE;j++) sum=sum*33u+atlas[j];
    if (sum!=INK_SUM) return "silk.dat differs from the generated atlas";
    score_scene(1,0);
    cue((1<<RING)|(1<<WHOOSH));
    unsigned pcm=0;
    short samples[512];
    for (int j=0;j<16;j++) {
        mix_pcm(samples,512);
        for (int i=0;i<512;i++) pcm=pcm*33u+(unsigned short)samples[i];
    }
    if (pcm!=0xc903124fu) return "PCM mix differs from the Story parry reference";
    frame_init();
    cover(141);
    if (ink_sum()!=0xc012cf88u) return "cover scanlines differ from the reference";
    for (int i=0;i<STAGES;i++) {
        struct Duel d;
        encounter=mask_names[i];
        start_duel(&d,i,0,0);
        for (int t=0;t<127;t++) fight(&d,swordsman(&d),0);
        landscape(&d,127);
        if (ink_sum()!=reference[i]) return "duel ink differs from the portable renderer at tick 127";
    }
    encounter=0;
    return 0;
}

/* Separate the input edges with idle ticks. Holding guard or guessing the
   wrong defense must not silently become a successful timed parry. */
static char *timing(void) {
    struct Duel d;
    begin_lesson(&d,1);
    fight(&d,GUARD,0);
    for (int j=0;j<60;j++) fight(&d,0,0);
    if (d.a[0].hp!=87 || d.a[0].guards) return "a guard pressed one second early stopped the slash";
    begin_lesson(&d,1);
    for (int j=0;j<40;j++) fight(&d,0,0);
    fight(&d,GUARD,0);
    for (int j=0;j<20;j++) fight(&d,0,0);
    if (d.a[0].hp!=100 || d.a[0].silk!=4 || d.a[1].action!=BROKEN)
        return "first gold frame must break guard and award one gold knot";
    fight(&d,CUT,0);
    for (int j=0;j<13;j++) fight(&d,0,0);
    if (d.a[1].hp!=166-15) return "counter tapped during hit stop was lost or applied twice";
    for (int delay=0;delay<18;delay++) {
        begin_lesson(&d,3);
        for (int j=0;j<70;j++) fight(&d,j==40+delay ? JUMP : 0,0);
        if (d.a[0].hp!=100) return "a prompted jump was caught on the way down";
    }
    begin_lesson(&d,3);
    for (int j=0;j<70;j++) fight(&d,j==50 ? GUARD : 0,0);
    if (d.a[0].hp!=84) return "a red sweep must pass through a stationary guard";
    begin_lesson(&d,4);
    /* Back the caster into the bank so the retreat cannot add flight time. */
    d.a[0].x=EDGE-41;
    d.a[1].x=EDGE;
    int pressed=0;
    for (int t=0;t<80;t++) {
        int k=0;
        if (incoming(&d) && !pressed) { k=GUARD; pressed=t; }
        fight(&d,k,0);
    }
    if (pressed!=6 || d.a[0].guards!=1 || d.a[1].hp!=166-24)
        return "point-blank cast did not give the full 20-tick reflection window";
    return 0;
}

/* Stress the side switch, floor-wide shock and one-time return of a missed
   projectile. The second approach must be catchable from behind. */
static char *masks(void) {
    struct Duel d;
    start_duel(&d,STAG,0,0);
    d.a[0].x=-120;
    d.a[1].x=120;
    d.pattern=1;
    d.wait=0;
    for (int i=0;i<70;i++) fight(&d,0,0);
    if (!d.quake || d.a[0].hp!=84) return "Stag shock must reach the far bank";
    start_duel(&d,FOX,0,0);
    d.a[0].x=-35;
    d.a[1].x=35;
    d.pattern=1;
    d.wait=0;
    fight(&d,0,0);
    if (!d.blink || d.a[1].x>=d.a[0].x || d.a[1].face!=1)
        return "Fox did not cross before signalling the back cut";
    start_duel(&d,MONK,0,0);
    int passes=0;
    int last=0;
    for (int i=0;i<300 && !d.a[0].hits;i++) {
        int approach=incoming(&d);
        if (approach && !last) passes++;
        last=approach;
        int k=0;
        if (approach && passes==1 && d.blade.live && distance(d.blade.x,d.a[0].x)<=60 && !d.a[0].jumps) k=JUMP;
        if (approach && passes==2 && d.a[0].action==READY) k=GUARD;
        fight(&d,k,0);
    }
    if (passes!=2 || d.a[0].hp!=100 || d.a[0].guards!=1 || !d.a[0].hits)
        return "a reflected return must travel back to the Monk";
    return 0;
}

/* Simultaneous inputs in a local match must not favor the left controller. */
static char *local(void) {
    struct Duel d;
    start_duel(&d,EMPRESS,0,1);
    d.a[0].x=-30;
    d.a[1].x=30;
    fight(&d,CUT,CUT);
    for (int i=0;i<5;i++) fight(&d,0,0);
    if (d.effect!=CLASH || d.a[0].hp!=100 || d.a[1].hp!=100)
        return "simultaneous local attacks should clash without damage";
    start_duel(&d,STAG,0,1);
    d.a[0].x=-30;
    d.a[1].x=30;
    fight(&d,STEP,0);
    for (int i=0;i<17;i++) fight(&d,0,0);
    if (d.a[0].x<=d.a[1].x || d.a[0].face!=-1 || d.a[1].face!=1)
        return "dash did not cross and restore facing";
    return 0;
}

/* Tap a raw command entirely between updates, like a short terminal poll. */
static void tap(struct Game *g, int k) {
    key(g,k,0);
    key(g,k,1);
}

/* Check all chapter transitions, then roll past one trip around the history
   ring. Take over at an old pose and verify both the time and score policy. */
static char *transport(void) {
    struct Game g;
    open_game(&g);
    tap(&g,'t');
    for (int i=0;i<800 && g.page==LIVE;i++) {
        int k=lesson_key(&g.d);
        if (k && !g.lesson_done) tap(&g,k==CUT ? 'j' : k==JUMP ? 'w' : k==ART ? ' ' : 'k');
        update(&g);
    }
    if (g.chapter!=5 || g.page!=TITLE) return "the guided lessons did not finish at the title";
    enter_stage(&g,WATCH,STAG);
    g.intro=0;
    for (int i=0;i<TAPE+52;i++) update(&g);
    if (g.count!=TAPE || g.first==0 || g.d.result) return "replay ring lost its live tail";
    tap(&g,'p');
    tap(&g,'r');
    if (g.page!=REVIEW) return "pause could not open the replay";
    tap(&g,KEY_LEFT);
    int tick=inspect(&g)->tick;
    int count=g.index+1;
    if (tick>=g.d.tick) return "seeking did not move back in time";
    tap(&g,KEY_ENTER);
    if (g.d.tick!=tick || g.mode!=PRACTICE || g.page!=LIVE || g.count!=count)
        return "taking over did not truncate the future or entered a ranked game";
    tap(&g,'h');
    tap(&g,'p');
    if (g.page!=PAUSE) return "P on the in-fight help page must pause the fight";
    tap(&g,'p');
    tap(&g,'r');
    if (g.pressed) return "a review key spent the player's silk in solo combat";
    enter_stage(&g,LOCAL,FOX);
    g.intro=0;
    tap(&g,'h');
    tap(&g,'k');
    update(&g);
    if (g.page!=LIVE || g.d.a[0].action!=DASH || g.d.a[1].action!=DEFLECT)
        return "the local dash and parry keys must reach separate players";
    return 0;
}

/* Drive only commands available to a human player. Exhausting the watchdog
   catches a stuck pattern as well as a challenger that cannot finish a bout. */
static char *journey(void) {
    struct Duel d;
    for (int hard=0;hard<2;hard++) for (int i=0;i<STAGES;i++) {
        encounter=mask_names[i];
        master=hard;
        start_duel(&d,i,hard,0);
        for (int t=0;t<3600 && !d.result;t++) {
            fight(&d,swordsman(&d),0);
            for (int j=0;j<2;j++) {
                struct Actor *a=&d.a[j];
                int frame=posture(a);
                if (a->silk<0 || a->silk>FULL || distance(a->x,0)>EDGE || frame<0 || frame>=POSES)
                    return "combat produced an invalid meter, location or pose";
            }
        }
        if (d.result!=1 || d.a[0].guards<1 || !d.a[0].arts)
            return "challenger could not parry, spend silk and win";
        start_duel(&d,i,hard,0);
        for (int t=0;t<3600 && !d.result;t++) fight(&d,CUT,0);
        if (d.result!=2) return "holding cut alone must not beat a mask or stall a bout";
    }
    encounter=0;
    return 0;
}

/* Return the first failing behavior to both the host and the OS test runner. */
int verify(void) {
    encounter=0;
    master=0;
    char *error=media();
    if (!error) error=timing();
    if (!error) error=masks();
    if (!error) error=local();
    if (!error) error=transport();
    if (!error) error=journey();
    if (error) {
        puts("***FAIL redsilk: ");
        if (encounter) {
            puts(encounter);
            puts(master ? " (Master) " : " (Story) ");
        }
        puts(error);
        puts("\n");
        return 1;
    }
    puts("***PASS redsilk: ink, PCM, defense timing, five masks, two players, lessons, rewind and ten duels\n");
    return 0;
}
