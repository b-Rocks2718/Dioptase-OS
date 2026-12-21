/*
 * RED SILK console-only boot. On this disposable volume only, tear the
 * second of two writes and check that the first record is still usable.
 * Execute the shipping ELF with its normal data file to test guest code
 * generation without ever mapping a display or requesting audio.
 */
#include "../../../root/crt/sys.h"
#include "../../../root/crt/print.h"
#include "../../../root/crt/string.h"
#include "../../../root/redsilk/game.h"

/* Test both difficulty rows, truncation recovery and retry of a damaged slot. */
static char *journal(void) {
    struct Game g;
    memset(&g,0,sizeof(g));
    g.book.petals[0][0]=2;
    g.book.best[0][0]=711;
    if (!store_record(&g)) return "could not create the Story record";
    g.book.petals[1][4]=3;
    if (!store_record(&g)) return "could not add the Master record";
    memset(&g,0,sizeof(g));
    read_record(&g);
    if (g.book.best[0][0]!=711 || g.book.petals[1][4]!=3)
        return "reopening lost a saved time or petal";
    int fd=open_existing("/redsilk/knots.sav");
    if (fd<0 || truncate(fd,2*sizeof(struct Record)-1)<0 || close(fd)<0)
        return "failed to truncate the last byte of the new slot";
    memset(&g,0,sizeof(g));
    read_record(&g);
    if (!g.saved || g.book.petals[0][0]!=2 || g.book.petals[1][4])
        return "a torn write shadowed the intact earlier slot";
    g.book.petals[1][4]=1;
    if (!store_record(&g)) return "could not retry the torn write";
    memset(&g,0,sizeof(g));
    read_record(&g);
    if (g.book.petals[1][4]!=1) return "retry did not repair the newer slot";
    return 0;
}

/* The self-test argument is deliberately passed through the ordinary execv ABI. */
int main(void) {
    char *error=journal();
    if (error) {
        puts("***FAIL redsilk: ");
        puts(error);
        puts("\n");
        return 1;
    }
    puts("***PASS redsilk: ledger recovery\n");
    char *args[3]={"redsilk","--selftest",0};
    execv("/sbin/redsilk",2,args);
    puts("***FAIL redsilk: execv /sbin/redsilk --selftest failed\n");
    return 1;
}
