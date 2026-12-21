#ifndef SILK_GAME_H
#define SILK_GAME_H

#include "duel.h"
#include "../crt/ps2.h"

#define TAPE 720
#define MENU_ITEMS 6
#define LESSONS 5
#define DIFFICULTIES 2

/* The introduction and ending run inside LIVE so they share the fight camera. */
enum Page { TITLE, SELECT, LIVE, PAUSE, REVIEW, RESULT, HELP, ENDING };
/* Taking control of a replay or automatic bout always changes it to PRACTICE. */
enum Mode { JOURNEY, LESSON, SINGLE, LOCAL, WATCH, PRACTICE };

/* One digit per encounter. Story and Master have independent records. */
struct Record {
    unsigned serial;
    int petals[DIFFICULTIES][STAGES];
    int best[DIFFICULTIES][STAGES];
    unsigned sum;
};

/* Foreground UI state. The tape stores only the deterministic duel, so moving
   the cursor cannot roll back awarded grades, settings or keyboard edges. */
struct Game {
    struct Duel d;
    struct Record book;
    int page; int mode; int last; int parent; int running;
    int clock; int age; int intro; int selection; int stage; int hard;
    int buttons; int pressed; int second; int edges;
    int lesson_done; int chapter; int pending; int muted; int audio_error;
    int saved; int fresh; int fps; int show_fps;
    int first; int count; int index; int play; int travel;
};

void open_game(struct Game *g);
void enter_stage(struct Game *g, int mode, int stage);
void key(struct Game *g, int k, int up);
void update(struct Game *g);
void draw(struct Game *g);
struct Duel *inspect(struct Game *g);
void read_record(struct Game *g);
int store_record(struct Game *g);
int verify(void);
#endif
