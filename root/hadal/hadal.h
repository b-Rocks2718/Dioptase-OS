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
#define HOLD_X 92
#define HOLD_Y 58
#define DOGS 3
#define ALL_DOGS ((1 << DOGS) - 1)
#define LEFT_ROOT_X 55
#define LEFT_CROWN_X 33
#define FIELD_MIRROR_X 184
#define ROOT_Y 126
#define CROWN_Y 53
#define ROOT_WIDTH 21
#define CROWN_WIDTH 18
#define HURRY_TICKS 1200
#define SIGHTS 5
#define SIGHT_FLIGHT 20
#define GRAVITY 18
#define WINCH_TICKS 60

/* Adjacent hatch material numbers also identify their individual drop solenoids. */
enum Material { STEEL, WIRE, SLING, PORT, STARBOARD, RETURN_LEFT, RETURN_RIGHT,
                DOG_PORT, DOG_MID, DOG_STARBOARD };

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

/* The common cabinet carries four removable playfields with different shot geometry. */
enum Deck { SHELF, WRECK, GARDEN, VAULT };
#define DECKS 4

/* All contacts inside the common drain, flippers and shooter belong to this plate. */
struct Layout {
    int rail_count;
    struct Rail rails[12];
    struct Pop pops[POPS];
};

extern const struct Layout layouts[DECKS];
extern const int flip_dx[FLIP_POSES];
extern const int flip_dy[FLIP_POSES];

/* A catch parks a ball on one powered flipper. A lock belongs to the diving bell. */
enum BallState { EMPTY, READY, ROLLING, CRADLED, LOCKED };

/* Positions and velocities use eight fractional bits, with velocity per 60 Hz tick. */
struct Ball {
    int state;
    int x;
    int y;
    int vx;
    int vy;
    int cooldown;
    int skill;
    int side;
    int sight;
};

/* Each order is tied to physical switches on its own deck and survives a drain. */
enum Order { SOUNDINGS, VENTS, MOON_POOL, HATCHES, CARGO_HOLD, CURRENTS, PEARL, SALVAGED };

/* Cargo stamps persist across decks even after the ship's bell spends its rescue. */
enum Cargo { SHIP_BELL=1, GLASS_LENS=2 };

/* Lamps, bell cues and the telegraph announce the same mechanical events. */
enum Notice {
    QUIET, LAUNCH, SKILL, PING, VENT_HIT, ORDER_UP, LOCK_BALL,
    MULTIBALL, JACKPOT, BALL_SAVED, BALL_LOST, SHOVE, TILT_WARN, TILTED, KEY_STRIKE, IRIS_OPEN,
    DOG_DOWN, SWEEP_HIT, HATCH_OPEN, FLOW_LIT, BLOOM, BELL_ABOARD, LENS_ABOARD, BELL_RESCUE,
    ADD_BALL, CAUGHT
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
    int pressed[2];
    int pop_light[POPS];
    int sling_light[2];
    int vent_light[2];
    int deck;
    int stage;
    int bells;
    int vents;
    int dogs;
    int hurry;
    int flowers;
    int flow_side;
    int flow_time;
    int link_time;
    int cargo;
    int bell_save;
    int relief_used;
    int paid;
    int score;
    int number;
    int charge;
    int saver;
    int cap_time;
    int chart_time;
    int choice;
    int notice;
    int notice_time;
    int sound;
    int sound_pitch;
    int skill_lane;
    int skill_hits;  /* One bit per rollover actually awarded on the current playfield. */
    int kick_side;
    int stress;
    int tilt;
    int served;
    int finish;
    int over;
    int watch;
    int practice;
    int clock;
    int bot_hold[2];
    int plunges;
};

void new_dive(struct Game *g, int watch);
void practice_deck(struct Game *g, int deck);
void table_tick(struct Game *g, struct Controls *keys);
void autopilot(struct Game *g, struct Controls *keys);
int dive_depth(struct Game *g);
int logged_depth(struct Game *g);
int route_deck(struct Game *g, int choice);
int jackpot_value(struct Game *g);
int cargo_value(struct Game *g);
int sweep_dog(struct Game *g);
int current_x(int side, int y);
void turn_vault_wheel(struct Game *g);
int sight_x(struct Game *g, int sight);
int sight_y(struct Game *g);
void award(struct Game *g, int value);
void announce(struct Game *g, int event, int duration);
void rack(struct Game *g, struct Ball *ball, int new_serve);
void hatch_hit(struct Game *g, int dog);
void site_switches(struct Game *g, struct Ball *b, int old_y);
void pump_current(struct Game *g, struct Ball *b, struct Controls *k);
void travel_tick(struct Game *g, struct Controls *k);
void secure_ball(struct Game *g, struct Ball *b, int x, int y, int event);
void relief_bank(struct Game *g, int side);

#endif
