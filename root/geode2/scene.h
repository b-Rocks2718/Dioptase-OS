#ifndef SCENE_H
#define SCENE_H

/* What the silent scenes are written in (scenes.c), and what plays them (scene.c). A
 * scene is a list of lines. Each says who is seen from when to when, in which poses, and
 * where: from one place to another, in eighths of a block from the shard. A figure needs
 * a line for everything it does. */
#define LINE_GLOW  1                 /* warm golden light and halo */
#define LINE_DARK  2                 /* dim silhouette (unlit lamp, shadow) */
#define LINE_SPARK 4                 /* emit a small burst of sparks when the line starts */
#define LINE_BELL  8                 /* ring bell note (flag >> 4) when the line starts */
#define LINE_SUN   16                /* bright daylight shaft (white-gold halo and light) */
#define LINE_NOTE(n) (LINE_BELL | ((n) << 5))
#define LINE_PEARLS 256               /* as many pearls over it as the place of its note in the melody */
#define LINE_SHOOT 512                /* it is the tip of a shoot of light that stands on the ground below it */
#define LINE_DAWN 1024                /* with it the whole place grows bright in the colour of what grows, for as long as it lasts */

struct Line {
  short who;                         /* a model; -1 ends the scene */
  short from;                        /* ticks */
  short to;
  short pose;                        /* the first, how many, and ticks for each */
  short poses;
  short pace;
  short x0;
  short z0;
  short x1;
  short z1;
  short yaw;                         /* degrees: 0 looks east, 90 south */
  short y0;                          /* start eighths over shard ground; 0..0 snaps to floor */
  short y1;                          /* end eighths over shard ground */
  short flag;                        /* LINE_* cues */
};

/* A sighting: somebody is there when the player comes near for the first time, and goes. */
struct Sighting {
  short world;
  short bit;                         /* which bit of WorldState.shards remembers it: 16..31 */
  short x;                           /* blocks: where he is */
  short y;
  short z;
  short near;                        /* the player has to be this close to the place, in blocks */
  short needs;                       /* bits of WorldState.suns that have to shine first */
  short spare;
};
#define SIGHTINGS 3
extern struct Sighting sightings[SIGHTINGS];
/* What is seen in sighting number i. */
struct Line* sighting_lines(int i);

/* The scene of a shard in a world, or NULL. */
struct Line* scene_of(int world, int number);

/* Stage origin (in blocks) and opening bell note (0..7) for a shard scene.
 * Returns 1 and fills ox/oy/oz when the scene plays on a stage ahead of the
 * shard light; returns 0 to anchor directly at the shard mark. */
int scene_stage(int world, int number, int* ox, int* oy, int* oz, int* note);

#endif
