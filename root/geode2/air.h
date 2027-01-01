#ifndef AIR_H
#define AIR_H

/* The light and the air of a world: which colours its lights have, how far one sees
 * into the dark, how the day comes. air.c sets the renderer's tables from it. */

struct WorldAir {
  int fog;                           /* 0xRRGGBB: what far things fade into by day */
  int dark;                          /* and in the dark */
  int over[3];                       /* the light from above, 256 for all of a channel */
};
#define WORLD_KINDS 13
extern struct WorldAir world_air[WORLD_KINDS];
extern int light_hues[48];
extern unsigned char curve_lamp[256];
extern unsigned char curve_glow[64];
extern unsigned char curve_sun[16];
extern unsigned char curve_open[16];

/* Take over the colours of a world (WORLD_* of worlds.h). All tables are worked out
 * at once. */
void air_world(int world);
/* Switch world palette without rebuilding shade tables (caller runs JOB_SHADE). */
void air_palette(int world);

/* How much of the day is in the air around the player, 0..256: the colour of fog and
 * sky. With each call a level of the fog's tables is worked out; returns 1 as long as
 * there is something left to do. */
int air_day(int day);

/* Set custom sky and fog colors (0xRRGGBB) for dawn and sunset, refreshing fog levels
 * smoothly across subsequent air_day calls without overwriting the colors. */
void air_sky(int below, int level, int above, int water);
/* An endless sea around the world at this height in blocks, 0 for none, and how it looks
 * close by (0xRRGGBB), or -1 for the colour that the air of the world gives it. Another
 * world has none. */
void air_sea(int height, int colour);

/* The eye is under water, or not. */
void air_water(int under);
/* How far one sees in the open: so many blocks in the sandbox, or as in the story (0). The fog
 * follows with air_day. */
void air_far(int blocks);
/* So many blocks. */
int air_sees(void);

/* The radius of the player's lamp in blocks, 16.16; 12 is what its curve is made for. */
void air_lamp(int radius);

/* The colour of the player's light, 256 for all of a channel; all tables that have to do
 * with it are worked out at once. */
void air_lamp_hue(int red, int green, int blue);

/* The colour of the light from above, 0xRRGGBB; the tables follow with the next calls of
 * air_step. */
void air_sun(int rgb);
/* The light of one hue (HUE_*) has this colour from now on, 256 for all of a channel; the tables
 * follow within some ticks. air_hue_own gives it back the one it always has. */
void air_hue(int hue, int red, int green, int blue);
void air_hue_own(int hue);

/* How far the crystals of a hue are awake, 0..256 (Lighting.crystal). The slots of the shade
 * table follow, some with every call of air_step; returns 1 while there are any left. */
void air_crystal(int which, int awake);
int air_step(void);
/* All that is left for air_step at once, by the whole crew. */
void air_settle(void);
/* Make all shades anew, at once: after the palette has changed. */
void air_shade(void);
/* How much lighter than they are the darkest parts are shown, 0..8: for a dim screen. */
void air_lift(int much);

#endif
