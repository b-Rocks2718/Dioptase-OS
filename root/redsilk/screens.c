/* RED SILK presentation. Menus, telemetry and the lesson instructor only
   observe the simulation. No screen depends on the host terminal's font. */
#include "game.h"
#include "video.h"

static char *names[STAGES]={"HERON","STAG","FOX","MONK","EMPRESS"};
static char *places[STAGES]={"MAPLE FORD","WHITE GATE","LANTERN WARD","RIVER OF BELLS","BLACK SUN"};
static char *numeral[STAGES]={"I","II","III","IV","V"};
static char *lines[STAGES]={
    "ONE THREAD BINDS FIVE MASKS.",
    "THE GATE OPENS ONLY FOR THE DEAD.",
    "CAN YOU CUT A TONGUE OF FIRE?",
    "THE RIVER REMEMBERS EVERY BLADE.",
    "CUT MY THREAD AND FREE THE SUN."
};

/* Stamp earned petals in gold with the empty outlines still visible. */
static void medals(int x, int y, int n) {
    for (int j=0;j<3;j++) {
        diamond(x+12*j,y,4,j<n ? GOLD : BRASS);
        diamond(x+12*j,y,2,j<n ? IVORY : BLACK);
    }
}

/* The simulation counter excludes frozen impact frames, intro and replay. */
static void clock_text(int x, int y, int tick, int c) {
    if (tick<=0) { text(x,y,"--.--",c); return; }
    number(x,y,between(tick/RATE,0,999),3,c);
    text(x+18,y,".",c);
    number(x+21,y,(tick%RATE)*100/RATE,2,c);
    text(x+35,y,"S",c);
}

/* The cover is a living menu. A single Enter always starts the highlighted item. */
static void title(struct Game *g) {
    static char *items[MENU_ITEMS]={"JOURNEY","LEARN","SINGLE DUEL","TWO PLAYERS","WATCH","EXIT"};
    static char *shortcuts[MENU_ITEMS]={"","T","D","V","B","Q"};
    cover(g->clock);
    for (int j=0;j<MENU_ITEMS;j++) {
        int y=128+j*12;
        int on=j==g->selection;
        if (on) {
            brush(-5,y-2,132,11,RED);
            diamond(11+wave(g->clock)/40,y+3,3,IVORY);
        }
        text(22,y,items[j],on ? WHITE : IVORY);
        text(107,y,shortcuts[j],on ? IVORY : BRASS);
    }
    rect(12,199,111,1,WINE);
    line(16,204,13,207,PALE);
    line(13,207,16,210,PALE);
    line(24,204,27,207,PALE);
    line(27,207,24,210,PALE);
    text(36,204,g->hard ? "MASTER" : "STORY",GOLD);
    text(79,204,"H HELP",PALE);
    text(13,215,"ENTER TO CHOOSE",GREY);
    text(13,226,"GPT-6.3 Astra",IVORY);
    if (g->audio_error) label(247,223,"AUDIO BUSY",GOLD);
    else if (g->muted) label(252,223,"M  MUTED",GREY);
    if (!g->saved) label(238,207,"SAVE UNAVAILABLE",GOLD);
}

/* Put the health fill on the side nearest its owner and leave a bright
   leading edge for low life. The display stays fixed through cross-ups. */
static void health(struct Actor *a, int right, char *name, int player) {
    int left=right ? 180 : 10;
    int amount=a->hp*130/a->max_hp;
    int x=right ? 310-amount : left;
    int c=right ? TEAL : RED;
    brush(left-12,3,154,20,BLACK);
    rect(left,14,130,5,DUSK);
    rect(x,14,amount,5,c);
    rect(x,14,amount,1,right ? ICE : PALE);
    if (amount>0) rect(right ? x : x+amount-1,14,1,5,IVORY);
    text(right ? 310-width(name) : left,5,name,IVORY);
    if (player) {
        for (int j=0;j<3;j++) {
            int cx=right ? 212-j*12 : 108+j*12;
            int pieces=between(a->silk-4*j,0,4);
            diamond(cx,8,4,BRASS);
            diamond(cx,8,3,INDIGO);
            if (pieces) diamond(cx,8,pieces-1,pieces==4 ? GOLD : RED);
            if (pieces==4) spot(cx,8,IVORY);
        }
    }
}

/* Telegraph prompts share the actual attack clock. Red remains legible to
   a color-blind player through the word JUMP and an exclamation mark. */
static void coaching(struct Game *g, struct Duel *d) {
    struct Actor *p=&d->a[0];
    struct Actor *b=&d->a[1];
    int x=between(160-d->camera+b->x,46,274);
    if (d->result) return;
    if (incoming(d)) {
        label(160,48,"K  REFLECT",GOLD);
    } else if (d->blade.live && d->blade.owner) {
        label(160,48,"FLYING BLADE",IVORY);
    } else if (b->action==SWING && b->age<0) {
        if (b->move==CAST) label(x,51,"CAST",ICE);
        else if (b->move==LOW && b->age>=-signal_time(d)) {
            brush(x-31,47,62,15,RED);
            center(x,51,"W  JUMP",WHITE);
        } else if (b->age>=-signal_time(d)) {
            brush(x-35,46,70,17,GOLD);
            center(x,51,"K  PARRY",BLACK);
        } else if (!d->hard) {
            rect(x-18,54,36,2,BLACK);
            rect(x-18,54,36*(b->wind+b->age)/(b->wind-signal_time(d)),2,b->move==LOW ? RED : GOLD);
        }
    } else if (b->action==BROKEN) {
        label(x,51,d->effect==PARRY && d->life ? "PARRY!" : "J  CUT",GOLD);
        rect(x-20,62,40,2,BLACK);
        rect(x-20,62,40*(b->duration-b->age)/b->duration,2,RED);
    } else if (d->warning>0 && !d->life) label(160,51,"SECOND WIND",IVORY);
    if (p->silk==FULL) label(53,27,"SPACE  SILK ART",GOLD);
    if (d->effect==REFLECT && d->life) label(160,77,"REFLECT!",ICE);
    if (p->action==BURST) label(160,77,"SILK ART",IVORY);
    if (g->mode!=WATCH && !g->hard && !g->stage && g->page==LIVE && d->tick<360) {
        if (d->tick<103) label(160,209,"TAP K ON GOLD",GOLD);
        else if (d->tick<264) label(160,209,"HOLD J TO CUT AFTER A PARRY",IVORY);
        else label(160,209,"W JUMPS RED SWEEPS",PALE);
    }
}

/* The lesson holds at a decision, then plays the command to completion. */
static void instructor(struct Game *g) {
    static char *title[LESSONS]={"PARRY","COUNTER","SWEEP","REFLECT","SILK ART"};
    static char *hint[LESSONS]={"GOLD FLASH  /  TAP K","BROKEN GUARD  /  HOLD J",
        "RED SWEEP  /  PRESS W","BLADE IN REACH  /  TAP K","THREE KNOTS  /  PRESS SPACE"};
    int n=g->chapter-1;
    window(43,190,234,39);
    center(160,196,title[n],GOLD);
    number(56,196,n+1,1,PALE);
    text(64,196,"/5",PALE);
    if (g->lesson_done) center(160,212,n==4 ? "READY FOR THE JOURNEY" : "GOOD!",TEAL);
    else center(160,212,lesson_key(&g->d) ? hint[n] : "WATCH THE BLADE",IVORY);
}

/* The title card introduces a mask without hiding the stance or ground. */
static void introduction(struct Game *g) {
    int stage=g->stage;
    if (g->intro>25) {
        int slip=between(g->intro-98,0,12);
        brush(35-slip*12,28,250,59,BLACK);
        if (!slip) {
            center(160,34,places[stage],GOLD);
            large(160,48,names[stage],IVORY);
            center(160,72,g->mode==LOCAL ? "TWO PLAYERS" : lines[stage],PALE);
        }
    } else {
        brush(104,48,112,25,RED);
        large(160,54,"DRAW",IVORY);
    }
    if (g->mode==LOCAL) {
        label(160,198,"P1  A D W    F G H    R",IVORY);
        label(160,212,"P2  ARROWS   J K L   SPACE",ICE);
    } else if (g->mode==WATCH) label(160,211,"WATCH   /   ENTER TO TAKE OVER",GOLD);
    else {
        label(160,197,"J CUT    K PARRY    L DASH",IVORY);
        label(160,212,"A D MOVE    W JUMP    H HELP",PALE);
    }
}

/* A bright gold notch indicates the restored frame within the twelve seconds. */
static void transport(struct Game *g, struct Duel *d) {
    window(9,187,302,44);
    rect(21,194,278,2,DUSK);
    int filled=g->index*277/(g->count-1);
    rect(21,194,filled,2,RED);
    diamond(21+filled,195,3,GOLD);
    text(21,202,g->play==1 ? "1/3" : g->play==2 ? "1X" : "HOLD",GOLD);
    center(160,202,"LEFT RIGHT SEEK   . STEP   S SLOW",IVORY);
    center(160,216,d->result ? "SPACE PLAY   R RETURN" : "ENTER TAKE OVER   SPACE PLAY   R RETURN",PALE);
}

/* Route the secondary status line without obscuring action in the center. */
static void arena(struct Game *g) {
    struct Duel *d=inspect(g);
    int time=d->tick+d->ending;
    if (g->intro) time=g->clock;
    landscape(d,time);
    if (g->intro) { introduction(g); return; }
    health(&d->a[0],0,d->versus ? "P1  REN" : "REN",1);
    health(&d->a[1],1,names[d->stage],d->versus);
    diamond(160,13,13,BLACK);
    diamond(160,13,11,WINE);
    center(160,10,numeral[d->stage],IVORY);
    if (!d->versus && g->mode!=LESSON) coaching(g,d);
    if (g->page==REVIEW) { transport(g,d); return; }
    if (d->result && d->ending>20) {
        brush(83,48,154,29,BLACK);
        large(160,56,d->result==3 ? "DRAW" : d->result==1 ? "SEVERED" : "FALLEN",d->result==1 ? GOLD : PALE);
    }
    if (g->page==RESULT || g->page==PAUSE || d->result) return;
    if (g->mode==LESSON) instructor(g);
    else if (g->mode==WATCH) label(160,217,"WATCH    ENTER TO TAKE OVER",IVORY);
    else if (g->mode==PRACTICE) label(160,226,"PRACTICE",GOLD);
    if (g->mode!=LESSON && g->mode!=WATCH) {
        label(39,225,"P PAUSE",GREY);
        if (d->versus) label(267,225,"P2  RIGHT BAR",ICE);
    }
    if (g->show_fps) {
        rect(270,26,42,12,BLACK);
        number(275,29,g->fps,2,GOLD);
        text(290,29,"FPS",IVORY);
    }
}

/* Print action mappings and explain the two defense timings in one panel. */
static void help(struct Game *g) {
    window(15,12,290,210);
    large(160,23,"CUT THE THREAD",IVORY);
    center(160,46,"GOLD  /  PARRY     RED  /  JUMP",GOLD);
    text(30,65,"A D / ARROWS",TEAL); text(125,65,"MOVE   W / UP TO JUMP",IVORY);
    text(30,79,"J  CUT",TEAL); text(125,79,"HOLD FOR THREE CUTS",IVORY);
    text(30,93,"K  PARRY",TEAL); text(125,93,"TAP ON GOLD TO BREAK GUARD",IVORY);
    text(30,107,"L  DASH",TEAL); text(125,107,"SLIP THROUGH A STRIKE",IVORY);
    text(30,121,"SPACE",TEAL); text(125,121,"SPEND THREE GOLD KNOTS",IVORY);
    center(160,140,"PARRY A FLYING BLADE TO SEND IT BACK.",PALE);
    center(160,153,"CUT WHILE THEIR GUARD IS BROKEN.",PALE);
    rect(29,167,262,1,BRASS);
    center(160,176,"TWO PLAYERS   /   MOVE    CUT PARRY DASH   ART",GOLD);
    center(160,189,"P1  A D W   F G H   R     P2  ARROWS   J K L   SPACE",IVORY);
    center(160,206,g->last==LIVE ? "H RETURN   P PAUSE   M SOUND" : "H RETURN   M SOUND   I FPS",GREY);
}

/* The selected arena is already live behind the picker. No save is needed
   to challenge the final mask or play on any of the five local stages. */
static void picker(struct Game *g) {
    struct Duel preview;
    start_duel(&preview,g->stage,g->hard,g->mode==LOCAL);
    preview.a[0].age=g->clock;
    preview.a[1].age=g->clock;
    landscape(&preview,g->clock);
    int s=g->stage;
    brush(27,5,266,69,BLACK);
    center(160,13,g->mode==LOCAL ? "TWO PLAYERS" : "SINGLE DUEL",GOLD);
    large(160,27,names[s],IVORY);
    center(160,49,places[s],PALE);
    for (int i=0;i<STAGES;i++) diamond(132+i*14,64,i==s ? 4 : 2,i==s ? GOLD : DUSK);
    if (g->mode==LOCAL) {
        label(160,193,"P1  A D W   F G H   R    P2  ARROWS   J K L   SPACE",IVORY);
    } else {
        brush(24,188,272,17,BLACK);
        text(39,193,g->hard ? "UP/DOWN  MASTER" : "UP/DOWN  STORY",GOLD);
        medals(142,196,g->book.petals[g->hard][s]);
        text(194,193,"BEST",PALE);
        clock_text(227,193,g->book.best[g->hard][s],IVORY);
    }
    label(160,217,"LEFT RIGHT CHOOSE   ENTER PLAY   BACKSPACE BACK",IVORY);
}

/* A pause suspends both fighters, the warning windows and the history ring. */
static void pause_screen(struct Game *g) {
    window(57,34,206,160);
    large(160,50,"PAUSED",GOLD);
    center(160,80,"P  RESUME     T  RESTART",IVORY);
    if (g->mode!=LESSON && g->count>=2) center(160,97,"R  REWIND AND REVIEW",TEAL);
    center(160,114,"H  HOW TO PLAY",IVORY);
    center(160,131,g->audio_error ? "M  RETRY AUDIO" : g->muted ? "M  SOUND OFF" : "M  SOUND ON",PALE);
    center(160,148,"I  FRAME RATE",PALE);
    center(160,171,"Q  BACK TO TITLE",GREY);
}

/* A replayed or watched performance is identified here as well as in the HUD. */
static void result(struct Game *g) {
    struct Duel *d=&g->d;
    int win=d->result==1;
    int ranked=g->mode==SINGLE || g->mode==JOURNEY;
    int p=win || !d->versus ? 0 : 1;
    window(35,27,250,182);
    center(160,37,places[g->stage],GOLD);
    char *headline=d->versus ? (win ? "P1 WINS" : "P2 WINS") : win ? "VICTORY" : "FALLEN";
    large(160,53,d->result==3 ? "DRAW" : headline,IVORY);
    if (win && ranked) medals(148,81,grade(d));
    else center(160,79,g->mode==WATCH ? "WATCH" : d->versus ? "TWO PLAYERS" :
                g->mode==PRACTICE ? "PRACTICE" : "YOUR THREAD STILL HOLDS",PALE);
    text(64,98,"TIME",PALE);
    clock_text(60,111,d->tick,IVORY);
    text(133,98,"PARRIES",PALE);
    number(146,111,d->a[p].guards,2,IVORY);
    text(207,98,"HITS",PALE);
    number(212,111,d->a[p].hits,2,IVORY);
    if (ranked && !g->saved) center(160,130,"CANNOT SAVE  /  CHECK SD1",GOLD);
    else if (g->fresh) center(160,130,"NEW RECORD",GOLD);
    else if (g->mode==LOCAL || g->mode==SINGLE) center(160,130,"TAB  CHANGE ARENA",TEAL);
    else if (g->mode==WATCH) center(160,130,"NEXT MASK INCOMING",TEAL);
    else if (!win) center(160,130,"TAP K ON GOLD / JUMP ON RED",GOLD);
    brush(65,148,190,17,WINE);
    center(160,153,g->mode==JOURNEY && win ? "ENTER  CONTINUE" :
           g->mode==WATCH ? "ENTER  NEXT" : "ENTER  REMATCH",IVORY);
    center(160,173,"R  REVIEW AND TAKE OVER",TEAL);
    center(160,190,"BACKSPACE  TITLE",GREY);
}

/* The final sunrise removes the opponent and returns the courier to the ford. */
static void ending(struct Game *g) {
    struct Duel last;
    start_duel(&last,0,0,0);
    last.a[1].x=400;
    last.a[0].x=-80+between(g->age/3,0,98);
    last.a[0].walk=g->age<294;
    last.a[0].age=g->age;
    landscape(&last,g->clock);
    brush(31,16,258,68,BLACK);
    large(160,28,"DAYBREAK",GOLD);
    center(160,52,"FIVE MASKS FALL. THE SUN RISES.",IVORY);
    center(160,66,"REN TIES THE LAST THREAD TO THE WIND.",PALE);
    label(160,206,"RED SILK    /    GPT-6.3 Astra",IVORY);
    label(160,222,"ENTER  TITLE",GREY);
}

/* Overlay panels are always redrawn from a complete private background. */
void draw(struct Game *g) {
    if (g->page==TITLE) title(g);
    else if (g->page==SELECT) picker(g);
    else if (g->page==ENDING) ending(g);
    else if (g->page==HELP) {
        cover(g->clock);
        help(g);
    } else {
        arena(g);
        if (g->page==PAUSE) pause_screen(g);
        if (g->page==RESULT) result(g);
    }
}
