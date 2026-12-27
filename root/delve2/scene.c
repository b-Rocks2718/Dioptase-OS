/* Silent scenes: twelve memories told in pale light without words (story.md).
 *
 * When BEFORE lands near a scene mark (or a region calls scene_begin directly),
 * pale translucent figures act out what happened there once, for 14 to 24 seconds.
 * The player can walk freely among them while the surrounding light softens into
 * cold twilight; the last gesture of each scene lingers a moment after the rest.
 *
 * All choreography lives in flat static tables (no global pointer initializers,
 * no large stack locals) so the same file builds cleanly with both bcc and gcc.
 * Local coordinates are in centimetres relative to the scene origin (x along yaw,
 * y to the left, z up) and yaw is in degrees added to the scene's heading. */
#include "game.h"
#include "figures.h"

#define SCENE_COUNT 12
#define SCENE_SLOTS 13
#define ACTORS_MAX 9                 /* hard figure budget per scene */

/* Ghost tint packed as a luxel (FIELD_R/G/B in figure.c, 0..511 per channel).
 * Tuned below additive clipping so translucent folds and limbs stay readable. */
#define LUXEL(r, g, b) ((unsigned)(r) << 1 | (unsigned)(g) << 11 | (unsigned)(b) << 21)
#define TINT_PALE 0                  /* silvery-cyan memory */
#define TINT_CHILD 1                 /* warmer pearl-mint for the child & key props */
#define TINT_HEART 2                 /* luminous emerald lantern / crystal heart */
#define TINT_SUN 3                   /* radiant green-gold sun before it falls */

static unsigned tint_table[4] = {
  LUXEL(185, 305, 395),
  LUXEL(260, 335, 315),
  LUXEL(95, 410, 200),
  LUXEL(340, 400, 145)
};

/* Motion modifiers on a keyframe segment [k, k + 1]. */
#define KF_NONE 0
#define KF_ARC 1                     /* add a parabolic lift of +135 cm mid-segment */
#define KF_SWING 2                   /* gentle pendulum oscillation along local x/z */
#define KF_HIDE 4                    /* actor is unseen between this key and the next */
#define KF_BURST 8                   /* shatter into pale triangles from this key on */
#define KF_HOLD 16                   /* clamp anim tick at `cap` to hold a peak pose */

/* One waypoint of an actor or prop. */
struct SceneKey {
  short tick;
  short x;                           /* cm from scene origin along yaw */
  short y;                           /* cm to the left of yaw */
  short z;                           /* cm up from scene floor */
  short yaw;                         /* degrees added to scene yaw */
  unsigned char anim;
  unsigned char rate;                /* 16 = normal speed, 0 = hold first pose */
  unsigned char flags;               /* KF_* */
  unsigned char cap;                 /* max anim tick when KF_HOLD is set */
};

/* One figure or prop inside a scene, indexing a contiguous span of keys[]. */
struct SceneActor {
  unsigned char scene;               /* 1..12 */
  unsigned char fig;                 /* FIG_* */
  unsigned char tint;                /* TINT_* */
  unsigned char spare;
  short scale;                       /* 256 as made */
  short first;                       /* index in keys[] */
  short count;                       /* number of keys */
  short fade_in;                     /* ticks to appear */
  short fade_out;                    /* ticks to fade at end */
  short linger;                      /* extra ticks past its last key before fading */
};

/* One glowing sign drawn progressively during a scene. */
struct SceneSign {
  unsigned char scene;
  unsigned char sign;                /* SIGN_* */
  unsigned char who;                 /* WHO_* for stroke audio */
  unsigned char play_audio;          /* 1 = play soft stroke notes as strokes appear */
  short start;
  short end;
  short stroke_ticks;                /* ticks per stroke (0 = full immediately) */
  short max_shown;                   /* cap on shown (256 per stroke; 384 = half of 3-stroke) */
  short x;
  short y;
  short z;
  short yaw;                         /* wall-facing direction in degrees from scene yaw */
  short size;                        /* half-size in cm */
  short colour;                      /* 0x0BGR override, or 0 for g_sign[sign].colour */
};

/* One moving or stationary pale light inside a scene. */
struct SceneGlim {
  unsigned char scene;
  short actor;                       /* index within the scene's actors (0..8), or -1 fixed */
  short start;
  short end;
  short x;                           /* fixed cm, or offset from actor */
  short y;
  short z;
  short radius;                      /* cm */
  short r;
  short g;
  short b;
};

/* One quiet sound cue, heard as if from another room. */
#define CUE_SFX 0
#define CUE_STROKE 1
#define CUE_CALL 2
#define CUE_RING 3                   /* visual pale ring burst */
struct SceneCue {
  unsigned char scene;
  unsigned char kind;                /* CUE_* */
  short tick;
  short a;                           /* SFX_*, WHO_*, CALL_*, or colour for CUE_RING */
  short b;                           /* loudness (0..255), STROKE_*, or size for CUE_RING */
  short x;
  short y;
  short z;
};

/* Per-scene duration (main fade-out finishes at dur; lingering actors may extend to end). */
static short scene_dur[SCENE_SLOTS] = {
  0,
  900,  /* 1: Mine, canteen (15 s + linger) */
  840,  /* 2: Mine, gate (14 s + linger) */
  860,  /* 3: Halls, choir (14.3 s + linger) */
  1060, /* 4: Halls, seal (17.7 s + linger) */
  900,  /* 5: Sea, ship bow (15 s + linger) */
  900,  /* 6: Wood, swing (15 s + linger) */
  1080, /* 7: Wood, clearing (18 s + linger) */
  840,  /* 8: House, tea party (14 s + linger) */
  1340, /* 9: House, hall of making (22.3 s + linger) */
  1140, /* 10: House, landing (19 s + linger) */
  1300, /* 11: Small place, evening game (21.7 s + linger) */
  1020  /* 12: Small place, the coat (17 s + linger) */
};

/* =========================================================================
 * KEYFRAME TABLE (grouped cleanly by scene 1..12)
 * ========================================================================= */

static struct SceneKey keys[] = {
  /* ---- Scene 1: Mine, canteen (0..29) ---- */
  /* 0..2: Miner A runs away north */
  {  0, -280, -140,   0,   10, MINER_RUN,   18, KF_NONE, 0},
  {170,  330,  -95,   0,   10, MINER_RUN,   18, KF_NONE, 0},
  {220,  370,  -95,   0,   10, MINER_RUN,   18, KF_HIDE, 0},
  /* 3..6: Miner B pauses, glances back, runs north */
  {  0, -220,   95,   0,  -15, MINER_RUN,   16, KF_NONE, 0},
  { 95,   40,  -20,   0,  160, MINER_STAND, 12, KF_NONE, 0},
  {145,   40,  -20,   0,    5, MINER_RUN,   18, KF_NONE, 0},
  {280,  370,  -90,   0,    5, MINER_RUN,   18, KF_HIDE, 0},
  /* 7..13: Miner C stays, throws wheel, greets dog, is pulled away north */
  {  0, -130,  -75,   0,  160, MINER_STAND, 12, KF_NONE, 0},
  {160, -130,  -75,   0,   25, MINER_THROW, 16, KF_NONE, 0},
  {225, -130,  -75,   0,   25, MINER_STAND, 12, KF_NONE, 0},
  {520, -130,  -75,   0,   35, MINER_KNEEL, 14, KF_NONE, 0},
  {625, -130,  -75,   0,   20, MINER_STAND, 14, KF_NONE, 0},
  {700, -110,  -85,   0,   15, MINER_WALK,  18, KF_NONE, 0},
  {870,  340,  -95,   0,   10, MINER_WALK,  18, KF_NONE, 0},
  /* 14..17: Miner D returns from north, grabs Miner C, pulls him out */
  {560,  340, -100,   0,  180, MINER_RUN,   18, KF_NONE, 0},
  {655,  -70, -115,   0,  195, MINER_PULL,  16, KF_NONE, 0},
  {710,  -70, -115,   0,   10, MINER_WALK,  18, KF_NONE, 0},
  {875,  370,  -95,   0,   10, MINER_WALK,  18, KF_NONE, 0},
  /* 18..24: Five-legged Dog trots in, chases wheel, brings it back, sits alone */
  { 40, -340,   45,   0,   15, DOG_WALK,    16, KF_NONE, 0},
  {155, -210,   25,   0,   10, DOG_STAND,   14, KF_NONE, 0},
  {210, -210,   25,   0,   10, DOG_RUN,     20, KF_NONE, 0},
  {355,  175,   65,   0,  185, DOG_BRING,   16, KF_NONE, 0},
  {515, -150,  -15,   0,  -55, DOG_SIT,     12, KF_NONE, 0},
  {720, -150,  -15,   0,    5, DOG_SIT,     10, KF_NONE, 0},
  {900, -150,  -15,   0,    5, DOG_SIT,     10, KF_NONE, 0},
  /* 25..29: Wheel thrown in an arc, lands, carried back in dog's mouth, lies still */
  {  0, -115,  -60,  85,   25, WHEEL_REST,   0, KF_NONE, 0},
  {185, -115,  -60,  95,   25, WHEEL_ROLL,  24, KF_ARC,  0},
  {275,  185,   65,   0,   25, WHEEL_REST,   0, KF_NONE, 0},
  {365,  165,   60,  45,  185, WHEEL_REST,   0, KF_NONE, 0},
  {515, -155,  -28,   0,  185, WHEEL_REST,   0, KF_NONE, 0},

  /* ---- Scene 2: Mine, gate (30..41) ---- */
  /* 30..36: Young Delver walks toward gate, turns back to child, raises arm, leaves */
  {  0,  150,  -50,   0,  180, DELVER_WALK,  14, KF_NONE, 0},
  {220, -150,  -50,   0,  180, DELVER_STAND, 12, KF_NONE, 0},
  {300, -150,  -50,   0,    0, DELVER_STAND, 12, KF_NONE, 0},
  {450, -150,  -50,   0,    0, DELVER_WAVE,  14, KF_HOLD, 26},
  {600, -150,  -50,   0,  180, DELVER_STAND, 12, KF_NONE, 0},
  {650, -150,  -50,   0,  180, DELVER_WALK,  14, KF_NONE, 0},
  {840, -340,  -50,   0,  180, DELVER_WALK,  14, KF_NONE, 0},
  /* 37..41: Small child steps into view, raises one arm straight up, holds it to the end */
  { 40,  210,  -40,   0,  180, CHILD_STAND,  12, KF_NONE, 0},
  {190,  130,  -40,   0,  180, CHILD_WALK,   14, KF_NONE, 0},
  {290,  120,  -40,   0,  180, CHILD_STAND,  12, KF_NONE, 0},
  {350,  120,  -40,   0,  180, CHILD_WAVE,   14, KF_HOLD, 26},
  {840,  120,  -40,   0,  180, CHILD_WAVE,   14, KF_HOLD, 26},

  /* ---- Scene 3: Halls, choir (42..51) ---- */
  /* 42..46: Monk Left steps in, writes OPEN from left end, meets in middle, kneels */
  {  0,   50,  170,   0,  -90, MONK_WALK,    14, KF_NONE, 0},
  {120,   50,  105,   0,  -70, MONK_STAND,   12, KF_NONE, 0},
  {180,   50,  105,   0,  -70, MONK_WRITE,   14, KF_HOLD, 20},
  {560,   50,   88,   0,  -85, MONK_STAND,   12, KF_NONE, 0},
  {660,   50,   95,   0,  -85, MONK_KNEEL,   12, KF_NONE, 0},
  /* 47..51: Monk Right mirrors, writes CLOSE from right end, meets in middle, kneels */
  {  0,   50, -170,   0,   90, MONK_WALK,    14, KF_NONE, 0},
  {120,   50, -105,   0,   70, MONK_STAND,   12, KF_NONE, 0},
  {180,   50, -105,   0,   70, MONK_WRITE,   14, KF_HOLD, 20},
  {560,   50,  -88,   0,   85, MONK_STAND,   12, KF_NONE, 0},
  {660,   50,  -95,   0,   85, MONK_KNEEL,   12, KF_NONE, 0},

  /* ---- Scene 4: Halls, seal (52..84) ---- */
  /* 52..54: Ghost Seal Door stands open across the passage, slams shut at t=510 */
  {  0,  230,    0,   0,    0, DOOR_LEAF_OPEN,   48, KF_NONE, 0},
  {510,  230,    0,   0,    0, DOOR_LEAF_CLOSED,  0, KF_NONE, 0},
  {1060, 230,    0,   0,    0, DOOR_LEAF_CLOSED,  0, KF_NONE, 0},
  /* 55..66: Monk 1 pauses at quarrel, crosses threshold, turns back and knocks four times */
  {  0, -210,   75,   0,    0, MONK_WALK,    14, KF_NONE, 0},
  {160,  -20,   65,   0,  -20, MONK_STAND,   12, KF_NONE, 0},
  {280,  -20,   65,   0,    0, MONK_WALK,    15, KF_NONE, 0},
  {460,  295,   25,   0,  180, MONK_STAND,   14, KF_NONE, 0},
  {595,  275,   15,   0,  180, MONK_KNOCK,   16, KF_NONE, 0},
  {675,  275,   15,   0,  180, MONK_STAND,   12, KF_NONE, 0},
  {690,  275,   15,   0,  180, MONK_KNOCK,   16, KF_NONE, 0},
  {770,  275,   15,   0,  180, MONK_STAND,   12, KF_NONE, 0},
  {785,  275,   15,   0,  180, MONK_KNOCK,   16, KF_NONE, 0},
  {870,  275,   15,   0,  180, MONK_STAND,   12, KF_NONE, 0},
  {890,  275,   15,   0,  180, MONK_KNOCK,   16, KF_NONE, 0},
  {1060, 275,   15,   0,  180, MONK_STAND,   10, KF_NONE, 0},
  /* 67..70: Monk 2 walks past down the stair into the dark beyond */
  {  0, -240,  -75,   0,    5, MONK_WALK,    14, KF_NONE, 0},
  {180,  -40,  -55,   0,   15, MONK_STAND,   12, KF_NONE, 0},
  {290,  -40,  -55,   0,    5, MONK_WALK,    15, KF_NONE, 0},
  {540,  340,  -40,   0,    0, MONK_WALK,    14, KF_HIDE, 0},
  /* 71..74: Pale lantern carried by Monk 2 into the stair */
  {  0, -220,  -55, 105,    0, LANTERN_ON,    0, KF_NONE, 0},
  {180,  -20,  -35, 105,    0, LANTERN_ON,    0, KF_NONE, 0},
  {290,  -20,  -35, 105,    0, LANTERN_ON,    0, KF_NONE, 0},
  {540,  355,  -20, 105,    0, LANTERN_ON,    0, KF_HIDE, 0},
  /* 75..79: Monk 3 (quarrel -> rushes to shut door -> kneels saying CLOSE) */
  {  0,   55,  165,   0, -135, MONK_STAND,   12, KF_NONE, 0},
  {150,   55,  165,   0, -145, MONK_POINT,   16, KF_HOLD, 14},
  {350,  105,  135,   0,  -20, MONK_RUN,     18, KF_NONE, 0},
  {480,  165,  105,   0,  -15, MONK_SHUT_DOOR, 16, KF_HOLD, 15},
  {620,  110,  125,   0,    0, MONK_KNEEL,   12, KF_NONE, 0},
  /* 80..84: Monk 4 (mirrors Monk 3 on right side) */
  {  0,   55, -165,   0,  135, MONK_STAND,   12, KF_NONE, 0},
  {170,   55, -165,   0,  145, MONK_POINT,   16, KF_HOLD, 14},
  {360,  105, -135,   0,   20, MONK_RUN,     18, KF_NONE, 0},
  {485,  165, -105,   0,   15, MONK_SHUT_DOOR, 16, KF_HOLD, 15},
  {625,  110, -125,   0,    0, MONK_KNEEL,   12, KF_NONE, 0},

  /* ---- Scene 5: Sea, ship bow (85..106) ---- */
  /* 85..90: Child walks onto the bow, looks out, raises lantern, hops in joy */
  {  0, -110,    0,   0,    0, CHILD_WALK,   13, KF_NONE, 0},
  {170,   45,    0,   0,    0, CHILD_LOOK_UP,12, KF_HOLD, 20},
  {280,   50,    0,   0,    0, CHILD_WAVE,   14, KF_HOLD, 24},
  {520,   50,    0,   0,    0, CHILD_HOP,    16, KF_NONE, 0},
  {640,   50,    0,   0,    0, CHILD_WAVE,   14, KF_HOLD, 24},
  {900,   50,    0,   0,    0, CHILD_WAVE,   14, KF_HOLD, 24},
  /* 91..94: Her small lantern, lifted high in the bow */
  {  0,  -92,  -22,  58,    0, LANTERN_ON,    0, KF_NONE, 0},
  {170,   62,  -22,  65,    0, LANTERN_ON,    0, KF_NONE, 0},
  {300,   68,  -22, 118,    0, LANTERN_ON,    0, KF_NONE, 0},
  {900,   68,  -22, 118,    0, LANTERN_ON,    0, KF_NONE, 0},
  /* 95..98: Center stone wave rising out of the sea before the bow */
  {240,  340,    0, -240,   0, PILLAR_REST,   0, KF_NONE, 0},
  {450,  340,    0,   25,   0, PILLAR_REST,   0, KF_NONE, 0},
  {640,  340,    0,  -15,   0, PILLAR_REST,   0, KF_NONE, 0},
  {870,  340,    0, -250,   0, PILLAR_REST,   0, KF_NONE, 0},
  /* 99..102: Port stone wave rising slightly after */
  {300,  270,  190, -250,  20, PILLAR_REST,   0, KF_NONE, 0},
  {510,  270,  190,  -10,  20, PILLAR_REST,   0, KF_NONE, 0},
  {700,  270,  190,  -40,  20, PILLAR_REST,   0, KF_NONE, 0},
  {890,  270,  190, -260,  20, PILLAR_REST,   0, KF_NONE, 0},
  /* 103..106: Starboard stone wave mirroring port */
  {320,  270, -190, -250, -20, PILLAR_REST,   0, KF_NONE, 0},
  {530,  270, -190,  -10, -20, PILLAR_REST,   0, KF_NONE, 0},
  {720,  270, -190,  -40, -20, PILLAR_REST,   0, KF_NONE, 0},
  {890,  270, -190, -260, -20, PILLAR_REST,   0, KF_NONE, 0},

  /* ---- Scene 6: Wood, swing glade (107..118) ---- */
  /* 107..111: Child sits on the real swing at (38.0, 21.0, 2.7), swings higher, then waves */
  {  0,    0,  -50,  72,    0, CHILD_SWING,  12, KF_SWING, 0},
  {180,    0,  -50,  72,    0, CHILD_SWING,  16, KF_SWING, 0},
  {620,    0,  -50,  72,    0, CHILD_SWING,  14, KF_SWING, 0},
  {750,    0,  -50,   0,  175, CHILD_WAVE,   14, KF_HOLD, 26},
  {900,    0,  -50,   0,  175, CHILD_WAVE,   14, KF_HOLD, 26},
  /* 112..118: Hand-tree standing behind swing, pushing gently 3 times, then waving */
  {  0, -225,  -40,   0,    0, TREE_SWAY,    12, KF_NONE,  0},
  {155, -225,  -40,   0,    0, TREE_REACH,   14, KF_NONE,  0},
  {250, -225,  -40,   0,    0, TREE_SWAY,    12, KF_NONE,  0},
  {355, -225,  -40,   0,    0, TREE_REACH,   14, KF_NONE,  0},
  {455, -225,  -40,   0,    0, TREE_SWAY,    12, KF_NONE,  0},
  {555, -225,  -40,   0,    0, TREE_REACH,   14, KF_NONE,  0},
  {690, -225,  -40,   0,    0, TREE_WAVE,    12, KF_NONE,  0},

  /* ---- Scene 7: Wood, clearing (119..133) ---- */
  /* 119..125: The Sun hovers radiant, turns, takes blows, sinks and breaks */
  {  0,  -85,    0, 215,    0, SUN_EYE_OPENS, 14, KF_NONE,  0},
  {140,  -85,    0, 225,   45, SUN_SPIKES_OUT,14, KF_NONE,  0},
  {260,  -85,    0, 225,   90, SUN_HIT,       16, KF_NONE,  0},
  {360,  -85,    0, 210,  140, SUN_TURN,      18, KF_NONE,  0},
  {425,  -85,    0, 200,  170, SUN_HIT,       16, KF_NONE,  0},
  {475,  -85,    0, 175,  180, SUN_SINKS,     14, KF_NONE,  0},
  {590,  -85,    0,   0,  180, SUN_DEAD,       0, KF_BURST, 0},
  /* 126..133: The Delver casts, watches it fall, walks closer, sits and holds his head */
  {  0,  310,    0,   0,  180, DELVER_WALK,   15, KF_NONE,  0},
  {140,  230,    0,   0,  180, DELVER_CAST,   16, KF_NONE,  0},
  {260,  230,    0,   0,  180, DELVER_STAND,  12, KF_NONE,  0},
  {355,  220,    0,   0,  180, DELVER_CAST,   16, KF_NONE,  0},
  {460,  220,    0,   0,  180, DELVER_STAND,  12, KF_NONE,  0},
  {640,  220,    0,   0,  180, DELVER_WALK,   11, KF_NONE,  0},
  {740,  135,    0,   0,  180, DELVER_KNEEL,  12, KF_NONE,  0},
  {820,  135,    0,   0,  180, DELVER_HIDE_FACE, 10, KF_NONE, 0},

  /* ---- Scene 8: House, tea party (134..145) ---- */
  /* 134..139: Child sits in the clear bay between Guests, looks up, pushes bowl across table */
  {  0, -105,  165,  18,   90, CHILD_SIT,      10, KF_NONE, 0},
  {170, -105,  165,  18,   90, CHILD_LOOK_UP,  12, KF_HOLD, 20},
  {310, -105,  165,  18,   90, CHILD_TAKE_HAND,12, KF_HOLD, 28},
  {490, -105,  165,  18,   90, CHILD_SIT,      10, KF_NONE, 0},
  {620, -105,  165,  18,   90, CHILD_LOOK_UP,  10, KF_HOLD, 20},
  {840, -105,  165,  18,   90, CHILD_SIT,      10, KF_NONE, 0},
  /* 140..143: The hot porridge bowl pushed gently across the painted tabletop */
  {  0, -105,  248,  82,    0, BOWL_REST,       0, KF_NONE, 0},
  {335, -105,  248,  82,    0, BOWL_REST,       0, KF_NONE, 0},
  {470, -105,  330,  82,    0, BOWL_REST,       0, KF_NONE, 0},
  {840, -105,  330,  82,    0, BOWL_REST,       0, KF_NONE, 0},
  /* 144..145: Pale small chair beneath her at the table */
  {  0, -105,  165,   0,   90, CHAIR_REST,      0, KF_NONE, 0},
  {840, -105,  165,   0,   90, CHAIR_REST,      0, KF_NONE, 0},

  /* ---- Scene 9: House, hall of making (146..170) ---- */
  /* 146..148: Failed try 1 — long arms reaching blindly, dissolves */
  { 20,    0, -400,  70,   90, GOWN_SEARCH,    14, KF_NONE, 0},
  {145,    0, -400,  70,   90, GOWN_FALL,      14, KF_NONE, 0},
  {170,    0, -400,  70,   90, GOWN_FALL,       0, KF_HIDE, 0},
  /* 149..151: Failed try 2 — taller, arms wide, misses, dissolves */
  {175,    0, -400,  70,   90, GOWN_SEE,       14, KF_NONE, 0},
  {280,    0, -400,  70,   90, GOWN_MISS,      14, KF_NONE, 0},
  {310,    0, -400,  70,   90, GOWN_FALL,       0, KF_HIDE, 0},
  /* 152..154: Failed try 3 — rocks empty arms, dissolves */
  {315,    0, -400,  70,   90, GOWN_ROCK,      14, KF_NONE, 0},
  {420,    0, -400,  70,   90, GOWN_FALL,      14, KF_NONE, 0},
  {445,    0, -400,  70,   90, GOWN_FALL,       0, KF_HIDE, 0},
  /* 155..161: Mother — the last one stands there, steps gently down, kneels, offers her hand */
  {460,    0, -400,  70,   90, MOTHER_STAND,   10, KF_NONE, 0},
  {560,    0, -400,  70,   90, MOTHER_WALK,    12, KF_NONE, 0},
  {670,    0, -255,   0,   90, MOTHER_BENDS_LOOKS, 12, KF_NONE, 0},
  {820,    0, -255,   0,   90, MOTHER_KNEELS,  12, KF_NONE, 0},
  {930,    0, -255,   0,   90, MOTHER_REACH_LOW, 12, KF_HOLD, 38},
  {1210,   0, -255,   0,   90, MOTHER_HOLDS,   10, KF_NONE, 0},
  {1340,   0, -255,   0,   90, MOTHER_HOLDS,   10, KF_NONE, 0},
  /* 162..170: The Child — watches, runs joyfully, stops dead, steps back, pauses, takes her hand */
  { 40,    0,  230,   0,  -90, CHILD_STAND,    10, KF_NONE, 0},
  {490,    0,  230,   0,  -90, CHILD_LOOK_UP,  12, KF_HOLD, 20},
  {565,    0,  230,   0,  -90, CHILD_RUN,      18, KF_NONE, 0},
  {690,    0,  -20,   0,  -90, CHILD_STAND,    12, KF_NONE, 0},
  {740,    0,  -20,   0,  -90, CHILD_LOOK_UP,  10, KF_HOLD, 20},
  {830,    0,  -20,   0,  -90, CHILD_STEP_BACK,12, KF_NONE, 0},
  {920,    0,   60,   0,  -90, CHILD_STAND,    10, KF_NONE, 0},
  {1050,   0,   60,   0,  -90, CHILD_WALK,     12, KF_NONE, 0},
  {1185,   0, -115,   0,  -90, CHILD_TAKE_HAND,12, KF_HOLD, 28},

  /* ---- Scene 10: House, landing (171..188) ---- */
  /* 171..176: Mother sits asleep before the small door, wakes when it goes dark, feels about */
  {  0, -540,  520,   0,    0, MOTHER_SITS_ASLEEP, 10, KF_NONE, 0},
  {690, -540,  520,   0,    0, MOTHER_WAKES,       12, KF_NONE, 0},
  {790, -540,  520,   0,  -45, MOTHER_GETS_UP,     14, KF_NONE, 0},
  {885, -540,  520,   0, -120, MOTHER_FEELS_ABOUT, 12, KF_NONE, 0},
  {1040,-640,  380,   0, -140, MOTHER_FEELS_ABOUT, 12, KF_NONE, 0},
  {1140,-660,  360,   0,  -30, MOTHER_FEELS_ABOUT, 10, KF_NONE, 0},
  /* 177..183: Delver tiptoes past her, slips through the small door, returns with green light */
  { 20,  210,   90,   0,  165, DELVER_TIPTOE,  14, KF_NONE, 0},
  {380, -760,  290,   0,  165, DELVER_STAND,   12, KF_NONE, 0},
  {430, -830,  300,   0,  180, DELVER_WALK,    14, KF_HIDE, 0},
  {560, -830,  300,   0,  -15, DELVER_WALK,    16, KF_NONE, 0},
  {660, -580,  240,   0,  -15, DELVER_WALK,    18, KF_NONE, 0},
  {890,  260,   60,   0,  -15, DELVER_WALK,    18, KF_NONE, 0},
  {940,  340,   50,   0,  -15, DELVER_WALK,    18, KF_HIDE, 0},
  /* 184..188: The green Heart carried under the Delver's arm */
  {  0, -860,  300,  60,    0, CRYSTAL_SMALL_IDLE, 0, KF_HIDE, 0},
  {560, -805,  295,  95,    0, CRYSTAL_SMALL_IDLE, 8, KF_NONE, 0},
  {660, -555,  235,  95,    0, CRYSTAL_SMALL_IDLE, 8, KF_NONE, 0},
  {890,  285,   55,  95,    0, CRYSTAL_SMALL_IDLE, 8, KF_NONE, 0},
  {935,  350,   45,  95,    0, CRYSTAL_SMALL_IDLE, 0, KF_HIDE, 0},

  /* ---- Scene 11: Small place, the evening game (189..200, yaw=90 north at (0,0.4)) ---- */
  /* 189..198: Child sits with back to player facing north wall, plays, hops, waves, lies on bed */
  {  0,  105,   35,   0,   -5, CHILD_SIT,      10, KF_NONE, 0},
  { 60,  105,   35,   0,   -5, CHILD_DRAW,     14, KF_NONE, 0},
  {230,  105,   35,   0,  -15, CHILD_LOOK_UP,  12, KF_HOLD, 20},
  {380,  105,   35,   0,   -5, CHILD_DRAW,     14, KF_NONE, 0},
  {560,  105,   35,   0,  -10, CHILD_HOP,      16, KF_NONE, 0},
  {690,  105,   35,   0,   -5, CHILD_DRAW,     14, KF_NONE, 0},
  {890,  105,   35,   0,  -10, CHILD_LOOK_UP,  12, KF_HOLD, 20},
  {1000, 105,   35,   0,   -5, CHILD_WAVE,     14, KF_HOLD, 26},
  {1140, 215,   10,   0,    0, CHILD_WALK,     12, KF_NONE, 0},
  {1210, 265,    0,  34,   90, CHILD_LIE_DOWN, 10, KF_NONE, 0},
  /* 199..200: Her small green lantern on the stone table left of the bed (-1.14, 2.75, 0.36) */
  {  0,  235,  114,  36,    0, LANTERN_ON,      0, KF_NONE, 0},
  {1300, 235,  114,  36,    0, LANTERN_ON,      0, KF_NONE, 0},

  /* ---- Scene 12: Small place, the coat (201..215, yaw=90 north at (0,0.4)) ---- */
  /* 201..209: Delver walks in from passage, stops at bed, kneels, lays coat, takes lantern, leaves */
  {  0, -210,    0,   0,    0, DELVER_WALK,    13, KF_NONE, 0},
  {210,  125,    0,   0,    0, DELVER_STAND,   10, KF_NONE, 0},
  {350,  180,    0,   0,    0, DELVER_WALK,    11, KF_NONE, 0},
  {420,  200,    0,   0,    0, DELVER_KNEEL,   12, KF_NONE, 0},
  {510,  205,    0,   0,    0, DELVER_LAY_COAT,12, KF_HOLD, 36},
  {670,  195,   75,   0,   35, DELVER_TAKE,    12, KF_NONE, 0},
  {775,  195,   75,   0,  180, DELVER_STAND,   10, KF_NONE, 0},
  {825,  160,   55,   0,  180, DELVER_WALK,    13, KF_NONE, 0},
  {1020,-215,   15,   0,  180, DELVER_WALK,    13, KF_NONE, 0},
  /* 210..213: Green lantern on the stone table (-1.14, 2.75, 0.36), lifted and carried away */
  {  0,  235,  114,  36,    0, LANTERN_ON,      0, KF_NONE, 0},
  {695,  235,  114,  36,    0, LANTERN_ON,      0, KF_NONE, 0},
  {775,  185,   85,  95,    0, LANTERN_ON,      0, KF_NONE, 0},
  {1020,-200,   35,  95,    0, LANTERN_ON,      0, KF_NONE, 0},
  /* 214..215: The coat laid gently over the small bed at (0, 3.1, 0) (lingers last) */
  {560,  270,    0,   0,  180, BED_COAT_REST,   0, KF_NONE, 0},
  {1020, 270,    0,   0,  180, BED_COAT_REST,   0, KF_NONE, 0}
};

/* =========================================================================
 * ACTOR TABLE (at most 6 actors per scene, strictly within the 9-figure cap)
 * ========================================================================= */

static struct SceneActor actors[] = {
  /* Scene 1: Mine, canteen (6 actors; dog + wheel linger) */
  { 1, FIG_MINER,     TINT_PALE,  0, 256,   0, 3, 24, 30,   0},
  { 1, FIG_MINER,     TINT_PALE,  0, 256,   3, 4, 24, 30,   0},
  { 1, FIG_MINER,     TINT_PALE,  0, 256,   7, 7, 36, 45,   0},
  { 1, FIG_MINER,     TINT_PALE,  0, 256,  14, 4, 30, 45,   0},
  { 1, FIG_DOG,       TINT_CHILD, 0, 256,  18, 7, 36, 75, 110},
  { 1, FIG_WHEEL,     TINT_CHILD, 0, 220,  25, 5, 30, 75, 110},

  /* Scene 2: Mine, gate (2 actors; waving child lingers) */
  { 2, FIG_DELVER,    TINT_PALE,  0, 256,  30, 7, 40, 50,   0},
  { 2, FIG_CHILD,     TINT_CHILD, 0, 224,  37, 5, 40, 80, 115},

  /* Scene 3: Halls, choir (2 actors) */
  { 3, FIG_MONK,      TINT_PALE,  0, 256,  42, 5, 40, 65,  50},
  { 3, FIG_MONK,      TINT_PALE,  0, 256,  47, 5, 40, 65,  50},

  /* Scene 4: Halls, seal (6 actors; knocking monk + closed door linger) */
  { 4, FIG_DOOR_LEAF, TINT_PALE,  0, 340,  52, 3, 40, 75, 115},
  { 4, FIG_MONK,      TINT_CHILD, 0, 256,  55,12, 36, 80, 120},
  { 4, FIG_MONK,      TINT_PALE,  0, 256,  67, 4, 36, 55,   0},
  { 4, FIG_LANTERN,   TINT_HEART, 0, 160,  71, 4, 30, 55,   0},
  { 4, FIG_MONK,      TINT_PALE,  0, 256,  75, 5, 36, 60,   0},
  { 4, FIG_MONK,      TINT_PALE,  0, 256,  80, 5, 36, 60,   0},

  /* Scene 5: Sea, ship bow (5 actors; child + lantern linger) */
  { 5, FIG_CHILD,     TINT_CHILD, 0, 244,  85, 6, 40, 75, 105},
  { 5, FIG_LANTERN,   TINT_HEART, 0, 135,  91, 4, 36, 85, 125},
  { 5, FIG_PILLAR,    TINT_PALE,  0, 220,  95, 4, 45, 50,   0},
  { 5, FIG_PILLAR,    TINT_PALE,  0, 190,  99, 4, 45, 50,   0},
  { 5, FIG_PILLAR,    TINT_PALE,  0, 190, 103, 4, 45, 50,   0},

  /* Scene 6: Wood, swing glade (2 actors on the real swing; waving tree lingers) */
  { 6, FIG_CHILD,     TINT_CHILD, 0, 248, 107, 5, 40, 65,  50},
  { 6, FIG_TREE,      TINT_PALE,  0, 215, 112, 7, 45, 80, 115},

  /* Scene 7: Wood, clearing (2 actors; sitting Delver lingers in the dark) */
  { 7, FIG_SUN,       TINT_SUN,   0, 200, 119, 7, 40, 55,   0},
  { 7, FIG_DELVER,    TINT_PALE,  0, 256, 126, 8, 40, 85, 125},

  /* Scene 8: House, tea party (3 actors in the clear bay; pushed-away bowl lingers) */
  { 8, FIG_CHILD,     TINT_CHILD, 0, 248, 134, 6, 40, 65,  40},
  { 8, FIG_BOWL,      TINT_CHILD, 0, 290, 140, 4, 36, 80, 115},
  { 8, FIG_CHAIR,     TINT_PALE,  0, 236, 144, 2, 40, 60,   0},

  /* Scene 9: House, hall of making (5 actors; Mother & Child holding hands linger) */
  { 9, FIG_GOWN,      TINT_PALE,  0, 240, 146, 3, 28, 28,   0},
  { 9, FIG_GOWN,      TINT_PALE,  0, 290, 149, 3, 28, 28,   0},
  { 9, FIG_GOWN,      TINT_PALE,  0, 330, 152, 3, 28, 28,   0},
  { 9, FIG_MOTHER,    TINT_PALE,  0, 224, 155, 7, 50, 90, 135},
  { 9, FIG_CHILD,     TINT_CHILD, 0, 248, 162, 9, 45, 90, 135},

  /* Scene 10: House, landing (3 actors; Mother feeling about in the dark lingers) */
  {10, FIG_MOTHER,    TINT_PALE,  0, 256, 171, 6, 45, 90, 130},
  {10, FIG_DELVER,    TINT_PALE,  0, 256, 177, 7, 40, 45,   0},
  {10, FIG_CRYSTAL_SMALL, TINT_HEART, 0, 280, 184, 5, 20, 40, 0},

  /* Scene 11: Small place, evening game (2 actors; lantern lingers) */
  {11, FIG_CHILD,     TINT_CHILD, 0, 248, 189,10, 45, 75,  70},
  {11, FIG_LANTERN,   TINT_HEART, 0, 135, 199, 2, 40, 95, 140},

  /* Scene 12: Small place, the coat (3 actors; coat over small bed lingers) */
  {12, FIG_DELVER,    TINT_PALE,  0, 256, 201, 9, 45, 50,   0},
  {12, FIG_LANTERN,   TINT_HEART, 0, 160, 210, 4, 40, 45,   0},
  {12, FIG_BED_COAT,  TINT_CHILD, 0, 240, 214, 2, 55, 95, 140}
};
#define NUM_ACTORS ((int)(sizeof(actors) / sizeof(actors[0])))

/* =========================================================================
 * SIGNS DRAWN IN SCENES (progressive stroke drawing + shared arch in #3)
 * ========================================================================= */

static struct SceneSign signs[] = {
  /* Scene 2: pale single stroke UP (HELLO) between child and Delver */
  { 2, SIGN_HELLO, WHO_STAFF, 1, 360, 620, 32, 256,   95,  -40, 118, 180, 36, 0},
  { 2, SIGN_HELLO, WHO_STAFF, 0, 460, 650, 32, 256, -125,  -50, 155,   0, 42, 0},

  /* Scene 3: two monks write one arch from opposite ends (OPEN & CLOSE meeting at 384) */
  { 3, SIGN_OPEN,  WHO_ORDER, 1, 200, 920, 90, 384,   65,    0, 160, 180, 80, 0},
  { 3, SIGN_CLOSE, WHO_ORDER, 1, 200, 920, 90, 384,   65,    0, 160, 180, 80, 0},

  /* Scene 4: kneeling monks hold CLOSE before the shut seal */
  { 4, SIGN_CLOSE, WHO_ORDER, 1, 660,1040, 42, 768,  155,    0, 185, 180, 62, 0},

  /* Scene 11: the evening game — she draws, the deep answers the opposite on the north wall */
  {11, SIGN_LIGHT, WHO_STAFF, 1,  75, 360, 38, 512,  225,   75, 138, 180, 52, 0},
  {11, SIGN_DARK,  WHO_DEEP,  1, 190, 380, 42, 512,  225,  -75, 138, 180, 52, 0},
  {11, SIGN_OPEN,  WHO_STAFF, 1, 395, 680, 36, 768,  225,   75, 142, 180, 52, 0},
  {11, SIGN_CLOSE, WHO_DEEP,  1, 520, 700, 38, 768,  225,  -75, 142, 180, 52, 0},
  {11, SIGN_WAKE,  WHO_STAFF, 1, 705, 990, 36, 768,  225,   75, 140, 180, 52, 0},
  {11, SIGN_SLEEP, WHO_DEEP,  1, 835,1010, 38, 768,  225,  -75, 140, 180, 52, 0},
  {11, SIGN_HELLO, WHO_STAFF, 1,1015,1380, 36, 256,  218,   30, 134, 180, 48, 0}
};
#define NUM_SIGNS ((int)(sizeof(signs) / sizeof(signs[0])))

/* =========================================================================
 * PALE LIGHTS (fixed or attached to an actor such as a lantern, Sun, or Heart)
 * ========================================================================= */

static struct SceneGlim glims[] = {
  /* Scene 2: faint green glow from the Delver's staff */
  { 2, 0,   0,  840,   15,   0, 125, 420,  90, 210, 150},
  /* Scene 3: burst of gold-pale light where the two hands meet at the crown */
  { 3,-1, 460,  880,   65,   0, 185, 580, 260, 240, 170},
  /* Scene 4: lantern carried down the stair */
  { 4, 3,   0,  540,    0,   0,  35, 520, 240, 210, 120},
  /* Scene 5: child's raised lantern glowing over the stone waves */
  { 5, 1,   0, 1020,    0,   0,  20, 720, 160, 320, 220},
  /* Scene 7: blazing green-gold Sun that goes abruptly dark when it falls */
  { 7, 0,   0,  495,    0,   0,  40,1250, 220, 370, 140},
  /* Scene 8: soft warm glow over the pushed bowl */
  { 8, 1,   0,  950,    0,   0,  22, 340, 210, 240, 170},
  /* Scene 9: warm tender bloom where Mother's and Child's hands meet */
  { 9,-1,1160, 1460,    0, -175,  85, 540, 190, 290, 220},
  /* Scene 10: emerald Heart under the Delver's arm (goes dark after he leaves) */
  {10, 2, 560,  935,    0,   0,  10, 760,  80, 340, 170},
  /* Scene 11: the child's emerald lantern on the stone table + soft wall sign blooms */
  {11, 1,   0, 1430,    0,   0,  25, 420,  65, 220, 115},
  {11,-1,  75,  360,  210,  75, 138, 220,  95, 120,  80},
  {11,-1, 190,  380,  210, -75, 138, 220,  65,  80, 135},
  {11,-1, 395,  680,  210,  75, 142, 220, 110, 120,  65},
  {11,-1, 520,  700,  210, -75, 142, 220, 105,  60,  95},
  {11,-1, 705,  990,  210,  75, 140, 220,  70, 125,  95},
  {11,-1, 835, 1010,  210, -75, 140, 220,  60,  75, 135},
  {11,-1,1015, 1340,  205,  30, 134, 240,  70, 145,  95},
  /* Scene 12: lantern shining on the stone table, then carried away into the dark */
  {12, 1,   0, 1020,    0,   0,  25, 420,  65, 220, 115}
};
#define NUM_GLIMS ((int)(sizeof(glims) / sizeof(glims[0])))

/* =========================================================================
 * SOUND & RING CUES (soft, about a third of normal loudness: from another room)
 * ========================================================================= */

static struct SceneCue cues[] = {
  /* Scene 1: miners running, wheel thrown & rolling, dog barking & trotting */
  { 1, CUE_SFX,  20, SFX_STEP_WOOD,   65, -240,  -80,   0},
  { 1, CUE_SFX,  65, SFX_STEP_WOOD,   60,  -40,  -60,   0},
  { 1, CUE_SFX, 185, SFX_SIGN_SEND,   55, -120,  -65, 100},
  { 1, CUE_SFX, 265, SFX_WHEEL_ROLL,  80,  170,   60,   0},
  { 1, CUE_SFX, 290, SFX_DOG_BARK,    78,   90,   45,  40},
  { 1, CUE_SFX, 420, SFX_DOG_CLAW,    62,    0,   10,   0},
  { 1, CUE_SFX, 520, SFX_WHEEL_ROLL,  55, -155,  -28,   0},
  { 1, CUE_SFX, 660, SFX_STEP_WOOD,   62,  -90, -100,   0},

  /* Scene 2: steps at the gate, quiet hello answer */
  { 2, CUE_SFX,  80, SFX_STEP_GRAVEL, 60,    0,  -50,   0},
  { 2, CUE_SFX, 210, SFX_STEP_GRAVEL, 55,  140,  -40,   0},
  { 2, CUE_CALL,465, CALL_HELLO_ANSWER, 75,  0,  -45, 140},
  { 2, CUE_SFX, 680, SFX_STEP_GRAVEL, 55, -230,  -50,   0},

  /* Scene 3: hands meet in the middle of the arch */
  { 3, CUE_RING,470, 0xAEF,          420,   65,    0, 175},
  { 3, CUE_SFX, 470, SFX_BELL,        72,   65,    0, 175},

  /* Scene 4: footsteps, heavy door slamming shut, four distant knocks from behind it */
  { 4, CUE_SFX,  80, SFX_STEP_STONE,  60, -120,    0,   0},
  { 4, CUE_SFX, 340, SFX_STEP_STONE,  65,  110,    0,   0},
  { 4, CUE_SFX, 510, SFX_DOOR_GREAT_CLOSE, 90, 230, 0, 120},
  { 4, CUE_SFX, 610, SFX_DOOR_STONE_CLOSE, 68, 260, 0, 130},
  { 4, CUE_SFX, 705, SFX_DOOR_STONE_CLOSE, 68, 260, 0, 130},
  { 4, CUE_SFX, 800, SFX_DOOR_STONE_CLOSE, 65, 260, 0, 130},
  { 4, CUE_SFX, 905, SFX_DOOR_STONE_CLOSE, 58, 260, 0, 130},

  /* Scene 5: lantern lit, stone waves surging up out of the floor */
  { 5, CUE_SFX,  90, SFX_STEP_STONE,  55,  -30,    0,   0},
  { 5, CUE_SFX, 275, SFX_LIGHT_ON,    68,   68,  -22, 118},
  { 5, CUE_SFX, 290, SFX_BIGFISH_RISE,72,  340,    0,  20},
  { 5, CUE_SFX, 480, SFX_STEP_WATER,  62,  290,    0,  20},

  /* Scene 6: wooden tree pushing the swing three times, then waving */
  { 6, CUE_SFX, 175, SFX_TREE_SWAY,   65, -225,  -40, 140},
  { 6, CUE_SFX, 375, SFX_TREE_SWAY,   65, -225,  -40, 140},
  { 6, CUE_SFX, 575, SFX_TREE_SWAY,   62, -225,  -40, 140},
  { 6, CUE_SFX, 710, SFX_TREE_WAVE,   62, -225,  -40, 160},

  /* Scene 7: Sun radiant, two casts, Sun shatters and goes dark */
  { 7, CUE_SFX,  40, SFX_SUN_OPEN,    75,  -85,    0, 215},
  { 7, CUE_SFX, 165, SFX_SIGN_SEND,   65,  220,    0, 140},
  { 7, CUE_SFX, 245, SFX_SUN_HURT,    80,  -85,    0, 220},
  { 7, CUE_SFX, 375, SFX_SIGN_SEND,   65,  210,    0, 140},
  { 7, CUE_SFX, 425, SFX_SUN_HURT,    85,  -85,    0, 200},
  { 7, CUE_RING,480, 0x6F2,          560,  -85,    0, 180},
  { 7, CUE_SFX, 490, SFX_SUN_SET,     85,  -85,    0, 120},
  { 7, CUE_SFX, 585, SFX_ICE_SHATTER, 72,  -85,    0,  20},

  /* Scene 8: polite ceramic slide of the porridge bowl */
  { 8, CUE_SFX, 180, SFX_GUEST_SAUCER,55, -105,  420,  85},
  { 8, CUE_SFX, 345, SFX_BOWL,        68, -105,  285,  82},

  /* Scene 9: three dissolves, running steps, silence, Mother kneels, hands meet */
  { 9, CUE_SFX, 145, SFX_SIGN_DUST,   60,    0, -400, 130},
  { 9, CUE_SFX, 285, SFX_SIGN_DUST,   62,    0, -400, 150},
  { 9, CUE_SFX, 420, SFX_SIGN_DUST,   65,    0, -400, 160},
  { 9, CUE_SFX, 480, SFX_MOTHER_CLOTH,68,    0, -400, 140},
  { 9, CUE_SFX, 585, SFX_STEP_STONE,  60,    0,  150,   0},
  { 9, CUE_SFX, 635, SFX_STEP_STONE,  62,    0,   50,   0},
  { 9, CUE_SFX, 830, SFX_MOTHER_KNEEL,70,    0, -255,  60},
  { 9, CUE_SFX, 845, SFX_STEP_STONE,  48,    0,   15,   0},
  { 9, CUE_SFX,1090, SFX_STEP_STONE,  48,    0,  -55,   0},
  { 9, CUE_RING,1185,0xAEF,          360,    0, -175,  85},
  { 9, CUE_SFX,1185, SFX_LIGHT_ON,    72,    0, -175,  85},

  /* Scene 10: tiptoe across carpet, small door, light taken, Mother wakes in dark */
  {10, CUE_SFX,  80, SFX_STEP_CARPET, 55,    0,  130,   0},
  {10, CUE_SFX, 220, SFX_STEP_CARPET, 55, -360,  210,   0},
  {10, CUE_SFX, 425, SFX_DOOR_WOOD_OPEN, 65, -830, 300, 60},
  {10, CUE_SFX, 575, SFX_GLASS,       58, -780,  290,  90},
  {10, CUE_SFX, 690, SFX_DARK_OUT,    75, -540,  520, 120},
  {10, CUE_SFX, 815, SFX_MOTHER_STEP, 72, -540,  520,   0},
  {10, CUE_SFX, 920, SFX_MOTHER_CLOTH,68, -600,  440, 120},

  /* Scene 11: gentle distant echo answering her HELLO */
  {11, CUE_CALL,1075,CALL_HELLO_ANSWER, 72, 215,   0, 135},

  /* Scene 12: footsteps, coat laid softly, lantern taken, departing steps */
  {12, CUE_SFX,  75, SFX_STEP_GRAVEL, 55,  -80,    0,   0},
  {12, CUE_SFX, 535, SFX_GOWN_CLOTH,  68,  240,    0,  70},
  {12, CUE_SFX, 695, SFX_GLASS,       60,  235,  114,  60},
  {12, CUE_SFX, 735, SFX_DARK_OUT,    70,  235,  114,  80},
  {12, CUE_SFX, 865, SFX_STEP_GRAVEL, 52,   50,   35,   0}
};
#define NUM_CUES ((int)(sizeof(cues) / sizeof(cues[0])))

/* =========================================================================
 * RUNTIME STATE AND HELPERS
 * ========================================================================= */

struct SceneCur {
  int number;                        /* 1..12, or 0 when idle */
  int region;                        /* st.region when started */
  int tick;                          /* elapsed ticks */
  int dur;                           /* main scene duration */
  int end;                           /* total duration including lingering gestures */
  int x;                             /* world origin, 16.16 m */
  int y;
  int z;
  int yaw;                           /* 0..65535 */
  int cos_y;                         /* 2.14 */
  int sin_y;                         /* 2.14 */
  int zone;
};
static struct SceneCur cur;

/* Convert local centimetre coordinates (lx, ly, lz) into world 16.16 m. */
static void to_world(int lx, int ly, int lz, int* wx, int* wy, int* wz){
  *wx = cur.x + BYDIR(CM(lx), cur.cos_y) - BYDIR(CM(ly), cur.sin_y);
  *wy = cur.y + BYDIR(CM(lx), cur.sin_y) + BYDIR(CM(ly), cur.cos_y);
  *wz = cur.z + CM(lz);
}

/* Evaluate one actor's local pose, opacity (0..255), burst ticks, and anim time.
 * Returns 0 if the actor is outside its active lifespan or hidden. */
static int actor_eval(struct SceneActor* a, int t, int* lx, int* ly, int* lz, int* lyaw, int* anim, int* at, int* much, int* burst){
  struct SceneKey* k0 = &keys[a->first];
  struct SceneKey* kl = &keys[a->first + a->count - 1];
  int start = k0->tick;
  int stop = fx_max(kl->tick, cur.dur) + a->linger;
  if (kl->flags & KF_HIDE) stop = kl->tick;
  if (t < start || t > stop) return 0;

  /* Locate segment [i, i + 1] containing t. */
  int i = 0;
  while (i + 1 < a->count && k0[i + 1].tick <= t) i += 1;
  struct SceneKey* ka = &k0[i];
  if (ka->flags & KF_HIDE) return 0;

  int x = ka->x;
  int y = ka->y;
  int z = ka->z;
  int yaw = ka->yaw;
  int bt = 0;
  if (i + 1 < a->count){
    struct SceneKey* kb = &k0[i + 1];
    int dt = fx_max(kb->tick - ka->tick, 1);
    int u = fx_clamp(t - ka->tick, 0, dt);
    x += (kb->x - ka->x) * u / dt;
    y += (kb->y - ka->y) * u / dt;
    z += (kb->z - ka->z) * u / dt;
    /* Smooth shortest-arc turn between key headings. */
    int dy = kb->yaw - ka->yaw;
    while (dy > 180) dy -= 360;
    while (dy < -180) dy += 360;
    int p = u * 256 / dt;
    int s = (p * p * (768 - 2 * p)) >> 16;
    yaw = ka->yaw + (dy * s >> 8);
    if (ka->flags & KF_ARC){
      int lift = 4 * 135 * p * (256 - p) >> 16;
      z += lift;
    }
  }
  if (ka->flags & KF_SWING){
    /* Gentle swing boost synced with the tree pushes while keeping child on the seat. */
    int amp = t < 180 ? 8 : t < 620 ? 8 + (t - 180) * 14 / 440 : fx_max(22 - (t - 620) * 14 / 130, 6);
    int ph = fx_sin((t * 1092) & ANGLE_MASK);
    int dx = (amp * ph) >> 14;
    x += dx;
    z += (dx * dx) / 140;
  }
  if (ka->flags & KF_BURST) bt = fx_max(t - ka->tick, 1);

  /* Keep continuous animation time across consecutive keys with the same anim. */
  int run_start = ka->tick;
  for (int j = i; j > 0 && k0[j - 1].anim == ka->anim; --j) run_start = k0[j - 1].tick;

  /* Smooth fade in and fade out, held below white clipping for translucent depth. */
  int m = 208;
  if (a->fade_in > 0 && t - start < a->fade_in) m = m * (t - start) / a->fade_in;
  if (a->fade_out > 0 && stop - t < a->fade_out) m = m * (stop - t) / a->fade_out;
  m = fx_clamp(m, 0, 255);
  if (m < 4) return 0;

  int raw_at = ka->rate ? (t - run_start) * ka->rate / 16 : 0;
  if ((ka->flags & KF_HOLD) && ka->cap > 0 && raw_at > ka->cap) raw_at = ka->cap;

  *lx = x;
  *ly = y;
  *lz = z;
  *lyaw = yaw;
  *anim = ka->anim;
  *at = raw_at;
  *much = m;
  *burst = bt;
  return 1;
}

/* Overall lighting envelope 0..256: ramps in over 45 ticks, holds, ramps out over 60. */
static int scene_env(void){
  if (!cur.number) return 0;
  int t = cur.tick;
  if (t < 45) return t * 256 / 45;
  if (cur.end - t < 60) return fx_max((cur.end - t) * 256 / 60, 0);
  return 256;
}

/* Cleanly end the running scene and restore the region's natural lighting. */
static void scene_finish(int remember){
  if (!cur.number) return;
  if (remember) st.scenes |= 1 << cur.number;
  cur.number = 0;
  realm_light(-1, -1, 55);
}

/* Start pale memory scene `number` anchored at (x, y, z, yaw), dimming the surrounding region light. */
int scene_begin(int number, int x, int y, int z, int yaw){
  if (number < 1 || number > SCENE_COUNT) return 0;
  if (cur.number) scene_finish(0);
  cur.number = number;
  cur.region = st.region;
  cur.tick = 0;
  cur.dur = scene_dur[number];
  cur.end = cur.dur;
  for (int i = 0; i < NUM_ACTORS; ++i){
    if (actors[i].scene != number) continue;
    struct SceneKey* kl = &keys[actors[i].first + actors[i].count - 1];
    if (kl->flags & KF_HIDE) continue;
    int stop = fx_max(kl->tick, cur.dur) + actors[i].linger;
    if (stop > cur.end) cur.end = stop;
  }
  cur.x = x;
  cur.y = y;
  cur.z = z;
  cur.yaw = yaw & ANGLE_MASK;
  cur.cos_y = fx_cos(cur.yaw);
  cur.sin_y = fx_sin(cur.yaw);
  cur.zone = region_zone(x, y, z + CM(60), pl.zone, 0);
  if (cur.zone < 0) cur.zone = pl.zone;
  audio_moment(MOMENT_SCENE, 0);
  /* Dim the surrounding place into cold twilight while the pale memory runs. */
  realm_light(0x16120B, 68, 45);
  ring_burst(x, y, z + CM(70), 0xDD2, 520);
  return 1;
}

int scene_running(void){ return cur.number; }

/* Step the active memory scene one tick, firing scheduled cues, stroke notes, and rising motes until cur.end. */
void scene_tick(void){
  if (!cur.number) return;
  if (cur.region != st.region){
    cur.number = 0;
    return;
  }
  int t = cur.tick;

  /* Fire scheduled sound and visual ring cues. */
  for (int i = 0; i < NUM_CUES; ++i){
    struct SceneCue* c = &cues[i];
    if (c->scene != cur.number || c->tick != t) continue;
    int wx;
    int wy;
    int wz;
    to_world(c->x, c->y, c->z, &wx, &wy, &wz);
    if (c->kind == CUE_SFX) sound_at(c->a, wx, wy, wz, c->b);
    else if (c->kind == CUE_STROKE) audio_stroke(c->a, c->b);
    else if (c->kind == CUE_CALL) audio_call(c->a, c->b);
    else if (c->kind == CUE_RING) ring_burst(wx, wy, wz, c->a, c->b);
  }

  /* Play quiet stroke notes when signs draw themselves stroke by stroke. */
  for (int i = 0; i < NUM_SIGNS; ++i){
    struct SceneSign* s = &signs[i];
    if (s->scene != cur.number || !s->play_audio || s->stroke_ticks <= 0) continue;
    int dt = t - s->start;
    if (dt < 0 || dt % s->stroke_ticks != 2) continue;
    int k = dt / s->stroke_ticks;
    int max_k = (s->max_shown + 255) / 256;
    if (k < g_sign[s->sign].strokes && k < max_k) audio_stroke(s->who, g_sign[s->sign].stroke[k]);
  }

  /* Soft pale motes rising around active moments (porridge steam, sun embers, wave spray). */
  if (t % 8 == 0){
    int wx;
    int wy;
    int wz;
    if (cur.number == 5 && t >= 260 && t <= 760){
      to_world(310, (t * 7919 % 360) - 180, -40, &wx, &wy, &wz);
      spark_new(wx, wy, wz, 0, 0, 1100, 32, 7, 0xDFB, SPARK_FLOAT);
    } else if (cur.number == 7 && t >= 420 && t <= 620){
      to_world(-85 + (t * 37 % 80) - 40, (t * 97 % 80) - 40, 120, &wx, &wy, &wz);
      spark_new(wx, wy, wz, 0, 0, -900, 34, 8, 0x6F2, SPARK_LIGHT);
    } else if (cur.number == 8 && t >= 40 && t <= 760){
      int by = t < 335 ? 248 : t < 470 ? 248 + (t - 335) * 82 / 135 : 330;
      to_world(-105, by, 102, &wx, &wy, &wz);
      spark_new(wx, wy, wz, 0, 0, 650, 28, 6, 0xCC9, SPARK_FLOAT);
    }
  }

  cur.tick += 1;
  if (cur.tick >= cur.end) scene_finish(1);
}

/* Dim frame lights and submit the active scene's ghost actors, spoken signs, and soft stage glims. */
void scene_draw(struct Frame* f){
  if (!cur.number) return;
  int t = cur.tick;
  int env = scene_env();

  /* Gently dim existing lights in this rendered frame so pale ghosts stand out. */
  int small_cave = cur.number == 11 || cur.number == 12;
  if (env > 8){
    int dim = small_cave ? 150 : 76;           /* deeper hush in the small pale cave */
    int keep = 256 - (env * dim >> 8);
    for (int i = 0; i < STYLE_MAX; ++i){
      int v = f->scene.style[i];
      if (v > 4) f->scene.style[i] = (unsigned char)fx_max((v * keep) >> 8, 4);
    }
  }

  /* Cold pale ambient light over the scene's stage (gentler in the small cave). */
  if (env > 0){
    int wx;
    int wy;
    int wz;
    to_world(0, 0, 180, &wx, &wy, &wz);
    if (small_cave) glim_add(f, wx, wy, wz, M(5), 32 * env >> 8, 52 * env >> 8, 76 * env >> 8, cur.zone);
    else glim_add(f, wx, wy, wz, M(9), 85 * env >> 8, 125 * env >> 8, 165 * env >> 8, cur.zone);
  }

  /* Draw all active ghost actors and record their world positions for attached lights. */
  int ax[ACTORS_MAX];
  int ay[ACTORS_MAX];
  int az[ACTORS_MAX];
  int am[ACTORS_MAX];
  int idx = 0;
  for (int i = 0; i < NUM_ACTORS && idx < ACTORS_MAX; ++i){
    struct SceneActor* a = &actors[i];
    if (a->scene != cur.number) continue;
    int lx;
    int ly;
    int lz;
    int lyaw;
    int anim;
    int at;
    int much;
    int burst;
    am[idx] = 0;
    if (actor_eval(a, t, &lx, &ly, &lz, &lyaw, &anim, &at, &much, &burst)){
      int wx;
      int wy;
      int wz;
      to_world(lx, ly, lz, &wx, &wy, &wz);
      int wyaw = (cur.yaw + DEGREES(lyaw)) & ANGLE_MASK;
      int zone = region_zone(wx, wy, wz + CM(40), cur.zone, 0);
      if (zone < 0) zone = cur.zone;
      ax[idx] = wx;
      ay[idx] = wy;
      az[idx] = wz;
      am[idx] = much;
      struct FigureDraw* d = draw_figure(f, a->fig, anim, at, wx, wy, wz, wyaw, zone);
      if (d){
        d->scale = a->scale;
        d->look = LOOK_GHOST;
        d->much = (unsigned char)much;
        d->tint = tint_table[a->tint & 3];
        d->light = tint_table[a->tint & 3];
        d->burst = (short)burst;
      }
    }
    idx += 1;
  }

  /* Draw attached and fixed pale lights (lanterns, Sun, Heart, meeting hands, signs). */
  for (int i = 0; i < NUM_GLIMS; ++i){
    struct SceneGlim* g = &glims[i];
    if (g->scene != cur.number || t < g->start || t > g->end) continue;
    int m = 256;
    if (t - g->start < 30) m = m * (t - g->start) / 30;
    if (g->end - t < 40) m = m * (g->end - t) / 40;
    int wx;
    int wy;
    int wz;
    if (g->actor >= 0 && g->actor < idx){
      if (!am[g->actor]) continue;
      m = m * am[g->actor] >> 8;
      wx = ax[g->actor] + BYDIR(CM(g->x), cur.cos_y) - BYDIR(CM(g->y), cur.sin_y);
      wy = ay[g->actor] + BYDIR(CM(g->x), cur.sin_y) + BYDIR(CM(g->y), cur.cos_y);
      wz = az[g->actor] + CM(g->z);
    } else to_world(g->x, g->y, g->z, &wx, &wy, &wz);
    int zone = region_zone(wx, wy, wz, cur.zone, 0);
    if (zone < 0) zone = cur.zone;
    glim_add(f, wx, wy, wz, CM(g->radius), g->r * m >> 8, g->g * m >> 8, g->b * m >> 8, zone);
    glow_add(f, wx, wy, wz, 28, dimmed_colour(0x9FB, fx_max(m >> 4, 2)), GLOW_ROUND, 0);
  }

  /* Draw progressive pale signs (two-handed arch in #3, evening game in #11, etc.). */
  for (int i = 0; i < NUM_SIGNS; ++i){
    struct SceneSign* s = &signs[i];
    if (s->scene != cur.number || t < s->start || t > s->end) continue;
    int dt = t - s->start;
    int shown = s->stroke_ticks > 0 ? fx_min(dt * 256 / s->stroke_ticks, s->max_shown) : s->max_shown;
    if (shown <= 0) continue;
    int fade = 15;
    if (s->end - t < 45) fade = fx_max(15 * (s->end - t) / 45, 1);
    int at[3];
    int right[3];
    int up[3];
    to_world(s->x, s->y, s->z, &at[0], &at[1], &at[2]);
    int syaw = (cur.yaw + DEGREES(s->yaw)) & ANGLE_MASK;
    right[0] = -fx_sin(syaw);
    right[1] = fx_cos(syaw);
    right[2] = 0;
    up[0] = 0;
    up[1] = 0;
    up[2] = DIR_ONE;
    int col = s->colour ? s->colour : g_sign[s->sign].colour;
    sign_draw(f, s->sign, at, right, up, CM(s->size), shown, dimmed_colour(col, fade), 0);
  }
}
