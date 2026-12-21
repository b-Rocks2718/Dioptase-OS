/* Run the guest's deterministic playthrough and reference renderer on the
   host. The mock ledger prevents a test from changing the player's grade. */
#include <stdio.h>
#include <stdlib.h>
#include "game.h"
#include "video.h"
#include "music.h"
#include "atlas.h"

/* No saved scores at the start of a new host process. */
void read_record(struct Game *g) {
    g->saved=1;
}

/* Keep the record in memory. The disposable guest volume tests persistence. */
int store_record(struct Game *g) {
    g->book.serial++;
    return 1;
}

/* Match the physical keyboard mapping. This path tests held-key release,
   per-page edges and every ranked result transition in an actual Journey. */
static void changes(struct Game *g, int old, int next) {
    static const int buttons[7]={'a','d','w','j','k','l',' '};
    for (int i=0;i<7;i++)
        if ((old^next)&(1<<i)) key(g,buttons[i],!(next&(1<<i)));
}

/* Fork the victory card before the next stage overwrites its tape. A replay
   can be dismissed without losing the medal, but the final blow in a new
   branch must never announce or publish another record. */
static int fork_victory(struct Game g) {
    unsigned serial=g.book.serial;
    key(&g,'r',0);
    key(&g,'r',1);
    key(&g,'r',0);
    key(&g,'r',1);
    if (g.page!=RESULT || !g.fresh) {
        fputs("Returning from review lost the original victory card\n",stderr);
        return 1;
    }
    key(&g,'r',0);
    key(&g,'r',1);
    key(&g,KEY_ENTER,0);
    key(&g,KEY_ENTER,1);
    if (g.page!=LIVE || g.mode!=PRACTICE || g.fresh) {
        fputs("Branching from a victory must clear the record notice in practice\n",stderr);
        return 1;
    }
    int last=0;
    for (int i=0;i<900 && g.page==LIVE;i++) {
        int next=swordsman(&g.d);
        changes(&g,last,next);
        last=next;
        update(&g);
    }
    changes(&g,last,0);
    if (g.page!=RESULT || g.d.result!=1 || g.book.serial!=serial || g.fresh) {
        fputs("Finishing a replay branch must leave the ranked ledger alone\n",stderr);
        return 1;
    }
    return 0;
}

/* Run a full ranked route with the same inputs exported by the spectator.
   No direct combat state mutations are needed to win or to advance. */
static int campaign(int hard) {
    struct Game g;
    open_game(&g);
    if (hard) {
        key(&g,KEY_RIGHT,0);
        key(&g,KEY_RIGHT,1);
    }
    for (int i=0;i<STAGES;i++) {
        key(&g,KEY_ENTER,0);
        key(&g,KEY_ENTER,1);
        if (g.page!=LIVE || g.mode!=JOURNEY || g.stage!=i || g.d.hard!=hard) {
            fprintf(stderr,"Wrong stage or difficulty on entering mask %d\n",i+1);
            return 1;
        }
        int last=0;
        for (int tick=0;tick<4200 && g.page==LIVE;tick++) {
            int input=g.intro ? 0 : swordsman(&g.d);
            changes(&g,last,input);
            last=input;
            update(&g);
            if (tick%4==0) draw(&g);
        }
        changes(&g,last,0);
        if (g.page!=RESULT || g.d.result!=1 || g.book.petals[hard][i]!=grade(&g.d) ||
            g.book.best[hard][i]!=g.d.tick || g.book.serial!=(unsigned)i+1) {
            fprintf(stderr,"Ranked route failed to win and record mask %d on difficulty %d\n",i+1,hard);
            return 1;
        }
        draw(&g);
        if (fork_victory(g)) return 1;
    }
    key(&g,KEY_ENTER,0);
    key(&g,KEY_ENTER,1);
    if (g.page!=ENDING) {
        fputs("Fifth victory did not reveal Daybreak\n",stderr);
        return 1;
    }
    draw(&g);
    return 0;
}

/* Fixed-seed input noise reaches corners, simultaneous dash/attack and
   airborne crossings rarely chosen by the expert. Exercise the clipped
   painters frequently so the sanitizer pass also sees those frames. */
static int stress(void) {
    unsigned seed=954;
    struct Duel d;
    for (int i=0;i<150;i++) {
        start_duel(&d,i%STAGES,i%2,i%3==0);
        for (int t=0;t<1200 && !d.result;t++) {
            seed=seed*1103515245u+12345;
            int a=(seed>>24)&127;
            int b=(seed>>15)&127;
            fight(&d,a,b);
            if (t%53==0) landscape(&d,t);
            if (distance(d.a[0].x,d.a[1].x)>SEPARATION || distance(d.camera,0)>PAN_LIMIT) {
                fprintf(stderr,"Camera lost a fighter in stress bout %d at tick %d\n",i,t);
                return 1;
            }
        }
    }
    return 0;
}

/* Feed the original read-only data to the production decoding functions. */
int main(void) {
    FILE *in=fopen("silk.dat","rb");
    atlas=malloc(ATLAS_SIZE);
    if (!in || !atlas || fread(atlas,1,ATLAS_SIZE,in)!=ATLAS_SIZE) {
        perror("redsilk: read silk.dat");
        return 1;
    }
    fclose(in);
    score_init(atlas);
    int rc=verify() || campaign(0) || campaign(1) || stress();
    if (!rc) puts("Both ranked journeys and 150 stress bouts passed.");
    free(atlas);
    return rc;
}
