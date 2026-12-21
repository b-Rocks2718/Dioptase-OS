/*
 * Boot a disposable ext2 volume, sign consecutive dive cards, damage the
 * newest slot and verify that the previous one survives. Then exec the real
 * game to run its mechanical proof on Fable's integer ISA. This init is
 * the sole user process and never opens the player's normal dive log.
 */
#include "../../../root/crt/sys.h"
#include "../../../root/crt/print.h"
#include "../../../root/crt/string.h"
#include "../../../root/hadal/cabinet.h"

/* A truncated second slot must leave both the preceding score and its initials intact. */
static char *verify_records(void){
    char *path="/test-dives.log";
    struct Log log;
    log_load(&log,path);
    if (log.slot!=-1) return "fixture score volume was not empty at boot";
    struct Entry first={"RAY",2400,650,0};
    struct Entry second={"EEL",32000,6800,1};
    if (!log_save(&log,path,&first) || !log_save(&log,path,&second))
        return "could not write both generations to /test-dives.log";
    if (!log_load(&log,path) || log.ranks[0].score!=32000 ||
        !log.ranks[0].pearl || !streq(log.ranks[1].name,"RAY"))
        return "reopened dive log lost rank order, signature or pearl stamp";
    int fd=open_existing(path);
    if (fd<0) return "lookup of the signed fixture file failed";
    int size=seek(fd,0,SEEK_END);
    if (size<1 || truncate(fd,size-1)<0 || close(fd)<0)
        return "could not cut the final byte of the newer fixture card";
    if (!log_load(&log,path) || log.ranks[0].score!=2400 || !streq(log.ranks[0].name,"RAY"))
        return "torn score-card write concealed the preceding intact dive";
    if (!log_save(&log,path,&second) || !log_load(&log,path) || !streq(log.ranks[0].name,"EEL"))
        return "retry after a torn score-card write failed to restore first place";
    return 0;
}

/* The production binary runs under the ordinary loader with an explicit noninteractive argument. */
int main(void){
    char *error=verify_records();
    if (error){ puts("*** hadal log: "); puts(error); puts("\n"); return 1; }
    puts("*** hadal: signed dive log survived reopen, torn write and retry\n");
    char *args[3]={"hadal","--selftest",0};
    execv("/sbin/hadal",2,args);
    puts("*** hadal: exec /sbin/hadal --selftest failed\n");
    return 1;
}
