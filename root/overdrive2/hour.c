/* Lighting keys for the drive. The game may change any of these values
 * between frames, including the cloud phase and weather. */
#include "../crt/string.h"
#include "draw.h"

/* Unpack a sky contribution in the same channel order as the gradient. */
static void tint(struct Tint* t, unsigned rgb){
  t->r = rgb >> 16;
  t->g = rgb >> 8 & 255;
  t->b = rgb & 255;
}

/* The low sun directions match the coast bake. The region format does
 * not store these angles, so other regions can override them in Hour. */
int hour_set(struct Hour* h, char* name){
  int day = !strcmp(name,"day");
  int dusk = !strcmp(name,"dusk");
  int blue = !strcmp(name,"blue");
  int dawn = !strcmp(name,"dawn");
  int rain = !strcmp(name,"rain");
  int snow = !strcmp(name,"snow");
  if (!(day || dusk || blue || dawn || rain || snow || !strcmp(name,"night"))) return -1;
  tint(&h->sky,day ? 0xe7efff : dusk ? 0x987fa1 : dawn ? 0xb89cb2 : blue ? 0x454880 : snow ? 0x484f69 : 0x161930);
  tint(&h->lamp,day ? 0x161920 : dusk || dawn ? 0x999999 : 0xffffff);
  tint(&h->dusk,dusk ? 0xffa95d : 0);
  tint(&h->dawn,dawn ? 0xffc595 : 0);
  h->sky_top = day ? 0x234693 : dusk ? 0x352864 : dawn ? 0x425691 : 0x09091e;
  h->sky_middle = day ? 0x498fd9 : dusk ? 0x8356a3 : dawn ? 0xb17eaa : blue ? 0x302566 : 0x131632;
  h->sky_low = day ? 0xd4edfa : dusk ? 0xffad69 : dawn ? 0xffcfac : blue ? 0xc4598e : snow ? 0x8b91ae : 0x493453;
  h->haze = h->sky_low;
  h->haze_near = day ? 60 : 24;
  h->haze_far = day ? 490 : rain || snow ? 185 : 360;
  h->sun_yaw = DEGREES(dawn ? 20 : 192);
  h->sun_up = DEGREES(day ? 45 : dawn || dusk ? 6 : -30);
  h->moon_yaw = DEGREES(70);
  h->moon_up = DEGREES(day || dusk || dawn ? -30 : 20);
  h->stars = day || rain || snow ? 0 : dusk || dawn ? 2 : 14;
  h->clouds = rain || snow ? 16 : 6;
  h->windows = day ? 0 : dusk || dawn ? 5 : 14;
  h->wet = day ? 0 : rain ? 16 : 10;
  h->rain = rain ? 16 : 0;
  /* The pass blends the standard snowfall up to 16 in whiteout zones. */
  h->snow = snow ? 5 : 0;
  h->mirror = 0;
  h->turned = 0;
  return 0;
}
