#ifndef FIREDAMP_SPIT_H
#define FIREDAMP_SPIT_H

/* Everything that is thrown: the hero's fire, and what enemies throw. */

#define SPITS 120
#define SPIT_OURS 1
#define SPIT_THEIRS 2

/* How it moves. */
#define FLY_STRAIGHT 0
#define FLY_LOB 1                    /* falls */
#define FLY_SEEK 2                   /* turns towards an enemy; theirs towards the hero */
#define FLY_CREEP 3                  /* along the ground, walls and ceilings */
#define FLY_STICK 4                  /* stays where it hit, and burns */
#define FLY_ORBIT 5                  /* circles around the hero until an enemy is near */
#define FLY_BOMB 6                   /* falls, bounces, bursts when its time is up or it hits an enemy */
#define LOB_WEIGHT 44                /* how much faster it falls with every tick */
#define BOMB_WEIGHT 40

/* Anything that flies and hurts, ours or theirs, and how it does that. */
struct Spit {
  int side;                          /* 0: a free place */
  int way;
  int hue;                           /* HUE_DAMP for what is cold */
  int mat;                           /* theirs: the material it is made of, splashes when it hits; 0 none */
  int x;
  int y;
  int vx;
  int vy;
  int power;                         /* harm in points; 0: it only lights what it meets */
  int size;                          /* radius */
  int life;                          /* ticks left */
  int age;
  int bounces;                       /* times it still bounces off a wall */
  int pierce;                        /* enemies it still goes through */
  int fuse;                          /* ours: ticks until sodium that has got into water goes off, or 0 */
  int parts;                         /* ours: water gives way to it until it is that old */
  int jet;                           /* ours: it is a drop of a jet */
  int mask[2];                       /* beasts it has already hit */
  int beast;                         /* the one it sticks to, or -1 */
  int a;                             /* its place around that one, or a direction */
  int b;
  int glow;                          /* light: blocks it reaches, 0 none */
  int colour;                        /* theirs: how it is drawn, a colour of skin.h */
};

/* All SPITS of them, for strata that look for what burns where (a flare that
 * has stuck, say); only the game's own code adds or removes any. */
extern struct Spit* spits;

/* Room for them; -1 if there is none. Take all of them away. */
int spit_init(void);
void spit_clear(void);

/* Throw something. What is not given is set to what is usual for its side and
 * hue, and can be changed in what is returned (never NULL; the oldest one goes
 * if there is no room). */
struct Spit* spit_add(int side, int way, int hue, int x, int y, int vx, int vy, int power, int life);

void spit_tick(void);
void spit_draw(void);

/* A blast: breaks what is not harder than force within r cells (edit.h), hurts
 * enemies within 1.5 r by up to `power` points, throws the hero. */
void spit_blast(int x, int y, int r, int force, int hue, int power);

/* A ring of fire that runs outwards from a place to r cells. Water gives way to its
 * first ticks: that far a nova's bubble reaches. */
void spit_ring(int x, int y, int r, int hue, int power);

/* A beam from a place in a direction (length 256), through everything soft. */
void spit_beam(int x, int y, int dx, int dy, int hue, int power);

/* The metal in these w x h cells is bars: whatever flies upon them goes on behind
 * them. Holds for one tick. */
void spit_bars(int x, int y, int w, int h);

/* Finish the explosions of the world: powder, gas, sodium. */
void spit_news(void);

#endif
