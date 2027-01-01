/* The light and the air of a world (air.h). */
#include "geo.h"
#include "air.h"
#include "crew.h"

static struct WorldAir* air;
static int day_goal;                 /* what the fog's tables are being made for */
static int custom_sky;               /* 1 when air_sky() owns the current sky/fog colors */
static int sea_follows;              /* the height of a sea that takes its colour from the air, or 0 */
static int lift;                     /* how much the darkest parts are made lighter, 0..8 */
#define ALL_COLOURS 0                /* what JOB_SHADE is told: all of them, or only what shines */
#define ONLY_SHINING 1
static int fog_next;                 /* the next level to do, FOG_ALL when all are done */
static int shade_next;               /* the next slot to do, SHADE_ALL when all are done */
#define FOG_ALL 22                   /* FOG_LEVELS for air and as many for water */
#define SHADE_ALL 128

/* Between two colours 0xRRGGBB: t = 0 gives a, 256 gives b. */
static int between(int a, int b, int t){
  int r = ((a >> 16) & 255) + ((((b >> 16) & 255) - ((a >> 16) & 255)) * t >> 8);
  int g = ((a >> 8) & 255) + ((((b >> 8) & 255) - ((a >> 8) & 255)) * t >> 8);
  int l = (a & 255) + (((b & 255) - (a & 255)) * t >> 8);
  return r << 16 | g << 8 | l;
}

/* The colours of the air for a day of this much. */
static void set_air(int day){
  int level = between(air->dark, air->fog, day);
  /* Under water it is never quite dark, and never as bright as above. */
  int water = between(0x0A2A3E, 0x1E5A78, day);
  tables_air(between(level, 0, 96), level, between(level, 0, 48), between(water, level, 64));
  /* From above, the water before the edge of the world looks like this (measured there). */
  if (sea_follows) tables_sea(sea_follows, between(between(0, water, 40 + day * 5 / 8), level, 40));
}

void air_palette(int world){
  struct Lighting* l = g_lighting;
  air = &world_air[world];
  for (int i = 0; i < 3; ++i) l->hue[HUE_SUN * 3 + i] = air->over[i];
  l->curves += 1;
  shade_next = SHADE_ALL;
  day_goal = -1;
}

void air_world(int world){
  struct Lighting* l = g_lighting;
  air = &world_air[world];
  for (int i = 0; i < 48; ++i) l->hue[i] = light_hues[i];
  for (int i = 0; i < 3; ++i) l->hue[HUE_SUN * 3 + i] = air->over[i];
  l->sun_hue = HUE_SUN;
  for (int i = 0; i < 16; ++i){
    l->sun[i] = curve_sun[i];
    l->open[i] = curve_open[i];
  }
  for (int i = 0; i < 64; ++i) l->glow[i] = curve_glow[i];
  l->curves += 1;
  for (int i = 0; i < 256; ++i) l->lamp[i] = curve_lamp[i];
  air_lamp(12 << FIX_SHIFT);
  air_water(0);
  sea_follows = 0;
  tables_sea(0, 0);
  crew_job(JOB_SHADE, ALL_COLOURS | lift << 1, SHADE_ALL / 4);
  shade_next = SHADE_ALL;
  day_goal = -1;
  custom_sky = 0;
  while (air_day(0));
}

void air_sky(int below, int level, int above, int water){
  tables_air(below, level, above, water);
  custom_sky = 1;
  fog_next = 0;
}

void air_sea(int height, int colour){
  sea_follows = colour < 0 ? height : 0;
  day_goal = -1;
  if (colour >= 0) tables_sea(height, colour);
}

int air_day(int day){
  if (!custom_sky && day != day_goal){
    day_goal = day;
    fog_next = 0;
    set_air(day);
  }
  if (fog_next < FOG_ALL){
    tables_fog(fog_next, fog_next + 1);
    fog_next += 1;
  }
  return fog_next < FOG_ALL;
}

static int sees_far = AIR_VIEW_DIST;

void air_far(int blocks){
  sees_far = blocks ? blocks << FIX_SHIFT : AIR_VIEW_DIST;
  tables_fog_full(blocks ? blocks - SAND_FOG_LESS : STORY_FOG_FULL, air_sees());
  fog_next = 0;
}

int air_sees(void){ return sees_far >> FIX_SHIFT; }

void air_water(int under){
  struct Lighting* l = g_lighting;
  l->under = under;
  l->view_dist = under ? WATER_VIEW_DIST : sees_far;
  l->tex_dist = under ? WATER_TEX_DIST : AIR_TEX_DIST;
  l->fog_shift = under ? WATER_FOG_SHIFT : AIR_FOG_SHIFT;
}

void air_lamp(int radius){
  g_lighting->lamp_scale = radius < FIX_ONE / 8 ? 256 * 96 : fx_div(12 << 8, radius);
}

void air_lamp_hue(int red, int green, int blue){
  g_lighting->hue[HUE_WARM * 3] = red;
  g_lighting->hue[HUE_WARM * 3 + 1] = green;
  g_lighting->hue[HUE_WARM * 3 + 2] = blue;
  crew_job(JOB_SHADE, ALL_COLOURS | lift << 1, SHADE_ALL / 4);
}

void air_crystal(int which, int awake){
  if (g_lighting->crystal[which] == awake) return;
  g_lighting->crystal[which] = awake;
  shade_next = 0;
}

void air_settle(void){
  if (shade_next < SHADE_ALL) crew_job(JOB_SHADE, ONLY_SHINING | lift << 1, SHADE_ALL / 4);
  shade_next = SHADE_ALL;
}

/* The slots of the shade tables that have the sun's hue: four mixtures with the lamp, in air
 * and under water. */
#define SUN_SLOTS 8
static int sun_next = SUN_SLOTS;     /* the next one to do */
static int hue_next = SUN_SLOTS;     /* the same for the hue that air_hue has changed */
static int hue_now;
void air_hue(int hue, int red, int green, int blue){
  int* h = &g_lighting->hue[hue * 3];
  if (h[0] == red && h[1] == green && h[2] == blue) return;
  h[0] = red;
  h[1] = green;
  h[2] = blue;
  hue_now = hue;
  hue_next = 0;
}
void air_hue_own(int hue){ air_hue(hue, light_hues[hue * 3], light_hues[hue * 3 + 1], light_hues[hue * 3 + 2]); }

void air_sun(int rgb){
  int* hue = &g_lighting->hue[HUE_SUN * 3];
  for (int i = 0; i < 3; ++i) hue[i] = (rgb >> (16 - i * 8) & 255) * 257 >> 8;
  sun_next = 0;
}

int air_step(void){
  if (sun_next < SUN_SLOTS){
    int slot = (sun_next & 3) * HUES + HUE_SUN + (sun_next >> 2) * SHADE_SLOTS;
    tables_shade(slot, slot + 1, ALL_COLOURS | lift << 1);
    sun_next += 1;
    return 1;
  }
  if (hue_next < SUN_SLOTS){
    int slot = (hue_next & 3) * HUES + hue_now + (hue_next >> 2) * SHADE_SLOTS;
    tables_shade(slot, slot + 1, ALL_COLOURS | lift << 1);
    hue_next += 1;
    return 1;
  }
  if (shade_next >= SHADE_ALL) return 0;
  tables_shade(shade_next, shade_next + 4, ONLY_SHINING | lift << 1);
  shade_next += 4;
  return 1;
}

void air_shade(void){ crew_job(JOB_SHADE, ALL_COLOURS | lift << 1, SHADE_ALL / 4); }

void air_lift(int much){
  if (much == lift) return;
  lift = much;
  if (!air) return;
  air_shade();
  /* What is far away has its colours worked out already. */
  crew_job(JOB_FACES, 0, WORLD_W / 2);
}
