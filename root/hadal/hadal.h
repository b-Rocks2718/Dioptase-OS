#ifndef HADAL_H
#define HADAL_H

/* The glass is drawn at native pixel scale on complete user-mapped rows. */
#define GLASS_W 320
#define GLASS_H 236
#define UNIT 256
#define BALL_RADIUS 3
#define BALLS 3
#define POPS 3
#define FLIP_POSES 13
#define FLIP_STEPS (FLIP_POSES - 1)
#define LEFT_PIVOT 52
#define RIGHT_PIVOT 132
#define PIVOT_Y 202
#define SHOOT_X 186
#define SHOOT_Y 209
#define POOL_X 90
#define POOL_Y 49
#define POOL_RADIUS 9
#define VAULT_X 92
#define VAULT_Y 72
#define KEYS 3
#define OPEN_SEALS 7
#define SCORE_LIMIT 9999999
#define SAVE_TICKS 480

/* Each profile has a distinct rubber response and a matching finish on the print. */
enum Material { STEEL, WIRE, SLING, PORT, STARBOARD, RETURN_LEFT, RETURN_RIGHT };

/* Endpoints are the centerline of a rail, in playfield pixels. */
struct Rail {
    int material;
    int ax;
    int ay;
    int bx;
    int by;
};

/* A fixed pop cap carries its own collision radius. */
struct Pop {
    int x;
    int y;
    int radius;
};

extern const struct Pop pops[POPS];
extern const struct Pop deep_pops[POPS];
extern const int flip_dx[FLIP_POSES];
extern const int flip_dy[FLIP_POSES];

/* The ball can wait at the spring, roll freely, or sit in the moon pool. */
enum BallState { EMPTY, READY, ROLLING, LOCKED };

/* Positions and velocities use eight fractional bits, with velocity per 60 Hz tick. */
struct Ball {
    int state;
    int x;
    int y;
    int vx;
    int vy;
    int cooldown;
    int skill;
};

/* An order stays punched on the dive card across drains. */
enum Order { SOUNDINGS, VENTS, MOON_POOL, PEARL, SALVAGED };

/* Lamps, bell cues and the telegraph announce the same mechanical events. */
enum Notice {
    QUIET, LAUNCH, SKILL, PING, VENT_HIT, ORDER_UP, LOCK_BALL,
    MULTIBALL, JACKPOT, BALL_SAVED, BALL_LOST, SHOVE, TILT_WARN, TILTED, KEY_STRIKE, IRIS_OPEN
};

/* One cabinet tick consumes held controls plus a latched plunger release and nudge. */
struct Controls {
    int left;
    int right;
    int pull;
    int release;
    int nudge;
};

/* An orbiting lock has a moving contact surface until its key is struck. */
struct Seal {
    int x;
    int y;
    int vx;
    int vy;
    int flash;
};

/* All mutable table state belongs to one user process and one fixed-step clock. */
struct Game {
    struct Ball ball[BALLS];
    struct Seal seals[KEYS];
    int open_seals;
    int flip[2];
    int pop_light[POPS];
    int sling_light[2];
    int vent_light[2];
    int stage;
    int pings;
    int vents;
    int score;
    int number;
    int charge;
    int saver;
    int cap_time;
    int notice;
    int notice_time;
    int sound;
    int sound_pitch;
    int skill_lane;
    int kick_side;
    int stress;
    int tilt;
    int served;
    int finish;
    int over;
    int watch;
    int clock;
    int bot_hold[2];
    int plunges;
};

void new_dive(struct Game *g, int watch);
void table_tick(struct Game *g, struct Controls *keys);
void autopilot(struct Game *g, struct Controls *keys);
int dive_depth(struct Game *g);

#endif
