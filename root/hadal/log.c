/* The cabinet keeps two complete, checksummed copies of its five-place log in one
   regular file. The foreground player is its writer. A torn write to the older
   slot leaves the last published card readable on the next boot. */
#include "../crt/sys.h"
#include "cabinet.h"

#define ENTRY_BYTES 10
#define SLOT_BYTES 62
#define PAYLOAD_BYTES 58

/* Disk integers have fixed little-endian widths independent of C structure padding. */
static unsigned get_word(unsigned char *p){
    return p[0] | ((unsigned)p[1]<<8) | ((unsigned)p[2]<<16) | ((unsigned)p[3]<<24);
}

/* Emit precisely four bytes, including a sequence counter that may wrap. */
static void put_word(unsigned char *p, unsigned n){
    for (int i = 0; i < 4; ++i) p[i] = (unsigned char)(n >> (i*8));
}

/* A slot carries an FNV-1a checksum over its format tag, sequence and score rows. */
static unsigned check(unsigned char *p){
    unsigned h = 2166136261u;
    for (int i = 0; i < PAYLOAD_BYTES; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

/* Reject malformed rows before exposing their names or numbers to the backbox. */
static int decode(unsigned char *p, struct Log *log){
    if (p[0]!='H' || p[1]!='D' || p[2]!='L' || p[3]!=1) return 0;
    if (get_word(p+PAYLOAD_BYTES) != check(p)) return 0;
    log->sequence = get_word(p+4);
    int previous = SCORE_LIMIT;
    for (int i = 0; i < PLACES; ++i){
        unsigned char *data = p+8+i*ENTRY_BYTES;
        struct Entry *e = &log->ranks[i];
        unsigned points = get_word(data+4);
        if (points > (unsigned)previous || data[3] > 1) return 0;
        e->score = points;
        previous = e->score;
        e->pearl = data[3];
        e->depth = data[8] | (data[9]<<8);
        if (e->depth > 6800 || (e->score && e->depth < 200)) return 0;
        for (int ch = 0; ch < 3; ++ch){
            int c = data[ch];
            if (e->score && (c < 'A' || c > 'Z') && c != ' ') return 0;
            e->name[ch] = c;
        }
        e->name[3] = 0;
    }
    return 1;
}

/* Missing media starts with an empty log. A damaged nonempty log is reported to the player. */
int log_load(struct Log *log, char *path){
    unsigned char *empty = (unsigned char *)log;
    for (unsigned i = 0; i < sizeof(struct Log); ++i) empty[i] = 0;
    log->slot = -1;
    int fd = open_existing(path);
    if (fd < 0) return 0;
    unsigned char data[SLOT_BYTES];
    int occupied = 0;
    for (int slot = 0; slot < 2; ++slot){
        int count = read(fd,data,SLOT_BYTES);
        if (count != 0) occupied = 1;
        if (count != SLOT_BYTES) break;
        struct Log candidate;
        if (!decode(data,&candidate)) continue;
        unsigned delta=candidate.sequence-log->sequence;
        if (log->slot >= 0 && (!delta || delta>=0x80000000u)) continue;
        for (int i = 0; i < PLACES; ++i) log->ranks[i] = candidate.ranks[i];
        log->sequence = candidate.sequence;
        log->slot = slot;
    }
    close(fd);
    log->damaged = occupied && log->slot < 0;
    return log->slot >= 0;
}

/* A tied score takes precedence only when it was earned on a deeper dive. */
int log_place(struct Log *log, int score, int depth){
    if (score <= 0) return -1;
    for (int i = 0; i < PLACES; ++i){
        struct Entry *e = &log->ranks[i];
        if (score > e->score || (score == e->score && depth > e->depth)) return i;
    }
    return -1;
}

/* Publish to the other slot only after a complete write and close. Retrying a failed
   publication leaves the in-memory ranking intact and uses the same sequence number. */
int log_save(struct Log *log, char *path, struct Entry *entry){
    int place = log_place(log,entry->score,entry->depth);
    if (place < 0) return 1;
    struct Log next = *log;
    for (int i = PLACES-1; i > place; --i) next.ranks[i] = next.ranks[i-1];
    next.ranks[place] = *entry;
    next.sequence++;
    next.slot = log->slot == 0 ? 1 : 0;
    next.damaged = 0;
    unsigned char data[SLOT_BYTES];
    data[0]='H'; data[1]='D'; data[2]='L'; data[3]=1;
    put_word(data+4,next.sequence);
    for (int i = 0; i < PLACES; ++i){
        struct Entry *e = &next.ranks[i];
        unsigned char *p = data+8+i*ENTRY_BYTES;
        for (int c = 0; c < 3; ++c) p[c]=e->name[c];
        p[3]=e->pearl;
        put_word(p+4,e->score);
        p[8]=(unsigned char)e->depth;
        p[9]=(unsigned char)(e->depth>>8);
    }
    put_word(data+PAYLOAD_BYTES,check(data));
    int fd = open(path);
    if (fd < 0) return 0;
    int offset = next.slot*SLOT_BYTES;
    int written = -1;
    if (seek(fd,offset,SEEK_SET) == offset) written = write(fd,data,SLOT_BYTES);
    int closed = close(fd);
    if (written != SLOT_BYTES || closed < 0) return 0;
    *log = next;
    return 1;
}
