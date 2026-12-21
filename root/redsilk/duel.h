#ifndef SILK_DUEL_H
#define SILK_DUEL_H

/* One tick per VGA frame. All fighter positions are in native, integer pixels.
   No kernel or display dependencies belong in the deterministic simulation. */
#define STAGES 5
#define FIGHTERS 6
#define RATE 60
#define EDGE 202
#define PAN_LIMIT 148  /* Keep at least 54 pixels of the bank beyond the center. */
#define SEPARATION 240
#define FULL 12
#define CUT_REACH 79
#define FINISH 100

/* Direction and cut are levels. The other four commands are rising edges. */
#define LEFT 1
#define RIGHT 2
#define JUMP 4
#define CUT 8
#define GUARD 16
#define STEP 32
#define ART 64

/* Mask indices also select their home arena and melody. */
enum Mask { HERON, STAG, FOX, MONK, EMPRESS };
/* Actions hold for a number of simulation ticks, excluding hit stop. */
enum Action { READY, SWING, DEFLECT, DASH, BURST, HURT, BROKEN, FALL };
/* Only the low attack ignores guard. A cast releases a reflectable blade. */
enum Attack { SLASH, RISE, CRUSH, LOW, CAST };
/* Independent sounds can start on a single tick, including during a trade. */
enum Cue { PICK, GONG, STEEL, DRAW, BLOW, RING, WHOOSH, WIND, THUNDER, CRACK, BELL, PLUCK, FLUTE, DRUM, RIM, BASS, HAT, BOWL };
#define CUES PLUCK
/* The last contact persists through hit stop for the sparks and camera. */
enum Impact { NONE, HIT, PARRY, BLOCK, FINISHER, REFLECT, CLASH };

/* Each actor owns its command buffer, animation time and combat statistics.
   A negative swing age winds up. Zero is the first active tick. */
struct Actor {
    int skin; int x; int y; int face; int dx; int vy; int walk;
    int hp; int max_hp; int silk; int action; int age; int duration;
    int move; int wind; int struck; int combo; int chain; int cool; int lock; int dodge;
    int queued; int buffer; int hurt; int hits; int guards; int jumps; int arts;
};

/* The victim changes when the blade is turned. Height is measured above water. */
struct Bolt {
    int live; int x; int y; int dx; int owner; int returning;
};

/* A complete replay frame. Only explicitly latched effects are passed to the
   presentation code. Rewinding restores the opponent's pattern and RNG too. */
struct Duel {
    struct Actor a[2];
    struct Bolt blade;
    int stage; int hard; int versus; int lesson;
    int tick; int stop; int result; int ending; int camera;
    int pattern; int wait; int follow; int enrage; int warning;
    int blink; int departure; int quake;
    int effect; int ex; int ey; int life; int sound;
    unsigned rng;
};

int distance(int x, int y);
int between(int x, int lo, int hi);
void start_duel(struct Duel *d, int stage, int hard, int versus);
void fight(struct Duel *d, int p1, int p2);
int swordsman(struct Duel *d);
int signal_time(struct Duel *d);
int incoming(struct Duel *d);
int posture(struct Actor *a);
int grade(struct Duel *d);
int lesson_key(struct Duel *d);
void begin_lesson(struct Duel *d, int chapter);

#endif
