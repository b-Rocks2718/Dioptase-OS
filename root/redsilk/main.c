/* RED SILK runs as one foreground user process. All kernel transitions use
   the Dioptase CRT (trap code r1, arguments r2-r8, failure cause r2 on
   return). The processor saves PC/flags, changes to kernel mode and masks
   interrupts on entry. The kernel restores user mode and its interrupt
   state before returning here. No process, thread or TLS is created. */
#include "../crt/sys.h"
#include "../crt/terminal.h"
#include "../crt/print.h"
#include "../crt/string.h"
#include "game.h"
#include "video.h"
#include "music.h"
#include "atlas.h"

#define STALL_JIFFIES 3000  /* The OS configures the PIT for 3000 ticks/s. */
#define FILE_PAGE 4096      /* Dioptase user page in docs/ISA.md. */
#define MAX_CATCHUP 4       /* Prefer slow motion to skipping a whole parry. */
static struct Game game;

/* The VME retains the regular file independently after close (docs/vmem.md). */
static int mount_art(void) {
    int fd=open_existing("/redsilk/silk.dat");
    if (fd<0) return 0;
    if (seek(fd,0,SEEK_END)!=ATLAS_SIZE) {
        close(fd);
        return 0;
    }
    atlas=mmap(ATLAS_SIZE,fd,0,MMAP_READ);
    close(fd);
    if (atlas==(unsigned char *)-1) return 0;
    score_init(atlas);
    return 1;
}

/* Fault in one byte of each page before enabling sound. Present progress
   every few pages, after the cover itself is resident. The terminal already
   forwards raw events, so an early Enter will be ready in the first poll. */
static void load_cover(void) {
    volatile unsigned char *p=atlas;
    for (int i=0;i<ATLAS_SIZE;i+=FILE_PAGE) {
        (void)p[i];
        if (i>=HORIZONS && (i/FILE_PAGE)%16==0) {
            cover(i/FILE_PAGE/3);
            text(16,148,"UNBINDING MASKS",IVORY);
            rect(16,167,99,2,INDIGO);
            rect(16,167,99*i/ATLAS_SIZE,2,RED);
            diamond(16+99*i/ATLAS_SIZE,168,3,GOLD);
            text(16,211,"GPT-6.3 Astra",PALE);
            present();
        }
    }
}

/* Raw records from the synchronized terminal pipe are two bytes each.
   Read only complete records, even if the terminal is halfway through a write. */
static int input(void) {
    unsigned char batch[64];
    int n=fd_bytes_available(STDIN);
    if (n<0) return 0;
    if (n>(int)sizeof(batch)) n=sizeof(batch);
    n-=n%TERMINAL_RAW_RECORD_BYTES;
    if (!n) return 1;
    if (read(STDIN,batch,n)!=n) return 0;
    for (int j=0;j<n;j+=TERMINAL_RAW_RECORD_BYTES)
        key(&game,batch[j],batch[j+1]==TERMINAL_RAW_RELEASE);
    return 1;
}

/* Headless scripts still have a 60 Hz VGA clock. A serial-only boot does not. */
static int clock_ready(void) {
    unsigned start=get_current_jiffies();
    unsigned f=get_vga_frame_counter();
    while (get_vga_frame_counter()==f) {
        if (get_current_jiffies()-start>=STALL_JIFFIES) return 0;
        sleep(1);
    }
    return 1;
}

/* Timing uses unsigned frame deltas, including wraparound. Sleep only gives
   the scheduler a chance to run the terminal between display deadlines. */
static int session(int watch, int silent) {
    if (!video_init()) return 0;
    load_cover();
    open_game(&game);
    game.muted=silent;
    game.pending=1;
    if (watch) enter_stage(&game,WATCH,0);
    unsigned last=get_vga_frame_counter();
    unsigned sample=last;
    int renders=0;
    while (game.running) {
        unsigned now=get_vga_frame_counter();
        unsigned steps=now-last;
        if (!steps) { sleep(1); continue; }
        last=now;
        if (!input()) return 0;
        if (game.pending) {
            game.pending=0;
            game.audio_error=!sound_on(!game.muted) && !game.muted;
            if (game.audio_error) game.muted=1;
        }
        if (steps>MAX_CATCHUP) steps=MAX_CATCHUP;
        while (steps--) update(&game);
        if (!game.muted && !sound_pump(0)) {
            game.muted=1;
            game.audio_error=1;
        }
        draw(&game);
        present();
        renders++;
        if (now-sample>=RATE) {
            game.fps=renders*RATE/(now-sample);
            sample=now;
            renders=0;
        }
    }
    return 1;
}

/* A self-test runs before acquiring keyboard, VGA or audio devices so it
   also works as the console-only fixture's /sbin/init replacement. */
int main(int argc, char **argv) {
    int watch=0;
    int silent=0;
    int check=0;
    for (int i=1;i<argc;i++) {
        if (streq(argv[i],"--watch")) watch=1;
        else if (streq(argv[i],"--silent")) silent=1;
        else if (streq(argv[i],"--selftest")) check=1;
        else {
            puts("redsilk [--watch] [--silent] [--selftest]\n");
            return 1;
        }
    }
    if (!mount_art()) {
        puts("redsilk: cannot map /redsilk/silk.dat. Rebuild the root image with the matching artwork.\n");
        return 1;
    }
    if (check) return verify();
    if (!clock_ready()) {
        puts("redsilk: VGA frame counter stopped. Start the emulator with --vga.\n");
        return 1;
    }
    if (set_keyboard_raw(1)<0) {
        puts("redsilk: keyboard sync failed. Run from the Dioptase shell.\n");
        return 1;
    }
    int ok=session(watch,silent);
    sound_on(0);
    int restored=set_keyboard_raw(0)==0;
    if (!ok || !restored) {
        puts("redsilk: check the terminal input pipe and VGA mappings.\n");
        return 1;
    }
    return 0;
}
