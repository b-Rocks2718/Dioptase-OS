#ifndef CABINET_H
#define CABINET_H
#include "hadal.h"

#define PLACES 5
#define LOG_PATH "/hadal/dives.log"
#define FLIP_SOUND 100

/* Initials fit three typewriter keys plus their C string terminator. */
struct Entry {
    char name[4];
    int score;
    int depth;
    int pearl;
};

/* Ranks are sorted before publication. Only the last intact disk slot is current. */
struct Log {
    struct Entry ranks[PLACES];
    unsigned sequence;
    int slot;
    int damaged;
};

/* These sheets either cover the whole glass or temporarily pause the dive underneath. */
enum Page { HOME, TABLE, PAUSE_SHEET, GUIDE, LOGBOOK, RESULT, CHART_ROOM };

int log_load(struct Log *log, char *path);
int log_place(struct Log *log, int score, int depth);
int log_save(struct Log *log, char *path, struct Entry *entry);
int sound_enable(int on);
int sound_enabled(void);
void sound_event(int event, int pitch);
void sound_pump(void);
void sound_bridge(void);
void sound_scene(int deck);
char *video_open(void);
void show_home(void);
void home_lights(int time);
void show_table(struct Game *g);
void draw_table(struct Game *g);
void show_pause(int sound_on, int practice);
void show_chart(int deck);
void show_guide(int page);
void show_log(struct Log *log);
void show_result(struct Game *g, int place, char *name, int failure);
void present(void);
char *prove_table(void);
char *prove_plates(void);
char *prove_target_lamps(const unsigned short *glass);
void video_close(void);

#endif
