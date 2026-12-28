#ifndef HUD_H
#define HUD_H
#include "game.h"
#include "ui.h"

/* What stands over the picture while we fly (hud.c): the instruments of the war and those of the races. Missions and race.c
 * fill in the fields of `hud` before hud_draw; borrowed words only have to live through that call. NULL hides a label.
 *
 * Where things are, always: goals and under them the bonus goal upper left, clock and bars (red: something large of theirs,
 * cyan with a shield: something of ours) in the upper middle, points and chain
 * upper right, hull, boost, heat, flares lower left, weapons and radar lower right, the radio between them (upper left while
 * a bomb is ready, so that the ground stays free). A race has its
 * place, its times, its drift, its pickup and its map in the same five corners. Only the sight, marks and alarms are
 * drawn over the land in the middle. */
#define HUD_GOALS 3
#define HUD_MARKS 4
#define HUD_ROUTE 64
#define HUD_RACERS 8
#define HUD_HERON 0
#define HUD_MAGPIE 1
#define HUD_WREN 2
#define HUD_RAZOR 3
#define HUD_SHARD_A 4
#define HUD_SHARD_B 5
#define HUD_NOCTURNE 6
#define HUD_WARDEN 7

/* A phase objective. Set need to zero for an uncounted goal. */
struct HudGoal {
  char* text;
  int count;
  int need;
};

/* Whole metres above the datum. Zero x hides a waypoint. */
struct HudMark {
  int x;
  int y;
  int z;
  char* text;
  int how;                           /* 0: yellow, to be done now; MARK_LATER: grey, not yet; MARK_OPEN: green, done and good */
};
#define MARK_LATER 1
#define MARK_OPEN 2

/* Missions own the first group, race.c the second. Times are beats. A radio line has at most 74 letters; how it is broken
 * into rows is the display's business. */
struct Hud {
  struct HudGoal goal[HUD_GOALS];
  struct HudMark mark[HUD_MARKS];
  int clock;
  char* label;
  char* bar;
  int part;                          /* 0..256 */
  int shut;                          /* nonzero: nothing harms it now */
  char* guard;                       /* something of ours that must not fall, */
  int guarded;                       /* and how much of it still stands, 0..256 */
  char* alarm;                       /* what is wrong at this moment, on red glass, as long as the mission leaves it there */
  int dared;                         /* how far we are with the goal of the star, */
  int dares;                         /* and how much of it there is; 0: nothing that can be counted */
  int face;                          /* HUD_HERON..HUD_WARDEN */
  char* radio;
  int race;                          /* nonzero switches to race instruments */
  int place;                         /* from one */
  int racers;                        /* including us */
  int lap;                           /* from one */
  int laps;
  int time;
  int best;
  int drift;                         /* 0..256 */
  char* pickup;
  int gates;
  int route[HUD_ROUTE][2];           /* closed course, whole metres x,y */
  int pilot[HUD_RACERS][2];          /* whole metres x,y, player first */
};
extern struct Hud hud;

void hud_open(void);
void hud_beat(struct Input* in);
void hud_draw(struct Frame* f);
/* Something large over the picture for `left` more beats: the name of a mission, a wave, how it has ended. `under`: a line
 * below it or NULL; how: 1 good, -1 bad, 0 neither. Call it with every picture as long as it is to be seen. */
void hud_shout(struct Frame* f, char* text, char* under, int left, int how);
/* What has brought our plane down: whose it was and what. hud_fallen writes it down in the beat in which we fall. */
void hud_fallen(void);
char* hud_cause(void);
/* Points that have just been won, with the chain and what for ("" or NULL: nothing). */
void hud_gain(struct Frame* f, int points, int chain, char* why, int left);
/* The name of a place of the land (g_places), large. */
void hud_place(int place);
/* A small picture of a closed course, north up, `side` pixels square, into a photograph; and where a place of the land lies on it. */
void course_paint(int photo, unsigned short* pixels, int side, int (*route)[2], int n, int ink);
void course_spot(int x, int y, int* u, int* v);

/* Show a key, or two, and a word for what it does, over the instruments at the lower left, until it has been used; at most
 * three times in a game, never two at once, and outside of races never while somebody speaks. */
#define KEY_STEER 0
#define KEY_FIRE 1
#define KEY_SPECIAL 2
#define KEY_BOOST 3
#define KEY_BRAKE 4
#define KEY_ROLL 5
#define KEY_FLARE 6
#define KEY_LOOP 7
#define KEY_SWAP 8
#define KEY_NEXT 9
#define KEY_GOALS 10
/* Those of a race; the display sees by itself when they help. */
#define KEY_DRIFT 11
#define KEY_LET_GO 12
#define KEY_PICKUP 13
#define KEYS_SHOWN 14
void hud_key(int which);
#endif
