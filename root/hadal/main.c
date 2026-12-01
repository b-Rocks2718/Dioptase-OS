/* HADAL starts either as a foreground shell command or as a dedicated /sbin/init.
   Terminal input is synchronized two-byte raw records. A cabinet boot has no terminal
   reader and consumes the documented keyboard events through getkey() directly.
   The guest is single-threaded. The CRT owns every user/kernel transition. */
#include "../crt/sys.h"
#include "../crt/print.h"
#include "../crt/string.h"
#include "../crt/terminal.h"
#include "../crt/ps2.h"
#include "cabinet.h"

static struct Game game;
static struct Log logbook;
static unsigned char held[256];
static int page;
static int guide_return;
static int guide_leaf;
static int chart_deck;
static int terminal_input;
static int partial = -1;
static int running = 1;
static int clock_face;
static int idle;
static int release_latch;
static int nudge_latch;
static int tap[2];
static int placing;
static int signed_count;
static char initials[4];
static int retry_write;

/* Booting without a clocked VGA device cannot drive this real-time machine. */
static int vga_ticks(void){
    unsigned start=get_current_jiffies();
    unsigned frame=get_vga_frame_counter();
    while (get_vga_frame_counter()==frame){
        if (get_current_jiffies()-start>=3000) return 0;
        sleep(1);
    }
    return 1;
}

/* Repaint modal pages after edits or transitions, preserving the suspended game. */
static void paint_page(void){
    if (page==HOME) show_home();
    else if (page==TABLE){ show_table(&game); draw_table(&game); }
    else if (page==GUIDE) show_guide(guide_leaf);
    else if (page==PAUSE_SHEET) show_pause(sound_enabled(),game.practice);
    else if (page==CHART_ROOM) show_chart(chart_deck);
    else if (page==LOGBOOK) show_log(&logbook);
    else show_result(&game,placing,initials,retry_write);
}

/* Button edges belong to the page that received them. Held controls remain physical. */
static void turn_to(int next){
    release_latch=0;
    nudge_latch=0;
    tap[0]=0;
    tap[1]=0;
    idle=0;
    page=next;
    if (next==TABLE && !held[' '] && !held[KEY_DOWN]) game.charge=0;
    paint_page();
}

/* Watch mode plays the same machine and never submits a diver's initials. */
static void start_game(int watch){
    new_dive(&game,watch);
    turn_to(TABLE);
    sound_event(ORDER_UP,0);
}

/* A chart-room ticket plays one board from its normal starting position. */
static void start_practice(void){
    practice_deck(&game,chart_deck);
    turn_to(TABLE);
    sound_event(ORDER_UP,0);
}

/* Left and right bats can each be held through any of their physical aliases. */
static int flipper(int key){
    if (key=='z' || key==KEY_LEFT || key==KEY_LEFT_SHIFT) return 0;
    if (key=='m' || key==KEY_RIGHT || key==KEY_RIGHT_SHIFT) return 1;
    return -1;
}

/* Sign a ranked card with up to three letters. A blank signature uses the house crew. */
static void sign_card(void){
    struct Entry entry;
    for (int i=0; i<3; ++i) entry.name[i]=signed_count ? (i<signed_count ? initials[i] : ' ') : "SEA"[i];
    entry.name[3]=0;
    entry.score=game.score;
    entry.depth=logged_depth(&game);
    entry.pearl=game.stage==SALVAGED;
    if (!log_save(&logbook,LOG_PATH,&entry)){
        retry_write=1;
        paint_page();
        return;
    }
    turn_to(LOGBOOK);
}

/* The sheet shows dashes for the remaining letters. The file stores initials and spaces. */
static void result_key(int key){
    if (game.practice){
        if (key==KEY_ENTER) start_practice();
        else if (key==27 || key=='c') turn_to(CHART_ROOM);
        return;
    }
    if (key==27){ turn_to(HOME); return; }
    if (key==KEY_ENTER){
        if (placing>=0 && !game.watch) sign_card();
        else start_game(0);
        return;
    }
    if (placing<0 || game.watch) return;
    if (key==KEY_BACKSPACE && signed_count) initials[--signed_count]='-';
    else if (key>='a' && key<='z' && signed_count<3) initials[signed_count++]=key-'a'+'A';
    else return;
    paint_page();
}

/* Dispatch one make/break record. A make and break in one poll still produce a
   full momentary flipper stroke or a plunger release at the next physics tick. */
static void key_event(int key, int up){
    int was=held[key];
    held[key]=!up;
    if (up){
        if (was && page==TABLE && !game.watch && (key==' ' || key==KEY_DOWN) &&
            !held[' '] && !held[KEY_DOWN]) release_latch=1;
        return;
    }
    if (was) return;
    idle=0;
    if (page==RESULT){ result_key(key); return; }
    if (key=='s'){
        if (sound_enable(!sound_enabled())) sound_event(PING,1);
        if (page==PAUSE_SHEET) paint_page();
        return;
    }
    if (page==GUIDE){
        if (key==27 || key=='h'){ turn_to(guide_return); return; }
        if (key==KEY_ENTER || key==KEY_RIGHT){
            if (guide_leaf==DECKS) turn_to(guide_return);
            else { ++guide_leaf; paint_page(); }
        } else if (key==KEY_LEFT && guide_leaf){ --guide_leaf; paint_page(); }
        return;
    }
    if (page==LOGBOOK){
        if (key==27 || key==KEY_ENTER || key=='l') turn_to(HOME);
        return;
    }
    if (key=='h'){
        guide_return=page;
        guide_leaf=(page==TABLE || page==PAUSE_SHEET) ? game.deck+1 : 0;
        turn_to(GUIDE);
        return;
    }
    if (page==CHART_ROOM){
        if (key==KEY_ENTER) start_practice();
        else if (key==27 || key=='c') turn_to(HOME);
        else if (key==KEY_LEFT || key==KEY_UP || key=='z'){
            chart_deck=(chart_deck+DECKS-1)%DECKS;
            paint_page();
        } else if (key==KEY_RIGHT || key==KEY_DOWN || key=='m'){
            chart_deck=(chart_deck+1)%DECKS;
            paint_page();
        }
        return;
    }
    if (page==HOME){
        if (key==KEY_ENTER) start_game(0);
        else if (key=='d') start_game(1);
        else if (key=='l') turn_to(LOGBOOK);
        else if (key=='c') turn_to(CHART_ROOM);
        else if (key==27 || key=='q') running=0;
        return;
    }
    if (page==PAUSE_SHEET){
        if (key=='p' || key==27 || key==KEY_ENTER) turn_to(TABLE);
        else if (key=='q') turn_to(game.practice ? CHART_ROOM : HOME);
        return;
    }
    if (game.watch && key==27){ turn_to(HOME); return; }
    if (game.watch && key==KEY_ENTER){ start_game(0); return; }
    if (key=='p' || key==27){ turn_to(PAUSE_SHEET); return; }
    if (game.watch) return;
    if (game.chart_time && key==KEY_ENTER){ release_latch=1; return; }
    int side=flipper(key);
    if (side>=0) tap[side]=4;
    else if (key=='n' || key==KEY_UP){
        int x=92;
        int lowest=-1;
        for (int i=0; i<BALLS; ++i){
            struct Ball *b=&game.ball[i];
            if (b->state==ROLLING && b->y>lowest){ lowest=b->y; x=b->x/UNIT; }
        }
        nudge_latch=held[KEY_LEFT] || held['z'] || held[KEY_LEFT_SHIFT] ? -1 :
                    held[KEY_RIGHT] || held['m'] || held[KEY_RIGHT_SHIFT] ? 1 : x<92 ? -1 : 1;
    }
}

/* Preserve a split record across short pipe reads. Standalone mode uses bit 8
   of the 16-bit keyboard word instead (docs/mem_map.md, PS/2 keyboard). */
static void poll_keys(void){
    if (!terminal_input){
        unsigned event;
        while ((event=getkey())!=0) key_event(event&255,(event&256)!=0);
        return;
    }
    unsigned char buffer[48];
    int avail=fd_bytes_available(STDIN);
    while (avail>0){
        int count=read(STDIN,buffer,avail>48 ? 48 : avail);
        if (count<=0) break;
        avail-=count;
        for (int i=0; i<count; ++i){
            if (partial<0) partial=buffer[i];
            else {
                int code=partial;
                partial=-1;
                key_event(code,buffer[i]==TERMINAL_RAW_RELEASE);
            }
        }
    }
}

/* Drive one cabinet tick and deliver audio edges before the next tick clears them. */
static void tick(void){
    clock_face=(clock_face+1)%36000;
    if (page==HOME){
        if (++idle>=1800) start_game(1);
        return;
    }
    if (page==RESULT && game.watch){
        if (++idle>=360) turn_to(HOME);
        return;
    }
    if (page!=TABLE) return;
    struct Controls k;
    if (game.watch) autopilot(&game,&k);
    else {
        k.left=held['z'] || held[KEY_LEFT] || held[KEY_LEFT_SHIFT] || tap[0];
        k.right=held['m'] || held[KEY_RIGHT] || held[KEY_RIGHT_SHIFT] || tap[1];
        k.pull=held[' '] || held[KEY_DOWN];
        k.release=release_latch;
        k.nudge=nudge_latch;
        if (tap[0]) --tap[0];
        if (tap[1]) --tap[1];
        release_latch=0;
        nudge_latch=0;
    }
    if (!game.tilt && ((!game.flip[0] && k.left) || (!game.flip[1] && k.right)))
        sound_event(FLIP_SOUND,0);
    table_tick(&game,&k);
    if (game.sound) sound_event(game.sound,game.sound_pitch);
    if (game.over){
        placing=game.watch || game.practice ? -1 : log_place(&logbook,game.score,logged_depth(&game));
        signed_count=0;
        initials[0]='-'; initials[1]='-'; initials[2]='-'; initials[3]=0;
        retry_write=0;
        turn_to(RESULT);
    }
}

/* Only the frame counter measures the 60 Hz wall clock of the full emulator.
   Bound catch-up after a host stall and simulate every retained substep. */
int main(int argc, char **argv){
    int silent=0;
    int watch=0;
    for (int i=0; i<argc; ++i){
        if (streq(argv[i],"--selftest")){
            char *error=prove_table();
            if (!error) error=prove_plates();
            if (error){ puts("*** hadal: "); puts(error); puts("\n"); return 1; }
            puts("*** hadal: four-deck recovery, aimed shots, route choice, tilt and multiball passed\n");
            return 0;
        }
        if (streq(argv[i],"--silent")) silent=1;
        if (streq(argv[i],"--watch")) watch=1;
    }
    if (!vga_ticks()){
        puts("hadal: VGA frame counter stopped. Start the emulator with --vga or --headless.\n");
        return 1;
    }
    log_load(&logbook,LOG_PATH);
    terminal_input=fd_bytes_available(STDIN)>=0 && fd_bytes_available(STDOUT)>=0;
    if (terminal_input){
        puts("\x1b[2J\x1b[?25l");
        if (set_keyboard_raw(1)<0){
            set_keyboard_raw(0);
            puts("\x1b[?25hhadal: terminal did not acknowledge raw keyboard mode. Relaunch from the shell.\n");
            return 1;
        }
    }
    char *display_error=video_open();
    if (display_error){
        if (terminal_input){ set_keyboard_raw(0); puts("\x1b[?25h"); }
        puts("hadal: "); puts(display_error); puts("\n");
        return 1;
    }
    if (!silent) sound_enable(1);
    if (watch) start_game(1);
    else turn_to(HOME);
    present();
    unsigned last=get_vga_frame_counter();
    while (running){
        poll_keys();
        if (!running) break;
        unsigned now=get_vga_frame_counter();
        unsigned frames=now-last;
        if (!frames){ sleep(1); continue; }
        last=now;
        if (frames>4) frames=4;
        for (unsigned i=0; i<frames; ++i) tick();
        if (page==HOME) home_lights(clock_face);
        else if (page==TABLE) draw_table(&game);
        present();
        sound_pump();
    }
    sound_enable(0);
    video_close();
    if (terminal_input){ set_keyboard_raw(0); puts("\x1b[?25h"); }
    return 0;
}
