/* User-mode ranking journal. The file holds alternate full records so a
   short write leaves the last completed grade and time intact. A fresh file
   is created only for a win. The guest shell serializes foreground games. */
#include "game.h"
#include "../crt/sys.h"
#include "../crt/string.h"

#define LEDGER "/redsilk/knots.sav"
#define SEAL 0x53494c4bu  /* Distinguish this layout from unrelated files. */

/* Visit each value explicitly. Padding and the checksum itself are excluded. */
static unsigned mark(struct Record *r) {
    unsigned v=SEAL+r->serial;
    for (int i=0;i<DIFFICULTIES;i++) for (int j=0;j<STAGES;j++) {
        v=v*33u+r->petals[i][j];
        v=v*33u+r->best[i][j];
    }
    return v;
}

/* Read the most recent complete copy, ignoring an interrupted append. */
void read_record(struct Game *g) {
    g->saved=1;
    int fd=open_existing(LEDGER);
    if (fd<0) return;
    struct Record row;
    int found=0;
    for (int i=0;i<2;i++) {
        if (read(fd,&row,sizeof(row))!=sizeof(row)) break;
        if (row.sum==mark(&row) && (!found || row.serial-g->book.serial<0x80000000u)) {
            memcpy(&g->book,&row,sizeof(row));
            found=1;
        }
    }
    close(fd);
    g->saved=found;
}

/* Commit the sequence number in memory only after the complete write.
   A retry therefore reaches the same slot and still preserves its neighbor. */
int store_record(struct Game *g) {
    int fd=open(LEDGER);
    if (fd<0) return 0;
    struct Record next;
    memcpy(&next,&g->book,sizeof(next));
    unsigned offset=(next.serial&1)*sizeof(next);
    next.serial++;
    next.sum=mark(&next);
    int ok=seek(fd,offset,SEEK_SET)==offset && write(fd,&next,sizeof(next))==sizeof(next);
    if (close(fd)<0) ok=0;
    if (ok) memcpy(&g->book,&next,sizeof(next));
    return ok;
}
