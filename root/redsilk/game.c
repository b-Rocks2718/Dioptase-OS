/* Foreground navigation, physical input and the reversible 60 Hz fight tape. */
#include "game.h"
#include "music.h"
#ifdef HOST
#include <string.h>
#else
#include "../crt/string.h"
#endif

#define KEY_TAB 0x09  /* Tab in the keyboard stream in docs/mem_map.md. */
static unsigned char down[256];
static struct Duel tape[TAPE];

/* Clear momentary buttons on a page transition. Movement and cut are
   held levels, so a player may already have them down before DRAW. */
static void go(struct Game *g, int page) {
    g->page=page;
    g->age=0;
    g->pressed=0;
    g->edges=0;
    g->travel=0;
    if (page==TITLE || page==SELECT) score_scene(0,0);
    if (page==ENDING) { score_scene(6,0); cue(1<<GONG); }
}

/* Each launch begins in the lower difficulty with the saved petals intact. */
void open_game(struct Game *g) {
    memset(g,0,sizeof(struct Game));
    memset(down,0,sizeof(down));
    g->running=1;
    read_record(g);
    go(g,TITLE);
}

/* The ring holds exactly the most recent twelve seconds of simulation,
   including hit stop. The physical slot wraps separately from the cursor. */
static void remember(struct Game *g) {
    if (g->count==TAPE) {
        g->first=(g->first+1)%TAPE;
        g->count--;
    }
    memcpy(&tape[(g->first+g->count)%TAPE],&g->d,sizeof(struct Duel));
    g->count++;
}

/* Never expose the live duel for writes while a review is in progress. */
struct Duel *inspect(struct Game *g) {
    if (g->page==REVIEW) return &tape[(g->first+g->index)%TAPE];
    return &g->d;
}

/* A new fight resets all timing and replay state but keeps music settings. */
void enter_stage(struct Game *g, int mode, int stage) {
    g->mode=mode;
    g->stage=stage;
    g->first=0;
    g->count=0;
    g->fresh=0;
    g->lesson_done=0;
    g->intro=mode==LESSON ? 0 : 110;
    if (mode==LESSON) begin_lesson(&g->d,g->chapter);
    else start_duel(&g->d,stage,mode==LOCAL ? 0 : g->hard,mode==LOCAL);
    go(g,LIVE);
    remember(g);
    score_scene(stage+1,0);
    cue(1<<GONG);
}

/* Review starts a little before the last exchange. Scrubbing never changes
   the original bout, even after reaching the end of the buffer. */
static void review(struct Game *g) {
    if (g->count<2 || g->mode==LESSON) return;
    g->parent=g->page;
    go(g,REVIEW);
    g->play=1;
    g->index=between(g->count-210,0,TAPE-1);
}

/* Truncate the future and relinquish any claim to a ranked score. */
static void takeover(struct Game *g) {
    struct Duel *frame=inspect(g);
    if (frame->result) return;
    memcpy(&g->d,frame,sizeof(struct Duel));
    g->count=g->index+1;
    g->mode=g->d.versus ? LOCAL : PRACTICE;
    g->fresh=0;
    g->intro=0;
    go(g,LIVE);
    cue(1<<DRAW);
}

/* The stage picker works for both challenge bouts and local play. */
static void choose(struct Game *g, int item) {
    g->selection=item;
    if (item==JOURNEY || item==WATCH) enter_stage(g,item,0);
    if (item==LESSON) { g->chapter=1; enter_stage(g,LESSON,0); }
    if (item==SINGLE || item==LOCAL) {
        g->mode=item;
        go(g,SELECT);
    }
    if (item==MENU_ITEMS-1) g->running=0;
}

/* Return to the appropriate challenge after a win, retry or demonstration. */
static void next_card(struct Game *g) {
    if (g->mode==JOURNEY && g->d.result==1) {
        if (g->stage==STAGES-1) go(g,ENDING);
        else enter_stage(g,JOURNEY,g->stage+1);
    } else if (g->mode==WATCH) enter_stage(g,WATCH,(g->stage+1)%STAGES);
    else enter_stage(g,g->mode,g->stage);
}

/* In local play the letter clusters are disjoint. For one player, JKL
   and the compact ZXC layout are both available with arrows or WASD. */
static int command(int k, int local, int player) {
    if (!player && (k=='a' || (!local && k==KEY_LEFT))) return LEFT;
    if (!player && (k=='d' || (!local && k==KEY_RIGHT))) return RIGHT;
    if (!player && (k=='w' || (!local && k==KEY_UP))) return JUMP;
    if (!player && (local ? k=='f' : k=='j' || k=='z')) return CUT;
    if (!player && (local ? k=='g' : k=='k' || k=='x')) return GUARD;
    if (!player && (local ? k=='h' : k=='l' || k=='c')) return STEP;
    if (!player && (local ? k=='r' : k==' ')) return ART;
    if (local && player) {
        if (k==KEY_LEFT) return LEFT;
        if (k==KEY_RIGHT) return RIGHT;
        if (k==KEY_UP) return JUMP;
        if (k=='j') return CUT;
        if (k=='k') return GUARD;
        if (k=='l') return STEP;
        if (k==' ') return ART;
    }
    return 0;
}

/* Recompute levels after an alias is released. Taps still survive through
   the pressed bits, even when make and break arrive in the same poll. */
static void levels(struct Game *g) {
    int local=g->mode==LOCAL;
    int a=0;
    int b=0;
    if (down['a'] || (!local && down[KEY_LEFT])) a|=LEFT;
    if (down['d'] || (!local && down[KEY_RIGHT])) a|=RIGHT;
    if (local ? down['f'] : down['j'] || down['z']) a|=CUT;
    if (local) {
        if (down[KEY_LEFT]) b|=LEFT;
        if (down[KEY_RIGHT]) b|=RIGHT;
        if (down['j']) b|=CUT;
    }
    g->buttons=a;
    g->second=b;
}

/* Control the review transport independently from the simulated clocks. */
static void playback_key(struct Game *g, int k) {
    if (k==KEY_BACKSPACE || k=='r') go(g,g->parent);
    if (k==KEY_ENTER) takeover(g);
    if (k==' ') g->play=g->play ? 0 : 2;
    if (k=='s') g->play=1;
    if (k==KEY_LEFT || k==KEY_RIGHT || k==',' || k=='.') {
        g->play=0;
        int step=k==KEY_LEFT ? -6 : k==KEY_RIGHT ? 6 : k==',' ? -1 : 1;
        g->index=between(g->index+step,0,g->count-1);
    }
}

/* One press belongs to a single page. Esc is deliberately unused because
   the emulator frontend consumes it before a guest can see the key. */
void key(struct Game *g, int k, int up) {
    int was=down[k];
    down[k]=!up;
    if (up || was) return;
    if (k=='m') {
        g->muted=!g->muted;
        g->pending=1;
        return;
    }
    if (k=='i') { g->show_fps=!g->show_fps; return; }
    if (g->page==REVIEW) { playback_key(g,k); return; }
    if (g->page==HELP) {
        if (k=='p' && g->last==LIVE) go(g,PAUSE);
        else if (k==KEY_BACKSPACE || k==KEY_ENTER || k=='h' || k=='p') go(g,g->last);
        return;
    }
    if (k=='h' && (g->page==TITLE || g->page==PAUSE || (g->page==LIVE && g->mode!=LOCAL))) {
        g->last=g->page;
        go(g,HELP);
        return;
    }
    if (g->page==TITLE) {
        cue(1<<PICK);
        if (k==KEY_UP || k=='w') g->selection=(g->selection+MENU_ITEMS-1)%MENU_ITEMS;
        if (k==KEY_DOWN || k=='s') g->selection=(g->selection+1)%MENU_ITEMS;
        if (k==KEY_LEFT || k==KEY_RIGHT) g->hard=!g->hard;
        if (k=='q' || k==KEY_BACKSPACE) g->running=0;
        if (k=='t') choose(g,LESSON);
        if (k=='d') choose(g,SINGLE);
        if (k=='v') choose(g,LOCAL);
        if (k=='b') choose(g,WATCH);
        if (k==KEY_ENTER || k==' ') choose(g,g->selection);
        return;
    }
    if (g->page==SELECT) {
        cue(1<<PICK);
        if (k==KEY_BACKSPACE) go(g,TITLE);
        if (k==KEY_LEFT || k=='a') g->stage=(g->stage+STAGES-1)%STAGES;
        if (k==KEY_RIGHT || k=='d') g->stage=(g->stage+1)%STAGES;
        if ((k==KEY_UP || k==KEY_DOWN) && g->mode!=LOCAL) g->hard=!g->hard;
        if (k==KEY_ENTER || k==' ') enter_stage(g,g->mode,g->stage);
        return;
    }
    if (g->page==ENDING) {
        if (k==KEY_ENTER || k==KEY_BACKSPACE) go(g,TITLE);
        return;
    }
    if (g->page==RESULT) {
        if (k==KEY_ENTER || k==' ') next_card(g);
        if (k==KEY_BACKSPACE) go(g,TITLE);
        if (k=='r') review(g);
        if (k==KEY_TAB && (g->mode==LOCAL || g->mode==SINGLE)) go(g,SELECT);
        return;
    }
    if (g->page==PAUSE) {
        if (k=='p' || k==KEY_ENTER) go(g,LIVE);
        if (k=='t') enter_stage(g,g->mode,g->stage);
        if (k=='r') review(g);
        if (k=='q' || k==KEY_BACKSPACE) go(g,TITLE);
        return;
    }
    if (k=='p' || k==KEY_BACKSPACE) { go(g,PAUSE); return; }
    if (g->mode==WATCH && k==KEY_ENTER && !g->d.result) {
        g->mode=PRACTICE;
        g->intro=0;
        return;
    }
    if (g->intro) {
        if (k==KEY_ENTER || k==' ') g->intro=0;
        return;
    }
    if (g->mode==WATCH || g->d.result) return;
    g->pressed |= command(k,g->mode==LOCAL,0);
    g->edges |= command(k,g->mode==LOCAL,1);
}

/* Only a complete solo bout can earn a petal or set a time. Keep the two
   independently so a faster win cannot erase an earlier perfect grade. */
static void award(struct Game *g) {
    if (g->d.result!=1 || (g->mode!=JOURNEY && g->mode!=SINGLE)) return;
    int *stars=&g->book.petals[g->hard][g->stage];
    int *best=&g->book.best[g->hard][g->stage];
    int earned=grade(&g->d);
    if (*stars<earned) { *stars=earned; g->fresh=1; }
    if (!*best || *best>g->d.tick) { *best=g->d.tick; g->fresh=1; }
    if (g->fresh || !g->saved) {
#ifndef HOST
        /* The result card can tolerate a longer lead during disk I/O. */
        sound_pump(1);
#endif
        g->saved=store_record(g);
    }
}

/* Guided practice suspends the real duel at meaningful decisions. Only
   the requested key advances the chapter, preventing accidental actions. */
static void lesson_tick(struct Game *g, int buttons) {
    if (g->lesson_done) {
        if (--g->lesson_done==0) {
            if (g->chapter==LESSONS) { g->selection=0; go(g,TITLE); }
            else { g->chapter++; enter_stage(g,LESSON,0); }
        }
        return;
    }
    int wanted=lesson_key(&g->d);
    if (wanted && !(buttons & wanted)) return;
    fight(&g->d,wanted,0);
    cue(g->d.sound);
    int success=g->chapter==1 ? g->d.a[0].guards :
                g->chapter==3 ? g->d.a[0].jumps && g->d.tick>74 :
                g->d.a[0].hits;
    if (success && !g->d.stop) g->lesson_done=60;
    if (g->d.tick>155) begin_lesson(&g->d,g->chapter);
}

/* Time is measured in display ticks. Review uses real recorded frames,
   including freeze, without executing AI or submitting old sound effects. */
void update(struct Game *g) {
    g->clock=(g->clock+1)%1000000;
    g->age++;
    if (g->page==REVIEW) {
        if (down[KEY_RIGHT] || down[KEY_LEFT]) {
            if (++g->travel>10)
                g->index=between(g->index+(down[KEY_RIGHT]?3:-3),0,g->count-1);
        } else g->travel=0;
        if (g->play==2 || (g->play==1 && !(g->age%3))) {
            if (g->index+1<g->count) g->index++;
            else g->play=0;
        }
        return;
    }
    if (g->page==RESULT && g->mode==WATCH && g->age>=100) next_card(g);
    if (g->page!=LIVE) return;
    if (g->intro) {
        g->intro--;
        if (g->intro==25) cue(1<<DRAW);
        return;
    }
    levels(g);
    int a=g->buttons|g->pressed;
    int b=g->second|g->edges;
    g->pressed=0;
    g->edges=0;
    if (g->mode==LESSON) {
        lesson_tick(g,a);
        return;
    }
    if (g->mode==WATCH) a=swordsman(&g->d);
    fight(&g->d,a,b);
    remember(g);
    cue(g->d.sound);
    score_scene(g->stage+1,g->d.enrage);
    if (g->d.ending>=FINISH) {
        award(g);
        go(g,RESULT);
    }
}
